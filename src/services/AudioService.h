#pragma once
// =============================================================================
// AudioService.h — Codec ES8311 + reproductor MP3 + síntesis de sonidos.
//
// ARQUITECTURA DE AUDIO:
//   La librería ESP32-audioI2S (clase Audio) instala y posee el driver I2S.
//   Para evitar conflictos con i2s_write() directo, TODOS los sonidos de
//   notificación se renderizan a un buffer PCM en PSRAM y se reproducen via
//   Audio::connecttoBuffer(). Esto garantiza un único camino I2S para todo.
//
// SRP: única responsabilidad — audio hardware (codec + I2S).
//      No sabe de UI, SD, ni red.
// DIP: recibe pines vía init(), no los hardcodea internamente.
// =============================================================================
#include <stdint.h>
#include <stdbool.h>
#include <Arduino.h>
#include <functional>

class AudioService {
public:
    // ── Inicialización ────────────────────────────────────────────────────
    // Configura el amplificador, el codec ES8311, el bus I2S y el buffer PSRAM.
    bool init(uint8_t ampEnablePin,
              uint8_t bck, uint8_t ws, uint8_t dout,
              uint8_t mck, uint32_t sampleRate = 44100);

    bool isReady() const { return _ready; }

    // ── Prueba de tono (diagnóstico, usa i2s_write directo) ───────────────
    void playTestTone(uint16_t freqHz = 1000, uint16_t durationMs = 500);

    // ── Sonidos de notificación e interfaz ────────────────────────────────
    // Todos renderizan PCM en PSRAM y reproducen via Audio::connecttoBuffer().
    // playSweep(): barrido único (bloquea hasta que termina).
    void playSweep(uint16_t startFreq, uint16_t endFreq, uint16_t durationMs);
    void playAgradableBeep();
    void playClickSuave();      // Omitido automáticamente si hay MP3 sonando.
    void playHolaRobot();
    void playAlegreStart();
    void playInformativoPaused();
    void playTristeCancelled();
    void playAlertaError();

    // ── Volumen ───────────────────────────────────────────────────────────
    void setVolume(uint8_t percent);   // 0–100%

    // Ejecuta un sonido de notificación.
    void playNotification(std::function<void()> soundFn);

private:
    bool    _ready       = false;
    uint8_t _ampPin      = 0;
    uint8_t _volumePct   = 70;

    // I2S port index (solo para playTestTone)
    static constexpr int kI2SPort = 0;

    // ── Buffer PSRAM para síntesis de notificaciones ──────────────────────
    // Pre-asignado una sola vez en init(). Reutilizado para cada notificación.
    // Layout: [44 bytes WAV header][PCM frames estéreo 16-bit]
    uint8_t* _notifWavBuf = nullptr;
    static constexpr uint32_t kNotifMaxFrames = 44100 * 2; // 2 s máximo
    static constexpr uint32_t kWavHdrSize     = 44;

    // Escribe el header WAV y reproduce _notifWavBuf (bloqueante).
    void _playNotifWav(uint32_t frameCount);
};
