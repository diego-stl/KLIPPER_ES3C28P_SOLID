#include "KlipperService.h"
#include <WiFi.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <vector>
#include <algorithm>

KlipperService::KlipperService(const char* ip, const char* port) {
    strncpy(_ip, ip, sizeof(_ip) - 1);
    _ip[sizeof(_ip) - 1] = '\0';
    strncpy(_port, port, sizeof(_port) - 1);
    _port[sizeof(_port) - 1] = '\0';
    _selThumbnailPNG = nullptr;
    _selThumbnailSize = 0;
}

void KlipperService::sendGCode(const String& gcode) {
    {
        std::lock_guard<std::mutex> lock(_dataMutex);
        if (_count >= KLIPPER_QUEUE_LEN) {
            Serial.println("[Klipper] Error: Cola de comandos llena.");
            return;
        }
        _queue[_writeIdx] = gcode;
        _writeIdx = (_writeIdx + 1) % KLIPPER_QUEUE_LEN;
        _count++;
        Serial.printf("[Klipper] Comando GCode encolado: %s\n", gcode.c_str());
    }
    _startQueueTaskIfNeeded();
}

void KlipperService::emergencyStop() {
    Serial.println("[Klipper] Parada de Emergencia Iniciada!");
    // Enviar en background para evitar bloquear
    xTaskCreatePinnedToCore(
        [](void* pvParameters) {
            KlipperService* self = (KlipperService*)pvParameters;
            self->_sendPost("/printer/emergency_stop", "");
            vTaskDelete(NULL);
        },
        "klipper_emerg_task",
        4096,
        this,
        1,
        NULL,
        0
    );
}

bool KlipperService::_sendPost(const String& path, const String& payload) {
    if (WiFi.status() != WL_CONNECTED) {
        return false;
    }

    String url;
    {
        std::lock_guard<std::mutex> lock(_dataMutex);
        url = "http://" + String(_ip) + ":" + String(_port) + path;
    }

    HTTPClient client;
    client.begin(url);
    client.setTimeout(1000); // 1 segundo max para respuesta a comandos

    int code;
    if (payload.length() > 0) {
        client.addHeader("Content-Type", "application/json");
        code = client.POST(payload);
    } else {
        code = client.POST("");
    }
    client.end();

    if (code < 200 || code >= 300) {
        Serial.printf("[Klipper] POST %s fallo con codigo: %d\n", path.c_str(), code);
    }

    return (code >= 200 && code < 300);
}

void KlipperService::_startQueueTaskIfNeeded() {
    if (_processingQueue) return;
    _processingQueue = true;

    xTaskCreatePinnedToCore(
        [](void* pvParameters) {
            KlipperService* self = (KlipperService*)pvParameters;
            self->_runQueueProcessor();
            self->_processingQueue = false;
            vTaskDelete(NULL);
        },
        "klipper_queue_task",
        8192,
        this,
        1,
        NULL,
        0
    );
}

void KlipperService::_runQueueProcessor() {
    while (true) {
        String gcode;
        {
            std::lock_guard<std::mutex> lock(_dataMutex);
            if (_count == 0) {
                break; // Cola vacía, salir de la tarea
            }
            gcode = _queue[_readIdx];
            _readIdx = (_readIdx + 1) % KLIPPER_QUEUE_LEN;
            _count--;
        }

        JsonDocument doc;
        doc["script"] = gcode;
        String payload;
        serializeJson(doc, payload);

        bool success = _sendPost("/printer/gcode/script", payload);

        {
            std::lock_guard<std::mutex> lock(_dataMutex);
            if (success) {
                _connected = true;
            } else {
                Serial.println("[Klipper] Error al enviar comando de la cola (descartado).");
                _connected = false;
            }
        }

        // Esperar 150 ms cediendo CPU al planificador de FreeRTOS
        vTaskDelay(pdMS_TO_TICKS(150));
    }
}

void KlipperService::_processQueue() {
    _startQueueTaskIfNeeded();
}

void KlipperService::_pingKlipperAsync() {
    if (WiFi.status() != WL_CONNECTED) {
        std::lock_guard<std::mutex> lock(_dataMutex);
        _connected = false;
        return;
    }
    if (_pinging) return; // Ping ya en curso
    _pinging = true;

    xTaskCreatePinnedToCore(
        [](void* pvParameters) {
            KlipperService* self = (KlipperService*)pvParameters;
            self->_pingKlipperInternal();
            self->_pinging = false;
            vTaskDelete(NULL);
        },
        "klipper_ping_task",
        8192,
        this,
        1,
        NULL,
        0
    );
}

void KlipperService::_pingKlipperInternal() {
    String localIP, localPort;
    {
        std::lock_guard<std::mutex> lock(_dataMutex);
        localIP = _ip;
        localPort = _port;
    }

    HTTPClient* client = new HTTPClient();
    String url = "http://" + localIP + ":" + localPort + "/printer/objects/query?extruder=temperature,target&heater_bed=temperature,target&print_stats=filename,state,print_duration&virtual_sdcard=progress&webhooks=state,state_message";
    client->begin(url);
    client->setTimeout(1500); // Timeout a 1500ms
    int code = client->GET();
    Serial.printf("[Klipper] Ping %s:%s -> HTTP %d\n", localIP.c_str(), localPort.c_str(), code);
    if (code == 200) {
        String payload = client->getString();
        client->end();
        delete client;
        client = nullptr;

        JsonDocument doc;
        DeserializationError err = deserializeJson(doc, payload);
        if (!err) {
            std::lock_guard<std::mutex> lock(_dataMutex);
            _connected = true;
            _consecutiveFailures = 0; // Resetear contador al tener éxito
            JsonObject result_status = doc["result"]["status"];
            if (result_status.containsKey("extruder")) {
                _hotendTemp = result_status["extruder"]["temperature"].as<float>();
                _hotendTarget = result_status["extruder"]["target"].as<float>();
            }
            if (result_status.containsKey("heater_bed")) {
                _bedTemp = result_status["heater_bed"]["temperature"].as<float>();
                _bedTarget = result_status["heater_bed"]["target"].as<float>();
            }
            if (result_status.containsKey("virtual_sdcard")) {
                float prog = result_status["virtual_sdcard"]["progress"].as<float>();
                _progress = prog * 100.0f;
                if (prog > 0.005f) {
                    _timeRemaining = (uint32_t)(((float)_printDuration / prog) - (float)_printDuration);
                } else {
                    _timeRemaining = 0;
                }
            }

            // Detección del estado general de la impresora y mensaje de error mediante webhooks
            String webhooksState = "";
            if (result_status.containsKey("webhooks")) {
                webhooksState = result_status["webhooks"]["state"].as<String>();
                _errorMessage = result_status["webhooks"]["state_message"].as<String>();
            }

            if (webhooksState == "shutdown" || webhooksState == "error" || webhooksState == "startup") {
                _printState = webhooksState;
            } else {
                if (result_status.containsKey("print_stats")) {
                    _printState = result_status["print_stats"]["state"].as<String>();
                    _filename = result_status["print_stats"]["filename"].as<String>();
                    _printDuration = result_status["print_stats"]["print_duration"].as<uint32_t>();
                } else {
                    _printState = "standby";
                }
            }
        } else {
            std::lock_guard<std::mutex> lock(_dataMutex);
            _consecutiveFailures++;
            if (_consecutiveFailures >= 3) {
                _connected = false;
                _printState = "standby";
                _errorMessage = "Error deserializando JSON";
            }
        }
    } else {
        client->end();
        delete client;
        client = nullptr;

        if (code < 0) {
            // Error de conexión (offline), no intentar el segundo GET para evitar bloquear el loop
            std::lock_guard<std::mutex> lock(_dataMutex);
            _consecutiveFailures++;
            if (_consecutiveFailures >= 3) {
                _connected = false;
                _printState = "standby";
                _errorMessage = "Servidor offline / Sin respuesta";
            }
            return;
        }

        // Si responde con código no-200 (ej. Klipper en shutdown/error), Moonraker sigue respondiendo en /printer/info
        HTTPClient* clientInfo = new HTTPClient();
        url = "http://" + localIP + ":" + localPort + "/printer/info";
        clientInfo->begin(url);
        clientInfo->setTimeout(1000); // Timeout a 1000ms
        code = clientInfo->GET();
        if (code == 200) {
            String payload = clientInfo->getString();
            clientInfo->end();
            delete clientInfo;
            clientInfo = nullptr;
            JsonDocument doc;
            DeserializationError err = deserializeJson(doc, payload);
            if (!err) {
                std::lock_guard<std::mutex> lock(_dataMutex);
                _connected = true;
                _consecutiveFailures = 0; // Resetear al obtener respuesta válida del servidor
                String state = doc["result"]["state"].as<String>();
                _printState = state;
                _errorMessage = doc["result"]["state_message"].as<String>();
            } else {
                std::lock_guard<std::mutex> lock(_dataMutex);
                _consecutiveFailures++;
                if (_consecutiveFailures >= 3) {
                    _connected = false;
                    _printState = "standby";
                    _errorMessage = "Error deserializando info";
                }
            }
        } else {
            clientInfo->end();
            delete clientInfo;
            clientInfo = nullptr;

            std::lock_guard<std::mutex> lock(_dataMutex);
            _consecutiveFailures++;
            if (_consecutiveFailures >= 3) {
                _connected = false;
                _printState = "standby";
                _errorMessage = "Klipper/Moonraker no disponible";
            }
        }
    }
}

void KlipperService::_pingKlipper() {
    _pingKlipperAsync();
}

void KlipperService::tick(uint32_t nowMs) {
    // Procesar cola en segundo plano si hay elementos en cola
    if (_count > 0) {
        _startQueueTaskIfNeeded();
    }

    // Ping cada 5 segundos (no bloqueante)
    if (nowMs - _lastPingMs >= 5000) {
        _lastPingMs = nowMs;
        _pingKlipperAsync();
    }
}

void KlipperService::setIP(const char* ip) {
    std::lock_guard<std::mutex> lock(_dataMutex);
    strncpy(_ip, ip, sizeof(_ip) - 1);
    _ip[sizeof(_ip) - 1] = '\0';
    _connected = false; // Forzar verificación
    Serial.printf("[Klipper] Nueva IP configurada: %s\n", _ip);
}

struct GcodeFileItem {
    String path;
    double modified;
};

static bool compareGcodeFiles(const GcodeFileItem& a, const GcodeFileItem& b) {
    return a.modified > b.modified; // Descendente: más nuevo primero
}

void KlipperService::fetchGcodeFiles() {
    if (WiFi.status() != WL_CONNECTED) return;
    if (_fetchingGcodeFiles) return; // Ya en ejecución

    _fetchingGcodeFiles = true;
    _gcodeFilesUpdated = false;

    xTaskCreatePinnedToCore(
        [](void* pvParameters) {
            KlipperService* self = (KlipperService*)pvParameters;

            // HTTPClient en heap: FreeRTOS no llama destructores de stack al hacer vTaskDelete.
            HTTPClient* client = new HTTPClient();
            String url = "http://" + String(self->_ip) + ":" + String(self->_port) + "/server/files/list?root=gcodes";
            client->begin(url);
            client->setTimeout(3000);
            int code = client->GET();
            if (code == 200) {
                String payload = client->getString();
                client->end();
                delete client;
                client = nullptr;

                JsonDocument doc;
                DeserializationError err = deserializeJson(doc, payload);
                if (!err) {
                    JsonArray arr = doc["result"].as<JsonArray>();
                    std::vector<GcodeFileItem> tempFiles;
                    tempFiles.reserve(arr.size());

                    for (JsonVariant val : arr) {
                        GcodeFileItem item;
                        item.path = val["path"].as<String>();
                        item.modified = val["modified"].as<double>();
                        tempFiles.push_back(item);
                    }

                    // Ordenar del más nuevo al más viejo
                    std::sort(tempFiles.begin(), tempFiles.end(), compareGcodeFiles);

                    std::lock_guard<std::mutex> lock(self->_dataMutex);
                    self->_filesCount = 0;
                    for (const auto& item : tempFiles) {
                        if (self->_filesCount >= 15) break;
                        self->_files[self->_filesCount] = item.path;
                        self->_filesCount++;
                    }
                    Serial.printf("[Klipper] Archivos G-code cargados asincronamente: %d\n", self->_filesCount);
                }
            } else {
                client->end();
                delete client;
                client = nullptr;
                Serial.printf("[Klipper] Fallo al cargar archivos G-code (asincrono), codigo: %d\n", code);
            }

            {
                std::lock_guard<std::mutex> lock(self->_dataMutex);
                self->_fetchingGcodeFiles = false;
                self->_gcodeFilesUpdated = true;
            }
            vTaskDelete(NULL);
        },
        "gcode_fetch_task",
        8192,
        this,
        1,
        NULL,
        0 // Core 0
    );
}

void KlipperService::fetchKlipperMacros() {
    if (WiFi.status() != WL_CONNECTED) return;
    if (_fetchingMacros) return; // Ya en ejecución
    _fetchingMacros = true;
    _macrosUpdated = false;

    xTaskCreatePinnedToCore(
        [](void* pvParameters) {
            KlipperService* self = (KlipperService*)pvParameters;

            HTTPClient* client = new HTTPClient();
            String localIP, localPort;
            {
                std::lock_guard<std::mutex> lock(self->_dataMutex);
                localIP = self->_ip;
                localPort = self->_port;
            }
            String url = "http://" + localIP + ":" + localPort + "/printer/objects/list";
            client->begin(url);
            client->setTimeout(3500);
            int code = client->GET();
            if (code == 200) {
                String payload = client->getString();
                client->end();
                delete client;
                client = nullptr;

                JsonDocument doc;
                DeserializationError err = deserializeJson(doc, payload);
                if (!err) {
                    JsonArray arr = doc["result"]["objects"].as<JsonArray>();
                    
                    std::lock_guard<std::mutex> lock(self->_dataMutex);
                    self->_macrosCount = 0;
                    for (JsonVariant val : arr) {
                        String name = val.as<String>();
                        if (name.startsWith("gcode_macro ")) {
                            if (self->_macrosCount >= 20) break; // Limitar a 20 macros
                            self->_macros[self->_macrosCount] = name.substring(12); // Quitar "gcode_macro "
                            self->_macrosCount++;
                        }
                    }
                    Serial.printf("[Klipper] Macros encontradas asincronamente: %d\n", self->_macrosCount);
                }
            } else {
                client->end();
                delete client;
                client = nullptr;
                Serial.printf("[Klipper] Fallo al cargar macros, HTTP: %d\n", code);
            }

            self->_fetchingMacros = false;
            self->_macrosUpdated = true;
            vTaskDelete(NULL);
        },
        "macros_fetch_task",
        8192,
        this,
        1,
        NULL,
        0
    );
}

// Función auxiliar para decodificar Base64 a binario (PNG bytes)
static size_t decode_base64_to_buf(const String& base64_str, uint8_t* out_buf, size_t max_size) {
    static const char lookup[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    int val = 0, valb = -8;
    size_t out_len = 0;
    
    for (size_t i = 0; i < base64_str.length(); i++) {
        char c = base64_str[i];
        if (c == '=') break;
        
        const char* p = strchr(lookup, c);
        if (p == nullptr) continue; // ignorar saltos de linea, etc.
        
        int idx = p - lookup;
        val = (val << 6) + idx;
        valb += 6;
        if (valb >= 0) {
            if (out_len < max_size) {
                out_buf[out_len++] = (val >> valb) & 0xFF;
            }
            valb -= 8;
        }
    }
    return out_len;
}

void KlipperService::fetchGcodeMetadata(const String& filename) {
    if (WiFi.status() != WL_CONNECTED) return;
    {
        std::lock_guard<std::mutex> lock(_dataMutex);
        if (_fetchingMetadata) return;
        _fetchingMetadata = true;
        _metadataUpdated = false;

        // Liberar memoria previa
        if (_selThumbnailPNG != nullptr) {
            free(_selThumbnailPNG);
            _selThumbnailPNG = nullptr;
        }
        _selThumbnailSize = 0;
        _selEstimatedTime = "---";
        _selFilamentUsed = 0.0f;
        _selColorsCount = 0;
    }

    // Crear tarea asíncrona para no congelar la interfaz
    struct MetadataTaskParams {
        KlipperService* self;
        String filename;
    };
    MetadataTaskParams* params = new MetadataTaskParams{this, filename};

    xTaskCreatePinnedToCore(
        [](void* pvParameters) {
            MetadataTaskParams* p = (MetadataTaskParams*)pvParameters;
            KlipperService* self = p->self;

            // HTTPClient en heap: FreeRTOS no llama destructores de stack al hacer vTaskDelete.
            HTTPClient* client = new HTTPClient();
            String encodedFile = p->filename;
            encodedFile.replace(" ", "%20");

            String localIP, localPort;
            {
                std::lock_guard<std::mutex> lock(self->_dataMutex);
                localIP = self->_ip;
                localPort = self->_port;
            }

            String url = "http://" + localIP + ":" + localPort + "/server/files/metadata?filename=" + encodedFile;

            Serial.printf("[Klipper] Buscando metadatos: %s\n", url.c_str());
            client->begin(url);
            client->setTimeout(4000);
            int code = client->GET();

            if (code == 200) {
                String payload = client->getString();
                client->end();
                delete client;
                client = nullptr;

                Serial.printf("[Klipper] Metadatos recibidos (%d bytes)\n", payload.length());

                JsonDocument doc;
                DeserializationError err = deserializeJson(doc, payload);
                if (!err) {
                    JsonObject result = doc["result"].as<JsonObject>();

                    String estTime = "---";
                    float filUsed = 0.0f;
                    int colCount = 0;
                    String tempColors[10];
                    uint8_t* thumbPNG = nullptr;
                    size_t thumbSize = 0;

                    // 1. Tiempo estimado
                    if (result.containsKey("estimated_time")) {
                        double est = result["estimated_time"].as<double>();
                        int h = (int)(est / 3600);
                        int m = (int)(((int)est % 3600) / 60);
                        int s = (int)est % 60;
                        if (h > 0) {
                            estTime = String(h) + "h " + String(m) + "m " + String(s) + "s";
                        } else {
                            estTime = String(m) + "m " + String(s) + "s";
                        }
                    }

                    // 2. Filamento total (gramos)
                    if (result.containsKey("filament_total")) {
                        filUsed = result["filament_total"].as<float>() / 1000.0f;
                    }
                    if (result.containsKey("filament_weight_total")) {
                        filUsed = result["filament_weight_total"].as<float>();
                    }

                    // 3. Colores de filamento
                    if (result.containsKey("filament_colors") && result["filament_colors"].is<JsonArray>()) {
                        JsonArray colArr = result["filament_colors"].as<JsonArray>();
                        for (JsonVariant c : colArr) {
                            if (colCount >= 10) break;
                            tempColors[colCount++] = c.as<String>();
                        }
                    }

                    // 4. Descargar el thumbnail de 100x100
                    if (result.containsKey("thumbnails") && result["thumbnails"].is<JsonArray>()) {
                        JsonArray thumbs = result["thumbnails"].as<JsonArray>();
                        String thumbPath = "";
                        Serial.printf("[Klipper] Encontrados %d thumbnails en metadatos\n", thumbs.size());
                        for (JsonVariant thumb : thumbs) {
                            int width = thumb["width"].as<int>();
                            Serial.printf("  - Thumbnail dimension: %dx%d\n", width, thumb["height"].as<int>());
                            if (width == 100) {
                                thumbPath = thumb["relative_path"].as<String>();
                                break;
                            }
                        }

                        if (thumbPath.length() > 0) {
                            String subFolder = "";
                            int lastSlash = p->filename.lastIndexOf('/');
                            if (lastSlash != -1) {
                                subFolder = p->filename.substring(0, lastSlash + 1);
                            }

                            // HTTPClient en heap también para este request
                            HTTPClient* imgClient = new HTTPClient();
                            String imgUrl = "http://" + localIP + ":" + localPort + "/server/files/gcodes/" + subFolder + thumbPath;
                            imgUrl.replace(" ", "%20");

                            Serial.printf("[Klipper] Descargando miniatura: %s\n", imgUrl.c_str());
                            imgClient->begin(imgUrl);
                            imgClient->setTimeout(4000);
                            int imgCode = imgClient->GET();
                            Serial.printf("[Klipper] HTTP GET miniatura codigo: %d\n", imgCode);
                            if (imgCode == 200) {
                                int len = imgClient->getSize();
                                Serial.printf("[Klipper] Tamano de archivo miniatura: %d bytes\n", len);
                                if (len > 0 && len < 20000) {
                                    uint8_t* tempBuf = (uint8_t*)malloc(len);
                                    if (tempBuf != nullptr) {
                                        WiFiClient* stream = imgClient->getStreamPtr();
                                        int readBytes = 0;
                                        while (imgClient->connected() && readBytes < len) {
                                            size_t size = stream->available();
                                            if (size) {
                                                int c = stream->readBytes(tempBuf + readBytes, size);
                                                readBytes += c;
                                            }
                                            delay(5);
                                        }
                                        thumbPNG = tempBuf;
                                        thumbSize = readBytes;
                                        Serial.printf("[Klipper] Miniatura cargada con exito: %d bytes\n", (int)thumbSize);
                                    } else {
                                        Serial.println("[Klipper] Error: Malloc falló al asignar memoria para miniatura");
                                    }
                                }
                            }
                            imgClient->end();
                            delete imgClient;
                            imgClient = nullptr;
                        } else {
                            Serial.println("[Klipper] No se encontro miniatura con width == 100");
                        }
                    } else {
                        Serial.println("[Klipper] No hay bloque 'thumbnails' en el JSON de metadatos");
                    }

                    // Copiar los resultados al estado de KlipperService bajo exclusión mutua
                    {
                        std::lock_guard<std::mutex> lock(self->_dataMutex);
                        self->_selEstimatedTime = estTime;
                        self->_selFilamentUsed = filUsed;
                        self->_selColorsCount = colCount;
                        for (int i = 0; i < colCount; i++) {
                            self->_selColors[i] = tempColors[i];
                        }
                        self->_selThumbnailPNG = thumbPNG;
                        self->_selThumbnailSize = thumbSize;
                    }
                } else {
                    Serial.printf("[Klipper] Error al deserializar JSON: %s\n", err.c_str());
                }
            } else {
                client->end();
                delete client;
                client = nullptr;
                Serial.printf("[Klipper] Error al obtener metadatos HTTP: %d\n", code);
            }

            delete p;
            {
                std::lock_guard<std::mutex> lock(self->_dataMutex);
                self->_fetchingMetadata = false;
                self->_metadataUpdated = true;
            }
            vTaskDelete(NULL);
        },
        "metadata_task",
        8192,
        params,
        1,
        NULL,
        0
    );
}

void KlipperService::fetchExcludeObjects() {
    if (WiFi.status() != WL_CONNECTED) return;
    if (_fetchingExcludeObjects) return;

    _fetchingExcludeObjects = true;

    xTaskCreatePinnedToCore(
        [](void* pvParameters) {
            KlipperService* self = (KlipperService*)pvParameters;

            // IMPORTANTE: HTTPClient debe vivir en el heap para que su destructor
            // sea llamado explícitamente. FreeRTOS NO llama destructores de C++ de
            // variables de stack al eliminar una tarea con vTaskDelete(NULL),
            // lo que produce socket leaks y agota el pool de sockets de lwIP.
            HTTPClient* client = new HTTPClient();
            String url = "http://" + String(self->_ip) + ":" + String(self->_port) + "/printer/objects/query?exclude_object";
            client->begin(url);
            client->setTimeout(3000);
            int code = client->GET();

            if (code == 200) {
                String payload = client->getString();
                client->end();
                delete client;
                client = nullptr;

                JsonDocument doc;
                DeserializationError err = deserializeJson(doc, payload);
                if (!err) {
                    JsonObject result_status = doc["result"]["status"];
                    if (result_status.containsKey("exclude_object")) {
                        JsonObject eo = result_status["exclude_object"].as<JsonObject>();

                        // Parsear objetos
                        if (eo.containsKey("objects") && eo["objects"].is<JsonArray>()) {
                            JsonArray objArr = eo["objects"].as<JsonArray>();
                            self->_excludeObjectsCount = 0;

                            for (JsonVariant val : objArr) {
                                if (self->_excludeObjectsCount >= 16) break;

                                ExcludeObjectData& data = self->_excludeObjects[self->_excludeObjectsCount];
                                data.name = val["name"].as<String>();

                                // Parsear centro
                                if (val.containsKey("center") && val["center"].is<JsonArray>()) {
                                    JsonArray cent = val["center"].as<JsonArray>();
                                    data.center_x = cent[0].as<float>();
                                    data.center_y = cent[1].as<float>();
                                } else {
                                    data.center_x = 0;
                                    data.center_y = 0;
                                }
                                // Parsear polígono y calcular bounding box
                                data.min_x = 999999.0f;
                                data.max_x = -999999.0f;
                                data.min_y = 999999.0f;
                                data.max_y = -999999.0f;
                                if (val.containsKey("polygon") && val["polygon"].is<JsonArray>()) {
                                    JsonArray poly = val["polygon"].as<JsonArray>();
                                    for (JsonVariant pt : poly) {
                                        JsonArray coords = pt.as<JsonArray>();
                                        if (coords.size() >= 2) {
                                            float px = coords[0].as<float>();
                                            float py = coords[1].as<float>();
                                            if (px < data.min_x) data.min_x = px;
                                            if (px > data.max_x) data.max_x = px;
                                            if (py < data.min_y) data.min_y = py;
                                            if (py > data.max_y) data.max_y = py;
                                        }
                                    }
                                }

                                // Inicializar estados
                                data.excluded = false;
                                data.active = false;

                                self->_excludeObjectsCount++;
                            }
                        }

                        // Parsear excluidos
                        if (eo.containsKey("excluded_objects") && eo["excluded_objects"].is<JsonArray>()) {
                            JsonArray exclArr = eo["excluded_objects"].as<JsonArray>();
                            for (JsonVariant nameVal : exclArr) {
                                String name = nameVal.as<String>();
                                for (int i = 0; i < self->_excludeObjectsCount; i++) {
                                    if (self->_excludeObjects[i].name == name) {
                                        self->_excludeObjects[i].excluded = true;
                                        break;
                                    }
                                }
                            }
                        }

                        // Parsear objeto activo
                        if (eo.containsKey("current_object")) {
                            String activeName = eo["current_object"].as<String>();
                            for (int i = 0; i < self->_excludeObjectsCount; i++) {
                                if (self->_excludeObjects[i].name == activeName) {
                                    self->_excludeObjects[i].active = true;
                                } else {
                                    self->_excludeObjects[i].active = false;
                                }
                            }
                        }

                        self->_excludeObjectsUpdated = true;
                        Serial.printf("[Klipper] Exclude Objects cargados: %d\n", self->_excludeObjectsCount);
                    }
                }
            } else {
                client->end();
                delete client;
                client = nullptr;
            }

            self->_fetchingExcludeObjects = false;
            vTaskDelete(NULL);
        },
        "exclude_fetch_task",
        8192,
        this,
        1,
        NULL,
        0
    );
}


bool KlipperService::getExcludeObjectBoundingBox(int idx, float& minX, float& maxX, float& minY, float& maxY) const {
    std::lock_guard<std::mutex> lock(_dataMutex);
    if (idx >= 0 && idx < _excludeObjectsCount) {
        const ExcludeObjectData& data = _excludeObjects[idx];
        if (data.min_x != 999999.0f) {
            minX = data.min_x;
            maxX = data.max_x;
            minY = data.min_y;
            maxY = data.max_y;
            return true;
        }
    }
    minX = 0;
    maxX = 0;
    minY = 0;
    maxY = 0;
    return false;
}

void KlipperService::getExcludeObjectCenter(int idx, float& x, float& y) const {
    std::lock_guard<std::mutex> lock(_dataMutex);
    if (idx >= 0 && idx < _excludeObjectsCount) {
        x = _excludeObjects[idx].center_x;
        y = _excludeObjects[idx].center_y;
    } else {
        x = 0;
        y = 0;
    }
}

void KlipperService::cancelObject(const String& name) {
    // Actualizar localmente para feedback inmediato en UI
    for (int i = 0; i < _excludeObjectsCount; i++) {
        if (_excludeObjects[i].name == name) {
            _excludeObjects[i].excluded = true;
            _excludeObjectsUpdated = true;
            break;
        }
    }

    // Encapsular nombre y puntero en un struct para pasar a la tarea
    struct CancelParams {
        KlipperService* self;
        char name[128];
    };
    CancelParams* params = new CancelParams();
    params->self = this;
    strncpy(params->name, name.c_str(), sizeof(params->name) - 1);
    params->name[sizeof(params->name) - 1] = '\0';

    xTaskCreatePinnedToCore(
        [](void* pvParameters) {
            CancelParams* p = (CancelParams*)pvParameters;
            KlipperService* self = p->self;

            // Esperar a que cualquier fetch en vuelo termine (max 3 seg)
            int wait = 0;
            while (self->_fetchingExcludeObjects && wait < 30) {
                vTaskDelay(pdMS_TO_TICKS(100));
                wait++;
            }

            JsonDocument doc;
            doc["script"] = "EXCLUDE_OBJECT NAME=" + String(p->name);
            String payload;
            serializeJson(doc, payload);

            bool ok = self->_sendPost("/printer/gcode/script", payload);
            if (ok) {
                Serial.printf("[Klipper] Objeto excluido correctamente: %s\n", p->name);
            } else {
                Serial.printf("[Klipper] Fallo al excluir objeto: %s\n", p->name);
            }

            delete p;
            vTaskDelete(NULL);
        },
        "cancel_obj_task",
        6144,
        params,
        1,
        NULL,
        0
    );
}
