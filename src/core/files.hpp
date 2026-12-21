#pragma once
#include "common.hpp"

namespace hal {

/// Reads a whole file; false if it cannot be opened.
bool readFileText(const fs::path& p, std::string& out);
/// Writes a whole file, creating parent folders. Throws if it cannot open it.
void writeFileText(const fs::path& p, const std::string& text);
/// null when the file does not exist; throws when it is not JSON.
json readJsonFile(const fs::path& p);
/// Returns the id if it is safe as a folder name, else throws.
/// Use on every id that comes from deck data before building a path.
std::string safeSeg(const std::string& s);
/// A URL without its query string.
std::string urlPath(const std::string& u);
/// 64-bit FNV-1a as 16 hex digits, for change detection (not security).
std::string fnv64(const std::string& s);
/// Compact scene JSON with key order kept: the form that is hashed and uploaded.
/// `what` names the file in the error.
std::string normScene(const std::string& text, const std::string& what);
/// Folder name for a deck: the first 13 characters of its title, else its id.
std::string deckDirName(const std::string& title, const std::string& id);

}  // namespace hal
