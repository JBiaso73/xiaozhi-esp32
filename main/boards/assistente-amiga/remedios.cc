// Preço de remédios pela tabela CMED. Ver remedios.h.

#include "remedios.h"

#include "internet_texto.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <set>

namespace assistente::remedios {
namespace {

// A MESMA lista de assistente/gerar_precos.py (IGNORAR e SAIS).
const std::set<std::string, std::less<>> kIgnorar = {
    "de", "da", "do", "das", "dos", "com", "sem", "para", "e", "mcg", "remedio", "remedios",
    "preco", "precos", "quanto", "custa", "valor", "caixa", "unidades", "medicamento"};
const std::set<std::string, std::less<>> kSais = {
    "cloridrato", "dicloridrato", "hidrocloreto", "bromidrato", "sodico", "sodica", "sodio",
    "potassico", "potassica", "potassio", "calcico", "calcica", "magnesico", "monoidratado",
    "monoidratada", "diidratado", "diidratada", "triidratado", "triidratada", "hidratado",
    "hidratada", "tri", "hemi", "hemitartarato", "tartarato", "acetato", "fosfato", "sulfato",
    "maleato", "succinato", "besilato", "mesilato", "citrato", "propionato", "dipropionato",
    "valerato", "fumarato", "cloreto", "carbonato", "base", "associacao"};

struct Forma {
    const char* palavra;  // como se fala (sem acento)
    const char* sigla;    // como a CMED escreve, entre espaços
};
constexpr Forma kFormas[] = {
    {"comprimido", " com "}, {"comprimidos", " com "}, {"capsula", " cap "}, {"capsulas", " cap "},
    {"gotas", " gts"},       {"gota", " gts"},         {"xarope", " xpe"},    {"suspensao", " sus "},
    {"solucao", " sol "},    {"injetavel", " inj"},    {"injecao", " inj"},   {"ampola", " amp "},
    {"pomada", " pom"},      {"creme", " crem"},       {"gel", " gel"},       {"spray", " spr"},
    {"tubete", " car "},     {"tubetes", " car "},     {"carpule", " car "},  {"dragea", " drg"},
    {"generico", ""},
};

const Forma* AcharForma(const std::string& palavra) {
    for (const auto& f : kFormas) {
        if (palavra == f.palavra) return &f;
    }
    return nullptr;
}

bool EhLetra(char c) {
    return c >= 'a' && c <= 'z';
}
bool EhDigito(char c) {
    return c >= '0' && c <= '9';
}

// Separa em palavras (só letras) e números (só dígitos).
void Separar(std::string_view texto, std::vector<std::string>& palavras, std::vector<std::string>& numeros) {
    const std::string t = texto::SemAcento(texto);
    for (size_t i = 0; i < t.size();) {
        if (EhLetra(t[i])) {
            size_t j = i;
            while (j < t.size() && EhLetra(t[j])) ++j;
            palavras.emplace_back(t.substr(i, j - i));
            i = j;
        } else if (EhDigito(t[i])) {
            size_t j = i;
            while (j < t.size() && EhDigito(t[j])) ++j;
            std::string inteiro = t.substr(i, j - i);
            std::string decimal;
            size_t k = j;
            if (k + 1 < t.size() && (t[k] == ',' || t[k] == '.') && EhDigito(t[k + 1])) {
                ++k;
                while (k < t.size() && EhDigito(t[k])) decimal += t[k++];
            }
            size_t m = k;
            while (m < t.size() && t[m] == ' ') ++m;
            if (m < t.size() && t[m] == '%') {
                // Concentração em %: 2% = 20 mg/mL, 0,5% = 5 mg/mL (como a CMED escreve).
                if (decimal.size() <= 1) {
                    const long mg_ml = std::atol(inteiro.c_str()) * 10 + (decimal.empty() ? 0 : decimal[0] - '0');
                    numeros.emplace_back(std::to_string(mg_ml));
                }
                i = m + 1;
                continue;
            }
            numeros.emplace_back(inteiro);
            if (!decimal.empty()) numeros.emplace_back(decimal);
            i = k;
        } else {
            ++i;
        }
    }
}

// Palavra que começa uma palavra do texto ("amoxi" acha "amoxicilina").
bool TemPalavra(const std::string& texto, const std::string& palavra) {
    for (size_t p = texto.find(palavra); p != std::string::npos; p = texto.find(palavra, p + 1)) {
        if (p == 0 || !EhLetra(texto[p - 1])) return true;
    }
    return false;
}

// Número inteiro solto ("500" acha "500 MG", não acha "1500" nem "0,500").
bool TemNumero(const std::string& texto, const std::string& numero) {
    for (size_t p = texto.find(numero); p != std::string::npos; p = texto.find(numero, p + 1)) {
        const size_t fim = p + numero.size();
        const bool antes_ok = p == 0 || (!EhDigito(texto[p - 1]) && texto[p - 1] != ',' && texto[p - 1] != '.');
        const bool depois_ok = fim >= texto.size() || !EhDigito(texto[fim]);
        if (antes_ok && depois_ok) return true;
    }
    return false;
}

std::string Palheiro(const Remedio& r) {
    return " " + texto::SemAcento(r.substancia + " " + r.produto + " " + r.apresentacao) + " ";
}

// Quantidade da embalagem ("... X 21" -> 21). 0 quando é volume/peso ou não diz.
int Unidades(const std::string& apresentacao) {
    const size_t x = apresentacao.rfind(" X ");
    if (x == std::string::npos) return 0;
    size_t i = x + 3;
    size_t j = i;
    while (j < apresentacao.size() && EhDigito(apresentacao[j])) ++j;
    if (j == i) return 0;
    if (j < apresentacao.size() && apresentacao[j] == ' ' && j + 1 < apresentacao.size() &&
        !(apresentacao[j + 1] == '+' || apresentacao[j + 1] == '(')) {
        return 0;  // "X 150 ML", "X 30 G": é volume ou peso
    }
    return std::atoi(apresentacao.substr(i, j - i).c_str());
}

// "CX 50 FR", "CT 25 AMP": caixa com muitos frascos/ampolas (uso institucional).
bool MuitosFrascos(const std::string& a) {
    for (const char* caixa : {" ct ", " cx "}) {
        for (size_t p = a.find(caixa); p != std::string::npos; p = a.find(caixa, p + 1)) {
            size_t i = p + 4;
            size_t j = i;
            while (j < a.size() && EhDigito(a[j])) ++j;
            if (j == i || std::atoi(a.substr(i, j - i).c_str()) < 25) continue;
            for (const char* item : {" fr", " amp", " fa ", " bg"}) {
                if (a.compare(j, std::strlen(item), item) == 0) return true;
            }
        }
    }
    return false;
}

bool EmbalagemGrande(const Remedio& r) {
    const std::string a = " " + texto::SemAcento(r.apresentacao) + " ";
    return Unidades(r.apresentacao) >= 60 || a.find("emb hosp") != std::string::npos ||
           a.find("emb frac") != std::string::npos || MuitosFrascos(a);
}

bool SoUmaSubstancia(const Remedio& r) {
    return r.substancia.find(';') == std::string::npos && r.substancia.find('+') == std::string::npos;
}

const char* NomeTipo(char tipo) {
    switch (tipo) {
        case 'G': return "genérico";
        case 'S': return "similar";
        case 'N': return "referência";
        case 'B': return "biológico";
        case 'E': return "específico";
        case 'F': return "fitoterápico";
        default: return "outro";
    }
}

std::string Reais(long centavos) {
    return "R$ " + texto::FormatarDecimal(static_cast<double>(centavos) / 100.0, 2);
}

template <typename Condicao>
void PreferirSeHouver(std::vector<Remedio>& lista, Condicao condicao) {
    if (std::any_of(lista.begin(), lista.end(), condicao) && !std::all_of(lista.begin(), lista.end(), condicao)) {
        std::erase_if(lista, [&](const Remedio& r) { return !condicao(r); });
    }
}

std::vector<Remedio> Procurar(std::string_view arquivo, const Filtro& filtro) {
    std::vector<Remedio> achados;
    size_t pos = 0;
    while (pos < arquivo.size()) {
        size_t fim = arquivo.find('\n', pos);
        if (fim == std::string_view::npos) fim = arquivo.size();
        Remedio r;
        if (LerLinha(arquivo.substr(pos, fim - pos), r) && filtro.Combina(r)) {
            achados.push_back(std::move(r));
        }
        pos = fim + 1;
    }
    return achados;
}

}  // namespace

std::vector<std::string> Chaves(std::string_view consulta) {
    std::vector<std::string> palavras;
    std::vector<std::string> numeros;
    Separar(consulta, palavras, numeros);
    std::vector<std::string> boas;
    std::vector<std::string> sais;
    for (auto& p : palavras) {
        if (p.size() < 3 || kIgnorar.contains(p) || AcharForma(p) != nullptr) continue;
        (kSais.contains(p) ? sais : boas).push_back(std::move(p));
    }
    // Palavras mais longas primeiro (identificam melhor o remédio); sais só no fim.
    auto mais_longa = [](const std::string& a, const std::string& b) { return a.size() > b.size(); };
    std::stable_sort(boas.begin(), boas.end(), mais_longa);
    std::stable_sort(sais.begin(), sais.end(), mais_longa);
    boas.insert(boas.end(), sais.begin(), sais.end());
    std::vector<std::string> chaves;
    for (const auto& p : boas) {
        std::string chave = p.substr(0, 4);
        if (std::find(chaves.begin(), chaves.end(), chave) == chaves.end() && chaves.size() < 3) {
            chaves.push_back(std::move(chave));
        }
    }
    return chaves;
}

bool LerLinha(std::string_view linha, Remedio& r) {
    if (linha.empty() || linha[0] == '#') return false;
    std::vector<std::string_view> campos;
    size_t pos = 0;
    while (campos.size() < 6) {
        const size_t tab = linha.find('\t', pos);
        campos.push_back(linha.substr(pos, tab == std::string_view::npos ? std::string_view::npos : tab - pos));
        if (tab == std::string_view::npos) break;
        pos = tab + 1;
    }
    if (campos.size() < 5 || campos[3].empty()) return false;
    r.substancia = std::string(campos[0]);
    r.produto = std::string(campos[1]);
    r.apresentacao = std::string(campos[2]);
    r.tipo = campos[3][0];
    r.centavos = std::atol(std::string(campos[4]).c_str());
    r.vendido = campos.size() < 6 || campos[5] != "0";
    return r.centavos > 0 && !r.substancia.empty();
}

Filtro::Filtro(std::string_view consulta) {
    std::vector<std::string> palavras;
    Separar(consulta, palavras, numeros_);
    std::vector<std::string> sais;
    for (auto& p : palavras) {
        if (const Forma* f = AcharForma(p)) {
            if (f->sigla[0] != '\0') formas_.emplace_back(f->sigla);
            continue;
        }
        if (p.size() < 3 || kIgnorar.contains(p)) continue;
        (kSais.contains(p) ? sais : palavras_).push_back(std::move(p));
    }
    if (palavras_.empty()) {
        palavras_ = std::move(sais);  // ex.: "cloreto de potássio"
    }
}

bool Filtro::Combina(const Remedio& r) const {
    const std::string palheiro = Palheiro(r);
    for (const auto& p : palavras_) {
        if (!TemPalavra(palheiro, p)) return false;
    }
    for (const auto& n : numeros_) {
        if (!TemNumero(palheiro, n)) return false;
    }
    return !palavras_.empty();
}

bool Filtro::CombinaForma(const Remedio& r) const {
    const std::string palheiro = Palheiro(r);
    return std::any_of(formas_.begin(), formas_.end(),
                       [&](const std::string& sigla) { return palheiro.find(sigla) != std::string::npos; });
}

std::string Responder(std::string_view arquivo, std::string_view consulta) {
    std::string publicada;
    if (arquivo.starts_with("#")) {
        const size_t fim = arquivo.find('\n');
        publicada = std::string(arquivo.substr(1, fim == std::string_view::npos ? std::string_view::npos : fim - 1));
    }
    Filtro filtro(consulta);
    std::vector<Remedio> achados = Procurar(arquivo, filtro);
    bool sem_dose = false;
    if (achados.empty()) {
        // A dose falada pode não bater com a da tabela (ex.: "2%" x "20 MG/ML"): tenta sem os números.
        std::string so_palavras;
        for (char c : consulta) so_palavras += (c >= '0' && c <= '9') ? ' ' : c;
        achados = Procurar(arquivo, Filtro(so_palavras));
        sem_dose = !achados.empty() && so_palavras != consulta;
    }
    if (achados.empty()) return "";

    PreferirSeHouver(achados, [](const Remedio& r) { return r.vendido; });
    if (filtro.PediuForma()) {
        PreferirSeHouver(achados, [&](const Remedio& r) { return filtro.CombinaForma(r); });
    }
    if (texto::ContemSemAcento(consulta, "generico")) {
        PreferirSeHouver(achados, [](const Remedio& r) { return r.tipo == 'G'; });
    }
    PreferirSeHouver(achados, [](const Remedio& r) { return !EmbalagemGrande(r); });
    if (filtro.Palavras() <= 1) {
        PreferirSeHouver(achados, SoUmaSubstancia);
    }
    std::stable_sort(achados.begin(), achados.end(),
                     [](const Remedio& a, const Remedio& b) { return a.centavos < b.centavos; });

    std::string saida = "Preço máximo ao consumidor em São Paulo";
    if (!publicada.empty()) saida += " (tabela oficial CMED/Anvisa de " + publicada + ")";
    saida += " para \"" + std::string(consulta) + "\": " + std::to_string(achados.size()) +
             (achados.size() == 1 ? " apresentação" : " apresentações");
    if (achados.size() > 1) {
        saida += ", de " + Reais(achados.front().centavos) + " a " + Reais(achados.back().centavos);
    }
    saida += ".";
    if (sem_dose) saida += " (Não achei a dose exata pedida; estas são as doses que existem.)";

    std::vector<size_t> mostrar;
    for (size_t i = 0; i < achados.size() && i < 4; ++i) mostrar.push_back(i);
    for (size_t i = achados.size(); i-- > 4 && mostrar.size() < 6;) mostrar.push_back(i);
    std::sort(mostrar.begin(), mostrar.end());
    for (size_t i : mostrar) {
        const Remedio& r = achados[i];
        saida += "\n- " + r.produto + " (" + NomeTipo(r.tipo) + ") " + r.apresentacao + ": " + Reais(r.centavos);
    }
    saida += "\nÉ o preço MÁXIMO permitido por lei; nas farmácias costuma sair mais barato, principalmente o "
             "genérico. Diga a faixa de preço e a embalagem em uma ou duas frases (ex.: 'genérico a partir "
             "de R$ X, a caixa com 21'), sem ler a lista. Ofereça mandar a lista por e-mail se ela quiser.";
    return saida;
}

}  // namespace assistente::remedios
