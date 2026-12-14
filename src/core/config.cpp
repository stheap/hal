/**
 * @file core/config.cpp
 * @brief Settings and login token in ~/.hal/config.json.
 */
#include "common.hpp"
#include "core/config.hpp"

namespace hal {

fs::path configDir() {
    if (const char* o = getenv("HAL_HOME")) return o;
    const char* h = getenv("HOME");
    return fs::path(h ? h : ".") / ".hal";
}

json readConfig() {
    try {
        std::ifstream f(configDir() / "config.json");
        if (f) { json j = json::parse(f); if (j.is_object()) return j; }
    } catch (...) {}
    return json::object();
}

std::string getToken() {
    json c = readConfig();
    return (c.contains("token") && c["token"].is_string())
               ? c["token"].get<std::string>() : "";
}

void setToken(const std::string& t) {
    json c = readConfig();
    c["token"] = t;
    fs::create_directories(configDir());
    fs::path p = configDir() / "config.json";
    { std::ofstream f(p); f << c.dump(); }
    fs::permissions(p, fs::perms::owner_read | fs::perms::owner_write,
                    fs::perm_options::replace);
}

void setConfigKey(const std::string& k, const std::string& v) {
    try {
        json c = readConfig();
        c[k] = v;
        fs::create_directories(configDir());
        fs::path p = configDir() / "config.json";
        { std::ofstream f(p); f << c.dump(); }
        fs::permissions(p, fs::perms::owner_read | fs::perms::owner_write, fs::perm_options::replace);
    } catch (...) {}
}

}  // namespace hal
