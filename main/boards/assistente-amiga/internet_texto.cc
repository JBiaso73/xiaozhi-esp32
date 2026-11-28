// Funções de texto das ferramentas de internet. Ver internet_texto.h.

#include "internet_texto.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <utility>

namespace assistente::texto {
namespace {

void AnexarUtf8(std::string& saida, uint32_t codigo) {
    if (codigo == 0 || codigo > 0x10FFFF || (codigo >= 0xD800 && codigo <= 0xDFFF)) {
        return;
    }
    if (codigo < 0x80) {
        saida += static_cast<char>(codigo);
    } else if (codigo < 0x800) {
        saida += static_cast<char>(0xC0 | (codigo >> 6));
        saida += static_cast<char>(0x80 | (codigo & 0x3F));
    } else if (codigo < 0x10000) {
        saida += static_cast<char>(0xE0 | (codigo >> 12));
        saida += static_cast<char>(0x80 | ((codigo >> 6) & 0x3F));
        saida += static_cast<char>(0x80 | (codigo & 0x3F));
    } else {
        saida += static_cast<char>(0xF0 | (codigo >> 18));
        saida += static_cast<char>(0x80 | ((codigo >> 12) & 0x3F));
        saida += static_cast<char>(0x80 | ((codigo >> 6) & 0x3F));
        saida += static_cast<char>(0x80 | (codigo & 0x3F));
    }
}

bool EhEspaco(char c) {
    return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f' || c == '\v';
}

std::string Aparar(std::string_view texto) {
    size_t ini = 0;
    size_t fim = texto.size();
    while (ini < fim && EhEspaco(texto[ini])) {
        ++ini;
    }
    while (fim > ini && EhEspaco(texto[fim - 1])) {
        --fim;
    }
    return std::string(texto.substr(ini, fim - ini));
}

// Minúsculas, sem acentos (só letras latinas de 2 bytes do UTF-8, como no português).
std::string Normalizar(std::string_view texto) {
    std::string saida;
    saida.reserve(texto.size());
    for (size_t i = 0; i < texto.size(); ++i) {
        const auto c = static_cast<unsigned char>(texto[i]);
        if (c == 0xC3 && i + 1 < texto.size()) {
            auto b = static_cast<unsigned char>(texto[i + 1]);
            if (b >= 0x80 && b <= 0x9E) {
                b = static_cast<unsigned char>(b | 0x20);  // maiúscula -> minúscula
            }
            char base = 0;
            if (b >= 0xA0 && b <= 0xA5) base = 'a';
            else if (b == 0xA7) base = 'c';
            else if (b >= 0xA8 && b <= 0xAB) base = 'e';
            else if (b >= 0xAC && b <= 0xAF) base = 'i';
            else if (b == 0xB1) base = 'n';
            else if (b >= 0xB2 && b <= 0xB6) base = 'o';
            else if (b >= 0xB9 && b <= 0xBC) base = 'u';
            if (base != 0) {
                saida += base;
                ++i;
                continue;
            }
            saida += texto[i];
            saida += texto[i + 1];
            ++i;
            continue;
        }
        saida += (c >= 'A' && c <= 'Z') ? static_cast<char>(c - 'A' + 'a') : static_cast<char>(c);
    }
    return saida;
}

std::string_view Entre(std::string_view texto, std::string_view abre, std::string_view fecha) {
    const size_t ini = texto.find(abre);
    if (ini == std::string_view::npos) {
        return {};
    }
    const size_t conteudo = ini + abre.size();
    const size_t fim = texto.find(fecha, conteudo);
    if (fim == std::string_view::npos) {
        return {};
    }
    return texto.substr(conteudo, fim - conteudo);
}

std::string SemCdata(std::string_view texto) {
    std::string t = Aparar(texto);
    constexpr std::string_view kAbre = "<![CDATA[";
    constexpr std::string_view kFecha = "]]>";
    if (t.starts_with(kAbre) && t.ends_with(kFecha)) {
        return t.substr(kAbre.size(), t.size() - kAbre.size() - kFecha.size());
    }
    return t;
}

// Dias desde 1970-01-01 (algoritmo de Howard Hinnant).
int64_t DiasDesdeEpoca(int64_t ano, unsigned mes, unsigned dia) {
    ano -= mes <= 2;
    const int64_t era = (ano >= 0 ? ano : ano - 399) / 400;
    const unsigned ano_da_era = static_cast<unsigned>(ano - era * 400);
    const unsigned dia_do_ano = (153 * (mes + (mes > 2 ? -3 : 9)) + 2) / 5 + dia - 1;
    const unsigned dia_da_era = ano_da_era * 365 + ano_da_era / 4 - ano_da_era / 100 + dia_do_ano;
    return era * 146097 + static_cast<int64_t>(dia_da_era) - 719468;
}

void DataDosDias(int64_t dias, unsigned& mes, unsigned& dia) {
    dias += 719468;
    const int64_t era = (dias >= 0 ? dias : dias - 146096) / 146097;
    const unsigned dia_da_era = static_cast<unsigned>(dias - era * 146097);
    const unsigned ano_da_era =
        (dia_da_era - dia_da_era / 1460 + dia_da_era / 36524 - dia_da_era / 146096) / 365;
    const unsigned dia_do_ano = dia_da_era - (365 * ano_da_era + ano_da_era / 4 - ano_da_era / 100);
    const unsigned mp = (5 * dia_do_ano + 2) / 153;
    dia = dia_do_ano - (153 * mp + 2) / 5 + 1;
    mes = mp < 10 ? mp + 3 : mp - 9;
}

std::string DoisDigitos(unsigned n) {
    std::string s = std::to_string(n);
    return s.size() < 2 ? "0" + s : s;
}

// "Sat, 28 Nov 2026 13:45:00 GMT" -> minutos desde 1970 em UTC; 0 se não entender.
int64_t MinutosUtc(std::string_view data) {
    const size_t virgula = data.find(',');
    std::string resto = Aparar(virgula == std::string_view::npos ? data : data.substr(virgula + 1));
    std::vector<std::string> partes;
    size_t i = 0;
    while (i < resto.size()) {
        while (i < resto.size() && resto[i] == ' ') ++i;
        size_t j = i;
        while (j < resto.size() && resto[j] != ' ') ++j;
        if (j > i) partes.emplace_back(resto.substr(i, j - i));
        i = j;
    }
    if (partes.size() < 4) {
        return 0;
    }
    static constexpr const char* kMeses[] = {"jan", "feb", "mar", "apr", "may", "jun",
                                             "jul", "aug", "sep", "oct", "nov", "dec"};
    const std::string mes_txt = Normalizar(partes[1]).substr(0, 3);
    unsigned mes = 0;
    for (unsigned m = 0; m < 12; ++m) {
        if (mes_txt == kMeses[m]) mes = m + 1;
    }
    const int dia = std::atoi(partes[0].c_str());
    const int ano = std::atoi(partes[2].c_str());
    const std::string& hora_txt = partes[3];
    if (mes == 0 || dia < 1 || dia > 31 || ano < 1970 || hora_txt.size() < 5 || hora_txt[2] != ':') {
        return 0;
    }
    const int hora = std::atoi(hora_txt.substr(0, 2).c_str());
    const int minuto = std::atoi(hora_txt.substr(3, 2).c_str());
    if (hora > 23 || minuto > 59) {
        return 0;
    }
    int fuso_min = 0;  // GMT / UT / +0000
    if (partes.size() >= 5) {
        const std::string& z = partes[4];
        if ((z[0] == '+' || z[0] == '-') && z.size() == 5) {
            const int hh = std::atoi(z.substr(1, 2).c_str());
            const int mm = std::atoi(z.substr(3, 2).c_str());
            fuso_min = (z[0] == '+' ? 1 : -1) * (hh * 60 + mm);
        }
    }
    return DiasDesdeEpoca(ano, mes, static_cast<unsigned>(dia)) * 1440 + hora * 60 + minuto - fuso_min;
}

struct Uf {
    const char* sigla;
    const char* nome;
};

constexpr Uf kUfs[] = {
    {"ac", "Acre"},           {"al", "Alagoas"},          {"ap", "Amapá"},
    {"am", "Amazonas"},       {"ba", "Bahia"},            {"ce", "Ceará"},
    {"df", "Distrito Federal"}, {"es", "Espírito Santo"}, {"go", "Goiás"},
    {"ma", "Maranhão"},       {"mt", "Mato Grosso"},      {"ms", "Mato Grosso do Sul"},
    {"mg", "Minas Gerais"},   {"pa", "Pará"},             {"pb", "Paraíba"},
    {"pr", "Paraná"},         {"pe", "Pernambuco"},       {"pi", "Piauí"},
    {"rj", "Rio de Janeiro"}, {"rn", "Rio Grande do Norte"}, {"rs", "Rio Grande do Sul"},
    {"ro", "Rondônia"},       {"rr", "Roraima"},          {"sc", "Santa Catarina"},
    {"sp", "São Paulo"},      {"se", "Sergipe"},          {"to", "Tocantins"},
};

const char* EstadoDaSigla(std::string_view sigla) {
    const std::string s = Normalizar(Aparar(sigla));
    for (const auto& uf : kUfs) {
        if (s == uf.sigla) {
            return uf.nome;
        }
    }
    return nullptr;
}

struct Moeda {
    const char* codigo;
    const char* nome;
    const char* palavra;  // como se fala, normalizado (vazio = só pelo código)
};

// Ordem importa: os nomes compostos vêm antes de "dolar" e "peso".
constexpr Moeda kMoedas[] = {
    {"CAD", "Dólar canadense", "dolar canadense"},
    {"AUD", "Dólar australiano", "dolar australiano"},
    {"USD", "Dólar americano", "dolar"},
    {"EUR", "Euro", "euro"},
    {"GBP", "Libra esterlina", "libra"},
    {"ARS", "Peso argentino", "peso argentino"},
    {"CLP", "Peso chileno", "peso chileno"},
    {"MXN", "Peso mexicano", "peso mexicano"},
    {"UYU", "Peso uruguaio", "peso uruguaio"},
    {"PYG", "Guarani paraguaio", "guarani"},
    {"JPY", "Iene japonês", "iene"},
    {"CNY", "Yuan chinês", "yuan"},
    {"CHF", "Franco suíço", "franco"},
};

}  // namespace

std::string CodificarUrl(std::string_view texto) {
    static constexpr char kHex[] = "0123456789ABCDEF";
    std::string saida;
    saida.reserve(texto.size() * 3);
    for (char ch : texto) {
        const auto c = static_cast<unsigned char>(ch);
        const bool livre = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
                           (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.' || c == '~';
        if (livre) {
            saida += ch;
        } else {
            saida += '%';
            saida += kHex[c >> 4];
            saida += kHex[c & 0x0F];
        }
    }
    return saida;
}

std::string DecodificarEntidades(std::string_view texto) {
    std::string saida;
    saida.reserve(texto.size());
    for (size_t i = 0; i < texto.size(); ++i) {
        if (texto[i] != '&') {
            saida += texto[i];
            continue;
        }
        const size_t fim = texto.find(';', i + 1);
        if (fim == std::string_view::npos || fim - i > 10) {
            saida += '&';
            continue;
        }
        const std::string_view nome = texto.substr(i + 1, fim - i - 1);
        bool entendi = true;
        if (nome == "amp") saida += '&';
        else if (nome == "lt") saida += '<';
        else if (nome == "gt") saida += '>';
        else if (nome == "quot") saida += '"';
        else if (nome == "apos") saida += '\'';
        else if (nome == "nbsp") saida += ' ';
        else if (nome.size() >= 2 && nome[0] == '#') {
            const bool hex = nome[1] == 'x' || nome[1] == 'X';
            const std::string numero(nome.substr(hex ? 2 : 1));
            char* resto = nullptr;
            const unsigned long codigo = std::strtoul(numero.c_str(), &resto, hex ? 16 : 10);
            if (numero.empty() || resto == nullptr || *resto != '\0') {
                entendi = false;
            } else {
                AnexarUtf8(saida, static_cast<uint32_t>(codigo));
            }
        } else {
            entendi = false;
        }
        if (entendi) {
            i = fim;
        } else {
            saida += '&';
        }
    }
    return saida;
}

std::string RemoverTags(std::string_view texto) {
    std::string saida;
    saida.reserve(texto.size());
    bool dentro = false;
    bool espaco = true;  // evita espaço no começo
    for (char c : texto) {
        if (c == '<') {
            dentro = true;
            continue;
        }
        if (dentro) {
            if (c == '>') {
                dentro = false;
            }
            continue;
        }
        if (EhEspaco(c)) {
            if (!espaco) {
                saida += ' ';
                espaco = true;
            }
            continue;
        }
        saida += c;
        espaco = false;
    }
    if (!saida.empty() && saida.back() == ' ') {
        saida.pop_back();
    }
    return saida;
}

int ItensCompletos(std::string_view xml) {
    int n = 0;
    for (size_t pos = xml.find("</item>"); pos != std::string_view::npos;
         pos = xml.find("</item>", pos + 7)) {
        ++n;
    }
    return n;
}

std::vector<Noticia> ExtrairNoticias(std::string_view xml, size_t maximo) {
    std::vector<Noticia> lista;
    size_t pos = 0;
    while (lista.size() < maximo) {
        const size_t ini = xml.find("<item>", pos);
        if (ini == std::string_view::npos) {
            break;
        }
        const size_t fim = xml.find("</item>", ini);
        if (fim == std::string_view::npos) {
            break;
        }
        const std::string_view item = xml.substr(ini, fim - ini);
        pos = fim + 7;

        Noticia n;
        n.titulo = Aparar(DecodificarEntidades(SemCdata(Entre(item, "<title>", "</title>"))));
        if (n.titulo.empty()) {
            continue;
        }
        const size_t fonte_ini = item.find("<source");
        if (fonte_ini != std::string_view::npos) {
            n.fonte = Aparar(DecodificarEntidades(SemCdata(Entre(item.substr(fonte_ini), ">", "</source>"))));
        }
        if (!n.fonte.empty()) {
            const std::string sufixo = " - " + n.fonte;
            if (n.titulo.size() > sufixo.size() && n.titulo.ends_with(sufixo)) {
                n.titulo.resize(n.titulo.size() - sufixo.size());
            }
        }
        const std::string data = Aparar(Entre(item, "<pubDate>", "</pubDate>"));
        n.quando = DataBrasilia(data);
        n.minutos = MinutosUtc(data);
        lista.push_back(std::move(n));
    }
    return lista;
}

std::string DataBrasilia(std::string_view data) {
    const int64_t utc = MinutosUtc(data);
    if (utc == 0) {
        return "";
    }
    const int64_t minutos = utc - 3 * 60;  // Brasília (sem horário de verão desde 2019)
    const int64_t dias = minutos >= 0 ? minutos / 1440 : (minutos - 1439) / 1440;
    const int64_t no_dia = minutos - dias * 1440;
    unsigned m = 0;
    unsigned d = 0;
    DataDosDias(dias, m, d);
    return DoisDigitos(d) + "/" + DoisDigitos(m) + ", " + std::to_string(no_dia / 60) + "h" +
           DoisDigitos(static_cast<unsigned>(no_dia % 60));
}

void MaisRecentes(std::vector<Noticia>& lista, size_t maximo) {
    std::stable_sort(lista.begin(), lista.end(),
                     [](const Noticia& a, const Noticia& b) { return a.minutos > b.minutos; });
    if (lista.size() > maximo) {
        lista.resize(maximo);
    }
}

const char* DescreverTempo(int codigo) {
    switch (codigo) {
        case 0: return "céu limpo";
        case 1: return "predominantemente limpo";
        case 2: return "parcialmente nublado";
        case 3: return "nublado";
        case 45:
        case 48: return "neblina";
        case 51: return "garoa fraca";
        case 53: return "garoa";
        case 55: return "garoa forte";
        case 56:
        case 57: return "garoa congelante";
        case 61: return "chuva fraca";
        case 63: return "chuva moderada";
        case 65: return "chuva forte";
        case 66:
        case 67: return "chuva congelante";
        case 71: return "neve fraca";
        case 73: return "neve";
        case 75: return "neve forte";
        case 77: return "grãos de neve";
        case 80: return "pancadas de chuva fracas";
        case 81: return "pancadas de chuva";
        case 82: return "pancadas de chuva fortes";
        case 85:
        case 86: return "pancadas de neve";
        case 95: return "trovoadas";
        case 96:
        case 99: return "trovoadas com granizo";
        default: return "tempo variável";
    }
}

std::string FormatarDecimal(double valor, int casas) {
    if (!std::isfinite(valor)) {
        return "?";
    }
    casas = std::clamp(casas, 0, 6);
    long long escala = 1;
    for (int k = 0; k < casas; ++k) escala *= 10;
    const long long total = std::llround(std::fabs(valor) * static_cast<double>(escala));
    const long long inteira = total / escala;
    const long long fracao = total % escala;

    std::string digitos = std::to_string(inteira);
    std::string com_pontos;
    const int n = static_cast<int>(digitos.size());
    for (int k = 0; k < n; ++k) {
        com_pontos += digitos[k];
        const int faltam = n - k - 1;
        if (faltam > 0 && faltam % 3 == 0) com_pontos += '.';
    }
    std::string saida = (valor < 0 && total != 0) ? "-" + com_pontos : com_pontos;
    if (casas > 0) {
        std::string f = std::to_string(fracao);
        while (static_cast<int>(f.size()) < casas) f = "0" + f;
        saida += "," + f;
    }
    return saida;
}

std::string NumeroUrl(double valor, int casas) {
    std::string s = FormatarDecimal(valor, casas);
    std::string saida;
    for (char ch : s) {
        if (ch == '.') continue;          // separador de milhar
        saida += (ch == ',') ? '.' : ch;  // vírgula decimal -> ponto
    }
    return saida;
}

std::string Inteiro(double valor) {
    if (!std::isfinite(valor)) {
        return "?";
    }
    const long long n = std::llround(valor);
    return std::to_string(n == 0 ? 0LL : n);
}

std::string Encurtar(std::string_view texto, size_t maximo) {
    if (texto.size() <= maximo) {
        return std::string(texto);
    }
    size_t corte = maximo;
    while (corte > 0 && (static_cast<unsigned char>(texto[corte]) & 0xC0) == 0x80) {
        --corte;
    }
    std::string_view parte = texto.substr(0, corte);
    const size_t ponto = parte.rfind(". ");
    if (ponto != std::string_view::npos && ponto >= maximo * 6 / 10) {
        return std::string(parte.substr(0, ponto + 1));
    }
    return std::string(parte) + "...";
}

Local SepararLocal(std::string_view texto) {
    std::string t = Aparar(texto);
    Local local;
    size_t corte = std::string::npos;
    size_t pular = 0;
    for (const std::string_view sep : {std::string_view(","), std::string_view(" - "),
                                       std::string_view("/")}) {
        const size_t p = t.find(sep);
        if (p != std::string::npos && p < corte) {
            corte = p;
            pular = sep.size();
        }
    }
    std::string resto;
    if (corte != std::string::npos) {
        local.nome = Aparar(std::string_view(t).substr(0, corte));
        resto = Aparar(std::string_view(t).substr(corte + pular));
    } else {
        // "Santos SP": a última palavra pode ser a sigla do estado
        const size_t espaco = t.rfind(' ');
        if (espaco != std::string::npos && t.size() - espaco - 1 == 2 &&
            EstadoDaSigla(std::string_view(t).substr(espaco + 1)) != nullptr) {
            local.nome = Aparar(std::string_view(t).substr(0, espaco));
            resto = t.substr(espaco + 1);
        } else {
            local.nome = t;
        }
    }
    if (!resto.empty()) {
        const char* estado = resto.size() == 2 ? EstadoDaSigla(resto) : nullptr;
        local.estado = estado != nullptr ? estado : resto;
    }
    return local;
}

std::string SemAcento(std::string_view texto) {
    return Normalizar(texto);
}

bool ContemSemAcento(std::string_view texto, std::string_view trecho) {
    if (trecho.empty()) {
        return true;
    }
    return Normalizar(texto).find(Normalizar(trecho)) != std::string::npos;
}

std::vector<std::string> CodigosMoedas(std::string_view texto) {
    std::string norm = Normalizar(texto);
    std::vector<std::pair<size_t, std::string>> achados;

    // Palavras ("dólar", "euro"...). Apaga o trecho achado para "dolar canadense" não contar como USD.
    for (const auto& m : kMoedas) {
        const std::string palavra = m.palavra;
        for (size_t p = norm.find(palavra); p != std::string::npos; p = norm.find(palavra, p + 1)) {
            achados.emplace_back(p, m.codigo);
            std::fill(norm.begin() + static_cast<std::ptrdiff_t>(p),
                      norm.begin() + static_cast<std::ptrdiff_t>(p + palavra.size()), '#');
        }
    }
    // Códigos de 3 letras: maiúsculas no texto original, ou um código que a lista conhece.
    for (size_t i = 0; i < texto.size();) {
        if (!std::isalpha(static_cast<unsigned char>(texto[i]))) {
            ++i;
            continue;
        }
        size_t j = i;
        while (j < texto.size() && std::isalpha(static_cast<unsigned char>(texto[j]))) ++j;
        if (j - i == 3) {
            std::string codigo(texto.substr(i, 3));
            bool maiusculo = true;
            for (char& c : codigo) {
                if (c >= 'a' && c <= 'z') {
                    maiusculo = false;
                    c = static_cast<char>(c - 'a' + 'A');
                }
            }
            bool conhecido = false;
            for (const auto& m : kMoedas) conhecido = conhecido || codigo == m.codigo;
            if ((maiusculo || conhecido) && codigo != "BRL") {
                achados.emplace_back(i, codigo);
            }
        }
        i = j;
    }
    std::stable_sort(achados.begin(), achados.end(),
                     [](const auto& a, const auto& b) { return a.first < b.first; });
    std::vector<std::string> codigos;
    for (auto& [pos, codigo] : achados) {
        if (std::find(codigos.begin(), codigos.end(), codigo) == codigos.end() && codigos.size() < 6) {
            codigos.push_back(codigo);
        }
    }
    return codigos;
}

std::string NomeMoeda(std::string_view codigo) {
    for (const auto& m : kMoedas) {
        if (codigo == m.codigo) {
            return m.nome;
        }
    }
    return std::string(codigo);
}

}  // namespace assistente::texto
