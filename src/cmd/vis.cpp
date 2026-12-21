/**
 * @file cmd/vis.cpp
 * @brief hal publish / unlist / priv: shortcuts for `hal config -d <deck> v <public|unlisted|private>`.
 */
#include "common.hpp"
#include "cmd/deck.hpp"
#include "cmd/vis.hpp"
#include "core/files.hpp"
#include "core/ui.hpp"
#include "core/util.hpp"
#include "repo/nicks.hpp"
#include "repo/workspace.hpp"

namespace hal {
namespace {

struct Pick { std::string id, title; };

// the deck for a query: id or exact nickname wins; else nickname, title or description contains it. Several -> ask.
bool pickDeck(const std::string& q, Pick& out) {
    json decks = fetchDecks(1000000);
    std::vector<json> hits;
    std::string owner = nickOwner('d', q);
    if (decks.is_array()) {
        for (auto& d : decks) {
            std::string id = str(d, "deckId");
            if (id == q || (!owner.empty() && id == owner)) { out = {id, str(d, "title")}; return true; }
        }
        for (auto& d : decks) {
            std::string nick = getNick('d', str(d, "deckId"));
            if (contains(str(d, "title"), q) || contains(str(d, "caption"), q) || (!nick.empty() && contains(nick, q))) hits.push_back(d);
        }
    }
    if (hits.empty() && !owner.empty()) { out = {owner, ""}; return true; }
    if (hits.empty()) { error("no deck matches '" + q + "' (id, nickname, or part of a title or description)"); return false; }
    std::stable_partition(hits.begin(), hits.end(), [&](const json& d) { return lowerStr(str(d, "title")) == lowerStr(q); });
    if (hits.size() == 1) { out = {str(hits[0], "deckId"), str(hits[0], "title")}; return true; }

    const size_t shown = std::min<size_t>(hits.size(), 30);
    for (size_t i = 0; i < shown; i++) {
        std::string id = str(hits[i], "deckId"), nick = getNick('d', id), vis = lowerStr(str(hits[i], "visibility"));
        std::cerr << "  " << i + 1 << ") " << deckName(str(hits[i], "title"), "(no title)")
                  << (nick.empty() ? "" : " (" + paint("1;36", nick, 2) + ")") << "  " << paint("33", id, 2)
                  << "  [" << (vis.empty() ? "private" : vis) << "]\n";
        std::string cap = flat(str(hits[i], "caption"));
        if (!blank(cap)) std::cerr << "       " << cap.substr(0, 70) << "\n";
    }
    if (hits.size() > shown) info("(" + std::to_string(hits.size() - shown) + " more: make the search more specific)");
    int k = askNumber("Which deck", shown);
    if (k < 0) return false;
    out = {str(hits[k], "deckId"), str(hits[k], "title")};
    return true;
}

}  // namespace

int visCmd(const std::string& cmd, const std::vector<std::string>& args) {
    const std::string target = cmd == "publish" ? "public" : cmd == "unlist" ? "unlisted" : "private";
    bool yes = false;
    std::string q;
    for (auto& x : args) {
        if (x == "-y" || x == "--yes") yes = true;
        else q += (q.empty() ? "" : " ") + x;
    }
    q = trimStr(q);

    Pick p;
    if (q.empty()) {  // the deck being worked on
        bool remembered = false;
        fs::path dir = resolveEditDeckDir(&remembered);
        if (dir.empty()) {
            error("not in a hal deck: give a deck id, nickname, or part of its title or description");
            usage("hal " + cmd + " [<deck>] [-y]");
            return 128;
        }
        try { json d = readJsonFile(dir / "deck.json"); p = {str(d, "deckId"), str(d, "title")}; } catch (...) {}
        if (p.id.empty()) { fatal("deck.json is missing or broken"); return 128; }
        if (remembered && !yes) {  // not standing in a deck: the last one used, but never silently
            if (!confirm("Not inside a deck. Use the last one, " + deckName(p.title, "(no title)") + " (" + p.id + ")")) return 1;
        }
    } else if (!pickDeck(q, p)) return 1;

    info("Deck: " + deckName(p.title, "(no title)") + " (" + p.id + ") -> " + target);
    std::vector<std::string> a = {"-d", p.id, "v", target};
    if (yes) a.push_back("-y");
    return configCmd(a);
}

}  // namespace hal
