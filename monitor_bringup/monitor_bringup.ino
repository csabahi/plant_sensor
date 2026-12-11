/*
 * Plant Monitor — bench bring-up / calibration sketch
 * Board: Seeed XIAO ESP32-C3  (Arduino core "esp32" by Espressif, board "XIAO_ESP32C3",
 *        Tools > USB CDC On Boot: Enabled)
 * Libs:  GxEPD2 (Jean-Marc Zingg), Adafruit GFX Library
 *
 * Wiring (breadboard, USB power only — NO LiPo yet):
 *   Waveshare 1.54" e-Paper (200x200 B/W)
 *     VCC -> 3V3     GND -> GND
 *     DIN -> D10     CLK -> D8
 *     CS  -> D4      DC  -> D5
 *     RST -> D0      BUSY-> D7
 *   Capacitive moisture sensor v1.2
 *     VCC -> D6 (switched from GPIO so it only draws current while reading)
 *     GND -> GND     AOUT -> D1 (A1)
 *   Battery-sense divider (wire later, when the LiPo goes on)
 *     BAT+ pad -> 1M -> D2 (A2) -> 1M -> GND, 100nF from D2 to GND
 *   Button: D3 <-> GND (internal pull-up; D3 = GPIO5 can wake from deep sleep later)
 *
 * Pin choices: analog inputs on GPIO3/4 (ADC1 — ADC2/GPIO5 is unreliable on the C3),
 * nothing that loads GPIO9 (boot strap), sensor power on GPIO21 (only blips during boot log).
 *
 * Use: open Serial Monitor @115200. Readings stream every 500 ms.
 *      Press the button to draw the current readings on the e-paper.
 *      Calibrate: note mV with probe in dry air (DRY) and up to the line in water (WET).
 */

#include <GxEPD2_BW.h>
#include <Fonts/FreeMonoBold9pt7b.h>
#include <Fonts/FreeMonoBold12pt7b.h>

// ---- Pins ------------------------------------------------------------------
constexpr uint8_t PIN_EPD_CS   = D4;
constexpr uint8_t PIN_EPD_DC   = D5;
constexpr uint8_t PIN_EPD_RST  = D0;
constexpr uint8_t PIN_EPD_BUSY = D7;
constexpr uint8_t PIN_MOIST    = A1;  // GPIO3
constexpr uint8_t PIN_VBAT     = A2;  // GPIO4
constexpr uint8_t PIN_SENS_PWR = D6;  // GPIO21
constexpr uint8_t PIN_BTN      = D3;  // GPIO5

// ---- Tunables --------------------------------------------------------------
constexpr uint16_t SENSOR_SETTLE_MS = 150;  // 555 oscillator + RC filter settle time
constexpr uint8_t  ADC_SAMPLES      = 16;
constexpr float    VBAT_DIVIDER     = 2.0f; // 1M / 1M
// Placeholders — replace with your measured values after calibration.
constexpr uint32_t MOIST_DRY_MV = 2300;
constexpr uint32_t MOIST_WET_MV = 1000;

// If your module's back sticker says V2 (most current ones), use D67 (SSD1681).
// For an older V1 module, switch both occurrences to GxEPD2_154.
GxEPD2_BW<GxEPD2_154_D67, GxEPD2_154_D67::HEIGHT>
    display(GxEPD2_154_D67(PIN_EPD_CS, PIN_EPD_DC, PIN_EPD_RST, PIN_EPD_BUSY));

// ---- Sensing ---------------------------------------------------------------
static uint32_t averageMv(uint8_t pin) {
  uint32_t sum = 0;
  for (uint8_t i = 0; i < ADC_SAMPLES; ++i) {
    sum += analogReadMilliVolts(pin);
    delayMicroseconds(500);
  }
  return sum / ADC_SAMPLES;
}

static uint32_t readMoistureMv() {
  digitalWrite(PIN_SENS_PWR, HIGH);
  delay(SENSOR_SETTLE_MS);
  const uint32_t mv = averageMv(PIN_MOIST);
  digitalWrite(PIN_SENS_PWR, LOW);
  return mv;
}

static uint32_t readBatteryMv() {
  return static_cast<uint32_t>(averageMv(PIN_VBAT) * VBAT_DIVIDER);
}

static int moisturePercent(uint32_t mv) {
  // Sensor output falls as moisture rises.
  const long pct = map(static_cast<long>(mv), MOIST_DRY_MV, MOIST_WET_MV, 0, 100);
  return constrain(pct, 0, 100);
}

// ---- Display ---------------------------------------------------------------
static void drawReadings(uint32_t moistMv, uint32_t vbatMv) {
  const int pct = moisturePercent(moistMv);

  display.setFullWindow();
  display.firstPage();
  do {
    display.fillScreen(GxEPD_WHITE);
    display.setTextColor(GxEPD_BLACK);

    display.setFont(&FreeMonoBold12pt7b);
    display.setCursor(8, 28);
    display.print("Bring-up");

    display.setFont(&FreeMonoBold9pt7b);
    display.setCursor(8, 70);
    display.printf("Moist: %lu mV", static_cast<unsigned long>(moistMv));
    display.setCursor(8, 96);
    display.printf("Est:   %d %%", pct);
    display.setCursor(8, 122);
    display.printf("VBAT:  %lu mV", static_cast<unsigned long>(vbatMv));

    // Moisture bar
    constexpr int16_t bx = 8, by = 150, bw = 184, bh = 24;
    display.drawRect(bx, by, bw, bh, GxEPD_BLACK);
    display.fillRect(bx + 2, by + 2, (bw - 4) * pct / 100, bh - 4, GxEPD_BLACK);
  } while (display.nextPage());

  display.hibernate();  // ~0 µA; image stays on screen
}

// ---- Arduino ---------------------------------------------------------------
void setup() {
  Serial.begin(115200);
  const uint32_t t0 = millis();
  while (!Serial && millis() - t0 < 2000) { }  // wait briefly for USB CDC

  pinMode(PIN_SENS_PWR, OUTPUT);
  digitalWrite(PIN_SENS_PWR, LOW);
  pinMode(PIN_BTN, INPUT_PULLUP);
  analogReadResolution(12);
  analogSetAttenuation(ADC_11db);  // ~0–2.5 V usable on the C3

  display.init(115200, true, 2, false);
  display.setRotation(0);

  Serial.println(F("\nPlant monitor bring-up"));
  Serial.println(F("moist_mV,pct,vbat_mV"));
  drawReadings(readMoistureMv(), readBatteryMv());
}

void loop() {
  static uint32_t lastPrint = 0;
  static bool lastBtn = HIGH;
  static uint32_t lastBtnChange = 0;

  const uint32_t now = millis();

  if (now - lastPrint >= 500) {
    lastPrint = now;
    const uint32_t m = readMoistureMv();
    const uint32_t b = readBatteryMv();
    Serial.printf("%lu,%d,%lu\n", static_cast<unsigned long>(m), moisturePercent(m),
                  static_cast<unsigned long>(b));
  }

  const bool btn = digitalRead(PIN_BTN);
  if (btn != lastBtn && now - lastBtnChange > 30) {  // 30 ms debounce
    lastBtnChange = now;
    lastBtn = btn;
    if (btn == LOW) {
      Serial.println(F("# button -> refreshing display"));
      drawReadings(readMoistureMv(), readBatteryMv());
    }
  }
}