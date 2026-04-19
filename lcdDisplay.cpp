#include "lcdDisplay.h"
#include <LiquidCrystal_I2C.h>
#include <Arduino.h>

LiquidCrystal_I2C lcd(0x27, 16, 2);

LCDDISPLAY::LCDDISPLAY() {
  lastWeight = -999.0;   // force first draw
}

void LCDDISPLAY::initDisplay() {
  lcd.init();
  lcd.backlight();

  // Row 0: static header (col 0, row 0)
  lcd.setCursor(0, 0);
  lcd.print("SM P1|MD P3|LG P4");  // fits within 16 chars: "SM P1|MD P2|LG P3" -> trim to 16
  //                 1234567890123456
  // Exactly 16:     "SM|MD|LG|XL-P4 " — pick one layout below

  // Suggested layouts that fit in 16 chars:
  // "P1:S P2:M P3:L  "   (clear, 16 chars)
  // "SM=1 MD=2 LG=3  "
  // "S:P1 M:P2 L:P3  "

  lcd.setCursor(0, 0);
  lcd.print("S:P1 M:P3 L:P4  ");  // 16 chars exactly

  // Row 1: placeholder
  lcd.setCursor(0, 1);
  lcd.print("Type: --        ");

  delay(2000);
}

void LCDDISPLAY::showDisplay(float weight) {

  // Only redraw row 1 when weight actually changes
  // This eliminates flickering from lcd.clear() every 500ms
  if (weight == lastWeight) return;
  lastWeight = weight;

  // Row 1: coin type based on weight (col 0, row 1)
  lcd.setCursor(0, 1);
  lcd.print("Type: ");

  if (weight > 25 && weight < 35) {
    lcd.print("Small   ");   // trailing spaces overwrite previous longer text
  } else if (weight > 35 && weight < 70) {
    lcd.print("Medium  ");
  } else if (weight > 70 && weight < 120) {
    lcd.print("Large   ");
  } else if (weight > 120) {
    lcd.print("X-Large ");
  } else {
    lcd.print("--      ");   // nothing on scale
  }
}