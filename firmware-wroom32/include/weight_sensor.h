#pragma once

#include <Arduino.h>
#include <HX711.h>

// Reads the HX711 continuously in its own FreeRTOS task, so Wi-Fi/Firebase calls in loop()
// cannot delay the measurement. Getters return the latest filtered value immediately.
class WeightSensor {
public:
    WeightSensor(uint8_t dtPin, uint8_t sckPin);
    bool begin(float calibrationFactor); // Warms up, tares and starts the sampling task
    void tare();                         // Requests a new zero point (done by the task in about 1 s)
    float getWeightGrams() const;        // Latest weight, never negative; -1 if the HX711 stopped responding
    float getSignedGrams() const;        // Latest weight without clamping (for debugging drift)
    bool isStable() const;               // True once the reading has settled
    void setCalibrationFactor(float factor);
    float getCalibrationFactor() const;

private:
    static constexpr uint8_t HISTORY_SIZE = 16;
    static constexpr uint8_t TARE_SAMPLES = 10;
    static constexpr uint8_t STABLE_SAMPLES = 4;

    static void taskEntry(void* self);
    void processSample(int32_t raw);

    uint8_t _dtPin;
    uint8_t _sckPin;
    HX711 _scale;

    volatile float _calibrationFactor = 1.0f;
    volatile float _filtered = 0.0f;
    volatile uint8_t _stableCount = 0;
    volatile uint32_t _lastSampleMs = 0;
    volatile bool _started = false;

    volatile bool _tareRequested = false;
    uint8_t _tareCount = 0;
    int64_t _tareSum = 0;
    double _offset = 0.0;

    int32_t _history[HISTORY_SIZE] = {0};
    uint8_t _head = 0;
};
