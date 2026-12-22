// Movimentos da cabeça. Ver servo_movimento.h.

#include "servo_movimento.h"

#include <algorithm>
#include <cmath>

namespace assistente::servo {
namespace {

constexpr uint32_t kSilencioAntesDeMexerMs = 600;  // pausa na fala antes de olhar para o lado
constexpr uint32_t kSoltarDepoisMs = 600;          // em espera: firma no centro e depois solta
constexpr uint32_t kPrimeiroOlharMs = 300;         // logo que começa a ouvir

// Curva de "mínimo solavanco": sai parada, acelera suave e chega parada.
// É o jeito como braços e pescoços de gente se movem.
float Suave(float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    return t * t * t * (10.0f + t * (-15.0f + 6.0f * t));
}

}  // namespace

Movimento::Movimento(float centro, float amplitude, uint32_t semente)
    : centro_(centro),
      amplitude_(std::clamp(amplitude, 0.0f, 35.0f)),  // a fenda dos fios da caixa v2 vai até ±35°
      semente_(semente != 0 ? semente : 0x9E3779B9u),
      atual_(centro),
      inicio_(centro),
      alvo_(centro) {}

float Movimento::Sorteio() {
    // xorshift32: rápido e suficiente para movimentos "aleatórios"
    semente_ ^= semente_ << 13;
    semente_ ^= semente_ >> 17;
    semente_ ^= semente_ << 5;
    return static_cast<float>(semente_ % 10000) / 10000.0f;
}

uint32_t Movimento::DuracaoPara(float graus, float ritmo) const {
    // 10° ≈ 0,6 s; 30° ≈ 1,1 s (com ritmo 1). Ritmo < 1 = mais ágil.
    const float ms = (350.0f + std::fabs(graus) * 25.0f) * ritmo;
    return static_cast<uint32_t>(std::clamp(ms, 300.0f, 2000.0f));
}

void Movimento::Ir(float alvo, uint32_t duracao_ms, uint32_t agora_ms) {
    inicio_ = atual_;
    alvo_ = std::clamp(alvo, centro_ - amplitude_, centro_ + amplitude_);
    t_inicio_ms_ = agora_ms;
    duracao_ms_ = std::max<uint32_t>(duracao_ms, 1);
    movendo_ = std::fabs(alvo_ - inicio_) > 0.2f;
    if (!movendo_) {
        atual_ = alvo_;
    }
}

Comando Movimento::Passo(Modo modo, bool som, uint32_t agora_ms) {
    if (!iniciado_) {
        iniciado_ = true;
        parou_ms_ = agora_ms;  // na partida, firma no centro por um instante
    }
    if (som) {
        ultimo_som_ms_ = agora_ms;
    }
    const bool mudou = modo != modo_anterior_;
    modo_anterior_ = modo;
    const bool livre = !movendo_ && static_cast<int32_t>(agora_ms - proximo_ms_) >= 0;

    switch (modo) {
        case Modo::Parado:
            if (mudou || (!movendo_ && std::fabs(atual_ - centro_) > 0.2f)) {
                Ir(centro_, DuracaoPara(atual_ - centro_, 1.4f), agora_ms);  // volta calma
            }
            break;

        case Modo::Ouvindo:
            if (mudou) {
                proximo_ms_ = agora_ms + kPrimeiroOlharMs;
            } else if (livre && agora_ms - ultimo_som_ms_ >= kSilencioAntesDeMexerMs) {
                if (Sorteio() < 0.75f) {
                    lado_direito_ = !lado_direito_;  // na maioria das vezes, troca de lado
                }
                const float quanto = amplitude_ * (0.55f + 0.45f * Sorteio());
                const float alvo = centro_ + (lado_direito_ ? quanto : -quanto);
                Ir(alvo, DuracaoPara(alvo - atual_, 1.0f), agora_ms);
                // depois de chegar, fica "prestando atenção" um pouco
                proximo_ms_ = agora_ms + duracao_ms_ + 1200 + static_cast<uint32_t>(Sorteio() * 2000.0f);
            }
            break;

        case Modo::Falando:
            if (mudou || livre) {
                float alvo;
                float ritmo;
                if (Sorteio() < 0.2f) {
                    // de vez em quando, uma virada maior, como quem olha para o outro
                    alvo = centro_ + (Sorteio() * 2.0f - 1.0f) * amplitude_;
                    ritmo = 1.0f;
                } else {
                    // balanço de conversa: vai para o lado oposto, sem repetir o mesmo ponto
                    lado_direito_ = !lado_direito_;
                    const float quanto = amplitude_ * (0.25f + 0.35f * Sorteio());
                    alvo = centro_ + (lado_direito_ ? quanto : -quanto);
                    ritmo = 0.85f + 0.4f * Sorteio();
                }
                Ir(alvo, DuracaoPara(alvo - atual_, ritmo), agora_ms);
                proximo_ms_ = agora_ms + duracao_ms_ + static_cast<uint32_t>(Sorteio() * 450.0f);
            }
            break;
    }

    if (movendo_) {
        const float t = static_cast<float>(agora_ms - t_inicio_ms_) / static_cast<float>(duracao_ms_);
        atual_ = inicio_ + (alvo_ - inicio_) * Suave(t);
        if (t >= 1.0f) {
            atual_ = alvo_;
            movendo_ = false;
            parou_ms_ = agora_ms;
        }
    }

    Comando cmd;
    cmd.angulo = atual_;
    if (modo == Modo::Parado) {
        // Em espera solta o servo (silêncio total) depois de firmar no centro.
        cmd.pulsar = movendo_ || static_cast<int32_t>(agora_ms - parou_ms_) < static_cast<int32_t>(kSoltarDepoisMs);
    } else {
        // Conversando, o servo fica sempre segurado: soltar e prender de novo dá
        // um "tranco" no SG90, que era parte do movimento robótico.
        cmd.pulsar = true;
    }
    return cmd;
}

}  // namespace assistente::servo
