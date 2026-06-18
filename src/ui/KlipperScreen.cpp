#include "KlipperScreen.h"
#include "DisplayManager.h"
#include "services/AudioService.h"

#include <Arduino.h>
#include <WiFi.h>
#include <Preferences.h>

// Helper para evitar que los clics de botones se disparen durante gestos/desplazamientos
static bool is_drag_click() {
    lv_indev_t* indev = lv_indev_get_act();
    if (!indev) return false;
    
    // Si hay un gesto activo o se está desplazando, es un arrastre/deslizamiento
    if (lv_indev_get_gesture_dir(indev) != LV_DIR_NONE) return true;
    if (lv_indev_get_scroll_dir(indev) != LV_DIR_NONE) return true;
    if (lv_indev_get_scroll_obj(indev) != nullptr) return true;
    
    return false;
}
#define PREVENT_DRAG_CLICK() if (is_drag_click()) return;

// Instancia estática para acceder al cliente en los callbacks estáticos de LVGL
KlipperScreen* KlipperScreen::s_instance = nullptr;

KlipperScreen::KlipperScreen(IKlipperClient& klipper, AudioService* audio) 
    : _klipper(klipper), _audio(audio) {
    s_instance = this;
}

void KlipperScreen::build() {
    // 1. Inicializar la interfaz gráfica de SquareLine Studio
    ui_init();

    // Arrancar directamente en la pantalla dinámica actual en lugar de la pantalla de inicio
    _gotoDynamicScreen();

    // Ocultar paneles de confirmación por defecto en el arranque para asegurar un estado limpio
    if (ui_MENSAJE_CONFIRMAR_EMERGENCIA4) lv_obj_add_flag(ui_MENSAJE_CONFIRMAR_EMERGENCIA4, LV_OBJ_FLAG_HIDDEN);
    if (ui_MENSAJE_CONFIRMAR_EMERGENCIA) lv_obj_add_flag(ui_MENSAJE_CONFIRMAR_EMERGENCIA, LV_OBJ_FLAG_HIDDEN);
    if (ui_MENSAJE_CONFIRMAR_EMERGENCIA2) lv_obj_add_flag(ui_MENSAJE_CONFIRMAR_EMERGENCIA2, LV_OBJ_FLAG_HIDDEN);
    if (ui_MENSAJE_CONFIRMAR_CANCELAR) lv_obj_add_flag(ui_MENSAJE_CONFIRMAR_CANCELAR, LV_OBJ_FLAG_HIDDEN);
    if (ui_MENSAJE_CONFIRMAR_CANCELAR2) lv_obj_add_flag(ui_MENSAJE_CONFIRMAR_CANCELAR2, LV_OBJ_FLAG_HIDDEN);

    // 2. Agregar indicadores de estado WiFi y Klipper en todas las barras superiores (omitidas Inicio y M)
    _addIndicators(ui_barra_superior2,       1); // Standby / Espera
    _addIndicators(ui_barra_superior,        2); // Printing / Imprimiendo
    _addIndicators(ui_barra_superior4,       3); // Pause / Pausa
    _addIndicators(ui_barra_superior3,       4); // Error
    _addIndicators(ui_barra_superior1,       5); // Calibrate / Toolhead
    _addIndicators(ui_barra_superior5,       6); // Settings
    _addIndicators(ui_barra_superior7,       7); // Macros
    _addIndicators(ui_barra_superior6,       8); // G-codes
    _addIndicators(ui_barra_superior8,       9); // Confirmación G-codes
    _addIndicators(ui_barra_superior9,       10); // Otros

    // 4. Vincular callbacks en la pantalla de Espera (ocultar botón atrás a pantalla de inicio)
    if (ui_pantalla_anterior3) {
        lv_obj_add_flag(ui_pantalla_anterior3, LV_OBJ_FLAG_HIDDEN);
    }
    if (ui_BOTON_CALIBRACION1) {
        lv_obj_add_event_cb(ui_BOTON_CALIBRACION1, _onGoToCalibrateClick, LV_EVENT_CLICKED, nullptr);
    }
    if (ui_boton_AJUSTES) {
        lv_obj_add_event_cb(ui_boton_AJUSTES, _onGoToSettingsClick, LV_EVENT_CLICKED, nullptr);
    }
    if (ui_boton_movimiento1) {
        lv_obj_add_event_cb(ui_boton_movimiento1, _onGoToMacrosClick, LV_EVENT_CLICKED, nullptr);
    }
    if (ui_BOTON_SOLICITAR_EMERGENCIA2) {
        lv_obj_add_event_cb(ui_BOTON_SOLICITAR_EMERGENCIA2, _onShowEmergencyConfirmClick, LV_EVENT_CLICKED, ui_MENSAJE_CONFIRMAR_EMERGENCIA4);
    }
    if (ui_PARADA_DE_EMERGENCIA_4) {
        lv_obj_add_event_cb(ui_PARADA_DE_EMERGENCIA_4, _onEmergStopClick, LV_EVENT_CLICKED, ui_MENSAJE_CONFIRMAR_EMERGENCIA4);
    }
    if (ui_BOTON_CANCELAR_EMERGENCIA4) {
        lv_obj_remove_event_cb(ui_BOTON_CANCELAR_EMERGENCIA4, ui_event_BOTON_CANCELAR_EMERGENCIA4);
        lv_obj_add_event_cb(ui_BOTON_CANCELAR_EMERGENCIA4, _onHideEmergencyConfirmClick, LV_EVENT_CLICKED, ui_MENSAJE_CONFIRMAR_EMERGENCIA4);
    }
    if (ui_boton_imprimir) {
        lv_obj_add_event_cb(ui_boton_imprimir, _onGoToGcodesClick, LV_EVENT_CLICKED, nullptr);
    }
    if (ui_boton_gcodes1) {
        lv_obj_add_event_cb(ui_boton_gcodes1, _onGoToOtrosClick, LV_EVENT_CLICKED, nullptr);
    }

    // 5. Vincular callbacks en la pantalla de Imprimiendo (ocultar botón atrás a pantalla de inicio)
    if (ui_pantalla_anterior2) {
        lv_obj_add_flag(ui_pantalla_anterior2, LV_OBJ_FLAG_HIDDEN);
    }
    if (ui_boton_AJUSTES2) {
        lv_obj_add_event_cb(ui_boton_AJUSTES2, _onGoToSettingsClick, LV_EVENT_CLICKED, nullptr);
    }
    if (ui_BOTON_SOLICITAR_EMERGENCIA) {
        lv_obj_add_event_cb(ui_BOTON_SOLICITAR_EMERGENCIA, _onShowEmergencyConfirmClick, LV_EVENT_CLICKED, ui_MENSAJE_CONFIRMAR_EMERGENCIA);
    }
    if (ui_PARADA_DE_EMERGENCIA_) {
        lv_obj_add_event_cb(ui_PARADA_DE_EMERGENCIA_, _onEmergStopClick, LV_EVENT_CLICKED, ui_MENSAJE_CONFIRMAR_EMERGENCIA);
    }
    if (ui_BOTON_CANCELAR_EMERGENCIA) {
        lv_obj_remove_event_cb(ui_BOTON_CANCELAR_EMERGENCIA, ui_event_BOTON_CANCELAR_EMERGENCIA);
        lv_obj_add_event_cb(ui_BOTON_CANCELAR_EMERGENCIA, _onHideEmergencyConfirmClick, LV_EVENT_CLICKED, ui_MENSAJE_CONFIRMAR_EMERGENCIA);
    }
    if (ui_BOTON_PAUSAR) {
        lv_obj_add_event_cb(ui_BOTON_PAUSAR, _onPausePrintClick, LV_EVENT_CLICKED, nullptr);
    }
    if (ui_boton_movimiento3) {
        lv_obj_add_event_cb(ui_boton_movimiento3, _onGoToMacrosClick, LV_EVENT_CLICKED, nullptr);
    }
    if (ui_BOTON_SOLICITAR_CANCELAR2) {
        lv_obj_add_event_cb(ui_BOTON_SOLICITAR_CANCELAR2, _onShowCancelPrintConfirmClick, LV_EVENT_CLICKED, ui_MENSAJE_CONFIRMAR_CANCELAR);
    }
    if (ui_CANCELAR_) {
        lv_obj_add_event_cb(ui_CANCELAR_, _onCancelPrintClick, LV_EVENT_CLICKED, ui_MENSAJE_CONFIRMAR_CANCELAR);
    }
    if (ui_QUITAR_MENSAJE_) {
        lv_obj_remove_event_cb(ui_QUITAR_MENSAJE_, ui_event_QUITAR_MENSAJE_);
        lv_obj_add_event_cb(ui_QUITAR_MENSAJE_, _onHideCancelPrintConfirmClick, LV_EVENT_CLICKED, ui_MENSAJE_CONFIRMAR_CANCELAR);
    }
    if (ui_boton_gcodes3) {
        lv_obj_add_event_cb(ui_boton_gcodes3, _onGoToOtrosClick, LV_EVENT_CLICKED, nullptr);
    }
    if (ui_impresion) {
        lv_obj_add_flag(ui_impresion, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(ui_impresion, _onShowPrintDetailsClick, LV_EVENT_CLICKED, nullptr);
    }

    // 6. Vincular callbacks en la pantalla de Pausa (ocultar botón atrás a pantalla de inicio)
    if (ui_pantalla_anterior1) {
        lv_obj_add_flag(ui_pantalla_anterior1, LV_OBJ_FLAG_HIDDEN);
    }
    if (ui_boton_reanudar) {
        lv_obj_add_event_cb(ui_boton_reanudar, _onResumePrintClick, LV_EVENT_CLICKED, nullptr);
    }
    if (ui_BOTON_RETRAER) {
        lv_obj_add_event_cb(ui_BOTON_RETRAER, _onRetractClick, LV_EVENT_CLICKED, nullptr);
    }
    if (ui_BOTON_EXTRUIR) {
        lv_obj_add_event_cb(ui_BOTON_EXTRUIR, _onExtrudeClick, LV_EVENT_CLICKED, nullptr);
    }
    if (ui_impresion3) {
        lv_obj_add_flag(ui_impresion3, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(ui_impresion3, _onShowPrintDetailsClick, LV_EVENT_CLICKED, nullptr);
    }
    if (ui_BOTON_SOLICITAR_CANCELAR) {
        lv_obj_add_event_cb(ui_BOTON_SOLICITAR_CANCELAR, _onShowCancelPrintConfirmClick, LV_EVENT_CLICKED, ui_MENSAJE_CONFIRMAR_CANCELAR2);
    }
    if (ui_CANCELAR_2) {
        lv_obj_add_event_cb(ui_CANCELAR_2, _onCancelPrintClick, LV_EVENT_CLICKED, ui_MENSAJE_CONFIRMAR_CANCELAR2);
    }
    if (ui_QUITAR_MENSAJE_2) {
        lv_obj_remove_event_cb(ui_QUITAR_MENSAJE_2, ui_event_QUITAR_MENSAJE_2);
        lv_obj_add_event_cb(ui_QUITAR_MENSAJE_2, _onHideCancelPrintConfirmClick, LV_EVENT_CLICKED, ui_MENSAJE_CONFIRMAR_CANCELAR2);
    }
    if (ui_BOTON_SOLICITAR_EMERGENCIA4) {
        lv_obj_add_event_cb(ui_BOTON_SOLICITAR_EMERGENCIA4, _onShowEmergencyConfirmClick, LV_EVENT_CLICKED, ui_MENSAJE_CONFIRMAR_EMERGENCIA2);
    }
    if (ui_PARADA_DE_EMERGENCIA_2) {
        lv_obj_add_event_cb(ui_PARADA_DE_EMERGENCIA_2, _onEmergStopClick, LV_EVENT_CLICKED, ui_MENSAJE_CONFIRMAR_EMERGENCIA2);
    }
    if (ui_BOTON_CANCELAR_EMERGENCIA2) {
        lv_obj_remove_event_cb(ui_BOTON_CANCELAR_EMERGENCIA2, ui_event_BOTON_CANCELAR_EMERGENCIA2);
        lv_obj_add_event_cb(ui_BOTON_CANCELAR_EMERGENCIA2, _onHideEmergencyConfirmClick, LV_EVENT_CLICKED, ui_MENSAJE_CONFIRMAR_EMERGENCIA2);
    }

    // 7. Vincular callbacks en la pantalla de Calibrar
    if (ui_pantalla_anterior) {
        lv_obj_add_event_cb(ui_pantalla_anterior, _onBackToDynamicClick, LV_EVENT_CLICKED, nullptr);
    }
    if (ui_BOTON_X_NEG) {
        lv_obj_add_event_cb(ui_BOTON_X_NEG, _onMoveXNeg, LV_EVENT_CLICKED, nullptr);
    }
    if (ui_boton_X_POS) {
        lv_obj_add_event_cb(ui_boton_X_POS, _onMoveXPlus, LV_EVENT_CLICKED, nullptr);
    }
    if (ui_boton_Y_NEG) {
        lv_obj_add_event_cb(ui_boton_Y_NEG, _onMoveYNeg, LV_EVENT_CLICKED, nullptr);
    }
    if (ui_boton_Y_POS) {
        lv_obj_add_event_cb(ui_boton_Y_POS, _onMoveYPlus, LV_EVENT_CLICKED, nullptr);
    }
    if (ui_boton_Z_NEG) {
        lv_obj_add_event_cb(ui_boton_Z_NEG, _onMoveZNeg, LV_EVENT_CLICKED, nullptr);
    }
    if (ui_boton_Z_POSI) {
        lv_obj_add_event_cb(ui_boton_Z_POSI, _onMoveZPlus, LV_EVENT_CLICKED, nullptr);
    }
    if (ui_boton_HOME_XY) {
        lv_obj_add_event_cb(ui_boton_HOME_XY, _onHomeXY, LV_EVENT_CLICKED, nullptr);
    }
    if (ui_boton_HOME_Z) {
        lv_obj_add_event_cb(ui_boton_HOME_Z, _onHomeZ, LV_EVENT_CLICKED, nullptr);
    }
    if (ui_HOME_TODOS) {
        lv_obj_add_event_cb(ui_HOME_TODOS, _onHomeAll, LV_EVENT_CLICKED, nullptr);
    }
    if (ui_APAGAR_MOTORES) {
        lv_obj_add_event_cb(ui_APAGAR_MOTORES, _onMotorsOffClick, LV_EVENT_CLICKED, nullptr);
    }
    if (ui_boton_COOLDOWN) {
        lv_obj_add_event_cb(ui_boton_COOLDOWN, _onCoolDownClick, LV_EVENT_CLICKED, nullptr);
    }
    if (ui_Dropdown1) {
        lv_obj_add_event_cb(ui_Dropdown1, _onPresetChange, LV_EVENT_VALUE_CHANGED, nullptr);
    }
    if (ui_Roller2) {
        lv_obj_add_event_cb(ui_Roller2, _onBedRollerChange, LV_EVENT_VALUE_CHANGED, nullptr);
    }
    if (ui_Roller3) {
        lv_obj_add_event_cb(ui_Roller3, _onHotendRollerChange, LV_EVENT_VALUE_CHANGED, nullptr);
    }

    // 8. Vincular callbacks en la pantalla de Ajustes
    if (ui_pantalla_anterior5) {
        lv_obj_add_event_cb(ui_pantalla_anterior5, _onBackFromSettingsClick, LV_EVENT_CLICKED, nullptr);
    }
    if (ui_SLIDER_BRILLO) {
        lv_obj_add_event_cb(ui_SLIDER_BRILLO, _onBrightnessSliderChange, LV_EVENT_ALL, nullptr);
        if (DisplayManager::s_instance) {
            int currentBrightness = DisplayManager::s_instance->getBrightness();
            if (currentBrightness < 5) {
                currentBrightness = 5;
                DisplayManager::s_instance->setBrightness(currentBrightness);
            }
            lv_slider_set_value(ui_SLIDER_BRILLO, currentBrightness, LV_ANIM_OFF);
        }
    }
    if (ui_ROLLER_DE_ESPERA_PARA_APAGAR_PWM) {
        lv_obj_add_event_cb(ui_ROLLER_DE_ESPERA_PARA_APAGAR_PWM, _onTimeoutRollerChange, LV_EVENT_VALUE_CHANGED, nullptr);
        if (DisplayManager::s_instance) {
            uint32_t tMs = DisplayManager::s_instance->getTimeoutMs();
            uint16_t rollerIdx = 0; // default 1 MIN (60000 ms)
            if (tMs == 300000) rollerIdx = 1;      // 5 MIN
            else if (tMs == 600000) rollerIdx = 2; // 10 MIN
            lv_roller_set_selected(ui_ROLLER_DE_ESPERA_PARA_APAGAR_PWM, rollerIdx, LV_ANIM_OFF);
        }
    }
    if (ui_Switch1) {
        lv_obj_add_event_cb(ui_Switch1, _onNotificationsSwitchChange, LV_EVENT_VALUE_CHANGED, nullptr);
        Preferences prefs;
        prefs.begin("klipper-pref", true);
        bool enabled = prefs.getBool("notif_enabled", true);
        prefs.end();
        _notificationsSoundsEnabled = enabled;
        if (enabled) {
            lv_obj_add_state(ui_Switch1, LV_STATE_CHECKED);
        } else {
            lv_obj_clear_state(ui_Switch1, LV_STATE_CHECKED);
        }
    }
    _interfaceSoundsEnabled = false;

    // 9. Vincular callbacks en la pantalla de Error
    if (ui_FIRMWARE_RESTART) {
        lv_obj_add_event_cb(ui_FIRMWARE_RESTART, _onFirmwareRestartClick, LV_EVENT_CLICKED, nullptr);
    }

    // 10. Vincular callbacks en las pantallas de G-Codes y Macros
    if (ui_PANTALLA_G_CODES) {
        lv_obj_add_event_cb(ui_PANTALLA_G_CODES, _onGcodesScreenLoaded, LV_EVENT_SCREEN_LOADED, nullptr);
    }
    if (ui_pantalla_anterior6) {
        lv_obj_add_event_cb(ui_pantalla_anterior6, _onBackToDynamicClick, LV_EVENT_CLICKED, nullptr);
    }
    if (ui_pantalla_anterior8) {
        lv_obj_add_event_cb(ui_pantalla_anterior8, _onBackToGcodesClick, LV_EVENT_CLICKED, nullptr);
    }
    if (ui_pantalla_anterior_detalles) {
        lv_obj_add_event_cb(ui_pantalla_anterior_detalles, _onBackFromPrintDetailsClick, LV_EVENT_CLICKED, nullptr);
    }
    if (ui_BOTON_IMPRIMIR_G_CODE) {
        lv_obj_add_event_cb(ui_BOTON_IMPRIMIR_G_CODE, _onPrintGcodeConfirmClick, LV_EVENT_CLICKED, nullptr);
    }
    if (ui_pantalla_anterior7) {
        lv_obj_add_event_cb(ui_pantalla_anterior7, _onBackToDynamicClick, LV_EVENT_CLICKED, nullptr);
    }
    if (ui_BOTON_MANDAR_MACRO) {
        lv_obj_remove_event_cb(ui_BOTON_MANDAR_MACRO, ui_event_BOTON_MANDAR_MACRO);
        lv_obj_add_event_cb(ui_BOTON_MANDAR_MACRO, _onMandarMacroClick, LV_EVENT_CLICKED, nullptr);
    }

    // 11. Vincular callbacks en la pantalla nueva Otros (Exclude Object)
    if (ui_PANTALLA_OTROS) {
        lv_obj_add_event_cb(ui_PANTALLA_OTROS, _onOtrosScreenLoaded, LV_EVENT_SCREEN_LOADED, nullptr);
    }
    if (ui_pantalla_anterior9) {
        lv_obj_add_event_cb(ui_pantalla_anterior9, _onBackToDynamicClick, LV_EVENT_CLICKED, nullptr);
    }
    if (ui_BOTON_CANCELAR_EXCLUDE) {
        lv_obj_add_event_cb(ui_BOTON_CANCELAR_EXCLUDE, _onExcludeCancelClick, LV_EVENT_CLICKED, nullptr);
    }

    _lastState = _klipper.getPrintState();
 
    // 12. Registrar feedback callback para el sonido del táctil (click suave)
    lv_indev_t* indev = lv_indev_get_next(nullptr);
    if (indev && indev->driver) {
        indev->driver->feedback_cb = _onIndevFeedback;
    }

    // 13. Aplicar temas visuales premium y optimizaciones de UI/UX táctiles
    _applyPremiumStyling();
}

void KlipperScreen::_addIndicators(lv_obj_t* bar, int index) {
    if (!bar) return;

    // Indicador de conexión de la IMPRESORA (punto)
    lv_obj_t* dot = lv_obj_create(bar);
    lv_obj_set_size(dot, 10, 10);
    lv_obj_align(dot, LV_ALIGN_RIGHT_MID, -45, 0);
    lv_obj_set_style_radius(dot, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(dot, lv_color_make(0x77, 0x77, 0x77), 0);
    lv_obj_set_style_border_width(dot, 0, 0);
    _connectionDots[index] = dot;

    // Indicador de conexión de red WIFI (icono)
    lv_obj_t* label = lv_label_create(bar);
    lv_label_set_text(label, LV_SYMBOL_WIFI);
    lv_obj_set_style_text_color(label, lv_color_make(0xFF, 0x17, 0x44), 0); // Rojo por defecto
    lv_obj_set_style_text_font(label, &lv_font_montserrat_16, 0);
    lv_obj_align(label, LV_ALIGN_RIGHT_MID, -10, 0);
    _statusLabels[index] = label;
}

void KlipperScreen::_updateTempLabels(lv_obj_t* tempLabel, lv_obj_t* targetLabel, float temp, float target) {
    if (tempLabel) {
        lv_label_set_text_fmt(tempLabel, "%d", (int)temp);
    }
    if (targetLabel) {
        lv_label_set_text_fmt(targetLabel, "/ %d", (int)target);
    }
}

float KlipperScreen::_getDistanceVal() {
    if (!ui_Roller4) return 1.0f;
    uint16_t sel = lv_roller_get_selected(ui_Roller4);
    switch (sel) {
        case 0: return 1.0f;
        case 1: return 5.0f;
        case 2: return 10.0f;
        case 3: return 20.0f;
        case 4: return 50.0f;
        case 5: return 100.0f;
        default: return 1.0f;
    }
}

void KlipperScreen::_gotoDynamicScreen() {
    String state = _klipper.getPrintState();
    lv_obj_t* targetScr = ui_PANTALLA_EN_ESPERA;
    void (*initFunc)(void) = &ui_PANTALLA_EN_ESPERA_screen_init;

    if (state == "printing") {
        targetScr = ui_PANTALLA_IMPRIMIENDO;
        initFunc = &ui_PANTALLA_IMPRIMIENDO_screen_init;
    } else if (state == "paused") {
        targetScr = ui_PANTALLA_PAUSA;
        initFunc = &ui_PANTALLA_PAUSA_screen_init;
    } else if (state == "error" || state == "shutdown") {
        targetScr = ui_PANTALLA_ERROR;
        initFunc = &ui_PANTALLA_ERROR_screen_init;
    }

    _ui_screen_change(&targetScr, LV_SCR_LOAD_ANIM_FADE_ON, 150, 0, initFunc);
}



void KlipperScreen::_refreshGcodeFilesList() {
    if (!ui_SELECCION_GCODE) return;

    // Eliminar listado anterior
    lv_obj_clean(ui_SELECCION_GCODE);

    if (_klipper.isFetchingGcodeFiles()) {
        // Mostrar mensaje de carga
        lv_obj_t* lbl = lv_label_create(ui_SELECCION_GCODE);
        lv_obj_align(lbl, LV_ALIGN_CENTER, 0, 0);
        lv_label_set_text(lbl, "Cargando archivos G-code...");
        lv_obj_set_style_text_color(lbl, lv_color_make(0xBB, 0xBB, 0xBB), 0);
        return;
    }

    int count = _klipper.getGcodeFilesCount();
    if (count == 0) {
        lv_obj_t* lbl = lv_label_create(ui_SELECCION_GCODE);
        lv_obj_align(lbl, LV_ALIGN_CENTER, 0, 0);
        if (_klipper.isConnected()) {
            lv_label_set_text(lbl, "No hay archivos G-code.");
        } else {
            lv_label_set_text(lbl, "Impresora desconectada.\nNo se pueden cargar archivos.");
            lv_obj_set_style_text_align(lbl, LV_TEXT_ALIGN_CENTER, 0);
        }
        lv_obj_set_style_text_color(lbl, lv_color_make(0xFF, 0x52, 0x52), 0);
        return;
    }

    int yOffset = 5;
    for (int i = 0; i < count; i++) {
        String fname = _klipper.getGcodeFile(i);

        // Contenedor de la fila
        lv_obj_t* row = lv_obj_create(ui_SELECCION_GCODE);
        lv_obj_remove_style_all(row);
        lv_obj_set_width(row, 285);
        lv_obj_set_height(row, 32);
        lv_obj_set_align(row, LV_ALIGN_TOP_MID);
        lv_obj_set_y(row, yOffset);
        lv_obj_clear_flag(row, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_add_flag(row, LV_OBJ_FLAG_CLICKABLE);

        // Estilo de fila
        lv_obj_set_style_bg_color(row, lv_color_hex(0x1C222F), 0);
        lv_obj_set_style_bg_color(row, lv_color_hex(0xFF6D00), LV_STATE_PRESSED);
        lv_obj_set_style_bg_opa(row, 255, 0);
        lv_obj_set_style_border_color(row, lv_color_hex(0x2D384E), 0);
        lv_obj_set_style_border_color(row, lv_color_hex(0xFF8C00), LV_STATE_PRESSED);
        lv_obj_set_style_border_width(row, 1, 0);
        lv_obj_set_style_radius(row, 6, 0);

        // Etiqueta de nombre de archivo (ocultando .gcode / .gco)
        lv_obj_t* lbl = lv_label_create(row);
        lv_obj_set_width(lbl, 265);
        lv_obj_set_height(lbl, 18);
        lv_obj_align(lbl, LV_ALIGN_LEFT_MID, 10, 0);
        
        String displayName = fname;
        if (displayName.endsWith(".gcode")) {
            displayName = displayName.substring(0, displayName.length() - 6);
        } else if (displayName.endsWith(".GCODE")) {
            displayName = displayName.substring(0, displayName.length() - 6);
        } else if (displayName.endsWith(".gco")) {
            displayName = displayName.substring(0, displayName.length() - 4);
        } else if (displayName.endsWith(".GCO")) {
            displayName = displayName.substring(0, displayName.length() - 4);
        }
        lv_label_set_text(lbl, displayName.c_str());
        
        lv_label_set_long_mode(lbl, LV_LABEL_LONG_DOT);
        lv_obj_clear_flag(lbl, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_style_text_color(lbl, lv_color_hex(0xFFFFFF), 0);
        lv_obj_set_style_text_font(lbl, &lv_font_montserrat_12, 0);

        // Almacenar índice de archivo
        row->user_data = (void*)(uintptr_t)i;
        lv_obj_add_event_cb(row, _onGcodeFileRowClick, LV_EVENT_CLICKED, nullptr);

        yOffset += 37;
    }
}



void KlipperScreen::tick() {
    static lv_obj_t* lastActiveScr = nullptr;
    static bool thumbnailSet = false;
    lv_obj_t* activeScr = lv_scr_act();
    if (activeScr != lastActiveScr) {
        lastActiveScr = activeScr;
        thumbnailSet = false;
    }

    // 0. Actualizar lista de G-codes asíncrona si ha finalizado
    if (activeScr == ui_PANTALLA_G_CODES) {
        if (_klipper.hasGcodeFilesUpdated()) {
            _klipper.clearGcodeFilesUpdated();
            _refreshGcodeFilesList();
        }
    }

    // 0.2 Actualizar lista de macros asíncrona si ha finalizado
    if (lv_scr_act() == ui_PANTALLA_MACROS) {
        if (_klipper.hasMacrosUpdated()) {
            _klipper.clearMacrosUpdated();
            _refreshMacrosRoller();
        }
    }

    // 0.1.1 Actualizar metadatos y thumbnail de detalles de impresión
    if (lv_scr_act() == ui_PANTALLA_DETALLES_IMPRESION) {
        if (_klipper.hasMetadataUpdated()) {
            _klipper.clearMetadataUpdated();
            
            // Actualizar etiquetas textuales
            if (ui_DETALLES_LABEL_TIEMPO) {
                lv_label_set_text_fmt(ui_DETALLES_LABEL_TIEMPO, "tiempo: %s", _klipper.getSelGcodeEstimatedTime().c_str());
            }
            if (ui_DETALLES_LABEL_FILAMENTO) {
                lv_label_set_text_fmt(ui_DETALLES_LABEL_FILAMENTO, "peso: %.2f g", _klipper.getSelGcodeFilamentUsed());
            }

            // Actualizar colores del filamento en el contenedor
            if (ui_DETALLES_CONTAINER_COLORES) {
                lv_obj_clean(ui_DETALLES_CONTAINER_COLORES);
                int colorsCount = _klipper.getSelGcodeColorsCount();
                for (int i = 0; i < colorsCount; i++) {
                    String hexColor = _klipper.getSelGcodeColor(i);
                    if (hexColor.startsWith("#") && hexColor.length() == 7) {
                        uint32_t val = strtol(hexColor.c_str() + 1, nullptr, 16);
                        
                        // Crear un indicador redondo de color
                        lv_obj_t* dot = lv_obj_create(ui_DETALLES_CONTAINER_COLORES);
                        lv_obj_remove_style_all(dot);
                        lv_obj_set_width(dot, 16);
                        lv_obj_set_height(dot, 16);
                        lv_obj_set_style_radius(dot, LV_RADIUS_CIRCLE, 0);
                        lv_obj_set_style_bg_color(dot, lv_color_hex(val), 0);
                        lv_obj_set_style_bg_opa(dot, 255, 0);
                        lv_obj_set_style_border_color(dot, lv_color_hex(0x555555), 0);
                        lv_obj_set_style_border_width(dot, 1, 0);
                    }
                }
            }

            // Decodificar y asignar miniatura PNG
            if (ui_DETALLES_THUMBNAIL_IMG) {
                uint8_t* rawPng = _klipper.getSelGcodeThumbnailPNG();
                size_t size = _klipper.getSelGcodeThumbnailPNGSize();
                if (rawPng != nullptr && size > 0) {
                    static lv_img_dsc_t detalles_thumbnail_dsc;
                    detalles_thumbnail_dsc.header.always_zero = 0;
                    detalles_thumbnail_dsc.header.w = 100;
                    detalles_thumbnail_dsc.header.h = 100;
                    detalles_thumbnail_dsc.header.cf = LV_IMG_CF_RAW_ALPHA;
                    detalles_thumbnail_dsc.data_size = size;
                    detalles_thumbnail_dsc.data = rawPng;
                    
                    lv_img_set_src(ui_DETALLES_THUMBNAIL_IMG, &detalles_thumbnail_dsc);
                } else {
                    lv_img_set_src(ui_DETALLES_THUMBNAIL_IMG, nullptr);
                }
            }
        }
    }

    // 0.1 Actualizar metadatos y thumbnail de confirmación de impresión
    if (lv_scr_act() == ui_PANTALLA_CONFIRMACION_G_CODES) {
        if (_klipper.hasMetadataUpdated()) {
            _klipper.clearMetadataUpdated();
            
            // Actualizar etiquetas textuales
            if (ui_GCODE_LABEL_TIEMPO) {
                lv_label_set_text_fmt(ui_GCODE_LABEL_TIEMPO, "tiempo: %s", _klipper.getSelGcodeEstimatedTime().c_str());
            }
            if (ui_GCODE_LABEL_FILAMENTO) {
                lv_label_set_text_fmt(ui_GCODE_LABEL_FILAMENTO, "peso: %.2f g", _klipper.getSelGcodeFilamentUsed());
            }

            // Actualizar colores del filamento en el contenedor
            if (ui_GCODE_CONTAINER_COLORES) {
                lv_obj_clean(ui_GCODE_CONTAINER_COLORES);
                int colorsCount = _klipper.getSelGcodeColorsCount();
                for (int i = 0; i < colorsCount; i++) {
                    String hexColor = _klipper.getSelGcodeColor(i);
                    if (hexColor.startsWith("#") && hexColor.length() == 7) {
                        uint32_t val = strtol(hexColor.c_str() + 1, nullptr, 16);
                        
                        // Crear un indicador redondo de color
                        lv_obj_t* dot = lv_obj_create(ui_GCODE_CONTAINER_COLORES);
                        lv_obj_remove_style_all(dot);
                        lv_obj_set_width(dot, 16);
                        lv_obj_set_height(dot, 16);
                        lv_obj_set_style_radius(dot, LV_RADIUS_CIRCLE, 0);
                        lv_obj_set_style_bg_color(dot, lv_color_hex(val), 0);
                        lv_obj_set_style_bg_opa(dot, 255, 0);
                        lv_obj_set_style_border_color(dot, lv_color_hex(0x555555), 0);
                        lv_obj_set_style_border_width(dot, 1, 0);
                    }
                }
            }

            // Decodificar y asignar miniatura PNG
            if (ui_GCODE_THUMBNAIL_IMG) {
                uint8_t* rawPng = _klipper.getSelGcodeThumbnailPNG();
                size_t size = _klipper.getSelGcodeThumbnailPNGSize();
                Serial.printf("[UI] Tick: ui_GCODE_THUMBNAIL_IMG detectado, ptr = %p, size = %d\n", rawPng, (int)size);
                if (rawPng != nullptr && size > 0) {
                    static lv_img_dsc_t sel_thumbnail_dsc;
                    sel_thumbnail_dsc.header.always_zero = 0;
                    sel_thumbnail_dsc.header.w = 100;
                    sel_thumbnail_dsc.header.h = 100;
                    sel_thumbnail_dsc.header.cf = LV_IMG_CF_RAW_ALPHA;
                    sel_thumbnail_dsc.data_size = size;
                    sel_thumbnail_dsc.data = rawPng;
                    
                    lv_img_set_src(ui_GCODE_THUMBNAIL_IMG, &sel_thumbnail_dsc);
                    Serial.printf("[UI] Miniatura asignada a ui_GCODE_THUMBNAIL_IMG (%d bytes)\n", (int)size);
                } else {
                    Serial.println("[UI] Miniatura nula, limpiando src");
                    lv_img_set_src(ui_GCODE_THUMBNAIL_IMG, nullptr);
                }
            }
        }
    }

    uint32_t now = millis();
    if (now - _lastTickUpdate < 500) return; // Actualizaciones visuales a 2Hz
    _lastTickUpdate = now;

    // 1. Actualizar colores de diagnósticos WiFi y Conexión de Klipper en todas las pantallas
    bool wifiConnected = (WiFi.status() == WL_CONNECTED);
    bool klipperConnected = _klipper.isConnected();
    lv_color_t wifiColor = wifiConnected ? lv_color_make(0x00, 0xE6, 0x76) : lv_color_make(0xFF, 0x17, 0x44);
    lv_color_t connColor = klipperConnected ? lv_color_make(0x00, 0xE6, 0x76) : lv_color_make(0xFF, 0x17, 0x44);

    for (int i = 0; i < 12; i++) {
        if (_statusLabels[i]) {
            lv_obj_set_style_text_color(_statusLabels[i], wifiColor, 0);
        }
        if (_connectionDots[i]) {
            lv_obj_set_style_bg_color(_connectionDots[i], connColor, 0);
        }
    }

    // 2. Gestionar transiciones automáticas de pantalla según el estado del Klipper
    String state = _klipper.getPrintState();
    // activeScr is defined at the top of tick()
    bool onDynamicScreen = (activeScr == ui_PANTALLA_EN_ESPERA ||
                            activeScr == ui_PANTALLA_IMPRIMIENDO ||
                            activeScr == ui_PANTALLA_PAUSA ||
                            activeScr == ui_PANTALLA_ERROR);

    if (state != _lastState) {
        Serial.printf("[UI] Cambio de estado de impresora detectado: %s -> %s\n", _lastState.c_str(), state.c_str());
        
        // Pitidos específicos ante cambio de estado (omitir en el primer tick o si las notificaciones están desactivadas)
        if (_lastState.length() > 0 && _audio && _notificationsSoundsEnabled) {
            if (state == "printing") {
                _audio->playNotification([this]() { _audio->playAlegreStart(); });
            } else if (state == "paused" && _lastState == "printing") {
                _audio->playNotification([this]() { _audio->playInformativoPaused(); });
            } else if (state == "cancelled") {
                _audio->playNotification([this]() { _audio->playTristeCancelled(); });
            } else if (state == "error" || state == "shutdown") {
                _audio->playNotification([this]() { _audio->playAlertaError(); });
            } else {
                _audio->playNotification([this]() { _audio->playAgradableBeep(); });
            }
        }
        
        _lastState = state;

        if (onDynamicScreen || state == "error" || state == "shutdown") {
            _gotoDynamicScreen();
        }
    }

    // 3. Actualizar los valores dinámicos en la pantalla actualmente visible
    if (activeScr == ui_PANTALLA_EN_ESPERA) {
        _updateTempLabels(ui_HOTEND_TEMP1, ui_HOTEND_TEMP_ASIG1, _klipper.getHotendTemp(), _klipper.getHotendTarget());
        _updateTempLabels(ui_BED_TEMP1, ui_DEB_TEMP_ASIG1, _klipper.getBedTemp(), _klipper.getBedTarget());
    } else if (activeScr == ui_PANTALLA_IMPRIMIENDO) {
        _updateTempLabels(ui_HOTEND_TEMP, ui_HOTEND_TEMP_ASIG, _klipper.getHotendTemp(), _klipper.getHotendTarget());
        _updateTempLabels(ui_BED_TEMP, ui_DEB_TEMP_ASIG, _klipper.getBedTemp(), _klipper.getBedTarget());

        String fname = _klipper.getFilename();
        if (fname.length() > 0 && fname != _selectedGcodeFile) {
            _selectedGcodeFile = fname;
            _klipper.fetchGcodeMetadata(fname);
            thumbnailSet = false;
            if (ui_Image1) lv_img_set_src(ui_Image1, nullptr);
        }

        if (_klipper.hasMetadataUpdated()) {
            _klipper.clearMetadataUpdated();
            thumbnailSet = false;
        }

        if (!thumbnailSet && ui_Image1 && fname.length() > 0 && fname == _selectedGcodeFile) {
            uint8_t* rawPng = _klipper.getSelGcodeThumbnailPNG();
            size_t size = _klipper.getSelGcodeThumbnailPNGSize();
            if (rawPng != nullptr && size > 0) {
                static lv_img_dsc_t printing_thumbnail_dsc;
                printing_thumbnail_dsc.header.always_zero = 0;
                printing_thumbnail_dsc.header.w = 100;
                printing_thumbnail_dsc.header.h = 100;
                printing_thumbnail_dsc.header.cf = LV_IMG_CF_RAW_ALPHA;
                printing_thumbnail_dsc.data_size = size;
                printing_thumbnail_dsc.data = rawPng;
                
                lv_img_set_src(ui_Image1, &printing_thumbnail_dsc);
                thumbnailSet = true;
                Serial.printf("[UI] Printing thumbnail assigned (%d bytes)\n", (int)size);
            }
        }

        if (ui_nombre_impresion) {
            String displayName = fname;
            if (displayName.endsWith(".gcode")) displayName = displayName.substring(0, displayName.length() - 6);
            else if (displayName.endsWith(".GCODE")) displayName = displayName.substring(0, displayName.length() - 6);
            else if (displayName.endsWith(".gco")) displayName = displayName.substring(0, displayName.length() - 4);
            else if (displayName.endsWith(".GCO")) displayName = displayName.substring(0, displayName.length() - 4);
            lv_label_set_text(ui_nombre_impresion, displayName.length() > 0 ? displayName.c_str() : "Ninguno");
        }
        if (ui_procentaje_impresion) {
            lv_label_set_text_fmt(ui_procentaje_impresion, "%d%%", (int)_klipper.getProgress());
        }
        if (ui_TIEMPO_RESTANTE_NUMERO) {
            uint32_t rem = _klipper.getTimeRemaining();
            lv_label_set_text_fmt(ui_TIEMPO_RESTANTE_NUMERO, "%02u:%02u H", rem / 3600, (rem % 3600) / 60);
        }
    } else if (activeScr == ui_PANTALLA_PAUSA) {
        _updateTempLabels(ui_HOTEND_TEMP2, ui_HOTEND_TEMP_ASIG2, _klipper.getHotendTemp(), _klipper.getHotendTarget());
        _updateTempLabels(ui_BED_TEMP2, ui_DEB_TEMP_ASIG2, _klipper.getBedTemp(), _klipper.getBedTarget());

        String fname = _klipper.getFilename();
        if (fname.length() > 0 && fname != _selectedGcodeFile) {
            _selectedGcodeFile = fname;
            _klipper.fetchGcodeMetadata(fname);
            thumbnailSet = false;
            if (ui_Image29) lv_img_set_src(ui_Image29, nullptr);
        }

        if (_klipper.hasMetadataUpdated()) {
            _klipper.clearMetadataUpdated();
            thumbnailSet = false;
        }

        if (!thumbnailSet && ui_Image29 && fname.length() > 0 && fname == _selectedGcodeFile) {
            uint8_t* rawPng = _klipper.getSelGcodeThumbnailPNG();
            size_t size = _klipper.getSelGcodeThumbnailPNGSize();
            if (rawPng != nullptr && size > 0) {
                static lv_img_dsc_t pause_thumbnail_dsc;
                pause_thumbnail_dsc.header.always_zero = 0;
                pause_thumbnail_dsc.header.w = 100;
                pause_thumbnail_dsc.header.h = 100;
                pause_thumbnail_dsc.header.cf = LV_IMG_CF_RAW_ALPHA;
                pause_thumbnail_dsc.data_size = size;
                pause_thumbnail_dsc.data = rawPng;
                
                lv_img_set_src(ui_Image29, &pause_thumbnail_dsc);
                thumbnailSet = true;
                Serial.printf("[UI] Pause thumbnail assigned (%d bytes)\n", (int)size);
            }
        }

        if (ui_nombre_impresion1) {
            String displayName = fname;
            if (displayName.endsWith(".gcode")) displayName = displayName.substring(0, displayName.length() - 6);
            else if (displayName.endsWith(".GCODE")) displayName = displayName.substring(0, displayName.length() - 6);
            else if (displayName.endsWith(".gco")) displayName = displayName.substring(0, displayName.length() - 4);
            else if (displayName.endsWith(".GCO")) displayName = displayName.substring(0, displayName.length() - 4);
            lv_label_set_text(ui_nombre_impresion1, displayName.length() > 0 ? displayName.c_str() : "Ninguno");
        }
        if (ui_procentaje_impresion1) {
            lv_label_set_text_fmt(ui_procentaje_impresion1, "%d%%", (int)_klipper.getProgress());
        }
        if (ui_TIEMPO_RESTANTE_NUMERO1) {
            uint32_t rem = _klipper.getTimeRemaining();
            lv_label_set_text_fmt(ui_TIEMPO_RESTANTE_NUMERO1, "%02u:%02u H", rem / 3600, (rem % 3600) / 60);
        }
    } else if (activeScr == ui_PANTALLA_ERROR) {
        if (ui_INFORMACION_DEL_ERROR) {
            String errStr = _klipper.getErrorMessage();
            lv_label_set_text(ui_INFORMACION_DEL_ERROR, errStr.length() > 0 ? errStr.c_str() : "Error de conexion Klipper/MCU");
        }
    } else if (activeScr == ui_PANTALLA_OTROS) {
        // Actualizar datos de Exclude Object cada 5 segundos mientras esté visible
        static uint32_t lastExcludeFetch = 0;
        if (now - lastExcludeFetch >= 5000) {
            lastExcludeFetch = now;
            _klipper.fetchExcludeObjects();
        }

        // Si se han actualizado los objetos excluidos, refrescar la vista
        if (_klipper.hasExcludeObjectsUpdated()) {
            _klipper.clearExcludeObjectsUpdated();
            _refreshExcludeObjectsList();
            _drawExcludeCanvas();
        }
    }
}

// Callbacks de navegación
void KlipperScreen::_onPrinterIconClick(lv_event_t* e) {
    if (lv_event_get_code(e) == LV_EVENT_CLICKED && s_instance) { PREVENT_DRAG_CLICK();
        s_instance->_gotoDynamicScreen();
    }
}

void KlipperScreen::_onBackToInicioClick(lv_event_t* e) {
    if (lv_event_get_code(e) == LV_EVENT_CLICKED && s_instance) { PREVENT_DRAG_CLICK();
        s_instance->_gotoDynamicScreen();
    }
}

void KlipperScreen::_onBackToDynamicClick(lv_event_t* e) {
    if (lv_event_get_code(e) == LV_EVENT_CLICKED && s_instance) { PREVENT_DRAG_CLICK();
        s_instance->_gotoDynamicScreen();
    }
}

void KlipperScreen::_onGoToSettingsClick(lv_event_t* e) {
    if (lv_event_get_code(e) == LV_EVENT_CLICKED && s_instance) { PREVENT_DRAG_CLICK();
        s_instance->_settingsPrevScreen = lv_scr_act();
        _ui_screen_change(&ui_PANTALLA_AJUSTES, LV_SCR_LOAD_ANIM_MOVE_LEFT, 150, 0, &ui_PANTALLA_AJUSTES_screen_init);
    }
}

void KlipperScreen::_onGoToCalibrateClick(lv_event_t* e) {
    if (lv_event_get_code(e) == LV_EVENT_CLICKED && s_instance) { PREVENT_DRAG_CLICK();
        _ui_screen_change(&ui_PANTALLA_TOOLHEAD, LV_SCR_LOAD_ANIM_MOVE_LEFT, 150, 0, &ui_PANTALLA_TOOLHEAD_screen_init);
    }
}

void KlipperScreen::_onGoToGcodesClick(lv_event_t* e) {
    if (lv_event_get_code(e) == LV_EVENT_CLICKED && s_instance) { PREVENT_DRAG_CLICK();
        _ui_screen_change(&ui_PANTALLA_G_CODES, LV_SCR_LOAD_ANIM_MOVE_LEFT, 150, 0, &ui_PANTALLA_G_CODES_screen_init);
    }
}

void KlipperScreen::_onGcodesScreenLoaded(lv_event_t* e) {
    if (s_instance) {
        s_instance->_klipper.fetchGcodeFiles();
        s_instance->_refreshGcodeFilesList();
    }
}

void KlipperScreen::_onGoToMacrosClick(lv_event_t* e) {
    if (lv_event_get_code(e) == LV_EVENT_CLICKED && s_instance) { PREVENT_DRAG_CLICK();
        _ui_screen_change(&ui_PANTALLA_MACROS, LV_SCR_LOAD_ANIM_MOVE_LEFT, 150, 0, &ui_PANTALLA_MACROS_screen_init);
        if (ui_Roller1) {
            lv_roller_set_options(ui_Roller1, "Cargando macros...", LV_ROLLER_MODE_NORMAL);
        }
        s_instance->_klipper.fetchKlipperMacros();
    }
}

void KlipperScreen::_onBackToGcodesClick(lv_event_t* e) {
    if (lv_event_get_code(e) == LV_EVENT_CLICKED && s_instance) { PREVENT_DRAG_CLICK();
        _ui_screen_change(&ui_PANTALLA_G_CODES, LV_SCR_LOAD_ANIM_MOVE_RIGHT, 150, 0, &ui_PANTALLA_G_CODES_screen_init);
    }
}

void KlipperScreen::_onShowPrintDetailsClick(lv_event_t* e) {
    if (lv_event_get_code(e) == LV_EVENT_CLICKED && s_instance) { PREVENT_DRAG_CLICK();
        s_instance->_detallesPrevScreen = lv_scr_act();
        
        String fname = s_instance->_klipper.getFilename();
        if (fname.length() == 0) {
            fname = s_instance->_selectedGcodeFile;
        }
        
        s_instance->_selectedGcodeFile = fname;
        Serial.printf("[UI] Mostrar detalles del archivo imprimiendo: %s\n", fname.c_str());

        s_instance->_klipper.fetchGcodeMetadata(fname);

        _ui_screen_change(&ui_PANTALLA_DETALLES_IMPRESION, LV_SCR_LOAD_ANIM_MOVE_LEFT, 150, 0, &ui_PANTALLA_DETALLES_IMPRESION_screen_init);

        if (ui_DETALLES_LABEL_NOMBRE) {
            String displayName = fname;
            if (displayName.endsWith(".gcode")) displayName = displayName.substring(0, displayName.length() - 6);
            else if (displayName.endsWith(".GCODE")) displayName = displayName.substring(0, displayName.length() - 6);
            else if (displayName.endsWith(".gco")) displayName = displayName.substring(0, displayName.length() - 4);
            else if (displayName.endsWith(".GCO")) displayName = displayName.substring(0, displayName.length() - 4);
            
            lv_label_set_text(ui_DETALLES_LABEL_NOMBRE, displayName.c_str());
            lv_label_set_long_mode(ui_DETALLES_LABEL_NOMBRE, LV_LABEL_LONG_DOT);
        }
        if (ui_DETALLES_LABEL_TIEMPO) {
            lv_label_set_text(ui_DETALLES_LABEL_TIEMPO, "Cargando tiempo...");
        }
        if (ui_DETALLES_LABEL_FILAMENTO) {
            lv_label_set_text(ui_DETALLES_LABEL_FILAMENTO, "Cargando filamento...");
        }
        if (ui_DETALLES_CONTAINER_COLORES) {
            lv_obj_clean(ui_DETALLES_CONTAINER_COLORES);
        }
        if (ui_DETALLES_THUMBNAIL_IMG) {
            lv_img_set_src(ui_DETALLES_THUMBNAIL_IMG, nullptr);
            lv_obj_set_style_bg_color(ui_DETALLES_THUMBNAIL_IMG, lv_color_hex(0x1F202E), LV_PART_MAIN);
        }
    }
}

void KlipperScreen::_onBackFromPrintDetailsClick(lv_event_t* e) {
    if (lv_event_get_code(e) == LV_EVENT_CLICKED && s_instance) { PREVENT_DRAG_CLICK();
        lv_obj_t* prev = s_instance->_detallesPrevScreen;
        if (prev) {
            void (*initFunc)(void) = nullptr;
            if (prev == ui_PANTALLA_IMPRIMIENDO) initFunc = &ui_PANTALLA_IMPRIMIENDO_screen_init;
            else if (prev == ui_PANTALLA_PAUSA) initFunc = &ui_PANTALLA_PAUSA_screen_init;
            
            if (initFunc) {
                _ui_screen_change(&prev, LV_SCR_LOAD_ANIM_MOVE_RIGHT, 150, 0, initFunc);
            }
        }
    }
}

void KlipperScreen::_onEmergStopClick(lv_event_t* e) {
    if (lv_event_get_code(e) == LV_EVENT_CLICKED && s_instance) { PREVENT_DRAG_CLICK();
        s_instance->_klipper.emergencyStop();
        
        lv_obj_t* panel = (lv_obj_t*)lv_event_get_user_data(e);
        if (panel) {
            if (lv_obj_get_parent(panel) == ui_PANTALLA_EN_ESPERA && panel != ui_MENSAJE_CONFIRMAR_EMERGENCIA4 && panel != ui_MENSAJE_CONFIRMAR_EMERGENCIA && panel != ui_MENSAJE_CONFIRMAR_EMERGENCIA2) {
                lv_obj_del(panel);
            } else {
                lv_obj_add_flag(panel, LV_OBJ_FLAG_HIDDEN);
            }
        }
    }
}

// Callbacks de Control de Impresión (Pausa / Cancelar / Extruir / Retraer)
void KlipperScreen::_onPausePrintClick(lv_event_t* e) {
    if (lv_event_get_code(e) == LV_EVENT_CLICKED && s_instance) { PREVENT_DRAG_CLICK();
        s_instance->_klipper.sendGCode("PAUSE");
    }
}

void KlipperScreen::_onResumePrintClick(lv_event_t* e) {
    if (lv_event_get_code(e) == LV_EVENT_CLICKED && s_instance) { PREVENT_DRAG_CLICK();
        s_instance->_klipper.sendGCode("RESUME");
    }
}

void KlipperScreen::_onCancelPrintClick(lv_event_t* e) {
    if (lv_event_get_code(e) == LV_EVENT_CLICKED && s_instance) { PREVENT_DRAG_CLICK();
        s_instance->_klipper.sendGCode("CANCEL_PRINT");
        
        lv_obj_t* panel = (lv_obj_t*)lv_event_get_user_data(e);
        if (panel) {
            lv_obj_add_flag(panel, LV_OBJ_FLAG_HIDDEN);
        }
    }
}

void KlipperScreen::_onRetractClick(lv_event_t* e) {
    if (lv_event_get_code(e) == LV_EVENT_CLICKED && s_instance) { PREVENT_DRAG_CLICK();
        s_instance->_klipper.sendGCode("G91");
        s_instance->_klipper.sendGCode("G1 E-10 F300");
        s_instance->_klipper.sendGCode("G90");
    }
}

void KlipperScreen::_onExtrudeClick(lv_event_t* e) {
    if (lv_event_get_code(e) == LV_EVENT_CLICKED && s_instance) { PREVENT_DRAG_CLICK();
        s_instance->_klipper.sendGCode("G91");
        s_instance->_klipper.sendGCode("G1 E10 F300");
        s_instance->_klipper.sendGCode("G90");
    }
}

// Movimiento de ejes
void KlipperScreen::_onMoveXNeg(lv_event_t* e) {
    if (lv_event_get_code(e) == LV_EVENT_CLICKED && s_instance) { PREVENT_DRAG_CLICK();
        float val = s_instance->_getDistanceVal();
        s_instance->_klipper.sendGCode("G91");
        s_instance->_klipper.sendGCode("G1 X-" + String(val) + " F3000");
        s_instance->_klipper.sendGCode("G90");
    }
}

void KlipperScreen::_onMoveXPlus(lv_event_t* e) {
    if (lv_event_get_code(e) == LV_EVENT_CLICKED && s_instance) { PREVENT_DRAG_CLICK();
        float val = s_instance->_getDistanceVal();
        s_instance->_klipper.sendGCode("G91");
        s_instance->_klipper.sendGCode("G1 X" + String(val) + " F3000");
        s_instance->_klipper.sendGCode("G90");
    }
}

void KlipperScreen::_onMoveYNeg(lv_event_t* e) {
    if (lv_event_get_code(e) == LV_EVENT_CLICKED && s_instance) { PREVENT_DRAG_CLICK();
        float val = s_instance->_getDistanceVal();
        s_instance->_klipper.sendGCode("G91");
        s_instance->_klipper.sendGCode("G1 Y-" + String(val) + " F3000");
        s_instance->_klipper.sendGCode("G90");
    }
}

void KlipperScreen::_onMoveYPlus(lv_event_t* e) {
    if (lv_event_get_code(e) == LV_EVENT_CLICKED && s_instance) { PREVENT_DRAG_CLICK();
        float val = s_instance->_getDistanceVal();
        s_instance->_klipper.sendGCode("G91");
        s_instance->_klipper.sendGCode("G1 Y" + String(val) + " F3000");
        s_instance->_klipper.sendGCode("G90");
    }
}

void KlipperScreen::_onMoveZNeg(lv_event_t* e) {
    if (lv_event_get_code(e) == LV_EVENT_CLICKED && s_instance) { PREVENT_DRAG_CLICK();
        float val = s_instance->_getDistanceVal();
        s_instance->_klipper.sendGCode("G91");
        s_instance->_klipper.sendGCode("G1 Z-" + String(val) + " F600");
        s_instance->_klipper.sendGCode("G90");
    }
}

void KlipperScreen::_onMoveZPlus(lv_event_t* e) {
    if (lv_event_get_code(e) == LV_EVENT_CLICKED && s_instance) { PREVENT_DRAG_CLICK();
        float val = s_instance->_getDistanceVal();
        s_instance->_klipper.sendGCode("G91");
        s_instance->_klipper.sendGCode("G1 Z" + String(val) + " F600");
        s_instance->_klipper.sendGCode("G90");
    }
}

void KlipperScreen::_onHomeXY(lv_event_t* e) {
    if (lv_event_get_code(e) == LV_EVENT_CLICKED && s_instance) { PREVENT_DRAG_CLICK();
        s_instance->_klipper.sendGCode("G28 X Y");
    }
}

void KlipperScreen::_onHomeZ(lv_event_t* e) {
    if (lv_event_get_code(e) == LV_EVENT_CLICKED && s_instance) { PREVENT_DRAG_CLICK();
        s_instance->_klipper.sendGCode("G28 Z");
    }
}

void KlipperScreen::_onHomeAll(lv_event_t* e) {
    if (lv_event_get_code(e) == LV_EVENT_CLICKED && s_instance) { PREVENT_DRAG_CLICK();
        s_instance->_klipper.sendGCode("G28");
    }
}

void KlipperScreen::_onMotorsOffClick(lv_event_t* e) {
    if (lv_event_get_code(e) == LV_EVENT_CLICKED && s_instance) { PREVENT_DRAG_CLICK();
        s_instance->_klipper.sendGCode("M84");
    }
}

// Temperatura
void KlipperScreen::_onCoolDownClick(lv_event_t* e) {
    if (lv_event_get_code(e) == LV_EVENT_CLICKED && s_instance) { PREVENT_DRAG_CLICK();
        s_instance->_klipper.sendGCode("M140 S0");
        s_instance->_klipper.sendGCode("M104 S0");
        if (ui_Roller2) lv_roller_set_selected(ui_Roller2, 0, LV_ANIM_ON);
        if (ui_Roller3) lv_roller_set_selected(ui_Roller3, 0, LV_ANIM_ON);
    }
}

void KlipperScreen::_onPresetChange(lv_event_t* e) {
    if (lv_event_get_code(e) == LV_EVENT_VALUE_CHANGED && s_instance && ui_Dropdown1) {
        uint16_t sel = lv_dropdown_get_selected(ui_Dropdown1);
        if (sel == 0) { // PLA
            s_instance->_klipper.sendGCode("M140 S60");
            s_instance->_klipper.sendGCode("M104 S200");
        } else if (sel == 1) { // PETG
            s_instance->_klipper.sendGCode("M140 S80");
            s_instance->_klipper.sendGCode("M104 S240");
        } else if (sel == 2) { // ABS
            s_instance->_klipper.sendGCode("M140 S100");
            s_instance->_klipper.sendGCode("M104 S255");
        } else if (sel == 3) { // TPU
            s_instance->_klipper.sendGCode("M140 S50");
            s_instance->_klipper.sendGCode("M104 S220");
        }
    }
}

void KlipperScreen::_onBedRollerChange(lv_event_t* e) {
    if (lv_event_get_code(e) == LV_EVENT_VALUE_CHANGED && s_instance && ui_Roller2) {
        char buf[32];
        lv_roller_get_selected_str(ui_Roller2, buf, sizeof(buf));
        s_instance->_klipper.sendGCode("M140 S" + String(buf));
    }
}

void KlipperScreen::_onHotendRollerChange(lv_event_t* e) {
    if (lv_event_get_code(e) == LV_EVENT_VALUE_CHANGED && s_instance && ui_Roller3) {
        char buf[32];
        lv_roller_get_selected_str(ui_Roller3, buf, sizeof(buf));
        s_instance->_klipper.sendGCode("M104 S" + String(buf));
    }
}

// Ejecución de archivos y macros
void KlipperScreen::_onGcodeFileRowClick(lv_event_t* e) {
    if (lv_event_get_code(e) == LV_EVENT_CLICKED && s_instance) { PREVENT_DRAG_CLICK();
        lv_obj_t* row = lv_event_get_target(e);
        int idx = (int)(uintptr_t)row->user_data;
        String fname = s_instance->_klipper.getGcodeFile(idx);

        s_instance->_selectedGcodeFile = fname;
        Serial.printf("[UI] G-code seleccionado para imprimir: %s\n", fname.c_str());

        // Iniciar descarga de metadatos
        s_instance->_klipper.fetchGcodeMetadata(fname);

        // Ir a confirmación
        _ui_screen_change(&ui_PANTALLA_CONFIRMACION_G_CODES, LV_SCR_LOAD_ANIM_MOVE_LEFT, 150, 0, &ui_PANTALLA_CONFIRMACION_G_CODES_screen_init);

        // Cargar marcadores de carga iniciales
        if (ui_GCODE_LABEL_NOMBRE) {
            String displayName = fname;
            if (displayName.endsWith(".gcode")) {
                displayName = displayName.substring(0, displayName.length() - 6);
            } else if (displayName.endsWith(".GCODE")) {
                displayName = displayName.substring(0, displayName.length() - 6);
            } else if (displayName.endsWith(".gco")) {
                displayName = displayName.substring(0, displayName.length() - 4);
            } else if (displayName.endsWith(".GCO")) {
                displayName = displayName.substring(0, displayName.length() - 4);
            }
            lv_label_set_text(ui_GCODE_LABEL_NOMBRE, displayName.c_str());
        }
        if (ui_GCODE_LABEL_TIEMPO) {
            lv_label_set_text(ui_GCODE_LABEL_TIEMPO, "Cargando tiempo...");
        }
        if (ui_GCODE_LABEL_FILAMENTO) {
            lv_label_set_text(ui_GCODE_LABEL_FILAMENTO, "Cargando filamento...");
        }
        if (ui_GCODE_CONTAINER_COLORES) {
            lv_obj_clean(ui_GCODE_CONTAINER_COLORES);
        }
        if (ui_GCODE_THUMBNAIL_IMG) {
            lv_img_set_src(ui_GCODE_THUMBNAIL_IMG, nullptr);
            // Dibujar fondo de carga
            lv_obj_set_style_bg_color(ui_GCODE_THUMBNAIL_IMG, lv_color_hex(0x1F202E), LV_PART_MAIN);
        }
    }
}

void KlipperScreen::_onPrintGcodeConfirmClick(lv_event_t* e) {
    if (lv_event_get_code(e) == LV_EVENT_CLICKED && s_instance) { PREVENT_DRAG_CLICK();
        String fname = s_instance->_selectedGcodeFile;
        if (fname.length() > 0) {
            s_instance->_klipper.sendGCode("SDCARD_PRINT_FILE FILENAME=\"" + fname + "\"");
            Serial.printf("[UI] Iniciando impresión de: %s\n", fname.c_str());
        }
        _ui_screen_change(&ui_PANTALLA_IMPRIMIENDO, LV_SCR_LOAD_ANIM_FADE_ON, 150, 0, &ui_PANTALLA_IMPRIMIENDO_screen_init);
    }
}

static lv_obj_t* s_keyboard = nullptr;

void KlipperScreen::_refreshMacrosRoller() {
    if (!ui_Roller1) return;

    int count = _klipper.getMacrosCount();

    String options = "";
    for (int i = 0; i < count; i++) {
        if (i > 0) options += "\n";
        options += _klipper.getMacroName(i);
    }

    if (options.length() == 0) {
        options = "Ninguna";
    }

    lv_roller_set_options(ui_Roller1, options.c_str(), LV_ROLLER_MODE_NORMAL);
}

void KlipperScreen::_onMandarMacroClick(lv_event_t* e) {
    if (lv_event_get_code(e) == LV_EVENT_CLICKED && s_instance && ui_Roller1) {
        char macroName[64] = {0};
        lv_roller_get_selected_str(ui_Roller1, macroName, sizeof(macroName));
        if (strlen(macroName) > 0 && strcmp(macroName, "Ninguna") != 0) {
            s_instance->_klipper.sendGCode(macroName);
            Serial.printf("[UI] Mandando Macro: %s\n", macroName);
        }
        s_instance->_gotoDynamicScreen();
    }
}

void KlipperScreen::_onGoToOtrosClick(lv_event_t* e) {
    if (lv_event_get_code(e) == LV_EVENT_CLICKED && s_instance) { PREVENT_DRAG_CLICK();
        _ui_screen_change(&ui_PANTALLA_OTROS, LV_SCR_LOAD_ANIM_MOVE_LEFT, 150, 0, &ui_PANTALLA_OTROS_screen_init);
    }
}

// Ajustes
void KlipperScreen::_onBrightnessSliderChange(lv_event_t* e) {
    lv_event_code_t code = lv_event_get_code(e);
    if (s_instance && ui_SLIDER_BRILLO) {
        if (code == LV_EVENT_VALUE_CHANGED) {
            int val = lv_slider_get_value(ui_SLIDER_BRILLO);
            if (val < 5) {
                val = 5;
                lv_slider_set_value(ui_SLIDER_BRILLO, val, LV_ANIM_OFF);
            }
            if (DisplayManager::s_instance) {
                DisplayManager::s_instance->setBrightness(val);
            }
        } else if (code == LV_EVENT_RELEASED || code == LV_EVENT_PRESS_LOST) {
            int val = lv_slider_get_value(ui_SLIDER_BRILLO);
            if (val < 5) val = 5;
            Preferences prefs;
            prefs.begin("klipper-pref", false);
            prefs.putInt("brightness", val);
            prefs.end();
            Serial.printf("[UI] Brillo guardado en Preferences: %d%%\n", val);
        }
    }
}

void KlipperScreen::_onTimeoutRollerChange(lv_event_t* e) {
    if (lv_event_get_code(e) == LV_EVENT_VALUE_CHANGED && s_instance && ui_ROLLER_DE_ESPERA_PARA_APAGAR_PWM) {
        uint16_t sel = lv_roller_get_selected(ui_ROLLER_DE_ESPERA_PARA_APAGAR_PWM);
        uint32_t timeoutMs = 60000;
        if (sel == 0) timeoutMs = 60000;       // 1 MIN
        else if (sel == 1) timeoutMs = 300000; // 5 MIN
        else if (sel == 2) timeoutMs = 600000; // 10 MIN

        if (DisplayManager::s_instance) {
            DisplayManager::s_instance->setTimeoutMs(timeoutMs);
            Serial.printf("[UI] Nuevo tiempo de apagado configurado: %d ms\n", timeoutMs);
        }

        // Guardar en Preferences
        Preferences prefs;
        prefs.begin("klipper-pref", false);
        prefs.putUInt("timeout_ms", timeoutMs);
        prefs.end();
        Serial.printf("[UI] Tiempo de apagado guardado en Preferences: %d ms\n", timeoutMs);
    }
}

void KlipperScreen::_onBackFromSettingsClick(lv_event_t* e) {
    if (lv_event_get_code(e) == LV_EVENT_CLICKED && s_instance) { PREVENT_DRAG_CLICK();
        lv_obj_t* prev = s_instance->_settingsPrevScreen;
        if (prev) {
            void (*initFunc)(void) = nullptr;
            if (prev == ui_PANTALLA_EN_ESPERA) initFunc = &ui_PANTALLA_EN_ESPERA_screen_init;
            else if (prev == ui_PANTALLA_IMPRIMIENDO) initFunc = &ui_PANTALLA_IMPRIMIENDO_screen_init;
            else if (prev == ui_PANTALLA_PAUSA) initFunc = &ui_PANTALLA_PAUSA_screen_init;
            else if (prev == ui_PANTALLA_ERROR) initFunc = &ui_PANTALLA_ERROR_screen_init;
            else if (prev == ui_PANTALLA_TOOLHEAD) initFunc = &ui_PANTALLA_TOOLHEAD_screen_init;
            else if (prev == ui_PANTALLA_G_CODES) initFunc = &ui_PANTALLA_G_CODES_screen_init;
            else if (prev == ui_PANTALLA_MACROS) initFunc = &ui_PANTALLA_MACROS_screen_init;
            else if (prev == ui_PANTALLA_OTROS) initFunc = &ui_PANTALLA_OTROS_screen_init;

            if (initFunc) {
                _ui_screen_change(&prev, LV_SCR_LOAD_ANIM_MOVE_RIGHT, 150, 0, initFunc);
                return;
            }
        }
        s_instance->_gotoDynamicScreen();
    }
}

// Error
void KlipperScreen::_onFirmwareRestartClick(lv_event_t* e) {
    if (lv_event_get_code(e) == LV_EVENT_CLICKED && s_instance) { PREVENT_DRAG_CLICK();
        s_instance->_klipper.sendGCode("FIRMWARE_RESTART");
    }
}

void KlipperScreen::_onShowEmergencyConfirmClick(lv_event_t* e) {
    if (lv_event_get_code(e) == LV_EVENT_CLICKED) {
        lv_obj_t* panel = (lv_obj_t*)lv_event_get_user_data(e);
        if (panel) {
            lv_obj_clear_flag(panel, LV_OBJ_FLAG_HIDDEN);
        }
    }
}

void KlipperScreen::_onHideEmergencyConfirmClick(lv_event_t* e) {
    if (lv_event_get_code(e) == LV_EVENT_CLICKED) {
        lv_obj_t* panel = (lv_obj_t*)lv_event_get_user_data(e);
        if (panel) {
            lv_obj_add_flag(panel, LV_OBJ_FLAG_HIDDEN);
        }
    }
}

void KlipperScreen::_onShowCancelPrintConfirmClick(lv_event_t* e) {
    if (lv_event_get_code(e) == LV_EVENT_CLICKED) {
        lv_obj_t* panel = (lv_obj_t*)lv_event_get_user_data(e);
        if (panel) {
            lv_obj_clear_flag(panel, LV_OBJ_FLAG_HIDDEN);
        }
    }
}

void KlipperScreen::_onHideCancelPrintConfirmClick(lv_event_t* e) {
    if (lv_event_get_code(e) == LV_EVENT_CLICKED) {
        lv_obj_t* panel = (lv_obj_t*)lv_event_get_user_data(e);
        if (panel) {
            lv_obj_add_flag(panel, LV_OBJ_FLAG_HIDDEN);
        }
    }
}

void KlipperScreen::_onNotificationsSwitchChange(lv_event_t* e) {
    if (lv_event_get_code(e) == LV_EVENT_VALUE_CHANGED && ui_Switch1 && s_instance) {
        bool enabled = lv_obj_has_state(ui_Switch1, LV_STATE_CHECKED);
        s_instance->_notificationsSoundsEnabled = enabled;
        Preferences prefs;
        prefs.begin("klipper-pref", false);
        prefs.putBool("notif_enabled", enabled);
        prefs.end();
        Serial.printf("[UI] Notificaciones toggled: %s\n", enabled ? "ENABLED" : "DISABLED");
    }
}


void KlipperScreen::_onIndevFeedback(struct _lv_indev_drv_t* drv, uint8_t event) {
    if (event == LV_EVENT_CLICKED && s_instance && s_instance->_audio && s_instance->_interfaceSoundsEnabled) {
        s_instance->_audio->playClickSuave();
    }
}

// =============================================================================
// IMPLEMENTACIÓN EXCLUDE OBJECT (PANTALLA OTROS)
// =============================================================================

static int s_selectedExcludeIndex = -1;

void KlipperScreen::_refreshExcludeObjectsList() {
    if (!ui_EXCLUDE_LIST_OBJETOS) return;

    lv_obj_clean(ui_EXCLUDE_LIST_OBJETOS);
    int count = _klipper.getExcludeObjectsCount();

    for (int i = 0; i < count; i++) {
        String name = _klipper.getExcludeObjectName(i);
        bool excluded = _klipper.isExcludeObjectCancelled(i);
        bool active = _klipper.isExcludeObjectActive(i);

        // Fila contenedor del objeto
        lv_obj_t* btn = lv_btn_create(ui_EXCLUDE_LIST_OBJETOS);
        lv_obj_set_width(btn, 92);
        lv_obj_set_height(btn, 26);
        lv_obj_clear_flag(btn, LV_OBJ_FLAG_SCROLLABLE);

        // Estilos según estado
        lv_obj_set_style_bg_opa(btn, 255, 0);
        lv_obj_set_style_radius(btn, 6, 0);
        lv_obj_set_style_pad_all(btn, 0, 0);
        lv_obj_set_style_border_width(btn, 1, 0);

        if (excluded) {
            lv_obj_set_style_bg_color(btn, lv_color_hex(0x2A0F0F), 0); // Rojo opaco si está excluido
            lv_obj_set_style_border_color(btn, lv_color_hex(0xD50000), 0);
        } else if (active) {
            lv_obj_set_style_bg_color(btn, lv_color_hex(0x0F2A14), 0); // Verde si está imprimiéndose actualmente
            lv_obj_set_style_border_color(btn, lv_color_hex(0x00A846), 0);
        } else if (i == s_selectedExcludeIndex) {
            lv_obj_set_style_bg_color(btn, lv_color_hex(0x1C222F), 0); // Azul si está seleccionado
            lv_obj_set_style_border_color(btn, lv_color_hex(0xFF6D00), 0); // Borde naranja al presionar
        } else {
            lv_obj_set_style_bg_color(btn, lv_color_hex(0x1C222F), 0); // Color base
            lv_obj_set_style_border_color(btn, lv_color_hex(0x2D384E), 0);
        }

        // Etiqueta de texto corta (recortada si es larga)
        lv_obj_t* label = lv_label_create(btn);
        lv_obj_set_width(label, 84);
        lv_obj_set_align(label, LV_ALIGN_CENTER);
        lv_label_set_long_mode(label, LV_LABEL_LONG_DOT);
        lv_label_set_text(label, name.c_str());
        lv_obj_set_style_text_font(label, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(label, lv_color_hex(0xFFFFFF), 0);

        btn->user_data = (void*)(uintptr_t)i;
        lv_obj_add_event_cb(btn, _onExcludeObjectRowClick, LV_EVENT_CLICKED, nullptr);
    }
}

void KlipperScreen::_drawExcludeCanvas() {
    if (!ui_EXCLUDE_PANEL_VISTA) return;

    // Dado que dibujar un Canvas poligonal dinámico en ESP32 requiere reservar un buffer
    // de color grande en RAM (166x172x2 = 57 KB), utilizaremos un enfoque alternativo muy eficiente:
    // Creamos y posicionamos botones/paneles de LVGL dinámicos en el contenedor de vista para representar
    // de forma proporcional la posición de los objetos en la cama de la impresora (220x220 mm).
    
    // Primero, limpiamos la vista previa pero conservamos la etiqueta central
    // Para ello borramos todos los hijos que no sean la etiqueta central.
    uint32_t childCount = lv_obj_get_child_cnt(ui_EXCLUDE_PANEL_VISTA);
    for (int i = (int)childCount - 1; i >= 0; i--) {
        lv_obj_t* child = lv_obj_get_child(ui_EXCLUDE_PANEL_VISTA, i);
        // Si no es un label, lo eliminamos
        if (lv_obj_get_class(child) != &lv_label_class) {
            lv_obj_del(child);
        }
    }

    int count = _klipper.getExcludeObjectsCount();
    
    // El panel de la cama es 166x172 px con borde de 1px y sin padding.
    // Área útil interna: 164 x 170 px.
    // Cama física asumida: 220x220 mm.
    // Nota: el origen físico (0,0) es la esquina inferior-izquierda de la cama.
    //       En pantalla, Y=0 es arriba → invertimos Y.
    const float bedW = 220.0f;
    const float bedH = 220.0f;
    const float panelW = 164.0f; // ancho interno sin bordes
    const float panelH = 170.0f; // alto interno sin bordes

    for (int i = 0; i < count; i++) {
        float cx = 0, cy = 0;
        _klipper.getExcludeObjectCenter(i, cx, cy);

        float minX = 0, maxX = 0, minY = 0, maxY = 0;
        bool hasBox = _klipper.getExcludeObjectBoundingBox(i, minX, maxX, minY, maxY);

        // Si el centro es 0,0, calcular promediando los extremos del bounding box
        if (cx == 0 && cy == 0 && hasBox) {
            cx = (minX + maxX) / 2.0f;
            cy = (minY + maxY) / 2.0f;
        }

        // Si sigue siendo 0,0 no lo dibujamos
        if (cx <= 0 && cy <= 0) continue;

        bool excluded = _klipper.isExcludeObjectCancelled(i);
        bool active = _klipper.isExcludeObjectActive(i);

        // Mapeo proporcional: física → pantalla
        // xPx: 0..bedW → 0..panelW
        // yPx: 0..bedH → panelH..0  (invertido porque Y física 0 = abajo)
        int xPx = (int)((cx / bedW) * panelW);
        int yPx = (int)(panelH - (cy / bedH) * panelH);

        int boxW = 16;
        int boxH = 16;
        if (hasBox) {
            float w_mm = maxX - minX;
            float h_mm = maxY - minY;
            boxW = (int)((w_mm / bedW) * panelW);
            boxH = (int)((h_mm / bedH) * panelH);
            
            Serial.printf("[DEBUG EXCLUDE] Obj %d (%s): minX=%.2f, maxX=%.2f, minY=%.2f, maxY=%.2f, w_mm=%.2f, h_mm=%.2f -> boxW=%d, boxH=%d\n",
                i, _klipper.getExcludeObjectName(i).c_str(), minX, maxX, minY, maxY, w_mm, h_mm, boxW, boxH);
            
            // Establecer un tamaño mínimo representativo (Opción A: 6px)
            if (boxW < 6) boxW = 6;
            if (boxH < 6) boxH = 6;
            
            // Establecer un tamaño máximo para no desbordar
            if (boxW > (int)panelW) boxW = (int)panelW;
            if (boxH > (int)panelH) boxH = (int)panelH;
        } else {
            Serial.printf("[DEBUG EXCLUDE] Obj %d (%s): (NO VALID BOUNDING BOX) -> boxW=%d, boxH=%d\n",
                i, _klipper.getExcludeObjectName(i).c_str(), boxW, boxH);
        }

        // Centrar la caja sobre la posición del objeto
        int xBox = xPx - boxW / 2;
        int yBox = yPx - boxH / 2;

        // Limitar para que no salga del área visible
        int max_xBox = (int)(panelW - boxW - 2);
        if (max_xBox < 2) max_xBox = 2;
        if (xBox < 2) xBox = 2;
        if (xBox > max_xBox) xBox = max_xBox;

        int max_yBox = (int)(panelH - boxH - 2);
        if (max_yBox < 2) max_yBox = 2;
        if (yBox < 2) yBox = 2;
        if (yBox > max_yBox) yBox = max_yBox;

        // Crear una pequeña "caja" representativa en la cama
        lv_obj_t* box = lv_obj_create(ui_EXCLUDE_PANEL_VISTA);
        lv_obj_remove_style_all(box);
        lv_obj_set_width(box, boxW);
        lv_obj_set_height(box, boxH);
        // Posicionar en coordenadas absolutas desde la esquina TOP-LEFT del panel
        lv_obj_set_align(box, LV_ALIGN_TOP_LEFT);
        lv_obj_set_x(box, xBox);
        lv_obj_set_y(box, yBox);

        // Colorear según estado
        if (excluded) {
            lv_obj_set_style_bg_color(box, lv_color_hex(0x2A0F0F), 0); // Rojo si está excluido
            lv_obj_set_style_border_color(box, lv_color_hex(0xD50000), 0);
        } else if (active) {
            lv_obj_set_style_bg_color(box, lv_color_hex(0x0F2A14), 0); // Verde si está activo
            lv_obj_set_style_border_color(box, lv_color_hex(0x00A846), 0);
        } else if (i == s_selectedExcludeIndex) {
            lv_obj_set_style_bg_color(box, lv_color_hex(0x1C222F), 0); // Azul si está seleccionado
            lv_obj_set_style_border_color(box, lv_color_hex(0xFF6D00), 0);
        } else {
            lv_obj_set_style_bg_color(box, lv_color_hex(0x1C222F), 0); // Gris base
            lv_obj_set_style_border_color(box, lv_color_hex(0x2D384E), 0);
        }

        lv_obj_set_style_bg_opa(box, 255, 0);
        lv_obj_set_style_radius(box, 4, 0);
        lv_obj_set_style_border_width(box, 1, 0);
        lv_obj_set_style_pad_all(box, 0, 0);

        // Número de índice dentro de la caja (solo si cabe para evitar desbordamiento)
        if (boxW >= 16 && boxH >= 16) {
            lv_obj_t* lblBox = lv_label_create(box);
            lv_obj_set_align(lblBox, LV_ALIGN_CENTER);
            String idxStr = String(i + 1);
            lv_label_set_text(lblBox, idxStr.c_str());
            lv_obj_set_style_text_color(lblBox, lv_color_hex(0xFFFFFF), 0);
            lv_obj_set_style_text_font(lblBox, &lv_font_montserrat_12, 0);
        }

        box->user_data = (void*)(uintptr_t)i;
        lv_obj_add_event_cb(box, _onExcludeObjectRowClick, LV_EVENT_CLICKED, nullptr);
    }
}

void KlipperScreen::_onExcludeObjectRowClick(lv_event_t* e) {
    if (lv_event_get_code(e) == LV_EVENT_CLICKED && s_instance) { PREVENT_DRAG_CLICK();
        lv_obj_t* target = lv_event_get_target(e);
        int idx = (int)(uintptr_t)target->user_data;
        s_selectedExcludeIndex = idx;
        Serial.printf("[UI] Exclude Object seleccionado: %s\n", s_instance->_klipper.getExcludeObjectName(idx).c_str());
        s_instance->_refreshExcludeObjectsList();
        s_instance->_drawExcludeCanvas();
    }
}

void KlipperScreen::_onExcludeCancelClick(lv_event_t* e) {
    if (lv_event_get_code(e) == LV_EVENT_CLICKED && s_instance) { PREVENT_DRAG_CLICK();
        if (s_selectedExcludeIndex != -1) {
            String name = s_instance->_klipper.getExcludeObjectName(s_selectedExcludeIndex);
            if (name.length() > 0 && !s_instance->_klipper.isExcludeObjectCancelled(s_selectedExcludeIndex)) {
                s_instance->_klipper.cancelObject(name);
                Serial.printf("[UI] Excluyendo objeto de la cama: %s\n", name.c_str());
                s_selectedExcludeIndex = -1; // Reset selección
                s_instance->_refreshExcludeObjectsList();
                s_instance->_drawExcludeCanvas();
            }
        }
    }
}

void KlipperScreen::_onOtrosScreenLoaded(lv_event_t* e) {
    if (s_instance) {
        s_selectedExcludeIndex = -1;
        s_instance->_klipper.fetchExcludeObjects();
        s_instance->_refreshExcludeObjectsList();
        s_instance->_drawExcludeCanvas();
    }
}

// Callback para gestos táctiles (deslizar a la derecha para regresar)
void KlipperScreen::_onScreenGesture(lv_event_t* e) {
    if (lv_event_get_code(e) == LV_EVENT_GESTURE && s_instance) {
        lv_dir_t dir = lv_indev_get_gesture_dir(lv_indev_get_act());
        if (dir == LV_DIR_RIGHT) { // Deslizamiento de izquierda a derecha
            Serial.println("[UI] Gesto de retroceso detectado. Navegando a pantalla dinámica...");
            s_instance->_gotoDynamicScreen();
        }
    }
}

// =============================================================================
// Aplicación del Tema Visual Premium "Satin Dark & Neon Accent" (LVGL v8)
// =============================================================================
void KlipperScreen::_applyPremiumStyling() {
    lv_color_t bgScrColor = lv_color_hex(0x0A0D14);       // Fondo Satin Dark
    lv_color_t bgCardColor = lv_color_hex(0x141923);      // Contenedor principal de tarjeta
    lv_color_t cardBorderColor = lv_color_hex(0x222A3A);  // Borde de la tarjeta
    lv_color_t innerCardColor = lv_color_hex(0x1C222F);   // Tarjetas de temperatura internas
    lv_color_t innerCardBorder = lv_color_hex(0x2D384E);  // Borde de tarjetas de temperatura

    // Colores de Botones
    lv_color_t btnNormalColor = lv_color_hex(0x1E2530);   // Botones normales (gris-azul oscuro)
    lv_color_t btnPressedColor = lv_color_hex(0xFF6D00);  // Naranja acento al presionar
    lv_color_t btnBorderColor = lv_color_hex(0x2C3545);   // Borde sutil del botón

    lv_color_t btnAccentColor = lv_color_hex(0x0288D1);   // Botón de acción principal (ej. Pausa / Reanudar)
    lv_color_t btnSuccessColor = lv_color_hex(0x00A846);  // Botón imprimir (Verde)
    lv_color_t btnEmergColor = lv_color_hex(0xD50000);    // Botón emergencia (Rojo vibrante)
    lv_color_t btnCancelColor = lv_color_hex(0xC62828);   // Botón cancelar (Rojo carmín)

    // Lambdas de ayuda para aplicar estilos de forma limpia y rápida
    auto styleButton = [](lv_obj_t* btn, lv_color_t normalBg, lv_color_t pressedBg, lv_color_t borderCol) {
        if (!btn) return;
        lv_obj_set_style_bg_color(btn, normalBg, 0);
        lv_obj_set_style_bg_color(btn, pressedBg, LV_STATE_PRESSED);
        lv_obj_set_style_bg_opa(btn, 255, 0);
        lv_obj_set_style_radius(btn, 10, 0);
        lv_obj_set_style_border_color(btn, borderCol, 0);
        lv_obj_set_style_border_width(btn, 1, 0);
        lv_obj_set_style_shadow_width(btn, 0, 0);
    };

    auto styleBtnLabel = [](lv_obj_t* btn, lv_color_t textCol) {
        if (!btn) return;
        if (lv_obj_get_child_cnt(btn) > 0) {
            lv_obj_t* child = lv_obj_get_child(btn, 0);
            if (child) {
                lv_obj_set_style_text_color(child, textCol, 0);
                lv_obj_set_style_text_font(child, &lv_font_montserrat_12, 0);
            }
        }
    };

    auto stylePanel = [](lv_obj_t* panel, lv_color_t bgCol, lv_color_t borderCol, int radius) {
        if (!panel) return;
        lv_obj_set_style_bg_color(panel, bgCol, 0);
        lv_obj_set_style_bg_opa(panel, 255, 0);
        lv_obj_set_style_border_color(panel, borderCol, 0);
        lv_obj_set_style_border_width(panel, 1, 0);
        lv_obj_set_style_radius(panel, radius, 0);
        lv_obj_set_style_shadow_width(panel, 0, 0);
    };

    // Lambda para botones de retroceso (Agrandados a 50x28px y reubicados)
    auto styleBackButton = [btnNormalColor, btnPressedColor, btnBorderColor](lv_obj_t* btn) {
        if (!btn) return;
        lv_obj_set_width(btn, 50);
        lv_obj_set_height(btn, 28);
        lv_obj_set_x(btn, -127);
        lv_obj_set_y(btn, 0);
        lv_obj_set_style_bg_color(btn, btnNormalColor, 0);
        lv_obj_set_style_bg_color(btn, btnPressedColor, LV_STATE_PRESSED);
        lv_obj_set_style_bg_opa(btn, 255, 0);
        lv_obj_set_style_radius(btn, 4, 0);
        lv_obj_set_style_border_color(btn, btnBorderColor, 0);
        lv_obj_set_style_border_width(btn, 1, 0);
        lv_obj_set_style_shadow_width(btn, 0, 0);
        
        // Alinear la flecha de retroceso interna al centro
        if (lv_obj_get_child_cnt(btn) > 0) {
            lv_obj_t* child = lv_obj_get_child(btn, 0);
            if (child) {
                lv_obj_align(child, LV_ALIGN_CENTER, 0, 0);
            }
        }
    };

    auto styleRoller = [](lv_obj_t* roller, lv_color_t selectedBg) {
        if (!roller) return;
        lv_obj_set_style_bg_color(roller, lv_color_hex(0x1C222F), 0);
        lv_obj_set_style_bg_opa(roller, 255, 0);
        lv_obj_set_style_border_color(roller, lv_color_hex(0x2D384E), 0);
        lv_obj_set_style_border_width(roller, 1, 0);
        lv_obj_set_style_radius(roller, 6, 0);
        lv_obj_set_style_text_color(roller, lv_color_hex(0xA0A5B5), 0);
        lv_obj_set_style_text_font(roller, &lv_font_montserrat_12, 0);
        
        // Elemento seleccionado
        lv_obj_set_style_bg_color(roller, selectedBg, LV_PART_SELECTED);
        lv_obj_set_style_bg_opa(roller, 255, LV_PART_SELECTED);
        lv_obj_set_style_text_color(roller, lv_color_hex(0xFFFFFF), LV_PART_SELECTED);
        lv_obj_set_style_text_font(roller, &lv_font_montserrat_12, LV_PART_SELECTED);
    };

    auto buildTempCard = [innerCardColor, innerCardBorder](lv_obj_t* parent, int yPos, lv_obj_t* icon, lv_obj_t* tempVal, lv_obj_t* tempAsig) {
        if (!parent) return;

        // Crear una sub-tarjeta para agrupar las lecturas de temperatura de forma limpia
        lv_obj_t* card = lv_obj_create(parent);
        lv_obj_set_size(card, 136, 30);
        lv_obj_align(card, LV_ALIGN_CENTER, 0, yPos);
        lv_obj_clear_flag(card, LV_OBJ_FLAG_SCROLLABLE);
        
        lv_obj_set_style_bg_color(card, innerCardColor, 0);
        lv_obj_set_style_bg_opa(card, 255, 0);
        lv_obj_set_style_border_color(card, innerCardBorder, 0);
        lv_obj_set_style_border_width(card, 1, 0);
        lv_obj_set_style_radius(card, 6, 0);
        lv_obj_set_style_pad_all(card, 0, 0);
        lv_obj_set_style_shadow_width(card, 0, 0);

        if (icon) {
            lv_obj_set_parent(icon, card);
            lv_obj_align(icon, LV_ALIGN_LEFT_MID, 8, 0);
        }
        if (tempVal) {
            lv_obj_set_parent(tempVal, card);
            lv_obj_align(tempVal, LV_ALIGN_CENTER, 6, 0);
            lv_obj_set_style_bg_opa(tempVal, 0, 0); // Quitar fondo negro
            lv_obj_set_style_text_color(tempVal, lv_color_hex(0xFFFFFF), 0); // Texto blanco
            lv_obj_set_style_text_font(tempVal, &lv_font_montserrat_14, 0);
        }
        if (tempAsig) {
            lv_obj_set_parent(tempAsig, card);
            lv_obj_align(tempAsig, LV_ALIGN_CENTER, 42, 1);
            lv_obj_set_style_bg_opa(tempAsig, 0, 0); // Quitar fondo negro
            lv_obj_set_style_text_color(tempAsig, lv_color_hex(0xA0A5B5), 0); // Texto gris objetivo
            lv_obj_set_style_text_font(tempAsig, &lv_font_montserrat_12, 0); // Usar montserrat_12 (la de 10 no está habilitada)
        }
    };

    auto buildClockCard = [innerCardColor, innerCardBorder](lv_obj_t* parent, int yPos, lv_obj_t* icon, lv_obj_t* timeVal) {
        if (!parent) return;

        // Crear una sub-tarjeta para agrupar el tiempo restante
        lv_obj_t* card = lv_obj_create(parent);
        lv_obj_set_size(card, 136, 30);
        lv_obj_align(card, LV_ALIGN_CENTER, 0, yPos);
        lv_obj_clear_flag(card, LV_OBJ_FLAG_SCROLLABLE);
        
        lv_obj_set_style_bg_color(card, innerCardColor, 0);
        lv_obj_set_style_bg_opa(card, 255, 0);
        lv_obj_set_style_border_color(card, innerCardBorder, 0);
        lv_obj_set_style_border_width(card, 1, 0);
        lv_obj_set_style_radius(card, 6, 0);
        lv_obj_set_style_pad_all(card, 0, 0);
        lv_obj_set_style_shadow_width(card, 0, 0);

        if (icon) {
            lv_obj_set_parent(icon, card);
            lv_obj_align(icon, LV_ALIGN_LEFT_MID, 8, 0);
        }
        if (timeVal) {
            lv_obj_set_parent(timeVal, card);
            lv_obj_align(timeVal, LV_ALIGN_CENTER, 15, 0);
            lv_obj_set_style_bg_opa(timeVal, 0, 0); // Quitar fondo negro
            lv_obj_set_style_text_color(timeVal, lv_color_hex(0x00FF30), 0); // Tiempo en verde menta
            lv_obj_set_style_text_font(timeVal, &lv_font_montserrat_14, 0);
        }
    };

    // 1. Fondos Generales de Pantallas
    if (ui_PANTALLA_EN_ESPERA) lv_obj_set_style_bg_color(ui_PANTALLA_EN_ESPERA, bgScrColor, 0);
    if (ui_PANTALLA_IMPRIMIENDO) lv_obj_set_style_bg_color(ui_PANTALLA_IMPRIMIENDO, bgScrColor, 0);
    if (ui_PANTALLA_PAUSA) lv_obj_set_style_bg_color(ui_PANTALLA_PAUSA, bgScrColor, 0);
    if (ui_PANTALLA_TOOLHEAD) lv_obj_set_style_bg_color(ui_PANTALLA_TOOLHEAD, bgScrColor, 0);
    if (ui_PANTALLA_AJUSTES) lv_obj_set_style_bg_color(ui_PANTALLA_AJUSTES, bgScrColor, 0);
    if (ui_PANTALLA_G_CODES) lv_obj_set_style_bg_color(ui_PANTALLA_G_CODES, bgScrColor, 0);
    if (ui_PANTALLA_MACROS) lv_obj_set_style_bg_color(ui_PANTALLA_MACROS, bgScrColor, 0);
    if (ui_PANTALLA_CONFIRMACION_G_CODES) lv_obj_set_style_bg_color(ui_PANTALLA_CONFIRMACION_G_CODES, bgScrColor, 0);
    if (ui_PANTALLA_OTROS) lv_obj_set_style_bg_color(ui_PANTALLA_OTROS, bgScrColor, 0);

    // 2. Paneles Contenedores de Tarjetas
    if (ui_impresion1) stylePanel(ui_impresion1, bgCardColor, cardBorderColor, 10);
    if (ui_botonera1) stylePanel(ui_botonera1, bgCardColor, cardBorderColor, 10);
    if (ui_impresion) stylePanel(ui_impresion, bgCardColor, cardBorderColor, 10);
    if (ui_botonera3) stylePanel(ui_botonera3, bgCardColor, cardBorderColor, 10);
    if (ui_impresion3) stylePanel(ui_impresion3, bgCardColor, cardBorderColor, 10);
    if (ui_botonera4) stylePanel(ui_botonera4, bgCardColor, cardBorderColor, 10);

    // 3. Estilos de Botonera 2x3 - PANTALLA EN ESPERA
    styleButton(ui_boton_imprimir, btnSuccessColor, btnPressedColor, btnBorderColor);
    styleButton(ui_BOTON_CALIBRACION1, btnNormalColor, btnPressedColor, btnBorderColor);
    styleButton(ui_boton_gcodes1, btnNormalColor, btnPressedColor, btnBorderColor);
    styleButton(ui_boton_AJUSTES, btnNormalColor, btnPressedColor, btnBorderColor);
    styleButton(ui_boton_movimiento1, btnNormalColor, btnPressedColor, btnBorderColor);
    styleButton(ui_BOTON_SOLICITAR_EMERGENCIA2, btnEmergColor, btnPressedColor, btnBorderColor);

    styleBtnLabel(ui_boton_gcodes1, lv_color_hex(0xFFFFFF));
    styleBtnLabel(ui_boton_movimiento1, lv_color_hex(0xFFFFFF));
    styleBtnLabel(ui_BOTON_SOLICITAR_EMERGENCIA2, lv_color_hex(0xFFFFFF));

    // 4. Estilos de Botonera 2x3 - PANTALLA IMPRIMIENDO
    styleButton(ui_BOTON_PAUSAR, lv_color_hex(0xFF7A00), btnPressedColor, btnBorderColor);
    styleButton(ui_BOTON_SOLICITAR_CANCELAR2, btnCancelColor, btnPressedColor, btnBorderColor);
    styleButton(ui_boton_gcodes3, btnNormalColor, btnPressedColor, btnBorderColor);
    styleButton(ui_boton_AJUSTES2, btnNormalColor, btnPressedColor, btnBorderColor);
    styleButton(ui_boton_movimiento3, btnNormalColor, btnPressedColor, btnBorderColor);
    styleButton(ui_BOTON_SOLICITAR_EMERGENCIA, btnEmergColor, btnPressedColor, btnBorderColor);

    styleBtnLabel(ui_boton_gcodes3, lv_color_hex(0xFFFFFF));
    styleBtnLabel(ui_boton_movimiento3, lv_color_hex(0xFFFFFF));
    styleBtnLabel(ui_BOTON_SOLICITAR_EMERGENCIA, lv_color_hex(0xFFFFFF));

    // 5. Estilos de Botonera 2x3 - PANTALLA PAUSA
    styleButton(ui_boton_reanudar, btnSuccessColor, btnPressedColor, btnBorderColor);
    styleButton(ui_BOTON_RETRAER, btnNormalColor, btnPressedColor, btnBorderColor);
    styleButton(ui_BOTON_EXTRUIR, btnNormalColor, btnPressedColor, btnBorderColor);
    styleButton(ui_BOTON_SOLICITAR_CANCELAR, btnCancelColor, btnPressedColor, btnBorderColor);
    styleButton(ui_BOTON_SOLICITAR_EMERGENCIA4, btnEmergColor, btnPressedColor, btnBorderColor);

    styleBtnLabel(ui_BOTON_RETRAER, lv_color_hex(0xFFFFFF));
    styleBtnLabel(ui_BOTON_EXTRUIR, lv_color_hex(0xFFFFFF));
    styleBtnLabel(ui_BOTON_SOLICITAR_CANCELAR, lv_color_hex(0xFFFFFF));
    styleBtnLabel(ui_BOTON_SOLICITAR_EMERGENCIA4, lv_color_hex(0xFFFFFF));

    // 6. Tarjetas de Temperatura Internas - PANTALLA EN ESPERA
    if (ui_Image18) {
        lv_obj_set_y(ui_Image18, -38); // Mover impresora 3D arriba
        lv_img_set_zoom(ui_Image18, 212);
    }
    buildTempCard(ui_impresion1, 40, ui_Image20, ui_HOTEND_TEMP1, ui_HOTEND_TEMP_ASIG1);
    buildTempCard(ui_impresion1, 76, ui_Image22, ui_BED_TEMP1, ui_DEB_TEMP_ASIG1);

    // 7. Tarjetas e Información - PANTALLA IMPRIMIENDO
    if (ui_nombre_impresion) {
        lv_obj_set_style_bg_color(ui_nombre_impresion, innerCardColor, 0);
        lv_obj_set_style_bg_opa(ui_nombre_impresion, 255, 0);
        lv_obj_set_style_border_color(ui_nombre_impresion, innerCardBorder, 0);
        lv_obj_set_style_border_width(ui_nombre_impresion, 1, 0);
        lv_obj_set_style_radius(ui_nombre_impresion, 6, 0);
        lv_obj_set_style_pad_hor(ui_nombre_impresion, 8, 0);
        lv_obj_set_style_pad_ver(ui_nombre_impresion, 2, 0);
        lv_obj_set_style_text_font(ui_nombre_impresion, &lv_font_montserrat_12, 0); // Usar montserrat_12
        lv_obj_set_width(ui_nombre_impresion, 136);
        lv_label_set_long_mode(ui_nombre_impresion, LV_LABEL_LONG_DOT);
        lv_obj_set_style_text_align(ui_nombre_impresion, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_set_y(ui_nombre_impresion, -86);
    }
    if (ui_Image1) lv_obj_set_y(ui_Image1, -15); // Ajustar animación de impresión
    if (ui_procentaje_impresion) {
        lv_obj_set_style_text_font(ui_procentaje_impresion, &lv_font_montserrat_32, 0);
        lv_obj_set_style_text_color(ui_procentaje_impresion, lv_color_hex(0x00FF30), 0);
        lv_obj_set_y(ui_procentaje_impresion, -30);
    }
    buildClockCard(ui_impresion, -83, ui_Image17, ui_TIEMPO_RESTANTE_NUMERO);
    buildTempCard(ui_impresion, 52, ui_Image6, ui_HOTEND_TEMP, ui_HOTEND_TEMP_ASIG);
    buildTempCard(ui_impresion, 84, ui_Image15, ui_BED_TEMP, ui_DEB_TEMP_ASIG);

    // 8. Tarjetas e Información - PANTALLA PAUSA
    if (ui_nombre_impresion1) {
        lv_obj_set_style_bg_color(ui_nombre_impresion1, innerCardColor, 0);
        lv_obj_set_style_bg_opa(ui_nombre_impresion1, 255, 0);
        lv_obj_set_style_border_color(ui_nombre_impresion1, innerCardBorder, 0);
        lv_obj_set_style_border_width(ui_nombre_impresion1, 1, 0);
        lv_obj_set_style_radius(ui_nombre_impresion1, 6, 0);
        lv_obj_set_style_pad_hor(ui_nombre_impresion1, 8, 0);
        lv_obj_set_style_pad_ver(ui_nombre_impresion1, 2, 0);
        lv_obj_set_style_text_font(ui_nombre_impresion1, &lv_font_montserrat_12, 0); // Usar montserrat_12
        lv_obj_set_width(ui_nombre_impresion1, 136);
        lv_label_set_long_mode(ui_nombre_impresion1, LV_LABEL_LONG_DOT);
        lv_obj_set_style_text_align(ui_nombre_impresion1, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_set_y(ui_nombre_impresion1, -86);
    }
    if (ui_Image29) lv_obj_set_y(ui_Image29, -15); // Ajustar animación
    if (ui_procentaje_impresion1) {
        lv_obj_set_style_text_font(ui_procentaje_impresion1, &lv_font_montserrat_32, 0);
        lv_obj_set_style_text_color(ui_procentaje_impresion1, lv_color_hex(0x00FF30), 0);
        lv_obj_set_y(ui_procentaje_impresion1, -30);
    }
    buildClockCard(ui_impresion3, -83, ui_Image33, ui_TIEMPO_RESTANTE_NUMERO1);
    buildTempCard(ui_impresion3, 52, ui_Image30, ui_HOTEND_TEMP2, ui_HOTEND_TEMP_ASIG2);
    buildTempCard(ui_impresion3, 84, ui_Image32, ui_BED_TEMP2, ui_DEB_TEMP_ASIG2);

    // 9. Registrar gestos de deslizamiento a la derecha en las subpantallas
    if (ui_PANTALLA_TOOLHEAD) lv_obj_add_event_cb(ui_PANTALLA_TOOLHEAD, _onScreenGesture, LV_EVENT_GESTURE, nullptr);
    if (ui_PANTALLA_AJUSTES) lv_obj_add_event_cb(ui_PANTALLA_AJUSTES, _onScreenGesture, LV_EVENT_GESTURE, nullptr);
    if (ui_PANTALLA_G_CODES) lv_obj_add_event_cb(ui_PANTALLA_G_CODES, _onScreenGesture, LV_EVENT_GESTURE, nullptr);
    if (ui_PANTALLA_MACROS) lv_obj_add_event_cb(ui_PANTALLA_MACROS, _onScreenGesture, LV_EVENT_GESTURE, nullptr);
    if (ui_PANTALLA_CONFIRMACION_G_CODES) lv_obj_add_event_cb(ui_PANTALLA_CONFIRMACION_G_CODES, _onScreenGesture, LV_EVENT_GESTURE, nullptr);
    if (ui_PANTALLA_OTROS) lv_obj_add_event_cb(ui_PANTALLA_OTROS, _onScreenGesture, LV_EVENT_GESTURE, nullptr);

    // 10. Aplicar rediseño táctil a todos los botones de retroceso (Agrandado a 50x28px, X=-127)
    styleBackButton(ui_pantalla_anterior);   // Toolhead
    styleBackButton(ui_pantalla_anterior5);  // Settings
    styleBackButton(ui_pantalla_anterior6);  // G-Codes
    styleBackButton(ui_pantalla_anterior7);  // Macros
    styleBackButton(ui_pantalla_anterior8);  // G-Codes Confirm
    styleBackButton(ui_pantalla_anterior9);  // Otros

    // 11. Rediseño de la Pantalla de Error
    if (ui_PANTALLA_ERROR) {
        lv_obj_set_style_bg_color(ui_PANTALLA_ERROR, bgScrColor, 0);
        
        if (ui_impresion2) {
            stylePanel(ui_impresion2, lv_color_hex(0x1A0A0A), lv_color_hex(0x3D1414), 10);
        }
        
        if (ui_FIRMWARE_RESTART) {
            styleButton(ui_FIRMWARE_RESTART, btnNormalColor, btnPressedColor, btnBorderColor);
            lv_obj_clean(ui_FIRMWARE_RESTART);
            ui_Image31 = nullptr;
            
            lv_obj_t* labelRestart = lv_label_create(ui_FIRMWARE_RESTART);
            lv_label_set_text(labelRestart, LV_SYMBOL_REFRESH);
            lv_obj_align(labelRestart, LV_ALIGN_CENTER, 0, 0);
            lv_obj_set_style_text_color(labelRestart, lv_color_hex(0xFFFFFF), 0);
            lv_obj_set_style_text_font(labelRestart, &lv_font_montserrat_20, 0);
        }
        
        if (ui_HOST_SHUTDOWN) {
            styleButton(ui_HOST_SHUTDOWN, btnEmergColor, btnPressedColor, btnBorderColor);
            
            if (ui_TEXTE_EMERGENCIA2) {
                lv_label_set_text(ui_TEXTE_EMERGENCIA2, LV_SYMBOL_POWER);
                lv_obj_set_style_text_color(ui_TEXTE_EMERGENCIA2, lv_color_hex(0xFFFFFF), 0);
                lv_obj_set_style_text_font(ui_TEXTE_EMERGENCIA2, &lv_font_montserrat_20, 0);
                lv_obj_align(ui_TEXTE_EMERGENCIA2, LV_ALIGN_CENTER, 0, 0);
            }
        }
        
        if (ui_pantalla_anterior4) {
            styleBackButton(ui_pantalla_anterior4);
        }
    }

    // 12. Rediseño de la Pantalla de Calibración / Toolhead (D-Pad, Rollers, Preset Dropdown)
    if (ui_PANTALLA_TOOLHEAD) {
        // Tarjetas principales
        stylePanel(ui_TEMPERATURA, bgCardColor, cardBorderColor, 10);
        stylePanel(ui_botonera_MOVIMIENTO, bgCardColor, cardBorderColor, 10);



        // Estilización de Rollers
        styleRoller(ui_Roller3, btnPressedColor);   // Hotend (Naranja)
        styleRoller(ui_Roller2, btnAccentColor);    // Cama (Azul)
        styleRoller(ui_Roller4, btnAccentColor);    // Distancia paso (Azul)

        // Estilización de Botón Cooldown
        if (ui_boton_COOLDOWN) {
            styleButton(ui_boton_COOLDOWN, btnAccentColor, btnPressedColor, btnBorderColor);
            if (ui_Image21) {
                lv_obj_align(ui_Image21, LV_ALIGN_CENTER, 0, 0);
            }
        }

        // Estilización de Preset Dropdown
        if (ui_Dropdown1) {
            lv_obj_set_style_bg_color(ui_Dropdown1, btnNormalColor, 0);
            lv_obj_set_style_bg_color(ui_Dropdown1, btnPressedColor, LV_STATE_PRESSED);
            lv_obj_set_style_bg_opa(ui_Dropdown1, 255, 0);
            lv_obj_set_style_border_color(ui_Dropdown1, btnBorderColor, 0);
            lv_obj_set_style_border_width(ui_Dropdown1, 1, 0);
            lv_obj_set_style_radius(ui_Dropdown1, 6, 0);
            lv_obj_set_style_text_color(ui_Dropdown1, lv_color_hex(0xFFFFFF), 0);
            lv_obj_set_style_text_font(ui_Dropdown1, &lv_font_montserrat_12, 0);
        }

        // D-Pad XY Redesign
        if (ui_MOVIMINETO_XY) {
            lv_obj_set_size(ui_MOVIMINETO_XY, 108, 108);
            lv_obj_set_x(ui_MOVIMINETO_XY, -28);
            lv_obj_set_y(ui_MOVIMINETO_XY, -40);

            // Botón Home XY
            if (ui_boton_HOME_XY) {
                lv_obj_set_size(ui_boton_HOME_XY, 32, 32);
                lv_obj_set_pos(ui_boton_HOME_XY, 0, 0);
                styleButton(ui_boton_HOME_XY, lv_color_hex(0xE0A900), btnPressedColor, btnBorderColor);
                if (ui_Image9) lv_obj_align(ui_Image9, LV_ALIGN_CENTER, 0, 0);
            }

            // Arrow Y- (Y_NEG)
            if (ui_boton_Y_NEG) {
                lv_obj_set_size(ui_boton_Y_NEG, 32, 32);
                lv_obj_set_pos(ui_boton_Y_NEG, 0, -37);
                styleButton(ui_boton_Y_NEG, btnNormalColor, btnPressedColor, btnBorderColor);
                if (ui_Image4) lv_obj_align(ui_Image4, LV_ALIGN_CENTER, 0, 0);
            }

            // Arrow Y+ (Y_POS)
            if (ui_boton_Y_POS) {
                lv_obj_set_size(ui_boton_Y_POS, 32, 32);
                lv_obj_set_pos(ui_boton_Y_POS, 0, 37);
                styleButton(ui_boton_Y_POS, btnNormalColor, btnPressedColor, btnBorderColor);
                if (ui_Image7) lv_obj_align(ui_Image7, LV_ALIGN_CENTER, 0, 0);
            }

            // Arrow X- (X_NEG)
            if (ui_BOTON_X_NEG) {
                lv_obj_set_size(ui_BOTON_X_NEG, 32, 32);
                lv_obj_set_pos(ui_BOTON_X_NEG, -37, 0);
                styleButton(ui_BOTON_X_NEG, btnNormalColor, btnPressedColor, btnBorderColor);
                if (ui_Image8) lv_obj_align(ui_Image8, LV_ALIGN_CENTER, 0, 0);
            }

            // Arrow X+ (X_POS)
            if (ui_boton_X_POS) {
                lv_obj_set_size(ui_boton_X_POS, 32, 32);
                lv_obj_set_pos(ui_boton_X_POS, 37, 0);
                styleButton(ui_boton_X_POS, btnNormalColor, btnPressedColor, btnBorderColor);
                if (ui_Image10) lv_obj_align(ui_Image10, LV_ALIGN_CENTER, 0, 0);
            }
        }

        // Z-Pad Redesign
        if (ui_MOVIMINETO_Z) {
            lv_obj_set_size(ui_MOVIMINETO_Z, 32, 108);
            lv_obj_set_x(ui_MOVIMINETO_Z, 52);
            lv_obj_set_y(ui_MOVIMINETO_Z, -40);

            // Botón Home Z
            if (ui_boton_HOME_Z) {
                lv_obj_set_size(ui_boton_HOME_Z, 32, 32);
                lv_obj_set_pos(ui_boton_HOME_Z, 0, 0);
                styleButton(ui_boton_HOME_Z, lv_color_hex(0xE0A900), btnPressedColor, btnBorderColor);
                if (ui_Image14) lv_obj_align(ui_Image14, LV_ALIGN_CENTER, 0, 0);
            }

            // Arrow Z+ (Z_POSI)
            if (ui_boton_Z_POSI) {
                lv_obj_set_size(ui_boton_Z_POSI, 32, 32);
                lv_obj_set_pos(ui_boton_Z_POSI, 0, -37);
                styleButton(ui_boton_Z_POSI, btnNormalColor, btnPressedColor, btnBorderColor);
                if (ui_Image16) lv_obj_align(ui_Image16, LV_ALIGN_CENTER, 0, 0);
            }

            // Arrow Z- (Z_NEG)
            if (ui_boton_Z_NEG) {
                lv_obj_set_size(ui_boton_Z_NEG, 32, 32);
                lv_obj_set_pos(ui_boton_Z_NEG, 0, 37);
                styleButton(ui_boton_Z_NEG, btnNormalColor, btnPressedColor, btnBorderColor);
                if (ui_Image12) lv_obj_align(ui_Image12, LV_ALIGN_CENTER, 0, 0);
            }
        }

        // Fila Inferior
        if (ui_HOME_TODOS) {
            styleButton(ui_HOME_TODOS, lv_color_hex(0xFF6D00), lv_color_hex(0xFF8C00), btnBorderColor);
            if (ui_Image19) lv_obj_align(ui_Image19, LV_ALIGN_CENTER, 0, 0);
        }
        if (ui_APAGAR_MOTORES) {
            styleButton(ui_APAGAR_MOTORES, lv_color_hex(0xD50000), btnPressedColor, btnBorderColor);
            if (ui_Image11) lv_obj_align(ui_Image11, LV_ALIGN_CENTER, 0, 0);
        }
    }

    // 13. Rediseño de la Pantalla de G-Codes (barra superior, info, contenedor de lista)
    if (ui_PANTALLA_G_CODES) {
        stylePanel(ui_barra_superior6, lv_color_hex(0x141923), lv_color_hex(0x222A3A), 4);
        stylePanel(ui_INFORMACION, lv_color_hex(0x141923), lv_color_hex(0x222A3A), 4);
        stylePanel(ui_SELECCION_GCODE, lv_color_hex(0x141923), lv_color_hex(0x222A3A), 10);
        lv_obj_set_style_pad_all(ui_SELECCION_GCODE, 6, 0);

        if (ui_GCODES) {
            lv_obj_set_style_text_color(ui_GCODES, lv_color_hex(0xFFFFFF), 0);
            lv_obj_set_style_text_font(ui_GCODES, &lv_font_montserrat_12, 0);
        }
        if (ui_TEXTO_DE_INFORMACION) {
            lv_obj_set_style_text_color(ui_TEXTO_DE_INFORMACION, lv_color_hex(0xA0A5B5), 0);
            lv_obj_set_style_text_font(ui_TEXTO_DE_INFORMACION, &lv_font_montserrat_12, 0);
        }
    }

    // 14. Rediseño de la Pantalla de Macros (barra superior, contenedor, roller, botón de mandar)
    if (ui_PANTALLA_MACROS) {
        stylePanel(ui_barra_superior7, lv_color_hex(0x141923), lv_color_hex(0x222A3A), 4);
        stylePanel(ui_botonera7, bgCardColor, cardBorderColor, 10);

        if (ui_MACROS) {
            lv_obj_set_style_text_color(ui_MACROS, lv_color_hex(0xFFFFFF), 0);
            lv_obj_set_style_text_font(ui_MACROS, &lv_font_montserrat_12, 0);
        }

        // Estilo del Roller de Macros
        if (ui_Roller1) {
            styleRoller(ui_Roller1, btnAccentColor);
        }

        // Estilo del Botón MANDAR
        if (ui_BOTON_MANDAR_MACRO) {
            styleButton(ui_BOTON_MANDAR_MACRO, btnSuccessColor, btnPressedColor, btnBorderColor);
            styleBtnLabel(ui_BOTON_MANDAR_MACRO, lv_color_hex(0xFFFFFF));
        }
    }

    // 15. Rediseño de la Pantalla de Ajustes (Brillo, Sonido y LED)
    if (ui_PANTALLA_AJUSTES) {
        stylePanel(ui_barra_superior5, lv_color_hex(0x141923), lv_color_hex(0x222A3A), 4);
        stylePanel(ui_botonera5, bgCardColor, cardBorderColor, 10);

        if (ui_AJUSTES) {
            lv_obj_set_style_text_color(ui_AJUSTES, lv_color_hex(0xFFFFFF), 0);
            lv_obj_set_style_text_font(ui_AJUSTES, &lv_font_montserrat_12, 0);
        }

        // Fila 1: Brillo
        if (ui_BRILLO) {
            lv_label_set_text(ui_BRILLO, "Brillo de pantalla");
            lv_obj_set_style_text_color(ui_BRILLO, lv_color_hex(0xFFFFFF), 0);
            lv_obj_set_style_text_font(ui_BRILLO, &lv_font_montserrat_12, 0);
            lv_obj_align(ui_BRILLO, LV_ALIGN_LEFT_MID, 20, -60);
        }
        if (ui_SLIDER_BRILLO) {
            lv_obj_set_size(ui_SLIDER_BRILLO, 120, 10);
            lv_obj_align(ui_SLIDER_BRILLO, LV_ALIGN_RIGHT_MID, -20, -60);
            
            // Estilizar Slider
            lv_obj_set_style_bg_color(ui_SLIDER_BRILLO, lv_color_hex(0x1C222F), 0);
            lv_obj_set_style_bg_opa(ui_SLIDER_BRILLO, 255, 0);
            lv_obj_set_style_border_color(ui_SLIDER_BRILLO, lv_color_hex(0x2D384E), 0);
            lv_obj_set_style_border_width(ui_SLIDER_BRILLO, 1, 0);
            
            lv_obj_set_style_bg_color(ui_SLIDER_BRILLO, lv_color_hex(0xFF6D00), LV_PART_INDICATOR);
            lv_obj_set_style_bg_opa(ui_SLIDER_BRILLO, 255, LV_PART_INDICATOR);
            
            lv_obj_set_style_bg_color(ui_SLIDER_BRILLO, lv_color_hex(0xFFFFFF), LV_PART_KNOB);
            lv_obj_set_style_bg_opa(ui_SLIDER_BRILLO, 255, LV_PART_KNOB);
            lv_obj_set_style_radius(ui_SLIDER_BRILLO, LV_RADIUS_CIRCLE, LV_PART_KNOB);
            lv_obj_set_style_pad_all(ui_SLIDER_BRILLO, 2, LV_PART_KNOB);
        }

        // Fila 2: Apagar pantalla
        if (ui_ESPERA_PARA_APAGAR_PWM) {
            lv_label_set_text(ui_ESPERA_PARA_APAGAR_PWM, "Apagar pantalla");
            lv_obj_set_style_text_color(ui_ESPERA_PARA_APAGAR_PWM, lv_color_hex(0xFFFFFF), 0);
            lv_obj_set_style_text_font(ui_ESPERA_PARA_APAGAR_PWM, &lv_font_montserrat_12, 0);
            lv_obj_align(ui_ESPERA_PARA_APAGAR_PWM, LV_ALIGN_LEFT_MID, 20, -20);
        }
        if (ui_ROLLER_DE_ESPERA_PARA_APAGAR_PWM) {
            lv_obj_set_width(ui_ROLLER_DE_ESPERA_PARA_APAGAR_PWM, 90);
            lv_obj_set_height(ui_ROLLER_DE_ESPERA_PARA_APAGAR_PWM, 30);
            lv_obj_align(ui_ROLLER_DE_ESPERA_PARA_APAGAR_PWM, LV_ALIGN_RIGHT_MID, -20, -20);
            styleRoller(ui_ROLLER_DE_ESPERA_PARA_APAGAR_PWM, btnAccentColor);
        }

        // Helper Lambda local para Switch
        auto styleSwitch = [](lv_obj_t* sw) {
            if (!sw) return;
            lv_obj_set_style_bg_color(sw, lv_color_hex(0x1C222F), 0);
            lv_obj_set_style_bg_opa(sw, 255, 0);
            lv_obj_set_style_border_color(sw, lv_color_hex(0x2D384E), 0);
            lv_obj_set_style_border_width(sw, 1, 0);
            lv_obj_set_style_radius(sw, 12, 0);
            
            lv_obj_set_style_bg_color(sw, lv_color_hex(0x00A846), LV_STATE_CHECKED);
            lv_obj_set_style_bg_opa(sw, 255, LV_STATE_CHECKED);
            
            lv_obj_set_style_bg_color(sw, lv_color_hex(0xFFFFFF), LV_PART_KNOB);
            lv_obj_set_style_bg_opa(sw, 255, LV_PART_KNOB);
            lv_obj_set_style_radius(sw, LV_RADIUS_CIRCLE, LV_PART_KNOB);
            lv_obj_set_style_pad_all(sw, -2, LV_PART_KNOB);
        };

        // Fila 3: Sonido de Notificaciones
        if (ui_Label13) {
            lv_label_set_text(ui_Label13, "Sonido de notificaciones");
            lv_obj_set_style_text_color(ui_Label13, lv_color_hex(0xFFFFFF), 0);
            lv_obj_set_style_text_font(ui_Label13, &lv_font_montserrat_12, 0);
            lv_obj_align(ui_Label13, LV_ALIGN_LEFT_MID, 20, 20);
        }
        if (ui_Switch1) {
            lv_obj_set_size(ui_Switch1, 50, 25);
            lv_obj_align(ui_Switch1, LV_ALIGN_RIGHT_MID, -20, 20);
            styleSwitch(ui_Switch1);
        }

        // Fila 4: Luz LED (Switch nuevo, sin función por ahora)
        lv_obj_t* labelLED = lv_label_create(ui_botonera5);
        lv_label_set_text(labelLED, "Iluminacion LED"); // Sin acento para evitar glifo no soportado en fuente
        lv_obj_set_style_text_color(labelLED, lv_color_hex(0xFFFFFF), 0);
        lv_obj_set_style_text_font(labelLED, &lv_font_montserrat_12, 0);
        lv_obj_align(labelLED, LV_ALIGN_LEFT_MID, 20, 60);

        lv_obj_t* switchLED = lv_switch_create(ui_botonera5);
        lv_obj_set_size(switchLED, 50, 25);
        lv_obj_align(switchLED, LV_ALIGN_RIGHT_MID, -20, 60);
        styleSwitch(switchLED);


    }



    // 17. Rediseño de la Pantalla de Exclusión de Objetos (Exclude Objects)
    if (ui_PANTALLA_OTROS) {
        stylePanel(ui_barra_superior9, lv_color_hex(0x141923), lv_color_hex(0x222A3A), 4);
        stylePanel(ui_botonera8, bgCardColor, cardBorderColor, 10);
        stylePanel(ui_EXCLUDE_PANEL_VISTA, lv_color_hex(0x1C222F), lv_color_hex(0x2D384E), 8);

        if (ui_MACROS2) {
            lv_label_set_text(ui_MACROS2, "EXCLUDE OBJECTS");
            lv_obj_set_style_text_color(ui_MACROS2, lv_color_hex(0xFFFFFF), 0);
            lv_obj_set_style_text_font(ui_MACROS2, &lv_font_montserrat_12, 0);
        }

        // Buscar y renombrar la etiqueta central de la cama ("OBJETS" -> "BED")
        lv_obj_t* lblCama = nullptr;
        uint32_t cnt = lv_obj_get_child_cnt(ui_EXCLUDE_PANEL_VISTA);
        for (uint32_t i = 0; i < cnt; i++) {
            lv_obj_t* child = lv_obj_get_child(ui_EXCLUDE_PANEL_VISTA, i);
            if (child && lv_obj_get_class(child) == &lv_label_class) {
                lblCama = child;
                break;
            }
        }
        if (lblCama) {
            lv_label_set_text(lblCama, "BED");
            lv_obj_set_style_text_color(lblCama, lv_color_hex(0x40455A), 0);
            lv_obj_set_style_text_font(lblCama, &lv_font_montserrat_12, 0);
        }

        // Estilizar botón cancelar
        if (ui_BOTON_CANCELAR_EXCLUDE) {
            styleButton(ui_BOTON_CANCELAR_EXCLUDE, btnCancelColor, btnPressedColor, btnBorderColor);
            styleBtnLabel(ui_BOTON_CANCELAR_EXCLUDE, lv_color_hex(0xFFFFFF));
        }
    }

    // 18. Configurar zoom para los nuevos iconos idóneos de 64x64 px escalados a 40x40 px (zoom = 160)
    if (ui_Image23) lv_img_set_zoom(ui_Image23, 160); // Print icon (Idle) - 64x64 scaled to 40x40
    if (ui_Image24) lv_img_set_zoom(ui_Image24, 160); // Toolhead icon (Idle) - 64x64 scaled to 40x40
    if (ui_Image_Exclude) lv_img_set_zoom(ui_Image_Exclude, 160); // Exclude icon (Idle) - 64x64 scaled to 40x40
    if (ui_Image27) lv_img_set_zoom(ui_Image27, 160); // Settings icon (Idle) - 64x64 scaled to 40x40
    if (ui_Image_Macro) lv_img_set_zoom(ui_Image_Macro, 160); // Macro icon (Idle) - 64x64 scaled to 40x40
    if (ui_Image_Emergencia) lv_img_set_zoom(ui_Image_Emergencia, 160); // Emergencia icon (Idle) - 64x64 scaled to 40x40

    // Otros iconos de 16x16 px nativos (zoom = 256)
    if (ui_Image9)  lv_img_set_zoom(ui_Image9, 256);  // Home XY icon (Toolhead)
    if (ui_Image14) lv_img_set_zoom(ui_Image14, 256); // Home Z icon (Toolhead)
    if (ui_Image19) lv_img_set_zoom(ui_Image19, 256); // Home All icon (Toolhead)

    // Iconos de control de impresión 64x64 px escalados a 40x40 px (zoom = 160)
    if (ui_Image3)  lv_img_set_zoom(ui_Image3, 160);  // Pause icon (Printing)
    if (ui_Image35) lv_img_set_zoom(ui_Image35, 160); // Resume icon (Pause)
    if (ui_Image25) lv_img_set_zoom(ui_Image25, 160); // Settings icon (Printing) - 64x64 scaled to 40x40
    if (ui_Image_Exclude2) lv_img_set_zoom(ui_Image_Exclude2, 160); // Exclude icon (Printing) - 64x64 scaled to 40x40
    if (ui_Image_Macro2) lv_img_set_zoom(ui_Image_Macro2, 160); // Macro icon (Printing) - 64x64 scaled to 40x40
    if (ui_Image_Emergencia2) lv_img_set_zoom(ui_Image_Emergencia2, 160); // Emergencia icon (Printing) - 64x64 scaled to 40x40
    if (ui_Image_Cancelar2) lv_img_set_zoom(ui_Image_Cancelar2, 160); // Cancel icon (Printing) - 64x64 scaled to 40x40
    if (ui_CANCELAR) lv_img_set_zoom(ui_CANCELAR, 160); // Cancel icon (Pause) - 64x64 scaled to 40x40
    if (ui_TEXTE_EMERGENCIA5) lv_img_set_zoom(ui_TEXTE_EMERGENCIA5, 160); // Emergencia icon (Pause) - 64x64 scaled to 40x40

    // 19. Rediseño de la Pantalla de Detalles de Impresión
    if (ui_PANTALLA_DETALLES_IMPRESION) {
        lv_obj_set_style_bg_color(ui_PANTALLA_DETALLES_IMPRESION, bgScrColor, 0);
        
        if (ui_barra_superior_detalles) {
            stylePanel(ui_barra_superior_detalles, lv_color_hex(0x141923), lv_color_hex(0x222A3A), 4);
        }
        if (ui_container_detalles) {
            stylePanel(ui_container_detalles, bgCardColor, cardBorderColor, 10);
        }
        if (ui_DETALLES_LABEL_NOMBRE) {
            lv_obj_set_style_text_color(ui_DETALLES_LABEL_NOMBRE, lv_color_hex(0xFFFFFF), 0);
        }
        if (ui_DETALLES_LABEL_TIEMPO) {
            lv_obj_set_style_text_color(ui_DETALLES_LABEL_TIEMPO, lv_color_hex(0xBBBBFF), 0);
        }
        if (ui_DETALLES_LABEL_FILAMENTO) {
            lv_obj_set_style_text_color(ui_DETALLES_LABEL_FILAMENTO, lv_color_hex(0xBBBBFF), 0);
        }
        if (ui_DETALLES_CONTAINER_COLORES) {
            lv_obj_set_style_bg_color(ui_DETALLES_CONTAINER_COLORES, lv_color_hex(0x1F202E), 0);
        }
        if (ui_DETALLES_THUMBNAIL_IMG) {
            lv_obj_set_style_bg_color(ui_DETALLES_THUMBNAIL_IMG, lv_color_hex(0x1F202E), 0);
        }
        styleBackButton(ui_pantalla_anterior_detalles);
        lv_obj_add_event_cb(ui_PANTALLA_DETALLES_IMPRESION, _onScreenGesture, LV_EVENT_GESTURE, nullptr);
    }
}
