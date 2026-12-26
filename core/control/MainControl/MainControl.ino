#include <Motor.h>

Motor MotorA{MotorId::A};
Motor MotorB{MotorId::B};

void setup() {
  MotorA.init();
  MotorB.init();
}

void loop() {
  MotorA.control();
  MotorB.control();
}
