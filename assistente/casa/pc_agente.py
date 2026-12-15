#!/usr/bin/env python3
"""
Agente do PC de casa: avisa que o PC está ligado e tira foto da webcam quando pedirem.

A cada 30 segundos manda um "sinal de vida" para o Apps Script da casa
(assistente/casa/Casa.gs). Se houver uma foto pedida (pelo painel, pela planilha
ou pelo Claude), tira UMA foto da webcam e envia. A webcam não fica ligada: ela
só é aberta na hora da foto (a luz dela acende por um ou dois segundos).

INSTALAÇÃO NO WINDOWS (uma vez):
  1. Instale o Python 3 (python.org; marque "Add python.exe to PATH").
  2. No Prompt de Comando:   pip install opencv-python psutil
  3. Copie esta pasta (assistente/casa) para o PC, por exemplo C:\\casa
  4. Copie pc_agente.exemplo.ini para pc_agente.ini e preencha a URL /exec e o TOKEN
     do Apps Script da casa.
  5. Teste:   python C:\\casa\\pc_agente.py --teste
     (manda um sinal, tira uma foto e envia; confira no painel)
  6. Para iniciar sozinho com o Windows: Win+R, digite  shell:startup  e, na pasta
     que abrir, crie um atalho com o destino:
        pythonw.exe C:\\casa\\pc_agente.py
     (pythonw roda sem janela). O registro fica em pc_agente.log, ao lado do script.

Só usa a biblioteca padrão do Python, mais opencv-python (webcam) e psutil
(opcional: CPU, memória e tempo ligado).
"""

import argparse
import base64
import configparser
import json
import logging
import logging.handlers
import platform
import socket
import sys
import time
import urllib.error
import urllib.request
from pathlib import Path

PASTA = Path(__file__).resolve().parent
VERSAO = "1"

log = logging.getLogger("pc_agente")


def configurar_log() -> None:
    log.setLevel(logging.INFO)
    fmt = logging.Formatter("%(asctime)s %(levelname)s %(message)s", "%Y-%m-%d %H:%M:%S")
    arquivo = logging.handlers.RotatingFileHandler(PASTA / "pc_agente.log", maxBytes=500_000,
                                                   backupCount=2, encoding="utf-8")
    arquivo.setFormatter(fmt)
    log.addHandler(arquivo)
    if sys.stdout is not None:  # pythonw não tem console
        tela = logging.StreamHandler(sys.stdout)
        tela.setFormatter(fmt)
        log.addHandler(tela)


def ler_config() -> dict:
    ini = configparser.ConfigParser()
    caminho = PASTA / "pc_agente.ini"
    if not ini.read(caminho, encoding="utf-8"):
        sys.exit(f"Falta o arquivo {caminho}. Copie pc_agente.exemplo.ini e preencha.")
    c = ini["casa"]
    cfg = {
        "url": c.get("url", "").strip(),
        "token": c.get("token", "").strip(),
        "camera": c.getint("camera", 0),
        "intervalo": max(10, c.getint("intervalo_segundos", 30)),
        "largura": c.getint("largura_foto", 1280),
        "qualidade": min(95, max(40, c.getint("qualidade_jpeg", 80))),
    }
    if not cfg["url"].startswith("https://script.google.com/") or not cfg["url"].endswith("/exec"):
        sys.exit("A url no pc_agente.ini deve ser a do Apps Script da casa, terminando em /exec.")
    if len(cfg["token"]) < 16:
        sys.exit("Preencha o token no pc_agente.ini (o mesmo TOKEN do Apps Script da casa).")
    return cfg


def chamar(cfg: dict, acao: str, dados: dict, tempo_limite: int = 30) -> dict:
    """POST para o Apps Script. O Google responde 302; o urllib segue sozinho (como GET)."""
    corpo = dict(dados, token=cfg["token"], acao=acao, versao="pc-" + VERSAO)
    pedido = urllib.request.Request(cfg["url"], data=json.dumps(corpo).encode("utf-8"),
                                    headers={"Content-Type": "application/json"}, method="POST")
    with urllib.request.urlopen(pedido, timeout=tempo_limite) as resposta:
        r = json.loads(resposta.read().decode("utf-8"))
    if not r.get("ok"):
        raise RuntimeError(r.get("erro", "erro desconhecido no Apps Script"))
    return r


def info_do_pc() -> dict:
    info = {"host": socket.gethostname(), "sistema": platform.platform(terse=True)}
    try:
        import psutil  # opcional
        info["ligado_min"] = int((time.time() - psutil.boot_time()) / 60)
        info["cpu"] = psutil.cpu_percent(interval=0.5)
        info["memoria"] = psutil.virtual_memory().percent
    except ImportError:
        pass
    return info


def tirar_foto(cfg: dict) -> bytes:
    """Abre a webcam, descarta os primeiros quadros (exposição se ajustando) e devolve um JPEG."""
    import cv2  # pip install opencv-python

    no_windows = sys.platform.startswith("win")
    cam = cv2.VideoCapture(cfg["camera"], cv2.CAP_DSHOW if no_windows else cv2.CAP_ANY)
    try:
        if not cam.isOpened():
            raise RuntimeError(f"webcam {cfg['camera']} não abriu (outro programa usando?)")
        cam.set(cv2.CAP_PROP_FRAME_WIDTH, 1920)
        cam.set(cv2.CAP_PROP_FRAME_HEIGHT, 1080)
        quadro = None
        fim = time.time() + 3.0
        lidos = 0
        while time.time() < fim and lidos < 25:
            ok, q = cam.read()
            if ok:
                quadro = q
                lidos += 1
        if quadro is None:
            raise RuntimeError("a webcam abriu mas não mandou imagem")
    finally:
        cam.release()

    altura, largura = quadro.shape[:2]
    if largura > cfg["largura"]:
        nova_altura = int(altura * cfg["largura"] / largura)
        quadro = cv2.resize(quadro, (cfg["largura"], nova_altura), interpolation=cv2.INTER_AREA)
    carimbo = time.strftime("%d/%m/%Y %H:%M:%S")
    cv2.putText(quadro, carimbo, (12, quadro.shape[0] - 14), cv2.FONT_HERSHEY_SIMPLEX, 0.7,
                (0, 0, 0), 4, cv2.LINE_AA)
    cv2.putText(quadro, carimbo, (12, quadro.shape[0] - 14), cv2.FONT_HERSHEY_SIMPLEX, 0.7,
                (255, 255, 255), 1, cv2.LINE_AA)
    ok, jpeg = cv2.imencode(".jpg", quadro, [int(cv2.IMWRITE_JPEG_QUALITY), cfg["qualidade"]])
    if not ok:
        raise RuntimeError("não consegui gerar o JPEG")
    return jpeg.tobytes()


def enviar_foto(cfg: dict) -> None:
    try:
        jpeg = tirar_foto(cfg)
    except Exception as erro:  # avisa o Apps Script para não ficar esperando
        log.error("Foto falhou: %s", erro)
        chamar(cfg, "foto", {"erro": str(erro)})
        return
    chamar(cfg, "foto", {"imagem_b64": base64.b64encode(jpeg).decode("ascii")}, tempo_limite=90)
    log.info("Foto enviada (%d KB)", len(jpeg) // 1024)


def ciclo(cfg: dict, webcam_ok: bool) -> None:
    dados = info_do_pc()
    dados["webcam"] = webcam_ok
    r = chamar(cfg, "pc", dados)
    if r.get("foto"):
        log.info("Foto pedida")
        enviar_foto(cfg)


def webcam_existe(cfg: dict) -> bool:
    try:
        import cv2
    except ImportError:
        log.error("Falta o opencv: pip install opencv-python")
        return False
    no_windows = sys.platform.startswith("win")
    cam = cv2.VideoCapture(cfg["camera"], cv2.CAP_DSHOW if no_windows else cv2.CAP_ANY)
    ok = cam.isOpened()
    cam.release()
    return ok


def main() -> None:
    p = argparse.ArgumentParser(description="Agente do PC de casa (sinal de vida + foto da webcam)")
    p.add_argument("--teste", action="store_true", help="manda um sinal, tira e envia uma foto, e sai")
    args = p.parse_args()

    configurar_log()
    cfg = ler_config()
    webcam_ok = webcam_existe(cfg)
    log.info("Agente iniciado (webcam %d: %s)", cfg["camera"], "ok" if webcam_ok else "NÃO encontrada")

    if args.teste:
        r = chamar(cfg, "pc", dict(info_do_pc(), webcam=webcam_ok))
        log.info("Sinal de vida: ok (foto pedida: %s)", "sim" if r.get("foto") else "não")
        enviar_foto(cfg)
        log.info("Teste concluído: abra o painel e veja a foto.")
        return

    espera = cfg["intervalo"]
    while True:
        try:
            ciclo(cfg, webcam_ok)
            espera = cfg["intervalo"]
        except (urllib.error.URLError, TimeoutError, ConnectionError, OSError) as erro:
            log.warning("Sem conexão com o Apps Script: %s", erro)
            espera = min(espera * 2, 300)  # sem internet: espera mais, até 5 min
        except Exception as erro:
            log.error("Erro: %s", erro)
            espera = min(espera * 2, 300)
        time.sleep(espera)


if __name__ == "__main__":
    main()
