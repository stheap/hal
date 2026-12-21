/**
 * @file docs.cpp
 * @brief hal docs: Castle's documentation (behaviors, rules, expressions, Lua API, multiplayer), built into hal.
 *
 * The text is the app's own reference, embedded at build time from src/docs/castle-docs.md. It is split into
 * topics at its headings; a heading directly followed by another heading ("### Analog stick {#id}" then
 * "# Analog stick") is one topic with several names.
 */
#include "cmd/docs.hpp"

#include <sys/ioctl.h>
#include <unistd.h>

#include "castle_docs.hpp"
#include "core/ui.hpp"

namespace hal {
namespace {

struct Topic {
    int level = 0;
    std::string title;                // what it is called in the listing
    std::string id;                   // the {#anchor}, e.g. behaviors-gravity
    std::string parent;               // the topic it sits under, to tell apart the many "Properties"
    std::vector<std::string> names;   // title, other headings, front-matter title, anchor id
    std::vector<std::string> body;
    size_t first = 0;                 // index in the topic list, for subtopics
};

std::string lower(std::string s) {
    for (auto& c : s) c = (char)tolower((unsigned char)c);
    return s;
}
std::string trim(const std::string& s) {
    size_t a = s.find_first_not_of(" \t\r"), b = s.find_last_not_of(" \t\r");
    return a == std::string::npos ? "" : s.substr(a, b - a + 1);
}
bool blank(const std::string& s) { return trim(s).empty(); }

// "`math.choose(a, b)` {#choose}" -> title "math.choose(a, b)", id "choose"
void splitHeading(const std::string& raw, std::string& title, std::string& id) {
    title = trim(raw);
    id.clear();
    size_t p = title.rfind("{#");
    if (p != std::string::npos && title.back() == '}') {
        id = title.substr(p + 2, title.size() - p - 3);
        title = trim(title.substr(0, p));
    }
    title.erase(std::remove(title.begin(), title.end(), '`'), title.end());
}

// the part of a name people type: "math.choose(a, b)" -> "choose"
std::string core(const std::string& name) {
    std::string s = lower(name);
    size_t p = s.find('(');
    if (p != std::string::npos) s = trim(s.substr(0, p));
    p = s.rfind('.');
    if (p != std::string::npos && p + 1 < s.size()) s = s.substr(p + 1);
    return s;
}

// "[Rules](#reference-rule)" -> "Rules" in a heading
std::string inlineTitle(const std::string& s) {
    std::string out;
    for (size_t i = 0; i < s.size();) {
        if (s[i] == '[') {
            size_t e = s.find("](", i), c = e == std::string::npos ? e : s.find(')', e);
            if (e != std::string::npos && c != std::string::npos) { out += s.substr(i + 1, e - i - 1); i = c + 1; continue; }
        }
        out += s[i++];
    }
    return out;
}

const std::vector<Topic>& topics() {
    static std::vector<Topic> all;
    if (!all.empty()) return all;
    std::istringstream in(CASTLE_DOCS);
    std::string line;
    bool fence = false, front = false;
    Topic* cur = nullptr;
    auto empty = [&] {  // nothing but blank lines and front matter so far
        for (auto& l : cur->body) if (!blank(l)) return false;
        return true;
    };
    while (std::getline(in, line)) {
        std::string t = trim(line);
        if (t.rfind("```", 0) == 0 || t.rfind("'''", 0) == 0) { fence = !fence; if (cur) cur->body.push_back(line); continue; }
        if (!fence && t == "=====DOC=====") { cur = nullptr; continue; }
        if (!fence && t == "---") {  // front matter between two ---, or a rule between pages
            if (cur && empty() && !front) { front = true; continue; }
            if (front) { front = false; continue; }
            continue;
        }
        if (front) {
            if (t.rfind("title:", 0) == 0 && cur) { cur->title = trim(t.substr(6)); cur->names.push_back(cur->title); }
            continue;
        }
        size_t h = 0;
        while (!fence && h < t.size() && t[h] == '#') h++;
        if (!fence && h >= 1 && h <= 4 && h < t.size() && t[h] == ' ') {
            std::string title, id;
            splitHeading(t.substr(h + 1), title, id);
            if (cur && empty()) {  // the same topic under another heading
                cur->names.push_back(title);
                if (!id.empty()) { cur->names.push_back(id); if (cur->id.empty()) cur->id = id; }
                if ((int)h > cur->level) { cur->level = (int)h; }
                continue;
            }
            all.emplace_back();
            cur = &all.back();
            cur->level = (int)h;
            cur->title = title;
            cur->names.push_back(title);
            if (!id.empty()) { cur->names.push_back(id); cur->id = id; }
            cur->first = all.size() - 1;
            continue;
        }
        if (cur) cur->body.push_back(line);
    }
    // pointers into the vector were only used while building, so drop topics with no text at all
    std::vector<Topic> keep;
    for (auto& tp : all) {
        bool text = false;
        for (auto& l : tp.body) if (!blank(l)) text = true;
        if (text || tp.level <= 3) keep.push_back(tp);
    }
    all = keep;
    std::vector<size_t> up;  // the open topics, by level
    for (size_t i = 0; i < all.size(); i++) {
        Topic& t = all[i];
        t.first = i;
        t.title = inlineTitle(t.title);
        for (auto& n : t.names) n = inlineTitle(n);
        while (!up.empty() && all[up.back()].level >= t.level) up.pop_back();
        if (!t.id.empty()) {  // "behaviors-gravity" is called "gravity" too, and "gravity properties" finds its Properties
            std::string sfx = t.id.substr(t.id.find('-') == std::string::npos ? 0 : t.id.find('-') + 1);
            t.names.push_back(sfx);
            t.names.push_back(sfx + " " + t.title);
        }
        if (!up.empty()) {
            t.parent = all[up.back()].title;
            t.names.push_back(t.parent + " " + t.title);
        }
        up.push_back(i);
    }
    return all;
}

// 3 = a name is exactly the query, 2 = starts with it, 1 = contains it (or every word of it)
int score(const Topic& t, const std::string& q) {
    int best = 0;
    for (auto& n : t.names) {
        std::string l = lower(n), c = core(n);
        int s = 0;
        if (l == q || c == q) s = 3;
        else if (l.rfind(q, 0) == 0 || c.rfind(q, 0) == 0) s = 2;
        else if (l.find(q) != std::string::npos) s = 1;
        else {
            std::istringstream w(q);
            std::string x;
            bool all = true, any = false;
            while (w >> x) { any = true; if (l.find(x) == std::string::npos) all = false; }
            if (any && all) s = 1;
        }
        best = std::max(best, s);
    }
    return best;
}

// the name to show for a topic; plain "Properties" says which behavior's
std::string labelOf(const std::vector<Topic>& all, const Topic& t) {
    size_t same = 0;
    for (auto& u : all) if (u.title == t.title) same++;
    if (same < 2) return t.title;
    std::string d = !t.id.empty() ? t.id.substr(t.id.find('-') == std::string::npos ? 0 : t.id.find('-') + 1) : t.parent;
    return d.empty() ? t.title : t.title + paint("2", "  (" + d + ")");
}

size_t termWidth() {
    struct winsize ws{};
    size_t w = ioctl(1, TIOCGWINSZ, &ws) == 0 && ws.ws_col ? ws.ws_col : 80;
    return std::max<size_t>(30, std::min<size_t>(w, 100));
}

// [text](#anchor) -> text, [text](https://x) -> text (https://x), `code` and **bold** lose their markers
std::string inlineText(const std::string& s) {
    std::string out;
    for (size_t i = 0; i < s.size();) {
        if (s[i] == '[') {
            size_t e = s.find("](", i);
            size_t c = e == std::string::npos ? e : s.find(')', e);
            if (e != std::string::npos && c != std::string::npos) {
                std::string text = s.substr(i + 1, e - i - 1), url = s.substr(e + 2, c - e - 2);
                out += text;
                if (url.rfind("http", 0) == 0) out += " (" + url + ")";
                i = c + 1;
                continue;
            }
        }
        if (s.compare(i, 2, "**") == 0 || s[i] == '`') { i += s[i] == '`' ? 1 : 2; continue; }
        out += s[i++];
    }
    size_t p;
    while ((p = out.find("{#")) != std::string::npos) {  // a leftover anchor
        size_t e = out.find('}', p);
        if (e == std::string::npos) break;
        out.erase(p, e - p + 1);
    }
    return out;
}

void wrap(std::ostream& o, const std::string& line, size_t width) {
    size_t ind = line.find_first_not_of(' ');
    if (ind == std::string::npos) { o << "\n"; return; }
    std::string lead = line.substr(0, ind), body = line.substr(ind), hang = lead;
    if (body.rfind("* ", 0) == 0 || body.rfind("- ", 0) == 0) { body = "• " + body.substr(2); hang += "  "; }
    else if (isdigit((unsigned char)body[0])) { size_t d = body.find(". "); if (d != std::string::npos && d < 3) hang += std::string(d + 2, ' '); }
    std::istringstream w(body);
    std::string word, cur = lead;
    bool first = true;
    size_t col = lead.size();
    while (w >> word) {
        size_t len = 0;
        for (unsigned char c : word) if ((c & 0xC0) != 0x80) len++;
        if (!first && col + 1 + len > width) { o << cur << "\n"; cur = hang; col = hang.size(); first = true; }
        if (!first) { cur += " "; col++; }
        cur += word;
        col += len;
        first = false;
    }
    o << cur << "\n";
}

void show(std::ostream& o, const std::vector<Topic>& all, size_t i) {
    const Topic& t = all[i];
    size_t width = termWidth();
    o << paint("1;36", t.title) << "\n";
    bool fence = false, gap = true;
    for (auto& raw : t.body) {
        std::string tr = trim(raw);
        if (tr.rfind("```", 0) == 0 || tr.rfind("'''", 0) == 0) { fence = !fence; continue; }
        if (fence) { o << "    " << paint("33", raw) << "\n"; gap = false; continue; }
        if (tr.empty()) { if (!gap) o << "\n"; gap = true; continue; }
        if (tr[0] == '#') {  // a heading inside a topic that was kept whole
            size_t h = 0;
            while (h < tr.size() && tr[h] == '#') h++;
            std::string title, id;
            splitHeading(tr.substr(h), title, id);
            if (!gap) o << "\n";
            o << paint("1", inlineText(title)) << "\n";
            gap = true;
            continue;
        }
        wrap(o, inlineText(raw), width);
        gap = false;
    }
    std::string subs;
    for (size_t j = i + 1; j < all.size() && all[j].level > t.level; j++) subs += "\n  " + all[j].title;
    if (!subs.empty()) o << "\n" << paint("1", "Subtopics") << subs << "\n";
}

// stdout, through less when it is a terminal and the text is longer than the screen
void out(const std::string& text) {
    struct winsize ws{};
    size_t rows = ioctl(1, TIOCGWINSZ, &ws) == 0 && ws.ws_row ? ws.ws_row : 0;
    size_t lines = std::count(text.begin(), text.end(), '\n');
    if (isatty(1) && rows && lines >= rows) {
        if (FILE* p = popen("less -FRX 2>/dev/null", "w")) {
            fwrite(text.data(), 1, text.size(), p);
            if (pclose(p) == 0) return;
        }
    }
    std::cout << text;
}

void listAll(const std::vector<Topic>& all, const std::string& filter) {
    std::ostringstream o;
    std::string q = lower(trim(filter));
    for (auto& t : all) {
        if (!q.empty() && score(t, q) == 0) continue;
        if (q.empty() && t.level > 3) continue;
        std::string label = labelOf(all, t);
        o << std::string((size_t)std::max(0, t.level - 1) * 2, ' ') << (t.level <= 2 ? paint("1", label) : label) << "\n";
    }
    out(o.str());
}

int search(const std::vector<Topic>& all, const std::string& text) {
    std::string q = lower(text);
    std::ostringstream o;
    size_t hits = 0;
    for (auto& t : all)
        for (auto& l : t.body) {
            if (lower(l).find(q) == std::string::npos) continue;
            std::string s = trim(inlineText(l));
            if (s.rfind("* ", 0) == 0 || s.rfind("- ", 0) == 0) s = s.substr(2);
            if (s.size() > 110) s = s.substr(0, 107) + "...";
            o << paint("33", labelOf(all, t)) << ": " << s << "\n";
            hits++;
            break;  // one line per topic
        }
    if (!hits) { error("nothing in the docs mentions '" + text + "'"); return 1; }
    out(o.str());
    return 0;
}

}  // namespace

int docsCmd(const std::vector<std::string>& args) {
    const auto& all = topics();
    std::string q, filter;
    bool list = false, find = false;
    int pick = 0;
    for (size_t i = 0; i < args.size(); i++) {
        const std::string& a = args[i];
        if (a == "-l" || a == "--list") list = true;
        else if (a == "-s" || a == "--search") find = true;
        else if ((a == "-n" || a == "--number") && i + 1 < args.size()) pick = atoi(args[++i].c_str());
        else if (a == "-h" || a == "--help") { usage("hal docs [<topic>] [-n <number>] | -l [<filter>] | -s <text>"); return 0; }
        else if (!a.empty() && a[0] == '-') { usage("hal docs [<topic>] [-n <number>] | -l [<filter>] | -s <text>"); return 129; }
        else q += (q.empty() ? "" : " ") + a;
    }
    if (list || q.empty()) { listAll(all, q); if (q.empty() && !list) info("hal docs <topic> shows a page, hal docs -l lists them all."); return 0; }
    if (find) return search(all, q);

    std::string lq = lower(trim(q));
    int top = 0;
    std::vector<size_t> hit;
    for (size_t i = 0; i < all.size(); i++) {
        int s = score(all[i], lq);
        if (s > top) { top = s; hit.clear(); }
        if (s == top && s > 0) hit.push_back(i);
    }
    if (hit.empty()) {
        error("no docs topic matches '" + q + "'");
        hint("try: hal docs -s " + q);
        return 1;
    }
    if (pick > 0) {
        if ((size_t)pick > hit.size()) { error("there are only " + std::to_string(hit.size()) + " matches"); return 1; }
        hit = {hit[(size_t)pick - 1]};
    }
    if (hit.size() > 1) {  // several pages: an exact title wins, else list them
        std::vector<size_t> exact;
        for (size_t i : hit) if (lower(all[i].title) == lq) exact.push_back(i);
        if (exact.size() == 1) hit = exact;
    }
    if (hit.size() == 1) {
        std::ostringstream o;
        show(o, all, hit[0]);
        out(o.str());
        return 0;
    }
    std::ostringstream o;
    o << hit.size() << " topics match '" << q << "':\n";
    for (size_t n = 0; n < hit.size() && n < 30; n++) o << "  " << paint("33", std::to_string(n + 1)) << "  " << labelOf(all, all[hit[n]]) << "\n";
    out(o.str());
    hint("hal docs " + q + " -n <number>");
    return 0;
}

}  // namespace hal
