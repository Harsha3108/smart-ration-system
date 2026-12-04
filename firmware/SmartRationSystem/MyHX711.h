// MyHX711.h – thin wrapper that adapts the original HX711 API
// ------------------------------------------------------------
#ifndef MYHX711_H
#define MYHX711_H

#include <HX711.h>

class MyHX711 {
public:
    MyHX711();

    // Initialise the sensor – HX711::begin returns void, we always succeed
    bool begin(uint8_t dataPin, uint8_t clockPin);

    // Returns true when the HX711 is ready for a new reading.
    bool isReady();

    // Set gain – HX711::set_gain(uint8_t) returns void; wrapper returns true.
    bool setGain(uint8_t gain);

    // Read a raw value – HX711::read returns float (or long); we keep float.
    float read();

    // Wait until ready, retrying up to 'retries' times with 'delay_ms' pause.
    bool waitReadyRetry(uint8_t retries = 3, uint32_t delay_ms = 0);

    // Return the average of 'times' readings.
    float readAverage(uint8_t times = 10);

    // Get the raw value (average) without scaling.
    float getValue(uint8_t times = 1);

    // Convert the raw value to units using the current scale and offset.
    float getUnits(uint8_t times = 1);

    // Set the scaling factor (raw/units). HX711::set_scale returns void.
    bool setScale(float scale = 1.0f);

    // Retrieve the current scaling factor.
    float getScale() const;

    // Set a zero‑offset (tare value). HX711::set_offset returns void.
    bool setOffset(long offset);

    // Retrieve the current offset.
    long getOffset() const;

private:
    HX711 _hx;
    float _scale = 1.0f;
    long  _offset = 0;
};

#endif // MYHX711_H