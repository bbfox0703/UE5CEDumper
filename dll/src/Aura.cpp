// ============================================================
// Aura — 斷頭台的阿烏拉 (服從之秤 — Obedience Scale)
// ObjectArray: FUObjectArray slot enumeration and validation
// ============================================================

#include "Aura.h"
#include "Macht.h"
#define LOG_CAT "OARR"
#include "Sein.h"
#include "Grimoire.h"
#include "Serie.h"

// kMaxPlausibleInvocationListNum lives in Aura.h, with its rationale, so
// IsBoundInvocationListHeader -- the predicate dll_helpers_test pins -- shares the
// one copy.

#include "Ubel.h"
#include "Genau.h"
#include "Denken.h"
#include "Phrase.h"
#include "Tot.h"
#include "Lineal.h"   // UE5.7+ packed FUObjectItem reconstruction (Reconstruct + consts)
#include "Orden.h"    // Multi-value group scan: source-agnostic SDR matcher (MatchGroup)

// Defined in Frieren.cpp — cached UE version for layout branching
extern uint32_t g_cachedUEVersion;

#include <algorithm>
#include <atomic>
#include <cctype>
#include <chrono>
#include <climits>
#include <cstring>
#include <deque>
#include <mutex>
#include <set>
#include <thread>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace Aura {

// Deterministic per-object cap on total container elements visited during a deep
// leaf walk (blow-up guard). Shared by the value-scan, group-scan and snapshot
// deep descents so they stay in lockstep (see native-c / snapshot specs).
static constexpr int64_t kDeepWalkMaxTotalElems = 50000;

// The time one object's containers may take in a snapshot: a backstop for elements that are each slow to read, far past
// what the count above costs. A variable so a test can have the count decide, or the time.
static std::chrono::milliseconds g_snapshotObjectBackstop{ 750 };

// Where the search for native members of an object ends: at the end of its class's reflected region, which every one of
// them lies below. A size past 64 KB is cut there (a packed or damaged layout), and one that does not even cover the
// UObject header (none was read) gives a window of 1 KB.
static int32_t NativeWindowEnd(const ClassInfo& ci, int32_t headerEnd) {
    constexpr int32_t kSanity   = 0x10000;
    constexpr int32_t kFallback = 0x400;
    return ci.PropertiesSize > headerEnd ? (std::min)(ci.PropertiesSize, kSanity) : headerEnd + kFallback;
}

// FUObjectArray layout offsets (auto-detected)
struct ArrayLayout {
    int32_t objectsOffset;    // FUObjectItem** Objects
    int32_t maxElementsOffset;
    int32_t numElementsOffset;
    int32_t maxChunksOffset;
    int32_t numChunksOffset;
};

static uintptr_t  s_arrayAddr = 0;
static ArrayLayout s_layout = { 0x00, 0x10, 0x14, 0x18, 0x1C }; // Default layout
static int         s_itemSize = 16;  // FUObjectItem stride (auto-detected: 16 or 24)
// Within-item byte offset of the UObject* field inside an FUObjectItem.
//   +0x00 — classic FUObjectItem (UE4.x .. UE5.6): Object* is the first field.
//   +0x08 — UE5.7+ reordered item: int64 FlagsAndRefCount moved to item+0x00,
//           pushing UObject* to +0x08 (verified vs EpicGames/UnrealEngine 5.7.0-release
//           source). Auto-detected in DetectItemSize; mirrors Dumper-7's
//           FUObjectItemInitialOffset. Applied by GetByIndex / ProbeStride / GetSerialNumber.
static int         s_itemObjOffset = 0;
static bool        s_isFlat   = false; // true = non-chunked flat array (some UE4 builds)

// What DetectLayout concluded about flatness, kept SEPARATE from s_isFlat.
//
// s_isFlat is working state: DetectItemSize resets it to false at the top of every
// object-pointer-offset pass so each pass re-derives flatness independently. That reset sits
// one line above the DetectStrideForCurrentObjOffset call, so anything the preset concluded is
// already gone by the time the stride probes run. This variable survives it and is the honest
// answer to "did a flat PRESET win", which is stronger evidence than any probe heuristic.
static bool        s_presetIsFlat = false;

// Preset-bound FUObjectItem hint latched by DetectLayout (see LayoutPreset::itemHint).
// stride 0 = no hint, sweep as usual. Consumed by DetectItemSize as a first, preset-gated
// probe that never enters the shared stride candidate list.
static int         s_hintItemStride = 0;
static int         s_hintItemObjOff = 0;

// Within-item layout mode. Classic / Unpacked57 both read the UObject* directly at
// item+s_itemObjOffset (0x00 / 0x08). Packed57 (UE5.7+ UE_ENABLE_FUOBJECT_ITEM_PACKING)
// must RECONSTRUCT the pointer from two split fields — see Lineal.h. Packed57 is a
// last-resort, auto-detected ONLY when both direct modes fail (see DetectItemSize), and
// is *** UNVERIFIED *** (no shipping game uses it yet). Process-lifetime constant after
// Init() → the GetByIndex Packed57 branch is perfectly predicted on the hot path.
static Lineal::ItemLayoutMode s_layoutMode = Lineal::ItemLayoutMode::Classic;
// [W4-STRIDE-TENTATIVE] How DetectItemSize arrived at s_itemSize -- see Aura.h's GetItemDetect. Published, not only
// logged; reset at the ENTRY of every detection run.
static const char* s_itemDetect          = "undetected";
static int         s_itemDetectValidated = 0;
// How many items the winning pass PROBED: 200 in P1, 100 in a deep phase. The badge divides by it, so it is that pass's
// own count, never the budget constant. [W4-STRIDE-TENTATIVE]
static int         s_itemDetectProbes    = 0;
// Calibratable packed reconstruction constants. ⭐ The defaults are DERIVED from the vendored
// UE 5.7 source, not assumed — alignBits 3 and ptrMask 0x3FFF are read out of
// UObjectArray.h:84-88 plus ObjectMacros.h:705; Lineal.h's header carries the line-by-line
// citations. Still overridable at runtime via SetPackedConsts / the set_packed_consts pipe
// command, because what remains unverified is whether any SHIPPING game uses this layout at
// all — not the arithmetic.
static Lineal::PackedConsts   s_packedConsts;
// SerialNumber offset under packing. Also derived, not best-effort: the packed struct is
// FlagsAndRefCount@+0x00, ObjectPtrLow@+0x08, SerialNumber@+0x0C (UObjectArray.h:55/75/92).
static int         s_packedSerialOff = 0x0C;

// Decryption hook for encrypted GObjects pointers.
// Default nullptr = identity (zero overhead — no indirect call on hot path).
// Set by SetDecryptFunc() from CE Lua export before Init().
static Aura::DecryptFunc s_decryptFunc = nullptr;

void Aura::SetDecryptFunc(DecryptFunc func) {
    s_decryptFunc = func;
    LOG_INFO("ObjectArray: Custom decryption function %s",
             func ? "SET" : "CLEARED (identity)");
}

// ============================================================
// Parallel GObjects-walk infrastructure
// ============================================================
//
// The value/reference/container scans below all walk the entire GObjects
// array (object-by-object, reading structured properties). On large games
// (1M+ objects, multi-GB heap) this single-threaded walk is the wall-clock
// floor. Because the walk is READ-ONLY against game memory + init-time
// constants (FNamePool offsets, g_cachedUEVersion, the FUObjectArray layout),
// it parallelizes cleanly: partition the index range into contiguous chunks,
// give each thread its own caches + result buffer, then merge in chunk order
// so the global result stays ascending-index ordered (matching the serial
// semantics exactly). Mirrors the discrete dumper's RunParallelScan design
// (discrete's own docs: Memory-Scanning-Internals.md §16, not in this repo).
namespace {

// Threads one GObjects walk may use, from the CPU's shape. `coreClasses`: one EfficiencyClass per PHYSICAL core
// (empty when the topology could not be read); `logical`: logical processors.
//
// [PIPE-PER-PROCESS-2026-11-06] The physical PERFORMANCE cores less 2, at least 1, at most 16. Physical, not logical:
// SMT siblings share a core, and a hybrid CPU's E-cores are not full cores. The game's own threads and background
// programs run meanwhile; threads beyond the cores only switch context more often.
//   * Performance cores: those with the highest EfficiencyClass. A CPU without hybrid cores reports one class for all;
//     an Intel with its E-cores disabled has only P-cores left.
//   * Less 2: the game's main and render threads keep a core each.
//   * Never more than logical processors less 2: a sanity bound for a topology that reads oddly.
//   * Topology unread: 2-way SMT assumed, so half the logical processors.
int ThreadsForCpu(const std::vector<uint8_t>& coreClasses, unsigned logical) {
    int pcores = 0;
    if (!coreClasses.empty()) {
        const uint8_t top = *std::max_element(coreClasses.begin(), coreClasses.end());
        pcores = static_cast<int>(std::count(coreClasses.begin(), coreClasses.end(), top));
    } else {
        pcores = static_cast<int>(logical / 2);
    }
    int n = pcores - 2;
    const int logicalBound = static_cast<int>(logical) - 2;
    if (n > logicalBound) n = logicalBound;
    if (n > 16) n = 16;
    if (n < 1)  n = 1;
    return n;
}

// One EfficiencyClass per physical core (RelationProcessorCore), across every processor group; empty on failure.
std::vector<uint8_t> CpuCoreClasses() {
    std::vector<uint8_t> classes;
    DWORD len = 0;
    GetLogicalProcessorInformationEx(RelationProcessorCore, nullptr, &len);
    if (GetLastError() != ERROR_INSUFFICIENT_BUFFER || len == 0) return classes;
    std::vector<uint8_t> buf(len);
    auto* first = reinterpret_cast<SYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX*>(buf.data());
    if (!GetLogicalProcessorInformationEx(RelationProcessorCore, first, &len)) return classes;
    for (DWORD off = 0; off + sizeof(LOGICAL_PROCESSOR_RELATIONSHIP) + sizeof(DWORD) <= len;) {
        auto* e = reinterpret_cast<SYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX*>(buf.data() + off);
        if (e->Size == 0) break;
        if (e->Relationship == RelationProcessorCore) classes.push_back(e->Processor.EfficiencyClass);
        off += e->Size;
    }
    return classes;
}

// Threads for a GObjects walk of `workItems` objects: ThreadsForCpu for this machine. Tiny arrays stay
// single-threaded (thread spawn cost would dominate).
int ScanThreadCount(int32_t workItems) {
    if (workItems < 8192) return 1;
    // The CPU does not change under a running game: read it once.
    static const int n = [] {
        const std::vector<uint8_t> classes = CpuCoreClasses();
        const unsigned logical = std::thread::hardware_concurrency();
        const int threads = ThreadsForCpu(classes, logical);
        int pcores = 0;
        if (!classes.empty()) {
            const uint8_t top = *std::max_element(classes.begin(), classes.end());
            pcores = static_cast<int>(std::count(classes.begin(), classes.end(), top));
        }
        LOG_INFO("Aura: a GObjects walk uses up to %d threads -- %d performance of %zu physical cores, %u logical "
                 "processors%s; 2 cores kept for the game", threads, pcores, classes.size(), logical,
                 classes.empty() ? " (topology unread: half the logical processors assumed)" : "");
        return threads;
    }();
    return n;
}

// [PIPE-PER-PROCESS-2026-11-06] The extra worker threads of every GObjects walk running at once, drawn from
// one budget for the whole process.
//
// Why: the pipe takes 6 clients, so several heavy commands can walk GObjects at once. Without a limit across walks,
// k walks would put k times ScanThreadCount() - 1 workers in the game, and ScanThreadCount's "cores - 2" headroom holds
// for one walk only. With the budget, the workers of all walks together never exceed what one walk alone spawns.
// (Each walk also runs one chunk on its own thread, the connection's.)
//
// A walk takes what is free and never waits for more: waiting would hold a connection's command behind another
// connection's, and a walk on fewer threads finishes anyway. A walk that finds the budget spent runs serially on its
// own thread, as Value Search's parallel toggle does when it is off. Not a gate allowing one heavy command at a time:
// the DLL keeps no list of which commands are heavy, and one would drift.
class WorkerBudget {
public:
    explicit WorkerBudget(int capacity) : capacity_(capacity < 0 ? 0 : capacity) {}
    WorkerBudget(const WorkerBudget&) = delete;
    WorkerBudget& operator=(const WorkerBudget&) = delete;

    // Up to `want` workers, as many as are free; 0 when none are. Never blocks.
    int Acquire(int want) noexcept { return Take(want, false); }

    // Background work (BackgroundWalkScope): up to `want`, but never more than half of what is free, rounded down, so
    // a walk started after it still finds the other half. With one worker free it takes none and runs on its own thread.
    int AcquireShare(int want) noexcept { return Take(want, true); }

    void Release(int n) noexcept {
        if (n > 0) inUse_.fetch_sub(n, std::memory_order_acq_rel);
    }
    int InUse() const noexcept { return inUse_.load(std::memory_order_acquire); }
    int Capacity() const noexcept { return capacity_; }

private:
    int Take(int want, bool half) noexcept {
        if (want <= 0) return 0;
        int cur = inUse_.load(std::memory_order_acquire);
        for (;;) {
            const int free = capacity_ - cur;
            const int room = half ? free / 2 : free;
            const int grant = room <= 0 ? 0 : (want < room ? want : room);
            if (grant == 0) return 0;
            if (inUse_.compare_exchange_weak(cur, cur + grant, std::memory_order_acq_rel, std::memory_order_acquire))
                return grant;
        }
    }

    const int capacity_;
    std::atomic<int> inUse_{0};
};

// A share of a WorkerBudget, returned when the walk that took it ends. A background walk takes a half share
// (WorkerBudget::AcquireShare).
class WorkerLease {
public:
    WorkerLease(WorkerBudget& budget, int want, bool background = false)
        : budget_(budget), granted_(background ? budget.AcquireShare(want) : budget.Acquire(want)) {}
    ~WorkerLease() { budget_.Release(granted_); }
    WorkerLease(const WorkerLease&) = delete;
    WorkerLease& operator=(const WorkerLease&) = delete;
    int Granted() const noexcept { return granted_; }

private:
    WorkerBudget& budget_;
    const int     granted_;
};

// Whether the walk about to start on this thread is background work: set by Aura::BackgroundWalkScope, defined below
// this anonymous namespace (a member of Aura cannot be defined inside it).
thread_local bool t_backgroundWalk = false;

// The process's budget: what one walk alone may spawn beyond its own thread.
WorkerBudget& ScanWorkerBudget() {
    static WorkerBudget budget(ScanThreadCount(INT32_MAX) - 1);
    return budget;
}

// Partition [0, count) into `nthreads` contiguous ascending ranges and run
// body(tid, beginIdx, endIdx) on each. Chunk 0 runs inline on the calling
// thread; the rest run on spawned std::threads which are joined before
// return. Ascending, non-overlapping ranges mean a per-thread result merge
// in tid order reproduces the serial ascending-index ordering.
template <typename BodyFn>
void ParallelIndexRanges(int32_t count, int nthreads, BodyFn&& body) {
    if (count <= 0) return;

    // A worker body must never let an exception escape: an exception leaving a
    // std::thread callable — or an un-joined joinable thread during stack
    // unwinding — calls std::terminate, which would crash the host game. This
    // catch is that guard and must stay.
    // ⛔ The outcome is NOT "like a deadline hit": this handler sets NO flag and has
    // none in scope, so on its own a dropped chunk merges its partial results and the
    // run reports COMPLETE. What a dropped chunk MEANS is the caller's call —
    // ParallelGObjectsScan owns the atomics and records it there.
    auto runChunk = [&body](int tid, int32_t b, int32_t e) {
        try {
            body(tid, b, e);
        } catch (...) {
            LOG_WARN("ParallelIndexRanges: worker tid=%d [%d,%d) threw — dropping chunk",
                     tid, b, e);
        }
    };

    if (nthreads <= 1) { runChunk(0, 0, count); return; }

    // 64-bit chunk math so a corrupted/huge object count can't overflow the
    // int32 multiply when computing a high thread's start offset.
    const int64_t chunk = (static_cast<int64_t>(count) + nthreads - 1) / nthreads;
    std::vector<std::thread> pool;
    pool.reserve(static_cast<size_t>(nthreads) - 1);
    // Workers inherit NEITHER the caller's connection binding nor its cancel immunity --
    // thread_locals do not propagate -- so chunk 0 (which runs inline on the caller) and
    // chunks 1..N-1 would answer Tot::Requested() differently. That split is not academic:
    // it is the heavy-scan half of [MULTIPIPE-CANCEL-2026-09-07]. Without this, the caller's
    // client leaving stops the caller's own chunk while every worker scans on to the end --
    // and ScanThreadCount picks the parallel path for every real game (>= 8192 objects),
    // i.e. for exactly the scans that matter.
    // ⭐ Safe to pass the raw pointer: this function JOINS the pool below, so the caller's
    // binding strictly outlives every worker. See Tot::CancelContextScope's warning for
    // why the same trick is NOT valid for a thread that outlives its starter.
    const Tot::CancelContext cancelCtx = Tot::CaptureCancelContext();
    for (int t = 1; t < nthreads; ++t) {
        const int64_t b = static_cast<int64_t>(t) * chunk;
        if (b >= count) break;
        const int32_t bi = static_cast<int32_t>(b);
        const int32_t ei = static_cast<int32_t>(std::min<int64_t>(b + chunk, count));
        pool.emplace_back([&runChunk, &cancelCtx, t, bi, ei]() {
            Tot::CancelContextScope adopt(cancelCtx);
            runChunk(t, bi, ei);
        });
    }
    runChunk(0, 0, static_cast<int32_t>(std::min<int64_t>(chunk, count)));  // chunk 0 inline
    for (auto& th : pool) th.join();
}

// Result of a ParallelGObjectsScan run. `perThread` is exposed so callers can
// fold their own per-thread stat fields (counters, sets) after the run;
// `deadlineHit` is the post-join load of the shared flag; `nthreads` is how many
// threads the walk ran on: ScanThreadCount's pick, less what the process-wide
// WorkerBudget could not lend (for logging).
template <typename PerThreadT>
struct ParallelScanResult {
    std::vector<PerThreadT> perThread;
    int                     nthreads    = 1;
    bool                    deadlineHit = false;
    // A chunk THREW: its index sub-range was never walked. Distinct from deadlineHit,
    // which means "we stopped on purpose" — but identical in what it does to the
    // ANSWER, which is why every reporting site folds them with incomplete().
    bool                    workerFaulted = false;

    /// The results do not cover the whole pool, for either reason. Report sites want
    /// this; the two flags are only told apart in logs and in the one site that
    /// deliberately masks a deadline.
    bool incomplete() const { return deadlineHit || workerFaulted; }
};

// Run a parallel GObjects walk: up to ScanThreadCount(count) threads (this one,
// plus workers leased from the process-wide WorkerBudget) over contiguous
// ascending index ranges, each writing into its own PerThreadT.
// `body(tr, beginIdx, endIdx, deadlineHit)` is the per-thread loop — it owns the
// per-object work, the per-thread local maxResults cap, and the deadline check
// (call deadlineHit.store(true) to signal siblings to stop). This factors out
// the nthreads / perThread-vector / atomic-deadline / ParallelIndexRanges
// boilerplate the three scans shared. The per-thread result-vector merge is left
// to the caller (via ConcatTruncate) because the element type differs per scan.
// After join, returns {perThread (moved), nthreads, deadlineHit.load()}.
template <typename PerThreadT, typename BodyFn>
ParallelScanResult<PerThreadT> ParallelGObjectsScan(int32_t count, BodyFn&& body, int maxThreads = 0) {
    int nthreads = ScanThreadCount(count);
    // maxThreads > 0 caps the auto-picked worker count. A caller passes 1 to
    // force a fully serial walk (the body runs inline on the calling thread, no
    // std::threads spawned) — used by Value Search's "parallel" toggle when the
    // user turns it off, so concurrent cross-thread memory reads can't trip a
    // game's anti-tamper. 0 = no cap (use whatever ScanThreadCount picked).
    if (maxThreads > 0 && nthreads > maxThreads) nthreads = maxThreads;
    // The workers beyond this thread come from the process-wide budget (WorkerBudget), held until this walk returns.
    const int wanted = nthreads;
    const bool background = t_backgroundWalk;
    WorkerLease lease(ScanWorkerBudget(), nthreads - 1, background);
    nthreads = 1 + lease.Granted();
    if (nthreads < wanted) {
        LOG_INFO("ParallelGObjectsScan: %d of %d threads -- %s of the %d-worker budget", nthreads, wanted,
                 background ? "a background walk takes at most half of what is free"
                            : "other walks running now hold the rest", ScanWorkerBudget().Capacity());
    }
    std::vector<PerThreadT> perThread(static_cast<size_t>(std::max(1, nthreads)));
    std::atomic<bool> deadlineHit{false};
    std::atomic<bool> workerFaulted{false};

    // Cooperative cancellation. For the PARALLEL path a short-lived watcher
    // flips the shared deadline flag on cancel (client disconnect via Fern's
    // monitor, or shutdown) so every worker bails at its next stride check —
    // 50ms granularity, exits as soon as the run finishes. For the SERIAL path
    // (nthreads == 1, the Value Search "parallel" toggle OFF) we deliberately
    // spawn NO thread: anti-tamper games turn parallel off precisely to avoid
    // extra thread creation, and an anti-cheat that hooks thread creation would
    // otherwise still see this watcher. The bodies poll Tot::Requested()
    // directly at their stride checks, so serial scans still cancel promptly.
    std::atomic<bool> scanDone{false};
    std::thread cancelWatcher;
    // Same inheritance problem as the workers, and worse here: this watcher is the
    // parallel path's ONLY bridge from "a client went away" to deadlineHit, so an
    // unadopted watcher never sees this scan's client leave, and the scan runs on to its
    // deadline. Joined below, so the raw pointer is safe.
    const Tot::CancelContext watcherCtx = Tot::CaptureCancelContext();
    if (nthreads > 1) {
        cancelWatcher = std::thread([&] {
            Tot::CancelContextScope adopt(watcherCtx);
            while (!scanDone.load(std::memory_order_relaxed)) {
                if (Tot::Requested()) {
                    deadlineHit.store(true, std::memory_order_relaxed);
                    return;
                }
                std::this_thread::sleep_for(std::chrono::milliseconds(50));
            }
        });
    }

    ParallelIndexRanges(count, nthreads, [&](int tid, int32_t beginIdx, int32_t endIdx) {
        // The REAL handler, here rather than in ParallelIndexRanges because this is where
        // the atomics are in scope. ⛔ Deliberately NOT deadlineHit.store(true): that
        // atomic is the workers' STOP signal, so one dead chunk would abandon every
        // sibling's remaining work as well. Record the fact; the reporting sites fold it.
        try {
            body(perThread[tid], beginIdx, endIdx, deadlineHit);
        } catch (...) {
            workerFaulted.store(true, std::memory_order_relaxed);   // set BEFORE logging
            // ⚠ SAY ONLY WHAT THIS WORKER KNOWS. "Results are partial" is a claim about the
            // WHOLE scan that a single worker cannot make, and it is wrong in the commonest
            // case: with `parallel=false` there is ONE chunk covering the entire array, so the
            // unwind discards everything and the caller returns an EMPTY set.
            // Whether anything survives depends on how many OTHER chunks completed, which is
            // known at the join, not here. `workerFaulted` -> `incomplete()` is what callers
            // act on; this line is for the human reading the log afterwards.
            LOG_ERROR("ParallelGObjectsScan: worker tid=%d [%d,%d) faulted — that index range "
                      "was NOT walked. Anything this run reports is missing at least that "
                      "range, and is EMPTY if this was the only chunk", tid, beginIdx, endIdx);
        }
    });
    scanDone.store(true, std::memory_order_relaxed);
    if (cancelWatcher.joinable()) cancelWatcher.join();

    return { std::move(perThread), nthreads, deadlineHit.load(), workerFaulted.load() };
}

// Concatenate each thread's result vector (selected by pointer-to-member) in
// ascending tid order, stopping at maxResults. Each worker scanned a contiguous
// ascending index range and locally capped at maxResults, so this reproduces the
// serial "first N in ascending index order" set exactly (keeps the lowest-index
// subset when truncating). Elements are moved out of `perThread`.
template <typename PerThreadT, typename ElemT>
std::vector<ElemT> ConcatTruncate(std::vector<PerThreadT>& perThread,
                                  std::vector<ElemT> PerThreadT::* member,
                                  int32_t maxResults) {
    std::vector<ElemT> out;
    for (auto& tr : perThread) {
        for (auto& item : tr.*member) {
            if (static_cast<int32_t>(out.size()) >= maxResults) return out;
            out.push_back(std::move(item));
        }
    }
    return out;
}

// [W3-XREF-CAP] True when a capped parallel scan's merged result MAY be a prefix: a worker reached its own
// maxResults and stopped there, so its index range may be unfinished -- or the workers together found more
// than maxResults and ConcatTruncate dropped some. It cannot tell a worker cut short from one whose last object
// happened to be its cap-th match, and flags both: conservative, so "more MAY exist", never "more exist".
// Every worker below its cap, with the total within it, is NOT capped. Ask it BEFORE
// ConcatTruncate, which moves the elements out.
template <typename PerThreadT, typename ElemT>
bool MergedScanCapHit(const std::vector<PerThreadT>& perThread,
                      std::vector<ElemT> PerThreadT::* member, int32_t maxResults) {
    size_t total = 0;
    for (const auto& tr : perThread) {
        const size_t n = (tr.*member).size();
        if (n >= static_cast<size_t>(maxResults)) return true;   // it reached the cap: its range MAY be unfinished
        total += n;
    }
    return total > static_cast<size_t>(maxResults);              // the merge dropped some
}

} // namespace

BackgroundWalkScope::BackgroundWalkScope(bool background) noexcept : previous_(t_backgroundWalk) {
    t_backgroundWalk = background;
}

BackgroundWalkScope::~BackgroundWalkScope() { t_backgroundWalk = previous_; }

bool IsBackgroundWalk() noexcept { return t_backgroundWalk; }

uintptr_t Aura::DecryptObjectPtr(uintptr_t rawPtr) {
    if (!rawPtr || !s_decryptFunc) return rawPtr;
    return s_decryptFunc(rawPtr);
}

// Named preset layouts for FChunkedFixedUObjectArray (from Dumper-7 reference).
// Games can reorder struct members; these presets cover known variants.
// Optional per-preset FUObjectItem hint, for licensee forks whose item stride and
// object-pointer offset cannot be recovered by the shared stride sweep in DetectItemSize.
// Deliberately preset-BOUND rather than another entry in the shared candidate list:
// e.g. MindsEye's 32-byte item with the object at +0x10 aliases perfectly with a stock
// 16-byte item (every odd 16-byte slot lands on the real pointer), so adding 32/+0x10 to
// the shared sweep would let it outscore the true stride on genuine stride-16 titles
// (Titan Quest II, Octopath Traveler). stride == 0 means "no hint, sweep as usual".
struct ItemHint {
    int stride;
    int objOff;
};

struct LayoutPreset {
    const char* name;
    ArrayLayout layout;
    ItemHint    itemHint;   // {0, 0} = none
};

// Upper bound on MaxElements. MaxElements is MaxChunks * elements-per-chunk, so it tracks
// the title's gc.MaxObjectsInGame ceiling, NOT its live object count — generous
// preallocation is normal, not corruption: a UE 5.3 title's MaxChunks=161 x 65536 per chunk
// makes MaxElements = 10,551,296. A bound below a real ceiling rejects the CORRECT preset;
// every strict preset then fails and the relaxed tier latches Layout B, whose
// numElementsOffset 0x04 is ObjLastNonGCIndex — a FROZEN count of the startup
// disregard-for-GC set instead of the live NumElements — so every GObjects walk sees only
// startup CDOs and not one runtime object. 33.5M stays far below the values this slot shows
// when it actually holds half of a pointer (hundreds of millions), which is what the bound
// exists to reject.
static constexpr int32_t kMaxElementsCeiling = 0x2000000;  // 33,554,432

// All known chunked layouts. Order: default first, then game-specific.
static const LayoutPreset s_chunkedPresets[] = {
    { "Default",     { 0x00, 0x10, 0x14, 0x18, 0x1C } },  // UE4.20+ and UE5 standard (4.19 and earlier are flat -- RE-UE4SS 4_19 vs 4_20 TUObjectArray) [VND583-DOC UEP-D3]
    { "Back4Blood",  { 0x10, 0x00, 0x04, 0x08, 0x0C } },  // Objects at end
    { "Multiversus", { 0x18, 0x10, 0x00, 0x14, 0x20 } },  // NumElements first
    { "MindsEye",    { 0x18, 0x00, 0x14, 0x10, 0x04 } },  // MaxElements first
    { "UE5.8",       { 0x00, 0x0C, 0x08, 0x14, 0x10 } },  // 5.8 dev: FUObjectArray fields reordered for cache locality, PreAllocatedObjects moved to end
    // [VND10-A1] Phantom Blade Zero (UE 5.7.4): MaxChunks, NumChunks, Objects, NumElements, MaxElements. Appended last,
    // so a stock array an earlier row takes never reaches it; this table also runs on base-anchored arrays, and
    // ValidateChunkedLayout refuses it on each stock shape (dll_core_test's VND10-A1-01 controls).
    { "PBZ",         { 0x08, 0x14, 0x10, 0x00, 0x04 } },
};
static constexpr int NUM_CHUNKED_PRESETS = sizeof(s_chunkedPresets) / sizeof(s_chunkedPresets[0]);

// Extended: FUObjectArray with GC index fields before ObjObjects.
// UE4-Extended: Max right after Objects, with no PreAllocatedObjects slot between them -- which stock UE 4.20-5.7 have
// (RE-UE4SS's TUObjectArray layouts: +0x08), so a stock base-anchored array of those versions has UE5-Extended's shape.
// UE5-Extended: has PreAllocatedObjects ptr (+8 bytes shift). TQ2 (UE 5.7) confirmed.
static const LayoutPreset s_ue4ExtendedPresets[] = {
    { "UE4-Extended", { 0x10, 0x18, 0x1C, 0x20, 0x24 } },
    { "UE5-Extended", { 0x10, 0x20, 0x24, 0x28, 0x2C } },
    // MindsEye (UE 5.4.4 licensee fork): the s_chunkedPresets "MindsEye" row shifted
    // +0x10, i.e. relative to the FUObjectArray base rather than ObjObjects. Genau
    // resolves the same address, so without this row DetectLayout would fall through to
    // the relaxed path and read the wrong fields. Kept LAST in the Tier 2 table:
    // DetectLayout is first-match-wins and latches the winner into s_layout, so ordering
    // is load-bearing — UE4-Extended / UE5-Extended keep priority. Cannot steal an
    // existing title: ValidateChunkedLayout requires maxChunks in [6, 0x5FF], and on a
    // UE5-Extended array this row reads MaxElements (~2.1M) as maxChunks.
    // itemHint: FUObjectItem is 32 bytes with UObject* at +0x10 — recovered from the
    // index->object accessors (e.g. RVA 0x0191AA10): `shr rcx,0x10 / movzx edx,bx /
    // shl rdx,5 / add rdx,[r9+rcx*8] / cmp qword [rdx+0x10],0`.
    { "MindsEye-Extended", { 0x28, 0x10, 0x24, 0x20, 0x14 }, { 32, 0x10 } },
    // [VND584-03] Dumper-7's UE5.7 Mistfall Hunter variant (a508058): the chunk counts BEFORE Objects. Without this
    // row no strict row fits it, and the relaxed A/C row reads NumElements out of the Objects pointer's high dword.
    // Appended after the rows above for the same first-match reason; on a stock UE5-Extended array +0x04 is
    // ObjLastNonGCIndex, which fails ValidateChunkedLayout's maxChunks bound, so it cannot steal one.
    { "UE5.7-Mistfall",    { 0x10, 0x20, 0x24, 0x04, 0x08 } },
    // [VND10-A1] The s_chunkedPresets "PBZ" row, from the FUObjectArray base. Appended last for the same first-match
    // reason; ValidateChunkedLayout refuses it on each stock shape (dll_core_test's VND10-A1-01 controls).
    { "PBZ-Base",          { 0x18, 0x24, 0x20, 0x10, 0x14 } },
};
static constexpr int NUM_UE4_EXTENDED_PRESETS = sizeof(s_ue4ExtendedPresets) / sizeof(s_ue4ExtendedPresets[0]);

// Flat (non-chunked) FFixedUObjectArray layout.
// Objects* points directly to FUObjectItem[] (no chunk pointer indirection).
// Used by early UE4 (4.11-4.22) including Octopath Traveller.
// Layout: { Objects*(8), MaxElements(4), NumElements(4) } — total 16 bytes before FCriticalSection.
//
// TWO ANCHORS, because a flat array can be handed to us at either address:
//   "Flat"      — ObjObjects-relative. What the five adjustment=-0x10 GObjects patterns
//                 (GOBJ_V10 / AV1 / AV2 / RE2 / V12) deliver, e.g. Octopath.
//   "Flat-Base" — the FUObjectArray BASE, i.e. +0x10 further out, past
//                 ObjFirstGCIndex / ObjLastNonGCIndex / MaxObjectsNotConsideredByGC /
//                 OpenForDisregardForGC. UE 4.11 (FUObjectItem = 16 B) and UE 4.13 (24 B)
//                 both do one Malloc(Max * stride) with no chunk table, and EVERY pattern that
//                 hits them resolves the base.
//
// Without the second row, a pre-4.21 title whose five ObjObjects-anchored patterns all miss is
// unfixable by pattern work at ANY priority — nothing else can present the ObjObjects anchor.
//
// This tier runs BEFORE the relaxed tier on purpose: it pre-empts the Layout A/C and B
// fallbacks, which would otherwise latch objectsOffset = 0x00 (reading the two GC index int32s
// as a pointer) or numElementsOffset = 0x04 (the disregard-pool count).
static const LayoutPreset s_flatPresets[] = {
    { "Flat",      { 0x00, 0x08, 0x0C, -1, -1 } },
    { "Flat-Base", { 0x10, 0x18, 0x1C, -1, -1 } },
};
static constexpr int NUM_FLAT_PRESETS = sizeof(s_flatPresets) / sizeof(s_flatPresets[0]);

// Helper: check if a pointer value looks like a valid heap pointer (not code/null/low)
static bool LooksLikeHeapPtr(uintptr_t ptr) {
    // Must be a plausible user-mode heap/data pointer (not null/low/kernel)
    if (!Grimoire::IsUserspacePointer(ptr)) return false;
    // Reject pointers in the game module's code range (likely .text section)
    uintptr_t modBase = Macht::GetModuleBase(nullptr);
    uintptr_t modSize = Macht::GetModuleSize(nullptr);
    if (modBase && modSize && ptr >= modBase && ptr < modBase + modSize) return false;
    return true;
}

// Whether `table` reads as a chunk table: a heap pointer whose first entry is a heap pointer to a readable chunk. It looks
// no further than the chunk, so no item layout (packed UE 5.7+ included) matters.
static bool ReadsAsChunkTable(uintptr_t table) {
    if (!LooksLikeHeapPtr(table)) return false;
    uintptr_t chunk0 = 0;
    if (!Macht::ReadSafe(table, chunk0) || !LooksLikeHeapPtr(chunk0)) return false;
    uint8_t item[16];
    return Macht::ReadBytesSafe(chunk0, item, sizeof(item));
}

// [RELAXED-D-PREALLOC-HALF] Whether the count a row reads at numOff is half of ObjObjects.PreAllocatedObjects -- the
// contiguous block UE 4.20-5.7 keep right after Objects (RE-UE4SS's TUObjectArray layouts: +0x08; 5.8 moved it past
// the counts). A row whose count slot can overlap it -- at ObjObjects +0x08, which is FUObjectArray +0x18 on a
// base-anchored array -- asks, or refuses the block by a guard that cannot pass there: relaxed F's chunk size of at
// least 0x8000 puts its max at or above 0x8000, past any user-space pointer's high dword (0x7FFF), so F does not ask.
// UE's PreAllocate stores that block as the table's first entry (UObjectArray.h: Objects[ChunkIndex] =
// PreAllocatedObjects + ChunkIndex * NumElementsPerChunk), so the 8 bytes holding the count are compared with the first
// entry of the row's own table: equal, they are that pointer. A genuine Max / Num pair would have to equal a heap
// pointer exactly, so no real array is refused, at any heap height -- a floor holds only below 16 TB, and the
// half-a-table-pointer check cannot help here, since on this misread the row's own Objects slot IS the array's table.
static bool CountIsHalfOfFirstEntry(uintptr_t addr, int numOff, uintptr_t firstEntry) {
    if (!firstEntry) return false;
    uintptr_t qword = 0;
    return Macht::ReadSafe(addr + (numOff & ~7), qword) && qword == firstEntry;
}

// [VND584-03-FLOOR-HIGH-HEAP] Whether the count a relaxed row reads at numOff is the high half of a chunk table pointer
// -- the Objects pointer of a layout no strict row fit -- rather than a count. The relaxed rows' 0x1000 floor refuses
// such a count only while the table sits below 16 TB, and a heap can sit far higher. A real table pointer's high dword
// is under 0x8000 (user space ends at 128 TB), so between the floor and that the 8 bytes under the count are FOLLOWED
// as a table, which reads memory rather than judging the value's range (a range test refuses real arrays).
// A genuine Max / Num pair read as one qword is Num x 4 GB + Max: past user space for a game of 32,768 objects or more,
// and below that an address that can hold a heap pointer in a process whose heap sits there. So the row's OWN Objects
// slot decides as well: a genuine array's own slot holds its table, and the count is refused only when that slot does
// not read as one -- so a genuine array is never refused by it.
static bool CountIsHalfAChunkTablePointer(uintptr_t addr, int numOff, int objOff) {
    uintptr_t underCount = 0, own = 0;
    if (!Macht::ReadSafe(addr + numOff - 4, underCount)) return false;
    if (!ReadsAsChunkTable(DecryptObjectPtr(underCount))) return false;
    Macht::ReadSafe(addr + objOff, own);
    return !ReadsAsChunkTable(DecryptObjectPtr(own));
}

// Log all 5 layout field values at an address for diagnosis.
static void LogLayoutFields(uintptr_t addr, const ArrayLayout& layout, const char* presetName) {
    int32_t numElements = 0, maxElements = 0, numChunks = 0, maxChunks = 0;
    uintptr_t objPtr = 0;
    Macht::ReadSafe(addr + layout.numElementsOffset, numElements);
    Macht::ReadSafe(addr + layout.maxElementsOffset, maxElements);
    Macht::ReadSafe(addr + layout.objectsOffset, objPtr);
    if (layout.maxChunksOffset >= 0) Macht::ReadSafe(addr + layout.maxChunksOffset, maxChunks);
    if (layout.numChunksOffset >= 0) Macht::ReadSafe(addr + layout.numChunksOffset, numChunks);

    uintptr_t decObjPtr = DecryptObjectPtr(objPtr);
    LOG_INFO("ObjectArray: Layout '%s': Num=%d, Max=%d, NumChunks=%d, MaxChunks=%d, Objects=0x%llX%s",
             presetName, numElements, maxElements, numChunks, maxChunks,
             (unsigned long long)decObjPtr,
             (objPtr != decObjPtr) ? " (decrypted)" : "");
}

// Full validation of a chunked FUObjectArray layout (Dumper-7 rigor).
// Reads all 5 fields and checks range, alignment, and consistency.
static bool ValidateChunkedLayout(uintptr_t addr, const ArrayLayout& layout) {
    int32_t numElements = 0, maxElements = 0, numChunks = 0, maxChunks = 0;
    uintptr_t objPtr = 0;

    if (!Macht::ReadSafe(addr + layout.numElementsOffset, numElements)) return false;
    if (!Macht::ReadSafe(addr + layout.maxElementsOffset, maxElements)) return false;
    if (!Macht::ReadSafe(addr + layout.objectsOffset, objPtr)) return false;
    objPtr = DecryptObjectPtr(objPtr);

    bool hasChunkFields = (layout.maxChunksOffset >= 0 && layout.numChunksOffset >= 0);
    if (hasChunkFields) {
        if (!Macht::ReadSafe(addr + layout.maxChunksOffset, maxChunks)) return false;
        if (!Macht::ReadSafe(addr + layout.numChunksOffset, numChunks)) return false;
    }

    // --- Range checks ---
    if (numElements < 0x1000 || numElements > 0x400000) return false;
    if (maxElements < numElements || maxElements > kMaxElementsCeiling) return false;

    // Objects pointer must be a valid heap pointer
    if (!LooksLikeHeapPtr(objPtr)) return false;

    // --- Chunk consistency (Dumper-7 rigor, only if chunk fields present) ---
    if (hasChunkFields) {
        if (numChunks < 1 || numChunks > 0x14) return false;
        if (maxChunks < 6 || maxChunks > 0x5FF) return false;
        if (numChunks > maxChunks) return false;

        // MaxElements alignment
        if ((maxElements % 0x10) != 0) return false;

        // Elements per chunk consistency
        int32_t elemPerChunk = maxElements / maxChunks;
        if ((elemPerChunk % 0x10) != 0) return false;
        if (elemPerChunk < 0x8000 || elemPerChunk > 0x80000) return false;

        // Cross-field consistency
        if (!Grimoire::ChunksMatchCount(numElements, numChunks, elemPerChunk)) return false;
        if ((maxElements / elemPerChunk) != maxChunks) return false;
    }

    // --- Pointer dereference validation ---
    uintptr_t chunk0 = 0;
    if (!Macht::ReadSafe(objPtr, chunk0)) return false;
    // [RELAXED-D-PREALLOC-HALF] A count that is half of the table's first entry is PreAllocatedObjects: above 16 TB its
    // high dword fits the Flat-Base row's range, and that row is tried on a strict-failing UE5-Extended array before
    // relaxed D.
    if (CountIsHalfOfFirstEntry(addr, layout.numElementsOffset, chunk0)) return false;

    if (chunk0 == 0) {
        // chunk[0] null — unlikely for valid array, but accept if objPtr is heap
        return true;
    }

    if (!LooksLikeHeapPtr(chunk0)) return false;

    // Validate additional chunk pointers are readable (cap at 5 to avoid excess reads)
    if (hasChunkFields && numChunks > 1) {
        for (int i = 1; i < numChunks && i < 5; ++i) {
            uintptr_t chunkI = 0;
            if (!Macht::ReadSafe(objPtr + i * sizeof(uintptr_t), chunkI)) return false;
            if (chunkI && !LooksLikeHeapPtr(chunkI)) return false;
        }
    }

    return true;
}

static bool DetectLayout(uintptr_t addr) {
    // Re-derived from scratch on every call (Init can run again on re-attach).
    s_presetIsFlat = false;

    // Diagnostic: dump first 48 bytes at the GObjects address
    {
        uint64_t dump[6] = {};
        // A failed read leaves zeros, which must not read as the array's real contents.
        const bool readable = Macht::ReadBytesSafe(addr, dump, sizeof(dump));
        LOG_DEBUG("ObjectArray: GObjects@0x%llX: +00:%016llX +08:%016llX +10:%016llX +18:%016llX +20:%016llX +28:%016llX%s",
                  (unsigned long long)addr,
                  dump[0], dump[1], dump[2], dump[3], dump[4], dump[5],
                  readable ? "" : " (UNREADABLE: the zeros are a failed read)");
    }

    // No preset has claimed an item hint yet this run (Init may run again on re-attach).
    s_hintItemStride = 0;
    s_hintItemObjOff = 0;

    // --- Tier 1: Try all chunked presets with FULL validation (Dumper-7 rigor) ---
    for (int i = 0; i < NUM_CHUNKED_PRESETS; ++i) {
        const auto& preset = s_chunkedPresets[i];
        if (ValidateChunkedLayout(addr, preset.layout)) {
            s_layout = preset.layout;
            s_hintItemStride = preset.itemHint.stride;
            s_hintItemObjOff = preset.itemHint.objOff;
            LOG_INFO("ObjectArray: Layout '%s' detected (strict, preset %d/%d)",
                     preset.name, i + 1, NUM_CHUNKED_PRESETS);
            LogLayoutFields(addr, s_layout, preset.name);
            return true;
        }
    }

    // --- Tier 2: Try UE4 extended presets with full validation ---
    for (int i = 0; i < NUM_UE4_EXTENDED_PRESETS; ++i) {
        const auto& preset = s_ue4ExtendedPresets[i];
        if (ValidateChunkedLayout(addr, preset.layout)) {
            s_layout = preset.layout;
            s_hintItemStride = preset.itemHint.stride;
            s_hintItemObjOff = preset.itemHint.objOff;
            LOG_INFO("ObjectArray: Layout '%s' detected (strict)", preset.name);
            LogLayoutFields(addr, s_layout, preset.name);
            return true;
        }
    }

    // --- Tier 3: Flat (non-chunked) presets ---
    // FFixedUObjectArray: Objects* is a direct FUObjectItem[], no chunk pointer table.
    // ValidateChunkedLayout handles this (hasChunkFields=false skips chunk checks).
    for (int i = 0; i < NUM_FLAT_PRESETS; ++i) {
        const auto& preset = s_flatPresets[i];
        if (ValidateChunkedLayout(addr, preset.layout)) {
            s_layout = preset.layout;
            s_isFlat = true;
            s_presetIsFlat = true;
            LOG_INFO("ObjectArray: Layout '%s' detected (flat, non-chunked)", preset.name);
            LogLayoutFields(addr, s_layout, preset.name);
            return true;
        }
    }

    // --- Tier 4: RELAXED fallback ---
    // Some games pass weak checks but fail strict Dumper-7 chunk consistency.
    LOG_INFO("ObjectArray: Strict validation failed for all presets, trying relaxed fallback...");

    // [VND584-03] Relaxed A/C, B, F and D take the floor Genau's own rows apply (its static-struct path floors at 16),
    // and E does not: below it a "count" is usually half of a pointer (the Objects pointer's high dword on a layout no
    // row fits), and no UE game runs with fewer objects. Above it, a row whose count slot can be the high dword of
    // another layout's chunk table pointer also asks CountIsHalfAChunkTablePointer ([VND584-03-FLOOR-HIGH-HEAP]), and
    // relaxed D, whose count slot can hold half of PreAllocatedObjects, asks CountIsHalfOfFirstEntry
    // ([RELAXED-D-PREALLOC-HALF]).
    constexpr int32_t kRelaxedMinObjects = 0x1000;
    // A/C refused because the 8 bytes under its count are a chunk table pointer: the table is at +0x10 (the fallback).
    bool acCountWasHalfAPointer = false;

    // Layout A/C (relaxed): Objects@+0x00, Num@+0x14, Max@+0x10
    {
        int32_t num = 0, max = 0;
        Macht::ReadSafe(addr + 0x14, num);
        Macht::ReadSafe(addr + 0x10, max);
        if (num >= kRelaxedMinObjects && num <= Grimoire::SANITY_MAX_UOBJECTS && max >= num) {
            uintptr_t objPtr = 0;
            Macht::ReadSafe(addr + 0x00, objPtr);
            objPtr = DecryptObjectPtr(objPtr);
            if (CountIsHalfAChunkTablePointer(addr, 0x14, 0x00)) {
                acCountWasHalfAPointer = true;
                LOG_INFO("ObjectArray: Layout A/C (relaxed) refused: Num=%d is the high dword of a chunk table pointer "
                         "at +0x10", num);
            } else if (LooksLikeHeapPtr(objPtr)) {
                s_layout = { 0x00, 0x10, 0x14, 0x18, 0x1C };
                LOG_INFO("ObjectArray: Layout A/C (relaxed) detected (Num=%d, Objects=0x%llX)",
                         num, (unsigned long long)objPtr);
                return true;
            }
        }
    }

    // Layout B (flat/alt): Objects@+0x10, Num@+0x04
    //
    // GUARDED, because B and E read their Objects pointer from the SAME offset (+0x10) and
    // B is tried first: the heap-pointer check below cannot tell them apart, so on a
    // UE5-Extended array B wins and reads NumElements out of +0x04 — which there is
    // ObjLastNonGCIndex, a real but FROZEN count of the startup disregard-for-GC set. The
    // array is then enumerated only up to the CDOs (a small fraction of the objects)
    // and no runtime object is ever visible to any scan.
    //
    // The discriminator is B's own chunk counts (Tier 1 "Back4Blood": MaxChunks@+0x08,
    // NumChunks@+0x0C). On a genuine B layout those are live chunk counts; on a
    // UE5-Extended layout +0x0C is OpenForDisregardForGC, a bool that reads 0 once startup
    // is done, so `numChunks >= 1` rejects the row. Deliberately NOT a reorder: putting E
    // first would let E's +0x20/+0x24 reads steal a real B layout instead.
    {
        int32_t num = 0, maxChunks = 0, numChunks = 0;
        Macht::ReadSafe(addr + 0x04, num);
        Macht::ReadSafe(addr + 0x08, maxChunks);
        Macht::ReadSafe(addr + 0x0C, numChunks);
        const bool chunksPlausible = (numChunks >= 1 && maxChunks >= 1 && numChunks <= maxChunks);
        if (num >= kRelaxedMinObjects && num <= Grimoire::SANITY_MAX_UOBJECTS && chunksPlausible) {
            uintptr_t objPtr = 0;
            Macht::ReadSafe(addr + 0x10, objPtr);
            objPtr = DecryptObjectPtr(objPtr);
            if (CountIsHalfAChunkTablePointer(addr, 0x04, 0x10)) {
                LOG_INFO("ObjectArray: Layout B (relaxed alt) refused: Num=%d is the high dword of a chunk table pointer "
                         "at +0x00", num);
            } else if (LooksLikeHeapPtr(objPtr)) {
                s_layout = { 0x10, 0x08, 0x04, 0x0C, -1 };
                LOG_INFO("ObjectArray: Layout B (relaxed alt) detected (Num=%d, Objects=0x%llX)",
                         num, (unsigned long long)objPtr);
                return true;
            }
        }
    }

    // Layout F (UE 5.8 relaxed): Objects@+0x00, Num@+0x08, Max@+0x0C -- the strict "UE5.8" row's slots.
    //
    // [UE58-PREALLOC-NO-ROW] UE 5.8 puts ObjObjects first in FUObjectArray, with the counts right after Objects and
    // PreAllocatedObjects past them. Without this row a 5.8 array the strict row's range or chunk-consistency checks
    // refuse would fall to D or E, which read an unreadable Objects, or to the default layout's MaxChunks. It reads
    // the slots of Genau's relaxed "F", here ahead of D and E. It takes the 0x1000 floor; its own
    // chunk slots must hold together as UE's PreAllocate leaves them (MaxElements a whole number of chunks, 1 <=
    // NumChunks <= MaxChunks), which refuses a TArray<UObject*> decoy -- no chunk counts after it -- and an
    // ObjObjects-anchored 4.20-5.7 array, whose +0x08 / +0x0C are PreAllocatedObjects' halves: a chunk size of at least
    // 0x8000 puts max at or above 0x8000, past any user-space pointer's high dword (0x7FFF) -- the bound that lets F go
    // without the first-entry check, so lowering it brings that check back; and its Objects must read as a chunk table.
    {
        int32_t num = 0, max = 0, numChunks = 0, maxChunks = 0;
        Macht::ReadSafe(addr + 0x08, num);
        Macht::ReadSafe(addr + 0x0C, max);
        Macht::ReadSafe(addr + 0x10, numChunks);
        Macht::ReadSafe(addr + 0x14, maxChunks);
        // numChunks >= 1 and <= maxChunks first, so maxChunks is never 0 below; the chunk size range is the strict tier's.
        const bool chunksHold = numChunks >= 1 && numChunks <= maxChunks && max % maxChunks == 0
                             && max / maxChunks >= 0x8000 && max / maxChunks <= 0x80000;
        if (num >= kRelaxedMinObjects && num <= max && max <= kMaxElementsCeiling && chunksHold) {
            uintptr_t objPtr = 0;
            Macht::ReadSafe(addr + 0x00, objPtr);
            objPtr = DecryptObjectPtr(objPtr);
            if (ReadsAsChunkTable(objPtr)) {
                s_layout = { 0x00, 0x0C, 0x08, 0x14, 0x10 };
                LOG_INFO("ObjectArray: Layout F (relaxed UE5.8) detected (Num=%d, Max=%d, Objects=0x%llX)",
                         num, max, (unsigned long long)objPtr);
                return true;
            }
        }
    }

    // Layout D (UE4 extended relaxed): Objects@+0x10, Num@+0x1C, Max@+0x18
    //
    // [RELAXED-D-PREALLOC-HALF] Floored like A/C and B -- it took any count above 0 -- and it refuses a count that is
    // half of PreAllocatedObjects: on a base-anchored UE5-Extended array +0x18 is that pointer, and it is the table's
    // first entry (CountIsHalfOfFirstEntry). Relaxed E then reads the array from +0x20 / +0x24.
    {
        int32_t num = 0, max = 0;
        Macht::ReadSafe(addr + 0x1C, num);
        Macht::ReadSafe(addr + 0x18, max);
        if (num >= kRelaxedMinObjects && num <= max && max <= kMaxElementsCeiling) {
            uintptr_t objPtr = 0, firstEntry = 0;
            Macht::ReadSafe(addr + 0x10, objPtr);
            objPtr = DecryptObjectPtr(objPtr);
            Macht::ReadSafe(objPtr, firstEntry);
            if (CountIsHalfOfFirstEntry(addr, 0x1C, firstEntry)) {
                LOG_INFO("ObjectArray: Layout D (relaxed UE4 ext) refused: Num=%d is half of PreAllocatedObjects at "
                         "+0x18, the table's first entry", num);
            } else if (LooksLikeHeapPtr(objPtr)) {
                s_layout = { 0x10, 0x18, 0x1C, 0x20, 0x24 };
                LOG_INFO("ObjectArray: Layout D (relaxed UE4 ext) detected (Num=%d, Max=%d, Objects=0x%llX)",
                         num, max, (unsigned long long)objPtr);
                return true;
            }
        }
    }

    // Layout E (UE5 extended relaxed): Objects@+0x10, Num@+0x24, Max@+0x20
    // FUObjectArray with GC prefix + PreAllocatedObjects ptr before array fields.
    {
        int32_t num = 0, max = 0;
        Macht::ReadSafe(addr + 0x24, num);
        Macht::ReadSafe(addr + 0x20, max);
        if (num > 0 && num <= max && max <= kMaxElementsCeiling) {
            uintptr_t objPtr = 0;
            Macht::ReadSafe(addr + 0x10, objPtr);
            objPtr = DecryptObjectPtr(objPtr);
            if (LooksLikeHeapPtr(objPtr)) {
                s_layout = { 0x10, 0x20, 0x24, 0x28, 0x2C };
                LOG_INFO("ObjectArray: Layout E (relaxed UE5 ext) detected (Num=%d, Max=%d, Objects=0x%llX)",
                         num, max, (unsigned long long)objPtr);
                return true;
            }
        }
    }

    // [VND584-03-FLOOR-HIGH-HEAP] The default preset reads Objects at +0x00 and the count at +0x14 -- relaxed A/C's slots.
    // After A/C was refused because the 8 bytes under that count are a chunk table pointer, it would re-read the refused
    // count through a slot that is no table; the table is at +0x10, so the fallback is the UE5-Extended slots, which read
    // Objects there. Its count is a guess either way, and the warning says so.
    if (acCountWasHalfAPointer) {
        LOG_WARN("ObjectArray: Could not detect layout; a chunk table sits at +0x10, so falling back to the UE5-Extended "
                 "slots (Objects +0x10, count +0x24) -- the count is not verified");
        s_layout = { 0x10, 0x20, 0x24, 0x28, 0x2C };
        return true;
    }
    LOG_WARN("ObjectArray: Could not detect layout, using default");
    s_layout = s_chunkedPresets[0].layout;
    return true;
}

// Helper: check if a pointer looks like a valid UObject (has valid ClassPrivate chain)
static bool LooksLikeUObject(uintptr_t obj) {
    if (!obj || !Grimoire::IsUserspacePointer(obj)) return false;
    uintptr_t cls = 0;
    if (!Macht::ReadSafe(obj + Grimoire::OFF_UOBJECT_CLASS, cls)) return false;
    if (!Grimoire::IsUserspacePointer(cls)) return false;
    uintptr_t clsCls = 0;
    if (!Macht::ReadSafe(cls + Grimoire::OFF_UOBJECT_CLASS, clsCls)) return false;
    if (!Grimoire::IsUserspacePointer(clsCls)) return false;
    return true;
}

// Test a candidate stride against a chunk, counting valid UObject items.
// Returns the number of items that resolved names (strong) and total valid items (weak).
// NOTE: A stride that has produced even one valid item scans all maxItems, so every plausible
// stride is compared over the same item count (Lineal::PreferStride's tie rule relies on it).
// The early exit (the same test after every bad probe) abandons a stride whose bad count passes
// the give-up threshold with no good item yet, so that stride's `bad` is a capped count, not a
// full-sample one.
//
// reconstructPacked: when true, the object pointer is RECONSTRUCTED from the UE5.7+
// packed encoding (flags@item+0x00, ptrLow@item+0x08 -> Lineal::Reconstruct) instead
// of read directly at item+s_itemObjOffset. The validation that follows (LooksLikeUObject
// + FName resolution) runs on the RECONSTRUCTED pointer — critical, because on a packed
// layout the raw item+0 field is FlagsAndRefCount, never a pointer, so scoring the raw
// field would mark every packed game all-bad.
static void ProbeStride(uintptr_t chunkBase, int stride, int maxItems,
                        int& outGood, int& outNamed, int& outNull, int& outBad,
                        bool reconstructPacked = false) {
    outGood = outNamed = outNull = outBad = 0;

    for (int idx = 0; idx < maxItems; ++idx) {
        int64_t byteOff = static_cast<int64_t>(idx) * stride;

        uintptr_t obj = 0;
        if (reconstructPacked) {
            uint64_t flags = 0; uint32_t ptrLow = 0;
            if (!Macht::ReadSafe(chunkBase + byteOff, flags) ||
                !Macht::ReadSafe(chunkBase + byteOff + 0x08, ptrLow)) {
                ++outBad;
                if (outBad > 30 && outGood == 0) break;
                continue;
            }
            obj = Lineal::Reconstruct(flags, ptrLow, s_packedConsts);
        } else if (!Macht::ReadSafe(chunkBase + byteOff + s_itemObjOffset, obj)) {
            ++outBad;
            if (outBad > 30 && outGood == 0) break;  // Too many read failures, give up
            continue;
        }

        if (!obj) {
            ++outNull;
            continue;
        }

        if (!LooksLikeUObject(obj)) {
            ++outBad;
            if (outBad > 30 && outGood == 0) break;
            continue;
        }

        ++outGood;

        // If FNamePool is available, use strong validation
        if (Serie::IsInitialized()) {
            uint32_t nameIdx = 0;
            if (Macht::ReadSafe(obj + Grimoire::OFF_UOBJECT_NAME, nameIdx)) {
                std::string name = Serie::GetString(nameIdx);
                if (!name.empty() && name != "None") {
                    bool validAscii = true;
                    for (char c : name) {
                        if (c < 0x20 || c > 0x7E) { validAscii = false; break; }
                    }
                    if (validAscii) ++outNamed;
                }
            }
        }
    }
}

// Compute a quality score for a stride probe result.
// Positive signal: named items (strong) or good items (weak).
// Negative signal: bad items (wrong stride produces many misaligned reads).
// The correct stride should have high named/good and very low bad.
// Thin forwarder: the rule (and the reasoning) lives in Lineal.h so the test target,
// which links headers rather than this .cpp, can pin it.
static int ComputeStrideScore(int named, int good, int bad) {
    return Lineal::StrideScore(named, good, bad);
}

// Helper: run ProbeStride for all candidate strides on a given base address, updating best.
// How many items each stride candidate is probed against. Named so the "only N validated"
// warning can state the DENOMINATOR -- "27 items validated" means nothing without it.
static constexpr int kStrideProbeBudget = 200;

static void ProbeAllStrides(uintptr_t base, int maxItems, const char* phase,
                            int candidates[], int numCandidates,
                            int& bestStride, int& bestCount, int& bestNamed,
                            int& bestBad, bool& bestHasNames, int& bestNull) {
    int bestScore = INT_MIN;
    bestNull = 0;

    // Store results for all candidates (for fallback logic)
    struct ProbeResult { int stride, good, named, null_, bad, score; };
    ProbeResult results[5] = {};  // max 5 candidates

    for (int i = 0; i < numCandidates && i < 5; ++i) {
        int stride = candidates[i];
        int good, named, null_, bad;
        ProbeStride(base, stride, maxItems, good, named, null_, bad);

        LOG_INFO("ObjectArray: %s stride %d: good=%d, named=%d, null=%d, bad=%d",
                 phase, stride, good, named, null_, bad);

        int score = ComputeStrideScore(named, good, bad);
        results[i] = { stride, good, named, null_, bad, score };

        // The tie-break rule, and why ties happen at all, live on Lineal::PreferStride.
        if (Lineal::PreferStride(score, bestScore, stride, bestStride)) {
            bestScore = score;
            bestStride = stride;
            bestCount = good;
            bestNamed = named;
            bestBad = bad;
            bestNull = null_;
            bestHasNames = (named > 0);
        }
    }

    // Fallback: when best score is negative (all strides have bad > named),
    // the primary scoring may be unreliable due to LCM alignment false positives.
    // Among strides that have named > 0, prefer fewest bad — BUT only override
    // if the fallback candidate has at least as many named items as the primary winner.
    // Named count is the strongest signal (requires both valid ClassPrivate chain AND
    // FNamePool resolution), so a stride with more named items is more trustworthy
    // even if it has slightly more bad items.
    if (bestScore < 0) {
        int fallbackBad = INT_MAX;
        int fallbackStride = -1;
        int fallbackIdx = -1;
        for (int i = 0; i < numCandidates && i < 5; ++i) {
            if (results[i].named > 0 && results[i].bad < fallbackBad) {
                fallbackBad = results[i].bad;
                fallbackStride = results[i].stride;
                fallbackIdx = i;
            }
        }
        if (fallbackIdx >= 0 && fallbackStride != bestStride) {
            // Only override if fallback has equal or more named items.
            // If primary winner has more named, keep it — named count is the
            // strongest quality signal and outweighs a small bad-count difference.
            if (results[fallbackIdx].named >= bestNamed) {
                LOG_INFO("ObjectArray: %s fallback: all scores negative, selecting stride %d (fewest bad=%d, named=%d) over stride %d (bad=%d, named=%d)",
                         phase, fallbackStride, fallbackBad, results[fallbackIdx].named, bestStride, bestBad, bestNamed);
                bestStride = results[fallbackIdx].stride;
                bestCount = results[fallbackIdx].good;
                bestNamed = results[fallbackIdx].named;
                bestBad = results[fallbackIdx].bad;
                bestNull = results[fallbackIdx].null_;
                bestHasNames = (results[fallbackIdx].named > 0);
            } else {
                LOG_INFO("ObjectArray: %s fallback: stride %d has fewer bad (%d vs %d) but primary stride %d has more named (%d vs %d), keeping primary",
                         phase, fallbackStride, fallbackBad, bestBad, bestStride, bestNamed, results[fallbackIdx].named);
            }
        }
    }
}

// Run the flat-precheck + chunked/flat stride probes for the CURRENTLY selected
// within-item object-pointer offset (s_itemObjOffset). Fills best* by reference and
// may set s_isFlat. Factored out of DetectItemSize so the detection can run once per
// object-ptr-offset candidate (classic +0x00, then UE5.7+ +0x08). ProbeStride reads
// the object pointer at item+s_itemObjOffset, so this whole pass is offset-aware.
static void DetectStrideForCurrentObjOffset(uintptr_t chunkTable, uintptr_t chunk0,
                                            int candidates[], int numCandidates,
                                            int& bestStride, int& bestCount, int& bestNamed,
                                            int& bestBad, bool& bestHasNames, int& bestNull,
                                            int& bestProbes) {
    bestStride = 0; bestCount = 0; bestNamed = 0; bestBad = INT_MAX; bestHasNames = false;
    bestNull = 0;
    constexpr int MAX_ITEMS_PHASE1 = kStrideProbeBudget;
    // The deep phases probe half as many. Each phase OVERWRITES best*, so the counts returned are the last phase
    // run's, and bestProbes follows it. [W4-STRIDE-TENTATIVE]
    constexpr int MAX_ITEMS_DEEP = 100;
    bestProbes = 0;
    bool detected = false;

    // --- Pre-check: detect flat (non-chunked) FFixedUObjectArray (UE4.11-4.20) ---
    // In a chunked array, each entry in the chunk table is an 8-byte pointer.
    // If we need 2+ chunks but chunk[1] (at chunkTable+8) is NOT a valid heap pointer,
    // then chunkTable is likely the flat item array itself (FUObjectItem*), not a
    // chunk pointer table (FUObjectItem**).
    //
    // UE4.18 (e.g. FF7R) uses FFixedUObjectArray = { FUObjectItem* Objects, int32 Max, int32 Num }
    // where Objects points directly to items. Our Layout B reads Objects at GObjects+0x10,
    // so chunkTable = Objects = flat item array. Reading *(chunkTable) gives Item[0].Object
    // which is a UObject*, not a chunk pointer. chunk[1] = *(chunkTable+8) reads Item[0].Flags
    // (e.g. 0x40000000 = EObjectFlags), which fails LooksLikeHeapPtr.
    {
        uintptr_t chunk1 = 0;
        Macht::ReadSafe(chunkTable + sizeof(uintptr_t), chunk1);
        int32_t numElements = GetCount();
        bool mightBeFlat = false;

        // If the LAYOUT PRESET already said flat, believe it — do not re-derive flatness from
        // the object count. The chunk[1] heuristic below can only speak when the array is big
        // enough to need two chunks, so a flat array with fewer than OBJECTS_PER_CHUNK (65536)
        // objects would silently fall through to the CHUNKED probe, which then treats
        // Item[0].Object as a chunk pointer and probes a UObject's own bytes as an item array.
        // Chunked titles are unaffected — s_isFlat is false for them.
        if (s_presetIsFlat) {
            mightBeFlat = true;
            LOG_INFO("ObjectArray: layout preset is flat (%d objects) — testing flat layout first",
                     numElements);
        } else if (chunk0 && numElements > 0) {
            int chunksNeeded = (numElements + Grimoire::OBJECTS_PER_CHUNK - 1) / Grimoire::OBJECTS_PER_CHUNK;
            if (chunksNeeded >= 2) {
                // Validate chunk[1]: in a real chunk table, chunk[1] must be a valid heap pointer.
                // LooksLikeHeapPtr alone is insufficient: Item[0]'s flags (e.g. 0x40000000) pass it, and so do the
                // flags with a serial number above them, which a 16-byte item has there. A chunk is readable memory.
                bool chunk1Valid = LooksLikeHeapPtr(chunk1);
                uintptr_t testDeref = 0;
                if (chunk1Valid && !Macht::ReadSafe(chunk1, testDeref)) {
                    chunk1Valid = false;
                    LOG_DEBUG("ObjectArray: chunk[1]=0x%llX is unreadable — not a chunk pointer",
                              (unsigned long long)chunk1);
                }

                if (!chunk1Valid) {
                    mightBeFlat = true;
                    LOG_INFO("ObjectArray: chunk[1]=0x%llX is not a valid chunk pointer (need %d chunks for %d objects) — testing flat layout first",
                             (unsigned long long)chunk1, chunksNeeded, numElements);
                }
            }
        }

        if (mightBeFlat) {
            // Try flat layout first: probe chunkTable itself as item base (no deref)
            s_isFlat = true;
            bestProbes = MAX_ITEMS_PHASE1;
            ProbeAllStrides(chunkTable, MAX_ITEMS_PHASE1, "P0-flat",
                            candidates, numCandidates,
                            bestStride, bestCount, bestNamed, bestBad, bestHasNames, bestNull);

            if (bestHasNames && bestNamed >= 2) {
                LOG_INFO("ObjectArray: Flat (non-chunked) array confirmed (P0-flat: %d named, %d bad)",
                         bestNamed, bestBad);
                detected = true;
            } else {
                // Flat didn't work convincingly — reset and try chunked
                LOG_INFO("ObjectArray: Flat probe inconclusive (named=%d), falling back to chunked detection",
                         bestNamed);
                s_isFlat = false;
                bestStride = 0; bestCount = 0; bestNamed = 0; bestBad = INT_MAX; bestHasNames = false;
            }
        }
    }

    // Phase 1: scan first 200 items of chunk[0] (standard chunked layout)
    // Use 200 items (not 100) to give sparse UE4 arrays enough items for correct stride detection.
    if (!detected) {
        bestProbes = MAX_ITEMS_PHASE1;
        ProbeAllStrides(chunk0, MAX_ITEMS_PHASE1, "P1",
                        candidates, numCandidates,
                        bestStride, bestCount, bestNamed, bestBad, bestHasNames, bestNull);
    }

    // Phase 2: if Phase 1 yielded nothing, try deeper in chunk (items 1000+).
    // Some UE4 games have thousands of null slots at the start.
    if (!detected && bestCount == 0) {
        LOG_INFO("ObjectArray: Phase 1 found no items, trying deep scan from item 1000...");
        bestProbes = MAX_ITEMS_DEEP;
        ProbeAllStrides(chunk0 + static_cast<int64_t>(1000) * 24, MAX_ITEMS_DEEP, "P2-deep",
                        candidates, numCandidates,
                        bestStride, bestCount, bestNamed, bestBad, bestHasNames, bestNull);
    }

    // Phase 3: if still nothing, maybe the array is NOT chunked (some UE4 builds).
    // In non-chunked layout, chunkTable IS the item array directly (no extra deref).
    // Try probing chunkTable itself as the item base.
    if (!detected && bestCount == 0) {
        LOG_INFO("ObjectArray: Phase 2 found nothing. Trying flat (non-chunked) array at chunkTable=0x%llX...",
                 (unsigned long long)chunkTable);

        s_isFlat = true;  // Temporarily set for probing

        bestProbes = MAX_ITEMS_PHASE1;
        ProbeAllStrides(chunkTable, MAX_ITEMS_PHASE1, "P3-flat",
                        candidates, numCandidates,
                        bestStride, bestCount, bestNamed, bestBad, bestHasNames, bestNull);

        if (bestCount == 0) {
            // Try deep scan on flat array too
            bestProbes = MAX_ITEMS_DEEP;
            ProbeAllStrides(chunkTable + static_cast<int64_t>(1000) * 24, MAX_ITEMS_DEEP, "P3-flat-deep",
                            candidates, numCandidates,
                            bestStride, bestCount, bestNamed, bestBad, bestHasNames, bestNull);
        }

        if (bestCount == 0) {
            s_isFlat = false;  // Revert — flat didn't work either
        } else {
            LOG_INFO("ObjectArray: Flat (non-chunked) array layout detected");
        }
    }
}

// Result of a packed-layout detection attempt.
struct PackedProbeResult {
    bool isFlat = false;   // matched against the flat (chunkTable) base, not chunk0
    int  stride = 0;       // FUObjectItem stride that matched (24 expected)
    int  good   = 0;       // reconstructed pointers passing LooksLikeUObject
    int  named  = 0;       // of those, how many resolved a valid ASCII FName
    int  probed = 0;       // items examined
};

// Detector for the UE5.7+ PACKED FUObjectItem encoding (UE_ENABLE_FUOBJECT_ITEM_PACKING).
// In packed mode the UObject* is split across two fields and reconstructed — see
// Lineal.h. Probes the candidate bases/strides with RECONSTRUCTION enabled (so the
// validation runs on the rebuilt pointer, not the raw FlagsAndRefCount at item+0) and
// uses the live (calibratable) s_packedConsts so a tuned constant flows through.
//
// *** Anti-false-positive gate ***: this is an UNVERIFIED last-resort path, so the bar is
// at least as strict as the direct passes — require >=2 reconstructed pointers that each
// resolve a real ASCII FName when FNamePool is available; only fall back to a pure
// structural bar (>=8 valid, 0 bad) when names can't be checked. Returns true + fills
// `out` on a confident match; the CALLER decides activation.
static bool TryDetectPacked(uintptr_t chunkTable, uintptr_t chunk0, PackedProbeResult& out) {
    constexpr int kProbeItems = 200;
    struct Base { const char* what; uintptr_t addr; bool flat; };
    const Base bases[]   = { { "chunked", chunk0, false }, { "flat", chunkTable, true } };
    const int  strides[] = { 24, 16 };  // packed item is 24B; 16B as a fallback guess

    int  bestScore = INT_MIN;
    bool found = false;
    const bool haveNames = Serie::IsInitialized();

    for (const auto& base : bases) {
        if (!base.addr) continue;
        for (int stride : strides) {
            int good, named, null_, bad;
            ProbeStride(base.addr, stride, kProbeItems, good, named, null_, bad,
                        /*reconstructPacked=*/true);
            LOG_INFO("ObjectArray: packed-probe %s base / stride %d: good=%d, named=%d, null=%d, bad=%d",
                     base.what, stride, good, named, null_, bad);

            bool strong = haveNames ? (named >= 2) : (good >= 8 && bad == 0);
            if (!strong) continue;

            int score = ComputeStrideScore(named, good, bad);
            if (score > bestScore) {
                bestScore  = score;
                out.isFlat = base.flat;
                out.stride = stride;
                out.good   = good;
                out.named  = named;
                out.probed = kProbeItems;
                found = true;
            }
        }
    }
    return found;
}

// Negative-case companion to TryDetectPacked: log that the layout is genuinely
// unrecognised so the field log stays actionable when even packed reconstruction fails.
static void LogPackedDiagnosticNegative() {
    LOG_INFO("ObjectArray: packed-layout diagnostic negative — items do not match the UE5.7+ packed "
             "FUObjectItem encoding either; layout is genuinely unrecognised (encrypted ptr? wrong "
             "GObjects? new variant?).");
}

// Auto-detect FUObjectItem size AND the within-item object-pointer offset by probing
// consecutive items in chunks.
//   stride:  24 bytes on UE5 and most UE4, 16 on UE4 before GC clustering and some licensees.
//   objOff:  +0x00 classic (UE4.x..UE5.6), +0x08 UE5.7+ (FlagsAndRefCount moved to front).
//
// Strategy: For each candidate stride, walk chunk at stride-aligned offsets counting
// valid items. Use FNamePool-based name resolution (strong) if available, falling back
// to ClassPrivate chain (weak) if not. Pick the best stride; tiebreaker prefers fewer bad.
//
// Two object-ptr-offset passes run in order: classic +0x00 FIRST, so a convincing
// classic result is final, then UE5.7+ +0x08 ONLY
// when the classic pass is unconvincing. On a reordered (UE5.7+) item, reading +0x00
// yields the int64 FlagsAndRefCount; a stride-ALIGNED scan never resolves a name, but a
// MIS-strided scan (e.g. stride 16 over a 24-byte item) lands on the real +0x08 Object
// field ~1/3 of the time, so the classic pass can look weakly "valid" with named ≈ bad ≈
// null ≈ 1/3 each (stock UE5.7). Hence the accept gate also requires
// named > bad: a correct layout resolves nearly every non-null slot (bad ≈ 0), so a
// bad-dominated pass is rejected and the +0x08 pass gets its turn.
static void DetectItemSize() {
    // [W4-STRIDE-TENTATIVE] Reset at ENTRY, BEFORE the early returns below, so a failed run on any re-init never
    // publishes a PREVIOUS candidate's layout and stride as its own. Every exit below either sets a verdict or
    // leaves this one: nothing validated, the default stride in use.
    s_itemDetect          = "undetected";
    s_itemDetectValidated = 0;
    s_itemDetectProbes    = 0;
    s_layoutMode          = Lineal::ItemLayoutMode::Classic;
    s_itemObjOffset       = 0;
    s_itemSize            = 16;   // the static default: what "keeping default" below has always meant
    uintptr_t chunkTable = 0;
    if (!Macht::ReadSafe(s_arrayAddr + s_layout.objectsOffset, chunkTable) || !chunkTable) {
        LOG_WARN("ObjectArray: Cannot read chunk table for item size detection");
        return;
    }
    chunkTable = DecryptObjectPtr(chunkTable);

    // Diagnostic: dump first 64 bytes at chunkTable address
    {
        uint64_t dump[8] = {};
        const bool readable = Macht::ReadBytesSafe(chunkTable, dump, sizeof(dump));
        LOG_DEBUG("ObjectArray: chunkTable@0x%llX: +00:%016llX +08:%016llX +10:%016llX +18:%016llX +20:%016llX +28:%016llX +30:%016llX +38:%016llX%s",
                  (unsigned long long)chunkTable,
                  dump[0], dump[1], dump[2], dump[3], dump[4], dump[5], dump[6], dump[7],
                  readable ? "" : " (UNREADABLE: the zeros are a failed read)");
    }

    uintptr_t chunk0 = 0;
    if (!Macht::ReadSafe(chunkTable, chunk0) || !chunk0) {
        LOG_WARN("ObjectArray: Cannot read chunk[0] for item size detection");
        return;
    }

    // (The layout mode, and the verdict, were reset at ENTRY above -- before the early returns, not here.
    // The two direct passes below keep it non-packed; only the last-resort packed branch promotes it.)

    // Preset-bound item hint (licensee forks). Tried FIRST and ONLY when the winning
    // layout preset carried one, so the shared sweep below is byte-for-byte unchanged for
    // every other title. Must precede the sweep: on MindsEye the true 32/+0x10 item
    // aliases with stride 16 (every odd 16-byte slot is a real object pointer), which
    // scores good=100/bad=100 and would otherwise win with half the pool unreachable.
    // Still gated on evidence — if the hint does not clearly beat noise we fall through.
    if (s_hintItemStride > 0) {
        s_itemObjOffset = s_hintItemObjOff;
        s_isFlat = false;
        constexpr int HINT_PROBE_ITEMS = 200;   // same depth as the phase-1 stride probes
        int hGood, hNamed, hNull, hBad;
        ProbeStride(chunk0, s_hintItemStride, HINT_PROBE_ITEMS, hGood, hNamed, hNull, hBad);
        // A correct stride/offset pair reads a real pointer at EVERY item, so demand a
        // strong majority of valid reads. The aliased stride-16 result cannot reach this
        // (it is 50% bad by construction).
        if (hGood >= 8 && hBad * 4 <= hGood) {
            s_itemSize   = s_hintItemStride;
            s_itemDetect = "detected";   // [W4-STRIDE-TENTATIVE] the hint cleared the gate
            s_itemDetectValidated = hGood;
            s_itemDetectProbes = HINT_PROBE_ITEMS;
            s_layoutMode = (s_itemObjOffset != 0) ? Lineal::ItemLayoutMode::Unpacked57
                                                  : Lineal::ItemLayoutMode::Classic;
            LOG_INFO("ObjectArray: FUObjectItem size=%d, object-ptr offset=+0x%02X (preset item hint) — %d named, %d total, %d bad",
                     s_hintItemStride, s_itemObjOffset, hNamed, hGood, hBad);
            return;
        }
        LOG_WARN("ObjectArray: preset item hint %d/+0x%02X rejected (good=%d bad=%d) — falling back to stride sweep",
                 s_hintItemStride, s_hintItemObjOff, hGood, hBad);
        s_itemObjOffset = 0;
    }

    // 32 is here because a stock UE 5.4 **Development** package uses it, and without it that
    // stride is undetectable, not a near-miss. A stride that DIVIDES the real one still
    // lands on a genuine object every k-th probe, so without 32, 16 against a real 32 would
    // validate half the pool and the sweep would settle there "tentatively". Downstream,
    // exactly every other object would be garbage: UE5_Init would resolve obj[0], obj[2],
    // obj[4] and half the pool would read as named.
    //
    // 40 is here for the SAME aliasing in its WORSE form. From 5.7.0 Build.h's UE_BUILD_TEST
    // block defines ENABLE_STATNAMEDEVENTS =
    // (!FORCE_USE_STATS && !USE_STATS_WITHOUT_ENGINE) and ENABLE_STATNAMEDEVENTS_UOBJECT =
    // (ENABLE_STATNAMEDEVENTS) (Build.h:307-311 @5.7.0/5.8.2; absent at 5.6.1, where both
    // fall to the global 0). With the shipping defaults that is 1, which admits BOTH
    // `TStatId StatID` and `PROFILER_CHAR* StatIDStringStorage` into FUObjectItem
    // (UObjectArray.h:103-108). STATS is 0 in that same build, so UE_USE_LIGHTWEIGHT_STATS
    // is 1 and TStatId is a single pointer -- 24 + 8 + 8 = 40, Object still at +0x08.
    //
    // ⚠ Why worse than the 32 case: there, the off-boundary reads land on garbage, so
    // named ~= bad ~= half and the sweep at least settles TENTATIVELY. Here gcd(40,20)=20,
    // so stride 20 alternates between the real Object and StatID -- which is LAZILY NULL
    // ('0 if nobody asked for it yet'). ProbeStride counts a zero as `null`, not `bad`, so
    // the alias scores named ~= half with bad == 0, sails through `qualityOk`
    // (bestNamed > bestBad) and is logged as a CONFIDENT success. The tentative/LOG_ERROR
    // net never runs, and GetByIndex(i) then resolves object i/2 for the rest of the run.
    //
    // ORDERING: with the real stride present it wins outright (named ~= all, bad ~= 0).
    // But a stride and its MULTIPLE tie -- every probe reads maxItems items regardless of
    // stride, so on a real 20-byte item both 20 and 40 read only valid objects, as 16 and 32
    // do on a real 16-byte item. The tie-break is explicit in ProbeAllStrides (smaller
    // stride wins a tie) rather than resting on list order.
    int candidates[std::size(Lineal::kItemStrideCandidates)];
    std::copy(std::begin(Lineal::kItemStrideCandidates),
              std::end(Lineal::kItemStrideCandidates), candidates);
    constexpr int NUM_CANDIDATES = static_cast<int>(std::size(Lineal::kItemStrideCandidates));
    static_assert(NUM_CANDIDATES <= 5, "ProbeAllStrides stores results in a fixed array of 5");

    // Object-ptr-offset candidates, classic first (see header comment).
    const int objOffPasses[] = { 0x00, 0x08 };

    // Strongest result seen across passes, for the tentative fallback below.
    int gStride = 0, gCount = 0, gNamed = 0, gBad = INT_MAX, gObjOff = 0, gProbes = 0;
    bool gHasNames = false, gFlat = false;

    for (int pass = 0; pass < 2; ++pass) {
        s_itemObjOffset = objOffPasses[pass];
        s_isFlat = false;

        int bestStride, bestCount, bestNamed, bestBad, bestNull, bestProbes;
        bool bestHasNames;
        DetectStrideForCurrentObjOffset(chunkTable, chunk0, candidates, NUM_CANDIDATES,
                                        bestStride, bestCount, bestNamed, bestBad, bestHasNames,
                                        bestNull, bestProbes);

        int threshold = bestHasNames ? 2 : 3;
        int bestTotal = bestHasNames ? bestNamed : bestCount;
        // A name-resolving pass is only trustworthy if valid items clearly outnumber bad
        // reads. On a UE5.7+ reordered item the mis-strided classic (+0x00) scan lands on
        // the real Object field only ~1/3 of the time (named ≈ bad), so reject a bad-
        // dominated pass and let the +0x08 pass run. A correct layout has bad ≈ 0. The
        // count-only path (no FName check) keeps its prior behaviour (no bad confidence).
        bool qualityOk = Lineal::StrideQualityOk(bestHasNames ? bestNamed : 0, bestBad);

        // Track the strongest pass (strictly-better, so ties keep the earlier/classic pass).
        if (bestNamed > gNamed || (bestNamed == gNamed && bestCount > gCount)) {
            gStride = bestStride; gCount = bestCount; gNamed = bestNamed; gBad = bestBad;
            gHasNames = bestHasNames; gObjOff = s_itemObjOffset; gFlat = s_isFlat; gProbes = bestProbes;
        }

        // A pass that resolved no name is trusted outright only while no pass has resolved one. The verdict on
        // objects counted without names stands in for names the pool cannot resolve; once a pass has resolved names it
        // can, and a later pass that names nothing read objects with no name -- on a sparse head, whatever follows the
        // chunk table, read as a flat item array. The fallback below keeps the pass that named.
        // [RESCAN-SPARSE-TABLE-2026-11-24]
        const bool namelessAfterNames = !bestHasNames && gNamed > 0;
        if (namelessAfterNames && bestTotal >= threshold) {
            LOG_INFO("ObjectArray: +0x%02X pass validated %d objects that name nothing%s, but a pass resolved %d names "
                     "-- not trusted outright", s_itemObjOffset, bestCount, s_isFlat ? " (flat)" : "", gNamed);
        }

        if (bestTotal >= threshold && qualityOk && !namelessAfterNames) {
            // ⚠ THE SHAPE THAT GOT PAST qualityOk TWICE. A stride that DIVIDES the real
            // item size lands off-item on every non-multiple probe. If what it lands on
            // happens to be a lazily-null field (UE5.7+ Test builds put TStatId there,
            // '0 if nobody asked for it yet'), ProbeStride scores it `null`, not `bad` --
            // so named ~= half with bad == 0, and `bestNamed > bestBad` passes with room
            // to spare. Nothing downstream notices: GetByIndex(i) silently resolves
            // object i/k for the rest of the run.
            //
            // A healthy pool has few nulls (genuinely free slots). Nulls at or above the
            // valid count, with essentially no bad reads, is the signature -- so say so.
            // This does NOT reject the result: the candidate list is the remedy, and a
            // legitimately sparse chunk would trip this too. It exists so the NEXT item
            // size we have not met is loud on the first log instead of silent.
            if (bestNull >= bestCount && bestCount > 0 && bestBad * 4 < bestCount) {
                LOG_WARN("ObjectArray: stride %d accepted with null=%d >= valid=%d and bad=%d "
                         "-- if the real item is a MULTIPLE of %d whose extra field is lazily "
                         "null, this is a confident-looking half-pool. Check the per-stride "
                         "lines above for a larger candidate with ~2x the named count.",
                         bestStride, bestNull, bestCount, bestBad, bestStride);
            }
            s_itemSize = bestStride;   // s_itemObjOffset / s_isFlat already reflect this pass
            s_itemDetect = "detected";   // [W4-STRIDE-TENTATIVE]
            s_itemDetectValidated = bestHasNames ? bestNamed : bestCount;
            s_itemDetectProbes = bestProbes;
            s_layoutMode = (s_itemObjOffset != 0) ? Lineal::ItemLayoutMode::Unpacked57
                                                  : Lineal::ItemLayoutMode::Classic;
            if (s_itemObjOffset != 0) {
                LOG_INFO("ObjectArray: FUObjectItem size=%d, object-ptr offset=+0x%02X (UE5.7+ reordered item) — %d named, %d total, %d bad%s",
                         bestStride, s_itemObjOffset, bestNamed, bestCount, bestBad, s_isFlat ? " (flat)" : "");
            } else if (bestHasNames) {
                LOG_INFO("ObjectArray: FUObjectItem size detected as %d bytes (%d items with valid names, %d total valid, %d bad)",
                         bestStride, bestNamed, bestCount, bestBad);
            } else {
                LOG_INFO("ObjectArray: FUObjectItem size detected as %d bytes (%d items validated, no FName check)",
                         bestStride, bestCount);
            }
            return;
        }

        if (pass == 0) {
            LOG_INFO("ObjectArray: classic (+0x00) item detection weak (named=%d, count=%d, bad=%d) — retrying with UE5.7+ object-ptr offset +0x08",
                     bestNamed, bestCount, bestBad);
        }
    }

    // Neither DIRECT pass crossed the confidence threshold — fall back to the strongest
    // seen. A weak-but-real direct match still beats the unverified packed path, so the
    // tentative fallback takes precedence over packed detection below.
    s_itemObjOffset = gObjOff;
    s_isFlat = gFlat;
    if (gStride > 0 && (gHasNames ? gNamed : gCount) > 0) {
        s_itemSize = gStride;
        s_layoutMode = (gObjOff != 0) ? Lineal::ItemLayoutMode::Unpacked57
                                      : Lineal::ItemLayoutMode::Classic;
        const int validated = gHasNames ? gNamed : gCount;
        s_itemDetect = "tentative";   // [W4-STRIDE-TENTATIVE] published, not only logged
        s_itemDetectValidated = validated;
        s_itemDetectProbes = gProbes;
        LOG_WARN("ObjectArray: FUObjectItem size tentatively set to %d bytes, object-ptr offset +0x%02X (only %d items validated)",
                 gStride, gObjOff, validated);
        // Say what "tentative" COSTS, so it does not read as routine while the scan carries
        // on as though it were an answer. A validated count this far below the
        // probe budget is the signature of an ALIAS: the real item is a multiple of this
        // stride, so every k-th probe hits a real object and the rest are garbage — which
        // surfaces later as a suspiciously round "N% of objects named" and a scan that walks
        // almost nothing. If that is what you are looking at, the missing stride is the bug.
        if (validated * 4 < gProbes) {
            LOG_ERROR("ObjectArray: that is only %d of %d probes — treat every object count and "
                      "name below as UNTRUSTWORTHY. A real stride that is a MULTIPLE of %d "
                      "(e.g. %d) would validate all of them; if the object tree shows a round "
                      "fraction named, that multiple is missing from the candidate list.",
                      validated, gProbes, gStride, gStride * 2);
        }
        return;
    }

    // Both direct modes produced NOTHING — the dump would be empty. As a LAST RESORT try
    // the UE5.7+ PACKED FUObjectItem encoding (reconstruct the ptr from two split fields).
    // This path is *** UNVERIFIED *** (no shipping game uses it yet) and only runs here,
    // where there is nothing to regress — a wrong activation is no worse than the empty
    // dump it replaces, and it is loudly flagged.
    PackedProbeResult packed;
    if (TryDetectPacked(chunkTable, chunk0, packed)) {
        s_layoutMode    = Lineal::ItemLayoutMode::Packed57;
        s_itemSize      = packed.stride;   // 24 expected
        s_itemObjOffset = 0;               // unused for the object read under packing
        s_isFlat        = packed.isFlat;
        // [W4-STRIDE-TENTATIVE] The packed probe validated the stride; that the LAYOUT is unverified is
        // item_packed's to say (orthogonal).
        s_itemDetect = "detected";
        s_itemDetectValidated = packed.good;
        s_itemDetectProbes = packed.probed;
        LOG_WARN("ObjectArray: *** UNVERIFIED UE5.7+ PACKED FUObjectItem layout ACTIVATED *** "
                 "stride=%d %s, %d reconstructed (%d named) of %d probed. This packed encoding "
                 "has NEVER been validated against a real game — object addresses, serial numbers "
                 "and every downstream export (CE XML / CSX / Teleport) are BEST-EFFORT. "
                 "Constants: alignBits=%d, ptrMask=0x%llX (recalibrate via set_packed_consts if "
                 "names look wrong).",
                 packed.stride, packed.isFlat ? "(flat)" : "(chunked)",
                 packed.good, packed.named, packed.probed,
                 s_packedConsts.alignBits, (unsigned long long)s_packedConsts.ptrMaskBits);
        return;
    }

    // Even packed reconstruction failed — the layout is genuinely unrecognised.
    s_itemObjOffset = 0;
    LOG_WARN("ObjectArray: Could not auto-detect item size, keeping default %d", s_itemSize);
    LogPackedDiagnosticNegative();
}

void Init(uintptr_t gobjectsAddr) {
    s_arrayAddr = gobjectsAddr;
    DetectLayout(gobjectsAddr);
    DetectItemSize();
    LOG_INFO("ObjectArray: Initialized at 0x%llX, Count=%d, ItemSize=%d",
             static_cast<unsigned long long>(gobjectsAddr), GetCount(), s_itemSize);
}

void InitRecoveredStaticArray(uintptr_t base, int itemStride, int itemObjOffset, bool ue58, bool licensee) {
    if (ue58 || licensee)
        Init(base);
    else
        InitWithExtendedLayout(base, itemObjOffset == 0 ? itemStride : 0);
}

void InitWithExtendedLayout(uintptr_t gobjectsAddr, int forcedItemSize) {
    s_arrayAddr = gobjectsAddr;
    // UE5 chunked-extended: { Objects@+0x10, MaxElements@+0x20, NumElements@+0x24,
    // MaxChunks@+0x28, NumChunks@+0x2C }. Forced (no DetectLayout) — the caller has
    // already confirmed this layout by content (first objects resolve to clean names),
    // so we must not let relaxed auto-detection read NumElements at a wrong offset.
    s_layout = { 0x10, 0x20, 0x24, 0x28, 0x2C };
    s_isFlat = false;
    if (forcedItemSize > 0) {
        // Classic direct item: object pointer at +0x00. Obsidian's UE5.3 packs
        // FUObjectItem to 20 bytes (0x14) — auto-detection can mis-pick 24, so the
        // caller (which already verified this stride by content) forces it.
        s_itemSize = forcedItemSize;
        s_itemObjOffset = 0;
        s_layoutMode = Lineal::ItemLayoutMode::Classic;
        s_itemDetect = "forced";   // [W4-STRIDE-TENTATIVE] the caller verified this stride by content
        s_itemDetectValidated = 0;
        s_itemDetectProbes = 0;
        LOG_INFO("ObjectArray: Initialized (forced UE5-Extended, stride=%d) at 0x%llX, Count=%d",
                 forcedItemSize, static_cast<unsigned long long>(gobjectsAddr), GetCount());
    } else {
        DetectItemSize();
        LOG_INFO("ObjectArray: Initialized (forced UE5-Extended) at 0x%llX, Count=%d, ItemSize=%d",
                 static_cast<unsigned long long>(gobjectsAddr), GetCount(), s_itemSize);
    }
}

int32_t GetCount() {
    if (!s_arrayAddr) return 0;
    int32_t count = 0;
    Macht::ReadSafe(s_arrayAddr + s_layout.numElementsOffset, count);
    return count;
}

int32_t GetMax() {
    if (!s_arrayAddr) return 0;
    int32_t max = 0;
    Macht::ReadSafe(s_arrayAddr + s_layout.maxElementsOffset, max);
    return max;
}

int GetItemSize() {
    return s_itemSize;
}

bool IsFlat() {
    return s_isFlat;
}

int GetObjectsOffset() {
    return s_layout.objectsOffset;
}

// Within-item byte offset of the UObject* for the two DIRECT layouts (0x00 classic,
// 0x08 UE5.7+ unpacked). Meaningless under Packed57 (reconstructed, not stored) — the
// CE-chain caller in Fern guards on IsPacked() before using this.
int GetItemObjOffset() {
    return s_itemObjOffset;
}

bool IsPacked() {
    return s_layoutMode == Lineal::ItemLayoutMode::Packed57;
}

// [W4-STRIDE-TENTATIVE] The stride verdict (see Aura.h). Set by DetectItemSize / InitWithExtendedLayout only.
const char* GetItemDetect() { return s_itemDetect; }
int GetItemDetectValidated() { return s_itemDetectValidated; }
int GetItemDetectProbes() { return s_itemDetectProbes; }

// Runtime calibration for the *** UNVERIFIED *** packed reconstruction. Lets the first
// real packed game tune alignBits / ptrMaskBits (and optionally the serial offset) and
// force-activate packed mode without a rebuild. force=true switches s_layoutMode to
// Packed57 unconditionally (used by the set_packed_consts pipe command to dry-run the
// reconstruction against a game even when normal detection chose a direct mode).
void SetPackedConsts(int alignBits, uint64_t ptrMaskBits, bool force, int serialOff) {
    if (alignBits > 0)   s_packedConsts.alignBits   = alignBits;
    if (ptrMaskBits != 0) s_packedConsts.ptrMaskBits = ptrMaskBits;
    if (serialOff >= 0)  s_packedSerialOff = serialOff;
    if (force) {
        s_layoutMode = Lineal::ItemLayoutMode::Packed57;
        s_itemObjOffset = 0;
        LOG_WARN("ObjectArray: *** packed mode FORCE-ENABLED via SetPackedConsts *** "
                 "alignBits=%d, ptrMask=0x%llX, serialOff=0x%X, stride=%d. This is an "
                 "UNVERIFIED layout — reconstructed addresses are best-effort.",
                 s_packedConsts.alignBits, (unsigned long long)s_packedConsts.ptrMaskBits,
                 s_packedSerialOff, s_itemSize);
    } else {
        LOG_INFO("ObjectArray: packed consts updated: alignBits=%d, ptrMask=0x%llX, serialOff=0x%X",
                 s_packedConsts.alignBits, (unsigned long long)s_packedConsts.ptrMaskBits,
                 s_packedSerialOff);
    }
}

uintptr_t GetByIndex(int32_t index) {
    if (!s_arrayAddr || index < 0 || index >= GetCount()) return 0;

    // Read array base pointer
    uintptr_t arrayBase = 0;
    if (!Macht::ReadSafe(s_arrayAddr + s_layout.objectsOffset, arrayBase) || !arrayBase) return 0;
    arrayBase = DecryptObjectPtr(arrayBase);

    uintptr_t itemAddr = 0;

    if (s_isFlat) {
        // Flat (non-chunked): items are at arrayBase + index * itemSize
        itemAddr = arrayBase + static_cast<uintptr_t>(index) * s_itemSize;
    } else {
        // Chunked: arrayBase is a chunk table, each chunk holds OBJECTS_PER_CHUNK items
        int32_t chunkIndex = index / Grimoire::OBJECTS_PER_CHUNK;
        int32_t withinChunk = index % Grimoire::OBJECTS_PER_CHUNK;

        uintptr_t chunk = 0;
        if (!Macht::ReadSafe(arrayBase + chunkIndex * sizeof(uintptr_t), chunk) || !chunk) return 0;

        itemAddr = chunk + static_cast<uintptr_t>(withinChunk) * s_itemSize;
    }

    if (s_layoutMode == Lineal::ItemLayoutMode::Packed57) {
        // *** UNVERIFIED *** UE5.7+ packed item: UObject* is split across two fields.
        uint64_t flags = 0; uint32_t ptrLow = 0;
        if (!Macht::ReadSafe(itemAddr, flags))         return 0;
        if (!Macht::ReadSafe(itemAddr + 0x08, ptrLow)) return 0;
        return Lineal::Reconstruct(flags, ptrLow, s_packedConsts);
    }

    uintptr_t object = 0;
    Macht::ReadSafe(itemAddr + s_itemObjOffset, object);  // +0x00 classic, +0x08 UE5.7+
    return object;
}

// The address of the FUObjectItem at `index`, or 0. Shared by the per-item field readers below.
static uintptr_t ItemAddrOf(int32_t index) {
    if (!s_arrayAddr || index < 0 || index >= GetCount()) return 0;

    uintptr_t arrayBase = 0;
    if (!Macht::ReadSafe(s_arrayAddr + s_layout.objectsOffset, arrayBase) || !arrayBase)
        return 0;
    arrayBase = DecryptObjectPtr(arrayBase);

    if (s_isFlat)
        return arrayBase + static_cast<uintptr_t>(index) * s_itemSize;
    int32_t chunkIndex  = index / Grimoire::OBJECTS_PER_CHUNK;
    int32_t withinChunk = index % Grimoire::OBJECTS_PER_CHUNK;
    uintptr_t chunk = 0;
    if (!Macht::ReadSafe(arrayBase + chunkIndex * sizeof(uintptr_t), chunk) || !chunk)
        return 0;
    return chunk + static_cast<uintptr_t>(withinChunk) * s_itemSize;
}

bool GetItemFlags(int32_t index, uint32_t& flags) {
    if (s_layoutMode != Lineal::ItemLayoutMode::Classic || s_itemObjOffset != 0) return false;
    const uintptr_t itemAddr = ItemAddrOf(index);
    return itemAddr && Macht::ReadSafe(itemAddr + 0x08, flags);
}

int32_t GetSerialNumber(int32_t index) {
    const uintptr_t itemAddr = ItemAddrOf(index);
    if (!itemAddr) return 0;

    // The whole offset rule lives in Lineal so it can be unit-pinned. A size-only rule
    // (`s_itemSize >= 24 ? 0x10 : 0x0C`) returns 0x0C for the reachable 20-byte packed
    // item, which reads ClusterRootIndex and makes every weak reference look stale.
    const int serialOff = Lineal::SerialOffsetForLayout(
        s_layoutMode, s_itemSize, s_itemObjOffset, s_packedSerialOff);

    int32_t serial = 0;
    Macht::ReadSafe(itemAddr + serialOff, serial);
    return serial;
}

bool ForEach(std::function<bool(int32_t idx, uintptr_t obj)> cb) {
    int32_t count = GetCount();
    for (int32_t i = 0; i < count; ++i) {
        if ((i & 0xFFF) == 0 && Tot::Requested()) {
            Sein::Warn("PIPE:scan", "Aura::ForEach: aborted (client gone / shutdown)");
            // [P1-ENUMNAMES] Say so: the callback did NOT see every object, and a cancelled
            // DetectUEnumNames must not read that as "no known enum here" and latch FAILED for the process.
            return false;
        }
        uintptr_t obj = GetByIndex(i);
        if (obj != 0) {
            if (!cb(i, obj)) break;
        }
    }
    return true;   // walked to the end, or the callback stopped it on purpose
}

uintptr_t FindByName(const std::string& name, bool* aborted) {
    if (name.empty()) return 0;   // a name that does not read decodes to nothing, and would match
    // The object whose name, FName number included, is `name` wins: that is how the walker and every search row name
    // it. Failing that, the first object whose name WITHOUT its number is `name`, so a bare name typed by hand or kept
    // in a script still finds a numbered object.
    uintptr_t exact = 0, byBase = 0;
    const bool whole = ForEach([&](int32_t /*idx*/, uintptr_t obj) -> bool {
        int32_t comp = 0, number = 0;
        if (!Macht::ReadSafe(obj + Grimoire::OFF_UOBJECT_NAME, comp)) return true;
        Macht::ReadSafe(obj + Grimoire::OFF_UOBJECT_NAME + DynOff::FNAME_NUMBER, number);

        if (const int at = DynOff::FNameDisplayOffset(); at >= 0) {   // [VND583-07] as the walker names it
            int32_t display = 0;
            if (Macht::ReadSafe(obj + Grimoire::OFF_UOBJECT_NAME + at, display)) comp = Serie::TextIndex(comp, display);
        }
        const std::string base = Serie::GetString(comp);
        if (number == 0) {
            if (base != name) return true;
            exact = obj;
            return false;
        }
        if (!byBase && base == name) byBase = obj;
        // The numbered form is the base plus a suffix: decode it only when `name` could be it.
        if (name.size() > base.size() && name.compare(0, base.size(), base) == 0
            && Serie::GetString(comp, number) == name) {
            exact = obj;
            return false;
        }
        return true;
    });
    if (!whole && aborted) *aborted = true;
    return exact ? exact : byBase;
}

uintptr_t FindByFullName(const std::string& fullName, bool* aborted) {
    // Resolve an object written as a PATH ("/Script/Engine.Actor"), as opposed to
    // FindByName's bare-FName match ("Actor"). `ue5_dissect.lua`'s `createFromPath`
    // (whose interactive dialog is PRE-FILLED with "/Script/Engine.Actor") reaches it
    // through `UE5_FindObject` and FindByNameOrPath.
    //
    // Two-stage match, and the order is the point: `Ubel::GetFullName` walks the
    // whole Outer chain and allocates, so running it on all ~85K objects would make
    // this far slower than the scan it supports. The FName pre-filter reduces that
    // to the handful of objects that share the leaf name.
    const std::string wantPath = CanonicalizeObjectPath(fullName);
    if (wantPath.empty()) return 0;
    const std::string wantLeaf = PathLeafName(fullName);
    if (wantLeaf.empty()) return 0;

    uintptr_t result = 0;
    const bool whole = ForEach([&](int32_t /*idx*/, uintptr_t obj) -> bool {
        // Cheap gate first — see above. The leaf of a full name carries the FName number, so this one does too.
        if (Ubel::ReadFNameAt(obj, Grimoire::OFF_UOBJECT_NAME) != wantLeaf) return true;

        if (CanonicalizeObjectPath(Ubel::GetFullName(obj)) == wantPath) {
            result = obj;
            return false;  // Stop iteration
        }
        return true;
    });
    if (!whole && aborted) *aborted = true;
    return result;
}

uintptr_t FindByNameOrPath(const std::string& query, bool* aborted) {
    // The single entry point every "find me this object" caller should use.
    //
    // A path is tried FIRST when the query carries a separator, because a path is
    // the more specific request: "/Game/Maps/Foo.Foo" and "/Game/Other/Foo.Foo"
    // share the leaf name "Foo", and answering either with whichever FName the
    // GObjects walk reached first is a wrong answer that looks like a right one.
    // Bare names cost a single pass — LooksLikeObjectPath is false, so FindByName
    // runs directly.
    if (LooksLikeObjectPath(query)) {
        if (uintptr_t byPath = FindByFullName(query, aborted)) return byPath;
        // Deliberate fallback: an object whose FName legitimately contains a '.'
        // (asset names do) would otherwise become unreachable through this path.
    }
    return FindByName(query, aborted);
}

SearchResultSet SearchByName(const std::string& query, int maxResults, bool instancesOnly) {
    SearchResultSet rset;

    // Whitespace-separated terms are ANDed; each term matches the object name OR the
    // class name (field-level OR) — mirrors the client ObjectTreeFilter so the top
    // Search box behaves like the bottom filter (class-aware + space=AND). The pipe
    // handler already rejects an empty query string; empty terms would match-all.
    const std::vector<std::string> terms = SplitLowerKeywords(query);

    int32_t count = GetCount();
    rset.scanned = count;
    for (int32_t i = 0; i < count && static_cast<int>(rset.results.size()) < maxResults; ++i) {
        if ((i & 0xFFF) == 0 && Tot::Requested()) {
            Sein::Warn("PIPE:search", "SearchByName: aborted (client gone / shutdown)");
            rset.aborted = true;
            break;  // return partial result
        }
        uintptr_t obj = GetByIndex(i);
        if (!obj) continue;
        rset.nonNull++;

        // Object name with its FName number, as the walker shows it; the terms match that string.
        const std::string objName = Ubel::ReadFNameAt(obj, Grimoire::OFF_UOBJECT_NAME);
        if (objName.empty()) continue;
        rset.named++;

        // Resolve class — its name is needed for the class-name match, the
        // instances-only gate, and the returned row.
        uintptr_t cls = 0;
        std::string clsName;
        if (Macht::ReadSafe(obj + Grimoire::OFF_UOBJECT_CLASS, cls) && cls) {
            clsName = Ubel::ReadFNameAt(cls, Grimoire::OFF_UOBJECT_NAME);
        }

        // Instances-only gate: drop the reflection/type layer (UClass / UFunction /
        // UScriptStruct / UEnum / UPackage, UE4 FooProperty) so only live instances remain.
        if (instancesOnly && IsReflectionMetaClass(clsName)) continue;

        // space=AND: every term must hit the object name OR the class name.
        if (!MatchesAllKeywords(terms, objName, clsName)) continue;

        SearchResult sr;
        sr.addr = obj;
        sr.index = i;
        sr.name = objName;
        sr.className = clsName;
        sr.classAddr = cls;

        // Get outer
        Macht::ReadSafe(obj + DynOff::UOBJECT_OUTER, sr.outer);

        rset.results.push_back(std::move(sr));
    }

    // Early-exit at the cap means "at least maxResults matched" — report truncation the
    // same way FindInstancesByClass does on its cheap path so the UI can flag "more
    // exist; narrow the search, or Reload + filter for the whole pool".
    rset.truncated = (static_cast<int>(rset.results.size()) >= maxResults);
    return rset;
}

// TemplateOf with a per-walk memo of the outer-chain half; defined beside TemplateOf.
static TemplateInfo TemplateOfImpl(uintptr_t obj, std::unordered_map<uintptr_t, uintptr_t>* outerMemo,
                                   const std::string* knownName = nullptr);

SearchResultSet FindObjectsWithOuter(uintptr_t outer, int maxResults) {
    SearchResultSet rset;
    if (!outer) return rset;
    if (maxResults < 1) maxResults = 1;
    const int32_t count = GetCount();
    rset.scanned = count;
    for (int32_t i = 0; i < count; ++i) {
        if ((i & 0xFFF) == 0 && Tot::Requested()) {
            Sein::Warn("PIPE:find", "FindObjectsWithOuter: aborted (client gone / shutdown)");
            rset.aborted = true;
            break;
        }
        const uintptr_t obj = GetByIndex(i);
        if (!obj) continue;
        rset.nonNull++;
        uintptr_t objOuter = 0;
        if (!Macht::ReadSafe(obj + DynOff::UOBJECT_OUTER, objOuter) || objOuter != outer) continue;
        // Walk on past the cap so `truncated` is a fact, not a guess: the walk reads one pointer per object.
        if (static_cast<int>(rset.results.size()) >= maxResults) {
            rset.truncated = true;
            continue;
        }
        SearchResult sr;
        sr.addr  = obj;
        sr.index = i;
        sr.outer = outer;
        // With the FName number: siblings of one Outer often differ by nothing else.
        sr.name = Ubel::GetName(obj);
        uintptr_t cls = 0;
        if (Macht::ReadSafe(obj + Grimoire::OFF_UOBJECT_CLASS, cls) && cls) {
            sr.classAddr = cls;
            sr.className = Ubel::GetName(cls);
        }
        if (!sr.className.empty()) rset.named++;
        rset.results.push_back(std::move(sr));
    }
    return rset;
}

SearchResultSet FindInstancesByClass(const std::string& className, bool exactMatch, int maxResults, bool newestFirst, const std::string& nameFilter, const std::vector<std::string>& excludeClasses, bool buildHistogram, bool skipTemplates) {
    SearchResultSet rset;
    std::unordered_map<uintptr_t, uintptr_t> outerMemo;   // TemplateOfImpl's, for skipTemplates
    int templatesSkipped = 0;

    // Convert queries to lowercase for case-insensitive comparison
    std::string lowerQuery = className;
    for (auto& c : lowerQuery) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    std::string lowerName = nameFilter;
    for (auto& c : lowerName) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));

    // An empty class query means "match any class" (object-name-only search).
    const bool matchAnyClass = lowerQuery.empty();
    // An empty name query means "no object-name gate".
    const bool gateByName = !lowerName.empty();

    // Server-side class-noise exclusion — EXACT, case-SENSITIVE (names came from a
    // prior histogram, correctly cased; folding case here would over-exclude a game
    // class that merely shares a substring with an engine class).
    const std::unordered_set<std::string> excludeSet(excludeClasses.begin(), excludeClasses.end());
    const bool hasExclude = !excludeSet.empty();

    // Full-pool class tally (only when the picker needs it). Counted over EVERY row
    // that satisfies the class+name query, BEFORE the exclude-skip and INDEPENDENTLY
    // of the result cap — so an excluded class (or one whose instances all sit past
    // the cap) still shows in the Top-N and stays untickable.
    std::unordered_map<std::string, int> histMap;
    // Matched rows that survived the exclude filter (may exceed results.size() when
    // the cap truncated the returned list — that's what drives `truncated`).
    int matchedNonExcluded = 0;

    int32_t count = GetCount();
    rset.scanned = count;
    // `n` is the visit counter (0..count); `i` is the real GObjects index, walked
    // high->low when newestFirst so the most-recently-allocated matches (the newest
    // runtime spawns) are the ones kept under the maxResults cap. Default low->high
    // keeps the oldest (CDO / class-default / earliest instances).
    //
    // buildHistogram=false (internal callers): keep the cheap early-exit at the cap.
    // buildHistogram=true (pipe): walk ALL of GObjects so the histogram is complete.
    for (int32_t n = 0; n < count; ++n) {
        if (!buildHistogram && static_cast<int>(rset.results.size()) >= maxResults)
            break;   // cheap path: stop collecting once the cap is full
        int32_t i = newestFirst ? (count - 1 - n) : n;
        if ((n & 0xFFF) == 0 && Tot::Requested()) {
            Sein::Warn("PIPE:find", "FindInstancesByClass: aborted (client gone / shutdown)");
            rset.aborted = true;
            break;  // return partial result
        }
        uintptr_t obj = GetByIndex(i);
        if (!obj) continue;
        rset.nonNull++;

        // Read ClassPrivate
        uintptr_t cls = 0;
        if (!Macht::ReadSafe(obj + Grimoire::OFF_UOBJECT_CLASS, cls) || !cls) continue;

        // The class's name with its FName number, as the walker shows it.
        const std::string clsName = Ubel::ReadFNameAt(cls, Grimoire::OFF_UOBJECT_NAME);
        if (clsName.empty()) continue;
        rset.named++;

        // Class match (skipped entirely for object-name-only search):
        // exact (equality) or partial (substring), case-insensitive.
        if (!matchAnyClass) {
            std::string lowerClsName = clsName;
            for (auto& c : lowerClsName) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));

            if (exactMatch) {
                if (lowerClsName != lowerQuery) continue;
            } else {
                if (lowerClsName.find(lowerQuery) == std::string::npos) continue;
            }
        }

        // Object name with its FName number, as the walker names it: instances of one class often differ by nothing
        // else, and the name gate below sees the same string, so a name copied from the walker finds its object.
        // Uncached, unlike Ubel::GetName: a name-only search names the whole pool, and that cache would keep them all.
        const std::string objName = Ubel::ReadFNameAt(obj, Grimoire::OFF_UOBJECT_NAME);

        // Object-name gate (case-insensitive substring), when requested.
        if (gateByName) {
            std::string lowerObjName = objName;
            for (auto& c : lowerObjName) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            if (lowerObjName.find(lowerName) == std::string::npos) continue;
        }

        // [LISTINSTANCES-KEEPS-TEMPLATES] A caller that WRITES to the pool asks for no template: not a match at all, so
        // it neither takes a cap slot nor reaches the histogram. Templates are built at class load and sit at the low
        // indices this walk reaches first.
        if (skipTemplates && TemplateOfImpl(obj, &outerMemo, &objName).kind != TemplateKind::None) {
            ++templatesSkipped;
            continue;
        }

        // This row satisfies the class+name query. Tally it PRE-exclude (full pool)
        // so the picker can still surface — and untick — an excluded/past-cap class.
        if (buildHistogram) ++histMap[clsName];

        // Server-side class-noise skip: excluded classes never consume a cap slot,
        // so a wanted instance that today sits past the cap survives the exclusion.
        if (hasExclude && excludeSet.count(clsName)) continue;
        ++matchedNonExcluded;

        // Collect into the returned list only until the cap is full; past that we
        // keep scanning purely to finish the histogram (buildHistogram path).
        if (static_cast<int>(rset.results.size()) < maxResults) {
            SearchResult sr;
            sr.addr = obj;
            sr.index = i;
            sr.name = objName;
            sr.className = clsName;
            sr.classAddr = cls;   // ClassPrivate read above — key for find_functions_by_class

            // Read outer
            Macht::ReadSafe(obj + DynOff::UOBJECT_OUTER, sr.outer);

            rset.results.push_back(std::move(sr));
        }
    }

    // truncated now means "more non-excluded matches exist than the cap returned".
    // On the cheap internal path matchedNonExcluded stops at the cap (we break), so
    // fall back to the classic "hit the cap" test there.
    rset.truncated = buildHistogram
        ? (matchedNonExcluded > static_cast<int>(rset.results.size()))
        : (static_cast<int>(rset.results.size()) >= maxResults);

    // Materialize + sort the histogram (count desc, then name asc — mirrors the
    // value-scan picker shape).
    if (buildHistogram) {
        rset.classHistogram.reserve(histMap.size());
        for (const auto& kv : histMap) rset.classHistogram.emplace_back(kv.first, kv.second);
        std::sort(rset.classHistogram.begin(), rset.classHistogram.end(),
                  [](const std::pair<std::string, int>& a, const std::pair<std::string, int>& b) {
                      if (a.second != b.second) return a.second > b.second;   // count desc
                      return a.first < b.first;                               // name asc
                  });
        rset.classDistinct = static_cast<int>(rset.classHistogram.size());
    }

    rset.templatesSkipped = templatesSkipped;
    Sein::Info("PIPE:find", "FindInstancesByClass class='%s' name='%s': %d found%s, scanned=%d, nonNull=%d, named=%d, distinct=%d, excluded=%d, templates=%d",
                 className.c_str(), nameFilter.c_str(), (int)rset.results.size(),
                 rset.truncated ? " (capped)" : "", rset.scanned, rset.nonNull, rset.named,
                 rset.classDistinct, (int)excludeSet.size(), templatesSkipped);
    return rset;
}

// True when `cls` itself, or any class in its super chain, is named
// `lowerName` (already lowercased). The case-insensitive sibling of
// ClassDerivesFromAny — that one takes a set of correctly-cased engine base
// names, this one takes a single name that reached us over the pipe, where
// FindInstancesByClass has always folded case. Bounded at 64 levels for the
// same reason: real super-chains are ~5-10 deep, so a longer one means a
// corrupt or recycled UClass pointer, not a deep hierarchy.
static bool ClassChainMatchesLower(uintptr_t cls, const std::string& lowerName) {
    for (int guard = 0; cls && guard < 64; ++guard) {
        std::string n = Ubel::GetName(cls);
        for (auto& c : n) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        if (n == lowerName) return true;
        uintptr_t super = 0;
        if (!Macht::ReadSafe(cls + static_cast<uintptr_t>(DynOff::USTRUCT_SUPER), super)
            || !super || super == cls)
            break;
        cls = super;
    }
    return false;
}

SearchResultSet FindInstancesDerivedFrom(const std::string& baseClassName, int maxResults,
                                         uintptr_t outerFilter, int32_t* totalOut) {
    SearchResultSet rset;
    if (totalOut) *totalOut = 0;
    if (baseClassName.empty() || maxResults <= 0) return rset;

    std::string lowerQuery = baseClassName;
    for (auto& c : lowerQuery) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));

    // Per-UClass verdict cache. The chain walk costs one FName resolve per
    // level, and GObjects holds 10^5-10^6 objects spread over 10^3-10^4
    // distinct classes — caching by UClass* turns a per-OBJECT walk into a
    // per-CLASS one, which is what makes "AActor and everything under it"
    // affordable at all.
    std::unordered_map<uintptr_t, bool> derivedCache;
    std::unordered_map<uintptr_t, uintptr_t> outerMemo;   // TemplateOfImpl's
    int templatesSkipped = 0;
    const auto t0 = std::chrono::steady_clock::now();

    int32_t count = GetCount();
    rset.scanned = count;
    int32_t matchTotal = 0;   // matches BEFORE the cap — exact when totalOut was asked for
    for (int32_t i = 0; i < count; ++i) {
        // When the caller asked for an exact total we must keep COUNTING past the cap
        // and stop only APPENDING; otherwise `total` degenerates into the page size and
        // a 500-actor page is indistinguishable from a 500-actor level.
        if (!totalOut && static_cast<int>(rset.results.size()) >= maxResults) break;
        if ((i & 0xFFF) == 0 && Tot::Requested()) {
            Sein::Warn("PIPE:find", "FindInstancesDerivedFrom: aborted (client gone / shutdown)");
            rset.aborted = true;   // the total is INCOMPLETE — callers must not publish it
            break;   // return partial result
        }
        uintptr_t obj = GetByIndex(i);
        if (!obj) continue;
        rset.nonNull++;

        // Outer gate FIRST when filtering: one 8-byte read per pool entry, versus a
        // class read + a memo probe + an FName decode. Ordering this cheapest-first is
        // what makes an outer-filtered pass affordable over a 10^5-10^6 object pool.
        uintptr_t objOuter = 0;
        if (outerFilter) {
            if (!Macht::ReadSafe(obj + DynOff::UOBJECT_OUTER, objOuter)) continue;
            if (objOuter != outerFilter) continue;
        }

        uintptr_t cls = 0;
        if (!Macht::ReadSafe(obj + Grimoire::OFF_UOBJECT_CLASS, cls) || !cls) continue;

        bool isDerived;
        auto it = derivedCache.find(cls);
        if (it != derivedCache.end()) {
            isDerived = it->second;
        } else {
            isDerived = ClassChainMatchesLower(cls, lowerQuery);
            derivedCache.emplace(cls, isDerived);
        }
        if (!isDerived) continue;

        const std::string objName = Ubel::ReadFNameAt(obj, Grimoire::OFF_UOBJECT_NAME);   // FName number included
        if (objName.empty()) continue;
        rset.named++;

        // Template skip, and it has to happen HERE — before the cap. A base like
        // AActor is the ancestor of thousands of classes, EVERY one of which
        // contributes a Default__ object, and templates are constructed at
        // class-load time so they sit at the LOW GObjects indices this walk
        // reaches first. A caller that filtered afterwards would be handed
        // maxResults templates and not one live instance.
        // [LISTINSTANCES-KEEPS-TEMPLATES] Every template, not only the Default__ object: its default subobjects
        // and a Blueprint's component templates too (TemplateOf). A pool that is written to must hold none: what
        // a template holds, every later spawn copies. With an outer filter the pool is one object's children, and
        // a template's outer is a package, a class or a class default object: the name alone keeps a level's
        // actors off the flags word, which TemplateOf reads at a fixed offset no probe confirms.
        const bool isTemplate = outerFilter
            ? objName.rfind("Default__", 0) == 0
            : TemplateOfImpl(obj, &outerMemo, &objName).kind != TemplateKind::None;
        if (isTemplate) { ++templatesSkipped; continue; }

        ++matchTotal;
        if (static_cast<int>(rset.results.size()) >= maxResults) continue;   // count, don't append

        SearchResult sr;
        sr.addr      = obj;
        sr.index     = i;
        sr.name      = objName;
        sr.className = Ubel::GetName(cls);   // the CONCRETE class, not the queried base
        sr.classAddr = cls;
        if (outerFilter) sr.outer = objOuter;                    // already read above
        else Macht::ReadSafe(obj + DynOff::UOBJECT_OUTER, sr.outer);
        rset.results.push_back(std::move(sr));
    }

    if (totalOut) *totalOut = matchTotal;
    rset.templatesSkipped = templatesSkipped;
    // ONE source for "is this a page or the whole set". When an exact total was asked
    // for, derive the flag from it — a second flag computed by a different code path can
    // disagree with the total, and this handler's caller publishes `truncated`.
    rset.truncated = totalOut ? (matchTotal > maxResults)
                             : (static_cast<int>(rset.results.size()) >= maxResults);

    // templates= makes a misread flags word diagnosable (every candidate passed over); ms= is the walk's cost.
    const long long ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                             std::chrono::steady_clock::now() - t0).count();
    Sein::Info("PIPE:find", "FindInstancesDerivedFrom base='%s': %d live instance(s)%s over %d distinct class(es), "
                 "templates=%d, scanned=%d, nonNull=%d, ms=%lld",
                 baseClassName.c_str(), (int)rset.results.size(),
                 rset.truncated ? " (capped)" : "",
                 (int)derivedCache.size(), templatesSkipped, rset.scanned, rset.nonNull, ms);
    return rset;
}

// [FINDINSTANCE-SUBSTRING-USERFACING] One walk for the class lookups below -- two copies of such a walk drifted before
// (Mimic's "reuse existing logic" twin). Their differences are the InstanceWalk fields. The one about an object that a
// class named `skipOuterOf` is, or owns, decides the most: a STATE read must never take it, so it is dropped there; a
// user's invoke takes it before a class-default object, which has no owner to act through, so it ranks last among
// the live ones.
namespace {
struct InstanceWalk {
    const char* who;           // the log line's name
    std::string skipOuterOf;   // "" = none
    bool keepSkipped;          // rank a skipped object last instead of dropping it
    bool partialFallback;      // a name no deriving object answers to is matched as part of a class name
    bool preferExact = false;  // a live object of the named class itself before a subclass's met first
    bool skipGarbage = false;  // pass over a destroyed object GC has not collected yet
    uintptr_t rootClass = 0;   // the class meant, by address; 0 = by name [INVOKE-CLASS-PATH-2027-01-01]
};

// [LOG-NOISE-CDO-POLL] 2026-12-11 Some callers ask the same question on every UI poll (the Debug Camera state read
// behind get_holds, every two seconds). An answer is worth its level the first time and whenever it changes; the same
// answer again is a DEBUG line, or a Shipping title's CDO-only answer at WARN buries every real warning. Keyed per
// caller and question, so one caller's repeat never quiets another's first answer.
using PickLogFn = void (*)(const char*, const char*, ...);
std::mutex s_pickAnswerMu;
std::unordered_map<std::string, std::pair<int, uintptr_t>> s_lastPickAnswer;   // answer kind, object
// An answer kind no UserPick value has: objects of a subclass exist but none answers. It returns None like "not found",
// and must not read as a repeat of it.
constexpr int kAnswerSubclassOnly = -1;
}

// `level` when the answer is new for this caller and question, Sein::Debug when it repeats the last one. Records it.
static PickLogFn PickLogLevel(PickLogFn level, const InstanceWalk& how, const std::string& className, int answer,
                              uintptr_t obj) {
    std::string key = std::string(how.who) + '\x1f' + className + '\x1f' + how.skipOuterOf + '\x1f' + std::to_string(how.rootClass);
    std::lock_guard<std::mutex> lk(s_pickAnswerMu);
    const auto it = s_lastPickAnswer.find(key);
    if (it != s_lastPickAnswer.end()) {
        const bool repeats = it->second.first == answer && it->second.second == obj;
        it->second = { answer, obj };
        return repeats ? &Sein::Debug : level;
    }
    if (s_lastPickAnswer.size() >= Grimoire::AURA_PICK_ANSWER_MEMO_MAX) s_lastPickAnswer.clear();
    s_lastPickAnswer.emplace(std::move(key), std::make_pair(answer, obj));
    return level;
}

static PickLogFn PickLogLevel(PickLogFn level, const InstanceWalk& how, const std::string& className, UserPick pick,
                              uintptr_t obj) {
    return PickLogLevel(level, how, className, static_cast<int>(pick), obj);
}

static std::string LowerAscii(std::string s) {
    for (auto& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

static UserInstance WalkForInstance(const std::string& className, const InstanceWalk& how) {
    // [SEETHRU-PROBE-SUBSTRING] One walk, derivation-gated -- the contract is in Aura.h. The CDO fallback is picked up
    // DURING the walk rather than by a second scan: a function library has no live instance, so the walk always runs
    // to the end for one, and a second pass would double the cost.
    UserInstance r;
    if (className.empty()) return r;
    const std::string lowerQuery = LowerAscii(className);
    const std::string lowerSkip  = LowerAscii(how.skipOuterOf);
    const auto isQueryClass = [&](uintptr_t c, const std::string& lowerName) {
        return how.rootClass ? c == how.rootClass : lowerName == lowerQuery;
    };

    // Per distinct UClass, one super-chain walk (bounded like ClassChainMatchesLower): does it derive from the query,
    // and was a class named `skipOuterOf` met strictly BEFORE the query's own level -- an object that IS such a class,
    // reached through a base (PlayerController, Actor). Naming that class itself meets the query first.
    // `exact`: the class IS the query, not a subclass of it.
    struct Verdict { bool derives = false; bool viaSkip = false; bool exact = false; };
    std::unordered_map<uintptr_t, Verdict> verdicts;
    auto verdictOf = [&](uintptr_t cls) {
        auto it = verdicts.find(cls);
        if (it != verdicts.end()) return it->second;
        Verdict v;
        bool metSkip = false;
        uintptr_t c = cls;
        for (int guard = 0; c && guard < 64; ++guard) {
            const std::string n = LowerAscii(Ubel::GetName(c));
            if (isQueryClass(c, n)) { v.derives = true; v.viaSkip = metSkip; v.exact = guard == 0; break; }
            if (!lowerSkip.empty() && n == lowerSkip) metSkip = true;
            uintptr_t super = 0;
            if (!Macht::ReadSafe(c + static_cast<uintptr_t>(DynOff::USTRUCT_SUPER), super) || !super || super == c)
                break;
            c = super;
        }
        verdicts.emplace(cls, v);
        return v;
    };
    std::unordered_map<uintptr_t, bool> skipClasses;   // per UClass: derives from `skipOuterOf`
    auto isSkipClass = [&](uintptr_t cls) {
        auto sk = skipClasses.find(cls);
        return sk != skipClasses.end() ? sk->second
                                       : skipClasses.emplace(cls, ClassChainMatchesLower(cls, lowerSkip)).first->second;
    };
    // Owned, the UObject way: some object up the OUTER chain is of a class deriving from `skipOuterOf`. The whole
    // chain, not the immediate outer: a CheatManager's extension sits two hops below the Debug Camera controller.
    auto ownedBySkip = [&](uintptr_t obj) {
        uintptr_t o = obj;
        for (int hop = 0; hop < Grimoire::AURA_USERPICK_MAX_OUTER_HOPS; ++hop) {
            uintptr_t outer = 0, outerCls = 0;
            if (!Macht::ReadSafe(o + DynOff::UOBJECT_OUTER, outer) || !outer || outer == o) return false;
            if (!Macht::ReadSafe(outer + Grimoire::OFF_UOBJECT_CLASS, outerCls) || !outerCls) return false;
            if (isSkipClass(outerCls)) return true;
            o = outer;
        }
        return false;
    };
    // Owned, the actor way: an actor the controller spawned (its HUD, its PlayerCameraManager, its spectator pawn) has
    // the LEVEL as its outer, and the controller as its AActor::Owner -- a reflected object property, found per class
    // by name. -1 = the class has none.
    std::unordered_map<uintptr_t, int32_t> ownerOffsets;
    auto ownerOffsetOf = [&](uintptr_t cls) {
        auto it = ownerOffsets.find(cls);
        if (it != ownerOffsets.end()) return it->second;
        FieldInfo f{};
        const int32_t off = Ubel::FindField(cls, Grimoire::AURA_USERPICK_OWNER_PROPERTY, nullptr, nullptr, nullptr, f)
                            && f.TypeName == "ObjectProperty" ? f.Offset : -1;
        ownerOffsets.emplace(cls, off);
        return off;
    };
    auto actorOwnedBySkip = [&](uintptr_t obj, uintptr_t cls) {
        uintptr_t o = obj, c = cls;
        for (int hop = 0; hop < Grimoire::AURA_USERPICK_MAX_OUTER_HOPS; ++hop) {
            const int32_t off = ownerOffsetOf(c);
            if (off < 0) return false;
            uintptr_t owner = 0, ownerCls = 0;
            if (!Macht::ReadSafe(o + static_cast<uintptr_t>(off), owner) || !owner || owner == o) return false;
            if (!Macht::ReadSafe(owner + Grimoire::OFF_UOBJECT_CLASS, ownerCls) || !ownerCls) return false;
            if (isSkipClass(ownerCls)) return true;
            o = owner;
            c = ownerCls;
        }
        return false;
    };
    std::unordered_map<uintptr_t, bool> partialClasses;   // per UClass: its own name contains the query

    uintptr_t cdo = 0, cdoCls = 0, skipped = 0, skippedCls = 0;
    uintptr_t subLive = 0, subLiveCls = 0;   // preferExact: the first live object of a subclass, held for the end
    // For the closing line: a pick that says "nothing" while destroyed objects were passed over, or a misread garbage
    // flag that passed over live ones, must show in the log -- one number, not a line per object. Once a subclass's
    // object is held, only objects of the class itself are looked at, so the count stops for the rest.
    int32_t garbagePassed = 0;
    bool exactPassed = false;   // an object of the class itself was passed over (a Debug Camera's, or destroyed)
    auto destroyedNote = [&] {
        return garbagePassed ? " (passed over " + std::to_string(garbagePassed) + " destroyed)" : std::string();
    };
    uintptr_t partialFirst = 0, partialFirstCls = 0, partialLive = 0, partialLiveCls = 0;
    // "A class has that name" is approximated by "an object of that class or a subclass exists": a loaded class with
    // no instance and no default object in GObjects falls to the partial-name match.
    bool namedSeen = false;
    const int32_t count = GetCount();
    r.scanned = count;
    for (int32_t i = 0; i < count; ++i) {
        if ((i & 0xFFF) == 0 && Tot::Requested()) {
            Sein::Warn("PIPE:find", "%s '%s': aborted at %d/%d -- returning nothing", how.who, className.c_str(), i,
                       count);
            r.pick = UserPick::Cancelled;   // obj stays 0: a live instance may sit past where it stopped
            return r;
        }
        const uintptr_t obj = GetByIndex(i);
        if (!obj) continue;
        uintptr_t cls = 0;
        if (!Macht::ReadSafe(obj + Grimoire::OFF_UOBJECT_CLASS, cls) || !cls) continue;

        const Verdict v = verdictOf(cls);
        // preferExact: once a subclass's live object is held, only an object of the class itself can still change the
        // pick -- so the rest of a large derived population costs one cached verdict each, not a name and a template walk.
        if (how.preferExact && subLive && !v.exact) continue;
        if (!v.derives) {
            if (!how.partialFallback || namedSeen) continue;
            auto pc = partialClasses.find(cls);
            const bool partial = pc != partialClasses.end() ? pc->second
                : partialClasses.emplace(cls, LowerAscii(Ubel::GetName(cls)).find(lowerQuery) != std::string::npos)
                      .first->second;
            if (!partial) continue;
        }

        const std::string objName = Ubel::ReadFNameAt(obj, Grimoire::OFF_UOBJECT_NAME);   // FName number included
        if (objName.empty()) continue;
        // [INVOKE-NONSTATIC-ON-CDO] A TEMPLATE is never "live": a class-default object, and an archetype -- a CDO's
        // default subobject, which a component-class lookup would otherwise land on, or a Blueprint's component
        // template. TemplateOf decides, so the pick and the invoke's template verdict never disagree on one object.
        const TemplateInfo tpl = TemplateOf(obj);
        const bool isCdo = tpl.kind == TemplateKind::ClassDefault;
        const bool isTemplate = tpl.kind != TemplateKind::None;

        if (!v.derives) {   // the partial-name rule of the user-facing lookups: the first non-template, else the first
            // [INVOKE-PICK-GARBAGE] A destroyed object is no pick here either, not even the last resort.
            if (how.skipGarbage && Ubel::IsDestroyedPick(obj, i)) { ++garbagePassed; continue; }
            if (!partialFirst) { partialFirst = obj; partialFirstCls = cls; }
            if (!isTemplate && !partialLive) { partialLive = obj; partialLiveCls = cls; }
            continue;
        }
        namedSeen = true;
        if (isTemplate) {
            // A subclass's CDO derives too, and so does another class's default subobject; only the named class's own
            // default object may stand in.
            if (isCdo && !cdo && isQueryClass(cls, LowerAscii(Ubel::GetName(cls)))) { cdo = obj; cdoCls = cls; }
            continue;
        }
        // [MAINWINDOW-NAVIGATE-EXACT-NAME] [INVOKE-PICK-GARBAGE] A destroyed object stays in GObjects until the next
        // garbage collection, and a low index makes it the first met: it is never a pick.
        if (how.skipGarbage && Ubel::IsDestroyedPick(obj, i)) {
            ++garbagePassed;
            exactPassed |= v.exact;
            continue;
        }
        if (!lowerSkip.empty() && (v.viaSkip || ownedBySkip(obj) || actorOwnedBySkip(obj, cls))) {
            Sein::Info("PIPE:find", "%s '%s': passed over 0x%llX (%s) -- it is or belongs to a %s", how.who,
                       className.c_str(), static_cast<unsigned long long>(obj), objName.c_str(),
                       how.skipOuterOf.c_str());
            if (how.keepSkipped && !skipped) { skipped = obj; skippedCls = cls; }
            exactPassed |= v.exact;
            continue;
        }
        // [MAINWINDOW-NAVIGATE-EXACT-NAME] A function's row names the class that DECLARES it, and Live Walker lists an
        // object's own class's functions: an object of that class itself shows the function, a subclass's does not.
        if (how.preferExact && !v.exact) {
            if (!subLive) { subLive = obj; subLiveCls = cls; }
            continue;
        }
        PickLogLevel(&Sein::Info, how, className, UserPick::Live, obj)(
                   "PIPE:find", "%s '%s' -> 0x%llX (%s, class %s)%s", how.who, className.c_str(),
                   static_cast<unsigned long long>(obj), objName.c_str(), Ubel::GetName(cls).c_str(),
                   destroyedNote().c_str());
        r.obj = obj; r.cls = cls; r.pick = UserPick::Live;
        return r;
    }

    if (subLive) {
        PickLogLevel(&Sein::Info, how, className, UserPick::Live, subLive)(
                   "PIPE:find", "%s '%s' -> 0x%llX (%s, class %s): %s%s", how.who, className.c_str(),
                   static_cast<unsigned long long>(subLive), Ubel::GetName(subLive).c_str(),
                   Ubel::GetName(subLiveCls).c_str(),
                   exactPassed ? "an object of the class itself was passed over (a Debug Camera's, or destroyed)"
                               : "no object of the class itself is live",
                   destroyedNote().c_str());
        r.obj = subLive; r.cls = subLiveCls; r.pick = UserPick::Live;
        return r;
    }
    if (skipped) {
        r.obj = skipped; r.cls = skippedCls; r.pick = UserPick::DebugCameraOwned;
        PickLogLevel(&Sein::Warn, how, className, r.pick, r.obj)(
                   "PIPE:find", "%s '%s' -> 0x%llX (%s): only objects of or owned by a %s were live%s", how.who,
                   className.c_str(), static_cast<unsigned long long>(skipped), Ubel::GetName(skipped).c_str(),
                   how.skipOuterOf.c_str(), destroyedNote().c_str());
    } else if (cdo) {
        r.obj = cdo; r.cls = cdoCls; r.pick = UserPick::ClassDefault;
        PickLogLevel(&Sein::Warn, how, className, r.pick, r.obj)(
                   "PIPE:find", "%s '%s' -> only its CDO: 0x%llX%s", how.who, className.c_str(),
                   static_cast<unsigned long long>(cdo), destroyedNote().c_str());
    } else if (namedSeen) {
        PickLogLevel(&Sein::Warn, how, className, kAnswerSubclassOnly, 0)(
                   "PIPE:find", "%s '%s' -> objects of a subclass exist, but none live and no default object of its own%s",
                   how.who, className.c_str(), destroyedNote().c_str());
    } else if (partialLive || partialFirst) {
        r.obj = partialLive ? partialLive : partialFirst;
        r.cls = partialLive ? partialLiveCls : partialFirstCls;
        r.pick = partialLive ? UserPick::PartialLive : UserPick::PartialDefault;
        PickLogLevel(&Sein::Warn, how, className, r.pick, r.obj)(
                   "PIPE:find", "%s '%s' -> no class of that name has objects; matched as part of a class name: 0x%llX "
                   "(%s, class %s)%s", how.who, className.c_str(), static_cast<unsigned long long>(r.obj),
                   Ubel::GetName(r.obj).c_str(), Ubel::GetName(r.cls).c_str(), destroyedNote().c_str());
    } else {
        PickLogLevel(&Sein::Warn, how, className, r.pick, r.obj)(
                   "PIPE:find", "%s '%s' -> not found (scanned=%d)%s", how.who, className.c_str(), count,
                   destroyedNote().c_str());
    }
    return r;
}

// `knownName`: the object's name when the caller already decoded it, so a walk does not decode it twice.
static bool IsClassDefaultObject(uintptr_t o, uint32_t flags, const std::string* knownName = nullptr) {
    if ((flags & Grimoire::RF_CLASS_DEFAULT_OBJECT) != 0) return true;
    if (knownName) return knownName->rfind("Default__", 0) == 0;
    uint32_t nameIdx = 0;
    return Macht::ReadSafe(o + Grimoire::OFF_UOBJECT_NAME, nameIdx)
        && Serie::GetString(nameIdx).rfind("Default__", 0) == 0;
}

// The class-default object that `outer` is, or sits under, within the hop bound counted from the object below it;
// 0 for none. Depends only on `outer`, which is what lets a walk memoize it per first outer.
static uintptr_t ClassDefaultAtOrAbove(uintptr_t outer) {
    uintptr_t o = outer;
    for (int hop = 0; hop < Grimoire::AURA_USERPICK_MAX_OUTER_HOPS; ++hop) {
        uint32_t flags = 0;
        Macht::ReadSafe(o + Grimoire::OFF_UOBJECT_FLAGS, flags);
        if (IsClassDefaultObject(o, flags)) return o;
        uintptr_t next = 0;
        if (!Macht::ReadSafe(o + DynOff::UOBJECT_OUTER, next) || !next || next == o) break;
        o = next;
    }
    return 0;
}

// [LISTINSTANCES-KEEPS-TEMPLATES] `outerMemo`: first outer -> ClassDefaultAtOrAbove(it), for one walk. A pool walk asks
// for every candidate, and candidates share their outers (a level's actors, an actor's components), so the outer
// chain is read once per distinct first outer instead of once per object. Same verdict with or without it. The memo
// stops at the first outer: a deeper one would have to carry the hop budget to keep the verdict identical, and
// siblings already share their first outer.
static TemplateInfo TemplateOfImpl(uintptr_t obj, std::unordered_map<uintptr_t, uintptr_t>* outerMemo,
                                   const std::string* knownName) {
    TemplateInfo t;
    if (!obj) return t;
    uint32_t flags = 0;
    Macht::ReadSafe(obj + Grimoire::OFF_UOBJECT_FLAGS, flags);
    if (IsClassDefaultObject(obj, flags, knownName)) { t.kind = TemplateKind::ClassDefault; t.owner = obj; return t; }
    // A class-default object up the outer chain makes it one of that object's subobjects, flag or not.
    uintptr_t firstOuter = 0;
    if (!Macht::ReadSafe(obj + DynOff::UOBJECT_OUTER, firstOuter) || firstOuter == obj) firstOuter = 0;
    if (firstOuter) {
        uintptr_t owner = 0;
        bool known = false;
        if (outerMemo) {
            const auto hit = outerMemo->find(firstOuter);
            if (hit != outerMemo->end()) { owner = hit->second; known = true; }
        }
        if (!known) {
            owner = ClassDefaultAtOrAbove(firstOuter);
            if (outerMemo) outerMemo->emplace(firstOuter, owner);
        }
        if (owner) { t.kind = TemplateKind::Template; t.owner = owner; return t; }
    }
    // An archetype with no class-default object above it: a Blueprint's component template, outered to its class.
    if ((flags & Grimoire::RF_ARCHETYPE_OBJECT) != 0) { t.kind = TemplateKind::Template; t.owner = firstOuter; }
    return t;
}

TemplateInfo TemplateOf(uintptr_t obj) {
    return TemplateOfImpl(obj, nullptr);
}

TemplateInfo TemplateOf(uintptr_t obj, TemplateOuterMemo& outerMemo) {
    return TemplateOfImpl(obj, &outerMemo);
}

uintptr_t FindLiveOrDefaultOf(const std::string& className) {
    return FindLiveOrDefaultOf(className, std::string());
}

uintptr_t FindLiveOrDefaultOf(const std::string& className, const std::string& skipOuterOf) {
    return WalkForInstance(className, InstanceWalk{ "FindLiveOrDefaultOf", skipOuterOf, false, false,
                                                    /*preferExact=*/false, /*skipGarbage=*/true }).obj;
}

UserInstance ResolveUserInstance(const std::string& className) {
    return WalkForInstance(className, InstanceWalk{ "ResolveUserInstance", Grimoire::AURA_USERPICK_DCC_CLASS, true, true,
                                                    /*preferExact=*/false, /*skipGarbage=*/true });
}

UserInstance ResolveUserInstanceOf(uintptr_t classAddr) {
    if (!classAddr) return {};
    return WalkForInstance(Ubel::GetName(classAddr), InstanceWalk{ "ResolveUserInstanceOf", Grimoire::AURA_USERPICK_DCC_CLASS,
                                                                   true, /*partialFallback=*/false, /*preferExact=*/false,
                                                                   /*skipGarbage=*/true, classAddr });
}

UserInstance FindLiveInstanceOf(const std::string& className) {
    return WalkForInstance(className, InstanceWalk{ "FindLiveInstanceOf", Grimoire::AURA_USERPICK_DCC_CLASS, true,
                                                    /*partialFallback=*/false, /*preferExact=*/true,
                                                    /*skipGarbage=*/true });
}

LocalPcScan ScanForLocalPlayerController() {
    LocalPcScan out;
    // The walk passes over templates itself ([LISTINSTANCES-KEEPS-TEMPLATES]); the loop passes over garbage.
    const SearchResultSet rset =
        FindInstancesDerivedFrom(Grimoire::AURA_LOCALPC_BASE_CLASS, Grimoire::AURA_LOCALPC_SCAN_MAX);
    // A lower-ranked controller met before the cut may be outranked past it, and a cancel means the client is gone or
    // the DLL is shutting down: nothing waits for the answer.
    if (rset.aborted) { out.pick = LocalPcPick::Cancelled; return out; }
    uintptr_t other = 0, none = 0;
    for (const auto& r : rset.results) {
        if (!r.addr) continue;
        // A destroyed controller keeps its Player until GC: UEngine::LoadMap destroys the old PC and nulls
        // LocalPlayer.PlayerController -- the moment every chain fails and lands here -- but not the PC's Player.
        if (Ubel::IsDestroyedPick(r.addr, r.index)) continue;
        // Exact only: a fuzzy arm would read AController::PlayerState, which every server-side controller has set.
        const int32_t off = Ubel::FindFieldOffset(r.classAddr, Grimoire::AURA_LOCALPC_PLAYER_PROPERTY);
        uintptr_t player = 0;
        if (off >= 0) Macht::ReadSafe(r.addr + static_cast<uintptr_t>(off), player);
        if (player) {
            if (ClassDerivesFromAny(Ubel::GetClass(player), {Grimoire::AURA_LOCALPC_LOCAL_PLAYER_CLASS}))
                return { r.addr, LocalPcPick::LocalPlayer };
            if (!other) other = r.addr;
            continue;
        }
        // A debug camera with no Player is inactive: pawnless, with nothing to hop back to.
        if (!none && !ClassDerivesFromAny(r.classAddr, {Grimoire::AURA_DEBUGCAM_CLASS})) none = r.addr;
    }
    if (other) return { other, LocalPcPick::OtherPlayer };
    if (none)  return { none,  LocalPcPick::NoPlayer };
    return out;
}

uintptr_t FindClassByPath(const std::string& classPath, bool* aborted) {
    // [SEETHRU-PROBE-SUBSTRING] FindByFullName, not FindByNameOrPath: that one falls back to a bare-FName match,
    // and a class the caller named by package must not be answered by whatever else shares its leaf name.
    const uintptr_t obj = FindByFullName(classPath, aborted);
    if (!obj) {
        Sein::Warn("PIPE:find", "FindClassByPath '%s': nothing at that path", classPath.c_str());
        return 0;
    }
    // The object there must itself be a class: its own class is UClass or a subclass (BlueprintGeneratedClass).
    if (!ClassDerivesFromAny(Ubel::GetClass(obj), {"Class"})) {
        Sein::Warn("PIPE:find", "FindClassByPath '%s': 0x%llX is a '%s', not a class", classPath.c_str(),
                   static_cast<unsigned long long>(obj), Ubel::GetName(Ubel::GetClass(obj)).c_str());
        return 0;
    }
    return obj;
}

SearchResultSet FindActorsInLevel(uintptr_t levelAddr, int maxResults, int32_t* totalOut) {
    SearchResultSet rset;
    if (totalOut) *totalOut = 0;
    // Zero means "nobody said", never "match everything". Without this a caller that
    // failed to resolve PersistentLevel would silently get every actor in the game
    // presented as the contents of one level.
    if (!levelAddr) {
        Sein::Warn("PIPE:world", "FindActorsInLevel: refused — no level address supplied");
        return rset;
    }
    return FindInstancesDerivedFrom("Actor", maxResults, /*outerFilter=*/levelAddr, totalOut);
}

// Helper: populate an AddressLookupResult from a UObject pointer.
// `kind` distinguishes confidence levels — see AddressLookupResult comment.
static void FillLookupResult(AddressLookupResult& out, uintptr_t obj, int32_t index,
                             int32_t offsetFromBase, bool exact,
                             const char* kind = nullptr) {
    out.found = true;
    out.exactMatch = exact;
    out.matchKind = kind ? kind : (exact ? "exact" : "contains");
    out.objectAddr = obj;
    out.index = index;
    out.offsetFromBase = offsetFromBase;

    out.name = Ubel::ReadFNameAt(obj, Grimoire::OFF_UOBJECT_NAME);   // FName number included, as the walker shows it
    uintptr_t cls = 0;
    if (Macht::ReadSafe(obj + Grimoire::OFF_UOBJECT_CLASS, cls) && cls) {
        out.className = Ubel::ReadFNameAt(cls, Grimoire::OFF_UOBJECT_NAME);
    }
    Macht::ReadSafe(obj + DynOff::UOBJECT_OUTER, out.outer);
}

AddressLookupResult FindByAddress(uintptr_t addr) {
    AddressLookupResult result;
    if (!addr || !s_arrayAddr) return result;

    int32_t count = GetCount();
    if (count <= 0) return result;

    LOG_INFO("FindByAddress: Looking up 0x%llX in %d objects",
             static_cast<unsigned long long>(addr), count);

    // --- Single pass: Exact match + track top-N closest objects below addr ---
    // Tracking multiple candidates allows better containment matching
    // even when small UObjects are packed near the query address.
    struct Candidate {
        uintptr_t obj;
        int32_t   idx;
        uintptr_t dist;
    };
    constexpr int MAX_CANDIDATES = 16;
    constexpr uintptr_t MAX_CONTAINMENT_RANGE = 0x40000;  // 256KB

    Candidate candidates[MAX_CANDIDATES] = {};
    int numCandidates = 0;

    for (int32_t i = 0; i < count; ++i) {
        // This is a full-GObjects walk; poll cancellation like every sibling
        // scan (FindInstancesByClass / FindInstancesDerivedFrom / the value scans) so a
        // client disconnect or shutdown doesn't block UE5_Shutdown's join for the whole
        // pass. A cancelled lookup returns "not found": the candidate set is incomplete, so
        // emitting a nearest-match from it would be arbitrary.
        if ((i & 0xFFF) == 0 && Tot::Requested()) {
            LOG_INFO("FindByAddress: aborted (client gone / shutdown) at index %d of %d", i, count);
            return result;
        }
        uintptr_t obj = GetByIndex(i);
        if (!obj) continue;

        // Exact match check
        if (obj == addr) {
            FillLookupResult(result, obj, i, 0, true);
            LOG_INFO("FindByAddress: Exact match at index %d (%s : %s)",
                     i, result.name.c_str(), result.className.c_str());
            return result;
        }

        // Track candidates below addr within range
        if (obj < addr) {
            uintptr_t dist = addr - obj;
            if (dist >= MAX_CONTAINMENT_RANGE) continue;

            // Insert into sorted candidates (smallest distance first)
            if (numCandidates < MAX_CANDIDATES) {
                candidates[numCandidates++] = { obj, i, dist };
                // Bubble up
                for (int j = numCandidates - 1; j > 0 && candidates[j].dist < candidates[j-1].dist; --j) {
                    auto tmp = candidates[j];
                    candidates[j] = candidates[j-1];
                    candidates[j-1] = tmp;
                }
            } else if (dist < candidates[MAX_CANDIDATES - 1].dist) {
                candidates[MAX_CANDIDATES - 1] = { obj, i, dist };
                // Bubble up
                for (int j = MAX_CANDIDATES - 1; j > 0 && candidates[j].dist < candidates[j-1].dist; --j) {
                    auto tmp = candidates[j];
                    candidates[j] = candidates[j-1];
                    candidates[j-1] = tmp;
                }
            }
        }
    }

    if (numCandidates == 0) {
        LOG_INFO("FindByAddress: No objects within 256KB below 0x%llX — will try backward scan",
                 static_cast<unsigned long long>(addr));
    } else {
        LOG_INFO("FindByAddress: No exact match. %d candidates within range. Closest at dist=0x%llX",
                 numCandidates, static_cast<unsigned long long>(candidates[0].dist));
    }

    // --- Containment check on candidates ---
    // Try each candidate (closest first), check if addr is within its PropertiesSize.
    // Pick the smallest PropertiesSize that still contains addr (most specific match).
    AddressLookupResult bestMatch;
    int32_t smallestSize = INT32_MAX;

    for (int c = 0; c < numCandidates; ++c) {
        uintptr_t obj = candidates[c].obj;
        uintptr_t dist = candidates[c].dist;

        // Read ClassPrivate to get PropertiesSize
        uintptr_t cls = 0;
        if (!Macht::ReadSafe(obj + Grimoire::OFF_UOBJECT_CLASS, cls) || !cls) continue;

        int32_t propsSize = 0;
        if (!Macht::ReadSafe(cls + DynOff::USTRUCT_PROPSSIZE, propsSize)) continue;
        if (propsSize <= 0 || propsSize > Grimoire::SANITY_MAX_STRUCT_BYTES) continue;

        // Log top candidates for diagnosis
        if (c < 5) {
            std::string name = Ubel::ReadFNameAt(obj, Grimoire::OFF_UOBJECT_NAME);
            if (name.empty()) name = "(read fail)";
            LOG_INFO("FindByAddress: Candidate #%d: 0x%llX (%s), dist=0x%llX, propsSize=%d, %s",
                     c, static_cast<unsigned long long>(obj), name.c_str(),
                     static_cast<unsigned long long>(dist), propsSize,
                     (dist < static_cast<uintptr_t>(propsSize)) ? "CONTAINS" : "no");
        }

        // Check containment: addr >= obj && addr < obj + propsSize
        if (dist < static_cast<uintptr_t>(propsSize)) {
            if (propsSize < smallestSize) {
                smallestSize = propsSize;
                FillLookupResult(bestMatch, obj, candidates[c].idx,
                                 static_cast<int32_t>(dist), false);
            }
        }
    }

    if (bestMatch.found) {
        LOG_INFO("FindByAddress: Containment match: %s at 0x%llX, offset +0x%X",
                 bestMatch.name.c_str(),
                 static_cast<unsigned long long>(bestMatch.objectAddr),
                 bestMatch.offsetFromBase);
        return bestMatch;
    }

    // --- Backward memory scan: find UObject header before query address ---
    // When the address is inside a subobject that's NOT in GObjects (e.g.,
    // GrimAttributeSetHealth created by NewObject<>), scan backward from the
    // query address looking for a valid UObject header pattern.
    //
    // UObject header layout:
    //   +0x00: VTable* (pointer to module code/data range)
    //   +0x08: ObjectFlags (EObjectFlags, typically small value)
    //   +0x0C: InternalIndex (int32, 0..maxObjects)
    //   +0x10: ClassPrivate* (UClass*, must be non-null and point to valid memory)
    //   +0x18: NamePrivate (FName ComparisonIndex, must resolve in FNamePool)
    //   +0x20/0x28: OuterPrivate* (UObject*, nullable)
    //
    // We scan backward in 8-byte steps (UObjects are at least 8-byte aligned),
    // up to a reasonable range (64KB), checking each candidate address.

    constexpr uintptr_t MAX_BACKWARD_SCAN = 0x10000;  // 64KB backward scan

    uintptr_t moduleBase = Macht::GetModuleBase(nullptr);
    uintptr_t moduleEnd = moduleBase + Macht::GetModuleSize(nullptr);

    uintptr_t scanStart = (addr > MAX_BACKWARD_SCAN) ? (addr - MAX_BACKWARD_SCAN) : 0;
    // Align to 8 bytes
    scanStart = (scanStart + 7) & ~7ULL;

    LOG_INFO("FindByAddress: Backward scan from 0x%llX to 0x%llX (module 0x%llX-0x%llX)...",
             static_cast<unsigned long long>(addr),
             static_cast<unsigned long long>(scanStart),
             static_cast<unsigned long long>(moduleBase),
             static_cast<unsigned long long>(moduleEnd));

    uintptr_t bestScanObj = 0;
    uintptr_t bestScanDist = UINTPTR_MAX;

    // Scan from just below addr backward, in 8-byte steps
    for (uintptr_t probe = (addr & ~7ULL); probe >= scanStart && probe <= addr; probe -= 8) {
        // Quick reject: read VTable pointer
        uintptr_t vtable = 0;
        if (!Macht::ReadSafe(probe + Grimoire::OFF_UOBJECT_VTABLE, vtable) || !vtable) continue;

        // VTable should point into the module's address range
        if (vtable < moduleBase || vtable >= moduleEnd) continue;

        // Read ClassPrivate — must be non-null
        uintptr_t cls = 0;
        if (!Macht::ReadSafe(probe + Grimoire::OFF_UOBJECT_CLASS, cls) || !cls) continue;

        // ClassPrivate's VTable should also be in module range (it's a UClass)
        uintptr_t clsVtable = 0;
        if (!Macht::ReadSafe(cls + Grimoire::OFF_UOBJECT_VTABLE, clsVtable)) continue;
        if (clsVtable < moduleBase || clsVtable >= moduleEnd) continue;

        // Read InternalIndex — should be reasonable
        int32_t idx = 0;
        if (!Macht::ReadSafe(probe + Grimoire::OFF_UOBJECT_INDEX, idx)) continue;
        if (idx < 0 || idx > Grimoire::SANITY_MAX_UOBJECTS) continue;

        // Read FName ComparisonIndex — must resolve to a clean name.
        // NOTE: a plain printable-ASCII check is NOT enough — Serie::GetString
        // sanitizes junk bytes to '?' (0x3F, itself printable), so a garbage
        // name like "Property??IntProperty" would slip through. IsCleanFName
        // rejects any '?' / control / ill-formed UTF-8 / empty result, and keeps a
        // well-formed wide (localized) name.
        uint32_t nameIdx = 0;
        if (!Macht::ReadSafe(probe + Grimoire::OFF_UOBJECT_NAME, nameIdx)) continue;
        if (nameIdx == 0) continue;  // Index 0 = "None", skip
        std::string name = Serie::GetString(nameIdx);
        if (name == "None" || !IsCleanFName(name)) continue;

        // Validate the CLASS too. A backward-scan false positive is arbitrary
        // bytes that merely resemble a UObject header; its ClassPrivate points
        // at junk whose name decodes to '?'-runs (ANSI) or CJK mojibake (wide:
        // on the 4.23+ pool Serie::GetString drops it as "" once it is long or
        // dense enough; a pre-4.23 wide decode gets no such check, and only
        // IsCleanFName's length cap bounds it).
        // Accepting it makes the Live Walker surface 亂碼 (DQ3 HD-2D: a value in
        // raw heap resolved to 'Property??IntProperty' with a 435-char mojibake
        // class). Require a clean class FName so only real subobjects pass.
        // (cls + clsVtable were already validated as in-module above.)
        std::string clsName;
        {
            uint32_t clsNameIdx = 0;
            if (Macht::ReadSafe(cls + Grimoire::OFF_UOBJECT_NAME, clsNameIdx))
                clsName = Serie::GetString(clsNameIdx);
        }
        if (!IsCleanFName(clsName)) continue;

        // Containment gate: the backward scan exists to attribute addr to a
        // non-GObjects SUBobject that CONTAINS it. Require addr to fall within
        // this object's PropertiesSize — otherwise it's merely the nearest
        // header, not the owner. Without this, rejecting a close junk header
        // (above) would let the scan latch onto a real but far object (e.g. addr
        // +0x2630 past a BackgroundBlur) and mislabel it "backward". A genuine
        // miss falls through to the low-confidence "nearest" path instead.
        int32_t propsSize = 0;
        if (!Macht::ReadSafe(cls + DynOff::USTRUCT_PROPSSIZE, propsSize)) continue;
        if (propsSize <= 0 || propsSize > Grimoire::SANITY_MAX_STRUCT_BYTES) continue;
        if ((addr - probe) >= static_cast<uintptr_t>(propsSize)) continue;

        // This looks like a valid UObject that contains addr!
        uintptr_t dist = addr - probe;

        LOG_INFO("FindByAddress: Backward scan hit at 0x%llX (%s), dist=0x%llX, idx=%d",
                 static_cast<unsigned long long>(probe), name.c_str(),
                 static_cast<unsigned long long>(dist), idx);

        if (dist < bestScanDist) {
            bestScanDist = dist;
            bestScanObj = probe;
        }
        // Found the closest valid UObject — stop scanning
        // (scanning downward, first hit from addr is closest)
        break;
    }

    if (bestScanObj) {
        // Backward scan found a UObject — use it if no GObjects candidates,
        // or if it's closer than the best GObjects candidate.
        // Match kind = "backward" (medium confidence — the UObject was found
        // by memory pattern, not by GObjects, so addr is past its bounds).
        bool useBackward = (numCandidates == 0) ||
                           (bestScanDist < candidates[0].dist);
        if (useBackward) {
            FillLookupResult(result, bestScanObj, -1,
                             static_cast<int32_t>(bestScanDist), false, "backward");
            LOG_INFO("FindByAddress: Backward scan match: %s at 0x%llX, offset +0x%X",
                     result.name.c_str(),
                     static_cast<unsigned long long>(bestScanObj),
                     result.offsetFromBase);
            return result;
        }
    }

    if (numCandidates > 0) {
        // --- Fallback: Return closest GObjects object as "nearest" ---
        // Low confidence: addr is past this UObject's PropertiesSize, so we
        // are NOT actually inside it. Surfaced as a hint only — frequently
        // misleading when the address is heap-allocated container data.
        FillLookupResult(result, candidates[0].obj, candidates[0].idx,
                         static_cast<int32_t>(candidates[0].dist), false, "nearest");
        result.exactMatch = false;
        LOG_INFO("FindByAddress: Nearest GObjects fallback: %s at 0x%llX, offset +0x%X (likely outside bounds)",
                 result.name.c_str(),
                 static_cast<unsigned long long>(candidates[0].obj),
                 result.offsetFromBase);
        return result;
    }

    // Nothing found at all
    LOG_INFO("FindByAddress: No match found for 0x%llX (no candidates, no backward scan hit)",
             static_cast<unsigned long long>(addr));
    return result;
}

// === Container-Aware Address Lookup ===
//
// Persistent per-class cache of container fields (ArrayProperty / MapProperty
// / SetProperty) and their resolved per-element strides. Built lazily on
// first encounter via WalkClassEx. Empty entries (classes with no usable
// container fields) are stored so we don't re-walk them on subsequent queries.
//
// Nested struct support: many UE games store gameplay arrays inside a
// USTRUCT() rather than as direct UPROPERTY() arrays of the UObject —
// e.g. UPlayerInfo { FCharacterStats Stats; } where Stats has a TArray<int>
// Levels member. The cache builder recurses into StructProperty fields
// (depth-capped) and registers nested arrays/maps/sets with their absolute
// offset (parent struct offset + child field offset) and a dotted name
// like "Stats.Levels".

// ContainerKind lives in Aura.h so the coverage predicate
// DeepLeafCoveredByStaticScanIndex can be unit-tested against it.

// Defined with the ref-meta entries below; the container walks above them check the same gate.
static bool AllFlagsSet(const std::vector<int32_t>& flags, uintptr_t from);

struct ContainerCacheEntry {
    int32_t       offset;       // Absolute byte offset within owner UObject
    std::string   name;         // Dotted name (e.g. "Stats.Levels")
    std::string   innerType;    // ArrayProperty: inner; Set: elem; Map: "K → V"
    int32_t       stride;       // Bytes per element/pair within Data buffer
    ContainerKind kind;
    // Struct-element descent metadata (recursive deep scan). UScriptStruct* of
    // the element / map value / map key when that side is a StructProperty, so
    // the deep matcher can recurse into a separately-allocated nested container.
    // 0 when the side is a leaf (the element IS the value). valueOffset is the
    // byte offset of the value within a Map pair (0 for Array/Set).
    uintptr_t     elemStruct  = 0;   // Array/Set element struct
    uintptr_t     valueStruct = 0;   // Map value struct
    uintptr_t     keyStruct   = 0;   // Map key struct
    int32_t       valueOffset = 0;   // Map: value offset within the pair
    // Scalar (non-struct) Map side leaf types — the real property type names of a
    // SCALAR map key/value (e.g. TMap<Name,int>: keyLeafType="NameProperty",
    // valueLeafType="IntProperty"). Set only for Maps; "" when that side is a
    // StructProperty (then *Struct above is used) and unused for Array/Set (whose
    // single leaf type is `elemLeafType`). Lets WalkContainerLeaves emit scalar map
    // values/keys as leaves — `innerType` is the "K -> V" label, NOT a leaf type.
    std::string   keyLeafType;       // scalar-keyed maps
    std::string   valueLeafType;     // scalar-valued maps
    std::string   elemLeafType;      // Array/Set: the same for its one side, `innerType` but for a wide enum
    std::vector<int32_t> setFlags;   // [A2-TOPTIONAL-STRUCT-DESCENT] each enclosing struct optional's bIsSet, relative to offset
    bool          pastFirst = false;    // in a fixed array's value past its first (Ubel::FieldPlace)
};

static std::unordered_map<uintptr_t, std::vector<ContainerCacheEntry>> s_classContainerCache;
static std::mutex s_classContainerMutex;

// Recursive collector — walks `structAddr` (a UClass* or UScriptStruct*)
// and emits one ContainerCacheEntry for each ArrayProperty/MapProperty/
// SetProperty found, INCLUDING those nested inside StructProperty fields.
// Depth-capped to avoid pathological cyclic struct definitions.
static void CollectContainersRecursive(
    uintptr_t structAddr,
    int32_t baseOffset,
    const std::string& namePrefix,
    std::vector<ContainerCacheEntry>& out,
    int depth,
    const std::vector<int32_t>& gates = {},   // [A2-TOPTIONAL-STRUCT-DESCENT] each enclosing struct optional's bIsSet, ABSOLUTE
    bool pastFirst = false)
{
    // Reasonable cap: most UE games nest at most 1–2 levels (UObject →
    // FStruct → TArray). Depth 3 covers struct-of-struct-of-struct.
    constexpr int kMaxDepth = 3;
    if (depth > kMaxDepth) return;

    const ClassInfo& ci = Ubel::WalkClassEx(structAddr);
    for (const Ubel::FieldPlace& pl : Ubel::FieldPlaces(ci)) {
        const FieldInfo& f = *pl.field;
        const bool past = pastFirst || pl.Past();
        if (past && out.size() >= static_cast<size_t>(Ubel::kMaxPastFirst)) continue;
        if (!f.Address) continue;

        std::string fullName = namePrefix.empty()
            ? pl.Name()
            : (namePrefix + "." + pl.Name());
        int32_t absOffset = baseOffset + pl.offset;
        // [A2-TOPTIONAL-STRUCT-DESCENT] Inside a struct optional every entry carries its bIsSet, relative to the entry.
        std::vector<int32_t> underGates = gates;
        for (int32_t& at : underGates) at -= absOffset;

        if (f.TypeName == "ArrayProperty") {
            int32_t es = Ubel::GetArrayInnerElemSize(f.Address);
            if (es <= 0) continue;
            ContainerCacheEntry e{ absOffset, fullName, f.innerType, es, ContainerKind::Array };
            if (f.innerType == "StructProperty")
                e.elemStruct = Ubel::GetContainerInnerStructAddr(f.Address);
            e.elemLeafType = f.InnerValueType();
            e.setFlags = underGates;
            e.pastFirst = past;
            out.push_back(std::move(e));
        }
        else if (f.TypeName == "SetProperty") {
            int32_t st = Ubel::GetSetElementStride(f.Address);
            if (st <= 0) continue;
            ContainerCacheEntry e{ absOffset, fullName, f.elemType, st, ContainerKind::Set };
            if (f.elemType == "StructProperty")
                e.elemStruct = Ubel::GetContainerInnerStructAddr(f.Address);
            e.elemLeafType = f.ElemValueType();
            e.setFlags = underGates;
            e.pastFirst = past;
            out.push_back(std::move(e));
        }
        else if (f.TypeName == "MapProperty") {
            Ubel::MapPairLayout layout;
            if (!Ubel::GetMapPairLayout(f.Address, layout) || layout.pairStride <= 0) continue;
            std::string innerLabel = f.keyType + " → " + f.valueType;
            ContainerCacheEntry e{ absOffset, fullName, innerLabel, layout.pairStride, ContainerKind::Map };
            e.valueStruct = layout.valueStructAddr;
            e.keyStruct   = layout.keyStructAddr;
            e.valueOffset = layout.valueOffset;
            // Real leaf type per side (used by WalkContainerLeaves when the side is
            // scalar, i.e. *Struct == 0). Harmless when the side is a struct — the
            // emit gate keys on *Struct == 0, and "StructProperty" is non-scalar.
            e.keyLeafType   = f.KeyValueType();
            e.valueLeafType = f.ValueValueType();
            e.setFlags = underGates;
            e.pastFirst = past;
            out.push_back(std::move(e));
        }
        else if (f.TypeName == "StructProperty") {
            // Descend into the nested UScriptStruct, accumulating offset
            // and dotted name. Inner UScriptStruct address lives at the
            // FProperty's subclass-extension offset.
            uintptr_t innerStruct = 0;
            if (Macht::ReadSafe(f.Address + DynOff::FSTRUCTPROP_STRUCT, innerStruct)
                && innerStruct) {
                CollectContainersRecursive(innerStruct, absOffset, fullName,
                                           out, depth + 1, gates, past);
            }
        }
        else if (f.TypeName == "OptionalProperty"
                 && f.innerType == "StructProperty") {
            // [A2-TOPTIONAL-STRUCT-DESCENT] The value lives at field+0, but an unset slot is NOT zero:
            // UE's MarkUnset destroys the value and clears bIsSet, and zeroes no bytes -- a TArray keeps
            // its Data / Num after ~TArray, so the Address Finder read a destroyed array's header and freed
            // buffer. Descend only into a TrailingFlag optional, handing every entry below its bIsSet and those above
            // it (AllFlagsSet). Intrusive / Unknown have no flag byte to test, and are refused.
            const auto ol = Ubel::ResolveOptionalLayout(f.Address, f.Size, "StructProperty");
            uintptr_t innerStruct = 0;
            if (ol.layout == Ubel::OptionalLayout::TrailingFlag && ol.innerProp
                && Macht::ReadSafe(ol.innerProp + DynOff::FSTRUCTPROP_STRUCT, innerStruct)
                && innerStruct) {
                std::vector<int32_t> under = gates;
                under.push_back(absOffset + ol.innerSize);
                CollectContainersRecursive(innerStruct, absOffset, fullName,
                                           out, depth + 1, under, past);
            }
        }
    }
}

// [FAMILY-EPOCH] Test seam: called by each epoch-keyed memo builder after its reads through the property family and
// before its publish, with the cache's name. Null in the product. dll_core_test, which #includes this file, sets it
// to move the family at exactly that point -- the one way to prove a build that a concurrent move overtook is not
// filed under the new epoch. Not declared in the header, so nothing outside this
// translation unit can set it.
static void (*g_beforeFamilyCachePublishForTest)(const char* cache) = nullptr;

static const std::vector<ContainerCacheEntry>& GetClassContainers(uintptr_t cls) {
    // [FAMILY-EPOCH] Taken once, before the WalkClassEx below, and the publish uses it: a key taken after that call
    // could be a newer epoch than the walk it builds on. A walk that calibrates the family files this under a dead
    // epoch, which costs one rebuild.
    const uintptr_t key = DynOff::FamilyCacheKey(cls);
    {
        std::lock_guard<std::mutex> lk(s_classContainerMutex);
        auto it = s_classContainerCache.find(key);
        if (it != s_classContainerCache.end()) return it->second;
    }

    // Build outside the lock — WalkClassEx is non-trivial and may itself
    // touch caches. Insert under lock at the end.
    std::vector<ContainerCacheEntry> entries;
    // ⚠ DO NOT MEMOIZE A BUILD THAT CAME FROM AN UNREADABLE CLASS.
    //
    // The emplace below is permanent — nothing ever evicts from this map — so a single
    // transient read fault on `cls` pins an EMPTY result for the rest of the process, and
    // every later scan of that class silently finds nothing. This is reachable today: the
    // callers guard only `!cls` (e.g. Aura.cpp's `if (!ReadSafe(obj + OFF_UOBJECT_CLASS,
    // cls) || !cls) continue;`) and pass class pointers read straight out of live objects.
    //
    // The test is the walk's own verdict, not a new heuristic: WalkClassEx returns
    // `s_emptyClassInfo` — default-constructed, so Address == 0 — both when the address is
    // null and when ShouldPublishClassWalk REFUSES the class (Ubel.cpp), while a
    // good walk sets `info.Address = uclassAddr`. So `Address != cls` means "this class did
    // not walk", and caching anything derived from it would be caching a failure.
    //
    // Costs one WalkClassEx on cache MISSES only, and the builder below calls it anyway —
    // so on a healthy class this is a cache hit, not a second walk.
    //
    // ⚠ This does NOT cover a recycled UClass* (a freed class whose address a new class
    // reuses): that needs a return-type refactor across the class caches,
    // [A10-SCOPE-2026-08-24].
    static const std::vector<ContainerCacheEntry> s_emptyContainers;
    if (Ubel::WalkClassEx(cls).Address != cls) return s_emptyContainers;

    CollectContainersRecursive(cls, /*baseOffset*/ 0, /*namePrefix*/ "",
                               entries, /*depth*/ 0);
    // Last, so a walk that counts the elements it visits reaches every other container first.
    std::stable_partition(entries.begin(), entries.end(), [](const ContainerCacheEntry& e) { return !e.pastFirst; });

    if (g_beforeFamilyCachePublishForTest) g_beforeFamilyCachePublishForTest("ClassContainers");
    std::lock_guard<std::mutex> lk(s_classContainerMutex);
    auto [ins, _] = s_classContainerCache.emplace(key, std::move(entries));
    return ins->second;
}

// === Shared recursive container-leaf walker ===
//
// Visits every scalar leaf reachable from a struct THROUGH containers (struct-
// array elements, map keys/values, set elements, AND leaf-container elements
// like TArray<int>) + direct sub-structs, to arbitrary (bounded) depth. The
// same descent that FindInContainersDeep uses to LOCATE an address, but here it
// ENUMERATES leaves via a visitor — so Value Search (value-match) and Snapshot
// capture (record) share one engine. Depth-0 (the object's own direct fields)
// is intentionally NOT emitted — those are captured by each caller's normal
// direct-field pass; only container-reachable leaves (depth >= 1) are visited.
struct LeafFlags {   // the bIsSet bytes of the optionals a leaf is a member of; each was set
    std::vector<uintptr_t>              below;             // below its element, by address
    const std::vector<Radar::FlagPath>* above = nullptr;   // above it, by their way from the object the walk began at
};
struct ContainerLeaf {
    const std::string& arrayPath;   // dotted path to the deepest container, outer
                                    // indices substituted, e.g.
                                    // "SaveSlotList[1].MsTuneData.MsTunes[0].WeaponTuneList[0].Tunes"
    int32_t            elemIndex;   // leaf's element index within that container
    uintptr_t          elemStructAddr;  // UScriptStruct* of the element (0 = leaf-container element)
    uintptr_t          elemBaseAddr;    // element's base address (for inner-key rendering)
    const std::string& leafName;    // leaf field name within the element ("" = the element IS the value)
    uintptr_t          leafAddr;    // absolute address of the value
    const std::string& leafType;    // property type name ("IntProperty" / "NameProperty" / ...)
    int32_t            leafSize;    // byte width (0 for variable/string — caller resolves)
    uint8_t            boolMask;    // BoolProperty bit mask (0xFF otherwise)
    // Placed immediately BEFORE `depth` deliberately: these leaves are
    // aggregate-initialised positionally, so a site that forgets `kind` binds an
    // `int` to a scoped enum and fails to COMPILE. Appending it instead would
    // value-initialise to the zero enumerator and pass silently.
    ContainerKind      kind;        // container shape this leaf was reached through
    // Same placement rule, same reason, one step further: ONE sub-object
    // rather than four loose scalars. A site that omits it still binds `depth`'s `int` to
    // a class type with no converting constructor (C2440), and a partially-braced `{...}`
    // cannot swallow `depth`. Loose scalars would NOT be safe: `int -> int32_t` is an
    // identity conversion, so supplying three of four and stopping compiles clean, `depth`
    // silently becomes 0, and `deepVisitor`'s `if (lf.depth < 1) return;` then drops EVERY
    // deep group leaf — the feature reporting zero and reading as "this game has none".
    // (⚠ `int -> uintptr_t` narrowing is only a WARNING here — this repo builds /W4 with
    // no /WX — so do not rely on it.)
    Radar::LeafAnchor  anchor;      // container identity at scan time (see Radar.h)
    int                depth;       // recursion depth at which this leaf was emitted (>= 1)
    bool               pastFirst = false;   // below its element, in a fixed array's value past its first
    const LeafFlags*   flags = nullptr;     // null = in no optional
};
using ContainerLeafVisitor = std::function<void(const ContainerLeaf&)>;

// What a member keeps in the object itself: its own value, or the one its optional wraps. `flag` is where that optional's
// bIsSet is, from the member (-1 = no optional). An optional with no such byte has an unset state only its own type can
// tell, so `type` is empty and nothing is read. [OPTIONAL-STRUCT-VALUES-NOT-SCANNED-2026-12-23]
struct HeldValue {
    const std::string* type;
    const std::string* structName;
    uintptr_t          structAddr = 0;   // for a StructProperty
    int32_t            size       = 0;
    uint8_t            boolMask   = 0xFF;
    int32_t            flag       = -1;
};
static HeldValue HeldBy(const FieldInfo& f) {
    static const std::string kNone;
    HeldValue h{ &f.ValueType(), &f.structType, 0, f.Size, f.boolFieldMask, -1 };
    uintptr_t prop = f.Address;
    if (f.TypeName == "OptionalProperty") {
        const auto ol = Ubel::ResolveOptionalLayout(f.Address, f.Size, f.innerType);
        if (ol.layout != Ubel::OptionalLayout::TrailingFlag || !ol.innerProp) return { &kNone, &kNone };
        prop = ol.innerProp;
        h = { &f.InnerValueType(), &f.innerStructType, 0, ol.innerSize, 0xFF, ol.innerSize };
    }
    if (*h.type == "StructProperty" && prop && !Macht::ReadSafe(prop + DynOff::FSTRUCTPROP_STRUCT, h.structAddr))
        h.structAddr = 0;
    return h;
}
static bool FlagSet(uintptr_t flagAddr) {
    uint8_t isSet = 0;
    return Macht::ReadSafe(flagAddr, isSet) && isSet != 0;
}
// Is the byte at the end of `path` one that says an optional is set?
static bool FlagSetAt(const Radar::FlagPath& path, uintptr_t object) {
    uintptr_t at = object;
    for (size_t i = 0; i < path.size(); ++i) {
        if (i > 0 && (!Macht::ReadSafe(at, at) || !at)) return false;
        at += static_cast<uintptr_t>(path[i]);
    }
    return FlagSet(at);
}
static bool AllFlagsSet(const std::vector<Radar::FlagPath>& flags, uintptr_t object) {
    for (const auto& path : flags) if (!FlagSetAt(path, object)) return false;
    return true;
}
// What a descriptor shared by its name must have in its key as well: two classes of one short name have them elsewhere.
static std::string FlagKey(const std::vector<Radar::FlagPath>& object, const std::vector<int32_t>& value) {
    std::string key;
    for (const auto& path : object) { key += '|'; for (const int64_t at : path) { key += '>'; key += std::to_string(at); } }
    for (const int32_t at : value) { key += '|'; key += std::to_string(at); }
    return key;
}
// The optionals on the way to a member, while it is looked at.
struct FlagScope {
    std::vector<uintptr_t>& flags;
    const bool              on;
    FlagScope(std::vector<uintptr_t>& all, const HeldValue& h, uintptr_t at) : flags(all), on(h.flag >= 0) {
        if (on) flags.push_back(at + static_cast<uintptr_t>(h.flag));
    }
    ~FlagScope() { if (on) flags.pop_back(); }
    FlagScope(const FlagScope&) = delete;
    FlagScope& operator=(const FlagScope&) = delete;
    bool Open() const { return !on || FlagSet(flags.back()); }
};
static bool AllFlagsSet(const std::vector<int32_t>& flags, uintptr_t from) {
    for (const int32_t at : flags) if (!FlagSet(from + static_cast<uintptr_t>(static_cast<int64_t>(at)))) return false;
    return true;
}
static std::vector<int32_t> FlagsFrom(const std::vector<uintptr_t>& flags, uintptr_t value) {
    std::vector<int32_t> out;
    for (const uintptr_t a : flags) out.push_back(static_cast<int32_t>(static_cast<int64_t>(a) - static_cast<int64_t>(value)));
    return out;
}

struct WalkLeafLimits {
    int maxDepth = 4;     // container nesting levels
    int maxElems = 256;   // per-container element cap
    // DETERMINISTIC per-walk element-visit budget (0 = unlimited). The per-
    // container maxElems bounds flat width, but nested wide containers still
    // blow up combinatorially (256^maxDepth). This caps the TOTAL elements one
    // top-level walk visits, so a single pathological object (e.g. a deep, wide
    // container graph) can't stall a snapshot chunk. Deterministic (walk order
    // is stable) so two captures of the same state truncate identically — SPC
    // diff stays consistent, unlike a wall-clock deadline.
    int64_t maxTotalElems = 0;
    std::function<bool()> aborted;   // cancel + wall-clock backstop poll (may be null)
    // Structs that are one value to the visitor (a vector scan's Radar::VectorStructNames), by name: each is a leaf of
    // type StructProperty and its own size, and its members are not visited. Null = every struct is gone into.
    const std::vector<std::string>* wholeStructs = nullptr;
    // What a container has past maxElems is lost. `cut` is set when its elements are of a kind that can hold a value
    // `wants` says yes to (a leaf's type, whether that leaf is the element itself, its depth): an array of names loses
    // nothing. Asked of the type, not of the elements read, because those may all be free or empty. Both or neither.
    std::function<bool(const std::string& type, bool isElement, int depth)> wants;
    bool* cut = nullptr;
};

static bool IsWholeStruct(const std::vector<std::string>* names, const std::string& name) {
    return names && std::find(names->begin(), names->end(), name) != names->end();
}

// True for a scalar leaf field (not a container / struct / optional — those are
// recursed). Such fields are emitted as leaves; the visitor filters by type.
static bool IsScalarLeafType(const std::string& t) {
    return t != "ArrayProperty" && t != "SetProperty" && t != "MapProperty"
        && t != "StructProperty" && t != "OptionalProperty" && !t.empty();
}

// Emit `structAddr`'s direct scalar leaves (incl. those nested in direct
// sub-structs), at element path `arrayPath`[`elemIndex`]. Containers inside the
// struct are NOT emitted here — they're walked via GetClassContainers.
// `anchor` has NO default: the three callers reach this helper from
// genuinely different places -- inside a container element, recursing through a direct
// sub-struct, and from snapshot capture with no container at all -- so each must SAY
// which it is. It is passed whole rather than as a `slotBase` to recompute from,
// because this helper already threads two interchangeable `uintptr_t` bases (`base`,
// `elemBaseAddr`) and a third would be a coin-flip at every call site.
static constexpr int32_t kMaxPastFirstLeaves = 1024;
static void EmitStructDirectLeaves(uintptr_t structAddr, uintptr_t base,
                                   const std::string& arrayPath, int32_t elemIndex,
                                   uintptr_t elemStructAddr, uintptr_t elemBaseAddr,
                                   const std::string& namePrefix, ContainerKind kind,
                                   const Radar::LeafAnchor& anchor,
                                   int depth, int structDepth,
                                   const ContainerLeafVisitor& visit,
                                   LeafFlags& flags,
                                   const std::vector<std::string>* wholeStructs = nullptr,
                                   bool pastFirst = false, int32_t* pastLeft = nullptr) {
    constexpr int kMaxStructDepth = 4;
    if (structDepth > kMaxStructDepth || !structAddr) return;
    const ClassInfo& ci = Ubel::WalkClassEx(structAddr);
    int32_t left = kMaxPastFirstLeaves;   // for all of this element, whatever struct they are in
    if (!pastLeft) pastLeft = &left;
    for (const Ubel::FieldPlace& pl : Ubel::FieldPlaces(ci)) {
        const FieldInfo& f = *pl.field;
        const bool past = pastFirst || pl.Past();
        if (past && *pastLeft <= 0) continue;
        const HeldValue h = HeldBy(f);
        const FlagScope scope(flags.below, h, base + pl.offset);
        if (!scope.Open()) continue;
        std::string leafName = namePrefix.empty() ? pl.Name() : (namePrefix + "." + pl.Name());
        if (IsScalarLeafType(*h.type)
            || (*h.type == "StructProperty" && IsWholeStruct(wholeStructs, *h.structName))) {
            ContainerLeaf lf{ arrayPath, elemIndex, elemStructAddr, elemBaseAddr,
                              leafName, base + pl.offset, *h.type, h.size, h.boolMask,
                              kind, anchor, depth, past, &flags };
            if (past) --*pastLeft;
            visit(lf);
        } else if (h.structAddr) {
            EmitStructDirectLeaves(h.structAddr, base + pl.offset, arrayPath, elemIndex,
                                   elemStructAddr, elemBaseAddr, leafName, kind, anchor,
                                   depth, structDepth + 1, visit, flags, wholeStructs, past, pastLeft);
        }
    }
}

// Where a container walk is: the way from its object to the struct in hand, and to the bIsSet of each optional it is in.
struct WalkTrail {
    Radar::FlagPath              to{ 0 };
    std::vector<Radar::FlagPath> set;
};

// True when an element of `cfe`, a container of a struct at `depth`, can hold a value `lim.wants` takes, in itself or in
// the containers the walk would still go into. Level by level, so a struct is seen first where most is left to go into.
static bool CanHoldWanted(const ContainerCacheEntry& cfe, int depth, const WalkLeafLimits& lim) {
    std::vector<uintptr_t> level;
    std::unordered_set<uintptr_t> seen;
    const auto side = [&](uintptr_t structAddr, const std::string& leafType, int at, std::vector<uintptr_t>& next) {
        if (!structAddr) return IsScalarLeafType(leafType) && lim.wants(leafType, true, at);
        if (seen.insert(structAddr).second) next.push_back(structAddr);
        return false;
    };
    const auto element = [&](const ContainerCacheEntry& c, int at, std::vector<uintptr_t>& next) {
        if (c.kind != ContainerKind::Map) return side(c.elemStruct, c.elemLeafType, at, next);
        const bool value = side(c.valueStruct, c.valueLeafType, at, next);
        return side(c.keyStruct, c.keyLeafType, at, next) || value;
    };
    int at = depth + 1;
    if (element(cfe, at, level)) return true;
    for (; !level.empty(); ++at) {
        std::vector<uintptr_t> next;
        for (size_t i = 0; i < level.size(); ++i) {   // grows by the structs its own are made of
            const uintptr_t structAddr = level[i];
            for (const FieldInfo& f : Ubel::WalkClassEx(structAddr).Fields) {
                const HeldValue h = HeldBy(f);
                if (IsScalarLeafType(*h.type) ? lim.wants(*h.type, false, at)
                                              : h.structAddr && side(h.structAddr, *h.type, at, level)) return true;
            }
            if (at > lim.maxDepth) continue;
            for (const auto& c : GetClassContainers(structAddr))
                if (c.stride > 0 && element(c, at + 1, next)) return true;
        }
        level.swap(next);
    }
    return false;
}

// Recursive container walk. `pathPrefix` is the dotted+indexed path accumulated
// so far ("" at the object). Emits container-element leaves (depth >= 1).
static void WalkContainerLeaves(uintptr_t structBase, uintptr_t structAddr,
                                const std::string& pathPrefix, int depth,
                                const WalkLeafLimits& lim, const ContainerLeafVisitor& visit,
                                int64_t* visited = nullptr, WalkTrail* trail = nullptr) {
    WalkTrail fresh;
    if (!trail) trail = &fresh;
    if (depth > lim.maxDepth) return;
    if (lim.aborted && lim.aborted()) return;
    // Total-element budget exceeded — bail this (and, via the per-element check
    // below, every in-flight) frame fast. `visited` is shared across the whole
    // top-level walk by passing the same pointer down the recursion.
    // Only PAST it: a walk that ends exactly on its budget has read everything, and one that did not says so by going over.
    if (visited && lim.maxTotalElems > 0 && *visited > lim.maxTotalElems) return;

    const auto& containers = GetClassContainers(structAddr);
    for (const auto& cfe : containers) {
        if (cfe.stride <= 0) continue;
        uintptr_t fieldAddr = structBase + cfe.offset;
        if (!AllFlagsSet(cfe.setFlags, fieldAddr)) continue;   // [A2-TOPTIONAL-STRUCT-DESCENT]
        struct Forget { WalkTrail& t; size_t had; ~Forget() { t.set.resize(had); } } forget{ *trail, trail->set.size() };
        for (const int32_t at : cfe.setFlags) {
            trail->set.push_back(trail->to);
            trail->set.back().back() += static_cast<int64_t>(cfe.offset) + at;
        }
        LeafFlags flags{ {}, &trail->set };

        uintptr_t bufData = 0;
        int32_t   slots = 0;
        Macht::TSparseArrayView sa{};
        const bool isSparse = (cfe.kind != ContainerKind::Array);
        // The container's identity AT SCAN TIME, so refine can re-read the
        // header instead of trusting each leaf's absolute address. Built HERE because this
        // is the only scope holding the header address and the raw counts.
        //
        // ⚠ A sparse container's number is `MaxIndex`, its slots in use or freed, never `MaxCapacity`: refine re-reads
        // `MaxIndex`, so a stamped capacity would exceed it for every TSet/TMap with a spare slot, and the shrink rule
        // would DROP every sparse group candidate on the first Next Scan. The walk ends there too: past it are slots
        // the container does not have.
        Radar::LeafAnchor leafAnchor;
        if (cfe.kind == ContainerKind::Array) {
            Macht::TArrayView arr;
            if (!Macht::ReadTArray(fieldAddr, arr)) continue;
            if (arr.Max <= 0 || !arr.Data || arr.Max > Grimoire::SANITY_MAX_CONTAINER_CAPACITY) continue;
            // Use Count (logical) for capture — slack slots hold stale data.
            bufData = arr.Data; slots = arr.Count;
            leafAnchor = Radar::MakeArrayLeafAnchor(fieldAddr, arr.Data, arr.Count,
                                                    /*leafDepth=*/depth + 1);
        } else {
            if (!Macht::ReadTSparseArray(fieldAddr, sa)) continue;
            if (sa.MaxCapacity <= 0 || !sa.Data || sa.MaxCapacity > Grimoire::SANITY_MAX_CONTAINER_CAPACITY) continue;
            bufData = sa.Data; slots = sa.MaxIndex;
            leafAnchor = Radar::MakeSparseLeafAnchor(fieldAddr, sa.Data, sa.MaxIndex,
                                                     /*leafDepth=*/depth + 1);
        }
        if (slots <= 0) continue;

        // Path to THIS container (cfe.name is already a direct-struct-dotted name).
        std::string containerPath = pathPrefix.empty() ? cfe.name : (pathPrefix + "." + cfe.name);

        // Sides to handle: Array/Set element; Map value (+ key). For a struct
        // side recurse + emit its direct leaves; for a leaf side the element IS
        // the value.
        struct Side { uintptr_t structAddr; int32_t regionOff; const char* tag; int32_t wholeSize = 0; };
        Side sides[2];
        int nSides = 0;
        if (cfe.kind == ContainerKind::Map) {
            sides[nSides++] = { cfe.valueStruct, cfe.valueOffset, ".Value" };
            if (cfe.keyStruct) sides[nSides++] = { cfe.keyStruct, 0, ".Key" };
        } else {
            sides[nSides++] = { cfe.elemStruct, 0, "" };
        }
        if (lim.wholeStructs)
            for (int s = 0; s < nSides; ++s)
                if (sides[s].structAddr && IsWholeStruct(lim.wholeStructs, Ubel::GetName(sides[s].structAddr)))
                    sides[s].wholeSize = Ubel::WalkClassEx(sides[s].structAddr).PropertiesSize;

        const int32_t probe = slots < lim.maxElems ? slots : lim.maxElems;
        for (int32_t e = 0; e < probe; ++e) {
            if ((e & 0x3F) == 0 && lim.aborted && lim.aborted()) return;
            if (isSparse && !Macht::IsSparseIndexAllocated(sa, e)) continue;
            // Count each PROCESSED (allocated) element against the total budget;
            // unallocated sparse slots are skipped cheaply and don't count.
            if (visited) {
                ++*visited;
                if (lim.maxTotalElems > 0 && *visited > lim.maxTotalElems) return;
            }
            uintptr_t slotBase = bufData + static_cast<int64_t>(e) * cfe.stride;

            for (int s = 0; s < nSides; ++s) {
                if (sides[s].structAddr) {
                    // Struct element: emit its direct leaves + recurse its containers.
                    std::string sidePath = containerPath;
                    if (cfe.kind == ContainerKind::Map && nSides > 1) sidePath += sides[s].tag;
                    uintptr_t elemBase = slotBase + sides[s].regionOff;
                    if (sides[s].wholeSize > 0) {
                        // Named as a scalar side is: a map's always by its side.
                        const std::string empty, type = "StructProperty";
                        const std::string wholePath = containerPath + sides[s].tag;
                        visit(ContainerLeaf{ wholePath, e, 0, slotBase, empty, elemBase, type, sides[s].wholeSize, 0xFF,
                                             cfe.kind, leafAnchor, depth + 1, false, &flags });
                        continue;
                    }
                    EmitStructDirectLeaves(sides[s].structAddr, elemBase, sidePath, e,
                                           sides[s].structAddr, elemBase, "", cfe.kind,
                                           leafAnchor, depth + 1, 0, visit, flags, lim.wholeStructs);
                    trail->to.back() += cfe.offset;
                    trail->to.push_back(static_cast<int64_t>(e) * cfe.stride + sides[s].regionOff);
                    WalkContainerLeaves(elemBase, sides[s].structAddr,
                                        sidePath + "[" + std::to_string(e) + "]", depth + 1, lim, visit, visited, trail);
                    trail->to.pop_back();
                    trail->to.back() -= cfe.offset;
                } else if (s == 0 && cfe.kind != ContainerKind::Map
                           && IsScalarLeafType(cfe.elemLeafType)) {
                    // Leaf-container element (TArray<int> / TSet<int>): the element
                    // IS the value at slotBase, and cfe.elemLeafType is its real type.
                    // (Map scalar sides are handled below — for a Map, cfe.innerType
                    // is the "K -> V" label, not a leaf type, and the two sides live
                    // at distinct offsets, so they need the per-side handling.)
                    const std::string empty;
                    ContainerLeaf lf{ containerPath, e, 0, slotBase, empty,
                                      slotBase, cfe.elemLeafType, 0 /*caller resolves size*/, 0xFF,
                                      cfe.kind, leafAnchor, depth + 1, false, &flags };
                    visit(lf);
                }
            }

            // Scalar Map sides (scalar-valued / scalar-keyed maps, e.g.
            // TMap<Name,int>). The struct-side loop above handled struct key/value
            // sides; here we emit the LEAF a scalar key/value forms. The value
            // lives at slotBase+valueOffset, the key at slotBase (pair+0). Paths
            // get ".Value" / ".Key" so the two never collide — matching the
            // top-level static map scan (sf.name = base + ".Value"/".Key") and the
            // struct-both-sides convention. Each side is emitted only when it is
            // scalar (*Struct == 0); a struct side is already covered above, so a
            // map never double-emits a side. leafName "" = the element IS the value
            // (consumers treat the whole side as one scalar container / block).
            if (cfe.kind == ContainerKind::Map) {
                if (cfe.valueStruct == 0 && IsScalarLeafType(cfe.valueLeafType)) {
                    const std::string empty;
                    std::string vpath = containerPath; vpath += ".Value";
                    ContainerLeaf lf{ vpath, e, 0, slotBase, empty,
                                      slotBase + cfe.valueOffset, cfe.valueLeafType,
                                      0 /*caller resolves size*/, 0xFF, cfe.kind,
                                      leafAnchor, depth + 1, false, &flags };
                    visit(lf);
                }
                if (cfe.keyStruct == 0 && IsScalarLeafType(cfe.keyLeafType)) {
                    const std::string empty;
                    std::string kpath = containerPath; kpath += ".Key";
                    ContainerLeaf lf{ kpath, e, 0, slotBase, empty,
                                      slotBase /*key at pair+0*/, cfe.keyLeafType,
                                      0 /*caller resolves size*/, 0xFF, cfe.kind,
                                      leafAnchor, depth + 1, false, &flags };
                    visit(lf);
                }
            }
        }
        if (lim.cut && !*lim.cut && slots > probe) {
            // A sparse container's slots past the cap may all be free ones.
            int32_t e = probe;
            while (isSparse && e < slots && !Macht::IsSparseIndexAllocated(sa, e)) ++e;
            *lim.cut = e < slots && CanHoldWanted(cfe, depth, lim);
        }
    }
}

// Helper: emit one ContainerMatch given a resolved hit. Reads owner name +
// class name lazily so we only pay that cost when a match is actually found.
// A search hit's owner: its name and its class's as the walker shows them, FName number included.
static void ReadOwnerNames(uintptr_t obj, uintptr_t cls, std::string& name, std::string& className) {
    name = Ubel::ReadFNameAt(obj, Grimoire::OFF_UOBJECT_NAME);
    className = Ubel::ReadFNameAt(cls, Grimoire::OFF_UOBJECT_NAME);
}

static ContainerMatch BuildMatch(uintptr_t obj, int32_t ownerIndex, uintptr_t cls,
                                  const ContainerCacheEntry& cfe,
                                  uintptr_t dataAddr, int32_t count,
                                  int32_t elementIndex, int32_t intraOffset,
                                  const char* note = "") {
    ContainerMatch m;
    m.ownerObj     = obj;
    m.ownerIndex   = ownerIndex;
    ReadOwnerNames(obj, cls, m.ownerName, m.ownerClassName);

    m.fieldOffset  = cfe.offset;
    m.fieldName    = cfe.name;
    m.fieldType    = (cfe.kind == ContainerKind::Array) ? "ArrayProperty"
                   : (cfe.kind == ContainerKind::Set)   ? "SetProperty"
                                                        : "MapProperty";
    m.innerType    = cfe.innerType;
    m.elementSize  = cfe.stride;
    m.elementIndex = elementIndex;
    m.intraOffset  = intraOffset;
    m.dataAddr     = dataAddr;
    m.count        = count;
    m.mapValueSide = cfe.kind == ContainerKind::Map && intraOffset >= cfe.valueOffset;
    m.note         = note ? note : "";
    return m;
}

std::vector<ContainerMatch> FindInContainers(uintptr_t addr, int32_t maxResults,
                                              ContainerScanStats* stats) {
    std::vector<ContainerMatch> matches;
    if (stats) *stats = {};
    if (!addr || !s_arrayAddr) return matches;
    if (maxResults <= 0) maxResults = 16;

    int32_t count = GetCount();
    if (count <= 0) return matches;
    if (stats) stats->objectsTotal = count;

    LOG_INFO("FindInContainers: scanning %d objects for addr 0x%llX",
             count, static_cast<unsigned long long>(addr));

    // Per-call deadline so a slow / huge-class game doesn't hang the UI.
    // 15s leaves room for the first scan of a game with hundreds of thousands
    // of objects — the first scan primes the per-class cache, so later scans
    // are far faster.
    constexpr int kDeadlineMs = 15000;
    auto t0 = std::chrono::steady_clock::now();

    // Parallel GObjects walk. GetClassContainers + Ubel caches are mutex-guarded,
    // so per-thread state is just the match buffer + diagnostic counters; the
    // ascending-tid merge below reproduces the serial ascending-index ordering.
    struct ThreadResult {
        std::vector<ContainerMatch> matches;
        int32_t                     scanned       = 0;
        int32_t                     classesWalked = 0;
    };

    auto scan = ParallelGObjectsScan<ThreadResult>(count,
        [&](ThreadResult& tr, int32_t beginIdx, int32_t endIdx,
            std::atomic<bool>& deadlineHit) {

        // maxResults is a per-thread local cap; the ascending-tid merge truncates
        // to maxResults, reproducing the serial "first N in ascending index order".
        for (int32_t i = beginIdx; i < endIdx && static_cast<int>(tr.matches.size()) < maxResults; ++i) {
        // Chunk-relative stride (see ScanForValue) so the deadline + sibling
        // deadlineHit check fires from this chunk's first iteration.
        if (((i - beginIdx) & 0x3FF) == 0) {
            if (deadlineHit.load(std::memory_order_relaxed)) return;
            // Serial path has no cancel-watcher thread — poll Tot here so the
            // scan still bails promptly; setting deadlineHit also stops siblings
            // on the parallel path.
            if (Tot::Requested()) { deadlineHit.store(true, std::memory_order_relaxed); return; }
            auto dt = std::chrono::duration_cast<std::chrono::milliseconds>(
                          std::chrono::steady_clock::now() - t0).count();
            if (dt > kDeadlineMs) {
                deadlineHit.store(true, std::memory_order_relaxed);
                return;
            }
        }
        tr.scanned++;

        uintptr_t obj = GetByIndex(i);
        if (!obj) continue;

        uintptr_t cls = 0;
        if (!Macht::ReadSafe(obj + Grimoire::OFF_UOBJECT_CLASS, cls) || !cls) continue;

        const auto& containers = GetClassContainers(cls);
        if (containers.empty()) continue;
        ++tr.classesWalked;

        for (const auto& cfe : containers) {
            uintptr_t fieldAddr = obj + cfe.offset;
            if (!AllFlagsSet(cfe.setFlags, fieldAddr)) continue;   // [A2-TOPTIONAL-STRUCT-DESCENT]

            if (cfe.kind == ContainerKind::Array) {
                Macht::TArrayView arr;
                if (!Macht::ReadTArray(fieldAddr, arr)) continue;
                if (arr.Max <= 0 || !arr.Data) continue;
                // ReadTArray sanity-caps Count at 1M but not Max. A corrupted
                // Max would project a huge buffer span and dilute results.
                // Apply the same cap defensively.
                if (arr.Max > Grimoire::SANITY_MAX_CONTAINER_CAPACITY) continue;

                // Use Max (allocated capacity) rather than Count so we also
                // catch addresses landing in the array's slack region — when
                // a value comes from a previously-shrunk array element the
                // memory often still holds the last-written game value.
                uintptr_t bufEnd = arr.Data + static_cast<int64_t>(arr.Max) * cfe.stride;
                if (addr < arr.Data || addr >= bufEnd) continue;

                int32_t intraTotal = static_cast<int32_t>(addr - arr.Data);
                int32_t elemIdx    = intraTotal / cfe.stride;
                const char* note   = (elemIdx >= arr.Count) ? "slack" : "";

                auto m = BuildMatch(obj, i, cls, cfe, arr.Data, arr.Count,
                                    elemIdx, intraTotal % cfe.stride, note);
                LOG_INFO("FindInContainers: hit %s.%s[%d]+0x%X (Array%s, owner=0x%llX, %s)",
                         m.ownerName.c_str(), m.fieldName.c_str(),
                         m.elementIndex, m.intraOffset,
                         note[0] ? "/slack" : "",
                         static_cast<unsigned long long>(obj),
                         m.ownerClassName.c_str());
                tr.matches.push_back(std::move(m));
            }
            else { // Set or Map — both use TSparseArray
                Macht::TSparseArrayView sa;
                if (!Macht::ReadTSparseArray(fieldAddr, sa)) continue;
                if (sa.MaxCapacity <= 0 || !sa.Data) continue;
                // Defensive cap — same rationale as Array.Max above.
                if (sa.MaxCapacity > Grimoire::SANITY_MAX_CONTAINER_CAPACITY) continue;

                // TSparseArray frees slots without overwriting them, so an
                // address landing on a free-list slot may still hold the
                // last-written value. Don't filter — surface them with a
                // "freed" note so the user can judge.
                uintptr_t bufEnd = sa.Data + static_cast<int64_t>(sa.MaxCapacity) * cfe.stride;
                if (addr < sa.Data || addr >= bufEnd) continue;

                int32_t intraTotal = static_cast<int32_t>(addr - sa.Data);
                int32_t sparseIdx  = intraTotal / cfe.stride;
                bool allocated = Macht::IsSparseIndexAllocated(sa, sparseIdx);
                const char* note = allocated ? "" : "freed";

                int32_t logicalCount = sa.MaxIndex - sa.NumFreeIndices;
                auto m = BuildMatch(obj, i, cls, cfe, sa.Data, logicalCount,
                                    sparseIdx, intraTotal % cfe.stride, note);
                LOG_INFO("FindInContainers: hit %s.%s[%d]+0x%X (%s%s, owner=0x%llX, %s)",
                         m.ownerName.c_str(), m.fieldName.c_str(),
                         m.elementIndex, m.intraOffset,
                         m.fieldType.c_str(),
                         note[0] ? "/freed" : "",
                         static_cast<unsigned long long>(obj),
                         m.ownerClassName.c_str());
                tr.matches.push_back(std::move(m));
            }

            if (static_cast<int>(tr.matches.size()) >= maxResults) break;
        }
    }
    });  // ParallelGObjectsScan

    // Fold per-thread stats; match vectors concat in ascending tid order.
    int32_t scanned = 0, classesWalked = 0;
    for (auto& tr : scan.perThread) {
        scanned       += tr.scanned;
        classesWalked += tr.classesWalked;
    }
    matches = ConcatTruncate(scan.perThread, &ThreadResult::matches, maxResults);

    auto dt = std::chrono::duration_cast<std::chrono::milliseconds>(
                  std::chrono::steady_clock::now() - t0).count();
    if (stats) {
        stats->objectsScanned = scanned;
        stats->classesPrimed  = classesWalked;
        stats->durationMs     = static_cast<int64_t>(dt);
        stats->deadlineHit    = scan.incomplete();
    }
    LOG_INFO("FindInContainers: found %d matches in %lld ms (scanned %d/%d, %d non-empty classes, %d thread(s)%s)",
             static_cast<int>(matches.size()), static_cast<long long>(dt),
             scanned, count, classesWalked, scan.nthreads, scan.deadlineHit ? ", DEADLINE HIT" : "");
    return matches;
}

// === Deep (recursive) container descent ===
//
// The shallow FindInContainers above bounds-checks `addr` against each
// container buffer at fixed offsets within the object (incl. those nested in
// DIRECT structs — GetClassContainers flattens that). It finds inline values:
// a TArray<int>'s elements, or a field of a struct stored INLINE in a
// TArray<FStruct> buffer (e.g. SaveSlotList[1].GP at SaveSlotList+0x4D8).
//
// It CANNOT find a value in a SEPARATELY-allocated nested container — e.g. a
// TArray<int> whose header is inline in a struct element but whose data buffer
// lives elsewhere on the heap (SaveSlotList[1].MsTuneData.MsTunes[0].
// WeaponTuneList[0].Tunes[N]). The deep matcher recurses into struct elements,
// reading each level's nested container headers and checking `addr` against
// THEIR buffers, building the full chain.

// Try to locate `addr` within the containers of the struct at `structAddr`
// (instance data based at `structBase`), descending into struct elements up to
// maxDepth. On success appends one-or-more hops (this level down) to `chain`
// and returns true. `maxElemProbe` caps elements visited per container.
static bool MatchAddrInStructContainers(
    uintptr_t addr, uintptr_t structBase, uintptr_t structAddr,
    int depth, int maxDepth, int maxElemProbe,
    const std::chrono::steady_clock::time_point& t0, int kDeadlineMs,
    std::atomic<bool>& deadlineHit, std::vector<ContainerHop>& chain)
{
    if (depth > maxDepth) return false;
    if (deadlineHit.load(std::memory_order_relaxed)) return false;
    if (Tot::Requested()) { deadlineHit.store(true, std::memory_order_relaxed); return false; }
    if (std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now() - t0).count() > kDeadlineMs) {
        deadlineHit.store(true, std::memory_order_relaxed);
        return false;
    }

    const auto& containers = GetClassContainers(structAddr);
    for (const auto& cfe : containers) {
        if (cfe.stride <= 0) continue;
        uintptr_t fieldAddr = structBase + cfe.offset;
        if (!AllFlagsSet(cfe.setFlags, fieldAddr)) continue;   // [A2-TOPTIONAL-STRUCT-DESCENT]

        uintptr_t bufData = 0;
        int32_t   capacity = 0;       // Max (array) / MaxCapacity (sparse)
        int32_t   logicalCount = 0;   // Count (array) / allocated count (sparse)
        Macht::TSparseArrayView sa{};
        const bool isSparse = (cfe.kind != ContainerKind::Array);

        if (cfe.kind == ContainerKind::Array) {
            Macht::TArrayView arr;
            if (!Macht::ReadTArray(fieldAddr, arr)) continue;
            if (arr.Max <= 0 || !arr.Data || arr.Max > Grimoire::SANITY_MAX_CONTAINER_CAPACITY) continue;
            bufData = arr.Data; capacity = arr.Max; logicalCount = arr.Count;
        } else {
            if (!Macht::ReadTSparseArray(fieldAddr, sa)) continue;
            if (sa.MaxCapacity <= 0 || !sa.Data || sa.MaxCapacity > Grimoire::SANITY_MAX_CONTAINER_CAPACITY) continue;
            bufData = sa.Data; capacity = sa.MaxCapacity;
            logicalCount = sa.MaxIndex - sa.NumFreeIndices;
        }
        uintptr_t bufEnd = bufData + static_cast<int64_t>(capacity) * cfe.stride;

        // Case 1 — addr is INSIDE this buffer: a leaf value, or a field of a
        // struct element stored inline here. This is the terminal hit.
        if (addr >= bufData && addr < bufEnd) {
            int32_t intraTotal  = static_cast<int32_t>(addr - bufData);
            int32_t elemIdx     = intraTotal / cfe.stride;
            int32_t intraInElem = intraTotal % cfe.stride;
            const char* note = "";
            if (cfe.kind == ContainerKind::Array)
                note = (elemIdx >= logicalCount) ? "slack" : "";
            else
                note = Macht::IsSparseIndexAllocated(sa, elemIdx) ? "" : "freed";

            ContainerHop hop;
            hop.fieldOffset  = cfe.offset;
            hop.fieldName    = cfe.name;
            hop.fieldType    = (cfe.kind == ContainerKind::Array) ? "ArrayProperty"
                             : (cfe.kind == ContainerKind::Set)   ? "SetProperty" : "MapProperty";
            hop.innerType    = cfe.innerType;
            hop.elementIndex = elemIdx;
            hop.elementSize  = cfe.stride;
            hop.intraOffset  = intraInElem;
            hop.dataAddr     = bufData;
            hop.count        = logicalCount;
            hop.mapValueSide = (cfe.kind == ContainerKind::Map) && (intraInElem >= cfe.valueOffset);
            hop.note         = note;
            chain.push_back(std::move(hop));
            return true;
        }

        // Case 2 — addr NOT in this buffer, but elements are structs whose
        // OWN (separately-allocated) nested containers may hold addr. Descend.
        if (depth >= maxDepth) continue;
        const bool hasStructElem = (cfe.kind == ContainerKind::Map)
            ? (cfe.valueStruct != 0 || cfe.keyStruct != 0)
            : (cfe.elemStruct != 0);
        if (!hasStructElem) continue;

        const int32_t probeCount = capacity < maxElemProbe ? capacity : maxElemProbe;
        for (int32_t e = 0; e < probeCount; ++e) {
            if ((e & 0x3F) == 0 && deadlineHit.load(std::memory_order_relaxed)) return false;
            if (isSparse && !Macht::IsSparseIndexAllocated(sa, e)) continue;
            uintptr_t slotBase = bufData + static_cast<int64_t>(e) * cfe.stride;

            // Sides to descend, value-first for maps (the common case).
            struct Side { uintptr_t s; int32_t regionOff; bool isValue; };
            Side sides[2];
            int nSides = 0;
            if (cfe.kind == ContainerKind::Map) {
                if (cfe.valueStruct) sides[nSides++] = { cfe.valueStruct, cfe.valueOffset, true };
                if (cfe.keyStruct)   sides[nSides++] = { cfe.keyStruct, 0, false };
            } else {
                sides[nSides++] = { cfe.elemStruct, 0, false };
            }

            for (int s = 0; s < nSides; ++s) {
                ContainerHop hop;
                hop.fieldOffset  = cfe.offset;
                hop.fieldName    = cfe.name;
                hop.fieldType    = (cfe.kind == ContainerKind::Array) ? "ArrayProperty"
                                 : (cfe.kind == ContainerKind::Set)   ? "SetProperty" : "MapProperty";
                hop.innerType    = cfe.innerType;
                hop.elementIndex = e;
                hop.elementSize  = cfe.stride;
                hop.intraOffset  = 0;   // intermediate hop — leaf intra lives on the deepest hop
                hop.dataAddr     = bufData;
                hop.count        = logicalCount;
                hop.mapValueSide = sides[s].isValue;
                hop.note         = (isSparse && !Macht::IsSparseIndexAllocated(sa, e)) ? "freed" : "";
                chain.push_back(std::move(hop));
                if (MatchAddrInStructContainers(addr, slotBase + sides[s].regionOff,
                                                sides[s].s, depth + 1, maxDepth, maxElemProbe,
                                                t0, kDeadlineMs, deadlineHit, chain))
                    return true;
                chain.pop_back();   // backtrack — this element didn't lead to addr
            }
        }
    }
    return false;
}

std::vector<ContainerMatch> FindInContainersDeep(uintptr_t addr, int32_t maxResults,
                                                 int32_t maxDepth, int32_t maxElemProbe,
                                                 ContainerScanStats* stats) {
    std::vector<ContainerMatch> matches;
    if (stats) *stats = {};
    if (!addr || !s_arrayAddr) return matches;
    if (maxResults <= 0) maxResults = 8;
    if (maxDepth < 1) maxDepth = 1;
    if (maxElemProbe < 1) maxElemProbe = 256;   // per-container element cap during descent

    int32_t count = GetCount();
    if (count <= 0) return matches;
    if (stats) stats->objectsTotal = count;

    LOG_INFO("FindInContainersDeep: scanning %d objects for addr 0x%llX (maxDepth=%d, maxElemProbe=%d)",
             count, static_cast<unsigned long long>(addr), maxDepth, maxElemProbe);

    constexpr int kDeadlineMs = 15000;
    auto t0 = std::chrono::steady_clock::now();

    struct ThreadResult {
        std::vector<ContainerMatch> matches;
        int32_t                     scanned       = 0;
        int32_t                     classesWalked = 0;
    };

    auto scan = ParallelGObjectsScan<ThreadResult>(count,
        [&](ThreadResult& tr, int32_t beginIdx, int32_t endIdx,
            std::atomic<bool>& deadlineHit) {
        for (int32_t i = beginIdx; i < endIdx && static_cast<int>(tr.matches.size()) < maxResults; ++i) {
            if (((i - beginIdx) & 0x3FF) == 0) {
                if (deadlineHit.load(std::memory_order_relaxed)) return;
                if (Tot::Requested()) { deadlineHit.store(true, std::memory_order_relaxed); return; }
                if (std::chrono::duration_cast<std::chrono::milliseconds>(
                        std::chrono::steady_clock::now() - t0).count() > kDeadlineMs) {
                    deadlineHit.store(true, std::memory_order_relaxed);
                    return;
                }
            }
            tr.scanned++;

            uintptr_t obj = GetByIndex(i);
            if (!obj) continue;
            uintptr_t cls = 0;
            if (!Macht::ReadSafe(obj + Grimoire::OFF_UOBJECT_CLASS, cls) || !cls) continue;

            const auto& containers = GetClassContainers(cls);
            if (containers.empty()) continue;
            ++tr.classesWalked;

            std::vector<ContainerHop> chain;
            if (!MatchAddrInStructContainers(addr, obj, cls, 0, maxDepth, maxElemProbe,
                                             t0, kDeadlineMs, deadlineHit, chain)
                || chain.empty())
                continue;

            ContainerMatch m;
            m.ownerObj   = obj;
            m.ownerIndex = i;
            ReadOwnerNames(obj, cls, m.ownerName, m.ownerClassName);

            const auto& h0 = chain.front();
            m.fieldOffset  = h0.fieldOffset;
            m.fieldName    = h0.fieldName;
            m.fieldType    = h0.fieldType;
            m.innerType    = h0.innerType;
            m.elementIndex = h0.elementIndex;
            m.elementSize  = h0.elementSize;
            m.intraOffset  = h0.intraOffset;
            m.dataAddr     = h0.dataAddr;
            m.count        = h0.count;
            m.mapValueSide = h0.mapValueSide;
            m.note         = h0.note;
            for (size_t k = 1; k < chain.size(); ++k)
                m.nestedChain.push_back(chain[k]);

            LOG_INFO("FindInContainersDeep: hit %s.%s (owner=0x%llX, %s, %zu hop(s) deep)",
                     m.ownerName.c_str(), m.fieldName.c_str(),
                     static_cast<unsigned long long>(obj), m.ownerClassName.c_str(),
                     m.nestedChain.size() + 1);

            tr.matches.push_back(std::move(m));
            // One match is the answer for a by-address lookup — stop siblings.
            deadlineHit.store(true, std::memory_order_relaxed);
            return;
        }
    });

    int32_t scanned = 0, classesWalked = 0;
    for (auto& tr : scan.perThread) {
        scanned       += tr.scanned;
        classesWalked += tr.classesWalked;
    }
    matches = ConcatTruncate(scan.perThread, &ThreadResult::matches, maxResults);

    auto dt = std::chrono::duration_cast<std::chrono::milliseconds>(
                  std::chrono::steady_clock::now() - t0).count();
    if (stats) {
        stats->objectsScanned = scanned;
        stats->classesPrimed  = classesWalked;
        stats->durationMs     = static_cast<int64_t>(dt);
        // Early-out sets the shared flag too; a real deadline only when nothing matched.
        // The && matches.empty() is deliberate masking: "we stopped early BUT found what
        // you asked for" is complete enough. A FAULT is not maskable that way — the
        // unwalked range could have held matches we will never know about.
        stats->deadlineHit    = (scan.deadlineHit && matches.empty()) || scan.workerFaulted;
    }
    LOG_INFO("FindInContainersDeep: found %d match(es) in %lld ms (scanned %d/%d, %d thread(s)%s)",
             static_cast<int>(matches.size()), static_cast<long long>(dt),
             scanned, count, scan.nthreads,
             (scan.deadlineHit && matches.empty()) ? ", DEADLINE HIT" : "");
    return matches;
}

// === Reverse Reference Search ===
//
// Per-class cache of pointer-shaped fields and Object array fields.
// Built lazily, mirrors the container cache pattern.
//
// Coverage:
//   - Direct ObjectProperty / ClassProperty / InterfaceProperty
//     (8-byte UObject* read directly at field+0)
//   - Direct WeakObjectProperty / SoftObjectProperty / SoftClassProperty /
//     LazyObjectProperty, and 4.11-4.17's asset pointers (IsWeakLikeProp)
//     (FWeakObjectPtr at field+0 → resolved via
//     ResolveWeakObjectPtr; only matches when the ref is currently bound
//     to a live UObject)
//   - DelegateProperty (single FScriptDelegate — FWeakObjectPtr target at
//     field+0; same resolution path)
//   - MulticastInlineDelegateProperty / MulticastDelegateProperty
//     (FMulticastScriptDelegate is just TArray<FScriptDelegate> at
//     field+0; each element's FWeakObjectPtr is the binding target).
//     MulticastSparseDelegateProperty deliberately NOT covered — bindings
//     live in FSparseDelegateStorage rather than at the field.
//   - OptionalProperty<T> for pointer-shaped T — bucketed alongside its
//     bare T because the intrusive layout is identical at field+0.
//   - TArray<UObject*> / TArray<UClass*> (8-byte stride)
//   - TArray<FScriptInterface> (16-byte stride, ptr at elem+0)
//   - TArray<FWeakObjectPtr> / TArray<FSoftObjectPtr> /
//     TArray<FLazyObjectPtr> / TArray<FScriptDelegate> (variable stride,
//     FWeakObjectPtr at elem+0)
//   - TMap<UObject*,V> / TMap<K,UObject*> (TSparseArray walk, allocated
//     slots only — frees aren't real references)
//   - TSet<UObject*> (TSparseArray walk, allocated slots only)
//
// Each entry's `offset` is absolute within the owner UObject (parent
// struct offsets pre-summed for nested fields, depth-capped at 3).

struct DirectPointerEntry {
    int32_t     offset;
    std::string name;
    std::string typeName;     // "ObjectProperty" / "ClassProperty" / "InterfaceProperty"
    std::vector<int32_t> setFlags;    // bIsSet of the optional it is, and of each it is in, relative to offset
};

// FWeakObjectPtr-shaped single field: { int32 ObjectIndex, int32 Serial }
// at field+0. Soft/Lazy place this same struct at the head of a richer
// envelope (FSoftObjectPath / FGuid follows) but the resolution path is
// identical — the embedded weak ptr is what reveals the live UObject.
struct WeakLikePointerEntry {
    int32_t     offset;
    std::string name;
    std::string typeName;     // the holder's type: one IsWeakLikeProp accepts, a DelegateProperty, or the
                              // OptionalProperty that wraps a weak-like value
    std::vector<int32_t> setFlags;    // bIsSet of the optional it is, and of each it is in, relative to offset
    // Where the FWeakObjectPtr sits inside the field: the access-detector pad for a DelegateProperty on a UE 5.3+
    // checked build, 0 otherwise. `offset` stays the field's own, which is what a reference reports.
    int32_t     payloadOffset = 0;
};

// Is what the entry names there in the object or struct at `base`? [A2-TOPTIONAL-INTRUSIVE] A trailing-flag TOptional
// keeps its old value bytes after Reset(): only its bIsSet byte says whether they are live, so a reset optional's
// stale pointer is NOT a reference. An intrusive one has no such byte: its null IS its unset state.
template <typename Entry>
static bool IsHeld(const Entry& e, uintptr_t base) { return AllFlagsSet(e.setFlags, base + e.offset); }

struct ObjectArrayEntry {
    int32_t     offset;
    std::string name;
    std::string innerType;    // "ObjectProperty" / "ClassProperty"
    std::vector<int32_t> setFlags;    // [A2-TOPTIONAL-STRUCT-DESCENT] each enclosing struct optional's bIsSet, relative to offset
};

// TArray<FScriptInterface>: 16-byte elements, UObject* at elem+0.
struct InterfaceArrayEntry {
    int32_t     offset;
    std::string name;
    std::vector<int32_t> setFlags;    // [A2-TOPTIONAL-STRUCT-DESCENT] each enclosing struct optional's bIsSet, relative to offset
};

// TArray<FWeakObjectPtr>/<FSoftObjectPtr>/<FLazyObjectPtr>: variable
// per-element stride, FWeakObjectPtr at elem+0 in every case.
struct WeakLikeArrayEntry {
    int32_t     offset;
    std::string name;
    std::string innerType;    // Same vocabulary as WeakLikePointerEntry::typeName
    int32_t     elemStride;   // From Ubel::GetArrayInnerElemSize
    // Where the FWeakObjectPtr sits INSIDE each element. 0 for every Weak/Soft/Lazy type,
    // and the access-detector pad for TArray<FScriptDelegate> on a checked build — the one
    // inner type whose payload does not start at the element's own address.
    int32_t     elemWeakOffset = 0;
    std::vector<int32_t> setFlags;    // [A2-TOPTIONAL-STRUCT-DESCENT] each enclosing struct optional's bIsSet, relative to offset
    // Where the TArray header sits inside the field: the access-detector pad for a multicast delegate on a UE 5.3+
    // checked build, 0 otherwise. `offset` stays the field's own, which is what a reference reports.
    int32_t     headerOffset = 0;
};

// The object on one side of a TMap's pair, or in a TSet's element: a pointer, or a handle to resolve (weak, soft and
// lazy pointers, a delegate's target).
struct ObjectSide {
    enum class Kind : uint8_t { None, Pointer, Handle };
    Kind    kind   = Kind::None;
    int32_t within = 0;   // where the side starts in the slot
    int32_t pad    = 0;   // the access detector in front of a delegate, on a checked build

    explicit operator bool() const { return kind != Kind::None; }
    bool IsHandle() const { return kind == Kind::Handle; }
};

// TMap with an object on at least one side. A TMap<UObject*, UObject*> has it on
// both — scan emits one match per matching side.
struct ObjectMapEntry {
    int32_t     offset;
    std::string name;
    int32_t     pairStride;
    ObjectSide  key;
    ObjectSide  value;
    std::string innerLabel;     // "<keyType> → <valueType>" for UI
    std::vector<int32_t> setFlags;    // [A2-TOPTIONAL-STRUCT-DESCENT] each enclosing struct optional's bIsSet, relative to offset
};

// TSet whose element holds an object.
struct ObjectSetEntry {
    int32_t     offset;
    std::string name;
    int32_t     elemStride;
    ObjectSide  elem;
    std::string elemTypeName;
    std::vector<int32_t> setFlags;    // [A2-TOPTIONAL-STRUCT-DESCENT] each enclosing struct optional's bIsSet, relative to offset
};

struct ClassReferenceMeta {
    std::vector<DirectPointerEntry>     directPointers;
    std::vector<WeakLikePointerEntry>   weakLikePointers;
    std::vector<ObjectArrayEntry>       objectArrays;
    std::vector<InterfaceArrayEntry>    interfaceArrays;
    std::vector<WeakLikeArrayEntry>     weakLikeArrays;
    std::vector<ObjectMapEntry>         objectMaps;
    std::vector<ObjectSetEntry>         objectSets;

    bool empty() const {
        return directPointers.empty() && weakLikePointers.empty()
            && objectArrays.empty() && interfaceArrays.empty()
            && weakLikeArrays.empty() && objectMaps.empty()
            && objectSets.empty();
    }
    size_t size() const {
        return directPointers.size() + weakLikePointers.size() + objectArrays.size() + interfaceArrays.size()
            + weakLikeArrays.size() + objectMaps.size() + objectSets.size();
    }
};

static bool IsWeakLikeProp(const std::string& tn) {
    // [UE4-ASSETPTR-PROPS] 4.11-4.17's asset pointers carry the same FWeakObjectPtr at +0 (Ubel::ASSETPTR_PATH).
    return tn == "WeakObjectProperty" || tn == "SoftObjectProperty"
        || tn == "SoftClassProperty"  || tn == "LazyObjectProperty" || Ubel::IsAssetPtrProperty(tn);
}
static bool IsDirectObjectProp(const std::string& tn) {
    return tn == "ObjectProperty" || tn == "ClassProperty";
}

// What a side of a pair, or a set's element, of this type and size holds.
static ObjectSide SideOf(const std::string& typeName, int32_t size, int32_t within) {
    if (IsDirectObjectProp(typeName) || typeName == "InterfaceProperty") return { ObjectSide::Kind::Pointer, within, 0 };
    if (IsWeakLikeProp(typeName)) return { ObjectSide::Kind::Handle, within, 0 };
    if (typeName == "DelegateProperty") {
        // A size that is neither layout's is read unpadded, as a delegate array's element is.
        const int32_t pad = DynOff::DelegatePadFromElementSize(size, 8 + DynOff::SizeofFName());
        return { ObjectSide::Kind::Handle, within, pad < 0 ? 0 : pad };
    }
    return {};
}

static std::unordered_map<uintptr_t, ClassReferenceMeta> s_classRefCache;
static std::mutex s_classRefMutex;

// Recursive walker — descends through StructProperty (depth-capped) and
// emits one cache entry for each pointer-shaped field, pointer-array
// field, ObjectMap, or ObjectSet found. Mirrors CollectContainersRecursive.
static void CollectRefMetaRecursive(uintptr_t structAddr,
                                     int32_t baseOffset,
                                     const std::string& namePrefix,
                                     ClassReferenceMeta& out,
                                     int depth,
                                     const std::vector<int32_t>& gates = {},   // [A2-TOPTIONAL-STRUCT-DESCENT] as CollectContainersRecursive
                                     bool pastFirst = false)
{
    constexpr int kMaxDepth = 3;
    if (depth > kMaxDepth) return;

    const ClassInfo& ci = Ubel::WalkClassEx(structAddr);
    for (const Ubel::FieldPlace& pl : Ubel::FieldPlaces(ci)) {
        const FieldInfo& f = *pl.field;
        const bool past = pastFirst || pl.Past();
        if (past && out.size() >= static_cast<size_t>(Ubel::kMaxPastFirst)) continue;
        if (!f.Address) continue;

        std::string fullName = namePrefix.empty()
            ? pl.Name()
            : (namePrefix + "." + pl.Name());
        int32_t absOffset = baseOffset + pl.offset;
        // [A2-TOPTIONAL-STRUCT-DESCENT] Inside a struct optional every entry carries its bIsSet, relative to the entry.
        std::vector<int32_t> underGates = gates;
        for (int32_t& at : underGates) at -= absOffset;

        // --- Single pointer fields ---
        if (IsDirectObjectProp(f.TypeName) || f.TypeName == "InterfaceProperty") {
            // All three layouts hold a UObject* at field+0 (FScriptInterface
            // also has ifacePtr at +8, but we ignore that — only objPtr is
            // the resolvable reference).
            out.directPointers.push_back({ absOffset, fullName, f.TypeName, underGates });
        }
        else if (IsWeakLikeProp(f.TypeName)) {
            out.weakLikePointers.push_back({ absOffset, fullName, f.TypeName, underGates });
        }
        // --- TOptional<T> wrapping a pointer-shaped T ---
        // [A2-TOPTIONAL-INTRUSIVE] The value sits at field+0 in both layouts, but "unset is
        // encoded as null/zero" holds only for the INTRUSIVE one (a non-nullable object). A
        // TRAILING-FLAG optional keeps its pointer after Reset(), so the entry carries its bIsSet
        // offset and every scan checks it (IsHeld). A layout
        // that fits neither, or an intrusive one with no null state (weak/soft/lazy, interface),
        // is not bucketed: a reference we cannot prove is live is not reported.
        else if (f.TypeName == "OptionalProperty"
              && (IsDirectObjectProp(f.innerType) || f.innerType == "InterfaceProperty"
                  || IsWeakLikeProp(f.innerType))) {
            const auto ol = Ubel::ResolveOptionalLayout(f.Address, f.Size, f.innerType);
            const bool flagged = ol.layout == Ubel::OptionalLayout::TrailingFlag;
            if (flagged) underGates.push_back(ol.innerSize);
            if (flagged || (ol.layout == Ubel::OptionalLayout::Intrusive && IsDirectObjectProp(f.innerType))) {
                if (IsWeakLikeProp(f.innerType))
                    out.weakLikePointers.push_back({ absOffset, fullName, f.TypeName, underGates });
                else
                    out.directPointers.push_back({ absOffset, fullName, f.TypeName, underGates });
            }
        }
        // --- DelegateProperty (single FScriptDelegate) ---
        // Layout: { FWeakObjectPtr Target(8B), FName FunctionName(4/8/12B) }, behind the 8-byte access detector
        // on a UE 5.3+ checked build (the field's own ElementSize says which). The FWeakObjectPtr is the
        // binding's target — same resolution path as WeakObjectProperty, so reuse weakLikePointers.
        // typeName is preserved so the user sees this was reached via a
        // delegate (a "register on click" bind, not a property reference).
        else if (f.TypeName == "DelegateProperty") {
            const int32_t base = 8 + DynOff::SizeofFName();
            const int32_t pad  = DynOff::DelegatePadFromElementSize(f.Size, base);
            // Read at the unpadded place rather than skip, as the delegate-array arm below does: a wrong
            // place cannot manufacture a reference (ResolveWeakAt validates every hit), only miss one.
            if (pad < 0)
                LOG_WARN("ClassReferenceMeta: %s — DelegateProperty ElementSize %d is neither %d nor %d; "
                         "reading at +0, so its binding may be MISSING from Find Refs",
                         fullName.c_str(), f.Size, base, DynOff::DelegatePaddedSize(base));
            out.weakLikePointers.push_back({ absOffset, fullName, f.TypeName, underGates, pad < 0 ? 0 : pad });
        }
        // --- MulticastInline / MulticastDelegate (single field) ---
        // FMulticastScriptDelegate := TArray<FScriptDelegate> at field+0.
        // Each binding has FWeakObjectPtr at elem+0 — same scan logic as
        // weakLikeArrays, just with a delegate-specific stride. (Sparse
        // multicast deliberately excluded: bindings live in
        // FSparseDelegateStorage, not at the field.)
        else if (f.TypeName == "MulticastInlineDelegateProperty"
              || f.TypeName == "MulticastDelegateProperty") {
            // FScriptDelegate { FWeakObjectPtr(8), FName } is alignof 4 -- NO padding, so this
            // wants sizeof(FName) (0xC under CPN), never the 0x10 pair slot. Those list elements are
            // never padded; the CONTAINER is, so the TArray header sits past the detector on a checked
            // build (its 16-byte base, FName-independent, against the field's ElementSize).
            int32_t fnameSize = DynOff::SizeofFName();
            int32_t stride    = 8 + fnameSize;
            const int32_t pad = DynOff::DelegatePadFromElementSize(f.Size, 16);
            if (pad < 0)
                LOG_WARN("ClassReferenceMeta: %s — multicast ElementSize %d is neither 16 nor %d; "
                         "reading its list at +0, so bindings may be MISSING from Find Refs",
                         fullName.c_str(), f.Size, DynOff::DelegatePaddedSize(16));
            out.weakLikeArrays.push_back({ absOffset, fullName,
                                            f.TypeName, stride, 0, underGates, pad < 0 ? 0 : pad });
        }
        // --- Array of pointer-shaped types ---
        else if (f.TypeName == "ArrayProperty") {
            if (IsDirectObjectProp(f.innerType)) {
                out.objectArrays.push_back({ absOffset, fullName, f.innerType, underGates });
            }
            else if (f.innerType == "InterfaceProperty") {
                out.interfaceArrays.push_back({ absOffset, fullName, underGates });
            }
            else if (IsWeakLikeProp(f.innerType)) {
                int32_t es = Ubel::GetArrayInnerElemSize(f.Address);
                if (es > 0) {
                    out.weakLikeArrays.push_back({ absOffset, fullName,
                                                    f.innerType, es, 0, underGates });
                }
            }
            else if (f.innerType == "DelegateProperty") {
                // TArray<FScriptDelegate>. ⚠ Its element layout does NOT match the multicast
                // bindings list — the two-types-one-spelling trap in Grimoire.h. An array's inner
                // FDelegateProperty stores the STANDALONE
                // TScriptDelegate<FNotThreadSafeDelegateMode>, which carries the 8-byte access
                // detector in a checked build; a multicast's invocation list holds the
                // ...NotChecked... variant, which never does.
                const int32_t base     = 8 + DynOff::SizeofFName();
                const int32_t elemSize = Ubel::GetArrayInnerElemSize(f.Address);
                const int32_t pad      = DynOff::DelegatePadFromElementSize(elemSize, base);
                // Falling back to the historical layout rather than skipping: a wrong stride
                // here cannot manufacture a reference (ResolveWeakAt validates every hit
                // against GObjects), so both a wrong stride and a skip fail the same way —
                // by finding nothing. Keeping the scan preserves the Shipping behaviour on a
                // build whose ElementSize we could not read.
                if (pad < 0) {
                    LOG_WARN("ClassReferenceMeta: %s — TArray<FScriptDelegate> inner "
                             "ElementSize is neither %d nor %d; scanning at the unpadded "
                             "stride, so bindings may be MISSING from Find Refs",
                             fullName.c_str(), base,
                             DynOff::DelegatePaddedSize(base));
                }
                const int32_t elemPad = (pad < 0) ? 0 : pad;
                // A recognised size IS the stride; base + pad is 28 with a 12-byte FName, where the
                // element is 32 (Grimoire.h, DelegatePaddedSize).
                out.weakLikeArrays.push_back({ absOffset, fullName, f.innerType,
                                               (pad < 0) ? base : elemSize, elemPad, underGates });
            }
        }
        // --- Map with pointer-shaped key and/or value ---
        else if (f.TypeName == "MapProperty") {
            if (SideOf(f.keyType, 0, 0) || SideOf(f.valueType, 0, 0)) {
                Ubel::MapPairLayout layout;
                if (Ubel::GetMapPairLayout(f.Address, layout)
                    && layout.pairStride > 0) {
                    ObjectMapEntry e;
                    e.offset        = absOffset;
                    e.name          = fullName;
                    e.pairStride    = layout.pairStride;
                    e.key           = SideOf(f.keyType, layout.keySize, 0);
                    e.value         = SideOf(f.valueType, layout.valueSize, layout.valueOffset);
                    e.innerLabel    = f.keyType + " → " + f.valueType;
                    e.setFlags      = underGates;
                    out.objectMaps.push_back(std::move(e));
                }
            }
        }
        // --- Set with pointer-shaped element ---
        else if (f.TypeName == "SetProperty") {
            // GetArrayInnerElemSize reads the element of a set as well: its property is where an array's is.
            if (const ObjectSide elem = SideOf(f.elemType, Ubel::GetArrayInnerElemSize(f.Address), 0)) {
                int32_t st = Ubel::GetSetElementStride(f.Address);
                if (st > 0) {
                    out.objectSets.push_back({ absOffset, fullName,
                                                st, elem, f.elemType, underGates });
                }
            }
        }
        // --- Recurse into nested structs ---
        else if (f.TypeName == "StructProperty") {
            uintptr_t innerStruct = 0;
            if (Macht::ReadSafe(f.Address + DynOff::FSTRUCTPROP_STRUCT, innerStruct)
                && innerStruct) {
                CollectRefMetaRecursive(innerStruct, absOffset, fullName,
                                         out, depth + 1, gates, past);
            }
        }
        else if (f.TypeName == "OptionalProperty"
                 && f.innerType == "StructProperty") {
            // [A2-TOPTIONAL-STRUCT-DESCENT] The value lives at field+0, but the bIsSet byte DOES matter:
            // UE's MarkUnset destroys the value and clears the flag, and zeroes no bytes, so a reset
            // TOptional<FMyStruct{ AActor* Target }> still holds its Target -- reported as a live reference.
            // Descend only into a TrailingFlag optional, carrying its flag and those above it to every entry below;
            // Intrusive / Unknown are refused.
            const auto ol = Ubel::ResolveOptionalLayout(f.Address, f.Size, "StructProperty");
            uintptr_t innerStruct = 0;
            if (ol.layout == Ubel::OptionalLayout::TrailingFlag && ol.innerProp
                && Macht::ReadSafe(ol.innerProp + DynOff::FSTRUCTPROP_STRUCT, innerStruct)
                && innerStruct) {
                std::vector<int32_t> under = gates;
                under.push_back(absOffset + ol.innerSize);
                CollectRefMetaRecursive(innerStruct, absOffset, fullName,
                                         out, depth + 1, under, past);
            }
        }
    }
}

static const ClassReferenceMeta& GetClassRefMeta(uintptr_t cls) {
    const uintptr_t key = DynOff::FamilyCacheKey(cls);   // [FAMILY-EPOCH] taken once, as in GetClassContainers
    {
        std::lock_guard<std::mutex> lk(s_classRefMutex);
        auto it = s_classRefCache.find(key);
        if (it != s_classRefCache.end()) return it->second;
    }

    // ⚠ DO NOT MEMOIZE A BUILD THAT CAME FROM AN UNREADABLE CLASS.
    //
    // The emplace below is permanent — nothing ever evicts from this map — so a single
    // transient read fault on `cls` pins an EMPTY result for the rest of the process, and
    // every later scan of that class silently finds nothing. This is reachable today: the
    // callers guard only `!cls` (e.g. Aura.cpp's `if (!ReadSafe(obj + OFF_UOBJECT_CLASS,
    // cls) || !cls) continue;`) and pass class pointers read straight out of live objects.
    //
    // The test is the walk's own verdict, not a new heuristic: WalkClassEx returns
    // `s_emptyClassInfo` — default-constructed, so Address == 0 — both when the address is
    // null and when ShouldPublishClassWalk REFUSES the class (Ubel.cpp), while a
    // good walk sets `info.Address = uclassAddr`. So `Address != cls` means "this class did
    // not walk", and caching anything derived from it would be caching a failure.
    //
    // Costs one WalkClassEx on cache MISSES only, and the builder below calls it anyway —
    // so on a healthy class this is a cache hit, not a second walk.
    //
    // ⚠ This does NOT cover a recycled UClass* (a freed class whose address a new class
    // reuses): that needs a return-type refactor across the class caches,
    // [A10-SCOPE-2026-08-24].
    static const ClassReferenceMeta s_emptyRefMeta;
    if (Ubel::WalkClassEx(cls).Address != cls) return s_emptyRefMeta;

    ClassReferenceMeta meta;
    CollectRefMetaRecursive(cls, 0, "", meta, 0);

    if (g_beforeFamilyCachePublishForTest) g_beforeFamilyCachePublishForTest("ClassRefMeta");
    std::lock_guard<std::mutex> lk(s_classRefMutex);
    auto [ins, _] = s_classRefCache.emplace(key, std::move(meta));
    return ins->second;
}

static void FillRefMatchOwner(ReferenceMatch& m, uintptr_t obj, int32_t idx, uintptr_t cls) {
    m.ownerObj   = obj;
    m.ownerIndex = idx;
    ReadOwnerNames(obj, cls, m.ownerName, m.ownerClassName);
}

// Resolve FWeakObjectPtr at `addr` (8 bytes: int32 idx + int32 serial) to
// a live UObject* — same logic Ubel uses, inlined here so the scan loop
// stays self-contained.
static uintptr_t ResolveWeakAt(uintptr_t addr) {
    int32_t objIdx = 0, serial = 0;
    if (!Macht::ReadSafe(addr,     objIdx))  return 0;
    if (!Macht::ReadSafe(addr + 4, serial))  return 0;
    return Ubel::ResolveWeakObjectPtr(objIdx, serial);
}

// The object on `side` of the slot at `slot`, or 0.
static uintptr_t ObjectIn(const ObjectSide& side, uintptr_t slot) {
    const uintptr_t at = slot + side.within + side.pad;
    if (side.IsHandle()) return ResolveWeakAt(at);
    uintptr_t ptr = 0;
    return side && Macht::ReadSafe(at, ptr) ? ptr : 0;
}

// ============================================================
// TMap header reader — shared by FindReferencesToUObject (sparse pass)
// and WalkSparseDelegateBindings.
//
// Layout reference (UE 5.0+, verified against Everspace 2 UE 5.4 PDB,
// FSparseDelegateStorage::SparseDelegates):
//
//   TMap (0x50 bytes):
//     +0x00  Elements.Data.AllocatorInstance.Data    (TPair<...>* heap base)
//     +0x08  Elements.Data.ArrayNum                  (int32, total slots incl. freed)
//     +0x0C  Elements.Data.ArrayMax                  (int32)
//     +0x10  Elements.AllocationFlags inline data    (16B = 128 bits inline)
//     +0x20  Elements.AllocationFlags secondary ptr  (heap if NumBits > 128)
//     +0x28  Elements.AllocationFlags.NumBits        (int32)
//     +0x2C  Elements.AllocationFlags.MaxBits        (int32)
//     +0x30  Elements.FirstFreeIndex                 (int32)
//     +0x34  Elements.NumFreeIndices                 (int32)
//     +0x40  Hash secondary ptr
//     +0x48  HashSize                                (int32)
//
//   FSparseDelegateStorage outer TSetElement stride: 0x60
//     +0x00  Key   (UObjectBase*, 8B)
//     +0x08  Value (inner TMap, 0x50B)
//     +0x58  HashNextId / HashIndex (8B)
//
//   FSparseDelegateStorage inner TSetElement stride:
//     bCasePreservingName=false (FName=8):  TPair=24, +HashId 8 = 0x20
//     bCasePreservingName=true  (FName=0xC, PADDED to 0x10 by the TSharedPtr): TPair=32,
//                                           +HashId 8 = 0x28
//
//   TSharedPtr<TMulticastScriptDelegate, ThreadSafe> (16B):
//     +0x00  Object* (FMulticastScriptDelegate*)
//     +0x08  SharedReferenceCount*
//
//   FMulticastScriptDelegate (16B in Shipping/Test and every UE <= 5.2; 24B in a CHECKED
//   build -- Development/Debug/DebugGame -- from UE 5.3, where TDelegateAccessHandlerBase
//   contributes an 8-byte FMRSWRecursiveAccessDetector base):
//     +0x00  [checked builds only] std::atomic<uint64> access-detector State
//     +pad   TArray<FScriptDelegate> InvocationList { Data, Num, Max }
//   ⛔ "16B, InvocationList at +0" is NOT unconditional: read at +0 in a checked build, a
//   delegate with one live subscriber reports "(0 bindings, sparse)". There is no ElementSize
//   to derive `pad` from on this path (a MulticastSparseDelegateProperty's is
//   sizeof(FSparseDelegate) == 1), so LocateInvocationList below derives it from the
//   object's own invariants instead. DynOff::kDelegateDetectorPad carries the
//   two-types-one-spelling ⚠.
//
//   FScriptDelegate (16B, or 20B for case-preserving FName -- alignof 4, so no padding).
//   ⭐ This is the INVOCATION-LIST element type, which is never padded:
//     +0x00  FWeakObjectPtr Object { int32 Idx, int32 Serial }
//     +0x08  FName FunctionName
// ============================================================

// What LocateInvocationList established. `pad` is meaningful only when `found`.
struct InvocationListView {
    bool      found = false;
    int32_t   pad   = 0;
    uintptr_t data  = 0;
    int32_t   num   = 0;
};

/// Find a FMulticastScriptDelegate's InvocationList header when there is no engine
/// ElementSize to derive the access-detector pad from -- i.e. everywhere we arrive through
/// FSparseDelegateStorage. Returns `found=false` if neither candidate offset holds a
/// coherent list; the caller must then report UNREADABLE rather than zero bindings.
///
/// ⭐ THIS IS A DERIVATION, NOT A PROBE-AND-HOPE. Both candidates are checked against
/// invariants that hold no matter which one is correct:
///
///   * Num >= 1 is REQUIRED, not merely likely. Reaching here means the delegate's FName was
///     found in the storage map, and UE erases that entry the instant the delegate empties --
///     every SparseDelegate.cpp remover does `DelegateMap->Remove(DelegateName)` as soon as
///     `IsBound()` goes false. A located entry therefore HAS a subscriber.
///   * Data must be a userspace pointer, and Max >= Num.
///   * Element 0 must be a real binding: its FName has to resolve to a non-empty string.
///
/// Both wrong readings fail on the FIRST test in practice, which is what makes this safe in
/// both directions. On a checked build the pad=0 candidate reads the zeroed detector as Data
/// and rejects on the null; on Shipping the pad=8 candidate reads {Num,Max} packed as a
/// pointer (e.g. 0x0000000400000001) and rejects as non-userspace.
static InvocationListView LocateInvocationList(uintptr_t mcdAddr) {
    InvocationListView best{};
    if (!mcdAddr) return best;

    const int32_t candidates[2] = { 0, DynOff::kDelegateDetectorPad };
    for (int32_t pad : candidates) {
        uintptr_t data = 0;
        int32_t   num = 0, max = 0;
        if (!Macht::ReadSafe(mcdAddr + pad,        data)) continue;
        if (!Macht::ReadSafe(mcdAddr + pad + 0x08, num))  continue;
        if (!Macht::ReadSafe(mcdAddr + pad + 0x0C, max))  continue;

        if (!IsBoundInvocationListHeader(data, num, max)) continue;

        // Element 0 must name a function. A wrong offset lands on the detector, or on
        // Num/Max read as a pointer, and neither yields a resolvable FName here.
        int32_t comp = 0;
        if (!Macht::ReadSafe(data + 0x08, comp)) continue;
        if (Serie::GetString(comp).empty()) continue;

        if (best.found) {
            // Not expected; if it happens the first candidate (pad 0) wins and the
            // ambiguity is on the record rather than silently resolved.
            LOG_WARN("LocateInvocationList: BOTH pad=%d and pad=%d validate at 0x%llX — "
                     "keeping pad=%d", best.pad, pad,
                     static_cast<unsigned long long>(mcdAddr), best.pad);
            break;
        }
        best.found = true;
        best.pad   = pad;
        best.data  = data;
        best.num   = num;
    }
    return best;
}

// ResolveTMapBitArrayBase — figure out where the AllocationFlags bits live.
// Inline if MaxBits <= 128; heap (secondaryPtr) otherwise.
static uintptr_t ResolveTMapBitArrayBase(uintptr_t mapAddr) {
    uintptr_t secondaryPtr = 0;
    Macht::ReadSafe(mapAddr + 0x20, secondaryPtr);
    if (secondaryPtr) return secondaryPtr;
    return mapAddr + 0x10;  // inline buffer
}

static bool TMapBitSet(uintptr_t bitArrayBase, int32_t idx) {
    if (idx < 0) return false;
    uint32_t word = 0;
    if (!Macht::ReadSafe(bitArrayBase + (idx >> 5) * 4u, word)) return false;
    return (word >> (idx & 31)) & 1u;
}

// Read a TMap header. Returns false on read failure.
struct TMapHeader {
    uintptr_t arrayData      = 0;
    int32_t   arrayNum       = 0;   // total slots (includes freed)
    int32_t   numFreeIndices = 0;
    uintptr_t bitArrayBase   = 0;
};

// [R7-S2] The outer storage key's SHAPE, probed on the first occupied slots. Every stock version that has sparse
// delegates, 4.23 through 5.x, keys it by a raw UObjectBase* (PDB-verified, tools/ghidra/GROUND-TRUTH.md); a licensee
// fork, which no sample covers, could still key it by something else, e.g. an FObjectKey (two small int32s). False
// only when a slot was read and none looked like a pointer. Shared by WalkSparseDelegateBindings and Find References'
// sparse pass, so the two readers of the storage cannot disagree about whether they can read it.
static bool SparseOuterKeysLookLikePointers(const TMapHeader& outerHdr, int32_t outerStride) {
    bool sawSlot = false;
    for (int32_t i = 0; i < outerHdr.arrayNum && i < 64; ++i) {
        if (!TMapBitSet(outerHdr.bitArrayBase, i)) continue;
        uintptr_t k = 0;
        if (!Macht::ReadSafe(outerHdr.arrayData + static_cast<uintptr_t>(i) * outerStride, k)) continue;
        sawSlot = true;
        // A UObjectBase*: in range, 8-aligned, and its ClassPrivate is a pointer too. The range test alone
        // passes an FObjectKey whose serial lands it in userspace, e.g. {3, 5} = 0x0000000500000003.
        uintptr_t cls = 0;
        if (Grimoire::IsUserspacePointer(k) && (k & 7) == 0
            && Macht::ReadSafe(k + Grimoire::OFF_UOBJECT_CLASS, cls) && Grimoire::IsUserspacePointer(cls))
            return true;
    }
    return !sawSlot;
}

static bool ReadTMapHeader(uintptr_t mapAddr, TMapHeader& out) {
    if (!Macht::ReadSafe(mapAddr + 0x00, out.arrayData))      return false;
    if (!Macht::ReadSafe(mapAddr + 0x08, out.arrayNum))       return false;
    if (!Macht::ReadSafe(mapAddr + 0x34, out.numFreeIndices)) return false;
    out.bitArrayBase = ResolveTMapBitArrayBase(mapAddr);
    // Sanity: ArrayNum bounded; some games hit 6-7 figures of total entries
    // when many UObjects use sparse delegates, but never beyond 1M.
    if (out.arrayNum < 0 || out.arrayNum > Grimoire::SANITY_MAX_CONTAINER_NUM) return false;
    return true;
}

std::vector<ReferenceMatch> FindReferencesToUObject(uintptr_t target,
                                                     int32_t maxResults,
                                                     ContainerScanStats* stats)
{
    std::vector<ReferenceMatch> matches;
    if (stats) *stats = {};
    if (!target || !s_arrayAddr) return matches;
    if (maxResults <= 0) maxResults = 32;

    int32_t count = GetCount();
    if (count <= 0) return matches;
    if (stats) stats->objectsTotal = count;

    LOG_INFO("FindReferencesToUObject: scanning %d objects for ref to 0x%llX",
             count, static_cast<unsigned long long>(target));

    // Reference search is more expensive than container scan (each UObject
    // checked has up to N pointer fields + array elements). Bump deadline
    // to 30s so first-pass cache prime can complete on huge games.
    constexpr int kDeadlineMs = 30000;
    auto t0 = std::chrono::steady_clock::now();

    // Parallel GObjects walk. GetClassRefMeta + Ubel caches are mutex-guarded,
    // so per-thread state is just the match buffer + diagnostic counters; the
    // ascending-tid merge reproduces serial ascending-index ordering. (The
    // sparse-delegate pass below the loop is a single global-TMap walk and stays
    // serial — it runs once, after the merge.)
    struct ThreadResult {
        std::vector<ReferenceMatch> matches;
        int32_t                     scanned       = 0;
        int32_t                     classesPrimed = 0;
    };

    auto scan = ParallelGObjectsScan<ThreadResult>(count,
        [&](ThreadResult& tr, int32_t beginIdx, int32_t endIdx,
            std::atomic<bool>& deadlineHit) {

        // maxResults is a per-thread local cap; the ascending-tid merge truncates
        // to maxResults (== serial "first N in ascending index order").
        auto pushMatch = [&](ReferenceMatch&& m) -> bool {
            tr.matches.push_back(std::move(m));
            return static_cast<int>(tr.matches.size()) >= maxResults;
        };

        for (int32_t i = beginIdx; i < endIdx && static_cast<int>(tr.matches.size()) < maxResults; ++i) {
        // Chunk-relative stride (see ScanForValue) so the deadline + sibling
        // deadlineHit check fires from this chunk's first iteration.
        if (((i - beginIdx) & 0x3FF) == 0) {
            if (deadlineHit.load(std::memory_order_relaxed)) return;
            // Serial path has no cancel-watcher thread — poll Tot here so the
            // scan still bails promptly; setting deadlineHit also stops siblings
            // on the parallel path.
            if (Tot::Requested()) { deadlineHit.store(true, std::memory_order_relaxed); return; }
            auto dt = std::chrono::duration_cast<std::chrono::milliseconds>(
                          std::chrono::steady_clock::now() - t0).count();
            if (dt > kDeadlineMs) {
                deadlineHit.store(true, std::memory_order_relaxed);
                return;
            }
        }
        tr.scanned++;

        uintptr_t obj = GetByIndex(i);
        if (!obj || obj == target) continue;  // Don't report self-reference

        uintptr_t cls = 0;
        if (!Macht::ReadSafe(obj + Grimoire::OFF_UOBJECT_CLASS, cls) || !cls) continue;

        const auto& meta = GetClassRefMeta(cls);
        if (meta.empty()) continue;
        ++tr.classesPrimed;

        bool hitMaxThisObj = false;

        // --- Direct ObjectProperty / ClassProperty / InterfaceProperty ---
        for (const auto& pfe : meta.directPointers) {
            uintptr_t ptr = 0;
            if (!IsHeld(pfe, obj)
                || !Macht::ReadSafe(obj + pfe.offset, ptr)) continue;
            if (ptr != target) continue;

            ReferenceMatch m;
            FillRefMatchOwner(m, obj, i, cls);
            m.fieldOffset  = pfe.offset;
            m.fieldName    = pfe.name;
            m.fieldType    = pfe.typeName;
            m.elementIndex = -1;

            LOG_INFO("FindReferencesToUObject: hit %s.%s (%s, owner=0x%llX, %s)",
                     m.ownerName.c_str(), m.fieldName.c_str(),
                     pfe.typeName.c_str(),
                     static_cast<unsigned long long>(obj),
                     m.ownerClassName.c_str());
            if (pushMatch(std::move(m))) { hitMaxThisObj = true; break; }
        }
        if (hitMaxThisObj) break;

        // --- Weak/Soft/Lazy single fields (FWeakObjectPtr at field+0) ---
        for (const auto& wpe : meta.weakLikePointers) {
            uintptr_t resolved = IsHeld(wpe, obj)
                ? ResolveWeakAt(obj + wpe.offset + wpe.payloadOffset) : 0;
            if (resolved != target) continue;

            ReferenceMatch m;
            FillRefMatchOwner(m, obj, i, cls);
            m.fieldOffset  = wpe.offset;
            m.fieldName    = wpe.name;
            m.fieldType    = wpe.typeName;
            m.elementIndex = -1;

            LOG_INFO("FindReferencesToUObject: hit %s.%s (%s, owner=0x%llX, %s)",
                     m.ownerName.c_str(), m.fieldName.c_str(),
                     wpe.typeName.c_str(),
                     static_cast<unsigned long long>(obj),
                     m.ownerClassName.c_str());
            if (pushMatch(std::move(m))) { hitMaxThisObj = true; break; }
        }
        if (hitMaxThisObj) break;

        // --- TArray<UObject*> / TArray<UClass*> (8-byte stride) ---
        for (const auto& oae : meta.objectArrays) {
            Macht::TArrayView arr;
            if (!IsHeld(oae, obj) || !Macht::ReadTArray(obj + oae.offset, arr)) continue;
            if (arr.Count <= 0 || !arr.Data) continue;

            // Bulk-read the TArray's data buffer once and scan in-memory.
            constexpr int32_t kElemBytes = 8;
            std::vector<uintptr_t> buf(arr.Count, 0);
            if (!Macht::ReadBytesSafe(arr.Data, buf.data(),
                                       arr.Count * kElemBytes))
                continue;

            for (int32_t e = 0; e < arr.Count; ++e) {
                if (buf[e] != target) continue;

                ReferenceMatch m;
                FillRefMatchOwner(m, obj, i, cls);
                m.fieldOffset  = oae.offset;
                m.fieldName    = oae.name;
                m.fieldType    = "ArrayProperty";
                m.innerType    = oae.innerType;
                m.elementIndex = e;

                LOG_INFO("FindReferencesToUObject: hit %s.%s[%d] (Array<%s>, owner=0x%llX, %s)",
                         m.ownerName.c_str(), m.fieldName.c_str(), e,
                         oae.innerType.c_str(),
                         static_cast<unsigned long long>(obj),
                         m.ownerClassName.c_str());
                if (pushMatch(std::move(m))) { hitMaxThisObj = true; break; }
            }
            if (hitMaxThisObj) break;
        }
        if (hitMaxThisObj) break;

        // --- TArray<FScriptInterface> (16-byte stride, ptr at elem+0) ---
        for (const auto& iae : meta.interfaceArrays) {
            Macht::TArrayView arr;
            if (!IsHeld(iae, obj) || !Macht::ReadTArray(obj + iae.offset, arr)) continue;
            if (arr.Count <= 0 || !arr.Data) continue;

            constexpr int32_t kElemBytes = 16;
            for (int32_t e = 0; e < arr.Count; ++e) {
                uintptr_t ptr = 0;
                if (!Macht::ReadSafe(arr.Data + static_cast<int64_t>(e) * kElemBytes, ptr))
                    continue;
                if (ptr != target) continue;

                ReferenceMatch m;
                FillRefMatchOwner(m, obj, i, cls);
                m.fieldOffset  = iae.offset;
                m.fieldName    = iae.name;
                m.fieldType    = "ArrayProperty";
                m.innerType    = "InterfaceProperty";
                m.elementIndex = e;

                LOG_INFO("FindReferencesToUObject: hit %s.%s[%d] (Array<InterfaceProperty>, owner=0x%llX, %s)",
                         m.ownerName.c_str(), m.fieldName.c_str(), e,
                         static_cast<unsigned long long>(obj),
                         m.ownerClassName.c_str());
                if (pushMatch(std::move(m))) { hitMaxThisObj = true; break; }
            }
            if (hitMaxThisObj) break;
        }
        if (hitMaxThisObj) break;

        // --- TArray<FWeak/Soft/Lazy ObjectPtr> (FWeakObjectPtr at elem+0) ---
        for (const auto& wae : meta.weakLikeArrays) {
            Macht::TArrayView arr;
            if (!IsHeld(wae, obj) || !Macht::ReadTArray(obj + wae.offset + wae.headerOffset, arr)) continue;
            if (arr.Count <= 0 || !arr.Data || wae.elemStride <= 0) continue;

            for (int32_t e = 0; e < arr.Count; ++e) {
                uintptr_t resolved = ResolveWeakAt(
                    arr.Data + static_cast<int64_t>(e) * wae.elemStride
                             + wae.elemWeakOffset);
                if (resolved != target) continue;

                ReferenceMatch m;
                FillRefMatchOwner(m, obj, i, cls);
                m.fieldOffset  = wae.offset;
                m.fieldName    = wae.name;
                m.fieldType    = "ArrayProperty";
                m.innerType    = wae.innerType;
                m.elementIndex = e;

                LOG_INFO("FindReferencesToUObject: hit %s.%s[%d] (Array<%s>, owner=0x%llX, %s)",
                         m.ownerName.c_str(), m.fieldName.c_str(), e,
                         wae.innerType.c_str(),
                         static_cast<unsigned long long>(obj),
                         m.ownerClassName.c_str());
                if (pushMatch(std::move(m))) { hitMaxThisObj = true; break; }
            }
            if (hitMaxThisObj) break;
        }
        if (hitMaxThisObj) break;

        // --- TMap with an object as key or value (allocated slots only) ---
        for (const auto& ome : meta.objectMaps) {
            Macht::TSparseArrayView sa;
            if (!IsHeld(ome, obj) || !Macht::ReadTSparseArray(obj + ome.offset, sa)) continue;
            if (sa.MaxIndex <= 0 || !sa.Data || ome.pairStride <= 0) continue;

            for (int32_t e = 0; e < sa.MaxIndex; ++e) {
                if (!Macht::IsSparseIndexAllocated(sa, e)) continue;
                uintptr_t pair = sa.Data + static_cast<int64_t>(e) * ome.pairStride;

                if (ome.key && ObjectIn(ome.key, pair) == target) {
                    ReferenceMatch m;
                    FillRefMatchOwner(m, obj, i, cls);
                    m.fieldOffset  = ome.offset;
                    m.fieldName    = ome.name + ".Key";
                    m.fieldType    = "MapProperty";
                    m.innerType    = ome.innerLabel;
                    m.elementIndex = e;
                    LOG_INFO("FindReferencesToUObject: hit %s.%s.Key[%d] (Map<%s>, owner=0x%llX, %s)",
                             m.ownerName.c_str(), ome.name.c_str(), e,
                             ome.innerLabel.c_str(),
                             static_cast<unsigned long long>(obj),
                             m.ownerClassName.c_str());
                    if (pushMatch(std::move(m))) { hitMaxThisObj = true; break; }
                }
                if (ome.value && ObjectIn(ome.value, pair) == target) {
                    ReferenceMatch m;
                    FillRefMatchOwner(m, obj, i, cls);
                    m.fieldOffset  = ome.offset;
                    m.fieldName    = ome.name + ".Value";
                    m.fieldType    = "MapProperty";
                    m.innerType    = ome.innerLabel;
                    m.elementIndex = e;
                    LOG_INFO("FindReferencesToUObject: hit %s.%s.Value[%d] (Map<%s>, owner=0x%llX, %s)",
                             m.ownerName.c_str(), ome.name.c_str(), e,
                             ome.innerLabel.c_str(),
                             static_cast<unsigned long long>(obj),
                             m.ownerClassName.c_str());
                    if (pushMatch(std::move(m))) { hitMaxThisObj = true; break; }
                }
            }
            if (hitMaxThisObj) break;
        }
        if (hitMaxThisObj) break;

        // --- TSet of objects (allocated slots only) ---
        for (const auto& ose : meta.objectSets) {
            Macht::TSparseArrayView sa;
            if (!IsHeld(ose, obj) || !Macht::ReadTSparseArray(obj + ose.offset, sa)) continue;
            if (sa.MaxIndex <= 0 || !sa.Data || ose.elemStride <= 0) continue;

            for (int32_t e = 0; e < sa.MaxIndex; ++e) {
                if (!Macht::IsSparseIndexAllocated(sa, e)) continue;
                uintptr_t elem = sa.Data + static_cast<int64_t>(e) * ose.elemStride;
                if (ObjectIn(ose.elem, elem) != target) continue;

                ReferenceMatch m;
                FillRefMatchOwner(m, obj, i, cls);
                m.fieldOffset  = ose.offset;
                m.fieldName    = ose.name;
                m.fieldType    = "SetProperty";
                m.innerType    = ose.elemTypeName;
                m.elementIndex = e;

                LOG_INFO("FindReferencesToUObject: hit %s.%s[%d] (Set<%s>, owner=0x%llX, %s)",
                         m.ownerName.c_str(), m.fieldName.c_str(), e,
                         ose.elemTypeName.c_str(),
                         static_cast<unsigned long long>(obj),
                         m.ownerClassName.c_str());
                if (pushMatch(std::move(m))) { hitMaxThisObj = true; break; }
            }
            if (hitMaxThisObj) break;
        }
        if (hitMaxThisObj) break;
    }
    });  // ParallelGObjectsScan

    // Fold per-thread stats; match vectors concat in ascending tid order.
    int32_t scanned = 0, classesPrimed = 0;
    for (auto& tr : scan.perThread) {
        scanned       += tr.scanned;
        classesPrimed += tr.classesPrimed;
    }
    const bool capped = MergedScanCapHit(scan.perThread, &ThreadResult::matches, maxResults);
    matches = ConcatTruncate(scan.perThread, &ThreadResult::matches, maxResults);

    // Carry the parallel phase's deadline state into the serial sparse pass as a
    // plain bool (the atomic lived inside ParallelGObjectsScan). The sparse pass
    // may set it if IT runs long; the epilogue reports the final value.
    // incomplete(), not deadlineHit: the epilogue REPORTS this, and a faulted chunk makes
    // the answer partial just as surely. The sparse pass below is gated on the same bool, so
    // a scan that is already partial, for either reason, does not go on to it.
    bool deadlineHit = scan.incomplete();
    // [P1-SPARSEDELEGATE-REFS] Sparse delegates the pass below found but could not read. Reported, because a sweep that
    // skipped any is not complete, and the UI must not blame the game for what we missed.
    int32_t sparseUnlocated = 0;
    // [R7-S2] Sparse delegates exist from UE 4.23; an unknown version is let through, the key probe below decides.
    const bool sparseEra = ::g_cachedUEVersion == 0 || ::g_cachedUEVersion >= 423;
    // [R7-A-01] The sparse pass reads the global storage as a sparse TMap; on a compact-set build it is a 16-byte
    // TCompactSet, so the pass does not run and the stats say so. A "none found" is then not a negative.
    // [R7-S2] Neither does it when the outer key is not a raw pointer (an FObjectKey-keyed build) -- same report.
    bool sparseSkipped = sparseEra && DynOff::bCompactSets.load(std::memory_order_relaxed);

    // Serial pushMatch for the single-pass sparse-delegate walk below (appends
    // to the already-merged `matches`).
    auto pushMatch = [&](ReferenceMatch&& m) -> bool {
        matches.push_back(std::move(m));
        return static_cast<int>(matches.size()) >= maxResults;
    };

    // ── MulticastSparseDelegateProperty pass (UE 5.0+) ────────────────
    // Field-level scan above can't see sparse delegates because their
    // bindings live in a CoreUObject-global TMap, not in the owning
    // UObject's memory. Walk that TMap once and check every binding's
    // FWeakObjectPtr against `target`. Skipped silently when AOB scan
    // failed or UE version is unsupported.
    if (static_cast<int>(matches.size()) < maxResults && !deadlineHit &&
        sparseEra && !sparseSkipped)   // [R7-S2] 4.23-4.27 have sparse delegates too, not only 5.x
    {
        uintptr_t storage = Genau::FindSparseDelegateStorage();
        if (storage) {
            TMapHeader outerHdr{};
            // [R7-S4] ReadTMapHeader fills the header BEFORE it can refuse it (an ArrayNum past the sanity cap, an
            // unreadable +0x34), so every branch below keys on its verdict, never on the fields alone. A refused
            // header is a storage we cannot read -- reported, like a refused key.
            const bool hdrRead = ReadTMapHeader(storage, outerHdr);
            if (!hdrRead) {
                sparseSkipped = true;
                LOG_WARN("FindReferencesToUObject: the sparse-delegate storage header at 0x%llX is unreadable or "
                         "implausible -- not read, so bindings held there are MISSING",
                         static_cast<unsigned long long>(storage));
            } else if (outerHdr.arrayData && outerHdr.arrayNum > 0
                       && !SparseOuterKeysLookLikePointers(outerHdr, 0x60)) {
                sparseSkipped = true;   // [R7-S2]
                LOG_WARN("FindReferencesToUObject: the sparse-delegate storage key does not look like a raw pointer "
                         "(UE=%u, possibly FObjectKey-keyed) -- not read, so bindings held there are MISSING",
                         ::g_cachedUEVersion);
            } else if (outerHdr.arrayData && outerHdr.arrayNum > 0)
            {
                constexpr int32_t kOuterStride = 0x60;
                constexpr int32_t kOuterValueOffset = 0x08;
                // TWO DIFFERENT QUESTIONS, each with its own variable.
                // TPair<FName, TSharedPtr> is 8-aligned by the TSharedPtr, so a 0xC
                // case-preserving FName is PADDED to 0x10 inside the pair -- the SLOT.
                int fnamePairSlot = DynOff::FNameSlotIn8Aligned();
                // + TSharedPtr(0x10) + HashNextId/HashIndex(8). DERIVED from the slot, never
                // branched on a magic FName size.
                int32_t innerStride = fnamePairSlot + 0x18;
                // FScriptDelegate is alignof 4 -- no padding -- so this wants sizeof(FName).
                int32_t scriptDelegateSize = 8 + (DynOff::SizeofFName());

                int32_t outerVisited = 0;
                bool sparseAbort = false;
                for (int32_t oi = 0; oi < outerHdr.arrayNum && !sparseAbort; ++oi) {
                    if (!TMapBitSet(outerHdr.bitArrayBase, oi)) continue;
                    if ((++outerVisited & 0xFF) == 0) {
                        auto dt = std::chrono::duration_cast<std::chrono::milliseconds>(
                                      std::chrono::steady_clock::now() - t0).count();
                        if (dt > kDeadlineMs) { deadlineHit = true; break; }
                    }

                    uintptr_t outerSlot = outerHdr.arrayData +
                        static_cast<uintptr_t>(oi) * kOuterStride;
                    uintptr_t ownerObj = 0;
                    // An entry that does not read is one whose bindings are missing, not one without any.
                    if (!Macht::ReadSafe(outerSlot, ownerObj)) { ++sparseUnlocated; continue; }
                    if (!ownerObj) continue;
                    if (ownerObj == target) continue;  // self-reference suppressed

                    uintptr_t innerMapAddr = outerSlot + kOuterValueOffset;
                    TMapHeader innerHdr{};
                    if (!ReadTMapHeader(innerMapAddr, innerHdr)) { ++sparseUnlocated; continue; }
                    if (!innerHdr.arrayData || innerHdr.arrayNum == 0) continue;

                    for (int32_t ii = 0; ii < innerHdr.arrayNum; ++ii) {
                        if (!TMapBitSet(innerHdr.bitArrayBase, ii)) continue;
                        uintptr_t innerSlot = innerHdr.arrayData +
                            static_cast<uintptr_t>(ii) * innerStride;

                        const std::string fieldFName = Ubel::ReadFNameAt(innerSlot, 0);

                        // TPair: FName at +0, TSharedPtr at +fnamePairSlot (the FName is
                        // PADDED up to the pair's 8-alignment -- the slot, not sizeof)
                        uintptr_t mcdAddr = 0;
                        if (!Macht::ReadSafe(innerSlot + fnamePairSlot, mcdAddr)) { ++sparseUnlocated; continue; }
                        if (!mcdAddr) continue;

                        // Same derivation as WalkSparseDelegateBindings -- the access-detector
                        // pad is a build property and there is no ElementSize on this path.
                        //
                        // The failure here is WORSE than a wrong count: `continue` makes the
                        // binding silently ABSENT from Find Refs, and an absence reads as
                        // "nothing points here". There is no per-entry channel to report on, so
                        // skip -- but COUNT it into the aggregate one: ContainerScanStats carries
                        // it to the UI, which then neither calls the sweep complete nor blames
                        // the game for the gap. [P1-SPARSEDELEGATE-REFS]
                        const InvocationListView inv = LocateInvocationList(mcdAddr);
                        if (!inv.found) {
                            ++sparseUnlocated;
                            LOG_WARN("FindReferences: no coherent sparse InvocationList at "
                                     "0x%llX — this delegate's bindings are MISSING from the "
                                     "results, not absent from the game",
                                     static_cast<unsigned long long>(mcdAddr));
                            continue;
                        }
                        const uintptr_t invData = inv.data;
                        const int32_t   invNum  = inv.num;

                        for (int32_t bi = 0; bi < invNum; ++bi) {
                            uintptr_t bindAddr = invData +
                                static_cast<uintptr_t>(bi) * scriptDelegateSize;
                            uintptr_t resolved = ResolveWeakAt(bindAddr);
                            if (resolved != target) continue;

                            // Match. Resolve owner metadata.
                            int32_t ownerIdx = -1;
                            Macht::ReadSafe(ownerObj + Grimoire::OFF_UOBJECT_INDEX,
                                            ownerIdx);
                            uintptr_t ownerCls = 0;
                            Macht::ReadSafe(ownerObj + Grimoire::OFF_UOBJECT_CLASS,
                                            ownerCls);

                            ReferenceMatch m;
                            FillRefMatchOwner(m, ownerObj, ownerIdx, ownerCls);
                            m.fieldOffset  = 0;  // unknown — bindings live outside owner
                            m.fieldName    = fieldFName;
                            m.fieldType    = "MulticastSparseDelegateProperty";
                            m.elementIndex = bi;

                            LOG_INFO("FindReferencesToUObject: hit %s.%s[%d] "
                                     "(MulticastSparseDelegateProperty, owner=0x%llX, %s)",
                                     m.ownerName.c_str(), m.fieldName.c_str(), bi,
                                     static_cast<unsigned long long>(ownerObj),
                                     m.ownerClassName.c_str());
                            if (pushMatch(std::move(m))) { sparseAbort = true; break; }
                        }
                        if (sparseAbort) break;
                    }
                }
            }
        } else {
            // [R7-X2] Never located: the AOB scan failed, or the validator refused what it found. The bindings held
            // there are unread, exactly as for a refused header -- reported, so "none found" is not taken as a negative.
            sparseSkipped = true;
            LOG_WARN("FindReferencesToUObject: the sparse-delegate storage was not located (UE=%u) -- not read, so "
                     "bindings held there are MISSING", ::g_cachedUEVersion);
        }
    }

    auto dt = std::chrono::duration_cast<std::chrono::milliseconds>(
                  std::chrono::steady_clock::now() - t0).count();
    if (stats) {
        stats->objectsScanned = scanned;
        stats->classesPrimed  = classesPrimed;
        stats->durationMs     = static_cast<int64_t>(dt);
        stats->deadlineHit    = deadlineHit;
        stats->sparseUnlocated = sparseUnlocated;
        stats->sparseSkipped   = sparseSkipped;
        // The sparse pass stops at the cap as well, and is not begun once the walk has filled it.
        stats->capHit          = capped || static_cast<int>(matches.size()) >= maxResults;
        stats->cap             = maxResults;
    }
    if (sparseSkipped && DynOff::bCompactSets.load(std::memory_order_relaxed))
        LOG_WARN("FindReferencesToUObject: this build uses compact sets -- the sparse-delegate storage was NOT read, "
                 "so bindings held there are MISSING from these results");
    if (sparseUnlocated > 0)
        LOG_WARN("FindReferencesToUObject: %d sparse delegate(s) had no readable InvocationList — "
                 "their bindings are MISSING from these results", sparseUnlocated);
    LOG_INFO("FindReferencesToUObject: found %d matches in %lld ms (scanned %d/%d, %d classes with refs, %d thread(s)%s)",
             static_cast<int>(matches.size()), static_cast<long long>(dt),
             scanned, count, classesPrimed, scan.nthreads, deadlineHit ? ", DEADLINE HIT" : "");
    return matches;
}

// ============================================================
// Forward Object-Graph Path Search ("Locate in GWorld")
//
// The inverse of FindReferencesToUObject. EnumerateOutgoingObjectPtrs reuses
// the per-class reference-metadata cache (GetClassRefMeta) — the same metadata
// the reverse search walks — but ENQUEUES each child object instead of
// comparing it against a target. The BFS itself lives in GraphPath.h (pure,
// unit-tested with a mock graph); this is the live adjacency adapter + the
// GWorld-agnostic entry point.
// ============================================================

// Enumerate every outgoing object-pointer edge of `obj`. For each child,
// invokes emit(child, fieldOffset, fieldName, fieldType, innerType, elementIndex,
//              elemStride, elemValueOffset, viaHandle)
// and returns immediately once emit returns true (target found / cap hit).
// elemStride/elemValueOffset describe a container element's geometry (stride in
// the Data buffer + the followed pointer's within-element offset) so a Map/Set
// element hop can be split into container+element CE derefs; 0 for direct edges.
// viaHandle marks every edge read through ResolveWeakAt: the slot holds a handle,
// not the child's address, so no forward pointer chain passes through it.
// Mirrors FindReferencesToUObject's per-object read patterns.
template <typename EmitFn>
static void EnumerateOutgoingObjectPtrs(uintptr_t obj, EmitFn&& emit, bool deep = false) {
    uintptr_t cls = 0;
    if (!Macht::ReadSafe(obj + Grimoire::OFF_UOBJECT_CLASS, cls) || !cls) return;
    const auto& meta = GetClassRefMeta(cls);
    // NOTE: don't early-return on meta.empty() when deep — a class with no direct
    // pointer fields can still own a TArray<FStruct> whose elements hold pointers
    // (the deep pass below walks GetClassContainers, a separate cache).
    if (meta.empty() && !deep) return;

    static const std::string kEmpty;
    static const std::string kArrayProp  = "ArrayProperty";
    static const std::string kMapProp    = "MapProperty";
    static const std::string kSetProp    = "SetProperty";
    static const std::string kIfaceProp  = "InterfaceProperty";
    static const std::string kStructProp = "StructProperty";

    // --- Direct ObjectProperty / ClassProperty / InterfaceProperty ---
    for (const auto& pfe : meta.directPointers) {
        uintptr_t ptr = 0;
        if (!IsHeld(pfe, obj)
            || !Macht::ReadSafe(obj + pfe.offset, ptr) || !ptr) continue;
        if (emit(ptr, pfe.offset, pfe.name, pfe.typeName, kEmpty, -1, 0, 0, false)) return;
    }
    // --- Weak/Soft/Lazy single fields (FWeakObjectPtr at field+0) ---
    for (const auto& wpe : meta.weakLikePointers) {
        uintptr_t r = IsHeld(wpe, obj)
            ? ResolveWeakAt(obj + wpe.offset + wpe.payloadOffset) : 0;
        if (!r) continue;
        if (emit(r, wpe.offset, wpe.name, wpe.typeName, kEmpty, -1, 0, 0, true)) return;
    }
    // --- TArray<UObject*> / TArray<UClass*> (8-byte stride) ---
    for (const auto& oae : meta.objectArrays) {
        Macht::TArrayView arr;
        if (!IsHeld(oae, obj) || !Macht::ReadTArray(obj + oae.offset, arr) || arr.Count <= 0 || !arr.Data) continue;
        std::vector<uintptr_t> buf(static_cast<size_t>(arr.Count), 0);
        if (!Macht::ReadBytesSafe(arr.Data, buf.data(), static_cast<size_t>(arr.Count) * 8)) continue;
        for (int32_t e = 0; e < arr.Count; ++e) {
            if (!buf[e]) continue;
            // Object/class arrays use the implicit 8-byte pointer stride — the UI
            // hardcodes it, so stride/valueOffset are not carried (0,0).
            if (emit(buf[e], oae.offset, oae.name, kArrayProp, oae.innerType, e, 0, 0, false)) return;
        }
    }
    // --- TArray<FScriptInterface> (16-byte stride, ptr at elem+0) ---
    for (const auto& iae : meta.interfaceArrays) {
        Macht::TArrayView arr;
        if (!IsHeld(iae, obj) || !Macht::ReadTArray(obj + iae.offset, arr) || arr.Count <= 0 || !arr.Data) continue;
        for (int32_t e = 0; e < arr.Count; ++e) {
            uintptr_t ptr = 0;
            if (!Macht::ReadSafe(arr.Data + static_cast<int64_t>(e) * 16, ptr) || !ptr) continue;
            // FScriptInterface is a 16-byte slot with the object pointer at elem+0,
            // so the hop IS splittable: stride 16, value offset 0.
            if (emit(ptr, iae.offset, iae.name, kArrayProp, kIfaceProp, e, 16, 0, false)) return;
        }
    }
    // --- TArray<FWeak/Soft/Lazy ObjectPtr> (FWeakObjectPtr at elem+0) ---
    for (const auto& wae : meta.weakLikeArrays) {
        Macht::TArrayView arr;
        if (!IsHeld(wae, obj) || !Macht::ReadTArray(obj + wae.offset + wae.headerOffset, arr) || arr.Count <= 0 || !arr.Data || wae.elemStride <= 0) continue;
        for (int32_t e = 0; e < arr.Count; ++e) {
            uintptr_t r = ResolveWeakAt(arr.Data + static_cast<int64_t>(e) * wae.elemStride
                                        + wae.elemWeakOffset);
            if (!r) continue;
            if (emit(r, wae.offset, wae.name, kArrayProp, wae.innerType, e, 0, 0, true)) return;
        }
    }
    // --- TMap with an object as key or value (allocated slots only) ---
    for (const auto& ome : meta.objectMaps) {
        Macht::TSparseArrayView sa;
        if (!IsHeld(ome, obj) || !Macht::ReadTSparseArray(obj + ome.offset, sa) || sa.MaxIndex <= 0 || !sa.Data || ome.pairStride <= 0) continue;
        for (int32_t e = 0; e < sa.MaxIndex; ++e) {
            if (!Macht::IsSparseIndexAllocated(sa, e)) continue;
            uintptr_t pair = sa.Data + static_cast<int64_t>(e) * ome.pairStride;
            if (const uintptr_t kp = ObjectIn(ome.key, pair))
                if (emit(kp, ome.offset, ome.name + ".Key", kMapProp, ome.innerLabel, e, ome.pairStride, ome.key.within, ome.key.IsHandle())) return;
            if (const uintptr_t vp = ObjectIn(ome.value, pair))
                if (emit(vp, ome.offset, ome.name + ".Value", kMapProp, ome.innerLabel, e, ome.pairStride, ome.value.within, ome.value.IsHandle())) return;
        }
    }
    // --- TSet of objects (allocated slots only) ---
    for (const auto& ose : meta.objectSets) {
        Macht::TSparseArrayView sa;
        if (!IsHeld(ose, obj) || !Macht::ReadTSparseArray(obj + ose.offset, sa) || sa.MaxIndex <= 0 || !sa.Data || ose.elemStride <= 0) continue;
        for (int32_t e = 0; e < sa.MaxIndex; ++e) {
            if (!Macht::IsSparseIndexAllocated(sa, e)) continue;
            const uintptr_t ptr = ObjectIn(ose.elem, sa.Data + static_cast<int64_t>(e) * ose.elemStride);
            if (!ptr) continue;
            if (emit(ptr, ose.offset, ose.name, kSetProp, ose.elemTypeName, e, ose.elemStride, 0, ose.elem.IsHandle())) return;
        }
    }

    if (!deep) return;

    // --- Deep (opt-in): object pointers inside ONE struct-element container
    //     level — TArray<FStruct> / TSet<FStruct> / TMap<*,FStruct> whose element
    //     (or map value/key) struct holds a UObject* (direct or weak/soft/lazy,
    //     incl. nested in an inline sub-struct — GetClassRefMeta flattens that to
    //     a fixed element-relative offset). The graph analogue of Value Search
    //     "Deep". Each pointer is one CE-splittable hop: deref the container Data
    //     (at field+0), then deref the element pointer at
    //     index*stride + within-element-offset (carried as elemStride /
    //     elemValueOffset, exactly like a Map value). Object containers nested
    //     INSIDE the element struct (two container levels) are deliberately NOT
    //     followed — they aren't a single splittable hop. Bounded by a per-
    //     container element cap; the BFS deadline / visited cap bound the rest. ---
    constexpr int32_t kDeepElemCap = 256;
    for (const auto& cfe : GetClassContainers(cls)) {
        if (cfe.stride <= 0 || !AllFlagsSet(cfe.setFlags, obj + cfe.offset)) continue;

        // The struct sides we can descend into for pointers, with the byte offset
        // of that side within the element/pair (0 for array/set element & map key;
        // valueOffset for the map value). `suffix` keeps the Map ".Key"/".Value"
        // naming convention the top-level emits use (and that PathStepToBreadcrumbs'
        // StripContainerKeyValueSuffix / kvHint split relies on) — the inner
        // pointer field name is NOT appended, so the container crumb names the real
        // field and back-nav re-hydration matches a live parent walk.
        struct Side { uintptr_t structAddr; int32_t within; const char* suffix; };
        Side sides[2]; int nSides = 0;
        if (cfe.kind == ContainerKind::Map) {
            if (cfe.valueStruct) sides[nSides++] = { cfe.valueStruct, cfe.valueOffset, ".Value" };
            if (cfe.keyStruct)   sides[nSides++] = { cfe.keyStruct,   0,               ".Key"   };
        } else if (cfe.elemStruct) {
            sides[nSides++] = { cfe.elemStruct, 0, "" };
        }
        if (nSides == 0) continue;

        uintptr_t bufData = 0; int32_t maxIdx = 0;
        const bool isSparse = (cfe.kind != ContainerKind::Array);
        Macht::TSparseArrayView sa{};
        if (cfe.kind == ContainerKind::Array) {
            Macht::TArrayView arr;
            if (!Macht::ReadTArray(obj + cfe.offset, arr) || arr.Count <= 0 || !arr.Data) continue;
            bufData = arr.Data; maxIdx = arr.Count;
        } else {
            if (!Macht::ReadTSparseArray(obj + cfe.offset, sa) || sa.MaxIndex <= 0 || !sa.Data) continue;
            bufData = sa.Data; maxIdx = sa.MaxIndex;
        }
        const int32_t probe = maxIdx < kDeepElemCap ? maxIdx : kDeepElemCap;
        const std::string& fieldType = (cfe.kind == ContainerKind::Array) ? kArrayProp
                                     : (cfe.kind == ContainerKind::Set)   ? kSetProp : kMapProp;

        for (int32_t e = 0; e < probe; ++e) {
            if (isSparse && !Macht::IsSparseIndexAllocated(sa, e)) continue;
            uintptr_t slotBase = bufData + static_cast<int64_t>(e) * cfe.stride;
            for (int s = 0; s < nSides; ++s) {
                uintptr_t structBase = slotBase + sides[s].within;
                const auto& emeta = GetClassRefMeta(sides[s].structAddr);
                // Direct Object/Class/Interface pointers in the element struct.
                for (const auto& pfe : emeta.directPointers) {
                    uintptr_t ptr = 0;
                    if (!IsHeld(pfe, structBase)
                        || !Macht::ReadSafe(structBase + pfe.offset, ptr) || !ptr) continue;
                    if (emit(ptr, cfe.offset, cfe.name + sides[s].suffix,
                             fieldType, kStructProp, e, cfe.stride, sides[s].within + pfe.offset, false))
                        return;
                }
                // Weak/soft/lazy single pointers in the element struct.
                for (const auto& wpe : emeta.weakLikePointers) {
                    uintptr_t r = IsHeld(wpe, structBase)
                        ? ResolveWeakAt(structBase + wpe.offset + wpe.payloadOffset) : 0;
                    if (!r) continue;
                    if (emit(r, cfe.offset, cfe.name + sides[s].suffix,
                             fieldType, kStructProp, e, cfe.stride, sides[s].within + wpe.offset, true))
                        return;
                }
            }
        }
    }
}

// Public façade over the file-static EnumerateOutgoingObjectPtrs template — see
// Aura.h. Lets Edel (current-target detection) score outgoing edges without
// duplicating the container / weak-ptr traversal.
void CollectOutgoingObjectPtrs(uintptr_t obj, std::vector<OutgoingPtr>& out,
                               int32_t maxEdges) {
    if (!obj) return;
    if (maxEdges <= 0) maxEdges = 1024;
    EnumerateOutgoingObjectPtrs(obj,
        [&](uintptr_t child, int32_t ptrOff, const std::string& ptrName,
            const std::string& ptrType, const std::string& innerType,
            int32_t elemIdx, int32_t elemStride, int32_t elemValueOffset, bool viaHandle) -> bool {
            OutgoingPtr e;
            e.target          = child;
            e.fieldOffset     = ptrOff;
            e.fieldName       = ptrName;
            e.fieldType       = ptrType;
            e.innerType       = innerType;
            e.elementIndex    = elemIdx;
            e.elemStride      = elemStride;
            e.elemValueOffset = elemValueOffset;
            e.viaHandle       = viaHandle;
            out.push_back(std::move(e));
            return out.size() >= static_cast<size_t>(maxEdges);  // stop at the cap
        });
}

// Locate-in-GWorld recovery for a streaming / World-Partition actor whose ULevel
// is NOT forward-reachable from the root UWorld (so the plain BFS returns
// not_reachable). Key insight: an AActor's Outer IS its ULevel, and
// ULevel::OwningWorld points back at the world — so we reach the owning level by
// that BACK-reference (no forward pointer needed), confirm the actor is in
// ULevel::Actors, and emit:
//   world →(world-level back-ref)→ ULevel → Actors[k] → actor [→ … → target]
// The world→level hop is synthetic (fieldType "WorldLevel") because, by
// construction, if the level were forward-reachable the actor would have been too
// — so the plain BFS would already have found it. The level → Actors → actor hop is
// synthetic too: ULevel::Actors carries no UPROPERTY, so it is no reflected chain.
// Returns found=true / status "ok_via_level" on success, or a
// default {found=false} GraphPathResult to signal "no recovery available".
// maxDepth is intentionally not a parameter: this recovery uses its own fixed bounds
// (the Outer climb is capped at 8 hops; the actor→target tail BFS at a deliberate 6),
// independent of the caller's BFS depth.
template <typename AbortFn>
static GraphPathResult RecoverViaWorldLevel(uintptr_t rootWorld, uintptr_t target,
                                            AbortFn&& abortFn, bool deep = false) {
    GraphPathResult res;  // found=false by default

    // The root must be a UWorld for the OwningWorld back-reference to mean anything.
    uintptr_t rootCls = Ubel::GetClass(rootWorld);
    if (!rootCls || Ubel::GetName(rootCls) != "World") return res;

    // Climb the Outer chain from `target` to the first object whose Outer is a
    // ULevel — that object is the owning ACTOR (target itself when target is an
    // actor; the owning actor when target is a component / AttributeSet). Bounded.
    uintptr_t actor = target, level = 0;
    for (int hop = 0; hop < 8 && actor; ++hop) {
        uintptr_t outer = Ubel::GetOuter(actor);
        if (!outer) break;
        uintptr_t outerCls = Ubel::GetClass(outer);
        if (outerCls && Ubel::GetName(outerCls) == "Level") { level = outer; break; }
        actor = outer;
    }
    if (!level || !actor) return res;

    // Confirm the level belongs to THIS world (guards multi-world / PIE). If the
    // OwningWorld field can't be resolved, proceed best-effort (don't reject).
    uintptr_t levelCls = Ubel::GetClass(level);
    if (!levelCls) return res;
    int32_t owOff = Ubel::FindFieldOffset(levelCls, "OwningWorld", "OwningWorld",
                                          nullptr, "ObjectProperty");
    if (owOff >= 0) {
        uintptr_t ow = 0;
        if (Macht::ReadSafe(level + owOff, ow) && ow && ow != rootWorld) return res;
    }

    // NO ULevel::Actors lookup.
    //
    // `ULevel::Actors` is declared `TArray<TObjectPtr<AActor>> Actors;` with NO
    // UPROPERTY, so FindFieldOffset cannot see it: it returns < 0, and the fuzzy
    // name fallback can bind "Actors" to DestroyedReplicatedStaticActors, which IS
    // reflected -- the wrong array.
    //
    // The membership is already guaranteed by construction: the Outer climb above
    // exits ONLY with `level = GetOuter(actor)`, i.e. this actor's own level.
    // Re-deriving that from a reflected array would add a hard failure mode and no
    // information.
    //
    // No element index either. There is no reflected array to index INTO, so -1 is
    // the honest answer, and it is the shape the UI already renders for the
    // synthetic hop directly above.

    // --- Build the chain. ---
    std::vector<GraphPathStep> steps;
    // (1) world → level: synthetic back-reference hop (no static pointer).
    {
        GraphPathStep s;
        s.fromObj = rootWorld; s.toObj = level;
        s.fieldOffset = -1; s.fieldName = "Levels"; s.fieldType = "WorldLevel";
        s.elementIndex = -1;
        steps.push_back(std::move(s));
    }
    // (2) level → actor: the Outer back-reference, synthetic for the same reason
    //     the world→level hop above is. ULevel::Actors carries no UPROPERTY, so
    //     there is no reflected offset to publish and no index to publish either
    //     — -1/-1 is what the UI already renders for a synthetic hop.
    {
        GraphPathStep s;
        s.fromObj = level; s.toObj = actor;
        s.fieldOffset = -1; s.fieldName = "Actors"; s.fieldType = "LevelActor";
        s.elementIndex = -1;
        steps.push_back(std::move(s));
    }
    // (3) actor → … → target: the short forward chain to the owned sub-object
    //     (empty when target IS the actor). The actor is now "reachable", and an
    //     owned component / AttributeSet is a few forward hops away (Related proves
    //     the chain exists). Bounded; if it isn't forward-linked, we still return
    //     the chain to the actor (landing on the owner is useful).
    //     A CE export re-roots at the actor (the level hops have no offset), so the tail is the chain the user
    //     gets: raw where one exists.
    std::string tailRawPass;
    int32_t     tailSkipped = 0;
    if (actor != target) {
        auto neighborFn = [&](uintptr_t node, auto&& emit) {
            EnumerateOutgoingObjectPtrs(node, std::forward<decltype(emit)>(emit), deep);
        };
        GraphPathResult tail = BfsPreferRawObjectPath(actor, target, /*maxDepth*/ 6,
                                                      /*maxVisited*/ 500000, neighborFn, abortFn);
        if (tail.found) {
            for (auto& s : tail.steps) steps.push_back(std::move(s));
            tailRawPass = tail.rawPass;
            tailSkipped = tail.skippedHandleHops;
        }
    }

    res.steps        = std::move(steps);
    res.found        = true;
    res.status       = "ok_via_level";
    res.rawPass           = tailRawPass;
    res.skippedHandleHops = tailSkipped;
    res.depthReached = static_cast<int32_t>(res.steps.size());
    return res;
}

// ============================================================
// Subsystem collections [LW-SUBSYSTEM-COLLECTION]
//
// FSubsystemCollection's TMap<UClass*, USubsystem*> has no UPROPERTY, so the owner's class says nothing about where it
// is. Its shape says enough: see SubsystemMapSlotsMatch. The scan never needs the FSubsystemCollection's own vtable or
// its other members, so it finds the map wherever an engine version put it inside the collection.
// ============================================================

namespace {

// TSparseArray's header, the bytes Macht::ReadTSparseArray reads, for the in-buffer prefilter: the element TArray's
// Data, Num and Max, then the allocation TBitArray's NumBits. The array ends at FirstFreeIndex / NumFreeIndices.
constexpr int32_t kSparseDataAt     = 0x00;
constexpr int32_t kSparseNumAt      = 0x08;
constexpr int32_t kSparseMaxAt      = 0x0C;
constexpr int32_t kSparseNumBitsAt  = 0x28;
constexpr int32_t kSparseArrayBytes = 0x38;
constexpr int32_t kPtrBytes = static_cast<int32_t>(sizeof(uintptr_t));

// TPair<UClass*, USubsystem*> in its TSetElement: two pointers, the value pointer-aligned after the key.
int32_t SubsystemValueOffset() { return Macht::ComputeMapValueOffset(kPtrBytes, kPtrBytes, kPtrBytes); }
int32_t SubsystemPairStride() {
    return Macht::ComputeSetElementStride(SubsystemValueOffset() + kPtrBytes, kPtrBytes);
}

// The map's offset per owner class family. A hit is checked against the slots again on every use, so an entry that
// went stale costs one failed check and a rescan; a refusal is never remembered, because an owner walked before its
// collection initialised holds an empty map that a later walk would find.
std::mutex s_subsystemMapMutex;
std::unordered_map<uintptr_t, int32_t> s_subsystemMapOffset;

template <typename T>
T ReadAt(const std::vector<uint8_t>& buf, size_t at) {
    T v{};
    std::memcpy(&v, buf.data() + at, sizeof v);
    return v;
}

// SubsystemMapSlotsMatch with the live reads, and the class verdicts kept for one search.
bool SlotsAreSubsystemMap(const std::vector<SubsystemSlot>& slots, uintptr_t owner, const std::vector<uintptr_t>& known,
                          std::unordered_map<uintptr_t, bool>& subsystemClassMemo) {
    return SubsystemMapSlotsMatch(
        slots, owner, known,
        [](uintptr_t obj) { return Ubel::GetClass(obj); },
        [](uintptr_t obj) { return Ubel::GetOuter(obj); },
        [&](uintptr_t cls) {
            const auto it = subsystemClassMemo.find(cls);
            if (it != subsystemClassMemo.end()) return it->second;
            const bool is = ClassDerivesFromAny(cls, { Grimoire::SUBSYSTEM_BASE_CLASS });
            subsystemClassMemo.emplace(cls, is);
            return is;
        });
}

// `slotsOut` takes the slots that passed, so a caller emits exactly what was checked rather than a second read.
bool SubsystemMapAt(uintptr_t owner, int32_t off, const std::vector<uintptr_t>& known,
                    std::unordered_map<uintptr_t, bool>& subsystemClassMemo, std::vector<SubsystemSlot>& slotsOut) {
    Macht::TSparseArrayView sa;
    std::vector<SubsystemSlot> slots;
    if (!ReadSubsystemMapSlots(owner, off, sa, slots) || !SlotsAreSubsystemMap(slots, owner, known, subsystemClassMemo))
        return false;
    slotsOut = std::move(slots);
    return true;
}

// Every 8-aligned offset in the owner class's unreflected bytes whose bytes read as a subsystem map; stops at the
// second, which already refuses. `quiet` logs a refusal at debug level: a Live Walker walk repeats on every refresh,
// and an owner with no map would log the same line each time.
int32_t ScanForSubsystemMap(uintptr_t owner, uintptr_t cls, const std::vector<uintptr_t>& known, bool quiet,
                            std::unordered_map<uintptr_t, bool>& subsystemClassMemo,
                            std::vector<SubsystemSlot>& slotsOut) {
    using LogFn = void (*)(const char*, const char*, ...);
    const LogFn note = quiet ? &Sein::Debug : &Sein::Info;
    const LogFn warn = quiet ? &Sein::Debug : &Sein::Warn;
    const ClassInfo& ci = Ubel::WalkClassEx(cls);
    if (ci.Address != cls) return -1;   // the class did not walk: there are no holes to name
    const int32_t start = DynOff::UOBJECT_OUTER + kPtrBytes;
    const int32_t end = ci.PropertiesSize;
    if (end - start < kSparseArrayBytes) return -1;
    if (end > Grimoire::SUBSYSTEM_OWNER_SCAN_MAX_BYTES) {
        note(LOG_CAT, "SubsystemMap: owner 0x%llX (%s) is 0x%X bytes, past the scan's 0x%X -- not scanned",
             static_cast<unsigned long long>(owner), ci.Name.c_str(), static_cast<unsigned>(end),
             static_cast<unsigned>(Grimoire::SUBSYSTEM_OWNER_SCAN_MAX_BYTES));
        return -1;
    }
    std::vector<uint8_t> bytes(static_cast<size_t>(end));
    if (!Macht::ReadBytesSafe(owner, bytes.data(), bytes.size())) return -1;

    std::vector<int32_t> hits;
    for (const Ubel::Interval& hole : Ubel::ComputeClassHoles(ci, start, end)) {
        for (int32_t off = (hole.start + kPtrBytes - 1) & ~(kPtrBytes - 1);
             off + kSparseArrayBytes <= hole.end && hits.size() < 2; off += kPtrBytes) {
            const auto at = static_cast<size_t>(off);
            const uintptr_t data = ReadAt<uintptr_t>(bytes, at + kSparseDataAt);
            const int32_t num = ReadAt<int32_t>(bytes, at + kSparseNumAt);
            const int32_t capacity = ReadAt<int32_t>(bytes, at + kSparseMaxAt);
            const int32_t numBits = ReadAt<int32_t>(bytes, at + kSparseNumBitsAt);
            if (!Grimoire::IsUserspacePointer(data) || num <= 0 || num > Grimoire::SUBSYSTEM_MAP_MAX_SLOTS ||
                capacity < num || numBits < num)
                continue;
            std::vector<SubsystemSlot> slots;
            if (SubsystemMapAt(owner, off, known, subsystemClassMemo, slots)) {
                if (hits.empty()) slotsOut = std::move(slots);
                hits.push_back(off);
            }
        }
        if (hits.size() >= 2) break;
    }
    if (hits.size() == 1) return hits[0];
    slotsOut.clear();
    if (hits.empty())
        note(LOG_CAT, "SubsystemMap: owner 0x%llX (%s): no subsystem map in its unreflected bytes",
             static_cast<unsigned long long>(owner), ci.Name.c_str());
    else
        warn(LOG_CAT, "SubsystemMap: owner 0x%llX (%s): subsystem maps at +0x%X and +0x%X -- refused, no edge",
             static_cast<unsigned long long>(owner), ci.Name.c_str(), static_cast<unsigned>(hits[0]),
             static_cast<unsigned>(hits[1]));
    return -1;
}

// The offset remembered for `cls`'s family, when the slots at it in `owner` still pass; -1 otherwise, and a remembered
// offset whose slots fail is forgotten.
int32_t RememberedSubsystemMap(uintptr_t owner, uintptr_t cls, const std::vector<uintptr_t>& known,
                               std::unordered_map<uintptr_t, bool>& subsystemClassMemo,
                               std::vector<SubsystemSlot>& slotsOut) {
    const uintptr_t key = DynOff::FamilyCacheKey(cls);
    int32_t cached = -1;
    {
        std::lock_guard<std::mutex> lk(s_subsystemMapMutex);
        const auto it = s_subsystemMapOffset.find(key);
        if (it != s_subsystemMapOffset.end()) cached = it->second;
    }
    if (cached < 0) return -1;
    if (SubsystemMapAt(owner, cached, known, subsystemClassMemo, slotsOut)) return cached;
    std::lock_guard<std::mutex> lk(s_subsystemMapMutex);
    const auto it = s_subsystemMapOffset.find(key);
    if (it != s_subsystemMapOffset.end() && it->second == cached) s_subsystemMapOffset.erase(it);
    return -1;
}

int32_t ScanAndRememberSubsystemMap(uintptr_t owner, uintptr_t cls, const std::vector<uintptr_t>& known, bool quiet,
                                    std::unordered_map<uintptr_t, bool>& subsystemClassMemo,
                                    std::vector<SubsystemSlot>& slotsOut) {
    const int32_t found = ScanForSubsystemMap(owner, cls, known, quiet, subsystemClassMemo, slotsOut);
    if (found >= 0) {
        std::lock_guard<std::mutex> lk(s_subsystemMapMutex);
        s_subsystemMapOffset[DynOff::FamilyCacheKey(cls)] = found;
    }
    return found;
}

// FindSubsystemMapOffset, with the slots that passed at the answer.
int32_t LocateSubsystemMap(uintptr_t owner, const std::vector<uintptr_t>& known, std::vector<SubsystemSlot>& slotsOut) {
    slotsOut.clear();
    if (!owner) return -1;
    const uintptr_t cls = Ubel::GetClass(owner);
    if (!cls) return -1;
    std::unordered_map<uintptr_t, bool> subsystemClassMemo;
    const int32_t remembered = RememberedSubsystemMap(owner, cls, known, subsystemClassMemo, slotsOut);
    if (remembered >= 0) return remembered;
    return ScanAndRememberSubsystemMap(owner, cls, known, /*quiet*/ false, subsystemClassMemo, slotsOut);
}

}  // namespace

bool ReadSubsystemMapSlots(uintptr_t owner, int32_t off, Macht::TSparseArrayView& sa,
                           std::vector<SubsystemSlot>& out) {
    out.clear();
    sa = {};
    if (!owner || off < 0) return false;
    if (!Macht::ReadTSparseArray(owner + static_cast<uintptr_t>(off), sa) || !sa.Data || sa.MaxIndex <= 0 ||
        sa.MaxIndex > Grimoire::SUBSYSTEM_MAP_MAX_SLOTS)
        return false;
    const int32_t stride = SubsystemPairStride();
    const int32_t valueAt = SubsystemValueOffset();
    std::vector<uint8_t> elems(static_cast<size_t>(sa.MaxIndex) * static_cast<size_t>(stride));
    if (!Macht::ReadBytesSafe(sa.Data, elems.data(), elems.size())) return false;
    for (int32_t i = 0; i < sa.MaxIndex; ++i) {
        if (!Macht::IsSparseIndexAllocated(sa, i)) continue;
        const size_t pair = static_cast<size_t>(i) * static_cast<size_t>(stride);
        out.push_back(SubsystemSlot{ i, ReadAt<uintptr_t>(elems, pair),
                                     ReadAt<uintptr_t>(elems, pair + static_cast<size_t>(valueAt)) });
    }
    return true;
}

int32_t FindSubsystemMapOffset(uintptr_t owner, const std::vector<uintptr_t>& known) {
    std::vector<SubsystemSlot> slots;
    return LocateSubsystemMap(owner, known, slots);
}

int32_t SubsystemMapOffsetFor(uintptr_t instance, uintptr_t cls) {
    if (!instance || !cls) return -1;
    std::unordered_map<uintptr_t, bool> subsystemClassMemo;
    std::vector<SubsystemSlot> slots;
    const int32_t remembered = RememberedSubsystemMap(instance, cls, /*known*/ {}, subsystemClassMemo, slots);
    if (remembered >= 0) return remembered;
    static const std::unordered_set<std::string> kOwnerBases(std::begin(Grimoire::SUBSYSTEM_OWNER_BASES),
                                                             std::end(Grimoire::SUBSYSTEM_OWNER_BASES));
    if (!ClassDerivesFromAny(cls, kOwnerBases)) return -1;
    return ScanAndRememberSubsystemMap(instance, cls, /*known*/ {}, /*quiet*/ true, subsystemClassMemo, slots);
}

int32_t SubsystemMapPairStride() { return SubsystemPairStride(); }
int32_t SubsystemMapValueOffset() { return SubsystemValueOffset(); }

// The owner's subsystems as Locate edges, ahead of its reflected ones: the BFS keeps the first edge that reaches a
// node, and this edge is a raw pointer chain, where a reflected weak field to the same subsystem is a handle. Each
// edge has the shape of a reflected TMap value step, so the path JSON and its readers need nothing new. The slots
// emitted are the ones the shape check just passed, every one a subsystem keyed by its class and outered to `owner`.
// True when `emit` asked to stop.
template <typename EmitFn>
static bool EmitSubsystemMapEdges(uintptr_t owner, const std::vector<uintptr_t>& known, EmitFn&& emit) {
    std::vector<SubsystemSlot> slots;
    const int32_t off = LocateSubsystemMap(owner, known, slots);
    if (off < 0) return false;
    static const std::string kField = std::string(Grimoire::SUBSYSTEM_MAP_FIELD) + ".Value";
    static const std::string kMapProp = "MapProperty";
    static const std::string kInner = "ClassProperty → ObjectProperty";
    const int32_t stride = SubsystemPairStride();
    const int32_t valueAt = SubsystemValueOffset();
    for (const SubsystemSlot& s : slots) {
        if (emit(s.value, off, kField, kMapProp, kInner, s.index, stride, valueAt, false)) return true;
    }
    return false;
}

GraphPathResult FindObjectGraphPath(uintptr_t rootObj, uintptr_t targetObj,
                                    int32_t maxDepth, int32_t deadlineMs, bool deep) {
    GraphPathResult res;
    if (!rootObj || !targetObj || !s_arrayAddr) { res.status = "invalid"; return res; }
    if (maxDepth <= 0)  maxDepth = 5;
    if (maxDepth > 32)  maxDepth = 32;     // hard cap — the reachable set grows fast
    if (deadlineMs <= 0) deadlineMs = 20000;

    constexpr int32_t kMaxVisited = 3000000;  // runaway guard (~48MB of map entries)
    auto t0 = std::chrono::steady_clock::now();

    LOG_INFO("FindObjectGraphPath: root=0x%llX target=0x%llX maxDepth=%d deep=%d",
             static_cast<unsigned long long>(rootObj),
             static_cast<unsigned long long>(targetObj), maxDepth, deep ? 1 : 0);

    auto abortFn = [&]() -> bool {
        if (Tot::Requested()) return true;
        auto dt = std::chrono::duration_cast<std::chrono::milliseconds>(
                      std::chrono::steady_clock::now() - t0).count();
        return dt > deadlineMs;
    };

    // [LW-SUBSYSTEM-COLLECTION] Every object that owns a subsystem, with all the subsystems outered to it: a candidate
    // map must hold one of them. All, not the first: a subsystem removed from its collection but not yet collected
    // keeps its Outer, and a reused low GObjects index can put it ahead of the live ones. Taken from the subsystems'
    // Outers, so any owner counts -- a game's own object that embeds a collection as much as the engine's World or
    // GameInstance. A pass cut short indexes what it saw.
    std::unordered_map<uintptr_t, std::vector<uintptr_t>> subsystemOwners;
    {
        const SearchResultSet subs =
            FindInstancesDerivedFrom(Grimoire::SUBSYSTEM_BASE_CLASS, Grimoire::SUBSYSTEM_INDEX_MAX);
        for (const auto& s : subs.results)
            if (s.addr && s.outer) subsystemOwners[s.outer].push_back(s.addr);
        LOG_INFO("FindObjectGraphPath: subsystem owners=%d subsystems=%d%s",
                 static_cast<int>(subsystemOwners.size()), static_cast<int>(subs.results.size()),
                 subs.aborted ? " (pass cut short)" : subs.truncated ? " (capped)" : "");
    }

    auto neighborFn = [&](uintptr_t node, auto&& emit) {
        const auto owner = subsystemOwners.find(node);
        if (owner != subsystemOwners.end() && EmitSubsystemMapEdges(node, owner->second, emit)) return;
        EnumerateOutgoingObjectPtrs(node, std::forward<decltype(emit)>(emit), deep);
    };

    // [LOCATE-PREFER-RAW-PATH] A handle path is shortest but Cheat Engine cannot follow it; a raw one within the same
    // depth replaces it.
    res = BfsPreferRawObjectPath(rootObj, targetObj, maxDepth, kMaxVisited,
                                 neighborFn, abortFn);

    auto dt = std::chrono::duration_cast<std::chrono::milliseconds>(
                  std::chrono::steady_clock::now() - t0).count();
    res.durationMs = static_cast<int64_t>(dt);

    // Translate the core's generic "aborted" into the concrete reason.
    if (res.aborted)
        res.status = Tot::Requested() ? "cancelled" : "deadline";

    // Recovery: a streaming / World-Partition actor whose owning ULevel isn't
    // forward-reachable from the world. Reach the level by its OwningWorld
    // back-reference (see RecoverViaWorldLevel). Only on a clean not_reachable —
    // never override a deadline/cancel/cap (those mean "search incomplete", not
    // "definitively unreferenced"), and never re-run the heavy work on success.
    if (!res.found && res.status == "not_reachable") {
        GraphPathResult rec = RecoverViaWorldLevel(rootObj, targetObj, abortFn, deep);
        if (rec.found) {
            int32_t prevVisited = res.visited;   // keep the BFS diagnostic count
            res = std::move(rec);
            res.visited = prevVisited;
            LOG_INFO("FindObjectGraphPath: recovered via world-level back-reference (%d step(s))",
                     res.depthReached);
        }
    }

    // Resolve readable names for the path nodes only (cheap — a handful).
    for (auto& st : res.steps) {
        st.toName      = Ubel::GetName(st.toObj);
        uintptr_t cls  = Ubel::GetClass(st.toObj);
        st.toClassName = cls ? Ubel::GetName(cls) : "";
    }

    LOG_INFO("FindObjectGraphPath: %s — %d hop(s), visited %d, %lld ms%s%s%s",
             res.status.c_str(), res.depthReached, res.visited,
             static_cast<long long>(dt), res.found ? "" : " (no path)",
             res.rawPass.empty() ? "" : ", raw pass ", res.rawPass.c_str());
    return res;
}

// === Property Keyword Search ===

// IsClassLikeMeta and IsListedClassObject live in Aura.h (header-inline, pure + unit-tested), as IsEnginePackage does.

static std::string ToLower(const std::string& s) {
    std::string out = s;
    for (auto& c : out) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return out;
}

// FindDefiningClass: walk SuperStruct chain upward and return the
// highest-up class that still declares the property at `fieldOffset`.
//
// Algorithm:
//   For class C with SuperStruct S:
//     - If S exists and S.PropertiesSize > fieldOffset, then S has the
//       property too -- keep walking up (cur = S).
//     - Otherwise S doesn't have it (or no S), so C is the defining
//       class.
//
// 32-step depth cap matches Ubel's WalkClass inherited-walk so a
// pathological cycle in the SuperStruct chain can't hang us.
uintptr_t FindDefiningClass(uintptr_t classAddr, int32_t fieldOffset) {
    if (!classAddr) return 0;
    uintptr_t cur = classAddr;
    for (int depth = 0; depth < 32; ++depth) {
        uintptr_t super = 0;
        if (!Macht::ReadSafe(cur + DynOff::USTRUCT_SUPER, super) || !super) {
            // No super left -- cur is at the root (UObject) and must
            // be where the property lives.
            return cur;
        }
        int32_t superPropsSize = 0;
        if (!Macht::ReadSafe(super + DynOff::USTRUCT_PROPSSIZE, superPropsSize)
            || superPropsSize <= 0) {
            // Can't read super's PropertiesSize -- conservatively
            // attribute to current class.
            return cur;
        }
        // Super has the property too iff its size covers this offset.
        // Note: PropertiesSize is the END of the struct, so a property
        // at offset O is inside super iff O < superPropsSize.
        if (fieldOffset < superPropsSize) {
            cur = super;  // super has it; keep going up
            continue;
        }
        return cur;  // super doesn't have it; cur is the defining class
    }
    return cur;
}

// === Deep schema-leaf enumeration ===
//
// Property Search "Deep" mode descends into nested struct + struct-typed
// container-element schemas so a field like `GP` living at
// `BP_LifeSaveData_C.SaveSlotList[].MsTuneData.GP` becomes findable by name.
//
// Unlike GetClassContainers (which records the CONTAINERS for a class), this
// walks every SCALAR LEAF reachable THROUGH StructProperty fields and
// struct-typed container elements (TArray/TSet<FStruct>, TMap<K,FStruct>),
// emitting one synthetic dotted path per leaf.
//
// Schema-only: NO instance reads — the result depends solely on the type graph,
// so it is independent of any live object. Depth-capped + path-cycle guarded
// against self-referential struct definitions, and hard-capped on total leaves
// per class to bound pathological schemas.
struct SchemaLeaf {
    std::string path;            // dotted+indexed path ("SaveSlotList[].MsTuneData.GP")
    std::string leafName;        // last segment ("GP") — what the keyword matches
    std::string leafType;        // "IntProperty" / "NameProperty" / ...
    uintptr_t   leafFieldAddr = 0; // FProperty* of the leaf (find_property_xrefs key)
    int32_t     leafOffset = 0;  // offset within innermost struct (display only); from class
                                 // base when !throughContainer
    int32_t     leafSize = 0;
    uint8_t     boolMask = 0;
    int32_t     rootFieldOffset = 0; // offset of the depth-0 property that began the descent
                                     // (for defining-class dedup, mirrors the shallow path)
    bool        throughContainer = false; // path crosses >= 1 container hop
};

// Per-class hard cap on emitted leaves — protects against deep/wide or cyclic
// schemas. Most game classes produce well under this; a cap of a few thousand
// covers even the heaviest save-data blobs without unbounded growth.
static constexpr size_t kMaxSchemaLeavesPerClass = 4000;

static void CollectSchemaLeaves(
    uintptr_t structAddr,
    const std::string& namePrefix,
    int32_t rootFieldOffset,        // -1 at top level → pinned to the first hop's field
    int32_t accOffset,              // accumulated offset from class base (valid iff !throughContainer)
    bool throughContainer,
    int depth,
    std::unordered_set<uintptr_t>& pathStructs,  // cycle guard along the CURRENT path
    std::vector<SchemaLeaf>& out)
{
    constexpr int kMaxSchemaDepth = 4;
    if (depth > kMaxSchemaDepth || !structAddr) return;
    if (out.size() >= kMaxSchemaLeavesPerClass) return;
    // Cycle guard: a self-referential struct (FFoo holds a TArray<FFoo>) would
    // otherwise recurse forever. Only guard along the active path so two
    // sibling fields of the same struct type are both visited.
    if (!pathStructs.insert(structAddr).second) return;

    const ClassInfo& ci = Ubel::WalkClassEx(structAddr);
    for (const auto& f : ci.Fields) {
        if (out.size() >= kMaxSchemaLeavesPerClass) break;
        if (!f.Address) continue;
        std::string fullName = namePrefix.empty() ? f.Name : (namePrefix + "." + f.Name);
        int32_t rootOff = (rootFieldOffset < 0) ? f.Offset : rootFieldOffset;

        if (IsScalarLeafType(f.TypeName)) {
            // Only emit at depth >= 1 (nested). Depth-0 leaves are the class's
            // own direct fields, already covered by the shallow search loop.
            if (depth >= 1) {
                SchemaLeaf lf;
                lf.path             = fullName;
                lf.leafName         = f.Name;
                lf.leafType         = f.TypeName;
                lf.leafFieldAddr    = f.Address;
                lf.leafOffset       = accOffset + f.Offset;
                lf.leafSize         = f.Size;
                lf.boolMask         = f.boolFieldMask;
                lf.rootFieldOffset  = rootOff;
                lf.throughContainer = throughContainer;
                out.push_back(std::move(lf));
            }
        }
        else if (f.TypeName == "StructProperty") {
            uintptr_t inner = 0;
            if (Macht::ReadSafe(f.Address + DynOff::FSTRUCTPROP_STRUCT, inner) && inner)
                CollectSchemaLeaves(inner, fullName, rootOff,
                                    accOffset + f.Offset, throughContainer,
                                    depth + 1, pathStructs, out);
        }
        else if (f.TypeName == "ArrayProperty" && f.innerType == "StructProperty") {
            uintptr_t inner = Ubel::GetContainerInnerStructAddr(f.Address);
            if (inner)
                CollectSchemaLeaves(inner, fullName + "[]", rootOff,
                                    /*accOffset reset*/ 0, /*throughContainer*/ true,
                                    depth + 1, pathStructs, out);
        }
        else if (f.TypeName == "SetProperty" && f.elemType == "StructProperty") {
            uintptr_t inner = Ubel::GetContainerInnerStructAddr(f.Address);
            if (inner)
                CollectSchemaLeaves(inner, fullName + "[]", rootOff,
                                    0, true, depth + 1, pathStructs, out);
        }
        else if (f.TypeName == "MapProperty") {
            Ubel::MapPairLayout layout;
            if (Ubel::GetMapPairLayout(f.Address, layout)) {
                // Tag the side only when BOTH sides are structs (mirrors
                // WalkContainerLeaves); a struct-on-one-side map reads cleaner
                // as "Map[].Field".
                const bool bothStruct = layout.valueStructAddr && layout.keyStructAddr;
                if (layout.valueStructAddr)
                    CollectSchemaLeaves(layout.valueStructAddr,
                                        fullName + "[]" + (bothStruct ? ".Value" : ""),
                                        rootOff, 0, true, depth + 1, pathStructs, out);
                if (layout.keyStructAddr)
                    CollectSchemaLeaves(layout.keyStructAddr,
                                        fullName + "[]" + (bothStruct ? ".Key" : ""),
                                        rootOff, 0, true, depth + 1, pathStructs, out);
            }
        }
        else if (f.TypeName == "OptionalProperty" && f.innerType == "StructProperty") {
            // TOptional<FStruct>: value lives at field+0, so offset accumulation
            // matches a bare StructProperty (same as CollectContainersRecursive).
            uintptr_t innerProp = 0, inner = 0;
            if (Macht::ReadSafe(f.Address + DynOff::FARRAYPROP_INNER, innerProp) && innerProp
                && Macht::ReadSafe(innerProp + DynOff::FSTRUCTPROP_STRUCT, inner) && inner)
                CollectSchemaLeaves(inner, fullName, rootOff,
                                    accOffset + f.Offset, throughContainer,
                                    depth + 1, pathStructs, out);
        }
    }
    pathStructs.erase(structAddr);
}

// Cache for FindDefiningClass results -- per (classAddr, fieldOffset).
// Reset implicitly per SearchProperties call (keyed by a thread-local
// epoch would be over-engineering; the cost is one map per call).

// The class above `classAddr`, by name; "" for a root.
static std::string SuperNameOf(uintptr_t classAddr) {
    uintptr_t super = 0;
    return Macht::ReadSafe(classAddr + DynOff::USTRUCT_SUPER, super) && super ? Ubel::GetName(super) : std::string();
}

// The rows a search by name lists of one property: itself, or each value of a fixed array (Aura::kMaxValueRows of them).
// A query that names a value (`stats[70]`) finds it wherever it is in the array.
static std::vector<Ubel::FieldPlace> PlacesNamed(const FieldInfo& field, int32_t structSize, const std::string& lowerQuery) {
    std::vector<Ubel::FieldPlace> places;
    const std::string lowerName = ToLower(field.Name);
    const bool    named = lowerName.find(lowerQuery) != std::string::npos;
    const int32_t count = Ubel::FixedCount(field, structSize);
    if (count <= 1) {
        if (named) places.push_back({ &field, -1, 1, field.Offset });
        return places;
    }
    if (!named) {
        const size_t open = lowerQuery.find('[');
        if (open == std::string::npos) return places;
        // A whole name is one value, past the most of an array that are listed too.
        std::string property;
        int32_t index = -1;
        if (Ubel::SplitValueName(lowerName + lowerQuery.substr(open), property, index) && property == lowerName
            && lowerName.size() >= open && lowerName.compare(lowerName.size() - open, open, lowerQuery, 0, open) == 0) {
            if (index < count) places.push_back({ &field, index, count, field.Offset + index * field.Size });
            return places;
        }
    }
    for (int32_t i = 0; i < (std::min)(count, Ubel::kMaxFixedPlaces) && static_cast<int32_t>(places.size()) < kMaxValueRows; ++i) {
        if (named || (lowerName + "[" + std::to_string(i) + "]").find(lowerQuery) != std::string::npos)
            places.push_back({ &field, i, count, field.Offset + i * field.Size });
    }
    return places;
}

PropertySearchResult SearchProperties(
    const std::string& query,
    const std::vector<std::string>& typeFilter,
    bool gameOnly,
    int maxResults,
    bool deep)
{
    PropertySearchResult result;

    std::string lowerQuery = ToLower(query);

    // Build lowercase type filter set for fast lookup
    std::unordered_set<std::string> typeSet;
    for (const auto& t : typeFilter) typeSet.insert(ToLower(t));

    // Track already-visited UClass addresses to avoid duplicates
    std::unordered_set<uintptr_t> visitedClasses;

    // Per-call cache of FindDefiningClass results -- a single property
    // walked across many subclasses would otherwise re-walk the
    // SuperStruct chain redundantly. Keyed by (classAddr, fieldOffset)
    // because different fields on the same class have different
    // defining classes. Wrapped in a struct because std::pair isn't
    // hashable out of the box.
    struct FieldKey {
        uintptr_t classAddr;
        int32_t   offset;
        bool operator==(const FieldKey& o) const {
            return classAddr == o.classAddr && offset == o.offset;
        }
    };
    struct FieldKeyHash {
        size_t operator()(const FieldKey& k) const {
            return std::hash<uintptr_t>{}(k.classAddr)
                 ^ (std::hash<int32_t>{}(k.offset) << 1);
        }
    };
    std::unordered_map<FieldKey, uintptr_t, FieldKeyHash> definingCache;

    // Dedup map: groups inheriting classes by (definingClass, propName, offset).
    // Value is the index into `result.results` for that group's
    // representative match. inheritedByCount accumulates as we visit
    // more classes that inherit the same field.
    struct DedupKey {
        uintptr_t   definingClassAddr;
        std::string propName;
        int32_t     offset;
        bool operator==(const DedupKey& o) const {
            return definingClassAddr == o.definingClassAddr
                && offset == o.offset
                && propName == o.propName;
        }
    };
    struct DedupKeyHash {
        size_t operator()(const DedupKey& k) const {
            return std::hash<uintptr_t>{}(k.definingClassAddr)
                 ^ (std::hash<std::string>{}(k.propName) << 1)
                 ^ (std::hash<int32_t>{}(k.offset) << 2);
        }
    };
    std::unordered_map<DedupKey, size_t, DedupKeyHash> dedupIndex;

    int32_t count = GetCount();
    // NOT result.scannedObjects — that is filled after the loop with what was
    // actually walked. Assigning the pool size here would make every capped search
    // claim a full sweep.
    int32_t walked = 0;

    for (int32_t i = 0; i < count && static_cast<int>(result.results.size()) < maxResults; ++i) {
        walked = i + 1;   // objects ENTERED, so a full sweep reports count, not count-1
        if ((i & 0xFFF) == 0 && Tot::Requested()) {
            Sein::Warn("PIPE:search", "SearchProperties: aborted (client gone / shutdown)");
            result.aborted = true;
            break;  // return partial result
        }
        uintptr_t obj = GetByIndex(i);
        if (!obj) continue;

        // Identify class-like objects (UClass + BlueprintGeneratedClass +
        // variants). See IsClassLikeMeta for why "== Class" alone is too
        // strict — it drops every BPGC and breaks property search on
        // game-specific BP fields.
        uintptr_t cls = 0;
        if (!Macht::ReadSafe(obj + Grimoire::OFF_UOBJECT_CLASS, cls) || !cls) continue;

        uint32_t clsNameIdx = 0;
        if (!Macht::ReadSafe(cls + Grimoire::OFF_UOBJECT_NAME, clsNameIdx)) continue;

        std::string metaClassName = Serie::GetString(clsNameIdx);
        if (!IsClassLikeMeta(metaClassName)) continue;
        if (!IsListedClassObject(metaClassName, Ubel::GetName(obj))) continue;   // [LISTCLASSES-METACLASS-CDO]

        // This object is a class. Skip if already visited.
        if (!visitedClasses.insert(obj).second) continue;

        // Get class path for game_only filter
        std::string classPath = Ubel::GetFullName(obj);
        if (gameOnly && IsEnginePackage(classPath)) continue;

        result.scannedClasses++;

        // Walk class properties (including inherited)
        const ClassInfo& ci = Ubel::WalkClassEx(obj);
        if (ci.Fields.empty()) continue;

        // Search properties
        for (const auto& field : ci.Fields) {
            if (static_cast<int>(result.results.size()) >= maxResults) break;

            // Case-insensitive substring match on the name of the property, or of one of its values
            const std::vector<Ubel::FieldPlace> places = PlacesNamed(field, ci.PropertiesSize, lowerQuery);
            if (places.empty()) continue;

            // Optional type filter
            if (!typeSet.empty()) {
                std::string lowerType = ToLower(field.TypeName);
                if (typeSet.find(lowerType) == typeSet.end()) continue;
            }

            // Resolve defining class (cached per field key).
            FieldKey fk{ obj, field.Offset };
            uintptr_t definingAddr = 0;
            auto cacheIt = definingCache.find(fk);
            if (cacheIt != definingCache.end()) {
                definingAddr = cacheIt->second;
            } else {
                definingAddr = FindDefiningClass(obj, field.Offset);
                definingCache[fk] = definingAddr;
            }
            if (!definingAddr) definingAddr = obj;  // safety net

            for (const Ubel::FieldPlace& pl : places) {
                if (static_cast<int>(result.results.size()) >= maxResults) break;

                // Dedup: have we seen this defining-class+name+offset combo?
                const std::string placeName = pl.Name();
                DedupKey dk{ definingAddr, placeName, pl.offset };
                auto dedupIt = dedupIndex.find(dk);
                if (dedupIt != dedupIndex.end()) {
                    // This class inherits a field we've already emitted.
                    // Bump the inheritedByCount on the existing match.
                    auto& existing = result.results[dedupIt->second];
                    if (obj != definingAddr) existing.inheritedByCount++;
                    // Update preview-source if THIS subclass is more derived
                    // (bigger PropertiesSize) than the previous best -- bias
                    // toward leaf classes that actually have live instances.
                    if (ci.PropertiesSize > existing.previewPropertiesSize) {
                        existing.previewClassAddr      = obj;
                        existing.previewPropertiesSize = ci.PropertiesSize;
                    }
                    continue;
                }

                // First time seeing this (definingClass, propName, offset)
                // triple -- emit a representative row keyed by the defining
                // class, NOT the iterated class. That way the user sees
                // "bCanBeDamaged @ AActor (inherited by 4822)" instead of
                // "bCanBeDamaged @ BP_RandomChild_C" depending on iteration
                // order.
                std::string definingName;
                std::string definingPath;
                if (definingAddr == obj) {
                    // Defining class is the one we're iterating -- already have its name/path.
                    definingName = ci.Name;
                    definingPath = classPath;
                } else {
                    // Defining class is somewhere up the chain -- read its name + path.
                    definingName = Ubel::GetName(definingAddr);
                    definingPath = Ubel::GetFullName(definingAddr);
                }

                PropertyMatch match;
                // The headline className/classAddr/classPath/superName all
                // reflect the DEFINING class -- the user wants to see the
                // canonical home of the field, not whichever subclass we
                // happened to iterate first.
                match.className   = definingName;
                match.classAddr   = definingAddr;
                match.classPath   = definingPath;
                match.superName   = SuperNameOf(definingAddr);
                match.propName    = placeName;
                match.propType    = field.TypeName;
                match.propOffset  = pl.offset;
                match.propSize    = field.Size;
                match.arrayDim    = pl.count;
                match.structType  = field.structType;
                match.innerType   = field.innerType;
                // Inheritance fields
                match.definingClassName = definingName;
                match.definingClassAddr = definingAddr;
                match.definingClassPath = definingPath;
                match.inheritedByCount  = definingAddr == obj ? 0 : 1;  // [INHERIT-COUNT-GAME-ONLY-2026-12-23]
                // Preview metadata (read from any class -- the defining
                // class CDO would be most "canonical" but the iterated
                // class's preview is still valid since the field is
                // identical).
                match.fieldAddr      = field.Address;
                match.propertyFlags  = field.PropertyFlags;
                match.boolFieldMask  = field.boolFieldMask;
                match.boolNative     = field.boolNative;
                match.keyType        = field.keyType;
                match.valueType      = field.valueType;
                // Seed preview source with the iterated class -- guaranteed
                // to have the field (we're walking its property chain). Will
                // be replaced by a more-derived subclass on later count bumps.
                match.previewClassAddr      = obj;
                match.previewPropertiesSize = ci.PropertiesSize;

                dedupIndex[dk] = result.results.size();
                result.results.push_back(std::move(match));
            }
        }

        // === Deep descent: nested struct + container-element leaves ===
        //
        // Opt-in. Emits synthetic dotted-path matches for scalar leaves reached
        // THROUGH StructProperty members + struct-typed container elements. The
        // result is findable-by-name only: Find Instances (owning class) and
        // Find Funcs (leaf FProperty*) work; Copy Offset / Freeze are gated off
        // in the UI for these rows (no single class-absolute address once the
        // path crosses a container). Schema-only — no instance reads here.
        if (deep && static_cast<int>(result.results.size()) < maxResults) {
            std::vector<SchemaLeaf> leaves;
            std::unordered_set<uintptr_t> pathStructs;
            CollectSchemaLeaves(obj, /*namePrefix*/ "", /*rootFieldOffset*/ -1,
                                /*accOffset*/ 0, /*throughContainer*/ false,
                                /*depth*/ 0, pathStructs, leaves);

            for (const auto& lf : leaves) {
                if (static_cast<int>(result.results.size()) >= maxResults) break;

                // Match keyword against the LEAF name (last path segment) —
                // same "property named X" semantics as the shallow search, an
                // empty keyword (a search by type alone) matching every name.
                if (ToLower(lf.leafName).find(lowerQuery) == std::string::npos)
                    continue;
                if (!typeSet.empty()
                    && typeSet.find(ToLower(lf.leafType)) == typeSet.end())
                    continue;

                // Defining-class dedup keyed on the ROOT field's defining class
                // + dotted path. Mirrors the shallow dedup so an inherited
                // nested struct field emits one row (bumping inheritedByCount
                // across the subclasses that share it). Reuses the shared
                // definingCache — a root field IS a direct field of `obj`, so
                // the (obj, offset) key resolves identically on both paths.
                FieldKey rfk{ obj, lf.rootFieldOffset };
                uintptr_t definingAddr = 0;
                auto rcacheIt = definingCache.find(rfk);
                if (rcacheIt != definingCache.end()) {
                    definingAddr = rcacheIt->second;
                } else {
                    definingAddr = FindDefiningClass(obj, lf.rootFieldOffset);
                    definingCache[rfk] = definingAddr;
                }
                if (!definingAddr) definingAddr = obj;

                // The dotted path makes sibling leaves under the same root
                // distinct; rootFieldOffset keys the inheritance collapse.
                DedupKey dk{ definingAddr, lf.path, lf.rootFieldOffset };
                auto dedupIt = dedupIndex.find(dk);
                if (dedupIt != dedupIndex.end()) {
                    if (obj != definingAddr) result.results[dedupIt->second].inheritedByCount++;
                    continue;
                }

                std::string definingName, definingPath;
                if (definingAddr == obj) {
                    definingName = ci.Name;
                    definingPath = classPath;
                } else {
                    definingName = Ubel::GetName(definingAddr);
                    definingPath = Ubel::GetFullName(definingAddr);
                }

                PropertyMatch match;
                match.className   = definingName;
                match.classAddr   = definingAddr;
                match.classPath   = definingPath;
                match.superName   = SuperNameOf(definingAddr);
                match.propName    = lf.path;        // synthetic dotted path
                match.propType    = lf.leafType;
                match.propOffset  = lf.leafOffset;  // informational only (see isNested)
                match.propSize    = lf.leafSize;
                match.definingClassName = definingName;
                match.definingClassAddr = definingAddr;
                match.definingClassPath = definingPath;
                match.inheritedByCount  = definingAddr == obj ? 0 : 1;
                match.fieldAddr      = lf.leafFieldAddr;  // leaf FProperty* (xref key)
                match.boolFieldMask  = lf.boolMask;
                match.isNested       = true;
                // No preview source: previewClassAddr 0 keeps this row from asking for its class's
                // instance. That alone does not keep it from a preview -- a direct match of the same class
                // puts the class in the map -- so ResolvePropertyPreviews also skips isNested rows
                // ([A4-CDOSCOPE-NESTED-PREVIEW]).
                match.previewClassAddr      = 0;
                match.previewPropertiesSize = 0;

                dedupIndex[dk] = result.results.size();
                result.results.push_back(std::move(match));
            }
        }
    }

    // --- Phase 2: Resolve value previews from representative instances ---
    //
    // After dedup, match.classAddr is the DEFINING class (often abstract
    // -- AActor / APawn / etc -- with no direct instances). We use the
    // separate previewClassAddr (the most-derived subclass observed
    // during the search loop) to find a live instance whose data we can
    // sample. Since the property is at the same offset on every subclass,
    // the preview value is identical regardless of which subclass we
    // sampled.
    if (!result.results.empty()) {
        // 2a. Collect unique preview-source class set (subclasses
        // chosen for instance lookup, NOT the defining classes).
        // ⚠ Keyed on the DEFINING class (`classAddr`), not on `previewClassAddr`.
        // [CDOSCOPE-2026-08-20]
        //
        // `previewClassAddr` is whichever subclass had the biggest `PropertiesSize` — a PROXY
        // for having live instances rather than a test of it, and the proxy can pick a class
        // that has only a CDO while a class above it has live instances. The row would then
        // read `0 (CDO default)` — "nothing is live" — while Freeze on that same row reports
        // `on N instance(s)`.
        //
        // The defining class is what Force (Solide) and Freeze target, so keying on it is
        // what makes the preview and the actions answer the same question. Sampling any
        // instance in that hierarchy is sound because the property sits at the same offset
        // on every subclass.
        //
        // Rows with no preview source (`previewClassAddr == 0`: the deep-descent nested
        // leaves) must still be skipped — that zero is load-bearing.
        std::unordered_set<uintptr_t> needPreviewClasses;
        for (const auto& m : result.results)
            if (m.previewClassAddr) needPreviewClasses.insert(m.classAddr);

        // 2b. Scan GObjects to find one instance per preview-source class.
        //
        // A LIVE instance, not the class default object. The CDO is an instance of its own
        // class and is constructed at class-load time, so it sits near the front of GObjects
        // and would win this first-match-wins race essentially every time — the Preview column
        // would then show the Blueprint default forever (Health = 100 while the player is at
        // 37). `obj != cls` excludes only the UClass itself, never its CDO.
        //
        // [LISTINSTANCES-KEEPS-TEMPLATES] The rule the Force / Freeze pools apply (TemplateOf): a class default object,
        // one of its default subobjects or a Blueprint component template is never a live sample, so a component row
        // cannot preview a class default's subobject as live while its Force holds nothing. Tested only for objects
        // whose class we actually want, a handful out of the pool.
        // TemplateOf reads ObjectFlags at a fixed +0x08 (stable 4.12-5.8), the one
        // UObject field here no probe confirms; a misread passes a live object over, which only costs the preview.
        std::unordered_map<uintptr_t, uintptr_t> instanceMap;
        // Classes for which the CDO is all that exists. Used only after the sweep, so a live
        // instance appearing later always wins.
        std::unordered_map<uintptr_t, uintptr_t> cdoOnlyMap;
        std::unordered_map<uintptr_t, uintptr_t> previewOuterMemo;   // TemplateOfImpl's

        // Live instances of a SUBCLASS of a preview class. [CDOSCOPE-2026-08-20]
        //
        // Force and Freeze on a Property Search row are scoped to the class AND EVERY
        // SUBCLASS, so a preview that only looked for an exact-class instance could mark a
        // row `(CDO default)` — reading as "nothing is live" — while the action on that same
        // row reports `on N instance(s)`. Collected here and applied only where no exact
        // instance was found, so an exact sample always wins.
        std::unordered_map<uintptr_t, uintptr_t> derivedMap;

        // Per-UClass verdict cache: cls -> the preview class it derives from, or 0 for none.
        // Same reasoning as FindInstancesDerivedFrom's derivedCache — GObjects holds 10^5-10^6
        // objects over 10^3-10^4 distinct classes, so caching by UClass* turns a per-OBJECT
        // chain walk into a per-CLASS one, which is what makes this affordable at all.
        // [A4-CDOSCOPE-ANCESTOR] The memo holds EVERY preview class on the chain (Aura::PreviewAncestorsOf, pinned in
        // dll_core_test), not the nearest one: crediting only the nearest would leave every ancestor row at
        // "(CDO default)".
        std::unordered_map<uintptr_t, std::vector<uintptr_t>> ancestorsCache;
        auto previewAncestorsOf = [&](uintptr_t cls) -> const std::vector<uintptr_t>& {
            auto it = ancestorsCache.find(cls);
            if (it != ancestorsCache.end()) return it->second;
            auto ins = ancestorsCache.emplace(cls, PreviewAncestorsOf(cls,
                [&](uintptr_t c) { return needPreviewClasses.count(c) != 0; },
                [](uintptr_t c) -> uintptr_t {
                    uintptr_t super = 0;
                    return Macht::ReadSafe(c + static_cast<uintptr_t>(DynOff::USTRUCT_SUPER), super) ? super : 0;
                }));
            return ins.first->second;
        };

        int32_t cnt = GetCount();
        // ⚠ The early exit counts EXACT hits only. A class whose only live instance is a
        // subclass must not stop the sweep early — the derived sample it needs may still be
        // ahead of us, and settling for the CDO there would set the preview against the row's actions.
        for (int32_t i = 0; i < cnt && instanceMap.size() < needPreviewClasses.size(); ++i) {
            // Skipping CDOs means a class with no live instance never satisfies the
            // early-exit condition, so this loop can run the full pool. It is the same
            // sweep the search loop above already does, but it must stay abortable.
            if ((i & 0xFFF) == 0 && Tot::Requested()) break;   // partial previews, not a hang

            uintptr_t obj = GetByIndex(i);
            if (!obj) continue;

            uintptr_t cls = 0;
            if (!Macht::ReadSafe(obj + Grimoire::OFF_UOBJECT_CLASS, cls) || !cls) continue;

            // Skip if this IS a UClass (we want instances, not the class itself)
            if (obj == cls) continue;

            const bool exact = needPreviewClasses.count(cls) != 0;
            // [A4-CDOSCOPE-ANCESTOR] An object is the EXACT sample for its own class and a DERIVED sample for every
            // preview class above it -- exact hits included. Only pay for the chain walk while some preview class
            // still lacks a derived sample.
            static const std::vector<uintptr_t> kNoAncestors;
            const std::vector<uintptr_t>& ancestors =
                derivedMap.size() < needPreviewClasses.size() ? previewAncestorsOf(cls) : kNoAncestors;
            const bool wantsExact = exact && instanceMap.count(cls) == 0;
            bool wantsDerived = false;
            for (uintptr_t anc : ancestors)
                if (derivedMap.count(anc) == 0) { wantsDerived = true; break; }
            if (!wantsExact && !wantsDerived) continue;

            const TemplateKind tk = TemplateOfImpl(obj, &previewOuterMemo).kind;
            if (tk != TemplateKind::None) {
                // Only the row's OWN class default is offered as the last-resort sample. A
                // subclass CDO is another class's default, which would be a worse answer than
                // the row's own and is not what the actions would touch either; nor is any other template.
                if (exact && tk == TemplateKind::ClassDefault)
                    cdoOnlyMap.emplace(cls, obj);   // first CDO wins; live still preferred
                continue;
            }

            if (wantsExact) instanceMap[cls] = obj;
            for (uintptr_t anc : ancestors) derivedMap.emplace(anc, obj);   // first live sample per class wins
        }

        // Fall back to the CDO where nothing live exists — a default value is still the only
        // truth available, and dropping the preview entirely would lose information. But it
        // must not be presented as a live reading, so the row says which one it got (marked
        // in 2c below).
        // Exact > derived > class default, decided by Aura::ChoosePreviewSource so the
        // ordering is stated in a header a test can compile. [CDOSCOPE-2026-08-20]
        std::unordered_map<uintptr_t, PreviewSource> previewSourceOf;
        for (uintptr_t pc : needPreviewClasses) {
            const PreviewSource src = ChoosePreviewSource(
                instanceMap.count(pc) != 0, derivedMap.count(pc) != 0, cdoOnlyMap.count(pc) != 0);
            switch (src) {
                case PreviewSource::Derived:      instanceMap[pc] = derivedMap[pc];  break;
                case PreviewSource::ClassDefault: instanceMap[pc] = cdoOnlyMap[pc];  break;
                default: break;   // Exact is already in instanceMap; None has nothing to add
            }
            if (src != PreviewSource::None) previewSourceOf[pc] = src;
        }

        // 2c. Read property values and fill previews. `instanceMap` is keyed by the
        // DEFINING class, which is what `ResolvePropertyPreviews` looks matches up by — so
        // no swap of classAddr <-> previewClassAddr is needed around the call.
        if (!instanceMap.empty()) {
            // Resolve EnumProperty: read UEnum* from FField for matches that need it
            for (auto& m : result.results) {
                if (m.propType == "EnumProperty" && m.enumAddr == 0 && m.fieldAddr) {
                    m.enumAddr = Ubel::ReadPropertyEnum(m.fieldAddr, m.propType);   // [ENUMSLOT-ANY-NAME]
                }
            }
            Ubel::ResolvePropertyPreviews(result.results, instanceMap);
            // Mark the rows whose only available sample was the class default object, so a
            // Blueprint default cannot read as a live value. `preview` is a free-text column
            // (bound as a TextBlock, and one of the fields the keyword box ORs over), so the
            // marker needs no wire or UI change and stays greppable by the user.
            for (auto& m : result.results) {
                if (m.preview.empty()) continue;
                auto it = previewSourceOf.find(m.classAddr);
                if (it == previewSourceOf.end()) continue;
                m.preview += PreviewSourceSuffix(it->second);
            }
        }
    }

    result.scannedObjects = walked;
    result.truncated = static_cast<int>(result.results.size()) >= maxResults;

    // The stop reason is in the line, not just the counts. "3 matches from 8
    // classes (scanned 24445 objects)" contradicts itself and reads as a
    // completed sweep; "scanned 8 objects, STOPPED at the 3-row cap" cannot.
    Sein::Info("PIPE:search",
                 "SearchProperties '%s': %d matches from %d classes (scanned %d objects)%s",
                 query.c_str(), static_cast<int>(result.results.size()),
                 result.scannedClasses, result.scannedObjects,
                 result.aborted   ? ", ABORTED (client gone / shutdown)"
               : result.truncated ? ", STOPPED at the result cap — more matches exist"
                                  : ", full sweep");
    return result;
}

// === Property Keyword Search — Batched ===
//
// Walks GObjects + WalkClassEx ONCE and checks every property against
// every query in `queries` in the same iteration. The big-O is now
// O(classes × fields × queries) but the queries-loop is a cheap
// std::string::find on lowercased names — the cost is dwarfed by the
// classes × fields walk that dominates the single-query version. For
// a 36-query / 4400-class game this drops wall time from ~42s
// (sequential pipe calls each re-walking GObjects) to ~1.5s.
//
// Per-query state (dedup index, results vector, fill count) is
// independent; per-field state (defining class, WalkClassEx output)
// is shared across queries. PropertyMatch.inheritedByCount counts
// inheritance hits PER QUERY since dedup keys are local to each
// query's result set.

std::vector<PropertySearchResult> SearchPropertiesBatch(
    const std::vector<std::string>& queries,
    const std::vector<std::string>& typeFilter,
    bool gameOnly,
    int maxResultsPerQuery,
    bool /*withPreviews*/)
{
    // Per-query state — independent dedup + results, lowercased query
    // pre-computed once.
    struct DedupKey {
        uintptr_t   definingClassAddr;
        std::string propName;
        int32_t     offset;
        bool operator==(const DedupKey& o) const {
            return definingClassAddr == o.definingClassAddr
                && offset == o.offset
                && propName == o.propName;
        }
    };
    struct DedupKeyHash {
        size_t operator()(const DedupKey& k) const {
            return std::hash<uintptr_t>{}(k.definingClassAddr)
                 ^ (std::hash<std::string>{}(k.propName) << 1)
                 ^ (std::hash<int32_t>{}(k.offset) << 2);
        }
    };
    struct QueryState {
        std::string lowerQuery;
        PropertySearchResult result;
        std::unordered_map<DedupKey, size_t, DedupKeyHash> dedup;
    };
    std::vector<QueryState> qs;
    qs.reserve(queries.size());
    for (const auto& q : queries) {
        qs.push_back(QueryState{ ToLower(q), {}, {} });
    }

    // Shared state across queries.
    std::unordered_set<std::string> typeSet;
    for (const auto& t : typeFilter) typeSet.insert(ToLower(t));

    struct FieldKey {
        uintptr_t classAddr;
        int32_t   offset;
        bool operator==(const FieldKey& o) const {
            return classAddr == o.classAddr && offset == o.offset;
        }
    };
    struct FieldKeyHash {
        size_t operator()(const FieldKey& k) const {
            return std::hash<uintptr_t>{}(k.classAddr)
                 ^ (std::hash<int32_t>{}(k.offset) << 1);
        }
    };

    std::unordered_set<uintptr_t> visitedClasses;
    std::unordered_map<FieldKey, uintptr_t, FieldKeyHash> definingCache;

    int32_t count = GetCount();
    int32_t scannedClasses = 0;
    // Same rule as the single-query path: what was WALKED, not the pool size.
    int32_t walked = 0;
    bool    batchAborted = false;

    for (int32_t i = 0; i < count; ++i) {
        walked = i + 1;   // objects ENTERED, so a full sweep reports count, not count-1
        if ((i & 0xFFF) == 0 && Tot::Requested()) {
            Sein::Warn("PIPE:search", "SearchPropertiesBatch: aborted (client gone / shutdown)");
            batchAborted = true;
            break;  // return partial result
        }
        // Early-exit: if every query is already at limit, stop walking.
        bool allFull = true;
        for (const auto& s : qs) {
            if (static_cast<int>(s.result.results.size()) < maxResultsPerQuery) {
                allFull = false;
                break;
            }
        }
        if (allFull) break;

        uintptr_t obj = GetByIndex(i);
        if (!obj) continue;

        // Class-like meta filter (matches single-query SearchProperties).
        uintptr_t cls = 0;
        if (!Macht::ReadSafe(obj + Grimoire::OFF_UOBJECT_CLASS, cls) || !cls) continue;
        uint32_t clsNameIdx = 0;
        if (!Macht::ReadSafe(cls + Grimoire::OFF_UOBJECT_NAME, clsNameIdx)) continue;
        std::string metaClassName = Serie::GetString(clsNameIdx);
        if (!IsClassLikeMeta(metaClassName)) continue;
        if (!IsListedClassObject(metaClassName, Ubel::GetName(obj))) continue;   // [LISTCLASSES-METACLASS-CDO]

        if (!visitedClasses.insert(obj).second) continue;

        std::string classPath = Ubel::GetFullName(obj);
        if (gameOnly && IsEnginePackage(classPath)) continue;

        scannedClasses++;

        const ClassInfo& ci = Ubel::WalkClassEx(obj);
        if (ci.Fields.empty()) continue;

        // Per-field: check every query in one pass over the field list.
        for (const auto& field : ci.Fields) {
            // Lowercase property name once per field (not per-query).
            std::string lowerPropName = ToLower(field.Name);

            // Type filter — apply once per field, before the keyword loop,
            // because it's keyword-independent.
            if (!typeSet.empty()) {
                std::string lowerType = ToLower(field.TypeName);
                if (typeSet.find(lowerType) == typeSet.end()) continue;
            }

            // Defining-class lookup: cached across queries since the
            // (class, offset) pair determines the definition site
            // independently of which keyword caused the match.
            uintptr_t definingAddr = 0;
            bool definingResolved = false;

            for (auto& s : qs) {
                if (static_cast<int>(s.result.results.size()) >= maxResultsPerQuery) continue;
                if (lowerPropName.find(s.lowerQuery) == std::string::npos) continue;

                // Resolve defining class lazily — only the first matching
                // query in this field triggers the lookup.
                if (!definingResolved) {
                    FieldKey fk{ obj, field.Offset };
                    auto cacheIt = definingCache.find(fk);
                    if (cacheIt != definingCache.end()) {
                        definingAddr = cacheIt->second;
                    } else {
                        definingAddr = FindDefiningClass(obj, field.Offset);
                        definingCache[fk] = definingAddr;
                    }
                    if (!definingAddr) definingAddr = obj;
                    definingResolved = true;
                }

                // Per-query dedup: if this query already emitted a match
                // for the same (defining-class, name, offset), bump the
                // inheritor count instead of duplicating.
                DedupKey dk{ definingAddr, field.Name, field.Offset };
                auto dedupIt = s.dedup.find(dk);
                if (dedupIt != s.dedup.end()) {
                    auto& existing = s.result.results[dedupIt->second];
                    if (obj != definingAddr) existing.inheritedByCount++;
                    if (ci.PropertiesSize > existing.previewPropertiesSize) {
                        existing.previewClassAddr      = obj;
                        existing.previewPropertiesSize = ci.PropertiesSize;
                    }
                    continue;
                }

                // First-time match for this query — emit a new row.
                std::string definingName;
                std::string definingPath;
                if (definingAddr == obj) {
                    definingName = ci.Name;
                    definingPath = classPath;
                } else {
                    definingName = Ubel::GetName(definingAddr);
                    definingPath = Ubel::GetFullName(definingAddr);
                }

                PropertyMatch match;
                match.className   = definingName;
                match.classAddr   = definingAddr;
                match.classPath   = definingPath;
                match.superName   = SuperNameOf(definingAddr);
                match.propName    = field.Name;
                match.propType    = field.TypeName;
                match.propOffset  = field.Offset;
                match.propSize    = field.Size;
                match.arrayDim    = Ubel::FixedCount(field, ci.PropertiesSize);
                match.structType  = field.structType;
                match.innerType   = field.innerType;
                match.definingClassName = definingName;
                match.definingClassAddr = definingAddr;
                match.definingClassPath = definingPath;
                match.inheritedByCount  = definingAddr == obj ? 0 : 1;
                match.fieldAddr      = field.Address;
                match.propertyFlags  = field.PropertyFlags;
                match.boolFieldMask  = field.boolFieldMask;
                match.boolNative     = field.boolNative;
                match.keyType        = field.keyType;
                match.valueType      = field.valueType;
                match.previewClassAddr      = obj;
                match.previewPropertiesSize = ci.PropertiesSize;

                s.dedup[dk] = s.result.results.size();
                s.result.results.push_back(std::move(match));
            }
        }
    }

    // Phase 2 (preview resolution) is INTENTIONALLY SKIPPED in the
    // batch path. Interesting Properties — the primary consumer —
    // doesn't display previews; values are read on-demand when the user
    // opens a row in Live Walker. Skipping the second GObjects pass +
    // ResolvePropertyPreviews call buys us another big chunk of the
    // batch-vs-sequential speedup.
    //
    // If a future caller needs previews, add a branch on withPreviews
    // that mirrors the single-query Phase 2 — collect unique preview
    // classes across all queries, find one instance per class, resolve
    // previews per match.

    std::vector<PropertySearchResult> out;
    out.reserve(qs.size());
    for (auto& s : qs) {
        s.result.scannedObjects = walked;
        s.result.scannedClasses = scannedClasses;
        s.result.aborted   = batchAborted;
        // Per-query, not per-batch: the loop stops when EVERY query is full, so one
        // query can be capped while another is not.
        s.result.truncated = static_cast<int>(s.result.results.size()) >= maxResultsPerQuery;
        out.push_back(std::move(s.result));
    }

    int totalMatches = 0;
    for (const auto& r : out) totalMatches += static_cast<int>(r.results.size());
    Sein::Info("PIPE:search", "SearchPropertiesBatch: %d queries -> %d total matches from %d classes (scanned %d objects)",
                 static_cast<int>(queries.size()), totalMatches,
                 scannedClasses, walked);
    return out;
}

// === Batched class schema walk ===
//
// Pure pipe-amortisation helper: invokes Ubel::WalkClassEx once per
// input address and returns the results in the same order. Built as a
// trivial loop on top of the single-class function so each batch
// element is byte-identical to a single-call walk_class response —
// the safety guarantee that lets SdkExportService / DumpAllService
// switch from N round-trips to N/200 without risking dropped fields.
//
// Caller chunks the request (~200 addrs per call) to keep response
// payloads bounded and progress feedback live.
std::vector<ClassInfo> WalkClassesBatch(const std::vector<uintptr_t>& addrs)
{
    auto t0 = std::chrono::high_resolution_clock::now();
    std::vector<ClassInfo> out;
    out.reserve(addrs.size());

    int emptyCount = 0;
    size_t batchIdx = 0;
    for (uintptr_t addr : addrs) {
        // Cooperative cancel: a Full SDK dump can pass a large addr[] chunk and
        // each WalkClassEx is heavy. Bail if the client disconnected / shutting
        // down (NOT a time deadline — a long legitimate dump must run to end).
        if ((batchIdx++ & 0xFFF) == 0 && Tot::Requested()) {
            Sein::Warn("PIPE:walk", "WalkClassesBatch: aborted (client gone / shutdown)");
            break;  // return partial result
        }
        // ClassInfo lives at global scope (see Ubel.h), but the
        // WalkClassEx function lives inside namespace Ubel.
        const ClassInfo& ci = Ubel::WalkClassEx(addr);
        if (ci.Fields.empty()) ++emptyCount;
        out.push_back(std::move(ci));
    }

    auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
                       std::chrono::high_resolution_clock::now() - t0).count();
    Sein::Info("PIPE:walk", "WalkClassesBatch: %d addrs -> %d results (%d empty) in %lld ms",
               static_cast<int>(addrs.size()), static_cast<int>(out.size()),
               emptyCount, static_cast<long long>(elapsed));
    return out;
}

// --- Heuristic Scorer: auto-rank classes by RE interest ---

static int GetFieldTypeWeight(const std::string& typeName) {
    // High-value: game stats, collections
    if (typeName == "FloatProperty" || typeName == "DoubleProperty") return 3;
    if (typeName == "ArrayProperty") return 3;

    // Medium-value: integers, structs, object refs, maps/sets
    if (typeName == "IntProperty"   || typeName == "Int8Property"  ||
        typeName == "Int16Property" || typeName == "Int32Property" ||
        typeName == "Int64Property" || typeName == "UInt16Property"||
        typeName == "UInt32Property"|| typeName == "UInt64Property") return 2;
    if (typeName == "StructProperty") return 2;
    if (typeName == "ObjectProperty"     || typeName == "ClassProperty"      ||
        typeName == "WeakObjectProperty" || typeName == "LazyObjectProperty" ||
        typeName == "SoftObjectProperty" || typeName == "SoftClassProperty"  ||
        typeName == "InterfaceProperty"  || Ubel::IsAssetPtrProperty(typeName)) return 2;   // [UE4-ASSETPTR-PROPS]
    if (typeName == "MapProperty" || typeName == "SetProperty") return 2;

    // Low-value: enums, bools, strings, bytes
    if (typeName == "EnumProperty") return 1;
    if (typeName == "BoolProperty") return 1;
    if (typeName == "StrProperty"  || typeName == "TextProperty" ||
        typeName == "NameProperty" || typeName == "ByteProperty") return 1;

    return 1; // Unknown types get minimum weight
}

static int GetSuperClassBonus(const std::string& superName) {
    if (superName.empty()) return 0;

    // Convert to lowercase for case-insensitive matching
    std::string lower = superName;
    for (auto& c : lower) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));

    // The most specific first: "actorcomponent" holds "actor".
    if (lower.find("character") != std::string::npos || lower.find("pawn") != std::string::npos) return 20;
    if (lower.find("playercontroller") != std::string::npos ||
        lower.find("aicontroller")     != std::string::npos ||
        lower.find("controller")       != std::string::npos) return 15;
    if (lower.find("playerstate") != std::string::npos ||
        lower.find("gamestate")   != std::string::npos ||
        lower.find("gamemode")    != std::string::npos) return 15;
    if (lower.find("gameinstance") != std::string::npos) return 10;
    if (lower.find("actorcomponent") != std::string::npos ||
        lower.find("scenecomponent") != std::string::npos) return 8;
    if (lower.find("actor") != std::string::npos) return 10;
    if (lower.find("widget") != std::string::npos || lower.find("userwidget") != std::string::npos) return 5;
    if (lower.find("animinstance") != std::string::npos) return 5;
    if (lower.find("dataasset") != std::string::npos) return 5;

    return 0;
}

static int ComputeHeuristicScore(const ClassInfo& ci) {
    int score = 0;

    // Sum per-field type weights
    for (const auto& f : ci.Fields) {
        score += GetFieldTypeWeight(f.TypeName);
    }

    // Super class bonus
    score += GetSuperClassBonus(ci.SuperName);

    // Size bonus
    if (ci.PropertiesSize > 0x400)       score += 5;
    else if (ci.PropertiesSize > 0x100)  score += 3;
    else if (ci.PropertiesSize > 0)      score += 1;

    // Penalty for empty/abstract classes
    if (ci.Fields.empty()) score -= 5;

    return (score < 0) ? 0 : score;
}

// --- ListClasses ---

ClassListResult ListClasses(bool gameOnly, int maxResults) {
    ClassListResult result;

    std::unordered_set<uintptr_t> visitedClasses;

    int32_t count = GetCount();
    result.scannedObjects = count;

    // The walk is NOT bounded by the row cap: it runs to the end of GObjects so
    // `totalClasses` is the HONEST pool total, not a copy of the cap ([CLASSTOTAL]).
    // Only ROW materialization (the costly WalkClassEx + score + push) stops at the
    // cap; past it we still count each qualifying class — a handful of cheap reads
    // per object, the same per-object work EnumerateAllFunctions already does over the
    // whole pool. `truncated` keeps its exact meaning: the row list is a page, not the
    // pool.
    for (int32_t i = 0; i < count; ++i) {
        if ((i & 0xFFF) == 0 && Tot::Requested()) {
            Sein::Warn("PIPE:list", "ListClasses: aborted (client gone / shutdown)");
            break;  // return partial result
        }
        uintptr_t obj = GetByIndex(i);
        if (!obj) continue;

        // Identify class-like objects (UClass + BPGC variants); see
        // IsClassLikeMeta for the rationale on accepting more than just
        // "Class".
        uintptr_t cls = 0;
        if (!Macht::ReadSafe(obj + Grimoire::OFF_UOBJECT_CLASS, cls) || !cls) continue;

        uint32_t clsNameIdx = 0;
        if (!Macht::ReadSafe(cls + Grimoire::OFF_UOBJECT_NAME, clsNameIdx)) continue;

        std::string metaClassName = Serie::GetString(clsNameIdx);
        if (!IsClassLikeMeta(metaClassName)) continue;
        if (!IsListedClassObject(metaClassName, Ubel::GetName(obj))) continue;   // [LISTCLASSES-METACLASS-CDO]

        // Skip if already visited
        if (!visitedClasses.insert(obj).second) continue;

        // Get class path for game_only filter
        std::string classPath = Ubel::GetFullName(obj);
        if (gameOnly && IsEnginePackage(classPath)) continue;

        // Count EVERY qualifying class — this is the honest total, independent of the
        // row cap. The expensive per-class walk below is skipped once results fills.
        result.totalClasses++;

        // Row cap reached: keep counting classes (above) but stop building rows.
        // WalkClassEx / ComputeHeuristicScore / entry alloc are the costly parts, so
        // nothing heavy runs past the cap.
        if (static_cast<int>(result.results.size()) >= maxResults) continue;

        // Walk class to get property count and size
        const ClassInfo& ci = Ubel::WalkClassEx(obj);

        ClassListEntry entry;
        entry.className      = ci.Name;
        entry.classAddr      = obj;
        entry.classPath      = classPath;
        entry.superName      = ci.SuperName;
        entry.propertyCount  = static_cast<int32_t>(ci.Fields.size());
        entry.propertiesSize = ci.PropertiesSize;
        entry.heuristicScore = ComputeHeuristicScore(ci);
        result.results.push_back(std::move(entry));
    }

    // The walk counts every class, so a list that holds them all is known to be whole, at the cap or not.
    result.truncated = result.totalClasses > static_cast<int>(result.results.size());

    // Sort by heuristic score descending, then alphabetically for ties
    std::sort(result.results.begin(), result.results.end(),
        [](const ClassListEntry& a, const ClassListEntry& b) {
            if (a.heuristicScore != b.heuristicScore)
                return a.heuristicScore > b.heuristicScore;
            return a.className < b.className;
        });

    Sein::Info("PIPE:list", "ListClasses: %d rows of %d classes total (gameOnly=%d, scanned %d objects)%s",
                 static_cast<int>(result.results.size()), result.totalClasses, gameOnly ? 1 : 0,
                 result.scannedObjects,
                 result.truncated ? ", STOPPED at the result cap — more classes exist" : "");
    return result;
}

// === Class-noise auto-detect ===

bool ClassDerivesFromAny(uintptr_t classObj,
                         const std::unordered_set<std::string>& baseNames) {
    uintptr_t cls = classObj;
    for (int guard = 0; cls && guard < 64; ++guard) {   // bounded; super-chains are ~5-10 deep
        if (baseNames.count(Ubel::GetName(cls))) return true;
        uintptr_t super = 0;
        if (!Macht::ReadSafe(cls + static_cast<uintptr_t>(DynOff::USTRUCT_SUPER), super)
            || !super || super == cls)
            break;
        cls = super;
    }
    return false;
}

std::vector<NoiseClassVerdict> ClassifyNoiseClasses(const std::vector<std::string>& classNames) {
    // Pure-engine LEAF bases (shared with the snapshot source-level skip so both
    // surfaces agree on what counts as noise). See SnapshotEngineNoiseBases().
    const std::unordered_set<std::string>& kNoiseBases = SnapshotEngineNoiseBases();

    // Verdict slot per distinct requested name, preserving input order.
    std::vector<NoiseClassVerdict> out;
    std::unordered_map<std::string, size_t> indexByName;
    out.reserve(classNames.size());
    for (const auto& n : classNames) {
        if (n.empty() || indexByName.count(n)) continue;
        indexByName.emplace(n, out.size());
        NoiseClassVerdict v; v.className = n;
        out.push_back(std::move(v));
    }
    if (out.empty()) return out;

    // The histogram keys on the SHORT class name, so two distinct UClasses can
    // share one requested name across packages (a game class + an engine
    // namesake). Resolve CONSERVATIVELY: a name is noise only if EVERY UClass
    // with that name is noise — a single non-noise namesake spares it. This
    // upholds "never false-exclude a gameplay class" even on a short-name
    // collision (we'd rather miss hiding an engine namesake than hide a game
    // class). So we scan the WHOLE GObjects array (no first-wins early-out).
    std::vector<char> resolved(out.size(), 0);
    std::vector<char> allNoise(out.size(), 1);   // AND-accumulator across namesakes

    int32_t count = GetCount();
    for (int32_t i = 0; i < count; ++i) {
        if ((i & 0xFFF) == 0 && Tot::Requested()) break;
        uintptr_t obj = GetByIndex(i);
        if (!obj) continue;

        // Is obj a UClass? (metaclass-name gate, same as ListClasses.)
        uintptr_t metaCls = 0;
        if (!Macht::ReadSafe(obj + Grimoire::OFF_UOBJECT_CLASS, metaCls) || !metaCls) continue;
        uint32_t metaNameIdx = 0;
        if (!Macht::ReadSafe(metaCls + Grimoire::OFF_UOBJECT_NAME, metaNameIdx)) continue;
        if (!IsClassLikeMeta(Serie::GetString(metaNameIdx))) continue;

        auto it = indexByName.find(Ubel::GetName(obj));   // the class's own name
        if (it == indexByName.end()) continue;
        const size_t idx = it->second;

        bool thisNoise = false;
        std::string thisReason;
        if (IsEnginePackage(Ubel::GetFullName(obj))) {
            thisNoise = true;  thisReason = "engine package";
        } else if (ClassDerivesFromAny(obj, kNoiseBases)) {
            thisNoise = true;  thisReason = "engine base class";
        }

        resolved[idx] = 1;
        if (thisNoise) {
            if (out[idx].reason.empty()) out[idx].reason = thisReason;  // remember a rule label
        } else {
            allNoise[idx] = 0;   // a non-noise namesake spares the name
        }
    }

    int flagged = 0;
    for (size_t idx = 0; idx < out.size(); ++idx) {
        out[idx].isNoise = resolved[idx] && allNoise[idx];
        if (!out[idx].isNoise) out[idx].reason.clear();
        else ++flagged;
    }

    int resolvedCount = 0;
    for (char r : resolved) if (r) ++resolvedCount;
    Sein::Info("PIPE:noise", "ClassifyNoiseClasses: %d/%d names resolved, %d flagged noise",
               resolvedCount, static_cast<int>(out.size()), flagged);
    return out;
}

// --- EnumerateAllFunctions ---
//
// Mirrors the SearchProperties / ListClasses GObjects-walk pattern: scan
// every object, identify UClasses by metaclass-name, dedupe via a visited
// set, and flatten the per-class function list into a single result vector.
//
// Per-class cost is dominated by Ubel::WalkFunctions which walks the
// UField::Children chain (4096-iteration safety cap, 256-iteration param
// cap per function). On 1M-object games this typically takes 2-10s
// because the UFunction count per class is small (usually <50) and the
// per-class walk caches nothing — we pay the full O(F) per class.

// One list_all_functions row from a function WalkFunctions read, its parameter chain included. Separate so
// dll_core_test can pin the row without a pool of classes.
static AllFunctionEntry FunctionEntryFor(const ClassInfo& ci, uintptr_t classAddr, const std::string& classPath,
                                         const FunctionInfo& f) {
    AllFunctionEntry entry;
    entry.className     = ci.Name;
    entry.classAddr     = classAddr;
    entry.superName     = ci.SuperName;
    entry.classPath     = classPath;
    entry.funcName      = f.name;
    entry.funcAddr      = f.address;
    entry.functionFlags = f.functionFlags;
    entry.numParms      = f.numParms;
    entry.parmsSize     = f.parmsSize;
    entry.bufferBytes   = Ubel::ParamBufferSize(f);
    return entry;
}

AllFunctionsResult EnumerateAllFunctions(bool gameOnly, int maxEntries) {
    AllFunctionsResult result;

    std::unordered_set<uintptr_t> visitedClasses;

    int32_t count = GetCount();
    result.scannedObjects = count;

    for (int32_t i = 0; i < count; ++i) {
        if ((i & 0xFFF) == 0 && Tot::Requested()) {
            Sein::Warn("PIPE:list", "EnumerateAllFunctions: aborted (client gone / shutdown)");
            result.aborted = true;
            break;  // return partial result
        }
        if (static_cast<int>(result.entries.size()) >= maxEntries) { result.truncated = true; break; }

        uintptr_t obj = GetByIndex(i);
        if (!obj) continue;

        // Identify class-like object (UClass + BPGC variants) via
        // IsClassLikeMeta — same helper SearchProperties + ListClasses use.
        uintptr_t cls = 0;
        if (!Macht::ReadSafe(obj + Grimoire::OFF_UOBJECT_CLASS, cls) || !cls) continue;

        uint32_t clsNameIdx = 0;
        if (!Macht::ReadSafe(cls + Grimoire::OFF_UOBJECT_NAME, clsNameIdx)) continue;

        std::string metaClassName = Serie::GetString(clsNameIdx);
        if (!IsClassLikeMeta(metaClassName)) continue;
        if (!IsListedClassObject(metaClassName, Ubel::GetName(obj))) continue;   // [LISTCLASSES-METACLASS-CDO]

        // Skip duplicates (same UClass can be referenced from multiple GObjects slots
        // when CDOs or hot-reload artefacts keep stale handles around).
        if (!visitedClasses.insert(obj).second) continue;

        std::string classPath = Ubel::GetFullName(obj);
        if (gameOnly && IsEnginePackage(classPath)) continue;

        result.scannedClasses++;

        // Walk class metadata + functions. WalkClassEx is needed for SuperName
        // (used by the UI's class-keyword scoring). It also walks fields, which
        // is wasted work here, but the alternative (a Functions-only walker)
        // would mean a parallel reader path -- not worth the maintenance burden
        // for the typical perf budget.
        const ClassInfo& ci = Ubel::WalkClassEx(obj);
        std::vector<FunctionInfo> funcs = Ubel::WalkFunctions(obj);

        for (const auto& f : funcs) {
            if (static_cast<int>(result.entries.size()) >= maxEntries) { result.truncated = true; break; }
            result.entries.push_back(FunctionEntryFor(ci, obj, classPath, f));
            result.totalFunctions++;
        }
    }

    // A lone "from %d classes" reads as PROVENANCE while it is the EXAMINED count, which
    // overstates coverage wherever many examined classes produce no row. Both numbers
    // appear, each labelled with the question it answers. (FUNCDENOM-2026-08-26)
    //
    // ⚠ APPEND-ONLY on the format string. Nothing in dll/src carries
    // _Printf_format_string_ or __attribute__((format)), so MSVC diagnoses no
    // format/argument mismatch anywhere here and the args land in vsnprintf inside
    // Sein. Reordering the trailing %s%s against an int is an access violation on
    // the pipe worker, inside a shipping game.
    const int contributed = CountContributingClasses(result.entries);
    Sein::Info("PIPE:list",
        "EnumerateAllFunctions: %d entries, %d classes EXAMINED "
        "(gameOnly=%d, scanned %d objects, total funcs %d%s%s); "
        "%d of them contributed >=1 entry",
        static_cast<int>(result.entries.size()), result.scannedClasses,
        gameOnly ? 1 : 0, result.scannedObjects, result.totalFunctions,
        result.truncated ? ", TRUNCATED at cap" : "",
        result.aborted ? ", ABORTED" : "",
        contributed);
    return result;
}

// A function's bytecode, UStruct::Script { Data*, Num, Max }.
enum class ScriptRead {
    None,         // no bytecode: an empty header
    BadHeader,    // one that did not read or cannot be right: a wrong USTRUCT_SCRIPT, or an object that is gone
    Unreadable,   // a plausible header whose buffer did not read: a freed one, or a wrong USTRUCT_SCRIPT
    Read,
};
// `out` is as long as the header says, for the last two.
static ScriptRead ReadScript(uintptr_t funcAddr, std::vector<uint8_t>& out) {
    uintptr_t data = 0;
    int32_t num = 0;
    if (!Macht::ReadSafe(funcAddr + DynOff::USTRUCT_SCRIPT, data)
        || !Macht::ReadSafe(funcAddr + DynOff::USTRUCT_SCRIPT + 0x08, num)) return ScriptRead::BadHeader;
    if (num == 0) return ScriptRead::None;
    if (!data || num < 0 || num > (1 << 22)) return ScriptRead::BadHeader;
    out.resize(static_cast<size_t>(num));
    return Macht::ReadBytesSafe(data, out.data(), out.size()) ? ScriptRead::Read : ScriptRead::Unreadable;
}

// A name in the bytecode (FScriptName: the index, the index it is shown with, the number), as the engine shows it.
static std::string ScriptNameText(const uint8_t* scriptName) {
    int32_t index = 0, shown = 0, number = 0;
    memcpy(&index, scriptName, 4);
    memcpy(&shown, scriptName + 4, 4);
    memcpy(&number, scriptName + 8, 4);
    return Serie::GetString(Serie::TextIndex(index, shown), number);
}

// --- Blueprint ubergraph entry-offset table ---
//
// Every BP event compiles into the single ExecuteUbergraph_<BP> function; each
// event's stub UFunction calls it with an int "entry offset" into the bytecode:
//   EX_(Local)FinalFunction <ExecuteUbergraph* 8B> EX_IntConst <entryOffset 4B> ...
// or, in a UE 4.18 game, by the function's name:
//   EX_(Local)VirtualFunction <FScriptName 12B> EX_IntConst <entryOffset 4B> ...
// We anchor on the ubergraph function's ADDRESS or NAME and verify the opcode before it
// and the EX_IntConst after it, then read the entry offset. Returns (entryOffset, eventName)
// sorted ascending.
static std::vector<std::pair<int32_t, std::string>>
BuildUbergraphEntryTable(uintptr_t classAddr, uintptr_t ubergraphAddr) {
    std::vector<std::pair<int32_t, std::string>> table;
    if (!classAddr || !ubergraphAddr) return table;

    uint8_t anchor[8];
    memcpy(anchor, &ubergraphAddr, sizeof(anchor));
    const std::string graphName = Ubel::GetName(ubergraphAddr);
    int32_t graphIndex = 0;
    const bool named = !graphName.empty() && Macht::ReadSafe(ubergraphAddr + Grimoire::OFF_UOBJECT_NAME, graphIndex);

    std::vector<FunctionInfo> funcs = Ubel::WalkFunctions(classAddr);
    std::vector<uint8_t> buf;
    for (const auto& fi : funcs) {
        if (fi.address == ubergraphAddr) continue;  // skip the ubergraph itself
        if (ReadScript(fi.address, buf) != ScriptRead::Read) continue;
        const int32_t scriptNum = static_cast<int32_t>(buf.size());

        // p starts at 1 so buf[p-1] (the call opcode) is valid; need ptr(8) +
        // EX_IntConst(1) + int32(4) to follow.
        for (int32_t p = 1; p + 8 + 1 + 4 <= scriptNum; ++p) {
            const uint8_t op = buf[p - 1];
            int32_t arg = 0;   // where the call's first argument starts
            if (op == Phrase::OpLocalFinalFunction || op == Phrase::OpFinalFunction) {
                if (memcmp(buf.data() + p, anchor, 8) != 0) continue;
                arg = p + 8;
            } else if (named && (op == Phrase::OpLocalVirtualFunction || op == Phrase::OpVirtualFunction)) {
                arg = p + Phrase::kScriptNameBytes;
                if (arg + 1 + 4 > scriptNum || memcmp(buf.data() + p, &graphIndex, 4) != 0
                    || ScriptNameText(buf.data() + p) != graphName) continue;
            } else continue;
            if (buf[arg] != Phrase::OpIntConst) continue;
            int32_t entryOffset = 0;
            memcpy(&entryOffset, buf.data() + arg + 1, 4);
            table.emplace_back(entryOffset, fi.name);
            break;  // one ubergraph entry per stub
        }
    }
    std::sort(table.begin(), table.end(),
              [](const std::pair<int32_t, std::string>& a,
                 const std::pair<int32_t, std::string>& b) { return a.first < b.first; });
    return table;
}

// The events of an ubergraph that can get to any of these offsets in its bytecode, comma-joined. Followed along the
// jumps from each event's entry when the script is decoded; else the event that starts nearest before an offset.
static std::string EventsReaching(uintptr_t classAddr, uintptr_t ubergraphAddr, const std::vector<int32_t>& offsets) {
    const auto table = BuildUbergraphEntryTable(classAddr, ubergraphAddr);
    std::vector<uint8_t> buf;
    if (table.empty() || ReadScript(ubergraphAddr, buf) != ScriptRead::Read) return "";
    const Phrase::Script script = Phrase::Decode(std::move(buf), Phrase::Format::For(g_cachedUEVersion));

    bool followed = script.Sound();
    std::set<std::string> events;
    for (const auto& [entry, name] : table) {
        const std::vector<bool> reached = followed ? Phrase::Reached(script, entry) : std::vector<bool>();
        if (reached.empty()) { followed = false; break; }
        for (int32_t off : offsets)
            if (const int32_t i = script.StatementHolding(off); i >= 0 && reached[i]) events.insert(name);
    }
    if (!followed) {
        events.clear();
        for (int32_t off : offsets) {
            const std::string* best = nullptr;
            for (const auto& e : table) {
                if (e.first <= off) best = &e.second; else break;  // sorted ascending
            }
            if (best) events.insert(*best);
        }
    }
    std::string joined;
    for (const auto& e : events) joined += (joined.empty() ? "" : ", ") + e;
    return joined;
}

// Read/write: is the FProperty reference at byte offset p (its pointer
// position; the variable opcode sits at p-1) the DESTINATION of an assignment?
// Detects the common direct forms (opcode values from UE EExprToken):
//   EX_LetBool(0x14)/MulticastDelegate(0x43)/Delegate(0x44)/Obj(0x5F)/WeakObjPtr(0x60)
//                                  [LetOp][varOp][ptr]
//   EX_Let(0x0F)                   [0x0F][propptr 8B][varOp][ptr]
//   EX_LetValueOnPersistentFrame(0x64)  [0x64][ptr]  (property read directly = dest)
// For a script Phrase could not decode. Best-effort: a write whose LHS is wrapped (EX_Context / EX_StructMemberContext /
// EX_ArrayGetByRef — i.e. Other.Field = x, self.Struct.Member = x, Arr[i] = x) is
// NOT detected and falls through as a read. The address-shape check on EX_Let's
// property slot keeps false positives near zero.
static bool IsWriteContext(const uint8_t* buf, int32_t p) {
    if (p < 1) return false;
    uint8_t op = buf[p - 1];
    if (op == 0x64) return true;  // EX_LetValueOnPersistentFrame (property = destination)
    // Destination must be a variable-access opcode:
    //   EX_LocalVariable/InstanceVariable/DefaultVariable/LocalOutVariable/ClassSparseDataVariable
    if (op != 0x00 && op != 0x01 && op != 0x02 && op != 0x48 && op != 0x6C)
        return false;
    if (p >= 2) {
        uint8_t b = buf[p - 2];  // LetX forms with no property slot
        if (b == 0x14 || b == 0x43 || b == 0x44 || b == 0x5F || b == 0x60) return true;
    }
    if (p >= 10 && buf[p - 10] == 0x0F) {  // EX_Let: opcode + 8B property + varOp + ptr
        uintptr_t prop = 0;
        memcpy(&prop, buf + p - 9, sizeof(prop));
        if (LooksLikeHeapPtr(prop)) return true;
    }
    return false;
}

// Does the property pointer at byte offset p only say what follows is about, rather than access it?
//   EX_Let(0x0F)                   [0x0F][ptr][varOp][ptr]: the destination's property, then the destination
//   EX_Context(0x19/0x1A/0x12)     [...][skip offset 4B][ptr][varOp][ptr]: the result's property, then the field
// The skip offset's last byte reads as EX_LocalVariable, so the opcode before p does not tell a context's pointer
// from an access. What follows does: one property is not both a local and a member, while `x + x` repeats the opcode.
static bool IsPropertyMetadata(const uint8_t* buf, int32_t num, int32_t p) {
    if (p < 1) return false;
    if (buf[p - 1] == 0x0F) return true;
    if (p + 8 + 1 + 8 > num) return false;
    const uint8_t next = buf[p + 8];
    if (next != 0x00 && next != 0x01 && next != 0x02 && next != 0x48 && next != 0x6C) return false;
    return next != buf[p - 1] && memcmp(buf + p, buf + p + 9, 8) == 0;
}

// The functions a class answers to, by name, as UClass::FindFunctionByName finds them: its own and those it derives, the
// most derived of a name, and then those of the interfaces they implement. Read at the first question. The interfaces
// are left out until Ubel::ClassInterfacesMeasured() has been asked: that can walk GObjects, which a scan's worker must not.
class OwnFunctions {
public:
    explicit OwnFunctions(uintptr_t cls) : cls_(cls) {}
    uintptr_t Find(const std::string& name) {
        if (cls_) {
            const std::vector<uintptr_t> chain = AddChain(cls_);
            cls_ = 0;
            if (DynOff::UCLASS_INTERFACES.load(std::memory_order_acquire) > 0)
                for (uintptr_t c : chain)
                    for (const Ubel::ImplementedInterface& i : Ubel::ClassInterfaces(c)) AddChain(i.cls);
        }
        const auto it = byName_.find(Key(name));
        return it == byName_.end() ? 0 : it->second;
    }

private:
    std::vector<uintptr_t> AddChain(uintptr_t cls) {
        constexpr size_t kMaxSupers = 64;
        std::vector<uintptr_t> chain;
        while (cls && chain.size() < kMaxSupers) {
            chain.push_back(cls);
            for (auto& [name, func] : Ubel::DeclaredFunctions(cls)) byName_.emplace(Key(std::move(name)), func);
            uintptr_t super = 0;
            Macht::ReadSafe(cls + DynOff::USTRUCT_SUPER, super);
            cls = super == cls ? 0 : super;
        }
        return chain;
    }
    static std::string Key(std::string name) {   // a name's case is not part of it
        for (char& c : name) if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
        return name;
    }
    uintptr_t cls_;
    std::unordered_map<std::string, uintptr_t> byName_;
};

// Does the function a field is handed to assign it? One per thread: it remembers every function it has looked into.
//
// A native function's parameters say. A Blueprint function's do not: each of its array inputs is a reference that is not
// constant, whether or not it is changed. Its statements say: it assigns the parameter, or hands it on to one that does.
// What cannot be found out is no write: a call by name on an object of no known class, a Blueprint interface's function,
// a body that does not decode. A call by name is taken for the function its object's declared class has; an override of it
// in a class below can do something else.
class AssignedArguments {
public:
    // `self` is the class the script's function is declared in.
    bool Writes(const Phrase::Script& script, const Phrase::PropertyUse& use, uintptr_t self) {
        if (use.write) return true;
        return use.call >= 0 && Assigns({ Callee(script, use, self), use.arg });
    }

private:
    struct Argument {
        uintptr_t func = 0;
        int32_t   index = 0;
        bool operator<(const Argument& o) const { return func != o.func ? func < o.func : index < o.index; }
    };
    struct Parameter {
        bool                  assigned = false;
        std::vector<Argument> handedTo;
    };

    // Functions can call each other in a ring, so this follows where the argument goes and asks each place once.
    bool Assigns(const Argument& first) {
        constexpr size_t kMaxPlaces = 256;   // far more than any chain of calls hands one value through
        std::set<Argument> seen{ first };
        std::vector<Argument> open{ first };
        while (!open.empty() && !Tot::Requested()) {
            const Argument at = open.back();
            open.pop_back();
            const std::vector<Parameter>& params = Parameters(at.func);
            if (at.index < 0 || static_cast<size_t>(at.index) >= params.size()) continue;   // a variadic function's extra one
            const Parameter& p = params[at.index];
            if (p.assigned) return true;
            for (const Argument& next : p.handedTo)
                if (seen.size() < kMaxPlaces && seen.insert(next).second) open.push_back(next);
        }
        return false;
    }

    const std::vector<Parameter>& Parameters(uintptr_t func) {
        const auto [it, isNew] = functions_.try_emplace(func);
        std::vector<Ubel::FunctionArg> args;
        if (!isNew || !LooksLikeHeapPtr(func) || !Ubel::ReadArguments(func, args)) return it->second;
        std::vector<Parameter>& params = it->second;
        params.resize(args.size());
        const uintptr_t owner = Ubel::GetOuter(func);
        if (Ubel::IsNativeClass(owner)) {
            const std::string name = Ubel::GetName(func), cls = Ubel::GetName(owner);
            const bool drawsFromStream = name != Grimoire::RANDOM_STREAM_READER || cls != Grimoire::RANDOM_STREAM_READER_CLASS;
            for (size_t i = 0; i < args.size(); ++i)
                params[i].assigned = args[i].IsOut()
                    && (!args[i].IsConst() || (drawsFromStream && Ubel::IsRandomStream(args[i].prop)));
            for (const auto& w : Grimoire::CONST_ARGUMENT_WRITERS)
                if (w.function == name && w.ownerClass == cls && static_cast<size_t>(w.argument) < params.size())
                    params[w.argument].assigned = true;
            return params;
        }
        bool any = false;
        for (size_t i = 0; i < args.size(); ++i) {
            params[i].assigned = args[i].IsOut() && !args[i].IsReference() && !args[i].IsConst();   // a result
            any |= args[i].IsReference();
        }
        std::vector<uint8_t> bytes;
        if (!any || ReadScript(func, bytes) != ScriptRead::Read) return params;
        const Phrase::Script script = Phrase::Decode(std::move(bytes), Phrase::Format::For(g_cachedUEVersion));
        if (!script.Sound()) return params;
        for (const Phrase::PropertyUse& u : Phrase::PropertyUses(script))
            for (size_t i = 0; i < args.size(); ++i) {
                if (args[i].prop != u.prop || !args[i].IsReference()) continue;
                if (u.write) params[i].assigned = true;
                else if (u.call >= 0) params[i].handedTo.push_back({ Callee(script, u, owner), u.arg });
            }
        return params;
    }

    uintptr_t Callee(const Phrase::Script& s, const Phrase::PropertyUse& use, uintptr_t self) {
        const Phrase::Node& call = s.nodes[use.call];
        if (call.op != Phrase::OpVirtualFunction && call.op != Phrase::OpLocalVirtualFunction)
            return static_cast<uintptr_t>(call.ptr);
        const uintptr_t cls = use.on < 0 ? self : ClassOf(s, use.on, self);
        return cls ? classes_.try_emplace(cls, cls).first->second.Find(ScriptNameText(s.bytes.data() + call.data)) : 0;
    }

    // The class an object expression is declared to be of: where the compiler looked the called name up.
    static uintptr_t ClassOf(const Phrase::Script& s, int32_t index, uintptr_t self) {
        const Phrase::Node& n = s.nodes[index];
        uintptr_t cls = 0;
        switch (n.op) {
        case Phrase::OpSelf: return self;
        case Phrase::OpObjectConst:
            return LooksLikeHeapPtr(static_cast<uintptr_t>(n.ptr))
                && Macht::ReadSafe(static_cast<uintptr_t>(n.ptr) + Grimoire::OFF_UOBJECT_CLASS, cls) ? cls : 0;
        case Phrase::OpDynamicCast: case Phrase::OpObjToInterfaceCast: case Phrase::OpCrossInterfaceCast:
        case Phrase::OpInterfaceToObjCast:
            return static_cast<uintptr_t>(n.ptr);
        case Phrase::OpInterfaceContext: return n.first >= 0 ? ClassOf(s, n.first, self) : 0;
        default: return Ubel::DeclaredClassOf(PlaceOf(s, index));
        }
    }

    // The property that describes the value at a place: a variable, a struct's member, an array's element.
    static uintptr_t PlaceOf(const Phrase::Script& s, int32_t index) {
        const Phrase::Node& n = s.nodes[index];
        uintptr_t prop = 0;
        switch (n.op) {
        case Phrase::OpLocalVariable: case Phrase::OpInstanceVariable: case Phrase::OpDefaultVariable:
        case Phrase::OpLocalOutVariable: case Phrase::OpClassSparseDataVariable: case Phrase::OpStructMemberContext:
            prop = static_cast<uintptr_t>(n.ptr);
            break;
        case Phrase::OpContext: case Phrase::OpContextFailSilent: case Phrase::OpClassContext:
            return n.first >= 0 && s.nodes[n.first].next >= 0 ? PlaceOf(s, s.nodes[n.first].next) : 0;
        case Phrase::OpArrayGetByRef:
            prop = n.first >= 0 ? Ubel::ElementPropertyOf(PlaceOf(s, n.first)) : 0;
            break;
        default: break;
        }
        return LooksLikeHeapPtr(prop) ? prop : 0;
    }

    std::unordered_map<uintptr_t, std::vector<Parameter>> functions_;   // a function's parameters, without its return value
    std::unordered_map<uintptr_t, OwnFunctions>           classes_;
};

// --- FindPropertyXrefs: Kismet bytecode static cross-reference (Path 1) ---
//
// Walk GObjects; for every UFunction, read UStruct::Script and byte-scan the
// bytecode for the 8-byte little-endian `propAddr`. The variable-access opcodes
// embed the live FProperty* directly, so any function that references the field
// contains its pointer in the script buffer. Parallelised over GObjects index
// ranges via ParallelGObjectsScan (Ubel name/outer caches are mutex-guarded).
PropertyXrefResult FindPropertyXrefs(uintptr_t propAddr, bool gameOnly,
                                     int32_t maxResults) {
    PropertyXrefResult out;
    if (!propAddr || !s_arrayAddr) return out;
    if (maxResults <= 0) maxResults = 200;

    int32_t count = GetCount();
    if (count <= 0) return out;
    out.stats.objectsTotal = count;

    LOG_INFO("FindPropertyXrefs: scanning %d objects for xrefs to FProperty 0x%llX (gameOnly=%d)",
             count, static_cast<unsigned long long>(propAddr), gameOnly ? 1 : 0);

    // Target pointer as 8 little-endian bytes for the memcmp window.
    uint8_t needle[8];
    memcpy(needle, &propAddr, sizeof(needle));

    constexpr int kDeadlineMs = 30000;
    auto t0 = std::chrono::steady_clock::now();

    struct ThreadResult {
        std::vector<PropertyXref> xrefs;
        int32_t funcsScanned    = 0;
        int32_t funcsWithScript = 0;
    };

    Ubel::ClassInterfacesMeasured();   // for OwnFunctions on the workers
    auto scan = ParallelGObjectsScan<ThreadResult>(count,
        [&](ThreadResult& tr, int32_t beginIdx, int32_t endIdx,
            std::atomic<bool>& deadlineHit) {

        std::vector<uint8_t> buf;    // reused across functions (keeps capacity)
        std::vector<int32_t> offs;   // match byte offsets within this Script
        AssignedArguments assigned;

        for (int32_t i = beginIdx;
             i < endIdx && static_cast<int>(tr.xrefs.size()) < maxResults; ++i) {
            // Chunk-relative stride so the deadline / sibling check fires from
            // this chunk's first iteration (mirrors FindReferencesToUObject).
            if (((i - beginIdx) & 0x3FF) == 0) {
                if (deadlineHit.load(std::memory_order_relaxed)) return;
                // Serial path has no cancel-watcher thread — poll Tot here too.
                if (Tot::Requested()) { deadlineHit.store(true, std::memory_order_relaxed); return; }
                auto dt = std::chrono::duration_cast<std::chrono::milliseconds>(
                              std::chrono::steady_clock::now() - t0).count();
                if (dt > kDeadlineMs) {
                    deadlineHit.store(true, std::memory_order_relaxed);
                    return;
                }
            }

            uintptr_t obj = GetByIndex(i);
            if (!obj) continue;

            // UFunction? Its UClass name is "Function".
            uintptr_t cls = 0;
            if (!Macht::ReadSafe(obj + Grimoire::OFF_UOBJECT_CLASS, cls) || !cls) continue;
            uint32_t clsNameIdx = 0;
            if (!Macht::ReadSafe(cls + Grimoire::OFF_UOBJECT_NAME, clsNameIdx)) continue;
            if (Serie::GetString(clsNameIdx) != "Function") continue;
            tr.funcsScanned++;

            const ScriptRead read = ReadScript(obj, buf);
            if (read == ScriptRead::None || read == ScriptRead::BadHeader) continue;
            tr.funcsWithScript++;
            if (read != ScriptRead::Read) continue;
            const int32_t scriptNum = static_cast<int32_t>(buf.size());

            // Byte-scan for the (UNALIGNED) pointer value: it picks the functions worth decoding.

            offs.clear();
            int32_t writeCount = 0;
            int32_t metadataAt = -1;
            for (int32_t p = 0; p + 8 <= scriptNum; ++p) {
                if (memcmp(buf.data() + p, needle, 8) != 0) continue;
                if (IsPropertyMetadata(buf.data(), scriptNum, p)) {
                    if (metadataAt < 0) metadataAt = p;
                    continue;
                }
                offs.push_back(p);
                if (IsWriteContext(buf.data(), p)) writeCount++;
            }
            if (offs.empty() && metadataAt >= 0) offs.push_back(metadataAt);  // named, by an access of no known form
            if (offs.empty()) continue;
            uint8_t precByte = (offs[0] > 0) ? buf[offs[0] - 1] : 0xFF;  // classify first hit

            // Owning class = UFunction's Outer. Apply gameOnly on its path.
            uintptr_t owner = Ubel::GetOuter(obj);
            if (gameOnly && owner && IsEnginePackage(Ubel::GetFullName(owner))) continue;

            // The bytes say that the pointer is in there; the statements, what is done with it.
            const Phrase::Script script = Phrase::Decode(buf, Phrase::Format::For(g_cachedUEVersion));
            if (script.Sound()) {
                const auto named = std::find_if(script.nodes.begin(), script.nodes.end(),
                                                [&](const Phrase::Node& n) { return n.ptr == propAddr; });
                if (named == script.nodes.end()) continue;   // the same eight bytes across two operands
                offs.clear();
                writeCount = 0;
                precByte = 0xFF;
                for (const Phrase::PropertyUse& u : Phrase::PropertyUses(script)) {
                    if (u.prop != propAddr) continue;
                    if (offs.empty()) precByte = u.op;
                    offs.push_back(u.at);
                    if (assigned.Writes(script, u, owner)) writeCount++;
                }
                if (offs.empty()) offs.push_back(named->at);   // named, and not accessed: a call's result goes there
            }

            std::string funcName = Ubel::GetName(obj);

            PropertyXref x;
            x.funcAddr       = obj;
            x.funcName       = funcName;
            x.funcFullName   = Ubel::GetFullName(obj);
            x.ownerClassAddr = owner;
            x.ownerClassName = owner ? Ubel::GetName(owner) : "";
            x.occurrences    = static_cast<int32_t>(offs.size());
            x.writeCount     = writeCount;
            x.kind = (precByte == 0x01) ? "instance"
                   : (precByte == 0x00) ? "local" : "ref";
            // Retain match offsets only for ubergraph hits (attributed to
            // events in a serial post-pass). funcName.rfind(prefix,0)==0 = starts_with.
            if (funcName.rfind("ExecuteUbergraph", 0) == 0)
                x.ubergraphOffsets = offs;  // copied (offs is reused next iter)
            tr.xrefs.push_back(std::move(x));
        }
    });

    // [W3-XREF-CAP] Asked BEFORE ConcatTruncate, which moves the elements out.
    out.stats.capHit = MergedScanCapHit(scan.perThread, &ThreadResult::xrefs, maxResults);
    out.stats.cap    = maxResults;
    out.xrefs = ConcatTruncate(scan.perThread, &ThreadResult::xrefs, maxResults);
    for (auto& tr : scan.perThread) {
        out.stats.functionsScanned    += tr.funcsScanned;
        out.stats.functionsWithScript += tr.funcsWithScript;
    }

    // Which events the ubergraph hits belong to (serial: it walks the class's other functions).
    for (auto& x : out.xrefs) {
        if (x.ubergraphOffsets.empty()) continue;
        x.eventName = EventsReaching(x.ownerClassAddr, x.funcAddr, x.ubergraphOffsets);
        x.ubergraphOffsets.clear();  // transient
    }
    out.stats.deadlineHit = scan.incomplete();
    out.stats.durationMs  = std::chrono::duration_cast<std::chrono::milliseconds>(
                                std::chrono::steady_clock::now() - t0).count();

    LOG_INFO("FindPropertyXrefs: %zu xrefs (scanned %d functions, %d with script, %lldms%s)",
             out.xrefs.size(), out.stats.functionsScanned, out.stats.functionsWithScript,
             static_cast<long long>(out.stats.durationMs),
             out.stats.deadlineHit ? ", DEADLINE" : "");
    return out;
}

// --- FindFunctionsByClassParam: reflection xref (class as parameter) ---------
//
// The target UClass*/UScriptStruct* a Struct/Object-family FProperty (or UE4
// UProperty) param points at, via its subclass-extension slot; 0 otherwise.
// Mirrors the param-type enrichment in Ubel::WalkFunctions.
static uintptr_t ParamTargetType(uintptr_t fieldAddr) {
    std::string pName, pType;
    if (!Ubel::ResolvePropertyNameType(fieldAddr, pName, pType)) return 0;
    const bool classBearing =
        pType == "StructProperty"     || pType == "ObjectProperty"     ||
        pType == "ClassProperty"      || pType == "WeakObjectProperty" ||
        pType == "SoftObjectProperty" || pType == "SoftClassProperty"  ||
        pType == "InterfaceProperty"  || pType == "LazyObjectProperty" ||
        Ubel::IsAssetPtrProperty(pType);   // [UE4-ASSETPTR-PROPS] a UObjectPropertyBase, PropertyClass in the slot
    if (!classBearing) return 0;
    // FStructProperty::Struct and FObjectPropertyBase::PropertyClass share the
    // FProperty subclass-extension slot. UE4 (<4.25) UProperty puts them at the start Genau
    // derived behind Offset_Internal -- +0x28 on 4.11-4.17, +0x2C from 4.18 -- the same
    // DynOff::UPropertySubclassStart WalkFunctions uses; a flat +0x2C would match no
    // 4.11-4.17 param ([A2-UFUNC-TAIL-4X]).
    const int slot = DynOff::bUseFProperty
        ? DynOff::FSTRUCTPROP_STRUCT
        : DynOff::UPropertySubclassStart(::g_cachedUEVersion);
    uintptr_t target = 0;
    Macht::ReadSafe(fieldAddr + slot, target);
    return target;
}

// Count `func`'s params whose declared type pointer == targetClass; set
// hasReturnMatch if any matched param is the return value. Walks the function's
// own FProperty (USTRUCT_CHILDPROPS) or UE4 UProperty (USTRUCT_CHILDREN) chain
// exactly as Ubel::WalkFunctions does. Only CPF_Parm entries count: a Blueprint
// function's chain holds its locals after the parameters, and a local typed with
// the class (a cast node's output) is not the function taking it
// ([FUNCPARM-CONSUMERS]).
static int32_t CountClassParams(uintptr_t func, uintptr_t targetClass,
                                bool& hasReturnMatch) {
    constexpr uint64_t CPF_Parm       = 0x0080;
    constexpr uint64_t CPF_ReturnParm = 0x0400;
    hasReturnMatch = false;
    const bool fprop = DynOff::bUseFProperty;
    uintptr_t chain = 0;
    const int chainOff = fprop ? DynOff::USTRUCT_CHILDPROPS : DynOff::USTRUCT_CHILDREN;
    if (!Macht::ReadSafe(func + chainOff, chain) || !chain) return 0;
    uintptr_t cur = fprop ? DynOff::StripFFieldTag(chain) : chain;
    int32_t matches = 0, limit = 256;
    std::unordered_set<uintptr_t> seen;
    while (cur != 0 && limit-- > 0) {
        if (!seen.insert(cur).second) break;
        if (fprop && DynOff::IsFFieldVariantUObject(cur)) break;

        if (ParamTargetType(cur) == targetClass) {   // targetClass != 0 (caller-checked)
            uint64_t flags = 0;
            const int flagsOff = fprop ? DynOff::FPROPERTY_FLAGS : DynOff::UPROPERTY_FLAGS;
            Macht::ReadSafe(cur + flagsOff, flags);
            if (flags & CPF_Parm) {
                matches++;
                if (flags & CPF_ReturnParm) hasReturnMatch = true;
            }
        }
        uintptr_t next = 0;
        const int nextOff = fprop ? DynOff::FFIELD_NEXT : DynOff::UFIELD_NEXT;
        if (!Macht::ReadSafe(cur + nextOff, next)) break;
        cur = fprop ? DynOff::StripFFieldTag(next) : next;
    }
    return matches;
}

// See Aura.h: which UFunctions take `classAddr` as a direct param/return. Same
// parallel-GObjects scaffolding as FindPropertyXrefs, but the per-function inner
// step is a reflection param-chain walk instead of a bytecode byte-scan — so it
// catches native functions too.
PropertyXrefResult FindFunctionsByClassParam(uintptr_t classAddr, bool gameOnly,
                                             int32_t maxResults) {
    PropertyXrefResult out;
    if (!classAddr || !s_arrayAddr) return out;
    if (maxResults <= 0) maxResults = 200;

    // ParamTargetType reads the FProperty subclass-extension slot
    // (DynOff::FSTRUCTPROP_STRUCT / UProperty +0x2C), which is only an ESTIMATE
    // until Ubel::CorrectSubclassOffsets fine-tunes it — and that runs lazily,
    // inside WalkClassEx/WalkInstance only (never at init). Force one calibrating
    // walk of the target class up front so a COLD scan (before any Class Struct /
    // Live Walker walk) reads the correct slot on shifted-layout games (UE5.7+).
    // Idempotent + per-class cached → a no-op once warm. (Calibration keys off a
    // StructProperty in the class hierarchy; near-universal for gameplay classes.)
    Ubel::WalkClassEx(classAddr);

    int32_t count = GetCount();
    if (count <= 0) return out;
    out.stats.objectsTotal = count;

    LOG_INFO("FindFunctionsByClassParam: scanning %d objects for UFunctions taking class 0x%llX as param (gameOnly=%d)",
             count, static_cast<unsigned long long>(classAddr), gameOnly ? 1 : 0);

    constexpr int kDeadlineMs = 30000;
    auto t0 = std::chrono::steady_clock::now();

    struct ThreadResult {
        std::vector<PropertyXref> xrefs;
        int32_t funcsScanned = 0;
        int32_t funcsMatched = 0;
    };

    auto scan = ParallelGObjectsScan<ThreadResult>(count,
        [&](ThreadResult& tr, int32_t beginIdx, int32_t endIdx,
            std::atomic<bool>& deadlineHit) {
        for (int32_t i = beginIdx;
             i < endIdx && static_cast<int>(tr.xrefs.size()) < maxResults; ++i) {
            if (((i - beginIdx) & 0x3FF) == 0) {
                if (deadlineHit.load(std::memory_order_relaxed)) return;
                if (Tot::Requested()) { deadlineHit.store(true, std::memory_order_relaxed); return; }
                auto dt = std::chrono::duration_cast<std::chrono::milliseconds>(
                              std::chrono::steady_clock::now() - t0).count();
                if (dt > kDeadlineMs) { deadlineHit.store(true, std::memory_order_relaxed); return; }
            }

            uintptr_t obj = GetByIndex(i);
            if (!obj) continue;

            // UFunction? Its UClass name is "Function".
            uintptr_t cls = 0;
            if (!Macht::ReadSafe(obj + Grimoire::OFF_UOBJECT_CLASS, cls) || !cls) continue;
            uint32_t clsNameIdx = 0;
            if (!Macht::ReadSafe(cls + Grimoire::OFF_UOBJECT_NAME, clsNameIdx)) continue;
            if (Serie::GetString(clsNameIdx) != "Function") continue;
            tr.funcsScanned++;

            bool hasReturn = false;
            int32_t matches = CountClassParams(obj, classAddr, hasReturn);
            if (matches == 0) continue;

            // Owning class = UFunction's Outer. Apply gameOnly on its path.
            uintptr_t owner = Ubel::GetOuter(obj);
            if (gameOnly && owner && IsEnginePackage(Ubel::GetFullName(owner))) continue;
            tr.funcsMatched++;

            PropertyXref x;
            x.funcAddr       = obj;
            x.funcName       = Ubel::GetName(obj);
            x.funcFullName   = Ubel::GetFullName(obj);
            x.ownerClassAddr = owner;
            x.ownerClassName = owner ? Ubel::GetName(owner) : "";
            x.occurrences    = matches;
            x.writeCount     = 0;
            x.kind           = hasReturn ? "return" : "param";
            tr.xrefs.push_back(std::move(x));
        }
    });

    // [W3-XREF-CAP] Asked BEFORE ConcatTruncate, which moves the elements out.
    out.stats.capHit = MergedScanCapHit(scan.perThread, &ThreadResult::xrefs, maxResults);
    out.stats.cap    = maxResults;
    out.xrefs = ConcatTruncate(scan.perThread, &ThreadResult::xrefs, maxResults);
    for (auto& tr : scan.perThread) {
        out.stats.functionsScanned    += tr.funcsScanned;
        out.stats.functionsWithScript += tr.funcsMatched;  // reused slot: functions matched
    }
    out.stats.deadlineHit = scan.incomplete();
    out.stats.durationMs  = std::chrono::duration_cast<std::chrono::milliseconds>(
                                std::chrono::steady_clock::now() - t0).count();

    LOG_INFO("FindFunctionsByClassParam: %zu matches (scanned %d functions, %lldms%s)",
             out.xrefs.size(), out.stats.functionsScanned,
             static_cast<long long>(out.stats.durationMs),
             out.stats.deadlineHit ? ", DEADLINE" : "");
    return out;
}

// Map a value-access opcode to a property-scope label (see FunctionPropRef::scope).
static const char* ScopeForOpcode(uint8_t op) {
    switch (op) {
        case 0x01: return "instance";  // EX_InstanceVariable (class member — the RE target)
        case 0x00: return "local";     // EX_LocalVariable (BP temporaries / locals)
        case 0x48: return "local";     // EX_LocalOutVariable (out param)
        case 0x02: return "default";   // EX_DefaultVariable
        case 0x6C: return "sparse";    // EX_ClassSparseDataVariable
        case 0x42: return "struct";    // EX_StructMemberContext (inner struct member)
        case 0x64: return "frame";     // EX_LetValueOnPersistentFrame
        case 0x33: case 0x11: return "constant";   // EX_PropertyConst / EX_BitFieldConst: the property itself as a value
        default:   return "";
    }
}

// --- Path 2: detect UFunction::Func offset (lazy, cached) ---------------
//
// Every UFunction stores a FNativeFuncPtr (UFunction::Func) near its tail:
// native functions point it at their execXxx thunk in .text, script functions
// at UObject::ProcessInternal — either way it's an in-module code pointer. No
// other pointer member in the 0x80..0x158 window holds a MEM_IMAGE code pointer
// (FirstPropertyToInit / Outer / Class are heap objects), so the first offset
// in range where every sampled UFunction holds a LooksLikeCodePointer IS Func.
// Detected once on first Path-2 use; 0 = not found → native analysis disabled.
// The detection and ResetUFunctionFuncDetection share one lock, so a reset never interleaves with a latch.
static std::mutex s_funcDetectMutex;
static void EnsureUFunctionFuncOffset() {
    if (DynOff::bUFunctionFuncDetected.load(std::memory_order_acquire)) return;
    std::lock_guard<std::mutex> lk(s_funcDetectMutex);
    if (DynOff::bUFunctionFuncDetected.load(std::memory_order_relaxed)) return;

    constexpr int kWant = 32;
    std::vector<uintptr_t> samples;
    int32_t count = GetCount();
    for (int32_t i = 0; i < count && static_cast<int>(samples.size()) < kWant; ++i) {
        uintptr_t obj = GetByIndex(i);
        if (!obj) continue;
        uintptr_t cls = 0;
        if (!Macht::ReadSafe(obj + Grimoire::OFF_UOBJECT_CLASS, cls) || !cls) continue;
        uint32_t clsNameIdx = 0;
        if (!Macht::ReadSafe(cls + Grimoire::OFF_UOBJECT_NAME, clsNameIdx)) continue;
        if (Serie::GetString(clsNameIdx) != "Function") continue;
        samples.push_back(obj);
    }

    int best = 0;
    if (samples.size() >= 8) {
        const int need = static_cast<int>(samples.size()) - 1;  // tolerate 1 oddball
        for (int off = 0x80; off <= 0x158 && best == 0; off += 8) {
            int hits = 0;
            for (uintptr_t f : samples) {
                uintptr_t p = 0;
                if (Macht::ReadSafe(f + off, p) && Macht::LooksLikeCodePointer(p)) hits++;
            }
            if (hits >= need) best = off;
        }
    }
    DynOff::UFUNCTION_FUNC = best;
    DynOff::bUFunctionFuncDetected.store(true, std::memory_order_release);
    LOG_INFO("DetectUFunctionFuncOffset: %zu UFunction samples -> UFUNCTION_FUNC=+0x%X%s",
             samples.size(), best,
             best ? "" : " (NOT FOUND — Path 2 native analysis disabled)");
}

// A count, so nested scopes (a recovery inside an init, a choice inside an apply) lower it only when the last ends.
static std::atomic<int> s_poolInFlux{0};
bool PoolInFlux() { return s_poolInFlux.load(std::memory_order_acquire) > 0; }
PoolInFluxScope::PoolInFluxScope(bool on) : on_(on) {
    if (on_) s_poolInFlux.fetch_add(1, std::memory_order_acq_rel);
}
void PoolInFluxScope::End() {
    if (on_) s_poolInFlux.fetch_sub(1, std::memory_order_acq_rel);
    on_ = false;
}

void ResetUFunctionFuncDetection() {
    std::lock_guard<std::mutex> lk(s_funcDetectMutex);
    DynOff::UFUNCTION_FUNC = 0;
    DynOff::bUFunctionFuncDetected.store(false, std::memory_order_release);
}

// Read UFunction::FunctionFlags via the version-aware offset (mirrors the
// probe in Ubel::WalkFunctions): primary by UE version, then a fallback sweep.
static uint32_t ReadFunctionFlags(uintptr_t funcAddr) {
    // Shares DynOff::FunctionFlagsOffsetFor with Ubel::ReadFuncFlagsAndParams so the two
    // readers cannot drift apart. One table, one sweep, one place to correct.
    // [VND583-01] The vote's decision first (a zero read then IS zero); otherwise the measured
    // PropertiesSize relation, else the version table, and the sweep.
    uint32_t flags = 0;
    const int decided = Ubel::FunctionFlagsOffset();
    if (decided > 0) {
        Macht::ReadSafe<uint32_t>(funcAddr + decided, flags);
        return flags;
    }
    const int primary = DynOff::FunctionFlagsPrimaryFor(g_cachedUEVersion, DynOff::bCasePreservingName,
                                                        DynOff::USTRUCT_PROPSSIZE,
                                                        DynOff::bOffsetsValidated.load(std::memory_order_acquire),
                                                        DynOff::bUseFProperty, DynOff::bPropsSizeLicensee);
    if (Macht::ReadSafe<uint32_t>(funcAddr + primary, flags) && flags != 0) return flags;
    for (int tryOff : DynOff::FUNCTIONFLAGS_SWEEP) {
        if (tryOff == primary) continue;
        if (Macht::ReadSafe<uint32_t>(funcAddr + tryOff, flags) && flags != 0) return flags;
    }
    return 0;
}

// A native function's Func slot, before the code test: 0 for a script function, an undetected offset or a failed read.
static uintptr_t NativeFuncSlot(uintptr_t funcAddr);

bool IsScriptFunctionFlags(uint32_t flags) {
    constexpr uint32_t FUNC_Native = 0x00000400;
    return flags != 0 && (flags & FUNC_Native) == 0;
}

bool IsScriptFunction(uintptr_t funcAddr) {
    return funcAddr != 0 && IsScriptFunctionFlags(ReadFunctionFlags(funcAddr));
}

// Resolve a UFunction's native code entry point (UFunction->Func) — the .text
// address to disassemble, a native function's exec thunk. 0 for a function not
// known to be native (a script / Blueprint function's Func is the shared
// interpreter, not its own code), if the Func offset isn't detected yet, or if
// the slot isn't a code pointer. NativeFuncSlot applies the FUNC_Native gate,
// and its comment says why.
uintptr_t GetFunctionCodeAddr(uintptr_t funcAddr) {
    const uintptr_t exec = NativeFuncSlot(funcAddr);
    return exec && Macht::LooksLikeCodePointer(exec) ? exec : 0;
}

// A function's Func slot whatever its flags: 0 for an undetected offset or a failed read.
static uintptr_t FuncSlot(uintptr_t funcAddr) {
    if (!funcAddr) return 0;
    EnsureUFunctionFuncOffset();
    if (DynOff::UFUNCTION_FUNC == 0) return 0;
    uintptr_t exec = 0;
    if (!Macht::ReadSafe(funcAddr + DynOff::UFUNCTION_FUNC, exec)) return 0;
    return exec;
}

static uintptr_t NativeFuncSlot(uintptr_t funcAddr) {
    if (!funcAddr) return 0;
    EnsureUFunctionFuncOffset();
    if (DynOff::UFUNCTION_FUNC == 0) return 0;

    // Only NATIVE (FUNC_Native) functions have a per-function .text entry worth
    // disassembling — their Func points at the execXxx thunk. Blueprint/script
    // functions point Func at the SHARED interpreter (UObject::ProcessInternal),
    // which is not this function's code, so return 0 for them — the UI then shows
    // the honest "Blueprint-only" message instead of pushing the interpreter
    // dispatcher and reporting a misleading success.
    constexpr uint32_t FUNC_Native = 0x00000400;
    if ((ReadFunctionFlags(funcAddr) & FUNC_Native) == 0) return 0;

    return FuncSlot(funcAddr);
}

// [A1-SCRIPT-FUNCS] The slot the native-entry index reads: every function's, the FUNC_Native gate above left
// out. A stack frame inside the interpreter is the reason. The CE code address refuses a script function because the
// interpreter is not that function's code; the index wants exactly that entry, so the frame names one of the functions
// entering there and says how many share it. With the gate, no frame inside the interpreter can be named.
static uintptr_t IndexFuncSlot(uintptr_t funcAddr) {
    return FuncSlot(funcAddr);
}

// [DENKEN-WRITE-SITES] Path 2's mapping, pure (Aura.h). WalkClass includes the full inherited super chain with absolute
// Offset_Internal.
std::vector<FunctionPropRef> MapNativeAccesses(const std::vector<Denken::NativeFieldAccess>& accesses,
                                               const ClassInfo& owner, int32_t& unmapped) {
    std::vector<FunctionPropRef> refs;
    // Every property at an offset: bitfield bools packed into one byte share Offset_Internal, and an access to that byte
    // may be to any of them -- each gets the row, and says how many share it, so the bool actually written always has
    // one.
    std::unordered_map<int32_t, std::vector<Ubel::FieldPlace>> byOff;
    byOff.reserve(owner.Fields.size());
    for (const Ubel::FieldPlace& pl : Ubel::FieldPlaces(owner)) byOff[pl.offset].push_back(pl);

    for (const auto& acc : accesses) {
        auto it = byOff.find(static_cast<int32_t>(acc.offset));
        if (it == byOff.end()) { unmapped++; continue; }
        const int32_t shared = it->second.size() > 1 ? static_cast<int32_t>(it->second.size()) : 0;
        for (const Ubel::FieldPlace& pl : it->second) {
            FunctionPropRef ref;
            ref.propAddr    = pl.field->Address;
            ref.name        = pl.Name();
            ref.type        = pl.field->TypeName;
            ref.offset      = static_cast<int32_t>(acc.offset);
            ref.occurrences = acc.occurrences;
            ref.writeCount  = acc.writeCount;
            ref.scope       = "instance";   // mapped to a class member
            ref.confidence  = acc.highConfidence ? "high" : "low";
            ref.writeSites  = acc.writeSites;
            ref.writeSitesViaThis = acc.writeSitesViaThis;
            ref.writeSitesTruncated = acc.writeSitesTruncated;
            ref.sharedOffset = shared;
            refs.push_back(std::move(ref));
        }
    }

    // High-confidence first, then writers, then frequency, then name.
    std::sort(refs.begin(), refs.end(), [](const FunctionPropRef& a, const FunctionPropRef& b) {
        bool ah = a.confidence == "high", bh = b.confidence == "high";
        if (ah != bh) return ah;
        if ((a.writeCount > 0) != (b.writeCount > 0)) return a.writeCount > 0;
        if (a.occurrences != b.occurrences) return a.occurrences > b.occurrences;
        return a.name < b.name;
    });
    return refs;
}

// --- Path 2: disassemble a native UFunction and map [this+off] to props ---
//
// Returns the method tag ("disasm" when the decoder ran, "none" when the exec
// pointer couldn't be resolved/read). Fills out.refs with the field accesses
// that map to a property on the function's owning class. Heuristic: see Denken.
static std::string AnalyzeNativeFunctionProps(uintptr_t funcAddr,
                                              FunctionPropRefResult& out) {
    EnsureUFunctionFuncOffset();
    if (DynOff::UFUNCTION_FUNC == 0) return "none";

    // ⛔ NATIVE-ONLY GATE — like the one NativeFuncSlot applies for GetFunctionCodeAddr above,
    // for the reason spelled out there: a script/Blueprint UFunction points `Func` at the
    // SHARED interpreter (UObject::ProcessInternal), not at its own code. That is a
    // perfectly valid code pointer, so the LooksLikeCodePointer check below CANNOT tell
    // the two apart.
    //
    // Without this, a Blueprint function whose Script is unreadable reaches here — the
    // selector in WalkFunctionPropertyRefs routes on `Script` alone and never consults
    // FunctionFlags — and we disassemble the INTERPRETER, then map ITS [this+off]
    // accesses against the function's owner class. Any interpreter displacement that
    // collides with a real property offset would be reported as a genuine reference by
    // that function. NativeFuncSlot's comment names the failure exactly:
    // "pushing the interpreter dispatcher and reporting a misleading success".
    //
    // And the UI would make it worse than silence: `method="disasm"` prints
    // "[native disasm — heuristic, N unmapped]", i.e. it CLAIMS to have disassembled the
    // function.
    //
    // ⚠ `!= 0` is load-bearing, and the gate is deliberately THREE-WAY. ReadFunctionFlags
    // returns 0 when every probe offset failed, i.e. "unknown" — NOT "not native". A plain
    // `(flags & FUNC_Native) == 0` would refuse every function on any build where the
    // FunctionFlags offset does not resolve, deleting Path 2 wholesale on a build with no
    // evidence of the case. So: refuse only when the flags were READ and say script. The
    // case this guards has readable flags by construction — the UI shows "BC,BP,Const"
    // for such a function, and that string is derived from these very bits.
    constexpr uint32_t FUNC_Native = 0x00000400;
    const uint32_t funcFlags = ReadFunctionFlags(funcAddr);
    if (funcFlags != 0 && (funcFlags & FUNC_Native) == 0)
        return "blueprint_no_script";

    uintptr_t exec = 0;
    if (!Macht::ReadSafe(funcAddr + DynOff::UFUNCTION_FUNC, exec) ||
        !Macht::LooksLikeCodePointer(exec))
        return "none";

    // In-process SEH-safe reader: take the full window when readable, else read
    // byte-by-byte up to the first unreadable address (function tail / guard page).
    Denken::MemReader reader = [](uintptr_t addr, uint8_t* buf, size_t maxLen) -> size_t {
        if (Macht::ReadBytesSafe(addr, buf, maxLen)) return maxLen;
        size_t n = 0;
        for (; n < maxLen; ++n)
            if (!Macht::ReadBytesSafe(addr + n, buf + n, 1)) break;
        return n;
    };

    Denken::NativeAnalysisResult r = Denken::Analyze(exec, reader, &Macht::FunctionStart);
    if (!r.ok) return "none";

    // Carry the decoder's "I stopped early" flag OUT rather than only into the log.
    // Set before the mapping loop so an early return can't drop it.
    out.budgetHit = r.budgetHit;

    // Map each [this+off] access to the properties on the owning class (UFunction's Outer) at that offset
    // (MapNativeAccesses: bools packed into one byte share it).
    uintptr_t owner = Ubel::GetOuter(funcAddr);
    if (owner) {
        ClassInfo ci = Ubel::WalkClass(owner);
        out.refs = MapNativeAccesses(r.accesses, ci, out.unmappedAccesses);
    }

    LOG_INFO("AnalyzeNativeFunctionProps: 0x%llX exec=0x%llX -> %zu mapped props "
             "(%d unmapped, %d instrs, %d calls%s)",
             static_cast<unsigned long long>(funcAddr),
             static_cast<unsigned long long>(exec), out.refs.size(),
             out.unmappedAccesses, r.instrsDecoded, r.callsFollowed,
             r.budgetHit ? ", BUDGET" : "");
    return "disasm";
}

// --- WalkFunctionPropertyRefs: reverse edge (function -> properties) ---
FunctionPropRefResult WalkFunctionPropertyRefs(uintptr_t funcAddr) {
    FunctionPropRefResult out;
    if (!funcAddr) return out;

    std::vector<uint8_t> buf;
    switch (ReadScript(funcAddr, buf)) {
    case ScriptRead::None:
    case ScriptRead::BadHeader:
        // Empty/native bytecode → Path 2 x64 disassembly fallback (heuristic).
        out.method = AnalyzeNativeFunctionProps(funcAddr, out);
        return out;
    case ScriptRead::Unreadable:
        // [W3-BATCH-METHOD] Nothing was scanned, so this must not leave as "bytecode" with zero refs -- the batch
        // renders that as a real "0".
        out.method = "bytecode_unreadable";
        out.scriptBytes = static_cast<int32_t>(buf.size());
        return out;
    case ScriptRead::Read: break;
    }
    const int32_t scriptNum = static_cast<int32_t>(buf.size());
    out.scriptBytes = scriptNum;
    out.method = "bytecode";

    std::unordered_map<uintptr_t, size_t> idx;
    const auto add = [&](uintptr_t prop, uint8_t op, bool isWrite) {
        auto it = idx.find(prop);
        if (it == idx.end()) {
            FunctionPropRef r;
            if (!LooksLikeHeapPtr(prop) || !Ubel::ResolvePropertyNameType(prop, r.name, r.type)) return;
            r.propAddr = prop;
            r.scope    = ScopeForOpcode(op);
            it = idx.emplace(prop, out.refs.size()).first;
            out.refs.push_back(std::move(r));
        }
        auto& r = out.refs[it->second];
        r.occurrences++;
        if (isWrite) r.writeCount++;
        // Prefer the "instance" label if any access proves it's a class member.
        if (op == Phrase::OpInstanceVariable) r.scope = "instance";
    };

    const Phrase::Script script = Phrase::Decode(buf, Phrase::Format::For(g_cachedUEVersion));
    out.decoded = script.Sound();
    if (out.decoded) {
        AssignedArguments assigned;
        const uintptr_t owner = Ubel::GetOuter(funcAddr);
        // Where a property keeps its class is an estimate until a class has been walked (see FindFunctionsByClassParam),
        // and a function's address can be known without that.
        if (owner) Ubel::WalkClassEx(owner);
        Ubel::ClassInterfacesMeasured();
        for (const Phrase::PropertyUse& u : Phrase::PropertyUses(script))
            add(static_cast<uintptr_t>(u.prop), u.op, assigned.Writes(script, u, owner));
    } else {
        // Not understood to its end: look for the value-access opcodes byte by byte instead. Whether one writes is
        // then known for the plain forms only (IsWriteContext).
        LOG_WARN("WalkFunctionPropertyRefs: 0x%llX is not decoded (%s, %d odd jumps): scanned by opcode",
                 static_cast<unsigned long long>(funcAddr), Phrase::StopText(script).c_str(), script.oddJumps);
        for (int32_t p = 0; p + 1 + 8 <= scriptNum; ++p) {
            const uint8_t op = buf[p];
            if (op != 0x00 && op != 0x01 && op != 0x02 && op != 0x48
                && op != 0x6C && op != 0x42 && op != 0x64) continue;
            uintptr_t cand = 0;
            memcpy(&cand, &buf[p + 1], sizeof(cand));
            if (!LooksLikeHeapPtr(cand) || IsPropertyMetadata(buf.data(), scriptNum, p + 1)) continue;
            // IsWriteContext is keyed on the pointer offset (p+1); 0x64 is itself a write.
            add(cand, op, op == 0x64 || IsWriteContext(buf.data(), p + 1));
        }
    }

    // Class members (instance) first — local BP temporaries are noise — then
    // writers, then by frequency, then name. Most actionable on top.
    std::sort(out.refs.begin(), out.refs.end(),
              [](const FunctionPropRef& a, const FunctionPropRef& b) {
        bool ai = a.scope == "instance", bi = b.scope == "instance";
        if (ai != bi) return ai;
        if ((a.writeCount > 0) != (b.writeCount > 0)) return a.writeCount > 0;
        if (a.occurrences != b.occurrences) return a.occurrences > b.occurrences;
        return a.name < b.name;
    });

    LOG_INFO("WalkFunctionPropertyRefs: 0x%llX -> %zu props (%d script bytes)",
             static_cast<unsigned long long>(funcAddr), out.refs.size(), scriptNum);
    return out;
}

// --- WalkFunctionScript: a Blueprint function as a list of statements ---

// What the bytecode points at, by name. One per listing: a name is looked up once.
class ScriptNames : public Phrase::Names {
public:
    explicit ScriptNames(uintptr_t selfClass) : own_(selfClass) {}
    std::string Property(uint64_t addr) override {
        return Once(m_props, addr, [](uintptr_t a) {
            std::string name, type;
            return Ubel::ResolvePropertyNameType(a, name, type) ? name : std::string();
        });
    }
    std::string Function(uint64_t addr) override { return Type(addr); }
    std::string FunctionClass(uint64_t addr) override { return Type(Ubel::GetOuter(static_cast<uintptr_t>(addr))); }
    std::string Type(uint64_t addr) override {
        return Once(m_names, addr, [](uintptr_t a) { return Ubel::GetName(a); });
    }
    std::string Object(uint64_t addr) override {
        return Once(m_objects, addr, [](uintptr_t a) {
            uintptr_t cls = 0;
            std::string path = Ubel::GetName(a);
            if (path.empty() || !Macht::ReadSafe(a + Grimoire::OFF_UOBJECT_CLASS, cls) || !cls) return std::string();
            const std::string type = Ubel::GetName(cls);
            // A static function's object is its class's default one: written as the class, as a call through CallMath is.
            if (path == "Default__" + type) return type;
            // As the engine writes a path: /Game/UI/Icon.Icon, and what is inside that object after a colon.
            int depth = 0;
            for (uintptr_t o = Ubel::GetOuter(a); o && depth < 16; o = Ubel::GetOuter(o), ++depth) {
                const bool inPackage = Ubel::GetOuter(o) == 0;
                const bool owner = !inPackage && Ubel::GetOuter(Ubel::GetOuter(o)) == 0;
                path = Ubel::GetName(o) + (owner ? ":" : ".") + path;
            }
            return type + "'" + path + "'";
        });
    }
    std::string Name(const uint8_t* scriptName) override { return ScriptNameText(scriptName); }
    uint64_t OnSelf(const std::string& name) override { return own_.Find(name); }
    Phrase::Callee Describe(uint64_t addr) override {
        const auto known = m_callees.find(addr);
        if (known != m_callees.end()) return known->second;
        Phrase::Callee c;
        const uintptr_t func = static_cast<uintptr_t>(addr);
        uint64_t outs = 0, constRefs = 0;
        if (LooksLikeHeapPtr(func) && Ubel::ReadAssignedArgs(func, outs, constRefs)) {
            // "Pure" is the engine's promise only for its own code: a Blueprint's pure function can still set a variable,
            // and a native event can be replaced by one.
            constexpr uint32_t FUNC_Native = 0x400, FUNC_BlueprintEvent = 0x08000000, FUNC_BlueprintPure = 0x10000000;
            const uint32_t flags = ReadFunctionFlags(func);
            c.readsOnly = (flags & (FUNC_Native | FUNC_BlueprintEvent | FUNC_BlueprintPure)) == (FUNC_Native | FUNC_BlueprintPure);
            c.outs = outs;
            c.writes = c.readsOnly ? outs : outs | constRefs;
        }
        m_callees.emplace(addr, c);
        return c;
    }

private:
    OwnFunctions own_;
    std::unordered_map<uint64_t, Phrase::Callee> m_callees;
    using Table = std::unordered_map<uint64_t, std::string>;
    Table m_props, m_names, m_objects;

    template <class Fn> static std::string Once(Table& table, uint64_t addr, Fn look) {
        if (!LooksLikeHeapPtr(static_cast<uintptr_t>(addr))) return "";
        auto it = table.find(addr);
        if (it == table.end()) it = table.emplace(addr, look(static_cast<uintptr_t>(addr))).first;
        return it->second;
    }
};

FunctionScriptResult WalkFunctionScript(uintptr_t funcAddr, int32_t first, int32_t maxLines, bool inlineTemps) {
    FunctionScriptResult out;
    if (!funcAddr) return out;
    std::vector<uint8_t> buf;
    const ScriptRead read = ReadScript(funcAddr, buf);
    switch (read) {
    case ScriptRead::None:
    case ScriptRead::BadHeader: {
        // A native function's Script is never looked at, so nothing is lost when it does not read.
        const uint32_t flags = ReadFunctionFlags(funcAddr);
        out.method = flags == 0 ? "none" : !IsScriptFunctionFlags(flags) ? "native"
                   : read == ScriptRead::None ? "blueprint_no_script" : "bytecode_unreadable";
        return out;
    }
    case ScriptRead::Unreadable: out.method = "bytecode_unreadable"; break;
    case ScriptRead::Read: out.method = "bytecode"; break;
    }
    out.scriptBytes = static_cast<int32_t>(buf.size());
    if (out.method != "bytecode") return out;

    const Phrase::Script script = Phrase::Decode(std::move(buf), Phrase::Format::For(g_cachedUEVersion));
    out.complete = script.Complete();
    out.stop     = Phrase::StopText(script);
    out.stopAt   = script.Complete() ? -1 : script.stopAt;
    out.oddJumps = script.oddJumps;
    out.total    = static_cast<int32_t>(script.statements.size());
    out.first    = (std::max)(0, first);

    std::vector<std::vector<bool>> reached;
    if (Ubel::GetName(funcAddr).rfind("ExecuteUbergraph", 0) == 0)
        for (auto& [offset, name] : BuildUbergraphEntryTable(Ubel::GetOuter(funcAddr), funcAddr)) {
            out.entries.push_back({ offset, std::move(name) });
            reached.push_back(Phrase::Reached(script, offset));
        }

    constexpr size_t kMaxText = 8u << 20;   // of one reply
    size_t text = 0;
    Ubel::ClassInterfacesMeasured();
    ScriptNames names(Ubel::GetOuter(funcAddr));
    Phrase::Folding folding;
    if (inlineTemps) {
        std::vector<int32_t> starts;
        for (const ScriptEntry& e : out.entries) starts.push_back(e.offset);
        folding = Phrase::Fold(script, starts, names);
        out.inlined = out.total - static_cast<int32_t>(folding.lines.size());
        out.total   = static_cast<int32_t>(folding.lines.size());
    }
    for (int32_t k = out.first; k < out.total; ++k) {
        const int32_t i = inlineTemps ? folding.lines[k] : k;
        if (static_cast<int32_t>(out.lines.size()) >= maxLines || text > kMaxText || Tot::Requested()) {
            out.truncated = true;
            break;
        }
        ScriptLine line;
        line.code = Phrase::Write(script, i, names, inlineTemps ? &folding : nullptr);
        line.statement = line.code.at;
        if (inlineTemps) line.code.at = folding.from[k];
        for (Phrase::Call& c : line.code.calls)
            if (!c.func && c.onSelf) c.func = names.OnSelf(c.name);
        for (size_t e = 0; e < reached.size(); ++e)
            if (static_cast<size_t>(i) < reached[e].size() && reached[e][i]) line.events.push_back(static_cast<int32_t>(e));
        text += line.code.text.size();
        out.lines.push_back(std::move(line));
    }
    LOG_INFO("WalkFunctionScript: 0x%llX -> %d statements (%d bytes, %zu events%s%s%s)",
             static_cast<unsigned long long>(funcAddr), out.total, out.scriptBytes, out.entries.size(),
             out.complete ? "" : ", stopped: ", out.stop.c_str(), out.oddJumps ? ", ODD JUMPS" : "");
    return out;
}

SparseDelegateResult WalkSparseDelegateBindings(uintptr_t ownerObj,
                                                 const std::string& fieldName,
                                                 int32_t maxBindings)
{
    SparseDelegateResult result{};
    if (!ownerObj || fieldName.empty()) return result;

    // [R7-A-01] On a compact-set build (DynOff::bCompactSets) the global storage TMap is a 16-byte TCompactSet too,
    // and everything below reads it as a sparse set: NumFreeIndices at +0x34, the allocation bits, a 0x60 stride.
    // Refuse the way Macht::ReadTSparseArray does -- resolved, not supported, nothing read.
    if (DynOff::bCompactSets.load(std::memory_order_relaxed)) {
        result.resolved  = true;
        result.supported = false;
        return result;
    }

    // Layout gate -- a probe, not a version check. The DropIn 4.27.2 PDB gives the global's type as
    //   TMap<UObjectBase const*, TMap<FName, TSharedPtr<TMulticastScriptDelegate<...>,0>>>
    // — a raw pointer key, same as UE 5.x (and vendor/UnrealEngine 5.8 declares it
    // identically), and every other constant below matches that PDB exactly.
    //
    // The PDBs show the same raw pointer key at 4.23, 4.24, 4.25 and 4.26 as well
    // (tools/ghidra/GROUND-TRUTH.md), so no stock version needs a gate. The probe stays
    // for licensee forks: the first occupied outer slot must hold something that looks like
    // a userspace pointer. An FObjectKey-keyed build stores two small int32s there, which
    // fails the test and lands us back on the bIsBound fallback — i.e. unknown builds fail
    // safe rather than misreading memory.
    uintptr_t storage = Genau::FindSparseDelegateStorage();
    if (!storage) return result;  // resolved=false

    TMapHeader outerHdr{};
    if (!ReadTMapHeader(storage, outerHdr)) return result;
    if (!outerHdr.arrayData || outerHdr.arrayNum == 0) {
        result.resolved = true;  // empty storage is a valid state
        return result;
    }

    constexpr int32_t kOuterStride = 0x60;
    constexpr int32_t kOuterValueOffset = 0x08;  // TPair value (inner TMap) starts after key

    {
        if (!SparseOuterKeysLookLikePointers(outerHdr, kOuterStride)) {   // [R7-S2] shared with Find References
            LOG_WARN("WalkSparseDelegateBindings: outer key does not look like a raw pointer "
                     "(UE=%u) — refusing to walk (possible FObjectKey-keyed build)",
                     ::g_cachedUEVersion);
            result.supported = false;
            return result;
        }
    }

    // Phase 1: linear scan outer slots for matching owner key.
    uintptr_t innerMapAddr = 0;
    for (int32_t i = 0; i < outerHdr.arrayNum; ++i) {
        if (!TMapBitSet(outerHdr.bitArrayBase, i)) continue;  // freed slot
        uintptr_t slot = outerHdr.arrayData + static_cast<uintptr_t>(i) * kOuterStride;
        uintptr_t key = 0;
        if (!Macht::ReadSafe(slot, key)) continue;
        if (key == ownerObj) {
            innerMapAddr = slot + kOuterValueOffset;
            break;
        }
    }

    result.resolved = true;
    if (!innerMapAddr) return result;  // owner not in storage
    result.ownerFound = true;

    // Phase 2: linear scan inner TMap for matching FName key.
    TMapHeader innerHdr{};
    if (!ReadTMapHeader(innerMapAddr, innerHdr)) return result;
    if (!innerHdr.arrayData || innerHdr.arrayNum == 0) return result;

    // Same split as WalkSparseDelegates: the pair SLOT (FName padded by the TSharedPtr)
    // and sizeof(FName) are different numbers under CasePreservingName.
    int32_t fnamePairSlot = DynOff::FNameSlotIn8Aligned();
    int32_t innerStride = fnamePairSlot + 0x18;   // + TSharedPtr(0x10) + hash fields(8)
    int32_t sharedPtrOffset = fnamePairSlot;      // TPair: FName at +0, TSharedPtr at the padded slot

    uintptr_t sharedPtrAddr = 0;
    for (int32_t i = 0; i < innerHdr.arrayNum; ++i) {
        if (!TMapBitSet(innerHdr.bitArrayBase, i)) continue;
        uintptr_t slot = innerHdr.arrayData + static_cast<uintptr_t>(i) * innerStride;
        // [NAME-NUMBER-DROPPED-2026-12-23] With its number: the field's own name, which this is compared to, has it.
        if (Ubel::ReadFNameAt(slot, 0) == fieldName) {
            sharedPtrAddr = slot + sharedPtrOffset;
            break;
        }
    }
    if (!sharedPtrAddr) return result;  // FName not in inner map
    result.nameFound = true;

    // Phase 3: deref TSharedPtr, walk InvocationList: TArray<FScriptDelegate>.
    uintptr_t mcdAddr = 0;
    if (!Macht::ReadSafe(sharedPtrAddr, mcdAddr) || !mcdAddr) {
        // Never silent: without the log this state and a genuine layout failure fall in the
        // same unlabelled bucket.
        LOG_WARN("WalkSparseDelegateBindings: TSharedPtr at 0x%llX yielded no "
                 "FMulticastScriptDelegate — reporting UNREADABLE, not zero bindings",
                 static_cast<unsigned long long>(sharedPtrAddr));
        return result;
    }

    // Where InvocationList starts depends on the BUILD, not the UE version: a checked build
    // puts an 8-byte access detector in front of it (DynOff::kDelegateDetectorPad). This
    // path has no ElementSize to derive that from, so LocateInvocationList derives it from
    // the object's own invariants.
    // ⛔ Do NOT add `if (...) invNum = 0;` here. Clamping an unreadable or implausible
    // header to zero makes a delegate whose bIsBound byte READS 1 report
    // "(0 bindings, sparse)" — positive evidence the delegate IS bound, printed as the
    // opposite. listRead stays false and the renderer says so instead.
    const InvocationListView inv = LocateInvocationList(mcdAddr);
    if (!inv.found) {
        LOG_WARN("WalkSparseDelegateBindings: no coherent InvocationList at 0x%llX at either "
                 "pad 0 or %d — reporting UNREADABLE, not zero bindings",
                 static_cast<unsigned long long>(mcdAddr), DynOff::kDelegateDetectorPad);
        return result;
    }
    const uintptr_t invData = inv.data;
    const int32_t   invNum  = inv.num;
    result.listRead = true;
    result.listNum  = invNum;

    // FWeakObjectPtr + sizeof(FName). FScriptDelegate is alignof 4, so no padding here --
    // this must NOT reuse fnamePairSlot.
    int32_t scriptDelegateSize = 8 + (DynOff::SizeofFName());
    int32_t readMax = std::min(invNum, maxBindings);
    result.bindings.reserve(readMax);
    for (int32_t i = 0; invData && i < readMax; ++i) {
        uintptr_t elemAddr = invData + static_cast<uintptr_t>(i) * scriptDelegateSize;
        SparseDelegateBinding b{};
        // [SPARSE-COUNT-IS-THE-LIMIT-2026-12-23] An entry that did not read is one that exists, not one bound to nothing.
        const bool okIdx = Macht::ReadSafe(elemAddr, b.objectIndex);
        b.read = Macht::ReadSafe(elemAddr + 4, b.serialNumber) && okIdx;
        if (!b.read) {
            result.bindings.push_back(std::move(b));
            continue;
        }

        b.targetObj = Ubel::ResolveWeakObjectPtr(b.objectIndex, b.serialNumber);
        if (b.targetObj) {
            b.targetName = Ubel::GetName(b.targetObj);
            uintptr_t cls = Ubel::GetClass(b.targetObj);
            if (cls) b.targetClassName = Ubel::GetName(cls);
        }

        // FName at +8 (FWeakObjectPtr is always 8 bytes regardless of FName size)
        b.functionName = Ubel::ReadFNameAt(elemAddr, 8);

        result.bindings.push_back(std::move(b));
    }

    return result;
}

// === Value Search (CE-style First Scan / Next Scan workflow) ===

// True when a container's inner/element/key/value property type matches the
// scan's accepted leaf types. For vector scans (acceptedStructNames non-empty)
// a StructProperty inner must additionally match an accepted struct name —
// mirrors the leaf + TArray-inner StructProperty filters.
static bool ContainerInnerAccepted(
    const std::string& innerType,
    const std::string& innerStructType,
    const std::vector<std::string>& acceptedTypes,
    const std::vector<std::string>& acceptedStructNames) {
    bool accepted = false;
    for (const auto& t : acceptedTypes) {
        if (innerType == t) { accepted = true; break; }
    }
    if (accepted && !acceptedStructNames.empty() && innerType == "StructProperty") {
        bool nameMatch = false;
        for (const auto& name : acceptedStructNames) {
            if (innerStructType == name) { nameMatch = true; break; }
        }
        accepted = nameMatch;
    }
    return accepted;
}

// Forward decl: the snapshot source-level noise verdict (defined below, near
// CaptureSnapshotChunk) is reused by the Value Search / Group Scan pre-filter so
// all three surfaces apply the SAME engine/system skip + gameplay guardrail.
static bool IsSnapshotNoiseClass(uintptr_t cls, const std::string& classPath);

// The text of the string value of property type `typeName` at `addr`. False when it cannot be read, which is not the
// same as an empty one.
static bool ReadScanString(const std::string& typeName, uintptr_t addr, std::string& out) {
    if (Ubel::StringPropertyWidth(typeName)) out = Ubel::ReadStringPropertyAt(typeName, addr, 0);   // [VND9-04] its width
    else if (typeName == "NameProperty")     out = Ubel::ReadFNameAt(addr, 0);
    else if (typeName == "TextProperty")     out = Ubel::ReadFTextStringAt(addr, 0);
    else return false;
    return !out.empty() || Ubel::StringValueReadable(typeName, addr);
}

ValueScanResult ScanForValue(
    Radar::DataType dt,
    Radar::ScanType st,
    const uint8_t*      targetBytes,
    const uint8_t*      target2Bytes,
    bool                gameOnly,
    int32_t             maxResults,
    Radar::RoundMode    roundMode,
    const std::string&  targetString,
    bool                caseSensitive,
    const Radar::NumericTargetSet* multiTargets,
    const Radar::NumericTargetSet* multiTargets2,
    bool                parallel,
    bool                batchRead,
    bool                deep,
    bool                nativeC,
    int32_t             nativeAlign,
    bool                newestFirst,
    int32_t             deadlineMs,
    bool                preFilterNoise)
{
    ValueScanResult result;
    auto t0 = std::chrono::steady_clock::now();
    const auto kDeadline = std::chrono::milliseconds(deadlineMs > 0 ? deadlineMs : 15000);

    const bool isString = Radar::IsStringDataType(dt);
    const bool isVector = Radar::IsVectorDataType(dt);
    const bool isMulti  = Radar::IsMultiNumericDataType(dt);
    const size_t dtSize = Radar::SizeOf(dt);

    // Native-C raw-hole scan is numeric-only: a raw byte range can't sensibly be
    // an FString/FName/FText/FVector/bool-bitfield, so the native pass is a no-op
    // for those dt families (the reflected scan is unaffected). Eligible = a
    // concrete fixed-width numeric (1..8B, excluding Bool) or a multi-numeric meta.
    const bool nativeEligible = nativeC &&
        (isMulti || (!isString && !isVector && dt != Radar::DataType::Bool
                     && dtSize >= 1 && dtSize <= 8));
    // Stride for sliding within a hole. Clamp to {1,2,4,8}; default/garbage -> 4.
    int32_t nativeStride = (nativeAlign == 1 || nativeAlign == 2
                            || nativeAlign == 4 || nativeAlign == 8) ? nativeAlign : 4;

    // Validate inputs per type family.
    if (isString) {
        // String scans take the user's needle on targetString; the byte
        // buffers are unused. Caller must pass a non-empty target for
        // targeted predicates (substring matchers + Exact); Changed /
        // Unchanged use the candidate's prevStr.
        if (!Radar::IsPrevValueScanType(st) && targetString.empty()) return result;
    } else if (isMulti) {
        // Multi-numeric meta scan: the pre-parsed per-width target set
        // replaces targetBytes. First scan requires it (prev-value scan
        // types never reach here — rejected below).
        if (!multiTargets || multiTargets->entries.empty()) return result;
        if (st == Radar::ScanType::Between
            && (!multiTargets2 || multiTargets2->entries.empty())) return result;
    } else if (isVector) {
        // Vector targets arrive in the CANONICAL form — 3 doubles in
        // targetBytes — because the per-FIELD source width (12 or 24) is not
        // known until the index is built and differs between fields of one
        // scan. SizeOf() is 0 for vectors for exactly that reason, so the
        // dtSize check below would reject every vector scan.
        if (!targetBytes) return result;
        if (st == Radar::ScanType::Between && !target2Bytes) return result;
    } else {
        if (dtSize == 0 || !targetBytes) return result;
        if (st == Radar::ScanType::Between && !target2Bytes) return result;
    }
    // Prev-value scan types have no meaning on a first scan -- caller (pipe
    // handler) is responsible for rejecting these, but be defensive.
    if (Radar::IsPrevValueScanType(st)) return result;

    // Decode the vector target(s) ONCE. Every per-candidate compare then runs
    // against doubles, so a 12-byte field and a 24-byte field in the same scan
    // are both compared against the same target without re-encoding it.
    double targetVec[3]  = { 0.0, 0.0, 0.0 };
    double targetVec2[3] = { 0.0, 0.0, 0.0 };
    if (isVector) {
        Radar::DecodeVectorBytes(targetBytes, Radar::VECTOR_CANON_BYTES, targetVec);
        if (target2Bytes)
            Radar::DecodeVectorBytes(target2Bytes, Radar::VECTOR_CANON_BYTES, targetVec2);
    }
    const double* targetVec2Ptr = target2Bytes ? targetVec2 : nullptr;

    const auto& acceptedTypes = Radar::PropertyTypeNames(dt);
    // Vector types match by StructProperty + inner struct name (e.g.
    // "Vector", "Vector3f"). Empty for non-vector dt so the inner-name
    // check is skipped.
    const auto& acceptedStructNames = Radar::VectorStructNames(dt);

    // Per-class field index. classAddr -> filtered subset of FieldInfo
    // that match the requested DataType. Built lazily on first
    // encounter; reused across all instances of that class.
    //
    // A ScanField whose `container` is Array represents an
    // ArrayProperty whose Inner matches the
    // requested DataType. The per-instance loop reads the TArray
    // header (Data ptr, Num, Max) and emits ONE candidate per matching
    // element. elemStride captures the per-element size in bytes;
    // size still refers to the field-level size (16B TArray header).
    // Which container a ScanField walks (None = direct scalar field).
    // Array/Set emit one value per element; MapKey/MapValue emit the key
    // or value half of each TPair.
    // StructArrayInner: a LEAF field that lives inside the element struct of a
    // TArray<FStruct> (e.g. SaveSlotList[1].GP). The TArray header is at `offset`
    // within the object; each element struct is `elemStride` bytes; the leaf sits
    // at `structInnerOffset` within the element. Scanned per element at
    // arrayData + idx*elemStride + structInnerOffset.
    enum class ScanContainer : uint8_t { None, Array, Set, MapKey, MapValue, StructArrayInner };
    struct ScanField {
        int32_t       offset;
        int32_t       size;
        std::string   name;
        std::string   typeName;
        uint8_t       boolFieldMask;
        ScanContainer container    = ScanContainer::None;
        int32_t       elemStride   = 0;   // Array elem / Set elem / Map pair stride / struct-array elem
        int32_t       valueOffset  = 0;   // MapValue: byte offset of value within the TPair
        int32_t       structInnerOffset = 0;  // StructArrayInner: leaf offset within the element struct
        // TOptional<T> unset gate. >= 0 → this leaf is a TOptional whose
        // wrapped value is at offset+0 with a trailing bIsSet byte at
        // offset+optionalFlagOffset; the per-instance read skips slots whose
        // flag is 0 (unset). -1 = ordinary leaf / container (no gate).
        int32_t       optionalFlagOffset = -1;
        // [A2-TOPTIONAL-VALUESCAN] ...or, for an INTRUSIVE optional (no flag byte), the wrapped type's unset sentinel,
        // tested on the value bytes before they are read as a value. None = no sentinel gate.
        Ubel::OptionalUnsetSentinel optionalSentinel = Ubel::OptionalUnsetSentinel::None;
        // The bIsSet bytes of the struct optionals the field (or its container) is a member of, from the object, and
        // those of the optionals a StructArrayInner value is a member of below its element, from the value.
        std::vector<int32_t> objectFlags;
        std::vector<int32_t> valueFlags;
        std::string   elemTypeName;       // Inner/elem/key/value type name (e.g. "IntProperty")
        // Vector scans only: the REFLECTED width of the value this ScanField
        // reads — 12 (3xfloat) or 24 (3xdouble LWC). Sourced from the property
        // that actually holds the triple, which is NOT the same field for every
        // container shape: a leaf uses its own ElementSize, a TArray/TSet its
        // inner element size (`size` there is the 16-byte container header, and
        // `elemStride` for a TSet is the padded sparse-array slot), and a TMap
        // the key or value half of the pair. 0 for non-vector scans.
        int32_t       vectorWidth = 0;
        // Lazily-resolved index into the worker thread's
        // FieldDescriptor pool (the field's interned class/defining-class/
        // name/type/offset/mask). -1 until the first candidate of this
        // field is emitted, then reused by every element + every instance.
        int32_t       descriptorIdx = -1;
    };
    struct ScanClassInfo {
        std::string             className;
        std::string             classPath;
        bool                    gameClass = false;   // !IsEnginePackage(classPath)
        bool                    noiseClass = false;  // pre-filter: engine/system noise
                                                     // (only computed when preFilterNoise)
        // The static field index for this class hit kMaxScanFieldsPerClass, so
        // "already covered by the static paths" is no longer true for it and the
        // deep pass must not skip anything on that basis.
        bool                    fieldCapHit = false;
        std::vector<ScanField>  fields;
        // Per-object batch-read plan. The body span covering this
        // class's DIRECT fixed-width leaf fields (container == None) — the reads
        // that can be served from ONE object-body read instead of one SEH read
        // per field. String fields and container DATA live in separate heap
        // allocations, so they're excluded and always read directly.
        // batchSpan == 0 → nothing worth batching (computed in buildClassIndex).
        int32_t                 batchMin       = 0;   // min body-leaf offset from obj
        int32_t                 batchSpan      = 0;   // (max offset+16) - batchMin; 0 = none
        int32_t                 bodyFieldCount = 0;   // # of container==None leaves
        // This class has a struct-element container whose element
        // struct itself holds containers — so a value can live > 1 container
        // level deep (e.g. SaveSlotList[1]…Tunes[N]). When set, the per-instance
        // scan runs the recursive WalkContainerLeaves pass after the static
        // fields (the static StructArrayInner path covers only depth 1).
        bool                    needsDeepWalk  = false;
        // Native-C: the unmanaged byte ranges of this class (complement of
        // reflected coverage within [winStart, winEnd)). Computed once per class
        // (layout is build-stable) and reused by every instance. Empty unless the
        // native scan is enabled.
        std::vector<Ubel::Interval> nativeHoles;
        int32_t                 nativeWinStart = 0;
        int32_t                 nativeWinEnd   = 0;

        bool                    searched       = false;   // an object of it was, and the class is counted

        // [SCAN-NO-FIELD-CLASS-SKIPPED-2026-12-23] Is there anything of this class to search? A value deeper in a
        // container, and one no property names, stand for no field of the index.
        bool HasAnything() const { return !fields.empty() || needsDeepWalk || !nativeHoles.empty(); }
    };
    // DefKey caches FindDefiningClass results per (classAddr, fieldOffset)
    // so a hot scan over many instances of the same class doesn't re-walk
    // the SuperStruct chain on every candidate emission. (Defined here at
    // function scope so the per-thread worker below can hold one locally.)
    struct DefKey {
        uintptr_t classAddr;
        int32_t   offset;
        bool operator==(const DefKey& o) const {
            return classAddr == o.classAddr && offset == o.offset;
        }
    };
    struct DefKeyHash {
        size_t operator()(const DefKey& k) const {
            return std::hash<uintptr_t>{}(k.classAddr)
                 ^ (std::hash<int32_t>{}(k.offset) << 1);
        }
    };

    const int32_t count = GetCount();

    // Per-object batch-read gate. Reading the object's leaf-field
    // span once and serving fields from the buffer only pays off when there are
    // enough fields to amortize the read AND they're packed densely enough that
    // the unused gaps don't out-cost the SEH reads they replace:
    //   - kMinBatchFields: need at least this many container==None leaves.
    //   - kMaxBatchSpan:   absolute cap so a huge object never triggers a giant
    //                      read (also bounds the per-thread scratch buffer).
    //   - kBatchBytesPerField: density cap — span must be <= fields * this, so a
    //                      few fields spread far apart fall back to per-field.
    // Tunable; validated by live First-Scan timing. Buffer cost is
    // (worker threads) x (<= kMaxBatchSpan), reused per object — a few MB max.
    constexpr int32_t kMinBatchFields     = 4;
    constexpr int32_t kMaxBatchSpan       = 64 * 1024;
    constexpr int32_t kBatchBytesPerField = 512;

    LOG_INFO("Radar: First Scan dt=%s st=%d (target %zuB, gameOnly=%d, max=%d, parallel=%d, batch=%d) over %d objects",
             Radar::NameOf(dt), static_cast<int>(st), dtSize,
             gameOnly ? 1 : 0, maxResults, parallel ? 1 : 0, batchRead ? 1 : 0, count);

    // Per-thread output of the parallel GObjects walk. Each thread owns its
    // own caches + candidate buffer (lock-free hot path); results merge in
    // ascending tid order so the global candidate list stays ascending by
    // object index — identical ordering to a serial walk.
    struct ThreadResult {
        std::vector<Radar::Candidate>        candidates;   // indices are THREAD-LOCAL
        std::vector<Radar::FieldDescriptor>  descriptors;  // thread-local pool
        std::vector<Radar::InstanceRecord>   instances;    // thread-local pool
        int32_t                                  scannedObjects = 0;
        std::unordered_set<uintptr_t>            classesSearched;
    };

    auto scan = ParallelGObjectsScan<ThreadResult>(count,
        [&](ThreadResult& tr, int32_t beginIdx, int32_t endIdx,
            std::atomic<bool>& deadlineHit) {

        // Thread-local per-class field index. classAddr -> filtered subset of
        // FieldInfo matching the requested DataType. Built lazily on first
        // encounter; reused across all instances of that class within this
        // thread's chunk. (Threads may redundantly build the same class index;
        // that cost is negligible vs. the GObjects walk and avoids any locking.)
        std::unordered_map<uintptr_t, ScanClassInfo> classCache;

        // Reused per-object batch-read scratch. One buffer per
        // worker thread, resized/overwritten per object — so the batch read
        // costs (threads x <= kMaxBatchSpan), independent of object count.
        std::vector<uint8_t> objBodyBuf;

        // Native-C: reused per-object window buffer for the unmanaged-hole
        // scan ([winStart, winEnd) read once, probed in-buffer). Thread-local.
        std::vector<uint8_t> nativeBuf;

    // Recursive struct expansion: walks a UStruct's FProperty chain and
    // emits ScanField entries for every leaf property matching the target
    // DataType, including fields nested inside StructProperty members.
    //
    // Critical for GAS / Gameplay Ability System games: the most common
    // pattern is `UAttributeSet -> FGameplayAttributeData MaximumHealth ->
    // float BaseValue / float CurrentValue`. Without recursion the scan
    // sees only the outer StructProperty (which isn't a leaf type) and
    // returns 0 candidates. Same applies to FVector / FRotator / FTransform
    // members of any UObject.
    //
    // Struct-array descent: collect LEAF fields inside the element
    // struct of a TArray<FStruct> so a value held inside an element (e.g.
    // SaveSlotList[1].GP) is found by VALUE. Emits one StructArrayInner ScanField
    // per leaf, carrying the outer array field offset + the leaf's element-
    // relative offset (through direct sub-structs). One struct-array level only:
    // containers nested inside the element (TArray/TSet/TMap) are SEPARATE
    // allocations and intentionally NOT followed — the by-address deep scan
    // (FindInContainersDeep) covers those. Direct-struct nesting inside the
    // element IS followed (depth-capped).
    bool fieldCapHit = false;
    // A fixed array longer than the places looked at. Not fieldCapHit: that one also tells the deep pass that this index
    // misses elements it can reach, and the deep pass stops at the same place.
    bool longArray = false;
    // [FIXED-ARRAY-PAST-FIRST-2026-12-23] The places past a fixed array's first value are counted apart, against a limit
    // of their own: a long array must not take the room of the fields after it.
    constexpr size_t kMaxPastFirst = static_cast<size_t>(Ubel::kMaxPastFirst);
    size_t pastCount = 0;
    auto collectStructArrayInner = [&](auto& self,
                                       uintptr_t innerStructAddr,
                                       int32_t   arrayFieldOffset,
                                       int32_t   elemStride,
                                       int32_t   elemRelOffset,
                                       const std::string& namePrefix,
                                       std::vector<ScanField>& out,
                                       int depth, bool pastFirst,
                                       const std::vector<int32_t>& flags) -> void {   // from the element
        constexpr int kMaxStructDepth = 4;   // direct-struct nesting inside the element
        if (depth > kMaxStructDepth || !innerStructAddr) return;
        const ClassInfo& ci = Ubel::WalkClassEx(innerStructAddr);
        for (const Ubel::FieldPlace& pl : Ubel::FieldPlaces(ci)) {
            const FieldInfo& f = *pl.field;
            const bool past = pastFirst || pl.Past();
            if (past && pastCount >= kMaxPastFirst) { fieldCapHit = true; continue; }
            if (pl.count > Ubel::kMaxFixedPlaces) longArray = true;
            const HeldValue h = HeldBy(f);
            std::vector<int32_t> under = flags;
            if (h.flag >= 0) under.push_back(elemRelOffset + pl.offset + h.flag);
            const bool accepted = ContainerInnerAccepted(*h.type, *h.structName, acceptedTypes, acceptedStructNames)
                && (acceptedStructNames.empty() || Radar::IsSupportedVectorWidth(h.size));
            if (accepted) {
                ScanField sf;
                sf.offset           = arrayFieldOffset;        // TArray header within the object
                sf.size             = h.size;
                sf.name             = namePrefix + "." + pl.Name();
                sf.typeName         = *h.type;
                sf.boolFieldMask    = h.boolMask;
                sf.container        = ScanContainer::StructArrayInner;
                sf.elemStride       = elemStride;
                sf.structInnerOffset = elemRelOffset + pl.offset;
                sf.elemTypeName     = *h.type;                 // descriptor type + multiResolve
                sf.vectorWidth      = acceptedStructNames.empty() ? 0 : h.size;
                for (const int32_t at : under) sf.valueFlags.push_back(at - sf.structInnerOffset);
                out.push_back(std::move(sf));
                if (past) ++pastCount;
                continue;
            }
            // Direct sub-struct: recurse, accumulating the element-relative offset.
            if (h.structAddr)
                self(self, h.structAddr, arrayFieldOffset, elemStride,
                     elemRelOffset + pl.offset, namePrefix + "." + pl.Name(), out, depth + 1, past, under);
        }
    };

    // Cycle / pathological-depth guards:
    //   - kMaxDepth = 4. Real UE structs rarely nest beyond 2-3 levels;
    //     beyond 4 we're either in a recursive type loop or pathological
    //     data. The cap bounds worst-case CPU per class.
    //   - the guard set is scoped to the ACTIVE PATH (Aura::StructPathGuard),
    //     so a self-referential struct still terminates while two sibling
    //     fields of the SAME struct type are both expanded (a whole-walk set
    //     would index only the first FVector in a class, subtree and all).
    //   - kMaxScanFieldsPerClass, because path-scoping removes the bound a
    //     whole-walk set would provide. Without it the only limit left is
    //     depth<=4 on a tree whose fan-out is (fields per struct)^4.
    //     Mirrors kMaxSchemaLeavesPerClass, which its sibling pairs with the same
    //     path-scoped guard for exactly this reason.
    constexpr size_t kMaxScanFieldsPerClass = 4000;
    auto expandFields = [&](auto& self,
                            uintptr_t structAddr,
                            int32_t   baseOffset,
                            const std::string& namePrefix,
                            std::vector<ScanField>& out,
                            std::unordered_set<uintptr_t>& visited,
                            int depth, bool pastFirst,
                            const std::vector<int32_t>& flags) -> void {   // from the object
        constexpr int kMaxDepth = 4;
        if (depth > kMaxDepth) return;
        if (!pastFirst && out.size() - pastCount >= kMaxScanFieldsPerClass) { fieldCapHit = true; return; }
        // Cycle guard along the CURRENT path only — RAII so every early return
        // below unwinds it. A plain insert-without-erase would also refuse a struct
        // met again on an unrelated branch (no cycle), dropping its fields.
        Aura::StructPathGuard pathGuard(visited, structAddr);
        if (!pathGuard.Entered()) return;  // already on this path: real cycle

        // Use WalkClassEx at every depth so BoolProperty FieldMask is
        // populated for nested bitfield bools (WalkClass alone covers it
        // on the UE4 UProperty path only; the UE5 FProperty path needs
        // the WalkClassEx pass). The extra metadata reads we don't use
        // are cheap relative to the GObjects walk itself.
        const ClassInfo& ci = Ubel::WalkClassEx(structAddr);
        const auto emitPlace = [&](const Ubel::FieldPlace& pl, const FieldInfo& f, bool past) {
            // Leaf-type match: emit a ScanField at the cumulative offset.
            bool accepted = false;
            for (const auto& t : acceptedTypes) {
                if (f.ValueType() == t) { accepted = true; break; }
            }

            // Vector data types additionally require the inner struct
            // name to match (e.g. "Vector" / "Vector3f"). This both
            // filters out unrelated StructProperty fields (which are
            // numerous) and avoids the cost of reading a triple from
            // every non-vector struct on every scan.
            //
            // The name is only half the gate: it says "X/Y/Z triple", not how
            // wide. The property's own reflected ElementSize settles that (12 =
            // 3xfloat, 24 = 3xdouble LWC) and a size that is neither is refused
            // here rather than read at a guessed width.
            int32_t vecWidth = 0;
            if (accepted && !acceptedStructNames.empty() && f.TypeName == "StructProperty") {
                bool nameMatch = false;
                for (const auto& name : acceptedStructNames) {
                    if (f.structType == name) { nameMatch = true; break; }
                }
                accepted = nameMatch && Radar::IsSupportedVectorWidth(f.Size);
                if (accepted) vecWidth = f.Size;
            }

            if (accepted) {
                ScanField sf;
                sf.offset        = baseOffset + pl.offset;
                sf.size          = f.Size;
                sf.name          = namePrefix.empty() ? pl.Name() : (namePrefix + "." + pl.Name());
                sf.typeName      = f.ValueType();
                sf.boolFieldMask = f.boolFieldMask;
                sf.vectorWidth   = vecWidth;
                out.push_back(std::move(sf));
                return;
            }

            // TArray<T> container scan. When the inner
            // FProperty's type matches the requested DataType, emit a
            // ScanField with container=Array + the per-element stride.
            // The per-instance loop branches on sf.container to walk the
            // TArray buffer.
            //
            // Vector inner types additionally require innerStructType
            // to match the accepted struct names (mirrors the leaf
            // StructProperty filter).
            if (f.TypeName == "ArrayProperty" && !f.innerType.empty()) {
                bool innerAccepted = false;
                for (const auto& t : acceptedTypes) {
                    // Inner matches a leaf-property type the scan
                    // wants, but vectors also need StructProperty inner
                    // (and the struct name check below).
                    if (f.InnerValueType() == t) {
                        innerAccepted = true;
                        break;
                    }
                }
                if (innerAccepted && !acceptedStructNames.empty()
                    && f.innerType == "StructProperty") {
                    bool nameMatch = false;
                    for (const auto& name : acceptedStructNames) {
                        if (f.innerStructType == name) { nameMatch = true; break; }
                    }
                    innerAccepted = nameMatch;
                }
                if (innerAccepted) {
                    int32_t stride = Ubel::GetArrayInnerElemSize(f.Address);
                    // For TArray<FVector> the inner element size IS the triple's
                    // width — elements are packed, so stride == the vector.
                    // (`f.Size` here is the 16-byte TArray header, not the value.)
                    int32_t arrVecWidth = 0;
                    if (!acceptedStructNames.empty()) {
                        if (!Radar::IsSupportedVectorWidth(stride)) stride = 0;  // refuse
                        else arrVecWidth = stride;
                    }
                    // Skip arrays whose inner-element size couldn't be
                    // resolved (rare; defensive). Without stride we
                    // can't iterate safely.
                    if (stride > 0) {
                        ScanField sf;
                        sf.offset        = baseOffset + pl.offset;
                        sf.size          = f.Size;
                        sf.name          = namePrefix.empty()
                            ? pl.Name() : (namePrefix + "." + pl.Name());
                        sf.typeName      = "ArrayProperty";
                        sf.boolFieldMask = 0xFF;
                        sf.container     = ScanContainer::Array;
                        sf.elemStride    = stride;
                        sf.elemTypeName  = f.InnerValueType();
                        sf.vectorWidth   = arrVecWidth;
                        out.push_back(std::move(sf));
                        return;
                    }
                }

                // TArray<FStruct>: descend into the element struct's leaf fields
                // so a value inside an element (SaveSlotList[1].GP) is found by
                // value. An array of the vectors a scan is for was taken above.
                if (f.innerType == "StructProperty") {
                    uintptr_t innerStruct = Ubel::GetContainerInnerStructAddr(f.Address);
                    int32_t   stride      = Ubel::GetArrayInnerElemSize(f.Address);
                    if (innerStruct && stride > 0) {
                        std::string arrName = namePrefix.empty()
                            ? pl.Name() : (namePrefix + "." + pl.Name());
                        // "[]" placeholder marks where the element index goes at
                        // display time → "SaveSlotList[3].GP" (FieldDisplayName).
                        collectStructArrayInner(collectStructArrayInner, innerStruct,
                                                baseOffset + pl.offset, stride,
                                                /*elemRelOffset*/ 0, arrName + "[]", out, /*depth*/ 0, past, {});
                        return;
                    }
                }
            }

            // TOptional<T> scan. FOptionalProperty stores the wrapped
            // value inline at field+0 (same Inner probe as TArray), with a
            // trailing bIsSet byte for non-intrusive optionals. When the inner
            // type matches the requested DataType, emit a LEAF ScanField at
            // field+0 (read identically to a direct field by the per-instance
            // loop) plus the bIsSet gate offset so unset slots are skipped.
            // innerType / innerStructType come from WalkClassEx.
            if (f.TypeName == "OptionalProperty" && !f.innerType.empty()) {
                bool innerAccepted = false;
                for (const auto& t : acceptedTypes) {
                    if (f.InnerValueType() == t) { innerAccepted = true; break; }
                }
                // Vector inner additionally requires the struct name to match
                // (mirrors the leaf + TArray-inner StructProperty filter).
                if (innerAccepted && !acceptedStructNames.empty()
                    && f.innerType == "StructProperty") {
                    bool nameMatch = false;
                    for (const auto& name : acceptedStructNames) {
                        if (f.innerStructType == name) { nameMatch = true; break; }
                    }
                    innerAccepted = nameMatch;
                }
                if (innerAccepted) {
                    // FOptionalProperty shares TArray's Inner-at-FARRAYPROP_INNER
                    // shape, so GetArrayInnerElemSize yields sizeof(T) here.
                    int32_t innerSize = Ubel::GetArrayInnerElemSize(f.Address);
                    // TOptional<FVector>: the width is the WRAPPED type's, not
                    // f.Size — which is the optional's whole footprint and
                    // includes the trailing bIsSet byte plus padding.
                    int32_t optVecWidth = 0;
                    if (!acceptedStructNames.empty()) {
                        if (!Radar::IsSupportedVectorWidth(innerSize)) return;  // refuse
                        optVecWidth = innerSize;
                    }
                    ScanField sf;
                    sf.offset        = baseOffset + pl.offset;   // value at field+0
                    sf.size          = f.Size;
                    sf.name          = namePrefix.empty()
                        ? pl.Name() : (namePrefix + "." + pl.Name());
                    sf.typeName      = f.InnerValueType();      // read as the inner leaf type
                    sf.boolFieldMask = 0xFF;                    // optionals never bitfield-pack
                    // [A2-TOPTIONAL-VALUESCAN] The optional's RESOLVED layout, not "bigger than T means a trailing
                    // flag" (the loose rule [A2-TOPTIONAL-INTRUSIVE] names unsafe). A trailing-flag optional gates on
                    // the byte at sizeof(T); an intrusive FString / FName / FText on its type's unset sentinel;
                    // anything else has an unreadable set state, so its bytes are not a value -- skip the field.
                    const auto ol = Ubel::ResolveOptionalLayout(f.Address, f.Size, f.innerType);
                    int32_t gateOffset = -1;
                    Ubel::OptionalUnsetSentinel gateSentinel = Ubel::OptionalUnsetSentinel::None;
                    if (!Ubel::V1cOptionalGate(ol.layout, f.innerType, ol.innerSize, gateOffset, gateSentinel))
                        return;
                    sf.optionalFlagOffset = gateOffset;
                    sf.optionalSentinel   = gateSentinel;
                    sf.vectorWidth   = optVecWidth;
                    out.push_back(std::move(sf));
                    return;
                }
            }

            // TSet<T> container scan. The element type must match the
            // requested DataType (+ struct name for vectors). Per-instance
            // loop walks the FSetProperty's TSparseArray (allocated slots
            // only); each element is read at slot+0.
            if (f.TypeName == "SetProperty" && !f.elemType.empty()
                && ContainerInnerAccepted(f.ElemValueType(), f.elemStructType,
                                          acceptedTypes, acceptedStructNames)) {
                int32_t stride = Ubel::GetSetElementStride(f.Address);
                // TSet<FVector>: the SLOT stride is padded out by the sparse
                // array's hash bookkeeping, so it is NOT the triple's width —
                // the element itself sits at slot+0 with its own element size.
                // FSetProperty's ElementProp lives at the same offset as
                // FArrayProperty's Inner (GetSetElementStride probes exactly
                // there), so the array helper reads the right property.
                int32_t setVecWidth = 0;
                if (!acceptedStructNames.empty()) {
                    int32_t elemSize = Ubel::GetArrayInnerElemSize(f.Address);
                    if (!Radar::IsSupportedVectorWidth(elemSize)) stride = 0;  // refuse
                    else setVecWidth = elemSize;
                }
                if (stride > 0) {
                    ScanField sf;
                    sf.offset        = baseOffset + pl.offset;
                    sf.size          = f.Size;
                    sf.name          = namePrefix.empty()
                        ? pl.Name() : (namePrefix + "." + pl.Name());
                    sf.typeName      = "SetProperty";
                    sf.boolFieldMask = 0xFF;
                    sf.container     = ScanContainer::Set;
                    sf.elemStride    = stride;
                    sf.elemTypeName  = f.ElemValueType();
                    sf.vectorWidth   = setVecWidth;
                    out.push_back(std::move(sf));
                    // fall through is unnecessary; a SetProperty is never
                    // also a leaf/array/struct, so continue.
                    return;
                }
            }

            // TMap<K,V> container scan. Key and value are scanned
            // independently: a TMap<int,int> with dt=Int32 emits BOTH a
            // MapKey and a MapValue ScanField. Per-instance loop walks the
            // FMapProperty's TSparseArray of TPair; key at pair+0, value at
            // pair+valueOffset.
            if (f.TypeName == "MapProperty"
                && (!f.keyType.empty() || !f.valueType.empty())) {
                const bool keyOk = !f.keyType.empty()
                    && ContainerInnerAccepted(f.KeyValueType(), f.keyStructType,
                                              acceptedTypes, acceptedStructNames);
                const bool valOk = !f.valueType.empty()
                    && ContainerInnerAccepted(f.ValueValueType(), f.valueStructType,
                                              acceptedTypes, acceptedStructNames);
                if (keyOk || valOk) {
                    Ubel::MapPairLayout layout;
                    if (Ubel::GetMapPairLayout(f.Address, layout) && layout.pairStride > 0) {
                        const std::string base = namePrefix.empty()
                            ? pl.Name() : (namePrefix + "." + pl.Name());
                        // A TMap half's vector width is that half's own size
                        // from the pair layout — the pair stride spans both
                        // halves plus the sparse-array bookkeeping.
                        const bool vecScan = !acceptedStructNames.empty();
                        if (keyOk && (!vecScan || Radar::IsSupportedVectorWidth(layout.keySize))) {
                            ScanField sf;
                            sf.offset        = baseOffset + pl.offset;
                            sf.size          = f.Size;
                            sf.name          = base + ".Key";
                            sf.typeName      = "MapProperty";
                            sf.boolFieldMask = 0xFF;
                            sf.container     = ScanContainer::MapKey;
                            sf.elemStride    = layout.pairStride;
                            sf.valueOffset   = 0;
                            sf.elemTypeName  = f.KeyValueType();
                            sf.vectorWidth   = vecScan ? layout.keySize : 0;
                            out.push_back(std::move(sf));
                        }
                        if (valOk && (!vecScan || Radar::IsSupportedVectorWidth(layout.valueSize))) {
                            ScanField sf;
                            sf.offset        = baseOffset + pl.offset;
                            sf.size          = f.Size;
                            sf.name          = base + ".Value";
                            sf.typeName      = "MapProperty";
                            sf.boolFieldMask = 0xFF;
                            sf.container     = ScanContainer::MapValue;
                            sf.elemStride    = layout.pairStride;
                            sf.valueOffset   = layout.valueOffset;
                            sf.elemTypeName  = f.ValueValueType();
                            sf.vectorWidth   = vecScan ? layout.valueSize : 0;
                            out.push_back(std::move(sf));
                        }
                        return;
                    }
                }
            }

            // StructProperty: resolve the inner UScriptStruct via
            // FStructProperty::Struct (FField + FSTRUCTPROP_STRUCT) and
            // recurse with the cumulative offset + dotted name prefix.
            // A TOptional<T> whose value directly matches the DataType
            // (TOptional<int>/<float>/<FVector>/<FString>) was taken by the
            // OptionalProperty branch above. The struct any other one wraps is
            // gone into as a plain one is, with its bIsSet put to every field below.
            //
            // A vector scan goes in as well: a struct that is a vector was taken above, and one that holds a vector
            // (ReplicatedMovement.Location) has it as a member. [VECTOR-IN-STRUCT-NOT-SCANNED-2026-12-23]
            const HeldValue h = HeldBy(f);
            if (h.structAddr) {
                std::vector<int32_t> under = flags;
                if (h.flag >= 0) under.push_back(baseOffset + pl.offset + h.flag);
                std::string childPrefix = namePrefix.empty()
                    ? pl.Name() : (namePrefix + "." + pl.Name());
                self(self, h.structAddr, baseOffset + pl.offset, childPrefix, out, visited, depth + 1, past, under);
            }
        };
        for (const Ubel::FieldPlace& pl : Ubel::FieldPlaces(ci)) {
            const bool past = pastFirst || pl.Past();
            if (past ? pastCount >= kMaxPastFirst : out.size() - pastCount >= kMaxScanFieldsPerClass) {
                fieldCapHit = true;
                if (past) continue;
                break;
            }
            if (pl.count > Ubel::kMaxFixedPlaces) longArray = true;
            const size_t had = out.size(), hadPast = pastCount;
            emitPlace(pl, *pl.field, past);
            if (past) pastCount = hadPast + (out.size() - had);   // those a struct below counted are among them
            // One a struct below emitted has its own already, these among them.
            for (size_t i = had; i < out.size(); ++i) if (out[i].objectFlags.empty()) out[i].objectFlags = flags;
        }
    };

    auto buildClassIndex = [&](uintptr_t classAddr) -> ScanClassInfo* {
        auto it = classCache.find(classAddr);
        if (it != classCache.end()) return &it->second;

        ScanClassInfo sci;
        // Two passes: first WalkClassEx for the class metadata (Name +
        // FullPath are populated by Ubel::WalkClass already, but
        // WalkClassEx also populates structType / inner / enum metadata
        // we want available). Then expandFields walks the property chain
        // recursively for ScanField emission.
        const ClassInfo& ci = Ubel::WalkClassEx(classAddr);
        sci.className = ci.Name;
        sci.classPath = ci.FullPath;
        sci.gameClass = !IsEnginePackage(ci.FullPath);
        // Pre-filter "Auto detect Engine/System noise": compute the source-level
        // skip verdict once per class (reusing the snapshot helper so all surfaces
        // agree + its gameplay guardrail force-keeps Pawn/Actor/component/...).
        // Only when the toggle is on, so the OFF path pays no super-chain walk.
        sci.noiseClass = preFilterNoise && IsSnapshotNoiseClass(classAddr, ci.FullPath);

        std::unordered_set<uintptr_t> visited;
        fieldCapHit = false;
        longArray = false;
        pastCount = 0;
        expandFields(expandFields, classAddr, /*baseOffset=*/0,
                     /*namePrefix=*/"", sci.fields, visited, /*depth=*/0, /*pastFirst=*/false, {});
        // Never truncate silently. A missing leaf is indistinguishable from a
        // value that is not there -- the scan simply reports no match.
        sci.fieldCapHit = fieldCapHit;
        if (fieldCapHit) {
            LOG_WARN("ScanForValue: class '%s' hit the %zu scan-field cap — "
                     "deeper struct leaves were NOT indexed for this scan",
                     sci.className.c_str(), kMaxScanFieldsPerClass);
        }
        if (longArray) {
            LOG_WARN("ScanForValue: class '%s' has a fixed array of more than %d values — those after them were NOT "
                     "indexed for this scan", sci.className.c_str(), Ubel::kMaxFixedPlaces);
        }

        // Precompute the per-object batch-read span over DIRECT fixed-width
        // leaf fields (container == None). Each such field reads at most 16B
        // (readBuf) from obj+offset; a TOptional also reads its flag byte at
        // offset+optionalFlagOffset. Strings/containers chase pointers
        // elsewhere, so they're excluded. The caller's gate decides whether the
        // span is worth batching; here we just record it.
        {
            constexpr int32_t kLeaf = 16;   // readBuf max per leaf
            int32_t lo = 0, hi = 0, n = 0;
            bool first = true;
            for (const auto& f : sci.fields) {
                if (f.container != ScanContainer::None) continue;
                if (f.offset < 0) continue;   // defensive: corrupt offset
                int32_t end = f.offset + kLeaf;
                if (f.optionalFlagOffset >= 0)
                    end = std::max(end, f.offset + f.optionalFlagOffset + 1);
                for (const int32_t at : f.objectFlags) end = std::max(end, at + 1);
                if (first) { lo = f.offset; hi = end; first = false; }
                else { if (f.offset < lo) lo = f.offset; if (end > hi) hi = end; }
                ++n;
            }
            if (n > 0 && hi > lo) {
                sci.batchMin       = lo;
                sci.batchSpan      = hi - lo;
                sci.bodyFieldCount = n;
            }
        }

        // Does a value live > 1 container level deep? True when a
        // top-level container's element struct itself has containers (one level
        // of look-ahead via the cached GetClassContainers). When false the deep
        // walk is skipped entirely — no per-instance cost for the common case.
        for (const auto& cfe : GetClassContainers(classAddr)) {
            uintptr_t es = cfe.elemStruct ? cfe.elemStruct
                         : cfe.valueStruct ? cfe.valueStruct : cfe.keyStruct;
            if (es && !GetClassContainers(es).empty()) { sci.needsDeepWalk = true; break; }
        }
        // Opt-in "Deep": force the recursive container pass on every class (not just
        // the auto-detected struct-element-container nesting), so a value buried in
        // a container the heuristic doesn't flag is still reached.
        if (deep && !GetClassContainers(classAddr).empty()) sci.needsDeepWalk = true;

        // Native-C: this class's unmanaged holes, once. The window ends where the reflected region does.
        if (nativeEligible) {
            const int32_t headerEnd = DynOff::UOBJECT_OUTER + 8;   // 0x28 / 0x30 (CPN)
            const int32_t winEnd = NativeWindowEnd(ci, headerEnd);
            if (ci.PropertiesSize > winEnd)
                LOG_INFO("ScanForValue: class '%s' is 0x%X bytes; its native bytes past 0x%X are not searched",
                         sci.className.c_str(), static_cast<unsigned>(ci.PropertiesSize), static_cast<unsigned>(winEnd));
            sci.nativeWinStart = headerEnd;
            sci.nativeWinEnd   = winEnd;
            sci.nativeHoles    = Ubel::ComputeClassHoles(ci, headerEnd, winEnd);
        }

        auto inserted = classCache.emplace(classAddr, std::move(sci));
        return &inserted.first->second;
    };

        // Thread-local FindDefiningClass result cache (see DefKey above).
        std::unordered_map<DefKey, std::string, DefKeyHash> definingNameCache;

        // Thread-local deep-leaf descriptor pool index, keyed by
        // (className \x01 full-display-path). Deep leaves have a
        // per-leaf path rather than a per-ScanField identity, so they can't use
        // the sf.descriptorIdx cache — they intern here instead (shared across
        // instances of the same class within this thread).
        std::unordered_map<std::string, uint32_t> deepDescriptors;

        // Thread-local raw-hole descriptor pool index (Native-C), keyed by
        // className \x02 offset \x02 canonical-type. A raw leaf has no ScanField
        // identity, so it interns here (shared across instances of the same class
        // within this thread). Built on first emit per (class, offset, width).
        std::unordered_map<std::string, uint32_t> rawDescriptors;

        // Thread-local descriptor pool for Native-C raw holes found INSIDE struct-
        // array elements (Deep + Native-C), keyed by container-path \x03 element-
        // index \x03 offset \x03 canonical-type. Separate from rawDescriptors so an
        // object-body hole and a struct-element hole at the same numeric offset don't
        // collide.
        std::unordered_map<std::string, uint32_t> deepRawDescriptors;

        // Multi-numeric meta resolver. For NumericNoByte scans, resolve a
        // field/element's own concrete DataType from its property type
        // name and point `tgt`/`tgt2` at the matching pre-parsed target.
        // Returns false (skip the field) when the type isn't a numeric
        // member or the value can't fit that width. Only reached on the
        // targeted first-scan path (prev-value scan types never get here).
        auto multiResolve = [&](const std::string& propTypeName,
                                Radar::DataType& memberDt,
                                const Radar::NumericTargetSet::Entry*& tgt,
                                const uint8_t*&      tgt2) -> bool {
            if (!Radar::TryDataTypeFromPropertyTypeName(propTypeName, memberDt)) return false;
            // FindEntry, not Find: a width the target cannot ENCODE may still be one
            // every field of satisfies (Smaller 500 over Int8). Find() hides that
            // verdict by design, so using it here would drop whole width
            // classes from every ordered scan.
            const Radar::NumericTargetSet::Entry* e =
                multiTargets ? multiTargets->FindEntry(memberDt) : nullptr;
            if (!e) return false;
            tgt  = e;
            tgt2 = nullptr;
            if (st == Radar::ScanType::Between) {
                const uint8_t* e2 = multiTargets2 ? multiTargets2->Find(memberDt) : nullptr;
                if (!e2) return false;
                tgt2 = e2;
            }
            return true;
        };

        for (int32_t i = beginIdx; i < endIdx; ++i) {
        // Periodic deadline + max-results check (every 4K objects keeps
        // the chrono cost negligible while still bounding worst-case
        // wall time to ~16ms past the deadline). maxResults is a per-thread
        // local cap: each thread keeps at most maxResults of its own
        // (ascending) candidates, and the ascending-order merge truncates to
        // maxResults — yielding exactly the lowest-index matches the serial
        // walk would have stopped at.
        // Chunk-relative stride so the check fires on this chunk's first
        // iteration (i == beginIdx) and every 4096 after, regardless of where
        // beginIdx lands — otherwise a non-4096-aligned chunk start would delay
        // the deadline + cross-thread deadlineHit check by up to 4095 objects.
        if (((i - beginIdx) & 0xFFF) == 0) {
            if (deadlineHit.load(std::memory_order_relaxed)) return;
            // Serial path (parallel toggle OFF) has no cancel-watcher thread —
            // poll Tot here so the scan still bails promptly; setting
            // deadlineHit also stops siblings on the parallel path.
            if (Tot::Requested()) { deadlineHit.store(true, std::memory_order_relaxed); return; }
            if (std::chrono::steady_clock::now() - t0 > kDeadline) {
                deadlineHit.store(true, std::memory_order_relaxed);
                return;
            }
            if (static_cast<int32_t>(tr.candidates.size()) >= maxResults) return;
        }

        // Newest-first: map the ascending loop index to a DESCENDING GObjects
        // index so the ascending-tid merge keeps the HIGHEST (most-recently-
        // allocated) indices when truncating to maxResults — the just-spawned
        // pawn survives instead of low-index CDOs/templates. realIdx is the true
        // GObjects index used everywhere (GetByIndex + the InstanceRecord); the
        // loop var i only drives chunk partitioning + the periodic deadline check.
        const int32_t realIdx = newestFirst ? (count - 1 - i) : i;
        uintptr_t obj = GetByIndex(realIdx);
        if (!obj) continue;
        tr.scannedObjects++;

        uintptr_t cls = 0;
        if (!Macht::ReadSafe(obj + Grimoire::OFF_UOBJECT_CLASS, cls) || !cls) continue;

        // Skip class-meta objects -- we want instances + CDOs, not the
        // UClass entries themselves. (A UClass's own class is "Class" /
        // "BlueprintGeneratedClass" / etc.; an instance's class is the
        // game class.)
        uint32_t metaIdx = 0;
        if (!Macht::ReadSafe(cls + Grimoire::OFF_UOBJECT_NAME, metaIdx)) continue;
        std::string metaName = Serie::GetString(metaIdx);
        if (IsClassLikeMeta(metaName)) continue;

        ScanClassInfo* sci = buildClassIndex(cls);
        if (!sci || !sci->HasAnything()) continue;
        if (gameOnly && !sci->gameClass) continue;
        // Pre-filter (opt-in): skip pure engine/system classes at the source so
        // their instances never enter the candidate set. noiseClass is false unless
        // preFilterNoise was on (guarded in buildClassIndex), and the guardrail
        // inside IsSnapshotNoiseClass keeps player Pawn / components / AttributeSets.
        if (sci->noiseClass) continue;
        // Counted here and not at the end of the walk, which a limit or a cancelled scan leaves early.
        if (!sci->searched) { sci->searched = true; tr.classesSearched.insert(cls); }

        // Per-object batch body read (default on via `batchRead`).
        // Read the object's fixed-width-leaf span ONCE into the reused thread-
        // local buffer, then serve those field reads from it instead of one SEH
        // read per field. Gated so it only fires when it pays off (enough
        // fields, span bounded absolutely AND by density), and never for string
        // scans (they chase a separate char buffer). If the single read FAILS
        // (e.g. the span straddles an unmapped page — ReadBytesSafe zeroes the
        // whole buffer on fault), bodyBuf stays null and every field falls back
        // to its own direct read (the pre-974 behavior).
        const uint8_t* bodyBuf  = nullptr;
        int32_t        bodyBase = 0, bodyLen = 0;
        if (batchRead && !isString
            && sci->bodyFieldCount >= kMinBatchFields
            && sci->batchSpan > 0
            && sci->batchSpan <= kMaxBatchSpan
            && sci->batchSpan <= sci->bodyFieldCount * kBatchBytesPerField) {
            objBodyBuf.resize(static_cast<size_t>(sci->batchSpan));
            if (Macht::ReadBytesSafe(obj + sci->batchMin, objBodyBuf.data(),
                                     static_cast<size_t>(sci->batchSpan))) {
                bodyBuf  = objBodyBuf.data();
                bodyBase = sci->batchMin;
                bodyLen  = sci->batchSpan;
            }
        }
        // Read `size` bytes of the object body at `off`: from the batch buffer
        // when it fully covers [off, off+size), else a direct SEH read. Returns
        // false only on a faulting direct read. Used for the fixed-width direct
        // leaf reads + the TOptional flag byte; strings / container element data
        // (separate heap) keep their own direct reads.
        auto readBody = [&](int32_t off, void* dst, size_t size) -> bool {
            if (bodyBuf && off >= bodyBase
                && static_cast<int64_t>(off) + static_cast<int64_t>(size)
                     <= static_cast<int64_t>(bodyBase) + bodyLen) {
                std::memcpy(dst, bodyBuf + (off - bodyBase), size);
                return true;
            }
            return Macht::ReadBytesSafe(obj + off, dst, size);
        };

        // Defer instance interning until we know this object has a match;
        // FName lookup is cheap but billions of unused calls add up. On
        // the first emit for this object we resolve its name once and push
        // a single InstanceRecord; every candidate of this object then
        // shares that index. -1 = not yet interned for this object.
        int32_t curInstanceIdx = -1;

        // ensureDescriptor: resolve (and cache on the ScanField) the
        // thread-local FieldDescriptor index for `sf`. The descriptor
        // interns everything that's a function of (class, field) —
        // class / defining-class / base name / type / offset / mask — so
        // it's built once per field (on first emit) and reused by every
        // array element and every instance. Defining-class resolution
        // reuses the per-(class,offset) definingNameCache.
        auto ensureDescriptor = [&](ScanField& sf) -> uint32_t {
            if (sf.descriptorIdx >= 0) return static_cast<uint32_t>(sf.descriptorIdx);
            Radar::FieldDescriptor d;
            d.className     = sci->className;
            d.fieldName     = sf.name;  // BASE name; element "[i]" added at display time
            d.fieldType     = (sf.container != ScanContainer::None)
                                ? sf.elemTypeName : sf.typeName;
            d.fieldOffset   = sf.offset;
            d.boolFieldMask = sf.boolFieldMask;
            // Tell refine HOW this field's address was formed, so a
            // container element can be re-anchored instead of re-read blind. The
            // switch is exhaustive on purpose: a ScanContainer added later must
            // state its anchor here or the compiler will not have covered it.
            switch (sf.container) {
                case ScanContainer::None:
                    d.anchor = Radar::ValueAnchor::Direct;
                    break;
                case ScanContainer::Array:
                    d.anchor = Radar::ValueAnchor::ArrayElement;
                    d.elemStride = sf.elemStride;
                    break;
                case ScanContainer::StructArrayInner:
                    d.anchor = Radar::ValueAnchor::ArrayElement;
                    d.elemStride = sf.elemStride;
                    d.elemIntra  = sf.structInnerOffset;
                    break;
                case ScanContainer::Set:
                case ScanContainer::MapKey:
                    d.anchor = Radar::ValueAnchor::SparseElement;
                    d.elemStride = sf.elemStride;
                    break;
                case ScanContainer::MapValue:
                    d.anchor = Radar::ValueAnchor::SparseElement;
                    d.elemStride = sf.elemStride;
                    d.elemIntra  = sf.valueOffset;
                    break;
            }
            // Vector scans only: the source width the refine path can no longer
            // re-derive (fieldType is the bare "StructProperty").
            d.vectorWidth   = sf.vectorWidth;
            // [A2-TOPTIONAL-REFINE] The TOptional unset gate, carried so the REFINE path can apply the SAME one:
            // it re-reads by absolute address, and a reset optional's bytes are still its old value.
            d.optionalFlagOffset = sf.optionalFlagOffset;
            d.optionalSentinel   = static_cast<int8_t>(sf.optionalSentinel);
            for (const int32_t at : sf.objectFlags) d.objectFlags.push_back({ at });
            d.valueFlags         = sf.valueFlags;

            DefKey dk{ cls, sf.offset };
            auto dit = definingNameCache.find(dk);
            if (dit != definingNameCache.end()) {
                d.definingClassName = dit->second;
            } else {
                uintptr_t defAddr = FindDefiningClass(cls, sf.offset);
                std::string defName = (defAddr && defAddr != cls)
                    ? Ubel::GetName(defAddr) : sci->className;
                definingNameCache.emplace(dk, defName);
                d.definingClassName = std::move(defName);
            }
            sf.descriptorIdx = static_cast<int32_t>(tr.descriptors.size());
            tr.descriptors.push_back(std::move(d));
            return static_cast<uint32_t>(sf.descriptorIdx);
        };

        // Helper: emit one lean candidate. Per-(class,field) metadata is
        // referenced via descriptorIdx; per-object metadata via the
        // interned instance index; only the value's address + snapshot +
        // element index live on the candidate itself. Used by both the
        // direct-field and per-array-element paths.
        // `containerNum` has NO default, deliberately: every call site
        // must state the container's element count at scan time, or -1 for "not a
        // container element". A site that forgets it fails to COMPILE rather than
        // silently minting a candidate refine cannot re-anchor.
        auto emitCandidate = [&](uintptr_t valueAddr,
                                 uint32_t  descriptorIdx,
                                 int32_t   elementIndex,   // -1 = direct field
                                 int32_t   containerNum,   // -1 = not a container element
                                 const uint8_t* rawBytes,
                                 size_t   rawByteCount,
                                 const std::string* strValue) {
            if (curInstanceIdx < 0) {
                curInstanceIdx = static_cast<int32_t>(tr.instances.size());
                tr.instances.push_back(Radar::InstanceRecord{
                    obj, realIdx, Ubel::GetName(obj) });
            }
            Radar::Candidate cand;
            cand.addr          = valueAddr;
            cand.descriptorIdx = descriptorIdx;
            cand.instanceIdx   = static_cast<uint32_t>(curInstanceIdx);
            cand.elementIndex  = elementIndex;
            cand.containerNum  = containerNum;
            if (strValue) {
                cand.prevStr = *strValue;
            } else if (rawBytes && rawByteCount > 0) {
                std::memcpy(cand.prevValue, rawBytes, rawByteCount);
            }
            tr.candidates.push_back(std::move(cand));
        };

        // One bool of a packed byte: its own bit as 0 or 1. A mask of 0 or 0xFF is a bool with the byte to itself.
        // [SCAN-BOOL-BIT-IN-ELEMENT-2026-12-23]
        auto boolBit = [&](uint8_t* bytes, uint8_t mask) {
            if (dt == Radar::DataType::Bool && mask != 0 && mask != 0xFF) bytes[0] = (bytes[0] & mask) != 0 ? 1 : 0;
        };

        // Shared per-element scan for the container paths (Array / Set /
        // Map key|value): read the value at elemAddr, test the predicate,
        // and emit a candidate (elementIndex = the container slot index) on
        // a match. Mirrors the direct-field read/compare branches; the
        // descriptor is interned lazily on the first match of this field.
        // `containerNum` = the container's element count at scan time (TArray::Num /
        // TSparseArray::MaxIndex). Required, not defaulted — see emitCandidate.
        auto scanElement = [&](ScanField& sf, uintptr_t elemAddr, int32_t elemIndex,
                               int32_t containerNum) {
            // Sized for the widest value read through it: a 24-byte LWC vector.
            uint8_t     readBuf[Radar::VECTOR_CANON_BYTES] = {};
            std::string readStr;
            if (isString) {
                if (!ReadScanString(sf.elemTypeName, elemAddr, readStr)) return;
                if (!Radar::CompareStringPredicate(st, readStr, targetString, caseSensitive)) return;
                emitCandidate(elemAddr, ensureDescriptor(sf), elemIndex, containerNum, nullptr, 0, &readStr);
            } else if (isVector) {
                // Read the field's OWN width, decode to the canonical triple,
                // then store the canonical form so display + refine never have
                // to re-ask how wide the source was.
                double cur[3];
                if (!Macht::ReadBytesSafe(elemAddr, readBuf,
                                          static_cast<size_t>(sf.vectorWidth))) return;
                if (!Radar::DecodeVectorBytes(readBuf, sf.vectorWidth, cur)) return;
                if (!Radar::CompareVectorPredicate(st, cur, targetVec, targetVec2Ptr, roundMode)) return;
                uint8_t canon[Radar::VECTOR_CANON_BYTES];
                Radar::StoreVectorCanonical(cur, canon);
                emitCandidate(elemAddr, ensureDescriptor(sf), elemIndex, containerNum,
                              canon, sizeof(canon), nullptr);
            } else if (isMulti) {
                // Resolve the element's own width (key/value/elem type) + target.
                Radar::DataType elemDt = dt;
                const Radar::NumericTargetSet::Entry* mtgt = nullptr;
                const uint8_t* mtgt2 = nullptr;
                if (!multiResolve(sf.elemTypeName, elemDt, mtgt, mtgt2)) return;
                size_t sz = Radar::SizeOf(elemDt);
                if (!Macht::ReadBytesSafe(elemAddr, readBuf, sz)) return;
                if (!Radar::ComparePredicate(elemDt, st, readBuf, mtgt, mtgt2, roundMode)) return;
                emitCandidate(elemAddr, ensureDescriptor(sf), elemIndex, containerNum, readBuf, sz, nullptr);
            } else {
                // An element that IS a bool has its byte to itself (mask 0xFF); a bool member of a struct element may share one.
                if (!Macht::ReadBytesSafe(elemAddr, readBuf, dtSize)) return;
                boolBit(readBuf, sf.boolFieldMask);
                if (!Radar::ComparePredicate(dt, st, readBuf, targetBytes, target2Bytes, roundMode)) return;
                emitCandidate(elemAddr, ensureDescriptor(sf), elemIndex, containerNum, readBuf, dtSize, nullptr);
            }
        };

        // Deep-walk descriptor + emit. For a leaf found by the
        // recursive WalkContainerLeaves at container depth >= 2 (the static
        // StructArrayInner path covers depth 1; the TArray<leaf> branch covers
        // top-level leaf-containers), build a per-path descriptor and emit a
        // candidate if the value matches. A vector is a leaf of its own there (WalkLeafLimits::wholeStructs).
        auto ensureDeepDescriptor = [&](const std::string& displayName,
                                        const std::string& fieldType,
                                        const ContainerLeaf& lf, int32_t vectorWidth = 0) -> uint32_t {
            const std::vector<Radar::FlagPath> above = lf.flags && lf.flags->above ? *lf.flags->above : std::vector<Radar::FlagPath>{};
            const std::vector<int32_t> below = lf.flags ? FlagsFrom(lf.flags->below, lf.leafAddr) : std::vector<int32_t>{};
            std::string key = sci->className; key += '\x01'; key += displayName; key += '\x01'; key += fieldType;
            key += '|'; key += std::to_string(lf.boolMask); key += '|'; key += std::to_string(vectorWidth); key += FlagKey(above, below);
            auto it = deepDescriptors.find(key);
            if (it != deepDescriptors.end()) return it->second;
            Radar::FieldDescriptor d;
            d.className         = sci->className;
            d.definingClassName = sci->className;
            d.fieldName         = displayName;   // fully-substituted path, no "[]" placeholder
            d.fieldType         = fieldType;
            d.fieldOffset       = 0;             // deep leaf: object-relative offset not meaningful
            d.boolFieldMask     = lf.boolMask;      // NOT 0xFF: a packed bool shares its byte
                                                 // with up to 7 siblings, so a hardcoded
                                                 // whole-byte mask compares all of them.
                                                 // Struct-sided Set/Map leaves reach
                                                 // this too.
            d.vectorWidth       = vectorWidth;
            d.objectFlags       = above;
            d.valueFlags        = below;
            uint32_t idx = static_cast<uint32_t>(tr.descriptors.size());
            tr.descriptors.push_back(std::move(d));
            deepDescriptors.emplace(std::move(key), idx);
            return idx;
        };

        auto deepEmit = [&](const ContainerLeaf& lf) {
            if (static_cast<int32_t>(tr.candidates.size()) >= maxResults) return;
            // Not a bare `lf.depth < 2` ("depth 1 is covered by the static paths"):
            // that is true only for ARRAYS -- collectStructArrayInner is reached solely
            // from the ArrayProperty branch -- so a struct-sided TSet<FStruct> or
            // TMap<K, FStruct> element would be covered by neither the static index nor
            // this pass, and an everyday TMap<FName, FItemData> inventory count would be
            // unfindable with Deep ON as well as OFF. The two sibling
            // consumers have the same shape: the snapshot path tests
            // `leafName.empty() && depth < 2`, and the group scan uses `depth < 1`.
            // `!sci->fieldCapHit` guards the predicate's own premise: it answers
            // "does the STATIC INDEX reach this leaf", which is only meaningful if
            // that index was built completely. A class truncated at the cap falls
            // through to emitting rather than trusting coverage it may not have.
            if (!sci->fieldCapHit
                && DeepLeafCoveredByStaticScanIndex(lf.depth, lf.kind, lf.leafName.empty())) return;
            // A vector scan is for the whole structs alone, each read at its own width.
            if (isVector && (lf.leafType != "StructProperty" || !Radar::IsSupportedVectorWidth(lf.leafSize))) return;

            bool typeOk = false;
            for (const auto& t : acceptedTypes) if (lf.leafType == t) { typeOk = true; break; }

            std::string disp = lf.arrayPath;
            disp += '['; disp += std::to_string(lf.elemIndex); disp += ']';
            if (!lf.leafName.empty()) { disp += '.'; disp += lf.leafName; }

            uint8_t readBuf[Radar::VECTOR_CANON_BYTES] = {};
            if (isVector) {
                double cur[3];
                if (!Macht::ReadBytesSafe(lf.leafAddr, readBuf, static_cast<size_t>(lf.leafSize))) return;
                if (!Radar::DecodeVectorBytes(readBuf, lf.leafSize, cur)) return;
                if (!Radar::CompareVectorPredicate(st, cur, targetVec, targetVec2Ptr, roundMode)) return;
                uint8_t canon[Radar::VECTOR_CANON_BYTES];
                Radar::StoreVectorCanonical(cur, canon);
                emitCandidate(lf.leafAddr, ensureDeepDescriptor(disp, lf.leafType, lf, lf.leafSize), -1, /*containerNum=*/-1, canon, sizeof(canon), nullptr);
            } else if (isString) {
                if (!typeOk) return;
                std::string readStr;
                if (!ReadScanString(lf.leafType, lf.leafAddr, readStr)) return;
                if (!Radar::CompareStringPredicate(st, readStr, targetString, caseSensitive)) return;
                emitCandidate(lf.leafAddr, ensureDeepDescriptor(disp, lf.leafType, lf), -1, /*containerNum=*/-1, nullptr, 0, &readStr);
            } else if (isMulti) {
                Radar::DataType mdt = dt;
                const Radar::NumericTargetSet::Entry* mtgt = nullptr; const uint8_t* mtgt2 = nullptr;
                if (!multiResolve(lf.leafType, mdt, mtgt, mtgt2)) return;
                size_t sz = Radar::SizeOf(mdt);
                if (!Macht::ReadBytesSafe(lf.leafAddr, readBuf, sz)) return;
                if (!Radar::ComparePredicate(mdt, st, readBuf, mtgt, mtgt2, roundMode)) return;
                emitCandidate(lf.leafAddr, ensureDeepDescriptor(disp, lf.leafType, lf), -1, /*containerNum=*/-1, readBuf, sz, nullptr);
            } else {
                if (!typeOk) return;
                if (!Macht::ReadBytesSafe(lf.leafAddr, readBuf, dtSize)) return;
                boolBit(readBuf, lf.boolMask);
                if (!Radar::ComparePredicate(dt, st, readBuf, targetBytes, target2Bytes, roundMode)) return;
                emitCandidate(lf.leafAddr, ensureDeepDescriptor(disp, lf.leafType, lf), -1, /*containerNum=*/-1, readBuf, dtSize, nullptr);
            }
        };

        for (auto& sf : sci->fields) {
            if (static_cast<int32_t>(tr.candidates.size()) >= maxResults) break;
            bool there = true;   // every optional it is in is set
            for (const int32_t at : sf.objectFlags) {
                uint8_t isSet = 0;
                if (!readBody(at, &isSet, 1) || isSet == 0) { there = false; break; }
            }
            if (!there) continue;

            // TArray<T> path. Read the TArray header (Data,
            // Num, Max), defensively validate, then iterate elements
            // and emit one candidate per match.
            if (sf.container == ScanContainer::Array) {
                uintptr_t arrayDataPtr = 0;
                int32_t   arrayNum     = 0;
                int32_t   arrayMax     = 0;
                if (!Macht::ReadSafe(obj + sf.offset, arrayDataPtr)) continue;
                if (!Macht::ReadSafe(obj + sf.offset + 8, arrayNum)) continue;
                if (!Macht::ReadSafe(obj + sf.offset + 12, arrayMax)) continue;

                // Safety circuit-breakers (memory project_value_search_caveats):
                //   - Negative or absurdly-large Num is a corrupted /
                //     freed-memory marker; skip with a single LOG_WARN
                //     so we surface pathological data without spamming.
                //   - Max must be >= Num for a valid TArray; mismatch
                //     signals corruption (or OptionalProperty being
                //     misread as TArray).
                //   - Empty array (Num == 0) is fine, just skip the
                //     iteration; Data ptr may be null in that case.
                constexpr int32_t kMaxElementsPerArray = 10'000'000;
                if (arrayNum < 0 || arrayNum > kMaxElementsPerArray) {
                    LOG_WARN("Radar: skipping TArray with Num=%d on field '%s' at 0x%llX (instance 0x%llX)",
                             arrayNum, sf.name.c_str(),
                             (unsigned long long)(obj + sf.offset),
                             (unsigned long long)obj);
                    continue;
                }
                if (arrayNum == 0) continue;
                if (arrayMax < arrayNum) continue;
                if (!arrayDataPtr) continue;

                // The element display name "Field[idx]" is reconstructed at
                // serialization time from the shared descriptor + elementIndex.
                for (int32_t idx = 0; idx < arrayNum; ++idx) {
                    if (static_cast<int32_t>(tr.candidates.size()) >= maxResults) break;
                    // A pathological 10M-element array would otherwise pin this
                    // worker far past the deadline and ignore a cancel; poll the
                    // shared deadline/cancel flag every 4K elements (Tot sets
                    // deadlineHit via the ParallelGObjectsScan watcher).
                    if ((idx & 0xFFF) == 0) {
                        if (deadlineHit.load(std::memory_order_relaxed)) return;
                        if (Tot::Requested()) { deadlineHit.store(true, std::memory_order_relaxed); return; }
                        if (std::chrono::steady_clock::now() - t0 > kDeadline) {
                            deadlineHit.store(true, std::memory_order_relaxed);
                            return;
                        }
                    }
                    scanElement(sf, arrayDataPtr + static_cast<uintptr_t>(idx) * sf.elemStride, idx,
                                /*containerNum=*/arrayNum);
                }
                continue;
            }

            // Struct-array-inner path: a leaf field INSIDE a
            // TArray<FStruct> element (e.g. SaveSlotList[1].GP). Same TArray
            // header read as Array, but the value sits at
            // arrayData + idx*elemStride + structInnerOffset (an element-relative
            // leaf offset, possibly through direct sub-structs).
            if (sf.container == ScanContainer::StructArrayInner) {
                uintptr_t arrayDataPtr = 0;
                int32_t   arrayNum     = 0;
                int32_t   arrayMax     = 0;
                if (!Macht::ReadSafe(obj + sf.offset, arrayDataPtr)) continue;
                if (!Macht::ReadSafe(obj + sf.offset + 8, arrayNum)) continue;
                if (!Macht::ReadSafe(obj + sf.offset + 12, arrayMax)) continue;

                constexpr int32_t kMaxElementsPerArray = 10'000'000;
                if (arrayNum < 0 || arrayNum > kMaxElementsPerArray) {
                    LOG_WARN("Radar: skipping struct TArray with Num=%d on field '%s' at 0x%llX (instance 0x%llX)",
                             arrayNum, sf.name.c_str(),
                             (unsigned long long)(obj + sf.offset),
                             (unsigned long long)obj);
                    continue;
                }
                if (arrayNum == 0) continue;
                if (arrayMax < arrayNum) continue;
                if (!arrayDataPtr) continue;

                for (int32_t idx = 0; idx < arrayNum; ++idx) {
                    if (static_cast<int32_t>(tr.candidates.size()) >= maxResults) break;
                    if ((idx & 0xFFF) == 0) {
                        if (deadlineHit.load(std::memory_order_relaxed)) return;
                        if (Tot::Requested()) { deadlineHit.store(true, std::memory_order_relaxed); return; }
                        if (std::chrono::steady_clock::now() - t0 > kDeadline) {
                            deadlineHit.store(true, std::memory_order_relaxed);
                            return;
                        }
                    }
                    const uintptr_t valueAt = arrayDataPtr + static_cast<uintptr_t>(idx) * sf.elemStride
                                                           + static_cast<uintptr_t>(sf.structInnerOffset);
                    if (!AllFlagsSet(sf.valueFlags, valueAt)) continue;
                    scanElement(sf, valueAt, idx, /*containerNum=*/arrayNum);
                }
                continue;
            }

            // TSet<T> / TMap<K,V>(key|value) path. Walk the FSet/
            // FMapProperty's TSparseArray (allocated slots only); the value
            // lives at slot_base + slotOff (0 for Set / Map key, valueOffset
            // for Map value). The sparse Data buffer holds freed slots too,
            // so IsSparseIndexAllocated skips them. Element addresses are raw
            // (like TArray) — refine re-anchors them via Radar::ValueAnchor::
            // SparseElement, which re-reads the header and re-tests THIS slot's
            // allocation bit rather than trusting the stored address: a realloc
            // does not just drop the candidate -- a freed sparse
            // slot is REUSED in place and reads as a live value.
            if (sf.container == ScanContainer::Set
                || sf.container == ScanContainer::MapKey
                || sf.container == ScanContainer::MapValue) {
                if (sf.elemStride <= 0) continue;
                Macht::TSparseArrayView sa;
                if (!Macht::ReadTSparseArray(obj + sf.offset, sa)) continue;
                if (sa.MaxIndex <= 0 || !sa.Data) continue;
                const int32_t slotOff = (sf.container == ScanContainer::MapValue)
                                          ? sf.valueOffset : 0;
                for (int32_t e = 0; e < sa.MaxIndex; ++e) {
                    if (static_cast<int32_t>(tr.candidates.size()) >= maxResults) break;
                    // Poll the shared deadline/cancel flag every 4K slots so a huge
                    // TSet/TMap can't hold this worker past the deadline or a cancel.
                    if ((e & 0xFFF) == 0) {
                        if (deadlineHit.load(std::memory_order_relaxed)) return;
                        if (Tot::Requested()) { deadlineHit.store(true, std::memory_order_relaxed); return; }
                        if (std::chrono::steady_clock::now() - t0 > kDeadline) {
                            deadlineHit.store(true, std::memory_order_relaxed);
                            return;
                        }
                    }
                    if (!Macht::IsSparseIndexAllocated(sa, e)) continue;
                    scanElement(sf,
                        sa.Data + static_cast<int64_t>(e) * sf.elemStride + slotOff, e,
                        /*containerNum=*/sa.MaxIndex);
                }
                continue;
            }

            // TOptional<T> unset gate. The wrapped value lives at
            // field+0 (read like a direct leaf below), but for a non-intrusive
            // optional it's only meaningful when the trailing bIsSet byte is
            // set — skip unset slots so a scan for 0 / stale bytes doesn't
            // false-hit. optionalFlagOffset is -1 for ordinary leaf fields.
            if (sf.optionalFlagOffset >= 0) {
                uint8_t isSet = 0;
                if (!readBody(sf.offset + sf.optionalFlagOffset, &isSet, 1)
                    || isSet == 0)
                    continue;
            }
            // [A2-TOPTIONAL-VALUESCAN] An INTRUSIVE optional has no flag byte: "unset" is a special value of T itself,
            // so test that sentinel before the bytes are read as a value. An unreadable slot is skipped too.
            if (sf.optionalSentinel != Ubel::OptionalUnsetSentinel::None) {
                // [A2-SENTINEL-OVERREAD] Read what the sentinel needs, never a flat 16: an intrusive optional is
                // exactly sizeof(T), so 16 bytes would run past an 8-byte TOptional<FName>, and a read that crossed
                // into an unmapped page would fail -- indistinguishable from "unset", so a SET optional would be
                // dropped on some instances of a class and not others. sf.size is the field's own width (f.Size at
                // emit time).
                uint8_t v16[16] = {};
                int32_t need = Ubel::SentinelBytesNeeded(sf.optionalSentinel);
                if (sf.size > 0 && sf.size < need) need = sf.size;
                if (need <= 0
                    || !readBody(sf.offset, v16, static_cast<size_t>(need))
                    || Ubel::IntrusiveOptionalIsUnset(sf.optionalSentinel, v16))
                    continue;
            }

            uintptr_t valueAddr = obj + sf.offset;
            // Sized for the widest value read through it: a 24-byte LWC vector.
            uint8_t  readBuf[Radar::VECTOR_CANON_BYTES] = {};
            std::string readStr;

            if (isString) {
                // An empty string is tested too: the target may be "" (an Exact search for empty).
                if (!ReadScanString(sf.typeName, obj + sf.offset, readStr)) continue;
                if (!Radar::CompareStringPredicate(st, readStr, targetString, caseSensitive)) continue;
                emitCandidate(valueAddr, ensureDescriptor(sf), -1, /*containerNum=*/-1, nullptr, 0, &readStr);
                continue;
            }
            if (isVector) {
                // Vector / Rotator: read the field's OWN reflected width from
                // the struct start — 12 (3xfloat) or 24 (3xdouble LWC) — and
                // decode to the canonical triple the target is already in.
                double cur[3];
                if (!readBody(sf.offset, readBuf, static_cast<size_t>(sf.vectorWidth))) continue;
                if (!Radar::DecodeVectorBytes(readBuf, sf.vectorWidth, cur)) continue;
                if (!Radar::CompareVectorPredicate(st, cur, targetVec, targetVec2Ptr, roundMode)) continue;
                uint8_t canon[Radar::VECTOR_CANON_BYTES];
                Radar::StoreVectorCanonical(cur, canon);
                emitCandidate(valueAddr, ensureDescriptor(sf), -1, /*containerNum=*/-1, canon, sizeof(canon), nullptr);
                continue;
            }

            if (isMulti) {
                // Resolve this field's own width + matching target; skip
                // if the value can't fit it. Compare with the per-field
                // DataType so an int field compares as int, a float field
                // as float — no byte-reinterpret.
                Radar::DataType memberDt;
                const Radar::NumericTargetSet::Entry* mtgt = nullptr;
                const uint8_t* mtgt2 = nullptr;
                if (!multiResolve(sf.typeName, memberDt, mtgt, mtgt2)) continue;
                size_t msz = Radar::SizeOf(memberDt);
                if (!readBody(sf.offset, readBuf, msz)) continue;
                if (!Radar::ComparePredicate(memberDt, st, readBuf, mtgt, mtgt2, roundMode)) continue;
                emitCandidate(valueAddr, ensureDescriptor(sf), -1, /*containerNum=*/-1, readBuf, msz, nullptr);
                continue;
            }

            if (!readBody(sf.offset, readBuf, dtSize)) continue;

            // BoolProperty bitfield normalisation. The bytes we
            // store as prevValue must reflect the LOGICAL bool
            // (0/1), not the raw shared byte, so Changed /
            // Unchanged refines compare on a stable value even
            // when sibling bits flip.
            boolBit(readBuf, sf.boolFieldMask);

            if (!Radar::ComparePredicate(dt, st, readBuf, targetBytes, target2Bytes, roundMode)) continue;
            emitCandidate(valueAddr, ensureDescriptor(sf), -1, /*containerNum=*/-1, readBuf, dtSize, nullptr);
        }

        // Deeply-nested container values. The static fields above
        // reach depth-1 struct-array leaves (StructArrayInner) + top-level leaf-
        // containers (the TArray<leaf> branch); this recursive pass reaches a
        // value > 1 container level deep (e.g. SaveSlotList[1].MsTuneData.
        // MsTunes[0].WeaponTuneList[0].Tunes[N]). Gated per class (needsDeepWalk)
        // so the common case — no struct-element container nesting — pays nothing.
        if (sci->needsDeepWalk && static_cast<int32_t>(tr.candidates.size()) < maxResults) {
            WalkLeafLimits dlim;
            dlim.maxDepth = 4;
            dlim.maxElems = 256;
            // Same deterministic per-object element cap as snapshot:
            // a single deeply-nested wide object can't monopolise the global
            // scan budget. The 15s wall-clock deadline below remains the global
            // backstop across all objects.
            dlim.maxTotalElems = kDeepWalkMaxTotalElems;
            if (isVector) dlim.wholeStructs = &acceptedStructNames;
            int64_t deepVisited = 0;
            dlim.aborted  = [&] {
                if (deadlineHit.load(std::memory_order_relaxed)) return true;
                if (Tot::Requested()) { deadlineHit.store(true, std::memory_order_relaxed); return true; }
                if (std::chrono::steady_clock::now() - t0 > kDeadline) {
                    deadlineHit.store(true, std::memory_order_relaxed); return true;
                }
                return false;
            };
            WalkContainerLeaves(obj, cls, /*pathPrefix*/ "", /*depth*/ 0, dlim, deepEmit, &deepVisited);
        }

        // === Native-C: scan this object's UNMANAGED holes ===
        // The reflected loop above covered every UPROPERTY; this pass tests the
        // requested numeric value at the user's width across the byte ranges no
        // property covers (where native, non-UPROPERTY C++ members live). Holes +
        // window are precomputed per class (sci->nativeHoles). Read the window
        // ONCE (SEH-safe) and probe in-buffer; on a faulting read (rare unmapped
        // tail) skip native for this object — its reflected matches are unaffected.
        if (nativeEligible && !sci->nativeHoles.empty()
            && static_cast<int32_t>(tr.candidates.size()) < maxResults) {
            const int32_t winStart = sci->nativeWinStart;
            const int32_t winEnd   = sci->nativeWinEnd;
            nativeBuf.resize(static_cast<size_t>(winEnd - winStart));
            if (Macht::ReadBytesSafe(obj + winStart, nativeBuf.data(), nativeBuf.size())) {
                // Intern a synthetic raw descriptor for (this class, offset, width).
                auto ensureRawDescriptor = [&](int32_t offset, Radar::DataType width) -> uint32_t {
                    const char* canon = Radar::PropertyTypeNameOf(width);
                    std::string key = sci->className;
                    key += '\x02'; key += std::to_string(offset);
                    key += '\x02'; key += canon;
                    auto rit = rawDescriptors.find(key);
                    if (rit != rawDescriptors.end()) return rit->second;
                    Radar::FieldDescriptor d;
                    d.className     = sci->className;
                    d.definingClassName = "";   // unmanaged — no declaring class
                    char nb[32];
                    snprintf(nb, sizeof(nb), "<raw@0x%X>", offset);
                    d.fieldName     = nb;
                    d.fieldType     = canon;   // canonical -> refine round-trips
                    d.fieldOffset   = offset;
                    d.boolFieldMask = 0xFF;
                    d.isNativeC     = true;
                    d.guessedType   = Radar::NameOf(width);
                    uint32_t idx = static_cast<uint32_t>(tr.descriptors.size());
                    tr.descriptors.push_back(std::move(d));
                    rawDescriptors.emplace(std::move(key), idx);
                    return idx;
                };

                // Bounds keep a single wide object from monopolising the scan:
                // emitted native candidates and offset probes are both capped per
                // object (the global maxResults + deadline still apply).
                constexpr int32_t kMaxRawPerObj = 256;
                constexpr int32_t kMaxRawProbes = 32768;
                int32_t rawEmitted = 0, probes = 0;

                for (const auto& hole : sci->nativeHoles) {
                    if (rawEmitted >= kMaxRawPerObj || probes >= kMaxRawProbes) break;
                    if (static_cast<int32_t>(tr.candidates.size()) >= maxResults) break;
                    int32_t off = (hole.start + (nativeStride - 1)) & ~(nativeStride - 1);
                    for (; off < hole.end; off += nativeStride) {
                        if (rawEmitted >= kMaxRawPerObj || probes >= kMaxRawProbes) break;
                        if (static_cast<int32_t>(tr.candidates.size()) >= maxResults) break;
                        ++probes;
                        const uint8_t* p = nativeBuf.data() + (off - winStart);
                        if (isMulti) {
                            // Test each member width that fits and whose target the
                            // user's value can represent (one candidate per match).
                            for (const auto& e : multiTargets->entries) {
                                size_t msz = Radar::SizeOf(e.dt);
                                if (msz == 0 || off + static_cast<int32_t>(msz) > hole.end) continue;
                                const uint8_t* mtgt2 = nullptr;
                                if (st == Radar::ScanType::Between) {
                                    mtgt2 = multiTargets2 ? multiTargets2->Find(e.dt) : nullptr;
                                    if (!mtgt2) continue;
                                }
                                if (!Radar::ComparePredicate(e.dt, st, p, &e, mtgt2, roundMode)) continue;
                                emitCandidate(obj + off, ensureRawDescriptor(off, e.dt), -1, /*containerNum=*/-1, p, msz, nullptr);
                                if (++rawEmitted >= kMaxRawPerObj) break;
                            }
                        } else {
                            if (off + static_cast<int32_t>(dtSize) > hole.end) break;  // width can't fit the hole's tail
                            if (!Radar::ComparePredicate(dt, st, p, targetBytes, target2Bytes, roundMode)) continue;
                            emitCandidate(obj + off, ensureRawDescriptor(off, dt), -1, /*containerNum=*/-1, p, dtSize, nullptr);
                            ++rawEmitted;
                        }
                    }
                }
            }
        }

        // === Native-C deep: UNMANAGED holes INSIDE struct-array elements ===
        // The object-body native pass above only covers [header, PropertiesSize) of
        // the object itself — a struct-array element lives in the TArray's OWN heap
        // buffer, outside that window, so a native (non-UPROPERTY) value inside a
        // 0-reflected-field element struct (e.g. CustomAbilityEffectDuration's elapsed
        // seconds) is unreachable by both the reflected deep pass (no fields to emit)
        // and the object-body native pass. When Deep + Native-C are BOTH on, walk each
        // struct-element container of this class and probe each element's holes (the
        // bytes its element struct does not reflect — the whole element for a 0-field
        // struct) for the target value. Self-contained: reuses GetClassContainers +
        // Ubel::ComputeClassHoles; the shared WalkContainerLeaves (also used by group
        // scan) is untouched. Bounded per container + per object; honors the deadline.
        if (nativeEligible && deep
            && static_cast<int32_t>(tr.candidates.size()) < maxResults) {
            // Native-C analog of ensureDeepDescriptor: like the deep REFLECTED path,
            // the element index is baked into the descriptor display name (and key) and
            // candidates pass elementIndex=-1 (the path string is the full identity) —
            // this matches the established deep-leaf convention. Bounded by the per-
            // object emit cap below, so the descriptor pool stays small. The only
            // difference vs ensureDeepDescriptor is isNativeC=true + guessedType.
            auto ensureDeepRawDescriptor =
                [&](const ContainerCacheEntry& cfe, int32_t elemIdx, int32_t off,
                    Radar::DataType width) -> uint32_t {
                const std::string& path = cfe.name;
                const char* canon = Radar::PropertyTypeNameOf(width);
                std::vector<Radar::FlagPath> above;
                for (const int32_t at : cfe.setFlags) above.push_back({ static_cast<int64_t>(cfe.offset) + at });
                std::string key = sci->className; key += '\x03'; key += path; key += FlagKey(above, {}); key += '\x03';
                key += std::to_string(elemIdx); key += '\x03';
                key += std::to_string(off);     key += '\x03'; key += canon;
                auto it = deepRawDescriptors.find(key);
                if (it != deepRawDescriptors.end()) return it->second;
                Radar::FieldDescriptor d;
                d.className         = sci->className;
                d.definingClassName = "";          // unmanaged — no declaring class
                char nb[96];
                snprintf(nb, sizeof(nb), "%s[%d].<raw@0x%X>", path.c_str(), elemIdx, off);
                d.fieldName     = nb;
                d.fieldType     = canon;            // canonical -> refine round-trips
                d.fieldOffset   = 0;                // deep leaf: object-relative offset n/a
                d.boolFieldMask = 0xFF;
                d.isNativeC     = true;
                d.guessedType   = Radar::NameOf(width);
                d.objectFlags   = std::move(above);
                uint32_t idx = static_cast<uint32_t>(tr.descriptors.size());
                tr.descriptors.push_back(std::move(d));
                deepRawDescriptors.emplace(std::move(key), idx);
                return idx;
            };

            constexpr int32_t kMaxDeepRawElems = 4096;  // elements probed per container
            constexpr int32_t kMaxDeepRawEmit  = 256;   // candidates emitted per object
            int32_t deepRawEmitted = 0;
            std::vector<uint8_t> elemBuf;

            const auto& containers = GetClassContainers(cls);
            for (const auto& cfe : containers) {
                if (deepRawEmitted >= kMaxDeepRawEmit) break;
                if (static_cast<int32_t>(tr.candidates.size()) >= maxResults) break;
                if (cfe.stride <= 0) continue;
                // Only struct-element sides (array/set element, or map value struct).
                uintptr_t elemStruct = (cfe.kind == ContainerKind::Map) ? cfe.valueStruct : cfe.elemStruct;
                int32_t   regionOff  = (cfe.kind == ContainerKind::Map) ? cfe.valueOffset : 0;
                if (!elemStruct) continue;

                // Holes = the element struct's bytes NOT covered by a reflected field
                // (the native region). For a 0-UPROPERTY struct that's the whole
                // element; for a partially-reflected struct only its gaps.
                const ClassInfo& eci = Ubel::WalkClassEx(elemStruct);   // memoized — by ref
                const int32_t maxRegion = cfe.stride - regionOff;   // bytes available to this side
                int32_t structSize = eci.PropertiesSize;
                if (structSize <= 0)        structSize = maxRegion;
                if (structSize > maxRegion) structSize = maxRegion;  // never read past the element slot
                if (structSize <= 0 || structSize > 0x10000) continue;
                auto holes = Ubel::ComputeClassHoles(eci, 0, structSize);
                if (holes.empty()) continue;

                // Read the container header (mirror WalkContainerLeaves' guards).
                uintptr_t fieldAddr = obj + cfe.offset;
                if (!AllFlagsSet(cfe.setFlags, fieldAddr)) continue;   // [A2-TOPTIONAL-STRUCT-DESCENT]
                uintptr_t bufData = 0; int32_t slots = 0;
                Macht::TSparseArrayView sa{};
                const bool isSparse = (cfe.kind != ContainerKind::Array);
                if (cfe.kind == ContainerKind::Array) {
                    Macht::TArrayView arr;
                    if (!Macht::ReadTArray(fieldAddr, arr)) continue;
                    if (arr.Count <= 0 || !arr.Data || arr.Max <= 0 || arr.Max > Grimoire::SANITY_MAX_CONTAINER_CAPACITY) continue;
                    bufData = arr.Data; slots = arr.Count;
                } else {
                    if (!Macht::ReadTSparseArray(fieldAddr, sa)) continue;
                    if (sa.MaxCapacity <= 0 || !sa.Data || sa.MaxCapacity > Grimoire::SANITY_MAX_CONTAINER_CAPACITY) continue;
                    bufData = sa.Data; slots = sa.MaxIndex;
                }
                if (slots <= 0) continue;

                elemBuf.resize(static_cast<size_t>(structSize));
                const int32_t probe = slots < kMaxDeepRawElems ? slots : kMaxDeepRawElems;
                for (int32_t e = 0; e < probe; ++e) {
                    if (deepRawEmitted >= kMaxDeepRawEmit) break;
                    if (static_cast<int32_t>(tr.candidates.size()) >= maxResults) break;
                    if ((e & 0xFFF) == 0) {
                        if (deadlineHit.load(std::memory_order_relaxed)) break;
                        if (Tot::Requested()) { deadlineHit.store(true, std::memory_order_relaxed); break; }
                        if (std::chrono::steady_clock::now() - t0 > kDeadline) {
                            deadlineHit.store(true, std::memory_order_relaxed); break;
                        }
                    }
                    if (isSparse && !Macht::IsSparseIndexAllocated(sa, e)) continue;
                    uintptr_t elemBase = bufData + static_cast<int64_t>(e) * cfe.stride + regionOff;
                    if (!Macht::ReadBytesSafe(elemBase, elemBuf.data(), elemBuf.size())) continue;

                    for (const auto& hole : holes) {
                        if (deepRawEmitted >= kMaxDeepRawEmit) break;
                        int32_t off = (hole.start + (nativeStride - 1)) & ~(nativeStride - 1);
                        for (; off < hole.end; off += nativeStride) {
                            if (deepRawEmitted >= kMaxDeepRawEmit) break;
                            if (static_cast<int32_t>(tr.candidates.size()) >= maxResults) break;
                            const uint8_t* p = elemBuf.data() + off;
                            if (isMulti) {
                                for (const auto& me : multiTargets->entries) {
                                    size_t msz = Radar::SizeOf(me.dt);
                                    if (msz == 0 || off + static_cast<int32_t>(msz) > hole.end) continue;
                                    const uint8_t* mtgt2 = nullptr;
                                    if (st == Radar::ScanType::Between) {
                                        mtgt2 = multiTargets2 ? multiTargets2->Find(me.dt) : nullptr;
                                        if (!mtgt2) continue;
                                    }
                                    if (!Radar::ComparePredicate(me.dt, st, p, &me, mtgt2, roundMode)) continue;
                                    emitCandidate(elemBase + off,
                                                  ensureDeepRawDescriptor(cfe, e, off, me.dt),
                                                  -1, /*containerNum=*/-1, p, msz, nullptr);
                                    if (++deepRawEmitted >= kMaxDeepRawEmit) break;
                                }
                            } else {
                                if (off + static_cast<int32_t>(dtSize) > hole.end) break;
                                if (!Radar::ComparePredicate(dt, st, p, targetBytes, target2Bytes, roundMode)) continue;
                                emitCandidate(elemBase + off,
                                              ensureDeepRawDescriptor(cfe, e, off, dt),
                                              -1, /*containerNum=*/-1, p, dtSize, nullptr);
                                ++deepRawEmitted;
                            }
                        }
                    }
                }
            }
        }
    }
    }, /*maxThreads=*/ parallel ? 0 : 1);  // ParallelGObjectsScan (1 = serial when toggle off)

    // Fold per-thread stats: each class once, however many threads met it.
    std::unordered_set<uintptr_t> classesSearched;
    for (auto& tr : scan.perThread) {
        result.stats.scannedObjects += tr.scannedObjects;
        classesSearched.insert(tr.classesSearched.begin(), tr.classesSearched.end());
    }

    // Merge per-thread candidate + descriptor + instance pools in ascending
    // tid order — preserves the serial "scan ascending, stop at maxResults"
    // invariant (same as ConcatTruncate, which we can't use here because the
    // candidate indices need remapping). Each thread's descriptorIdx /
    // instanceIdx are LOCAL to that thread's pools; offset them by the
    // running pool base as the pools concatenate. Cross-thread dedup is
    // intentionally skipped: descriptors are a few hundred per thread (minor
    // duplication) and a given object is scanned by exactly one thread (so
    // instances never duplicate across threads). A handful of descriptors
    // referenced only by truncated candidates may carry over unused — cheap.
    for (auto& tr : scan.perThread) {
        if (static_cast<int32_t>(result.candidates.size()) >= maxResults) break;
        const uint32_t descBase = static_cast<uint32_t>(result.descriptors.size());
        const uint32_t instBase = static_cast<uint32_t>(result.instances.size());
        for (auto& d : tr.descriptors) result.descriptors.push_back(std::move(d));
        for (auto& ins : tr.instances) result.instances.push_back(std::move(ins));
        for (auto& c : tr.candidates) {
            if (static_cast<int32_t>(result.candidates.size()) >= maxResults) break;
            c.descriptorIdx += descBase;
            c.instanceIdx   += instBase;
            result.candidates.push_back(std::move(c));
        }
    }
    result.stats.scannedClasses = static_cast<int32_t>(classesSearched.size());
    result.stats.deadlineHit    = scan.incomplete();
    // Reflect a maxResults cap hit too (mirrors the group scan): the candidate
    // set — and the class histogram built from it — is then a lower bound, so the
    // UI's "counts are partial / truncated" warning must show. The walk self-caps
    // per thread, so reaching maxResults means more matches existed.
    if (static_cast<int32_t>(result.candidates.size()) >= maxResults)
        result.stats.deadlineHit = true;

    auto dtms = std::chrono::duration_cast<std::chrono::milliseconds>(
                    std::chrono::steady_clock::now() - t0).count();
    result.stats.durationMs = static_cast<int64_t>(dtms);

    LOG_INFO("Radar: First Scan complete -- %d candidates in %lld ms (%d objects, %d classes searched, %d thread(s)%s)",
             static_cast<int>(result.candidates.size()),
             static_cast<long long>(dtms),
             result.stats.scannedObjects,
             static_cast<int>(classesSearched.size()), scan.nthreads,
             result.stats.deadlineHit ? ", DEADLINE HIT" : "");
    return result;
}

ValueScanStats RefineCandidates(
    Radar::DataType                            dt,
    Radar::ScanType                            st,
    const uint8_t*                                 targetBytes,
    const uint8_t*                                 target2Bytes,
    std::vector<Radar::Candidate>&             candidates,
    const std::vector<Radar::FieldDescriptor>& descriptors,
    const std::vector<Radar::InstanceRecord>&  instances,
    Radar::RoundMode                               roundMode,
    const std::string&                             targetString,
    bool                                           caseSensitive,
    const Radar::NumericTargetSet*             multiTargets,
    const Radar::NumericTargetSet*             multiTargets2)
{
    ValueScanStats stats;
    auto t0 = std::chrono::steady_clock::now();

    const bool isString = Radar::IsStringDataType(dt);
    const bool isVector = Radar::IsVectorDataType(dt);
    const bool isMulti  = Radar::IsMultiNumericDataType(dt);
    const size_t dtSize = Radar::SizeOf(dt);
    // Vectors report SizeOf 0 (variable per field — see Radar::SizeOf); their
    // width comes from each candidate's descriptor, so they must not be caught
    // by the fixed-width guard.
    if (!isString && !isMulti && !isVector && dtSize == 0) return stats;

    const bool usePrev = Radar::IsPrevValueScanType(st);
    if (isMulti) {
        // Targeted multi-numeric refine needs the pre-parsed target set;
        // prev-value predicates compare against each candidate's snapshot.
        if (!usePrev && (!multiTargets || multiTargets->entries.empty())) return stats;
        if (!usePrev && st == Radar::ScanType::Between
            && (!multiTargets2 || multiTargets2->entries.empty())) return stats;
    } else if (!isString) {
        if (!usePrev && !targetBytes) return stats;
        if (st == Radar::ScanType::Between && !target2Bytes) return stats;
    }

    // Canonical (3-double) vector target, decoded once — same contract as the
    // first scan. On a prev-value refine the comparison target is the
    // candidate's own stored snapshot, which is already canonical.
    double targetVec[3]  = { 0.0, 0.0, 0.0 };
    double targetVec2[3] = { 0.0, 0.0, 0.0 };
    if (isVector) {
        if (targetBytes)
            Radar::DecodeVectorBytes(targetBytes, Radar::VECTOR_CANON_BYTES, targetVec);
        if (target2Bytes)
            Radar::DecodeVectorBytes(target2Bytes, Radar::VECTOR_CANON_BYTES, targetVec2);
    }
    const double* targetVec2Ptr = target2Bytes ? targetVec2 : nullptr;

    const int32_t initialSize = static_cast<int32_t>(candidates.size());

    std::vector<Radar::Candidate> kept;
    kept.reserve(candidates.size());

    // === re-anchor container-element candidates ================
    // Read each container header ONCE per pass: N candidates in one TArray share
    // one header, and a refine over 100K candidates must not pay N reads for it.
    struct HeaderSnapshot {
        bool                    ok     = false;
        uintptr_t               data   = 0;
        int32_t                 num    = 0;
        Macht::TSparseArrayView sa;             // populated for sparse only
    };
    std::unordered_map<uintptr_t, HeaderSnapshot> headerCache;
    auto headerFor = [&](uintptr_t headerAddr, bool sparse) -> const HeaderSnapshot& {
        auto it = headerCache.find(headerAddr);
        if (it != headerCache.end()) return it->second;
        HeaderSnapshot hs;
        if (sparse) {
            if (Macht::ReadTSparseArray(headerAddr, hs.sa)) {
                hs.ok = true; hs.data = hs.sa.Data; hs.num = hs.sa.MaxIndex;
            }
        } else {
            Macht::TArrayView av;
            if (Macht::ReadTArray(headerAddr, av)) {
                hs.ok = true; hs.data = av.Data; hs.num = av.Count;
            }
        }
        return headerCache.emplace(headerAddr, hs).first->second;
    };
    int32_t reanchorDropped = 0, reanchorRepointed = 0;

    for (auto& c : candidates) {
        // Per-(class,field) metadata (fieldType / boolFieldMask) lives in
        // the shared descriptor pool the candidate indexes into.
        const Radar::FieldDescriptor& desc = descriptors[c.descriptorIdx];

        // Before the container is read: one an optional let go keeps its old header.
        if (!AllFlagsSet(desc.objectFlags, instances[c.instanceIdx].instanceAddr)) continue;

        // Re-anchor BEFORE any read of c.addr — every branch below reads it, and a
        // container element's stored address can be stale in a way that still reads
        // cleanly (see Radar::RefineContainerAnchor). `Unknown` (deep / group /
        // native-raw) and `Direct` fall straight through, unchanged.
        if (desc.anchor == Radar::ValueAnchor::ArrayElement
            || desc.anchor == Radar::ValueAnchor::SparseElement) {
            const bool sparse = (desc.anchor == Radar::ValueAnchor::SparseElement);
            const uintptr_t headerAddr =
                instances[c.instanceIdx].instanceAddr + desc.fieldOffset;
            const HeaderSnapshot& hs = headerFor(headerAddr, sparse);
            if (!hs.ok) { ++reanchorDropped; continue; }   // container gone / unreadable

            // The scan-time buffer base is EXACT from what we already store —
            // c.addr was built as base + idx*stride + intra — so it costs no bytes
            // on the candidate.
            const uintptr_t dataAtScan = c.addr
                - static_cast<uintptr_t>(static_cast<int64_t>(c.elementIndex) * desc.elemStride)
                - static_cast<uintptr_t>(desc.elemIntra);
            const bool slotAlloc =
                !sparse || Macht::IsSparseIndexAllocated(hs.sa, c.elementIndex);

            switch (Radar::RefineContainerAnchor(desc.anchor, c.elementIndex,
                                                 c.containerNum, dataAtScan,
                                                 hs.data, hs.num, slotAlloc)) {
                case Radar::RefineAnchorVerdict::Drop:
                    ++reanchorDropped;
                    continue;
                case Radar::RefineAnchorVerdict::Repoint:
                    c.addr = Radar::ContainerElemAddr(hs.data, c.elementIndex,
                                                      desc.elemStride, desc.elemIntra);
                    c.containerNum = hs.num;
                    ++reanchorRepointed;
                    break;
                case Radar::RefineAnchorVerdict::KeepAddress:
                    c.containerNum = hs.num;   // keep the stamp current for the NEXT refine
                    break;
            }
        }
        // [A2-TOPTIONAL-REFINE] The TOptional gate ScanForValue applies, applied again here -- a TOptional's bytes
        // are only a value while it is SET, and UE's MarkUnset clears bIsSet while zeroing nothing. Without this
        // an Unchanged (or Exact-the-stale-value) refine would keep a reset optional forever. Every non-optional
        // candidate has -1 / 0 here and falls straight through; that gate emits only Direct anchors, so c.addr IS the
        // value address, and a group session leaves these at their defaults.
        if (!AllFlagsSet(desc.valueFlags, c.addr)) continue;
        if (desc.optionalFlagOffset >= 0) {
            uint8_t isSet = 0;
            if (!Macht::ReadSafe(c.addr + static_cast<uintptr_t>(desc.optionalFlagOffset), isSet)
                || isSet == 0)
                continue;
        }
        if (desc.optionalSentinel != 0) {
            const auto sen = static_cast<Ubel::OptionalUnsetSentinel>(desc.optionalSentinel);
            const int32_t need = Ubel::SentinelBytesNeeded(sen);   // never a flat 16 [A2-SENTINEL-OVERREAD]
            uint8_t sbuf[16] = {};
            if (need <= 0
                || !Macht::ReadBytesSafe(c.addr, sbuf, static_cast<size_t>(need))
                || Ubel::IntrusiveOptionalIsUnset(sen, sbuf))
                continue;
        }
        if (isMulti) {
            // Re-resolve this candidate's own width from its stored
            // fieldType (concrete property type, e.g. "FloatProperty").
            // Targeted predicates compare against the matching target
            // entry; prev-value predicates against the snapshot.
            Radar::DataType memberDt;
            if (!Radar::TryDataTypeFromPropertyTypeName(desc.fieldType, memberDt)) continue;
            size_t msz = Radar::SizeOf(memberDt);
            uint8_t readBuf[16] = {};
            if (!Macht::ReadBytesSafe(c.addr, readBuf, msz)) continue;

            // Two shapes, and they cannot share a variable: a prev-value refine
            // compares against raw stored bytes, everything else against a target
            // ENTRY whose verdict may be "every value of this width matches"
            // (Find() cannot express that, FindEntry can).
            const uint8_t* cmpTarget = nullptr;
            const Radar::NumericTargetSet::Entry* cmpEntry = nullptr;
            const uint8_t* cmp2      = nullptr;
            if (usePrev) {
                cmpTarget = c.prevValue;
            } else {
                cmpEntry = multiTargets ? multiTargets->FindEntry(memberDt) : nullptr;
                if (!cmpEntry) continue;  // no value of this width can satisfy it
                if (st == Radar::ScanType::Between) {
                    cmp2 = multiTargets2 ? multiTargets2->Find(memberDt) : nullptr;
                    if (!cmp2) continue;
                }
            }
            const bool keep = cmpEntry
                ? Radar::ComparePredicate(memberDt, st, readBuf, cmpEntry, cmp2, roundMode)
                : Radar::ComparePredicate(memberDt, st, readBuf, cmpTarget, cmp2, roundMode);
            if (!keep) continue;
            std::memcpy(c.prevValue, readBuf, msz);
            kept.push_back(std::move(c));
            continue;
        }

        if (isString) {
            // Re-resolve the string from the candidate's recorded
            // address. c.addr already points at the value (FString
            // header / FName slot / FText payload) — for direct fields
            // this is instanceAddr + fieldOffset; for array elements
            // it's arrayDataPtr + index * stride. Reading from c.addr
            // with offset=0 works uniformly for both.
            //
            // Array reallocation caveat: if the underlying TArray
            // resized between scans, c.addr is stale and the read may
            // fail or return garbage. A value that cannot be read is
            // dropped quietly, never taken as "" (a Changed scan would
            // keep it); the user can First-Scan again to refresh.
            std::string cur;
            if (!ReadScanString(desc.fieldType, c.addr, cur)) continue;

            const std::string& cmpTarget = usePrev ? c.prevStr : targetString;
            if (!Radar::CompareStringPredicate(st, cur, cmpTarget, caseSensitive)) continue;

            c.prevStr = std::move(cur);
            kept.push_back(std::move(c));
            continue;
        }

        if (isVector) {
            // The source width is a per-FIELD fact the descriptor carries; it
            // cannot be re-derived from desc.fieldType, which is the bare
            // "StructProperty" for every vector. A session captured before the
            // width was recorded (or a descriptor that failed the width gate)
            // has 0 here, and the candidate is dropped rather than re-read at a
            // guessed width.
            uint8_t readBuf[Radar::VECTOR_CANON_BYTES] = {};
            double  cur[3];
            if (!Radar::IsSupportedVectorWidth(desc.vectorWidth)) continue;
            if (!Macht::ReadBytesSafe(c.addr, readBuf,
                                      static_cast<size_t>(desc.vectorWidth))) continue;
            if (!Radar::DecodeVectorBytes(readBuf, desc.vectorWidth, cur)) continue;
            // A prev-value predicate compares against the candidate's stored
            // snapshot, which is ALREADY canonical — no width involved.
            double prev[3];
            const double* cmpTarget = targetVec;
            if (usePrev) {
                Radar::DecodeVectorBytes(c.prevValue, Radar::VECTOR_CANON_BYTES, prev);
                cmpTarget = prev;
            }
            if (!Radar::CompareVectorPredicate(st, cur, cmpTarget, targetVec2Ptr, roundMode)) continue;
            Radar::StoreVectorCanonical(cur, c.prevValue);
            kept.push_back(std::move(c));
            continue;
        }

        uint8_t readBuf[16] = {};
        if (!Macht::ReadBytesSafe(c.addr, readBuf, dtSize)) continue;

        if (dt == Radar::DataType::Bool
            && desc.boolFieldMask != 0 && desc.boolFieldMask != 0xFF) {
            readBuf[0] = ((readBuf[0] & desc.boolFieldMask) != 0) ? 1 : 0;
        }

        const uint8_t* cmpTarget = usePrev ? c.prevValue : targetBytes;
        if (!Radar::ComparePredicate(dt, st, readBuf, cmpTarget, target2Bytes, roundMode)) continue;

        std::memcpy(c.prevValue, readBuf, dtSize);
        kept.push_back(std::move(c));
    }

    stats.scannedObjects = initialSize;
    candidates           = std::move(kept);

    auto dtms = std::chrono::duration_cast<std::chrono::milliseconds>(
                    std::chrono::steady_clock::now() - t0).count();
    stats.durationMs = static_cast<int64_t>(dtms);

    LOG_INFO("Radar: Refine st=%d (usePrev=%d): %d -> %d candidates in %lld ms",
             static_cast<int>(st), usePrev ? 1 : 0,
             initialSize, static_cast<int>(candidates.size()),
             static_cast<long long>(dtms));
    // Only when it actually fired — a line that is always there stops being read.
    // `repointed` is the half that is a GAIN: a grown container's realloc leaves
    // every stored element address stale, and without the re-anchor those
    // candidates would be lost outright.
    if (reanchorDropped || reanchorRepointed) {
        LOG_INFO("Radar: Refine re-anchor: %d container element(s) repointed after a "
                 "realloc, %d dropped (slot freed / container shrank / header gone)",
                 reanchorRepointed, reanchorDropped);
    }
    return stats;
}

// ------------------------------------------------------------------
// Snapshot capture
// ------------------------------------------------------------------

namespace {
// Uppercase, no-prefix hex — matches Renge::BytesToHex without pulling the
// json-heavy Renge.h into this TU.
std::string SnapshotBytesToHex(const uint8_t* d, size_t n) {
    static const char* kHex = "0123456789ABCDEF";
    std::string s;
    s.reserve(n * 2);
    for (size_t i = 0; i < n; ++i) {
        s.push_back(kHex[(d[i] >> 4) & 0xF]);
        s.push_back(kHex[d[i] & 0xF]);
    }
    return s;
}

// Render a struct-array element's inner-key value to a string: FName -> its
// string; integer -> decimal; otherwise "" (caller falls back to elem index).
std::string RenderInnerKey(const FieldInfo& kf, uintptr_t elemAddr) {
    if (kf.TypeName == "NameProperty")
        return Ubel::ReadFNameAt(elemAddr, kf.Offset);

    Radar::DataType dt;
    if (Radar::TryDataTypeFromPropertyTypeName(kf.TypeName, dt)) {
        size_t sz = Radar::SizeOf(dt);
        uint8_t buf[8] = {};
        if (sz >= 1 && sz <= 8 && Macht::ReadBytesSafe(elemAddr + kf.Offset, buf, sz)) {
            switch (dt) {
                case Radar::DataType::Int8:   return std::to_string(static_cast<int>(static_cast<int8_t>(buf[0])));
                case Radar::DataType::UInt8:  return std::to_string(static_cast<unsigned>(buf[0]));
                case Radar::DataType::Int16:  { int16_t v;  std::memcpy(&v, buf, 2); return std::to_string(v); }
                case Radar::DataType::UInt16: { uint16_t v; std::memcpy(&v, buf, 2); return std::to_string(v); }
                case Radar::DataType::Int32:  { int32_t v;  std::memcpy(&v, buf, 4); return std::to_string(v); }
                case Radar::DataType::UInt32: { uint32_t v; std::memcpy(&v, buf, 4); return std::to_string(v); }
                case Radar::DataType::Int64:  { int64_t v;  std::memcpy(&v, buf, 8); return std::to_string(v); }
                case Radar::DataType::UInt64: { uint64_t v; std::memcpy(&v, buf, 8); return std::to_string(v); }
                default: break;
            }
        }
    }
    return "";
}

// Capture the numeric leaves of `obj` reachable through containers at ANY
// (bounded) depth, via the shared WalkContainerLeaves, up to arrayCap elements
// per container; a struct element also carries an inner-key field
// (reorder-immune join key) when it has one. The full nested path is baked into
// SnapshotArray.field (e.g.
// "SaveSlotList[1].MsTuneData.MsTunes[0].WeaponTuneList[0].Tunes") so SPC/Diff,
// which key on array_field + elem_index, get deep support with no schema change.
// Leaf-container elements (TArray<int> etc.) are captured too (leaf name "").
// Returns false when the walk stopped at its budget, so `out` lacks elements that exist.
bool CaptureStructArrays(uintptr_t obj, uintptr_t cls,
                         Radar::DataType numericScope, int32_t arrayCap,
                         std::vector<Aura::SnapshotArray>& out,
                         Aura::NumericFamily family = Aura::NumericFamily::Any,
                         bool captureTopLevelScalarArrays = false,
                         bool* longer = nullptr) {
    if (!obj || !cls) return true;
    if (arrayCap <= 0) arrayCap = 256;

    const auto& members = Radar::MultiNumericMembers(numericScope);
    if (members.empty()) return true;   // not a meta scope -> capture nothing

    // Regroup the flat leaf stream back into SnapshotArray{field, elements[]}.
    std::unordered_map<std::string, size_t> arrPos;    // arrayPath -> out[] index
    std::unordered_map<std::string, size_t> elemPos;   // arrayPath\x01idx -> element pos within that array

    WalkLeafLimits lim;
    lim.maxDepth = 4;
    lim.maxElems = arrayCap;
    // Per-object budget: the 256-elem × depth-4 caps still allow a pathological
    // object (deeply-nested WIDE container graph) to visit billions of elements,
    // enough to stall a chunk for many seconds. Bound each object DETERMINISTICALLY by
    // total elements visited (reproducible → SPC diff stays consistent), with a
    // short wall-clock backstop for pathological per-element cost (huge structs /
    // slow reads). 50k is far above any real object yet caps the blow-up to tens
    // of ms; the chunk loop's own cancel poll handles client-gone between objects.
    int64_t visited = 0;
    lim.maxTotalElems = kDeepWalkMaxTotalElems;
    const auto t0 = std::chrono::steady_clock::now();
    bool outOfTime = false;
    lim.aborted  = [t0, &outOfTime] {
        if (!outOfTime) outOfTime = (std::chrono::steady_clock::now() - t0) > g_snapshotObjectBackstop;
        return outOfTime || Tot::Requested();
    };

    const auto sizeWanted = [&](const std::string& leafType, bool isElement, int depth) -> size_t {   // 0 = not kept
        // Skip TOP-LEVEL leaf-containers (a TArray<int> directly on the object,
        // depth==1) by default: the main capture loop does not track those, and
        // capturing every object's scalar arrays would balloon the DB.
        // EXCEPTION: for GAMEPLAY classes (captureTopLevelScalarArrays
        // — Actor/Pawn/component/PlayerState/... — the value carriers) keep these.
        // A Pawn's numeric stat-bank TArray<float> (e.g. SupportActionGauge[]) is
        // exactly a hack target users hunt, and without this capture Snapshot Diff /
        // SPC / Pivot do not see it (Value Search finds it via the live Array scan).
        // Struct-array element fields (e.g. SaveSlotList[1].GP, depth 1) ARE always
        // captured, and nested leaf-containers (Tunes[N], depth >= 2) too.
        if (isElement && depth < 2 && !captureTopLevelScalarArrays) return 0;
        // Snapshot tracks only numeric leaves within the configured scope.
        Radar::DataType ldt;
        if (!Radar::TryDataTypeFromPropertyTypeName(leafType, ldt)) return 0;
        if (std::find(members.begin(), members.end(), ldt) == members.end()) return 0;
        if (!Aura::NumericDataTypeInFamily(ldt, family)) return 0;   // type-family narrowing
        const size_t sz = Radar::SizeOf(ldt);
        return sz > 8 ? 0 : sz;
    };
    if (longer) {
        lim.cut   = longer;
        lim.wants = [&](const std::string& type, bool isElement, int depth) { return sizeWanted(type, isElement, depth) != 0; };
    }

    WalkContainerLeaves(obj, cls, /*pathPrefix*/ "", /*depth*/ 0, lim,
        [&](const ContainerLeaf& lf) {
            const size_t sz = sizeWanted(lf.leafType, lf.leafName.empty(), lf.depth);
            if (sz == 0) return;
            uint8_t buf[8] = {};
            if (!Macht::ReadBytesSafe(lf.leafAddr, buf, sz)) return;

            // Find/create the SnapshotArray for this path.
            size_t aPos;
            auto ai = arrPos.find(lf.arrayPath);
            if (ai == arrPos.end()) {
                aPos = out.size();
                Aura::SnapshotArray sa; sa.field = lf.arrayPath;
                out.push_back(std::move(sa));
                arrPos.emplace(lf.arrayPath, aPos);
            } else aPos = ai->second;

            // Find/create the element (resolve inner-key once, on first leaf).
            std::string ekey = lf.arrayPath; ekey += '\x01'; ekey += std::to_string(lf.elemIndex);
            size_t ePos;
            auto ei = elemPos.find(ekey);
            if (ei == elemPos.end()) {
                ePos = out[aPos].elements.size();
                Aura::SnapshotArrayElement el; el.index = lf.elemIndex;
                if (lf.elemStructAddr) {
                    const ClassInfo& eci = Ubel::WalkClassEx(lf.elemStructAddr);  // memoized — by ref
                    std::vector<std::string> types, names;
                    types.reserve(eci.Fields.size()); names.reserve(eci.Fields.size());
                    for (const auto& ff : eci.Fields) { types.push_back(ff.TypeName); names.push_back(ff.Name); }
                    int kIdx = Radar::SelectArrayInnerKey(types, names);
                    if (kIdx >= 0 && kIdx < static_cast<int>(eci.Fields.size())) {
                        el.keyName  = eci.Fields[kIdx].Name;
                        el.keyValue = RenderInnerKey(eci.Fields[kIdx], lf.elemBaseAddr);
                    }
                }
                out[aPos].elements.push_back(std::move(el));
                elemPos.emplace(ekey, ePos);
            } else ePos = ei->second;

            Aura::SnapshotField f2;
            f2.name = lf.leafName;   // "" for a leaf-container element (the element IS the value)
            f2.offset = 0;           // element-relative; not meaningful for a deep path
            f2.type = lf.leafType;
            f2.hex  = SnapshotBytesToHex(buf, sz);
            out[aPos].elements[ePos].fields.push_back(std::move(f2));
        }, &visited);
    return !outOfTime && visited <= lim.maxTotalElems;
}

static constexpr int kMaxStructLeafFields = 512;   // per object, defensive

// Capture the inner numeric leaves of the object's PLAIN (non-container)
// StructProperty members, and what its optionals hold while they are set — the case neither the scalar picks loop (numeric leaves
// only) nor CaptureStructArrays (containers only) covers. This is where GAS
// FGameplayAttributeData.BaseValue/CurrentValue (the #1 hack target) live, plus
// FVector/FRotator components (Location/Rotation). Reuses EmitStructDirectLeaves (the
// same struct descent the container path uses for struct ELEMENTS) and emits each as a
// scalar field named "Health.BaseValue" at the OBJECT-relative offset, so the
// group/SPC/diff/pivot consumers treat it exactly like a top-level scalar (found even
// without the "Deep" query toggle, which only folds in container rows). Bounded by
// EmitStructDirectLeaves' kMaxStructDepth(4) + a per-object leaf cap. The numericScope +
// family filter is applied per leaf, matching the top-level pass.
void CaptureDirectStructFields(uintptr_t obj, uintptr_t cls,
                               Radar::DataType numericScope, Aura::NumericFamily family,
                               std::vector<Aura::SnapshotField>& out) {
    if (!obj || !cls) return;
    const auto& members = Radar::MultiNumericMembers(numericScope);
    if (members.empty()) return;   // not a meta scope -> capture nothing

    const ClassInfo& ci = Ubel::WalkClassEx(cls);   // memoized — BY REF, no copy
    int added = 0, addedPast = 0;                     // those past a fixed array's first value, counted apart
    for (const Ubel::FieldPlace& pl : Ubel::FieldPlaces(ci)) {
        const FieldInfo& f = *pl.field;
        if ((pl.Past() ? addedPast : added) >= kMaxStructLeafFields) continue;
        const HeldValue h = HeldBy(f);
        if (h.flag < 0 && !h.structAddr) continue;   // a plain value: the caller's
        LeafFlags flags;
        const FlagScope scope(flags.below, h, obj + pl.offset);
        if (!scope.Open()) continue;
        const ContainerLeafVisitor visit = [&](const ContainerLeaf& lf) {
                int& count = lf.pastFirst || pl.Past() ? addedPast : added;
                if (count >= kMaxStructLeafFields) return;
                Radar::DataType ldt;
                if (!Radar::TryDataTypeFromPropertyTypeName(lf.leafType, ldt)) return;
                bool inScope = false;
                for (Radar::DataType m : members) if (m == ldt) { inScope = true; break; }
                if (!inScope) return;
                if (!Aura::NumericDataTypeInFamily(ldt, family)) return;   // type-family narrowing
                size_t sz = Radar::SizeOf(ldt);
                if (sz == 0 || sz > 8) return;
                uint8_t buf[8] = {};
                if (!Macht::ReadBytesSafe(lf.leafAddr, buf, sz)) return;
                Aura::SnapshotField sf;
                sf.name   = lf.leafName;                              // "Health.BaseValue"
                sf.offset = static_cast<int32_t>(lf.leafAddr - obj);  // object-relative
                sf.type   = lf.leafType;
                sf.hex    = SnapshotBytesToHex(buf, sz);
                out.push_back(std::move(sf));
                ++count;
            };
        const std::string name = pl.Name(), noPath;
        // Not a container at all: depth 0, so the coverage predicate short-circuits before it reads the kind, and there
        // is nothing to re-anchor against. `Direct` and not a default, so `Unknown` keeps meaning "a hop dropped it".
        if (h.structAddr)
            EmitStructDirectLeaves(h.structAddr, obj + pl.offset, noPath, /*elemIndex*/ 0, /*elemStructAddr*/ 0,
                                   /*elemBaseAddr*/ 0, name, ContainerKind::Direct, Radar::MakeDirectLeafAnchor(),
                                   /*depth*/ 0, /*structDepth*/ 0, visit, flags);
        else
            visit(ContainerLeaf{ noPath, 0, 0, 0, name, obj + pl.offset, *h.type, h.size, h.boolMask,
                                 ContainerKind::Direct, Radar::MakeDirectLeafAnchor(), 0 });
    }
}
} // namespace

// ============================================================
// Multiple values group scan — see Aura.h + Orden.h.
// ============================================================
namespace {

// One numeric leaf's display/refine metadata, index-aligned with the
// Orden::Leaf vector produced per block (leaves[k] <-> metas[k]).
struct GroupLeafMeta {
    std::string fieldName;       // direct: "Stats.Str"; deep: "SaveSlotList[1]...Tunes[]" ("[]" = elementIndex)
    std::string fieldType;       // UE property type ("IntProperty" / "FloatProperty" / ...)
    std::string definingClass;   // struct/class the leaf is declared in
    int32_t     offset       = 0;   // bytes from the OWNING object base (direct); 0 for deep container leaves
    int32_t     elementIndex = -1;  // -1 direct field; >=0 container element index
    uintptr_t   leafAddr     = 0;   // ABSOLUTE value address (direct: owner+offset; deep: element addr)
    uintptr_t   ownerAddr    = 0;   // object directly holding the leaf (the actor, or a sub-object it owns)
    std::string ownerClass;         // class name of ownerAddr's object (drives the Pivot handoff)
    uint8_t     boolMask     = 0xFF;
    bool        isNativeC    = false;  // raw-hole leaf (unmanaged, non-UPROPERTY)
    std::string guessedType;           // interpreted width label (e.g. "Int32"); "" for reflected
    std::vector<Radar::FlagPath> objectFlags;   // as in Radar::FieldDescriptor, from the leaf's owner
    std::vector<int32_t>         valueFlags;
    // Relayed verbatim to GroupSlotMatch so refine can re-anchor a
    // container element. Defaults to Unknown/-1, which the rule refuses to act on.
    Radar::LeafAnchor anchor;
};

// The name a deep group leaf's descriptor carries, and the element index its slot match keeps. The index goes in the
// slot, not the name: field_name is rendered as Radar::FieldDisplayName(descriptor, elementIndex), which puts it at the
// "[]" placeholder -- the convention the value scan's struct-array descriptors already use. A name that held the index
// as well would show it twice ("Leaves[26][26]", and "Items[3].Count[3]", which the UI's ParseElementIndexSuffix reads
// as an element row). [GROUP-DEEP-INDEX-TWICE]
struct GroupDeepLeafName { std::string fieldName; int32_t elementIndex; };
// One slot match from a leaf's metadata, as the group scan records it: the descriptor it was interned under, the
// element index (FieldDisplayName puts it at the name's "[]"), the owner and the container anchor. Pure, so the chain
// meta -> slot -> displayed name is tested end to end.
Radar::GroupSlotMatch GroupSlotMatchFromMeta(const GroupLeafMeta& meta, uint32_t descIdx, uintptr_t obj,
                                             const std::string& className, const uint8_t (&leafBytes)[8]) {
    Radar::GroupSlotMatch sm;
    sm.descriptorIdx = descIdx;
    sm.elementIndex  = meta.elementIndex;
    sm.offset        = meta.offset;
    sm.leafAddr      = meta.leafAddr;
    sm.ownerAddr     = meta.ownerAddr ? meta.ownerAddr : obj;           // the leaf's owning object
    sm.ownerClass    = meta.ownerClass.empty() ? className : meta.ownerClass;   // that owner's class
    sm.anchor        = meta.anchor;                                     // relay the container identity
    std::memcpy(sm.prevValue, leafBytes, 8);
    return sm;
}

// The key a group leaf's descriptor is interned under. The TYPE is part of it: a native-C hole emits one leaf per width
// that satisfies a slot, all named "<raw@0xNN>" at one offset, and refine reads each leaf's width from its descriptor --
// keyed without the type, every width would get the first one's (Int16) and be refined and shown as that. A reflected
// leaf has one type per class / name / offset, so the type does not split its descriptors. [GROUP-RAW-WIDTH-INTERN]
std::string GroupDescInternKey(const std::string& className, const GroupLeafMeta& meta) {
    std::string key = className; key += '|'; key += meta.fieldName;
    key += '|'; key += std::to_string(meta.offset);
    key += '|'; key += meta.fieldType;
    key += FlagKey(meta.objectFlags, meta.valueFlags);
    return key;
}

GroupDeepLeafName NameGroupDeepLeaf(const std::string& arrayPath, int32_t elemIndex, const std::string& leafName) {
    std::string name = arrayPath;
    name += "[]";
    if (!leafName.empty()) { name += '.'; name += leafName; }
    return { std::move(name), elemIndex };
}

// The identity half of a deep group leaf's metadata -- its name, element index, type and offset -- from the walker's
// leaf. The deep visitor fills the rest (the owner, the address, the anchor). Pure, so the wiring is tested.
GroupLeafMeta DeepGroupLeafMeta(const std::string& arrayPath, int32_t elemIndex, const std::string& leafName,
                                const std::string& leafType) {
    GroupDeepLeafName named = NameGroupDeepLeaf(arrayPath, elemIndex, leafName);
    GroupLeafMeta m;
    m.fieldName    = std::move(named.fieldName);
    m.elementIndex = named.elementIndex;
    m.fieldType    = leafType;
    m.offset       = 0;   // a deep leaf has no object-relative offset; leafAddr locates it
    return m;
}

// One deep block = a numeric container's elements, or one struct-array/map
// element's inner numeric fields. Orden runs over each block independently so a
// group is matched WITHIN one array/element (the "array as a block" rule), not
// scattered across the whole object's deep tree.
struct GroupBlock {
    std::vector<Orden::Leaf>   leaves;
    std::vector<GroupLeafMeta> metas;
    size_t                     past = 0;   // those in a fixed array's value past its first: they take no other's room
};

// Is `typeName` a numeric scalar in scope? `wantByte` includes Int8/UInt8.
// Bool + non-numeric return false (TryDataTypeFromPropertyTypeName rejects Bool).
inline bool GroupNumericLeafType(const std::string& typeName, bool wantByte,
                                 Radar::DataType& dt) {
    if (!Radar::TryDataTypeFromPropertyTypeName(typeName, dt)) return false;
    if ((dt == Radar::DataType::Int8 || dt == Radar::DataType::UInt8) && !wantByte) return false;
    const size_t sz = Radar::SizeOf(dt);
    return sz >= 1 && sz <= 8;
}

// Collect an object's numeric scalar leaves: direct fields + depth-capped
// direct-StructProperty descent (mirrors ScanForValue's direct-field reach).
// Numeric containers (TArray/TSet/TMap) are intentionally not followed here.
// `obj` is the instance base; `structAddr` is the UStruct being walked;
// `baseOffset` accumulates obj->structAddr. leaves[k] <-> metas[k].
constexpr size_t kMaxGroupPastFirst = 1024;   // per block

void CollectGroupLeaves(uintptr_t obj, const std::string& ownerClassName,
                        uintptr_t structAddr, int32_t baseOffset,
                        const std::string& namePrefix, bool wantByte, int depth,
                        std::vector<uintptr_t>& visited,
                        std::vector<Orden::Leaf>& leaves,
                        std::vector<GroupLeafMeta>& metas, size_t leafCap,
                        size_t& pastCount, std::vector<uintptr_t>& flags, bool pastFirst = false) {
    constexpr int kMaxGroupDepth = 4;
    if (depth > kMaxGroupDepth || !structAddr) return;
    // The places past a fixed array's first value have a limit of their own, so they take no other leaf's room.
    if (!pastFirst && leaves.size() - pastCount >= leafCap) return;
    for (uintptr_t v : visited) if (v == structAddr) return;  // cycle guard
    visited.push_back(structAddr);

    const ClassInfo& ci = Ubel::WalkClassEx(structAddr);  // memoized per struct
    for (const Ubel::FieldPlace& pl : Ubel::FieldPlaces(ci)) {
        const FieldInfo& f = *pl.field;
        const bool past = pastFirst || pl.Past();
        if (past && pastCount >= kMaxGroupPastFirst) continue;
        if (!past && leaves.size() - pastCount >= leafCap) break;
        const HeldValue h = HeldBy(f);
        const FlagScope scope(flags, h, obj + baseOffset + pl.offset);
        if (!scope.Open()) continue;
        Radar::DataType dt;
        if (GroupNumericLeafType(*h.type, wantByte, dt)) {
            const size_t sz = Radar::SizeOf(dt);
            uint8_t buf[8] = {};
            if (!Macht::ReadBytesSafe(obj + baseOffset + pl.offset, buf, sz)) continue;
            Orden::Leaf lf;
            lf.position     = baseOffset + pl.offset;
            lf.width        = dt;
            lf.elementIndex = -1;
            lf.storage      = obj + lf.position;
            lf.pastFirst    = past;
            std::memcpy(lf.bytes, buf, sz);
            leaves.push_back(lf);
            if (past) ++pastCount;
            GroupLeafMeta m;
            m.fieldName     = namePrefix.empty() ? pl.Name() : (namePrefix + "." + pl.Name());
            m.fieldType     = *h.type;
            m.definingClass = ci.Name;
            m.offset        = baseOffset + pl.offset;
            m.elementIndex  = -1;
            m.leafAddr      = obj + baseOffset + pl.offset;   // direct: absolute = obj + offset
            m.ownerAddr     = obj;                            // the object directly holding this leaf
            m.ownerClass    = ownerClassName;                 // class of obj (constant across this walk)
            m.boolMask      = h.boolMask;
            m.valueFlags    = FlagsFrom(flags, m.leafAddr);
            m.anchor        = Radar::MakeDirectLeafAnchor();   // not a container element
            metas.push_back(std::move(m));
        } else if (h.structAddr) {
            CollectGroupLeaves(obj, ownerClassName, h.structAddr, baseOffset + pl.offset,
                               namePrefix.empty() ? pl.Name() : (namePrefix + "." + pl.Name()),
                               wantByte, depth + 1, visited, leaves, metas, leafCap, pastCount, flags, past);
        }
    }
    visited.pop_back();
}

// True when `child`'s Outer chain reaches `actor` within `maxHops` steps. A
// UActorComponent's Outer is the actor (1 hop); a GAS UAttributeSet's Outer is
// the UAbilitySystemComponent whose Outer is the actor (2 hops). Bounds the
// cross-object reach to objects the actor genuinely OWNS — a pointer to a
// shared / global object (another actor, the world, GameInstance) fails the test
// and is never followed.
bool IsOwnedBy(uintptr_t child, uintptr_t actor, int maxHops) {
    uintptr_t o = child;
    for (int h = 0; h < maxHops; ++h) {
        o = Ubel::GetOuter(o);
        if (!o) return false;
        if (o == actor) return true;
    }
    return false;
}

// Cross-object block assembly. Append the numeric leaves of the
// sub-objects `actor` OWNS to the actor's block (`leaves`/`metas`), so a group
// whose values are distributed across {actor, its components, its GAS
// AttributeSets} is matched as ONE block. A bounded 2-level BFS over OWNED objects:
//   depth 1 — the actor's direct owned sub-objects (custom HealthComponent /
//             StatsComponent / InventoryComponent / the ASC itself);
//   depth 2 — each of those sub-objects' owned objects (the GAS ASC's
//             SpawnedAttributes -> the UAttributeSet objects), so a value held on
//             an AttributeSet is reached actor -> ASC -> AttributeSet.
// Sub-objects are discovered with EnumerateOutgoingObjectPtrs (the same
// outgoing-pointer adapter Locate-in-GWorld uses — direct ObjectProperty fields
// AND object-pointer CONTAINERS like OwnedComponents TSet / SpawnedAttributes
// TArray, which neither CollectGroupLeaves nor Deep walks) and kept only when the actor OWNS them
// (IsOwnedBy: Outer chains back to the actor within 2 hops). Selectivity is the
// value AND across slots, NOT a class-name filter (a Mesh's RelativeLocation simply
// won't equal the searched values). Each sub-object leaf carries its own ownerAddr
// (the sub-object) so the handoffs land on the right object. Bounded by leafCap +
// a sub-object count cap.
void AppendOwnedSubObjectLeaves(uintptr_t actor, bool wantByte,
                                std::vector<Orden::Leaf>& leaves,
                                std::vector<GroupLeafMeta>& metas, size_t leafCap,
                                size_t& pastCount) {
    constexpr int    kMaxOwnedSubs = 64;   // most actors own < 20 components
    constexpr int    kMaxOwnDepth  = 2;    // actor -> component -> AttributeSet
    int subCount = 0;
    std::unordered_set<uintptr_t> seen;
    seen.insert(actor);                    // never re-collect the actor itself
    std::vector<uintptr_t> subVisited;

    // Explicit owned-object work-list (object + accumulated display path + depth).
    struct Frontier { uintptr_t obj; std::string prefix; int depth; };
    std::vector<Frontier> frontier;
    frontier.push_back({actor, std::string(), 0});

    while (!frontier.empty()) {
        Frontier cur = frontier.back();
        frontier.pop_back();
        if (cur.depth >= kMaxOwnDepth) continue;   // don't expand past the depth bound
        EnumerateOutgoingObjectPtrs(cur.obj,
            [&](uintptr_t child, int32_t /*ptrOff*/, const std::string& ptrName,
                const std::string& /*ptrType*/, const std::string& /*innerType*/,
                int32_t elemIdx, int32_t /*elemStride*/, int32_t /*elemValueOffset*/,
                bool /*viaHandle*/) -> bool {
                if (leaves.size() - pastCount >= leafCap || subCount >= kMaxOwnedSubs) return true;  // stop
                if (!child || seen.count(child)) return false;
                if (!IsOwnedBy(child, actor, /*maxHops*/ kMaxOwnDepth)) return false;
                uintptr_t childCls = Ubel::GetClass(child);
                if (!childCls) return false;
                seen.insert(child);
                ++subCount;
                // Accumulate the path so the offset table reads e.g.
                // "HealthComp.CurrentHealth" or "AbilitySystem.SpawnedAttributes[0].Health.CurrentValue".
                std::string prefix = cur.prefix;
                if (!prefix.empty()) prefix += ".";
                prefix += ptrName;
                if (elemIdx >= 0) { prefix += "["; prefix += std::to_string(elemIdx); prefix += "]"; }
                subVisited.clear();
                // Each cross-object leaf is OWNED by this sub-object, so its Pivot
                // handoff class is the sub-object's class, not the actor's.
                std::string childClassName = Ubel::GetName(childCls);
                std::vector<uintptr_t> flags;
                CollectGroupLeaves(child, childClassName, childCls, 0, prefix, wantByte, 0,
                                   subVisited, leaves, metas, leafCap, pastCount, flags);
                frontier.push_back({child, prefix, cur.depth + 1});   // expand one more level
                return false;  // keep enumerating this parent's other owned children
            });
    }
}

// Feasibility re-check after a refine prunes per-slot lists: a System of
// Distinct Representatives must still exist, each leaf keyed by its ABSOLUTE
// address so two slots can't both claim the same value (works for direct and
// deep container leaves alike).
bool GroupCandidateFeasible(const Radar::GroupCandidate& gc) {
    std::vector<uintptr_t> leafKeys;
    auto keyIdx = [&](uintptr_t a) -> int {
        for (size_t k = 0; k < leafKeys.size(); ++k)
            if (leafKeys[k] == a) return static_cast<int>(k);
        leafKeys.push_back(a);
        return static_cast<int>(leafKeys.size() - 1);
    };
    std::vector<Orden::SlotMatches> m(gc.slotMatches.size());
    for (size_t s = 0; s < gc.slotMatches.size(); ++s)
        for (const auto& sm : gc.slotMatches[s])
            m[s].leafIdx.push_back(keyIdx(sm.leafAddr));
    return Orden::HasDistinctAssignment(m, static_cast<int>(leafKeys.size()));
}

}  // namespace

// === Related-object graph (forward, owned) — see Aura.h for the contract ===
// Reuses EnumerateOutgoingObjectPtrs (the outgoing-pointer adapter) + IsOwnedBy
// (the Outer-chain ownership gate) — the SAME pieces the cross-object group
// scan uses, here collecting OBJECTS instead of numeric leaves. Bounded + fast.
std::vector<RelatedObject> GetRelatedObjects(uintptr_t target, int32_t maxResults,
                                             RelatedObjectsStats* stats, const RelatedObjectsLimits& limits) {
    std::vector<RelatedObject> out;
    if (maxResults <= 0) maxResults = 128;
    // [W4-RELATED-STOPS] Every stop records its OWN cause, into a local published once at the end.
    RelatedObjectsStats st;
    st.maxResults   = maxResults;
    st.maxOwnedSubs = limits.maxOwnedSubs;
    st.maxVisited   = limits.maxVisited;
    st.deadlineMs   = limits.deadlineMs;
    if (!target) { if (stats) *stats = st; return out; }

    // Bound the owned walk: a wall-clock deadline + cooperative cancel + a hard
    // emit-iteration cap, so a target exposing a huge reflected object-pointer
    // container (e.g. an AllActors-style TArray<AActor*> with up to ~1M
    // elements) can't stall the synchronous pipe worker. Mirrors
    // FindObjectGraphPath's abort pattern (rejected elements never advance the
    // add-caps, so without this the loop is unbounded).
    auto t0 = std::chrono::steady_clock::now();
    const int64_t kDeadlineMs = limits.deadlineMs;   // [W4-RELATED-STOPS] seam: the shipped 8000 by default
    const int64_t kMaxVisited = limits.maxVisited;   // ...and the shipped 200000
    int64_t visited = 0;
    auto aborted = [&]() -> bool {
        // Two causes, two flags: a cancel is not a timeout, and the advice differs.
        if (Tot::Requested()) { st.cancelled = true; return true; }
        if (std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::steady_clock::now() - t0).count() > kDeadlineMs) {
            st.deadlineHit = true;
            return true;
        }
        return false;
    };

    // Dedup across the WHOLE result. Seeding `seen` from add() means a
    // hierarchy/counterpart object (Class / Outer / Controller / Pawn) can't be
    // re-emitted as an owned sub-object — Controller/Pawn are reflected
    // ObjectProperty fields, so the owned BFS would otherwise re-walk them on a
    // game whose pawn owns a controller-like sub-object.
    std::unordered_set<uintptr_t> seen;
    auto add = [&](uintptr_t obj, const char* relation, const std::string& fieldName,
                   int32_t fieldOffset, int32_t depth, uintptr_t parent) {
        if (!obj) return;
        if (out.size() >= static_cast<size_t>(maxResults)) { st.resultCapHit = true; return; }   // one refused
        RelatedObject r;
        r.addr        = obj;
        int32_t idx   = -1;
        r.index       = Macht::ReadSafe(obj + Grimoire::OFF_UOBJECT_INDEX, idx) ? idx : -1;
        r.name        = Ubel::GetName(obj);
        uintptr_t c   = Ubel::GetClass(obj);
        r.className   = c ? Ubel::GetName(c) : std::string();
        r.relation    = relation;
        r.fieldName   = fieldName;
        r.fieldOffset = fieldOffset;
        r.depth       = depth;
        r.parentAddr  = parent;
        seen.insert(obj);
        out.push_back(std::move(r));
    };

    // --- Hierarchy: Self / Class / Outer ---
    add(target, "Self", std::string(), -1, 0, 0);
    uintptr_t cls = Ubel::GetClass(target);
    if (cls) add(cls, "Class", std::string(), -1, 0, target);
    if (uintptr_t outer = Ubel::GetOuter(target)) add(outer, "Outer", std::string(), -1, 0, target);

    // --- Counterpart: Pawn <-> Controller (reflected field by name) ---
    if (cls) {
        int32_t ctrlOff = Ubel::FindFieldOffset(cls, "Controller");
        if (ctrlOff >= 0) {
            uintptr_t ctrl = 0;
            if (Macht::ReadSafe(target + ctrlOff, ctrl) && ctrl)
                add(ctrl, "Controller", "Controller", ctrlOff, 0, target);
        }
        const char* pawnField = "AcknowledgedPawn";
        int32_t pawnOff = Ubel::FindFieldOffset(cls, "AcknowledgedPawn");
        if (pawnOff < 0) { pawnField = "Pawn"; pawnOff = Ubel::FindFieldOffset(cls, "Pawn"); }
        if (pawnOff >= 0) {
            uintptr_t pawn = 0;
            if (Macht::ReadSafe(target + pawnOff, pawn) && pawn)
                add(pawn, "Pawn", pawnField, pawnOff, 0, target);
        }
    }

    // --- Owned sub-objects (up to depth 3): components/ASC, then the ASC's
    //     AttributeSets — incl. pawn -> stats component -> ASC -> AttributeSet ---
    // Label is a class-name convenience; discovery is the structural owned walk.
    auto classify = [](const std::string& clsName) -> const char* {
        std::string lo = clsName;
        for (auto& ch : lo) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
        if (lo.find("abilitysystemcomponent") != std::string::npos) return "AbilitySystem (ASC)";
        // Guard "attributeset" against a class that is ALSO a component (e.g. a
        // hypothetical "AttributeSetComponent") so it isn't mislabeled.
        if (lo.find("attributeset") != std::string::npos
            && lo.find("component") == std::string::npos) return "AttributeSet";
        if (lo.find("component")              != std::string::npos) return "Owned Component";
        return "Owned Object";
    };

    const int kMaxOwnedSubs = limits.maxOwnedSubs;   // [W4-RELATED-STOPS] seam: the shipped 128 by default
    // Depth 3 so a GAS AttributeSet nested behind a stats/ability component is
    // reached when entering from the PAWN: pawn -> stats component -> ASC ->
    // AttributeSet (some games — e.g. TQ2 — don't hang the ASC directly off the
    // actor). Still bounded by kMaxOwnedSubs + the seen-set; IsOwnedBy uses the
    // same hop budget so a depth-3 leaf whose Outer chains back is still kept.
    constexpr int kMaxOwnDepth  = 3;     // pawn -> stats component -> ASC -> AttributeSet
    // `seen` is declared above and already holds `target` (add(target,"Self",...)
    // inserted it) plus every hierarchy/counterpart object, so none of those can
    // reappear as an owned row.
    int subCount = 0;
    struct Frontier { uintptr_t obj; int depth; };
    // [RELATED-NEAREST-FIRST-2026-12-23] First in, first out: an object is filed at its shortest distance, which is
    // what decides whether the objects it holds are still within reach.
    std::deque<Frontier> frontier;
    frontier.push_back({target, 0});
    while (!frontier.empty()) {
        const Frontier cur = frontier.front();
        frontier.pop_front();
        if (cur.depth >= kMaxOwnDepth) continue;
        // [W4-RELATED-STOPS] A FULL list is not a reason to stop here: only an object actually refused makes it
        // incomplete, and the enumerator below finds that out -- so a list that exactly fills its cap is whole.
        if (st.resultCapHit || st.ownedCapHit || st.visitCapHit) break;
        if (aborted()) break;
        EnumerateOutgoingObjectPtrs(cur.obj,
            [&](uintptr_t child, int32_t ptrOff, const std::string& ptrName,
                const std::string& /*ptrType*/, const std::string& /*innerType*/,
                int32_t elemIdx, int32_t /*elemStride*/, int32_t /*elemValueOffset*/,
                bool /*viaHandle*/) -> bool {
                // Bound REJECTED iterations too (a huge non-owned container would
                // otherwise spin without ever advancing the add-caps).
                if (++visited > kMaxVisited) { st.visitCapHit = true; return true; }   // stop enumerating
                if (aborted()) return true;                                            // (it records why)
                if (!child || seen.count(child)) return false;
                if (!IsOwnedBy(child, target, kMaxOwnDepth)) return false;
                uintptr_t childCls = Ubel::GetClass(child);
                if (!childCls) return false;
                // [W4-RELATED-STOPS] The caps are asked only of an object that QUALIFIES, so each flag means one
                // was actually refused -- never "the list happened to be full".
                if (out.size() >= static_cast<size_t>(maxResults)) { st.resultCapHit = true; return true; }
                if (subCount >= kMaxOwnedSubs)                      { st.ownedCapHit  = true; return true; }
                seen.insert(child);
                ++subCount;
                std::string fname = ptrName;
                if (elemIdx >= 0) { fname += '['; fname += std::to_string(elemIdx); fname += ']'; }
                // A container ELEMENT pointer lives in the heap Data buffer, not
                // at cur.obj+ptrOff (which is the container header field), so
                // report -1 rather than a misleading "@ 0xNN" handoff hint; the
                // [idx] is already encoded in fname.
                int32_t foff = (elemIdx >= 0) ? -1 : ptrOff;
                add(child, classify(Ubel::GetName(childCls)), fname, foff, cur.depth + 1, cur.obj);
                frontier.push_back({child, cur.depth + 1});
                return false;  // keep enumerating this parent's other owned children
            });
    }
    if (stats) *stats = st;
    return out;
}

// Native-C (opt-in). Append an object's UNMANAGED-hole leaves to its group
// block, so a group whose values include native (non-UPROPERTY) C++ members is
// matched. Computes the class's holes (complement of reflected coverage within
// [UObject header, PropertiesSize), via Ubel::ComputeClassHoles), reads the window
// ONCE (SEH-safe), and at each aligned offset tests each candidate `width`.
//
// EMIT-ON-MATCH: unlike the reflected CollectGroupLeaves (which emits every field
// because reflected fields are few), a raw scan would emit thousands of useless
// leaves per object (every offset × every width). So a raw leaf is emitted ONLY
// when its bytes satisfy at least ONE slot's predicate — the same leaves Orden
// would keep anyway. This keeps the leaf set tiny (matches are rare), the SDR cheap,
// and — critically — means the per-object cap never truncates a REAL match (the
// emit-all + small-cap version could drop the 2nd value past the cap). `slots`
// carry the per-slot targets/predicate; `widths` is their width union (read once
// per offset). Each emitted leaf is synthetic (isNativeC, "<raw@0xNN>", canonical
// fieldType so refine round-trips). OBJECT-BLOCK ONLY (never deep). Bounded by a
// probe cap + the per-object emit cap + the shared leafCap. Stride fixed at 4.
void AppendRawHoleLeaves(uintptr_t obj, uintptr_t cls, const std::string& className,
                         const std::vector<Radar::SlotSpec>& slots,
                         const std::vector<Radar::DataType>& widths,
                         std::vector<uint8_t>& winBuf,
                         std::vector<Orden::Leaf>& leaves,
                         std::vector<GroupLeafMeta>& metas, size_t leafCap) {
    if (widths.empty() || leaves.size() >= leafCap) return;

    const ClassInfo& ci = Ubel::WalkClassEx(cls);   // memoized — BY REF, no copy
    const int32_t headerEnd = DynOff::UOBJECT_OUTER + 8;
    const int32_t winEnd = NativeWindowEnd(ci, headerEnd);
    if (winEnd <= headerEnd) return;

    auto holes = Ubel::ComputeClassHoles(ci, headerEnd, winEnd);
    if (holes.empty()) return;

    winBuf.resize(static_cast<size_t>(winEnd - headerEnd));
    if (!Macht::ReadBytesSafe(obj + headerEnd, winBuf.data(), winBuf.size())) return;

    constexpr int32_t kMaxRawGroupLeaves = 64;     // emitted (matching) raw leaves / object
    constexpr int32_t kMaxRawGroupProbes = 65536;  // offset×width probes / object (cost bound)
    constexpr int32_t kStride            = 4;
    int32_t rawAdded = 0, probes = 0;
    for (const auto& hole : holes) {
        if (rawAdded >= kMaxRawGroupLeaves || probes >= kMaxRawGroupProbes
            || leaves.size() >= leafCap) break;
        int32_t off = (hole.start + (kStride - 1)) & ~(kStride - 1);
        for (; off < hole.end; off += kStride) {
            if (rawAdded >= kMaxRawGroupLeaves || probes >= kMaxRawGroupProbes
                || leaves.size() >= leafCap) break;
            const uint8_t* p = winBuf.data() + (off - headerEnd);
            for (Radar::DataType w : widths) {
                size_t sz = Radar::SizeOf(w);
                if (sz == 0 || off + static_cast<int32_t>(sz) > hole.end) continue;
                ++probes;
                // Emit only if these bytes satisfy SOME slot's predicate at this width.
                bool matchesAny = false;
                for (const auto& sp : slots) {
                    const uint8_t* tgt = sp.targets.Find(w);
                    if (!tgt) continue;
                    const uint8_t* tgt2 = nullptr;
                    if (sp.st == Radar::ScanType::Between) {
                        tgt2 = sp.targets2.Find(w);
                        if (!tgt2) continue;
                    }
                    if (Radar::ComparePredicate(w, sp.st, p, tgt, tgt2, sp.roundMode)) {
                        matchesAny = true; break;
                    }
                }
                if (!matchesAny) continue;

                Orden::Leaf lf;
                lf.position     = off;
                lf.width        = w;
                lf.elementIndex = -1;
                lf.storage      = obj + off;
                std::memcpy(lf.bytes, p, sz);
                leaves.push_back(lf);
                GroupLeafMeta m;
                char nb[32];
                snprintf(nb, sizeof(nb), "<raw@0x%X>", off);
                m.fieldName     = nb;
                m.fieldType     = Radar::PropertyTypeNameOf(w);
                m.definingClass = "";
                m.offset        = off;
                m.elementIndex  = -1;
                m.leafAddr      = obj + off;
                m.ownerAddr     = obj;
                m.ownerClass    = className;
                m.boolMask      = 0xFF;
                m.isNativeC     = true;
                m.guessedType   = Radar::NameOf(w);
                m.anchor        = Radar::MakeDirectLeafAnchor();   // a raw hole in the object body
                metas.push_back(std::move(m));
                if (++rawAdded >= kMaxRawGroupLeaves) break;
            }
        }
    }
}

GroupScanResult ScanForValueGroup(const std::vector<Radar::SlotSpec>& slots,
                                  bool gameOnly, int32_t maxResults, bool deep,
                                  bool crossObject, bool nativeC, bool newestFirst,
                                  int32_t deadlineMs, bool preFilterNoise,
                                  int perSlotCap) {
    GroupScanResult result;
    auto t0 = std::chrono::steady_clock::now();
    const auto kDeadline = std::chrono::milliseconds(deadlineMs > 0 ? deadlineMs : 15000);

    const size_t nSlots = slots.size();
    // Set if any object had more satisfying leaves than the per-slot cap. Reported once
    // at the end: a truncated set is still a correct FIRST scan, but a later
    // Changed/Decreased refine can only re-read what was kept -- so a small cap can hide
    // every derived-class field behind AActor's.
    bool capHit = false;
    if (nSlots < 2) return result;                       // a group needs >= 2 values
    for (const auto& sp : slots)
        if (sp.targets.entries.empty()) return result;   // a slot that fits no width => no hits

    // Lean leaf enumeration: only read 1-byte fields when a slot wants them.
    bool wantByte = false;
    for (const auto& sp : slots)
        if (sp.dt == Radar::DataType::NumericAll ||
            sp.dt == Radar::DataType::Int8 || sp.dt == Radar::DataType::UInt8) { wantByte = true; break; }

    // Native-C: the union of widths any slot can represent (distinct dt across
    // all slots' target entries). The raw-hole pass reads only these widths at each
    // hole offset, so an int-only group never probes float holes, etc.
    std::vector<Radar::DataType> nativeWidths;
    if (nativeC) {
        for (const auto& sp : slots)
            for (const auto& e : sp.targets.entries) {
                bool seen = false;
                for (Radar::DataType w : nativeWidths) if (w == e.dt) { seen = true; break; }
                if (!seen) nativeWidths.push_back(e.dt);
            }
    }
    std::vector<uint8_t> nativeWinBuf;   // reused per-object window buffer

    std::vector<Orden::SlotTarget> ordenSlots;
    ordenSlots.reserve(nSlots);
    for (const auto& sp : slots) {
        Orden::SlotTarget t;
        t.targets   = &sp.targets;
        t.st        = sp.st;
        t.roundMode = sp.roundMode;
        t.targets2  = &sp.targets2;   // Between upper bound (unused for other types)
        ordenSlots.push_back(t);
    }

    const int32_t total = GetCount();
    constexpr size_t kLeafCap        = 4096;   // object-block leaf cap
    constexpr size_t kMaxDeepBlocks  = 8192;   // distinct container blocks per object
    constexpr size_t kMaxBlockLeaves = 1024;   // leaves per deep block

    std::unordered_map<uintptr_t, char>       eligible;        // cls -> 1 keep / 0 skip (game_only)
    std::unordered_map<uintptr_t, uint32_t>   instanceIntern;  // obj -> instanceIdx (blocks share)
    std::unordered_map<std::string, uint32_t> descIntern;      // "class|name|off" -> descriptorIdx

    auto internInstance = [&](uintptr_t obj, int32_t objIndex, const std::string& name) -> uint32_t {
        auto it = instanceIntern.find(obj);
        if (it != instanceIntern.end()) return it->second;
        uint32_t idx = static_cast<uint32_t>(result.instances.size());
        Radar::InstanceRecord inst;
        inst.instanceAddr  = obj;
        inst.instanceIndex = objIndex;
        inst.instanceName  = name;
        result.instances.push_back(std::move(inst));
        instanceIntern.emplace(obj, idx);
        return idx;
    };

    auto internDesc = [&](const std::string& className, const GroupLeafMeta& meta) -> uint32_t {
        // Direct leaves intern by (class, field, offset, type) across instances. A deep leaf's
        // name holds its outer indices and a "[]" for its own, so the elements of one
        // container share a descriptor and the slot match carries the element index.
        std::string key = GroupDescInternKey(className, meta);
        auto it = descIntern.find(key);
        if (it != descIntern.end()) return it->second;
        Radar::FieldDescriptor d;
        d.className         = className;
        d.definingClassName = meta.definingClass;
        d.fieldName         = meta.fieldName;
        d.fieldType         = meta.fieldType;
        d.fieldOffset       = meta.offset;
        d.boolFieldMask     = meta.boolMask;
        d.isNativeC         = meta.isNativeC;     // the native-C badge flows via the descriptor
        d.guessedType       = meta.guessedType;
        d.objectFlags       = meta.objectFlags;
        d.valueFlags        = meta.valueFlags;
        uint32_t idx = static_cast<uint32_t>(result.descriptors.size());
        result.descriptors.push_back(std::move(d));
        descIntern.emplace(std::move(key), idx);
        return idx;
    };

    // Emit one group candidate from a matched block (object-block or deep-block).
    auto emitGroupCandidate = [&](uintptr_t obj, int32_t objIndex, const std::string& name,
                                  const std::string& className,
                                  const std::vector<Orden::Leaf>& blkLeaves,
                                  const std::vector<GroupLeafMeta>& blkMetas,
                                  const std::vector<Orden::SlotMatches>& mout) {
        uint32_t instanceIdx = internInstance(obj, objIndex, name);
        Radar::GroupCandidate gc;
        gc.instanceIdx = instanceIdx;
        gc.slotMatches.resize(nSlots);
        for (size_t s = 0; s < nSlots; ++s) {
            for (int leafIdx : mout[s].leafIdx) {
                const GroupLeafMeta& meta = blkMetas[static_cast<size_t>(leafIdx)];
                gc.slotMatches[s].push_back(GroupSlotMatchFromMeta(meta, internDesc(className, meta), obj, className,
                                                                   blkLeaves[static_cast<size_t>(leafIdx)].bytes));
            }
        }
        result.candidates.push_back(std::move(gc));
    };

    // Per-object scratch (reused).
    std::vector<Orden::Leaf>        leaves;
    std::vector<GroupLeafMeta>      metas;
    std::vector<uintptr_t>          visited;
    std::vector<Orden::SlotMatches> matchOut;
    int32_t scanned = 0;

    // Deep-block scratch + walker (built once; the refs it captures are updated
    // per object). The walker reuses the SAME recursive descent as snapshot capture.
    std::string curClassName;
    uintptr_t   curObjAddr = 0;
    std::unordered_map<std::string, GroupBlock> deepBlocks;
    WalkLeafLimits dlim;
    dlim.maxDepth      = 4;
    dlim.maxElems      = 256;
    dlim.maxTotalElems = kDeepWalkMaxTotalElems;
    dlim.aborted = [&] {
        return Tot::Requested() || (std::chrono::steady_clock::now() - t0 > kDeadline);
    };
    ContainerLeafVisitor deepVisitor = [&](const ContainerLeaf& lf) {
        if (lf.depth < 1) return;                       // depth 0 = object direct (object-block)
        Radar::DataType dt;
        if (!GroupNumericLeafType(lf.leafType, wantByte, dt)) return;   // numeric scope only
        const size_t sz = Radar::SizeOf(dt);
        uint8_t buf[8] = {};
        if (!Macht::ReadBytesSafe(lf.leafAddr, buf, sz)) return;

        std::string blockKey;
        if (lf.leafName.empty()) {            // scalar-container element: the whole array is one block
            blockKey = lf.arrayPath;
        } else {                              // struct-array / map element: this element is one block
            blockKey = lf.arrayPath; blockKey += '['; blockKey += std::to_string(lf.elemIndex); blockKey += ']';
        }
        auto bit = deepBlocks.find(blockKey);
        if (bit == deepBlocks.end()) {
            if (deepBlocks.size() >= kMaxDeepBlocks) return;
            bit = deepBlocks.emplace(blockKey, GroupBlock{}).first;
        }
        GroupBlock& blk = bit->second;
        if (lf.pastFirst ? blk.past >= kMaxGroupPastFirst : blk.leaves.size() - blk.past >= kMaxBlockLeaves) return;
        if (lf.pastFirst) ++blk.past;
        Orden::Leaf ol;
        ol.position     = lf.elemIndex;
        ol.width        = dt;
        ol.elementIndex = lf.elemIndex;
        ol.storage      = lf.leafAddr;
        ol.pastFirst    = lf.pastFirst;
        std::memcpy(ol.bytes, buf, sz);
        blk.leaves.push_back(ol);
        GroupLeafMeta m = DeepGroupLeafMeta(lf.arrayPath, lf.elemIndex, lf.leafName, lf.leafType);
        m.definingClass = curClassName;
        m.leafAddr      = lf.leafAddr;
        m.ownerAddr     = curObjAddr;     // deep leaves are owned by the scanned object
        m.ownerClass    = curClassName;   // ...so the Pivot handoff uses its class
        m.boolMask      = lf.boolMask;
        m.anchor        = lf.anchor;      // the container this element lives in
        if (lf.flags) {
            if (lf.flags->above) m.objectFlags = *lf.flags->above;
            m.valueFlags = FlagsFrom(lf.flags->below, lf.leafAddr);
        }
        blk.metas.push_back(std::move(m));
    };

    for (int32_t i = 0; i < total; ++i) {
        if ((i & 0xFFF) == 0) {
            if (Tot::Requested()) { result.stats.deadlineHit = true; break; }
            if (std::chrono::steady_clock::now() - t0 > kDeadline) { result.stats.deadlineHit = true; break; }
        }
        // Newest-first (coupled with native-C in the UI): walk high-index first so
        // that when the deadline truncates a huge game (hundreds of thousands of
        // objects), the survivors are the most-recently-allocated objects — the
        // just-spawned UI widgets / actors that hold native values — rather than
        // low-index CDOs/templates. `idx` is the true GObjects index used everywhere.
        const int32_t objIdx = newestFirst ? (total - 1 - i) : i;
        uintptr_t obj = GetByIndex(objIdx);
        if (!obj) continue;
        std::string name = Ubel::GetName(obj);
        if (name.empty()) continue;
        uintptr_t cls = Ubel::GetClass(obj);
        if (!cls) continue;

        auto eit = eligible.find(cls);
        if (eit == eligible.end()) {
            // game_only + the opt-in "Auto detect Engine/System noise" pre-filter
            // share one GetFullName(cls) read. The pre-filter reuses the snapshot
            // noise verdict (engine /Script packages + engine leaf bases), whose
            // gameplay guardrail force-keeps Actor/Pawn/component/... so a player
            // Pawn / its components / AttributeSets are never source-skipped.
            std::string clsPath = (gameOnly || preFilterNoise) ? Ubel::GetFullName(cls)
                                                               : std::string();
            bool keep = !(gameOnly && IsEnginePackage(clsPath))
                     && !(preFilterNoise && IsSnapshotNoiseClass(cls, clsPath));
            eit = eligible.emplace(cls, static_cast<char>(keep ? 1 : 0)).first;
        }
        if (!eit->second) continue;
        ++scanned;

        std::string className = Ubel::GetName(cls);
        curObjAddr = obj;

        // --- Object block: the object's direct + struct-nested numeric leaves. ---
        leaves.clear(); metas.clear(); visited.clear();
        size_t pastCount = 0;
        std::vector<uintptr_t> flags;
        CollectGroupLeaves(obj, className, cls, 0, "", wantByte, 0, visited, leaves, metas, kLeafCap, pastCount, flags);
        // Cross-object (opt-in): also fold in the numeric leaves of the sub-objects
        // this actor OWNS (components + GAS AttributeSets), so a group whose values
        // span {actor, components, attribute sets} matches as one block.
        if (crossObject)
            AppendOwnedSubObjectLeaves(obj, wantByte, leaves, metas, kLeafCap, pastCount);
        // Native-C (opt-in): also fold in this object's unmanaged-hole leaves so a
        // group including a native (non-UPROPERTY) value matches. Object block only
        // (never deep — see AppendRawHoleLeaves). Bounded per object.
        if (nativeC)
            AppendRawHoleLeaves(obj, cls, className, slots, nativeWidths, nativeWinBuf,
                                leaves, metas, kLeafCap + pastCount);
        if (leaves.size() >= nSlots && Orden::MatchGroup(leaves, ordenSlots, matchOut,
                                                        perSlotCap, &capHit))
            emitGroupCandidate(obj, objIdx, name, className, leaves, metas, matchOut);

        // --- Deep blocks (opt-in): each numeric container / struct-array element
        // is its own block, reached via the recursive container walk. Finds groups
        // hidden inside deeply-nested containers (e.g. ...WeaponTuneList[0].Tunes[N]). ---
        if (deep && static_cast<int32_t>(result.candidates.size()) < maxResults) {
            curClassName = className;
            deepBlocks.clear();
            // Pass the per-walk element counter so dlim.maxTotalElems actually
            // bounds this object's deep walk. Without it (the 7th arg defaults to nullptr)
            // the budget set at dlim.maxTotalElems above is inert, and a single deep/wide
            // object can run to the global 15 s deadline,
            // consuming the whole scan budget. Mirrors ScanForValue's deepEmit call.
            int64_t deepVisited = 0;
            WalkContainerLeaves(obj, cls, /*pathPrefix*/ "", /*depth*/ 0, dlim, deepVisitor, &deepVisited);
            for (auto& kv : deepBlocks) {
                GroupBlock& blk = kv.second;
                if (blk.leaves.size() < nSlots) continue;
                if (Orden::MatchGroup(blk.leaves, ordenSlots, matchOut,
                                      perSlotCap, &capHit))
                    emitGroupCandidate(obj, objIdx, name, className, blk.leaves, blk.metas, matchOut);
                if (static_cast<int32_t>(result.candidates.size()) >= maxResults) break;
            }
        }

        if (static_cast<int32_t>(result.candidates.size()) >= maxResults) {
            result.stats.deadlineHit = true;  // truncated (cap hit)
            break;
        }
    }

    // Report it, don't just log it. The log line below is invisible to the user who is
    // looking at the results grid, and this is the single fact that explains a slot
    // whose "All fields" list is short.
    result.perSlotCapHit = capHit;
    if (capHit) {
        LOG_WARN("ScanForValueGroup: at least one object had more than %d leaves matching a slot "
                 "- the extras were dropped, and a later Changed/Decreased refine can only "
                 "re-read what was kept. Narrow the first scan's range if an expected field is "
                 "missing.", perSlotCap);
    }
    result.stats.scannedObjects = scanned;
    // The classes searched: one a filter left out is in `eligible` as a 0.
    result.stats.scannedClasses = static_cast<int32_t>(
        std::count_if(eligible.begin(), eligible.end(), [](const auto& c) { return c.second != 0; }));
    result.stats.durationMs = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now() - t0).count();
    return result;
}

ValueScanStats RefineGroupCandidates(
    const std::vector<Radar::SlotSpec>&        slots,
    std::vector<Radar::GroupCandidate>&        candidates,
    const std::vector<Radar::FieldDescriptor>& descriptors,
    const std::vector<Radar::InstanceRecord>&  instances) {
    ValueScanStats stats;
    auto t0 = std::chrono::steady_clock::now();
    const size_t nSlots = slots.size();

    // Group result sets are small (the AND across slots is highly selective) and
    // refine only re-reads each candidate's located leaves, so process the whole
    // set into a fresh survivors vector. Each slot match re-reads its ABSOLUTE
    // leafAddr (direct: obj+offset; deep: container element — stale on container
    // realloc, where the SEH-safe read faults and the match is dropped).
    // Diagnostic budget: enough to see a pattern, few enough to stay off the hot path.
    constexpr int kDiagCandidates = 5;
    int dbgCandidates = 0;

    // Re-anchor container-element leaves before re-reading them, using
    // the same pure rule the single-value refine uses. Read each container header ONCE
    // per pass: a block is one container element, so many leaves share one header.
    struct HeaderSnapshot {
        bool                    ok   = false;
        uintptr_t               data = 0;
        int32_t                 num  = 0;
        Macht::TSparseArrayView sa;             // populated for sparse only
    };
    std::unordered_map<uintptr_t, HeaderSnapshot> headerCache;
    auto headerFor = [&](uintptr_t headerAddr, bool sparse) -> const HeaderSnapshot& {
        auto it = headerCache.find(headerAddr);
        if (it != headerCache.end()) return it->second;
        HeaderSnapshot hs;
        if (sparse) {
            if (Macht::ReadTSparseArray(headerAddr, hs.sa)) {
                hs.ok = true; hs.data = hs.sa.Data; hs.num = hs.sa.MaxIndex;
            }
        } else {
            Macht::TArrayView av;
            if (Macht::ReadTArray(headerAddr, av)) {
                hs.ok = true; hs.data = av.Data; hs.num = av.Count;
            }
        }
        return headerCache.emplace(headerAddr, hs).first->second;
    };
    int32_t reanchorDropped = 0, reanchorRepointed = 0;
    bool warnedUnstamped = false;

    std::vector<Radar::GroupCandidate> survivors;
    survivors.reserve(candidates.size());
    for (auto& gc : candidates) {
        if (gc.slotMatches.size() != nSlots) continue;
        if (gc.instanceIdx >= instances.size()) continue;   // defensive
        bool alive = true;
        // Per-slot drop tally for the first few candidates. Without it a refine that prunes to
        // zero says only "0 surviving", the same output for different causes: the leaf could
        // not be read, its width has no target, the predicate rejected it, or the survivors
        // could not form a distinct assignment.
        const bool diag = (dbgCandidates < kDiagCandidates);
        int dRead = 0, dWidth = 0, dNoTarget = 0, dPredicate = 0, dKept = 0, dEntered = 0;
        int dReanchor = 0;   // dropped because its container moved/shrank under it
        for (size_t s = 0; s < nSlots && alive; ++s) {
            // Per-slot predicate. Prev-value types (Changed/Increased/...)
            // compare each leaf's re-read bytes against its own stored prevValue;
            // targeted types (Exact/Bigger/Smaller) against the slot's new target
            // for that leaf's width. prevValue is updated to the latest bytes on
            // every survival so the next refine compares against "what we saw".
            const Radar::ScanType st = slots[s].st;
            const bool usePrev = Radar::IsPrevValueScanType(st);
            std::vector<Radar::GroupSlotMatch> keep;
            keep.reserve(gc.slotMatches[s].size());
            for (auto& sm : gc.slotMatches[s]) {
                ++dEntered;
                if (sm.descriptorIdx >= descriptors.size()) { ++dWidth; continue; }
                Radar::DataType width;
                if (!Radar::TryDataTypeFromPropertyTypeName(descriptors[sm.descriptorIdx].fieldType, width))
                    { ++dWidth; continue; }
                const size_t sz = Radar::SizeOf(width);
                if (sz == 0 || sz > 8) { ++dWidth; continue; }

                // Re-anchor BEFORE reading leafAddr. `Unknown` / `Direct` /
                // `UnverifiableNested` fall straight through unchanged.
                const Radar::LeafAnchor& an = sm.anchor;
                if (an.kind == Radar::ValueAnchor::ArrayElement
                    || an.kind == Radar::ValueAnchor::SparseElement) {
                    const bool sparse = (an.kind == Radar::ValueAnchor::SparseElement);
                    const HeaderSnapshot& hs = headerFor(an.header, sparse);
                    if (!hs.ok) { ++dReanchor; ++reanchorDropped; continue; }   // container gone
                    const bool slotAlloc =
                        !sparse || Macht::IsSparseIndexAllocated(hs.sa, sm.elementIndex);
                    switch (Radar::RefineContainerAnchor(an.kind, sm.elementIndex, an.num,
                                                         an.data, hs.data, hs.num, slotAlloc)) {
                        case Radar::RefineAnchorVerdict::Drop:
                            ++dReanchor;          // per-candidate diagnostic bucket
                            ++reanchorDropped;    // whole-pass summary
                            continue;
                        case Radar::RefineAnchorVerdict::Repoint:
                            // Exact by construction: every leaf in the buffer shifts by the
                            // same delta, whatever its stride or intra-element offset was.
                            sm.leafAddr    = Radar::RepointByBufferMove(sm.leafAddr, an.data, hs.data);
                            sm.anchor.data = hs.data;
                            sm.anchor.num  = hs.num;
                            ++reanchorRepointed;
                            break;
                        case Radar::RefineAnchorVerdict::KeepAddress:
                            sm.anchor.num = hs.num;   // keep the stamp current for the NEXT refine
                            break;
                    }
                } else if (sm.elementIndex >= 0 && an.kind == Radar::ValueAnchor::Unknown
                           && !warnedUnstamped) {
                    // A container element with no stamp at all. The deep visitor is the only
                    // writer of elementIndex >= 0 into a GroupLeafMeta, and it always relays
                    // an anchor -- so this can only mean one of the by-name hops
                    // (ContainerLeaf -> GroupLeafMeta -> GroupSlotMatch) dropped it. Warn
                    // once; do NOT change the verdict, which would turn a wiring bug into a
                    // scan regression.
                    warnedUnstamped = true;
                    Sein::Warn("SCAN:grp",
                        "RefineGroup: container element '%s' carries no ValueAnchor -- a leaf "
                        "metadata hop dropped it; this leaf is refined at its stale absolute "
                        "address",
                        Radar::FieldDisplayName(descriptors[sm.descriptorIdx], sm.elementIndex).c_str());
                }

                uint8_t buf[8] = {};
                // An optional it is in that was reset: its bytes are still the old value.
                const Radar::FieldDescriptor& held = descriptors[sm.descriptorIdx];
                if (!AllFlagsSet(held.objectFlags, sm.ownerAddr) || !AllFlagsSet(held.valueFlags, sm.leafAddr)) { ++dRead; continue; }
                if (!Macht::ReadBytesSafe(sm.leafAddr, buf, sz)) { ++dRead; continue; }
                // [W2-ORDEN-FINDENTRY] Two shapes, as in the single-value refine: a prev-value
                // refine compares against the stored bytes, a targeted one against a target
                // ENTRY whose verdict may be "every value of this width matches".
                // Find() cannot express that verdict: through it, `Bigger -5` would prune every unsigned leaf.
                const Radar::NumericTargetSet::Entry* cmpEntry =
                    usePrev ? nullptr : slots[s].targets.FindEntry(width);
                if (!usePrev && !cmpEntry) { ++dNoTarget; continue; }   // no value of this width can satisfy it
                const uint8_t* cmp2 = nullptr;
                if (st == Radar::ScanType::Between) {
                    cmp2 = slots[s].targets2.Find(width);
                    if (!cmp2) { ++dNoTarget; continue; }    // upper bound can't fit this width
                }
                const bool pass = usePrev
                    ? Radar::ComparePredicate(width, st, buf, sm.prevValue, cmp2, slots[s].roundMode)
                    : Radar::ComparePredicate(width, st, buf, cmpEntry, cmp2, slots[s].roundMode);
                if (!pass) { ++dPredicate; continue; }
                std::memcpy(sm.prevValue, buf, sz);
                ++dKept;
                keep.push_back(sm);
            }
            gc.slotMatches[s] = std::move(keep);
            if (gc.slotMatches[s].empty()) alive = false;
        }
        const bool feasible = alive && GroupCandidateFeasible(gc);
        if (diag) {
            ++dbgCandidates;
            const char* verdict = !alive     ? "DROPPED (a slot has no surviving leaf)"
                                : !feasible  ? "DROPPED (survivors cannot form a DISTINCT assignment "
                                               "-- every slot matched the same leaf)"
                                             : "kept";
            Sein::Debug("SCAN:grp",
                "RefineGroup cand[%u]: %s | leaves entered=%d kept=%d | dropped: unreadable=%d "
                "bad-width=%d no-target-for-width=%d predicate-said-no=%d container-moved=%d",
                (unsigned)gc.instanceIdx, verdict, dEntered, dKept, dRead, dWidth, dNoTarget,
                dPredicate, dReanchor);
        }
        if (feasible)
            survivors.push_back(std::move(gc));
    }
    candidates = std::move(survivors);

    stats.scannedObjects = static_cast<int32_t>(candidates.size());
    stats.durationMs = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now() - t0).count();
    // Only when it actually fired. `repointed` is the half that is a GAIN: a grown container
    // leaves every element address stale, and without the re-anchor those leaves would be lost.
    if (reanchorDropped || reanchorRepointed) {
        Sein::Info("SCAN:grp",
                   "RefineGroup re-anchor: %d container element(s) repointed after a realloc, "
                   "%d dropped (slot freed / container shrank / header gone)",
                   reanchorRepointed, reanchorDropped);
    }
    return stats;
}

// Native-C: append an object's UNMANAGED-hole guesses as synthetic snapshot
// fields, so a captured snapshot ALSO carries native (non-UPROPERTY) values for the
// SPC diff / Class Pivot consumers. Reuses the "Guess What" engine (Ubel::GuessGapTypes)
// over each hole, then NORMALIZES each guessed type to the canonical UE property-type
// string (Ubel::NormalizeGuessedTypeToProperty) — MANDATORY, because the C# consumer
// SnapshotNumeric.TryFromHex switches on exact "FloatProperty"/"IntProperty"/... and
// would store a NULL numeric_value (breaking SPC compare + Pivot decode) for a suffixed
// "Float?"/"Int32?". Pointer/Padding guesses normalize to "" and are DROPPED (not
// gameplay numerics; they'd pollute the Pivot value picker). Field names are
// "<raw@0xNN>" — offset-only, so the same hole joins across snapshots regardless of the
// guessed value, and so SPC/Pivot (which key on prop_name + offset) treat it uniformly;
// matches the value and group scans' raw-hole discriminator. Honors the snapshot numericScope (e.g. Byte guesses
// drop under NumericNoByte). Bounded per object (kMaxRawSnapFields).
void AppendRawHoleFields(uintptr_t obj, uintptr_t cls, Radar::DataType numericScope,
                         std::vector<SnapshotField>& out,
                         Aura::NumericFamily family = Aura::NumericFamily::Any) {
    const std::vector<Radar::DataType>& members = Radar::MultiNumericMembers(numericScope);
    if (members.empty()) return;   // numericScope isn't a meta type -> capture nothing

    const ClassInfo& ci = Ubel::WalkClassEx(cls);   // memoized — BY REF, no copy
    const int32_t headerEnd = DynOff::UOBJECT_OUTER + 8;
    const int32_t winEnd = NativeWindowEnd(ci, headerEnd);
    if (winEnd <= headerEnd) return;

    auto holes = Ubel::ComputeClassHoles(ci, headerEnd, winEnd);
    if (holes.empty()) return;

    auto inScope = [&](Radar::DataType dt) {
        for (Radar::DataType m : members) if (m == dt) return true;
        return false;
    };

    constexpr int kMaxRawSnapFields = 256;   // per object
    int added = 0;
    std::vector<Ubel::LiveFieldValue> guesses;
    for (const auto& hole : holes) {
        if (added >= kMaxRawSnapFields) break;
        guesses.clear();
        Ubel::GuessGapTypes(obj, hole.start, hole.end, guesses);
        for (const auto& g : guesses) {
            if (added >= kMaxRawSnapFields) break;
            std::string canon = Ubel::NormalizeGuessedTypeToProperty(g.typeName);
            if (canon.empty()) continue;   // padding / pointer -> drop
            Radar::DataType dt;
            if (!Radar::TryDataTypeFromPropertyTypeName(canon, dt)) continue;
            if (!inScope(dt)) continue;    // honor numericScope (e.g. Byte under NoByte)
            if (!Aura::NumericDataTypeInFamily(dt, family)) continue;   // type-family narrowing
            SnapshotField sf;
            char nb[32];
            snprintf(nb, sizeof(nb), "<raw@0x%X>", g.offset);
            sf.name   = nb;
            sf.offset = g.offset;
            sf.type   = canon;            // canonical -> SnapshotNumeric decodes it
            sf.hex    = g.hexValue;       // little-endian hex, width already matches canon
            out.push_back(std::move(sf));
            ++added;
        }
    }
}

// True if `cls` is pure engine/system noise that should be skipped at snapshot
// CAPTURE time (source-level) so it never enters the store — the in-loop mirror
// of ClassifyNoiseClasses (same /Script-package + engine-leaf-base rules), but
// single-pass with no histogram pre-scan. The gameplay guardrail wins first
// (Actor/component/Pawn-derived classes are force-kept; see DecideSnapshotNoise +
// SnapshotGameplayKeepBases). `classPath` is the caller's already-computed
// Ubel::GetFullName(cls) — reused on a cache miss, ignored on a hit. Per-thread
// memoized on the class pointer to amortize the bounded super-chain walks across
// a chunk's many same-class instances. Thread-safe: pure string + read-only
// memory reads (the thread_local cache is per-worker, no shared state).
static bool IsSnapshotNoiseClass(uintptr_t cls, const std::string& classPath) {
    thread_local std::unordered_map<uintptr_t, char> verdictCache;
    auto it = verdictCache.find(cls);
    if (it != verdictCache.end()) return it->second != 0;

    bool noise = DecideSnapshotNoise(
        ClassDerivesFromAny(cls, SnapshotGameplayKeepBases()),   // guardrail wins
        IsEnginePackage(classPath),
        ClassDerivesFromAny(cls, SnapshotEngineNoiseBases()));
    verdictCache.emplace(cls, noise ? char{1} : char{0});
    return noise;
}

// True if `cls` is a GAMEPLAY class (Actor/component/Pawn/Character/Controller/
// PlayerState/GameInstance-derived; see SnapshotGameplayKeepBases) — the usual
// carriers of the values users hunt. Opts these classes into TOP-LEVEL
// scalar-array capture (e.g. a Pawn's numeric stat-bank TArray<float>), which is
// otherwise skipped for every object to keep the DB small (see the guard in
// CaptureStructArrays). Thread-local memoized on the class pointer, mirroring
// IsSnapshotNoiseClass's super-chain-walk amortization. Thread-safe: pure
// read-only memory reads + a per-worker cache.
static bool IsSnapshotGameplayClass(uintptr_t cls) {
    thread_local std::unordered_map<uintptr_t, char> verdictCache;
    auto it = verdictCache.find(cls);
    if (it != verdictCache.end()) return it->second != 0;
    bool keep = ClassDerivesFromAny(cls, SnapshotGameplayKeepBases());
    verdictCache.emplace(cls, keep ? char{1} : char{0});
    return keep;
}

SnapshotChunkResult CaptureSnapshotChunk(int32_t offset, int32_t limit,
                                         bool gameOnly,
                                         Radar::DataType numericScope,
                                         int32_t arrayCap,
                                         bool captureNativeC,
                                         bool skipNoiseClasses,
                                         NumericFamily family) {
    SnapshotChunkResult result;
    const int32_t total = GetCount();
    result.total = total;

    if (offset < 0) offset = 0;
    if (limit < 0)  limit = 0;
    const int32_t end = Grimoire::PageEnd(offset, limit, total);
    result.scanned = end - offset;

    if (result.scanned <= 0) return result;

    // Parallel capture: the chunk's objects are walked across worker threads — a
    // single-threaded walk is the dominant cost on huge games (hundreds of thousands
    // of objects). Every per-object dependency
    // is parallel-safe: Ubel's class/name/struct caches are mutex-guarded and return
    // value copies (the same primitives ScanForValue already parallelizes), the
    // Native-C GuessGapTypes pass uses a thread_local buffer, and Macht reads are
    // SEH-isolated. Each worker fills its OWN object vector; we concat them after
    // (order is irrelevant — every row carries its GObjects index, the SQLite key).
    //
    // The chunk processes its WHOLE [offset, end) range — there is deliberately NO
    // per-chunk wall-clock deadline: the C# pager advances by `scanned` (= the full
    // range), so progress must stay CONTIGUOUS (an early parallel return would leave
    // index holes that the pager would skip = data loss). The per-object caps
    // (deep-walk maxTotalElems / Native-C kMaxRawSnapFields) plus the chunk size
    // bound the work, and Tot (client-gone / shutdown) still cancels cooperatively
    // via the parallel watcher + the body's stride check. SnapshotChunkSize is sized
    // >= ScanThreadCount's 8192 threshold so each full chunk runs multi-threaded.
    struct ThreadResult { std::vector<SnapshotObject> objects; };
    const int32_t chunkLen = end - offset;

    // Phase-0 telemetry: time the parallel walk + merge so the C# side can report
    // walk-vs-serialize-vs-write per chunk (decides where future optimisation goes).
    const auto walkT0 = std::chrono::steady_clock::now();

    auto scan = ParallelGObjectsScan<ThreadResult>(chunkLen,
        [&](ThreadResult& tr, int32_t beginIdx, int32_t endIdx,
            std::atomic<bool>& deadlineHit) {
        std::vector<std::string> typeNames;   // per-thread reused scratch
        for (int32_t k = beginIdx; k < endIdx; ++k) {
            // Range-relative stride so EACH worker polls cancel on its first
            // iteration (beginIdx) + every 4096 after, regardless of where its
            // sub-range starts (matches the ScanForValue / FindRefs idiom; a
            // chunk-global `k & 0xFFF` would delay cancel on off-aligned workers).
            if (((k - beginIdx) & 0xFFF) == 0) {
                if (deadlineHit.load(std::memory_order_relaxed)) return;
                if (Tot::Requested()) { deadlineHit.store(true, std::memory_order_relaxed); return; }
            }
            const int32_t i = offset + k;   // real GObjects index
            uintptr_t obj = GetByIndex(i);
            if (!obj) continue;

            std::string name = Ubel::GetName(obj);
            if (name.empty()) continue;  // skip unnamed slots (matches get_object_list)

            uintptr_t cls = Ubel::GetClass(obj);
            if (!cls) continue;

            // game_only filter keys on the class path (engine packages skipped).
            std::string classPath = Ubel::GetFullName(cls);
            if (gameOnly && IsEnginePackage(classPath)) continue;

            // Auto-detect Engine/System noise (opt-in, default ON in the UI): skip
            // pure engine/system classes BEFORE the costly per-field walk so they
            // never enter the snapshot — cutting capture time + DB size at the
            // source. The gameplay guardrail inside IsSnapshotNoiseClass force-keeps
            // Actor/component/Pawn-derived classes, so a player Pawn's X/Y/Z is
            // never dropped. Verdict is thread-local memoized per class.
            if (skipNoiseClasses && IsSnapshotNoiseClass(cls, classPath)) continue;

            const ClassInfo& ci = Ubel::WalkClassEx(cls);  // memoized per class — no copy
            if (ci.Fields.empty() && !captureNativeC) continue;   // [SCAN-NO-FIELD-CLASS-SKIPPED-2026-12-23]

            typeNames.clear();
            typeNames.reserve(ci.Fields.size());
            for (const auto& f : ci.Fields) typeNames.push_back(f.ValueType());

            auto picks = Radar::SelectSnapshotNumericFields(typeNames, numericScope);

            SnapshotObject so;
            so.index     = i;  // GObjects index == logical slot index
            so.addr      = obj;
            so.name      = std::move(name);
            so.className = ci.Name;
            so.path      = Ubel::GetFullName(obj);
            uintptr_t outer = Ubel::GetOuter(obj);
            so.outerClassName = outer ? Ubel::GetName(Ubel::GetClass(outer)) : "";

            // Top-level numeric scalar fields. Those past a fixed array's first value: up to a number of an object's.
            int pastLeft = kMaxStructLeafFields;
            for (const auto& p : picks) {
                if (!NumericDataTypeInFamily(p.dt, family)) continue;   // type-family narrowing
                const auto& fi = ci.Fields[p.fieldIndex];
                size_t sz = Radar::SizeOf(p.dt);
                if (sz == 0 || sz > 8) continue;  // defensive; meta members are 1..8B
                const int32_t count = Ubel::FixedCount(fi, ci.PropertiesSize);
                for (int32_t at = 0; at < (std::min)(count, Ubel::kMaxFixedPlaces); ++at) {
                    const Ubel::FieldPlace pl{ &fi, count > 1 ? at : -1, count, fi.Offset + at * fi.Size };
                    uint8_t buf[8] = {};
                    if (pl.Past() && --pastLeft < 0) break;
                    if (!Macht::ReadBytesSafe(obj + pl.offset, buf, sz)) continue;

                    SnapshotField sf;
                    sf.name   = pl.Name();
                    sf.offset = pl.offset;
                    sf.type   = fi.ValueType();
                    sf.hex    = SnapshotBytesToHex(buf, sz);
                    so.fields.push_back(std::move(sf));
                }
            }

            // Inner numeric leaves of PLAIN (non-container) struct members — GAS
            // FGameplayAttributeData (HP/MP BaseValue/CurrentValue), FVector/FRotator
            // (Location/Rotation), etc. Neither the scalar picks above (numeric leaves
            // only) nor CaptureStructArrays (containers only) reach these.
            CaptureDirectStructFields(obj, cls, numericScope, family, so.fields);

            // Container-element leaves at any (bounded) depth — struct-array / map /
            // set elements + nested leaf-containers. Gameplay classes
            // (Actor/Pawn/component/... — the value carriers) additionally capture
            // their TOP-LEVEL numeric scalar arrays (e.g. a Pawn's stat-bank
            // TArray<float>); non-gameplay classes skip those to keep the DB small.
            so.arraysCut = !CaptureStructArrays(obj, cls, numericScope, arrayCap, so.arrays, family,
                                                /*captureTopLevelScalarArrays*/ IsSnapshotGameplayClass(cls), &so.arraysCapped);

            // Native-C (opt-in): append this object's unmanaged-hole guesses as
            // synthetic "<raw@0xNN>" fields so the snapshot also carries native
            // (non-UPROPERTY) values for SPC diff / Class Pivot.
            if (captureNativeC)
                AppendRawHoleFields(obj, cls, numericScope, so.fields, family);

            // Keep objects with any captured scalar field OR array element, and those that had some which were not read.
            if (so.fields.empty() && so.arrays.empty() && !so.arraysCut && !so.arraysCapped) continue;
            tr.objects.push_back(std::move(so));
        }
    });

    // Merge per-thread objects (ascending tid -> ascending index; order is
    // irrelevant to the SQLite store, which keys each row by its GObjects index).
    size_t totalObjs = 0;
    for (auto& tr : scan.perThread) totalObjs += tr.objects.size();
    result.objects.reserve(totalObjs);
    for (auto& tr : scan.perThread)
        for (auto& so : tr.objects) {
            if (so.arraysCut) ++result.arraysCut;
            if (so.arraysCapped) ++result.arraysCapped;
            result.objects.push_back(std::move(so));
        }
    if (result.arraysCut)
        Sein::Warn("PIPE:snapshot", "CaptureSnapshotChunk: %d object(s) hold more container elements than one object's "
                                    "budget; the elements past it are not in this snapshot", result.arraysCut);

    result.walkMs = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now() - walkT0).count();

    // Tot cancellation (client gone / shutdown) — the partial chunk is discarded by
    // the disconnected/closing C# side, so result.scanned is left at the full range.
    if (scan.deadlineHit)
        Sein::Warn("PIPE:snapshot", "CaptureSnapshotChunk: cancelled (client gone / shutdown)");
    // A fault is NOT a cancellation, and saying "cancelled" for it would name a cause that
    // did not happen. Unlike the cancel case the C# side is still listening, so this chunk
    // is about to be stored — with a hole in it. So the fact travels with the chunk
    // (`worker_faulted`) and the UI finalises the snapshot UNUSABLE. [W1-SNAP-FAULT]
    if (scan.workerFaulted) {
        result.workerFaulted = true;
        Sein::Warn("PIPE:snapshot", "CaptureSnapshotChunk: a worker FAULTED — this chunk "
                                    "is missing an index range and the snapshot is partial");
    }

    return result;
}


// [LIVEFUNCS-STEP3] A region VirtualQuery reports has one state, type and protection throughout, so
// its verdict holds for every address in it; non-code regions are kept too, so a run of bad pointers asks once each.
bool CodeRangeCache::IsCode(uintptr_t p) {
    if (p < 0x10000) return false;
    for (const Range& r : ranges)
        if (p >= r.lo && p < r.hi) return r.code;
    ++queries;
    MEMORY_BASIC_INFORMATION mbi{};
    if (VirtualQuery(reinterpret_cast<LPCVOID>(p), &mbi, sizeof(mbi)) == 0) return false;
    const DWORD execMask = PAGE_EXECUTE | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY;
    Range r;
    r.lo = reinterpret_cast<uintptr_t>(mbi.BaseAddress);
    r.hi = r.lo + mbi.RegionSize;
    r.code = mbi.State == MEM_COMMIT && mbi.Type == MEM_IMAGE && !(mbi.Protect & PAGE_GUARD) &&
             (mbi.Protect & execMask) != 0;
    ranges.push_back(r);
    return r.code;
}

// [LIVEFUNCS-STEP3] The native-entry index (Aura.h).
void SortCodeEntries(std::vector<CodeEntry>& entries) {
    std::sort(entries.begin(), entries.end(), [](const CodeEntry& a, const CodeEntry& b) {
        return a.code != b.code ? a.code < b.code : a.ufunc < b.ufunc;
    });
    entries.erase(std::unique(entries.begin(), entries.end(),
                              [](const CodeEntry& a, const CodeEntry& b) { return a.code == b.code && a.ufunc == b.ufunc; }),
                  entries.end());
}

size_t LookupCodeEntry(const std::vector<CodeEntry>& sorted, uintptr_t code, uintptr_t& ufunc) {
    ufunc = 0;
    const auto lo = std::lower_bound(sorted.begin(), sorted.end(), code,
                                     [](const CodeEntry& e, uintptr_t c) { return e.code < c; });
    auto hi = lo;
    while (hi != sorted.end() && hi->code == code) ++hi;
    if (lo == hi) return 0;
    ufunc = lo->ufunc;
    return static_cast<size_t>(hi - lo);
}

bool CollectCodeEntries(std::vector<CodeEntry>& out, CodeIndexStats* stats) {
    out.clear();
    CodeIndexStats s;
    const auto t0 = std::chrono::steady_clock::now();
    // A class pointer's verdict, read once: a pool of hundreds of thousands holds a few thousand classes.
    std::unordered_map<uintptr_t, bool> isFunctionClass;
    CodeRangeCache codeRanges;
    const bool whole = ForEach([&](int32_t, uintptr_t obj) {
        ++s.objects;
        uintptr_t cls = 0;
        if (!Macht::ReadSafe(obj + Grimoire::OFF_UOBJECT_CLASS, cls) || !cls) return true;
        auto it = isFunctionClass.find(cls);
        if (it == isFunctionClass.end()) {
            uint32_t nameIdx = 0;
            bool fn = false;
            if (Macht::ReadSafe(cls + Grimoire::OFF_UOBJECT_NAME, nameIdx)) {
                const std::string n = Serie::GetString(nameIdx);
                fn = n == "Function" || n == "DelegateFunction" || n == "SparseDelegateFunction";
            }
            it = isFunctionClass.emplace(cls, fn).first;
        }
        if (!it->second) return true;
        ++s.functions;
        const auto c0 = std::chrono::steady_clock::now();
        const uintptr_t slot = IndexFuncSlot(obj);
        const uintptr_t code = slot && codeRanges.IsCode(slot) ? slot : 0;
        s.codeMicros += static_cast<uint64_t>(
            std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - c0).count());
        if (code) out.push_back(CodeEntry{ code, obj });
        return true;
    });
    SortCodeEntries(out);
    s.totalMicros = static_cast<uint64_t>(
        std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - t0).count());
    if (stats) *stats = s;
    return whole;
}

} // namespace Aura
