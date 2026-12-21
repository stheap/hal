/**
 * @file cdn.cpp
 * @brief XLoader's network side: plain HEAD and GET requests against Castle's public CDN.
 */
#include "common.hpp"
#include "core/config.hpp"
#include "core/files.hpp"
#include "core/ui.hpp"
#include "core/util.hpp"
#include "xl/internal.hpp"

namespace hal::xl {

static size_t headerCb(char* p, size_t s, size_t n, void* u) {
    auto* h = static_cast<Head*>(u);
    std::string line(p, s * n);
    if (line.rfind("HTTP/", 0) == 0) { bool net = h->net; *h = Head(); h->net = net; return s * n; }  // a redirect hop: start over
    size_t colon = line.find(':');
    if (colon == std::string::npos) return s * n;
    std::string k = lowerStr(line.substr(0, colon)), v = trimStr(line.substr(colon + 1));
    if (k == "etag") h->etag = v;
    else if (k == "x-amz-version-id") h->vid = v;
    else if (k == "content-length") h->len = std::atoll(v.c_str());
    return s * n;
}

Head headOf(const std::string& url) {
    Head h;
    CURL* c = curl_easy_init();
    if (!c) { h.net = false; return h; }
    curl_easy_setopt(c, CURLOPT_URL, url.c_str());
    curl_easy_setopt(c, CURLOPT_NOBODY, 1L);
    curl_easy_setopt(c, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(c, CURLOPT_USERAGENT, UA);
    curl_easy_setopt(c, CURLOPT_CONNECTTIMEOUT, 6L);
    curl_easy_setopt(c, CURLOPT_TIMEOUT, 15L);
    curl_easy_setopt(c, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(c, CURLOPT_HEADERFUNCTION, headerCb);
    curl_easy_setopt(c, CURLOPT_HEADERDATA, &h);
    CURLcode rc = curl_easy_perform(c);
    long code = 0;
    curl_easy_getinfo(c, CURLINFO_RESPONSE_CODE, &code);
    h.code = code;
    if (rc != CURLE_OK) h.net = false;
    curl_easy_cleanup(c);
    return h;
}

static size_t fileCb(char* p, size_t s, size_t n, void* u) { return std::fwrite(p, s, n, static_cast<FILE*>(u)); }

bool download(const std::string& url, const fs::path& dst, std::string& err) {
    FILE* f = std::fopen(dst.c_str(), "wb");
    if (!f) { err = "cannot write " + dst.string(); return false; }
    CURL* c = curl_easy_init();
    if (!c) { std::fclose(f); err = "curl init failed"; return false; }
    curl_easy_setopt(c, CURLOPT_URL, url.c_str());
    curl_easy_setopt(c, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(c, CURLOPT_USERAGENT, UA);
    curl_easy_setopt(c, CURLOPT_CONNECTTIMEOUT, 8L);
    curl_easy_setopt(c, CURLOPT_TIMEOUT, 600L);
    curl_easy_setopt(c, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(c, CURLOPT_WRITEFUNCTION, fileCb);
    curl_easy_setopt(c, CURLOPT_WRITEDATA, f);
    CURLcode rc = curl_easy_perform(c);
    long code = 0;
    curl_easy_getinfo(c, CURLINFO_RESPONSE_CODE, &code);
    curl_easy_cleanup(c);
    std::fclose(f);
    if (rc != CURLE_OK) { err = curl_easy_strerror(rc); return false; }
    if (code != 200) { err = "HTTP " + std::to_string(code); return false; }
    return true;
}

}  // namespace hal::xl
