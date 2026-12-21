/**
 * @file main.cpp
 * @brief Entry point: help text and command dispatch.
 */
#include "common.hpp"
#include "audio/hph.hpp"
#include "cmd/card.hpp"
#include "cmd/cd.hpp"
#include "cmd/clone.hpp"
#include "cmd/deck.hpp"
#include "cmd/dev.hpp"
#include "cmd/me.hpp"
#include "cmd/session.hpp"
#include "cmd/vis.hpp"
#include "cmd/history.hpp"
#include "cmd/push.hpp"
#include "cmd/inspect.hpp"
#include "cmd/fp.hpp"
#include "cmd/grep.hpp"
#include "cmd/docs.hpp"
#include "cmd/udev.hpp"
#include "core/config.hpp"
#include "core/typo.hpp"
#include "core/ui.hpp"
#include "core/util.hpp"
#include "editor/server.hpp"
#include "net/auth.hpp"
#include "xl/xl.hpp"

namespace hal {

// ---- help + dispatch ----
static constexpr const char* HAL_VERSION = "0.9.0";

static void printHelp() {
    std::cout << "Hal " << HAL_VERSION << "\nXLoader " << xl::VERSION << "\n\n";
    std::cout <<
        "usage: hal <command> [<args>]\n"
        "\n"
        "These are the common hal commands:\n"
        "\n"
        "start a working area\n"
        "   cd [nick|title]               find a deck, sync it and cd into it (needs the shell function)\n"
        "   work [deck|card|nick]         cd into a local copy, without syncing\n"
        "   ok [deck|card|nick] [force]   clone/sync a deck into .hal-workspace/ and check it out\n"
        "   clone <deck url>              remix a deck with Castle's own remix (refused when the creator disabled remixes), audio comes along via HPH [dry] [--no-audio]\n"
        "   new -d [title]                create a deck, same as 'deck -n'\n"
        "   deck -n [title]               create a deck (asks title, description, nickname)\n"
        "\n"
        "work on the current deck\n"
        "   list -c                       list cards, like 'git status -s'\n"
        "   find -c <text>                find a card by title or nickname\n"
        "   new -c [nick] [-t title]      create a card, same as 'card -n'\n"
        "   card -n [nick] [-t title]     create a card\n"
        "   card -r [card] <title>        rename a card\n"
        "   rm -c [card] [-y]             delete a card\n"
        "\n"
        "record and share your work\n"
        "   status                        uncommitted changes and unpushed commits\n"
        "   grep [-a] <text>              search rules, text, tags and variables (-a = every local deck)\n"
        "   udev <thing>                  Castle's own API operations for testing: home, react, party, ...\n"
        "   docs [topic]                  Castle's docs offline: behaviors, rules, expressions, Lua API [-l list] [-s search]\n"
        "   diff                          show what changed since the last commit\n"
        "   commit -m <msg>               record your local edits\n"
        "   push [dry] [-y] [force]       send your commits to Castle\n"
        "   log [n|all]                   show commits of the current deck\n"
        "   revert <hash> [dry]           restore the deck to an earlier commit\n"
        "\n"
        "decks on Castle\n"
        "   list -d [-a]                  list decks: [count] [-new|-old|-az] [-v|-v:public|unlisted|private] [-a] [-page:n]\n"
        "   find -d <text>                find decks by nickname, title, description or #hashtag (partial ok; quote the #)\n"
        "   id <nick|title>               print the id of a deck\n"
        "   config -d <deck> [t|d|v|n|thumb ..] show or edit a deck's title, description, visibility, nickname, thumbnail\n"
        "   rm -d <deck> [-y]             delete a deck\n"
        "   publish | unlist | priv [<deck>] set visibility; deck = id, nickname or part of a title/description (asks if several; current deck if none)\n"
        "\n"
        "compare\n"
        "   fp -c <original> <deck>       similarity %  [-bp|-logic|..|-why <blueprint>]\n"
        "\n"
        "editor (WIP)\n"
        "   deploy [nick|title]           find and sync a deck, then serve the card editor at localhost:1234, or the next free easy port (also: serve)\n"
        "   ls -s                         running deploy sessions: number, deck, port\n"
        "   rm -s <number> | -a           stop a deploy session (or all)\n"
        "   xl [status|update|path]       XLoader: caches Castle's web player core from its CDN (updates itself, works offline; also: engine)\n"
        "\n"
        "account\n"
        "   login | logout | whoami\n"
        "   me                            hello, <user> + followers / following / decks counts\n"
        "\n"
        "<deck> and <card> take an id or a nickname.\n";
}

// every command a person is expected to type, for "The most similar command is ..."
static const std::vector<std::string> COMMANDS = {
    "cd", "work", "ok", "clone", "new", "deck", "list", "ls", "find", "id", "config", "rm", "fp", "status", "grep", "diff", "docs", "udev",
    "commit", "push", "log", "revert", "deploy", "xl", "audio", "login", "logout", "whoami", "me", "serve", "publish", "unlist", "priv", "help"};

static int notACommand(const std::string& cmd) {  // like git: say so, then offer the closest commands
    std::cerr << "hal: '" << cmd << "' is not a hal command. See 'hal --help'.\n";
    printSimilar(similarTo(cmd, COMMANDS));
    return 1;
}

static int dispatch(std::vector<std::string> a) {
    if (a.empty() || a[0] == "help" || a[0] == "-h" || a[0] == "--help") { printHelp(); return 0; }
    if (a[0] == "--version" || a[0] == "-v" || a[0] == "version") {
        std::cout << "Hal " << HAL_VERSION << "\nXLoader " << xl::VERSION << "\n";
        return 0;
    }
    std::string cmd = lowerStr(a[0]);
    a.erase(a.begin());
    auto flag = [&](size_t i, const char* s, const char* l) { return i < a.size() && (a[i] == s || a[i] == l); };

    if (cmd == "login") return login();
    if (cmd == "logout") { setToken(""); setConfigKey("username", ""); say("Logged out."); return 0; }
    if (cmd == "cd") return cdCmd(joinArgs(a));  // logs in itself: stdout is only the path
    if (cmd == "id") return idCmd(joinArgs(a));  // logs in itself: stdout is only the deck id
    if (cmd == "work" || cmd == "start") return workCmd(joinArgs(a));  // local only, no login needed
    if (cmd == "deploy" || cmd == "serve") {  // without a name it is local only, no login needed
        if (!a.empty() && a[0].rfind("-", 0) == 0) { usage("hal deploy [<nick|title>]"); return 129; }
        std::string q = trimStr(joinArgs(a));
        if (!q.empty()) {  // find and sync the deck like 'hal cd', then serve it
            fs::path dir = openDeck(q);
            if (dir.empty()) return 1;
            fs::current_path(dir);
        }
        return deployCmd();
    }
    if (cmd == "xl" || cmd == "xloader" || cmd == "engine") return xl::cmd(a);  // local cache of the Castle web player, no login needed
    auto hasFlag = [&](const char* sh, const char* lg) { for (auto& x : a) if (x == sh || x == lg) return true; return false; };
    if ((cmd == "list" || cmd == "ls") && hasFlag("-s", "--session")) return sessionsListCmd();  // local only
    if ((cmd == "rm" || cmd == "delete") && hasFlag("-s", "--session")) {  // local only: stop deploy sessions
        std::vector<std::string> rest;
        for (auto& x : a) if (x != "-s" && x != "--session") rest.push_back(x);
        return sessionsStopCmd(rest);
    }
    if (cmd == "status") return statusCmd();  // local only
    if (cmd == "diff") return diffCmd();
    if (cmd == "grep") return grepCmd(a);  // local only
    if (cmd == "udev") return udevCmd(a);  // needs login, never touches a deck
    if (cmd == "docs" || cmd == "doc") return docsCmd(a);  // local only, built-in Castle reference
    if (getToken().empty()) {  // first run: log in, then carry on (but report a mistyped command first)
        if (!similarTo(cmd, COMMANDS).empty()) return notACommand(cmd);
        if (login() != 0) return 1;
    }

    if (cmd == "me") return meCmd();
    if (cmd == "publish" || cmd == "unlist" || cmd == "priv" || cmd == "private") return visCmd(cmd == "private" ? "priv" : cmd, a);
    if (cmd == "whoami") { auto u = me(); if (!u) { fatal("not logged in"); return 128; } say(*u); return 0; }

    auto newCard = [&](size_t from) {
        std::string nick, title;
        for (size_t i = from; i < a.size(); i++) {
            if (a[i] == "-t" || a[i] == "--title") { if (i + 1 < a.size()) title = a[++i]; }
            else if (nick.empty()) nick = a[i];
        }
        return cardNewCmd(nick, title);
    };
    if (cmd == "new") {  // 'deck -n' and 'card -n' from one place
        if (flag(0, "-d", "--deck")) return deckNewCmd(joinArgs(a, 1));
        if (flag(0, "-c", "--card")) return newCard(1);
        usage("hal new -d [<title>]\n   or: hal new -c [<nickname>] [-t <title>]");
        return 129;
    }
    if (cmd == "deck") {
        if (flag(0, "-n", "--new")) return deckNewCmd(joinArgs(a, 1));
        usage("hal deck -n [<title>]");
        return 129;
    }
    if (cmd == "list" || cmd == "ls" || cmd == "find") {
        bool listing = cmd != "find", cards = false;
        ListOpts o;
        std::vector<std::string> words;
        for (auto& x : a) {
            if (x == "-c" || x == "--card") cards = true;
            else if (x == "-d" || x == "--deck") cards = false;
            else if (!takeListOpt(x, o, listing)) words.push_back(x);
        }
        if (listing) {
            if (!words.empty()) { usage("hal list (-d | -c) [<count>] [-a] [-new|-old|-az] [-v|-v:<public|unlisted|private>] [-page:<n>]"); return 129; }
            return cards ? cardsListCmd(o) : listDecksCmd(o);
        }
        if (words.empty()) { usage("hal find (-d | -c) <pattern | #tag> [-new|-old|-az] [-v|-v:<public|unlisted|private>] [-page:<n>]"); return 129; }
        return cards ? findCardsCmd(joinArgs(words), o) : findDecksCmd(joinArgs(words), o);
    }
    if (cmd == "fp") return fpCmd(a);
    if (cmd == "card") {
        if (flag(0, "-n", "--new")) {
            return newCard(1);
        }
        if (flag(0, "-r", "--rename")) { renameCardCmd("rename card " + joinArgs(a, 1)); return 0; }
        usage("hal card -n [<nickname>] [-t <title>]\n   or: hal card -r [<card>] <title>");
        return 129;
    }
    if (cmd == "ok" || cmd == "init") {
        std::string ref;
        bool force = false;
        for (auto& x : a) {
            std::string l = lowerStr(x);
            if (l == "force" || l == "-f" || l == "--force") force = true;
            else if (l == "--no-audio" || l == "no-audio" || l == "--no-local-audio") g_audioOverride = -1;
            else if (l == "--audio" || l == "--local-audio") g_audioOverride = 1;
            else if (ref.empty()) ref = x;
        }
        initCmd(ref, force);
        return 0;
    }
    if (cmd == "audio") return audioCmd(a);
    if (cmd == "clone" || cmd == "remix") return remixCmd("remix " + joinArgs(a));
    if (cmd == "config") return configCmd(a);
    if (cmd == "commit") return commitCmd(a);
    if (cmd == "push") { pushCmd("push " + joinArgs(a)); return 0; }
    if (cmd == "rm" || cmd == "delete") {
        bool yes = false, force = false;
        std::string ref;
        for (size_t i = 1; i < a.size(); i++) {
            std::string l = lowerStr(a[i]);
            if (l == "-y" || l == "--yes") yes = true;
            else if (l == "-f" || l == "--force") force = true;
            else if (ref.empty()) ref = a[i];
        }
        if (flag(0, "-d", "--deck")) { deleteDeckCmd(ref, yes); return 0; }
        if (flag(0, "-c", "--card")) { deleteCardCmd(ref, yes, force); return 0; }
        usage("hal rm -d <deck> [-y]\n   or: hal rm -c [<card>] [-y] [-f]");
        return 129;
    }
    if (cmd == "history" || cmd == "log") { historyCmd("history " + joinArgs(a)); return 0; }
    if (cmd == "revert") { revertCmd("revert " + joinArgs(a)); return 0; }
    // developer tools
    if (cmd == "schema") { schemaCmd("schema " + joinArgs(a)); return 0; }
    if (cmd == "cauldron") { cauldronCmd("cauldron " + joinArgs(a)); return 0; }

    return notACommand(cmd);
}

}  // namespace hal

using namespace hal;

int main(int argc, char** argv) {
    curl_global_init(CURL_GLOBAL_DEFAULT);
    int rc = 0;
    try {
        rc = dispatch(std::vector<std::string>(argv + 1, argv + argc));
    } catch (const std::exception& e) {
        std::string m = e.what(), l = lowerStr(m);
        fatal(m);
        if (l.find("auth") != std::string::npos || l.find("token") != std::string::npos || l.find("log in") != std::string::npos ||
            l.find("logged") != std::string::npos || l.find("unauthor") != std::string::npos)
            hint("your login may have expired, try 'hal login'");
        rc = 128;
    }
    curl_global_cleanup();
    return rc;
}
