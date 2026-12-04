#include "card_reader.h"

#include <MFRC522.h>
#include <SPI.h>

namespace card_reader {

namespace {
MFRC522 rfid(RC522_SS, RC522_RST);
}

bool begin() {
  SPI.begin(RC522_SCK, RC522_MISO, RC522_MOSI, RC522_SS);
  reinit();
  return healthy();
}

uint8_t version() {
  return rfid.PCD_ReadRegister(MFRC522::VersionReg);
}

bool healthy() {
  uint8_t v = version();
  return v != 0x00 && v != 0xFF;
}

void reinit() {
  rfid.PCD_Init();
  delay(50);
}

bool poll(Uid& uid) {
  if (!rfid.PICC_IsNewCardPresent() || !rfid.PICC_ReadCardSerial()) {
    return false;
  }
  uid.len = rfid.uid.size > MAX_UID_LEN ? MAX_UID_LEN : rfid.uid.size;
  memcpy(uid.bytes, rfid.uid.uidByte, uid.len);

  // Karte in den HALT-Zustand versetzen: Sie meldet sich erst wieder,
  // wenn sie aus dem Feld genommen und neu aufgelegt wird.
  rfid.PICC_HaltA();
  rfid.PCD_StopCrypto1();
  return true;
}

String toHex(const Uid& uid) {
  String s;
  char b[4];
  for (uint8_t i = 0; i < uid.len; i++) {
    snprintf(b, sizeof(b), i ? ":%02X" : "%02X", uid.bytes[i]);
    s += b;
  }
  return s;
}

}  // namespace card_reader
