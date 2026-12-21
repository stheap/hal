/**
 * @file core/util.cpp
 * @brief String helpers.
 */
#include "common.hpp"
#include "core/util.hpp"

namespace hal {

std::string str(const json& j, const char* key) {
    if (!j.contains(key) || j[key].is_null()) return "";
    return j[key].is_string() ? j[key].get<std::string>() : j[key].dump();
}

std::string plural(size_t n, const std::string& word) {
    return std::to_string(n) + " " + word + (n == 1 ? "" : "s");
}
std::string deckName(const std::string& title, const std::string& id) {
    return title.find_first_not_of(" \t\r\n") == std::string::npos ? id : title;
}
std::string deckUrl(const std::string& id) { return "https://castle.xyz/d/" + id; }
std::string shortHash(const std::string& h) { return h.substr(0, 7); }

std::string lowerStr(std::string s) {
    for (auto& c : s) c = std::tolower((unsigned char)c);
    return s;
}

std::vector<std::string> splitWords(const std::string& s) {
    std::istringstream in(s);
    std::vector<std::string> v;
    for (std::string t; in >> t;) v.push_back(t);
    return v;
}

// text after the first n words; original spacing and case kept (for titles)
std::string afterWords(const std::string& s, size_t n) {
    size_t i = 0;
    for (size_t k = 0; k < n; k++) {
        while (i < s.size() && isspace((unsigned char)s[i])) i++;
        while (i < s.size() && !isspace((unsigned char)s[i])) i++;
    }
    while (i < s.size() && isspace((unsigned char)s[i])) i++;
    if (i >= s.size()) return "";
    size_t e = s.find_last_not_of(" \t\r\n");
    return e == std::string::npos || e < i ? "" : s.substr(i, e - i + 1);
}

bool isCardWord(const std::string& s) { return s == "card" || s == "cards"; }
bool isRenameWord(const std::string& s) { return s == "rename" || s == "mv" || s == "retitle"; }

std::string newDeckId(size_t len, const std::string& sample) {
    static const char A[] = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789";
    std::random_device rd;
    std::string s;
    std::string pool = A;
    if (sample.find_first_of("-_") != std::string::npos) pool += "-_";
    for (size_t i = 0; i < len; i++) s += pool[rd() % pool.size()];
    return s;
}

std::string deckIdFromText(const std::string& s) {
    size_t p = s.find("/d/");
    if (p == std::string::npos) return "";
    p += 3;
    size_t e = p;
    auto ok = [](char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_' || c == '-'; };
    while (e < s.size() && ok(s[e])) e++;
    return s.substr(p, e - p);
}

std::string trimStr(const std::string& s) {
    size_t a = s.find_first_not_of(" \t\r\n");
    return a == std::string::npos ? "" : s.substr(a, s.find_last_not_of(" \t\r\n") - a + 1);
}

bool blank(const std::string& s) { return s.find_first_not_of(" \t\r\n") == std::string::npos; }
std::string flat(std::string s) { for (auto& ch : s) if (ch == '\n' || ch == '\r') ch = ' '; return s; }
bool contains(const std::string& hay, const std::string& needle) { return lowerStr(hay).find(lowerStr(needle)) != std::string::npos; }
bool isYes(const std::string& s) { std::string l = lowerStr(trimStr(s)); return l == "y" || l == "yes"; }
std::string joinArgs(const std::vector<std::string>& a, size_t from) {
    std::string s;
    for (size_t i = from; i < a.size(); i++) s += (s.empty() ? "" : " ") + a[i];
    return s;
}

}  // namespace hal
