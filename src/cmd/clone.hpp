#pragma once
#include "common.hpp"

namespace hal {

void initCmd(std::string deckId, bool force);
void remixCmd(const std::string& line);

}  // namespace hal
