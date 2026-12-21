#pragma once
#include "common.hpp"
#include "cmd/listing.hpp"

namespace hal {

/// Your decks, most recently edited first, up to `limit`.
json fetchDecks(int limit);
/// hal rm -d
void deleteDeckCmd(const std::string& ref, bool yes);
/// hal list -d
int listDecksCmd(const ListOpts& o);
/// hal find -d
int findDecksCmd(const std::string& query, const ListOpts& o);
/// hal deck -n
int deckNewCmd(const std::string& presetTitle);
/// hal config -d
int configCmd(const std::vector<std::string>& a);

}  // namespace hal
