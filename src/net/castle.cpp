/**
 * @file net/castle.cpp
 * @brief Castle operations: decks, cards, variables and scene uploads.
 */
#include "common.hpp"
#include "core/util.hpp"
#include "net/api.hpp"
#include "net/castle.hpp"
#include "net/http.hpp"

namespace hal {

static const std::string TFRAG = "kind name ofType{kind name ofType{kind name ofType{kind name}}}";

std::string typeStr(const json& t) {
    if (t.is_null()) return "";
    std::string k = t.value("kind", "");
    if (k == "NON_NULL") return typeStr(t["ofType"]) + "!";
    if (k == "LIST") return "[" + typeStr(t["ofType"]) + "]";
    return (t.contains("name") && t["name"].is_string()) ? t["name"].get<std::string>() : "?";
}

json updateDeckInfo(const std::string& deckId, const std::string& title,
                           const std::string& vis, const std::string& caption, bool sendCaption) {
    json deck = {{"deckId", deckId}, {"title", title}, {"visibility", vis}};
    if (sendCaption) deck["caption"] = caption;
    json r = api("mutation UpdateDeck($deck: DeckInput!) { updateDeckV2(deck: $deck)"
                 " { deckId title visibility caption } }", {{"deck", deck}});
    return r["data"]["updateDeckV2"];
}

// deck + every card's scene URL. initialCard is optional - retry without it if the schema says no.
json fetchDeckForInit(const std::string& deckId) {
    std::string last = "deck query failed";
    for (const char* extra : {" initialCard { cardId }", ""}) {
        json j = apiSoft(std::string("query($deckId: ID!) { deck(deckId: $deckId) { deckId title caption visibility") +
                         extra + " cards { cardId title sceneDataUrl } } }", {{"deckId", deckId}});
        if (!hasErrors(j)) return j["data"]["deck"];
        last = firstError(j);
    }
    throw std::runtime_error(last);
}

static const json& namedType(const json& t) {
    const json* p = &t;
    while (p->is_object() && p->contains("ofType") && !(*p)["ofType"].is_null()) p = &(*p)["ofType"];
    return *p;
}

static std::map<std::string, std::string> inputFieldsOf(const std::string& typeName) {
    json r = api("query($n: String!) { __type(name: $n) { inputFields { name type { " + TFRAG + " } } } }",
                 {{"n", typeName}});
    std::map<std::string, std::string> m;
    auto& t = r["data"]["__type"];
    if (t.is_object() && t["inputFields"].is_array())
        for (auto& f : t["inputFields"]) m[f["name"].get<std::string>()] = typeStr(f["type"]);
    return m;
}

SaveSchema discoverSaveSchema() {
    // Castle disabled GraphQL introspection, so these are fixed (names from Castle's own app).
    // The initial card is set by deck creation / updateInitialCard, not by DeckInput, so initialField stays empty.
    SaveSchema s;
    s.uploadField = "uploadId";
    return s;
}

VarSchema discoverVarSchema() {
    // Deck.variables is a plain JSON field (the app reads it with no sub-selection); DeckInput.variables takes it back.
    VarSchema s;
    s.readName = "variables";
    s.readSel = "variables";
    s.inputField = "variables";
    return s;
}

// reads the deck's variables from Castle; false when this schema has no such field
bool fetchRemoteVars(const std::string& deckId, const VarSchema& s, json& out) {
    if (s.readSel.empty()) return false;
    json j = apiSoft("query($deckId: ID!) { deck(deckId: $deckId) { " + s.readSel + " } }", {{"deckId", deckId}});
    if (hasErrors(j)) return false;
    json d = j["data"]["deck"];
    if (!d.is_object()) return false;
    json v = d.contains(s.readName) ? d[s.readName] : json();
    if (v.is_string()) { try { v = json::parse(v.get<std::string>()); } catch (...) {} }
    if (v.is_null()) v = json::array();
    if (!v.is_array()) return false;
    out = v;
    return true;
}

// writes the whole variable list back through updateDeckV2
bool pushDeckVars(const std::string& deckId, const std::string& title, const std::string& vis,
                         const std::string& cap, const json& vars, std::string& why) {
    VarSchema s = discoverVarSchema();
    if (s.inputField.empty()) { why = "Castle's DeckInput has no variables field (run: schema DeckInput)"; return false; }
    json arr = json::array();
    for (auto& v : vars) {
        if (!v.is_object() || s.inputKeys.empty()) { arr.push_back(v); continue; }
        json o = json::object();
        for (auto it = v.begin(); it != v.end(); ++it)
            if (std::find(s.inputKeys.begin(), s.inputKeys.end(), it.key()) != s.inputKeys.end()) o[it.key()] = it.value();
        arr.push_back(o);
    }
    json deckIn = {{"deckId", deckId}, {"title", title}, {"visibility", vis}};
    if (!cap.empty()) deckIn["caption"] = cap;
    deckIn[s.inputField] = s.inputIsString ? json(arr.dump()) : arr;
    const char* VQ = "mutation($deck: DeckInput!) { updateDeckV2(deck: $deck) { deckId } }";
    json j = apiSoft(VQ, {{"deck", deckIn}});
    if (hasErrors(j) && !s.inputIsString) {  // the list was refused: Castle may want the list as a JSON string
        deckIn[s.inputField] = arr.dump();
        json j2 = apiSoft(VQ, {{"deck", deckIn}});
        if (!hasErrors(j2)) j = j2;
    }
    if (hasErrors(j)) { why = firstError(j); return false; }
    if (!j["data"]["updateDeckV2"].is_object()) { why = "no confirmation from server"; return false; }
    return true;
}

void collectFields(const json& v, PostFields& out) {
    json o = v;
    if (o.is_string()) {
        try { o = json::parse(o.get<std::string>()); } catch (...) { return; }
    }
    if (o.is_object()) {
        for (auto it = o.begin(); it != o.end(); ++it)
            out.push_back({it.key(), it.value().is_string() ? it.value().get<std::string>() : it.value().dump()});
    } else if (o.is_array()) {
        for (auto& e : o) {
            if (!e.is_object()) continue;
            std::string k = e.contains("name") ? str(e, "name") : str(e, "key");
            if (!k.empty()) out.push_back({k, str(e, "value")});
        }
    }
}

static UploadCfg parseUploadCfg(json c) {
    if (c.is_array() && !c.empty()) c = c[0];
    if (!c.is_object()) throw std::runtime_error("unexpected upload config: " + c.dump().substr(0, 300));
    UploadCfg cfg;
    for (auto it = c.begin(); it != c.end(); ++it) {
        std::string lk = lowerStr(it.key());
        const json& x = it.value();
        if (x.is_string()) {
            std::string sv = x.get<std::string>();
            if (sv.rfind("http", 0) == 0) { if (cfg.url.empty() || lk.find("url") != std::string::npos) cfg.url = sv; }
            else if (lk.size() >= 2 && lk.compare(lk.size() - 2, 2, "id") == 0) cfg.id = sv;
            else collectFields(x, cfg.fields);
        } else if (x.is_object() || x.is_array()) {
            collectFields(x, cfg.fields);
        }
    }
    if (cfg.id.empty() || cfg.url.empty())
        throw std::runtime_error("couldn't read the upload config: " + c.dump().substr(0, 300));
    return cfg;
}

// one scene upload slot for one card (createSceneDataUploadConfig takes cardIds)
UploadCfg fetchUploadCfg(const std::string& cardId) {
    json r = api("mutation($cardIds: [ID!]!) { createSceneDataUploadConfig(cardIds: $cardIds) { cardId uploadId postUrl postFields } }",
                 {{"cardIds", json::array({cardId})}})["data"]["createSceneDataUploadConfig"];
    if (r.is_array()) {
        json hit;
        for (auto& x : r) if (str(x, "cardId") == cardId) hit = x;
        if (hit.is_null() && !r.empty()) hit = r[0];
        r = hit;
    }
    if (!r.is_object()) throw std::runtime_error("no upload config came back for card " + cardId);
    UploadCfg cfg;
    cfg.id = str(r, "uploadId");
    cfg.url = str(r, "postUrl");
    if (r.contains("postFields")) collectFields(r["postFields"], cfg.fields);
    if (cfg.id.empty() || cfg.url.empty())
        throw std::runtime_error("couldn't read the upload config: " + r.dump().substr(0, 300));
    return cfg;
}

DeckMeta deckMetaOf(const json& d) {
    DeckMeta m;
    m.id = str(d, "deckId");
    m.title = str(d, "title");
    m.caption = str(d, "caption");
    m.vis = lowerStr(str(d, "visibility"));
    if (m.vis.empty()) m.vis = "private";
    if (d.contains("initialCard") && d["initialCard"].is_object()) m.initial = str(d["initialCard"], "cardId");
    return m;
}

// create or update one card on Castle. scene = compact scene JSON ("" = none, e.g. a brand-new blank card)
void pushCardToCastle(const DeckMeta& dm, const std::string& cardId, const std::string& cardTitle,
                             const std::string& scene, bool blank) {
    SaveSchema sch;
    try { sch = discoverSaveSchema(); }
    catch (...) { if (!scene.empty()) throw; }

    json deckIn = {{"deckId", dm.id}, {"title", dm.title}, {"visibility", dm.vis}};
    if (!dm.caption.empty()) deckIn["caption"] = dm.caption;
    if (!sch.initialField.empty() && !dm.initial.empty()) deckIn[sch.initialField] = dm.initial;
    json cardIn = {{"cardId", cardId}, {"title", cardTitle}, {"blocks", json::array()}};  // blocks is required

    if (!scene.empty()) {
        UploadCfg cfg = fetchUploadCfg(cardId);
        s3Post(cfg.url, cfg.fields, scene);
        cardIn[sch.uploadField] = cfg.id;
    }
    (void)blank;

    json r = api("mutation($deck: DeckInput!, $card: CardInput!) { updateCardAndDeckV2(deck: $deck, card: $card)"
                 " { deck { deckId title visibility caption } } }",
                 {{"deck", deckIn}, {"card", cardIn}})["data"]["updateCardAndDeckV2"];
    if (r.is_null()) throw std::runtime_error("no confirmation from server");
}

// ---- deleting cards ----
// deleteCard(cardId) - name taken from Castle's own app (introspection is disabled)
void deleteCardRemote(const std::string& cardId, const std::string& deckId) {
    (void)deckId;
    json r = api("mutation DeleteCard($cardId: ID!) { deleteCard(cardId: $cardId) }", {{"cardId", cardId}})["data"]["deleteCard"];
    if (r.is_null() || (r.is_boolean() && !r.get<bool>())) throw std::runtime_error("deleteCard was refused by the server");
}

}  // namespace hal
