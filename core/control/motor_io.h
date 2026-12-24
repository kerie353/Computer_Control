#ifndef AEROLOCK_MOTOR_IO_H
#define AEROLOCK_MOTOR_IO_H

#include <stdint.h>

#include "config.h"

// JGA25-370 nominal counts per gearbox output revolution with 4x decoding.
constexpr float kMotorCountsPerOutputTurn =
    kConfig.motor.encoderPulsesPerMotorTurn * kConfig.motor.gearboxRatio * 4.0f;

// Call once from the Uno sketch's setup(). The motor starts in standby.
void beginMotor(bool enableEncoder = true);

// Signed duty cycle in percent (-100 to +100). Zero lets the motor coast.
// Returns the signed PWM value applied to the driver (-255 to +255).
int16_t setMotorDuty(float dutyPercent);

// Signed output-shaft angle in degrees relative to startup, without wrapping.
float readMotorAngleDeg();

// Raw encoder count for logging and speed estimation.
int32_t readMotorEncoderCount();

#endif
