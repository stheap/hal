#pragma once
#include "common.hpp"

namespace hal {

/// hal publish | unlist | priv [<deck id | nickname | part of title or description>] [-y]
int visCmd(const std::string& cmd, const std::vector<std::string>& args);

}  // namespace hal
