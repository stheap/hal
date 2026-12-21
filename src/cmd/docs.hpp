#pragma once
#include "common.hpp"

namespace hal {

/// hal docs [<topic>] [-l [filter]] [-s <text>] [-n <number>]: Castle's own reference, offline.
/// No topic lists the sections; a topic prints its page; -s searches the text of every page.
int docsCmd(const std::vector<std::string>& args);

}  // namespace hal
