#pragma once
// =============================================================================
// KlipperService.h — Implementación concreta de comunicación con Klipper.
//
// SRP: Responsabilidad única de interactuar con la API HTTP de Moonraker.
// DIP: Implementa IKlipperClient para desacoplamiento.
// =============================================================================
#include "IKlipperClient.h"
#include <Arduino.h>
#include <mutex>

#define KLIPPER_QUEUE_LEN 20

class KlipperService : public IKlipperClient {
public:
    KlipperService(const char* ip = "192.168.1.136", const char* port = "7125");

    // Implementación de IKlipperClient
    void sendGCode(const String& gcode) override;
    void emergencyStop() override;
    void tick(uint32_t nowMs) override;
    bool isConnected() const override { return _connected; }
    void setIP(const char* ip);

    // Implementaciones de los getters de estado
    float getHotendTemp() const override { std::lock_guard<std::mutex> lock(_dataMutex); return _hotendTemp; }
    float getHotendTarget() const override { std::lock_guard<std::mutex> lock(_dataMutex); return _hotendTarget; }
    float getBedTemp() const override { std::lock_guard<std::mutex> lock(_dataMutex); return _bedTemp; }
    float getBedTarget() const override { std::lock_guard<std::mutex> lock(_dataMutex); return _bedTarget; }
    String getPrintState() const override { std::lock_guard<std::mutex> lock(_dataMutex); return _printState; }
    String getFilename() const override { std::lock_guard<std::mutex> lock(_dataMutex); return _filename; }
    float getProgress() const override { std::lock_guard<std::mutex> lock(_dataMutex); return _progress; }
    uint32_t getPrintDuration() const override { std::lock_guard<std::mutex> lock(_dataMutex); return _printDuration; }
    uint32_t getTimeRemaining() const override { std::lock_guard<std::mutex> lock(_dataMutex); return _timeRemaining; }
    String getErrorMessage() const override { std::lock_guard<std::mutex> lock(_dataMutex); return _errorMessage; }

    // Implementaciones de archivos y macros
    void fetchGcodeFiles() override;
    int getGcodeFilesCount() const override { std::lock_guard<std::mutex> lock(_dataMutex); return _filesCount; }
    String getGcodeFile(int idx) const override { std::lock_guard<std::mutex> lock(_dataMutex); return (idx >= 0 && idx < _filesCount) ? _files[idx] : ""; }
    bool hasGcodeFilesUpdated() override { std::lock_guard<std::mutex> lock(_dataMutex); return _gcodeFilesUpdated; }
    void clearGcodeFilesUpdated() override { std::lock_guard<std::mutex> lock(_dataMutex); _gcodeFilesUpdated = false; }
    bool isFetchingGcodeFiles() const override { std::lock_guard<std::mutex> lock(_dataMutex); return _fetchingGcodeFiles; }

    void fetchKlipperMacros() override;
    int getMacrosCount() const override { std::lock_guard<std::mutex> lock(_dataMutex); return _macrosCount; }
    String getMacroName(int idx) const override { std::lock_guard<std::mutex> lock(_dataMutex); return (idx >= 0 && idx < _macrosCount) ? _macros[idx] : ""; }
    bool hasMacrosUpdated() override { std::lock_guard<std::mutex> lock(_dataMutex); return _macrosUpdated; }
    void clearMacrosUpdated() override { std::lock_guard<std::mutex> lock(_dataMutex); _macrosUpdated = false; }
    bool isFetchingMacros() const override { std::lock_guard<std::mutex> lock(_dataMutex); return _fetchingMacros; }

    // Overrides para metadatos del G-code seleccionado
    void fetchGcodeMetadata(const String& filename) override;
    bool hasMetadataUpdated() const override { std::lock_guard<std::mutex> lock(_dataMutex); return _metadataUpdated; }
    void clearMetadataUpdated() override { std::lock_guard<std::mutex> lock(_dataMutex); _metadataUpdated = false; }
    String getSelGcodeEstimatedTime() const override { std::lock_guard<std::mutex> lock(_dataMutex); return _selEstimatedTime; }
    float getSelGcodeFilamentUsed() const override { std::lock_guard<std::mutex> lock(_dataMutex); return _selFilamentUsed; }
    int getSelGcodeColorsCount() const override { std::lock_guard<std::mutex> lock(_dataMutex); return _selColorsCount; }
    String getSelGcodeColor(int idx) const override { std::lock_guard<std::mutex> lock(_dataMutex); return (idx >= 0 && idx < _selColorsCount) ? _selColors[idx] : ""; }
    uint8_t* getSelGcodeThumbnailPNG() const override { std::lock_guard<std::mutex> lock(_dataMutex); return _selThumbnailPNG; }
    size_t getSelGcodeThumbnailPNGSize() const override { std::lock_guard<std::mutex> lock(_dataMutex); return _selThumbnailSize; }

    // Exclude Object
    void fetchExcludeObjects() override;
    int getExcludeObjectsCount() const override { std::lock_guard<std::mutex> lock(_dataMutex); return _excludeObjectsCount; }
    String getExcludeObjectName(int idx) const override { std::lock_guard<std::mutex> lock(_dataMutex); return (idx >= 0 && idx < _excludeObjectsCount) ? _excludeObjects[idx].name : ""; }
    bool isExcludeObjectCancelled(int idx) const override { std::lock_guard<std::mutex> lock(_dataMutex); return (idx >= 0 && idx < _excludeObjectsCount) ? _excludeObjects[idx].excluded : false; }
    bool isExcludeObjectActive(int idx) const override { std::lock_guard<std::mutex> lock(_dataMutex); return (idx >= 0 && idx < _excludeObjectsCount) ? _excludeObjects[idx].active : false; }
    bool getExcludeObjectBoundingBox(int idx, float& minX, float& maxX, float& minY, float& maxY) const override;
    void getExcludeObjectCenter(int idx, float& x, float& y) const override;
    void cancelObject(const String& name) override;
    bool hasExcludeObjectsUpdated() const override { std::lock_guard<std::mutex> lock(_dataMutex); return _excludeObjectsUpdated; }
    void clearExcludeObjectsUpdated() override { std::lock_guard<std::mutex> lock(_dataMutex); _excludeObjectsUpdated = false; }

private:
    // Estructuras de datos internas para Exclude Object
    struct ExcludeObjectData {
        String name;
        bool excluded;
        bool active;
        float center_x;
        float center_y;
        float min_x;
        float max_x;
        float min_y;
        float max_y;
    };

    ExcludeObjectData _excludeObjects[16]; // Soportar hasta 16 objetos en la cama
    int _excludeObjectsCount = 0;
    volatile bool _excludeObjectsUpdated = false;
    volatile bool _fetchingExcludeObjects = false;

    char _ip[64];
    char _port[8];
    bool _connected = false;

    // Almacenamiento de archivos y macros
    String _files[15];
    int _filesCount = 0;
    String _macros[20];
    int _macrosCount = 0;

    // Metadatos del archivo gcode actual seleccionado
    volatile bool _fetchingMetadata = false;
    volatile bool _metadataUpdated = false;
    String _selEstimatedTime = "";
    float _selFilamentUsed = 0.0f;
    int _selColorsCount = 0;
    String _selColors[10];
    uint8_t* _selThumbnailPNG = nullptr;
    size_t _selThumbnailSize = 0;

    // Variables de estado interno
    float _hotendTemp = 0.0f;
    float _hotendTarget = 0.0f;
    float _bedTemp = 0.0f;
    float _bedTarget = 0.0f;
    String _printState = "standby";
    String _filename = "";
    float _progress = 0.0f;
    uint32_t _printDuration = 0;
    uint32_t _timeRemaining = 0;
    String _errorMessage = "";

    // Cola circular para peticiones G-code no bloqueantes
    String  _queue[KLIPPER_QUEUE_LEN];
    uint8_t _count = 0;
    uint8_t _readIdx = 0;
    uint8_t _writeIdx = 0;

    uint32_t _lastTickMs = 0;
    uint32_t _lastPingMs = 0;
    int _consecutiveFailures = 0;
    volatile bool _fetchingGcodeFiles = false;
    volatile bool _gcodeFilesUpdated = false;

    // Variables y métodos de FreeRTOS para asincronía y exclusión mutua
    volatile bool _pinging = false;
    volatile bool _fetchingMacros = false;
    volatile bool _macrosUpdated = false;
    volatile bool _processingQueue = false;
    mutable std::mutex _dataMutex;

    void _pingKlipperAsync();
    void _pingKlipperInternal();
    void _startQueueTaskIfNeeded();
    void _runQueueProcessor();

    void _processQueue();
    void _pingKlipper();
    bool _sendPost(const String& path, const String& payload = "");
};
