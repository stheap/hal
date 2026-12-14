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

std::string paint(const std::string& code, const std::string& s, int fd = 1);
void say(const std::string& m);
void error(const std::string& m);
void fatal(const std::string& m);
void warning(const std::string& m);
void hint(const std::string& m);
void usage(const std::string& m);
void info(const std::string& m);
void onDeckLine(const std::string& title, const std::string& id);
bool confirm(const std::string& question);
bool readTextLine(std::string& out);

}  // namespace hal
