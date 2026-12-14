#pragma once
#include "common.hpp"

namespace hal {

fs::path openDeck(const std::string& q);  // find, sync; returns its folder (empty = none)
int cdCmd(const std::string& arg);

}  // namespace hal
