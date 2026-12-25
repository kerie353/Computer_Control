#include <Arduino.h>
#include <motor_io.h>

unsigned long lastSampleMs = 0;

void setup() {
  Serial.begin(kConfig.telemetry.baudRate);
  beginMotor();
  PWM_set(kConfig.motorA.initialDutyPercent);

  if (kConfig.enableMotorB) {
    PWM_set(kConfig.motorB.initialDutyPercent, Motor::B);
    Serial.println(F("time_ms,angle_a_deg,angle_b_deg"));
  } else {
    Serial.println(F("time_ms,angle_a_deg"));
  }
  lastSampleMs = millis();
}

void loop() {
  updateMotorEncoders();
  const unsigned long now = millis();
  if (now - lastSampleMs < kConfig.telemetry.samplePeriodMs) {
    return;
  }
  lastSampleMs = now;

  Serial.print(now);
  Serial.print(',');
  Serial.print(Angle_read(), 3);
  if (kConfig.enableMotorB) {
    Serial.print(',');
    Serial.print(Angle_read(Motor::B), 3);
  }
  Serial.println();
}
