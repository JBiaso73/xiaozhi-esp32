# Protótipo de telas — LVGL Pro

![As três telas no firmware (simulador)](previews/firmware.png)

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


## No firmware

A placa `assistente-amiga` usa estas telas (`TelaRedonda` em
`main/boards/assistente-amiga/assistente_board.cc`):

| Estado do aparelho | Tela |
|---|---|
| Em espera | `tela_inicio`: hora, data e anel do dia, atualizados a cada minuto |
| Ouvindo | `tela_ouvindo` |
| Hora de um lembrete | `tela_lembrete`, até ela falar com a assistente ou por 10 min |
| IA falando, erros, Wi-Fi, atualização | layout padrão do XiaoZhi (rosto e texto) |

O firmware acha os widgets pelo `name` do XML (`hora`, `data`, `anel_dia`, `wifi`,
`cartao_lembrete`, `texto_lembrete`, `titulo`, `quando`). Não troque esses nomes.

O build compila o C desta pasta (bloco da placa em `instalar_placa.py`) e liga
`CONFIG_LV_USE_OBJ_NAME` (`config.json` da placa).

**Depois de mudar o XML, rode `lvglpro generate .` e faça commit do C gerado.**
O GitHub Actions não roda o LVGL Pro: ele compila o C que está no repositório.

### Cartão "próximo lembrete"

O cartão da tela inicial só aparece se o Apps Script mandar o campo opcional
`proximo` na resposta de `pendentes`:

```json
{ "itens": [], "proximo": "16:00 Dentista" }
```

Também aceita `{ "proximo": { "hora": "16:00", "texto": "Dentista" } }`.
Sem o campo, o cartão fica escondido.

Ícones: [Lucide](https://lucide.dev) (MIT). Fonte: Montserrat (OFL).

## Duas telas (alvos)

- `gc9a01`: redonda 1,28" 240x240 (a original).
- `tft20`: GMT020-02 2,0" 240x320 (ST7789V), de 7 ou 8 pinos.

As posições que mudam entre as duas ficam em `globals.xml` (`<consts if_target="tft20">`).
O firmware escolhe o alvo com `assistente_ui_set_target()` conforme `ASSISTENTE_TELA`.
Prévia: `previews/telas_tft20.png` e `previews/firmware_tft20.png`.
