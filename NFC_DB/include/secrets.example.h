#pragma once

// Terminal credentials.
//
// Copy this file to include/secrets.h and fill it in.
// secrets.h is in .gitignore and never goes into the repository.

#define WIFI_SSID "HTL-WLAN-IoT"
#define WIFI_PASSWORD "..."

// Host name (".local" is resolved via mDNS) or IP of the Raspberry Pi
#define MQTT_HOST "bolena.local"
#define MQTT_PORT 8883  // TLS

// MQTT user of the terminal. Also the terminal ID in the topics; it must be
// registered on the Pi with "sht-admin terminal add".
#define MQTT_USER "terminal1"
#define MQTT_PASSWORD "..."

// The Pi's CA certificate is not here but in include/mqtt_ca.h
// (generated on the Pi, see README).
