/**
 * @file cmd/dev.cpp
 * @brief Developer lookups against the Castle API.
 */
#include "common.hpp"
#include "cmd/dev.hpp"
#include "core/ui.hpp"
#include "core/util.hpp"
#include "net/api.hpp"
#include "net/castle.hpp"

namespace hal {

void schemaCmd(const std::string& line) {
    std::istringstream in(line);
    std::string cmd, name;
    in >> cmd >> name;
    const std::string T = "kind name ofType{kind name ofType{kind name ofType{kind name}}}";
    if (name.empty()) {
        json r = api("{ __schema { mutationType { fields { name } } } }");
        for (auto& f : r["data"]["__schema"]["mutationType"]["fields"])
            std::cout << f["name"].get<std::string>() << "\n";
        hint("use 'hal schema <type>', e.g. 'hal schema DeckInput'");
        return;
    }
    json r = api("query($n: String!) { __type(name: $n) { kind inputFields { name type { " + T +
                 " } } fields { name args { name type { " + T + " } } } enumValues { name } } }",
                 {{"n", name}});
    auto& t = r["data"]["__type"];
    if (t.is_null()) { fatal("no such type: " + name); return; }
    if (t["inputFields"].is_array())
        for (auto& f : t["inputFields"])
            std::cout << f["name"].get<std::string>() << ": " << typeStr(f["type"]) << "\n";
    if (t["fields"].is_array())
        for (auto& f : t["fields"]) {
            std::cout << f["name"].get<std::string>();
            if (f["args"].is_array() && !f["args"].empty()) {
                std::cout << "(";
                bool first = true;
                for (auto& a : f["args"]) {
                    std::cout << (first ? "" : ", ") << a["name"].get<std::string>() << ": " << typeStr(a["type"]);
                    first = false;
                }
                std::cout << ")";
            }
            std::cout << "\n";
        }
    if (t["enumValues"].is_array())
        for (auto& e : t["enumValues"]) std::cout << e["name"].get<std::string>() << "\n";
}

void gqlCmd(const std::string& line) {
    size_t cut = line.find(' ');
    std::string q = cut == std::string::npos ? "" : line.substr(cut + 1);
    if (q.find_first_not_of(" \t") == std::string::npos) {
        usage("dbg invokeq \"<read-only query>\"");
        return;
    }
    if (lowerStr(q).find("mutation") != std::string::npos) {
        fatal("invokeq is read-only: mutations are blocked");
        return;
    }
    json r;
    {
        r = api(q);
    }
    std::cout << r.dump(2) << "\n";
}

void cauldronCmd(const std::string& line) {
    std::istringstream in(line);
    std::string cmd, sub;
    in >> cmd >> sub;
    sub = lowerStr(sub);
    struct Keep { Keep() { g_keepErrors = true; } ~Keep() { g_keepErrors = false; } } keep;

    if (sub == "kits") {
        json r = api("query CloudDeckKitOptions { cloudDeckKitOptions { kit name badge description } }");
        std::cout << r.dump(2) << "\n";
    } else if (sub == "muts") {
        const std::string T = "kind name ofType{kind name ofType{kind name ofType{kind name}}}";
        json r = api("{ __schema { mutationType { fields { name args { name type { " + T + " } } } } } }");
        auto& fl = r["data"]["__schema"]["mutationType"]["fields"];
        if (!fl.is_array()) { std::cout << r.dump(2) << "\n"; return; }
        for (auto& f : fl) {
            std::string n = f["name"].get<std::string>(), l = lowerStr(n);
            if (l.find("deck") == std::string::npos && l.find("cauldron") == std::string::npos &&
                l.find("cloud") == std::string::npos && l.find("kit") == std::string::npos) continue;
            std::cout << n << "(";
            bool first = true;
            for (auto& a : f["args"]) {
                std::cout << (first ? "" : ", ") << a["name"].get<std::string>() << ": " << typeStr(a["type"]);
                first = false;
            }
            std::cout << ")\n";
        }
    } else {
        usage("hal cauldron (kits | muts)");
    }
}

}  // namespace hal
