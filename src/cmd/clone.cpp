/**
 * @file cmd/clone.cpp
 * @brief `hal ok` and `hal clone`.
 */
#include "common.hpp"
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

// ===================== remix: copy a public deck into a new private deck of yours =====================
// Public decks need no login to READ: the deck query and the scenedata CDN both answer without a token
// (sceneDataUrl already carries the right version). Writing the copy uses your token. Nothing is saved locally.

// push: createSceneDataUploadConfig(cardIds) -> S3 form POST of the scene -> updateCardAndDeckV2 with the
// card's `uploadId` (names taken from Castle's own web client; no schema introspection needed).
void remixCmd(const std::string& line) {
    struct RC { std::string cid, title, data, newId, uploadId; };
    std::istringstream in(line);
    std::string src;
    bool force = false, dry = false, rewrite = false;
    for (std::string t; in >> t;) {  // original case: deck IDs and short links are case-sensitive
        std::string l = lowerStr(t);
        if (l == "remix") continue;
        if (l == "force" || l == "--force" || l == "-f") { force = true; continue; }
        if (l == "dry" || l == "--dry") { dry = true; continue; }
        if (l == "rewrite" || l == "--rewrite") { rewrite = true; continue; }
        if (src.empty()) src = t;
    }
    if (src.empty()) { usage("hal clone <deck url> [dry] [rewrite]"); return; }

    std::string id = deckIdFromText(src);
    if (id.empty() && src.find('/') == std::string::npos) id = src;  // bare deck id
    if (id.empty()) id = deckIdFromText(resolveUrl(src));
    if (id.empty()) { fatal("'" + src + "' does not appear to be a Castle deck"); return; }
    id = safeSeg(id);

    // lean query on purpose: no visibility field (owner-only data), initialCard optional
    json d;
    std::string err;
    {
        for (const char* extra : {" initialCard { cardId }", ""}) {
            json j = apiSoft(std::string("query($deckId: ID!) { deck(deckId: $deckId) { deckId title caption") +
                             extra + " cards { cardId title sceneDataUrl } } }", {{"deckId", id}});
            if (!hasErrors(j)) { d = j["data"]["deck"]; break; }
            err = firstError(j);
        }
    }
    if (!d.is_object()) {
        fatal("repository '" + id + "' not found or not public" + (err.empty() ? "" : ": " + err));
        return;
    }

    std::string title = str(d, "title"), caption = str(d, "caption");
    json cards = (d.contains("cards") && d["cards"].is_array()) ? d["cards"] : json::array();
    std::string initial = (d.contains("initialCard") && d["initialCard"].is_object())
                              ? str(d["initialCard"], "cardId") : "";

    // download every card into memory (nothing is written to disk), PARALLEL cards at a time
    std::vector<RC> got;
    size_t total = 0;
    int n = (int)cards.size(), noScene = 0;
    {
        std::vector<std::string> cidv(n), titlev(n), urlv(n), datav(n);
        std::vector<char> has(n, 0);
        for (int i = 0; i < n; i++) {
            cidv[i] = safeSeg(str(cards[i], "cardId"));
            titlev[i] = str(cards[i], "title");
            urlv[i] = str(cards[i], "sceneDataUrl");
            if (urlv[i].empty()) noScene++;
        }
        info("Cloning into deck '" + deckName(title, id) + "'...");
        info("remote: Enumerating cards: " + std::to_string(n) + ", done.");
        Progress pg("Receiving cards", n);
        parallelFor(n, DOWNLOADS, [&](size_t i) {
            if (!urlv[i].empty()) {
                std::string raw = httpGet(urlv[i]);
                normScene(raw, "scene data of card " + cidv[i]);  // throws unless it is valid JSON
                datav[i] = std::move(raw);
                has[i] = 1;
            }
            pg.tick();
        });
        pg.done();
        for (int i = 0; i < n; i++) {
            if (!has[i]) continue;
            total += datav[i].size();
            got.push_back(RC{cidv[i], titlev[i], datav[i], "", ""});
        }
    }

    if (noScene) warning(plural(noScene, "card") + " without scene data skipped");
    if (got.empty()) { warning("You appear to have cloned an empty deck."); return; }
    if (dry) {
        for (auto& c : got) say("cards/" + c.cid + "  " + std::to_string(c.data.size()) + " bytes");
        say("Would create a new deck with " + plural(got.size(), "card") + " (" + std::to_string(total) + " bytes)");
        return;
    }

    // ---- push: a new private deck on your account ----
    for (size_t i = 0; i < got.size(); i++)  // initial card first: the first card saved opens the deck
        if (got[i].cid == initial) { RC t = got[i]; got.erase(got.begin() + i); got.insert(got.begin(), t); break; }
    std::string newDeck = newDeckId(id.size(), id);
    for (auto& c : got) c.newId = newDeckId(c.cid.size(), c.cid);

    bool created = false;
    try {
        json cids = json::array();
        for (auto& c : got) cids.push_back(c.newId);
        json cfgs;
        {
            cfgs = api("mutation($cardIds: [ID!]!) { createSceneDataUploadConfig(cardIds: $cardIds) { cardId uploadId postUrl postFields } }",
                       {{"cardIds", cids}})["data"]["createSceneDataUploadConfig"];
        }
        if (cfgs.is_object()) { json one = json::array(); one.push_back(cfgs); cfgs = one; }
        if (!cfgs.is_array()) throw std::runtime_error("unexpected upload config: " + cfgs.dump().substr(0, 300));

        std::vector<std::string> posts(got.size());
        std::vector<PostFields> allFields(got.size());
        for (size_t i = 0; i < got.size(); i++) {
            RC& c = got[i];
            const json* cfg = nullptr;
            for (auto& x : cfgs) if (str(x, "cardId") == c.newId) cfg = &x;
            if (!cfg) throw std::runtime_error("no upload config came back for card " + c.newId);
            c.uploadId = str(*cfg, "uploadId");
            posts[i] = str(*cfg, "postUrl");
            if (c.uploadId.empty() || posts[i].empty())
                throw std::runtime_error("couldn't read the upload config: " + cfg->dump().substr(0, 300));
            collectFields(cfg->contains("postFields") ? (*cfg)["postFields"] : json::object(), allFields[i]);
        }

        // upload the scenes to S3, PARALLEL at a time
        {
            Progress pg("Writing cards", got.size());
            parallelFor(got.size(), PARALLEL, [&](size_t i) {
                RC& c = got[i];
                std::string data = c.data;
                if (rewrite) {  // point the scene at the new card id instead of the source card id
                    size_t p = 0;
                    while ((p = data.find(c.cid, p)) != std::string::npos) { data.replace(p, c.cid.size(), c.newId); p += c.newId.size(); }
                }
                s3Post(posts[i], allFields[i], data);
                c.data = data;  // what the server now holds (for the read-back check)
                pg.tick();
            });
            pg.done();
        }

        // link the uploads to the new deck. The first card (the initial one) is saved alone because it
        // creates the deck; the rest are saved PARALLEL at a time.
        json deckIn = {{"deckId", newDeck}, {"title", title}, {"visibility", "private"}};
        if (!caption.empty()) deckIn["caption"] = caption;
        auto saveCard = [&](const RC& c) {
            json cardIn = {{"cardId", c.newId}, {"title", c.title}, {"blocks", json::array()}, {"uploadId", c.uploadId}};
            api("mutation($deck: DeckInput!, $card: CardInput!) { updateCardAndDeckV2(deck: $deck, card: $card) { deck { deckId } card { cardId } } }",
                {{"deck", deckIn}, {"card", cardIn}});
        };
        {
            Progress pg("remote: Saving cards", got.size());
            saveCard(got[0]);
            created = true;
            pg.tick();
            parallelFor(got.size() - 1, PARALLEL, [&](size_t i) { saveCard(got[i + 1]); pg.tick(); });
            pg.done();
        }
    } catch (...) {
        if (created) { warning("deck " + newDeck + " was created but is incomplete"); hint("run 'hal rm -d " + newDeck + "' and try again"); }
        throw;
    }

    // read the new deck back and compare the first scene with what we uploaded
    std::string verdict;
    try {
        json v = apiSoft("query($deckId: ID!) { deck(deckId: $deckId) { deckId title visibility cards { cardId sceneDataUrl } } }",
                         {{"deckId", newDeck}});
        if (!hasErrors(v) && v["data"]["deck"].is_object()) {
            json vc = v["data"]["deck"]["cards"];
            for (auto& x : vc) {
                if (str(x, "cardId") != got[0].newId) continue;
                std::string back = httpGet(str(x, "sceneDataUrl"));
                verdict = (back == got[0].data)
                              ? std::string("scene read back identical")
                              : "scene read back differs (" + std::to_string(back.size()) + " vs " +
                                    std::to_string(got[0].data.size()) + " bytes) - the server may re-serialize it";
            }
        } else {
            verdict = "read-back skipped: " + (hasErrors(v) ? firstError(v) : std::string("deck not visible yet"));
        }
    } catch (const std::exception& e) { verdict = std::string("read-back skipped: ") + e.what(); }

    say("To " + deckUrl(newDeck));
    say(" * [new deck]        " + deckName(title, id) + " -> " + deckName(title, newDeck));
    if (!verdict.empty()) info("remote: " + verdict);
    hint("no 'remix of' link is set (the deck input has no parent field)");
    hint("run 'hal ok " + newDeck + "' to start working on it");
}

}  // namespace hal
