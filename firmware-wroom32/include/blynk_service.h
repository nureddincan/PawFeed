#pragma once

#include <Arduino.h>
#include <Preferences.h>
#include <time.h>

// BlynkService keeps every Blynk-related call in one place.
// <BlynkSimpleEsp32.h> is included ONLY in blynk_service.cpp, because it defines the global
// Blynk object; including it in a second .cpp causes a "multiple definition" linker error.
// Wi-Fi itself is managed by CloudService, so Blynk.begin() (which blocks without Wi-Fi) is not used.
//
// Datastreams:
//   V0 BESLE (push)            -> feed request, handled in loop() by main.cpp
//   V1 hopper remaining (g)    <- device
//   V2 feed time (Time Input)  -> pending until Kaydet
//   V3 portion (g)             -> BESLE uses it at once; the timer uses it after Kaydet
//   V4 last visit (text)       <- device, when the distance sensor detects the pet
//   V5 Hazneyi Doldurdum (push)-> hopper reset to full
//   V6 bowl weight (g)         <- device
//   V7 Kaydet (push)           -> applies V2 + V3 and stores them in NVS
//   V8 Ölçümü Sıfırla (push)   -> tare: the current bowl weight becomes 0 (handled in loop() by main.cpp)
class BlynkService {
public:
    void begin();       // Loads saved settings, sets the auth token, tries a first connection. Call after CloudService::begin()
    void run();         // Call every loop(). Does nothing while Wi-Fi is down
    bool isConnected(); // True when the device is online in the Blynk app

    // Feed requests from the app
    bool consumeFeedRequest();         // True once after BESLE is pressed
    bool consumeScheduledFeed();       // True once when the saved feed time (V2) is reached
    bool consumeTareRequest();         // True once after Ölçümü Sıfırla (V8) is pressed
    int manualPortionGrams() const { return _pendingPortionGrams; } // BESLE uses the portion currently shown in the app
    void setFeeding(bool isFeeding);   // While true, new BESLE presses are ignored

    // Saved (applied) settings
    int portionGrams() const { return _portionGrams; }
    int feedTimeSec() const { return _feedTimeSec; } // Seconds after midnight, -1 if not set

    // App gauges
    void publishBowlWeight(float grams, bool force = false); // V6: call often; sends changes >= 2 g, max once per 5 s
                                                             // force = send now (after feeding and after tare)
    void reportVisit();                                 // V4: writes the current date and time ("13.12.2026 18:35")

    // Hopper bookkeeping
    int hopperRemainingGrams() const { return _hopperGrams; }
    void reportDispensed(float grams); // Subtracts from the hopper, saves it and updates V1

    // Called only by the BLYNK_WRITE / BLYNK_CONNECTED handlers in blynk_service.cpp
    void onConnected();
    void onFeedButton(int value);
    void onFeedTimeChanged(int secondsAfterMidnight);
    void onPortionChanged(int grams);
    void onHopperRefilled(int value);
    void onSaveButton(int value);
    void onTareButton(int value);

private:
    static constexpr uint32_t CONNECT_TIMEOUT_MS = 3000; // Max time a connection attempt may block

    Preferences _prefs;
    int _portionGrams = 0;
    int _feedTimeSec = -1;
    int _hopperGrams = 0;
    int _pendingPortionGrams = 0;
    int _pendingFeedTimeSec = -1;
    bool _feedRequested = false;
    bool _isFeeding = false;
    bool _tareRequested = false;
    int _lastBowlSent = -1;         // Last value written to V6 (-1 = nothing sent yet)
    uint32_t _lastBowlSentMs = 0;
    int _lastScheduledDay = -1;     // yyyymmdd of the last scheduled feeding (prevents feeding twice a day)

    void loadSettings();
    void publishHopper();
    static bool localTime(struct tm& out); // Local (UTC+3) time from NTP; false if not synced yet
};
