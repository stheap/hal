/**
 * @file cmd/udev.cpp
 * @brief hal udev: use the app's GraphQL operations as the app does, as a testing tool.
 *
 * Every operation here is one Castle's own app sends (names and variables from the app bundle; the field
 * sets were checked against the live API). Reading is free; react, party, bookmark, follow and comment
 * change your real account, so they only run when asked for by name.
 */
#include "cmd/udev.hpp"

#include <random>

#include "core/ui.hpp"
#include "core/util.hpp"
#include "net/api.hpp"

namespace hal {
namespace {

constexpr const char* USAGE =
    "hal udev <thing>\n"
    "   home [-n N] [--rows]           your For You feed as deck urls (--rows: every row of the home screen)\n"
    "   feed <feedId> [-n N]           any feed: for_you, trending, jump_back_in_v2, tag:art ...\n"
    "   react <deck> [reaction] [--off]   toggle a reaction on a deck (default: fire)\n"
    "   friends                        friends playing right now\n"
    "   search <text> [-n N]           people and decks matching a search\n"
    "   deck <deck>                    title, creator, plays, reactions\n"
    "   comments <deck> [-n N]         top comments on a deck\n"
    "   notifs [-n N]                  your notifications\n"
    "   user <name>                    a profile's id and follower counts\n"
    "   playlists [user]               a user's playlists (default: yours)\n"
    "   playlist <id> [-n N]           the decks in a playlist\n"
    "   party                          your parties\n"
    "   party new <user>...            start a party\n"
    "   party show|accept|leave <id>   look at, accept the invite to, or leave a party\n"
    "   party invite <id> <user>...    invite people\n"
    "   party send <id> <deck> <text>  send a deck into a party chat\n"
    "   bookmark <deck>                add a deck to your bookmarks\n"
    "   follow <user>                  follow or unfollow a user (it toggles)\n"
    "   comment <deck> <text>          comment on a deck\n"
    "   q '<graphql>' ['<vars json>']  run any query or mutation and print the reply";

json call(const std::string& q, json vars = json::object()) {
    json j = apiSoft(q, vars);
    if (hasErrors(j)) throw std::runtime_error(firstError(j));
    return j["data"];
}

std::string deckLine(const json& d) {
    std::string title = d.value("title", ""), user;
    if (d.contains("creator") && d["creator"].is_object()) user = d["creator"].value("username", "");
    std::string line = deckUrl(d.value("deckId", ""));
    if (!title.empty()) line += "  " + title;
    if (!user.empty()) line += paint("2", "  @" + user);
    return line;
}

void printDecks(const json& decks) {
    if (!decks.is_array() || decks.empty()) { info("nothing in this feed"); return; }
    for (auto& d : decks) std::cout << deckLine(d) << "\n";
}

std::string deckArg(const std::string& s) {
    std::string id = deckIdFromText(s);
    return id.empty() ? s : id;
}

std::string userIdOf(std::string name) {
    if (!name.empty() && name[0] == '@') name.erase(0, 1);
    json d = call("query($u: String!) { userForUsername(username: $u) { userId username } }", {{"u", name}});
    if (!d["userForUsername"].is_object()) throw std::runtime_error("no user named '" + name + "'");
    return d["userForUsername"].value("userId", "");
}

std::string randomId() {
    static std::mt19937_64 g{std::random_device{}()};
    static const char* hex = "0123456789abcdef";
    std::string s;
    for (int i = 0; i < 16; i++) s += hex[g() % 16];
    return s;
}

bool takeInt(const std::vector<std::string>& a, size_t& i, int& out) {
    if ((a[i] == "-n" || a[i] == "--limit") && i + 1 < a.size()) { out = std::max(1, atoi(a[++i].c_str())); return true; }
    return false;
}

const char* DECK_FIELDS = "deckId title creator { username }";

int home(const std::vector<std::string>& a) {
    int n = 10;
    bool rows = false;
    for (size_t i = 0; i < a.size(); i++) {
        if (takeInt(a, i, n)) continue;
        if (a[i] == "--rows") rows = true;
        else { error("unknown option '" + a[i] + "'"); return 129; }
    }
    if (!rows) {
        json d = call(std::string("query($n: Int) { paginateFeed(feedId: \"for_you\", limit: $n) { ") + DECK_FIELDS + " } }", {{"n", n}});
        printDecks(d["paginateFeed"]);
        return 0;
    }
    json d = call(std::string("query { exploreFeeds(apiVersion: 13, hubPanelSpecVersion: 2, numInitialRows: 20, numInitialColumns: ") +
                  std::to_string(n) + ") { title feedId decks { " + DECK_FIELDS + " } } }");
    for (auto& row : d["exploreFeeds"]) {
        if (!row.contains("decks") || !row["decks"].is_array() || row["decks"].empty()) continue;
        std::cout << paint("1;36", row.value("title", "")) << paint("2", "  " + row.value("feedId", "")) << "\n";
        printDecks(row["decks"]);
        std::cout << "\n";
    }
    return 0;
}

int feed(const std::vector<std::string>& a) {
    int n = 10;
    std::string id;
    for (size_t i = 0; i < a.size(); i++) {
        if (takeInt(a, i, n)) continue;
        if (id.empty()) id = a[i];
        else { error("unexpected '" + a[i] + "'"); return 129; }
    }
    if (id.empty()) { usage("hal udev feed <feedId> [-n N]"); return 129; }
    json d = call(std::string("query($f: ID!, $n: Int) { paginateFeed(feedId: $f, limit: $n) { ") + DECK_FIELDS + " } }", {{"f", id}, {"n", n}});
    printDecks(d["paginateFeed"]);
    return 0;
}

int react(const std::vector<std::string>& a) {
    std::string deck, reaction = "fire";
    bool on = true;
    int pos = 0;
    for (auto& s : a) {
        if (s == "--off") on = false;
        else if (pos++ == 0) deck = deckArg(s);
        else reaction = s;
    }
    if (deck.empty()) { usage("hal udev react <deck> [reaction] [--off]"); return 129; }
    json d = call("mutation($d: ID!, $r: ID!, $e: Boolean!) { toggleReaction(deckId: $d, reactionId: $r, enabled: $e) { reactionId count isCurrentUserToggled } }",
                  {{"d", deck}, {"r", reaction}, {"e", on}});
    say(std::string(on ? "Reacted" : "Removed reaction") + " " + reaction + " on " + deckUrl(deck));
    for (auto& r : d["toggleReaction"])
        std::cout << "  " << r.value("reactionId", "") << "  " << (r.contains("count") ? r["count"].dump() : "0")
                  << (r.value("isCurrentUserToggled", false) ? "  (you)" : "") << "\n";
    return 0;
}

int friends() {
    json d = call("query { friendsPlayingNow { user { username } nowPlaying { deckId sessionId deck { title } } } }");
    if (!d["friendsPlayingNow"].is_array() || d["friendsPlayingNow"].empty()) { info("no friends are playing right now"); return 0; }
    for (auto& f : d["friendsPlayingNow"]) {
        std::string who = f["user"].value("username", "?");
        const json& np = f["nowPlaying"];
        std::string id = np.is_object() ? np.value("deckId", "") : "";
        std::string title = np.is_object() && np["deck"].is_object() ? np["deck"].value("title", "") : "";
        std::cout << "@" << who << "  " << (id.empty() ? "" : deckUrl(id)) << (title.empty() ? "" : "  " + title) << "\n";
    }
    return 0;
}

int party(const std::vector<std::string>& a) {
    std::string sub = a.empty() ? "list" : a[0];
    std::vector<std::string> r(a.begin() + (a.empty() ? 0 : 1), a.end());
    if (sub == "list" || sub == "ls") {
        json d = call("query { parties(limit: 30) { parties { partyId name } } }");
        const json& ps = d["parties"]["parties"];
        if (!ps.is_array() || ps.empty()) { info("no parties"); return 0; }
        for (auto& p : ps) std::cout << p.value("partyId", "") << "  " << p.value("name", "") << "\n";
        return 0;
    }
    if (sub == "new" || sub == "create") {
        if (r.empty()) { usage("hal udev party new <user>..."); return 129; }
        json ids = json::array();
        for (auto& u : r) ids.push_back(userIdOf(u));
        json d = call("mutation($u: [ID]!) { createParty(userIds: $u) { partyId } }", {{"u", ids}});
        say("Started party " + d["createParty"].value("partyId", ""));
        return 0;
    }
    if (r.empty()) { usage("hal udev party " + sub + " <partyId> ..."); return 129; }
    const std::string id = r[0];
    if (sub == "show") {
        json d = call("query($p: ID!) { party(partyId: $p) { partyId name invitedUsers { username } } usersForParty(partyId: $p) { username } }", {{"p", id}});
        const json& p = d["party"];
        if (!p.is_object()) { error("no party " + id); return 1; }
        std::cout << paint("1;36", p.value("name", id)) << "\n  members:";
        for (auto& u : d["usersForParty"]) std::cout << " @" << u.value("username", "");
        std::cout << "\n";
        if (p["invitedUsers"].is_array() && !p["invitedUsers"].empty()) {
            std::cout << "  invited:";
            for (auto& u : p["invitedUsers"]) std::cout << " @" << u.value("username", "");
            std::cout << "\n";
        }
        return 0;
    }
    if (sub == "accept") { call("mutation($p: ID!) { acceptPartyInvite(partyId: $p) }", {{"p", id}}); say("Joined party " + id); return 0; }
    if (sub == "leave") { call("mutation($p: ID!) { leaveParty(partyId: $p) }", {{"p", id}}); say("Left party " + id); return 0; }
    if (sub == "invite") {
        if (r.size() < 2) { usage("hal udev party invite <partyId> <user>..."); return 129; }
        json ids = json::array();
        for (size_t i = 1; i < r.size(); i++) ids.push_back(userIdOf(r[i]));
        call("mutation($p: ID!, $u: [ID]!) { inviteToParty(partyId: $p, userIds: $u) }", {{"p", id}, {"u", ids}});
        say("Invited " + std::to_string(ids.size()) + " to " + id);
        return 0;
    }
    if (sub == "send") {
        if (r.size() < 3) { usage("hal udev party send <partyId> <deck> <text>"); return 129; }
        call("mutation($p: ID!, $m: String!, $c: ID!, $d: ID!) { sendDeckMessageToParty(partyId: $p, message: $m, clientChatMessageId: $c, deckId: $d) { chatMessageId } }",
             {{"p", id}, {"m", joinArgs(r, 2)}, {"c", randomId()}, {"d", deckArg(r[1])}});
        say("Sent to party " + id);
        return 0;
    }
    error("unknown party command '" + sub + "'");
    return 129;
}

// ---- reading: search, deck, comments, notifs, user, playlists ----

int search(const std::vector<std::string>& a) {
    int n = 8;
    std::string text;
    for (size_t i = 0; i < a.size(); i++) {
        if (takeInt(a, i, n)) continue;
        text += (text.empty() ? "" : " ") + a[i];
    }
    if (text.empty()) { usage("hal udev search <text> [-n N]"); return 129; }
    json d = call(std::string("query($t: String!) { exploreSearch(text: $t) { users { userId username } decks { ") + DECK_FIELDS + " } } }", {{"t", text}});
    const json& r = d["exploreSearch"];
    int shown = 0;
    if (r["users"].is_array() && !r["users"].empty()) {
        std::cout << paint("1;36", "people") << "\n";
        for (auto& u : r["users"]) { if (shown++ >= n) break; std::cout << "  @" << u.value("username", "") << paint("2", "  " + u.value("userId", "")) << "\n"; }
    }
    if (r["decks"].is_array() && !r["decks"].empty()) {
        std::cout << paint("1;36", "decks") << "\n";
        shown = 0;
        for (auto& dk : r["decks"]) { if (shown++ >= n) break; std::cout << "  " << deckLine(dk) << "\n"; }
    }
    if (!r["users"].is_array() || (r["users"].empty() && (!r["decks"].is_array() || r["decks"].empty()))) info("nothing found");
    return 0;
}

int deckInfo(const std::vector<std::string>& a) {
    if (a.empty()) { usage("hal udev deck <deck>"); return 129; }
    std::string id = deckArg(a[0]);
    json d = call("query($d: ID!) { deck(deckId: $d) { deckId title caption visibility lastModified playCount creator { username } reactions { reactionId count isCurrentUserToggled } } }", {{"d", id}});
    const json& k = d["deck"];
    if (!k.is_object()) { error("no deck " + id); return 1; }
    std::cout << paint("1;36", k.value("title", "").empty() ? id : k.value("title", "")) << "\n  " << deckUrl(id) << "\n";
    if (k["creator"].is_object()) std::cout << "  by @" << k["creator"].value("username", "") << "\n";
    std::cout << "  " << k.value("visibility", "?") << ", modified " << k.value("lastModified", "?") << ", "
              << (k.contains("playCount") && k["playCount"].is_number() ? k["playCount"].dump() : "0") << " plays\n";
    if (!k.value("caption", "").empty()) std::cout << "  " << k.value("caption", "") << "\n";
    for (auto& r : k["reactions"])
        std::cout << "  " << r.value("reactionId", "") << " " << (r.contains("count") ? r["count"].dump() : "0") << (r.value("isCurrentUserToggled", false) ? "  (you)" : "") << "\n";
    return 0;
}

int comments(const std::vector<std::string>& a) {
    int n = 10;
    std::string deck;
    for (size_t i = 0; i < a.size(); i++) {
        if (takeInt(a, i, n)) continue;
        if (deck.empty()) deck = deckArg(a[i]);
    }
    if (deck.empty()) { usage("hal udev comments <deck> [-n N]"); return 129; }
    json d = call("query($d: ID!, $n: Int) { commentsV2(deckId: $d, rankingType: hot, limit: $n) { comments { commentId body fromUser { username } } } }", {{"d", deck}, {"n", n}});
    const json& c = d["commentsV2"]["comments"];
    if (!c.is_array() || c.empty()) { info("no comments"); return 0; }
    for (auto& m : c) std::cout << paint("33", "@" + (m["fromUser"].is_object() ? m["fromUser"].value("username", "?") : std::string("?"))) << "  " << m.value("body", "") << "\n";
    return 0;
}

int notifs(const std::vector<std::string>& a) {
    int n = 15;
    for (size_t i = 0; i < a.size(); i++) if (!takeInt(a, i, n)) { error("unexpected '" + a[i] + "'"); return 129; }
    json d = call("query($n: Int) { notificationsV3(limit: $n, apiVersion: 2) { badgeCount notifications { type createdTime body } } }", {{"n", n}});
    const json& r = d["notificationsV3"];
    for (auto& m : r["notifications"]) {
        std::string text;  // body.message is a list of {userId, username} and {text} pieces
        if (m["body"].is_object() && m["body"]["message"].is_array())
            for (auto& part : m["body"]["message"]) text += part.contains("username") ? "@" + part.value("username", "") : part.value("text", "");
        if (text.empty() && m["body"].is_object() && m["body"]["data"].is_object()) text = m["body"]["data"].value("pushMessageAndroid", m.value("type", ""));
        std::string when = m.value("createdTime", "").substr(0, 16);
        std::replace(when.begin(), when.end(), 'T', ' ');
        std::cout << paint("2", when) << "  " << text << "\n";
    }
    return 0;
}

int userInfo(const std::vector<std::string>& a) {
    if (a.empty()) { usage("hal udev user <name>"); return 129; }
    std::string name = a[0];
    if (!name.empty() && name[0] == '@') name.erase(0, 1);
    json d = call("query($u: String!) { userForUsername(username: $u) { userId username followersCount followingCount } }", {{"u", name}});
    const json& u = d["userForUsername"];
    if (!u.is_object()) { error("no user named '" + name + "'"); return 1; }
    std::cout << paint("1;36", "@" + u.value("username", "")) << paint("2", "  " + u.value("userId", "")) << "\n  "
              << u["followersCount"].dump() << " followers, following " << u["followingCount"].dump() << "\n";
    return 0;
}

int playlists(const std::vector<std::string>& a) {
    std::string who = a.empty() ? "" : a[0];
    std::string uid;
    if (who.empty()) uid = call("query { me { userId } }")["me"].value("userId", "");
    else if (std::all_of(who.begin(), who.end(), ::isdigit)) uid = who;
    else uid = userIdOf(who);
    json d = call("query($u: ID!) { playlistsForUser(userId: $u, limit: 30) { items { playlistId title } } }", {{"u", uid}});
    const json& it = d["playlistsForUser"]["items"];
    if (!it.is_array() || it.empty()) { info("no playlists"); return 0; }
    for (auto& p : it) std::cout << p.value("playlistId", "") << "  " << p.value("title", "") << "\n";
    return 0;
}

int playlist(const std::vector<std::string>& a) {
    int n = 10;
    std::string id;
    for (size_t i = 0; i < a.size(); i++) {
        if (takeInt(a, i, n)) continue;
        if (id.empty()) id = a[i];
    }
    if (id.empty()) { usage("hal udev playlist <playlistId> [-n N]"); return 129; }
    json d = call("query($p: ID!, $n: Int) { paginatePlaylist(playlistId: $p, limit: $n) { items { deckId deck { title creator { username } } } } }", {{"p", id}, {"n", n}});
    json decks = json::array();
    for (auto& it : d["paginatePlaylist"]["items"]) {  // an item is a deck id with its deck inside
        json k = it["deck"].is_object() ? it["deck"] : json::object();
        k["deckId"] = it.value("deckId", "");
        decks.push_back(k);
    }
    printDecks(decks);
    return 0;
}

}  // namespace

int udevCmd(const std::vector<std::string>& a) {
    if (a.empty() || a[0] == "-h" || a[0] == "--help" || a[0] == "help") { std::cout << USAGE << "\n"; return a.empty() ? 129 : 0; }
    const std::string sub = a[0];
    std::vector<std::string> r(a.begin() + 1, a.end());
    try {
        if (sub == "home") return home(r);
        if (sub == "feed") return feed(r);
        if (sub == "react") return react(r);
        if (sub == "friends") return friends();
        if (sub == "party") return party(r);
        if (sub == "search") return search(r);
        if (sub == "deck") return deckInfo(r);
        if (sub == "comments") return comments(r);
        if (sub == "notifs" || sub == "notifications") return notifs(r);
        if (sub == "user") return userInfo(r);
        if (sub == "playlists") return playlists(r);
        if (sub == "playlist") return playlist(r);
        if (sub == "bookmark") {
            if (r.empty()) { usage("hal udev bookmark <deck>"); return 129; }
            call("mutation($d: ID!) { addDeckToBookmarksPlaylist(deckId: $d) }", {{"d", deckArg(r[0])}});
            say("Bookmarked " + deckUrl(deckArg(r[0])));
            return 0;
        }
        if (sub == "follow") {
            if (r.empty()) { usage("hal udev follow <user>"); return 129; }
            json d = call("mutation($u: ID!) { toggleFollowUser(userId: $u) { username } }", {{"u", userIdOf(r[0])}});
            const json& u = d["toggleFollowUser"];
            say("Toggled following @" + u.value("username", r[0]));
            return 0;
        }
        if (sub == "comment") {
            if (r.size() < 2) { usage("hal udev comment <deck> <text>"); return 129; }
            call("mutation($d: ID!, $m: String!) { addDeckComment2(deckId: $d, message: $m) { commentId } }", {{"d", deckArg(r[0])}, {"m", joinArgs(r, 1)}});
            say("Commented on " + deckUrl(deckArg(r[0])));
            return 0;
        }
        if (sub == "q") {
            if (r.empty()) { usage("hal udev q '<graphql>' ['<vars json>']"); return 129; }
            json vars = r.size() > 1 ? json::parse(r[1]) : json::object();
            json j = apiSoft(r[0], vars);
            std::cout << j.dump(2) << "\n";
            return hasErrors(j) ? 1 : 0;
        }
    } catch (const std::exception& e) {
        fatal(e.what());
        return 1;
    }
    error("unknown udev command '" + sub + "'");
    std::cout << USAGE << "\n";
    return 129;
}

}  // namespace hal
