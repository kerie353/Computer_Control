#if !defined(ARDUINO_ARCH_STM32)
#include "motor_io.h"

#include <Arduino.h>
#include <math.h>
#include <util/atomic.h>

namespace {

constexpr const PinConfig& kPins = kConfig.pins;

// Index: previous two-bit state followed by current two-bit state.
// A transition that changes both channels at once adds zero counts.
constexpr int8_t kEncoderTransitions[16] = {
   0,  1, -1,  0,
  -1,  0,  0,  1,
   1,  0,  0, -1,
   0, -1,  1,  0
};

volatile uint8_t previousEncoderState = 0;
volatile int32_t encoderCount = 0;
int16_t appliedPwm = 0;

uint8_t readEncoderState() {
  // Read both interrupt inputs (PD2 and PD3) in the same port snapshot.
  const uint8_t pins = PIND;
  const uint8_t phaseA = (pins >> kPins.encoderA) & 1u;
  const uint8_t phaseB = (pins >> kPins.encoderB) & 1u;
  return phaseA | (phaseB << 1);
}

void countEncoderEdge() {
  const uint8_t currentState = readEncoderState();
  const uint8_t index = (previousEncoderState << 2) | currentState;
  encoderCount += kEncoderTransitions[index];
  previousEncoderState = currentState;
}

void disableMotorOutputs() {
  digitalWrite(kPins.standby, LOW);
  analogWrite(kPins.pwm, 0);
  digitalWrite(kPins.direction1, LOW);
  digitalWrite(kPins.direction2, LOW);
}

}  // namespace

void beginMotor(bool enableEncoder) {
  digitalWrite(kPins.standby, LOW);
  pinMode(kPins.standby, OUTPUT);
  pinMode(kPins.pwm, OUTPUT);
  pinMode(kPins.direction1, OUTPUT);
  pinMode(kPins.direction2, OUTPUT);
  disableMotorOutputs();
  appliedPwm = 0;

  if (enableEncoder) {
    pinMode(kPins.encoderA, INPUT);
    pinMode(kPins.encoderB, INPUT);
    previousEncoderState = readEncoderState();
    attachInterrupt(digitalPinToInterrupt(kPins.encoderA), countEncoderEdge, CHANGE);
    attachInterrupt(digitalPinToInterrupt(kPins.encoderB), countEncoderEdge, CHANGE);
  }
}

int16_t PWM_set(float dutyPercent) {
  if (!isfinite(dutyPercent)) {
    dutyPercent = 0.0f;
  }
  dutyPercent = constrain(dutyPercent, -100.0f, 100.0f);
  const int16_t magnitude = static_cast<int16_t>(fabsf(dutyPercent) * 255.0f / 100.0f + 0.5f);
  const int16_t nextPwm = dutyPercent < 0.0f ? -magnitude : magnitude;
  if (nextPwm == appliedPwm) {
    return appliedPwm;
  }

  if (nextPwm == 0) {
    disableMotorOutputs();
  } else {
    const bool forward = nextPwm > 0;
    const bool changeDirection = appliedPwm == 0 || forward != (appliedPwm > 0);
    if (changeDirection) {
      digitalWrite(kPins.standby, LOW);
      digitalWrite(kPins.direction1, forward ? HIGH : LOW);
      digitalWrite(kPins.direction2, forward ? LOW : HIGH);
    }
    analogWrite(kPins.pwm, magnitude);
    if (changeDirection) {
      digitalWrite(kPins.standby, HIGH);
    }
  }

  appliedPwm = nextPwm;
  return appliedPwm;
}

int32_t readMotorEncoderCount() {
  int32_t count;
  ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
    count = encoderCount;
  }
  return count;
}

float Angle_read() {
  return readMotorEncoderCount() * (360.0f / kMotorCountsPerOutputTurn);
}

#endif
