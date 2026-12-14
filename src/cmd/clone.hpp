#pragma once
#include "common.hpp"

namespace hal {

/// hal ok: clone a deck, or sync the existing clone.
void initCmd(std::string deckId, bool force);
/// hal clone: copy a public deck into a new private one.
void remixCmd(const std::string& line);

}  // namespace hal
