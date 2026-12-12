#include "weight_sensor.h"
#include "config.h"

WeightSensor::WeightSensor(uint8_t dtPin, uint8_t sckPin)
    : _dtPin(dtPin), _sckPin(sckPin) {}

bool WeightSensor::begin(float calibrationFactor) {
    _scale.begin(_dtPin, _sckPin);

    if (!_scale.wait_ready_timeout(1000)) {
        Serial.println("[WEIGHT] ERROR: HX711 not found! Check DT/SCK wiring.");
        return false;
    }
    setCalibrationFactor(calibrationFactor);

    // The first seconds after power-up drift the most: read and discard them before taring
    Serial.println("[WEIGHT] Warming up, keep the bowl empty...");
    uint32_t start = millis();
    while (millis() - start < SystemConfig::WEIGHT_WARMUP_MS) {
        if (_scale.wait_ready_timeout(200)) _scale.read();
    }

    tare();
    // Priority 2 (higher than loop) on the same core as loop()
    xTaskCreatePinnedToCore(taskEntry, "weight", 3072, this, 2, nullptr, 1);

    start = millis();
    while (_tareRequested && millis() - start < 3000) delay(10);
    _started = true;

    Serial.println("[WEIGHT] HX711 Load Cell ready and tared.");
    return true;
}

// After this point only this task talks to the HX711
void WeightSensor::taskEntry(void* self) {
    WeightSensor* sensor = static_cast<WeightSensor*>(self);
    for (;;) {
        if (sensor->_scale.is_ready()) {
            sensor->processSample(sensor->_scale.read());
        }
        vTaskDelay(pdMS_TO_TICKS(5));
    }
}

void WeightSensor::processSample(int32_t raw) {
    _lastSampleMs = millis();
    _history[_head] = raw;
    _head = (_head + 1) % HISTORY_SIZE;

    if (_tareRequested) {
        _tareSum += raw;
        if (++_tareCount >= TARE_SAMPLES) {
            _offset = static_cast<double>(_tareSum) / _tareCount;
            _filtered = 0.0f;
            _stableCount = 0;
            _tareRequested = false;
        }
        return;
    }

    // Median of the last 3 samples removes single spikes without adding much delay
    int32_t a = _history[(_head + HISTORY_SIZE - 1) % HISTORY_SIZE];
    int32_t b = _history[(_head + HISTORY_SIZE - 2) % HISTORY_SIZE];
    int32_t c = _history[(_head + HISTORY_SIZE - 3) % HISTORY_SIZE];
    int32_t median = max(min(a, b), min(max(a, b), c));

    float grams = static_cast<float>((median - _offset) / _calibrationFactor);
    float diff = grams - _filtered;

    if (fabsf(diff) > SystemConfig::WEIGHT_STEP_G) {
        // Real weight change: jump straight to it instead of averaging slowly
        _filtered = grams;
        _stableCount = 0;
    } else {
        // Small noise: light smoothing
        _filtered = _filtered + 0.3f * diff;
        if (fabsf(diff) >= SystemConfig::WEIGHT_STABLE_BAND_G) _stableCount = 0;
        else if (_stableCount < STABLE_SAMPLES) _stableCount++;
    }

    // Auto-zero: follow slow drift while the bowl is empty
    if (_stableCount >= STABLE_SAMPLES && fabsf(_filtered) < SystemConfig::WEIGHT_ZERO_BAND_G) {
        _offset += 0.02 * (median - _offset);
    }
}

void WeightSensor::tare() {
    _tareSum = 0;
    _tareCount = 0;
    _tareRequested = true;
}

float WeightSensor::getSignedGrams() const {
    return _filtered;
}

float WeightSensor::getWeightGrams() const {
    uint32_t last = _lastSampleMs;
    if (!_started || millis() - last > 500) return -1.0f;

    float grams = _filtered;
    return grams < SystemConfig::WEIGHT_NOISE_FLOOR_G ? 0.0f : grams;
}

bool WeightSensor::isStable() const {
    return _started && _stableCount >= STABLE_SAMPLES;
}

void WeightSensor::setCalibrationFactor(float factor) {
    if (factor == 0.0f) return;
    _calibrationFactor = factor;
}

float WeightSensor::getCalibrationFactor() const {
    return _calibrationFactor;
}
