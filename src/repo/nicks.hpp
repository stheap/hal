#pragma once
#include "common.hpp"

namespace hal {

std::string nickOwner(char kind, const std::string& nick);
std::string getNick(char kind, const std::string& id);
void setNick(char kind, const std::string& id, const std::string& nick);
std::string resolveRef(char kind, const std::string& ref);

}  // namespace hal
