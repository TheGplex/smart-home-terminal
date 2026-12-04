#include <Arduino.h>

#include "card_reader.h"

void setup() {
  Serial.begin(115200);
  delay(500);

  if (!card_reader::begin()) {
    Serial.printf("RC522 antwortet nicht (Version 0x%02X), Verdrahtung prüfen.\n",
                  card_reader::version());
  } else {
    Serial.printf("RC522 bereit (Version 0x%02X).\n", card_reader::version());
  }
}

void loop() {
  card_reader::Uid uid;
  if (card_reader::poll(uid)) {
    Serial.printf("Karte: %s\n", card_reader::toHex(uid).c_str());
  }
}
