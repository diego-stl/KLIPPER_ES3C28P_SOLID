# Bitácora de Proyecto - KLIPPER_ES3C28P_SOLID

Este proyecto implementa una interfaz de visualización y control portátil para impresoras 3D con Klipper utilizando la API del servidor Moonraker. Está construido sobre la estructura limpia y desacoplada **SOLID** de la placa de desarrollo **ESP32-S3 (ES3C28P)**.

## Características Clave
*   **KlipperService**: Cliente HTTP/WebSocket ligero y asíncrono para interactuar con la API Moonraker de Klipper. Permite consultar el estado de la impresora, temperaturas y progreso de impresión.
*   **KlipperScreen**: UI diseñada con LVGL v8 que muestra las lecturas de temperatura del extrusor (hotend) y cama caliente (bed), estado actual de la máquina (imprimiendo, lista, pausa) y progreso porcentual.
*   **Persistencia de Configuración**: Uso de `Preferences` de Arduino para almacenar de manera permanente la red Wi-Fi y la dirección IP de la impresora Moonraker, configurable de forma interactiva a través del puerto serie.

---

## Registro de Hitos

### [2026-06-11] - Versión 1.0.0
*   Creación del proyecto `KLIPPER_ES3C28P_SOLID` migrando la base de arquitectura limpia.
*   Implementación de `KlipperService` para conexión y consulta del estado de Moonraker en la red local.
*   Maquetado de la UI `KlipperScreen` (visualización de temperaturas, estados y progreso).
*   Configuración e integración del menú serial con soporte de entrada interactiva para configurar la red Wi-Fi y la IP de Klipper de manera persistente en la memoria flash (`Preferences`).

### [2026-06-11] - Versión 1.1.0 (11 Pantallas, Macros, G-codes y Confirmaciones)
*   **Optimización Táctil**: Ajuste en los tiempos de respuesta y filtros antirebote de toques accidentales tras suspender y despertar la pantalla.
*   **Estructura Completa de 11 Pantallas**:
    - Migración e integración de los archivos fuente de SquareLine Studio.
    - Soporte completo para navegación mediante barras superiores y botones de regreso en todas las pantallas.
    - Indicadores dinámicos unificados de WiFi y estado de Klipper/Moonraker en las 11 pantallas.
*   **Listado y Ejecución de G-codes**:
    - Conexión dinámica a la API de Moonraker para listar en tiempo real los archivos G-code de la impresora.
    - Diseño interactivo de filas con efecto de scroll horizontal automático para nombres de archivo largos.
    - Pantalla intermedia de confirmación antes de iniciar cualquier impresión.
*   **Macros Persistentes en NVS**:
    - Mapeo interactivo desde la UI para asignar nombres (etiquetas de botones) y comandos G-code a las macros.
    - Teclado integrado en pantalla para la entrada de texto.
    - Almacenamiento permanente en memoria flash (Preferences, namespace `"klipper-pref"`) para restaurar las configuraciones entre reinicios.
*   **Paneles de Confirmación para Acciones Críticas**:
    - **Parada de Emergencia**: Los botones "EMERG" en *Inicio*, *Imprimiendo* y *Pausa* ahora muestran una ventana modal con botones "SI" (despacha parada a Moonraker) y "NO" (cierra diálogo).
    - **Parada Dinámica (En Espera)**: Creación dinámica en runtime del panel de confirmación en la pantalla de *Espera*, con destrucción controlada del objeto (`lv_obj_del`) para evitar consumo innecesario de memoria y punteros inválidos.
    - **Cancelación de Impresión**: Confirmación modal en *Imprimiendo* y *Pausa* para evitar cancelar trabajos por error.
*   **Interruptor de Ajustes**:
    - Vinculación del nuevo interruptor "Notificaciones" en la pantalla de *Ajustes*, almacenando su estado de forma persistente en NVS.
*   **Limpieza de Variables**:
    - Reemplazo y actualización de referencias obsoletas (como el botón de pausa renombrado a `ui_BOTON_PAUSAR` e inactivación de botones removidos en la maquetación).

### [2026-06-12] - Versión 1.2.0 (Rediseño del Sistema de Macros y Menús Contextuales Dinámicos)
*   **Reducción de Pantallas (10 Pantallas)**: Eliminación completa de la pantalla obsoleta `PANTALLA_AGRUPAR_MACROS` y ajuste de los bucles y arreglos de diagnóstico en barra superior de 11 a 10 elementos para prevenir accesos fuera de rango.
*   **Menú Contextual de Grupo**:
    - Habilitación del evento de mantener presionado (Long Press) en los fondos de grupo (`ui_GRUPO_1`, `ui_GRUPO_2`, `ui_GRUPO_3`) para mostrar `ui_MENU_DE_GRUPO`.
    - **Nueva Macro**: Añadido dinámico de botones de macro con espaciado horizontal secuencial (desplazamiento X = -106 + macroIdx * 60) y enlace de callbacks de clic y pulsación larga.
    - **Editar Grupo**: Configuración de `ui_MENU_EDITAR_GRUPO` para renombrar el grupo e interactuar con la rueda de color `ui_Colorwheel1` (utilizando `lv_colorwheel_set_rgb` y `lv_colorwheel_get_rgb`).
*   **Menú Contextual de Macro**:
    - Al mantener oprimido cualquier botón de macro, se despliega `ui_MENU_EDITAR_MACRO` para editar la etiqueta del botón y el comando G-code correspondiente mediante un menú desplegable.
*   **Teclado Virtual Dinámico**:
    - Creación y enrutamiento en tiempo de ejecución de un teclado virtual LVGL en pantalla cuando cualquiera de los cuadros de texto es enfocado, el cual se oculta limpiamente al aplicar o cancelar los cambios.
    - **Ocultación automática al presionar fuera**: Se añadió la lógica de interceptación a nivel de pantalla (`_onScreenClick`) para ocultar de manera automática el teclado si se detecta una pulsación en cualquier elemento que no sea el teclado, sus teclas secundarias o las propias áreas de entrada de texto.
*   **Persistencia Completa en NVS**:
    - Almacenamiento en `Preferences` para nombres y colores hexadecimales de grupos, cantidad de macros en cada grupo, y comandos/etiquetas de macros individuales, restaurando el estado exacto de la UI al reiniciar.
*   **Simplificación en Espera**:
    - Reemplazo del panel dinámico de parada de emergencia en la pantalla de *Espera* por el panel estático `ui_MENSAJE_CONFIRMAR_EMERGENCIA4` provisto en el nuevo export de SquareLine.

### [2026-06-12] - Versión 1.3.0 (Simplificación de Macros con Roller, Nuevas Pantallas M y Otros)
*   **Actualización General de Pantallas (12 Pantallas)**:
    - Integración de los nuevos archivos de interfaz de SquareLine Studio.
    - Incremento del número de pantallas activas con barra superior de 10 a 12 (añadiendo la pantalla M y Otros).
    - Actualización de los bucles y arreglos de diagnóstico en barra superior (`_statusLabels` y `_connectionDots`) a 12 elementos.
*   **Simplificación del Sistema de Macros**:
    - Eliminación del sistema complejo de grupos, menús contextuales y asignación de macros individuales.
    - Incorporación de un control tipo Roller (`ui_Roller1`) que unifica todas las macros leídas dinámicamente desde Klipper (Moonraker) unidas mediante saltos de línea (`\n`).
    - Botón "Mandar" (`ui_BOTON_MANDAR_MACRO`) que ejecuta inmediatamente la macro seleccionada en el Roller a través del cliente Moonraker.
*   **Nueva Pantalla M (`ui_PANTALLA_M`)**:
    - Accesada desde el botón "M" (`ui_BOTON_PANTALLA_M`, anteriormente botón "X") en la pantalla de Inicio.
    - Contiene un botón grande de espera (`ui_Button_2`) para regresar a Inicio.
*   **Nueva Pantalla Otros (`ui_PANTALLA_OTROS`)**:
    - Accesada mediante los botones `ui_boton_gcodes1` (anteriormente LEDS en la pantalla de Espera) y `ui_boton_gcodes3` (anteriormente OTHER en la pantalla de Imprimiendo).
    - Proporciona navegación de regreso a las pantallas dinámicas correspondientes a través de `ui_pantalla_anterior9`.
*   **Limpieza de NVS**:
    - Se depuraron todas las referencias y almacenamiento de configuraciones persistentes (NVS) de grupos, colores y macros de la versión anterior, ya que las macros ahora se obtienen dinámicamente de Moonraker y se listan en el Roller.
*   **Estabilidad y Compilación**:
    - Verificación y corrección de las declaraciones obsoletas y compilación exitosa bajo PlatformIO.
*   **Corrección de Flujos de Transición de Pantallas**:
    - **Macros**: Se anuló el callback de SquareLine por defecto (`ui_event_BOTON_MANDAR_MACRO` y `ui_event_BOTON_CANCELAR_`) que forzaba la transición a la pantalla de G-codes. Ahora, al mandar una macro, esta se ejecuta y el flujo regresa a la pantalla dinámica activa de forma automática.
    - **Ajustes**: Se incorporó el guardado del estado previo (`_settingsPrevScreen`) antes de ingresar a la pantalla de Ajustes (desde Inicio, Espera o Imprimiendo), permitiendo que el botón regresar retorne a la pantalla origen correspondiente en lugar de forzar siempre el estado dinámico.
