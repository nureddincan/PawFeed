#pragma once

#include <Arduino.h>
#include <Stepper.h>

// FeederMotor class encapsulates the functionality of a 28BYJ-48 stepper motor, providing methods to initialize the motor, perform a specified number of steps, and release the coils to reduce power consumption.
class FeederMotor {
public:
    FeederMotor(int stepsPerRev, uint8_t in1, uint8_t in2, uint8_t in3, uint8_t in4); // Constructor to initialize the stepper motor with the number of steps per revolution and the pin connections to the ULN2003 driver
    void begin(int rpm);  // Initializes the stepper motor with the specified speed in RPM (Revolutions Per Minute)
    void dispenseSteps(int steps); // Moves the stepper motor a specified number of steps to dispense food, where positive values move the motor forward and negative values move it backward
    void setSpeed(int rpm);    // Changes the speed without touching the coils
    void stepChunk(int steps); // Negative = reverse. Moves without logging and keeps the coils on (closed-loop feeding calls this repeatedly, then releaseCoils())
    void releaseCoils(); // Releases the stepper motor coils to reduce power consumption and prevent overheating when the motor is not in use

private:
    Stepper _stepper; // Stepper motor object to control the 28BYJ-48 stepper motor
    uint8_t _in1; // Pin connected to IN1 of the ULN2003 driver
    uint8_t _in2; // Pin connected to IN2 of the ULN2003 driver
    uint8_t _in3; // Pin connected to IN3 of the ULN2003 driver
    uint8_t _in4; // Pin connected to IN4 of the ULN2003 driver
};