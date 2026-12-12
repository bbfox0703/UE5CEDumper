#pragma once

// ============================================================
// GraphPathJson — one Locate-in-GWorld path step as the pipe sends it.
//
// Kept apart from GraphPath.h so the pure BFS core stays free of the JSON
// library that every includer of Aura.h would otherwise compile, and kept out
// of Fern.cpp so a test target can pin the keys the UI parses.
// ============================================================

#include <json.hpp>

#include "GraphPath.h"
#include "Renge.h"   // AddrToStr

namespace Aura {

// The step's keys are a contract with the UI's GWorldPathStep parser. Optional
// keys are omitted at their default so an older UI reads the same values it
// always did.
inline nlohmann::json GraphPathStepToJson(const GraphPathStep& s) {
    nlohmann::json sj;
    sj["from"]          = Renge::AddrToStr(s.fromObj);
    sj["to"]            = Renge::AddrToStr(s.toObj);
    sj["field_offset"]  = s.fieldOffset;
    sj["field_name"]    = s.fieldName;
    sj["field_type"]    = s.fieldType;
    if (!s.innerType.empty()) sj["inner_type"] = s.innerType;
    sj["element_index"] = s.elementIndex;
    if (s.elemStride > 0)      sj["elem_stride"]       = s.elemStride;
    if (s.elemValueOffset > 0) sj["elem_value_offset"] = s.elemValueOffset;
    if (s.viaHandle)           sj["via_handle"]        = true;
    sj["to_name"]       = s.toName;
    sj["to_class"]      = s.toClassName;
    return sj;
}

// [LOCATE-PREFER-RAW-PATH] The result's raw-pass keys, added to a find_path reply. Absent when the raw pass did not
// run, so a reply for a raw shortest path reads as an older DLL's.
inline void GraphPathPreferenceToJson(const GraphPathResult& r, nlohmann::json& data) {
    if (r.rawPass.empty()) return;
    data["raw_pass"] = r.rawPass;
    if (r.skippedHandleHops > 0) data["skipped_handle_hops"] = r.skippedHandleHops;
}

} // namespace Aura
