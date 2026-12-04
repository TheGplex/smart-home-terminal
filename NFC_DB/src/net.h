#pragma once

#include <Arduino.h>

// WLAN- und MQTT-Verbindung zum Raspberry Pi.
// Baut beide Verbindungen selbständig wieder auf, wenn sie abreißen.
namespace net {

using MessageHandler = void (*)(const char* topic, const uint8_t* payload, unsigned int len);

// Startet das WLAN. handler bekommt alle Nachrichten auf dem Antwort-Topic.
void begin(MessageHandler handler);

// Muss regelmäßig aufgerufen werden: hält die Verbindungen und verarbeitet
// eingehende Nachrichten.
void loop();

bool connected();

bool publish(const char* topic, const char* payload);

// Terminal-ID = MQTT-Benutzername
const char* terminalId();

void printStatus();

}  // namespace net
