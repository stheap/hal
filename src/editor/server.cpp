/**
 * @file editor/server.cpp
 * @brief `hal deploy`: the local card editor.
 */
#include "common.hpp"
#include "cmd/push.hpp"
#include "cmd/session.hpp"
#include "core/config.hpp"
#include "core/files.hpp"
#include "core/ui.hpp"
#include "core/util.hpp"
#include "editor/server.hpp"
#include "audio/hph.hpp"
#include "net/api.hpp"
#include "xl/xl.hpp"
#include "repo/history.hpp"
#include "repo/workspace.hpp"

namespace hal {

static const int EDITOR_PORT = 1234;
static int servingPort = EDITOR_PORT;  // the port actually bound (another when 1234 is busy)
#include "editor_page.hpp"
#include <atomic>
#include <cstdio>
#include <fstream>
#include <unistd.h>
#include <poll.h>
#include <dlfcn.h>
#include <csignal>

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

static void httpReply(int c, int status, const char* ctype, const std::string& body, const std::string& extra = "") {
    const char* reason = status == 200 ? "OK" : status == 400 ? "Bad Request" : status == 403 ? "Forbidden"
                       : status == 404 ? "Not Found" : status == 405 ? "Method Not Allowed" : status == 409 ? "Conflict" : "Internal Server Error";
    std::string out = "HTTP/1.1 " + std::to_string(status) + " " + reason + "\r\nContent-Type: " + ctype +
                      "\r\nContent-Length: " + std::to_string(body.size()) +
                      "\r\nCache-Control: no-store\r\nX-Content-Type-Options: nosniff\r\nConnection: close\r\n" + extra + "\r\n" + body;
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
// ids of deck variables that rules refer to, so ones missing from deck.json still show in the editor
static void usedVars(const json& j, std::set<std::string>& ids) {
    if (j.is_object() && j.contains("actorRef") && j.contains("id") && j["id"].is_string() &&
        j.contains("scope") && j["scope"] == "global") ids.insert(j["id"].get<std::string>());
    if (j.is_structured()) for (auto& x : j) usedVars(x, ids);
}

static void editorApi(const HttpReq& rq, int& status, json& out, std::string& sceneText) {
    status = 200;
    std::string err;
    json deck;
    fs::path dir = editorDeck(deck, err);
    if (dir.empty()) { status = 404; out = {{"error", err}}; return; }

    if (rq.path == "/api/play") {  // the raw scene of a card, for the engine's test page
        std::string id = queryParam(rq.query, "id");
        if (id.empty()) id = str(deck, "initialCardId");
        std::string text;
        if (!readFileText(dir / "cards" / safeSeg(id) / "scene.json", text)) { status = 404; out = {{"error", "no scene for this card"}}; return; }
        try { ojson::parse(text); } catch (const std::exception& e) { status = 500; out = {{"error", std::string("scene.json is not valid JSON (") + e.what() + ")"}}; return; }
        out = {{"scene", json(nullptr)}, {"deckId", str(deck, "deckId")}, {"cardId", id},
               {"variables", deck.contains("variables") ? deck["variables"] : json::array()}};
        // HPH playtest: sounds with a HAL signature play from the local file; sounds without one are downloaded
        // now (and registered), then play locally too. The scene on disk is not touched, 'hal audio pull' signs it.
        try { text = hphLocalize(dir, text); } catch (...) {}
        sceneText = hphPlaybackRewrite(dir, text, "/hph/");
        return;
    }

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
            std::set<std::string> ids;
            std::error_code ec;
            for (fs::directory_iterator it(dir / "cards", ec), end; !ec && it != end; it.increment(ec)) {
                std::string t;
                try { if (readFileText(it->path() / "scene.json", t)) usedVars(json::parse(t), ids); } catch (...) {}
            }
            out["used"] = ids;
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

// Castle's "generated effect" sounds, rendered by Castle's own engine library (read from castle-re, like the fonts)
static bool renderSfx(int preset, int seed, int mutSeed, int mutAmount, std::string& wav) {
    static void* lib = nullptr;
    const char* home = std::getenv("HOME");
    if (!lib && home) lib = dlopen((fs::path(home) / "castle-re/native/lib/arm64-v8a/libcastle-core.so").c_str(), RTLD_NOW | RTLD_LOCAL);
    if (!lib) return false;
    auto ctor = (void (*)(void*))dlsym(lib, "_ZN6SoLoud4SfxrC1Ev");
    auto preset_ = (int (*)(void*, int, int))dlsym(lib, "_ZN6SoLoud4Sfxr10loadPresetEii");
    auto mutate = (void (*)(void*, int, int))dlsym(lib, "_ZN6SoLoud4Sfxr6mutateEii");
    auto clamp = (void (*)(void*))dlsym(lib, "_ZN6SoLoud4Sfxr11clampLengthEv");
    auto create = (void* (*)(void*))dlsym(lib, "_ZN6SoLoud4Sfxr14createInstanceEv");
    auto audio = (unsigned (*)(void*, float*, unsigned, unsigned))dlsym(lib, "_ZN6SoLoud12SfxrInstance8getAudioEPfjj");
    auto destroy = (void (*)(void*))dlsym(lib, "_ZN6SoLoud12SfxrInstanceD0Ev");
    if (!ctor || !preset_ || !mutate || !clamp || !create || !audio) return false;
    alignas(16) static unsigned char obj[8192];
    std::memset(obj, 0, sizeof obj);
    ctor(obj);
    preset_(obj, preset, seed);
    if (mutSeed != 0) mutate(obj, mutAmount, (int)((unsigned)mutSeed + (unsigned)seed));  // as Sound::playEffect does
    clamp(obj);
    void* inst = create(obj);
    std::string pcm;
    float buf[1024];
    for (int total = 0; total < 44100 * 10;) {
        unsigned n = audio(inst, buf, 1024, 1024);
        for (unsigned i = 0; i < n && i < 1024; i++) {
            float v = buf[i] > 1 ? 1 : buf[i] < -1 ? -1 : buf[i];
            int16_t x = (int16_t)(v * 32767);
            pcm.append((const char*)&x, 2);
        }
        total += n;
        if (n < 1024) break;
    }
    if (destroy) destroy(inst);
    auto u32 = [&](uint32_t v) { wav.append((const char*)&v, 4); };
    auto u16 = [&](uint16_t v) { wav.append((const char*)&v, 2); };
    wav = "RIFF"; u32(36 + pcm.size()); wav += "WAVEfmt "; u32(16); u16(1); u16(1); u32(44100); u32(88200); u16(2); u16(16);
    wav += "data"; u32(pcm.size()); wav += pcm;
    return true;
}

static void editorHandle(int c) {
    HttpReq rq;
    if (!readHttpReq(c, rq)) return;
    // only this machine's own page may talk to us (guards against other sites poking localhost)
    std::string host = rq.hdr.count("host") ? rq.hdr["host"] : "";
    std::string p = std::to_string(servingPort);
    if (host != "localhost:" + p && host != "127.0.0.1:" + p) { httpReply(c, 403, "text/plain", "forbidden\n"); return; }

    if (rq.path == "/" || rq.path == "/index.html") {
        if (rq.method != "GET") { httpReply(c, 405, "text/plain", "method not allowed\n"); return; }
        httpReply(c, 200, "text/html; charset=utf-8", EDITOR_PAGE,
                  "Cross-Origin-Opener-Policy: same-origin\r\nCross-Origin-Embedder-Policy: credentialless\r\n");
        return;
    }
    if (rq.path == "/api/font") {  // Castle's fonts, read from the local castle-re folder (not embedded in hal)
        static const std::map<std::string, std::string> fonts = {{"DMSans","DMSans-Medium.ttf"},{"Bore","Bore.ttf"},{"BreiteGrotesk","BreiteGrotesk.ttf"},{"Compagnon","Compagnon.ttf"},{"CourierPrime","CourierPrime-Regular.ttf"},{"Glacier","Glacier.ttf"},{"HelicoCentrica","HelicoCentrica.ttf"},{"Overlay","Overlay.ttf"},{"Piazzolla","Piazzolla.ttf"},{"Synco","Synco.ttf"},{"Tektur","Tektur.ttf"},{"YatraOne","YatraOne.ttf"},{"Basteleur-Bold","Basteleur-Bold.otf"},{"Basteleur-Moonlight","Basteleur-Moonlight.otf"}};
        const auto f = fonts.find(queryParam(rq.query, "name"));
        const char* home = std::getenv("HOME");
        std::string body;
        if (rq.method != "GET" || f == fonts.end() || !home ||
            !readFileText(fs::path(home) / "castle-re/apk/assets/fonts" / f->second, body)) { httpReply(c, 404, "text/plain", "no font\n"); return; }
        httpReply(c, 200, "font/ttf", body);
        return;
    }
    if (rq.path == "/api/sfx") {
        static const std::map<std::string, int> cats = {{"pickup",0},{"laser",1},{"explosion",2},{"powerup",3},{"hit",4},{"jump",5},{"blip",6},{"random",7}};
        const auto cat = cats.find(queryParam(rq.query, "category"));
        auto num = [&](const char* k) { return (int)std::strtol(queryParam(rq.query, k).c_str(), nullptr, 10); };
        std::string wav;
        if (rq.method != "GET" || cat == cats.end() || !renderSfx(cat->second, num("seed"), num("mutationSeed"), num("mutationAmount"), wav)) {
            httpReply(c, 404, "text/plain", "cannot render this effect\n"); return;
        }
        httpReply(c, 200, "audio/wav", wav);
        return;
    }
    if (rq.path.rfind("/hph/", 0) == 0) {  // HPH playback: /hph/<hash>[.mp3] = the local audio file behind that hint
        if (rq.method != "GET") { httpReply(c, 405, "text/plain", "method not allowed\n"); return; }
        json hd;
        std::string herr;
        fs::path hdir = editorDeck(hd, herr), hf;
        std::string hh = rq.path.substr(5);
        if (hh.size() > 4 && hh.compare(hh.size() - 4, 4, ".mp3") == 0) hh.resize(hh.size() - 4);
        bool hex = !hh.empty() && hh.size() <= 32;
        for (unsigned char ch : hh) if (!std::isxdigit(ch)) hex = false;
        std::ifstream in;
        if (!hdir.empty() && hex && hphResolve(hdir, hh, hf)) in.open(hf, std::ios::binary);
        if (!in) { httpReply(c, 404, "text/plain", "no local audio for this hint\n"); return; }
        std::ostringstream ss;
        ss << in.rdbuf();
        httpReply(c, 200, "audio/mpeg", ss.str(), "Cross-Origin-Resource-Policy: same-origin\r\n");
        return;
    }
    if (rq.path == "/api/hph-play") {  // Test page, live (unsaved) scene: audio we have locally plays from /hph/ (HPH)
        if (rq.method != "POST" || rq.hdr["x-hal-editor"] != "1") { httpReply(c, 403, "text/plain", "forbidden\n"); return; }
        json hd;
        std::string herr;
        fs::path hdir = editorDeck(hd, herr);
        std::string body = rq.body;
        try {  // same as /api/play: unsigned sounds in the unsaved scene are downloaded, everything local plays from /hph/
            if (!hdir.empty()) body = hphPlaybackRewrite(hdir, hphLocalize(hdir, rq.body), "/hph/");
        } catch (...) {}
        httpReply(c, 200, "application/json", body);
        return;
    }
    if (rq.path == "/api/audio") {  // any audio/video file -> mp3 (ffmpeg) -> Castle's uploadAudioFile; replies {url,fileId}
        if (rq.method != "POST" || rq.hdr["x-hal-editor"] != "1") { httpReply(c, 403, "text/plain", "forbidden\n"); return; }
        try {
            if (rq.body.empty()) throw std::runtime_error("empty file");
            static std::atomic<unsigned> seq{0};
            fs::path dir = fs::temp_directory_path();
            std::string tag = std::to_string((long long)::getpid()) + "-" + std::to_string((long long)time(nullptr)) + "-" + std::to_string(seq++);
            fs::path in = dir / ("hal-audio-" + tag + ".in"), out = dir / ("hal-audio-" + tag + ".mp3");
            struct Cleanup { fs::path a, b; ~Cleanup() { std::error_code ec; fs::remove(a, ec); fs::remove(b, ec); } } cleanup{in, out};
            {
                std::ofstream f(in, std::ios::binary);
                f.write(rq.body.data(), (std::streamsize)rq.body.size());
                if (!f) throw std::runtime_error("could not write a temp file");
            }
            const unsigned char* bt = (const unsigned char*)rq.body.data();
            bool isMp3 = rq.body.size() > 3 && ((bt[0] == 'I' && bt[1] == 'D' && bt[2] == '3') || (bt[0] == 0xFF && (bt[1] & 0xE0) == 0xE0));
            if (isMp3) {
                fs::rename(in, out);
            } else {
                std::string cmd = "ffmpeg -nostdin -y -v error -i '" + in.string() + "' -vn -map 0:a:0 -ac 2 -ar 44100 -c:a libmp3lame -q:a 4 '" + out.string() + "' 2>&1";
                std::string log;
                FILE* pp = popen(cmd.c_str(), "r");
                if (!pp) throw std::runtime_error("could not run ffmpeg (pkg install ffmpeg)");
                char tmpb[512];
                size_t nn;
                while ((nn = fread(tmpb, 1, sizeof tmpb, pp)) > 0) { log.append(tmpb, nn); if (log.size() > 4096) log.erase(0, log.size() - 2048); }
                int rc = pclose(pp);
                std::error_code ec;
                if (rc != 0 || !fs::exists(out, ec) || fs::file_size(out, ec) == 0) {
                    if (log.size() > 300) log = log.substr(log.size() - 300);
                    throw std::runtime_error("no audio could be read from that file" + (log.empty() ? std::string(" (is ffmpeg installed? pkg install ffmpeg)") : ": " + log));
                }
            }
            json r = apiUploadFile("mutation uploadAudioFile($file: Upload!) { uploadAudioFile(file: $file) { fileId url } }", "file", out, "audio/mpeg");
            const json& d = r.contains("data") ? r["data"] : r;
            if (!d.contains("uploadAudioFile") || d["uploadAudioFile"].is_null()) throw std::runtime_error("Castle refused the upload");
            httpReply(c, 200, "application/json", json{{"url", d["uploadAudioFile"].value("url", std::string())}, {"fileId", d["uploadAudioFile"].value("fileId", std::string())}}.dump());
        } catch (const std::exception& e) {
            httpReply(c, 502, "application/json", json{{"error", {{"message", e.what()}}}}.dump());
        }
        return;
    }
    if (rq.path == "/api/xl-gql") {  // XLoader Test page: forwards the engine's GraphQL to Castle with the saved login; the token never leaves hal
        if (rq.method != "POST" || rq.hdr["x-hal-editor"] != "1") { httpReply(c, 403, "text/plain", "forbidden\n"); return; }
        try {
            json b = json::parse(rq.body);
            json r = apiSoft(b.value("query", std::string()), b.contains("variables") ? b["variables"] : json::object());
            httpReply(c, 200, "application/json", r.dump());
        } catch (const std::exception& e) {
            httpReply(c, 502, "application/json", json{{"error", {{"message", e.what()}}}}.dump());
        }
        return;
    }
    if (rq.path == "/api/xl-log") {  // XLoader's Test page reports what the engine does; GET reads it back
        if (rq.method == "POST") {
            if (rq.hdr["x-hal-editor"] != "1") { httpReply(c, 403, "text/plain", "forbidden\n"); return; }
            xl::appendLog(rq.body, queryParam(rq.query, "reset") == "1");
            httpReply(c, 200, "text/plain", "ok\n");
        } else if (rq.method == "GET") httpReply(c, 200, "text/plain; charset=utf-8", xl::readLog());
        else httpReply(c, 405, "text/plain", "method not allowed\n");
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
    {  // XLoader (the cached Castle web player core) and its probe page
        int st = 0;
        std::string ct, bd, ex;
        if (xl::route(rq.method, rq.path, st, ct, bd, ex)) { httpReply(c, st, ct.c_str(), bd, ex); return; }
    }
    httpReply(c, 404, "text/plain", "not found\n");
}

// serves the editor on this machine only, until Ctrl-C
// Ctrl-S in the deploy terminal restarts the session (picking up a newly installed hal)
static termios ttyOld;
static void (*prevInt)(int);
static void (*prevTerm)(int);
static void ttyRestore() { tcsetattr(STDIN_FILENO, TCSANOW, &ttyOld); }
static void onTtyStop(int sig) {
    ttyRestore();
    void (*prev)(int) = sig == SIGINT ? prevInt : prevTerm;
    if (prev != SIG_DFL && prev != SIG_IGN && prev != SIG_ERR) prev(sig);
    else { signal(sig, SIG_DFL); raise(sig); }
}
static bool ttyHotkeys() {
    // only in the foreground: a backgrounded job must not touch the terminal
    if (!isatty(STDIN_FILENO) || tcgetpgrp(STDIN_FILENO) != getpgrp() || tcgetattr(STDIN_FILENO, &ttyOld) != 0) return false;
    termios t = ttyOld;
    t.c_lflag &= ~(ICANON | ECHO);
    t.c_iflag &= ~IXON;  // otherwise the terminal swallows Ctrl-S as "pause output"
    t.c_cc[VMIN] = 1;
    t.c_cc[VTIME] = 0;
    prevInt = signal(SIGINT, onTtyStop);
    prevTerm = signal(SIGTERM, onTtyStop);
    return tcsetattr(STDIN_FILENO, TCSANOW, &t) == 0;
}

int deployCmd() {
    int srv = socket(AF_INET, SOCK_STREAM, 0);
    if (srv < 0) { fatal(std::string("unable to create socket: ") + strerror(errno)); return 128; }
    int one = 1;
    setsockopt(srv, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one);

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    // 1234 first; when it is taken (another hal deploy, say) the next easy-to-remember free port
    static const int PORTS[] = {EDITOR_PORT, 1212, 2222, 4321, 1111, 3333, 4444, 5555, 6666, 7777, 8888, 9999,
                                2121, 3434, 4545, 5656, 6767, 7878, 8989, 2020, 3030, 4040, 5050, 6060, 7070, 8080, 9090};
    int port = 0, lastErr = 0;
    for (int p : PORTS) {
        addr.sin_port = htons(p);
        if (bind(srv, (sockaddr*)&addr, sizeof addr) == 0) { port = p; break; }
        lastErr = errno;
        if (errno != EADDRINUSE && errno != EACCES) break;
    }
    if (!port) {
        fatal(std::string("unable to listen: no free port (") + strerror(lastErr) + ")");
        close(srv);
        return 128;
    }
    if (listen(srv, 16) < 0) {
        fatal("unable to listen on port " + std::to_string(port) + ": " + strerror(errno));
        close(srv);
        return 128;
    }
    servingPort = port;
    if (port != EDITOR_PORT) info("port " + std::to_string(EDITOR_PORT) + " is busy, using " + std::to_string(port) + " instead");
    std::string sessDeck, sessTitle;
    {
        json deck;
        std::string err;
        fs::path dir = editorDeck(deck, err);
        if (dir.empty()) { warning(err); hint("the editor needs a checked-out deck; run 'hal ok <deck>' and restart"); }
        else {
            sessDeck = str(deck, "deckId");
            sessTitle = str(deck, "title");
            info("Editing deck " + deckName(str(deck, "title"), str(deck, "deckId")));
            if (audioEnabled(dir)) {  // HPH: have the deck's audio locally before serving (reuses what is there)
                try { audioCmd({"pull"}); }
                catch (const std::exception& e) { warning(std::string("HPH: couldn't pull audio: ") + e.what()); }
            } else info("HPH: local audio is off for this deck ('hal audio on' to enable)");
        }
    }
    xl::backgroundSync();  // keeps XLoader current; HAL_NO_XL=1 (or HAL_NO_ENGINE=1) turns it off
    int sid = sessionRegister(port, sessDeck, sessTitle);
    info("Serving editor at http://localhost:" + std::to_string(port) + "/ (" +
         (sid ? "session " + std::to_string(sid) + "; Ctrl-C or 'hal rm -s " + std::to_string(sid) + "' to stop)" : "press Ctrl-C to stop)"));

    bool keys = ttyHotkeys();
    if (keys) info("press Ctrl-S to restart");
    for (;;) {
        pollfd fds[2] = {{srv, POLLIN, 0}, {keys ? STDIN_FILENO : -1, POLLIN, 0}};
        if (poll(fds, 2, -1) < 0 && errno == EINTR) continue;
        if (fds[1].revents) {
            char ch = 0;
            if (read(STDIN_FILENO, &ch, 1) != 1) { ttyRestore(); keys = false; }
            else if (ch == 0x13) {  // Ctrl-S
                info("restarting...");
                ttyRestore();
                sessionUnregister();
                close(srv);
                execlp("hal", "hal", "deploy", (char*)nullptr);  // same directory, so the same deck
                fatal(std::string("restart failed: ") + strerror(errno));
                return 128;
            }
        }
        if (!(fds[0].revents & POLLIN)) continue;
        int c = accept(srv, nullptr, nullptr);
        if (c < 0) {
            if (errno == EINTR || errno == ECONNABORTED) continue;
            if (keys) ttyRestore();
            sessionUnregister();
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
