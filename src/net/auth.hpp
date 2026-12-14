#pragma once
#include "common.hpp"

namespace hal {

/// Username of the saved login, or nothing if it no longer works.
std::optional<std::string> me();
/// Browser login: opens a URL, then polls for up to 10 minutes.
int login();

}  // namespace hal
