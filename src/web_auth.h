/**
 * @file src/web_auth.h
 * @brief Declarations for cookie based Web UI sessions and login rate limiting.
 */
#pragma once

// standard includes
#include <chrono>
#include <cstddef>
#include <filesystem>
#include <map>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>

namespace web_auth {
  /**
   * @brief Clock used for session expiry. A wall clock is used so persisted sessions survive restarts.
   */
  using clock_t = std::chrono::system_clock;

  constexpr std::string_view SESSION_COOKIE_NAME = "aurora_session";  ///< Name of the session cookie.
  constexpr auto SESSION_LIFETIME = std::chrono::hours(24);  ///< Lifetime of a session without "remember me".
  constexpr auto REMEMBER_LIFETIME = std::chrono::hours(24 * 30);  ///< Lifetime of a remembered session.
  constexpr std::size_t MAX_SESSIONS = 64;  ///< Maximum number of concurrent sessions kept by the store.
  constexpr int MAX_FAILED_LOGINS = 5;  ///< Failed logins allowed per address inside the window.
  constexpr auto FAILED_LOGIN_WINDOW = std::chrono::minutes(15);  ///< Window and lockout duration for failed logins.

  /**
   * @brief Compare two strings in time that does not depend on where they differ.
   *
   * @param a First string.
   * @param b Second string.
   * @return True if both strings are equal.
   */
  bool constant_time_equals(std::string_view a, std::string_view b);

  /**
   * @brief Find a cookie value in a `Cookie` request header.
   *
   * @param cookie_header Value of the `Cookie` header.
   * @param name Name of the cookie to look for.
   * @return The cookie value, or an empty optional if it is not present.
   */
  std::optional<std::string> get_cookie(std::string_view cookie_header, std::string_view name);

  /**
   * @brief Build a `Set-Cookie` header value for a new session.
   *
   * @param token Raw session token.
   * @param persistent True to keep the cookie after the browser closes ("remember me").
   * @return The header value.
   */
  std::string build_session_cookie(std::string_view token, bool persistent);

  /**
   * @brief Build a `Set-Cookie` header value that removes the session cookie.
   *
   * @return The header value.
   */
  std::string build_clear_cookie();

  /**
   * @brief A single logged in Web UI session.
   */
  struct session_t {
    std::string username;  ///< User the session belongs to.
    clock_t::time_point expires;  ///< Point in time after which the session is no longer valid.
    bool persistent = false;  ///< True if the user asked to stay logged in.
  };

  /**
   * @brief Thread safe store of Web UI sessions.
   *
   * Only SHA-256 hashes of the tokens are kept in memory and on disk, so a leaked session file
   * cannot be used to log in.
   */
  class session_store_t {
  public:
    /**
     * @brief Set the file sessions are persisted to and load any sessions stored in it.
     *
     * @param file Path of the session file. An empty path disables persistence.
     * @param now Current time, used to drop expired sessions while loading.
     */
    void set_file(const std::filesystem::path &file, clock_t::time_point now = clock_t::now());

    /**
     * @brief Create a new session.
     *
     * @param username User the session belongs to.
     * @param persistent True to create a long lived "remember me" session.
     * @param now Current time.
     * @return The raw session token to hand to the client.
     */
    std::string create(const std::string &username, bool persistent, clock_t::time_point now = clock_t::now());

    /**
     * @brief Look up a session by its raw token.
     *
     * @param token Raw session token sent by the client.
     * @param now Current time.
     * @return The session, or an empty optional if the token is unknown or expired.
     */
    std::optional<session_t> validate(std::string_view token, clock_t::time_point now = clock_t::now());

    /**
     * @brief End a single session.
     *
     * @param token Raw session token.
     */
    void revoke(std::string_view token);

    /**
     * @brief End every session, e.g. after the credentials changed.
     */
    void revoke_all();

    /**
     * @brief Count the stored sessions.
     *
     * @return Number of stored sessions, including expired ones not yet cleaned up.
     */
    std::size_t size();

  private:
    void erase_expired(clock_t::time_point now);
    void save();

    std::mutex mutex;  ///< Protects all members below.
    std::map<std::string, session_t, std::less<>> sessions;  ///< Sessions by token hash.
    std::filesystem::path file;  ///< Persistence file, empty if disabled.
  };

  /**
   * @brief Thread safe limiter for failed login attempts per client address.
   */
  class login_limiter_t {
  public:
    /**
     * @brief Check if an address is currently locked out.
     *
     * @param key Client address.
     * @param now Current time.
     * @return Seconds until the next attempt is allowed, or an empty optional if not locked out.
     */
    std::optional<std::chrono::seconds> retry_after(const std::string &key, clock_t::time_point now = clock_t::now());

    /**
     * @brief Record a failed login.
     *
     * @param key Client address.
     * @param now Current time.
     */
    void record_failure(const std::string &key, clock_t::time_point now = clock_t::now());

    /**
     * @brief Forget failed logins after a successful one.
     *
     * @param key Client address.
     */
    void record_success(const std::string &key);

    /**
     * @brief Forget all failed logins.
     */
    void reset();

  private:
    /**
     * @brief Failed attempts of one address.
     */
    struct entry_t {
      int failures = 0;  ///< Failed attempts inside the current window.
      clock_t::time_point last_failure;  ///< Time of the most recent failure.
    };

    std::mutex mutex;  ///< Protects entries.
    std::map<std::string, entry_t, std::less<>> entries;  ///< Failed attempts by address.
  };

  /**
   * @brief Global session store used by the Web UI.
   *
   * @return The session store.
   */
  session_store_t &sessions();

  /**
   * @brief Global login limiter used by the Web UI.
   *
   * @return The login limiter.
   */
  login_limiter_t &login_limiter();
}  // namespace web_auth
