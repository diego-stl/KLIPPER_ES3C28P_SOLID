# Funcionamiento del Sistema de Audio y Sonido (Paso a Paso)

Este documento detalla el flujo de ejecución completo del subsistema de sonido en el proyecto **KLIPPER_ES3C28P_SOLID**, explicando cómo interactúan el procesador ESP32-S3, el bus de audio I2S, el chip codec ES8311 y la interfaz visual.

---

## 1. Definición de Pines y Hardware
El sonido se produce gracias a un hardware dedicado conectado al ESP32-S3 de la siguiente manera (definidos en [main.cpp](file:///d:/proyectos/esp32s3%20display%20ES3C28P/KLIPPER_ES3C28P_SOLID/src/main.cpp)):
*   `AMP_ENABLE_PIN` (GPIO 1): Señal de habilitación para el chip amplificador físico (activo en `LOW`).
*   `I2S_MCK` (GPIO 4): Master Clock (reloj maestro para sincronización del codec).
*   `I2S_BCK` (GPIO 5): Bit Clock (reloj para cada bit de datos).
*   `I2S_WS` (GPIO 7): Word Select / LRCK (reloj indicador de canal izquierdo/derecho).
*   `I2S_DOUT` (GPIO 8): Data Out (salida de flujo de datos seriales hacia el codec).

---

## 2. Inicialización en el Arranque (Setup)
Durante la secuencia de inicio de la placa en `setup()`:
1.  **Activación del Amplificador**: 
    Se configura `AMP_ENABLE_PIN` como salida digital y se escribe `LOW` para habilitar el amplificador de audio integrado.
2.  **Configuración I2C del Codec ES8311**:
    El servicio de audio utiliza el bus I2C Wire ya activo para comunicarse con el chip ES8311. Se configura la frecuencia de trabajo `MCLK` (Frecuencia de Muestreo $\times$ 256) y el `Sample Rate` (44.1 kHz por defecto). Se llama a `es8311_init()` para preparar sus registros internos, se configura el volumen por defecto a `70` (`es8311_voice_volume_set`) y se desactiva la entrada del micrófono.
3.  **Configuración del Periférico I2S en ESP32-S3**:
    Se configuran los parámetros del driver I2S nativo de Espressif en modo Master y Transmisor (TX), audio estéreo de 16 bits y 8 búferes DMA de 256 bytes de longitud. Se instalan los controladores del puerto `I2S_NUM_0` y se le asignan los pines GPIO correspondientes (`mck`, `bck`, `ws` y `dout`).
4.  **Tono de Confirmación Inicial (Hola Robot)**:
    Al completarse la inicialización, en lugar de un tono estático, se llama a `s_audio.playHolaRobot()` para producir una melodía agradable de bienvenida.

---

## 3. Generación y Síntesis de Ondas Senoidales
El sistema no utiliza archivos binarios pesados (como WAV o MP3); en su lugar, calcula matemáticamente la forma de la onda en tiempo real mediante funciones trigonométricas.

### A. Tono Único (`playTestTone`)
1.  Calcula el número total de muestras necesarias multiplicando el tiempo en segundos por la frecuencia de muestreo de 44.1 kHz.
2.  Prepara la amplitud de la señal (establecida al 30% del máximo valor de 16 bits con signo para no saturar ni dañar el parlante).
3.  Utiliza un búfer de trabajo estéreo temporal de 256 frames (512 muestras en total, alternando canal Izquierdo y Derecho).
4.  Llena recursivamente el búfer calculando: 
    $$s(t) = \text{amplitud} \times \sin(2\pi \times f \times t)$$
5.  Envía el bloque al bus mediante la función `i2s_write()`, la cual bloquea la ejecución momentáneamente (`portMAX_DELAY`) hasta que los búferes DMA correspondientes lo transmitan al codec.

### B. Barridos de Frecuencia (`playSweep`)
Permite generar efectos de sonido más sofisticados y dinámicos (chirp/sweep):
1.  Calcula el valor de la muestra en cada instante $t$ utilizando la fórmula matemática del ángulo para una frecuencia variable lineal:
    $$\text{fase}(t) = 2\pi \times \left( f_{\text{inicio}} \times t + \frac{f_{\text{fin}} - f_{\text{inicio}}}{2 \times \text{duración}} \times t^2 \right)$$
2.  Sintetiza la muestra con la función $\sin(\text{fase})$ y la envía a través de `i2s_write()` de la misma forma que el tono continuo.

---

## 4. Catálogo de Sonidos del Sistema

El sistema implementa los siguientes sonidos dinámicos detallados a continuación:

### A. Sonido de Click Táctil (`playClickSuave`)
*   **Comportamiento**: Un barrido descendente ultra rápido de 1200 Hz a 700 Hz que dura únicamente 15 ms.
*   **Propósito**: Simula un "chasquido" o respuesta física de interruptor al tocar cualquier parte de la pantalla táctil de forma no molesta.
*   **Flujo paso a paso**:
    1. Llama a `playSweep(1200, 700, 15)`.
    2. Ejecuta `i2s_zero_dma_buffer` para limpiar ruidos de cola del bus I2S.

### B. Encendido de Sistema (`playHolaRobot`)
*   **Comportamiento**: Un arpegio clásico tipo *chiptune* de 3 notas consecutivas y un barrido ascendente futurista final.
*   **Notas**: Do5 (523 Hz, 60 ms), Mi5 (659 Hz, 60 ms), Sol5 (784 Hz, 60 ms) y un barrido de Sol5 (784 Hz) hasta 1800 Hz durante 120 ms.
*   **Propósito**: Indica cibernéticamente que el sistema se ha encendido correctamente.

### C. Inicio de Impresión (`playAlegreStart`)
*   **Comportamiento**: Una melodía ascendente, enérgica y brillante compuesta de tres fases de barrido consecutivas.
*   **Fases**:
    1. Barrido de 600 Hz a 900 Hz durante 80 ms.
    2. Silencio corto de 20 ms.
    3. Barrido de 900 Hz a 1400 Hz durante 80 ms.
    4. Barrido final agudo sostenido de 1400 Hz a 1800 Hz durante 150 ms.
*   **Propósito**: Alerta sonora alegre de que un trabajo de impresión ha comenzado.

### D. Impresión Pausada (`playInformativoPaused`)
*   **Comportamiento**: Dos tonos estables y armónicos descendentes que simulan el sonido neutro de advertencia de un aeropuerto.
*   **Notas**: Tono estable La5 (880 Hz durante 120 ms), silencio intermedio de 40 ms y tono de quinta descendente Mi5 (660 Hz durante 160 ms).
*   **Propósito**: Informa de forma sutil al usuario que la impresión se encuentra pausada.

### E. Impresión Cancelada (`playTristeCancelled`)
*   **Comportamiento**: Un barrido continuo descendente que va perdiendo fuerza simulando desánimo (efecto "womp-womp").
*   **Fases**: Barrido descendente largo de 400 Hz a 180 Hz durante 350 ms, seguido de un micro silencio de 10 ms y una caída final de 180 Hz a 120 Hz de 250 ms.
*   **Propósito**: Alerta sonora de decepción ante la cancelación de un trabajo.

### F. Alerta por Error (`playAlertaError`)
*   **Comportamiento**: Tono oscilante, estridente y agresivo que repite 3 veces ciclos rápidos de subida y bajada brusca.
*   **Efecto**: Tres iteraciones de un barrido descendente (1500 Hz a 900 Hz, 70 ms) y un barrido ascendente (900 Hz a 1500 Hz, 70 ms).
*   **Propósito**: Alerta crítica ante estados de apagado, desconexión del MCU o fallos de Klipper.

---

## 5. Integración con el Táctil e Interfaz de Usuario
El sonido se integra directamente con la interacción en pantalla y la lógica de negocio de la siguiente forma:

### A. Feedback Táctil Universal (Clicks)
1.  En `KlipperScreen::build()`, se localiza el controlador del dispositivo de entrada táctil registrado en LVGL mediante `lv_indev_get_next(nullptr)`.
2.  Se asigna la función `_onIndevFeedback` a la propiedad `feedback_cb` de la estructura del controlador del táctil (`indev->driver->feedback_cb`).
3.  Cada vez que LVGL procesa un toque y dispara un evento de click (`LV_EVENT_CLICKED`) sobre cualquier widget en pantalla, la función `_onIndevFeedback` intercepta el evento y llama a `s_instance->_audio->playClickSuave()`.
4.  El usuario recibe retroalimentación sonora inmediata y suave en cada click.

### B. Alertas de Estado Dinámicas (cambios de Klipper)
1.  En el bucle `KlipperScreen::tick()`, se monitorea periódicamente el estado de Klipper (`state`).
2.  Si `state` difiere de `_lastState` (y ya existe un estado previo registrado):
    *   Si `state` es `"printing"`, se reproduce `playAlegreStart()`.
    *   Si `state` es `"paused"` y el estado anterior era `"printing"`, se reproduce `playInformativoPaused()`.
    *   Si `state` es `"cancelled"`, se reproduce `playTristeCancelled()`.
    *   Si `state` es `"error"` o `"shutdown"`, se reproduce `playAlertaError()`.
    *   Para cualquier otra transición de estado, se reproduce el tono estándar `playAgradableBeep()`.
