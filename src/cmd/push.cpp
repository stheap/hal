/**
 * @file cmd/push.cpp
 * @brief `hal push`: publish commits, refusing to overwrite newer work.
 */
#include "common.hpp"
#include "audio/hph.hpp"
#include "cmd/push.hpp"
#include "core/config.hpp"
#include "core/files.hpp"
#include "core/parallel.hpp"
#include "core/ui.hpp"
#include "core/util.hpp"
#include "net/api.hpp"
#include "net/castle.hpp"
#include "net/http.hpp"
#include "repo/history.hpp"
#include "repo/workspace.hpp"

namespace hal {

struct CardChange {
    std::string cid, title, scene;
    bool sceneChanged = false, titleChanged = false;
};

void pushCmd(const std::string& line) {
    std::istringstream in(line);
    std::string arg;
    bool dry = false, yes = false, force = false;
    for (std::string t; in >> t;) {
        std::string l = lowerStr(t);
        if (l == "push") continue;
        if (l == "dry" || l == "--dry" || l == "--dry-run") dry = true;
        else if (l == "-y" || l == "--yes" || l == "yes") yes = true;
        else if (l == "force" || l == "--force" || l == "-f") force = true;
        else if (arg.empty()) arg = t;
    }

    // works from anywhere while you're editing a deck: the open workspace, any folder inside a deck, or the last deck opened
    bool fromMem = false;
    fs::path editDir = arg.empty() ? resolveEditDeckDir(&fromMem) : fs::path();
    auto root = findWorkspaceRoot();
    if (!root && !editDir.empty()) root = editDir.parent_path();
    if (!root) {
        json c = readConfig();
        if (c.contains("lastDeckDir") && c["lastDeckDir"].is_string()) {
            fs::path l = fs::path(c["lastDeckDir"].get<std::string>()).parent_path();
            std::error_code ec;
            if (fs::is_directory(l, ec)) root = l;
        }
    }
    if (!root) { fatal("not a hal deck (or any of the parent directories): .hal"); return; }

    std::vector<fs::path> decks;
    for (auto& e : fs::directory_iterator(*root)) {
        std::error_code ec;
        if (e.is_directory(ec) && fs::exists(e.path() / "deck.json", ec)) decks.push_back(e.path());
    }
    std::sort(decks.begin(), decks.end());
    if (decks.empty()) { fatal("no decks in .hal-workspace"); hint("run 'hal ok <deck>'"); return; }

    auto listDecks = [&]() {
        for (auto& p : decks) {
            json dj;
            try { dj = readJsonFile(p / "deck.json"); } catch (...) {}
            std::cerr << "  " << p.filename().string() << "  " << (dj.is_object() ? str(dj, "deckId") : "") << "\n";
        }
    };

    // which deck: explicit name/id, else the one we're standing in, else the only one
    fs::path dir;
    if (!arg.empty()) {
        for (auto& p : decks) {
            json dj;
            try { dj = readJsonFile(p / "deck.json"); } catch (...) {}
            if (p.filename().string() == arg || (dj.is_object() && str(dj, "deckId") == arg)) { dir = p; break; }
        }
        if (dir.empty()) { error("src refspec " + arg + " does not match any"); hint("available decks:"); listDecks(); return; }
    } else {
        std::error_code ec;
        if (!editDir.empty()) for (auto& p : decks) if (p == editDir) dir = p;
        fs::path rel = fs::relative(fs::current_path(), *root, ec);
        if (dir.empty() && !ec && !rel.empty() && *rel.begin() != ".." && *rel.begin() != ".") {
            fs::path cand = *root / *rel.begin();
            for (auto& p : decks) if (p == cand) dir = p;
        }
        if (dir.empty() && decks.size() == 1) dir = decks[0];
        if (dir.empty()) { fatal("no upstream deck for this directory"); usage("hal push <name | deck>"); listDecks(); return; }
    }

    json deck = readJsonFile(dir / "deck.json");
    json state = readJsonFile(dir / ".hal" / "state.json");
    if (!deck.is_object()) throw std::runtime_error("deck.json is missing or broken");
    if (!state.is_object()) state = json::object();
    if (!state.contains("cards") || !state["cards"].is_object()) state["cards"] = json::object();

    std::string deckId = str(deck, "deckId");
    if (deckId.empty()) throw std::runtime_error("deck.json has no deckId");
    std::string dtitle = str(deck, "title");
    std::string dcap, dvis;

    json sd = (state.contains("deck") && state["deck"].is_object()) ? state["deck"] : json::object();
    // only committed content is pushed
    json hist = readHistory(dir);
    size_t ahead = aheadCount(hist);
    json head = headTree(state, hist), base = remoteTree(state);
    const json& hd = head["deck"];
    dtitle = str(hd, "title"); dcap = str(hd, "caption"); dvis = str(hd, "visibility");
    bool metaChanged = dtitle != str(sd, "title") || dcap != str(sd, "caption") ||
                       dvis != lowerStr(str(sd, "visibility"));
    std::string vh = str(hd, "variablesHash");
    bool varsChanged = !vh.empty() && vh != str(sd, "variablesHash");
    json dvars;
    if (varsChanged) {
        dvars = readJsonFile(objPath(dir, "v" + vh));
        if (!dvars.is_array()) throw std::runtime_error("missing object v" + vh);
    }

    std::vector<CardChange> changes;
    for (auto it = head["cards"].begin(); it != head["cards"].end(); ++it) {
        const json& now = it.value();
        const json& was = base["cards"][it.key()];
        if (now == was) continue;
        CardChange ch;
        ch.cid = safeSeg(it.key());
        ch.title = str(now, "title");
        ch.sceneChanged = str(now, "sceneHash") != str(was, "sceneHash");
        ch.titleChanged = ch.title != str(was, "title");
        if (!readFileText(objPath(dir, str(now, "sceneHash")), ch.scene))
            throw std::runtime_error("missing object " + str(now, "sceneHash"));
        changes.push_back(ch);
    }

    onDeckLine(dtitle, deckId);
    if (fromMem) hint("using the last deck you opened");
    auto markPushed = [&]() {
        for (auto& e : hist) if (isUnpushed(e)) e["pushed"] = true;
        saveHistory(dir, hist);
    };
    if (!metaChanged && !varsChanged && changes.empty()) {
        if (ahead) markPushed();  // the commits cancel out, or Castle already has them
        say("Everything up-to-date");
        json tree = head;
        if (!diffWorking(dir, deck, tree).empty()) hint("you have uncommitted changes, run 'hal commit -m <msg>' first");
        return;
    }

    std::cout << "Changes to be pushed:\n";
    auto staged = [&](const std::string& what) { std::cout << "\t" << paint("32", "modified:   " + what) << "\n"; };
    if (metaChanged) staged("deck info (title / description / visibility)");
    if (varsChanged) staged("variables (" + std::to_string(dvars.size()) + (dvars.size() == 1 ? " variable)" : " variables)"));
    for (auto& c : changes) {
        std::string what = (c.sceneChanged && c.titleChanged) ? "scene + title" : c.sceneChanged ? "scene" : "title";
        staged("card " + (c.title.empty() ? c.cid : c.title) + " (" + what + ")");
    }
    {   // local audio (uploadUrl "local:audio/x.mp3", or a hinted file changed on disk) goes up with the scene
        size_t localAudio = 0;
        for (auto& c : changes) if (c.sceneChanged) localAudio += hphPendingUploads(dir, c.scene);
        if (localAudio) staged("audio (" + plural(localAudio, "local file") + " to upload)");
    }
    if (dry) return;

    if (!yes && !confirm("Push these changes to Castle")) return;

    const std::string deckQuery =
        "query($deckId: ID!) { deck(deckId: $deckId) { deckId title caption visibility cards { cardId sceneDataUrl } } }";
    auto writeState = [&]() { writeFileText(dir / ".hal" / "state.json", state.dump(2) + "\n"); };

    try {
        bool varsSaved = false;
        json rd;
        rd = api(deckQuery, {{"deckId", deckId}})["data"]["deck"];
        if (!rd.is_object()) { fatal("repository '" + deckUrl(deckId) + "' not found"); return; }

        std::map<std::string, std::string> remoteUrl;
        if (rd.contains("cards") && rd["cards"].is_array())
            for (auto& c : rd["cards"]) remoteUrl[str(c, "cardId")] = urlPath(str(c, "sceneDataUrl"));

        // refuse to clobber scene edits made elsewhere (e.g. in the app) since init
        std::vector<std::string> conflicts;
        for (auto& c : changes) {
            std::string label = c.title.empty() ? c.cid : c.title;
            auto it = remoteUrl.find(c.cid);
            if (it == remoteUrl.end()) { error("card no longer exists on Castle: " + label); return; }
            std::string was = str(state["cards"].value(c.cid, json::object()), "url");
            if (c.sceneChanged && !was.empty() && !it->second.empty() && was != it->second) conflicts.push_back(label);
        }
        if (!conflicts.empty() && !force) {
            say("To " + deckUrl(deckId));
            for (auto& s : conflicts)
                say(" " + paint("31", "! [rejected]") + "        " + s + " (fetch first)");
            error("failed to push some refs to '" + deckUrl(deckId) + "'");
            hint("Updates were rejected because Castle contains work that you do");
            hint("not have locally. Use 'hal push -f' to overwrite it, or");
            hint("'hal ok " + deckId + " force' to discard your copy and re-download.");
            return;
        }

        // deck info first (title / description / visibility)
        std::string curTitle = metaChanged ? dtitle : str(rd, "title");
        std::string curCap = metaChanged ? dcap : str(rd, "caption");
        std::string curVis = metaChanged ? dvis : lowerStr(str(rd, "visibility"));
        if (metaChanged) {
            json r;
            r = updateDeckInfo(deckId, dtitle, dvis, dcap, true);
            if (!r.is_object()) { error("remote did not confirm deck info, stopping"); return; }
            std::string keepHash = str(sd, "variablesHash");
            state["deck"] = {{"title", dtitle}, {"caption", dcap}, {"visibility", dvis}};
            if (!keepHash.empty()) state["deck"]["variablesHash"] = keepHash;
            writeState();
        }

        if (varsChanged) {
            std::string why;
            bool ok;
            ok = pushDeckVars(deckId, curTitle, curVis, curCap, dvars, why);
            if (ok) {
                if (!state.contains("deck") || !state["deck"].is_object()) state["deck"] = json::object();
                state["deck"]["variablesHash"] = fnv64(dvars.dump());
                writeState();
                varsSaved = true;
            } else {
                error("remote rejected variables: " + why);
            }
        }

        // cards: upload scene data to S3, then link it with updateCardAndDeckV2
        SaveSchema sch;
        if (!changes.empty()) sch = discoverSaveSchema();

        // upload + save the changed cards, PARALLEL at a time
        std::vector<std::string> pushed;
        std::vector<char> okv(changes.size(), 0), noConf(changes.size(), 0);
        std::mutex stMu;                // guards state.json + pushed
        std::atomic<bool> halt{false};  // the server didn't confirm a save -> don't start more cards
        std::exception_ptr perr;
        try {
            Progress pg("Writing cards", changes.size());
            parallelFor(changes.size(), PARALLEL, [&](size_t i) {
                if (halt) return;
                const CardChange& c = changes[i];
                UploadCfg cfg = fetchUploadCfg(c.cid);
                std::string sceneOut = c.scene;
                if (c.sceneChanged) {  // HPH: upload local audio, swap in the real URLs
                    HphReport hr;
                    sceneOut = hphPrepush(dir, c.scene, &hr);
                    for (auto& m : hr.errors) error("audio: " + m);
                    if (hr.failed) throw std::runtime_error("audio upload failed, nothing was pushed for card " + (c.title.empty() ? c.cid : c.title));
                    if (hr.uploaded) say("audio: uploaded " + plural(hr.uploaded, "file") + " for " + (c.title.empty() ? c.cid : c.title));
                    if (sceneOut != c.scene) {
                        writeFileText(objPath(dir, fnv64(sceneOut)), sceneOut);
                        // keep the working copy in step (its own edits stay: the same swap is applied to it)
                        fs::path wp = dir / "cards" / c.cid / "scene.json";
                        std::string work;
                        if (readFileText(wp, work)) {
                            try {
                                std::string cur = normScene(work, "scene"), swapped = hphPrepush(dir, cur);
                                if (swapped != cur) writeFileText(wp, nlohmann::ordered_json::parse(swapped).dump(2) + "\n");
                            } catch (...) {}
                        }
                    }
                }
                s3Post(cfg.url, cfg.fields, sceneOut);

                json deckIn = {{"deckId", deckId}, {"title", curTitle}, {"visibility", curVis}};
                if (!curCap.empty()) deckIn["caption"] = curCap;
                std::string initial = str(deck, "initialCardId");
                if (!sch.initialField.empty() && !initial.empty()) deckIn[sch.initialField] = initial;
                json cardIn = {{"cardId", c.cid}, {"title", c.title}, {"blocks", json::array()}, {sch.uploadField, cfg.id}};

                json r = api("mutation($deck: DeckInput!, $card: CardInput!) { updateCardAndDeckV2(deck: $deck, card: $card)"
                             " { deck { deckId title visibility caption } } }",
                             {{"deck", deckIn}, {"card", cardIn}})["data"]["updateCardAndDeckV2"];
                if (r.is_null()) { noConf[i] = 1; halt = true; return; }

                {
                    std::lock_guard<std::mutex> lk(stMu);
                    state["cards"][c.cid] = {{"title", c.title}, {"sceneHash", fnv64(sceneOut)}, {"url", ""}};
                    writeState();
                    pushed.push_back(c.cid);
                }
                okv[i] = 1;
                pg.tick();
            });
            if (!halt) pg.done();
        } catch (...) { perr = std::current_exception(); }

        for (size_t i = 0; i < changes.size(); i++) {  // report failures in card order
            std::string label = changes[i].title.empty() ? changes[i].cid : changes[i].title;
            if (noConf[i]) error("remote did not confirm card " + label + ", stopping");
        }
        if (perr) std::rethrow_exception(perr);

        // remember the new scene URLs so the next push can spot outside edits
        if (!pushed.empty()) {
            try {
                json nd = api(deckQuery, {{"deckId", deckId}})["data"]["deck"];
                if (nd.is_object() && nd["cards"].is_array())
                    for (auto& c : nd["cards"]) {
                        std::string cid = str(c, "cardId");
                        if (std::find(pushed.begin(), pushed.end(), cid) != pushed.end() && state["cards"].contains(cid))
                            state["cards"][cid]["url"] = urlPath(str(c, "sceneDataUrl"));
                    }
                writeState();
            } catch (...) {}
        }
        if (pushed.size() != changes.size() || (varsChanged && !varsSaved)) {
            error("failed to push some refs to '" + deckUrl(deckId) + "'");
            return;
        }
        std::string prev, last;
        for (auto& e : hist) (isUnpushed(e) ? last : prev) = str(e, "hash");
        markPushed();
        std::string name = deckName(dtitle, deckId);
        say("To " + deckUrl(deckId));
        say("   " + shortHash(prev) + ".." + shortHash(last) + "  " + name + " -> " + name);
    } catch (const std::exception& e) {
        error(e.what());
        error("failed to push some refs to '" + deckUrl(deckId) + "'");
    }
}

}  // namespace hal
