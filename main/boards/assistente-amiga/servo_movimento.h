#ifndef _ASSISTENTE_SERVO_MOVIMENTO_H_
#define _ASSISTENTE_SERVO_MOVIMENTO_H_

// "Cérebro" dos movimentos da cabeça, sem hardware (dá para testar no PC).
//  - Em espera: volta devagar para o centro e solta o servo (sem zumbido).
//  - Ouvindo: olha para um lado e para o outro em intervalos aleatórios, mas SÓ nas
//    pausas: se alguém está falando, fica parada (o motor faria barulho no microfone).
//  - Falando: balança de leve, como quem conversa.

#include <cstdint>

namespace assistente::servo {

enum class Modo { Parado, Ouvindo, Falando };

struct Comando {
    float angulo = 90;    // graus
    bool pulsar = false;  // false = sem pulso (servo solto e silencioso)
};

class Movimento {
public:
    Movimento(float centro, float amplitude, uint32_t semente);

    // Chamar a cada ~20 ms. "som" = o microfone está ouvindo voz/barulho agora.
    Comando Passo(Modo modo, bool som, uint32_t agora_ms);

    float Angulo() const { return atual_; }

private:
    float Sorteio();  // 0..1
    void Mirar(float alvo);

    float centro_;
    float amplitude_;
    uint32_t semente_;
    float atual_;
    float alvo_;
    Modo modo_anterior_ = Modo::Parado;
    uint32_t ultimo_ms_ = 0;
    uint32_t proximo_ms_ = 0;
    uint32_t ultimo_som_ms_ = 0;
    uint32_t chegou_ms_ = 0;
    bool lado_direito_ = false;
    bool iniciado_ = false;
};

}  // namespace assistente::servo

#endif
