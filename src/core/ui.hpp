#pragma once
#include "common.hpp"

namespace hal {

// "Receiving cards:  50% (1/2)" ... "Receiving cards: 100% (2/2), done."  (only on a terminal)
struct Progress {
    std::string label;
    size_t total, n = 0;
    bool on, open = false;
    std::mutex m;
    Progress(std::string l, size_t t) : label(std::move(l)), total(t), on(t > 0 && isatty(2)) {
        std::cout.flush();
        draw("\r");
    }
    void draw(const char* end) {
        if (!on) return;
        char pct[8];
        snprintf(pct, sizeof pct, "%3d%%", (int)(n * 100 / total));
        std::string tail = std::string(": ") + pct + " (" + std::to_string(n) + "/" + std::to_string(total) + ")";
        // a line that wraps can't be redrawn with \r, so shorten the label to fit
        struct winsize ws{};
        size_t width = ioctl(2, TIOCGWINSZ, &ws) == 0 && ws.ws_col ? ws.ws_col : 80;
        size_t used = tail.size() + (end[0] == ',' ? strlen(end) - 1 : 0) + 3;
        size_t room = width > used ? width - used : 0, cut = 0, cols = 0;
        for (; cut < label.size(); cut++)
            if ((label[cut] & 0xC0) != 0x80 && ++cols > room) break;  // whole UTF-8 characters
        std::string shown = cut < label.size() ? label.substr(0, cut) + ".." : label;
        std::cerr << shown << tail << "\x1b[K" << end << std::flush;
        open = true;
    }
    void tick() {
        std::lock_guard<std::mutex> lk(m);
        n++;
        draw("\r");
    }
    void done() {
        if (!open) return;
        draw(", done.\n");
        open = false;
    }
    ~Progress() { if (open) std::cerr << "\n"; }  // interrupted: keep the last count on screen
};

/// Wraps `s` in an ANSI color when `fd` is a terminal and NO_COLOR is unset.
std::string paint(const std::string& code, const std::string& s, int fd = 1);
/// A result line on stdout.
void say(const std::string& m);
/// "error:" on stderr.
void error(const std::string& m);
/// "fatal:" on stderr.
void fatal(const std::string& m);
/// "warning:" on stderr.
void warning(const std::string& m);
/// "hint:" on stderr.
void hint(const std::string& m);
/// How to call a command, on stderr.
void usage(const std::string& m);
/// A side note on stderr, out of the way of results.
void info(const std::string& m);
/// "On deck <title>".
void onDeckLine(const std::string& title, const std::string& id);
/// Asks y/n with a single key press ("<question> [y,n]? "). Anything but y aborts and prints "Aborted.".
/// Prompts go to stderr, so stdout stays clean for results.
bool confirm(const std::string& question);
/// Asks for one line of text ("<prompt>: "). The answer is trimmed. Returns false (after printing "Aborted.")
/// at end of input, or on a blank answer when `required`.
bool ask(const std::string& prompt, std::string& out, bool required = true);
/// Asks for a number from 1 to n ("<prompt> [1-n]? "), asking again on bad input.
/// Returns the 0-based index, or -1 when aborted.
int askNumber(const std::string& prompt, size_t n);
/// One line from stdin; false at end of input.
bool readTextLine(std::string& out);

}  // namespace hal
