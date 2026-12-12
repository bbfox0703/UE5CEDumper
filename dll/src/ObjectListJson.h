#pragma once

// ============================================================
// ObjectListJson — a list of UObjects as find_objects_with_outer sends it.
//
// Kept out of Fern.cpp so a test target can pin the keys the UI parses, and out
// of Aura.h so Aura's includers do not all compile the JSON library.
// ============================================================

#include <json.hpp>

#include "Aura.h"
#include "Renge.h"   // AddrToStr

namespace Aura {

// [LW-OWNED-OBJECTS] The reply's keys are a contract with the UI's OwnedObjectsResult parser.
inline nlohmann::json ObjectsWithOuterToJson(const SearchResultSet& rset) {
    nlohmann::json objects = nlohmann::json::array();
    for (const auto& sr : rset.results) {
        nlohmann::json o;
        o["addr"]       = Renge::AddrToStr(sr.addr);
        o["index"]      = sr.index;
        o["name"]       = sr.name;
        o["class"]      = sr.className;
        o["class_addr"] = sr.classAddr ? Renge::AddrToStr(sr.classAddr) : "";
        objects.push_back(std::move(o));
    }
    nlohmann::json data;
    data["total"]     = static_cast<int>(rset.results.size());
    data["scanned"]   = rset.scanned;
    data["truncated"] = rset.truncated;
    data["aborted"]   = rset.aborted;
    data["objects"]   = std::move(objects);
    return data;
}

// [LW-OWNED-OBJECTS] find_objects_with_outer's request: the owner's address under "addr" (null refused) and an
// optional row cap, clamped to the payload bound find_instances keeps.
inline bool ParseObjectsWithOuterRequest(const nlohmann::json& req, uintptr_t& outer, int& limit) {
    outer = 0;
    const auto addr = req.find("addr");
    if (addr == req.end() || !addr->is_string()) return false;
    if (!Renge::TryStrToAddr(addr->get<std::string>(), outer) || !outer) return false;
    // A cap that is not a whole number is ignored rather than refused: the list is still worth sending.
    long long want = 1000;
    const auto lim = req.find("limit");
    if (lim != req.end() && lim->is_number_integer()) want = lim->get<long long>();
    if (want < 1) want = 1;
    if (want > 50000) want = 50000;
    limit = static_cast<int>(want);
    return true;
}

}  // namespace Aura
