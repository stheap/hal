#pragma once
#include "common.hpp"

namespace hal {

fs::path openDeck(const std::string& q);  // find, sync; returns its folder (empty = none)
/// hal id <nick|title>. Only the deck id goes to stdout.
int idCmd(const std::string& arg);
/// hal cd. Only the final path goes to stdout.
int cdCmd(const std::string& arg);

}  // namespace hal
