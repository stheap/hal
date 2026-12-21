/**
 * @file routes.cpp
 * @brief XLoader's HTTP side, mounted by the editor server. Serves the cached player core plus the
 *        probe page (/engine) and the Test page (/engine/play) embedded from src/xl/pages.
 */
#include "common.hpp"
#include "core/config.hpp"
#include "core/files.hpp"
#include "core/ui.hpp"
#include "core/util.hpp"
#include "xl/xl.hpp"
#include "xl/internal.hpp"
#include "xl_probe_page.hpp"
#include "xl_play_page.hpp"

namespace hal::xl {

bool route(const std::string& method, const std::string& rawPath, int& status, std::string& ctype,
                 std::string& body, std::string& extra) {
    // the engine's own localhost mode fetches /player/<file>; map that onto the cache
    std::string path = rawPath.rfind("/player/", 0) == 0 ? "/engine/" + rawPath.substr(8) : rawPath;
    if (path != "/engine" && path.rfind("/engine/", 0) != 0) return false;
    // the threaded engine needs a cross-origin isolated page, so every reply carries these
    extra = "Cross-Origin-Opener-Policy: same-origin\r\nCross-Origin-Embedder-Policy: credentialless\r\nCross-Origin-Resource-Policy: same-origin\r\n";
    if (method != "GET") { status = 405; ctype = "text/plain"; body = "method not allowed\n"; return true; }
    if (path == "/engine/play") { status = 200; ctype = "text/html; charset=utf-8"; body = XL_PLAY_PAGE; return true; }
    if (path == "/engine") { status = 200; ctype = "text/html; charset=utf-8"; body = XL_PROBE_PAGE; return true; }
    if (path == "/engine/status.json") {
        json o = json::object();
        for (auto& v : VARIANTS) {
            json m = manifest(v);
            o[v] = m.is_null() ? json(nullptr) : json{{"tag", m["tag"]}, {"fetchedAt", m["fetchedAt"]}, {"files", m["files"]}, {"gated", m["gated"]}};
        }
        status = 200; ctype = "application/json"; body = o.dump();
        return true;
    }
    std::string rest = path.substr(8);  // <variant>/<file>
    size_t slash = rest.find('/');
    std::string variant = slash == std::string::npos ? "" : rest.substr(0, slash);
    std::string file = slash == std::string::npos ? "" : rest.substr(slash + 1);
    status = 404; ctype = "text/plain"; body = "not found\n";
    if (!validVariant(variant) || !safeName(file)) return true;
    fs::path d = currentDir(variant);
    if (d.empty() || !readFileText(d / file, body)) { body = "not cached\n"; return true; }
    status = 200; ctype = ctypeOf(file);
    return true;
}

}  // namespace hal::xl
