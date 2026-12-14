#pragma once
#include "common.hpp"

namespace hal {

using PostFields = std::vector<std::pair<std::string, std::string>>;

size_t writeCb(char* p, size_t s, size_t n, void* u);
std::string httpGet(const std::string& url);
void s3Post(const std::string& url, const PostFields& fields, const std::string& data);
std::string resolveUrl(const std::string& url);

}  // namespace hal
