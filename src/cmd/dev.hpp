#pragma once
#include "common.hpp"

namespace hal {

/// hal schema: fields of a GraphQL type.
void schemaCmd(const std::string& line);
/// Read-only GraphQL query (dbg invokeq).
void gqlCmd(const std::string& line);
/// hal cauldron: developer lookups.
void cauldronCmd(const std::string& line);

}  // namespace hal
