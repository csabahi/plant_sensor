/*
 * XIAO ESP32-C3 smoke test — no wiring needed, USB only.
 * Checks: upload works, USB serial works, chip info, deep sleep + timer wake,
 * and RTC memory surviving sleep (the real firmware relies on all of these).
 *
 * Tools > USB CDC On Boot: Enabled. Serial Monitor @115200.
 * Note: USB disconnects during deep sleep; the Serial Monitor reconnects on each wake
 * (Arduino IDE 2.x usually does this by itself — if not, close/reopen it).
 */
#include <esp_sleep.h>

RTC_DATA_ATTR uint32_t bootCount = 0;  // lives in RTC memory, survives deep sleep
constexpr uint64_t SLEEP_US = 10ULL * 1000000ULL;  // 10 s

void setup() {
  Serial.begin(115200);
  const uint32_t t0 = millis();
  while (!Serial && millis() - t0 < 3000) { }

  ++bootCount;
  Serial.printf("\n=== Boot #%lu ===\n", static_cast<unsigned long>(bootCount));

  switch (esp_sleep_get_wakeup_cause()) {
    case ESP_SLEEP_WAKEUP_TIMER: Serial.println("Wake cause: timer (deep sleep works)"); break;
    case ESP_SLEEP_WAKEUP_GPIO:  Serial.println("Wake cause: GPIO");                    break;
    default:                     Serial.println("Wake cause: power-on / reset");        break;
  }

  Serial.printf("Chip: %s rev %d, %d core(s), %lu MHz\n", ESP.getChipModel(), ESP.getChipRevision(),
                ESP.getChipCores(), static_cast<unsigned long>(ESP.getCpuFreqMHz()));
  Serial.printf("Flash: %lu KB  Free heap: %lu B\n", static_cast<unsigned long>(ESP.getFlashChipSize() / 1024),
                static_cast<unsigned long>(ESP.getFreeHeap()));
  Serial.printf("Core version: %s\n", ESP.getSdkVersion());

  // Floating ADC read on A1 — just proves the ADC path runs (value is meaningless unconnected).
  Serial.printf("A1 (floating): %lu mV\n", static_cast<unsigned long>(analogReadMilliVolts(A1)));

  if (bootCount >= 3) {
    Serial.println("Deep sleep cycled 3 times. All good — staying awake. Press RESET to rerun.");
    return;
  }

  Serial.println("Sleeping 10 s...");
  Serial.flush();
  delay(100);
  esp_sleep_enable_timer_wakeup(SLEEP_US);
  esp_deep_sleep_start();
}

void loop() { delay(1000); }