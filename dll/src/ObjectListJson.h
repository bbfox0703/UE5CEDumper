#pragma once

// ============================================================
// ObjectListJson — a list of UObjects as find_objects_with_outer sends it.
//
// Kept out of Fern.cpp so a test target can pin the keys the UI parses, and out
// of Aura.h so Aura's includers do not all compile the JSON library.
// ============================================================

#include <json.hpp>

#include "Aura.h"

namespace Aura {

// [LW-OWNED-OBJECTS] The reply's keys are a contract with the UI's OwnedObjectsResult parser.
inline nlohmann::json ObjectsWithOuterToJson(const SearchResultSet& /*rset*/) {
    return nlohmann::json::object();
}

}  // namespace Aura
