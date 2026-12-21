/**
 * @file cmd.cpp
 * @brief The `hal xl` command and the background refresh that `hal deploy` starts.
 */
#include "common.hpp"
#include "core/config.hpp"
#include "core/files.hpp"
#include "core/typo.hpp"
#include "core/ui.hpp"
#include "core/util.hpp"
#include "xl/xl.hpp"
#include "xl/internal.hpp"

namespace hal::xl {

void backgroundSync() {
    if (std::getenv("HAL_NO_ENGINE") || std::getenv("HAL_NO_XL")) return;
    std::thread([] {
        for (auto& v : VARIANTS) {
            try {
                State st = refresh(v, false);
                if (st.updated) info("XLoader (" + v + "): " + st.note);
            } catch (...) {}
        }
    }).detach();
}

static std::string kb(long long n) { return n >= 1048576 ? std::to_string(n / 1048576) + " MB" : std::to_string(n / 1024) + " KB"; }

int cmd(const std::vector<std::string>& a) {
    std::string sub = a.empty() ? "status" : a[0];
    if (sub == "path") { say(root().string()); return 0; }
    if (sub == "update") {
        int bad = 0;
        for (auto& v : VARIANTS) {
            State st = refresh(v, true);
            say(v + ": " + st.note);
            if (!st.online || st.tag.empty()) bad++;
        }
        return bad ? 1 : 0;
    }
    if (sub != "status") {
        error("'" + sub + "' is not a hal xl command");
        printSimilar(similarTo(sub, {"status", "update", "path"}));
        usage("hal xl [status|update|path]");
        return 129;
    }
    for (auto& v : VARIANTS) {
        json m = manifest(v);
        if (m.is_null()) { say(v + ": not cached (run 'hal xl update')"); continue; }
        std::string line = v + ": " + m["tag"].get<std::string>() + ", fetched " + m["fetchedAt"].get<std::string>();
        for (auto& [n, f] : m["files"].items()) line += "\n   " + n + "  " + kb(f["bytes"].get<long long>());
        for (auto& g : m["gated"]) line += "\n   " + g.get<std::string>() + "  not served at this path (CDN answers 403, same as for a missing file)";
        say(line);
    }
    return 0;
}

}  // namespace hal::xl
