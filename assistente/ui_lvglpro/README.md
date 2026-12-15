# Protótipo de telas — LVGL Pro

![As três telas](previews/telas.png)

Telas para a placa **Assistente Amiga** (GC9A01 redondo, 240×240), em XML do LVGL Pro.
LVGL 9.5, igual ao firmware.

| Tela | Arquivo | Quando aparece |
|---|---|---|
| Início | `screens/tela_inicio.xml` | Repouso: relógio, data, anel do dia e próximo lembrete |
| Ouvindo | `screens/tela_ouvindo.xml` | Enquanto ela fala com a assistente |
| Lembrete | `screens/tela_lembrete.xml` | Na hora de um lembrete |

## Comandos

```sh
npm install --global @lvgl/lvglpro
lvglpro login
lvglpro validate .
lvglpro screenshot . screens/tela_inicio.xml --out inicio.png
lvglpro generate .        # gera o C (tela_inicio_gen.c etc.)
```

O `screenshot` precisa do emsdk 4.0.6 em `~/.config/lvgl-editor/emsdk` e do Node.js 24.

```sh
```

Os textos são de exemplo. No firmware, ligue hora, data e lembrete a subjects ou
atualize os labels pelo C gerado.

Ícones: [Lucide](https://lucide.dev) (MIT). Fonte: Montserrat (OFL).
