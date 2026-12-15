// Placa "assistente-amiga": ESP32-S3 N16R8 + INMP441 + MAX98357A + tela GC9A01 redonda
// (padrão) ou GMT020-02 2,0" ST7789 240x320 (ASSISTENTE_TELA no gerado.h).
// Derivada de boards/bread-compact-wifi-lcd, com:
//  - tela redonda GC9A01 sem pino de luz de fundo
//  - sensor de toque (toque = falar/parar, segurar = encerrar), lido de um jeito
//    que funciona com qualquer módulo: TTP223 momentâneo, liga/desliga (trava),
//    saída que vai a 3V3 ou que vai ao GND
//  - ferramentas extras (e-mail, agenda, encerrar conversa, atualização remota)

#include "wifi_board.h"
#include "codecs/no_audio_codec.h"
#include "display/lcd_display.h"
#include "application.h"
#include "button.h"
#include "config.h"
#include "led/single_led.h"
#include "ferramentas.h"
#include "assets/lang_config.h"

// Telas geradas pelo LVGL Pro a partir de assistente/ui_lvglpro/*.xml.
#ifndef LV_LVGL_H_INCLUDE_SIMPLE
#define LV_LVGL_H_INCLUDE_SIMPLE
#endif
#include "assistente_ui.h"

#include <driver/gpio.h>
#include <driver/i2s_std.h>
#include <esp_log.h>
#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <esp_lcd_panel_io.h>
#include <esp_lcd_panel_ops.h>
#include <esp_lcd_panel_vendor.h>
#include <driver/spi_common.h>
#include "esp_lcd_gc9a01.h"

#include <wifi_manager.h>

#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <string>
#include <vector>

#define TAG "AssistenteBoard"

// Mesmo codec do padrão (INMP441 + MAX98357A), com estas diferenças na leitura
// do microfone:
//  - lê os DOIS canais do I2S e usa sozinho o que tem som. Assim funciona mesmo
//    se o pino L/R do INMP441 estiver no 3V3, solto ou com mau contato (nesse
//    caso o som vem pelo canal direito e o firmware original só ouvia silêncio);
//  - ganho ajustável à distância (deslocamento de bits; 12 = igual ao padrão);
//  - mede o nível, conta saturações e informa o canal usado (painel e logs);
//  - clock do microfone com força de saída menor, para fios longos não "tocarem".
class CodecComMedidor : public NoAudioCodecSimplex {
public:
    CodecComMedidor(int input_sample_rate, int output_sample_rate, gpio_num_t spk_bclk,
                    gpio_num_t spk_ws, gpio_num_t spk_dout, gpio_num_t mic_sck,
                    gpio_num_t mic_ws, gpio_num_t mic_din)
        : NoAudioCodecSimplex(input_sample_rate, output_sample_rate, spk_bclk, spk_ws, spk_dout,
                              mic_sck, mic_ws, mic_din) {
        i2s_std_slot_config_t slot = {};
        slot.data_bit_width = I2S_DATA_BIT_WIDTH_32BIT;
        slot.slot_bit_width = I2S_SLOT_BIT_WIDTH_AUTO;
        slot.slot_mode = I2S_SLOT_MODE_STEREO;
        slot.slot_mask = I2S_STD_SLOT_BOTH;
        slot.ws_width = I2S_DATA_BIT_WIDTH_32BIT;
        slot.ws_pol = false;
        slot.bit_shift = true;
#if SOC_I2S_HW_VERSION_2
        slot.left_align = true;
        slot.big_endian = false;
        slot.bit_order_lsb = false;
#endif
        const esp_err_t err = i2s_channel_reconfig_std_slot(rx_handle_, &slot);
        estereo_ = (err == ESP_OK);
        ESP_LOGI("CodecComMedidor", "Microfone em modo %s", estereo_ ? "dois canais (automatico)" : "canal esquerdo");
        gpio_set_drive_capability(mic_sck, GPIO_DRIVE_CAP_1);
        gpio_set_drive_capability(mic_ws, GPIO_DRIVE_CAP_1);
    }

protected:
    int Read(int16_t* dest, int samples) override {
        const int por_amostra = estereo_ ? 2 : 1;
        if (static_cast<int>(bruto_.size()) < samples * por_amostra) {
            bruto_.resize(samples * por_amostra);
        }
        size_t bytes_lidos = 0;
        if (i2s_channel_read(rx_handle_, bruto_.data(), samples * por_amostra * sizeof(int32_t),
                             &bytes_lidos, 200) != ESP_OK) {
            return 0;
        }
        const int lidas = static_cast<int>(bytes_lidos / (sizeof(int32_t) * por_amostra));
        if (lidas <= 0) {
            return 0;
        }

        // Energia de cada canal neste pedacinho (só para escolher o canal).
        if (estereo_) {
            int64_t e_esq = 0, e_dir = 0;
            for (int i = 0; i < lidas; ++i) {
                const int64_t l = bruto_[2 * i] >> 16, r = bruto_[2 * i + 1] >> 16;
                e_esq += l < 0 ? -l : l;
                e_dir += r < 0 ? -r : r;
            }
            media_esq_ += (static_cast<float>(e_esq) / lidas - media_esq_) * 0.02f;
            media_dir_ += (static_cast<float>(e_dir) / lidas - media_dir_) * 0.02f;
            // Troca de canal só com folga clara (3x), para não ficar pulando.
            if (!usa_direito_ && media_dir_ > 3.0f * media_esq_ + 0.5f) {
                usa_direito_ = true;
            } else if (usa_direito_ && media_esq_ > 3.0f * media_dir_ + 0.5f) {
                usa_direito_ = false;
            }
            assistente::InformarCanais(media_esq_, media_dir_, usa_direito_);
        }

        const int desloc = assistente::DeslocamentoMic();
        const int deslocamento_canal = estereo_ ? (usa_direito_ ? 1 : 0) : 0;
        int cortes = 0;
        for (int i = 0; i < lidas; ++i) {
            int32_t v = bruto_[por_amostra * i + deslocamento_canal] >> desloc;
            if (v > INT16_MAX) {
                v = INT16_MAX;
                ++cortes;
            } else if (v < -INT16_MAX) {
                v = -INT16_MAX;
                ++cortes;
            }
            dest[i] = static_cast<int16_t>(v);
        }
        assistente::MedirSom(dest, lidas, cortes);
        return lidas;
    }

private:
    std::vector<int32_t> bruto_;  // usado só pela tarefa de áudio
    bool estereo_ = false;
    bool usa_direito_ = false;
    float media_esq_ = 0.0f;
    float media_dir_ = 0.0f;
};

// -----------------------------------------------------------------------------
// Tela redonda. Duas partes:
//  1) O layout padrão do XiaoZhi (pensado para tela quadrada) é ajustado para
//     caber no círculo de 240 px. Ele continua sendo usado enquanto a IA fala,
//     em avisos de erro, configuração de Wi-Fi e atualização.
//  2) Telas próprias feitas no LVGL Pro (assistente/ui_lvglpro), trocadas
//     conforme o estado do aparelho:
//       em espera          -> tela_inicio   (relógio, data, anel do dia, próximo lembrete)
//       ouvindo            -> tela_ouvindo  (microfone com ondas)
//       hora do lembrete   -> tela_lembrete (até ela falar com a assistente ou 10 min)
// -----------------------------------------------------------------------------
class TelaRedonda : public SpiLcdDisplay {
public:
    using SpiLcdDisplay::SpiLcdDisplay;

    void SetupUI() override {
        SpiLcdDisplay::SetupUI();
        DisplayLockGuard lock(this);
        if (DISPLAY_REDONDO) {
            AjustarLayoutPadrao();  // a tela retangular usa o layout padrão como está
        }
        CriarTelasProprias();
        Atualizar(true);
    }

    void SetStatus(const char* status) override {
        SpiLcdDisplay::SetStatus(status);
        if (status == nullptr) {
            return;
        }
        DisplayLockGuard lock(this);
        const auto estado = Application::GetInstance().GetDeviceState();
        if (strcmp(status, assistente::kStatusLembrete) == 0) {
            lembrete_ativo_ = true;
            lembrete_desde_ms_ = esp_timer_get_time() / 1000;
            alerta_ativo_ = false;
        } else {
            // Títulos normais: relógio, "Em espera", "Conectando", "Ouvindo",
            // "Falando". Qualquer outro é um aviso (erro, ativação, atualização)
            // e fica no layout padrão até o próximo título normal.
            alerta_ativo_ = !(EhHora(status) || strcmp(status, Lang::Strings::STANDBY) == 0 ||
                              strcmp(status, Lang::Strings::CONNECTING) == 0 ||
                              strcmp(status, Lang::Strings::LISTENING) == 0 ||
                              strcmp(status, Lang::Strings::SPEAKING) == 0);
        }
        if (estado == kDeviceStateListening) {
            lembrete_ativo_ = false;  // ela já está falando com a assistente
        }
        Atualizar(true);
    }

    void SetChatMessage(const char* role, const char* content) override {
        SpiLcdDisplay::SetChatMessage(role, content);
        // No Alert() do lembrete, a mensagem "system" é o texto do lembrete.
        if (lembrete_ativo_ && role != nullptr && content != nullptr && content[0] != '\0' &&
            strcmp(role, "system") == 0) {
            DisplayLockGuard lock(this);
            MostrarTextoLembrete(content);
        }
    }

    void UpdateStatusBar(bool update_all = false) override {
        SpiLcdDisplay::UpdateStatusBar(update_all);
        DisplayLockGuard lock(this);
        if (lembrete_ativo_ && esp_timer_get_time() / 1000 - lembrete_desde_ms_ > 10 * 60 * 1000) {
            lembrete_ativo_ = false;  // ninguém respondeu: volta ao relógio depois de 10 min
        }
        Atualizar(update_all);
    }

    // O SetTheme padrão muda o fundo e a fonte da tela ATIVA. Aplica sempre no
    // layout padrão, para não estragar as telas próprias.
    void SetTheme(Theme* theme) override {
        DisplayLockGuard lock(this);
        lv_obj_t* atual = lv_screen_active();
        if (tela_padrao_ != nullptr && atual != tela_padrao_) {
            lv_screen_load(tela_padrao_);
        }
        SpiLcdDisplay::SetTheme(theme);
        if (atual != nullptr && lv_screen_active() != atual) {
            lv_screen_load(atual);
        }
    }

private:
    lv_obj_t* tela_padrao_ = nullptr;
    lv_obj_t* tela_inicio_ = nullptr;
    lv_obj_t* tela_ouvindo_ = nullptr;
    lv_obj_t* tela_lembrete_ = nullptr;
    // Partes que mudam (nomes definidos no XML)
    lv_obj_t* hora_ = nullptr;
    lv_obj_t* data_ = nullptr;
    lv_obj_t* anel_dia_ = nullptr;
    lv_obj_t* wifi_ = nullptr;
    lv_obj_t* cartao_ = nullptr;
    lv_obj_t* texto_cartao_ = nullptr;
    lv_obj_t* titulo_lembrete_ = nullptr;
    lv_obj_t* quando_lembrete_ = nullptr;

    bool lembrete_ativo_ = false;
    bool alerta_ativo_ = false;
    int64_t lembrete_desde_ms_ = 0;
    int ultimo_minuto_ = -1;
    std::string ultimo_cartao_;

    static bool EhHora(const char* s) {
        return strlen(s) == 5 && isdigit((unsigned char)s[0]) && isdigit((unsigned char)s[1]) &&
               s[2] == ':' && isdigit((unsigned char)s[3]) && isdigit((unsigned char)s[4]);
    }

    void AjustarLayoutPadrao() {
        const int w = width_;
        const int h = height_;
        // Hora e status: mais para baixo e mais estreitos (cabem na curva de cima).
        if (status_bar_ != nullptr) {
            lv_obj_set_width(status_bar_, w * 56 / 100);
            lv_obj_align(status_bar_, LV_ALIGN_TOP_MID, 0, h * 8 / 100);
        }
        if (status_label_ != nullptr) {
            lv_obj_set_width(status_label_, w * 56 / 100);
            lv_obj_align(status_label_, LV_ALIGN_CENTER, 0, 0);
        }
        if (notification_label_ != nullptr) {
            lv_obj_set_width(notification_label_, w * 56 / 100);
            lv_obj_align(notification_label_, LV_ALIGN_CENTER, 0, 0);
        }
        // Ícones (Wi-Fi): logo abaixo da hora, sem a faixa de fundo.
        if (top_bar_ != nullptr) {
            lv_obj_set_width(top_bar_, w * 46 / 100);
            lv_obj_set_style_bg_opa(top_bar_, LV_OPA_TRANSP, 0);
            lv_obj_align(top_bar_, LV_ALIGN_TOP_MID, 0, h * 18 / 100);
        }
        // Texto de baixo (falas e dicas): mais para cima e mais estreito.
        if (bottom_bar_ != nullptr) {
            lv_obj_set_width(bottom_bar_, w * 68 / 100);
            lv_obj_set_style_bg_opa(bottom_bar_, LV_OPA_TRANSP, 0);
            lv_obj_align(bottom_bar_, LV_ALIGN_BOTTOM_MID, 0, -(h * 9 / 100));
        }
        if (chat_message_label_ != nullptr) {
            lv_obj_set_width(chat_message_label_, w * 64 / 100);
            lv_obj_align(chat_message_label_, LV_ALIGN_CENTER, 0, 0);
        }
        // Rosto no centro do círculo.
        if (emoji_box_ != nullptr) {
            lv_obj_align(emoji_box_, LV_ALIGN_CENTER, 0, h * 1 / 100);
        }
        ESP_LOGI(TAG, "Layout ajustado para tela redonda %dx%d", w, h);
    }

    void CriarTelasProprias() {
        tela_padrao_ = lv_screen_active();
        lv_display_t* disp = lv_obj_get_display(tela_padrao_);
        // O código gerado liga o tema "simple" do LVGL Pro. As telas são criadas
        // com ele (como no protótipo) e depois o tema do XiaoZhi volta.
        lv_theme_t* tema_xiaozhi = lv_display_get_theme(disp);
        // Escolhe as posições do LVGL Pro feitas para esta tela (redonda ou 240x320).
        assistente_ui_set_target(DISPLAY_REDONDO ? ASSISTENTE_UI_TARGET_GC9A01
                                                 : ASSISTENTE_UI_TARGET_TFT20);
        assistente_ui_init(nullptr);
        tela_inicio_ = tela_inicio_create();
        tela_ouvindo_ = tela_ouvindo_create();
        tela_lembrete_ = tela_lembrete_create();
        lv_display_set_theme(disp, tema_xiaozhi);
        if (tela_inicio_ == nullptr || tela_ouvindo_ == nullptr || tela_lembrete_ == nullptr) {
            ESP_LOGE(TAG, "Telas LVGL Pro não foram criadas; usando só o layout padrão");
            tela_inicio_ = tela_ouvindo_ = tela_lembrete_ = nullptr;
            return;
        }

        hora_ = lv_obj_find_by_name(tela_inicio_, "hora");
        data_ = lv_obj_find_by_name(tela_inicio_, "data");
        anel_dia_ = lv_obj_find_by_name(tela_inicio_, "anel_dia");
        wifi_ = lv_obj_find_by_name(tela_inicio_, "wifi");
        cartao_ = lv_obj_find_by_name(tela_inicio_, "cartao_lembrete");
        texto_cartao_ = lv_obj_find_by_name(tela_inicio_, "texto_lembrete");
        titulo_lembrete_ = lv_obj_find_by_name(tela_lembrete_, "titulo");
        quando_lembrete_ = lv_obj_find_by_name(tela_lembrete_, "quando");

        // Textos de exemplo do protótipo saem; o cartão só aparece com lembrete.
        if (hora_ != nullptr) lv_label_set_text(hora_, "--:--");
        if (data_ != nullptr) lv_label_set_text(data_, "");
        if (anel_dia_ != nullptr) lv_arc_set_value(anel_dia_, 0);
        if (cartao_ != nullptr) lv_obj_add_flag(cartao_, LV_OBJ_FLAG_HIDDEN);
        if (texto_cartao_ != nullptr) {
            // Texto longo vira "..." em vez de sair do círculo.
            lv_label_set_long_mode(texto_cartao_, LV_LABEL_LONG_MODE_DOTS);
            lv_obj_set_style_max_width(texto_cartao_, width_ * 60 / 100, 0);
        }
        if (titulo_lembrete_ != nullptr) {
            // No máximo duas linhas.
            const lv_font_t* fonte = lv_obj_get_style_text_font(titulo_lembrete_, LV_PART_MAIN);
            lv_label_set_long_mode(titulo_lembrete_, LV_LABEL_LONG_MODE_DOTS);
            lv_obj_set_style_max_height(titulo_lembrete_, lv_font_get_line_height(fonte) * 2, 0);
        }
        ESP_LOGI(TAG, "Telas LVGL Pro criadas");
    }

    void MostrarTextoLembrete(const char* texto) {
        if (titulo_lembrete_ != nullptr) {
            lv_label_set_text(titulo_lembrete_, texto);
        }
        if (quando_lembrete_ != nullptr) {
            time_t agora = time(nullptr);
            struct tm tm_agora;
            localtime_r(&agora, &tm_agora);
            char quando[16];
            if (tm_agora.tm_year >= 2025 - 1900) {
                strftime(quando, sizeof(quando), "às %H:%M", &tm_agora);
            } else {
                quando[0] = '\0';
            }
            lv_label_set_text(quando_lembrete_, quando);
        }
    }

    void AtualizarInicio(bool forcar) {
        time_t agora = time(nullptr);
        struct tm tm_agora;
        localtime_r(&agora, &tm_agora);
        const bool hora_certa = tm_agora.tm_year >= 2025 - 1900;
        const int minuto = hora_certa ? tm_agora.tm_hour * 60 + tm_agora.tm_min : -2;
        if (forcar || minuto != ultimo_minuto_) {
            ultimo_minuto_ = minuto;
            static const char* const kDias[] = {"domingo", "segunda", "terça", "quarta",
                                                "quinta", "sexta", "sábado"};
            static const char* const kMeses[] = {"jan", "fev", "mar", "abr", "mai", "jun",
                                                 "jul", "ago", "set", "out", "nov", "dez"};
            char hora[8] = "--:--";
            char data[40] = "";
            if (hora_certa) {
                strftime(hora, sizeof(hora), "%H:%M", &tm_agora);
                snprintf(data, sizeof(data), "%s, %d de %s", kDias[tm_agora.tm_wday],
                         tm_agora.tm_mday, kMeses[tm_agora.tm_mon]);
            }
            if (hora_ != nullptr) lv_label_set_text(hora_, hora);
            if (data_ != nullptr) lv_label_set_text(data_, data);
            if (anel_dia_ != nullptr) lv_arc_set_value(anel_dia_, hora_certa ? minuto * 100 / 1440 : 0);
        }
        if (wifi_ != nullptr) {
            // Ícone apagado quando o Wi-Fi caiu.
            const bool conectado = WifiManager::GetInstance().IsConnected();
            lv_obj_set_style_image_opa(wifi_, conectado ? LV_OPA_COVER : LV_OPA_30, 0);
        }
        const std::string proximo = assistente::ProximoLembrete();
        if (forcar || proximo != ultimo_cartao_) {
            ultimo_cartao_ = proximo;
            if (cartao_ != nullptr && texto_cartao_ != nullptr) {
                lv_label_set_text(texto_cartao_, proximo.c_str());
                lv_obj_set_flag(cartao_, LV_OBJ_FLAG_HIDDEN, proximo.empty());
            }
        }
    }

    // Escolhe a tela pelo estado do aparelho. Chamar com a tela travada.
    void Atualizar(bool forcar) {
        if (tela_padrao_ == nullptr || tela_inicio_ == nullptr) {
            return;  // telas próprias indisponíveis: só o layout padrão
        }
        const auto estado = Application::GetInstance().GetDeviceState();
        lv_obj_t* destino = tela_padrao_;
        if (lembrete_ativo_) {
            destino = tela_lembrete_;
        } else if (estado == kDeviceStateIdle && !alerta_ativo_) {
            destino = tela_inicio_;
        } else if (estado == kDeviceStateListening) {
            destino = tela_ouvindo_;
        }
        if (destino == tela_inicio_) {
            AtualizarInicio(forcar);
        }
        if (lv_screen_active() != destino) {
            lv_screen_load(destino);
        }
    }
};

// -----------------------------------------------------------------------------
// Sensor de toque universal. Em vez de supor como o módulo funciona, a placa
// observa o pino a cada 20 ms e aprende sozinha:
//  - nível de repouso = como o pino fica sem ninguém tocar (alto ou baixo);
//  - modo momentâneo: o nível muda enquanto o dedo está encostado;
//      toque curto = falar/parar, segurar 1,5 s = encerrar a conversa;
//  - modo liga/desliga (trava): cada toque inverte o nível e ele fica assim;
//      cada mudança = um toque. É detectado quando o nível fica "tocado" por 6 s.
// O pino usa pull-up interno: funciona com saída push-pull e com saída que só
// puxa para o GND (comum nos módulos de vidro com LED que muda de cor).
// -----------------------------------------------------------------------------
namespace toque {

int64_t AgoraMs() {
    return esp_timer_get_time() / 1000;
}

void Clique() {
    ESP_LOGI(TAG, "Toque: clique");
    Application::GetInstance().ToggleChatState();
}

void Tarefa(void*) {
    const gpio_num_t pino = TOUCH_BUTTON_GPIO;
    gpio_config_t io = {};
    io.pin_bit_mask = 1ULL << pino;
    io.mode = GPIO_MODE_INPUT;
    io.pull_up_en = GPIO_PULLUP_ENABLE;
    io.pull_down_en = GPIO_PULLDOWN_DISABLE;
    io.intr_type = GPIO_INTR_DISABLE;
    gpio_config(&io);
    vTaskDelay(pdMS_TO_TICKS(200));

    int estavel = gpio_get_level(pino);
    int repouso = estavel;
    int seguidas = 0;
    bool modo_trava = false;
    bool longo_feito = false;
    int64_t desde = AgoraMs();         // quando o nível estável mudou pela última vez
    int64_t clique_pendente_em = -1;   // modo trava: espera 400 ms antes de confirmar
    ESP_LOGI(TAG, "Toque: GPIO %d iniciado, nível de repouso %d", static_cast<int>(pino), repouso);

    while (true) {
        vTaskDelay(pdMS_TO_TICKS(20));
        const int64_t agora = AgoraMs();
        const int nivel = gpio_get_level(pino);

        if (nivel != estavel) {
            if (++seguidas >= 3) {  // 60 ms iguais = mudança de verdade (sem ruído)
                const int64_t duracao = agora - desde;
                estavel = nivel;
                seguidas = 0;
                desde = agora;
                assistente::RegistrarToque();
                ESP_LOGI(TAG, "Toque: nível %d (modo %s)", nivel, modo_trava ? "trava" : "momentâneo");
                if (modo_trava) {
                    if (clique_pendente_em >= 0 && duracao < 400) {
                        // Duas mudanças rápidas = pulso de um módulo momentâneo.
                        clique_pendente_em = -1;
                        modo_trava = false;
                        repouso = nivel;
                        ESP_LOGW(TAG, "Toque: voltou ao modo momentâneo");
                        Clique();
                    } else {
                        clique_pendente_em = agora;
                    }
                } else if (nivel != repouso) {
                    longo_feito = false;  // dedo encostou
                } else if (!longo_feito) {
                    Clique();  // dedo saiu antes de 1,5 s
                }
            }
        } else {
            seguidas = 0;
        }

        if (modo_trava && clique_pendente_em >= 0 && agora - clique_pendente_em >= 400) {
            clique_pendente_em = -1;
            Clique();
        }

        if (!modo_trava && estavel != repouso) {
            const int64_t segurando = agora - desde;
            if (!longo_feito && segurando >= TOUCH_LONG_PRESS_MS) {
                longo_feito = true;
                ESP_LOGI(TAG, "Toque: segurou, encerrando a conversa");
                assistente::EncerrarConversaAgora();
            }
            if (segurando >= 6000) {
                modo_trava = true;
                ESP_LOGW(TAG, "Toque: módulo do tipo liga/desliga detectado");
            }
        }
    }
}

}  // namespace toque

class AssistenteBoard : public WifiBoard {
private:
    Button boot_button_;
    LcdDisplay* display_ = nullptr;

    void InitializeSpi() {
        spi_bus_config_t buscfg = {};
        buscfg.mosi_io_num = DISPLAY_MOSI_PIN;
        buscfg.miso_io_num = GPIO_NUM_NC;
        buscfg.sclk_io_num = DISPLAY_CLK_PIN;
        buscfg.quadwp_io_num = GPIO_NUM_NC;
        buscfg.quadhd_io_num = GPIO_NUM_NC;
        buscfg.max_transfer_sz = DISPLAY_WIDTH * DISPLAY_HEIGHT * sizeof(uint16_t);
        ESP_ERROR_CHECK(spi_bus_initialize(SPI3_HOST, &buscfg, SPI_DMA_CH_AUTO));
    }

    void InitializeDisplay() {
        esp_lcd_panel_io_handle_t panel_io = nullptr;
        esp_lcd_panel_handle_t panel = nullptr;

        esp_lcd_panel_io_spi_config_t io_config = {};
        io_config.cs_gpio_num = DISPLAY_CS_PIN;
        io_config.dc_gpio_num = DISPLAY_DC_PIN;
        io_config.spi_mode = DISPLAY_SPI_MODE;
        io_config.pclk_hz = DISPLAY_SPI_CLOCK_HZ;
        io_config.trans_queue_depth = 10;
        io_config.lcd_cmd_bits = 8;
        io_config.lcd_param_bits = 8;
        ESP_ERROR_CHECK(esp_lcd_new_panel_io_spi(SPI3_HOST, &io_config, &panel_io));

        esp_lcd_panel_dev_config_t panel_config = {};
        panel_config.reset_gpio_num = DISPLAY_RST_PIN;
        panel_config.rgb_ele_order = DISPLAY_RGB_ORDER;
        panel_config.bits_per_pixel = 16;
#if DISPLAY_REDONDO
        // Sequência de inicialização padrão do driver GC9A01 (a mesma que
        // funciona na placa bread-compact-wifi-lcd).
        ESP_ERROR_CHECK(esp_lcd_new_panel_gc9a01(panel_io, &panel_config, &panel));
#else
        // GMT020-02 2,0": controlador ST7789V (driver que já vem no ESP-IDF).
        ESP_ERROR_CHECK(esp_lcd_new_panel_st7789(panel_io, &panel_config, &panel));
#endif

        esp_lcd_panel_reset(panel);
        esp_lcd_panel_init(panel);
        esp_lcd_panel_invert_color(panel, DISPLAY_INVERT_COLOR);
        esp_lcd_panel_swap_xy(panel, DISPLAY_SWAP_XY);
        esp_lcd_panel_mirror(panel, DISPLAY_MIRROR_X, DISPLAY_MIRROR_Y);

        display_ = new TelaRedonda(panel_io, panel, DISPLAY_WIDTH, DISPLAY_HEIGHT,
                                     DISPLAY_OFFSET_X, DISPLAY_OFFSET_Y,
                                     DISPLAY_MIRROR_X, DISPLAY_MIRROR_Y, DISPLAY_SWAP_XY);
    }

    void InitializeButtons() {
        // Botão BOOT da placa: ao ligar, abre a configuração de Wi-Fi;
        // depois funciona igual ao toque.
        boot_button_.OnClick([this]() {
            auto& app = Application::GetInstance();
            if (app.GetDeviceState() == kDeviceStateStarting) {
                EnterWifiConfigMode();
                return;
            }
            app.ToggleChatState();
        });

        // Sensor de toque: tarefa própria que se adapta ao tipo de módulo.
        if (TOUCH_BUTTON_GPIO != GPIO_NUM_NC) {
            xTaskCreate(toque::Tarefa, "toque", 3072, nullptr, 4, nullptr);
        }
    }

public:
    AssistenteBoard()
        : boot_button_(BOOT_BUTTON_GPIO) {
        assistente::Inicializar();
        InitializeSpi();
        InitializeDisplay();
        InitializeButtons();
        assistente::RegistrarFerramentas();
        assistente::IniciarVigia();
        if (DISPLAY_BACKLIGHT_PIN != GPIO_NUM_NC) {
            GetBacklight()->RestoreBrightness();
        }
    }

    Led* GetLed() override {
        static SingleLed led(BUILTIN_LED_GPIO);
        return &led;
    }

    AudioCodec* GetAudioCodec() override {
        static CodecComMedidor audio_codec(AUDIO_INPUT_SAMPLE_RATE, AUDIO_OUTPUT_SAMPLE_RATE,
            AUDIO_I2S_SPK_GPIO_BCLK, AUDIO_I2S_SPK_GPIO_LRCK, AUDIO_I2S_SPK_GPIO_DOUT,
            AUDIO_I2S_MIC_GPIO_SCK, AUDIO_I2S_MIC_GPIO_WS, AUDIO_I2S_MIC_GPIO_DIN);
        return &audio_codec;
    }

    Display* GetDisplay() override {
        return display_;
    }

    // Tela de 7 pinos (sem BK): sem controle de brilho. Se trocar por um GC9A01
    // com pino BLK, basta definir DISPLAY_BACKLIGHT_PIN no config.h; aí a IA
    // ganha a ferramenta de brilho ("diminui a tela").
    Backlight* GetBacklight() override {
        if (DISPLAY_BACKLIGHT_PIN != GPIO_NUM_NC) {
            static PwmBacklight backlight(DISPLAY_BACKLIGHT_PIN, false);
            return &backlight;
        }
        return nullptr;
    }
};

DECLARE_BOARD(AssistenteBoard);
