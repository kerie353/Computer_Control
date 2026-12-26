#pragma once

#include "config.h"
#include <HardwareTimer.h>
#include <math.h>

// 输出轴每圈计数 = 电机轴每圈脉冲数 × 减速比 × 四倍频。
constexpr float countsPerOutputTurn(const MotorConfig& motor) {
  return motor.encoderPulsesPerMotorTurn * motor.gearboxRatio * 4.0f;
}

namespace motor_driver {
// TIM3 的两个通道分别输出 A、B 路 PWM。
inline HardwareTimer& pwmTimer() {
  static HardwareTimer timer;
  return timer;
}

struct MotorChannel {
  const MotorPins& pins;
  TIM_TypeDef* encoderTimer;
  uint32_t pwmChannel;
  uint16_t lastCount;
  int64_t count;
  int16_t duty;
};

inline MotorChannel& motorChannel(MotorId motor) {
  static MotorChannel channelA{kConfig.motorA.pins, TIM4, 1, 0, 0, 0};
  static MotorChannel channelB{kConfig.motorB.pins, TIM2, 2, 0, 0, 0};
  return motor == MotorId::A ? channelA : channelB;
}

inline void initEncoder(MotorChannel& channel) {
  const MotorPins& pins = channel.pins;
  pinMode(pins.encoderA, INPUT);
  pinMode(pins.encoderB, INPUT);

  // F103 默认引脚映射。TI1/TI2 分别接两相，编码器模式 3 对两相四倍频计数。
  TIM_TypeDef* timer = channel.encoderTimer;
  timer->CR1 = 0;
  timer->PSC = 0;
  timer->ARR = 0xffff;
  timer->CCMR1 = TIM_CCMR1_CC1S_0 | TIM_CCMR1_CC2S_0;
  timer->CCER = TIM_CCER_CC1E | TIM_CCER_CC2E;
  timer->SMCR = TIM_SMCR_SMS_0 | TIM_SMCR_SMS_1;
  timer->EGR = TIM_EGR_UG;
  timer->CNT = 0;
  timer->CR1 = TIM_CR1_CEN;
  channel.lastCount = 0;
  channel.count = 0;
}

inline void initMotorChannel(MotorChannel& channel) {
  const MotorPins& pins = channel.pins;
  pinMode(pins.direction1, OUTPUT);
  pinMode(pins.direction2, OUTPUT);
  digitalWrite(pins.direction1, LOW);
  digitalWrite(pins.direction2, LOW);
  pwmTimer().setMode(channel.pwmChannel, TIMER_OUTPUT_COMPARE_PWM1, pins.pwm);
  initEncoder(channel);
  channel.duty = 0;
}

inline void accumulateEncoderCounts(MotorChannel& channel) {
  const uint16_t current = channel.encoderTimer->CNT;
  const uint16_t difference = current - channel.lastCount;
  // 两次采样间位移小于半个计数器量程时，正反转跨零都能还原。
  const int32_t delta = difference < 32768 ? difference : int32_t(difference) - 65536;
  channel.count += delta;
  channel.lastCount = current;
}
}  // namespace motor_driver

// 在 setup() 中初始化两路 PWM 和编码器。
inline void Motor_init() {
  using namespace motor_driver;
  auto& channelA = motorChannel(MotorId::A);
  auto& channelB = motorChannel(MotorId::B);
  pinMode(kConfig.pins.standby, OUTPUT);
  digitalWrite(kConfig.pins.standby, LOW);
  pwmTimer().setup(TIM3);
  __HAL_RCC_TIM4_CLK_ENABLE();
  __HAL_RCC_TIM2_CLK_ENABLE();
  initMotorChannel(channelA);
  initMotorChannel(channelB);
  pwmTimer().setOverflow(kConfig.pwmFrequencyHz, HERTZ_FORMAT);
  pwmTimer().setCaptureCompare(channelA.pwmChannel, 100, PERCENT_COMPARE_FORMAT);
  pwmTimer().setCaptureCompare(channelB.pwmChannel, 100, PERCENT_COMPARE_FORMAT);
  pwmTimer().refresh();
  pwmTimer().resume();
  digitalWrite(kConfig.pins.standby, HIGH);
}

// 带方向的占空比为 -100% 到 100%，0 为滑行。
inline int16_t PWM_set(float dutyPercent, MotorId motor = MotorId::A) {
  using namespace motor_driver;
  MotorChannel& channel = motorChannel(motor);
  const float limited = constrain(dutyPercent, -100.0f, 100.0f);
  const int16_t duty = lroundf(limited * 255.0f / 100.0f);
  if (duty == channel.duty) {
    return duty;
  }

  const MotorPins& pins = channel.pins;
  // 换向时先撤去原方向。同方向调速只更新比较寄存器。
  const bool directionChanged = (duty > 0) != (channel.duty > 0) ||
                                (duty < 0) != (channel.duty < 0);
  if (directionChanged) {
    digitalWrite(pins.direction1, LOW);
    digitalWrite(pins.direction2, LOW);
  }
  // TB6612 单路滑行用 IN1=IN2=LOW、PWM=HIGH。
  pwmTimer().setCaptureCompare(channel.pwmChannel, duty == 0 ? 255 : abs(duty),
                               RESOLUTION_8B_COMPARE_FORMAT);
  if (directionChanged && duty != 0) {
    digitalWrite(duty > 0 ? pins.direction1 : pins.direction2, HIGH);
  }
  channel.duty = duty;
  return duty;
}

inline void Encoder_update() {
  using namespace motor_driver;
  accumulateEncoderCounts(motorChannel(MotorId::A));
  accumulateEncoderCounts(motorChannel(MotorId::B));
}

inline int64_t Encoder_readCount(MotorId motor = MotorId::A) {
  using namespace motor_driver;
  MotorChannel& channel = motorChannel(motor);
  accumulateEncoderCounts(channel);
  return channel.count;
}

// 相对启动位置的累计角度，单位为度。
inline float Angle_read(MotorId motor = MotorId::A) {
  const auto& config = motor == MotorId::A ? kConfig.motorA : kConfig.motorB;
  return Encoder_readCount(motor) * (360.0f / countsPerOutputTurn(config));
}
