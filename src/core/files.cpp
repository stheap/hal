/**
 * @file core/files.cpp
 * @brief File reading and writing, hashing and safe names.
 */
#include "common.hpp"
#include "core/files.hpp"

namespace hal {

bool readFileText(const fs::path& p, std::string& out) {
    std::ifstream f(p, std::ios::binary | std::ios::ate);
    if (!f) return false;
    std::streamoff n = f.tellg();
    if (n < 0) return false;  // a directory, not a file
    out.resize((size_t)n);  // one allocation, one read
    f.seekg(0);
    if (n > 0 && !f.read(&out[0], n)) return false;
    return true;
}

void writeFileText(const fs::path& p, const std::string& text) {
    fs::create_directories(p.parent_path());
    std::ofstream f(p, std::ios::binary);
    if (!f) throw std::runtime_error("can't write " + p.string());
    f << text;
}

// null json if the file doesn't exist; throws if it exists but isn't JSON
json readJsonFile(const fs::path& p) {
    std::string t;
    if (!readFileText(p, t)) return json();
    try { return json::parse(t); }
    catch (...) { throw std::runtime_error(p.string() + " is not valid JSON"); }
}

std::string safeSeg(const std::string& s) {
    if (s.empty() || s == "." || s == ".." || s.find_first_of("/\\") != std::string::npos)
        throw std::runtime_error("unsafe id in deck data: " + s);
    return s;
}

std::string urlPath(const std::string& u) { return u.substr(0, u.find('?')); }

std::string fnv64(const std::string& s) {
    uint64_t h = 1469598103934665603ULL;
    for (unsigned char c : s) { h ^= c; h *= 1099511628211ULL; }
    char b[17];
    snprintf(b, sizeof b, "%016llx", (unsigned long long)h);
    return b;
}

// compact, key-order-preserving form of a scene file (what gets hashed and uploaded)
std::string normScene(const std::string& text, const std::string& what) {
    try { return nlohmann::ordered_json::parse(text).dump(); }
    catch (const std::exception& e) {
        throw std::runtime_error(what + " is not valid JSON (" + e.what() + ")");
    }
}

// first n characters of a UTF-8 string (not bytes)
static std::string firstChars(const std::string& s, int n) {
    std::string out;
    int count = 0;
    for (size_t i = 0; i < s.size() && count < n;) {
        unsigned char c = s[i];
        size_t len = c < 0x80 ? 1 : (c >> 5) == 6 ? 2 : (c >> 4) == 14 ? 3 : (c >> 3) == 30 ? 4 : 1;
        out.append(s, i, len);
        i += len;
        count++;
    }
    return out;
}

// make a string safe as one path segment; trims spaces and dots at the ends
static std::string cleanSeg(std::string s) {
    for (auto& ch : s) {
        unsigned char u = ch;
        if (u < 32 || u == 127 || std::strchr("/\\:*?\"<>|", ch)) ch = '_';
    }
    size_t a = s.find_first_not_of(" .");
    if (a == std::string::npos) return "";
    size_t b = s.find_last_not_of(" .");
    return s.substr(a, b - a + 1);
}

// title (cut to 13 characters) -> directory name; no usable title -> the deck id
std::string deckDirName(const std::string& title, const std::string& id) {
    std::string t = cleanSeg(firstChars(title, 13));
    if (!t.empty()) return t;
    std::string fid = cleanSeg(id);
    return fid.empty() ? "deck" : fid;
}

}  // namespace hal
