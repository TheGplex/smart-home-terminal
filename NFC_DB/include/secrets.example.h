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

// CA-Zertifikat des Pi. Ausgabe von "sudo pi_server/deploy/ca-header.sh"
// auf dem Pi hier einfügen (ersetzt die folgenden Zeilen).
#define MQTT_CA_CERT R"PEM(
-----BEGIN CERTIFICATE-----
...
-----END CERTIFICATE-----
)PEM"
