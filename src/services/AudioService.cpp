// =============================================================================
// AudioService.cpp
//
// ARQUITECTURA:
//   La librería Audio (ESP32-audioI2S) instala el driver I2S y tiene control
//   exclusivo sobre él. Los sonidos de notificación NO pueden usar i2s_write()
//   directo porque los buffers DMA de la librería absorben o mezclan los datos,
//   produciendo sonido entrecortado o nulo.
//
//   SOLUCIÓN: todos los sonidos de notificación se renderizan como muestras PCM
//   en un buffer PSRAM pre-asignado, se envuelven en un header WAV y se
//   reproducen vía Audio::connecttoBuffer(). Un único camino I2S para todo.
// =============================================================================
#include "AudioService.h"
#include "es8311.h"
#include <Arduino.h>
#include <driver/i2s.h>
#include <math.h>
#include <esp_heap_caps.h>

static constexpr float    kPi = 3.14159265358979f;
static constexpr uint32_t kSR = 44100;   // sample rate compartido

// =============================================================================
// Helpers estáticos de síntesis PCM (sin instancia, solo matemáticas)
// =============================================================================

// Renderiza un barrido de frecuencia (chirp) en buf (stereo interleaved int16).
// Retorna el número de frames escritos (1 frame = L+R = 2×int16_t = 4 bytes).
static uint32_t rSweep(uint16_t startHz, uint16_t endHz, uint16_t ms,
                        int16_t* buf, uint32_t maxFrames) {
    uint32_t frames = (kSR * ms) / 1000;
    if (frames > maxFrames) frames = maxFrames;
    const int16_t amp = (int16_t)(32767 * 0.30f);
    const float   dur = ms / 1000.0f;
    for (uint32_t i = 0; i < frames; i++) {
        float t = (float)i / (float)kSR;
        float phase = 2.0f * kPi * ((float)startHz * t +
                      ((float)((int)endHz - (int)startHz) / (2.0f * dur)) * t * t);
        int16_t s = (int16_t)(amp * sinf(phase));
        buf[i * 2]     = s;   // canal L
        buf[i * 2 + 1] = s;   // canal R
    }
    return frames;
}

// Renderiza silencio en buf. Retorna frames escritos.
static uint32_t rSilence(uint16_t ms, int16_t* buf, uint32_t maxFrames) {
    uint32_t frames = (kSR * ms) / 1000;
    if (frames > maxFrames) frames = maxFrames;
    memset(buf, 0, frames * 4);   // 4 bytes por frame estéreo
    return frames;
}

// Escribe un header WAV PCM estéreo 16-bit 44100 Hz en buf[0..43].
static void writeWavHeader(uint8_t* buf, uint32_t dataBytes) {
    const uint32_t byteRate = kSR * 4;   // SR × canales × bytes/muestra
    const uint32_t riffSz   = 36 + dataBytes;
    const uint16_t u1 = 1, u2 = 2, u4 = 4, u16 = 16;
    memcpy(buf +  0, "RIFF", 4);   memcpy(buf +  4, &riffSz,   4);
    memcpy(buf +  8, "WAVE", 4);   memcpy(buf + 12, "fmt ", 4);
    memcpy(buf + 16, &u16,   4);   // tamaño chunk fmt
    memcpy(buf + 20, &u1,    2);   // PCM
    memcpy(buf + 22, &u2,    2);   // 2 canales
    memcpy(buf + 24, &kSR,   4);   // sample rate
    memcpy(buf + 28, &byteRate, 4);
    memcpy(buf + 32, &u4,    2);   // block align (2ch × 2B)
    memcpy(buf + 34, &u16,   2);   // bits por muestra
    memcpy(buf + 36, "data", 4);   memcpy(buf + 40, &dataBytes, 4);
}

// =============================================================================
// AudioService::init
// =============================================================================
bool AudioService::init(uint8_t ampEnablePin,
                        uint8_t bck, uint8_t ws, uint8_t dout,
                        uint8_t mck, uint32_t sampleRate) {
    _ampPin = ampEnablePin;

    // 1. Amplificador (activo en LOW)
    pinMode(_ampPin, OUTPUT);
    digitalWrite(_ampPin, LOW);
    Serial.println("[Audio] Amplificador activado (LOW)");

    // 2. Codec ES8311 vía I2C
    const es8311_clock_config_t clk = {
        .mclk_inverted      = false,
        .sclk_inverted      = false,
        .mclk_from_mclk_pin = true,
        .mclk_frequency     = (int)(sampleRate * 256),
        .sample_frequency   = (int)sampleRate
    };
    esp_err_t err = es8311_init(nullptr, &clk, ES8311_RESOLUTION_16, ES8311_RESOLUTION_16);
    if (err != ESP_OK) {
        Serial.printf("[Audio] ERROR codec ES8311: 0x%X\n", err);
        return false;
    }
    es8311_voice_volume_set(nullptr, 70, nullptr);
    es8311_microphone_config(nullptr, false);
    Serial.println("[Audio] Codec ES8311 configurado correctamente");

    // 3. Inicializar driver I2S nativo de ESP-IDF
    i2s_config_t i2s_config = {
        .mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_TX),
        .sample_rate = sampleRate,
        .bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT,
        .channel_format = I2S_CHANNEL_FMT_RIGHT_LEFT,
        .communication_format = I2S_COMM_FORMAT_STAND_I2S,
        .intr_alloc_flags = ESP_INTR_FLAG_LEVEL1,
        .dma_buf_count = 8,
        .dma_buf_len = 512,
        .use_apll = false,
        .tx_desc_auto_clear = true
    };
    esp_err_t i2sErr = i2s_driver_install((i2s_port_t)kI2SPort, &i2s_config, 0, NULL);
    if (i2sErr != ESP_OK) {
        Serial.printf("[Audio] ERROR al instalar driver I2S: 0x%X\n", i2sErr);
        return false;
    }

    i2s_pin_config_t pin_config = {
        .mck_io_num = mck,
        .bck_io_num = bck,
        .ws_io_num = ws,
        .data_out_num = dout,
        .data_in_num = I2S_PIN_NO_CHANGE
    };
    i2s_set_pin((i2s_port_t)kI2SPort, &pin_config);

    // 4. Buffer PSRAM para síntesis de notificaciones
    //    Layout: [44 bytes WAV header][kNotifMaxFrames × 4 bytes PCM]
    const size_t wavBufBytes = kWavHdrSize + kNotifMaxFrames * 4;
    _notifWavBuf = (uint8_t*)heap_caps_malloc(wavBufBytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (_notifWavBuf) {
        Serial.printf("[Audio] Buffer de notificaciones: %u B en PSRAM\n", (unsigned)wavBufBytes);
    } else {
        Serial.println("[Audio] ADVERTENCIA: Sin PSRAM para buffer de notificaciones");
    }

    Serial.printf("[Audio] I2S Nativo Iniciado — BCK=%d WS=%d DOUT=%d MCK=%d SR=%lu Hz\n",
                  bck, ws, dout, mck, (unsigned long)sampleRate);
    _ready = true;
    return true;
}

// =============================================================================
// _playNotifWav — núcleo de la arquitectura WAV-buffer
// =============================================================================
// Escribe el WAV completo en /notif_tmp.wav de la SD y lo reproduce vía
// Audio::connecttoFS(), bloqueando hasta que el sonido termina.
// (connecttoBuffer no existe en esta versión de la librería)
void AudioService::_playNotifWav(uint32_t frameCount) {
    if (!_ready || !_notifWavBuf || frameCount == 0) return;

    // Enviar directamente los datos PCM estéreo de 16 bits al bus I2S
    int16_t* pcm = (int16_t*)(_notifWavBuf + kWavHdrSize);
    size_t bytesToWrite = frameCount * 4; // 4 bytes por frame estéreo (L + R)
    size_t bw = 0;
    i2s_write((i2s_port_t)kI2SPort, pcm, bytesToWrite, &bw, portMAX_DELAY);
    i2s_zero_dma_buffer((i2s_port_t)kI2SPort);
}

// =============================================================================
// setVolume / playTestTone
// =============================================================================
void AudioService::setVolume(uint8_t percent) {
    _volumePct = percent > 100 ? 100 : percent;
    es8311_voice_volume_set(nullptr, (int)_volumePct, nullptr);
    Serial.printf("[Audio] Volumen: %d%%\n", _volumePct);
}

// Solo para diagnóstico de hardware; usa i2s_write directo (puede sonar mal si
// el driver ya fue inicializado por Audio — úsalo solo antes de playFile).
void AudioService::playTestTone(uint16_t freqHz, uint16_t durationMs) {
    if (!_ready) return;
    const uint32_t totalSamples = (kSR * durationMs) / 1000;
    const int16_t  amplitude    = (int16_t)(32767 * 0.30f);
    const int kBufFrames = 256;
    int16_t buf[kBufFrames * 2];
    uint32_t written = 0;
    while (written < totalSamples) {
        uint32_t chunk = kBufFrames;
        if (written + chunk > totalSamples) chunk = totalSamples - written;
        for (uint32_t i = 0; i < chunk; i++) {
            float   t = (float)(written + i) / (float)kSR;
            int16_t s = (int16_t)(amplitude * sinf(2.0f * kPi * freqHz * t));
            buf[i * 2] = s;   buf[i * 2 + 1] = s;
        }
        size_t bw = 0;
        i2s_write((i2s_port_t)kI2SPort, buf, chunk * 4, &bw, portMAX_DELAY);
        written += chunk;
    }
    i2s_zero_dma_buffer((i2s_port_t)kI2SPort);
}

// =============================================================================
// playSweep — barrido único (interfaz pública, compatible hacia atrás)
// =============================================================================
void AudioService::playSweep(uint16_t startFreq, uint16_t endFreq, uint16_t durationMs) {
    if (!_ready || !_notifWavBuf) return;
    int16_t* pcm = (int16_t*)(_notifWavBuf + kWavHdrSize);
    uint32_t frames = rSweep(startFreq, endFreq, durationMs, pcm, kNotifMaxFrames);
    _playNotifWav(frames);
}

// =============================================================================
// Sonidos compuestos — cada función renderiza TODO el sonido en un solo WAV
// para evitar gaps entre barridos consecutivos.
// =============================================================================

void AudioService::playClickSuave() {
    if (!_ready || !_notifWavBuf) return;
    int16_t* pcm = (int16_t*)(_notifWavBuf + kWavHdrSize);
    uint32_t f = rSweep(1200, 700, 15, pcm, kNotifMaxFrames);
    _playNotifWav(f);
}

void AudioService::playAgradableBeep() {
    if (!_ready || !_notifWavBuf) return;
    int16_t* pcm = (int16_t*)(_notifWavBuf + kWavHdrSize);
    uint32_t off = 0, max = kNotifMaxFrames;
    for (int i = 0; i < 2; i++) {
        off += rSweep(800, 1500, 70, pcm + off * 2, max - off);
        off += rSilence(50,          pcm + off * 2, max - off);
    }
    _playNotifWav(off);
}

void AudioService::playHolaRobot() {
    if (!_ready || !_notifWavBuf) return;
    int16_t* pcm = (int16_t*)(_notifWavBuf + kWavHdrSize);
    uint32_t off = 0, max = kNotifMaxFrames;
    off += rSweep(523,  523, 60,  pcm + off * 2, max - off);   // C5
    off += rSweep(659,  659, 60,  pcm + off * 2, max - off);   // E5
    off += rSweep(784,  784, 60,  pcm + off * 2, max - off);   // G5
    off += rSweep(784, 1800, 120, pcm + off * 2, max - off);   // barrido final
    _playNotifWav(off);
}

void AudioService::playAlegreStart() {
    if (!_ready || !_notifWavBuf) return;
    int16_t* pcm = (int16_t*)(_notifWavBuf + kWavHdrSize);
    uint32_t off = 0, max = kNotifMaxFrames;
    off += rSweep( 600,  900,  80, pcm + off * 2, max - off);
    off += rSilence(20,            pcm + off * 2, max - off);
    off += rSweep( 900, 1400,  80, pcm + off * 2, max - off);
    off += rSweep(1400, 1800, 150, pcm + off * 2, max - off);
    _playNotifWav(off);
}

void AudioService::playInformativoPaused() {
    if (!_ready || !_notifWavBuf) return;
    int16_t* pcm = (int16_t*)(_notifWavBuf + kWavHdrSize);
    uint32_t off = 0, max = kNotifMaxFrames;
    off += rSweep(880, 880, 120, pcm + off * 2, max - off);
    off += rSilence(40,          pcm + off * 2, max - off);
    off += rSweep(660, 660, 160, pcm + off * 2, max - off);
    _playNotifWav(off);
}

void AudioService::playTristeCancelled() {
    if (!_ready || !_notifWavBuf) return;
    int16_t* pcm = (int16_t*)(_notifWavBuf + kWavHdrSize);
    uint32_t off = 0, max = kNotifMaxFrames;
    off += rSweep(400, 180, 350, pcm + off * 2, max - off);
    off += rSilence(10,          pcm + off * 2, max - off);
    off += rSweep(180, 120, 250, pcm + off * 2, max - off);
    _playNotifWav(off);
}

void AudioService::playAlertaError() {
    if (!_ready || !_notifWavBuf) return;
    int16_t* pcm = (int16_t*)(_notifWavBuf + kWavHdrSize);
    uint32_t off = 0, max = kNotifMaxFrames;
    for (int i = 0; i < 3; i++) {
        off += rSweep(1500,  900, 70, pcm + off * 2, max - off);
        off += rSweep( 900, 1500, 70, pcm + off * 2, max - off);
    }
    _playNotifWav(off);
}

// =============================================================================
// playNotification
// =============================================================================
void AudioService::playNotification(std::function<void()> soundFn) {
    if (!_ready || !soundFn) return;
    soundFn();
}
