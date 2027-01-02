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

#include "Aura.h"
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
static bool g_experimental = false, g_experimentalKnown = false;   // what the switch says; what the DLL last read of it
struct Saved { std::string hash, game; Genau::EnginePointers ptrs; };
static std::vector<Saved> g_saved;
namespace Flamme {
ScanHints LoadHints(const char*) { return g_hints; }
bool IsExperimentalEnabled() { return g_experimentalKnown; }
void ForgetExperimentalSwitch() { g_experimentalKnown = g_experimental; }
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
// By reference: what a call in the condition leaves there is read after the call, whichever argument is worked out first.
static void check(const std::string& label, bool cond, const char* const& got) { check(label, cond, std::string(got)); }
static void blk(const char* name) { printf("- %s\n", name); }
static int Said(const std::string& part) {
    return static_cast<int>(std::count_if(g_log.begin(), g_log.end(), [&](const std::string& l) { return l.find(part) != std::string::npos; }));
}
static std::string Hex(uintptr_t v) { char b[32]; snprintf(b, sizeof b, "0x%llX", static_cast<unsigned long long>(v)); return b; }
static uintptr_t Addr(const void* p) { return reinterpret_cast<uintptr_t>(p); }

// ── the game's image: code, data and heap ───────────────────────────────────────────────────────────────────────

#pragma section(".fxcode", read, execute)
// Outside ASan: a scan reads the whole section, and the bytes ASan would forbid after the array are in it.
__declspec(no_sanitize_address) __declspec(allocate(".fxcode")) static uint8_t kCode[0x8000] = { 0xCC };
static uint8_t* const g_code = kCode;
#pragma section(".fxdata", read, write)
__declspec(allocate(".fxdata")) alignas(16) static uint8_t g_data[0x1000] = { 1 };

static bool Writable(void* at, size_t size) {
    DWORD old = 0;
    return VirtualProtect(at, size, PAGE_EXECUTE_READWRITE, &old) != 0;
}
// A scan looks through the whole image, and this program's own containers, with what the CRT's heap left in a block, can
// pass for an array now and then. So the image's headers give its own code and data no size, and only the game's are seen.
static bool HideThisProgram() {
    auto* base = reinterpret_cast<uint8_t*>(GetModuleHandleW(nullptr));
    auto* nt = reinterpret_cast<IMAGE_NT_HEADERS64*>(base + reinterpret_cast<IMAGE_DOS_HEADER*>(base)->e_lfanew);
    IMAGE_SECTION_HEADER* const s = IMAGE_FIRST_SECTION(nt);
    const size_t n = nt->FileHeader.NumberOfSections;
    DWORD old = 0;
    if (!VirtualProtect(s, n * sizeof *s, PAGE_READWRITE, &old)) return false;
    int game = 0;
    for (size_t i = 0; i < n; ++i) {
        if (!memcmp(s[i].Name, ".fxcode", 8) || !memcmp(s[i].Name, ".fxdata", 8)) ++game;
        else if (s[i].Characteristics & (IMAGE_SCN_CNT_CODE | IMAGE_SCN_MEM_EXECUTE | IMAGE_SCN_MEM_WRITE)) s[i].Misc.VirtualSize = 0;
    }
    return VirtualProtect(s, n * sizeof *s, old, &old) && game == 2;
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

// A list of objects as a game never leaves one: this program's own freed memory is searched too, and a list of named
// objects in it looks like an object array.
template <typename T> struct InHeap {
    using value_type = T;
    InHeap() = default;
    template <typename U> InHeap(const InHeap<U>&) {}
    T* allocate(size_t n) { return reinterpret_cast<T*>(Heap(n * sizeof(T) + 16)); }
    void deallocate(T* p, size_t n) { std::memset(static_cast<void*>(p), 0, n * sizeof(T)); }
    template <typename U> bool operator==(const InHeap<U>&) const { return true; }
    template <typename U> bool operator!=(const InHeap<U>&) const { return false; }
};
using ObjList = std::vector<uint8_t*, InHeap<uint8_t*>>;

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

// Where a pattern is looked for at all.
static void Sections() {
    blk("SECTIONS - in what can be executed, in every module the walk looks into");
    Wipe();
    const char* const text = "D3 5A 91 0C 77 E2 48 1F B6 05 9D 33";
    const std::vector<uint8_t> b = BytesOf(text);
    memcpy(g_data + 0x40, b.data(), b.size());
    check("SECTIONS.01 not in data", Macht::AOBScanAll(text, 0).empty() && Macht::AOBScanOtherModules({ text })[0].empty());
    memcpy(g_code + 0x40, b.data(), b.size());
    memcpy(g_code + sizeof kCode - b.size(), b.data(), b.size());
    const std::vector<uintptr_t> want = { Addr(g_code + 0x40), Addr(g_code + sizeof kCode - b.size()) };
    check("SECTIONS.02 in code, to its very end", Macht::AOBScanAll(text, 0) == want);
    check("SECTIONS.03 the walk over the other modules leaves the exe out: its caller has just looked there",
          Macht::AOBScanOtherModules({ text }) == std::vector<std::vector<uintptr_t>>(1) && Macht::AOBScanOtherModules({}).empty());
    Wipe();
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

        // [PASS2-ONE-WALK-2026-12-23] Several patterns the exe has not: one walk finds all of them, each keeps its own
        // matches and its own turn.
        Wipe();
        Plant(s, engine.code + 0x40, 0);   // out of the way: P1 is the pattern of the exe here
        Plant(s, other.code + 0x40, 0);
        const std::vector<AobSignature> three = { Lea("IN-EXE", P1, 5), Lea("IN-OTHER", P2, 10), Lea("IN-ENGINE", P3, 20) };
        Plant(three[0], g_code + 0x40, Addr(g_data + 0x200));
        Plant(three[1], other.code + 0x80, inOther);
        Plant(three[2], engine.code + 0x80, inEngine);
        g_accept = { inEngine, inOther };
        Genau::SetModuleAnchor(Addr(engine.data));
        check("MODULES.14 the row with the lower priority number first, in whichever module", Scan(three, true) == inOther
              && Tried() == "IN-EXE:1 IN-OTHER:1!", Tried());
        g_accept = { inEngine };
        check("MODULES.15 the next one's matches are its own", Scan(three, true) == inEngine && Tried() == "IN-EXE:1 IN-OTHER:1 IN-ENGINE:1!"
              && g_rep.scanAddr == Addr(engine.code + 0x80), Tried());
        check("MODULES.16 the other modules were read once, and the exe not again", Said("AOBScanOtherModules: 1 matches in") == 2
              && Said("AOBScanBatch: completed") == 1 && Said("AOBScanAll: ") == 0, std::to_string(Said("AOBScanOtherModules: 1 matches in")));

        // The walk over the other modules is given up when the client is gone.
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

// ── the engine's names ──────────────────────────────────────────────────────────────────────────────────────────

// An FNamePool: its table of blocks somewhere in it, and one block of names packed one after another.
enum class Bits { LengthFromSix, LengthFromOne };
struct NamePool {
    uint8_t* at;
    uint8_t* block = Heap(0x20000);
    int before;   // bytes of an entry before its header: 0, or 4 where a hash comes first
    Bits bits;
    size_t used = 0;
    std::map<std::string, uint32_t> index;
    NamePool(uint8_t* where, int table = 0x10, int hash = 0, Bits b = Bits::LengthFromSix) : at(where), before(hash), bits(b) {
        Ptr(at + table, Addr(block));
        for (const char* n : { "None", "ByteProperty", "IntProperty", "Object", "Class", "Package" }) Name(n);
    }
    uint32_t Name(const std::string& n) {
        const auto it = index.find(n);
        if (it != index.end()) return it->second;
        const uint32_t i = static_cast<uint32_t>(used / 2);
        const uint16_t header = static_cast<uint16_t>(bits == Bits::LengthFromSix ? n.size() << 6 : n.size() << 1);
        memcpy(block + used + before, &header, 2);
        memcpy(block + used + before + 2, n.data(), n.size());
        used = (used + before + 2 + n.size() + 1) & ~size_t{ 1 };
        index.emplace(n, i);
        return i;
    }
};

// Before FNamePool: a table of chunks of pointers to entries, each entry's text at `textAt`.
static uint8_t* NameArray(uint8_t* where, int textAt, std::initializer_list<const char*> names) {
    uint8_t* chunk = Heap(0x100);
    int i = 0;
    for (const char* n : names) {
        uint8_t* e = Heap(0x40);
        memcpy(e + textAt, n, strlen(n) + 1);
        Ptr(chunk + 8 * i++, Addr(e));
    }
    Ptr(where, Addr(chunk));
    return chunk;
}

static void ResetNames() {
    Genau::g_isUE4NameArray = false;
    Genau::g_ue4NameStringOffset = 0x10;
    Genau::g_fnameEntryHeaderOffset = Genau::g_nameChunksOffset = Genau::g_namePayloadGap = 0;
    Genau::g_nameKeyTableCtx = 0;
    Genau::g_validationDbgCount = Genau::g_gnamesDumpCount = 0;
    g_log.clear();
}

static void Names() {
    blk("NAMES - which address is a name pool, and in what shape");
    for (int table : Serie::kBlockTableOffsets)
        for (int hash : { 0, 4 })
            for (Bits bits : { Bits::LengthFromSix, Bits::LengthFromOne }) {
                uint8_t* p = Heap(0x100);
                NamePool pool(p, table, hash, bits);
                ResetNames();
                Genau::g_fnameEntryHeaderOffset = 99;
                const std::string what = "table at " + Hex(table) + ", hash " + std::to_string(hash) + ", bits " + std::to_string(static_cast<int>(bits));
                check("NAMES.01 " + what, Genau::ValidateGNamesAny(Addr(p)) && Genau::g_fnameEntryHeaderOffset == hash && !Genau::g_isUE4NameArray,
                      std::to_string(Genau::g_fnameEntryHeaderOffset));
            }
    const auto refused = [](const char* label, const std::function<void(uint8_t*, NamePool&)>& spoil) {
        uint8_t* p = Heap(0x100);
        NamePool pool(p);
        spoil(p, pool);
        ResetNames();
        check(std::string("NAMES.02 refused: ") + label, !Genau::ValidateGNamesAny(Addr(p)) && !Genau::g_isUE4NameArray);
    };
    refused("no block", [](uint8_t* p, NamePool&) { Ptr(p + 0x10, 0); });
    refused("a block nobody can read", [](uint8_t* p, NamePool&) { Ptr(p + 0x10, 0x10000); });
    refused("a first name of another length", [](uint8_t*, NamePool& n) { n.block[0] = 0x40; });
    refused("a first name that is not None", [](uint8_t*, NamePool& n) { n.block[2] = 'n'; });
    check("NAMES.03 nothing at nothing", !Genau::ValidateGNamesAny(0) && !Genau::ValidateGNames(0));

    // A refused pool is described: its bytes, and what each place was read as. Ten lines and eight dumps, no more.
    uint8_t* bad = Heap(0x100);
    NamePool wrong(bad);
    wrong.block[2] = 'n';
    ResetNames();
    check("NAMES.04 what was read is in the log", !Genau::ValidateGNames(Addr(bad)) && Said("lenA=4 ") == 1 && Said("raw=[00 01 6E 6F 6E 65 00 03 ] '..none..'") == 1
          && Said("ValidateGNames: block@") == 1 && Said("ValidateGNames: dump@") == 1 && Said("Validation failed at") == 1);
    for (int i = 0; i < 20; ++i) (void)Genau::ValidateGNames(Addr(bad));
    check("NAMES.05 within bounds", Said("header=0x") == 10 && Said("block@") + Said("dump@") == 8 && Said("Validation failed at") < 8,
          std::to_string(Said("header=0x")) + " " + std::to_string(Said("block@") + Said("dump@")) + " " + std::to_string(Said("Validation failed at")));

    // The older array of entries.
    for (int textAt : { 0x10, 0x06, 0x0C, 0x08 }) {
        uint8_t* p = Heap(0x40);
        NameArray(p, textAt, { "None", "ByteProperty", "IntProperty" });
        ResetNames();
        check("NAMES.06 an array, its text at " + Hex(textAt), Genau::ValidateGNamesAny(Addr(p)) && Genau::g_isUE4NameArray && Genau::g_ue4NameStringOffset == textAt,
              std::to_string(Genau::g_ue4NameStringOffset));
    }
    const auto arr = [](std::initializer_list<const char*> names, const std::function<void(uint8_t*, uint8_t*)>& spoil = nullptr) {
        uint8_t* p = Heap(0x40);
        uint8_t* chunk = NameArray(p, 0x10, names);
        if (spoil) spoil(p, chunk);
        ResetNames();
        return Genau::ValidateGNamesAny(Addr(p));
    };
    check("NAMES.07 two entries are enough", arr({ "None", "ByteProperty" }));
    check("NAMES.08 one is not", !arr({ "None" }));
    check("NAMES.09 a first that is not None", !arr({ "none", "ByteProperty", "IntProperty" }));
    check("NAMES.10 a second that is not text", !arr({ "None", "Byt\x01", "IntProperty" }) && !arr({ "None", "Byt\x7F", "IntProperty" }) && !arr({ "None", "\xE9t\xE9" }));
    check("NAMES.11 a third that is not text", !arr({ "None", "ByteProperty", "\x02" }) && !arr({ "None", "ByteProperty", "Int\x7F" }));
    check("NAMES.12 a second or third that is short", arr({ "None", "A", "B" }));
    check("NAMES.13 no chunk, or a small number for one", !arr({ "None", "A", "B" }, [](uint8_t* p, uint8_t*) { Ptr(p, 0); }) && !arr({ "None", "A", "B" }, [](uint8_t* p, uint8_t*) { Ptr(p, 0x1000); }));
    check("NAMES.14 no entry, or a small number for one", !arr({ "None", "A", "B" }, [](uint8_t*, uint8_t* c) { Ptr(c, 0); }) && !arr({ "None", "A", "B" }, [](uint8_t*, uint8_t* c) { Ptr(c, 0x1000); }));
    check("NAMES.15 a second entry nobody can read", !arr({ "None", "A", "B" }, [](uint8_t*, uint8_t* c) { Ptr(c + 8, 0x20000); }));
    check("NAMES.16 a third nobody can read says nothing", arr({ "None", "A", "B" }, [](uint8_t*, uint8_t* c) { Ptr(c + 16, 0x20000); }));

    // What makes a block of bytes a block of names: two of the engine's own words.
    uint8_t* text = Heap(0x1000);
    const auto words = [&](const char* a, size_t at, const char* b = nullptr) {
        std::memset(text, 0, 0x1000);
        memcpy(text + at, a, strlen(a));
        if (b) memcpy(text + 0x200, b, strlen(b));
        return Genau::CorroborateFNameChunk(Addr(text));
    };
    check("NAMES.17 two different words", words("Property", 0x100, "Class") && words("Function", 2048 - 8, "Struct"));
    check("NAMES.18 one is not enough, nor the same one twice, nor one past the first 2048 bytes", !words("Property", 0x100) && !words("Object", 0x100, "Object")
          && !words("Function", 2048 - 7, "Struct"));
    const auto none = [&](size_t at, const char* w = "None") { std::memset(text, 0, 16); memcpy(text + at, w, 4); return Genau::LooksLikeNoneEntry(Addr(text)); };
    check("NAMES.19 None after a header of 2, 4 or 6 bytes", none(2) && none(4) && none(6) && !none(0) && !none(3) && !none(5) && !none(8));
    for (const char* w : { "xone", "Nxne", "Noxe", "Nonx" }) check(std::string("NAMES.20 but not ") + w, !none(2, w) && !none(4, w) && !none(6, w));
    check("NAMES.21 nor where nothing can be read", !Genau::LooksLikeNoneEntry(0x10000));
}

// Outside ASan: it is asked of bytes between this program's own constants.
__declspec(no_sanitize_address) __declspec(noinline) static bool Same(const volatile uint8_t* p, const char* text) {
    size_t i = 0;
    while (p[i] == static_cast<uint8_t>(text[i])) if (!text[i++]) return true;
    return false;
}
// Where the first copy of `text` is in this image's read-only data: the one a search from the start finds.
static uintptr_t Literal(const char* text) {
    const auto* base = reinterpret_cast<const uint8_t*>(GetModuleHandleW(nullptr));
    const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(base + reinterpret_cast<const IMAGE_DOS_HEADER*>(base)->e_lfanew);
    const IMAGE_SECTION_HEADER* s = IMAGE_FIRST_SECTION(nt);
    for (WORD i = 0; i < nt->FileHeader.NumberOfSections; ++i, ++s) {
        if (s->Characteristics & (IMAGE_SCN_MEM_WRITE | IMAGE_SCN_MEM_EXECUTE)) continue;
        const uint8_t* p = base + s->VirtualAddress;
        for (size_t o = 0; o + strlen(text) < s->Misc.VirtualSize; ++o)
            if (Same(p + o, text)) return Addr(p + o);
    }
    return 0;
}
static void LeaTo(size_t at, uintptr_t target, uint8_t reg = 0x0D) {
    Put(g_code + at, { 0x48, 0x8D, reg });
    I32(g_code + at + 3, static_cast<int32_t>(static_cast<int64_t>(target) - static_cast<int64_t>(Addr(g_code + at + 7))));
}
static const AobSignature& Row(const AobSignature* rows, size_t n, AobResolve kind) {
    for (size_t i = 0; i < n; ++i)
        if (rows[i].resolve == kind && !rows[i].adjustment) return rows[i];
    printf("fixture: no such row\n");
    exit(2);
}
#define ROW(table, kind) Row(Sig::table, std::size(Sig::table), AobResolve::kind)

// In a table: a word named in this program's own code, beside an address of the pool, would be the one the scan finds.
static const char* const kNearNames[] = {
    "ForwardShadingQuality_", "bInitializedSerializeFromMismatchedTag",
#ifndef __SANITIZE_ADDRESS__   // built with ASan, the code before the planted one names it as often as the scan looks
    "NameProperty",
#endif
};
static void FindNames() {
    blk("FINDNAMES - by pattern, by a word the engine names, by a pointer to the first name");
    Wipe();
    uint8_t* const at = g_data + 0x400;
    NamePool pool(at);
    const AobSignature& row = ROW(GNAMES_PATTERNS, RipBoth);

    // Found by the pointer to it: nothing in the code refers to it.
    g_log.clear();
    check("FINDNAMES.01 the pointer alone", Genau::FindGNames(nullptr) == Addr(at) && !strcmp(Genau::s_gnamesMethod, "pointer_scan")
          && Said("Valid pool at " + Hex(Addr(at)) + " (Blocks[0]@+0x10)") == 1, Genau::s_gnamesMethod);

    // Code that names one of the engine's words has the pool's address beside it.
    for (const char* word : kNearNames) {
        std::memset(g_code, 0xCC, sizeof kCode);
        const uintptr_t literal = Literal(word);
        LeaTo(0x200, literal, 0x15);
        LeaTo(0x1C0, Addr(at));
        check(std::string("FINDNAMES.02 before ") + word, literal && Genau::FindGNames(nullptr) == Addr(at) && !strcmp(Genau::s_gnamesMethod, "string_ref"), Genau::s_gnamesMethod);
        LeaTo(0x1C0, Addr(g_data + 0x20));
        LeaTo(0x240, Addr(at), 0x05);
        check(std::string("FINDNAMES.03 after it, past one that is no pool: ") + word, Genau::FindGNames(nullptr) == Addr(at) && !strcmp(Genau::s_gnamesMethod, "string_ref"), Genau::s_gnamesMethod);
        std::memset(g_code + 0x240, 0xCC, 8);
        LeaTo(0x280, Addr(at));
        check(std::string("FINDNAMES.04 not one far away: ") + word, Genau::FindGNames(nullptr) == Addr(at) && !strcmp(Genau::s_gnamesMethod, "pointer_scan"), Genau::s_gnamesMethod);
        // What names the word hands it to FName's constructor, and the pool's address is in there, or in what that calls.
        // [GNAMES-STRINGREF-FINDS-NOTHING]
        const auto calls = [&](size_t from, size_t to) { g_code[from] = 0xE8; I32(g_code + from + 1, static_cast<int32_t>(to) - static_cast<int32_t>(from + 5)); };
        const auto says = [&](const char* what, const char* how) {
            check(std::string(what) + ": " + word, Genau::FindGNames(nullptr) == Addr(at) && !strcmp(Genau::s_gnamesMethod, how), Genau::s_gnamesMethod);
        };
        std::memset(g_code + 0x280, 0xCC, 8);
        calls(0x210, 0x1000);
        LeaTo(0x1050, Addr(at));
        says("FINDNAMES.15 in the function it calls", "string_ref");
        std::memset(g_code + 0x1050, 0xCC, 8);
        calls(0x1020, 0x2000);
        LeaTo(0x2080, Addr(at));
        says("FINDNAMES.16 in what that calls", "string_ref");
        std::memset(g_code + 0x2080, 0xCC, 8);
        calls(0x2020, 0x3000);
        LeaTo(0x3020, Addr(at));
        says("FINDNAMES.17 not a call deeper", "pointer_scan");
        LeaTo(0x1050, Addr(at));
        std::memset(g_code + 0x210, 0xCC, 5);
        calls(0x260, 0x1000);
        says("FINDNAMES.18 nor by a call far after the word", "pointer_scan");
        calls(0x1F0, 0x1000);
        std::memset(g_code + 0x260, 0xCC, 5);
        says("FINDNAMES.19 nor by one before it", "pointer_scan");
    }

    std::memset(g_code, 0xCC, sizeof kCode);
    Plant(row, g_code + 0x40, Addr(at));
    check("FINDNAMES.05 a pattern before either", Genau::FindGNames(nullptr) == Addr(at) && !strcmp(Genau::s_gnamesMethod, "aob")
          && Genau::s_gnamesReport.winningSig == &row, Genau::s_gnamesMethod);
    check("FINDNAMES.06 ... or the hinted one", Genau::FindGNames(row.id) == Addr(at) && Genau::s_gnamesReport.hintUsed);

    // An array of the older kind, by pattern. The next scan starts from nothing.
    Ptr(at + 0x10, 0);
    NameArray(at, 0x06, { "None", "ByteProperty", "IntProperty" });
    check("FINDNAMES.07 the older array", Genau::FindGNames(nullptr) == Addr(at) && Genau::g_isUE4NameArray && Genau::g_ue4NameStringOffset == 6);
    Ptr(at, 0);
    Genau::g_fnameEntryHeaderOffset = 4;
    Genau::g_nameChunksOffset = Genau::g_namePayloadGap = 1;
    Genau::g_nameKeyTableCtx = 1;
    g_log.clear();
    check("FINDNAMES.08 nothing: no answer, and nothing left of the last one", Genau::FindGNames(nullptr) == 0 && !strcmp(Genau::s_gnamesMethod, "not_found")
          && !Genau::g_isUE4NameArray && Genau::g_ue4NameStringOffset == 0x10 && !Genau::g_fnameEntryHeaderOffset && !Genau::g_nameChunksOffset
          && !Genau::g_namePayloadGap && !Genau::g_nameKeyTableCtx && Said("ERROR FindGNames: All patterns and fallbacks failed") == 1);

    // A pointer to memory that only starts like a pool.
    uint8_t* lone = Heap(0x1000);
    Put(lone, { 0x00, 0x01, 'N', 'o', 'n', 'e' });
    Ptr(g_data + 0x410, Addr(lone));
    check("FINDNAMES.09 None and nothing of the engine's after it", Genau::FindGNamesByPointerScan() == 0 && Said("Corroboration failed") == 1);
    uint8_t* odd = Heap(0x1000);
    Put(odd + 9, { 'N', 'o', 'n', 'e' });
    Ptr(g_data + 0x410, Addr(odd));
    check("FINDNAMES.10 a header of another length is described", Genau::FindGNamesByPointerScan() == 0 && Said("NEAR-MISS 'None' at ptr=" + Hex(Addr(odd)) + " offset=9") == 1);
    for (int table : { 0x18, 0x20, 0x28, 0x08, 0x00 }) {
        std::memset(g_data, 0, sizeof g_data);
        NamePool other(at, table);
        const uintptr_t got = Genau::FindGNamesByPointerScan();
        Serie::Init(got, Genau::g_fnameEntryHeaderOffset);
        check("FINDNAMES.11 a table of blocks at " + Hex(table) + ": what is found reads names", got != 0
              && Serie::GetString(static_cast<int32_t>(other.Name("IntProperty"))) == "IntProperty", Hex(got) + " for " + Hex(Addr(at)));
    }

    // Given up by the client.
    Tot::RequestPerCommand();
    check("FINDNAMES.12 cancelled: no answer, and marked so", Genau::FindGNames(nullptr) == 0 && Genau::s_gnamesReport.cancelled);
    Genau::s_gnamesReport.cancelled = false;
    check("FINDNAMES.13 ... by the search for a word", Genau::FindGNamesByStringRef() == 0 && Genau::s_gnamesReport.cancelled);
    Genau::s_gnamesReport.cancelled = false;
    check("FINDNAMES.14 ... by the search for the pointer", Genau::FindGNamesByPointerScan() == 0 && Genau::s_gnamesReport.cancelled);
    Tot::ResetPerCommand();
}

// ── a fork whose names are encrypted ────────────────────────────────────────────────────────────────────────────

static void Encrypted() {
    blk("ENCRYPTED - a fork's pool: accepted only with its key table, and asked again by the next scan");
    Wipe();
    ResetNames();
    // [header][tag][characters under a key]; the first name is None.
    uint8_t* const at = g_data + 0x400;
    const auto pool = [&](uint8_t key, const std::vector<std::string>& names) {   // a wide name after them ends the judging
        uint8_t* b = Heap(0x1000);
        size_t o = 0;
        for (const std::string& n : names) {
            const uint16_t header = static_cast<uint16_t>(n.size() << 6), tag = 0x77;
            memcpy(b + o, &header, 2);
            memcpy(b + o + 2, &tag, 2);
            for (size_t i = 0; i < n.size(); ++i) b[o + 4 + i] = static_cast<uint8_t>(n[i]) ^ key;
            o = (o + 4 + n.size() + 1) & ~size_t{ 1 };
        }
        b[o] = 1;
        Ptr(at + 0x10, Addr(b));
        return b;
    };
    const std::vector<std::string> good = { "None", "ByteProperty", "IntProperty", "Bool_2", "Object", "Class", "Package" };
    pool(0x5C, good);
    g_experimental = false;
    check("ENCRYPTED.01 off by default", !Genau::ValidateGNames(Addr(at)) && Said("ObfuscatedNames") == 0);
    g_experimental = true;   // switched on in the UI after a scan: the next scan asks again
    g_log.clear();
    check("ENCRYPTED.02 with no key table it is refused, and why", Genau::FindGNames(nullptr) == 0 && !Genau::g_nameKeyTableCtx);
    check("ENCRYPTED.03 ... asked of the pool itself", !Genau::ValidateGNames(Addr(at)) && Said("key table not resolved") >= 1);

    // The fork's own routine: its second call goes to a function that returns the table.
    const std::vector<uint8_t> routine = BytesOf(Sig::AOB_NAMEDECRYPT_ME1);
    const auto call = [&](size_t from, size_t to) {
        g_code[from] = 0xE8;
        I32(g_code + from + 1, static_cast<int32_t>(to) - static_cast<int32_t>(from + 5));
    };
    const auto plant = [&](size_t o, size_t getter) {
        memcpy(g_code + o, routine.data(), routine.size());
        call(o + Sig::AOB_NAMEDECRYPT_ME1_CTX_CALL_OFF, getter);
    };
    plant(0x100, 0x400);
    LeaTo(0x410, Addr(g_data + 0x800), 0x05);
    const AobSignature& row = ROW(GNAMES_PATTERNS, RipBoth);
    Plant(row, g_code + 0x600, Addr(at));
    check("ENCRYPTED.04 the table is there now: the next scan finds the pool", Genau::FindGNames(nullptr) == Addr(at)
          && Genau::g_nameKeyTableCtx == Addr(g_data + 0x800) && Genau::g_nameChunksOffset == 0x10 && Genau::g_namePayloadGap == 2
          && !Genau::g_fnameEntryHeaderOffset, Hex(Genau::g_nameKeyTableCtx));
    std::memset(g_code + 0x410, 0xCC, 8);
    check("ENCRYPTED.05 a getter that names nothing", Genau::ResolveNameKeyTable() == 0);
    LeaTo(0x410, Addr(g_data + 0x800), 0x0D);
    check("ENCRYPTED.06 ... nor another register", Genau::ResolveNameKeyTable() == 0);
    LeaTo(0x410, Addr(g_data + 0x800), 0x05);
    check("ENCRYPTED.07 the table", Genau::ResolveNameKeyTable() == Addr(g_data + 0x800));
    plant(0x200, 0x400);
    check("ENCRYPTED.08 two routines: which one is not known", Genau::ResolveNameKeyTable() == 0 && Said("matched 2 time(s)") == 1);
    std::memset(g_code + 0x200, 0xCC, routine.size());

    // What is no such pool.
    const auto refused = [&](const char* label, const std::function<void(uint8_t*)>& spoil) {
        uint8_t* b = pool(0x5C, good);
        spoil(b);
        check(std::string("ENCRYPTED.09 refused: ") + label, !Genau::ValidateGNames(Addr(at)));
    };
    check("ENCRYPTED.10 the pool the rest is measured against", (pool(0x5C, good), Genau::ValidateGNames(Addr(at))));
    refused("a wide first name", [](uint8_t* b) { b[0] |= 1; });
    refused("a first name of five", [](uint8_t* b) { const uint16_t h = 5 << 6; memcpy(b, &h, 2); });
    for (int i = 4; i < 8; ++i) refused("a letter of None that is another", [i](uint8_t* b) { b[i] ^= 1; });
    refused("a later name that is no identifier", [](uint8_t* b) { b[14] = 0x5C ^ '-'; });
    refused("an empty name", [](uint8_t* b) { b[8] = b[9] = 0; });
    check("ENCRYPTED.11 five names are too few", (pool(0x5C, { "None", "ByteProperty", "IntProperty", "Bool_2", "Object" }), !Genau::ValidateGNames(Addr(at))));
    check("ENCRYPTED.12 six are enough", (pool(0x5C, { "None", "ByteProperty", "IntProperty", "Bool_2", "Object", "Z9az09AZ_" }), Genau::ValidateGNames(Addr(at))));
    uint8_t* b = pool(0x5C, good);
    size_t third = 8 + 4 + 12;   // after None and ByteProperty
    b[third] |= 1;
    check("ENCRYPTED.13 a wide name ends the judging: two before it are too few", !Genau::ValidateGNames(Addr(at)));
    g_experimental = g_experimentalKnown = false;
    ResetNames();
}

// ── the engine's objects ────────────────────────────────────────────────────────────────────────────────────────

// Names for the objects below, read through the pool the dumper itself would read them through.
static NamePool& ObjectNames() {
    static NamePool s_pool(Heap(0x100));
    return s_pool;
}
static uint32_t NameOf(const char* n) { return ObjectNames().Name(n); }
static void ReadNames() { Serie::Init(Addr(ObjectNames().at), 0); }

static const void* const kVtable[2] = { reinterpret_cast<const void*>(&NameOf), nullptr };   // in the image, its first entry code

static uint8_t* Obj(uint8_t* cls, const char* name) {
    uint8_t* o = Heap(0x200);
    Ptr(o, Addr(kVtable));
    Ptr(o + Grimoire::OFF_UOBJECT_CLASS, Addr(cls));
    I32(o + Grimoire::OFF_UOBJECT_NAME, static_cast<int32_t>(NameOf(name)));
    return o;
}
static uint8_t* MetaClass() {   // the class of classes is its own
    static uint8_t* s_class = nullptr;
    if (!s_class) { s_class = Obj(nullptr, "Class"); Ptr(s_class + Grimoire::OFF_UOBJECT_CLASS, Addr(s_class)); }
    return s_class;
}
using Fields = std::vector<std::pair<const char*, int>>;
static uint8_t* Class(const char* name, const Fields& fields = {}, uint8_t* super = nullptr, int32_t size = 0x100) {
    uint8_t* c = Obj(MetaClass(), name);
    Ptr(c + DynOff::USTRUCT_SUPER, Addr(super));
    I32(c + DynOff::USTRUCT_PROPSSIZE, size);
    const bool f = DynOff::bUseFProperty;
    uint8_t* link = c + (f ? DynOff::USTRUCT_CHILDPROPS : DynOff::USTRUCT_CHILDREN);
    for (const auto& [n, off] : fields) {
        uint8_t* p = Heap(0x100);
        I32(p + (f ? DynOff::FFIELD_NAME : Grimoire::OFF_UOBJECT_NAME), static_cast<int32_t>(NameOf(n)));
        I32(p + (f ? DynOff::FPROPERTY_OFFSET : DynOff::UPROPERTY_OFFSET), off);
        Ptr(link, Addr(p));
        link = p + (f ? DynOff::FFIELD_NEXT : DynOff::UFIELD_NEXT);
    }
    return c;
}

// The object array: one chunk, at least as many slots as the smallest game has.
struct Objects {
    uint8_t* at;
    uint8_t* chunk = Heap(size_t{ 0x1000 } * 24);
    explicit Objects(uint8_t* where, std::initializer_list<uint8_t*> objs) : at(where) {
        uint8_t* table = Heap(0x40);
        Ptr(table, Addr(chunk));
        Ptr(at + 0x10, Addr(table));
        I32(at + 0x20, 0x20000);   // most elements
        I32(at + 0x24, 0x1000);    // elements
        I32(at + 0x28, 2);         // most chunks
        I32(at + 0x2C, 1);         // chunks
        int i = 0;
        for (uint8_t* o : objs) Set(i++, o);
    }
    void Set(int i, uint8_t* o) { Ptr(chunk + i * 24, Addr(o)); }
    void Read() const { Aura::InitWithExtendedLayout(Addr(at), 24); ReadNames(); }
};
static std::initializer_list<uint8_t*> SomeObjects() {
    static uint8_t* const s_some[] = { MetaClass(), Class("Object"), Class("Actor") };
    static const std::initializer_list<uint8_t*> s_list = { s_some[0], s_some[1], s_some[2] };
    return s_list;
}

// How an array of each layout is taken once its counts are changed so: = as itself, - as none, or by which weaker reading.
static const char* const kArraysTaken =
    "as it is: = = = = = = = = = = = = =\n"
    "4095 objects: - - - - - - - - - - - - -\n"
    "4194304: = = = = = = = = = = = = =\n"
    "4194305: - - - - - - - - - - - - -\n"
    "full: [relaxed A/C no-chunk-check] [relaxed B no-chunk-check] - - = [relaxed D no-chunk-check] [relaxed E no-chunk-check] [relaxed F no-chunk-check] = - [relaxed E no-chunk-check] - -\n"
    "full, chunks agree: = = = = = = = = = = = = =\n"
    "more than the most: [relaxed A/C] [relaxed B] - - [relaxed D-Flat] [relaxed D] [relaxed E] [relaxed F] [relaxed Flat] - [relaxed E no-chunk-check] - -\n"
    "too large a most: [relaxed A/C] [relaxed B] - - [relaxed D-Flat] [relaxed D] [relaxed E] [relaxed F] [relaxed Flat] - [relaxed E no-chunk-check] - -\n"
    "far too large a most: - - - - - - - - - - - - -\n"
    "no chunks: [relaxed A/C no-chunk-check] [relaxed B no-chunk-check] - - = [relaxed D no-chunk-check] [relaxed E no-chunk-check] [relaxed F no-chunk-check] = - [relaxed E no-chunk-check] - -\n"
    "no most chunks: [relaxed A/C no-chunk-check] [relaxed B no-chunk-check] - - = [relaxed D no-chunk-check] [relaxed E no-chunk-check] [relaxed F no-chunk-check] = - [relaxed E no-chunk-check] - -\n"
    "more chunks than the most: [relaxed A/C no-chunk-check] [relaxed B no-chunk-check] - - = [relaxed D no-chunk-check] [relaxed E no-chunk-check] [relaxed F no-chunk-check] = - [relaxed E no-chunk-check] - -\n"
    "a part of a chunk: = = = = = = = = = = = - -\n";

static void FindObjects() {
    blk("FINDOBJECTS - by pattern, or by what a slot of the data section points to; and where later pointers may be");
    Wipe();
    const AobSignature& row = ROW(GOBJECTS_PATTERNS, RipBoth);
    uint8_t* const at = g_data + 0x400;
    const Objects array(at, SomeObjects());
    Plant(row, g_code + 0x40, Addr(at));
    g_log.clear();
    check("FINDOBJECTS.01 by pattern, in the exe", Genau::FindGObjects(nullptr) == Addr(at) && !strcmp(Genau::s_gobjectsMethod, "aob")
          && Genau::s_moduleAnchor == Addr(at) && Said("Module anchor set to 'genau_scan_test.exe'") == 1, Genau::s_gobjectsMethod);
    check("FINDOBJECTS.02 the hinted pattern", Genau::FindGObjects(row.id) == Addr(at) && Genau::s_gobjectsReport.hintUsed);

    // On the heap, a slot of the data section pointing to it, and code that reads the slot.
    Wipe();
    const Objects heap(Heap(0x100), SomeObjects());
    Ptr(g_data + 0x100, Addr(heap.at));
    Put(g_code + 0x40, { 0x4C, 0x8B, 0x0D });
    I32(g_code + 0x43, static_cast<int32_t>(static_cast<int64_t>(Addr(g_data + 0x100)) - static_cast<int64_t>(Addr(g_code + 0x47))));
    g_log.clear();
    check("FINDOBJECTS.03 on the heap, by the slot", Genau::FindGObjects(nullptr) == Addr(heap.at) && !strcmp(Genau::s_gobjectsMethod, "data_scan")
          && Genau::s_moduleAnchor == Addr(heap.at) && Said("Module anchor set on the HEAP") == 1, Genau::s_gobjectsMethod);
    std::vector<uintptr_t> got;
    g_log.clear();
    const Objects second(Heap(0x100), SomeObjects());
    Genau::DataScanGObjectsCandidates(got, Addr(heap.at), 64);
    check("FINDOBJECTS.04 what else was read is not described line by line", Said("ValidateGObjects: Failed at") <= 10
          && Said("validation failures were suppressed") == (Said("ValidateGObjects: Failed at") == 10), std::to_string(Said("ValidateGObjects: Failed at")));
    check("FINDOBJECTS.05 the one to avoid is not offered", got.empty(), std::to_string(got.size()));
    got.clear();
    for (int i = 0; i < 3; ++i) {
        Ptr(g_data + 0x120 + i * 8, Addr(i == 1 ? heap.at : second.at));
        LeaTo(0x80 + i * 0x20, Addr(g_data + 0x120 + i * 8));
    }
    Genau::DataScanGObjectsCandidates(got, 0, 64);
    check("FINDOBJECTS.06 each once, however many slots point to it", got == std::vector<uintptr_t>({ Addr(heap.at), Addr(second.at) }), std::to_string(got.size()));
    const uintptr_t first = got.empty() ? 0 : got[0];
    got.clear();
    Genau::DataScanGObjectsCandidates(got, 0, 1);
    check("FINDOBJECTS.07 no more than wanted", got == std::vector<uintptr_t>({ first }));
    got.clear();
    Tot::RequestPerCommand();
    bool cancelled = false;
    Genau::DataScanGObjectsCandidates(got, 0, 1, &cancelled);
    check("FINDOBJECTS.08 cancelled", got.empty() && cancelled);
    check("FINDOBJECTS.09 ... and the scan says so", Genau::FindGObjects(nullptr) == 0 && Genau::s_gobjectsReport.cancelled);
    Tot::ResetPerCommand();

    // One of this program's own, read by its own code: no scan of the game sees it.
    {
        Wipe();
        static uint8_t* volatile s_own = nullptr;
        const Objects own(Heap(0x100), SomeObjects());
        s_own = own.at;
        got.clear();
        Genau::DataScanGObjectsCandidates(got, 0, 64);
        check("FINDOBJECTS.12 this program's own is not seen", s_own == own.at && got.empty(), std::to_string(got.size()));
        s_own = nullptr;
    }

    // The array of this scan is what later pointers are held to, not that of one before it.
    {
        Module engine(BesideMe(kEngineDll).wstring());
        Wipe();
        const Objects inEngine(engine.data + 0x100, SomeObjects());
        Plant(row, engine.code + 0x40, Addr(inEngine.at));
        Genau::SetModuleAnchor(Addr(at));
        check("FINDOBJECTS.10 an array found in the exe by an earlier scan does not refuse one in a module", Genau::FindGObjects(nullptr) == Addr(inEngine.at)
              && Genau::s_moduleAnchor == Addr(inEngine.at), Hex(Genau::s_moduleAnchor));
        std::memset(engine.code, 0xCC, 0x200);
        std::memset(engine.data, 0, 0x200);
        g_log.clear();
        check("FINDOBJECTS.11 none: nothing is held to the last one", Genau::FindGObjects(nullptr) == 0 && Genau::s_moduleAnchor == 0
              && !strcmp(Genau::s_gobjectsMethod, "not_found") && Said("ERROR FindGObjects: All patterns and fallback scan failed") == 1, Hex(Genau::s_moduleAnchor));
    }
    Wipe();
}

// ── which address is an object array ────────────────────────────────────────────────────────────────────────────

// Where each build keeps the five members, from the address a pattern gives; -1: no chunks, the pointer is the items.
struct Geometry { const char* name; int objects, most, count, mostChunks, chunks; };
constexpr Geometry kGeometries[] = {
    { "Default", 0x00, 0x10, 0x14, 0x18, 0x1C },
    { "Back4Blood", 0x10, 0x00, 0x04, 0x08, 0x0C },
    { "Multiversus", 0x18, 0x10, 0x00, 0x14, 0x20 },
    { "MindsEye", 0x18, 0x00, 0x14, 0x10, 0x04 },
    { "Flat-Base", 0x10, 0x18, 0x1C, -1, -1 },
    { "UE4-Extended", 0x10, 0x18, 0x1C, 0x20, 0x24 },
    { "UE5-Extended", 0x10, 0x20, 0x24, 0x28, 0x2C },
    { "UE5.8", 0x00, 0x0C, 0x08, 0x14, 0x10 },
    { "Flat", 0x00, 0x08, 0x0C, -1, -1 },
    { "MindsEye-Extended", 0x28, 0x10, 0x24, 0x20, 0x14 },
    { "UE5.7-Mistfall", 0x10, 0x20, 0x24, 0x04, 0x08 },
    { "PBZ", 0x08, 0x14, 0x10, 0x00, 0x04 },
    { "PBZ-Base", 0x18, 0x24, 0x20, 0x10, 0x14 },
};
struct Counts { int32_t count = 0x1000, most = 0x20000, chunks = 1, mostChunks = 2; };
static uint8_t* ItemsOf(const ObjList& objs, int stride = 24, int at = 0) {
    uint8_t* const items = Heap(0x1000);
    for (size_t i = 0; i < objs.size(); ++i) Ptr(items + i * static_cast<size_t>(stride) + at, Addr(objs[i]));
    return items;
}
static uint8_t* TableOf(uint8_t* items) { uint8_t* const t = Heap(0x40); Ptr(t, Addr(items)); return t; }
static uint8_t* ArrayAs(const Geometry& g, const Counts& n, uint8_t* objects) {
    uint8_t* const a = Heap(0x80);
    Ptr(a + g.objects, Addr(objects));
    I32(a + g.most, n.most);
    I32(a + g.count, n.count);
    if (g.chunks >= 0) { I32(a + g.mostChunks, n.mostChunks); I32(a + g.chunks, n.chunks); }
    return a;
}
// What an address was taken for: the layout's name, one of the relaxed ones, or "-".
static std::string TakenFor(uint8_t* a) {
    g_log.clear();
    if (!Genau::ValidateGObjects(Addr(a))) return "-";
    for (const std::string& l : g_log) {
        const size_t at = l.find("Valid at 0x");
        if (at == std::string::npos) continue;
        const size_t from = l.find('(', at) + 1;
        std::string s = l.substr(from, l.find(", Num", from) - from);
        return s.rfind("preset ", 0) == 0 ? s.substr(7) : s;
    }
    return "?";
}

static void Arrays() {
    blk("ARRAYS - which address is an object array, and laid out how");
    const ObjList objs(SomeObjects());
    uint8_t* const items = ItemsOf(objs);
    struct Change { const char* name; std::function<void(Counts&)> make; };
    const Change changes[] = {
        { "as it is", [](Counts&) {} },
        { "4095 objects", [](Counts& n) { n.count = 0xFFF; } },
        { "4194304", [](Counts& n) { n.count = 0x400000; n.most = 0x2000000; n.mostChunks = 0x200; n.chunks = 0x41; } },
        { "4194305", [](Counts& n) { n.count = 0x400001; n.most = 0x2000000; n.mostChunks = 0x200; n.chunks = 0x41; } },
        { "full", [](Counts& n) { n.count = 0x10000; n.most = 0x10000; n.mostChunks = 1; n.chunks = 2; } },
        { "full, chunks agree", [](Counts& n) { n.count = 0x1FFFF; n.most = 0x20000; n.chunks = 2; } },
        { "more than the most", [](Counts& n) { n.count = 0x20001; n.most = 0x20000; n.chunks = 2; } },
        { "too large a most", [](Counts& n) { n.most = 0x2010000; n.mostChunks = 0x201; } },
        { "far too large a most", [](Counts& n) { n.most = 0x4000001; n.mostChunks = 0x400; } },
        { "no chunks", [](Counts& n) { n.chunks = 0; } },
        { "no most chunks", [](Counts& n) { n.mostChunks = 0; n.chunks = 0; } },
        { "more chunks than the most", [](Counts& n) { n.chunks = 3; } },
        { "a part of a chunk", [](Counts& n) { n.most = 0x20001; } },
    };
    std::string got;
    for (const Change& c : changes) {
        got += std::string(c.name) + ":";
        for (const Geometry& g : kGeometries) {
            Counts n;
            c.make(n);
            const std::string t = TakenFor(ArrayAs(g, n, g.chunks < 0 ? items : TableOf(items)));
            got += " " + (t == g.name ? std::string("=") : t == "-" ? t : "[" + t + "]");
        }
        got += "\n";
    }
    check("ARRAYS.01 every layout, and what is no count", got == kArraysTaken, "\n" + got);

    // The items: at least two of the first twenty are objects, whose classes lead to one that is its own.
    const Geometry& stock = kGeometries[6];
    const auto taken = [&](uint8_t* it) { return TakenFor(ArrayAs(stock, {}, TableOf(it))) == stock.name; };
    uint8_t* const o = objs[1];
    const auto slots = [&](std::initializer_list<int> at, int stride = 24) {
        uint8_t* const it = Heap(0x1000);
        for (int i : at) Ptr(it + i * stride, Addr(o));
        return it;
    };
    check("ARRAYS.02 two objects are enough, one is not", taken(slots({ 0, 1 })) && !taken(slots({ 0 })) && !taken(slots({})));
    check("ARRAYS.03 within the first twenty", taken(slots({ 18, 19 })) && !taken(slots({ 19, 20 })));
    check("ARRAYS.04 items of 16, 20 and 24 bytes, and of no other size", taken(slots({ 1, 2 }, 16)) && taken(slots({ 1, 2 }, 20)) && !taken(slots({ 1, 3 }, 28)));
    uint8_t* it = slots({ 0, 2 });
    I32(it + 24, 0x1234);
    check("ARRAYS.05 a number between them is no object", taken(it));
    Ptr(it + 48, 0x7FFE12340000ull);
    check("ARRAYS.06 one that cannot be read does not count", !taken(it));
    const auto depth = [&](int classes) {   // an object under so many classes, the last its own
        uint8_t* c = MetaClass();
        for (int i = 1; i < classes; ++i) c = Obj(c, "Class");
        uint8_t* const it2 = Heap(0x1000);
        Ptr(it2, Addr(Obj(c, "Deep")));
        Ptr(it2 + 24, Addr(Obj(c, "Deep")));
        return it2;
    };
    check("ARRAYS.07 sixteen classes up at most", taken(depth(1)) && taken(depth(16)) && !taken(depth(17)));

    // Where the pointers lead: the table of chunks may be in the image, the items are on the heap.
    Wipe();
    Ptr(g_data + 0x100, Addr(items));
    check("ARRAYS.08 the table in the image", TakenFor(ArrayAs(stock, {}, g_data + 0x100)) == stock.name);
    memcpy(g_data + 0x200, items, 0x100);
    check("ARRAYS.09 the items in the image", TakenFor(ArrayAs(stock, {}, TableOf(g_data + 0x200))) == "-"
          && TakenFor(ArrayAs(kGeometries[8], {}, g_data + 0x200)) == "-" && TakenFor(ArrayAs(kGeometries[8], {}, items)) == "Flat");
    uint8_t* const later = slots({ 1, 2 });   // its first slot is empty, as a table whose first chunk is not there would be
    check("ARRAYS.10 an empty first pointer: these are the items themselves", TakenFor(ArrayAs(stock, {}, later)) == stock.name);
    memcpy(g_data + 0x300, later, 0x100);
    check("ARRAYS.11 ... not in the image", TakenFor(ArrayAs(stock, {}, g_data + 0x300)) == "-");
    const uintptr_t image = Macht::GetModuleBase(nullptr), end = image + Macht::GetModuleSize(nullptr);
    check("ARRAYS.12 what is the image", Genau::LooksLikeDataPtr(image - 1) && !Genau::LooksLikeDataPtr(image) && !Genau::LooksLikeDataPtr(end - 1) && Genau::LooksLikeDataPtr(end)
          && !Genau::LooksLikeDataPtr(0x1234) && !Genau::LooksLikeDataPtr(0));

    const auto own = [&](const Counts& n) { return TakenFor(ArrayAs(kGeometries[11], n, TableOf(items))); };
    check("ARRAYS.12b a game's own layout with a full first chunk", own({ 0x10000, 0x20000, 1, 2 }) == own({ 0xFFFF, 0x20000, 1, 2 }) && own({ 0xFFFF, 0x20000, 1, 2 }) != "-", own({ 0x10000, 0x20000, 1, 2 }));

    // Read 0x10 early, a 5.8 array looks like a 4.x one with more objects than its most.
    const auto early = [&](const Counts& n) { uint8_t* const a = Heap(0x90); uint8_t* const b = ArrayAs(kGeometries[7], n, TableOf(items)); memcpy(a + 0x10, b, 0x60); return TakenFor(a); };
    check("ARRAYS.13 not taken 0x10 early", early({}) == "-", early({}));
    check("ARRAYS.14 with a most that is no whole chunks it cannot be told", early({ 0x1000, 0x1FFFF, 1, 2 }) == "relaxed D no-chunk-check", early({ 0x1000, 0x1FFFF, 1, 2 }));

    // A licensee's object with eight bytes more ahead of its class: refused, and the first such array is remembered.
    uint8_t* const cls = Heap(0x100);
    Ptr(cls + 0x18, Addr(cls));
    uint8_t* const moved = Heap(0x100);
    Ptr(moved + 0x18, Addr(cls));
    uint8_t* const first = ArrayAs(stock, {}, TableOf(ItemsOf({ moved, moved })));
    uint8_t* const other = ArrayAs(stock, {}, TableOf(ItemsOf({ moved, moved })));
    Genau::ResetShiftedUObjectHead();
    check("ARRAYS.15 a shifted head is refused, and noted", TakenFor(first) == "-" && Genau::ShiftedUObjectHeadSeenAt() == Addr(first) && Said("licensee-shifted UObjectBase") == 1);
    check("ARRAYS.16 once", TakenFor(other) == "-" && Genau::ShiftedUObjectHeadSeenAt() == Addr(first) && Said("licensee-shifted UObjectBase") == 0);
    Genau::ResetShiftedUObjectHead();
    check("ARRAYS.17 a stock one is not", TakenFor(ArrayAs(stock, {}, TableOf(items))) == stock.name && Genau::ShiftedUObjectHeadSeenAt() == 0);
    check("ARRAYS.18 nothing", TakenFor(nullptr) == "-" && TakenFor(Heap(0x80)) == "-");
    Wipe();
}

// An array kept in the image itself, which no pattern finds: known by its objects' names.
static void StaticArrays() {
    blk("STATIC - an object array in the image's own data, found by what its objects are called");
    const auto clean = [](const char* s) { return Genau::IsCleanAsciiName(s); };
    check("STATIC.01 names", clean("Class") && clean("/Script/CoreUObject") && clean("a") && clean("z") && clean("A") && clean("Z") && clean("0") && clean("9") && clean(" ~x")
          && clean(std::string(128, 'x').c_str()));
    check("STATIC.02 what is no name", !clean("") && !clean("None") && !clean(std::string(129, 'x').c_str()) && !clean("a\x1F") && !clean("a\x7F") && !clean("a\xC3")
          && !clean("/") && !clean(":") && !clean("@") && !clean("[") && !clean("`") && !clean("{"));

    ReadNames();
    ObjList named, all;
    for (int i = 0; i < 64; ++i) named.push_back(Obj(MetaClass(), ("Thing" + std::to_string(i)).c_str()));
    uint8_t* const unnamed = Obj(MetaClass(), "None");
    constexpr Geometry kStatic[] = {
        { "5.0", 0x10, 0x20, 0x24, 0x28, 0x2C }, { "5.8", 0x00, 0x0C, 0x08, 0x14, 0x10 }, { "PBZ", 0x18, 0x24, 0x20, 0x10, 0x14 },
    };
    struct Seen { int score = 0, stride = -1, at = -1; bool ue58 = false, licensee = false; };
    const auto score = [](uint8_t* a) {
        Seen s;
        s.score = Genau::ScoreGObjectsStaticBase(Addr(a), &s.stride, &s.at, &s.ue58, &s.licensee);
        return s;
    };
    for (const Geometry& g : kStatic)
        for (int at : { 0, 8 })
            for (int stride : { 0x10, 0x14, 0x18, 0x20, 0x28 }) {
                if (at + 8 > stride) continue;
                const Seen s = score(ArrayAs(g, {}, TableOf(ItemsOf(named, stride, at))));
                check(std::string("STATIC.03 ") + g.name + " items of " + std::to_string(stride) + ", the object at " + std::to_string(at),
                      s.score == 64 && s.stride == stride && s.at == at && s.ue58 == (&g == &kStatic[1]) && s.licensee == (&g == &kStatic[2]),
                      std::to_string(s.score) + " " + std::to_string(s.stride) + "+" + std::to_string(s.at) + (s.ue58 ? " 5.8" : "") + (s.licensee ? " licensee" : ""));
            }
    check("STATIC.04 how it was laid out need not be asked", Genau::ScoreGObjectsStaticBase(Addr(ArrayAs(kStatic[0], {}, TableOf(ItemsOf(named)))), nullptr) == 64);

    // The counts must fit each other.
    const auto counts = [&](const Geometry& g, int32_t count, int32_t most, int32_t chunks, int32_t mostChunks) {
        return score(ArrayAs(g, { count, most, chunks, mostChunks }, TableOf(ItemsOf(named)))).score;
    };
    check("STATIC.05 sixteen objects or more", counts(kStatic[0], 16, 0x10000, 1, 1) == 16 && counts(kStatic[0], 15, 0x10000, 1, 1) == 0);
    check("STATIC.06 full", counts(kStatic[0], 0x10000, 0x10000, 1, 1) == 64 && counts(kStatic[0], 0x10001, 0x10000, 2, 2) == 0);
    check("STATIC.07 what is no count", counts(kStatic[0], Grimoire::SANITY_MAX_UOBJECTS, 0x7FFFFFFF, 0x7FFF, 0x7FFF) == 64
          && counts(kStatic[0], Grimoire::SANITY_MAX_UOBJECTS + 1, 0x7FFFFFFF, 0x7FFF, 0x7FFF) == 0);
    check("STATIC.08 chunks", counts(kStatic[0], 100, 0x20000, 0, 2) == 0 && counts(kStatic[0], 100, 0x20000, 2, 2) == 64 && counts(kStatic[0], 100, 0x20000, 3, 2) == 0
          && counts(kStatic[0], 0x10001, 0x20000, 1, 2) == 0);
    check("STATIC.09 a game's own layout: whole chunks", counts(kStatic[2], 100, 0x20000, 1, 2) == 64 && counts(kStatic[2], 100, 0x20001, 1, 2) == 0 && counts(kStatic[2], 100, 0x20000, 2, 2) == 0
          && counts(kStatic[2], 0x10001, 0x20000, 1, 2) == 0);
    // A chunk is added for the object that needs it: 0x10000 of them fill the first one.
    check("STATIC.09b a game's own layout: a full first chunk", counts(kStatic[2], 0x10000, 0x20000, 1, 2) == 64 && counts(kStatic[2], 0x10000, 0x20000, 2, 2) == 64 && counts(kStatic[2], 0xFFFF, 0x20000, 2, 2) == 0);

    // Of the first 64: eight objects at least, six of them named, and half of all.
    const auto mix = [&](int good, int bad) {
        all.assign(named.begin(), named.begin() + good);
        all.insert(all.end(), static_cast<size_t>(bad), unnamed);
        return score(ArrayAs(kStatic[0], {}, TableOf(ItemsOf(all)))).score;
    };
    check("STATIC.10 enough of them named", mix(8, 0) == 8 && mix(7, 0) == 0 && mix(6, 2) == 6 && mix(5, 3) == 0 && mix(10, 10) == 10 && mix(10, 11) == 0,
          std::to_string(mix(8, 0)) + " " + std::to_string(mix(7, 0)) + " " + std::to_string(mix(6, 2)) + " " + std::to_string(mix(5, 3)) + " " + std::to_string(mix(10, 10)) + " " + std::to_string(mix(10, 11)));
    ObjList nodes;   // of some container: what a number in each is the index of is a name, and that is all
    for (int i = 0; i < 64; ++i) {
        nodes.push_back(Heap(0x40));
        I32(nodes.back() + Grimoire::OFF_UOBJECT_NAME, static_cast<int32_t>(NameOf(("Thing" + std::to_string(i)).c_str())));
        Ptr(nodes.back() + Grimoire::OFF_UOBJECT_CLASS, i ? Addr(nodes[static_cast<size_t>(i) - 1]) : 0);
    }
    check("STATIC.23 named, but no objects", score(ArrayAs(kStatic[0], {}, TableOf(ItemsOf(nodes)))).score == 0, std::to_string(score(ArrayAs(kStatic[0], {}, TableOf(ItemsOf(nodes)))).score));
    Wipe();
    memcpy(g_data + 0x100, ItemsOf(named), 0x600);
    Ptr(g_data + 0x80, Addr(ItemsOf(named)));
    check("STATIC.11 neither the table nor the items in the image", score(ArrayAs(kStatic[0], {}, g_data + 0x80)).score == 0 && score(ArrayAs(kStatic[0], {}, TableOf(g_data + 0x100))).score == 0);
    check("STATIC.12 no address", score(nullptr).score == 0 && score(nullptr).stride == 0 && score(nullptr).at == 0);

    // The whole search: from a member of the array that the code refers to. This program's own code is searched too, so
    // the place is not one it names.
    static volatile size_t s_here = 0xA00;
    const size_t here = s_here;
    const auto plant = [&](size_t at, const Geometry& g, const ObjList& objs, int stride, int off) {
        memcpy(g_data + at, ArrayAs(g, {}, TableOf(ItemsOf(objs, stride, off))), 0x60);
    };
    struct Found { uintptr_t at; int stride, off; bool cancelled, ue58, licensee; };
    const auto search = [] {
        Found f{ 0, -1, -1, false, true, true };
        g_log.clear();
        f.at = Genau::FindGObjectsStaticStruct(&f.stride, &f.cancelled, &f.off, &f.ue58, &f.licensee);
        return f;
    };
    Wipe();
    Found f = search();
    check("STATIC.13 none", !f.at && f.stride == 0 && f.off == 0 && !f.ue58 && !f.licensee && !f.cancelled && Said("no static FUObjectArray found") == 1, Hex(f.at));
    // The window is from 0x58 below what is referred to, to 0x10 above.
    for (int ref : { 0x60, 0x58, 0x10, 0, -0x10, -0x18 }) {
        Wipe();
        plant(here, kStatic[0], named, 24, 0);
        LeaTo(0x40, Addr(g_data + here + ref));
        f = search();
        const bool in = ref <= 0x58 && ref >= -0x10;
        check("STATIC.14 referred to at " + std::to_string(ref), in ? f.at == Addr(g_data + here) && f.stride == 24 && f.off == 0 && !f.ue58 && !f.licensee && Said("UE5.0-5.7 array") == 1 : !f.at, Hex(f.at));
    }
    for (int k : { 1, 2 }) {
        Wipe();
        plant(here, kStatic[k], named, 24, 8);
        LeaTo(0x40, Addr(g_data + here));
        f = search();
        check(std::string("STATIC.15 ") + kStatic[k].name, f.at == Addr(g_data + here) && f.stride == 24 && f.off == 8 && f.ue58 == (k == 1) && f.licensee == (k == 2) && Said(k == 1 ? "UE5.8 array" : "licensee array") == 1, Hex(f.at));
    }
    check("STATIC.16 only where it is", Genau::FindGObjectsStaticStruct(nullptr, nullptr, nullptr, nullptr, nullptr) == Addr(g_data + here));
    // A mov and a lea, with either prefix, and nothing else.
    struct Code { int b0, b1, b2; bool refers; };
    for (const Code& c : { Code{ 0x48, 0x8B, 0x0D, true }, { 0x4C, 0x8D, 0x05, true }, { 0x49, 0x8D, 0x0D, false }, { 0x48, 0x89, 0x0D, false }, { 0x48, 0x8D, 0x4D, false }, { 0x48, 0x8D, 0x0C, false } }) {
        std::memset(g_code, 0xCC, sizeof kCode);
        Put(g_code + 0x40, { c.b0, c.b1, c.b2 });
        I32(g_code + 0x43, static_cast<int32_t>(static_cast<int64_t>(Addr(g_data + here)) - static_cast<int64_t>(Addr(g_code + 0x47))));
        check("STATIC.17 " + Hex(static_cast<uintptr_t>(c.b0 << 16 | c.b1 << 8 | c.b2)), (search().at == Addr(g_data + here)) == c.refers);
    }
    // The one with the most named objects; the first with 32 ends the search; a stock layout takes a tie.
    const ObjList ten(named.begin(), named.begin() + 10), twenty(named.begin(), named.begin() + 20), many(named.begin(), named.begin() + 32), few(named.begin(), named.begin() + 31);
    const auto two = [&](const Geometry& ga, const ObjList& a, const Geometry& gb, const ObjList& b) {
        Wipe();
        plant(0x400, ga, a, 24, 0);
        plant(here, gb, b, 24, 0);
        LeaTo(0x40, Addr(g_data + here));
        LeaTo(0x80, Addr(g_data + 0x400));
        LeaTo(0xC0, Addr(g_data + 0x400));
        f = search();
        return f.at == Addr(g_data + 0x400) ? 1 : f.at == Addr(g_data + here) ? 2 : 0;
    };
    check("STATIC.18 the fuller one", two(kStatic[0], ten, kStatic[0], twenty) == 2 && two(kStatic[0], twenty, kStatic[0], ten) == 1);
    check("STATIC.19 the first of two alike", two(kStatic[0], ten, kStatic[0], ten) == 1);
    check("STATIC.20 32 named objects end the search", two(kStatic[0], many, kStatic[0], named) == 1 && two(kStatic[0], few, kStatic[0], named) == 2);
    check("STATIC.21 a stock layout takes a tie from a game's own", two(kStatic[2], ten, kStatic[0], ten) == 2 && !f.licensee && two(kStatic[0], ten, kStatic[2], ten) == 1
          && two(kStatic[2], ten, kStatic[2], ten) == 1 && f.licensee);
    Tot::RequestPerCommand();
    f = search();
    check("STATIC.22 cancelled", !f.at && f.cancelled && Genau::FindGObjectsStaticStruct(nullptr, nullptr, nullptr, nullptr, nullptr) == 0);
    Tot::ResetPerCommand();
    Wipe();
}

static void Worlds() {
    blk("WORLDS - the world pointer: by pattern, by an object that is one, by the engine's viewport");
    Wipe();
    uint8_t* const slot = g_data + 0x100;
    uint8_t* const cWorld = Class("World", { { "OwningGameInstance", 0x40 } });
    uint8_t* const world = Obj(cWorld, "Map");
    const auto held = [&](uintptr_t v) { Ptr(slot, v); return Genau::ValidateGWorldBasic(Addr(slot)); };
    check("WORLDS.01 an object, or nothing yet", held(Addr(world)) && held(0));
    check("WORLDS.02 not something in the image, nor a small number, nor nothing at all", !held(Addr(g_data + 0x200)) && !held(0x1234)
          && !Genau::ValidateGWorldBasic(0) && !Genau::ValidateGWorldBasic(0x10000));
    uint8_t* fake = Heap(0x100);
    check("WORLDS.03 not an object without a table of functions", !held(Addr(fake)));
    Ptr(fake, Addr(Heap(0x40)));
    check("WORLDS.04 nor one whose table holds no code", !held(Addr(fake)));
    Ptr(fake, 0x20000);
    check("WORLDS.05 nor one whose table cannot be read", !held(Addr(fake)));

    const AobSignature& row = ROW(GWORLD_PATTERNS, RipBoth);
    Ptr(slot, Addr(world));
    Plant(row, g_code + 0x40, Addr(slot));
    Genau::SetModuleAnchor(0);
    check("WORLDS.06 by pattern", Genau::FindGWorld(nullptr) == Addr(slot) && !strcmp(Genau::s_gworldMethod, "aob") && Genau::s_gworldReport.winningSig == &row);
    check("WORLDS.07 the hinted pattern", Genau::FindGWorld(row.id) == Addr(slot) && Genau::s_gworldReport.hintUsed);
    std::memset(g_code, 0xCC, sizeof kCode);
    // This program's own code has instructions a row of the table matches, so "nothing" is asked of a scan cut short.
    Tot::RequestPerCommand();
    check("WORLDS.08 none", Genau::FindGWorld(nullptr) == 0 && !strcmp(Genau::s_gworldMethod, "not_found") && Genau::s_gworldReport.cancelled);
    Tot::ResetPerCommand();

    // By the objects: a slot of the data section that holds a world, the one being played first.
    Aura::Init(0);
    check("WORLDS.09 no objects, no world", Genau::ExtraScanGWorld() == 0);
    uint8_t* const stage = Obj(cWorld, "Stage");
    uint8_t* const later = Obj(cWorld, "Later");
    uint8_t* const cdo = Obj(cWorld, "Default__World");
    uint8_t* const other = Obj(Class("Actor"), "Map");
    Objects array(Heap(0x100), { MetaClass(), stage, world, later, cdo, other });
    array.Read();
    Wipe();
    check("WORLDS.10 no slot holds one", Genau::ExtraScanGWorld() == 0);
    Ptr(g_data + 0x180, Addr(cdo));
    Ptr(g_data + 0x188, Addr(other));
    check("WORLDS.11 the class's default and other objects are none", Genau::ExtraScanGWorld() == 0);
    Ptr(g_data + 0x100, Addr(stage));
    check("WORLDS.12 the only one", Genau::ExtraScanGWorld() == Addr(g_data + 0x100));
    Ptr(g_data + 0x108, Addr(later));
    Ptr(g_data + 0x110, Addr(world));
    check("WORLDS.13 none has a game instance: the newest", Genau::ExtraScanGWorld() == Addr(g_data + 0x108), Hex(Genau::ExtraScanGWorld()));
    Ptr(world + 0x40, Addr(Heap(0x40)));
    check("WORLDS.14 the one with a game instance", Genau::ExtraScanGWorld() == Addr(g_data + 0x110));
    Ptr(later + 0x40, 0x1234);
    check("WORLDS.15 a small number is no game instance", Genau::ExtraScanGWorld() == Addr(g_data + 0x110));
    Ptr(later + 0x40, Addr(Heap(0x40)));
    check("WORLDS.16 of two, the newer", Genau::ExtraScanGWorld() == Addr(g_data + 0x108));
    Tot::RequestPerCommand();
    check("WORLDS.17 cancelled", Genau::ExtraScanGWorld() == 0);
    Tot::ResetPerCommand();
    Objects noWorlds(Heap(0x100), { MetaClass(), cdo, other });
    noWorlds.Read();
    check("WORLDS.18 no world among the objects", Genau::ExtraScanGWorld() == 0);
    Wipe();
}

static void PropertyLookup() {
    blk("PROPERTIES - a member's offset by its name, in the class or one above it");
    ReadNames();
    for (bool f : { true, false }) {
        DynOff::bUseFProperty = f;
        const std::string mode = f ? " (4.25 and later)" : " (before)";
        uint8_t* base = Class("Base", { { "A", 0x10 }, { "Shared", 0x18 } });
        uint8_t* sub = Class("Sub", { { "B", 0x20 }, { "C", 0x28 }, { "Shared", 0x30 } }, base);
        const auto at = [&](uint8_t* c, const char* n) { return Genau::FindPropertyOffsetByName(Addr(c), n); };
        check("PROPERTIES.01 its own" + mode, at(sub, "B") == 0x20 && at(sub, "C") == 0x28);
        check("PROPERTIES.02 one above" + mode, at(sub, "A") == 0x10);
        check("PROPERTIES.03 its own before the one above" + mode, at(sub, "Shared") == 0x30 && at(base, "Shared") == 0x18);
        check("PROPERTIES.04 none" + mode, at(sub, "D") == -1 && at(base, "B") == -1 && Genau::FindPropertyOffsetByName(0, "A") == -1);
        Ptr(base + DynOff::USTRUCT_SUPER, Addr(base));
        check("PROPERTIES.05 a class above itself ends the search" + mode, at(sub, "D") == -1);
    }
    DynOff::bUseFProperty = true;

    uint8_t* const cStruct = Class("ScriptStruct");
    uint8_t* const guid = Obj(cStruct, "Guid");
    Objects array(Heap(0x100), { MetaClass(), Obj(Class("Actor"), "Guid"), nullptr, Obj(cStruct, "Vector"), guid });
    array.Read();
    check("PROPERTIES.06 a struct by its name, not another object of that name", Genau::FindStructByName("Guid") == Addr(guid) && Genau::FindStructByName("Rotator") == 0);
}

static void Engine() {
    blk("ENGINE - the engine object, its slot, and the world its viewport shows");
    Wipe();
    ReadNames();
    uint8_t* const cViewport = Class("GameViewportClient", { { "World", 0x78 } });
    uint8_t* const cHidden = Class("ViewportOfAGame", {}, nullptr, 0x90);   // its world is not a reflected member
    uint8_t* const cWorld = Class("World");
    uint8_t* const world = Obj(cWorld, "Map");
    uint8_t* const viewport = Obj(cViewport, "Viewport");
    Ptr(viewport + 0x78, Addr(world));
    uint8_t* const cEngine = Class("Engine", { { "GameViewport", 0x50 } });
    uint8_t* const cGame = Class("MyGameEngine", { { "GameInstance", 0x60 } }, cEngine);
    uint8_t* const engine = Obj(cGame, "TheEngine");
    uint8_t* const cdo = Obj(cGame, "Default__MyGameEngine");
    Ptr(cdo + 0x50, Addr(viewport));
    Genau::s_gengineSlot = 0;

    Aura::Init(0);
    check("ENGINE.01 no objects", Genau::RecoverGWorldViaEngine() == 0 && Genau::FindGameEngine().engineAddr == 0);
    Objects array(Heap(0x100), { MetaClass(), nullptr, world, viewport, cdo, engine });
    array.Read();
    check("ENGINE.02 an engine with no viewport yet is not the live one", Genau::RecoverGWorldViaEngine() == 0 && Genau::FindGameEngine().engineAddr == 0);
    Ptr(engine + 0x50, 0x1234);
    check("ENGINE.03 a small number is no viewport", Genau::FindGameEngine().engineAddr == 0);
    Ptr(engine + 0x50, Addr(viewport));
    Genau::GameEngineInfo info = Genau::FindGameEngine();
    check("ENGINE.04 the live one, by its member and not its class's name", info.engineAddr == Addr(engine) && info.classAddr == Addr(cGame)
          && info.className == "MyGameEngine" && info.gameViewportOk && !info.gameInstanceOk, info.className);
    Ptr(engine + 0x60, 0x1234);
    check("ENGINE.05 a small number is no game instance", !Genau::FindGameEngine().gameInstanceOk);
    Ptr(engine + 0x60, Addr(Heap(0x40)));
    check("ENGINE.06 its game instance", Genau::FindGameEngine().gameInstanceOk);
    check("ENGINE.07 the world its viewport shows", Genau::RecoverGWorldViaEngine() == Addr(viewport + 0x78));

    // A viewport that does not say where its world is.
    uint8_t* const hidden = Obj(cHidden, "Viewport");
    Ptr(hidden + 0x40, Addr(viewport));
    Ptr(hidden + 0x48, 0x1234);
    Ptr(engine + 0x50, Addr(hidden));
    check("ENGINE.08 none in it", Genau::RecoverGWorldViaEngine() == 0);
    Ptr(hidden + 0x90, Addr(world));
    check("ENGINE.09 one past its end is not its", Genau::RecoverGWorldViaEngine() == 0);
    Ptr(hidden + 0x88, Addr(world));
    check("ENGINE.10 its last member", Genau::RecoverGWorldViaEngine() == Addr(hidden + 0x88));
    for (int32_t size : { 0, -1, 0x4001 }) {
        I32(cHidden + DynOff::USTRUCT_PROPSSIZE, size);
        check("ENGINE.11 a class that does not say how large it is", Genau::RecoverGWorldViaEngine() == Addr(hidden + 0x88), std::to_string(size));
    }
    Ptr(viewport + 0x78, 0);
    Ptr(viewport + 0x80, Addr(world));
    Ptr(engine + 0x50, Addr(viewport));
    check("ENGINE.12 the member holds no world: another place in it does", Genau::RecoverGWorldViaEngine() == Addr(viewport + 0x80));
    Ptr(viewport + 0x78, Addr(world));

    // The slot: one read away, whatever the object array holds.
    uint8_t* const slot = g_data + 0x100;
    uint8_t* const second = Obj(cGame, "Another");
    Ptr(second + 0x50, Addr(hidden));
    Ptr(slot, Addr(second));
    Genau::s_gengineSlot = Addr(slot);
    check("ENGINE.13 the slot's engine before the first in the array", Genau::FindGameEngine().engineAddr == Addr(second)
          && Genau::RecoverGWorldViaEngine() == Addr(hidden + 0x88));
    for (uintptr_t v : { uintptr_t{ 0 }, uintptr_t{ 0x1234 }, Addr(world), Addr(Heap(0x100)) }) {
        Ptr(slot, v);
        check("ENGINE.14 a slot with no engine in it: the array", Genau::FindGameEngine().engineAddr == Addr(engine), Hex(v));
    }
    uint8_t* const early = Obj(cGame, "Early");
    Ptr(slot, Addr(early));
    check("ENGINE.15 a slot whose engine has no viewport yet: the array", Genau::FindGameEngine().engineAddr == Addr(engine));
    Genau::s_gengineSlot = 0;

    // What may be that slot.
    const auto held = [&](uintptr_t v) { Ptr(slot, v); return Genau::ValidateGEngineSlot(Addr(slot)); };
    check("ENGINE.16 an engine, with a viewport or not yet", held(Addr(engine)) && held(Addr(early)));
    check("ENGINE.17 another object, nothing, a small number", !held(Addr(world)) && !held(0) && !held(0x1234) && !Genau::ValidateGEngineSlot(0) && !Genau::ValidateGEngineSlot(0x10000));
    uint8_t* const bare = Heap(0x100);
    Ptr(bare + Grimoire::OFF_UOBJECT_CLASS, Addr(cGame));
    check("ENGINE.18 with no table of functions", !held(Addr(bare)));
    Ptr(bare, Addr(kVtable));
    check("ENGINE.19 (the control)", held(Addr(bare)));
    Ptr(bare + Grimoire::OFF_UOBJECT_CLASS, 0);
    check("ENGINE.20 with no class", !held(Addr(bare)));
    Ptr(bare + Grimoire::OFF_UOBJECT_CLASS, 0x1234);
    check("ENGINE.21 with a small number for one", !held(Addr(bare)));

    // It is asked for what a class declares, so it is looked for only once that can be read.
    const AobSignature& row = ROW(GENGINE_PATTERNS, RipDirect);
    Plant(row, g_code + 0x40, Addr(slot));
    Ptr(slot, Addr(engine));
    Genau::SetModuleAnchor(0);
    const bool was = DynOff::bOffsetsProbeRan;
    Genau::EnginePointers out;
    DynOff::bOffsetsProbeRan = false;
    check("ENGINE.22 before the offsets are known", Genau::FindGEngineSlot() == 0 && !strcmp(Genau::s_gengineMethod, "deferred"));
    check("ENGINE.23 they never were", Genau::ResolveGEngineDeferred(out) == 0 && !out.GEngine && !strcmp(out.gengineMethod, "not_found"), out.gengineMethod);
    DynOff::bOffsetsProbeRan = true;
    check("ENGINE.24 afterwards", Genau::ResolveGEngineDeferred(out) == Addr(slot) && out.GEngine == Addr(slot) && !strcmp(out.gengineMethod, "aob")
          && out.gengineAob == row.pattern && Genau::s_gengineSlot == Addr(slot), out.gengineMethod);
    std::memset(g_code, 0xCC, sizeof kCode);
    check("ENGINE.25 once found it is kept", Genau::ResolveGEngineDeferred(out) == Addr(slot));
    out = {};
    check("ENGINE.26 none", Genau::ResolveGEngineDeferred(out) == 0 && !strcmp(out.gengineMethod, "not_found") && !Genau::s_gengineSlot && !out.gengineAob);
    DynOff::bOffsetsProbeRan = was;
    Wipe();
}

static void Sparse() {
    blk("SPARSE - the sparse delegates' map: found once, and a scan that was cancelled is made again");
    Wipe();
    uint8_t* const at = g_data + 0x100;
    const auto reset = [] { Genau::s_sparseDelegatesScanned = false; Genau::s_sparseDelegatesCache = 0; };
    const auto map = [&](int32_t num, int32_t most, int32_t bits, uint8_t* elements) {
        Ptr(at, Addr(elements));
        I32(at + 8, num);
        I32(at + 0xC, most);
        I32(at + 0x2C, bits);
        return Genau::ValidateSparseDelegates(Addr(at));
    };
    uint8_t* const el = Heap(0x60 * 40);
    uint8_t* const o = Obj(MetaClass(), "Key");
    check("SPARSE.01 an empty one", map(0, 0, 0x80, nullptr) && map(0, Grimoire::SANITY_MAX_CONTAINER_CAPACITY, Grimoire::SANITY_MAX_SPARSE_BITS, nullptr) && map(3, 4, 0x80, nullptr));
    check("SPARSE.02 sizes no map has", !map(0, -1, 0x80, nullptr) && !map(0, Grimoire::SANITY_MAX_CONTAINER_CAPACITY + 1, 0x80, nullptr)
          && !map(0, 0, -1, nullptr) && !map(0, 0, Grimoire::SANITY_MAX_SPARSE_BITS + 1, nullptr) && !map(Grimoire::SANITY_MAX_CONTAINER_NUM + 1, 4, 0x80, el));
    check("SPARSE.03 elements with no object for a key", !map(3, 4, 0x80, el));
    Ptr(el + 0x60 * 2, Addr(o));
    check("SPARSE.04 one that is", map(3, 4, 0x80, el) && !map(2, 4, 0x80, el));
    Ptr(el + 0x60 * 2, 0);
    Ptr(el + 0x60 * 31, Addr(o));
    check("SPARSE.05 within the first 32", map(40, 64, 0x80, el) && !map(31, 64, 0x80, el));
    Ptr(el + 0x60 * 31, 0);
    Ptr(el + 0x60 * 32, Addr(o));
    check("SPARSE.06 and not after them", !map(40, 64, 0x80, el));
    check("SPARSE.07 nowhere", !Genau::ValidateSparseDelegates(0) && !Genau::ValidateSparseDelegates(0x10000));

    (void)map(0, 0, 0x80, nullptr);
    reset();
    Tot::RequestPerCommand();
    check("SPARSE.08 cancelled", Genau::FindSparseDelegateStorage() == 0 && Genau::s_sparseReport.cancelled && !Genau::s_sparseDelegatesScanned);
    Tot::ResetPerCommand();
    const AobSignature& row = ROW(SPARSE_PATTERNS, RipDirect);
    Plant(row, g_code + 0x40, Addr(at));
    Genau::SetModuleAnchor(0);
    check("SPARSE.09 the next one finds it", Genau::FindSparseDelegateStorage() == Addr(at) && !strcmp(Genau::s_sparseDelegatesMethod, "aob") && Genau::s_sparseDelegatesScanned);
    std::memset(g_code, 0xCC, sizeof kCode);
    check("SPARSE.10 and it is not looked for again", Genau::FindSparseDelegateStorage() == Addr(at));
    reset();
    check("SPARSE.11 none", Genau::FindSparseDelegateStorage() == 0 && !strcmp(Genau::s_sparseDelegatesMethod, "not_found") && Genau::s_sparseDelegatesScanned);
    reset();
    Wipe();
}

// ── who made the game, and with which engine ────────────────────────────────────────────────────────────────────

static std::wstring Res(const char* name) { return BesideMe((L"verres_" + std::wstring(name, name + strlen(name)) + L".dll").c_str()).wstring(); }

static void Version() {
    blk("VERSION - who publishes the game, how old its engine is, and what an unknown version is taken for");
    const auto publisher = [](const std::wstring& exe) { g_exePath = exe; const auto* p = Genau::DetectPublisherFromPE(); g_exePath.clear(); return p; };
    g_log.clear();
    const Genau::PublisherEntry* square = publisher(Res("publisher_in_copyright"));
    check("VERSION.01 by the copyright, in any case", square && !strcmp(square->thumbprint, "SQUARE_ENIX") && Said("Copyright='(C) 2020 Square Enix Co., Ltd.', Company='-'") == 1);
    check("VERSION.02 by the company", publisher(Res("publisher_in_company")) == square && Said("Company='SQUARE ENIX'") == 1);
    check("VERSION.03 another", !publisher(Res("copyright_2014")) && Said("no thumbprint match (Copyright='Copyright 1998-2014 Epic Games, Inc. Parts of 1920, 20XX', Company='A Studio')") == 1);
    check("VERSION.04 none given", !publisher(Res("game_only")) && Said("no thumbprint match") == 1);
    check("VERSION.05 no such file", !publisher(L"C:\\no\\such.exe"));

    const auto old = [](const char* n) { return Genau::HasPreUE4EpicCopyright(Res(n).c_str()); };
    check("VERSION.06 the engine's copyright, its newest year 2012", old("publisher_in_company"));
    check("VERSION.07 ... 2014, though 1998 and 1920 are there too", !old("copyright_2014"));
    check("VERSION.08 ... with no year", !old("copyright_no_year"));
    check("VERSION.09 somebody else's of 2012, none, no file", !old("copyright_2012_other") && !old("game_only") && !Genau::HasPreUE4EpicCopyright(L"C:\\no\\such.exe"));

    // The marks of the engine before this one: any two of four.
    struct Image {
        std::vector<uint8_t> b = std::vector<uint8_t>(0x4000, 0);
        Image& Text(size_t at, const char* s, bool wide = false) { for (; *s; ++s, at += wide ? 2 : 1) b[at] = static_cast<uint8_t>(*s); return *this; }
    };
    const auto marks = [](const Image& i, const wchar_t* exe = L"") { return Genau::CountPreUE4Markers(exe, Addr(i.b.data()), i.b.size()); };
    check("VERSION.10 none", marks(Image()) == 0 && Genau::CountPreUE4Markers(L"", 0, 0x1000) == 0 && Genau::CountPreUE4Markers(L"", 0x10000, 0) == 0);
    check("VERSION.11 each once", marks(Image().Text(0x10, "UnrealEngine3")) == 1 && marks(Image().Text(0x10, "SeqAct_")) == 1 && marks(Image().Text(0x10, "PhysXLoader64")) == 1
          && marks(Image().Text(0x10, "UnrealEngine3").Text(0x100, "UnrealEngine3").Text(0x200, "UnrealEngine3", true)) == 1);
    check("VERSION.12 in wide letters, the library's name excepted", marks(Image().Text(0x10, "UnrealEngine3", true)) == 1 && marks(Image().Text(0x10, "SeqAct_", true)) == 1
          && marks(Image().Text(0x10, "PhysXLoader64", true)) == 0);
    check("VERSION.13 at the very end, and not cut off by it", marks(Image().Text(0x4000 - 7, "SeqAct_")) == 1 && marks(Image().Text(0x4000 - 6, "SeqAct")) == 0);
    const Image three = Image().Text(0x10, "UnrealEngine3").Text(0x40, "SeqAct_").Text(0x80, "PhysXLoader64");
    check("VERSION.14 all four", marks(three) == 3 && marks(three, Res("publisher_in_company").c_str()) == 4);

    const auto detect = [](const Image& i, const std::wstring& exe = L"") { return Genau::DetectVersionDetailed(exe.c_str(), Addr(i.b.data()), i.b.size()); };
    Genau::VersionScanResult r = detect(Image().Text(0x10, "UnrealEngine3").Text(0x40, "SeqAct_"));
    check("VERSION.15 two marks: that engine, and surely", r.version == Grimoire::PRE_UE4_SENTINEL_VERSION && r.tier == 1 && r.preUE4);
    r = detect(Image().Text(0x10, "UnrealEngine3"));
    check("VERSION.16 one says nothing", !r.version && !r.tier && !r.preUE4);
    r = detect(Image().Text(0x10, "UnrealEngine3"), Res("publisher_in_company"));
    check("VERSION.17 one and an old copyright", r.preUE4);
    r = detect(Image().Text(0x10, "UnrealEngine3").Text(0x40, "SeqAct_").Text(0x100, "++UE4+Release-4.27"));
    check("VERSION.18 never against this engine's own tag", r.version == 427 && r.tier == 1 && !r.preUE4, std::to_string(r.version));
    r = detect(Image().Text(0x101, "++UE5+Release-5.4", true));
    check("VERSION.19 the tag in wide letters", r.version == 504 && r.tier == 1);
    r = detect(Image().Text(0x100, "++ue4+ue4_main+4.27"));
    check("VERSION.20 a licensee's branch", r.version == 427 && r.tier == 1);
    r = detect(Image().Text(0x100, "5.5.0").Text(0x120, "Unreal").Text(0x1000, "UE4 Release-4.27.2"));
    check("VERSION.21 a number beside Release before one beside the engine's name", r.version == 427 && r.tier == 2, std::to_string(r.version) + " " + std::to_string(r.tier));
    r = detect(Image().Text(0x1000, "Release-4.27.2"));
    check("VERSION.25 a release of nobody knows what says nothing", !r.version && !r.tier);
    g_log.clear();
    r = detect(Image().Text(0x100, "5.5.0").Text(0x120, "Unreal"));
    check("VERSION.22 the latter is a guess", r.version == 505 && r.tier == 3 && Said("Tier 3 (low confidence) -> 505") == 1);
    r = Genau::DetectVersionDetailed(L"", 0, 0);
    check("VERSION.23 no image", !r.version && !r.tier);

    // What the version is taken for.
    const auto settle = [](uint32_t v, int tier, const Genau::PublisherEntry* p) {
        Genau::EnginePointers o;
        o.bUserOverride = true;
        Genau::VersionScanResult d;
        d.version = v;
        d.tier = tier;
        Genau::SettleDetectedVersion(o, d, p);
        return std::to_string(o.UEVersion) + (o.bVersionDetected ? " found" : "") + (o.bLowConfidence ? " unsure" : "") + (o.bUserOverride ? " override" : "");
    };
    const auto is = [&](const char* label, const std::string& got, const char* want) { check(std::string("VERSION.24 ") + label, got == want, got); };
    is("found", settle(427, 1, nullptr), "427 found");
    is("found beside Release", settle(427, 2, nullptr), "427 found");
    is("a guess", settle(505, 3, nullptr), "505 found unsure");
    is("nothing", settle(0, 0, nullptr), "504 unsure");
    is("nothing, from a publisher known for it", settle(0, 0, square), "427 unsure");
    is("a publisher known for wrong versions", settle(505, 1, square), "505 found unsure");
    is("... at the oldest that is read", settle(Grimoire::MIN_SUPPORTED_UE_VERSION, 1, square), "411 found unsure");
    is("... but not where the version is a refusal", settle(410, 1, square), "410 found");
}

// ── the whole scan ──────────────────────────────────────────────────────────────────────────────────────────────

struct Game {
    uint8_t* const objects = g_data + 0x400;
    uint8_t* const names = g_data + 0x500;
    uint8_t* const worldSlot = g_data + 0x600;
    uint8_t* const sparse = g_data + 0x700;
    const AobSignature& rObjects = ROW(GOBJECTS_PATTERNS, RipBoth);
    const AobSignature& rNames = ROW(GNAMES_PATTERNS, RipBoth);
    const AobSignature& rWorld = ROW(GWORLD_PATTERNS, RipBoth);
    const AobSignature& rSparse = ROW(SPARSE_PATTERNS, RipDirect);
    std::vector<std::pair<int, std::string>> steps;
    Genau::EnginePointers out;

    Game() {
        Wipe();
        const Objects array(objects, SomeObjects());
        NamePool pool(names);
        Ptr(worldSlot, Addr(Obj(Class("World"), "Map")));
        I32(sparse + 0x2C, 0x80);
        Plant(rObjects, g_code + 0x100, Addr(objects));
        Plant(rNames, g_code + 0x200, Addr(names));
        Plant(rWorld, g_code + 0x300, Addr(worldSlot));
        Plant(rSparse, g_code + 0x400, Addr(sparse));
        g_hints = {};
        g_exePath.clear();
        Again();
        DynOff::bOffsetsProbeRan = false;
    }
    void Again() {
        Genau::s_sparseDelegatesScanned = false;
        Genau::s_sparseDelegatesCache = 0;
        Genau::s_sparseReport = Genau::ScanReport{};
        g_saved.clear();
        g_log.clear();
        g_timeoutSet = 0;
        steps.clear();
        out = {};
    }
    bool Run() { return Genau::FindAll(out, [this](int p, const char* what) { steps.emplace_back(p, what); }); }
    std::string Version() const {
        return std::to_string(out.UEVersion) + (out.bVersionDetected ? " found" : "") + (out.bLowConfidence ? " unsure" : "") + (out.bUserOverride ? " override" : "")
             + (out.bVersionTooOld ? " too old" : "");
    }
};

static void Everything() {
    blk("EVERYTHING - one scan of a game: what is published, and what is kept for the next");
    Game g;
    g_exePath = Res("game_fixed405_buildstring_415");
    check("EVERYTHING.01 a game with everything", g.Run() && g.out.GObjects == Addr(g.objects) && g.out.GNames == Addr(g.names) && g.out.GWorld == Addr(g.worldSlot)
          && !g.out.SparseDelegates && !g.out.bScanCancelled && !g.out.bUObjectHeadShifted, Hex(g.out.GObjects) + " " + Hex(g.out.GNames) + " " + Hex(g.out.GWorld));
    check("EVERYTHING.02 how each was found", !strcmp(g.out.gobjectsMethod, "aob") && !strcmp(g.out.gnamesMethod, "aob") && !strcmp(g.out.gworldMethod, "aob")
          && !strcmp(g.out.gengineMethod, "deferred") && !strcmp(g.out.sparseDelegatesMethod, "not_found")
          && g.out.gobjectsPatternId == g.rObjects.id && g.out.gnamesPatternId == g.rNames.id && g.out.gworldPatternId == g.rWorld.id && !g.out.sparseDelegatesPatternId);
    check("EVERYTHING.03 where", g.out.gobjectsScanAddr == Addr(g_code + 0x100) && g.out.gnamesScanAddr == Addr(g_code + 0x200) && g.out.gworldScanAddr == Addr(g_code + 0x300));
    check("EVERYTHING.04 for Cheat Engine", g.out.gworldAob == g.rWorld.pattern && g.out.gworldAobPos == g.rWorld.instrOffset + g.rWorld.opcodeLen
          && g.out.gworldAobLen == g.rWorld.instrOffset + g.rWorld.totalLen && !g.out.gworldExport && !g.out.gobjectsExport && !g.out.gobjectsAdjustment && !g.out.gnamesAdjustment);
    check("EVERYTHING.05 how many patterns were tried", g.out.gobjectsPatternsTried > 0 && g.out.gobjectsPatternsHit > 0 && g.out.gnamesPatternsTried > 0
          && g.out.gnamesPatternsHit > 0 && g.out.gworldPatternsTried > 0 && g.out.gworldPatternsHit > 0);
    check("EVERYTHING.06 the version, from the exe", g.Version() == "415 found", g.Version());
    check("EVERYTHING.07 kept under this build of the game, with its exe's name", g_saved.size() == 1 && g_saved[0].hash == g.out.peHash && g_saved[0].hash.size() == 16
          && g_saved[0].game == "verres_game_fixed405_buildstring_415.dll" && g_saved[0].ptrs.GObjects == g.out.GObjects, g_saved.empty() ? "none" : g_saved[0].game);
    check("EVERYTHING.08 the progress only goes forward", g.steps.size() >= 5 && g.steps.front().first == 1
          && std::is_sorted(g.steps.begin(), g.steps.end(), [](const auto& a, const auto& b) { return a.first < b.first; }));
    check("EVERYTHING.09 no one need watch it", Genau::FindAll(g.out, nullptr));

    // What an earlier launch left.
    g.Again();
    g_exePath.clear();
    g_hints.ueVersion = 505;
    g_hints.hasVersionHint = g_hints.versionDetected = true;
    g_hints.versionDetectRev = Genau::kVersionDetectLogicRev;
    g_hints.gobjectsPatternId = g.rObjects.id;
    g_hints.gnamesPatternId = g.rNames.id;
    g_hints.gworldPatternId = g.rWorld.id;
    g_hints.invokeTimeoutMs = 9000;
    g_hints.hasInvokeTimeoutOverride = true;
    check("EVERYTHING.10 the version it found", g.Run() && g.Version() == "505 found" && Said("skipped DetectVersion") == 1, g.Version());
    check("EVERYTHING.11 its patterns first", Said("Hint HIT") == 3 && g.out.gobjectsPatternsTried == 1 && g.out.gnamesPatternsTried == 1 && g.out.gworldPatternsTried == 1);
    check("EVERYTHING.12 the game's own invoke timeout", g_timeoutSet == 9000);
    check("EVERYTHING.13 a version with sparse delegates looks for them", g.out.SparseDelegates == Addr(g.sparse) && !strcmp(g.out.sparseDelegatesMethod, "aob")
          && g.out.sparseDelegatesPatternId == g.rSparse.id && g.out.sparseDelegatesScanAddr == Addr(g_code + 0x400));
    g.Again();
    g_hints.lowConfidence = true;
    g_hints.versionDetected = false;
    g_hints.hasInvokeTimeoutOverride = false;
    check("EVERYTHING.14 and how sure it was", g.Run() && g.Version() == "505 unsure" && g_timeoutSet == 0, g.Version());
    g.Again();
    g_hints.lowConfidence = false;
    g_hints.versionDetected = true;
    g_exePath = Res("publisher_in_copyright");
    check("EVERYTHING.15 a publisher known for wrong versions", g.Run() && g.Version() == "505 found unsure" && !strcmp(g.out.publisherThumbprint, "SQUARE_ENIX"), g.Version());
    g.Again();
    g_exePath = Res("game_fixed405_buildstring_415");
    g_hints.versionDetectRev = Genau::kVersionDetectLogicRev - 1;
    check("EVERYTHING.16 a version found by older rules is looked for again", g.Run() && g.Version() == "415 found" && Said("re-detecting once") == 1, g.Version());
    g.Again();
    g_hints.hasUserOverride = true;
    g_hints.userOverrideVersion = 427;
    g_hints.versionDetectRev = Genau::kVersionDetectLogicRev;
    check("EVERYTHING.17 the user's own word before either", g.Run() && g.Version() == "427 found override", g.Version());

    // A version that is not read is not scanned.
    g.Again();
    g_hints = {};
    g_exePath = Res("b25c_corroborated");
    check("EVERYTHING.18 too old: nothing is looked for, nothing kept", g.Run() && g.Version() == "410 found too old" && !g.out.GObjects && g_saved.empty()
          && Said("is older than the minimum supported") == 1 && g.steps.size() == 1, g.Version());
    g.Again();
    g_hints.hasVersionHint = g_hints.versionDetected = true;
    g_hints.versionDetectRev = Genau::kVersionDetectLogicRev;
    g_hints.ueVersion = Grimoire::PRE_UE4_SENTINEL_VERSION;
    check("EVERYTHING.19 the engine before this one", g.Run() && g.out.bVersionTooOld && Said("PRE-UE4 engine") == 1 && g_saved.empty(), g.Version());
    g.Again();
    g_hints.hasUserOverride = true;
    g_hints.userOverrideVersion = 410;
    check("EVERYTHING.20 unless the user says so", g.Run() && !g.out.bVersionTooOld && g.out.GObjects, g.Version());

    // What the names say about the version.
    const auto with = [&](uint32_t v) { g.Again(); g_hints = {}; g_hints.hasUserOverride = true; g_hints.userOverrideVersion = v; g_exePath.clear(); };
    std::memset(g.names, 0, 0x40);
    NameArray(g.names, 0x10, { "None", "ByteProperty", "IntProperty" });
    with(505);
    check("EVERYTHING.21 the older kind of names: an engine before 4.23", g.Run() && g.out.bUE4NameArray && g.out.UEVersion == 422 && g.out.ue4StringOffset == 0x10, g.Version());
    with(419);
    check("EVERYTHING.22 one that already says so stands", g.Run() && g.out.UEVersion == 419, g.Version());
    std::memset(g.names, 0, 0x40);
    { NamePool hashed(g.names, 0x10, 4); }
    with(500);
    check("EVERYTHING.23 names with a hash before them: 4.26", g.Run() && g.out.fnameEntryHeaderOffset == 4 && g.out.UEVersion == 426, g.Version());
    with(425);
    check("EVERYTHING.24 and here too", g.Run() && g.out.UEVersion == 425, g.Version());

    // Given up by the client.
    with(505);
    Tot::RequestPerCommand();
    check("EVERYTHING.25 cancelled: nothing is kept", g.Run() && g.out.bScanCancelled && g_saved.empty() && Said("NOT writing the hint cache") == 1);
    Tot::ResetPerCommand();
    check("EVERYTHING.26 (the sparse delegates' scan was, too)", Genau::s_sparseReport.cancelled);
    g_saved.clear();
    g_hints.userOverrideVersion = 419;
    check("EVERYTHING.27 a later scan that does not look for those is complete", g.Run() && !g.out.bScanCancelled && g_saved.size() == 1);
    with(505);
    check("EVERYTHING.28 (they are found)", g.Run() && g.out.SparseDelegates && g.out.sparseDelegatesPatternId);
    g.out = {};
    g_hints.userOverrideVersion = 419;
    check("EVERYTHING.29 and nothing is said of them where they are not looked for", g.Run() && !g.out.SparseDelegates && !g.out.sparseDelegatesPatternId && !g.out.sparseDelegatesScanAddr);

    // Nothing to be found; and an object array whose objects are laid out as no engine lays them out.
    Aura::Init(0);
    std::memset(g_code, 0xCC, sizeof kCode);
    std::memset(g_data, 0, sizeof g_data);
    with(505);
    check("EVERYTHING.30 nothing", g.Run() && !g.out.GObjects && !g.out.GNames && !g.out.GWorld
          && !g.out.bUObjectHeadShifted && !strcmp(g.out.gobjectsMethod, "not_found") && g_saved.size() == 1, Hex(g.out.GObjects));
    Objects odd(g.objects, {});
    for (int i = 0; i < 4; ++i) {
        uint8_t* o = Heap(0x40);
        Ptr(o + 0x18, Addr(o));
        odd.Set(i, o);
    }
    Plant(g.rObjects, g_code + 0x100, Addr(g.objects));
    with(505);
    check("EVERYTHING.31 found and refused is not the same as not found", g.Run() && !g.out.GObjects && g.out.bUObjectHeadShifted && Said("GObjects REFUSED, not missing") == 1, Hex(g.out.GObjects));
    g_hints = {};
    g_exePath.clear();
    Wipe();
}

// The world's instruction names a slot whose value is the pointer: what Cheat Engine would compute is another address.
static void Published() {
    blk("PUBLISHED - what Cheat Engine is given for the world pointer, and what is kept from it");
    Game g;
    g_hints.hasUserOverride = true;
    g_hints.userOverrideVersion = 419;
    uint8_t* const cell = g_data + 0x680;
    std::memset(g_code + 0x300, 0xCC, 0x100);
    Ptr(cell, Addr(g.worldSlot));
    Plant(g.rWorld, g_code + 0x300, Addr(cell));
    check("PUBLISHED.01 one read further on: the address is right, the pattern is kept back", g.Run() && g.out.GWorld == Addr(g.worldSlot) && !g.out.gworldAob
          && !g.out.gworldAobPos && Said("[GWorld] " + std::string(g.rWorld.id) + " resolved") == 1, Hex(g.out.GWorld));
    {
        Module engine(BesideMe(kEngineDll).wstring());
        std::memset(g_code, 0xCC, sizeof kCode);
        uint8_t* const objects = reinterpret_cast<uint8_t*>(::GetProcAddress(engine.h, Sig::EXPORT_GOBJECTARRAY));
        uint8_t* const world = reinterpret_cast<uint8_t*>(::GetProcAddress(engine.h, Sig::EXPORT_GWORLD));
        const Objects array(objects, SomeObjects());
        NamePool pool(engine.data);
        Ptr(world, Addr(Obj(Class("World"), "Map")));
        g.Again();
        check("PUBLISHED.02 a modular build, by its exported names", g.Run() && g.out.GObjects == Addr(objects) && g.out.GWorld == Addr(world) && g.out.GNames == Addr(engine.data)
              && !strcmp(g.out.gobjectsMethod, "symbol") && !strcmp(g.out.gworldMethod, "symbol") && !strcmp(g.out.gnamesMethod, "symbol_call_follow"),
              Hex(g.out.GObjects) + " " + Hex(g.out.GWorld) + " " + Hex(g.out.GNames));
        check("PUBLISHED.03 whose names are what Cheat Engine is given", g.out.gobjectsExport && !strcmp(g.out.gobjectsExport, Sig::EXPORT_GOBJECTARRAY)
              && g.out.gworldExport && !strcmp(g.out.gworldExport, Sig::EXPORT_GWORLD) && !g.out.gworldAob && Said("withholding") == 0);
    }
    g_hints = {};
    Wipe();
}

// ── where the engine keeps its members ──────────────────────────────────────────────────────────────────────────

// One build's layout, as its headers give it. What the probe answers is compared with these numbers.
struct Layout {
    const char* name;
    uint32_t version;            // the engine's own; a run may be told another
    bool fproperty;
    bool preserving;             // case-preserving names: 12 bytes, so Outer and what follows it sit 8 later
    int number;                  // FName::Number
    int fieldNext, super;        // UField::Next, UStruct::SuperStruct; the rest of the head follows it
    int classNameAt, next, nameAt;   // FFieldClass::Name, FField::Next, FField::Name
    bool tagged;                 // FField's Owner is 8 bytes, its low bit saying what it is
    int elem, offset, sub;       // ElementSize, Offset_Internal, and where a kind of property begins
    int Outer() const { return preserving ? 0x28 : 0x20; }
    int Children() const { return super + 8; }
    int Props() const { return super + (fproperty ? 0x10 : 8); }   // the head of the property chain
    int Size() const { return Props() + 8; }
};
static const Layout k411   = { "4.11", 411, false, false, 4, 0x28, 0x30, 0, 0, 0, false, 0x34, 0x50, 0x78 };
static const Layout k418   = { "4.18", 418, false, false, 4, 0x28, 0x30, 0, 0, 0, false, 0x34, 0x44, 0x70 };
static const Layout k423   = { "4.23", 423, false, false, 4, 0x28, 0x40, 0, 0, 0, false, 0x34, 0x44, 0x70 };
static const Layout k423s  = { "4.23 with stats", 423, false, false, 4, 0x30, 0x48, 0, 0, 0, false, 0x3C, 0x4C, 0x78 };
static const Layout k423p  = { "4.23 case-preserving", 423, false, true, 8, 0x30, 0x48, 0, 0, 0, false, 0x3C, 0x4C, 0x80 };
static const Layout k418x  = { "4.18, 0x10 more in every object", 418, false, false, 4, 0x38, 0x40, 0, 0, 0, false, 0x44, 0x54, 0x80 };
static const Layout k425   = { "4.25", 425, true, false, 4, 0x28, 0x40, 0, 0x20, 0x28, false, 0x3C, 0x4C, 0x78 };
static const Layout k425x  = { "4.25, 8 more in every object", 425, true, false, 4, 0x30, 0x48, 0, 0x20, 0x28, false, 0x3C, 0x4C, 0x78 };
static const Layout k427p  = { "4.27 case-preserving", 427, true, true, 8, 0x30, 0x48, 0, 0x20, 0x28, false, 0x3C, 0x4C, 0x80 };
static const Layout k502   = { "5.2", 502, true, false, 4, 0x28, 0x40, 0, 0x20, 0x28, false, 0x3C, 0x4C, 0x78 };
static const Layout k503   = { "5.3", 503, true, false, 4, 0x28, 0x40, 0, 0x18, 0x20, true, 0x34, 0x44, 0x70 };
static const Layout k504p  = { "5.4 case-preserving", 504, true, true, 4, 0x30, 0x48, 0, 0x18, 0x20, true, 0x34, 0x44, 0x78 };
static const Layout k507e  = { "5.7 with editor data", 507, true, false, 4, 0x28, 0x40, 0, 0x18, 0x20, true, 0x34, 0x48, 0x78 };
static const Layout k508   = { "5.8", 508, true, false, 4, 0x28, 0x40, 8, 0x18, 0x20, true, 0x34, 0x44, 0x70 };
static const Layout* const kLayouts[] = { &k411, &k418, &k423, &k423s, &k423p, &k418x, &k425, &k425x, &k427p, &k502, &k503, &k504p, &k507e, &k508 };

// DynOff as at load.
static void FreshOffsets() {
    DynOff::bCasePreservingName = false; DynOff::FNAME_NUMBER = 4; DynOff::UOBJECT_OUTER = 0x20;
    DynOff::bUseFProperty = true; DynOff::bTaggedFFieldVariant = false; DynOff::bPropsSizeLicensee = false;
    DynOff::USTRUCT_SUPER = 0x40; DynOff::USTRUCT_CHILDREN = 0x48; DynOff::USTRUCT_CHILDPROPS = 0x50;
    DynOff::USTRUCT_PROPSSIZE = 0x58; DynOff::USTRUCT_SCRIPT = 0x60; DynOff::UFIELD_NEXT = 0x28;
    DynOff::FFIELDCLASS_NAME = 0; DynOff::FFIELD_NEXT = 0x20; DynOff::FFIELD_NAME = 0x28;
    DynOff::FPROPERTY_ELEMSIZE = 0x3C; DynOff::FPROPERTY_FLAGS = 0x40; DynOff::FPROPERTY_OFFSET = 0x4C;
    DynOff::UPROPERTY_OFFSET = 0x44; DynOff::UPROPERTY_ELEMSIZE = 0x34; DynOff::UPROPERTY_FLAGS = 0x38;
    DynOff::UPROPERTY_SUBCLASS_START = 0; DynOff::UBOOLPROP_FIELDSIZE = 0x70;
    DynOff::ApplyPropertyFamily(DynOff::PropertyFamilyAtBase(0x78));
    DynOff::bOffsetsValidated.store(false); DynOff::bOffsetsProbeRan.store(false); DynOff::g_offsetsFallbackReason = "";
}
static std::string Offsets(bool preserving, int number, int outer, bool f, bool tagged, int uf, int super, int children, int props, int size, int script,
                           int fc, int next, int name, int elem, int flags, int off, int sub, const char* why) {
    char b[320];
    snprintf(b, sizeof b, "%s number %d outer %X %s%s fieldNext %X super %X children %X props %X size %X script %X class %X next %X name %X elem %X flags %X offset %X sub %X%s%s",
             preserving ? "preserving" : "plain", number, outer, f ? "FProperty" : "UProperty", tagged ? " tagged" : "", uf, super, children, props, size, script,
             fc, next, name, elem, flags, off, sub, *why ? " -- " : "", why);
    return b;
}
static std::string Found() {   // the family is one number, or it is broken
    const int s = DynOff::FSTRUCTPROP_STRUCT;
    const bool one = DynOff::FARRAYPROP_INNER == s && DynOff::FBOOLPROP_FIELDSIZE == s && DynOff::FBYTEPROP_ENUM == s && DynOff::FENUMPROP_ENUM == s + 8;
    const bool f = DynOff::bUseFProperty;
    const bool own = f || (DynOff::UPROPERTY_SUBCLASS_START == s);
    return Offsets(DynOff::bCasePreservingName, DynOff::FNAME_NUMBER, DynOff::UOBJECT_OUTER, f, DynOff::bTaggedFFieldVariant, DynOff::UFIELD_NEXT, DynOff::USTRUCT_SUPER,
                   DynOff::USTRUCT_CHILDREN, f ? DynOff::USTRUCT_CHILDPROPS : DynOff::USTRUCT_CHILDREN, DynOff::USTRUCT_PROPSSIZE, DynOff::USTRUCT_SCRIPT,
                   f ? DynOff::FFIELDCLASS_NAME : 0, f ? DynOff::FFIELD_NEXT : 0, f ? DynOff::FFIELD_NAME : 0, f ? DynOff::FPROPERTY_ELEMSIZE : DynOff::UPROPERTY_ELEMSIZE,
                   f ? DynOff::FPROPERTY_FLAGS : DynOff::UPROPERTY_FLAGS, f ? DynOff::FPROPERTY_OFFSET : DynOff::UPROPERTY_OFFSET, one && own ? s : -1, DynOff::g_offsetsFallbackReason)
         + (DynOff::bOffsetsValidated.load() ? "" : " (not measured)") + (DynOff::bOffsetsProbeRan.load() ? "" : " (never ran)");
}
static std::string Wanted(const Layout& l) {
    return Offsets(l.preserving, l.number, l.Outer(), l.fproperty, l.tagged, l.fieldNext, l.super, l.Children(), l.Props(), l.Size(), l.Size() + 8,
                   l.classNameAt, l.next, l.nameAt, l.elem, l.elem + 4, l.offset, l.sub, "");
}

// A small engine in one layout: packages, classes, functions, and structs with the properties a probe looks for.
struct Member { const char* name; const char* type; int offset; int size; };
struct EngineOf {
    const Layout& l;
    std::vector<uint8_t*> all;
    std::map<std::string, uint8_t*> classes, fieldClasses;
    std::map<std::string, std::vector<uint8_t*>> chain;   // a struct's properties, or a class's functions, by its name
    uint8_t* package;
    uint8_t* guid = nullptr;

    explicit EngineOf(const Layout& layout, bool structs = true) : l(layout) {
        uint8_t* cls = New(nullptr, "Class", nullptr);
        Ptr(cls + Grimoire::OFF_UOBJECT_CLASS, Addr(cls));
        classes["Class"] = cls;
        package = New(Type("Package"), "/Script/CoreUObject", nullptr);
        for (auto& [n, c] : classes) Ptr(c + l.Outer(), Addr(package));
        Owner("Object", "Class", {}, 0x28, { "ExecuteUbergraph" });
        Owner("Actor", "Class", { { "Owner", "ObjectProperty", 0x40, 8 }, { "Tick", "FloatProperty", 0x48, 4 }, { "Level", "IntProperty", 0x4C, 4 },
                                  { "Tags", "ArrayProperty", 0x50, 16 }, { "Rank", "Int16Property", 0x60, 2 }, { "Kind", "ByteProperty", 0x62, 1 } }, 0x80, { "Tick", "BeginPlay", "EndPlay", "Reset" });
        Owner("Pawn", "Class", { { "Health", "IntProperty", 0x80, 4 }, { "Mana", "FloatProperty", 0x84, 4 }, { "Weapon", "ObjectProperty", 0x88, 8 }, { "Armor", "UInt32Property", 0x90, 4 } }, 0xA0, { "Jump", "Crouch", "Fire" });
        Owner("KismetSystemLibrary", "Class", {}, 0x28, { "PrintString", "Delay", "IsValid", "GetFrameCount", "QuitGame" });
        if (!structs) return;
        guid = Owner("Guid", "ScriptStruct", { { "A", "IntProperty", 0, 4 }, { "B", "IntProperty", 4, 4 }, { "C", "IntProperty", 8, 4 }, { "D", "IntProperty", 12, 4 } }, 16);
    }
    uint8_t* New(uint8_t* cls, const char* name, uint8_t* outer) {
        uint8_t* o = Heap(0x200);
        Ptr(o, Addr(kVtable));
        Ptr(o + Grimoire::OFF_UOBJECT_CLASS, Addr(cls));
        FName(o + Grimoire::OFF_UOBJECT_NAME, name);
        Ptr(o + l.Outer(), Addr(outer));
        all.push_back(o);
        return o;
    }
    void FName(uint8_t* at, const char* name) const {
        I32(at, static_cast<int32_t>(NameOf(name)));
        if (l.preserving) I32(at + (l.number == 8 ? 4 : 8), static_cast<int32_t>(NameOf(name)));
    }
    uint8_t* Type(const char* name) {
        const auto it = classes.find(name);
        if (it != classes.end()) return it->second;
        return classes[name] = New(classes["Class"], name, package);
    }
    uint8_t* FieldClass(const char* name) {
        uint8_t*& c = fieldClasses[name];
        if (!c) {
            c = Heap(0x80);
            if (l.classNameAt == 8) Ptr(c, Addr(kVtable));
            FName(c + l.classNameAt, name);
        }
        return c;
    }
    uint8_t* Owner(const char* name, const char* kind, const std::vector<Member>& members, int size, std::initializer_list<const char*> functions = {}) {
        uint8_t* s = New(Type(kind), name, package);
        if (!strcmp(kind, "Class")) classes[name] = s;
        I32(s + l.Size(), size);
        I32(s + l.Size() + 4, size < 0x20 ? 4 : 8);
        uint8_t* link = s + l.Props();
        for (const Member& m : members) {
            uint8_t* p = l.fproperty ? Heap(0x100) : New(Type(m.type), m.name, s);
            if (l.fproperty) {
                Ptr(p, Addr(kVtable));
                Ptr(p + 8, Addr(FieldClass(m.type)));
                Ptr(p + 0x10, Addr(s) | (l.tagged ? 1 : 0));
                if (!l.tagged) p[0x18] = 1;
                FName(p + l.nameAt, m.name);
            }
            I32(p + l.elem - 4, 1);
            I32(p + l.elem, m.size);
            I32(p + l.elem + 4, 0x200);
            I32(p + l.offset, m.offset);
            Ptr(link, Addr(p));
            link = p + (l.fproperty ? l.next : l.fieldNext);
            chain[name].push_back(p);
        }
        Ptr(s + l.Size() + 0x18, members.empty() ? 0 : Addr(chain[name][0]));   // PropertyLink
        if (l.fproperty) link = s + l.Children();   // a property chain of UObjects ends in the functions
        for (const char* f : functions) {
            uint8_t* fn = New(Type("Function"), f, s);
            Ptr(link, Addr(fn));
            link = fn + l.fieldNext;
            chain[std::string(name) + "()"].push_back(fn);
        }
        return s;
    }
    bool Validate(uint32_t version) const {
        Objects array(Heap(0x100), {});
        int i = 1;
        for (uint8_t* o : all) array.Set(i++, o);
        I32(array.at + 0x24, i);
        array.Read();
        g_log.clear();
        return Genau::ValidateAndFixOffsets(version);
    }
};

static void Layouts() {
    blk("LAYOUTS - every build's own offsets, whatever the version is taken for");
    for (const Layout* l : kLayouts) {
        const EngineOf e(*l);
        for (uint32_t told : { l->version, 0u, 411u, 422u, 427u, 501u, 507u }) {
            // A version before 4.25 is believed: the property chain it speaks of is looked for and nothing else is.
            if (told && told < 425 && l->fproperty) continue;
            FreshOffsets();
            const bool ok = e.Validate(told);
            std::string want = Wanted(*l);
            check(std::string("LAYOUTS ") + l->name + ", told " + std::to_string(told), ok && Found() == want, Found() + "\n        want " + want);
        }
    }
    // A second run answers for what it is given, whatever the first one was given.
    for (const Layout* first : { &k507e, &k427p, &k411, &k508 })
        for (const Layout* l : kLayouts) {
            FreshOffsets();
            std::ignore = EngineOf(*first).Validate(first->version);
            const bool ok = EngineOf(*l).Validate(l->version);
            check(std::string("LAYOUTS ") + l->name + ", after " + first->name, ok && Found() == Wanted(*l), Found() + "\n        want " + Wanted(*l));
        }
    {   // the version said of it moves from one to the other
        FreshOffsets();
        const EngineOf e(k502);
        std::ignore = e.Validate(507);
        const bool ok = e.Validate(502);
        check("LAYOUTS 5.2, told 507 and then 502", ok && Found() == Wanted(k502), Found());
    }
    FreshOffsets();
}

// A probe that finds nothing keeps the version's own number, and the run names every one it kept.
// The upper half of a pointer is a small number, and may be the number of a name: of the very name looked for.
static void PointerThatNames() {
    blk("POINTER - half of a pointer that happens to be a name's number is not where the name is");
#ifdef __SANITIZE_ADDRESS__
    printf("  not run: ASan's own memory is at the addresses this needs\n");
    return;
#else
    for (const Layout* l : { &k425, &k503, &k508 })
        for (const char* owner : { "Guid", "Vector" }) {
            FreshOffsets();
            EngineOf e(*l, !strcmp(owner, "Guid"));
            if (!e.guid) e.Owner("Vector", "ScriptStruct", { { "X", "FloatProperty", 0, 4 }, { "Y", "FloatProperty", 4, 4 }, { "Z", "FloatProperty", 8, 4 } }, 12);
            const std::vector<uint8_t*>& fields = e.chain[owner];
            uint8_t* there = nullptr;
            for (uintptr_t low = 0x10000; !there && low < 0x4000000; low += 0x10000)
                there = static_cast<uint8_t*>(VirtualAlloc(reinterpret_cast<void*>(static_cast<uintptr_t>(NameOf(e.guid ? "B" : "Y")) << 32 | low), 0x1000, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE));
            if (!there) { printf("fixture: no memory there\n"); exit(2); }
            memcpy(there, fields[1], 0x100);
            Ptr(fields[0] + l->next, Addr(there));
            const bool ok = e.Validate(l->version);
            check(std::string("POINTER ") + l->name + ", by " + owner, ok && Found() == Wanted(*l), Found() + "\n        want " + Wanted(*l));
            for (size_t i = 0; i < fields.size(); ++i) e.FName((i == 1 ? there : fields[i]) + l->nameAt, ("Other" + std::to_string(i)).c_str());
            FreshOffsets();
            std::ignore = e.Validate(l->version);
            check(std::string("POINTER ") + l->name + ", by " + owner + " whose fields have other names", DynOff::FFIELD_NAME == l->nameAt, Found());
        }
    FreshOffsets();
#endif
}

static void KeptDefaults() {
    blk("KEPT - what could not be measured is named, and is the version's own");
    struct Harm { const char* name; const char* why; std::function<void(EngineOf&)> harm; };
    const auto fields = [](EngineOf& e) -> std::vector<uint8_t*>& { return e.chain["Guid"]; };
    const auto nameAt = [](const EngineOf& e) { return e.l.fproperty ? e.l.nameAt : Grimoire::OFF_UOBJECT_NAME; };
    const auto nextAt = [](const EngineOf& e) { return e.l.fproperty ? e.l.next : e.l.fieldNext; };
    const auto odd = [&](EngineOf& e) { for (uint8_t* p : fields(e)) e.FName(p + nameAt(e), "Data"); };
    const auto alone = [&](EngineOf& e) { for (uint8_t* p : fields(e)) Ptr(p + nextAt(e), 0); };
    const auto moved = [&](EngineOf& e) { for (uint8_t* p : fields(e)) I32(p + e.l.offset, 0x40); };
    const auto sized = [&](EngineOf& e) { for (uint8_t* p : fields(e)) I32(p + e.l.elem, 5); };
    const Harm harms[] = {
        { "no properties", "childprops-probe-failed", [&](EngineOf& e) { Ptr(e.guid + e.l.Props(), 0); Ptr(e.guid + e.l.Size() + 0x18, 0); } },
        { "other names", "NAME offset-internal elemsize", odd },
        { "one property", "ffield-next offset-internal elemsize", alone },
        { "other offsets", "offset-internal", moved },
        { "other sizes", "elemsize", sized },
        { "other names and sizes", "NAME offset-internal elemsize", [&](EngineOf& e) { odd(e); sized(e); } },
        { "one property of another name", "NAME ffield-next offset-internal elemsize", [&](EngineOf& e) { odd(e); alone(e); } },
        { "one property's size", "", [&](EngineOf& e) { for (size_t i = 1; i < 4; ++i) I32(fields(e)[i] + e.l.elem, 5); } },   // one is enough behind a measured offset
        { "two offsets", "", [&](EngineOf& e) { I32(fields(e)[1] + e.l.offset, 0x40); I32(fields(e)[3] + e.l.offset, 0x40); } },
    };
    for (const Layout* l : { &k411, &k423, &k423p, &k425, &k427p, &k502, &k503, &k504p, &k508 })
        for (const Harm& h : harms) {
            FreshOffsets();
            EngineOf e(*l);
            h.harm(e);
            const bool ok = e.Validate(l->version);
            // A UObject's name needs no measuring; and a Next found at 0x20 says where the name behind it is.
            std::string why = h.why;
            if (!strcmp(h.name, "one property's size") && l->offset - l->elem != 0x10) why = "elemsize";   // behind it at another distance: not looked for
            const bool gaveUp = why == "childprops-probe-failed";
            if (why.rfind("NAME ", 0) == 0) why = (l->fproperty && !(l->next == 0x20 && why.find("ffield-next") == std::string::npos) ? "ffield-name " : "") + why.substr(5);
            std::replace(why.begin(), why.end(), ' ', '+');
            std::string want = Wanted(*l);
            // The slot of the kind's name is read off the struct's first property.
            if (gaveUp && l->classNameAt) want.replace(want.find("class 8"), 7, "class 0");
            if (gaveUp && l->fproperty) want = "";
            if (!why.empty()) want += " -- " + std::string(gaveUp ? "" : "unmeasured:") + why + " (not measured)";
            const std::string got = Found();
            check(std::string("KEPT ") + l->name + ", " + h.name, ok == !gaveUp && (gaveUp && l->fproperty ? got.find(want) != std::string::npos : got == want), got + "\n        want " + want);
        }
    {
        FreshOffsets();
        EngineOf e(k503);
        for (const char* c : { "Object", "Actor", "Pawn", "KismetSystemLibrary" }) Ptr(e.classes[c] + k503.Children(), 0);
        check("KEPT no function to step along: the default, and said", e.Validate(503) && Found() == Wanted(k503) && Said("UField::Next could not be measured") == 1, Found());
    }
    FreshOffsets();
}

// Vector instead of Guid: the same answers, of a build whose vectors are floats.
static void ByVector() {
    blk("BYVECTOR - Vector answers where Guid is not there");
    for (const Layout* l : kLayouts) {
        FreshOffsets();
        EngineOf e(*l, false);
        e.Owner("Vector", "ScriptStruct", { { "X", "FloatProperty", 0, 4 }, { "Y", "FloatProperty", 4, 4 }, { "Z", "FloatProperty", 8, 4 } }, 12);
        const bool ok = e.Validate(l->version);
        check(std::string("BYVECTOR ") + l->name, ok && Found() == Wanted(*l), Found() + "\n        want " + Wanted(*l));
    }
    {
        FreshOffsets();
        EngineOf e(k503, false);
        e.Owner("Vector", "ScriptStruct", { { "X", "DoubleProperty", 0, 8 }, { "Y", "DoubleProperty", 8, 8 }, { "Z", "DoubleProperty", 16, 8 } }, 24);
        const bool ok = e.Validate(503);
        const std::string want = Wanted(k503) + " -- unmeasured:offset-internal+elemsize (not measured)";   // and says so
        check("BYVECTOR of doubles", ok && Found() == want, Found() + "\n        want " + want);
    }
    FreshOffsets();
}

// Without the struct a probe reads: what the classes themselves give, and the version's own for the rest.
// The sweep somebody asks for when no pattern found the array: every place in the image's data, and what is pointed to.
static void Sweep() {
    blk("SWEEP - an object array anywhere in the image's data, or pointed to from it");
    Wipe();
    const auto many = [](uintptr_t avoid, size_t max, bool* cancelled = nullptr) { std::vector<uintptr_t> v; Genau::ExtraScanGObjectsCandidates(avoid, max, v, cancelled); return v; };
    using List = std::vector<uintptr_t>;
    const auto shown = [](const List& v) { std::string s; for (uintptr_t a : v) s += Hex(a - Addr(g_data)) + " "; return s; };
    g_log.clear();
    check("SWEEP.01 none", Genau::ExtraScanGObjects() == 0 && Said("No valid FUObjectArray found") == 1);
    check("SWEEP.02 ... of many", many(0, 8).empty());
    const Objects heap(Heap(0x100), SomeObjects());
    const uintptr_t inData = Addr(g_data + 0x400), pointed = Addr(heap.at);
    Ptr(g_data + 0x208, pointed);
    check("SWEEP.03 pointed to", Genau::ExtraScanGObjects() == pointed);
    Ptr(g_data + 0x208, 0);
    memcpy(g_data + 0x20C, &pointed, sizeof pointed);
    check("SWEEP.04 ... from between two slots", Genau::ExtraScanGObjects() == pointed);
    const Objects inlined(g_data + 0x400, SomeObjects());
    check("SWEEP.05 the first of the data", Genau::ExtraScanGObjects() == pointed);
    memset(g_data + 0x20C, 0, 8);
    check("SWEEP.06 in the data itself", Genau::ExtraScanGObjects() == inData);
    Ptr(g_data + 0x208, pointed); Ptr(g_data + 0x218, pointed); Ptr(g_data + 0x220, inData);
    // An array without the head some engines give it is one in itself: the same objects, from 0x10 on.
    g_log.clear();
    const List all = many(0, 8);
    check("SWEEP.07 all, each once", all == List({ pointed, inData, inData + 0x10 }) && Said("collected 3 candidate(s)") == 1 && Said("collected the cap") == 0, shown(all));
    check("SWEEP.08 not the one to avoid", many(pointed, 8) == List({ inData, inData + 0x10 }) && many(inData, 8) == List({ pointed, inData + 0x10 }));
    g_log.clear();
    check("SWEEP.09 no more than wanted, and says so", many(pointed, 1) == List({ inData }) && Said("collected the cap") == 0 && many(0, 2) == List({ pointed, inData }) && Said("collected the cap of 2") == 1);
    check("SWEEP.10 none wanted", many(0, 0).empty());
    bool cancelled = true;
    std::ignore = many(0, 8, &cancelled);
    check("SWEEP.11 not cancelled", !cancelled);
    Tot::RequestPerCommand();
    check("SWEEP.12 cancelled, and marked so", many(0, 8, &cancelled).empty() && cancelled && Genau::ExtraScanGObjects() == 0);
    Tot::ResetPerCommand();
    Wipe();
}

// A function's body, then those it calls.
static bool IsTheData(uintptr_t a) { return a == Addr(g_data + 0x100); }
static void Callees() {
    blk("CALLEES - what a function refers to, or one that it calls");
    const auto call = [](size_t at, uintptr_t to) { g_code[at] = 0xE8; I32(g_code + at + 1, static_cast<int32_t>(static_cast<int64_t>(to) - static_cast<int64_t>(Addr(g_code + at + 5)))); };
    const auto scan = [] { return Genau::ScanFunctionAndCalleesForRipRef(Addr(g_code), "T", &IsTheData); };
    const uintptr_t there = Addr(g_data + 0x100);
    const auto start = [&] { Wipe(); LeaTo(0x1000, there); };   // what the last function called refers to
    start();
    check("CALLEES.01 nothing called", scan() == 0);
    call(0x10, Addr(g_code + 0x1000));
    check("CALLEES.02 called", scan() == there);
    start(); LeaTo(0x20, there);
    check("CALLEES.03 its own", scan() == there);
    for (const size_t at : { size_t(249), size_t(250) }) { start(); LeaTo(at, there); check("CALLEES.04 its own at " + std::to_string(at), (scan() != 0) == (at == 249)); }
    for (const size_t at : { size_t(251), size_t(252) }) { start(); call(at, Addr(g_code + 0x1000)); check("CALLEES.05 called at " + std::to_string(at), (scan() != 0) == (at == 251)); }
    // A function of this program: known to begin where it does, so a call to the middle of it is no call.
    uintptr_t begin = 0, end = 0;
    DWORD64 base = 0;
    if (const RUNTIME_FUNCTION* fn = RtlLookupFunctionEntry(reinterpret_cast<DWORD64>(&Sweep), &base, nullptr)) { begin = base + fn->BeginAddress; end = base + fn->EndAddress; }
    if (!begin || end - begin < 16) { printf("fixture: no function extent\n"); exit(2); }
    for (const bool middle : { false, true })
        for (const int before : { 3, 4 }) {
            start();
            for (int i = 0; i < before; ++i) call(0x10 + static_cast<size_t>(i) * 8, middle ? begin + 5 : begin);
            call(0x40, Addr(g_code + 0x1000));
            check(std::string("CALLEES.06 after ") + std::to_string(before) + (middle ? " to the middle of one" : " others"), (scan() != 0) == (middle || before == 3));
        }
    start(); for (int i = 0; i < 6; ++i) call(0x10 + static_cast<size_t>(i) * 8, there); call(0x40, Addr(g_code + 0x1000));
    check("CALLEES.07 data is not called", scan() == there);
    // A slot read, rather than an address taken.
    Wipe();
    Put(g_code + 0x10, { 0x4C, 0x8B, 0x0D }); I32(g_code + 0x13, static_cast<int32_t>(static_cast<int64_t>(Addr(g_data + 0x200)) - static_cast<int64_t>(Addr(g_code + 0x17))));
    check("CALLEES.08 an empty slot", scan() == 0);
    Ptr(g_data + 0x200, there);
    check("CALLEES.09 what a slot holds", scan() == there);
    const auto byte = [](size_t at, uint8_t b) { const_cast<volatile uint8_t*>(g_code)[at] = b; };   // written whatever the compiler knows of a code section
    byte(0x11, 0x89);
    check("CALLEES.10 not one written", scan() == 0);
    byte(0x11, 0x8B); byte(0x10, 0x49);
    check("CALLEES.11 nor another instruction", scan() == 0);
    g_code[0x10] = 0x48; g_code[0x12] = 0x4D;
    check("CALLEES.12 nor one relative to a register", scan() == 0);
    Wipe();
}

static void NoGuid() {
    blk("NOGUID - neither Guid nor Vector: the classes answer, and the run says it did not measure");
    const std::string why = " -- no-guid-or-vector-struct (not measured)";
    for (const Layout* l : kLayouts) {
        FreshOffsets();
        const EngineOf e(*l, false);
        const bool ok = e.Validate(l->version);
        check(std::string("NOGUID ") + l->name, !ok && Found() == Wanted(*l) + why, Found() + "\n        want " + Wanted(*l));
        if (!l->fproperty) continue;
        FreshOffsets();   // and where no offset fits either, what is there is described
        for (const auto& [owner, fields] : e.chain) if (owner.find('(') == std::string::npos) for (uint8_t* p : fields) for (int at = 0x30; at < 0x100; at += 4) if (at >= l->nameAt + 0x10) I32(p + at, 777);
        std::ignore = e.Validate(l->version);
        check(std::string("NOGUID ") + l->name + ", no offsets", Said("No valid FPROPERTY_OFFSET found") == 1 && Said("  raw +0x40: 777 777 777 777") == 1 && Said("  raw +0x78: 777") == 1
              && Said("  raw +0x7C") == 0 && DynOff::FPROPERTY_OFFSET == (l->tagged ? 0x44 : 0x4C), [] { std::string s; for (const std::string& line : g_log) if (line.find("Phase B") != std::string::npos || line.find("raw") != std::string::npos) s += "\n" + line; return s; }());
    }
    FreshOffsets();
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
    if (!HideThisProgram()) { printf("fixture: the image's sections are not as expected\n"); return 2; }
    Wipe();
    struct Block { const char* name; void (*run)(); };
    static const Block kBlocks[] = {
        { "rows", Rows }, { "sections", Sections }, { "order", Order }, { "hints", Hints }, { "cap", Cap }, { "throttle", Throttle }, { "modules", Modules },
        { "exports", Exports }, { "reports", Reports }, { "host", Host }, { "names", Names }, { "findnames", FindNames },
        { "encrypted", Encrypted },
        { "static", StaticArrays }, { "arrays", Arrays }, { "findobjects", FindObjects }, { "sweep", Sweep }, { "callees", Callees },
        { "worlds", Worlds }, { "properties", PropertyLookup },
        { "engine", Engine }, { "sparse", Sparse }, { "version", Version }, { "everything", Everything }, { "published", Published },
        { "layouts", Layouts }, { "noguid", NoGuid }, { "pointer", PointerThatNames }, { "kept", KeptDefaults }, { "byvector", ByVector },
    };
    const std::string want = argc > 1 ? argv[1] : "";
    for (const Block& b : kBlocks)
        if (want.empty() || want == b.name) b.run();
    printf("\n%d checks, %d failure(s)\n", g_pass + g_fail, g_fail);
    return g_fail == 0 ? 0 : 1;
}
