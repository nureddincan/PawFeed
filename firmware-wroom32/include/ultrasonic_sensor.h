#pragma once

#include <Arduino.h>

// UltrasonicSensor class encapsulates the functionality of an HC-SR04 ultrasonic sensor, providing methods to initialize the sensor, read distance measurements, and determine if a pet is detected based on a specified threshold.
class UltrasonicSensor {
public:
    UltrasonicSensor(uint8_t trigPin, uint8_t echoPin);
    void begin();
    float getFilteredDistanceCm();
    bool isPetDetected(float thresholdCm);

private:
    uint8_t _trigPin;
    uint8_t _echoPin;
    static constexpr uint32_t PULSE_TIMEOUT_US = 25000; // Maximum duration to wait for the echo pulse (in microseconds) before considering it a timeout (25ms corresponds to ~4.3 meters, which is beyond the sensor's range)
    float readSingleDistanceCm(); // Reads a single distance measurement from the ultrasonic sensor in centimeters. Returns -1.0f if the reading is out of range or times out.
};