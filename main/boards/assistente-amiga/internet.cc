// Ferramentas de internet da assistente. Ver internet.h.
//
// As respostas chegam como texto curto, já em português, para a IA resumir em
// voz. Tudo roda na hora do pedido; nada é guardado.

#include "internet.h"

#include "ferramentas.h"
#include "internet_json.h"
#include "internet_texto.h"
#include "remedios.h"

#include "board.h"
#include "mcp_server.h"

#include <cJSON.h>
#include <esp_log.h>

#include <expected>
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#define TAG "Internet"

namespace assistente {
namespace {

using JsonPtr = std::unique_ptr<cJSON, decltype(&cJSON_Delete)>;

constexpr const char* kCidadePadrao = "Santos, SP";
constexpr const char* kUserAgent = "AssistenteSophia/1.0 (+https://jdbteck.com.br) ESP32";
constexpr size_t kLimiteBytes = 160 * 1024;
constexpr int kTempoLimiteMs = 10000;
constexpr const char* kNoticiasBase = "https://news.google.com/rss";
constexpr const char* kNoticiasIdioma = "hl=pt-BR&gl=BR&ceid=BR:pt-419";

std::string Origem(const std::string& url) {
    const size_t protocolo = url.find("://");
    if (protocolo == std::string::npos) {
        return "";
    }
    const size_t barra = url.find('/', protocolo + 3);
    return barra == std::string::npos ? url : url.substr(0, barra);
}

// GET com redirecionamentos. "basta" permite parar antes do fim (o RSS é grande e só
// precisamos das primeiras notícias).
std::expected<std::string, std::string> Baixar(std::string url,
                                               const std::function<bool(const std::string&)>& basta = {}) {
    auto network = Board::GetInstance().GetNetwork();
    if (network == nullptr) {
        return std::unexpected("sem rede");
    }
    for (int salto = 0; salto < 4; ++salto) {
        auto http = network->CreateHttp(2);
        http->SetTimeout(kTempoLimiteMs);
        http->SetHeader("User-Agent", kUserAgent);
        http->SetHeader("Accept-Language", "pt-BR,pt;q=0.9");
        if (auto aberto = http->Open("GET", url); !aberto) {
            return std::unexpected("falha ao conectar (" + aberto.error().ToString() + ")");
        }
        auto status = http->GetStatusCode();
        if (!status) {
            http->Close();
            return std::unexpected("sem resposta (" + status.error().ToString() + ")");
        }
        const int codigo = *status;
        if (codigo == 301 || codigo == 302 || codigo == 303 || codigo == 307 || codigo == 308) {
            std::string destino = http->GetResponseHeader("Location");
            http->Close();
            if (destino.empty()) {
                return std::unexpected("redirecionamento sem destino");
            }
            url = destino.starts_with("/") ? Origem(url) + destino : destino;
            continue;
        }
        if (codigo != 200) {
            http->Close();
            return std::unexpected("HTTP " + std::to_string(codigo));
        }

        std::string corpo;
        std::string bloco(2048, '\0');  // no heap: a pilha da tarefa principal é pequena
        bool erro_leitura = false;
        while (corpo.size() < kLimiteBytes) {
            auto lidos = http->Read(bloco.data(), bloco.size());
            if (!lidos) {
                erro_leitura = true;
                break;
            }
            if (*lidos <= 0) {
                break;
            }
            corpo.append(bloco.data(), static_cast<size_t>(*lidos));
            if (basta && basta(corpo)) {
                break;
            }
        }
        http->Close();
        if (erro_leitura && corpo.empty()) {
            return std::unexpected("a leitura da resposta falhou");
        }
        return corpo;
    }
    return std::unexpected("redirecionamentos demais");
}

std::expected<JsonPtr, std::string> BaixarJson(const std::string& url) {
    auto corpo = Baixar(url);
    if (!corpo) {
        return std::unexpected(corpo.error());
    }
    JsonPtr raiz(cJSON_Parse(corpo->c_str()), cJSON_Delete);
    if (!raiz) {
        return std::unexpected("resposta inválida");
    }
    return std::expected<JsonPtr, std::string>(std::move(raiz));
}

// Corta o texto pedido pela IA em "maximo" bytes, sem quebrar letras acentuadas.
std::string Limitar(const std::string& texto, size_t maximo) {
    if (texto.size() <= maximo) {
        return texto;
    }
    size_t corte = maximo;
    while (corte > 0 && (static_cast<unsigned char>(texto[corte]) & 0xC0) == 0x80) {
        --corte;
    }
    return texto.substr(0, corte);
}

std::string Falhou(const char* servico, const std::string& motivo) {
    ESP_LOGW(TAG, "%s: %s", servico, motivo.c_str());
    return std::string("Não consegui acessar ") + servico + " agora (" + motivo +
           "). Diga isso em uma frase e sugira tentar de novo daqui a pouco.";
}

// ----------------------------------------------------------------------------
// Notícias (Google Notícias, RSS)
// ----------------------------------------------------------------------------
std::expected<std::vector<texto::Noticia>, std::string> BuscarNoticias(const std::string& assunto,
                                                                       const char* periodo,
                                                                       size_t quantas) {
    std::string url;
    size_t ler = quantas;
    if (assunto.empty()) {
        url = std::string(kNoticiasBase) + "?" + kNoticiasIdioma;
    } else {
        std::string busca = assunto;
        if (periodo != nullptr) {
            busca += std::string(" when:") + periodo;
        }
        url = std::string(kNoticiasBase) + "/search?q=" + texto::CodificarUrl(busca) + "&" + kNoticiasIdioma;
        ler = quantas + 9;  // a busca vem por relevância; pegamos mais para ficar com as mais novas
    }
    auto xml = Baixar(url, [ler](const std::string& parcial) {
        return static_cast<size_t>(texto::ItensCompletos(parcial)) >= ler;
    });
    if (!xml) {
        return std::unexpected(xml.error());
    }
    auto lista = texto::ExtrairNoticias(*xml, ler);
    if (!assunto.empty()) {
        texto::MaisRecentes(lista, quantas);
    }
    return lista;
}

std::string ListarNoticias(const std::vector<texto::Noticia>& lista) {
    std::string saida;
    for (const auto& n : lista) {
        saida += "\n- ";
        if (!n.quando.empty()) {
            saida += n.quando + " | ";
        }
        saida += n.titulo;
        if (!n.fonte.empty()) {
            saida += " (" + n.fonte + ")";
        }
    }
    return saida;
}

ToolResult FerramentaNoticias(const std::string& assunto_bruto) {
    const std::string assunto = Limitar(assunto_bruto, 100);
    auto lista = BuscarNoticias(assunto, assunto.empty() ? nullptr : "7d", 6);
    if (lista && lista->empty() && !assunto.empty()) {
        lista = BuscarNoticias(assunto, nullptr, 6);  // nada na última semana: sem limite de data
    }
    if (!lista) {
        return Falhou("as notícias", lista.error());
    }
    if (lista->empty()) {
        return std::string("Não encontrei notícias sobre \"") + assunto + "\".";
    }
    std::string saida = assunto.empty() ? "Principais manchetes do Brasil agora (data | título (fonte)):"
                                        : "Notícias mais recentes sobre \"" + assunto +
                                              "\" (data | título (fonte)):";
    saida += ListarNoticias(*lista);
    saida += "\nConte as mais importantes em poucas frases, sem ler datas e fontes, a não ser que "
             "perguntem. Se quiser detalhes, ofereça mandar por e-mail.";
    return saida;
}

// ----------------------------------------------------------------------------
// Clima (Open-Meteo)
// ----------------------------------------------------------------------------
ToolResult FerramentaClima(const std::string& cidade_bruta) {
    std::string cidade = Limitar(cidade_bruta, 80);
    if (cidade.empty()) {
        cidade = kCidadePadrao;
    }
    const texto::Local local = texto::SepararLocal(cidade);
    if (local.nome.empty()) {
        return std::unexpected(std::string("Diga o nome da cidade."));
    }
    const std::string base = "https://geocoding-api.open-meteo.com/v1/search?count=10&language=pt&format=json&name=" +
                             texto::CodificarUrl(local.nome);
    auto achados = BaixarJson(base + "&countryCode=BR");
    if (achados && !cJSON_IsArray(cJSON_GetObjectItem(achados->get(), "results"))) {
        achados = BaixarJson(base);  // não é do Brasil
    }
    if (!achados) {
        return Falhou("o serviço de clima", achados.error());
    }
    auto lugar = json::EscolherLugar(achados->get(), local.estado);
    if (!lugar) {
        return std::string("Não encontrei a cidade \"") + cidade + "\". Peça para repetir o nome.";
    }
    const std::string url = "https://api.open-meteo.com/v1/forecast?latitude=" + texto::NumeroUrl(lugar->latitude, 4) +
                            "&longitude=" + texto::NumeroUrl(lugar->longitude, 4) +
                            "&current=temperature_2m,apparent_temperature,relative_humidity_2m,weather_code,"
                            "wind_speed_10m"
                            "&daily=weather_code,temperature_2m_max,temperature_2m_min,"
                            "precipitation_probability_max,uv_index_max"
                            "&timezone=auto&forecast_days=3";
    auto previsao = BaixarJson(url);
    if (!previsao) {
        return Falhou("o serviço de clima", previsao.error());
    }
    auto resposta = json::TextoClima(lugar->nome, previsao->get());
    if (!resposta) {
        return Falhou("o serviço de clima", resposta.error());
    }
    return *resposta + "\nResponda só o que foi perguntado, em uma ou duas frases.";
}

// ----------------------------------------------------------------------------
// Pesquisa (Wikipédia + notícias)
// ----------------------------------------------------------------------------
ToolResult FerramentaPesquisar(const std::string& termos_brutos) {
    const std::string termos = Limitar(termos_brutos, 120);
    if (termos.empty()) {
        return std::unexpected(std::string("Diga o que pesquisar."));
    }
    const std::string url =
        "https://pt.wikipedia.org/w/api.php?action=query&format=json&formatversion=2&redirects=1"
        "&generator=search&gsrlimit=1&prop=extracts&exintro=1&explaintext=1&exchars=1200&gsrsearch=" +
        texto::CodificarUrl(termos);
    std::string wiki;
    std::string erro_wiki;
    if (auto resposta = BaixarJson(url)) {
        wiki = json::TextoWikipedia(resposta->get(), 1000);
    } else {
        erro_wiki = resposta.error();
        ESP_LOGW(TAG, "Wikipédia: %s", erro_wiki.c_str());
    }
    auto noticias = BuscarNoticias(termos, "30d", 4);
    if (!noticias) {
        ESP_LOGW(TAG, "Notícias: %s", noticias.error().c_str());
    }

    const bool tem_noticias = noticias && !noticias->empty();
    if (wiki.empty() && !tem_noticias) {
        if (!erro_wiki.empty() && !noticias) {
            return Falhou("a internet", erro_wiki);
        }
        return std::string("A pesquisa por \"") + termos +
               "\" não trouxe nada. Responda com o que você sabe, deixando claro que não conseguiu "
               "confirmar na internet, ou peça para a usuária dizer de outro jeito.";
    }
    std::string saida = "Resultado da pesquisa na internet por \"" + termos + "\":";
    if (!wiki.empty()) {
        saida += "\n" + wiki;
    }
    if (tem_noticias) {
        saida += "\nNotícias recentes (data | título (fonte)):" + ListarNoticias(*noticias);
    }
    saida += "\nResponda à pergunta em poucas frases, com base nisso. Se não responder bem, diga o que "
             "encontrou.";
    return saida;
}

// ----------------------------------------------------------------------------
// Câmbio (open.er-api.com, base em reais)
// ----------------------------------------------------------------------------
ToolResult FerramentaCotacao(const std::string& moedas) {
    std::vector<std::string> codigos = texto::CodigosMoedas(moedas);
    if (codigos.empty()) {
        codigos = {"USD", "EUR"};
    }
    auto tabela = BaixarJson("https://open.er-api.com/v6/latest/BRL");
    if (!tabela) {
        return Falhou("o serviço de câmbio", tabela.error());
    }
    auto resposta = json::TextoCambio(tabela->get(), codigos);
    if (!resposta) {
        return Falhou("o serviço de câmbio", resposta.error());
    }
    return *resposta + "\nDiga só os valores pedidos, arredondando os centavos como numa conversa.";
}

// ----------------------------------------------------------------------------
// Preço de remédios (tabela CMED no ramo "precos" do GitHub)
// ----------------------------------------------------------------------------
ToolResult FerramentaPrecoRemedio(const std::string& remedio_bruto) {
    const std::string remedio = Limitar(remedio_bruto, 120);
    const std::string base = EnderecoRepositorio();
    if (base.empty()) {
        return std::string("A tabela de preços ainda não foi configurada neste aparelho.");
    }
    const auto chaves = remedios::Chaves(remedio);
    if (chaves.empty()) {
        return std::unexpected(std::string("Diga o nome do remédio."));
    }
    std::string erro;
    for (const auto& chave : chaves) {
        auto arquivo = Baixar(base + "/precos/p/" + chave + ".tsv");
        if (!arquivo) {
            if (arquivo.error() != "HTTP 404") {
                erro = arquivo.error();
            }
            continue;
        }
        std::string resposta = remedios::Responder(*arquivo, remedio);
        if (!resposta.empty()) {
            return resposta;
        }
    }
    if (!erro.empty()) {
        return Falhou("a tabela de preços", erro);
    }
    return std::string("Não encontrei \"") + remedio +
           "\" na tabela oficial de preços (CMED). Pode ser outro nome comercial, um produto sem preço "
           "regulado (como enxaguantes e cremes dentais) ou só de uso hospitalar. Peça o nome da substância.";
}

}  // namespace

void RegistrarFerramentasInternet() {
    auto& mcp = McpServer::GetInstance();

    mcp.AddTool(
        "self.internet.clima",
        "Previsão do tempo pela internet: temperatura agora, chuva, e mínima/máxima de hoje, amanhã e "
        "depois de amanhã. Use SEMPRE que perguntarem sobre tempo, clima, calor, frio, chuva, "
        "guarda-chuva ou se vai fazer sol. 'cidade' é opcional (ex.: 'Lambari, MG'); sem cidade, usa a "
        "da usuária (Santos, SP).",
        PropertyList({Property("cidade", kPropertyTypeString, std::string(""))}),
        [](const PropertyList& p) -> ToolResult { return FerramentaClima(p["cidade"].value<std::string>()); });

    mcp.AddTool(
        "self.internet.noticias",
        "Notícias atuais pela internet (Google Notícias). Sem 'assunto': as principais manchetes do "
        "Brasil agora. Com 'assunto' (ex.: 'Santos FC', 'odontologia', 'eleições', 'Lambari'): as notícias "
        "mais recentes sobre ele. Use para notícias, resultados de jogos, o que aconteceu, novidades.",
        PropertyList({Property("assunto", kPropertyTypeString, std::string(""))}),
        [](const PropertyList& p) -> ToolResult { return FerramentaNoticias(p["assunto"].value<std::string>()); });

    mcp.AddTool(
        "self.internet.pesquisar",
        "Pesquisa na internet (Wikipédia e notícias recentes) para responder perguntas sobre fatos, "
        "pessoas, lugares, datas, história, ciência, saúde, esportes, quem ganhou, quem é, quando foi, "
        "o que é. Use SEMPRE que a pergunta depender de informação atual ou que você não tenha certeza. "
        "'termos' são palavras-chave curtas (ex.: 'Pedro Álvares Cabral', 'capital da Austrália', "
        "'Copa do Mundo 2026 campeão'). Você TEM acesso à internet por estas ferramentas: nunca diga que "
        "não tem.",
        PropertyList({Property("termos", kPropertyTypeString).SetMaxLength(200)}),
        [](const PropertyList& p) -> ToolResult { return FerramentaPesquisar(p["termos"].value<std::string>()); });

    mcp.AddTool(
        "self.internet.cotacao",
        "Cotação de moedas em reais pela internet (valor de referência do dia). 'moedas' em códigos "
        "separados por vírgula: USD (dólar), EUR (euro), GBP (libra), ARS (peso argentino), JPY, CAD, CHF "
        "etc. Sem 'moedas', traz dólar e euro.",
        PropertyList({Property("moedas", kPropertyTypeString, std::string("USD,EUR"))}),
        [](const PropertyList& p) -> ToolResult { return FerramentaCotacao(p["moedas"].value<std::string>()); });

    mcp.AddTool(
        "self.odonto.preco_remedio",
        "Preço de um remédio pela tabela oficial da CMED/Anvisa: o Preço Máximo ao Consumidor em São Paulo, "
        "atualizado todo mês, com genéricos, similares e o de referência. Use quando perguntarem quanto "
        "custa um remédio. Informe o nome (substância ou marca) e, se ela disser, a dose e a forma (ex.: "
        "'amoxicilina 500 cápsula', 'nimesulida 100', 'lidocaína com epinefrina', 'Toragesic'). Não existe "
        "preço das farmácias próximas: explique que é o teto legal e que costuma sair mais barato.",
        PropertyList({Property("remedio", kPropertyTypeString).SetMaxLength(160)}),
        [](const PropertyList& p) -> ToolResult { return FerramentaPrecoRemedio(p["remedio"].value<std::string>()); });
}

}  // namespace assistente
