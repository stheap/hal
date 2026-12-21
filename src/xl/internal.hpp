#pragma once
/**
 * @file internal.hpp
 * @brief XLoader internals shared between its own source files. Not part of the public API (see xl.hpp).
 */
#include "common.hpp"

namespace hal::xl {

inline const std::string CDN = "https://cdn.castle.xyz/player/";
inline const std::vector<std::string> VARIANTS = {"main", "nothread"};
inline const std::vector<std::string> CORE = {"castle-core.js", "castle-core.wasm"};  // the engine cannot run without these
inline const std::vector<std::string> EXTRA = {"castle-core.worker.js", "castle-core.data", "english.marisa"};
inline constexpr long RECHECK_SECS = 6 * 3600;  // how often a normal run asks the CDN
inline constexpr const char* UA = "hal-xloader-loader/1";

/// What the CDN said about one file (a HEAD request).
struct Head {
    long code = 0;
    long long len = -1;
    std::string etag, vid;
    bool net = true;
};

/// HEAD request; net is false when the CDN could not be reached at all.
Head headOf(const std::string& url);
/// Plain GET into dst. On failure err says why.
bool download(const std::string& url, const fs::path& dst, std::string& err);

bool validVariant(const std::string& v);        ///< "main" or "nothread"
bool safeName(const std::string& n);            ///< a plain file or tag name, no path tricks
std::string ctypeOf(const std::string& file);   ///< content type for a cached file
/// Directory of the cached engine a variant points at; empty when none. tagOut gets its tag.
fs::path currentDir(const std::string& variant, std::string* tagOut = nullptr);

}  // namespace hal::xl
