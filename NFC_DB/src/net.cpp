#include "net.h"

#include <ESPmDNS.h>
#include <PubSubClient.h>
#include <WiFi.h>

#if __has_include("secrets.h")
#include "secrets.h"
#else
#error "include/secrets.h fehlt: include/secrets.example.h kopieren und ausfuellen"
#endif

namespace net {

namespace {

constexpr unsigned long MQTT_RETRY_MS = 5000;
constexpr uint32_t MDNS_TIMEOUT_MS = 2000;

WiFiClient wifiClient;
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

// Löst MQTT_HOST auf. ".local"-Namen gehen über mDNS, weil der normale
// DNS-Resolver des ESP32 sie nicht kennt.
bool resolveBroker(IPAddress& ip) {
  String host = MQTT_HOST;
  if (host.endsWith(".local")) {
    if (!mdnsStarted) mdnsStarted = MDNS.begin(MQTT_USER);
    ip = MDNS.queryHost(host.substring(0, host.length() - 6), MDNS_TIMEOUT_MS);
    // 0.0.0.0 = nicht gefunden. Vergleich über den String, weil sich die
    // IPAddress-Operatoren zwischen Arduino-Core 2.x und 3.x unterscheiden.
    return ip.toString() != "0.0.0.0";
  }
  return WiFi.hostByName(MQTT_HOST, ip) == 1;
}

void connectMqtt() {
  IPAddress ip;
  if (!resolveBroker(ip)) {
    Serial.printf("Broker %s nicht gefunden.\n", MQTT_HOST);
    return;
  }
  mqtt.setServer(ip, MQTT_PORT);

  String clientId = String("sht-") + MQTT_USER;
  if (mqtt.connect(clientId.c_str(), MQTT_USER, MQTT_PASSWORD)) {
    mqtt.subscribe(responseTopic.c_str(), 1);
    Serial.printf("MQTT verbunden mit %s (%s).\n", MQTT_HOST, ip.toString().c_str());
  } else {
    // 4/5 = Benutzer oder Passwort falsch / nicht berechtigt
    Serial.printf("MQTT-Verbindung fehlgeschlagen (Status %d).\n", mqtt.state());
  }
}

}  // namespace

void begin(MessageHandler h) {
  handler = h;
  responseTopic = String("sht/terminal/") + MQTT_USER + "/rfid/response";

  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  mqtt.setCallback(onMessage);
  mqtt.setBufferSize(512);
  mqtt.setKeepAlive(15);
}

void loop() {
  bool wifiUp = WiFi.status() == WL_CONNECTED;
  if (wifiUp != wasWifiConnected) {
    wasWifiConnected = wifiUp;
    if (wifiUp) {
      Serial.printf("WLAN verbunden, IP %s.\n", WiFi.localIP().toString().c_str());
    } else {
      Serial.println("WLAN getrennt.");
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
    Serial.printf("WLAN:     nicht verbunden (%s)\n", WIFI_SSID);
  }
  Serial.printf("MQTT:     %s, Broker %s:%d\n", mqtt.connected() ? "verbunden" : "getrennt",
                MQTT_HOST, MQTT_PORT);
  Serial.printf("Terminal: %s\n", MQTT_USER);
}

}  // namespace net
