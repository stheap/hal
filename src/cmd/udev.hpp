#pragma once
#include "common.hpp"

namespace hal {

/// hal udev <thing>: Castle's own GraphQL operations from the command line, for testing the API.
/// home, feed, react, friends, party, bookmark, follow, comment, q (raw query).
int udevCmd(const std::vector<std::string>& args);

}  // namespace hal
