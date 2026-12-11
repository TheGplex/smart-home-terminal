#pragma once

#include <stddef.h>
#include <stdint.h>

#include "central.h"

// WLAN and MQTT-over-TLS connection to the Raspberry Pi.
// Re-establishes both connections on its own when they drop.
namespace net {

struct Config {
  const char* wifiSsid;
  const char* wifiPassword;
  const char* host;  // name (".local" via mDNS) or IP, must be in the Pi's certificate
  uint16_t port;
  const char* user;  // MQTT user = terminal ID
  const char* password;
  const char* caCert;  // PEM of the Pi's CA
};

using MessageHandler = void (*)(const char* topic, const uint8_t* payload, size_t len);

class MqttTransport : public central::Transport {
 public:
  // handler receives all responses for this terminal and the presence list.
  // The strings in config must stay valid (string literals from secrets.h).
  void begin(const Config& config, MessageHandler handler);

  // Call regularly. A connection attempt can block for a few seconds
  // (mDNS and TLS handshake are limited), at most every 5 s while offline.
  void loop();

  bool connected() override;
  bool publish(const char* topic, const char* payload) override;
  const char* terminalId() override;

  bool wifiConnected() const;
  int rssi() const;
  void printStatus() const;
};

}  // namespace net
