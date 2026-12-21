/**
 * @file net/http.cpp
 * @brief Plain HTTP: downloads, S3 uploads and redirects.
 */
#include "common.hpp"
#include "net/http.hpp"

namespace hal {

size_t writeCb(char* p, size_t s, size_t n, void* u) {
    static_cast<std::string*>(u)->append(p, s * n);
    return s * n;
}

// one handle per thread, so the next request to the same host reuses the open connection
static CURL* reuseHandle() {
    struct Handle {
        CURL* c = curl_easy_init();
        ~Handle() { if (c) curl_easy_cleanup(c); }
    };
    static thread_local Handle handle;
    if (!handle.c) throw std::runtime_error("curl init failed");
    curl_easy_reset(handle.c);  // keeps connections
    curl_easy_setopt(handle.c, CURLOPT_NOSIGNAL, 1L);  // safe with threads
    curl_easy_setopt(handle.c, CURLOPT_TCP_KEEPALIVE, 1L);
    curl_easy_setopt(handle.c, CURLOPT_CONNECTTIMEOUT, 15L);
    return handle.c;
}

std::string httpGet(const std::string& url) {
    CURL* curl = reuseHandle();
    for (int tries = 1;; tries++) {
        std::string out;
        if (tries > 1) curl = reuseHandle();
        curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
        curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
        curl_easy_setopt(curl, CURLOPT_ACCEPT_ENCODING, "");  // let curl handle gzip
        curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, writeCb);
        curl_easy_setopt(curl, CURLOPT_WRITEDATA, &out);
        curl_easy_setopt(curl, CURLOPT_TIMEOUT, 60L);
        CURLcode rc = curl_easy_perform(curl);
        long code = 0;
        curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &code);
        if (rc == CURLE_OK && code >= 200 && code < 300) return out;
        if (tries < 3 && (rc != CURLE_OK || code == 429 || code >= 500)) {  // busy or flaky: wait and retry
            std::this_thread::sleep_for(std::chrono::seconds(tries));
            continue;
        }
        if (rc != CURLE_OK) throw std::runtime_error(curl_easy_strerror(rc));
        throw std::runtime_error("download failed (HTTP " + std::to_string(code) + ")");
    }
}

// multipart POST to an S3 pre-signed URL: form fields first, then the file
void s3Post(const std::string& url, const PostFields& fields, const std::string& data) {
    CURL* curl = reuseHandle();
    curl_mime* mime = curl_mime_init(curl);
    for (auto& f : fields) {
        curl_mimepart* p = curl_mime_addpart(mime);
        curl_mime_name(p, f.first.c_str());
        curl_mime_data(p, f.second.c_str(), CURL_ZERO_TERMINATED);
    }
    bool hasCT = false; for (auto& f : fields) { std::string k = f.first; for (auto& ch : k) if (ch >= 65 && ch <= 90) ch += 32; if (k == "content-type") hasCT = true; } if (!hasCT) { curl_mimepart* ct = curl_mime_addpart(mime); curl_mime_name(ct, "Content-Type"); curl_mime_data(ct, "application/json", CURL_ZERO_TERMINATED); }
    curl_mimepart* fp = curl_mime_addpart(mime);
    curl_mime_name(fp, "file");
    curl_mime_filename(fp, "scene.json");
    curl_mime_type(fp, "application/json");
    curl_mime_data(fp, data.data(), data.size());

    std::string out;
    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_MIMEPOST, mime);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, writeCb);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &out);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 120L);
    CURLcode rc = curl_easy_perform(curl);
    long code = 0;
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &code);
    curl_easy_setopt(curl, CURLOPT_MIMEPOST, nullptr);  // the handle lives on, the mime does not
    curl_mime_free(mime);
    if (rc != CURLE_OK) throw std::runtime_error(curl_easy_strerror(rc));
    if (code < 200 || code >= 300)
        throw std::runtime_error("upload failed (HTTP " + std::to_string(code) + "): " + out.substr(0, 300));
}

// follows redirects (s.castle.xyz/<short> -> castle.xyz/d/<id>?...) and returns the final URL
std::string resolveUrl(const std::string& url) {
    CURL* curl = reuseHandle();
    std::string sink;
    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(curl, CURLOPT_ACCEPT_ENCODING, "");
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, writeCb);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &sink);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 30L);
    CURLcode rc = curl_easy_perform(curl);
    char* eff = nullptr;
    curl_easy_getinfo(curl, CURLINFO_EFFECTIVE_URL, &eff);
    std::string out = eff ? eff : "";
    if (rc != CURLE_OK) throw std::runtime_error(curl_easy_strerror(rc));
    return out;
}

}  // namespace hal
