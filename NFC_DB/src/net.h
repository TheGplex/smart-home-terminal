#pragma once

#include <Arduino.h>

// WLAN and MQTT connection to the Raspberry Pi.
// Re-establishes both connections on its own when they drop.
namespace net {

using MessageHandler = void (*)(const char* topic, const uint8_t* payload, unsigned int len);

// Starts the WLAN. handler receives all responses for this terminal
// (sht/terminal/<id>/+/response) and the presence list (sht/presence).
void begin(MessageHandler handler);

// Must be called regularly: keeps the connections alive and processes
// incoming messages.
void loop();

bool connected();

bool publish(const char* topic, const char* payload);

// terminal ID = MQTT user name
const char* terminalId();

void printStatus();

}  // namespace net
