#include "ultrasonic_sensor.h"

UltrasonicSensor::UltrasonicSensor(uint8_t trigPin, uint8_t echoPin)
    : _trigPin(trigPin), _echoPin(echoPin) {}

void UltrasonicSensor::begin() {
    pinMode(_trigPin, OUTPUT); // Set the trigger pin as an OUTPUT to send ultrasonic pulses
    pinMode(_echoPin, INPUT); // Set the echo pin as an INPUT to receive the reflected ultrasonic pulses
    digitalWrite(_trigPin, LOW); // Ensure the trigger pin is LOW initially to avoid false readings
}

// Reads a single distance measurement from the ultrasonic sensor in centimeters. Returns -1.0f if the reading is out of range or times out.
float UltrasonicSensor::readSingleDistanceCm() {
    digitalWrite(_trigPin, LOW); // Ensure the trigger pin is LOW before sending the trigger pulse
    delayMicroseconds(2);   // Ensure a clean LOW pulse before sending the trigger pulse
    digitalWrite(_trigPin, HIGH); // Send a 10-microsecond HIGH pulse to trigger the ultrasonic sensor
    delayMicroseconds(10); // Wait for 10 microseconds to ensure the pulse is long enough for the sensor to detect
    digitalWrite(_trigPin, LOW); // Set the trigger pin LOW again to complete the pulse

    uint32_t duration = pulseIn(_echoPin, HIGH, PULSE_TIMEOUT_US); // Measure the duration of the echo pulse in microseconds, with a timeout to prevent blocking indefinitely

    // If the duration is zero, it indicates that the pulse was not received within the timeout period, which means the object is out of range or there was a timeout.
    if (duration == 0) {
        return -1.0f; // Out of range or timeout
    }

    // Speed of sound = 0.0343 cm/us (round-trip divided by 2)
    return (duration * 0.0343f) / 2.0f;
}

// Returns the median of three distance measurements to filter out noise and provide a more stable reading. If all readings are invalid, returns -1.0f.
float UltrasonicSensor::getFilteredDistanceCm() {
    float samples[3];
    uint8_t validCount = 0;

    for (uint8_t i = 0; i < 3; i++) {
        float dist = readSingleDistanceCm();
        if (dist > 0.0f) {
            samples[validCount++] = dist;
        }
        delay(10); // Small delay between readings to allow the sensor to stabilize and avoid interference from previous pulses
    }

    if (validCount == 0) {
        return -1.0f;
    }

    // If less than 3 valid samples, return the first valid sample
    if (validCount < 3) {
        return samples[0];
    }

    // Simple 3-element median filter to reject noise spikes
    if (samples[0] > samples[1]) std::swap(samples[0], samples[1]); // Ensure samples[0] <= samples[1]
    if (samples[1] > samples[2]) std::swap(samples[1], samples[2]); // Ensure samples[1] <= samples[2]
    if (samples[0] > samples[1]) std::swap(samples[0], samples[1]); // Ensure samples[0] <= samples[1] again after the second swap

    return samples[1];
}

bool UltrasonicSensor::isPetDetected(float thresholdCm) {
    float distance = getFilteredDistanceCm();
    return (distance > 0.0f && distance <= thresholdCm);
}