#pragma once

#include <Arduino.h>

// Wraps the RC522. The rest of the firmware only sees UIDs.
namespace card_reader {

constexpr size_t MAX_UID_LEN = 10;

struct Uid {
  uint8_t bytes[MAX_UID_LEN];
  uint8_t len;
};

// Initializes SPI and the RC522. Returns false if the chip does not respond.
bool begin();

// RC522 firmware version (0x91/0x92 = genuine chip, 0x00/0xFF = wiring error).
uint8_t version();

// true if the chip reports a plausible version (not 0x00/0xFF).
bool healthy();

// Re-initializes the RC522 with a soft reset. For a hung chip.
void reinit();

// Reads a newly presented card. The same card is only reported again after
// it has been removed and presented again.
bool poll(Uid& uid);

// UID as a hex string without separators, e.g. "04A1B2C3" (MQTT protocol format).
String toHex(const Uid& uid);

}  // namespace card_reader
