#pragma once
#include "common.hpp"

namespace hal {

/// hal grep: search local decks. Returns 1 when nothing matches.
int grepCmd(const std::vector<std::string>& args);

}  // namespace hal
