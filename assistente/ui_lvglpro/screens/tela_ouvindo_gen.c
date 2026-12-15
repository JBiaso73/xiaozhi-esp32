/**
 * @file tela_ouvindo_gen.c
 * @brief Template source file for LVGL objects
 */

/*********************
 *      INCLUDES
 *********************/

#include "tela_ouvindo_gen.h"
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

lv_obj_t * tela_ouvindo_create(void)
{
    LV_TRACE_OBJ_CREATE("begin");


    lv_obj_t * the_root = NULL;

    #if ASSISTENTE_UI_CHECK_COMPILE_TARGET(ASSISTENTE_UI_TARGET_ALL)
    if (assistente_ui_check_target(ASSISTENTE_UI_TARGET_ALL)) {
        lv_obj_t * lv_obj_0 = lv_obj_create(NULL);
        lv_obj_set_name_static(lv_obj_0, "tela_ouvindo_#");

        lv_obj_add_style(lv_obj_0, &estilo_tela, 0);
        lv_obj_t * lv_label_0 = lv_label_create(lv_obj_0);
        lv_label_set_text(lv_label_0, "Pode falar");
        lv_obj_set_align(lv_label_0, LV_ALIGN_TOP_MID);
        lv_obj_set_y(lv_label_0, 34);
        lv_obj_set_style_text_font(lv_label_0, fonte_pequena, 0);
        lv_obj_add_style(lv_label_0, &estilo_texto_suave, 0);

        lv_obj_t * lv_obj_1 = lv_obj_create(lv_obj_0);
        lv_obj_set_width(lv_obj_1, 176);
        lv_obj_set_height(lv_obj_1, 176);
        lv_obj_set_align(lv_obj_1, LV_ALIGN_CENTER);
        lv_obj_set_y(lv_obj_1, -6);
        lv_obj_set_flag(lv_obj_1, LV_OBJ_FLAG_SCROLLABLE, false);
        lv_obj_set_flag(lv_obj_1, LV_OBJ_FLAG_CLICKABLE, false);
        lv_obj_set_style_bg_color(lv_obj_1, COR_OUVINDO, 0);
        lv_obj_set_style_bg_opa(lv_obj_1, (255 * 14 / 100), 0);
        lv_obj_add_style(lv_obj_1, &estilo_circulo, 0);

        lv_obj_t * lv_obj_2 = lv_obj_create(lv_obj_0);
        lv_obj_set_width(lv_obj_2, 138);
        lv_obj_set_height(lv_obj_2, 138);
        lv_obj_set_align(lv_obj_2, LV_ALIGN_CENTER);
        lv_obj_set_y(lv_obj_2, -6);
        lv_obj_set_flag(lv_obj_2, LV_OBJ_FLAG_SCROLLABLE, false);
        lv_obj_set_flag(lv_obj_2, LV_OBJ_FLAG_CLICKABLE, false);
        lv_obj_set_style_bg_color(lv_obj_2, COR_OUVINDO, 0);
        lv_obj_set_style_bg_opa(lv_obj_2, (255 * 26 / 100), 0);
        lv_obj_add_style(lv_obj_2, &estilo_circulo, 0);

        lv_obj_t * lv_obj_3 = lv_obj_create(lv_obj_0);
        lv_obj_set_width(lv_obj_3, 100);
        lv_obj_set_height(lv_obj_3, 100);
        lv_obj_set_align(lv_obj_3, LV_ALIGN_CENTER);
        lv_obj_set_y(lv_obj_3, -6);
        lv_obj_set_flag(lv_obj_3, LV_OBJ_FLAG_SCROLLABLE, false);
        lv_obj_set_flag(lv_obj_3, LV_OBJ_FLAG_CLICKABLE, false);
        lv_obj_set_style_bg_color(lv_obj_3, COR_OUVINDO_CLARO, 0);
        lv_obj_set_style_bg_grad_color(lv_obj_3, COR_OUVINDO, 0);
        lv_obj_set_style_bg_grad_dir(lv_obj_3, LV_GRAD_DIR_VER, 0);
        lv_obj_set_style_bg_opa(lv_obj_3, (255 * 100 / 100), 0);
        lv_obj_set_style_shadow_width(lv_obj_3, 24, 0);
        lv_obj_set_style_shadow_color(lv_obj_3, COR_OUVINDO, 0);
        lv_obj_set_style_shadow_opa(lv_obj_3, (255 * 60 / 100), 0);
        lv_obj_add_style(lv_obj_3, &estilo_circulo, 0);
        lv_obj_t * lv_image_0 = lv_image_create(lv_obj_3);
        lv_image_set_src(lv_image_0, icone_mic);
        lv_obj_set_align(lv_image_0, LV_ALIGN_CENTER);
        lv_obj_set_style_image_recolor(lv_image_0, lv_color_hex(0xFFFFFF), 0);
        lv_obj_set_style_image_recolor_opa(lv_image_0, (255 * 100 / 100), 0);

        lv_obj_t * lv_label_1 = lv_label_create(lv_obj_0);
        lv_label_set_text(lv_label_1, "Estou ouvindo…");
        lv_obj_set_align(lv_label_1, LV_ALIGN_BOTTOM_MID);
        lv_obj_set_y(lv_label_1, -30);
        lv_obj_set_style_text_font(lv_label_1, fonte_media, 0);

        the_root = lv_obj_0;
    }
    #endif

    LV_TRACE_OBJ_CREATE("finished");

    return the_root;
}

/**********************
 *   STATIC FUNCTIONS
 **********************/

