/*
 * Moisture sensor test with the cable's 3-pin housing plugged straight onto D1-D2-D3.
 * TEMPORARY wiring for testing without a breadboard: GPIOs act as the sensor's power and ground.
 *
 *   Sensor A -> D1 (ADC input)
 *   Sensor + -> D2 (driven HIGH = 3.3 V supply, ~5 mA is fine for a GPIO)
 *   Sensor - -> D3 (driven LOW  = ground)
 *
 * Check the housing order before plugging in: A must land on D1, + on D2, - on D3.
 * Plug the housing on so the wire marked A is at the D1 end.
 *
 * Serial Monitor @115200. Prints mV every 500 ms.
 */

constexpr uint8_t PIN_A   = D1;  // GPIO3, ADC1
constexpr uint8_t PIN_VCC = D2;  // GPIO4
constexpr uint8_t PIN_GND = D3;  // GPIO5
constexpr uint8_t SAMPLES = 16;

void setup() {
  Serial.begin(115200);
  const uint32_t t0 = millis();
  while (!Serial && millis() - t0 < 3000) { }

  pinMode(PIN_GND, OUTPUT);
  digitalWrite(PIN_GND, LOW);   // ground first, then power
  pinMode(PIN_VCC, OUTPUT);
  digitalWrite(PIN_VCC, HIGH);

  analogReadResolution(12);
  analogSetAttenuation(ADC_11db);
  delay(200);                   // let the sensor's oscillator and filter settle

  Serial.println(F("\nSensor test: A=D1, +=D2, -=D3"));
  Serial.println(F("moist_mV"));
}

void loop() {
  uint32_t sum = 0;
  for (uint8_t i = 0; i < SAMPLES; ++i) {
    sum += analogReadMilliVolts(PIN_A);
    delayMicroseconds(500);
  }
  Serial.println(sum / SAMPLES);
  delay(500);
}