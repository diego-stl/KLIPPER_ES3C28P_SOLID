#pragma once
// =============================================================================
// LedService.h — Control del LED RGB/RGBW trasero.
//
// SRP: Responsabilidad única de controlar el LED físico.
// =============================================================================
#include <stdint.h>
#include <Adafruit_NeoPixel.h>

class LedService {
public:
    LedService(uint8_t pin = 42, uint8_t count = 1);
    ~LedService();

    void init();
    void setRed();
    void setGreen();
    void setBlue();
    void setColor(uint8_t r, uint8_t g, uint8_t b, uint8_t w = 0);
    void turnOff();
    void runGradientTest();

private:
    uint8_t _pin;
    uint8_t _count;
    Adafruit_NeoPixel* _strip;
};
