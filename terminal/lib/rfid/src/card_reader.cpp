#include "card_reader.h"

#include <Arduino.h>
#include <MFRC522.h>
#include <SPI.h>

namespace card_reader {

namespace {

constexpr uint32_t CHECK_MS = 2000;
constexpr uint32_t REINIT_MS = 60000;

MFRC522* rfid = nullptr;
uint32_t lastCheck = 0;
uint32_t lastReinit = 0;

}  // namespace

bool begin(const Pins& pins) {
  // SPI.begin() a second time (display already started it) only reapplies
  // the same pins.
  SPI.begin(pins.sck, pins.miso, pins.mosi, pins.ss);
  static MFRC522 chip(pins.ss, pins.rst);
  rfid = &chip;
  reinit();
  return healthy();
}

uint8_t version() {
  return rfid ? rfid->PCD_ReadRegister(MFRC522::VersionReg) : 0;
}

bool healthy() {
  uint8_t v = version();
  return v != 0x00 && v != 0xFF;
}

void reinit() {
  if (!rfid) return;
  rfid->PCD_Init();
  delay(50);
  lastReinit = millis();
}

void maintain(uint32_t nowMs) {
  if (!rfid) return;
  if (nowMs - lastCheck < CHECK_MS) return;
  lastCheck = nowMs;

  if (!healthy()) {
    Serial.printf("RC522 not responding (0x%02X), restarting ...\n", version());
    reinit();
    Serial.println(healthy() ? "RC522 ready again." : "RC522 still dead, check the wiring.");
  } else if (nowMs - lastReinit > REINIT_MS) {
    // The chip can hang and still report a valid version.
    reinit();
  }
}

bool poll(Uid& uid) {
  if (!rfid || !rfid->PICC_IsNewCardPresent() || !rfid->PICC_ReadCardSerial()) {
    return false;
  }
  uid.len = rfid->uid.size > MAX_UID_LEN ? MAX_UID_LEN : rfid->uid.size;
  memcpy(uid.bytes, rfid->uid.uidByte, uid.len);

  // Put the card into HALT state: it only responds again after it has
  // left the field and been presented again.
  rfid->PICC_HaltA();
  rfid->PCD_StopCrypto1();
  return true;
}

void toHex(const Uid& uid, char* out, size_t size) {
  size_t pos = 0;
  if (size) out[0] = 0;
  for (uint8_t i = 0; i < uid.len && pos + 2 < size; i++) {
    pos += snprintf(out + pos, size - pos, "%02X", uid.bytes[i]);
  }
}

}  // namespace card_reader
