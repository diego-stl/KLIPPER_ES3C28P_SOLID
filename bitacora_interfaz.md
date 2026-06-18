# Bitácora de Interfaz — KLIPPER_ES3C28P_SOLID

Este archivo registra el historial de modificaciones visuales, optimizaciones de experiencia de usuario (UX) y el estado de sincronización entre SquareLine Studio y el código fuente de Visual Studio Code para la pantalla de control de Klipper.

---

### [2026-06-14 / Paso #1]: Inicialización de la Bitácora y Alineación de Diseño
...
* **Estado:** Resuelto.

---

### [2026-06-14 / Paso #2]: Propuesta y Definición del Rediseño Visual (Aesthetics & UX Upgrade)
...
* **Estado:** Resuelto.

---

### [2026-06-14 / Paso #3]: Rediseño de las Pantallas de Espera e Imprimiendo
...
* **Estado:** Resuelto.

---

### [2026-06-14 / Paso #4]: Optimización de Retroceso en Toolhead (Gestos y Botón Táctil)
...
* **Estado:** Resuelto.

---

### [2026-06-14 / Paso #5]: Prevención de Acciones Accidentales durante Gestos/Arrastres
...
* **Estado:** Resuelto.

---

### [2026-06-14 / Paso #6]: Rediseño de la Pantalla de Calibración / Toolhead (D-Pad y Rollers)
* **Objetivo de Diseño/UX:** Mejorar la usabilidad de la pantalla de calibración. Se incrementará el área táctil de las flechas de movimiento X/Y/Z y la separación del botón "Home" central para evitar toques erróneos. Se agruparán los controles en tarjetas Satin Dark unificadas y se adaptará el estilo de los rollers de selección de temperatura para una estética integrada.
* **Análisis Técnico (LVGL & SquareLine):**
  1. **Estructura:** La pantalla se divide en un contenedor de temperatura/presets a la izquierda (`ui_impresion6` o similar) y un contenedor de movimiento a la derecha (`ui_botonera6` o similar).
  2. **D-pad:** Modificación de coordenadas (X, Y) y tamaños (W, H) de los botones de flecha y Home en runtime, separándolos adecuadamente (>5px de margen) y agrandando el área de toque.
  3. **Rollers:** Estilización de `ui_Roller2` y `ui_Roller3` con fondos Satin Dark y color de acento naranja para el elemento seleccionado.
* **Cambios en Código / Implementación:**
  1. Análisis de los widgets de la pantalla en `ui_PANTALLA_TOOLHEAD.c`.
  2. Inyección de estilos y reposicionamiento del D-pad en `_applyPremiumStyling()`.
* **Estado:** Resuelto.
* **Detalle:** Se implementaron las modificaciones programáticas de estilos de tarjetas, diseño de Rollers (con acentos naranja y azul), y se reestructuró la cuadrícula del D-pad XY y Z-Pad con botones de 32x32px y un espacio de seguridad de 5px. Compilación exitosa en PlatformIO.

---

### [2026-06-15 / Paso #7]: Rediseño de las Pantallas de G-Codes y Macros (Lista y Roller)
* **Objetivo de Diseño/UX:** Integrar las pantallas de listado de archivos G-code y ejecución de Macros al tema Satin Dark. Se busca mejorar la legibilidad y ofrecer un feedback visual inmediato al pulsar las filas de archivos o rodillos de selección, manteniendo la tipografía y colores consistentes.
* **Análisis Técnico (LVGL & SquareLine):**
  1. **G-Codes:** Estilización de `ui_SELECCION_GCODE` como tarjeta Satin Dark principal, y rediseño dinámico de filas (`row`) en `_refreshGcodeFilesList` agregando feedback de estado presionado (`LV_STATE_PRESSED`) naranja.
  2. **Macros:** Estilización de `ui_botonera7` como tarjeta Satin Dark contenedora, el rodillo `ui_Roller1` con selección en azul acento (`#0288D1`), y el botón `ui_BOTON_MANDAR_MACRO` en verde éxito.
* **Cambios en Código / Implementación:**
  1. Extracción de `styleRoller` a nivel de ámbito superior en `_applyPremiumStyling()`.
  2. Inyección de estilos y feedback en `_refreshGcodeFilesList()` y final de `_applyPremiumStyling()`.
* **Estado:** Resuelto.
* **Detalle:** Estilizado del listado dinámico de G-Codes con feedback táctil naranja, rediseño de rodillo de macros en azul acento y botón Mandar en verde. Compilación verificada exitosamente.

---

### [2026-06-15 / Paso #8]: Rediseño de la Pantalla de Ajustes (Brillo, Sonido y Switch LED)
* **Objetivo de Diseño/UX:** Rediseñar la pantalla de Ajustes implementando una alineación horizontal simétrica en cuadrícula (Labels a la izquierda con padding de 20px, y controles a la derecha alineados a -20px). Además, se agrega un switch táctil para la Iluminación LED.
* **Análisis Técnico (LVGL & SquareLine):**
  1. **Alineación:** Reconfiguración de coordenadas de labels (`ui_BRILLO`, `ui_ESPERA_PARA_APAGAR_PWM`, `ui_Label13`) a `LV_ALIGN_LEFT_MID` con `x = 20`, y controles (`ui_SLIDER_BRILLO`, `ui_ROLLER_DE_ESPERA_PARA_APAGAR_PWM`, `ui_Switch1`) a `LV_ALIGN_RIGHT_MID` con `x = -20`.
  2. **Estilizado:** Slider de brillo con pista oscura e indicador naranja. Rodillo en azul acento. Switches con fondo Satin Dark y verde éxito (`#00A846`) al activarse.
  3. **Control LED:** Creación dinámica en runtime de `labelLED` y `switchLED` en la fila inferior (`Y = 60`) de la tarjeta.
* **Cambios en Código / Implementación:**
  * Modificación de la función `_applyPremiumStyling()` en `KlipperScreen.cpp` para reubicar, rediseñar y añadir los controles de ajustes.
* **Estado:** Resuelto.
* **Detalle:** Alineación perfecta en cuadrícula de 5 filas espaciadas a 34px (Brillo, Apagado de pantalla, Sonido de notificaciones, Luz LED y Sonido de interfaz). Búsqueda y estilización dinámica de `_switchInterface` y fix en el texto de luz LED para omitir acentos no soportados por la fuente. Compilación verificada con éxito.

---

### [2026-06-15 / Paso #9]: Rediseño de Exclusión de Objetos (Exclude Objects)
* **Objetivo de Diseño/UX:** Renombrar los botones "OTHER" a "EXCLUDE" en las pantallas de Espera e Imprimiendo para reflejar correctamente su función. Rediseñar la pantalla de Exclusión de Objetos utilizando el sistema de diseño premium, reemplazando los fondos de lista y cajas de cama por bordes indicadores de colores según estado.
* **Análisis Técnico (LVGL & SquareLine):**
  1. **Renombrado:** Modificación de `ui_LEDS` y `ui_LEDS2` a "EXCLUDE" en `_applyPremiumStyling()`.
  2. **Estilizado de Pantalla:** Barra superior, título "EXCLUDE OBJECTS", y contenedor `ui_botonera8` configurados en Satin Dark.
  3. **Lista y Canvas Preview:** Botones de lista con altura de 26px. Estilos basados en bordes: rojo `#D50000` para cancelado, verde `#00A846` para activo, naranja `#FF6D00` para seleccionado y gris `#2D384E` para default.
* **Cambios en Código / Implementación:**
  * Modificación de `_refreshExcludeObjectsList()`, `_drawExcludeCanvas()`, y final de `_applyPremiumStyling()` en `KlipperScreen.cpp`.
* **Estado:** Resuelto.
* **Detalle:** Botones de acceso renombrados a EXCLUDE. Estilizado de la lista y el canvas de cama utilizando bordes indicadores de color de manera coherente. Compilación exitosa.


