/**
 * @file src/web_auth.cpp
 * @brief Definitions for cookie based Web UI sessions and login rate limiting.
 */
// standard includes
#include <algorithm>
#include <array>
#include <cstdint>
#include <format>
#include <fstream>
#include <stdexcept>
#include <system_error>

// lib includes
#include <nlohmann/json.hpp>
#include <openssl/crypto.h>
#include <openssl/evp.h>
#include <openssl/rand.h>

// local includes
#include "web_auth.h"

namespace web_auth {
  namespace {
    /**
     * @brief Encode bytes as lowercase hexadecimal.
     *
     * @param data Bytes to encode.
     * @param size Number of bytes.
     * @return The hexadecimal string.
     */
    std::string to_hex(const unsigned char *data, const std::size_t size) {
      constexpr std::string_view digits = "0123456789abcdef";
      std::string out;
      out.reserve(size * 2);
      for (std::size_t i = 0; i < size; ++i) {
        out.push_back(digits[data[i] >> 4]);
        out.push_back(digits[data[i] & 0x0F]);
      }
      return out;
    }

    /**
     * @brief Hash a session token so it can be stored without exposing the token itself.
     *
     * @param token Raw session token.
     * @return Hex encoded SHA-256 hash of the token.
     */
    std::string hash_token(const std::string_view token) {
      std::array<unsigned char, EVP_MAX_MD_SIZE> digest {};
      unsigned int length = 0;
      EVP_Digest(token.data(), token.size(), digest.data(), &length, EVP_sha256(), nullptr);
      return to_hex(digest.data(), length);
    }

    /**
     * @brief Generate a cryptographically secure random token.
     *
     * @return 64 hexadecimal characters (256 bits of randomness).
     */
    std::string random_token() {
      std::array<unsigned char, 32> bytes {};
      if (RAND_bytes(bytes.data(), static_cast<int>(bytes.size())) != 1) {
        throw std::runtime_error("RAND_bytes failed");
      }
      return to_hex(bytes.data(), bytes.size());
    }

    /**
     * @brief Trim spaces and tabs from both ends of a string view.
     *
     * @param value Value to trim.
     * @return The trimmed view.
     */
    std::string_view trim(std::string_view value) {
      while (!value.empty() && (value.front() == ' ' || value.front() == '\t')) {
        value.remove_prefix(1);
      }
      while (!value.empty() && (value.back() == ' ' || value.back() == '\t')) {
        value.remove_suffix(1);
      }
      return value;
    }
  }  // namespace

  bool constant_time_equals(const std::string_view a, const std::string_view b) {
    if (a.size() != b.size()) {
      return false;
    }
    return a.empty() || CRYPTO_memcmp(a.data(), b.data(), a.size()) == 0;
  }

  std::optional<std::string> get_cookie(std::string_view cookie_header, const std::string_view name) {
    while (!cookie_header.empty()) {
      const auto separator = cookie_header.find(';');
      const auto pair = trim(cookie_header.substr(0, separator));
      cookie_header = separator == std::string_view::npos ? std::string_view {} : cookie_header.substr(separator + 1);

      const auto equals = pair.find('=');
      if (equals == std::string_view::npos) {
        continue;
      }
      if (trim(pair.substr(0, equals)) == name) {
        return std::string {trim(pair.substr(equals + 1))};
      }
    }
    return std::nullopt;
  }

  std::string build_session_cookie(const std::string_view token, const bool persistent) {
    std::string cookie = std::format("{}={}; Path=/; HttpOnly; Secure; SameSite=Strict", SESSION_COOKIE_NAME, token);
    if (persistent) {
      cookie += std::format("; Max-Age={}", std::chrono::duration_cast<std::chrono::seconds>(REMEMBER_LIFETIME).count());
    }
    return cookie;
  }

  std::string build_clear_cookie() {
    return std::format("{}=; Path=/; HttpOnly; Secure; SameSite=Strict; Max-Age=0", SESSION_COOKIE_NAME);
  }

  void session_store_t::set_file(const std::filesystem::path &new_file, const clock_t::time_point now) {
    std::scoped_lock lock(mutex);
    file = new_file;
    sessions.clear();
    if (file.empty()) {
      return;
    }

    std::ifstream in(file);
    if (!in) {
      return;
    }

    try {
      const auto tree = nlohmann::json::parse(in);
      for (const auto &item : tree.value("sessions", nlohmann::json::array())) {
        session_t session;
        session.username = item.at("username").get<std::string>();
        session.expires = clock_t::time_point(std::chrono::seconds(item.at("expires").get<std::int64_t>()));
        session.persistent = item.value("persistent", false);
        sessions.emplace(item.at("hash").get<std::string>(), std::move(session));
      }
    } catch (const std::exception &) {
      // A corrupt session file only means everybody has to log in again.
      sessions.clear();
    }
    erase_expired(now);
  }

  std::string session_store_t::create(const std::string &username, const bool persistent, const clock_t::time_point now) {
    auto token = random_token();

    std::scoped_lock lock(mutex);
    erase_expired(now);
    while (sessions.size() >= MAX_SESSIONS) {
      const auto oldest = std::ranges::min_element(sessions, {}, [](const auto &entry) {
        return entry.second.expires;
      });
      sessions.erase(oldest);
    }

    sessions[hash_token(token)] = session_t {
      username,
      now + (persistent ? std::chrono::duration_cast<clock_t::duration>(REMEMBER_LIFETIME) : std::chrono::duration_cast<clock_t::duration>(SESSION_LIFETIME)),
      persistent
    };
    save();
    return token;
  }

  std::optional<session_t> session_store_t::validate(const std::string_view token, const clock_t::time_point now) {
    if (token.empty()) {
      return std::nullopt;
    }

    std::scoped_lock lock(mutex);
    const auto it = sessions.find(hash_token(token));
    if (it == sessions.end()) {
      return std::nullopt;
    }
    if (it->second.expires <= now) {
      sessions.erase(it);
      save();
      return std::nullopt;
    }
    return it->second;
  }

  void session_store_t::revoke(const std::string_view token) {
    std::scoped_lock lock(mutex);
    if (sessions.erase(hash_token(token)) > 0) {
      save();
    }
  }

  void session_store_t::revoke_all() {
    std::scoped_lock lock(mutex);
    sessions.clear();
    save();
  }

  std::size_t session_store_t::size() {
    std::scoped_lock lock(mutex);
    return sessions.size();
  }

  void session_store_t::erase_expired(const clock_t::time_point now) {
    std::erase_if(sessions, [now](const auto &entry) {
      return entry.second.expires <= now;
    });
  }

  void session_store_t::save() {
    if (file.empty()) {
      return;
    }

    nlohmann::json tree;
    tree["sessions"] = nlohmann::json::array();
    for (const auto &[hash, session] : sessions) {
      tree["sessions"].push_back({
        {"hash", hash},
        {"username", session.username},
        {"expires", std::chrono::duration_cast<std::chrono::seconds>(session.expires.time_since_epoch()).count()},
        {"persistent", session.persistent},
      });
    }

    // Write to a temporary file first so a crash never leaves a half written session file behind.
    auto temp = file;
    temp += ".tmp";
    {
      std::ofstream out(temp, std::ios::trunc);
      if (!out) {
        return;
      }
      out << tree.dump(2);
    }
    std::error_code ec;
    std::filesystem::permissions(temp, std::filesystem::perms::owner_read | std::filesystem::perms::owner_write, ec);
    std::filesystem::rename(temp, file, ec);
  }

  std::optional<std::chrono::seconds> login_limiter_t::retry_after(const std::string &key, const clock_t::time_point now) {
    std::scoped_lock lock(mutex);
    const auto it = entries.find(key);
    if (it == entries.end()) {
      return std::nullopt;
    }

    const auto unlock_at = it->second.last_failure + FAILED_LOGIN_WINDOW;
    if (now >= unlock_at) {
      entries.erase(it);
      return std::nullopt;
    }
    if (it->second.failures < MAX_FAILED_LOGINS) {
      return std::nullopt;
    }
    // Round up so clients never retry a second too early.
    return std::chrono::ceil<std::chrono::seconds>(unlock_at - now);
  }

  void login_limiter_t::record_failure(const std::string &key, const clock_t::time_point now) {
    std::scoped_lock lock(mutex);
    auto &entry = entries[key];
    if (entry.failures > 0 && now >= entry.last_failure + FAILED_LOGIN_WINDOW) {
      entry.failures = 0;
    }
    ++entry.failures;
    entry.last_failure = now;
  }

  void login_limiter_t::record_success(const std::string &key) {
    std::scoped_lock lock(mutex);
    entries.erase(key);
  }

  void login_limiter_t::reset() {
    std::scoped_lock lock(mutex);
    entries.clear();
  }

  session_store_t &sessions() {
    static session_store_t store;
    return store;
  }

  login_limiter_t &login_limiter() {
    static login_limiter_t limiter;
    return limiter;
  }
}  // namespace web_auth
