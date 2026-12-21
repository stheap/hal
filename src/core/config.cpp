/**
 * @file core/config.cpp
 * @brief Settings and login token in ~/.hal/config.json.
 */
#include "common.hpp"
#include "core/config.hpp"
#include <sys/stat.h>

namespace hal {

fs::path configDir() {
    if (const char* o = getenv("HAL_HOME")) return o;
    const char* h = getenv("HOME");
    return fs::path(h ? h : ".") / ".hal";
}

// config.json is read many times per command (token, nicknames, last deck): parse it once and only
// again when the file changed on disk (another hal process, or our own write below).
static std::mutex g_cfgMu;
static json g_cfg = json::object();
static bool g_cfgLoaded = false;
static long long g_cfgStamp = -1;

static long long cfgStamp(const fs::path& p) {
    struct stat st;
    if (stat(p.c_str(), &st) != 0) return 0;
    return (long long)st.st_mtim.tv_sec * 1000000000LL + st.st_mtim.tv_nsec + st.st_size;
}

json readConfig() {
    fs::path p = configDir() / "config.json";
    std::lock_guard<std::mutex> lk(g_cfgMu);
    long long stamp = cfgStamp(p);
    if (g_cfgLoaded && stamp == g_cfgStamp) return g_cfg;
    g_cfg = json::object();
    try {
        std::ifstream f(p);
        if (f) { json j = json::parse(f); if (j.is_object()) g_cfg = std::move(j); }
    } catch (...) {}
    g_cfgLoaded = true;
    g_cfgStamp = stamp;
    return g_cfg;
}

// write to a temp file and rename it over config.json, so a crash never leaves half a file
void writeConfig(const json& c) {
    fs::create_directories(configDir());
    fs::path p = configDir() / "config.json", tmp = configDir() / "config.json.tmp";
    {
        std::ofstream f(tmp, std::ios::binary | std::ios::trunc);
        if (!f) throw std::runtime_error("can't write " + p.string());
        f << c.dump();
    }
    fs::permissions(tmp, fs::perms::owner_read | fs::perms::owner_write, fs::perm_options::replace);
    fs::rename(tmp, p);
    std::lock_guard<std::mutex> lk(g_cfgMu);
    g_cfg = c;
    g_cfgLoaded = true;
    g_cfgStamp = cfgStamp(p);
}

std::string getToken() {
    json c = readConfig();
    return (c.contains("token") && c["token"].is_string())
               ? c["token"].get<std::string>() : "";
}

void setToken(const std::string& t) {
    json c = readConfig();
    c["token"] = t;
    writeConfig(c);
}

void setConfigKey(const std::string& k, const std::string& v) {
    try {
        json c = readConfig();
        if (c.contains(k) && c[k].is_string() && c[k].get<std::string>() == v) return;  // nothing to write
        c[k] = v;
        writeConfig(c);
    } catch (...) {}
}

}  // namespace hal
