/**
 * @file assistente_ui.h
 */

#ifndef LVGL_PRO_ASSISTENTE_UI_H
#define LVGL_PRO_ASSISTENTE_UI_H

#ifdef __cplusplus
extern "C" {
#endif

/*********************
 *      DEFINES
 *********************/

/* Target(s) selected at startup: one or more ASSISTENTE_UI_TARGET_* values OR-ed together. */
#ifndef ASSISTENTE_UI_COMPILE_TARGET
#define ASSISTENTE_UI_COMPILE_TARGET ASSISTENTE_UI_TARGET_ALL
#endif

/*********************
 *      INCLUDES
 *********************/

#include "assistente_ui_gen.h"

/**********************
 *      TYPEDEFS
 **********************/

/**********************
 * GLOBAL VARIABLES
 **********************/

/**********************
 * GLOBAL PROTOTYPES
 **********************/

/**
 * Initialize the component library
 */
void assistente_ui_init(const char * asset_path);

/**********************
 *      MACROS
 **********************/

#ifdef __cplusplus
} /*extern "C"*/
#endif

#endif /*LVGL_PRO_ASSISTENTE_UI_H*/