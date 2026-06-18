SET(SOURCES components/ui_comp_image1.c
    components/ui_comp.c
    screens/ui_PANTALLA_EN_ESPERA.c
    screens/ui_PANTALLA_IMPRIMIENDO.c
    screens/ui_PANTALLA_PAUSA.c
    screens/ui_PANTALLA_ERROR.c
    screens/ui_PANTALLA_TOOLHEAD.c
    screens/ui_PANTALLA_AJUSTES.c
    screens/ui_PANTALLA_G_CODES.c
    screens/ui_PANTALLA_MACROS.c
    screens/ui_PANTALLA_CONFIRMACION_G_CODES.c
    screens/ui_PANTALLA_DETALLES_IMPRESION.c
    screens/ui_PANTALLA_OTROS.c
    ui.c
    components/ui_comp_hook.c
    ui_helpers.c
    images/ui_img_icn_settings_png.c
    images/ui_img_1733008517.c
    images/ui_img_arrow_left_png.c
    images/ui_img_icn_head_png.c
    images/ui_img_icn_bed_png.c
    images/ui_img_icn_print_png.c
    images/ui_img_icn_control_png.c
    images/ui_img_1739862198.c
    images/ui_img_icn_time_1_png.c
    images/ui_img_icn_move_png.c
    images/ui_img_arrow_up_png.c
    images/ui_img_arrow_down_png.c
    images/ui_img_arrow_right_png.c
    images/ui_img_icn_home_png.c
    images/ui_img_icn_disable_png.c
    images/ui_img_play_png.c
    images/ui_img_pause_png.c
    images/ui_img_exclude_png.c
    images/ui_img_emergencia_png.c
    images/ui_img_cancelar_png.c)

add_library(ui ${SOURCES})
