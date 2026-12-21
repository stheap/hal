/**
 * @file cmd/clone.cpp
 * @brief `hal ok` and `hal clone`.
 */
#include "common.hpp"
#include "audio/hph.hpp"
#include "cmd/clone.hpp"
#include "core/config.hpp"
#include "core/files.hpp"
#include "core/parallel.hpp"
#include "core/ui.hpp"
#include "core/util.hpp"
#include "net/api.hpp"
#include "net/castle.hpp"
#include "net/http.hpp"
#include "repo/history.hpp"
#include "repo/nicks.hpp"
#include "repo/sync.hpp"
#include "repo/workspace.hpp"

namespace hal {

// ---------------------------------- hal init ----------------------------------
void initCmd(std::string deckId, bool force) {
    if (deckId.empty()) {  // no id: sync the working deck
        bool mem = false;
        fs::path wd = resolveEditDeckDir(&mem);
        if (!wd.empty()) { try { deckId = str(readJsonFile(wd / "deck.json"), "deckId"); } catch (...) {} }
    }
    deckId = resolveRef('x', deckId);  // nickname of a deck or a card
    if (deckId.empty()) { usage("hal ok <deck | card> [force]"); return; }

    // the id can be a deck, or a card: a card id clones its deck and drops you into that card's folder
    json d;
    std::string cardTarget, loadErr;
    try { d = fetchDeckForInit(deckId); } catch (const std::exception& e) { loadErr = e.what(); }
    if (!d.is_object()) {
        try {
            std::string parent = findCardParent(deckId, loadErr);
            if (!parent.empty()) {
                d = fetchDeckForInit(parent);
                if (d.is_object()) { cardTarget = deckId; deckId = parent; }
            }
        } catch (const std::exception& e) { loadErr = e.what(); }
    }
    if (!d.is_object()) {
        fatal("repository '" + deckId + "' not found" + (loadErr.empty() ? "" : ": " + loadErr));
        return;
    }

    std::string id = str(d, "deckId");
    if (id.empty()) id = deckId;
    std::string title = str(d, "title");
    std::string caption = str(d, "caption");
    std::string vis = lowerStr(str(d, "visibility"));
    bool hasTitle = title.find_first_not_of(" \t") != std::string::npos;

    // pick the directory: .hal-workspace/<name>, with a suffix if another deck already took the name
    auto wsRoot = findWorkspaceRoot();
    fs::path root = wsRoot ? *wsRoot : fs::current_path() / WS_DIR;
    std::string base = deckDirName(hasTitle ? title : "", id);
    fs::path dir;
    bool exists = false;
    for (const std::string& cand : {base, base + "-" + id.substr(0, 4), base + "-" + id}) {
        fs::path p = root / cand;
        std::error_code ec;
        if (!fs::exists(p, ec)) { dir = p; break; }
        json dj;
        try { dj = readJsonFile(p / "deck.json"); } catch (...) {}
        if (dj.is_object() && str(dj, "deckId") == id) { dir = p; exists = true; break; }
    }
    if (dir.empty()) throw std::runtime_error("couldn't pick a directory name for this deck");
    std::string shown = (fs::path(WS_DIR) / dir.filename()).string();

    if (exists && !force) {  // already cloned: bring it in line with Castle, keeping local edits
        SyncReport rep;
        try { rep = syncDeckLocal(dir, d); }
        catch (const std::exception& e) { error(std::string("sync failed: ") + e.what()); }
        for (auto& k : rep.kept) warning("keeping your local changes: " + k);
        if (rep.added || rep.updated || rep.removed || rep.deckInfo || rep.vars) {
            if (rep.deckInfo) say(" M deck.json (deck info)");
            if (rep.vars) say(" M deck.json (variables)");
            std::string sum;
            auto add = [&](int n, const char* what) { if (n) sum += (sum.empty() ? " " : ", ") + plural(n, "card") + " " + what; };
            add(rep.added, "added"); add(rep.updated, "updated"); add(rep.removed, "deleted");
            if (!sum.empty()) say(sum);
        } else if (rep.kept.empty()) say("Already up to date.");
        setConfigKey("lastCardId", cardTarget);
        rememberDeck(dir, cardTarget);
        say("Switched to deck '" + deckName(title, id) + "'");
        return;
    }
    if (exists) fs::remove_all(dir);

    json cards = (d.contains("cards") && d["cards"].is_array()) ? d["cards"] : json::array();
    std::string initial = (d.contains("initialCard") && d["initialCard"].is_object())
                              ? str(d["initialCard"], "cardId") : "";

    json deckJson = {{"deckId", id}, {"title", title}, {"caption", caption}, {"visibility", vis}};
    if (!initial.empty()) deckJson["initialCardId"] = initial;
    json ids = json::array();
    json state = {{"deck", {{"title", title}, {"caption", caption}, {"visibility", vis}}},
                  {"cards", json::object()}};

    info("Cloning into '" + shown + "'...");

    {   // deck variables live on the deck itself (not in any scene.json)
        try {
            VarSchema vs = discoverVarSchema();
            json v;
            if (fetchRemoteVars(id, vs, v)) {
                deckJson["variables"] = v;
                state["deck"]["variablesHash"] = fnv64(v.dump());
            }
        } catch (...) {}
    }

    int noScene = 0;
    try {
        std::vector<json> css(cards.size());
        std::vector<std::string> cidv(cards.size());
        for (size_t i = 0; i < cards.size(); i++) {
            cidv[i] = safeSeg(str(cards[i], "cardId"));
            ids.push_back(cidv[i]);
            if (str(cards[i], "sceneDataUrl").empty()) noScene++;
        }
        info("remote: Enumerating cards: " + std::to_string(cards.size()) + ", done.");
        {
            Progress pg("Receiving cards", cards.size());
            parallelFor(cards.size(), DOWNLOADS, [&](size_t i) {
                const std::string& cid = cidv[i];
                std::string ctitle = str(cards[i], "title");
                std::string url = str(cards[i], "sceneDataUrl");
                fs::path cdir = dir / "cards" / cid;
                writeFileText(cdir / "card.json", json{{"cardId", cid}, {"title", ctitle}}.dump(2) + "\n");

                json cs = {{"title", ctitle}};
                if (!url.empty()) {
                    std::string raw = httpGet(url);
                    std::string pretty = raw;
                    try { pretty = nlohmann::ordered_json::parse(raw).dump(2); } catch (...) {}
                    pretty = hphLocalize(dir, pretty);  // audio -> <deck>/audio + HPH notes (unless --no-audio)
                    writeFileText(cdir / "scene.json", pretty + "\n");
                    cs["sceneHash"] = fnv64(normScene(pretty, "scene data of card " + cid));
                    cs["url"] = urlPath(url);
                }
                css[i] = cs;
                pg.tick();
            });
            pg.done();
        }
        for (size_t i = 0; i < cards.size(); i++) state["cards"][cidv[i]] = css[i];
        deckJson["cards"] = ids;
        writeFileText(dir / "deck.json", deckJson.dump(2) + "\n");
        writeFileText(dir / ".hal" / "state.json", state.dump(2) + "\n");
    } catch (...) {
        std::error_code ec;
        fs::remove_all(dir, ec);  // don't leave a half-cloned deck behind
        throw;
    }

    try { recordHistory(dir, "init", "cloned from Castle", json::array()); } catch (...) {}

    if (cards.empty()) warning("You appear to have cloned an empty deck.");
    if (noScene) warning(plural(noScene, "card") + " without scene data skipped");
    setConfigKey("lastCardId", cardTarget);
    rememberDeck(dir, cardTarget);
}

// ===================== clone / remix: Castle's own remixDeck =====================
// This is what the Castle app does (found in its code): the Remix button is enabled when the deck's
// accessPermissions list contains "cloneable" (or the deck is yours), and tapping it runs
//     mutation ($deckId: ID!) { remixDeck(deckId: $deckId) { deckId } }
// The server makes the copy, so scenes, audio and the "remix of" link are handled the way Castle does it,
// and a deck whose creator disabled remixes is refused here before anything is asked of the server.

static bool hasPermission(const json& perms, const std::string& want) {
    if (perms.is_array()) {
        for (auto& p : perms)
            if (p.is_string() && lowerStr(p.get<std::string>()) == want) return true;
        return false;
    }
    return perms.is_string() && lowerStr(perms.get<std::string>()).find(want) != std::string::npos;
}

int remixCmd(const std::string& line) {
    std::istringstream in(line);
    std::string src;
    bool dry = false;
    for (std::string t; in >> t;) {  // original case: deck IDs and short links are case-sensitive
        std::string l = lowerStr(t);
        if (l == "remix") continue;
        if (l == "dry" || l == "--dry") { dry = true; continue; }
        if (l == "--no-audio" || l == "no-audio" || l == "--no-local-audio") { g_audioOverride = -1; continue; }  // HPH off
        if (l == "--audio" || l == "--local-audio") { g_audioOverride = 1; continue; }
        if (l == "rewrite" || l == "--rewrite") { warning("'" + t + "' is not needed any more: Castle makes the copy itself"); continue; }
        if (l == "force" || l == "--force" || l == "-f") { warning("'" + t + "' has no effect: a deck whose creator disabled remixes stays closed"); continue; }
        if (src.empty()) src = t;
    }
    if (src.empty()) { usage("hal clone <deck url> [dry] [--no-audio]"); return 129; }

    std::string id = deckIdFromText(src);
    if (id.empty() && src.find('/') == std::string::npos) id = src;  // bare deck id
    if (id.empty()) id = deckIdFromText(resolveUrl(src));
    if (id.empty()) { fatal("'" + src + "' does not appear to be a Castle deck"); return 128; }
    id = safeSeg(id);

    // who we are and what the deck allows, in one round trip
    json d, me;
    std::string err;
    {
        json j = apiSoft("query($deckId: ID!) { me { userId username } deck(deckId: $deckId) { deckId title accessPermissions"
                         " creator { userId username } } }", {{"deckId", id}});
        if (j.contains("data") && j["data"].is_object()) {
            if (j["data"].contains("deck") && j["data"]["deck"].is_object()) d = j["data"]["deck"];
            if (j["data"].contains("me") && j["data"]["me"].is_object()) me = j["data"]["me"];
        }
        if (!d.is_object() && hasErrors(j)) err = firstError(j);
    }
    if (!d.is_object()) {
        fatal("repository '" + id + "' not found or not public" + (err.empty() ? "" : ": " + err));
        return 128;
    }

    const std::string title = str(d, "title"), name = deckName(title, id);
    const std::string myId = me.is_object() ? str(me, "userId") : "";
    const bool mine = !myId.empty() && d.contains("creator") && d["creator"].is_object() && str(d["creator"], "userId") == myId;
    const bool cloneable = hasPermission(d.contains("accessPermissions") ? d["accessPermissions"] : json(), "cloneable");

    if (!mine && !cloneable) {
        fatal("The creator has disabled remixes on this deck.");
        hint("'" + name + "' (" + id + ") can only be played, not remixed");
        return 1;
    }
    if (dry) {
        say("Remix allowed: " + std::string(mine ? "this is your own deck" : "the creator allows remixes (cloneable)"));
        say("Would remix '" + name + "' (" + id + ") into a new deck of yours");
        return 0;
    }

    info("Cloning into a new deck from '" + name + "'...");
    json r = apiSoft("mutation ($deckId: ID!) { remixDeck(deckId: $deckId) { deckId } }", {{"deckId", id}});
    json made = (r.contains("data") && r["data"].is_object() && r["data"].contains("remixDeck")) ? r["data"]["remixDeck"] : json();
    if (!made.is_object() || str(made, "deckId").empty()) {
        fatal("remix failed: " + (hasErrors(r) ? firstError(r) : std::string("no confirmation from server")));
        return 128;
    }
    const std::string newDeck = safeSeg(str(made, "deckId"));

    // read the new deck back for the report (and for the audio check below)
    std::string newTitle = title, vis;
    json cards = json::array();
    try {
        json v = apiSoft("query($deckId: ID!) { deck(deckId: $deckId) { deckId title visibility cards { cardId sceneDataUrl } } }",
                         {{"deckId", newDeck}});
        if (!hasErrors(v) && v["data"]["deck"].is_object()) {
            const json& nd = v["data"]["deck"];
            if (!blank(str(nd, "title"))) newTitle = str(nd, "title");
            vis = lowerStr(str(nd, "visibility"));
            if (nd.contains("cards") && nd["cards"].is_array()) cards = nd["cards"];
        }
    } catch (...) {}

    say("To " + deckUrl(newDeck));
    say(" * [new deck]        " + name + " -> " + deckName(newTitle, newDeck));
    if (!vis.empty()) info("remote: the new deck is " + vis + ", remix of " + deckName(title, id));

    // HPH: a deck that plays audio is checked out locally, so the audio comes along
    // (<deck>/audio + HAL,HPH notes). --no-audio, 'hal audio global off' or an unreachable store skip it.
    std::atomic<size_t> audioCards{0};
    const bool hphOn = audioEnabled(fs::path("/nonexistent-hal-deck"));  // no deck yet: override + global switch decide
    if (hphOn && !cards.empty()) {
        const char* env = std::getenv("HAL_AUDIO_BASE");  // same override hph.cpp honours (tests only)
        parallelFor(cards.size(), DOWNLOADS, [&](size_t i) {
            std::string url = str(cards[i], "sceneDataUrl");
            if (url.empty()) return;
            try {
                std::string raw = httpGet(url);
                if (raw.find("https://audio.castle.xyz/") != std::string::npos || (env && *env && raw.find(env) != std::string::npos))
                    audioCards++;
            } catch (...) {}
        });
    }
    if (audioCards > 0) {
        info("HPH: " + plural(audioCards, "card") + " play audio, checking the new deck out so it comes along");
        try {
            initCmd(newDeck, false);  // same path as 'hal ok': downloads the audio, adds the HAL,HPH->[(hash)] notes
            hint("local audio is in the deck's audio/ folder, see 'hal audio status'");
        } catch (const std::exception& e) {
            warning(std::string("HPH: couldn't check the new deck out: ") + e.what());
            hint("run 'hal ok " + newDeck + "' to try again");
        }
    } else {
        hint("run 'hal ok " + newDeck + "' to start working on it");
    }
    return 0;
}

}  // namespace hal
