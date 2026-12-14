#include "feeder_motor.h"

// 28BYJ-48 requires IN1, IN3, IN2, IN4 sequence for proper stepping
FeederMotor::FeederMotor(int stepsPerRev, uint8_t in1, uint8_t in2, uint8_t in3, uint8_t in4)
    : _stepper(stepsPerRev, in1, in3, in2, in4),
      _in1(in1), _in2(in2), _in3(in3), _in4(in4) {}

void FeederMotor::begin(int rpm) {
    _stepper.setSpeed(rpm); // Set the speed of the stepper motor in RPM (Revolutions Per Minute)
    releaseCoils(); // Ensure the coils are released initially to prevent unnecessary power consumption and heating
}

// Moves the stepper motor a specified number of steps to dispense food, where positive values move the motor forward and negative values move it backward
void FeederMotor::dispenseSteps(int steps) {
    if (steps <= 0) return;

    Serial.printf("[MOTOR] Dispensing food (%d steps)...\n", steps);
    _stepper.step(steps); // Move the stepper motor the specified number of steps
    releaseCoils(); // Release the coils after dispensing to reduce power consumption and prevent overheating
    Serial.println("[MOTOR] Dispense completed and coils de-energized.");
}

// Releases the stepper motor coils to reduce power consumption and prevent overheating when the motor is not in use
void FeederMotor::releaseCoils() {
    digitalWrite(_in1, LOW); 
    digitalWrite(_in2, LOW);
    digitalWrite(_in3, LOW);
    digitalWrite(_in4, LOW);
}

// Moves a small number of steps without logging and without releasing the coils
// Negative steps turn the motor the other way
void FeederMotor::stepChunk(int steps) {
    if (steps == 0) return;
    _stepper.step(steps);
}

void FeederMotor::setSpeed(int rpm) {
    _stepper.setSpeed(rpm);
}
