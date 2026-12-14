/**
 * @file net/api.cpp
 * @brief GraphQL requests to Castle.
 */
#include "common.hpp"
#include "core/config.hpp"
#include "net/api.hpp"
#include "net/http.hpp"

namespace hal {

static const char* API_HOST = "https://api.castle.xyz/graphql";
thread_local bool g_keepErrors = false;

json api(const std::string& query, json vars) {
    CURL* curl = curl_easy_init();
    if (!curl) throw std::runtime_error("curl init failed");

    curl_slist* h = nullptr;
    h = curl_slist_append(h, "X-OS: cli");
    h = curl_slist_append(h, "X-CLI-API-Version: 4");
    h = curl_slist_append(h, "X-Scene-Creator-Version: latest");
    h = curl_slist_append(h, "Accept: application/json");
    h = curl_slist_append(h, "Content-Type: application/json");
    std::string tok = getToken();
    if (!tok.empty()) h = curl_slist_append(h, ("X-Auth-Token: " + tok).c_str());

    std::string body = json{{"query", query}, {"variables", vars}}.dump();
    std::string out;
    curl_easy_setopt(curl, CURLOPT_URL, API_HOST);
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, h);
    curl_easy_setopt(curl, CURLOPT_POSTFIELDS, body.c_str());
    curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE, (long)body.size());
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, writeCb);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &out);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 30L);

    CURLcode rc = curl_easy_perform(curl);
    curl_slist_free_all(h);
    curl_easy_cleanup(curl);
    if (rc != CURLE_OK) throw std::runtime_error(curl_easy_strerror(rc));

    json j = json::parse(out);  // throws on bad JSON
    if (g_keepErrors) return j;
    if (j.contains("error") && j["error"].contains("message"))
        throw std::runtime_error(j["error"]["message"].get<std::string>());
    if (j.contains("errors") && j["errors"].is_array() && !j["errors"].empty())
        throw std::runtime_error(j["errors"][0].value("message", "API error"));
    return j;
}

// ---- GraphQL helpers (errors returned instead of thrown) ----
json apiSoft(const std::string& q, json vars) {
    g_keepErrors = true;
    json j;
    try { j = api(q, vars); } catch (...) { g_keepErrors = false; throw; }
    g_keepErrors = false;
    return j;
}

bool hasErrors(const json& j) {
    return j.contains("error") ||
           (j.contains("errors") && j["errors"].is_array() && !j["errors"].empty());
}

std::string firstError(const json& j) {
    if (j.contains("error") && j["error"].is_object()) return j["error"].value("message", "API error");
    if (j.contains("errors") && j["errors"].is_array() && !j["errors"].empty())
        return j["errors"][0].value("message", "API error");
    return "API error";
}

}  // namespace hal
