/**
 * @file core/typo.hpp
 * @brief Typo hints, the way git does it: "The most similar command is ...".
 *
 * Header-only on purpose (no CMake change). Score = Damerau-Levenshtein distance (a swapped pair is one
 * edit); a prefix of an option counts as 1. The best-scoring options are shown, if the best one is near enough.
 */
#pragma once
#include "common.hpp"
#include "core/util.hpp"
#include <algorithm>
#include <iostream>
#include <set>
#include <sstream>

namespace hal {

/// Optimal-string-alignment distance: insert, delete, replace and swap-neighbours all cost 1.
inline size_t editDistance(const std::string& a, const std::string& b) {
    const size_t n = a.size(), m = b.size();
    std::vector<std::vector<size_t>> d(n + 1, std::vector<size_t>(m + 1, 0));
    for (size_t i = 0; i <= n; i++) d[i][0] = i;
    for (size_t j = 0; j <= m; j++) d[0][j] = j;
    for (size_t i = 1; i <= n; i++)
        for (size_t j = 1; j <= m; j++) {
            size_t cost = a[i - 1] == b[j - 1] ? 0 : 1;
            d[i][j] = std::min({d[i - 1][j] + 1, d[i][j - 1] + 1, d[i - 1][j - 1] + cost});
            if (i > 1 && j > 1 && a[i - 1] == b[j - 2] && a[i - 2] == b[j - 1])
                d[i][j] = std::min(d[i][j], d[i - 2][j - 2] + 1);
        }
    return d[n][m];
}

/// How many edits a typo of this length may have and still be worth a hint.
inline size_t typoLimit(size_t len) { return len <= 3 ? 1 : (len <= 6 ? 2 : 3); }

namespace typo_detail {
inline std::vector<std::string> best(std::vector<std::pair<size_t, std::string>> scored, size_t wordLen, size_t max) {
    std::vector<std::string> out;
    if (scored.empty()) return out;
    std::stable_sort(scored.begin(), scored.end(), [](const auto& x, const auto& y) { return x.first < y.first; });
    size_t top = scored.front().first;
    if (top > typoLimit(wordLen)) return out;
    for (auto& s : scored) {
        if (s.first != top || out.size() >= max) break;
        out.push_back(s.second);
    }
    return out;
}
}  // namespace typo_detail

/// Options that look like what was typed, best first (at most `max`). Empty if nothing is close.
/// Case-insensitive; an exact match is not a typo and returns nothing.
inline std::vector<std::string> similarTo(const std::string& word, const std::vector<std::string>& options, size_t max = 5) {
    std::string w = lowerStr(trimStr(word));
    if (w.empty()) return {};
    std::vector<std::pair<size_t, std::string>> scored;
    for (auto& o : options) {
        std::string l = lowerStr(o);
        if (l == w) return {};
        size_t s = editDistance(w, l);
        if (w.size() >= 2 && l.size() > w.size() && l.compare(0, w.size(), w) == 0) s = std::min<size_t>(s, 1);
        scored.push_back({s, o});
    }
    return typo_detail::best(std::move(scored), w.size(), max);
}

/// Same, for free text such as a deck title: each word of an option is compared too ("marcelo" ~ "MARCLELO FUN HOUSE").
inline std::vector<std::string> similarWords(const std::string& word, const std::vector<std::string>& options, size_t max = 3) {
    std::string w = lowerStr(trimStr(word));
    if (w.empty()) return {};
    std::vector<std::pair<size_t, std::string>> scored;
    std::set<std::string> seen;
    for (auto& o : options) {
        if (o.empty() || !seen.insert(o).second) continue;
        std::string l = lowerStr(o);
        if (l == w) return {};
        size_t s = editDistance(w, l);
        std::istringstream in(l);
        for (std::string t; in >> t;) s = std::min(s, editDistance(w, t));
        scored.push_back({s, o});
    }
    return typo_detail::best(std::move(scored), w.size(), max);
}

/// git's wording, on stderr, after the "is not a ... command" line.
inline void printSimilar(const std::vector<std::string>& hits, const char* what = "command") {
    if (hits.empty()) return;
    std::cerr << "\nThe most similar " << what << (hits.size() == 1 ? " is" : "s are") << "\n";
    for (auto& h : hits) std::cerr << "\t" << h << "\n";
}

}  // namespace hal
