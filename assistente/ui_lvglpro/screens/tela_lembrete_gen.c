/**
 * @file tela_lembrete_gen.c
 * @brief Template source file for LVGL objects
 */

/*********************
 *      INCLUDES
 *********************/

#include "tela_lembrete_gen.h"
#include "../assistente_ui.h"

/*********************
 *      DEFINES
 *********************/

/**********************
 *      TYPEDEFS
 **********************/

/***********************
 *  STATIC VARIABLES
 **********************/

/***********************
 *  STATIC PROTOTYPES
 **********************/

/**********************
 *   GLOBAL FUNCTIONS
 **********************/

lv_obj_t * tela_lembrete_create(void)
{
    LV_TRACE_OBJ_CREATE("begin");


    lv_obj_t * the_root = NULL;

    #if ASSISTENTE_UI_CHECK_COMPILE_TARGET(ASSISTENTE_UI_TARGET_ALL)
    if (assistente_ui_check_target(ASSISTENTE_UI_TARGET_ALL)) {
        lv_obj_t * lv_obj_0 = lv_obj_create(NULL);
        lv_obj_set_name_static(lv_obj_0, "tela_lembrete_#");

        lv_obj_add_style(lv_obj_0, &estilo_tela, 0);
        lv_obj_add_style(lv_obj_0, &estilo_alerta, 0);
        lv_obj_t * lv_obj_1 = lv_obj_create(lv_obj_0);
        lv_obj_set_width(lv_obj_1, 224);
        lv_obj_set_height(lv_obj_1, LV_SIZE_CONTENT);
        lv_obj_set_align(lv_obj_1, LV_ALIGN_CENTER);
        lv_obj_set_y(lv_obj_1, -16);
        lv_obj_set_flag(lv_obj_1, LV_OBJ_FLAG_SCROLLABLE, false);
        lv_obj_set_flag(lv_obj_1, LV_OBJ_FLAG_CLICKABLE, false);
        lv_obj_set_flex_flow(lv_obj_1, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_style_flex_main_place(lv_obj_1, LV_FLEX_ALIGN_CENTER, 0);
        lv_obj_set_style_flex_cross_place(lv_obj_1, LV_FLEX_ALIGN_CENTER, 0);
        lv_obj_set_style_pad_row(lv_obj_1, 2, 0);
        lv_obj_add_style(lv_obj_1, &estilo_limpo, 0);
        lv_obj_t * lv_obj_2 = lv_obj_create(lv_obj_1);
        lv_obj_set_width(lv_obj_2, 54);
        lv_obj_set_height(lv_obj_2, 54);
        lv_obj_set_flag(lv_obj_2, LV_OBJ_FLAG_SCROLLABLE, false);
        lv_obj_set_flag(lv_obj_2, LV_OBJ_FLAG_CLICKABLE, false);
        lv_obj_set_style_bg_color(lv_obj_2, lv_color_hex(0xFFFFFF), 0);
        lv_obj_set_style_bg_opa(lv_obj_2, (255 * 100 / 100), 0);
        lv_obj_set_style_margin_bottom(lv_obj_2, 4, 0);
        lv_obj_set_style_shadow_width(lv_obj_2, 20, 0);
        lv_obj_set_style_shadow_color(lv_obj_2, lv_color_hex(0x7A1030), 0);
        lv_obj_set_style_shadow_opa(lv_obj_2, (255 * 40 / 100), 0);
        lv_obj_set_style_shadow_offset_y(lv_obj_2, 4, 0);
        lv_obj_add_style(lv_obj_2, &estilo_circulo, 0);
        lv_obj_t * lv_image_0 = lv_image_create(lv_obj_2);
        lv_image_set_src(lv_image_0, icone_sino_grande);
        lv_obj_set_align(lv_image_0, LV_ALIGN_CENTER);
        lv_image_set_scale_x(lv_image_0, 180);
        lv_image_set_scale_y(lv_image_0, 180);
        lv_obj_set_style_image_recolor(lv_image_0, COR_ALERTA_BASE, 0);
        lv_obj_set_style_image_recolor_opa(lv_image_0, (255 * 100 / 100), 0);

        lv_obj_t * lv_label_0 = lv_label_create(lv_obj_1);
        lv_label_set_text(lv_label_0, "LEMBRETE");
        lv_obj_set_style_text_font(lv_label_0, fonte_pequena, 0);
        lv_obj_set_style_text_letter_space(lv_label_0, 3, 0);
        lv_obj_set_style_text_opa(lv_label_0, (255 * 85 / 100), 0);

        lv_obj_t * titulo = lv_label_create(lv_obj_1);
        lv_obj_set_name(titulo, "titulo");
        lv_label_set_text(titulo, "Tomar o remédio");
        lv_obj_set_width(titulo, 220);
        lv_obj_set_style_text_align(titulo, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_set_style_text_font(titulo, fonte_titulo, 0);

        lv_obj_t * quando = lv_label_create(lv_obj_1);
        lv_obj_set_name(quando, "quando");
        lv_label_set_text(quando, "às 15:00");
        lv_obj_set_style_text_font(quando, fonte_media, 0);
        lv_obj_set_style_text_opa(quando, (255 * 90 / 100), 0);

        lv_obj_t * lv_label_1 = lv_label_create(lv_obj_0);
        lv_label_set_text(lv_label_1, "Toque para falar");
        lv_obj_set_align(lv_label_1, LV_ALIGN_BOTTOM_MID);
        lv_obj_set_y(lv_label_1, -20);
        lv_obj_set_style_text_font(lv_label_1, fonte_pequena, 0);
        lv_obj_set_style_bg_color(lv_label_1, lv_color_hex(0xFFFFFF), 0);
        lv_obj_set_style_bg_opa(lv_label_1, (255 * 22 / 100), 0);
        lv_obj_set_style_radius(lv_label_1, 14, 0);
        lv_obj_set_style_pad_hor(lv_label_1, 14, 0);
        lv_obj_set_style_pad_ver(lv_label_1, 6, 0);

        the_root = lv_obj_0;
    }
    #endif

    LV_TRACE_OBJ_CREATE("finished");

    return the_root;
}

/**********************
 *   STATIC FUNCTIONS
 **********************/

