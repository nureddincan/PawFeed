#include <Arduino.h>
#include "config.h"
#include "ultrasonic_sensor.h"
#include "feeder_motor.h"
#include "audio_player.h"
#include "weight_sensor.h"
#include "cloud_service.h"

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

WeightSensor weightSensor(
    HardwareConfig::PIN_HX711_DT,
    HardwareConfig::PIN_HX711_SCK
);

CloudService cloudService;

uint32_t lastSensorPollMs = 0;
uint32_t lastDetectionTriggerMs = 0;
uint32_t lastWeightSyncMs = 0;
uint32_t lastCloudPollMs = 0;

// Triggers the feeding cycle: plays audio and dispenses food
void triggerFeedingCycle(int portionSteps = SystemConfig::DEFAULT_PORTION_STEPS) {
    Serial.printf("[SYSTEM] Executing feeding cycle (%d steps)...\n", portionSteps);
    audioPlayer.playTrack(SystemConfig::CALL_PET_TRACK_ID);
    feederMotor.dispenseSteps(portionSteps);

    // Sync updated bowl weight right after dispensing
    delay(800); // Let the food settle in the bowl
    float updatedWeight = weightSensor.getWeightGrams();
    if (updatedWeight >= 0.0f) {
        Serial.printf("[WEIGHT] Post-feed weight: %.1f g\n", updatedWeight);
        cloudService.publishWeight(updatedWeight);
    }
}

void handlePetDetection() {
    uint32_t now = millis();
    if (now - lastSensorPollMs < SystemConfig::SENSOR_POLL_INTERVAL_MS) return;
    lastSensorPollMs = now;

    float distanceCm = ultrasonic.getFilteredDistanceCm();
    if (distanceCm > 0.0f && distanceCm <= SystemConfig::DETECTION_THRESHOLD_CM) {
        if (now - lastDetectionTriggerMs >= SystemConfig::DETECTION_COOLDOWN_MS) {
            lastDetectionTriggerMs = now;
            Serial.printf("[SENSOR] Pet detected at %.1f cm!\n", distanceCm);
            cloudService.triggerCameraCapture();
        }
    }
}

void handleCloudTasks() {
    uint32_t now = millis();

    // 1. Upload food weight as soon as it changes, and also periodically
    static float lastReportedWeight = 0.0f;
    float currentWeight = weightSensor.getWeightGrams();
    bool changed = currentWeight >= 0.0f && weightSensor.isStable() &&
                   fabsf(currentWeight - lastReportedWeight) >= SystemConfig::WEIGHT_PUBLISH_DELTA_G;
    if (changed) {
        lastReportedWeight = currentWeight;
        Serial.printf("[WEIGHT] %.1f g\n", currentWeight);
    }
    if (changed || now - lastWeightSyncMs >= SystemConfig::WEIGHT_SYNC_INTERVAL_MS) {
        lastWeightSyncMs = now;
        if (currentWeight >= 0.0f) {
            cloudService.publishWeight(currentWeight);
        }
    }

    // 2. Poll for remote manual feeding command from Firebase / Mobile App
    if (now - lastCloudPollMs >= SystemConfig::CLOUD_POLL_INTERVAL_MS) {
        lastCloudPollMs = now;
        int requestedSteps = SystemConfig::DEFAULT_PORTION_STEPS;
        if (cloudService.consumeManualFeedRequest(requestedSteps)) {
            Serial.println("[CLOUD] Remote manual feed request received!");
            triggerFeedingCycle(requestedSteps);
        }
    }
}

void handleSerialDebugCommands() {
    if (Serial.available() > 0) {
        char cmd = static_cast<char>(Serial.read());
        switch (cmd) {
            case 'f':
            case 'F':
                triggerFeedingCycle();
                break;
            case 'a':
            case 'A':
                audioPlayer.playTrack(SystemConfig::CALL_PET_TRACK_ID);
                break;
            case 'w':
            case 'W': {
                Serial.printf("[DEBUG] Weight: %.1f g (unclamped %.1f g, %s)\n",
                              weightSensor.getWeightGrams(), weightSensor.getSignedGrams(),
                              weightSensor.isStable() ? "stable" : "changing");
                break;
            }
            case 't':
            case 'T':
                weightSensor.tare();
                break;
            default:
                break;
        }
    }
}

void setup() {
    Serial.begin(HardwareConfig::SERIAL_BAUD_RATE);
    delay(500);
    Serial.println("\n=== PawFeed Firmware Booting (Day 2 Cloud + Weight) ===");

    ultrasonic.begin();
    feederMotor.begin(SystemConfig::MOTOR_SPEED_RPM);
    audioPlayer.begin(SystemConfig::DEFAULT_AUDIO_VOLUME);
    cloudService.begin();
    // Tare after Wi-Fi is up, so the zero point is taken under normal power conditions
    weightSensor.begin(SystemConfig::DEFAULT_CALIBRATION_FACTOR);

    Serial.println("[SYSTEM] All modules initialized.");
    Serial.println("[HELP] Commands: 'f'=Feed, 'a'=Audio, 'w'=Weight, 't'=Tare");
}

void loop() {
    cloudService.maintainConnection(); // Ensure Wi-Fi and Firebase connections are maintained
    handlePetDetection(); // Check for pet presence and trigger camera if detected
    handleCloudTasks(); // Sync weight and check for remote feed requests
    handleSerialDebugCommands(); // Allow user to interact via Serial commands for testing
}