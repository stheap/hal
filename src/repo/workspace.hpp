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

/// Records the deck and card being worked on.
void rememberDeck(const fs::path& dir, const std::string& cid);
/// Deck folders in the current and last-used workspace.
std::vector<fs::path> localDecks();
/// localDecks() plus ~/.hal-workspace.
std::vector<fs::path> allLocalDecks();
/// Folder of a cloned deck, empty if not cloned.
fs::path localDeckDirFor(const std::string& deckId);
/// Deck id of a locally cloned card, "" if unknown.
std::string localCardParent(const std::string& cardId);
/// Same, but asks Castle if it is not cloned.
std::string findCardParent(const std::string& cardId, std::string& err);
/// The card whose folder you are in, else "".
std::string currentCardId();
/// The deck you are in, else the last one opened.
fs::path resolveEditDeckDir(bool* fromMemory = nullptr);
/// The .hal-workspace found from the current folder.
std::optional<fs::path> findWorkspaceRoot();

}  // namespace hal
