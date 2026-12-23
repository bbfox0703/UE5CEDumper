// ============================================================================
// UE5CEDumper — how the engine's global pointers are found (Genau.cpp), over instructions written into this process.
//
//   A scan that finds nothing says so. A scan that finds the WRONG address says it succeeded, and everything after it
//   reads garbage. So what is checked here is mostly what is refused, and in which order candidates are asked.
//
//   This program is the game: the instructions a pattern looks for are written into an executable section of its own
//   image, what they refer to into its data section, and the engine's heap objects onto the heap. A second module, a
//   DLL built from res/genau_module_fixture.cpp, stands for an engine module of a modular build -- or, copied under
//   another name, for somebody else's.
//
// WHY IT #includes THE .cpp: the scan and its reports are Genau.cpp's file statics.
// ============================================================================
#include <algorithm>
#include <atomic>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <functional>
#include <initializer_list>
#include <map>
#include <string>
#include <utility>
#include <vector>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include "Flamme.h"
#include "Genau.h"
#include "Serie.h"
#include "Tot.h"

// ── the neighbours ──────────────────────────────────────────────────────────────────────────────────────────────

static std::vector<std::string> g_log;
static void Capture(const char* level, const char* fmt, va_list ap) {
    char line[2048];
    vsnprintf(line, sizeof line, fmt, ap);
    g_log.emplace_back(std::string(level) + " " + line);
}
namespace Sein {
void Info(const char*, const char* fmt, ...)  { va_list ap; va_start(ap, fmt); Capture("INFO", fmt, ap); va_end(ap); }
void Warn(const char*, const char* fmt, ...)  { va_list ap; va_start(ap, fmt); Capture("WARN", fmt, ap); va_end(ap); }
void Error(const char*, const char* fmt, ...) { va_list ap; va_start(ap, fmt); Capture("ERROR", fmt, ap); va_end(ap); }
void Debug(const char*, const char* fmt, ...) { va_list ap; va_start(ap, fmt); Capture("DEBUG", fmt, ap); va_end(ap); }
void Summary(const char*, ...) {}
}  // namespace Sein

static int32_t g_timeoutSet = 0;
namespace Stark {
void SetInvokeTimeoutMs(int32_t ms) { g_timeoutSet = ms; }
bool IsGameThreadResponsive(int32_t) { return true; }
}  // namespace Stark

uint32_t g_cachedUEVersion = 0;
uintptr_t g_cachedGWorld = 0;
std::atomic<bool> g_initInProgress{false};

// The cache file: what is loaded is what the test says, and what is saved is kept here. Never the user's own file.
static Flamme::ScanHints g_hints;
static bool g_experimental = false;
struct Saved { std::string hash, game; Genau::EnginePointers ptrs; };
static std::vector<Saved> g_saved;
namespace Flamme {
ScanHints LoadHints(const char*) { return g_hints; }
bool IsExperimentalEnabled() { return g_experimental; }
void SaveResults(const char* hash, const Genau::EnginePointers& p, const char* game) { g_saved.push_back({ hash, game, p }); }
}  // namespace Flamme

// Wine's ntdll exports these two; Windows' exports neither.
static const char* g_wineVersion = nullptr;
static bool g_wineExports = false, g_wineHostExport = false;
static const char *g_wineSys = nullptr, *g_wineRel = nullptr;
static const char* __cdecl FxWineVersion() { return g_wineVersion; }
static void __cdecl FxWineHost(const char** s, const char** r) { *s = g_wineSys; *r = g_wineRel; }
static FARPROC FxGetProcAddress(HMODULE h, const char* name) {
    if (h == ::GetModuleHandleW(L"ntdll.dll")) {
        if (!strcmp(name, "wine_get_version")) return g_wineExports ? reinterpret_cast<FARPROC>(&FxWineVersion) : nullptr;
        if (!strcmp(name, "wine_get_host_version")) return g_wineHostExport ? reinterpret_cast<FARPROC>(&FxWineHost) : nullptr;
    }
    return ::GetProcAddress(h, name);
}

// Which file the game's own exe is: this program's, unless a test names another.
static std::wstring g_exePath;
static DWORD FxGetModuleFileNameW(HMODULE h, wchar_t* out, DWORD len) {
    if (h || g_exePath.empty()) return ::GetModuleFileNameW(h, out, len);
    wcscpy_s(out, len, g_exePath.c_str());
    return static_cast<DWORD>(g_exePath.size());
}

#define GetProcAddress FxGetProcAddress
#define GetModuleFileNameW FxGetModuleFileNameW
#include "../src/Genau.cpp"  // NOLINT -- see "WHY IT #includes THE .cpp" above
#undef GetProcAddress
#undef GetModuleFileNameW

// ── harness ─────────────────────────────────────────────────────────────────────────────────────────────────────

static int g_pass = 0, g_fail = 0;
static void check(const std::string& label, bool cond, const std::string& got = {}) {
    if (cond) { ++g_pass; }
    else { ++g_fail; printf("  FAIL  %s%s%s\n", label.c_str(), got.empty() ? "" : "   got: ", got.c_str()); }
}
static void blk(const char* name) { printf("- %s\n", name); }
static int Said(const std::string& part) {
    return static_cast<int>(std::count_if(g_log.begin(), g_log.end(), [&](const std::string& l) { return l.find(part) != std::string::npos; }));
}
static std::string Hex(uintptr_t v) { char b[32]; snprintf(b, sizeof b, "0x%llX", static_cast<unsigned long long>(v)); return b; }
static uintptr_t Addr(const void* p) { return reinterpret_cast<uintptr_t>(p); }

// ── the game's image: code, data and heap ───────────────────────────────────────────────────────────────────────

#pragma section(".fxcode", read, execute)
__declspec(allocate(".fxcode")) extern const uint8_t kCode[0x8000] = { 0xCC };
static uint8_t* const g_code = const_cast<uint8_t*>(kCode);
alignas(16) static uint8_t g_data[0x1000] = { 1 };   // initialised: in .data, the image's first writable section

static bool Writable(void* at, size_t size) {
    DWORD old = 0;
    return VirtualProtect(at, size, PAGE_EXECUTE_READWRITE, &old) != 0;
}
static void Wipe() {
    std::memset(g_code, 0xCC, sizeof kCode);
    std::memset(g_data, 0, sizeof g_data);
}
static void Put(uint8_t* at, std::initializer_list<int> bytes) { for (int b : bytes) *at++ = static_cast<uint8_t>(b); }
static void Ptr(void* at, uintptr_t v) { memcpy(at, &v, sizeof v); }
static void I32(void* at, int32_t v) { memcpy(at, &v, sizeof v); }

// Heap memory that is never given back, so no address in a test is ever another object's later.
static uint8_t* Heap(size_t size) {
    static uint8_t* s_at = nullptr;
    static size_t s_left = 0;
    size = (size + 15) & ~size_t{ 15 };
    if (size > s_left) {
        s_left = (std::max)(size, size_t{ 0x100000 });
        s_at = static_cast<uint8_t*>(VirtualAlloc(nullptr, s_left, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE));
        if (!s_at) { printf("fixture: no memory\n"); exit(2); }
    }
    uint8_t* p = s_at;
    s_at += size;
    s_left -= size;
    return p;
}

// A pattern as the bytes it matches: a free nibble is 0.
static std::vector<uint8_t> BytesOf(const char* pattern) {
    Macht::ParsedPattern p;
    if (!Macht::ParsePattern(pattern, p)) { printf("fixture: bad pattern %s\n", pattern); exit(2); }
    return p.bytes;
}
// Writes what `sig` looks for at `at`, its instruction referring to `target`. Returns the end of what was written.
static uint8_t* Plant(const AobSignature& sig, uint8_t* at, uintptr_t target) {
    const std::vector<uint8_t> b = BytesOf(sig.pattern);
    memcpy(at, b.data(), b.size());
    const int32_t disp = static_cast<int32_t>(static_cast<int64_t>(target) - static_cast<int64_t>(Addr(at) + sig.instrOffset + sig.totalLen));
    memcpy(at + sig.instrOffset + sig.opcodeLen, &disp, 4);
    return at + (std::max)(b.size(), static_cast<size_t>(sig.instrOffset + sig.totalLen));
}
static AobSignature Lea(const char* id, const char* pattern, int priority = 50, AobTarget target = AobTarget::GObjects) {
    return { id, pattern, target, AobResolve::RipDirect, 0, 3, 7, 0, priority, 0, false, "T", "" };
}

// The validator a scan is given: which addresses it accepts, and how often it was asked.
static std::vector<uintptr_t> g_accept, g_asked;
static std::function<void()> g_onAsk;
static bool Accept(uintptr_t a) {
    g_asked.push_back(a);
    if (g_onAsk) g_onAsk();
    return std::find(g_accept.begin(), g_accept.end(), a) != g_accept.end();
}

static Genau::ScanReport g_rep;
static uintptr_t Scan(const std::vector<AobSignature>& sigs, bool modules = false, bool producesAnchor = false, const char* hint = nullptr) {
    g_rep = Genau::ScanReport{};
    g_rep.targetName = "T";
    g_log.clear();
    g_asked.clear();
    return Genau::ScanForTarget(sigs.data(), sigs.size(), Accept, g_rep, modules, producesAnchor, hint);
}
static std::string Tried() {
    std::string s;
    for (const auto& r : g_rep.results) s += std::string(s.empty() ? "" : " ") + r.id + ":" + std::to_string(r.hitCount) + (r.validated ? "!" : "");
    return s;
}

// ── a second module ─────────────────────────────────────────────────────────────────────────────────────────────

struct Module {
    HMODULE  h = nullptr;
    uint8_t* code = nullptr;
    uint8_t* data = nullptr;
    explicit Module(const std::wstring& path) {
        h = LoadLibraryW(path.c_str());
        if (!h) { printf("fixture: %ls did not load (%lu)\n", path.c_str(), GetLastError()); exit(2); }
        code = reinterpret_cast<uint8_t*>(::GetProcAddress(h, "g_fixtureCode"));
        data = reinterpret_cast<uint8_t*>(::GetProcAddress(h, "g_fixtureData"));
        if (!code || !data || !Writable(code, 0x1000)) { printf("fixture: %ls is not the fixture\n", path.c_str()); exit(2); }
    }
    ~Module() { if (h) FreeLibrary(h); }
    Module(const Module&) = delete;
    Module& operator=(const Module&) = delete;
};
static std::filesystem::path BesideMe(const wchar_t* name) {
    wchar_t self[MAX_PATH] = {};
    ::GetModuleFileNameW(nullptr, self, MAX_PATH);
    return std::filesystem::path(self).parent_path() / name;
}
static const wchar_t* const kEngineDll = L"genau_module_fixture.dll";

// ── the signature tables ────────────────────────────────────────────────────────────────────────────────────────

// Every row that decodes an instruction, against the bytes it was written for: the address it names is the one the
// instruction refers to. A row whose instruction is counted from the wrong byte resolves to an address nobody meant.
static void Rows() {
    blk("ROWS - every row of every table resolves what its instruction refers to");
    struct Table { const char* name; const AobSignature* rows; size_t n; };
    const Table tables[] = {
        { "GObjects", Sig::GOBJECTS_PATTERNS, std::size(Sig::GOBJECTS_PATTERNS) },
        { "GNames",   Sig::GNAMES_PATTERNS,   std::size(Sig::GNAMES_PATTERNS) },
        { "GWorld",   Sig::GWORLD_PATTERNS,   std::size(Sig::GWORLD_PATTERNS) },
        { "Sparse",   Sig::SPARSE_PATTERNS,   std::size(Sig::SPARSE_PATTERNS) },
        { "GEngine",  Sig::GENGINE_PATTERNS,  std::size(Sig::GENGINE_PATTERNS) },
    };
    int rows = 0;
    const uintptr_t slot = Addr(g_data + 0x100), heap = Addr(Heap(0x100));
    for (const Table& t : tables) {
        for (size_t i = 0; i < t.n; ++i) {
            const AobSignature& s = t.rows[i];
            if (s.resolve != AobResolve::RipDirect && s.resolve != AobResolve::RipBoth && s.resolve != AobResolve::RipDeref) continue;
            ++rows;
            const std::string row = std::string("ROWS ") + s.id;
            const bool direct = s.resolve != AobResolve::RipDeref;
            Wipe();
            Ptr(g_data + 0x100, heap);
            Plant(s, g_code + 0x40, slot);
            if (direct) {
                // The address itself, and 'less an adjustment' first where a row has one.
                g_accept = { slot };
                check(row + ": the address", Scan({ s }) == slot && g_rep.scanAddr == Addr(g_code + 0x40), Hex(g_rep.finalAddress) + " " + Tried());
                g_accept = { slot, slot + s.adjustment };
                check(row + ": adjusted first", Scan({ s }) == slot + s.adjustment, Hex(g_rep.finalAddress));
            } else {
                g_accept = { slot };
                check(row + ": never the slot itself", Scan({ s }) == 0, Hex(g_rep.finalAddress));
            }
            if (s.resolve != AobResolve::RipDirect && s.target != AobTarget::GWorld) {
                g_accept = { heap };
                check(row + ": what the slot holds", Scan({ s }) == heap, Hex(g_rep.finalAddress));
                g_accept = { heap, heap + s.adjustment };
                check(row + ": what the slot holds, adjusted first", Scan({ s }) == heap + s.adjustment, Hex(g_rep.finalAddress));
            }
            if (s.resolve == AobResolve::RipDirect) {
                g_accept = { heap };
                check(row + ": never what the slot holds", Scan({ s }) == 0, Hex(g_rep.finalAddress));
            }
            if (s.target == AobTarget::GWorld && direct) {
                g_accept = { slot };
                Ptr(g_data + 0x100, 0);
                check(row + ": a null world only where the row says so", (Scan({ s }) == slot) == s.gworldAllowNull, Hex(g_rep.finalAddress));
                Ptr(g_data + 0x100, 0x1234);
                check(row + ": a small number is no world", Scan({ s }) == 0);
            }
        }
    }
    check("ROWS every row was tried", rows > 100, std::to_string(rows));
    g_accept.clear();
}

// ── the order candidates are asked in ───────────────────────────────────────────────────────────────────────────

static const char* const P1 = "48 8D 0D ?? ?? ?? ?? 5A A5 3C C3 11";
static const char* const P2 = "48 8D 0D ?? ?? ?? ?? 5A A5 3C C3 22";
static const char* const P3 = "48 8D 0D ?? ?? ?? ?? 5A A5 3C C3 33";

static void Order() {
    blk("ORDER - by priority, the first match that validates wins");
    Wipe();
    const uintptr_t a = Addr(g_data + 0x100), b = Addr(g_data + 0x200), c = Addr(g_data + 0x300);
    const std::vector<AobSignature> sigs = { Lea("LATE", P1, 60), Lea("EARLY", P2, 10), Lea("NOWHERE", P3, 5) };
    Plant(sigs[0], g_code + 0x40, a);
    Plant(sigs[1], g_code + 0x80, c);
    Plant(sigs[1], g_code + 0xC0, b);
    Plant(sigs[1], g_code + 0x100, c);

    g_accept = { a, b };
    check("ORDER.01 the row with the lower priority number first, past a match that fails", Scan(sigs) == b
          && g_rep.winningId == sigs[1].id && g_rep.winningSig == &sigs[1] && g_rep.scanAddr == Addr(g_code + 0xC0)
          && g_rep.finalAddress == b && !g_rep.hintUsed && !g_rep.cancelled, Hex(g_rep.finalAddress));
    check("ORDER.02 the matches after the winner are not asked", g_asked == std::vector<uintptr_t>({ c, b }), std::to_string(g_asked.size()));
    check("ORDER.03 only what was looked at is reported", Tried() == "EARLY:3!", Tried());

    g_accept = { a };
    check("ORDER.04 a later row when the earlier ones fail", Scan(sigs) == a && Tried() == "EARLY:3 LATE:1!", Tried());

    g_accept = {};
    check("ORDER.05 none: no answer, every row reported", Scan(sigs) == 0 && !g_rep.winningSig && !g_rep.winningId && !g_rep.finalAddress
          && Tried() == "EARLY:3 LATE:1 NOWHERE:0", Tried());

    // Nine rows are two passes over the code. A row of the second pass is reached, and a winner in the first ends it.
    std::vector<AobSignature> many;
    static const std::vector<std::string> ids = { "R0", "R1", "R2", "R3", "R4", "R5", "R6", "R7", "R8" };
    std::vector<std::string> pats;
    for (int i = 0; i < 9; ++i) { char p[64]; snprintf(p, sizeof p, "48 8D 0D ?? ?? ?? ?? 5A A5 3C C3 E%X", i); pats.emplace_back(p); }
    for (int i = 0; i < 9; ++i) many.push_back(Lea(ids[i].c_str(), pats[i].c_str(), i));
    Wipe();
    Plant(many[8], g_code + 0x40, a);
    Plant(many[0], g_code + 0x80, b);
    g_accept = { a };
    check("ORDER.06 a row of the second pass", Scan(many) == a && Said("Batch 2/2 (1 patterns)") == 1 && g_rep.results.size() == 9, Tried());
    g_accept = { a, b };
    check("ORDER.07 a winner in the first pass spares the second", Scan(many) == b && Said("Batch 2/2") == 0 && Tried() == "R0:1!", Tried());

    // A client that went away between the two passes.
    g_accept = { a };
    g_onAsk = [] { Tot::RequestPerCommand(); };
    check("ORDER.08 cancelled between the passes: no answer, and the report says it is unfinished", Scan(many) == 0 && g_rep.cancelled
          && g_rep.results.size() == 8 && Said("CANCELLED after 1/2 batches") == 1, Tried());
    g_onAsk = nullptr;
    check("ORDER.09 cancelled before the first: nothing was tried", Scan(many) == 0 && g_rep.cancelled && g_rep.results.empty() && g_asked.empty());
    Tot::ResetPerCommand();
    check("ORDER.10 the next scan runs", Scan(many) == a && !g_rep.cancelled);
}

static void Hints() {
    blk("HINTS - the pattern that won last time first, and never less than the full scan");
    Wipe();
    const uintptr_t a = Addr(g_data + 0x100), b = Addr(g_data + 0x200), c = Addr(g_data + 0x300);
    const std::vector<AobSignature> sigs = { Lea("FIRST", P1, 10), Lea("SECOND", P2, 20) };
    Plant(sigs[0], g_code + 0x40, a);
    Plant(sigs[1], g_code + 0x80, c);
    Plant(sigs[1], g_code + 0xC0, b);
    g_accept = { a, b };
    check("HINTS.01 the hinted row, though another comes first by priority, past a match that fails", Scan(sigs, false, false, "SECOND") == b
          && g_rep.hintUsed && g_rep.winningId == sigs[1].id && g_rep.winningSig == &sigs[1] && g_rep.scanAddr == Addr(g_code + 0xC0)
          && g_rep.finalAddress == b && Tried() == "SECOND:2!", Tried());
    g_accept = { a };
    check("HINTS.02 a hint that no longer validates: the full scan, and the row is reported once", Scan(sigs, false, false, "SECOND") == a
          && !g_rep.hintUsed && Tried() == "FIRST:1!" && Said("Hint MISS: 'SECOND' (2 matches") == 1, Tried());
    g_accept = {};
    check("HINTS.03 ... and with no other either", Scan(sigs, false, false, "SECOND") == 0 && Tried() == "FIRST:1 SECOND:2", Tried());
    g_accept = { a, b };
    check("HINTS.04 a row this build does not have", Scan(sigs, false, false, "GONE") == a && !g_rep.hintUsed && Said("not found in current pattern set") == 1);
    check("HINTS.05 no hint, or an empty one, says nothing", Scan(sigs, false, false, "") == a && Said("Hint") == 0 && Scan(sigs) == a && Said("Hint") == 0);
    const std::vector<AobSignature> exp = { { "EXPORT", "NoSuchExport", AobTarget::GObjects, AobResolve::SymbolExport }, sigs[0],
                                            { "BODY", "NoSuchExport", AobTarget::GObjects, AobResolve::SymbolCallFollow },
                                            { "CALL", P3, AobTarget::GObjects, AobResolve::CallFollow } };
    for (const char* id : { "EXPORT", "BODY", "CALL" })
        check(std::string("HINTS.06 a row that is no byte pattern is not hinted: ") + id, Scan(exp, false, false, id) == a && !g_rep.hintUsed
              && Said("is non-AOB type") == 1 && Tried() == "EXPORT:0 BODY:0 CALL:0 FIRST:1!", Tried());
}

// More matches than a row that says anything would have: the first 4096 are asked and no more.
static void Cap() {
    blk("CAP - a row that matches everywhere is given up on");
    Wipe();
    const AobSignature s = { "EVERYWHERE", "66 0F 1F", AobTarget::GObjects, AobResolve::RipDirect, 0, 3, 7, 0, 50, 0, false, "T", "" };
    const size_t n = sizeof kCode / 7;   // 4681
    for (size_t i = 0; i < n; ++i) { uint8_t* p = g_code + i * 7; Put(p, { 0x66, 0x0F, 0x1F }); I32(p + 3, static_cast<int32_t>(i)); }
    g_accept = {};
    const uintptr_t none = Scan({ s });
    check("CAP.01 the full scan asks 4096", none == 0 && g_asked.size() == 4096 && Said("validation capped at 4096") == 1, std::to_string(g_asked.size()));
    check("CAP.02 every match is counted", g_rep.results.size() == 1 && g_rep.results[0].hitCount >= static_cast<int>(n));
    check("CAP.03 the hinted try stops there too", Scan({ s }, false, false, "EVERYWHERE") == 0 && g_asked.size() == 2 * 4096
          && Said("hint validation capped at 4096") == 1, std::to_string(g_asked.size()));
}

// ── what a refused object array leaves in the log ───────────────────────────────────────────────────────────────

static void Throttle() {
    blk("THROTTLE - a row with many wrong matches does not fill the log");
    Wipe();
    const AobSignature s = Lea("WRONG", P1);
    for (int i = 0; i < 40; ++i) Plant(s, g_code + i * 0x20, Addr(g_data + 0x100 + i * 8));
    const std::vector<AobSignature> one = { s };
    g_rep = Genau::ScanReport{};
    g_rep.targetName = "GObjects";
    g_log.clear();
    check("THROTTLE.01 none of them is an object array", Genau::ScanForTarget(one.data(), 1, Genau::ValidateGObjects, g_rep, false, true) == 0);
    check("THROTTLE.02 the first ten are described", Said("ValidateGObjects: Failed at") == 10, std::to_string(Said("ValidateGObjects: Failed at")));
    check("THROTTLE.03 and the log says there were more", Said("Validation debug output throttled (40 entries, showed first 10)") == 1);
}

// ── other modules ───────────────────────────────────────────────────────────────────────────────────────────────

static void Modules() {
    blk("MODULES - a match in another module counts only where the engine can be");
    namespace fs = std::filesystem;
    const fs::path dir = fs::temp_directory_path() / ("genau_scan_" + std::to_string(GetCurrentProcessId()));
    std::error_code ec;
    fs::create_directories(dir, ec);
    fs::copy_file(BesideMe(kEngineDll), dir / L"SomeoneElse.dll", fs::copy_options::overwrite_existing, ec);
    {
        Module engine(BesideMe(kEngineDll).wstring()), other((dir / L"SomeoneElse.dll").wstring());
        Wipe();
        const AobSignature s = Lea("MOD", P1);
        const uintptr_t inEngine = Addr(engine.data + 0x100), inOther = Addr(other.data + 0x100), inExe = Addr(g_data + 0x100);
        Plant(s, engine.code + 0x40, inEngine);
        Plant(s, other.code + 0x40, inOther);
        const uintptr_t was = Genau::s_moduleAnchor;

        g_accept = { inEngine, inOther };
        Genau::SetModuleAnchor(0);
        check("MODULES.01 not asked for: other modules are not looked into", Scan({ s }) == 0 && Tried() == "MOD:0", Tried());
        check("MODULES.02 no object array found yet: refused, and why", Scan({ s }, true) == 0 && Tried() == "MOD:2"
              && Said("REFUSED 2 match(es)") == 1 && Said("GObjects never validated this run") == 1, Tried());
        check("MODULES.03 the object array itself may be found there", Scan({ s }, true, true) != 0 && Tried() == "MOD:2!", Tried());
        Genau::SetModuleAnchor(inExe);
        check("MODULES.04 the object array is in the exe: everything is", Scan({ s }, true) == 0 && Said("so this build is monolithic") == 1);
        Genau::SetModuleAnchor(Addr(Heap(0x40)));
        check("MODULES.05 the object array is on the heap: no module is the engine's", Scan({ s }, true) == 0 && Said("GObjects validated on the HEAP") == 1);
        check("MODULES.06 the refusal names the module", Said("genau_module_fixture.dll") + Said("SomeoneElse.dll") > 0);
        Genau::SetModuleAnchor(Addr(engine.data));
        check("MODULES.07 the object array's own module first", Scan({ s }, true) == inEngine && g_rep.scanAddr == Addr(engine.code + 0x40)
              && g_asked.size() == 1 && g_rep.winningSig != nullptr && g_rep.finalAddress == inEngine, Hex(g_rep.finalAddress));
        Genau::SetModuleAnchor(Addr(other.data));
        check("MODULES.08 ... whichever that is", Scan({ s }, true) == inOther && g_asked.size() == 1, Hex(g_rep.finalAddress));
        g_accept = { inEngine };
        check("MODULES.09 and then the others", Scan({ s }, true) == inEngine && g_asked.size() == 2);
        g_accept = {};
        check("MODULES.10 a match that does not validate is not refused, only wrong", Scan({ s }, true) == 0 && Said("REFUSED") == 0
              && Said("2 match(es) (multi-module), none validated") == 1);

        // An instruction in another module that refers to the exe is the exe's.
        Wipe();
        g_accept = { inExe };
        Genau::SetModuleAnchor(inExe);
        const int64_t reach = static_cast<int64_t>(inExe) - static_cast<int64_t>(Addr(engine.code));
        if (reach == static_cast<int32_t>(reach)) {
            Plant(s, engine.code + 0x40, inExe);
            check("MODULES.11 what counts is where the address is, not the instruction", Scan({ s }, true) == inExe, Hex(g_rep.finalAddress));
            Plant(s, engine.code + 0x40, inEngine);
        }

        // One match in the exe is enough to look nowhere else.
        Plant(s, g_code + 0x40, inExe);
        g_accept = { inEngine };
        Genau::SetModuleAnchor(Addr(engine.data));
        check("MODULES.12 a pattern the exe has is not looked for elsewhere", Scan({ s }, true) == 0 && Tried() == "MOD:1", Tried());

        // The walk over every module is the slow half, and is given up when the client is gone.
        Wipe();
        g_accept = { inExe };
        const std::vector<AobSignature> two = { Lea("HERE", P2, 10), s };
        Plant(two[0], g_code + 0x40, inEngine == 0 ? 0 : Addr(g_data + 0x200));
        g_onAsk = [] { Tot::RequestPerCommand(); };
        check("MODULES.13 cancelled before the other modules", Scan(two, true) == 0 && g_rep.cancelled && Said("multi-module fallback CANCELLED") == 1
              && Tried() == "HERE:1", Tried());
        g_onAsk = nullptr;
        Tot::ResetPerCommand();
        Genau::SetModuleAnchor(was);
    }
    fs::remove_all(dir, ec);
}

// ── exported names ──────────────────────────────────────────────────────────────────────────────────────────────

extern "C" __declspec(dllexport) uint64_t g_genauTestExport[4] = { 1 };

static void Exports() {
    blk("EXPORTS - a name the engine exports, in the exe or in a module of it");
    Wipe();
    const auto sym = [](const char* id, const char* name, AobResolve r) { return AobSignature{ id, name, AobTarget::GObjects, r, 0, 0, 0, 0, 90 }; };
    const uintptr_t mine = Addr(g_genauTestExport);
    const uintptr_t heap = Addr(Heap(0x40));
    check("EXPORTS.01 the exe's own", Genau::TrySymbolExport("g_genauTestExport") == mine && Genau::TrySymbolExport("g_noSuchExport") == 0);

    const AobSignature before = Lea("AOB", P1, 1);
    Plant(before, g_code + 0x40, Addr(g_data + 0x100));
    const std::vector<AobSignature> sigs = { before, sym("EXP", "g_genauTestExport", AobResolve::SymbolExport) };
    g_accept = { mine, Addr(g_data + 0x100) };
    check("EXPORTS.02 asked before any pattern, whatever its priority", Scan(sigs) == mine && Tried() == "EXP:1!" && g_rep.winningSig == &sigs[1]
          && g_rep.winningId == sigs[1].id && g_rep.finalAddress == mine && g_rep.scanAddr == 0, Tried());
    Ptr(g_genauTestExport, heap);
    g_accept = { heap };
    check("EXPORTS.03 or what it holds", Scan({ sigs[1] }) == heap);
    g_accept = { Addr(g_data + 0x100) };
    check("EXPORTS.04 neither: the patterns", Scan(sigs) == Addr(g_data + 0x100) && Tried() == "EXP:0 AOB:1!", Tried());
    Ptr(g_genauTestExport, 0);
    g_accept = { 0 };
    check("EXPORTS.05 nothing in it is no answer", Scan({ sigs[1] }) == 0);

    // The names in the tables, as a compiler writes them for the engine's own declarations.
    {
        Module engine(BesideMe(kEngineDll).wstring());
        for (const AobSignature* row : { &Sig::GOBJECTS_PATTERNS[0], &Sig::GWORLD_PATTERNS[0], &Sig::GENGINE_PATTERNS[0] }) {
            const uintptr_t at = Addr(reinterpret_cast<void*>(::GetProcAddress(engine.h, row->pattern)));
            check(std::string("EXPORTS.06 ") + row->id + " is a name the engine exports, found in a module", row->resolve == AobResolve::SymbolExport
                  && at != 0 && Genau::TrySymbolExport(row->pattern) == at, row->pattern);
        }
        int bodies = 0;
        for (const AobSignature& row : Sig::GNAMES_PATTERNS) {
            if (row.resolve != AobResolve::SymbolCallFollow) continue;
            ++bodies;
            g_accept = { Addr(engine.data) };
            const uintptr_t got = Scan({ row });
            check(std::string("EXPORTS.07 ") + row.id + " is a function whose body leads to the name pool", got == Addr(engine.data)
                  && g_rep.winningId == row.id && g_rep.winningSig != nullptr && g_rep.finalAddress == got && g_rep.results.size() == 1
                  && g_rep.results[0].hitCount == 1 && g_rep.results[0].validated && g_rep.results[0].selected == got, Hex(got));
        }
        check("EXPORTS.08 three of them", bodies == 3, std::to_string(bodies));
        g_accept = {};
        check("EXPORTS.09 a body that leads nowhere is no answer", Scan({ sym("F", Sig::EXPORT_FNAME_TOSTRING, AobResolve::SymbolCallFollow) }) == 0
              && Tried() == "F:0", Tried());
    }
    check("EXPORTS.10 the module gone, so is the name", Genau::TrySymbolExport(Sig::EXPORT_GWORLD) == 0
          && Scan({ sym("F", Sig::EXPORT_FNAME_TOSTRING, AobResolve::SymbolCallFollow) }) == 0);
}

// ── what is said and published about a scan ─────────────────────────────────────────────────────────────────────

static void Reports() {
    blk("REPORTS - what a scan leaves for the log and for Cheat Engine");
    Genau::ScanReport r;
    r.targetName = "GThing";
    r.results = { { "WON", 3, 0x1234, true }, { "MATCHED", 2, 0, false }, { "MISSED", 0, 0, false } };
    r.finalAddress = 0x1234;
    r.winningId = "WON";
    int tried = -1, hit = -1;
    Genau::ExtractScanStats(r, tried, hit);
    check("REPORTS.01 rows tried, rows that matched", tried == 3 && hit == 2);
    g_log.clear();
    Genau::LogScanReport(r);
    check("REPORTS.02 the winner", Said("INFO === GThing: 3 patterns tried, 2 with hits, winner: WON -> 0x1234 ===") == 1
          && Said("INFO   [GThing] WON              hits=3    -> 0x1234  [WINNER]") == 1);
    check("REPORTS.03 the others", Said("INFO   [GThing] MATCHED          hits=2     (not validated)") == 1
          && Said("DEBUG   [GThing] MISSED           hits=0") == 1 && g_log.size() == 4);
    r.hintUsed = true;
    r.winningId = nullptr;
    g_log.clear();
    Genau::LogScanReport(r);
    check("REPORTS.04 from the hint", Said("winner: ? -> 0x1234 (hint) ===") == 1);
    r.finalAddress = 0;
    g_log.clear();
    Genau::LogScanReport(r);
    check("REPORTS.05 no winner is a warning", Said("WARN === GThing: 3 patterns tried, 2 with hits, NONE validated ===") == 1);

    // A Cheat Engine script decodes the instruction again: what it would get must be what was found.
    Wipe();
    AobSignature s = Lea("REPLAY", P1);
    const uintptr_t slot = Addr(g_data + 0x100);
    Plant(s, g_code + 0x40, slot);
    Genau::ScanReport w;
    w.winningSig = &s;
    w.winningId = s.id;
    w.scanAddr = Addr(g_code + 0x40);
    w.finalAddress = slot;
    check("REPLAY.01 the same address", Genau::CeReplayMatchesResolved(w) && Genau::SignatureAdjustment(w) == 0);
    w.finalAddress = slot + 8;
    check("REPLAY.02 another one", !Genau::CeReplayMatchesResolved(w));
    w.finalAddress = 0;
    check("REPLAY.03 nothing found", !Genau::CeReplayMatchesResolved(w));
    w.finalAddress = slot;
    w.scanAddr = 0;
    check("REPLAY.04 no instruction", !Genau::CeReplayMatchesResolved(w));
    w.scanAddr = Addr(g_code + 0x40);
    s.resolve = AobResolve::RipDeref;
    s.adjustment = -0x10;
    check("REPLAY.05 a row whose slot is read once more", !Genau::CeReplayMatchesResolved(w) && Genau::SignatureAdjustment(w) == 0);
    s.resolve = AobResolve::RipBoth;
    check("REPLAY.06 the adjustment a script must add", Genau::CeReplayMatchesResolved(w) && Genau::SignatureAdjustment(w) == -0x10);
    s.resolve = AobResolve::RipDirect;
    check("REPLAY.07 ... for either form", Genau::SignatureAdjustment(w) == -0x10);
    w.finalAddress = 0;
    check("REPLAY.08 none for a scan that found nothing", Genau::SignatureAdjustment(w) == 0);
    w.winningSig = nullptr;
    w.finalAddress = slot;
    check("REPLAY.09 nor for one with no row", Genau::SignatureAdjustment(w) == 0 && !Genau::CeReplayMatchesResolved(w));
    check("REPLAY.10 the method is the row's kind", !strcmp(Genau::ScanMethodFor(w), "aob"));
    s.resolve = AobResolve::SymbolExport;
    w.winningSig = &s;
    check("REPLAY.11 ... a symbol", !strcmp(Genau::ScanMethodFor(w), "symbol"));

    // The engine pointer's.
    Genau::EnginePointers out;
    s = Lea("GENG_T", P1, 50, AobTarget::GEngine);
    Genau::s_gengineMethod = "aob";
    Genau::s_gengineReport = w;
    Genau::s_gengineReport.winningId = s.id;
    g_log.clear();
    Genau::PublishGEngineMetadata(out);
    check("PUBLISH.01 a row Cheat Engine can replay", out.gengineAob == s.pattern && out.gengineAobPos == 3 && out.gengineAobLen == 7
          && out.genginePatternId == s.id && out.gengineScanAddr == Addr(g_code + 0x40) && !out.gengineExport && !strcmp(out.gengineMethod, "aob")
          && Said("withholding") == 0);
    Genau::s_gengineReport.finalAddress = slot + 8;
    Genau::PublishGEngineMetadata(out);
    check("PUBLISH.02 one that would give another address is kept back, and said so", !out.gengineAob && !out.gengineAobPos && !out.gengineAobLen
          && Said("[GEngine] GENG_T resolved") == 1 && Said("withholding the triple") == 1);
    s.resolve = AobResolve::SymbolExport;
    g_log.clear();
    Genau::PublishGEngineMetadata(out);
    check("PUBLISH.03 an exported name instead", out.gengineExport == s.pattern && !out.gengineAob && Said("withholding") == 0);
    Genau::s_gengineReport = Genau::ScanReport{};
    Genau::s_gengineMethod = "not_found";
    Genau::PublishGEngineMetadata(out);
    check("PUBLISH.04 nothing found clears it", !out.gengineExport && !out.gengineAob && !out.genginePatternId && !out.gengineScanAddr
          && !strcmp(out.gengineMethod, "not_found") && Said("withholding") == 0);
}

static void Host() {
    blk("HOST - which build of the game this is, and what runs it");
    char hash[17] = { 'x' }, small[16] = { 'x' };
    check("HOST.01 sixteen digits", Genau::ComputePEHash(hash, sizeof hash) && strlen(hash) == 16);
    const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(Addr(GetModuleHandleW(nullptr))
                     + reinterpret_cast<const IMAGE_DOS_HEADER*>(GetModuleHandleW(nullptr))->e_lfanew);
    char want[17];
    snprintf(want, sizeof want, "%08X%08X", static_cast<unsigned>(nt->FileHeader.TimeDateStamp), static_cast<unsigned>(nt->OptionalHeader.SizeOfImage));
    check("HOST.02 the time stamp, then the image's size", !strcmp(hash, want), hash);
    check("HOST.03 no room, no hash", !Genau::ComputePEHash(small, sizeof small) && small[0] == 'x' && !Genau::ComputePEHash(nullptr, 17));

    std::string host = "left over";
    check("HOST.04 Windows", Genau::WineVersion(host).empty() && host.empty());
    g_wineExports = true;
    g_wineVersion = "9.0";
    host = "left over";
    check("HOST.05 Wine, which does not name its host", Genau::WineVersion(host) == "9.0" && host.empty(), host);
    g_wineHostExport = true;
    g_wineSys = "Linux";
    g_wineRel = "6.8";
    check("HOST.06 Wine on Linux", Genau::WineVersion(host) == "9.0" && host == "Linux 6.8", host);
    g_wineRel = nullptr;
    check("HOST.07 with no release", Genau::WineVersion(host) == "9.0" && host == "Linux", host);
    g_wineSys = nullptr;
    g_wineVersion = nullptr;
    check("HOST.08 that names nothing is still Wine", Genau::WineVersion(host) == "?" && host.empty(), host);
    g_wineExports = g_wineHostExport = false;

    const Macht::LinkerVerdict was = Genau::s_mainLinker;
    for (const auto& [kind, lld] : std::initializer_list<std::pair<Macht::LinkerKind, bool>>{
             { Macht::LinkerKind::Lld, true }, { Macht::LinkerKind::LldNoDebug, true }, { was.kind, false } }) {
        Genau::s_mainLinker.kind = kind;
        check("HOST.09 a clang build is said to be one", (strstr(Genau::LinkerNote(), "lld / clang build") != nullptr) == lld);
    }
    Genau::s_mainLinker = was;
}

int main(int argc, char** argv) {
    printf("genau_scan_test\n\n");
#ifdef __SANITIZE_ADDRESS__
    // [CPP-HARDENING-2026-11-14] The AddressSanitizer build only: the banner and negative control
    // build_dll.py --asan --run needs (a deliberate heap overflow that must be reported).
    printf("asan: on\n");
    {
        size_t negLen = 0;
        if (getenv_s(&negLen, nullptr, 0, "UE5_ASAN_NEGATIVE_CONTROL") == 0 && negLen > 0) {
            char* volatile p = new char[16];
            p[16] = 1;   // heap-buffer-overflow: ASan ends the process here
            delete[] p;
        }
    }
#endif
    if (!Writable(g_code, sizeof kCode)) { printf("fixture: the code cannot be written\n"); return 2; }
    Wipe();
    struct Block { const char* name; void (*run)(); };
    static const Block kBlocks[] = {
        { "rows", Rows }, { "order", Order }, { "hints", Hints }, { "cap", Cap }, { "throttle", Throttle }, { "modules", Modules },
        { "exports", Exports }, { "reports", Reports }, { "host", Host },
    };
    const std::string want = argc > 1 ? argv[1] : "";
    for (const Block& b : kBlocks)
        if (want.empty() || want == b.name) b.run();
    printf("\n%d checks, %d failure(s)\n", g_pass + g_fail, g_fail);
    return g_fail == 0 ? 0 : 1;
}
