#pragma once
#include "common.hpp"

namespace hal {

/// j[key] as text: "" if missing or null, JSON text if not a string.
std::string str(const json& j, const char* key);
/// "1 card", "2 cards".
std::string plural(size_t n, const std::string& word);
/// The title, or the id when the title is blank.
std::string deckName(const std::string& title, const std::string& id);
/// The deck's web page on Castle.
std::string deckUrl(const std::string& id);
/// First 7 characters of a commit hash, as git shows it.
std::string shortHash(const std::string& h);
/// Lower-cases ASCII letters.
std::string lowerStr(std::string s);
/// Splits on whitespace.
std::vector<std::string> splitWords(const std::string& s);
/// The text after the first n words, spacing and case kept.
std::string afterWords(const std::string& s, size_t n);
/// "card" or "cards".
bool isCardWord(const std::string& s);
/// "rename", "mv" or "retitle".
bool isRenameWord(const std::string& s);
/// A random id of `len` characters, using - and _ only if `sample` does.
std::string newDeckId(size_t len, const std::string& sample);
/// The id in a ".../d/<id>" link, "" if there is none.
std::string deckIdFromText(const std::string& s);
/// Without leading and trailing whitespace.
std::string trimStr(const std::string& s);
/// True when there is nothing but whitespace.
bool blank(const std::string& s);
/// Newlines turned into spaces.
std::string flat(std::string s);
/// Case-insensitive substring test.
bool contains(const std::string& hay, const std::string& needle);
/// Whether a typed answer means yes.
bool isYes(const std::string& s);
/// Arguments from `from` onwards, joined with spaces.
std::string joinArgs(const std::vector<std::string>& a, size_t from = 0);

}  // namespace hal
