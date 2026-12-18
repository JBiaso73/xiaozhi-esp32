#ifndef _ASSISTENTE_INTERNET_JSON_H_
#define _ASSISTENTE_INTERNET_JSON_H_

// Transforma as respostas JSON dos serviços (Open-Meteo, Wikipédia e câmbio)
// em texto curto para a IA ler. Não fazem rede: dá para testar no computador.

#include <cJSON.h>

#include <expected>
#include <string>
#include <vector>

namespace assistente::json {

struct LugarEscolhido {
    std::string nome;  // ex.: "Santos (São Paulo)"
    double latitude = 0;
    double longitude = 0;
};

// Escolhe, na resposta da busca de cidades do Open-Meteo, a do estado pedido (ou a primeira).
std::expected<LugarEscolhido, std::string> EscolherLugar(const cJSON* resposta, const std::string& estado);

// Monta o texto do clima atual e dos próximos dias.
std::expected<std::string, std::string> TextoClima(const std::string& lugar, const cJSON* previsao);

// Primeiro resultado da pesquisa na Wikipédia (título e resumo). Vazio se não achou nada.
std::string TextoWikipedia(const cJSON* resposta, size_t maximo);

// Cotações em reais a partir da tabela do open.er-api.com (base BRL).
std::expected<std::string, std::string> TextoCambio(const cJSON* resposta,
                                                    const std::vector<std::string>& codigos);

}  // namespace assistente::json

#endif
