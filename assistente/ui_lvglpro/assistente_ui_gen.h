/**
 * @file assistente_ui_gen.h
 */

#ifndef LVGL_PRO_ASSISTENTE_UI_GEN_H
#define LVGL_PRO_ASSISTENTE_UI_GEN_H

#ifndef UI_SUBJECT_STRING_LENGTH
#define UI_SUBJECT_STRING_LENGTH 256
#endif

#ifdef __cplusplus
extern "C" {
#endif

/*********************
 *      INCLUDES
 *********************/

#ifdef LV_LVGL_H_INCLUDE_SIMPLE
    #include "lvgl.h"
#else
    #include "lvgl/lvgl.h"
#endif

#if defined(LV_USE_XML) && LV_USE_XML
    #include "lv_xml/lv_xml.h"
#endif



/* Prototypes for target functions, needed by responsive const definitions */

void assistente_ui_set_target(uint32_t target);
uint32_t assistente_ui_get_target(void);
bool assistente_ui_check_target(uint32_t target);

/*********************
 *      DEFINES
 *********************/

#define ASSISTENTE_UI_TARGET_UNDEFINED  (0 << 1)
#define ASSISTENTE_UI_TARGET_GC9A01     (1 << 1)
#define ASSISTENTE_UI_TARGET_TFT20      (1 << 2)
#define ASSISTENTE_UI_TARGET_ALL        0x0FFFFFFF

/* By default compile for all targets, allowing to switch to any targets at runtime */
#ifndef ASSISTENTE_UI_COMPILE_TARGET
#define ASSISTENTE_UI_COMPILE_TARGET ASSISTENTE_UI_TARGET_ALL
#endif

#define ASSISTENTE_UI_CHECK_COMPILE_TARGET(target) (ASSISTENTE_UI_COMPILE_TARGET & (target) ? 1 : 0)

static inline int32_t y_anel() {
    if (assistente_ui_check_target(ASSISTENTE_UI_TARGET_TFT20)) return -14;
    if (assistente_ui_check_target(ASSISTENTE_UI_TARGET_ALL)) return 0;

    return 0;
}

#define Y_ANEL y_anel()
static inline int32_t y_hora() {
    if (assistente_ui_check_target(ASSISTENTE_UI_TARGET_TFT20)) return -30;
    if (assistente_ui_check_target(ASSISTENTE_UI_TARGET_ALL)) return -16;

    return 0;
}

#define Y_HORA y_hora()
static inline int32_t y_data() {
    if (assistente_ui_check_target(ASSISTENTE_UI_TARGET_TFT20)) return 12;
    if (assistente_ui_check_target(ASSISTENTE_UI_TARGET_ALL)) return 26;

    return 0;
}

#define Y_DATA y_data()
static inline int32_t y_wifi() {
    if (assistente_ui_check_target(ASSISTENTE_UI_TARGET_TFT20)) return 8;
    if (assistente_ui_check_target(ASSISTENTE_UI_TARGET_ALL)) return 30;

    return 0;
}

#define Y_WIFI y_wifi()
static inline int32_t y_cartao() {
    if (assistente_ui_check_target(ASSISTENTE_UI_TARGET_TFT20)) return -14;
    if (assistente_ui_check_target(ASSISTENTE_UI_TARGET_ALL)) return -40;

    return 0;
}

#define Y_CARTAO y_cartao()
#define COR_FUNDO_TOPO (lv_color_hex(0x161C3A))
#define COR_FUNDO_BASE (lv_color_hex(0x05070F))
#define COR_CARTAO (lv_color_hex(0x1F2850))
#define COR_TEXTO (lv_color_hex(0xF4F6FB))
#define COR_TEXTO_SUAVE (lv_color_hex(0x9AA4C7))
#define COR_DESTAQUE (lv_color_hex(0x2DD4BF))
#define COR_OUVINDO (lv_color_hex(0x8B5CF6))
#define COR_OUVINDO_CLARO (lv_color_hex(0xC4B5FD))
#define COR_ALERTA_TOPO (lv_color_hex(0xFF9F5A))
#define COR_ALERTA_BASE (lv_color_hex(0xE2456F))


#ifndef LV_XML_EVAL_STRING_BUF_SIZE
    #define LV_XML_EVAL_STRING_BUF_SIZE 256
#endif

/**
 * Animation path of a style transition with a `bezier(…)` easing. The control
 * points come from the transition descriptor's `user_data`, as a transition
 * descriptor cannot store animation parameters itself.
 */
static inline int32_t assistente_ui_style_transition_bezier_path_helper(const lv_anim_t * a)
{
    const lv_anim_bezier3_para_t * para = (const lv_anim_bezier3_para_t *)lv_anim_get_user_data(a);
    if(para == NULL) return lv_anim_path_linear(a);

    lv_anim_t a_tmp = *a;
    lv_anim_set_bezier3_param(&a_tmp, para->x1, para->y1, para->x2, para->y2);
    return lv_anim_path_custom_bezier3(&a_tmp);
}

/**********************
 *      TYPEDEFS
 **********************/

/**********************
 * GLOBAL VARIABLES
 **********************/

/*-------------------
 * Permanent screens
 *------------------*/

/*----------------
 * Global styles
 *----------------*/

extern lv_style_t estilo_tela;
extern lv_style_t estilo_alerta;
extern lv_style_t estilo_texto_suave;
extern lv_style_t estilo_limpo;
extern lv_style_t estilo_circulo;

/*----------------
 * Fonts
 *----------------*/

/* Targets: any */
extern lv_font_t * fonte_relogio;
extern lv_font_t * fonte_titulo;
extern lv_font_t * fonte_media;
extern lv_font_t * fonte_texto;
extern lv_font_t * fonte_pequena;


/*----------------
 * Images
 *----------------*/

/* Targets: any */
extern const void * icone_wifi;
extern const void * icone_sino;
extern const void * icone_sino_grande;
extern const void * icone_mic;
extern const void * icone_ok;

/*----------------
 * Subjects
 *----------------*/

/**********************
 * GLOBAL PROTOTYPES
 **********************/

/*----------------
 * Event Callbacks
 *----------------*/

/*----------------
 * Easing Callbacks
 *----------------*/

/**
 * Initialize the component library
 */

void assistente_ui_init_gen(const char * asset_path);

/**********************
 *      MACROS
 **********************/

/**********************
 *   POST INCLUDES
 **********************/

/*Include all the widgets, components and screens of this library*/
#include "screens/tela_inicio_gen.h"
#include "screens/tela_lembrete_gen.h"
#include "screens/tela_ouvindo_gen.h"

#ifdef __cplusplus
} /*extern "C"*/
#endif

#endif /*LVGL_PRO_ASSISTENTE_UI_GEN_H*/