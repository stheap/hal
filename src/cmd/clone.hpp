#pragma once
#include "common.hpp"

namespace hal {

/// hal ok: clone a deck, or sync the existing clone.
void initCmd(std::string deckId, bool force);
/// hal clone / hal remix: Castle's own remixDeck. Refuses decks whose creator disabled remixes. Returns the exit code.
int remixCmd(const std::string& line);

}  // namespace hal
