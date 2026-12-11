#pragma once

#include <stddef.h>
#include <stdint.h>

#include "central.h"

// Terminal logic: connects card reader, central server and user interface.
// Knows nothing about MQTT or the demo server, only central::Transport.
namespace app {

void begin(central::Transport& transport);

// Every message from the broker (or the demo server) goes in here.
void handleMessage(const char* topic, const uint8_t* payload, size_t len);

// A card was presented (from the reader or the demo console).
void presentCard(const char* uidHex);

// Call regularly: timeouts, hardware buttons.
void loop(uint32_t nowMs);

const central::Client& client();

// Starts a logout like the menu entry (console command).
void requestLogout(int employeeId);

}  // namespace app
