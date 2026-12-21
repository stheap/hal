#pragma once
#include "common.hpp"

namespace hal {

using PostFields = std::vector<std::pair<std::string, std::string>>;

/// curl write callback that appends to a std::string.
size_t writeCb(char* p, size_t s, size_t n, void* u);
/// Downloads a URL, reusing this thread's connection and trying up to 3 times.
std::string httpGet(const std::string& url);
/// Uploads data with a form POST, using the fields Castle handed out.
void s3Post(const std::string& url, const PostFields& fields, const std::string& data);
/// Follows redirects and returns the final URL (for share links).
std::string resolveUrl(const std::string& url);

}  // namespace hal
