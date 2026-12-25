#ifndef AEROLOCK_MOTOR_IO_H
#define AEROLOCK_MOTOR_IO_H

#include <stdint.h>

#include "config.h"

#if defined(ARDUINO_ARCH_STM32)
enum class Motor { A, B };

void beginMotor();
int16_t PWM_set(float dutyPercent, Motor motor = Motor::A);
int64_t readMotorEncoderCount(Motor motor);
float Angle_read(Motor motor = Motor::A);
// 在主循环中调用，扩展已启用编码器的 16 位硬件计数。
void updateMotorEncoders();
#else
// JGA25-370 nominal counts per gearbox output revolution with 4x decoding.
constexpr float kMotorCountsPerOutputTurn =
    kConfig.motor.encoderPulsesPerMotorTurn * kConfig.motor.gearboxRatio * 4.0f;

// Call once from the Uno sketch's setup(). The motor starts in standby.
void beginMotor(bool enableEncoder = true);

// Signed duty cycle in percent (-100 to +100). Zero lets the motor coast.
// Returns the signed PWM value applied to the driver (-255 to +255).
int16_t PWM_set(float dutyPercent);

// Signed output-shaft angle in degrees relative to startup, without wrapping.
float Angle_read();

// Raw encoder count for logging and speed estimation.
int32_t readMotorEncoderCount();

#endif
#endif
