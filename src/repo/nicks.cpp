/**
 * @file repo/nicks.cpp
 * @brief Local nicknames for decks and cards.
 */
#include "common.hpp"
#include "core/config.hpp"
#include "core/util.hpp"
#include "repo/nicks.hpp"

namespace hal {

// Nicknames are local shortcuts (Castle has no such field): config.json -> "nicks": {"d": {deckId: nick}, "c": {cardId: nick}}
std::string nickOwner(char kind, const std::string& nick) {
    json c = readConfig();
    std::string k(1, kind), want = lowerStr(nick);
    if (!c.contains("nicks") || !c["nicks"].is_object() || !c["nicks"].contains(k) || !c["nicks"][k].is_object()) return "";
    for (auto it = c["nicks"][k].begin(); it != c["nicks"][k].end(); ++it)
        if (it.value().is_string() && lowerStr(it.value().get<std::string>()) == want) return it.key();
    return "";
}

std::string getNick(char kind, const std::string& id) {
    json c = readConfig();
    std::string k(1, kind);
    if (!c.contains("nicks") || !c["nicks"].is_object() || !c["nicks"].contains(k) || !c["nicks"][k].is_object()) return "";
    const json& m = c["nicks"][k];
    return m.contains(id) && m[id].is_string() ? m[id].get<std::string>() : "";
}

// empty nick = forget it
void setNick(char kind, const std::string& id, const std::string& nick) {
    try {
        json c = readConfig();
        std::string k(1, kind);
        if (!c.contains("nicks") || !c["nicks"].is_object()) c["nicks"] = json::object();
        if (!c["nicks"].contains(k) || !c["nicks"][k].is_object()) c["nicks"][k] = json::object();
        if (nick.empty()) c["nicks"][k].erase(id); else c["nicks"][k][id] = nick;
        fs::create_directories(configDir());
        fs::path p = configDir() / "config.json";
        { std::ofstream f(p); f << c.dump(); }
        fs::permissions(p, fs::perms::owner_read | fs::perms::owner_write, fs::perm_options::replace);
    } catch (...) {}
}

// a nickname (case-insensitive) becomes its id; anything else is returned unchanged
std::string resolveRef(char kind, const std::string& ref) {
    std::string r = trimStr(ref);
    if (r.empty()) return "";
    std::string hit;
    if (kind == 'x') { hit = nickOwner('d', r); if (hit.empty()) hit = nickOwner('c', r); }
    else hit = nickOwner(kind, r);
    return hit.empty() ? r : hit;
}

}  // namespace hal
