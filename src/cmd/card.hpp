#pragma once
#include "common.hpp"
#include "cmd/listing.hpp"

namespace hal {

/// hal card -r
void renameCardCmd(const std::string& line);
/// hal rm -c
void deleteCardCmd(const std::string& ref, bool yes, bool force);
/// hal list -c
int cardsListCmd(const ListOpts& o);
/// hal find -c
int findCardsCmd(const std::string& query, const ListOpts& o);
/// hal card -n
int cardNewCmd(std::string nick, std::string title);
/// hal work: prints a deck folder for the shell function to cd into.
int workCmd(const std::string& ref);

}  // namespace hal
