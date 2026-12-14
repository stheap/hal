/**
 * @file core/rules.cpp
 * @brief Turns blueprint rules into readable lines.
 *
 * Used by `hal grep` and `hal fp -why`.
 */
#include "common.hpp"
#include "core/rules.hpp"

namespace hal {

// an action, trigger or condition is an object with a name and params
static bool isNode(const json& v) { return v.is_object() && v.contains("name") && v["name"].is_string() && v.contains("behaviorId"); }

static std::string scalar(const json& v, const std::map<std::string, std::string>& vars);

// {expressionType, params} as ordinary maths: (speed * 2), rad(speed)
static std::string expression(const json& v, const std::map<std::string, std::string>& vars) {
    std::string op = v["expressionType"].is_string() ? v["expressionType"].get<std::string>() : "?";
    json p = v.contains("params") && v["params"].is_object() ? v["params"] : json::object();
    if (op == "number" && p.contains("value")) return scalar(p["value"], vars);
    if (op == "variable" && p.contains("variableId")) return scalar(p["variableId"], vars);
    if (p.size() == 2 && p.contains("lhs") && p.contains("rhs"))
        return "(" + scalar(p["lhs"], vars) + " " + op + " " + scalar(p["rhs"], vars) + ")";
    std::string args;
    for (auto it = p.begin(); it != p.end(); ++it)
        args += (args.empty() ? "" : ", ") + (p.size() == 1 ? std::string() : it.key() + "=") + scalar(it.value(), vars);
    return op + "(" + args + ")";
}

static std::string scalar(const json& v, const std::map<std::string, std::string>& vars) {
    if (v.is_number()) { char b[32]; snprintf(b, sizeof b, "%.4g", v.get<double>()); return b; }
    if (v.is_string()) {
        std::string s = v.get<std::string>();
        auto it = vars.find(s);
        if (it != vars.end()) return it->second;
        if (s.size() == 36 && s[8] == '-' && s[13] == '-' && s[18] == '-' && s[23] == '-') return "<id>";
        return s;
    }
    if (v.is_object()) {
        if (v.contains("id") && v.contains("scope")) return scalar(v["id"], vars);  // a variable reference
        if (v.contains("expressionType")) return expression(v, vars);
        std::string out;
        for (auto it = v.begin(); it != v.end(); ++it) out += (out.empty() ? "" : " ") + it.key() + "=" + scalar(it.value(), vars);
        return "{" + out + "}";
    }
    if (v.is_array()) {
        std::string out;
        for (auto& x : v) out += (out.empty() ? "" : ", ") + scalar(x, vars);
        return "[" + out + "]";
    }
    return v.dump();
}

// "lead name k=v ..." then each nested action indented under it; what comes next stays at the same depth
static void node(const json& n, const std::string& lead, int depth, const std::map<std::string, std::string>& vars,
                 std::vector<std::string>& out) {
    if (depth > 60) return;
    std::string line = std::string(depth * 2, ' ') + lead + (isNode(n) ? n["name"].get<std::string>() : scalar(n, vars));
    json params = n.is_object() && n.contains("params") && n["params"].is_object() ? n["params"] : json::object();
    std::vector<std::string> nested;
    for (auto it = params.begin(); it != params.end(); ++it) {
        if (isNode(it.value())) nested.push_back(it.key());
        else line += " " + it.key() + "=" + scalar(it.value(), vars);
    }
    out.push_back(line);
    for (const char* k : {"condition", "then", "else", "body"})
        if (std::find(nested.begin(), nested.end(), k) != nested.end())
            node(params[k], std::string(k) == "body" ? "" : std::string(k) + ": ", depth + 1, vars, out);
    for (auto& k : nested)
        if (k != "condition" && k != "then" && k != "else" && k != "body" && k != "nextResponse")
            node(params[k], k + ": ", depth + 1, vars, out);
    if (params.contains("nextResponse") && isNode(params["nextResponse"])) node(params["nextResponse"], "", depth, vars, out);
}

std::vector<std::string> ruleLines(const json& rule, const std::map<std::string, std::string>& varNames) {
    std::vector<std::string> out;
    if (!rule.is_object()) return out;
    if (rule.contains("trigger")) node(rule["trigger"], "when ", 0, varNames, out);
    if (rule.contains("response")) node(rule["response"], "", 1, varNames, out);
    return out;
}

}  // namespace hal
