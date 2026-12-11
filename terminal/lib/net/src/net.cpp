#include "net.h"

#include <ESPmDNS.h>
#include <PubSubClient.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>

#include "protocol.h"

namespace net {

namespace {

constexpr unsigned long MQTT_RETRY_MS = 5000;
constexpr uint32_t MDNS_TIMEOUT_MS = 2000;
// Without a limit the TLS handshake waits up to 120 s if the Pi hangs.
constexpr unsigned long TLS_HANDSHAKE_TIMEOUT_S = 5;

// TLS-only connection. The Pi must present a certificate from the private CA
// issued for the configured host, otherwise no connection is established.
//
// Why a subclass: PubSubClient connects by IP because we resolve the name
// ourselves via mDNS. For an IP connection, Arduino-ESP32 2.x does not use the
// IP as the host name for certificate verification but the text of the CA
// certificate, so verification always fails. Here the configured host, which is in the
// Pi's certificate, is passed instead.
Config cfg{};

class BrokerClient : public WiFiClientSecure {
 public:
  using WiFiClientSecure::connect;
  int connect(IPAddress ip, uint16_t port) override {
    return WiFiClientSecure::connect(ip, port, cfg.host, cfg.caCert, nullptr, nullptr);
  }
};

BrokerClient wifiClient;
PubSubClient mqtt(wifiClient);
MessageHandler handler = nullptr;
char responseTopic[protocol::TOPIC_LEN];
unsigned long lastAttempt = 0;
bool attempted = false;
bool mdnsStarted = false;
bool wasWifiConnected = false;

void onMessage(char* topic, byte* payload, unsigned int len) {
  if (handler) handler(topic, payload, len);
}

// Resolves the broker host. ".local" names go through mDNS because the ESP32's
// regular DNS resolver does not handle them.
bool resolveBroker(IPAddress& ip) {
  String host = cfg.host;
  if (host.endsWith(".local")) {
    if (!mdnsStarted) mdnsStarted = MDNS.begin(cfg.user);
    ip = MDNS.queryHost(host.substring(0, host.length() - 6), MDNS_TIMEOUT_MS);
    // 0.0.0.0 = not found. Compared as a string because the IPAddress
    // operators differ between Arduino core 2.x and 3.x.
    return ip.toString() != "0.0.0.0";
  }
  return WiFi.hostByName(cfg.host, ip) == 1;
}

void connectMqtt() {
  IPAddress ip;
  if (!resolveBroker(ip)) {
    Serial.printf("Broker %s not found.\n", cfg.host);
    return;
  }
  mqtt.setServer(ip, cfg.port);

  String clientId = String("sht-") + cfg.user;
  if (mqtt.connect(clientId.c_str(), cfg.user, cfg.password)) {
    mqtt.subscribe(responseTopic, 1);
    mqtt.subscribe(protocol::PRESENCE_TOPIC, 1);
    Serial.printf("MQTT connected to %s (%s), TLS.\n", cfg.host, ip.toString().c_str());
  } else {
    // -2 = TCP/TLS failed (wrong CA, wrong port, Pi unreachable)
    //  4/5 = wrong user or password / not authorized
    char err[96] = "";
    wifiClient.lastError(err, sizeof(err));
    Serial.printf("MQTT connection failed (state %d%s%s).\n", mqtt.state(),
                  err[0] ? ", TLS: " : "", err);
  }
}

}  // namespace

void MqttTransport::begin(const Config& config, MessageHandler h) {
  cfg = config;
  handler = h;
  // All responses for this terminal (rfid, session, ...)
  protocol::responseFilter(responseTopic, sizeof(responseTopic), cfg.user);

  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.begin(cfg.wifiSsid, cfg.wifiPassword);

  wifiClient.setCACert(cfg.caCert);
  wifiClient.setHandshakeTimeout(TLS_HANDSHAKE_TIMEOUT_S);

  mqtt.setCallback(onMessage);
  // The presence list contains all employees, hence generous.
  mqtt.setBufferSize(4096);
  mqtt.setKeepAlive(15);
}

void MqttTransport::loop() {
  bool wifiUp = WiFi.status() == WL_CONNECTED;
  if (wifiUp != wasWifiConnected) {
    wasWifiConnected = wifiUp;
    if (wifiUp) {
      Serial.printf("WLAN connected, IP %s.\n", WiFi.localIP().toString().c_str());
    } else {
      Serial.println("WLAN disconnected.");
    }
  }
  if (!wifiUp) return;

  if (!mqtt.connected()) {
    if (!attempted || millis() - lastAttempt >= MQTT_RETRY_MS) {
      attempted = true;
      lastAttempt = millis();
      connectMqtt();
    }
    return;
  }
  mqtt.loop();
}

bool MqttTransport::connected() {
  return mqtt.connected();
}

bool MqttTransport::publish(const char* topic, const char* payload) {
  return mqtt.publish(topic, payload);
}

const char* MqttTransport::terminalId() {
  return cfg.user;
}

bool MqttTransport::wifiConnected() const {
  return WiFi.status() == WL_CONNECTED;
}

int MqttTransport::rssi() const {
  return WiFi.RSSI();
}

void MqttTransport::printStatus() const {
  if (wifiConnected()) {
    Serial.printf("WLAN:     %s, IP %s, Signal %d dBm\n", cfg.wifiSsid,
                  WiFi.localIP().toString().c_str(), WiFi.RSSI());
  } else {
    Serial.printf("WLAN:     not connected (%s)\n", cfg.wifiSsid);
  }
  Serial.printf("MQTT:     %s, Broker %s:%d (TLS)\n", mqtt.connected() ? "connected" : "disconnected",
                cfg.host, cfg.port);
  Serial.printf("Terminal: %s\n", cfg.user);
}

}  // namespace net
