/**
 * @file audio/hph.cpp
 * @brief Local audio + HPH hints. See hph.hpp.
 */
#include "common.hpp"
#include "audio/hph.hpp"
#include "core/config.hpp"
#include "core/files.hpp"
#include "core/typo.hpp"
#include "core/ui.hpp"
#include "core/util.hpp"
#include "net/api.hpp"
#include "net/http.hpp"
#include "repo/workspace.hpp"

namespace hal {

int g_audioOverride = 0;
static std::mutex g_mu;  // guards .hal/audio.json (scenes are localized on several threads)

static std::string audioBase() {
    const char* e = std::getenv("HAL_AUDIO_BASE");  // tests only
    return (e && *e) ? e : "https://audio.castle.xyz/";
}

// ---- registry: .hal/audio.json = {"enabled":true,"files":{"<hash>":{"path","url","sha"}}} ----
static fs::path regPath(const fs::path& d) { return d / ".hal" / "audio.json"; }

static ojson loadReg(const fs::path& d) {
    ojson r;
    std::string t;
    if (readFileText(regPath(d), t)) { try { r = ojson::parse(t); } catch (...) {} }
    if (!r.is_object()) r = ojson::object();
    if (!r.contains("files") || !r["files"].is_object()) r["files"] = ojson::object();
    return r;
}
static void saveReg(const fs::path& d, const ojson& r) { writeFileText(regPath(d), r.dump(2) + "\n"); }

static std::string jstr(const ojson& o, const char* k) {
    if (o.is_object()) { auto it = o.find(k); if (it != o.end() && it->is_string()) return it->get<std::string>(); }
    return "";
}

static ojson regGet(const fs::path& d, const std::string& hash) {
    if (hash.empty()) return ojson();
    std::lock_guard<std::mutex> lk(g_mu);
    ojson r = loadReg(d);
    auto it = r["files"].find(hash);
    return it == r["files"].end() ? ojson() : *it;
}
static void regSet(const fs::path& d, const std::string& hash, const ojson& ent) {
    std::lock_guard<std::mutex> lk(g_mu);
    ojson r = loadReg(d);
    r["files"][hash] = ent;
    saveReg(d, r);
}

std::string hphHash(const std::string& relPath) { return fnv64(relPath); }

bool audioEnabled(const fs::path& d) {
    if (g_audioOverride != 0) return g_audioOverride > 0;
    json cfg = readConfig();  // global switch (hal audio global on|off) beats the per-deck setting
    std::string gl = cfg.contains("localAudio") && cfg["localAudio"].is_string() ? cfg["localAudio"].get<std::string>() : "";
    if (gl == "off") return false;
    if (gl == "on") return true;
    std::lock_guard<std::mutex> lk(g_mu);
    ojson r = loadReg(d);
    return !(r.contains("enabled") && r["enabled"].is_boolean() && !r["enabled"].get<bool>());
}
void audioSetEnabled(const fs::path& d, bool on) {
    std::lock_guard<std::mutex> lk(g_mu);
    ojson r = loadReg(d);
    if (r.contains("enabled") && r["enabled"].is_boolean() && r["enabled"].get<bool>() == on) return;
    r["enabled"] = on;
    saveReg(d, r);
}

// ---- files ----
static bool readBin(const fs::path& p, std::string& out) {
    std::ifstream f(p, std::ios::binary);
    if (!f) return false;
    std::ostringstream ss;
    ss << f.rdbuf();
    out = ss.str();
    return true;
}
static std::string fileSha(const fs::path& p) {
    std::string b;
    return readBin(p, b) ? fnv64(b) : "";
}
static bool writeBin(const fs::path& p, const std::string& data) {
    std::error_code ec;
    fs::create_directories(p.parent_path(), ec);
    fs::path tmp = p;
    tmp += ".part" + std::to_string((unsigned long)std::hash<std::thread::id>()(std::this_thread::get_id()));
    {
        std::ofstream f(tmp, std::ios::binary | std::ios::trunc);
        if (!f) return false;
        f.write(data.data(), (std::streamsize)data.size());
        if (!f) return false;
    }
    fs::rename(tmp, p, ec);
    return !ec;
}

// "audio/foo.mp3": relative, inside the deck, no ".."
static bool safeRel(const std::string& rel) {
    if (rel.empty() || rel[0] == '/' || rel.find('\\') != std::string::npos) return false;
    fs::path p(rel);
    for (const fs::path part : p) if (part == "..") return false;
    return rel.rfind("audio/", 0) == 0 && rel.size() > 6;
}

// https://audio.castle.xyz/<name> -> <name> (".mp3" added when the URL has no extension)
static bool parseAudioUrl(const std::string& url, std::string& name) {
    for (std::string base : {std::string("https://audio.castle.xyz/"), audioBase()}) {
        if (url.rfind(base, 0) != 0) continue;
        std::string rest = url.substr(base.size());
        rest = rest.substr(0, rest.find_first_of("?#"));
        if (rest.empty() || rest.find("..") != std::string::npos) return false;
        for (unsigned char ch : rest) if (!(std::isalnum(ch) || ch == '-' || ch == '_' || ch == '.')) return false;
        if (rest.find('.') == std::string::npos) rest += ".mp3";
        name = rest;
        return true;
    }
    return false;
}

static bool isSound(const ojson& o) {
    if (!o.is_object() || jstr(o, "name") != "play sound") return false;
    auto it = o.find("params");
    return it != o.end() && it->is_object();
}
static bool isHphParams(const ojson& o) {
    return o.is_object() && jstr(o, "note").rfind(HPH_PREFIX, 0) == 0;
}
static std::string noteText(const std::string& rel) { return std::string(HPH_PREFIX) + hphHash(rel) + ")]"; }
static std::string hashOfNote(const std::string& note) {
    size_t a = std::strlen(HPH_PREFIX), b = note.find(')', a);
    return b == std::string::npos ? "" : note.substr(a, b - a);
}

struct Ctx {
    fs::path dir;
    bool pre = false;      // push side (upload) instead of download side
    bool dry = false;      // count only
    bool enabled = true;
    bool changed = false;
    HphReport* rep = nullptr;
};

// upload one local file; reuses the earlier upload while the file is unchanged
static bool uploadLocal(Ctx& c, const std::string& rel, std::string& url, std::string& why) {
    fs::path f = c.dir / rel;
    std::error_code ec;
    if (!fs::is_regular_file(f, ec)) { why = "missing file " + rel; return false; }
    std::string sha = fileSha(f), h = hphHash(rel);
    ojson ent = regGet(c.dir, h);
    if (ent.is_object() && !jstr(ent, "url").empty() && jstr(ent, "sha") == sha) { url = jstr(ent, "url"); return true; }
    try {
        json r = apiUploadFile("mutation uploadAudioFile($file: Upload!) { uploadAudioFile(file: $file) { fileId url } }",
                               "file", f, "audio/mpeg");
        std::string id = str(r["data"]["uploadAudioFile"], "fileId");
        if (id.empty()) { why = "Castle returned no fileId for " + rel; return false; }
        url = audioBase() + id + ".mp3";  // the app builds the same URL from the fileId
        regSet(c.dir, h, ojson{{"path", rel}, {"url", url}, {"sha", sha}});
        return true;
    } catch (const std::exception& e) { why = rel + ": " + e.what(); return false; }
}

static void fail(Ctx& c, const std::string& why) {
    c.rep->failed++;
    c.rep->errors.push_back(why);
}

// the audio a `play sound` response plays; makes it local (or uploads it). Returns its deck path, "" = no hint
static std::string soundRel(Ctx& c, ojson& snd, const std::string& hintHash) {
    ojson& pr = snd["params"];
    for (const char* key : {"uploadUrl", "recordingUrl"}) {
        std::string url = jstr(pr, key);
        if (url.empty()) continue;

        if (url.rfind("local:", 0) == 0) {  // a file put next to the deck: goes to Castle on push
            std::string rel = url.substr(6);
            if (!safeRel(rel)) { fail(c, "bad local audio path: " + rel); return ""; }
            if (!c.pre) return "";
            if (c.dry) { c.rep->pending++; return rel; }
            std::string nu, why;
            if (!uploadLocal(c, rel, nu, why)) { fail(c, why); return ""; }
            pr[key] = nu;
            c.rep->uploaded++;
            c.changed = true;
            return rel;
        }

        std::string name;
        if (!parseAudioUrl(url, name)) continue;
        std::string rel = "audio/" + name;

        ojson ent = regGet(c.dir, hintHash);  // already hinted for this very URL: keep its path
        if (ent.is_object() && jstr(ent, "url") == url && safeRel(jstr(ent, "path")) &&
            fs::exists(c.dir / jstr(ent, "path"))) {
            rel = jstr(ent, "path");
            if (c.pre) {  // the local file was replaced since it was downloaded/uploaded
                std::string sha = fileSha(c.dir / rel);
                if (!sha.empty() && sha != jstr(ent, "sha")) {
                    if (c.dry) { c.rep->pending++; return rel; }
                    std::string nu, why;
                    if (!uploadLocal(c, rel, nu, why)) { fail(c, why); return rel; }
                    pr[key] = nu;
                    c.rep->uploaded++;
                    c.changed = true;
                }
            }
            return rel;
        }
        if (c.pre || !c.enabled || c.dry) return "";

        fs::path f = c.dir / rel;
        std::error_code ec;
        if (fs::exists(f, ec)) c.rep->reused++;
        else {
            try {
                std::string data = httpGet(url);
                if (!writeBin(f, data)) throw std::runtime_error("cannot write " + rel);
                c.rep->downloaded++;
            } catch (const std::exception& e) { fail(c, url + ": " + e.what()); return ""; }
        }
        ojson cur = regGet(c.dir, hphHash(rel));
        if (!cur.is_object() || jstr(cur, "url") != url)
            regSet(c.dir, hphHash(rel), ojson{{"path", rel}, {"url", url}, {"sha", fileSha(f)}});
        return rel;
    }
    return "";
}

// true = the sound got wrapped in a new note (the caller then walks the wrapped sound)
static bool handleSound(Ctx& c, ojson& snd, ojson* noteParams) {
    std::string hh = noteParams ? hashOfNote(jstr(*noteParams, "note")) : "";
    std::string rel = soundRel(c, snd, hh);
    if (rel.empty()) return false;
    std::string text = noteText(rel);
    if (noteParams) {
        if (jstr(*noteParams, "note") != text) {
            (*noteParams)["note"] = text;
            c.changed = true;
        }
        return false;
    }
    if (c.dry) return false;
    ojson inner(std::move(snd));
    ojson params = ojson::object();
    params["note"] = text;
    params["nextResponse"] = std::move(inner);
    ojson note = ojson::object();
    note["name"] = "note";
    note["behaviorId"] = 16;
    note["params"] = std::move(params);
    snd = std::move(note);
    c.rep->noted++;
    c.changed = true;
    return true;
}

static void walk(Ctx& c, ojson& node);
static void descend(Ctx& c, ojson& v, bool wrapped) {
    if (wrapped) walk(c, v["params"]["nextResponse"]);  // children of the sound we just wrapped
    else walk(c, v);
}
static void walk(Ctx& c, ojson& node) {
    if (node.is_array()) {
        for (auto& v : node) {
            bool w = isSound(v) ? handleSound(c, v, nullptr) : false;
            descend(c, v, w);
        }
        return;
    }
    if (!node.is_object()) return;
    bool hph = isHphParams(node);
    for (auto it = node.begin(); it != node.end(); ++it) {
        ojson& v = it.value();
        bool w = false;
        if (isSound(v)) w = handleSound(c, v, (hph && it.key() == "nextResponse") ? &node : nullptr);
        descend(c, v, w);
    }
}

static std::string run(const fs::path& dir, const std::string& scene, bool pre, bool dry, HphReport* rep) {
    HphReport local;
    if (!rep) rep = &local;
    bool has = scene.find(audioBase()) != std::string::npos || scene.find("https://audio.castle.xyz/") != std::string::npos ||
               (pre && scene.find("local:") != std::string::npos);
    if (!has) return scene;
    Ctx c;
    c.dir = dir; c.pre = pre; c.dry = dry; c.rep = rep;
    c.enabled = audioEnabled(dir);
    if (!pre && !c.enabled) return scene;
    ojson j;
    try { j = ojson::parse(scene); } catch (...) { return scene; }
    walk(c, j);
    if (!c.changed) return scene;
    return pre ? j.dump() : j.dump(2);
}

std::string hphLocalize(const fs::path& dir, const std::string& scene, HphReport* rep) {
    if (g_audioOverride != 0) audioSetEnabled(dir, g_audioOverride > 0);  // --audio / --no-audio is remembered
    return run(dir, scene, false, false, rep);
}
std::string hphPrepush(const fs::path& dir, const std::string& scene, HphReport* rep) {
    return run(dir, scene, true, false, rep);
}
size_t hphPendingUploads(const fs::path& dir, const std::string& scene) {
    HphReport r;
    run(dir, scene, true, true, &r);
    return r.pending;
}

bool hphResolve(const fs::path& dir, const std::string& hash, fs::path& file) {
    ojson ent = regGet(dir, hash);
    std::string rel = jstr(ent, "path");
    if (!safeRel(rel)) return false;
    std::error_code ec;
    if (!fs::is_regular_file(dir / rel, ec)) return false;
    file = dir / rel;
    return true;
}

std::string hphPlaybackRewrite(const fs::path& dir, const std::string& scene, const std::string& prefix) {
    std::string out = scene;
    auto rep = [&](const std::string& from, const std::string& to) {
        if (from.empty()) return;
        for (size_t p = 0; (p = out.find(from, p)) != std::string::npos; p += to.size()) out.replace(p, from.size(), to);
    };
    ojson r;
    { std::lock_guard<std::mutex> lk(g_mu); r = loadReg(dir); }
    for (auto it = r["files"].begin(); it != r["files"].end(); ++it) {
        fs::path f;
        if (!hphResolve(dir, it.key(), f)) continue;
        std::string to = prefix + it.key() + ".mp3";
        rep(jstr(it.value(), "url"), to);
        rep("local:" + jstr(it.value(), "path"), to);
    }
    return out;
}

// ---- hal audio [status|pull|on|off] ----
static fs::path deckForCmd() {
    bool fromMem = false;
    fs::path d = resolveEditDeckDir(&fromMem);
    if (d.empty()) { error("not inside a hal deck"); hint("run 'hal ok <deck>' first, or cd into one"); }
    return d;
}

int audioCmd(const std::vector<std::string>& a) {
    std::string sub = a.empty() ? "status" : lowerStr(a[0]);
    if (sub == "global") {  // one switch for every deck: on | off | default (back to per-deck)
        std::string v = a.size() > 1 ? lowerStr(a[1]) : "";
        if (v != "on" && v != "off" && v != "default") { error("usage: hal audio global on|off|default"); return 129; }
        setConfigKey("localAudio", v);
        say("local audio (all decks): " + (v == "default" ? std::string("per-deck setting") : v));
        return 0;
    }
    {  // a typo'd subcommand is reported before anything looks for a deck
        static const std::vector<std::string> SUBS = {"status", "pull", "upload", "on", "off", "global"};
        if (std::find(SUBS.begin(), SUBS.end(), sub) == SUBS.end()) {
            error("'" + sub + "' is not a hal audio command");
            printSimilar(similarTo(sub, SUBS));
            usage("hal audio [status|pull|upload|on|off|global on|off|default]");
            return 129;
        }
    }
    fs::path dir = deckForCmd();
    if (dir.empty()) return 1;

    if (sub == "on" || sub == "off") {
        audioSetEnabled(dir, sub == "on");
        say(sub == "on" ? "local audio: on (next 'hal ok' / 'hal audio pull' downloads it)" : "local audio: off (audio stays as links)");
        return 0;
    }

    if (sub == "pull" || sub == "upload") {  // localize the scenes already on disk (decks cloned before HPH existed)
        const bool up = sub == "upload";
        if (!up && g_audioOverride == 0) audioSetEnabled(dir, true);
        json state = readJsonFile(dir / ".hal" / "state.json");
        HphReport rep;
        size_t touched = 0;
        std::error_code ec;
        if (fs::is_directory(dir / "cards", ec))
            for (auto& e : fs::directory_iterator(dir / "cards")) {
                fs::path sp = e.path() / "scene.json";
                std::string text;
                if (!readFileText(sp, text)) continue;
                std::string next = text;
                if (up) {  // upload now: local: files and changed hinted files go to Castle, URLs swapped in
                    std::string compact = normScene(text, "scene"), sw = hphPrepush(dir, compact, &rep);
                    if (sw != compact) next = nlohmann::ordered_json::parse(sw).dump(2);
                } else next = hphLocalize(dir, text, &rep);
                if (next == text) continue;
                std::string cid = e.path().filename().string();
                bool edited = true;
                try { edited = state.is_object() && state.contains("cards") && state["cards"].contains(cid) &&
                               fnv64(normScene(text, "scene")) != str(state["cards"][cid], "sceneHash"); } catch (...) {}
                writeFileText(sp, next + (next.empty() || next.back() == '\n' ? "" : "\n"));
                if (!edited && state.is_object()) state["cards"][cid]["sceneHash"] = fnv64(normScene(next, "scene"));
                touched++;
            }
        if (state.is_object()) writeFileText(dir / ".hal" / "state.json", state.dump(2) + "\n");
        if (up) say("audio: " + std::to_string(rep.uploaded) + " uploaded in " + plural(touched, "card"));
        else say("audio: " + std::to_string(rep.downloaded) + " downloaded, " + std::to_string(rep.reused) + " already local, " +
            std::to_string(rep.noted) + " HPH notes added in " + plural(touched, "card"));
        for (auto& m : rep.errors) error(m);
        if (touched) hint("scenes changed (HPH notes): 'hal commit -m \"HPH\"' to keep them");
        return rep.failed ? 1 : 0;
    }

    if (sub != "status") { error("usage: hal audio [status|pull|upload|on|off|global on|off|default]"); return 129; }

    {
        json cfg = readConfig();
        std::string gl = cfg.contains("localAudio") && cfg["localAudio"].is_string() ? cfg["localAudio"].get<std::string>() : "";
        say(std::string("local audio: ") + (audioEnabled(dir) ? "on" : "off") +
            ((gl == "on" || gl == "off") ? " (global override: " + gl + ")" : ""));
    }
    ojson r;
    { std::lock_guard<std::mutex> lk(g_mu); r = loadReg(dir); }
    std::set<std::string> known;
    size_t n = 0;
    for (auto it = r["files"].begin(); it != r["files"].end(); ++it) {
        std::string rel = jstr(it.value(), "path");
        known.insert(rel);
        std::error_code ec;
        std::string st = !fs::exists(dir / rel, ec) ? "missing"
                         : fileSha(dir / rel) != jstr(it.value(), "sha") ? "changed locally, uploads on next push"
                                                                         : "in sync";
        say("  " + rel + "  [" + it.key() + "]  " + st);
        n++;
    }
    std::error_code ec;
    if (fs::is_directory(dir / "audio", ec))
        for (auto& e : fs::recursive_directory_iterator(dir / "audio")) {
            if (!e.is_regular_file()) continue;
            std::string rel = fs::relative(e.path(), dir).string();
            if (rel.find(".part") != std::string::npos || known.count(rel)) continue;
            say("  " + rel + "  new: set a sound's uploadUrl to \"local:" + rel + "\", it uploads on push");
            n++;
        }
    if (!n) say("  no audio files yet");
    return 0;
}

}  // namespace hal
