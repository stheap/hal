#pragma once
#include "common.hpp"

namespace hal {

/// Where hal keeps its settings: $HAL_HOME, else ~/.hal.
fs::path configDir();
/// config.json as an object; empty if missing or broken.
json readConfig();
/// Replaces config.json (atomically) and refreshes the in-memory copy. Throws on failure.
void writeConfig(const json& c);
/// The saved Castle login token, "" when logged out.
std::string getToken();
/// Saves the token in a file only the owner can read.
void setToken(const std::string& t);
/// Sets one string in config.json. Failures are ignored.
void setConfigKey(const std::string& k, const std::string& v);

}  // namespace hal
