#pragma once
#include "common.hpp"

namespace hal {

/// hal push: send committed changes to Castle.
void pushCmd(const std::string& line);

}  // namespace hal
