// Perfil "casa": radar de presença LD2450 e PC de casa. Ver casa.h.

#include "casa.h"
#include "config.h"

#if PERFIL_CASA

#include "radar_ld2450.h"

#include <cJSON.h>
#include <driver/uart.h>
#include <esp_log.h>
#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <lwip/inet.h>
#include <lwip/sockets.h>
#include <fcntl.h>
#include <unistd.h>

#include <atomic>
#include <cerrno>
#include <cstring>
#include <mutex>

#define TAG "Casa"

namespace assistente::casa {
namespace {

constexpr uart_port_t kUart = UART_NUM_1;
constexpr int kBaud = 256000;
constexpr int64_t kSegurarPresencaMs = 30 * 1000;   // vazio só depois de 30 s sem ninguém
constexpr int64_t kIntervaloEventoMs = 60 * 1000;   // no máximo 1 evento de presença por minuto
constexpr int64_t kIntervaloPcMs = 60 * 1000;       // testa o PC a cada minuto
constexpr int64_t kRadarMudoMs = 10 * 1000;         // sem quadros há 10 s = radar desligado

std::mutex g_trava;
radar::Presenca g_presenca(kSegurarPresencaMs);
radar::Quadro g_quadro;
int64_t g_ultimo_quadro_ms = -1;
bool g_evento_pendente = false;
int64_t g_ultimo_evento_ms = -kIntervaloEventoMs;
std::atomic<int> g_pc{-1};  // -1 = ainda não testado, 0 = não responde, 1 = responde
std::atomic<int64_t> g_pc_mudou_ms{-1};

int64_t AgoraMs() {
    return esp_timer_get_time() / 1000;
}

// O PC responde na rede? Tenta abrir uma conexão TCP em portas que o Windows
// costuma deixar abertas na rede doméstica. "Recusado" também vale: quem
// recusa está ligado. Só "sem resposta" conta como desligado.
bool PcResponde(const char* ip) {
    static constexpr int kPortas[] = {445, 135, 3389, 139};
    sockaddr_in destino = {};
    destino.sin_family = AF_INET;
    if (inet_pton(AF_INET, ip, &destino.sin_addr) != 1) {
        return false;
    }
    for (int porta : kPortas) {
        destino.sin_port = htons(porta);
        int s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
        if (s < 0) {
            return false;
        }
        fcntl(s, F_SETFL, fcntl(s, F_GETFL, 0) | O_NONBLOCK);
        int r = connect(s, reinterpret_cast<sockaddr*>(&destino), sizeof(destino));
        bool vivo = false;
        if (r == 0) {
            vivo = true;
        } else if (errno == ECONNREFUSED) {
            vivo = true;
        } else if (errno == EINPROGRESS) {
            fd_set escrita;
            FD_ZERO(&escrita);
            FD_SET(s, &escrita);
            timeval espera = {1, 500000};
            if (select(s + 1, nullptr, &escrita, nullptr, &espera) > 0) {
                int erro = 0;
                socklen_t tam = sizeof(erro);
                getsockopt(s, SOL_SOCKET, SO_ERROR, &erro, &tam);
                vivo = (erro == 0 || erro == ECONNREFUSED);
            }
        }
        close(s);
        if (vivo) {
            return true;
        }
    }
    return false;
}

void TarefaCasa(void*) {
    radar::Leitor leitor;
    uint8_t buf[128];
    int64_t proximo_pc_ms = AgoraMs() + 20 * 1000;  // espera o Wi-Fi conectar
    int64_t proximo_log_ms = 0;
    while (true) {
        const int lidos = uart_read_bytes(kUart, buf, sizeof(buf), pdMS_TO_TICKS(100));
        const int64_t agora = AgoraMs();
        for (int i = 0; i < lidos; ++i) {
            if (leitor.Byte(buf[i])) {
                std::lock_guard<std::mutex> trava(g_trava);
                g_quadro = leitor.Ultimo();
                g_ultimo_quadro_ms = agora;
                if (g_presenca.Atualizar(g_quadro, agora)) {
                    g_evento_pendente = true;
                    ESP_LOGI(TAG, "Presença: %s", g_presenca.Presente() ? "ALGUÉM CHEGOU" : "ambiente vazio");
                }
            }
        }
        if (lidos <= 0) {
            // Sem quadros: ainda assim o "vazio" tem que acontecer na hora certa.
            std::lock_guard<std::mutex> trava(g_trava);
            if (g_presenca.Atualizar(radar::Quadro{}, agora)) {
                g_evento_pendente = true;
                ESP_LOGI(TAG, "Presença: ambiente vazio");
            }
        }
        if (agora >= proximo_pc_ms) {
            proximo_pc_ms = agora + kIntervaloPcMs;
            const int responde = PcResponde(PC_IP) ? 1 : 0;
            if (g_pc.exchange(responde) != responde) {
                g_pc_mudou_ms = agora;
                ESP_LOGI(TAG, "PC %s: %s", PC_IP, responde ? "responde (ligado)" : "não responde");
            }
        }
        if (agora >= proximo_log_ms) {
            proximo_log_ms = agora + 30 * 1000;
            std::lock_guard<std::mutex> trava(g_trava);
            ESP_LOGI(TAG, "Radar: %lu quadros (%lu ruins) | alvos %d | mais perto %d cm | %s",
                     static_cast<unsigned long>(leitor.Quadros()),
                     static_cast<unsigned long>(leitor.Descartados()), g_quadro.quantidade,
                     g_quadro.mais_perto_mm / 10, g_presenca.Presente() ? "presença" : "vazio");
        }
    }
}

// Minutos desde um instante (ou -1 se nunca aconteceu).
int MinutosDesde(int64_t quando_ms, int64_t agora_ms) {
    return quando_ms < 0 ? -1 : static_cast<int>((agora_ms - quando_ms) / 60000);
}

}  // namespace

void Iniciar() {
    uart_config_t cfg = {};
    cfg.baud_rate = kBaud;
    cfg.data_bits = UART_DATA_8_BITS;
    cfg.parity = UART_PARITY_DISABLE;
    cfg.stop_bits = UART_STOP_BITS_1;
    cfg.flow_ctrl = UART_HW_FLOWCTRL_DISABLE;
    cfg.source_clk = UART_SCLK_DEFAULT;
    if (uart_driver_install(kUart, 1024, 0, 0, nullptr, 0) != ESP_OK ||
        uart_param_config(kUart, &cfg) != ESP_OK ||
        uart_set_pin(kUart, RADAR_TX_GPIO, RADAR_RX_GPIO, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE) != ESP_OK) {
        ESP_LOGE(TAG, "Não consegui ligar a UART do radar");
        return;
    }
    // Pilha em RAM interna: a tarefa usa sockets.
    xTaskCreatePinnedToCore(TarefaCasa, "assistente_casa", 6144, nullptr, 3, nullptr, 0);
    ESP_LOGI(TAG, "Perfil casa: radar no GPIO %d (RX) / %d (TX), PC em %s", static_cast<int>(RADAR_RX_GPIO),
             static_cast<int>(RADAR_TX_GPIO), PC_IP);
}

void PreencherSensores(cJSON* dados) {
    const int64_t agora = AgoraMs();
    std::lock_guard<std::mutex> trava(g_trava);
    const bool radar_ok = g_ultimo_quadro_ms >= 0 && agora - g_ultimo_quadro_ms < kRadarMudoMs;
    cJSON_AddBoolToObject(dados, "radar_ok", radar_ok);
    cJSON_AddBoolToObject(dados, "presenca", g_presenca.Presente());
    cJSON_AddNumberToObject(dados, "alvos", radar_ok ? g_quadro.quantidade : 0);
    cJSON_AddNumberToObject(dados, "alvos_max", g_presenca.TirarMaxAlvos());
    cJSON_AddNumberToObject(dados, "entradas", g_presenca.TirarEntradas());
    cJSON_AddNumberToObject(dados, "mais_perto_cm", radar_ok ? g_quadro.mais_perto_mm / 10 : 0);
    cJSON_AddNumberToObject(dados, "visto_min", MinutosDesde(g_presenca.UltimoVistoMs(), agora));
    cJSON_AddNumberToObject(dados, "movimento_min", MinutosDesde(g_presenca.UltimoMovimentoMs(), agora));
    cJSON_AddNumberToObject(dados, "pc_rede", g_pc.load());
}

bool EventoPresenca(cJSON* dados) {
    const int64_t agora = AgoraMs();
    std::lock_guard<std::mutex> trava(g_trava);
    if (!g_evento_pendente || agora - g_ultimo_evento_ms < kIntervaloEventoMs) {
        return false;
    }
    g_evento_pendente = false;
    g_ultimo_evento_ms = agora;
    cJSON_AddStringToObject(dados, "estado", g_presenca.Presente() ? "chegou" : "vazio");
    cJSON_AddNumberToObject(dados, "alvos", g_quadro.quantidade);
    cJSON_AddNumberToObject(dados, "mais_perto_cm", g_quadro.mais_perto_mm / 10);
    return true;
}

std::string Resumo() {
    const int64_t agora = AgoraMs();
    std::lock_guard<std::mutex> trava(g_trava);
    std::string r;
    if (g_ultimo_quadro_ms < 0 || agora - g_ultimo_quadro_ms >= kRadarMudoMs) {
        r = "O radar de presença não está mandando dados (desligado ou mal ligado). ";
    } else if (g_presenca.Presente()) {
        r = "O radar vê " + std::to_string(g_quadro.quantidade > 0 ? g_quadro.quantidade : 1) +
            " pessoa(s) no ambiente agora";
        if (g_quadro.mais_perto_mm > 0) {
            r += ", a mais próxima a " + std::to_string(g_quadro.mais_perto_mm / 10) + " cm do aparelho";
        }
        r += ". ";
    } else {
        const int min = MinutosDesde(g_presenca.UltimoVistoMs(), agora);
        r = min < 0 ? "O radar não viu ninguém desde que o aparelho ligou. "
                    : "Ambiente vazio; a última pessoa foi vista há " + std::to_string(min) + " minuto(s). ";
    }
    const int pc = g_pc.load();
    r += pc < 0 ? "O PC ainda não foi testado." : (pc ? "O PC de casa está ligado." : "O PC de casa não responde na rede (provavelmente desligado).");
    return r;
}

}  // namespace assistente::casa

#else  // PERFIL_CASA desligado: nada a fazer

namespace assistente::casa {
void Iniciar() {}
void PreencherSensores(cJSON*) {}
bool EventoPresenca(cJSON*) { return false; }
std::string Resumo() { return {}; }
}  // namespace assistente::casa

#endif
