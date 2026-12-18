#!/usr/bin/env python3
"""
Gera o índice de preços de remédios que a assistente consulta por voz.

Fonte: lista de Preços Máximos ao Consumidor (PMC) da CMED/Anvisa, publicada
todo mês em https://www.gov.br/anvisa/pt-br/assuntos/medicamentos/cmed/precos

Saída: pasta com arquivos pequenos de texto (p/<chave>.tsv), um por começo de
palavra (4 letras), para o aparelho baixar só o pedaço que precisa.
Cada linha: substância, produto, apresentação, tipo, PMC em centavos, comercializado.
O PMC usado é o de São Paulo: ICMS 18% (genéricos 12%).

Uso:
  python assistente/gerar_precos.py saida/            (baixa a lista mais recente)
  python assistente/gerar_precos.py saida/ lista.xlsx (usa um arquivo já baixado, XLSX ou CSV)
"""

import re
import sys
import unicodedata
import urllib.request
from collections import defaultdict
from pathlib import Path

PAGINA = "https://www.gov.br/anvisa/pt-br/assuntos/medicamentos/cmed/precos"
# Plano B: os dados abertos da Anvisa (mesmas colunas, em CSV). O site gov.br recusa os
# servidores do GitHub; este endereço, até agora, não.
DADOS_ABERTOS = "https://dados.anvisa.gov.br/dados/TA_PRECO_MEDICAMENTO.csv"
NAVEGADOR = ("Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 (KHTML, like Gecko) "
             "Chrome/130.0 Safari/537.36")
IGNORAR = {"de", "da", "do", "das", "dos", "com", "sem", "para", "e"}
# Nomes de sal e de hidratação: aparecem em milhares de remédios e não servem para achar um.
# A MESMA lista está no aparelho (internet_texto.cc, kSais).
SAIS = {"cloridrato", "dicloridrato", "hidrocloreto", "bromidrato", "sodico", "sodica", "sodio",
        "potassico", "potassica", "potassio", "calcico", "calcica", "magnesico", "monoidratado",
        "monoidratada", "diidratado", "diidratada", "triidratado", "triidratada", "hidratado",
        "hidratada", "tri", "hemi", "hemitartarato", "tartarato", "acetato", "fosfato", "sulfato",
        "maleato", "succinato", "besilato", "mesilato", "citrato", "propionato", "dipropionato",
        "valerato", "fumarato", "cloreto", "carbonato", "base", "associacao"}
TIPOS = {"genérico": "G", "similar": "S", "novo": "N", "biológico": "B", "específico": "E",
         "fitoterápico": "F"}


def normalizar(texto: str) -> str:
    texto = unicodedata.normalize("NFD", texto or "")
    return "".join(c for c in texto if unicodedata.category(c) != "Mn").lower()


def palavras(texto: str):
    return [p for p in re.findall(r"[a-z]+", normalizar(texto)) if len(p) >= 3 and p not in IGNORAR]


def chaves(substancia: str, produto: str):
    """Mesma regra do aparelho: palavras de 3+ letras, chave = 4 primeiras letras.
    Nomes de sal só contam quando a substância não tem outra palavra (ex.: cloreto de potássio)."""
    da_substancia = palavras(substancia)
    boas = [p for p in da_substancia + palavras(produto) if p not in SAIS]
    if not any(p not in SAIS for p in da_substancia):
        boas += da_substancia
    return {p[:4] for p in boas}


def data_do_arquivo(url: str) -> str:
    """Data de 'Last-Modified' do servidor, como DD/MM/AAAA."""
    import subprocess
    from email.utils import parsedate_to_datetime

    r = subprocess.run(["curl", "-fsSI", "--max-time", "60", "-A", NAVEGADOR, url], capture_output=True)
    for linha in r.stdout.decode(errors="replace").splitlines():
        if linha.lower().startswith("last-modified:"):
            return parsedate_to_datetime(linha.split(":", 1)[1].strip()).strftime("%d/%m/%Y")
    return ""


def baixar(url: str, tentativas: int = 5) -> bytes:
    """Usa o curl (o site do governo às vezes recusa o cliente do Python) e tenta algumas vezes."""
    import shutil
    import subprocess
    import time

    for tentativa in range(1, tentativas + 1):
        if shutil.which("curl"):
            r = subprocess.run(["curl", "-fsSL", "--retry", "3", "--max-time", "300", "-A", NAVEGADOR,
                                "-H", "Accept-Language: pt-BR,pt;q=0.9", url], capture_output=True)
            if r.returncode == 0 and r.stdout:
                return r.stdout
            print(f"Tentativa {tentativa}: curl falhou ({r.returncode}) {r.stderr.decode(errors='replace')[:200]}")
        else:
            try:
                pedido = urllib.request.Request(url, headers={"User-Agent": NAVEGADOR})
                with urllib.request.urlopen(pedido, timeout=180) as resposta:
                    return resposta.read()
            except OSError as erro:
                print(f"Tentativa {tentativa}: {erro}")
        if tentativa < tentativas:
            time.sleep(10 * tentativa)
    raise OSError(f"Não consegui baixar {url}")


def lista_mais_recente(destino: Path) -> Path:
    """Lista do site da CMED (a mais nova); se o site recusar, os dados abertos da Anvisa."""
    try:
        html = baixar(PAGINA, tentativas=2).decode("utf-8", "replace")
        links = re.findall(r'href="([^"]*lista_pmc_(\d{8})[^"]*\.xlsx[^"]*)"', html)
        if not links:
            raise OSError("não achei a lista PMC na página da CMED (o site mudou?)")
        link, _ = max(links, key=lambda par: par[1])
        if link.startswith("/"):
            link = "https://www.gov.br" + link
        print("Baixando", link)
        arquivo = destino / "lista_pmc.xlsx"
        arquivo.write_bytes(baixar(link))
        return arquivo
    except OSError as erro:
        print(f"Site da CMED indisponível ({erro}); usando os dados abertos da Anvisa.")
    arquivo = destino / "lista_pmc.csv"
    arquivo.write_bytes(baixar(DADOS_ABERTOS))
    (destino / "lista_pmc.data").write_text(data_do_arquivo(DADOS_ABERTOS))
    return arquivo


def ler_tabela(planilha: Path):
    """Devolve (data de publicação, cabeçalho, linhas) de uma lista em XLSX ou CSV."""
    if planilha.suffix.lower() == ".csv":
        import csv

        data_txt = planilha.with_suffix(".data")
        publicada = data_txt.read_text().strip() if data_txt.exists() else ""
        texto = planilha.read_bytes().decode("utf-8-sig", errors="replace")
        linhas = csv.reader(texto.splitlines(), delimiter=";")
        return publicada, next(linhas), linhas

    import openpyxl

    livro = openpyxl.load_workbook(planilha, read_only=True, data_only=True)
    publicada = ""
    for aba in livro.worksheets:
        for linha in aba.iter_rows(max_row=10, values_only=True):
            for celula in linha:
                achado = re.search(r"Publicada em (\d{2}/\d{2}/\d{4})", str(celula or ""))
                if achado:
                    publicada = achado.group(1)
    aba = next(a for a in livro.worksheets if "PMC" in a.title.upper())
    linhas = aba.iter_rows(values_only=True)
    return publicada, next(linhas), linhas


def centavos(valor) -> int:
    if valor is None:
        return 0
    texto = str(valor).strip().replace(".", "").replace(",", ".")
    try:
        return round(float(texto) * 100)
    except ValueError:
        return 0


def limpar(texto) -> str:
    return re.sub(r"\s+", " ", str(texto or "")).replace("\t", " ").strip()


def main() -> None:
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    saida = Path(sys.argv[1])
    (saida / "p").mkdir(parents=True, exist_ok=True)
    planilha = Path(sys.argv[2]) if len(sys.argv) > 2 else lista_mais_recente(saida)

    publicada, cabecalho, linhas = ler_tabela(planilha)
    cabecalho = [normalizar(limpar(c)) for c in cabecalho]

    def coluna(*nomes):
        for nome in nomes:
            for i, c in enumerate(cabecalho):
                if c == nome or (nome.endswith("*") and c.startswith(nome[:-1])):
                    return i
        sys.exit(f"Coluna não encontrada: {nomes}")

    c_subst = coluna("substancia")
    c_prod = coluna("produto")
    c_apres = coluna("apresentacao")
    c_tipo = coluna("tipo de produto (status do produto)", "tipo de produto*")
    c_pmc12 = coluna("pmc 12 %")
    c_pmc18 = coluna("pmc 18 %")
    c_hosp = coluna("restricao hospitalar")
    c_venda = coluna("comercializacao*")

    grupos = defaultdict(list)
    total = 0
    for linha in linhas:
        if not linha or len(linha) <= max(c_venda, c_pmc18, c_hosp) or not linha[c_subst]:
            continue
        if normalizar(limpar(linha[c_hosp])) == "sim":
            continue  # só vendido para hospitais
        tipo_txt = normalizar(limpar(linha[c_tipo]))
        tipo = next((codigo for nome, codigo in TIPOS.items() if tipo_txt.startswith(normalizar(nome))), "O")
        preco = centavos(linha[c_pmc12] if tipo == "G" else linha[c_pmc18])
        if preco <= 0:
            continue
        subst, prod, apres = limpar(linha[c_subst]), limpar(linha[c_prod]), limpar(linha[c_apres])[:70]
        vendido = "1" if normalizar(limpar(linha[c_venda])) == "sim" else "0"
        registro = "\t".join([subst, prod, apres, tipo, str(preco), vendido]) + "\n"
        for chave in chaves(subst, prod):
            grupos[chave].append(registro)
        total += 1

    for chave, registros in grupos.items():
        texto = f"#{publicada}\n" + "".join(sorted(set(registros)))
        (saida / "p" / f"{chave}.tsv").write_text(texto, encoding="utf-8")
    (saida / "LEIA-ME.txt").write_text(
        f"Preços Máximos ao Consumidor (CMED/Anvisa), lista publicada em {publicada}.\n"
        f"{total} apresentações, {len(grupos)} arquivos. Gerado por assistente/gerar_precos.py.\n",
        encoding="utf-8")
    maiores = sorted(((len((saida / "p" / f"{c}.tsv").read_bytes()), c) for c in grupos), reverse=True)[:5]
    print(f"Lista de {publicada}: {total} apresentações em {len(grupos)} arquivos. Maiores: {maiores}")


if __name__ == "__main__":
    main()
