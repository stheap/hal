/**
 * @file editor/server.cpp
 * @brief `hal deploy`: the local card editor.
 */
#include "common.hpp"
#include "cmd/push.hpp"
#include "core/config.hpp"
#include "core/files.hpp"
#include "core/ui.hpp"
#include "core/util.hpp"
#include "editor/server.hpp"
#include "repo/history.hpp"
#include "repo/workspace.hpp"

namespace hal {

static const int EDITOR_PORT = 1234;
#include "editor_page.hpp"

// ===================== hal deploy: local card editor =====================
// Serves a visual card editor on this machine only: the 5:7 card on a canvas (pinch/wheel zoom, pan), empty
// blueprints you create, actors you place and drag. "Save" writes cards/<id>/scene.json, commits and pushes.

using ojson = nlohmann::ordered_json;

struct HttpReq {
    std::string method, path, query, body;
    std::map<std::string, std::string> hdr;  // lower-case names
};

static bool readHttpReq(int c, HttpReq& rq) {
    std::string buf;
    char tmp[4096];
    size_t he;
    while ((he = buf.find("\r\n\r\n")) == std::string::npos) {
        if (buf.size() > 16384) return false;
        ssize_t n = recv(c, tmp, sizeof tmp, 0);
        if (n <= 0) return false;
        buf.append(tmp, (size_t)n);
    }
    std::string head = buf.substr(0, he), rest = buf.substr(he + 4);
    size_t le = head.find("\r\n");
    std::string line = head.substr(0, le);
    size_t s1 = line.find(' '), s2 = s1 == std::string::npos ? s1 : line.find(' ', s1 + 1);
    if (s2 == std::string::npos) return false;
    rq.method = line.substr(0, s1);
    std::string target = line.substr(s1 + 1, s2 - s1 - 1);
    size_t q = target.find('?');
    rq.path = target.substr(0, q);
    rq.query = q == std::string::npos ? "" : target.substr(q + 1);
    size_t pos = le == std::string::npos ? head.size() : le + 2;
    while (pos < head.size()) {
        size_t e = head.find("\r\n", pos);
        if (e == std::string::npos) e = head.size();
        std::string h = head.substr(pos, e - pos);
        pos = e + 2;
        size_t col = h.find(':');
        if (col != std::string::npos) rq.hdr[lowerStr(h.substr(0, col))] = trimStr(h.substr(col + 1));
    }
    size_t want = 0;
    auto it = rq.hdr.find("content-length");
    if (it != rq.hdr.end()) {
        try { want = std::stoul(it->second); } catch (...) { return false; }
        if (want > 64u * 1024 * 1024) return false;
    }
    while (rest.size() < want) {
        ssize_t n = recv(c, tmp, sizeof tmp, 0);
        if (n <= 0) return false;
        rest.append(tmp, (size_t)n);
    }
    rq.body = rest.substr(0, want);
    return true;
}

static void httpReply(int c, int status, const char* ctype, const std::string& body) {
    const char* reason = status == 200 ? "OK" : status == 400 ? "Bad Request" : status == 403 ? "Forbidden"
                       : status == 404 ? "Not Found" : status == 405 ? "Method Not Allowed" : status == 409 ? "Conflict" : "Internal Server Error";
    std::string out = "HTTP/1.1 " + std::to_string(status) + " " + reason + "\r\nContent-Type: " + ctype +
                      "\r\nContent-Length: " + std::to_string(body.size()) +
                      "\r\nCache-Control: no-store\r\nX-Content-Type-Options: nosniff\r\nConnection: close\r\n\r\n" + body;
    size_t o = 0;
    while (o < out.size()) {
        ssize_t n = send(c, out.data() + o, out.size() - o, MSG_NOSIGNAL);
        if (n <= 0) return;
        o += (size_t)n;
    }
}

static std::string queryParam(const std::string& query, const std::string& key) {
    size_t pos = 0;
    while (pos <= query.size()) {
        size_t e = query.find('&', pos);
        if (e == std::string::npos) e = query.size();
        std::string kv = query.substr(pos, e - pos);
        size_t eq = kv.find('=');
        if (kv.substr(0, eq) == key) {
            std::string v = eq == std::string::npos ? "" : kv.substr(eq + 1), out;
            for (size_t i = 0; i < v.size(); i++) {  // percent-decode
                if (v[i] == '%' && i + 2 < v.size() + 0 && isxdigit((unsigned char)v[i + 1]) && isxdigit((unsigned char)v[i + 2])) {
                    out += (char)std::stoi(v.substr(i + 1, 2), nullptr, 16);
                    i += 2;
                } else out += v[i] == '+' ? ' ' : v[i];
            }
            return out;
        }
        pos = e + 1;
    }
    return "";
}

static std::string ostr(const ojson& j, const char* key) {
    if (!j.is_object() || !j.contains(key) || !j[key].is_string()) return "";
    return j[key].get<std::string>();
}

// returns the folder of the deck being edited (empty + err if there is none)
static fs::path editorDeck(json& deck, std::string& err) {
    fs::path dir = resolveEditDeckDir();
    if (dir.empty()) { err = "not a hal deck (run 'hal ok <deck>' first)"; return dir; }
    try { deck = readJsonFile(dir / "deck.json"); } catch (const std::exception& e) { err = e.what(); return fs::path(); }
    if (!deck.is_object()) { err = "deck.json is missing or broken"; return fs::path(); }
    return dir;
}

// the "snapshot" of a scene: library, actors, ... Real scenes keep everything under it. A blank card
// ({"empty":true}) or a scene an older hal wrote with a top-level library gets a proper snapshot.
static ojson& sceneSnapshot(ojson& scene) {
    if (!scene.is_object()) throw std::runtime_error("scene.json is not a JSON object");
    if (!(scene.contains("snapshot") && scene["snapshot"].is_object())) {
        ojson sn = ojson::object(), lib = ojson::object();
        if (scene.contains("library") && (scene["library"].is_object() || scene["library"].is_array())) lib = scene["library"];
        scene.erase("library");
        scene.erase("empty");
        sn["library"] = lib;
        sn["actors"] = ojson::array();
        sn["actorBlueprintInherit"] = true;
        ojson sp = ojson::object(), col = ojson::object(), clk = ojson::object();
        col["r"] = 0.89019; col["g"] = 0.90196; col["b"] = 1; col["a"] = 1;
        clk["tempo"] = 120; clk["beatsPerBar"] = 4; clk["stepsPerBeat"] = 4;
        sp["backgroundColor"] = col; sp["coordinateSystemVersion"] = 2; sp["clock"] = clk;
        sn["sceneProperties"] = sp;
        sn["linkTargetDeckIds"] = ojson::array();
        scene["snapshot"] = sn;
    }
    ojson& sn = scene["snapshot"];
    if (!sn.contains("library") || sn["library"].is_null()) sn["library"] = ojson::object();
    if (!sn["library"].is_object() && !sn["library"].is_array()) throw std::runtime_error("scene.json has a library this editor doesn't understand");
    if (!sn.contains("actors") || sn["actors"].is_null()) sn["actors"] = ojson::array();
    if (!sn["actors"].is_array()) throw std::runtime_error("scene.json has actors this editor doesn't understand");
    if (sn["library"].is_object())
        for (auto it = sn["library"].begin(); it != sn["library"].end(); ++it)
            if (it.value().is_object() && !it.value().contains("entryId")) it.value()["entryId"] = it.key();
    return sn;
}

static const ojson* findEntry(const ojson& lib, const std::string& id) {
    if (lib.is_object()) { auto it = lib.find(id); return it == lib.end() ? nullptr : &it.value(); }
    for (auto& e : lib) if (ostr(e, "entryId") == id) return &e;
    return nullptr;
}
static void editorApi(const HttpReq& rq, int& status, json& out, std::string& sceneText) {
    status = 200;
    std::string err;
    json deck;
    fs::path dir = editorDeck(deck, err);
    if (dir.empty()) { status = 404; out = {{"error", err}}; return; }

    if (rq.path == "/api/deck") {
        json cards = json::array();
        std::set<std::string> ids;
        if (deck.contains("cards") && deck["cards"].is_array())
            for (auto& x : deck["cards"]) {
                if (!x.is_string()) continue;
                std::string id = x.get<std::string>();
                std::string title;
                try { title = str(readJsonFile(dir / "cards" / safeSeg(id) / "card.json"), "title"); } catch (...) {}
                cards.push_back({{"id", id}, {"title", title}});
                ids.insert(id);
            }
        std::string cur = currentCardId();
        if (!ids.count(cur)) cur = str(readConfig(), "lastCardId");
        out = {{"deckId", str(deck, "deckId")}, {"title", str(deck, "title")}, {"cards", cards}, {"current", ids.count(cur) ? cur : ""}};
        return;
    }

    if (rq.path == "/api/card") {
        std::string id = queryParam(rq.query, "id");
        bool known = false;
        if (deck.contains("cards") && deck["cards"].is_array())
            for (auto& x : deck["cards"]) if (x.is_string() && x.get<std::string>() == id) known = true;
        if (!known) { status = 404; out = {{"error", "no such card in this deck"}}; return; }
        fs::path file = dir / "cards" / safeSeg(id) / "scene.json";
        std::string rel = (fs::path("cards") / id / "scene.json").string();

        std::string text;
        ojson scene = ojson::object();
        if (readFileText(file, text)) {
            try { scene = ojson::parse(text); }
            catch (const std::exception& e) { status = 500; out = {{"error", rel + " is not valid JSON (" + e.what() + ")"}}; return; }
        }
        const std::string rev = fnv64(text);
        // nullptr = this clone never downloaded the variables; writing a list then would wipe the ones on Castle
        const bool hasVars = deck.contains("variables") && deck["variables"].is_array();
        const std::string vrev = hasVars ? fnv64(deck["variables"].dump()) : "";

        if (rq.method == "GET") {
            ojson& sn = sceneSnapshot(scene);
            if (sn["library"].is_array()) {  // the page wants it keyed by entryId
                ojson lib = ojson::object();
                for (auto& e : sn["library"]) if (!ostr(e, "entryId").empty()) lib[ostr(e, "entryId")] = e;
                sn["library"] = lib;
            }
            out = {{"scene", json(nullptr)}, {"variables", hasVars ? deck["variables"] : json(nullptr)}, {"rev", rev}, {"vrev", vrev}};
            sceneText = scene.dump();  // spliced in by the caller so key order survives
            return;
        }

        // POST {"scene": {...}, "variables": [...]|null, "rev": "...", "vrev": "..."}
        ojson in = ojson::parse(rq.body, nullptr, false);
        if (!in.is_object() || !in.contains("scene") || !in["scene"].is_object() || !in["scene"].contains("snapshot")) {
            status = 400; out = {{"error", "bad request"}}; return;
        }
        const bool varsSent = in.contains("variables") && in["variables"].is_array();
        if (ostr(in, "rev") != rev || (varsSent && ostr(in, "vrev") != vrev)) {
            status = 409; out = {{"error", "This card changed on disk since you opened it. Reload the page (your edits here are not saved)."}}; return;
        }
        ojson next = in["scene"];
        ojson& sn = sceneSnapshot(next);
        for (auto& a : sn["actors"])
            if (!a.is_object() || !findEntry(sn["library"], ostr(a, "parentEntryId"))) {
                status = 400; out = {{"error", "an actor points to a blueprint that doesn't exist"}}; return;
            }
        ojson old = scene;
        ojson& oldSn = sceneSnapshot(old);
        if (oldSn["library"].is_array() && sn["library"].is_object()) {  // keep the file's own library shape
            ojson lib = ojson::array();
            for (auto& e : sn["library"]) lib.push_back(e);
            sn["library"] = lib;
        }

        // compare by value, so key order or 1.0 vs 1 alone never counts as an edit
        const bool sceneChanged = json::parse(next.dump()) != json::parse(old.dump());
        bool varsChanged = false;
        if (varsSent) {
            json v = json::parse(in["variables"].dump());
            for (auto& x : v) if (!x.is_object()) { status = 400; out = {{"error", "bad variable"}}; return; }
            varsChanged = !hasVars ? false : v != deck["variables"];
            if (varsChanged) deck["variables"] = v;
        }
        if (sceneChanged) writeFileText(file, next.dump(2) + "\n");
        if (varsChanged) writeFileText(dir / "deck.json", deck.dump(2) + "\n");

        // record the edit and send it to Castle
        std::string note;
        try {
            commitDeck(dir, "editor: " + std::string(sceneChanged && varsChanged ? "scene + variables" : varsChanged ? "variables" : "scene"));
            if (aheadCount(readHistory(dir)) == 0) note = "Nothing new to push.";
            else if (getToken().empty()) note = "Committed. Not logged in: run 'hal login', then 'hal push'.";
            else {
                pushCmd("push -y");
                note = aheadCount(readHistory(dir)) == 0 ? "Saved and pushed to Castle." : "Committed, but the push didn't finish (see the hal terminal).";
            }
        } catch (const std::exception& e) {
            note = std::string("Saved to disk, but commit/push failed: ") + e.what();
        }
        HttpReq again = rq;
        again.method = "GET";
        editorApi(again, status, out, sceneText);  // hand back what is now on disk
        out["note"] = note;
        return;
    }
    status = 404;
    out = {{"error", "not found"}};
}

static void editorHandle(int c) {
    HttpReq rq;
    if (!readHttpReq(c, rq)) return;
    // only this machine's own page may talk to us (guards against other sites poking localhost)
    std::string host = rq.hdr.count("host") ? rq.hdr["host"] : "";
    std::string p = std::to_string(EDITOR_PORT);
    if (host != "localhost:" + p && host != "127.0.0.1:" + p) { httpReply(c, 403, "text/plain", "forbidden\n"); return; }

    if (rq.path == "/" || rq.path == "/index.html") {
        if (rq.method != "GET") { httpReply(c, 405, "text/plain", "method not allowed\n"); return; }
        httpReply(c, 200, "text/html; charset=utf-8", EDITOR_PAGE);
        return;
    }
    if (rq.path.rfind("/api/", 0) == 0) {
        if (rq.method != "GET" && rq.method != "POST") { httpReply(c, 405, "text/plain", "method not allowed\n"); return; }
        if (rq.method == "POST" && rq.hdr["x-hal-editor"] != "1") { httpReply(c, 403, "text/plain", "forbidden\n"); return; }
        int status = 200;
        json out;
        std::string sceneText;
        try { editorApi(rq, status, out, sceneText); }
        catch (const std::exception& e) { status = 500; out = {{"error", e.what()}}; sceneText.clear(); }
        std::string body = out.dump();
        if (status == 200 && !sceneText.empty() && out.contains("scene")) {
            out.erase("scene");
            body = "{\"scene\":" + sceneText + "," + out.dump().substr(1);
        }
        httpReply(c, status, "application/json", body);
        return;
    }
    httpReply(c, 404, "text/plain", "not found\n");
}

// serves the editor on this machine only, until Ctrl-C
int deployCmd() {
    int srv = socket(AF_INET, SOCK_STREAM, 0);
    if (srv < 0) { fatal(std::string("unable to create socket: ") + strerror(errno)); return 128; }
    int one = 1;
    setsockopt(srv, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one);

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(EDITOR_PORT);
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    if (bind(srv, (sockaddr*)&addr, sizeof addr) < 0 || listen(srv, 16) < 0) {
        fatal("unable to listen on port " + std::to_string(EDITOR_PORT) + ": " + strerror(errno));
        close(srv);
        return 128;
    }
    {
        json deck;
        std::string err;
        fs::path dir = editorDeck(deck, err);
        if (dir.empty()) { warning(err); hint("the editor needs a checked-out deck; run 'hal ok <deck>' and restart"); }
        else info("Editing deck " + deckName(str(deck, "title"), str(deck, "deckId")));
    }
    info("Serving editor at http://localhost:" + std::to_string(EDITOR_PORT) + "/ (press Ctrl-C to stop)");

    for (;;) {
        int c = accept(srv, nullptr, nullptr);
        if (c < 0) {
            if (errno == EINTR || errno == ECONNABORTED) continue;
            fatal(std::string("accept failed: ") + strerror(errno));
            close(srv);
            return 128;
        }
        timeval tv{2, 0};  // browsers open spare connections; don't let a silent one block the rest
        setsockopt(c, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);
        try { editorHandle(c); } catch (...) {}
        close(c);
    }
}

}  // namespace hal
