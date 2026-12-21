/**
 * @file cmd/thumb.cpp
 * @brief The deck thumbnail (the card's background image on Castle), set through `hal config -d <deck> thumb <image>`.
 *
 * Castle keeps the thumbnail on the card, not in the deck files. It is uploaded as an image file
 * (uploadBase64) and attached to the card with `backgroundImageFileId`.
 *
 * Saving a card without scene data would REPLACE its scene with an empty one, so this command first
 * downloads the card's current scene, uploads it again with the new image, and checks afterwards
 * that the scene came back the same size. Nothing is written before the scene was downloaded.
 *
 * Resizing is done by ImageMagick (`magick` or `convert`), so the fit options need it installed.
 */
#include "common.hpp"
#include "cmd/thumb.hpp"
#include "core/files.hpp"
#include "core/ui.hpp"
#include "core/util.hpp"
#include "net/api.hpp"
#include "net/castle.hpp"
#include "net/http.hpp"
#include "repo/nicks.hpp"
#include "repo/workspace.hpp"

#include <fcntl.h>

namespace hal {

namespace {

// Castle cards are 5:7 (portrait). 720x1008 is what the app itself produced for a deck's thumbnail.
const int kDefW = 720, kDefH = 1008;

using Opts = ThumbSettings;

bool parseSize(const std::string& s, int& w, int& h) {
    int a = 0, b = 0;
    char x = 0, junk = 0;
    if (sscanf(s.c_str(), "%d%c%d%c", &a, &x, &b, &junk) != 3 || (x != 'x' && x != 'X')) return false;
    if (a < 16 || b < 16 || a > 4096 || b > 4096) return false;
    w = a; h = b;
    return true;
}

// colours and geometries go to ImageMagick as one argument (no shell), but keep them tame anyway
bool safeWord(const std::string& s) {
    if (s.empty() || s.size() > 64 || s[0] == '-' || s[0] == '@') return false;
    for (char c : s)
        if (!(isalnum((unsigned char)c) || strchr("#(),.%+-_ ", c))) return false;
    return true;
}

std::string base64(const std::string& in) {
    static const char* T = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string o;
    o.reserve((in.size() + 2) / 3 * 4);
    size_t i = 0;
    for (; i + 2 < in.size(); i += 3) {
        uint32_t n = ((uint8_t)in[i] << 16) | ((uint8_t)in[i + 1] << 8) | (uint8_t)in[i + 2];
        o += T[n >> 18]; o += T[(n >> 12) & 63]; o += T[(n >> 6) & 63]; o += T[n & 63];
    }
    if (i + 1 == in.size()) {
        uint32_t n = (uint8_t)in[i] << 16;
        o += T[n >> 18]; o += T[(n >> 12) & 63]; o += "==";
    } else if (i + 2 == in.size()) {
        uint32_t n = ((uint8_t)in[i] << 16) | ((uint8_t)in[i + 1] << 8);
        o += T[n >> 18]; o += T[(n >> 12) & 63]; o += T[(n >> 6) & 63]; o += '=';
    }
    return o;
}

std::string readAll(const fs::path& p) {
    std::ifstream f(p, std::ios::binary);
    std::ostringstream ss;
    ss << f.rdbuf();
    return ss.str();
}

std::string findMagick() {
    const char* path = getenv("PATH");
    std::string ps = path ? path : "";
    for (const char* name : {"magick", "convert"}) {
        std::stringstream ss(ps);
        std::string dir;
        while (std::getline(ss, dir, ':')) {
            if (dir.empty()) continue;
            fs::path c = fs::path(dir) / name;
            if (access(c.c_str(), X_OK) == 0) return c.string();
        }
    }
    return "";
}

// runs argv without a shell; returns the exit code, `err` gets what it printed
int run(const std::vector<std::string>& argv, std::string& err) {
    fs::path log = fs::temp_directory_path() / ("hal-thumb-" + std::to_string(getpid()) + ".log");
    pid_t pid = fork();
    if (pid < 0) { err = "fork failed"; return -1; }
    if (pid == 0) {
        int fd = open(log.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0600);
        if (fd >= 0) { dup2(fd, 1); dup2(fd, 2); close(fd); }
        std::vector<char*> av;
        for (auto& s : argv) av.push_back(const_cast<char*>(s.c_str()));
        av.push_back(nullptr);
        execvp(av[0], av.data());
        _exit(127);
    }
    int st = 0;
    waitpid(pid, &st, 0);
    err = readAll(log);
    std::error_code ec;
    fs::remove(log, ec);
    return WIFEXITED(st) ? WEXITSTATUS(st) : -1;
}

// width and height of a PNG, 0 if it isn't one
void pngSize(const std::string& d, int& w, int& h) {
    w = h = 0;
    if (d.size() < 24 || d.compare(1, 3, "PNG") != 0) return;
    auto be = [&](size_t o) { return ((uint8_t)d[o] << 24) | ((uint8_t)d[o + 1] << 16) | ((uint8_t)d[o + 2] << 8) | (uint8_t)d[o + 3]; };
    w = be(16); h = be(20);
}

// the magick arguments for the chosen fit
std::vector<std::string> buildArgs(const std::string& magick, const Opts& o, const std::string& in, const std::string& out) {
    std::string W = std::to_string(o.w), H = std::to_string(o.h), box = W + "x" + H;
    std::vector<std::string> a = {magick, in + "[0]", "-auto-orient"};
    if (!o.crop.empty()) { a.push_back("-crop"); a.push_back(o.crop); a.push_back("+repage"); }
    if (o.fit == "stretch") {
        a.insert(a.end(), {"-resize", box + "!"});
    } else if (o.fit == "cover") {
        a.insert(a.end(), {"-resize", box + "^", "-gravity", o.gravity, "-extent", box});
    } else if (o.bg == "blur") {  // sharp copy on top of a blurred, enlarged copy of itself
        a.insert(a.end(), {"(", "-clone", "0", "-resize", box + "^", "-gravity", "center", "-extent", box,
                           "-blur", "0x24", ")",
                           "(", "-clone", "0", "-resize", box, ")",
                           "-delete", "0", "-gravity", "center", "-compose", "over", "-composite"});
    } else {
        bool none = o.bg == "none" || o.bg == "transparent";
        a.insert(a.end(), {"-resize", box, "-background", none ? "none" : o.bg, "-gravity", "center", "-extent", box});
        if (!none) a.insert(a.end(), {"-alpha", "remove", "-alpha", "off"});
    }
    a.push_back("PNG32:" + out);
    return a;
}

}  // namespace

std::string checkThumb(const ThumbSettings& o) {
    if (o.image.empty()) return "thumbnail: no image given";
    if (o.fit != "contain" && o.fit != "cover" && o.fit != "stretch") return "thumb.fit must be contain, cover or stretch";
    static const std::set<std::string> grav = {"center", "north", "south", "east", "west", "northeast", "northwest", "southeast", "southwest"};
    if (!grav.count(o.gravity)) return "bad thumb.gravity '" + o.gravity + "'";
    if (!safeWord(o.bg)) return "bad thumb.bg value";
    if (!o.crop.empty() && !safeWord(o.crop)) return "bad thumb.crop value";
    if (o.w < 16 || o.h < 16 || o.w > 4096 || o.h > 4096) return "thumb.size must be WxH between 16 and 4096";
    if (!fs::exists(o.image)) return "no such file: " + o.image;
    return "";
}

bool parseThumbSize(const std::string& s, ThumbSettings& o) { return parseSize(s, o.w, o.h); }

std::string thumbnailInfo(const json& deck) {
    if (!deck.is_object() || !deck.contains("initialCard") || !deck["initialCard"].is_object()) return "";
    const json& bi = deck["initialCard"]["backgroundImage"];
    if (!bi.is_object() || str(bi, "fileId").empty()) return "";
    return str(bi, "width") + "x" + str(bi, "height") + " (file " + str(bi, "fileId") + ")";
}

int setThumbnail(const std::string& deckId, const ThumbSettings& o) {
    // ---- make the image ----
    std::string data;
    fs::path tmp = fs::temp_directory_path() / ("hal-thumb-" + std::to_string(getpid()) + ".png");
    if (o.raw) {
        data = readAll(o.image);
    } else {
        std::string magick = findMagick();
        if (magick.empty()) {
            error("ImageMagick is needed to resize the image (pkg install imagemagick)");
            hint("or set thumb.raw 1 to upload the file as it is");
            return 1;
        }
        std::string err;
        int rc = run(buildArgs(magick, o, o.image, tmp.string()), err);
        if (rc != 0 || !fs::exists(tmp)) {
            fatal("ImageMagick failed: " + trimStr(err).substr(0, 300));
            return 1;
        }
        data = readAll(tmp);
    }
    std::error_code ec;
    fs::remove(tmp, ec);
    if (data.empty()) { error("the image is empty"); return 1; }
    if (data.size() > 8u * 1024 * 1024) { error("the image is over 8 MB, make it smaller (thumb.size)"); return 1; }
    int iw = 0, ih = 0;
    pngSize(data, iw, ih);

    if (!o.out.empty() || o.dry) {
        fs::path keep = o.out.empty() ? fs::path("thumb-preview.png") : fs::path(o.out);
        std::ofstream(keep, std::ios::binary).write(data.data(), (std::streamsize)data.size());
        info("saved " + keep.string());
    }
    if (o.dry) {
        say("dry run: " + (iw ? std::to_string(iw) + "x" + std::to_string(ih) + ", " : std::string()) + std::to_string(data.size() / 1024) + " KB, nothing uploaded");
        return 0;
    }
    if (iw && std::abs((double)iw / ih - 5.0 / 7.0) > 0.01)
        warning("the image is not 5:7, Castle will crop or pad it in the feed");

    // ---- find the card and keep its scene ----
    json d = api("query($d: ID!) { deck(deckId: $d) { deckId title caption visibility initialCard { cardId }"
                 " cards { cardId title sceneDataUrl } } }", {{"d", deckId}})["data"]["deck"];
    if (!d.is_object()) { fatal("deck '" + deckId + "' not found"); return 128; }
    std::string cardId = o.card.empty() ? str(d["initialCard"], "cardId") : resolveRef('c', o.card);
    json card;
    for (auto& c : d["cards"]) if (str(c, "cardId") == cardId) card = c;
    if (!card.is_object()) { fatal("card '" + cardId + "' is not in this deck"); return 128; }

    std::string scene = httpGet(str(card, "sceneDataUrl"));
    if (scene.empty()) { fatal("couldn't download the card's scene; nothing was changed"); return 1; }
    bool emptyScene = scene.size() < 40 && scene.find("\"empty\"") != std::string::npos;

    // ---- upload the image, then save card + scene + image together ----
    json up = api("mutation($d: String!) { uploadBase64(data: $d) { fileId width height } }", {{"d", base64(data)}})["data"]["uploadBase64"];
    std::string fileId = str(up, "fileId");
    if (fileId.empty()) { fatal("the image upload was refused"); return 1; }

    DeckMeta dm = deckMetaOf(d);
    SaveSchema sch = discoverSaveSchema();
    json deckIn = {{"deckId", dm.id}, {"title", dm.title}, {"visibility", dm.vis}};
    if (!dm.caption.empty()) deckIn["caption"] = dm.caption;
    if (!sch.initialField.empty() && !dm.initial.empty()) deckIn[sch.initialField] = dm.initial;
    json cardIn = {{"cardId", cardId}, {"title", str(card, "title")}, {"blocks", json::array()}, {"backgroundImageFileId", fileId}};
    if (!emptyScene) {
        UploadCfg cfg = fetchUploadCfg(cardId);
        s3Post(cfg.url, cfg.fields, scene);
        cardIn[sch.uploadField] = cfg.id;
    }
    json r = api("mutation($deck: DeckInput!, $card: CardInput!) { updateCardAndDeckV2(deck: $deck, card: $card) { deck { deckId } } }",
                 {{"deck", deckIn}, {"card", cardIn}})["data"]["updateCardAndDeckV2"];
    if (r.is_null()) { fatal("no confirmation from server"); return 1; }

    // ---- check ----
    json v = api("query($d: ID!) { deck(deckId: $d) { cards { cardId sceneDataUrl backgroundImage { fileId width height url } } } }",
                 {{"d", deckId}})["data"]["deck"];
    for (auto& c : v["cards"]) {
        if (str(c, "cardId") != cardId) continue;
        json bi = c["backgroundImage"];
        std::string after = httpGet(str(c, "sceneDataUrl"));
        if (!emptyScene && after.size() != scene.size())
            warning("the scene changed size (" + std::to_string(scene.size()) + " -> " + std::to_string(after.size()) +
                    " bytes), check the deck");
        say("deck.thumbnail=" + str(bi, "width") + "x" + str(bi, "height") + " (file " + str(bi, "fileId") + ")");
        return str(bi, "fileId") == fileId ? 0 : 1;
    }
    warning("saved, but couldn't read the card back to check it");
    return 0;
}

}  // namespace hal
