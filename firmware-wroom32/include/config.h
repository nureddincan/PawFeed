#pragma once

#include <Arduino.h>

namespace NetworkConfig {
    constexpr const char* WIFI_SSID = "ADD YOUR WIFI SSID HERE";
    constexpr const char* WIFI_PASSWORD = "ADD YOUR WIFI PASSWORD HERE";

    // Firebase Realtime Database Credentials
    constexpr const char* FIREBASE_API_KEY = " ADD YOUR FIREBASE API KEY HERE";
    constexpr const char* FIREBASE_DB_URL  = "https://ADD-YOUR-FIREBASE-PROJECT-NAME.firebaseio.com/"; // Replace with your Firebase Realtime Database URL

    // Firebase JSON Paths (Shared contract with ESP32-CAM & Mobile App)
    constexpr const char* PATH_REMAINING_WEIGHT = "/feeder/remaining_weight_g";
    constexpr const char* PATH_MANUAL_FEED      = "/feeder/manual_feed_trigger";
    constexpr const char* PATH_PORTION_STEPS    = "/feeder/portion_steps";
    constexpr const char* PATH_CAMERA_TRIGGER   = "/camera/trigger";
}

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

    // Load Cell Settings (5kg Load Cell)
    // New factor = old factor * (measured g / real g)
    constexpr float DEFAULT_CALIBRATION_FACTOR = -410.00f; // Initial calibration factor for 5kg load cell
    constexpr uint32_t WEIGHT_WARMUP_MS = 5000; // Let the HX711 settle before the boot tare
    constexpr float WEIGHT_STEP_G = 3.0f;        // A bigger change than this is applied instantly
    constexpr float WEIGHT_STABLE_BAND_G = 1.0f; // Reading counts as settled within this band
    constexpr float WEIGHT_ZERO_BAND_G = 2.0f;   // Auto-zero only works this close to 0 g
    constexpr float WEIGHT_PUBLISH_DELTA_G = 1.0f; // Publish immediately when weight changes this much
    constexpr float WEIGHT_NOISE_FLOOR_G = 1.5f; // Ignore readings below 1.5 grams to reduce noise

    // Cloud Sync Timers
    constexpr uint32_t WEIGHT_SYNC_INTERVAL_MS = 3000; // Sync weight to Firebase every 3 seconds
    constexpr uint32_t CLOUD_POLL_INTERVAL_MS  = 1000; // Poll Firebase for updates every 1 second
}