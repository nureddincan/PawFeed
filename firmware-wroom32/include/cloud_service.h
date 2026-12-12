#pragma once

#include <Arduino.h>
#include <WiFi.h>
#include <Firebase_ESP_Client.h>

class CloudService {
public:
    CloudService();
    bool begin(); // Initializes the cloud service, including Wi-Fi and Firebase connections. Returns true if initialization is successful, false otherwise.
    void maintainConnection(); // Maintains the connection to the cloud service, handling reconnections if necessary. Should be called periodically in the main loop.
    bool isConnected(); // Checks if the device is currently connected to the cloud service. Returns true if connected, false otherwise.

    bool publishWeight(float weightGrams); // Publishes the weight measurement to the cloud service. Returns true if the data is successfully sent, false otherwise.
    bool triggerCameraCapture(); // Triggers a camera capture. Returns true if the command is successfully sent, false otherwise.
    bool consumeManualFeedRequest(int& outPortionSteps); // Consumes a manual feed request from the cloud service. If a request is available, it sets outPortionSteps to the requested portion steps and returns true. Returns false if no request is available.

private:
    FirebaseData _fbdo; // Firebase Data object for handling Firebase operations
    FirebaseAuth _auth; // Firebase Authentication object for managing authentication
    FirebaseConfig _config; // Firebase Configuration object for setting up Firebase parameters
    bool _isFirebaseReady; // Flag indicating whether Firebase is ready for operations
    uint32_t _lastReconnectAttemptMs; // Timestamp of the last reconnection attempt to manage reconnection intervals

    void connectWiFi(); // Connects to the configured Wi-Fi network. Handles connection attempts and timeouts.
    void initFirebase(); // Initializes Firebase with the provided configuration and authentication details. Sets up necessary parameters for Firebase operations.
};