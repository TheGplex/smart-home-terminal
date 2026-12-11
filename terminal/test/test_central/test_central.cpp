#include <stdio.h>
#include <string.h>
#include <unity.h>

#include "central.h"

using namespace central;

// Records what the client publishes, like a broker would.
class FakeTransport : public Transport {
 public:
  bool up = true;
  bool publishOk = true;
  int published = 0;
  char lastTopic[96] = "";
  char lastPayload[128] = "";

  bool connected() override { return up; }
  bool publish(const char* topic, const char* payload) override {
    if (!publishOk) return false;
    published++;
    snprintf(lastTopic, sizeof(lastTopic), "%s", topic);
    snprintf(lastPayload, sizeof(lastPayload), "%s", payload);
    return true;
  }
  const char* terminalId() override { return "terminal1"; }
};

static FakeTransport transport;
static Client* client = nullptr;

static int cardEvents;
static CardOutcome lastOutcome;
static char lastName[32];
static int logoutEvents;
static LogoutEvent lastLogout;
static char lastLogoutReason[48];
static int presenceEvents;

static void onCard(const CardEvent& e) {
  cardEvents++;
  lastOutcome = e.outcome;
  snprintf(lastName, sizeof(lastName), "%s", e.name ? e.name : "");
}
static void onLogout(const LogoutEvent& e) {
  logoutEvents++;
  lastLogout = e;
  snprintf(lastLogoutReason, sizeof(lastLogoutReason), "%s", e.reason ? e.reason : "");
}
static void onPresence(const protocol::PresenceList&) { presenceEvents++; }

static void deliver(const char* topic, const char* json) {
  client->handleMessage(topic, reinterpret_cast<const uint8_t*>(json), strlen(json));
}

// Request number from the last published payload.
static unsigned lastReq() {
  unsigned req = 0;
  sscanf(strstr(transport.lastPayload, "\"req\":") + 6, "%u", &req);
  return req;
}

void setUp() {
  transport = FakeTransport();
  delete client;
  client = new Client(transport);
  client->onCard(onCard);
  client->onLogout(onLogout);
  client->onPresence(onPresence);
  cardEvents = logoutEvents = presenceEvents = 0;
  lastName[0] = 0;
  lastLogoutReason[0] = 0;
}
void tearDown() {}

void test_card_login() {
  TEST_ASSERT_TRUE(client->checkCard("04A1B2C3", 1000));
  TEST_ASSERT_EQUAL_STRING("sht/terminal/terminal1/rfid/request", transport.lastTopic);
  TEST_ASSERT_TRUE(client->cardPending());
  TEST_ASSERT_EQUAL_INT(0, cardEvents);

  char m[128];
  snprintf(m, sizeof(m), R"({"req":%u,"result":"granted","name":"Gabriel B.","session":"login"})", lastReq());
  deliver("sht/terminal/terminal1/rfid/response", m);
  TEST_ASSERT_EQUAL_INT(1, cardEvents);
  TEST_ASSERT_TRUE(lastOutcome == CardOutcome::LoggedIn);
  TEST_ASSERT_EQUAL_STRING("Gabriel B.", lastName);
  TEST_ASSERT_FALSE(client->cardPending());
}

void test_card_logout_and_denied() {
  char m[128];
  client->checkCard("04A1B2C3", 0);
  snprintf(m, sizeof(m), R"({"req":%u,"result":"granted","name":"Gabriel B.","session":"logout"})", lastReq());
  deliver("sht/terminal/terminal1/rfid/response", m);
  TEST_ASSERT_TRUE(lastOutcome == CardOutcome::LoggedOut);

  client->checkCard("DEADBEEF", 0);
  snprintf(m, sizeof(m), R"({"req":%u,"result":"denied","reason":"unknown_card"})", lastReq());
  deliver("sht/terminal/terminal1/rfid/response", m);
  TEST_ASSERT_TRUE(lastOutcome == CardOutcome::Denied);
}

void test_second_card_ignored_while_pending() {
  TEST_ASSERT_TRUE(client->checkCard("04A1B2C3", 0));
  TEST_ASSERT_FALSE(client->checkCard("DEADBEEF", 10));
  TEST_ASSERT_EQUAL_INT(1, transport.published);
}

void test_wrong_or_late_answers_ignored() {
  client->checkCard("04A1B2C3", 0);
  unsigned req = lastReq();
  char m[128];
  snprintf(m, sizeof(m), R"({"req":%u,"result":"granted","name":"X"})", req + 1);
  deliver("sht/terminal/terminal1/rfid/response", m);
  // answer addressed to another terminal
  snprintf(m, sizeof(m), R"({"req":%u,"result":"granted","name":"X"})", req);
  deliver("sht/terminal/terminal2/rfid/response", m);
  TEST_ASSERT_EQUAL_INT(0, cardEvents);

  client->poll(Client::TIMEOUT_MS);
  TEST_ASSERT_EQUAL_INT(1, cardEvents);
  TEST_ASSERT_TRUE(lastOutcome == CardOutcome::Timeout);

  // the real answer arrives after the timeout: ignored
  deliver("sht/terminal/terminal1/rfid/response", m);
  TEST_ASSERT_EQUAL_INT(1, cardEvents);
}

void test_timeout_not_before_3s() {
  client->checkCard("04A1B2C3", 5000);
  client->poll(5000 + Client::TIMEOUT_MS - 1);
  TEST_ASSERT_EQUAL_INT(0, cardEvents);
  client->poll(5000 + Client::TIMEOUT_MS);
  TEST_ASSERT_TRUE(lastOutcome == CardOutcome::Timeout);
}

void test_timeout_across_millis_overflow() {
  client->checkCard("04A1B2C3", 0xFFFFFF00u);
  client->poll(0x00000100u);  // 512 ms later
  TEST_ASSERT_EQUAL_INT(0, cardEvents);
  client->poll(0xFFFFFF00u + Client::TIMEOUT_MS);
  TEST_ASSERT_EQUAL_INT(1, cardEvents);
}

void test_offline() {
  transport.up = false;
  TEST_ASSERT_TRUE(client->checkCard("04A1B2C3", 0));
  TEST_ASSERT_TRUE(lastOutcome == CardOutcome::Offline);
  TEST_ASSERT_EQUAL_INT(0, transport.published);
  TEST_ASSERT_FALSE(client->cardPending());

  transport.up = true;
  transport.publishOk = false;
  client->checkCard("04A1B2C3", 0);
  TEST_ASSERT_EQUAL_INT(2, cardEvents);
  TEST_ASSERT_TRUE(lastOutcome == CardOutcome::Offline);
  TEST_ASSERT_FALSE(client->cardPending());
}

void test_logout() {
  TEST_ASSERT_TRUE(client->logout(3, 0));
  TEST_ASSERT_EQUAL_STRING("sht/terminal/terminal1/session/request", transport.lastTopic);
  TEST_ASSERT_NOT_NULL(strstr(transport.lastPayload, "\"employee\":3"));
  char m[96];
  snprintf(m, sizeof(m), R"({"req":%u,"result":"ok"})", lastReq());
  deliver("sht/terminal/terminal1/session/response", m);
  TEST_ASSERT_EQUAL_INT(1, logoutEvents);
  TEST_ASSERT_TRUE(lastLogout.ok);
  TEST_ASSERT_EQUAL_INT(3, lastLogout.employeeId);

  client->logout(4, 0);
  snprintf(m, sizeof(m), R"({"req":%u,"result":"error","reason":"not_logged_in_here"})", lastReq());
  deliver("sht/terminal/terminal1/session/response", m);
  TEST_ASSERT_FALSE(lastLogout.ok);
  TEST_ASSERT_EQUAL_INT(4, lastLogout.employeeId);
  TEST_ASSERT_EQUAL_STRING("not_logged_in_here", lastLogoutReason);
}

void test_logout_timeout_and_offline() {
  client->logout(3, 0);
  TEST_ASSERT_FALSE(client->logout(5, 0));  // one logout at a time
  client->poll(Client::TIMEOUT_MS);
  TEST_ASSERT_FALSE(lastLogout.ok);
  TEST_ASSERT_EQUAL_STRING("no response from the Pi", lastLogoutReason);

  transport.up = false;
  client->logout(3, 0);
  TEST_ASSERT_EQUAL_INT(2, logoutEvents);
  TEST_ASSERT_EQUAL_STRING("no connection to the Pi", lastLogoutReason);
}

void test_card_and_logout_independent() {
  client->checkCard("04A1B2C3", 0);
  unsigned cardReq = lastReq();
  client->logout(3, 0);
  unsigned logoutReq = lastReq();
  TEST_ASSERT_TRUE(cardReq != logoutReq);
  char m[128];
  snprintf(m, sizeof(m), R"({"req":%u,"result":"ok"})", logoutReq);
  deliver("sht/terminal/terminal1/session/response", m);
  TEST_ASSERT_EQUAL_INT(1, logoutEvents);
  TEST_ASSERT_TRUE(client->cardPending());
}

void test_presence() {
  TEST_ASSERT_FALSE(client->hasPresence());
  deliver("sht/presence",
          R"({"people":[{"id":1,"name":"Gabriel B.","online":true,"terminal":"terminal1","place":"Entrance"}]})");
  TEST_ASSERT_EQUAL_INT(1, presenceEvents);
  TEST_ASSERT_TRUE(client->hasPresence());
  TEST_ASSERT_EQUAL_size_t(1, client->presence().count);
  deliver("sht/presence", "not json");
  TEST_ASSERT_EQUAL_INT(1, presenceEvents);
  TEST_ASSERT_EQUAL_size_t(1, client->presence().count);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_card_login);
  RUN_TEST(test_card_logout_and_denied);
  RUN_TEST(test_second_card_ignored_while_pending);
  RUN_TEST(test_wrong_or_late_answers_ignored);
  RUN_TEST(test_timeout_not_before_3s);
  RUN_TEST(test_timeout_across_millis_overflow);
  RUN_TEST(test_offline);
  RUN_TEST(test_logout);
  RUN_TEST(test_logout_timeout_and_offline);
  RUN_TEST(test_card_and_logout_independent);
  RUN_TEST(test_presence);
  return UNITY_END();
}
