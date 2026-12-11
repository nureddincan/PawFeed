#include "audio_player.h"

AudioPlayer::AudioPlayer(uint8_t rxPin, uint8_t txPin, uint32_t baudRate)
    : _rxPin(rxPin), _txPin(txPin), _baudRate(baudRate), _isInitialized(false) {}

bool AudioPlayer::begin(uint8_t volume) {
    Serial2.begin(_baudRate, SERIAL_8N1, _rxPin, _txPin); // Initialize Serial2 for communication with DFPlayer Mini
    delay(200); // Allow DFPlayer module to stabilize after power-up

    // Attempt to initialize the DFPlayer Mini
    if (!_player.begin(Serial2, true, true)) {
        Serial.println("[AUDIO] ERROR: DFPlayer Mini initialization failed! Check SD card and wiring.");
        _isInitialized = false;
        return false;
    }

    _isInitialized = true;
    setVolume(volume);
    Serial.println("[AUDIO] DFPlayer Mini ready.");
    return true;
}

// Play a specific track number
void AudioPlayer::playTrack(uint16_t trackNumber) {
    if (!_isInitialized) {
        Serial.println("[AUDIO] WARNING: Cannot play track, module not initialized.");
        return;
    }

    Serial.printf("[AUDIO] Playing track #%u\n", trackNumber);
    _player.play(trackNumber);
}

void AudioPlayer::setVolume(uint8_t volume) {
    if (!_isInitialized) return;
    uint8_t clampedVolume = constrain(volume, 0, 30);
    _player.volume(clampedVolume);
}