#pragma once
#include "common.hpp"
#include "net/http.hpp"

namespace hal {

/// Field names used when saving a card.
struct SaveSchema { std::string uploadField, initialField; };

// Variables belong to the deck (not to any card's scene.json). The exact field names aren't documented,
// so ask the server what Deck / DeckInput call them, like the scene upload does.
struct VarSchema {
    std::string readName, readSel;       // Deck.variables  (+ the sub-selection, if it's an object list)
    std::string inputField;              // DeckInput.<variables field>
    std::vector<std::string> inputKeys;  // allowed keys per variable when the input is an object list
    bool inputIsString = false;          // the input wants a JSON string instead of a JSON list
};

/// Where and how to upload one scene.
struct UploadCfg { std::string id, url; PostFields fields; };

/// The deck details sent along with every card save.
struct DeckMeta { std::string id, title, caption, vis, initial; };

/// A GraphQL type as text, e.g. [ID!]!.
std::string typeStr(const json& t);
/// Saves title, visibility and (if asked) caption.
json updateDeckInfo(const std::string& deckId, const std::string& title,
                           const std::string& vis, const std::string& caption, bool sendCaption);
/// A deck with every card's title and scene URL.
json fetchDeckForInit(const std::string& deckId);
/// Fixed values: Castle has introspection disabled.
SaveSchema discoverSaveSchema();
/// Fixed values, as above.
VarSchema discoverVarSchema();
/// Reads the deck variables into `out`; false on failure.
bool fetchRemoteVars(const std::string& deckId, const VarSchema& s, json& out);
/// Writes the deck variables; `why` says what went wrong.
bool pushDeckVars(const std::string& deckId, const std::string& title, const std::string& vis,
                         const std::string& cap, const json& vars, std::string& why);
/// Flattens upload form fields, whatever shape they arrive in.
void collectFields(const json& v, PostFields& out);
/// Asks Castle for an upload slot for one card.
UploadCfg fetchUploadCfg(const std::string& cardId);
/// Picks DeckMeta out of a deck reply.
DeckMeta deckMetaOf(const json& d);
/// Creates or updates one card. An empty scene saves no scene data.
void pushCardToCastle(const DeckMeta& dm, const std::string& cardId, const std::string& cardTitle,
                             const std::string& scene, bool blank);
/// Deletes a card on Castle. Throws if refused.
void deleteCardRemote(const std::string& cardId, const std::string& deckId);

}  // namespace hal
