/**
 * @file repo/history.cpp
 * @brief Local commits and what they change.
 */
#include "common.hpp"
#include "core/config.hpp"
#include "core/files.hpp"
#include "core/ui.hpp"
#include "core/util.hpp"
#include "repo/history.hpp"
#include "repo/workspace.hpp"

namespace hal {

// ===================== commit history: history / revert =====================
// <deck>/.hal/history.json   one entry per commit: hash, time, kind, summary, snapshot (what Castle has afterwards)
// <deck>/.hal/objects/<hash> the scene / variable contents the snapshots point at (shared between commits)

fs::path objPath(const fs::path& dir, const std::string& name) { return dir / ".hal" / "objects" / name; }

std::string fmtTime(long long t) {
    time_t tt = (time_t)t;
    struct tm tmv;
    localtime_r(&tt, &tmv);
    char b[40];
    strftime(b, sizeof b, "%a %b %e %H:%M:%S %Y %z", &tmv);
    return b;
}

// A tree is {"deck": {title, caption, visibility, variablesHash}, "cards": {id: {title, sceneHash}}}.
// History entries with "pushed": false are local commits; "changed" lists what each one touched.
json readHistory(const fs::path& dir) {
    json h = readJsonFile(dir / ".hal" / "history.json");
    return h.is_array() ? h : json::array();
}
bool isUnpushed(const json& e) { return !e.value("pushed", true); }
size_t aheadCount(const json& hist) { return std::count_if(hist.begin(), hist.end(), isUnpushed); }

// what Castle has, according to the last clone / sync / push
json remoteTree(const json& state) {
    json sd = state.value("deck", json::object());
    json t = {{"deck", {{"title", str(sd, "title")}, {"caption", str(sd, "caption")},
                        {"visibility", lowerStr(str(sd, "visibility"))}, {"variablesHash", str(sd, "variablesHash")}}},
              {"cards", json::object()}};
    json cards = state.value("cards", json::object());
    for (auto it = cards.begin(); it != cards.end(); ++it)
        t["cards"][it.key()] = {{"title", str(it.value(), "title")}, {"sceneHash", str(it.value(), "sceneHash")}};
    return t;
}

// HEAD: Castle's tree with every unpushed commit applied on top
json headTree(const json& state, const json& hist) {
    json t = remoteTree(state);
    for (auto& e : hist) {
        if (!isUnpushed(e)) continue;
        const json& snap = e["snapshot"];
        const json& ch = e["changed"];
        if (ch.value("deck", false))
            for (const char* k : {"title", "caption", "visibility"}) t["deck"][k] = str(snap, k);
        if (ch.value("vars", false)) t["deck"]["variablesHash"] = str(snap, "variablesHash");
        for (auto& c : ch["cards"]) {
            std::string cid = c.get<std::string>();
            if (t["cards"].contains(cid)) t["cards"][cid] = snap["cards"][cid];  // skips cards deleted since
        }
    }
    return t;
}

Diff diffWorking(const fs::path& dir, const json& deck, json& tree) {
    Diff d;
    json& td = tree["deck"];
    if (str(deck, "title") != str(td, "title") || str(deck, "caption") != str(td, "caption") ||
        lowerStr(str(deck, "visibility")) != str(td, "visibility")) {
        d.deck = true;
        td["title"] = str(deck, "title");
        td["caption"] = str(deck, "caption");
        td["visibility"] = lowerStr(str(deck, "visibility"));
        d.lines.push_back("deck info");
    }
    if (deck.contains("variables") && deck["variables"].is_array()) {
        std::string vh = fnv64(deck["variables"].dump());
        if (vh != str(td, "variablesHash")) { d.vars = true; td["variablesHash"] = vh; d.lines.push_back("variables"); }
    }
    json ids = deck.value("cards", json::array());
    for (auto& x : ids) {
        if (!x.is_string()) continue;
        std::string cid = safeSeg(x.get<std::string>());
        if (!tree["cards"].contains(cid)) continue;
        fs::path cdir = dir / "cards" / cid;
        json cj = readJsonFile(cdir / "card.json");
        json& tc = tree["cards"][cid];
        std::string title = cj.is_object() ? str(cj, "title") : str(tc, "title"), text;
        bool titleChg = title != str(tc, "title"), sceneChg = false, hasScene = readFileText(cdir / "scene.json", text);
        std::string sh = hasScene ? fnv64(normScene(text, "cards/" + cid + "/scene.json")) : "";
        if (hasScene) sceneChg = sh != str(tc, "sceneHash");
        if (!titleChg && !sceneChg) continue;
        std::string name = title.empty() ? cid : title;
        if (!hasScene) { warning("skipping card without scene data: " + name); continue; }
        tc = {{"title", title}, {"sceneHash", sh}};
        d.cards.push_back(cid);
        d.lines.push_back("card " + name + " (" + (sceneChg && titleChg ? "scene + title" : sceneChg ? "scene" : "title") + ")");
    }
    return d;
}

void keepBaseScenes(const fs::path& dir, const json& state) {
    json cards = state.value("cards", json::object());
    for (auto it = cards.begin(); it != cards.end(); ++it) {
        std::string want = str(it.value(), "sceneHash"), text;
        std::error_code ec;
        if (want.empty() || fs::exists(objPath(dir, want), ec)) continue;
        if (!readFileText(dir / "cards" / safeSeg(it.key()) / "scene.json", text)) continue;
        try {
            std::string norm = normScene(text, "scene");
            if (fnv64(norm) == want) writeFileText(objPath(dir, want), norm);
        } catch (...) {}
    }
}

void saveHistory(const fs::path& dir, const json& hist) {
    writeFileText(dir / ".hal" / "history.json", hist.dump(1) + "\n");
}

// appends an entry to the history and returns its hash
static std::string addEntry(const fs::path& dir, json& hist, const std::string& deckId, json entry) {
    long long now = (long long)time(nullptr);
    std::string h = fnv64(deckId + std::to_string(now) + std::to_string(hist.size()) + entry.dump());
    entry["hash"] = h;
    entry["time"] = now;
    entry["author"] = str(readConfig(), "username");
    hist.push_back(entry);
    saveHistory(dir, hist);
    return h;
}

static json snapshotOf(const json& tree) {
    json s = tree["deck"];
    s["cards"] = tree["cards"];
    return s;
}

// the initial entry after a clone: what Castle has, already "pushed"
void recordHistory(const fs::path& dir, const std::string& kind, const std::string& message, const json& summary) {
    json state = readJsonFile(dir / ".hal" / "state.json");
    json deck = readJsonFile(dir / "deck.json");
    if (!state.is_object() || !deck.is_object()) return;
    json tree = remoteTree(state);
    for (auto it = tree["cards"].begin(); it != tree["cards"].end(); ++it) {
        std::string sh = str(it.value(), "sceneHash"), text;
        if (!sh.empty() && readFileText(dir / "cards" / safeSeg(it.key()) / "scene.json", text))
            writeFileText(objPath(dir, sh), normScene(text, "scene"));
    }
    if (deck.contains("variables") && deck["variables"].is_array())
        writeFileText(objPath(dir, "v" + fnv64(deck["variables"].dump())), deck["variables"].dump());
    json hist = readHistory(dir);
    addEntry(dir, hist, str(deck, "deckId"), {{"kind", kind}, {"message", message}, {"summary", summary}, {"snapshot", snapshotOf(tree)}});
}

// records the working files as a local commit; false when there is nothing to record
bool commitDeck(const fs::path& dir, const std::string& message) {
    json deck = readJsonFile(dir / "deck.json");
    json state = readJsonFile(dir / ".hal" / "state.json");
    if (!deck.is_object()) throw std::runtime_error("deck.json is missing or broken");
    if (!state.is_object()) state = json::object();
    json hist = readHistory(dir);
    json tree = headTree(state, hist);
    Diff d = diffWorking(dir, deck, tree);
    if (d.empty()) { say("nothing to commit, working deck clean"); return false; }

    // keep the committed contents: push sends these, not whatever is in the files by then
    for (auto& cid : d.cards) {
        std::string text;
        readFileText(dir / "cards" / cid / "scene.json", text);
        writeFileText(objPath(dir, str(tree["cards"][cid], "sceneHash")), normScene(text, "scene"));
    }
    if (d.vars) writeFileText(objPath(dir, "v" + str(tree["deck"], "variablesHash")), deck["variables"].dump());

    std::string h = addEntry(dir, hist, str(deck, "deckId"),
        {{"kind", "commit"}, {"message", message}, {"summary", d.lines}, {"pushed", false},
         {"changed", {{"deck", d.deck}, {"vars", d.vars}, {"cards", d.cards}}}, {"snapshot", snapshotOf(tree)}});
    say("[" + deckName(str(deck, "title"), str(deck, "deckId")) + " " + shortHash(h) + "] " + message);
    say(" " + plural(d.lines.size(), "file") + " changed");
    for (auto& l : d.lines) say(" modified: " + l);
    return true;
}

bool editDeckOrWarn(fs::path& dir, json& deck) {
    bool mem = false;
    dir = resolveEditDeckDir(&mem);
    if (dir.empty()) { fatal("not a hal deck (or any of the parent directories): .hal"); return false; }
    deck = readJsonFile(dir / "deck.json");
    if (!deck.is_object()) throw std::runtime_error("deck.json is missing or broken");
    std::string title = str(deck, "title");
    onDeckLine(title, str(deck, "deckId"));
    if (mem) hint("using the last deck you opened: " + dir.filename().string());
    return true;
}

}  // namespace hal
