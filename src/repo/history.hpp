#pragma once
#include "common.hpp"

namespace hal {

// working files compared with `tree`. Updates `tree` to match them and returns what differs.
struct Diff {
    bool deck = false, vars = false;
    std::vector<std::string> cards, lines;
    bool empty() const { return !deck && !vars && cards.empty(); }
};

/// A stored scene or variables file under .hal/objects.
fs::path objPath(const fs::path& dir, const std::string& name);
/// A timestamp written the way git log does it.
std::string fmtTime(long long t);
/// Commits of a deck, oldest first.
json readHistory(const fs::path& dir);
/// A commit Castle does not have yet.
bool isUnpushed(const json& e);
/// Number of unpushed commits.
size_t aheadCount(const json& hist);
/// What Castle had at the last clone, sync or push.
json remoteTree(const json& state);
/// remoteTree() with the unpushed commits applied.
json headTree(const json& state, const json& hist);
/// What the working files change compared with `tree`.
Diff diffWorking(const fs::path& dir, const json& deck, json& tree);
/// Stores unedited scenes so diff has an old version to show.
void keepBaseScenes(const fs::path& dir, const json& state);
/// Writes history.json.
void saveHistory(const fs::path& dir, const json& hist);
/// Adds an already-pushed entry, e.g. after a clone.
void recordHistory(const fs::path& dir, const std::string& kind, const std::string& message, const json& summary);
/// Commits the working files; false if nothing changed.
bool commitDeck(const fs::path& dir, const std::string& message);
/// Loads the deck being edited, or explains why it cannot.
bool editDeckOrWarn(fs::path& dir, json& deck);

}  // namespace hal
