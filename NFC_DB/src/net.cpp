#include "net.h"

#include <ESPmDNS.h>
#include <PubSubClient.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>

#if __has_include("secrets.h")
#include "secrets.h"
#else
#error "include/secrets.h missing: copy include/secrets.example.h and fill it in"
#endif

// The Pi's CA certificate, generated on the Pi and fetched with scp
// (see README). Alternatively MQTT_CA_CERT may be defined in secrets.h.
#if __has_include("mqtt_ca.h")
#include "mqtt_ca.h"
#endif

#ifndef MQTT_CA_CERT
#error "include/mqtt_ca.h missing: run ca-header.sh on the Pi and fetch it with scp (see README)"
#endif

namespace net {

namespace {

constexpr unsigned long MQTT_RETRY_MS = 5000;
constexpr uint32_t MDNS_TIMEOUT_MS = 2000;
// Without a limit the TLS handshake waits up to 120 s if the Pi hangs.
constexpr unsigned long TLS_HANDSHAKE_TIMEOUT_S = 5;

// TLS-only connection. The Pi must present a certificate from the private CA
// issued for MQTT_HOST, otherwise no connection is established.
//
// Why a subclass: PubSubClient connects by IP because we resolve the name
// ourselves via mDNS. For an IP connection, Arduino-ESP32 2.x does not use the
// IP as the host name for certificate verification but the text of the CA
// certificate, so verification always fails. Here MQTT_HOST, which is in the
// Pi's certificate, is passed instead.
class BrokerClient : public WiFiClientSecure {
 public:
  using WiFiClientSecure::connect;
  int connect(IPAddress ip, uint16_t port) override {
    return WiFiClientSecure::connect(ip, port, MQTT_HOST, MQTT_CA_CERT, nullptr, nullptr);
  }
};

BrokerClient wifiClient;
PubSubClient mqtt(wifiClient);
MessageHandler handler = nullptr;
String responseTopic;
unsigned long lastAttempt = 0;
bool attempted = false;
bool mdnsStarted = false;
bool wasWifiConnected = false;

void onMessage(char* topic, byte* payload, unsigned int len) {
  if (handler) handler(topic, payload, len);
}

// Resolves MQTT_HOST. ".local" names go through mDNS because the ESP32's
// regular DNS resolver does not handle them.
bool resolveBroker(IPAddress& ip) {
  String host = MQTT_HOST;
  if (host.endsWith(".local")) {
    if (!mdnsStarted) mdnsStarted = MDNS.begin(MQTT_USER);
    ip = MDNS.queryHost(host.substring(0, host.length() - 6), MDNS_TIMEOUT_MS);
    // 0.0.0.0 = not found. Compared as a string because the IPAddress
    // operators differ between Arduino core 2.x and 3.x.
    return ip.toString() != "0.0.0.0";
  }
  return WiFi.hostByName(MQTT_HOST, ip) == 1;
}

void connectMqtt() {
  IPAddress ip;
  if (!resolveBroker(ip)) {
    Serial.printf("Broker %s not found.\n", MQTT_HOST);
    return;
  }
  mqtt.setServer(ip, MQTT_PORT);

  String clientId = String("sht-") + MQTT_USER;
  if (mqtt.connect(clientId.c_str(), MQTT_USER, MQTT_PASSWORD)) {
    mqtt.subscribe(responseTopic.c_str(), 1);
    mqtt.subscribe("sht/presence", 1);
    Serial.printf("MQTT connected to %s (%s), TLS.\n", MQTT_HOST, ip.toString().c_str());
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

void begin(MessageHandler h) {
  handler = h;
  // All responses for this terminal (rfid, session, ...)
  responseTopic = String("sht/terminal/") + MQTT_USER + "/+/response";

  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  wifiClient.setCACert(MQTT_CA_CERT);
  wifiClient.setHandshakeTimeout(TLS_HANDSHAKE_TIMEOUT_S);

  mqtt.setCallback(onMessage);
  // The presence list contains all employees, hence generous.
  mqtt.setBufferSize(4096);
  mqtt.setKeepAlive(15);
}

void loop() {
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

bool connected() {
  return mqtt.connected();
}

bool publish(const char* topic, const char* payload) {
  return mqtt.publish(topic, payload);
}

const char* terminalId() {
  return MQTT_USER;
}

void printStatus() {
  if (WiFi.status() == WL_CONNECTED) {
    Serial.printf("WLAN:     %s, IP %s, Signal %d dBm\n", WIFI_SSID,
                  WiFi.localIP().toString().c_str(), WiFi.RSSI());
  } else {
    Serial.printf("WLAN:     not connected (%s)\n", WIFI_SSID);
  }
  Serial.printf("MQTT:     %s, Broker %s:%d (TLS)\n", mqtt.connected() ? "connected" : "disconnected",
                MQTT_HOST, MQTT_PORT);
  Serial.printf("Terminal: %s\n", MQTT_USER);
}

}  // namespace net
