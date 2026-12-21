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

// one curl handle per thread: the next request reuses the open TLS connection instead of a new handshake
static CURL* threadCurl() {
    struct Handle {
        CURL* c = curl_easy_init();
        ~Handle() { if (c) curl_easy_cleanup(c); }
    };
    static thread_local Handle handle;
    if (!handle.c) throw std::runtime_error("curl init failed");
    curl_easy_reset(handle.c);  // keeps the connection cache
    curl_easy_setopt(handle.c, CURLOPT_NOSIGNAL, 1L);  // safe with threads
    curl_easy_setopt(handle.c, CURLOPT_TCP_KEEPALIVE, 1L);
    curl_easy_setopt(handle.c, CURLOPT_TCP_KEEPIDLE, 30L);
    curl_easy_setopt(handle.c, CURLOPT_CONNECTTIMEOUT, 15L);
    curl_easy_setopt(handle.c, CURLOPT_ACCEPT_ENCODING, "");  // gzip/br: deck listings are big
    return handle.c;
}

json api(const std::string& query, json vars) {
    CURL* curl = threadCurl();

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
    if (rc != CURLE_OK) throw std::runtime_error(curl_easy_strerror(rc));

    json j = json::parse(out);  // throws on bad JSON
    if (g_keepErrors) return j;
    if (j.contains("error") && j["error"].contains("message"))
        throw std::runtime_error(j["error"]["message"].get<std::string>());
    if (j.contains("errors") && j["errors"].is_array() && !j["errors"].empty())
        throw std::runtime_error(j["errors"][0].value("message", "API error"));
    return j;
}

json apiUploadFile(const std::string& query, const std::string& var, const fs::path& file, const std::string& mime) {
    CURL* curl = curl_easy_init();
    if (!curl) throw std::runtime_error("curl init failed");
    curl_slist* h = nullptr;
    h = curl_slist_append(h, "X-OS: cli");
    h = curl_slist_append(h, "X-CLI-API-Version: 4");
    h = curl_slist_append(h, "X-Scene-Creator-Version: latest");
    h = curl_slist_append(h, "Accept: application/json");
    std::string tok = getToken();
    if (!tok.empty()) h = curl_slist_append(h, ("X-Auth-Token: " + tok).c_str());

    std::string ops = json{{"query", query}, {"variables", {{var, nullptr}}}}.dump();
    std::string map = json{{"0", json::array({"variables." + var})}}.dump();
    curl_mime* mime_ = curl_mime_init(curl);
    curl_mimepart* p = curl_mime_addpart(mime_);
    curl_mime_name(p, "operations");
    curl_mime_data(p, ops.c_str(), CURL_ZERO_TERMINATED);
    p = curl_mime_addpart(mime_);
    curl_mime_name(p, "map");
    curl_mime_data(p, map.c_str(), CURL_ZERO_TERMINATED);
    p = curl_mime_addpart(mime_);
    curl_mime_name(p, "0");
    curl_mime_filedata(p, file.c_str());
    curl_mime_filename(p, file.filename().c_str());
    curl_mime_type(p, mime.c_str());

    std::string out;
    const char* hostEnv = std::getenv("HAL_API_HOST");  // tests only: point the upload at a mock
    curl_easy_setopt(curl, CURLOPT_URL, (hostEnv && *hostEnv) ? hostEnv : API_HOST);
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, h);
    curl_easy_setopt(curl, CURLOPT_MIMEPOST, mime_);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, writeCb);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &out);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 300L);
    CURLcode rc = curl_easy_perform(curl);
    curl_mime_free(mime_);
    curl_slist_free_all(h);
    curl_easy_cleanup(curl);
    if (rc != CURLE_OK) throw std::runtime_error(curl_easy_strerror(rc));
    json j = json::parse(out);
    if (j.contains("error") && j["error"].contains("message")) throw std::runtime_error(j["error"]["message"].get<std::string>());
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
