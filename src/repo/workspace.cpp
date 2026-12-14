/**
 * @file repo/workspace.cpp
 * @brief Finding decks and cards on disk.
 */
#include "common.hpp"
#include "core/config.hpp"
#include "core/files.hpp"
#include "core/util.hpp"
#include "net/api.hpp"
#include "repo/workspace.hpp"

namespace hal {

// `hal ok` remembers the deck (and card) you're working on. Every other command finds it from the folder you're
// in (anywhere inside a deck folder) or, from any other folder, from this memory.
void rememberDeck(const fs::path& dir, const std::string& cid) {
    std::error_code ec;
    fs::path canon = fs::weakly_canonical(dir, ec);
    setConfigKey("lastDeckDir", (ec ? dir : canon).string());
    setConfigKey("lastCardId", cid);
}

std::vector<fs::path> localDecks() {
    std::vector<fs::path> out, roots;
    if (auto r = findWorkspaceRoot()) roots.push_back(*r);
    json cfg = readConfig();  // the last deck opened knows where the workspace is, even from another folder
    if (cfg.contains("lastDeckDir") && cfg["lastDeckDir"].is_string())
        roots.push_back(fs::path(cfg["lastDeckDir"].get<std::string>()).parent_path());
    for (auto& root : roots) {
        std::error_code ec;
        for (auto& e : fs::directory_iterator(root, ec)) {
            std::error_code e2;
            if (e.is_directory(e2) && fs::exists(e.path() / "deck.json", e2) &&
                std::find(out.begin(), out.end(), e.path()) == out.end())
                out.push_back(e.path());
        }
    }
    std::sort(out.begin(), out.end());
    return out;
}

// localDecks() plus ~/.hal-workspace, which it can miss when no deck has been opened yet
std::vector<fs::path> allLocalDecks() {
    std::vector<fs::path> out = localDecks();
    if (const char* home = getenv("HOME")) {
        std::error_code ec;
        for (auto& e : fs::directory_iterator(fs::path(home) / WS_DIR, ec))
            if (fs::exists(e.path() / "deck.json", ec) && std::find(out.begin(), out.end(), e.path()) == out.end())
                out.push_back(e.path());
    }
    return out;
}

fs::path localDeckDirFor(const std::string& deckId) {
    for (auto& p : localDecks()) {
        try {
            json dj = readJsonFile(p / "deck.json");
            if (dj.is_object() && str(dj, "deckId") == deckId) return p;
        } catch (...) {}
    }
    return fs::path();
}

// deck id of a card we've already cloned ("" if unknown locally)
std::string localCardParent(const std::string& cardId) {
    for (auto& p : localDecks()) {
        try {
            json dj = readJsonFile(p / "deck.json");
            if (dj.is_object() && dj.contains("cards") && dj["cards"].is_array())
                for (auto& c : dj["cards"])
                    if (c.is_string() && c.get<std::string>() == cardId) return str(dj, "deckId");
        } catch (...) {}
    }
    return "";
}

// which deck does this card belong to? local clones first, then ask Castle.
// NOTE: the remote lookup guesses at the schema (card(cardId:) { deck { deckId } }) - check with: schema Card
std::string findCardParent(const std::string& cardId, std::string& err) {
    std::string local = localCardParent(cardId);
    if (!local.empty()) return local;
    for (const char* shape : {"deck { deckId }", "deckId"}) {
        json j = apiSoft(std::string("query($id: ID!) { card(cardId: $id) { cardId ") + shape + " } }", {{"id", cardId}});
        if (hasErrors(j)) { err = firstError(j); continue; }
        if (!j.contains("data") || !j["data"].is_object()) continue;
        const json& data = j["data"];
        if (!data.contains("card") || !data["card"].is_object()) continue;
        const json& c = data["card"];
        if (c.contains("deck") && c["deck"].is_object()) {
            std::string s = str(c["deck"], "deckId");
            if (!s.empty()) return s;
        }
        std::string s = str(c, "deckId");
        if (!s.empty()) return s;
    }
    return "";
}

// id of the card whose folder we're standing in (<deck>/cards/<id>/...), else ""
std::string currentCardId() {
    bool mem = false;
    fs::path dir = resolveEditDeckDir(&mem);
    if (dir.empty() || mem) return "";
    std::error_code ec;
    fs::path rel = fs::current_path(ec).lexically_relative(dir);
    if (ec || rel.empty()) return "";
    auto it = rel.begin();
    if (it == rel.end() || *it != "cards") return "";
    if (++it == rel.end()) return "";
    return it->string();
}

// ===================== which deck am I editing? =====================
// 1) the deck folder you are standing in (any depth), 2) the last deck `hal ok` was run on.
// That's what lets push / var commands work anywhere while you're editing a deck.
fs::path resolveEditDeckDir(bool* fromMemory) {
    std::error_code ec;
    auto isDeck = [&](const fs::path& p) {
        return !p.empty() && fs::exists(p / "deck.json", ec) && fs::is_directory(p / ".hal", ec);
    };
    if (fromMemory) *fromMemory = false;
    fs::path p = fs::current_path(ec);
    while (!ec && !p.empty()) {
        if (isDeck(p)) return p;
        fs::path up = p.parent_path();
        if (up == p) break;
        p = up;
    }
    json c = readConfig();
    if (c.contains("lastDeckDir") && c["lastDeckDir"].is_string()) {
        fs::path l = c["lastDeckDir"].get<std::string>();
        if (isDeck(l)) { if (fromMemory) *fromMemory = true; return l; }
    }
    return fs::path();
}

std::optional<fs::path> findWorkspaceRoot() {
    std::error_code ec;
    fs::path p = fs::current_path(ec);
    while (!ec) {
        if (fs::is_directory(p / WS_DIR, ec)) return p / WS_DIR;
        fs::path up = p.parent_path();
        if (up == p || up.empty()) break;
        p = up;
    }
    return std::nullopt;
}

}  // namespace hal
