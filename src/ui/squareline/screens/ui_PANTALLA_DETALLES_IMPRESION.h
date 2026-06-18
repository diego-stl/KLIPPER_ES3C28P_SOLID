#ifndef _UI_PANTALLA_DETALLES_IMPRESION_H
#define _UI_PANTALLA_DETALLES_IMPRESION_H

#ifdef __cplusplus
extern "C" {
#endif

#include "../ui.h"

extern lv_obj_t * ui_PANTALLA_DETALLES_IMPRESION;
extern lv_obj_t * ui_barra_superior_detalles;
extern lv_obj_t * ui_titulo_detalles;
extern lv_obj_t * ui_pantalla_anterior_detalles;
extern lv_obj_t * ui_container_detalles;
extern lv_obj_t * ui_DETALLES_THUMBNAIL_IMG;
extern lv_obj_t * ui_DETALLES_LABEL_NOMBRE;
extern lv_obj_t * ui_DETALLES_LABEL_TIEMPO;
extern lv_obj_t * ui_DETALLES_LABEL_FILAMENTO;
extern lv_obj_t * ui_DETALLES_CONTAINER_COLORES;

void ui_PANTALLA_DETALLES_IMPRESION_screen_init(void);
void ui_PANTALLA_DETALLES_IMPRESION_screen_destroy(void);

#ifdef __cplusplus
} /*extern "C"*/
#endif

#endif
