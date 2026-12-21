/**
 * @file cache.cpp
 * @brief XLoader's cache: where builds live on disk, how a newer build is detected, downloaded
 *        (size and wasm-magic checked, atomic swap) and pruned, and what is used when offline.
 */
#include "common.hpp"
#include "core/config.hpp"
#include "core/files.hpp"
#include "core/ui.hpp"
#include "core/util.hpp"
#include "xl/xl.hpp"
#include "xl/internal.hpp"

namespace hal::xl {

bool validVariant(const std::string& v) { return v == "main" || v == "nothread"; }

bool safeName(const std::string& n) {
    if (n.empty() || n[0] == '.' || n.size() > 64) return false;
    for (char ch : n) if (!(std::isalnum((unsigned char)ch) || ch == '.' || ch == '-' || ch == '_')) return false;
    return true;
}

std::string ctypeOf(const std::string& n) {
    auto ends = [&](const char* e) { size_t l = std::strlen(e); return n.size() >= l && n.compare(n.size() - l, l, e) == 0; };
    if (ends(".js")) return "text/javascript";
    if (ends(".wasm")) return "application/wasm";
    return "application/octet-stream";
}

static fs::path stateFile() { return root() / "state.json"; }

static long lastCheck(const std::string& variant) {
    json s = readJsonFile(stateFile());
    return s.is_object() && s.contains(variant) && s[variant].is_number() ? s[variant].get<long>() : 0;
}

static void setLastCheck(const std::string& variant) {
    json s = readJsonFile(stateFile());
    if (!s.is_object()) s = json::object();
    s[variant] = (long)std::time(nullptr);
    writeFileText(stateFile(), s.dump(1));
}

fs::path currentDir(const std::string& variant, std::string* tagOut) {
    std::string tag;
    if (!readFileText(root() / variant / "current", tag)) return {};
    tag = trimStr(tag);
    if (!safeName(tag)) return {};
    fs::path d = root() / variant / tag;
    std::error_code ec;
    if (!fs::exists(d / "manifest.json", ec)) return {};
    if (tagOut) *tagOut = tag;
    return d;
}

static std::string nowIso() {
    char b[32];
    std::time_t t = std::time(nullptr);
    std::strftime(b, sizeof b, "%Y-%m-%dT%H:%M:%SZ", std::gmtime(&t));
    return b;
}

// keeps the current engine and one older one; stale temp dirs from a crashed download go too
static void prune(const std::string& variant, const std::string& keepTag) {
    std::error_code ec;
    std::vector<std::pair<fs::file_time_type, fs::path>> old;
    for (auto& e : fs::directory_iterator(root() / variant, ec)) {
        if (!e.is_directory(ec)) continue;
        std::string n = e.path().filename().string();
        if (n.rfind(".tmp-", 0) == 0) { fs::remove_all(e.path(), ec); continue; }
        if (n != keepTag) old.push_back({fs::last_write_time(e.path(), ec), e.path()});
    }
    std::sort(old.begin(), old.end(), [](auto& a, auto& b) { return a.first > b.first; });
    for (size_t i = 1; i < old.size(); i++) fs::remove_all(old[i].second, ec);
}

static bool hasMagic(const fs::path& p) {  // every wasm module starts with 00 61 73 6d
    std::ifstream f(p, std::ios::binary);
    char m[4] = {};
    f.read(m, 4);
    return f.gcount() == 4 && m[0] == 0 && m[1] == 'a' && m[2] == 's' && m[3] == 'm';
}

fs::path root() { return configDir() / "engine"; }

json manifest(const std::string& variant) {
    if (!validVariant(variant)) return nullptr;
    fs::path d = currentDir(variant);
    if (d.empty()) return nullptr;
    json m = readJsonFile(d / "manifest.json");
    return m.is_object() ? m : json(nullptr);
}

State cached(const std::string& variant) {
    State st;
    st.variant = variant;
    st.checked = false;
    std::string tag;
    if (validVariant(variant) && !currentDir(variant, &tag).empty()) {
        st.tag = tag;
        json m = manifest(variant);
        if (m.is_object() && m.contains("gated")) for (auto& g : m["gated"]) st.gated.push_back(g.get<std::string>());
        st.note = "using cached XLoader " + tag;
    } else {
        st.note = "no XLoader cached yet";
    }
    return st;
}

State refresh(const std::string& variant, bool force) {
    State st = cached(variant);
    if (!validVariant(variant)) { st.note = "unknown variant"; return st; }
    std::error_code ec;
    fs::create_directories(root() / variant, ec);

    if (!force && !st.tag.empty() && std::time(nullptr) - lastCheck(variant) < RECHECK_SECS) {
        st.note = "XLoader " + st.tag + " checked recently";
        return st;
    }

    // ask the CDN about every file; the version ids decide whether anything changed
    struct Remote { std::string name; Head h; };
    std::vector<Remote> remote;
    std::vector<std::string> names = CORE;
    names.insert(names.end(), EXTRA.begin(), EXTRA.end());
    for (auto& n : names) {
        Head h = headOf(CDN + variant + "/" + n);
        if (!h.net && n == CORE[0]) {  // cannot reach the CDN: carry on with whatever is cached
            st.online = false;
            st.note = st.tag.empty() ? "offline and no XLoader cached" : "offline, using cached XLoader " + st.tag;
            return st;
        }
        remote.push_back({n, h});
    }
    st.checked = true;

    std::string sig;
    std::vector<std::string> gated, absent;
    for (auto& r : remote) {
        if (r.h.code == 200) sig += r.name + "=" + r.h.etag + "|" + r.h.vid + "|" + std::to_string(r.h.len) + ";";
        else if (r.h.code == 401 || r.h.code == 403) gated.push_back(r.name);
        else if (r.h.code == 404) absent.push_back(r.name);
    }
    for (auto& n : CORE)
        for (auto& r : remote)
            if (r.name == n && r.h.code != 200) {
                st.note = "the CDN did not serve " + n + " (HTTP " + std::to_string(r.h.code) + ")";
                return st;  // keep whatever was cached
            }

    std::string tag = fnv64(sig);
    st.gated = gated;
    if (!st.tag.empty() && st.tag == tag) {
        setLastCheck(variant);
        st.note = "XLoader " + tag + " is up to date";
        return st;
    }

    // download into a temp dir, verify, then swap in
    fs::path tmp = root() / variant / (".tmp-" + std::to_string((long)getpid()));
    fs::remove_all(tmp, ec);
    fs::create_directories(tmp, ec);
    json files = json::object();
    for (auto& r : remote) {
        if (r.h.code != 200) continue;
        std::string err;
        if (!download(CDN + variant + "/" + r.name, tmp / r.name, err)) {
            fs::remove_all(tmp, ec);
            st.online = err.find("HTTP") == std::string::npos;
            st.note = "downloading " + r.name + " failed (" + err + "); keeping " + (st.tag.empty() ? std::string("nothing") : st.tag);
            return st;
        }
        long long got = (long long)fs::file_size(tmp / r.name, ec);
        bool good = got > 0 && (r.h.len < 0 || got == r.h.len);
        if (r.name == "castle-core.wasm") good = good && hasMagic(tmp / r.name);
        if (!good) {
            fs::remove_all(tmp, ec);
            st.note = r.name + " came down damaged; keeping " + (st.tag.empty() ? std::string("nothing") : st.tag);
            return st;
        }
        files[r.name] = {{"bytes", got}, {"etag", r.h.etag}, {"versionId", r.h.vid}};
    }
    json m = {{"variant", variant}, {"tag", tag}, {"fetchedAt", nowIso()}, {"source", CDN + variant + "/"},
              {"files", files}, {"gated", gated}, {"absent", absent}};
    writeFileText(tmp / "manifest.json", m.dump(1));

    fs::path dst = root() / variant / tag;
    fs::remove_all(dst, ec);
    fs::rename(tmp, dst, ec);
    if (ec) { fs::remove_all(tmp, ec); st.note = "could not store XLoader: " + ec.message(); return st; }
    fs::path cur = root() / variant / "current", curTmp = root() / variant / ".current.tmp";
    writeFileText(curTmp, tag + "\n");
    fs::rename(curTmp, cur, ec);  // atomic: readers see the old or the new engine, never half of one
    if (ec) { st.note = "could not switch to the new XLoader: " + ec.message(); return st; }
    prune(variant, tag);
    setLastCheck(variant);

    st.updated = true;
    st.tag = tag;
    st.note = "downloaded XLoader " + tag;
    return st;
}

}  // namespace hal::xl
