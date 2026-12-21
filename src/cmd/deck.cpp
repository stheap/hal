/**
 * @file cmd/deck.cpp
 * @brief Deck commands: list, find, new, config, delete.
 */
#include "common.hpp"
#include "cmd/deck.hpp"
#include "cmd/thumb.hpp"
#include "core/config.hpp"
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
    if (ok) { std::error_code ec; fs::remove(configDir() / "decks-cache.json", ec); setNick('d', deckId, ""); say("Deleted deck " + name + " (was " + deckId + ")."); }
    else { warning("no confirmation from server"); hint("check with 'hal list -d'"); }
}

// ---- decks: list / find / new ----
// recent_edited, newest first. Castle returns at most 100 a call, so older ones are fetched by date.
// Speed: your user id is remembered (no 'me' request per command), a page is only as big as needed, and a
// full listing is checked against ~/.hal/decks-cache.json: once a page matches the cache exactly (same ids and
// lastModified) the older decks come from the cache, so a repeat 'hal list -d -a' is one request, not one per
// 100 decks. Edited and new decks always move to the top, so they are never missed; a deck deleted elsewhere
// can linger for up to an hour (HAL_NO_DECK_CACHE=1 skips the cache, 'hal rm -d' clears it).
static fs::path deckCachePath() { return configDir() / "decks-cache.json"; }
static const long DECK_CACHE_TRUST = 3600;

static std::string myUserId() {
    std::string tag = std::to_string(std::hash<std::string>{}(getToken()));
    json c = readConfig();
    if (c.is_object() && str(c, "meTag") == tag && !str(c, "meId").empty()) return str(c, "meId");
    json m = api("query { me { userId username } }")["data"]["me"];
    std::string id = str(m, "userId");
    if (!id.empty()) { setConfigKey("meId", id); setConfigKey("meTag", tag); }
    return id;
}

json fetchDecks(int limit) {
    std::string uid = myUserId();
    const bool useCache = limit > 100 && !std::getenv("HAL_NO_DECK_CACHE");
    json cached = json::array();
    std::map<std::string, std::string> known;  // deckId -> lastModified, as cached
    long now = (long)std::time(nullptr), fullAt = 0;
    if (useCache) {
        try {
            json c = readJsonFile(deckCachePath());
            if (c.is_object() && str(c, "user") == uid && c.contains("decks") && c["decks"].is_array()) {
                cached = c["decks"];
                fullAt = c.contains("full") && c["full"].is_number() ? c["full"].get<long>() : 0;
                for (auto& d : cached) known[str(d, "deckId")] = str(d, "lastModified");
            }
        } catch (...) {}
    }
    const bool trust = !cached.empty() && now - fullAt < DECK_CACHE_TRUST;

    json out = json::array();
    std::set<std::string> seen;
    std::string before;
    bool reachedEnd = false, fromCache = false;
    while ((int)out.size() < limit) {
        const int n = std::min(100, limit - (int)out.size());
        std::string cursor = before.empty() ? "" : ", lastModifiedBefore: " + json(before).dump();
        json r = api("query($userId: ID!) { decksForUser(userId: $userId, limit: " + std::to_string(n) + ", filter: recent_edited" + cursor +
                     ") { deckId title caption visibility lastModified cards { cardId } } }", {{"userId", uid}});
        json batch = r["data"]["decksForUser"];
        if (!batch.is_array() || batch.empty()) { reachedEnd = true; break; }
        size_t fresh = 0;
        bool same = trust && (int)batch.size() == n;
        for (auto& d : batch) {
            std::string id = str(d, "deckId");
            if (seen.insert(id).second) { out.push_back(d); fresh++; }
            auto it = known.find(id);
            if (it == known.end() || it->second != str(d, "lastModified")) same = false;
        }
        if (same && fresh) {  // this page is exactly what we listed last time: the older decks are cached too
            for (auto& d : cached)
                if (seen.insert(str(d, "deckId")).second) out.push_back(d);
            reachedEnd = fromCache = true;
            break;
        }
        before = str(batch.back(), "lastModified");
        if (!fresh || (int)batch.size() < n || before.empty()) { reachedEnd = true; break; }
    }
    if (useCache && reachedEnd) {  // only a complete list is worth keeping
        try { writeFileText(deckCachePath(), json{{"user", uid}, {"full", fromCache ? fullAt : now}, {"decks", out}}.dump() + "\n"); } catch (...) {}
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

// visibility of a deck: public | unlisted | private (a missing value means private)
static std::string visOf(const json& d) {
    std::string v = lowerStr(str(d, "visibility"));
    return v.empty() ? "private" : v;
}

// -v:<vis> keeps only those decks; -v groups public, then unlisted, then private (stable inside a group)
static void applyVis(std::vector<json>& v, const ListOpts& o) {
    if (!o.visFilter.empty())
        v.erase(std::remove_if(v.begin(), v.end(), [&](const json& d) {
            return std::find(o.visFilter.begin(), o.visFilter.end(), visOf(d)) == o.visFilter.end();
        }), v.end());
    if (o.visSort)
        std::stable_sort(v.begin(), v.end(), [](const json& x, const json& y) {
            auto rank = [](const json& d) { std::string t = visOf(d); return t == "public" ? 0 : t == "unlisted" ? 1 : 2; };
            return rank(x) < rank(y);
        });
}

// the #hashtags of a text, lowercase and without the '#'
static std::vector<std::string> hashtagsOf(const std::string& s) {
    std::vector<std::string> out;
    for (size_t i = 0; i < s.size(); i++) {
        if (s[i] != '#') continue;
        size_t j = i + 1;
        while (j < s.size() && (std::isalnum((unsigned char)s[j]) || s[j] == '_' || (unsigned char)s[j] >= 0x80)) j++;
        if (j > i + 1) out.push_back(lowerStr(s.substr(i + 1, j - i - 1)));
        i = j - 1;
    }
    return out;
}

static void sortDecks(std::vector<json>& v, ListOpts::Sort sort) {
    if (sort == ListOpts::OLD) std::reverse(v.begin(), v.end());
    if (sort == ListOpts::AZ)
        std::stable_sort(v.begin(), v.end(), [](const json& x, const json& y) { return nameBefore(str(x, "title"), str(y, "title")); });
}

// hal list -d [N] [-a] [-new|-old|-az] [-page:N]   (newest 5 by default)
int listDecksCmd(const ListOpts& o) {
    size_t size = o.size(5);
    bool first = o.sort == ListOpts::NEW && !o.all && !o.paged && o.visFilter.empty() && !o.visSort;  // one request is enough
    json decks = fetchDecks(first ? (int)size : 1000000);
    if (!decks.is_array() || decks.empty()) { return 0; }
    std::vector<json> v(decks.begin(), decks.end());
    sortDecks(v, o.sort);
    applyVis(v, o);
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
    // '#tag' or 'tag:tag' searches hashtags (partial ok); several words must all appear somewhere
    std::string tag, lq = lowerStr(q);
    if (q[0] == '#') tag = lowerStr(trimStr(q.substr(1)));
    else if (lq.rfind("tag:", 0) == 0) tag = trimStr(lq.substr(4));
    if (!tag.empty() && tag[0] == '#') tag = tag.substr(1);
    std::vector<std::string> terms;
    { std::istringstream ws(lq); for (std::string t; ws >> t;) terms.push_back(t); }
    if (decks.is_array())
        for (auto& d : decks) {
            std::string id = str(d, "deckId"), nick = getNick('d', id), title = str(d, "title"), cap = str(d, "caption");
            int rank = 9;
            if (id == q || (!nick.empty() && lowerStr(nick) == lowerStr(q))) rank = 0;
            else if (!nick.empty() && contains(nick, q)) rank = 1;
            else if (lowerStr(title) == lowerStr(q)) rank = 2;
            else if (contains(title, q)) rank = 3;
            else if (contains(cap, q)) rank = 4;
            if (!tag.empty()) {
                for (auto& t : hashtagsOf(title + " " + cap)) {
                    if (t == tag) rank = std::min(rank, 2);
                    else if (t.rfind(tag, 0) == 0) rank = std::min(rank, 3);
                }
            } else if (rank == 9 && terms.size() > 1) {
                std::string all = lowerStr(nick + " " + title + " " + cap);
                bool every = true;
                for (auto& t : terms) if (all.find(t) == std::string::npos) { every = false; break; }
                if (every) rank = 5;
            }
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
    applyVis(v, o);
    if (v.empty()) return 1;
    printDecks(pageOf(v, o, o.size(100)));
    pageFooter(v.size(), o, o.size(100));
    return 0;
}

// hal deck -n [title]
int deckNewCmd(const std::string& presetTitle) {
    std::string title = trimStr(presetTitle), caption, nick;
    if (title.empty() && !ask("Title", title)) return 1;
    if (!ask("Description (optional)", caption, false)) return 1;
    for (;;) {
        if (!ask("Nickname (optional)", nick, false)) return 1;
        if (!nick.empty() && !nickOwner('d', nick).empty()) { error("nickname '" + nick + "' already exists"); continue; }
        break;
    }
    if (!confirm("Create this deck")) return 1;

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
        if (!confirm("Make this deck public")) return 1;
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
