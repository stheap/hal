#pragma once
#include "common.hpp"

namespace hal {

// ---- sync: bring an existing local clone in line with Castle without losing local edits ----
struct SyncReport {
    int added = 0, updated = 0, removed = 0;
    bool deckInfo = false, vars = false;
    std::vector<std::string> kept;  // things where your local edit won over a change on Castle
};

SyncReport syncDeckLocal(const fs::path& dir, const json& d);
bool autoSyncDir(const fs::path& dir, const std::string& deckId);
bool autoSyncDeck(const std::string& deckId);
void dropCardLocal(const std::string& deckId, const std::string& cid);

}  // namespace hal
