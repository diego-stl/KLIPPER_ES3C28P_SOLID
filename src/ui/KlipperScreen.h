#pragma once
// =============================================================================
// KlipperScreen.h — Pantalla LVGL para el control de Klipper.
//
// SRP: Responsabilidad de construir y gestionar la UI de control.
// DIP: Depende de IKlipperClient para comunicarse con Klipper.
// =============================================================================
#include "services/IKlipperClient.h"
#include "ui/squareline/ui.h"
#include <lvgl.h>

class AudioService; // Declaración adelantada

class KlipperScreen {
public:
    // Recibe la interfaz del cliente de Klipper y el servicio de audio
    explicit KlipperScreen(IKlipperClient& klipper, AudioService* audio = nullptr);

    // Construye la pantalla
    void build();

    // Actualiza la pantalla en cada iteración del loop
    void tick();

private:
    IKlipperClient& _klipper;
    AudioService* _audio = nullptr;

    // Elementos de la UI para los indicadores de estado de WiFi y Klipper en las 12 barras superiores
    lv_obj_t* _statusLabels[12] = {nullptr};
    lv_obj_t* _connectionDots[12] = {nullptr};

    String _lastState = "";
    uint32_t _lastTickUpdate = 0;

    int _editingGroupId = 0;
    int _editingMacroIndex = 0;
    String _selectedGcodeFile = "";
    lv_obj_t* _settingsPrevScreen = nullptr;
    lv_obj_t* _detallesPrevScreen = nullptr;



    // Controles dinamicos de sonido en ajustes
    bool _interfaceSoundsEnabled = false;
    bool _notificationsSoundsEnabled = true;

    void _applyPremiumStyling();
    void _addIndicators(lv_obj_t* bar, int index);
    void _updateTempLabels(lv_obj_t* tempLabel, lv_obj_t* targetLabel, float temp, float target);
    float _getDistanceVal();
    void _gotoDynamicScreen();
    void _refreshGcodeFilesList();
    
    // Funciones de soporte para macros
    void _refreshMacrosRoller();

    // Callbacks generales y navegación
    static void _onScreenGesture(lv_event_t* e);
    static void _onPrinterIconClick(lv_event_t* e);
    static void _onBackToInicioClick(lv_event_t* e);
    static void _onBackToDynamicClick(lv_event_t* e);
    static void _onGoToSettingsClick(lv_event_t* e);
    static void _onGoToCalibrateClick(lv_event_t* e);
    static void _onEmergStopClick(lv_event_t* e);
    static void _onShowEmergencyConfirmClick(lv_event_t* e);
    static void _onHideEmergencyConfirmClick(lv_event_t* e);
    static void _onShowCancelPrintConfirmClick(lv_event_t* e);
    static void _onHideCancelPrintConfirmClick(lv_event_t* e);
    static void _onNotificationsSwitchChange(lv_event_t* e);
    
    // G-Codes y Macros navegación
    static void _onGoToGcodesClick(lv_event_t* e);
    static void _onGoToMacrosClick(lv_event_t* e);
    static void _onGcodesScreenLoaded(lv_event_t* e);
    static void _onBackToGcodesClick(lv_event_t* e);
    static void _onShowPrintDetailsClick(lv_event_t* e);
    static void _onBackFromPrintDetailsClick(lv_event_t* e);

    // Movimiento
    static void _onMoveXNeg(lv_event_t* e);
    static void _onMoveXPlus(lv_event_t* e);
    static void _onMoveYNeg(lv_event_t* e);
    static void _onMoveYPlus(lv_event_t* e);
    static void _onMoveZNeg(lv_event_t* e);
    static void _onMoveZPlus(lv_event_t* e);
    static void _onHomeXY(lv_event_t* e);
    static void _onHomeZ(lv_event_t* e);
    static void _onHomeAll(lv_event_t* e);
    static void _onMotorsOffClick(lv_event_t* e);

    // Temperatura
    static void _onCoolDownClick(lv_event_t* e);
    static void _onPresetChange(lv_event_t* e);
    static void _onBedRollerChange(lv_event_t* e);
    static void _onHotendRollerChange(lv_event_t* e);

    // Control de Impresión (Pausa / Cancelar / Extruir / Retraer)
    static void _onPausePrintClick(lv_event_t* e);
    static void _onResumePrintClick(lv_event_t* e);
    static void _onCancelPrintClick(lv_event_t* e);
    static void _onRetractClick(lv_event_t* e);
    static void _onExtrudeClick(lv_event_t* e);

    // G-Codes y Macros Ejecución y Edición
    static void _onGcodeFileRowClick(lv_event_t* e);
    static void _onPrintGcodeConfirmClick(lv_event_t* e);
    static void _onMandarMacroClick(lv_event_t* e);
    static void _onGoToOtrosClick(lv_event_t* e);

    // Exclude Object UI helpers y callbacks
    void _refreshExcludeObjectsList();
    void _drawExcludeCanvas();
    static void _onExcludeObjectRowClick(lv_event_t* e);
    static void _onExcludeCancelClick(lv_event_t* e);
    static void _onOtrosScreenLoaded(lv_event_t* e);

    // Ajustes
    static void _onBrightnessSliderChange(lv_event_t* e);
    static void _onTimeoutRollerChange(lv_event_t* e);
    static void _onBackFromSettingsClick(lv_event_t* e);

    // Error
    static void _onFirmwareRestartClick(lv_event_t* e);

    // Feedback táctil global
    static void _onIndevFeedback(struct _lv_indev_drv_t* drv, uint8_t event);

    // Instancia estática para los callbacks de LVGL
    static KlipperScreen* s_instance;
};
