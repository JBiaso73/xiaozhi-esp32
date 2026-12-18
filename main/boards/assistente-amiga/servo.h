#ifndef _ASSISTENTE_SERVO_H_
#define _ASSISTENTE_SERVO_H_

// Servo SG90 que gira a cabeça (pino e ajustes em config.h, SERVO_*).
// Sem servo ligado, nada acontece: o pino só gera pulsos.

namespace assistente {

// Chamar uma vez, depois que a aplicação iniciou (cria a tarefa do servo).
void IniciarServo();

// Ferramenta para a IA ligar/desligar os movimentos ("pare de se mexer").
void RegistrarFerramentaServo();

}  // namespace assistente

#endif
