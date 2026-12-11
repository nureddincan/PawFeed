#pragma once

#include <Arduino.h>

namespace HardwareConfig {
    // Serial Monitor Baud Rate
    constexpr uint32_t SERIAL_BAUD_RATE = 115200;

    // HC-SR04 Ultrasonic Sensor Pins (ECHO uses 1k/2k voltage divider -> 3.3V)
    constexpr uint8_t PIN_ULTRASONIC_TRIG = 5; 
    constexpr uint8_t PIN_ULTRASONIC_ECHO = 17; // ESP32 ECHO Pin (3.3V safe) HC-SR04 ECHO Pin -> 1k resistor -> ESP32 Pin 17 -> 2k resistor -> GND (Voltage Divider to reduce 5V to ~3.3V)

    // 28BYJ-48 Stepper Motor Pins (ULN2003 Driver)
    constexpr uint8_t PIN_MOTOR_IN1 = 25;
    constexpr uint8_t PIN_MOTOR_IN2 = 26;
    constexpr uint8_t PIN_MOTOR_IN3 = 32;
    constexpr uint8_t PIN_MOTOR_IN4 = 33;

    // DFPlayer Mini UART2 Pins (TX goes through 1k resistor to DFPlayer RX)
    constexpr uint8_t PIN_DFPLAYER_RX = 16; // ESP32 RX2 <- DFPlayer TX
    constexpr uint8_t PIN_DFPLAYER_TX = 22; // ESP32 TX2 -> DFPlayer RX
    constexpr uint32_t DFPLAYER_BAUD_RATE = 9600;

    // HX711 Load Cell Pins
    constexpr uint8_t PIN_HX711_DT  = 19; // HX711 Data Pin
    constexpr uint8_t PIN_HX711_SCK = 18; // HX711 Clock Pin
}

namespace SystemConfig {
    // Pet Detection Settings
    constexpr float DETECTION_THRESHOLD_CM = 25.0f; // Trigger detection if object is within 25 cm
    constexpr uint32_t SENSOR_POLL_INTERVAL_MS = 250; // Poll sensor every 250ms
    constexpr uint32_t DETECTION_COOLDOWN_MS = 15000; // Prevent duplicate triggers for 15s

    // Stepper Motor Settings (28BYJ-48 Full-Step Mode)
    constexpr int STEPS_PER_REVOLUTION = 2048; // 28BYJ-48 has 2048 steps per full rotation
    constexpr int MOTOR_SPEED_RPM = 12; // Motor speed in RPM
    constexpr int DEFAULT_PORTION_STEPS = 1024; // Half rotation (180 degrees)

    // Audio Settings
    constexpr uint8_t DEFAULT_AUDIO_VOLUME = 25; // Range: 0 to 30
    constexpr uint16_t CALL_PET_TRACK_ID = 1;    // SD Card: /0001.mp3
}