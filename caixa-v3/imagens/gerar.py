"""Gera as imagens da caixa v3: vista de frente, de trás, explodida e em corte."""
import subprocess, os, sys
from concurrent.futures import ThreadPoolExecutor
from PIL import Image, ImageDraw, ImageFont
import numpy as np

AQUI = os.path.dirname(os.path.abspath(__file__))
SCAD = os.path.join(AQUI, "cena.scad")
TMP = os.path.join(AQUI, "tmp"); os.makedirs(TMP, exist_ok=True)

VISTAS = {
    "frente": dict(camera="250,-400,200,0,0,70", tam=(1000, 1100), proj="p"),
    "tras": dict(camera="-190,410,190,0,0,66", tam=(1000, 1100), proj="p"),
    "explodida": dict(camera="390,-545,400,0,0,128", tam=(1000, 1500), proj="o"),
    "corte": dict(camera="400,0,72,0,0,72", tam=(1000, 1250), proj="o"),
}

def render(vista, marca=-1):
    v = VISTAS[vista]
    saida = os.path.join(TMP, f"{vista}_{marca}.png")
    subprocess.run(["xvfb-run", "-a", "openscad", "-o", saida, "-D", f'vista="{vista}"', "-D", f"marca={marca}",
                    f"--camera={v['camera']}", f"--projection={v['proj']}", f"--imgsize={v['tam'][0]},{v['tam'][1]}",
                    "--colorscheme=Tomorrow", SCAD], check=True, capture_output=True, cwd=AQUI)
    return saida

def ponto(arq):
    a = np.asarray(Image.open(arq).convert("RGB")).astype(int)
    m = np.abs(a - a[0, 0]).sum(axis=2) > 30
    ys, xs = np.nonzero(m)
    return (int(xs.mean()), int(ys.mean()))

F = "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf"; FB = "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf"
f_txt, f_neg, f_tit, f_num = (ImageFont.truetype(F, 22), ImageFont.truetype(FB, 22), ImageFont.truetype(FB, 30), ImageFont.truetype(FB, 21))
AZUL = (31, 92, 153); TINTA = (40, 44, 52); LINHA = (200, 60, 50)

def painel(vista, titulo, legendas=(), me=40, md=40, recorte=None):
    base = Image.open(render(vista)).convert("RGB")
    pts = {}
    if legendas:
        with ThreadPoolExecutor(6) as ex:
            pts = dict(zip([l[0] for l in legendas], ex.map(lambda m: ponto(render(vista, m)), [l[0] for l in legendas])))
    if recorte:
        base = base.crop(recorte); pts = {k: (x - recorte[0], y - recorte[1]) for k, (x, y) in pts.items()}
    W, H = me + base.width + md, base.height + 64
    img = Image.new("RGB", (W, H), "white"); img.paste(base, (me, 64)); d = ImageDraw.Draw(img)
    d.text((24, 16), titulo, font=f_tit, fill=AZUL)
    pos = {}
    for lado in ("E", "D"):
        do_lado = sorted([l for l in legendas if l[1] == lado], key=lambda l: pts[l[0]][1])
        ys = []
        for l in do_lado:
            alt = len(l[2]) * 27; y = pts[l[0]][1] + 64
            if ys: y = max(y, ys[-1][0] + ys[-1][1] / 2 + alt / 2 + 16)
            ys.append((y, alt))
        exc = (ys[-1][0] + ys[-1][1] / 2) - (H - 10) if ys else 0
        if exc > 0:
            ys = [(y - exc, a) for y, a in ys]
            for i in range(len(ys) - 2, -1, -1):
                y, a = ys[i]; y2, a2 = ys[i + 1]
                if y + a / 2 + 16 > y2 - a2 / 2: ys[i] = (y2 - a2 / 2 - 16 - a / 2, a)
        for l, (y, a) in zip(do_lado, ys): pos[l[0]] = int(y)
    for marc, lado, linhas, num in legendas:
        px, py = pts[marc]; px += me; py += 64; y0 = pos[marc]; ty = y0 - len(linhas) * 27 // 2
        rec = 40 if num else 0
        if lado == "E":
            larg = max(d.textlength(t, font=f_neg if i == 0 else f_txt) for i, t in enumerate(linhas))
            tx = 18; anc = (tx + rec + larg + 10, y0); meio = (me - 16, y0)
        else:
            tx = me + base.width + 18; anc = (tx - 10, y0); meio = (me + base.width + 4, y0)
        if num:
            cx, cy = tx + 16, ty + 13
            d.ellipse([cx - 16, cy - 16, cx + 16, cy + 16], fill=AZUL); d.text((cx, cy), str(num), font=f_num, fill="white", anchor="mm")
        for i, t in enumerate(linhas): d.text((tx + rec, ty + i * 27), t, font=f_neg if i == 0 else f_txt, fill=TINTA)
        d.line([anc, meio, (px, py)], fill=LINHA, width=2, joint="curve"); d.ellipse([px - 5, py - 5, px + 5, py + 5], fill=LINHA)
    return img

def lado_a_lado(imgs, gap=30):
    W = sum(i.width for i in imgs) + gap * (len(imgs) + 1); H = max(i.height for i in imgs) + 2 * gap
    out = Image.new("RGB", (W, H), "white"); x = gap
    for i in imgs: out.paste(i, (x, gap)); x += i.width + gap
    return out

if __name__ == "__main__":
    qual = sys.argv[1] if len(sys.argv) > 1 else "todas"
    if qual in ("todas", "aparencia"):
        a = painel("frente", "Sophia v3 · \"Seixo\"", recorte=(130, 30, 870, 1080))
        b = painel("tras", "Atrás: chave e entrada USB-C", [
            (0, "D", ["Chave liga/desliga", "redonda, furo de 16 mm"], None),
            (1, "E", ["Entrada USB-C", "só energia"], None),
            (2, "D", ["Linha onde a cabeça gira", "apoiada na borda do corpo"], None),
            (3, "E", ["Tampa do topo", "presa por ímãs; é onde se toca"], None),
        ], me=330, md=330, recorte=(150, 30, 850, 1080))
        lado_a_lado([a, b]).save(os.path.join(AQUI, "..", "sophia_v3_aparencia.png"), optimize=True)
    if qual in ("todas", "montagem"):
        e = painel("explodida", "Montagem (de baixo para cima)", [
            (0, "E", ["Corpo", "piso com alto-falante, chave,", "USB-C e microfone"], 1),
            (7, "E", ["Placa perfurada", "nos 4 pinos do piso"], 2),
            (1, "D", ["Deck com o servo", "3 parafusos M3 por cima"], 3),
            (2, "D", ["2 espaçadores", "+ parafusos M3 com arruela"], 5),
            (3, "E", ["Cabeça", "peça única, apoia na borda"], 4),
            (4, "D", ["Tela", "desliza nos trilhos,", "aba dos pinos para baixo"], 6),
            (5, "D", ["Tampa", "sensor de toque por dentro,", "3 ímãs"], 7),
        ], me=380, md=400, recorte=(120, 0, 880, 1500))
        c = painel("corte", "Em corte (vista do lado direito)", [
            (0, "D", ["Cabeça apoiada na borda", "sem folga: não balança"], None),
            (3, "D", ["Braço do servo", "encaixado no piso da cabeça"], None),
            (1, "D", ["Deck", "segura o servo"], None),
            (2, "D", ["Servo SG90"], None),
            (5, "E", ["Sensor de toque", "embaixo de 1,2 mm de plástico"], None),
            (4, "E", ["Tela inclinada 14°", "para quem está sentado"], None),
            (8, "E", ["Microfone", "na frente"], None),
            (6, "D", ["Placa com o ESP32"], None),
            (7, "E", ["Alto-falante", "som sai por baixo"], None),
        ], me=360, md=360, recorte=(60, 0, 940, 1250))
        lado_a_lado([e, c]).save(os.path.join(AQUI, "..", "sophia_v3_montagem.png"), optimize=True)
    print("ok")
