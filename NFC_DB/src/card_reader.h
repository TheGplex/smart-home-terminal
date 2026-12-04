#pragma once

#include <Arduino.h>

// Kapselt den RC522. Der Rest der Firmware sieht nur UIDs.
namespace card_reader {

constexpr size_t MAX_UID_LEN = 10;

struct Uid {
  uint8_t bytes[MAX_UID_LEN];
  uint8_t len;
};

// Initialisiert SPI und den RC522. Gibt false zurück, wenn der Chip nicht antwortet.
bool begin();

// Firmware-Version des RC522 (0x91/0x92 = echter Chip, 0x00/0xFF = Verdrahtungsfehler).
uint8_t version();

// true, wenn der Chip eine plausible Version meldet (nicht 0x00/0xFF).
bool healthy();

// Setzt den RC522 per Soft-Reset neu auf. Für einen hängenden Chip.
void reinit();

// Liest eine neu aufgelegte Karte. Dieselbe Karte wird erst nach dem Entfernen
// und erneuten Auflegen wieder gemeldet.
bool poll(Uid& uid);

// UID als Hex-String ohne Trennzeichen, z. B. "04A1B2C3" (Format des MQTT-Protokolls).
String toHex(const Uid& uid);

}  // namespace card_reader
