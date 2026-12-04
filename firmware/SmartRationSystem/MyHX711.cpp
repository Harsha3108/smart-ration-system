#include "MyHX711.h"

MyHX711::MyHX711() {}

bool MyHX711::begin(uint8_t dataPin, uint8_t clockPin) {
    _hx.begin(dataPin, clockPin);   // void return → always true
    return true;
}

bool MyHX711::isReady() {
    return _hx.is_ready();
}

bool MyHX711::setGain(uint8_t gain) {
    _hx.set_gain(gain);             // void → return true for compatibility
    return true;
}

float MyHX711::read() {
    // HX711::read returns float (or long); we forward directly
    return _hx.read();
}

bool MyHX711::waitReadyRetry(uint8_t retries, uint32_t delay_ms) {
    return _hx.wait_ready_retry(retries, delay_ms);
}

float MyHX711::readAverage(uint8_t times) {
    return _hx.read_average(times);
}

float MyHX711::getValue(uint8_t times) {
    return _hx.get_value(times);
}

float MyHX711::getUnits(uint8_t times) {
    if (_scale == 0.0f) _scale = 1.0f;
    return getValue(times) / _scale;
}

bool MyHX711::setScale(float scale) {
    _scale = scale;
    _hx.set_scale(scale);           // void → return true
    return true;
}

float MyHX711::getScale() const {
    return _scale;
}

bool MyHX711::setOffset(long offset) {
    _offset = offset;
    _hx.set_offset(offset);         // void → return true
    return true;
}

long MyHX711::getOffset() const {
    return _offset;
}