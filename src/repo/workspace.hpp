#pragma once
#include "common.hpp"

namespace hal {

// Layout (modeled on castle-cli's get-deck / save-deck):
//   .hal-workspace/<title, max 13 chars | deck id>/
//     deck.json                 deckId, title, caption, visibility, initialCardId, cards[] (card ids)
//     cards/<cardId>/card.json  cardId, title
//     cards/<cardId>/scene.json the card's raw scene data (what Castle stores)
//     .hal/state.json           what the server had at init/push time (for change detection)
inline constexpr const char* WS_DIR = ".hal-workspace";

void rememberDeck(const fs::path& dir, const std::string& cid);
std::vector<fs::path> localDecks();
fs::path localDeckDirFor(const std::string& deckId);
std::string localCardParent(const std::string& cardId);
std::string findCardParent(const std::string& cardId, std::string& err);
std::string currentCardId();
fs::path resolveEditDeckDir(bool* fromMemory = nullptr);
std::optional<fs::path> findWorkspaceRoot();

}  // namespace hal
