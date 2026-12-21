/**
 * @file repo/sync.cpp
 * @brief Brings a clone up to date without losing local edits.
 */
#include "common.hpp"
#include "audio/hph.hpp"
#include "repo/history.hpp"
#include "core/files.hpp"
#include "core/parallel.hpp"
#include "core/util.hpp"
#include "net/castle.hpp"
#include "net/http.hpp"
#include "repo/sync.hpp"
#include "repo/workspace.hpp"

namespace hal {

// d = fetchDeckForInit(...). A card/deck-info/variables copy is only overwritten while it still matches what
// the last init/push stored in .hal/state.json (= you haven't edited it). Edited copies are left alone.
SyncReport syncDeckLocal(const fs::path& dir, const json& d) {
    SyncReport rep;
    json deck = readJsonFile(dir / "deck.json");
    json state = readJsonFile(dir / ".hal" / "state.json");
    if (!deck.is_object()) throw std::runtime_error("deck.json is missing or broken");
    if (!state.is_object()) state = json::object();
    if (!state.contains("cards") || !state["cards"].is_object()) state["cards"] = json::object();
    if (!state.contains("deck") || !state["deck"].is_object()) state["deck"] = json::object();
    const std::string deckId = str(deck, "deckId");

    {   // deck info
        json& sd = state["deck"];
        std::string rt = str(d, "title"), rc = str(d, "caption"), rv = lowerStr(str(d, "visibility"));
        bool edited = str(deck, "title") != str(sd, "title") || str(deck, "caption") != str(sd, "caption") ||
                      lowerStr(str(deck, "visibility")) != lowerStr(str(sd, "visibility"));
        bool differs = str(deck, "title") != rt || str(deck, "caption") != rc || lowerStr(str(deck, "visibility")) != rv;
        if (!edited && differs) {
            deck["title"] = rt; deck["caption"] = rc; deck["visibility"] = rv;
            sd["title"] = rt; sd["caption"] = rc; sd["visibility"] = rv;
            rep.deckInfo = true;
        }
    }
    {   // variables
        json& sd = state["deck"];
        bool edited = deck.contains("variables") && deck["variables"].is_array() &&
                      fnv64(deck["variables"].dump()) != str(sd, "variablesHash");
        if (!edited && !deckId.empty()) {
            try {
                VarSchema vs = discoverVarSchema();
                json v;
                if (fetchRemoteVars(deckId, vs, v)) {
                    if (deck.contains("variables") && deck["variables"] != v) rep.vars = true;
                    deck["variables"] = v;
                    sd["variablesHash"] = fnv64(v.dump());
                }
            } catch (...) {}
        }
    }

    // cards
    const json rcards = (d.contains("cards") && d["cards"].is_array()) ? d["cards"] : json::array();
    size_t n = rcards.size();
    std::vector<std::string> cid(n);
    std::set<std::string> remote;
    for (size_t i = 0; i < n; i++) { cid[i] = safeSeg(str(rcards[i], "cardId")); remote.insert(cid[i]); }

    const json oldCards = state["cards"];
    std::vector<json> ns(n);
    std::vector<char> isNew(n, 0), isUpd(n, 0), isKept(n, 0);
    parallelFor(n, DOWNLOADS, [&](size_t i) {
        const std::string& id = cid[i];
        fs::path cdir = dir / "cards" / id;
        std::error_code ec;
        bool existed = fs::is_directory(cdir, ec);
        std::string rtitle = str(rcards[i], "title"), url = str(rcards[i], "sceneDataUrl");
        json old = (oldCards.contains(id) && oldCards[id].is_object()) ? oldCards[id] : json::object();

        json cj;
        try { cj = readJsonFile(cdir / "card.json"); } catch (...) {}
        bool titleEdited = existed && cj.is_object() && old.contains("title") && str(cj, "title") != str(old, "title");
        std::string title = titleEdited ? str(cj, "title") : rtitle;
        json cs = old;
        cs["title"] = titleEdited ? str(old, "title") : rtitle;
        bool changed = existed && !titleEdited && cj.is_object() && str(cj, "title") != rtitle;

        std::string text;
        bool hasLocal = readFileText(cdir / "scene.json", text);
        bool sceneEdited = false;
        if (hasLocal) {
            try { sceneEdited = fnv64(normScene(text, "scene")) != str(old, "sceneHash"); }
            catch (...) { sceneEdited = true; }
        }
        if (!url.empty()) {
            std::string up = urlPath(url);
            if (!hasLocal || (!sceneEdited && up != str(old, "url"))) {
                std::string raw = httpGet(url), pretty = raw;
                try { pretty = nlohmann::ordered_json::parse(raw).dump(2); } catch (...) {}
                pretty = hphLocalize(dir, pretty);  // audio -> <deck>/audio + HPH notes
                writeFileText(cdir / "scene.json", pretty + "\n");
                cs["sceneHash"] = fnv64(normScene(pretty, "scene data of card " + id));
                cs["url"] = up;
                if (hasLocal) changed = true;
            } else if (sceneEdited && up != str(old, "url")) {
                isKept[i] = 1;  // changed on Castle too: your local scene wins, push will warn
            }
        }
        writeFileText(cdir / "card.json", json{{"cardId", id}, {"title", title}}.dump(2) + "\n");
        ns[i] = cs;
        isNew[i] = !existed;
        isUpd[i] = changed;
    });

    json ids = json::array();
    for (size_t i = 0; i < n; i++) {
        state["cards"][cid[i]] = ns[i];
        ids.push_back(cid[i]);
        if (isNew[i]) rep.added++;
        else if (isUpd[i]) rep.updated++;
        if (isKept[i]) { std::string t = str(rcards[i], "title"); rep.kept.push_back(t.empty() ? cid[i] : t); }
    }

    // cards that are gone from Castle: drop the local copy unless it has edits
    if (deck.contains("cards") && deck["cards"].is_array()) {
        for (auto& x : deck["cards"]) {
            if (!x.is_string()) continue;
            std::string id = x.get<std::string>();
            if (remote.count(id)) continue;
            safeSeg(id);
            fs::path cdir = dir / "cards" / id;
            json old = state["cards"].contains(id) ? state["cards"][id] : json::object();
            json cj;
            try { cj = readJsonFile(cdir / "card.json"); } catch (...) {}
            bool edited = cj.is_object() && cj.contains("title") && str(cj, "title") != str(old, "title");
            std::string text;
            if (!edited && readFileText(cdir / "scene.json", text)) {
                try { edited = fnv64(normScene(text, "scene")) != str(old, "sceneHash"); }
                catch (...) { edited = true; }
            }
            if (edited) {
                ids.push_back(id);
                std::string t = cj.is_object() ? str(cj, "title") : "";
                rep.kept.push_back((t.empty() ? id : t) + " (deleted on Castle)");
                continue;
            }
            std::error_code ec;
            {  // don't leave the process standing in a deleted folder
                fs::path rel = fs::current_path(ec).lexically_relative(cdir);
                if (!rel.empty() && *rel.begin() != "..") fs::current_path(dir, ec);
            }
            fs::remove_all(cdir, ec);
            state["cards"].erase(id);
            rep.removed++;
        }
    }
    deck["cards"] = ids;
    if (d.contains("initialCard") && d["initialCard"].is_object()) {
        std::string ini = str(d["initialCard"], "cardId");
        if (!ini.empty()) deck["initialCardId"] = ini;
    }
    writeFileText(dir / "deck.json", deck.dump(2) + "\n");
    writeFileText(dir / ".hal" / "state.json", state.dump(2) + "\n");
    keepBaseScenes(dir, state);
    return rep;
}

// refresh the local clone's copy of one card (card.json, deck.json card list, state.json; scene.json if asked)
[[maybe_unused]] static bool syncCardLocal(const std::string& deckId, const std::string& cid, bool downloadScene) {
    fs::path dir = localDeckDirFor(deckId);
    if (dir.empty()) return false;
    safeSeg(cid);
    json d = fetchDeckForInit(deckId);
    if (!d.is_object() || !d.contains("cards") || !d["cards"].is_array()) return false;
    json card;
    for (auto& c : d["cards"]) if (str(c, "cardId") == cid) { card = c; break; }
    if (!card.is_object()) return false;
    std::string title = str(card, "title"), url = str(card, "sceneDataUrl");

    fs::path cdir = dir / "cards" / cid;
    writeFileText(cdir / "card.json", json{{"cardId", cid}, {"title", title}}.dump(2) + "\n");

    json deck = readJsonFile(dir / "deck.json");
    if (deck.is_object()) {
        if (!deck.contains("cards") || !deck["cards"].is_array()) deck["cards"] = json::array();
        bool have = false;
        for (auto& x : deck["cards"]) if (x.is_string() && x.get<std::string>() == cid) have = true;
        if (!have) { deck["cards"].push_back(cid); writeFileText(dir / "deck.json", deck.dump(2) + "\n"); }
    }

    json state = readJsonFile(dir / ".hal" / "state.json");
    if (!state.is_object()) state = json::object();
    if (!state.contains("cards") || !state["cards"].is_object()) state["cards"] = json::object();
    json cs = state["cards"].value(cid, json::object());
    cs["title"] = title;
    if (!url.empty()) {
        if (downloadScene) {
            std::string raw = httpGet(url), pretty = raw;
            try { pretty = nlohmann::ordered_json::parse(raw).dump(2); } catch (...) {}
            writeFileText(cdir / "scene.json", pretty + "\n");
            cs["sceneHash"] = fnv64(normScene(pretty, "scene data of card " + cid));
        }
        cs["url"] = urlPath(url);  // so the next push doesn't see our own change as an outside edit
    }
    state["cards"][cid] = cs;
    writeFileText(dir / ".hal" / "state.json", state.dump(2) + "\n");
    keepBaseScenes(dir, state);
    return true;
}

// re-sync the local clone of a deck after something changed on Castle (new/renamed/deleted card, deck info).
// quiet and never throws: no local clone, or offline = nothing happens
bool autoSyncDir(const fs::path& dir, const std::string& deckId) {
    try {
        json d = fetchDeckForInit(deckId);
        if (!d.is_object()) return false;
        syncDeckLocal(dir, d);
        return true;
    } catch (...) { return false; }
}

bool autoSyncDeck(const std::string& deckId) {
    try {
        fs::path dir = localDeckDirFor(deckId);
        if (dir.empty()) return false;
        return autoSyncDir(dir, deckId);
    } catch (...) { return false; }
}

// forget a deleted card in the local clone (folder, deck.json, state.json)
void dropCardLocal(const std::string& deckId, const std::string& cid) {
    fs::path dir = localDeckDirFor(deckId);
    if (dir.empty()) return;
    safeSeg(cid);
    std::error_code ec;
    fs::path cdir = dir / "cards" / cid;
    {  // don't leave the process standing in a deleted folder
        fs::path rel = fs::current_path(ec).lexically_relative(cdir);
        if (!rel.empty() && *rel.begin() != "..") fs::current_path(dir, ec);
    }
    fs::remove_all(cdir, ec);

    json deck = readJsonFile(dir / "deck.json");
    if (deck.is_object()) {
        json keep = json::array();
        if (deck.contains("cards") && deck["cards"].is_array())
            for (auto& x : deck["cards"]) if (!(x.is_string() && x.get<std::string>() == cid)) keep.push_back(x);
        deck["cards"] = keep;
        if (str(deck, "initialCardId") == cid) deck.erase("initialCardId");
        writeFileText(dir / "deck.json", deck.dump(2) + "\n");
    }
    json state = readJsonFile(dir / ".hal" / "state.json");
    if (state.is_object() && state.contains("cards") && state["cards"].is_object()) {
        state["cards"].erase(cid);
        writeFileText(dir / ".hal" / "state.json", state.dump(2) + "\n");
    keepBaseScenes(dir, state);
    }
}

}  // namespace hal
