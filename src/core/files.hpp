#pragma once
#include "common.hpp"

namespace hal {

bool readFileText(const fs::path& p, std::string& out);
void writeFileText(const fs::path& p, const std::string& text);
json readJsonFile(const fs::path& p);
std::string safeSeg(const std::string& s);
std::string urlPath(const std::string& u);
std::string fnv64(const std::string& s);
std::string normScene(const std::string& text, const std::string& what);
std::string deckDirName(const std::string& title, const std::string& id);

}  // namespace hal
