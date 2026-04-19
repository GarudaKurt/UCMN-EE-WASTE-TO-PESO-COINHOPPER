#ifndef __SERVOCONTROL__H
#define __SERVOCONTROL__H

#include <Arduino.h>

class SERVOCONTROL {
  public:
    SERVOCONTROL();
    void initServo();
    void swiperServo();
    void sortServo(float weight);
    bool isSwiperBusy();
    bool isSorterBusy();
    bool isSorterPositioned();   // NEW: true once servo has reached target angle

  private:
    unsigned long swiperPrevTime  = 0;
    unsigned long sorterPrevTime  = 0;
    unsigned long sorterMoveTime  = 0;   // NEW: tracks when sorter started moving
    bool swiperActive    = false;
    bool sorterActive    = false;
    bool sorterPositioned = false;       // NEW
};

#endif