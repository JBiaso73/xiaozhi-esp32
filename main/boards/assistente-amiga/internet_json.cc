// Respostas JSON dos serviços de internet -> texto para a IA. Ver internet_json.h.

#include "internet_json.h"

#include "internet_texto.h"

#include <cmath>

namespace assistente::json {
namespace {

const cJSON* Campo(const cJSON* objeto, const char* nome) {
    return cJSON_IsObject(objeto) ? cJSON_GetObjectItemCaseSensitive(objeto, nome) : nullptr;
}

std::string Texto(const cJSON* objeto, const char* nome) {
    const cJSON* item = Campo(objeto, nome);
    return cJSON_IsString(item) && item->valuestring != nullptr ? item->valuestring : "";
}

bool Numero(const cJSON* objeto, const char* nome, double& saida) {
    const cJSON* item = Campo(objeto, nome);
    if (!cJSON_IsNumber(item) || !std::isfinite(item->valuedouble)) {
        return false;
    }
    saida = item->valuedouble;
    return true;
}

// Valor "indice" de uma lista numérica (os campos diários do Open-Meteo).
bool NumeroDaLista(const cJSON* objeto, const char* nome, int indice, double& saida) {
    const cJSON* lista = Campo(objeto, nome);
    if (!cJSON_IsArray(lista)) {
        return false;
    }
    const cJSON* item = cJSON_GetArrayItem(lista, indice);
    if (!cJSON_IsNumber(item) || !std::isfinite(item->valuedouble)) {
        return false;
    }
    saida = item->valuedouble;
    return true;
}

}  // namespace

std::expected<LugarEscolhido, std::string> EscolherLugar(const cJSON* resposta, const std::string& estado) {
    const cJSON* resultados = Campo(resposta, "results");
    if (!cJSON_IsArray(resultados) || cJSON_GetArraySize(resultados) == 0) {
        return std::unexpected("cidade não encontrada");
    }
    const cJSON* escolhido = nullptr;
    if (!estado.empty()) {
        const cJSON* item = nullptr;
        cJSON_ArrayForEach(item, resultados) {
            const std::string regiao = Texto(item, "admin1");
            const std::string pais = Texto(item, "country");
            if (texto::ContemSemAcento(regiao, estado) || texto::ContemSemAcento(pais, estado)) {
                escolhido = item;
                break;
            }
        }
    }
    if (escolhido == nullptr) {
        escolhido = cJSON_GetArrayItem(resultados, 0);
    }
    LugarEscolhido lugar;
    if (!Numero(escolhido, "latitude", lugar.latitude) || !Numero(escolhido, "longitude", lugar.longitude)) {
        return std::unexpected("cidade sem coordenadas");
    }
    lugar.nome = Texto(escolhido, "name");
    const std::string regiao = Texto(escolhido, "admin1");
    const std::string pais = Texto(escolhido, "country");
    const std::string codigo_pais = Texto(escolhido, "country_code");
    if (!regiao.empty() && regiao != lugar.nome) {
        lugar.nome += " (" + regiao + (codigo_pais != "BR" && !pais.empty() ? ", " + pais : "") + ")";
    } else if (codigo_pais != "BR" && !pais.empty()) {
        lugar.nome += " (" + pais + ")";
    }
    return lugar;
}

std::expected<std::string, std::string> TextoClima(const std::string& lugar, const cJSON* previsao) {
    if (cJSON_IsTrue(Campo(previsao, "error"))) {
        return std::unexpected("serviço de clima recusou: " + Texto(previsao, "reason"));
    }
    const cJSON* atual = Campo(previsao, "current");
    const cJSON* diario = Campo(previsao, "daily");
    double temperatura = 0;
    if (!Numero(atual, "temperature_2m", temperatura)) {
        return std::unexpected("resposta de clima incompleta");
    }

    std::string saida = "Clima em " + lugar + ", agora: " + texto::Inteiro(temperatura) + " graus";
    double valor = 0;
    if (Numero(atual, "apparent_temperature", valor) && std::fabs(valor - temperatura) >= 2) {
        saida += " (sensação de " + texto::Inteiro(valor) + ")";
    }
    if (Numero(atual, "weather_code", valor)) {
        saida += ", " + std::string(texto::DescreverTempo(static_cast<int>(valor)));
    }
    if (Numero(atual, "relative_humidity_2m", valor)) {
        saida += ", umidade " + texto::Inteiro(valor) + "%";
    }
    if (Numero(atual, "wind_speed_10m", valor)) {
        saida += ", vento " + texto::Inteiro(valor) + " km/h";
    }
    saida += ".";

    static constexpr const char* kDias[] = {"Hoje", "Amanhã", "Depois de amanhã"};
    for (int d = 0; d < 3; ++d) {
        double minima = 0;
        double maxima = 0;
        if (!NumeroDaLista(diario, "temperature_2m_min", d, minima) ||
            !NumeroDaLista(diario, "temperature_2m_max", d, maxima)) {
            break;
        }
        saida += std::string("\n") + kDias[d] + ": ";
        if (NumeroDaLista(diario, "weather_code", d, valor)) {
            saida += std::string(texto::DescreverTempo(static_cast<int>(valor))) + ", ";
        }
        saida += "mínima de " + texto::Inteiro(minima) + " e máxima de " + texto::Inteiro(maxima) + " graus";
        if (NumeroDaLista(diario, "precipitation_probability_max", d, valor)) {
            saida += ", chance de chuva " + texto::Inteiro(valor) + "%";
        }
        if (d == 0 && NumeroDaLista(diario, "uv_index_max", d, valor) && valor >= 6) {
            saida += ", índice UV alto (" + texto::Inteiro(valor) + ")";
        }
        saida += ".";
    }
    return saida;
}

std::string TextoWikipedia(const cJSON* resposta, size_t maximo) {
    const cJSON* paginas = Campo(Campo(resposta, "query"), "pages");
    if (!cJSON_IsArray(paginas)) {
        return "";
    }
    // Com generator=search, "index" diz a ordem de relevância.
    const cJSON* melhor = nullptr;
    double melhor_indice = 1e9;
    const cJSON* pagina = nullptr;
    cJSON_ArrayForEach(pagina, paginas) {
        double indice = 1e8;
        Numero(pagina, "index", indice);
        if (!Texto(pagina, "extract").empty() && indice < melhor_indice) {
            melhor = pagina;
            melhor_indice = indice;
        }
    }
    if (melhor == nullptr) {
        return "";
    }
    return "Wikipédia, \"" + Texto(melhor, "title") + "\": " +
           texto::Encurtar(texto::RemoverTags(Texto(melhor, "extract")), maximo);
}

std::expected<std::string, std::string> TextoCambio(const cJSON* resposta,
                                                    const std::vector<std::string>& codigos) {
    if (Texto(resposta, "result") != "success") {
        return std::unexpected("serviço de câmbio indisponível");
    }
    const cJSON* taxas = Campo(resposta, "rates");
    if (!cJSON_IsObject(taxas)) {
        return std::unexpected("resposta de câmbio incompleta");
    }
    std::string saida = "Cotação de referência";
    const std::string quando = texto::DataBrasilia(Texto(resposta, "time_last_update_utc"));
    if (!quando.empty()) {
        saida += " (atualizada em " + quando + ")";
    }
    saida += ":";
    std::string faltando;
    for (const auto& codigo : codigos) {
        double por_real = 0;  // quanto dessa moeda 1 real compra
        if (!Numero(taxas, codigo.c_str(), por_real) || por_real <= 0) {
            faltando += (faltando.empty() ? "" : ", ") + codigo;
            continue;
        }
        const double em_reais = 1.0 / por_real;
        const std::string nome = texto::NomeMoeda(codigo);
        if (em_reais >= 0.10) {
            saida += "\n- " + nome + ": R$ " + texto::FormatarDecimal(em_reais, 2);
        } else {
            saida += "\n- " + nome + ": 1 real compra " + texto::FormatarDecimal(por_real, 2);
        }
    }
    if (!faltando.empty()) {
        saida += "\nNão encontrei: " + faltando + ".";
    }
    saida += "\n(É o valor de referência do dia; casas de câmbio e bancos cobram um pouco mais.)";
    return saida;
}

}  // namespace assistente::json
