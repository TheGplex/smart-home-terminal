#include <stdio.h>
#include <string.h>
#include <unity.h>

#include "protocol.h"

using namespace protocol;

static const uint8_t* bytes(const char* s) { return reinterpret_cast<const uint8_t*>(s); }

void setUp() {}
void tearDown() {}

void test_classify() {
  TEST_ASSERT_TRUE(Topic::Presence == classify("sht/presence", "terminal1"));
  TEST_ASSERT_TRUE(Topic::CardResponse == classify("sht/terminal/terminal1/rfid/response", "terminal1"));
  TEST_ASSERT_TRUE(Topic::SessionResponse ==
                   classify("sht/terminal/terminal1/session/response", "terminal1"));
  // other terminal, ID that only starts the same, unknown kind
  TEST_ASSERT_TRUE(Topic::Unknown == classify("sht/terminal/terminal2/rfid/response", "terminal1"));
  TEST_ASSERT_TRUE(Topic::Unknown == classify("sht/terminal/terminal10/rfid/response", "terminal1"));
  TEST_ASSERT_TRUE(Topic::Unknown == classify("sht/terminal/terminal1/foo/response", "terminal1"));
}

void test_topics() {
  char t[TOPIC_LEN];
  requestTopic(t, sizeof(t), "terminal1", "rfid");
  TEST_ASSERT_EQUAL_STRING("sht/terminal/terminal1/rfid/request", t);
  responseFilter(t, sizeof(t), "terminal1");
  TEST_ASSERT_EQUAL_STRING("sht/terminal/terminal1/+/response", t);
}

void test_build_requests() {
  char p[PAYLOAD_LEN];
  TEST_ASSERT_TRUE(buildCardRequest(p, sizeof(p), 17, "04A1B2C3"));
  TEST_ASSERT_EQUAL_STRING("{\"req\":17,\"uid\":\"04A1B2C3\"}", p);
  TEST_ASSERT_TRUE(buildLogoutRequest(p, sizeof(p), 5, 3));
  TEST_ASSERT_EQUAL_STRING("{\"req\":5,\"action\":\"logout\",\"employee\":3}", p);
  char tiny[8];
  TEST_ASSERT_FALSE(buildCardRequest(tiny, sizeof(tiny), 17, "04A1B2C3"));
}

void test_parse_card_response() {
  CardResponse r;
  const char* m = R"({"req":17,"result":"granted","name":"Gabriel B.","role":"admin","session":"logout"})";
  TEST_ASSERT_TRUE(parseCardResponse(bytes(m), strlen(m), r));
  TEST_ASSERT_EQUAL_UINT32(17, r.req);
  TEST_ASSERT_TRUE(r.status == CardStatus::Granted);
  TEST_ASSERT_FALSE(r.login);
  TEST_ASSERT_EQUAL_STRING("Gabriel B.", r.name);
  TEST_ASSERT_EQUAL_STRING("admin", r.role);

  m = R"({"req":2,"result":"denied","reason":"unknown_card"})";
  TEST_ASSERT_TRUE(parseCardResponse(bytes(m), strlen(m), r));
  TEST_ASSERT_TRUE(r.status == CardStatus::Denied);
  TEST_ASSERT_EQUAL_STRING("unknown_card", r.reason);
  TEST_ASSERT_EQUAL_STRING("", r.name);

  m = R"({"req":3,"result":"whatever"})";
  TEST_ASSERT_TRUE(parseCardResponse(bytes(m), strlen(m), r));
  TEST_ASSERT_TRUE(r.status == CardStatus::Error);

  TEST_ASSERT_FALSE(parseCardResponse(bytes("{broken"), 7, r));
}

void test_parse_session_response() {
  SessionResponse r;
  const char* m = R"({"req":5,"result":"error","reason":"not_logged_in_here"})";
  TEST_ASSERT_TRUE(parseSessionResponse(bytes(m), strlen(m), r));
  TEST_ASSERT_EQUAL_UINT32(5, r.req);
  TEST_ASSERT_FALSE(r.ok);
  TEST_ASSERT_EQUAL_STRING("not_logged_in_here", r.reason);
}

void test_parse_presence() {
  PresenceList list;
  const char* m = R"({"people":[
    {"id":1,"name":"Gabriel B.","online":true,"terminal":"terminal1","place":"Entrance"},
    {"id":3,"name":"Mia K.","online":false}]})";
  TEST_ASSERT_TRUE(parsePresence(bytes(m), strlen(m), list));
  TEST_ASSERT_EQUAL_size_t(2, list.count);
  TEST_ASSERT_TRUE(list.people[0].online);
  TEST_ASSERT_EQUAL_STRING("terminal1", list.people[0].terminal);
  TEST_ASSERT_EQUAL_STRING("Entrance", list.people[0].place);
  TEST_ASSERT_EQUAL_INT(3, list.people[1].id);
  TEST_ASSERT_FALSE(list.people[1].online);
  TEST_ASSERT_EQUAL_STRING("", list.people[1].place);
}

void test_presence_is_capped() {
  static char m[8192];
  size_t n = snprintf(m, sizeof(m), "{\"people\":[");
  for (int i = 1; i <= 40; i++) {
    n += snprintf(m + n, sizeof(m) - n, "%s{\"id\":%d,\"name\":\"Person %d\",\"online\":false}",
                  i > 1 ? "," : "", i, i);
  }
  snprintf(m + n, sizeof(m) - n, "]}");
  static PresenceList list;
  TEST_ASSERT_TRUE(parsePresence(bytes(m), strlen(m), list));
  TEST_ASSERT_EQUAL_size_t(MAX_PEOPLE, list.count);
}

void test_long_names_are_truncated() {
  CardResponse r;
  const char* m = R"({"req":1,"result":"granted","name":"A very very very long name that does not fit"})";
  TEST_ASSERT_TRUE(parseCardResponse(bytes(m), strlen(m), r));
  TEST_ASSERT_EQUAL_size_t(NAME_LEN - 1, strlen(r.name));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_classify);
  RUN_TEST(test_topics);
  RUN_TEST(test_build_requests);
  RUN_TEST(test_parse_card_response);
  RUN_TEST(test_parse_session_response);
  RUN_TEST(test_parse_presence);
  RUN_TEST(test_presence_is_capped);
  RUN_TEST(test_long_names_are_truncated);
  return UNITY_END();
}
