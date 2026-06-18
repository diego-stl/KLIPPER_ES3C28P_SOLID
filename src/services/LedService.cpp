#include "LedService.h"
#include <Arduino.h>

LedService::LedService(uint8_t pin, uint8_t count) : _pin(pin), _count(count), _strip(nullptr) {
}

LedService::~LedService() {
    if (_strip) {
        delete _strip;
    }
}

void LedService::init() {
    if (!_strip) {
        _strip = new Adafruit_NeoPixel(_count, _pin, NEO_GRBW + NEO_KHZ800);
    }
    _strip->begin();
    _strip->show(); // Apagar todos al iniciar
    _strip->setBrightness(255); // Ajustar brillo al máximo
}

void LedService::setRed() {
    setColor(255, 0, 0, 0);
}

void LedService::setGreen() {
    setColor(0, 255, 0, 0);
}

void LedService::setBlue() {
    setColor(0, 0, 255, 0);
}

void LedService::setColor(uint8_t r, uint8_t g, uint8_t b, uint8_t w) {
    if (!_strip) return;
    for (uint16_t i = 0; i < _count; i++) {
        _strip->setPixelColor(i, _strip->Color(r, g, b, w));
    }
    _strip->show();
}

void LedService::turnOff() {
    setColor(0, 0, 0, 0);
}

void LedService::runGradientTest() {
    if (!_strip) return;
    
    // Gradiente usando la rueda de color (color wheel)
    for (int j = 0; j < 256; j++) {
        int WheelPos = 255 - j;
        uint8_t r = 0, g = 0, b = 0;
        if (WheelPos < 85) {
            r = 255 - WheelPos * 3;
            g = 0;
            b = WheelPos * 3;
        } else if (WheelPos < 170) {
            WheelPos -= 85;
            r = 0;
            g = WheelPos * 3;
            b = 255 - WheelPos * 3;
        } else {
            WheelPos -= 170;
            r = WheelPos * 3;
            g = 255 - WheelPos * 3;
            b = 0;
        }
        
        setColor(r, g, b, 0);
        delay(10); // Un pequeño retardo para suavizar la transición (~2.5 segundos en total)
    }
    
    // Apagar al final del test
    turnOff();
}
