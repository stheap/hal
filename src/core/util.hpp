#pragma once
#include "common.hpp"

namespace hal {

std::string str(const json& j, const char* key);
std::string plural(size_t n, const std::string& word);
std::string deckName(const std::string& title, const std::string& id);
std::string deckUrl(const std::string& id);
std::string shortHash(const std::string& h);
std::string lowerStr(std::string s);
std::vector<std::string> splitWords(const std::string& s);
std::string afterWords(const std::string& s, size_t n);
bool isCardWord(const std::string& s);
bool isRenameWord(const std::string& s);
std::string newDeckId(size_t len, const std::string& sample);
std::string deckIdFromText(const std::string& s);
std::string trimStr(const std::string& s);
bool blank(const std::string& s);
std::string flat(std::string s);
bool contains(const std::string& hay, const std::string& needle);
bool isYes(const std::string& s);
std::string joinArgs(const std::vector<std::string>& a, size_t from = 0);

}  // namespace hal
