// Recursos extras da assistente (e-mail, agenda, encerrar conversa,
// sinal de vida e atualização remota). Ver ferramentas.h.

#include "ferramentas.h"
#include "config.h"
#include "internet.h"
#include "servo.h"

#include "application.h"
#include "assets/lang_config.h"
#include "board.h"
#include "display.h"
#include "mcp_server.h"
#include "settings.h"

#include <cJSON.h>
#include <esp_log.h>
#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <ssid_manager.h>
#include <wifi_manager.h>

#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstdio>
#include <cstring>
#include <expected>
#include <memory>
#include <mutex>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#define TAG "Assistente"

#ifndef INTERVALO_VERIFICACAO_MIN
#define INTERVALO_VERIFICACAO_MIN 2
#endif
#ifndef LEMBRETE_FALADO
#define LEMBRETE_FALADO 1
#endif

namespace assistente {
namespace {

constexpr const char* kNvs = "assistente";
constexpr int kHorasEntreAtualizacoes = 12;

using JsonPtr = std::unique_ptr<cJSON, decltype(&cJSON_Delete)>;

std::string g_url;      // URL do Google Apps Script (/exec)
std::string g_token;    // senha combinada com o Apps Script
std::string g_ota_url;  // manifest.json da atualização remota
std::atomic<bool> g_encerrando{false};

// --- Medidor do microfone e modo vigia ------------------------------------
// Os níveis são guardados em décimos de dB (dBFS), ex.: -425 = -42,5 dB.
constexpr int kSemSom = -1000;
std::atomic<int> g_mic_atual{kSemSom};   // nível do último pedacinho de 10 ms
std::atomic<int> g_mic_pico{kSemSom};    // maior nível desde o último relatório
std::atomic<int> g_mic_fundo{kSemSom};   // ruído de fundo estimado (ambiente calmo)
std::atomic<bool> g_ocioso{false};       // aparelho em espera (não está conversando)
std::atomic<bool> g_vigia_ativo{false};  // o servidor diz que é horário de vigia
std::atomic<int> g_vigia_limiar_db{18};  // quantos dB acima do fundo contam como barulho
std::atomic<uint32_t> g_silencio_ate_ms{0};  // ignora o próprio som de aviso do aparelho
std::atomic<bool> g_barulho_pendente{false};
std::atomic<int> g_barulho_pico{kSemSom};
std::atomic<int> g_barulho_duracao_ms{0};
std::atomic<int> g_toques{0};
constexpr int kDeslocamentoPadrao = 12;    // o mesmo do codec original do XiaoZhi
std::atomic<int> g_mic_desloc{kDeslocamentoPadrao};
std::mutex g_proximo_mutex;
std::string g_proximo;  // protegido por g_proximo_mutex
std::vector<int> g_hoje;  // minutos desde 00:00; protegido por g_proximo_mutex
std::atomic<int> g_mic_cortes{0};          // amostras saturadas desde o último relatório
std::atomic<int> g_canal_esq{0};           // energia média dos canais (diagnóstico)
std::atomic<int> g_canal_dir{0};
std::atomic<bool> g_canal_direito{false};  // true = o som está vindo pelo canal direito             // mudanças no sensor de toque desde o último relatório

// Lembretes que já venceram e ainda não foram ditos. O Apps Script marca o
// lembrete como entregue no momento em que o manda para cá: se a Sophia
// estiver ocupada nessa hora, ele fica nesta fila até ela poder falar.
struct AvisoPendente {
    std::string texto;
    int64_t chegou_ms;
};
std::mutex g_avisos_mutex;
std::vector<AvisoPendente> g_avisos;  // protegido por g_avisos_mutex
constexpr int64_t kValidadeAvisoMs = 2 * 60 * 60 * 1000;  // depois de 2 h não fala mais

int64_t AgoraMs() {
    return esp_timer_get_time() / 1000;
}

// -----------------------------------------------------------------------------
// HTTP com redirecionamento manual (o Apps Script sempre responde 302).
// -----------------------------------------------------------------------------
std::expected<std::string, std::string> Requisicao(std::string metodo, std::string url,
                                                   std::string corpo) {
    auto network = Board::GetInstance().GetNetwork();
    if (network == nullptr) {
        return std::unexpected("sem rede");
    }
    for (int salto = 0; salto < 4; ++salto) {
        auto http = network->CreateHttp(1);
        http->SetTimeout(20000);
        if (metodo == "POST") {
            http->SetHeader("Content-Type", "application/json");
            http->SetContent(std::string(corpo));
        }
        if (auto aberto = http->Open(metodo, url); !aberto) {
            return std::unexpected("falha ao conectar (" + aberto.error().ToString() + ")");
        }
        auto status = http->GetStatusCode();
        if (!status) {
            http->Close();
            return std::unexpected("sem resposta (" + status.error().ToString() + ")");
        }
        const int codigo = *status;
        if (codigo == 301 || codigo == 302 || codigo == 303 || codigo == 307 || codigo == 308) {
            std::string destino = http->GetResponseHeader("Location");
            http->Close();
            if (destino.empty()) {
                return std::unexpected("redirecionamento sem destino");
            }
            url = destino;
            if (codigo != 307 && codigo != 308) {
                metodo = "GET";
                corpo.clear();
            }
            continue;
        }
        std::string resposta = http->ReadAll();
        http->Close();
        if (codigo != 200) {
            return std::unexpected("HTTP " + std::to_string(codigo));
        }
        return resposta;
    }
    return std::unexpected("redirecionamentos demais");
}

// Chama uma ação do Apps Script. "dados" passa a pertencer a esta função.
std::expected<JsonPtr, std::string> ChamarScript(const char* acao, cJSON* dados = nullptr) {
    JsonPtr corpo(dados != nullptr ? dados : cJSON_CreateObject(), cJSON_Delete);
    if (g_url.empty()) {
        return std::unexpected(
            std::string("A agenda e o e-mail ainda não foram configurados pelo dono do aparelho."));
    }
    cJSON_AddStringToObject(corpo.get(), "token", g_token.c_str());
    cJSON_AddStringToObject(corpo.get(), "acao", acao);
    cJSON_AddStringToObject(corpo.get(), "versao", ASSISTENTE_VERSAO);

    char* texto = cJSON_PrintUnformatted(corpo.get());
    std::string json = texto != nullptr ? texto : "{}";
    cJSON_free(texto);

    auto resposta = Requisicao("POST", g_url, json);
    if (!resposta) {
        ESP_LOGW(TAG, "Apps Script (%s): %s", acao, resposta.error().c_str());
        return std::unexpected("Não consegui falar com o servidor da agenda: " + resposta.error());
    }
    JsonPtr raiz(cJSON_Parse(resposta->c_str()), cJSON_Delete);
    if (!raiz) {
        return std::unexpected("Resposta inválida do servidor da agenda.");
    }
    cJSON* ok = cJSON_GetObjectItem(raiz.get(), "ok");
    if (!cJSON_IsTrue(ok)) {
        cJSON* erro = cJSON_GetObjectItem(raiz.get(), "erro");
        return std::unexpected(std::string(cJSON_IsString(erro) ? erro->valuestring
                                                                 : "Erro desconhecido na agenda."));
    }
    return std::expected<JsonPtr, std::string>(std::move(raiz));
}

// Executa a ação e devolve à IA o campo "texto" da resposta.
ToolResult AcaoComTexto(const char* acao, cJSON* dados) {
    auto r = ChamarScript(acao, dados);
    if (!r) {
        return std::unexpected(r.error());
    }
    cJSON* texto = cJSON_GetObjectItem(r->get(), "texto");
    return std::string(cJSON_IsString(texto) ? texto->valuestring : "Feito.");
}

// -----------------------------------------------------------------------------
// Encerrar conversa
// -----------------------------------------------------------------------------
void TarefaEncerrarDepoisDeFalar(void*) {
    auto& app = Application::GetInstance();
    // 1) Dá um tempo para a resposta de despedida começar a tocar.
    for (int i = 0; i < 25 && app.GetDeviceState() != kDeviceStateSpeaking; ++i) {
        vTaskDelay(pdMS_TO_TICKS(100));
    }
    // 2) Deixa terminar a frase (no máximo 15 s).
    for (int i = 0; i < 150 && app.GetDeviceState() == kDeviceStateSpeaking; ++i) {
        vTaskDelay(pdMS_TO_TICKS(100));
    }
    vTaskDelay(pdMS_TO_TICKS(300));
    // 3) Fecha o canal de áudio: volta a dormir esperando o nome.
    if (app.GetDeviceState() == kDeviceStateListening) {
        app.ToggleChatState();
    }
    g_encerrando = false;
    vTaskDelete(nullptr);
}

void TarefaEncerrarAgora(void*) {
    auto& app = Application::GetInstance();
    if (app.GetDeviceState() == kDeviceStateSpeaking) {
        app.ToggleChatState();  // interrompe a fala
        for (int i = 0; i < 30 && app.GetDeviceState() == kDeviceStateSpeaking; ++i) {
            vTaskDelay(pdMS_TO_TICKS(100));
        }
    }
    if (app.GetDeviceState() == kDeviceStateListening) {
        app.ToggleChatState();  // fecha o canal
    }
    g_encerrando = false;
    vTaskDelete(nullptr);
}

void Disparar(TaskFunction_t funcao, const char* nome) {
    bool esperado = false;
    if (!g_encerrando.compare_exchange_strong(esperado, true)) {
        return;  // já há um encerramento em andamento
    }
    if (xTaskCreate(funcao, nome, 3072, nullptr, 3, nullptr) != pdPASS) {
        g_encerrando = false;
    }
}

// -----------------------------------------------------------------------------
// Tarefa de fundo: lembretes, sinal de vida e atualização remota
// -----------------------------------------------------------------------------
void VerificarLembretes() {
    // Junto com o "sinal de vida" vai o nível do microfone, para o painel
    // mostrar se ele está ouvindo (diagnóstico à distância).
    cJSON* dados = cJSON_CreateObject();
    const int pico = g_mic_pico.exchange(kSemSom);
    // Números inteiros (dB): o printf deste firmware não formata casas decimais.
    cJSON_AddNumberToObject(dados, "mic_pico", pico / 10);
    cJSON_AddNumberToObject(dados, "mic_fundo", g_mic_fundo.load() / 10);
    cJSON_AddNumberToObject(dados, "toques", g_toques.exchange(0));
    cJSON_AddNumberToObject(dados, "mic_cortes", g_mic_cortes.exchange(0));
    cJSON_AddNumberToObject(dados, "mic_ajuste_db", (kDeslocamentoPadrao - g_mic_desloc.load()) * 6);
    cJSON_AddNumberToObject(dados, "wifi_rssi", WifiManager::GetInstance().GetRssi());
    cJSON_AddStringToObject(dados, "mic_canal", g_canal_direito.load() ? "direito" : "esquerdo");
    auto r = ChamarScript("pendentes", dados);
    if (!r) {
        return;
    }
    // Configuração do modo vigia (horários e sensibilidade ficam no Apps Script)
    cJSON* vigia = cJSON_GetObjectItem(r->get(), "vigia");
    if (cJSON_IsObject(vigia)) {
        cJSON* ativo = cJSON_GetObjectItem(vigia, "ativo");
        cJSON* limiar = cJSON_GetObjectItem(vigia, "limiar");
        const bool estava = g_vigia_ativo.load();
        g_vigia_ativo = cJSON_IsTrue(ativo);
        if (cJSON_IsNumber(limiar) && limiar->valueint >= 6 && limiar->valueint <= 40) {
            g_vigia_limiar_db = limiar->valueint;
        }
        if (estava != g_vigia_ativo.load()) {
            ESP_LOGI(TAG, "Modo vigia %s (limiar %d dB)", g_vigia_ativo.load() ? "LIGADO" : "desligado",
                     g_vigia_limiar_db.load());
        }
    }
    // Ganho do microfone, ajustável à distância (MIC_AJUSTE_DB no Apps Script).
    cJSON* mic = cJSON_GetObjectItem(r->get(), "mic");
    if (cJSON_IsObject(mic)) {
        cJSON* ajuste = cJSON_GetObjectItem(mic, "ajuste_db");
        if (cJSON_IsNumber(ajuste)) {
            int desloc = kDeslocamentoPadrao - ajuste->valueint / 6;
            desloc = desloc < 10 ? 10 : (desloc > 15 ? 15 : desloc);
            if (desloc != g_mic_desloc.load()) {
                g_mic_desloc = desloc;
                Settings(kNvs, true).SetInt("mic_desloc", desloc);
                ESP_LOGI(TAG, "Ganho do microfone ajustado: %d dB", (kDeslocamentoPadrao - desloc) * 6);
            }
        }
    }
    // Próximo lembrete do dia (campo opcional; aparece no cartão da tela inicial).
    {
        std::string proximo;
        cJSON* p = cJSON_GetObjectItem(r->get(), "proximo");
        if (cJSON_IsString(p)) {
            proximo = p->valuestring;
        } else if (cJSON_IsObject(p)) {
            cJSON* hora = cJSON_GetObjectItem(p, "hora");
            cJSON* texto = cJSON_GetObjectItem(p, "texto");
            if (cJSON_IsString(hora)) {
                proximo = hora->valuestring;
            }
            if (cJSON_IsString(texto)) {
                proximo += (proximo.empty() ? "" : "  ") + std::string(texto->valuestring);
            }
        }
        // Compromissos de hoje (campo opcional "hoje"): ["09:00", "14:30"] ou
        // [{"hora": "09:00", ...}]. Viram marcas no anel do dia.
        std::vector<int> hoje;
        cJSON* lista = cJSON_GetObjectItem(r->get(), "hoje");
        cJSON* h = nullptr;
        if (cJSON_IsArray(lista)) {
            cJSON_ArrayForEach(h, lista) {
                cJSON* valor = cJSON_IsObject(h) ? cJSON_GetObjectItem(h, "hora") : h;
                int hh = 0, mm = 0;
                if (cJSON_IsString(valor) && sscanf(valor->valuestring, "%d:%d", &hh, &mm) == 2 &&
                    hh >= 0 && hh < 24 && mm >= 0 && mm < 60 && hoje.size() < 24) {
                    hoje.push_back(hh * 60 + mm);
                }
            }
        }
        std::lock_guard<std::mutex> trava(g_proximo_mutex);
        g_proximo = proximo;
        g_hoje = std::move(hoje);
    }
    cJSON* itens = cJSON_GetObjectItem(r->get(), "itens");
    if (!cJSON_IsArray(itens) || cJSON_GetArraySize(itens) == 0) {
        return;
    }
    std::string texto;
    cJSON* item = nullptr;
    cJSON_ArrayForEach(item, itens) {
        if (cJSON_IsString(item)) {
            if (!texto.empty()) {
                texto += "; ";
            }
            texto += item->valuestring;
        }
    }
    if (texto.empty()) {
        return;
    }
    ESP_LOGI(TAG, "Lembrete recebido: %s", texto.c_str());
    std::lock_guard<std::mutex> trava(g_avisos_mutex);
    g_avisos.push_back({texto, AgoraMs()});
}

// Fala o primeiro lembrete da fila, se o aparelho estiver em espera.
// Chamada a cada segundo pela tarefa de fundo.
void AvisarLembretePendente() {
    // Um aviso por vez: dá tempo de o anterior virar conversa antes do próximo.
    static int64_t proximo_ms = 0;
    const int64_t agora = AgoraMs();
    if (agora < proximo_ms) {
        return;
    }
    std::string texto;
    int64_t chegou_ms = 0;
    {
        std::lock_guard<std::mutex> trava(g_avisos_mutex);
        while (!g_avisos.empty() && agora - g_avisos.front().chegou_ms > kValidadeAvisoMs) {
            ESP_LOGW(TAG, "Lembrete vencido há mais de 2 h, não será falado: %s",
                     g_avisos.front().texto.c_str());
            g_avisos.erase(g_avisos.begin());
        }
        if (g_avisos.empty()) {
            return;
        }
        texto = g_avisos.front().texto;
        chegou_ms = g_avisos.front().chegou_ms;
        g_avisos.erase(g_avisos.begin());
    }
    proximo_ms = agora + 30 * 1000;
    Application::GetInstance().Schedule([texto, chegou_ms]() {
        auto& app = Application::GetInstance();
        if (app.GetDeviceState() != kDeviceStateIdle) {
            // Ficou ocupada entre a checagem e agora: volta para a frente da fila.
            ESP_LOGI(TAG, "Lembrete adiado (aparelho ocupado): %s", texto.c_str());
            std::lock_guard<std::mutex> trava(g_avisos_mutex);
            g_avisos.insert(g_avisos.begin(), {texto, chegou_ms});
            return;
        }
        ESP_LOGI(TAG, "Lembrete: %s", texto.c_str());
        g_silencio_ate_ms = static_cast<uint32_t>(AgoraMs() + 5000);  // o próprio aviso não conta
        app.Alert(kStatusLembrete, texto.c_str(), "winking", Lang::Sounds::OGG_POPUP);
#if LEMBRETE_FALADO
        // Pede para a IA falar o lembrete em voz alta (uma frase curta).
        app.WakeWordInvoke("[Aviso automático do aparelho, não é a usuária falando] "
                           "Chegou a hora do lembrete: " + texto +
                           ". Avise a usuária em uma única frase curta e gentil.");
#endif
    });
}

void VerificarAtualizacao() {
    auto r = Requisicao("GET", g_ota_url, "");
    if (!r) {
        ESP_LOGW(TAG, "Manifesto OTA: %s", r.error().c_str());
        return;
    }
    JsonPtr raiz(cJSON_Parse(r->c_str()), cJSON_Delete);
    if (!raiz) {
        return;
    }
    cJSON* versao = cJSON_GetObjectItem(raiz.get(), "versao");
    cJSON* url = cJSON_GetObjectItem(raiz.get(), "url");
    if (!cJSON_IsString(versao) || !cJSON_IsString(url)) {
        return;
    }
    std::string nova = versao->valuestring;
    std::string endereco = url->valuestring;
    // Só atualiza para um número MAIOR: um firmware de instalação mais novo,
    // gravado por USB, nunca é "rebaixado" pela atualização remota.
    if (nova.empty() || std::atoi(nova.c_str()) <= std::atoi(ASSISTENTE_VERSAO)) {
        return;
    }
    {
        Settings settings(kNvs, true);
        if (settings.GetString("ota_bloq") == nova) {
            return;  // esta versão já falhou uma vez neste aparelho
        }
        settings.SetString("ota_tent", nova);
    }
    ESP_LOGI(TAG, "Atualização remota: %s -> %s", ASSISTENTE_VERSAO, nova.c_str());
    Application::GetInstance().Schedule([nova, endereco]() {
        auto& app = Application::GetInstance();
        if (app.GetDeviceState() != kDeviceStateIdle) {
            Settings(kNvs, true).EraseKey("ota_tent");
            return;
        }
        if (!app.UpgradeFirmware(endereco, nova)) {
            // Falhou o download: tenta de novo no próximo ciclo.
            Settings(kNvs, true).EraseKey("ota_tent");
        }
        // Se deu certo, o aparelho reinicia sozinho.
    });
}

void AvisarBarulho() {
    cJSON* dados = cJSON_CreateObject();
    cJSON_AddNumberToObject(dados, "pico", g_barulho_pico.load() / 10);
    cJSON_AddNumberToObject(dados, "fundo", g_mic_fundo.load() / 10);
    cJSON_AddNumberToObject(dados, "duracao_ms", g_barulho_duracao_ms.load());
    auto r = ChamarScript("barulho", dados);
    ESP_LOGI(TAG, "Barulho no modo vigia (pico %d dB): %s", g_barulho_pico.load() / 10,
             r ? "avisado" : r.error().c_str());
}

void TarefaVigia(void*) {
    vTaskDelay(pdMS_TO_TICKS(45 * 1000));  // deixa o aparelho terminar de ligar
    constexpr int kMinutos = INTERVALO_VERIFICACAO_MIN > 0 ? INTERVALO_VERIFICACAO_MIN : 2;
    constexpr uint32_t kSegundosPorCiclo = kMinutos * 60;
    constexpr uint32_t kCiclosOta = (kHorasEntreAtualizacoes * 60) / kMinutos;
    constexpr int64_t kIntervaloBarulhoMs = 5 * 60 * 1000;  // no máximo 1 aviso a cada 5 min
    uint32_t segundo = 0;
    uint32_t ciclo = 0;
    int64_t ultimo_barulho_ms = -kIntervaloBarulhoMs;
    while (true) {
        auto& app = Application::GetInstance();
        const bool ocioso = app.GetDeviceState() == kDeviceStateIdle;
        g_ocioso = ocioso;

        if (g_barulho_pendente.exchange(false) && ocioso && g_vigia_ativo.load() && !g_url.empty()) {
            const int64_t agora = AgoraMs();
            if (agora - ultimo_barulho_ms >= kIntervaloBarulhoMs) {
                ultimo_barulho_ms = agora;
                AvisarBarulho();
            }
        }

        if (segundo % 10 == 0) {
            ESP_LOGI(TAG, "Microfone: agora %d dB | fundo %d dB | canal %s (esq %d, dir %d) | vigia %s",
                     g_mic_atual.load() / 10, g_mic_fundo.load() / 10,
                     g_canal_direito.load() ? "DIREITO" : "esquerdo", g_canal_esq.load(), g_canal_dir.load(),
                     g_vigia_ativo.load() ? "ligado" : "desligado");
        }

        if (ocioso) {
            AvisarLembretePendente();
        }

        if (segundo % kSegundosPorCiclo == 0 && ocioso) {
            if (!g_url.empty()) {
                VerificarLembretes();  // também serve de "sinal de vida"
            }
            if (!g_ota_url.empty() && (ciclo % kCiclosOta) == 0) {
                VerificarAtualizacao();
            }
            ++ciclo;
        }
        ++segundo;
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}

void LembrarValor(Settings& settings, const char* chave, const char* compilado, std::string& destino) {
    if (compilado != nullptr && std::strlen(compilado) > 0) {
        settings.SetString(chave, compilado);
    }
    destino = settings.GetString(chave);
}

void CadastrarWifi(const char* ssid, const char* senha) {
    if (ssid == nullptr || std::strlen(ssid) == 0) {
        return;
    }
    auto& ssids = SsidManager::GetInstance();
    for (const auto& item : ssids.GetSsidList()) {
        if (item.ssid == ssid) {
            return;
        }
    }
    ssids.AddSsid(ssid, senha);
    ESP_LOGI(TAG, "Wi-Fi pré-configurado: %s", ssid);
}

}  // namespace

// =============================================================================

void Inicializar() {
    Settings settings(kNvs, true);

    // Firmware de instalação traz os segredos; o de atualização remota vem vazio
    // e continua usando o que já está guardado na memória.
    LembrarValor(settings, "gas_url", APPS_SCRIPT_URL, g_url);
    LembrarValor(settings, "gas_token", APPS_SCRIPT_TOKEN, g_token);
    LembrarValor(settings, "ota_url", OTA_MANIFESTO_URL, g_ota_url);

    // Resultado da última atualização remota
    std::string tentativa = settings.GetString("ota_tent");
    if (!tentativa.empty()) {
        if (tentativa != ASSISTENTE_VERSAO) {
            ESP_LOGW(TAG, "Atualização %s falhou e voltou à versão anterior", tentativa.c_str());
            settings.SetString("ota_bloq", tentativa);
        }
        settings.EraseKey("ota_tent");
    }

    {
        const int desloc = settings.GetInt("mic_desloc", kDeslocamentoPadrao);
        g_mic_desloc = (desloc >= 10 && desloc <= 15) ? desloc : kDeslocamentoPadrao;
    }

    CadastrarWifi(WIFI_1_SSID, WIFI_1_SENHA);
    CadastrarWifi(WIFI_2_SSID, WIFI_2_SENHA);

    ESP_LOGI(TAG, "Versão %s | agenda: %s | atualização remota: %s", ASSISTENTE_VERSAO,
             g_url.empty() ? "não" : "sim", g_ota_url.empty() ? "não" : "sim");
}

void RegistrarFerramentas() {
    auto& mcp = McpServer::GetInstance();

    mcp.AddTool(
        "self.conversa.encerrar",
        "Encerra a conversa e volta a dormir (o aparelho para de ouvir até chamarem o nome dele de novo). "
        "Chame IMEDIATAMENTE quando a usuária: disser que não é com você; disser tchau, até logo, obrigado "
        "é só isso, pode dormir, pode parar, silêncio; ou quando a fala que você ouviu claramente foi para "
        "outra pessoa da sala, for um barulho, TV ou conversa paralela. Depois de chamar, responda no "
        "máximo com 'Tá bom.' ou não diga nada.",
        PropertyList(), [](const PropertyList&) -> ToolResult {
            Disparar(TarefaEncerrarDepoisDeFalar, "encerrar_conv");
            return std::string("Conversa encerrada. Não diga mais nada além de, no máximo, 'Tá bom.'");
        });

    mcp.AddTool(
        "self.agenda.data_hora_atual",
        "Informa a data, o dia da semana e a hora atuais no horário de Brasília. Use antes de criar "
        "lembretes com datas relativas (amanhã, sexta que vem) se você não tiver certeza da data de hoje.",
        PropertyList(), [](const PropertyList&) -> ToolResult { return AcaoComTexto("agora", nullptr); });

    mcp.AddTool(
        "self.agenda.enviar_email",
        "Envia um e-mail para a usuária (o endereço já está configurado; nunca pergunte o e-mail). Use "
        "quando ela pedir para mandar, anotar, guardar ou imprimir algo: receitas, listas de compras, "
        "textos, resumos, explicações, roteiros. Escreva o conteúdo COMPLETO e bem organizado, em "
        "português, em texto simples: um item por linha, listas começando com '- ', passos numerados "
        "'1. ', títulos curtos terminando com ':'. Não leia o conteúdo em voz alta: depois de enviar, "
        "confirme em uma frase curta.",
        PropertyList({Property("assunto", kPropertyTypeString).SetMaxLength(120),
                      Property("conteudo", kPropertyTypeString).SetMaxLength(6000)}),
        [](const PropertyList& p) -> ToolResult {
            cJSON* dados = cJSON_CreateObject();
            cJSON_AddStringToObject(dados, "assunto", p["assunto"].value<std::string>().c_str());
            cJSON_AddStringToObject(dados, "conteudo", p["conteudo"].value<std::string>().c_str());
            return AcaoComTexto("email", dados);
        });

    mcp.AddTool(
        "self.agenda.criar_lembrete",
        "Cria um lembrete ou compromisso na agenda da usuária. Na hora marcada ela recebe um e-mail e o "
        "aparelho avisa com som e voz. Informe 'data_hora' no formato AAAA-MM-DD HH:MM (horário de "
        "Brasília) OU 'daqui_minutos' para pedidos relativos (ex.: 'daqui a meia hora' = 30). Se ela não "
        "disser o horário, pergunte antes de criar. Confirme numa frase curta usando o texto devolvido.",
        PropertyList({Property("descricao", kPropertyTypeString).SetMaxLength(300),
                      Property("data_hora", kPropertyTypeString, std::string("")),
                      Property("daqui_minutos", kPropertyTypeInteger, 0, 0, 525600)}),
        [](const PropertyList& p) -> ToolResult {
            cJSON* dados = cJSON_CreateObject();
            cJSON_AddStringToObject(dados, "descricao", p["descricao"].value<std::string>().c_str());
            cJSON_AddStringToObject(dados, "data_hora", p["data_hora"].value<std::string>().c_str());
            cJSON_AddNumberToObject(dados, "daqui_minutos", p["daqui_minutos"].value<int>());
            return AcaoComTexto("lembrete", dados);
        });

    mcp.AddTool(
        "self.agenda.consultar",
        "Lista os próximos lembretes e compromissos da agenda. Use quando ela perguntar o que tem hoje, "
        "amanhã ou na semana, ou o que são as marcas no anel do relógio da tela (cada marca é um "
        "compromisso de hoje, na posição do horário). Resuma em poucas frases; se forem muitos, ofereça mandar por e-mail.",
        PropertyList({Property("dias", kPropertyTypeInteger, 7, 1, 60)}),
        [](const PropertyList& p) -> ToolResult {
            cJSON* dados = cJSON_CreateObject();
            cJSON_AddNumberToObject(dados, "dias", p["dias"].value<int>());
            return AcaoComTexto("agenda", dados);
        });

    mcp.AddTool(
        "self.agenda.cancelar_lembrete",
        "Cancela um lembrete futuro. Informe um trecho da descrição (ex.: 'dentista', 'laboratório'). "
        "Se houver mais de um parecido, o sistema cancela o mais próximo e avisa.",
        PropertyList({Property("trecho", kPropertyTypeString).SetMaxLength(120)}),
        [](const PropertyList& p) -> ToolResult {
            cJSON* dados = cJSON_CreateObject();
            cJSON_AddStringToObject(dados, "trecho", p["trecho"].value<std::string>().c_str());
            return AcaoComTexto("cancelar", dados);
        });

    RegistrarFerramentasInternet();
    RegistrarFerramentaServo();
}

void IniciarVigia() {
    // Pilha em RAM interna: a tarefa grava na NVS (memória flash).
    xTaskCreatePinnedToCore(TarefaVigia, "assistente_vigia", 10240, nullptr, 2, nullptr, 0);
    IniciarServo();
}

void EncerrarConversaAgora() {
    Disparar(TarefaEncerrarAgora, "encerrar_agora");
}

void RegistrarToque() {
    g_toques.fetch_add(1, std::memory_order_relaxed);
}

// Chamado pela tarefa de áudio a cada leitura do microfone (~10 ms).
// Precisa ser rápido: só contas simples, nada de rede nem memória.
// Nenhum áudio é guardado ou enviado: só o NÍVEL do som.
void InformarCanais(float energia_esquerda, float energia_direita, bool usando_direito) {
    g_canal_esq.store(static_cast<int>(energia_esquerda), std::memory_order_relaxed);
    g_canal_dir.store(static_cast<int>(energia_direita), std::memory_order_relaxed);
    const bool antes = g_canal_direito.exchange(usando_direito, std::memory_order_relaxed);
    if (antes != usando_direito) {
        ESP_LOGW(TAG, "Microfone: usando o canal %s (confira o pino L/R do INMP441 no GND)",
                 usando_direito ? "DIREITO" : "esquerdo");
    }
}

std::string ProximoLembrete() {
    std::lock_guard<std::mutex> trava(g_proximo_mutex);
    return g_proximo;
}

std::vector<int> CompromissosHoje() {
    std::lock_guard<std::mutex> trava(g_proximo_mutex);
    return g_hoje;
}

bool SomAgora() {
    const int atual = g_mic_atual;
    const int fundo = g_mic_fundo;
    return atual > -500 && atual > fundo + 120;  // mais de 12 dB acima do fundo e acima de -50 dBFS
}

std::string EnderecoRepositorio() {
    // .../ota/manifest.json (tela redonda) ou .../ota/manifest-<tela>.json (outras telas)
    const size_t pos = g_ota_url.rfind("/ota/manifest");
    if (pos == std::string::npos || !g_ota_url.ends_with(".json")) {
        return "";
    }
    return g_ota_url.substr(0, pos);
}

int DeslocamentoMic() {
    return g_mic_desloc.load(std::memory_order_relaxed);
}

void MedirSom(const int16_t* amostras, int quantidade, int cortes) {
    if (amostras == nullptr || quantidade <= 0) {
        return;
    }
    if (cortes > 0) {
        g_mic_cortes.fetch_add(cortes, std::memory_order_relaxed);
    }
    int64_t soma = 0;
    for (int i = 0; i < quantidade; ++i) {
        const int32_t v = amostras[i];
        soma += v * v;
    }
    const float media = static_cast<float>(soma) / static_cast<float>(quantidade);
    const float db = media >= 1.0f ? 10.0f * log10f(media / (32767.0f * 32767.0f)) : -96.0f;
    const int db10 = static_cast<int>(db * 10.0f);
    g_mic_atual.store(db10, std::memory_order_relaxed);
    if (db10 > g_mic_pico.load(std::memory_order_relaxed)) {
        g_mic_pico.store(db10, std::memory_order_relaxed);
    }

    // Ruído de fundo: desce rápido quando fica silêncio e sobe bem devagar,
    // para um ruído contínuo (ventilador, ar-condicionado) virar o "normal".
    static float fundo = 0.0f;
    static bool fundo_iniciado = false;
    if (!fundo_iniciado) {
        fundo = db;
        fundo_iniciado = true;
    } else if (db < fundo) {
        fundo += (db - fundo) * 0.01f;
    } else if (db < fundo + 6.0f) {
        fundo += (db - fundo) * 0.002f;
    } else {
        fundo += (db - fundo) * 0.0002f;
    }
    g_mic_fundo.store(static_cast<int>(fundo * 10.0f), std::memory_order_relaxed);

    // Modo vigia: barulho = som bem acima do fundo somando pelo menos 0,3 s
    // dentro de uma janela de 3 s (vozes, passos, objetos; um estalo isolado não conta).
    constexpr float kMinimoAbsolutoDb = -50.0f;
    constexpr int kQuadrosParaDisparar = 30;
    constexpr uint32_t kJanelaMs = 3000;
    static uint32_t janela_inicio = 0;
    static int quadros_altos = 0;
    static int pico_janela = kSemSom;
    static bool disparou = false;

    const uint32_t agora = static_cast<uint32_t>(AgoraMs());
    const bool em_silencio =
        static_cast<int32_t>(agora - g_silencio_ate_ms.load(std::memory_order_relaxed)) < 0;
    if (!g_vigia_ativo.load(std::memory_order_relaxed) || !g_ocioso.load(std::memory_order_relaxed) ||
        em_silencio) {
        quadros_altos = 0;
        disparou = false;
        return;
    }
    if (agora - janela_inicio > kJanelaMs) {
        janela_inicio = agora;
        quadros_altos = 0;
        pico_janela = kSemSom;
        disparou = false;
    }
    const float limiar = fundo + static_cast<float>(g_vigia_limiar_db.load(std::memory_order_relaxed));
    if (db > limiar && db > kMinimoAbsolutoDb) {
        ++quadros_altos;
        if (db10 > pico_janela) {
            pico_janela = db10;
        }
    }
    if (!disparou && quadros_altos >= kQuadrosParaDisparar) {
        disparou = true;
        g_barulho_pico.store(pico_janela, std::memory_order_relaxed);
        g_barulho_duracao_ms.store(quadros_altos * 10, std::memory_order_relaxed);
        g_barulho_pendente.store(true, std::memory_order_release);
    }
}

}  // namespace assistente
