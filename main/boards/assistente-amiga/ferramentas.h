#ifndef _ASSISTENTE_FERRAMENTAS_H_
#define _ASSISTENTE_FERRAMENTAS_H_

// Recursos extras da assistente, além do firmware xiaozhi padrão:
//  - e-mail para a dona (receitas, listas, textos para imprimir)
//  - lembretes/agenda guardados numa planilha do Google (Apps Script)
//  - lembrete aparece na tela, toca um aviso e (opcional) é falado
//  - ferramenta para a própria IA encerrar a conversa ("não é com você")
//  - atualização remota do firmware a partir do GitHub do dono
//  - "sinal de vida" a cada poucos minutos, para o dono saber se está online
//  - nível do microfone no painel (diagnóstico à distância)
//  - modo vigia: fora do horário, barulho forte gera um e-mail de aviso
//  - internet: clima, notícias, pesquisa e câmbio (ver internet.h)

#include <cstdint>
#include <string>
#include <vector>

namespace assistente {

// Título usado no Alert() de um lembrete. A tela redonda reconhece este título
// e mostra a tela de lembrete no lugar do layout padrão.
inline constexpr const char* kStatusLembrete = "Lembrete";

// Próximo lembrete de hoje, como o Apps Script mandou no campo opcional
// "proximo" (ex.: "16:00 Dentista"). Vazio = nenhum ou script sem esse campo.
std::string ProximoLembrete();

// Horários dos compromissos de hoje, em minutos desde a meia-noite (marcas no
// anel do dia). Vem do campo opcional "hoje" do Apps Script; vazio sem ele.
std::vector<int> CompromissosHoje();

// Chamar no construtor da placa, ANTES da rede iniciar.
// Grava na memória (NVS) os segredos que vieram no firmware de instalação
// e cadastra as redes Wi-Fi pré-configuradas.
void Inicializar();

// Registra as ferramentas MCP que a IA pode usar.
void RegistrarFerramentas();

// Tarefa de fundo: lembretes pendentes, sinal de vida e atualização remota.
void IniciarVigia();

// Encerra a conversa imediatamente (usado ao segurar o sensor de toque).
void EncerrarConversaAgora();

// Conta uma mudança no sensor de toque (diagnóstico mostrado no painel).
void RegistrarToque();

// Mede o nível do microfone (chamado pelo codec a cada leitura, ~10 ms).
// Alimenta o diagnóstico do painel e o modo vigia. Não grava áudio.
// "cortes" = amostras que saturaram (som alto demais para o ganho atual).
void MedirSom(const int16_t* amostras, int quantidade, int cortes);

// Quantos bits o som do microfone é deslocado (12 = padrão do XiaoZhi).
// Maior = menos ganho. Ajustado à distância pelo MIC_AJUSTE_DB do Apps Script.
int DeslocamentoMic();

// true se o microfone está ouvindo voz ou barulho agora (bem acima do ruído de fundo).
// O servo usa para não se mexer enquanto alguém fala (o motor faz barulho).
bool SomAgora();

// Endereço do repositório no GitHub (raw), tirado da URL da atualização remota.
// Ex.: https://raw.githubusercontent.com/dono/xiaozhi-esp32 . Vazio se não houver.
std::string EnderecoRepositorio();

// O codec informa a energia média de cada canal do microfone e qual está em uso.
void InformarCanais(float energia_esquerda, float energia_direita, bool usando_direito);

}  // namespace assistente

#endif
