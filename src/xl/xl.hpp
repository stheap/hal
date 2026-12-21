#pragma once
/**
 * @file xl.hpp
 * @brief XLoader (XL): hal's own loader for Castle's public web player core.
 *
 * XLoader never bundles anything. It fetches the player core from Castle's public CDN like a browser
 * would, caches it under <configDir>/engine, keeps it current, falls back to the cache offline, and
 * serves it to the editor's Test button. Everything lives in src/xl and builds as the xloader library.
 */
#include "common.hpp"

namespace hal::xl {

/// XLoader's own version, shown by plain `hal`.
inline constexpr const char* VERSION = "0.1.0";

/// What a cache check or refresh found for one build ("main" = threaded, "nothread").
struct State {
    std::string variant;
    std::string tag;                  ///< cached version id, "" when nothing is cached
    bool online = true;               ///< false when the CDN could not be reached
    bool updated = false;             ///< true when a newer build was just downloaded
    bool checked = false;             ///< true when the CDN was actually asked
    std::vector<std::string> gated;   ///< files the CDN refused (HTTP 401/403)
    std::string note;                 ///< one line for the user
};

/// Where builds are cached: <configDir>/engine.
fs::path root();
/// The cached build for a variant, without touching the network.
State cached(const std::string& variant);
/// Asks the CDN whether a newer build exists and downloads it; falls back to the cache when offline.
State refresh(const std::string& variant, bool force);
/// manifest.json of the cached build, null when nothing is cached.
json manifest(const std::string& variant);
/// Serves /engine, /engine/<variant>/<file> and /player/<variant>/<file> from the cache.
/// Returns false when the path is not ours.
bool route(const std::string& method, const std::string& path, int& status, std::string& ctype,
           std::string& body, std::string& extraHeaders);
/// Starts a throttled background refresh (skipped when HAL_NO_XL or HAL_NO_ENGINE is set).
void backgroundSync();
/// Appends to (or, with reset, restarts) the Test page's play log at <root>/play.log. Capped in size.
void appendLog(const std::string& text, bool reset);
/// The whole play log.
std::string readLog();
/// hal xl [status|update|path]  (alias: hal engine).
int cmd(const std::vector<std::string>& args);

}  // namespace hal::xl
