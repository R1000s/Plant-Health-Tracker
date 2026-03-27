/*
 * ============================================================
 * Plant Health Tracker v3.0 — ESP32 Tinkercad Simulation
 * ============================================================
 *
 * Simulates the 5 output channels of a 7-in-1 RS485 soil sensor
 * using 3 potentiometers to demonstrate each quality tier.
 *
 * POT1 (IO33) = Good/Ideal scenario   → Green LED
 * POT2 (IO32) = Okay/Warning scenario → Yellow LED
 * POT3 (IO35) = Bad/Critical scenario → Red LED + Buzzer
 *
 * Whichever pot is turned highest becomes the active state.
 * The MODE button (IO23) cycles through the 5 sensor modes.
 *
 * STARTUP: LEDs cycle Red→Yellow→Green until MODE button pressed.
 *          First measurement runs immediately after.
 *          Auto-measures every 3 seconds thereafter.
 *
 * Pin Assignments — LEFT SIDE (3.3V):
 *   IO21 — LCD SDA (I2C default)
 *   IO22 — LCD SCL (I2C default)
 *   IO23 — MODE button          [INPUT_PULLUP — no external resistor needed]
 *   IO17 — Green LED
 *   IO18 — Yellow LED
 *   IO19 — Red LED
 *   IO16 — Piezo buzzer
 *
 * Pin Assignments — RIGHT SIDE (ADC only):
 *   IO33 — POT1 (Good)
 *   IO32 — POT2 (Okay)
 *   IO35 — POT3 (Bad)          [INPUT ONLY — fine for analogRead, no pull-up needed]
 *
 * 5 Modes (match 7-in-1 sensor outputs):
 *   0 — Temperature   (°C)
 *   1 — Moisture      (%)
 *   2 — Conductivity  (µS/cm)
 *   3 — Nutrients     (N/P/K mg/kg)
 *   4 — pH
 *
 * NOTE: LCD I2C address is 0x27 (real-world standard).
 *       If display is blank in Tinkercad, try 0x20 instead.
 *
 * NOTE: ESP32 ADC is 12-bit — analogRead() returns 0–4095.
 *       Pin 35 is input-only — fine here as it only needs analogRead.
 * ============================================================
 */

#include <Wire.h>
#include <LiquidCrystal_I2C.h>

// ─── Pin Definitions ─────────────────────────────────────────

const int POT_GOOD   = 33;
const int POT_OKAY   = 32;
const int POT_BAD    = 35;   // INPUT ONLY — no pull-up
const int BTN_MODE   = 23;

const int LED_GREEN  = 17;
const int LED_YELLOW = 18;
const int LED_RED    = 19;
const int BUZZER_PIN = 16;

// I2C on default ESP32 pins: SDA=21, SCL=22
LiquidCrystal_I2C lcd(0x27, 16, 2);

// ─── Constants ───────────────────────────────────────────────

const int ADC_MAX           = 4095;   // ESP32 12-bit ADC
const int POT_THRESH        = 400;    // Min reading to count as "turned" (~10%)
const int MODE_COUNT        = 5;

const unsigned long DEBOUNCE_MS      = 200;
const unsigned long AUTO_MEASURE_MS  = 3000;

// ─── State ───────────────────────────────────────────────────

int  displayMode    = -1;   // -1 = startup, no mode chosen yet
int  activeScenario = 0;    // 0=good, 1=okay, 2=bad
int  activePotValue = ADC_MAX / 2;

// Sensor values (computed each measurement cycle)
float sensorVal = 0.0;      // Used by modes 0, 1, 2, 4
int   npkN = 0, npkP = 0, npkK = 0;  // Mode 3 only

bool          lastBtnMode    = HIGH;
unsigned long lastModePress  = 0;
unsigned long lastAutoMeasure = 0;

// ─── Setup ───────────────────────────────────────────────────

void setup() {
  Serial.begin(115200);
  Serial.println("=== Plant Health Tracker v3.0 (ESP32) ===");
  Serial.println("POT1=Good  POT2=Okay  POT3=Bad | Button cycles modes");
  Serial.println();

  Wire.begin();  // Uses ESP32 defaults: SDA=21, SCL=22
  lcd.begin();
  lcd.backlight();
  lcd.clear();
  lcd.setCursor(0, 0); lcd.print("Plant Health");
  lcd.setCursor(0, 1); lcd.print("Tracker v3.0");

  pinMode(BTN_MODE, INPUT_PULLUP);

  pinMode(LED_GREEN,  OUTPUT);
  pinMode(LED_YELLOW, OUTPUT);
  pinMode(LED_RED,    OUTPUT);
  pinMode(BUZZER_PIN, OUTPUT);

  delay(1500);
  lcd.clear();
  lcd.setCursor(0, 0); lcd.print("Press MODE btn");
  lcd.setCursor(0, 1); lcd.print("to select mode");

  Serial.println("Waiting for mode selection...");
  Serial.println("LEDs cycling: Red -> Yellow -> Green");

  waitForModeSelect();

  takeMeasurement();
  updateDisplay();
  lastAutoMeasure = millis();
}

// ─── Main Loop ───────────────────────────────────────────────

void loop() {
  unsigned long now = millis();

  // Auto-measure every 3 seconds
  if (now - lastAutoMeasure >= AUTO_MEASURE_MS) {
    lastAutoMeasure = now;
    takeMeasurement();
    updateDisplay();
  }

  // Mode button — cycles through modes 0→4→0
  bool btnMode = digitalRead(BTN_MODE);
  if (btnMode == LOW && lastBtnMode == HIGH && (now - lastModePress > DEBOUNCE_MS)) {
    lastModePress = now;
    displayMode = (displayMode + 1) % MODE_COUNT;
    Serial.print("Mode -> "); Serial.print(displayMode);
    Serial.print(" ("); Serial.print(getModeName(displayMode)); Serial.println(")");
    takeMeasurement();
    updateDisplay();
  }
  lastBtnMode = btnMode;
}

// ─── Take Measurement ────────────────────────────────────────

void takeMeasurement() {
  // Average 5 samples for stable ADC readings
  long s1 = 0, s2 = 0, s3 = 0;
  for (int i = 0; i < 5; i++) {
    s1 += analogRead(POT_GOOD);
    s2 += analogRead(POT_OKAY);
    s3 += analogRead(POT_BAD);
    delay(10);
  }
  int p1 = s1 / 5;
  int p2 = s2 / 5;
  int p3 = s3 / 5;

  // Highest pot above threshold wins.
  // All near zero → green / good (default safe state).
  if (p3 > POT_THRESH && p3 >= p1 && p3 >= p2) {
    activeScenario = 2;
    activePotValue = p3;
  } else if (p2 > POT_THRESH && p2 >= p1) {
    activeScenario = 1;
    activePotValue = p2;
  } else if (p1 > POT_THRESH) {
    activeScenario = 0;
    activePotValue = p1;
  } else {
    // Nothing turned — show midpoint of good zone
    activeScenario = 0;
    activePotValue = ADC_MAX / 2;
  }

  computeSensorValues();
  updateIndicators();
  printSerial(p1, p2, p3);
}

// ─── Compute Sensor Values Per Mode ──────────────────────────

void computeSensorValues() {
  switch (displayMode) {

    case 0: // Temperature °C
      // Good: 18–26°C (most plants thrive)
      // Okay: 27–35°C (warm, tolerable)
      // Bad:  36–45°C (heat stress / damage)
      if      (activeScenario == 0) sensorVal = mapF(activePotValue, 0, ADC_MAX, 18.0, 26.0);
      else if (activeScenario == 1) sensorVal = mapF(activePotValue, 0, ADC_MAX, 27.0, 35.0);
      else                          sensorVal = mapF(activePotValue, 0, ADC_MAX, 36.0, 45.0);
      break;

    case 1: // Moisture %
      // Good: 40–65% (optimal for most plants)
      // Okay: 20–39% (dry, monitor closely)
      // Bad:   0–15% (critically dry, wilting risk)
      if      (activeScenario == 0) sensorVal = mapF(activePotValue, 0, ADC_MAX, 40.0, 65.0);
      else if (activeScenario == 1) sensorVal = mapF(activePotValue, 0, ADC_MAX, 20.0, 39.0);
      else                          sensorVal = mapF(activePotValue, 0, ADC_MAX,  0.0, 15.0);
      break;

    case 2: // Conductivity / EC (µS/cm)
      // Good:  200–800  (balanced nutrient availability)
      // Okay:  801–1500 (elevated, may cause osmotic stress)
      // Bad:  1501–2500 (toxic salt levels for most plants)
      if      (activeScenario == 0) sensorVal = mapF(activePotValue, 0, ADC_MAX,  200.0,  800.0);
      else if (activeScenario == 1) sensorVal = mapF(activePotValue, 0, ADC_MAX,  801.0, 1500.0);
      else                          sensorVal = mapF(activePotValue, 0, ADC_MAX, 1501.0, 2500.0);
      break;

    case 3: // Nutrients N/P/K (mg/kg)
      // Good:  N 50–150, P 30–80,  K 100–200  (sufficient)
      // Okay:  N 20–49,  P 10–29,  K  40–99   (borderline deficient)
      // Bad:   N  1–15,  P  1–8,   K   5–30   (deficient, growth impaired)
      if (activeScenario == 0) {
        npkN = (int)mapF(activePotValue, 0, ADC_MAX,  50, 150);
        npkP = (int)mapF(activePotValue, 0, ADC_MAX,  30,  80);
        npkK = (int)mapF(activePotValue, 0, ADC_MAX, 100, 200);
      } else if (activeScenario == 1) {
        npkN = (int)mapF(activePotValue, 0, ADC_MAX, 20, 49);
        npkP = (int)mapF(activePotValue, 0, ADC_MAX, 10, 29);
        npkK = (int)mapF(activePotValue, 0, ADC_MAX, 40, 99);
      } else {
        npkN = (int)mapF(activePotValue, 0, ADC_MAX,  1, 15);
        npkP = (int)mapF(activePotValue, 0, ADC_MAX,  1,  8);
        npkK = (int)mapF(activePotValue, 0, ADC_MAX,  5, 30);
      }
      break;

    case 4: // pH
      // Good: 6.0–7.0 (ideal for most vegetables/flowers)
      // Okay: 5.0–5.9 (slightly acidic, acid-loving plants tolerate)
      // Bad:  3.5–4.9 (too acidic, nutrient lock-out risk)
      if      (activeScenario == 0) sensorVal = mapF(activePotValue, 0, ADC_MAX, 6.0, 7.0);
      else if (activeScenario == 1) sensorVal = mapF(activePotValue, 0, ADC_MAX, 5.0, 5.9);
      else                          sensorVal = mapF(activePotValue, 0, ADC_MAX, 3.5, 4.9);
      break;
  }
}

// ─── Update LCD ──────────────────────────────────────────────

void updateDisplay() {
  lcd.clear();

  // Row 0: mode index + name  e.g. "[2] Conductivity"
  lcd.setCursor(0, 0);
  lcd.print("["); lcd.print(displayMode); lcd.print("] ");
  lcd.print(getModeName(displayMode));

  // Row 1: reading + status label
  lcd.setCursor(0, 1);

  switch (displayMode) {

    case 0: // "Temp:22.5C GOOD"
      lcd.print("Temp:");
      lcd.print(sensorVal, 1);
      lcd.print("C ");
      lcd.print(statusLabel());
      break;

    case 1: // "Moist:55% GOOD"
      lcd.print("Moist:");
      lcd.print((int)sensorVal);
      lcd.print("% ");
      lcd.print(statusLabel());
      break;

    case 2: // "EC:450uS GOOD"
      lcd.print("EC:");
      lcd.print((int)sensorVal);
      lcd.print("uS ");
      lcd.print(statusLabel());
      break;

    case 3: // "N:80 P:45 K:140"
      lcd.print("N:"); lcd.print(npkN);
      lcd.print(" P:"); lcd.print(npkP);
      lcd.print(" K:"); lcd.print(npkK);
      break;

    case 4: // "pH:6.5 GOOD"
      lcd.print("pH:");
      lcd.print(sensorVal, 1);
      lcd.print(" ");
      lcd.print(statusLabel());
      break;
  }
}

// ─── Update LEDs and Buzzer ──────────────────────────────────

void updateIndicators() {
  digitalWrite(LED_GREEN,  LOW);
  digitalWrite(LED_YELLOW, LOW);
  digitalWrite(LED_RED,    LOW);
  noTone(BUZZER_PIN);

  switch (activeScenario) {
    case 0: // Good — green, silent
      digitalWrite(LED_GREEN, HIGH);
      break;

    case 1: // Okay — yellow, silent
      digitalWrite(LED_YELLOW, HIGH);
      break;

    case 2: // Bad — red + 3-tone alarm
      digitalWrite(LED_RED, HIGH);
      tone(BUZZER_PIN, 1500, 300); delay(400);
      tone(BUZZER_PIN, 1100, 300); delay(400);
      tone(BUZZER_PIN, 1500, 300); delay(300);
      noTone(BUZZER_PIN);
      break;
  }
}

// ─── Startup: Cycle LEDs Until MODE Pressed ──────────────────

void waitForModeSelect() {
  while (true) {
    digitalWrite(LED_RED, HIGH);
    if (checkModeButton()) return;
    delay(300);
    digitalWrite(LED_RED, LOW);

    digitalWrite(LED_YELLOW, HIGH);
    if (checkModeButton()) return;
    delay(300);
    digitalWrite(LED_YELLOW, LOW);

    digitalWrite(LED_GREEN, HIGH);
    if (checkModeButton()) return;
    delay(300);
    digitalWrite(LED_GREEN, LOW);

    if (checkModeButton()) return;
    delay(100);
  }
}

bool checkModeButton() {
  if (digitalRead(BTN_MODE) == LOW) {
    delay(50);
    if (digitalRead(BTN_MODE) == LOW) {
      digitalWrite(LED_RED,    LOW);
      digitalWrite(LED_YELLOW, LOW);
      digitalWrite(LED_GREEN,  LOW);

      tone(BUZZER_PIN, 2000, 100);
      delay(150);
      noTone(BUZZER_PIN);

      displayMode = 0;
      updateDisplay();

      Serial.println("Mode selected — entering Mode 0 (Temperature)");

      while (digitalRead(BTN_MODE) == LOW) delay(10);
      delay(DEBOUNCE_MS);

      return true;
    }
  }
  return false;
}

// ─── Helpers ─────────────────────────────────────────────────

const char* getModeName(int mode) {
  switch (mode) {
    case 0: return "Temperature";
    case 1: return "Moisture";
    case 2: return "Conductivity";
    case 3: return "Nutrients";
    case 4: return "pH Level";
    default: return "Unknown";
  }
}

const char* statusLabel() {
  switch (activeScenario) {
    case 0: return "GOOD";
    case 1: return "OKAY";
    default: return "BAD!";
  }
}

// mapF: like Arduino map() but for floats
float mapF(long x, long in_min, long in_max, float out_min, float out_max) {
  return (float)(x - in_min) * (out_max - out_min) / (float)(in_max - in_min) + out_min;
}

// ─── Serial Debug ────────────────────────────────────────────

void printSerial(int p1, int p2, int p3) {
  Serial.print("Mode "); Serial.print(displayMode);
  Serial.print(" ["); Serial.print(getModeName(displayMode)); Serial.print("]");
  Serial.print("  Pots — G:"); Serial.print(p1);
  Serial.print(" O:"); Serial.print(p2);
  Serial.print(" B:"); Serial.print(p3);
  Serial.print("  Active: ");
  Serial.print(activeScenario == 0 ? "GOOD" : activeScenario == 1 ? "OKAY" : "BAD!");
  Serial.print("  | ");

  if (displayMode == 3) {
    Serial.print("N:"); Serial.print(npkN);
    Serial.print(" P:"); Serial.print(npkP);
    Serial.print(" K:"); Serial.println(npkK);
  } else {
    Serial.print("Value: "); Serial.println(sensorVal, 1);
  }
}
