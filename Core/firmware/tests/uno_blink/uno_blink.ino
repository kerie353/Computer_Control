// Uno R3 upload check. The onboard L LED toggles four times per second.
constexpr unsigned long kBlinkIntervalMs = 250;

void setup() {
  pinMode(LED_BUILTIN, OUTPUT);
}

void loop() {
  digitalWrite(LED_BUILTIN, HIGH);
  delay(kBlinkIntervalMs);
  digitalWrite(LED_BUILTIN, LOW);
  delay(kBlinkIntervalMs);
}
