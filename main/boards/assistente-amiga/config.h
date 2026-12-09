#ifndef _BOARD_CONFIG_H_
#define _BOARD_CONFIG_H_

// =============================================================================
//  Assistente de voz — ESP32-S3 N16R8 + INMP441 + MAX98357A + GC9A01 redondo
//  Baseado na placa "bread-compact-wifi-lcd" do projeto xiaozhi-esp32.
// =============================================================================

#include <driver/gpio.h>

#if __has_include("gerado.h")
#include "gerado.h"   // versão, segredos, perfil e câmera (assistente/instalar_placa.py)
#endif

// --- Câmera -----------------------------------------------------------------
//  0 = sem câmera: ligações originais (abaixo).
//  1 = com câmera OV3660/OV2640 no conector da placa ESP32-S3-CAM. A câmera
//      ocupa 14 pinos fixos, então microfone, amplificador, tela e servo mudam
//      de lugar (tabela "SOPHIA_CAMERA" mais abaixo).
#ifndef SOPHIA_CAMERA
#define SOPHIA_CAMERA 0
#endif

#define AUDIO_INPUT_SAMPLE_RATE  16000
#define AUDIO_OUTPUT_SAMPLE_RATE 24000

// Microfone e alto-falante em barramentos I2S separados (modo simplex)
#define AUDIO_I2S_METHOD_SIMPLEX

#if !SOPHIA_CAMERA
// =============================================================================
//  LIGAÇÕES SEM CÂMERA
// =============================================================================

// --- Microfone digital INMP441 --------------------------------------------
//  INMP441  ->  ESP32-S3
//  WS       ->  GPIO 4
//  SCK      ->  GPIO 5
//  SD       ->  GPIO 6
//  L/R      ->  GND   (canal esquerdo)
//  VDD      ->  3V3   (NUNCA 5V)
#define AUDIO_I2S_MIC_GPIO_WS   GPIO_NUM_4
#define AUDIO_I2S_MIC_GPIO_SCK  GPIO_NUM_5
#define AUDIO_I2S_MIC_GPIO_DIN  GPIO_NUM_6

// --- Amplificador MAX98357A ------------------------------------------------
//  MAX98357A ->  ESP32-S3
//  DIN       ->  GPIO 7
//  BCLK      ->  GPIO 15
//  LRC       ->  GPIO 16
//  VIN       ->  5V   (mais volume e menos chiado que 3V3)
//  GAIN / SD ->  sem ligação
#define AUDIO_I2S_SPK_GPIO_DOUT GPIO_NUM_7
#define AUDIO_I2S_SPK_GPIO_BCLK GPIO_NUM_15
#define AUDIO_I2S_SPK_GPIO_LRCK GPIO_NUM_16

// --- Botões e LED ----------------------------------------------------------
#define BUILTIN_LED_GPIO        GPIO_NUM_48   // LED RGB da placa (em algumas é o 38)
#define BOOT_BUTTON_GPIO        GPIO_NUM_0    // botão BOOT da placa
// Sensor de toque TTP223 (saída ALTA quando tocado) escondido no topo do case.
//  Toque curto  = falar / interromper
//  Segurar 2 s  = encerrar a conversa (ela "dorme")
#define TOUCH_BUTTON_GPIO       GPIO_NUM_14
#define TOUCH_LONG_PRESS_MS     1500

// --- Servo SG90: a cabeça "olha em volta" enquanto escuta -----------------
//  SG90       ->  ESP32-S3
//  laranja    ->  GPIO 17 (sinal)
//  vermelho   ->  5V      (com um capacitor de 470 a 1000 uF entre 5V e GND, perto do servo)
//  marrom     ->  GND
//  Sem servo ligado não acontece nada: o pino só gera pulsos.
#define SERVO_GPIO             GPIO_NUM_17

// --- Radar HLK-LD2450 (só no perfil casa) -----------------------------------
//  LD2450 5V -> 5V | GND -> GND | TX -> GPIO 18 | RX -> GPIO 8 (opcional)
//  O LD2450 fala em 3,3 V: pode ligar direto, sem conversor de nível.
#define RADAR_RX_GPIO  GPIO_NUM_18
#define RADAR_TX_GPIO  GPIO_NUM_8
#define SERVO_CENTRO_GRAUS     90    // ajuste se a cabeça não ficar de frente
#define SERVO_AMPLITUDE_GRAUS  30    // quanto ela vira para cada lado (máx. 35: fenda dos fios da caixa)
#define SERVO_INVERTIDO        0     // 1 se ela virar para o lado contrário do esperado
#define SERVO_PULSO_MIN_US     500   // pulso para 0 grau (SG90)
#define SERVO_PULSO_MAX_US     2400  // pulso para 180 graus (SG90)

// --- Tela redonda GC9A01 1,28" 240x240 (7 pinos, sem BLK) -------------------
//  GC9A01  ->  ESP32-S3
//  SDA     ->  GPIO 47   (MOSI)
//  SCL     ->  GPIO 21   (CLK)
//  DC      ->  GPIO 40
//  CS      ->  GPIO 41
//  RST     ->  GPIO 42
//  VCC     ->  3V3
#define DISPLAY_MOSI_PIN      GPIO_NUM_47
#define DISPLAY_CLK_PIN       GPIO_NUM_21
#define DISPLAY_DC_PIN        GPIO_NUM_40
#define DISPLAY_CS_PIN        GPIO_NUM_41
#define DISPLAY_RST_PIN       GPIO_NUM_42
#define DISPLAY_BACKLIGHT_PIN GPIO_NUM_NC     // sem pino BK: luz sempre acesa (com BLK: ex. GPIO_NUM_1)

#else
// =============================================================================
//  LIGAÇÕES COM CÂMERA (placa ESP32-S3-CAM N16R8, câmera no conector)
//  Os pinos da câmera são os da trilha da placa (os mesmos da placa
//  bread-compact-wifi-s3cam deste projeto). Atenção: a tela usa o GPIO 20 e o
//  servo o GPIO 19, que são o USB nativo: grave e veja o registro pela porta
//  USB marcada "COM"/"UART" (a do chip CH340/CP2102).
// =============================================================================

// --- Câmera (fixa na placa) ---------------------------------------------------
#define CAMERA_PIN_D0    GPIO_NUM_11
#define CAMERA_PIN_D1    GPIO_NUM_9
#define CAMERA_PIN_D2    GPIO_NUM_8
#define CAMERA_PIN_D3    GPIO_NUM_10
#define CAMERA_PIN_D4    GPIO_NUM_12
#define CAMERA_PIN_D5    GPIO_NUM_18
#define CAMERA_PIN_D6    GPIO_NUM_17
#define CAMERA_PIN_D7    GPIO_NUM_16
#define CAMERA_PIN_XCLK  GPIO_NUM_15
#define CAMERA_PIN_PCLK  GPIO_NUM_13
#define CAMERA_PIN_VSYNC GPIO_NUM_6
#define CAMERA_PIN_HREF  GPIO_NUM_7
#define CAMERA_PIN_SIOC  GPIO_NUM_5
#define CAMERA_PIN_SIOD  GPIO_NUM_4
#define CAMERA_PIN_PWDN  GPIO_NUM_NC
#define CAMERA_PIN_RESET GPIO_NUM_NC
#define CAMERA_XCLK_HZ   20000000

// --- Microfone INMP441: WS -> 1 | SCK -> 2 | SD -> 42 | L/R -> GND | VDD -> 3V3
#define AUDIO_I2S_MIC_GPIO_WS   GPIO_NUM_1
#define AUDIO_I2S_MIC_GPIO_SCK  GPIO_NUM_2
#define AUDIO_I2S_MIC_GPIO_DIN  GPIO_NUM_42

// --- Amplificador MAX98357A: DIN -> 39 | BCLK -> 40 | LRC -> 41 | VIN -> 5V
#define AUDIO_I2S_SPK_GPIO_DOUT GPIO_NUM_39
#define AUDIO_I2S_SPK_GPIO_BCLK GPIO_NUM_40
#define AUDIO_I2S_SPK_GPIO_LRCK GPIO_NUM_41

// --- Botões e LED (iguais) ------------------------------------------------------
#define BUILTIN_LED_GPIO        GPIO_NUM_48
#define BOOT_BUTTON_GPIO        GPIO_NUM_0
#define TOUCH_BUTTON_GPIO       GPIO_NUM_14
#define TOUCH_LONG_PRESS_MS     1500

// --- Servo SG90: sinal -> GPIO 19 -------------------------------------------------
#define SERVO_GPIO             GPIO_NUM_19
#define SERVO_CENTRO_GRAUS     90
#define SERVO_AMPLITUDE_GRAUS  30
#define SERVO_INVERTIDO        0
#define SERVO_PULSO_MIN_US     500
#define SERVO_PULSO_MAX_US     2400

// --- Radar HLK-LD2450 (perfil casa): TX do radar -> GPIO 46 (só escuta) ----------
#define RADAR_RX_GPIO  GPIO_NUM_46
#define RADAR_TX_GPIO  GPIO_NUM_NC

// --- Tela GC9A01: SDA -> 47 | SCL -> 21 | DC -> 38 | CS -> 45 | RST -> 20 | VCC -> 3V3
#define DISPLAY_MOSI_PIN      GPIO_NUM_47
#define DISPLAY_CLK_PIN       GPIO_NUM_21
#define DISPLAY_DC_PIN        GPIO_NUM_38
#define DISPLAY_CS_PIN        GPIO_NUM_45
#define DISPLAY_RST_PIN       GPIO_NUM_20
#define DISPLAY_BACKLIGHT_PIN GPIO_NUM_NC
// Livre para o futuro "corpo" com rodas (ligação serial com a outra placa): GPIO 3.
#endif  // SOPHIA_CAMERA

#define DISPLAY_WIDTH   240
#define DISPLAY_HEIGHT  240
// Se a imagem sair espelhada, troque MIRROR_X para false.
// Se as cores saírem trocadas (azul no lugar de vermelho), troque para RGB.
#define DISPLAY_MIRROR_X        true
#define DISPLAY_MIRROR_Y        false
#define DISPLAY_SWAP_XY         false
#define DISPLAY_INVERT_COLOR    true
#define DISPLAY_RGB_ORDER       LCD_RGB_ELEMENT_ORDER_BGR
#define DISPLAY_OFFSET_X        0
#define DISPLAY_OFFSET_Y        0
#define DISPLAY_SPI_MODE        0
#define DISPLAY_SPI_CLOCK_HZ    (40 * 1000 * 1000)

// --- Segredos e endereços (gerados pelo assistente/instalar_placa.py) --------
#if __has_include("gerado.h")
#include "gerado.h"
#else
// Sem gerado.h o firmware compila, mas sem Wi-Fi pré-configurado, sem agenda/e-mail
// e sem atualização remota. Rode: python assistente/instalar_placa.py --gerar
#define ASSISTENTE_VERSAO  "0"
#define WIFI_1_SSID        ""
#define WIFI_1_SENHA       ""
#define WIFI_2_SSID        ""
#define WIFI_2_SENHA       ""
#define APPS_SCRIPT_URL    ""
#define APPS_SCRIPT_TOKEN  ""
#define OTA_MANIFESTO_URL  ""
#define LEMBRETE_FALADO    1
#define INTERVALO_VERIFICACAO_MIN 2
#endif

// --- Perfil -----------------------------------------------------------------
//  0 = "consultorio": a assistente de presente (agenda, e-mail, lembretes)
//  1 = "casa": a mesma assistente + vigia da casa do dono (radar e PC). Ver casa.h.
#ifndef PERFIL_CASA
#define PERFIL_CASA 0
#endif
#ifndef PC_IP
#define PC_IP "192.168.0.24"   // PC de casa (perfil casa): o aparelho confere se ele responde
#endif


#endif // _BOARD_CONFIG_H_
