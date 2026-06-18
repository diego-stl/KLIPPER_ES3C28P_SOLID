#pragma once
// =============================================================================
// IKlipperClient.h — Interfaz abstracta para la comunicación con Klipper.
//
// Principios SOLID aplicados:
//   I — Interface Segregation: Interfaz pequeña y enfocada.
//   D — Dependency Inversion: La UI dependerá de esta interfaz, no de la impl.
// =============================================================================
#include <Arduino.h>

class IKlipperClient {
public:
    virtual ~IKlipperClient() = default;

    // Enviar comandos G-code a Klipper
    virtual void sendGCode(const String& gcode) = 0;

    // Parada de emergencia instantánea
    virtual void emergencyStop() = 0;

    // Actualizar tareas periódicas
    virtual void tick(uint32_t nowMs) = 0;

    // Estado de la conexión
    virtual bool isConnected() const = 0;

    // Getters de estado de la impresora
    virtual float getHotendTemp() const = 0;
    virtual float getHotendTarget() const = 0;
    virtual float getBedTemp() const = 0;
    virtual float getBedTarget() const = 0;
    virtual String getPrintState() const = 0;
    virtual String getFilename() const = 0;
    virtual float getProgress() const = 0;
    virtual uint32_t getPrintDuration() const = 0;
    virtual uint32_t getTimeRemaining() const = 0;
    virtual String getErrorMessage() const = 0;

    // G-code files and macro listing
    virtual void fetchGcodeFiles() = 0;
    virtual int getGcodeFilesCount() const = 0;
    virtual String getGcodeFile(int idx) const = 0;
    virtual bool hasGcodeFilesUpdated() { return false; }
    virtual void clearGcodeFilesUpdated() {}
    virtual bool isFetchingGcodeFiles() const { return false; }

    virtual void fetchKlipperMacros() = 0;
    virtual int getMacrosCount() const = 0;
    virtual String getMacroName(int idx) const = 0;
    virtual bool hasMacrosUpdated() { return false; }
    virtual void clearMacrosUpdated() {}
    virtual bool isFetchingMacros() const { return false; }

    // Métodos para metadatos del G-code seleccionado
    virtual void fetchGcodeMetadata(const String& filename) = 0;
    virtual bool hasMetadataUpdated() const { return false; }
    virtual void clearMetadataUpdated() {}
    virtual String getSelGcodeEstimatedTime() const { return ""; }
    virtual float getSelGcodeFilamentUsed() const { return 0.0f; }
    virtual int getSelGcodeColorsCount() const { return 0; }
    virtual String getSelGcodeColor(int idx) const { return ""; }
    virtual uint8_t* getSelGcodeThumbnailPNG() const { return nullptr; }
    virtual size_t getSelGcodeThumbnailPNGSize() const { return 0; }

    // Exclude Object
    virtual void fetchExcludeObjects() = 0;
    virtual int getExcludeObjectsCount() const = 0;
    virtual String getExcludeObjectName(int idx) const = 0;
    virtual bool isExcludeObjectCancelled(int idx) const = 0;
    virtual bool isExcludeObjectActive(int idx) const = 0;
    virtual bool getExcludeObjectBoundingBox(int idx, float& minX, float& maxX, float& minY, float& maxY) const = 0;
    virtual void getExcludeObjectCenter(int idx, float& x, float& y) const = 0;
    virtual void cancelObject(const String& name) = 0;
    virtual bool hasExcludeObjectsUpdated() const { return false; }
    virtual void clearExcludeObjectsUpdated() {}
};
