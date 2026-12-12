#include "cloud_service.h"
#include "config.h"
#include <addons/TokenHelper.h>
#include <addons/RTDBHelper.h>

// CloudService class implementation
CloudService::CloudService()
    : _isFirebaseReady(false), _lastReconnectAttemptMs(0) {}

// Initializes the cloud service, including Wi-Fi and Firebase connections. Returns true if initialization is successful, false otherwise.
bool CloudService::begin() {
    connectWiFi();
    if (WiFi.status() == WL_CONNECTED) {
        initFirebase(); // Initialize Firebase only if Wi-Fi is connected
    }
    return _isFirebaseReady;
}

// Maintains the connection to the cloud service, handling reconnections if necessary. Should be called periodically in the main loop.
void CloudService::connectWiFi() {
    Serial.printf("[WIFI] Connecting to %s", NetworkConfig::WIFI_SSID);
    WiFi.mode(WIFI_STA); // Set Wi-Fi mode to Station (client) mode
    WiFi.begin(NetworkConfig::WIFI_SSID, NetworkConfig::WIFI_PASSWORD);

    uint32_t startAttempt = millis(); // Record the start time of the connection attempt
    while (WiFi.status() != WL_CONNECTED && millis() - startAttempt < 15000) {
        delay(500);
        Serial.print(".");
    }

    if (WiFi.status() == WL_CONNECTED) {
        Serial.printf("\n[WIFI] Connected! IP: %s\n", WiFi.localIP().toString().c_str());
    } else {
        Serial.println("\n[WIFI] WARNING: Connection timeout. Will retry in background.");
    }
}

// Initializes Firebase with the provided configuration and authentication details. Sets up necessary parameters for Firebase operations.
void CloudService::initFirebase() {
    _config.api_key = NetworkConfig::FIREBASE_API_KEY;
    _config.database_url = NetworkConfig::FIREBASE_DB_URL;
    _config.token_status_callback = tokenStatusCallback;

    // Sign in anonymously (requires Anonymous Auth enabled in Firebase Console)
    if (Firebase.signUp(&_config, &_auth, "", "")) {
        Serial.println("[FIREBASE] Anonymous authentication succeeded.");
        _isFirebaseReady = true;
    } else {
        Serial.printf("[FIREBASE] Auth error: %s\n", _config.signer.signupError.message.c_str());
        _isFirebaseReady = false;
        return;
    }

    Firebase.begin(&_config, &_auth); // Initialize Firebase with the configuration and authentication objects
    Firebase.reconnectWiFi(true); // Enable automatic Wi-Fi reconnection for Firebase
}

// Maintains the connection to the cloud service, handling reconnections if necessary. Should be called periodically in the main loop.
void CloudService::maintainConnection() {
    if (WiFi.status() != WL_CONNECTED) {
        uint32_t now = millis();
        if (now - _lastReconnectAttemptMs >= 10000) {
            _lastReconnectAttemptMs = now;
            Serial.println("[WIFI] Reconnecting...");
            WiFi.disconnect();
            WiFi.begin(NetworkConfig::WIFI_SSID, NetworkConfig::WIFI_PASSWORD);
        }
    } else if (!_isFirebaseReady) {
        initFirebase();
    }
}

// Checks if the device is currently connected to the cloud service. Returns true if connected, false otherwise.
bool CloudService::isConnected() {
    return (WiFi.status() == WL_CONNECTED && _isFirebaseReady && Firebase.ready());
}

// Publishes the weight measurement to the cloud service. Returns true if the data is successfully sent, false otherwise.
bool CloudService::publishWeight(float weightGrams) {
    if (!isConnected() || weightGrams < 0.0f) return false;

    if (Firebase.RTDB.setFloat(&_fbdo, NetworkConfig::PATH_REMAINING_WEIGHT, weightGrams)) {
        Serial.printf("[FIREBASE] Weight synced: %.1f g\n", weightGrams);
        return true;
    }

    Serial.printf("[FIREBASE] Failed to sync weight: %s\n", _fbdo.errorReason().c_str());
    return false;
}

bool CloudService::triggerCameraCapture() {
    if (!isConnected()) return false;

    if (Firebase.RTDB.setBool(&_fbdo, NetworkConfig::PATH_CAMERA_TRIGGER, true)) {
        Serial.println("[FIREBASE] Camera capture triggered (/camera/trigger = true).");
        return true;
    }

    Serial.printf("[FIREBASE] Failed to trigger camera: %s\n", _fbdo.errorReason().c_str());
    return false;
}

bool CloudService::consumeManualFeedRequest(int& outPortionSteps) {
    if (!isConnected()) return false;

    if (Firebase.RTDB.getBool(&_fbdo, NetworkConfig::PATH_MANUAL_FEED)) {
        if (_fbdo.dataType() == "boolean" && _fbdo.boolData()) {
            // Reset trigger immediately to prevent duplicate feeding
            Firebase.RTDB.setBool(&_fbdo, NetworkConfig::PATH_MANUAL_FEED, false);

            // Read custom portion size if set in Firebase, otherwise use default
            if (Firebase.RTDB.getInt(&_fbdo, NetworkConfig::PATH_PORTION_STEPS) &&
                _fbdo.dataType() == "int" && _fbdo.intData() > 0) {
                outPortionSteps = _fbdo.intData();
            } else {
                outPortionSteps = SystemConfig::DEFAULT_PORTION_STEPS;
            }
            return true;
        }
    }
    return false;
}