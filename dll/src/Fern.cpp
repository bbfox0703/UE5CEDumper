// ============================================================
// Fern — 費倫 (芙莉蓮的弟子 — Frieren's Apprentice)
// PipeServer: Named Pipe JSON IPC implementation
// ============================================================

// BEFORE every include, not just before Sein.h. Fern.h pulls in Routine.h, which
// EXPANDS LOG_WARN / LOG_ERROR in its own inline bodies — so the category is bound
// at that point. Defined afterwards, it is a C4005 redefinition warning, and the
// thread guard's "UNCAUGHT exception - contained" messages log under "" (init-0.log)
// instead of PIPE:svr (pipe-0.log) -- the one place a torn-down pipe server reports
// itself would be in the wrong file.
#define LOG_CAT "PIPE:svr"

#include "Fern.h"
#include "Renge.h"
#include "Grimoire.h"
#include "Sein.h"
#include "Utf8Helpers.h"   // [A2-CRC-PATH-LS] a wide string is logged as UTF-8, never through a wide format
#include "Methode.h"       // CeModuleNameUtf8 -- CE's own name for a module (ce_base), [PATH-MODULE-NAME-UTF8]
#include "Macht.h"
#include "Genau.h"
#include "Aura.h"
#include "GraphPathJson.h"   // one path step as the pipe sends it
#include "ObjectListJson.h"  // find_objects_with_outer's reply
#include "Serie.h"
#include "Ubel.h"
#include "Flamme.h"
#include "Stark.h"
#include "Radar.h"
#include "Tot.h"
#include "Routine.h"   // Routine::RunThreadGuarded — a throw out of a thread proc is std::terminate
#include "Wirbel.h"
#include "Laufen.h"
#include "Hemmung.h"  // Hemmung::SetDilation/ResetDilation/GetSnapshot for time_* commands
#include "Dunste.h"    // Dunste::SetEnabled/SetSpeed/SetPreset/GetStatus for fly_*
#include "Schlacht.h"  // Schlacht::SetEnabled/GetStatus for seethrough_*
#include "Solitar.h"   // Solitar::ResolveProtectBits for get_trainer_offsets
#include "Solide.h"    // Solide::AddForce/RemoveForce/GetState/FindStealthMeter for force_field / stealth
#include "Grausam.h"   // Grausam::SetForegroundLock — keep game thread alive when backgrounded
#include "Edel.h"
#include "Linie.h"     // Live PE profiler — pe_profile_start/stop/get
#include "Sense.h"     // Diagnostics — dispatch timing + process facts
#include "Voll.h"      // Accept-loop capacity logging policy — ERROR_PIPE_BUSY once, not 1/s ([PIPEBUSY])
#include "BuildStamp.h"
#include "Mimic.h"       // WarnNonStaticOnTemplate -- the one rule both invoke lanes use, [INVOKE-NONSTATIC-ON-CDO]

#include <json.hpp>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <condition_variable>   // [LIVEFUNCS-STEP2] the arm-capture worker
#include <cstdlib>   // malloc/free for by-value FString INPUT-param buffers
#include <cstring>
#include <optional>   // TeardownCount, held across the cleanup
#include <sstream>
#include <stdexcept>
#include <unordered_set>   // widget-base set for pe_profile_get is_widget classification
#include <vector>

using json = nlohmann::json;

namespace {
void JoinArmWorker();   // [LIVEFUNCS-STEP2] defined with the worker, beside TraceInfoToJson
}

// This DLL's own module handle (defined in Heiter.cpp DllMain). It self-reports
// the load path in the init response: for a proxy build g_hDllModule IS the proxy
// DLL that the OS actually loaded (the mutex WINNER — a passive-forwarder second
// proxy returns before init and never reports), for a manual inject / CE .CT it is
// UE5Dumper.dll. This is the only correct proxy attribution: module-list enumeration
// mis-attributes when two proxies coexist because they share the PE ProductName.
extern HMODULE g_hDllModule;


// Forward declare ExportAPI functions (extern "C" must be at global scope)
extern "C" bool      UE5_Init();
extern "C" uintptr_t UE5_GetObjectClass(uintptr_t obj);
extern "C" uintptr_t UE5_FindFunctionByName(uintptr_t classAddr, const char* funcName);
extern "C" int32_t   UE5_CallProcessEventDirect(uintptr_t instance, uintptr_t ufunc, uintptr_t params);
extern "C" int32_t   UE5_CallProcessEvent(uintptr_t instance, uintptr_t ufunc, uintptr_t params);
extern "C" int32_t   UE5_GetDebugCameraState();
extern "C" int32_t   UE5_SetDebugCamera(int32_t enable);
extern "C" int32_t   UE5_SetGodMode(int32_t enable);
extern "C" int32_t   UE5_GetGodMode();
extern "C" int32_t   UE5_GetProtectState(int32_t* outWant, int32_t* outLive, int32_t* outResolvable);
// Size-aware variant: the queued request owns a copy of the param buffer, so a
// timed-out invoke can't use-after-free this handler's stack-local paramBuf.
extern "C" int32_t   UE5_CallProcessEventEx(uintptr_t instance, uintptr_t ufunc, uintptr_t params, uint32_t paramsSize);
extern "C" bool      UE5_EnsureGameThreadHook();
extern "C" bool      UE5_IsGameThreadHookActive();
extern "C" int       UE5_GetProcessEventOffset();

// [R7-C-05] Frieren.cpp: the init fence apply_rescan holds (see FrierenInit there).
// [UE-OVERRIDE-HINT-AUTO] ...and init's version ladder, which a version settled here climbs as init's does.
// [RESCAN-DECOY-REINIT] ...the init lock a rescan's decision and a version override take, and the replacement of a
// GObjects that reads no objects, with init's GWorld check after it.
namespace FrierenInit {
void BeginApply();
void EndApply();
DynOff::StructuralVersion CorrectVersionStructurally(unsigned ueVersion, bool userOverride, const char* who);
bool TryHoldInit();
void ReleaseInitHold();
Genau::ReplaceResult ReplaceDecoyGObjects(uintptr_t published, const std::vector<uintptr_t>& candidates);
bool CheckAndRecoverGWorld(const char* who);
}
// [VND584-01] Frieren.cpp: a picked object in a weak / soft parameter becomes the engine's own value before the call.
namespace FrierenInvoke {
bool PrepareObjectParams(uintptr_t ufunc, uint8_t* params, size_t size, bool direct, std::string& why);
}
// [D2-3-INVOKE] Frieren.cpp: whether a debug-camera ON is queued or being dispatched, and which client sent it.
namespace FrierenDebugCamera {
bool PendingOn(uint64_t& owner);
bool ConsumeJoin(uint64_t caller, uint64_t& joinedBy);
bool ToggleOutstanding();   // [DBGCAM-RELEASE-STALLED] a toggle of either direction yet to run
}
// [DBGCAM-RELEASE-STALLED] Defined beside the owed record, below; Fern::Stop drops it.
namespace { void DropOwedCameraRelease(); }

// ============================================================
// Radar wire helpers — parse "100" / "-42" / "3.14" / "true" /
// "0x..." into the right little-endian byte layout for DataType, and
// format the inverse for response payloads. Wire schema uses strings
// to avoid JSON-number precision loss at 64-bit ints; the helpers
// also tolerate leading 0x for unsigned-int types so the user can
// paste pointer-shaped values directly into Exact-mode scans.
// ============================================================
namespace {

// Vector value parser. Accepts "X,Y,Z" or "X Y Z" with optional spaces;
// rejects malformed input (wrong component count, non-numeric tokens).
//
// Writes the CANONICAL target form Aura's scan expects — 3 little-endian
// DOUBLES (Radar::VECTOR_CANON_BYTES). It cannot be encoded at the field's own
// width because the target is parsed once per scan while the width is a
// per-field fact: one UE5 game holds 24-byte "Vector" and 12-byte "Vector3f"
// fields side by side, so the scan decodes each field UP to the target's
// precision rather than the target DOWN to a guessed width. Parsing through
// double also stops a large coordinate losing precision before the compare
// (std::stof of "1234567.8" already rounds).
bool ParseVectorBytes(const std::string& raw, uint8_t out[Radar::VECTOR_CANON_BYTES]) {
    std::memset(out, 0, Radar::VECTOR_CANON_BYTES);
    if (raw.empty()) return false;

    // Tokenise on commas + whitespace. Resilient to "1, 2, 3" /
    // "1,2,3" / "1 2 3" / "1.5, -2.5, 3" alike.
    std::vector<std::string> toks;
    std::string cur;
    auto flush = [&]() {
        if (!cur.empty()) { toks.push_back(cur); cur.clear(); }
    };
    for (char c : raw) {
        if (c == ',' || std::isspace(static_cast<unsigned char>(c))) flush();
        else cur.push_back(c);
    }
    flush();
    if (toks.size() != 3) return false;

    double vals[3] = {0.0, 0.0, 0.0};
    try {
        for (int i = 0; i < 3; ++i) {
            const std::string& tok = toks[static_cast<size_t>(i)];
            size_t used = 0;
            vals[i] = std::stod(tok, &used);
            if (used != tok.size()) return false;   // "4z" is no number, not a 4
        }
    } catch (...) {
        return false;
    }
    Radar::StoreVectorCanonical(vals, out);
    return true;
}

// The user's text as one value of `dt`: a bool (true / false / 1 / 0, any case) or a number (Radar::BuildNumericTarget).
// False for every other type -- a string travels as text, a vector through ParseVectorBytes, a numeric scope through
// Radar::BuildNumericTargets -- so a caller that forgets to dispatch fails loudly.
bool ParseValueBytes(Radar::DataType dt, const std::string& raw, uint8_t out[8],
                     Radar::RoundMode roundMode = Radar::RoundMode::Round) {
    if (dt != Radar::DataType::Bool) return Radar::BuildNumericTarget(dt, raw, out, roundMode);
    std::memset(out, 0, 8);
    const size_t from = raw.find_first_not_of(" \t\r\n\f\v");   // the UI's box can ship a trailing newline
    std::string word = from == std::string::npos ? std::string()
                                                 : raw.substr(from, raw.find_last_not_of(" \t\r\n\f\v") - from + 1);
    for (char& c : word) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    if (word == "true" || word == "1") { out[0] = 1; return true; }
    return word == "false" || word == "0";
}

// Top-N cap for the class-noise histogram on the wire (begin/refine responses).
// The UI's "counts partial" warning compares class_distinct against this.
static constexpr int kClassHistogramMaxRows = 40;

// Per-request cap for query_group_slot_leaves. A slot keeps at most `per_slot_cap`
// leaves (clamped 8..4096 on begin_group_scan), and this is one expanded row's
// detail — not a scan result — so the whole list fits in one response at the
// default. Kept a hard server-side ceiling anyway: `limit` comes off the wire.
static constexpr int kGroupSlotLeafMaxRows = 4096;

// Serialize a class histogram (already sorted count-desc) to the wire, capped
// at `maxRows` so the noise picker stays small. Shared by the value + group
// begin/refine responses (class_histogram = [{class_name, count}, ...]).
json HistogramToJson(const std::vector<std::pair<std::string, int>>& hist, int maxRows) {
    json arr = json::array();
    const int n = (std::min)(static_cast<int>(hist.size()), maxRows);
    for (int i = 0; i < n; ++i) {
        json o;
        o["class_name"] = hist[i].first;
        o["count"]      = hist[i].second;
        arr.push_back(std::move(o));
    }
    return arr;
}

// Parse a request's optional "exclude_classes" string array into a vector
// (empty when absent / not an array). Drives the server-side class-noise filter
// on query_candidates / query_group_candidates.
std::vector<std::string> ParseExcludeClasses(const json& request) {
    std::vector<std::string> out;
    auto it = request.find("exclude_classes");
    if (it != request.end() && it->is_array()) {
        for (const auto& e : *it)
            if (e.is_string()) out.push_back(e.get<std::string>());
    }
    return out;
}

// Build the wire JSON for one candidate. Per-(class,field) metadata and
// per-object metadata are pulled from the session's shared descriptor /
// instance pools the candidate indexes into — the wire shape is
// unchanged, the fields are just reassembled from the interned pools.
json CandidateToJson(const Radar::Candidate& c,
                     Radar::DataType dt,
                     const std::vector<Radar::FieldDescriptor>& descriptors,
                     const std::vector<Radar::InstanceRecord>&  instances) {
    const Radar::FieldDescriptor& desc = descriptors[c.descriptorIdx];
    const Radar::InstanceRecord&  inst = instances[c.instanceIdx];

    json item;
    item["addr"]                = Renge::AddrToStr(c.addr);
    item["instance_addr"]       = Renge::AddrToStr(inst.instanceAddr);
    item["instance_index"]      = inst.instanceIndex;
    item["field_offset"]        = desc.fieldOffset;
    item["instance_name"]       = inst.instanceName;
    item["class_name"]          = desc.className;
    item["defining_class_name"] = desc.definingClassName;
    item["field_name"]          = Radar::FieldDisplayName(desc, c.elementIndex);
    item["field_type"]          = desc.fieldType;
    item["bool_field_mask"]     = desc.boolFieldMask;
    // Native-C: badge a raw-hole hit + the width it was interpreted at, so
    // the UI can distinguish unmanaged native values from reflected ones. Only
    // emitted when set (absent => reflected, keeps the wire lean + back-compat).
    if (desc.isNativeC) {
        item["is_native_c"] = true;
        item["guessed_type"] = desc.guessedType;
    }
    // Value rendering (numeric per dt / multi per fieldType / vector
    // "X, Y, Z" / string prevStr) is the single source of truth in Radar,
    // shared with the server-side filter/sort so the wire + the ordered view
    // always agree on a candidate's displayed value.
    item["value"] = Radar::FormatCandidateValue(c, dt, desc);
    return item;
}

// Wire JSON for ONE leaf of a group slot: the resolved field name / offset /
// type / current value / addresses.
//
// Shared by the row's REPRESENTATIVE leaf and by query_group_slot_leaves' full
// list, so the two can never disagree about what a leaf is called or holds. The
// value comes from Radar::GroupSlotValueString — the same call the server-side
// filter matches against, which is the whole point: this area goes wrong when
// two code paths answer one question differently.
json GroupLeafToJson(const Radar::GroupSlotMatch& m,
                     const Radar::SlotSpec& spec,
                     const std::vector<Radar::FieldDescriptor>& descriptors) {
    json lj;
    if (m.descriptorIdx >= descriptors.size()) return lj;
    const Radar::FieldDescriptor& d = descriptors[m.descriptorIdx];
    lj["field_name"]      = Radar::FieldDisplayName(d, m.elementIndex);
    lj["field_offset"]    = m.offset;
    lj["field_type"]      = d.fieldType;
    lj["bool_field_mask"] = d.boolFieldMask;
    // Native-C: badge a raw-hole leaf + its interpreted width (omitted for
    // reflected leaves — back-compat / lean wire).
    if (d.isNativeC) {
        lj["is_native_c"]  = true;
        lj["guessed_type"] = d.guessedType;
    }
    // Absolute leaf address (direct: owner+offset; deep: container element).
    lj["addr"]        = Renge::AddrToStr(m.leafAddr);
    // Owning object of the leaf: the candidate actor for an own-block leaf,
    // or an owned sub-object for a cross-object leaf — drives handoffs.
    lj["owner_addr"]  = Renge::AddrToStr(m.ownerAddr);
    // Owning object's class — drives the per-slot Pivot handoff.
    lj["owner_class"] = m.ownerClass;
    lj["leaf_value"]  = Radar::GroupSlotValueString(m, spec, descriptors);
    return lj;
}

// Build the wire JSON for one group-scan candidate. A group hit is
// OBJECT-level: one owning UObject + a nested `slots` array. Each slot carries
// the user's target value, its converging matched offsets, a `locked` flag (the
// field is identified once a single offset remains), and — for the
// representative (first) match — the resolved field name / offset / type / leaf
// value / leaf address so the UI's per-slot row can drive the same handoffs
// (Open in Live Walker / Locate in GWorld / Copy) as a single-value candidate.
/// @param highlight  The active server-side filter, or "". When set, each slot reports
///                   the leaf that MATCHED it rather than the first one kept.
///
/// WHY THE PARAMETER EXISTS. The filter walks every leaf in every slot (className /
/// definingClass / fieldName / value — Radar.cpp BuildGroupOrderedView). A row that
/// showed `matches[0]` regardless would answer a filter for `424242` with values that
/// contain no 424242 anywhere — a different leaf of the same candidate, which a user
/// reasonably reads as a wrong result.
json GroupCandidateToJson(const Radar::GroupCandidate& gc,
                          const std::vector<Radar::SlotSpec>&        slots,
                          const std::vector<Radar::FieldDescriptor>& descriptors,
                          const std::vector<Radar::InstanceRecord>&  instances,
                          const std::string& highlight = "") {
    const Radar::InstanceRecord& inst = instances[gc.instanceIdx];

    json item;
    item["instance_addr"]  = Renge::AddrToStr(inst.instanceAddr);
    item["instance_index"] = inst.instanceIndex;
    item["instance_name"]  = inst.instanceName;

    // All slot matches of one candidate share the owning object's class.
    std::string className, definingClass;
    for (const auto& sl : gc.slotMatches) {
        if (!sl.empty()) {
            className     = descriptors[sl[0].descriptorIdx].className;
            definingClass = descriptors[sl[0].descriptorIdx].definingClassName;
            break;
        }
    }
    item["class_name"]          = className;
    item["defining_class_name"] = definingClass;

    json slotsJson = json::array();
    // ONE assignment for the whole row — no two slots may display the same leaf.
    // The rule lives in Radar, beside the filter it has to agree with; see
    // Radar::PickGroupWitnessAssignment for why it is not written here. The filter
    // is split the same way the filter itself splits it (space = AND), so naming
    // two fields puts one in each slot.
    const std::vector<size_t> picks = Radar::PickGroupWitnessAssignment(
        gc.slotMatches, slots, descriptors, Radar::SplitFilterTerms(highlight));

    for (size_t s = 0; s < gc.slotMatches.size(); ++s) {
        const Radar::SlotSpec& spec = slots[s];
        const auto& matches = gc.slotMatches[s];

        // Start from the displayed leaf so the row and query_group_slot_leaves
        // emit a leaf through exactly one encoder.
        json sj = matches.empty() ? json::object()
                                  : GroupLeafToJson(matches[picks[s]], spec, descriptors);
        sj["slot_index"] = static_cast<int>(s);
        sj["value"]      = spec.value;
        sj["scan_type"]  = Radar::NameOf(spec.st);  // per-slot predicate
        if (spec.st == Radar::ScanType::Between)
            sj["value2"] = spec.value2;             // Between upper bound

        json offsets = json::array();
        for (const auto& m : matches) offsets.push_back(m.offset);
        sj["matched_offsets"] = offsets;
        sj["locked"]          = (matches.size() == 1);

        // How many leaves this slot actually holds. `locked` already says "exactly
        // one"; this says how much the single displayed value is standing in for, so
        // a row cannot imply the candidate matched on one field when it
        // matched on thirty. `query_group_slot_leaves` returns the other thirty BY
        // NAME — `matched_offsets` alone is a raw integer, which cannot tell a user
        // that 1308 is `FrozenInt`.
        if (!matches.empty())
            sj["match_count"] = static_cast<int>(matches.size());
        slotsJson.push_back(std::move(sj));
    }
    item["slots"] = slotsJson;
    return item;
}

}  // namespace

// ScanProgress — global progress state updated by UE5_Init(), read by scan_status
namespace ScanProgress {
    extern std::atomic<int>  phase;
    extern std::string       statusText;
    extern std::mutex        statusMutex;
    std::string GetStatusText();
}

bool Fern::Start() {
    if (m_running.load()) {
        LOG_WARN("PipeServer: Already running");
        return true;
    }
    // Stop() clears m_running in its FIRST statement, so for the whole teardown
    // window the server reads as "stopped" while its threads are still alive.
    // Starting there would move-assign onto a joinable m_acceptThread, which the
    // standard defines as std::terminate — the game dies with no log and no dump.
    if (m_stopping.load(std::memory_order_acquire)) {
        LOG_WARN("PipeServer: Start refused — a Stop() is still in progress");
        return false;
    }

    // Clear the sticky shutdown latch left by a prior Stop()/UE5_Shutdown().
    // Without this, re-enabling the CE script in the same game process leaves
    // g_shutdown set, so every long-running op (value scan, instance find,
    // snapshot capture, SDK dump) aborts on its first Tot::Requested() poll.
    {
        std::lock_guard<std::mutex> lock(m_connMutex);
        // Whatever the last stop gave up on leaves with its command: this server never lists it, so it must not serve it,
        // and the flags cleared below were what asked that command to end.
        for (const auto& c : m_conns) {
            c->cancel.store(true, std::memory_order_relaxed);
            c->retired.store(true);
            if (HANDLE th = c->servingThread.load(std::memory_order_acquire)) CancelSynchronousIo(th);
        }
        m_conns.clear();
        m_clientConnected = false;
    }

    Tot::ResetShutdown();
    Tot::ResetPerCommand();

    m_running = true;
    m_acceptThread = std::thread(&Fern::AcceptLoop, this);
    m_monitorThread = std::thread(&Fern::MonitorLoop, this);

    LOG_INFO("PipeServer: Started on %s (maxInstances=%lu)",
             Utf8Helpers::EncodeUtf16(Voll::OwnPipeName().c_str(), Voll::OwnPipeName().size()).c_str(),
             kMaxPipeInstances);
    return true;
}

void Fern::Stop(bool graceful) {
    if (!m_running.exchange(false)) return; // Already stopped

    // ── Process-exit path (~Fern()) ────────────────────────────────────────────
    // Everything below this block is teardown that DLL_PROCESS_DETACH must not do,
    // and Heiter.cpp's DETACH case refuses to do it for exactly these reasons — but
    // that case cannot speak for a static destructor, which the CRT runs anyway
    // (dllmain_crt_process_detach calls __scrt_dllmain_uninitialize_c()
    // unconditionally; `is_terminating` gates only __scrt_uninitialize_crt).
    //
    // Two things go wrong when the full body runs here:
    //   1. ExitProcess has ALREADY terminated the accept, monitor and connection
    //      threads. A dead connection thread can never erase itself from m_conns, so
    //      the drain predicate below is unsatisfiable BY CONSTRUCTION and the whole
    //      5 s budget burns on every exit a client is still registered for.
    //   2. Worse than slow: this body takes m_connMutex, Sein's log mutex and both
    //      Radar session mutexes AFTER their holders were killed. MSDN is explicit
    //      that detach code taking a lock a terminated thread held deadlocks the
    //      process — a game that never closes.
    //
    // The OS reclaims the handles, threads and memory. That is the same reasoning
    // Heiter.cpp `DllMain` applies to its own DETACH body and Routine.h's `UE5_Shutdown`-is-not-called note applies
    // to every feature worker.
    //
    // Note this path deliberately takes NO lock — not even to report m_conns.size(),
    // which is the count a reader would most want. Reading it means m_connMutex, and
    // that is hazard 2 above.
    //
    // The only case this gives up on is FreeLibrary of this DLL with the process
    // still alive (DETACH with lpReserved == NULL, threads still running). Nothing
    // in this repo does that — the injector LoadLibrarys and never unloads, and CE's
    // Disable calls UE5_Shutdown, which reaches Stop(graceful=true) through the
    // normal path — and Heiter.cpp's no-op DETACH already relies on the same fact.
    if (!graceful) {
        LOG_INFO("PipeServer: Stop entry (process exit — skipping drain/joins, "
                 "the OS reclaims this)");
        m_clientConnected = false;
        return;
    }
    // Closed only on the way out. m_running goes false in the line above, so
    // without this the whole teardown window looks "stopped" to Start(), which
    // would then move-assign over a still-joinable m_acceptThread — a
    // standard-mandated std::terminate that kills the game with no log.
    m_stopping.store(true, std::memory_order_release);
    struct StoppingGuard {
        std::atomic<bool>& f;
        ~StoppingGuard() { f.store(false, std::memory_order_release); }
    } stoppingGuard{ m_stopping };

    // Phase timings: without them a 5 s stall is indistinguishable from the 5 s
    // connection-drain TIMEOUT.
    const auto tStart = std::chrono::steady_clock::now();
    auto elapsedMs = [&tStart] {
        return static_cast<long long>(std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now() - tStart).count());
    };
    size_t connsAtEntry;
    {
        std::lock_guard<std::mutex> lock(m_connMutex);
        connsAtEntry = m_conns.size();
    }
    LOG_INFO("PipeServer: Stop entry (conns=%zu)", connsAtEntry);

    // Abort any in-flight long-running operation BEFORE joining threads, so a
    // scan blocking the accept thread bails promptly and the join below
    // completes fast (otherwise disabling the script / closing can hang while
    // a long scan finishes). Sticky — never auto-cleared.
    Tot::RequestShutdown();

    // Unblock everyone (multi-connection teardown). CancelIoEx every live
    // connection so a thread blocked in ReadFile/WriteFile returns
    // ERROR_OPERATION_ABORTED and runs its OWN cleanup (each connection handle is
    // closed by its owning thread — no cross-thread close race). A thread inside
    // DispatchCommand exits via the m_running loop check after it returns;
    // Tot::RequestShutdown above makes a long scan bail first.
    //
    // The instance being listened on is NOT closed here: it is a SYNCHRONOUS handle, so closing it does not abort the
    // accept thread's parked ConnectNamedPipe -- the close BLOCKS until somebody connects. The accept thread's own I/O
    // is cancelled below instead, and it closes what it made.
    //
    // Cancel every live connection's I/O. MUST be called with m_connMutex held:
    // a connection thread erases itself from m_conns (under this lock) BEFORE it
    // calls CloseConnOnce, so anything still in the registry has an open handle.
    //
    // Returns how many cancels the kernel ACCEPTED. The rest came back
    // ERROR_NOT_FOUND — "no I/O was pending on this handle right now" — which is
    // the reading that matters: the thread was between two ReadFile calls (this
    // server reads a byte at a time, so a 40-byte command is 40 chances to be in
    // the gap) and will issue a FRESH read that this one-shot cancel can never
    // reach. That is why the cancel is re-asserted in the drain loop below rather
    // than fired once and trusted.
    auto cancelLiveConns = [this](int& accepted, int& notFound) {
        accepted = notFound = 0;
        for (auto& c : m_conns) {
            if (!c || c->pipe == INVALID_HANDLE_VALUE ||
                c->closed.load(std::memory_order_relaxed))
                continue;
            if (CancelIoEx(c->pipe, nullptr)) ++accepted;
            else                              ++notFound;
            // AND the synchronous one, which is the case that actually occurs here.
            // CancelIoEx is kept because it is correct for anything genuinely async and
            // costs nothing when there is nothing to find; CancelSynchronousIo is what
            // frees a thread sitting in a blocking ReadFile on a non-overlapped handle.
            if (HANDLE th = c->servingThread.load(std::memory_order_acquire))
                CancelSynchronousIo(th);
        }
    };

    int cancelAccepted = 0, cancelNotFound = 0;
    {
        std::lock_guard<std::mutex> lock(m_connMutex);
        cancelLiveConns(cancelAccepted, cancelNotFound);
    }
    // One line per Stop — cold. A drain timeout can say the threads were "idle in
    // ReadFile (the I/O cancel should have freed it)"; this line says whether the
    // cancel had anything to free. Those are different bugs.
    if (cancelAccepted || cancelNotFound) {
        LOG_INFO("PipeServer: Stop cancel issued: %d accepted, %d had nothing pending",
                 cancelAccepted, cancelNotFound);
    }

    // The accept thread, wherever it is: parked waiting for a client, about to be, or making the next instance. Not a
    // connect to our own name: a client is handed the oldest listening instance, which can be a second copy's, and one
    // sent before the thread listens wakes nobody. Joined before the drain below, so no connection is added behind it.
    m_acceptThread.JoinCancellingIo(Grimoire::PIPE_STOP_CANCEL_REASSERT_MS);

    LOG_INFO("PipeServer: Stop cancels+wake done (%lld ms)", elapsedMs());

    // Watch threads do no pipe I/O ([PIPE-PER-PROCESS-2026-11-06]), so each join here is one wake and at most
    // one read. m_running is already false, so no watch can start after this.
    StopAllWatches();

    // Join the background scan jobs. These joins are UNBOUNDED — RunRescan is not a
    // bounded AOB scan: it runs Genau's Extra Scan, a full .data sweep. What bounds them
    // is each job's own cancel token, raised by StopAndJoin, and Tot::RequestShutdown()
    // above, read by the cancel polls Genau's loops carry; without those, and since
    // UE5_Shutdown runs on the CE Lua caller's thread, CE's UI would freeze for the
    // remainder of the sweep.
    // No `running` is cleared first: that would let a connection still dispatching
    // start a job and join the same thread beside this one. m_running is already false,
    // so no job starts now. [PIPE-PER-PROCESS-2026-11-06]
    m_rescan.job.StopAndJoin();
    m_scan.job.StopAndJoin();
    LOG_INFO("PipeServer: Stop watches+scan joins done (%lld ms)", elapsedMs());

    // Wait for every connection thread to self-unregister (they are detached;
    // they erase themselves from m_conns + notify on exit). Bounded so a wedged
    // handler can't hang shutdown forever.
    bool drained;
    size_t connsLeft;
    size_t tearingLeft = 0;
    int reasserts = 0;
    {
        std::unique_lock<std::mutex> lock(m_connMutex);
        // Slice the 5 s budget and RE-ASSERT the cancel each slice instead of
        // waiting on one shot fired before the wait began. A thread parked in
        // ReadFile that the first cancel missed (it was between reads) is
        // otherwise unreachable for the whole budget.
        // Same write-on-drift shape as the re-assert workers: assert the state you
        // want repeatedly rather than assuming one assertion landed.
        //
        // Cheap: each slice is one CancelIoEx per surviving connection, and the
        // loop only runs while connections survive — the common case exits on the
        // first wait with zero re-asserts.
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
        for (;;) {
            drained = m_connCv.wait_for(lock, std::chrono::milliseconds(Grimoire::PIPE_STOP_CANCEL_REASSERT_MS),
                                        [this] { return m_conns.empty() && m_tearingDown == 0; });
            if (drained || std::chrono::steady_clock::now() >= deadline) break;
            int acc = 0, nf = 0;
            cancelLiveConns(acc, nf);   // safe: lock is held again after wait_for returns
            ++reasserts;
        }
        connsLeft = m_conns.size();
        tearingLeft = m_tearingDown;
        if (!drained && tearingLeft != 0)
            LOG_WARN("PipeServer:   %zu connection(s) already unregistered are still releasing what they owned "
                     "(See-through, a recording -- possibly waiting on the game thread)", tearingLeft);
        // Name the stragglers while we still hold the registry lock. Without this the
        // timeout says only "N left", which is not enough to act on: the log could not
        // say whether the threads are parked in ReadFile (the cancel missed them) or
        // stuck inside a command (the cancel cannot help until it returns). Those need
        // opposite fixes.
        if (!drained) {
            long long nowMs = std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::steady_clock::now().time_since_epoch()).count();
            for (const auto& c : m_conns) {
                if (!c) continue;
                std::string what;
                { std::lock_guard<std::mutex> dlk(c->diagMutex); what = c->cmdName; }
                Connection::Phase ph = c->phase.load(std::memory_order_relaxed);
                long long phStart = c->phaseStartMs.load(std::memory_order_relaxed);
                // Build the age into a NAMED local. The obvious one-liner passes
                // .c_str() of a temporary through a ternary — legal (the temporary
                // outlives the full-expression) but not worth making a reader verify.
                std::string age;
                if (phStart > 0) age = " for " + std::to_string(nowMs - phStart) + " ms";
                LOG_WARN("PipeServer:   straggler: %s%s, last cmd '%s'",
                         PhaseName(ph), age.c_str(),
                         what.empty() ? "(none yet)" : what.c_str());
            }
        }
    }
    // Distinguish "satisfied" from "timed out" explicitly: a 5 s stall elsewhere
    // and a 5 s expiry of THIS wait produce identical wall-clock, and they cannot be
    // told apart from the outside.
    // The re-assert count is the ONLY externally visible difference between "the
    // first cancel worked" and "the first cancel missed and a later one caught it".
    // Both print `satisfied`; without the count the re-assert could not be told from
    // it never having been needed.
    LOG_INFO("PipeServer: Stop conn drain %s, %zu left, %zu still tearing down (%lld ms, %d cancel re-assert%s)",
             drained ? "satisfied" : "TIMEOUT", connsLeft, tearingLeft, elapsedMs(),
             reasserts, reasserts == 1 ? "" : "s");

    if (m_monitorThread.joinable()) {
        m_monitorThread.join();
    }
    LOG_INFO("PipeServer: Stop monitor join done (%lld ms)", elapsedMs());
    DropOwedCameraRelease();   // [DBGCAM-RELEASE-STALLED] nothing owed crosses a stop

    // No handler thread is running now, but for one the drain gave up on, whose sessions go here too: the resets below
    // take the locks it does.
    Radar::SessionManager::Instance().DropAll();
    Radar::GroupSessionManager::Instance().DropAll();
    {
        // A recording whose owner's teardown never ran (the drain timed out) goes here.
        std::lock_guard<std::mutex> profileLock(m_profileMu);
        JoinArmWorker();  // [LIVEFUNCS-STEP2] before the table and the trace it reads go
        Linie::Reset();   // drop any live PE-profile recording + free the table
        m_profileOwner = 0;
    }
    Ubel::ClearNameCache();   // same reason as the last-connection teardown

    m_clientConnected = false;
    LOG_INFO("PipeServer: Stopped");
}

// Disconnect monitor: while a command is in-flight, peek the pipe to detect
// the client vanishing and request per-command cancellation so the orphaned
// scan bails. Peeks only while m_commandInFlight (handler is CPU-bound in
// DispatchCommand, not touching the pipe) — no concurrent read/write.
void Fern::ReevaluatePerCommandCancel() {
    // Caller MUST hold m_connMutex.
    if (m_cancelOwners.empty()) return;

    std::vector<uint64_t> live;
    live.reserve(m_conns.size());
    for (const auto& c : m_conns) live.push_back(c->seq);

    if (Tot::PerCommandStillOwed(m_cancelOwners.data(), m_cancelOwners.size(),
                                 live.data(), live.size())) {
        return;   // a connection that raised the cancel is still registered
    }
    m_cancelOwners.clear();
    Tot::ResetPerCommand();
    LOG_INFO("PipeServer: per-command cancel cleared — no connection that raised it is still live");
}

// ── Holds and their owners ─────────────────────────────────────────────────
// [PIPE-PER-PROCESS-2026-11-06] The ledger (Voll::HoldLedger) keeps who holds what; these read whether a
// hold is active, and release one, from the module that runs it.

namespace {

int32_t MovementKnobId(const std::string& knob) {
    return knob == "walk_speed" ? Laufen::KNOB_WALK_SPEED
         : knob == "gravity"    ? Laufen::KNOB_GRAVITY
         : knob == "jump"       ? Laufen::KNOB_JUMP : -1;
}

int32_t TimeTargetId(const std::string& target) {
    return target == "global" ? Hemmung::DIL_GLOBAL : target == "pawn" ? Hemmung::DIL_PAWN : -1;
}

bool StartsWith(const std::string& s, const char* prefix) { return s.rfind(prefix, 0) == 0; }

// "<class>::<field>" of a force-field hold's name, split back.
bool SplitForceField(const std::string& hold, std::string& cls, std::string& field) {
    const std::string job = hold.substr(std::strlen(Grimoire::HOLD_FORCE_FIELD_PREFIX));
    const size_t sep = job.find("::");
    if (sep == std::string::npos) return false;
    cls = job.substr(0, sep);
    field = job.substr(sep + 2);
    return !cls.empty() && !field.empty();
}

std::vector<std::string> ForceFieldJobs() {
    std::vector<Solide::ForcedFieldInfo> fields;
    std::vector<std::string> out;
    if (Solide::GetState(fields) == Solide::FR_OK)
        for (const auto& f : fields) out.push_back(f.className + "::" + f.fieldName);
    return out;
}

// [D2-3-INVOKE] Whether a change turning `hold` on is on its way, and which client sent it: a debug-camera ON still
// queued or being dispatched (FrierenDebugCamera::PendingOn). The if_free check counts it as in force -- the camera is
// its sender's from now -- and the hold recorder gives it to that sender only.
bool HoldPending(const std::string& hold, uint64_t& sender) {
    sender = 0;
    return hold == Grimoire::HOLD_DEBUG_CAMERA && FrierenDebugCamera::PendingOn(sender);
}

// Whether `hold` is in force now, read from its module: a hold someone turned off is free, whatever owner the ledger
// still names.
bool HoldActive(const std::string& hold) {
    if (hold == Grimoire::HOLD_GOD_MODE) {
        int32_t want = 0, live = -1, resolvable = 0;
        UE5_GetProtectState(&want, &live, &resolvable);
        return want != 0;
    }
    if (hold == Grimoire::HOLD_FOREGROUND_LOCK) return Grausam::IsForegroundLockEnabled() == 1;
    if (hold == Grimoire::HOLD_GRAVITY_DIRECTION) {
        Laufen::GravDirInfo info{};
        Laufen::GetGravityDirection(info);
        return info.active;
    }
    if (hold == Grimoire::HOLD_FLY) {
        Dunste::FlyStatus st{};
        Dunste::GetStatus(st);
        return st.active;
    }
    if (hold == Grimoire::HOLD_DEBUG_CAMERA) return UE5_GetDebugCameraState() == 1;
    if (StartsWith(hold, Grimoire::HOLD_MOVEMENT_PREFIX)) {
        const int32_t kid = MovementKnobId(hold.substr(std::strlen(Grimoire::HOLD_MOVEMENT_PREFIX)));
        if (kid < 0) return false;
        Laufen::KnobInfo info{};
        Laufen::GetKnob(kid, info);
        return info.active;
    }
    if (StartsWith(hold, Grimoire::HOLD_TIME_PREFIX)) {
        const int32_t tid = TimeTargetId(hold.substr(std::strlen(Grimoire::HOLD_TIME_PREFIX)));
        if (tid < 0) return false;
        Hemmung::DilationInfo info{};
        Hemmung::GetDilation(tid, info);
        return info.active;
    }
    if (StartsWith(hold, Grimoire::HOLD_FORCE_FIELD_PREFIX)) {
        const std::string job = hold.substr(std::strlen(Grimoire::HOLD_FORCE_FIELD_PREFIX));
        for (const auto& j : ForceFieldJobs())
            if (j == job) return true;
        return false;
    }
    return false;
}

// Ends `hold` as its own off / reset command would. Returns that call's code.
int32_t ReleaseHold(const std::string& hold) {
    if (hold == Grimoire::HOLD_GOD_MODE) return UE5_SetGodMode(0);
    if (hold == Grimoire::HOLD_FOREGROUND_LOCK) return Grausam::SetForegroundLock(false);
    if (hold == Grimoire::HOLD_GRAVITY_DIRECTION) return Laufen::ResetGravityDirection();
    if (hold == Grimoire::HOLD_FLY) return Dunste::SetEnabled(false);
    if (hold == Grimoire::HOLD_DEBUG_CAMERA) return UE5_SetDebugCamera(0);
    if (StartsWith(hold, Grimoire::HOLD_MOVEMENT_PREFIX)) {
        const int32_t kid = MovementKnobId(hold.substr(std::strlen(Grimoire::HOLD_MOVEMENT_PREFIX)));
        return kid < 0 ? -1 : Laufen::ResetKnob(kid);
    }
    if (StartsWith(hold, Grimoire::HOLD_TIME_PREFIX)) {
        const int32_t tid = TimeTargetId(hold.substr(std::strlen(Grimoire::HOLD_TIME_PREFIX)));
        return tid < 0 ? -1 : Hemmung::ResetDilation(tid);
    }
    if (StartsWith(hold, Grimoire::HOLD_FORCE_FIELD_PREFIX)) {
        std::string cls, field;
        return SplitForceField(hold, cls, field) ? Solide::RemoveForce(cls.c_str(), field.c_str()) : -1;
    }
    return -1;
}

// Every hold get_holds reports: the fixed ones, then each force-field job there is.
std::vector<std::string> KnownHolds() {
    std::vector<std::string> out = {
        Grimoire::HOLD_GOD_MODE, Grimoire::HOLD_FOREGROUND_LOCK, Grimoire::HOLD_GRAVITY_DIRECTION,
        Grimoire::HOLD_FLY, Grimoire::HOLD_DEBUG_CAMERA,
    };
    for (const char* knob : {"walk_speed", "gravity", "jump"})
        out.push_back(std::string(Grimoire::HOLD_MOVEMENT_PREFIX) + knob);
    for (const char* lane : {"global", "pawn"})
        out.push_back(std::string(Grimoire::HOLD_TIME_PREFIX) + lane);
    for (const auto& job : ForceFieldJobs())
        out.push_back(std::string(Grimoire::HOLD_FORCE_FIELD_PREFIX) + job);
    return out;
}

// [DBGCAM-RELEASE-STALLED] The background client whose debug-camera release is owed (0: none): its OFF timed out with
// the game thread stalled and stays queued, and on stock UE 4.18-5.7 a queued OFF does not turn the camera off. Set by
// Fern::ReleaseOwnedBy, served by MonitorLoop.
static_assert(Voll::kOwedOffQueued == Stark::kInvokeTimedOutStillQueued, "Voll's owed-release rules read Stark's -5");
std::atomic<uint64_t> s_cameraReleaseOwedBy{0};

// Whether the game thread entered ProcessEvent within `ms`, from the hook's own fire stamp. The physical hook outlives a
// CE Disable (Stark::RemoveHook only clears its flag) and keeps stamping, so this measures the game thread even while
// GetGameThreadLiveness answers Unknown; a hook that never fired counts as not running.
bool GameThreadRanWithin(uint64_t ms) {
    return Stark::HasOriginal() && Stark::MsSinceLastHookFire() <= ms;
}
// The re-check just before the owed OFF: the first one is up to kStallThresholdMs old plus a GObjects walk by then.
constexpr uint64_t kOwedSendFreshMs = 150;

// The owed OFF is never ProcessEvent's direct fallback off the game thread: marked a background worker for the call, it
// is answered -8 instead when the hook went down between the check and the send (a CE Disable's Stark::Shutdown).
// Restored on every exit, a throw included -- the MonitorLoop thread must not stay marked.
struct NoDirectCall {
    bool prev = Tot::t_backgroundWorker;
    NoDirectCall() { Tot::t_backgroundWorker = true; }
    ~NoDirectCall() { Tot::t_backgroundWorker = prev; }
    NoDirectCall(const NoDirectCall&) = delete;
    NoDirectCall& operator=(const NoDirectCall&) = delete;
};

// MonitorLoop, every tick: the owed OFF is sent again once the queued one has run and the game thread is running, unless
// the camera became someone's meanwhile. Under the camera's hold lock, as every change of it is, so a client's Force ON
// is either seen here first or waits for this OFF. The lock is only tried: a writer holds it across a game-thread wait,
// and the peeks after this call must go on (the next tick sees what that writer recorded). So only this function's own
// OFF can hold the loop up: a game thread that stops within kOwedSendFreshMs of the send, or during the OFF's own state
// read, holds it for the invoke timeout (set_invoke_timeout allows up to 600 s), unless a shutdown finds the game thread
// stalled and cuts the wait ([SHUTDOWN-SEETHRU-WAIT]).
void ServeOwedCameraRelease() {
    uint64_t owedBy = s_cameraReleaseOwedBy.load();
    if (owedBy == 0) return;
    // Every read below gives up under shutdown: the record waits, and Fern::Stop drops it.
    if (Tot::ShutdownRequested()) return;
    // Its reads answer to shutdown alone: on this unbound thread, a per-command cancel latched by another client's
    // mid-command disconnect would read the camera as unknown and drop the release.
    const Tot::CancelContextScope immune(Tot::CancelContext{nullptr, true});
    std::unique_lock<std::mutex> holdLock(Voll::Holds().LockFor(Grimoire::HOLD_DEBUG_CAMERA), std::try_to_lock);
    if (!holdLock.owns_lock()) return;
    // The record as of the lock: every store is under it, so the one read here is the one these reads decide.
    owedBy = s_cameraReleaseOwedBy.load();
    if (owedBy == 0) return;
    const uint64_t owner = Voll::Holds().Owner(Grimoire::HOLD_DEBUG_CAMERA);
    uint64_t sender = 0;
    const bool pendingOn = FrierenDebugCamera::PendingOn(sender);
    // The queued toggle before the state: one that runs between the two leaves a stale "on", and the OFF reads again.
    const bool outstanding = FrierenDebugCamera::ToggleOutstanding();
    const bool notRunning = !GameThreadRanWithin(Stark::kStallThresholdMs);
    Voll::OwedRelease step = Voll::OwedCameraReleaseBefore(owner, pendingOn, outstanding, notRunning);
    if (step == Voll::OwedRelease::Wait) return;
    int32_t state = -1, sent = 0;
    bool sentOff = false, noHook = false;
    if (step == Voll::OwedRelease::Read) {
        state = UE5_GetDebugCameraState();
        step = Voll::OwedCameraReleaseOnState(state);
    }
    if (step == Voll::OwedRelease::Send) {
        if (!GameThreadRanWithin(kOwedSendFreshMs)) return;   // it stopped since the check: the next tick decides again
        // A teardown under way: neither re-arm the hook (Stark::Shutdown's RemoveHook would not see it) nor send.
        if (Tot::ShutdownRequested()) return;
        // A hook a CE Disable soft-removed is brought back first: the OFF goes through the game thread, never a direct
        // call off it.
        if (Stark::IsHookActive() || UE5_EnsureGameThreadHook()) {
            const NoDirectCall noDirectCall;
            sent = UE5_SetDebugCamera(0);
            sentOff = true;
            step = Voll::OwedCameraReleaseSent(sent);
            LOG_INFO("PipeServer: background client %llu's debug-camera release -- its queued OFF has run and the "
                     "camera is still on: OFF sent again -> state %d", (unsigned long long)owedBy, sent);
            if (step == Voll::OwedRelease::Wait) return;
        } else {
            step = Voll::OwedRelease::Abandon;
            noHook = true;
        }
    }
    // A read or an OFF that a shutdown beginning mid-call cut short decided nothing -- a cut walk can read 0 (off) as
    // well as unknown. The record stays until Fern::Stop drops it.
    if (owner == Voll::kHoldOwnerNone && !pendingOn && Tot::ShutdownRequested()) return;
    s_cameraReleaseOwedBy.compare_exchange_strong(owedBy, 0);   // every store is under this lock: the record read above
    const unsigned long long by = owedBy;
    if (step == Voll::OwedRelease::Done)
        LOG_INFO("PipeServer: background client %llu's debug-camera release is done -- the camera is off", by);
    else if (noHook)
        LOG_INFO("PipeServer: background client %llu's debug-camera release is abandoned -- no game-thread hook to send "
                 "the OFF through (never a direct call off the game thread)", by);
    else if (owner != Voll::kHoldOwnerNone)
        LOG_INFO("PipeServer: background client %llu's debug-camera release is abandoned -- the camera is held by "
                 "another client or CE now", by);
    else if (pendingOn)
        LOG_INFO("PipeServer: background client %llu's debug-camera release is abandoned -- an ON is on its way", by);
    else if (sentOff)
        LOG_INFO("PipeServer: background client %llu's debug-camera release is abandoned -- the OFF sent again "
                 "answered %d", by, sent);
    else
        LOG_INFO("PipeServer: background client %llu's debug-camera release is abandoned -- the camera cannot be read "
                 "(state %d)", by, state);
}

// Fern::Stop, once the monitor and every handler are joined: nothing owed crosses a stop. After the next Start nobody
// can be named the camera's holder until the clients reconnect, so a record carried over would turn off a camera the
// user turned on meanwhile -- the game's own toggle, a level change, another save. Dropped, and said.
void DropOwedCameraRelease() {
    const uint64_t owedBy = s_cameraReleaseOwedBy.exchange(0);
    if (owedBy != 0)
        LOG_INFO("PipeServer: background client %llu's debug-camera release is dropped at stop -- the camera may stay "
                 "on; turn it off from the UI", (unsigned long long)owedBy);
}

}  // namespace

bool Fern::IsBackgroundOwner(uint64_t owner) {
    std::lock_guard<std::mutex> lock(m_connMutex);
    return m_backgroundOwners.count(owner) != 0;
}

void Fern::MarkBackground(const std::shared_ptr<Connection>& conn) {
    if (conn->background.exchange(true)) return;   // latched once
    std::lock_guard<std::mutex> lock(m_connMutex);
    m_backgroundOwners.insert(conn->ownerKey);
}

bool Fern::OwnerStillConnected(uint64_t owner) {
    std::lock_guard<std::mutex> lock(m_connMutex);
    for (const auto& c : m_conns)
        if (c && c->ownerKey == owner) return true;
    return false;
}

void Fern::ReleaseOwnedBy(uint64_t owner) {
    if (owner == 0) return;   // names no owner: a connection that never got its key
    // Schlacht asks whether the owner is still connected under its own lock, so a client process that reconnects and
    // turns See-through on in between keeps it. It logs what it did.
    Schlacht::Release(owner, [this](uint64_t key) { return OwnerStillConnected(key); });
    bool freed = false;
    {
        std::lock_guard<std::mutex> profileLock(m_profileMu);
        if (m_profileOwner == owner && !OwnerStillConnected(owner)) {
            JoinArmWorker();  // [LIVEFUNCS-STEP2] before the table and the trace it reads go
            Linie::Reset();   // the recording and its trace, up to 512 MB of the game's memory
            m_profileOwner = 0;
            freed = true;
        }
    }
    if (freed) {
        if (owner >> 63)
            LOG_INFO("PipeServer: connection #%llu left -- its LiveFuncs recording is freed",
                     (unsigned long long)(owner & ~(1ull << 63)));
        else
            LOG_INFO("PipeServer: client pid %llu left -- its LiveFuncs recording is freed", (unsigned long long)owner);
    }

    // [PIPE-PER-PROCESS-2026-11-06] What a background client (an AI session's MCP
    // server) turned on ends with it. Each hold is released under its own lock and only while the ledger still names
    // this owner, so a hold the UI or CE took over meanwhile stays. A foreground client's holds outlive it.
    if (!IsBackgroundOwner(owner) || OwnerStillConnected(owner)) return;
    // [D2-3-INVOKE] Its invokes still queued go first: none runs after its session (a debug-camera toggle among them,
    // which then never turns the camera on).
    if (const int32_t dropped = Stark::DropQueuedInvokesOf(owner); dropped > 0)
        LOG_INFO("PipeServer: background client %llu left -- %d queued invoke(s) of it dropped, never run",
                 (unsigned long long)owner, dropped);
    // [DBGCAM-RELEASE-STALLED] The release's reads answer to shutdown alone. A client that left mid-command
    // still has its connection's cancel flag raised, and this thread is bound to it: a read under it gives up (the
    // camera "unknown"), so nothing would be released, or owed.
    const Tot::CancelContextScope immune(Tot::CancelContext{nullptr, true});
    for (const auto& hold : Voll::Holds().OwnedBy(owner)) {
        std::lock_guard<std::mutex> holdLock(Voll::Holds().LockFor(hold));
        if (Voll::Holds().Owner(hold) != owner) continue;
        int32_t code = 0;
        try {
            code = HoldActive(hold) ? ReleaseHold(hold) : 0;
        } catch (...) {
            code = -1;
        }
        // [DBGCAM-RELEASE-STALLED] The camera's OFF timed out with the game thread stalled and stays queued, and on
        // stock UE 4.18-5.7 a queued OFF does not turn it off: owed, MonitorLoop sends it again once that one has run.
        if (hold == Grimoire::HOLD_DEBUG_CAMERA && code == Stark::kInvokeTimedOutStillQueued) {
            s_cameraReleaseOwedBy.store(owner);
            LOG_INFO("PipeServer: background client %llu left -- its debug-camera OFF is queued behind a stalled game "
                     "thread; it is sent again once that one has run", (unsigned long long)owner);
        }
        Voll::Holds().SetOwner(hold, Voll::kHoldOwnerNone);
        LOG_INFO("PipeServer: background client %llu left -- its hold %s is released (code %d)",
                 (unsigned long long)owner, hold.c_str(), code);
    }
    std::lock_guard<std::mutex> lock(m_connMutex);
    if (!std::any_of(m_conns.begin(), m_conns.end(), [&](const auto& c) { return c && c->ownerKey == owner; }))
        m_backgroundOwners.erase(owner);
}

void Fern::MonitorLoop() {
  // Allocates while peeking the pipe and formatting logs; a raw thread proc.
  Routine::RunThreadGuarded("PipeServer: MonitorLoop", [&] {
    bool warnedOwedRelease = false;   // one WARN per session, not one per tick
    while (m_running.load()) {
        std::this_thread::sleep_for(std::chrono::milliseconds(200));
        if (!m_running.load()) break;

        // [DBGCAM-RELEASE-STALLED] A no-op unless an AI's camera release is owed. A throw from its reads or its OFF
        // costs one tick, not the disconnect detection below; the record stays set and is tried again.
        Routine::RunTickGuarded("PipeServer: owed debug-camera release", warnedOwedRelease,
                                [] { ServeOwedCameraRelease(); });

        // Snapshot the in-flight connections (keep them alive via shared_ptr for
        // the peek). Only peek while inFlight — the thread is then CPU-bound in
        // DispatchCommand, NOT in ReadFile/WriteFile and NOT closing its handle,
        // so the peek can't race the connection's own I/O or close.
        std::vector<std::shared_ptr<Connection>> inflight;
        {
            std::lock_guard<std::mutex> lock(m_connMutex);
            for (auto& c : m_conns) {
                if (c->inFlight.load(std::memory_order_relaxed)
                    && !c->closed.load(std::memory_order_relaxed)
                    && c->pipe != INVALID_HANDLE_VALUE)
                    inflight.push_back(c);
            }
        }

        for (auto& c : inflight) {
            if (c->closed.load(std::memory_order_relaxed)) continue;
            HANDLE p = c->pipe;
            if (p == INVALID_HANDLE_VALUE) continue;

            // Non-destructive: PeekNamedPipe reads only buffer state. A closed
            // client end surfaces as FALSE + ERROR_BROKEN_PIPE.
            DWORD avail = 0;
            if (!PeekNamedPipe(p, nullptr, 0, nullptr, &avail, nullptr)) {
                DWORD e = GetLastError();
                if (e == ERROR_BROKEN_PIPE || e == ERROR_PIPE_NOT_CONNECTED
                    || e == ERROR_INVALID_HANDLE) {
                    // Global per-command cancel: only the bulk lane runs
                    // cancellable scans, and a fast light command finishes before
                    // a 200ms peek catches it in-flight, so in practice this only
                    // ever fires for a broken bulk scan. The UI must reconnect
                    // BOTH lanes together so g_perCommand is reset (AcceptLoop
                    // firstConn) before the next session's scans.
                    // Record WHICH connection raised this, unconditionally. The
                    // latch is owned by its raisers, so a second
                    // lane dropping while the flag is already set must still be
                    // recorded — otherwise clearing on the first one's exit would
                    // free a cancel the second still needs. Only the LOG stays
                    // once-per-latch: that is a noise concern, not a correctness one.
                    {
                        std::lock_guard<std::mutex> lock(m_connMutex);
                        if (std::find(m_cancelOwners.begin(), m_cancelOwners.end(), c->seq)
                            == m_cancelOwners.end()) {
                            m_cancelOwners.push_back(c->seq);
                        }
                    }
                    if (!Tot::g_perCommand.load(std::memory_order_relaxed)) {
                        LOG_WARN("PipeServer: client gone mid-command (err=%lu) — aborting in-flight op", e);
                    }
                    // The connection that actually broke. Its handler thread is bound to
                    // this flag, so it -- and only it -- aborts promptly.
                    c->cancel.store(true, std::memory_order_relaxed);
                    // And the global, STILL, for every thread no connection owns. (A worker
                    // a handler spawns and joins adopts the handler's binding, Tot::
                    // CancelContextScope, and follows the connection instead.) Dropping this
                    // would silently make the unbound ones uncancellable, which is the
                    // failure Tot.h's t_connCancel note documents at length.
                    // ⚠ A bound thread never reads g_perCommand, so setting it here does
                    // NOT truncate another connection's scans.
                    Tot::RequestPerCommand();
                }
            }
        }
    }
  });
}

// The exe file name of a client process, UTF-8 and bounded, or "?". Query-limited access is enough, and an elevated
// client that refuses even that is still listed by its pid.
static std::string ClientExeName(DWORD pid) {
    if (pid == 0) return "?";
    HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!h) return "?";
    wchar_t path[MAX_PATH * 2] = {};
    DWORD len = static_cast<DWORD>(sizeof(path) / sizeof(path[0]));
    std::string name = "?";
    if (QueryFullProcessImageNameW(h, 0, path, &len)) name = Utf8Helpers::LeafUtf8(path, len);
    CloseHandle(h);
    return Voll::TruncateUtf8(name, Voll::kMaxHolderExeBytes);
}

static long long SteadyNowMs() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count();
}

std::vector<Voll::Holder> Fern::SnapshotHolders(uint64_t selfSeq) {
    // Copy the list under the lock, read each connection outside it: diagMutex is never taken under m_connMutex here.
    std::vector<std::shared_ptr<Connection>> conns;
    {
        std::lock_guard<std::mutex> lock(m_connMutex);
        conns = m_conns;
    }
    const long long now = SteadyNowMs();
    std::vector<Voll::Holder> out;
    out.reserve(conns.size());
    for (const auto& c : conns) {
        Voll::Holder h;
        h.seq = c->seq;
        h.pid = c->clientPid;
        h.exe = c->clientExe;
        h.connectedMs = now - c->connectedMs;
        // The flag first: HandleConnection writes the name and start, then raises it (release), so a holder seen in
        // flight carries that command's name and age, never the previous one's.
        h.inFlight = c->inFlight.load(std::memory_order_acquire);
        long long started;
        {
            std::lock_guard<std::mutex> dlk(c->diagMutex);
            h.lastCmd = c->cmdName;
            started = c->cmdStartMs.load(std::memory_order_relaxed);
        }
        // `now` was read before the loop, so a command begun since is clamped to 0 rather than going negative (or -1,
        // which means "no command yet").
        h.lastCmdAgeMs = started == 0 ? -1 : (std::max)(0LL, now - started);
        h.phase = PhaseKey(c->phase.load(std::memory_order_relaxed));
        h.self = c->seq == selfSeq;
        h.background = c->background.load(std::memory_order_relaxed);
        out.push_back(std::move(h));
    }
    return out;
}

void Fern::AcceptLoop() {
  // The accept thread allocates (Connection, the registry, log formatting). A throw here
  // is std::terminate — and it also silently ends the server, so the guard reports it.
  Routine::RunThreadGuarded("PipeServer: AcceptLoop", [&] {
    // Capacity latch (accept-thread-local; this lambda is the only reader/writer, so a
    // plain bool is race-free). When all kMaxPipeInstances are in use CreateNamedPipe
    // fails with ERROR_PIPE_BUSY every second — the cap doing its job, not a fault. Voll
    // turns that into ONE INFO on entry + ONE on recovery instead of 1,826 ERROR lines an
    // hour that evict real diagnostics ([PIPEBUSY-2026-08-18]). Genuinely unexpected error
    // codes still LOG_ERROR every time, independent of this latch.
    bool atCapacity = false;
    // [PIPE-PER-PROCESS-2026-11-06] The first instance of each Start is checked for who else serves this process's
    // name (Voll::ClassifyFirstInstance). Accept-thread-local, like the latch above.
    bool firstInstance = true;
    bool foreignLogged = false;
    // One instance made, waited on and handed over. False: the server stops.
    auto acceptOne = [&]() -> bool {
        // Create a new pipe instance (multi-instance: up to kMaxPipeInstances
        // concurrent clients, so the UI's interactive + bulk lanes can connect
        // at once). Synchronous handle (no FILE_FLAG_OVERLAPPED) — safe here
        // because each connection is served by exactly ONE thread doing serial
        // read→dispatch→write on its own handle (no same-handle deadlock).
        // PIPE_REJECT_REMOTE_CLIENTS: without it, anyone holding this user's (or an admin's)
        // credentials on ANOTHER machine opens \\host\pipe\UE5DumpBfx_<pid> over SMB and drives a
        // DLL that writes game memory and invokes UFunctions. A local client is never refused
        // by it. The security stays the default (nullptr below), never an explicit "this user"
        // DACL: for an elevated game that would let a non-elevated process in. [PIPE-REJECT-REMOTE]
        HANDLE pipe = CreateNamedPipeW(
            Voll::OwnPipeName().c_str(),
            PIPE_ACCESS_DUPLEX,
            PIPE_TYPE_BYTE | PIPE_READMODE_BYTE | PIPE_WAIT | PIPE_REJECT_REMOTE_CLIENTS,
            kMaxPipeInstances,
            Grimoire::PIPE_BUF_SIZE,
            Grimoire::PIPE_BUF_SIZE,
            0,                          // Default timeout
            nullptr                     // Default security
        );
        // Read at once, on success too: a successful create reports ERROR_ALREADY_EXISTS when the name already had
        // an instance, which the first-instance check below needs.
        const DWORD createErr = GetLastError();

        if (pipe == INVALID_HANDLE_VALUE) {
            DWORD err = createErr;
            switch (Voll::OnCreateFailure(err, atCapacity)) {
                case Voll::AcceptLog::EnterCapacity:
                    // All instances busy — the resource cap doing its job. Say so ONCE;
                    // the 1 s retry below then waits silently for a slot to free. The line
                    // names who holds them: a client that cannot connect cannot ask, and
                    // reads it here (the UI, pipe_client.py). [PIPE-PER-PROCESS-2026-11-06]
                    LOG_INFO("PipeServer: all %lu %s, waiting for a free slot -- %s%s%s",
                             (unsigned long)m_capInForce.load(), Grimoire::PIPE_AT_CAPACITY_TEXT,
                             Utf8Helpers::EncodeUtf16(Voll::OwnPipeName().c_str(), Voll::OwnPipeName().size()).c_str(),
                             Grimoire::PIPE_HOLDERS_TOKEN, Voll::HoldersJson(SnapshotHolders(0)).c_str());
                    break;
                case Voll::AcceptLog::Error:
                    // A genuinely unexpected failure — always surfaced, never suppressed by
                    // the capacity latch (a different errno cannot be hidden behind PIPE_BUSY).
                    LOG_ERROR("PipeServer: CreateNamedPipe failed (err=%lu)", err);
                    break;
                default:
                    break;  // None: already at capacity and announced — stay quiet
            }
            std::this_thread::sleep_for(std::chrono::seconds(1));
            return true;
        }
        // Closed on every way out until a connection takes it: an instance left open is one a client can reach and
        // nobody answers.
        struct Instance {
            HANDLE h;
            ~Instance() { if (h != INVALID_HANDLE_VALUE) CloseHandle(h); }
        } instance{pipe};

        // [PIPE-PER-PROCESS-2026-11-06] Who else serves this process's name? The startup probe defers to a server it
        // can see; this catches two copies of the DLL probing in the same moment, and a name another process created.
        if (firstInstance) {
            ULONG creator = 0;
            if (!GetNamedPipeServerProcessId(pipe, &creator)) creator = 0;
            const std::string name =
                Utf8Helpers::EncodeUtf16(Voll::OwnPipeName().c_str(), Voll::OwnPipeName().size());
            switch (Voll::ClassifyFirstInstance(createErr, static_cast<DWORD>(creator), GetCurrentProcessId())) {
                case Voll::FirstInstance::ForeignCreator:
                    // A client is handed the oldest listening instance, which is the other process's: serving
                    // beside it would split this game's clients between the two. Wait for its instances to go.
                    if (!foreignLogged) {
                        LOG_ERROR("PipeServer: PID %lu created %s before this process did -- not serving it until "
                                  "that process's instances are gone (a client could reach it instead of this game)",
                                  static_cast<unsigned long>(creator), name.c_str());
                        foreignLogged = true;
                    }
                    CloseHandle(std::exchange(instance.h, INVALID_HANDLE_VALUE));   // before the wait: it would keep the name in use
                    std::this_thread::sleep_for(std::chrono::seconds(1));
                    return true;
                case Voll::FirstInstance::SharedInProcess:
                    LOG_WARN("PipeServer: %s already had instances in this process when this server started: a second "
                             "copy of UE5Dumper serves it, or this server's connections from before a restart are "
                             "still closing. A client can reach either.", name.c_str());
                    break;
                default:
                    break;
            }
            if (foreignLogged) LOG_INFO("PipeServer: the other process's instances are gone -- serving %s", name.c_str());
            // The limit in force is the name's first creator's: a create asking for more on a name another copy made
            // succeeds and keeps the old limit. Read it from the handle, so the log says what a
            // client will meet rather than what this build asked for. [PIPE-PER-PROCESS-2026-11-06]
            DWORD inForce = 0;
            if (GetNamedPipeInfo(pipe, nullptr, nullptr, nullptr, &inForce)) {
                m_capInForce.store(inForce);
                if (inForce == kMaxPipeInstances) {
                    LOG_INFO("PipeServer: %s takes %lu clients at once", name.c_str(),
                             static_cast<unsigned long>(inForce));
                } else {
                    LOG_WARN("PipeServer: %s takes %lu clients at once, not this build's %lu: an older copy of "
                             "UE5Dumper in this process created the name", name.c_str(),
                             static_cast<unsigned long>(inForce), static_cast<unsigned long>(kMaxPipeInstances));
                }
            }
            firstInstance = false;
        }

        // Got a listener instance. If we had been at capacity, a slot just freed — say so once.
        if (Voll::OnCreateSuccess(atCapacity) == Voll::AcceptLog::RecoverCapacity) {
            LOG_INFO("PipeServer: a pipe %s, resuming accept -- %s", Grimoire::PIPE_SLOT_FREED_TEXT,
                     Utf8Helpers::EncodeUtf16(Voll::OwnPipeName().c_str(), Voll::OwnPipeName().size()).c_str());
        }

        LOG_INFO("PipeServer: Waiting for client connection...");

        // Wait for a client to connect on this instance.
        const BOOL connected = ConnectNamedPipe(pipe, nullptr);
        const DWORD connectErr = connected ? ERROR_SUCCESS : GetLastError();
        if (!m_running.load()) return false;   // Stop cancelled the wait, or a client came as it stopped
        if (!connected && connectErr == ERROR_NO_DATA) {
            LOG_INFO("PipeServer: a client left before it was served");
            return true;
        }
        if (!connected && connectErr != ERROR_PIPE_CONNECTED) {
            LOG_ERROR("PipeServer: ConnectNamedPipe failed (err=%lu)", connectErr);
            return true;
        }

        // Hand this connected instance to a Connection served on its own thread.
        auto conn = std::make_shared<Connection>();
        conn->pipe = pipe;
        // Who connected, before the connection is registered: every reader that finds it in m_conns sees this.
        // [PIPE-PER-PROCESS-2026-11-06]
        {
            ULONG clientPid = 0;
            if (GetNamedPipeClientProcessId(pipe, &clientPid)) conn->clientPid = clientPid;
            conn->clientExe = ClientExeName(conn->clientPid);
            conn->connectedMs = SteadyNowMs();
        }
        size_t connCount;
        {
            std::lock_guard<std::mutex> lock(m_connMutex);
            // Assign the id HERE, under the lock — never on the connection thread,
            // or two accepts race to the same value.
            conn->seq = ++m_connSeq;
            conn->ownerKey = Voll::ClientOwnerKey(conn->clientPid, conn->seq);
            m_conns.push_back(conn);
            connCount = m_conns.size();
            m_clientConnected = true;
            // On every connect, not only into an empty registry: a lane that dropped while its sibling stays connected
            // would leave the latch set for the life of the process.
            ReevaluatePerCommandCancel();
        }
        // Registered with no thread to serve it, the connection would stay for the life of the process.
        struct Unserved {
            Fern& f;
            const std::shared_ptr<Connection>& conn;
            bool served = false;
            ~Unserved() {
                if (served) return;
                std::lock_guard<std::mutex> lock(f.m_connMutex);
                f.m_conns.erase(std::remove(f.m_conns.begin(), f.m_conns.end(), conn), f.m_conns.end());
                f.m_clientConnected = !f.m_conns.empty();
            }
        } unserved{*this, conn};

        LOG_INFO("PipeServer: Client connected (conns=%zu)", connCount);
        std::thread([this, conn]() {
            Routine::RunThreadGuarded("PipeServer: connection",
                                      [&] { HandleConnection(conn); });
        }).detach();
        unserved.served = true;
        instance.h = INVALID_HANDLE_VALUE;   // the connection's own from here
        return true;
    };
    bool more = true;
    while (more && m_running.load()) {
        // A throw (memory running out, no thread to be had) costs one client its connection, not the game its server.
        if (!Routine::RunThreadGuarded("PipeServer: accept", [&] { more = acceptOne(); }))
            std::this_thread::sleep_for(std::chrono::seconds(1));
    }
    LOG_INFO("PipeServer: AcceptLoop exiting");
  });
}

const char* Fern::PhaseName(Connection::Phase p) {
    switch (p) {
        case Connection::Phase::Reading:         return "parked in ReadFile (waiting for the next command)";
        case Connection::Phase::Dispatching:     return "INSIDE a command (cancel cannot reach it until it returns)";
        case Connection::Phase::Writing:         return "in WriteLine — WriteFile to a client that may have stopped reading";
        case Connection::Phase::StoppingWatches: return "in cleanup, JOINING its watch threads (an I/O cancel on this thread does nothing)";
        case Connection::Phase::Unregistering:   return "in cleanup, unregistering — should be about to leave";
        default:                                 return "done";
    }
}

const char* Fern::PhaseKey(Connection::Phase p) {
    switch (p) {
        case Connection::Phase::Reading:         return "Reading";
        case Connection::Phase::Dispatching:     return "Dispatching";
        case Connection::Phase::Writing:         return "Writing";
        case Connection::Phase::StoppingWatches: return "StoppingWatches";
        case Connection::Phase::Unregistering:   return "Unregistering";
        default:                                 return "Done";
    }
}

/// Stamp the current phase + when it began, for Stop's drain diagnostic only.
void Fern::SetPhase(Connection& conn, Connection::Phase p) {
    conn.phase.store(p, std::memory_order_relaxed);
    conn.phaseStartMs.store(
        std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now().time_since_epoch()).count(),
        std::memory_order_relaxed);
}

Fern::ReadResult Fern::ReadLine(const Connection& conn, std::string& line) {
    line.clear();
    std::string tail;       // the end of a request over the limit, which may name its id
    bool tooLong = false;
    char ch;
    DWORD bytesRead;
    while (Serving(conn)) {
        if (!ReadFile(conn.pipe, &ch, 1, &bytesRead, nullptr) || bytesRead == 0)
            return ReadResult::Ended;   // disconnected, or cancelled
        if (ch == '\n') {
            if (tooLong) {
                line = std::to_string(Voll::RequestIdOfCut(line, tail));
                return ReadResult::TooLong;
            }
            if (!line.empty() && line.back() == '\r') line.pop_back();
            if (line.empty()) continue;   // an empty line asks for nothing
            return ReadResult::Line;
        }
        if (!tooLong && line.size() < Grimoire::PIPE_BUF_SIZE) { line += ch; continue; }
        // Over the limit: what is left is read and thrown away, so the next request starts where a request starts.
        tooLong = true;
        if (tail.size() >= 2 * kCutTailBytes) tail.erase(0, kCutTailBytes);
        tail += ch;
    }
    return ReadResult::Ended;
}

bool Fern::WriteLine(Connection& conn, const std::string& line) {
    // Per-connection write mutex. Every write on a connection comes from its own
    // handler thread (replies, and its watch events), and so does
    // CloseConnOnce, the mutex's other taker: it is uncontended, and keeps a
    // write off a just-closed handle should either ever move to another thread.
    // Writes to OTHER connections use their own mutex, so the two UI lanes never
    // contend.
    std::lock_guard<std::mutex> lock(conn.writeMutex);
    if (conn.closed.load(std::memory_order_relaxed) || conn.pipe == INVALID_HANDLE_VALUE)
        return false;
    // Payload and terminator go out as TWO WriteFile calls rather than through a
    // `line + "\n"` temporary. The temporary would be a full second copy of the
    // serialized response — megabytes on snapshot_chunk / find_instances /
    // list_all_functions, in the GAME process's heap, purely to append one byte.
    //
    // Safe because the pipe is PIPE_TYPE_BYTE | PIPE_READMODE_BYTE (AcceptLoop's
    // CreateNamedPipeW): there are no message boundaries to split, the reader
    // frames on '\n' itself, and every line on a connection -- replies and watch
    // events alike -- is written by its own handler thread, one line at a time, so
    // nothing can come between a payload and its '\n'.
    //
    // Short writes are treated as failures, so a truncated response never looks like a
    // success. A blocking byte-mode pipe writes everything or errors, so this only fires
    // on a genuinely broken connection — which the caller already tears down.
    DWORD written = 0;
    if (!line.empty()) {
        if (!WriteFile(conn.pipe, line.data(), static_cast<DWORD>(line.size()), &written, nullptr)
            || written != static_cast<DWORD>(line.size()))
            return false;
    }
    static const char kNewline = '\n';
    return WriteFile(conn.pipe, &kNewline, 1, &written, nullptr) != 0 && written == 1;
}

// Close a connection's handle exactly once. Called by the connection's OWN
// thread in HandleConnection cleanup (after its watches are stopped), so the
// writeMutex here is uncontended; it still guards against a stray in-flight
// write. Stop() never closes connection handles — it CancelIoEx's them and lets
// each owning thread close its own.
void Fern::CloseConnOnce(Connection& conn) {
    if (conn.closed.exchange(true)) return;
    std::lock_guard<std::mutex> lock(conn.writeMutex);
    if (conn.pipe != INVALID_HANDLE_VALUE) {
        DisconnectNamedPipe(conn.pipe);
        CloseHandle(conn.pipe);
        conn.pipe = INVALID_HANDLE_VALUE;
    }
}

// [PIPE-WALK-DURING-INIT] Refuse nothing; log it. What the read loop reads while an init or
// an apply_rescan holds g_initInProgress is dispatched like anything else; Voll::DuringInitNotes decides which of it
// leaves a line in the pipe log, and why.
extern std::atomic<bool> g_initInProgress;
extern std::atomic<uint32_t> g_initRun;
static Voll::DuringInitNotes s_duringInit;

void Fern::ServeRequests(const std::shared_ptr<Connection>& conn) {
    // Batch-suppress repetitive command logging (e.g. 244 x get_object_list)
    std::string lastCmd;
    int repeatCount = 0;

    auto flushRepeat = [&]() {
        if (repeatCount > 1) {
            Sein::Debug("PIPE:cmd", "PipeServer: ... repeated %dx: %s", repeatCount, lastCmd.c_str());
        }
        repeatCount = 0;
        lastCmd.clear();
    };

    std::string line;
    while (Serving(*conn)) {
        SetPhase(*conn, Connection::Phase::Reading);
        const ReadResult read = ReadLine(*conn, line);
        if (read == ReadResult::Ended) { flushRepeat(); break; }
        if (read == ReadResult::TooLong) {
            Sein::Warn("PIPE:cmd", "PipeServer: a request over %lu bytes was refused", Grimoire::PIPE_BUF_SIZE);
            SetPhase(*conn, Connection::Phase::Writing);
            if (!WriteLine(*conn, Renge::MakeError(std::stoi(line), "Request too long (at most "
                                                   + std::to_string(Grimoire::PIPE_BUF_SIZE) + " bytes)").dump()))
                break;
            continue;
        }

        // The command's name, for the repeat-suppressed log, the diagnostics and pipe_clients. Whatever the client's JSON
        // spacing (Voll::ExtractCmdName).
        const std::string cmd = Voll::ExtractCmdName(line);
        // [PIPE-WALK-DURING-INIT] Noted, never refused: it is dispatched below whatever the note decides.
        if (g_initInProgress.load(std::memory_order_acquire)
            && s_duringInit.Note(cmd, g_initRun.load(std::memory_order_relaxed))) {
            const std::string shown(Voll::DuringInitNotes::Shown(cmd));
            Sein::Info("PIPE:cmd", "PipeServer: %s arrived during an init or rescan apply -- offsets or pointers it read "
                       "may not be final yet", shown.c_str());
        }

        if (cmd == lastCmd && !cmd.empty()) {
            ++repeatCount;
        } else {
            flushRepeat();
            Sein::Debug("PIPE:cmd", "PipeServer: Received: %s", line.c_str());
            lastCmd = cmd;
            repeatCount = 1;
        }

        // Mark in-flight so the monitor can peek THIS connection for a
        // mid-command disconnect (a long bulk scan blocks this thread). inFlight
        // is set only around DispatchCommand (CPU-bound; not touching the pipe),
        // never around ReadLine/WriteLine, so the monitor's peek never races I/O.
        // Time exactly the inFlight window. That span is the CPU-bound,
        // pipe-free stretch during which this connection's dispatcher is
        // unavailable to any other command — i.e. precisely the head-of-line
        // blocking docs/multipipe-eval.md blames for UI lag. See Sense.h.
        // Record WHICH command, and when, BEFORE raising inFlight: a reader that sees the
        // command in flight (Stop's drain diagnostic, pipe_clients) must see its name,
        // not the previous command's. The name and its start are one pair, written under
        // diagMutex and read under it, so neither comes with the other command's. `cmd` is
        // already parsed above for the repeat-suppression, so this costs one small string
        // copy per command.
        {
            std::lock_guard<std::mutex> dlk(conn->diagMutex);
            conn->cmdName = cmd;
            conn->cmdStartMs.store(
                std::chrono::duration_cast<std::chrono::milliseconds>(
                    std::chrono::steady_clock::now().time_since_epoch()).count(),
                std::memory_order_relaxed);
        }
        conn->inFlight.store(true, std::memory_order_release);
        SetPhase(*conn, Connection::Phase::Dispatching);
        // QPC, not GetTickCount64: its ~15.6 ms granularity floors every sub-tick
        // dispatch to 0, so a total reads as an artefact of which calls straddled a
        // tick, not a measurement. Most pipe commands sit far below that granularity.
        const uint64_t dispatchStart = Sense::NowTicks();
        std::string response = DispatchCommand(conn, line);
        const uint64_t dispatchUs = Sense::TicksToUs(Sense::NowTicks() - dispatchStart);
        conn->inFlight.store(false, std::memory_order_relaxed);
        Sense::RecordDispatch(cmd.empty() ? std::string("(unparsed)") : cmd, dispatchUs);

        // This connection's watch samples go out here, on its own thread, ahead of the reply, so a client collects
        // them while it waits for that reply. The sampling threads never touch the pipe (Kanne.h).
        SetPhase(*conn, Connection::Phase::Writing);
        FlushWatchEvents(*conn);

        if (!response.empty()) {
            SetPhase(*conn, Connection::Phase::Writing);
            if (!WriteLine(*conn, response)) {
                flushRepeat();
                Sein::Error("PIPE:cmd", "PipeServer: Failed to write response");
                break;
            }
        }
    }
}

void Fern::HandleConnection(std::shared_ptr<Connection> conn) {
    // Bind THIS thread to THIS connection's cancel flag for the whole handler, teardown
    // included. Safe by ownership: `conn` is a by-value shared_ptr (the accept thread
    // passes it that way at Fern.cpp `Fern::AcceptLoop`), so &conn->cancel cannot dangle while bound.
    // From here on Tot::Requested() on this thread answers for this connection ALONE --
    // a foreign client's death does not truncate this one's scans.
    Tot::ConnectionCancelScope cancelScope(&conn->cancel);

    // Publish a real handle to THIS thread so Stop can cancel the synchronous ReadFile
    // it will spend almost all its life parked in. GetCurrentThread() is a pseudo-handle
    // that always means "the calling thread", so it is useless to anyone else -- it has
    // to be duplicated into a genuine one. Closed in the cleanup below.
    {
        HANDLE dup = nullptr;
        if (DuplicateHandle(GetCurrentProcess(), GetCurrentThread(),
                            GetCurrentProcess(), &dup,
                            THREAD_TERMINATE, FALSE, DUPLICATE_SAME_ACCESS)) {
            conn->servingThread.store(dup, std::memory_order_release);
        } else {
            Sein::Warn("PIPE:cmd", "PipeServer: could not duplicate serving-thread handle "
                       "(err=%lu) — this connection cannot be woken out of ReadFile on Stop",
                       GetLastError());
        }
    }

    // Guarded here, not only around the thread: whatever ends the requests, the cleanup below runs. Without it the
    // connection would stay registered, its pipe open and what its client holds on.
    Routine::RunThreadGuarded("PipeServer: requests", [&] { ServeRequests(conn); });
    conn->inFlight.store(false, std::memory_order_relaxed);

    // Connection cleanup. Stop THIS connection's watches first (their threads
    // hold only their sample slots, so this ends them before the connection
    // goes), then unregister and close our own handle, then drop this
    // connection's scan sessions and release what this client process turned
    // on. Only caches and diagnostics wait for the LAST connection.
    SetPhase(*conn, Connection::Phase::StoppingWatches);
    StopWatchesForConnection(conn->seq);

    SetPhase(*conn, Connection::Phase::Unregistering);
    bool last;
    std::optional<TeardownCount> teardown;
    {
        std::lock_guard<std::mutex> lock(m_connMutex);
        // Counted in before the erase and out when `teardown` goes, a throw included: Stop's drain sees the registry
        // empty the moment this erase lands, and must also wait for what this teardown still does.
        teardown.emplace(*this);
        auto it = std::find(m_conns.begin(), m_conns.end(), conn);
        if (it != m_conns.end()) m_conns.erase(it);
        last = m_conns.empty();
        m_clientConnected = !m_conns.empty();
        // Safe to clear here: this runs strictly AFTER the handler returned, so an
        // orphaned scan on this connection has already unwound and can no longer
        // need the cancel it raised.
        ReevaluatePerCommandCancel();
    }

    CloseConnOnce(*conn);

    // Release the duplicated thread handle. Exchange first so Stop, which reads it
    // under m_connMutex, can never see a handle this thread has already closed --
    // and by here we are past the erase from m_conns, so Stop cannot be iterating us.
    if (HANDLE th = conn->servingThread.exchange(nullptr, std::memory_order_acq_rel))
        CloseHandle(th);

    // This connection's scan sessions go with it: no other connection can reach them (Radar's owner). Whoever stays
    // connected keeps theirs. [PIPE-PER-PROCESS-2026-11-06]
    const size_t valueSessions = Radar::SessionManager::Instance().DropOwner(conn->seq);
    const size_t groupSessions = Radar::GroupSessionManager::Instance().DropOwner(conn->seq);
    if (valueSessions || groupSessions)
        LOG_INFO("PipeServer: connection #%llu left -- %zu value / %zu group scan session(s) dropped",
                 (unsigned long long)conn->seq, valueSessions, groupSessions);

    // What this client process turned on goes with its last connection, and nothing else does: See-through that CE's
    // record or another client still claims stays on, a LiveFuncs recording another client started keeps running, and
    // neither keeps running for nobody once its last owner is gone. [PIPE-PER-PROCESS-2026-11-06]
    ReleaseOwnedBy(conn->ownerKey);

    if (last) {
        Sense::Reset();   // restart diagnostics so the next session's numbers are its own
        // Ubel's per-UObject name cache is keyed by a raw address the engine recycles,
        // so a UI reconnect is a full reset, like every other per-session resource.
        //
        // The IN-SESSION case (a level change while connected) is handled elsewhere:
        // Ubel::GetName revalidates every hit against the FName bytes the cached string
        // was decoded from. An (InternalIndex, SerialNumber) witness would not do — UE
        // zeroes SerialNumber in FreeUObjectIndex and allocates it lazily on weak-pointer
        // creation, so most objects carry 0 for life and a stale (i, 0) matches a
        // recycled (i, 0). See Ubel::NameWitness.
        //
        // So this call earns its place on growth — one entry per GObjects slot ever
        // named — plus a Serie::Init re-run, which the per-entry witness cannot see.
        // Cost is a lazy repopulate on the next connect, which is what every other line
        // in this block already accepts.
        Ubel::ClearNameCache();
    }

    teardown.reset();   // counted out, and Stop's drain told
    LOG_INFO("PipeServer: Client disconnected");
}

// (Watch events are written by their own connection's handler [PIPE-PER-PROCESS-2026-11-06]; see FlushWatchEvents
// below.)

// ============================================================
// FillPointerSnapshot — Populate a JSON object with the engine pointer state
// (GObjects/GNames/GWorld + scan metadata + per-game settings).
//
// Shared by CMD_GET_POINTERS and CMD_SCAN_STATUS (completion), so the two paths
// cannot drift: after a fresh scan the UI consumes scan_status, not get_pointers,
// so a key added to only one would show defaults instead of the real values until
// a manual re-fetch.
// ============================================================
static void FillPointerSnapshot(json& data) {
    extern uintptr_t   g_cachedGObjects;
    extern uintptr_t   g_cachedGNames;
    extern uintptr_t   g_cachedGWorld;
    extern uintptr_t   g_cachedSparseDelegates;
    extern uint32_t    g_cachedUEVersion;
    extern bool        g_cachedVersionDetected;
    extern bool        g_cachedIsUserOverride;
    extern bool        g_cachedIsLowConfidence;
    extern bool        g_cachedAutoPending;
    extern bool        g_cachedVersionTooOld;
    extern bool        g_cachedUObjectHeadShifted;
    extern const char* g_cachedPublisherThumbprint;
    extern const char* g_cachedGObjectsMethod;
    extern const char* g_cachedGNamesMethod;
    extern const char* g_cachedGWorldMethod;
    extern const char* g_cachedSparseDelegatesMethod;
    extern char        g_cachedPeHash[17];
    extern const char* g_cachedGObjectsPatternId;
    extern const char* g_cachedGNamesPatternId;
    extern int         g_cachedGObjectsAdjustment;
    extern int         g_cachedGNamesAdjustment;
    extern const char* g_cachedGWorldPatternId;
    extern const char* g_cachedSparseDelegatesPatternId;
    extern int         g_cachedGObjectsTried, g_cachedGObjectsHit;
    extern int         g_cachedGNamesTried,   g_cachedGNamesHit;
    extern int         g_cachedGWorldTried,   g_cachedGWorldHit;
    extern uintptr_t   g_cachedGObjectsScanAddr;
    extern uintptr_t   g_cachedGNamesScanAddr;
    extern uintptr_t   g_cachedGWorldScanAddr;
    extern uintptr_t   g_cachedSparseDelegatesScanAddr;
    extern const char* g_cachedGWorldAob;
    extern int         g_cachedGWorldAobPos;
    extern int         g_cachedGWorldAobLen;
    extern const char* g_cachedGWorldExport;
    extern const char* g_cachedGObjectsExport;
    extern uintptr_t   g_cachedGEngine;
    extern const char* g_cachedGEngineMethod;
    extern const char* g_cachedGEnginePatternId;
    extern uintptr_t   g_cachedGEngineScanAddr;
    extern const char* g_cachedGEngineAob;
    extern int         g_cachedGEngineAobPos;
    extern int         g_cachedGEngineAobLen;
    extern const char* g_cachedGEngineExport;

    data["gobjects"]             = Renge::AddrToStr(g_cachedGObjects);
    data["gnames"]               = Renge::AddrToStr(g_cachedGNames);
    data["gworld"]               = Renge::AddrToStr(g_cachedGWorld);
    data["sparse_delegates"]     = Renge::AddrToStr(g_cachedSparseDelegates);
    data["ue_version"]           = g_cachedUEVersion;
    data["version_detected"]     = g_cachedVersionDetected;
    data["is_user_override"]     = g_cachedIsUserOverride;
    data["is_low_confidence"]    = g_cachedIsLowConfidence;
    // [UE-OVERRIDE-HINT-AUTO] On every snapshot, so a UI that reconnects mid-session still says Auto waits for the
    // next launch rather than offering the override's version back as the choice.
    data["auto_pending"]         = g_cachedAutoPending;
    // [OVERRIDE-REVIEW2-LOWS] Judged on every snapshot, not latched here, so the panel's note follows Auto, a new
    // override and a structural raise of the one in force.
    data["override_contradicted"] = Ubel::OverrideInForceContradicted(g_cachedUEVersion, g_cachedIsUserOverride);
    data["is_version_too_old"]   = g_cachedVersionTooOld;
    data["is_uobject_head_shifted"] = g_cachedUObjectHeadShifted;
    // build_number: compile-time DLL build (e.g. 648). Also emitted on the
    // init response; surfacing it on every snapshot lets the UI's
    // get_pointers refreshes preserve the value across panel state rebuilds.
    data["build_number"]         = BuildStamp::BuildNumber();
    data["publisher_thumbprint"] = g_cachedPublisherThumbprint ? g_cachedPublisherThumbprint : "";
    data["object_count"]         = Aura::GetCount();
    // FUObjectItem layout (so the UI can flag the *** UNVERIFIED *** UE5.7+ packed mode).
    //   classic    — UObject* at item+0x00  (UE4.x..UE5.6)
    //   unpacked57 — UObject* at item+0x08  (UE5.7+ reordered, direct ptr)
    //   packed57   — UObject* reconstructed from two split fields (UNVERIFIED)
    data["item_packed"]          = Aura::IsPacked();
    data["item_obj_offset"]      = Aura::GetItemObjOffset();
    data["item_size"]            = Aura::GetItemSize();
    data["item_layout_mode"]     = Aura::IsPacked() ? "packed57"
                                   : (Aura::GetItemObjOffset() != 0 ? "unpacked57" : "classic");
    // [W4-STRIDE-TENTATIVE] The stride VERDICT, orthogonal to the layout mode above.
    data["item_detect"]           = Aura::GetItemDetect();
    data["item_detect_validated"] = Aura::GetItemDetectValidated();
    data["item_detect_probes"]    = Aura::GetItemDetectProbes();
    data["gobjects_method"]         = g_cachedGObjectsMethod;
    data["gnames_method"]           = g_cachedGNamesMethod;
    data["gworld_method"]           = g_cachedGWorldMethod;
    data["sparse_delegates_method"] = g_cachedSparseDelegatesMethod;

    data["pe_hash"]                     = g_cachedPeHash;
    data["gobjects_pattern_id"]         = g_cachedGObjectsPatternId        ? g_cachedGObjectsPatternId        : "";
    data["gnames_pattern_id"]           = g_cachedGNamesPatternId          ? g_cachedGNamesPatternId          : "";
    // [AOBM-GWORLD-GENAOB] The winning RIP signature's adjustment, for a symbol script that adds it back.
    data["gobjects_adjustment"]         = g_cachedGObjectsAdjustment;
    data["gnames_adjustment"]           = g_cachedGNamesAdjustment;
    data["gworld_pattern_id"]           = g_cachedGWorldPatternId          ? g_cachedGWorldPatternId          : "";
    data["sparse_delegates_pattern_id"] = g_cachedSparseDelegatesPatternId ? g_cachedSparseDelegatesPatternId : "";
    json scanStats;
    scanStats["gobjects_tried"] = g_cachedGObjectsTried;
    scanStats["gobjects_hit"]   = g_cachedGObjectsHit;
    scanStats["gnames_tried"]   = g_cachedGNamesTried;
    scanStats["gnames_hit"]     = g_cachedGNamesHit;
    scanStats["gworld_tried"]   = g_cachedGWorldTried;
    scanStats["gworld_hit"]     = g_cachedGWorldHit;
    data["scan_stats"] = scanStats;

    data["gobjects_scan_addr"]         = Renge::AddrToStr(g_cachedGObjectsScanAddr);
    data["gnames_scan_addr"]           = Renge::AddrToStr(g_cachedGNamesScanAddr);
    data["gworld_scan_addr"]           = Renge::AddrToStr(g_cachedGWorldScanAddr);
    data["sparse_delegates_scan_addr"] = Renge::AddrToStr(g_cachedSparseDelegatesScanAddr);

    data["gworld_aob"]     = g_cachedGWorldAob ? g_cachedGWorldAob : "";
    data["gworld_aob_pos"] = g_cachedGWorldAobPos;
    data["gworld_aob_len"] = g_cachedGWorldAobLen;
    // [AOBM-EXPORT-GWORLD-AOB] A symbol-export winner's MSVC name, "" otherwise: the restart-stable anchor when
    // there is no AOB triple.
    data["gworld_export"]  = g_cachedGWorldExport ? g_cachedGWorldExport : "";
    data["gobjects_export"] = g_cachedGObjectsExport ? g_cachedGObjectsExport : "";   // [AOBM-EXPORT-SYM-REST]

    // &GEngine (the slot, not the object). Empty aob == no AOB hit, in which case the UI
    // must treat a GameEngine-rooted export the way it treats a recovered GWorld: address
    // only, no restart-proof CE symbol.
    data["gengine"]            = Renge::AddrToStr(g_cachedGEngine);
    data["gengine_method"]     = g_cachedGEngineMethod    ? g_cachedGEngineMethod    : "not_found";
    data["gengine_pattern_id"] = g_cachedGEnginePatternId ? g_cachedGEnginePatternId : "";
    data["gengine_scan_addr"]  = Renge::AddrToStr(g_cachedGEngineScanAddr);
    data["gengine_aob"]        = g_cachedGEngineAob ? g_cachedGEngineAob : "";
    data["gengine_aob_pos"]    = g_cachedGEngineAobPos;
    data["gengine_aob_len"]    = g_cachedGEngineAobLen;
    data["gengine_export"]     = g_cachedGEngineExport ? g_cachedGEngineExport : "";

    data["invoke_timeout_ms"] = Stark::GetInvokeTimeoutMs();

    uintptr_t moduleBase = Macht::GetModuleBase(nullptr);
    data["module_base"] = Renge::AddrToStr(moduleBase);
    wchar_t moduleNameW[MAX_PATH] = {};
    GetModuleFileNameW(reinterpret_cast<HMODULE>(moduleBase), moduleNameW, MAX_PATH);
    // [PATH-MODULE-NAME-UTF8] The real name, as UTF-8: the UI keys the confirmed-working proxy, the teleport library
    // and its log folder on it, so it must be a name a file has. The UI derives CE's own (ANSI) view of the name
    // itself for anything it hands to Cheat Engine.
    data["module_name"] = Utf8Helpers::LeafUtf8(moduleNameW, wcslen(moduleNameW));
    // Which process answered. The pipe name carries the pid [PIPE-PER-PROCESS-2026-11-06], and
    // the UI compares the two after it connects: a process that created another game's name
    // first would otherwise answer for it unnoticed.
    data["pid"] = static_cast<uint32_t>(GetCurrentProcessId());

    // load_mode: how the dumper got into this process, from THIS module's own file
    // name (g_hDllModule). "proxy:version.dll" | "proxy:dinput8.dll" | "proxy:dxgi.dll" | "proxy:winmm.dll"
    // (the OS-loaded proxy — the mutex winner, correct even when 2 proxies coexist) /
    // "injected" (UE5Dumper.dll via CreateRemoteThread or CE .CT) / "loaded:<name>" /
    // "unknown". The UI folds a proxy load into per-game "confirmed-working" LKG.
    {
        std::string selfName;
        wchar_t selfPathW[MAX_PATH] = {};
        if (g_hDllModule && GetModuleFileNameW(g_hDllModule, selfPathW, MAX_PATH)) {
            std::wstring selfPath(selfPathW);
            auto ss = selfPath.find_last_of(L"\\/");
            std::wstring selfFile = (ss != std::wstring::npos) ? selfPath.substr(ss + 1) : selfPath;
            // [PATH-MODULE-NAME-UTF8] Lower-cased, then UTF-8: the proxy names it is compared with are ASCII, and a
            // "loaded:<name>" report carries the real name.
            for (wchar_t& wc : selfFile) wc = static_cast<wchar_t>(towlower(wc));
            selfName = Utf8Helpers::EncodeUtf16(selfFile.c_str(), selfFile.size());
        }
        std::string loadMode;
        // [W1-WINMM-LOADMODE] Every proxy we ship (Methode.cpp's kProxyDllNames; InvokeScriptTests pins the
        // symmetry): one missing here reads "loaded:<name>" and never earns a confirmed-proxy record.
        if (selfName == "version.dll" || selfName == "dinput8.dll" || selfName == "dxgi.dll"
            || selfName == "winmm.dll")
            loadMode = "proxy:" + selfName;
        else if (selfName == "ue5dumper.dll")
            loadMode = "injected";
        else if (!selfName.empty())
            loadMode = "loaded:" + selfName;
        else
            loadMode = "unknown";
        data["load_mode"] = loadMode;
    }

    // Per-launch session token: the game process's creation time (FILETIME,
    // 100ns intervals since 1601, hi:lo packed → hex). Unique per launch even
    // when the EXE loads at a CONSTANT base (no effective ASLR, e.g. SEED) —
    // module_base alone could NOT distinguish launches on such games, so the
    // Snapshot/SPC stale-session gate (PeHash-CreationTime) folds this in. The
    // DLL runs in-process, so GetCurrentProcess() is the game.
    FILETIME ftCreate{}, ftExit{}, ftKernel{}, ftUser{};
    std::string creationTimeHex = "0";
    if (GetProcessTimes(GetCurrentProcess(), &ftCreate, &ftExit, &ftKernel, &ftUser)) {
        ULARGE_INTEGER ct{};
        ct.LowPart  = ftCreate.dwLowDateTime;
        ct.HighPart = ftCreate.dwHighDateTime;
        std::ostringstream ctOss;
        ctOss << std::hex << std::uppercase << ct.QuadPart;
        creationTimeHex = ctOss.str();
    }
    data["process_creation_time"] = creationTimeHex;
}

// ============================================================
// SerializeField — Convert a LiveFieldValue to JSON.
// Shared by walk_instance and walk_datatable_rows handlers.
//
// `lean` omits the keys a CE XML export provably never reads — see the LEAN
// contract on EncodeInstanceWalkToJson below. It only ever REMOVES keys; every
// key it still emits is byte-identical to the full shape, which is what makes
// "lean and full produce the same XML" testable rather than hoped for.
// ============================================================
// [W4-RELATED-STOPS] Why a Related Objects walk stopped short, one key per cause (additive: no contract bump). One
// encoder, so every reply built on that walk states its stops in the same shape.
static json RelatedStopsJson(const Aura::RelatedObjectsStats& stops) {
    json j;
    j["result_cap_hit"] = stops.resultCapHit;
    j["owned_cap_hit"]  = stops.ownedCapHit;
    j["visit_cap_hit"]  = stops.visitCapHit;
    j["deadline_hit"]   = stops.deadlineHit;
    j["cancelled"]      = stops.cancelled;
    j["max_results"]    = stops.maxResults;
    j["max_owned"]      = stops.maxOwnedSubs;
    j["max_visited"]    = stops.maxVisited;
    j["deadline_ms"]    = stops.deadlineMs;
    return j;
}

static json SerializeField(const Ubel::LiveFieldValue& fv, bool lean = false) {
    json fj;
    fj["name"]   = fv.name;
    fj["type"]   = fv.typeName;
    fj["offset"] = fv.offset;
    fj["size"]   = fv.size;

    // hex/value are the single biggest droppable pair: a CE record is
    // structural (description + offset + CE type), so
    // the live VALUE never reaches the XML.
    if (!lean && !fv.hexValue.empty())    fj["hex"]   = fv.hexValue;
    if (!lean && !fv.typedValue.empty())  fj["value"] = fv.typedValue;
    Renge::PutFieldOrigin(fj, fv.guessed, fv.synthetic);

    // ObjectProperty: pointer info
    if (fv.ptrValue != 0) {
        fj["ptr"]       = Renge::AddrToStr(fv.ptrValue);
        // ptr_name is display-only; the export labels a pointer leaf with the
        // pointed-to CLASS, never its object name.
        if (!lean)
            fj["ptr_name"]  = fv.ptrName;
        fj["ptr_class"] = fv.ptrClassName;
        if (fv.ptrClassAddr)
            fj["ptr_class_addr"] = Renge::AddrToStr(fv.ptrClassAddr);
        if (fv.ptrViaHandle)
            fj["ptr_via_handle"] = true;   // [CEXML-HANDLE-HOP] the UI's LiveFieldValue.PtrViaHandle
    }

    // BoolProperty: bit field info
    if (fv.boolBitIndex >= 0) {
        fj["bool_bit"] = fv.boolBitIndex;
        // mask + byte offset are CSX-only (description text / Binary bit leaf).
        if (!lean) {
            fj["bool_mask"] = fv.boolFieldMask;
            fj["bool_byte_offset"] = fv.boolByteOffset;
        }
    }
    // [A3-BOOL-NATIVE-NOWRITE] A native (whole-byte) bool. ADDITIVE and pipe-only, like bool_bit:
    // emitted only when true, so older UIs and CSX are unaffected and no contract bump applies.
    // Without it the UI cannot tell a native bool (write 0x01 / 0x00) from an unresolved packed
    // one (must refuse) — both would arrive as "no mask".
    if (fv.boolNative) fj["bool_native"] = true;

    // UE 5.3+ access-detector pad. Emitted only when NON-ZERO, so a Shipping title's wire is
    // unchanged and an older UI simply never sees the key. ⛔ An exporter that ignores it emits
    // `Offsets=[0]` at the detector instead of at InvocationList::Data — a CE record pointing at
    // address 0 on any checked build. Sent rather than re-derived downstream: see the note on
    // LiveFieldValue::delegatePad.
    //
    // ⛔⛔ THIS BLOCK MUST STAY OUTSIDE `if (fv.arrayCount >= 0)`. WalkInstance's MulticastInline
    // branch (Ubel.cpp) reports an invocation list, so `arrayCount >= 0` there; but its scalar
    // `DelegateProperty` branch (Ubel.cpp) sets `fv.delegatePad` with NO invocation list, so
    // `arrayCount` stays -1 ("not an array", Ubel.h `LiveFieldValue`) and an emission inside
    // that gate would never run for it — `CeXmlExportService.CeOffset` would then add 0 for a
    // scalar DelegateProperty, precisely the "record pointing at address 0" above.
    // ⚠ `CeXmlDelegatePadTests` cannot see this: it constructs `LiveFieldValue` in C# with
    // `DelegatePad` already set, so it never crosses DLL -> wire -> C#.
    // ⛔ Do NOT also set this for an ARRAY of delegates (or a sparse one): the pad is
    // per-ELEMENT, inside the array data, while a CE offset built from it is added to the FIELD
    // offset (the TArray header). Array consumers get the per-ELEMENT `array_elem_delegate_pad`
    // below instead [A4-DELEGATE-ARRAY-PAD]; a sparse delegate's storage is not at the field offset at all.
    if (fv.delegatePad > 0)
        fj["delegate_pad"] = fv.delegatePad;

    // ArrayProperty: element count + inner type info + inline elements
    if (fv.arrayCount >= 0) {
        fj["count"] = fv.arrayCount;
        if (fv.arrayDataAddr != 0)
            fj["array_data_addr"] = Renge::AddrToStr(fv.arrayDataAddr);
        if (!fv.arrayInnerType.empty()) {
            fj["array_inner_type"] = fv.arrayInnerType;
            if (fv.arrayElemSize > 0)
                fj["array_elem_size"] = fv.arrayElemSize;
            // [A4-DELEGATE-ARRAY-PAD] The per-ELEMENT detector pad of a TArray<FScriptDelegate>. Additive, and only
            // when non-zero, so a Shipping title's wire is unchanged.
            if (fv.arrayElemDelegatePad > 0)
                fj["array_elem_delegate_pad"] = fv.arrayElemDelegatePad;
            if (!fv.arrayInnerStructType.empty())
                fj["array_struct_type"] = fv.arrayInnerStructType;
            if (fv.arrayInnerStructAddr != 0)
                fj["array_struct_class_addr"] = Renge::AddrToStr(fv.arrayInnerStructAddr);
            // Layout metadata for soft arrays — lets exporters lay out
            // per-element FName leaves at FSoftObjectPath sub-offsets.
            if (fv.softArrayFNameSize > 0) {
                fj["soft_fname_size"] = fv.softArrayFNameSize;
                fj["soft_top_level_asset_path"] = fv.softArrayIsTopLevelAssetPath;
                // The path is at +0x10 only up to UE 5.2; 5.3 deleted the
                // TPersistentObjectPtr tag and it moved to +0x08.
                fj["soft_path_offset"] = fv.softArrayPathOffset;
            }
        }
        // array_inner_addr is the Inner FProperty* handle for a follow-up
        // read_array_elements call — no exporter reads it.
        if (!lean && fv.arrayInnerFFieldAddr != 0)
            fj["array_inner_addr"] = Renge::AddrToStr(fv.arrayInnerFFieldAddr);
        // Inline element values (scalar or pointer)
        if (!fv.arrayElements.empty()) {
            json elems = json::array();
            for (const auto& e : fv.arrayElements) {
                json ej;
                ej["i"] = e.index;
                ej["v"] = e.value;
                // Per-element raw hex: a large key the CE XML export never reads,
                // so lean drops it. Element LABELS come from "v".
                if (!lean) ej["h"] = e.hex;
                if (!e.enumName.empty())
                    ej["en"] = e.enumName;
                if (e.rawIntValue != 0 || !e.enumName.empty())
                    ej["rv"] = e.rawIntValue;
                // Pointer element fields
                if (e.ptrAddr != 0) {
                    ej["pa"] = Renge::AddrToStr(e.ptrAddr);
                    if (!lean) ej["pn"] = e.ptrName;   // display-only, as above
                    ej["pc"] = e.ptrClassName;
                }
                // Struct sub-fields
                if (!e.structFields.empty()) {
                    json sfs = json::array();
                    for (const auto& sf : e.structFields) {
                        // "v" (the sub-field's VALUE) is display-only: a CE
                        // sub-leaf is built from n/t/o/s.
                        json sfj = lean
                            ? json{{"n", sf.name}, {"t", sf.typeName},
                                   {"o", sf.offset}, {"s", sf.size}}
                            : json{{"n", sf.name}, {"t", sf.typeName},
                                   {"o", sf.offset}, {"s", sf.size}, {"v", sf.value}};
                        // Pointer resolution for ObjectProperty sub-fields
                        if (sf.ptrAddr != 0) {
                            sfj["pa"] = Renge::AddrToStr(sf.ptrAddr);
                            sfj["pn"] = sf.ptrName;
                            sfj["pc"] = sf.ptrClassName;
                            sfj["pca"] = Renge::AddrToStr(sf.ptrClassAddr);
                        }
                        sfs.push_back(sfj);
                    }
                    ej["sf"] = sfs;
                }
                elems.push_back(ej);
            }
            fj["elements"] = elems;
        }

        // CE DropDownList: full enum entries for this array field. [CEXPORT-ENUMNAMES-NOTE] The UEnum's address goes
        // out without them too: under [P1-ENUMNAMES]'s latch the entries are empty, and the address is then the
        // only sign the array holds an enum. Every UI reader requires entries before it builds a dropdown.
        if (fv.arrayEnumAddr != 0) {
            fj["enum_addr"] = Renge::AddrToStr(fv.arrayEnumAddr);
            if (!fv.arrayEnumEntries.empty()) {
                json entries = json::array();
                for (const auto& ee : fv.arrayEnumEntries)
                    entries.push_back({{"v", ee.value}, {"n", ee.name}});
                fj["enum_entries"] = entries;
            }
        }
    }

    // MapProperty: key/value type info + inline elements
    if (fv.mapCount >= 0) {
        fj["map_count"]      = fv.mapCount;
        fj["map_key_type"]   = fv.mapKeyType;
        fj["map_value_type"] = fv.mapValueType;
        fj["map_key_size"]   = fv.mapKeySize;
        fj["map_value_size"] = fv.mapValueSize;
        if (fv.mapValueOffset != 0)
            fj["map_value_offset"] = fv.mapValueOffset;
        // The stride this walk used. The UI cannot derive it — the formula needs
        // alignof(Key)/alignof(Value), which never cross the wire — so it must be
        // told, or it re-implements the formula and drifts.
        if (fv.mapStride != 0)
            fj["map_stride"] = fv.mapStride;
        if (fv.mapDataAddr != 0)
            fj["map_data_addr"] = Renge::AddrToStr(fv.mapDataAddr);
        if (fv.mapKeyStructAddr != 0) {
            fj["map_key_struct_addr"] = Renge::AddrToStr(fv.mapKeyStructAddr);
            fj["map_key_struct_type"] = fv.mapKeyStructType;
        }
        if (fv.mapValueStructAddr != 0) {
            fj["map_value_struct_addr"] = Renge::AddrToStr(fv.mapValueStructAddr);
            fj["map_value_struct_type"] = fv.mapValueStructType;
        }
        if (!fv.containerElements.empty()) {
            json elems = json::array();
            for (const auto& e : fv.containerElements) {
                json ej;
                ej["i"] = e.index;
                ej["k"] = e.key;
                ej["v"] = e.value;
                // kh is display-only; vh is NOT (the export parses it as a
                // little-endian int for the value DropDownList).
                if (!lean && !e.keyHex.empty()) ej["kh"] = e.keyHex;
                if (!e.valueHex.empty()) ej["vh"] = e.valueHex;
                if (!e.keyPtrName.empty())   ej["kn"] = e.keyPtrName;
                if (e.keyPtrAddr != 0)       ej["ka"] = Renge::AddrToStr(e.keyPtrAddr);
                if (!e.keyPtrClassName.empty()) ej["kc"] = e.keyPtrClassName;
                if (!e.valuePtrName.empty()) ej["vn"] = e.valuePtrName;
                if (e.valuePtrAddr != 0)     ej["va"] = Renge::AddrToStr(e.valuePtrAddr);
                if (!e.valuePtrClassName.empty()) ej["vc"] = e.valuePtrClassName;
                elems.push_back(ej);
            }
            fj["map_elements"] = elems;
        }
    }

    // SetProperty: element type info + inline elements
    if (fv.setCount >= 0) {
        fj["set_count"]     = fv.setCount;
        fj["set_elem_type"] = fv.setElemType;
        fj["set_elem_size"] = fv.setElemSize;
        if (fv.setStride != 0)
            fj["set_stride"] = fv.setStride;   // see map_stride above
        if (fv.setDataAddr != 0)
            fj["set_data_addr"] = Renge::AddrToStr(fv.setDataAddr);
        if (fv.setElemStructAddr != 0) {
            fj["set_elem_struct_addr"] = Renge::AddrToStr(fv.setElemStructAddr);
            fj["set_elem_struct_type"] = fv.setElemStructType;
        }
        if (!fv.containerElements.empty()) {
            json elems = json::array();
            for (const auto& e : fv.containerElements) {
                json ej;
                ej["i"] = e.index;
                ej["k"] = e.key;
                if (!lean && !e.keyHex.empty()) ej["kh"] = e.keyHex;   // display-only
                if (!e.keyPtrName.empty()) ej["kn"] = e.keyPtrName;
                if (e.keyPtrAddr != 0)    ej["ka"] = Renge::AddrToStr(e.keyPtrAddr);
                if (!e.keyPtrClassName.empty()) ej["kc"] = e.keyPtrClassName;
                elems.push_back(ej);
            }
            fj["set_elements"] = elems;
        }
    }

    // StructProperty: inner struct info
    if (fv.structDataAddr != 0) {
        fj["struct_data_addr"]  = Renge::AddrToStr(fv.structDataAddr);
        fj["struct_class_addr"] = Renge::AddrToStr(fv.structClassAddr);
        fj["struct_type"]       = fv.structTypeName;
    }

    // EnumProperty / ByteProperty-with-enum: resolved name, value, and full entries.
    // The resolved name/value are display-only — the export's DropDownList is
    // built from enum_entries + enum_addr, which lean keeps.
    if (!lean && !fv.enumName.empty()) {
        fj["enum_name"]  = fv.enumName;
        fj["enum_value"] = fv.enumValue;
    }
    // [CEXPORT-ENUMNAMES-NOTE] The address without the entries too, as for an array above: a TEnumAsByte field
    // otherwise arrives under the latch as a plain ByteProperty.
    if (fv.enumAddr != 0) {
        fj["enum_addr"] = Renge::AddrToStr(fv.enumAddr);
        if (!fv.enumEntries.empty()) {
            json enumEntries = json::array();
            for (const auto& ee : fv.enumEntries)
                enumEntries.push_back({{"v", ee.value}, {"n", ee.name}});
            fj["enum_entries"] = enumEntries;
        }
    }

    // StrProperty: decoded string value. The export emits an FString leaf
    // structurally (pointer deref + Unicode/CodePage flags), never the text.
    if (!lean && !fv.strValue.empty()) {
        fj["str_value"] = fv.strValue;
    }

    return fj;
}

// [LIVEFUNCS-STEP3] The native-entry index of the stopped recording a stack page is read from -- one pass over
// the object array, kept for that recording's other pages. Only a whole pass is kept: a cancel leaves a partial one,
// which serves the page that asked and is built again for the next.
static std::mutex g_codeIndexMu;
static uint64_t g_codeIndexGen = 0;
static std::vector<Aura::CodeEntry> g_codeIndex;

// [LIVEFUNCS-TIMELINE-2026-10-04] The trace's state as the UI reads it: what it needs to page the ring
// ([first_valid, written)), to turn ticks into time (qpc_freq), and to tell an unreadable ring from an empty one.
static json TraceInfoToJson(const Linie::TraceInfo& i) {
    json t;
    t["allocated"]   = i.allocated;
    t["tracing"]     = i.tracing;
    t["quiesced"]    = i.quiesced;
    t["gen"]         = i.gen;
    t["bytes"]       = i.bytes;
    t["capacity"]    = i.capacity;
    t["written"]     = i.written;
    t["first_valid"] = i.firstValid;
    t["qpc_freq"]    = i.qpcFreq;
    t["record_size"] = sizeof(Linie::TraceRecord);
    t["ticked"]      = i.ticked;
    t["excluded"]    = i.excluded;
    // [LIVEFUNCS-STEP2] What the trace follows: a scope by address or by name, or only the chosen calls.
    t["scoped"]       = i.scoped;
    t["ticked_names"] = i.tickedNames;
    t["snap_only"]    = i.snapOnly;
    // Only when something was chosen -- parameters or [LIVEFUNCS-STEP3] stacks, which share the buffer: an absent key
    // tells the UI no snapshot buffer exists (or the DLL predates it). Its `rings` counts the parameter rings alone.
    if (i.snap.allocated) {
        json s;
        s["allocated"]      = true;
        s["bytes"]          = i.snap.bytes;
        s["slots_per_ring"] = i.snap.slotsPerRing;
        s["rings"]          = i.snap.rings;
        s["per_ring_per_s"] = i.snap.perRingPerSec;
        s["total_per_s"]    = i.snap.totalPerSec;
        s["skipped_budget"] = i.snap.skippedBudget;
        s["dropped_budget"] = i.snap.droppedBudget;
        t["snap"] = s;
    }
    // [LIVEFUNCS-STEP3] Only when stacks were chosen: its absence is how the UI tells a DLL that predates them. The
    // mean cost of a capture is spent_ticks / captures / qpc_freq.
    if (i.stack.rings > 0) {
        json k;
        k["rings"]          = i.stack.rings;
        k["depth"]          = i.stack.depth;
        k["per_ring_per_s"] = i.stack.perRingPerSec;
        k["total_per_s"]    = i.stack.totalPerSec;
        k["captures"]       = i.stack.captures;
        k["skipped_budget"] = i.stack.skippedBudget;
        k["dropped_budget"] = i.stack.droppedBudget;
        k["spent_ticks"]    = i.stack.spentTicks;
        k["max_ticks"]      = i.stack.maxTicks;
        t["stack"] = k;
    }
    return t;
}

// ============================================================
// [LIVEFUNCS-STEP2] The arms' layouts, read in the background. A chosen function is armed on the hook at its
// first call; its parameters are read here, on a thread of its own, while it is alive -- never on the hook, never on
// the interactive lane (the first enum detection can walk GObjects for seconds), and not in MonitorLoop, whose job is
// the disconnect and the cancel; the owed camera release it also serves waits only when the
// game thread stalls again, never for seconds of work. One worker per traced Start with snapshot choices; Stop
// gives it a deadline, runs the last pass itself, then seals what is left raw-only.
// ============================================================
namespace {

constexpr int    kArmPollMs    = 50;     // a widget's functions live for as long as it is open: far longer than this
constexpr size_t kArmsPerPass  = 64;
constexpr int    kArmStopMs    = 2000;   // Stop's wait for the worker and its own last passes, together

struct ArmCaptureWorker {
    std::shared_ptr<Linie::ArmState> arms;
    std::mutex                       mu;
    std::condition_variable          cv;
    bool                             stop = false;
    bool                             done = false;   // the thread has left its loop
    Ubel::ArmLayoutMemo              memo;           // the worker's, then Stop's once the worker is gone
    Routine::SafeThread              th;   // detaches at process exit, where nothing joins it
};
std::mutex                        g_armWorkerMu;   // the pointer; pipe threads only
std::unique_ptr<ArmCaptureWorker> g_armWorker;

size_t RunArmPass(ArmCaptureWorker& w, const Ubel::ArmCaptureOps& ops, const char* who) {
    const auto t0 = std::chrono::steady_clock::now();
    const size_t n = Ubel::RunArmCapturePass(*w.arms, kArmsPerPass, ops, w.memo);
    if (n) {
        Sein::Info("PIPE:profile", "arm capture (%s): %zu arm(s) read in %lld ms", who, n,
                   (long long)std::chrono::duration_cast<std::chrono::milliseconds>(
                       std::chrono::steady_clock::now() - t0).count());
    }
    return n;
}

// Whatever worker is left -- one that outlived Stop's deadline, or a Start's predecessor -- told to stop and joined.
void JoinArmWorker() {
    std::unique_ptr<ArmCaptureWorker> w;
    {
        std::lock_guard<std::mutex> lk(g_armWorkerMu);
        w = std::move(g_armWorker);
    }
    if (!w) return;
    {
        std::lock_guard<std::mutex> lk(w->mu);
        w->stop = true;
    }
    w->cv.notify_all();
    if (w->th.joinable()) w->th.join();
}

void StartArmWorker(std::shared_ptr<Linie::ArmState> arms) {
    JoinArmWorker();
    auto w = std::make_unique<ArmCaptureWorker>();
    w->arms = std::move(arms);
    ArmCaptureWorker* wp = w.get();
    w->th = std::thread([wp] {
        Routine::RunThreadGuarded("LiveFuncs: arm capture", [wp] {
            // Immune to a client's per-command cancel: a pass cut short leaves an arm raw for no reason.
            Tot::CancelContextScope scope(Tot::CancelContext{ nullptr, true });
            Genau::DetectUEnumNames();   // its first run, here rather than inside the first layout read's latency
            const Ubel::ArmCaptureOps ops = Ubel::DefaultArmCaptureOps();
            std::unique_lock<std::mutex> lk(wp->mu);
            while (!wp->stop) {
                lk.unlock();
                RunArmPass(*wp, ops, "worker");
                lk.lock();
                wp->cv.wait_for(lk, std::chrono::milliseconds(kArmPollMs), [wp] { return wp->stop; });
            }
        });
        {
            std::lock_guard<std::mutex> lk(wp->mu);
            wp->done = true;
        }
        wp->cv.notify_all();
    });
    std::lock_guard<std::mutex> lk(g_armWorkerMu);
    g_armWorker = std::move(w);
}

// Stop's half, after the trace and the table stopped: the worker gets the deadline, the last passes run here, then
// every arm still unread is sealed raw-only. A worker past the deadline (inside the first enum detection) keeps
// running with its arms sealed and is joined at the next Start, a release, when the client process that started the
// recording leaves (ReleaseOwnedBy), or at Stop.
void FinishArms() {
    std::lock_guard<std::mutex> lk(g_armWorkerMu);
    ArmCaptureWorker* w = g_armWorker.get();
    if (!w) return;
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(kArmStopMs);
    bool exited = false;
    {
        std::unique_lock<std::mutex> wl(w->mu);
        w->stop = true;
        w->cv.notify_all();
        exited = w->cv.wait_until(wl, deadline, [w] { return w->done; });
    }
    size_t last = 0;
    if (exited) {
        if (w->th.joinable()) w->th.join();
        Tot::CancelContextScope scope(Tot::CancelContext{ nullptr, true });
        const Ubel::ArmCaptureOps ops = Ubel::DefaultArmCaptureOps();
        while (std::chrono::steady_clock::now() < deadline) {
            const size_t n = RunArmPass(*w, ops, "stop");
            last += n;
            if (n == 0) break;
        }
    }
    Linie::SealArms(*w->arms);
    Sein::Info("PIPE:profile", "pe_profile_stop: arm capture finished (%zu read by the last pass%s)", last,
               exited ? "" : "; the worker missed the deadline, its arms are sealed raw-only");
    if (exited) g_armWorker.reset();
}

// What became of every name the recording followed: the Stop reply's `names`.
json ArmsSummaryToJson() {
    json out = json::array();
    for (const Linie::ArmSummary& s : Linie::ArmsSummary()) {
        json n;
        n["class"]     = Serie::GetString(s.key.clsIdx, s.key.clsNum);
        n["func"]      = Serie::GetString(s.key.fnIdx, s.key.fnNum);
        n["key"]       = json::array({ s.key.fnIdx, s.key.fnNum, s.key.clsIdx, s.key.clsNum });
        n["tick"]      = s.tick;
        n["chosen"]    = s.ring >= 0;
        n["stack"]     = s.stackRing >= 0;   // [LIVEFUNCS-STEP3]
        n["addresses"] = s.addresses;
        n["arms"]      = s.arms;
        n["arms_full"] = s.armsFull;
        // "Not called", never "not loaded": the DLL sees calls, not loads.
        if (s.addresses == 0) n["not_called"] = true;
        out.push_back(n);
    }
    return out;
}

// ---- pe_snap_layouts / pe_snap_get: the snapshots after Stop ----

const char* ParamKindName(Ubel::ParamKind k) {
    switch (k) {
    case Ubel::ParamKind::In:       return "in";
    case Ubel::ParamKind::ConstRef: return "const_ref";
    case Ubel::ParamKind::Out:      return "out";
    case Ubel::ParamKind::InOut:    return "in_out";
    case Ubel::ParamKind::Return:   return "return";
    }
    return "in";
}

const char* ArmStateName(Linie::ArmLayoutState s) {
    switch (s) {
    case Linie::ArmLayoutState::Pending:            return "pending";
    case Linie::ArmLayoutState::Read:               return "read";
    case Linie::ArmLayoutState::UnloadedBeforeRead: return "unloaded_before_read";
    case Linie::ArmLayoutState::ReplacedBeforeRead: return "replaced_before_read";
    case Linie::ArmLayoutState::Doubtful:           return "doubtful";
    case Linie::ArmLayoutState::Failed:             return "failed";
    case Linie::ArmLayoutState::NotReadBeforeStop:  return "not_read_before_stop";
    }
    return "pending";
}

std::string Hex64(uint64_t v) {   // flags as strings: 64 bits do not fit a JSON double exactly
    char b[24];
    snprintf(b, sizeof(b), "0x%016llX", (unsigned long long)v);
    return b;
}

json ParamFieldToJson(const Ubel::ParamField& f) {
    json p;
    p["name"]      = f.name;
    p["type"]      = f.typeName;
    p["offset"]    = f.offset;
    p["size"]      = f.size;
    p["array_dim"] = f.arrayDim;
    p["flags"]     = Hex64(f.flags);
    p["kind"]      = ParamKindName(f.kind);
    if (f.boolMask)               p["bool_mask"]  = f.boolMask;
    if (f.boolNative)             p["bool_native"] = true;
    if (!f.structType.empty())    p["struct"]     = f.structType;
    if (!f.objClass.empty())      p["obj_class"]  = f.objClass;
    if (!f.enumName.empty())      p["enum"]       = f.enumName;   // the DLL decodes enums: no table is sent
    if (!f.optInnerType.empty()) {
        p["opt_layout"]     = f.optLayout;
        p["opt_inner_type"] = f.optInnerType;
        p["opt_inner_size"] = f.optInnerSize;
    }
    if (!f.sub.empty()) {
        json sub = json::array();
        for (const auto& s : f.sub) sub.push_back(ParamFieldToJson(s));
        p["sub"] = std::move(sub);
    }
    return p;
}

json ParamLayoutToJson(const Ubel::ParamLayout& l) {
    json j;
    j["class_name"]     = l.className;
    j["func_name"]      = l.funcName;
    j["function_flags"] = Hex64(l.functionFlags);
    j["parms_size"]     = l.parmsSize;
    j["num_parms"]      = l.numParms;
    j["layout_end"]     = l.layoutEnd;
    json ps = json::array();
    for (const auto& f : l.params) ps.push_back(ParamFieldToJson(f));
    j["params"] = std::move(ps);
    return j;
}

// [text, mark] or [text, mark, [sub...]]: compact, since a page holds thousands of slots.
json SnapValueToJson(const Ubel::SnapValue& v) {
    json a = json::array({ v.text, static_cast<int>(v.mark) });
    if (!v.sub.empty()) {
        json sub = json::array();
        for (const auto& s : v.sub) sub.push_back(SnapValueToJson(s));
        a.push_back(std::move(sub));
    }
    return a;
}

// A live object: its own InternalIndex leads back to it in GObjects. A freed one does not -- its index word reads the
// allocator's fill, or another object took the slot.
bool IsLiveObject(uintptr_t p) {
    const int32_t idx = Ubel::GetIndex(p);
    return idx >= 0 && Aura::GetByIndex(idx) == p;
}

// What an object pointer in a copy is NOW: the decoder marks it "now", never "at the call".
bool SnapObjectNow(uintptr_t ptr, std::string& name, std::string& className) {
    if (!IsLiveObject(ptr)) return false;
    name = Ubel::GetName(ptr);
    const uintptr_t cls = Ubel::GetClass(ptr);
    className = cls ? Ubel::GetName(cls) : std::string();
    return true;
}

Ubel::SnapDecodeCtx LiveSnapDecodeCtx() {
    Ubel::SnapDecodeCtx c;
    c.fname      = [](int32_t i, int32_t n) { return Serie::GetString(i, n); };
    c.object     = &SnapObjectNow;
    c.weak       = &Ubel::ResolveWeakObjectPtr;
    c.garbageTag = &Ubel::WeakTargetGarbageTag;
    return c;
}

// A request asked for something its own words rule out; the text is the reply's.
struct BadRequest : std::runtime_error { using std::runtime_error::runtime_error; };

// The whole number under `key`, or `def` without one. json::value cuts a number to the type it is read as, so 2^32
// would be slot 0: one that is not a whole number, or does not fit, is refused by name instead.
int32_t IntOf(const json& j, const char* key, int32_t def) {
    const auto it = j.find(key);
    if (it == j.end() || !it->is_number()) return j.value(key, def);   // of another kind: json's own refusal
    const double d = it->get<double>();   // exact for every int32, and far outside for what does not fit
    if (d < INT32_MIN || d > INT32_MAX || d != std::floor(d))
        throw BadRequest(std::string(key) + ": " + it->dump() + " is not a whole number that fits in 32 bits");
    return static_cast<int32_t>(d);
}

constexpr size_t kSnapPageBytes = 1u << 20;   // a reply line stays small enough to pool no buffers

}  // namespace

std::string Fern::DispatchCommand(const std::shared_ptr<Connection>& conn, const std::string& jsonLine) {
    json request;
    try {
        request = json::parse(jsonLine);
    } catch (const json::exception& e) {
        Sein::Error("PIPE:cmd", "PipeServer: JSON parse error: %s", e.what());
        return Renge::MakeError(0, "Invalid JSON").dump();
    }

    // Parse id/cmd INSIDE the try: a syntactically-valid but non-object request
    // (e.g. "42" or "[1]"), or a wrongly-typed "id"/"cmd", makes json::value()
    // throw json::type_error. Outside the try that escaped HandleClient ->
    // AcceptLoop -> std::terminate -> game crash. Defaults (0 / "") keep the
    // catch handler usable when the throw happens before assignment.
    int id = 0;
    std::string cmd;

    try {
        id  = IntOf(request, "id", 0);
        cmd = request.value("cmd", "");
        // [PIPE-PER-PROCESS-2026-11-06] A request a client marks "background" (the MCP server marks every
        // one) walks GObjects on at most half of the free worker budget, so the user's own walk in the UI is never
        // left on one thread. For this dispatch only; a key an older client never sends reads false.
        const Aura::BackgroundWalkScope backgroundWalk(request.value("background", false));
        if (request.value("background", false)) MarkBackground(conn);
        // [D2-3-INVOKE] Every invoke this command queues is this client's, and an if_free one is refused while another
        // client's invoke is outstanding: an AI's invoke reports a conflict rather than slip in beside the user's.
        const Stark::InvokeOwnerScope invokeOwner(conn->ownerKey, request.value("if_free", false));

        // [PIPE-PER-PROCESS-2026-11-06] A command that changes a hold runs under that hold's lock (the
        // mailbox takes the same one), so an if_free check and the change it allows are one step. Locks in name order,
        // the one order every writer uses.
        std::vector<std::string> holds = Voll::HoldsChangedBy(
            cmd, request, cmd == Renge::CMD_RESET_ALL_FIELDS ? ForceFieldJobs() : std::vector<std::string>{});
        std::sort(holds.begin(), holds.end());
        std::vector<std::unique_lock<std::mutex>> holdLocks;
        for (const auto& h : holds) holdLocks.emplace_back(Voll::Holds().LockFor(h));
        if (!holds.empty() && request.value("if_free", false)) {
            for (const auto& h : holds) {
                const uint64_t owner = Voll::Holds().Owner(h);
                uint64_t sender = 0;
                const bool inForce = HoldActive(h) || HoldPending(h, sender);   // an ON on its way counts
                if (!Voll::HeldByOther(inForce, owner, conn->ownerKey)) continue;
                json data;
                data["code"]   = Grimoire::HOLD_HELD_BY_OTHER;
                data["hold"]   = h;
                data["holder"] = Voll::HoldOwnerJson(owner, conn->ownerKey, IsBackgroundOwner(owner));
                Sein::Info("PIPE:cmd", "%s refused (if_free): %s is held by another", cmd.c_str(), h.c_str());
                return Renge::MakeResponse(id, data).dump();
            }
        }
        // After the command, still under the locks: whoever changed a hold that is now active holds it, and one that is
        // off is nobody's. Declared after the locks, so it runs before they are released.
        struct HoldRecorder {
            const std::vector<std::string>& holds;
            uint64_t caller;
            bool invoke;   // an invoke_function of the debug camera's own functions (Voll::HoldsChangedBy)
            std::vector<bool> before;   // what was on when the command came; one that cannot be read counts as on
            int  throwing = std::uncaught_exceptions();
            ~HoldRecorder() {
                for (size_t i = 0; i < holds.size(); ++i) {
                    const std::string& h = holds[i];
                    try {
                        uint64_t sender = 0;
                        uint64_t joinedBy = 0;
                        if (HoldActive(h)) {
                            // A command that threw -- a value of the wrong kind, before it changed anything -- takes
                            // nothing from the holder, nor what was on and nobody's: the user's, turned on in the game.
                            if (std::uncaught_exceptions() > throwing && before[i]) continue;
                            // [D2-3-INVOKE] The camera came on by this command's toggle, which a foreground client
                            // joined while it was pending: the joiner was told it was its own, so it holds it. Only
                            // set_debug_camera's toggles carry a join: an invoke sends none, and consuming one left
                            // from before would hand the camera this invoke turned on to that old joiner.
                            const bool joined = !invoke && h == Grimoire::HOLD_DEBUG_CAMERA
                                                && FrierenDebugCamera::ConsumeJoin(caller, joinedBy);
                            Voll::Holds().SetOwner(h, joined ? joinedBy : caller);
                        } else if (HoldPending(h, sender)) {
                            // [D2-3-INVOKE] An ON on its way is its sender's. A command that sent nothing (a toggle
                            // was already queued) leaves the record as it is.
                            if (sender == caller) Voll::Holds().SetOwner(h, caller);
                        } else {
                            // An invoke's toggle may be queued behind a stalled game thread and turn the camera on
                            // later, which FrierenDebugCamera's pending state does not track: it is the caller's then.
                            // A hold that is off reads as free whoever is named.
                            Voll::Holds().SetOwner(h, invoke ? caller : Voll::kHoldOwnerNone);
                        }
                    } catch (...) {
                        // A hold whose state cannot be read keeps the owner it had.
                    }
                }
            }
        };
        std::vector<bool> onBefore;
        for (const auto& h : holds) {
            bool on = true;
            try { on = HoldActive(h); } catch (...) {}
            onBefore.push_back(on);
        }
        const HoldRecorder holdRecorder{holds, conn->ownerKey, cmd == Renge::CMD_INVOKE_FUNCTION, std::move(onBefore)};
        // [REFUSED-FORCE-TAKES-OWNER-2026-12-22] A setter that refused left the hold as it was, so its holder stays:
        // recorded as the caller's, the user's hold would go when that caller leaves. A failed first write
        // (`kept`, where the setter has one) keeps the new value and tries again, so that hold is the caller's.
        auto refusedChangesNothing = [&holds](int32_t code, int32_t kept = 0) {
            if (code < 0 && code != kept) holds.clear();
        };

        if (cmd == Renge::CMD_INIT) {
            extern uint32_t g_cachedUEVersion;
            extern bool     g_cachedVersionDetected;
            extern bool     g_cachedIsUserOverride;
            extern bool     g_cachedIsLowConfidence;
            extern const char* g_cachedPublisherThumbprint;
            json data;
            data["ue_version"]       = g_cachedUEVersion;
            data["version_detected"] = g_cachedVersionDetected;
            data["is_user_override"] = g_cachedIsUserOverride;
            data["is_low_confidence"] = g_cachedIsLowConfidence;
            data["publisher_thumbprint"] = g_cachedPublisherThumbprint
                ? g_cachedPublisherThumbprint : "";
            data["build_git"]    = BuildStamp::GitShort();
            data["build_hash"]   = BuildStamp::GitHash();
            data["build_time"]   = BuildStamp::Timestamp();
            data["build_info"]   = BuildStamp::VersionString();
            // build_number: VER_BUILD as integer (e.g. 648). UI compares against
            // its own bundled build to detect "DLL not redeployed after rebuild"
            // — common gotcha in proxy mode, where the user updates the UI but
            // forgets to copy the new DLL into the game's Binaries\Win64\ folder.
            data["build_number"] = BuildStamp::BuildNumber();
            return Renge::MakeResponse(id, data).dump();
        }

        // ─────────────────────────────────────────────────────────────────
        // set_ue_version_override { version: int, persist: bool }
        //   version != 0  → record as the persistent override for this game, unless the
        //                   sampled UFunctions contradict its tail layout: then an error,
        //                   and nothing is persisted or changed
        //   version == 0  → Auto: clear the persisted override and hand the session back the
        //                   detection a launch would start from (Flamme::PlanAutoRestore); with
        //                   none to hand back, the override's version stays in force until the
        //                   next launch, and the reply and get_pointers say so (auto_pending)
        //   persist=false → only the in-process version changes (no disk write)
        //
        // The version changes on the next request — no re-init / re-scan. What the scan
        // MEASURED stays (GObjects, GNames, the DynOff offsets, the UFunction tail); what is
        // derived from the version follows it. Scan-time choices (the too-old refusal, the
        // sparse-delegate scan) are not made again: they follow at the next launch.
        // ─────────────────────────────────────────────────────────────────
        if (cmd == Renge::CMD_SET_UE_VERSION_OVERRIDE) {
            extern uint32_t    g_cachedUEVersion;
            extern bool        g_cachedVersionDetected;
            extern bool        g_cachedIsUserOverride;
            extern bool        g_cachedIsLowConfidence;
            extern bool        g_cachedAutoPending;
            extern const char* g_cachedPublisherThumbprint;
            extern char        g_cachedPeHash[17];

            int     newVersion = IntOf(request, "version", 0);
            bool    persist    = request.value("persist", true);

            // Defensive bounds, plus 0 (clear) — Grimoire::UeVersionOverrideAccepted says why.
            if (!Grimoire::UeVersionOverrideAccepted(newVersion)) {
                return Renge::MakeError(id,
                    "version out of supported range ("
                    + std::to_string(Grimoire::UE_VERSION_OVERRIDE_MIN) + ".."
                    + std::to_string(Grimoire::UE_VERSION_OVERRIDE_MAX) + " or 0 to clear)").dump();
            }

            // [RESCAN-DECOY-REINIT] Not while an init or an apply_rescan settles the version: a replacement's climb would
            // overwrite the override, from a pre-ladder version this command also writes.
            extern uint32_t g_cachedPreLadderUEVersion;
            extern bool     g_cachedPreLadderLowConfidence;
            struct InitHoldScope {
                bool held = FrierenInit::TryHoldInit();
                ~InitHoldScope() { if (held) FrierenInit::ReleaseInitHold(); }
            } initHold;
            if (!initHold.held) {
                return Renge::MakeError(id, g_initInProgress.load(std::memory_order_acquire)
                                                ? "A scan is still running -- wait for it to finish"
                                                : "The engine state is being settled by another command -- try again").dump();
            }

            // [UE-OVERRIDE-411] A version from the other side of 4.18 puts the UFunction tail 2 off this game's
            // (NumParms / ParmsSize / ReturnValueOffset), so one the sampled UFunctions contradict is refused here,
            // before anything is persisted or changed. A refusal, not advice, although the readers follow the
            // measurement (DynOff::FunctionTailReadBase) and the tail reads do not need it: the version keys more
            // than the tail, and a version this game's UFunctions contradict is the wrong one for everything else it
            // keys. Clearing is always accepted -- what it hands back is a detection, never a pick -- and with nothing
            // measured, the override is applied as asked: DynOff::CheckTailForVersion says why.
            if (newVersion != 0) {
                const Ubel::OverrideTailCheck tc = Ubel::CheckVersionOverrideTail(static_cast<unsigned>(newVersion));
                if (tc.verdict == DynOff::TailCheck::Contradicts) {
                    char msg[384];
                    snprintf(msg, sizeof(msg),
                             "UE %d.%d does not fit this game: its UFunctions keep NumParms / ParmsSize behind +0x%X, "
                             "where UE %d.%d's layout puts them behind +0x%X (4.11-4.17 carry a RepOffset that 4.18 "
                             "dropped). The override was not applied.",
                             newVersion / 100, newVersion % 100, tc.measuredBase,
                             newVersion / 100, newVersion % 100, tc.versionBase);
                    Sein::Warn("PIPE:cmd", "set_ue_version_override: refused -- %s", msg);
                    return Renge::MakeError(id, msg).dump();
                }
                if (tc.verdict == DynOff::TailCheck::Unmeasured)
                    Sein::Info("PIPE:cmd", "set_ue_version_override: UE %d could not be checked against the "
                                           "UFunction tail (no scan has sampled one) -- applying it as asked",
                               newVersion);
            }

            // What happened to the write, not what was asked: a write the cache lock or the disk refused is not saved.
            bool persisted = false;
            if (persist) {
                // Resolve a process name for the JSON record's gameName.
                wchar_t exeW[MAX_PATH] = {};
                GetModuleFileNameW(nullptr, exeW, MAX_PATH);
                std::wstring exePath(exeW);
                auto lastSlash = exePath.find_last_of(L"\\/");
                std::wstring fileName = (lastSlash != std::wstring::npos)
                    ? exePath.substr(lastSlash + 1) : exePath;
                std::string nameUtf8;
                int sz = WideCharToMultiByte(CP_UTF8, 0, fileName.c_str(), -1,
                                             nullptr, 0, nullptr, nullptr);
                if (sz > 0) {
                    nameUtf8.resize(sz - 1);
                    WideCharToMultiByte(CP_UTF8, 0, fileName.c_str(), -1,
                                        nameUtf8.data(), sz, nullptr, nullptr);
                }
                persisted = Flamme::SaveUserOverride(g_cachedPeHash,
                                                     static_cast<uint32_t>(newVersion),
                                                     nameUtf8.c_str());
            }

            // ⛔ THE SOFT/LAZY ENVELOPES ARE LATCHED AND MUST BE DROPPED WITH THE VERSION, whichever
            // way it moves. `DynOff::PersistentPtrEnvelopeFor` (Grimoire.h) consults `latched` BEFORE it
            // ever looks at ueVersion, so a latch taken under the PREVIOUS version outranks the
            // new one for every call that cannot produce a fresh accepted measurement — and
            // several cannot: Ubel.cpp's `ReadSoftObjectArrayElements` passes a literal 0 elemSize, and a garbage
            // FPROPERTY_ELEMSIZE is exactly why the fallback exists. The version would then
            // silently change and NOT the layout it implies, which is the one thing a version
            // change is for. Clearing them re-derives on the next read (or re-measures, which
            // re-latches).
            // ⚠ SCOPE, stated so this is not mistaken for a re-detect: neither arm re-runs
            // ValidateAndFixOffsets, so the rest of the DynOff family keeps whatever the real
            // scan probed. That is deliberate — those are MEASURED from the running image, not
            // derived from the version number, and re-deriving them from a hypothetical version
            // would replace fact with guess. These two are different precisely because their
            // fallback IS version-derived.
            auto dropVersionDerivedEnvelopes = [&]() {
                DynOff::SOFTPTR_PATH = -1;
                DynOff::LAZYPTR_GUID = -1;
                Sein::Info("PIPE:cmd", "set_ue_version_override: UE %u — soft/lazy payload "
                                       "envelopes un-latched so they re-derive for this version",
                           g_cachedUEVersion);
            };

            Flamme::AutoRestore autoRestore = Flamme::AutoRestore::NotOverridden;
            if (newVersion == 0) {
                // [UE-OVERRIDE-HINT-AUTO] Auto hands back what the next launch would start from -- the
                // record's own detection, climbed up init's structural ladder (the record holds the
                // version from before it) and refined by the lazy markers this session has seen.
                // Clearing only the flag would keep the overridden version, shown unbadged as if
                // detected, and a reconnect would record it in the hint cache as a detection.
                const Flamme::ScanHints hints = Flamme::LoadHints(g_cachedPeHash);
                const Flamme::AutoRestorePlan plan = Flamme::PlanAutoRestore(
                    g_cachedIsUserOverride, hints, Genau::kVersionDetectLogicRev,
                    g_cachedPublisherThumbprint != nullptr);
                autoRestore = plan.outcome;
                if (plan.outcome == Flamme::AutoRestore::Restored) {
                    g_cachedPreLadderUEVersion = plan.version;
                    g_cachedPreLadderLowConfidence = plan.lowConfidence;
                    const DynOff::StructuralVersion climbed = FrierenInit::CorrectVersionStructurally(
                        plan.version, /*userOverride=*/false, "set_ue_version_override");
                    g_cachedUEVersion       = DynOff::RefineVersionFromLazyMarkers(
                        climbed.version, Ubel::SawUtf8OrAnsiStr(), DynOff::bEnumNamesNewContainer);
                    g_cachedVersionDetected = plan.detected;
                    g_cachedIsLowConfidence = plan.lowConfidence || climbed.loweredToUE4;
                    g_cachedIsUserOverride  = false;
                    g_cachedAutoPending     = false;
                    Sein::Info("PIPE:cmd", "set_ue_version_override: Auto -- restored the detection on record "
                                           "(UE %u, detected=%s, lowConf=%s) -> UE %u in force",
                               plan.version, plan.detected ? "yes" : "no",
                               g_cachedIsLowConfidence ? "yes" : "no", g_cachedUEVersion);
                    dropVersionDerivedEnvelopes();
                } else if (plan.outcome != Flamme::AutoRestore::NotOverridden) {
                    // Nothing to hand back that a launch would start from: the override's version stays
                    // in force, and stays called an override, so no reconnect records it as a detection.
                    g_cachedAutoPending = Flamme::AutoPendsUntilNextLaunch(plan.outcome, persisted);
                    Sein::Info("PIPE:cmd", "set_ue_version_override: Auto -- %s; UE %u stays in force %s",
                               Flamme::AutoRestoreName(plan.outcome), g_cachedUEVersion,
                               g_cachedAutoPending ? "until the next launch"
                                                   : "(not persisted, so the override stays too)");
                }
            } else {
                g_cachedUEVersion       = static_cast<uint32_t>(newVersion);
                g_cachedPreLadderUEVersion = static_cast<uint32_t>(newVersion);
                g_cachedPreLadderLowConfidence = false;
                g_cachedVersionDetected = true;
                g_cachedIsUserOverride  = true;
                g_cachedIsLowConfidence = false;
                g_cachedAutoPending     = false;
                dropVersionDerivedEnvelopes();
            }

            json data;
            data["ue_version"]        = g_cachedUEVersion;
            data["version_detected"]  = g_cachedVersionDetected;
            data["is_user_override"]  = g_cachedIsUserOverride;
            data["is_low_confidence"] = g_cachedIsLowConfidence;
            data["auto_pending"]      = g_cachedAutoPending;
            data["persisted"]         = persisted;
            if (newVersion == 0)
                data["auto_restore"]  = Flamme::AutoRestoreName(autoRestore);
            return Renge::MakeResponse(id, data).dump();
        }

        // ─────────────────────────────────────────────────────────────────
        // set_invoke_timeout — adjust GameThreadDispatch's UFunction timeout.
        // 0 = clear (revert to Stark::kDefaultInvokeTimeoutMs).
        // Persisted alongside the UE version override in the same JSON cache,
        // keyed by PE hash, so the value re-applies on next launch.
        // ─────────────────────────────────────────────────────────────────
        if (cmd == Renge::CMD_SET_INVOKE_TIMEOUT) {
            extern char g_cachedPeHash[17];

            int  timeoutMs = IntOf(request, "timeout_ms", 0);
            bool persist   = request.value("persist", true);

            // Defensive bounds — match Stark's clamp band, but allow 0 to clear.
            if (timeoutMs != 0 && (timeoutMs < Stark::kMinInvokeTimeoutMs || timeoutMs > Stark::kMaxInvokeTimeoutMs)) {
                return Renge::MakeError(id,
                    "timeout_ms out of supported range (100..600000 or 0 to clear)").dump();
            }

            bool persisted = false;   // as set_ue_version_override: what happened to the write
            if (persist) {
                wchar_t exeW[MAX_PATH] = {};
                GetModuleFileNameW(nullptr, exeW, MAX_PATH);
                std::wstring exePath(exeW);
                auto lastSlash = exePath.find_last_of(L"\\/");
                std::wstring fileName = (lastSlash != std::wstring::npos)
                    ? exePath.substr(lastSlash + 1) : exePath;
                std::string nameUtf8;
                int sz = WideCharToMultiByte(CP_UTF8, 0, fileName.c_str(), -1,
                                             nullptr, 0, nullptr, nullptr);
                if (sz > 0) {
                    nameUtf8.resize(sz - 1);
                    WideCharToMultiByte(CP_UTF8, 0, fileName.c_str(), -1,
                                        nameUtf8.data(), sz, nullptr, nullptr);
                }
                persisted = Flamme::SaveInvokeTimeout(g_cachedPeHash, timeoutMs, nameUtf8.c_str());
            }

            // Apply immediately — already-blocked invokes keep their original timeout
            // (future.wait_for is captured at call time; see Stark.cpp::EnqueueInvoke).
            Stark::SetInvokeTimeoutMs(timeoutMs);

            json data;
            data["invoke_timeout_ms"] = Stark::GetInvokeTimeoutMs();
            data["persisted"]         = persisted;
            return Renge::MakeResponse(id, data).dump();
        }

        if (cmd == Renge::CMD_GET_POINTERS) {
            json data;
            FillPointerSnapshot(data);
            return Renge::MakeResponse(id, data).dump();
        }

        if (cmd == Renge::CMD_GET_OBJECT_COUNT) {
            json data;
            data["count"] = Aura::GetCount();
            return Renge::MakeResponse(id, data).dump();
        }

        if (cmd == Renge::CMD_GET_OBJECT_LIST) {
            int offset = IntOf(request, "offset", 0);
            int limit  = IntOf(request, "limit", 200);
            int total  = Aura::GetCount();
            if (offset < 0) offset = 0;
            // Opt-in per-object full path (Ubel::GetFullName). Gated behind
            // include_path so the hot Object Tree paginate stays lean — a path
            // string per object costs ~19 MB over 486K objects, so a caller asks
            // for it only when it needs paths.
            bool includePath = request.value("include_path", false);
            // [EXTPR-539-540-2026-10-02] Opt-in GObjects slot per object, for the object index. The
            // rows skip null and unnamed slots, so a reader cannot work the slot out from a row's position.
            bool includeIndex = request.value("include_index", false);

            json objects = json::array();
            const int end = Grimoire::PageEnd(offset, limit, total);

            for (int i = offset; i < end; ++i) {
                uintptr_t obj = Aura::GetByIndex(i);
                if (!obj) continue;

                std::string name = Ubel::GetName(obj);
                if (name.empty()) continue; // Skip unnamed objects

                json item;
                item["addr"]  = Renge::AddrToStr(obj);
                item["name"]  = name;

                uintptr_t cls = Ubel::GetClass(obj);
                item["class"] = cls ? Ubel::GetName(cls) : "";

                uintptr_t outer = Ubel::GetOuter(obj);
                item["outer"] = outer ? Renge::AddrToStr(outer) : "";

                if (includePath) {
                    item["full_path"] = Ubel::GetFullName(obj);
                }
                if (includeIndex) {
                    item["index"] = i;
                }

                objects.push_back(item);
            }

            json data;
            data["total"]   = total;
            data["scanned"] = end - offset; // Number of indices scanned (for pagination)
            data["objects"] = objects;
            return Renge::MakeResponse(id, data).dump();
        }

        // Snapshot capture (experimental). begin returns the total
        // object count for progress; chunk streams numeric UPROPERTY values per
        // object. Stateless cursor pagination — advance "offset" by "scanned".
        if (cmd == Renge::CMD_BEGIN_SNAPSHOT) {
            std::string dtStr = request.value("data_type", "NumericNoByte");
            Radar::DataType dt;
            if (!Radar::TryParseDataType(dtStr, dt) || !Radar::IsMultiNumericDataType(dt)) {
                return Renge::MakeError(id, "snapshot data_type must be NumericNoByte or NumericAll").dump();
            }
            // Fresh names for this capture: clear the per-UObject name cache so a
            // long session doesn't accumulate millions of entries and so recycled
            // UObject addresses can't surface a destroyed object's stale name.
            Ubel::ClearNameCache();
            json data;
            data["total"] = Aura::GetCount();
            return Renge::MakeResponse(id, data).dump();
        }

        if (cmd == Renge::CMD_SNAPSHOT_CHUNK) {
            int  offset   = IntOf(request, "offset", 0);
            int  limit    = IntOf(request, "limit", 100);
            int  arrayCap = IntOf(request, "array_cap", 256);
            bool gameOnly = request.value("game_only", true);
            // Native-C (opt-in): also capture each object's unmanaged-hole
            // guesses as synthetic "<raw@0xNN>" fields (normalized canonical type).
            bool nativeC  = request.value("native_c", false);
            // Auto-detect Engine/System noise (source-level skip; UI default ON).
            // Default false here keeps any flag-unaware caller's behavior unchanged
            // (full capture) — the UI always sends the checkbox's real value.
            bool autoSkipNoise = request.value("auto_skip_noise", false);
            // Type-family narrowing (opt-in, default Any): IntegersOnly / FloatsOnly
            // drop the other family from every numeric leaf, cutting the DB at the
            // source for type-specific hunts. Orthogonal to data_type (the scope).
            Aura::NumericFamily family =
                Aura::ParseNumericFamily(request.value("numeric_family", std::string("Any")));
            std::string dtStr = request.value("data_type", "NumericNoByte");
            Radar::DataType dt;
            if (!Radar::TryParseDataType(dtStr, dt) || !Radar::IsMultiNumericDataType(dt)) {
                return Renge::MakeError(id, "snapshot data_type must be NumericNoByte or NumericAll").dump();
            }

            auto chunk = Aura::CaptureSnapshotChunk(offset, limit, gameOnly, dt, arrayCap, nativeC, autoSkipNoise, family);

            auto encodeFields = [](const std::vector<Aura::SnapshotField>& src) {
                json arr = json::array();
                for (const auto& f : src) {
                    json fe;
                    fe["name"] = f.name;
                    fe["off"]  = f.offset;
                    fe["type"] = f.type;
                    fe["hex"]  = f.hex;
                    arr.push_back(std::move(fe));
                }
                return arr;
            };

            // Telemetry: time the JSON DOM build (the bulk of the serialize
            // cost — the final .dump() is one extra traversal). Reported as serialize_ms
            // so the C# side can show walk / serialize / parse / write per chunk.
            const auto serT0 = std::chrono::steady_clock::now();
            json objects = json::array();
            for (const auto& o : chunk.objects) {
                json item;
                item["index"]       = o.index;
                item["addr"]        = Renge::AddrToStr(o.addr);
                item["name"]        = o.name;
                item["class"]       = o.className;
                item["outer_class"] = o.outerClassName;
                item["path"]        = o.path;
                item["fields"]      = encodeFields(o.fields);

                // Struct-array elements (inner-key capture). Omitted when empty.
                if (!o.arrays.empty()) {
                    json arrays = json::array();
                    for (const auto& a : o.arrays) {
                        json elems = json::array();
                        for (const auto& el : a.elements) {
                            json eo;
                            eo["i"] = el.index;
                            if (!el.keyName.empty()) {
                                eo["key_name"]  = el.keyName;
                                eo["key_value"] = el.keyValue;
                            }
                            eo["fields"] = encodeFields(el.fields);
                            elems.push_back(std::move(eo));
                        }
                        json ao;
                        ao["field"]    = a.field;
                        ao["elements"] = std::move(elems);
                        arrays.push_back(std::move(ao));
                    }
                    item["arrays"] = std::move(arrays);
                }
                if (o.arraysCut) item["arrays_cut"] = true;
                objects.push_back(std::move(item));
            }

            json data;
            data["total"]        = chunk.total;
            data["scanned"]      = chunk.scanned;
            data["walk_ms"]      = chunk.walkMs;
            // A scan worker faulted: this chunk is missing an index range even though
            // `scanned` reports the full window. The UI finalises the snapshot UNUSABLE on
            // it. Its own key, never `deadline_hit` wording -- a fault is not a timeout, and
            // one flag must not carry several causes. [W1-SNAP-FAULT]
            data["worker_faulted"] = chunk.workerFaulted;
            data["arrays_cut"]   = chunk.arraysCut;   // objects whose containers were not read to the end
            data["serialize_ms"] = std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::steady_clock::now() - serT0).count();
            data["objects"]      = std::move(objects);
            // std::move: `data` is dead after this return, and a snapshot chunk is
            // 8192 objects — the envelope splice would otherwise deep-copy the whole
            // DOM inside the game process's heap.
            return Renge::MakeResponse(id, std::move(data)).dump();
        }

        if (cmd == Renge::CMD_GET_OBJECT) {
            std::string addrStr = request.value("addr", "");
            if (addrStr.empty()) return Renge::MakeError(id, "Missing addr").dump();

            uintptr_t addr = Renge::StrToAddr(addrStr);
            json data;
            data["addr"]      = addrStr;
            data["name"]      = Ubel::GetName(addr);
            data["full_name"] = Ubel::GetFullName(addr);

            uintptr_t cls = Ubel::GetClass(addr);
            data["class"]      = cls ? Ubel::GetName(cls) : "";
            data["class_addr"] = Renge::AddrToStr(cls);

            uintptr_t outer = Ubel::GetOuter(addr);
            data["outer"]      = outer ? Ubel::GetName(outer) : "";
            data["outer_addr"] = Renge::AddrToStr(outer);
            // [MCP-WRITE-GRANTS-2026-11-14] Whether this is a template ("" for a world object), so a client
            // that writes what a grant covers can refuse a class default and an archetype -- a class default's
            // subobject or a Blueprint component template is named like any component, and what it holds reaches
            // every instance spawned later. TemplateOf reads safely, as get_object answers for any address.
            data["template"]   = Aura::TemplateKindWire(Aura::TemplateOf(addr).kind);

            return Renge::MakeResponse(id, data).dump();
        }

        if (cmd == Renge::CMD_FIND_OBJECT) {
            std::string path = request.value("path", "");
            if (path.empty()) return Renge::MakeError(id, "Missing path").dump();

            // The field is named "path" and clients send real UE paths; FindByName
            // alone matches only a bare FName, so every path-shaped request would fail.
            bool cut = false;
            uintptr_t obj = Aura::FindByNameOrPath(path, &cut);
            if (cut) return Renge::MakeError(id, Renge::ObjectLookupCancelledText(path)).dump();
            if (!obj) return Renge::MakeError(id, "Object not found").dump();

            json data;
            data["addr"] = Renge::AddrToStr(obj);
            data["name"] = Ubel::GetName(obj);
            return Renge::MakeResponse(id, data).dump();
        }

        if (cmd == Renge::CMD_SEARCH_OBJECTS) {
            std::string query = request.value("query", "");
            int limit = IntOf(request, "limit", 200);
            // Opt-in: hide the reflection/type layer so a global keyword search returns
            // only live gameplay instances (mirrors the Object Tree "Instances only" toggle).
            bool instancesOnly = request.value("instances_only", false);
            if (query.empty()) return Renge::MakeError(id, "Missing query").dump();

            auto rset = Aura::SearchByName(query, limit, instancesOnly);

            json objects = json::array();
            for (const auto& sr : rset.results) {
                json item;
                item["addr"]  = Renge::AddrToStr(sr.addr);
                item["name"]  = sr.name;
                item["class"] = sr.className;
                item["outer"] = Renge::AddrToStr(sr.outer);
                objects.push_back(item);
            }

            json data;
            data["total"]     = static_cast<int>(rset.results.size());
            data["scanned"]   = rset.scanned;
            // True when the cap was hit — the UI flags "more exist; narrow, or Reload + filter".
            data["truncated"] = rset.truncated;
            data["aborted"]   = rset.aborted;   // cut short: a match may lie past what was read
            data["objects"]   = objects;
            return Renge::MakeResponse(id, data).dump();
        }

        // EncodeInstanceWalkToJson — shared serialiser used by both
        // walk_instance (single) and walk_instance_batch. Same contract as
        // EncodeClassInfoToJson below: centralising the emit guarantees the two
        // pipe paths produce byte-identical instance objects, so the CE export
        // can switch to the batch without a field silently changing shape.
        // (Layer 2 of the walk_class_batch safety net.)
        // LEAN contract (multipipe-eval.md §10.6):
        // `lean: true` omits the keys a CE XML export provably never reads. It
        // is subtractive ONLY — a lean object is the full object minus keys, so
        // the UI parser needs no new branch (a missing key already falls back to
        // its default) and an older DLL that ignores the flag simply returns the
        // full shape. The header below is 99% dead weight for an export: the
        // exporter reads `fields` and little else, and a batch reply is
        // positional, so even `addr` is redundant. `addr` and `stale` are kept
        // anyway — identity for logs/debugging, and the freed-slot signal --
        // and so is `is_definition`, which an exporter does read.
        auto EncodeInstanceWalkToJson = [&](const Ubel::InstanceWalkResult& result,
                                            bool lean = false) -> json {
            json data;
            data["addr"]       = Renge::AddrToStr(result.addr);
            if (!lean) {
                data["name"]       = result.name;
                data["class"]      = result.className;
                data["class_addr"] = Renge::AddrToStr(result.classAddr);
                data["outer"]      = Renge::AddrToStr(result.outerAddr);
                data["outer_name"] = result.outerName;
                data["outer_class"]= result.outerClassName;
            }
            // Optional keys stay OPTIONAL — emitting them unconditionally would
            // change the single-call wire shape and break byte-equivalence.
            // [CEXML-DEFINITION-VIEW-AS-DATA] In BOTH lean and full: a definition's fields are a type's layout, and an
            // exporter that cannot tell lays them out as the pointee's data.
            if (result.isDefinition)
                data["is_definition"] = true;
            if (result.isStale)
                data["stale"] = true;
            // [P1-WALK-UNREADABLE] In BOTH lean and full, like stale: it is the freed-object signal. Distinct from it --
            // stale means a class pointer that read back implausible; this, a header that could not be read at all.
            if (result.unreadable)
                data["unreadable"] = true;
            // [WALK-NULLCLASS-SILENT] In both lean and full too: a header that names no readable class. Its own key, so
            // the UI can say "freed, or not an object" rather than stale's or unreadable's narrower claims.
            if (result.noHeader)
                data["no_header"] = true;
            // [CEXPORT-ENUMNAMES-NOTE] In both lean and full: UEnum::Names was never located, so every enum field of this
            // reply carries no entries, and a CE export writes no dropdown for it (a plain number). Only list_enums said
            // so before. The latch is process-wide, set only by a search that ran to completion ([P1-ENUMNAMES]).
            if (DynOff::bUEnumNamesFailed.load(std::memory_order_acquire))
                data["enum_names_failed"] = true;
            // Present only when true, and !lean because the lean contract above is
            // SUBTRACTIVE ONLY — an unconditional key would make lean stop being a
            // subset of full. A CE export reads `fields` and never this.
            // (SANEPROPS-2026-08-26)
            if (!lean && result.gapFillSkipped)
                data["gap_fill_skipped"] = true;
            if (!lean && result.propsSize > 0)
                data["props_size"] = result.propsSize;

            json fields = json::array();
            for (const auto& fv : result.fields) {
                fields.push_back(SerializeField(fv, lean));
            }
            data["fields"] = fields;
            return data;
        };

        // EncodeClassInfoToJson — shared serialiser used by both
        // walk_class (single) and walk_class_batch. Centralising the
        // emit logic guarantees the two pipe paths produce byte-
        // identical class objects, which is the explicit safety
        // contract for SdkExport / DumpAll switching to the batch.
        auto EncodeClassInfoToJson = [](const ClassInfo& ci) -> json {
            json classData;
            classData["name"]       = ci.Name;
            classData["full_path"]  = ci.FullPath;
            classData["super_addr"] = Renge::AddrToStr(ci.SuperClass);
            classData["super_name"] = ci.SuperName;
            classData["props_size"] = ci.PropertiesSize;
            // Where this class's OWN properties begin. "fields" below carries the whole
            // SuperStruct chain, and nothing else in this reply implies the boundary.
            classData["super_props_size"] = ci.SuperPropertiesSize;
            // Lower floor for the own/inherited split. super_props_size alone is wrong
            // when the super is an EMPTY USTRUCT: UE reports its PropertiesSize as 1
            // (CppStructOps->GetSize()) while empty-base optimisation puts the derived
            // struct's first member at 0. -1 means "no own properties / not measured".
            classData["own_props_start"] = ci.OwnPropertiesStart;

            json fields = json::array();
            for (const auto& f : ci.Fields) {
                json fj = {
                    {"addr",   Renge::AddrToStr(f.Address)},
                    {"name",   f.Name},
                    {"type",   f.TypeName},
                    {"offset", f.Offset},
                    {"size",   f.Size}
                };
                // Reflection flags (CPF_*) + static-array dim — feed the
                // auto-detect scorer (SaveGame/BlueprintVisible/Net/Transient
                // gating; full footprint = Size * ArrayDim). PropertyFlags is
                // a uint64 with high bits set, so emit it as an "0x" hex
                // string (via AddrToStr's uint→hex) so no JSON-number consumer
                // loses precision. Omitted at defaults (flags 0 / dim 1) to
                // keep the wire lean.
                if (f.PropertyFlags != 0) fj["prop_flags"] = Renge::AddrToStr(f.PropertyFlags);
                if (f.ArrayDim != 1)      fj["array_dim"]  = f.ArrayDim;
                // Extended type metadata (only emit non-empty values)
                if (!f.structType.empty())      fj["struct_type"]       = f.structType;
                if (!f.objClassName.empty())     fj["obj_class"]         = f.objClassName;
                if (!f.innerType.empty())        fj["inner_type"]        = f.innerType;
                if (!f.innerStructType.empty())  fj["inner_struct_type"] = f.innerStructType;
                if (!f.innerObjClass.empty())    fj["inner_obj_class"]   = f.innerObjClass;
                // [SDK-CONTAINER-OBJCLASS] a Map key / value's and a Set element's class (additive keys)
                if (!f.keyObjClass.empty())      fj["key_obj_class"]     = f.keyObjClass;
                if (!f.valueObjClass.empty())    fj["value_obj_class"]   = f.valueObjClass;
                if (!f.elemObjClass.empty())     fj["elem_obj_class"]    = f.elemObjClass;
                if (!f.keyType.empty())          fj["key_type"]          = f.keyType;
                if (!f.keyStructType.empty())    fj["key_struct_type"]   = f.keyStructType;
                if (!f.valueType.empty())        fj["value_type"]        = f.valueType;
                if (!f.valueStructType.empty())  fj["value_struct_type"] = f.valueStructType;
                if (!f.elemType.empty())         fj["elem_type"]         = f.elemType;
                if (!f.elemStructType.empty())   fj["elem_struct_type"]  = f.elemStructType;
                if (!f.enumName.empty())         fj["enum_name"]         = f.enumName;
                // [USMAP-ENUM-SIGNEDNESS] an EnumProperty's UnderlyingProp type (additive key)
                if (!f.enumUnderlyingType.empty()) fj["enum_underlying"] = f.enumUnderlyingType;
                // [A4-USMAP-CONTAINER-ENUM] a container inner's own UEnum (additive keys)
                if (!f.innerEnumName.empty())    fj["inner_enum"]        = f.innerEnumName;
                if (!f.elemEnumName.empty())     fj["elem_enum"]         = f.elemEnumName;
                if (!f.keyEnumName.empty())      fj["key_enum"]          = f.keyEnumName;
                if (!f.valueEnumName.empty())    fj["value_enum"]        = f.valueEnumName;
                // [SDK-METACLASS] a Class/SoftClass property's MetaClass (additive keys; obj_class stays
                // its PropertyClass)
                if (!f.metaClassName.empty())    fj["meta_class"]        = f.metaClassName;
                if (!f.innerMetaClass.empty())   fj["inner_meta_class"]  = f.innerMetaClass;
                if (!f.keyMetaClass.empty())     fj["key_meta_class"]    = f.keyMetaClass;
                if (!f.valueMetaClass.empty())   fj["value_meta_class"]  = f.valueMetaClass;
                if (!f.elemMetaClass.empty())    fj["elem_meta_class"]   = f.elemMetaClass;
                if (f.boolFieldMask != 0)        fj["bool_mask"]         = f.boolFieldMask;
                fields.push_back(fj);
            }
            classData["fields"] = fields;
            return classData;
        };

        if (cmd == Renge::CMD_WALK_CLASS) {
            std::string addrStr = request.value("addr", "");
            if (addrStr.empty()) return Renge::MakeError(id, "Missing addr").dump();

            uintptr_t addr = Renge::StrToAddr(addrStr);
            // [WALKCLASS-STALE-OK] Refused BEFORE the walk when the address is not a live object. A class a level travel
            // freed either walks to nothing (painted as a blank class, no error, the panel's re-select refused as a
            // duplicate) or, walked before it was freed, is answered from WalkClassEx's memo with its OLD fields.
            // A class, struct or function is what walk_class can walk, and GObjects always holds one; refusing first
            // also keeps a stale address out of the memo. An address ANOTHER object took since is live; WalkClassEx's
            // witness check walks that one again ([WALKCLASS-MEMO-REUSE]).
            if (!IsLiveObject(addr))
                return Renge::MakeError(id, "Not a live class at " + addrStr +
                                                " -- freed (a level travel?) or never a UObject").dump();
            // [WALKCLASS-NOT-STRUCT] Live is not enough: the freed class's address may hold another kind of object now
            // (an actor), and walking that as a class answered an empty or made-up class with no error.
            if (!Ubel::IsStructKindObject(addr)) {
                const uintptr_t holderCls = Ubel::GetClass(addr);
                return Renge::MakeError(id, "Not a class or struct at " + addrStr + " -- it holds " +
                                                Ubel::GetName(addr) + " (" +
                                                (holderCls ? Ubel::GetName(holderCls) : std::string("no class")) +
                                                "); walk_class reads a class, a struct or a function").dump();
            }
            const ClassInfo& ci = Ubel::WalkClassEx(addr);

            json data;
            data["class"] = EncodeClassInfoToJson(ci);
            return Renge::MakeResponse(id, data).dump();
        }

        // === walk_class_batch: Pipe-amortised variant of walk_class.
        // Loops Ubel::WalkClassEx over addrs[] and returns one class
        // object per addr in order. Each element matches the single
        // walk_class response's "class" field byte-for-byte — both
        // paths share EncodeClassInfoToJson above. Used by
        // SdkExportService Full SDK export and DumpAllService stream
        // to collapse N round-trips into N/chunkSize. ===
        if (cmd == Renge::CMD_WALK_CLASS_BATCH) {
            if (!request.contains("addrs") || !request["addrs"].is_array()) {
                return Renge::MakeError(id, "Missing or non-array 'addrs'").dump();
            }
            std::vector<uintptr_t> addrs;
            addrs.reserve(request["addrs"].size());
            // The reply is read by position, so an entry that is no address keeps its place as an empty class.
            for (const auto& a : request["addrs"])
                addrs.push_back(a.is_string() ? Renge::StrToAddr(a.get<std::string>()) : 0);

            auto results = Aura::WalkClassesBatch(addrs);

            json classesArr = json::array();
            for (const auto& ci : results) {
                classesArr.push_back(EncodeClassInfoToJson(ci));
            }

            json data;
            data["classes"] = classesArr;
            data["count"]   = static_cast<int>(results.size());
            return Renge::MakeResponse(id, data).dump();
        }

        // list_enums: enumerate all UEnum objects with their entries
        if (cmd == Renge::CMD_LIST_ENUMS) {
            int total = Aura::GetCount();
            json enums = json::array();
            // ⛔ A cooperative abort (Tot::Requested) cuts this loop short and leaves a partial
            // array with the same shape and `ok: true`, just fewer entries. The caller cannot
            // tell that from a real answer, so the flag below is the difference between silent
            // data loss and a detectable one.
            bool truncated = false;

            for (int i = 0; i < total; ++i) {
                if ((i & 0xFFF) == 0 && Tot::Requested()) {
                    Sein::Warn("PIPE:cmd", "list_enums: aborted (client gone / shutdown) "
                               "-- returning %d enums from %d of %d objects, marked truncated",
                               static_cast<int>(enums.size()), i, total);
                    truncated = true;
                    break;  // return partial result
                }
                uintptr_t obj = Aura::GetByIndex(i);
                if (!obj) continue;

                // A UEnum or a Blueprint UserDefinedEnum, never a class-default object (Aura::IsListedEnumObject).
                // The class is tested first so only enums pay for resolving their own name.
                uintptr_t cls = Ubel::GetClass(obj);
                if (!cls) continue;
                std::string clsName = Ubel::GetName(cls);
                if (!Aura::IsListedEnumClass(clsName)) continue;
                std::string name = Ubel::GetName(obj);
                if (name.empty() || !Aura::IsListedEnumObject(clsName, name)) continue;

                // Read enum entries via cached resolver
                auto entries = Ubel::GetEnumEntries(obj);

                json enumObj;
                enumObj["addr"]      = Renge::AddrToStr(obj);
                enumObj["name"]      = name;
                enumObj["full_path"] = Ubel::GetFullName(obj);

                json entryArr = json::array();
                for (const auto& e : entries) {
                    entryArr.push_back({{"n", e.name}, {"v", e.value}});
                }
                enumObj["entries"] = entryArr;
                enums.push_back(enumObj);
            }

            json data;
            data["enums"] = enums;
            data["count"] = static_cast<int>(enums.size());
            if (truncated) data["truncated"] = true;
            // [P1-ENUMNAMES] UEnum::Names was never located on this build: every enum's entries above are empty, and
            // this says why (a walk reply does too, [CEXPORT-ENUMNAMES-NOTE]). Latched only by a search that ran to
            // completion.
            if (DynOff::bUEnumNamesFailed.load(std::memory_order_acquire)) data["enum_names_failed"] = true;
            return Renge::MakeResponse(id, data).dump();
        }

        if (cmd == Renge::CMD_WALK_FUNCTIONS) {
            std::string addrStr = request.value("addr", "");
            if (addrStr.empty()) return Renge::MakeError(id, "Missing addr").dump();

            uintptr_t addr = Renge::StrToAddr(addrStr);
            auto funcs = Ubel::WalkFunctions(addr);
            // [VND584-04] Opt-in, so a dump or an export that reads the class's own functions is unchanged: the functions
            // the class gets only through an implemented interface, which an invoke by name reaches, each with the
            // "interface" that declares it.
            if (request.value("include_interfaces", false)) {
                auto viaIface = Ubel::WalkInterfaceFunctions(addr);
                funcs.insert(funcs.end(), std::make_move_iterator(viaIface.begin()),
                             std::make_move_iterator(viaIface.end()));
            }

            json funcArr = json::array();
            for (const auto& f : funcs) {
                json fj;
                fj["name"]    = f.name;
                if (f.viaInterface)
                    fj["interface"] = Ubel::GetName(f.viaInterface);
                fj["full"]    = f.fullName;
                fj["addr"]    = Renge::AddrToStr(f.address);
                fj["flags"]   = f.functionFlags;
                fj["num_parms"]  = f.numParms;
                fj["parms_size"] = f.parmsSize;
                fj["ret_offset"] = f.returnValueOffset;
                fj["ret"]     = f.returnType;

                json params = json::array();
                for (const auto& p : f.params) {
                    json pj;
                    pj["name"]   = p.name;
                    pj["type"]   = p.typeName;
                    pj["size"]   = p.size;
                    pj["offset"] = p.offset;
                    pj["out"]    = p.isOut;
                    pj["ret"]    = p.isReturn;
                    // [EXTPR-539-540-2026-10-02] Always sent, so a reader can tell "not a parameter" (a Blueprint
                    // local in the same chain) from a DLL that predates the key.
                    pj["parm"]   = p.isParm;
                    if (!p.structType.empty())
                        pj["struct_type"] = p.structType;
                    // Invoke param picker: an object-family param's
                    // target UClass. Mirrors the field-side `obj_class` key used
                    // by walk_class. The UI's picker list is narrower: it offers
                    // a pick only where it can write one (ParamBufferBuilder).
                    if (!p.objClassName.empty())
                        pj["obj_class"] = p.objClassName;
                    if (!p.structFields.empty()) {
                        json sfArr = json::array();
                        for (const auto& sf : p.structFields) {
                            json sfj;
                            sfj["name"]   = sf.name;
                            sfj["type"]   = sf.typeName;
                            sfj["offset"] = sf.offset;
                            sfj["size"]   = sf.size;
                            // [A3-FIRE-STRUCT-BOOLMASK] additive, only for a packed bool
                            if (sf.boolFieldMask != 0) sfj["bool_mask"] = sf.boolFieldMask;
                            sfArr.push_back(sfj);
                        }
                        pj["struct_fields"] = sfArr;
                    }
                    params.push_back(pj);
                }
                fj["params"] = params;
                funcArr.push_back(fj);
            }

            json data;
            data["functions"] = funcArr;
            data["count"]     = static_cast<int>(funcArr.size());
            return Renge::MakeResponse(id, data).dump();
        }

        if (cmd == Renge::CMD_READ_MEM) {
            std::string addrStr = request.value("addr", "");
            int size = IntOf(request, "size", 256);
            if (addrStr.empty()) return Renge::MakeError(id, "Missing addr").dump();
            if (size <= 0 || size > 65536) return Renge::MakeError(id, "Invalid size").dump();

            uintptr_t addr = Renge::StrToAddr(addrStr);
            std::vector<uint8_t> buf(size);
            if (!Macht::ReadBytesSafe(addr, buf.data(), size)) {
                return Renge::MakeError(id, "Read failed").dump();
            }

            json data;
            data["bytes"] = Renge::BytesToHex(buf.data(), buf.size());
            return Renge::MakeResponse(id, data).dump();
        }

        if (cmd == Renge::CMD_WRITE_MEM) {
            std::string addrStr = request.value("addr", "");
            std::string hexBytes = request.value("bytes", "");
            if (addrStr.empty() || hexBytes.empty()) {
                return Renge::MakeError(id, "Missing addr or bytes").dump();
            }

            // STRICT parse. StrToAddr collapses a malformed address to 0 and the write
            // would then target address 0 — refused by the OS, but reported as the
            // generic "Write failed", which sends the user looking at permissions
            // instead of at their address. The live case is an unsubstituted CE
            // placeholder, e.g. "0x[ply_base]" — TryStrToAddr's own comment names it.
            uintptr_t addr = 0;
            if (!Renge::TryStrToAddr(addrStr, addr)) {
                return Renge::MakeError(id, "Invalid addr (need hex, optional 0x prefix): "
                                            + addrStr).dump();
            }
            // Reject a malformed pattern instead of writing a silently-mangled one: a
            // strtoul parse maps every non-hex character to 0x00, so "DE AD BE EF" would
            // be written as {DE,0A,0D,BE,0E} and answered ok:true.
            std::vector<uint8_t> bytes;
            if (!Renge::TryHexToBytes(hexBytes, bytes)) {
                return Renge::MakeError(id,
                    "Invalid bytes (need an even-length hex string, no separators): "
                    + hexBytes).dump();
            }
            if (bytes.empty() || bytes.size() > 65536) {
                return Renge::MakeError(id, "Invalid write size (max 65536)").dump();
            }

            // [D2-3-WRITEMEM] Data only, as it stands, for every client: making a page READWRITE for the write would
            // let this command patch code and read-only data, take execute from a code page while it ran, and restore
            // the first page's protection on every page of a write across pages.
            auto refuse = [&](const std::string& why, int32_t code) {
                auto e = Renge::MakeError(id, "Not written: " + addrStr + " " + why);
                e["code"] = code;
                return e.dump();
            };
            // [WRITEMEM-OWN-IMAGE] A background client (the MCP server) never writes the DLL's own image: its globals
            // include the CE mailbox, and a write there hands an invoke to the CE-owned poller, past the background
            // deny list. The UI's and CE's writes are not refused here. [WRITEMEM-ANY-COPY] Nor another copy's image:
            // after a take-over this copy's poller serves the earlier copy's mailbox too.
            if (conn->background.load() && Macht::RangeInAnyDumperImage(addr, bytes.size()))
                return refuse("is inside UE5Dumper's own image (the Cheat Engine mailbox and the DLL's state); an AI "
                              "client never writes there", Grimoire::WRITE_MEM_OWN_IMAGE);
            switch (Macht::ClassifyWriteRange(addr, bytes.size())) {
                case Lager::WriteTarget::Executable:
                    return refuse("is in executable memory (code); only data memory is written",
                                  Grimoire::WRITE_MEM_EXECUTABLE);
                case Lager::WriteTarget::NotWritable:
                    return refuse("is not writable as it stands (a read-only, guard or no-access page); a write "
                                  "never changes page protection", Grimoire::WRITE_MEM_NOT_WRITABLE);
                case Lager::WriteTarget::Unmapped:
                    return refuse("is not committed memory", Grimoire::WRITE_MEM_NOT_WRITABLE);
                case Lager::WriteTarget::Writable:
                    break;
            }
            std::vector<uint8_t> before(bytes.size());
            if (!Macht::ReadBytesSafe(addr, before.data(), before.size())) {
                return refuse("could not be read", Grimoire::WRITE_MEM_NOT_WRITABLE);
            }
            // `expect`: the bytes the caller read before deciding (the MCP server always sends them). Memory that holds
            // something else now was changed since -- by the user, the game or another client -- and is not
            // overwritten. Not atomic against them; it catches a change made since the read, which is what the user
            // would lose.
            if (request.contains("expect")) {
                std::vector<uint8_t> expected;
                if (!request["expect"].is_string() || !Renge::TryHexToBytes(request["expect"].get<std::string>(), expected)
                    || expected.size() != bytes.size()) {
                    return Renge::MakeError(id, "Invalid expect (need the same number of hex bytes as bytes)").dump();
                }
                if (expected != before) {
                    auto e = Renge::MakeError(id, "Not written: the memory at " + addrStr
                                                  + " changed since it was read");
                    e["code"] = Grimoire::WRITE_MEM_CHANGED;
                    e["current"] = Renge::BytesToHex(before.data(), before.size());
                    return e.dump();
                }
            }
            if (!Macht::WriteDataBytes(addr, bytes.data(), bytes.size())) {
                return Renge::MakeError(id, "Write failed").dump();
            }

            json data;
            data["before"] = Renge::BytesToHex(before.data(), before.size());
            return Renge::MakeResponse(id, data).dump();
        }

        // === walk_instance: Read live field values from a UObject instance ===
        if (cmd == Renge::CMD_WALK_INSTANCE) {
            std::string addrStr = request.value("addr", "");
            if (addrStr.empty()) return Renge::MakeError(id, "Missing addr").dump();

            uintptr_t addr = 0;
            if (!Renge::TryStrToAddr(addrStr, addr))
                return Renge::MakeError(id, "Invalid addr (not a hex number): " + addrStr).dump();
            std::string classAddrStr = request.value("class_addr", "");
            uintptr_t classAddr = 0;
            if (!classAddrStr.empty() && !Renge::TryStrToAddr(classAddrStr, classAddr))
                return Renge::MakeError(id, "Invalid class_addr (not a hex number): " + classAddrStr).dump();
            int32_t arrayLimit = IntOf(request, "array_limit", 64);
            int32_t previewLimit = IntOf(request, "preview_limit", 2);
            bool fillGaps = request.value("fill_gaps", false);
            bool lean = request.value("lean", false);

            auto result = Ubel::WalkInstance(addr, classAddr, arrayLimit, previewLimit, fillGaps);

            // Shared serialiser — walk_instance_batch emits the SAME function, so
            // single and batch responses cannot drift field-by-field.
            return Renge::MakeResponse(id, EncodeInstanceWalkToJson(result, lean)).dump();
        }

        // ── walk_instance_batch: N instance walks in ONE round-trip ──
        //
        // Justification (multipipe-eval.md §10.4): a Copy CE XML needs one walk per
        // instance, and the per-call IPC outweighs the walk itself — pure round-trip
        // overhead, exactly what collapsing N calls into one removes.
        //
        // Deliberately a trivial loop over the single-call path: that is a
        // STRUCTURAL guarantee of equivalence (layer 1 of the walk_class_batch
        // safety net), not a promise. Any cleverness here would have to be proven
        // instead of being true by construction.
        if (cmd == Renge::CMD_WALK_INSTANCE_BATCH) {
            if (!request.contains("items") || !request["items"].is_array()) {
                return Renge::MakeError(id, "Missing or non-array 'items'").dump();
            }
            // Per-batch defaults; each item may override.
            int32_t defArrayLimit   = IntOf(request, "array_limit", 64);
            int32_t defPreviewLimit = IntOf(request, "preview_limit", 2);
            bool    defFillGaps     = request.value("fill_gaps", false);
            bool    defLean         = request.value("lean", false);

            json arr = json::array();
            bool batchTruncated = false;
            for (const auto& item : request["items"]) {
                uintptr_t a = 0, ca = 0;
                int32_t arrayLimit = defArrayLimit, previewLimit = defPreviewLimit;
                bool fillGaps = defFillGaps, lean = defLean;
                // What walk_instance would refuse. A malformed element must not abort the batch — the UI's fallback
                // replays a failed chunk as single calls, and losing the whole chunk's good entries would defeat that.
                auto readItem = [&]() -> bool {
                    if (!item.is_object()) return false;
                    try {
                        const std::string as = item.value("addr", ""), cas = item.value("class_addr", "");
                        arrayLimit   = IntOf(item, "array_limit", defArrayLimit);
                        previewLimit = IntOf(item, "preview_limit", defPreviewLimit);
                        fillGaps     = item.value("fill_gaps", defFillGaps);
                        lean         = item.value("lean", defLean);
                        return !as.empty() && Renge::TryStrToAddr(as, a) && (cas.empty() || Renge::TryStrToAddr(cas, ca));
                    } catch (const json::exception&) {
                        return false;
                    } catch (const BadRequest&) {
                        return false;
                    }
                };
                if (!readItem()) { arr.push_back(json::object()); continue; }

                auto r = Ubel::WalkInstance(a, ca, arrayLimit, previewLimit, fillGaps);
                arr.push_back(EncodeInstanceWalkToJson(r, lean));

                // Same cooperative-cancel contract as every other bulk loop: a
                // disconnect mid-batch returns what is done rather than walking on.
                // ⛔ ...and SAYS SO -- see the list_enums note; a silently short batch is
                // indistinguishable from the instances simply not being there.
                if (Tot::Requested()) { batchTruncated = true; break; }
            }

            json data;
            data["instances"] = arr;
            data["count"]     = static_cast<int>(arr.size());
            if (batchTruncated) data["truncated"] = true;
            return Renge::MakeResponse(id, data).dump();
        }

        // === read_array_elements: Read scalar elements from a TArray ===
        if (cmd == Renge::CMD_READ_ARRAY_ELEMS) {
            std::string addrStr = request.value("addr", "");
            if (addrStr.empty())
                return Renge::MakeError(id, "missing 'addr'").dump();
            uintptr_t addr = Renge::StrToAddr(addrStr);

            int32_t fieldOffset = IntOf(request, "field_offset", 0);
            std::string innerAddrStr = request.value("inner_addr", "");
            uintptr_t innerAddr = innerAddrStr.empty() ? 0 : Renge::StrToAddr(innerAddrStr);
            std::string innerType = request.value("inner_type", "");
            int32_t elemSize = IntOf(request, "elem_size", 0);
            int32_t offset = IntOf(request, "offset", 0);
            int32_t limit = IntOf(request, "limit", 64);

            // [W5-STRARRAY-ELEMENTS] A string inner is a 16-byte header per element, not a scalar:
            // ReadArrayElements would publish the header's bytes as the value. The Live Walker fetches
            // the elements past the walked ones through here. Decided FIRST, because
            // the elem_size checks below guard a SCALAR stride -- a string's is the fixed header, and a
            // zeroed or garbage elem_size is exactly what that pinned stride exists to survive.
            const bool stringInner = Ubel::IsStringArrayType(innerType);
            // [WALK-FIELDPATH-ARRAY-NOELEMS] A TFieldPath element is a struct whose LAST member is the
            // path; its reader needs the engine's ElementSize, so it keeps the elem_size requirement
            // (unlike a string's pinned header) and only bypasses the scalar 256-byte ceiling.
            const bool fieldPathInner = Ubel::IsFieldPathArrayType(innerType);
            if (innerType.empty() || (!stringInner && elemSize <= 0))
                return Renge::MakeError(id, "missing inner_type or invalid elem_size").dump();

            // Validate elemSize from UI — may have cached garbage from older sessions.
            // ReadArrayElements already caps at 256, but validate explicitly here too.
            if (!stringInner && !fieldPathInner && elemSize > 256) {
                Sein::Warn("PIPE:cmd", "read_array_elements: elemSize=%d too large for '%s', rejecting",
                    elemSize, innerType.c_str());
                return Renge::MakeError(id, "elem_size too large (max 256)").dump();
            }

            auto result = stringInner
                ? Ubel::ReadStringArrayElements(addr, fieldOffset, innerType, elemSize, offset, limit)
                : fieldPathInner
                ? Ubel::ReadFieldPathArrayElements(addr, fieldOffset, elemSize, offset, limit)
                : Ubel::ReadArrayElements(addr, fieldOffset, innerAddr, innerType, elemSize, offset, limit);

            if (!result.ok)
                return Renge::MakeError(id, result.error).dump();

            json data;
            data["total"] = result.totalCount;
            data["read"] = result.readCount;
            data["inner_type"] = innerType;
            data["elem_size"] = elemSize;

            json elems = json::array();
            for (const auto& e : result.elements) {
                json ej;
                ej["i"] = e.index;
                ej["v"] = e.value;
                ej["h"] = e.hex;
                if (!e.enumName.empty())
                    ej["en"] = e.enumName;
                if (e.rawIntValue != 0 || !e.enumName.empty())
                    ej["rv"] = e.rawIntValue;
                // Pointer element fields
                if (e.ptrAddr != 0) {
                    ej["pa"] = Renge::AddrToStr(e.ptrAddr);
                    ej["pn"] = e.ptrName;
                    ej["pc"] = e.ptrClassName;
                }
                // Struct sub-fields
                if (!e.structFields.empty()) {
                    json sfs = json::array();
                    for (const auto& sf : e.structFields) {
                        json sfj = {{"n", sf.name}, {"t", sf.typeName},
                                    {"o", sf.offset}, {"s", sf.size}, {"v", sf.value}};
                        // Pointer resolution for ObjectProperty sub-fields
                        if (sf.ptrAddr != 0) {
                            sfj["pa"] = Renge::AddrToStr(sf.ptrAddr);
                            sfj["pn"] = sf.ptrName;
                            sfj["pc"] = sf.ptrClassName;
                            sfj["pca"] = Renge::AddrToStr(sf.ptrClassAddr);
                        }
                        sfs.push_back(sfj);
                    }
                    ej["sf"] = sfs;
                }
                elems.push_back(ej);
            }
            data["elements"] = elems;
            return Renge::MakeResponse(id, data).dump();
        }

        // === walk_world: Browse GWorld → PersistentLevel → Actors hierarchy ===
        if (cmd == Renge::CMD_WALK_WORLD) {
            extern uintptr_t g_cachedGWorld;

            // Allow overriding with a custom address
            std::string addrStr = request.value("addr", "");
            uintptr_t worldAddr = 0;
            bool worldLookWhole = true;
            if (!addrStr.empty()) {
                if (!Renge::TryStrToAddr(addrStr, worldAddr))
                    return Renge::MakeError(id, "Invalid addr (not a hex number): " + addrStr).dump();
            } else {
                // g_cachedGWorld is &GWorld (address of the global pointer variable).
                // Must dereference to get the actual UWorld* value.
                if (g_cachedGWorld) {
                    bool ok = Macht::ReadSafe(g_cachedGWorld, worldAddr);
                    Sein::Info("PIPE:world", "GWorld deref: &GWorld=0x%llX -> UWorld*=0x%llX (ReadSafe=%s)",
                        static_cast<unsigned long long>(g_cachedGWorld),
                        static_cast<unsigned long long>(worldAddr),
                        ok ? "ok" : "fail");
                }

                // Fallback: if AOB-resolved GWorld is null/wrong, search GObjects for a UWorld instance.
                // This handles games where the AOB pattern matched the wrong global variable.
                if (!worldAddr) {
                    Sein::Info("PIPE:world", "GWorld pointer is null, searching GObjects for UWorld...");
                    worldLookWhole = Aura::ForEach([&](int32_t idx, uintptr_t obj) -> bool {
                        uintptr_t cls = Ubel::GetClass(obj);
                        if (!cls) return true; // continue
                        std::string clsName = Ubel::GetName(cls);
                        if (clsName == "World") {
                            // Skip CDOs (Default__World) — they have null PersistentLevel
                            std::string objName = Ubel::GetName(obj);
                            if (objName.rfind("Default__", 0) == 0) {
                                Sein::Debug("PIPE:world", "Skipping CDO '%s' at 0x%llX",
                                    objName.c_str(), static_cast<unsigned long long>(obj));
                                return true; // continue
                            }
                            worldAddr = obj;
                            Sein::Info("PIPE:world", "Found UWorld '%s' via GObjects scan: 0x%llX (index=%d)",
                                objName.c_str(), static_cast<unsigned long long>(obj), idx);
                            return false; // stop
                        }
                        return true; // continue
                    });
                }
            }

            if (!worldAddr && !worldLookWhole)
                return Renge::MakeError(id, Renge::ObjectLookupCancelledText("the world")).dump();
            if (!worldAddr) return Renge::MakeError(id, "GWorld not found — no UWorld instance in GObjects").dump();

            json data;
            data["world_addr"] = Renge::AddrToStr(worldAddr);
            data["world_name"] = Ubel::GetName(worldAddr);

            // Log DynOff state for diagnostics
            Sein::Info("PIPE:world", "DynOff: FFIELD_NEXT=0x%02X FFIELD_NAME=0x%02X FPROPERTY_OFFSET=0x%02X "
                "FPROPERTY_ELEMSIZE=0x%02X FSTRUCTPROP_STRUCT=0x%02X bTaggedFFV=%d",
                DynOff::FFIELD_NEXT, DynOff::FFIELD_NAME, DynOff::FPROPERTY_OFFSET,
                DynOff::FPROPERTY_ELEMSIZE, static_cast<int>(DynOff::FSTRUCTPROP_STRUCT),
                DynOff::bTaggedFFieldVariant ? 1 : 0);

            // Walk UWorld class to find PersistentLevel field offset dynamically
            uintptr_t worldClass = Ubel::GetClass(worldAddr);
            if (!worldClass) return Renge::MakeError(id, "Cannot read UWorld class").dump();

            ClassInfo worldCI = Ubel::WalkClass(worldClass);
            Sein::Info("PIPE:world", "UWorld class '%s' at 0x%llX, %zu fields, propsSize=%d",
                worldCI.Name.c_str(), static_cast<unsigned long long>(worldClass),
                worldCI.Fields.size(), worldCI.PropertiesSize);

            // Find PersistentLevel field (ObjectProperty)
            uintptr_t levelAddr = 0;
            int persistentLevelOffset = 0;
            bool foundPersistentLevel = false;
            for (const auto& f : worldCI.Fields) {
                if (f.Name == "PersistentLevel" && f.Size >= 8) {
                    foundPersistentLevel = true;
                    persistentLevelOffset = f.Offset;
                    Macht::ReadSafe(worldAddr + f.Offset, levelAddr);
                    Sein::Info("PIPE:world", "PersistentLevel: offset=%d, levelAddr=0x%llX",
                        persistentLevelOffset, static_cast<unsigned long long>(levelAddr));
                    break;
                }
            }

            if (!foundPersistentLevel) {
                // Diagnostic: dump all field names + raw FName data for debugging
                Sein::Warn("PIPE:world", "PersistentLevel NOT found in %zu UWorld fields. Dumping first 10:",
                    worldCI.Fields.size());
                int dumpCount = 0;
                for (const auto& f : worldCI.Fields) {
                    if (dumpCount >= 10) break;
                    Sein::Warn("PIPE:world", "  field[%d]: name='%s' type='%s' off=%d size=%d addr=0x%llX",
                        dumpCount, f.Name.c_str(), f.TypeName.c_str(), f.Offset, f.Size,
                        static_cast<unsigned long long>(f.Address));
                    ++dumpCount;
                }

                // Diagnostic: try reading FName at alternate offsets (0x20, 0x28, 0x30) on first FField
                if (!worldCI.Fields.empty()) {
                    uintptr_t firstFF = worldCI.Fields[0].Address;
                    for (int probe = 0x18; probe <= 0x38; probe += 4) {
                        int32_t ci = 0;
                        if (Macht::ReadSafe(firstFF + probe, ci) && ci > 0 && ci < 0x00FFFFFF) {
                            std::string probeName = Serie::GetString(ci);
                            Sein::Warn("PIPE:world", "  probe FField+0x%02X: compIdx=%d -> '%s'",
                                probe, ci, probeName.c_str());
                        }
                    }
                }

                data["error"] = "PersistentLevel field not found in UWorld class (WalkClass returned "
                    + std::to_string(worldCI.Fields.size()) + " fields)";
                Sein::Warn("PIPE:world", "%s", data["error"].get<std::string>().c_str());
                return Renge::MakeResponse(id, data).dump();
            }
            if (!levelAddr) {
                data["error"] = "PersistentLevel is null (CDO or uninitialized world instance)";
                Sein::Warn("PIPE:world", "%s", data["error"].get<std::string>().c_str());
                return Renge::MakeResponse(id, data).dump();
            }

            data["level_addr"] = Renge::AddrToStr(levelAddr);
            data["level_name"] = Ubel::GetName(levelAddr);
            data["level_offset"] = persistentLevelOffset;

            json actors = json::array();
            int actorLimit = (std::max)(1, IntOf(request, "limit", 200));   // below one the pass counts nothing

            // === The actor list is DERIVED from Outer, not read from ULevel::Actors ===
            //
            // `ULevel::Actors` is declared with NO UPROPERTY (Engine/Classes/Engine/
            // Level.h:428-429), so a reflected field lookup can never match it, and a
            // fuzzy one could bind "Actors" to DestroyedReplicatedStaticActors, which IS
            // reflected. There is no native offset to detect either: SpawnActor
            // outers every actor to the level it adds it to, so one GObjects pass over
            // "objects derived from AActor whose Outer is this level" reconstructs the
            // list with no offset detection, no latch and no constant.
            //
            // Deriving from AActor is MANDATORY: ULevelActorContainer and UModelComponent
            // are outered to the level too, so an outer-only test would list them here.
            int actorTotal = -1;
            int32_t derivedTotal = 0;
            auto levelActors = Aura::FindActorsInLevel(levelAddr, actorLimit, &derivedTotal);
            static const std::unordered_set<std::string> kActorComponentBase{ "ActorComponent" };

            if (levelActors.aborted) {
                // A cancelled pass must not publish a total: `0` would positively assert
                // an empty level where -1 documents "never fully read".
                data["error"] = "actor enumeration was cancelled (client gone / shutdown) "
                                "— the list below is partial and the total is unknown";
            } else if (derivedTotal == 0 && levelActors.scanned > 0) {
                data["error"] = "no live UObject derived from AActor is outered to this level "
                                "— this list is DERIVED from the Outer back-reference, not read "
                                "from ULevel::Actors (which carries no UPROPERTY and is "
                                "invisible to reflection)";
            } else {
                actorTotal = derivedTotal;
            }

            for (const auto& sr : levelActors.results) {
                json actorItem;
                actorItem["addr"]  = Renge::AddrToStr(sr.addr);
                actorItem["name"]  = sr.name;
                actorItem["index"] = Ubel::GetIndex(sr.addr);
                actorItem["class"] = sr.className;

                // Components, structurally — for the SAME reason. AActor::OwnedComponents
                // is a private `TSet<TObjectPtr<UActorComponent>>` with no UPROPERTY
                // (GameFramework/Actor.h:4331), so a reflection lookup cannot find it:
                // the field is not reflected, and it is a TSet, not an ArrayProperty.
                // Same shape Edel uses for "owned components of the PC/Pawn".
                // The pointer cap only bounds the work: components are sorted out below, and may lie behind a long list.
                std::vector<Aura::OutgoingPtr> edges;
                Aura::CollectOutgoingObjectPtrs(sr.addr, edges, /*cap=*/4096);
                json comps = json::array();
                std::unordered_set<uintptr_t> seenComps;
                for (const auto& e : edges) {
                    if (comps.size() >= 64) break;
                    uintptr_t compAddr = e.target;
                    if (!compAddr || !seenComps.insert(compAddr).second) continue;
                    if (!Aura::ClassDerivesFromAny(Ubel::GetClass(compAddr), kActorComponentBase))
                        continue;
                    // A UActorComponent's Outer IS its actor — exactly one hop. This is
                    // what keeps a pointer to a SHARED object (another actor, the world,
                    // the GameInstance) from being reported as a component of this one.
                    if (Ubel::GetOuter(compAddr) != sr.addr) continue;

                    json compItem;
                    compItem["addr"] = Renge::AddrToStr(compAddr);
                    compItem["name"] = Ubel::GetName(compAddr);
                    uintptr_t compCls = Ubel::GetClass(compAddr);
                    compItem["class"] = compCls ? Ubel::GetName(compCls) : "";
                    comps.push_back(compItem);
                }
                actorItem["components"] = comps;

                actors.push_back(actorItem);
            }

            data["actors"]      = actors;
            data["actor_count"] = static_cast<int>(actors.size());
            // actor_count is the PAGE size; actor_total is the whole level. -1 = never
            // fully read (see the errors above).
            data["actor_total"] = actorTotal;
            // ONE source. Deriving this here from actorTotal as well would be two flags
            // computed by different code paths, free to disagree — so take
            // the flag the pass itself produced.
            data["truncated"]   = levelActors.truncated;
            return Renge::MakeResponse(id, data).dump();
        }

        // === find_instances: Search GObjects for instances of a given class ===
        if (cmd == Renge::CMD_FIND_INSTANCES) {
            std::string className = request.value("class_name", "");
            std::string nameFilter = request.value("name_filter", "");
            bool exactMatch = request.value("exact_match", false);
            int limit = IntOf(request, "limit", 500);
            // Clamp the configurable cap: <1 would return nothing; the 50000 ceiling
            // bounds a pathological broad search to a ~6-9MB single payload (the scan
            // walks all of GObjects either way; this only bounds the returned list).
            if (limit < 1) limit = 1;
            if (limit > 50000) limit = 50000;
            bool newestFirst = request.value("newest_first", false);
            // Server-side class-noise filter: skip these classes BEFORE the cap so a
            // wanted instance past the cap survives once noise is excluded. The UI
            // re-runs find_instances whenever the class-noise picker changes.
            std::vector<std::string> excludeClasses = ParseExcludeClasses(request);
            // Either query is sufficient: class-only (legacy), name-only, or both
            // (AND). Only an empty-empty request is rejected.
            if (className.empty() && nameFilter.empty())
                return Renge::MakeError(id, "Missing class_name or name_filter").dump();

            // buildHistogram=true: full-pool class tally + exclude-before-cap (the
            // pipe path always needs the picker histogram).
            auto rset = Aura::FindInstancesByClass(className, exactMatch, limit, newestFirst, nameFilter, excludeClasses, /*buildHistogram=*/true);

            // Diagnostic: if name resolution ratio is low, dump FNamePool state
            if (rset.nonNull > 1000 && rset.named > 0) {
                double namedRatio = static_cast<double>(rset.named) / rset.nonNull;
                if (namedRatio < 0.70) {
                    Sein::Warn("PIPE:find", "Low name resolution ratio: %.1f%% (%d/%d) — running FNamePool diagnostics",
                                 namedRatio * 100, rset.named, rset.nonNull);
                    Serie::LogDiagnostics();
                }
            }

            json instances = json::array();
            for (const auto& sr : rset.results) {
                json item;
                item["addr"]  = Renge::AddrToStr(sr.addr);
                item["index"] = sr.index;
                item["name"]  = sr.name;
                item["class"] = sr.className;
                // UClass* — key for find_functions_by_class ("Find Func" on a row).
                item["class_addr"] = sr.classAddr ? Renge::AddrToStr(sr.classAddr) : "";
                item["outer"] = Renge::AddrToStr(sr.outer);
                instances.push_back(item);
            }

            json data;
            data["total"]          = static_cast<int>(rset.results.size());
            data["scanned"]        = rset.scanned;
            data["non_null"]       = rset.nonNull;
            data["named"]          = rset.named;
            data["truncated"]      = rset.truncated;
            data["instances"]      = instances;
            // Class-noise picker: full-pool histogram (Top-40) + true distinct count,
            // mirroring the value-scan begin/refine responses.
            data["class_histogram"] = HistogramToJson(rset.classHistogram, kClassHistogramMaxRows);
            data["class_distinct"]  = rset.classDistinct;
            // std::move — find_instances caps at 50000 rows.
            return Renge::MakeResponse(id, std::move(data)).dump();
        }

        // === find_objects_with_outer: the objects one object owns by Outer === [LW-OWNED-OBJECTS]
        if (cmd == Renge::CMD_FIND_OBJECTS_WITH_OUTER) {
            uintptr_t outer = 0;
            int limit = 0;
            if (!Aura::ParseObjectsWithOuterRequest(request, outer, limit))
                return Renge::MakeError(id, "Missing or invalid addr").dump();
            return Renge::MakeResponse(id, Aura::ObjectsWithOuterToJson(Aura::FindObjectsWithOuter(outer, limit))).dump();
        }

        // === find_live_instance: one live object of a class or a subclass, or none === [MAINWINDOW-NAVIGATE-EXACT-NAME]
        // Aura::FindLiveInstanceOf: the derivation walk the Console's Run resolves through, never a template nor a
        // destroyed object, one a Debug Camera controller is or owns only when nothing else is live -- plus its own
        // rules (Aura.h). The class default object it can answer is an invoke's fallback (a static function runs on
        // one) and answers none here: Live Walker opened on a template, or a path search started from one, is what this
        // exists to stop.
        if (cmd == Renge::CMD_FIND_LIVE_INSTANCE) {
            const std::string className = request.value("class_name", "");
            if (className.empty()) return Renge::MakeError(id, "Missing class_name").dump();
            const Aura::UserInstance found = Aura::FindLiveInstanceOf(className);
            // A cut-short walk is not "none": a live object may sit past where it stopped.
            if (found.pick == Aura::UserPick::Cancelled)
                return Renge::MakeError(id, Renge::LiveInstanceLookupCancelledText(className)).dump();
            const bool live = found.pick == Aura::UserPick::Live || found.pick == Aura::UserPick::DebugCameraOwned;
            json data;
            data["scanned"] = found.scanned;
            data["pick"]    = live ? Aura::UserPickWire(found.pick) : "none";
            if (live) {
                data["addr"]       = Renge::AddrToStr(found.obj);
                data["name"]       = Ubel::GetName(found.obj);
                data["class"]      = Ubel::GetName(found.cls);
                data["class_addr"] = Renge::AddrToStr(found.cls);
            }
            return Renge::MakeResponse(id, std::move(data)).dump();
        }

        // === search_properties: Keyword search across all UClass properties ===
        if (cmd == Renge::CMD_SEARCH_PROPERTIES) {
            std::string query = request.value("query", "");
            bool gameOnly = request.value("game_only", true);
            int limit = IntOf(request, "limit", 200);
            // Clamp the configurable cap, same ceiling and same reason as
            // CMD_FIND_INSTANCES above: <1 would return nothing, and 50000 bounds a
            // pathological broad query to one sane payload. The class walk is exhaustive
            // either way — this only bounds the returned list. [PROPSEARCHCAP-2026-08-19]
            //
            // ⚠ The DEFAULT stays 200. This is the wire default for an older client that
            // sends no "limit" at all, and raising it would silently change that client's
            // behaviour; the UI always sends one.
            if (limit < 1) limit = 1;
            if (limit > 50000) limit = 50000;
            // Opt-in deep descent into nested struct + container-element schemas
            // (default off — keeps the shallow direct-field search fast).
            bool deep = request.value("deep", false);

            // Parse optional type filter
            std::vector<std::string> typeFilter;
            if (request.contains("types") && request["types"].is_array()) {
                for (const auto& t : request["types"]) {
                    if (t.is_string()) typeFilter.push_back(t.get<std::string>());
                }
            }

            // Either query or typeFilter must constrain the search — empty
            // both would scan every property in every class. SearchProperties
            // tolerates an empty query (substring-find returns 0 on empty
            // pattern), so allow it when typeFilter is non-empty.
            if (query.empty() && typeFilter.empty()) {
                return Renge::MakeError(id, "Missing query or type filter").dump();
            }

            auto searchResult = Aura::SearchProperties(query, typeFilter, gameOnly, limit, deep);

            json matches = json::array();
            for (const auto& m : searchResult.results) {
                json item;
                item["class_name"]  = m.className;
                item["class_addr"]  = Renge::AddrToStr(m.classAddr);
                item["class_path"]  = m.classPath;
                item["super_name"]  = m.superName;
                item["prop_name"]   = m.propName;
                item["prop_type"]   = m.propType;
                item["prop_offset"] = m.propOffset;
                item["prop_size"]   = m.propSize;
                item["struct_type"] = m.structType;
                item["inner_type"]  = m.innerType;
                // CPF_* reflection flags (auto-detect scorer gating) — hex
                // string so the uint64 high bits survive; omitted when 0.
                if (m.propertyFlags != 0)
                    item["prop_flags"] = Renge::AddrToStr(m.propertyFlags);
                // Inheritance-aware fields -- after dedup,
                // class_name == defining_class_name (we keep both for
                // forward compat in case the dedup story changes).
                item["defining_class_name"] = m.definingClassName;
                item["defining_class_addr"] = Renge::AddrToStr(m.definingClassAddr);
                item["defining_class_path"] = m.definingClassPath;
                item["inherited_by_count"]  = m.inheritedByCount;
                // FProperty* address — the key for find_property_xrefs
                // ("which methods use this field?"). Populated during the
                // field walk regardless of preview.
                item["field_addr"] = Renge::AddrToStr(m.fieldAddr);
                // BoolProperty FieldMask — the single bit this bool owns inside
                // its byte. Populated from the class field walk (not the preview
                // pass), so it is present whether or not a representative
                // instance was found. Emitted ONLY when non-zero, and the DLL
                // only ever sets it after reading FieldSize == 1 with a
                // single-bit mask — so "present" means "packed bitfield, and the
                // bit is in the byte at prop_offset".
                //
                // Freeze needs this: without it the generated script would write a
                // whole byte over a bit-packed bool, clobbering up to 7 siblings
                // and — when the mask is not 0x01 — never setting the intended
                // bool at all.
                //
                // ⚠ ABSENT does not mean native: it is a native whole-byte bool OR
                // an unresolved layout (the probe missed; the byte may hold up to 8
                // packed bools). `bool_native` is what tells them apart, exactly as
                // on walk_instance, and only a native bool may take a whole-byte
                // write. [A3-BOOL-NATIVE-NOWRITE] [BOOL-NATIVE-SEARCH]
                if (m.boolFieldMask != 0)
                    item["bool_mask"] = m.boolFieldMask;
                if (m.boolNative) item["bool_native"] = true;
                // Deep-mode nested leaf: prop_name carries a dotted path and
                // there is no class-absolute address. UI gates Copy Offset /
                // Freeze off this flag and keeps finder + Find Funcs. Omitted
                // (defaults false on the C# side) for shallow rows.
                if (m.isNested)
                    item["is_nested"] = true;
                if (!m.preview.empty())
                    item["preview"] = m.preview;
                matches.push_back(item);
            }

            json data;
            data["total"]           = static_cast<int>(searchResult.results.size());
            data["scanned_classes"] = searchResult.scannedClasses;
            // The objects actually walked, not the pool size.
            data["scanned_objects"] = searchResult.scannedObjects;
            // Additive: a client that ignores these is unaffected. Without them
            // a capped search is indistinguishable from a complete one that found
            // everything, which is how "the scan missed my field" gets reported.
            data["truncated"]       = searchResult.truncated;
            data["aborted"]         = searchResult.aborted;
            data["results"]         = matches;
            return Renge::MakeResponse(id, data).dump();
        }

        // === search_properties_batch: Multi-keyword variant of search_properties.
        // Walks GObjects + class fields ONCE and checks every property
        // against ALL queries. Used by the Interesting Properties tab
        // to fan 36 seed keywords into a single round-trip — drops wall
        // time from ~42s (sequential pipe calls) to ~1.5s on a 4400-
        // class game. Wire schema mirrors search_properties' result rows
        // exactly, just wrapped in a per-query envelope so the C# side
        // can attribute matches back to their seed keyword. ===
        if (cmd == Renge::CMD_SEARCH_PROPERTIES_BATCH) {
            // Required: queries[] array of non-empty strings.
            if (!request.contains("queries") || !request["queries"].is_array()
                || request["queries"].empty()) {
                return Renge::MakeError(id, "Missing or empty 'queries' array").dump();
            }
            std::vector<std::string> queries;
            for (const auto& q : request["queries"]) {
                if (q.is_string()) {
                    auto s = q.get<std::string>();
                    if (!s.empty()) queries.push_back(s);
                }
            }
            if (queries.empty()) {
                return Renge::MakeError(id, "All queries empty after filtering").dump();
            }

            bool gameOnly = request.value("game_only", true);
            int limit = std::clamp(IntOf(request, "limit", 200), 1, 50000);   // per query; search_properties' own range

            std::vector<std::string> typeFilter;
            if (request.contains("types") && request["types"].is_array()) {
                for (const auto& t : request["types"]) {
                    if (t.is_string()) typeFilter.push_back(t.get<std::string>());
                }
            }

            auto batchResults = Aura::SearchPropertiesBatch(
                queries, typeFilter, gameOnly, limit, /*withPreviews=*/false);

            json perQuery = json::array();
            int totalScannedClasses = batchResults.empty() ? 0 : batchResults[0].scannedClasses;
            int totalScannedObjects = batchResults.empty() ? 0 : batchResults[0].scannedObjects;
            int grandTotal = 0;
            for (size_t qi = 0; qi < queries.size() && qi < batchResults.size(); ++qi) {
                const auto& sr = batchResults[qi];
                grandTotal += static_cast<int>(sr.results.size());
                json matches = json::array();
                for (const auto& m : sr.results) {
                    json item;
                    item["class_name"]  = m.className;
                    item["class_addr"]  = Renge::AddrToStr(m.classAddr);
                    item["class_path"]  = m.classPath;
                    item["super_name"]  = m.superName;
                    item["prop_name"]   = m.propName;
                    item["prop_type"]   = m.propType;
                    item["prop_offset"] = m.propOffset;
                    item["prop_size"]   = m.propSize;
                    item["struct_type"] = m.structType;
                    item["inner_type"]  = m.innerType;
                    if (m.propertyFlags != 0)
                        item["prop_flags"] = Renge::AddrToStr(m.propertyFlags);
                    item["defining_class_name"] = m.definingClassName;
                    item["defining_class_addr"] = Renge::AddrToStr(m.definingClassAddr);
                    item["defining_class_path"] = m.definingClassPath;
                    item["inherited_by_count"]  = m.inheritedByCount;
                    // FProperty* address for find_property_xrefs (set during
                    // the field walk, so available even on this no-preview path).
                    item["field_addr"] = Renge::AddrToStr(m.fieldAddr);
                    // BoolProperty FieldMask + native flag — see the single-query
                    // encoder above for the full contract. Also set during the field
                    // walk, so this no-preview path carries them too; Interesting
                    // Properties' batch cheat table freezes from these rows.
                    // [BOOL-NATIVE-SEARCH]
                    if (m.boolFieldMask != 0)
                        item["bool_mask"] = m.boolFieldMask;
                    if (m.boolNative) item["bool_native"] = true;
                    // Note: preview omitted intentionally — batch path skips
                    // Phase-2 instance scan; no caller of the batch path
                    // displays a preview.
                    matches.push_back(item);
                }
                json envelope;
                envelope["query"] = queries[qi];
                envelope["results"] = matches;
                envelope["match_count"] = static_cast<int>(sr.results.size());
                // Per-query: the batch loop stops when EVERY query is full, so one
                // seed keyword can be capped while another swept the whole pool.
                envelope["truncated"]   = sr.truncated;
                perQuery.push_back(envelope);
            }

            json data;
            data["query_count"]     = static_cast<int>(queries.size());
            data["total"]           = grandTotal;
            data["scanned_classes"] = totalScannedClasses;
            data["scanned_objects"] = totalScannedObjects;   // walked, not pool size
            data["aborted"]         = !batchResults.empty() && batchResults[0].aborted;
            data["per_query"]       = perQuery;
            return Renge::MakeResponse(id, data).dump();
        }

        // === begin_value_scan: CE-style First Scan. Walks GObjects +
        // UProperty metadata for every UPROPERTY-declared field of the
        // requested DataType across all UObject instances, applies the
        // (scan_type, value[, value2]) predicate, and returns enriched
        // candidates + a session_id for follow-up refine_value_scan
        // calls. See Radar.h for the lifecycle contract.
        //
        // Native C++ fields (non-UPROPERTY) are intentionally NOT
        // scanned -- the UI's Value Search tab MUST surface this caveat
        // in a banner. See memory project_value_search_caveats.
        if (cmd == Renge::CMD_BEGIN_VALUE_SCAN) {
            std::string dtStr = request.value("data_type", "");
            std::string stStr = request.value("scan_type", "Exact");
            std::string valStr = request.value("value", "");
            std::string val2Str = request.value("value2", "");
            bool gameOnly = request.value("game_only", true);
            int  maxResults = (std::max)(1, IntOf(request, "max_results", 50000));
            // Displayed-integer rounding mode: Float/Double values are reduced to
            // the integer the game shows before comparing; integer types only
            // consult it to coerce a fractional target/bound. Default Round
            // (half-away); unknown / absent falls back to Round.
            Radar::RoundMode roundMode = Radar::RoundMode::Round;
            Radar::TryParseRoundMode(request.value("rounding_mode", "Round"), roundMode);
            // String scans only: opt-in case sensitivity. Default is
            // CE-style case-insensitive matching.
            bool caseSensitive = request.value("case_sensitive", false);
            // Parallel GObjects walk. Default true (fast). The UI sends
            // parallel=false to force a single-threaded scan when the user wants
            // to avoid concurrent cross-thread reads that some games' anti-tamper
            // flags — slower but stealthier.
            bool parallel = request.value("parallel", true);
            // Per-object batch body read. Default true (fewer SEH reads + better
            // locality). UI sends batch_read=false to force one read per field.
            bool batchRead = request.value("batch_read", true);
            // Opt-in deep-container pass (default off): reach values buried in
            // deeply-nested containers the auto heuristic doesn't flag.
            bool deep = request.value("deep", false);
            // Native-C (opt-in, default off): also scan each object's
            // unmanaged holes (non-UPROPERTY bytes) for the value, at native_align
            // stride (1/2/4/8, default 4). newest_first walks GObjects high-index
            // first so truncated results keep the newest instances (the UI couples
            // newest_first on by default with native_c).
            bool nativeC     = request.value("native_c", false);
            int32_t nativeAlign = IntOf(request, "native_align", 4);
            bool newestFirst = request.value("newest_first", false);
            // User-adjustable scan deadline (Value Search "Timeout" slider, 10-60s).
            // Default 15000ms. Clamp to a sane band so a malformed request can't
            // hang the scan thread forever or starve it below a useful budget.
            int32_t deadlineMs = IntOf(request, "deadline_ms", 15000);
            if (deadlineMs < 1000)   deadlineMs = 1000;
            if (deadlineMs > 300000) deadlineMs = 300000;
            // "Auto detect Engine/System noise" pre-filter (opt-in, default off):
            // skip pure engine/system classes at the source so their instances never
            // enter the candidate set. Gameplay guardrail (Pawn/Actor/component/...)
            // is enforced DLL-side, so a player Pawn's X/Y/Z is never skipped.
            bool autoSkipNoise = request.value("auto_skip_noise", false);

            Radar::DataType dt;
            if (!Radar::TryParseDataType(dtStr, dt)) {
                return Renge::MakeError(id, "Unknown data_type: " + dtStr).dump();
            }
            Radar::ScanType st;
            if (!Radar::TryParseScanType(stStr, st)) {
                return Renge::MakeError(id, "Unknown scan_type: " + stStr).dump();
            }
            if (!Radar::IsFirstScanType(st)) {
                return Renge::MakeError(id, "scan_type '" + stStr +
                    "' is only valid for refine (no prevValue on first scan)").dump();
            }
            if (!Radar::IsScanTypeValidFor(dt, st)) {
                return Renge::MakeError(id, "scan_type '" + stStr +
                    "' is not valid for data_type '" + dtStr + "'").dump();
            }

            const bool isString = Radar::IsStringDataType(dt);
            const bool isVector = Radar::IsVectorDataType(dt);
            const bool isMulti  = Radar::IsMultiNumericDataType(dt);

            // Sized for the widest target that crosses into Aura: a canonical
            // 3-double vector (24B). Scalar targets use the low 8 bytes.
            uint8_t targetBytes[Radar::VECTOR_CANON_BYTES] = {};
            uint8_t target2Bytes[Radar::VECTOR_CANON_BYTES] = {};
            std::string targetString;
            const uint8_t* target2Ptr = nullptr;
            // Multi-numeric meta scan: per-width target sets replace the
            // single byte buffer. Built once here, pointed at by the
            // pointers passed to ScanForValue.
            Radar::NumericTargetSet multiTargets, multiTargets2;
            const Radar::NumericTargetSet* multiPtr  = nullptr;
            const Radar::NumericTargetSet* multiPtr2 = nullptr;

            if (isString) {
                // String scans take the user's needle verbatim. Empty
                // needle is rejected at the C# layer; defensively
                // accept here so Refine-with-empty (rare) still works.
                targetString = valStr;
            } else if (isVector) {
                if (!ParseVectorBytes(valStr, targetBytes)) {
                    return Renge::MakeError(id, "Invalid 'value' for data_type " + dtStr +
                        " (expected 'X,Y,Z' float triple)").dump();
                }
                if (st == Radar::ScanType::Between) {
                    if (!ParseVectorBytes(val2Str, target2Bytes)) {
                        return Renge::MakeError(id, "Between requires 'value2' for data_type " + dtStr +
                            " (expected 'X,Y,Z' float triple)").dump();
                    }
                    target2Ptr = target2Bytes;
                }
            } else if (isMulti) {
                if (!Radar::BuildNumericTargets(dt, valStr, multiTargets, roundMode, st)) {
                    return Renge::MakeError(id, "Invalid 'value' for data_type " + dtStr +
                        " (does not fit any numeric width)").dump();
                }
                multiPtr = &multiTargets;
                if (st == Radar::ScanType::Between) {
                    if (!Radar::BuildNumericTargets(dt, val2Str, multiTargets2, roundMode)) {
                        return Renge::MakeError(id, "Between requires a valid 'value2' for data_type " + dtStr).dump();
                    }
                    // [A4-AB4-BETWEEN] first scan: both bounds JOINTLY, clamped per width (the checks above keep
                    // their messages for a bound that parses as nothing).
                    if (!Radar::BuildNumericBetweenTargets(dt, valStr, val2Str, multiTargets, multiTargets2, roundMode)) {
                        return Renge::MakeError(id, "Between range '" + valStr + "'..'" + val2Str +
                            "' covers no numeric width of " + dtStr).dump();
                    }
                    multiPtr2 = &multiTargets2;
                }
            } else {
                if (!ParseValueBytes(dt, valStr, targetBytes, roundMode)) {
                    return Renge::MakeError(id, "Invalid 'value' for data_type " + dtStr).dump();
                }
                if (st == Radar::ScanType::Between) {
                    if (!ParseValueBytes(dt, val2Str, target2Bytes, roundMode)) {
                        return Renge::MakeError(id, "Between requires 'value2' for data_type " + dtStr).dump();
                    }
                    target2Ptr = target2Bytes;
                }
            }

            auto scanResult = Aura::ScanForValue(
                dt, st, targetBytes, target2Ptr, gameOnly, maxResults,
                roundMode, targetString, caseSensitive, multiPtr, multiPtr2,
                parallel, batchRead, deep, nativeC, nativeAlign, newestFirst, deadlineMs,
                autoSkipNoise);

            uint64_t sessionId = Radar::SessionManager::Instance().Begin(conn->seq,
                dt, std::move(scanResult.candidates),
                std::move(scanResult.descriptors), std::move(scanResult.instances));

            // The DLL session OWNS the full candidate set; the UI is a
            // windowed view. Return `total` (full count) + only the FIRST PAGE
            // in scan order. The UI pages / filters / sorts via the separate
            // query_candidates command (server-side over the full set), so the
            // reply's size follows page_size, not the candidate count.
            int pageSize = IntOf(request, "page_size", 1000);
            if (pageSize < 0) pageSize = 0;
            json candidates = json::array();
            int totalCount = 0;
            json histogram = json::array();
            int classDistinct = 0;
            const bool viewed = Radar::SessionManager::Instance().ViewWith(conn->seq, sessionId,
                [&](const Radar::Session& sess) {
                    totalCount = static_cast<int>(sess.candidates.size());
                    const int n = (std::min)(pageSize, totalCount);
                    for (int i = 0; i < n; ++i)
                        candidates.push_back(CandidateToJson(
                            sess.candidates[i], sess.dt, sess.descriptors, sess.instances));
                    // Class-noise histogram over the FULL set (top 40 + distinct count).
                    auto hist = Radar::BuildClassHistogram(sess.candidates, sess.descriptors);
                    classDistinct = static_cast<int>(hist.size());
                    histogram = HistogramToJson(hist, kClassHistogramMaxRows);
                });
            // A session gone between its Begin and this read (Stop's DropAll) is not answered as an empty one.
            if (!viewed) return Renge::MakeError(id, "session_not_found").dump();

            json data;
            data["session_id"]      = sessionId;
            data["data_type"]       = Radar::NameOf(dt);
            data["total"]           = totalCount;
            data["page_size"]       = pageSize;
            data["scanned_classes"] = scanResult.stats.scannedClasses;
            data["scanned_objects"] = scanResult.stats.scannedObjects;
            data["duration_ms"]     = static_cast<int64_t>(scanResult.stats.durationMs);
            data["deadline_hit"]    = scanResult.stats.deadlineHit;
            data["candidates"]      = candidates;
            data["class_histogram"] = histogram;
            data["class_distinct"]  = classDistinct;
            return Renge::MakeResponse(id, data).dump();
        }

        // === refine_value_scan: CE-style Next Scan. Re-reads each
        // candidate's bytes, prunes with the (scan_type, value[, value2])
        // predicate. prev-value scan types (Changed / Unchanged /
        // Increased / Decreased) compare against the candidate's last
        // observed bytes; targeted scan types (Exact / Bigger / Smaller
        // / Between) compare against the supplied value(s). Updates
        // prevValue on survivors so the NEXT refine compares against
        // bytes captured during THIS refine. ===
        if (cmd == Renge::CMD_REFINE_VALUE_SCAN) {
            uint64_t sessionId = request.value("session_id", 0ULL);
            if (sessionId == 0) {
                return Renge::MakeError(id, "Missing or zero session_id").dump();
            }
            std::string stStr = request.value("scan_type", "");
            std::string valStr = request.value("value", "");
            std::string val2Str = request.value("value2", "");
            // Displayed-integer rounding mode.
            Radar::RoundMode roundMode = Radar::RoundMode::Round;
            Radar::TryParseRoundMode(request.value("rounding_mode", "Round"), roundMode);
            bool caseSensitive = request.value("case_sensitive", false);

            Radar::ScanType st;
            if (!Radar::TryParseScanType(stStr, st)) {
                return Renge::MakeError(id, "Unknown scan_type: " + stStr).dump();
            }

            // Like begin, refine returns `total` (surviving count) + only
            // the FIRST PAGE in scan order; the UI re-pages/filters/sorts via
            // query_candidates over the pruned set.
            int pageSize = IntOf(request, "page_size", 1000);
            if (pageSize < 0) pageSize = 0;
            int totalCount = 0;
            Radar::DataType dtCaptured = Radar::DataType::Int32;
            json candidates = json::array();
            json histogram = json::array();
            int classDistinct = 0;
            Aura::ValueScanStats stats;
            bool parseFailed = false;
            bool scanTypeInvalid = false;
            bool found = Radar::SessionManager::Instance().RefineWith(conn->seq, sessionId,
                [&](Radar::Session& sess) {
                    const Radar::DataType dt = sess.dt;
                    auto& cs = sess.candidates;
                    dtCaptured = dt;
                    if (!Radar::IsScanTypeValidFor(dt, st)) {
                        scanTypeInvalid = true;
                        return;
                    }

                    const bool isString = Radar::IsStringDataType(dt);
                    const bool isVector = Radar::IsVectorDataType(dt);
                    const bool isMulti  = Radar::IsMultiNumericDataType(dt);

                    // Canonical 3-double vector target (24B); scalars use the
                    // low 8 bytes. See the first-scan handler above.
                    uint8_t targetBytes[Radar::VECTOR_CANON_BYTES] = {};
                    uint8_t target2Bytes[Radar::VECTOR_CANON_BYTES] = {};
                    const uint8_t* tgtPtr  = nullptr;
                    const uint8_t* tgt2Ptr = nullptr;
                    std::string targetString;
                    Radar::NumericTargetSet multiTargets, multiTargets2;
                    const Radar::NumericTargetSet* multiPtr  = nullptr;
                    const Radar::NumericTargetSet* multiPtr2 = nullptr;

                    if (!Radar::IsPrevValueScanType(st)) {
                        if (isString) {
                            targetString = valStr;
                        } else if (isVector) {
                            if (!ParseVectorBytes(valStr, targetBytes)) {
                                parseFailed = true;
                                return;
                            }
                            tgtPtr = targetBytes;
                            if (st == Radar::ScanType::Between) {
                                if (!ParseVectorBytes(val2Str, target2Bytes)) {
                                    parseFailed = true;
                                    return;
                                }
                                tgt2Ptr = target2Bytes;
                            }
                        } else if (isMulti) {
                            if (!Radar::BuildNumericTargets(dt, valStr, multiTargets, roundMode, st)) {
                                parseFailed = true;
                                return;
                            }
                            multiPtr = &multiTargets;
                            if (st == Radar::ScanType::Between) {
                                if (!Radar::BuildNumericTargets(dt, val2Str, multiTargets2, roundMode)) {
                                    parseFailed = true;
                                    return;
                                }
                                // [A4-AB4-BETWEEN] refine: both bounds jointly
                                if (!Radar::BuildNumericBetweenTargets(dt, valStr, val2Str, multiTargets,
                                                                       multiTargets2, roundMode)) {
                                    parseFailed = true;
                                    return;
                                }
                                multiPtr2 = &multiTargets2;
                            }
                        } else {
                            if (!ParseValueBytes(dt, valStr, targetBytes, roundMode)) {
                                parseFailed = true;
                                return;
                            }
                            tgtPtr = targetBytes;
                            if (st == Radar::ScanType::Between) {
                                if (!ParseValueBytes(dt, val2Str, target2Bytes, roundMode)) {
                                    parseFailed = true;
                                    return;
                                }
                                tgt2Ptr = target2Bytes;
                            }
                        }
                    }

                    stats = Aura::RefineCandidates(dt, st, tgtPtr, tgt2Ptr, cs,
                                                   sess.descriptors, sess.instances,
                                                   roundMode, targetString, caseSensitive,
                                                   multiPtr, multiPtr2);
                    totalCount = static_cast<int>(cs.size());
                    const int n = (std::min)(pageSize, totalCount);
                    for (int i = 0; i < n; ++i)
                        candidates.push_back(CandidateToJson(
                            cs[i], dt, sess.descriptors, sess.instances));
                    // Recompute the class histogram over the pruned survivor set.
                    auto hist = Radar::BuildClassHistogram(cs, sess.descriptors);
                    classDistinct = static_cast<int>(hist.size());
                    histogram = HistogramToJson(hist, kClassHistogramMaxRows);
                });

            if (!found) {
                return Renge::MakeError(id, "session_not_found").dump();
            }
            if (scanTypeInvalid) {
                return Renge::MakeError(id, "scan_type '" + stStr +
                    "' is not valid for session's data_type").dump();
            }
            if (parseFailed) {
                return Renge::MakeError(id, "Invalid 'value' or 'value2' for session's data_type").dump();
            }

            json data;
            data["session_id"]   = sessionId;
            data["data_type"]    = Radar::NameOf(dtCaptured);
            data["scan_type"]    = stStr;
            data["total"]        = totalCount;
            data["page_size"]    = pageSize;
            data["duration_ms"]  = static_cast<int64_t>(stats.durationMs);
            data["candidates"]   = candidates;
            data["class_histogram"] = histogram;
            data["class_distinct"]  = classDistinct;
            return Renge::MakeResponse(id, data).dump();
        }

        // === end_value_scan: drop a value-scan session. Idempotent;
        // returns ok=true even when the session was already gone (e.g.
        // 5-minute idle expiry already swept it). ===
        if (cmd == Renge::CMD_END_VALUE_SCAN) {
            uint64_t sessionId = request.value("session_id", 0ULL);
            if (sessionId == 0) {
                return Renge::MakeError(id, "Missing or zero session_id").dump();
            }
            bool ended = Radar::SessionManager::Instance().End(conn->seq, sessionId);
            json data;
            data["session_id"] = sessionId;
            data["ended"]      = ended;
            return Renge::MakeResponse(id, data).dump();
        }

        // === query_candidates: server-side window over a value-scan session.
        // The DLL owns the full candidate set; this filters
        // (case-insensitive substring over the displayed columns) + sorts
        // (by sort_key/sort_desc) over the WHOLE set and returns only the
        // requested [offset, offset+limit) window. Pure data work over the
        // DLL's own pools — no game-memory reads, so the game thread is never
        // touched. The ordered view is cached on the session so plain paging
        // doesn't re-sort. ===
        if (cmd == Renge::CMD_QUERY_CANDIDATES) {
            uint64_t sessionId = request.value("session_id", 0ULL);
            if (sessionId == 0) {
                return Renge::MakeError(id, "Missing or zero session_id").dump();
            }
            int offset = IntOf(request, "offset", 0);
            int limit  = IntOf(request, "limit", 1000);
            std::string filter     = request.value("filter", "");
            std::string sortKeyStr = request.value("sort_key", "");
            bool sortDesc = request.value("sort_desc", false);
            std::vector<std::string> excludeClasses = ParseExcludeClasses(request);
            if (offset < 0) offset = 0;
            if (limit  < 0) limit  = 0;

            Radar::SortKey sortKey;
            if (!Radar::TryParseSortKey(sortKeyStr, sortKey)) {
                return Renge::MakeError(id, "Unknown sort_key: " + sortKeyStr).dump();
            }

            json candidates = json::array();
            int totalCount    = 0;
            int filteredCount = 0;
            std::string dtName;
            bool found = Radar::SessionManager::Instance().QueryWith(
                conn->seq, sessionId, filter, sortKey, sortDesc, excludeClasses,
                [&](const Radar::Session& sess, const std::vector<uint32_t>& order) {
                    totalCount    = static_cast<int>(sess.candidates.size());
                    filteredCount = static_cast<int>(order.size());
                    dtName        = Radar::NameOf(sess.dt);
                    const int begin = (std::min)(offset, filteredCount);
                    const int end   = Grimoire::PageEnd(begin, limit, filteredCount);
                    for (int i = begin; i < end; ++i) {
                        const uint32_t ci = order[i];
                        candidates.push_back(CandidateToJson(
                            sess.candidates[ci], sess.dt,
                            sess.descriptors, sess.instances));
                    }
                });
            if (!found) {
                return Renge::MakeError(id, "session_not_found").dump();
            }

            json data;
            data["session_id"]     = sessionId;
            data["data_type"]      = dtName;
            data["total"]          = totalCount;     // full session size
            data["filtered_total"] = filteredCount;  // matches after filter
            data["offset"]         = offset;
            data["count"]          = static_cast<int>(candidates.size());
            data["candidates"]     = candidates;
            return Renge::MakeResponse(id, data).dump();
        }

        // === begin_group_scan: Multiple values group scan. Find
        // objects that SIMULTANEOUSLY hold ALL of N user values (2..4) at
        // DISTINCT numeric-property offsets, in any order. Returns a session_id + first page
        // of OBJECT-level candidates (nested per-slot matches). ===
        if (cmd == Renge::CMD_BEGIN_GROUP_SCAN) {
            bool gameOnly  = request.value("game_only", true);
            int  maxResults = (std::max)(1, IntOf(request, "max_results", 50000));
            int  pageSize   = IntOf(request, "page_size", 1000);
            // Opt-in deep mode: also treat each numeric container / struct-array
            // element as its own block so a group hidden in a deeply-nested array
            // (e.g. ...WeaponTuneList[0].Tunes[N]) is found.
            bool deep = request.value("deep", false);
            // Opt-in cross-object mode: fold each actor's OWNED sub-object
            // (components + GAS AttributeSets) numeric leaves into the actor's block.
            bool crossObject = request.value("cross_object", false);
            // Opt-in Native-C mode: also fold each object's unmanaged-hole
            // leaves (non-UPROPERTY bytes) into its block — object block only,
            // bounded per object. Intentionally noisy on first scan.
            bool nativeC = request.value("native_c", false);
            // Newest-first: walk high-index objects first so a deadline-
            // truncated huge game keeps the newest objects (UI coupled with native).
            bool newestFirst = request.value("newest_first", false);
            // User-adjustable scan deadline (Value Search "Timeout" slider, 10-60s).
            // Default 15000ms; clamped to the same band as begin_value_scan.
            int32_t deadlineMs = IntOf(request, "deadline_ms", 15000);
            if (deadlineMs < 1000)   deadlineMs = 1000;
            if (deadlineMs > 300000) deadlineMs = 300000;
            if (pageSize < 0) pageSize = 0;
            // "Auto detect Engine/System noise" pre-filter (opt-in, default off) —
            // same source-level skip + gameplay guardrail as begin_value_scan.
            bool autoSkipNoise = request.value("auto_skip_noise", false);

            if (!request.contains("values") || !request["values"].is_array()) {
                return Renge::MakeError(id, "begin_group_scan requires a 'values' array").dump();
            }
            const auto& valuesJson = request["values"];
            if (valuesJson.size() < 2 || valuesJson.size() > 4) {
                return Renge::MakeError(id, "group scan requires 2..4 values").dump();
            }

            std::vector<Radar::SlotSpec> slots;
            slots.reserve(valuesJson.size());
            for (const auto& vj : valuesJson) {
                std::string dtStr  = vj.value("data_type", "NumericNoByte");
                std::string valStr = vj.value("value", "");
                Radar::DataType dt;
                if (!Radar::TryParseDataType(dtStr, dt)) {
                    return Renge::MakeError(id, "Unknown data_type in values: " + dtStr).dump();
                }
                // Slots fan out over numeric widths (NumericNoByte default /
                // NumericAll); concrete per-slot widths are not supported.
                if (!Radar::IsMultiNumericDataType(dt)) {
                    return Renge::MakeError(id, "group slot data_type must be NumericNoByte or NumericAll: " + dtStr).dump();
                }
                // Per-slot first-scan predicate (default Exact). The targeted
                // types make sense on the first scan — Exact / Bigger / Smaller /
                // Between (the last carries an upper bound in `value2`). Prev-value
                // types have no baseline yet, and substring types are string-only.
                Radar::ScanType st = Radar::ScanType::Exact;
                std::string stStr = vj.value("scan_type", "Exact");
                if (!Radar::TryParseScanType(stStr, st)) {
                    return Renge::MakeError(id, "Unknown scan_type in values: " + stStr).dump();
                }
                if (Radar::IsPrevValueScanType(st) || Radar::IsSubstringScanType(st)) {
                    return Renge::MakeError(id, "group first-scan scan_type must be Exact / Bigger / Smaller / Between: " + stStr).dump();
                }
                Radar::SlotSpec sp;
                // Per-slot displayed-integer rounding mode. Parsed BEFORE
                // BuildNumericTargets so a fractional
                // group value/bound coerces to an integer via the slot's mode.
                Radar::TryParseRoundMode(vj.value("rounding_mode", "Round"), sp.roundMode);
                if (!Radar::BuildNumericTargets(dt, valStr, sp.targets, sp.roundMode, st)) {
                    return Renge::MakeError(id, "Invalid group value '" + valStr + "' (fits no numeric width)").dump();
                }
                if (st == Radar::ScanType::Between) {
                    std::string val2Str = vj.value("value2", "");
                    if (!Radar::BuildNumericTargets(dt, val2Str, sp.targets2, sp.roundMode)) {
                        return Renge::MakeError(id, "Invalid group Between upper value '" + val2Str + "' (fits no numeric width)").dump();
                    }
                    // [A4-AB4-BETWEEN] group first scan: both bounds jointly
                    if (!Radar::BuildNumericBetweenTargets(dt, valStr, val2Str, sp.targets, sp.targets2, sp.roundMode)) {
                        return Renge::MakeError(id, "Group Between range '" + valStr + "'..'" + val2Str +
                            "' covers no numeric width").dump();
                    }
                    sp.value2 = val2Str;
                }
                sp.dt        = dt;
                sp.st        = st;
                sp.value     = valStr;
                slots.push_back(std::move(sp));
            }
            const int slotCount = static_cast<int>(slots.size());

            // Opt-in leaf budget per slot. Clamped, not trusted: too small silently hides
            // a derived class's own fields (a fixed 8 does exactly that), too large
            // is a memory footgun on a 500-field object x 4 slots x every candidate.
            int perSlotCap = IntOf(request, "per_slot_cap", Orden::kDefaultPerSlotCap);
            if (perSlotCap < 8)    perSlotCap = 8;
            if (perSlotCap > 4096) perSlotCap = 4096;
            auto scanResult = Aura::ScanForValueGroup(slots, gameOnly, maxResults, deep, crossObject, nativeC, newestFirst, deadlineMs, autoSkipNoise, perSlotCap);

            uint64_t sessionId = Radar::GroupSessionManager::Instance().Begin(conn->seq,
                std::move(slots), std::move(scanResult.candidates),
                std::move(scanResult.descriptors), std::move(scanResult.instances),
                scanResult.perSlotCapHit, perSlotCap);

            // Like begin_value_scan: the DLL session owns the full set; return
            // `total` + only the first page (scan order) — the UI pages/filters/
            // sorts via query_group_candidates.
            json candidates = json::array();
            size_t dropped = 0;   // objects that matched and were let go to save the game's memory
            int totalCount = 0;
            json histogram = json::array();
            int classDistinct = 0;
            const bool viewed = Radar::GroupSessionManager::Instance().QueryWith(
                conn->seq, sessionId, "", Radar::SortKey::ScanOrder, false, std::vector<std::string>{},
                [&](const Radar::GroupSession& sess, const std::vector<uint32_t>& order) {
                    totalCount = static_cast<int>(sess.candidates.size());
                    dropped    = sess.candidatesDroppedForMemory;
                    const int n = (std::min)(pageSize, static_cast<int>(order.size()));
                    for (int i = 0; i < n; ++i)
                        candidates.push_back(GroupCandidateToJson(
                            sess.candidates[order[i]], sess.slots, sess.descriptors,
                            sess.instances));
                    // Class-noise histogram over the FULL set (object-level class).
                    auto hist = Radar::BuildGroupClassHistogram(sess.candidates, sess.descriptors);
                    classDistinct = static_cast<int>(hist.size());
                    histogram = HistogramToJson(hist, kClassHistogramMaxRows);
                });
            // As begin_value_scan: a session gone in between is not answered as an empty one.
            if (!viewed) return Renge::MakeError(id, "session_not_found").dump();

            json data;
            data["session_id"]      = sessionId;
            data["total"]           = totalCount;
            data["page_size"]       = pageSize;
            data["slot_count"]      = slotCount;
            data["scanned_classes"] = scanResult.stats.scannedClasses;
            data["scanned_objects"] = scanResult.stats.scannedObjects;
            data["duration_ms"]     = static_cast<int64_t>(scanResult.stats.durationMs);
            data["deadline_hit"]    = scanResult.stats.deadlineHit;
            // Per-slot leaf-cap truncation. Distinct from deadline_hit: that one says
            // fewer OBJECTS were examined, this one says an examined object kept fewer
            // WITNESSES than it matched — so a slot's "All fields" list is a page, and a
            // later Changed/Decreased refine can only re-read what was kept.
            // `per_slot_cap` is the EFFECTIVE cap after the 8..4096
            // clamp above, which the client cannot derive (it omits the key entirely
            // when it equals its own default).
            data["per_slot_cap_hit"] = scanResult.perSlotCapHit;
            data["per_slot_cap"]     = perSlotCap;
            data["candidates_dropped"] = dropped;
            data["candidates"]      = candidates;
            data["class_histogram"] = histogram;
            data["class_distinct"]  = classDistinct;
            return Renge::MakeResponse(id, data).dump();
        }

        // === refine_group_scan: Next Scan for a group session. New `values`
        // (same count as the first scan) replace each slot's target; survivors
        // are objects where every slot still matches at a distinct offset
        // (convergence narrows the located offsets toward a lock). ===
        if (cmd == Renge::CMD_REFINE_GROUP_SCAN) {
            uint64_t sessionId = request.value("session_id", 0ULL);
            if (sessionId == 0) {
                return Renge::MakeError(id, "Missing or zero session_id").dump();
            }
            if (!request.contains("values") || !request["values"].is_array()) {
                return Renge::MakeError(id, "refine_group_scan requires a 'values' array").dump();
            }
            const auto& valuesJson = request["values"];
            int pageSize = IntOf(request, "page_size", 1000);
            if (pageSize < 0) pageSize = 0;

            json candidates = json::array();
            int  totalCount = 0;
            json histogram = json::array();
            int  classDistinct = 0;
            bool countMismatch = false, parseFailed = false;
            std::string badScanType;
            Aura::ValueScanStats stats;
            // Carried from the Begin scan — a refine prunes the stored
            // pool and never re-runs Orden::MatchGroup, so it cannot recompute this.
            bool perSlotCapHit = false;
            int  perSlotCapEff = 0;
            size_t dropped = 0;
            bool found = Radar::GroupSessionManager::Instance().RefineWith(conn->seq, sessionId,
                [&](Radar::GroupSession& sess) {
                    if (valuesJson.size() != sess.slots.size()) { countMismatch = true; return; }
                    // Read into a copy, swapped in once every slot is good: a refused refine leaves the session as it
                    // was, whichever slot was the bad one.
                    std::vector<Radar::SlotSpec> slots = sess.slots;
                    // Re-target each slot from the new (value, scan_type). The dt is
                    // fixed by the first scan. Prev-value predicates carry NO
                    // value (they compare each leaf against its own prevValue), so
                    // only targeted types rebuild the numeric target set.
                    for (size_t s = 0; s < slots.size(); ++s) {
                        std::string valStr = valuesJson[s].value("value", "");
                        std::string stStr  = valuesJson[s].value("scan_type", "Exact");
                        Radar::ScanType st;
                        if (!Radar::TryParseScanType(stStr, st)
                            || Radar::IsSubstringScanType(st)) {
                            badScanType = stStr; return;
                        }
                        slots[s].st        = st;
                        // Per-slot displayed-integer rounding mode. Set before
                        // BuildNumericTargets so a
                        // fractional refine value/bound coerces via the slot's mode.
                        Radar::TryParseRoundMode(valuesJson[s].value("rounding_mode", "Round"),
                                                 slots[s].roundMode);
                        if (Radar::IsPrevValueScanType(st)) {
                            slots[s].value    = valStr;  // echoed for display (may be "")
                            slots[s].targets  = Radar::NumericTargetSet{};
                            slots[s].value2   = "";
                            slots[s].targets2 = Radar::NumericTargetSet{};
                        } else {
                            Radar::NumericTargetSet nt;
                            if (!Radar::BuildNumericTargets(slots[s].dt, valStr, nt, slots[s].roundMode, slots[s].st)) {
                                parseFailed = true;
                                return;
                            }
                            slots[s].targets = std::move(nt);
                            slots[s].value   = valStr;
                            // Between carries an upper bound in value2; other
                            // targeted types clear it so a stale bound can't linger.
                            if (st == Radar::ScanType::Between) {
                                std::string val2Str = valuesJson[s].value("value2", "");
                                Radar::NumericTargetSet nt2;
                                if (!Radar::BuildNumericTargets(slots[s].dt, val2Str, nt2, slots[s].roundMode)) {
                                    parseFailed = true;
                                    return;
                                }
                                // [A4-AB4-BETWEEN] group refine: both bounds jointly
                                if (!Radar::BuildNumericBetweenTargets(slots[s].dt, valStr, val2Str,
                                                                       slots[s].targets, nt2, slots[s].roundMode)) {
                                    parseFailed = true;
                                    return;
                                }
                                slots[s].targets2 = std::move(nt2);
                                slots[s].value2   = val2Str;
                            } else {
                                slots[s].value2   = "";
                                slots[s].targets2 = Radar::NumericTargetSet{};
                            }
                        }
                    }
                    sess.slots = std::move(slots);
                    stats = Aura::RefineGroupCandidates(sess.slots, sess.candidates,
                                                        sess.descriptors, sess.instances);
                    totalCount = static_cast<int>(sess.candidates.size());
                    const int n = (std::min)(pageSize, totalCount);
                    for (int i = 0; i < n; ++i)
                        candidates.push_back(GroupCandidateToJson(
                            sess.candidates[i], sess.slots, sess.descriptors, sess.instances));
                    // Recompute the class histogram over the pruned survivor set.
                    auto hist = Radar::BuildGroupClassHistogram(sess.candidates, sess.descriptors);
                    classDistinct = static_cast<int>(hist.size());
                    histogram = HistogramToJson(hist, kClassHistogramMaxRows);
                    perSlotCapHit = sess.perSlotCapHit;
                    perSlotCapEff = sess.perSlotCap;
                    dropped       = sess.candidatesDroppedForMemory;
                });

            if (!found)             return Renge::MakeError(id, "session_not_found").dump();
            if (countMismatch)      return Renge::MakeError(id, "refine value count must match the first scan").dump();
            if (!badScanType.empty()) return Renge::MakeError(id, "group refine scan_type must be Exact / Bigger / Smaller / Between / Changed / Unchanged / Increased / Decreased: " + badScanType).dump();
            if (parseFailed)        return Renge::MakeError(id, "Invalid refine value (fits no numeric width)").dump();

            json data;
            data["session_id"]  = sessionId;
            data["total"]       = totalCount;
            data["page_size"]   = pageSize;
            data["duration_ms"] = static_cast<int64_t>(stats.durationMs);
            // Inherited from Begin: the survivors are a subset of a set whose per-slot
            // witness lists were already capped.
            data["per_slot_cap_hit"] = perSlotCapHit;
            data["per_slot_cap"]     = perSlotCapEff;
            data["candidates_dropped"] = dropped;
            data["candidates"]  = candidates;
            data["class_histogram"] = histogram;
            data["class_distinct"]  = classDistinct;
            return Renge::MakeResponse(id, data).dump();
        }

        // === end_group_scan: drop a group-scan session (idempotent). ===
        if (cmd == Renge::CMD_END_GROUP_SCAN) {
            uint64_t sessionId = request.value("session_id", 0ULL);
            if (sessionId == 0) {
                return Renge::MakeError(id, "Missing or zero session_id").dump();
            }
            bool ended = Radar::GroupSessionManager::Instance().End(conn->seq, sessionId);
            json data;
            data["session_id"] = sessionId;
            data["ended"]      = ended;
            return Renge::MakeResponse(id, data).dump();
        }

        // === query_group_candidates: server-side window over a group-scan
        // session (filter + sort + page over OBJECT-level rows). ===
        if (cmd == Renge::CMD_QUERY_GROUP_CANDIDATES) {
            uint64_t sessionId = request.value("session_id", 0ULL);
            if (sessionId == 0) {
                return Renge::MakeError(id, "Missing or zero session_id").dump();
            }
            int offset = IntOf(request, "offset", 0);
            int limit  = IntOf(request, "limit", 1000);
            std::string filter     = request.value("filter", "");
            std::string sortKeyStr = request.value("sort_key", "");
            bool sortDesc = request.value("sort_desc", false);
            std::vector<std::string> excludeClasses = ParseExcludeClasses(request);
            if (offset < 0) offset = 0;
            if (limit  < 0) limit  = 0;

            Radar::SortKey sortKey;
            if (!Radar::TryParseSortKey(sortKeyStr, sortKey)) {
                return Renge::MakeError(id, "Unknown sort_key: " + sortKeyStr).dump();
            }

            json candidates = json::array();
            int totalCount    = 0;
            int filteredCount = 0;
            bool perSlotCapHit = false;   // carried from Begin
            int  perSlotCapEff = 0;
            size_t dropped = 0;
            bool found = Radar::GroupSessionManager::Instance().QueryWith(
                conn->seq, sessionId, filter, sortKey, sortDesc, excludeClasses,
                [&](const Radar::GroupSession& sess, const std::vector<uint32_t>& order) {
                    totalCount    = static_cast<int>(sess.candidates.size());
                    filteredCount = static_cast<int>(order.size());
                    perSlotCapHit = sess.perSlotCapHit;
                    perSlotCapEff = sess.perSlotCap;
                    dropped       = sess.candidatesDroppedForMemory;
                    const int begin = (std::min)(offset, filteredCount);
                    const int end   = Grimoire::PageEnd(begin, limit, filteredCount);
                    for (int i = begin; i < end; ++i)
                        candidates.push_back(GroupCandidateToJson(
                            sess.candidates[order[i]], sess.slots, sess.descriptors,
                            sess.instances, filter));
                });
            if (!found) {
                return Renge::MakeError(id, "session_not_found").dump();
            }

            json data;
            data["session_id"]     = sessionId;
            data["total"]          = totalCount;
            data["filtered_total"] = filteredCount;
            data["offset"]         = offset;
            data["count"]          = static_cast<int>(candidates.size());
            // Repeated on every window so a UI that only ever calls query (a reconnected
            // panel, a sort change) still learns the set was capped.
            data["per_slot_cap_hit"] = perSlotCapHit;
            data["per_slot_cap"]     = perSlotCapEff;
            data["candidates_dropped"] = dropped;
            data["candidates"]     = candidates;
            return Renge::MakeResponse(id, data).dump();
        }

        // === query_group_slot_leaves: every leaf ONE slot of ONE candidate kept,
        // BY NAME.
        //
        // A group row can only display a single assignment, however many the
        // candidate satisfies. The others reach the wire in the row only as raw
        // integers in `matched_offsets`, and an integer cannot tell a user that 1308
        // is `FrozenInt`, so a correct match would read as a miss.
        //
        // On demand, per expanded row — never inlined into the paged list, which
        // carries up to 1000 candidates x N slots x per_slot_cap (<= 4096) leaves. ===
        if (cmd == Renge::CMD_QUERY_GROUP_SLOT_LEAVES) {
            uint64_t sessionId = request.value("session_id", 0ULL);
            if (sessionId == 0) {
                return Renge::MakeError(id, "Missing or zero session_id").dump();
            }
            uintptr_t instanceAddr = 0;
            if (!Renge::TryStrToAddr(request.value("instance_addr", ""), instanceAddr)
                || instanceAddr == 0) {
                return Renge::MakeError(id, "Missing or malformed instance_addr").dump();
            }
            const int slotIndex = IntOf(request, "slot_index", -1);
            if (slotIndex < 0) {
                return Renge::MakeError(id, "Missing or negative slot_index").dump();
            }
            int offset = IntOf(request, "offset", 0);
            int limit  = IntOf(request, "limit", kGroupSlotLeafMaxRows);
            if (offset < 0) offset = 0;
            if (limit  < 0) limit  = 0;
            if (limit > kGroupSlotLeafMaxRows) limit = kGroupSlotLeafMaxRows;

            // Optional tie-breaker. One UObject can own MANY candidates: with
            // `deep`, Aura emits one GroupCandidate per container BLOCK and they all
            // intern to the same InstanceRecord ("blocks share", Aura.cpp `ScanForValueGroup`), so
            // instance_addr alone is ambiguous and first-match-wins would answer an
            // expanded deep row with a DIFFERENT block's fields — a silent wrong
            // answer, in precisely the feature meant to end silent wrong answers.
            // The row already knows its displayed leaf's absolute address; a leaf
            // address belongs to exactly one block, so it identifies the candidate.
            // NOT a candidate index: RefineGroupCandidates rebuilds the vector, so
            // any index is stale after the next refine.
            uintptr_t leafHint = 0;
            Renge::TryStrToAddr(request.value("leaf_addr", ""), leafHint);

            json leaves = json::array();
            int  total = 0;
            bool candidateFound = false, slotFound = false, staleHint = false;
            const bool sessionFound = Radar::GroupSessionManager::Instance().WithSession(
                conn->seq, sessionId, [&](const Radar::GroupSession& sess) {
                    const Radar::GroupCandidate* chosen = nullptr;
                    const Radar::GroupCandidate* firstByAddr = nullptr;
                    int sharingAddr = 0;   // how many candidates this UObject owns
                    for (const Radar::GroupCandidate& gc : sess.candidates) {
                        if (gc.instanceIdx >= sess.instances.size()) continue;
                        if (sess.instances[gc.instanceIdx].instanceAddr != instanceAddr) continue;
                        ++sharingAddr;
                        if (!firstByAddr) firstByAddr = &gc;
                        if (leafHint == 0) break;                 // no hint: first wins
                        if (chosen) break;                        // found it, and not alone
                        if (static_cast<size_t>(slotIndex) >= gc.slotMatches.size()) continue;
                        for (const Radar::GroupSlotMatch& m : gc.slotMatches[slotIndex])
                            if (m.leafAddr == leafHint) { chosen = &gc; break; }
                    }
                    if (!chosen) {
                        // The hint matched nothing: the caller's row is stale (a refine
                        // dropped that leaf). With ONE candidate per address the
                        // fallback is exact — there is nothing to be wrong about. With
                        // several (deep: one per container block) it would be a GUESS,
                        // and answering a stale row with another block's fields is
                        // precisely the silent wrong answer this command exists to end.
                        // Refuse, and let the caller re-query the row.
                        if (leafHint != 0 && sharingAddr > 1) { staleHint = true; return; }
                        chosen = firstByAddr;
                    }
                    if (!chosen) return;
                    candidateFound = true;
                    if (static_cast<size_t>(slotIndex) >= chosen->slotMatches.size()
                        || static_cast<size_t>(slotIndex) >= sess.slots.size()) return;
                    slotFound = true;
                    const auto& matches = chosen->slotMatches[slotIndex];
                    // The object's OWN fields first. Leaves are collected
                    // base-class-first, so without this an actor's list opens with
                    // thirty engine fields and `FrozenInt` is off the bottom of a
                    // scrolling box — the list existed to make it findable.
                    const std::vector<size_t> order =
                        Radar::OrderGroupSlotLeaves(matches, sess.descriptors);
                    total = static_cast<int>(matches.size());
                    const int begin = (std::min)(offset, total);
                    const int end   = Grimoire::PageEnd(begin, limit, total);
                    for (int i = begin; i < end; ++i) {
                        // A leaf whose descriptorIdx is out of range encodes to {};
                        // emitting it would put a nameless blank row in the list.
                        json lj = GroupLeafToJson(matches[order[i]], sess.slots[slotIndex],
                                                  sess.descriptors);
                        if (!lj.empty()) leaves.push_back(std::move(lj));
                    }
                });
            if (!sessionFound) return Renge::MakeError(id, "session_not_found").dump();
            if (staleHint)     return Renge::MakeError(id, "stale_leaf_addr").dump();
            if (!candidateFound) return Renge::MakeError(id, "candidate_not_found").dump();
            if (!slotFound)      return Renge::MakeError(id, "slot_index out of range").dump();

            json data;
            data["session_id"]    = sessionId;
            data["instance_addr"] = Renge::AddrToStr(instanceAddr);
            data["slot_index"]    = slotIndex;
            data["total"]         = total;
            data["offset"]        = offset;
            data["count"]         = static_cast<int>(leaves.size());
            data["leaves"]        = leaves;
            return Renge::MakeResponse(id, data).dump();
        }

        // === detect_noise_classes: classify class names as engine/system
        // "noise" for the opt-in auto-detect in the class-noise picker. Marks a
        // class noise iff it lives in an engine package OR its super-chain reaches
        // a pure-engine leaf base (Widget/SoundBase/Texture/MaterialInterface/
        // ParticleSystem/NiagaraSystem/AnimInstance). NEVER name-substring; NEVER
        // ActorComponent. The UI only pre-ticks the (reversible) picker. ===
        if (cmd == Renge::CMD_DETECT_NOISE_CLASSES) {
            std::vector<std::string> names;
            if (request.contains("class_names") && request["class_names"].is_array())
                for (const auto& e : request["class_names"])
                    if (e.is_string()) names.push_back(e.get<std::string>());

            auto verdicts = Aura::ClassifyNoiseClasses(names);
            json arr = json::array();
            for (const auto& v : verdicts) {
                json o;
                o["class_name"] = v.className;
                o["is_noise"]   = v.isNoise;
                o["reason"]     = v.reason;
                arr.push_back(std::move(o));
            }
            json data;
            data["classes"] = arr;
            return Renge::MakeResponse(id, data).dump();
        }

        // === list_classes: List all UClass objects (optionally game-only) ===
        if (cmd == Renge::CMD_LIST_CLASSES) {
            bool gameOnly = request.value("game_only", true);
            int limit = IntOf(request, "limit", 5000);
            // Same clamp and ceiling as CMD_FIND_INSTANCES / CMD_SEARCH_PROPERTIES: <1 returns
            // nothing, 50000 bounds one payload. The walk runs to the end of GObjects either way
            // (CLASSTOTAL) — this bounds only row materialization. [CLASSCAP]
            //
            // ⚠ The DEFAULT stays 5000: it is the wire default for a client that sends no
            // "limit", and the UI always sends one.
            if (limit < 1) limit = 1;
            if (limit > 50000) limit = 50000;

            auto listResult = Aura::ListClasses(gameOnly, limit);

            json classes = json::array();
            for (const auto& e : listResult.results) {
                json item;
                item["class_name"]      = e.className;
                item["class_addr"]      = Renge::AddrToStr(e.classAddr);
                item["class_path"]      = e.classPath;
                item["super_name"]      = e.superName;
                item["property_count"]  = e.propertyCount;
                item["properties_size"] = e.propertiesSize;
                item["score"]           = e.heuristicScore;
                classes.push_back(item);
            }

            json data;
            data["total"]           = static_cast<int>(listResult.results.size());
            data["scanned_objects"] = listResult.scannedObjects;
            data["total_classes"]   = listResult.totalClasses;
            // The walk stopped at the cap — this is a page, not the pool. The UI
            // resolves class NAMES out of it, so without this flag a class past the
            // cap is reported as one that does not exist.
            data["truncated"]       = listResult.truncated;
            data["classes"]         = classes;
            return Renge::MakeResponse(id, data).dump();
        }

        // === list_all_functions: Flat enumeration of every UFunction across
        // every UClass in GObjects -- backs the "Interesting Functions
        // Finder" UI panel. UI does keyword scoring + categorization
        // client-side so the rules can be tuned without DLL rebuild.
        // Per-function payload is intentionally light (no params); UI
        // calls existing CMD_WALK_FUNCTIONS for the chosen class to fetch
        // full param data on demand. ===
        if (cmd == Renge::CMD_LIST_ALL_FUNCTIONS) {
            bool gameOnly = request.value("game_only", true);
            int limit = (std::max)(1, IntOf(request, "limit", 100000));

            auto enumResult = Aura::EnumerateAllFunctions(gameOnly, limit);

            json functions = json::array();
            for (const auto& e : enumResult.entries) {
                json item;
                item["class_name"]    = e.className;
                item["class_addr"]    = Renge::AddrToStr(e.classAddr);
                item["super_name"]    = e.superName;
                item["class_path"]    = e.classPath;
                item["func_name"]     = e.funcName;
                item["func_addr"]     = Renge::AddrToStr(e.funcAddr);
                item["function_flags"]= e.functionFlags;
                item["num_parms"]     = e.numParms;
                item["parms_size"]    = e.parmsSize;
                item["buffer_bytes"]  = e.bufferBytes;
                functions.push_back(item);
            }

            json data;
            data["total"]            = static_cast<int>(enumResult.entries.size());
            data["scanned_objects"]  = enumResult.scannedObjects;
            data["scanned_classes"]  = enumResult.scannedClasses;
            data["total_functions"]  = enumResult.totalFunctions;
            // The walk stopped early — this is a PAGE, not the pool. Without these
            // the Console panel turns a capped scan into a positive claim about the
            // game ("No UFUNCTION(exec) commands found in this game"), and
            // Interesting Functions has no flag to hand its class-noise picker.
            // Same shape as list_classes' `truncated` above.
            data["truncated"]        = enumResult.truncated;
            data["aborted"]          = enumResult.aborted;
            data["limit"]            = limit;
            data["functions"]        = functions;
            // std::move — list_all_functions defaults to a 100000 limit.
            return Renge::MakeResponse(id, std::move(data)).dump();
        }

        // === Live ProcessEvent profiler (Linie) — behaviour-based UFunction
        // discovery. Start records every UFunction* the game dispatches through
        // ProcessEvent; the user performs an in-game action; Stop freezes the
        // table; Get resolves + ranks by fire count. Pipe-only. ===
        if (cmd == Renge::CMD_PE_PROFILE_START) {
            // [PIPE-PER-PROCESS-2026-11-06] One writer at a time (Fern.h, m_profileMu).
            std::lock_guard<std::mutex> profileLock(m_profileMu);
            // Force the game-thread PE hook up NOW so we count the game's own
            // calls without first issuing an invoke. hook_active=false means the
            // vtable-offset detection failed on this game → counts will stay 0.
            bool hookActive = UE5_EnsureGameThreadHook();

            // [TRACE-UNLOADED-NAMES] Each function's identity is read at its first call, so one the game unloads before
            // Stop keeps its name. What the reader needs -- the flags offset, whose first decision can run a GObjects
            // vote, and UMG's widget classes -- is decided here on the pipe thread, before the ring starts, so that
            // work does not lengthen the stretch traced before the table starts.
            const Ubel::FunctionCaptureSetup captureSetup = Ubel::PrepareFunctionCapture();

            // [LIVEFUNCS-TIMELINE-2026-10-04] The call trace rides on this recording. Asked for: the ring is
            // allocated BEFORE the table starts, and a failed allocation refuses the whole Start, so the user picks
            // a smaller buffer instead of getting a recording without the trace they asked for.
            json traceReply;
            json namesReply;                          // [LIVEFUNCS-STEP2] what became of the names asked for
            std::shared_ptr<Linie::ArmState> arms;    // the names this recording follows, installed with it
            const auto startT0 = std::chrono::steady_clock::now();
            if (request.contains("trace") && request["trace"].is_object()) {
                const json& t = request["trace"];
                const uint64_t bytes = t.value("bytes", uint64_t(0));
                if (bytes < Linie::kTraceMinBytes || bytes > Linie::kTraceMaxBytes || (bytes & (bytes - 1)) != 0) {
                    return Renge::MakeError(id, "trace.bytes must be a power of two from 32 MB to 512 MB").dump();
                }
                Linie::TraceConfig cfg;
                cfg.bytes = bytes;
                // [LIVEFUNCS-STEP2] Ticks and snapshot choices by NAME. The previous trace goes first, whatever
                // follows: every refusal below then leaves the game as the UI assumes, any Start having given it up.
                // Nothing is classified and no layout is read here -- each key costs two GetString -- because every
                // address is first-sight in the new recording and is armed on the hook when its call matches.
                const bool namesTicked = t.contains("ticked_names") && t["ticked_names"].is_array();
                const bool snapsAsked  = t.contains("snapshots") && t["snapshots"].is_object();
                if (namesTicked || snapsAsked) {
                    JoinArmWorker();   // with the trace whose layouts it reads
                    Linie::FreeTrace();
                    std::vector<Linie::ArmSpec> specs;
                    json refused = json::array();
                    size_t tickAsked = 0, tickOk = 0, snapAsked = 0, snapOk = 0, stackAsked = 0, stackOk = 0;
                    // The keys of one item that still name what the UI showed: both halves rendered and compared.
                    auto goodKeys = [](const json& item, std::string& cls, std::string& fn) {
                        std::vector<Linie::NameKey> keys;
                        cls = item.value("class", std::string());
                        fn  = item.value("func", std::string());
                        if (fn.empty() || !item.contains("keys") || !item["keys"].is_array()) return keys;
                        for (const auto& k : item["keys"]) {
                            if (!k.is_array() || k.size() != 4) continue;
                            bool ints = true;
                            for (const auto& v : k) ints = ints && v.is_number_integer();
                            if (!ints) continue;
                            const Linie::NameKey nk{ k[0].get<int32_t>(), k[1].get<int32_t>(),
                                                     k[2].get<int32_t>(), k[3].get<int32_t>() };
                            if (Ubel::NameKeyMatches(nk, cls, fn)) keys.push_back(nk);
                        }
                        return keys;
                    };
                    auto refuse = [&](const std::string& cls, const std::string& fn) {
                        refused.push_back({ { "class", cls }, { "func", fn },
                                            { "why", "no key names it in this process" } });
                    };
                    if (namesTicked) {
                        for (const auto& item : t["ticked_names"]) {
                            if (!item.is_object()) continue;
                            ++tickAsked;
                            std::string cls, fn;
                            const auto keys = goodKeys(item, cls, fn);
                            if (keys.empty()) { refuse(cls, fn); continue; }
                            ++tickOk;
                            for (const auto& k : keys) {
                                Linie::ArmSpec sp;
                                sp.key  = k;
                                sp.tick = true;
                                specs.push_back(sp);
                            }
                        }
                    }
                    if (snapsAsked) {
                        const json& s = t["snapshots"];
                        const uint64_t sb = s.value("bytes", uint64_t(0));
                        if (sb < Linie::kSnapMinBytes || sb > Linie::kSnapMaxBytes || (sb & (sb - 1)) != 0) {
                            return Renge::MakeError(id,
                                "trace.snapshots.bytes must be a power of two from 8 MB to 128 MB").dump();
                        }
                        cfg.snapBytes = sb;
                        // The budget words hold a count in 24 bits; Linie clamps too, the reply says what was used.
                        // A value that is not an integer takes the default rather than throwing.
                        auto budget = [](const json& o, const char* key, uint32_t def) {
                            const int64_t v = o.contains(key) && o[key].is_number_integer() ? o[key].get<int64_t>()
                                                                                             : int64_t(def);
                            return static_cast<uint32_t>(std::clamp<int64_t>(v, 1, 0xFFFFFF));
                        };
                        cfg.snapPerRingPerSec = budget(s, "per_ring_per_s", cfg.snapPerRingPerSec);
                        cfg.snapTotalPerSec   = budget(s, "total_per_s", cfg.snapTotalPerSec);
                        cfg.copier = &Macht::ReadBytesSafe;
                        if (s.contains("funcs") && s["funcs"].is_array()) {
                            for (const auto& item : s["funcs"]) {
                                if (!item.is_object()) continue;
                                ++snapAsked;
                                std::string cls, fn;
                                const auto keys = goodKeys(item, cls, fn);
                                if (keys.empty()) { refuse(cls, fn); continue; }
                                ++snapOk;
                                const int32_t ring = static_cast<int32_t>(cfg.snapRingCaps.size());
                                const int64_t ps = item.value("parms_size", int64_t(0));
                                const uint32_t cap = Linie::RingCapFor(
                                    static_cast<uint32_t>(std::clamp<int64_t>(ps, 0, 0xFFFF)));
                                cfg.snapRingCaps.push_back(cap);
                                for (const auto& k : keys) {
                                    Linie::ArmSpec sp;
                                    sp.key     = k;
                                    sp.ring    = ring;
                                    sp.ringCap = cap;
                                    specs.push_back(sp);
                                }
                            }
                        }
                        // [LIVEFUNCS-STEP3] Stacks ride in the same block and the same buffer: each function chosen for
                        // its stack gets a stack ring, numbered among the stack rings. A name in both lists keeps both:
                        // BuildArmState merges its specs.
                        if (s.contains("stacks") && s["stacks"].is_object()) {
                            const json& sk = s["stacks"];
                            static_assert(Linie::kStackMaxDepth + Macht::kStackOwnSlack + 1 <= Macht::kStackRawFrames,
                                          "the walk's buffer holds the deepest stack ring, our own frames, and one more");
                            cfg.stackDepth = std::clamp<uint32_t>(budget(sk, "depth", Linie::kStackDefaultDepth), 1,
                                                                  Linie::kStackMaxDepth);
                            cfg.stackPerRingPerSec = budget(sk, "per_ring_per_s", cfg.stackPerRingPerSec);
                            cfg.stackTotalPerSec   = budget(sk, "total_per_s", cfg.stackTotalPerSec);
                            cfg.stackCapturer      = &Macht::CaptureCallerStack;
                            if (sk.contains("funcs") && sk["funcs"].is_array()) {
                                for (const auto& item : sk["funcs"]) {
                                    if (!item.is_object()) continue;
                                    ++stackAsked;
                                    std::string cls, fn;
                                    const auto keys = goodKeys(item, cls, fn);
                                    if (keys.empty()) { refuse(cls, fn); continue; }
                                    ++stackOk;
                                    const int32_t sr = static_cast<int32_t>(cfg.stackRings++);
                                    for (const auto& k : keys) {
                                        Linie::ArmSpec sp;
                                        sp.key       = k;
                                        sp.stackRing = sr;
                                        specs.push_back(sp);
                                    }
                                }
                            }
                        }
                    }
                    // Nothing left is a refusal, never a trace of every call; and ticks that all failed never quietly
                    // become a snapshots-only trace -- the user asked for a scope.
                    if (tickOk + snapOk + stackOk == 0 || (tickAsked != 0 && tickOk == 0)) {
                        Sein::Warn("PIPE:profile", "pe_profile_start: refused by name (%llu/%llu ticks, %llu/%llu "
                                   "choices, %llu/%llu stacks still named)", (unsigned long long)tickOk,
                                   (unsigned long long)tickAsked, (unsigned long long)snapOk,
                                   (unsigned long long)snapAsked, (unsigned long long)stackOk,
                                   (unsigned long long)stackAsked);
                        return Renge::MakeError(id, tickAsked != 0 && tickOk == 0
                            ? "None of the ticked functions is known by that name in this game any more, so the trace "
                              "would follow none of them. Record once without the trace so the table names them again."
                            : "None of the chosen functions is known by that name in this game any more. Record once "
                              "without the trace so the table names them again.").dump();
                    }
                    cfg.arms = Linie::BuildArmState(std::move(specs), snapOk ? Linie::kArmLogCapacity : 0);
                    cfg.arms->classNameReader = &Ubel::ReadObjectNameKey;
                    cfg.scoped      = true;
                    cfg.tickedNames = tickOk;
                    namesReply = { { "ticks", tickOk }, { "chosen", snapOk }, { "refused", refused } };
                    // [LIVEFUNCS-STEP3] Present only when stacks were asked for, so an absent key and a 0 differ: the
                    // UI tells a DLL that predates stacks from one that refused every stack choice.
                    if (stackAsked != 0) namesReply["stacks"] = stackOk;
                }
                // `ticked` addresses are for a DLL that predates names; one that reads ticked_names ignores them.
                if (!namesTicked && t.contains("ticked") && t["ticked"].is_array()) {
                    for (const auto& v : t["ticked"]) {
                        uintptr_t a = 0;
                        if (v.is_string() && Renge::TryStrToAddr(v.get<std::string>(), a) && a) cfg.ticked.push_back(a);
                    }
                }
                // [TRACE-UNLOADED-NAMES] A tick is an address from an earlier fetch. A function unloaded
                // since -- its row cut by the fetch limit, so the UI never learned -- would scope the trace on a freed
                // address: nothing, or whatever function took it. Checked here against the previous recording's table,
                // which StartRecording has not cleared yet: only a tick that still holds the function it named stays.
                // None left is a refusal, never a trace of every call -- the opposite of what was ticked.
                size_t tickedDropped = 0;
                if (!cfg.ticked.empty()) {
                    std::vector<Linie::FuncIdentity> ids;
                    Linie::IdentitiesOf(cfg.ticked, ids);
                    std::vector<uintptr_t> live;
                    for (size_t k = 0; k < cfg.ticked.size(); ++k)
                        if (Ubel::ClassifyFunction(cfg.ticked[k], ids[k]) == Ubel::FuncState::Live)
                            live.push_back(cfg.ticked[k]);
                    tickedDropped = cfg.ticked.size() - live.size();
                    if (live.empty()) {
                        Sein::Warn("PIPE:profile", "pe_profile_start: all %llu ticked functions are unloaded; refused",
                                   (unsigned long long)tickedDropped);
                        return Renge::MakeError(id,
                            "Every ticked function has been unloaded since it fired, so the trace would follow none of "
                            "them. Clear ticks, or record once without the trace so the table finds them again.").dump();
                    }
                    cfg.ticked.swap(live);
                }
                // The per-frame functions to exclude are the previous recording's, read before StartRecording clears
                // its table.
                if (t.value("exclude_per_frame", false)) cfg.exclude = Linie::PerFrameFuncs();
                // Chosen functions -- for their parameters or [LIVEFUNCS-STEP3] their stacks -- and nothing ticked
                // records only the chosen calls.
                cfg.snapOnly = (!cfg.snapRingCaps.empty() || cfg.stackRings != 0) && cfg.tickedNames == 0 &&
                               cfg.ticked.empty();
                // [LIVEFUNCS-STEP2] Only here, past the refusals that leave the running recording as it is: its layout
                // worker is part of it, and nothing starts it again.
                JoinArmWorker();
                const Linie::TraceStartStatus st = Linie::StartTrace(cfg);
                if (st == Linie::TraceStartStatus::SnapTooSmall || st == Linie::TraceStartStatus::SnapNoMemory) {
                    const size_t nRings = cfg.snapRingCaps.size() + cfg.stackRings;   // [LIVEFUNCS-STEP3]
                    Sein::Warn("PIPE:profile", "pe_profile_start: snapshot buffer of %llu MB for %llu rings (%llu "
                               "for stacks) refused (%s)", (unsigned long long)(cfg.snapBytes >> 20),
                               (unsigned long long)nRings, (unsigned long long)cfg.stackRings,
                               st == Linie::TraceStartStatus::SnapNoMemory ? "no memory" : "too small");
                    return Renge::MakeError(id, st == Linie::TraceStartStatus::SnapNoMemory
                        ? "The game process could not spare " + std::to_string(cfg.snapBytes >> 20) +
                          " MB for the snapshot buffer. Pick a smaller one and Start again."
                        : "The snapshot buffer of " + std::to_string(cfg.snapBytes >> 20) + " MB cannot keep " +
                          std::to_string(Linie::kSnapMinSlots) + " calls in each of the " + std::to_string(nRings) +
                          " rings the choices need (one per function for its parameters, one for its stack). Choose "
                          "fewer functions, or a larger snapshot buffer.").dump();
                }
                if (st != Linie::TraceStartStatus::Ok) {
                    const char* why = st == Linie::TraceStartStatus::NoMemory ? "no memory"
                                    : st == Linie::TraceStartStatus::Busy     ? "busy" : "too small";
                    Sein::Warn("PIPE:profile", "pe_profile_start: trace of %llu MB refused (%s)",
                               (unsigned long long)(bytes >> 20), why);
                    return Renge::MakeError(id,
                        st == Linie::TraceStartStatus::NoMemory
                            ? "The game process could not spare " + std::to_string(bytes >> 20) +
                              " MB for the trace buffer. Pick a smaller buffer and Start again. The previous trace "
                              "was released before the new buffer was tried."
                        : st == Linie::TraceStartStatus::Busy
                            ? std::string("A game thread is still inside the previous trace's buffer, so it cannot be "
                                          "replaced yet. Wait a moment and Start again.")
                            : std::string("The trace buffer is too small.")).dump();
                }
                traceReply = TraceInfoToJson(Linie::GetTraceInfo());
                if (tickedDropped) traceReply["ticked_dropped"] = tickedDropped;
                if (!namesReply.is_null()) traceReply["names"] = namesReply;
                arms = cfg.arms;
            } else {
                // A recording without the trace leaves no earlier trace's buffer behind in the game.
                JoinArmWorker();
                Linie::FreeTrace();
            }

            Ubel::SetFunctionCapture(captureSetup);
            Linie::StartRecording(&Ubel::CaptureFunctionIdentity, &Ubel::ReadFunctionKey, arms);
            m_profileOwner = conn->ownerKey;   // the starter's: it goes when that client process leaves
            // Snapshot choices need their layouts read while their functions are alive; ticks alone need none.
            if (arms && arms->capacity != 0) StartArmWorker(arms);
            const long long startMs = std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::steady_clock::now() - startT0).count();
            Sein::Info("PIPE:profile", "pe_profile_start: recording begun in %lld ms (hook_active=%d, trace=%llu MB, "
                       "ticked=%llu, by name=%llu, chosen=%llu, stacks=%llu, snapshot buffer=%llu MB, excluded=%llu)",
                       startMs, hookActive ? 1 : 0,
                       (unsigned long long)(traceReply.is_null() ? 0 : traceReply["bytes"].get<uint64_t>() >> 20),
                       (unsigned long long)(traceReply.is_null() ? 0 : traceReply["ticked"].get<uint64_t>()),
                       (unsigned long long)(namesReply.is_null() ? 0 : namesReply["ticks"].get<uint64_t>()),
                       (unsigned long long)(namesReply.is_null() ? 0 : namesReply["chosen"].get<uint64_t>()),
                       (unsigned long long)(namesReply.is_null() || !namesReply.contains("stacks") ? 0
                                            : namesReply["stacks"].get<uint64_t>()),
                       (unsigned long long)(traceReply.is_null() || !traceReply.contains("snap") ? 0
                                            : traceReply["snap"]["bytes"].get<uint64_t>() >> 20),
                       (unsigned long long)(traceReply.is_null() ? 0 : traceReply["excluded"].get<uint64_t>()));
            json data;
            data["recording"]   = true;
            data["hook_active"] = hookActive;
            if (!traceReply.is_null()) data["trace"] = traceReply;
            if (!hookActive) {
                // THREE failure modes, three remedies, never collapsed: "do any invoke
                // first" is unreachable advice on the not-detected path, where the
                // invoke re-enters an already-satisfied one-time init and hits the
                // same early return. ([PEHOOKONCE-2026-08-18])
                const int peOffset = UE5_GetProcessEventOffset();
                if (Stark::PeOffsetUsable(peOffset)) {
                    // TWO install-side causes reach here — MinHook could not place a
                    // trampoline, or the address could not be resolved from a live
                    // UObject's vtable — and this branch cannot tell them apart, so
                    // it must not name only the first. init-*.log does distinguish them.
                    data["hook_detail"] = std::string(
                        "ProcessEvent was located (vtable offset known) but the hook is not "
                        "installed. Either the trampoline could not be placed near it, or the "
                        "address could not be resolved from a live object. Change to another "
                        "map/scene and Start again — or restart the game + re-inject. "
                        "init-*.log says which: 'hook install failed' vs 'cannot resolve "
                        "ProcessEvent address for hooking'.");
                } else if (peOffset == Stark::kPeOffsetNotDetected) {
                    // TWO causes reach this sentinel and the DLL does not narrow it
                    // here, so the text must not pick one. Naming only the
                    // no-scan case would give advice that cannot work on the
                    // other path.
                    data["hook_detail"] = std::string(
                        "ProcessEvent is not resolved yet, and detection is still ARMED — "
                        "this attempt changed nothing. Either no scan has run in this process "
                        "(a proxy DLL starts the pipe server only, so there is no UObject to "
                        "read a vtable from), or a detected slot was rejected because the hook "
                        "never fired. Run a scan, then Start again; init-*.log tells you which "
                        "— 'no UObject vtable available yet' vs 'VALIDATION FAILED'.");
                } else {
                    data["hook_detail"] = std::string(
                        "ProcessEvent detection FAILED on this game — the vtable slot could not "
                        "be determined, or a detected slot never fired and was rejected. Check "
                        "init-*.log for 'DetectProcessEvent' / 'VALIDATION FAILED'. Re-deploying "
                        "the DLL will NOT help; restart the game and re-inject.");
                }
            }
            return Renge::MakeResponse(id, data).dump();
        }

        if (cmd == Renge::CMD_PE_PROFILE_STOP) {
            std::lock_guard<std::mutex> profileLock(m_profileMu);   // one writer at a time (Fern.h)
            // [LIVEFUNCS-STEP2] The trace before the table: a name arms its address on the table's read, so arms keep
            // applying until the trace itself has stopped -- no call between the two loses its hint.
            // Waits until no hook is inside a trace write: after this the ring is fixed and pe_trace_get reads it.
            Linie::StopTrace();
            Linie::StopRecording();   // idempotent; counts retained for pe_profile_get
            FinishArms();             // the last layout reads, then the seal
            Linie::TraceInfo ti = Linie::GetTraceInfo();
            // Read before the release below: a trace of name ticks that never ran is empty and released there, and
            // its reply must still say which names were never called.
            const json names = ArmsSummaryToJson();
            json snapRings = json::array();
            {
                std::vector<Linie::SnapRingInfo> rings;
                if (Linie::SnapRings(rings)) {
                    for (const auto& r : rings) {
                        snapRings.push_back({ { "ring", r.index }, { "cap", r.cap }, { "written", r.written },
                                              { "first_valid", r.firstValid },
                                              { "skipped_budget", r.skippedBudget },
                                              { "dropped_budget", r.droppedBudget } });
                    }
                }
            }
            // A trace that wrote nothing has nothing to read: give its ring back now instead of leaving it in the game
            // until the next Start. The reply still reports it, empty, so the UI can say so.
            const bool hadTrace = ti.allocated;
            if (hadTrace && Linie::ReleaseIfEmpty()) ti.allocated = false;
            Sein::Info("PIPE:profile", "pe_profile_stop: recording frozen (trace: %llu records written, %llu kept%s)",
                       (unsigned long long)ti.written, (unsigned long long)(ti.written - ti.firstValid),
                       ti.quiesced ? "" : ", NOT quiesced: the ring will not be read");
            json data;
            data["recording"] = false;
            if (hadTrace) {
                data["trace"] = TraceInfoToJson(ti);
                if (!snapRings.empty()) data["trace"]["snap_rings"] = snapRings;
            }
            if (!names.empty()) data["names"] = names;
            return Renge::MakeResponse(id, data).dump();
        }

        // [PIPE-PER-PROCESS-2026-11-06] get_holds: every hold, whether it is in force, and who holds it. "you" marks
        // the asker's own, so a client can release only what it set.
        if (cmd == Renge::CMD_GET_HOLDS) {
            json arr = json::array();
            for (const auto& h : KnownHolds()) {
                const uint64_t owner = Voll::Holds().Owner(h);
                json j;
                j["hold"]   = h;
                j["active"] = HoldActive(h);
                j["holder"] = Voll::HoldOwnerJson(owner, conn->ownerKey, IsBackgroundOwner(owner));
                // [D2-3-INVOKE] An ON on its way counts as held for if_free (the debug camera): said, so the listing
                // agrees with the refusal.
                uint64_t sender = 0;
                if (HoldPending(h, sender)) j["pending"] = true;
                // [DBGCAM-RELEASE-STALLED] An AI session's camera release still owed: its OFF is sent again once the
                // queued one has run, unless someone takes the camera first.
                if (h == Grimoire::HOLD_DEBUG_CAMERA && s_cameraReleaseOwedBy.load() != 0) j["release_owed"] = true;
                arr.push_back(j);
            }
            json data;
            data["holds"] = arr;
            // [D2-3-INVOKE] Each client's invokes still queued or running (a -5 one included); the DLL's own workers'
            // are left out. The MCP server reads its own to never resend a queued call.
            json invokes = json::array();
            for (const auto& [owner, count] : Stark::OutstandingInvokes()) {
                if (owner == Voll::kHoldOwnerNone) continue;
                json j;
                j["holder"]      = Voll::HoldOwnerJson(owner, conn->ownerKey, IsBackgroundOwner(owner));
                j["outstanding"] = count;
                invokes.push_back(j);
            }
            data["invokes"] = invokes;
            return Renge::MakeResponse(id, data).dump();
        }

        // === pipe_clients: who holds this pipe's connections ===
        // [PIPE-PER-PROCESS-2026-11-06] No client is disconnected for
        // idling, but who holds the connections can be seen. The asking connection is marked self.
        if (cmd == Renge::CMD_PIPE_CLIENTS) {
            json data;
            data["pipe"]         = Utf8Helpers::EncodeUtf16(Voll::OwnPipeName().c_str(), Voll::OwnPipeName().size());
            data["cap_in_force"] = static_cast<uint32_t>(m_capInForce.load());
            data["build_cap"]    = static_cast<uint32_t>(kMaxPipeInstances);
            json clients = json::array();
            for (const auto& h : SnapshotHolders(conn->seq)) clients.push_back(Voll::HolderToJson(h));
            data["clients"] = clients;
            return Renge::MakeResponse(id, data).dump(-1, ' ', false, json::error_handler_t::replace);
        }

        // ── get_diagnostics: Sense self-health telemetry ──
        // Tier 1 (our own dispatch cost) + Tier 2 (Win32 process facts). Read
        // only; safe to poll. See Sense.h for why this exists.
        if (cmd == Renge::CMD_GET_DIAGNOSTICS) {
            int limit = IntOf(request, "limit", 25);
            if (limit < 0) limit = 0;

            json data;
            const uint64_t uptimeMs = Sense::UptimeMs();
            const uint64_t busyUs   = Sense::TotalBusyUs();
            const double   busyMs   = double(busyUs) / 1000.0;
            data["uptime_ms"]        = uptimeMs;
            data["total_dispatches"] = Sense::TotalDispatches();
            // Fractional ms: the commands this exists to measure are mostly
            // sub-millisecond, so an integer would round the interesting ones away.
            data["total_busy_ms"]    = busyMs;
            // The headline number: what fraction of wall-clock was a dispatcher
            // occupied? A high value with a lagging UI is the evidence non-blocking
            // dispatch would help; a low one says look elsewhere.
            data["busy_percent"] = (uptimeMs > 0)
                ? (busyMs * 100.0 / double(uptimeMs)) : 0.0;

            json cmds = json::array();
            for (const auto& s : Sense::TopCommands(static_cast<size_t>(limit))) {
                json e;
                e["cmd"]      = s.cmd;
                e["count"]    = s.count;
                e["total_ms"] = double(s.totalUs) / 1000.0;
                e["max_ms"]   = double(s.maxUs)   / 1000.0;
                e["last_ms"]  = double(s.lastUs)  / 1000.0;
                e["avg_ms"]   = (s.count > 0)
                    ? (double(s.totalUs) / double(s.count) / 1000.0) : 0.0;
                cmds.push_back(e);
            }
            data["commands"] = cmds;

            const Sense::ProcessStat ps = Sense::SampleProcess();
            json proc;
            proc["working_set_bytes"] = ps.workingSetBytes;
            proc["private_bytes"]     = ps.privateBytes;
            proc["peak_working_set"]  = ps.peakWorkingSet;
            proc["handle_count"]      = ps.handleCount;
            proc["thread_count"]      = ps.threadCount;
            proc["cpu_percent"]       = ps.cpuPercent;   // -1 = needs a 2nd sample
            data["process"] = proc;

            // Class-walk cache occupancy. The cache's bound is a
            // rough estimate; these three numbers are what make it tunable per game.
            // approx_bytes is deliberately rough --
            // it counts the two owned strings and the field vector, and std::string's
            // SSO makes anything finer a lie about the allocator.
            {
                size_t ccEntries = 0, ccFields = 0, ccBytes = 0;
                Ubel::GetClassCacheStats(ccEntries, ccFields, ccBytes);
                json cc;
                cc["entries"]      = ccEntries;
                cc["max_entries"]  = Ubel::kMaxWalkClassCacheEntries;
                cc["fields"]       = ccFields;
                cc["approx_bytes"] = ccBytes;
                // [WALKCLASS-MEMO-REUSE] Entries a re-walk replaced (kept, never freed) and addresses no longer checked.
                size_t parked = 0, stopped = 0;
                Ubel::GetParkedClassWalks(parked, stopped);
                cc["parked_walks"]      = parked;
                cc["stopped_addresses"] = stopped;
                data["class_cache"] = cc;
            }

            // Game-thread health from Stark — already public, and the other half
            // of "is the game starved?". A stalled game thread makes every
            // invoke-bearing command sit in the dispatcher.
            json gt;
            const Stark::GameThreadLiveness live = Stark::GetGameThreadLiveness();
            gt["hook_active"]           = Stark::IsHookActive();
            gt["hook_fire_count"]       = Stark::GetHookFireCount();
            // MsSinceLastHookFire returns UINT64_MAX for "never fired — liveness
            // unknown". Do NOT put that on the wire: it exceeds int64 and every
            // JSON reader with a signed integer type chokes on it (System.Text.Json
            // reports it identically to a fractional value, which sends you looking
            // in the wrong place). -1 is the same "unknown" in a range everyone can
            // parse.
            const uint64_t msSinceFire = Stark::MsSinceLastHookFire();
            gt["ms_since_last_fire"]    = (msSinceFire == UINT64_MAX)
                                            ? int64_t(-1) : int64_t(msSinceFire);
            // `responsive` is the GATE predicate: Unknown counts as responsive, because
            // "no hook yet" means "try". Its meaning stays fixed so an older UI that reads
            // it does not render "Stalled" on a healthy game. `liveness` is the honest
            // three-state answer, and is what the UI renders. (STALLDEFAULT-2026-08-26)
            gt["responsive"]            = Stark::IsGameThreadResponsive();
            gt["liveness"]              =
                (live == Stark::GameThreadLiveness::Unknown)  ? "unknown"
              : (live == Stark::GameThreadLiveness::Stalled)  ? "stalled"
                                                              : "responsive";
            gt["invoke_timeout_ms"]     = Stark::GetInvokeTimeoutMs();
            data["game_thread"] = gt;

            // Object-pool size over time is a cheap GC / leak signal. Aura, not
            // the UE5_* export layer — the pipe shouldn't reach through the C ABI
            // to reach something it already links directly.
            data["gobjects_count"] = Aura::GetCount();

            return Renge::MakeResponse(id, data).dump();
        }

        if (cmd == Renge::CMD_RESET_DIAGNOSTICS) {
            Sense::Reset();
            json data;
            data["ok"] = true;
            return Renge::MakeResponse(id, data).dump();
        }

        if (cmd == Renge::CMD_PE_PROFILE_GET) {
            int limit = IntOf(request, "limit", 200);
            // [LIVEFUNCS-HIDE-PERFRAME] Opt-in: leave out the functions that fire every frame through the recording,
            // BEFORE the limit, so their rows go to the low-count functions instead of being cut after them.
            bool skipPerFrame = request.value("skip_per_frame", false);
            // [TRACE-UNLOADED-NAMES] Opt-in, like skip_per_frame: a function unloaded since it fired comes back named
            // from its first call and marked `unloaded`. An older UI never asks, so it never gets a row whose address
            // is dead -- it would offer to tick it or disassemble it.
            const bool includeUnloaded = request.value("include_unloaded", false);

            std::vector<Linie::FuncStat> snap;
            uint64_t windowMs = 0;
            Linie::Snapshot(snap, windowMs);

            // Over the whole table, not the page: how many functions (and their calls) are no longer what fired --
            // unloaded or their address taken by another function -- and how many of those have no name at all.
            // The cheap test (a slot and a name read), not DescribeFunction: name resolution is what the cap below
            // exists to bound.
            int unloadedFuncs = 0, unnamedFuncs = 0;
            uint64_t unloadedCalls = 0, unnamedCalls = 0;
            for (const auto& s : snap) {
                const Ubel::FuncState st = Ubel::ClassifyFunction(s.func, s.ident);
                if (st == Ubel::FuncState::Unloaded || st == Ubel::FuncState::Recycled) {
                    ++unloadedFuncs;
                    unloadedCalls += s.count;
                } else if (st == Ubel::FuncState::Unnamed) {
                    ++unnamedFuncs;
                    unnamedCalls += s.count;
                }
            }

            uint64_t totalCalls = 0;
            int perFrameHidden = 0;
            // Which ones, by address: a diff needs to know a function was left out of its baseline, or it reads NEW
            // in an action recording where it fired less (the game paused for a menu) and was not left out.
            json perFrameFuncs = json::array();
            for (const auto& s : snap) {
                totalCalls += s.count;
                if (skipPerFrame && Linie::IsPerFrame(s, windowMs)) {
                    ++perFrameHidden;
                    perFrameFuncs.push_back(Renge::AddrToStr(s.func));
                }
            }

            // Sort by fire count desc; resolve only the capped set (name resolution
            // is the cost, so we pay it after the sort + cap, not per stored entry).
            // first_seq (call-stream order) rides along so the UI can re-sort by it.
            std::sort(snap.begin(), snap.end(),
                      [](const Linie::FuncStat& a, const Linie::FuncStat& b) { return a.count > b.count; });

            // Transient-UI discriminator. A widget class's own methods all fire for
            // the FIRST time when the widget is created (e.g. opening a shop), so they
            // flood a baseline-diff as "new" — but the widget is the RESULT of the
            // action, not its entry point. is_widget lets the UI hide them to surface
            // the persistent opener (on a controller / subsystem / component).
            static const std::unordered_set<std::string> kWidgetBases{ "UserWidget", "Widget" };

            json functions = json::array();
            int emitted = 0;
            // Cadence diagnostic: count + list the periodic-looking candidates
            // (same band the UI's PeProfileEntry.IsPeriodic uses) so an idle-window
            // recording is verifiable from the log, not just the UI.
            int periodicCount = 0, periodicLogged = 0;
            std::string periodicSummary;
            bool profileTruncated = false;
            for (size_t i = 0; i < snap.size() && emitted < limit; ++i) {
                // Cooperative abort -- and recorded, see the list_enums note. A short
                // profile reads as "the game called fewer functions", which is exactly
                // the wrong conclusion to hand a profiler.
                if ((i & 0xFFF) == 0 && Tot::Requested()) { profileTruncated = true; break; }
                if (skipPerFrame && Linie::IsPerFrame(snap[i], windowMs)) continue;   // counted above, never emitted
                // [TRACE-UNLOADED-NAMES] What the address is now, against what was read at the function's first call.
                const Ubel::FunctionDescription fd = Ubel::DescribeFunction(snap[i].func, snap[i].ident);
                const bool gone = fd.state == Ubel::FuncState::Unloaded || fd.state == Ubel::FuncState::Recycled;
                if (fd.state == Ubel::FuncState::Unnamed) continue;   // nothing says what it was: counted, not emitted
                if (gone && !includeUnloaded) continue;              // an older UI: no row with a dead address
                // [LIVEFUNCS-STEP2] The row's name key: the four ints its strings are rendered from, read once,
                // so a key the UI sends back names exactly the row it showed. A live function's now; a gone one's, or
                // one whose slot no longer reads as a Function, from its first call.
                std::string cls = fd.className, fname = fd.name;
                Linie::NameKey key{};
                bool haveKey = false;
                if (fd.state == Ubel::FuncState::Live && Ubel::ReadNameKey(snap[i].func, key) && key.clsIdx != 0) {
                    haveKey = true;
                    fname = Serie::GetString(key.fnIdx, key.fnNum);
                    cls   = Serie::GetString(key.clsIdx, key.clsNum);
                } else if (snap[i].ident.captured) {
                    haveKey = true;
                    key = Linie::NameKey{ snap[i].ident.nameIndex, snap[i].ident.nameNumber,
                                          snap[i].ident.classIndex, snap[i].ident.classNumber };
                    fname = Serie::GetString(key.fnIdx, key.fnNum);
                    cls   = Serie::GetString(key.clsIdx, key.clsNum);
                }
                json item;
                item["class_name"] = cls;
                item["func_name"]  = fname;
                if (haveKey) item["fname_key"] = json::array({ key.fnIdx, key.fnNum, key.clsIdx, key.clsNum });
                // Always, not only behind skip_per_frame: the flag describes the row, and the UI needs it on every row it
                // shows.
                if (Linie::IsPerFrame(snap[i], windowMs)) item["per_frame"] = true;
                item["func_addr"]  = Renge::AddrToStr(snap[i].func);
                item["num_parms"]  = fd.numParms;
                item["parms_size"] = fd.parmsSize;
                item["count"]      = snap[i].count;
                item["first_seq"]  = snap[i].firstSeq;        // call-stream position of first fire
                item["function_flags"] = fd.functionFlags;   // let the UI tag Event/Delegate/Callable
                // A dead class cannot be asked: the capture made the widget test at the first call.
                item["is_widget"]  = fd.widgetKnown ? fd.isWidget
                                                    : Aura::ClassDerivesFromAny(Ubel::GetOuter(snap[i].func), kWidgetBases);
                if (gone) item["unloaded"] = true;
                if (fd.state == Ubel::FuncState::Recycled) item["recycled"] = true;
                // Another function took this address during the recording; the count is both.
                if (snap[i].ident.reused) item["reused"] = true;
                item["mean_period_ms"] = snap[i].meanPeriodMs;   // cadence: inter-arrival mean
                item["cv"]             = snap[i].cv;             //   + coefficient of variation (regularity)
                item["gap_samples"]    = snap[i].gapSamples;     //   + how many gaps measured
                functions.push_back(item);
                ++emitted;
                // Periodic candidate: enough gaps, regular (low cv), out of the per-frame
                // (Tick) band, within a plausible gameplay-timer window.
                if (snap[i].gapSamples >= 3 && snap[i].cv <= 0.25 &&
                    snap[i].meanPeriodMs > 40.0 && snap[i].meanPeriodMs <= 30000.0) {
                    ++periodicCount;
                    if (periodicLogged < 12) {
                        char buf[192];
                        snprintf(buf, sizeof(buf), "%s%s::%s ~%.0fms cv=%.2f x%llu",
                                 periodicLogged ? ", " : "", cls.c_str(), fname.c_str(),
                                 snap[i].meanPeriodMs, snap[i].cv,
                                 (unsigned long long)snap[i].gapSamples);
                        periodicSummary += buf;
                        ++periodicLogged;
                    }
                }
            }

            Sein::Info("PIPE:profile",
                       "pe_profile_get: %d distinct funcs, %llu total calls, %d emitted (limit %d), "
                       "%d per-frame hidden (asked: %d, window %llu ms); %d periodic-looking [%s]",
                       static_cast<int>(snap.size()), (unsigned long long)totalCalls, emitted, limit,
                       perFrameHidden, skipPerFrame ? 1 : 0, (unsigned long long)windowMs,
                       periodicCount, periodicSummary.c_str());

            json data;
            data["recording"]      = Linie::IsActive();
            data["distinct_funcs"] = static_cast<int>(snap.size());
            data["total_calls"]    = totalCalls;
            // [LIVEFUNCS-TIMELINE-2026-10-04] The window the counts cover, so the UI can turn total_calls into a
            // call rate: the trace slider's estimate of how many seconds a buffer keeps.
            data["window_ms"]      = windowMs;
            data["functions"]      = functions;
            // [TRACE-UNLOADED-NAMES] Always sent: an absent key tells the UI this DLL predates them.
            data["unloaded_funcs"] = unloadedFuncs;
            data["unloaded_calls"] = unloadedCalls;
            data["unnamed_funcs"]  = unnamedFuncs;
            data["unnamed_calls"]  = unnamedCalls;
            // Only when asked: an absent key tells the UI this DLL predates the option, so nothing was left out.
            if (skipPerFrame) {
                data["per_frame_hidden"] = perFrameHidden;
                data["per_frame_funcs"]  = perFrameFuncs;
            }
            if (profileTruncated) data["truncated"] = true;
            return Renge::MakeResponse(id, data).dump();
        }

        // === [LIVEFUNCS-TIMELINE-2026-10-04] The stopped call trace, read by the Call Trace tab. ===
        // pe_trace_get: one page of the ring as its 40-byte slots, base64 (hex would double the bytes on a buffer
        // of up to 512 MB). Stateless paging like the other paged commands: the reply's `next` is where the
        // following page starts, and paging ends at `written`.
        if (cmd == Renge::CMD_PE_TRACE_GET) {
            constexpr int64_t kPageDefault = 65536;
            constexpr int64_t kPageMax     = 262144;   // 10 MB of records, about 13 MB of base64 per reply
            const uint64_t from = request.value("from", uint64_t(0));
            int64_t maxRecs = request.value("max", kPageDefault);
            if (maxRecs < 1) maxRecs = 1;
            if (maxRecs > kPageMax) maxRecs = kPageMax;

            // The state reported is the one the copy saw, under the same lock: a Start between a separate read and
            // the copy would hand back another recording's state with this one's records.
            Linie::TraceInfo ti;
            std::vector<Linie::TraceRecord> recs;
            uint64_t next = from;
            const bool copied = Linie::CopyTrace(from, static_cast<size_t>(maxRecs), recs, &next, &ti);
            json data = TraceInfoToJson(ti);
            if (!copied) {
                // Nothing to read: no trace, one still recording, or a stop that never quiesced.
                data["count"] = 0;
                data["next"]  = from;
                data["data"]  = "";
                return Renge::MakeResponse(id, data).dump();
            }
            data["count"] = recs.size();
            data["next"]  = next;
            data["data"]  = Linie::Base64Encode(reinterpret_cast<const uint8_t*>(recs.data()),
                                                recs.size() * sizeof(Linie::TraceRecord));
            return Renge::MakeResponse(id, data).dump();
        }

        // pe_trace_names: the names of the distinct functions (kind "funcs") or calling objects (kind "objs") in the
        // kept window, paged. Resolved now, after Stop, so a name is what is at that address NOW: an object whose
        // own index no longer leads back to it is reported not live and is not read.
        if (cmd == Renge::CMD_PE_TRACE_NAMES) {
            const std::string kind = request.value("kind", std::string("funcs"));
            if (kind != "funcs" && kind != "objs") return Renge::MakeError(id, "kind must be \"funcs\" or \"objs\"").dump();
            int64_t offset = request.value("offset", int64_t(0));
            int64_t limit  = request.value("limit", int64_t(2000));
            if (offset < 0) offset = 0;
            if (limit < 1) limit = 1;
            if (limit > 20000) limit = 20000;

            std::vector<uintptr_t> funcs, objs;
            std::vector<Linie::FuncIdentity> idents;   // parallel to funcs: what the table read at each first call
            uint64_t gen = 0;
            json data;
            data["kind"] = kind;
            const bool have = Linie::TraceDistinct(funcs, objs, &gen, &idents);
            data["gen"] = gen;
            // Asked for one recording's names while the DLL holds another: answer nothing and say so.
            if (have && request.contains("gen") && request.value("gen", uint64_t(0)) != gen) {
                data["stale"] = true;
                data["total"] = 0;
                data["offset"] = offset;
                data["count"] = 0;
                data["items"] = json::array();
                return Renge::MakeResponse(id, data).dump();
            }
            if (!have) {
                data["total"] = 0;
                data["offset"] = offset;
                data["count"] = 0;
                data["items"] = json::array();
                return Renge::MakeResponse(id, data).dump();
            }
            const std::vector<uintptr_t>& list = (kind == "objs") ? objs : funcs;
            json items = json::array();
            bool truncated = false;
            const size_t end = std::min(list.size(), static_cast<size_t>(offset) + static_cast<size_t>(limit));
            for (size_t i = static_cast<size_t>(offset); i < end; ++i) {
                if ((i & 0xFF) == 0 && Tot::Requested()) { truncated = true; break; }
                const uintptr_t a = list[i];
                json it;
                it["addr"] = Renge::AddrToStr(a);
                if (kind == "objs") {
                    const int32_t idx = Ubel::GetIndex(a);
                    const bool live = idx >= 0 && Aura::GetByIndex(idx) == a;
                    it["live"] = live;
                    if (live) {
                        it["name"] = Ubel::GetName(a);
                        const uintptr_t cls = Ubel::GetClass(a);
                        it["class_name"] = cls ? Ubel::GetName(cls) : std::string();
                    }
                } else {
                    // [TRACE-UNLOADED-NAMES] `live` keeps its meaning -- the address still holds the function that
                    // fired -- so an older UI, which names only what is live, shows the address as before. An unloaded
                    // or recycled one carries the name read at its first call, marked.
                    const Ubel::FunctionDescription fd =
                        Ubel::DescribeFunction(a, i < idents.size() ? idents[i] : Linie::FuncIdentity{});
                    it["live"] = fd.state == Ubel::FuncState::Live;
                    if (fd.state != Ubel::FuncState::Unnamed) {
                        it["func_name"]      = fd.name;
                        it["class_name"]     = fd.className;
                        it["function_flags"] = fd.functionFlags;
                        it["num_parms"]      = fd.numParms;
                        it["parms_size"]     = fd.parmsSize;
                    }
                    if (fd.state == Ubel::FuncState::Unloaded || fd.state == Ubel::FuncState::Recycled)
                        it["unloaded"] = true;
                    if (fd.state == Ubel::FuncState::Recycled) it["recycled"] = true;
                    // The address held another function during the recording; its calls are mixed.
                    if (i < idents.size() && idents[i].reused) it["reused"] = true;
                    // [LIVEFUNCS-STEP2] Where a live native function's code is, for a CE address; "" for a script
                    // function (its Func is the interpreter) or one not found. Never for a dead address.
                    if (fd.state == Ubel::FuncState::Live) {
                        constexpr uint32_t kFuncNative = 0x00000400;
                        const bool script = fd.functionFlags != 0 && !(fd.functionFlags & kFuncNative);
                        const uintptr_t code = script ? 0 : Aura::GetFunctionCodeAddr(a);
                        it["code_addr"] = code ? Renge::AddrToStr(code) : std::string();
                    }
                }
                items.push_back(std::move(it));
            }
            data["total"]  = list.size();
            data["offset"] = offset;
            data["count"]  = items.size();
            data["items"]  = std::move(items);
            if (truncated) data["truncated"] = true;
            return Renge::MakeResponse(id, data).dump();
        }

        // pe_trace_release: the UI has read the trace; give the game its memory back now rather than at the next
        // Start or when the client leaves. With `gen`, only that recording, and only once it has stopped: the release
        // a reader sends for what it read never frees a newer recording.
        // [LIVEFUNCS-STEP2] pe_snap_layouts: every arm of the stopped trace -- one load of a chosen function --
        // with its layout, paged by arms; layouts shared by several arms are sent once per page. Read once per load.
        if (cmd == Renge::CMD_PE_SNAP_LAYOUTS) {
            int64_t offset = request.value("offset", int64_t(0));
            int64_t limit  = request.value("limit", int64_t(1024));
            if (offset < 0) offset = 0;
            if (limit < 1) limit = 1;
            if (limit > 4096) limit = 4096;
            uint64_t gen = 0;
            const std::shared_ptr<Linie::ArmState> arms = Linie::TraceArms(&gen);
            const Linie::TraceInfo ti = Linie::GetTraceInfo();
            json data = TraceInfoToJson(ti);
            data["offset"] = offset;
            if (request.contains("gen") && request.value("gen", uint64_t(0)) != gen) {
                data["stale"] = true;   // another recording than the one asked for: nothing of it
                data["total"] = 0;
                data["count"] = 0;
                data["arms"] = json::array();
                data["layouts"] = json::array();
                return Renge::MakeResponse(id, data).dump();
            }
            std::vector<Linie::ArmView> views;
            if (arms) views = Linie::CopyArms(*arms);
            json rings = json::array();
            std::vector<Linie::SnapRingInfo> ri;
            if (Linie::SnapRings(ri)) {
                for (const auto& r : ri) {
                    rings.push_back({ { "ring", r.index }, { "cap", r.cap }, { "written", r.written },
                                      { "first_valid", r.firstValid }, { "skipped_budget", r.skippedBudget },
                                      { "dropped_budget", r.droppedBudget } });
                }
            }
            data["rings"] = std::move(rings);
            json armsJ = json::array(), layoutsJ = json::array();
            std::unordered_map<const void*, size_t> layoutIndex;
            size_t bytes = 0, i = static_cast<size_t>(offset);
            bool truncated = false;
            for (; i < views.size() && armsJ.size() < static_cast<size_t>(limit); ++i) {
                if ((i & 0xFF) == 0 && Tot::Requested()) { truncated = true; break; }
                if (bytes > kSnapPageBytes) break;
                const Linie::ArmView& v = views[i];
                json a;
                a["index"]          = v.index;
                a["ring"]           = v.rec.ring;
                a["addr"]           = Renge::AddrToStr(v.rec.addr);
                a["class_name"]     = Serie::GetString(v.rec.ident.classIndex, v.rec.ident.classNumber);
                a["func_name"]      = Serie::GetString(v.rec.ident.nameIndex, v.rec.ident.nameNumber);
                a["function_flags"] = Hex64(v.rec.ident.functionFlags);
                a["parms_size"]     = v.rec.ident.parmsSize;
                a["num_parms"]      = v.rec.ident.numParms;
                a["arm_ms"]         = v.rec.armMs;
                a["state"]          = ArmStateName(v.state);
                if (!v.why.empty()) a["why"] = v.why;
                if (v.state != Linie::ArmLayoutState::Pending &&
                    v.state != Linie::ArmLayoutState::NotReadBeforeStop) a["read_ms"] = v.readMs;
                if (v.layout) {
                    auto it = layoutIndex.find(v.layout.get());
                    if (it == layoutIndex.end()) {
                        json lj = ParamLayoutToJson(*static_cast<const Ubel::ParamLayout*>(v.layout.get()));
                        bytes += lj.dump().size();
                        it = layoutIndex.emplace(v.layout.get(), layoutsJ.size()).first;
                        layoutsJ.push_back(std::move(lj));
                    }
                    a["layout"] = it->second;
                }
                bytes += 256;
                armsJ.push_back(std::move(a));
            }
            data["total"]   = views.size();
            data["count"]   = armsJ.size();
            data["next"]    = i;
            data["arms"]    = std::move(armsJ);
            data["layouts"] = std::move(layoutsJ);
            if (truncated) data["truncated"] = true;
            return Renge::MakeResponse(id, data).dump();
        }

        // pe_snap_get: one page of one snapshot ring, each slot decoded with its own arm's layout. The slots are copied
        // under the trace's lock, decoded outside it. Refused (count 0) while tracing, unquiesced or released.
        if (cmd == Renge::CMD_PE_SNAP_GET) {
            const int64_t ringIn = request.value("ring", int64_t(-1));
            const uint64_t from  = request.value("from", uint64_t(0));
            int64_t maxSlots = request.value("max", int64_t(1024));
            if (maxSlots < 1) maxSlots = 1;
            if (maxSlots > 4096) maxSlots = 4096;
            uint64_t gen = 0;
            const std::shared_ptr<Linie::ArmState> arms = Linie::TraceArms(&gen);
            json data = TraceInfoToJson(Linie::GetTraceInfo());
            data["ring"] = ringIn;
            const uint32_t ring = ringIn < 0 || ringIn > UINT32_MAX ? UINT32_MAX : static_cast<uint32_t>(ringIn);   // no such ring
            const bool stale = request.contains("gen") && request.value("gen", uint64_t(0)) != gen;
            // [LIVEFUNCS-STEP3] kind "stack": one page of one stack ring (numbered among the stack rings), same
            // refusals. The frames are integers copied under the trace's lock; each distinct address of the page is
            // resolved once, outside it -- module, RVA, the function holding ret-1, ours or not, ProcessEvent or not.
            if (request.contains("kind") && request["kind"].is_string() && request["kind"].get<std::string>() == "stack") {
                data["kind"] = "stack";
                json ringsJ = json::array();
                std::vector<Linie::SnapRingInfo> sri;
                if (!stale && Linie::StackRings(sri)) {
                    for (const auto& r : sri) {
                        ringsJ.push_back({ { "ring", r.index }, { "cap", r.cap }, { "depth", r.cap / 8 },
                                           { "written", r.written }, { "first_valid", r.firstValid },
                                           { "skipped_budget", r.skippedBudget }, { "dropped_budget", r.droppedBudget },
                                           { "spent_ticks", r.spentTicks } });
                    }
                }
                data["rings"] = std::move(ringsJ);
                if (stale) data["stale"] = true;
                std::vector<Linie::StackCopy> stacks;
                uint64_t snext = from, sorphans = 0;
                const bool got = !stale &&
                    Linie::CopyStacks(ring, from, static_cast<size_t>(maxSlots), stacks, &snext,
                                      &sorphans);
                if (!got) {
                    data["count"] = 0;
                    data["next"]  = from;
                    data["items"] = json::array();
                    data["sites"] = json::array();
                    return Renge::MakeResponse(id, data).dump();
                }
                const uintptr_t processEvent = Stark::HookedAddress();
                std::lock_guard<std::mutex> indexLock(g_codeIndexMu);   // pipe threads only; the hook never takes it
                if (g_codeIndexGen != gen || gen == 0) {
                    std::vector<Aura::CodeEntry> fresh;
                    Aura::CodeIndexStats cost;
                    const bool whole = Aura::CollectCodeEntries(fresh, &cost);
                    Sein::Info("PIPE:profile", "native-entry index: %zu entries from %llu functions of %llu objects in "
                               "%llu ms (%llu ms reading the entries)%s", fresh.size(),
                               (unsigned long long)cost.functions, (unsigned long long)cost.objects,
                               (unsigned long long)(cost.totalMicros / 1000), (unsigned long long)(cost.codeMicros / 1000),
                               whole ? "" : "; cut short by a cancel");
                    g_codeIndex.swap(fresh);
                    g_codeIndexGen = whole ? gen : 0;
                }
                json items = json::array(), sites = json::array();
                std::unordered_map<uint64_t, size_t> siteOf;
                size_t bytes = 0;
                uint64_t pageNext = snext;
                for (size_t k = 0; k < stacks.size(); ++k) {
                    const Linie::StackCopy& s = stacks[k];
                    if (bytes > kSnapPageBytes || ((k & 0xFF) == 0 && k && Tot::Requested())) {
                        pageNext = s.index;   // the rest on the next page, its orphans too
                        sorphans = s.orphansBefore;
                        break;
                    }
                    json frames = json::array();
                    for (uint64_t a : s.frames) {
                        auto it = siteOf.find(a);
                        if (it == siteOf.end()) {
                            Macht::CodeSite cs;
                            const bool inModule = Macht::DescribeCode(static_cast<uintptr_t>(a), cs);
                            json sj;
                            sj["addr"]   = Renge::AddrToStr(static_cast<uintptr_t>(a));
                            sj["module"] = inModule ? cs.moduleUtf8 : std::string();
                            if (inModule) {
                                sj["module_base"] = Renge::AddrToStr(cs.moduleBase);
                                sj["rva"]         = a - cs.moduleBase;
                            }
                            sj["unwind"] = cs.unwind;
                            if (cs.unwind) {
                                sj["fn"] = Renge::AddrToStr(cs.fnBegin);
                                if (inModule) sj["fn_rva"] = cs.fnBegin - cs.moduleBase;
                                // [LIVEFUNCS-STEP3] The UFunction whose native entry this is, ProcessEvent or
                                // not; `shared` when several enter there (the interpreter, identical code folded).
                                // [A1-INTERP-LABEL] `script` when it is the script functions' entry, the interpreter:
                                // the function named is then only the lowest-addressed of them, not the one running.
                                uintptr_t uf = 0;
                                const size_t n = Aura::LookupCodeEntry(g_codeIndex, cs.fnBegin, uf);
                                if (n != 0) {
                                    sj["ufunc"] = Renge::AddrToStr(uf);
                                    sj["func"]  = Ubel::GetName(uf);
                                    sj["class"] = Ubel::GetName(Ubel::GetOuter(uf));
                                    if (n > 1) sj["shared"] = n;
                                    if (Aura::IsScriptFunction(uf)) sj["script"] = true;
                                }
                            }
                            if (cs.own) sj["own"] = true;
                            if (cs.unwind && processEvent != 0 && cs.fnBegin == processEvent) sj["known"] = "process_event";
                            bytes += sj.dump().size();   // the sites count toward the page as the items do
                            it = siteOf.emplace(a, sites.size()).first;
                            sites.push_back(std::move(sj));
                        }
                        frames.push_back(it->second);
                    }
                    json item;
                    item["index"]     = s.index;
                    item["entry_seq"] = s.entrySeq;
                    item["flags"]     = s.flags;
                    item["ticks"]     = s.ticks;
                    item["len"]       = s.len;
                    item["frames"]    = std::move(frames);
                    bytes += item.dump().size();
                    items.push_back(std::move(item));
                }
                data["count"]   = items.size();
                data["next"]    = pageNext;
                data["orphans"] = sorphans;
                data["items"]   = std::move(items);
                data["sites"]   = std::move(sites);
                return Renge::MakeResponse(id, data).dump();
            }
            std::vector<Linie::SnapCopy> slots;
            uint64_t next = from, orphans = 0;
            const bool copied = !stale &&
                Linie::CopySnaps(ring, from, static_cast<size_t>(maxSlots), slots, &next,
                                 &orphans);
            if (stale) data["stale"] = true;
            if (!copied) {
                data["count"] = 0;
                data["next"]  = from;
                data["items"] = json::array();
                return Renge::MakeResponse(id, data).dump();
            }
            std::vector<Linie::ArmView> views;
            if (arms) views = Linie::CopyArms(*arms);
            const Ubel::SnapDecodeCtx ctx = LiveSnapDecodeCtx();
            json items = json::array();
            size_t bytes = 0;
            uint64_t pageNext = next;
            for (size_t k = 0; k < slots.size(); ++k) {
                const Linie::SnapCopy& s = slots[k];
                if (bytes > kSnapPageBytes || ((k & 0xFF) == 0 && k && Tot::Requested())) {
                    pageNext = s.index;   // the rest on the next page, its orphans too
                    orphans = s.orphansBefore;
                    break;
                }
                json it;
                it["index"]     = s.index;
                it["entry_seq"] = s.entrySeq;
                it["phase"]     = s.after ? "return" : "entry";
                it["len"]       = s.len;
                it["flags"]     = s.flags;
                it["arm"]       = s.arm;
                it["data"]      = Linie::Base64Encode(s.bytes.data(), s.bytes.size());
                const Ubel::SlotDecode d = Ubel::DecodeSlot(views, s.arm, s.bytes.data(),
                                                            static_cast<uint32_t>(s.bytes.size()), s.after, ctx);
                if (d.layout) {
                    json vals = json::array();
                    for (const auto& v : d.values) vals.push_back(SnapValueToJson(v));
                    it["values"] = std::move(vals);
                } else {
                    it["raw_only"] = ArmStateName(d.state);   // why there are no values: the arm's layout state
                }
                bytes += it.dump().size();
                items.push_back(std::move(it));
            }
            data["count"]   = items.size();
            data["next"]    = pageNext;
            data["orphans"] = orphans;
            data["items"]   = std::move(items);
            return Renge::MakeResponse(id, data).dump();
        }

        if (cmd == Renge::CMD_PE_TRACE_RELEASE) {
            std::lock_guard<std::mutex> profileLock(m_profileMu);   // one writer at a time (Fern.h)
            bool released;
            if (request.contains("gen")) {
                // [LIVEFUNCS-STEP2] The layout worker goes with its own trace only: a release of an older recording,
                // which the UI sends once a new one runs, must not end the running one's.
                const uint64_t gen = request.value("gen", uint64_t(0));
                const Linie::TraceInfo now = Linie::GetTraceInfo();
                if (now.gen == gen && !now.tracing) JoinArmWorker();
                released = Linie::FreeTraceIfGen(gen);
            } else {
                JoinArmWorker();
                Linie::FreeTrace();
                released = !Linie::GetTraceInfo().allocated;
            }
            Sein::Info("PIPE:profile", "pe_trace_release: %s", released ? "trace buffer released" : "nothing released");
            json data;
            data["released"] = released;
            return Renge::MakeResponse(id, data).dump();
        }

        // === find_by_address: Reverse lookup — address to UObject instance ===
        // Always runs the standard FindByAddress (UObject containment + backward
        // memory scan). Additionally runs container-aware FindInContainers when:
        //   - request includes "scan_containers": true (UI opt-in), OR
        //   - the standard search returned no exact/containment match
        // Container matches let the UI surface "this address is element [N] of
        // ObjA.SomeArray" so the user can jump straight into that element.
        if (cmd == Renge::CMD_FIND_BY_ADDRESS) {
            std::string addrStr = request.value("addr", "");
            if (addrStr.empty()) return Renge::MakeError(id, "Missing addr").dump();

            uintptr_t queryAddr = Renge::StrToAddr(addrStr);
            auto lookupResult = Aura::FindByAddress(queryAddr);
            bool requestedContainerScan = request.value("scan_containers", false);

            json data;
            data["found"] = lookupResult.found;

            if (lookupResult.found) {
                // match_type: legacy "exact" / "contains" string for back-compat.
                // match_kind: more precise — "exact" / "contains" / "backward" / "nearest".
                // Clients should prefer match_kind to distinguish low-confidence
                // "nearest" fallbacks (addr beyond PropertiesSize) from real containment.
                data["match_type"]       = lookupResult.exactMatch ? "exact" : "contains";
                data["match_kind"]       = lookupResult.matchKind.empty()
                                              ? (lookupResult.exactMatch ? "exact" : "contains")
                                              : lookupResult.matchKind;
                data["addr"]             = Renge::AddrToStr(lookupResult.objectAddr);
                data["index"]            = lookupResult.index;
                data["name"]             = lookupResult.name;
                data["class"]            = lookupResult.className;
                data["outer"]            = Renge::AddrToStr(lookupResult.outer);
                data["offset_from_base"] = lookupResult.offsetFromBase;
                data["query_addr"]       = addrStr;
            }

            // Container scan: opt-in, or fallback when nothing else hit.
            // Heap-allocated TArray data buffers don't fall inside any
            // UObject's PropertiesSize, so this is the only way to attribute
            // those addresses to an owner.
            if (requestedContainerScan || !lookupResult.found) {
                Aura::ContainerScanStats stats;
                auto containerMatches = Aura::FindInContainers(queryAddr, 16, &stats);

                // Deep fallback: the shallow scan only finds values stored
                // INLINE in a container buffer. A value in a SEPARATELY-
                // allocated nested container (TArray inside a struct element of
                // a TMap value inside a struct element of a TArray, …) needs a
                // recursive descent. Only run it when the shallow scan found
                // nothing AND the caller opted in via container_depth > 1, so
                // the common (fast) case is never slowed.
                int containerDepth = IntOf(request, "container_depth", 1);
                int containerElemCap = IntOf(request, "container_elem_cap", 256);
                bool deepRan = false;
                if (containerMatches.empty() && containerDepth > 1) {
                    Aura::ContainerScanStats deepStats;
                    containerMatches = Aura::FindInContainersDeep(queryAddr, 8, containerDepth,
                                                                  containerElemCap, &deepStats);
                    // Fold BOTH passes, unconditionally. Keeping only one pass's stats
                    // would describe a pass that had nothing to do with the answer, or
                    // drop the deep pass's own deadline flag (a partial-but-successful
                    // deep scan would then read as complete). The whole stated purpose
                    // of this block is to let the user tell a clean miss from a
                    // truncated scan, so the deadline flag must be the OR of the two
                    // and the wall time the SUM — the user waited for both.
                    //
                    // Guarded on objectsTotal: FindInContainersDeep zeroes `stats` and
                    // returns early when it cannot scan at all, and folding THAT in
                    // would overwrite the shallow pass's honest counters with 0/N —
                    // a scan that really did complete would then read as truncated.
                    if (deepStats.objectsTotal > 0) {
                        stats.objectsScanned = deepStats.objectsScanned;
                        stats.objectsTotal   = deepStats.objectsTotal;
                        stats.classesPrimed  = deepStats.classesPrimed;
                    }
                    stats.durationMs    += deepStats.durationMs;
                    stats.deadlineHit    = stats.deadlineHit || deepStats.deadlineHit;
                    deepRan = true;
                }

                // Surface scan stats so the UI can distinguish "really not in
                // any container" from "scan got cut off by the deadline".
                json scanInfo;
                scanInfo["objects_scanned"] = stats.objectsScanned;
                scanInfo["objects_total"]   = stats.objectsTotal;
                scanInfo["classes_primed"]  = stats.classesPrimed;
                scanInfo["duration_ms"]     = stats.durationMs;
                scanInfo["deadline_hit"]    = stats.deadlineHit;
                scanInfo["deep_scan"]       = deepRan;
                data["container_scan"]      = scanInfo;

                json arr = json::array();
                for (const auto& m : containerMatches) {
                    json mj;
                    mj["owner_addr"]    = Renge::AddrToStr(m.ownerObj);
                    mj["owner_index"]   = m.ownerIndex;
                    mj["owner_name"]    = m.ownerName;
                    mj["owner_class"]   = m.ownerClassName;
                    mj["field_offset"]  = m.fieldOffset;
                    mj["field_name"]    = m.fieldName;
                    mj["field_type"]    = m.fieldType;
                    mj["inner_type"]    = m.innerType;
                    mj["element_index"] = m.elementIndex;
                    mj["element_size"]  = m.elementSize;
                    mj["intra_offset"]  = m.intraOffset;
                    mj["data_addr"]     = Renge::AddrToStr(m.dataAddr);
                    mj["count"]         = m.count;
                    if (!m.note.empty())
                        mj["note"]      = m.note;
                    // Deeply-nested value: emit the chain of additional hops so
                    // the UI can show the full path + drill all levels.
                    if (!m.nestedChain.empty()) {
                        json chain = json::array();
                        for (const auto& h : m.nestedChain) {
                            json hj;
                            hj["field_offset"]   = h.fieldOffset;
                            hj["field_name"]     = h.fieldName;
                            hj["field_type"]     = h.fieldType;
                            hj["inner_type"]     = h.innerType;
                            hj["element_index"]  = h.elementIndex;
                            hj["element_size"]   = h.elementSize;
                            hj["intra_offset"]   = h.intraOffset;
                            hj["data_addr"]      = Renge::AddrToStr(h.dataAddr);
                            hj["map_value_side"] = h.mapValueSide;
                            if (!h.note.empty()) hj["note"] = h.note;
                            chain.push_back(hj);
                        }
                        mj["nested_chain"] = chain;
                    }
                    arr.push_back(mj);
                }
                data["container_matches"] = arr;
            }

            return Renge::MakeResponse(id, data).dump();
        }

        // === find_refs_to_uobject: reverse pointer search ===
        // Given a UObject's address, find every other UObject that holds a
        // pointer to it (direct ObjectProperty/ClassProperty fields,
        // TArray<UObject*> elements, including nested in StructProperty).
        // Resolves the "logical owner" question that UE's OuterPrivate
        // doesn't answer for runtime-spawned objects.
        if (cmd == Renge::CMD_FIND_REFS_TO_UOBJ) {
            std::string addrStr = request.value("addr", "");
            if (addrStr.empty()) return Renge::MakeError(id, "Missing addr").dump();
            uintptr_t target = Renge::StrToAddr(addrStr);
            int32_t maxResults = IntOf(request, "max_results", 32);

            Aura::ContainerScanStats stats;
            auto refs = Aura::FindReferencesToUObject(target, maxResults, &stats);

            json data;
            data["query_addr"] = addrStr;

            json scanInfo;
            scanInfo["objects_scanned"] = stats.objectsScanned;
            scanInfo["objects_total"]   = stats.objectsTotal;
            scanInfo["classes_primed"]  = stats.classesPrimed;
            scanInfo["duration_ms"]     = stats.durationMs;
            scanInfo["deadline_hit"]    = stats.deadlineHit;
            scanInfo["sparse_unlocated"] = stats.sparseUnlocated;   // [P1-SPARSEDELEGATE-REFS]
            scanInfo["sparse_skipped"] = stats.sparseSkipped;       // [R7-A-01]
            scanInfo["cap_hit"]         = stats.capHit;
            scanInfo["cap"]             = stats.cap;
            data["scan"] = scanInfo;

            json arr = json::array();
            for (const auto& r : refs) {
                json rj;
                rj["owner_addr"]    = Renge::AddrToStr(r.ownerObj);
                rj["owner_index"]   = r.ownerIndex;
                rj["owner_name"]    = r.ownerName;
                rj["owner_class"]   = r.ownerClassName;
                rj["field_offset"]  = r.fieldOffset;
                rj["field_name"]    = r.fieldName;
                rj["field_type"]    = r.fieldType;
                if (!r.innerType.empty())
                    rj["inner_type"] = r.innerType;
                rj["element_index"] = r.elementIndex;
                arr.push_back(rj);
            }
            data["references"] = arr;
            return Renge::MakeResponse(id, data).dump();
        }

        // === get_related_objects: forward owned-object graph for one UObject ===
        // "Related Objects" panel: given any UObject (typically an actor), list
        // itself, its class/outer, its Controller<->Pawn counterpart, and the
        // sub-objects it OWNS (components, and for GAS games the ASC -> its
        // UAttributeSet objects). The fast forward view; the reverse "who points
        // at this" view stays find_refs_to_uobject.
        if (cmd == Renge::CMD_GET_RELATED_OBJECTS) {
            std::string addrStr = request.value("addr", "");
            if (addrStr.empty()) return Renge::MakeError(id, "Missing addr").dump();
            // Strict parse (mirror find_path_from_gworld): an unsubstituted CE
            // placeholder / signed / trailing-garbage addr must be an explicit
            // error, not an ambiguous ok:true empty list.
            uintptr_t target = 0;
            if (!Renge::TryStrToAddr(addrStr, target) || !target)
                return Renge::MakeError(id, "Invalid addr").dump();
            int32_t maxResults = IntOf(request, "max_results", 128);

            Aura::RelatedObjectsStats stops;   // [W4-RELATED-STOPS]
            auto rels = Aura::GetRelatedObjects(target, maxResults, &stops);

            json arr = json::array();
            for (const auto& r : rels) {
                json rj;
                rj["addr"]         = Renge::AddrToStr(r.addr);
                rj["index"]        = r.index;
                rj["name"]         = r.name;
                rj["class"]        = r.className;
                rj["relation"]     = r.relation;
                rj["field_name"]   = r.fieldName;
                rj["field_offset"] = r.fieldOffset;
                rj["depth"]        = r.depth;
                rj["parent_addr"]  = Renge::AddrToStr(r.parentAddr);
                arr.push_back(rj);
            }
            json data;
            data["query_addr"] = addrStr;
            data["related"]    = arr;
            data["stops"] = RelatedStopsJson(stops);   // [W4-RELATED-STOPS]
            return Renge::MakeResponse(id, data).dump();
        }

        // === get_current_target: auto-detect the actor the player is targeting ===
        // "Related Objects" (Edel): resolve GWorld -> PlayerController ->
        // Pawn, score the player's outgoing object-pointer fields, and return a
        // ranked candidate list (best-first) the UI feeds into the Related panel.
        if (cmd == Renge::CMD_GET_CURRENT_TARGET) {
            int32_t maxCandidates = IntOf(request, "max_candidates", 8);
            Edel::CurrentTargetResult tr = Edel::DetectCurrentTarget(maxCandidates);

            json arr = json::array();
            for (const auto& c : tr.candidates) {
                json cj;
                cj["addr"]         = Renge::AddrToStr(c.addr);
                cj["index"]        = c.index;
                cj["name"]         = c.name;
                cj["class"]        = c.className;
                cj["score"]        = c.score;
                cj["source_addr"]  = Renge::AddrToStr(c.sourceObject);
                cj["source_class"] = c.sourceClass;
                cj["field_name"]   = c.fieldName;
                cj["field_offset"] = c.fieldOffset;
                cj["reason"]       = c.reason;
                arr.push_back(cj);
            }
            json data;
            data["resolved"]          = tr.resolved;
            data["world"]             = Renge::AddrToStr(tr.world);
            data["player_controller"] = Renge::AddrToStr(tr.playerController);
            data["player_pawn"]       = Renge::AddrToStr(tr.playerPawn);
            data["note"]              = tr.note;
            data["candidates"]        = arr;
            return Renge::MakeResponse(id, data).dump();
        }

        // === resolve_game_engine: locate the live UEngine object ===
        // For the Live Walker "Start from GameEngine" root. Returns the live
        // engine address + class name + whether its standard pointer members
        // (GameViewport / GameInstance) are present and non-null. The UI then
        // walks the address like any instance (no GWorld / AOB involved).
        if (cmd == Renge::CMD_RESOLVE_GAME_ENGINE) {
            Genau::GameEngineInfo info = Genau::FindGameEngine();
            json data;
            data["found"] = (info.engineAddr != 0);
            if (info.engineAddr) {
                data["addr"]             = Renge::AddrToStr(info.engineAddr);
                data["class"]            = info.className;
                data["game_viewport_ok"] = info.gameViewportOk;
                data["game_instance_ok"] = info.gameInstanceOk;
            }
            return Renge::MakeResponse(id, data).dump();
        }

        // === find_path_from_gworld: forward BFS path GWorld -> ... -> target ===
        // "Locate in GWorld": given a target (a UObject, or a property value
        // address), compute the SHORTEST pointer chain from the live UWorld down
        // to it, so the UI can replace the Live Walker breadcrumb spine and land
        // on the target. The inverse of find_refs_to_uobject.
        if (cmd == Renge::CMD_FIND_PATH_FROM_GWORLD) {
            extern uintptr_t g_cachedGWorld;

            std::string targetStr = request.value("target", "");
            if (targetStr.empty()) return Renge::MakeError(id, "Missing target").dump();
            uintptr_t targetAddr = 0;
            if (!Renge::TryStrToAddr(targetStr, targetAddr) || !targetAddr)
                return Renge::MakeError(id, "Invalid target address").dump();

            int32_t maxDepth = IntOf(request, "max_depth", 5);

            // --- Resolve the BFS root. Default is the live UWorld (GWorld);
            //     root_kind="engine" roots the SAME forward BFS at the live
            //     UGameEngine instead ("Locate in GameEngine"), so the UI can
            //     reach engine-layer objects (GameInstance / LocalPlayer / engine
            //     subsystems) that the GWorld graph never touches. NOTE: an engine
            //     root is NOT a superset of GWorld — it sits one hop ABOVE the
            //     world, so streaming / World-Partition actors (which the GWorld
            //     path recovers via RecoverViaWorldLevel, itself gated on a World
            //     root) are typically not_reachable from the engine. ---
            const std::string rootKind = request.value("root_kind", "gworld");
            uintptr_t rootObj = 0;
            if (rootKind == "engine") {
                rootObj = Genau::FindGameEngine().engineAddr;
                if (!rootObj) {
                    json data;
                    data["found"]     = false;
                    data["status"]    = "no_engine";
                    data["root_kind"] = rootKind;
                    return Renge::MakeResponse(id, data).dump();
                }
            } else {
                // Mirror walk_world: deref &GWorld, then fall back to a GObjects
                // UWorld instance scan.
                if (g_cachedGWorld)
                    Macht::ReadSafe(g_cachedGWorld, rootObj);
                bool whole = true;
                if (!rootObj) {
                    whole = Aura::ForEach([&](int32_t, uintptr_t obj) -> bool {
                        uintptr_t cls = Ubel::GetClass(obj);
                        if (!cls) return true;
                        if (Ubel::GetName(cls) == "World") {
                            if (Ubel::GetName(obj).rfind("Default__", 0) == 0) return true; // skip CDO
                            rootObj = obj;
                            return false;
                        }
                        return true;
                    });
                }
                if (!rootObj) {
                    json data;
                    data["found"]     = false;
                    data["status"]    = whole ? "no_gworld" : "cancelled";
                    data["root_kind"] = rootKind;
                    return Renge::MakeResponse(id, data).dump();
                }
            }

            // --- Resolve the target UObject + intra-object offset of the value. ---
            uintptr_t targetObj   = 0;
            int32_t   intraOffset = 0;
            std::string objStr = request.value("object_addr", "");
            if (!objStr.empty()) {
                // Caller already knows the owning UObject (Value Search / Instance
                // Finder) — trust it, skip the expensive FindByAddress scan.
                targetObj = Renge::StrToAddr(objStr);
                if (targetObj && targetAddr >= targetObj && (targetAddr - targetObj) < 0x10000000)
                    intraOffset = static_cast<int32_t>(targetAddr - targetObj);
            }
            bool ownerCut = false;   // a look for the owner stopped early: finding none is then no answer
            if (!targetObj) {
                auto la = Aura::FindByAddress(targetAddr);
                // "nearest" is the object closest in memory, which does not hold the address: a path to it is a path
                // to something else.
                if (la.found && la.matchKind != "nearest") {
                    targetObj   = la.objectAddr;
                    intraOffset = la.offsetFromBase;
                } else {
                    // Maybe the address is inside a heap container buffer.
                    Aura::ContainerScanStats cstats;
                    auto cms = Aura::FindInContainers(targetAddr, 1, &cstats);
                    if (!cms.empty()) {
                        targetObj   = cms[0].ownerObj;
                        intraOffset = 0;  // value is in a heap buffer, not inside the object
                    } else {
                        ownerCut = cstats.deadlineHit;
                        // Deep fallback (mirrors find_by_address): a value in a
                        // SEPARATELY-allocated nested container (a TArray inside a
                        // struct element of a TMap value inside a struct element of
                        // a TArray, …) isn't found by the shallow scan. Only when the
                        // caller opted in via container_depth > 1, so the common
                        // (fast) path is never slowed. Attributes the value to its
                        // owning UObject so the path search has a reachable target.
                        int containerDepth   = IntOf(request, "container_depth", 1);
                        int containerElemCap = IntOf(request, "container_elem_cap", 256);
                        if (containerDepth > 1) {
                            Aura::ContainerScanStats dstats;
                            auto dms = Aura::FindInContainersDeep(targetAddr, 1, containerDepth,
                                                                  containerElemCap, &dstats);
                            if (!dms.empty()) {
                                targetObj   = dms[0].ownerObj;
                                intraOffset = 0;
                            }
                            ownerCut = ownerCut || dstats.deadlineHit;
                        }
                    }
                }
            }
            if (!targetObj) {
                json data;
                data["found"]  = false;
                data["status"] = Tot::Requested() ? "cancelled" : ownerCut ? "owner_deadline" : "invalid_target";
                return Renge::MakeResponse(id, data).dump();
            }

            // deep (opt-in): also follow object pointers inside one struct-element
            // container level (TArray<FStruct> etc.) — reaches objects referenced
            // only from a struct-array element. Heavier; default off.
            bool deep = request.value("deep", false);
            auto path = Aura::FindObjectGraphPath(rootObj, targetObj, maxDepth, 0, deep);

            // Surface the result in the pipe log next to the request (the full
            // trace also lands in the OARR/offsets log). not_reachable with a large
            // `visited` = the object simply isn't referenced from the GWorld graph
            // (e.g. a just-spawned / streaming actor), NOT a depth/timeout issue.
            Sein::Info("PIPE:path",
                "find_path_from_gworld: root_kind=%s root=0x%llX target=0x%llX status=%s found=%d hops=%d visited=%d %lldms (maxDepth=%d) raw_pass=%s skipped=%d",
                rootKind.c_str(), static_cast<unsigned long long>(rootObj),
                static_cast<unsigned long long>(targetObj), path.status.c_str(),
                path.found ? 1 : 0, path.depthReached, path.visited,
                static_cast<long long>(path.durationMs), maxDepth,
                path.rawPass.empty() ? "-" : path.rawPass.c_str(), path.skippedHandleHops);

            json data;
            data["found"]               = path.found;
            data["status"]              = path.status;
            data["root_kind"]           = rootKind;
            data["root_addr"]           = Renge::AddrToStr(rootObj);
            data["root_name"]           = Ubel::GetName(rootObj);
            data["target_obj"]          = Renge::AddrToStr(targetObj);
            data["target_name"]         = Ubel::GetName(targetObj);
            {
                uintptr_t tcls = Ubel::GetClass(targetObj);
                data["target_class"] = tcls ? Ubel::GetName(tcls) : "";
            }
            data["target_intra_offset"] = intraOffset;
            data["max_depth"]           = maxDepth;
            data["deep"]                = deep;
            data["depth"]               = path.depthReached;
            data["visited"]             = path.visited;
            data["duration_ms"]         = path.durationMs;
            Aura::GraphPathPreferenceToJson(path, data);

            json steps = json::array();
            for (const auto& s : path.steps) steps.push_back(Aura::GraphPathStepToJson(s));
            data["steps"] = steps;
            return Renge::MakeResponse(id, data).dump();
        }

        // === find_property_xrefs: which UFunctions reference a given FProperty ===
        // Static Kismet-bytecode scan (Blueprint/script functions only; native
        // functions have empty Script and are invisible — UI must surface this).
        if (cmd == Renge::CMD_FIND_PROPERTY_XREFS) {
            std::string addrStr = request.value("prop_addr", "");
            if (addrStr.empty()) return Renge::MakeError(id, "Missing prop_addr").dump();
            uintptr_t propAddr = Renge::StrToAddr(addrStr);
            bool    gameOnly   = request.value("game_only", true);
            int32_t maxResults = IntOf(request, "max_results", 200);

            auto res = Aura::FindPropertyXrefs(propAddr, gameOnly, maxResults);

            json data;
            data["query_addr"] = addrStr;

            json scanInfo;
            scanInfo["functions_scanned"]     = res.stats.functionsScanned;
            scanInfo["functions_with_script"] = res.stats.functionsWithScript;
            scanInfo["objects_total"]         = res.stats.objectsTotal;
            scanInfo["duration_ms"]           = res.stats.durationMs;
            scanInfo["deadline_hit"]          = res.stats.deadlineHit;
            // [W3-XREF-CAP] The cap, as its OWN field -- the begin_group_scan shape (deadline_hit /
            // per_slot_cap_hit / per_slot_cap stay distinct): a capped page is a prefix, not a timeout.
            scanInfo["cap_hit"]               = res.stats.capHit;
            scanInfo["cap"]                   = res.stats.cap;
            data["scan"] = scanInfo;

            json arr = json::array();
            for (const auto& x : res.xrefs) {
                json xj;
                xj["func_addr"]        = Renge::AddrToStr(x.funcAddr);
                xj["func_name"]        = x.funcName;
                xj["func_full"]        = x.funcFullName;
                xj["owner_class"]      = x.ownerClassName;
                xj["owner_class_addr"] = Renge::AddrToStr(x.ownerClassAddr);
                xj["occurrences"]      = x.occurrences;
                xj["write_count"]      = x.writeCount;
                xj["kind"]             = x.kind;
                if (!x.eventName.empty())
                    xj["event"]        = x.eventName;
                arr.push_back(xj);
            }
            data["xrefs"] = arr;
            return Renge::MakeResponse(id, data).dump();
        }

        // === find_functions_by_class: which UFunctions take a class as a param ===
        // Reflection scan over each UFunction's param chain — catches NATIVE
        // functions too (params are reflected even when Script is empty), unlike
        // find_property_xrefs. Same response shape so the UI reuses one parser.
        if (cmd == Renge::CMD_FIND_FUNCTIONS_BY_CLASS) {
            std::string addrStr = request.value("class_addr", "");
            if (addrStr.empty()) return Renge::MakeError(id, "Missing class_addr").dump();
            uintptr_t classAddr = Renge::StrToAddr(addrStr);
            bool    gameOnly   = request.value("game_only", true);
            int32_t maxResults = IntOf(request, "max_results", 200);

            auto res = Aura::FindFunctionsByClassParam(classAddr, gameOnly, maxResults);

            json data;
            data["query_addr"] = addrStr;

            json scanInfo;
            scanInfo["functions_scanned"]     = res.stats.functionsScanned;
            scanInfo["functions_with_script"] = res.stats.functionsWithScript;  // reused: matched
            scanInfo["objects_total"]         = res.stats.objectsTotal;
            scanInfo["duration_ms"]           = res.stats.durationMs;
            scanInfo["deadline_hit"]          = res.stats.deadlineHit;
            // [W3-XREF-CAP] The cap, as its OWN field -- the begin_group_scan shape (deadline_hit /
            // per_slot_cap_hit / per_slot_cap stay distinct): a capped page is a prefix, not a timeout.
            scanInfo["cap_hit"]               = res.stats.capHit;
            scanInfo["cap"]                   = res.stats.cap;
            data["scan"] = scanInfo;

            json arr = json::array();
            for (const auto& x : res.xrefs) {
                json xj;
                xj["func_addr"]        = Renge::AddrToStr(x.funcAddr);
                xj["func_name"]        = x.funcName;
                xj["func_full"]        = x.funcFullName;
                xj["owner_class"]      = x.ownerClassName;
                xj["owner_class_addr"] = Renge::AddrToStr(x.ownerClassAddr);
                xj["occurrences"]      = x.occurrences;
                xj["write_count"]      = x.writeCount;
                xj["kind"]             = x.kind;   // "param" / "return"
                arr.push_back(xj);
            }
            data["xrefs"] = arr;
            return Renge::MakeResponse(id, data).dump();
        }

        // === get_function_code_addr: UFunction->Func (native code entry point) ===
        // The .text address CE's disassembler jumps to for a native function; "" for one
        // not known to be native (a script / Blueprint function's Func is the shared
        // interpreter, not its own code) or whose Func cannot be read (Aura::GetFunctionCodeAddr).
        if (cmd == Renge::CMD_GET_FUNCTION_CODE_ADDR) {
            std::string addrStr = request.value("func_addr", "");
            if (addrStr.empty()) return Renge::MakeError(id, "Missing func_addr").dump();
            uintptr_t funcAddr = Renge::StrToAddr(addrStr);
            uintptr_t code = Aura::GetFunctionCodeAddr(funcAddr);
            json data;
            data["func_addr"] = addrStr;
            data["code_addr"] = code ? Renge::AddrToStr(code) : "";
            return Renge::MakeResponse(id, data).dump();
        }

        // === walk_function_props: reverse edge — properties a UFunction reads/writes ===
        if (cmd == Renge::CMD_WALK_FUNCTION_PROPS) {
            std::string addrStr = request.value("func_addr", "");
            if (addrStr.empty()) return Renge::MakeError(id, "Missing func_addr").dump();
            uintptr_t funcAddr = Renge::StrToAddr(addrStr);

            auto res = Aura::WalkFunctionPropertyRefs(funcAddr);

            json data;
            data["query_addr"]   = addrStr;
            data["script_bytes"] = res.scriptBytes;
            // "bytecode" (exact) / "disasm" (native x64, heuristic) / "none" / the two refusals
            // "blueprint_no_script" and "bytecode_unreadable" -- Aura.h's FunctionPropRefResult says what each means.
            data["method"]       = res.method;
            data["unmapped"]     = res.unmappedAccesses;
            // Path 2 only: the disassembler hit its instruction budget, so `props`
            // is a prefix rather than the whole story.
            data["budget_hit"]   = res.budgetHit;
            json arr = json::array();
            for (const auto& r : res.refs) {
                json rj;
                rj["prop_addr"]   = Renge::AddrToStr(r.propAddr);
                rj["name"]        = r.name;
                rj["type"]        = r.type;
                rj["occurrences"] = r.occurrences;
                rj["write_count"] = r.writeCount;
                rj["scope"]       = r.scope;
                rj["offset"]      = r.offset;       // class-member offset (disasm; -1 = n/a)
                rj["confidence"]  = r.confidence;   // "high"/"low" (disasm); "" (bytecode)
                // [DENKEN-WRITE-SITES] disasm: the instructions that write this field, each once -- a native write site
                // with no debugger. Absent for a read and for bytecode; an older DLL sends none.
                if (!r.writeSites.empty()) {
                    json sites = json::array();
                    for (uintptr_t site : r.writeSites) sites.push_back(Renge::AddrToStr(site));
                    rj["write_sites"] = sites;
                    // The first this-many write through a proven `this`; the rest through another base.
                    rj["write_sites_via_this"] = r.writeSitesViaThis;
                    if (r.writeSitesTruncated) rj["write_sites_truncated"] = true;
                }
                // Bools packed into one byte share its offset: an access there may be to any of them.
                if (r.sharedOffset > 1) rj["shared_offset"] = r.sharedOffset;
                arr.push_back(rj);
            }
            data["props"] = arr;
            return Renge::MakeResponse(id, data).dump();
        }

        // === get_ce_pointer_info: CE pointer chain info for a GObjects instance ===
        if (cmd == Renge::CMD_GET_CE_PTR_INFO) {
            std::string addrStr = request.value("addr", "");
            if (addrStr.empty()) return Renge::MakeError(id, "Missing addr").dump();

            uintptr_t addr = Renge::StrToAddr(addrStr);
            int fieldOffset = IntOf(request, "field_offset", 0);

            extern uintptr_t g_cachedGObjects;
            uintptr_t moduleBase = Macht::GetModuleBase(nullptr);

            // Compute GObjects RVA
            uintptr_t gobjectsRVA = g_cachedGObjects - moduleBase;

            // Find the InternalIndex of this object by scanning
            int32_t internalIndex = Ubel::GetIndex(addr);
            if (internalIndex < 0) {
                return Renge::MakeError(id, "Cannot read InternalIndex").dump();
            }
            // The pointer goes through the array's slot, so it reaches whatever that slot holds.
            if (!IsLiveObject(addr))
                return Renge::MakeError(id, "Not an object in the object array: a pointer through its index would reach another").dump();

            int32_t chunkIndex  = internalIndex / Grimoire::OBJECTS_PER_CHUNK;
            int32_t withinChunk = internalIndex % Grimoire::OBJECTS_PER_CHUNK;

            // Get module name
            wchar_t moduleNameW[MAX_PATH] = {};
            GetModuleFileNameW(reinterpret_cast<HMODULE>(moduleBase), moduleNameW, MAX_PATH);
            // Extract just the filename
            std::wstring modulePath(moduleNameW);
            auto lastSlash = modulePath.find_last_of(L"\\/");
            std::wstring moduleFileName = (lastSlash != std::wstring::npos)
                ? modulePath.substr(lastSlash + 1) : modulePath;
            // Remove .exe extension for CE format
            auto dotPos = moduleFileName.find_last_of(L'.');
            std::wstring moduleNameNoExt = (dotPos != std::wstring::npos)
                ? moduleFileName.substr(0, dotPos) : moduleFileName;

            // [PATH-MODULE-NAME-UTF8] The real name, as UTF-8 (an older DLL sends '?' per non-ASCII character).
            std::string moduleName = Utf8Helpers::EncodeUtf16(moduleNameNoExt.c_str(), moduleNameNoExt.size());

            json data;
            data["module"]         = moduleName;
            data["module_base"]    = Renge::AddrToStr(moduleBase);
            data["gobjects_rva"]   = Renge::AddrToStr(gobjectsRVA);
            data["internal_index"] = internalIndex;
            data["chunk_index"]    = chunkIndex;
            data["within_chunk"]   = withinChunk;
            data["field_offset"]   = fieldOffset;

            if (Aura::IsPacked()) {
                // UE5.7+ PACKED FUObjectItem: the UObject* is bit-packed across two item
                // fields and reconstructed via shift/mask — a native CE pointer chain
                // CANNOT express that. Degrade to the ABSOLUTE object address (valid for
                // this session only; won't survive a restart / ASLR rebase). *** UNVERIFIED ***
                data["packed_layout"] = true;
                data["warning"] =
                    "UE5.7+ packed FUObjectItem layout (UNVERIFIED): the GObjects-relative CE "
                    "pointer chain cannot reconstruct the bit-packed object pointer. Falling back "
                    "to the ABSOLUTE object address — it will NOT survive a game restart or ASLR "
                    "rebase, so re-resolve after each launch.";
                json offsets = json::array();
                offsets.push_back(fieldOffset);     // single hop: absolute object addr + field
                data["ce_offsets"] = offsets;
                data["ce_base"]    = Renge::AddrToStr(addr);  // absolute object address
                return Renge::MakeResponse(id, data).dump();
            }

            if (Aura::IsFlat()) {
                // FLAT (non-chunked) FFixedUObjectArray (OctoPath / FF7R Intergrade /
                // Extinction / NEKOPALIVE): Objects* points directly at a single
                // FUObjectItem[] with NO chunk pointer table. The chunked chain below would
                // read an item's UObject* as a chunk pointer and hand CE a
                // GARBAGE address the user can write to. Degrade to the
                // ABSOLUTE object address — valid for this session only — exactly as the
                // packed branch above does. A restart-surviving flat chain (the Objects field as
                // base, Aura::GetObjectsOffset, then one item hop) still needs live verification
                // on a flat title; tracked in the register.
                data["flat_layout"]   = true;
                data["packed_layout"] = false;
                data["warning"] =
                    "Flat (non-chunked) FFixedUObjectArray: the GObjects-relative chunked CE "
                    "pointer chain does not apply (there is no chunk table). Falling back to the "
                    "ABSOLUTE object address — it will NOT survive a game restart or ASLR rebase, "
                    "so re-resolve after each launch.";
                json offsets = json::array();
                offsets.push_back(fieldOffset);     // single hop: absolute object addr + field
                data["ce_offsets"] = offsets;
                data["ce_base"]    = Renge::AddrToStr(addr);  // absolute object address
                return Renge::MakeResponse(id, data).dump();
            }

            // The DIRECT layouts (classic / UE5.7+ unpacked). The base is the latched row's Objects field, not the
            // published address: CE reads [base] before its first offset. [CEPTR-OBJECTS-2026-11-19]
            data["packed_layout"] = false;
            const int objectsOffset = Aura::GetObjectsOffset();
            data["objects_offset"] = objectsOffset;
            const Aura::CeChunkedChain chain = Aura::BuildCeChunkedChain(
                g_cachedGObjects, objectsOffset, internalIndex, Aura::GetItemSize(), Aura::GetItemObjOffset(),
                fieldOffset);
            json offsets = json::array();
            for (int hop : chain.offsets) offsets.push_back(hop);
            data["ce_offsets"] = offsets;

            // CE base address string: "Module.exe"+RVA, in CE's OWN name for the module (Methode::CeModuleNameUtf8:
            // what ANSI Module32First gives, 0x5C cut included). A std::string: the char[128] it replaces cut a long
            // name's quote and RVA silently. [PATH-MODULE-NAME-UTF8]
            data["ce_base"] = Renge::CeModuleRelative(Methode::CeModuleNameUtf8(moduleFileName.c_str(),
                                                                                moduleFileName.size(), CP_ACP),
                                                      static_cast<uint64_t>(chain.base - moduleBase));

            return Renge::MakeResponse(id, data).dump();
        }

        // === get_offsets: Return all detected FField/FProperty/UStruct offsets ===
        // === set_packed_consts: runtime calibration / force-enable for the UE5.7+
        //     *** UNVERIFIED *** packed FUObjectItem reconstruction (no rebuild needed).
        //     Tweak align_bits / ptr_mask_bits (and optional serial_off) until the echoed
        //     reconstructed samples resolve real UObject names; force:true dry-runs packed
        //     mode against a game even when normal detection chose a direct layout. ===
        if (cmd == Renge::CMD_SET_PACKED_CONSTS) {
            int  alignBits = IntOf(request, "align_bits", 0);   // <=0 => leave unchanged
            int  serialOff = IntOf(request, "serial_off", -1);  // <0  => leave unchanged
            bool force     = request.value("force", false);

            // ptr_mask_bits may arrive as a hex string ("0x3FFF") or a number; 0 => unchanged.
            uint64_t ptrMask = 0;
            if (request.contains("ptr_mask_bits")) {
                const auto& v = request["ptr_mask_bits"];
                // STRICT: 0 means "leave unchanged" here, so a typo'd mask read as 0 would
                // be silently discarded while the command still answered ok — telling the
                // caller the constant was set when it was not. Refuse instead.
                if (v.is_string()) {
                    const std::string ms = v.get<std::string>();
                    uintptr_t parsed = 0;
                    if (!Renge::TryStrToAddr(ms, parsed)) {
                        return Renge::MakeError(id,
                            "Invalid ptr_mask_bits (need hex, optional 0x prefix): " + ms).dump();
                    }
                    ptrMask = parsed;
                }
                else if (v.is_number_unsigned()) ptrMask = v.get<uint64_t>();
                else if (v.is_number_integer())  ptrMask = static_cast<uint64_t>(v.get<int64_t>());
            }

            Aura::SetPackedConsts(alignBits, ptrMask, force, serialOff);

            json data;
            data["item_packed"]      = Aura::IsPacked();
            data["item_obj_offset"]  = Aura::GetItemObjOffset();
            data["item_size"]        = Aura::GetItemSize();
            data["item_layout_mode"] = Aura::IsPacked() ? "packed57"
                                       : (Aura::GetItemObjOffset() != 0 ? "unpacked57" : "classic");
            // [W4-STRIDE-TENTATIVE] The stride VERDICT, orthogonal to the layout mode above.
            data["item_detect"]           = Aura::GetItemDetect();
            data["item_detect_validated"] = Aura::GetItemDetectValidated();
            data["item_detect_probes"]    = Aura::GetItemDetectProbes();
            // Echo reconstructed samples so the operator can eyeball-calibrate live.
            json samples = json::array();
            int n = Aura::GetCount();
            for (int i = 0; i < 8 && i < n; ++i) {
                uintptr_t obj = Aura::GetByIndex(i);
                json s;
                s["index"] = i;
                s["addr"]  = Renge::AddrToStr(obj);
                s["name"]  = obj ? Ubel::GetName(obj) : "";
                samples.push_back(s);
            }
            data["samples"] = samples;
            return Renge::MakeResponse(id, data).dump();
        }

        if (cmd == Renge::CMD_GET_OFFSETS) {
            json data;
            data["build_info"]         = BuildStamp::VersionString();
            data["validated"]          = DynOff::bOffsetsValidated.load(std::memory_order_acquire);
            data["probe_ran"]          = DynOff::bOffsetsProbeRan.load(std::memory_order_acquire);
            data["fallback_reason"]    = DynOff::g_offsetsFallbackReason;
            data["ffieldclass_name"]   = DynOff::FFIELDCLASS_NAME;
            data["case_preserving"]    = DynOff::bCasePreservingName;
            // The width every FName-sized stride uses (a measured 4 / 8 / 12, else 8 or 12 from case_preserving):
            // a rig that re-derives a delegate size from case_preserving alone misses the measured 4.
            data["fname_size"]         = DynOff::SizeofFName();
            data["use_fproperty"]      = DynOff::bUseFProperty;
            data["uobject_outer"]      = DynOff::UOBJECT_OUTER;
            data["ustruct_super"]      = DynOff::USTRUCT_SUPER;
            data["ustruct_children"]   = DynOff::USTRUCT_CHILDREN;
            data["ustruct_childprops"] = DynOff::USTRUCT_CHILDPROPS;
            data["ustruct_propssize"]  = DynOff::USTRUCT_PROPSSIZE;
            data["ustruct_script"]     = DynOff::USTRUCT_SCRIPT;
            // FUObjectItem layout self-description (mirrors get_pointers; see FillPointerSnapshot).
            data["item_packed"]        = Aura::IsPacked();
            data["item_obj_offset"]    = Aura::GetItemObjOffset();
            data["item_size"]          = Aura::GetItemSize();
            data["item_layout_mode"]   = Aura::IsPacked() ? "packed57"
                                         : (Aura::GetItemObjOffset() != 0 ? "unpacked57" : "classic");
            // [W4-STRIDE-TENTATIVE] The stride VERDICT, orthogonal to the layout mode above.
            data["item_detect"]           = Aura::GetItemDetect();
            data["item_detect_validated"] = Aura::GetItemDetectValidated();
            data["item_detect_probes"]    = Aura::GetItemDetectProbes();
            if (DynOff::bUseFProperty) {
                data["ffield_class"]       = DynOff::FFIELD_CLASS;
                data["ffield_next"]        = DynOff::FFIELD_NEXT;
                data["ffield_name"]        = DynOff::FFIELD_NAME;
                data["fproperty_elemsize"] = DynOff::FPROPERTY_ELEMSIZE;
                data["fproperty_flags"]    = DynOff::FPROPERTY_FLAGS;
                data["fproperty_offset"]   = DynOff::FPROPERTY_OFFSET;
            } else {
                data["ufield_next"]        = DynOff::UFIELD_NEXT;
                data["uproperty_elemsize"] = DynOff::UPROPERTY_ELEMSIZE;
                data["uproperty_flags"]    = DynOff::UPROPERTY_FLAGS;
                data["uproperty_offset"]   = DynOff::UPROPERTY_OFFSET;
            }
            return Renge::MakeResponse(id, data).dump();
        }

        if (cmd == Renge::CMD_WATCH) {
            std::string addrStr = request.value("addr", "");
            int size = IntOf(request, "size", 4);
            int interval = IntOf(request, "interval_ms", 500);
            if (addrStr.empty()) return Renge::MakeError(id, "Missing addr").dump();
            if (size <= 0 || size > 65536) return Renge::MakeError(id, "Invalid size (1-65536)").dump();
            if (interval < Grimoire::PIPE_WATCH_INTERVAL_MIN_MS) interval = Grimoire::PIPE_WATCH_INTERVAL_MIN_MS;

            uintptr_t addr = 0;
            if (!Renge::TryStrToAddr(addrStr, addr)) return Renge::MakeError(id, "Invalid addr: " + addrStr).dump();
            // A watch sends only what it read: on memory nobody can read it would say nothing, for good. Memory that
            // goes later keeps its watch, which sends again when it is back.
            std::vector<uint8_t> first(static_cast<size_t>(size));
            if (!Macht::ReadBytesSafe(addr, first.data(), first.size()))
                return Renge::MakeError(id, "the memory at " + Renge::AddrToStr(addr) + " cannot be read").dump();
            const std::string refused = StartWatch(conn, addr, size, interval);
            if (!refused.empty()) return Renge::MakeError(id, refused).dump();
            json data;
            data["interval_ms"] = interval;   // additive: the interval in force, after the floor
            return Renge::MakeResponse(id, data).dump();
        }

        if (cmd == Renge::CMD_UNWATCH) {
            std::string addrStr = request.value("addr", "");
            if (addrStr.empty()) return Renge::MakeError(id, "Missing addr").dump();

            uintptr_t addr = 0;
            if (!Renge::TryStrToAddr(addrStr, addr)) return Renge::MakeError(id, "Invalid addr: " + addrStr).dump();
            json data;
            data["stopped"] = StopWatch(conn->seq, addr);   // additive: false when this connection watched nothing there
            return Renge::MakeResponse(id, data).dump();
        }

        // === Extra Scan: user-triggered aggressive pointer recovery ===

        if (cmd == Renge::CMD_RESCAN) {
            extern uintptr_t g_cachedGObjects;
            extern uintptr_t g_cachedGNames;
            extern uintptr_t g_cachedGWorld;
            extern bool      g_cachedVersionTooOld;

            // The engine was REFUSED, not scanned — Genau's too-old gate returned before any
            // pattern ran (see Genau::FindAll's gate). Extra Scan probes .data against the same
            // UE4/UE5 FUObjectArray presets and the same hardcoded OFF_UOBJECT_CLASS class
            // chain, so on a pre-4.11 / pre-UE4 binary it is a guaranteed no-op that would burn
            // 5-20 s and, worse, contradict the panel text telling the user it cannot help.
            // Refuse it here so the pipe is honest even if a client ignores the disabled button.
            if (g_cachedVersionTooOld) {
                return Renge::MakeError(id, "Unsupported engine — the scan was skipped by design; "
                                            "Extra Scan cannot find UE4/UE5 structures that do "
                                            "not exist in this binary").dump();
            }

            // What to look for is decided from the published pointers, which a scan still running has not finished
            // publishing. [PIPE-PER-PROCESS-2026-11-06]
            // [RESCAN-DECOY-REINIT] ...and from Aura's count, which an apply_rescan moves candidate by candidate: decided
            // and started under the init lock the apply's fence holds, so a decision never reads a candidate's count.
            extern std::atomic<bool> g_initInProgress;
            if (m_scan.job.Running() || g_initInProgress.load(std::memory_order_acquire)) {
                return Renge::MakeError(id, "A scan is still running -- wait for it to finish").dump();
            }
            struct InitHoldScope {
                bool held = FrierenInit::TryHoldInit();
                ~InitHoldScope() { if (held) FrierenInit::ReleaseInitHold(); }
            } initHold;
            if (!initHold.held) {
                return Renge::MakeError(id, "The engine state is being settled by another command -- try again").dump();
            }

            const Genau::RescanPlan plan = Genau::PlanRescan(g_cachedGObjects, g_cachedGNames, g_cachedGWorld, Aura::GetCount());

            if (!plan.seekGObjects && !plan.seekGWorld) {
                json data;
                data["scanning_gobjects"] = false;
                data["scanning_gworld"]   = false;
                data["message"] = "All scannable pointers already found";
                return Renge::MakeResponse(id, data).dump();
            }

            using Start = Routine::SingleFlightJob::Start;
            const Start started = m_rescan.job.TryStart(m_running,
                [&] {   // only the client that starts the job resets it
                    std::lock_guard<std::mutex> lock(m_rescan.statusMutex);
                    m_rescan.result     = RescanResult{};
                    m_rescan.statusText = "Starting...";
                    m_rescan.phase.store(0);
                },
                [this, plan] {
                    // Phase 3 on every way out, a throw included, so rescan_status reports the run as over.
                    struct Done { std::atomic<int>& phase; ~Done() { phase.store(3); } } done{m_rescan.phase};
                    try {
                        RunRescanBody(plan.seekGObjects, plan.seekGWorld, plan.replace, plan.avoid, plan.maxCandidates);
                    } catch (...) {
                        std::lock_guard<std::mutex> lock(m_rescan.statusMutex);
                        m_rescan.statusText = "Failed";
                        throw;
                    }
                    return true;
                });
            if (started == Start::Stopping) return Renge::MakeError(id, "the pipe server is stopping").dump();

            json data;
            data["started"] = (started == Start::Started);
            // As trigger_scan: a rescan another client started is in progress, not a failure. Its targets are this
            // asker's own: both read the same published pointers, which nothing changes while a rescan runs (apply
            // refuses, and so does this command during an init). Flags the starter stored would be read before its
            // reset wrote them.
            if (started == Start::AlreadyRunning) data["in_progress"] = true;
            data["scanning_gobjects"] = plan.seekGObjects;
            data["scanning_gworld"]   = plan.seekGWorld;
            data["replacing"]         = plan.replace;   // additive: the GObjects sought replaces one that reads no objects
            return Renge::MakeResponse(id, data).dump();
        }

        if (cmd == Renge::CMD_RESCAN_STATUS) {
            json data;
            bool running;
            int phase;
            RescanResult found;
            {
                // One snapshot. A start claims `running` and then resets under this lock, so here the flag and the
                // result belong to the same run: read apart, a start between them would answer "finished, nothing found".
                std::lock_guard<std::mutex> lock(m_rescan.statusMutex);
                running = m_rescan.job.Running();
                phase   = m_rescan.phase.load();
                data["status_text"] = m_rescan.statusText;
                found   = m_rescan.result;
            }
            data["running"] = running;
            data["phase"]   = phase;
            // Include results if scan is complete
            if (!running && phase == 3) {
                data["found_gobjects"]   = (found.gobjects != 0);
                data["found_gworld"]     = (found.gworld != 0);
                data["gobjects_addr"]    = Renge::AddrToStr(found.gobjects);
                data["gworld_addr"]      = Renge::AddrToStr(found.gworld);
                data["gobjects_method"]  = found.gobjectsMethod;
                data["gworld_method"]    = found.gworldMethod;
                data["cancelled"]        = found.cancelled;   // additive: cut short by Stop or a failure, so "not found" is unknown
                // [RESCAN-DECOY-REINIT] additive: how many GObjects candidates apply_rescan will choose among (one for a
                // fill); `gobjects_addr` is the first, which a replace need not keep.
                data["gobjects_candidates"] = found.gobjectsCandidates.size();
                data["replacing"]        = found.replace;
            }
            return Renge::MakeResponse(id, data).dump();
        }

        if (cmd == Renge::CMD_APPLY_RESCAN) {
            if (m_rescan.job.Running()) {
                return Renge::MakeError(id, "Rescan still running").dump();
            }

            extern uintptr_t   g_cachedGObjects;
            extern uintptr_t   g_cachedGNames;
            extern uintptr_t   g_cachedGWorld;
            extern uint32_t    g_cachedUEVersion;
            extern const char* g_cachedGObjectsMethod;
            extern const char* g_cachedGWorldMethod;
            extern bool        g_cachedVersionTooOld;
            extern char        g_cachedPeHash[17];

            // Belt-and-braces twin of the CMD_RESCAN refusal. This matters independently: apply
            // re-enters Aura::Init and Genau::ValidateAndFixOffsets(g_cachedUEVersion) OUTSIDE
            // FindAll, so the gate's early return does not fence a refused version out of the
            // version-dependent code — with the UE3 sentinel that argument would be 300 and
            // select layout branches no supported game can reach.
            if (g_cachedVersionTooOld) {
                return Renge::MakeError(id, "Unsupported engine — nothing to apply; the scan was "
                                            "skipped by design").dump();
            }

            // [RESCAN-DECOY-REINIT] Begun, the apply finishes: a client that drops mid-apply must not leave a published
            // pointer over offsets its walks cut short. Shutdown still aborts.
            const Tot::CancelContextScope immune{Tot::CancelContext{nullptr, true}};

            bool applied = false;
            Genau::RescanApply kind = Genau::RescanApply::NotSought;
            Genau::ReplaceResult replaced;
            {
                // [R7-C-05] The init fence for the whole apply: GObjects is published below and Aura::Init /
                // ValidateAndFixOffsets follow, and until they finish the mailbox must not take its fast path.
                struct ApplyFence {
                    ApplyFence()  { FrierenInit::BeginApply(); }
                    ~ApplyFence() { FrierenInit::EndApply(); }
                } applyFence;

                // [RESCAN-DECOY-REINIT] Again under the fence, and before the result is read: a rescan started on another
                // connection before the fence would still be writing it. None can start while the fence holds the init
                // lock, so a job that is not running now has written its last field.
                if (m_rescan.job.Running()) {
                    return Renge::MakeError(id, "Rescan still running").dump();
                }
                // One copy, read under the lock the job writes them under. A new run's reset clears the job's fields, so
                // reading each one twice from there could see a pointer and then publish 0 -- and call Aura::Init(0).
                // [PIPE-PER-PROCESS-2026-11-06]
                const RescanResult found = m_rescan.Results();
                kind = Genau::PlanRescanApply(g_cachedGObjects, Aura::GetCount(), g_cachedGNames, found.replace,
                                              found.gobjectsAvoid, found.gobjectsCandidates.size(), found.cancelled,
                                              found.consumed);

                if (kind == Genau::RescanApply::Fill) {
                    g_cachedGObjects = found.gobjects;
                    g_cachedGObjectsMethod = found.gobjectsMethod;
                    Aura::Init(g_cachedGObjects);
                    // [RESCAN-DECOY-REINIT] With GObjects 0 the session read an empty pool, so a Path-2 use latched
                    // UFunction::Func "not found" for the process; the new pool is sampled on next use.
                    Aura::ResetUFunctionFuncDetection();
                    Sein::Info("PIPE:cmd", "apply_rescan: Applied GObjects=0x%llX (%s)",
                             (unsigned long long)g_cachedGObjects, g_cachedGObjectsMethod);
                    applied = true;
                }

                // [RESCAN-DECOY-REINIT] The published GObjects reads no objects: choose among the job's candidates and
                // re-run what its session derived from the empty pool -- the offsets probe, the GEngine second pass and
                // the ladder, in UE5_Init's order (Genau::ReplaceGObjectsAndReprobe). Consumed whatever the outcome: the
                // same candidates would give a second apply the same answer.
                if (kind == Genau::RescanApply::Replace) {
                    m_rescan.MarkConsumed();
                    replaced = FrierenInit::ReplaceDecoyGObjects(g_cachedGObjects, found.gobjectsCandidates);
                    if (replaced.outcome == Genau::ReplaceOutcome::Replaced
                        || replaced.outcome == Genau::ReplaceOutcome::ReinitInPlace) {
                        Sein::Info("PIPE:cmd", "apply_rescan: %s GObjects=0x%llX (%s), Objects=%d",
                                   replaced.outcome == Genau::ReplaceOutcome::Replaced ? "Replaced" : "Re-initialised",
                                   (unsigned long long)g_cachedGObjects, g_cachedGObjectsMethod, Aura::GetCount());
                        applied = true;
                    } else {
                        Sein::Warn("PIPE:cmd", "apply_rescan: GObjects=0x%llX stays -- %s", (unsigned long long)g_cachedGObjects,
                                   Genau::ReplaceOutcomeName(replaced.outcome));
                    }
                }

                if (found.gworld && g_cachedGWorld == 0) {
                    g_cachedGWorld = found.gworld;
                    g_cachedGWorldMethod = found.gworldMethod;
                    Sein::Info("PIPE:cmd", "apply_rescan: Applied GWorld=0x%llX (%s)",
                             (unsigned long long)g_cachedGWorld, g_cachedGWorldMethod);
                    applied = true;
                }

                // Run full offset detection — but ONLY if it never ran.
                //
                // ValidateAndFixOffsets writes unmeasured version defaults into the LIVE DynOff
                // globals before probing and corrects them at the end, with no staging and no
                // reader fence. On this path that window is open while the UI is connected and
                // the bulk lane is serving, so a re-run republishes defaults over already-probed
                // values — a short window, but free to avoid.
                //
                // ⚠ The predicate is `!bOffsetsProbeRan`, NOT `applied`. `applied` says something was
                // published, not that init never probed: a GWorld-only fill sets it over offsets init
                // already probed, and a pointer that was filled once is not probed twice
                // (docs/working-lessons.md §4.3f). `!bOffsetsProbeRan` says
                // exactly "init never probed", because UE5_Init skips detection when GObjects was
                // 0, and EVERY exit from ValidateAndFixOffsets stores the flag true
                // (Genau.cpp: two early returns each preceded by a store, plus the success tail).
                // ⚠ If a future edit adds an exit without that store, this gate silently inverts.
                // [RESCAN-DECOY-REINIT] A replace re-ran the probe, the ladder and the GEngine pass in its own order.
                if (kind != Genau::RescanApply::Replace && g_cachedGObjects && g_cachedGNames
                    && !DynOff::bOffsetsProbeRan.load(std::memory_order_acquire)) {
                    if (!Genau::ValidateAndFixOffsets(g_cachedUEVersion)) {
                        Sein::Warn("PIPE:cmd", "apply_rescan: ValidateAndFixOffsets returned false");
                    }
                    // [RESCAN-DECOY-REINIT] An enum read over the empty pool latched UEnum names FAILED; the probe has
                    // just measured the FName width the search reads, and the ladder below asks it.
                    Genau::ResetUEnumNamesDetection();
                    // [VER-MARKERS-PAST-504] Init climbs its version ladder right after this probe and skipped both, so the
                    // first probe climbs it here -- else a stripped UE5 title revived by a rescan keeps its raw label (a
                    // 4.27 publisher fallback, say) for the session. Applied as UE5_Init applies it.
                    extern bool g_cachedIsUserOverride;
                    extern bool g_cachedIsLowConfidence;
                    const DynOff::StructuralVersion climbed = FrierenInit::CorrectVersionStructurally(
                        g_cachedUEVersion, g_cachedIsUserOverride, "apply_rescan");
                    g_cachedUEVersion = climbed.version;
                    if (climbed.loweredToUE4)
                        g_cachedIsLowConfidence = true;
                }

                // GEngine's second pass is HOISTED out of the block above: it must still run
                // when the offsets were already probed at init, which is exactly the GWorld-only
                // recovery case the gate skips. Nested, it would leave GEngine reporting "AOB not
                // found" forever on that path (see the comment below).
                if (kind != Genau::RescanApply::Replace && g_cachedGObjects && g_cachedGNames) {
                    // Same second pass UE5_Init does: &GEngine can only be VALIDATED once the
                    // offsets exist, so a recovery rescan that revives GObjects/GNames has to
                    // retry it too — otherwise this path keeps reporting "AOB not found" for
                    // GEngine forever even though the offsets it was waiting on just arrived.
                    extern uintptr_t   g_cachedGEngine;
                    extern const char* g_cachedGEngineMethod;
                    extern const char* g_cachedGEnginePatternId;
                    extern uintptr_t   g_cachedGEngineScanAddr;
                    extern const char* g_cachedGEngineAob;
                    extern int         g_cachedGEngineAobPos;
                    extern int         g_cachedGEngineAobLen;
                    extern const char* g_cachedGEngineExport;
                    if (g_cachedGEngine == 0) {
                        Genau::EnginePointers eng;   // scratch — carries the AOB metadata triple
                        if (Genau::ResolveGEngineDeferred(eng)) {
                            g_cachedGEngine          = eng.GEngine;
                            g_cachedGEngineMethod    = eng.gengineMethod;
                            g_cachedGEnginePatternId = eng.genginePatternId;
                            g_cachedGEngineScanAddr  = eng.gengineScanAddr;
                            g_cachedGEngineAob       = eng.gengineAob;
                            g_cachedGEngineAobPos    = eng.gengineAobPos;
                            g_cachedGEngineAobLen    = eng.gengineAobLen;
                            g_cachedGEngineExport    = eng.gengineExport;
                            Sein::Info("PIPE:cmd", "apply_rescan: Applied GEngine=0x%llX (%s)",
                                       (unsigned long long)g_cachedGEngine, g_cachedGEngineMethod);
                            applied = true;
                        }
                    }
                }
            }   // the init fence ends here

            // [RESCAN-DECOY-REINIT] The GWorld check UE5_Init skipped over a pool that read no objects -- a replaced one,
            // or a GObjects of 0 a fill has just made readable -- off the fence the CE mailbox waits on, since it walks
            // the whole pool; and after a replacement the hint cache stops handing the next launch the decoy's AOB.
            bool gworldRecovered = false;
            const bool sessionReplaced = kind == Genau::RescanApply::Replace
                && (replaced.outcome == Genau::ReplaceOutcome::Replaced
                    || replaced.outcome == Genau::ReplaceOutcome::ReinitInPlace);
            if (sessionReplaced || (kind == Genau::RescanApply::Fill && Aura::GetCount() > 0))
                gworldRecovered = FrierenInit::CheckAndRecoverGWorld("apply_rescan");
            if (kind == Genau::RescanApply::Replace && replaced.outcome == Genau::ReplaceOutcome::Replaced)
                Flamme::UpdateGObjectsMethod(g_cachedPeHash, "data_heuristic");

            json data;
            data["applied"]      = applied;
            data["gobjects"]     = Renge::AddrToStr(g_cachedGObjects);
            data["gnames"]       = Renge::AddrToStr(g_cachedGNames);
            data["gworld"]       = Renge::AddrToStr(g_cachedGWorld);
            data["object_count"] = Aura::GetCount();
            // [RESCAN-DECOY-REINIT] additive: what happened to GObjects, by Genau::RescanApplyName / ReplaceOutcomeName.
            data["gobjects_outcome"] = kind == Genau::RescanApply::Replace ? Genau::ReplaceOutcomeName(replaced.outcome)
                                                                           : Genau::RescanApplyName(kind);
            data["gobjects_method"]  = g_cachedGObjectsMethod ? g_cachedGObjectsMethod : "";
            data["gworld_method"]    = g_cachedGWorldMethod ? g_cachedGWorldMethod : "";
            if (kind == Genau::RescanApply::Replace)
                data["gobjects_candidates_scored"] = replaced.scored;
            data["gworld_recovered"] = gworldRecovered;
            return Renge::MakeResponse(id, data).dump();
        }

        // ── trigger_scan: UI-initiated deferred scan (proxy DLL mode) ────────
        // The proxy DLL starts the pipe server without scanning. The UI sends
        // this command when the user is ready (game loaded, world active).
        // Async: starts a background thread, returns immediately.
        // Also safe to call in CE/manual inject mode — UE5_Init is idempotent.
        if (cmd == Renge::CMD_TRIGGER_SCAN) {
            using Start = Routine::SingleFlightJob::Start;
            const Start started = m_scan.job.TryStart(m_running,
                [] {   // only the client that starts the job runs this
                    Sein::Info("PIPE:cmd", "trigger_scan: Starting async engine scan...");
                    // Re-scan = game state may have changed; drop stale cached names.
                    Ubel::ClearNameCache();
                },
                [this] { return RunScan(); });
            if (started == Start::Stopping) return Renge::MakeError(id, "the pipe server is stopping").dump();

            json data;
            data["started"] = (started == Start::Started);
            // [PIPE-PER-PROCESS-2026-11-06] A scan another client started
            // is a scan in progress, not a failure. Its result is the process's, and scan_status reports it to all.
            if (started == Start::AlreadyRunning) data["in_progress"] = true;
            return Renge::MakeResponse(id, data).dump();
        }

        // ── scan_status: Poll scan progress (pairs with trigger_scan) ────────
        if (cmd == Renge::CMD_SCAN_STATUS) {
            namespace SP = ScanProgress;
            json data;
            const Routine::SingleFlightJob::Snapshot job = m_scan.job.Status();   // one answer: see Status()
            // The phase AFTER the snapshot: UE5_Init stores phase 7 before the job ends, so once the snapshot says "not
            // running, completed" this reads 7 -- the UI's completion test reads it. Read first, a poll stalled between
            // the two would report a finished scan at phase 6.
            int phase = SP::phase.load(std::memory_order_acquire);
            const bool running = job.running;
            data["running"]     = running;
            data["phase"]       = phase;
            data["status_text"] = SP::GetStatusText();
            // [MCP-READY-DURING-APPLY] additive: an init or an apply_rescan is settling the pool outside a scan job --
            // what get_pointers counts then may be a candidate's, not the session's.
            data["applying"] = !running && g_initInProgress.load(std::memory_order_acquire);

            // When complete, include full pointer snapshot — same shape as
            // get_pointers. Single helper guarantees the two paths can't drift.
            // Completed is UE5_Init's own answer: a scan Stop cancelled is not "scanned".
            if (!running && job.completed) {
                data["scanned"] = true;
                FillPointerSnapshot(data);
            }

            return Renge::MakeResponse(id, data).dump();
        }

        // === walk_datatable_rows: Browse DataTable RowMap entries ===
        if (cmd == Renge::CMD_WALK_DATATABLE_ROWS) {
            std::string addrStr = request.value("addr", "");
            if (addrStr.empty()) return Renge::MakeError(id, "Missing addr").dump();

            uintptr_t addr = Renge::StrToAddr(addrStr);
            int32_t offset = IntOf(request, "offset", 0);
            int32_t limit  = IntOf(request, "limit", 64);

            auto result = Ubel::WalkDataTableRows(addr, offset, limit);

            if (!result.ok)
                return Renge::MakeError(id, result.error).dump();

            json data;
            data["row_count"]       = result.rowCount;
            data["row_map_offset"]  = result.rowMapOffset;
            data["row_struct_addr"] = Renge::AddrToStr(result.rowStructAddr);
            data["row_struct_name"] = result.rowStructName;
            data["fname_size"]      = result.fnameSize;
            data["stride"]          = result.stride;

            json rows = json::array();
            for (const auto& row : result.rows) {
                json rj;
                rj["sparse_index"] = row.sparseIndex;
                rj["row_name"]     = row.rowName;
                rj["data_addr"]    = Renge::AddrToStr(row.rowDataAddr);

                json rowFields = json::array();
                for (const auto& fv : row.fields) {
                    rowFields.push_back(SerializeField(fv));
                }
                rj["fields"] = rowFields;
                rows.push_back(rj);
            }
            data["rows"] = rows;
            // [CEXPORT-ENUMNAMES-NOTE] The rows' enum fields go out without entries under the latch, as
            // a walk's do, so this reply says so too (additive).
            if (DynOff::bUEnumNamesFailed.load(std::memory_order_acquire)) data["enum_names_failed"] = true;
            return Renge::MakeResponse(id, data).dump();
        }

        // ── invoke_function: Call ProcessEvent via pipe (bypasses CE executeCodeEx) ──
        if (cmd == Renge::CMD_INVOKE_FUNCTION) {
            std::string className   = request.value("class_name", "");
            std::string funcName    = request.value("func_name", "");
            std::string instAddrStr = request.value("instance_addr", "");
            std::string paramsHex   = request.value("params_hex", "");
            int parmsSize           = IntOf(request, "parms_size", 0);
            // direct_call: caller has asserted the function is safe to invoke
            // off-thread (FUNC_Native|FUNC_Static — e.g. KismetMathLibrary
            // helpers). Bypasses GameThreadDispatch so the call works on idle
            // main-menu / loading screens where the game thread isn't pumping
            // ProcessEvent. Required by System tab Self-Test which must run
            // even before the user enters live gameplay.
            bool directCall         = request.value("direct_call", false);

            if (funcName.empty()) {
                return Renge::MakeError(id, "func_name is required").dump();
            }

            // Resolve instance address
            uintptr_t instanceAddr = 0;
            const char* pickWire = Renge::INVOKE_PICK_ADDRESS;   // [FINDINSTANCE-SUBSTRING-USERFACING]
            if (!instAddrStr.empty()) {
                instanceAddr = Renge::StrToAddr(instAddrStr);
                if (instanceAddr == 0) {
                    return Renge::MakeError(id, "Invalid instance_addr").dump();
                }
            } else if (!className.empty()) {
                // The user-facing resolver (Aura.h). A cut-short walk is not "no instance": the Self-Test reads that
                // text as the class being absent.
                const Aura::UserInstance found = Aura::ResolveUserInstance(className);
                if (found.pick == Aura::UserPick::Cancelled) {
                    return Renge::MakeError(id, Renge::InstanceLookupCancelledText(className)).dump();
                }
                if (found.obj == 0) {
                    return Renge::MakeError(id, Renge::InstanceNotFoundText(className)).dump();
                }
                instanceAddr = found.obj;
                pickWire = Aura::UserPickWire(found.pick);
            } else {
                return Renge::MakeError(id,
                    "Either instance_addr or class_name is required").dump();
            }

            // Get class address from instance
            uintptr_t classAddr = UE5_GetObjectClass(instanceAddr);
            if (classAddr == 0) {
                return Renge::MakeError(id,
                    "Failed to read class from instance " + Renge::AddrToStr(instanceAddr)).dump();
            }
            // [FINDINSTANCE-SUBSTRING-USERFACING] Read BEFORE the call, which may destroy the object: the reply and a
            // "Function not found" name what the class name resolved to.
            const std::string instName  = Ubel::GetName(instanceAddr);
            const std::string instClass = Ubel::GetName(classAddr);

            // [LW-CONTAINER-VIEW-CLASSNAME-ACTIONS] Before the function is looked up: it is found by name on this
            // class, so another class's object at the address would run that class's same-named function.
            uintptr_t expectClass = 0;
            const std::string expectStr = request.value("expect_class_addr", "");
            if (!expectStr.empty() && !Renge::TryStrToAddr(expectStr, expectClass)) {
                return Renge::MakeError(id, "Invalid expect_class_addr").dump();
            }
            if (!Renge::InvokeTargetIsExpected(expectClass, classAddr)) {
                const std::string expectName = Ubel::GetName(expectClass);
                LOG_WARN("invoke_function: refused %s at %s -- its class pointer reads 0x%llX (name read: '%s'), "
                         "not %s (0x%llX)", funcName.c_str(), Renge::AddrToStr(instanceAddr).c_str(),
                         (unsigned long long)classAddr, Ubel::GetName(classAddr).c_str(), expectName.c_str(),
                         (unsigned long long)expectClass);
                return Renge::MakeError(id,
                    Renge::InvokeTargetRefusalText(Renge::AddrToStr(instanceAddr), expectName)).dump();
            }

            // Resolve UFunction
            uintptr_t ufuncAddr = UE5_FindFunctionByName(classAddr, funcName.c_str());
            if (ufuncAddr == 0) {
                return Renge::MakeError(id, Renge::FunctionNotFoundText(funcName, instName, instClass)).dump();
            }

            // Build parameter buffer (zero-filled, then overlay hex bytes).
            //
            // ⚠ THE SIZE IS NOT THE CALLER'S TO GET WRONG. `parms_size` arrives from the
            // request and DEFAULTS TO 0, so trusting it would hand a client that simply
            // omits it a ZERO-LENGTH buffer for ProcessEvent — which then writes the
            // return value past the end of a heap allocation IN THE GAME'S PROCESS. The
            // damage is silent; all the caller sees is `-4 (exception during call)` from
            // the SEH net, if it is lucky enough for the write to fault at all — which
            // reads like "parameterised invokes are broken" and is really a buffer the
            // caller never sized.
            //
            // The authoritative number is already in the process: we hold `ufuncAddr`, and
            // `Ubel::ResolveFunctionInfo` reads `UFunction::ParmsSize`. Take the LARGER of
            // the two rather than replacing the caller's value: a caller asking for MORE
            // is harmless slack (the hex overlay is already clamped to the buffer), while a
            // caller asking for less — or for nothing — is the overflow above.
            // ParmsSize itself is read from the UFunction's tail, which a wrong version misplaces;
            // Ubel::ParamBufferSize also reads the function's own parameter chain and never answers
            // less than where that ends. [UE-OVERRIDE-411]
            // The chain is read at the address even when the tail does not resolve, so the caller's
            // parms_size is never taken alone, unchecked (check_processevent_buffers).
            FunctionInfo fi{};
            const bool resolved = Ubel::ResolveFunctionInfo(ufuncAddr, fi);
            // [MCP-WRITE-GRANTS-2026-11-14] A background client's call under an invoke grant, which its
            // server sends with the resolved function's full name; checked below, for background clients only.
            const bool underGrant = conn->background.load() && request.value("grant", false);
            const std::string expectFull = request.value("expect_func_full", "");
            auto refuseUnderGrant = [&](const std::string& why) {
                auto e = Renge::MakeError(id, "Not invoked under the grant: " + funcName + " " + why);
                e["code"] = Grimoire::INVOKE_REFUSED_UNDER_GRANT;
                e["func_full"] = fi.fullName;
                Sein::Info("PIPE:cmd", "invoke_function: %s refused under a grant", funcName.c_str());
                return e.dump();
            };
            // [D2-3-INVOKE] A background client (the MCP server) neither skips the game thread nor calls what the
            // deny list refuses (Voll::InvokeRefusedForBackground), and a function whose flags cannot be read
            // could be an RPC. Decided before anything is allocated or queued; the UI and CE are never asked.
            if (conn->background.load()) {
                std::string why;
                if (directCall)
                    why = "was asked with direct_call, which runs off the game thread: a background client's invoke "
                          "runs only on it";
                else if (!resolved)
                    why = "has flags that could not be read, so it could be a network RPC";
                else
                    why = Voll::InvokeRefusedForBackground(fi.name.empty() ? funcName : fi.name, fi.functionFlags,
                                                           fi.fullName);
                // [MCP-WRITE-GRANTS-2026-11-14] What the parameters reach by name. A latent call is refused
                // for every background client; the rest, and a layout that cannot be read whole, under a grant only.
                Ubel::ParamLayout layout;
                std::string layoutWhy;
                const bool layoutRead = why.empty() && Ubel::CaptureParamLayout(ufuncAddr, layout, layoutWhy);
                if (why.empty() && layoutRead)
                    why = Voll::InvokeParamIndirection(layout.params, false);
                if (!why.empty()) {
                    auto e = Renge::MakeError(id, "Not invoked: " + funcName + " " + why);
                    e["code"] = Grimoire::INVOKE_REFUSED_FOR_BACKGROUND;
                    Sein::Info("PIPE:cmd", "invoke_function: %s refused for a background client", funcName.c_str());
                    return e.dump();
                }
                if (underGrant) {
                    // The grant names one function by its full name; the gate saw only func_name, so the function
                    // resolved here must be that one, compared ordinally.
                    if (expectFull.empty() || fi.fullName != expectFull)
                        return refuseUnderGrant("is " + (fi.fullName.empty() ? std::string("unnamed") : fi.fullName)
                                                + ", not the function the grant names (" + expectFull + ")");
                    if (fi.functionFlags & Voll::FUNC_FLAG_UBERGRAPH)
                        return refuseUnderGrant("is a Blueprint's event graph, entered at whatever entry point it is "
                                                "given");
                    if (!layoutRead && layoutWhy != "no parameters")
                        return refuseUnderGrant("has parameters that could not be read (" + layoutWhy + ")");
                    if (layoutRead && layout.truncated)
                        return refuseUnderGrant("has parameters too deep to read whole");
                    if (layoutRead) {
                        const std::string param = Voll::InvokeParamIndirection(layout.params, true);
                        if (!param.empty()) return refuseUnderGrant(param);
                    }
                }
            }
            // [INVOKE-NONSTATIC-ON-CDO] The object is a template, and the function -- by the flags read here, never the
            // caller's direct_call claim -- is not static: it may do nothing there. Warned, never refused, except under
            // an invoke grant: a call there can change the defaults of later spawns, and no prompt shows the object.
            const Aura::TemplateInfo tpl = Aura::TemplateOf(instanceAddr);
            const bool nonStaticOnTemplate =
                Mimic::WarnNonStaticOnTemplate(tpl.kind != Aura::TemplateKind::None, resolved, fi.functionFlags);
            if (underGrant && nonStaticOnTemplate)
                return refuseUnderGrant("is not static, and the object is a class default or a template: a grant "
                                        "never calls one there");
            const std::string tplOwnerName =
                (tpl.kind == Aura::TemplateKind::Template && tpl.owner) ? Ubel::GetName(tpl.owner) : std::string();
            const size_t authoritative = Ubel::ParamBufferSize(ufuncAddr, resolved ? fi.parmsSize : 0);
            const size_t asked = (parmsSize > 0) ? static_cast<size_t>(parmsSize) : 0;
            if (asked > 0 && authoritative > asked) {
                LOG_WARN("invoke_function: caller asked for parms_size=%zu but "
                         "%s::%s needs %zu (ParmsSize=%u) — using the larger; the "
                         "smaller would overflow the buffer ProcessEvent writes",
                         asked, className.c_str(), funcName.c_str(),
                         authoritative, static_cast<unsigned>(fi.parmsSize));
            }
            const size_t bufSize = (std::max)(authoritative, asked);
            std::vector<uint8_t> paramBuf(bufSize, 0);

            if (!paramsHex.empty()) {
                std::vector<uint8_t> hexBytes;
                if (!Renge::TryHexToBytes(paramsHex, hexBytes)) {
                    return Renge::MakeError(id,
                        "Invalid params hex (need an even-length hex string): "
                        + paramsHex).dump();
                }
                size_t copyLen = (std::min)(hexBytes.size(), paramBuf.size());
                if (copyLen > 0) {
                    memcpy(paramBuf.data(), hexBytes.data(), copyLen);
                }
            }

            // [D2-3-INVOKE] An if_free call reports a conflict before anything is converted: an object parameter's
            // conversion is itself a queued call, and its refusal would surface only as "returned -25". EnqueueInvoke
            // decides again, under the queue's lock, for the call itself.
            if (request.value("if_free", false)) {
                if (const uint64_t blocker = Stark::IfFreeBlocker(conn->ownerKey); blocker != 0) {
                    auto e = Renge::MakeError(id, "Not invoked: another client's invoke is still queued or running");
                    e["code"]   = Grimoire::HOLD_HELD_BY_OTHER;
                    e["hold"]   = Grimoire::HOLD_INVOKE_QUEUE;
                    e["holder"] = Voll::HoldOwnerJson(blocker, conn->ownerKey, IsBackgroundOwner(blocker));
                    return e.dump();
                }
            }

            // [VND584-01] Before any FString below is allocated, so a refusal has nothing to free.
            {
                std::string objWhy;
                if (!FrierenInvoke::PrepareObjectParams(ufuncAddr, paramBuf.data(), paramBuf.size(), directCall,
                                                        objWhy)) {
                    return Renge::MakeError(id, "Not invoked: " + objWhy).dump();
                }
            }

            // ── String INPUT params: build by-value FStrings in-process ──
            // An FString param is passed BY VALUE as { CharT* Data; int32 Num;
            // int32 Max } inline in the params buffer, and its Data pointer must
            // be a valid GAME-process address. It is: this DLL is injected, so a
            // heap buffer allocated here lives in the game's address space (the
            // same reason paramBuf.data() works as the params pointer). The UI
            // sends these descriptors and leaves the 16-byte slots zeroed.
            // 字串輸入參數以傳值的 { Data*, Num, Max } 內嵌於 params buffer，其 Data
            // 指標必須是遊戲行程內的有效位址。此 DLL 為注入式，故我們在此配置的 heap
            // buffer 就位於遊戲位址空間（與 paramBuf.data() 可作為 params 同理）。
            std::vector<void*> strAllocs;
            std::vector<int32_t> ownStrOffsets;   // [VND9-03] the slots filled here, never read back as results
            try {
            if (request.contains("str_params") && request["str_params"].is_array()) {
                for (const auto& sp : request["str_params"]) {
                    int off  = IntOf(sp, "off", -1);
                    bool wide = sp.value("wide", true);
                    std::string text = sp.value("text", "");
                    // Bounds: the whole 16-byte FString struct must fit.
                    if (off < 0 || static_cast<size_t>(off) + 16 > paramBuf.size()) {
                        Sein::Warn("PIPE:cmd",
                                   "invoke_function: str_param off=%d out of range (parms=%zu)",
                                   off, paramBuf.size());
                        continue;
                    }
                    int32_t num = 0;          // element count incl null terminator
                    void* dataBuf = nullptr;
                    if (wide) {
                        // UTF-8 (JSON) -> UTF-16LE via the OS codec (full Unicode).
                        int wlen = MultiByteToWideChar(CP_UTF8, 0, text.c_str(),
                                                       static_cast<int>(text.size()), nullptr, 0);
                        if (wlen < 0) wlen = 0;
                        num = wlen + 1;
                        wchar_t* wbuf = static_cast<wchar_t*>(malloc(static_cast<size_t>(num) * sizeof(wchar_t)));
                        if (!wbuf) continue;
                        if (wlen > 0) {
                            MultiByteToWideChar(CP_UTF8, 0, text.c_str(),
                                                static_cast<int>(text.size()), wbuf, wlen);
                        }
                        wbuf[wlen] = L'\0';
                        dataBuf = wbuf;
                    } else {
                        // Narrow: raw bytes (FUtf8String = UTF-8, FAnsiString ~ ANSI).
                        num = static_cast<int32_t>(text.size()) + 1;
                        char* cbuf = static_cast<char*>(malloc(static_cast<size_t>(num)));
                        if (!cbuf) continue;
                        if (!text.empty()) memcpy(cbuf, text.data(), text.size());
                        cbuf[text.size()] = '\0';
                        dataBuf = cbuf;
                    }
                    strAllocs.push_back(dataBuf);
                    ownStrOffsets.push_back(off);
                    // Patch FString { Data(+0,8), Num(+8,4), Max(+12,4) } at off.
                    uintptr_t dataPtr = reinterpret_cast<uintptr_t>(dataBuf);
                    memcpy(paramBuf.data() + off,      &dataPtr, sizeof(uintptr_t));
                    memcpy(paramBuf.data() + off + 8,  &num,     sizeof(int32_t));
                    memcpy(paramBuf.data() + off + 12, &num,     sizeof(int32_t));
                }
            }
            }
            catch (...) {
                // A malformed str_params element (a nlohmann type_error thrown mid-loop)
                // must not leak the heap buffers earlier iterations allocated. Free them
                // and rethrow — the dispatch envelope turns it into an error response.
                for (void* p : strAllocs) free(p);
                throw;
            }

            uintptr_t paramPtr = bufSize > 0
                ? reinterpret_cast<uintptr_t>(paramBuf.data())
                : 0;

            // Logged here, past every refusal this handler makes, so it never warns about a call it refused itself.
            if (nonStaticOnTemplate)
                Sein::Warn("PIPE:cmd", "invoke_function: %s on %s (%s) is not static and the object is a %s%s%s -- it "
                           "may do nothing there, or fault", funcName.c_str(), instName.c_str(), instClass.c_str(),
                           Aura::TemplateKindWire(tpl.kind), tplOwnerName.empty() ? "" : " of ", tplOwnerName.c_str());
            Sein::Info("PIPE:cmd", "invoke_function: %s::%s inst=%s (%s, class %s, pick=%s) func=%s parms=%d direct=%d",
                         className.c_str(), funcName.c_str(),
                         Renge::AddrToStr(instanceAddr).c_str(), instName.c_str(), instClass.c_str(), pickWire,
                         Renge::AddrToStr(ufuncAddr).c_str(),
                         (int)bufSize, directCall ? 1 : 0);

            // Call ProcessEvent. directCall=true uses the direct entry point
            // (no GameThreadDispatch queue), matching Mimic's static-native
            // fast path. Caller is responsible for asserting safety.
            // The queued path uses the size-aware Ex entry so the request owns a
            // copy of paramBuf — otherwise a timeout would leave the game thread
            // dereferencing this freed stack-local buffer (use-after-free).
            int32_t callResult = directCall
                ? UE5_CallProcessEventDirect(instanceAddr, ufuncAddr, paramPtr)
                : UE5_CallProcessEventEx(instanceAddr, ufuncAddr, paramPtr, (uint32_t)paramBuf.size());

            // Free the by-value FString buffers. UE's calling convention makes
            // the CALLER own the params, and a UFUNCTION receives its FString by
            // value (copy) or const-ref (read) — so after ProcessEvent returns
            // the callee no longer needs our Data buffer and freeing is correct.
            // EXCEPTION: a game-thread dispatch TIMEOUT (-5) leaves the request
            // QUEUED with a COPY of paramBuf whose Data pointers alias these
            // buffers; a later drain would deref them, so we deliberately LEAK
            // on -5 to stay crash-safe (matches the CE-side policy).
            // 逾時(-5)時佇列仍持有指向這些 buffer 的複本，稍後排空會解參考，故刻意
            // 洩漏以避免崩潰；其餘路徑呼叫已結束，立即釋放。
            if (callResult != -5) {
                for (void* p : strAllocs) free(p);
                strAllocs.clear();
            }

            // [D2-3-INVOKE] Nothing ran, and nothing will: each is ok:false, so "every ok:false is before dispatch"
            // still holds for the UI's retry.
            if (callResult == Stark::kInvokeHeldByOther) {
                const uint64_t blocker = Stark::LastInvokeBlocker();
                auto e = Renge::MakeError(id, "Not invoked: another client's invoke is still queued or running");
                e["code"]   = Grimoire::HOLD_HELD_BY_OTHER;
                e["hold"]   = Grimoire::HOLD_INVOKE_QUEUE;
                e["holder"] = Voll::HoldOwnerJson(blocker, conn->ownerKey, IsBackgroundOwner(blocker));
                return e.dump();
            }
            if (callResult == Stark::kInvokeNeedsGameThread) {
                auto e = Renge::MakeError(id, "Not invoked: the game-thread hook is not active, and an if_free invoke "
                                              "runs only on the game thread");
                e["code"] = callResult;
                return e.dump();
            }
            if (callResult == Stark::kInvokeDroppedOwnerLeft) {
                auto e = Renge::MakeError(id, "Not invoked: dropped from the queue before it ran -- its client left");
                e["code"] = callResult;
                return e.dump();
            }

            // Build response
            json data;
            data["result"]        = callResult;
            data["instance_addr"] = Renge::AddrToStr(instanceAddr);
            // [LEAD-CONSOLE-PIN-EXPECT-CLASS] So a caller that keeps the address can send it back as expect_class_addr.
            data["instance_class_addr"] = Renge::AddrToStr(classAddr);
            // [FINDINSTANCE-SUBSTRING-USERFACING] How a class name was resolved ("address" when one was sent), and
            // what it resolved to; the Console pins only a live or given object (additive keys).
            data["instance_pick"]       = pickWire;
            data["instance_name"]       = instName;
            data["instance_class_name"] = instClass;
            // [INVOKE-NONSTATIC-ON-CDO] The object's template fact (the Console pins only a live one) and the warning
            // verdict, apart: a static function on a template is the normal case (additive keys).
            data["instance_template"]     = Aura::TemplateKindWire(tpl.kind);
            if (!tplOwnerName.empty()) data["template_owner_name"] = tplOwnerName;
            data["nonstatic_on_template"] = nonStaticOnTemplate;
            data["func_addr"]     = Renge::AddrToStr(ufuncAddr);
            data["func_full"]     = fi.fullName;   // [MCP-WRITE-GRANTS-2026-11-14] the function resolved, by full name
            data["parms_size"]    = (int)bufSize;

            // Return post-call buffer (may contain out-param values)
            if (bufSize > 0) {
                data["result_hex"] = Renge::BytesToHex(paramBuf.data(), bufSize);
            }

            // [VND9-03] Each returned or out string's TEXT: result_hex carries only its { Data, Num, Max } header, whose
            // Data is in the game's heap, where the UI cannot follow. Only after a call that ran -- on -5 the game
            // thread still holds a copy of the buffer -- and never a slot filled above, whose buffer is freed. The
            // engine's allocation is left alone. Additive key: an older UI ignores it.
            if (callResult == 0 && bufSize > 0) {
                const auto strs = Ubel::ReadStringResultsFor(ufuncAddr, paramBuf.data(), paramBuf.size(), ownStrOffsets);
                if (!strs.empty()) {
                    json arr = json::array();
                    for (const auto& s : strs)
                        arr.push_back({ {"off", s.offset}, {"name", s.name}, {"text", s.text}, {"read", s.read} });
                    data["str_results"] = std::move(arr);
                }
            }

            if (callResult == 0) {
                data["message"] = "ProcessEvent OK";
            } else {
                std::string errMsg = "ProcessEvent error code " + std::to_string(callResult);
                if (callResult == -1)      errMsg += " (invalid args)";
                else if (callResult == -2) errMsg += " (vtable read failed)";
                else if (callResult == -3) errMsg += " (ProcessEvent offset not found)";
                else if (callResult == -4) errMsg += " (exception during call)";
                else if (callResult == -5) errMsg += " (game-thread dispatch timeout)";
                // -7 does NOT mean "a direct call was made". It is produced ONLY by
                // Stark::EnqueueInvoke — its `if (!s_hookActive) return -7;` guard, or
                // Stark::Shutdown draining the queue with set_value(-7) — and neither
                // path reaches ProcessEvent by any route: the direct fallback lives on
                // the other side of UE5_CallProcessEventEx's `if (Stark::IsHookActive())`
                // and returns 0/-2/-3/-4/-8, never -7. So the text must never name an
                // execution: that would send the user to inspect the function and the game
                // state when nothing was ever dispatched.
                else if (callResult == -7) errMsg += " (game-thread hook is down — the invoke was "
                                                     "never dispatched; re-enable the script and retry)";
                // -8 gets its own text rather than falling through as a bare number.
                else if (callResult == -8) errMsg += " (repeating worker invoke refused while the "
                                                     "hook is down)";
                data["error"] = errMsg;
            }

            return Renge::MakeResponse(id, data).dump();
        }

        // ── get_debug_camera_state: read live Debug Camera ON/OFF ──
        if (cmd == Renge::CMD_GET_DEBUG_CAMERA_STATE) {
            int32_t state = UE5_GetDebugCameraState();
            json data;
            data["state"] = state;   // 1=on, 0=off, -1=unknown
            return Renge::MakeResponse(id, data).dump();
        }

        // ── set_debug_camera: robust force on/off (toggle + swap fallback) ──
        if (cmd == Renge::CMD_SET_DEBUG_CAMERA) {
            bool enable = request.value("enable", false);
            Sein::Info("PIPE:cmd", "set_debug_camera: enable=%d", enable ? 1 : 0);
            int32_t state = UE5_SetDebugCamera(enable ? 1 : 0);
            json data;
            // resulting state: 1=on, 0=off, -1=error, -5=toggle queued [W3-DEBUGCAM-QUEUED], -6=not sent: an opposite
            // toggle is still queued [DBGCAM-OFF-OVER-QUEUED-ON], -17=ON not sent: no live CheatManager
            // [DEBUGCAM-FORCEON-CDO]. No toggle goes to the CheatManager's class default object, so no
            // `nonstatic_on_template` key is sent.
            data["state"] = state;
            // [D2-3-INVOKE] An if_free toggle (the MCP server's) met the queue's owner rule: nothing was sent. Answered
            // as a hold's refusal, naming the client whose invoke is outstanding; -27 as its own code.
            if (state == Stark::kInvokeHeldByOther) {
                const uint64_t blocker = Stark::LastInvokeBlocker();
                data["code"]   = Grimoire::HOLD_HELD_BY_OTHER;
                data["hold"]   = Grimoire::HOLD_INVOKE_QUEUE;
                data["holder"] = Voll::HoldOwnerJson(blocker, conn->ownerKey, IsBackgroundOwner(blocker));
            } else if (state == Stark::kInvokeNeedsGameThread) {
                data["code"] = state;
            }
            return Renge::MakeResponse(id, data).dump();
        }

        // ── set_god_mode / get_god_mode / get_protect_state (Solitar) ──
        // GodMode ON ⇒ the local pawn's bCanBeDamaged is forced FALSE and
        // re-asserted on a timer. Non-negative state = observed live state
        // (1 immune / 0 can-be-damaged); negative = Solitar::ProtectResult.
        if (cmd == Renge::CMD_SET_GOD_MODE) {
            bool enable = request.value("enable", false);
            Sein::Info("PIPE:cmd", "set_god_mode: enable=%d", enable ? 1 : 0);
            int32_t state = UE5_SetGodMode(enable ? 1 : 0);
            json data;
            data["state"] = state;
            data["code"]  = (state < 0) ? state : 0;
            return Renge::MakeResponse(id, data).dump();
        }
        if (cmd == Renge::CMD_GET_GOD_MODE) {
            int32_t state = UE5_GetGodMode();
            json data;
            data["state"] = state;
            data["code"]  = (state < 0) ? state : 0;
            return Renge::MakeResponse(id, data).dump();
        }
        if (cmd == Renge::CMD_GET_PROTECT_STATE) {
            int32_t want = 0, live = -1, resolvable = 0;
            int32_t code = UE5_GetProtectState(&want, &live, &resolvable);
            json data;
            data["want"]       = want;        // desired toggle (1/0), survives reconnect
            data["godmode"]    = live;        // observed live state (1/0, -1 = no pawn)
            data["resolvable"] = resolvable != 0;
            data["code"]       = code;
            return Renge::MakeResponse(id, data).dump();
        }

        // ── set_foreground_lock / get_foreground_lock (Grausam) ──
        // ON ⇒ hook GetForegroundWindow so the game always believes it is the
        // foreground app; defeats t.IdleWhenNotForeground idle + focus-loss pause
        // so game-thread ops keep working while our UI/CE holds the foreground.
        if (cmd == Renge::CMD_SET_FOREGROUND_LOCK) {
            bool enable = request.value("enable", false);
            Sein::Info("PIPE:cmd", "set_foreground_lock: enable=%d", enable ? 1 : 0);
            int32_t state = Grausam::SetForegroundLock(enable);
            json data;
            data["state"] = state;                    // 1=on, 0=off, <0=error
            data["code"]  = (state < 0) ? state : 0;
            return Renge::MakeResponse(id, data).dump();
        }
        if (cmd == Renge::CMD_GET_FOREGROUND_LOCK) {
            json data;
            data["state"] = Grausam::IsForegroundLockEnabled();  // 1=on, 0=off
            return Renge::MakeResponse(id, data).dump();
        }

        // ── get_movement_params / set_movement_multiplier / reset_movement (Laufen) ──
        // Per-pawn CharacterMovement float knobs (MaxWalkSpeed/GravityScale/
        // JumpZVelocity) forced by a multiplier of their captured base and held by
        // a re-assert worker. Each knob surfaces (owner_addr,field_offset) for the
        // same "Locate in GWorld" handoff teleport_get_pose uses for loc/vel.
        if (cmd == Renge::CMD_GET_MOVEMENT_PARAMS) {
            Laufen::Snapshot snap{};
            int32_t code = Laufen::GetSnapshot(snap);
            auto knobJson = [](const Laufen::KnobInfo& k) {
                json j;
                j["resolved"]   = k.resolved;
                j["current"]    = k.current;
                j["base"]       = k.base;
                j["multiplier"] = k.multiplier;
                j["active"]     = k.active;
                if (k.resolved && k.ownerAddr && k.fieldOffset >= 0) {
                    j["owner_addr"]   = Renge::AddrToStr(k.ownerAddr);
                    j["field_offset"] = k.fieldOffset;
                    j["field_name"]   = k.fieldName;
                }
                return j;
            };
            json data;
            data["code"]    = code;            // 0 ok; negative Laufen::MoveResult
            data["has_cmc"] = snap.hasCmc;
            if (snap.cmcAddr) data["cmc_addr"] = Renge::AddrToStr(snap.cmcAddr);
            json knobs;
            knobs["walk_speed"] = knobJson(snap.knobs[Laufen::KNOB_WALK_SPEED]);
            knobs["gravity"]    = knobJson(snap.knobs[Laufen::KNOB_GRAVITY]);
            knobs["jump"]       = knobJson(snap.knobs[Laufen::KNOB_JUMP]);
            data["knobs"] = knobs;
            // Gravity DIRECTION (UE5.3+); resolved=false on pre-5.3 games.
            json gd;
            gd["resolved"] = snap.gravDir.resolved;
            gd["x"] = snap.gravDir.x; gd["y"] = snap.gravDir.y; gd["z"] = snap.gravDir.z;
            gd["active"]   = snap.gravDir.active;
            if (snap.gravDir.resolved && snap.gravDir.ownerAddr && snap.gravDir.fieldOffset >= 0) {
                gd["owner_addr"]   = Renge::AddrToStr(snap.gravDir.ownerAddr);
                gd["field_offset"] = snap.gravDir.fieldOffset;
                gd["field_name"]   = snap.gravDir.fieldName;
            }
            data["gravity_direction"] = gd;
            return Renge::MakeResponse(id, data).dump();
        }
        if (cmd == Renge::CMD_SET_GRAVITY_DIRECTION) {
            double x = request.value("x", 0.0);
            double y = request.value("y", 0.0);
            double z = request.value("z", 0.0);
            Sein::Info("PIPE:cmd", "set_gravity_direction: (%.3f, %.3f, %.3f)", x, y, z);
            int32_t state = Laufen::SetGravityDirection(x, y, z);   // (0,0,0) = off
            refusedChangesNothing(state, Laufen::MR_ERR_WRITE);
            Laufen::GravDirInfo info{};
            Laufen::GetGravityDirection(info);
            json data;
            data["state"]    = state;                    // 1 active / 0 off / negative
            data["code"]     = (state < 0) ? state : 0;
            data["resolved"] = info.resolved;
            data["x"] = info.x; data["y"] = info.y; data["z"] = info.z;
            data["active"]   = info.active;
            if (info.resolved && info.ownerAddr && info.fieldOffset >= 0) {
                data["owner_addr"]   = Renge::AddrToStr(info.ownerAddr);
                data["field_offset"] = info.fieldOffset;
                data["field_name"]   = info.fieldName;
            }
            return Renge::MakeResponse(id, data).dump();
        }
        if (cmd == Renge::CMD_RESET_GRAVITY_DIRECTION) {
            Sein::Info("PIPE:cmd", "reset_gravity_direction");
            int32_t code = Laufen::ResetGravityDirection();
            Laufen::GravDirInfo info{};
            Laufen::GetGravityDirection(info);
            json data;
            data["code"]     = code;
            data["resolved"] = info.resolved;
            data["x"] = info.x; data["y"] = info.y; data["z"] = info.z;
            data["active"]   = info.active;
            return Renge::MakeResponse(id, data).dump();
        }
        if (cmd == Renge::CMD_SET_MOVEMENT_MULTIPLIER) {
            std::string knob = request.value("knob", std::string());
            double mult = request.value("multiplier", 1.0);
            int32_t kid = (knob == "walk_speed") ? Laufen::KNOB_WALK_SPEED
                        : (knob == "gravity")    ? Laufen::KNOB_GRAVITY
                        : (knob == "jump")       ? Laufen::KNOB_JUMP : -1;
            if (kid < 0) return Renge::MakeError(id, "Unknown movement knob: " + knob).dump();
            Sein::Info("PIPE:cmd", "set_movement_multiplier: knob=%s mult=%.3f",
                       knob.c_str(), mult);
            int32_t state = Laufen::SetMultiplier(kid, mult);
            refusedChangesNothing(state, Laufen::MR_ERR_WRITE);
            Laufen::KnobInfo info{};
            Laufen::GetKnob(kid, info);
            json data;
            data["state"]      = state;                  // 1 active / negative MoveResult
            data["code"]       = (state < 0) ? state : 0;
            data["current"]    = info.current;
            data["base"]       = info.base;
            data["multiplier"] = info.multiplier;
            data["active"]     = info.active;
            data["resolved"]   = info.resolved;
            if (info.resolved && info.ownerAddr && info.fieldOffset >= 0) {
                data["owner_addr"]   = Renge::AddrToStr(info.ownerAddr);
                data["field_offset"] = info.fieldOffset;
                data["field_name"]   = info.fieldName;
            }
            return Renge::MakeResponse(id, data).dump();
        }
        if (cmd == Renge::CMD_RESET_MOVEMENT) {
            std::string knob = request.value("knob", std::string());
            int32_t kid = (knob == "walk_speed") ? Laufen::KNOB_WALK_SPEED
                        : (knob == "gravity")    ? Laufen::KNOB_GRAVITY
                        : (knob == "jump")       ? Laufen::KNOB_JUMP : -1;
            if (kid < 0) return Renge::MakeError(id, "Unknown movement knob: " + knob).dump();
            Sein::Info("PIPE:cmd", "reset_movement: knob=%s", knob.c_str());
            int32_t code = Laufen::ResetKnob(kid);
            Laufen::KnobInfo info{};
            Laufen::GetKnob(kid, info);
            json data;
            data["code"]       = code;
            data["current"]    = info.current;
            data["base"]       = info.base;
            data["multiplier"] = info.multiplier;
            data["active"]     = info.active;
            data["resolved"]   = info.resolved;
            return Renge::MakeResponse(id, data).dump();
        }

        // ── set_time_dilation / reset_time_dilation / get_time_state (Hemmung) ──
        // Hold a reflected dilation float (global AWorldSettings::TimeDilation or
        // per-pawn AActor::CustomTimeDilation) at an absolute value against per-tick
        // game/Sequencer overwrites, via a re-assert worker. Each target surfaces
        // (owner_addr,field_offset) for the same "Locate in GWorld" handoff the
        // movement knobs use.
        {
            auto timeTargetId = [](const std::string& t) -> int32_t {
                return (t == "global") ? Hemmung::DIL_GLOBAL
                     : (t == "pawn")   ? Hemmung::DIL_PAWN : -1;
            };
            auto dilJson = [](const Hemmung::DilationInfo& d) {
                json j;
                j["resolved"] = d.resolved;
                j["current"]  = d.current;
                j["base"]     = d.base;
                j["value"]    = d.value;
                j["active"]   = d.active;
                if (d.resolved && d.ownerAddr && d.fieldOffset >= 0) {
                    j["owner_addr"]   = Renge::AddrToStr(d.ownerAddr);
                    j["field_offset"] = d.fieldOffset;
                    j["field_name"]   = d.fieldName;
                }
                return j;
            };
            if (cmd == Renge::CMD_SET_TIME_DILATION) {
                std::string target = request.value("target", std::string("global"));
                double value = request.value("value", 1.0);
                int32_t tid = timeTargetId(target);
                if (tid < 0) return Renge::MakeError(id, "Unknown time target: " + target).dump();
                Sein::Info("PIPE:cmd", "set_time_dilation: target=%s value=%.4f",
                           target.c_str(), value);
                int32_t state = Hemmung::SetDilation(tid, value);
                refusedChangesNothing(state, Hemmung::TR_ERR_WRITE);
                Hemmung::DilationInfo info{};
                Hemmung::GetDilation(tid, info);
                json data;
                data["state"]  = state;                    // 1 active / negative TimeResult
                data["code"]   = (state < 0) ? state : 0;
                data["target"] = target;
                data["dilation"] = dilJson(info);
                return Renge::MakeResponse(id, data).dump();
            }
            if (cmd == Renge::CMD_RESET_TIME_DILATION) {
                std::string target = request.value("target", std::string("global"));
                int32_t tid = timeTargetId(target);
                if (tid < 0) return Renge::MakeError(id, "Unknown time target: " + target).dump();
                Sein::Info("PIPE:cmd", "reset_time_dilation: target=%s", target.c_str());
                int32_t code = Hemmung::ResetDilation(tid);
                Hemmung::DilationInfo info{};
                Hemmung::GetDilation(tid, info);
                json data;
                data["code"]     = code;
                data["target"]   = target;
                data["dilation"] = dilJson(info);
                return Renge::MakeResponse(id, data).dump();
            }
            if (cmd == Renge::CMD_GET_TIME_STATE) {
                Hemmung::Snapshot snap{};
                int32_t code = Hemmung::GetSnapshot(snap);
                json data;
                data["code"] = code;                       // 0 ok; negative TimeResult
                json dils;
                dils["global"] = dilJson(snap.dils[Hemmung::DIL_GLOBAL]);
                dils["pawn"]   = dilJson(snap.dils[Hemmung::DIL_PAWN]);
                data["dilation"] = dils;
                return Renge::MakeResponse(id, data).dump();
            }
        }

        // ── force_field / reset_field / reset_all_fields / get_forced_fields /
        //    find_stealth_meter (Solide) — hold a discovered reflected field ──
        {
            auto kindId = [](const std::string& k) -> int32_t {
                return (k == "bool")        ? Solide::K_BOOL
                     : (k == "object_null") ? Solide::K_OBJECT_NULL
                     : (k == "numeric")     ? Solide::K_NUMERIC : -1;
            };
            auto kindStr = [](int32_t k) -> const char* {
                return (k == Solide::K_BOOL)        ? "bool"
                     : (k == Solide::K_OBJECT_NULL) ? "object_null"
                     : (k == Solide::K_NUMERIC)     ? "numeric" : "?";
            };
            if (cmd == Renge::CMD_FORCE_FIELD) {
                std::string className = request.value("class_name", std::string());
                std::string fieldName = request.value("field_name", std::string());
                std::string kind      = request.value("kind", std::string("bool"));
                if (className.empty() || fieldName.empty())
                    return Renge::MakeError(id, "force_field: missing class_name or field_name").dump();
                int32_t k = kindId(kind);
                if (k < 0) return Renge::MakeError(id, "force_field: unknown kind: " + kind).dump();
                double value = (k == Solide::K_BOOL)
                             ? (request.value("on", false) ? 1.0 : 0.0)
                             : request.value("value", 0.0);
                Sein::Info("PIPE:cmd", "force_field: class=%s field=%s kind=%s value=%.4f",
                           className.c_str(), fieldName.c_str(), kind.c_str(), value);
                int32_t held = Solide::AddForce(className.c_str(), fieldName.c_str(), k, value);
                refusedChangesNothing(held);
                json data;
                data["held"]     = (held < 0) ? 0 : held;   // live "N held" count
                data["resolved"] = (held > 0);
                data["code"]     = (held < 0) ? held : 0;
                // Was the instance pool capped? AddForce's int32_t return is fully spoken
                // for (negative = ForceResult, non-negative = held count — do not
                // overload it), so read the flag back off the job instead.
                // [LISTINSTANCES-KEEPS-TEMPLATES] ...and the templates it passed over, with held 0 too: an
                // armed hold can then say whether only templates of the class exist (additive key).
                if (held >= 0) {
                    std::vector<Solide::ForcedFieldInfo> st;
                    if (Solide::GetState(st) == Solide::FR_OK) {
                        for (const auto& f : st) {
                            if (f.className == className && f.fieldName == fieldName) {
                                if (held > 0) data["truncated"] = f.poolTruncated;
                                data["templates_skipped"] = f.templatesSkipped;
                                break;
                            }
                        }
                    }
                }
                return Renge::MakeResponse(id, data).dump();
            }
            if (cmd == Renge::CMD_RESET_FIELD) {
                std::string className = request.value("class_name", std::string());
                std::string fieldName = request.value("field_name", std::string());
                if (className.empty() || fieldName.empty())
                    return Renge::MakeError(id, "reset_field: missing class_name or field_name").dump();
                Sein::Info("PIPE:cmd", "reset_field: class=%s field=%s",
                           className.c_str(), fieldName.c_str());
                int32_t code = Solide::RemoveForce(className.c_str(), fieldName.c_str());
                json data; data["code"] = code;
                return Renge::MakeResponse(id, data).dump();
            }
            if (cmd == Renge::CMD_RESET_ALL_FIELDS) {
                Sein::Info("PIPE:cmd", "reset_all_fields");
                int32_t code = Solide::ClearAll();
                json data; data["code"] = code;
                return Renge::MakeResponse(id, data).dump();
            }
            if (cmd == Renge::CMD_GET_FORCED_FIELDS) {
                std::vector<Solide::ForcedFieldInfo> fields;
                int32_t code = Solide::GetState(fields);
                json arr = json::array();
                for (const auto& f : fields) {
                    json j;
                    j["class_name"] = f.className;
                    j["field_name"] = f.fieldName;
                    j["kind"]       = kindStr(f.kind);
                    j["value"]      = f.value;
                    j["held"]       = f.held;
                    j["truncated"]  = f.poolTruncated;  // held is a floor, not a total
                    j["templates_skipped"] = f.templatesSkipped;   // [LISTINSTANCES-KEEPS-TEMPLATES]
                    if (f.sampleOwner && f.sampleOffset >= 0) {
                        j["owner_addr"]   = Renge::AddrToStr(f.sampleOwner);
                        j["field_offset"] = f.sampleOffset;
                    }
                    arr.push_back(j);
                }
                json data; data["code"] = code; data["fields"] = arr;
                return Renge::MakeResponse(id, data).dump();
            }
            if (cmd == Renge::CMD_FIND_STEALTH_METER) {
                int maxResults = IntOf(request, "max", 8);
                std::vector<Solide::StealthCandidate> cands;
                Aura::RelatedObjectsStats stops;   // [SOLIDE-RELATED-STOPS]
                int32_t code = Solide::FindStealthMeter(cands, maxResults, &stops);
                json arr = json::array();
                for (const auto& c : cands) {
                    json j;
                    j["class_name"] = c.className;
                    j["class_addr"] = Renge::AddrToStr(c.classAddr);
                    j["field_name"] = c.fieldName;
                    j["prop_type"]  = c.typeName;
                    j["owner_addr"] = Renge::AddrToStr(c.ownerAddr);
                    j["current"]    = c.current;
                    j["score"]      = c.score;
                    arr.push_back(j);
                }
                json data; data["code"] = code; data["candidates"] = arr;
                data["stops"] = RelatedStopsJson(stops);
                return Renge::MakeResponse(id, data).dump();
            }
        }

        // ── fly_set / fly_get_state (Dunste) — no-gravity 3D flight ──
        // fly_set applies whichever of the fields read below are present, then
        // returns the live status; a preset Dunste refuses answers an error and
        // applies none of them. Input (WASD/numpad/arrows) is sampled DLL-side
        // by the fly worker (GetAsyncKeyState) — the pipe only toggles + configs,
        // so there is no per-frame IPC.
        auto flyStatusJson = [](const Dunste::FlyStatus& st) {
            json data;
            data["code"]          = st.code;          // 0 ok; negative Dunste::FlyResult
            data["active"]        = st.active;
            data["noclip"]        = st.noclip;        // position-drive (through walls)
            data["has_cmc"]       = st.hasCmc;
            data["preset"]        = st.preset;        // 0 WASD / 1 numpad / 2 arrows
            data["speed"]         = st.speed;         // uu/s
            data["mode_resolved"] = st.modeResolved;
            data["current_mode"]  = st.currentMode;   // live MovementMode enum (5 = flying)
            data["collision"]     = st.collision;     // [FLY-REPORTS-WISH] observed: 1 on, 0 off, -1 not read
            if (st.hasCmc && st.cmcAddr)
                data["cmc_addr"]  = Renge::AddrToStr(st.cmcAddr);
            return data;
        };
        if (cmd == Renge::CMD_FLY_SET) {
            // [CPP-HARDENING-2026-11-14] The preset first, the one setting Dunste can refuse: a refused one answers an
            // error with nothing else changed, never a reply that reads as applied.
            // Nothing changed, so nothing is recorded either: the hold recorder reads `holds` as this returns, and
            // would name the refused caller as Fly's holder.
            // Read whole before anything is applied: a value of the wrong kind throws, and must change nothing either.
            const int    preset = IntOf(request, "preset", 0);
            const double speed  = request.value("speed", 0.0);
            const bool   noclip = request.value("noclip", false), enable = request.value("enable", false);
            if (request.contains("preset") && Dunste::SetPreset(preset) < 0) {
                holds.clear();
                return Renge::MakeError(id, "fly_set: preset must be 0 (WASD), 1 (numpad) or 2 (arrows); nothing was "
                                            "changed").dump();
            }
            if (request.contains("speed"))
                Dunste::SetSpeed(speed);
            if (request.contains("noclip"))
                Dunste::SetNoclip(noclip);
            int32_t state = -1;
            const bool haveEnable = request.contains("enable");
            if (haveEnable)
                state = Dunste::SetEnabled(enable);
            Sein::Info("PIPE:cmd", "fly_set: enable=%s speed=%s preset=%s noclip=%s",
                       haveEnable ? (enable ? "1" : "0") : "-",
                       request.contains("speed") ? "y" : "-",
                       request.contains("preset") ? "y" : "-",
                       request.contains("noclip") ? (noclip ? "1" : "0") : "-");
            Dunste::FlyStatus st{};
            Dunste::GetStatus(st);
            json data = flyStatusJson(st);
            data["state"] = haveEnable ? state : (st.active ? 1 : 0);
            return Renge::MakeResponse(id, data).dump();
        }
        if (cmd == Renge::CMD_FLY_GET_STATE) {
            Dunste::FlyStatus st{};
            Dunste::GetStatus(st);
            return Renge::MakeResponse(id, flyStatusJson(st)).dump();
        }

        // ── seethrough_set / seethrough_get_state (Schlacht) — see-through occluders ──
        // seethrough_set applies {enable} then returns the live status; get_state
        // polls it. Trace/hide run DLL-side on the worker; the pipe only toggles.
        auto seeThroughStatusJson = [](const Schlacht::SeeThroughStatus& st) {
            json data;
            data["code"]         = st.code;          // 0 ok; negative Schlacht::SeeThroughResult
            data["active"]       = st.active;
            // Why the feature may be refused (code -5) and whether it can be
            // retried NOW: the game-thread hook can fail transiently to install
            // and recover later, so the card needs the live value, not a memory
            // of the last failure.
            data["hook_active"]  = UE5_IsGameThreadHookActive();
            data["has_target"]   = st.hasTarget;     // camera + pawn resolved last tick
            data["hidden_count"] = st.hiddenCount;   // occluders currently hidden
            // ...and WHICH ones. A count is the DLL's own bookkeeping and cannot be
            // audited from outside; the addresses let a verifier re-read each actor's
            // own bHidden bit and catch a hide that was counted but never took.
            // [SEETHRUSET-2026-08-22]
            {
                json addrs = json::array();
                for (uintptr_t a : st.hiddenActors) addrs.push_back(Renge::AddrToStr(a));
                data["hidden_actors"] = addrs;
            }
            data["pierce_count"] = st.pierceCount;   // nearest occluders to hide along the ray
            // [PIPE-PER-PROCESS-2026-11-06] Who holds it on. Additive keys.
            data["claims"]     = st.claims;       // owners that turned it on and have neither left nor turned it off
            data["ce_claimed"] = st.ceClaimed;    // CE's mailbox record is one of them
            data["you"]        = st.callerClaimed;   // [MCP-WRITE-GRANTS-2026-11-14] the asking client is one too
            // [P1-SEETHRU-GIVEUP] The leftover-hidden split: still waiting for the game thread, or abandoned after the
            // restore window, which hidden_count > 0 with active == false alone cannot tell apart. Additive keys.
            data["restore_pending"]   = st.restorePending;
            data["restore_abandoned"] = st.restoreAbandoned;
            return data;
        };
        if (cmd == Renge::CMD_SEE_THROUGH_SET) {
            // [MCP-WRITE-GRANTS-2026-11-14] An OFF with own_claim drops only the caller's claim, as its leaving would,
            // and turns See-through off only with the last claim: an AI session's OFF then never ends the user's or
            // CE's. Without it an OFF still means off, whoever else turned it on.
            if (request.value("own_claim", false) && request.contains("enable") && !request.value("enable", true)) {
                const auto r = Schlacht::Release(conn->ownerKey, nullptr);
                Sein::Info("PIPE:cmd", "seethrough_set: own claim released (%d)", static_cast<int>(r));
                Schlacht::SeeThroughStatus st{};
                Schlacht::GetStatus(st, conn->ownerKey);
                json data = seeThroughStatusJson(st);
                data["state"]    = st.active ? 1 : 0;
                data["released"] = r == Schlacht::OwnerRelease::NotHeld ? "not_held"
                                 : r == Schlacht::OwnerRelease::TurnOff ? "off" : "still_held";
                return Renge::MakeResponse(id, data).dump();
            }
            // Read whole before anything is applied: a value of the wrong kind throws, and must change nothing.
            const int32_t count = IntOf(request, "count", 1);
            const bool    enable = request.value("enable", false), haveEnable = request.contains("enable");
            if (request.contains("count"))
                Schlacht::SetPierceCount(count);
            int32_t state = -1;
            if (haveEnable)
                state = Schlacht::SetEnabled(enable, conn->ownerKey);
            Sein::Info("PIPE:cmd", "seethrough_set: enable=%s count=%d",
                       haveEnable ? (enable ? "1" : "0") : "-", request.contains("count") ? count : -1);
            Schlacht::SeeThroughStatus st{};
            Schlacht::GetStatus(st, conn->ownerKey);
            json data = seeThroughStatusJson(st);
            data["state"] = haveEnable ? state : (st.active ? 1 : 0);
            return Renge::MakeResponse(id, data).dump();
        }
        if (cmd == Renge::CMD_SEE_THROUGH_GET_STATE) {
            Schlacht::SeeThroughStatus st{};
            Schlacht::GetStatus(st, conn->ownerKey);
            return Renge::MakeResponse(id, seeThroughStatusJson(st)).dump();
        }

        // ── teleport_*: marker save/recall + cursor teleport (Wirbel) ──
        // Non-zero Wirbel codes are still ok:true responses with a "code"
        // field — the UI maps codes to user-facing hints (teleport-spec §8);
        // MakeError stays reserved for malformed requests.
        if (cmd == Renge::CMD_TELEPORT_GET_POSE) {
            Wirbel::Pose p{};
            char map[Grimoire::TELEPORT_MAPNAME_CAP] = {};
            uint8_t source = 0;
            bool parentRel = false;
            Wirbel::MovementState mv{};
            int32_t code = Wirbel::GetPoseAndMovement(p, map, sizeof(map), &source, mv,
                                                      &parentRel);
            json data;
            data["code"] = code;
            if (code == 0) {
                data["x"] = p.X;         data["y"] = p.Y;     data["z"] = p.Z;
                data["pitch"] = p.Pitch; data["yaw"] = p.Yaw; data["roll"] = p.Roll;
                data["map"] = map;
                data["source"] = (source == 1) ? "invoke" : "raw";
                // ⛔ "raw" alone cannot tell a HEALTHY unattached world-space read from a
                // DEGRADED parent-relative one, and the UI's model documents "raw" as
                // MEANING not-attached -- so without this flag those numbers would be shown
                // as world coords, saved into a marker that passes the map guard, and later
                // driven back into the pawn as a world destination. This is the warning
                // flag teleport-spec.md §5.4 specifies for the raw fallback. [POSEATTACH-2026-09-10]
                if (parentRel) data["parent_relative"] = true;
                // The resolved pawn — for the "Locate in GWorld" handoff
                // (hex string, matching find_path's object_addr / get_current_target's
                // player_pawn). "0x0" when unresolved.
                data["pawn_addr"] = Renge::AddrToStr(mv.PawnAddr);
                // "Locate position vector in GWorld": owner (RootComponent) + the
                // RelativeLocation FVector offset. The UI hands these to
                // find_path_from_gworld so the path lands on the exact location
                // field, not just the pawn. Emitted only when resolved.
                if (mv.LocOwnerAddr && mv.LocFieldOffset >= 0) {
                    data["loc_owner_addr"]   = Renge::AddrToStr(mv.LocOwnerAddr);
                    data["loc_field_offset"] = mv.LocFieldOffset;
                    data["loc_field_name"]   = "RelativeLocation";
                }
                // "Locate rotation in GWorld": Controller.ControlRotation (FRotator).
                if (mv.RotOwnerAddr && mv.RotFieldOffset >= 0) {
                    data["rot_owner_addr"]   = Renge::AddrToStr(mv.RotOwnerAddr);
                    data["rot_field_offset"] = mv.RotFieldOffset;
                    data["rot_field_name"]   = "ControlRotation";
                }
                // Live velocity/acceleration off the CharacterMovement.
                // has_movement=false on vehicle / custom-framework pawns (no CMC):
                // the vel/acc fields are then absent and the UI shows "unavailable".
                data["has_movement"] = mv.HasMovement;
                if (mv.HasMovement) {
                    data["vel_x"] = mv.VelX; data["vel_y"] = mv.VelY; data["vel_z"] = mv.VelZ;
                    data["acc_x"] = mv.AccX; data["acc_y"] = mv.AccY; data["acc_z"] = mv.AccZ;
                    data["speed"] = mv.Speed;
                    // "Locate velocity vector in GWorld": owner (CharacterMovement)
                    // + the Velocity FVector offset (same handoff as location).
                    if (mv.VelOwnerAddr && mv.VelFieldOffset >= 0) {
                        data["vel_owner_addr"]   = Renge::AddrToStr(mv.VelOwnerAddr);
                        data["vel_field_offset"] = mv.VelFieldOffset;
                        data["vel_field_name"]   = "Velocity";
                    }
                    // "Locate acceleration vector in GWorld": CMC.Acceleration.
                    if (mv.AccOwnerAddr && mv.AccFieldOffset >= 0) {
                        data["acc_owner_addr"]   = Renge::AddrToStr(mv.AccOwnerAddr);
                        data["acc_field_offset"] = mv.AccFieldOffset;
                        data["acc_field_name"]   = "Acceleration";
                    }
                }
            }
            return Renge::MakeResponse(id, data).dump();
        }

        // get_trainer_offsets: one-shot bake bundle for a no-DLL standalone
        // CE-Lua trainer — the decomposed *GWorld->Pawn chain + RootComponent /
        // RelativeLocation / CharacterMovement knob offsets (Wirbel) + the
        // protection bits (Solitar). Read-only; codes map to teleport hints.
        if (cmd == Renge::CMD_GET_TRAINER_OFFSETS) {
            Wirbel::TrainerOffsets t{};
            int32_t code = Wirbel::GetTrainerOffsets(t);
            json data;
            data["code"] = code;
            if (code == 0) {
                json chain = json::array();
                for (int i = 0; i < t.ChainCount; ++i) {
                    json h;
                    h["field"]  = t.Chain[i].Field;
                    h["offset"] = t.Chain[i].Offset;
                    h["deref"]  = t.Chain[i].Deref;
                    chain.push_back(h);
                }
                data["chain"]          = chain;
                data["pawn_to_root"]   = t.PawnToRoot;
                data["root_to_relloc"] = t.RootToRelLoc;
                data["fvector_width"]  = t.FVectorWidth;
                data["pawn_to_cmc"]    = t.PawnToCmc;
                data["walk_speed_off"] = t.WalkSpeedOff;
                data["gravity_off"]    = t.GravityOff;
                data["jump_off"]       = t.JumpOff;
                data["ctrl_rot_off"]   = t.CtrlRotOff;
                data["ctrl_rot_size"]  = t.CtrlRotSize;
                data["pawn_to_controller"] = t.PawnToController;   // fly: reach ControlRotation
                data["move_mode_off"]  = t.MoveModeOff;            // fly: CMC.MovementMode
                data["velocity_off"]   = t.VelocityOff;            // fly: CMC.Velocity
                data["velocity_size"]  = t.VelocitySize;
                // Protection bits (bCanBeDamaged + any matched invincibility bool).
                std::vector<Solitar::ProtectBit> bits;
                json god = json::array();
                if (Solitar::ResolveProtectBits(bits) == 0) {
                    for (const auto& b : bits) {
                        json e;
                        e["name"]        = b.name;
                        e["byte_offset"] = b.byteOffset;
                        e["mask"]        = static_cast<int>(b.mask);
                        e["protect"]     = static_cast<int>(b.protect);
                        god.push_back(e);
                    }
                }
                data["god_bits"] = god;
            }
            return Renge::MakeResponse(id, data).dump();
        }

        if (cmd == Renge::CMD_TELEPORT_SAVE_MARKER) {
            int slot = IntOf(request, "slot", -1);
            int32_t code = Wirbel::SaveMarker(slot);
            Sein::Info("PIPE:cmd", "teleport_save_marker: slot=%d -> %d", slot, code);
            json data;
            data["code"] = code;
            data["slot"] = slot;
            if (code == 0) {
                Wirbel::Marker m{};
                if (Wirbel::GetMarker(slot, m) == 0) {
                    data["x"] = m.P.X;         data["y"] = m.P.Y;     data["z"] = m.P.Z;
                    data["pitch"] = m.P.Pitch; data["yaw"] = m.P.Yaw; data["roll"] = m.P.Roll;
                    data["map"] = m.MapName;
                    // [W2-MARKER-PARENTREL] ALWAYS sent: this reply has no 'source' key, so only
                    // a key present on a healthy save too lets the UI tell "healthy" from "an older DLL that never says".
                    data["parent_relative"] = m.ParentRelative;
                }
            }
            return Renge::MakeResponse(id, data).dump();
        }

        if (cmd == Renge::CMD_TELEPORT_RECALL_MARKER) {
            uint8_t tier = 0;
            int32_t code;
            json data;
            if (request.contains("x") && request.contains("y") && request.contains("z")) {
                // Explicit-pose variant (BugItGo interop): bypasses the marker
                // store and the map check. Rotation restored only when given.
                Wirbel::Pose p{};
                p.X = request.value("x", 0.0);
                p.Y = request.value("y", 0.0);
                p.Z = request.value("z", 0.0);
                bool hasRot = request.contains("pitch") || request.contains("yaw");
                p.Pitch = request.value("pitch", 0.0);
                p.Yaw   = request.value("yaw", 0.0);
                p.Roll  = request.value("roll", 0.0);
                // [PIPE-PER-PROCESS-2026-11-06] keep_undo leaves the process-wide "last" slot alone (the
                // MCP server sends it, so an AI's jump never replaces where the user's Recall last returns to).
                code = Wirbel::RecallExplicit(p, hasRot, &tier, request.value("keep_undo", false));
                Sein::Info("PIPE:cmd", "teleport_recall_marker: explicit -> %d", code);
            } else {
                int slot = IntOf(request, "slot", -1);
                bool force = request.value("force", false);
                code = Wirbel::RecallMarker(slot, force, &tier);
                Sein::Info("PIPE:cmd", "teleport_recall_marker: slot=%d force=%d -> %d",
                           slot, force ? 1 : 0, code);
                if (code == Wirbel::TP_ERR_MAP_MISMATCH) {
                    Wirbel::Marker m{};
                    if (Wirbel::GetMarker(slot, m) == 0)
                        data["markerMap"] = m.MapName;
                    char cur[Grimoire::TELEPORT_MAPNAME_CAP] = {};
                    if (Wirbel::GetCurrentMapName(cur, sizeof(cur)))
                        data["map"] = cur;
                }
            }
            data["code"] = code;
            data["tier"] = tier;
            return Renge::MakeResponse(id, data).dump();
        }

        if (cmd == Renge::CMD_TELEPORT_TO_CURSOR) {
            double zOffset = request.value("zOffset", Grimoire::TELEPORT_DEFAULT_ZOFFSET);
            int channel = IntOf(request, "channel", 0);
            bool fallbackCenter = request.value("fallbackCenter", true);
            Wirbel::Pose hit{};
            uint8_t tier = 0;
            bool usedCenter = false;
            int32_t code = Wirbel::TeleportToCursor(zOffset, channel, fallbackCenter,
                                                    &hit, &tier, &usedCenter);
            Sein::Info("PIPE:cmd", "teleport_to_cursor: z=%.1f ch=%d -> %d",
                       zOffset, channel, code);
            json data;
            data["code"] = code;
            data["tier"] = tier;
            data["usedCenter"] = usedCenter;
            if (code == 0) {
                data["hitX"] = hit.X;
                data["hitY"] = hit.Y;
                data["hitZ"] = hit.Z;
            }
            return Renge::MakeResponse(id, data).dump();
        }

        if (cmd == Renge::CMD_TELEPORT_GET_MARKERS) {
            json arr = json::array();
            for (int i = 0; i < Grimoire::TELEPORT_SLOTS; ++i) {
                Wirbel::Marker m{};
                json jm;
                jm["slot"] = i;
                if (Wirbel::GetMarker(i, m) == 0) {
                    jm["valid"] = true;
                    jm["x"] = m.P.X;         jm["y"] = m.P.Y;     jm["z"] = m.P.Z;
                    jm["pitch"] = m.P.Pitch; jm["yaw"] = m.P.Yaw; jm["roll"] = m.P.Roll;
                    jm["map"] = m.MapName;
                    if (m.ParentRelative) jm["parent_relative"] = true;      // [W2-MARKER-PARENTREL]
                } else {
                    jm["valid"] = false;
                }
                arr.push_back(jm);
            }
            // Append the system "last" slot as a sentinel entry (slot = -1) so
            // the UI refreshes it together with the real markers in one round
            // trip. It is auto-saved DLL-side before a jump (unless that pose is not
            // world coordinates, which leaves the previous one) and recalled
            // one-way (teleport_recall_last) — never user-saved/cleared.
            {
                Wirbel::Marker last{};
                json jl;
                jl["slot"] = -1;
                if (Wirbel::GetLast(last) == 0) {
                    jl["valid"] = true;
                    jl["x"] = last.P.X;         jl["y"] = last.P.Y;     jl["z"] = last.P.Z;
                    jl["pitch"] = last.P.Pitch; jl["yaw"] = last.P.Yaw; jl["roll"] = last.P.Roll;
                    jl["map"] = last.MapName;
                    if (last.ParentRelative) jl["parent_relative"] = true;   // [W2-MARKER-PARENTREL]
                } else {
                    jl["valid"] = false;
                }
                arr.push_back(jl);
            }
            json data;
            data["markers"] = arr;
            return Renge::MakeResponse(id, data).dump();
        }

        if (cmd == Renge::CMD_TELEPORT_RECALL_LAST) {
            uint8_t tier = 0;
            int32_t code = Wirbel::RecallLast(&tier);
            Sein::Info("PIPE:cmd", "teleport_recall_last -> %d", code);
            json data;
            data["code"] = code;
            data["tier"] = tier;
            return Renge::MakeResponse(id, data).dump();
        }

        if (cmd == Renge::CMD_TELEPORT_CLEAR_MARKER) {
            int slot = IntOf(request, "slot", -1);
            int32_t code = Wirbel::ClearMarker(slot);
            json data;
            data["code"] = code;
            data["slot"] = slot;
            return Renge::MakeResponse(id, data).dump();
        }

        if (cmd == Renge::CMD_TELEPORT_GET_POV) {
            Wirbel::Pov pov{};
            int32_t code = Wirbel::GetPov(pov);
            json data;
            data["code"] = code;
            if (code == 0) {
                data["camX"] = pov.Cam.X;     data["camY"] = pov.Cam.Y;   data["camZ"] = pov.Cam.Z;
                data["pitch"] = pov.Cam.Pitch; data["yaw"] = pov.Cam.Yaw; data["roll"] = pov.Cam.Roll;
                data["fov"] = pov.Fov;
                data["hasPawn"] = pov.HasPawn;
                if (pov.HasPawn) {
                    data["pawnX"] = pov.Pawn.X; data["pawnY"] = pov.Pawn.Y; data["pawnZ"] = pov.Pawn.Z;
                }
                data["source"] = (pov.Source == 1) ? "raw" : "invoke";
                // "Locate in GWorld" for the cached POV fields (camera manager +
                // CameraCachePrivate.POV.Location / .FOV offsets).
                if (pov.CamOwnerAddr) {
                    data["cam_owner_addr"] = Renge::AddrToStr(pov.CamOwnerAddr);
                    // Full drillable struct path from the camera manager so the Live
                    // Walker can drill CameraCachePrivate → POV → leaf (the field is
                    // nested two struct levels deep, not a direct field).
                    if (pov.CamLocFieldOffset >= 0) {
                        data["cam_loc_field_offset"] = pov.CamLocFieldOffset;
                        data["cam_loc_field_name"]   = "CameraCachePrivate.POV.Location";
                    }
                    if (pov.CamRotFieldOffset >= 0) {
                        data["cam_rot_field_offset"] = pov.CamRotFieldOffset;
                        data["cam_rot_field_name"]   = "CameraCachePrivate.POV.Rotation";
                    }
                    if (pov.CamFovFieldOffset >= 0) {
                        data["cam_fov_field_offset"] = pov.CamFovFieldOffset;
                        data["cam_fov_field_name"]   = "CameraCachePrivate.POV.FOV";
                    }
                }
            }
            return Renge::MakeResponse(id, data).dump();
        }

        if (cmd == Renge::CMD_TELEPORT_RELATIVE) {
            double distance = request.value("distance", 0.0);
            bool horizontalOnly = request.value("horizontal", true);
            Wirbel::Pose p{};
            uint8_t tier = 0;
            bool landingKnown = true;
            int32_t code = Wirbel::TeleportRelative(distance, horizontalOnly, p, &tier,
                                                    &landingKnown);
            Sein::Info("PIPE:cmd", "teleport_relative: d=%.1f horiz=%d -> %d",
                       distance, horizontalOnly ? 1 : 0, code);
            json data;
            data["code"] = code;
            data["tier"] = tier;
            // Publish the landing ONLY when it was actually observed: a failed re-read
            // must not arrive as (0,0,0) and overwrite the panel's live readout.
            if (code == 0 && landingKnown) {
                data["x"] = p.X;         data["y"] = p.Y;     data["z"] = p.Z;
                data["pitch"] = p.Pitch; data["yaw"] = p.Yaw; data["roll"] = p.Roll;
            } else if (code == 0) {
                data["landing_unknown"] = true;   // [TPREL-ZEROPOSE-2026-09-10]
            }
            return Renge::MakeResponse(id, data).dump();
        }

        if (cmd == Renge::CMD_SET_MOUSE_CURSOR) {
            bool show = request.value("show", true);
            bool state = false;
            int32_t code = Wirbel::SetMouseCursor(show, &state);
            Sein::Info("PIPE:cmd", "set_mouse_cursor: show=%d -> %d (state=%d)",
                       show ? 1 : 0, code, state ? 1 : 0);
            json data;
            data["code"] = code;
            data["state"] = state;
            return Renge::MakeResponse(id, data).dump();
        }

        if (cmd == Renge::CMD_GET_MOUSE_CURSOR) {
            bool state = false;
            int32_t code = Wirbel::GetMouseCursor(&state);
            json data;
            data["code"] = code;
            if (code == 0) data["state"] = state;
            return Renge::MakeResponse(id, data).dump();
        }

        return Renge::MakeError(id, "Unknown command: " + cmd).dump();

    } catch (const BadRequest& e) {
        return Renge::MakeError(id, e.what()).dump(-1, ' ', false, json::error_handler_t::replace);
    } catch (const std::exception& e) {
        Sein::Error("PIPE:cmd", "PipeServer: Exception in command '%s': %s", cmd.c_str(), e.what());
        // Replaced where it is not UTF-8: a Windows error's text is in the PC's own code page, and a throw from here
        // would end the connection.
        return Renge::MakeError(id, std::string("Internal error: ") + e.what())
            .dump(-1, ' ', false, json::error_handler_t::replace);
    } catch (...) {
        // Non-std::exception throw would otherwise escape to AcceptLoop ->
        // std::terminate. Cheap insurance against a game crash.
        Sein::Error("PIPE:cmd", "PipeServer: Non-standard exception in command '%s'", cmd.c_str());
        return Renge::MakeError(id, "Internal error (non-standard exception)").dump();
    }
}

// ============================================================
// RunScan — Background thread for initial scan (trigger_scan)
// ============================================================
bool Fern::RunScan() {
    // The job runs this guarded -- UE5_Init allocates heavily against a live game, and a throw must still end the job,
    // or the UI waits on a scan that is never coming -- and bound to its own cancel token.
    Sein::Info("PIPE:scan", "RunScan: started");
    const bool ok = UE5_Init();
    Sein::Info("PIPE:scan", "RunScan: finished (%s)", ok ? "initialized" : "not initialized: cancelled");
    return ok;
}

// ============================================================
// RunRescanBody — the Extra Scan job's work: aggressive pointer recovery
// ============================================================
// Runs guarded (Genau's Extra Scan allocates against a live process) and bound to the job's own cancel token.
void Fern::RunRescanBody(bool scanGObjects, bool scanGWorld, bool replace, uintptr_t avoid, size_t maxCandidates) {
    Sein::Info("PIPE:rescan", "RunRescan: started (GObjects=%d, GWorld=%d)%s",
                 scanGObjects, scanGWorld, replace ? " -- replacing a GObjects that reads no objects" : "");
    {
        std::lock_guard<std::mutex> lock(m_rescan.statusMutex);
        m_rescan.result.replace       = replace;
        m_rescan.result.gobjectsAvoid = avoid;
        m_rescan.result.cancelled     = true;   // until it has looked everywhere: a throw leaves it so
    }

    if (scanGObjects) {
        m_rescan.phase.store(1);
        {
            std::lock_guard<std::mutex> lock(m_rescan.statusMutex);
            m_rescan.statusText = "Scanning GObjects (.data heuristic)...";
        }

        // A fill keeps the first hit; [RESCAN-DECOY-REINIT] a replace collects past it, never offering the published
        // GObjects, for apply_rescan to choose among.
        std::vector<uintptr_t> candidates;
        if (replace) {
            Genau::ExtraScanGObjectsCandidates(avoid, maxCandidates, candidates);
        } else {
            const uintptr_t result = Genau::ExtraScanGObjects();
            if (result) candidates.push_back(result);
        }
        if (!candidates.empty()) {
            {
                std::lock_guard<std::mutex> lock(m_rescan.statusMutex);
                m_rescan.result.gobjects       = candidates.front();
                m_rescan.result.gobjectsMethod = "data_heuristic";
                m_rescan.result.gobjectsCandidates = candidates;
            }
            Sein::Info("PIPE:rescan", "RunRescan: GObjects found at 0x%llX%s",
                         static_cast<unsigned long long>(candidates.front()),
                         replace ? (" (" + std::to_string(candidates.size()) + " candidate(s))").c_str() : "");
        } else {
            Sein::Info("PIPE:rescan", "RunRescan: GObjects not found");
        }
    }

    if (scanGWorld) {
        m_rescan.phase.store(2);
        {
            std::lock_guard<std::mutex> lock(m_rescan.statusMutex);
            m_rescan.statusText = "Scanning GWorld (instance scan)...";
        }

        uintptr_t result = Genau::ExtraScanGWorld();
        if (result) {
            {
                std::lock_guard<std::mutex> lock(m_rescan.statusMutex);
                m_rescan.result.gworld       = result;
                m_rescan.result.gworldMethod = "instance_scan";
            }
            Sein::Info("PIPE:rescan", "RunRescan: GWorld found at 0x%llX",
                         static_cast<unsigned long long>(result));
        } else {
            Sein::Info("PIPE:rescan", "RunRescan: GWorld not found");
        }
    }

    // Bound to the job's own token, Requested() here means Stop or shutdown -- never another client's cancel. A sweep
    // cut short by it found nothing because it stopped looking, which "not found" would misreport.
    const bool cancelled = Tot::Requested();
    RescanResult summary;
    {
        std::lock_guard<std::mutex> lock(m_rescan.statusMutex);
        m_rescan.result.cancelled = cancelled;
        m_rescan.statusText = cancelled ? "Cancelled" : "Complete";
        summary = m_rescan.result;
    }
    m_rescan.phase.store(3);

    Sein::Info("PIPE:rescan", "RunRescan: finished (foundGObj=0x%llX, foundGWld=0x%llX%s)",
                 static_cast<unsigned long long>(summary.gobjects),
                 static_cast<unsigned long long>(summary.gworld), cancelled ? ", cancelled" : "");
}

std::string Fern::StartWatch(const std::shared_ptr<Connection>& conn, uintptr_t addr, uint32_t size, uint32_t interval_ms) {
    const Kanne::WatchKey key{conn->seq, addr};
    auto entry = std::make_unique<WatchEntry>();
    entry->addr        = addr;
    entry->size        = size;
    entry->interval_ms = interval_ms;
    entry->slot        = std::make_shared<Kanne::WatchSlot>();
    std::unique_ptr<WatchEntry> replaced;
    {
        // One lock decides and replaces. A StopWatch-then-relock would let a second watch land in between, and the
        // assignment would then destroy it while its thread ran.
        std::lock_guard<std::mutex> lock(m_watchMutex);
        // StopAllWatches runs after Stop clears m_running, under this lock: a watch past it would be joined by nobody.
        if (!m_running.load()) return "the pipe server is stopping";
        if (m_watches.find(key) == m_watches.end()) {
            if (Kanne::CountOwned(m_watches, conn->seq) >= static_cast<size_t>(Grimoire::PIPE_WATCH_MAX_PER_CONNECTION))
                return "too many watches on this connection (at most "
                       + std::to_string(Grimoire::PIPE_WATCH_MAX_PER_CONNECTION) + ")";
            if (m_watches.size() >= static_cast<size_t>(Grimoire::PIPE_WATCH_MAX_TOTAL))
                return "too many watches in this game (at most " + std::to_string(Grimoire::PIPE_WATCH_MAX_TOTAL) + ")";
        }
        // The map slot before the thread: a throw after the thread started (an insert's allocation) would leave
        // it detached, sampling for the life of the process. Nobody sees an empty slot: every
        // reader of m_watches holds this lock.
        auto [slotIt, fresh] = m_watches.try_emplace(key);
        // The thread holds the slot and copies of what it reads -- nothing of this entry, this server or the
        // connection -- so a lost entry or a departed connection can never be read through it.
        std::shared_ptr<Kanne::WatchSlot> slot = entry->slot;
        try {
        entry->watchThread = std::thread([slot, addr, size, interval_ms]() {
          // It allocates on every read (the slot's copy of the sample); a bad_alloc out of a thread proc terminates
          // the game.
          Routine::RunThreadGuarded("PipeServer: watch", [&] {
            std::vector<uint8_t> buf(size);
            do {
                if (Macht::ReadBytesSafe(addr, buf.data(), size))
                    slot->Publish(buf.data(), buf.size(), std::chrono::duration_cast<std::chrono::milliseconds>(
                        std::chrono::system_clock::now().time_since_epoch()).count());
            } while (slot->WaitInterval(std::chrono::milliseconds(interval_ms)));
          });
        });
        } catch (...) {
            if (fresh) m_watches.erase(slotIt);   // no thread started: give the slot back
            throw;
        }
        replaced = std::move(slotIt->second);   // empty for a fresh key
        slotIt->second = std::move(entry);
    }
    if (replaced) JoinWatch(*replaced);
    Sein::Info("PIPE:watch", "PipeServer: Watch started on 0x%llX (size=%u, interval=%ums, connection #%llu)",
               static_cast<unsigned long long>(addr), size, interval_ms, static_cast<unsigned long long>(conn->seq));
    return {};
}

void Fern::JoinWatch(WatchEntry& entry) {
    if (entry.slot) entry.slot->RequestStop();
    if (entry.watchThread.joinable()) entry.watchThread.join();
}

void Fern::FlushWatchEvents(Connection& conn) {
    std::vector<std::pair<uintptr_t, std::shared_ptr<Kanne::WatchSlot>>> mine;
    {
        std::lock_guard<std::mutex> lock(m_watchMutex);
        for (const auto& kv : m_watches)
            if (kv.first.connSeq == conn.seq) mine.emplace_back(kv.second->addr, kv.second->slot);
    }
    Kanne::WatchSlot::Sample s;
    for (const auto& [addr, slot] : mine) {
        if (!slot->TakeLatest(s)) continue;
        json data;
        data["addr"]      = Renge::AddrToStr(addr);
        data["bytes"]     = Renge::BytesToHex(s.bytes.data(), s.bytes.size());
        data["timestamp"] = s.timestampMs;   // when it was read
        // Additive: how many reads this event stands for. Only the latest is sent, because a sample can go out only
        // when its client sends a command (Kanne.h).
        data["samples"]   = s.samples;
        if (!WriteLine(conn, Renge::MakeEvent(Renge::EVT_WATCH, data).dump())) return;
    }
}

// Stop + join every watch a connection registered. Called in that connection's cleanup. Every thread is told to stop
// before the first join, so they wind down together.
void Fern::StopWatchesForConnection(uint64_t connSeq) {
    std::vector<std::unique_ptr<WatchEntry>> toJoin;
    {
        std::lock_guard<std::mutex> lock(m_watchMutex);
        for (auto it = m_watches.begin(); it != m_watches.end(); ) {
            if (it->first.connSeq == connSeq) {
                it->second->slot->RequestStop();
                toJoin.push_back(std::move(it->second));
                it = m_watches.erase(it);
            } else {
                ++it;
            }
        }
    }
    for (auto& entry : toJoin) JoinWatch(*entry);
}

bool Fern::StopWatch(uint64_t connSeq, uintptr_t addr) {
    // Joined outside m_watchMutex: every connection's FlushWatchEvents takes it once per command.
    std::unique_ptr<WatchEntry> entry;
    {
        std::lock_guard<std::mutex> lock(m_watchMutex);
        auto it = m_watches.find(Kanne::WatchKey{connSeq, addr});
        if (it == m_watches.end()) return false;
        entry = std::move(it->second);
        m_watches.erase(it);
    }
    JoinWatch(*entry);
    Sein::Info("PIPE:watch", "PipeServer: Watch stopped on 0x%llX (connection #%llu)",
               static_cast<unsigned long long>(addr), static_cast<unsigned long long>(connSeq));
    return true;
}

void Fern::StopAllWatches() {
    std::vector<std::unique_ptr<WatchEntry>> toJoin;
    {
        std::lock_guard<std::mutex> lock(m_watchMutex);
        toJoin.reserve(m_watches.size());
        for (auto& kv : m_watches) {
            kv.second->slot->RequestStop();
            toJoin.push_back(std::move(kv.second));
        }
        m_watches.clear();
    }
    for (auto& entry : toJoin) JoinWatch(*entry);
}
