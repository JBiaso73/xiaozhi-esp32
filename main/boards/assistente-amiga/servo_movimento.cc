// Movimentos da cabeça. Ver servo_movimento.h.

#include "servo_movimento.h"

#include <algorithm>
#include <cmath>

namespace assistente::servo {
namespace {

constexpr uint32_t kSilencioAntesDeMexerMs = 700;  // pausa na fala antes de olhar para o lado
constexpr uint32_t kSegurarDepoisMs = 250;         // pulso depois de chegar, para firmar
constexpr uint32_t kPrimeiroOlharMs = 400;         // logo que começa a ouvir
constexpr float kVelocidadeMin = 25;               // graus por segundo
constexpr float kVelocidadeMax = 90;

}  // namespace

Movimento::Movimento(float centro, float amplitude, uint32_t semente)
    : centro_(centro),
      amplitude_(std::clamp(amplitude, 0.0f, 35.0f)),  // a fenda dos fios da caixa v2 vai até ±35°
      semente_(semente != 0 ? semente : 0x9E3779B9u),
      atual_(centro),
      alvo_(centro) {}

float Movimento::Sorteio() {
    // xorshift32: rápido e suficiente para movimentos "aleatórios"
    semente_ ^= semente_ << 13;
    semente_ ^= semente_ >> 17;
    semente_ ^= semente_ << 5;
    return static_cast<float>(semente_ % 10000) / 10000.0f;
}

void Movimento::Mirar(float alvo) {
    alvo_ = std::clamp(alvo, centro_ - amplitude_, centro_ + amplitude_);
}

Comando Movimento::Passo(Modo modo, bool som, uint32_t agora_ms) {
    if (!iniciado_) {
        iniciado_ = true;
        ultimo_ms_ = agora_ms;
        chegou_ms_ = agora_ms + 400;  // na partida, firma no centro por ~0,6 s
    }
    const float dt = static_cast<float>(agora_ms - ultimo_ms_) / 1000.0f;
    ultimo_ms_ = agora_ms;
    if (som) {
        ultimo_som_ms_ = agora_ms;
    }
    const bool mudou = modo != modo_anterior_;
    modo_anterior_ = modo;

    switch (modo) {
        case Modo::Parado:
            Mirar(centro_);
            break;

        case Modo::Ouvindo:
            if (mudou) {
                proximo_ms_ = agora_ms + kPrimeiroOlharMs;
            }
            if (som && std::fabs(alvo_ - atual_) > 0.3f) {
                Mirar(atual_);  // alguém falou: para onde está, sem barulho de motor
            }
            if (static_cast<int32_t>(agora_ms - proximo_ms_) >= 0 &&
                agora_ms - ultimo_som_ms_ >= kSilencioAntesDeMexerMs) {
                if (Sorteio() < 0.7f) {
                    lado_direito_ = !lado_direito_;  // na maioria das vezes, troca de lado
                }
                const float quanto = 8.0f + Sorteio() * std::max(0.0f, amplitude_ - 8.0f);
                Mirar(centro_ + (lado_direito_ ? quanto : -quanto));
                proximo_ms_ = agora_ms + 1500 + static_cast<uint32_t>(Sorteio() * 2500.0f);
            }
            break;

        case Modo::Falando:
            if (mudou || static_cast<int32_t>(agora_ms - proximo_ms_) >= 0) {
                const float balanco = amplitude_ * 0.35f;
                Mirar(centro_ + (Sorteio() * 2.0f - 1.0f) * balanco);
                proximo_ms_ = agora_ms + 900 + static_cast<uint32_t>(Sorteio() * 1600.0f);
            }
            break;
    }

    Comando cmd;
    const float distancia = alvo_ - atual_;
    if (std::fabs(distancia) > 0.3f) {
        // Mais rápido longe do alvo e mais devagar perto: o movimento "assenta" suave.
        const float velocidade = std::clamp(std::fabs(distancia) * 4.0f, kVelocidadeMin, kVelocidadeMax);
        const float passo = std::min(std::fabs(distancia), velocidade * std::max(dt, 0.0f));
        atual_ += distancia > 0 ? passo : -passo;
        chegou_ms_ = agora_ms;
        cmd.pulsar = true;
    } else {
        atual_ = alvo_;
        cmd.pulsar = static_cast<int32_t>(agora_ms - chegou_ms_) < static_cast<int32_t>(kSegurarDepoisMs);
    }
    cmd.angulo = atual_;
    return cmd;
}

}  // namespace assistente::servo
