/**
 * @file tela_inicio_gen.c
 * @brief Template source file for LVGL objects
 */

/*********************
 *      INCLUDES
 *********************/

#include "tela_inicio_gen.h"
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

lv_obj_t * tela_inicio_create(void)
{
    LV_TRACE_OBJ_CREATE("begin");


    lv_obj_t * the_root = NULL;

    #if ASSISTENTE_UI_CHECK_COMPILE_TARGET(ASSISTENTE_UI_TARGET_ALL)
    if (assistente_ui_check_target(ASSISTENTE_UI_TARGET_ALL)) {
        lv_obj_t * lv_obj_0 = lv_obj_create(NULL);
        lv_obj_set_name_static(lv_obj_0, "tela_inicio_#");

        lv_obj_add_style(lv_obj_0, &estilo_tela, 0);
        lv_obj_t * anel_dia = lv_arc_create(lv_obj_0);
        lv_obj_set_name(anel_dia, "anel_dia");
        lv_obj_set_width(anel_dia, 228);
        lv_obj_set_height(anel_dia, 228);
        lv_obj_set_align(anel_dia, LV_ALIGN_CENTER);
        lv_obj_set_y(anel_dia, Y_ANEL);
        lv_arc_set_rotation(anel_dia, 270);
        lv_arc_set_bg_start_angle(anel_dia, 0);
        lv_arc_set_bg_end_angle(anel_dia, 360);
        lv_arc_set_min_value(anel_dia, 0);
        lv_arc_set_max_value(anel_dia, 100);
        lv_arc_set_value(anel_dia, 62);
        lv_obj_set_flag(anel_dia, LV_OBJ_FLAG_CLICKABLE, false);
        lv_obj_set_style_arc_width(anel_dia, 6, 0);
        lv_obj_set_style_arc_color(anel_dia, COR_CARTAO, 0);
        lv_obj_set_style_arc_rounded(anel_dia, true, 0);
        lv_obj_set_style_arc_width(anel_dia, 6, LV_PART_INDICATOR);
        lv_obj_set_style_arc_color(anel_dia, COR_DESTAQUE, LV_PART_INDICATOR);
        lv_obj_set_style_arc_rounded(anel_dia, true, LV_PART_INDICATOR);
        lv_obj_set_style_bg_opa(anel_dia, 0, LV_PART_KNOB);
        lv_obj_set_style_pad_all(anel_dia, 0, LV_PART_KNOB);

        lv_obj_t * wifi = lv_image_create(lv_obj_0);
        lv_obj_set_name(wifi, "wifi");
        lv_image_set_src(wifi, icone_wifi);
        lv_obj_set_align(wifi, LV_ALIGN_TOP_MID);
        lv_obj_set_y(wifi, Y_WIFI);
        lv_obj_set_style_image_recolor(wifi, COR_DESTAQUE, 0);
        lv_obj_set_style_image_recolor_opa(wifi, (255 * 100 / 100), 0);

        lv_obj_t * hora = lv_label_create(lv_obj_0);
        lv_obj_set_name(hora, "hora");
        lv_label_set_text(hora, "14:35");
        lv_obj_set_align(hora, LV_ALIGN_CENTER);
        lv_obj_set_y(hora, Y_HORA);
        lv_obj_set_style_text_font(hora, fonte_relogio, 0);
        lv_obj_set_style_text_letter_space(hora, -1, 0);

        lv_obj_t * data = lv_label_create(lv_obj_0);
        lv_obj_set_name(data, "data");
        lv_label_set_text(data, "segunda, 15 de dez");
        lv_obj_set_align(data, LV_ALIGN_CENTER);
        lv_obj_set_y(data, Y_DATA);
        lv_obj_set_style_text_font(data, fonte_texto, 0);
        lv_obj_add_style(data, &estilo_texto_suave, 0);

        lv_obj_t * cartao_lembrete = lv_obj_create(lv_obj_0);
        lv_obj_set_name(cartao_lembrete, "cartao_lembrete");
        lv_obj_set_width(cartao_lembrete, LV_SIZE_CONTENT);
        lv_obj_set_height(cartao_lembrete, LV_SIZE_CONTENT);
        lv_obj_set_align(cartao_lembrete, LV_ALIGN_BOTTOM_MID);
        lv_obj_set_y(cartao_lembrete, Y_CARTAO);
        lv_obj_set_flex_flow(cartao_lembrete, LV_FLEX_FLOW_ROW);
        lv_obj_set_style_flex_cross_place(cartao_lembrete, LV_FLEX_ALIGN_CENTER, 0);
        lv_obj_set_style_pad_column(cartao_lembrete, 6, 0);
        lv_obj_set_flag(cartao_lembrete, LV_OBJ_FLAG_SCROLLABLE, false);
        lv_obj_set_style_bg_color(cartao_lembrete, COR_CARTAO, 0);
        lv_obj_set_style_bg_opa(cartao_lembrete, (255 * 100 / 100), 0);
        lv_obj_set_style_radius(cartao_lembrete, 16, 0);
        lv_obj_set_style_border_width(cartao_lembrete, 0, 0);
        lv_obj_set_style_pad_hor(cartao_lembrete, 12, 0);
        lv_obj_set_style_pad_ver(cartao_lembrete, 7, 0);
        lv_obj_t * lv_image_0 = lv_image_create(cartao_lembrete);
        lv_image_set_src(lv_image_0, icone_sino);
        lv_obj_set_style_image_recolor(lv_image_0, COR_ALERTA_TOPO, 0);
        lv_obj_set_style_image_recolor_opa(lv_image_0, (255 * 100 / 100), 0);

        lv_obj_t * texto_lembrete = lv_label_create(cartao_lembrete);
        lv_obj_set_name(texto_lembrete, "texto_lembrete");
        lv_label_set_text(texto_lembrete, "16:00  Dentista");
        lv_obj_set_style_text_font(texto_lembrete, fonte_pequena, 0);

        the_root = lv_obj_0;
    }
    #endif

    LV_TRACE_OBJ_CREATE("finished");

    return the_root;
}

/**********************
 *   STATIC FUNCTIONS
 **********************/

