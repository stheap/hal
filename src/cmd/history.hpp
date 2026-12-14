#pragma once
#include "common.hpp"

namespace hal {

/// hal commit
int commitCmd(const std::vector<std::string>& a);
/// hal log
void historyCmd(const std::string& line);
/// hal revert
void revertCmd(const std::string& line);

}  // namespace hal
