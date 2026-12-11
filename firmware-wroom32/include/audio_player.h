#pragma once

#include <Arduino.h>
#include <DFRobotDFPlayerMini.h>

class AudioPlayer {
public:
    AudioPlayer(uint8_t rxPin, uint8_t txPin, uint32_t baudRate);
    bool begin(uint8_t volume);
    void playTrack(uint16_t trackNumber);
    void setVolume(uint8_t volume);

private:
    uint8_t _rxPin;
    uint8_t _txPin;
    uint32_t _baudRate;
    bool _isInitialized; // Flag to indicate if the DFPlayer Mini has been successfully initialized
    DFRobotDFPlayerMini _player; // Instance of the DFRobotDFPlayerMini class to control the DFPlayer Mini module
};