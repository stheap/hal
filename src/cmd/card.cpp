/**
 * @file cmd/card.cpp
 * @brief Card commands.
 */
#include "common.hpp"
#include "net/api.hpp"
#include "cmd/card.hpp"
#include "core/files.hpp"
#include "core/ui.hpp"
#include "core/util.hpp"
#include "net/castle.hpp"
#include "net/http.hpp"
#include "repo/history.hpp"
#include "repo/nicks.hpp"
#include "repo/sync.hpp"
#include "repo/workspace.hpp"

namespace hal {

// rename card | card rename ...   [card id] <new title...>
void renameCardCmd(const std::string& line) {
    auto words = splitWords(line);
    size_t skip = 0;
    for (; skip < words.size() && skip < 2; skip++) {
        std::string l = lowerStr(words[skip]);
        if (!(isRenameWord(l) || isCardWord(l))) break;
    }
    std::vector<std::string> rest(words.begin() + skip, words.end());
    std::string here = currentCardId(), cardId, title;
    if (!rest.empty() && !localCardParent(rest[0]).empty()) {          // rename card <known id> <title>
        cardId = rest[0];
        title = afterWords(line, skip + 1);
    } else if (!here.empty() && !(rest.size() >= 2 && rest[0].size() == here.size())) {  // inside cards/<id>/
        cardId = here;
        title = afterWords(line, skip);
    } else if (!rest.empty()) {                                        // rename card <id> <title>
        cardId = rest[0];
        title = afterWords(line, skip + 1);
    } else {
        usage("hal card -r [<card>] <new title>");
        return;
    }

    std::string deckId, err;
    json d;
    try {
        deckId = findCardParent(cardId, err);
        if (!deckId.empty()) d = fetchDeckForInit(deckId);
    } catch (const std::exception& e) { error(e.what()); return; }
    if (!d.is_object()) {
        error("pathspec '" + cardId + "' did not match any card" + (err.empty() ? "" : " (" + err + ")"));
        return;
    }
    json card;
    if (d.contains("cards") && d["cards"].is_array())
        for (auto& c : d["cards"]) if (str(c, "cardId") == cardId) { card = c; break; }
    if (!card.is_object()) { error("card " + cardId + " is no longer in that deck"); return; }
    std::string oldTitle = str(card, "title");

    if (title.empty()) {
        std::cout << "New title for '" << oldTitle << "': " << std::flush;
        if (!readTextLine(title)) { std::cout << "\n"; return; }
        size_t a = title.find_first_not_of(" \t");
        if (a == std::string::npos) { info("Aborted."); return; }
        title = title.substr(a, title.find_last_not_of(" \t") - a + 1);
    }
    if (title == oldTitle) { say("nothing to commit, title unchanged"); return; }

    // Castle saves a card together with its scene, so re-send the current scene with the new title
    try {
        std::string url = str(card, "sceneDataUrl"), scene;
        if (!url.empty()) scene = normScene(httpGet(url), "scene data of card " + cardId);
        pushCardToCastle(deckMetaOf(d), cardId, title, scene, scene.empty());
    } catch (const std::exception& e) { error(e.what()); return; }

    autoSyncDeck(deckId);

    say(" rename " + deckName(oldTitle, cardId) + " => " + title);
}

// delete card | del card | rm card | remove card | card delete ...   [card id] [yes] [force]
void deleteCardCmd(const std::string& ref, bool yes, bool force) {
    std::string cardId = ref.empty() ? currentCardId() : resolveRef('c', ref);  // inside cards/<id>/ the id is optional
    if (cardId.empty()) {
        usage("hal rm -c [<card>] [-y] [-f]");
        return;
    }

    std::string deckId, err;
    json d;
    try {
        deckId = findCardParent(cardId, err);
        if (!deckId.empty()) d = fetchDeckForInit(deckId);
    } catch (const std::exception& e) { error(e.what()); return; }
    if (!d.is_object()) {
        error("pathspec '" + cardId + "' did not match any card" + (err.empty() ? "" : " (" + err + ")"));
        return;
    }
    json card;
    size_t n = 0;
    if (d.contains("cards") && d["cards"].is_array()) {
        n = d["cards"].size();
        for (auto& c : d["cards"]) if (str(c, "cardId") == cardId) { card = c; break; }
    }
    if (!card.is_object()) { error("card " + cardId + " is not in that deck (already deleted?)"); return; }
    std::string name = deckName(str(card, "title"), cardId);
    if (n <= 1 && !force) {
        error("cannot delete the only card of deck '" + deckName(str(d, "title"), deckId) + "'");
        hint("delete the deck instead, or use 'hal rm -c -f'");
        return;
    }
    if (!yes && !confirm("Delete card '" + name + "'. This cannot be undone")) return;

    try {
        deleteCardRemote(cardId, deckId);
    } catch (const std::exception& e) { error(e.what()); return; }

    try { dropCardLocal(deckId, cardId); } catch (...) {}
    autoSyncDeck(deckId);
    setNick('c', cardId, "");
    say("Deleted card " + name + " (was " + cardId + ").");
}

// ---- cards: list / find / new ----
struct CardRow { std::string id, title, nick; bool edited = false, start = false; };

// the cards of the working deck (synced with Castle first)
static bool loadWorkingCards(std::vector<CardRow>& rows, std::string& deckTitle, std::string& deckId, bool& fromMemory) {
    fs::path dir = resolveEditDeckDir(&fromMemory);
    if (dir.empty()) { fatal("not a hal deck (or any of the parent directories): .hal"); return false; }
    json deck, state;
    try {
        deck = readJsonFile(dir / "deck.json");
        if (deck.is_object() && !str(deck, "deckId").empty()) {
            autoSyncDir(dir, str(deck, "deckId"));
            deck = readJsonFile(dir / "deck.json");
        }
        state = readJsonFile(dir / ".hal" / "state.json");
    } catch (const std::exception& e) { fatal(e.what()); return false; }
    if (!deck.is_object()) { fatal("deck.json is missing or broken"); return false; }
    if (!state.is_object()) state = json::object();
    json sc = headTree(state, readHistory(dir))["cards"];

    deckTitle = str(deck, "title");
    deckId = str(deck, "deckId");
    std::string initial = str(deck, "initialCardId");
    if (deck.contains("cards") && deck["cards"].is_array())
        for (auto& x : deck["cards"]) {
            if (!x.is_string()) continue;
            CardRow row;
            row.id = x.get<std::string>();
            fs::path cdir = dir / "cards" / row.id;
            json cj;
            try { cj = readJsonFile(cdir / "card.json"); } catch (...) {}
            row.title = cj.is_object() ? str(cj, "title") : "";
            json old = sc.contains(row.id) && sc[row.id].is_object() ? sc[row.id] : json::object();
            row.edited = cj.is_object() && cj.contains("title") && str(cj, "title") != str(old, "title");
            std::string text;
            if (!row.edited && readFileText(cdir / "scene.json", text)) {
                try { row.edited = fnv64(normScene(text, "scene")) != str(old, "sceneHash"); } catch (...) { row.edited = true; }
            }
            row.nick = getNick('c', row.id);
            row.start = row.id == initial;
            rows.push_back(row);
        }
    return true;
}

static void printCardRow(const CardRow& c) {
    std::cout << (c.edited ? paint("31", " M") : "  ") << " " << paint("33", c.id) << "  "
              << (blank(c.title) ? std::string("(no title)") : c.title);
    std::string deco;
    if (c.start) deco = paint("1;36", "start");
    if (!c.nick.empty()) deco += (deco.empty() ? "" : paint("33", ", ")) + paint("1;32", c.nick);
    if (!deco.empty()) std::cout << paint("33", " (") << deco << paint("33", ")");
    std::cout << "\n";
}

static void printCardHeader(const std::string& deckTitle, const std::string& deckId, bool mem) {
    onDeckLine(deckTitle, deckId);
    if (mem) hint("using the last deck you opened");
}

// newest and oldest go by when Castle last saw the card change
static void sortCards(std::vector<CardRow>& rows, ListOpts::Sort sort, const std::string& deckId) {
    if (sort == ListOpts::AZ) {
        std::stable_sort(rows.begin(), rows.end(), [](const CardRow& x, const CardRow& y) { return nameBefore(x.title, y.title); });
        return;
    }
    std::map<std::string, std::string> when;
    try {
        json r = api("query($deckId: ID!) { deck(deckId: $deckId) { cards { cardId lastModified } } }", {{"deckId", deckId}});
        for (auto& c : r["data"]["deck"]["cards"]) when[str(c, "cardId")] = str(c, "lastModified");
    } catch (const std::exception&) { warning("could not get card dates, showing deck order"); return; }
    std::stable_sort(rows.begin(), rows.end(), [&](const CardRow& x, const CardRow& y) { return when[x.id] > when[y.id]; });
    if (sort == ListOpts::OLD) std::reverse(rows.begin(), rows.end());
}

int cardsListCmd(const ListOpts& o) {
    std::vector<CardRow> rows;
    std::string dtitle, deckId;
    bool mem = false;
    if (!loadWorkingCards(rows, dtitle, deckId, mem)) return 1;
    printCardHeader(dtitle, deckId, mem);
    if (rows.empty()) { say("No cards yet"); return 0; }
    bool anyEdited = false;
    for (auto& c : rows) if (c.edited) anyEdited = true;
    sortCards(rows, o.sort, deckId);
    for (auto& c : pageOf(rows, o, o.size(100))) printCardRow(c);
    pageFooter(rows.size(), o, o.size(100));
    size_t ahead = aheadCount(readHistory(resolveEditDeckDir(nullptr)));
    if (ahead) say("\nYour deck is ahead of Castle by " + plural(ahead, "commit") + ".\n  (use \"hal push\" to publish your local commits)");
    say(anyEdited ? "\nChanges not committed:\n  (use \"hal commit -m <msg>\" to record them)" : "\nnothing to commit, working deck clean");
    return 0;
}

// hal find -c <text>: card title, nickname or id
int findCardsCmd(const std::string& query, const ListOpts& o) {
    std::string q = trimStr(query);
    if (q.empty()) { usage("hal find -c <pattern>"); return 129; }
    std::vector<CardRow> rows;
    std::string dtitle, deckId;
    bool mem = false;
    if (!loadWorkingCards(rows, dtitle, deckId, mem)) return 1;
    std::vector<std::pair<int, CardRow>> hits;
    for (auto& c : rows) {
        int rank = 9;
        if (c.id == q || (!c.nick.empty() && lowerStr(c.nick) == lowerStr(q))) rank = 0;
        else if (!c.nick.empty() && contains(c.nick, q)) rank = 1;
        else if (lowerStr(c.title) == lowerStr(q)) rank = 2;
        else if (contains(c.title, q)) rank = 3;
        if (rank < 9) hits.push_back({rank, c});
    }
    if (hits.empty()) return 1;
    std::stable_sort(hits.begin(), hits.end(), [](const auto& x, const auto& y) { return x.first < y.first; });
    printCardHeader(dtitle, deckId, mem);
    std::vector<CardRow> found;
    for (auto& h : hits) found.push_back(h.second);
    if (o.sorted) {
        std::vector<CardRow> ordered;  // back to deck order first
        for (auto& r : rows) for (auto& f : found) if (f.id == r.id) ordered.push_back(f);
        sortCards(ordered, o.sort, deckId);
        found = ordered;
    }
    for (auto& c : pageOf(found, o, o.size(100))) printCardRow(c);
    pageFooter(found.size(), o, o.size(100));
    return 0;
}

// hal card -n            asks "new card:" (the title)
// hal card -n "nick"     titled "Card N", findable with: hal find -c "nick"
int cardNewCmd(std::string nick, std::string title) {
    bool mem = false;
    fs::path dir = resolveEditDeckDir(&mem);
    if (dir.empty()) { fatal("not a hal deck (or any of the parent directories): .hal"); return 128; }
    std::string deckId;
    try { deckId = str(readJsonFile(dir / "deck.json"), "deckId"); } catch (...) {}
    if (deckId.empty()) { fatal("deck.json is missing or broken in " + dir.string()); return 128; }

    nick = trimStr(nick);
    title = trimStr(title);
    if (!nick.empty() && !nickOwner('c', nick).empty()) { error("nickname '" + nick + "' already exists"); return 1; }

    json d;
    d = fetchDeckForInit(deckId);
    if (!d.is_object()) { fatal("repository '" + deckId + "' not found"); return 128; }
    json cards = d.contains("cards") && d["cards"].is_array() ? d["cards"] : json::array();

    if (title.empty() && nick.empty()) {
        std::cout << "Title: " << std::flush;
        if (!readTextLine(title)) { std::cout << "\n"; return 1; }
        title = trimStr(title);
    }
    if (title.empty()) title = "Card " + std::to_string(cards.size() + 1);

    // new id in the same format as the deck's existing cards
    std::string sample = cards.empty() ? deckId : str(cards[0], "cardId");
    std::string cid;
    for (int tries = 0; tries < 20; tries++) {
        cid = newDeckId(sample.size(), sample);
        bool clash = false;
        for (auto& c : cards) if (str(c, "cardId") == cid) clash = true;
        if (!clash) break;
    }

    DeckMeta dm = deckMetaOf(d);
    if (dm.id.empty()) dm.id = deckId;
    pushCardToCastle(dm, cid, title, "", true);
    if (!nick.empty()) setNick('c', cid, nick);
    bool local;
    local = autoSyncDeck(dm.id);

    say("[" + deckName(dm.title, dm.id) + "] " + title);
    say(" create card " + cid + (nick.empty() ? "" : " (" + nick + ")"));
    if (local) say(" create mode 100644 " + (fs::path(WS_DIR) / dir.filename() / "cards" / cid / "card.json").string());
    return 0;
}

// ---------------------------------- hal work ----------------------------------
// hal work [deck | card | nick]: print the folder of that deck in .hal-workspace/.
// A program can't change its parent shell's directory, so this prints the path and the
// `hal` shell function (see the notes) does the cd. Works offline; reads only local clones.
int workCmd(const std::string& ref) {
    std::string r = trimStr(ref);
    fs::path dir;
    if (r.empty()) {
        dir = resolveEditDeckDir(nullptr);  // no argument: the deck you're in, else the last one opened
        if (dir.empty()) { fatal("not a hal deck (or any of the parent directories): .hal"); return 128; }
    } else {
        std::string id = resolveRef('x', r);
        dir = localDeckDirFor(id);
        if (dir.empty()) {  // a card id: go to the folder of its deck
            std::string parent = localCardParent(id);
            if (!parent.empty()) dir = localDeckDirFor(parent);
        }
        if (dir.empty()) { fatal("'" + r + "' does not have a local copy"); hint("run 'hal ok " + r + "'"); return 128; }
    }
    std::cout << dir.string() << "\n";
    return 0;
}

}  // namespace hal
