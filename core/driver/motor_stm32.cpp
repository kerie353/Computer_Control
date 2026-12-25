#if defined(ARDUINO_ARCH_STM32)
#include "motor_io.h"
#include <HardwareTimer.h>
#include <math.h>

namespace {
HardwareTimer pwmTimer;

struct Channel {
  const MotorPins& pins;
  const MotorConfig& config;
  TIM_TypeDef* encoder;
  uint32_t pwmChannel;
  uint16_t lastCount;
  int64_t count;
  int16_t duty;
};

Channel channelA{kConfig.pins.motorA, kConfig.motorA, TIM4, 1, 0, 0, 0};
Channel channelB{kConfig.pins.motorB, kConfig.motorB, TIM2, 2, 0, 0, 0};

Channel& channelFor(Motor motor) {
  return motor == Motor::A ? channelA : channelB;
}

void beginChannel(Channel& channel) {
  const MotorPins& pins = channel.pins;
  pinMode(pins.direction1, OUTPUT);
  pinMode(pins.direction2, OUTPUT);
  digitalWrite(pins.direction1, LOW);
  digitalWrite(pins.direction2, LOW);
  pwmTimer.setMode(channel.pwmChannel, TIMER_OUTPUT_COMPARE_PWM1, pins.pwm);
  pinMode(pins.encoderA, INPUT);
  pinMode(pins.encoderB, INPUT);

  // F103 默认引脚映射。TI1/TI2 分别接两相，编码器模式 3 对两相四倍频计数。
  TIM_TypeDef* timer = channel.encoder;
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
  channel.duty = 0;
}

void sampleEncoder(Channel& channel) {
  const uint16_t current = channel.encoder->CNT;
  const uint16_t difference = current - channel.lastCount;
  // 两次采样间位移小于半个计数器量程时，正反转跨零都能还原。
  channel.count += difference < 32768 ? int32_t(difference) : int32_t(difference) - 65536;
  channel.lastCount = current;
}
}  // namespace

void beginMotor() {
  pinMode(kConfig.pins.standby, OUTPUT);
  digitalWrite(kConfig.pins.standby, LOW);
  pwmTimer.setup(TIM3);
  __HAL_RCC_TIM4_CLK_ENABLE();
  beginChannel(channelA);
  if (kConfig.enableMotorB) {
    __HAL_RCC_TIM2_CLK_ENABLE();
    beginChannel(channelB);
  }
  pwmTimer.setOverflow(kConfig.pwmFrequencyHz, HERTZ_FORMAT);
  pwmTimer.setCaptureCompare(1, 100, PERCENT_COMPARE_FORMAT);
  if (kConfig.enableMotorB) {
    pwmTimer.setCaptureCompare(2, 100, PERCENT_COMPARE_FORMAT);
  }
  pwmTimer.refresh();
  pwmTimer.resume();
  digitalWrite(kConfig.pins.standby, HIGH);
}

int16_t PWM_set(float dutyPercent, Motor motor) {
  if (motor == Motor::B && !kConfig.enableMotorB) {
    return 0;
  }
  Channel& channel = channelFor(motor);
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
  pwmTimer.setCaptureCompare(channel.pwmChannel, duty == 0 ? 255 : abs(duty),
                             RESOLUTION_8B_COMPARE_FORMAT);
  if (directionChanged && duty != 0) {
    digitalWrite(duty > 0 ? pins.direction1 : pins.direction2, HIGH);
  }
  channel.duty = duty;
  return duty;
}

void updateMotorEncoders() {
  sampleEncoder(channelA);
  if (kConfig.enableMotorB) {
    sampleEncoder(channelB);
  }
}

int64_t readMotorEncoderCount(Motor motor) {
  if (motor == Motor::B && !kConfig.enableMotorB) {
    return 0;
  }
  Channel& channel = channelFor(motor);
  sampleEncoder(channel);
  return channel.count;
}

float Angle_read(Motor motor) {
  const MotorConfig& config = channelFor(motor).config;
  const float countsPerTurn = 4.0f * config.encoderPulsesPerMotorTurn * config.gearboxRatio;
  return readMotorEncoderCount(motor) * (360.0f / countsPerTurn);
}
#endif
