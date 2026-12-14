#pragma once
#include "common.hpp"
#include "net/http.hpp"

namespace hal {

struct SaveSchema { std::string uploadField, initialField; };

// Variables belong to the deck (not to any card's scene.json). The exact field names aren't documented,
// so ask the server what Deck / DeckInput call them, like the scene upload does.
struct VarSchema {
    std::string readName, readSel;       // Deck.variables  (+ the sub-selection, if it's an object list)
    std::string inputField;              // DeckInput.<variables field>
    std::vector<std::string> inputKeys;  // allowed keys per variable when the input is an object list
    bool inputIsString = false;          // the input wants a JSON string instead of a JSON list
};

struct UploadCfg { std::string id, url; PostFields fields; };

struct DeckMeta { std::string id, title, caption, vis, initial; };

std::string typeStr(const json& t);
json updateDeckInfo(const std::string& deckId, const std::string& title,
                           const std::string& vis, const std::string& caption, bool sendCaption);
json fetchDeckForInit(const std::string& deckId);
SaveSchema discoverSaveSchema();
VarSchema discoverVarSchema();
bool fetchRemoteVars(const std::string& deckId, const VarSchema& s, json& out);
bool pushDeckVars(const std::string& deckId, const std::string& title, const std::string& vis,
                         const std::string& cap, const json& vars, std::string& why);
void collectFields(const json& v, PostFields& out);
UploadCfg fetchUploadCfg(const std::string& cardId);
DeckMeta deckMetaOf(const json& d);
void pushCardToCastle(const DeckMeta& dm, const std::string& cardId, const std::string& cardTitle,
                             const std::string& scene, bool blank);
void deleteCardRemote(const std::string& cardId, const std::string& deckId);

}  // namespace hal
