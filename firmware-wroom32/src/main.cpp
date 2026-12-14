#include <Arduino.h>
#include "config.h"
#include "ultrasonic_sensor.h"
#include "feeder_motor.h"
#include "audio_player.h"
#include "weight_sensor.h"
#include "cloud_service.h"
#include "blynk_service.h"
#include "app_config.h"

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
BlynkService blynkService;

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

// Waits without blocking the Blynk connection
void waitKeepingBlynkAlive(uint32_t ms) {
    uint32_t start = millis();
    while (millis() - start < ms) {
        blynkService.run();
        delay(10);
    }
}

// Feeding from the Blynk app (BESLE or the timer). The auger turns slowly without pauses and
// stops as soon as the bowl has gained targetGrams (the load cell is under the bowl).
// The existing triggerFeedingCycle() is unchanged.
void feedGramsClosedLoop(int targetGrams) {
    float startWeight = weightSensor.getWeightGrams();
    if (startWeight < 0.0f) {
        Serial.println("[FEED] ERROR: Weight sensor not responding, feeding cancelled.");
        return;
    }

    Serial.printf("[FEED] Target %d g (bowl now %.1f g)\n", targetGrams, startWeight);
    audioPlayer.playTrack(SystemConfig::CALL_PET_TRACK_ID);
    feederMotor.setSpeed(AppConfig::FEED_RPM);

    const int maxSteps = AppConfig::FEED_MAX_TURNS * AppConfig::STEPS_PER_TURN;
    const int forward = AppConfig::FEED_DIRECTION;
    int totalSteps = 0;            // Net forward steps (backward moves subtracted)
    int stepsSinceWiggle = 0;
    int stepsSinceProgress = 0;
    int jamRetries = 0;
    bool foodArrived = false;      // Jam detection starts only after the first kibble has reached the bowl
    bool slowMode = false;         // True after a jam: slower, stronger turning until food flows again
    float lastProgressG = 0.0f;
    float dispensed = 0.0f;
    while (totalSteps < maxSteps) {
        feederMotor.stepChunk(forward * AppConfig::FEED_CHUNK_STEPS); // No pause between chunks: the turn stays smooth
        totalSteps += AppConfig::FEED_CHUNK_STEPS;
        stepsSinceWiggle += AppConfig::FEED_CHUNK_STEPS;
        stepsSinceProgress += AppConfig::FEED_CHUNK_STEPS;
        blynkService.run();

        float now = weightSensor.getWeightGrams();
        if (now < 0.0f) break; // Sensor stopped responding: stop the motor to be safe
        dispensed = now - startWeight;
        if (dispensed >= targetGrams - AppConfig::FEED_STOP_MARGIN_G) {
            Serial.printf("[FEED] Portion reached at %.1f g, motor stopped.\n", dispensed);
            break;
        }

        if (dispensed >= lastProgressG + 1.0f) { // Food is coming out
            lastProgressG = dispensed;
            stepsSinceProgress = 0;
            if (slowMode) {
                slowMode = false;
                feederMotor.setSpeed(AppConfig::FEED_RPM); // Food flows again: back to normal speed
                Serial.println("[FEED] Food flowing again, normal speed.");
            }
            if (!foodArrived) {
                foodArrived = true;
                Serial.printf("[FEED] First food reached the bowl after %d degrees\n",
                              static_cast<int>(360L * totalSteps / AppConfig::STEPS_PER_TURN));
            }
        }

        if (foodArrived && stepsSinceProgress >= AppConfig::JAM_DETECT_STEPS) {
            // Nothing came out for half a turn: probably jammed
            if (++jamRetries > AppConfig::JAM_MAX_RETRIES) {
                Serial.println("[FEED] ERROR: Auger still jammed, giving up.");
                break;
            }
            Serial.printf("[FEED] Jam suspected (%.1f g so far), reversing (try %d/%d)\n",
                          dispensed, jamRetries, AppConfig::JAM_MAX_RETRIES);
            feederMotor.stepChunk(-forward * AppConfig::JAM_REVERSE_STEPS);
            totalSteps -= AppConfig::JAM_REVERSE_STEPS;
            feederMotor.setSpeed(AppConfig::JAM_RPM); // Push forward slower and stronger
            slowMode = true;
            stepsSinceProgress = 0;
            stepsSinceWiggle = 0;
            blynkService.run();
        } else if (AppConfig::WIGGLE_BACK_STEPS > 0 && stepsSinceWiggle >= AppConfig::WIGGLE_EVERY_STEPS) {
            // Short step back to loosen kibble before it gets pinched
            feederMotor.stepChunk(-forward * AppConfig::WIGGLE_BACK_STEPS);
            totalSteps -= AppConfig::WIGGLE_BACK_STEPS;
            stepsSinceWiggle = 0;
            blynkService.run();
        }
        if (totalSteps < 0) totalSteps = 0;
    }
    feederMotor.releaseCoils();
    int turnAngleDeg = static_cast<int>(360L * totalSteps / AppConfig::STEPS_PER_TURN);
    feederMotor.setSpeed(SystemConfig::MOTOR_SPEED_RPM); // Restore the speed used by the other feeding paths

    // Final measurement after the food has settled
    waitKeepingBlynkAlive(AppConfig::FEED_FINAL_SETTLE_MS);
    float endWeight = weightSensor.getWeightGrams();
    if (endWeight >= 0.0f) dispensed = endWeight - startWeight;
    if (dispensed < 0.0f) dispensed = 0.0f;

    Serial.printf("[FEED] Done: %.1f g dispensed, auger turned %d degrees\n", dispensed, turnAngleDeg);
    if (dispensed < targetGrams - AppConfig::FEED_STOP_MARGIN_G) {
        Serial.println("[FEED] WARNING: Target not reached. Hopper may be empty or the auger is jammed.");
    }

    blynkService.reportDispensed(dispensed);
    blynkService.publishBowlWeight(endWeight, true); // V6: show the new amount right after feeding
    if (endWeight >= 0.0f) cloudService.publishWeight(endWeight);
}

// V6: keeps the bowl gauge in the app up to date
void handleBlynkGauges() {
    blynkService.publishBowlWeight(weightSensor.getWeightGrams());
}

void handleBlynkCommands() {
    // V8 Ölçümü Sıfırla: whatever is on the scale now becomes 0 g
    if (blynkService.consumeTareRequest()) {
        weightSensor.tare();
        waitKeepingBlynkAlive(AppConfig::TARE_WAIT_MS);
        float weight = weightSensor.getWeightGrams();
        Serial.printf("[WEIGHT] Tare done, bowl now %.1f g\n", weight);
        blynkService.publishBowlWeight(weight, true); // V6 shows 0 right away
        if (weight >= 0.0f) cloudService.publishWeight(weight);
        return;
    }

    int portion = -1;
    if (blynkService.consumeFeedRequest()) {
        portion = blynkService.manualPortionGrams();   // BESLE: portion shown in the app
    } else if (blynkService.consumeScheduledFeed()) {
        portion = blynkService.portionGrams();         // Timer: portion saved with Kaydet
    }
    if (portion < 0) return;

    blynkService.setFeeding(true);
    feedGramsClosedLoop(portion);
    blynkService.setFeeding(false);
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
            blynkService.reportVisit(); // V4: last visit time in the app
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
    blynkService.begin(); // Uses the Wi-Fi connection opened by CloudService
    // Tare after Wi-Fi is up, so the zero point is taken under normal power conditions
    weightSensor.begin(SystemConfig::DEFAULT_CALIBRATION_FACTOR);

    Serial.println("[SYSTEM] All modules initialized.");
    Serial.println("[HELP] Commands: 'f'=Feed, 'a'=Audio, 'w'=Weight, 't'=Tare");
}

void loop() {
    cloudService.maintainConnection(); // Ensure Wi-Fi and Firebase connections are maintained
    blynkService.run(); // Process Blynk app commands and keep the Blynk connection alive
    handlePetDetection(); // Check for pet presence and trigger camera if detected
    handleCloudTasks(); // Sync weight and check for remote feed requests
    handleBlynkCommands(); // Feed on BESLE or when the saved feed time is reached
    handleBlynkGauges(); // Bowl weight to the app (V6)
    handleSerialDebugCommands(); // Allow user to interact via Serial commands for testing
}