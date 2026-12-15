#ifndef _ASSISTENTE_CASA_H_
#define _ASSISTENTE_CASA_H_

// Perfil "casa" (PERFIL_CASA = 1): o aparelho vira o vigia da casa do dono.
//  - radar HLK-LD2450: presença de pessoas, mesmo paradas, e movimento
//  - confere na rede se o PC de casa responde (PC_IP)
// Os dados vão junto do "sinal de vida" para o Apps Script da casa, que
// guarda tudo numa planilha. No perfil "consultorio" nada disto liga.

#include <string>

struct cJSON;

namespace assistente::casa {

// Liga a UART do radar e a tarefa que lê o radar e testa o PC.
void Iniciar();

// Acrescenta ao sinal de vida: presença, alvos, movimento e PC.
void PreencherSensores(cJSON* dados);

// Se a presença mudou (alguém chegou ou o ambiente ficou vazio), preenche
// "dados" com o evento e devolve true. No máximo um evento por minuto.
bool EventoPresenca(cJSON* dados);

// Frase curta com a situação agora, para a IA responder "como está a casa?".
std::string Resumo();

}  // namespace assistente::casa

#endif
