#pragma once
#include "common.hpp"

namespace hal {

int commitCmd(const std::vector<std::string>& a);
void historyCmd(const std::string& line);
void revertCmd(const std::string& line);

}  // namespace hal
