#include <Arduino.h>

static uint32_t counter = 0;

void setup() {
    pinMode(LED_BUILTIN, OUTPUT);
    Serial.begin(115200);
    // Three short flashes identify this firmware even if serial is unavailable.
    for (unsigned int i = 0; i < 3; ++i) {
        digitalWrite(LED_BUILTIN, HIGH);
        delay(150);
        digitalWrite(LED_BUILTIN, LOW);
        delay(150);
    }
}

void loop() {
    digitalWrite(LED_BUILTIN, HIGH);
    delay(100);
    digitalWrite(LED_BUILTIN, LOW);
    Serial.print("UNO R4 serial probe v1: ");
    Serial.println(counter++);
    delay(900);
}
