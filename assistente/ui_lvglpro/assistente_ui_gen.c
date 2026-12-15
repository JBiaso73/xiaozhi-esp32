/**
 * @file assistente_ui_gen.c
 */

/*********************
 *      INCLUDES
 *********************/

#include "assistente_ui.h"

#if defined(LV_USE_XML) && LV_USE_XML
#endif /* LV_USE_XML */

/*********************
 *      DEFINES
 *********************/

/**********************
 *      TYPEDEFS
 **********************/

/**********************
 *  STATIC PROTOTYPES
 **********************/

static void check_font(lv_font_t ** font, const char * name);

/**********************
 *  STATIC VARIABLES
 **********************/

static uint32_t assistente_ui_target = ASSISTENTE_UI_COMPILE_TARGET;

/*----------------
 * Translations
 *----------------*/

/**********************
 *  GLOBAL VARIABLES
 **********************/

/*--------------------
 *  Permanent screens
 *-------------------*/

/*----------------
 * Fonts
 *----------------*/

lv_font_t * fonte_relogio;
extern lv_font_t fonte_relogio_data;
lv_font_t * fonte_titulo;
extern lv_font_t fonte_titulo_data;
lv_font_t * fonte_media;
extern lv_font_t fonte_media_data;
lv_font_t * fonte_texto;
extern lv_font_t fonte_texto_data;
lv_font_t * fonte_pequena;
extern lv_font_t fonte_pequena_data;

/*----------------
 * Images
 *----------------*/

/* Targets: any */
const void * icone_wifi = NULL;
extern const void * icone_wifi_data;
const void * icone_sino = NULL;
extern const void * icone_sino_data;
const void * icone_sino_grande = NULL;
extern const void * icone_sino_grande_data;
const void * icone_mic = NULL;
extern const void * icone_mic_data;
const void * icone_ok = NULL;
extern const void * icone_ok_data;

/*----------------
 * Global styles
 *----------------*/

lv_style_t estilo_tela;
lv_style_t estilo_alerta;
lv_style_t estilo_texto_suave;
lv_style_t estilo_limpo;
lv_style_t estilo_circulo;

/*----------------
 * Subjects
 *----------------*/

/**********************
 *      MACROS
 **********************/

/**********************
 *   GLOBAL FUNCTIONS
 **********************/

void assistente_ui_init_gen(const char * asset_path)
{
    /* When running from the editor the theme set from the XML should overwrite this */
#if !defined(LV_EDITOR_PREVIEW)
#if LV_USE_THEME_SIMPLE
    lv_display_t * disp = lv_display_get_default();
    lv_theme_t * th = lv_theme_simple_init(disp);
    lv_display_set_theme(disp, th);
#else
    LV_LOG_WARN("Simple theme is selected in project.xml but LV_USE_THEME_SIMPLE is disabled");
#endif
#endif /*LV_EDITOR_PREVIEW*/


    /*----------------
     * Fonts
     *----------------*/

    /* Targets: any */

    #if ASSISTENTE_UI_CHECK_COMPILE_TARGET(ASSISTENTE_UI_TARGET_ALL)
    if (assistente_ui_check_target(ASSISTENTE_UI_TARGET_ALL)) {
        if (!fonte_relogio) {
            /* fonte_relogio */
            /* get font 'fonte_relogio' from a C array */
            fonte_relogio = &fonte_relogio_data;

        }
        if (!fonte_titulo) {
            /* fonte_titulo */
            /* get font 'fonte_titulo' from a C array */
            fonte_titulo = &fonte_titulo_data;

        }
        if (!fonte_media) {
            /* fonte_media */
            /* get font 'fonte_media' from a C array */
            fonte_media = &fonte_media_data;

        }
        if (!fonte_texto) {
            /* fonte_texto */
            /* get font 'fonte_texto' from a C array */
            fonte_texto = &fonte_texto_data;

        }
        if (!fonte_pequena) {
            /* fonte_pequena */
            /* get font 'fonte_pequena' from a C array */
            fonte_pequena = &fonte_pequena_data;

        }
    }
    #endif

    /*----------------
     * Images
     *----------------*/

    /* Targets: any */
    #if ASSISTENTE_UI_CHECK_COMPILE_TARGET(ASSISTENTE_UI_TARGET_ALL)
    if (assistente_ui_check_target(ASSISTENTE_UI_TARGET_ALL)) {
        /* icone_wifi */
        if (!icone_wifi) {
            icone_wifi = &icone_wifi_data;
        }
        /* icone_sino */
        if (!icone_sino) {
            icone_sino = &icone_sino_data;
        }
        /* icone_sino_grande */
        if (!icone_sino_grande) {
            icone_sino_grande = &icone_sino_grande_data;
        }
        /* icone_mic */
        if (!icone_mic) {
            icone_mic = &icone_mic_data;
        }
        /* icone_ok */
        if (!icone_ok) {
            icone_ok = &icone_ok_data;
        }
    }
    #endif

    /*----------------
     * Global styles
     *----------------*/

    static bool style_inited = false;

    if (!style_inited) {
        /*Init all styles*/
        lv_style_init(&estilo_tela);
        lv_style_init(&estilo_alerta);
        lv_style_init(&estilo_texto_suave);
        lv_style_init(&estilo_limpo);
        lv_style_init(&estilo_circulo);

        lv_style_set_bg_color(&estilo_tela, COR_FUNDO_TOPO);
        lv_style_set_bg_grad_color(&estilo_tela, COR_FUNDO_BASE);
        lv_style_set_bg_grad_dir(&estilo_tela, LV_GRAD_DIR_VER);
        lv_style_set_bg_opa(&estilo_tela, (255 * 100 / 100));
        lv_style_set_text_color(&estilo_tela, COR_TEXTO);
        lv_style_set_text_font(&estilo_tela, fonte_texto);
        lv_style_set_bg_color(&estilo_alerta, COR_ALERTA_TOPO);
        lv_style_set_bg_grad_color(&estilo_alerta, COR_ALERTA_BASE);
        lv_style_set_bg_grad_dir(&estilo_alerta, LV_GRAD_DIR_VER);
        lv_style_set_bg_opa(&estilo_alerta, (255 * 100 / 100));
        lv_style_set_text_color(&estilo_alerta, lv_color_hex(0xFFFFFF));
        lv_style_set_text_color(&estilo_texto_suave, COR_TEXTO_SUAVE);
        lv_style_set_bg_opa(&estilo_limpo, 0);
        lv_style_set_border_width(&estilo_limpo, 0);
        lv_style_set_pad_all(&estilo_limpo, 0);
        lv_style_set_radius(&estilo_limpo, 0);
        lv_style_set_radius(&estilo_circulo, 1000);
        lv_style_set_border_width(&estilo_circulo, 0);
        lv_style_set_pad_all(&estilo_circulo, 0);

        style_inited = true;
    }

    /*----------------
     * Subjects
     *----------------*/
    /*----------------
     * Translations
     *----------------*/

#if defined(LV_USE_XML) && LV_USE_XML
    /* Register widgets */

    /* Check all fonts / default if needed. This prevents fonts that are used in one target but
       defined in another from causing assertion failures during rendering of the Preview. */
    check_font(&fonte_relogio, "fonte_relogio");
    check_font(&fonte_titulo, "fonte_titulo");
    check_font(&fonte_media, "fonte_media");
    check_font(&fonte_texto, "fonte_texto");
    check_font(&fonte_pequena, "fonte_pequena");

    /* Register fonts */
    lv_xml_register_font(NULL, "fonte_relogio", fonte_relogio);
    lv_xml_register_font(NULL, "fonte_titulo", fonte_titulo);
    lv_xml_register_font(NULL, "fonte_media", fonte_media);
    lv_xml_register_font(NULL, "fonte_texto", fonte_texto);
    lv_xml_register_font(NULL, "fonte_pequena", fonte_pequena);

    /* Register subjects */

    /* Register callbacks */

    /* Register easing callbacks */

    /* Register images */
    lv_xml_register_image(NULL, "icone_wifi", icone_wifi);
    lv_xml_register_image(NULL, "icone_sino", icone_sino);
    lv_xml_register_image(NULL, "icone_sino_grande", icone_sino_grande);
    lv_xml_register_image(NULL, "icone_mic", icone_mic);
    lv_xml_register_image(NULL, "icone_ok", icone_ok);
#endif

#if !defined(LV_USE_XML) || LV_USE_XML == 0
    /*--------------------
     *  Permanent screens
     *-------------------*/
    /* If XML is enabled it's assumed that the permanent screens are created
     * manually from XML using lv_xml_create() */
#endif
}

void assistente_ui_set_target(uint32_t target)
{
    assistente_ui_target = target;
}

uint32_t assistente_ui_get_target(void)
{
    return assistente_ui_target;
}

bool assistente_ui_check_target(uint32_t target)
{
    return (assistente_ui_target & target) ? true : false;
}

/* Callbacks */

/**********************
 *   STATIC FUNCTIONS
 **********************/

static void check_font(lv_font_t ** font, const char * name)
{
    if (!(*font)) {
        *font = (lv_font_t *)LV_FONT_DEFAULT;
        LV_LOG_WARN("font `%s` was not set. Using `LV_FONT_DEFAULT` instead", name);
    }
}