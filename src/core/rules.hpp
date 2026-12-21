#pragma once
#include "common.hpp"

namespace hal {

// a blueprint's rule as readable lines; varNames turns variable ids into names
std::vector<std::string> ruleLines(const json& rule, const std::map<std::string, std::string>& varNames);

}  // namespace hal
