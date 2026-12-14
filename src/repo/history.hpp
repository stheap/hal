#pragma once
#include "common.hpp"

namespace hal {

// working files compared with `tree`. Updates `tree` to match them and returns what differs.
struct Diff {
    bool deck = false, vars = false;
    std::vector<std::string> cards, lines;
    bool empty() const { return !deck && !vars && cards.empty(); }
};

fs::path objPath(const fs::path& dir, const std::string& name);
std::string fmtTime(long long t);
json readHistory(const fs::path& dir);
bool isUnpushed(const json& e);
size_t aheadCount(const json& hist);
json remoteTree(const json& state);
json headTree(const json& state, const json& hist);
Diff diffWorking(const fs::path& dir, const json& deck, json& tree);
void keepBaseScenes(const fs::path& dir, const json& state);
void saveHistory(const fs::path& dir, const json& hist);
void recordHistory(const fs::path& dir, const std::string& kind, const std::string& message, const json& summary);
bool commitDeck(const fs::path& dir, const std::string& message);
bool editDeckOrWarn(fs::path& dir, json& deck);

}  // namespace hal
