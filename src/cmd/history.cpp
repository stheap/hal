/**
 * @file cmd/history.cpp
 * @brief `hal commit`, `log` and `revert`.
 */
#include "common.hpp"
#include "cmd/history.hpp"
#include "core/files.hpp"
#include "core/ui.hpp"
#include "core/util.hpp"
#include "repo/history.hpp"
#include "repo/workspace.hpp"

namespace hal {

// hal commit -m <message>
int commitCmd(const std::vector<std::string>& a) {
    std::string msg;
    for (size_t i = 0; i < a.size(); i++) {
        if ((a[i] == "-m" || a[i] == "-am" || a[i] == "--message") && i + 1 < a.size())
            msg += (msg.empty() ? "" : "\n\n") + a[++i];
        else if (a[i] != "-a") { usage("hal commit -m <msg>"); return 129; }
    }
    if (trimStr(msg).empty()) { error("switch `m' requires a value"); usage("hal commit -m <msg>"); return 129; }
    fs::path dir = resolveEditDeckDir(nullptr);
    if (dir.empty()) { fatal("not a hal deck (or any of the parent directories): .hal"); return 128; }
    return commitDeck(dir, trimStr(msg)) ? 0 : 1;
}

void historyCmd(const std::string& line) {
    size_t limit = 5;
    for (auto& t : splitWords(line)) {
        std::string l = lowerStr(t);
        if (l == "all") limit = (size_t)-1;
        else if (!l.empty() && l.find_first_not_of("0123456789") == std::string::npos) limit = (size_t)std::max(1, atoi(l.c_str()));
    }
    fs::path dir; json deck;
    {
        bool mem = false;
        dir = resolveEditDeckDir(&mem);
        if (dir.empty()) { fatal("not a hal deck (or any of the parent directories): .hal"); return; }
        deck = readJsonFile(dir / "deck.json");
        if (!deck.is_object()) { fatal("deck.json is missing or broken"); return; }
    }
    json hist = readJsonFile(dir / ".hal" / "history.json");
    if (!hist.is_array() || hist.empty()) {
        fatal("your current deck does not have any commits yet");
        return;
    }
    size_t total = std::min(limit, hist.size());
    size_t origin = hist.size();  // newest entry that Castle has
    for (size_t i = hist.size(); i-- > 0;) if (!isUnpushed(hist[i])) { origin = i; break; }
    for (size_t n = 0; n < total; n++) {
        const json& e = hist[hist.size() - 1 - n];  // newest first
        std::string h = str(e, "hash"), kind = str(e, "kind"), msg = str(e, "message");
        std::string detail = msg;
        if (e.contains("summary") && e["summary"].is_array())
            if (msg.empty()) for (auto& x : e["summary"]) if (x.is_string()) detail += (detail.empty() ? "" : ", ") + x.get<std::string>();
        if (detail.empty()) detail = kind;

        std::string deco;
        if (n == 0) deco = paint("1;36", "HEAD -> ") + paint("1;32", deckName(str(deck, "title"), str(deck, "deckId")));
        if (hist.size() - 1 - n == origin) deco += (deco.empty() ? "" : paint("33", ", ")) + paint("1;31", "origin/" + deckName(str(deck, "title"), str(deck, "deckId")));
        if (kind != "commit") deco += (deco.empty() ? "" : paint("33", ", ")) + paint("1;33", "tag: " + kind);
        std::cout << paint("33", "commit " + h);
        if (!deco.empty()) std::cout << paint("33", " (") << deco << paint("33", ")");
        std::cout << "\n";
        if (!str(e, "author").empty()) say("Author: " + str(e, "author"));
        say("Date:   " + fmtTime(e.value("time", 0LL)));
        say("");
        say("    " + detail);
        if (n + 1 < total) say("");
    }
}

void revertCmd(const std::string& line) {
    bool dry = false, yes = false;
    std::string prefix;
    bool first = true;
    for (auto& t : splitWords(line)) {
        std::string l = lowerStr(t);
        if (first) { first = false; continue; }  // "revert"
        if (l == "dry" || l == "--dry" || l == "--dry-run") dry = true;
        else if (l == "yes" || l == "-y" || l == "--yes") yes = true;
        else if (prefix.empty()) prefix = l;
    }
    if (prefix.empty()) { usage("hal revert <commit> [dry] [-y]"); return; }

    fs::path dir; json deck;
    if (!editDeckOrWarn(dir, deck)) return;
    json hist = readJsonFile(dir / ".hal" / "history.json");
    std::vector<size_t> hits;
    if (hist.is_array())
        for (size_t i = 0; i < hist.size(); i++)
            if (str(hist[i], "hash").compare(0, prefix.size(), prefix) == 0) hits.push_back(i);
    if (hits.empty()) { fatal("bad revision '" + prefix + "'"); return; }
    if (hits.size() > 1) { error("short object ID " + prefix + " is ambiguous (" + plural(hits.size(), "commit") + ")"); return; }
    const json& e = hist[hits[0]];
    {
        json state = readJsonFile(dir / ".hal" / "state.json");
        if (!state.is_object()) state = json::object();
        json tree = headTree(state, hist);
        if (!diffWorking(dir, deck, tree).empty()) {
            error("your local changes would be overwritten by revert");
            hint("commit them first with 'hal commit -m <msg>'");
            return;
        }
    }
    const json& snap = e["snapshot"];
    std::string shortH = str(e, "hash").substr(0, 7);

    struct CardPlan { std::string cid, label, title, sceneText; bool scene = false, titleChg = false; };
    std::vector<CardPlan> plans;
    std::vector<std::string> notes;

    bool metaChg = str(snap, "title") != str(deck, "title") || str(snap, "caption") != str(deck, "caption") ||
                   str(snap, "visibility") != lowerStr(str(deck, "visibility"));
    bool varsChg = false;
    json newVars;
    std::string vh = str(snap, "variablesHash");
    if (!vh.empty()) {
        std::string vt;
        if (readFileText(objPath(dir, "v" + vh), vt)) {
            try {
                newVars = json::parse(vt);
                json cur = deck.contains("variables") ? deck["variables"] : json();
                varsChg = !cur.is_array() || cur.dump() != newVars.dump();
            } catch (...) { notes.push_back("variables snapshot is unreadable - skipped"); }
        } else notes.push_back("variables snapshot is missing - skipped");
    }
    if (snap.contains("cards") && snap["cards"].is_object())
        for (auto it = snap["cards"].begin(); it != snap["cards"].end(); ++it) {
            std::string cid = safeSeg(it.key());
            fs::path cdir = dir / "cards" / cid;
            std::string stitle = str(it.value(), "title"), sh = str(it.value(), "sceneHash");
            std::error_code ec;
            if (!fs::is_directory(cdir, ec)) { notes.push_back("card " + (stitle.empty() ? cid : stitle) + " no longer exists - skipped"); continue; }
            CardPlan cp;
            cp.cid = cid; cp.title = stitle; cp.label = stitle.empty() ? cid : stitle;
            json cj = readJsonFile(cdir / "card.json");
            cp.titleChg = cj.is_object() && str(cj, "title") != stitle;
            if (!sh.empty()) {
                std::string obj;
                if (!readFileText(objPath(dir, sh), obj)) notes.push_back("scene of " + cp.label + " wasn't saved in that commit - skipped");
                else {
                    std::string text, cur;
                    bool differs = true;
                    if (readFileText(cdir / "scene.json", text)) {
                        try { cur = normScene(text, "scene"); differs = fnv64(cur) != sh; } catch (...) {}
                    }
                    if (differs) { cp.scene = true; cp.sceneText = obj; }
                }
            }
            if (cp.scene || cp.titleChg) plans.push_back(cp);
        }

    for (auto& n : notes) warning(n);
    if (!metaChg && !varsChg && plans.empty()) { say("nothing to revert, working deck clean"); return; }
    say("Changes to be reverted to " + shortH + ":");
    auto row = [&](const std::string& what) { say("\t" + paint("32", "modified:   " + what)); };
    if (metaChg) row("deck info");
    if (varsChg) row("variables");
    for (auto& c : plans)
        row("card " + c.label + " (" + std::string(c.scene && c.titleChg ? "scene + title" : c.scene ? "scene" : "title") + ")");
    if (dry) return;

    if (!yes && !confirm("Revert these changes")) return;

    if (metaChg) {
        deck["title"] = str(snap, "title");
        deck["caption"] = str(snap, "caption");
        deck["visibility"] = str(snap, "visibility");
    }
    if (varsChg) deck["variables"] = newVars;
    writeFileText(dir / "deck.json", deck.dump(2) + "\n");
    for (auto& c : plans) {
        fs::path cdir = dir / "cards" / c.cid;
        if (c.scene) {
            std::string pretty = c.sceneText;
            try { pretty = nlohmann::ordered_json::parse(c.sceneText).dump(2); } catch (...) {}
            writeFileText(cdir / "scene.json", pretty + "\n");
        }
        if (c.titleChg) {
            json cj = readJsonFile(cdir / "card.json");
            if (!cj.is_object()) cj = json::object();
            cj["cardId"] = c.cid;
            cj["title"] = c.title;
            writeFileText(cdir / "card.json", cj.dump(2) + "\n");
        }
    }
    if (commitDeck(dir, "Revert to " + shortH)) hint("run 'hal push' to send it to Castle");
}

}  // namespace hal
