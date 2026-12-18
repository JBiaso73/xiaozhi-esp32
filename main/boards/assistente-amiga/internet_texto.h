#ifndef _ASSISTENTE_INTERNET_TEXTO_H_
#define _ASSISTENTE_INTERNET_TEXTO_H_

// Funções de texto usadas pelas ferramentas de internet (clima, notícias,
// pesquisa e câmbio). Não dependem do ESP-IDF: dá para testar no computador.

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace assistente::texto {

struct Noticia {
    std::string titulo;
    std::string fonte;
    std::string quando;  // ex.: "28/11, 10h45" (horário de Brasília)
    int64_t minutos = 0;  // minutos desde 1970 (UTC), para ordenar; 0 = sem data
};

// Codifica um trecho para usar dentro de uma URL (UTF-8, RFC 3986).
std::string CodificarUrl(std::string_view texto);

// Troca &amp; &quot; &#39; &#233; etc. pelos caracteres de verdade.
std::string DecodificarEntidades(std::string_view texto);

// Remove marcações <...> e junta espaços repetidos.
std::string RemoverTags(std::string_view texto);

// Quantos itens completos (<item>...</item>) já chegaram num RSS parcial.
int ItensCompletos(std::string_view xml);

// Lê as primeiras notícias de um RSS do Google Notícias.
std::vector<Noticia> ExtrairNoticias(std::string_view xml, size_t maximo);

// Deixa as mais novas primeiro e fica só com "maximo".
void MaisRecentes(std::vector<Noticia>& lista, size_t maximo);

// "Sat, 28 Nov 2026 13:45:00 GMT" -> "28/11, 10h45" (Brasília, UTC-3). Vazio se não entender.
std::string DataBrasilia(std::string_view data_rfc822);

// Descrição em português do código de tempo da OMM usado pelo Open-Meteo.
const char* DescreverTempo(int codigo);

// 5.4984 -> "5,50"; 512345.6 -> "512.345,60"
std::string FormatarDecimal(double valor, int casas);

// Número para URL, com ponto decimal e sem separador de milhar: -23.96083 -> "-23.9608".
std::string NumeroUrl(double valor, int casas);

// Arredonda para inteiro, em texto ("-0" vira "0").
std::string Inteiro(double valor);

// Corta em até "maximo" bytes sem quebrar um caractere UTF-8, de preferência no fim de uma frase.
std::string Encurtar(std::string_view texto, size_t maximo);

// "Lambari, MG" -> nome "Lambari", estado "Minas Gerais".
struct Local {
    std::string nome;
    std::string estado;
};
Local SepararLocal(std::string_view texto);

// Minúsculas e sem acentos ("Lidocaína" -> "lidocaina").
std::string SemAcento(std::string_view texto);

// Compara ignorando maiúsculas e acentos comuns do português.
bool ContemSemAcento(std::string_view texto, std::string_view trecho);

// "dólar, euro" ou "USD,EUR" -> {"USD","EUR"} (no máximo 6, sem repetir).
std::vector<std::string> CodigosMoedas(std::string_view texto);

// Nome em português de uma moeda ("USD" -> "Dólar americano"); o próprio código se não conhecer.
std::string NomeMoeda(std::string_view codigo);

}  // namespace assistente::texto

#endif
