#pragma once

// Zugangsdaten des Terminals.
//
// Diese Datei als include/secrets.h kopieren und ausfüllen.
// secrets.h steht in .gitignore und kommt nie ins Repository.

#define WIFI_SSID "HTL-WLAN-IoT"
#define WIFI_PASSWORD "..."

// Hostname (".local" wird per mDNS aufgelöst) oder IP des Raspberry Pi
#define MQTT_HOST "bolena.local"
#define MQTT_PORT 8883  // TLS

// MQTT-Benutzer des Terminals. Ist gleichzeitig die Terminal-ID in den
// Topics und muss auf dem Pi mit "sht-admin terminal add" freigeschaltet sein.
#define MQTT_USER "terminal1"
#define MQTT_PASSWORD "..."

// Das CA-Zertifikat des Pi steht nicht hier, sondern in include/mqtt_ca.h
// (wird auf dem Pi erzeugt, siehe README).
