#pragma once
#include "common.hpp"

namespace hal {

extern thread_local bool g_keepErrors;

json api(const std::string& query, json vars = json::object());
json apiSoft(const std::string& q, json vars = json::object());
bool hasErrors(const json& j);
std::string firstError(const json& j);

}  // namespace hal
