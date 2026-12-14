#pragma once
#include "common.hpp"
#include "cmd/listing.hpp"

namespace hal {

json fetchDecks(int limit);
void deleteDeckCmd(const std::string& ref, bool yes);
int listDecksCmd(const ListOpts& o);
int findDecksCmd(const std::string& query, const ListOpts& o);
int deckNewCmd(const std::string& presetTitle);
int configCmd(const std::vector<std::string>& a);

}  // namespace hal
