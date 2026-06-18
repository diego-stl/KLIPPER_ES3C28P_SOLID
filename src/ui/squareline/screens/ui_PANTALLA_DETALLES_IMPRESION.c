#include "../ui.h"

lv_obj_t * ui_PANTALLA_DETALLES_IMPRESION = NULL;
lv_obj_t * ui_barra_superior_detalles = NULL;
lv_obj_t * ui_titulo_detalles = NULL;
lv_obj_t * ui_pantalla_anterior_detalles = NULL;
lv_obj_t * ui_container_detalles = NULL;
lv_obj_t * ui_DETALLES_THUMBNAIL_IMG = NULL;
lv_obj_t * ui_DETALLES_LABEL_NOMBRE = NULL;
lv_obj_t * ui_DETALLES_LABEL_TIEMPO = NULL;
lv_obj_t * ui_DETALLES_LABEL_FILAMENTO = NULL;
lv_obj_t * ui_DETALLES_CONTAINER_COLORES = NULL;

// build functions

void ui_PANTALLA_DETALLES_IMPRESION_screen_init(void)
{
    ui_PANTALLA_DETALLES_IMPRESION = lv_obj_create(NULL);
    lv_obj_clear_flag(ui_PANTALLA_DETALLES_IMPRESION, LV_OBJ_FLAG_SCROLLABLE);      /// Flags
    lv_obj_set_style_bg_color(ui_PANTALLA_DETALLES_IMPRESION, lv_color_hex(0x000015), LV_PART_MAIN | LV_STATE_DEFAULT); // Fondo azul muy oscuro
    lv_obj_set_style_bg_opa(ui_PANTALLA_DETALLES_IMPRESION, 255, LV_PART_MAIN | LV_STATE_DEFAULT);

    ui_barra_superior_detalles = lv_obj_create(ui_PANTALLA_DETALLES_IMPRESION);
    lv_obj_set_width(ui_barra_superior_detalles, 304);
    lv_obj_set_height(ui_barra_superior_detalles, 28);
    lv_obj_set_x(ui_barra_superior_detalles, -1);
    lv_obj_set_y(ui_barra_superior_detalles, -104);
    lv_obj_set_align(ui_barra_superior_detalles, LV_ALIGN_CENTER);
    lv_obj_clear_flag(ui_barra_superior_detalles, LV_OBJ_FLAG_SCROLLABLE);      /// Flags
    lv_obj_set_style_bg_color(ui_barra_superior_detalles, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(ui_barra_superior_detalles, 255, LV_PART_MAIN | LV_STATE_DEFAULT);

    ui_titulo_detalles = lv_label_create(ui_barra_superior_detalles);
    lv_obj_set_width(ui_titulo_detalles, LV_SIZE_CONTENT);   /// 1
    lv_obj_set_height(ui_titulo_detalles, LV_SIZE_CONTENT);    /// 1
    lv_obj_set_x(ui_titulo_detalles, -3);
    lv_obj_set_y(ui_titulo_detalles, 0);
    lv_obj_set_align(ui_titulo_detalles, LV_ALIGN_CENTER);
    lv_label_set_text(ui_titulo_detalles, "IMPRIMIENDO ESTE");

    ui_pantalla_anterior_detalles = lv_btn_create(ui_barra_superior_detalles);
    lv_obj_set_width(ui_pantalla_anterior_detalles, 37);
    lv_obj_set_height(ui_pantalla_anterior_detalles, 21);
    lv_obj_set_x(ui_pantalla_anterior_detalles, -134);
    lv_obj_set_y(ui_pantalla_anterior_detalles, -1);
    lv_obj_set_align(ui_pantalla_anterior_detalles, LV_ALIGN_CENTER);
    lv_obj_add_flag(ui_pantalla_anterior_detalles, LV_OBJ_FLAG_SCROLL_ON_FOCUS);     /// Flags
    lv_obj_clear_flag(ui_pantalla_anterior_detalles, LV_OBJ_FLAG_SCROLLABLE);      /// Flags
    lv_obj_set_style_bg_color(ui_pantalla_anterior_detalles, lv_color_hex(0x051273), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(ui_pantalla_anterior_detalles, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_img_src(ui_pantalla_anterior_detalles, &ui_img_arrow_left_png, LV_PART_MAIN | LV_STATE_DEFAULT);

    // Contenedor principal de detalles
    ui_container_detalles = lv_obj_create(ui_PANTALLA_DETALLES_IMPRESION);
    lv_obj_set_width(ui_container_detalles, 304);
    lv_obj_set_height(ui_container_detalles, 200);
    lv_obj_set_x(ui_container_detalles, 0);
    lv_obj_set_y(ui_container_detalles, 16);
    lv_obj_set_align(ui_container_detalles, LV_ALIGN_CENTER);
    lv_obj_clear_flag(ui_container_detalles, LV_OBJ_FLAG_SCROLLABLE);      /// Flags
    lv_obj_set_style_bg_color(ui_container_detalles, lv_color_hex(0x08081C), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(ui_container_detalles, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(ui_container_detalles, lv_color_hex(0x202040), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(ui_container_detalles, 1, LV_PART_MAIN | LV_STATE_DEFAULT);

    // 1. Thumbnail de 100x100 (Izquierda, centrado verticalmente)
    ui_DETALLES_THUMBNAIL_IMG = lv_img_create(ui_container_detalles);
    lv_obj_set_width(ui_DETALLES_THUMBNAIL_IMG, 100);
    lv_obj_set_height(ui_DETALLES_THUMBNAIL_IMG, 100);
    lv_obj_set_x(ui_DETALLES_THUMBNAIL_IMG, -83);
    lv_obj_set_y(ui_DETALLES_THUMBNAIL_IMG, -7);
    lv_obj_set_align(ui_DETALLES_THUMBNAIL_IMG, LV_ALIGN_CENTER);
    lv_obj_set_style_bg_color(ui_DETALLES_THUMBNAIL_IMG, lv_color_hex(0x1F202E), LV_PART_MAIN | LV_STATE_DEFAULT); // Fondo por defecto
    lv_obj_set_style_bg_opa(ui_DETALLES_THUMBNAIL_IMG, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(ui_DETALLES_THUMBNAIL_IMG, 8, LV_PART_MAIN | LV_STATE_DEFAULT);

    // 2. Información textual (Derecha, centrado verticalmente)
    // Nombre
    ui_DETALLES_LABEL_NOMBRE = lv_label_create(ui_container_detalles);
    lv_obj_set_width(ui_DETALLES_LABEL_NOMBRE, 160);
    lv_obj_set_height(ui_DETALLES_LABEL_NOMBRE, LV_SIZE_CONTENT);
    lv_obj_set_x(ui_DETALLES_LABEL_NOMBRE, 58);
    lv_obj_set_y(ui_DETALLES_LABEL_NOMBRE, -42);
    lv_obj_set_align(ui_DETALLES_LABEL_NOMBRE, LV_ALIGN_CENTER);
    lv_label_set_text(ui_DETALLES_LABEL_NOMBRE, "nombre");
    lv_obj_set_style_text_align(ui_DETALLES_LABEL_NOMBRE, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_font(ui_DETALLES_LABEL_NOMBRE, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(ui_DETALLES_LABEL_NOMBRE, lv_color_hex(0xFFFFFF), 0);

    // Tiempo Estimado
    ui_DETALLES_LABEL_TIEMPO = lv_label_create(ui_container_detalles);
    lv_obj_set_width(ui_DETALLES_LABEL_TIEMPO, 160);
    lv_obj_set_height(ui_DETALLES_LABEL_TIEMPO, LV_SIZE_CONTENT);
    lv_obj_set_x(ui_DETALLES_LABEL_TIEMPO, 58);
    lv_obj_set_y(ui_DETALLES_LABEL_TIEMPO, -12);
    lv_obj_set_align(ui_DETALLES_LABEL_TIEMPO, LV_ALIGN_CENTER);
    lv_label_set_text(ui_DETALLES_LABEL_TIEMPO, "tiempo estimado");
    lv_obj_set_style_text_align(ui_DETALLES_LABEL_TIEMPO, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_font(ui_DETALLES_LABEL_TIEMPO, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(ui_DETALLES_LABEL_TIEMPO, lv_color_hex(0xBBBBFF), 0);

    // Gramos a usar
    ui_DETALLES_LABEL_FILAMENTO = lv_label_create(ui_container_detalles);
    lv_obj_set_width(ui_DETALLES_LABEL_FILAMENTO, 160);
    lv_obj_set_height(ui_DETALLES_LABEL_FILAMENTO, LV_SIZE_CONTENT);
    lv_obj_set_x(ui_DETALLES_LABEL_FILAMENTO, 58);
    lv_obj_set_y(ui_DETALLES_LABEL_FILAMENTO, 13);
    lv_obj_set_align(ui_DETALLES_LABEL_FILAMENTO, LV_ALIGN_CENTER);
    lv_label_set_text(ui_DETALLES_LABEL_FILAMENTO, "gramos a usar");
    lv_obj_set_style_text_align(ui_DETALLES_LABEL_FILAMENTO, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_font(ui_DETALLES_LABEL_FILAMENTO, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(ui_DETALLES_LABEL_FILAMENTO, lv_color_hex(0xBBBBFF), 0);

    // Contenedor para mostrar los colores del filamento
    ui_DETALLES_CONTAINER_COLORES = lv_obj_create(ui_container_detalles);
    lv_obj_remove_style_all(ui_DETALLES_CONTAINER_COLORES);
    lv_obj_set_width(ui_DETALLES_CONTAINER_COLORES, 150);
    lv_obj_set_height(ui_DETALLES_CONTAINER_COLORES, 26);
    lv_obj_set_x(ui_DETALLES_CONTAINER_COLORES, 58);
    lv_obj_set_y(ui_DETALLES_CONTAINER_COLORES, 43);
    lv_obj_set_align(ui_DETALLES_CONTAINER_COLORES, LV_ALIGN_CENTER);
    lv_obj_set_style_bg_color(ui_DETALLES_CONTAINER_COLORES, lv_color_hex(0x1F202E), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(ui_DETALLES_CONTAINER_COLORES, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(ui_DETALLES_CONTAINER_COLORES, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    // Disposición horizontal flex
    lv_obj_set_layout(ui_DETALLES_CONTAINER_COLORES, LV_LAYOUT_FLEX);
    lv_obj_set_flex_flow(ui_DETALLES_CONTAINER_COLORES, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(ui_DETALLES_CONTAINER_COLORES, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(ui_DETALLES_CONTAINER_COLORES, 8, 0);
}

void ui_PANTALLA_DETALLES_IMPRESION_screen_destroy(void)
{
    if(ui_PANTALLA_DETALLES_IMPRESION) lv_obj_del(ui_PANTALLA_DETALLES_IMPRESION);

    // NULL screen variables
    ui_PANTALLA_DETALLES_IMPRESION = NULL;
    ui_barra_superior_detalles = NULL;
    ui_titulo_detalles = NULL;
    ui_pantalla_anterior_detalles = NULL;
    ui_container_detalles = NULL;
    ui_DETALLES_THUMBNAIL_IMG = NULL;
    ui_DETALLES_LABEL_NOMBRE = NULL;
    ui_DETALLES_LABEL_TIEMPO = NULL;
    ui_DETALLES_LABEL_FILAMENTO = NULL;
    ui_DETALLES_CONTAINER_COLORES = NULL;
}
