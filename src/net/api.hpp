#pragma once
#include "common.hpp"

namespace hal {

/// When set, api() returns error replies instead of throwing.
extern thread_local bool g_keepErrors;

/// Sends one GraphQL request to Castle with the saved token.
/// Throws on network errors and on errors in the reply.
json api(const std::string& query, json vars = json::object());
/// Like api(), but errors come back in the reply.
/// GraphQL multipart upload (graphql-multipart-request-spec): `var` is a $var of type Upload!
json apiUploadFile(const std::string& query, const std::string& var, const fs::path& file, const std::string& mime);

json apiSoft(const std::string& q, json vars = json::object());
/// Whether a reply carries an error.
bool hasErrors(const json& j);
/// The message of the first error.
std::string firstError(const json& j);

}  // namespace hal
