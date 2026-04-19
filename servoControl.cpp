#include "servoControl.h"
#include <Servo.h>

Servo swiper;
Servo sorter;

const int swipeServoPin = 5;
const int sortServoPin  = 4;

#define SWIPER_DELAY_MS    3000   // how long swiper stays extended
#define SORTER_HOLD_MS     5000   // how long sorter holds position before resetting
#define SORTER_SETTLE_MS    800   // time for sorter to physically reach target angle

SERVOCONTROL::SERVOCONTROL() {}

bool SERVOCONTROL::isSwiperBusy()      { return swiperActive; }
bool SERVOCONTROL::isSorterBusy()      { return sorterActive; }
bool SERVOCONTROL::isSorterPositioned(){ return sorterPositioned; }

void SERVOCONTROL::initServo() {
  swiper.attach(swipeServoPin);
  sorter.attach(sortServoPin);
  swiper.write(0);
  sorter.write(90);
}

void SERVOCONTROL::swiperServo() {
  if (!swiperActive) {
    swiper.write(180);
    swiperPrevTime = millis();
    swiperActive   = true;
    return;
  }
  if (millis() - swiperPrevTime >= SWIPER_DELAY_MS) {
    swiper.write(0);
    swiperActive = false;
  }
}

void SERVOCONTROL::sortServo(float weight) {
  if (!sorterActive) {
    // Move sorter to bin position based on weight
    if      (weight >  25.0 && weight <=  35.0) sorter.write(30);   // Small
    else if (weight >  35.0 && weight <=  70.0) sorter.write(90);   // Medium
    else if (weight >  70.0 && weight <= 120.0) sorter.write(130);  // Large
    else if (weight > 120.0)                     sorter.write(160);  // X-Large
    else                                         sorter.write(90);   // fallback

    sorterMoveTime  = millis();   
    sorterPrevTime  = millis();
    sorterActive    = true;
    sorterPositioned = false;   
    return;
  }

  if (!sorterPositioned &&
      (millis() - sorterMoveTime >= SORTER_SETTLE_MS)) {
    sorterPositioned = true;
  }

  if (millis() - sorterPrevTime >= SORTER_HOLD_MS) {
    sorter.write(90);
    sorterActive    = false;
    sorterPositioned = false;
  }
}