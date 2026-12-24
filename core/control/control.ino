#include <Arduino.h>
#include "config.h"
#include "motor_io.h"

unsigned long lastSampleMs = 0;

void setup() {
  beginMotor();
  Serial.begin(kConfig.telemetry.baudRate);
  Serial.println(F("time_ms,angle_deg"));
  setMotorDuty(kConfig.motor.initialDutyPercent);
  lastSampleMs = millis();
}

void loop() {
  const unsigned long now = millis();
  if (now - lastSampleMs < kConfig.telemetry.samplePeriodMs) {
    return;
  }

  lastSampleMs = now;
  const float angleDeg = readMotorAngleDeg();
  Serial.print(now);
  Serial.print(',');
  Serial.println(angleDeg, 3);
}
