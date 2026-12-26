#pragma once

#include "MotorDriver.h"
#include "SerialDriver.h"

class Motor {
 public:
  explicit Motor(MotorId id)
      : id(id), params(id == MotorId::A ? kConfig.motorA.pid : kConfig.motorB.pid) {}

  void init() {
    Shared& shared = hardware();
    output = id == MotorId::A ? &shared.state.a : &shared.state.b;
  }

  // 离散给定量采用零阶保持，串口没有新帧时继续使用上一次的角度。
  float getInput() {
    Shared& shared = hardware();
    shared.serial.readInput(id, shared.state, shared.timer);
    return output->target;
  }

  float read() const {
    return Angle_read(id);
  }

  void control() {
    Shared& shared = hardware();
    if (shared.timer.takeTick()) {
      shared.state.timeMs = millis();
    }

    const float target = getInput();
    if (!output->running) {
      output->pwm = PWM_set(0, id);
      resetPID();
    }
    const uint32_t elapsedMs = shared.state.timeMs - lastControlMs;
    if (elapsedMs >= params.periodMs) {
      lastControlMs = shared.state.timeMs;
      output->angle = read();
      if (output->running) updatePID(target, elapsedMs);
    }

    // B 在 A 之后执行，汇总两路状态发送给 ESP32。
    if (id == MotorId::B) {
      shared.serial.report(shared.state);
      shared.serial.send();
    }
  }

 private:
  // 两路共用硬件，首次 init() 时初始化一次。
  struct Shared {
    SerialDriver serial;
    ControlTimer timer;
    SerialDriver::Status state{};

    Shared() {
      Motor_init();
      serial.begin(millis());
      const uint32_t periodA = kConfig.motorA.pid.periodMs;
      const uint32_t periodB = kConfig.motorB.pid.periodMs;
      timer.begin(periodA == periodB ? periodA : 1);
    }
  };

  static Shared& hardware() {
    static Shared shared;
    return shared;
  }

  const MotorId id;
  const AngleControlConfig& params;
  SerialDriver::MotorStatus* output = nullptr;
  uint32_t lastControlMs = 0;
  float integral = 0;
  float previousAngle = 0;
  bool hasPreviousAngle = false;

  void resetPID() {
    integral = 0;
    hasPreviousAngle = false;
  }

  static float wrapAngle(float angle) {
    angle = fmodf(angle, 360.0f);
    if (angle >= 180.0f) angle -= 360.0f;
    if (angle < -180.0f) angle += 360.0f;
    return angle;
  }

  void updatePID(float target, uint32_t elapsedMs) {
    const float angle = output->angle;
    const float error = wrapAngle(target - angle);
    const float dt = elapsedMs / 1000.0f;
    // 对测量角度微分，避免目标角阶跃引起微分冲击。
    const float speed = hasPreviousAngle ? wrapAngle(angle - previousAngle) / dt : 0;
    previousAngle = angle;
    hasPreviousAngle = true;

    const float integralStep = params.ki * error * dt;
    const float duty = params.kp * error + integral + integralStep - params.kd * speed;
    output->pwm = PWM_set(params.direction * duty, id);
    if (abs(output->pwm) < 255 || duty * integralStep <= 0) {
      integral += integralStep;
    }
  }
};
