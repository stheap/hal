/**
 * @file cmd/cd.cpp
 * @brief `hal cd`: find a deck, sync it, go there.
 */
#include "common.hpp"
#include "cmd/card.hpp"
#include "cmd/cd.hpp"
#include "cmd/clone.hpp"
#include "cmd/deck.hpp"
#include "core/config.hpp"
#include "core/files.hpp"
#include "core/typo.hpp"
#include "core/ui.hpp"
#include "core/util.hpp"
#include "net/auth.hpp"
#include "repo/nicks.hpp"
#include "repo/workspace.hpp"

namespace hal {

// ===================== hal cd: find a deck, sync it, go there =====================
// The shell function captures stdout and cds to it, so only the final path may be printed there.
namespace {

// while alive, everything written to stdout (ours and child processes') goes to stderr
struct StdoutToStderr {
    int saved;
    StdoutToStderr() { std::cout.flush(); fflush(stdout); saved = dup(1); dup2(2, 1); }
    ~StdoutToStderr() { std::cout.flush(); fflush(stdout); if (saved >= 0) { dup2(saved, 1); close(saved); } }
};

struct DeckRow { std::string id, title, nick; };

// your decks on Castle, then local clones Castle didn't list
std::vector<DeckRow> knownDecks(bool& offline) {
    std::vector<DeckRow> rows;
    std::set<std::string> seen;
    auto add = [&](const std::string& id, const std::string& title) {
        if (!id.empty() && seen.insert(id).second) rows.push_back({id, title, getNick('d', id)});
    };
    try {
        if (getToken().empty() && login() != 0) offline = true;
        else {
            json decks = fetchDecks(200);
            if (decks.is_array())
                for (auto& d : decks) add(str(d, "deckId"), str(d, "title"));
        }
    } catch (const std::exception& e) {
        warning(std::string("can't list decks on Castle: ") + e.what());
        offline = true;
    }
    for (auto& p : localDecks()) {
        try {
            json d = readJsonFile(p / "deck.json");
            if (d.is_object()) add(str(d, "deckId"), str(d, "title"));
        } catch (...) {}
    }
    return rows;
}

// nickname or title contains q; exact titles first. An exact nickname or id wins outright.
std::vector<DeckRow> matchDecks(const std::vector<DeckRow>& rows, const std::string& q) {
    std::string owner = nickOwner('d', q);
    for (auto& r : rows)
        if (r.id == (owner.empty() ? q : owner)) return {r};
    if (!owner.empty()) return {{owner, "", q}};
    std::vector<DeckRow> hits;
    for (auto& r : rows)
        if (contains(r.title, q) || (!r.nick.empty() && contains(r.nick, q))) hits.push_back(r);
    std::stable_partition(hits.begin(), hits.end(), [&](const DeckRow& r) { return lowerStr(r.title) == lowerStr(q); });
    return hits;
}

// "The most similar deck is ..." for a title or nickname that matched nothing
void hintSimilarDecks(const std::vector<DeckRow>& rows, const std::string& q) {
    std::vector<std::string> names;
    for (auto& r : rows) {
        if (!r.title.empty()) names.push_back(r.title);
        if (!r.nick.empty()) names.push_back(r.nick);
    }
    printSimilar(similarWords(q, names), "deck");
}

// index of the chosen deck, -1 if aborted
int chooseDeck(const std::vector<DeckRow>& hits) {
    for (size_t i = 0; i < hits.size(); i++) {
        const DeckRow& r = hits[i];
        std::string deco = r.nick.empty() ? "" : " (" + paint("1;36", r.nick, 2) + ")";
        std::cerr << "  " << i + 1 << ") " << deckName(r.title, "(no title)") << deco << "  " << paint("33", r.id, 2) << "\n";
    }
    return askNumber("Which deck", hits.size());
}

// stand next to the workspace that should be used, so a deck is never cloned twice
void enterWorkspace(const std::string& deckId) {
    fs::path dir = localDeckDirFor(deckId), ws;
    if (!dir.empty()) ws = dir.parent_path();
    else if (!findWorkspaceRoot()) {
        std::string last = str(readConfig(), "lastDeckDir");
        if (!last.empty()) ws = fs::path(last).parent_path();
    }
    std::error_code ec;
    if (ws.filename() == WS_DIR && fs::is_directory(ws, ec)) fs::current_path(ws.parent_path(), ec);
}

}  // namespace

// the folder to cd into, empty if there is none
fs::path openDeck(const std::string& q) {
    bool offline = false;
    std::vector<DeckRow> rows = knownDecks(offline);
    std::vector<DeckRow> hits = matchDecks(rows, q);
    std::string ref, deckId, card;
    if (!hits.empty()) {
        int pick = hits.size() == 1 ? 0 : chooseDeck(hits);
        if (pick < 0) return {};
        ref = deckId = hits[pick].id;
    } else {  // a card nickname or id: its deck, then the card's folder
        card = nickOwner('c', q);
        if (card.empty()) card = q;
        deckId = localCardParent(card);
        if (deckId.empty() && card == q) {
            error("pathspec '" + q + "' did not match any deck");
            hintSimilarDecks(rows, q);
            hint("see 'hal list -d -a'");
            return {};
        }
        ref = card;
    }

    enterWorkspace(deckId);
    if (offline) warning("not synced, using the local copy");
    else {
        try { initCmd(ref, false); }
        catch (const std::exception& e) { error(std::string("sync failed: ") + e.what()); }
    }
    if (deckId.empty()) deckId = localCardParent(card);
    fs::path dir = localDeckDirFor(deckId);
    if (dir.empty()) { fatal("'" + q + "' has no local copy"); return {}; }
    std::error_code ec;
    if (!card.empty() && card.find('/') == std::string::npos && fs::is_directory(dir / "cards" / card, ec))
        dir /= fs::path("cards") / card;
    return dir;
}

// hal id: the deck id and nothing else on stdout, so it can be used as $(hal id <nick>)
int idCmd(const std::string& arg) {
    std::string q = trimStr(arg);
    if (q.empty()) { usage("hal id <deck nickname or title>"); return 129; }
    std::string id;
    {
        StdoutToStderr quiet;  // a login prompt or the picker must not end up in the output
        bool offline = false;
        std::vector<DeckRow> rows = knownDecks(offline);
        std::vector<DeckRow> hits = matchDecks(rows, q);
        if (offline) warning("can't reach Castle, looked at local decks only");
        if (hits.empty()) {
            error("no deck matches '" + q + "'");
            hintSimilarDecks(rows, q);
            hint("see 'hal list -d -a'");
            return 1;
        }
        int pick = hits.size() == 1 ? 0 : chooseDeck(hits);
        if (pick < 0) return 1;
        id = hits[pick].id;
    }
    std::cout << id << "\n";
    return 0;
}

int cdCmd(const std::string& arg) {
    std::string q = trimStr(arg);
    if (q.empty()) return workCmd("");  // no argument: the deck you're in, else the last one opened
    fs::path dir;
    {
        StdoutToStderr quiet;
        dir = openDeck(q);
    }
    if (dir.empty()) return 1;
    std::cout << dir.string() << "\n";
    return 0;
}

}  // namespace hal
