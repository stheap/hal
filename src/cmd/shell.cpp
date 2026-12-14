#include "common.hpp"
#include "cmd/shell.hpp"
#include "cmd/dev.hpp"
#include "core/files.hpp"
#include "core/config.hpp"
#include "core/ui.hpp"
#include "core/util.hpp"
#include "net/auth.hpp"
#include "repo/workspace.hpp"
#include <readline/history.h>
#include <readline/readline.h>

namespace hal {

// drop one pair of matching outer quotes; quotes inside stay as typed
static std::string unquote(std::string s) {
    s = trimStr(s);
    if (s.size() >= 2 && (s.front() == '"' || s.front() == '\'') && s.back() == s.front())
        s = s.substr(1, s.size() - 2);
    return s;
}

static fs::path findDeckDir(const std::string& id) {
    fs::path dir = localDeckDirFor(id);
    if (!dir.empty()) return dir;
    for (auto& p : localDecks())
        if (p.filename().string() == id) return p;
    if (const char* home = getenv("HOME")) {
        std::error_code ec;
        for (auto& e : fs::directory_iterator(fs::path(home) / WS_DIR, ec)) {
            fs::path p = e.path();
            if (!fs::exists(p / "deck.json", ec)) continue;
            json dj = readJsonFile(p / "deck.json");
            if (p.filename().string() == id || (dj.is_object() && str(dj, "deckId") == id)) return p;
        }
    }
    return fs::path();
}

// run a program directly (no shell, so odd names are safe)
static bool run(const fs::path& cwd, const std::vector<std::string>& args) {
    std::vector<char*> argv;
    for (auto& x : args) argv.push_back(const_cast<char*>(x.c_str()));
    argv.push_back(nullptr);
    std::cout.flush();
    pid_t pid = fork();
    if (pid < 0) return false;
    if (pid == 0) {
        if (chdir(cwd.c_str()) != 0) _exit(127);
        execvp(argv[0], argv.data());
        _exit(127);
    }
    int st = 0;
    if (waitpid(pid, &st, 0) < 0) return false;
    return WIFEXITED(st) && WEXITSTATUS(st) == 0;
}

static std::string expandHome(std::string p) {
    const char* home = getenv("HOME");
    if (home && (p == "~" || p.rfind("~/", 0) == 0)) p = home + p.substr(1);
    return p;
}

static void dbgPush(const std::string& args) {
    std::string rest = trimStr(args);
    size_t cut = rest.find_first_of(" \t");
    if (cut == std::string::npos) { usage("dbg push <deck id> <directory>"); return; }
    std::string id = unquote(rest.substr(0, cut)), to = unquote(rest.substr(cut + 1));
    if (id.empty() || to.empty()) { usage("dbg push <deck id> <directory>"); return; }
    if (id.find('/') != std::string::npos || id == "." || id == "..") { fatal("bad deck id: " + id); return; }

    fs::path dir = findDeckDir(id);
    if (dir.empty()) { fatal("no local deck with id " + id); hint("run 'hal ok " + id + "' first"); return; }

    to = expandHome(to);
    fs::path destDir = fs::absolute(to);
    std::string inside = fs::weakly_canonical(destDir).lexically_relative(fs::canonical(dir)).string();
    if (!inside.empty() && inside.rfind("..", 0) != 0) { fatal("the destination is inside the deck folder"); return; }
    fs::create_directories(destDir);

    // build next to the target, then rename: zip would otherwise merge into an old archive
    fs::path out = destDir / (id + ".zip");
    fs::path tmp = destDir / (id + ".tmp-" + std::to_string(getpid()) + ".zip");
    std::error_code ec;
    fs::remove(tmp, ec);
    if (!run(dir.parent_path(), {"zip", "-q", "-r", "-y", tmp.string(), "./" + dir.filename().string()})) { fs::remove(tmp, ec); fatal("zip failed (is 'zip' installed?)"); return; }
    fs::rename(tmp, out);
    say("Wrote " + out.string());
}

// unpack a 'dbg push' zip back into the workspace; a deck it replaces is kept aside
static void dbgPull(const std::string& args) {
    std::string arg = unquote(args);
    if (arg.empty()) { usage("dbg pull <zip>"); return; }
    fs::path zip = fs::absolute(expandHome(arg));
    if (!fs::is_regular_file(zip)) { fatal("no such file: " + zip.string()); return; }
    const char* home = getenv("HOME");
    if (!home) { fatal("HOME is not set"); return; }
    auto found = findWorkspaceRoot();
    fs::path root = found ? *found : fs::path(home) / WS_DIR;
    fs::create_directories(root);

    struct Tmp {
        fs::path p;
        ~Tmp() { std::error_code ec; fs::remove_all(p, ec); }
    } tmp{root / (".pull-" + std::to_string(getpid()))};
    fs::remove_all(tmp.p);
    fs::create_directories(tmp.p);
    if (!run(tmp.p, {"unzip", "-q", zip.string()})) { fatal("unzip failed"); return; }

    for (auto& e : fs::recursive_directory_iterator(tmp.p))
        if (e.is_symlink()) { fatal("the zip contains a symlink, not restoring it"); return; }
    std::vector<fs::path> top;
    for (auto& e : fs::directory_iterator(tmp.p)) top.push_back(e.path());
    if (top.size() != 1 || !fs::exists(top[0] / "deck.json")) { fatal("this is not a deck zip from 'dbg push'"); return; }
    json dj = readJsonFile(top[0] / "deck.json");
    std::string id = dj.is_object() ? str(dj, "deckId") : "";
    if (id.empty()) { fatal("deck.json has no deckId"); return; }

    fs::path target = findDeckDir(id);
    if (target.empty()) {
        target = root / top[0].filename();
        if (fs::exists(target)) target += "-" + id;
        if (fs::exists(target)) { fatal(target.string() + " is in the way"); return; }
    } else {
        if (!confirm("Replace the local copy in " + target.string())) return;
        fs::path kept = fs::path(home) / ".hal-pull-backups" /
                        (target.filename().string() + "-" + std::to_string((long long)time(nullptr)));
        fs::create_directories(kept.parent_path());
        fs::rename(target, kept);
        say("Old copy kept in " + kept.string());
    }
    fs::rename(top[0], target);
    say("Restored " + id + " to " + target.string());
}

static void dbgInvokeq(const std::string& args) {
    std::string q = unquote(args);
    if (q.empty()) { usage("dbg invokeq \"<graphql query>\""); return; }
    if (getToken().empty() && login() != 0) return;
    gqlCmd("gql " + q);
}

// arrow keys and history on a terminal, plain lines when piped
static bool promptLine(std::string& out) {
    if (!isatty(0)) {
        std::cout << "#halshd> " << std::flush;
        return static_cast<bool>(std::getline(std::cin, out));
    }
    std::cout.flush();
    char* l = readline("#halshd> ");
    if (!l) return false;
    out = l;
    free(l);
    if (!blank(out)) add_history(out.c_str());
    return true;
}

int shellCmd() {
    std::string line;
    std::string histFile = (configDir() / "sh_history").string();
    std::error_code hec;
    fs::create_directories(configDir(), hec);
    stifle_history(500);
    read_history(histFile.c_str());
    while (true) {
        if (!promptLine(line)) { std::cout << "\n"; break; }
        std::istringstream in(line);
        std::string a, b, rest;
        in >> a >> b;
        std::getline(in, rest);
        if (a.empty()) continue;
        if (a == "exit" || a == "quit") break;
        try {
            if (a == "dbg" && b == "push") dbgPush(rest);
            else if (a == "dbg" && b == "pull") dbgPull(rest);
            else if (a == "dbg" && b == "invokeq") dbgInvokeq(rest);
            else if (a == "help") say("dbg push <deck id> <directory>\ndbg pull <zip>\ndbg invokeq \"<graphql query>\"\nexit");
            else error("unknown command, try 'help'");
        } catch (const std::exception& e) {
            fatal(e.what());  // one failed command must not end the shell
        }
    }
    write_history(histFile.c_str());
    return 0;
}

}  // namespace hal
