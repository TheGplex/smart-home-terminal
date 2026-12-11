#include <string.h>
#include <unity.h>

#include "central.h"
#include "demo_server.h"

// The demo server and the central client together: the same path the
// terminal takes in the Wokwi simulator.
static demo::Server* server = nullptr;
static central::Client* client = nullptr;
static central::CardOutcome lastOutcome;
static bool lastLogoutOk;
static int presenceEvents;

static void onMessage(const char* topic, const uint8_t* payload, size_t len) {
  client->handleMessage(topic, payload, len);
}
static void onCard(const central::CardEvent& e) { lastOutcome = e.outcome; }
static void onLogout(const central::LogoutEvent& e) { lastLogoutOk = e.ok; }
static void onPresence(const protocol::PresenceList&) { presenceEvents++; }

static const protocol::Person* person(int id) {
  const protocol::PresenceList& l = client->presence();
  for (size_t i = 0; i < l.count; i++) {
    if (l.people[i].id == id) return &l.people[i];
  }
  return nullptr;
}

void setUp() {
  delete client;
  delete server;
  server = new demo::Server("terminal1", "Entrance");
  client = new central::Client(*server);
  server->setHandler(onMessage);
  client->onCard(onCard);
  client->onLogout(onLogout);
  client->onPresence(onPresence);
  presenceEvents = 0;
  server->publishPresence();
  server->loop();
}
void tearDown() {}

void test_initial_presence() {
  TEST_ASSERT_EQUAL_INT(1, presenceEvents);
  TEST_ASSERT_EQUAL_size_t(4, client->presence().count);
  TEST_ASSERT_EQUAL_STRING("terminal1", person(1)->terminal);
  TEST_ASSERT_FALSE(person(3)->online);
}

void test_card_toggles_login() {
  client->checkCard(server->uidFor("mia"), 0);
  server->loop();
  TEST_ASSERT_TRUE(lastOutcome == central::CardOutcome::LoggedIn);
  TEST_ASSERT_EQUAL_STRING("Entrance", person(3)->place);

  client->checkCard(server->uidFor("Mia"), 0);
  server->loop();
  TEST_ASSERT_TRUE(lastOutcome == central::CardOutcome::LoggedOut);
  TEST_ASSERT_FALSE(person(3)->online);
}

void test_unknown_card_denied() {
  client->checkCard(demo::Server::UNKNOWN_UID, 0);
  server->loop();
  TEST_ASSERT_TRUE(lastOutcome == central::CardOutcome::Denied);
}

void test_logout_only_here() {
  client->logout(2, 0);  // Reinhard is at terminal2
  server->loop();
  TEST_ASSERT_FALSE(lastLogoutOk);
  client->logout(1, 0);  // Gabriel is here
  server->loop();
  TEST_ASSERT_TRUE(lastLogoutOk);
  TEST_ASSERT_FALSE(person(1)->online);
}

void test_elsewhere_and_offline() {
  TEST_ASSERT_TRUE(server->setElsewhere("mia", true));
  server->loop();
  TEST_ASSERT_EQUAL_STRING("terminal2", person(3)->terminal);
  TEST_ASSERT_FALSE(server->setElsewhere("nobody", true));

  server->setConnected(false);
  client->checkCard(server->uidFor("jonas"), 0);
  TEST_ASSERT_TRUE(lastOutcome == central::CardOutcome::Offline);
  server->setConnected(true);
  int before = presenceEvents;
  server->loop();
  TEST_ASSERT_EQUAL_INT(before + 1, presenceEvents);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_initial_presence);
  RUN_TEST(test_card_toggles_login);
  RUN_TEST(test_unknown_card_denied);
  RUN_TEST(test_logout_only_here);
  RUN_TEST(test_elsewhere_and_offline);
  return UNITY_END();
}
