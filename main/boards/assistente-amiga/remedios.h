#ifndef _ASSISTENTE_REMEDIOS_H_
#define _ASSISTENTE_REMEDIOS_H_

// Consulta de preço de remédios na tabela oficial da CMED/Anvisa (Preço Máximo
// ao Consumidor em SP), já separada por assistente/gerar_precos.py em arquivos
// pequenos no ramo "precos" do GitHub. Funções sem ESP-IDF: testáveis no PC.

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

namespace assistente::remedios {

struct Remedio {
    std::string substancia;
    std::string produto;
    std::string apresentacao;
    char tipo = 'O';     // G genérico, S similar, N novo/referência, B biológico, E específico, F fitoterápico
    long centavos = 0;   // PMC em São Paulo
    bool vendido = true; // teve venda no último ano
};

// Arquivos a baixar para a consulta, do mais provável ao menos ("lidocaína com epinefrina" ->
// {"epin", "lido"}). No máximo 3; vazio se não houver palavra útil.
std::vector<std::string> Chaves(std::string_view consulta);

// Lê uma linha do arquivo (campos separados por tabulação). false se não for um remédio.
bool LerLinha(std::string_view linha, Remedio& remedio);

class Filtro {
public:
    explicit Filtro(std::string_view consulta);
    bool Combina(const Remedio& remedio) const;
    // Formas farmacêuticas pedidas ("comprimido" -> " com ") para preferir, se houver.
    bool CombinaForma(const Remedio& remedio) const;
    bool PediuForma() const { return !formas_.empty(); }
    size_t Palavras() const { return palavras_.size(); }

private:
    std::vector<std::string> palavras_;
    std::vector<std::string> numeros_;
    std::vector<std::string> formas_;
};

// Procura no conteúdo do arquivo e monta o texto para a IA.
std::string Responder(std::string_view arquivo, std::string_view consulta);

}  // namespace assistente::remedios

#endif
