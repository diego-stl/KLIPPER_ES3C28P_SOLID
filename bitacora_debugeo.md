# Bitácora de Depuración — KLIPPER_ES3C28P_SOLID

---

### [2026-06-14 / Paso #1]: Inicialización de la Bitácora y Análisis Estructural
* **Problema Detectado:** Fase inicial. Ningún bug específico ha sido reportado por el usuario todavía. Se realiza el análisis de arquitectura y hardware de la placa ES3C28P.
* **Análisis Técnico:**
  1. **ILI9341V vía SPI:** Configurado a 40 MHz (`SPI_FREQUENCY=40000000`) en el puerto HSPI. El pin de reset `TFT_RST` está mapeado a `-1` (conectado al pin `EN` del ESP32-S3). El búfer de LVGL se definió como `static lv_color_t s_buf1[kBufPixels]` (`kBufPixels = 320 * 24`), ocupando ~15.36 KB en la memoria SRAM interna, lo cual previene la penalización de ancho de banda al usar PSRAM externa.
  2. **Retroiluminación (GPIO 45):** Es un pin de *strapping* de voltaje del chip (`VDD_SPI`). Se inicializa con `ledcSetup` y `ledcAttachPin` en runtime para control PWM de brillo, asegurando que no interfiera en el arranque.
  3. **Bus I2C Compartido:** El panel táctil FT6336 y el códec de audio ES8311 comparten los pines `SDA = GPIO 16` y `SCL = GPIO 15`. Es crucial asegurar que las lecturas del panel táctil y las transmisiones de control del códec de audio compartan la misma instancia de `Wire` y no causen bloqueos en el bus.
  4. **Conectividad Klipper/Moonraker:** Implementada mediante HTTP/WebSockets asíncronos en `KlipperService` con colas circulares para el envío de G-codes.
* **Acciones Tomadas / Solución Propuesta:**
  1. Mapeo de la estructura del firmware y verificación de archivos clave de inicialización.
  2. Inicialización del archivo de bitácora en la raíz del espacio de trabajo.
  3. Esperar a que el usuario indique el problema o bug específico que se experimenta (ej. fallos en pantalla, bloqueos al reproducir audio, fallas al enviar comandos G-code, desconexiones, etc.) para registrarlo en el Paso #2.
* **Estado:** Resuelto.

---

### [2026-06-14 / Paso #2]: Resolución de Bloqueos de Interfaz y Confirmaciones Reincidentes
* **Problema Detectado:**
  1. **Congelamientos de la UI:** Al perder la conexión con Moonraker, la pantalla se congela o experimenta lag excesivo. Las macros tardan en cargar pausando toda la interfaz de usuario.
  2. **Confirmaciones Reincidentes:** Al presionar y confirmar "Parada de Emergencia" o "Cancelar Impresión", la acción se envía pero los carteles emergentes no desaparecen y vuelven a mostrarse incorrectamente más adelante.
* **Análisis Técnico:**
  1. **Llamadas Síncronas en Loop:** Las peticiones de ping de `KlipperService::tick()`, el procesamiento de la cola de G-codes y la carga de macros en `fetchKlipperMacros()` realizaban llamadas `HTTPClient::GET()` y `POST()` síncronas en el hilo del loop de Arduino. Al fallar la red, el timeout de conexión de lwIP bloqueaba el renderizado de la UI de LVGL.
  2. **Punteros nulos en user_data:** Los callbacks `_onEmergStopClick` y `_onCancelPrintClick` esperaban un puntero al panel en `user_data` para ocultarlo usando `lv_obj_add_flag(panel, LV_OBJ_FLAG_HIDDEN)`. Sin embargo, en `build()`, las llamadas de registro de eventos pasaban `nullptr`, por lo que el estado de visibilidad del panel de confirmación nunca se modificaba al presionar confirmación.
* **Acciones Tomadas / Solución Propuesta:**
  1. **Diseño Multihilo Seguro:** Incorporamos un `std::mutex` en `KlipperService` y bloqueamos todos los accesos de lectura/escritura a variables de estado críticas con `std::lock_guard` para prevenir condiciones de carrera.
  2. **Tareas en Background (FreeRTOS):**
     * Migramos el ping a `_pingKlipperAsync()` que arranca una tarea en el núcleo 0.
     * Implementamos `_runQueueProcessor()` para procesar la cola de comandos G-code asíncronamente en segundo plano con intervalos de 150 ms sin bloquear.
     * Modificamos `fetchKlipperMacros()` para cargar la lista de macros asíncronamente.
  3. **Corrección de Eventos e Inicialización de UI:**
     * En `build()`, ocultamos explícitamente todos los carteles de confirmación al iniciar.
     * Modificamos el registro de eventos de confirmación para pasar el panel de confirmación respectivo como `user_data` (p. ej., `ui_MENSAJE_CONFIRMAR_CANCELAR` para `ui_CANCELAR_`).
     * Modificamos `_onGoToMacrosClick` para vaciar el roller a "Cargando macros..." e invocar la carga asíncrona, refrescando el Roller mediante `tick()` sólo cuando `hasMacrosUpdated()` sea verdadero.
* **Estado:** Resuelto.

---

### [2026-06-14 / Paso #3]: Filtrado de Micro-desconexiones con Moonraker
* **Problema Detectado:** Falsos negativos aleatorios de la conexión con Klipper. El indicador visual de conexión parpadea entre rojo (desconectado) y verde (conectado) debido a errores HTTP `-11` (timeout de lectura).
* **Análisis Técnico:** El timeout actual en `_pingKlipperInternal()` de 800ms es muy restrictivo y susceptible a fluctuaciones en redes Wi-Fi o congestión en el servidor. Al fallar un único ping, `_connected` pasaba a `false` inmediatamente sin debouncing.
* **Acciones Tomadas / Solución Propuesta:**
  1. Aumentar el timeout de conexión y lectura del ping de 800ms a 1500ms en el `HTTPClient` principal, y a 1000ms en el `/printer/info`.
  2. Implementar filtrado por histéresis: mantener `_connected = true` en pings fallidos aislados y declarar desconexión (`_connected = false` y cambio a estado offline en UI) únicamente tras acumular 3 fallos consecutivos (`_consecutiveFailures >= 3`).
* **Estado:** Resuelto.

---

### [2026-06-15 / Paso #4]: Solución a Fallos de Reconexión Wi-Fi tras Reinicio Rápido (Warm Reset)
* **Problema Detectado:** Al reiniciar rápidamente el dispositivo (warm reset), este entra en un estado donde no puede reconectarse a la red Wi-Fi. Solo reconecta tras mantener presionado el botón físico de reset durante 5 segundos o más.
* **Análisis Técnico:**
  1. **Falta de reinicio de la radio (RF):** En un reinicio rápido, el transceptor RF de la placa o el punto de acceso conservan la sesión de MAC anterior en estado colgado. Iniciar `WiFi.begin()` directamente sobre este estado genera rechazos de asociación.
  2. **Ausencia de reintento activo por software:** Una vez que el primer intento de conexión de `WiFiService` falla por timeout, la bandera `_connecting` se limpia a `false` y el firmware no realiza reintentos adicionales de forma activa, quedando desconectado de forma indefinida.
* **Acciones Tomadas / Solución Propuesta:**
  1. **Apagado y Ciclo de Radio:** Modificar `WiFiService::connect()` para apagar físicamente la radio usando `WiFi.disconnect(true, false)` y añadir un retardo de `100 ms` antes de levantar `WIFI_STA` y llamar a `WiFi.begin()`. Esto limpia los registros internos del módulo de radio del ESP32-S3 y destruye sesiones previas colgadas.
  2. **Reconexión Activa Periódica:** Modificar `WiFiService::tick()` para que, si no se está conectado ni conectando, y hay credenciales cargadas, intente reconectarse cada `kReconnectIntervalMs` (30 segundos) de manera activa.
* **Estado:** Resuelto.

---

### [2026-06-15 / Paso #5]: Persistencia de Ajustes de Brillo y Timeout de Pantalla
* **Problema Detectado:** Los cambios de brillo y tiempo de apagado (timeout) de la pantalla no se guardan tras reiniciar la placa (vuelven a 70% y 1 minuto respectivamente).
* **Análisis Técnico:**
  1. En `KlipperScreen.cpp`, los callbacks `_onBrightnessSliderChange` y `_onTimeoutRollerChange` solo aplican los cambios en tiempo de ejecución a la instancia de `DisplayManager`, sin invocar a `Preferences` para guardarlos en NVS de forma persistente.
  2. Al arrancar, `main.cpp` inicializa el display llamando a `s_display.init(70)` (brillo hardcodeado a 70%), ignorando NVS. Asimismo, el Roller de selección de tiempo no inicializa su posición física basándose en el valor cargado.
* **Acciones Tomadas / Solución Propuesta:**
  1. **Inicialización en Boot (main.cpp):** Modificamos `setup()` para abrir el namespace `"klipper-pref"` de `Preferences` y recuperar `brightness` (por defecto 70) y `timeout_ms` (por defecto 60000 ms). Se pasan estos valores en la inicialización de `s_display`.
  2. **Callbacks Optimizados (KlipperScreen.cpp):**
     * **Brillo (Slider):** Registramos el slider para `LV_EVENT_ALL`. La actualización física del brillo se hace en tiempo real con `LV_EVENT_VALUE_CHANGED` (suave y sin lag). La escritura en `Preferences` se realiza únicamente al finalizar el arrastre (`LV_EVENT_RELEASED` o `LV_EVENT_PRESS_LOST`), protegiendo la vida útil del almacenamiento flash y eliminando la latencia en la pantalla.
     * **Tiempo de Apagado (Roller):** Al modificarse el Roller (`LV_EVENT_VALUE_CHANGED`), se calcula y guarda el valor en milisegundos (`timeout_ms`) en Preferences.
  3. **Restauración del Roller (KlipperScreen.cpp):** En `build()`, si la pantalla se inicializa, leemos el valor actual de `getTimeoutMs()` de `DisplayManager` y seleccionamos dinámicamente el índice equivalente (0 para 1 min, 1 para 5 min, 2 para 10 min) en el roller `ui_ROLLER_DE_ESPERA_PARA_APAGAR_PWM`.
* **Estado:** Resuelto.
