/**
 * @file core/ui.cpp
 * @brief Git-style output.
 *
 * Results go to stdout; progress, errors and hints go to stderr.
 */
#include "common.hpp"
#include "core/ui.hpp"
#include "core/util.hpp"

namespace hal {

// ===================== git-style output =====================
// stdout: results. stderr: progress, error:, fatal:, warning:, hint:, usage:
std::string paint(const std::string& code, const std::string& s, int fd) {
    if (!isatty(fd) || getenv("NO_COLOR")) return s;
    return "\x1b[" + code + "m" + s + "\x1b[m";
}
void say(const std::string& m) { std::cout << m << "\n"; }
static void tagged(const char* code, const char* tag, const std::string& m) {
    std::cout.flush();
    std::cerr << paint(code, tag, 2) << " " << m << "\n";
}
void error(const std::string& m)   { tagged("1;31", "error:", m); }
void fatal(const std::string& m)   { tagged("1;31", "fatal:", m); }
void warning(const std::string& m) { tagged("1;33", "warning:", m); }
void hint(const std::string& m) {
    std::cout.flush();
    std::cerr << paint("33", "hint: " + m, 2) << "\n";
}
void usage(const std::string& m) { std::cout.flush(); std::cerr << "usage: " << m << "\n"; }
// plain stderr line ("Cloning into ...", "remote: ...")
void info(const std::string& m) { std::cout.flush(); std::cerr << m << "\n"; }

// "On deck <title>" - git's "On branch main"
void onDeckLine(const std::string& title, const std::string& id) {
    say("On deck " + deckName(title, id));
}

static int termWidth() {
    struct winsize w;
    for (int fd : {1, 2, 0})
        if (ioctl(fd, TIOCGWINSZ, &w) == 0 && w.ws_col > 0) return w.ws_col;
    if (const char* c = getenv("COLUMNS")) { int v = atoi(c); if (v > 0) return v; }
    return 80;
}

// one keypress, no Enter needed
static int getKey() {
    termios old{}, raw{};
    if (tcgetattr(STDIN_FILENO, &old) != 0) return getchar();  // not a tty
    raw = old;
    raw.c_lflag &= ~(ICANON | ECHO);
    raw.c_cc[VMIN] = 1;
    raw.c_cc[VTIME] = 0;
    tcsetattr(STDIN_FILENO, TCSANOW, &raw);
    int c = getchar();
    tcsetattr(STDIN_FILENO, TCSANOW, &old);
    tcflush(STDIN_FILENO, TCIFLUSH);  // one key = one answer: drop whatever else was typed with it
    return c;
}

// git add -p style prompt: one key, no Enter
bool confirm(const std::string& question) {
    std::cout << paint("1;34", question + " [y,n]? ") << std::flush;
    int y = getKey();
    if (y >= 32 && y < 127) std::cout << (char)y;
    std::cout << "\n";
    if (y == 'y' || y == 'Y') return true;
    info("Aborted.");
    return false;
}

bool readTextLine(std::string& out) {
    if (!std::getline(std::cin, out)) return false;
    if (!out.empty() && out.back() == '\r') out.pop_back();
    return true;
}

}  // namespace hal
