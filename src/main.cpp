// =============================================================================
// main.cpp — Composition Root del proyecto BASE_ES3C28P
//
// Única responsabilidad: instanciar objetos, cablearlos e iniciar el loop.
// NO contiene lógica de negocio, UI, audio, ni red.
//
// Principios SOLID aplicados:
//   S — Cada clase tiene una sola responsabilidad.
//   O — Extensible vía interfaces IDisplay / ITouchpad sin modificar código.
//   L — Las implementaciones concretas cumplen sus contratos de interfaz.
//   I — Interfaces pequeñas y focalizadas.
//   D — Todas las dependencias se inyectan aquí (Dependency Injection).
// =============================================================================
#include <Arduino.h>
#include <WiFi.h>
#include <Preferences.h>

// ── Capas de la arquitectura ──────────────────────────────────────────────────
#include "ui/DisplayManager.h"
#include "ui/KlipperScreen.h"
#include "services/KlipperService.h"
#include "services/WiFiService.h"
#include "services/AudioService.h"
#include "services/LedService.h"


// ── Definiciones de hardware ──────────────────────────────────────────────────
// Audio
#define AMP_ENABLE_PIN   1   // GPIO activo LOW — enciende el amplificador físico
#define I2S_BCK          5
#define I2S_WS           7
#define I2S_DOUT         8
#define I2S_MCK          4

// WiFi — editar aquí o cargar desde SD (ver loop de prueba 'W')
// Dejar vacío si no se usan credenciales fijas.
static constexpr const char* kWifiSSID = "";   // ej. "MiRed"
static constexpr const char* kWifiPass = "";   // ej. "MiClave123"

// ── Instancias (Composition Root) ─────────────────────────────────────────────
static Preferences     s_prefs;
static DisplayManager  s_display;
static KlipperService  s_klipper("192.168.1.136", "7125");
static AudioService    s_audio;
static KlipperScreen   s_klipperScreen(s_klipper, &s_audio); // DIP: recibe IKlipperClient& y AudioService*
static WiFiService     s_wifi;
static LedService      s_led(42, 1);

// Función de lectura serial interactiva bloqueante con timeout
static String readSerialLine() {
    String input = "";
    uint32_t startMs = millis();
    // Limpiar búfer
    while (Serial.available()) {
        Serial.read();
    }
    while (millis() - startMs < 45000) { // 45 segundos timeout
        if (Serial.available()) {
            char c = Serial.read();
            if (c == '\n' || c == '\r') {
                if (input.length() > 0) {
                    break;
                }
            } else if (c >= 32 && c <= 126) {
                input += c;
                Serial.write(c); // Eco
            } else if (c == 8 || c == 127) { // Retroceso
                if (input.length() > 0) {
                    input.remove(input.length() - 1);
                    Serial.print("\b \b");
                }
            }
        }
        delay(10);
    }
    Serial.println();
    input.trim();
    return input;
}

// ── Menú de pruebas por monitor serial ───────────────────────────────────────
static void printMenu() {
    Serial.println("\n========================================");
    Serial.println("  BASE_ES3C28P - Menu de configuracion");
    Serial.println("========================================");
    Serial.println("  [W] Configurar WiFi (escanear + conectar)");
    Serial.println("  [I] Configurar IP de Klipper");
    Serial.println("  [A] Probar Audio   (beep 1 kHz, 500 ms)");
    Serial.println("  [L] Cargar Pantalla G-CODES (Depurar UI)");
    Serial.println("  [P] Menu de cambio de pantalla (Depurar UI)");
    Serial.println("  [R] Menu de testeo del LED RGB");
    Serial.println("  [H] Mostrar este menu");
    Serial.println("========================================\n");
}

static void handleLedMenu() {
    Serial.println("\n── MENU DE TESTEO DE LED RGB ──────────");
    Serial.println("  [r] Rojo al maximo");
    Serial.println("  [v] Verde al maximo");
    Serial.println("  [a] Azul al maximo");
    Serial.println("  [t] Test de gradiente (arcoiris)");
    Serial.println("  [m] Regresar al menu principal");
    Serial.println("────────────────────────────────────────");

    bool inMenu = true;
    while (inMenu) {
        if (Serial.available()) {
            char c = Serial.read();
            if (c == '\r' || c == '\n') continue;

            switch (c) {
                case 'r': case 'R':
                    Serial.println("[LED] Encendiendo Rojo al maximo");
                    s_led.setRed();
                    break;
                case 'v': case 'V':
                    Serial.println("[LED] Encendiendo Verde al maximo");
                    s_led.setGreen();
                    break;
                case 'a': case 'A':
                    Serial.println("[LED] Encendiendo Azul al maximo");
                    s_led.setBlue();
                    break;
                case 't': case 'T':
                    Serial.println("[LED] Ejecutando test de gradiente...");
                    s_led.runGradientTest();
                    Serial.println("[LED] Test de gradiente completado");
                    break;
                case 'm': case 'M':
                    Serial.println("[LED] Regresando al menu principal.");
                    inMenu = false;
                    printMenu();
                    break;
                default:
                    Serial.printf("[LED] Entrada no valida: '%c'. Usa r, v, a, t, m\n", c);
                    break;
            }
        }
        delay(10);
    }
}

static void handleSerialCommand(char cmd) {
    switch (cmd) {


        case 'W': case 'w': {
            Serial.println("\n── CONFIGURACION WiFi ──────────────────");
            Serial.println("[WiFi] Deteniendo intentos de conexion para escanear...");
            WiFi.disconnect();
            delay(200); // Dar tiempo al driver para liberar el transceiver
            Serial.println("[WiFi] Escaneando redes...");
            WiFi.mode(WIFI_STA);
            int n = WiFi.scanNetworks();
            if (n < 0) {
                Serial.println("[WiFi] Error: El escaneo fallo o expiro. Reanudando conexion...");
                s_wifi.connect();
                break;
            }
            if (n == 0) {
                Serial.println("[WiFi] No se encontraron redes. Reanudando conexion...");
                s_wifi.connect();
                break;
            }
            Serial.printf("[WiFi] Redes encontradas: %d\n", n);
            for (int i = 0; i < n; i++) {
                Serial.printf("  %2d) %-32s  RSSI: %d dBm  %s\n",
                              i + 1,
                              WiFi.SSID(i).c_str(),
                              WiFi.RSSI(i),
                              (WiFi.encryptionType(i) == WIFI_AUTH_OPEN) ? "[Abierta]" : "[Protegida]");
            }
            Serial.println("\nSelecciona el numero de red (1-" + String(n) + ") o pulsa Enter para cancelar:");
            String selection = readSerialLine();
            if (selection.length() == 0) {
                Serial.println("[WiFi] Cancelado. Reanudando conexion...");
                WiFi.scanDelete();
                s_wifi.connect();
                break;
            }
            int idx = selection.toInt() - 1;
            if (idx < 0 || idx >= n) {
                Serial.println("[WiFi] Numero de red invalido. Reanudando conexion...");
                WiFi.scanDelete();
                s_wifi.connect();
                break;
            }
            String selectedSSID = WiFi.SSID(idx);
            WiFi.scanDelete(); // Liberar memoria del escaneo
 
            Serial.printf("[WiFi] Red seleccionada: %s\n", selectedSSID.c_str());
            Serial.println("Ingresa la contrasena para esta red y pulsa Enter:");
            String password = readSerialLine();
 
            Serial.println("[WiFi] Guardando credenciales y conectando...");
            s_wifi.loadCredentials(selectedSSID.c_str(), password.c_str());
            s_prefs.begin("klipper-pref", false);
            s_prefs.putString("wifi_ssid", selectedSSID);
            s_prefs.putString("wifi_pass", password);
            s_prefs.end();
            s_wifi.connect();
            break;
        }

        case 'I': case 'i': {
            Serial.println("\n── CONFIGURACION IP DE LA IMPRESORA ────");
            Serial.println("Ingresa la direccion IP de la impresora Moonraker (ej. 192.168.1.136):");
            String newIP = readSerialLine();
            if (newIP.length() > 0) {
                s_klipper.setIP(newIP.c_str());
                s_prefs.begin("klipper-pref", false);
                s_prefs.putString("klipper_ip", newIP);
                s_prefs.end();
            } else {
                Serial.println("[Klipper] Configuracion de IP cancelada.");
            }
            break;
        }

        case 'A': case 'a':
            Serial.println("\n── PRUEBA AUDIO ────────────────────────");
            s_audio.playTestTone(1000, 500);   // 1 kHz, 500 ms
            break;

        case 'R': case 'r':
            handleLedMenu();
            break;

        case 'L': case 'l': {
            Serial.println("\n── DEPURACION: CARGANDO PANTALLA G-CODES ────");
            if (ui_PANTALLA_G_CODES && ui_PANTALLA_G_CODES_screen_init) {
                _ui_screen_change(&ui_PANTALLA_G_CODES, LV_SCR_LOAD_ANIM_FADE_ON, 150, 0, &ui_PANTALLA_G_CODES_screen_init);
                Serial.println("[UI] Pantalla ui_PANTALLA_G_CODES cargada via comando serial.");
            } else {
                Serial.println("[UI] Error: ui_PANTALLA_G_CODES no inicializado o nulo.");
            }
            break;
        }

        case 'P': case 'p': {
            Serial.println("\n── MENU DE SELECCION DE PANTALLA ───────");
            Serial.println("  1) En Espera");
            Serial.println("  2) Imprimiendo");
            Serial.println("  3) Pausa");
            Serial.println("  4) Error");
            Serial.println("  5) Toolhead (Calibracion)");
            Serial.println("  6) Ajustes");
            Serial.println("  7) G-Codes");
            Serial.println("  8) Macros");
            Serial.println("  9) Confirmacion G-Codes");
            Serial.println(" 10) Exclusion de Objetos (Otros)");
            Serial.println("\nSelecciona el numero de pantalla (1-10) o pulsa Enter para cancelar:");
            
            String selection = readSerialLine();
            if (selection.length() == 0) {
                Serial.println("[UI] Cancelado.");
                break;
            }
            int option = selection.toInt();
            lv_obj_t** targetScr = nullptr;
            void (*initFunc)(void) = nullptr;
            const char* scrName = "";

            switch (option) {
                case 1:
                    targetScr = &ui_PANTALLA_EN_ESPERA;
                    initFunc = &ui_PANTALLA_EN_ESPERA_screen_init;
                    scrName = "EN ESPERA";
                    break;
                case 2:
                    targetScr = &ui_PANTALLA_IMPRIMIENDO;
                    initFunc = &ui_PANTALLA_IMPRIMIENDO_screen_init;
                    scrName = "IMPRIMIENDO";
                    break;
                case 3:
                    targetScr = &ui_PANTALLA_PAUSA;
                    initFunc = &ui_PANTALLA_PAUSA_screen_init;
                    scrName = "PAUSA";
                    break;
                case 4:
                    targetScr = &ui_PANTALLA_ERROR;
                    initFunc = &ui_PANTALLA_ERROR_screen_init;
                    scrName = "ERROR";
                    break;
                case 5:
                    targetScr = &ui_PANTALLA_TOOLHEAD;
                    initFunc = &ui_PANTALLA_TOOLHEAD_screen_init;
                    scrName = "TOOLHEAD";
                    break;
                case 6:
                    targetScr = &ui_PANTALLA_AJUSTES;
                    initFunc = &ui_PANTALLA_AJUSTES_screen_init;
                    scrName = "AJUSTES";
                    break;
                case 7:
                    targetScr = &ui_PANTALLA_G_CODES;
                    initFunc = &ui_PANTALLA_G_CODES_screen_init;
                    scrName = "G-CODES";
                    break;
                case 8:
                    targetScr = &ui_PANTALLA_MACROS;
                    initFunc = &ui_PANTALLA_MACROS_screen_init;
                    scrName = "MACROS";
                    break;
                case 9:
                    targetScr = &ui_PANTALLA_CONFIRMACION_G_CODES;
                    initFunc = &ui_PANTALLA_CONFIRMACION_G_CODES_screen_init;
                    scrName = "CONFIRMACION G-CODES";
                    break;
                case 10:
                    targetScr = &ui_PANTALLA_OTROS;
                    initFunc = &ui_PANTALLA_OTROS_screen_init;
                    scrName = "EXCLUSION OBJETOS (OTROS)";
                    break;
                default:
                    Serial.println("[UI] Opcion invalida.");
                    break;
            }

            if (targetScr && initFunc) {
                _ui_screen_change(targetScr, LV_SCR_LOAD_ANIM_FADE_ON, 150, 0, initFunc);
                Serial.printf("[UI] Cargando pantalla: %s...\n", scrName);
            }
            break;
        }

        case 'H': case 'h':
            printMenu();
            break;

        default:
            Serial.printf("[Main] Comando desconocido: '%c'. Pulsa H para el menu.\n", cmd);
            break;
    }
}

// ── setup() ──────────────────────────────────────────────────────────────────
void setup() {
    Serial.begin(115200);
    delay(100);  // Dar tiempo al CDC para conectar
    Serial.println("\n\n╔══════════════════════════════════════╗");
    Serial.println(  "║   BASE_ES3C28P  v1.0                 ║");
    Serial.println(  "║   Proyecto base SOLID — ESP32-S3     ║");
    Serial.println(  "╚══════════════════════════════════════╝\n");

    // 0. Cargar configuraciones guardadas de pantalla
    s_prefs.begin("klipper-pref", true);
    int savedBrightness = s_prefs.getInt("brightness", 70);
    uint32_t savedTimeoutMs = s_prefs.getUInt("timeout_ms", 60000);
    s_prefs.end();

    // 1. Display + LVGL + Táctil (Wire se inicia aquí)
    s_display.init(savedBrightness);
    s_display.setTimeoutMs(savedTimeoutMs);
    
    // Inicializar el decodificador PNG de LVGL
    extern void lv_png_init(void);
    lv_png_init();
    
    Serial.println("[Setup] Display + PNG Decoder OK");

    // 1b. LED RGB trasero
    s_led.init();
    Serial.println("[Setup] LED RGB OK");

    // 2. UI de Klipper (construye widgets LVGL)
    s_klipperScreen.build();
    Serial.println("[Setup] KlipperScreen construida");

    // FORZAR RENDERIZADO TEMPRANO: Dibujar la UI inmediatamente en la pantalla física
    // para evitar pantalla negra/congelada mientras se inician los demás servicios.
    s_display.tick();
    s_klipperScreen.tick();
    Serial.println("[Setup] Renderizado inicial forzado");

    // 3. Audio: codec ES8311 + I2S
    //    Wire ya iniciado por touch_init() dentro de DisplayManager::init()
    bool audioOk = s_audio.init(AMP_ENABLE_PIN, I2S_BCK, I2S_WS, I2S_DOUT, I2S_MCK);
    if (audioOk) {
        Serial.println("[Setup] Audio OK");
        // Sonido de bienvenida: Hola de Robot
        s_audio.playHolaRobot();
    } else {
        Serial.println("[Setup] AVISO: Audio no disponible");
    }

    // 4. Cargar configuraciones guardadas e iniciar WiFi
    s_prefs.begin("klipper-pref", true);
    String savedSSID = s_prefs.getString("wifi_ssid", "");
    String savedPass = s_prefs.getString("wifi_pass", "");
    String savedIP   = s_prefs.getString("klipper_ip", "192.168.1.136");
    s_prefs.end();

    if (savedIP.length() > 0) {
        s_klipper.setIP(savedIP.c_str());
    }

    WiFi.mode(WIFI_STA);
    if (savedSSID.length() > 0) {
        Serial.println("[Setup] Cargando WiFi desde Preferences...");
        s_wifi.loadCredentials(savedSSID.c_str(), savedPass.c_str());
        s_wifi.connect();
    } else if (kWifiSSID[0] != '\0') {
        Serial.println("[Setup] Cargando WiFi desde codigo fijo...");
        s_wifi.loadCredentials(kWifiSSID, kWifiPass);
        s_wifi.connect();
    } else {
        Serial.println("[Setup] WiFi: sin credenciales en Preferences ni main.cpp");
    }



    // 6. Menú serial
    printMenu();
    Serial.println("[Setup] ✓ LISTO — Iniciando loop()\n");
}

// ── loop() ───────────────────────────────────────────────────────────────────
void loop() {
    uint32_t now = millis();

    // 1. Procesar comandos del monitor serial
    if (Serial.available()) {
        char cmd = (char)Serial.read();
        // Ignorar CR/LF
        if (cmd != '\r' && cmd != '\n') {
            handleSerialCommand(cmd);
        }
    }

    // 2. Tick de servicios
    s_wifi.tick(now);
    s_klipper.tick(now);

    // 3. Tick de la UI:
    //    PRIMERO lv_timer_handler() para que LVGL procese el táctil,
    //    LUEGO KlipperScreen::tick() para leer el estado ya procesado por LVGL.
    s_display.tick();         // → lv_timer_handler() + indev polling
    s_klipperScreen.tick();   // → actualiza estado en la UI

    // 4. Ceder CPU al stack WiFi/FreeRTOS
    delay(5);
}
