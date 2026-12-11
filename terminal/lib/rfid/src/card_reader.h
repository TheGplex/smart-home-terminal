#pragma once

#include <stddef.h>
#include <stdint.h>

// Wraps the RC522. The rest of the firmware only sees UIDs.
namespace card_reader {

constexpr uint8_t MAX_UID_LEN = 10;
// 10 bytes as hex plus terminator
constexpr size_t HEX_LEN = MAX_UID_LEN * 2 + 1;

struct Pins {
  int sck, miso, mosi, ss, rst;
};

struct Uid {
  uint8_t bytes[MAX_UID_LEN];
  uint8_t len;
};

// Initializes SPI and the RC522. Returns false if the chip does not respond.
// The SPI bus may be shared with the display (separate CS).
bool begin(const Pins& pins);

// RC522 firmware version (0x91/0x92 = genuine chip, 0x00/0xFF = wiring error).
uint8_t version();

// true if the chip reports a plausible version (not 0x00/0xFF).
bool healthy();

// Re-initializes the RC522 with a soft reset. For a hung chip.
void reinit();

// Call regularly. Checks the chip every 2 s and re-initializes it every
// minute as a precaution, because the RC522 occasionally hangs.
void maintain(uint32_t nowMs);

// Reads a newly presented card. The same card is only reported again after
// it has been removed and presented again.
bool poll(Uid& uid);

// UID as hex without separators, e.g. "04A1B2C3" (MQTT protocol format).
void toHex(const Uid& uid, char* out, size_t size);

}  // namespace card_reader
