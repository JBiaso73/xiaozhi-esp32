# Vigia da casa — perfil "casa"

A primeira Sophia fica em casa e vira o vigia: ela continua sendo assistente de voz,
mas também observa a casa com sensores. De longe, você pede ao Claude (no celular)
"como está a casa?" e recebe um relatório com texto, áudio e foto.

```
Sophia (perfil casa)  ──┐  microfone (só o volume), radar LD2450, PC na rede
                        ├──►  Apps Script "Casa"  ──►  planilha "Casa — sensores"
Agente no PC (webcam) ──┘                         └──►  pasta "Casa — fotos" (Drive)
                                                          ▲
Você, no trabalho:  "Claude, como está a casa?"  ─────────┘  o Claude lê, pede uma foto,
                                                             monta o relatório e manda
```

A segunda Sophia (o presente) continua no perfil **consultorio**, com o Apps Script dela
e o ramo de atualização `ota`. A da casa usa o ramo `ota-casa`: uma nunca recebe a
atualização da outra.

## 1. Ligar o radar HLK-LD2450 na Sophia

| LD2450 | ESP32-S3 |
|---|---|
| 5V  | 5V |
| GND | GND |
| TX  | **GPIO 18** |
| RX  | GPIO 8 (opcional) |

O radar fala em 3,3 V e pode ser ligado direto. Ele enxerga num leque de cerca de 120°
à frente e até uns 6 m. Deixe-o virado para a entrada do cômodo, sem nada metálico na frente.

## 2. Apps Script da casa (uma vez)

1. Em script.google.com, crie um **projeto novo** (não mexa no da Sophia de presente) e cole o `Casa.gs`.
2. No `CONFIG`, troque o `TOKEN` (uma senha longa, nova) e o `EMAIL_DONO`.
3. Execute a função `instalar`, que cria a planilha **Casa — sensores** e a pasta **Casa — fotos**.
4. Vá em **Implantar → Nova implantação → App da Web** (Executar como: Eu; Quem pode acessar: Qualquer pessoa)
   e copie a URL `/exec`.
5. No GitHub, em **Settings → Secrets and variables → Actions**, crie:
   - `CASA_APPS_SCRIPT_URL`: a URL `/exec`
   - `CASA_APPS_SCRIPT_TOKEN`: o TOKEN
   - `WIFI_1_SSID` e `WIFI_1_SENHA`: o Wi-Fi da sua casa (se ainda não existirem)
   - opcional, na aba Variables: `PC_IP` (o padrão é 192.168.0.24)

**Painel no celular:** abra `<URL /exec>?chave=<TOKEN>` e salve nos favoritos. Ele mostra a situação,
a última foto, um botão "Tirar foto agora" e o botão do modo ausente.

## 3. Gravar a Sophia no perfil casa (uma vez, por USB)

GitHub → **Actions → Firmware da Assistente → Run workflow**:
- perfil: **casa**
- modo: **instalacao**
- nome: o novo nome que acorda ela (ex.: *Jarvis*, *Hi Jason*, *Computer*...)

Baixe o arquivo em *Artifacts* e grave pelo USB, como na primeira vez. Depois disso, as
atualizações remotas do perfil casa (modo **atualizacao**) chegam sozinhas pelo ramo `ota-casa`.

> O **nome e a personalidade** com que a IA se apresenta ficam no painel do xiaozhi
> (xiaozhi.me → seu aparelho → configurar papel). Mude lá o nome e a voz da Sophia da casa.

## 4. Agente no PC (webcam)

Siga o passo a passo no topo do `pc_agente.py`. Em resumo:
`pip install opencv-python psutil`, copie `pc_agente.exemplo.ini` para `pc_agente.ini`,
preencha a URL e o TOKEN, rode `python pc_agente.py --teste`
e coloque um atalho `pythonw.exe C:\casa\pc_agente.py` em `shell:startup`.

## O que fica na planilha

**Aba Estado** (sempre o valor mais recente, em linhas fixas):

| linha | chave | o que é |
|---|---|---|
| 2 | foto_pedida | escreva **sim** para pedir uma foto (o PC tira em até 30 s) |
| 3 | modo_ausente | **sim**: se alguém chegar, você recebe um e-mail e uma foto é tirada |
| 4+ | assistente_ultimo_sinal, presenca, pessoas_agora, ultima_pessoa_vista, ultimo_movimento, radar_ok, som_fundo_db, som_pico_db, pc_rede, pc_agente_ultimo_sinal, pc_info, foto_ultima_*, wifi_rssi | |

**Aba Eventos:** chegou alguém, ficou vazio, barulho, PC ligado, foto, assistente sem sinal.
Os eventos ficam guardados por 60 dias e as fotos por 30 dias.

## Privacidade

- **Microfone:** nenhum áudio é gravado ou enviado, só o volume do som.
- **Fotos:** só quando alguém pede (painel, planilha, Claude ou modo ausente).
- **Quem mora ou trabalha na casa** precisa saber que existem câmera e sensores.

## Testes (no PC, sem a placa)

```
g++ -std=c++17 -Wall -Wextra -I main/boards/assistente-amiga assistente/testes/teste_radar.cc -o /tmp/teste_radar && /tmp/teste_radar
node assistente/testes/teste_casa_gs.js assistente/casa/Casa.gs
```

## Câmera na própria Sophia (placa ESP32-S3-CAM + OV3660)

A câmera ocupa 14 pinos fixos da placa, então quatro peças mudam de lugar.
Na hora de gravar, marque **camera** no workflow.

| Peça | Pino do módulo | Sem câmera | **Com câmera** |
|---|---|---|---|
| Microfone INMP441 | WS / SCK / SD | 4 / 5 / 6 | **1 / 2 / 42** |
| Amplificador MAX98357A | DIN / BCLK / LRC | 7 / 15 / 16 | **39 / 40 / 41** |
| Tela GC9A01 | SDA / SCL / DC / CS / RST | 47 / 21 / 40 / 41 / 42 | **47 / 21 / 38 / 45 / 20** |
| Servo SG90 | sinal | 17 | **19** |
| Radar LD2450 | TX do radar | 18 | **46** |
| Toque TTP223 | saída | 14 | 14 |

Os GPIO 19 e 20 são o USB nativo da placa. Com a câmera, grave e veja o registro pela
porta USB marcada **COM/UART** (a do chip CH340 ou CP2102). O GPIO 3 fica livre para
ligar o futuro corpo com rodas.

Com a câmera, a IA ganha a ferramenta de foto com análise ("o que você está vendo?",
"a janela está aberta?"). A análise usa o modelo de visão configurado no servidor do xiaozhi.
