#ifndef _ASSISTENTE_SERVO_MOVIMENTO_H_
#define _ASSISTENTE_SERVO_MOVIMENTO_H_

// "Cérebro" dos movimentos da cabeça, sem hardware (dá para testar no PC).
// Cada movimento é uma curva suave (começa devagar, acelera e freia no fim),
// como um pescoço de verdade, e não um passo seco de motor.
//  - Em espera: volta devagar para o centro e depois solta o servo (sem zumbido).
//  - Ouvindo: olha bem para um lado e para o outro, com pausas de "atenção".
//    Só começa a virar nas pausas da fala (o motor faria barulho no microfone),
//    mas um movimento já começado termina suave, sem parar de repente.
//  - Falando: balança contínuo e fluido, como quem conversa, às vezes com uma
//    virada maior.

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
    bool Movendo() const { return movendo_; }

private:
    float Sorteio();  // 0..1
    // Começa uma curva suave de onde está até "alvo", em "duracao_ms".
    void Ir(float alvo, uint32_t duracao_ms, uint32_t agora_ms);
    // Duração natural para virar "graus" (mais longe = mais tempo, sem exagero).
    uint32_t DuracaoPara(float graus, float ritmo) const;

    float centro_;
    float amplitude_;
    uint32_t semente_;
    float atual_;
    float inicio_;
    float alvo_;
    uint32_t t_inicio_ms_ = 0;
    uint32_t duracao_ms_ = 1;
    bool movendo_ = false;
    Modo modo_anterior_ = Modo::Parado;
    uint32_t proximo_ms_ = 0;
    uint32_t ultimo_som_ms_ = 0;
    uint32_t parou_ms_ = 0;
    bool lado_direito_ = false;
    bool iniciado_ = false;
};

}  // namespace assistente::servo

#endif
