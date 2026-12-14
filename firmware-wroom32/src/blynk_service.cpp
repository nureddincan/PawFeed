#define BLYNK_PRINT Serial      // Print Blynk connection logs to the Serial Monitor
#include "secrets.h"            // BLYNK_TEMPLATE_ID / NAME / AUTH_TOKEN must come first
#include <BlynkSimpleEsp32.h>
#include "blynk_service.h"
#include "app_config.h"

namespace {
    BlynkService* s_service = nullptr; // Lets the BLYNK_WRITE handlers reach the instance

    constexpr const char* NVS_NAMESPACE = "pawfeed";
    constexpr const char* KEY_PORTION   = "portion_g";
    constexpr const char* KEY_FEED_TIME = "feed_time_s";
    constexpr const char* KEY_HOPPER    = "hopper_g";
    constexpr const char* KEY_LAST_DAY  = "last_sched_day";

    void printTime(const char* label, int seconds) {
        if (seconds < 0) {
            Serial.printf("%s not set\n", label);
        } else {
            Serial.printf("%s %02d:%02d\n", label, seconds / 3600, (seconds % 3600) / 60);
        }
    }
}

void BlynkService::begin() {
    s_service = this;
    loadSettings(); // Load saved settings from NVS before connecting to Blynk, so the app shows the correct values immediately

    // Clock for scheduled feeding. UTC is kept on purpose (Firebase also uses UTC);
    // local time is calculated with AppConfig::UTC_OFFSET_SEC.
    configTime(0, 0, "pool.ntp.org", "time.google.com");

    Blynk.config(BLYNK_AUTH_TOKEN); // Only stores the token and server; does not block

    if (WiFi.status() == WL_CONNECTED) {
        if (Blynk.connect(CONNECT_TIMEOUT_MS)) {
            Serial.println("[BLYNK] Connected.");
        } else {
            Serial.println("[BLYNK] WARNING: First connection failed. Will retry in loop().");
        }
    } else {
        Serial.println("[BLYNK] Wi-Fi not ready. Will connect in loop().");
    }
}

void BlynkService::run() {
    if (WiFi.status() != WL_CONNECTED) return; // Wi-Fi reconnection is handled by CloudService
    Blynk.run(); // Processes app commands and reconnects to Blynk by itself if needed
}

bool BlynkService::isConnected() {
    return Blynk.connected();
}

void BlynkService::loadSettings() {
    _prefs.begin(NVS_NAMESPACE, false);
    _portionGrams = _prefs.getInt(KEY_PORTION, AppConfig::DEFAULT_PORTION_G);
    _feedTimeSec  = _prefs.getInt(KEY_FEED_TIME, -1);
    _hopperGrams  = _prefs.getInt(KEY_HOPPER, AppConfig::HOPPER_CAPACITY_G);
    _lastScheduledDay = _prefs.getInt(KEY_LAST_DAY, -1);

    // Until the user edits something, the pending values equal the saved ones
    _pendingPortionGrams = _portionGrams;
    _pendingFeedTimeSec  = _feedTimeSec;

    Serial.printf("[BLYNK] Saved settings: portion %d g, hopper %d g, ", _portionGrams, _hopperGrams);
    printTime("feed time", _feedTimeSec);
}

void BlynkService::publishHopper() {
    if (Blynk.connected()) Blynk.virtualWrite(V1, _hopperGrams);
}

bool BlynkService::consumeFeedRequest() {
    if (!_feedRequested) return false;
    _feedRequested = false;
    return true;
}

bool BlynkService::localTime(struct tm& out) {
    time_t nowUtc = time(nullptr);
    if (nowUtc < 1700000000) return false; // NTP not synced yet
    time_t nowLocal = nowUtc + AppConfig::UTC_OFFSET_SEC;
    gmtime_r(&nowLocal, &out);
    return true;
}

void BlynkService::publishBowlWeight(float grams, bool force) {
    if (grams < 0.0f || !Blynk.connected()) return;

    int value = static_cast<int>(lroundf(grams));
    uint32_t now = millis();
    if (!force && _lastBowlSent >= 0) {
        if (abs(value - _lastBowlSent) < AppConfig::BOWL_PUBLISH_DELTA_G) return; // Noise, not a real change
        if (now - _lastBowlSentMs < AppConfig::BOWL_PUBLISH_MIN_INTERVAL_MS) return;
    }

    Blynk.virtualWrite(V6, value);
    _lastBowlSent = value;
    _lastBowlSentMs = now;
}

void BlynkService::reportVisit() {
    struct tm t;
    if (!localTime(t)) {
        Serial.println("[BLYNK] Visit not sent: clock not synced yet.");
        return;
    }

    char text[20];
    strftime(text, sizeof(text), "%d.%m.%Y %H:%M", &t); // %H = 24-hour clock
    if (Blynk.connected()) Blynk.virtualWrite(V4, text);
    Serial.printf("[BLYNK] Last visit: %s\n", text);
}

bool BlynkService::consumeScheduledFeed() {
    if (_feedTimeSec < 0) return false;

    struct tm t;
    if (!localTime(t)) return false;

    int today = (t.tm_year + 1900) * 10000 + (t.tm_mon + 1) * 100 + t.tm_mday;
    if (today == _lastScheduledDay) return false; // Already fed today

    int nowSec = t.tm_hour * 3600 + t.tm_min * 60 + t.tm_sec;
    if (nowSec < _feedTimeSec || nowSec >= _feedTimeSec + AppConfig::SCHEDULE_WINDOW_SEC) return false;

    _lastScheduledDay = today;
    _prefs.putInt(KEY_LAST_DAY, today); // Survives a reboot inside the window
    Serial.printf("[BLYNK] Scheduled feeding time %02d:%02d reached.\n", t.tm_hour, t.tm_min);
    return true;
}

bool BlynkService::consumeTareRequest() {
    if (!_tareRequested) return false;
    _tareRequested = false;
    return true;
}

void BlynkService::setFeeding(bool isFeeding) {
    _isFeeding = isFeeding;
}

void BlynkService::reportDispensed(float grams) {
    if (grams <= 0.0f) return;
    _hopperGrams = max(0, _hopperGrams - static_cast<int>(lroundf(grams)));
    _prefs.putInt(KEY_HOPPER, _hopperGrams);
    Serial.printf("[BLYNK] Hopper: %d g left\n", _hopperGrams);
    publishHopper();
}

// ---- Handlers (called from the Blynk macros below) ----

void BlynkService::onConnected() {
    // The device is the source of truth: show the saved values in the app.
    // Unsaved edits made while the device was offline are discarded.
    _pendingPortionGrams = _portionGrams;
    _pendingFeedTimeSec  = _feedTimeSec;
    Blynk.virtualWrite(V3, _portionGrams);
    publishHopper();
    _lastBowlSent = -1; // Send the bowl weight again right after (re)connecting
    Serial.println("[BLYNK] Online in the Blynk app.");
}

void BlynkService::onFeedButton(int value) {
    if (value != 1) return; // Push button: ignore the release (0)
    if (_isFeeding) {
        Serial.println("[BLYNK] BESLE ignored: feeding already in progress.");
        return;
    }
    _feedRequested = true; // Feeding runs in loop(), never inside a Blynk handler
    Serial.println("[BLYNK] BESLE pressed.");
}

void BlynkService::onFeedTimeChanged(int secondsAfterMidnight) {
    _pendingFeedTimeSec = secondsAfterMidnight;
    printTime("[BLYNK] Pending feed time (press Kaydet to apply):", _pendingFeedTimeSec);
}

void BlynkService::onPortionChanged(int grams) {
    _pendingPortionGrams = constrain(grams, AppConfig::MIN_PORTION_G, AppConfig::MAX_PORTION_G);
    Serial.printf("[BLYNK] Portion: %d g (BESLE uses it now; press Kaydet to use it for the timer)\n", _pendingPortionGrams);
}

void BlynkService::onHopperRefilled(int value) {
    if (value != 1) return;
    _hopperGrams = AppConfig::HOPPER_CAPACITY_G;
    _prefs.putInt(KEY_HOPPER, _hopperGrams);
    Serial.printf("[BLYNK] Hopper refilled: %d g\n", _hopperGrams);
    publishHopper();
}

void BlynkService::onSaveButton(int value) {
    if (value != 1) return;
    _portionGrams = _pendingPortionGrams;
    _feedTimeSec  = _pendingFeedTimeSec;
    _prefs.putInt(KEY_PORTION, _portionGrams);
    _prefs.putInt(KEY_FEED_TIME, _feedTimeSec);
    _lastScheduledDay = -1;              // A newly saved time may run again today
    _prefs.putInt(KEY_LAST_DAY, -1);
    Blynk.virtualWrite(V3, _portionGrams); // Confirm the applied portion in the app
    Serial.printf("[BLYNK] Saved: portion %d g, ", _portionGrams);
    printTime("feed time", _feedTimeSec);
}

void BlynkService::onTareButton(int value) {
    if (value != 1) return;
    if (_isFeeding) {
        Serial.println("[BLYNK] Tare ignored: feeding in progress.");
        return;
    }
    _tareRequested = true; // Tare runs in loop(), never inside a Blynk handler
    Serial.println("[BLYNK] Ölçümü Sıfırla pressed.");
}

// ---- Blynk macros ----

BLYNK_CONNECTED() {
    if (s_service) s_service->onConnected();
}

BLYNK_WRITE(V0) {
    if (s_service) s_service->onFeedButton(param.asInt());
}

BLYNK_WRITE(V2) {
    if (!s_service) return;
    TimeInputParam t(param);
    if (t.hasStartTime()) {
        s_service->onFeedTimeChanged(t.getStartHour() * 3600 + t.getStartMinute() * 60);
    } else {
        s_service->onFeedTimeChanged(-1); // Time cleared in the app
    }
}

BLYNK_WRITE(V3) {
    if (s_service) s_service->onPortionChanged(param.asInt());
}

BLYNK_WRITE(V5) {
    if (s_service) s_service->onHopperRefilled(param.asInt());
}

BLYNK_WRITE(V7) {
    if (s_service) s_service->onSaveButton(param.asInt());
}

BLYNK_WRITE(V8) {
    if (s_service) s_service->onTareButton(param.asInt());
}
