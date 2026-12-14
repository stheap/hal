#include "common.hpp"
#include "cmd/fp.hpp"
#include "core/files.hpp"
#include "core/parallel.hpp"
#include "core/ui.hpp"
#include "core/util.hpp"
#include "net/castle.hpp"
#include "net/http.hpp"
#include "repo/nicks.hpp"

namespace hal {

// ---- hal fp: how much of one deck is in another, part by part ----
// Everything is cut into "path=value" tokens; similarity is the share of tokens two bags have in common.
using Bag = std::vector<size_t>;

static void put(Bag& b, const std::string& token) { b.push_back(std::hash<std::string>{}(token)); }

// 0..1, or -1 when neither side has anything to compare
static double same(const Bag& a, const Bag& b) {
    if (a.empty() && b.empty()) return -1;
    size_t i = 0, j = 0, n = 0;
    while (i < a.size() && j < b.size()) {
        if (a[i] < b[j]) i++;
        else if (b[j] < a[i]) j++;
        else { n++; i++; j++; }
    }
    return 2.0 * n / (a.size() + b.size());
}

enum Cat { LOGIC, ART, POS, COLOR, VAR, TITLE, ID, CATS };
static const char* NAMES[CATS] = {"logic", "art", "pos", "color", "var", "title", "id"};

struct Blueprint { std::string title; Bag part[CATS]; };

struct Deck {
    std::string title;
    std::map<std::string, Blueprint> bps;  // by entry id
    Bag all[CATS];
    std::map<std::string, std::string> vars;  // name -> starting value and lifetime
};

static std::string value(const json& v) {
    if (v.is_number()) { char b[32]; snprintf(b, sizeof b, "%.3f", v.get<double>()); return b; }
    return v.dump();
}

static bool looksLikeId(const std::string& s) {
    if (s.size() == 36 && s[8] == '-' && s[13] == '-' && s[18] == '-' && s[23] == '-') return true;
    return s.size() > 36 && s.find(':') != std::string::npos && s.find(' ') == std::string::npos;
}

// flattens v; anything named like a color goes to colors instead. Array positions are ignored.
static void walk(const json& v, const std::string& path, Bag& out, Bag* colors, const std::set<std::string>& ids) {
    if (v.is_object()) {
        for (auto it = v.begin(); it != v.end(); ++it) {
            const std::string& k = it.key();
            if (k == "undoRedoCount" || k == "hash" || (k == "disabled" && it.value() == false)) continue;
            if (colors && lowerStr(k).find("color") != std::string::npos) walk(it.value(), path + "." + k, *colors, nullptr, ids);
            else walk(it.value(), path + "." + k, out, colors, ids);
        }
    } else if (v.is_array()) {
        for (auto& x : v) walk(x, path, out, colors, ids);
    } else if (v.is_string()) {
        std::string s = v.get<std::string>();
        put(out, path + "=" + (looksLikeId(s) || ids.count(s) ? "<id>" : s));  // a remix may renumber these
    } else put(out, path + "=" + value(v));
}

static const json& member(const json& j, const char* k) {
    static const json none = json::object();
    return j.is_object() && j.contains(k) ? j[k] : none;
}

// what has to be downloaded for one deck
struct Source {
    std::string ref, id;
    json cards;
    std::vector<json> scenes;
};

// finds the deck and lists its cards
static bool findDeck(const std::string& ref, Deck& out, Source& src) {
    std::string id = deckIdFromText(ref);
    if (id.empty() && ref.find('/') != std::string::npos) {  // share link: s.castle.xyz/<short>
        id = deckIdFromText(resolveUrl(trimStr(ref)));
        if (id.empty()) { fatal("not a deck link: " + ref); return false; }
    }
    if (id.empty()) id = resolveRef('d', trimStr(ref));
    json d = fetchDeckForInit(id);
    if (!d.is_object()) { fatal("deck not found: " + ref); return false; }
    out.title = str(d, "title");
    json cards = member(d, "cards");
    if (!cards.is_array()) cards = json::array();

    src = {ref, id, cards, std::vector<json>(cards.size())};
    return true;
}

// the cards of both decks share one queue, taking turns, so both are read at once
static bool download(Source (&src)[2]) {
    std::vector<std::pair<int, size_t>> jobs;
    for (size_t i = 0; i < std::max(src[0].cards.size(), src[1].cards.size()); i++)
        for (int d = 0; d < 2; d++)
            if (i < src[d].cards.size()) jobs.push_back({d, i});
    std::vector<std::string> failed(jobs.size());
    {
        Progress pg("Reading both decks", jobs.size());
        parallelFor(jobs.size(), DOWNLOADS, [&](size_t j) {
            Source& s = src[jobs[j].first];
            size_t i = jobs[j].second;
            std::string url = str(s.cards[i], "sceneDataUrl");
            if (!url.empty()) {
                try { s.scenes[i] = json::parse(httpGet(url)); } catch (const std::exception& e) { failed[j] = e.what(); }
            }
            pg.tick();
        });
        pg.done();
    }
    for (size_t j = 0; j < jobs.size(); j++)
        if (!failed[j].empty()) {  // a partial score would mislead
            fatal("could not read a card of " + src[jobs[j].first].ref + ": " + failed[j]);
            return false;
        }
    return true;
}

// turns the downloaded cards into fingerprints
static void build(Source& src, Deck& out) {
    const std::string &ref = src.ref, &id = src.id;
    const json& cards = src.cards;
    std::vector<json>& scenes = src.scenes;

    std::set<std::string> ids = {id};
    put(out.all[ID], id);
    put(out.all[TITLE], "deck=" + out.title);
    for (auto& c : cards) {
        std::string cid = str(c, "cardId");
        ids.insert(cid);
        put(out.all[ID], cid);
        put(out.all[TITLE], "card=" + str(c, "title"));
    }

    for (auto& scene : scenes) {
        const json& snap = scene.is_object() && scene.contains("snapshot") ? scene["snapshot"] : scene;
        std::string code = str(member(scene, "experimentalWeb"), "bundle");  // web decks: one page of code per card
        if (!code.empty()) {
            Blueprint& web = out.bps["<web>"];
            web.title = "web code";
            std::string piece;
            for (char ch : code + "\n") {
                if (ch != '\n' && ch != ';' && ch != '{' && ch != '}' && ch != ',') piece += ch;
                else {
                    if (!blank(piece)) put(web.part[LOGIC], trimStr(piece));
                    piece.clear();
                }
            }
        }
        walk(member(snap, "sceneProperties"), "scene", out.all[ART], &out.all[COLOR], ids);
        const json& lib = member(snap, "library");
        for (auto it = lib.begin(); it != lib.end(); ++it) {
            if (out.bps.count(it.key())) continue;  // the same blueprint is listed on every card
            Blueprint& bp = out.bps[it.key()];
            bp.title = str(it.value(), "title");
            put(bp.part[TITLE], "title=" + bp.title);
            put(bp.part[ID], it.key());
            std::string asset = str(member(it.value(), "library"), "blueprintAssetId");
            if (!asset.empty()) put(bp.part[ID], asset);
            const json& comps = member(member(it.value(), "actorBlueprint"), "components");
            for (auto c = comps.begin(); c != comps.end(); ++c) {
                if (c.key() == "Drawing2" || c.key() == "Text") walk(c.value(), c.key(), bp.part[ART], &bp.part[COLOR], ids);
                else if (c.key() == "LocalVariables") walk(c.value(), c.key(), bp.part[VAR], nullptr, ids);
                else if (c.key() != "Body") walk(c.value(), c.key(), bp.part[LOGIC], nullptr, ids);
            }
        }
        const json& actors = member(snap, "actors");
        if (!actors.is_array()) continue;
        for (auto& a : actors) {
            auto it = out.bps.find(str(a, "parentEntryId"));
            if (it == out.bps.end()) continue;
            const json& own = member(member(member(a, "bp"), "components"), "Body");
            const json& def = member(member(member(member(lib, it->first.c_str()), "actorBlueprint"), "components"), "Body");
            std::string at;
            for (const char* k : {"x", "y", "angle", "widthScale", "heightScale"})
                at += value(own.contains(k) ? own[k] : def.contains(k) ? def[k] : json(0)) + " ";
            put(it->second.part[POS], at);
            put(out.all[POS], at);
        }
    }

    json vars;
    try {
        if (!fetchRemoteVars(id, discoverVarSchema(), vars)) warning("could not read the variables of " + ref);
    } catch (const std::exception&) { warning("could not read the variables of " + ref); }
    if (vars.is_array())
        for (auto& v : vars) {
            std::string name = str(v, "name"), val = value(member(v, "initialValue")) + " " + str(v, "lifetime");
            out.vars[name] = val;
            put(out.all[VAR], name);  // a renamed variable and a changed value each cost part of the score
            put(out.all[VAR], name + "=" + val);
        }

    for (auto& kv : out.bps) {
        for (auto& p : kv.second.part) std::sort(p.begin(), p.end());
        for (int c : {VAR, TITLE, ID}) out.all[c].insert(out.all[c].end(), kv.second.part[c].begin(), kv.second.part[c].end());
    }
    for (auto& p : out.all) std::sort(p.begin(), p.end());
}

struct Match {
    const Blueprint *a = nullptr, *b = nullptr;  // original, compared (one may be missing)
    double score[CATS], overall = 0;
};

static double mean(const double* s) {
    double sum = 0;
    int n = 0;
    for (int c = 0; c < CATS; c++)
        if (s[c] >= 0) { sum += s[c]; n++; }
    return n ? sum / n : -1;
}

// pairs up blueprints by logic, art and title, best pairs first
static std::vector<Match> match(const Deck& x, const Deck& y) {
    struct Cand { double s; const std::string *i, *j; };
    std::vector<Cand> cands;
    for (auto& a : x.bps)
        for (auto& b : y.bps) {
            double sum = 0;
            int n = 0;
            for (int c : {LOGIC, ART, TITLE}) {
                double s = same(a.second.part[c], b.second.part[c]);
                if (s >= 0) { sum += s; n++; }
            }
            double s = (n ? sum / n : 0) + (a.first == b.first ? 1 : 0);
            if (s >= 0.25) cands.push_back({s, &a.first, &b.first});
        }
    std::stable_sort(cands.begin(), cands.end(), [](const Cand& p, const Cand& q) { return p.s > q.s; });
    std::set<std::string> usedA, usedB;
    std::vector<Match> out;
    for (auto& c : cands) {
        if (usedA.count(*c.i) || usedB.count(*c.j)) continue;
        usedA.insert(*c.i);
        usedB.insert(*c.j);
        Match m;
        m.a = &x.bps.at(*c.i);
        m.b = &y.bps.at(*c.j);
        for (int k = 0; k < CATS; k++) m.score[k] = same(m.a->part[k], m.b->part[k]);
        out.push_back(m);
    }
    auto lonely = [&](const Blueprint& bp, bool original) {
        Match m;
        (original ? m.a : m.b) = &bp;
        for (int k = 0; k < CATS; k++) m.score[k] = bp.part[k].empty() ? -1 : 0;
        out.push_back(m);
    };
    for (auto& a : x.bps) if (!usedA.count(a.first)) lonely(a.second, true);
    for (auto& b : y.bps) if (!usedB.count(b.first)) lonely(b.second, false);
    for (auto& m : out) m.overall = mean(m.score);
    return out;
}

static std::string pct(double s) {
    if (s < 0) return "  - ";
    char b[8];
    int p = (int)std::floor(s * 100 + 1e-9);  // never round up to 100%
    snprintf(b, sizeof b, "%3d%%", p);
    return b;
}

static std::string label(const Match& m) {
    const Blueprint* bp = m.a ? m.a : m.b;
    std::string n = bp->title.empty() ? "(untitled)" : flat(bp->title);
    if (!m.b) n += "  [removed]";
    else if (!m.a) n += "  [added]";
    else if (m.a->title != m.b->title) n += " -> " + flat(m.b->title);
    return n;
}

int fpCmd(const std::vector<std::string>& args) {
    const char* help = "hal fp -c <original> <deck> [-bp] [-logic] [-art] [-pos] [-color] [-var] [-title] [-id]";
    std::vector<std::string> refs;
    std::vector<int> show;
    bool bps = false;
    for (auto& a : args) {
        if (a == "-c" || a == "--compare") continue;
        if (a == "-bp") { bps = true; continue; }
        if (!a.empty() && a[0] == '-') {
            int k = 0;
            while (k < CATS && a != std::string("-") + NAMES[k]) k++;
            if (k < CATS) { show.push_back(k); continue; }
            usage(help);
            return 129;
        }
        refs.push_back(a);
    }
    if (refs.size() != 2) { usage(help); return 129; }

    Deck x, y;
    Source src[2];
    if (!findDeck(refs[0], x, src[0]) || !findDeck(refs[1], y, src[1]) || !download(src)) return 1;
    build(src[0], x);
    build(src[1], y);
    std::vector<Match> m = match(x, y);

    // logic, art and color are averaged over blueprints; the rest compare the whole decks
    double total[CATS];
    for (int k = 0; k < CATS; k++) {
        if (k == LOGIC || k == ART || k == COLOR) {
            double sum = 0;
            int n = 0;
            for (auto& r : m)
                if (r.score[k] >= 0) { sum += r.score[k]; n++; }
            total[k] = n ? sum / n : -1;
        } else total[k] = same(x.all[k], y.all[k]);
    }

    say("original: " + (x.title.empty() ? refs[0] : x.title) + "  (" + plural(x.bps.size() - x.bps.count("<web>"), "blueprint") + (x.bps.count("<web>") ? " + web code" : "") + ")");
    say("compared: " + (y.title.empty() ? refs[1] : y.title) + "  (" + plural(y.bps.size() - y.bps.count("<web>"), "blueprint") + (y.bps.count("<web>") ? " + web code" : "") + ")");
    say("overall " + pct(mean(total)));
    for (int k = 0; k < CATS; k++) say(std::string("  ") + NAMES[k] + std::string(8 - strlen(NAMES[k]), ' ') + pct(total[k]));

    auto ranked = [&](const std::function<double(const Match&)>& by, const std::function<std::string(const Match&)>& line) {
        std::vector<const Match*> v;
        for (auto& r : m) if (by(r) >= 0) v.push_back(&r);
        std::stable_sort(v.begin(), v.end(), [&](const Match* p, const Match* q) { return by(*p) > by(*q); });
        for (auto* r : v) say(line(*r));
    };
    if (bps) {
        say("\nblueprints:");
        ranked([](const Match& r) { return r.overall; }, [](const Match& r) {
            return pct(r.overall) + "  rules " + pct(r.score[LOGIC]) + "  art " + pct(r.score[ART]) + "  " + label(r);
        });
    }
    for (int k : show) {
        say(std::string("\n") + NAMES[k] + ":");
        if (k == VAR) {
            std::vector<std::pair<double, std::string>> v;
            for (auto& a : x.vars) {
                auto it = y.vars.find(a.first);
                if (it == y.vars.end()) v.push_back({0, a.first + "  [removed]"});
                else v.push_back({it->second == a.second ? 1 : 0.5, a.first + (it->second == a.second ? "" : "  [value changed]")});
            }
            for (auto& b : y.vars) if (!x.vars.count(b.first)) v.push_back({0, b.first + "  [added]"});
            std::stable_sort(v.begin(), v.end(), [](const auto& p, const auto& q) { return p.first > q.first; });
            if (v.empty()) say("  no deck variables");
            for (auto& r : v) say(pct(r.first) + "  " + r.second);
            continue;
        }
        ranked([k](const Match& r) { return r.score[k]; }, [k](const Match& r) { return pct(r.score[k]) + "  " + label(r); });
    }
    return 0;
}

}  // namespace hal
