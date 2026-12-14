#pragma once
#include "common.hpp"

namespace hal {

fs::path configDir();
json readConfig();
std::string getToken();
void setToken(const std::string& t);
void setConfigKey(const std::string& k, const std::string& v);

}  // namespace hal
