#ifndef __LCDDISPLAY__H
#define __LCDDISPLAY__H

class LCDDISPLAY {
  public:
    LCDDISPLAY();
    void initDisplay();
    void showDisplay(float weight);
  private:
    float lastWeight;   // track last weight to avoid unnecessary redraws
};

#endif