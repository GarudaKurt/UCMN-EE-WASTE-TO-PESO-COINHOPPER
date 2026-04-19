// ============================================================
//  Coin Hopper + Load Cell + Servo + LCD Integration
//  SSR      -> D3
//  Pulse    -> D2
//  HX711 DT -> D6
//  HX711 SCK-> D7
//  Swiper   -> D5  (external 5V 2A supply, shared GND)
//  Sorter   -> D4  (external 5V 2A supply, shared GND)
// ============================================================
// May main code

#include "HX711.h"
#include "servoControl.h"
#include "lcdDisplay.h"

SERVOCONTROL servo;
LCDDISPLAY   display;

// ================= SERVO STATE =================
bool     swiperTriggered  = false;
bool     sorterTriggered  = false;
bool     hopperPending    = false;
float    lockedWeight     = 0.0;
uint32_t pendingCoins     = 0;

// ================= LOAD CELL =================
HX711 scale;

const uint8_t dataPin  = 6;
const uint8_t clockPin = 7;

const long  OFFSET = 401208;
const float SCALE  = 39.468750;

float currentWeight = 0.0;

#define TARGET_WEIGHT_MIN   25.0
#define TARGET_WEIGHT_MAX  300.0
#define STABLE_TIME_MS     3000

#define COINS_SMALL   1
#define COINS_MEDIUM  2
#define COINS_LARGE   3
#define COINS_XLARGE  5

unsigned long weightDetectStart = 0;
bool weightDetected     = false;
bool dispenseTriggered  = false;

// ================= HOPPER =================
#define SSR_PIN          3
#define PULSE_PIN        2
#define DEBOUNCE_MS     30
#define TIMEOUT_MS    3000
#define EARLY_STOP_COINS  1

volatile unsigned long lastPulseTime = 0;
volatile uint32_t      coinCount     = 0;

uint32_t      targetCoins    = 0;
uint32_t      lastPrinted    = 0;
bool          hopperRunning  = false;
unsigned long lastWeightPrint = 0;

// =============================================================
void onPulse() {
  unsigned long now = millis();
  if ((now - lastPulseTime) >= DEBOUNCE_MS) {
    coinCount++;
    lastPulseTime = now;
  }
}

// =============================================================
uint32_t getCoinsForWeight(float weight) {
  if (weight >  25.0 && weight <=  35.0) return COINS_SMALL;
  if (weight >  35.0 && weight <=  70.0) return COINS_MEDIUM;
  if (weight >  70.0 && weight <= 120.0) return COINS_LARGE;
  if (weight > 120.0)                    return COINS_XLARGE;
  return 0;
}

// =============================================================
void setup() {
  pinMode(SSR_PIN, OUTPUT);
  digitalWrite(SSR_PIN, LOW);

  pinMode(PULSE_PIN, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(PULSE_PIN), onPulse, FALLING);

  Serial.begin(9600);

  scale.begin(dataPin, clockPin);
  scale.set_offset(OFFSET);
  scale.set_scale(SCALE);

  Serial.println(F("Taring scale..."));
  delay(3000);
  scale.tare();
  Serial.println(F("Scale Ready."));

  servo.initServo();
  display.initDisplay();

  Serial.println(F("=== System Ready ==="));
}

// =============================================================
void startHopper(uint32_t target) {
  if (target == 0) {
    Serial.println(F("[SKIP] Weight out of range, no dispense."));
    return;
  }
  coinCount     = 0;
  lastPrinted   = 0;
  targetCoins   = target;
  hopperRunning = true;
  lastPulseTime = millis();
  digitalWrite(SSR_PIN, HIGH);

  Serial.print(F("[HOPPER ON] Dispensing: "));
  Serial.print(target);
  uint32_t cutAt = (target > EARLY_STOP_COINS) ? (target - EARLY_STOP_COINS) : target;
  Serial.print(F(" coin(s)  (cuts at "));
  Serial.print(cutAt);
  Serial.println(F(" pulses)"));
}

// =============================================================
void stopHopper(const char* reason) {
  digitalWrite(SSR_PIN, LOW);
  hopperRunning = false;

  Serial.print(F("[HOPPER OFF] "));
  Serial.println(reason);

  noInterrupts();
  uint32_t finalCount = coinCount;
  interrupts();

  Serial.print(F("Final count: "));
  Serial.print(finalCount);
  Serial.print(F(" / "));
  Serial.println(targetCoins);
}

// =============================================================
void readWeight() {
  if (!scale.is_ready()) return;
  currentWeight = scale.get_units(10);
  if (currentWeight < 0) currentWeight = 0;
}

// =============================================================
void checkWeightTrigger() {
  if (currentWeight >= TARGET_WEIGHT_MIN &&
      currentWeight <= TARGET_WEIGHT_MAX) {

    if (!weightDetected) {
      weightDetected    = true;
      weightDetectStart = millis();
      Serial.println(F("[INFO] Weight detected, waiting 3s to stabilize..."));
    }

    if (!dispenseTriggered &&
        (millis() - weightDetectStart >= STABLE_TIME_MS)) {

      lockedWeight = currentWeight;
      pendingCoins = getCoinsForWeight(lockedWeight);

      Serial.print(F("[LOCK] "));
      Serial.print(lockedWeight, 1);
      Serial.print(F("g → "));
      if      (pendingCoins == COINS_SMALL)  Serial.print(F("Small"));
      else if (pendingCoins == COINS_MEDIUM) Serial.print(F("Medium"));
      else if (pendingCoins == COINS_LARGE)  Serial.print(F("Large"));
      else if (pendingCoins == COINS_XLARGE) Serial.print(F("X-Large"));
      else                                   Serial.print(F("Unknown"));
      Serial.print(F(" → Will dispense: "));
      Serial.println(pendingCoins);

      // ── STEP 1: Sorter moves to bin position immediately ──
      sorterTriggered = true;

      // Swiper and hopper are queued — they fire once sorter is settled
      swiperTriggered = false;
      hopperPending   = true;
      dispenseTriggered = true;
    }

  } else {
    weightDetected = false;
    if (currentWeight < 5.0) {
      dispenseTriggered = false;
    }
  }
}

// =============================================================
void handleServos() {

  // ── STEP 1: Sorter positions first ──
  if (sorterTriggered) {
    servo.sortServo(lockedWeight);

    // ── STEP 2: Once sorter has physically settled, activate swiper ──
    if (servo.isSorterPositioned() && !swiperTriggered) {
      swiperTriggered = true;
      Serial.println(F("[SERVO] Sorter positioned → activating swiper."));
    }

    if (!servo.isSorterBusy()) {
      sorterTriggered = false;
      Serial.println(F("[SERVO] Sorter cycle complete, resetting."));
    }
  }

  // ── STEP 3: Swiper pushes waste into the pre-positioned bin ──
  if (swiperTriggered) {
    servo.swiperServo();

    // ── STEP 4: Once swiper finishes, fire the hopper ──
    if (!servo.isSwiperBusy() && swiperTriggered) {
      swiperTriggered = false;
      Serial.println(F("[SERVO] Swiper done."));

      if (hopperPending) {
        hopperPending = false;
        Serial.println(F("[HOPPER] Swiper done, starting coin dispense..."));
        startHopper(pendingCoins);
      }
    }
  }
}

// =============================================================
void loop() {

  // Always service servos first
  handleServos();

  if (millis() - lastWeightPrint >= 500) {
    lastWeightPrint = millis();
    readWeight();

    Serial.print(F("Weight: "));
    Serial.print(currentWeight, 1);
    Serial.println(F(" g"));

    display.showDisplay(currentWeight);

    // Block weight re-trigger while any cycle is in progress
    if (!hopperRunning && !hopperPending &&
        !sorterTriggered && !swiperTriggered) {
      checkWeightTrigger();
    }
  }

  if (!hopperRunning) return;

  noInterrupts();
  uint32_t      count     = coinCount;
  unsigned long lastPulse = lastPulseTime;
  interrupts();

  if (count != lastPrinted) {
    lastPrinted = count;
    Serial.print(F("  Dispensed: "));
    Serial.print(count);
    Serial.print(F(" / "));
    Serial.println(targetCoins);
  }

  uint32_t stopAt = (targetCoins > EARLY_STOP_COINS)
                      ? (targetCoins - EARLY_STOP_COINS)
                      : targetCoins;

  if (count >= stopAt) {
    stopHopper("Target reached");
    return;
  }

  if ((millis() - lastPulse) > TIMEOUT_MS) {
    stopHopper("TIMEOUT (jam?)");
    Serial.println(F("[WARNING] Check hopper."));
  }
}