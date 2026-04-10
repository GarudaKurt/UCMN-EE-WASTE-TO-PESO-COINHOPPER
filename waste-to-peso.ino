// ============================================================
//  Coin Hopper + Load Cell Controller — Arduino Nano
//
//  SSR  -> D3
//  Pulse -> D2 (interrupt)
//  HX711 DT -> D6
//  HX711 SCK -> D7
//
//  Serial Commands:
//    D<n>   — Dispense n coins
//    S      — Stop
//    C      — Show count
//    R      — Reset count
// ============================================================

#include "HX711.h"

// ================= LOAD CELL =================
HX711 scale;

uint8_t dataPin = 6;
uint8_t clockPin = 7;

// Your calibrated values
long OFFSET = 401208;
float SCALE = 39.468750;

float currentWeight = 0.0;

// ================= HOPPER =================
#define SSR_PIN    3
#define PULSE_PIN  2

#define DEBOUNCE_MS 10
#define TIMEOUT_MS  3000

volatile unsigned long lastPulseTime = 0;
volatile uint32_t coinCount = 0;

uint32_t targetCoins = 0;
uint32_t lastPrinted = 0;

bool hopperRunning = false;

// Weight print timer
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
void setup() {

  pinMode(SSR_PIN, OUTPUT);
  digitalWrite(SSR_PIN, LOW);

  pinMode(PULSE_PIN, INPUT_PULLUP);

  attachInterrupt(
    digitalPinToInterrupt(PULSE_PIN),
    onPulse,
    FALLING
  );

  Serial.begin(9600);

  Serial.println(F("=== Coin Hopper Ready ==="));
  Serial.println(F("Commands: D<n>, S, C, R"));

  // ===== Load Cell Setup =====

  scale.begin(dataPin, clockPin);

  scale.set_offset(OFFSET);
  scale.set_scale(SCALE);

  Serial.println(F("Taring scale... Remove weight."));
  delay(3000);

  scale.tare();

  Serial.println(F("Scale Ready."));
}

// =============================================================
void startHopper(uint32_t target) {

  coinCount = 0;
  lastPrinted = 0;

  targetCoins = target;

  hopperRunning = true;

  lastPulseTime = millis();

  digitalWrite(SSR_PIN, HIGH);

  Serial.print(F("[HOPPER ON] Target: "));
  Serial.println(target);

  Serial.println(F("Dispensed | Remaining"));
  Serial.println(F("---------------------"));
}

// =============================================================
void stopHopper(const char* reason) {

  digitalWrite(SSR_PIN, LOW);

  hopperRunning = false;

  Serial.println(F("---------------------"));

  Serial.print(F("[HOPPER OFF] "));
  Serial.println(reason);

  Serial.print(F("Total dispensed: "));
  Serial.print(coinCount);
  Serial.print(F(" / "));
  Serial.println(targetCoins);
}

// =============================================================
void processSerial() {

  if (!Serial.available()) return;

  String cmd = Serial.readStringUntil('\n');

  cmd.trim();

  if (cmd.length() == 0) return;

  char first = toupper(cmd.charAt(0));

  if (first == 'D') {

    uint32_t n =
      (uint32_t)cmd.substring(1).toInt();

    if (n == 0) {
      Serial.println(F("[ERROR] Use D<n> e.g. D10"));
      return;
    }

    if (hopperRunning)
      stopHopper("Override");

    startHopper(n);
  }

  else if (first == 'S') {

    if (hopperRunning)
      stopHopper("Manual stop");

    else
      Serial.println(F("[INFO] Hopper stopped."));
  }

  else if (first == 'C') {

    Serial.print(F("[COUNT] Coins: "));
    Serial.println(coinCount);
  }

  else if (first == 'R') {

    noInterrupts();
    coinCount = 0;
    interrupts();

    lastPrinted = 0;

    Serial.println(F("[RESET] Count cleared."));
  }

  else {

    Serial.println(F("[ERROR] Unknown command."));
  }
}

// =============================================================
void readWeight() {

  if (!scale.is_ready())
    return;

  currentWeight =
    scale.get_units(10);

  if (currentWeight < 0)
    currentWeight = 0;
}

// =============================================================
void loop() {

  processSerial();

  // ===== Read Weight Every 500ms =====

  if (millis() - lastWeightPrint >= 500) {

    lastWeightPrint = millis();

    readWeight();

    Serial.print(F("Weight: "));
    Serial.print(currentWeight, 1);
    Serial.println(F(" g"));
  }

  if (!hopperRunning)
    return;

  noInterrupts();

  uint32_t count = coinCount;
  unsigned long lastPulse = lastPulseTime;

  interrupts();

  // ===== Print Coin Count =====

  if (count != lastPrinted) {

    lastPrinted = count;

    uint32_t remaining =
      (count <= targetCoins)
      ? (targetCoins - count)
      : 0;

    Serial.print(F("  "));
    Serial.print(count);
    Serial.print(F("        | "));
    Serial.println(remaining);
  }

  // ===== Target Reached =====

  if (count >= targetCoins) {

    stopHopper("Target reached");

    return;
  }

  // ===== Timeout Protection =====

  if ((millis() - lastPulse) > TIMEOUT_MS) {

    stopHopper("TIMEOUT (jam?)");

    Serial.println(
      F("[WARNING] Check hopper.")
    );
  }
}