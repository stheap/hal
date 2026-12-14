#pragma once
#include "common.hpp"
#include "cmd/listing.hpp"

namespace hal {

void renameCardCmd(const std::string& line);
void deleteCardCmd(const std::string& ref, bool yes, bool force);
int cardsListCmd(const ListOpts& o);
int findCardsCmd(const std::string& query, const ListOpts& o);
int cardNewCmd(std::string nick, std::string title);
int workCmd(const std::string& ref);

}  // namespace hal
