// Servo SG90 da cabeça. Ver servo.h e servo_movimento.h.

#include "servo.h"

#include "config.h"
#include "ferramentas.h"
#include "servo_movimento.h"

#include "application.h"
#include "mcp_server.h"
#include "settings.h"

#include <driver/ledc.h>
#include <esp_log.h>
#include <esp_random.h>
#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#include <atomic>
#include <cmath>
#include <string>

#define TAG "Servo"

#ifndef SERVO_GPIO
#define SERVO_GPIO GPIO_NUM_NC
#endif
#ifndef SERVO_CENTRO_GRAUS
#define SERVO_CENTRO_GRAUS 90
#endif
#ifndef SERVO_AMPLITUDE_GRAUS
#define SERVO_AMPLITUDE_GRAUS 30
#endif
#ifndef SERVO_INVERTIDO
#define SERVO_INVERTIDO 0
#endif
#ifndef SERVO_PULSO_MIN_US
#define SERVO_PULSO_MIN_US 500
#endif
#ifndef SERVO_PULSO_MAX_US
#define SERVO_PULSO_MAX_US 2400
#endif

namespace assistente {
namespace {

constexpr const char* kNvs = "assistente";
constexpr const char* kChave = "movimento";
constexpr ledc_mode_t kModo = LEDC_LOW_SPEED_MODE;
constexpr ledc_timer_t kTimer = LEDC_TIMER_3;      // o 0 é da luz da tela, em outras placas
constexpr ledc_channel_t kCanal = LEDC_CHANNEL_5;
constexpr uint32_t kPeriodoUs = 20000;             // 50 Hz
constexpr uint32_t kResolucao = 1u << 14;          // 14 bits
constexpr int kPassoMs = 20;

std::atomic<bool> g_ligado{true};
bool g_iniciado = false;

uint32_t DutyDoAngulo(float angulo) {
    if (SERVO_INVERTIDO) {
        angulo = 2.0f * SERVO_CENTRO_GRAUS - angulo;
    }
    angulo = std::fmin(180.0f, std::fmax(0.0f, angulo));
    const float pulso_us = SERVO_PULSO_MIN_US + angulo * (SERVO_PULSO_MAX_US - SERVO_PULSO_MIN_US) / 180.0f;
    return static_cast<uint32_t>(pulso_us * kResolucao / kPeriodoUs);
}

void AplicarDuty(uint32_t duty) {
    ledc_set_duty(kModo, kCanal, duty);
    ledc_update_duty(kModo, kCanal);
}

servo::Modo ModoAtual() {
    if (!g_ligado) {
        return servo::Modo::Parado;
    }
    switch (Application::GetInstance().GetDeviceState()) {
        case kDeviceStateListening: return servo::Modo::Ouvindo;
        case kDeviceStateSpeaking: return servo::Modo::Falando;
        default: return servo::Modo::Parado;
    }
}

void Tarefa(void*) {
    servo::Movimento movimento(SERVO_CENTRO_GRAUS, SERVO_AMPLITUDE_GRAUS, esp_random());
    uint32_t duty_atual = UINT32_MAX;
    while (true) {
        const uint32_t agora = static_cast<uint32_t>(esp_timer_get_time() / 1000);
        const servo::Comando cmd = movimento.Passo(ModoAtual(), SomAgora(), agora);
        const uint32_t duty = cmd.pulsar ? DutyDoAngulo(cmd.angulo) : 0;  // 0 = sem pulso: silêncio
        if (duty != duty_atual) {
            AplicarDuty(duty);
            duty_atual = duty;
        }
        vTaskDelay(pdMS_TO_TICKS(kPassoMs));
    }
}

}  // namespace

void IniciarServo() {
    if (SERVO_GPIO == GPIO_NUM_NC || g_iniciado) {
        return;
    }
    {
        Settings settings(kNvs, false);
        g_ligado = settings.GetInt(kChave, 0) != 0;  // desligado de fábrica: o sinal no pino atrapalhava o som
    }
    const ledc_timer_config_t timer = {
        .speed_mode = kModo,
        .duty_resolution = LEDC_TIMER_14_BIT,
        .timer_num = kTimer,
        .freq_hz = 1000000 / kPeriodoUs,
        .clk_cfg = LEDC_AUTO_CLK,
        .deconfigure = false,
    };
    if (ledc_timer_config(&timer) != ESP_OK) {
        ESP_LOGE(TAG, "Não consegui configurar o PWM do servo");
        return;
    }
    const ledc_channel_config_t canal = {
        .gpio_num = SERVO_GPIO,
        .speed_mode = kModo,
        .channel = kCanal,
        .intr_type = LEDC_INTR_DISABLE,
        .timer_sel = kTimer,
        .duty = 0,
        .hpoint = 0,
        .flags = {.output_invert = 0},
    };
    if (ledc_channel_config(&canal) != ESP_OK) {
        ESP_LOGE(TAG, "Não consegui ligar o servo no GPIO %d", static_cast<int>(SERVO_GPIO));
        return;
    }
    g_iniciado = true;
    xTaskCreate(Tarefa, "assistente_servo", 3072, nullptr, 2, nullptr);
    ESP_LOGI(TAG, "Servo no GPIO %d, centro %d, +/- %d graus, movimentos %s", static_cast<int>(SERVO_GPIO),
             SERVO_CENTRO_GRAUS, SERVO_AMPLITUDE_GRAUS, g_ligado ? "ligados" : "desligados");
}

void RegistrarFerramentaServo() {
    if (SERVO_GPIO == GPIO_NUM_NC) {
        return;
    }
    McpServer::GetInstance().AddTool(
        "self.movimento.definir",
        "Liga ou desliga os movimentos da cabeça (o aparelho vira a cabeça para os lados enquanto escuta e "
        "fala). Use quando a usuária pedir para parar de se mexer, ficar quieta/parada, ou voltar a se mexer. "
        "A escolha fica gravada.",
        PropertyList({Property("ligado", kPropertyTypeBoolean)}), [](const PropertyList& p) -> ToolResult {
            const bool ligado = p["ligado"].value<bool>();
            g_ligado = ligado;
            Settings settings(kNvs, true);
            settings.SetInt(kChave, ligado ? 1 : 0);
            return std::string(ligado ? "Movimentos ligados." : "Movimentos desligados: a cabeça fica parada.");
        });
}

}  // namespace assistente
