/**
 * @file cmd/inspect.cpp
 * @brief `hal status` and `hal diff`.
 *
 * Changes no deck files; may cache old scenes under .hal/objects.
 */
#include "common.hpp"
#include "cmd/inspect.hpp"
#include "core/files.hpp"
#include "core/ui.hpp"
#include "core/util.hpp"
#include "repo/history.hpp"

namespace hal {

// ---- hal status / hal diff: local only, nothing is written to the deck ----
struct View {
    fs::path dir;
    json deck, hist, head, work;
    Diff d;
};

static bool load(View& v) {
    if (!editDeckOrWarn(v.dir, v.deck)) return false;
    json state = readJsonFile(v.dir / ".hal" / "state.json");
    if (!state.is_object()) state = json::object();
    keepBaseScenes(v.dir, state);
    v.hist = readHistory(v.dir);
    v.head = headTree(state, v.hist);
    v.work = v.head;
    v.d = diffWorking(v.dir, v.deck, v.work);
    return true;
}

int statusCmd() {
    View v;
    if (!load(v)) return 128;
    size_t ahead = aheadCount(v.hist);
    if (ahead) {
        say("Ahead of Castle by " + plural(ahead, "commit") + " (use 'hal push'):");
        for (auto& e : v.hist)
            if (isUnpushed(e)) say("  " + shortHash(str(e, "hash")) + " " + str(e, "message"));
    } else say("No commits waiting to be pushed.");
    if (v.d.empty()) { say("nothing to commit, working deck clean"); return 0; }
    say("Changes not committed (see 'hal diff'):");
    for (auto& l : v.d.lines) say("\t" + paint("31", "modified:   " + l));
    return 0;
}

static std::string pretty(const std::string& text) {
    json j = json::parse(text, nullptr, false);
    return (j.is_discarded() ? text : j.dump(2)) + "\n";
}

static void unified(const std::string& name, const std::string& before, const std::string& after) {
    fs::path base = fs::temp_directory_path() / ("hal-diff-" + std::to_string(getpid()));
    std::string a = base.string() + ".a", b = base.string() + ".b";
    writeFileText(a, pretty(before));
    writeFileText(b, pretty(after));
    std::string la = "a/" + name, lb = "b/" + name;
    std::cout.flush();
    pid_t pid = fork();
    if (pid == 0) {
        execlp("diff", "diff", "-u", "--color=auto", "--label", la.c_str(), "--label", lb.c_str(), a.c_str(), b.c_str(),
               (char*)nullptr);
        _exit(127);
    }
    int st = 0;
    if (pid < 0 || waitpid(pid, &st, 0) < 0 || !WIFEXITED(st) || WEXITSTATUS(st) > 1) error("could not run 'diff'");
    std::error_code ec;
    fs::remove(a, ec);
    fs::remove(b, ec);
}

int diffCmd() {
    View v;
    if (!load(v)) return 128;
    if (v.d.empty()) { say("no uncommitted changes"); return 0; }
    const json &was = v.head["deck"], &now = v.work["deck"];
    if (v.d.deck)
        for (const char* k : {"title", "caption", "visibility"})
            if (str(was, k) != str(now, k)) say(std::string("deck ") + k + ": '" + str(was, k) + "' -> '" + str(now, k) + "'");
    if (v.d.vars) {
        std::string old;
        if (readFileText(objPath(v.dir, "v" + str(was, "variablesHash")), old))
            unified("variables", old, v.deck["variables"].dump());
        else say("variables changed (previous version not stored)");
    }
    for (auto& cid : v.d.cards) {
        const json &before = v.head["cards"][cid], &after = v.work["cards"][cid];
        std::string title = str(after, "title");
        if (str(before, "title") != title) say("card " + cid + " title: '" + str(before, "title") + "' -> '" + title + "'");
        if (str(before, "sceneHash") == str(after, "sceneHash")) continue;
        std::string name = (title.empty() ? cid : title) + "/scene.json", old, cur;
        readFileText(v.dir / "cards" / cid / "scene.json", cur);
        if (readFileText(objPath(v.dir, str(before, "sceneHash")), old))
            unified(name, old, normScene(cur, "cards/" + cid + "/scene.json"));
        else say(name + " changed (previous version not stored)");
    }
    return 0;
}

}  // namespace hal
