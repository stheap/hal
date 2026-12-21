/**
 * @file cmd/me.cpp
 * @brief hal me: the logged-in user's name and profile counts.
 *
 * The query shape (me { username followersCount followingCount }) is the one
 * Castle's own app uses for the profile screen. Decks are counted by paging
 * decksForUser and tallying each deck's visibility (public/unlisted/private).
 */
#include "common.hpp"
#include "cmd/me.hpp"
#include "core/ui.hpp"
#include "net/api.hpp"
#include <map>
#include <set>

namespace hal {

static std::string num(const json& v) {
    if (v.is_number_integer()) return std::to_string(v.get<long long>());
    if (v.is_number()) return std::to_string((long long)v.get<double>());
    return "?";
}

int meCmd() {
    json j;
    try {
        j = apiSoft("query { me { userId username followersCount followingCount } }");
    } catch (const std::exception& e) { fatal(e.what()); return 1; }
    if (hasErrors(j)) { fatal(firstError(j)); return 1; }
    const json& m = j["data"]["me"];
    if (!m.is_object()) { fatal("not logged in"); return 128; }

    // every deck of the user, paged by lastModified, tallied by visibility
    std::map<std::string, int> byVis;
    int total = 0;
    bool ok = true;
    try {
        std::set<std::string> seen;
        std::string before;
        for (int page = 0; page < 200; page++) {
            std::string cursor = before.empty() ? "" : ", lastModifiedBefore: " + json(before).dump();
            json r = apiSoft("query($userId: ID!) { decksForUser(userId: $userId, limit: 100, filter: recent_edited" + cursor +
                             ") { deckId visibility lastModified } }", {{"userId", m.value("userId", "")}});
            if (hasErrors(r)) { ok = false; break; }
            const json& batch = r["data"]["decksForUser"];
            if (!batch.is_array() || batch.empty()) break;
            size_t fresh = 0;
            for (auto& d : batch) {
                if (!seen.insert(d.value("deckId", "")).second) continue;
                fresh++; total++;
                std::string v = d.value("visibility", "");
                for (auto& c : v) c = (char)tolower((unsigned char)c);
                byVis[v.empty() ? "unknown" : v]++;
            }
            before = batch.back().value("lastModified", "");
            if (!fresh || batch.size() < 100 || before.empty()) break;
        }
    } catch (...) { ok = false; }

    std::cout << "hello, " << m.value("username", "") << "\n"
              << num(m["followersCount"]) << " followers \xE2\x80\xA2 "
              << num(m["followingCount"]) << " following \xE2\x80\xA2 "
              << (ok ? std::to_string(total) : std::string("?")) << " decks\n";
    if (ok && total) {
        std::cout << "  ";
        bool first = true;
        for (const char* k : {"public", "unlisted", "private"}) {
            if (!first) std::cout << " \xE2\x80\xA2 ";
            first = false;
            std::cout << byVis[k] << " " << k;
            byVis.erase(k);
        }
        for (auto& [k, n] : byVis) std::cout << " \xE2\x80\xA2 " << n << " " << k;
        std::cout << "\n";
    }
    return 0;
}

}  // namespace hal
