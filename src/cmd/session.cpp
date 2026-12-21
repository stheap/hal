/**
 * @file cmd/session.cpp
 * @brief Running `hal deploy` sessions: a small registry in ~/.hal/sessions/<n>.json.
 *
 * The first session is 1, the next running one 2, and so on (the lowest free number).
 * Entries of processes that no longer run are dropped whenever the registry is read.
 */
#include "common.hpp"
#include "cmd/session.hpp"
#include "core/config.hpp"
#include "core/ui.hpp"
#include "core/util.hpp"
#include <csignal>
#include <fcntl.h>

namespace hal {
namespace {

fs::path sessionsDir() { return configDir() / "sessions"; }

char g_file[1024] = "";  // this process's entry, removed when it is stopped

void onStop(int) {
    if (g_file[0]) unlink(g_file);
    _exit(0);
}

struct Sess {
    int id = 0, port = 0;
    long pid = 0;
    std::string deckId, title;
    fs::path file;
};

// alive, and still a hal (a recycled pid must not be mistaken for one)
bool isHal(long pid) {
    if (pid <= 0) return false;
    if (kill((pid_t)pid, 0) != 0 && errno != EPERM) return false;
    std::ifstream f("/proc/" + std::to_string(pid) + "/cmdline", std::ios::binary);
    if (!f) return true;  // cannot tell: believe the entry
    std::string c((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    return c.find("hal") != std::string::npos;
}

std::vector<Sess> live() {
    std::vector<Sess> out;
    std::error_code ec;
    for (auto& e : fs::directory_iterator(sessionsDir(), ec)) {
        if (e.path().extension() != ".json") continue;
        Sess s;
        try {
            std::ifstream f(e.path());
            json j = json::parse(f);
            s.id = j.value("id", 0);
            s.pid = j.value("pid", 0L);
            s.port = j.value("port", 0);
            s.deckId = j.value("deckId", std::string());
            s.title = j.value("title", std::string());
        } catch (...) { fs::remove(e.path(), ec); continue; }
        s.file = e.path();
        if (s.id <= 0 || !isHal(s.pid)) { fs::remove(e.path(), ec); continue; }
        out.push_back(s);
    }
    std::sort(out.begin(), out.end(), [](const Sess& a, const Sess& b) { return a.id < b.id; });
    return out;
}

}  // namespace

int sessionRegister(int port, const std::string& deckId, const std::string& title) {
    std::error_code ec;
    fs::create_directories(sessionsDir(), ec);
    std::set<int> used;
    for (auto& s : live()) used.insert(s.id);
    for (int n = 1; n < 10000; n++) {
        if (used.count(n)) continue;
        fs::path p = sessionsDir() / (std::to_string(n) + ".json");
        int fd = open(p.c_str(), O_WRONLY | O_CREAT | O_EXCL, 0600);
        if (fd < 0) { if (errno == EEXIST) continue; return 0; }
        std::string body = json{{"id", n}, {"pid", (long)getpid()}, {"port", port}, {"deckId", deckId}, {"title", title}}.dump() + "\n";
        ssize_t w = write(fd, body.data(), body.size());
        close(fd);
        if (w != (ssize_t)body.size()) { fs::remove(p, ec); return 0; }
        snprintf(g_file, sizeof g_file, "%s", p.c_str());
        signal(SIGTERM, onStop);  // not SIGHUP: a detached 'nohup hal deploy' must survive its terminal closing
        signal(SIGINT, onStop);
        return n;
    }
    return 0;
}

void sessionUnregister() {
    if (g_file[0]) { unlink(g_file); g_file[0] = 0; }
}

int sessionsListCmd() {
    auto v = live();
    if (v.empty()) { info("no deploy sessions running"); return 0; }
    for (auto& s : v)
        say(paint("1;33", std::to_string(s.id)) + "  " + paint("33", s.deckId.empty() ? "-" : s.deckId) + "  " +
            deckName(s.title, s.deckId.empty() ? "(no deck)" : "(no title)") + "  " + paint("1;36", "port " + std::to_string(s.port)) +
            "  http://localhost:" + std::to_string(s.port) + "/");
    return 0;
}

int sessionsStopCmd(const std::vector<std::string>& args) {
    bool all = false;
    std::string ref;
    for (auto& x : args) {
        if (x == "-a" || x == "--all" || x == "all") all = true;
        else if (ref.empty()) ref = x;
    }
    if (!all && ref.empty()) { usage("hal rm -s <session number>\n   or: hal rm -s -a"); return 129; }
    if (!all && (ref.size() > 6 || ref.find_first_not_of("0123456789") != std::string::npos)) {
        error("a session is a number, see 'hal ls -s'");
        return 129;
    }
    std::vector<Sess> targets;
    for (auto& s : live())
        if (all || s.id == std::stoi(ref)) targets.push_back(s);
    if (targets.empty()) {
        if (all) { info("no deploy sessions running"); return 0; }
        error("no deploy session " + ref + " (see 'hal ls -s')");
        return 1;
    }
    int rc = 0;
    for (auto& s : targets) {
        kill((pid_t)s.pid, SIGTERM);
        std::error_code ec;
        for (int i = 0; i < 40 && isHal(s.pid); i++) usleep(50 * 1000);
        if (isHal(s.pid)) { kill((pid_t)s.pid, SIGKILL); usleep(100 * 1000); }
        fs::remove(s.file, ec);
        if (isHal(s.pid)) { error("could not stop session " + std::to_string(s.id)); rc = 1; continue; }
        say("Stopped session " + std::to_string(s.id) + " (" + deckName(s.title, s.deckId.empty() ? "no deck" : "no title") + ", port " + std::to_string(s.port) + ")");
    }
    return rc;
}

}  // namespace hal
