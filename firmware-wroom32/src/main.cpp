#include <Arduino.h>
#include "config.h"
#include "ultrasonic_sensor.h"
#include "feeder_motor.h"
#include "audio_player.h"

// Global instances of the hardware components
UltrasonicSensor ultrasonic(
    HardwareConfig::PIN_ULTRASONIC_TRIG,
    HardwareConfig::PIN_ULTRASONIC_ECHO
);

FeederMotor feederMotor(
    SystemConfig::STEPS_PER_REVOLUTION,
    HardwareConfig::PIN_MOTOR_IN1,
    HardwareConfig::PIN_MOTOR_IN2,
    HardwareConfig::PIN_MOTOR_IN3,
    HardwareConfig::PIN_MOTOR_IN4
);

AudioPlayer audioPlayer(
    HardwareConfig::PIN_DFPLAYER_RX,
    HardwareConfig::PIN_DFPLAYER_TX,
    HardwareConfig::DFPLAYER_BAUD_RATE
);

uint32_t lastSensorPollMs = 0;
uint32_t lastDetectionTriggerMs = 0;

// Triggers the feeding cycle: plays audio and dispenses food
void triggerFeedingCycle() {
    Serial.println("[SYSTEM] Executing feeding cycle...");
    audioPlayer.playTrack(SystemConfig::CALL_PET_TRACK_ID);
    feederMotor.dispenseSteps(SystemConfig::DEFAULT_PORTION_STEPS);
}

void handlePetDetection() {
    uint32_t now = millis();

    if (now - lastSensorPollMs < SystemConfig::SENSOR_POLL_INTERVAL_MS) {
        return;
    }
    lastSensorPollMs = now;

    float distanceCm = ultrasonic.getFilteredDistanceCm();
    if (distanceCm > 0.0f && distanceCm <= SystemConfig::DETECTION_THRESHOLD_CM) {
        if (now - lastDetectionTriggerMs >= SystemConfig::DETECTION_COOLDOWN_MS) {
            lastDetectionTriggerMs = now;
            Serial.printf("[SENSOR] Pet detected at %.1f cm! (Firebase camera trigger hook)\n", distanceCm);
            // Set Firebase "/camera/trigger" = true here
        }
    }
}

void handleSerialDebugCommands() {
    if (Serial.available() > 0) {
        char cmd = static_cast<char>(Serial.read());
        if (cmd == 'f' || cmd == 'F') {
            Serial.println("[DEBUG] Manual feed command received via Serial.");
            triggerFeedingCycle();
        } else if (cmd == 'a' || cmd == 'A') {
            Serial.println("[DEBUG] Manual audio test command received.");
            audioPlayer.playTrack(SystemConfig::CALL_PET_TRACK_ID);
        }
    }
}

void setup() {
    Serial.begin(HardwareConfig::SERIAL_BAUD_RATE);
    delay(500);
    Serial.println("\n=== PawFeed Firmware Booting ===");

    ultrasonic.begin();
    feederMotor.begin(SystemConfig::MOTOR_SPEED_RPM);
    audioPlayer.begin(SystemConfig::DEFAULT_AUDIO_VOLUME);

    Serial.println("[SYSTEM] Initialization complete.");
    Serial.println("[HELP] Send 'f' to test Feed+Audio, 'a' to test Audio only.");
}

void loop() {
    handlePetDetection();
    handleSerialDebugCommands();
}