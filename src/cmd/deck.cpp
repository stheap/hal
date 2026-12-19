/**
 * @file cmd/deck.cpp
 * @brief Deck commands: list, find, new, config, delete.
 */
#include "common.hpp"
#include "cmd/deck.hpp"
#include "cmd/thumb.hpp"
#include "core/files.hpp"
#include "core/ui.hpp"
#include "core/util.hpp"
#include "net/api.hpp"
#include "net/castle.hpp"
#include "repo/nicks.hpp"
#include "repo/sync.hpp"
#include "repo/workspace.hpp"

#include "cmd/listing.hpp"

namespace hal {

void deleteDeckCmd(const std::string& ref, bool yes) {
    std::string deckId = resolveRef('d', ref);
    if (deckId.empty()) { usage("hal rm -d <deck> [-y]"); return; }

    json d = api("query($deckId: ID!) { deck(deckId: $deckId) { deckId title caption visibility cards { cardId } } }",
                 {{"deckId", deckId}})["data"]["deck"];
    if (!d.is_object()) { fatal("deck '" + deckId + "' not found"); return; }

    std::string name = deckName(str(d, "title"), deckId);
    size_t cards = d.contains("cards") && d["cards"].is_array() ? d["cards"].size() : 0;

    if (!yes && !confirm("Delete deck '" + name + "' (" + plural(cards, "card") + "). This cannot be undone")) return;

    json r;
    try {
        r = api("mutation DeleteDeck($deckId: ID!) { deleteDeck(deckId: $deckId) }", {{"deckId", deckId}});
    } catch (const std::exception& e) {
        error(e.what());
        return;
    }
    auto& x = r["data"]["deleteDeck"];
    bool ok = x.is_boolean() ? x.get<bool>() : !x.is_null();
    if (ok) { setNick('d', deckId, ""); say("Deleted deck " + name + " (was " + deckId + ")."); }
    else { warning("no confirmation from server"); hint("check with 'hal list -d'"); }
}

// ---- decks: list / find / new ----
// recent_edited, newest first. Castle returns at most 100 a call, so older ones are fetched by date.
json fetchDecks(int limit) {
    json m = api("query { me { userId username } }")["data"]["me"];
    json out = json::array();
    std::set<std::string> seen;
    std::string before;
    while ((int)out.size() < limit) {
        std::string cursor = before.empty() ? "" : ", lastModifiedBefore: " + json(before).dump();
        json r = api("query($userId: ID!) { decksForUser(userId: $userId, limit: 100, filter: recent_edited" + cursor +
                     ") { deckId title caption visibility lastModified cards { cardId } } }", {{"userId", m["userId"]}});
        json batch = r["data"]["decksForUser"];
        if (!batch.is_array() || batch.empty()) break;
        size_t fresh = 0;
        for (auto& d : batch)
            if (seen.insert(str(d, "deckId")).second) { out.push_back(d); fresh++; }
        before = str(batch.back(), "lastModified");
        if (!fresh || batch.size() < 100 || before.empty()) break;
    }
    return out;
}

static void printDeck(const json& d) {
    std::string id = str(d, "deckId"), title = str(d, "title"), cap = flat(str(d, "caption")), nick = getNick('d', id);
    size_t cards = d.contains("cards") && d["cards"].is_array() ? d["cards"].size() : 0;
    std::string vis = lowerStr(str(d, "visibility"));
    std::string deco = paint("1;32", vis.empty() ? "private" : vis);
    if (!nick.empty()) deco += paint("33", ", ") + paint("1;36", nick);
    // like 'git log --oneline --decorate'
    say(paint("33", id) + paint("33", " (") + deco + paint("33", ") ") + deckName(title, "(no title)") +
        "  [" + plural(cards, "card") + "]");
    if (!blank(cap)) say("    " + cap);
}

static void printDecks(const std::vector<json>& decks) {
    for (auto& d : decks) printDeck(d);
}

static void sortDecks(std::vector<json>& v, ListOpts::Sort sort) {
    if (sort == ListOpts::OLD) std::reverse(v.begin(), v.end());
    if (sort == ListOpts::AZ)
        std::stable_sort(v.begin(), v.end(), [](const json& x, const json& y) { return nameBefore(str(x, "title"), str(y, "title")); });
}

// hal list -d [N] [-a] [-new|-old|-az] [-page:N]   (newest 5 by default)
int listDecksCmd(const ListOpts& o) {
    size_t size = o.size(5);
    bool first = o.sort == ListOpts::NEW && !o.all && !o.paged;  // one request is enough
    json decks = fetchDecks(first ? (int)size : 1000000);
    if (!decks.is_array() || decks.empty()) { return 0; }
    std::vector<json> v(decks.begin(), decks.end());
    sortDecks(v, o.sort);
    printDecks(pageOf(v, o, size));
    pageFooter(v.size(), o, size);
    return 0;
}

// hal find -d <text>: title, description, nickname (or id)
int findDecksCmd(const std::string& query, const ListOpts& o) {
    std::string q = trimStr(query);
    if (q.empty()) { usage("hal find -d <pattern>"); return 129; }
    json decks = fetchDecks(1000000);
    std::vector<std::pair<int, json>> hits;
    if (decks.is_array())
        for (auto& d : decks) {
            std::string id = str(d, "deckId"), nick = getNick('d', id), title = str(d, "title"), cap = str(d, "caption");
            int rank = 9;
            if (id == q || (!nick.empty() && lowerStr(nick) == lowerStr(q))) rank = 0;
            else if (!nick.empty() && contains(nick, q)) rank = 1;
            else if (lowerStr(title) == lowerStr(q)) rank = 2;
            else if (contains(title, q)) rank = 3;
            else if (contains(cap, q)) rank = 4;
            if (rank < 9) hits.push_back({rank, d});
        }
    if (hits.empty()) return 1;  // like git grep: silent, exit 1
    std::stable_sort(hits.begin(), hits.end(), [](const auto& x, const auto& y) { return x.first < y.first; });
    std::vector<json> v;
    for (auto& h : hits) v.push_back(h.second);
    if (o.sorted) {  // by date or name instead of by how well it matched
        std::stable_sort(v.begin(), v.end(), [](const json& x, const json& y) { return str(x, "lastModified") > str(y, "lastModified"); });
        sortDecks(v, o.sort);
    }
    printDecks(pageOf(v, o, o.size(100)));
    pageFooter(v.size(), o, o.size(100));
    return 0;
}

// hal deck -n [title]
int deckNewCmd(const std::string& presetTitle) {
    std::string title = trimStr(presetTitle), caption, nick, ans;
    if (title.empty()) {
        std::cout << "Title: " << std::flush;
        if (!readTextLine(title) || blank(title)) { info("Aborted."); return 1; }
        title = trimStr(title);
    }
    std::cout << "Description (optional): " << std::flush;
    readTextLine(caption);
    caption = blank(caption) ? "" : trimStr(caption);
    while (true) {
        std::cout << "Nickname (optional): " << std::flush;
        if (!readTextLine(nick)) { info("\nAborted."); return 1; }
        nick = trimStr(nick);
        if (!nick.empty() && !nickOwner('d', nick).empty()) { error("nickname '" + nick + "' already exists"); continue; }
        break;
    }
    std::cout << paint("1;34", "Create this deck [y,n]? ") << std::flush;
    if (!readTextLine(ans) || !isYes(ans)) { info("Aborted."); return 1; }

    json r;
    {
        std::string sample;
        try {
            json m = api("query { me { userId } }")["data"]["me"];
            json d = api(R"(query($userId: ID!, $limit: Int) { decksForUser(userId: $userId, limit: $limit, filter: recent_edited) { deckId } })",
                         {{"userId", m["userId"]}, {"limit", 1}});
            auto& a = d["data"]["decksForUser"];
            if (a.is_array() && !a.empty()) sample = str(a[0], "deckId");
        } catch (...) {}
        if (sample.empty()) throw std::runtime_error("need one existing deck to copy the id format from");

        json deck = {{"deckId", newDeckId(sample.size(), sample)}, {"title", title}, {"visibility", "private"}};
        if (!caption.empty()) deck["caption"] = caption;
        json card = {{"cardId", newDeckId(sample.size(), sample)}, {"title", title}, {"blocks", json::array()}};
        r = api("mutation($deck: DeckInput!, $card: CardInput!) { updateCardAndDeckV2(deck: $deck, card: $card)"
                " { deck { deckId title visibility caption } } }",
                {{"deck", deck}, {"card", card}})["data"]["updateCardAndDeckV2"]["deck"];
    }
    if (!r.is_object()) { error("remote did not confirm the new deck"); hint("check with 'hal list -d'"); return 128; }

    std::string id = str(r, "deckId");
    if (!nick.empty()) setNick('d', id, nick);
    say("Initialized empty deck '" + str(r, "title") + "' in " + deckUrl(id));
    hint("run 'hal ok " + (nick.empty() ? id : nick) + "' to start editing it");
    return 0;
}

// ---- hal config -d <deck> [t|d|v|n|thumb value ...] ----
static std::string cfgKey(const std::string& raw) {
    std::string k = lowerStr(raw);
    if (k == "t" || k == "title") return "title";
    if (k == "d" || k == "desc" || k == "description") return "description";
    if (k == "v" || k == "vis" || k == "visibility") return "visibility";
    if (k == "n" || k == "nick" || k == "nickname") return "nickname";
    if (k == "thumb" || k == "thumbnail") return "thumb";
    static const std::set<std::string> thumbKeys = {"thumb.fit", "thumb.bg", "thumb.gravity", "thumb.crop",
                                                    "thumb.size", "thumb.card", "thumb.raw", "thumb.out", "thumb.dry"};
    if (thumbKeys.count(k)) return k;
    return "";
}

// One `thumb` or `thumb.*` key. "" if it is fine, else what is wrong.
static std::string applyThumbKey(const std::string& k, const std::string& v, ThumbSettings& ts) {
    auto flag = [&](bool& out) -> std::string {
        std::string l = lowerStr(trimStr(v));
        if (l == "1" || l == "true" || l == "yes" || l == "on") out = true;
        else if (l == "0" || l == "false" || l == "no" || l == "off") out = false;
        else return k + " must be 1 or 0";
        return "";
    };
    if (k == "thumb") ts.image = v;
    else if (k == "thumb.fit") ts.fit = lowerStr(trimStr(v));
    else if (k == "thumb.bg") ts.bg = trimStr(v);
    else if (k == "thumb.gravity") ts.gravity = lowerStr(trimStr(v));
    else if (k == "thumb.crop") ts.crop = trimStr(v);
    else if (k == "thumb.card") ts.card = trimStr(v);
    else if (k == "thumb.out") ts.out = v;
    else if (k == "thumb.size") { if (!parseThumbSize(trimStr(v), ts)) return "thumb.size must be WxH, e.g. 720x1008"; }
    else if (k == "thumb.raw") return flag(ts.raw);
    else if (k == "thumb.dry") return flag(ts.dry);
    return "";
}

int configCmd(const std::vector<std::string>& a) {
    const char* synopsis = "hal config -d <deck> [(t|d|v|n|thumb) <value>]... [thumb.fit|bg|gravity|crop|size|card|raw|out|dry <value>]...";
    size_t i = 0;
    std::string ref;
    if (i < a.size() && (a[i] == "-d" || a[i] == "--deck")) {
        if (++i >= a.size()) { usage(synopsis); return 129; }
        ref = a[i++];
    }
    std::string deckId = resolveRef('d', ref);
    if (deckId.empty()) {  // no -d: the working deck
        bool mem = false;
        fs::path dir = resolveEditDeckDir(&mem);
        if (!dir.empty()) { try { deckId = str(readJsonFile(dir / "deck.json"), "deckId"); } catch (...) {} }
    }

    std::vector<std::pair<std::string, std::string>> sets;
    ThumbSettings ts;
    bool haveImage = false, thumbOpt = false, yes = false;
    auto take = [&](const std::string& k, const std::string& v) -> bool {
        if (k.rfind("thumb", 0) != 0) { sets.push_back({k, v}); return true; }
        std::string bad = applyThumbKey(k, v, ts);
        if (!bad.empty()) { error(bad); return false; }
        if (k == "thumb") haveImage = true; else thumbOpt = true;
        return true;
    };
    while (i < a.size()) {
        const std::string& t = a[i];
        if (t == "-y" || t == "--yes") { yes = true; i++; continue; }
        size_t eq = t.find('=');
        if (eq != std::string::npos && !cfgKey(t.substr(0, eq)).empty()) {
            if (!take(cfgKey(t.substr(0, eq)), t.substr(eq + 1))) return 129;
            i++;
        } else if (!cfgKey(t).empty()) {
            if (i + 1 >= a.size()) { error("missing value for '" + t + "'"); return 129; }
            if (!take(cfgKey(t), a[i + 1])) return 129;
            i += 2;
        } else {
            error("key does not exist: " + t);
            hint("keys: t/title, d/description, v/visibility, n/nickname, thumb <image> (+ thumb.fit|bg|gravity|crop|size|card|raw|out|dry)");
            return 1;
        }
    }
    if (thumbOpt && !haveImage) {
        error("thumb.* options need an image");
        hint("hal config -d <deck> thumb <image> thumb.fit cover");
        return 129;
    }
    if (haveImage) {
        std::string bad = checkThumb(ts);
        if (!bad.empty()) { error(bad); return 1; }
        if (ts.dry) {  // only makes the image: no deck needed, nothing is changed
            if (!sets.empty()) warning("thumb.dry is set: the other keys were not changed");
            return setThumbnail(deckId, ts);
        }
    }
    if (deckId.empty()) { usage(synopsis); return 129; }

    json d;
    {
        d = api("query($deckId: ID!) { deck(deckId: $deckId) { deckId title caption visibility initialCard { backgroundImage { fileId width height } } cards { cardId } } }",
                {{"deckId", deckId}})["data"]["deck"];
    }
    if (!d.is_object()) { fatal("repository '" + deckId + "' not found"); return 128; }
    std::string title = str(d, "title"), cap = str(d, "caption"), vis = lowerStr(str(d, "visibility"));
    if (vis.empty()) vis = "private";
    std::string nick = getNick('d', deckId);

    if (sets.empty() && !haveImage) {  // just show it
        // like 'git config --list'
        say("deck.title=" + title);
        say("deck.description=" + flat(cap));
        say("deck.visibility=" + vis);
        say("deck.nickname=" + nick);
        say("deck.thumbnail=" + thumbnailInfo(d));
        return 0;
    }

    // check everything first, then change anything
    std::string newTitle = title, newCap = cap, newVis = vis, newNick = nick;
    bool capSet = false;
    for (auto& [k, v] : sets) {
        if (k == "title") {
            if (blank(v)) { error("title cannot be empty"); return 1; }
            newTitle = trimStr(v);
        } else if (k == "description") {
            newCap = (blank(v) || trimStr(v) == "-") ? "" : trimStr(v);
            capSet = true;
        } else if (k == "visibility") {
            std::string l = lowerStr(trimStr(v));
            if (l == "0" || l == "private") newVis = "private";
            else if (l == "1" || l == "unlisted") newVis = "unlisted";
            else if (l == "2" || l == "public") newVis = "public";
            else { error("visibility must be 0 (private), 1 (unlisted) or 2 (public)"); return 1; }
        } else {
            std::string nv = (trimStr(v) == "-") ? "" : trimStr(v);
            std::string owner = nv.empty() ? "" : nickOwner('d', nv);
            if (!owner.empty() && owner != deckId) { error("nickname '" + nv + "' already exists"); return 1; }
            newNick = nv;
        }
    }
    if (newVis == "public" && vis != "public" && !yes) {
        std::cout << paint("1;34", "Make this deck public [y,n]? ") << std::flush;
        std::string ans;
        if (!readTextLine(ans) || !isYes(ans)) { info("Aborted."); return 1; }
    }

    if (newTitle != title || newCap != cap || newVis != vis) {
        json r;
        {
            r = updateDeckInfo(deckId, newTitle, newVis, newCap, capSet || !newCap.empty());
        }
        if (!r.is_object()) { error("remote did not confirm the change"); return 1; }
        autoSyncDeck(deckId);
    }
    if (newNick != nick) setNick('d', deckId, newNick);
    if (haveImage) return setThumbnail(deckId, ts);
    return 0;
}

}  // namespace hal
