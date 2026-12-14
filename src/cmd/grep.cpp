#include "common.hpp"
#include "cmd/grep.hpp"
#include "core/files.hpp"
#include "core/rules.hpp"
#include "core/ui.hpp"
#include "core/util.hpp"
#include "repo/workspace.hpp"

namespace hal {

// ---- hal grep: search the local copy of a deck's titles, tags, text, variables, rules and web code ----
static const json& member(const json& j, const char* k) {
    static const json none = json::object();
    return j.is_object() && j.contains(k) ? j[k] : none;
}

static std::string shorten(const std::string& s, const std::string& q) {
    std::string t = trimStr(flat(s));
    if (t.size() <= 160) return t;
    size_t at = lowerStr(t).find(q), from = at == std::string::npos || at < 60 ? 0 : at - 60;
    while (from && (t[from] & 0xC0) == 0x80) from--;  // whole UTF-8 characters
    size_t to = std::min(t.size(), from + 160);
    while (to < t.size() && (t[to] & 0xC0) == 0x80) to++;
    return (from ? ".." : "") + t.substr(from, to - from) + (to < t.size() ? ".." : "");
}

static std::string marked(const std::string& s, const std::string& q) {
    std::string low = lowerStr(s), out;
    size_t from = 0, at;
    while ((at = low.find(q, from)) != std::string::npos) {
        out += s.substr(from, at - from) + paint("1;31", s.substr(at, q.size()));
        from = at + q.size();
    }
    return out + s.substr(from);
}

// returns how many places matched in this deck
static size_t grepDeck(const fs::path& dir, const std::string& q, bool named) {
    json deck = readJsonFile(dir / "deck.json");
    if (!deck.is_object()) return 0;
    std::vector<std::pair<std::string, std::string>> hits;  // where, line
    std::set<std::string> seen;                             // blueprints repeat on every card
    auto check = [&](const std::string& where, const std::string& line) {
        if (lowerStr(line).find(q) == std::string::npos) return;
        std::string shown = shorten(line, q);
        if (seen.insert(where + "\n" + shown).second) hits.push_back({where, shown});
    };

    std::map<std::string, std::string> vars;
    check("deck title", str(deck, "title"));
    check("deck description", str(deck, "caption"));
    if (deck.contains("variables") && deck["variables"].is_array())
        for (auto& v : deck["variables"]) {
            vars[str(v, "id")] = str(v, "name");
            check("deck variable", str(v, "name") + " = " + member(v, "initialValue").dump());
        }

    json cards = deck.value("cards", json::array());
    for (auto& c : cards) {
        if (!c.is_string()) continue;
        fs::path cdir = dir / "cards" / safeSeg(c.get<std::string>());
        json cj, scene;
        try { cj = readJsonFile(cdir / "card.json"); scene = readJsonFile(cdir / "scene.json"); } catch (...) {}
        std::string card = cj.is_object() && !str(cj, "title").empty() ? str(cj, "title") : c.get<std::string>();
        check("card title", card);
        if (!scene.is_object()) continue;

        std::istringstream code(str(member(scene, "experimentalWeb"), "bundle"));
        for (std::string line; std::getline(code, line, '\n');) {
            std::string piece;
            for (char ch : line + ";") {
                piece += ch;
                if (ch == ';' || ch == '{' || ch == '}') { check(card + " > web code", piece); piece.clear(); }
            }
        }

        const json& lib = member(scene.contains("snapshot") ? scene["snapshot"] : scene, "library");
        for (auto it = lib.begin(); it != lib.end(); ++it) {
            std::string bp = str(it.value(), "title");
            if (bp.empty()) bp = "(untitled)";
            const json& comps = member(member(it.value(), "actorBlueprint"), "components");
            check("blueprint", bp);
            check(bp + " > tags", str(member(comps, "Tags"), "tagsString"));
            check(bp + " > text", str(member(comps, "Text"), "content"));
            const json& local = member(member(comps, "LocalVariables"), "localVariables");
            if (local.is_array())
                for (auto& v : local) check(bp + " > variable", str(v, "name") + " = " + member(v, "value").dump());
            const json& rules = member(member(comps, "Rules"), "rules");
            if (!rules.is_array()) continue;
            for (auto& r : rules) {
                auto lines = ruleLines(r, vars);
                for (auto& l : lines) check(bp + " > " + trimStr(lines[0]), l);
            }
        }
    }

    if (hits.empty()) return 0;
    if (named) {
        std::string title = str(deck, "title");
        say(paint("33", str(deck, "deckId")) + " " + (title.empty() ? "(no title)" : title));
    }
    const size_t MAX = 100;
    for (size_t i = 0; i < hits.size() && i < MAX; i++)
        say(paint("35", hits[i].first) + ": " + marked(hits[i].second, q));
    if (hits.size() > MAX) say("... and " + plural(hits.size() - MAX, "more match"));
    return hits.size();
}

int grepCmd(const std::vector<std::string>& args) {
    bool all = false;
    std::vector<std::string> words;
    for (auto& a : args) {
        if (words.empty() && (a == "-a" || a == "--all")) all = true;
        else words.push_back(a);
    }
    std::string q = lowerStr(joinArgs(words));
    if (trimStr(q).empty()) { usage("hal grep [-a] <text>"); return 129; }

    std::vector<fs::path> dirs;
    if (!all) {
        fs::path dir = resolveEditDeckDir(nullptr);
        if (dir.empty()) { fatal("not a hal deck (or any of the parent directories): .hal"); hint("'hal grep -a <text>' searches every local deck"); return 128; }
        dirs.push_back(dir);
    } else {
        dirs = localDecks();
        if (const char* home = getenv("HOME")) {
            std::error_code ec;
            for (auto& e : fs::directory_iterator(fs::path(home) / WS_DIR, ec))
                if (fs::exists(e.path() / "deck.json", ec) && std::find(dirs.begin(), dirs.end(), e.path()) == dirs.end())
                    dirs.push_back(e.path());
        }
    }
    size_t found = 0;
    for (auto& d : dirs) {
        try { found += grepDeck(d, q, all); }
        catch (const std::exception& e) { warning("skipping " + d.filename().string() + ": " + e.what()); }
    }
    return found ? 0 : 1;  // like git grep
}

}  // namespace hal
