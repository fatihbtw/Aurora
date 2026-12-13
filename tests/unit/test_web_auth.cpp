/**
 * @file tests/unit/test_web_auth.cpp
 * @brief Test src/web_auth.cpp
 */

// test includes
#include "../tests_common.h"

// standard includes
#include <chrono>
#include <filesystem>
#include <fstream>
#include <string>

// local includes
#include <src/web_auth.h>

using namespace std::literals;

namespace {
  /**
   * @brief Fixed point in time used as "now" by the tests.
   */
  const web_auth::clock_t::time_point test_now = web_auth::clock_t::time_point(std::chrono::seconds(1'800'000'000));

  /**
   * @brief Create a unique temporary path for a session file.
   *
   * @param name Base name of the file.
   * @return The path, with any previous file removed.
   */
  std::filesystem::path temp_session_file(const std::string &name) {
    auto path = std::filesystem::temp_directory_path() / name;  // NOSONAR(cpp:S5443): safe for tests
    std::filesystem::remove(path);
    return path;
  }
}  // namespace

TEST(WebAuthConstantTimeEqualsTest, ComparesContentAndLength) {
  EXPECT_TRUE(web_auth::constant_time_equals("", ""));
  EXPECT_TRUE(web_auth::constant_time_equals("secret", "secret"));
  EXPECT_FALSE(web_auth::constant_time_equals("secret", "secreT"));
  EXPECT_FALSE(web_auth::constant_time_equals("secret", "secret2"));
  EXPECT_FALSE(web_auth::constant_time_equals("", "a"));
}

TEST(WebAuthGetCookieTest, FindsNamedCookieAmongOthers) {
  EXPECT_EQ(web_auth::get_cookie("aurora_session=abc", "aurora_session"), "abc");
  EXPECT_EQ(web_auth::get_cookie("theme=dark; aurora_session=abc ; lang=de", "aurora_session"), "abc");
  EXPECT_EQ(web_auth::get_cookie("x_aurora_session=evil; aurora_session=good", "aurora_session"), "good");
  EXPECT_EQ(web_auth::get_cookie("aurora_session=", "aurora_session"), "");
}

TEST(WebAuthGetCookieTest, ReturnsEmptyOptionalWhenMissingOrMalformed) {
  EXPECT_FALSE(web_auth::get_cookie("", "aurora_session").has_value());
  EXPECT_FALSE(web_auth::get_cookie("theme=dark", "aurora_session").has_value());
  EXPECT_FALSE(web_auth::get_cookie("aurora_session; ;", "aurora_session").has_value());
}

TEST(WebAuthCookieTest, SessionCookieIsHardenedAndOnlyPersistentWhenRemembered) {
  const auto session_cookie = web_auth::build_session_cookie("tok", false);
  EXPECT_EQ(session_cookie, "aurora_session=tok; Path=/; HttpOnly; Secure; SameSite=Strict");

  const auto remembered_cookie = web_auth::build_session_cookie("tok", true);
  EXPECT_EQ(remembered_cookie, "aurora_session=tok; Path=/; HttpOnly; Secure; SameSite=Strict; Max-Age=2592000");

  EXPECT_EQ(web_auth::build_clear_cookie(), "aurora_session=; Path=/; HttpOnly; Secure; SameSite=Strict; Max-Age=0");
}

TEST(WebAuthSessionStoreTest, CreatedSessionValidatesUntilItExpires) {
  web_auth::session_store_t store;
  const auto token = store.create("admin", false, test_now);

  EXPECT_EQ(token.size(), 64);
  const auto session = store.validate(token, test_now + 1h);
  ASSERT_TRUE(session.has_value());
  EXPECT_EQ(session->username, "admin");
  EXPECT_FALSE(session->persistent);

  EXPECT_FALSE(store.validate(token, test_now + web_auth::SESSION_LIFETIME).has_value());
  EXPECT_EQ(store.size(), 0);
}

TEST(WebAuthSessionStoreTest, RememberedSessionLivesLonger) {
  web_auth::session_store_t store;
  const auto token = store.create("admin", true, test_now);

  const auto session = store.validate(token, test_now + 7 * 24h);
  ASSERT_TRUE(session.has_value());
  EXPECT_TRUE(session->persistent);
  EXPECT_FALSE(store.validate(token, test_now + web_auth::REMEMBER_LIFETIME).has_value());
}

TEST(WebAuthSessionStoreTest, RejectsUnknownAndEmptyTokens) {
  web_auth::session_store_t store;
  store.create("admin", false, test_now);

  EXPECT_FALSE(store.validate("", test_now).has_value());
  EXPECT_FALSE(store.validate("not-a-token", test_now).has_value());
}

TEST(WebAuthSessionStoreTest, RevokeEndsOneSessionAndRevokeAllEndsEverySession) {
  web_auth::session_store_t store;
  const auto first = store.create("admin", false, test_now);
  const auto second = store.create("admin", true, test_now);

  store.revoke(first);
  store.revoke("unknown");
  EXPECT_FALSE(store.validate(first, test_now).has_value());
  EXPECT_TRUE(store.validate(second, test_now).has_value());

  store.revoke_all();
  EXPECT_FALSE(store.validate(second, test_now).has_value());
  EXPECT_EQ(store.size(), 0);
}

TEST(WebAuthSessionStoreTest, DropsSessionClosestToExpiryWhenFull) {
  web_auth::session_store_t store;
  const auto oldest = store.create("admin", false, test_now);
  for (std::size_t i = 1; i < web_auth::MAX_SESSIONS; ++i) {
    store.create("admin", false, test_now + 1s);
  }
  EXPECT_EQ(store.size(), web_auth::MAX_SESSIONS);

  const auto newest = store.create("admin", false, test_now + 2s);
  EXPECT_EQ(store.size(), web_auth::MAX_SESSIONS);
  EXPECT_FALSE(store.validate(oldest, test_now + 2s).has_value());
  EXPECT_TRUE(store.validate(newest, test_now + 2s).has_value());
}

TEST(WebAuthSessionStoreTest, PersistsSessionsWithoutRawTokens) {
  const auto file = temp_session_file("aurora_test_sessions.json");
  std::string token;
  {
    web_auth::session_store_t store;
    store.set_file(file, test_now);
    token = store.create("admin", true, test_now);
  }

  std::string contents;
  {
    // Close the file before it is removed; Windows cannot delete files that are still open.
    std::ifstream in(file);
    contents.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
  }
  EXPECT_EQ(contents.find(token), std::string::npos);
  EXPECT_NE(contents.find("admin"), std::string::npos);

  web_auth::session_store_t reloaded;
  reloaded.set_file(file, test_now + 1h);
  const auto session = reloaded.validate(token, test_now + 1h);
  ASSERT_TRUE(session.has_value());
  EXPECT_EQ(session->username, "admin");
  EXPECT_TRUE(session->persistent);

  reloaded.set_file(file, test_now + web_auth::REMEMBER_LIFETIME);
  EXPECT_EQ(reloaded.size(), 0);
  std::filesystem::remove(file);
}

TEST(WebAuthSessionStoreTest, IgnoresMissingAndCorruptSessionFiles) {
  const auto file = temp_session_file("aurora_test_sessions_corrupt.json");
  web_auth::session_store_t store;

  store.set_file(file, test_now);
  EXPECT_EQ(store.size(), 0);

  {
    std::ofstream out(file);
    out << R"({"sessions":[{"hash":"abc"}]})";
  }
  store.set_file(file, test_now);
  EXPECT_EQ(store.size(), 0);

  store.set_file({}, test_now);
  store.create("admin", false, test_now);
  EXPECT_EQ(store.size(), 1);
  std::filesystem::remove(file);
}

TEST(WebAuthSessionStoreTest, ExpiredSessionIsRemovedFromPersistedFile) {
  const auto file = temp_session_file("aurora_test_sessions_expire.json");
  web_auth::session_store_t store;
  store.set_file(file, test_now);
  const auto token = store.create("admin", false, test_now);

  EXPECT_FALSE(store.validate(token, test_now + web_auth::SESSION_LIFETIME).has_value());

  web_auth::session_store_t reloaded;
  reloaded.set_file(file, test_now);
  EXPECT_EQ(reloaded.size(), 0);
  std::filesystem::remove(file);
}

TEST(WebAuthLoginLimiterTest, LocksOutAfterTooManyFailures) {
  web_auth::login_limiter_t limiter;
  for (int i = 0; i < web_auth::MAX_FAILED_LOGINS - 1; ++i) {
    limiter.record_failure("10.0.0.1", test_now);
  }
  EXPECT_FALSE(limiter.retry_after("10.0.0.1", test_now).has_value());

  limiter.record_failure("10.0.0.1", test_now);
  const auto retry = limiter.retry_after("10.0.0.1", test_now + 1min);
  ASSERT_TRUE(retry.has_value());
  EXPECT_EQ(*retry, std::chrono::duration_cast<std::chrono::seconds>(web_auth::FAILED_LOGIN_WINDOW - 1min));

  EXPECT_FALSE(limiter.retry_after("10.0.0.2", test_now).has_value());
  EXPECT_FALSE(limiter.retry_after("10.0.0.1", test_now + web_auth::FAILED_LOGIN_WINDOW).has_value());
}

TEST(WebAuthLoginLimiterTest, SuccessAndResetClearFailures) {
  web_auth::login_limiter_t limiter;
  for (int i = 0; i < web_auth::MAX_FAILED_LOGINS; ++i) {
    limiter.record_failure("10.0.0.1", test_now);
    limiter.record_failure("10.0.0.2", test_now);
  }

  limiter.record_success("10.0.0.1");
  EXPECT_FALSE(limiter.retry_after("10.0.0.1", test_now).has_value());
  EXPECT_TRUE(limiter.retry_after("10.0.0.2", test_now).has_value());

  limiter.reset();
  EXPECT_FALSE(limiter.retry_after("10.0.0.2", test_now).has_value());
}

TEST(WebAuthLoginLimiterTest, OldFailuresStartANewWindow) {
  web_auth::login_limiter_t limiter;
  for (int i = 0; i < web_auth::MAX_FAILED_LOGINS - 1; ++i) {
    limiter.record_failure("10.0.0.1", test_now);
  }

  limiter.record_failure("10.0.0.1", test_now + web_auth::FAILED_LOGIN_WINDOW);
  EXPECT_FALSE(limiter.retry_after("10.0.0.1", test_now + web_auth::FAILED_LOGIN_WINDOW).has_value());
}

TEST(WebAuthGlobalsTest, ReturnSameInstances) {
  EXPECT_EQ(&web_auth::sessions(), &web_auth::sessions());
  EXPECT_EQ(&web_auth::login_limiter(), &web_auth::login_limiter());
}
