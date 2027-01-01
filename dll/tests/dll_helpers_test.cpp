// ============================================================
// dll_helpers_test
//
// Stand-alone executable (no GoogleTest / Catch2 dependency) covering pure
// helpers in Renge.h (TryStrToAddr) and Scharf.h (IsAlignmentSuspicious).
// Same EXPECT-style harness as utf8_helpers_test.cpp; exit code = failure count.
//
// Why a separate exe? The helpers live in small headers rather than inline in
// hot-path code (Fern.cpp pipe handler and Ubel.cpp WalkInstance), so they can
// be exercised without a real game process and a regression is catchable at
// build time.
//
// Real-world shapes behind these tests:
//   - Renge: a client can send {"addr":"0x[ply_base]"} (an unsubstituted CE
//     placeholder); a throwing parse would raise std::invalid_argument and crash
//     the pipe command, so TryStrToAddr returns false on any non-hex input.
//   - Scharf: legitimate uint8 EnumProperty / FName layouts (Meltopia, UE 5.0.5,
//     has them) must not raise "Misaligned field" warnings, so
//     RequiredAlignment consults ElemSize and CasePreservingName mode.
// ============================================================

#include "../src/Himmel.h"  // AobResolve + IsCeReplayableAob + the shipped pattern tables
#include "../src/Renge.h"
#include "../src/Scharf.h"
#include "../src/Radar.h"
#include "../src/Macht.h"   // ComputeSetElementStride / ComputeMapValueOffset (TSet / TMap geometry)
#include "../src/Denken.h"
#include "../src/Lineal.h"  // UE5.7+ packed FUObjectItem reconstruction (Reconstruct/Encode)
#include "../src/Neu.h"     // UEnum::Names layout parse (legacy TArray vs UE5.6+ FNameData)
#include "../src/GraphPath.h"   // Pure BFS shortest-path core ("Locate in GWorld")
#include "../src/GraphPathJson.h"   // One path step as the pipe sends it
#include "../src/ObjectListJson.h"  // find_objects_with_outer's reply ([LW-OWNED-OBJECTS])
#include "../src/VersionNeedleScan.h"  // Gated UE-version needle sweep
#include "../src/Solitar.h"     // GodMode FBoolProperty bit write (ApplyBoolBit, header-inline)
#include "../src/Grimoire.h"    // DynOff FFieldClass::Name probe (UE5.8 virtual-dtor shift)
#include "../src/Solide.h"      // Force-field / stealth-meter matcher (MatchStealthField, header-inline)
#include "../src/Orden.h"       // Multi-value group scan: source-agnostic SDR matcher (MatchGroup)
#include "../src/Ubel.h"        // Native-C scan: ComputeHoles / ComputeClassHoles / NormalizeGuessedTypeToProperty (inline, pure)
#include "../src/Serie.h"       // FNamePool index geometry: ReadEnumRawValue is in Ubel; BlockBits/UE4 bounds are here
#include "../src/Aura.h"
#include "../src/Utf8Helpers.h"   // EncodeUtf16 / IsImplausibleWideName: the decodes Aura::IsCleanFName is handed
#include "../src/Dunste.h"        // IsEnginePackage (header-inline, pure) — engine/game package gate
#include "../src/Tot.h"         // Cancellation flags: cancel-immunity vs background-worker
#include "../src/Routine.h"    // SafeThread — detaching-on-destroy thread wrapper
#include "../src/Mimic.h"      // CE Lua <-> DLL mailbox LAYOUT (pure data; Mimic.cpp is not compiled here)
#include "../src/Stark.h"      // ShouldUseTrampoline / ShouldDrainQueue (header-inline, pure)
#include "../src/Genau.h"      // AdmitMultiModuleCandidate (constexpr, pure) — Pass-2 scan admission
#include "../src/Voll.h"       // Pipe-accept capacity logging policy (OnCreateFailure/Success, [PIPEBUSY])
#include "../src/Methode.h"    // NarrowForAnsiLoad (header-inline, pure) -- the CE-plugin inject path, [PATH-METHODE-NO8DOT3]
#include "../src/Flamme.h"     // ShouldPublishAtomicWrite (constexpr, pure) — hint-cache publish gate
#include "../src/Lager.h"      // MinHook's trampoline-block search, modelled ([MH-PRERESERVE-PROXY])
#include "../src/Falsch.h"     // MinHook trampoline pre-flight against Zydis ([MH-TRAMPOLINE-PREFLIGHT])
#include <Zydis/Zydis.h>
extern "C" {
#include <trampoline.h>        // vendor/minhook/src: the builder the pre-flight predicts
}
#include "../src/Wirbel.h"     // BugItGoRefusal (constexpr, pure) -- [TELEPORT-BUGITGO-PARENTREL]
#include <type_traits>         // the DynOff::RuntimeOffset pins beside Test_PropertyFamilyIsCoherent
#include "../src/Schlacht.h"   // See-through's owners: ClaimOwner / ReleaseOwner (header-inline, pure)
#include "../src/Kanne.h"      // Watch samples: WatchKey, WatchSlot (header-only, std-only)
#include "../src/Land.h"       // Two copies in one process: which one a later copy retires ([DUMPER-SECOND-COPY-AUTOSTART])

#include <Windows.h>

#include <thread>
#include <unordered_set>   // [SEETHRU-HANDOFF-LEFTOVER] the hidden record's shape

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <memory>   // getenv for DLL_TEST_TRACE
#include <cstdint>
#include <cstring>
#include <limits>
#include <future>
#include <map>
#include <stdexcept>
#include <string>
#include <vector>

static int g_pass = 0;
static int g_fail = 0;

#define EXPECT(label, cond) do { \
    if (cond) { ++g_pass; } \
    else { ++g_fail; std::printf("  FAIL: %s\n    at %s:%d\n", label, __FILE__, __LINE__); } \
} while (0)

#define EXPECT_EQ_U64(label, actual, expected) do { \
    uint64_t _a = static_cast<uint64_t>(actual); \
    uint64_t _e = static_cast<uint64_t>(expected); \
    if (_a == _e) { ++g_pass; } \
    else { \
        ++g_fail; \
        std::printf("  FAIL: %s\n    actual=0x%llX expected=0x%llX\n    at %s:%d\n", \
            label, (unsigned long long)_a, (unsigned long long)_e, __FILE__, __LINE__); \
    } \
} while (0)

#define EXPECT_EQ_STR(label, actual, expected) do { \
    const std::string _a = (actual); \
    const std::string _e = (expected); \
    if (_a == _e) { ++g_pass; } \
    else { \
        ++g_fail; \
        std::printf("  FAIL: %s\n    actual=\"%s\" expected=\"%s\"\n    at %s:%d\n", \
            label, _a.c_str(), _e.c_str(), __FILE__, __LINE__); \
    } \
} while (0)

// ----- Ubel::ResolveFunctionInChain -----------------------------------------
// [INVOKEINHERIT-2026-08-20] Resolving a UFunction by name must climb SuperStruct.
//
// The traversal lives in Ubel.h precisely so it can be driven here: no test target compiles
// Frieren.cpp or Mimic.cpp, and this leaf target does not compile Ubel.cpp, so a rule left in
// any of those is out of reach of these fakes. They stand in for a class chain and its
// per-class function lists, which is the whole of what the resolver is allowed to know.

namespace {

struct FakeChain {
    // classAddr -> its OWN declared function names
    std::vector<std::pair<uintptr_t, std::vector<std::string>>> declared;
    // classAddr -> SuperStruct (absent = read fails, i.e. end of chain)
    std::vector<std::pair<uintptr_t, uintptr_t>> supers;
    mutable int listCalls = 0;

    std::vector<FunctionInfo> List(uintptr_t cls) const {
        ++listCalls;
        std::vector<FunctionInfo> out;
        for (const auto& d : declared)
            if (d.first == cls)
                for (size_t i = 0; i < d.second.size(); ++i) {
                    FunctionInfo f;
                    f.name = d.second[i];
                    // Address encodes (class, slot) so a test can prove WHICH one was picked.
                    f.address = cls * 0x100 + i + 1;
                    f.parmsSize = 8;
                    out.push_back(f);
                }
        return out;
    }

    bool ReadSuper(uintptr_t cls, uintptr_t& super) const {
        for (const auto& s : supers)
            if (s.first == cls) { super = s.second; return true; }
        return false;
    }
};

// StaticMeshActor -> Actor -> Object, a real game's chain.
static FakeChain MakeActorChain() {
    FakeChain c;
    c.declared = {
        { 0x10, { "SetMobility" } },                              // StaticMeshActor
        { 0x20, { "SetActorHiddenInGame", "K2_TeleportTo" } },    // Actor
        { 0x30, { "ExecuteUbergraph" } },                         // Object
    };
    c.supers = { { 0x10, 0x20 }, { 0x20, 0x30 } };                // 0x30 has no super
    return c;
}

static bool Resolve(const FakeChain& c, const char* name, FunctionInfo& out, int* levels = nullptr) {
    return Ubel::ResolveFunctionInChain(
        0x10, name,
        [&c](uintptr_t cls) { return c.List(cls); },
        [&c](uintptr_t cls, uintptr_t& super) { return c.ReadSuper(cls, super); },
        out, levels);
}

}  // namespace

static void Test_Ubel_ResolveFunctionInChain() {
    const FakeChain c = MakeActorChain();
    FunctionInfo hit;

    // THE DEFECT: an inherited function on a derived instance.
    EXPECT("inherited function resolves", Resolve(c, "SetActorHiddenInGame", hit));
    EXPECT_EQ_U64("...to the base class's copy", hit.address, 0x20 * 0x100 + 1);

    // The two controls, so the test holds its discriminator: an own function, and an absent name below.
    EXPECT("own function still resolves", Resolve(c, "SetMobility", hit));
    EXPECT_EQ_U64("...to the derived class's copy", hit.address, 0x10 * 0x100 + 1);

    // Two levels up, not just one.
    EXPECT("grandparent function resolves", Resolve(c, "ExecuteUbergraph", hit));
    EXPECT_EQ_U64("...to the grandparent's copy", hit.address, 0x30 * 0x100 + 1);

    // A genuinely absent name must still fail — otherwise climbing the chain would mask real errors.
    EXPECT("absent function still fails", !Resolve(c, "NoSuchFunction", hit));

    int levels = 0;
    Resolve(c, "NoSuchFunction", hit, &levels);
    EXPECT("the whole chain was searched", levels == 3);
}

static void Test_Ubel_ResolveFunctionInChain_Overrides() {
    // An override must beat the base it overrides — the derived copy is the one that runs.
    FakeChain c;
    c.declared = { { 0x10, { "Tick" } }, { 0x20, { "Tick" } } };
    c.supers = { { 0x10, 0x20 } };

    FunctionInfo hit;
    EXPECT("override resolves", Resolve(c, "Tick", hit));
    EXPECT_EQ_U64("override wins over the base", hit.address, 0x10 * 0x100 + 1);
}

static void Test_Ubel_ResolveFunctionInChain_ExactBeatsCaseInsensitive() {
    // ⚠ The ordering rule this is written to protect: an EXACT match on a BASE class beats a
    // case-insensitive match on a DERIVED one. Written as "try both at each level going up",
    // the derived near-miss would win — which is why the implementation runs two full sweeps.
    FakeChain c;
    c.declared = { { 0x10, { "sethidden" } }, { 0x20, { "SetHidden" } } };
    c.supers = { { 0x10, 0x20 } };

    FunctionInfo hit;
    EXPECT("resolves", Resolve(c, "SetHidden", hit));
    EXPECT_EQ_U64("exact match on the base beat the derived near-miss", hit.address, 0x20 * 0x100 + 1);

    // And case-insensitive still works when nothing matches exactly.
    EXPECT("case-insensitive fallback survives", Resolve(c, "SETHIDDEN", hit));
}

static void Test_Ubel_ResolveFunctionInChain_MalformedChainTerminates() {
    FunctionInfo hit;

    // Self-loop: SuperStruct pointing at itself must not hang.
    FakeChain self;
    self.declared = { { 0x10, { "A" } } };
    self.supers = { { 0x10, 0x10 } };
    EXPECT("self-loop terminates and fails cleanly", !Resolve(self, "Missing", hit));
    EXPECT("self-loop walked one level only", self.listCalls == 1);

    // A cycle that is not a self-loop is bounded by the depth guard rather than detected.
    FakeChain cyc;
    cyc.declared = { { 0x10, { "A" } }, { 0x20, { "B" } } };
    cyc.supers = { { 0x10, 0x20 }, { 0x20, 0x10 } };
    EXPECT("cycle terminates", !Resolve(cyc, "Missing", hit));
    EXPECT("cycle bounded by the depth guard", cyc.listCalls == 64);

    // A null super ends the chain.
    FakeChain nul;
    nul.declared = { { 0x10, { "A" } } };
    nul.supers = { { 0x10, 0 } };
    EXPECT("null super ends the chain", Resolve(nul, "A", hit));
    EXPECT("null super walked one level", nul.listCalls == 1);
}

static void Test_Ubel_ResolveFunctionInChain_RejectsBadInput() {
    const FakeChain c = MakeActorChain();
    FunctionInfo hit;
    int levels = 99;

    EXPECT("null class refused", !Ubel::ResolveFunctionInChain(
        0, "SetMobility",
        [&c](uintptr_t cls) { return c.List(cls); },
        [&c](uintptr_t cls, uintptr_t& s) { return c.ReadSuper(cls, s); }, hit, &levels));
    EXPECT("...and reports zero levels", levels == 0);

    EXPECT("empty name refused", !Resolve(c, "", hit));
    EXPECT("null name refused", !Resolve(c, nullptr, hit));
}

// ----- Aura::ChoosePreviewSource --------------------------------------------
// [CDOSCOPE-2026-08-20] A Property Search row's Preview and the Force/Freeze ACTIONS on
// that same row must agree about what counts as "an instance of this class": the actions
// hit the class AND every subclass, so a preview that wanted an EXACT class match and fell
// back to `(CDO default)` could say "nothing is live" while the action on the same row
// reports `on 2 instance(s)`.
//
// The ordering rule lives in Aura.h so it can be compiled here; this leaf target does not
// build Aura.cpp, and a rule left in the walk itself could be reached only through a fake pool.

// ----- Ubel::DecodedLengthMatchesFString ------------------------------------
//
// The [TEXTEMPTY-2026-09-06] guard: a decode must account for the length its own FString header
// claimed. See the header comment in Ubel.h for the derivation of the chars*4 + 8 bound.
static void Test_Ubel_DecodedLengthMatchesFString() {
    // ⭐ THE GARBAGE CASE. FTextData+0x40 parsed as {num=4284}; a zero-filled heap page decodes
    // to ONE character because EncodeUtf16 breaks at the first null unit. 1 vs 4283 claimed.
    EXPECT("the measured garbage is rejected (1 char vs 4283 claimed)",
           !Ubel::DecodedLengthMatchesFString("\xE0\xA3\xB3", 4284));

    // ⭐ THE CONTROL THAT MATTERS MOST: the real string from the SAME walk, one field apart.
    EXPECT("a genuine ASCII display string is accepted",
           Ubel::DecodedLengthMatchesFString("DumperTest FText ASCII", 23));

    // ⛔ THE PINNED ROW. utf8_helpers_test.cpp's Test_Decode_TieBreakIsGatedOnUtf8Success decodes
    // 中<NUL>二 (num=4) to a single CJK char, deliberately. The WEAK bound must keep accepting it:
    // 1*4 + 8 = 12 >= 3. If someone strengthens this predicate, this line fails first and points
    // at the decision they are silently reversing.
    EXPECT("the deliberately-gated interior-null row still decodes",
           Ubel::DecodedLengthMatchesFString("\xE4\xB8\xAD", 4));

    // CJK counts by CHARACTER, not byte: 4 glyphs = 12 UTF-8 bytes, claimed 4.
    EXPECT("multi-byte glyphs count once, not per byte",
           Ubel::DecodedLengthMatchesFString("\xE7\xB5\xB1\xE4\xB8\x80\xE8\xA8\x80\xE8\xAA\x9E", 5));

    // An empty decode is never "accounted for" -- and it must not be, because ReadFTextString
    // reads "" as "keep scanning". This is the property that makes the guard safe: it can only
    // ever say "not this slot", never "this slot is the answer".
    EXPECT("an empty decode is rejected", !Ubel::DecodedLengthMatchesFString("", 100));
    EXPECT("num < 2 is rejected", !Ubel::DecodedLengthMatchesFString("x", 1));

    // The bound is WEAK on purpose. A 4-byte-per-char UTF-8 string is the exact-equality case:
    // 10 supplementary-plane glyphs, num-1 = 40 claimed -> 10*4 + 8 = 48 >= 40, accepted.
    std::string wide;
    for (int i = 0; i < 10; ++i) wide += "\xF0\x9F\x98\x80";   // U+1F600, 4 bytes each
    EXPECT("the all-4-byte UTF-8 equality case is accepted (this is why the bound is /4)",
           Ubel::DecodedLengthMatchesFString(wide, 41));

    EXPECT_EQ_U64("CountUtf8Chars counts glyphs", Ubel::CountUtf8Chars(wide), 10);
    EXPECT_EQ_U64("CountUtf8Chars on ASCII", Ubel::CountUtf8Chars("abc"), 3);
}

static void Test_Aura_ChoosePreviewSource() {
    using PS = Aura::PreviewSource;

    // Exact wins over everything — showing a subclass's value while the row's own class has
    // a live instance would be the wrong object.
    EXPECT("exact beats derived and CDO",
           Aura::ChoosePreviewSource(true, true, true) == PS::Exact);
    EXPECT("exact alone", Aura::ChoosePreviewSource(true, false, false) == PS::Exact);

    // THE DEFECT: a live subclass instance must beat the class default. Getting this pair
    // backwards previews the CDO while the row's actions hit the live subclass instance.
    EXPECT("derived beats the CDO",
           Aura::ChoosePreviewSource(false, true, true) == PS::Derived);
    EXPECT("derived alone", Aura::ChoosePreviewSource(false, true, false) == PS::Derived);

    // The CDO stays the last resort rather than being dropped — a default is still the only
    // truth available when nothing is live.
    EXPECT("CDO when nothing is live", Aura::ChoosePreviewSource(false, false, true) == PS::ClassDefault);
    EXPECT("nothing at all", Aura::ChoosePreviewSource(false, false, false) == PS::None);
}

static void Test_Aura_PreviewSourceSuffix() {
    // An ordinary live reading must stay unmarked; marking every row would make the marker
    // worthless.
    EXPECT_EQ_STR("exact is unmarked", Aura::PreviewSourceSuffix(Aura::PreviewSource::Exact), "");
    EXPECT_EQ_STR("none is unmarked", Aura::PreviewSourceSuffix(Aura::PreviewSource::None), "");

    // A subclass sample is LIVE but not of the row's own class, and the row has to say so —
    // otherwise the value looks like it came from the class named in the row.
    EXPECT_EQ_STR("derived is marked as a subclass sample",
                  Aura::PreviewSourceSuffix(Aura::PreviewSource::Derived), " (subclass instance)");

    // ⚠ The wording is plain but the CLAIM is strong: subclasses really were searched
    // and none was live, so the actions will find nothing either. Users grep this string, and
    // the UI binds preview as free text, so it must stay exactly this.
    EXPECT_EQ_STR("CDO keeps its greppable wording",
                  Aura::PreviewSourceSuffix(Aura::PreviewSource::ClassDefault), " (CDO default)");
}

// ----- Voll::DecideStart ------------------------------------------------------
// [RELAUNCHPIPE-2026-08-19] Who should own the pipe at startup.
//
// A guard that asks one question — does the pipe answer? — and skips FOREVER on a yes loses,
// on a self-relaunching title (OCTOPATH TRAVELER is one), a race against the DYING first
// process: the survivor ends up with the DLL mapped, the game running, and no server at all.
// These pin the three-way decision instead.

static void Test_Voll_DecideStart() {
    using SA = Voll::StartAction;
    const DWORD self = 4242;

    // Nobody home — the ordinary single-instance case.
    EXPECT("free pipe starts now", Voll::DecideStart(false, 0, self) == SA::StartNow);
    // A stale holderPid must not matter when the pipe does not exist. CreateFileW failing is
    // the fact; anything else is leftover.
    EXPECT("free pipe ignores a stale holder",
           Voll::DecideStart(false, 9999, self) == SA::StartNow);

    // Already ours: CE Lua can call the export by hand after auto-start already ran.
    EXPECT("our own pipe is a no-op", Voll::DecideStart(true, self, self) == SA::AlreadyOurs);

    // Someone else's — defer, but the caller WATCHES rather than giving up.
    EXPECT("another process defers", Voll::DecideStart(true, 1234, self) == SA::DeferAndWatch);

    // ⚠ Unknown holder DEFERS, it does not start. Competing would put two servers on one
    // name, so a client could be handed the wrong game's DLL — worse than waiting.
    EXPECT("unknown holder defers rather than competing",
           Voll::DecideStart(true, 0, self) == SA::DeferAndWatch);
}

// ----- Voll: a pipe name per game process -------------------------------------
// [PIPE-PER-PROCESS-2026-11-06] Two games serving one name let a client reach the wrong one; the pid in the name
// keeps each game's server its own.

static void Test_Voll_PipeNameForPid() {
    EXPECT("the name is the prefix and the decimal pid",
           Voll::PipeNameForPid(1234) == std::wstring(L"\\\\.\\pipe\\UE5DumpBfx_1234"));
    EXPECT("no padding: the UI and the rigs parse plain digits",
           Voll::PipeNameForPid(7) == std::wstring(L"\\\\.\\pipe\\UE5DumpBfx_7"));
    EXPECT("the largest pid still fits",
           Voll::PipeNameForPid(0xFFFFFFFFu) == std::wstring(L"\\\\.\\pipe\\UE5DumpBfx_4294967295"));
    EXPECT("two processes never share a name", Voll::PipeNameForPid(100) != Voll::PipeNameForPid(101));
    // The protocol break is the point: a client that still dials the old name must find nothing from a new DLL.
    EXPECT("no process serves the legacy name",
           Voll::PipeNameForPid(GetCurrentProcessId()) != std::wstring(L"\\\\.\\pipe\\UE5DumpBfx"));
    EXPECT("this process's name is its own pid's",
           Voll::OwnPipeName() == Voll::PipeNameForPid(GetCurrentProcessId()));
}

static void Test_Voll_ProbeFoundServer() {
    EXPECT("an open succeeded: a server is there", Voll::ProbeFoundServer(true, 0));
    // The bug the per-process name would otherwise keep: every instance taken reads as "no pipe", so a second copy
    // of the DLL in this process started its own server on the same name.
    EXPECT("ERROR_PIPE_BUSY: a server is there, every instance taken",
           Voll::ProbeFoundServer(false, ERROR_PIPE_BUSY));
    EXPECT("ERROR_ACCESS_DENIED: the name exists, the open was refused",
           Voll::ProbeFoundServer(false, ERROR_ACCESS_DENIED));
    EXPECT("ERROR_FILE_NOT_FOUND: no server", !Voll::ProbeFoundServer(false, ERROR_FILE_NOT_FOUND));
    EXPECT("ERROR_PATH_NOT_FOUND: no server", !Voll::ProbeFoundServer(false, ERROR_PATH_NOT_FOUND));
}

static void Test_Voll_WaitSaysServed() {
    EXPECT("an instance listens: served", Voll::WaitSaysServed(true, 0));
    // A watcher that read busy as gone would start a second server beside a busy one.
    EXPECT("every instance busy (ERROR_SEM_TIMEOUT): served", Voll::WaitSaysServed(false, ERROR_SEM_TIMEOUT));
    EXPECT("ERROR_PIPE_BUSY: served", Voll::WaitSaysServed(false, ERROR_PIPE_BUSY));
    EXPECT("ERROR_ACCESS_DENIED: the name exists", Voll::WaitSaysServed(false, ERROR_ACCESS_DENIED));
    EXPECT("ERROR_FILE_NOT_FOUND: gone", !Voll::WaitSaysServed(false, ERROR_FILE_NOT_FOUND));
    EXPECT("ERROR_PATH_NOT_FOUND: gone", !Voll::WaitSaysServed(false, ERROR_PATH_NOT_FOUND));
    EXPECT("the watchers wait 1 ms, never 0 (NMPWAIT_USE_DEFAULT_WAIT)", Voll::kWatchWaitMs == 1);
}

static void Test_Voll_ExtractCmdName() {
    // [PIPE-PER-PROCESS-2026-11-06] Python's json.dumps writes `"cmd": "x"` with a space; an exact match for `"cmd":"`
    // never names a rig's command, leaving the log, Stop's diagnostic and get_diagnostics blind to it.
    EXPECT_EQ_STR("compact JSON (the UI)", Voll::ExtractCmdName(R"({"id":1,"cmd":"get_pointers"})").c_str(),
                  "get_pointers");
    EXPECT_EQ_STR("a space after the colon (Python's json.dumps)",
                  Voll::ExtractCmdName(R"({"id": 1, "cmd": "get_pointers"})").c_str(), "get_pointers");
    EXPECT_EQ_STR("spaces on both sides", Voll::ExtractCmdName(R"({"cmd" :  "walk_instance"})").c_str(),
                  "walk_instance");
    EXPECT_EQ_STR("no cmd: empty", Voll::ExtractCmdName(R"({"id":1})").c_str(), "");
    EXPECT_EQ_STR("a longer key is not cmd", Voll::ExtractCmdName(R"({"cmdx":"no","cmd":"yes"})").c_str(), "yes");
    EXPECT_EQ_STR("a non-string value: empty", Voll::ExtractCmdName(R"({"cmd":42})").c_str(), "");
    EXPECT_EQ_STR("only identifier characters are kept", Voll::ExtractCmdName(R"({"cmd":"a\"b"})").c_str(), "a");
    const std::string longName(200, 'x');
    EXPECT("a name is cut at 64 characters",
           Voll::ExtractCmdName("{\"cmd\":\"" + longName + "\"}").size() == Voll::kMaxCmdNameChars);
}

// What Routine's guards log goes nowhere here.
namespace Sein {
void Info(const char*, const char*, ...) {}
void Error(const char*, const char*, ...) {}
}  // namespace Sein

// Routine::OneStart: overlapping starts, and a start asked for while a cancelled one unwinds.
static void Test_Routine_OneStart() {
    Routine::OneStart s;
    int runs = 0;
    EXPECT("a start runs its body and answers with its result", s.Run("t", false, [&] { ++runs; return true; }) && runs == 1);
    EXPECT("...a failed one false, and the restart word alone starts nothing twice",
           !s.Run("t", true, [&] { ++runs; return false; }) && runs == 2);

    runs = 0;
    bool joined = false;
    s.Run("t", false, [&] { ++runs; joined = s.Run("t", false, [&] { runs += 100; return false; }); return true; });
    EXPECT("a start that overlaps joins: true, and its body never runs", joined && runs == 1);

    runs = 0;
    bool pending = false, pendingAfter = true;
    const bool ok = s.Run("t", false, [&] {
        if (++runs == 1) {
            s.Run("t", true, [] { return true; });
            s.Run("t", false, [] { return true; });   // an ordinary overlap does not take the wish back
            pending = s.RestartPending();
            return false;
        }
        pendingAfter = s.RestartPending();
        return true;
    });
    EXPECT("a restart asked for meanwhile runs once more, and its result counts", ok && runs == 2 && pending && !pendingAfter);

    runs = 0;
    s.Run("t", false, [&] { ++runs; s.Run("t", true, [] { return true; }); s.DropRestart(); return false; });
    EXPECT("a shutdown after it takes the wish back", runs == 1);

    EXPECT("a body that throws is contained", !s.Run("t", false, [&] { if (runs == 1) throw std::runtime_error("x"); return true; }));
    runs = 0;
    EXPECT("...and the next start runs", s.Run("t", false, [&] { ++runs; return true; }) && runs == 1);
}

static void Test_Land_SecondCopy() {
    // [DUMPER-SECOND-COPY-AUTOSTART] The later copy takes over, whichever build is newer.
    Land::CopySeen c;
    c.contract = true; c.mailbox = true; c.current = Mimic::MAILBOX_CONTRACT;
    for (int32_t s : { Mimic::INIT_RUNNING, Mimic::INIT_READY, Mimic::INIT_SKIPPED, Mimic::INIT_FAILED }) {
        c.initState = s;
        EXPECT("* : a copy that started (RUNNING / READY / SKIPPED / FAILED) is retired",
               Land::Judge(c) == Land::Verdict::Retire);
    }
    c.initState = Mimic::INIT_IDLE;
    EXPECT("* : an IDLE copy -- the passive proxy that never started, or one already shut down -- is left",
           Land::Judge(c) == Land::Verdict::Leave);
    c.initState = Mimic::INIT_READY;
    c.contract = false;
    EXPECT("* : no contract block, so no initState to read: left", Land::Judge(c) == Land::Verdict::Leave);
    c.contract = true; c.mailbox = false;
    EXPECT("* : no mailbox export: left", Land::Judge(c) == Land::Verdict::Leave);
    c.mailbox = true; c.initState = 99;
    EXPECT("* : an initState no build writes is not read as started", Land::Judge(c) == Land::Verdict::Leave);
    c.initState = Mimic::INIT_READY;
    c.current = Mimic::MAILBOX_CONTRACT + 1;
    EXPECT("control: the contract NUMBER does not decide retirement", Land::Judge(c) == Land::Verdict::Retire);

    // One layout since contract 3, so an earlier copy whose accepted scripts this copy
    // accepts too is served -- a stale contract-8 proxy beside a contract-9 injection is the likeliest double load.
    constexpr int32_t kCur = Mimic::MAILBOX_CONTRACT, kMin = Mimic::MAILBOX_CONTRACT_MIN, kLay = Mimic::MAILBOX_LAYOUT_SINCE;
    EXPECT("* : this build's own contract is served", Land::CanServeMailbox(kCur, kMin, kCur, kMin, kLay));
    EXPECT("* MBX-1 : an older contract with this layout is served", Land::CanServeMailbox(kCur - 1, kMin, kCur, kMin, kLay));
    EXPECT("* MBX-1 : the first contract with this layout is served", Land::CanServeMailbox(kLay, kMin, kCur, kMin, kLay));
    EXPECT("* : a contract from before this layout -- a smaller struct -- is not served",
           !Land::CanServeMailbox(kLay - 1, kMin, kCur, kMin, kLay));
    EXPECT("* : a newer contract is not served: its scripts may send what this copy cannot answer",
           !Land::CanServeMailbox(kCur + 1, kMin, kCur, kMin, kLay));
    EXPECT("* : an earlier copy accepting older scripts than this copy does is not served",
           !Land::CanServeMailbox(kCur, kMin, kCur, kMin + 1, kLay));
    EXPECT("control: an earlier copy accepting only newer scripts is served",
           Land::CanServeMailbox(kCur, kMin + 1, kCur, kMin, kLay));
    static_assert(Mimic::MAILBOX_LAYOUT_SINCE <= Mimic::MAILBOX_CONTRACT, "the layout cannot postdate the contract");

    // Every state, both ways.
    for (int32_t st : { Mimic::INIT_IDLE, Mimic::INIT_RUNNING, Mimic::INIT_READY, Mimic::INIT_FAILED, Mimic::INIT_SKIPPED }) {
        EXPECT("* : served, the earlier mailbox says this copy's state, whatever it is",
               Land::PublishedState(true, st) == st);
        EXPECT("* : not served, it says SKIPPED whatever this copy's state", Land::PublishedState(false, st) == Mimic::INIT_SKIPPED);
    }

    // A served copy that forwards says this copy's every state; one
    // that cannot says only READY or SKIPPED, so no CE inject script starts it again beside this copy.
    for (int32_t st : { Mimic::INIT_IDLE, Mimic::INIT_RUNNING, Mimic::INIT_READY, Mimic::INIT_FAILED, Mimic::INIT_SKIPPED }) {
        EXPECT("* R2 : a copy that forwards mirrors this copy's state", Land::MirroredState(st, true) == st);
        const int32_t old = Land::MirroredState(st, false);
        EXPECT("* R2 : a copy that cannot forward says only READY or SKIPPED",
               old == Mimic::INIT_READY || old == Mimic::INIT_SKIPPED);
    }
    EXPECT("* R2 : ...READY while this copy is READY", Land::MirroredState(Mimic::INIT_READY, false) == Mimic::INIT_READY);
    EXPECT("* R2 : ...SKIPPED while it is RUNNING", Land::MirroredState(Mimic::INIT_RUNNING, false) == Mimic::INIT_SKIPPED);
    EXPECT("* R2 : ...SKIPPED once it stopped", Land::MirroredState(Mimic::INIT_IDLE, false) == Mimic::INIT_SKIPPED);
    static_assert(Mimic::MAILBOX_LAYOUT_SINCE == 3, "review R2-LAYOUT-SINCE-UNPINNED: the value Mimic.h's layout pin names");

    // Only an earlier copy is taken over, so of two copies
    // only one can take over from the other.
    EXPECT("* : a copy before this one in the module list is earlier", Land::IsEarlier(0, 1));
    EXPECT("* : a copy after this one is not earlier", !Land::IsEarlier(2, 1));
    EXPECT("* : this copy is not earlier than itself", !Land::IsEarlier(1, 1));
    EXPECT("* : a copy not in the list is not earlier", !Land::IsEarlier(-1, 1) && !Land::IsEarlier(0, -1));
    bool oneWay = true;
    for (int a = 0; a < 4; ++a)
        for (int b = 0; b < 4; ++b)
            if (Land::IsEarlier(a, b) && Land::IsEarlier(b, a)) oneWay = false;
    EXPECT("* : no two copies are each earlier than the other", oneWay);

    using Land::YieldState;
    EXPECT("* : a later copy's ask is honoured by a copy that never yielded",
           Land::ReplyToYield(YieldState::None, true) == Land::YIELD_DONE);
    EXPECT("* : a copy already yielding says so", Land::ReplyToYield(YieldState::Yielding, true) == Land::YIELD_ALREADY);
    EXPECT("* : a copy already yielded says so", Land::ReplyToYield(YieldState::Yielded, true) == Land::YIELD_ALREADY);
    EXPECT("* : an ask from a copy that is not later is refused, whatever the state",
           Land::ReplyToYield(YieldState::None, false) == Land::YIELD_NOT_LATER &&
           Land::ReplyToYield(YieldState::Yielded, false) == Land::YIELD_NOT_LATER);

    // A yielded copy forwards, refuses when it cannot, never runs its body.
    EXPECT("* : a copy that never yielded runs the call", Land::RouteCall(YieldState::None, true, 0) == Land::Route::Local);
    EXPECT("* : a yielding copy runs the call (its own teardown)",
           Land::RouteCall(YieldState::Yielding, true, 0) == Land::Route::Local);
    EXPECT("* : a yielded copy forwards", Land::RouteCall(YieldState::Yielded, true, 0) == Land::Route::Forward);
    EXPECT("* : ...up to the hop cap", Land::RouteCall(YieldState::Yielded, true, Land::kMaxForwardHops - 1) == Land::Route::Forward);
    EXPECT("* : a call forwarded kMaxForwardHops times on this thread is refused",
           Land::RouteCall(YieldState::Yielded, true, Land::kMaxForwardHops) == Land::Route::Refuse);
    EXPECT("* : a successor without the export: refused, not run here",
           Land::RouteCall(YieldState::Yielded, false, 0) == Land::Route::Refuse);
    EXPECT("* : a refused bool is false", Land::RefusalValue<bool>() == false);
    EXPECT("* : a refused signed result is -1 (0 is success for several exports)",
           Land::RefusalValue<int32_t>() == -1 && Land::RefusalValue<int>() == -1);
    EXPECT("* : a refused address is null", Land::RefusalValue<uintptr_t>() == 0);
    EXPECT("* : a refused unsigned result is 0", Land::RefusalValue<uint32_t>() == 0);
    static_assert(std::is_void_v<decltype(Land::RefusalValue<void>())>, "a void export refuses with nothing");

    EXPECT("* : a copy that never yielded starts as usual", !Land::RefusesStart(Land::YieldState::None));
    EXPECT("* : a yielding copy starts nothing", Land::RefusesStart(Land::YieldState::Yielding));
    EXPECT("* : a yielded copy starts nothing", Land::RefusesStart(Land::YieldState::Yielded));
    EXPECT("* : its exports run here while it shuts down", !Land::Forwards(Land::YieldState::Yielding));
    EXPECT("* : ...and in the successor once it has yielded", Land::Forwards(Land::YieldState::Yielded));
    EXPECT("control: a copy that never yielded runs its own exports", !Land::Forwards(Land::YieldState::None));
}

static void Test_Voll_DuringInitNotes() {
    // [PIPE-WALK-DURING-INIT] Refuse nothing, log it. Which commands read while an init or an
    // apply_rescan holds g_initInProgress leave a trace: each name once per run, a run named by the serial its producer
    // raised the flag with (g_initRun). A source pin alone would pass with the log line deleted, the flag inverted and
    // a refusal added, so the decision is pinned here by behaviour.
    Voll::DuringInitNotes n;
    EXPECT("no run in progress (serial 0): nothing is logged", !n.Note("walk_instance", 0));
    EXPECT("run 1: a name is logged the first time", n.Note("walk_instance", 1));
    EXPECT("run 1 * : ...and not again", !n.Note("walk_instance", 1));
    EXPECT("run 1: another name is logged", n.Note("get_object", 1));
    // Two runs back to back with no command read between them -- a cancelled init's waiter, an apply after an init. A
    // note that forgot its names only when a command found the flag down would say nothing in run 2 of run 1's names.
    EXPECT("run 2 * : a name run 1 logged is logged again, with nothing read between the runs", n.Note("walk_instance", 2));
    EXPECT("run 2 * : ...once", !n.Note("walk_instance", 2));
    // ExtractCmdName returns "" for a line with no readable "cmd".
    EXPECT_EQ_STR("* : a line with no readable cmd logs as (unparsed), never as a blank name",
                  std::string(Voll::DuringInitNotes::Shown("")).c_str(), "(unparsed)");
    EXPECT_EQ_STR("a name logs as itself", std::string(Voll::DuringInitNotes::Shown("get_object")).c_str(), "get_object");
    EXPECT("an unparsed line is logged once per run too", n.Note("", 2) && !n.Note("", 2));
    // Names come from the client: a run keeps at most kMaxDuringInitNames, so a client cannot grow the list without end.
    Voll::DuringInitNotes cap;
    size_t logged = 0;
    for (size_t i = 0; i < Voll::kMaxDuringInitNames + 10; ++i)
        if (cap.Note("c" + std::to_string(i), 7)) ++logged;
    EXPECT("* : a run keeps at most kMaxDuringInitNames names", logged == Voll::kMaxDuringInitNames);
    EXPECT("control: a new run starts a new list", cap.Note("c0", 8));
    // A connection that read the serial during run N and reaches the note after run N+1 began. Its older serial must not
    // wipe N+1's list, which would log a name twice in one run; and its command is dispatched during N+1, so it is noted
    // in N+1's list rather than dropped, which would leave no trace of it.
    Voll::DuringInitNotes late;
    EXPECT("late setup: run 2 logs a name", late.Note("get_pointers", 2));
    EXPECT("late * : a note under the older run 1 is logged, in run 2's list", late.Note("walk_class", 1));
    EXPECT("late * : ...so run 2 does not log that name again", !late.Note("walk_class", 2));
    EXPECT("late * : ...and run 2's list stands: its own name is not logged again", !late.Note("get_pointers", 2));
    EXPECT("late control: a late note of a name run 2 already logged is not logged", !late.Note("get_pointers", 1));
}

static void Test_Voll_Holders() {
    // [PIPE-PER-PROCESS-2026-11-06] Who holds the pipe's connections, for pipe_clients and the at-capacity
    // log line a client that cannot connect reads.
    EXPECT("TruncateUtf8: ASCII under the limit is kept", Voll::TruncateUtf8("game.exe", 64) == "game.exe");
    EXPECT("TruncateUtf8: ASCII over the limit is cut", Voll::TruncateUtf8(std::string(100, 'a'), 64).size() == 64);
    const std::string jp = "\xE3\x82\xB2\xE3\x83\xBC\xE3\x83\xA0.exe";   // a 3-byte character first
    EXPECT("TruncateUtf8 * : a cut never splits a UTF-8 sequence", Voll::TruncateUtf8(jp, 4) == "\xE3\x82\xB2");

    Voll::Holder h;
    h.seq = 3; h.pid = 1234; h.exe = "python.exe"; h.connectedMs = 5000; h.lastCmd = "get_pointers";
    h.lastCmdAgeMs = 20; h.inFlight = true; h.phase = "Dispatching"; h.self = true;
    const nlohmann::json j = Voll::HolderToJson(h);
    EXPECT("holder: pid", j.value("pid", 0) == 1234);
    EXPECT("holder: exe", j.value("exe", std::string()) == "python.exe");
    EXPECT("holder: last command", j.value("last_cmd", std::string()) == "get_pointers");
    EXPECT("holder: in flight", j.value("in_flight", false));
    EXPECT("holder: self", j.value("self", false));
    EXPECT("holder: ages", j.value("connected_ms", 0LL) == 5000 && j.value("last_cmd_age_ms", 0LL) == 20);
    EXPECT("holder: seq and phase", j.value("seq", 0ULL) == 3 && j.value("phase", std::string()) == "Dispatching");

    Voll::Holder h2 = h;
    h2.pid = 99; h2.exe = "UE5DumpUI.exe"; h2.self = false; h2.inFlight = false;
    const std::string two = Voll::HoldersJson({h, h2});
    const nlohmann::json parsed = nlohmann::json::parse(two, nullptr, false);
    EXPECT("HoldersJson * : a JSON array of every holder", parsed.is_array() && parsed.size() == 2);

    Voll::Holder bad;
    bad.exe = "\xFF\xFE.exe";
    bool threw = false;
    std::string badText;
    try { badText = Voll::HoldersJson({bad}); } catch (...) { threw = true; }
    EXPECT("HoldersJson * : invalid UTF-8 in a name does not throw (the accept thread would end)",
           !threw && badText.find("\"pid\"") != std::string::npos);

    std::vector<Voll::Holder> six(6);
    for (auto& x : six) {
        x.pid = 4294967295u; x.exe = std::string(Voll::kMaxHolderExeBytes, 'x');
        x.lastCmd = std::string(Voll::kMaxCmdNameChars, 'y'); x.phase = "StoppingWatches";
        x.connectedMs = 9223372036854775807LL; x.lastCmdAgeMs = 9223372036854775807LL; x.seq = ~0ULL;
    }
    const std::string full = Voll::HoldersJson(six);
    const nlohmann::json fullParsed = nlohmann::json::parse(full, nullptr, false);
    EXPECT("HoldersJson * : six holders with the longest fields fit one log line",
           full.size() <= Voll::kHoldersLineBudget && full.find(" more=") == std::string::npos &&
           fullParsed.is_array() && fullParsed.size() == 6);
    const std::string cut = Voll::HoldersJson(six, 400);
    const size_t more = cut.find(" more=");
    const nlohmann::json cutParsed =
        nlohmann::json::parse(more == std::string::npos ? cut : cut.substr(0, more), nullptr, false);
    EXPECT("HoldersJson * : past the budget, holders are dropped and counted",
           more != std::string::npos && cutParsed.is_array() && cutParsed.size() >= 1 && cutParsed.size() < 6);

    Voll::Holder bg = h;
    bg.background = true;
    EXPECT("holder * : a background connection is marked (the MCP server runs as UE5DumpUI.exe too)",
           Voll::HolderToJson(bg).value("background", false) && !Voll::HolderToJson(h).value("background", true));
}

// [DBGCAM-RELEASE-STALLED] An AI session's camera release that timed out with the game thread stalled: sent again once
// the queued OFF has run, unless the camera became someone's meanwhile.
static void Test_Voll_OwedCameraRelease() {
    using Voll::OwedRelease;
    using Voll::OwedCameraReleaseBefore;
    const uint64_t none = Voll::kHoldOwnerNone, ui = 1234;
    EXPECT("the owed OFF's code is Stark's queued answer", Voll::kOwedOffQueued == Stark::kInvokeTimedOutStillQueued);
    // Before the camera is read (each read walks GObjects): who has it, and whether an OFF could run now.
    EXPECT("nobody has it, nothing queued, the game thread running: read the camera",
           OwedCameraReleaseBefore(none, false, false, false) == OwedRelease::Read);
    EXPECT("the queued OFF has not run: wait, unread",
           OwedCameraReleaseBefore(none, false, true, false) == OwedRelease::Wait);
    EXPECT("the queued OFF has run, the game thread stalled again: wait, an OFF sent now could not run",
           OwedCameraReleaseBefore(none, false, false, true) == OwedRelease::Wait);
    EXPECT("queued and stalled: wait", OwedCameraReleaseBefore(none, false, true, true) == OwedRelease::Wait);
    EXPECT("the UI took the camera meanwhile: abandoned, never turned off under it",
           OwedCameraReleaseBefore(ui, false, false, false) == OwedRelease::Abandon);
    EXPECT("taken while the OFF is still queued: abandoned before it is sent, not left waiting",
           OwedCameraReleaseBefore(ui, false, true, false) == OwedRelease::Abandon);
    EXPECT("taken while the game thread is stalled: abandoned",
           OwedCameraReleaseBefore(ui, false, true, true) == OwedRelease::Abandon);
    EXPECT("CE took it: abandoned", OwedCameraReleaseBefore(Voll::kHoldOwnerCe, false, false, false) == OwedRelease::Abandon);
    EXPECT("an ON on its way (someone asked for the camera): abandoned, even with a toggle queued",
           OwedCameraReleaseBefore(none, true, true, false) == OwedRelease::Abandon);
    EXPECT("an ON on its way alone: abandoned", OwedCameraReleaseBefore(none, true, false, false) == OwedRelease::Abandon);

    // On what it read.
    using Voll::OwedCameraReleaseOnState;
    EXPECT("still on: send the OFF again", OwedCameraReleaseOnState(1) == OwedRelease::Send);
    EXPECT("off (the queued OFF turned it off, UE 5.8): done", OwedCameraReleaseOnState(0) == OwedRelease::Done);
    EXPECT("unreadable (no CheatManager now): abandoned, nothing to turn off",
           OwedCameraReleaseOnState(-1) == OwedRelease::Abandon);
    EXPECT("any other negative: abandoned", OwedCameraReleaseOnState(-17) == OwedRelease::Abandon);

    using Voll::OwedCameraReleaseSent;
    EXPECT("the OFF turned it off: done", OwedCameraReleaseSent(0) == OwedRelease::Done);
    EXPECT("the OFF queued again (a new stall): still owed", OwedCameraReleaseSent(Voll::kOwedOffQueued) == OwedRelease::Wait);
    EXPECT("still on after the toggle and the swap-back: abandoned, nothing more to try",
           OwedCameraReleaseSent(1) == OwedRelease::Abandon);
    EXPECT("an error: abandoned", OwedCameraReleaseSent(-1) == OwedRelease::Abandon);
    EXPECT("not sent, an opposite toggle queued (-6): abandoned, someone wants it on",
           OwedCameraReleaseSent(Stark::kToggleBlockedByQueued) == OwedRelease::Abandon);
}

// [D2-3-INVOKE] The queue's owner rule and the background client's deny list.
static void Test_D23_InvokeOwnersAndDenyList() {
    const uint64_t ui = 1234, ai = 777;
    EXPECT("an AI invoke waits for the UI's outstanding one", Stark::InvokeBlocks(ui, 1, ai));
    EXPECT("its own outstanding invoke never blocks a caller", !Stark::InvokeBlocks(ai, 3, ai));
    EXPECT("the DLL's own workers (owner 0) never block", !Stark::InvokeBlocks(0, 5, ai));
    EXPECT("CE's outstanding invoke blocks", Stark::InvokeBlocks(Voll::kHoldOwnerCe, 1, ai));
    EXPECT("an owner with nothing outstanding does not block", !Stark::InvokeBlocks(ui, 0, ai));
    EXPECT("the codes stay apart from ProcessEvent's and the mailbox's",
           Stark::kInvokeHeldByOther < -11 && Stark::kInvokeDroppedOwnerLeft < -11 && Stark::kInvokeNeedsGameThread < -11
           && Stark::kInvokeHeldByOther != Stark::kInvokeDroppedOwnerLeft
           && Stark::kInvokeDroppedOwnerLeft != Stark::kInvokeNeedsGameThread);

    using Voll::InvokeRefusedForBackground;
    EXPECT("an ordinary function is allowed", InvokeRefusedForBackground("GetHealth", 0).empty());
    EXPECT("a native static helper is allowed", InvokeRefusedForBackground("Add_IntInt", 0x00002401).empty());
    EXPECT("any network RPC is refused by its flag", !InvokeRefusedForBackground("ServerFireWeapon", 0x00200040).empty());
    EXPECT("a client RPC is refused by its flag", !InvokeRefusedForBackground("ClientSetHealth", 0x01000040).empty());
    EXPECT("the debug camera toggle points to write_debug_camera",
           InvokeRefusedForBackground("ToggleDebugCamera", 0).find("write_debug_camera") != std::string::npos);
    EXPECT("names compare case-insensitively, as the DLL's lookup falls back to",
           !InvokeRefusedForBackground("toggledebugcamera", 0).empty()
           && !InvokeRefusedForBackground("CONSOLECOMMAND", 0).empty());
    for (const char* n : {"SwitchLevel", "LocalTravel", "CheatScript", "LaunchURL",
                          "SendToConsole", "ServerExec", "DestroyAllPawnsExceptTarget", "ReturnToMainMenuHost",
                          "ResetLevel", "ConsoleCommand", "ExecuteConsoleCommand", "QuitGame", "Quit", "OpenLevel",
                          "OpenLevelBySoftObjectPtr", "ClientTravel", "ServerTravel", "RestartLevel", "RestartGame",
                          "K2_DestroyActor", "K2_DestroyComponent", "SetLifeSpan", "DestroyTarget", "DestroyAll",
                          "DestroyPawns", "SaveGameToSlot", "AsyncSaveGameToSlot", "DeleteGameInSlot",
                          "EnableDebugCamera", "DisableDebugCamera"})
        EXPECT(n, !InvokeRefusedForBackground(n, 0).empty());
    EXPECT("a name only containing a listed one is allowed (whole names only)",
           InvokeRefusedForBackground("QuitGameMenuOpened", 0).empty()
           && InvokeRefusedForBackground("OnSaveGameToSlotDone", 0).empty());

    // [INVOKE-DENY-INDIRECTION] Functions that reach the refused effects BY NAME, and online-service writes that
    // FUNC_Net does not mark (names from UE's KismetSystemLibrary.h, GameplayStatics.h and OnlineSubsystemUtils).
    for (const char* n : {"K2_SetTimer", "K2_SetTimerForNextTick", "K2_SetTimerDelegate", "K2_SetTimerForNextTickDelegate"})
        EXPECT((std::string("a timer by name or event is refused: ") + n).c_str(), !InvokeRefusedForBackground(n, 0).empty());
    for (const char* n : {"SetObjectPropertyByName", "SetIntPropertyByName", "SetStructurePropertyByName",
                          "SetVector3fPropertyByName", "SetTextPropertyByName", "SetCollisionProfileNameProperty"})
        EXPECT((std::string("a property setter by name is refused: ") + n).c_str(),
               !InvokeRefusedForBackground(n, 0).empty());
    EXPECT("a Blueprint's ubergraph entry is refused (any suffix)",
           !InvokeRefusedForBackground("ExecuteUbergraph_BP_PlayerCharacter", 0).empty()
           && !InvokeRefusedForBackground("ExecuteUbergraph", 0).empty());
    EXPECT("RemovePlayer is refused (bDestroyPawn destroys the pawn)", !InvokeRefusedForBackground("RemovePlayer", 0).empty());
    for (const char* n : {"WriteProgress", "WriteLeaderboardInteger", "CreateProxyObjectForFlush",
                          "CreateProxyObjectForInAppPurchase", "CreateProxyObjectForInAppPurchaseCheckout",
                          "CreateProxyObjectForInAppPurchaseRestoreOwnedProducts"})
        EXPECT((std::string("an online-service write is refused: ") + n).c_str(),
               !InvokeRefusedForBackground(n, 0).empty());
    // [MCP-WRITE-GRANTS-2026-11-14] From the UE 4.18-5.8 engine sources, names an obvious-name list misses. UE4 and
    // 5.0-5.6 write achievements through WriteAchievementProgress (WriteProgress is 5.5+); the save slot's
    // local-player twins; RemoteEvent calls any function by name on the level scripts; SetBind binds a key to any
    // console command; EditTextPropertySourceString and the timeline's AddInterp* write a property by name; a
    // streaming level's load or unload invalidates addresses as a level change does.
    for (const char* n : {"WriteAchievementProgress", "SaveGameToSlotForLocalPlayer",
                          "AsyncSaveGameToSlotForLocalPlayer", "RemoteEvent", "SetBind", "EditTextPropertySourceString",
                          "AddInterpFloat", "AddInterpVector", "AddInterpLinearColor", "LoadStreamLevel",
                          "LoadStreamLevelBySoftObjectPtr", "UnloadStreamLevel", "UnloadStreamLevelBySoftObjectPtr"})
        EXPECT((std::string("phase 1b's scan: refused ") + n).c_str(), !InvokeRefusedForBackground(n, 0).empty());
    // The same level load and unload under other names (UE 5.8: CheatManager's exec trio, ULevelStreaming's
    // setters, ULevelStreamingDynamic's and ILevelInstanceInterface's level instances).
    for (const char* n : {"StreamLevelIn", "StreamLevelOut", "OnlyLoadLevel", "SetShouldBeLoaded",
                          "SetIsRequestingUnloadAndRemoval", "LoadLevelInstance", "LoadLevelInstanceBySoftObjectPtr",
                          "UnloadLevelInstance"})
        EXPECT((std::string("a level load or unload is refused: ") + n).c_str(),
               !InvokeRefusedForBackground(n, 0).empty());
    // An async action's Activate does the online-service write, the session join or the save its factory set up.
    // Refused by the resolved full name: UActorComponent::Activate is an everyday function of the same name.
    EXPECT("an async action's Activate is refused by its full name",
           !InvokeRefusedForBackground("Activate", 0, "//Script/Engine/BlueprintAsyncActionBase.Activate").empty()
           && !InvokeRefusedForBackground("Activate", 0, "//Script/Engine/OnlineBlueprintCallProxyBase.Activate").empty());
    EXPECT("control: a component's Activate, or one with no full name read, is allowed",
           InvokeRefusedForBackground("Activate", 0, "//Script/Engine/ActorComponent.Activate").empty()
           && InvokeRefusedForBackground("Activate", 0).empty());
    EXPECT("controls: reading a timer, an ordinary setter, a name merely containing a family are allowed",
           InvokeRefusedForBackground("K2_GetTimerRemainingTime", 0).empty()
           && InvokeRefusedForBackground("SetHealth", 0).empty()
           && InvokeRefusedForBackground("OnTimerSet", 0).empty()
           && InvokeRefusedForBackground("MyExecuteUbergraphHelper", 0).empty()
           && InvokeRefusedForBackground("GetObjectPropertyByNameCount", 0).empty());
}

// [MCP-WRITE-GRANTS-2026-11-14] A parameter that hands the engine a function, an event or a property to reach
// by name. Fields in Ubel::ParamField's shape, as CaptureParamLayout reads them.
static Ubel::ParamField PF(const char* name, const char* type, const char* structType = "", const char* objClass = "",
                           std::vector<Ubel::ParamField> sub = {}) {
    Ubel::ParamField f;
    f.name = name;
    f.typeName = type;
    f.structType = structType;
    f.objClass = objClass;
    f.sub = std::move(sub);
    return f;
}

static void Test_Voll_InvokeParamIndirection() {
    using Voll::InvokeParamIndirection;
    // A latent function's LatentActionInfo names the function the engine calls on CallbackTarget when it finishes: any
    // function, refused ones included. Refused for every background invoke, a grant or not.
    const std::vector<Ubel::ParamField> delay = {
        PF("WorldContextObject", "ObjectProperty", "", "Object"), PF("Duration", "FloatProperty"),
        PF("LatentInfo", "StructProperty", "LatentActionInfo", "",
           {PF("Linkage", "IntProperty"), PF("UUID", "IntProperty"), PF("ExecutionFunction", "NameProperty"),
            PF("CallbackTarget", "ObjectProperty", "", "Object")})};
    EXPECT("params * : a latent function is refused, per call", !InvokeParamIndirection(delay, false).empty());
    EXPECT("params * : and under a grant", !InvokeParamIndirection(delay, true).empty());

    // Under a grant only: the per-call prompt shows every argument, a grant's prompt none of the later ones.
    const std::vector<Ubel::ParamField> clearTimer = {PF("Object", "ObjectProperty", "", "Object"),
                                                      PF("FunctionName", "StrProperty")};
    EXPECT("params * : a string naming a function is refused under a grant",
           !InvokeParamIndirection(clearTimer, true).empty());
    EXPECT("params: and allowed per call (K2_GetTimerRemainingTime's shape is a read)",
           InvokeParamIndirection(clearTimer, false).empty());
    for (const char* type : {"DelegateProperty", "MulticastDelegateProperty", "MulticastInlineDelegateProperty",
                             "MulticastSparseDelegateProperty", "FieldPathProperty"})
        EXPECT((std::string("params * : under a grant, refused: ") + type).c_str(),
               !InvokeParamIndirection(std::vector<Ubel::ParamField>{PF("Target", type)}, true).empty());
    EXPECT("params * : a UFunction object parameter is refused under a grant",
           !InvokeParamIndirection(std::vector<Ubel::ParamField>{PF("Func", "ObjectProperty", "", "Function")}, true)
                .empty());
    for (const char* name : {"EventName", "PropertyName", "InFunctionName", "Command", "DelegateName", "CallbackName",
                             "FuncToCall"})
        EXPECT((std::string("params * : under a grant, a name-like parameter is refused: ") + name).c_str(),
               !InvokeParamIndirection(std::vector<Ubel::ParamField>{PF(name, "NameProperty")}, true).empty());
    EXPECT("params * : a struct member naming an event is refused under a grant (the members are walked)",
           !InvokeParamIndirection(std::vector<Ubel::ParamField>{
               PF("Info", "StructProperty", "MyInfo", "", {PF("Inner", "StructProperty", "MyInner", "",
                                                                {PF("EventName", "StrProperty")})})}, true).empty());
    // A struct that wraps a name (FGameplayTag EventTag: its one member is TagName) names an event by its
    // parameter's name; SendGameplayEventToActor fires any gameplay event that way.
    EXPECT("params * : under a grant, a struct parameter named for an event is refused",
           !InvokeParamIndirection(std::vector<Ubel::ParamField>{
               PF("Actor", "ObjectProperty", "", "Actor"),
               PF("EventTag", "StructProperty", "GameplayTag", "", {PF("TagName", "NameProperty")})}, true).empty());
    EXPECT("params: and allowed per call", InvokeParamIndirection(std::vector<Ubel::ParamField>{
               PF("EventTag", "StructProperty", "GameplayTag", "", {PF("TagName", "NameProperty")})}, false).empty());
    // Controls: the everyday names (a socket, a bone, a level, a tag) and non-string types pass, granted or not.
    const std::vector<Ubel::ParamField> everyday = {
        PF("SocketName", "NameProperty"), PF("BoneName", "NameProperty"), PF("LevelName", "NameProperty"),
        PF("Tag", "NameProperty"), PF("Description", "StrProperty"), PF("Health", "FloatProperty"),
        PF("FunctionCount", "IntProperty"), PF("Target", "ObjectProperty", "", "Actor"),
        PF("Where", "StructProperty", "Vector", "", {PF("X", "DoubleProperty")})};
    EXPECT("params: everyday parameters pass under a grant", InvokeParamIndirection(everyday, true).empty());
    EXPECT("params: and per call", InvokeParamIndirection(everyday, false).empty());
    EXPECT("params: no parameters pass", InvokeParamIndirection(std::vector<Ubel::ParamField>{}, true).empty());
}

static void Test_Voll_HoldLedger() {
    // [PIPE-PER-PROCESS-2026-11-06] Who holds each gameplay hold, so an AI working through the MCP server
    // never replaces or ends the UI's.
    Voll::HoldLedger ledger;
    EXPECT("ledger: a hold nobody set has no owner", ledger.Owner("god_mode") == Voll::kHoldOwnerNone);
    ledger.SetOwner("god_mode", 1234);
    ledger.SetOwner("time:global", 1234);
    ledger.SetOwner("fly", Voll::kHoldOwnerCe);
    EXPECT("ledger: an owner is kept", ledger.Owner("god_mode") == 1234);
    auto mine = ledger.OwnedBy(1234);
    std::sort(mine.begin(), mine.end());
    EXPECT("ledger * : OwnedBy lists exactly that owner's holds (what its leaving releases)",
           mine == std::vector<std::string>({"god_mode", "time:global"}));
    ledger.SetOwner("god_mode", Voll::kHoldOwnerNone);
    EXPECT("ledger: no owner forgets the hold", ledger.Owner("god_mode") == Voll::kHoldOwnerNone
           && ledger.OwnedBy(1234).size() == 1 && ledger.Snapshot().size() == 2);
    EXPECT("ledger: one lock per hold, the same lock each time",
           &ledger.LockFor("fly") == &ledger.LockFor("fly") && &ledger.LockFor("fly") != &ledger.LockFor("god_mode"));

    // The if_free rule.
    EXPECT("if_free: a hold that is off is free whoever is named", !Voll::HeldByOther(false, 99, 1234));
    EXPECT("if_free: the caller's own hold is free to change", !Voll::HeldByOther(true, 1234, 1234));
    EXPECT("if_free * : another client's active hold is refused", Voll::HeldByOther(true, 99, 1234));
    EXPECT("if_free * : CE's active hold is refused", Voll::HeldByOther(true, Voll::kHoldOwnerCe, 1234));
    EXPECT("if_free * : an active hold with no recorded owner is refused (it may be the user's)",
           Voll::HeldByOther(true, Voll::kHoldOwnerNone, 1234));

    // What a request changes.
    const std::vector<std::string> none;
    auto changed = [&](const char* json, const std::vector<std::string>& jobs = {}) {
        const auto j = nlohmann::json::parse(json);
        return Voll::HoldsChangedBy(j.value("cmd", std::string()), j, jobs);
    };
    EXPECT("holds: god mode", changed(R"({"cmd":"set_god_mode","enable":true})")
           == std::vector<std::string>({"god_mode"}));
    EXPECT("holds: a movement knob names itself", changed(R"({"cmd":"reset_movement","knob":"jump"})")
           == std::vector<std::string>({"movement:jump"}));
    EXPECT("holds * : an unknown knob names no hold (a made-up name would grow the ledger)",
           changed(R"({"cmd":"set_movement_multiplier","knob":"warp"})").empty());
    EXPECT("holds: a time lane defaults to global, as the handler does",
           changed(R"({"cmd":"set_time_dilation","value":0.5})") == std::vector<std::string>({"time:global"})
           && changed(R"({"cmd":"reset_time_dilation","target":"pawn"})") == std::vector<std::string>({"time:pawn"}));
    EXPECT("holds: a force-field job is its class and field",
           changed(R"({"cmd":"force_field","class_name":"BP_Hero_C","field_name":"bGodMode"})")
           == std::vector<std::string>({"force_field:BP_Hero_C::bGodMode"}));
    // [FIXED-ARRAY-REST-2026-12-23] An array's first value has two names, and one lock and one owner.
    EXPECT("holds * : the first value of an array is one hold by either of its names",
           changed(R"({"cmd":"force_field","class_name":"Gun","field_name":"Ammo[0]"})")
           == std::vector<std::string>({"force_field:Gun::Ammo"})
           && changed(R"({"cmd":"reset_field","class_name":"Gun","field_name":"Ammo[0]"})")
           == std::vector<std::string>({"force_field:Gun::Ammo"}));
    EXPECT("holds: any other value is its own",
           changed(R"({"cmd":"force_field","class_name":"Gun","field_name":"Ammo[10]"})")
           == std::vector<std::string>({"force_field:Gun::Ammo[10]"})
           && changed(R"({"cmd":"force_field","class_name":"Gun","field_name":"[0]"})")
           == std::vector<std::string>({"force_field:Gun::[0]"}));
    EXPECT("holds * : reset_all_fields changes every job there is",
           changed(R"({"cmd":"reset_all_fields"})", {"A::x", "B::y"})
           == std::vector<std::string>({"force_field:A::x", "force_field:B::y"}));
    EXPECT("holds: a read changes none", changed(R"({"cmd":"get_protect_state"})").empty()
           && changed(R"({"cmd":"fly_get_state"})").empty());
    // [MCP-WRITE-GRANTS-2026-11-14] The UI's Console panel runs ToggleDebugCamera through invoke_function. Missed
    // by the ledger, the camera it turned on would stay named for whoever held it before -- an AI session, whose end
    // would then turn the user's camera off -- or for CE after CE's OFF.
    const std::vector<std::string> camera{"debug_camera"};
    EXPECT("holds * : an invoke of the debug camera's own functions changes the camera, whatever the case",
           changed(R"({"cmd":"invoke_function","func_name":"ToggleDebugCamera"})") == camera
           && changed(R"({"cmd":"invoke_function","func_name":"enabledebugcamera"})") == camera
           && changed(R"({"cmd":"invoke_function","func_name":"DisableDebugCamera"})") == camera);
    // A background client (the MCP server) is refused these before they run
    // (InvokeRefusedForBackground, "use write_debug_camera"); counted as a hold change, its if_free check would answer
    // first and the AI would lose that pointer.
    EXPECT("holds * : a background client's invoke of them names no hold: it never runs",
           changed(R"({"cmd":"invoke_function","func_name":"ToggleDebugCamera","background":true})").empty()
           && changed(R"({"cmd":"invoke_function","func_name":"ToggleDebugCamera","background":false})") == camera);
    EXPECT("holds: any other invoke changes none",
           changed(R"({"cmd":"invoke_function","func_name":"Jump"})").empty()
           && changed(R"({"cmd":"invoke_function","func_name":"ToggleDebugCameraEx"})").empty()
           && changed(R"({"cmd":"invoke_function"})").empty());
    EXPECT("holds: every toggle is covered",
           changed(R"({"cmd":"set_foreground_lock"})").size() == 1 && changed(R"({"cmd":"fly_set"})").size() == 1
           && changed(R"({"cmd":"set_debug_camera"})").size() == 1
           && changed(R"({"cmd":"reset_gravity_direction"})").size() == 1);

    // Who holds it, as a client reads it.
    const auto client = Voll::HoldOwnerJson(1234, 1234, true);
    EXPECT("holder json: a client with its pid, background, and 'you' for its own",
           client.value("kind", std::string()) == "client" && client.value("pid", 0) == 1234
           && client.value("background", false) && client.value("you", false));
    const auto other = Voll::HoldOwnerJson(1234, 99, false);
    EXPECT("holder json: another's is not 'you'", !other.value("you", true) && !other.value("background", true));
    EXPECT("holder json: CE and nobody",
           Voll::HoldOwnerJson(Voll::kHoldOwnerCe, 99, false).value("kind", std::string()) == "ce"
           && Voll::HoldOwnerJson(Voll::kHoldOwnerNone, 99, false).value("kind", std::string()) == "none"
           && !Voll::HoldOwnerJson(Voll::kHoldOwnerNone, Voll::kHoldOwnerNone, false).value("you", true));
    const auto unread = Voll::HoldOwnerJson(Voll::ClientOwnerKey(0, 7), 1, false);
    EXPECT("holder json: a client whose pid was not read has no pid", !unread.contains("pid"));
}

static void Test_Voll_ClassifyFirstInstance() {
    using FI = Voll::FirstInstance;
    const DWORD self = 4242, other = 77;
    EXPECT("a fresh name: sole", Voll::ClassifyFirstInstance(0, self, self) == FI::Sole);
    EXPECT("instances already there, all ours: shared in this process",
           Voll::ClassifyFirstInstance(ERROR_ALREADY_EXISTS, self, self) == FI::SharedInProcess);
    // GetNamedPipeServerProcessId on a SERVER handle names the name's first creator.
    EXPECT("another process created the name first: foreign",
           Voll::ClassifyFirstInstance(ERROR_ALREADY_EXISTS, other, self) == FI::ForeignCreator);
    EXPECT("a foreign creator wins even without ERROR_ALREADY_EXISTS",
           Voll::ClassifyFirstInstance(0, other, self) == FI::ForeignCreator);
    EXPECT("creator unknown, name taken: shared, not foreign",
           Voll::ClassifyFirstInstance(ERROR_ALREADY_EXISTS, 0, self) == FI::SharedInProcess);
    EXPECT("creator unknown, name fresh: sole", Voll::ClassifyFirstInstance(0, 0, self) == FI::Sole);
}

// [PIPE-PER-PROCESS-2026-11-06] An owner is a client PROCESS.
static void Test_Voll_ClientOwnerKey() {
    EXPECT("two lanes of one process are one owner", Voll::ClientOwnerKey(4242, 1) == Voll::ClientOwnerKey(4242, 2));
    EXPECT("two processes are two owners", Voll::ClientOwnerKey(4242, 1) != Voll::ClientOwnerKey(77, 1));
    EXPECT("a pid is its own key", Voll::ClientOwnerKey(4242, 9) == 4242u);
    EXPECT("pid unread: each connection owns alone", Voll::ClientOwnerKey(0, 5) != Voll::ClientOwnerKey(0, 6));
    EXPECT("pid unread never collides with a pid", Voll::ClientOwnerKey(0, 4242) != Voll::ClientOwnerKey(4242, 1));
    EXPECT("never names no owner", Voll::ClientOwnerKey(0, 0) != Schlacht::kOwnerNone);
    EXPECT("never CE", Voll::ClientOwnerKey(0xFFFFFFFFu, 3) != Schlacht::kOwnerCe
                      && Voll::ClientOwnerKey(0, 3) != Schlacht::kOwnerCe);
}

// [PIPE-PER-PROCESS-2026-11-06] A departing client releases only its own claim on See-through.
// [SEETHRU-HANDOFF-LEFTOVER] A copy that handed over cannot restore the actors its shutdown's OFF left hidden on a
// stalled game thread. The later copy takes the record: every actor moves, in batches, and an un-hide that may still
// run leaves the queued set with it.
// [SEETHRU-HANDOFF-LEFTOVER] A tick that overwrote the record with its result would drop the actors adopted while it
// waited on the game thread, leaving them hidden with nothing tracking them.
static void Test_Schlacht_TickKeepsWhatWasAdded() {
    std::printf("Test_Schlacht_TickKeepsWhatWasAdded\n");
    const std::unordered_set<uintptr_t> snapshot = { 0x1000, 0x2000 };
    const std::unordered_set<uintptr_t> now = { 0x1000, 0x2000, 0x9000 };   // 0x9000 adopted mid-tick
    std::unordered_set<uintptr_t> applied = { 0x1000 };                      // the tick un-hid 0x2000
    Schlacht::KeepAddedDuringTick(applied, now, snapshot);
    EXPECT("* tick: an actor adopted while it ran stays in the record", applied.count(0x9000) == 1);
    EXPECT("tick: what it un-hid stays out", applied.count(0x2000) == 0);
    EXPECT("tick: what it kept stays in", applied.count(0x1000) == 1 && applied.size() == 2);
}

static void Test_Schlacht_HandOverRecord() {
    std::printf("Test_Schlacht_HandOverRecord\n");
    std::unordered_set<uintptr_t> hidden = { 0x1000, 0x2000, 0x3000 }, queued = { 0x2000 };
    uint64_t out[4] = {};
    EXPECT("* hand-over: a batch of 2 moves 2 actors", Schlacht::TakeHiddenRecord(hidden, queued, out, 2) == 2);
    EXPECT("* hand-over: ...and leaves 1 in the record", hidden.size() == 1);
    const int32_t last = Schlacht::TakeHiddenRecord(hidden, queued, out + 2, 2);
    EXPECT("* hand-over: the next call moves the rest", last == 1 && hidden.empty());
    std::unordered_set<uint64_t> got(out, out + 3);
    EXPECT("* hand-over: every actor moved, none twice", got.size() == 3 && got.count(0x1000) && got.count(0x2000)
                                                         && got.count(0x3000));
    EXPECT("* hand-over: a moved actor's queued un-hide leaves with it", queued.empty());
    EXPECT("hand-over: an empty record moves nothing", Schlacht::TakeHiddenRecord(hidden, queued, out, 4) == 0);
    std::unordered_set<uintptr_t> one = { 0x4000 }, none;
    EXPECT("hand-over: a batch of 0 moves nothing", Schlacht::TakeHiddenRecord(one, none, out, 0) == 0 && one.size() == 1);
}

static void Test_Schlacht_Owners() {
    using R = Schlacht::OwnerRelease;
    const uint64_t ui = Voll::ClientOwnerKey(4242, 1), rig = Voll::ClientOwnerKey(77, 2), ce = Schlacht::kOwnerCe;
    {
        // [MCP-WRITE-GRANTS-2026-11-14] seethrough_get_state's `you`: whether the asking client holds a claim.
        std::vector<uint64_t> o;
        Schlacht::ClaimOwner(o, ce);
        Schlacht::ClaimOwner(o, ui);
        EXPECT("a client that claimed holds a claim", Schlacht::HasOwner(o, ui) && Schlacht::HasOwner(o, ce));
        EXPECT("a client that never claimed holds none", !Schlacht::HasOwner(o, rig));
        EXPECT("no owner is never anyone's claim", !Schlacht::HasOwner(o, Schlacht::kOwnerNone));
    }
    {
        std::vector<uint64_t> o;
        Schlacht::ClaimOwner(o, ce);
        Schlacht::ClaimOwner(o, ui);
        EXPECT("CE and the UI hold it, the UI leaves: CE still holds it",
               Schlacht::ReleaseOwner(o, ui, false) == R::StillHeld && o.size() == 1 && o[0] == ce);
    }
    {
        std::vector<uint64_t> o;
        Schlacht::ClaimOwner(o, ui);
        EXPECT("only the UI holds it, the UI leaves: off", Schlacht::ReleaseOwner(o, ui, false) == R::TurnOff && o.empty());
    }
    {
        std::vector<uint64_t> o;
        Schlacht::ClaimOwner(o, ce);
        EXPECT("a client that never claimed leaves: nothing changes (it used to turn CE's off)",
               Schlacht::ReleaseOwner(o, rig, false) == R::NotHeld && o.size() == 1);
        std::vector<uint64_t> none;
        EXPECT("nobody holds it, a client leaves: nothing to do", Schlacht::ReleaseOwner(none, rig, false) == R::NotHeld);
    }
    {
        std::vector<uint64_t> o;
        Schlacht::ClaimOwner(o, ui);
        EXPECT("one lane leaves while the other stays: the process keeps its claim",
               Schlacht::ReleaseOwner(o, ui, true) == R::StillHeld && o.size() == 1);
        EXPECT("then the last lane leaves: off", Schlacht::ReleaseOwner(o, ui, false) == R::TurnOff && o.empty());
    }
    {
        std::vector<uint64_t> o;
        Schlacht::ClaimOwner(o, ui);
        Schlacht::ClaimOwner(o, ui);
        EXPECT("claiming twice keeps one claim", o.size() == 1);
        Schlacht::ClaimOwner(o, Schlacht::kOwnerNone);
        EXPECT("kOwnerNone is never recorded", o.size() == 1);
    }
    {
        std::vector<uint64_t> o;
        Schlacht::ClaimOwner(o, ui);
        Schlacht::ClaimOwner(o, rig);
        EXPECT("two clients hold it, one leaves: the other still holds it",
               Schlacht::ReleaseOwner(o, rig, false) == R::StillHeld && o.size() == 1 && o[0] == ui);
    }
}

// [SHUTDOWN-SEETHRU-WAIT] A trace or an un-hide that did not run must not cost the hidden record. A cut LineTrace read
// as "nothing occludes" would make the tick un-hide and drop every recorded actor, and an un-hide that never ran would
// drop its actor anyway -- either way an actor stays hidden with nothing left to restore it.
static void Test_Schlacht_FailedDispatchKeepsTheRecord() {
    EXPECT("DIFF: every trace ran, no stop: apply the diff", Schlacht::ShouldApplyOccluderDiff(false, false));
    EXPECT("DIFF ⭐: a trace did not run (cut, timed out, no hook): leave the record alone",
           !Schlacht::ShouldApplyOccluderDiff(true, false));
    EXPECT("DIFF ⭐: a stop is under way: leave it to the disabler", !Schlacht::ShouldApplyOccluderDiff(false, true));
    EXPECT("DIFF: both", !Schlacht::ShouldApplyOccluderDiff(true, true));

    EXPECT("UNHIDE: it ran (0): drop it from the record", !Schlacht::UnhideLeftItHidden(0));
    EXPECT("UNHIDE: never attempted (not an actor / no setter): drop it, as before",
           !Schlacht::UnhideLeftItHidden(Schlacht::kHideNotAttempted));
    EXPECT("UNHIDE ⭐: timed out or cut (-5), still queued -- Stark::Shutdown may answer it unrun: keep it",
           Schlacht::UnhideLeftItHidden(-5));
    EXPECT("UNHIDE ⭐: the hook was down (-7): it never ran: keep it", Schlacht::UnhideLeftItHidden(-7));
    EXPECT("UNHIDE ⭐: a background worker with no hook (-8): keep it", Schlacht::UnhideLeftItHidden(-8));
    // -4 is the one failure that RAN: the call entered the engine and faulted there. Kept, it would be retried every
    // 100 ms tick for as long as See-through stays on (a stale actor that still passes the class check faults every
    // time).
    EXPECT("UNHIDE ⭐: it faulted inside the call (-4): a retry faults again: drop it, as before",
           !Schlacht::UnhideLeftItHidden(-4));

    // An actor whose un-hide did not run may still be un-hidden by the queued call: if it still occludes, hide it again.
    EXPECT("REHIDE ⭐: still occluding, its un-hide may still run: hide it again", Schlacht::RehideOnTick(true, true));
    EXPECT("REHIDE: still occluding, no un-hide pending: it is hidden, no call", !Schlacht::RehideOnTick(true, false));
    EXPECT("REHIDE: no longer occluding: it is un-hidden, not hidden", !Schlacht::RehideOnTick(false, true)
           && !Schlacht::RehideOnTick(false, false));
}

// [PIPE-PER-PROCESS-2026-11-06] A watch is its connection's, and its thread never touches the pipe.
static void Test_Kanne_WatchKeyAndSlot() {
    using Kanne::WatchKey;
    struct Dummy { int v; };
    std::unordered_map<WatchKey, Dummy, Kanne::WatchKeyHash> table;
    table[WatchKey{1, 0x1000}] = Dummy{1};
    table[WatchKey{2, 0x1000}] = Dummy{2};
    table[WatchKey{1, 0x2000}] = Dummy{3};
    EXPECT("two connections watching one address are two watches", table.size() == 3);
    EXPECT("connection 2's key does not find connection 1's watch",
           table.find(WatchKey{2, 0x2000}) == table.end() && table.at(WatchKey{1, 0x1000}).v == 1);
    EXPECT("CountOwned counts one connection's watches", Kanne::CountOwned(table, 1) == 2
                                                         && Kanne::CountOwned(table, 2) == 1
                                                         && Kanne::CountOwned(table, 3) == 0);

    Kanne::WatchSlot slot;
    Kanne::WatchSlot::Sample s;
    EXPECT("nothing read yet: nothing to send", !slot.TakeLatest(s));
    const uint8_t a[2] = {1, 2}, b[2] = {3, 4}, c[2] = {5, 6};
    slot.Publish(a, 2, 100);
    slot.Publish(b, 2, 200);
    slot.Publish(c, 2, 300);
    EXPECT("the handler sends the latest read", slot.TakeLatest(s) && s.bytes.size() == 2 && s.bytes[0] == 5
                                                && s.timestampMs == 300);
    EXPECT("...and says how many reads it stands for", s.samples == 3);
    EXPECT("...once", !slot.TakeLatest(s));

    Kanne::WatchSlot quick;
    const auto t0 = std::chrono::steady_clock::now();
    EXPECT("an interval wait not stopped says read again", quick.WaitInterval(std::chrono::milliseconds(30)));
    EXPECT("...after the interval", std::chrono::steady_clock::now() - t0 >= std::chrono::milliseconds(25));

    // A stop wakes a thread waiting out a ten-minute interval: its join takes as long as the wake, not the interval.
    Kanne::WatchSlot longSlot;
    bool readAgain = true;
    std::thread waiter([&] { readAgain = longSlot.WaitInterval(std::chrono::milliseconds(600000)); });
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    const auto t1 = std::chrono::steady_clock::now();
    longSlot.RequestStop();
    waiter.join();
    const auto joinedIn = std::chrono::steady_clock::now() - t1;
    EXPECT("a stop wakes a ten-minute interval at once", joinedIn < std::chrono::milliseconds(500));
    EXPECT("...and the woken thread stops reading", !readAgain);
}

static void Test_Voll_DecideStart_SelfPidIsNotSpecialCasedAway() {
    using SA = Voll::StartAction;
    // Guard the guard: "holderPid == selfPid" must be a real comparison, not a stand-in for
    // "some pid is known". A different known pid has to reach a DIFFERENT answer, or
    // AlreadyOurs would swallow every held pipe, leaving a held pipe unwatched.
    EXPECT("self and other differ", Voll::DecideStart(true, 100, 100) != Voll::DecideStart(true, 101, 100));
    EXPECT("self is AlreadyOurs", Voll::DecideStart(true, 100, 100) == SA::AlreadyOurs);
    EXPECT("other is DeferAndWatch", Voll::DecideStart(true, 101, 100) == SA::DeferAndWatch);
}

// ----- TryStrToAddr ----------------------------------------------------------

static void Test_TryStrToAddr_AcceptsValidHex() {
    uintptr_t v = 0;
    EXPECT("0x prefix",       Renge::TryStrToAddr("0x1F809E08FB0", v));
    EXPECT_EQ_U64("0x1F809E08FB0", v, 0x1F809E08FB0ULL);

    v = 0;
    EXPECT("0X prefix uppercase", Renge::TryStrToAddr("0X1f809e08fb0", v));
    EXPECT_EQ_U64("0X1f809e08fb0", v, 0x1F809E08FB0ULL);

    v = 0;
    EXPECT("no prefix",       Renge::TryStrToAddr("1A2B3C", v));
    EXPECT_EQ_U64("1A2B3C", v, 0x1A2B3CULL);

    v = 0;
    EXPECT("zero",            Renge::TryStrToAddr("0x0", v));
    EXPECT_EQ_U64("zero=0", v, 0ULL);

    v = 0;
    EXPECT("max 64-bit",      Renge::TryStrToAddr("0xFFFFFFFFFFFFFFFF", v));
    EXPECT_EQ_U64("max 64-bit", v, 0xFFFFFFFFFFFFFFFFULL);

    v = 0;
    EXPECT("trailing whitespace tolerated", Renge::TryStrToAddr("0x1234 ", v));
    EXPECT_EQ_U64("trailing space", v, 0x1234ULL);
}

static void Test_TryStrToAddr_RejectsCePlaceholder() {
    // The Squirrel With A Gun crash: UI sent unsubstituted "0x[ply_base]"
    uintptr_t v = 0xDEADBEEF;
    EXPECT("rejects 0x[ply_base]", !Renge::TryStrToAddr("0x[ply_base]", v));
    EXPECT("outAddr untouched on failure", v == 0xDEADBEEF);
}

static void Test_TryStrToAddr_RejectsTrailingGarbage() {
    uintptr_t v = 0;
    EXPECT("rejects 0x123junk",   !Renge::TryStrToAddr("0x123junk", v));
    EXPECT("rejects 0xABC]",      !Renge::TryStrToAddr("0xABC]", v));
    EXPECT("rejects 0x12 0x34",   !Renge::TryStrToAddr("0x12 0x34", v));
}

static void Test_TryStrToAddr_RejectsEmpty() {
    uintptr_t v = 0;
    EXPECT("rejects empty",       !Renge::TryStrToAddr("", v));
    EXPECT("rejects whitespace",  !Renge::TryStrToAddr("   ", v));
    EXPECT("rejects 0x alone",    !Renge::TryStrToAddr("0x", v));
}

static void Test_TryStrToAddr_RejectsNonHex() {
    uintptr_t v = 0;
    EXPECT("rejects ply_base",    !Renge::TryStrToAddr("ply_base", v));
    EXPECT("rejects -1",          !Renge::TryStrToAddr("-1", v));
    EXPECT("rejects negative hex",!Renge::TryStrToAddr("-0x1", v));
    EXPECT("rejects null literal",!Renge::TryStrToAddr("null", v));
}

static void Test_StrToAddr_NoexceptZeroOnFailure() {
    // Legacy convenience wrapper must not throw on any input.
    EXPECT_EQ_U64("malformed → 0",         Renge::StrToAddr("0x[ply_base]"), 0ULL);
    EXPECT_EQ_U64("empty → 0",             Renge::StrToAddr(""), 0ULL);
    EXPECT_EQ_U64("ply_base → 0",          Renge::StrToAddr("ply_base"), 0ULL);
    EXPECT_EQ_U64("valid still parses",    Renge::StrToAddr("0xCAFE"), 0xCAFEULL);
}

// ----- Scharf::IsAlignmentSuspicious --------------------------------

static void Test_Alignment_PointerProperties_Need8() {
    // Pointer-shaped fields at 8-aligned offsets — never suspicious.
    EXPECT("ObjectProperty @ 0x10 OK",      !Scharf::IsAlignmentSuspicious("ObjectProperty", 0x10, 8, false));
    EXPECT("ClassProperty @ 0x40 OK",       !Scharf::IsAlignmentSuspicious("ClassProperty",  0x40, 8, false));
    EXPECT("InterfaceProperty @ 0x18 OK",   !Scharf::IsAlignmentSuspicious("InterfaceProperty", 0x18, 16, false));

    // Misaligned pointer — real concern.
    EXPECT("ObjectProperty @ 0x4 BAD",       Scharf::IsAlignmentSuspicious("ObjectProperty", 0x4, 8, false));
    EXPECT("ArrayProperty @ 0x14 BAD",       Scharf::IsAlignmentSuspicious("ArrayProperty",  0x14, 16, false));
}

static void Test_Alignment_EnumProperty_RespectsElemSize() {
    // Real-world Meltopia / CaravanSandWitch case:
    //   "DefaultUpdateOverlapsMethodDuringLevelStreaming" (EnumProperty) at offset 0x5F
    //   ElemSize = 1 (uint8 enum) — 0x5F % 1 == 0 → not suspicious
    EXPECT("uint8 enum @ 0x5F OK",  !Scharf::IsAlignmentSuspicious("EnumProperty", 0x5F, 1, false));
    EXPECT("uint8 enum @ 0x16A OK", !Scharf::IsAlignmentSuspicious("EnumProperty", 0x16A, 1, false));
    EXPECT("uint8 enum @ 0x99A OK", !Scharf::IsAlignmentSuspicious("EnumProperty", 0x99A, 1, false));
    EXPECT("uint8 enum @ 0x5E OK",  !Scharf::IsAlignmentSuspicious("EnumProperty", 0x5E, 1, false));

    // uint16 enum: alignment 2.
    EXPECT("uint16 enum @ 0x6 OK",  !Scharf::IsAlignmentSuspicious("EnumProperty", 0x6, 2, false));
    EXPECT("uint16 enum @ 0x5 BAD",  Scharf::IsAlignmentSuspicious("EnumProperty", 0x5, 2, false));

    // uint32 enum: alignment 4.
    EXPECT("uint32 enum @ 0xC OK",  !Scharf::IsAlignmentSuspicious("EnumProperty", 0xC, 4, false));
    EXPECT("uint32 enum @ 0xA BAD",  Scharf::IsAlignmentSuspicious("EnumProperty", 0xA, 4, false));
}

static void Test_Alignment_NameProperty_RespectsCpnMode() {
    // Non-CPN: FName = 8 bytes (int32 + int32), aligned to 4.
    //   CaravanSandWitch case: "MipFilter" (NameProperty) at offset 0x3C, ElemSize=8
    //   0x3C % 4 == 0 → not suspicious
    EXPECT("non-CPN FName @ 0x3C OK", !Scharf::IsAlignmentSuspicious("NameProperty", 0x3C, 8, false));
    EXPECT("non-CPN FName @ 0x4 OK",  !Scharf::IsAlignmentSuspicious("NameProperty", 0x4, 8, false));
    EXPECT("non-CPN FName @ 0x3 BAD",  Scharf::IsAlignmentSuspicious("NameProperty", 0x3, 8, false));

    // CPN: FName = 12 bytes, aligned 4 -- the SAME alignment as non-CPN. `class FName` has
    // no alignas, so case-preserving widens it without changing its alignment.
    EXPECT("CPN FName @ 0x10 OK", !Scharf::IsAlignmentSuspicious("NameProperty", 0x10, 12, true));
    // OK on purpose: 0xC is a LEGAL offset for a 12-byte, 4-aligned FName. The UVTD
    // 4.27-CasePreserving template shows FField::NamePrivate=0x28 followed by FlagsPrivate=0x34,
    // i.e. a 4-aligned FName landing on a non-8-aligned offset. Calling that "suspicious" is
    // exactly the false warning this module exists to avoid.
    EXPECT("CPN FName @ 0xC OK", !Scharf::IsAlignmentSuspicious("NameProperty", 0xC, 12, true));
}

static void Test_Alignment_ScalarPrimitives() {
    // BoolProperty / ByteProperty: 1-byte aligned, never suspicious.
    EXPECT("Bool @ 0x1 OK",  !Scharf::IsAlignmentSuspicious("BoolProperty", 0x1, 1, false));
    EXPECT("Byte @ 0x7 OK",  !Scharf::IsAlignmentSuspicious("ByteProperty", 0x7, 1, false));

    // IntProperty / FloatProperty: 4-byte aligned.
    EXPECT("Int @ 0x4 OK",   !Scharf::IsAlignmentSuspicious("IntProperty", 0x4, 4, false));
    EXPECT("Int @ 0x6 BAD",   Scharf::IsAlignmentSuspicious("IntProperty", 0x6, 4, false));

    // Int64Property: 8-byte aligned.
    EXPECT("Int64 @ 0x8 OK", !Scharf::IsAlignmentSuspicious("Int64Property", 0x8, 8, false));
    EXPECT("Int64 @ 0xC BAD", Scharf::IsAlignmentSuspicious("Int64Property", 0xC, 8, false));
}

static void Test_Alignment_OffsetZeroNeverSuspicious() {
    EXPECT("Object @ 0 OK",     !Scharf::IsAlignmentSuspicious("ObjectProperty", 0, 8, false));
    EXPECT("Enum @ 0 OK",       !Scharf::IsAlignmentSuspicious("EnumProperty", 0, 1, false));
    EXPECT("Name CPN @ 0 OK",   !Scharf::IsAlignmentSuspicious("NameProperty", 0, 16, true));
}

static void Test_Alignment_UnknownTypesNotValidated() {
    // StructProperty layout depends on the script struct — skip alignment check.
    EXPECT("Struct @ 0x3 not flagged",
           !Scharf::IsAlignmentSuspicious("StructProperty", 0x3, 32, false));
    // FieldPathProperty / OptionalProperty / unknown types: skip.
    EXPECT("FieldPath @ 0x5 not flagged",
           !Scharf::IsAlignmentSuspicious("FieldPathProperty", 0x5, 16, false));
    EXPECT("OptionalProperty @ 0x9 not flagged",
           !Scharf::IsAlignmentSuspicious("OptionalProperty", 0x9, 8, false));
    EXPECT("garbage type not flagged",
           !Scharf::IsAlignmentSuspicious("GarbageProperty", 0x1, 4, false));
}

static void Test_Alignment_WeakAndSparseDelegate() {
    // FWeakObjectPtr: 2x int32, 4-byte aligned.
    EXPECT("Weak @ 0x4 OK",    !Scharf::IsAlignmentSuspicious("WeakObjectProperty", 0x4, 8, false));
    EXPECT("Weak @ 0x2 BAD",    Scharf::IsAlignmentSuspicious("WeakObjectProperty", 0x2, 8, false));

    // MulticastSparseDelegateProperty: only 1 byte stored on the field.
    EXPECT("SparseDelegate @ 0x5 OK",
           !Scharf::IsAlignmentSuspicious("MulticastSparseDelegateProperty", 0x5, 1, false));
}

// ----- Aura: which deep leaves the static scan index already covers -----------
//
// Value Search's deep pass cannot skip on `depth < 2` alone: "depth 1 is covered
// by the static paths" is true only for ARRAYS. collectStructArrayInner is
// reached solely from the ArrayProperty branch, so a skip on depth alone leaves a
// struct-sided TSet<FStruct> or TMap<K, FStruct> element covered by NEITHER the
// static index nor the deep pass -- an everyday TMap<FName, FItemData> inventory
// count would be unfindable with Deep ON as well as OFF.
//
// The two sibling consumers of the same walker carry their own leaf rule: the
// snapshot path tests `leafName.empty() && depth < 2`, the group scan uses `depth < 1`.
//
// NOTE the rule is pinnable here; the WIRING is not -- no target compiles
// Aura.cpp. The wiring is instead made a COMPILE error by placing
// ContainerLeaf::kind immediately before `depth`, so an un-threaded aggregate
// init binds an int to a scoped enum.

static void Test_Aura_DeepLeafCoverage() {
    using Aura::DeepLeafCoveredByStaticScanIndex;
    using K = Aura::ContainerKind;

    // depth 0 -- the object's own direct fields; always statically indexed.
    EXPECT("depth 0 is covered", DeepLeafCoveredByStaticScanIndex(0, K::Direct, false));
    EXPECT("depth 0 is covered whatever the kind",
           DeepLeafCoveredByStaticScanIndex(0, K::Map, false));

    // depth 1, whole element -- a leaf container's element or a scalar map side.
    // The static paths cover these for EVERY kind.
    EXPECT("array leaf-element covered",  DeepLeafCoveredByStaticScanIndex(1, K::Array, true));
    EXPECT("set leaf-element covered",    DeepLeafCoveredByStaticScanIndex(1, K::Set,   true));
    EXPECT("map scalar side covered",     DeepLeafCoveredByStaticScanIndex(1, K::Map,   true));

    // depth 1, a NAMED field inside a struct element -- covered only for arrays.
    EXPECT("array struct-element field covered (collectStructArrayInner)",
           DeepLeafCoveredByStaticScanIndex(1, K::Array, false));

    // THE DEFECT, both halves.
    EXPECT("set struct-element field is NOT covered",
           !DeepLeafCoveredByStaticScanIndex(1, K::Set, false));
    EXPECT("map struct-side field is NOT covered",
           !DeepLeafCoveredByStaticScanIndex(1, K::Map, false));

    // Nothing static reaches past one level.
    EXPECT("depth 2 array not covered",   !DeepLeafCoveredByStaticScanIndex(2, K::Array, false));
    EXPECT("depth 2 whole-element not covered",
           !DeepLeafCoveredByStaticScanIndex(2, K::Array, true));
    EXPECT("depth 4 not covered",         !DeepLeafCoveredByStaticScanIndex(4, K::Map, false));

    // Unknown is the zero enumerator and must never read as "covered" -- a leaf
    // struct that forgets to set `kind` value-initialises to it, and answering
    // "covered" there would silently skip the struct-sided container leaves.
    EXPECT("Unknown at depth 1 is NOT covered",
           !DeepLeafCoveredByStaticScanIndex(1, K::Unknown, false));
    EXPECT("Unknown is the zero enumerator",
           static_cast<int>(K::Unknown) == 0);
    EXPECT("Array is NOT the zero enumerator",
           static_cast<int>(K::Array) != 0);
}

// ----- Ubel: the class-walk cache bound -------------------------------------
//
// Eviction is illegal in the ENRICHED cache while WalkClassEx returns
// `const ClassInfo&`, but legal in the plain one: WalkClass returns BY VALUE
// (Ubel.h) and every s_walkClassCache touch copies under the mutex, so bounding
// it needs no call-site change.
//
// The LRU itself lives in Ubel.cpp, which no target compiles. What IS pinnable
// is the sizing rule and the cap, and the cap is the number most likely to be
// "tuned" later by someone reading the wrong denominator.

static void Test_Ubel_ClassCacheBound() {
    // 512 is what sizing against "~50x the deepest super chain" gives, and that is
    // the wrong denominator: the working set is the classes touched in ONE scan
    // pass, and the reference log touches 10,046 distinct classes.
    EXPECT("cap is not the 512 that the wrong denominator produced",
           Ubel::kMaxWalkClassCacheEntries != 512);
    EXPECT("cap is 2048", Ubel::kMaxWalkClassCacheEntries == 2048);

    // A bound that cannot bind is the failure mode worth guarding: it would make
    // get_diagnostics report a cap while the map grew forever.
    EXPECT("cap is a real bound", Ubel::kMaxWalkClassCacheEntries > 0);
    EXPECT("cap is below the reference working set, i.e. it actually evicts",
           Ubel::kMaxWalkClassCacheEntries < 10046);
}

static void Test_Ubel_EstimateClassInfoBytes() {
    const size_t base = Ubel::EstimateClassInfoBytes(0, 0, 0, 0, 0);
    EXPECT("an empty ClassInfo still costs its own struct", base == sizeof(ClassInfo));

    // Every input must be additive -- a term dropped from the sum is exactly how
    // a memory counter under-reports and a bound looks unnecessary.
    EXPECT("name length counts",
           Ubel::EstimateClassInfoBytes(10, 0, 0, 0, 0) == base + 10);
    EXPECT("path length counts",
           Ubel::EstimateClassInfoBytes(0, 20, 0, 0, 0) == base + 20);
    EXPECT("super name counts",
           Ubel::EstimateClassInfoBytes(0, 0, 30, 0, 0) == base + 30);
    EXPECT("fields count, scaled by their width",
           Ubel::EstimateClassInfoBytes(0, 0, 0, 7, 40) == base + 280);

    // The dominant term on a real class is the field vector, not the strings.
    const size_t realistic =
        Ubel::EstimateClassInfoBytes(24, 64, 16, 182, sizeof(FieldInfo));
    EXPECT("a 182-field class is dominated by its fields",
           realistic > 182 * sizeof(FieldInfo));
}

// ----- Stark: not re-entering our own ProcessEvent detour --------------------
//
// MinHook patches UObject::ProcessEvent's PROLOGUE, so a caller of
// ours that resolves the address out of an instance's vtable and calls it lands
// in HookedProcessEvent -- on whatever thread it happened to be on. The drain
// there is gated only on "is the queue non-empty", so a pipe lane or the Mimic
// polling thread would execute requests that were queued PRECISELY because a
// caller judged them unsafe off the game thread.
//
// It is not a tight race: a timed-out invoke stays queued deliberately, with its
// own parameter copy, expecting a later drain -- so after one timeout the window
// is open indefinitely.
//
// The guard is not a thread-identity check: a gate that guesses the game thread
// wrong never drains, which times out every game-thread invoke. Our own callers
// call the trampoline instead (ShouldUseTrampoline), as Grausam does.

static void Test_Stark_ShouldUseTrampoline() {
    const uintptr_t kHooked = 0x7FF6'0000'1000ull;
    const uintptr_t kOther  = 0x7FF6'0000'2000ull;

    // The ordinary case: this instance's PE slot IS the patched address.
    EXPECT("trampoline when the slot is the patched address",
           Stark::ShouldUseTrampoline(kHooked, kHooked, true));

    // THE LOAD-BEARING CASE. A class that genuinely OVERRIDES ProcessEvent has a
    // different slot; that slot was never patched, so calling the trampoline for
    // it would silently run the BASE implementation instead of the override.
    // Fail open to the caller's own address.
    EXPECT("NOT the trampoline when the class overrides ProcessEvent",
           !Stark::ShouldUseTrampoline(kOther, kHooked, true));

    // No trampoline to call -- hook never installed, or install failed.
    EXPECT("no trampoline available -> call directly",
           !Stark::ShouldUseTrampoline(kHooked, kHooked, false));

    // Nothing patched yet: there is no address to match against, and a 0 ==  0
    // comparison must not read as agreement.
    EXPECT("nothing hooked -> call directly",
           !Stark::ShouldUseTrampoline(kHooked, 0, true));
    EXPECT("nothing hooked, and the resolved address is 0 too",
           !Stark::ShouldUseTrampoline(0, 0, true));
}

static void Test_Stark_ShouldDrainQueue() {
    // The pre-existing fast path: nothing enqueued, nothing to do.
    EXPECT("empty queue never drains",         !Stark::ShouldDrainQueue(0, false));
    EXPECT("empty queue never drains (ours)",  !Stark::ShouldDrainQueue(0, true));

    // A genuine game-thread tick with work pending.
    EXPECT("game entry with work drains",       Stark::ShouldDrainQueue(1, false));
    EXPECT("game entry with lots of work drains", Stark::ShouldDrainQueue(64, false));

    // THE GUARD. A detour re-entered by a nested dispatch underneath a call WE
    // issued is not a game-thread tick, and draining there runs queued work on our
    // own caller's thread.
    EXPECT("our own re-entry does NOT drain",  !Stark::ShouldDrainQueue(1, true));
    EXPECT("our own re-entry does NOT drain, whatever the depth",
           !Stark::ShouldDrainQueue(64, true));
}

// [STARK-DRAIN-OFF-GAME-THREAD] An engine WORKER thread calls ProcessEvent too, and a drain there runs game-thread work
// off the game thread (a queued ToggleDebugCamera can trip BodyInstance.cpp's IsInGameThread check on a UE 5.8
// Development build). The drain must run on the game thread only -- and the thread must be identified without a
// guess that, wrong, would never drain at all.
static void Test_Stark_DrainOnGameThreadOnly() {
    using Stark::GameThreadIdSource;
    using Stark::ThreadInfo;

    // The three-argument gate: the two-argument cases hold on the game thread...
    EXPECT("game-thread entry with work drains",          Stark::ShouldDrainQueue(1, false, true));
    EXPECT("empty queue never drains on the game thread", !Stark::ShouldDrainQueue(0, false, true));
    EXPECT("our own re-entry never drains, game thread or not", !Stark::ShouldDrainQueue(1, true, true));
    // ...and THE BUG: a worker thread's ProcessEvent with work pending must leave it for the game thread.
    EXPECT("a worker-thread entry does NOT drain",        !Stark::ShouldDrainQueue(1, false, false));
    EXPECT("a worker-thread entry does NOT drain, whatever the depth", !Stark::ShouldDrainQueue(64, false, false));

    // Which entry is the game thread's. Unknown (0) keeps the ungated behaviour: every entry counts.
    EXPECT("the identified thread is the game thread",    Stark::IsGameThreadEntry(42, 42));
    EXPECT("another thread is not",                        !Stark::IsGameThreadEntry(43, 42));
    EXPECT("nothing identified: every entry counts, as before", Stark::IsGameThreadEntry(43, 0));

    // The pick. UE names its game thread "GameThread" (FPlatformProcess::SetupGameThread, right after PreInit sets
    // GGameThreadId); that wins even over an earlier-created thread.
    const ThreadInfo named[] = { { 10, false, 100 }, { 20, true, 300 }, { 30, false, 200 } };
    const auto p1 = Stark::PickGameThread(named, 3);
    EXPECT("the thread named GameThread is picked",       p1.tid == 20);
    EXPECT("...by its description",                       p1.source == GameThreadIdSource::Description);
    // No name (older engines, older Windows): the earliest-created thread, the main thread GGameThreadId is.
    const ThreadInfo unnamed[] = { { 10, false, 300 }, { 20, false, 100 }, { 30, false, 200 } };
    const auto p2 = Stark::PickGameThread(unnamed, 3);
    EXPECT("no name: the earliest-created thread is picked", p2.tid == 20);
    EXPECT("...as the main thread",                       p2.source == GameThreadIdSource::MainThread);
    // Two named (should not happen): the earlier-created of them.
    const ThreadInfo twoNamed[] = { { 10, true, 300 }, { 20, false, 50 }, { 30, true, 200 } };
    EXPECT("two named: the earlier-created named one",    Stark::PickGameThread(twoNamed, 3).tid == 30);
    const auto p0 = Stark::PickGameThread(nullptr, 0);
    EXPECT("no threads: nothing picked",                  p0.tid == 0 && p0.source == GameThreadIdSource::Unknown);

    // The validator's verdict. A NAMED game thread is the engine's own and is kept even when it did not fire (a
    // paused game thread: invokes then wait, as on any paused game). The main-thread GUESS is given up when it did
    // not fire while other threads did -- a gate on the wrong thread never drains and times out every invoke, which
    // is worse than no gate.
    EXPECT("named, fired: kept",                           Stark::KeepGameThreadGate(GameThreadIdSource::Description, 5, 100));
    EXPECT("named, silent while others fire: still kept",  Stark::KeepGameThreadGate(GameThreadIdSource::Description, 0, 100));
    EXPECT("main-thread guess, fired: kept",               Stark::KeepGameThreadGate(GameThreadIdSource::MainThread, 5, 100));
    EXPECT("main-thread guess, nothing fired at all: kept (an idle game, not a wrong guess)",
           Stark::KeepGameThreadGate(GameThreadIdSource::MainThread, 0, 0));
    EXPECT("main-thread guess, silent while others fire: GIVEN UP",
           !Stark::KeepGameThreadGate(GameThreadIdSource::MainThread, 0, 100));
    EXPECT("unknown: no gate to keep",                     !Stark::KeepGameThreadGate(GameThreadIdSource::Unknown, 5, 100));

    // What counts as "other threads fired". The validator's window opens inside the invoke that installed the hook,
    // and a direct call (UE5_CallProcessEventDirect, the mailbox's off-thread-safe path) re-enters the detour on OUR
    // thread under InOwnPeCall. A game thread can make no ProcessEvent call for the whole window (on Avowed, none in
    // 1500 ms), so counting those re-entries could give a correct main-thread guess up on our own call alone.
    EXPECT("an engine worker's entry counts against the guess",
           Stark::CountsAgainstGameThreadGuess(false, false));
    EXPECT("our own nested call off the game thread does NOT",
           !Stark::CountsAgainstGameThreadGuess(false, true));
    EXPECT("a game-thread entry does not",                  !Stark::CountsAgainstGameThreadGuess(true, false));
    EXPECT("a game-thread entry under our own call does not", !Stark::CountsAgainstGameThreadGuess(true, true));
}

// [VND584-05] The ProcessEvent fingerprint's byte-narrowed (clang) form, with Avowed's own bytes.
static void Test_Stark_NarrowedFlagTests() {
    std::vector<uint8_t> body(0x400, 0x90);
    const uint8_t p1[] = { 0xF6, 0x82, 0xB1, 0x00, 0x00, 0x00, 0x04 };   // test byte [rdx+0xB1], 4   (Avowed +0x2E)
    const uint8_t p2[] = { 0xF6, 0x83, 0xB2, 0x00, 0x00, 0x00, 0x40 };   // test byte [rbx+0xB2], 0x40 (Avowed +0x17B)
    memcpy(body.data() + 0x2E, p1, sizeof(p1));
    memcpy(body.data() + 0x17B, p2, sizeof(p2));
    EXPECT("NARROW ⭐: Avowed's pair implies FunctionFlags +0xB0",
           Stark::NarrowedFlagTestsFunctionFlags(body.data(), body.size(), 0x400) == 0xB0);

    // The SIB form (the UFunction* in r8-r15): 41 F6 84 24 B1 00 00 00 04.
    std::vector<uint8_t> sib(0x400, 0x90);
    const uint8_t s1[] = { 0x41, 0xF6, 0x84, 0x24, 0xB1, 0x00, 0x00, 0x00, 0x04 };
    memcpy(sib.data() + 0x40, s1, sizeof(s1));
    memcpy(sib.data() + 0x200, p2, sizeof(p2));
    EXPECT("NARROW: a SIB-form FUNC_Native test pairs too",
           Stark::NarrowedFlagTestsFunctionFlags(sib.data(), sib.size(), 0x400) == 0xB0);

    // CONTROLS: what must not count as the fingerprint.
    std::vector<uint8_t> lone(0x400, 0x90);
    memcpy(lone.data() + 0x2E, p1, sizeof(p1));
    EXPECT("NARROW control: a lone FUNC_Native byte test is not enough",
           Stark::NarrowedFlagTestsFunctionFlags(lone.data(), lone.size(), 0x400) == -1);
    std::vector<uint8_t> apart(0x400, 0x90);
    const uint8_t p2far[] = { 0xF6, 0x83, 0xC6, 0x00, 0x00, 0x00, 0x40 };   // a different field (+0xC4)
    memcpy(apart.data() + 0x2E, p1, sizeof(p1));
    memcpy(apart.data() + 0x17B, p2far, sizeof(p2far));
    EXPECT("NARROW control: two tests of different fields do not pair",
           Stark::NarrowedFlagTestsFunctionFlags(apart.data(), apart.size(), 0x400) == -1);
    std::vector<uint8_t> late(0x800, 0x90);
    memcpy(late.data() + 0x500, p1, sizeof(p1));
    memcpy(late.data() + 0x600, p2, sizeof(p2));
    EXPECT("NARROW control: the FUNC_Native test must sit in the prologue window",
           Stark::NarrowedFlagTestsFunctionFlags(late.data(), late.size(), 0x400) == -1);
    std::vector<uint8_t> otherReg(0x400, 0x90);
    const uint8_t notTest[] = { 0xF6, 0x8A, 0xB1, 0x00, 0x00, 0x00, 0x04 };   // ModRM reg=001: not TEST (/0)
    memcpy(otherReg.data() + 0x2E, notTest, sizeof(notTest));
    memcpy(otherReg.data() + 0x17B, p2, sizeof(p2));
    EXPECT("NARROW control: F6 with ModRM.reg != 0 is not a TEST",
           Stark::NarrowedFlagTestsFunctionFlags(otherReg.data(), otherReg.size(), 0x400) == -1);
}

// [VND10-A1] Phantom Blade Zero's FunctionFlags sits at +0x100, so its dword tests carry a disp32 of 00 01 00 00, which
// the first pass's patterns (disp32 bytes 1-3 pinned to 0) and the byte-narrowed pass cannot match.
static void Test_Stark_WideFlagTests() {
    const uint8_t w1[] = { 0xF7, 0x82, 0x00, 0x01, 0x00, 0x00, 0x00, 0x04, 0x00, 0x00 };   // test dword [rdx+0x100], 0x400
    const uint8_t w2[] = { 0xF7, 0x83, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x40, 0x00 };   // test dword [rbx+0x100], 0x400000
    std::vector<uint8_t> pbz(0x2000, 0x90);
    memcpy(pbz.data() + 0x2E, w1, sizeof(w1));
    memcpy(pbz.data() + 0xDD1, w2, sizeof(w2));
    EXPECT("WIDE ⭐: PBZ's pair implies FunctionFlags +0x100",
           Stark::WideFlagTestsFunctionFlags(pbz.data(), pbz.size(), 0x400) == 0x100);
    EXPECT("WIDE: the byte-narrowed pass does not see PBZ's dword tests",
           Stark::NarrowedFlagTestsFunctionFlags(pbz.data(), pbz.size(), 0x400) == -1);

    std::vector<uint8_t> sib(0x2000, 0x90);
    const uint8_t s1[] = { 0x41, 0xF7, 0x84, 0x24, 0x00, 0x01, 0x00, 0x00, 0x00, 0x04, 0x00, 0x00 };   // [r12+0x100]
    memcpy(sib.data() + 0x40, s1, sizeof(s1));
    memcpy(sib.data() + 0x300, w2, sizeof(w2));
    EXPECT("WIDE: a SIB-form FUNC_Native test pairs too",
           Stark::WideFlagTestsFunctionFlags(sib.data(), sib.size(), 0x400) == 0x100);

    // A stock body (+0xB0) agrees as well: the pass is stricter than the first, not different. Frieren reaches it only
    // after the first passes failed on every vtable, which a stock body never lets happen.
    std::vector<uint8_t> stock(0x2000, 0x90);
    const uint8_t b1[] = { 0xF7, 0x82, 0xB0, 0x00, 0x00, 0x00, 0x00, 0x04, 0x00, 0x00 };
    const uint8_t b2[] = { 0xF7, 0x83, 0xB0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x40, 0x00 };
    memcpy(stock.data() + 0x2E, b1, sizeof(b1));
    memcpy(stock.data() + 0xDD1, b2, sizeof(b2));
    EXPECT("WIDE control: a stock pair at +0xB0 reads +0xB0",
           Stark::WideFlagTestsFunctionFlags(stock.data(), stock.size(), 0x400) == 0xB0);

    // CONTROLS: what must not count.
    std::vector<uint8_t> lone(0x2000, 0x90);
    memcpy(lone.data() + 0x2E, w1, sizeof(w1));
    EXPECT("WIDE control: a lone FUNC_Native test is not enough",
           Stark::WideFlagTestsFunctionFlags(lone.data(), lone.size(), 0x400) == -1);
    std::vector<uint8_t> apart(0x2000, 0x90);
    memcpy(apart.data() + 0x2E, w1, sizeof(w1));
    memcpy(apart.data() + 0xDD1, b2, sizeof(b2));
    EXPECT("WIDE control: the two tests must name the same field",
           Stark::WideFlagTestsFunctionFlags(apart.data(), apart.size(), 0x400) == -1);
    std::vector<uint8_t> late(0x2000, 0x90);
    memcpy(late.data() + 0x500, w1, sizeof(w1));
    memcpy(late.data() + 0x900, w2, sizeof(w2));
    EXPECT("WIDE control: the FUNC_Native test must sit in the prologue window",
           Stark::WideFlagTestsFunctionFlags(late.data(), late.size(), 0x400) == -1);
    std::vector<uint8_t> huge(0x2000, 0x90);
    const uint8_t f1[] = { 0xF7, 0x82, 0x00, 0x01, 0x01, 0x00, 0x00, 0x04, 0x00, 0x00 };   // disp 0x10100
    const uint8_t f2[] = { 0xF7, 0x83, 0x00, 0x01, 0x01, 0x00, 0x00, 0x00, 0x40, 0x00 };
    memcpy(huge.data() + 0x2E, f1, sizeof(f1));
    memcpy(huge.data() + 0xDD1, f2, sizeof(f2));
    EXPECT("WIDE control: a disp at or past 0x10000 is no UFunction field",
           Stark::WideFlagTestsFunctionFlags(huge.data(), huge.size(), 0x400) == -1);
    std::vector<uint8_t> notTest(0x2000, 0x90);
    const uint8_t n1[] = { 0xF7, 0x8A, 0x00, 0x01, 0x00, 0x00, 0x00, 0x04, 0x00, 0x00 };   // ModRM reg=001: not TEST
    memcpy(notTest.data() + 0x2E, n1, sizeof(n1));
    memcpy(notTest.data() + 0xDD1, w2, sizeof(w2));
    EXPECT("WIDE control: F7 with ModRM.reg != 0 is not a TEST",
           Stark::WideFlagTestsFunctionFlags(notTest.data(), notTest.size(), 0x400) == -1);
}

// [VND10-A1] The pass order Frieren's DetectProcessEventVTableOffset runs: the first passes over every candidate vtable,
// then the wide pass. Vtables are stand-in ids; each pass answers from a table.
static void Test_Stark_PickProcessEventSlot() {
    using Answers = std::vector<std::pair<uintptr_t, int>>;
    auto from = [](const Answers& a) {
        return [a](uintptr_t vt) { for (const auto& [v, off] : a) if (v == vt) return off; return -1; };
    };
    const std::vector<uintptr_t> vts = { 1, 2, 3 };
    size_t idx = 99;
    bool wide = true;

    // An Actor-like vtable first (its ProcessEvent override hides the high-flag test from the first passes) on which the
    // wide pass WOULD match an earlier slot, then the stock base vtable the first passes answer: the stock answer stands.
    int slot = Stark::PickProcessEventSlot(vts, from({ { 2, 0x220 } }), from({ { 1, 0x1F8 }, { 2, 0x220 } }), &idx, &wide);
    EXPECT("PESLOT ⭐: the first passes on a later vtable beat the wide pass on an earlier one",
           slot == 0x220 && idx == 1 && !wide);

    // Phantom Blade Zero: no first-pass answer anywhere; the wide pass answers.
    slot = Stark::PickProcessEventSlot(vts, from({}), from({ { 2, 0x260 } }), &idx, &wide);
    EXPECT("PESLOT ⭐: with no first-pass answer anywhere, the wide pass answers", slot == 0x260 && idx == 1 && wide);

    // Neither: -1, and the caller falls to the version table.
    slot = Stark::PickProcessEventSlot(vts, from({}), from({}), &idx, &wide);
    EXPECT("PESLOT: nothing anywhere -> -1", slot == -1 && !wide);

    // The first vtable the first passes answer on wins among them, as before.
    slot = Stark::PickProcessEventSlot(vts, from({ { 2, 0x220 }, { 3, 0x228 } }), from({}), &idx, &wide);
    EXPECT("PESLOT control: among first-pass answers the earliest vtable wins", slot == 0x220 && idx == 1);

    // The wide pass is never asked while the first passes answer somewhere.
    bool wideAsked = false;
    slot = Stark::PickProcessEventSlot(vts, from({ { 3, 0x220 } }),
                                       [&](uintptr_t) { wideAsked = true; return 0x1F8; }, &idx, &wide);
    EXPECT("PESLOT control: the wide pass is not consulted when a first pass answers", slot == 0x220 && !wideAsked);
}

// [VND13-A1] What a function body that only returns looks like, and what is not one.
static void Test_Stark_IsStubFunctionBody() {
    using B = std::vector<uint8_t>;
    auto stub = [](const B& b) { return Stark::IsStubFunctionBody(b.data(), b.size()); };
    const std::pair<const char*, B> stubs[] = {
        { "ret",                     { 0xC3, 0xCC, 0xCC, 0xCC } },
        { "rep ret",                 { 0xF3, 0xC3, 0xCC } },
        { "ret imm16",               { 0xC2, 0x00, 0x00, 0xCC } },
        { "int3 (padding, no code)", { 0xCC, 0xCC } },
        { "ud2",                     { 0x0F, 0x0B } },
        { "xor eax,eax; ret",        { 0x33, 0xC0, 0xC3 } },
        { "xor eax,eax; ret (31)",   { 0x31, 0xC0, 0xC3 } },
        { "xor al,al; ret",          { 0x32, 0xC0, 0xC3 } },
        { "xor al,al; ret (30)",     { 0x30, 0xC0, 0xC3 } },
        { "mov al,1; ret",           { 0xB0, 0x01, 0xC3 } },
        { "mov eax,-1; ret",         { 0xB8, 0xFF, 0xFF, 0xFF, 0xFF, 0xC3 } },
        { "or eax,-1; ret",          { 0x83, 0xC8, 0xFF, 0xC3 } },
        { "mov rax,rcx; ret",        { 0x48, 0x8B, 0xC1, 0xC3 } },
        { "mov rax,rcx; ret (89)",   { 0x48, 0x89, 0xC8, 0xC3 } },
        { "xorps xmm0,xmm0; ret",    { 0x0F, 0x57, 0xC0, 0xC3 } },
    };
    for (const auto& [what, b] : stubs)
        EXPECT((std::string("STUBBODY ⭐: a stub -- ") + what).c_str(), stub(b));

    // [VND13-A1] 2026-12-11 The Outer Worlds 2 (UE 5.4.4 licensee): the 16 bytes at vtable+0x268, the UE 5.4 table's
    // ProcessEvent slot, on a build whose ProcessEvent is at +0x278. Real bytes, so the check is not only synthetic.
    EXPECT("STUBBODY ⭐: The Outer Worlds 2's vtable+0x268 body, as read from the game, is a stub",
           stub({ 0xC2, 0x00, 0x00, 0xCC, 0x80, 0xF2, 0x01, 0x88, 0x51, 0x11, 0xC3, 0xCC, 0x48, 0x89, 0x5C, 0x24 }));

    const std::pair<const char*, B> bodies[] = {
        { "MSVC prologue mov [rsp+8],rbx", { 0x48, 0x89, 0x5C, 0x24, 0x08, 0x55, 0x56 } },
        { "push rbx; sub rsp,20h",         { 0x40, 0x53, 0x48, 0x83, 0xEC, 0x20 } },
        { "mov rax,rsp",                   { 0x48, 0x8B, 0xC4, 0x48, 0x89, 0x58, 0x08 } },
        { "push rbp; mov rbp,rsp",         { 0x55, 0x48, 0x8B, 0xEC } },
        { "a jmp thunk",                   { 0xE9, 0x10, 0x20, 0x00, 0x00 } },
        { "xor eax,eax then more code",    { 0x33, 0xC0, 0x48, 0x8B, 0xD9 } },
        { "mov eax,imm then more code",    { 0xB8, 0x01, 0x00, 0x00, 0x00, 0x48, 0x8B } },
        { "an empty read",                 {} },
        { "a stub cut short by the read",  { 0x33, 0xC0 } },
    };
    for (const auto& [what, b] : bodies)
        EXPECT((std::string("STUBBODY control: not a stub -- ") + what).c_str(), !stub(b));
}

// [VND13-A1] The version table's ProcessEvent slot against licensee vtables whose table slot is an empty virtual.
// Functions are byte arrays at fake addresses; a vtable maps a slot offset to a function address.
static void Test_Stark_CheckedVersionTableSlot() {
    using B = std::vector<uint8_t>;
    std::map<uintptr_t, B> mem;
    std::map<int, uintptr_t> vt;
    auto targetAt = [&](int off) -> uintptr_t { auto it = vt.find(off); return it == vt.end() ? 0 : it->second; };
    auto readAt = [&](uintptr_t addr, uint8_t* buf, size_t n) {
        for (const auto& [base, b] : mem)
            if (addr >= base && addr + n <= base + b.size()) { memcpy(buf, b.data() + (addr - base), n); return true; }
        return false;
    };
    auto pick = [&](int primary, bool* stubOut) { return Stark::CheckedVersionTableSlot(primary, targetAt, readAt, stubOut); };

    const B pe(64, 0x90), retStub = { 0xC3, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC,
                                      0xCC, 0xCC, 0xCC, 0xCC };
    B peBody = pe; peBody[0] = 0x48; peBody[1] = 0x89; peBody[2] = 0x5C; peBody[3] = 0x24; peBody[4] = 0x08;
    constexpr uintptr_t kPe = 0x10000, kStub = 0x20000, kOther = 0x30000, kThunk = 0x40000, kThunk2 = 0x50000;
    mem[kPe] = peBody; mem[kStub] = retStub; mem[kOther] = peBody;
    bool stubbed = false;

    // Stock: the table's slot is ProcessEvent.
    vt = { { 0x268, kPe }, { 0x270, kOther } };
    EXPECT("PETABLE control: a stock vtable keeps the table's slot", pick(0x268, &stubbed) == 0x268 && !stubbed);

    // Borderlands 4: ProcessEvent at +0x248, the 5.5 table says +0x278, which is the empty SetNetPushIdDynamic folded
    // into the shared `ret` stub with every other empty virtual around it.
    vt = { { 0x248, kPe }, { 0x268, kStub }, { 0x270, kStub }, { 0x278, kStub }, { 0x280, kOther }, { 0x288, kStub } };
    EXPECT("PETABLE ⭐: BL4 -- a `ret` stub at the table's slot is refused", pick(0x278, &stubbed) == -1 && stubbed);

    // The Outer Worlds 2: ProcessEvent at +0x278, the 5.4 table says +0x268 = the empty OverrideConfigSection. Its
    // neighbours are no better a guess than the slot itself, so ProcessEvent 0x10 away is not picked blind either.
    vt = { { 0x258, kOther }, { 0x260, kOther }, { 0x268, kStub }, { 0x270, kOther }, { 0x278, kPe } };
    EXPECT("PETABLE ⭐: TOW2 -- the stub slot is refused, and no neighbour is guessed in its place",
           pick(0x268, &stubbed) == -1 && stubbed);

    // An incremental-link thunk in front of the stub is still the stub; in front of a real body it is that body.
    const int32_t rel = static_cast<int32_t>(static_cast<intptr_t>(kStub) - static_cast<intptr_t>(kThunk + 5));
    B thunk = { 0xE9, 0, 0, 0, 0, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC };
    memcpy(thunk.data() + 1, &rel, 4);
    mem[kThunk] = thunk;
    vt = { { 0x268, kThunk } };
    EXPECT("PETABLE ⭐: a jmp thunk to a stub is refused", pick(0x268, &stubbed) == -1 && stubbed);
    const int32_t rel2 = static_cast<int32_t>(static_cast<intptr_t>(kPe) - static_cast<intptr_t>(kThunk2 + 5));
    B thunk2 = thunk;
    memcpy(thunk2.data() + 1, &rel2, 4);
    mem[kThunk2] = thunk2;
    vt = { { 0x268, kThunk2 } };
    EXPECT("PETABLE control: a jmp thunk to a real body keeps the slot", pick(0x268, &stubbed) == 0x268 && !stubbed);

    // A thunk whose target cannot be read is judged as the code it is: the slot stands, and no neighbour is guessed.
    constexpr uintptr_t kThunk3 = 0x80000, kThunk4 = 0x90000, kShortThunk = 0xA0000;
    auto thunkTo = [&](uintptr_t at, uintptr_t to) {
        B t = thunk;
        const int32_t r = static_cast<int32_t>(static_cast<intptr_t>(to) - static_cast<intptr_t>(at + 5));
        memcpy(t.data() + 1, &r, 4);
        mem[at] = t;
    };
    thunkTo(kThunk3, 0xDEAD0000);
    vt = { { 0x268, kThunk3 }, { 0x260, kOther } };
    EXPECT("PETABLE ⭐: a thunk to an unreadable target keeps the slot, guessing no neighbour",
           pick(0x268, &stubbed) == 0x268 && !stubbed);
    // ...and one whose target reads only a single `ret` byte is that stub.
    mem[0xB0000] = { 0xC3 };
    thunkTo(kThunk4, 0xB0000);
    vt = { { 0x268, kThunk4 } };
    EXPECT("PETABLE ⭐: a thunk to a one-byte `ret` is refused", pick(0x268, &stubbed) == -1 && stubbed);
    // A thunk read short is not followed: its rel32 was never read. A stub five bytes on would catch a follow.
    mem[kShortThunk] = { 0xE9 };
    mem[kShortThunk + 5] = retStub;
    vt = { { 0x268, kShortThunk } };
    EXPECT("PETABLE ⭐: a one-byte read of a jmp is not followed", pick(0x268, &stubbed) == 0x268 && !stubbed);

    // An unreadable primary still falls to the first readable neighbour, skipping a stub one.
    vt = { { 0x270, kStub }, { 0x260, kOther } };
    EXPECT("PETABLE ⭐: an unreadable primary falls past a stub neighbour to a readable one",
           pick(0x268, &stubbed) == 0x260 && !stubbed);

    // A body only one byte of which can be read is taken as before unless that byte is a `ret`.
    mem[0x60000] = { 0x48 };
    mem[0x70000] = { 0xC3 };
    vt = { { 0x268, 0x60000 } };
    EXPECT("PETABLE control: a one-byte read of real code keeps the slot", pick(0x268, &stubbed) == 0x268);
    vt = { { 0x268, 0x70000 } };
    EXPECT("PETABLE ⭐: a one-byte read of a `ret` is refused", pick(0x268, &stubbed) == -1 && stubbed);

    // Nothing readable at all: -1, and not called a stub.
    vt.clear();
    EXPECT("PETABLE control: nothing readable -> -1, not a stub", pick(0x268, &stubbed) == -1 && !stubbed);
}

// [RESCAN-DECOY-REINIT] What Extra Scan looks for: a GObjects of 0 as before (the first hit); a published one that reads
// no objects is replaced when GNames is up; GWorld only over a pool that reads objects.
static void Test_Genau_PlanRescan() {
    constexpr uintptr_t G = 0x7FF600001000, N = 0x7FF600002000, W = 0x7FF600003000;
    Genau::RescanPlan p = Genau::PlanRescan(G, N, W, 0);
    EXPECT("RESCANPLAN ⭐: a published GObjects that reads no objects is sought, to be replaced",
           p.seekGObjects && p.replace);
    EXPECT("RESCANPLAN ⭐: ...the sweep never offers it back", p.avoid == G);
    EXPECT("RESCANPLAN ⭐: ...and collects candidates instead of stopping at the first",
           p.maxCandidates == Genau::kRescanMaxCandidates);
    EXPECT("RESCANPLAN ⭐: a negative count is no objects either", Genau::PlanRescan(G, N, W, -1).replace);
    p = Genau::PlanRescan(G, N, 0, 0);
    EXPECT("RESCANPLAN ⭐: GWorld is not sought over a pool that reads no objects (ExtraScanGWorld finds nothing there)",
           p.seekGObjects && p.replace && !p.seekGWorld);
    p = Genau::PlanRescan(G, 0, W, 0);
    EXPECT("RESCANPLAN: without GNames no candidate can be judged by its names -- nothing is sought",
           !p.seekGObjects && !p.replace && p.avoid == 0 && !p.seekGWorld);

    // Stock: a pool that reads objects is never replaced, and the rest is as before.
    p = Genau::PlanRescan(G, N, W, 153466);
    EXPECT("RESCANPLAN control: a published GObjects that reads objects is not sought",
           !p.seekGObjects && !p.replace && p.avoid == 0 && p.maxCandidates == 0 && !p.seekGWorld);
    p = Genau::PlanRescan(G, N, 0, 153466);
    EXPECT("RESCANPLAN control: ...and a missing GWorld over it is sought, as before",
           !p.seekGObjects && p.seekGWorld);
    p = Genau::PlanRescan(0, N, 0, 0);
    EXPECT("RESCANPLAN control: a GObjects of 0 is sought by the first hit, avoiding nothing, as before",
           p.seekGObjects && !p.replace && p.avoid == 0 && p.maxCandidates == 1 && !p.seekGWorld);
    p = Genau::PlanRescan(0, 0, 0, 0);
    EXPECT("RESCANPLAN control: ...without GNames too", p.seekGObjects && p.maxCandidates == 1 && !p.seekGWorld);
    p = Genau::PlanRescan(G, 0, 0, 153466);
    EXPECT("RESCANPLAN control: GWorld needs GNames, as before", !p.seekGObjects && !p.seekGWorld);
}

// [RESCAN-DECOY-REINIT] What apply_rescan does with a finished job.
static void Test_Genau_PlanRescanApply() {
    using A = Genau::RescanApply;
    constexpr uintptr_t D = 0x7FF600001000, N = 0x7FF600002000, Other = 0x7FF600009000;
    EXPECT("RESCANAPPLY ⭐: the decoy the job avoided, still reading no objects, is replaced",
           Genau::PlanRescanApply(D, 0, N, true, D, 3, false, false) == A::Replace);
    EXPECT("RESCANAPPLY ⭐: ...not twice: a second apply of the same job finds it consumed",
           Genau::PlanRescanApply(D, 0, N, true, D, 3, false, true) == A::AlreadyApplied);
    EXPECT("RESCANAPPLY ⭐: ...nor from a list Stop cut short",
           Genau::PlanRescanApply(D, 0, N, true, D, 3, true, false) == A::Cancelled);
    EXPECT("RESCANAPPLY ⭐: a GObjects that moved since the job looked is left alone",
           Genau::PlanRescanApply(Other, 0, N, true, D, 3, false, false) == A::Changed);
    EXPECT("RESCANAPPLY ⭐: ...and so is one that reads objects now",
           Genau::PlanRescanApply(D, 5000, N, true, D, 3, false, false) == A::Changed);
    EXPECT("RESCANAPPLY: no candidates -> nothing to apply",
           Genau::PlanRescanApply(D, 0, N, true, D, 0, false, false) == A::NotSought);
    EXPECT("RESCANAPPLY: a job that looked only for GWorld replaces nothing",
           Genau::PlanRescanApply(D, 0, N, false, 0, 0, false, false) == A::NotSought);
    EXPECT("RESCANAPPLY: without GNames nothing is replaced",
           Genau::PlanRescanApply(D, 0, 0, true, D, 3, false, false) == A::Changed);

    // Stock: a GObjects of 0 is filled from the first hit, as before -- even from a cut-short list, whose first hit is
    // still a hit -- and a pool that reads objects is never touched.
    EXPECT("RESCANAPPLY control: a GObjects of 0 is filled from the job's first hit, as before",
           Genau::PlanRescanApply(0, 0, N, false, 0, 1, false, false) == A::Fill);
    EXPECT("RESCANAPPLY control: ...a cancelled sweep's hit included",
           Genau::PlanRescanApply(0, 0, 0, false, 0, 1, true, false) == A::Fill);
    EXPECT("RESCANAPPLY control: ...and nothing found is nothing applied",
           Genau::PlanRescanApply(0, 0, N, false, 0, 0, false, false) == A::NotSought);
    EXPECT("RESCANAPPLY control: a published GObjects that reads objects is never replaced",
           Genau::PlanRescanApply(D, 153466, N, false, 0, 0, false, false) == A::NotSought);
    EXPECT("RESCANAPPLY: the outcome words the pipe sends",
           std::string(Genau::RescanApplyName(A::Fill)) == "filled"
           && std::string(Genau::RescanApplyName(A::AlreadyApplied)) == "already_applied"
           && std::string(Genau::RescanApplyName(A::Changed)) == "changed"
           && std::string(Genau::RescanApplyName(A::Cancelled)) == "cancelled"
           && std::string(Genau::RescanApplyName(A::NotSought)) == "not_sought");
    using O = Genau::ReplaceOutcome;
    EXPECT("RESCANAPPLY: ...and for a replace's outcome",
           std::string(Genau::ReplaceOutcomeName(O::Replaced)) == "replaced"
           && std::string(Genau::ReplaceOutcomeName(O::ReinitInPlace)) == "reinit_in_place"
           && std::string(Genau::ReplaceOutcomeName(O::NoneQualified)) == "none_qualified"
           && std::string(Genau::ReplaceOutcomeName(O::Aborted)) == "aborted");
}

// [RESCAN-DECOY-REINIT] apply_rescan samples names in NameSampleOrder and stops at the first candidate that qualifies;
// that must be the candidate UE5_Init's heap-fallback rule (PickLargestNamedCandidate) keeps, on every input.
static void Test_Genau_NameSampleOrder() {
    using S = Genau::GObjectsCandidateScore;
    auto firstQualifying = [](const std::vector<S>& s) {
        std::vector<int32_t> counts;
        for (const S& c : s) counts.push_back(c.count);
        for (size_t i : Genau::NameSampleOrder(counts.data(), counts.size()))
            if (Genau::PickLargestNamedCandidate(&s[i], 1) == 0) return static_cast<int>(i);
        return -1;
    };
    const std::vector<std::vector<S>> cases = {
        { { 1, 0, 0 }, { 2, 0x1000, 8 }, { 3, 0x14000, 8 } },          // the master after a partial list
        { { 1, 0x14000, 1 }, { 2, 0x1000, 8 } },                        // the larger reads no names: the partial
        { { 1, 0x5000, 8 }, { 2, 0x5000, 8 }, { 3, 0x5000, 0 } },       // equal counts: the first in scan order
        { { 1, 0x5000, 0 }, { 2, 0x5000, 8 } },                         // equal counts, the first unnamed
        { { 1, -1, 8 }, { 2, 0, 8 } },                                  // nothing reads objects
        {},
        { { 1, 0x40, 2 } },                                             // exactly kMinResolvedNames
        { { 1, 524312, 8, 1009 }, { 2, 0x4000, 8, 8 } },                // a sparse head's larger count (DumperTest)
    };
    for (size_t k = 0; k < cases.size(); ++k) {
        const std::vector<S>& c = cases[k];
        const int pick = Genau::PickLargestNamedCandidate(c.data(), c.size());
        EXPECT(("NAMEORDER ⭐: sampling largest-first keeps the heap fallback's pick, case " + std::to_string(k)).c_str(),
               firstQualifying(c) == pick);
    }
    EXPECT("NAMEORDER: the master wins over a partial list", Genau::PickLargestNamedCandidate(cases[0].data(), 3) == 2);
    EXPECT("NAMEORDER: equal counts keep the first", Genau::PickLargestNamedCandidate(cases[2].data(), 3) == 0);
    EXPECT("NAMEORDER: one name is not an array",
           Genau::PickLargestNamedCandidate(cases[1].data(), 1) == -1);
    EXPECT("NAMEORDER ⭐: a head that names 8 objects in 1,009 slots is no object array",
           Genau::PickLargestNamedCandidate(cases[7].data(), 2) == 1);
    const Genau::GObjectsCandidateScore exact{ 1, 3, 3, 6 };
    EXPECT("NAMEORDER: two slots read per name resolved is dense enough", Genau::PickLargestNamedCandidate(&exact, 1) == 0);
    const int32_t counts[] = { 5, 0, 9, -3, 9, 1 };
    const std::vector<size_t> order = Genau::NameSampleOrder(counts, 6);
    EXPECT("NAMEORDER: only arrays that read objects, largest first, equal counts in scan order",
           order == std::vector<size_t>({ 2, 4, 0, 5 }));
}

// [VND584-01] A request its waiter may abandon: whichever of the drain and the timed-out waiter moves it out of Queued
// first decides, and the other learns it lost.
static void Test_Stark_ClaimRequest() {
    std::atomic<int32_t> s{Stark::kRequestQueued};
    EXPECT("CLAIM ⭐: the drain claims a queued request", Stark::ClaimRequest(s, Stark::kRequestRunning));
    EXPECT("CLAIM ⭐: ...so the timed-out waiter cannot abandon it (it waits the call out)",
           !Stark::ClaimRequest(s, Stark::kRequestAbandoned) && s.load() == Stark::kRequestRunning);
    std::atomic<int32_t> t{Stark::kRequestQueued};
    EXPECT("CLAIM ⭐: the waiter abandons a request still queued", Stark::ClaimRequest(t, Stark::kRequestAbandoned));
    EXPECT("CLAIM ⭐: ...so a late drain does not run it",
           !Stark::ClaimRequest(t, Stark::kRequestRunning) && t.load() == Stark::kRequestAbandoned);
    EXPECT("CLAIM: the three states are distinct", Stark::kRequestQueued != Stark::kRequestRunning
           && Stark::kRequestRunning != Stark::kRequestAbandoned && Stark::kRequestQueued != Stark::kRequestAbandoned);
}

// [SHUTDOWN-SEETHRU-WAIT] A queued invoke's wait ends early when a shutdown meets a stalled game thread: otherwise a CE
// untick can wait most of a 15 s invoke timeout behind a See-through worker parked in a LineTrace, before the pipe
// server even begins to stop.
static void Test_Stark_CutInvokeWait() {
    using L = Stark::GameThreadLiveness;
    EXPECT("CUT ⭐: a shutdown and a stalled game thread: cut", Stark::CutInvokeWait(true, L::Stalled));
    EXPECT("CUT: a shutdown on a live game thread: no cut (UE5_Shutdown's un-hides still dispatch)",
           !Stark::CutInvokeWait(true, L::Responsive));
    EXPECT("CUT: a shutdown, liveness unknown: no cut (Unknown counts as live)", !Stark::CutInvokeWait(true, L::Unknown));
    EXPECT("CUT: a stall with no shutdown: no cut (a -5 caller may rely on the request running later)",
           !Stark::CutInvokeWait(false, L::Stalled));
    EXPECT("CUT: neither", !Stark::CutInvokeWait(false, L::Responsive));
}

// The waiter's loop, on a fake clock: waitSlice(ms) advances the clock by ms and says whether the answer has arrived.
static void Test_Stark_WaitQueuedInvoke() {
    using E = Stark::InvokeWaitEnd;
    struct Fake {
        uint64_t t = 0, answeredAt = 0, cutFrom = UINT64_MAX;   // answeredAt 0 = never answered
        int32_t maxSlice = 0;
        E run(int32_t timeoutMs) {
            return Stark::WaitQueuedInvoke(timeoutMs,
                [&](int32_t ms) { maxSlice = (std::max)(maxSlice, ms); t += static_cast<uint64_t>(ms);
                                  return answeredAt != 0 && t >= answeredAt; },
                [&] { return t; },
                [&] { return t >= cutFrom; });
        }
    };
    {
        Fake f; f.cutFrom = 3700;
        const E e = f.run(15000);
        EXPECT("WAIT ⭐: run 12a' (15 s timeout, the cut possible from 3.7 s): cut short", e == E::CutByShutdown);
        EXPECT("WAIT ⭐: ...within one slice of the cut becoming possible",
               f.t <= 3700 + static_cast<uint64_t>(Stark::kInvokeWaitSliceMs));
    }
    {
        Fake f; f.cutFrom = 0;
        EXPECT("WAIT ⭐: cut possible from the start (every invoke a tick queues after the first): cut",
               f.run(15000) == E::CutByShutdown);
        EXPECT("WAIT ⭐: ...after one slice, not the timeout", f.t <= static_cast<uint64_t>(Stark::kInvokeWaitSliceMs));
    }
    {
        Fake f;
        f.run(600000);   // set_invoke_timeout's cap
        EXPECT("WAIT ⭐: a 600 s timeout is waited in slices, so a cut is noticed", f.maxSlice <= Stark::kInvokeWaitSliceMs);
    }
    {
        Fake f;
        const E e = f.run(15000);
        EXPECT("WAIT: never answered, never cut: times out", e == E::TimedOut);
        EXPECT("WAIT: ...at the timeout, not later", f.t == 15000);
    }
    {
        Fake f; f.answeredAt = 200;
        EXPECT("WAIT: answered at 200 ms: ready", f.run(15000) == E::Ready);
    }
    {
        Fake f; f.answeredAt = 3720; f.cutFrom = 3710;   // both first seen at the slice ending at 3750
        EXPECT("WAIT: answered and cut in the same slice: the answer wins", f.run(15000) == E::Ready);
    }
}

// ----- Stark: ProcessEvent detection lifecycle ---------------------------------
//
// [PEHOOKONCE-2026-08-18]. A detection that failed because there was nothing to
// detect YET (proxy mode starts the pipe server only, so GObjects is unset until a
// scan) must not store the same -1 as a hard failure, which every retry path in
// Frieren is gated against: one `pe_profile_start` before the scan would then poison
// the ProcessEvent hook for the entire process -- no invoke, no click and no later
// scan could ever install it, and the message would tell the user to retry the one
// thing that cannot work.
//
// These pin the SEPARATION; the detection that stores them is frieren_export_test's SLOT block.

static void Test_Stark_PeOffsetSentinels() {
    // The two negatives are NOT interchangeable, which is the entire point.
    EXPECT("a real offset is usable",        Stark::PeOffsetUsable(0x220));
    EXPECT("a real offset is not retryable", !Stark::PeOffsetRetryable(0x220));

    EXPECT("not-detected is NOT usable",     !Stark::PeOffsetUsable(Stark::kPeOffsetNotDetected));
    EXPECT("not-detected IS retryable",      Stark::PeOffsetRetryable(Stark::kPeOffsetNotDetected));

    EXPECT("hard failure is NOT usable",     !Stark::PeOffsetUsable(Stark::kPeOffsetFailed));
    EXPECT("hard failure is NOT retryable",  !Stark::PeOffsetRetryable(Stark::kPeOffsetFailed));

    // Offset 0 is a legal vtable offset in principle and must not read as a sentinel.
    EXPECT("offset 0 is usable",             Stark::PeOffsetUsable(0));
    EXPECT("offset 0 is not retryable",      !Stark::PeOffsetRetryable(0));
}

static void Test_Stark_ShouldRetryPeDetection() {
    constexpr int kNotDetected = Stark::kPeOffsetNotDetected;

    // THE SEPARATION. An armed sentinel retries -- the path a stored hard failure would make unreachable.
    EXPECT("armed sentinel, first attempt -> retry",
           Stark::ShouldRetryPeDetection(kNotDetected, 0, 10'000, 0, false));

    // Already answered, or answered "never": no work either way.
    EXPECT("a usable offset never re-detects",
           !Stark::ShouldRetryPeDetection(0x220, 0, 10'000, 0, false));
    EXPECT("a hard failure never re-detects",
           !Stark::ShouldRetryPeDetection(Stark::kPeOffsetFailed, 0, 10'000, 0, false));
    EXPECT("a hard failure does not re-detect even when FORCED",
           !Stark::ShouldRetryPeDetection(Stark::kPeOffsetFailed, 0, 10'000, 0, true));

    // THE ANTI-STORM HALF. Re-arming without these turns the ordinary invoke path
    // -- which a 10 Hz feature worker walks -- into a re-scan of up to 12 vtables x
    // 0x2000 bytes, ten times a second, forever.
    EXPECT("inside the cooldown -> no retry",
           !Stark::ShouldRetryPeDetection(kNotDetected, 1, 10'500, 10'000, false));
    EXPECT("cooldown just elapsed -> retry",
           Stark::ShouldRetryPeDetection(kNotDetected, 1, 11'000, 10'000, false));
    EXPECT("budget spent -> no retry",
           !Stark::ShouldRetryPeDetection(kNotDetected, Stark::kMaxPeDetectAttempts,
                                          99'000, 10'000, false));
    EXPECT("one attempt left -> retry",
           Stark::ShouldRetryPeDetection(kNotDetected, Stark::kMaxPeDetectAttempts - 1,
                                         99'000, 10'000, false));

    // A user-initiated attempt (a feature switching on) skips cooldown and cap for
    // the same reason TryInstallGameThreadHook's `force` does: the user is waiting.
    EXPECT("force beats the cooldown",
           Stark::ShouldRetryPeDetection(kNotDetected, 1, 10'001, 10'000, true));
    EXPECT("force beats the budget",
           Stark::ShouldRetryPeDetection(kNotDetected, Stark::kMaxPeDetectAttempts,
                                         99'000, 10'000, true));

    // lastAttemptMs == 0 means "never attempted", not "attempted at tick 0" -- a
    // cooldown measured from it would suppress the very first retry.
    EXPECT("never attempted -> not throttled",
           Stark::ShouldRetryPeDetection(kNotDetected, 1, 5, 0, false));
}

static void Test_Stark_PeValidationFailureVerdict() {
    constexpr int kOffset = 0x220;

    // [PEHOOK-2026-08-17]: the version TABLE is a per-version guess with no evidence
    // from the binary, so a table offset whose hook fires 0 times is acted on and
    // re-arms detection.
    EXPECT("version-table zero-fires is acted on",
           Stark::ShouldActOnValidationFailure(true));
    EXPECT("version-table failure re-arms detection",
           Stark::PeOffsetAfterValidationFailure(true, kOffset, 1) == Stark::kPeOffsetNotDetected);
    EXPECT("second failure still re-arms",
           Stark::PeOffsetAfterValidationFailure(true, kOffset, 2) == Stark::kPeOffsetNotDetected);

    // Bounded: a genuinely wrong slot re-detects to the same wrong slot, so the
    // loop must terminate rather than reinstall forever.
    EXPECT("the last allowed failure gives up",
           Stark::PeOffsetAfterValidationFailure(true, kOffset,
                                                 Stark::kMaxPeValidationFailures)
               == Stark::kPeOffsetFailed);
    EXPECT("past the cap stays given up",
           Stark::PeOffsetAfterValidationFailure(true, kOffset,
                                                 Stark::kMaxPeValidationFailures + 5)
               == Stark::kPeOffsetFailed);

    // THE FALSE-POSITIVE GUARD, and the reason this is not "act on every zero".
    // A zero fire count also describes an idle game thread (paused / loading /
    // minimised under t.IdleWhenNotForeground). The pattern scan fingerprints
    // ProcessEvent's own body and has never been observed wrong, so a zero there
    // reads as "the game was idle" and the correct hook must survive it.
    EXPECT("pattern-scan zero-fires is NOT acted on",
           !Stark::ShouldActOnValidationFailure(false));
    EXPECT("a pattern-scan offset is left untouched",
           Stark::PeOffsetAfterValidationFailure(false, kOffset, 1) == kOffset);
    EXPECT("a pattern-scan offset survives repeated zeroes",
           Stark::PeOffsetAfterValidationFailure(false, kOffset, 99) == kOffset);
}

// ----- Lineal: FUObjectItem SerialNumber offset --------------------------------
//
// A two-way split such as `s_itemSize >= 24 ? 0x10 : 0x0C` covers only strides 16
// and 24. The reachable stride set is {16, 20, 24, 32, 40}: Aura's auto-probe tries
// {16, 24, 32, 20, 40} and UE5_InitWithExtendedLayout forces any of
// {0x14, 0x18, 0x10, 0x20}. 40 is a UE 5.7+ Test build, which puts
// TStatId + StatIDStringStorage after ClusterRootIndex (24 + 8 + 8).
//
// At stride 20 that split returns 0x0C, which is ClusterRootIndex.
// Ubel::ResolveWeakObjectPtr then compares that against the stored serial with a
// bare `if (actualSerial != serialNumber) return 0;` -- no fallback, no retry,
// no log -- so EVERY weak reference reads as stale. That empties
// WeakObjectProperty and the whole delegate family, and costs the Soft/Lazy
// handlers their resolved live object.
//
// The rule lives in Lineal.h precisely so it can be tested: no target compiles
// Aura.cpp, but this file already includes Lineal.h.

static void Test_Lineal_StrideSweepRules() {
    using Lineal::StrideScore;
    using Lineal::PreferStride;

    // --- THE CANDIDATE SET ITSELF. Correct scoring rules are worthless if the true item
    //     size is not probed at all (16 accepted against a real 32 names half the pool). ---
    {
        bool has16=false, has20=false, has24=false, has32=false, has40=false;
        for (int st : Lineal::kItemStrideCandidates) {
            if (st == 16) has16 = true;
            if (st == 20) has20 = true;
            if (st == 24) has24 = true;
            if (st == 32) has32 = true;
            if (st == 40) has40 = true;
        }
        EXPECT("A5: 16 (UE5 classic) is a candidate", has16);
        EXPECT("A5: 24 (UE4 classic / UE5.7+ reordered) is a candidate", has24);
        EXPECT("A5: 32 (UE5.4 Development, STATS adds TStatId) is a candidate", has32);
        EXPECT("A5: 20 (Avowed packed) is a candidate", has20);
        EXPECT("A5: 40 (UE5.7+ TEST, TStatId + StatIDStringStorage) is a candidate", has40);

        // Every candidate must have its own ProbeResult slot: ProbeAllStrides stores them
        // in a fixed array of 5 with a matching static_assert. A sixth needs BOTH widened.
        EXPECT("A5: the candidate set still fits ProbeAllStrides' fixed array of 5",
               std::size(Lineal::kItemStrideCandidates) <= 5);

        // ⚠ Every value must be 8-aligned or 4-aligned and plausible as an item size --
        // a typo here is not caught by anything else, and a bogus candidate can only
        // steal a detection, never add one.
        for (int st : Lineal::kItemStrideCandidates) {
            EXPECT("A5: every candidate stride is a plausible item size",
                   st >= 16 && st <= 64 && (st % 4) == 0);
        }
    }

    // UE 5.7.0's Build.h defines ENABLE_STATNAMEDEVENTS_UOBJECT in the
    // UE_BUILD_TEST block, which appends TStatId + StatIDStringStorage to FUObjectItem:
    // 24 + 8 + 8 = 40, Object still at +0x08.
    //
    // gcd(40,20) = 20, so a stride-20 probe alternates between the real Object and StatID.
    // StatID is LAZILY NULL ("0 if nobody asked for it yet"), and Aura::ProbeStride counts
    // a zero as `null`, NOT `bad`. So the alias produces half the named count with ZERO bad
    // -- so it passes `bestNamed > bestBad` and would be logged as a confident success
    // instead of a tentative one. Model that exact profile over 200 probes:
    {
        const int realNamed = 200, realBad = 0;          // stride 40 on a real 40-byte item
        const int aliasNamed = 100, aliasBad = 0;        // stride 20: every other probe is a null StatID
        const int realScore  = StrideScore(realNamed,  realNamed,  realBad);
        const int aliasScore = StrideScore(aliasNamed, aliasNamed, aliasBad);
        EXPECT("A5: the divisor alias scores 0 bad -- which is why it looked confident",
               aliasBad == 0);
        EXPECT("A5: but the true stride still outscores it 2:1", realScore > aliasScore);
        EXPECT("A5: and PreferStride picks the true 40 over the alias 20",
               PreferStride(realScore, aliasScore, 40, 20));
    }

    // ⚠ THE OTHER DIRECTION, which is why a bare `score > best` is not enough. Every
    // candidate is probed against the same NUMBER of items, not the same byte range, so on
    // a REAL 20-byte item stride 40 reads every other item -- all of them valid. Identical
    // named, identical bad, identical score. Nothing but the tie-break separates them, and
    // picking 40 there would halve the pool just as surely.
    {
        const int score20 = StrideScore(200, 200, 0);
        const int score40 = StrideScore(200, 200, 0);
        EXPECT("A5: a stride and its multiple TIE on a correct pool", score20 == score40);
        EXPECT("A5: the tie goes to the SMALLER stride (the true item size)",
               !PreferStride(score40, score20, 40, 20));
        EXPECT("A5: ...and not to the larger, whichever order they are probed in",
               PreferStride(score20, score40, 20, 40));
    }

    // The same tie holds for 16/32.
    EXPECT("A5: 16 beats 32 on a tie", PreferStride(StrideScore(200,200,0), StrideScore(200,200,0), 16, 32));
    EXPECT("A5: 32 does not beat 16 on a tie", !PreferStride(StrideScore(200,200,0), StrideScore(200,200,0), 32, 16));

    // First candidate always wins against the sentinel, whatever its score.
    EXPECT("A5: bestStride 0 means nothing chosen yet", PreferStride(-999, INT_MIN, 40, 0));

    // ⚠ WHAT ACTUALLY SEPARATES THE TWO ALIAS SHAPES -- and it is NOT the score. The
    // garbage alias does not score negative (StrideScore(100,100,100) = 1000-300 = 700):
    // both aliases score positive. The gate they differ on is StrideQualityOk:
    //   16 vs a real 32: lands on garbage, named ~= bad -> FAILS -> tentative
    //   20 vs a real 40: lands on a lazily-null StatID, bad == 0 -> PASSES
    // which is why the first alias is merely wrong and the second is silent.
    {
        EXPECT("A5: both alias shapes score POSITIVE -- the score never told them apart",
               StrideScore(100, 100, 100) > 0 && StrideScore(100, 100, 0) > 0);
        EXPECT("A5: the garbage-landing alias FAILS the quality gate (named ~= bad)",
               !Lineal::StrideQualityOk(100, 100));
        EXPECT("A5: the null-landing alias PASSES it -- the silent case",
               Lineal::StrideQualityOk(100, 0));
        EXPECT("A5: a count-only pass (no names) is not judged on names",
               Lineal::StrideQualityOk(0, 50));
    }
}

static void Test_Lineal_SerialOffsetForLayout() {
    using Lineal::SerialOffsetForLayout;
    using M = Lineal::ItemLayoutMode;

    // --- Classic: the offset is decided by whether ClusterRootIndex precedes
    // the serial, which it does for every stride above 16.
    EXPECT("classic 16 -> 0x0C", SerialOffsetForLayout(M::Classic, 16, 0, 0x0C) == 0x0C);

    // THE AVOWED ROW. Avowed's packed 20-byte FUObjectItem:
    // {Object@+0x00, Flags@+0x08, ClusterRoot@+0x0C, Serial@+0x10} -- from the
    // Ghidra decompilation of AllocateUObjectIndex in docs/avowed-gobjects-fix.md.
    EXPECT("classic 20 -> 0x10 (Avowed)", SerialOffsetForLayout(M::Classic, 20, 0, 0x0C) == 0x10);

    EXPECT("classic 24 -> 0x10", SerialOffsetForLayout(M::Classic, 24, 0, 0x0C) == 0x10);
    EXPECT("classic 32 -> 0x10", SerialOffsetForLayout(M::Classic, 32, 0, 0x0C) == 0x10);
    // UE 5.7+ Test build. The stat tail is APPENDED, so the serial does not move.
    EXPECT("classic 40 -> 0x10 (5.7+ Test, stat tail)",
           SerialOffsetForLayout(M::Classic, 40, 0, 0x0C) == 0x10);

    // --- UE5.7+ unpacked: FlagsAndRefCount(8) + Object(8) + SerialNumber(4),
    // so the serial sits immediately after the object wherever that landed.
    EXPECT("unpacked57 objOff 8 -> 0x10",
           SerialOffsetForLayout(M::Unpacked57, 24, 0x08, 0x0C) == 0x10);
    EXPECT("unpacked57 objOff 16 -> 0x18",
           SerialOffsetForLayout(M::Unpacked57, 32, 0x10, 0x0C) == 0x18);
    // The 40-byte Test-build item keeps Object at +0x08, so the serial stays 0x10 --
    // the two extra fields sit AFTER ClusterRootIndex, not between Object and Serial.
    EXPECT("unpacked57 40 objOff 8 -> 0x10 (5.7+ Test)",
           SerialOffsetForLayout(M::Unpacked57, 40, 0x08, 0x0C) == 0x10);

    // --- Packed UE5.7+: layout is UNVERIFIED, so the value is whatever
    // set_packed_consts calibrated. It must pass through untouched -- including
    // when the stride would otherwise imply something else.
    EXPECT("packed57 passes the calibrated value through",
           SerialOffsetForLayout(M::Packed57, 24, 0x08, 0x0C) == 0x0C);
    EXPECT("packed57 honours a recalibration",
           SerialOffsetForLayout(M::Packed57, 24, 0x08, 0x14) == 0x14);

    // --- The function is pure: same inputs, same answer, no hidden state.
    EXPECT("pure / repeatable",
           SerialOffsetForLayout(M::Classic, 20, 0, 0x0C) ==
           SerialOffsetForLayout(M::Classic, 20, 0, 0x0C));
}

// ----- Mimic: the CE Lua <-> DLL mailbox LAYOUT --------------------------------
//
// `Mimic.h` is pure data, so its layout is reachable from here without Mimic.cpp.
// And that layout is a published cross-language
// contract: every offset below is baked as a literal into the emitted CE Lua
// (`Services/CeMailboxLayout.cs`, whose comment reads "must match Mimic.h
// MailboxData") and into scripts/UE5CEDumper.CT. `tools/check_mailbox_contract.py`
// hashes the comment-stripped surface but never computes an offset, so it cannot
// tell a moved field from a renamed one. A silent shift here does not fail a
// build; it makes every saved .CT write to the wrong address.
//
// A check of THIS HOST's timer (timeBeginPeriod(1) and Sleep(1)) would pass with
// Mimic.cpp deleted from the tree, so it has no place here.
//
// These numbers are deliberately spelled as literals rather than derived from
// the struct: deriving them from the same declaration they are checking would
// assert only that C++ agrees with itself.

static void Test_Mimic_MailboxLayout() {
    // Command/status header.
    EXPECT("mailbox cmd @ 0x00",          offsetof(Mimic::MailboxData, cmd)           == 0x00);
    EXPECT("mailbox status @ 0x04",       offsetof(Mimic::MailboxData, status)        == 0x04);
    EXPECT("mailbox result @ 0x08",       offsetof(Mimic::MailboxData, result)        == 0x08);
    EXPECT("mailbox initState @ 0x0C",    offsetof(Mimic::MailboxData, initState)     == 0x0C);

    // Operand slots -- reused per command as op / knobId / value / slot.
    EXPECT("mailbox instanceAddr @ 0x10", offsetof(Mimic::MailboxData, instanceAddr)  == 0x10);
    EXPECT("mailbox ufuncAddr @ 0x18",    offsetof(Mimic::MailboxData, ufuncAddr)     == 0x18);

    // UFunction metadata the DLL fills in.
    EXPECT("mailbox parmsSize @ 0x20",    offsetof(Mimic::MailboxData, parmsSize)     == 0x20);
    EXPECT("mailbox numParms @ 0x22",     offsetof(Mimic::MailboxData, numParms)      == 0x22);
    EXPECT("mailbox functionFlags @ 0x24",offsetof(Mimic::MailboxData, functionFlags) == 0x24);

    // Fixed-width string blocks. A size change here silently shifts everything
    // after it, which is the failure this test exists to make loud.
    EXPECT("mailbox className @ 0x28",    offsetof(Mimic::MailboxData, className)     == 0x28);
    EXPECT("mailbox funcName @ 0x128",    offsetof(Mimic::MailboxData, funcName)      == 0x128);
    EXPECT("mailbox errorMsg @ 0x228",    offsetof(Mimic::MailboxData, errorMsg)      == 0x228);

    // The paged in/out buffer -- CeMailboxLayout.OffParamsData is this number.
    EXPECT("mailbox paramsData @ 0x328",  offsetof(Mimic::MailboxData, paramsData)    == 0x328);

    EXPECT("mailbox className is 256",    sizeof(Mimic::MailboxData::className)  == 256);
    EXPECT("mailbox funcName is 256",     sizeof(Mimic::MailboxData::funcName)   == 256);
    EXPECT("mailbox errorMsg is 256",     sizeof(Mimic::MailboxData::errorMsg)   == 256);
    EXPECT("mailbox paramsData is 1024",  sizeof(Mimic::MailboxData::paramsData) == 1024);

    // Contract 3 grew the struct at the TAIL — which is the only place it can grow
    // without invalidating every saved .CT, so pinning that these two sit AFTER
    // paramsData (and that nothing above them moved) is the whole compatibility
    // claim, checked rather than asserted in prose.
    EXPECT("mailbox cmdFlags @ 0x728",    offsetof(Mimic::MailboxData, cmdFlags)    == 0x728);
    EXPECT("mailbox cmdOutFlags @ 0x72C", offsetof(Mimic::MailboxData, cmdOutFlags) == 0x72C);

    // Whole-struct size: 0x328 + 1024 + 8 = 1840. The header comment says "~1848",
    // which is what an unchecked number drifts into.
    EXPECT("mailbox total size 1840",     sizeof(Mimic::MailboxData) == 1840);
    EXPECT("mailbox fits one page",       sizeof(Mimic::MailboxData) <= 4096);
}

// ----- Mimic: CMD_LIST_INSTANCES page geometry ---------------------------------
//
// The wire format of one LIST_INSTANCES page depends on a single input bit, and
// the two sides that have to agree about it are written in different languages:
// Mimic.cpp packs the entries, scripts/ue5_freeze_helper.lua unpacks them. Neither
// can see the other, so the rule lives in the header both are documented against
// and is pinned here. Getting the stride wrong does not crash — it reads the high
// half of one pointer as the next object and freezes an address that is not one.
static void Test_Mimic_ListInstancesGeometry() {
    EXPECT("exact entry is 8 bytes",    Mimic::ListInstancesEntrySize(false) == 8);
    EXPECT("derived entry is 16 bytes", Mimic::ListInstancesEntrySize(true)  == 16);

    // Derived carries the per-entry UClass* witness, so it fits half as many.
    EXPECT("exact page holds 128",   Mimic::ListInstancesPerPage(false) == 128);
    EXPECT("derived page holds 64",  Mimic::ListInstancesPerPage(true)  == 64);

    // A page must never overrun paramsData — the derived format halved the count
    // rather than spilling, and this is what says so.
    EXPECT("exact page fits paramsData",
           Mimic::ListInstancesPerPage(false) * Mimic::ListInstancesEntrySize(false)
               <= sizeof(Mimic::MailboxData::paramsData));
    EXPECT("derived page fits paramsData",
           Mimic::ListInstancesPerPage(true) * Mimic::ListInstancesEntrySize(true)
               <= sizeof(Mimic::MailboxData::paramsData));

    // Both caps must be reachable inside the page budget the helper walks, or the
    // last instances are enumerated by the DLL and never fetched — a freeze that
    // silently drops its tail.
    EXPECT("exact cap fits 16 pages",
           Mimic::LIST_INSTANCES_MAX_EXACT
               <= static_cast<int>(Mimic::LIST_INSTANCES_MAX_PAGES
                                   * Mimic::ListInstancesPerPage(false)));
    EXPECT("derived cap fits 16 pages",
           Mimic::LIST_INSTANCES_MAX_DERIVED
               <= static_cast<int>(Mimic::LIST_INSTANCES_MAX_PAGES
                                   * Mimic::ListInstancesPerPage(true)));

    // The flag bits the CE Lua side writes/reads as literals.
    EXPECT("LI_IN_DERIVED = 1",    static_cast<uint32_t>(Mimic::LI_IN_DERIVED)    == 1u);
    EXPECT("LI_OUT_TRUNCATED = 1", static_cast<uint32_t>(Mimic::LI_OUT_TRUNCATED) == 1u);
}

// The Cmd / op enumerators CE Lua writes into the mailbox. Renumbering one is a
// breaking contract change (see MAILBOX_CONTRACT_MIN in Mimic.h); these values
// are duplicated in Services/CeMailboxLayout.cs and in scripts/UE5CEDumper.CT,
// neither of which the compiler can see.
static void Test_Mimic_CommandNumbering() {
    EXPECT("CMD_SET_DEBUG_CAMERA = 7", static_cast<int>(Mimic::CMD_SET_DEBUG_CAMERA) == 7);
    EXPECT("CMD_TELEPORT = 8",         static_cast<int>(Mimic::CMD_TELEPORT)         == 8);
    EXPECT("CMD_PROTECT = 9",          static_cast<int>(Mimic::CMD_PROTECT)          == 9);
    EXPECT("CMD_MOVEMENT = 10",        static_cast<int>(Mimic::CMD_MOVEMENT)         == 10);
    EXPECT("CMD_FLY = 11",             static_cast<int>(Mimic::CMD_FLY)              == 11);
    EXPECT("CMD_FOREGROUND = 12",      static_cast<int>(Mimic::CMD_FOREGROUND)       == 12);
    EXPECT("CMD_QUERY_PTR = 13",       static_cast<int>(Mimic::CMD_QUERY_PTR)        == 13);
    EXPECT("CMD_SEETHROUGH = 14",      static_cast<int>(Mimic::CMD_SEETHROUGH)       == 14);
    EXPECT("CMD_TIME = 15",            static_cast<int>(Mimic::CMD_TIME)             == 15);
    EXPECT("CMD_OFFSETS_VERDICT = 16", static_cast<int>(Mimic::CMD_OFFSETS_VERDICT)  == 16);

    // InitState -- polled as a bare memory read by the CE bootstrap, so these
    // are as load-bearing as the offsets above.
    EXPECT("INIT_IDLE = 0",    static_cast<int>(Mimic::INIT_IDLE)    == 0);
    EXPECT("INIT_RUNNING = 1", static_cast<int>(Mimic::INIT_RUNNING) == 1);
    EXPECT("INIT_READY = 2",   static_cast<int>(Mimic::INIT_READY)   == 2);
    EXPECT("INIT_FAILED = 3",  static_cast<int>(Mimic::INIT_FAILED)  == 3);
    EXPECT("INIT_SKIPPED = 4", static_cast<int>(Mimic::INIT_SKIPPED) == 4);

    // The published compatibility RANGE. A script checks MIN <= its baked
    // version <= CONTRACT before its first write.
    EXPECT("contract range is sane", Mimic::MAILBOX_CONTRACT_MIN <= Mimic::MAILBOX_CONTRACT);
    // 9 since [INVOKE-PICK-GARBAGE]: FIND_INSTANCE never hands over a destroyed object -- a meaning change an older
    // script relied on only by accident, so MIN stays 1. (8 was [LISTINSTANCES-KEEPS-TEMPLATES], no template listed;
    // 7 [INVOKE-NONSTATIC-ON-CDO], the invoke template warning; 6 [FINDINSTANCE-SUBSTRING-USERFACING], the derivation
    // pick; 5 [W5-OFFSETS-MAILBOX]; 4 [W2-TPREL-TRANSPORTS].)
    EXPECT("contract is 9",          Mimic::MAILBOX_CONTRACT     == 9);
    EXPECT("contract min is 1",      Mimic::MAILBOX_CONTRACT_MIN == 1);

    // g_mailboxContract is a SEPARATE exported symbol, read before anything is
    // written -- so CE Lua reads these three at fixed offsets too, and they are
    // the one thing a script consults to decide whether the rest of the layout
    // can be trusted. If they move, the version check itself reads garbage.
    EXPECT("contract magic @ 0x00",   offsetof(Mimic::MailboxContract, magic)   == 0x00);
    EXPECT("contract current @ 0x04", offsetof(Mimic::MailboxContract, current) == 0x04);
    EXPECT("contract minimum @ 0x08", offsetof(Mimic::MailboxContract, minimum) == 0x08);
    EXPECT("contract struct is 12",   sizeof(Mimic::MailboxContract) == 12);
    EXPECT("contract magic value",    Mimic::MAILBOX_CONTRACT_MAGIC == 0x43354555u);
}

// ----- Mimic: CMD_INVOKE routing + the init gate -----------------------------
//
// Both rules live in the header because no target compiles Mimic.cpp, so the
// header is the only place they can be stated checkably. They are the two places
// a mailbox command can pick the WRONG behaviour without failing: a wrong route
// runs a stateful UFunction on the wrong thread, a wrong init gate refuses a
// command that would have worked.

// [A3-MIMIC-INIT-FASTPATH] The mailbox's init fast path. UE5_Init publishes GObjects/GNames right after FindAll, before
// Serie / Aura init, decoy recovery and ValidateAndFixOffsets -- so "both set" alone would skip the init serialization
// for the tail of every init, and a CE hotkey in that tail would run on unprobed DynOff with no "waiting" line.
static void Test_Mimic_InitFastPath() {
    EXPECT("INITFAST: both globals set and no init running takes the fast path",
           Mimic::InitFastPathOk(true, true, /*initInProgress=*/false));
    EXPECT("INITFAST: both globals set WHILE an init runs does not -- it waits in UE5_Init",
           !Mimic::InitFastPathOk(true, true, /*initInProgress=*/true));
    EXPECT("INITFAST control: a missing global never takes it, init running or not",
           !Mimic::InitFastPathOk(true, false, false) && !Mimic::InitFastPathOk(false, true, false)
           && !Mimic::InitFastPathOk(false, false, false) && !Mimic::InitFastPathOk(true, false, true)
           && !Mimic::InitFastPathOk(false, true, true) && !Mimic::InitFastPathOk(false, false, true));
    static_assert(Mimic::InitFastPathOk(true, true, false), "InitFastPathOk must be constexpr-evaluable");
}

// [TELEPORT-BUGITGO-PARENTREL] A BugIt taken from the parent-relative fallback (an attached pawn whose world-space read
// failed) must not be driven into the pawn as world coordinates, so BugItGo refuses it on the parent-relative flag
// BugItSave records.
static void Test_Wirbel_BugItGoRefusal() {
    EXPECT("BUGITGO-PARENTREL: the refusal code is -16, clear of the mailbox's own -11..-15",
           Wirbel::TP_ERR_PARENT_RELATIVE == -16);
    EXPECT("BUGITGO-PARENTREL: a stored parent-relative BugIt is refused",
           Wirbel::BugItGoRefusal(true, true) == Wirbel::TP_ERR_PARENT_RELATIVE);
    EXPECT("BUGITGO-PARENTREL control: a stored world-space BugIt goes",
           Wirbel::BugItGoRefusal(true, false) == Wirbel::TP_OK);
    EXPECT("BUGITGO-PARENTREL control: an empty slot is -6 either way -- emptiness wins",
           Wirbel::BugItGoRefusal(false, false) == Wirbel::TP_ERR_EMPTY_MARKER
           && Wirbel::BugItGoRefusal(false, true) == Wirbel::TP_ERR_EMPTY_MARKER);
    static_assert(Wirbel::BugItGoRefusal(true, false) == Wirbel::TP_OK, "BugItGoRefusal must be constexpr-evaluable");
}

// [TELEPORT-RECALL-PARENTREL] Marker Recall and Force drove a marker saved from the parent-relative fallback into the
// pawn as world coordinates. Force overrides the map check, which can be wrong; nothing makes relative numbers world
// coordinates, so Force refuses them too.
static void Test_Wirbel_RecallMarkerRefusal() {
    using Wirbel::RecallMarkerRefusal;
    EXPECT("RECALL-PARENTREL: Recall refuses a parent-relative marker",
           RecallMarkerRefusal(true, true, false, true) == Wirbel::TP_ERR_PARENT_RELATIVE);
    EXPECT("RECALL-PARENTREL: Force refuses it too",
           RecallMarkerRefusal(true, true, true, true) == Wirbel::TP_ERR_PARENT_RELATIVE);
    EXPECT("RECALL-PARENTREL: on another map it is -16, not -7 -- Force could not get past it, so it is not offered",
           RecallMarkerRefusal(true, true, false, false) == Wirbel::TP_ERR_PARENT_RELATIVE
           && RecallMarkerRefusal(true, true, true, false) == Wirbel::TP_ERR_PARENT_RELATIVE);
    EXPECT("RECALL-PARENTREL control: a world-space marker on another map is -7, and Force gets past it",
           RecallMarkerRefusal(true, false, false, false) == Wirbel::TP_ERR_MAP_MISMATCH
           && RecallMarkerRefusal(true, false, true, false) == Wirbel::TP_OK);
    EXPECT("RECALL-PARENTREL control: a world-space marker on this map goes",
           RecallMarkerRefusal(true, false, false, true) == Wirbel::TP_OK);
    EXPECT("RECALL-PARENTREL control: an empty slot is -6 whatever else holds -- emptiness wins",
           RecallMarkerRefusal(false, true, true, false) == Wirbel::TP_ERR_EMPTY_MARKER
           && RecallMarkerRefusal(false, false, false, true) == Wirbel::TP_ERR_EMPTY_MARKER);
    static_assert(RecallMarkerRefusal(true, false, false, true) == Wirbel::TP_OK,
                  "RecallMarkerRefusal must be constexpr-evaluable");
}

// [TELEPORT-RECALL-PARENTREL] The undo slot must not take a parent-relative pose, or Recall last drives relative
// numbers into the pawn as world coordinates. It keeps its previous pose instead, as it does for a pose it could not
// read.
static void Test_Wirbel_StoresUndoPoint() {
    EXPECT("RECALL-PARENTREL: a parent-relative pose does not become the undo point",
           !Wirbel::StoresUndoPoint(true, true));
    EXPECT("RECALL-PARENTREL control: a world-space pose does",
           Wirbel::StoresUndoPoint(true, false));
    EXPECT("RECALL-PARENTREL control: an unreadable pose never did",
           !Wirbel::StoresUndoPoint(false, false) && !Wirbel::StoresUndoPoint(false, true));
    static_assert(Wirbel::StoresUndoPoint(true, false), "StoresUndoPoint must be constexpr-evaluable");
}

static void Test_Mimic_InvokeRouting() {
    constexpr uint32_t N = Mimic::FUNC_FLAG_NATIVE;   // 0x0400
    constexpr uint32_t S = Mimic::FUNC_FLAG_STATIC;   // 0x2000

    // The UE bit values themselves — a generated script never sees these, but
    // getting one wrong silently reclassifies every function.
    EXPECT("FUNC_FLAG_NATIVE = 0x400",  N == 0x00000400u);
    EXPECT("FUNC_FLAG_STATIC = 0x2000", S == 0x00002000u);

    // Only Native AND Static together take the direct path.
    EXPECT("native+static routes direct", Mimic::ShouldRouteDirectInvoke(N | S, true));
    EXPECT("native alone queues",         !Mimic::ShouldRouteDirectInvoke(N, true));
    EXPECT("static alone queues",         !Mimic::ShouldRouteDirectInvoke(S, true));
    EXPECT("no flags queues",             !Mimic::ShouldRouteDirectInvoke(0, true));

    // Unrelated bits must not disturb the verdict either way.
    EXPECT("extra flags keep direct",
           Mimic::ShouldRouteDirectInvoke(N | S | 0x00000001u | 0x04000000u, true));
    EXPECT("extra flags keep queued",
           !Mimic::ShouldRouteDirectInvoke(N | 0x00000001u | 0x04000000u, true));

    // THE UNRESOLVED RULE. `flagsResolved=false` is what the caller passes when it could
    // not re-read the UFunction — and it must beat any flag value, because the
    // alternative is trusting a mailbox field the previous command wrote. If this
    // assertion is dropped, a stale Native|Static routes a stateful actor
    // UFunction off the game thread and nothing reports it.
    EXPECT("unresolved never routes direct",
           !Mimic::ShouldRouteDirectInvoke(N | S, false));
    EXPECT("unresolved with 0xFFFFFFFF never routes direct",
           !Mimic::ShouldRouteDirectInvoke(0xFFFFFFFFu, false));

    // The two commands that REPURPOSE functionFlags as a page count. Their values
    // are small, so they can never satisfy the mask — the stale-field hazard is a
    // false NEGATIVE from these, and a false POSITIVE only from CMD_FIND_FUNCTION
    // having resolved a different function. Pinned so a future page-count encoding
    // that happens to set both bits cannot arrive unnoticed.
    for (uint32_t pages = 1; pages <= 64; ++pages) {
        if (Mimic::ShouldRouteDirectInvoke(pages, true)) {
            EXPECT("a LIST_* page count must never look static-native", false);
            break;
        }
    }
    EXPECT("page counts never look static-native", true);
}

// [UE-OVERRIDE-411] CMD_INVOKE hands ProcessEvent the fixed paramsData slab, so the function's own parameter chain must
// be compared with it. The CE helper's `parmsSize > 1024` gate reads a ParmsSize the tail read gave -- a few bytes when
// the version is from the wrong side of 4.18 -- so it cannot be the only gate.
static void Test_Mimic_InvokeSlab() {
    constexpr uint32_t slab = sizeof(Mimic::MailboxData::paramsData);
    EXPECT("INVOKESLAB setup: the slab is paramsData's 1024 bytes", slab == 1024);

    EXPECT("INVOKESLAB control: a block that ends at the slab's end fits",
           Mimic::InvokeSlabRefusal(true, slab, slab) == 0);
    EXPECT("INVOKESLAB control: a function with no parameters fits", Mimic::InvokeSlabRefusal(true, 0, slab) == 0);
    EXPECT("INVOKESLAB ⭐: a block one byte past the slab is refused",
           Mimic::InvokeSlabRefusal(true, slab + 1, slab) == Mimic::MB_ERR_INVOKE_TOO_LARGE);
    // The misread shape: a 4.15 title read as 4.18 reads ParmsSize at the NumParms byte (3), while an
    // FMinimalViewInfo-sized out parameter ends at 0x810. The buffer CMD_INVOKE sizes with is the chain's end.
    const uint32_t misread = DynOff::ProcessEventBufferBytes(3, 0x810);
    EXPECT("INVOKESLAB ⭐: a misread ParmsSize of 3 does not let a 0x810-byte block through",
           Mimic::InvokeSlabRefusal(true, misread, slab) == Mimic::MB_ERR_INVOKE_TOO_LARGE);
    EXPECT("INVOKESLAB ⭐: a function that does not resolve is refused, whatever the size",
           Mimic::InvokeSlabRefusal(false, 0, slab) == Mimic::MB_ERR_INVOKE_UNRESOLVED
           && Mimic::InvokeSlabRefusal(false, 16, slab) == Mimic::MB_ERR_INVOKE_UNRESOLVED);

    // ProcessEvent's own codes ride the same `result` field (Frieren.h), and so do -10 / -11.
    // [VND584-01] -14, the object-parameter refusal, rides the same field.
    // [VND584-06] ...and -15, a UFunction that is not the instance's class chain's.
    const int32_t refusals[] = { Mimic::MB_ERR_INVOKE_UNRESOLVED, Mimic::MB_ERR_INVOKE_TOO_LARGE,
                                 Mimic::MB_ERR_INVOKE_OBJECT_PARAM, Mimic::MB_ERR_INVOKE_NOT_OWNED };
    constexpr size_t kRefusals = sizeof(refusals) / sizeof(refusals[0]);
    bool distinct = true;
    for (size_t i = 0; i < kRefusals; ++i) {
        distinct = distinct && refusals[i] < 0;
        for (size_t j = i + 1; j < kRefusals; ++j) distinct = distinct && refusals[i] != refusals[j];
        for (int32_t taken : { -1, -2, -3, -4, -5, -6, -7, -8, -10, -11 }) distinct = distinct && taken != refusals[i];
    }
    EXPECT("INVOKESLAB: the refusals are negative, distinct, and apart from every code already in `result`",
           distinct);
}

static void Test_Mimic_CommandRequiresInit() {
    // The ONE exemption, and the reason it is safe: Grausam touches no UObject and
    // the pipe path gates it on nothing.
    EXPECT("CMD_FOREGROUND is exempt", !Mimic::CommandRequiresInit(Mimic::CMD_FOREGROUND));
    // [W5-OFFSETS-MAILBOX] The second exemption. Its whole job is to report that the offsets are NOT measured --
    // including the case where no probe ran at all -- so gating it would replace the answer with "-10 not initialized".
    EXPECT("CMD_OFFSETS_VERDICT is init-exempt",
           !Mimic::CommandRequiresInit(Mimic::CMD_OFFSETS_VERDICT));

    // Negative control — everything else must still be gated. This is the half
    // that matters: over-exempting turns "-10 DLL not initialized" into a handler
    // dereferencing caches the scan never filled. Enumerated explicitly rather
    // than looped so adding a Cmd forces a decision here.
    EXPECT("CMD_INVOKE needs init",           Mimic::CommandRequiresInit(Mimic::CMD_INVOKE));
    EXPECT("CMD_FIND_INSTANCE needs init",    Mimic::CommandRequiresInit(Mimic::CMD_FIND_INSTANCE));
    EXPECT("CMD_FIND_FUNCTION needs init",    Mimic::CommandRequiresInit(Mimic::CMD_FIND_FUNCTION));
    EXPECT("CMD_INVOKE_BY_NAME needs init",   Mimic::CommandRequiresInit(Mimic::CMD_INVOKE_BY_NAME));
    EXPECT("CMD_LIST_FUNCTIONS needs init",   Mimic::CommandRequiresInit(Mimic::CMD_LIST_FUNCTIONS));
    EXPECT("CMD_LIST_INSTANCES needs init",   Mimic::CommandRequiresInit(Mimic::CMD_LIST_INSTANCES));
    EXPECT("CMD_SET_DEBUG_CAMERA needs init", Mimic::CommandRequiresInit(Mimic::CMD_SET_DEBUG_CAMERA));
    EXPECT("CMD_TELEPORT needs init",         Mimic::CommandRequiresInit(Mimic::CMD_TELEPORT));
    EXPECT("CMD_PROTECT needs init",          Mimic::CommandRequiresInit(Mimic::CMD_PROTECT));
    EXPECT("CMD_MOVEMENT needs init",         Mimic::CommandRequiresInit(Mimic::CMD_MOVEMENT));
    EXPECT("CMD_FLY needs init",              Mimic::CommandRequiresInit(Mimic::CMD_FLY));
    // Documented as "read-only + thread-agnostic", which is NOT the same claim:
    // it reads the caches the scan fills and iterates GObjects.
    EXPECT("CMD_QUERY_PTR needs init",        Mimic::CommandRequiresInit(Mimic::CMD_QUERY_PTR));
    EXPECT("CMD_SEETHROUGH needs init",       Mimic::CommandRequiresInit(Mimic::CMD_SEETHROUGH));
    // "Pure reflected memory write" — reflected means GObjects.
    EXPECT("CMD_TIME needs init",             Mimic::CommandRequiresInit(Mimic::CMD_TIME));

    // An unknown command must be gated too: it falls through to "Unknown command",
    // and the gate is the cheaper refusal.
    EXPECT("an unknown cmd is gated", Mimic::CommandRequiresInit(9999));

    // Exactly TWO exemptions across the whole declared command space — CMD_FOREGROUND (pure Win32) and
    // CMD_OFFSETS_VERDICT (its answer IS the init state). A future handler that quietly adds itself to the
    // exemption list trips this. ⚠ The count and this comment must move together: they said ONE while the
    // EXPECT below said two, which is how a reader gets the wrong answer from the file that pins it.
    // [A1-REVIEW6-PINS]
    int exempt = 0;
    for (int32_t c = 0; c <= Mimic::CMD_OFFSETS_VERDICT; ++c)
        if (!Mimic::CommandRequiresInit(c)) ++exempt;
    EXPECT("exactly two commands are init-exempt", exempt == 2);
}

// ----- Flamme: the hint-cache publish gate ------------------------------------
//
// The rule that decides whether a staged temp may be renamed over the real cache.
// Getting it wrong in the permissive direction publishes a TRUNCATED JSON document
// over the only copy, and LoadHints then returns empty for every game at once —
// pattern IDs, ueVersion, the user's version override and the invoke timeout.
// dll_core_test compiles Flamme.cpp (the locked read-modify-write is tested there); this
// predicate is pure, so it is pinned here as well.
static void Test_Flamme_AtomicPublishGate() {
    using Flamme::ShouldPublishAtomicWrite;

    // The one passing shape: stream clean, size readable, size exact.
    EXPECT("clean write publishes",  ShouldPublishAtomicWrite(true, true, 4096, 4096));

    // Each detector alone must be able to veto — if either could not, it would be
    // decoration rather than a second detector.
    EXPECT("stream failure refuses", !ShouldPublishAtomicWrite(false, true, 4096, 4096));
    EXPECT("short write refuses",    !ShouldPublishAtomicWrite(true, true, 4095, 4096));

    // The direction that actually happens on a full volume: the stream reports fine
    // (the failure surfaced only at flush on some CRTs) but the bytes are not there.
    EXPECT("silent truncation refuses", !ShouldPublishAtomicWrite(true, true, 0, 4096));

    // trunc failed / something appended — longer is as wrong as shorter.
    EXPECT("over-long file refuses", !ShouldPublishAtomicWrite(true, true, 4097, 4096));

    // An unmeasurable file is not a verified one. This is the branch a "size == 0
    // means we could not read it" shortcut would get backwards.
    EXPECT("unknown size refuses",   !ShouldPublishAtomicWrite(true, false, 0, 4096));
    EXPECT("unknown size refuses even when the numbers would match",
           !ShouldPublishAtomicWrite(true, false, 4096, 4096));

    // Large files must not overflow or wrap the comparison — the cache grows one
    // record per game, forever.
    EXPECT("large exact match publishes",
           ShouldPublishAtomicWrite(true, true, 3000000000ull, 3000000000ull));
    EXPECT("large off-by-one refuses",
           !ShouldPublishAtomicWrite(true, true, 3000000000ull, 3000000001ull));

    // Degenerate but well-defined: no special-casing of an empty document.
    EXPECT("empty exact match publishes", ShouldPublishAtomicWrite(true, true, 0, 0));
}

// ----- Radar: SizeOf + NameOf + parsers ---------------------------------

static void Test_ValueScan_DataTypeSizes() {
    EXPECT("SizeOf Int8 = 1",   Radar::SizeOf(Radar::DataType::Int8)   == 1);
    EXPECT("SizeOf Int16 = 2",  Radar::SizeOf(Radar::DataType::Int16)  == 2);
    EXPECT("SizeOf Int32 = 4",  Radar::SizeOf(Radar::DataType::Int32)  == 4);
    EXPECT("SizeOf Int64 = 8",  Radar::SizeOf(Radar::DataType::Int64)  == 8);
    EXPECT("SizeOf UInt8 = 1",  Radar::SizeOf(Radar::DataType::UInt8)  == 1);
    EXPECT("SizeOf UInt16 = 2", Radar::SizeOf(Radar::DataType::UInt16) == 2);
    EXPECT("SizeOf UInt32 = 4", Radar::SizeOf(Radar::DataType::UInt32) == 4);
    EXPECT("SizeOf UInt64 = 8", Radar::SizeOf(Radar::DataType::UInt64) == 8);
    EXPECT("SizeOf Float = 4",  Radar::SizeOf(Radar::DataType::Float)  == 4);
    EXPECT("SizeOf Double = 8", Radar::SizeOf(Radar::DataType::Double) == 8);
    EXPECT("SizeOf Bool = 1",   Radar::SizeOf(Radar::DataType::Bool)   == 1);
    // String types — variable length, signalled by SizeOf = 0.
    EXPECT("SizeOf FString = 0", Radar::SizeOf(Radar::DataType::FString) == 0);
    EXPECT("SizeOf FName = 0",   Radar::SizeOf(Radar::DataType::FName)   == 0);
    EXPECT("SizeOf FText = 0",   Radar::SizeOf(Radar::DataType::FText)   == 0);
    // Vector types — VARIABLE width, signalled by SizeOf = 0 like the
    // string + multi-numeric families. UE5's LWC made "FVector" 3xdouble (24B)
    // while "FVector3f" stayed 3xfloat (12B), so no single constant is true;
    // the per-field width lives in FieldDescriptor::vectorWidth.
    EXPECT("SizeOf FVector = 0 (variable)",    Radar::SizeOf(Radar::DataType::FVector)    == 0);
    EXPECT("SizeOf FRotator = 0 (variable)",   Radar::SizeOf(Radar::DataType::FRotator)   == 0);
    EXPECT("SizeOf FTransform = 0 (variable)", Radar::SizeOf(Radar::DataType::FTransform) == 0);
    // Multi-numeric meta types — variable width, signalled by SizeOf = 0.
    EXPECT("SizeOf NumericNoByte = 0", Radar::SizeOf(Radar::DataType::NumericNoByte) == 0);
    EXPECT("SizeOf NumericAll = 0",    Radar::SizeOf(Radar::DataType::NumericAll)    == 0);
}

static void Test_ValueScan_ParseDataTypeRoundTrip() {
    using DT = Radar::DataType;
    DT got;
    EXPECT("parse Int32",   Radar::TryParseDataType("Int32",  got) && got == DT::Int32);
    EXPECT("parse Float",   Radar::TryParseDataType("Float",  got) && got == DT::Float);
    EXPECT("parse Bool",    Radar::TryParseDataType("Bool",   got) && got == DT::Bool);
    EXPECT("parse UInt64",  Radar::TryParseDataType("UInt64", got) && got == DT::UInt64);
    // String / vector DataTypes — locks the wire-protocol shape.
    EXPECT("parse FString", Radar::TryParseDataType("FString", got) && got == DT::FString);
    EXPECT("parse FName",   Radar::TryParseDataType("FName",   got) && got == DT::FName);
    EXPECT("parse FText",   Radar::TryParseDataType("FText",   got) && got == DT::FText);
    EXPECT("parse FVector",  Radar::TryParseDataType("FVector",  got) && got == DT::FVector);
    EXPECT("parse FRotator", Radar::TryParseDataType("FRotator", got) && got == DT::FRotator);
    EXPECT("parse FTransform", Radar::TryParseDataType("FTransform", got) && got == DT::FTransform);
    // Multi-numeric meta DataTypes — locks the wire-protocol shape.
    EXPECT("parse NumericNoByte", Radar::TryParseDataType("NumericNoByte", got) && got == DT::NumericNoByte);
    EXPECT("parse NumericAll",    Radar::TryParseDataType("NumericAll",    got) && got == DT::NumericAll);
    EXPECT("parse rejects unknown", !Radar::TryParseDataType("TArray<Int32>", got));
    EXPECT("parse rejects empty",   !Radar::TryParseDataType("",              got));
}

static void Test_ValueScan_ScanTypePartitioning() {
    using ST = Radar::ScanType;
    EXPECT("Exact is first-scan",      Radar::IsFirstScanType(ST::Exact));
    EXPECT("Bigger is first-scan",     Radar::IsFirstScanType(ST::Bigger));
    EXPECT("Smaller is first-scan",    Radar::IsFirstScanType(ST::Smaller));
    EXPECT("Between is first-scan",    Radar::IsFirstScanType(ST::Between));
    EXPECT("Changed is prev-value",    Radar::IsPrevValueScanType(ST::Changed));
    EXPECT("Unchanged is prev-value",  Radar::IsPrevValueScanType(ST::Unchanged));
    EXPECT("Increased is prev-value",  Radar::IsPrevValueScanType(ST::Increased));
    EXPECT("Decreased is prev-value",  Radar::IsPrevValueScanType(ST::Decreased));
    // No overlap between first-scan and prev-value partitions:
    EXPECT("Exact is NOT prev-value",  !Radar::IsPrevValueScanType(ST::Exact));
    EXPECT("Changed is NOT first-scan", !Radar::IsFirstScanType(ST::Changed));
    // Substring predicates are first-scan eligible.
    EXPECT("Contains is first-scan",   Radar::IsFirstScanType(ST::Contains));
    EXPECT("StartsWith is first-scan", Radar::IsFirstScanType(ST::StartsWith));
    EXPECT("EndsWith is first-scan",   Radar::IsFirstScanType(ST::EndsWith));
    EXPECT("Contains is NOT prev-value",   !Radar::IsPrevValueScanType(ST::Contains));
}

static void Test_ValueScan_TypeFamilyPredicates() {
    using DT = Radar::DataType;
    using ST = Radar::ScanType;
    // IsStringDataType: only the three string types.
    EXPECT("FString isString",  Radar::IsStringDataType(DT::FString));
    EXPECT("FName isString",    Radar::IsStringDataType(DT::FName));
    EXPECT("FText isString",    Radar::IsStringDataType(DT::FText));
    EXPECT("Int32 NOT isString", !Radar::IsStringDataType(DT::Int32));
    EXPECT("Float NOT isString", !Radar::IsStringDataType(DT::Float));
    EXPECT("FVector NOT isString", !Radar::IsStringDataType(DT::FVector));
    // IsVectorDataType: only the three vector types.
    EXPECT("FVector isVector",    Radar::IsVectorDataType(DT::FVector));
    EXPECT("FRotator isVector",   Radar::IsVectorDataType(DT::FRotator));
    EXPECT("FTransform isVector", Radar::IsVectorDataType(DT::FTransform));
    EXPECT("Int32 NOT isVector",  !Radar::IsVectorDataType(DT::Int32));
    EXPECT("FString NOT isVector", !Radar::IsVectorDataType(DT::FString));
    // IsSubstringScanType: only Contains/StartsWith/EndsWith.
    EXPECT("Contains is substring",   Radar::IsSubstringScanType(ST::Contains));
    EXPECT("StartsWith is substring", Radar::IsSubstringScanType(ST::StartsWith));
    EXPECT("EndsWith is substring",   Radar::IsSubstringScanType(ST::EndsWith));
    EXPECT("Exact NOT substring",   !Radar::IsSubstringScanType(ST::Exact));
    EXPECT("Bigger NOT substring",  !Radar::IsSubstringScanType(ST::Bigger));
    EXPECT("Changed NOT substring", !Radar::IsSubstringScanType(ST::Changed));
}

static void Test_ValueScan_IsScanTypeValidFor() {
    using DT = Radar::DataType;
    using ST = Radar::ScanType;
    // Numerics: substring predicates reject, ordering predicates accept.
    EXPECT("Int32 Exact valid",    Radar::IsScanTypeValidFor(DT::Int32, ST::Exact));
    EXPECT("Int32 Bigger valid",   Radar::IsScanTypeValidFor(DT::Int32, ST::Bigger));
    EXPECT("Int32 Changed valid",  Radar::IsScanTypeValidFor(DT::Int32, ST::Changed));
    EXPECT("Int32 Contains REJ",   !Radar::IsScanTypeValidFor(DT::Int32, ST::Contains));
    EXPECT("Int32 StartsWith REJ", !Radar::IsScanTypeValidFor(DT::Int32, ST::StartsWith));
    EXPECT("Float EndsWith REJ",   !Radar::IsScanTypeValidFor(DT::Float, ST::EndsWith));
    // Strings: ordering predicates reject, substring + Exact + Changed/Unchanged accept.
    EXPECT("FString Exact valid",     Radar::IsScanTypeValidFor(DT::FString, ST::Exact));
    EXPECT("FString Contains valid",  Radar::IsScanTypeValidFor(DT::FString, ST::Contains));
    EXPECT("FString StartsWith valid", Radar::IsScanTypeValidFor(DT::FString, ST::StartsWith));
    EXPECT("FName EndsWith valid",    Radar::IsScanTypeValidFor(DT::FName,   ST::EndsWith));
    EXPECT("FText Changed valid",     Radar::IsScanTypeValidFor(DT::FText,   ST::Changed));
    EXPECT("FText Unchanged valid",   Radar::IsScanTypeValidFor(DT::FText,   ST::Unchanged));
    EXPECT("FString Bigger REJ",   !Radar::IsScanTypeValidFor(DT::FString, ST::Bigger));
    EXPECT("FString Smaller REJ",  !Radar::IsScanTypeValidFor(DT::FString, ST::Smaller));
    EXPECT("FString Between REJ",  !Radar::IsScanTypeValidFor(DT::FString, ST::Between));
    EXPECT("FString Increased REJ", !Radar::IsScanTypeValidFor(DT::FString, ST::Increased));
    EXPECT("FString Decreased REJ", !Radar::IsScanTypeValidFor(DT::FString, ST::Decreased));
    // Vectors: substring predicates reject; ordering predicates accept.
    EXPECT("FVector Exact valid",    Radar::IsScanTypeValidFor(DT::FVector, ST::Exact));
    EXPECT("FVector Bigger valid",   Radar::IsScanTypeValidFor(DT::FVector, ST::Bigger));
    EXPECT("FVector Between valid",  Radar::IsScanTypeValidFor(DT::FVector, ST::Between));
    EXPECT("FVector Changed valid",  Radar::IsScanTypeValidFor(DT::FVector, ST::Changed));
    EXPECT("FRotator Contains REJ", !Radar::IsScanTypeValidFor(DT::FRotator, ST::Contains));
    // Multi-numeric meta type behaves like a numeric: ordering accept,
    // substring reject.
    EXPECT("NumericNoByte Exact valid",   Radar::IsScanTypeValidFor(DT::NumericNoByte, ST::Exact));
    EXPECT("NumericNoByte Bigger valid",  Radar::IsScanTypeValidFor(DT::NumericNoByte, ST::Bigger));
    EXPECT("NumericNoByte Between valid", Radar::IsScanTypeValidFor(DT::NumericNoByte, ST::Between));
    EXPECT("NumericNoByte Changed valid", Radar::IsScanTypeValidFor(DT::NumericNoByte, ST::Changed));
    EXPECT("NumericNoByte Contains REJ", !Radar::IsScanTypeValidFor(DT::NumericNoByte, ST::Contains));
    EXPECT("NumericAll Exact valid",   Radar::IsScanTypeValidFor(DT::NumericAll, ST::Exact));
    EXPECT("NumericAll Bigger valid",  Radar::IsScanTypeValidFor(DT::NumericAll, ST::Bigger));
    EXPECT("NumericAll Contains REJ", !Radar::IsScanTypeValidFor(DT::NumericAll, ST::Contains));
}

// ----- Radar: multi-numeric meta type -----------------------------------

static void Test_ValueScan_MultiNumericMembers() {
    using DT = Radar::DataType;
    EXPECT("NumericNoByte is multi-numeric",  Radar::IsMultiNumericDataType(DT::NumericNoByte));
    EXPECT("NumericAll is multi-numeric",     Radar::IsMultiNumericDataType(DT::NumericAll));
    EXPECT("Int32 is NOT multi-numeric",     !Radar::IsMultiNumericDataType(DT::Int32));
    EXPECT("FString is NOT multi-numeric",   !Radar::IsMultiNumericDataType(DT::FString));

    const auto& m = Radar::MultiNumericMembers(DT::NumericNoByte);
    EXPECT("NumericNoByte has 8 members", m.size() == 8);
    auto has = [](const std::vector<DT>& v, DT d) {
        for (auto x : v) if (x == d) return true;
        return false;
    };
    EXPECT("members include Int16",  has(m, DT::Int16));
    EXPECT("members include UInt16", has(m, DT::UInt16));
    EXPECT("members include Int32",  has(m, DT::Int32));
    EXPECT("members include UInt32", has(m, DT::UInt32));
    EXPECT("members include Int64",  has(m, DT::Int64));
    EXPECT("members include UInt64", has(m, DT::UInt64));
    EXPECT("members include Float",  has(m, DT::Float));
    EXPECT("members include Double", has(m, DT::Double));
    // The "no byte" contract: no 1-byte or bool members.
    EXPECT("members exclude Int8",  !has(m, DT::Int8));
    EXPECT("members exclude UInt8", !has(m, DT::UInt8));
    EXPECT("members exclude Bool",  !has(m, DT::Bool));

    // NumericAll = NumericNoByte + { Int8, UInt8 } (10 members), still no Bool.
    const auto& ma = Radar::MultiNumericMembers(DT::NumericAll);
    EXPECT("NumericAll has 10 members", ma.size() == 10);
    EXPECT("NumericAll includes Int8",  has(ma, DT::Int8));
    EXPECT("NumericAll includes UInt8", has(ma, DT::UInt8));
    EXPECT("NumericAll includes Int32", has(ma, DT::Int32));
    EXPECT("NumericAll includes Double",has(ma, DT::Double));
    EXPECT("NumericAll excludes Bool", !has(ma, DT::Bool));
    // Non-meta types yield an empty member set.
    EXPECT("Int32 members empty", Radar::MultiNumericMembers(DT::Int32).empty());
}

static void Test_ValueScan_DataTypeFromPropertyTypeName() {
    using DT = Radar::DataType;
    DT got;
    EXPECT("IntProperty -> Int32",     Radar::TryDataTypeFromPropertyTypeName("IntProperty", got)    && got == DT::Int32);
    EXPECT("Int16Property -> Int16",   Radar::TryDataTypeFromPropertyTypeName("Int16Property", got)  && got == DT::Int16);
    EXPECT("Int64Property -> Int64",   Radar::TryDataTypeFromPropertyTypeName("Int64Property", got)  && got == DT::Int64);
    EXPECT("UInt16Property -> UInt16", Radar::TryDataTypeFromPropertyTypeName("UInt16Property", got) && got == DT::UInt16);
    EXPECT("UInt32Property -> UInt32", Radar::TryDataTypeFromPropertyTypeName("UInt32Property", got) && got == DT::UInt32);
    EXPECT("UInt64Property -> UInt64", Radar::TryDataTypeFromPropertyTypeName("UInt64Property", got) && got == DT::UInt64);
    EXPECT("FloatProperty -> Float",   Radar::TryDataTypeFromPropertyTypeName("FloatProperty", got)  && got == DT::Float);
    EXPECT("DoubleProperty -> Double", Radar::TryDataTypeFromPropertyTypeName("DoubleProperty", got) && got == DT::Double);
    // 1-byte families resolve too (NumericAll includes them; NumericNoByte
    // simply never feeds them in via its PropertyTypeNames union).
    EXPECT("ByteProperty -> UInt8",  Radar::TryDataTypeFromPropertyTypeName("ByteProperty", got) && got == DT::UInt8);
    EXPECT("Int8Property -> Int8",   Radar::TryDataTypeFromPropertyTypeName("Int8Property", got)  && got == DT::Int8);
    // EnumProperty resolves to UInt8 (enums are 1-byte in the overwhelming
    // majority); rejecting it would leave enum-backed state fields invisible to
    // every meta value scan.
    EXPECT("EnumProperty -> UInt8",  Radar::TryDataTypeFromPropertyTypeName("EnumProperty", got) && got == DT::UInt8);
    // Bool + non-numeric still reject.
    EXPECT("BoolProperty rejected",  !Radar::TryDataTypeFromPropertyTypeName("BoolProperty", got));
    EXPECT("StrProperty rejected",   !Radar::TryDataTypeFromPropertyTypeName("StrProperty", got));
    EXPECT("StructProperty rejected",!Radar::TryDataTypeFromPropertyTypeName("StructProperty", got));

    // PropertyTypeNames(meta) MUST be exactly the set that
    // TryDataTypeFromPropertyTypeName resolves — otherwise a field could
    // be accepted into the scan index yet fail per-field resolution.
    auto allResolve = [](const std::vector<std::string>& names) {
        for (const auto& n : names) {
            DT d;
            if (!Radar::TryDataTypeFromPropertyTypeName(n, d)) return false;
        }
        return true;
    };
    auto hasName = [](const std::vector<std::string>& v, const char* n) {
        for (const auto& s : v) if (s == n) return true;
        return false;
    };
    const auto& noByteNames = Radar::PropertyTypeNames(DT::NumericNoByte);
    EXPECT("NumericNoByte has 8 property names", noByteNames.size() == 8);
    EXPECT("every NumericNoByte property name resolves", allResolve(noByteNames));
    // EnumProperty is in NumericAll but NOT NumericNoByte: it resolves to UInt8,
    // a 1-byte width NumericNoByte excludes.
    const auto& allNames = Radar::PropertyTypeNames(DT::NumericAll);
    EXPECT("NumericAll has 11 property names", allNames.size() == 11);
    EXPECT("every NumericAll property name resolves", allResolve(allNames));
    EXPECT("NumericAll includes EnumProperty", hasName(allNames, "EnumProperty"));
    EXPECT("NumericNoByte excludes EnumProperty", !hasName(noByteNames, "EnumProperty"));
}

static void Test_ValueScan_PropertyTypeNameOf_Inverse() {
    using DT = Radar::DataType;
    // PropertyTypeNameOf must be the exact inverse of
    // TryDataTypeFromPropertyTypeName for every concrete numeric width — the
    // Native-C scan stamps raw descriptors with PropertyTypeNameOf(dt) and refine
    // re-resolves them via TryDataTypeFromPropertyTypeName, so a mismatch would
    // silently drop native candidates on the first Next Scan.
    const DT widths[] = {
        DT::Int8, DT::UInt8, DT::Int16, DT::UInt16, DT::Int32,
        DT::UInt32, DT::Int64, DT::UInt64, DT::Float, DT::Double,
    };
    for (DT w : widths) {
        const char* name = Radar::PropertyTypeNameOf(w);
        EXPECT("PropertyTypeNameOf non-empty", name[0] != '\0');
        DT back;
        EXPECT("PropertyTypeNameOf round-trips",
               Radar::TryDataTypeFromPropertyTypeName(name, back) && back == w);
    }
    // Non-numeric / meta / bool have no property-type name.
    EXPECT("Bool -> empty",         Radar::PropertyTypeNameOf(DT::Bool)[0]        == '\0');
    EXPECT("FString -> empty",      Radar::PropertyTypeNameOf(DT::FString)[0]     == '\0');
    EXPECT("FVector -> empty",      Radar::PropertyTypeNameOf(DT::FVector)[0]     == '\0');
    EXPECT("NumericNoByte -> empty",Radar::PropertyTypeNameOf(DT::NumericNoByte)[0] == '\0');
}

// Helper: does the set contain an entry for `dt`, and (optionally) does
// it decode to the expected scalar value?
// ============================================================
// Macht::PatternScanRange
// ============================================================
// A scalar loop bounded by `regionSize - patLen` as an unsigned max-start, checked
// only against the batch's SHORTEST pattern, underflows to ~1.8e19 for any pattern
// LONGER than the region, and the `pos <= maxStart` loop walks off the end — in a
// function with no SEH.
//
// The bound comes from one shared predicate, so the underflow cannot come back in
// one scan loop while the others stay guarded.
static void Test_Macht_PatternScanRange() {
    size_t maxStart = 0;

    // Ordinary case: 10-byte pattern in a 100-byte region starts anywhere in 0..90.
    maxStart = 12345;
    EXPECT("MA2 ordinary fit is allowed", Macht::PatternScanRange(100, 10, maxStart));
    EXPECT("MA2 ordinary maxStart is regionSize - patLen", maxStart == 90);

    // Exactly-fits: one valid start position, offset 0.
    maxStart = 12345;
    EXPECT("MA2 exact fit is allowed", Macht::PatternScanRange(10, 10, maxStart));
    EXPECT("MA2 exact fit maxStart is 0", maxStart == 0);

    // THE DEFECT: a pattern longer than the region must be refused, not wrapped.
    maxStart = 12345;
    EXPECT("MA2 over-long pattern is refused", !Macht::PatternScanRange(100, 200, maxStart));
    EXPECT("MA2 refusal leaves maxStart untouched (no underflow leaks out)",
           maxStart == 12345);

    // One byte too long — the boundary unsigned `regionSize - patLen` turns into SIZE_MAX.
    EXPECT("MA2 one-byte-too-long is refused", !Macht::PatternScanRange(10, 11, maxStart));

    // Empty pattern: that subtraction gives maxStart == regionSize, i.e. a
    // reported match one past the end of the region.
    EXPECT("MA2 empty pattern is refused", !Macht::PatternScanRange(100, 0, maxStart));

    // The batch scenario in full: the whole-batch guard compares the region against
    // the SHORTEST pattern, so it clears — and the long one must still be refused
    // individually. This is the combination that made it a latent crash.
    const size_t regionSize = 100, shortPat = 60, longPat = 200;
    const size_t minPatLen = shortPat < longPat ? shortPat : longPat;
    EXPECT("MA2 batch guard passes on the shortest pattern", regionSize >= minPatLen);
    EXPECT("MA2 ...but the short pattern is still individually allowed",
           Macht::PatternScanRange(regionSize, shortPat, maxStart));
    EXPECT("MA2 ...and the long one is individually refused",
           !Macht::PatternScanRange(regionSize, longPat, maxStart));
}

static void Test_ValueScan_BuildNumericTargets() {
    using DT = Radar::DataType;

    // "100" fits every member width.
    {
        Radar::NumericTargetSet ts;
        EXPECT("BuildNumericTargets(100) ok", Radar::BuildNumericTargets(DT::NumericNoByte, "100", ts));
        EXPECT("100 fits all 8 widths", ts.entries.size() == 8);
        const uint8_t* i32 = ts.Find(DT::Int32);
        EXPECT("100 Int32 entry present", i32 != nullptr);
        if (i32) { int32_t v; std::memcpy(&v, i32, 4); EXPECT("100 Int32 decodes", v == 100); }
        const uint8_t* f = ts.Find(DT::Float);
        EXPECT("100 Float entry present", f != nullptr);
        if (f) { float v; std::memcpy(&v, f, 4); EXPECT("100 Float decodes", v == 100.0f); }
    }
    // "70000" overflows 16-bit widths — no Int16/UInt16 entries.
    {
        Radar::NumericTargetSet ts;
        EXPECT("BuildNumericTargets(70000) ok", Radar::BuildNumericTargets(DT::NumericNoByte, "70000", ts));
        EXPECT("70000 has no Int16",  ts.Find(DT::Int16)  == nullptr);
        EXPECT("70000 has no UInt16", ts.Find(DT::UInt16) == nullptr);
        EXPECT("70000 has Int32",     ts.Find(DT::Int32)  != nullptr);
        EXPECT("70000 has UInt32",    ts.Find(DT::UInt32) != nullptr);
        EXPECT("70000 has Float",     ts.Find(DT::Float)  != nullptr);
    }
    // "-5" can't be unsigned — signed + float members only.
    {
        Radar::NumericTargetSet ts;
        EXPECT("BuildNumericTargets(-5) ok", Radar::BuildNumericTargets(DT::NumericNoByte, "-5", ts));
        EXPECT("-5 has Int16",   ts.Find(DT::Int16)  != nullptr);
        EXPECT("-5 has Int32",   ts.Find(DT::Int32)  != nullptr);
        EXPECT("-5 has Float",   ts.Find(DT::Float)  != nullptr);
        EXPECT("-5 has NO UInt16", ts.Find(DT::UInt16) == nullptr);
        EXPECT("-5 has NO UInt32", ts.Find(DT::UInt32) == nullptr);
        EXPECT("-5 has NO UInt64", ts.Find(DT::UInt64) == nullptr);
    }
    // A number no float can hold: nothing of that width equals it -- not 0, not infinity.
    {
        using ST = Radar::ScanType;
        auto matches = [&](const char* text, ST st, float cur) {
            Radar::NumericTargetSet ts;
            if (!Radar::BuildNumericTargets(DT::NumericNoByte, text, ts, Radar::RoundMode::Round, st)) return false;
            return Radar::ComparePredicate(DT::Float, st, reinterpret_cast<const uint8_t*>(&cur),
                                           ts.FindEntry(DT::Float), nullptr);
        };
        const float inf = std::numeric_limits<float>::infinity();
        EXPECT("float range: Exact 1e-50 is not a float 0", !matches("1e-50", ST::Exact, 0.0f));
        EXPECT("float range: Exact 1e39 is not a float infinity", !matches("1e39", ST::Exact, inf));
        EXPECT("float range: Exact -1e39 is not a float -infinity", !matches("-1e39", ST::Exact, -inf));
        EXPECT("float range: Exact 0 still finds a float 0", matches("0", ST::Exact, 0.0f));
        EXPECT("float range: Exact inf still finds infinity", matches("inf", ST::Exact, inf));
        EXPECT("float range: Smaller 1e39 takes every float", matches("1e39", ST::Smaller, 3.0e38f));
        EXPECT("float range: Bigger -1e39 takes every float", matches("-1e39", ST::Bigger, -3.0e38f));
        EXPECT("float range: Bigger 1e39 takes none", !matches("1e39", ST::Bigger, 3.0e38f));
        EXPECT("float range: Bigger 1e-50 takes 0.3", matches("1e-50", ST::Bigger, 0.3f));
        EXPECT("float range: Bigger 1e-50 does not take 0", !matches("1e-50", ST::Bigger, 0.0f));
        EXPECT("float range: Smaller 1e-50 takes 0", matches("1e-50", ST::Smaller, 0.0f));
        EXPECT("float range: Bigger -1e-50 takes 0", matches("-1e-50", ST::Bigger, 0.0f));
        Radar::NumericTargetSet ts;
        EXPECT("float range: 1e-50 ok", Radar::BuildNumericTargets(DT::NumericNoByte, "1e-50", ts));
        EXPECT("float range: 1e-50 keeps its Double", ts.Find(DT::Double) != nullptr);

        auto between = [&](const char* a, const char* b, float cur) {
            Radar::NumericTargetSet l, h;
            if (!Radar::BuildNumericBetweenTargets(DT::NumericNoByte, a, b, l, h)) return false;
            return Radar::ComparePredicate(DT::Float, ST::Between, reinterpret_cast<const uint8_t*>(&cur),
                                           l.FindEntry(DT::Float), h.Find(DT::Float));
        };
        EXPECT("float range: 1e-50..0.5 leaves 0 out", !between("1e-50", "0.5", 0.0f));
        EXPECT("float range: 1e-50..0.5 takes 0.3", between("1e-50", "0.5", 0.3f));
        EXPECT("float range: 10..1e39 takes 3e38", between("10", "1e39", 3.0e38f));
        EXPECT("float range: 10..1e39 leaves infinity out", !between("10", "1e39", inf));
        EXPECT("float range: 1e39..1e40 takes no infinity", !between("1e39", "1e40", inf));
        EXPECT("float range: ...nor the largest float", !between("1e40", "1e39", (std::numeric_limits<float>::max)()));
        EXPECT("float range: -1e39..1e39 takes 0", between("-1e39", "1e39", 0.0f));
    }
    // ---- ordered predicates against a target outside a width's range ---------
    // "Does the target fit this width" is right for Exact and WRONG for the
    // ordered predicates. Every Int16 field is smaller than 70000, but 70000 has
    // no int16 encoding, so a set built on "fits" emits no Int16 entry and the
    // engines skip every 2-byte field. The four directions are NOT symmetric.
    {
        using ST = Radar::ScanType;
        using Fit = Radar::NumericTargetSet::Fit;

        // Smaller: a target ABOVE the width's max matches every value of it.
        Radar::NumericTargetSet lo;
        EXPECT("AB4 Smaller(70000) ok",
               Radar::BuildNumericTargets(DT::NumericNoByte, "70000", lo,
                                          Radar::RoundMode::Round, ST::Smaller));
        const auto* i16 = lo.FindEntry(DT::Int16);
        EXPECT("AB4 Smaller(70000) keeps Int16", i16 != nullptr);
        EXPECT("AB4 Smaller(70000) Int16 is AlwaysTrue",
               i16 && i16->fit == Fit::AlwaysTrue);
        EXPECT("AB4 Smaller(70000) UInt16 is AlwaysTrue",
               lo.FindEntry(DT::UInt16) &&
               lo.FindEntry(DT::UInt16)->fit == Fit::AlwaysTrue);
        // An in-range width is untouched — still a real encoded target.
        EXPECT("AB4 Smaller(70000) Int32 still Encoded",
               lo.FindEntry(DT::Int32) &&
               lo.FindEntry(DT::Int32)->fit == Fit::Encoded);
        // Find() must NOT hand out the zeroed buffer of an AlwaysTrue entry:
        // comparing against 0 would be wrong in a quieter way.
        EXPECT("AB4 Find() hides an AlwaysTrue entry", lo.Find(DT::Int16) == nullptr);

        // Bigger with the SAME value is the opposite answer: nothing 16-bit
        // exceeds 70000, so skipping is correct and must be preserved.
        Radar::NumericTargetSet hi;
        Radar::BuildNumericTargets(DT::NumericNoByte, "70000", hi,
                                   Radar::RoundMode::Round, ST::Bigger);
        EXPECT("AB4 Bigger(70000) still drops Int16", hi.FindEntry(DT::Int16) == nullptr);
        EXPECT("AB4 Bigger(70000) still drops UInt16", hi.FindEntry(DT::UInt16) == nullptr);

        // The sign leak: a negative string suppresses the unsigned parse entirely,
        // so without a verdict `Bigger -5` would drop every unsigned width. Every
        // unsigned value IS bigger than -5.
        Radar::NumericTargetSet neg;
        Radar::BuildNumericTargets(DT::NumericNoByte, "-5", neg,
                                   Radar::RoundMode::Round, ST::Bigger);
        EXPECT("AB4 Bigger(-5) keeps UInt16 as AlwaysTrue",
               neg.FindEntry(DT::UInt16) &&
               neg.FindEntry(DT::UInt16)->fit == Fit::AlwaysTrue);
        EXPECT("AB4 Bigger(-5) keeps UInt32 as AlwaysTrue",
               neg.FindEntry(DT::UInt32) &&
               neg.FindEntry(DT::UInt32)->fit == Fit::AlwaysTrue);
        // ...and Smaller(-5) is the opposite: no unsigned value is below -5.
        Radar::NumericTargetSet neg2;
        Radar::BuildNumericTargets(DT::NumericNoByte, "-5", neg2,
                                   Radar::RoundMode::Round, ST::Smaller);
        EXPECT("AB4 Smaller(-5) still drops UInt16", neg2.FindEntry(DT::UInt16) == nullptr);

        // Exact is the default and carries no verdicts.
        Radar::NumericTargetSet ex;
        Radar::BuildNumericTargets(DT::NumericNoByte, "70000", ex);
        EXPECT("AB4 Exact(70000) unchanged: no Int16", ex.FindEntry(DT::Int16) == nullptr);
        EXPECT("AB4 Exact(70000) unchanged: Int32 Encoded",
               ex.FindEntry(DT::Int32) &&
               ex.FindEntry(DT::Int32)->fit == Fit::Encoded);

        // The predicate honours the verdict without reading a target, and the
        // boundary value that CLAMPING would have dropped is kept: an int16 of
        // exactly 32767 is smaller than 70000.
        int16_t edge = 32767;
        EXPECT("AB4 predicate: 32767 < 70000 via AlwaysTrue",
               Radar::ComparePredicate(DT::Int16, ST::Smaller,
                                       reinterpret_cast<const uint8_t*>(&edge),
                                       lo.FindEntry(DT::Int16)));
        // A null entry stays false rather than matching everything.
        EXPECT("AB4 predicate: null entry is false",
               !Radar::ComparePredicate(DT::Int16, ST::Bigger,
                                        reinterpret_cast<const uint8_t*>(&edge),
                                        hi.FindEntry(DT::Int16)));
        // An Encoded entry still compares normally through the same overload.
        int32_t v32 = 69999;
        EXPECT("AB4 predicate: Encoded path still compares",
               Radar::ComparePredicate(DT::Int32, ST::Smaller,
                                       reinterpret_cast<const uint8_t*>(&v32),
                                       lo.FindEntry(DT::Int32)));

        // The exact boundary of a small width: every int16 is smaller than 32768.
        Radar::NumericTargetSet b16;
        Radar::BuildNumericTargets(DT::NumericNoByte, "32768", b16,
                                   Radar::RoundMode::Round, ST::Smaller);
        EXPECT("AB4 Smaller(32768) keeps Int16 as AlwaysTrue (the boundary itself)",
               b16.FindEntry(DT::Int16) &&
               b16.FindEntry(DT::Int16)->fit == Fit::AlwaysTrue);

        // [A4-AB4-UINT64] The 64-bit members need verdicts too. A range table of only 8/16/32-bit
        // rests on the premise that a string which parsed fits the 64-bit ones -- false for a
        // negative string (never parsed as unsigned) and for one above INT64_MAX.
        EXPECT("AB4-U64 ⭐ Bigger(-5) keeps UInt64 as AlwaysTrue",
               neg.FindEntry(DT::UInt64) &&
               neg.FindEntry(DT::UInt64)->fit == Fit::AlwaysTrue);
        uint64_t u64max = UINT64_MAX;
        EXPECT("AB4-U64 ⭐ predicate: UINT64_MAX > -5 via AlwaysTrue",
               Radar::ComparePredicate(DT::UInt64, ST::Bigger,
                                       reinterpret_cast<const uint8_t*>(&u64max),
                                       neg.FindEntry(DT::UInt64)));
        EXPECT("AB4-U64 control: Smaller(-5) still drops UInt64", neg2.FindEntry(DT::UInt64) == nullptr);

        // 2^63 is the first value above INT64_MAX, and INT64_MAX has no double: it rounds UP to
        // 2^63. So `scalar > (double)INT64_MAX` is `2^63 > 2^63` and misses exactly this target.
        Radar::NumericTargetSet i63;
        Radar::BuildNumericTargets(DT::NumericNoByte, "9223372036854775808", i63,
                                   Radar::RoundMode::Round, ST::Smaller);
        EXPECT("AB4-U64 ⭐ Smaller(2^63) keeps Int64 as AlwaysTrue",
               i63.FindEntry(DT::Int64) &&
               i63.FindEntry(DT::Int64)->fit == Fit::AlwaysTrue);
        EXPECT("AB4-U64 control: Smaller(2^63) is a real Encoded target for UInt64",
               i63.FindEntry(DT::UInt64) &&
               i63.FindEntry(DT::UInt64)->fit == Fit::Encoded);
        Radar::NumericTargetSet i63b;
        Radar::BuildNumericTargets(DT::NumericNoByte, "9223372036854775808", i63b,
                                   Radar::RoundMode::Round, ST::Bigger);
        EXPECT("AB4-U64 control: Bigger(2^63) still drops Int64", i63b.FindEntry(DT::Int64) == nullptr);

        // The same boundary one width up: UINT64_MAX rounds up to 2^64.
        Radar::NumericTargetSet u64;
        Radar::BuildNumericTargets(DT::NumericNoByte, "18446744073709551616", u64,
                                   Radar::RoundMode::Round, ST::Smaller);
        EXPECT("AB4-U64 ⭐ Smaller(2^64) keeps UInt64 as AlwaysTrue",
               u64.FindEntry(DT::UInt64) &&
               u64.FindEntry(DT::UInt64)->fit == Fit::AlwaysTrue);
        EXPECT("AB4-U64 ⭐ Smaller(2^64) keeps Int64 as AlwaysTrue",
               u64.FindEntry(DT::Int64) &&
               u64.FindEntry(DT::Int64)->fit == Fit::AlwaysTrue);
        // Exact never carries a verdict, whatever the width.
        Radar::NumericTargetSet exNeg;
        Radar::BuildNumericTargets(DT::NumericNoByte, "-5", exNeg);
        EXPECT("AB4-U64 control: Exact(-5) still has no UInt64", exNeg.FindEntry(DT::UInt64) == nullptr);

        // A '-'-prefixed target whose integer value is 0 ("-0", or a negative fraction that rounds
        // to 0) gets an unsigned reading: a sign CHARACTER that suppressed the unsigned parse would
        // drop every unsigned width, even under Exact, while the snapshot matcher keeps them.
        Radar::NumericTargetSet mz;
        Radar::BuildNumericTargets(DT::NumericNoByte, "-0", mz);
        EXPECT("AB4-SIGN ⭐ Exact(-0) has an encoded UInt16 target",
               mz.FindEntry(DT::UInt16) && mz.FindEntry(DT::UInt16)->fit == Fit::Encoded);
        uint16_t zero16 = 0;
        EXPECT("AB4-SIGN ⭐ predicate: a UInt16 holding 0 equals -0",
               Radar::ComparePredicate(DT::UInt16, ST::Exact,
                                       reinterpret_cast<const uint8_t*>(&zero16), mz.FindEntry(DT::UInt16)));
        Radar::NumericTargetSet mzf;
        Radar::BuildNumericTargets(DT::NumericNoByte, "-0.3", mzf, Radar::RoundMode::Round, ST::Bigger);
        EXPECT("AB4-SIGN ⭐ Bigger(-0.3) rounds to 0 and keeps UInt32 as an encoded target",
               mzf.FindEntry(DT::UInt32) && mzf.FindEntry(DT::UInt32)->fit == Fit::Encoded);
        Radar::NumericTargetSet m1;
        Radar::BuildNumericTargets(DT::NumericNoByte, "-1", m1);
        EXPECT("AB4-SIGN control: Exact(-1) still has no UInt16", m1.FindEntry(DT::UInt16) == nullptr);
    }

    // "100.5" is non-integral. Float/Double keep the exact 100.5; integer widths
    // are COERCED to the displayed integer via the rounding mode —
    // default Round: round(100.5)=101 (half-away). So it fits all 8 widths.
    {
        Radar::NumericTargetSet ts;
        EXPECT("BuildNumericTargets(100.5) ok", Radar::BuildNumericTargets(DT::NumericNoByte, "100.5", ts));
        EXPECT("100.5 (Round) fits all 8 widths", ts.entries.size() == 8);
        const uint8_t* d = ts.Find(DT::Double);
        if (d) { double v; std::memcpy(&v, d, 8); EXPECT("100.5 Double keeps exact 100.5", v == 100.5); }
        const uint8_t* i32 = ts.Find(DT::Int32);
        EXPECT("100.5 Int32 entry present (coerced)", i32 != nullptr);
        if (i32) { int32_t v; std::memcpy(&v, i32, 4); EXPECT("100.5 Round -> Int32 == 101", v == 101); }
    }
    // Rounding-mode integer coercion: "10.9" reduces to 11 (Round), 10 (Trunc),
    // 11 (Ceil) for integer widths; Float always keeps 10.9. (The 10~11 / 11~11
    // Between-on-integer behavior the user asked about.)
    {
        Radar::NumericTargetSet tr, tt, tc;
        Radar::BuildNumericTargets(DT::NumericNoByte, "10.9", tr, Radar::RoundMode::Round);
        Radar::BuildNumericTargets(DT::NumericNoByte, "10.9", tt, Radar::RoundMode::Trunc);
        Radar::BuildNumericTargets(DT::NumericNoByte, "10.9", tc, Radar::RoundMode::Ceil);
        const uint8_t* r = tr.Find(DT::Int32);
        const uint8_t* t = tt.Find(DT::Int32);
        const uint8_t* c = tc.Find(DT::Int32);
        EXPECT("10.9 coerced entries present", r && t && c);
        if (r) { int32_t v; std::memcpy(&v, r, 4); EXPECT("10.9 Round -> 11", v == 11); }
        if (t) { int32_t v; std::memcpy(&v, t, 4); EXPECT("10.9 Trunc -> 10", v == 10); }
        if (c) { int32_t v; std::memcpy(&v, c, 4); EXPECT("10.9 Ceil  -> 11", v == 11); }
        const uint8_t* f = tr.Find(DT::Float);
        if (f) { float v; std::memcpy(&v, f, 4); EXPECT("10.9 Float keeps 10.9", v == 10.9f); }
    }
    // Hex "0x10" → integer widths only (no float reinterpret).
    {
        Radar::NumericTargetSet ts;
        EXPECT("BuildNumericTargets(0x10) ok", Radar::BuildNumericTargets(DT::NumericNoByte, "0x10", ts));
        EXPECT("0x10 has Int32",    ts.Find(DT::Int32) != nullptr);
        EXPECT("0x10 has NO Float", ts.Find(DT::Float) == nullptr);
        const uint8_t* i = ts.Find(DT::Int32);
        if (i) { int32_t v; std::memcpy(&v, i, 4); EXPECT("0x10 Int32 == 16", v == 16); }
    }
    // A LEADING ZERO must mean DECIMAL for every width, not octal for the
    // integers and decimal for the floats: base-0 parsing reads "010" as octal 8
    // for Int32/Int64/... while std::stod reads it as 10.0 for Float/Double, so
    // one meta scan would give the same string two different numbers.
    {
        Radar::NumericTargetSet ts;
        EXPECT("BuildNumericTargets(010) ok", Radar::BuildNumericTargets(DT::NumericAll, "010", ts));
        const uint8_t* i32 = ts.Find(DT::Int32);
        EXPECT("010 Int32 present", i32 != nullptr);
        if (i32) { int32_t v; std::memcpy(&v, i32, 4); EXPECT("010 Int32 == 10 (decimal, not octal 8)", v == 10); }
        const uint8_t* u8 = ts.Find(DT::UInt8);
        if (u8) EXPECT("010 UInt8 == 10", *u8 == 10);
        const uint8_t* f = ts.Find(DT::Float);
        EXPECT("010 Float present", f != nullptr);
        if (f) { float v; std::memcpy(&v, f, 4); EXPECT("010 Float == 10.0", v == 10.0f); }
        // The integer and float interpretations AGREE — the whole point.
        if (i32 && f) {
            int32_t iv; std::memcpy(&iv, i32, 4);
            float   fv; std::memcpy(&fv, f, 4);
            EXPECT("010: integer and float widths agree", static_cast<float>(iv) == fv);
        }
    }
    // ...and a 0x prefix still parses as hex even with a sign in front.
    {
        Radar::NumericTargetSet ts;
        EXPECT("BuildNumericTargets(-0x10) ok", Radar::BuildNumericTargets(DT::NumericNoByte, "-0x10", ts));
        const uint8_t* i32 = ts.Find(DT::Int32);
        EXPECT("-0x10 Int32 present", i32 != nullptr);
        if (i32) { int32_t v; std::memcpy(&v, i32, 4); EXPECT("-0x10 Int32 == -16", v == -16); }
        EXPECT("-0x10 has NO Float (hex is integer-only)", ts.Find(DT::Float) == nullptr);
    }
    // Empty / whitespace / garbage → false, no entries.
    {
        Radar::NumericTargetSet ts;
        EXPECT("BuildNumericTargets('') false", !Radar::BuildNumericTargets(DT::NumericNoByte, "", ts));
        EXPECT("empty leaves no entries", ts.entries.empty());
        EXPECT("BuildNumericTargets('  ') false", !Radar::BuildNumericTargets(DT::NumericNoByte, "   ", ts));
        EXPECT("BuildNumericTargets('abc') false", !Radar::BuildNumericTargets(DT::NumericNoByte, "abc", ts));
    }
    // Non-meta data type yields no targets.
    {
        Radar::NumericTargetSet ts;
        EXPECT("BuildNumericTargets(Int32 meta) false", !Radar::BuildNumericTargets(DT::Int32, "100", ts));
    }
    // NumericAll: "100" fits all 10 widths (incl. Int8/UInt8).
    {
        Radar::NumericTargetSet ts;
        EXPECT("BuildNumericTargets(All,100) ok", Radar::BuildNumericTargets(DT::NumericAll, "100", ts));
        EXPECT("All 100 fits 10 widths", ts.entries.size() == 10);
        EXPECT("All 100 has Int8",  ts.Find(DT::Int8)  != nullptr);
        EXPECT("All 100 has UInt8", ts.Find(DT::UInt8) != nullptr);
        const uint8_t* i8 = ts.Find(DT::Int8);
        if (i8) { int8_t v; std::memcpy(&v, i8, 1); EXPECT("All 100 Int8 decodes", v == 100); }
    }
    // NumericAll: "300" overflows 8-bit widths — no Int8/UInt8 entries.
    {
        Radar::NumericTargetSet ts;
        EXPECT("BuildNumericTargets(All,300) ok", Radar::BuildNumericTargets(DT::NumericAll, "300", ts));
        EXPECT("All 300 has NO Int8",  ts.Find(DT::Int8)  == nullptr);
        EXPECT("All 300 has NO UInt8", ts.Find(DT::UInt8) == nullptr);
        EXPECT("All 300 has Int16",    ts.Find(DT::Int16) != nullptr);
        EXPECT("All 300 has UInt16",   ts.Find(DT::UInt16)!= nullptr);
    }
    // NumericAll: "-5" → Int8 yes (signed), UInt8 no (negative).
    {
        Radar::NumericTargetSet ts;
        EXPECT("BuildNumericTargets(All,-5) ok", Radar::BuildNumericTargets(DT::NumericAll, "-5", ts));
        EXPECT("All -5 has Int8",     ts.Find(DT::Int8)  != nullptr);
        EXPECT("All -5 has NO UInt8", ts.Find(DT::UInt8) == nullptr);
    }
    // NumericAll: "200" → UInt8 yes (<=255), Int8 no (>127).
    {
        Radar::NumericTargetSet ts;
        EXPECT("BuildNumericTargets(All,200) ok", Radar::BuildNumericTargets(DT::NumericAll, "200", ts));
        EXPECT("All 200 has UInt8",   ts.Find(DT::UInt8) != nullptr);
        EXPECT("All 200 has NO Int8", ts.Find(DT::Int8)  == nullptr);
    }
}

// ----- Radar: ComparePredicate per DataType -----------------------------
//
// Each test seeds two byte buffers as if they were the raw memory of a
// real UProperty, then exercises every ScanType predicate. Prev-value
// scan types reuse `target` as the candidate's stored prevValue, so the
// same buffer layout works for both flavours.

template <typename T>
static void WriteLE(uint8_t buf[8], T val) {
    std::memset(buf, 0, 8);
    std::memcpy(buf, &val, sizeof(T));
}

static void Test_ValueScan_Predicate_Int32() {
    using DT = Radar::DataType;
    using ST = Radar::ScanType;
    uint8_t cur[8], tgt[8], tgt2[8];
    WriteLE<int32_t>(cur, 100);
    WriteLE<int32_t>(tgt, 100);
    EXPECT("Int32 Exact (100==100)",      Radar::ComparePredicate(DT::Int32, ST::Exact,   cur, tgt));
    WriteLE<int32_t>(tgt, 50);
    EXPECT("Int32 Bigger (100>50)",       Radar::ComparePredicate(DT::Int32, ST::Bigger,  cur, tgt));
    EXPECT("Int32 Smaller false",        !Radar::ComparePredicate(DT::Int32, ST::Smaller, cur, tgt));
    WriteLE<int32_t>(tgt, 200);
    EXPECT("Int32 Smaller (100<200)",     Radar::ComparePredicate(DT::Int32, ST::Smaller, cur, tgt));
    WriteLE<int32_t>(tgt, 50);
    WriteLE<int32_t>(tgt2, 150);
    EXPECT("Int32 Between (100 in [50,150])", Radar::ComparePredicate(DT::Int32, ST::Between, cur, tgt, tgt2));
    WriteLE<int32_t>(tgt, 150);
    WriteLE<int32_t>(tgt2, 200);
    EXPECT("Int32 Between rejects (100 not in [150,200])",
           !Radar::ComparePredicate(DT::Int32, ST::Between, cur, tgt, tgt2));

    // Changed / Unchanged compare against prev (passed as `target`)
    WriteLE<int32_t>(tgt, 100);
    EXPECT("Int32 Unchanged (100==prev100)",  Radar::ComparePredicate(DT::Int32, ST::Unchanged, cur, tgt));
    EXPECT("Int32 Changed rejects same",     !Radar::ComparePredicate(DT::Int32, ST::Changed,   cur, tgt));
    WriteLE<int32_t>(tgt, 99);
    EXPECT("Int32 Changed (100!=prev99)",     Radar::ComparePredicate(DT::Int32, ST::Changed,   cur, tgt));
    EXPECT("Int32 Increased (100>prev99)",    Radar::ComparePredicate(DT::Int32, ST::Increased, cur, tgt));
    WriteLE<int32_t>(tgt, 101);
    EXPECT("Int32 Decreased (100<prev101)",   Radar::ComparePredicate(DT::Int32, ST::Decreased, cur, tgt));
}

static void Test_ValueScan_Predicate_Int8Negative() {
    // Sign extension: Int8 must compare as signed even
    // when the raw byte is 0xFF (which would be 255 as unsigned).
    using DT = Radar::DataType;
    using ST = Radar::ScanType;
    uint8_t cur[8] = {}, tgt[8] = {};
    int8_t minusOne = -1;
    int8_t zero = 0;
    std::memcpy(cur, &minusOne, 1);
    std::memcpy(tgt, &zero, 1);
    EXPECT("Int8 (-1 < 0) Smaller",   Radar::ComparePredicate(DT::Int8, ST::Smaller, cur, tgt));
    EXPECT("Int8 (-1 < 0) Bigger NO", !Radar::ComparePredicate(DT::Int8, ST::Bigger,  cur, tgt));
}

static void Test_ValueScan_Predicate_Float() {
    using DT = Radar::DataType;
    using ST = Radar::ScanType;
    uint8_t cur[8], tgt[8];
    WriteLE<float>(cur, 3.14f);
    WriteLE<float>(tgt, 3.14f);
    EXPECT("Float Exact (3.14==3.14)",  Radar::ComparePredicate(DT::Float, ST::Exact,  cur, tgt));
    WriteLE<float>(tgt, 1.0f);
    EXPECT("Float Bigger (3.14>1)",     Radar::ComparePredicate(DT::Float, ST::Bigger, cur, tgt));
    WriteLE<float>(cur, -2.5f);
    WriteLE<float>(tgt, -1.0f);
    EXPECT("Float Smaller (-2.5<-1)",   Radar::ComparePredicate(DT::Float, ST::Smaller, cur, tgt));
}

static void Test_ValueScan_Predicate_Double() {
    using DT = Radar::DataType;
    using ST = Radar::ScanType;
    uint8_t cur[8], tgt[8];
    WriteLE<double>(cur, 1.0 / 3.0);
    WriteLE<double>(tgt, 1.0 / 3.0);
    EXPECT("Double Exact (1/3==1/3, fractional literal)", Radar::ComparePredicate(DT::Double, ST::Exact, cur, tgt));
    // Increased (default Round) compares DISPLAYED values: cur 2.6 -> 3 > prev 0.
    WriteLE<double>(cur, 2.6);
    WriteLE<double>(tgt, 0.0);
    EXPECT("Double Increased (2.6 displays as 3 > prev 0)", Radar::ComparePredicate(DT::Double, ST::Increased, cur, tgt));
}

static void Test_ValueScan_Predicate_Bool() {
    using DT = Radar::DataType;
    using ST = Radar::ScanType;
    uint8_t cur[8] = { 1 }, tgt[8] = { 1 };
    EXPECT("Bool true==true Exact",       Radar::ComparePredicate(DT::Bool, ST::Exact, cur, tgt));
    tgt[0] = 0;
    EXPECT("Bool true!=false Changed",    Radar::ComparePredicate(DT::Bool, ST::Changed, cur, tgt));
    EXPECT("Bool true!=false Unchanged NO", !Radar::ComparePredicate(DT::Bool, ST::Unchanged, cur, tgt));
}

static void Test_ValueScan_Predicate_UInt64_RangeBoundary() {
    using DT = Radar::DataType;
    using ST = Radar::ScanType;
    uint8_t cur[8], tgt[8];
    // Values that would be NEGATIVE if mis-read as signed: ensures
    // unsigned path is taken for UInt64.
    WriteLE<uint64_t>(cur, 0xFFFFFFFFFFFFFFFFULL);
    WriteLE<uint64_t>(tgt, 0x8000000000000000ULL);
    EXPECT("UInt64 (~0 > 0x8000...) Bigger", Radar::ComparePredicate(DT::UInt64, ST::Bigger, cur, tgt));
    EXPECT("UInt64 (~0 < 0x8000...) Smaller NO",
           !Radar::ComparePredicate(DT::UInt64, ST::Smaller, cur, tgt));
}

// ----- Radar: SessionManager lifecycle ----------------------------------

// ----- Radar: Float/Double rounding mode (displayed-integer scan) -------
//
// An explicit RoundMode (Round/Trunc/Ceil), not an implicit half-away round with
// a ± tolerance band: every Float/Double operand is
// reduced to the integer the game DISPLAYS before comparing. GAS use case: a
// stored 513.36 shows as 513 (Round/Trunc) — scanning "513" Exact finds it; a
// stored 99.6 shows as 100 (Round/Ceil). A FRACTIONAL target keeps exact-literal
// compare (precise intent). Prev-value predicates compare reduced cur vs reduced
// prev. Integer types are reduce-invariant (the mode is a no-op there).

static void Test_ValueScan_FloatRoundMode_Exact() {
    using DT = Radar::DataType;
    using ST = Radar::ScanType;
    using RM = Radar::RoundMode;
    uint8_t cur[8], tgt[8];

    // --- Round (default, half-away-from-zero). target=338 (whole) ---
    WriteLE<float>(tgt, 338.0f);
    WriteLE<float>(cur, 337.5f);   // round -> 338
    EXPECT("Float Exact Round matches 337.5 vs 338 (rounds to 338)",
           Radar::ComparePredicate(DT::Float, ST::Exact, cur, tgt, nullptr, RM::Round));
    WriteLE<float>(cur, 338.49f);  // round -> 338
    EXPECT("Float Exact Round matches 338.49 vs 338",
           Radar::ComparePredicate(DT::Float, ST::Exact, cur, tgt, nullptr, RM::Round));
    WriteLE<float>(cur, 337.4f);   // round -> 337
    EXPECT("Float Exact Round rejects 337.4 vs 338 (rounds to 337)",
           !Radar::ComparePredicate(DT::Float, ST::Exact, cur, tgt, nullptr, RM::Round));

    // --- Trunc (toward zero): only the integer part counts ---
    WriteLE<float>(cur, 338.9f);   // trunc -> 338
    EXPECT("Float Exact Trunc matches 338.9 vs 338 (truncates to 338)",
           Radar::ComparePredicate(DT::Float, ST::Exact, cur, tgt, nullptr, RM::Trunc));
    WriteLE<float>(cur, 339.0f);   // trunc -> 339
    EXPECT("Float Exact Trunc rejects 339.0 vs 338",
           !Radar::ComparePredicate(DT::Float, ST::Exact, cur, tgt, nullptr, RM::Trunc));
    WriteLE<float>(cur, 337.5f);   // trunc -> 337 (NOT 338, unlike Round)
    EXPECT("Float Exact Trunc rejects 337.5 vs 338 (truncates to 337)",
           !Radar::ComparePredicate(DT::Float, ST::Exact, cur, tgt, nullptr, RM::Trunc));

    // --- Ceil (toward +inf): the displayed 99.6 -> 100 case ---
    WriteLE<float>(cur, 337.1f);   // ceil -> 338
    EXPECT("Float Exact Ceil matches 337.1 vs 338 (ceils to 338)",
           Radar::ComparePredicate(DT::Float, ST::Exact, cur, tgt, nullptr, RM::Ceil));
    WriteLE<float>(cur, 338.0f);   // ceil -> 338
    EXPECT("Float Exact Ceil matches 338.0 vs 338",
           Radar::ComparePredicate(DT::Float, ST::Exact, cur, tgt, nullptr, RM::Ceil));
    WriteLE<float>(cur, 338.5f);   // ceil -> 339
    EXPECT("Float Exact Ceil rejects 338.5 vs 338 (ceils to 339)",
           !Radar::ComparePredicate(DT::Float, ST::Exact, cur, tgt, nullptr, RM::Ceil));

    // --- A NON-whole target keeps exact-literal equality (no reduce) in ANY mode ---
    WriteLE<float>(tgt, 338.25f);
    WriteLE<float>(cur, 338.0f);
    EXPECT("Float Exact rejects 338.0 vs 338.25 (non-whole target, no reduce)",
           !Radar::ComparePredicate(DT::Float, ST::Exact, cur, tgt, nullptr, RM::Round));
    WriteLE<float>(cur, 338.25f);
    EXPECT("Float Exact matches 338.25 vs 338.25 (exact literal, any mode)",
           Radar::ComparePredicate(DT::Float, ST::Exact, cur, tgt, nullptr, RM::Ceil));

    // --- DOUBLE shares the same path (IsFloatType covers Float + Double) ---
    WriteLE<double>(tgt, 513.0);
    WriteLE<double>(cur, 513.3599853516);   // round/trunc -> 513, ceil -> 514
    EXPECT("Double Exact Round matches 513.36 vs 513",
           Radar::ComparePredicate(DT::Double, ST::Exact, cur, tgt, nullptr, RM::Round));
    EXPECT("Double Exact Trunc matches 513.36 vs 513",
           Radar::ComparePredicate(DT::Double, ST::Exact, cur, tgt, nullptr, RM::Trunc));
    EXPECT("Double Exact Ceil rejects 513.36 vs 513 (ceils to 514)",
           !Radar::ComparePredicate(DT::Double, ST::Exact, cur, tgt, nullptr, RM::Ceil));
    WriteLE<double>(tgt, 514.0);
    EXPECT("Double Exact Ceil matches 513.36 vs 514",
           Radar::ComparePredicate(DT::Double, ST::Exact, cur, tgt, nullptr, RM::Ceil));
}

static void Test_ValueScan_FloatRoundMode_Ordered() {
    using DT = Radar::DataType;
    using ST = Radar::ScanType;
    using RM = Radar::RoundMode;
    uint8_t cur[8], tgt[8];

    // Bigger: reduce(cur) > whole target.
    WriteLE<float>(tgt, 338.0f);
    WriteLE<float>(cur, 339.0f);
    EXPECT("Float Bigger Round (round 339 > 338)",
           Radar::ComparePredicate(DT::Float, ST::Bigger, cur, tgt, nullptr, RM::Round));
    WriteLE<float>(cur, 338.4f);   // round -> 338, not > 338
    EXPECT("Float Bigger Round rejects 338.4 (rounds to 338)",
           !Radar::ComparePredicate(DT::Float, ST::Bigger, cur, tgt, nullptr, RM::Round));
    WriteLE<float>(cur, 338.6f);   // round -> 339 > 338
    EXPECT("Float Bigger Round 338.6 (rounds to 339)",
           Radar::ComparePredicate(DT::Float, ST::Bigger, cur, tgt, nullptr, RM::Round));

    // Smaller: reduce(cur) < whole target.
    WriteLE<float>(cur, 337.4f);   // round -> 337 < 338
    EXPECT("Float Smaller Round (round 337 < 338)",
           Radar::ComparePredicate(DT::Float, ST::Smaller, cur, tgt, nullptr, RM::Round));

    // Fractional target: literal compare (no reduce) in any mode.
    WriteLE<float>(tgt, 338.25f);
    WriteLE<float>(cur, 338.3f);
    EXPECT("Float Bigger fractional target literal (338.3 > 338.25)",
           Radar::ComparePredicate(DT::Float, ST::Bigger, cur, tgt, nullptr, RM::Round));
}

static void Test_ValueScan_FloatRoundMode_PrevValue() {
    using DT = Radar::DataType;
    using ST = Radar::ScanType;
    using RM = Radar::RoundMode;
    uint8_t cur[8], prev[8];

    // Unchanged/Changed compare the DISPLAYED (reduced) values, not raw bytes.
    WriteLE<float>(prev, 100.0f);
    WriteLE<float>(cur,  100.3f);   // round -> 100 == round(100.0)=100
    EXPECT("Float Unchanged Round (100.3 displays as 100 == 100)",
           Radar::ComparePredicate(DT::Float, ST::Unchanged, cur, prev, nullptr, RM::Round));
    EXPECT("Float Changed Round rejects 100.3 (same display)",
           !Radar::ComparePredicate(DT::Float, ST::Changed, cur, prev, nullptr, RM::Round));
    WriteLE<float>(cur, 100.6f);    // round -> 101 != 100
    EXPECT("Float Changed Round (100.6 displays as 101 != 100)",
           Radar::ComparePredicate(DT::Float, ST::Changed, cur, prev, nullptr, RM::Round));

    // Increased: reduce(cur) > reduce(prev).
    WriteLE<float>(prev, 50.0f);
    WriteLE<float>(cur,  50.6f);    // round -> 51 > 50
    EXPECT("Float Increased Round (51 > 50)",
           Radar::ComparePredicate(DT::Float, ST::Increased, cur, prev, nullptr, RM::Round));
    WriteLE<float>(cur, 50.4f);     // round -> 50, not > 50
    EXPECT("Float Increased Round rejects 50.4 (rounds to 50)",
           !Radar::ComparePredicate(DT::Float, ST::Increased, cur, prev, nullptr, RM::Round));

    // Trunc lens: 100.9 and 100.2 both display as 100 -> Unchanged.
    WriteLE<float>(prev, 100.9f);
    WriteLE<float>(cur,  100.2f);
    EXPECT("Float Unchanged Trunc (100.9 & 100.2 both truncate to 100)",
           Radar::ComparePredicate(DT::Float, ST::Unchanged, cur, prev, nullptr, RM::Trunc));
}

static void Test_ValueScan_FloatRoundMode_Between() {
    using DT = Radar::DataType;
    using ST = Radar::ScanType;
    using RM = Radar::RoundMode;
    uint8_t cur[8], lo[8], hi[8];

    // Whole bounds [10,20]: reduce(cur) within [10,20].
    WriteLE<float>(lo, 10.0f);
    WriteLE<float>(hi, 20.0f);
    WriteLE<float>(cur, 9.8f);    // round -> 10, in range
    EXPECT("Float Between Round includes 9.8 (rounds to 10)",
           Radar::ComparePredicate(DT::Float, ST::Between, cur, lo, hi, RM::Round));
    WriteLE<float>(cur, 20.3f);   // round -> 20, in range
    EXPECT("Float Between Round includes 20.3 (rounds to 20)",
           Radar::ComparePredicate(DT::Float, ST::Between, cur, lo, hi, RM::Round));
    WriteLE<float>(cur, 20.6f);   // round -> 21, out
    EXPECT("Float Between Round rejects 20.6 (rounds to 21)",
           !Radar::ComparePredicate(DT::Float, ST::Between, cur, lo, hi, RM::Round));
    WriteLE<float>(cur, 9.4f);    // round -> 9, out
    EXPECT("Float Between Round rejects 9.4 (rounds to 9)",
           !Radar::ComparePredicate(DT::Float, ST::Between, cur, lo, hi, RM::Round));

    // Fractional bounds [10.5, 20.5]: literal range (no reduce).
    WriteLE<float>(lo, 10.5f);
    WriteLE<float>(hi, 20.5f);
    WriteLE<float>(cur, 10.5f);
    EXPECT("Float Between fractional includes 10.5 (literal)",
           Radar::ComparePredicate(DT::Float, ST::Between, cur, lo, hi, RM::Round));
    WriteLE<float>(cur, 9.8f);
    EXPECT("Float Between fractional rejects 9.8 (literal, < 10.5)",
           !Radar::ComparePredicate(DT::Float, ST::Between, cur, lo, hi, RM::Round));

    // Reversed bounds normalize (parity with C# Min/Max): Between 20..10 matches 15.
    WriteLE<float>(lo, 20.0f);   // lo > hi on purpose
    WriteLE<float>(hi, 10.0f);
    WriteLE<float>(cur, 15.0f);
    EXPECT("Float Between reversed (20..10) still includes 15",
           Radar::ComparePredicate(DT::Float, ST::Between, cur, lo, hi, RM::Round));
    // Same for an integer field (ApplyOrdered path).
    uint8_t ilo[8], ihi[8], icur[8];
    WriteLE<int32_t>(ilo, 100);
    WriteLE<int32_t>(ihi, 50);
    WriteLE<int32_t>(icur, 75);
    EXPECT("Int32 Between reversed (100..50) still includes 75",
           Radar::ComparePredicate(DT::Int32, ST::Between, icur, ilo, ihi, RM::Round));
}

static void Test_ValueScan_RoundMode_IntegerNoOp() {
    using DT = Radar::DataType;
    using ST = Radar::ScanType;
    using RM = Radar::RoundMode;
    uint8_t cur[8], tgt[8];
    // The rounding mode is a no-op for integer ComparePredicate — an integer
    // reduces to itself, so Int32 Exact stays strict regardless of the mode.
    // (Fractional-target coercion happens upstream in BuildNumericTargets /
    // ParseValueBytes, not here.)
    WriteLE<int32_t>(cur, 99);
    WriteLE<int32_t>(tgt, 100);
    EXPECT("Int32 Exact Ceil rejects 99 vs 100 (mode no-op)",
           !Radar::ComparePredicate(DT::Int32, ST::Exact, cur, tgt, nullptr, RM::Ceil));
    WriteLE<int32_t>(cur, 100);
    EXPECT("Int32 Exact Ceil accepts 100 vs 100",
           Radar::ComparePredicate(DT::Int32, ST::Exact, cur, tgt, nullptr, RM::Ceil));

    // Same for UInt64
    WriteLE<uint64_t>(cur, 999);
    WriteLE<uint64_t>(tgt, 1000);
    EXPECT("UInt64 Exact Trunc still rejects 999 vs 1000",
           !Radar::ComparePredicate(DT::UInt64, ST::Exact, cur, tgt, nullptr, RM::Trunc));
}

// ----- Radar: CompareStringPredicate -------------------------------------

static void Test_ValueScan_StringPredicate_Exact() {
    using ST = Radar::ScanType;
    EXPECT("Exact case-insensitive match",
           Radar::CompareStringPredicate(ST::Exact, "PlayerName", "playername", false));
    EXPECT("Exact case-sensitive rejects",
           !Radar::CompareStringPredicate(ST::Exact, "PlayerName", "playername", true));
    EXPECT("Exact case-sensitive accepts",
           Radar::CompareStringPredicate(ST::Exact, "PlayerName", "PlayerName", true));
    EXPECT("Exact rejects different length",
           !Radar::CompareStringPredicate(ST::Exact, "PlayerName", "Player", false));
    EXPECT("Exact accepts empty == empty",
           Radar::CompareStringPredicate(ST::Exact, "", "", false));
}

static void Test_ValueScan_StringPredicate_Substring() {
    using ST = Radar::ScanType;
    EXPECT("Contains case-insensitive: 'Health' in 'PlayerHealth'",
           Radar::CompareStringPredicate(ST::Contains, "PlayerHealth", "Health", false));
    EXPECT("Contains case-insensitive lowercase: 'health' in 'PlayerHealth'",
           Radar::CompareStringPredicate(ST::Contains, "PlayerHealth", "health", false));
    EXPECT("Contains case-sensitive rejects case mismatch",
           !Radar::CompareStringPredicate(ST::Contains, "PlayerHealth", "health", true));
    EXPECT("Contains rejects missing substring",
           !Radar::CompareStringPredicate(ST::Contains, "PlayerHealth", "Mana", false));
    EXPECT("Contains empty needle always true",
           Radar::CompareStringPredicate(ST::Contains, "PlayerHealth", "", false));
    EXPECT("Contains rejects longer-than-haystack",
           !Radar::CompareStringPredicate(ST::Contains, "Hi", "Player", false));

    EXPECT("StartsWith: 'Player' starts 'PlayerHealth'",
           Radar::CompareStringPredicate(ST::StartsWith, "PlayerHealth", "Player", false));
    EXPECT("StartsWith rejects suffix",
           !Radar::CompareStringPredicate(ST::StartsWith, "PlayerHealth", "Health", false));
    EXPECT("StartsWith case-insensitive 'player'",
           Radar::CompareStringPredicate(ST::StartsWith, "PlayerHealth", "player", false));

    EXPECT("EndsWith: 'Health' ends 'PlayerHealth'",
           Radar::CompareStringPredicate(ST::EndsWith, "PlayerHealth", "Health", false));
    EXPECT("EndsWith rejects prefix",
           !Radar::CompareStringPredicate(ST::EndsWith, "PlayerHealth", "Player", false));
    EXPECT("EndsWith case-sensitive rejects",
           !Radar::CompareStringPredicate(ST::EndsWith, "PlayerHealth", "HEALTH", true));
}

static void Test_ValueScan_StringPredicate_PrevValue() {
    using ST = Radar::ScanType;
    EXPECT("Changed: different strings",
           Radar::CompareStringPredicate(ST::Changed, "NewName", "OldName", false));
    EXPECT("Changed rejects identical",
           !Radar::CompareStringPredicate(ST::Changed, "Same", "Same", false));
    EXPECT("Unchanged: identical strings",
           Radar::CompareStringPredicate(ST::Unchanged, "Same", "Same", false));
    EXPECT("Unchanged: case-insensitive identical",
           Radar::CompareStringPredicate(ST::Unchanged, "SAME", "same", false));
    EXPECT("Unchanged case-sensitive rejects case-diff",
           !Radar::CompareStringPredicate(ST::Unchanged, "SAME", "same", true));
}

static void Test_ValueScan_StringPredicate_RejectsNumericOrdering() {
    using ST = Radar::ScanType;
    // Numeric predicates have no meaning for strings — return false
    // unconditionally so the pipe handler's IsScanTypeValidFor guard
    // is belt-and-braces.
    EXPECT("Bigger rejects",
           !Radar::CompareStringPredicate(ST::Bigger, "B", "A", false));
    EXPECT("Smaller rejects",
           !Radar::CompareStringPredicate(ST::Smaller, "A", "B", false));
    EXPECT("Between rejects",
           !Radar::CompareStringPredicate(ST::Between, "M", "A", false));
    EXPECT("Increased rejects",
           !Radar::CompareStringPredicate(ST::Increased, "B", "A", false));
    EXPECT("Decreased rejects",
           !Radar::CompareStringPredicate(ST::Decreased, "A", "B", false));
}

// ----- Radar: CompareVectorPredicate -------------------------------------

// CompareVectorPredicate takes DECODED triples (see Radar.h) — the raw
// bytes do not share a width between the field and the target once LWC is
// in play, so the decode happens at the call site.
static void WriteVector(double v[3], double x, double y, double z) {
    v[0] = x; v[1] = y; v[2] = z;
}

// Raw source bytes as a game would hold them, at each of the two real widths.
static void WriteVectorBytesFloat(uint8_t buf[12], float x, float y, float z) {
    std::memcpy(buf + 0, &x, 4);
    std::memcpy(buf + 4, &y, 4);
    std::memcpy(buf + 8, &z, 4);
}
static void WriteVectorBytesDouble(uint8_t buf[24], double x, double y, double z) {
    std::memcpy(buf +  0, &x, 8);
    std::memcpy(buf +  8, &y, 8);
    std::memcpy(buf + 16, &z, 8);
}

static void Test_ValueScan_VectorPredicate_Exact() {
    using ST = Radar::ScanType;
    using RM = Radar::RoundMode;
    double cur[3], tgt[3];
    WriteVector(cur, 100.0, 200.0, 300.0);
    WriteVector(tgt, 100.0, 200.0, 300.0);
    EXPECT("Vec Exact all match", Radar::CompareVectorPredicate(ST::Exact, cur, tgt));
    // Per-axis displayed-integer reduce: X=100.6 rounds to 101, so a whole target
    // axis of 100 no longer matches that axis.
    WriteVector(cur, 100.6, 200.0, 300.0);
    EXPECT("Vec Exact rejects axis that rounds away (100.6 -> 101 vs 100)",
           !Radar::CompareVectorPredicate(ST::Exact, cur, tgt, nullptr, RM::Round));
    // X=100.4 rounds back to 100 -> all axes match the displayed integer.
    WriteVector(cur, 100.4, 200.0, 300.0);
    EXPECT("Vec Exact Round accepts axis that rounds back (100.4 -> 100)",
           Radar::CompareVectorPredicate(ST::Exact, cur, tgt, nullptr, RM::Round));
}

static void Test_ValueScan_VectorPredicate_Ordering() {
    using ST = Radar::ScanType;
    double cur[3], tgt[3];
    WriteVector(cur, 10.0, 20.0, 30.0);
    WriteVector(tgt, 5.0,  10.0, 15.0);
    EXPECT("Vec Bigger: all axes above", Radar::CompareVectorPredicate(ST::Bigger, cur, tgt));
    EXPECT("Vec Smaller (10,20,30) NOT < (5,10,15)",
           !Radar::CompareVectorPredicate(ST::Smaller, cur, tgt));

    // One axis equal kills Bigger
    WriteVector(cur, 10.0, 10.0, 30.0);
    EXPECT("Vec Bigger fails when one axis equals",
           !Radar::CompareVectorPredicate(ST::Bigger, cur, tgt));
}

static void Test_ValueScan_VectorPredicate_Between() {
    using ST = Radar::ScanType;
    double cur[3], lo[3], hi[3];
    WriteVector(lo, 0.0,   0.0,   0.0);
    WriteVector(hi, 100.0, 100.0, 100.0);
    WriteVector(cur, 50.0, 50.0, 50.0);
    EXPECT("Vec Between: (50,50,50) in [(0,0,0),(100,100,100)]",
           Radar::CompareVectorPredicate(ST::Between, cur, lo, hi));
    WriteVector(cur, 50.0, 150.0, 50.0);
    EXPECT("Vec Between rejects Y outside",
           !Radar::CompareVectorPredicate(ST::Between, cur, lo, hi));
}

static void Test_ValueScan_VectorPredicate_PrevValue() {
    using ST = Radar::ScanType;
    double cur[3], prev[3];
    WriteVector(prev, 100.0, 100.0, 100.0);

    // Movement on any single axis = Changed
    WriteVector(cur, 100.0, 100.0, 105.0);
    EXPECT("Vec Changed: one axis moved",
           Radar::CompareVectorPredicate(ST::Changed, cur, prev));
    EXPECT("Vec Unchanged rejects when axis differs",
           !Radar::CompareVectorPredicate(ST::Unchanged, cur, prev));

    // No movement
    WriteVector(cur, 100.0, 100.0, 100.0);
    EXPECT("Vec Unchanged accepts identical",
           Radar::CompareVectorPredicate(ST::Unchanged, cur, prev));
    EXPECT("Vec Changed rejects identical",
           !Radar::CompareVectorPredicate(ST::Changed, cur, prev));

    // Increased: ANY axis moved up beyond tolerance
    WriteVector(cur, 100.0, 100.0, 110.0);
    EXPECT("Vec Increased: Z went up",
           Radar::CompareVectorPredicate(ST::Increased, cur, prev));
    // All went down — Increased rejects
    WriteVector(cur, 90.0, 90.0, 90.0);
    EXPECT("Vec Increased rejects when all axes down",
           !Radar::CompareVectorPredicate(ST::Increased, cur, prev));
    EXPECT("Vec Decreased: all axes down",
           Radar::CompareVectorPredicate(ST::Decreased, cur, prev));
}

static void Test_ValueScan_VectorPredicate_RejectsSubstring() {
    using ST = Radar::ScanType;
    double cur[3], tgt[3];
    WriteVector(cur, 0,0,0); WriteVector(tgt, 0,0,0);
    EXPECT("Vec Contains rejects",
           !Radar::CompareVectorPredicate(ST::Contains, cur, tgt));
    EXPECT("Vec StartsWith rejects",
           !Radar::CompareVectorPredicate(ST::StartsWith, cur, tgt));
    EXPECT("Vec EndsWith rejects",
           !Radar::CompareVectorPredicate(ST::EndsWith, cur, tgt));
}

// ----- Radar: LWC vector width ---------------------------------------------

static void Test_ValueScan_VectorWidth_Accepted() {
    EXPECT("width 12 (3xfloat, UE4 / FVector3f) supported",
           Radar::IsSupportedVectorWidth(Radar::VECTOR_WIDTH_FLOAT));
    EXPECT("width 24 (3xdouble, UE5 LWC FVector) supported",
           Radar::IsSupportedVectorWidth(Radar::VECTOR_WIDTH_DOUBLE));
    // A struct that passes the NAME gate but is not an X/Y/Z triple must be
    // refused, not read at a guessed width: FVector2D is 8 (float) or 16
    // (double), FVector4 is 16 or 32.
    EXPECT("width 8 (FVector2D float) refused",  !Radar::IsSupportedVectorWidth(8));
    EXPECT("width 16 (FVector2D LWC / FVector4 float) refused",
           !Radar::IsSupportedVectorWidth(16));
    EXPECT("width 32 (FVector4 LWC) refused",    !Radar::IsSupportedVectorWidth(32));
    EXPECT("width 0 (unresolved) refused",       !Radar::IsSupportedVectorWidth(0));
    EXPECT("negative width refused",             !Radar::IsSupportedVectorWidth(-12));
}

static void Test_ValueScan_DecodeVectorBytes() {
    uint8_t f12[12] = {};
    WriteVectorBytesFloat(f12, 1.5f, -2.5f, 3.25f);
    double out[3] = { 9, 9, 9 };
    EXPECT("decode 12B succeeds", Radar::DecodeVectorBytes(f12, 12, out));
    EXPECT("decode 12B X", out[0] == 1.5);
    EXPECT("decode 12B Y", out[1] == -2.5);
    EXPECT("decode 12B Z", out[2] == 3.25);

    uint8_t d24[24] = {};
    WriteVectorBytesDouble(d24, 1.5, -2.5, 3.25);
    double out2[3] = { 9, 9, 9 };
    EXPECT("decode 24B succeeds", Radar::DecodeVectorBytes(d24, 24, out2));
    EXPECT("decode 24B X", out2[0] == 1.5);
    EXPECT("decode 24B Y", out2[1] == -2.5);
    EXPECT("decode 24B Z", out2[2] == 3.25);

    // Unsupported widths refuse AND leave the caller's buffer untouched, so a
    // caller that ignores the bool cannot silently compare stale values.
    double untouched[3] = { 7, 7, 7 };
    EXPECT("decode width 16 refuses", !Radar::DecodeVectorBytes(d24, 16, untouched));
    EXPECT("decode width 16 leaves out untouched",
           untouched[0] == 7 && untouched[1] == 7 && untouched[2] == 7);
    EXPECT("decode width 0 refuses", !Radar::DecodeVectorBytes(d24, 0, untouched));
    EXPECT("decode null src refuses", !Radar::DecodeVectorBytes(nullptr, 24, untouched));
}

static void Test_ValueScan_StoreVectorCanonical() {
    double v[3] = { 10.25, -20.5, 30.75 };
    uint8_t canon[Radar::VECTOR_CANON_BYTES] = {};
    Radar::StoreVectorCanonical(v, canon);
    EXPECT("canonical form is 24 bytes", Radar::VECTOR_CANON_BYTES == 24);
    double back[3] = {};
    EXPECT("canonical round-trips through the 24B decoder",
           Radar::DecodeVectorBytes(canon, Radar::VECTOR_CANON_BYTES, back));
    EXPECT("canonical round-trip X", back[0] == 10.25);
    EXPECT("canonical round-trip Y", back[1] == -20.5);
    EXPECT("canonical round-trip Z", back[2] == 30.75);
    // The candidate snapshot buffer has to hold one.
    EXPECT("Candidate::prevValue fits a canonical vector",
           sizeof(Radar::Candidate::prevValue) >= Radar::VECTOR_CANON_BYTES);
}

// THE negative control for the LWC width. A UE5 LWC field holds three DOUBLES;
// a scan that read a flat 12 bytes and reinterpreted them as three floats would
// get the low half of X plus the low half of Y — a bit pattern that can never
// equal the value the user typed. Reverting DecodeVectorBytes to a fixed 12-byte
// float read turns the second half of this test red.
static void Test_ValueScan_LwcVectorIsNotReadAsFloats() {
    using ST = Radar::ScanType;
    // A plausible world position in a UE5 (LWC, double) game.
    const double X = 1024.5, Y = -2048.25, Z = 512.125;
    uint8_t lwcField[24] = {};
    WriteVectorBytesDouble(lwcField, X, Y, Z);

    double target[3];
    WriteVector(target, X, Y, Z);

    // Read at the field's REAL reflected width -> exact match.
    double cur[3] = {};
    EXPECT("LWC field decodes at its reflected width 24",
           Radar::DecodeVectorBytes(lwcField, Radar::VECTOR_WIDTH_DOUBLE, cur));
    EXPECT("LWC field Exact-matches the typed target",
           Radar::CompareVectorPredicate(ST::Exact, cur, target));

    // The fixed-12 read: same bytes, read as 3 floats. Whatever that
    // produces, it is not the value the user typed.
    double asFloats[3] = {};
    EXPECT("same bytes also decode at width 12 (the old, wrong path)",
           Radar::DecodeVectorBytes(lwcField, Radar::VECTOR_WIDTH_FLOAT, asFloats));
    EXPECT("reading an LWC field as 3 floats does NOT match the target",
           !Radar::CompareVectorPredicate(ST::Exact, asFloats, target));

    // And the converse still holds: a genuine 12-byte float field must match.
    uint8_t floatField[12] = {};
    WriteVectorBytesFloat(floatField, 1024.5f, -2048.25f, 512.125f);
    double curF[3] = {};
    EXPECT("float field decodes at its reflected width 12",
           Radar::DecodeVectorBytes(floatField, Radar::VECTOR_WIDTH_FLOAT, curF));
    EXPECT("float field Exact-matches the same typed target",
           Radar::CompareVectorPredicate(ST::Exact, curF, target));
}

// ----- VectorStructNames ---------------------------------------------------

static void Test_ValueScan_VectorStructNames() {
    using DT = Radar::DataType;
    const auto& vec = Radar::VectorStructNames(DT::FVector);
    EXPECT("FVector accepts 'Vector'",
           std::find(vec.begin(), vec.end(), std::string("Vector")) != vec.end());
    EXPECT("FVector accepts 'Vector3f'",
           std::find(vec.begin(), vec.end(), std::string("Vector3f")) != vec.end());
    const auto& rot = Radar::VectorStructNames(DT::FRotator);
    EXPECT("FRotator accepts 'Rotator'",
           std::find(rot.begin(), rot.end(), std::string("Rotator")) != rot.end());
    // [VND14-A1] (2026-12-22) Engine structs that are an X/Y/Z or Pitch/Yaw/Roll triple under a name of their own.
    // Each is a separate UScriptStruct, so a name missing here is a field the scan skips without a word.
    for (const char* name : { "Vector_NetQuantize", "Vector_NetQuantize10", "Vector_NetQuantize100",
                              "Vector_NetQuantizeNormal", "Vector3d", "NiagaraPosition", "DoubleVector" }) {
        EXPECT((std::string("FVector accepts '") + name + "'").c_str(),
               std::find(vec.begin(), vec.end(), std::string(name)) != vec.end());
        EXPECT((std::string("FRotator refuses '") + name + "'").c_str(),
               std::find(rot.begin(), rot.end(), std::string(name)) == rot.end());
    }
    for (const char* name : { "Rotator3f", "Rotator3d" }) {
        EXPECT((std::string("FRotator accepts '") + name + "'").c_str(),
               std::find(rot.begin(), rot.end(), std::string(name)) != rot.end());
        EXPECT((std::string("FVector refuses '") + name + "'").c_str(),
               std::find(vec.begin(), vec.end(), std::string(name)) == vec.end());
    }
    // Similar name, not a float / double triple: two or four components, or integers.
    for (const char* name : { "Vector2D", "Vector2f", "Vector4", "Vector4f", "Vector4d", "IntVector" })
        EXPECT((std::string("FVector refuses '") + name + "'").c_str(),
               std::find(vec.begin(), vec.end(), std::string(name)) == vec.end());
    // FTransform is intentionally empty until per-version Translation
    // offset detection ships.
    const auto& xfm = Radar::VectorStructNames(DT::FTransform);
    EXPECT("FTransform empty (deferred)", xfm.empty());
    // Non-vector dt returns empty.
    const auto& none = Radar::VectorStructNames(DT::Int32);
    EXPECT("Int32 has no vector struct names", none.empty());
}

static void Test_ValueScan_SessionLifecycle() {
    using namespace Radar;
    auto& mgr = SessionManager::Instance();

    // Seed two candidates.
    std::vector<Candidate> seed;
    seed.resize(2);
    seed[0].addr = 0x1000;
    WriteLE<int32_t>(seed[0].prevValue, 100);
    seed[1].addr = 0x2000;
    WriteLE<int32_t>(seed[1].prevValue, 200);

    // Shared metadata pools the candidates index into. Both
    // candidates reference one descriptor + one instance to exercise the
    // dedup path.
    std::vector<FieldDescriptor> descriptors(1);
    descriptors[0].className     = "AActor";
    descriptors[0].fieldName     = "Health";
    descriptors[0].fieldType     = "IntProperty";
    std::vector<InstanceRecord> instances(1);
    instances[0].instanceAddr = 0x4000;
    instances[0].instanceName = "Actor_0";

    const uint64_t owner = 0xA0;   // this test's connection
    uint64_t sid = mgr.Begin(owner, DataType::Int32, std::move(seed),
                             std::move(descriptors), std::move(instances));
    EXPECT("Begin returns non-zero session id", sid != 0);

    bool viewed = mgr.ViewWith(owner, sid, [&](const Session& sess) {
        EXPECT("ViewWith sees correct dataType", sess.dt == DataType::Int32);
        EXPECT("ViewWith sees 2 candidates",     sess.candidates.size() == 2);
        EXPECT("ViewWith preserves descriptor pool", sess.descriptors.size() == 1);
        EXPECT("ViewWith preserves instance pool",   sess.instances.size() == 1);
        EXPECT("Descriptor field name interned",
               sess.descriptors[0].fieldName == "Health");
    });
    EXPECT("ViewWith returns true for live session", viewed);

    // RefineWith may mutate the candidates vector.
    bool refined = mgr.RefineWith(owner, sid, [](Session& sess) {
        sess.candidates.pop_back();  // drop one
    });
    EXPECT("RefineWith returns true for live session", refined);

    size_t remaining = 0;
    mgr.ViewWith(owner, sid, [&](const Session& sess) {
        remaining = sess.candidates.size();
    });
    EXPECT("Refine pruned candidate count", remaining == 1);

    EXPECT("End returns true on first call",  mgr.End(owner, sid));
    EXPECT("End returns false on second call",!mgr.End(owner, sid));

    // Lookups on a missing session id return false WITHOUT invoking
    // the callback -- caller maps to wire error "session_not_found".
    bool callbackRan = false;
    bool missingOk = mgr.RefineWith(owner, sid, [&](Session&) {
        callbackRan = true;
    });
    EXPECT("RefineWith on missing returns false", !missingOk);
    EXPECT("RefineWith on missing does NOT invoke callback", !callbackRan);
}

// FieldDisplayName reconstructs the candidate display name from the
// interned descriptor + the candidate's element index: the base name for a
// direct field (-1), and "base[idx]" for a TArray/container element.
static void Test_ValueScan_FieldDisplayName() {
    using namespace Radar;
    FieldDescriptor desc;
    desc.fieldName = "Items";

    EXPECT("Direct field uses base name (-1)",
           FieldDisplayName(desc, -1) == "Items");
    EXPECT("Element 0 renders [0]",
           FieldDisplayName(desc, 0) == "Items[0]");
    EXPECT("Element 42 renders [42]",
           FieldDisplayName(desc, 42) == "Items[42]");

    FieldDescriptor nested;
    nested.fieldName = "MaximumHealth.CurrentValue";
    EXPECT("Dotted nested base name preserved (-1)",
           FieldDisplayName(nested, -1) == "MaximumHealth.CurrentValue");

    // TMap key/value scan fields carry a "Map.Key" / "Map.Value" base
    // name (the per-pair half), so element rendering reads "Map.Key[idx]".
    FieldDescriptor mapKey;
    mapKey.fieldName = "Inventory.Key";
    EXPECT("Map key element renders Map.Key[idx]",
           FieldDisplayName(mapKey, 2) == "Inventory.Key[2]");
    FieldDescriptor mapVal;
    mapVal.fieldName = "Inventory.Value";
    EXPECT("Map value element renders Map.Value[idx]",
           FieldDisplayName(mapVal, 5) == "Inventory.Value[5]");

    // Struct-array-inner descriptors carry a "[]" placeholder so
    // the element index lands after the ARRAY name, not at the very end:
    // "SaveSlotList[].GP" -> "SaveSlotList[3].GP".
    FieldDescriptor structArr;
    structArr.fieldName = "SaveSlotList[].GP";
    EXPECT("Struct-array-inner inserts index at placeholder",
           FieldDisplayName(structArr, 3) == "SaveSlotList[3].GP");
    EXPECT("Struct-array-inner drops empty placeholder when no index",
           FieldDisplayName(structArr, -1) == "SaveSlotList.GP");
    FieldDescriptor structArrNested;
    structArrNested.fieldName = "SaveSlotList[].MsTuneData.GP2";
    EXPECT("Struct-array-inner nested direct-struct path",
           FieldDisplayName(structArrNested, 1) == "SaveSlotList[1].MsTuneData.GP2");
}

// [A2-TOPTIONAL-VALUESCAN] Value Scan sizes the TOptional flag from the resolved layout, not Radar::OptionalFlagOffset's
// loose "bigger than T" rule, and gates an intrusive optional: otherwise on 5.5+ an unset FString / FName / FText
// optional is scanned as a value, and its "flag" read from the neighbour's byte.
// [VND9-04] UE 5.5's narrow strings in Value Scan. FUtf8String / FAnsiString come from FString's template (one
// { Data, Num, Max } header, one unset state), so an FString scan takes them, an intrusive optional of one gates on
// FString's sentinel, and the layout code aligns them like FString -- none of them may know "StrProperty" alone.
static void Test_ValueScan_NarrowStrings() {
    using Ubel::OptionalLayout;
    using Ubel::OptionalUnsetSentinel;
    const auto& names = Radar::PropertyTypeNames(Radar::DataType::FString);
    auto has = [&](const char* t) { for (const auto& n : names) if (n == t) return true; return false; };
    for (const char* t : { "Utf8StrProperty", "AnsiStrProperty" }) {
        int32_t off = 0;
        OptionalUnsetSentinel sen = OptionalUnsetSentinel::None;
        const std::string tn = t;
        EXPECT(("VND9-04 an FString value scan takes " + tn).c_str(), has(t));
        EXPECT(("VND9-04 V1C an intrusive " + tn + " optional gates on FString's ArrayMax sentinel").c_str(),
               Ubel::V1cOptionalGate(OptionalLayout::Intrusive, tn, 16, off, sen)
               && sen == OptionalUnsetSentinel::FStringMaxNone);
        EXPECT(("VND9-04 Scharf " + tn + " is 8-aligned, like FString").c_str(),
               Scharf::RequiredAlignment(tn, 16, false) == 8);
    }
    EXPECT("VND9-04 control: an FString value scan still takes StrProperty", has("StrProperty"));
    EXPECT("VND9-04 control: ...and not TextProperty, which has its own scan type", !has("TextProperty"));
}

static void Test_ValueScan_V1cOptionalGate() {
    using Ubel::OptionalLayout;
    using Ubel::OptionalUnsetSentinel;
    int32_t off = 0;
    OptionalUnsetSentinel sen = OptionalUnsetSentinel::None;

    EXPECT("V1C trailing-flag optional gates on the byte at sizeof(T)",
           Ubel::V1cOptionalGate(OptionalLayout::TrailingFlag, "IntProperty", 4, off, sen)
           && off == 4 && sen == OptionalUnsetSentinel::None);
    EXPECT("V1C intrusive FString gates on its ArrayMax sentinel",
           Ubel::V1cOptionalGate(OptionalLayout::Intrusive, "StrProperty", 16, off, sen)
           && off == -1 && sen == OptionalUnsetSentinel::FStringMaxNone);
    EXPECT("V1C intrusive FName gates on its ComparisonIndex sentinel",
           Ubel::V1cOptionalGate(OptionalLayout::Intrusive, "NameProperty", 8, off, sen)
           && sen == OptionalUnsetSentinel::FNameIndexNone);
    EXPECT("V1C intrusive FText gates on its null TextData",
           Ubel::V1cOptionalGate(OptionalLayout::Intrusive, "TextProperty", 24, off, sen)
           && sen == OptionalUnsetSentinel::FTextNull);
    EXPECT("V1C an Unknown layout is skipped, never guessed",
           !Ubel::V1cOptionalGate(OptionalLayout::Unknown, "IntProperty", 4, off, sen));
    EXPECT("V1C an intrusive T with no known sentinel is skipped",
           !Ubel::V1cOptionalGate(OptionalLayout::Intrusive, "IntProperty", 4, off, sen));

    // [A2-SENTINEL-OVERREAD] Each sentinel says how many bytes it reads: an intrusive optional is exactly
    // sizeof(T), so a fixed 16-byte read runs past an 8-byte TOptional<FName> and a page-edge failure is
    // indistinguishable from "unset" -- the SET optional is dropped.
    EXPECT("V1C the FString sentinel needs all 16 bytes (ArrayMax at +12)",
           Ubel::SentinelBytesNeeded(OptionalUnsetSentinel::FStringMaxNone) == 16);
    EXPECT("V1C the FName sentinel needs 4 bytes, not 16",
           Ubel::SentinelBytesNeeded(OptionalUnsetSentinel::FNameIndexNone) == 4);
    EXPECT("V1C the FText sentinel needs 8 bytes, not 16",
           Ubel::SentinelBytesNeeded(OptionalUnsetSentinel::FTextNull) == 8);
    EXPECT("V1C no sentinel reads nothing",
           Ubel::SentinelBytesNeeded(OptionalUnsetSentinel::None) == 0);

    uint8_t s16[16] = {};
    s16[12] = s16[13] = s16[14] = s16[15] = 0xFF;                 // ArrayMax = -1
    EXPECT("V1C an FString with ArrayMax -1 reads as unset",
           Ubel::IntrusiveOptionalIsUnset(OptionalUnsetSentinel::FStringMaxNone, s16));
    s16[12] = 16; s16[13] = s16[14] = s16[15] = 0;                 // ArrayMax = 16
    EXPECT("V1C control: an FString with ArrayMax 16 is set",
           !Ubel::IntrusiveOptionalIsUnset(OptionalUnsetSentinel::FStringMaxNone, s16));
    uint8_t n16[16] = {};
    n16[0] = n16[1] = n16[2] = n16[3] = 0xFF;                      // ComparisonIndex = ~0u
    EXPECT("V1C an FName with ComparisonIndex ~0 reads as unset",
           Ubel::IntrusiveOptionalIsUnset(OptionalUnsetSentinel::FNameIndexNone, n16));
    n16[0] = 7; n16[1] = n16[2] = n16[3] = 0;
    EXPECT("V1C control: an FName with ComparisonIndex 7 is set",
           !Ubel::IntrusiveOptionalIsUnset(OptionalUnsetSentinel::FNameIndexNone, n16));
    uint8_t t16[16] = {};                                          // TextData = null
    EXPECT("V1C an FText with null TextData reads as unset",
           Ubel::IntrusiveOptionalIsUnset(OptionalUnsetSentinel::FTextNull, t16));
    t16[5] = 0x12;
    EXPECT("V1C control: an FText with TextData is set",
           !Ubel::IntrusiveOptionalIsUnset(OptionalUnsetSentinel::FTextNull, t16));
}

// [W3-DEBUGCAM-QUEUED] UE5_SetDebugCamera must not fold every failed toggle call into -1: a TIMED-OUT one (-5) STAYS
// QUEUED and still runs. Read as "nothing happened", it invites a second toggle, and the two drain ON then OFF.
static void Test_Stark_StatefulToggleFailure() {
    EXPECT("DBGCAMQ a timed-out toggle passes through as queued (-5)", Stark::StatefulToggleFailure(-5) == -5);
    EXPECT("DBGCAMQ the queued code is EnqueueInvoke's timeout", Stark::kInvokeTimedOutStillQueued == -5);
    EXPECT("DBGCAMQ control: an SEH fault is a plain failure", Stark::StatefulToggleFailure(-4) == -1);
    EXPECT("DBGCAMQ control: no hook is a plain failure", Stark::StatefulToggleFailure(-7) == -1);
    EXPECT("D2-3: another client's outstanding invoke passes through, to be named",
           Stark::StatefulToggleFailure(Stark::kInvokeHeldByOther) == Stark::kInvokeHeldByOther);
    EXPECT("D2-3: an if_free call with the hook down passes through",
           Stark::StatefulToggleFailure(Stark::kInvokeNeedsGameThread) == Stark::kInvokeNeedsGameThread);
}

// [DBGCAM-OFF-OVER-QUEUED-ON] A Debug Camera toggle that timed out stays queued. A later Set that read the camera's
// state before it ran would see "already OFF", report a clean OFF, and the queued ON would then turn it on. The
// record says whether that request has run, from the request's own promise.
static void Test_Stark_QueuedInvoke() {
    Stark::QueuedInvoke q;
    EXPECT("QUEUEDINV nothing recorded is not queued", !q.StillQueued());

    std::promise<int32_t> p;
    q.Record(p.get_future().share());
    EXPECT("QUEUEDINV a recorded request that has not run is still queued", q.StillQueued());
    EXPECT("QUEUEDINV ...on every ask until it runs", q.StillQueued());

    p.set_value(0);   // the game thread drained it
    EXPECT("QUEUEDINV a completed request is still on record until asked", q.HasRecord());
    EXPECT("QUEUEDINV once it has run it is not", !q.StillQueued());
    EXPECT("QUEUEDINV ...and the record has cleared itself", !q.HasRecord());

    std::promise<int32_t> p2;
    q.Record(p2.get_future().share());
    p2.set_value(-4);   // ran, and faulted: still not queued
    EXPECT("QUEUEDINV a request that ran with an error is not queued either", !q.StillQueued());
}

// [DBGCAM-OFF-OVER-QUEUED-ON] While a toggle is still queued (or being dispatched), a Set sends nothing. The
// same direction is the caller's toggle, already queued: -5, do not re-send. The opposite direction sent NOTHING and
// the state it would read is from before the queued toggle: a code of its own, so no caller describes it as a queued
// toggle of its own direction.
static void Test_Stark_QueuedToggleAnswer() {
    EXPECT("QTANSWER same direction is the queued toggle (-5)", Stark::QueuedToggleAnswer(true, true) == -5);
    EXPECT("QTANSWER ...both ways", Stark::QueuedToggleAnswer(false, false) == -5);
    EXPECT("QTANSWER an OFF over a queued ON was not sent (-6)", Stark::QueuedToggleAnswer(true, false) == -6);
    EXPECT("QTANSWER an ON over a queued OFF was not sent (-6)", Stark::QueuedToggleAnswer(false, true) == -6);
    EXPECT("QTANSWER -6 is its own code, not the timeout's",
           Stark::kToggleBlockedByQueued != Stark::kInvokeTimedOutStillQueued);
}

// Server-side ordered view (filter + sort + window) over a candidate
// pool. The DLL owns the full set; the UI is a window. These pure helpers run
// over the DLL's own pools (no game memory), so filter/sort never touch the
// game thread. Builds a tiny synthetic pool and checks filter / sort / format.
static void Test_ValueScan_OrderedView() {
    using namespace Radar;

    std::vector<FieldDescriptor> descs(2);
    descs[0].className = "BP_Player_C"; descs[0].definingClassName = "ACharacter";
    descs[0].fieldName = "Health"; descs[0].fieldType = "IntProperty"; descs[0].fieldOffset = 0x1C;
    descs[1].className = "BP_Enemy_C"; descs[1].definingClassName = "BP_Enemy_C";
    descs[1].fieldName = "Mana"; descs[1].fieldType = "IntProperty"; descs[1].fieldOffset = 0x40;

    std::vector<InstanceRecord> insts(2);
    insts[0].instanceAddr = 0x1000; insts[0].instanceIndex = 5; insts[0].instanceName = "Player_0";
    insts[1].instanceAddr = 0x2000; insts[1].instanceIndex = 9; insts[1].instanceName = "Enemy_3";

    auto mk = [](int32_t v, uintptr_t addr, uint32_t d, uint32_t inst) {
        Candidate c;
        std::memcpy(c.prevValue, &v, 4);
        c.addr = addr; c.descriptorIdx = d; c.instanceIdx = inst; c.elementIndex = -1;
        return c;
    };
    // Addresses chosen with no decimal-digit overlap with the test values /
    // offsets so a value/offset filter doesn't also match an address.
    std::vector<Candidate> cands = {
        mk(100, 0xAAAA, 0, 0),   // c0: Player.Health = 100
        mk(50,  0xBBBB, 1, 1),   // c1: Enemy.Mana    = 50
        mk(30,  0xCCCC, 0, 1),   // c2: Enemy.Health  = 30
        mk(200, 0xDDDD, 1, 0),   // c3: Player.Mana   = 200
    };
    const DataType dt = DataType::Int32;

    auto view = [&](const std::string& f, SortKey k, bool desc) {
        return BuildOrderedView(cands, descs, insts, dt, f, k, desc);
    };

    // --- no filter, ordering ---
    auto o = view("", SortKey::ScanOrder, false);
    EXPECT("ScanOrder keeps all in order", o.size() == 4 && o[0] == 0 && o[3] == 3);
    o = view("", SortKey::ScanOrder, true);
    EXPECT("ScanOrder desc reverses", o.size() == 4 && o[0] == 3 && o[3] == 0);

    o = view("", SortKey::Value, false);
    EXPECT("Value asc 30,50,100,200", o.size() == 4 && o[0] == 2 && o[1] == 1 && o[2] == 0 && o[3] == 3);
    o = view("", SortKey::Value, true);
    EXPECT("Value desc 200..30", o[0] == 3 && o[1] == 0 && o[2] == 1 && o[3] == 2);

    o = view("", SortKey::Offset, false);
    EXPECT("Offset asc stable (Health 0x1C then Mana 0x40)",
           o.size() == 4 && o[0] == 0 && o[1] == 2 && o[2] == 1 && o[3] == 3);

    o = view("", SortKey::ClassName, false);
    EXPECT("ClassName asc stable (Enemy then Player)",
           o[0] == 1 && o[1] == 3 && o[2] == 0 && o[3] == 2);

    o = view("", SortKey::Address, false);
    EXPECT("Address asc by pointer", o[0] == 0 && o[1] == 1 && o[2] == 2 && o[3] == 3);

    o = view("", SortKey::InstanceIndex, false);
    EXPECT("InstanceIndex asc (5 then 9)", o[0] == 0 && o[1] == 3 && o[2] == 1 && o[3] == 2);

    // --- filtering (case-insensitive substring across displayed columns) ---
    o = view("mana", SortKey::ScanOrder, false);
    EXPECT("filter field name 'mana'", o.size() == 2 && o[0] == 1 && o[1] == 3);
    o = view("enemy", SortKey::ScanOrder, false);
    EXPECT("filter class/instance 'enemy'", o.size() == 3 && o[0] == 1 && o[1] == 2 && o[2] == 3);
    o = view("100", SortKey::ScanOrder, false);
    EXPECT("filter by value '100'", o.size() == 1 && o[0] == 0);
    o = view("0x40", SortKey::ScanOrder, false);
    EXPECT("filter by offset hex '0x40'", o.size() == 2 && o[0] == 1 && o[1] == 3);
    // 'player' matches Player_0 instance (c0, c3) AND BP_Player_C class (c0, c2).
    o = view("PLAYER", SortKey::ScanOrder, false);
    EXPECT("filter case-insensitive 'PLAYER'", o.size() == 3 && o[0] == 0 && o[1] == 2 && o[2] == 3);
    o = view("zzz", SortKey::ScanOrder, false);
    EXPECT("filter no match -> empty", o.empty());

    // filter + sort compose (Health rows, by value asc): c2(30) then c0(100)
    o = view("health", SortKey::Value, false);
    EXPECT("filter 'health' + Value asc", o.size() == 2 && o[0] == 2 && o[1] == 0);

    // --- value formatting / decode ---
    EXPECT("FormatCandidateValue Int32 100", FormatCandidateValue(cands[0], dt, descs[0]) == "100");
    EXPECT("DecodeNumericToDouble Int32 100", DecodeNumericToDouble(DataType::Int32, cands[0].prevValue) == 100.0);
    Candidate bc; bc.prevValue[0] = 1;
    EXPECT("FormatCandidateValue Bool true", FormatCandidateValue(bc, DataType::Bool, descs[0]) == "true");
    EXPECT("DecodeNumericToDouble Bool true", DecodeNumericToDouble(DataType::Bool, bc.prevValue) == 1.0);

    // --- float/double: fixed-point, never scientific notation (Value Search +
    // Group Scan share FormatCandidateValue). In-range values keep the same 6
    // significant figures as the historical default; huge/garbage floats render
    // as plain digits instead of "5.73356e+17". ---
    {
        auto fcand = [](float f) { Candidate c; std::memcpy(c.prevValue, &f, 4); return c; };
        auto dcand = [](double d) { Candidate c; std::memcpy(c.prevValue, &d, 8); return c; };
        auto noExp = [](const std::string& s) {
            return s.find('e') == std::string::npos && s.find('E') == std::string::npos;
        };

        EXPECT("Float normal keeps 6 sig figs",
               FormatCandidateValue(fcand(1.39391f), DataType::Float, descs[0]) == "1.39391");
        EXPECT("Float whole -> integer (no trailing .0)",
               FormatCandidateValue(fcand(100.0f), DataType::Float, descs[0]) == "100");
        EXPECT("Float huge -> fixed-point, no exponent",
               noExp(FormatCandidateValue(fcand(5.73356e17f), DataType::Float, descs[0])));
        EXPECT("Double huge -> fixed-point, no exponent",
               noExp(FormatCandidateValue(dcand(1.0e20), DataType::Double, descs[0])));
        EXPECT("Float tiny -> fixed-point, no exponent",
               noExp(FormatCandidateValue(fcand(1.0e-7f), DataType::Float, descs[0])));
    }

    // --- sort key parsing ---
    SortKey k;
    EXPECT("parse 'value'", TryParseSortKey("value", k) && k == SortKey::Value);
    EXPECT("parse '' -> ScanOrder", TryParseSortKey("", k) && k == SortKey::ScanOrder);
    EXPECT("parse 'offset'", TryParseSortKey("offset", k) && k == SortKey::Offset);
    EXPECT("parse unknown -> false", !TryParseSortKey("bogus", k));

    // --- class-noise exclude (server-side) ---
    {
        std::unordered_set<std::string> excl = { "BP_Enemy_C" };
        auto e = BuildOrderedView(cands, descs, insts, dt, "", SortKey::ScanOrder, false, excl);
        EXPECT("exclude BP_Enemy_C drops c1,c3", e.size() == 2 && e[0] == 0 && e[1] == 2);
        // exclude composes with the keyword filter: Health rows are all on the
        // excluded Player class -> empty.
        std::unordered_set<std::string> exclP = { "BP_Player_C" };
        auto e2 = BuildOrderedView(cands, descs, insts, dt, "health", SortKey::ScanOrder, false, exclP);
        EXPECT("exclude Player + filter 'health' -> empty", e2.empty());
        // empty exclude set == no exclusion (default arg path).
        auto e3 = BuildOrderedView(cands, descs, insts, dt, "", SortKey::ScanOrder, false, {});
        EXPECT("empty exclude keeps all 4", e3.size() == 4);
    }

    // --- class histogram (count desc, name asc; over the WHOLE pool) ---
    {
        auto h = BuildClassHistogram(cands, descs);
        EXPECT("histogram 2 classes", h.size() == 2);
        // tie at count 2 -> name ascending: BP_Enemy_C before BP_Player_C.
        EXPECT("histogram[0] BP_Enemy_C:2",  h.size() == 2 && h[0].first == "BP_Enemy_C" && h[0].second == 2);
        EXPECT("histogram[1] BP_Player_C:2", h.size() == 2 && h[1].first == "BP_Player_C" && h[1].second == 2);
    }

    // histogram count-desc ordering (distinct counts) over a separate pool.
    {
        std::vector<FieldDescriptor> hd(2);
        hd[0].className = "WidgetBlueprintGeneratedClass";
        hd[1].className = "BP_Pawn_C";
        std::vector<Candidate> hc(5);
        for (int i = 0; i < 5; ++i) hc[i].descriptorIdx = (i < 3) ? 0u : 1u;  // Widget x3, Pawn x2
        auto h = BuildClassHistogram(hc, hd);
        EXPECT("histogram count-desc Widget(3) then Pawn(2)",
               h.size() == 2 && h[0].first == "WidgetBlueprintGeneratedClass" && h[0].second == 3
               && h[1].first == "BP_Pawn_C" && h[1].second == 2);
    }

    // --- CanonicalExcludeKey: order-insensitive cache key ---
    EXPECT("CanonicalExcludeKey order-insensitive",
           CanonicalExcludeKey({ "B", "A" }) == CanonicalExcludeKey({ "A", "B" }));
    EXPECT("CanonicalExcludeKey empty -> empty", CanonicalExcludeKey({}).empty());
}

// IsEnginePackage: the "Game classes only" / auto-detect package gate. The
// critical case is GetFullName's "//Script/Engine/Class" double-leading-slash
// '/'-separator format — a strict prefix compare misses it, which silently made
// gameOnly a no-op for every engine class.
static void Test_IsEnginePackage() {
    using Aura::IsEnginePackage;

    // The real-world format GetFullName emits: double leading slash, '/' sep.
    EXPECT("engine: //Script/Engine/AnimSequence",        IsEnginePackage("//Script/Engine/AnimSequence"));
    EXPECT("engine: //Script/Engine/StaticMeshComponent", IsEnginePackage("//Script/Engine/StaticMeshComponent"));
    EXPECT("engine: //Script/CoreUObject/Object",         IsEnginePackage("//Script/CoreUObject/Object"));
    EXPECT("engine: //Script/Niagara/NiagaraScript",      IsEnginePackage("//Script/Niagara/NiagaraScript"));
    EXPECT("engine: //Script/Paper2D/PaperFlipbook",      IsEnginePackage("//Script/Paper2D/PaperFlipbook"));
    EXPECT("engine: //Script/CinematicCamera/CineCameraComponent",
           IsEnginePackage("//Script/CinematicCamera/CineCameraComponent"));
    // [VND9-05] UE 5.9 moves Cascade into a plugin that is on by default.
    EXPECT("engine: //Script/CascadeRuntime/ParticleSystemComponent (5.9)",
           IsEnginePackage("//Script/CascadeRuntime/ParticleSystemComponent"));

    // Canonical single-slash + '.'-separator format also matches.
    EXPECT("engine: /Script/Engine.Actor (canonical)", IsEnginePackage("/Script/Engine.Actor"));

    // Game classes are NOT engine — must survive gameOnly.
    EXPECT("game: //Game/BP/BP_Enemy_C",        !IsEnginePackage("//Game/BP/BP_Enemy_C"));
    EXPECT("game: //Script/MyGame/MyCharacter", !IsEnginePackage("//Script/MyGame/MyCharacter"));

    // Boundary: a game module whose name merely STARTS WITH an engine prefix
    // must not be mistaken for the engine module.
    EXPECT("boundary: //Script/EngineGameplay/Foo not engine",
           !IsEnginePackage("//Script/EngineGameplay/Foo"));

    // Degenerate inputs.
    EXPECT("empty -> not engine", !IsEnginePackage(""));
    EXPECT("all slashes -> not engine", !IsEnginePackage("///"));
}

// CanonicalizeObjectPath / LooksLikeObjectPath / PathLeafName: the pure half of
// find-object-by-path. THE case that matters is the cross-convention one — our own
// Ubel::GetFullName emits "//Script/Engine/Actor" while every caller, doc and .CT
// writes "/Script/Engine.Actor". Those two are the SAME object, and compared as raw
// strings they differ, so find-by-path would resolve nothing at all (find_object
// "Actor" finds the class while find_object "/Script/Engine.Actor" says "Object not
// found").
static void Test_CanonicalizeObjectPath() {
    using Aura::CanonicalizeObjectPath;
    using Aura::LooksLikeObjectPath;
    using Aura::PathLeafName;

    const std::string kActor = "/Script/Engine/Actor";

    // THE case this exists for: all three spellings must agree.
    EXPECT_EQ_STR("canon: GetFullName form", CanonicalizeObjectPath("//Script/Engine/Actor"), kActor);
    EXPECT_EQ_STR("canon: UE canonical form", CanonicalizeObjectPath("/Script/Engine.Actor"), kActor);
    EXPECT_EQ_STR("canon: class-qualified form",
                  CanonicalizeObjectPath("Class /Script/Engine.Actor"), kActor);

    // A name may hold a space: only what stands before the path is the class qualifier. [CLASS-PATH-SPACE-2027-01-01]
    EXPECT_EQ_STR("canon: a space inside the path stays", CanonicalizeObjectPath("//Game/My Cheats/My Cheats_C"), "/Game/My Cheats/My Cheats_C");
    EXPECT_EQ_STR("canon: the qualifier goes, the space inside stays",
                  CanonicalizeObjectPath("BlueprintGeneratedClass /Game/A X/BP.My BP_C"), "/Game/A X/BP/My BP_C");
    EXPECT_EQ_STR("canon: a path with no slash keeps its space", CanonicalizeObjectPath("Engine.My Obj"), "/Engine/My Obj");
    EXPECT("canon: two folders with a space are two paths",
           CanonicalizeObjectPath("/Game/A X/BP/BP_C") != CanonicalizeObjectPath("/Game/B X/BP/BP_C"));
    EXPECT_EQ_STR("leaf: a name with a space is whole", PathLeafName("//Game/My Cheats/My Cheats_C"), "My Cheats_C");

    // Subobject separator ':' is a path separator too.
    EXPECT_EQ_STR("canon: subobject ':'",
                  CanonicalizeObjectPath("/Game/Maps/Foo.Foo:PersistentLevel"),
                  "/Game/Maps/Foo/Foo/PersistentLevel");

    // Case is PRESERVED — every sibling name compare in Aura is exact-cased.
    EXPECT_EQ_STR("canon: case preserved",
                  CanonicalizeObjectPath("/Script/Engine.actor"), "/Script/Engine/actor");

    // Degenerate inputs must not crash or produce a bare "/".
    EXPECT("canon: empty", CanonicalizeObjectPath("").empty());
    EXPECT("canon: all slashes", CanonicalizeObjectPath("///").empty());

    // NEGATIVE CONTROL: two different objects that share a leaf name must NOT
    // canonicalize equal. If this ever passes, the leaf pre-filter in
    // FindByFullName would be answering with whichever object it reached first.
    EXPECT("canon: same leaf, different package differs",
           CanonicalizeObjectPath("/Game/A.Foo") != CanonicalizeObjectPath("/Game/B.Foo"));

    // LooksLikeObjectPath decides whether the expensive resolve is attempted at all;
    // a bare FName must stay on the cheap single-pass route.
    EXPECT("looks: bare name is not a path", !LooksLikeObjectPath("Actor"));
    EXPECT("looks: slash form is a path",     LooksLikeObjectPath("/Script/Engine/Actor"));
    EXPECT("looks: dot form is a path",       LooksLikeObjectPath("/Script/Engine.Actor"));
    EXPECT("looks: colon form is a path",     LooksLikeObjectPath("Foo:Sub"));

    // The pre-filter's leaf must be the FName, or the cheap gate rejects every
    // candidate and the resolve silently finds nothing.
    EXPECT_EQ_STR("leaf: canonical form",  PathLeafName("/Script/Engine.Actor"), "Actor");
    EXPECT_EQ_STR("leaf: GetFullName form", PathLeafName("//Script/Engine/Actor"), "Actor");
    EXPECT_EQ_STR("leaf: class-qualified",  PathLeafName("Class /Script/Engine.Actor"), "Actor");
    EXPECT_EQ_STR("leaf: bare name is its own leaf", PathLeafName("Actor"), "Actor");
}

// IsListedEnumObject: what list_enums publishes, and so what a .usmap can name. [USMAP-UDE-MISSING]
// A Blueprint UserDefinedEnum is its own UEnum subclass, so a `== "Enum"` test dropped every one
// (EVERSPACE 2's STRCT_PlanetType.Type names EPlanetTypes, a cooked UserDefinedEnum); and the
// class-default object Default__Enum passed it, because a CDO's row reads its metaclass.
static void Test_IsListedEnumObject() {
    using Aura::IsListedEnumObject;
    EXPECT("enum: native UEnum",                 IsListedEnumObject("Enum", "EMovementMode"));
    EXPECT("enum: Blueprint UserDefinedEnum",    IsListedEnumObject("UserDefinedEnum", "EPlanetTypes"));
    EXPECT("enum: not the UEnum CDO",           !IsListedEnumObject("Enum", "Default__Enum"));
    EXPECT("enum: not the UserDefinedEnum CDO", !IsListedEnumObject("UserDefinedEnum", "Default__UserDefinedEnum"));
    EXPECT("enum: not a struct",                !IsListedEnumObject("UserDefinedStruct", "S_Item"));
    EXPECT("enum: not a class",                 !IsListedEnumObject("Class", "Actor"));
    // The class-only pre-filter list_enums runs before it resolves an object's name must agree with it.
    EXPECT("enum class: Enum",                   Aura::IsListedEnumClass("Enum"));
    EXPECT("enum class: UserDefinedEnum",        Aura::IsListedEnumClass("UserDefinedEnum"));
    EXPECT("enum class: not UserDefinedStruct", !Aura::IsListedEnumClass("UserDefinedStruct"));
}

// IsListedClassObject: what the class enumerators take for a class. [LISTCLASSES-METACLASS-CDO]
// A metaclass's class-default object reads its metaclass as its own class, so the class-like
// meta test alone admitted Default__Class and its siblings as classes.
static void Test_IsListedClassObject() {
    using Aura::IsListedClassObject;
    EXPECT("class: a native class",                 IsListedClassObject("Class", "Actor"));
    EXPECT("class: UClass itself",                  IsListedClassObject("Class", "Class"));
    EXPECT("class: a Blueprint class",              IsListedClassObject("BlueprintGeneratedClass", "BP_Hero_C"));
    EXPECT("class: a cooked dynamic class",         IsListedClassObject("DynamicClass", "BP_Door_C"));
    EXPECT("class: not UClass's CDO",              !IsListedClassObject("Class", "Default__Class"));
    EXPECT("class: not the BGC metaclass's CDO",   !IsListedClassObject("BlueprintGeneratedClass",
                                                                         "Default__BlueprintGeneratedClass"));
    EXPECT("class: not the Widget BGC's CDO",      !IsListedClassObject("WidgetBlueprintGeneratedClass",
                                                                         "Default__WidgetBlueprintGeneratedClass"));
    EXPECT("class: not an instance",               !IsListedClassObject("Actor", "Actor_0"));
    EXPECT("class: not a struct",                  !IsListedClassObject("ScriptStruct", "Vector"));
    // The meta-only pre-filter the enumerators run before resolving a name must agree with it.
    EXPECT("class meta: AnimBlueprintGeneratedClass", Aura::IsClassLikeMeta("AnimBlueprintGeneratedClass"));
    EXPECT("class meta: not ScriptStruct",           !Aura::IsClassLikeMeta("ScriptStruct"));
}

// [LW-SUBSYSTEM-COLLECTION] SubsystemMapSlotsMatch: the shape rule that tells an owner's subsystem map from any other
// sparse array in its unreflected bytes. A fake object table stands in for the class / Outer reads; every check
// is paired with a control that differs from it in the one thing the check breaks.
namespace {
constexpr uintptr_t kSsOwner = 0x1000, kSsOtherOwner = 0x2000;
constexpr uintptr_t kSsMainCls = 0x100, kSsProgCls = 0x200, kSsActorCls = 0x300;   // Actor is no subsystem class
constexpr uintptr_t kSsMain = 0x5000, kSsProg = 0x6000, kSsForeign = 0x7000, kSsActor = 0x8000;
constexpr uintptr_t kSsStale = 0x9000;   // left its collection, still outered to the owner until GC collects it

struct SsObj { uintptr_t cls; uintptr_t outer; };
const std::map<uintptr_t, SsObj>& SsObjects() {
    static const std::map<uintptr_t, SsObj> objs = {
        { kSsMain,    { kSsMainCls,  kSsOwner } },
        { kSsProg,    { kSsProgCls,  kSsOwner } },
        { kSsForeign, { kSsProgCls,  kSsOtherOwner } },   // a subsystem of another owner
        { kSsActor,   { kSsActorCls, kSsOwner } },        // keyed by its own class, but no subsystem
        { kSsStale,   { kSsProgCls,  kSsOwner } },
    };
    return objs;
}

bool SsMatch(const std::vector<Aura::SubsystemSlot>& slots, uintptr_t owner = kSsOwner,
             const std::vector<uintptr_t>& known = {}) {
    const auto& objs = SsObjects();
    return Aura::SubsystemMapSlotsMatch(
        slots, owner, known,
        [&](uintptr_t o) { const auto it = objs.find(o); return it == objs.end() ? uintptr_t{0} : it->second.cls; },
        [&](uintptr_t o) { const auto it = objs.find(o); return it == objs.end() ? uintptr_t{0} : it->second.outer; },
        [](uintptr_t cls) { return cls == kSsMainCls || cls == kSsProgCls; });
}
}  // namespace

static void Test_SubsystemMapSlotsMatch() {
    using Aura::SubsystemSlot;
    const SubsystemSlot main{ 2, kSsMainCls, kSsMain };
    const SubsystemSlot prog{ 5, kSsProgCls, kSsProg };

    EXPECT("subsys map: every slot a subsystem keyed by its class and outered to the owner matches",
           SsMatch({ main, prog }));
    EXPECT("subsys map: no slot matches nothing", !SsMatch({}));

    EXPECT("subsys map: a slot whose value's class is not its key refuses the map",
           !SsMatch({ main, SubsystemSlot{ 5, kSsMainCls, kSsProg } }));
    EXPECT("subsys map: a null key refuses the map", !SsMatch({ main, SubsystemSlot{ 5, 0, kSsProg } }));
    EXPECT("subsys map: a null value refuses the map", !SsMatch({ main, SubsystemSlot{ 5, kSsProgCls, 0 } }));

    EXPECT("subsys map: a slot holding another owner's subsystem refuses the map",
           !SsMatch({ main, SubsystemSlot{ 5, kSsProgCls, kSsForeign } }));
    EXPECT("subsys map: control -- that map is the other owner's", SsMatch({ SubsystemSlot{ 5, kSsProgCls, kSsForeign } },
                                                                         kSsOtherOwner));
    EXPECT("subsys map: an owner of 0 matches nothing", !SsMatch({ main }, 0));

    EXPECT("subsys map: a key that is no subsystem class refuses the map",
           !SsMatch({ main, SubsystemSlot{ 5, kSsActorCls, kSsActor } }));

    EXPECT("subsys map: a map holding none of the owner's known subsystems refuses it",
           !SsMatch({ main }, kSsOwner, { kSsProg }));
    EXPECT("subsys map: a map holding a known subsystem keeps it", SsMatch({ main, prog }, kSsOwner, { kSsProg }));
    EXPECT("subsys map: no known subsystem asks for none", SsMatch({ main }, kSsOwner, {}));
    // A subsystem removed from its collection keeps its Outer until GC, and can come first in GObjects order: the map
    // holds the live one, not it.
    EXPECT("subsys map: a map holding any one known subsystem keeps it, the first known one absent",
           SsMatch({ main }, kSsOwner, { kSsStale, kSsMain }));
    EXPECT("subsys map: control -- holding none of them, not even the stale one, refuses it",
           !SsMatch({ main }, kSsOwner, { kSsStale }));
}

// IsReflectionMetaClass: the Object Tree "Instances only" server-side gate. MUST match
// the C# Helpers/ReflectionMetaClassifier — excludes the FULL reflection/type layer, not
// just class-like metas (else UFunction/UScriptStruct/UPackage/UEnum leak through).
static void Test_IsReflectionMetaClass() {
    using Aura::IsReflectionMetaClass;

    // Class family
    EXPECT("meta: Class",                     IsReflectionMetaClass("Class"));
    EXPECT("meta: BlueprintGeneratedClass",   IsReflectionMetaClass("BlueprintGeneratedClass"));
    EXPECT("meta: WidgetBlueprintGeneratedClass", IsReflectionMetaClass("WidgetBlueprintGeneratedClass"));
    EXPECT("meta: DynamicClass",              IsReflectionMetaClass("DynamicClass"));
    // Function family — the headline gap a class-only filter would miss
    EXPECT("meta: Function",                  IsReflectionMetaClass("Function"));
    EXPECT("meta: DelegateFunction",          IsReflectionMetaClass("DelegateFunction"));
    EXPECT("meta: SparseDelegateFunction",    IsReflectionMetaClass("SparseDelegateFunction"));
    // Struct / enum descriptors + package
    EXPECT("meta: ScriptStruct",              IsReflectionMetaClass("ScriptStruct"));
    EXPECT("meta: UserDefinedStruct",         IsReflectionMetaClass("UserDefinedStruct"));
    EXPECT("meta: Enum",                      IsReflectionMetaClass("Enum"));
    EXPECT("meta: UserDefinedEnum",           IsReflectionMetaClass("UserDefinedEnum"));
    EXPECT("meta: Package",                   IsReflectionMetaClass("Package"));
    // UE4 UProperty descriptors — caught by the "…Property" suffix
    EXPECT("meta: IntProperty",               IsReflectionMetaClass("IntProperty"));
    EXPECT("meta: ObjectProperty",            IsReflectionMetaClass("ObjectProperty"));
    EXPECT("meta: StructProperty",            IsReflectionMetaClass("StructProperty"));
    EXPECT("meta: MulticastInlineDelegateProperty", IsReflectionMetaClass("MulticastInlineDelegateProperty"));

    // Live instances are kept
    EXPECT("instance: BP_Enemy_C",            !IsReflectionMetaClass("BP_Enemy_C"));
    EXPECT("instance: Character",             !IsReflectionMetaClass("Character"));
    EXPECT("instance: PlayerController",      !IsReflectionMetaClass("PlayerController"));
    EXPECT("instance: StaticMeshComponent",   !IsReflectionMetaClass("StaticMeshComponent"));
    EXPECT("instance: MyDataManager (not …Property)", !IsReflectionMetaClass("MyDataManager"));

    // Contract: empty kept; exact-cased (UE never emits lowercase "class")
    EXPECT("empty -> instance",               !IsReflectionMetaClass(""));
    EXPECT("case-sensitive: 'class' kept",    !IsReflectionMetaClass("class"));
}

// Keyword tokenize + space=AND matcher: the server-side twin of the C#
// ObjectTreeFilter (term-level AND, field-level OR over obj+class name).
static void Test_KeywordMatch() {
    using Aura::SplitLowerKeywords;
    using Aura::MatchesAllKeywords;

    // Tokenize: whitespace-split + lowercase; blanks collapse.
    auto t0 = SplitLowerKeywords("  BP_   Char ");
    EXPECT("split count", t0.size() == 2);
    EXPECT("split lower[0]", t0.size() == 2 && t0[0] == "bp_");
    EXPECT("split lower[1]", t0.size() == 2 && t0[1] == "char");
    EXPECT("split blank -> empty", SplitLowerKeywords("   ").empty());

    // Empty terms match everything.
    EXPECT("empty terms match", MatchesAllKeywords(SplitLowerKeywords(""), "Anything", "AnyClass"));

    // AND across fields: "bp_" hits class, "char" hits name.
    auto t1 = SplitLowerKeywords("bp_ char");
    EXPECT("AND across name+class", MatchesAllKeywords(t1, "MyCharacter", "BP_MyCharacter_C"));
    // A term matching neither field fails the AND.
    auto t2 = SplitLowerKeywords("bp_ player");
    EXPECT("missing term -> no match", !MatchesAllKeywords(t2, "MyCharacter", "BP_MyCharacter_C"));
    // Case-insensitive; single term may hit the class only.
    auto t3 = SplitLowerKeywords("PAWN");
    EXPECT("term hits class only (ci)", MatchesAllKeywords(t3, "Default__Thing", "APawn"));
    EXPECT("term hits neither", !MatchesAllKeywords(t3, "Default__Thing", "AActor"));
}

// Snapshot "Auto detect Engine/System noise" source-level skip: the PURE
// precedence (DecideSnapshotNoise) + the keep/noise base sets. The live
// super-chain / package predicates that FEED the booleans read game memory and
// can't run here, so we lock down (a) that the gameplay guardrail always wins —
// the Pawn pitfall: a player Pawn's X/Y/Z must never be source-skipped — and (b)
// that the keep set holds the gameplay carriers while the noise set holds only
// engine leaves (and NO gameplay carrier).
static void Test_SnapshotNoise_GuardrailAndSets() {
    using namespace Aura;

    // Guardrail wins: a keep-base-derived class is NEVER noise, no matter what
    // the package/noise-base predicates say (the irreversible-skip safety net).
    EXPECT("keep beats engine package", DecideSnapshotNoise(true,  true,  false) == false);
    EXPECT("keep beats noise base",     DecideSnapshotNoise(true,  false, true)  == false);
    EXPECT("keep beats both",           DecideSnapshotNoise(true,  true,  true)  == false);

    // Non-keep classes: engine /Script package OR engine leaf base => noise.
    EXPECT("engine package is noise",   DecideSnapshotNoise(false, true,  false) == true);
    EXPECT("engine leaf base is noise", DecideSnapshotNoise(false, false, true)  == true);
    EXPECT("both rules => noise",       DecideSnapshotNoise(false, true,  true)  == true);

    // Plain game class (not keep, not engine, not a noise leaf) is kept.
    EXPECT("plain game class kept",     DecideSnapshotNoise(false, false, false) == false);

    // Keep set must contain the gameplay value carriers (Pawn pitfall guard).
    const auto& keep = SnapshotGameplayKeepBases();
    EXPECT("Actor kept",          keep.count("Actor") == 1);
    EXPECT("ActorComponent kept", keep.count("ActorComponent") == 1);  // HP/MP in components
    EXPECT("Pawn kept",           keep.count("Pawn") == 1);
    EXPECT("Character kept",      keep.count("Character") == 1);
    EXPECT("Controller kept",     keep.count("Controller") == 1);
    EXPECT("PlayerState kept",    keep.count("PlayerState") == 1);

    // Noise set must hold engine leaves but NO gameplay carrier (so a class that
    // derives from Pawn/Actor/component can never be flagged via the noise rule).
    const auto& noise = SnapshotEngineNoiseBases();
    EXPECT("Widget is noise base",        noise.count("Widget") == 1);
    EXPECT("UserWidget is noise base",    noise.count("UserWidget") == 1);
    EXPECT("NiagaraSystem is noise base", noise.count("NiagaraSystem") == 1);
    EXPECT("Actor NOT a noise base",          noise.count("Actor") == 0);
    EXPECT("Pawn NOT a noise base",           noise.count("Pawn") == 0);
    EXPECT("ActorComponent NOT a noise base", noise.count("ActorComponent") == 0);
}

// Snapshot type-family narrowing (NumericDataTypeInFamily): the orthogonal
// integer-vs-float filter applied on top of the numeric scope. Any keeps all;
// IntegersOnly drops Float/Double; FloatsOnly keeps only Float/Double. Locks the
// per-width verdicts + the wire-string parse so a UI pick maps to the right cut.
static void Test_NumericFamily_Filter() {
    using namespace Aura;
    using Radar::DataType;

    // Any keeps every numeric width (the prior, no-narrowing behaviour).
    EXPECT("Any keeps Int32",  NumericDataTypeInFamily(DataType::Int32,  NumericFamily::Any));
    EXPECT("Any keeps Float",  NumericDataTypeInFamily(DataType::Float,  NumericFamily::Any));
    EXPECT("Any keeps Double", NumericDataTypeInFamily(DataType::Double, NumericFamily::Any));
    EXPECT("Any keeps UInt8",  NumericDataTypeInFamily(DataType::UInt8,  NumericFamily::Any));

    // IntegersOnly keeps every integer width, drops Float/Double.
    EXPECT("Int keeps Int8",    NumericDataTypeInFamily(DataType::Int8,   NumericFamily::IntegersOnly));
    EXPECT("Int keeps Int64",   NumericDataTypeInFamily(DataType::Int64,  NumericFamily::IntegersOnly));
    EXPECT("Int keeps UInt32",  NumericDataTypeInFamily(DataType::UInt32, NumericFamily::IntegersOnly));
    EXPECT("Int drops Float",  !NumericDataTypeInFamily(DataType::Float,  NumericFamily::IntegersOnly));
    EXPECT("Int drops Double", !NumericDataTypeInFamily(DataType::Double, NumericFamily::IntegersOnly));

    // FloatsOnly keeps Float/Double, drops every integer width.
    EXPECT("Float keeps Float",   NumericDataTypeInFamily(DataType::Float,  NumericFamily::FloatsOnly));
    EXPECT("Float keeps Double",  NumericDataTypeInFamily(DataType::Double, NumericFamily::FloatsOnly));
    EXPECT("Float drops Int32",  !NumericDataTypeInFamily(DataType::Int32,  NumericFamily::FloatsOnly));
    EXPECT("Float drops Int64",  !NumericDataTypeInFamily(DataType::Int64,  NumericFamily::FloatsOnly));
    EXPECT("Float drops UInt8",  !NumericDataTypeInFamily(DataType::UInt8,  NumericFamily::FloatsOnly));

    // Wire-string parse (unknown -> Any, the safe back-compat default).
    EXPECT("parse IntegersOnly", ParseNumericFamily("IntegersOnly") == NumericFamily::IntegersOnly);
    EXPECT("parse FloatsOnly",   ParseNumericFamily("FloatsOnly")   == NumericFamily::FloatsOnly);
    EXPECT("parse Any",          ParseNumericFamily("Any")          == NumericFamily::Any);
    EXPECT("parse unknown->Any", ParseNumericFamily("garbage")      == NumericFamily::Any);
    EXPECT("parse empty->Any",   ParseNumericFamily("")             == NumericFamily::Any);
}

// [GROUP-DEEP-INDEX-TWICE] The witness picker's term match reads the DISPLAYED name. A deep
// leaf's descriptor is "...Leaves[]" and its slot match holds the index, so asking for "Leaves[26]" must pick the leaf
// at element 26 -- against the raw name it would match nothing and fall to "any free leaf", the first one.
static void Test_Radar_PickWitness_DeepDisplayedName() {
    using namespace Radar;
    FieldDescriptor d;
    d.className = d.definingClassName = "DumperTestActor";
    d.fieldName = "Deep_Buckets[29].Subs[29].Leaves[]";
    d.fieldType = "IntProperty";
    std::vector<FieldDescriptor> descs = { d };
    auto leaf = [](int32_t elem, uintptr_t addr, int32_t value) {
        GroupSlotMatch m;
        m.descriptorIdx = 0;
        m.elementIndex  = elem;
        m.leafAddr      = addr;
        std::memcpy(m.prevValue, &value, sizeof(value));
        return m;
    };
    std::vector<SlotSpec> slots(1);
    slots[0].dt = DataType::Int32; slots[0].st = ScanType::Changed;
    std::vector<std::vector<GroupSlotMatch>> sm = { { leaf(0, 0x1000, 7), leaf(26, 0x1068, 9) } };
    auto picked = PickGroupWitnessAssignment(sm, slots, descs, SplitFilterTerms("Leaves[26]"));
    EXPECT("* GROUP-DEEP-INDEX-TWICE: the picker takes the leaf whose displayed name holds the asked index",
           picked.size() == 1 && picked[0] == 1);
    auto none = PickGroupWitnessAssignment(sm, slots, descs, {});
    EXPECT("control: with no term the first free leaf is picked", none.size() == 1 && none[0] == 0);
}

// Which leaf each slot DISPLAYS. Reproduces the DumperTest sample exactly: a
// Changed + Unchanged refine where slot 0 kept {Health.CurrentValue, TickCount}
// and slot 1 kept {PrimaryActorTick.TickInterval, Health.BaseValue, FrozenInt}.
// Two valid assignments, one row — and the pair the row did not pick reads as a
// missed match.
//
// The rule lives in Radar rather than Fern.cpp's JSON builder, where no test could
// reach it and it could drift away from the filter it must agree with.
static void Test_Radar_PickGroupWitnessAssignment() {
    using namespace Radar;

    auto desc = [](const char* defining, const char* field) {
        FieldDescriptor d;
        d.className = "DumperTestActor";
        d.definingClassName = defining;
        d.fieldName = field;
        d.fieldType = "IntProperty";
        return d;
    };
    std::vector<FieldDescriptor> descs = {
        desc("Actor",                "PrimaryActorTick.TickInterval"),  // 0
        desc("DumperTestAttribute",  "Health.BaseValue"),               // 1
        desc("DumperTestAttribute",  "Health.CurrentValue"),            // 2
        desc("DumperTestActor",      "TickCount"),                      // 3
        desc("DumperTestActor",      "FrozenInt"),                      // 4
    };

    auto leaf = [](uint32_t descIdx, uintptr_t addr, int32_t value) {
        GroupSlotMatch m;
        m.descriptorIdx = descIdx;
        m.leafAddr      = addr;
        m.offset        = static_cast<int32_t>(addr);
        std::memcpy(m.prevValue, &value, sizeof(value));
        return m;
    };

    std::vector<SlotSpec> slots(2);
    slots[0].dt = DataType::Int32; slots[0].st = ScanType::Changed;
    slots[1].dt = DataType::Int32; slots[1].st = ScanType::Unchanged;

    // Real offsets from a live session: FrozenInt @0x51C == 1308.
    std::vector<std::vector<GroupSlotMatch>> sm = {
        { leaf(2, 1288, 19),  leaf(3, 1304, 101) },
        { leaf(0,   52,  0),  leaf(1, 1284, 100), leaf(4, 1308, 424242) },
    };

    // A zero is almost never the value being hunted (engine bookkeeping sits at 0
    // by default), so `TickInterval=0, InitialLifeSpan=0` is the least useful pair
    // a candidate can show. Non-zero wins INSIDE each rule.
    EXPECT("zero: plain / decimal / signed / vector forms",
           IsZeroValueText("0") && IsZeroValueText("0.0") && IsZeroValueText("-0.00") &&
           IsZeroValueText("0, 0, 0") && IsZeroValueText(" 0 "));
    EXPECT("zero: any non-zero digit disqualifies",
           !IsZeroValueText("1") && !IsZeroValueText("0.5") && !IsZeroValueText("100") &&
           !IsZeroValueText("0, 0, 1"));
    EXPECT("zero: non-numeric text is not a zero",
           !IsZeroValueText("") && !IsZeroValueText("-") && !IsZeroValueText("Elite"));

    // No filter: slot 0 takes its first free leaf, and slot 1 then prefers a
    // SIBLING from the same struct — Health.BaseValue, not the engine tick field
    // that happens to come first.
    auto plain = PickGroupWitnessAssignment(sm, slots, descs, {});
    EXPECT("witness: slot0 -> Health.CurrentValue", plain.size() == 2 && plain[0] == 0);
    EXPECT("witness: slot1 prefers the same struct over the first free leaf", plain[1] == 1);

    // Pass 3 skips a leading zero. Models a default first-scan row reading
    // `PrimaryActorTick.TickInterval=0, InitialLifeSpan=0` — a valid pairing and a
    // useless one, while the same object's real fields match too.
    std::vector<std::vector<GroupSlotMatch>> zeroFirst = {
        { leaf(0,   52,      0), leaf(3, 1304,    183) },   // TickInterval=0, TickCount=183
        { leaf(0, 1216,      0), leaf(4, 1308, 424242) },   // (zero), FrozenInt=424242
    };
    auto nonZero = PickGroupWitnessAssignment(zeroFirst, slots, descs, {});
    EXPECT("zero: slot0 skips the 0 and shows TickCount", nonZero[0] == 1);
    EXPECT("zero: slot1 skips the 0 too", nonZero[1] == 1);

    // But a slot with NOTHING but zeros must still show one — the fallback is a
    // tie-break, not a filter, and an empty cell would be a worse lie.
    std::vector<std::vector<GroupSlotMatch>> allZero = {
        { leaf(3, 1304, 0) },
        { leaf(4, 1308, 0) },
    };
    auto zeros = PickGroupWitnessAssignment(allZero, slots, descs, {});
    EXPECT("zero: an all-zero slot still reports its leaf",
           zeros.size() == 2 && zeros[0] == 0 && zeros[1] == 0);

    // And an explicitly filtered-for zero still wins: the tie-break lives INSIDE
    // each rule, so it can never outrank what the user actually asked for.
    std::vector<std::vector<GroupSlotMatch>> askedForZero = {
        { leaf(3, 1304, 183), leaf(0, 52, 0) },   // TickCount first, the 0 second
        { leaf(4, 1308, 424242) },
    };
    auto asked = PickGroupWitnessAssignment(
        askedForZero, slots, descs, SplitFilterTerms("tickinterval"));
    EXPECT("zero: a filtered-for zero still wins its slot", asked[0] == 1);

    // Filtering by NAME must bring that field to the front of its own slot...
    auto byName = PickGroupWitnessAssignment(sm, slots, descs, SplitFilterTerms("tickcount"));
    EXPECT("witness: filter 'tickcount' -> slot0 shows TickCount", byName[0] == 1);
    // ...and the sibling rule then pairs it with the other field of the SAME
    // class, which is exactly the TickCount/FrozenInt pairing a user looks for
    // while both have matched all along.
    EXPECT("witness: and slot1 pairs it with FrozenInt (same defining class)", byName[1] == 2);

    // Filtering by VALUE goes through GroupSlotValueString — the same call the
    // server-side filter matches on, so a row can never show a leaf the filter
    // did not match.
    auto byValue = PickGroupWitnessAssignment(sm, slots, descs, SplitFilterTerms("424242"));
    EXPECT("witness: filter '424242' -> slot1 shows FrozenInt", byValue[1] == 2);

    // TWO TERMS = the only way to ask for a SPECIFIC pairing. With 2 x 3 kept
    // leaves (2 x 36 in the real case) nothing in the data says which of the many
    // valid pairings you meant, so naming both fields is the request. Each term
    // must land in its OWN slot — one greedy slot taking both would put the second
    // named field nowhere, which is the whole hazard.
    auto twoTerms = PickGroupWitnessAssignment(
        sm, slots, descs, SplitFilterTerms("tickcount frozenint"));
    EXPECT("witness: 'tickcount frozenint' -> slot0 = TickCount", twoTerms[0] == 1);
    EXPECT("witness: 'tickcount frozenint' -> slot1 = FrozenInt", twoTerms[1] == 2);

    // Order-independent: the user should not have to know which value is slot 0.
    auto reversed = PickGroupWitnessAssignment(
        sm, slots, descs, SplitFilterTerms("frozenint tickcount"));
    EXPECT("witness: term order does not decide slot order",
           reversed[0] == 1 && reversed[1] == 2);

    // Extra whitespace must not create empty terms (an empty term matches every
    // leaf and would silently disable the pairing).
    EXPECT("terms: whitespace collapsed, lower-cased",
           SplitFilterTerms("  TickCount\t frozenINT  ").size() == 2 &&
           SplitFilterTerms("  TickCount\t frozenINT  ")[0] == "tickcount" &&
           SplitFilterTerms("  TickCount\t frozenINT  ")[1] == "frozenint");
    EXPECT("terms: empty filter yields no terms", SplitFilterTerms("   ").empty());

    // Distinctness: when both slots keep the SAME leaf first, they must not both
    // display it. "PrimaryActorTick.TickInterval=0, PrimaryActorTick.TickInterval=0"
    // is a value apparently paired with itself, which MatchGroup forbids outright.
    std::vector<std::vector<GroupSlotMatch>> shared = {
        { leaf(0, 52, 0), leaf(1, 1284, 100) },
        { leaf(0, 52, 0), leaf(1, 1284, 100) },
    };
    auto distinct = PickGroupWitnessAssignment(shared, slots, descs, {});
    EXPECT("witness: no leaf is displayed by two slots",
           shared[0][distinct[0]].leafAddr != shared[1][distinct[1]].leafAddr);

    // The case GREEDY ALONE gets wrong. slot0 has two options and slot1 has only
    // the shared one; greedy seats slot0 on the shared leaf first and leaves slot1
    // nothing free, so it would duplicate it — even though a distinct assignment
    // plainly exists (slot0 -> unique, slot1 -> shared). The augmenting-path repair
    // must recover it; greedy alone FAILS this case.
    std::vector<std::vector<GroupSlotMatch>> forcedSwap = {
        { leaf(1, 1284, 100), leaf(2, 1288, 19) },   // slot0: two options
        { leaf(1, 1284, 100) },                       // slot1: only the shared leaf
    };
    auto swapped = PickGroupWitnessAssignment(forcedSwap, slots, descs, {});
    EXPECT("witness: augmenting path yields a distinct assignment greedy would miss",
           swapped.size() == 2 &&
           forcedSwap[0][swapped[0]].leafAddr != forcedSwap[1][swapped[1]].leafAddr);
    EXPECT("witness: the forced-unique slot keeps its only (shared) leaf",
           forcedSwap[1][swapped[1]].leafAddr == 1284);
    EXPECT("witness: and the flexible slot moved to its other leaf",
           forcedSwap[0][swapped[0]].leafAddr == 1288);

    // An empty slot claims nothing and must not disturb the later slots. The
    // filter picks the SECOND leaf, so an implementation that lost its place
    // (or just returned zeros) fails here rather than passing by construction.
    std::vector<std::vector<GroupSlotMatch>> withEmpty = {
        {},
        { leaf(1, 1284, 100), leaf(4, 1308, 424242) },
    };
    auto emptied = PickGroupWitnessAssignment(withEmpty, slots, descs, SplitFilterTerms("frozen"));
    EXPECT("witness: an empty slot is skipped and later slots still filter",
           emptied.size() == 2 && emptied[0] == 0 && emptied[1] == 1);

    // A descriptorIdx past the pool must never index it. Slot 0 leads with a
    // corrupt entry and the filter matches only the SECOND leaf, so the guard has
    // to skip rather than match-or-crash — asserting index 1 is what makes this
    // test fail on a missing bounds check instead of passing on a default 0.
    std::vector<std::vector<GroupSlotMatch>> bad = {
        { leaf(99, 4096, 7), leaf(1, 1284, 100) },
        { leaf(4, 1308, 424242) },
    };
    auto guarded = PickGroupWitnessAssignment(bad, slots, descs, SplitFilterTerms("health"));
    EXPECT("witness: an out-of-range descriptor is skipped, not indexed",
           guarded.size() == 2 && guarded[0] == 1 && guarded[1] == 0);

    // ---- leaf-list display order ----
    // Leaves arrive base-class-first, so an actor's list opens with engine fields
    // and the ones the user came for are thirty rows down a 220px scrolling box.
    // The object's OWN declared fields come first. A leaf nested in a STRUCT
    // reports the struct as its defining class, so it stays in the second tier —
    // it is not a field of this class either.
    auto ordered = OrderGroupSlotLeaves(sm[1], descs);
    EXPECT("order: 3 leaves in, 3 out", ordered.size() == 3);
    EXPECT("order: FrozenInt (declared by DumperTestActor) comes first",
           descs[sm[1][ordered[0]].descriptorIdx].fieldName == "FrozenInt");
    // ...and the two it jumped are still in their original relative order.
    EXPECT("order: the inherited/nested tier keeps scan order",
           descs[sm[1][ordered[1]].descriptorIdx].fieldName == "PrimaryActorTick.TickInterval" &&
           descs[sm[1][ordered[2]].descriptorIdx].fieldName == "Health.BaseValue");
    // Ordering must not drop or duplicate anything — it decides what is VISIBLE.
    std::vector<size_t> seen = ordered;
    std::sort(seen.begin(), seen.end());
    EXPECT("order: a permutation, nothing lost or repeated",
           seen.size() == 3 && seen[0] == 0 && seen[1] == 1 && seen[2] == 2);
}

// The server-side Value Search filter must cover the displayed
// "Origin" column, so filtering for "native" hits rows that visibly read "Native-C".
static void Test_Radar_FormatCandidateOrigin() {
    using namespace Radar;
    FieldDescriptor reflected;      // isNativeC = false by default
    EXPECT("origin: reflected field", FormatCandidateOrigin(reflected) == "Reflected");

    FieldDescriptor nativeWidth;
    nativeWidth.isNativeC   = true;
    nativeWidth.guessedType = "Int32";
    EXPECT("origin: native with width", FormatCandidateOrigin(nativeWidth) == "Native-C (Int32)");

    FieldDescriptor nativeNoWidth;
    nativeNoWidth.isNativeC = true;   // guessedType empty
    EXPECT("origin: native without width", FormatCandidateOrigin(nativeNoWidth) == "Native-C");

    // The string exactly mirrors the C# ScanCandidate.Origin, so the server-side
    // keyword filter matches a column the user can see.
}

// A group session's leaf memory is candidates x slots x perSlotCap
// GroupSlotMatch objects; only the last two are clamped. The pure helpers below let
// GroupSessionManager::Begin bound the retained session by total leaves.
static void Test_Radar_GroupLeafBudget() {
    using namespace Radar;
    auto candWith = [](size_t slotCount, size_t leavesPerSlot) {
        GroupCandidate gc;
        gc.slotMatches.resize(slotCount);
        for (auto& sl : gc.slotMatches) sl.resize(leavesPerSlot);
        return gc;
    };

    // Leaf count is the plain product summed over candidates.
    std::vector<GroupCandidate> pool = {
        candWith(2, 3),   // 6 leaves
        candWith(2, 4),   // 8 leaves
        candWith(2, 5),   // 10 leaves
    };
    EXPECT("leafcount: sum over all slots of all candidates",
           GroupSessionLeafCount(pool) == 24);

    // Empty pool -> 0 kept, 0 leaves.
    EXPECT("budget: empty pool keeps nothing",
           GroupCandidatesWithinLeafBudget({}, 1000) == 0);
    EXPECT("leafcount: empty pool is 0", GroupSessionLeafCount({}) == 0);

    // Whole pool fits under a generous budget.
    EXPECT("budget: whole pool fits", GroupCandidatesWithinLeafBudget(pool, 1000) == 3);

    // A tight budget keeps the LEADING candidates (scan order) up to the cap: the
    // first (6) fits under 10, adding the second (8 -> 14) would exceed it, so 1 kept.
    EXPECT("budget: trims the tail at the leaf cap",
           GroupCandidatesWithinLeafBudget(pool, 10) == 1);
    // Exactly the first two (6 + 8 = 14) at a budget of 14.
    EXPECT("budget: boundary keeps as many as fit", GroupCandidatesWithinLeafBudget(pool, 14) == 2);

    // Never drop the whole scan on the backstop: a single over-budget candidate is
    // still kept (it is itself bounded by slots x perSlotCap).
    std::vector<GroupCandidate> oneBig = { candWith(4, 4096) };  // 16384 leaves
    EXPECT("budget: one over-budget candidate is still kept",
           GroupCandidatesWithinLeafBudget(oneBig, 100) == 1);
}

// The per-slot cap verdict has to SURVIVE Begin.
//
// Orden::MatchGroup reports truncation (Test_Orden_PerSlotCap above). Kept only as a
// LOG_WARN inside ScanForValueGroup, with no wire key, no DTO could carry it and the UI
// would present a capped witness list as the complete set of matching fields. Refine
// cannot recompute it — it prunes the stored pool and never calls the matcher again —
// and query is a pure window, so the
// verdict has to be carried on the SESSION or it is lost after the first response.
//
// NEGATIVE CONTROL: drop the two assignments from GroupSessionManager::Begin and both
// EXPECTs below fail with the default-constructed false/0.
static void Test_Radar_GroupSessionCarriesPerSlotCap() {
    using namespace Radar;
    auto& mgr = GroupSessionManager::Instance();

    std::vector<GroupCandidate> pool(1);
    pool[0].slotMatches.resize(2);
    for (auto& sl : pool[0].slotMatches) sl.resize(1);

    const uint64_t owner = 0xA1;   // this test's connection
    uint64_t hitId = mgr.Begin(owner, {}, pool, {}, {}, /*perSlotCapHit=*/true, /*perSlotCap=*/256);
    bool sawHit = false; int sawCap = -1;
    EXPECT("session: the capped session is retrievable",
           mgr.WithSession(owner, hitId, [&](const GroupSession& s) {
               sawHit = s.perSlotCapHit; sawCap = s.perSlotCap;
           }));
    EXPECT("session: a Begin-time cap hit survives into the session", sawHit);
    EXPECT("session: and so does the EFFECTIVE cap the DLL clamped to", sawCap == 256);

    // Control: an uncapped scan must not report one, or every session would warn.
    uint64_t cleanId = mgr.Begin(owner, {}, pool, {}, {}, /*perSlotCapHit=*/false, /*perSlotCap=*/256);
    bool cleanHit = true;
    mgr.WithSession(owner, cleanId, [&](const GroupSession& s) { cleanHit = s.perSlotCapHit; });
    EXPECT("session: an uncapped scan reports no truncation", !cleanHit);

    mgr.End(owner, hitId);
    mgr.End(owner, cleanId);
}

// [PIPE-PER-PROCESS-2026-11-06] A scan session is the connection's that began it.
static void Test_Radar_SessionsAreTheirConnections() {
    using namespace Radar;
    const uint64_t A = 0xA101, B = 0xA102;   // two connections, unique to this test
    {
        auto& mgr = SessionManager::Instance();
        const uint64_t sid = mgr.Begin(A, DataType::Int32, std::vector<Candidate>(2), {}, {});
        bool called = false;
        EXPECT("value: another connection cannot view it",
               !mgr.ViewWith(B, sid, [&](const Session&) { called = true; }) && !called);
        EXPECT("value: ...nor refine it", !mgr.RefineWith(B, sid, [&](Session&) { called = true; }) && !called);
        EXPECT("value: ...nor query it",
               !mgr.QueryWith(B, sid, "", SortKey::ScanOrder, false, {},
                              [&](const Session&, const std::vector<uint32_t>&) { called = true; }) && !called);
        EXPECT("value: ...nor end it", !mgr.End(B, sid));
        EXPECT("value: its owner still can", mgr.ViewWith(A, sid, [](const Session&) {}));
        const uint64_t sidB = mgr.Begin(B, DataType::Int32, std::vector<Candidate>(1), {}, {});
        EXPECT("value: DropOwner drops the owner's sessions and says how many", mgr.DropOwner(A) == 1);
        EXPECT("value: ...and only the owner's",
               !mgr.ViewWith(A, sid, [](const Session&) {}) && mgr.ViewWith(B, sidB, [](const Session&) {}));
        mgr.DropOwner(B);

        std::vector<uint64_t> ids;
        for (size_t i = 0; i <= kMaxSessionsPerOwner; ++i)
            ids.push_back(mgr.Begin(A, DataType::Int32, std::vector<Candidate>(1), {}, {}));
        const uint64_t other = mgr.Begin(B, DataType::Int32, std::vector<Candidate>(1), {}, {});
        EXPECT("value: one Begin past the cap drops the owner's least recently used",
               !mgr.ViewWith(A, ids.front(), [](const Session&) {}) && mgr.ViewWith(A, ids.back(), [](const Session&) {}));
        EXPECT("value: ...leaving the cap", mgr.DropOwner(A) == kMaxSessionsPerOwner);
        EXPECT("value: ...and another owner's untouched", mgr.ViewWith(B, other, [](const Session&) {}));
        mgr.DropOwner(B);
    }
    {
        auto& mgr = GroupSessionManager::Instance();
        const uint64_t sid = mgr.Begin(A, {}, std::vector<GroupCandidate>(1), {}, {}, false, 256);
        bool called = false;
        EXPECT("group: another connection cannot read it",
               !mgr.WithSession(B, sid, [&](const GroupSession&) { called = true; }) && !called);
        EXPECT("group: ...nor refine it", !mgr.RefineWith(B, sid, [&](GroupSession&) { called = true; }) && !called);
        EXPECT("group: ...nor query it",
               !mgr.QueryWith(B, sid, "", SortKey::ScanOrder, false, {},
                              [&](const GroupSession&, const std::vector<uint32_t>&) { called = true; }) && !called);
        EXPECT("group: ...nor end it", !mgr.End(B, sid));
        EXPECT("group: its owner still can", mgr.WithSession(A, sid, [](const GroupSession&) {}));
        EXPECT("group: DropOwner drops the owner's sessions", mgr.DropOwner(A) == 1);
        EXPECT("group: ...so its id is gone", !mgr.WithSession(A, sid, [](const GroupSession&) {}));
    }
}

// [PIPE-PER-PROCESS-2026-11-06] The idle sweep reaps only the sweeping owner's sessions -- with the clock passed
// in, so the idle case is testable.
static void Test_Radar_IdleSweepIsPerOwner() {
    using namespace Radar;
    using clock = std::chrono::steady_clock;
    const uint64_t A = 0xA201, B = 0xA202;
    const clock::time_point t0 = clock::now();
    const auto expiry = std::chrono::duration_cast<clock::duration>(kScanSessionIdleExpiry);
    const auto later = t0 + expiry + std::chrono::seconds(1);
    std::unordered_map<uint64_t, std::unique_ptr<Session>> m;
    auto add = [&](uint64_t id, uint64_t owner, clock::time_point used) {
        auto s = std::make_unique<Session>();
        s->id = id; s->owner = owner; s->lastUse = used;
        m.emplace(id, std::move(s));
    };
    add(1, A, t0);       // A's, idle
    add(2, B, t0);       // B's, idle
    add(3, A, later);    // A's, just used (the refined one)
    EXPECT("another owner's activity reaps only its own idle session", ReapIdleOwned(m, B, later, expiry) == 1);
    EXPECT("...so A's idle session survives B's sweep (A is still connected)", m.count(1) == 1 && m.count(2) == 0);
    EXPECT("A's own activity reaps A's idle session", ReapIdleOwned(m, A, later, expiry) == 1 && m.count(1) == 0);
    EXPECT("...and never the one just used", m.count(3) == 1);

    std::unordered_map<uint64_t, std::unique_ptr<GroupSession>> g;
    for (uint64_t id = 10; id < 14; ++id) {
        auto s = std::make_unique<GroupSession>();
        s->id = id; s->owner = (id == 13) ? B : A; s->lastUse = t0;   // 10..12 A's, tied on time; 13 B's
        g.emplace(id, std::move(s));
    }
    EXPECT("the cap makes room by dropping the owner's oldest (lower id on a tie)",
           EvictOwnedBeyond(g, A, 3) == 1 && g.count(10) == 0 && g.count(11) == 1 && g.count(12) == 1);
    EXPECT("...and never another owner's", g.count(13) == 1);
    EXPECT("under the cap nothing goes", EvictOwnedBeyond(g, A, 3) == 0);
}

// The grid must order by the leaf the ROW SHOWS.
//
// Fern renders slotMatches[0][picks[0]] from PickGroupWitnessAssignment, so
// BuildGroupOrderedView's Value/Offset/ClassName keys must read that leaf, not
// slotMatches[0][0], the first leaf the scan happened to keep. With per_slot_cap at 256 a
// slot routinely keeps dozens, so keyed on [0], "sort by Value" would produce an order
// with no visible relationship to the Value column.
//
// The fixture is built so the two disagree: in each candidate the leaf at index 0 is
// deliberately ranked in the OPPOSITE order to the leaf the witness picker chooses, so a
// view still keyed on [0] returns the reverse of the expected order rather than
// coincidentally agreeing.
static void Test_Radar_GroupSortUsesTheDisplayedLeaf() {
    using namespace Radar;

    auto desc = [](const char* field, const char* cls) {
        FieldDescriptor d;
        d.className = cls;
        d.definingClassName = cls;   // own-class => the picker's preferred tier
        d.fieldName = field;
        d.fieldType = "IntProperty";
        return d;
    };
    std::vector<FieldDescriptor> descs = {
        desc("Bookkeeping", "Actor"),        // 0 — inherited noise, value 0
        desc("Health",      "BP_Enemy_C"),   // 1
        desc("Health",      "BP_Boss_C"),    // 2
    };
    descs[0].definingClassName = "Actor";
    descs[0].className         = "BP_Enemy_C";   // inherited => second tier for the picker

    auto leaf = [](uint32_t descIdx, int32_t offset, int32_t value) {
        GroupSlotMatch m;
        m.descriptorIdx = descIdx;
        m.leafAddr      = static_cast<uintptr_t>(offset);
        m.offset        = offset;
        std::memcpy(m.prevValue, &value, sizeof(value));
        return m;
    };

    std::vector<SlotSpec> slots(1);
    slots[0].dt = DataType::Int32;
    slots[0].st = ScanType::Changed;

    std::vector<InstanceRecord> instances(2);
    instances[0].instanceName = "Enemy_0"; instances[0].instanceIndex = 10;
    instances[1].instanceName = "Enemy_1"; instances[1].instanceIndex = 11;

    // Candidate A: leaf[0] is the inherited zero (offset 8), the DISPLAYED leaf is
    // Health=900 at offset 0x200. Candidate B: leaf[0] is the inherited zero too, and
    // its displayed leaf is Health=100 at offset 0x100.
    //
    // Keyed on [0] both candidates tie at value 0 / offset 8 and keep scan order (A, B).
    // Keyed on the DISPLAYED leaf, ascending Value and ascending Offset both put B first.
    std::vector<GroupCandidate> candidates(2);
    candidates[0].instanceIdx = 0;
    candidates[0].slotMatches = { { leaf(0, 8, 0), leaf(1, 0x200, 900) } };
    candidates[1].instanceIdx = 1;
    candidates[1].slotMatches = { { leaf(0, 8, 0), leaf(2, 0x100, 100) } };

    auto view = [&](SortKey k) {
        return BuildGroupOrderedView(candidates, slots, descs, instances,
                                     /*filter=*/"", k, /*sortDesc=*/false, {});
    };

    // Guard the premise: keyed on [0] these tie, so a passing result below cannot be
    // an accident of the fixture already being in the right order.
    auto byScan = view(SortKey::ScanOrder);
    EXPECT("groupsort: fixture starts in scan order A,B",
           byScan.size() == 2 && byScan[0] == 0 && byScan[1] == 1);

    auto byValue = view(SortKey::Value);
    EXPECT("groupsort: Value orders by the DISPLAYED leaf (100 before 900)",
           byValue.size() == 2 && byValue[0] == 1 && byValue[1] == 0);

    auto byOffset = view(SortKey::Offset);
    EXPECT("groupsort: Offset orders by the DISPLAYED leaf (0x100 before 0x200)",
           byOffset.size() == 2 && byOffset[0] == 1 && byOffset[1] == 0);

    // ClassName reads the descriptor of the displayed leaf too: BP_Boss_C < BP_Enemy_C.
    auto byClass = view(SortKey::ClassName);
    EXPECT("groupsort: ClassName reads the DISPLAYED leaf's descriptor",
           byClass.size() == 2 && byClass[0] == 1 && byClass[1] == 0);

    // Descending must be the exact reverse — the flip is applied to the same key.
    auto desc2 = BuildGroupOrderedView(candidates, slots, descs, instances,
                                       "", SortKey::Value, /*sortDesc=*/true, {});
    EXPECT("groupsort: descending reverses the same key",
           desc2.size() == 2 && desc2[0] == 0 && desc2[1] == 1);

    // A slot that kept nothing must not index anything: keys fall back to 0/"" and the
    // view still returns every candidate.
    std::vector<GroupCandidate> withEmpty(2);
    withEmpty[0].instanceIdx = 0;
    withEmpty[0].slotMatches = { {} };
    withEmpty[1].instanceIdx = 1;
    withEmpty[1].slotMatches = { { leaf(1, 0x100, 100) } };
    auto emptied = BuildGroupOrderedView(withEmpty, slots, descs, instances,
                                         "", SortKey::Value, false, {});
    EXPECT("groupsort: an empty slot is survivable and drops nobody", emptied.size() == 2);
}

// Group-scan server-side class filter: exclude skip + histogram bucket on the
// candidate's OBJECT-level class (first non-empty slot's match), including the
// defensive case where slot 0 is empty so the class comes from a later slot.
static void Test_GroupScan_ExcludeAndHistogram() {
    using namespace Radar;

    std::vector<FieldDescriptor> descs(2);
    descs[0].className = "BP_Enemy_C";
    descs[0].fieldName = "HP"; descs[0].fieldType = "IntProperty";
    descs[1].className = "WidgetBlueprintGeneratedClass";
    descs[1].fieldName = "Opacity"; descs[1].fieldType = "FloatProperty";

    std::vector<InstanceRecord> insts(3);
    for (int i = 0; i < 3; ++i) {
        insts[i].instanceAddr  = 0x1000 + (uintptr_t)i * 0x100;
        insts[i].instanceIndex = i;
        insts[i].instanceName  = "Obj_" + std::to_string(i);
    }

    // Two slots (invariant: slotMatches.size() == slots.size()).
    std::vector<SlotSpec> slots(2);
    slots[0].dt = DataType::Int32;
    slots[1].dt = DataType::Int32;

    auto sm = [](uint32_t desc) { GroupSlotMatch m; m.descriptorIdx = desc; return m; };
    auto mk = [&](uint32_t inst, bool emptyLeadingSlot, uint32_t classDesc) {
        GroupCandidate gc; gc.instanceIdx = inst;
        if (emptyLeadingSlot) {
            gc.slotMatches.push_back({});            // slot 0 empty (defensive)
            gc.slotMatches.push_back({ sm(classDesc) });  // class resolved from slot 1
        } else {
            gc.slotMatches.push_back({ sm(classDesc) });
            gc.slotMatches.push_back({ sm(classDesc) });
        }
        return gc;
    };
    std::vector<GroupCandidate> cands = {
        mk(0, false, 0),  // c0: BP_Enemy_C
        mk(1, false, 1),  // c1: WidgetBlueprintGeneratedClass
        mk(2, true,  0),  // c2: BP_Enemy_C via the 2nd slot (empty leading slot)
    };

    // Histogram buckets on object-level class: Enemy=2 (c0,c2), Widget=1 (c1).
    auto h = BuildGroupClassHistogram(cands, descs);
    EXPECT("group histogram Enemy(2) then Widget(1)",
           h.size() == 2 && h[0].first == "BP_Enemy_C" && h[0].second == 2
           && h[1].first == "WidgetBlueprintGeneratedClass" && h[1].second == 1);

    // Exclude the widget class -> drops only c1.
    std::unordered_set<std::string> exclW = { "WidgetBlueprintGeneratedClass" };
    auto vW = BuildGroupOrderedView(cands, slots, descs, insts, "", SortKey::ScanOrder, false, exclW);
    EXPECT("group exclude Widget drops c1", vW.size() == 2 && vW[0] == 0 && vW[1] == 2);

    // Exclude the enemy class -> drops c0 AND c2 (incl. the empty-leading-slot one).
    std::unordered_set<std::string> exclE = { "BP_Enemy_C" };
    auto vE = BuildGroupOrderedView(cands, slots, descs, insts, "", SortKey::ScanOrder, false, exclE);
    EXPECT("group exclude Enemy drops c0,c2", vE.size() == 1 && vE[0] == 1);

    // Empty exclude keeps all three.
    auto vAll = BuildGroupOrderedView(cands, slots, descs, insts, "", SortKey::ScanOrder, false, {});
    EXPECT("group empty exclude keeps all", vAll.size() == 3);

    // [GROUP-DEEP-INDEX-TWICE] A deep leaf's descriptor holds its array path with the "[]" placeholder and the slot
    // match holds the index, so the filter must match what the row SHOWS (FieldDisplayName), as the single-value
    // filter does -- the raw name "Leaves[]" never contains "Leaves[26]".
    {
        std::vector<FieldDescriptor> dd(1);
        dd[0].className = "DumperTestActor"; dd[0].definingClassName = "DumperTestActor";
        dd[0].fieldName = "Deep_Buckets[29].Subs[29].Leaves[]"; dd[0].fieldType = "FloatProperty";
        std::vector<SlotSpec> one(1); one[0].dt = DataType::Float;
        GroupSlotMatch m; m.descriptorIdx = 0; m.elementIndex = 26;
        GroupCandidate gc; gc.instanceIdx = 0; gc.slotMatches = { { m } };
        std::vector<GroupCandidate> cs = { gc };
        auto hit  = BuildGroupOrderedView(cs, one, dd, insts, "Leaves[26]", SortKey::ScanOrder, false, {});
        auto miss = BuildGroupOrderedView(cs, one, dd, insts, "Leaves[27]", SortKey::ScanOrder, false, {});
        EXPECT("* GROUP-DEEP-INDEX-TWICE: the group filter matches the displayed element index", hit.size() == 1);
        EXPECT("control: another index does not match", miss.empty());
    }
}

// Scaling smoke for the server-side ordered view. The cap ceiling is 1,000,000
// because the UI windows server-side; confirm a full filter + sort over a set
// that size stays well under a second (it runs on every filter/sort change,
// debounced 250ms in the UI).
static void Test_ValueScan_OrderedViewScale() {
    using namespace Radar;
    const int N = 1'000'000;

    std::vector<FieldDescriptor> descs(10);
    for (int i = 0; i < 10; ++i) {
        descs[i].className   = "Class_" + std::to_string(i);
        descs[i].fieldName   = "Field_" + std::to_string(i);
        descs[i].fieldType   = "IntProperty";
        descs[i].fieldOffset = i * 4;
    }
    std::vector<InstanceRecord> insts(1000);
    for (int i = 0; i < 1000; ++i) {
        insts[i].instanceAddr  = 0x10000 + (uintptr_t)i * 0x100;
        insts[i].instanceIndex = i;
        insts[i].instanceName  = "Obj_" + std::to_string(i);
    }
    std::vector<Candidate> cands(N);
    for (int i = 0; i < N; ++i) {
        int32_t v = (int32_t)(((uint32_t)i * 2654435761u) & 0x7FFFFFFF);  // scattered
        std::memcpy(cands[i].prevValue, &v, 4);
        cands[i].addr          = 0x100000 + (uintptr_t)i * 8;
        cands[i].descriptorIdx = (uint32_t)(i % 10);
        cands[i].instanceIdx   = (uint32_t)(i % 1000);
        cands[i].elementIndex  = -1;
    }

    LARGE_INTEGER freq, t0, t1;
    QueryPerformanceFrequency(&freq);

    QueryPerformanceCounter(&t0);
    auto sorted = BuildOrderedView(cands, descs, insts, DataType::Int32, "", SortKey::Value, false);
    QueryPerformanceCounter(&t1);
    double sortMs = (double)(t1.QuadPart - t0.QuadPart) * 1000.0 / freq.QuadPart;
    std::printf("  [bench] BuildOrderedView sort-by-value %d candidates: %.1f ms\n", N, sortMs);
    EXPECT("scale: sort retains all", sorted.size() == (size_t)N);
    bool asc = true;
    for (size_t i = 1; i < sorted.size(); i += 40000) {
        if (DecodeNumericToDouble(DataType::Int32, cands[sorted[i - 1]].prevValue) >
            DecodeNumericToDouble(DataType::Int32, cands[sorted[i]].prevValue)) { asc = false; break; }
    }
    EXPECT("scale: sorted ascending", asc);

    QueryPerformanceCounter(&t0);
    auto filtered = BuildOrderedView(cands, descs, insts, DataType::Int32, "class_3", SortKey::ScanOrder, false);
    QueryPerformanceCounter(&t1);
    double filtMs = (double)(t1.QuadPart - t0.QuadPart) * 1000.0 / freq.QuadPart;
    std::printf("  [bench] BuildOrderedView filter 'class_3' over %d: %.1f ms -> %zu rows\n",
                N, filtMs, filtered.size());
    EXPECT("scale: filter 'class_3' = N/10", filtered.size() == (size_t)(N / 10));

    // Generous bounds catch an O(n^2) regression; the printed numbers are far
    // lower. The filter is allocation-heavier than the sort (lowercases each
    // displayed column) — if it ever creeps past this, the answer is an
    // incremental/top-k path.
#ifdef __SANITIZE_ADDRESS__
    // [CPP-HARDENING-2026-11-14] AddressSanitizer slows the allocation-heavy filter about 20x. An O(n^2) regression
    // at this N would still take hours, so the wider bound keeps catching it.
    constexpr double kScaleBoundMs = 60000.0;
#else
    constexpr double kScaleBoundMs = 5000.0;
#endif
    EXPECT("scale: sort within the bound",   sortMs < kScaleBoundMs);
    EXPECT("scale: filter within the bound", filtMs < kScaleBoundMs);
}

// Macht::IsRipRelativeModRM — the x64 `[rip+disp32]` ModR/M test.
//
// A decode that checks `(b & 0x07) == 0x05` alone omits the mod=00 half, so ordinary
// RBP/R13 addressing decodes as RIP-relative and the int32 read at instr+3 is a disp8 plus
// the NEXT instruction's bytes. The bytes below are real encodings, and the REJECT cases
// are exactly the ones an r/m-only check lets through — a test that only asserts the
// accept case would pass against an r/m-only check too.
static void Test_Macht_IsRipRelativeModRM() {
    // ACCEPT — mod=00, r/m=101. reg field (bits 5:3) is the destination and must not matter.
    EXPECT("48 8D 0D  lea rcx,[rip+d32]  modrm=0x0D", Macht::IsRipRelativeModRM(0x0D));
    EXPECT("48 8B 05  mov rax,[rip+d32]  modrm=0x05", Macht::IsRipRelativeModRM(0x05));
    EXPECT("4C 8B 25  mov r12,[rip+d32]  modrm=0x25", Macht::IsRipRelativeModRM(0x25));
    EXPECT("reg=111 still accepted        modrm=0x3D", Macht::IsRipRelativeModRM(0x3D));

    // REJECT — r/m=101 but mod!=00. These are the cases an r/m-only check gets wrong.
    EXPECT("48 8B 4D F8  mov rcx,[rbp-8]   mod=01", !Macht::IsRipRelativeModRM(0x4D));
    EXPECT("48 8D 45 20  lea rax,[rbp+20]  mod=01", !Macht::IsRipRelativeModRM(0x45));
    EXPECT("mov rcx,[rbp+disp32]           mod=10", !Macht::IsRipRelativeModRM(0x8D));
    EXPECT("48 8B C5  mov rax,rbp (reg dir) mod=11", !Macht::IsRipRelativeModRM(0xC5));
    EXPECT("mod=11 r/m=101 high reg        modrm=0xFD", !Macht::IsRipRelativeModRM(0xFD));

    // REJECT — mod=00 but r/m!=101 (never RIP-relative).
    EXPECT("mod=00 r/m=100 -> SIB, [rsp+X] modrm=0x04", !Macht::IsRipRelativeModRM(0x04));
    EXPECT("mod=00 r/m=000 -> [rax]        modrm=0x00", !Macht::IsRipRelativeModRM(0x00));
    EXPECT("mod=00 r/m=011 -> [rbx]        modrm=0x03", !Macht::IsRipRelativeModRM(0x03));

    // Exhaustive: exactly 8 of the 256 ModR/M bytes are RIP-relative — mod=00, r/m=101,
    // reg free across its 8 values. A count pins the predicate against any future rewrite
    // far better than the hand-picked cases above.
    int n = 0;
    for (int b = 0; b < 256; ++b)
        if (Macht::IsRipRelativeModRM(static_cast<uint8_t>(b))) ++n;
    EXPECT("exactly 8/256 ModR/M bytes are RIP-relative", n == 8);
}

// TSet / TMap sparse-container element geometry. ComputeSetElementStride
// accounts for the TSetElement hash overhead (HashNextId + HashIndex, value
// aligned to 4); ComputeMapValueOffset aligns the TPair value to its natural
// alignment. These drive the slot addresses the container scan reads, so lock
// the math the Address Finder + Value Search both depend on.
static void Test_ValueScan_SparseContainerGeometry() {
    // TSetElement<T> = { T value; int32 HashNextId; int32 HashIndex; }, with
    // value padded up to 4-byte alignment before the two hash ints (+8).
    EXPECT("Set<int32> stride = 4 + 8",        Macht::ComputeSetElementStride(4)  == 12);
    EXPECT("Set<int64> stride = 8 + 8",        Macht::ComputeSetElementStride(8)  == 16);
    EXPECT("Set<uint8> stride pads to 4 + 8",  Macht::ComputeSetElementStride(1)  == 12);
    EXPECT("Set<3-byte> stride pads to 4 + 8", Macht::ComputeSetElementStride(3)  == 12);
    EXPECT("Set<FVector 12> stride = 12 + 8",  Macht::ComputeSetElementStride(12) == 20);

    // TPair<K,V> value offset = K size aligned up to V's natural alignment
    // (guessed from V size: >=8 -> 8, >=4 -> 4, >=2 -> 2, else 1).
    EXPECT("Map<int32,int32> value at +4",    Macht::ComputeMapValueOffset(4, 4)  == 4);
    EXPECT("Map<uint8,int32> value aligns +4", Macht::ComputeMapValueOffset(1, 4) == 4);
    EXPECT("Map<uint8,struct80> value at +8",  Macht::ComputeMapValueOffset(1, 80) == 8);
    EXPECT("Map<int32,uint8> value at +4",     Macht::ComputeMapValueOffset(4, 1) == 4);
    EXPECT("Map<int64,int64> value at +8",     Macht::ComputeMapValueOffset(8, 8) == 8);

    // Explicit value alignment overrides the size guess — REQUIRED for FName
    // (8 bytes but 4-aligned) and FWeakObjectPtr. Map<Enum, FName>: value at +4,
    // NOT +8 (the size guess would corrupt every element). Align comes from
    // Scharf::RequiredAlignment("NameProperty", 8, false) == 4.
    EXPECT("Map<uint8,FName> value at +4 (align 4)",  Macht::ComputeMapValueOffset(1, 8, 4) == 4);
    EXPECT("Map<uint8,FName> WOULD be +8 w/o align",  Macht::ComputeMapValueOffset(1, 8)    == 8);
    EXPECT("Map<uint8,ptr> value at +8 (align 8)",    Macht::ComputeMapValueOffset(1, 8, 8) == 8);

    // ---- the COMPOSITE recipe, not the two halves ----
    // Real stride = Align(Align(unpaddedPair, alignof(TPair)) + 8, alignof(TPair)),
    // where alignof(TPair) == max(alignof(Key), alignof(Value)). Every case above
    // happens to land on a multiple of 8, so testing the two helpers separately
    // cannot catch a wrong composition; these cases do not land on one.
    EXPECT("SanitizeAlign rejects 0",          Macht::SanitizeAlign(0)  == 0);
    EXPECT("SanitizeAlign rejects negative",   Macht::SanitizeAlign(-8) == 0);
    EXPECT("SanitizeAlign rejects non-pow2",   Macht::SanitizeAlign(12) == 0);
    EXPECT("SanitizeAlign rejects > 32",       Macht::SanitizeAlign(64) == 0);
    EXPECT("SanitizeAlign accepts 8",          Macht::SanitizeAlign(8)  == 8);

    // TMap<AActor*,float>: key 8/align 8, value 4/align 4 -> pairAlign 8.
    // Unpadded pair 12; the one-arg form returned 20, the engine strides 24.
    EXPECT("Map<ptr,float> value at +8",
           Macht::ComputeMapValueOffset(8, 4, 4) == 8);
    EXPECT("Map<ptr,float> stride 24 (one-arg form gave 20)",
           Macht::ComputeSetElementStride(8 + 4, 8) == 24);
    EXPECT("Map<ptr,float> one-arg form is still 20",
           Macht::ComputeSetElementStride(8 + 4) == 20);

    // TMap<FString,int32>: unpadded pair 20 -> 32, not 28.
    EXPECT("Map<FString,int32> stride 32",
           Macht::ComputeSetElementStride(16 + 4, 8) == 32);
    // TMap<UObject*,uint8>: unpadded pair 9 -> 24, not 20.
    EXPECT("Map<ptr,uint8> stride 24",
           Macht::ComputeSetElementStride(8 + 1, 8) == 24);

    // ---- struct values must use MinAlignment, not a size guess ----
    // TMap<int32,FVector>: FVector is 12 bytes but 4-ALIGNED, so the value really
    // sits at +4 and the pair is 16. The size guess ("8 or more => align 8") puts it
    // at +8 with a stride of 28, so even element 0 would display a wrong vector.
    EXPECT("Map<int32,FVector> value at +4 with real align",
           Macht::ComputeMapValueOffset(4, 12, 4) == 4);
    EXPECT("Map<int32,FVector> stride 24 with real align",
           Macht::ComputeSetElementStride(4 + 12, 4) == 24);
    EXPECT("Map<int32,FVector> size guess WOULD give +8",
           Macht::ComputeMapValueOffset(4, 12) == 8);
    // TMap<int32,FGuid>: 16 bytes, 4-aligned -> value at +4, pair 20, stride 28.
    EXPECT("Map<int32,FGuid> value at +4 with real align",
           Macht::ComputeMapValueOffset(4, 16, 4) == 4);
    EXPECT("Map<int32,FGuid> stride 28 with real align",
           Macht::ComputeSetElementStride(4 + 16, 4) == 28);

    // ---- Regression guard: every PDB-verified geometry in the tree still holds ----
    // Everspace 2 UE 5.4, FSparseDelegateStorage::SparseDelegates (Aura.cpp).
    EXPECT("ES2 outer TSetElement stride 0x60",
           Macht::ComputeSetElementStride(8 + 0x50, 8) == 0x60);
    EXPECT("ES2 inner Map<FName,TSharedPtr> stride 0x20 (non-CPN)",
           Macht::ComputeSetElementStride(Macht::ComputeMapValueOffset(8, 16, 8) + 16, 8) == 0x20);
    EXPECT("ES2 inner Map<FName,TSharedPtr> stride 0x28 (CPN)",
           Macht::ComputeSetElementStride(Macht::ComputeMapValueOffset(16, 16, 8) + 16, 8) == 0x28);
    // UDataTable RowMap TMap<FName, uint8*> — both CPN states.
    EXPECT("DataTable RowMap stride 24 (non-CPN)",
           Macht::ComputeSetElementStride(0x08 + 8, 8) == 24);
    EXPECT("DataTable RowMap stride 32 (CPN)",
           Macht::ComputeSetElementStride(0x10 + 8, 8) == 32);
    // TSet<T> keeps the default align of 4 (elemSize is already a multiple of
    // alignof(T), so it is correct there).
    EXPECT("Set<FVector 12> unchanged at 20",  Macht::ComputeSetElementStride(12) == 20);
    EXPECT("Set<ptr 8> align 8 == align 4",
           Macht::ComputeSetElementStride(8, 8) == Macht::ComputeSetElementStride(8));
    EXPECT("Scharf NameProperty(8) align = 4",        Scharf::RequiredAlignment("NameProperty", 8, false) == 4);
    EXPECT("Scharf WeakObjectProperty align = 4",     Scharf::RequiredAlignment("WeakObjectProperty", 8, false) == 4);
    // [DELEGATE-PAD-ALIGN] A checked build's standalone FScriptDelegate leads with the 8-aligned std::atomic<uint64>
    // access detector, so it is alignof 8 (24, or 32 with a 12-byte FName); unpadded it is the weak pair and an FName,
    // alignof 4 (12 / 16 / 20). A TMap<int32, FMyDelegate> value sits at +8 on a checked build, not +4.
    EXPECT("Scharf DelegateProperty(16) align = 4",       Scharf::RequiredAlignment("DelegateProperty", 16, false) == 4);
    EXPECT("Scharf DelegateProperty(20, CPN) align = 4",  Scharf::RequiredAlignment("DelegateProperty", 20, true) == 4);
    EXPECT("Scharf DelegateProperty(24, checked) align = 8", Scharf::RequiredAlignment("DelegateProperty", 24, false) == 8);
    EXPECT("Scharf DelegateProperty(32, CPN checked) align = 8",
           Scharf::RequiredAlignment("DelegateProperty", 32, true) == 8);
    // Both multicast spellings are a TArray header (a pointer first): the UE4 one and the UE 4.23+ inline one, which a
    // substring search for the UE4 spelling does not match.
    EXPECT("Scharf MulticastInlineDelegateProperty align = 8",
           Scharf::RequiredAlignment("MulticastInlineDelegateProperty", 16, false) == 8);
    EXPECT("Scharf MulticastDelegateProperty (UE4) align = 8",
           Scharf::RequiredAlignment("MulticastDelegateProperty", 16, false) == 8);
    EXPECT("Scharf MulticastSparseDelegateProperty align = 1",
           Scharf::RequiredAlignment("MulticastSparseDelegateProperty", 1, false) == 1);
    // [UE4-ASSETPTR-PROPS] FAssetPtr, 4.11-4.17's soft pointer, ends in an FString, so it is 8-aligned (UE415_Flyinh's
    // PDB: 0x20, with 4 bytes of padding after TagAtLastTest). 0 ("not validated") left a TMap<TAssetPtr, int32>'s
    // pair aligned by its int32 -- the stride GetMapPairLayout derives, rebuilt here, came out 0x2C, not 0x30.
    EXPECT("Scharf AssetObjectProperty align = 8",    Scharf::RequiredAlignment("AssetObjectProperty", 0x20, false) == 8);
    EXPECT("Scharf AssetClassProperty align = 8",     Scharf::RequiredAlignment("AssetClassProperty", 0x20, false) == 8);
    {
        const int32_t keyAlign = Scharf::RequiredAlignment("AssetObjectProperty", 0x20, false);
        const int32_t valAlign = Scharf::RequiredAlignment("IntProperty", 4, false);
        const int32_t pairSize = Macht::ComputeMapValueOffset(0x20, 4, valAlign) + 4;
        EXPECT("TMap<TAssetPtr, int32>: pair stride 0x30",
               Macht::ComputeSetElementStride(pairSize, keyAlign > valAlign ? keyAlign : valAlign) == 0x30);
    }
}

// ----- main ------------------------------------------------------------------

// Snapshot field selection: pick numeric scalar fields by scope,
// preserving original field indices and resolving each to its concrete width.
static void Test_ValueScan_SelectSnapshotNumericFields() {
    using DT = Radar::DataType;
    // Mixed class layout (field order matters — indices must be preserved).
    const std::vector<std::string> fields = {
        "FloatProperty",   // 0  -> captured (Float) in both scopes
        "BoolProperty",    // 1  -> never (bool excluded)
        "IntProperty",     // 2  -> captured (Int32) in both
        "StrProperty",     // 3  -> never (non-numeric)
        "Int8Property",    // 4  -> NumericAll only (Int8)
        "ByteProperty",    // 5  -> NumericAll only (UInt8)
        "StructProperty",  // 6  -> never
        "Int16Property",   // 7  -> captured (Int16) in both
        "DoubleProperty",  // 8  -> captured (Double) in both
    };

    auto noByte = Radar::SelectSnapshotNumericFields(fields, DT::NumericNoByte);
    EXPECT("NoByte picks 4 fields", noByte.size() == 4);
    if (noByte.size() == 4) {
        EXPECT("NoByte[0] = field 0 Float",  noByte[0].fieldIndex == 0 && noByte[0].dt == DT::Float);
        EXPECT("NoByte[1] = field 2 Int32",  noByte[1].fieldIndex == 2 && noByte[1].dt == DT::Int32);
        EXPECT("NoByte[2] = field 7 Int16",  noByte[2].fieldIndex == 7 && noByte[2].dt == DT::Int16);
        EXPECT("NoByte[3] = field 8 Double", noByte[3].fieldIndex == 8 && noByte[3].dt == DT::Double);
    }

    auto all = Radar::SelectSnapshotNumericFields(fields, DT::NumericAll);
    EXPECT("All picks 6 fields", all.size() == 6);
    if (all.size() == 6) {
        EXPECT("All includes field 4 Int8",  all[2].fieldIndex == 4 && all[2].dt == DT::Int8);
        EXPECT("All includes field 5 UInt8", all[3].fieldIndex == 5 && all[3].dt == DT::UInt8);
    }

    // Non-meta scope captures nothing (snapshot only runs with meta types).
    auto none = Radar::SelectSnapshotNumericFields(fields, DT::Int32);
    EXPECT("Int32 scope captures nothing", none.empty());

    // Empty input is fine.
    auto empty = Radar::SelectSnapshotNumericFields({}, DT::NumericNoByte);
    EXPECT("empty field list -> empty picks", empty.empty());

    // Every captured field must have a non-zero fixed width (SizeOf invariant).
    for (const auto& p : all) {
        EXPECT("captured dt has 1..8 byte width",
               Radar::SizeOf(p.dt) >= 1 && Radar::SizeOf(p.dt) <= 8);
    }
}

// Struct-array inner-key selection.
static void Test_ValueScan_SelectArrayInnerKey() {
    // FCargoSlot { FName ItemID; int32 Quantity; } -> key = ItemID (index 0).
    EXPECT("FName ItemID is the key",
        Radar::SelectArrayInnerKey({"NameProperty", "IntProperty"}, {"ItemID", "Quantity"}) == 0);
    // A plain (keyword-less) FName still beats an integer.
    EXPECT("plain FName beats int",
        Radar::SelectArrayInnerKey({"IntProperty", "NameProperty"}, {"Count", "Slot"}) == 1);
    // No FName -> first integer field.
    EXPECT("first int when no FName",
        Radar::SelectArrayInnerKey({"FloatProperty", "IntProperty", "Int64Property"}, {"X", "Qty", "Big"}) == 1);
    // A keyworded FName is preferred over an earlier plain FName.
    EXPECT("keyworded FName preferred",
        Radar::SelectArrayInnerKey({"NameProperty", "NameProperty"}, {"Display", "RowName"}) == 1);
    // Neither FName nor integer -> -1 (caller uses the element index).
    EXPECT("no key field -> -1",
        Radar::SelectArrayInnerKey({"FloatProperty", "BoolProperty"}, {"X", "Flag"}) == -1);
}

// ----- Denken: native x64 disassembly (Path 2) -------------------------------
//
// Hand-assembled x64 byte buffers exercise the decoder core through a buffer-
// backed MemReader (no live process). The encodings below are standard MS x64;
// `this` is assumed in RCX at entry (Denken's seed), matching the UE exec-thunk
// signature Func(UObject* Context, FFrame&, void*).

namespace {

struct DenkenRegion { uintptr_t base; std::vector<uint8_t> bytes; };

static Denken::MemReader MakeReader(const std::vector<DenkenRegion>* regions) {
    return [regions](uintptr_t addr, uint8_t* out, size_t maxLen) -> size_t {
        for (const auto& r : *regions) {
            if (addr >= r.base && addr < r.base + r.bytes.size()) {
                size_t avail = r.base + r.bytes.size() - addr;
                size_t n = avail < maxLen ? avail : maxLen;
                std::memcpy(out, r.bytes.data() + (addr - r.base), n);
                return n;
            }
        }
        

    return 0;
    };
}

static const Denken::NativeFieldAccess* FindAccess(
    const Denken::NativeAnalysisResult& r, uint32_t off) {
    for (const auto& a : r.accesses) if (a.offset == off) return &a;
    return nullptr;
}

} // namespace

static void Test_Denken_BasicAccesses() {
    // mov [rcx+0x10], eax   89 41 10   write @0x10, base=this -> high-conf
    // mov eax, [rdx+0x20]   8B 42 20   read  @0x20, base=rdx  -> low-conf
    // mov rbx, rcx          48 89 CB   rbx becomes a this-alias
    // mov eax, [rbx+0x08]   8B 43 08   read  @0x08 via alias  -> high-conf
    // ret                   C3
    std::vector<DenkenRegion> regions = {{ 0x140000000ULL, {
        0x89, 0x41, 0x10,
        0x8B, 0x42, 0x20,
        0x48, 0x89, 0xCB,
        0x8B, 0x43, 0x08,
        0xC3,
    }}};
    auto r = Denken::Analyze(0x140000000ULL, MakeReader(&regions));
    EXPECT("basic: ran", r.ok);

    const auto* w10 = FindAccess(r, 0x10);
    EXPECT("basic: @0x10 present",   w10 != nullptr);
    if (w10) {
        EXPECT("basic: @0x10 write",     w10->writeCount == 1);
        EXPECT("basic: @0x10 high-conf", w10->highConfidence);
        EXPECT("basic: @0x10 size 4",    w10->accessSize == 4);
    }
    const auto* r20 = FindAccess(r, 0x20);
    EXPECT("basic: @0x20 present",   r20 != nullptr);
    if (r20) {
        EXPECT("basic: @0x20 read",      r20->writeCount == 0);
        EXPECT("basic: @0x20 low-conf",  !r20->highConfidence);
    }
    const auto* r08 = FindAccess(r, 0x08);
    EXPECT("basic: @0x08 present (alias)", r08 != nullptr);
    if (r08) EXPECT("basic: @0x08 high-conf via rbx alias", r08->highConfidence);
}

static void Test_Denken_KeepsWriteSites() {
    // [DENKEN-WRITE-SITES] Each write's instruction address is kept per offset; reads leave none.
    //   B0+0: mov [rcx+0x10], eax   89 41 10   write
    //   B0+3: mov eax, [rcx+0x18]   8B 41 18   read
    //   B0+6: mov [rcx+0x10], edx   89 51 10   write
    //   B0+9: ret                   C3
    const uintptr_t B0 = 0x140000000ULL;
    std::vector<DenkenRegion> regions = {{ B0, { 0x89, 0x41, 0x10, 0x8B, 0x41, 0x18, 0x89, 0x51, 0x10, 0xC3 } }};
    auto r = Denken::Analyze(B0, MakeReader(&regions));
    const auto* w = FindAccess(r, 0x10);
    EXPECT("* WRITESITES: @0x10 keeps both writes, in decode order",
           w && w->writeSites == std::vector<uintptr_t>({ B0, B0 + 6 }) && !w->writeSitesTruncated);
    const auto* rd = FindAccess(r, 0x18);
    EXPECT("* WRITESITES: a read keeps no site", rd && rd->writeSites.empty());

    // A followed impl writes: the site is the impl's own address, and two calls into it keep it once.
    //   thunk @ B0: mov rbx, rcx ; mov rcx, rbx ; call impl ; mov rcx, rbx ; call impl ; ret
    //   impl  @ B1: mov [rcx+0x20], eax ; ret
    const uintptr_t B1 = 0x140001000ULL;
    const int32_t rel1 = static_cast<int32_t>(B1 - (B0 + 11));
    const int32_t rel2 = static_cast<int32_t>(B1 - (B0 + 19));
    auto le = [](int32_t v) {
        return std::vector<uint8_t>{ static_cast<uint8_t>(v & 0xFF), static_cast<uint8_t>((v >> 8) & 0xFF),
                                     static_cast<uint8_t>((v >> 16) & 0xFF), static_cast<uint8_t>((v >> 24) & 0xFF) };
    };
    std::vector<uint8_t> thunk = { 0x48, 0x89, 0xCB, 0x48, 0x89, 0xD9, 0xE8 };
    for (uint8_t b : le(rel1)) thunk.push_back(b);
    thunk.insert(thunk.end(), { 0x48, 0x89, 0xD9, 0xE8 });
    for (uint8_t b : le(rel2)) thunk.push_back(b);
    thunk.push_back(0xC3);
    std::vector<DenkenRegion> twice = { { B0, thunk }, { B1, { 0x89, 0x41, 0x20, 0xC3 } } };
    auto t = Denken::Analyze(B0, MakeReader(&twice));
    const auto* w20 = FindAccess(t, 0x20);
    EXPECT("WRITESITES setup: the impl was followed twice", t.callsFollowed == 2);
    EXPECT("* WRITESITES: two calls count two writes", w20 && w20->writeCount == 2);
    EXPECT("* WRITESITES: ...and keep the impl's one instruction once",
           w20 && w20->writeSites == std::vector<uintptr_t>({ B1 }));

    // More distinct sites than kMaxWriteSites: the first ones, and the flag.
    std::vector<uint8_t> many;
    for (int i = 0; i < 10; ++i) many.insert(many.end(), { 0x89, 0x41, 0x30 });   // mov [rcx+0x30], eax
    many.push_back(0xC3);
    std::vector<DenkenRegion> manyRegion = { { B0, many } };
    auto m = Denken::Analyze(B0, MakeReader(&manyRegion));
    const auto* w30 = FindAccess(m, 0x30);
    EXPECT("* WRITESITES: ten write sites keep the first kMaxWriteSites",
           w30 && w30->writeCount == 10 && w30->writeSites.size() == Denken::kMaxWriteSites &&
           w30->writeSites.front() == B0 && w30->writeSites.back() == B0 + 3 * (Denken::kMaxWriteSites - 1));
    EXPECT("* WRITESITES: ...and say more were dropped", w30 && w30->writeSitesTruncated);
    EXPECT("* WRITESITES: the body's own writes are through this", w && w->writeSitesViaThis == 2);
    EXPECT("* WRITESITES: ...and so is the followed impl's", w20 && w20->writeSitesViaThis == 1);

    // A write through another base is kept, but after the ones through this, and
    // counted apart -- an exec thunk's FFrame store must not be the site a "high" row offers first.
    //   B0+0: mov [rdx+0x40], eax   89 42 40   write, base not this
    //   B0+3: mov [rcx+0x40], eax   89 41 40   write through this
    //   B0+6: ret                   C3
    std::vector<DenkenRegion> mixed = { { B0, { 0x89, 0x42, 0x40, 0x89, 0x41, 0x40, 0xC3 } } };
    auto x = Denken::Analyze(B0, MakeReader(&mixed));
    const auto* w40 = FindAccess(x, 0x40);
    EXPECT("* DWS-DLL-1: the write through this comes first, the other after",
           w40 && w40->writeSites == std::vector<uintptr_t>({ B0 + 3, B0 }));
    EXPECT("* DWS-DLL-1: ...one of them through this", w40 && w40->writeSitesViaThis == 1);

    // The cap keeps a write through this over the others: eight through rdx, then one through rcx.
    std::vector<uint8_t> crowd;
    for (int i = 0; i < 8; ++i) crowd.insert(crowd.end(), { 0x89, 0x42, 0x48 });   // mov [rdx+0x48], eax
    crowd.insert(crowd.end(), { 0x89, 0x41, 0x48, 0xC3 });                          // mov [rcx+0x48], eax ; ret
    std::vector<DenkenRegion> crowdRegion = { { B0, crowd } };
    auto cr = Denken::Analyze(B0, MakeReader(&crowdRegion));
    const auto* w48 = FindAccess(cr, 0x48);
    EXPECT("* DWS-DLL-1: a full list still takes a write through this, first",
           w48 && w48->writeSites.size() == Denken::kMaxWriteSites && w48->writeSites.front() == B0 + 24 &&
           w48->writeSitesViaThis == 1 && w48->writeSitesTruncated);
}

static void Test_Denken_ExcludesStackAndZeroDisp() {
    // mov eax, [rbp+0x10]   8B 45 10        rbp-relative (local) -> excluded
    // mov eax, [rsp+0x10]   8B 44 24 10     rsp-relative (local) -> excluded
    // mov [rcx+0x04], eax   89 41 04        valid this write     -> recorded
    // ret                   C3
    std::vector<DenkenRegion> regions = {{ 0x140000000ULL, {
        0x8B, 0x45, 0x10,
        0x8B, 0x44, 0x24, 0x10,
        0x89, 0x41, 0x04,
        0xC3,
    }}};
    auto r = Denken::Analyze(0x140000000ULL, MakeReader(&regions));
    EXPECT("stack: ran", r.ok);
    EXPECT("stack: rbp excluded", FindAccess(r, 0x10) == nullptr);
    const auto* a = FindAccess(r, 0x04);
    EXPECT("stack: this write recorded", a != nullptr && a->writeCount == 1 && a->highConfidence);
}

static void Test_Denken_FollowsCallHandoff() {
    // Thunk @ B0: save this, restore to rcx, call impl, ret.
    //   mov rbx, rcx     48 89 CB
    //   mov rcx, rbx     48 89 D9
    //   call rel32       E8 <rel>      (instr at B0+6, next = B0+11)
    //   ret              C3
    // Impl  @ B1: mov [rcx+0x40], eax ; ret  (write @0x40, this in rcx)
    const uintptr_t B0 = 0x140000000ULL;
    const uintptr_t B1 = 0x140001000ULL;
    const int32_t rel = static_cast<int32_t>(B1 - (B0 + 11));
    std::vector<uint8_t> thunk = {
        0x48, 0x89, 0xCB,
        0x48, 0x89, 0xD9,
        0xE8,
        static_cast<uint8_t>(rel & 0xFF),
        static_cast<uint8_t>((rel >> 8) & 0xFF),
        static_cast<uint8_t>((rel >> 16) & 0xFF),
        static_cast<uint8_t>((rel >> 24) & 0xFF),
        0xC3,
    };
    std::vector<DenkenRegion> regions = {
        { B0, thunk },
        { B1, { 0x89, 0x41, 0x40, 0xC3 } },
    };
    auto r = Denken::Analyze(B0, MakeReader(&regions));
    EXPECT("follow: ran", r.ok);
    EXPECT("follow: followed 1 call", r.callsFollowed == 1);
    const auto* a = FindAccess(r, 0x40);
    EXPECT("follow: impl write @0x40 found", a != nullptr);
    if (a) EXPECT("follow: @0x40 high-conf in impl", a->highConfidence && a->writeCount == 1);
}

static void Test_Denken_FollowedImplOutlivesItsAlias() {
    // [W5-DENKEN-DEADGUARD] A "bail to save budget in a followed impl" guard keyed on `callsFollowed == 0` cannot fire:
    // TryFollow counts the follow BEFORE recursing, so that never holds at depth 1. Dropping that term would make a
    // followed impl stop the moment its this-alias dies, and lose everything after it. This pins the behaviour: the
    // impl is decoded to its end.
    // Thunk @ B0 (as FollowsCallHandoff): mov rbx, rcx ; mov rcx, rbx ; call impl ; ret
    // Impl  @ B1: mov ecx, 5    B9 05 00 00 00   the this-alias dies
    //             mov eax, [rdx+0x30]   8B 42 30   a low-confidence read AFTER it
    //             ret                   C3
    const uintptr_t B0 = 0x140000000ULL;
    const uintptr_t B1 = 0x140001000ULL;
    const int32_t rel = static_cast<int32_t>(B1 - (B0 + 11));
    std::vector<uint8_t> thunk = {
        0x48, 0x89, 0xCB,
        0x48, 0x89, 0xD9,
        0xE8,
        static_cast<uint8_t>(rel & 0xFF),
        static_cast<uint8_t>((rel >> 8) & 0xFF),
        static_cast<uint8_t>((rel >> 16) & 0xFF),
        static_cast<uint8_t>((rel >> 24) & 0xFF),
        0xC3,
    };
    std::vector<DenkenRegion> regions = {
        { B0, thunk },
        { B1, { 0xB9, 0x05, 0x00, 0x00, 0x00, 0x8B, 0x42, 0x30, 0xC3 } },
    };
    auto r = Denken::Analyze(B0, MakeReader(&regions));
    EXPECT("deadguard: ran and followed the impl", r.ok && r.callsFollowed == 1);
    const auto* a = FindAccess(r, 0x30);
    EXPECT("DEADGUARD: a followed impl is decoded past the death of its this-alias",
           a != nullptr && !a->highConfidence);
}

static void Test_Denken_DoesNotFollowNonThisCall() {
    // call rel32 with a NON-this rcx (rcx was clobbered by a load) must NOT
    // follow. Sequence: mov rcx, [rdx] (clobbers rcx) ; call impl ; ret.
    //   mov rcx, [rdx]   48 8B 0A
    //   call rel32       E8 <rel>     (instr at B0+3, next = B0+8)
    //   ret              C3
    const uintptr_t B0 = 0x140000000ULL;
    const uintptr_t B1 = 0x140001000ULL;
    const int32_t rel = static_cast<int32_t>(B1 - (B0 + 8));
    std::vector<uint8_t> thunk = {
        0x48, 0x8B, 0x0A,
        0xE8,
        static_cast<uint8_t>(rel & 0xFF),
        static_cast<uint8_t>((rel >> 8) & 0xFF),
        static_cast<uint8_t>((rel >> 16) & 0xFF),
        static_cast<uint8_t>((rel >> 24) & 0xFF),
        0xC3,
    };
    std::vector<DenkenRegion> regions = {
        { B0, thunk },
        { B1, { 0x89, 0x41, 0x40, 0xC3 } },   // would write @0x40 if (wrongly) followed
    };
    auto r = Denken::Analyze(B0, MakeReader(&regions));
    EXPECT("no-follow: ran", r.ok);
    EXPECT("no-follow: did not follow", r.callsFollowed == 0);
    EXPECT("no-follow: impl access not recorded", FindAccess(r, 0x40) == nullptr);
}

static void Test_Denken_TerminatesAndGuards() {
    // Bare ret -> ok, zero accesses, no crash.
    std::vector<DenkenRegion> ret = {{ 0x140000000ULL, { 0xC3 } }};
    auto r0 = Denken::Analyze(0x140000000ULL, MakeReader(&ret));
    EXPECT("guard: bare ret ok", r0.ok && r0.accesses.empty());

    // Unreadable start address -> not ok (reader returns 0).
    std::vector<DenkenRegion> empty;
    auto r1 = Denken::Analyze(0x140000000ULL, MakeReader(&empty));
    EXPECT("guard: unreadable start -> !ok", !r1.ok);

    // Null start / null reader -> not ok.
    auto r2 = Denken::Analyze(0, MakeReader(&ret));
    EXPECT("guard: null addr -> !ok", !r2.ok);
    EXPECT("guard: no reader -> !ok", !Denken::Analyze(0x140000000ULL, Denken::MemReader()).ok);
}

// What is found as one line per offset, in order: "10:w1r0s4*" is a write of 4 bytes at +0x10 through a proven this.
static std::string AccessText(const Denken::NativeAnalysisResult& r) {
    std::vector<std::string> v;
    for (const auto& a : r.accesses) {
        char b[64];
        std::snprintf(b, sizeof b, "%05X:w%dr%ds%d%s", a.offset, a.writeCount, a.occurrences - a.writeCount, a.accessSize, a.highConfidence ? "*" : "");
        v.push_back(b);
    }
    std::sort(v.begin(), v.end());
    std::string out;
    for (const auto& s : v) out += (out.empty() ? "" : " ") + s;
    return out;
}

// Code laid out by address, so a jump can be written as the place it goes to.
struct Asm {
    uintptr_t at;
    std::vector<uint8_t> b;
    Asm& op(std::initializer_list<int> bytes) { for (int x : bytes) b.push_back(static_cast<uint8_t>(x)); return *this; }
    Asm& rel(int opcode, uintptr_t target) {
        b.push_back(static_cast<uint8_t>(opcode));
        const int32_t d = static_cast<int32_t>(target - (at + b.size() + 4));
        for (int i = 0; i < 4; ++i) b.push_back(static_cast<uint8_t>(d >> (8 * i)));
        return *this;
    }
};

// [DENKEN-BRANCHES-2026-12-23] With the function's extent known, every way through it is walked, each instruction once.
static void Test_Denken_WaysThroughAFunction() {
    constexpr uintptr_t B0 = 0x140000000ULL, B1 = 0x140010000ULL;
    // Two functions: everything from B1 on is the second. 0 where nobody knows.
    const Denken::FunctionOf known = [](uintptr_t a) -> uintptr_t { return a >= B1 ? B1 : B0; };
    auto run = [&](std::vector<DenkenRegion> regions, const Denken::FunctionOf& f) { return Denken::Analyze(B0, MakeReader(&regions), f); };
    auto text = [&](std::initializer_list<int> code) { return AccessText(run({ { B0, Asm{ B0, {} }.op(code).b } }, known)); };

    // The shape of an exec thunk: this kept in rbx, rcx reused, and a jump over an argument's default before the call.
    //   mov rbx,rcx ; mov rcx,rdx ; jmp +3 ; mov eax,[rbx+10] (dead) ; mov eax,[rbx+18] ; ret
    const std::initializer_list<int> thunk = { 0x48, 0x89, 0xCB, 0x48, 0x89, 0xD1, 0xEB, 0x03, 0x8B, 0x43, 0x10, 0x8B, 0x43, 0x18, 0xC3 };
    EXPECT_EQ_STR("ways: a jump inside the function is followed whatever rcx holds", text(thunk), "00018:w0r1s4*");
    EXPECT_EQ_STR("ways: ...with the extent unknown it ends the walk", AccessText(run({ { B0, Asm{ B0, {} }.op(thunk).b } }, {})), "");
    EXPECT_EQ_STR("ways: ...as where the answer is that nobody knows",
                  AccessText(run({ { B0, Asm{ B0, {} }.op(thunk).b } }, [](uintptr_t) -> uintptr_t { return 0; })), "");

    //   test al,al ; je L ; mov eax,[rcx+10] ; ret ; L: mov eax,[rcx+18] ; ret
    EXPECT_EQ_STR("ways: both sides of a branch", text({ 0x84, 0xC0, 0x74, 0x04, 0x8B, 0x41, 0x10, 0xC3, 0x8B, 0x41, 0x18, 0xC3 }),
                  "00010:w0r1s4* 00018:w0r1s4*");
    //   je L ; mov eax,[rcx+10] ; L: mov eax,[rcx+18] ; ret
    EXPECT_EQ_STR("ways: where they meet is one place, counted once", text({ 0x74, 0x03, 0x8B, 0x41, 0x10, 0x8B, 0x41, 0x18, 0xC3 }),
                  "00010:w0r1s4* 00018:w0r1s4*");
    //   je L ; mov rcx,rdx ; mov eax,[rcx+10] ; ret ; L: mov eax,[rcx+18] ; ret
    EXPECT_EQ_STR("ways: each side keeps the registers it started with",
                  text({ 0x74, 0x07, 0x48, 0x89, 0xD1, 0x8B, 0x41, 0x10, 0xC3, 0x8B, 0x41, 0x18, 0xC3 }), "00010:w0r1s4 00018:w0r1s4*");
    //   L: mov eax,[rcx+10] ; jne L ; mov eax,[rcx+18] ; ret       and one that never ends
    EXPECT_EQ_STR("ways: a loop is walked once", text({ 0x8B, 0x41, 0x10, 0x75, 0xFB, 0x8B, 0x41, 0x18, 0xC3 }), "00010:w0r1s4* 00018:w0r1s4*");
    const auto endless = run({ { B0, Asm{ B0, {} }.op({ 0x8B, 0x41, 0x10, 0xEB, 0xFB }).b } }, known);
    EXPECT("ways: ...and one with no end is no hurry", endless.instrsDecoded == 2 && !endless.budgetHit && AccessText(endless) == "00010:w0r1s4*");

    // Out of the function: a jump there is a handoff, for which rcx must hold this; a branch there is not followed.
    const std::vector<uint8_t> impl = { 0x8B, 0x41, 0x20, 0xC3 };
    EXPECT_EQ_STR("ways: a jump out with this is a handoff", AccessText(run({ { B0, Asm{ B0, {} }.rel(0xE9, B1).b }, { B1, impl } }, known)), "00020:w0r1s4*");
    EXPECT_EQ_STR("ways: ...without it is the end",
                  AccessText(run({ { B0, Asm{ B0, {} }.op({ 0x48, 0x89, 0xD1 }).rel(0xE9, B1).b }, { B1, impl } }, known)), "");
    EXPECT_EQ_STR("ways: a branch out is not followed",
                  AccessText(run({ { B0, Asm{ B0, {} }.op({ 0x0F }).rel(0x84, B1).op({ 0x8B, 0x41, 0x18, 0xC3 }).b }, { B1, impl } }, known)), "00018:w0r1s4*");

    // The function a call hands this to is walked the same way:  je L ; ret ; L: mov eax,[rcx+20] ; ret
    const auto called = run({ { B0, Asm{ B0, {} }.rel(0xE8, B1).op({ 0xC3 }).b }, { B1, { 0x74, 0x01, 0xC3, 0x8B, 0x41, 0x20, 0xC3 } } }, known);
    EXPECT("ways: so is the function a call hands this to", called.callsFollowed == 1 && AccessText(called) == "00020:w0r1s4*");
}

static void Test_Denken_WhatIsAField() {
    constexpr uintptr_t B0 = 0x140000000ULL, B1 = 0x140010000ULL, B2 = 0x140020000ULL, B3 = 0x140030000ULL;
    auto of = [](std::vector<DenkenRegion> regions) { return Denken::Analyze(regions[0].base, MakeReader(&regions)); };
    auto text = [&](std::initializer_list<int> code) { return AccessText(of({ { B0, Asm{ B0, {} }.op(code).b } })); };

    EXPECT_EQ_STR("field: with an index it is an element, not a field", text({ 0x8B, 0x44, 0x91, 0x10, 0xC3 }), "");       // mov eax,[rcx+rdx*4+10]
    EXPECT_EQ_STR("field: with no displacement it is the object itself", text({ 0x8B, 0x01, 0xC3 }), "");                  // mov eax,[rcx]
    EXPECT_EQ_STR("field: a global is not one", text({ 0x8B, 0x05, 0x10, 0, 0, 0, 0xC3 }), "");                              // mov eax,[rip+10]
    EXPECT_EQ_STR("field: a fixed address is not one", text({ 0x8B, 0x04, 0x25, 0x10, 0, 0, 0, 0xC3 }), "");                 // mov eax,[10]
    EXPECT_EQ_STR("field: a no-op names a place and uses none", text({ 0x0F, 0x1F, 0x40, 0x18, 0x0F, 0x1F, 0x80, 0x20, 0, 0, 0, 0xC3 }), "");
    EXPECT_EQ_STR("field: before the object there is none", text({ 0x8B, 0x41, 0xF0, 0xC3 }), "");                         // mov eax,[rcx-10]
    EXPECT_EQ_STR("field: the last place one can be", text({ 0x8B, 0x81, 0xFF, 0xFF, 0x01, 0, 0xC3 }), "1FFFF:w0r1s4*");
    EXPECT_EQ_STR("field: ...and past it", text({ 0x8B, 0x81, 0, 0, 0x02, 0, 0xC3 }), "");
    EXPECT_EQ_STR("field: its address taken has no size; the size comes from the use", text({ 0x48, 0x8D, 0x41, 0x18, 0x8A, 0x41, 0x18, 0xC3 }), "00018:w0r2s8*");
    EXPECT_EQ_STR("field: add to it reads and writes", text({ 0x83, 0x41, 0x18, 0x01, 0xC3 }), "00018:w1r0s4*");
    EXPECT_EQ_STR("field: the first size stands", text({ 0x8A, 0x41, 0x18, 0x8B, 0x41, 0x18, 0xC3 }), "00018:w0r2s1*");
    EXPECT_EQ_STR("field: once through this is enough", text({ 0x8B, 0x41, 0x18, 0x8B, 0x42, 0x18, 0xC3 }), "00018:w0r2s4*");
    EXPECT_EQ_STR("field: after the return there is nothing", text({ 0xC3, 0x8B, 0x41, 0x18, 0xC3 }), "");
    EXPECT_EQ_STR("field: a branch not taken goes on", text({ 0x74, 0x03, 0x8B, 0x41, 0x18, 0xC3 }), "00018:w0r1s4*");
    EXPECT_EQ_STR("field: bytes that are no code end it", text({ 0x8B, 0x41, 0x18, 0x06, 0x8B, 0x41, 0x20, 0xC3 }), "00018:w0r1s4*");

    // Which registers hold this.
    EXPECT_EQ_STR("this: half a register loaded is all of it lost", text({ 0x89, 0xD1, 0x8B, 0x41, 0x18, 0xC3 }), "00018:w0r1s4");          // mov ecx,edx
    EXPECT_EQ_STR("this: ...a copy of it kept", text({ 0x48, 0x89, 0xCB, 0x31, 0xC9, 0x8B, 0x43, 0x18, 0x8B, 0x41, 0x20, 0xC3 }),
                  "00018:w0r1s4* 00020:w0r1s4");                                                                                          // mov rbx,rcx; xor ecx,ecx
    EXPECT_EQ_STR("this: a store of it does not lose it", text({ 0x48, 0x89, 0x4A, 0x08, 0x8B, 0x41, 0x18, 0xC3 }), "00008:w1r0s8 00018:w0r1s4*");
    EXPECT_EQ_STR("this: a compare does not lose it", text({ 0x48, 0x39, 0xC1, 0x8B, 0x41, 0x18, 0xC3 }), "00018:w0r1s4*");
    EXPECT_EQ_STR("this: moved onto itself", text({ 0x48, 0x89, 0xC9, 0x8B, 0x41, 0x18, 0xC3 }), "00018:w0r1s4*");
    EXPECT_EQ_STR("this: a call through a pointer loses what a call may change, and no more",
                  text({ 0x48, 0x89, 0xCB, 0xFF, 0xD0, 0x8B, 0x43, 0x18, 0x8B, 0x41, 0x20, 0xC3 }), "00018:w0r1s4* 00020:w0r1s4");

    // Where a thunk hands over.
    const Asm impl = Asm{ B1, {} }.op({ 0x8B, 0x41, 0x40, 0xC3 });
    auto r = of({ { B0, Asm{ B0, {} }.rel(0xE9, B1).b }, { B1, impl.b } });
    EXPECT_EQ_STR("jump: a thunk that is one jump", AccessText(r), "00040:w0r1s4*");
    EXPECT("jump: ...is the same function going on, not a call", r.callsFollowed == 0 && r.instrsDecoded == 3 && !r.budgetHit);
    r = of({ { B0, Asm{ B0, {} }.op({ 0x31, 0xC9 }).rel(0xE9, B1).b }, { B1, impl.b } });
    EXPECT_EQ_STR("jump: with something else handed over it ends there", AccessText(r), "");
    EXPECT_EQ_STR("jump: through a pointer it ends there", text({ 0xFF, 0xE0, 0x8B, 0x41, 0x18, 0xC3 }), "");
    EXPECT_EQ_STR("jump: to itself it ends there", text({ 0xEB, 0xFE, 0x8B, 0x41, 0x18, 0xC3 }), "");
    r = of({ { B0, Asm{ B0, {} }.rel(0xE8, B1).op({ 0xC3 }).b }, { B1, Asm{ B1, {} }.op({ 0x8B, 0x41, 0x40 }).rel(0xE9, B2).b }, { B2, { 0x8B, 0x41, 0x50, 0xC3 } } });
    EXPECT_EQ_STR("call: what it calls is followed once, not on", AccessText(r), "00040:w0r1s4*");
    r = of({ { B0, Asm{ B0, {} }.rel(0xE8, B1).op({ 0xC3 }).b }, { B1, Asm{ B1, {} }.op({ 0x8B, 0x41, 0x40 }).rel(0xE8, B2).op({ 0xC3 }).b }, { B2, { 0x8B, 0x41, 0x50, 0xC3 } } });
    EXPECT_EQ_STR("call: ...nor a call in it", AccessText(r), "00040:w0r1s4*");
    EXPECT("call: ...and that is one", r.callsFollowed == 1);
    r = of({ { B0, Asm{ B0, {} }.rel(0xE8, B3).op({ 0x8B, 0x41, 0x18, 0xC3 }).b } });
    EXPECT_EQ_STR("call: into nothing readable, and on after it", AccessText(r), "00018:w0r1s4");

    // Seven calls with this restored before each: six are followed.
    Asm many{ B0, {} };
    many.op({ 0x48, 0x89, 0xCB });
    std::vector<DenkenRegion> seven(1);
    for (int i = 0; i < 7; ++i) {
        many.op({ 0x48, 0x89, 0xD9 }).rel(0xE8, B1 + i * 0x100);
        seven.push_back({ B1 + i * 0x100, { 0x8B, 0x41, static_cast<uint8_t>(0x10 + i), 0xC3 } });
    }
    many.op({ 0xC3 });
    seven[0] = { B0, many.b };
    r = of(seven);
    EXPECT_EQ_STR("call: six are followed", AccessText(r), "00010:w0r1s4* 00011:w0r1s4* 00012:w0r1s4* 00013:w0r1s4* 00014:w0r1s4* 00015:w0r1s4*");
}

static void Test_Denken_LongFunctions() {
    constexpr uintptr_t B0 = 0x140000000ULL, B1 = 0x140100000ULL;
    // `size` bytes of 7-byte no-ops, so an instruction lies across every window's edge, and then a read and a return.
    auto body = [](size_t size, int field) {
        std::vector<uint8_t> b;
        while (b.size() < size) b.insert(b.end(), { 0x0F, 0x1F, 0x80, 0, 0, 0, 0 });
        b.insert(b.end(), { 0x8B, 0x41, static_cast<uint8_t>(field), 0xC3 });
        return b;
    };
    auto of = [](const std::vector<DenkenRegion>& regions) { return Denken::Analyze(regions[0].base, MakeReader(&regions)); };
    auto r = of({ { B0, body(0x1200, 0x18) } });
    EXPECT("long: a function past 4 KB is read to its end", FindAccess(r, 0x18) != nullptr);
    EXPECT("long: ...and is not called partial", !r.budgetHit);
    r = of({ { B0, body(0x3000, 0x18) } });
    EXPECT("long: ...past three times that too", FindAccess(r, 0x18) != nullptr && !r.budgetHit);
    r = of({ { B0, body(4100 * 7, 0x18) } });
    EXPECT("long: one longer than is worth reading is cut, and said to be", FindAccess(r, 0x18) == nullptr && r.budgetHit && r.instrsDecoded == 4096);
    // Two long callees and the rest of the thunk: the budget is all of them together.
    Asm thunk{ B0, {} };
    thunk.op({ 0x48, 0x89, 0xCB }).rel(0xE8, B1).op({ 0x48, 0x89, 0xD9 }).rel(0xE8, B1 + 0x10000).op({ 0x8B, 0x43, 0x20, 0xC3 });
    r = of({ { B0, thunk.b }, { B1, body(4092 * 7, 0x18) }, { B1 + 0x10000, body(4095 * 7, 0x19) } });
    EXPECT("long: the budget is for all that is followed", r.instrsDecoded == 8192 && r.budgetHit && FindAccess(r, 0x18) && !FindAccess(r, 0x20));
    r = of({ { B0, { 0x0F, 0x1F, 0x80, 0, 0, 0, 0, 0x8B, 0x41 } } });
    EXPECT("long: memory that ends inside an instruction ends the function", r.ok && r.instrsDecoded == 1 && !r.budgetHit && r.accesses.empty());
}

// ----- Lineal (UE5.7+ packed FUObjectItem reconstruction) ----------------
//
// No live game uses this layout yet, so the reconstruction MATH is the only
// thing verifiable today. These tests assert the Encode/Reconstruct round trip
// (any 8-aligned pointer survives a split-and-rebuild regardless of flag bits)
// plus the calibration-knob edges (alignBits / ptrMaskBits actually matter).

static void Test_Packed_RoundTrip_Basic() {
    Lineal::PackedConsts c;  // defaults: alignBits=3, ptrMask=0x3FFF
    const uintptr_t ptrs[] = {
        0x0000000140001000ULL,   // typical module-region pointer
        0x000001F809E08FB0ULL,   // typical heap pointer (8-aligned)
        0x0000700000000008ULL,   // high heap, minimal low bits
        0x0000000000000008ULL,   // smallest non-null aligned value
    };
    for (uintptr_t obj : ptrs) {
        uint64_t flags = 0; uint32_t low = 0;
        Lineal::Encode(obj, c, flags, low);
        EXPECT_EQ_U64("round-trip default consts", Lineal::Reconstruct(flags, low, c), obj);
    }
}

static void Test_Packed_RoundTrip_HighBits() {
    Lineal::PackedConsts c;
    // Top of the 47-bit x64 user-mode range, 8-aligned — proves the 14-bit
    // ptrMask captures every high pointer bit a real UObject* can carry.
    const uintptr_t obj = 0x00007FFFFFFFFFF8ULL;
    uint64_t flags = 0; uint32_t low = 0;
    Lineal::Encode(obj, c, flags, low);
    EXPECT_EQ_U64("round-trip 47-bit high pointer", Lineal::Reconstruct(flags, low, c), obj);
}

static void Test_Packed_ZeroAndNull() {
    Lineal::PackedConsts c;
    // ptrLow == 0 must reconstruct to 0 (the "empty/null slot" contract the
    // object walk relies on), regardless of any flag bits sitting in the high dword.
    EXPECT_EQ_U64("ptrLow=0 -> null", Lineal::Reconstruct(0xFFFFFFFF00000000ULL, 0, c), 0ULL);
    EXPECT_EQ_U64("all-zero -> null", Lineal::Reconstruct(0, 0, c), 0ULL);
}

static void Test_Packed_FlagsDoNotLeak() {
    Lineal::PackedConsts c;
    const uintptr_t obj = 0x000001F809E08FB0ULL;
    uint64_t flags = 0; uint32_t low = 0;
    // Seed the low 32 bits (real flags/refcount) with noise — they must NOT
    // bleed into the reconstructed pointer.
    Lineal::Encode(obj, c, flags, low, /*flagsExtra=*/0xDEADBEEFull);
    EXPECT_EQ_U64("flags in low dword do not corrupt ptr",
                  Lineal::Reconstruct(flags, low, c), obj);
    // And confirm the low dword actually carried the seeded flags (so the test
    // proves isolation, not that flagsExtra was silently dropped).
    EXPECT_EQ_U64("flagsExtra preserved in low dword", flags & 0xFFFFFFFFull, 0xDEADBEEFull);
}

static void Test_Packed_AlignBitsKnob() {
    // A non-default alignBits changes the encoding; round trip must still hold
    // when Encode and Reconstruct share the same consts.
    Lineal::PackedConsts c4; c4.alignBits = 4;  // hypothetical 16-byte alignment
    const uintptr_t obj = 0x000001F809E08F00ULL;     // 16-aligned
    uint64_t flags = 0; uint32_t low = 0;
    Lineal::Encode(obj, c4, flags, low);
    EXPECT_EQ_U64("round-trip alignBits=4", Lineal::Reconstruct(flags, low, c4), obj);

    // Decoding the SAME fields with the default alignBits=3 must yield a
    // DIFFERENT pointer — i.e. the knob is load-bearing, not ignored.
    Lineal::PackedConsts c3;
    EXPECT("alignBits mismatch diverges",
           Lineal::Reconstruct(flags, low, c3) != obj);
}

static void Test_Packed_PtrMaskKnob() {
    // Widening ptrMask must not break a pointer whose high bits already fit the
    // narrower mask (round trip stable), but a deliberately-too-narrow mask must
    // drop high bits — guarding against the constant being ignored.
    const uintptr_t obj = 0x00007FFFFFFFFFF8ULL;

    Lineal::PackedConsts wide; wide.ptrMaskBits = 0x7FFFull;  // 15 bits
    uint64_t f = 0; uint32_t l = 0;
    Lineal::Encode(obj, wide, f, l);
    EXPECT_EQ_U64("round-trip wider mask", Lineal::Reconstruct(f, l, wide), obj);

    Lineal::PackedConsts narrow; narrow.ptrMaskBits = 0x00FFull;  // 8 bits — too narrow
    EXPECT("too-narrow mask loses high bits",
           Lineal::Reconstruct(f, l, narrow) != obj);
}

// ----- GraphPath::BfsShortestObjectPath (Locate in GWorld) -----------------
//
// The BFS core is pure (no live memory) so the search invariants — shortest
// path, cycle safety, depth bound, abort, visited cap, reconstruction — are
// exercised here against an in-memory mock graph. The live adjacency adapter
// (EnumerateOutgoingObjectPtrs over real GObjects) is integration-only.

namespace {

struct MockEdge {
    uintptr_t   to;
    int32_t     off;
    std::string name;
    std::string type;
    std::string inner;
    int32_t     elem;
    int32_t     stride;
    int32_t     valOff;
    bool        handle;
};

struct MockGraph {
    std::unordered_map<uintptr_t, std::vector<MockEdge>> adj;
    void add(uintptr_t from, uintptr_t to, int32_t off = 0,
             std::string name = "f", std::string type = "ObjectProperty",
             std::string inner = "", int32_t elem = -1,
             int32_t stride = 0, int32_t valOff = 0, bool handle = false) {
        adj[from].push_back({to, off, std::move(name), std::move(type), std::move(inner),
                             elem, stride, valOff, handle});
    }
};

// Build a neighbor functor over a mock graph (generic-lambda compatible).
#define MOCK_NB(g) [&](uintptr_t node, auto&& emit) {                                       \
        auto it = (g).adj.find(node);                                                       \
        if (it == (g).adj.end()) return;                                                    \
        for (const auto& e : it->second)                                                    \
            if (emit(e.to, e.off, e.name, e.type, e.inner, e.elem, e.stride, e.valOff, e.handle)) return; \
    }

static auto kNeverAbort = [] { return false; };

} // namespace

static void Test_GraphPath_DirectChild() {
    MockGraph g;
    g.add(0x1000, 0x2000, 0x40, "Target");
    auto r = Aura::BfsShortestObjectPath(0x1000ull, 0x2000ull, 5, 1000000,
                                         MOCK_NB(g), kNeverAbort);
    EXPECT("direct child found", r.found);
    EXPECT("direct child status ok", r.status == "ok");
    EXPECT("direct child 1 hop", r.depthReached == 1);
    EXPECT("direct child step toObj", r.steps.size() == 1 && r.steps[0].toObj == 0x2000ull);
    EXPECT("direct child step offset", r.steps.size() == 1 && r.steps[0].fieldOffset == 0x40);
    EXPECT("direct child step name", r.steps.size() == 1 && r.steps[0].fieldName == "Target");
}

// [CEXML-HANDLE-HOP] 2026-12-11 A path through a delegate binding or a weak pointer must say so, or the UI turns
// it into a CE chain that dereferences an object index. The flag rides the edge into the step and onto the pipe.
static void Test_GraphPath_HandleEdgeReachesTheStepAndThePipe() {
    MockGraph g;
    g.add(0x1000, 0x2000, 0x340, "DrinkerStatus");
    g.add(0x2000, 0x3000, 0xD0, "OnUpdatedAlcohol", "ArrayProperty", "MulticastInlineDelegateProperty", 0,
          0, 0, /*handle*/ true);
    auto r = Aura::BfsShortestObjectPath(0x1000ull, 0x3000ull, 5, 1000000, MOCK_NB(g), kNeverAbort);
    EXPECT("handle path found in 2 hops", r.found && r.steps.size() == 2);
    EXPECT("control: a plain pointer edge is not a handle", r.steps.size() == 2 && !r.steps[0].viaHandle);
    EXPECT("HANDLE ⭐: the delegate-binding step says it went through a handle",
           r.steps.size() == 2 && r.steps[1].viaHandle);

    Aura::GraphPathStep plain, handle;
    plain.fromObj = 0x1000; plain.toObj = 0x2000; plain.fieldOffset = 0x340;
    plain.fieldName = "DrinkerStatus"; plain.fieldType = "ObjectProperty";
    handle = plain;
    handle.viaHandle = true;
    const auto pj = Aura::GraphPathStepToJson(plain);
    const auto hj = Aura::GraphPathStepToJson(handle);
    EXPECT("control: the step JSON keeps its keys", pj.value("field_offset", 0) == 0x340
           && pj.value("field_name", std::string()) == "DrinkerStatus" && pj.value("from", std::string()) != "");
    EXPECT("control: a plain step sends no via_handle key", !pj.contains("via_handle"));
    EXPECT("HANDLE ⭐: a handle step sends via_handle=true", hj.value("via_handle", false));
}

// [LOCATE-PREFER-RAW-PATH] The fixture's DeepLedger: a subsystem reaches it through a delegate binding in 2 hops and
// by raw pointers in 4 (Holder > Status > DeepLedger). Locate must answer the raw path, which a CE chain can follow.
static void MakeDeepLedgerGraph(MockGraph& g) {
    g.add(0x1000, 0x2000, 0x9F0, "(SubsystemCollection).Value", "MapProperty", "ClassProperty", 13, 24, 8);
    g.add(0x2000, 0x5000, 0x48, "OnPing", "ArrayProperty", "MulticastInlineDelegateProperty", 0, 0, 0, /*handle*/ true);
    g.add(0x2000, 0x3000, 0x40, "Holder");
    g.add(0x3000, 0x4000, 0x2A8, "Status");
    g.add(0x4000, 0x5000, 0xE0, "DeepLedger");
}

static void Test_GraphPath_PreferRaw_ReplacesAShorterHandlePath() {
    MockGraph g;
    MakeDeepLedgerGraph(g);
    auto shortest = Aura::BfsShortestObjectPath(0x1000ull, 0x5000ull, 10, 1000000, MOCK_NB(g), kNeverAbort);
    EXPECT("control: the shortest path is the 2-hop handle path",
           shortest.found && shortest.steps.size() == 2 && shortest.steps[1].viaHandle);

    auto r = Aura::BfsPreferRawObjectPath(0x1000ull, 0x5000ull, 10, 1000000, MOCK_NB(g), kNeverAbort);
    bool anyHandle = false;
    for (const auto& s : r.steps) anyHandle = anyHandle || s.viaHandle;
    EXPECT("RAW ⭐: the 4-hop raw path is answered", r.found && r.status == "ok" && r.steps.size() == 4 && !anyHandle);
    EXPECT("RAW: it ends Holder > Status > DeepLedger", r.steps.size() == 4 && r.steps[1].fieldName == "Holder"
           && r.steps[2].fieldName == "Status" && r.steps[3].fieldName == "DeepLedger");
    EXPECT("RAW: depth is the raw path's", r.depthReached == 4);
    EXPECT("RAW: raw_pass says it replaced the handle path", r.rawPass == "replaced");
    EXPECT("RAW: the skipped handle path was 2 hops", r.skippedHandleHops == 2);
    EXPECT("RAW: visited counts both passes", r.visited > shortest.visited);
}

static void Test_GraphPath_PreferRaw_KeepsTheHandlePathWhenNoRawOneExists() {
    MockGraph g;
    g.add(0x1000, 0x2000, 0x340, "DrinkerStatus");
    g.add(0x2000, 0x3000, 0xD0, "OnUpdatedAlcohol", "ArrayProperty", "MulticastInlineDelegateProperty", 0, 0, 0, true);
    auto r = Aura::BfsPreferRawObjectPath(0x1000ull, 0x3000ull, 10, 1000000, MOCK_NB(g), kNeverAbort);
    EXPECT("KEEP ⭐: a found path never becomes a failure", r.found && r.status == "ok" && r.steps.size() == 2
           && r.steps[1].viaHandle);
    EXPECT("KEEP: raw_pass says why the handle path stayed", r.rawPass == "not_reachable");
    EXPECT("KEEP: nothing was skipped", r.skippedHandleHops == 0);
}

static void Test_GraphPath_PreferRaw_ARawShortestPathRunsOnePass() {
    MockGraph g;
    g.add(0x1000, 0x2000, 0x40, "A");
    g.add(0x2000, 0x3000, 0x48, "B");
    g.add(0x1000, 0x3000, 0x50, "Weak", "WeakObjectProperty", "", -1, 0, 0, true);
    g.add(0x1000, 0x4000, 0x58, "Direct");
    int expansions = 0;
    auto counting = [&](uintptr_t node, auto&& emit) { ++expansions; MOCK_NB(g)(node, emit); };
    auto r = Aura::BfsPreferRawObjectPath(0x1000ull, 0x4000ull, 10, 1000000, counting, kNeverAbort);
    EXPECT("ONE PASS: a raw shortest path is answered", r.found && r.steps.size() == 1 && !r.steps[0].viaHandle);
    EXPECT("ONE PASS: raw_pass is empty, no second pass ran", r.rawPass.empty() && expansions == 1);
}

// The raw-only filter must act before the visited check: a node the handle edge reaches first would otherwise be
// marked seen, and the raw route through it would be lost.
static void Test_GraphPath_PreferRaw_TheFilterActsBeforeTheVisitedCheck() {
    MockGraph g;
    g.add(0x1000, 0x5000, 0x10, "Weak", "WeakObjectProperty", "", -1, 0, 0, true);  // root ~> X, first
    g.add(0x1000, 0x2000, 0x18, "A");                                             // root -> A
    g.add(0x2000, 0x5000, 0x20, "X");                                             // A -> X
    g.add(0x5000, 0x6000, 0x28, "T");                                             // X -> T
    auto r = Aura::BfsPreferRawObjectPath(0x1000ull, 0x6000ull, 10, 1000000, MOCK_NB(g), kNeverAbort);
    EXPECT("VISITED ⭐: the raw route through a node a handle reaches first is found",
           r.found && r.steps.size() == 3 && r.rawPass == "replaced" && r.steps[0].fieldName == "A");
}

static void Test_GraphPath_PreferRaw_AnAbortInTheRawPassKeepsTheHandlePath() {
    MockGraph g;
    MakeDeepLedgerGraph(g);
    int polls = 0;
    auto abortAfterFirstPass = [&] { return ++polls > 1; };   // the first pass polls once; the second aborts
    auto r = Aura::BfsPreferRawObjectPath(0x1000ull, 0x5000ull, 10, 1000000, MOCK_NB(g), abortAfterFirstPass);
    EXPECT("ABORT ⭐: the first pass's handle path is kept", r.found && r.status == "ok" && r.steps.size() == 2);
    EXPECT("ABORT: the result is not marked aborted", !r.aborted);
    EXPECT("ABORT: raw_pass says the raw pass was cut short", r.rawPass == "aborted");
}

static void Test_GraphPath_PreferRaw_ARawPathPastTheDepthKeepsTheHandlePath() {
    MockGraph g;
    MakeDeepLedgerGraph(g);
    auto r = Aura::BfsPreferRawObjectPath(0x1000ull, 0x5000ull, 3, 1000000, MOCK_NB(g), kNeverAbort);
    EXPECT("DEPTH: the raw path (4 hops) is past max depth 3, the handle path stays",
           r.found && r.steps.size() == 2 && r.steps[1].viaHandle && r.rawPass == "not_reachable");
}

static void Test_GraphPath_PreferRaw_AVisitedCapInTheRawPassKeepsTheHandlePath() {
    MockGraph g;
    g.add(0x1000, 0x9000, 0x10, "Weak", "WeakObjectProperty", "", -1, 0, 0, true);   // found at once by pass 1
    for (uintptr_t i = 0; i < 8; ++i) g.add(0x1000, 0x2000 + i * 0x10, static_cast<int32_t>(0x20 + i * 8), "Pad");
    g.add(0x1000, 0x3000, 0x80, "A");
    g.add(0x3000, 0x9000, 0x88, "T");
    auto r = Aura::BfsPreferRawObjectPath(0x1000ull, 0x9000ull, 10, 5, MOCK_NB(g), kNeverAbort);
    EXPECT("CAP: the handle path stays", r.found && r.steps.size() == 1 && r.steps[0].viaHandle);
    EXPECT("CAP: raw_pass says the raw pass hit the visited cap", r.rawPass == "visited_cap");
}

static void Test_GraphPath_PreferRaw_PipeKeys() {
    Aura::GraphPathResult replaced;
    replaced.found = true; replaced.status = "ok"; replaced.rawPass = "replaced"; replaced.skippedHandleHops = 2;
    nlohmann::json a = nlohmann::json::object();   // Fern's reply object
    Aura::GraphPathPreferenceToJson(replaced, a);
    EXPECT("JSON ⭐: raw_pass is sent", a.value("raw_pass", std::string()) == "replaced");
    EXPECT("JSON ⭐: skipped_handle_hops is sent", a.value("skipped_handle_hops", 0) == 2);

    Aura::GraphPathResult kept = replaced;
    kept.rawPass = "not_reachable"; kept.skippedHandleHops = 0;
    nlohmann::json b = nlohmann::json::object();   // Fern's reply object
    Aura::GraphPathPreferenceToJson(kept, b);
    EXPECT("JSON: a kept handle path sends why", b.value("raw_pass", std::string()) == "not_reachable");
    EXPECT("JSON: and no skipped_handle_hops", !b.contains("skipped_handle_hops"));

    Aura::GraphPathResult none;
    nlohmann::json c = nlohmann::json::object();   // Fern's reply object
    Aura::GraphPathPreferenceToJson(none, c);
    EXPECT("JSON: no raw pass sends neither key, as an older DLL", !c.contains("raw_pass")
           && !c.contains("skipped_handle_hops"));
}

// [LW-OWNED-OBJECTS] 2026-12-12 find_objects_with_outer's reply: the keys the UI parses, in the walk's order.
static void Test_ObjectsWithOuterJson() {
    Aura::SearchResultSet rs;
    rs.scanned = 46289;
    rs.truncated = true;
    Aura::SearchResult a;
    a.addr = 0x7FEFBBFBB000; a.index = 33672; a.name = "BCS_PlayerProgressSubsystem_2147482475";
    a.className = "BCS_PlayerProgressSubsystem"; a.classAddr = 0x7FE8DC10CE80; a.outer = 0x7FEDFBFB6C00;
    Aura::SearchResult b = a;
    b.addr = 0x7FEFBBFBC000; b.index = 33673; b.name = "Thing_0"; b.className = "Thing"; b.classAddr = 0;
    rs.results = { a, b };
    const auto j = Aura::ObjectsWithOuterToJson(rs);
    const auto& objs = j.contains("objects") ? j["objects"] : nlohmann::json::array();
    EXPECT("OWNED ⭐: the reply carries the count, the scan size and whether it was capped",
           j.value("total", -1) == 2 && j.value("scanned", -1) == 46289 && j.value("truncated", false)
           && !j.value("aborted", true));
    EXPECT("OWNED ⭐: one row per object, in the walk's order, with the keys the UI reads",
           objs.is_array() && objs.size() == 2 && objs[0].value("addr", std::string()) == "0x7FEFBBFBB000"
           && objs[0].value("index", -1) == 33672
           && objs[0].value("name", std::string()) == "BCS_PlayerProgressSubsystem_2147482475"
           && objs[0].value("class", std::string()) == "BCS_PlayerProgressSubsystem"
           && objs[0].value("class_addr", std::string()) == "0x7FE8DC10CE80"
           && objs[1].value("name", std::string()) == "Thing_0");
    EXPECT("OWNED ⭐: an unresolved class address is sent empty, as find_instances sends it",
           objs.is_array() && objs.size() == 2 && objs[1].value("class_addr", std::string("x")).empty());
    rs.aborted = true;
    EXPECT("OWNED ⭐: a cut-short walk says so", Aura::ObjectsWithOuterToJson(rs).value("aborted", false));
}

static void Test_ObjectsWithOuterRequest() {
    auto parse = [](const nlohmann::json& req, uintptr_t& outer, int& limit) {
        outer = 0xDEAD; limit = -7;
        return Aura::ParseObjectsWithOuterRequest(req, outer, limit);
    };
    uintptr_t outer = 0; int limit = 0;
    EXPECT("OWNED REQ ⭐: the owner is read from addr, and the cap defaults to 1000",
           parse({{"addr", "0x7FEDFBFB6C00"}}, outer, limit) && outer == 0x7FEDFBFB6C00ull && limit == 1000);
    EXPECT("OWNED REQ ⭐: a cap in range is kept", parse({{"addr", "0x1000"}, {"limit", 25}}, outer, limit) && limit == 25);
    EXPECT("OWNED REQ ⭐: a cap below one is raised to one",
           parse({{"addr", "0x1000"}, {"limit", 0}}, outer, limit) && limit == 1);
    EXPECT("OWNED REQ ⭐: a cap past the payload bound is held at 50000",
           parse({{"addr", "0x1000"}, {"limit", 99999}}, outer, limit) && limit == 50000);
    EXPECT("OWNED REQ ⭐: a cap that is not a number falls back to the default",
           parse({{"addr", "0x1000"}, {"limit", "lots"}}, outer, limit) && limit == 1000);
    EXPECT("OWNED REQ ⭐: a null owner is refused", !parse({{"addr", "0x0"}}, outer, limit));
    EXPECT("OWNED REQ ⭐: no addr is refused", !parse(nlohmann::json::object(), outer, limit));
    EXPECT("OWNED REQ ⭐: the key is addr, not address", !parse({{"address", "0x1000"}}, outer, limit));
    EXPECT("OWNED REQ ⭐: an addr that is not an address is refused", !parse({{"addr", "zz"}}, outer, limit));
}

static void Test_GraphPath_RootEqualsTarget() {
    MockGraph g;
    auto r = Aura::BfsShortestObjectPath(0x1000ull, 0x1000ull, 5, 1000000,
                                         MOCK_NB(g), kNeverAbort);
    EXPECT("root==target found", r.found);
    EXPECT("root==target no steps", r.steps.empty());
    EXPECT("root==target status ok", r.status == "ok");
}

static void Test_GraphPath_ShortestAmongTwo() {
    // root -> A -> B -> target  (3 hops)   and   root -> C -> target (2 hops)
    // BFS must return the 2-hop path regardless of edge insertion order.
    MockGraph g;
    g.add(0x1000, 0x2000, 1, "A");      // long branch first
    g.add(0x2000, 0x3000, 2, "B");
    g.add(0x3000, 0x9000, 3, "target_via_B");
    g.add(0x1000, 0x4000, 4, "C");      // short branch
    g.add(0x4000, 0x9000, 5, "target_via_C");
    auto r = Aura::BfsShortestObjectPath(0x1000ull, 0x9000ull, 5, 1000000,
                                         MOCK_NB(g), kNeverAbort);
    EXPECT("shortest found", r.found);
    EXPECT("shortest is 2 hops", r.depthReached == 2);
    EXPECT("shortest goes via C", r.steps.size() == 2 && r.steps[0].toObj == 0x4000ull);
    EXPECT("shortest last edge name", r.steps.size() == 2 && r.steps[1].fieldName == "target_via_C");
}

static void Test_GraphPath_Cycle() {
    // root -> A -> B -> A (cycle), B -> target. Must terminate + find target.
    MockGraph g;
    g.add(0x1000, 0x2000, 1, "A");
    g.add(0x2000, 0x3000, 2, "B");
    g.add(0x3000, 0x2000, 3, "back_to_A");   // cycle edge
    g.add(0x3000, 0x9000, 4, "target");
    auto r = Aura::BfsShortestObjectPath(0x1000ull, 0x9000ull, 10, 1000000,
                                         MOCK_NB(g), kNeverAbort);
    EXPECT("cycle terminates + finds", r.found);
    EXPECT("cycle path 3 hops", r.depthReached == 3);
    EXPECT("cycle visited bounded", r.visited == 4);  // root, A, B, target
}

static void Test_GraphPath_DepthBound() {
    // Linear chain root(0) -> n1 -> n2 -> n3 -> n4 -> n5 -> n6(target at depth 6)
    MockGraph g;
    uintptr_t prev = 0x1000;
    for (int i = 1; i <= 6; ++i) {
        uintptr_t cur = 0x1000 + static_cast<uintptr_t>(i) * 0x1000;
        g.add(prev, cur, i, "n" + std::to_string(i));
        prev = cur;
    }
    uintptr_t target = 0x1000 + 6 * 0x1000;

    auto tooShallow = Aura::BfsShortestObjectPath(0x1000ull, target, 5, 1000000,
                                                  MOCK_NB(g), kNeverAbort);
    EXPECT("depth 5 cannot reach depth-6 target", !tooShallow.found);
    EXPECT("depth 5 status not_reachable", tooShallow.status == "not_reachable");

    auto deepEnough = Aura::BfsShortestObjectPath(0x1000ull, target, 6, 1000000,
                                                  MOCK_NB(g), kNeverAbort);
    EXPECT("depth 6 reaches depth-6 target", deepEnough.found);
    EXPECT("depth 6 path is 6 hops", deepEnough.depthReached == 6);
}

static void Test_GraphPath_Unreachable() {
    MockGraph g;
    g.add(0x1000, 0x2000, 1, "A");   // target 0x9000 not in graph
    auto r = Aura::BfsShortestObjectPath(0x1000ull, 0x9000ull, 5, 1000000,
                                         MOCK_NB(g), kNeverAbort);
    EXPECT("unreachable not found", !r.found);
    EXPECT("unreachable status", r.status == "not_reachable");
}

static void Test_GraphPath_Abort() {
    MockGraph g;
    g.add(0x1000, 0x2000, 1, "A");
    g.add(0x2000, 0x9000, 2, "target");
    auto alwaysAbort = [] { return true; };
    auto r = Aura::BfsShortestObjectPath(0x1000ull, 0x9000ull, 5, 1000000,
                                         MOCK_NB(g), alwaysAbort);
    EXPECT("abort not found", !r.found);
    EXPECT("abort flag set", r.aborted);
    EXPECT("abort status", r.status == "aborted");
}

static void Test_GraphPath_VisitedCap() {
    // root -> A -> B -> target, cap visited at 2 → cannot discover B/target.
    MockGraph g;
    g.add(0x1000, 0x2000, 1, "A");
    g.add(0x2000, 0x3000, 2, "B");
    g.add(0x3000, 0x9000, 3, "target");
    auto r = Aura::BfsShortestObjectPath(0x1000ull, 0x9000ull, 10, /*maxVisited=*/2,
                                         MOCK_NB(g), kNeverAbort);
    EXPECT("cap not found", !r.found);
    EXPECT("cap status", r.status == "visited_cap");
}

static void Test_GraphPath_ContainerEdgePreserved() {
    // An array-element edge must round-trip its type + element index into the step.
    MockGraph g;
    g.add(0x1000, 0x2000, 0x80, "Actors", "ArrayProperty", "ObjectProperty", 5234);
    auto r = Aura::BfsShortestObjectPath(0x1000ull, 0x2000ull, 5, 1000000,
                                         MOCK_NB(g), kNeverAbort);
    EXPECT("container edge found", r.found && r.steps.size() == 1);
    EXPECT("container edge type", r.steps.size() == 1 && r.steps[0].fieldType == "ArrayProperty");
    EXPECT("container edge inner", r.steps.size() == 1 && r.steps[0].innerType == "ObjectProperty");
    EXPECT("container edge element index", r.steps.size() == 1 && r.steps[0].elementIndex == 5234);
}

static void Test_GraphPath_MapSetElementGeometryRoundTrip() {
    // A Map-value element edge must round-trip its element stride + within-pair value
    // offset into the step so the UI can split it into container + element CE derefs.
    MockGraph g;
    // MapProperty, sparse slot 3, pairStride=0x18, valueOffset=0x10 (the .Value edge).
    g.add(0x1000, 0x2000, 0xC0, "Attrs.Value", "MapProperty", "ObjectProperty", 3, 0x18, 0x10);
    auto r = Aura::BfsShortestObjectPath(0x1000ull, 0x2000ull, 5, 1000000,
                                         MOCK_NB(g), kNeverAbort);
    EXPECT("map edge found", r.found && r.steps.size() == 1);
    EXPECT("map edge type", r.steps.size() == 1 && r.steps[0].fieldType == "MapProperty");
    EXPECT("map edge element index", r.steps.size() == 1 && r.steps[0].elementIndex == 3);
    EXPECT("map edge stride", r.steps.size() == 1 && r.steps[0].elemStride == 0x18);
    EXPECT("map edge value offset", r.steps.size() == 1 && r.steps[0].elemValueOffset == 0x10);
    // A direct (non-element) edge leaves the geometry zeroed.
    MockGraph g2;
    g2.add(0x1000, 0x2000, 0x40, "Direct");
    auto r2 = Aura::BfsShortestObjectPath(0x1000ull, 0x2000ull, 5, 1000000,
                                          MOCK_NB(g2), kNeverAbort);
    EXPECT("direct edge zero stride", r2.steps.size() == 1 && r2.steps[0].elemStride == 0
                                       && r2.steps[0].elemValueOffset == 0);
}

static void Test_GraphPath_Reconstruction() {
    // GWorld(0x1000) -> Level(0x2000) -> Actor(0x3000) -> Comp(0x4000=target)
    MockGraph g;
    g.add(0x1000, 0x2000, 0x30, "PersistentLevel");
    g.add(0x2000, 0x3000, 0x98, "Actors", "ArrayProperty", "ObjectProperty", 12);
    g.add(0x3000, 0x4000, 0x140, "RootComponent");
    auto r = Aura::BfsShortestObjectPath(0x1000ull, 0x4000ull, 5, 1000000,
                                         MOCK_NB(g), kNeverAbort);
    EXPECT("reconstruct found", r.found && r.steps.size() == 3);
    if (r.steps.size() == 3) {
        EXPECT("step0 from=root", r.steps[0].fromObj == 0x1000ull);
        EXPECT("step0 to=Level",  r.steps[0].toObj == 0x2000ull && r.steps[0].fieldName == "PersistentLevel");
        EXPECT("step1 to=Actor",  r.steps[1].toObj == 0x3000ull && r.steps[1].elementIndex == 12);
        EXPECT("step2 to=target", r.steps[2].toObj == 0x4000ull && r.steps[2].fieldName == "RootComponent");
        EXPECT("steps are ordered root->target",
               r.steps[0].fromObj == 0x1000ull &&
               r.steps[1].fromObj == r.steps[0].toObj &&
               r.steps[2].fromObj == r.steps[1].toObj);
    }
}

// ----- Solitar::ApplyBoolBit (GodMode FBoolProperty bit write) ----------------
// The critical correctness property: a single-bit read-modify-write must leave
// the other 7 bitfields packed in the same byte untouched (GodMode ON clears
// bCanBeDamaged; OFF restores it).

static void Test_Solitar_ApplyBoolBit() {
    using Solitar::ApplyBoolBit;
    // Set a bit.
    EXPECT_EQ_U64("set bit into 0x00",          ApplyBoolBit(0x00, 0x04, true),  0x04);
    EXPECT_EQ_U64("set already-set bit",        ApplyBoolBit(0x04, 0x04, true),  0x04);
    EXPECT_EQ_U64("set bit preserves others",   ApplyBoolBit(0xFB, 0x04, true),  0xFF);
    // Clear a bit (GodMode ON ⇒ bCanBeDamaged FALSE).
    EXPECT_EQ_U64("clear bit from 0xFF",        ApplyBoolBit(0xFF, 0x04, false), 0xFB);
    EXPECT_EQ_U64("clear already-clear bit",    ApplyBoolBit(0x00, 0x04, false), 0x00);
    EXPECT_EQ_U64("clear bit preserves others", ApplyBoolBit(0x05, 0x04, false), 0x01);
    // Every single-bit mask: set/clear touches only that bit; idempotent.
    for (int i = 0; i < 8; ++i) {
        uint8_t mask = static_cast<uint8_t>(1u << i);
        EXPECT_EQ_U64("clear one bit of 0xFF leaves ~mask",
                      ApplyBoolBit(0xFF, mask, false), static_cast<uint8_t>(0xFF & ~mask));
        EXPECT_EQ_U64("set one bit of 0x00 leaves mask",
                      ApplyBoolBit(0x00, mask, true), mask);
        uint8_t setOnce = ApplyBoolBit(0xA5, mask, true);
        EXPECT_EQ_U64("idempotent set",   ApplyBoolBit(setOnce, mask, true),  setOnce);
        uint8_t clrOnce = ApplyBoolBit(0xA5, mask, false);
        EXPECT_EQ_U64("idempotent clear", ApplyBoolBit(clrOnce, mask, false), clrOnce);
    }
}

// ----- Solitar::PickBoolBits / ReadBoolValue / WriteBoolValue [SOLIDE-NATIVE-BOOL] ----
// God Mode's targets and Force ON / OFF take a NATIVE bool too -- every Blueprint bool, SetBoolSize's
// {FieldSize 1, ByteOffset 0, ByteMask 0x01, FieldMask 0xFF} -- which a gate taking packed bitfield bools only refuses
// (PR_ERR_REFLECT, 0 held). It resolves to the whole byte and is written 0x01 / 0x00; a packed bool resolves and writes
// its own bit; an unresolved layout stays refused ([A3-BOOL-NATIVE-NOWRITE]: a whole-byte write there corrupts 7
// sibling bools).

static void Test_Solitar_BoolBits() {
    using Solitar::BoolBits;
    using Solitar::PickBoolBits;
    using Solitar::ReadBoolValue;
    using Solitar::WriteBoolValue;
    constexpr int kTries = 5;   // ReadBoolLayout's probe: base, -4, +4, +8, -8
    struct Probe {
        uint8_t quads[kTries][4] = {};
        bool    ok[kTries] = { true, true, true, true, true };
    };
    auto pick = [&](const Probe& p, BoolBits& out) { return PickBoolBits(p.quads, p.ok, kTries, out); };
    auto set = [](Probe& p, int i, uint8_t a, uint8_t b, uint8_t c, uint8_t d) {
        p.quads[i][0] = a; p.quads[i][1] = b; p.quads[i][2] = c; p.quads[i][3] = d;
    };

    // A native bool at the probe's base: the whole byte, written 0x01 / 0x00.
    {
        Probe p; set(p, 0, 1, 0, 0x01, 0xFF);
        BoolBits b;
        const bool ok = pick(p, b);
        EXPECT("BOOLBITS ⭐: a native bool (1 / 0 / 01 / FF) resolves", ok);
        EXPECT("BOOLBITS ⭐: ...to the whole byte at ByteOffset 0, true writing 0x01",
               ok && b.byteOff == 0 && b.fieldMask == 0xFF && b.byteMask == 0x01);
    }
    // ...and at a fallback offset, when nothing packed is anywhere.
    {
        Probe p; set(p, 0, 7, 7, 7, 7); set(p, 1, 1, 0, 0x01, 0xFF);
        BoolBits b;
        EXPECT("BOOLBITS ⭐: a native layout at a fallback offset resolves", pick(p, b) && b.fieldMask == 0xFF);
    }
    // A packed bool: exactly what the probe has always taken.
    {
        Probe p; set(p, 0, 1, 2, 0x04, 0x04);
        BoolBits b;
        EXPECT("BOOLBITS control: a packed bool resolves to its byte and bit",
               pick(p, b) && b.byteOff == 2 && b.fieldMask == 0x04 && b.byteMask == 0x04);
    }
    // A packed layout anywhere wins over a native one earlier in the probe: a packed bool never changes its read.
    {
        Probe p; set(p, 0, 1, 0, 0x01, 0xFF); set(p, 2, 1, 3, 0x80, 0x80);
        BoolBits b;
        EXPECT("BOOLBITS control: a packed layout at a later offset still wins",
               pick(p, b) && b.byteOff == 3 && b.fieldMask == 0x80 && b.byteMask == 0x80);
    }
    // Refused, as before: what a missed probe reads, fill, and the packed rule's own limits.
    {
        BoolBits b;
        Probe zero;
        EXPECT("BOOLBITS: all-zero (a missed probe) is refused", !pick(zero, b));
        Probe ff; for (int i = 0; i < kTries; ++i) set(ff, i, 1, 0, 0xFF, 0xFF);
        EXPECT("BOOLBITS: an all-0xFF read is refused (ByteMask is held to 0x01)", !pick(ff, b));
        Probe mask0; set(mask0, 0, 1, 0, 0, 0);
        EXPECT("BOOLBITS: FieldSize 1 with mask 0 is refused -- never a whole-byte write", !pick(mask0, b));
        Probe off; set(off, 0, 1, 2, 0x01, 0xFF);
        EXPECT("BOOLBITS: FieldMask 0xFF at a non-zero ByteOffset is refused", !pick(off, b));
        Probe wide; set(wide, 0, 4, 0, 0xFF, 0xFF);
        EXPECT("BOOLBITS: a 4-byte bool is refused", !pick(wide, b));
        Probe bo8; set(bo8, 0, 1, 8, 0x01, 0x01);
        EXPECT("BOOLBITS control: a ByteOffset past the bitfield word is refused, as before", !pick(bo8, b));
        Probe bm2; set(bm2, 0, 1, 0, 0x03, 0x01);
        EXPECT("BOOLBITS control: a two-bit ByteMask is refused, as before", !pick(bm2, b));
        Probe faulted; set(faulted, 0, 1, 0, 0x01, 0xFF); faulted.ok[0] = false;
        EXPECT("BOOLBITS: a read that faulted is never taken", !pick(faulted, b));
    }

    // Writing and reading a native bool: the whole byte, 0x01 / 0x00, whatever it held.
    const BoolBits native{ 0, 0xFF, 0x01 };
    EXPECT_EQ_U64("BOOLBITS native: true over 0x00 writes 0x01", WriteBoolValue(0x00, native, true), 0x01);
    EXPECT_EQ_U64("BOOLBITS native: false over 0x01 writes 0x00", WriteBoolValue(0x01, native, false), 0x00);
    EXPECT_EQ_U64("BOOLBITS native: true never stamps 0xFF", WriteBoolValue(0xFF, native, true), 0x01);
    EXPECT_EQ_U64("BOOLBITS native: false clears a non-canonical true", WriteBoolValue(0x02, native, false), 0x00);
    EXPECT("BOOLBITS native: any non-zero byte reads true, as UE reads it", ReadBoolValue(0x02, native));
    EXPECT("BOOLBITS native: 0x00 reads false", !ReadBoolValue(0x00, native));
    // A packed bool: byte-identical to ApplyBoolBit, for every byte, bit and value.
    int differ = 0;
    for (int bit = 0; bit < 8; ++bit) {
        const uint8_t m = static_cast<uint8_t>(1u << bit);
        const BoolBits packed{ 0, m, m };
        for (int cur = 0; cur < 256; ++cur)
            for (bool v : { false, true })
                if (WriteBoolValue(static_cast<uint8_t>(cur), packed, v) != Solitar::ApplyBoolBit(static_cast<uint8_t>(cur), m, v)
                    || ReadBoolValue(static_cast<uint8_t>(cur), packed) != ((cur & m) != 0))
                    ++differ;
    }
    EXPECT("BOOLBITS control: a packed bool reads and writes exactly as ApplyBoolBit did", differ == 0);
}

// ----- Solitar::TrainerMaskFor (the mask get_trainer_offsets' god_bits bakes) -----
// [SOLIDE-NATIVE-BOOL] A native bool resolves, so its mask reaches the standalone trainer, whose Lua does its
// own single-bit arithmetic. setbit below is that Lua, step for step; CE's writeByte keeps the low 8 bits.
static void Test_Solitar_TrainerMaskFor() {
    using Solitar::BoolBits;
    using Solitar::TrainerMaskFor;
    auto setbit = [](uint8_t cur, unsigned mask, int want) -> uint8_t {
        const unsigned isSet = (cur / mask) % 2;
        if (want == 1 && isSet == 0) return static_cast<uint8_t>((cur + mask) & 0xFF);
        if (want == 0 && isSet == 1) return static_cast<uint8_t>((cur - mask) & 0xFF);
        return cur;
    };
    auto oneBit = [](unsigned m) { return m != 0 && (m & (m - 1)) == 0; };

    const BoolBits native{ 0, 0xFF, 0x01 };
    const unsigned nm = TrainerMaskFor(native);
    EXPECT_EQ_U64("TRAINERMASK ⭐: a native bool bakes its ByteMask, 0x01", nm, 0x01);
    EXPECT_EQ_U64("TRAINERMASK ⭐: ...so the trainer's ON over 0x00 writes 0x01, never 0xFF", setbit(0x00, nm, 1), 0x01);
    EXPECT_EQ_U64("TRAINERMASK ⭐: ...ON over 0x01 leaves it ON (not 0x100, stored as 0x00)", setbit(0x01, nm, 1), 0x01);
    EXPECT_EQ_U64("TRAINERMASK: ...OFF over 0x01 writes 0x00", setbit(0x01, nm, 0), 0x00);
    EXPECT_EQ_U64("TRAINERMASK: ...OFF over 0x00 leaves it 0x00", setbit(0x00, nm, 0), 0x00);

    // A packed bool bakes its own bit, and the trainer then writes what WriteBoolValue writes, for every byte.
    int wrongMask = 0, differ = 0;
    for (int bit = 0; bit < 8; ++bit) {
        const uint8_t m = static_cast<uint8_t>(1u << bit);
        const BoolBits packed{ 3, m, m };
        const unsigned pm = TrainerMaskFor(packed);
        if (pm != m || !oneBit(pm)) ++wrongMask;
        for (int cur = 0; cur < 256; ++cur)
            for (int want : { 0, 1 })
                if (setbit(static_cast<uint8_t>(cur), pm, want)
                    != Solitar::WriteBoolValue(static_cast<uint8_t>(cur), packed, want == 1))
                    ++differ;
    }
    EXPECT("TRAINERMASK control: a packed bool bakes its own bit", wrongMask == 0);
    EXPECT("TRAINERMASK control: ...and the trainer writes it exactly as WriteBoolValue does", differ == 0);
}

// ----- Solitar::MatchProtectionBool (generic invincibility-flag matcher) ---
// Polarity is the bug-prone part: a wrong value would ENABLE damage. Lock the
// keyword set + protect-value for each known flag, and confirm unrelated /
// ambiguous names (deal-damage, visibility) are NOT matched.

static void Test_Solitar_MatchProtectionBool() {
    bool p = false;
    // Positive (protect = true): set the flag ON for godmode.
    EXPECT("binvincible matched",  Solitar::MatchProtectionBool("binvincible", p));
    EXPECT("binvincible protect=true", p == true);
    EXPECT("bisinvulnerable matched", Solitar::MatchProtectionBool("bisinvulnerable", p));
    EXPECT("invulnerable protect=true (NOT read as vulnerable)", p == true);
    EXPECT("bisimmortal matched",  Solitar::MatchProtectionBool("bisimmortal", p));
    EXPECT("immortal protect=true", p == true);
    EXPECT("bmuteki matched",      Solitar::MatchProtectionBool("bmuteki", p));
    EXPECT("muteki protect=true",  p == true);
    EXPECT("bdamageimmune matched", Solitar::MatchProtectionBool("bdamageimmune", p));
    EXPECT("damageimmune protect=true", p == true);
    // Negative (protect = false): clear the flag for godmode.
    EXPECT("bcanbedamaged matched", Solitar::MatchProtectionBool("bcanbedamaged", p));
    EXPECT("canbedamaged protect=false", p == false);
    EXPECT("bcantakedamage matched", Solitar::MatchProtectionBool("bcantakedamage", p));
    EXPECT("cantakedamage protect=false", p == false);
    // Must NOT match: ambiguous deal-damage flags + unrelated bools.
    EXPECT("bcandamage NOT matched (deal-damage)", !Solitar::MatchProtectionBool("bcandamage", p));
    EXPECT("bnodamage NOT matched (ambiguous)",    !Solitar::MatchProtectionBool("bnodamage", p));
    EXPECT("bhidden NOT matched",   !Solitar::MatchProtectionBool("bhidden", p));
    EXPECT("bvisible NOT matched",  !Solitar::MatchProtectionBool("bvisible", p));
    EXPECT("breplicates NOT matched", !Solitar::MatchProtectionBool("breplicates", p));
}

// ----- Solide::MatchStealthField (stealth/detection-meter field scorer) --------
// A positive stem must score > 0; a config/limit name that merely CONTAINS a stem
// must be demoted; unrelated names must score 0.

static void Test_Solide_MatchStealthField() {
    using Solide::MatchStealthField;
    // Positive: detection/stealth vocabulary scores > 0.
    EXPECT("visibility scores",   MatchStealthField("visibility") > 0);
    EXPECT("detectionlevel scores", MatchStealthField("detectionlevel") > 0);
    EXPECT("noiselevel scores",   MatchStealthField("noiselevel") > 0);
    EXPECT("awareness scores",    MatchStealthField("awareness") > 0);
    EXPECT("stealthmeter scores", MatchStealthField("stealthmeter") > 0);
    EXPECT("concealment scores",  MatchStealthField("concealment") > 0);
    EXPECT("suspicion scores",    MatchStealthField("suspicion") > 0);
    // Negative demotion: a config/limit name ranks below the bare meter.
    EXPECT("maxvisibility demoted below visibility",
           MatchStealthField("maxvisibility") < MatchStealthField("visibility"));
    EXPECT("detectionradius demoted below detectionlevel",
           MatchStealthField("detectionradius") < MatchStealthField("detectionlevel"));
    // Unrelated names: no positive signal.
    EXPECT("health scores 0",   MatchStealthField("health") == 0);
    EXPECT("velocity scores 0", MatchStealthField("velocity") == 0);
    EXPECT("position scores 0", MatchStealthField("position") == 0);
}

// ----- Solide::IntWidthOf / IntRangeOf (held-integer width + SIGN) -----------
// The hazard this pins: reading Int8Property as UNSIGNED while writing it as
// signed means the re-assert worker's `read != target` drift check can never be
// satisfied for a negative hold — it rewrites the same byte every tick, forever,
// and tells the user the game is fighting it. The hold itself is
// driven by solide_force_test.
static void Test_Solide_IntWidthAndRange() {
    using Solide::IntWidthOf;
    using Solide::IntRangeOf;

    // THE case: Int8Property is SIGNED and one byte wide.
    EXPECT("Int8Property is 1 byte",  IntWidthOf("Int8Property").bytes == 1);
    EXPECT("Int8Property is SIGNED",  IntWidthOf("Int8Property").isSigned);
    // Its unsigned same-width siblings must NOT be dragged along with it.
    EXPECT("ByteProperty is 1 byte",  IntWidthOf("ByteProperty").bytes == 1);
    EXPECT("ByteProperty is unsigned", !IntWidthOf("ByteProperty").isSigned);

    EXPECT("IntProperty is 4 signed",
           IntWidthOf("IntProperty").bytes == 4 && IntWidthOf("IntProperty").isSigned);
    EXPECT("Int64Property is 8 signed",
           IntWidthOf("Int64Property").bytes == 8 && IntWidthOf("Int64Property").isSigned);

    // Anything else must report "not mine" rather than defaulting to a byte — the
    // old code's fall-through is what made an unknown type a silent 1-byte write.
    EXPECT("FloatProperty is not an int",  IntWidthOf("FloatProperty").bytes == 0);
    EXPECT("UInt32Property is not held",   IntWidthOf("UInt32Property").bytes == 0);
    EXPECT("empty type is not held",       IntWidthOf("").bytes == 0);

    double lo = 0, hi = 0;
    IntRangeOf(IntWidthOf("Int8Property"), lo, hi);
    EXPECT("int8 range is -128..127", lo == -128.0 && hi == 127.0);
    // -5 must be INSIDE the signed range (the value that never converged) and
    // 200 must be OUTSIDE it (the mirror case: it stored as -56 and the unsigned
    // read agreed with the target, so the hold looked converged while the game
    // saw a different number).
    EXPECT("-5 holdable in int8", -5.0 >= lo && -5.0 <= hi);
    EXPECT("200 NOT holdable in int8", !(200.0 >= lo && 200.0 <= hi));

    IntRangeOf(IntWidthOf("ByteProperty"), lo, hi);
    EXPECT("uint8 range is 0..255", lo == 0.0 && hi == 255.0);
    EXPECT("-5 NOT holdable in uint8", !(-5.0 >= lo && -5.0 <= hi));
    EXPECT("200 holdable in uint8", 200.0 >= lo && 200.0 <= hi);

    IntRangeOf(IntWidthOf("IntProperty"), lo, hi);
    EXPECT("int32 range ends", lo == -2147483648.0 && hi == 2147483647.0);

    // A non-held type must produce an EMPTY range, so a caller that forgets to
    // check `bytes` rejects rather than writing a wrong width.
    IntRangeOf(IntWidthOf("FloatProperty"), lo, hi);
    EXPECT("non-int range is empty", lo == 0.0 && hi == 0.0);

    // The TYPE GATE and the width table are one list, not two that must agree. A
    // type IsIntType admits but IntWidthOf does not
    // know would be accepted by Force and then fail every read and write silently.
    EXPECT("gate admits Int8Property",    Solide::IsIntType("Int8Property"));
    EXPECT("gate admits ByteProperty",    Solide::IsIntType("ByteProperty"));
    // No engine emits UInt8Property (uint8 is ByteProperty) [UINT8PROP-DEAD].
    EXPECT("gate rejects UInt8Property",  !Solide::IsIntType("UInt8Property"));
    EXPECT("gate admits IntProperty",     Solide::IsIntType("IntProperty"));
    EXPECT("gate admits Int64Property",   Solide::IsIntType("Int64Property"));
    EXPECT("gate rejects FloatProperty",  !Solide::IsIntType("FloatProperty"));
    EXPECT("gate rejects UInt32Property", !Solide::IsIntType("UInt32Property"));
    EXPECT("gate rejects StrProperty",    !Solide::IsIntType("StrProperty"));
}

// ----- Neu: UEnum::Names layout (legacy TArray vs UE5.6+ FNameData) -----------
// Synthetic memory: register buffers at chosen virtual addresses; the read
// callback serves bytes from registered ranges and FAILS for any unmapped
// address — exactly mirroring Macht::ReadSafe on game memory, so the parser's
// pointer-readability checks (the format disambiguator) are exercised WITHOUT a
// live process or FNamePool. Names are stored as raw int32 FName comparison
// indices (string resolution is Serie's job, not Neu's).
struct NeuFakeMem {
    std::vector<std::pair<uintptr_t, std::vector<uint8_t>>> regions;
    void Put(uintptr_t addr, const void* data, size_t n) {
        std::vector<uint8_t> b(n);
        std::memcpy(b.data(), data, n);
        regions.emplace_back(addr, std::move(b));
    }
    bool Read(uintptr_t a, void* o, size_t n) const {
        for (const auto& r : regions) {
            if (a >= r.first && (a - r.first) + n <= r.second.size()) {
                std::memcpy(o, r.second.data() + (a - r.first), n);
                return true;
            }
        }
        return false;
    }
};

// Legacy TArray<TPair<FName,int64>> header (padded to 0x20 so +0x10 is readable,
// like a real UEnum where CppForm/EnumFlags follow the array) + interleaved data.
static void NeuPutLegacy(NeuFakeMem& fm, uintptr_t region, uintptr_t dataAddr,
                         const std::vector<std::pair<int32_t,int64_t>>& es, int fnameStride) {
    const size_t entryStride = static_cast<size_t>(fnameStride) + 8;
    std::vector<uint8_t> data(es.size() * entryStride, 0);
    for (size_t i = 0; i < es.size(); ++i) {
        std::memcpy(&data[i*entryStride], &es[i].first, 4);                            // FName idx @ +0
        std::memcpy(&data[i*entryStride + fnameStride], &es[i].second, 8);             // int64 value @ +stride
    }
    fm.Put(dataAddr, data.data(), data.size());
    uint8_t hdr[0x20] = {};
    uint64_t dataU = dataAddr;       std::memcpy(hdr + 0, &dataU, 8);
    int32_t num = (int32_t)es.size(); std::memcpy(hdr + 8, &num, 4);
    int32_t maxN = (int32_t)es.size(); std::memcpy(hdr + 12, &maxN, 4);  // ArrayMax
    fm.Put(region, hdr, sizeof(hdr));
}

// UE5.6+ FNameData {tagged FName*, tagged int64*, int32 NumValues} + parallel arrays.
static void NeuPutFNameData(NeuFakeMem& fm, uintptr_t region, uintptr_t namesAddr,
                            uintptr_t valuesAddr, const std::vector<std::pair<int32_t,int64_t>>& es,
                            int fnameStride, bool tagged) {
    std::vector<uint8_t> names(es.size() * fnameStride, 0);
    std::vector<uint8_t> vals(es.size() * 8, 0);
    for (size_t i = 0; i < es.size(); ++i) {
        std::memcpy(&names[i*fnameStride], &es[i].first, 4);  // FName idx at start of each FName slot
        std::memcpy(&vals[i*8], &es[i].second, 8);
    }
    fm.Put(namesAddr, names.data(), names.size());
    fm.Put(valuesAddr, vals.data(), vals.size());
    uint8_t hdr[0x18] = {};
    uint64_t tn = static_cast<uint64_t>(namesAddr)  | (tagged ? 1ull : 0ull);
    uint64_t tv = static_cast<uint64_t>(valuesAddr) | (tagged ? 1ull : 0ull);
    int32_t num = (int32_t)es.size();
    std::memcpy(hdr + 0,  &tn, 8);
    std::memcpy(hdr + 8,  &tv, 8);
    std::memcpy(hdr + 16, &num, 4);
    fm.Put(region, hdr, sizeof(hdr));
}

static void Test_Neu_Legacy_Basic() {
    NeuFakeMem fm;
    std::vector<std::pair<int32_t,int64_t>> es = {{10,0},{20,1},{30,2},{40,3}};
    NeuPutLegacy(fm, 0x10000000, 0x20000000, es, 8);
    auto rd = [&](uintptr_t a, void* o, size_t n){ return fm.Read(a, o, n); };

    Neu::EnumNamesLayout L;
    EXPECT("legacy detect",  Neu::DetectLayout(rd, 0x10000000, 8, 16384, L));
    EXPECT("legacy format",  L.format == Neu::EnumNamesFormat::Legacy);
    EXPECT_EQ_U64("legacy count", L.count, 4);
    int32_t idx = 0; int64_t v = 0;
    EXPECT("legacy entry0",  Neu::ReadEntry(rd, L, 0, idx, v));
    EXPECT_EQ_U64("legacy idx0", idx, 10);  EXPECT_EQ_U64("legacy val0", v, 0);
    Neu::ReadEntry(rd, L, 3, idx, v);
    EXPECT_EQ_U64("legacy idx3", idx, 40);  EXPECT_EQ_U64("legacy val3", v, 3);
    // BuildLayout with the known format (what the live reader uses) matches.
    Neu::EnumNamesLayout L2;
    EXPECT("legacy build", Neu::BuildLayout(rd, 0x10000000, Neu::EnumNamesFormat::Legacy, 8, 16384, L2));
    EXPECT_EQ_U64("legacy build count", L2.count, 4);
}

// ⛔ THE TWO CasePreservingName ANSWERS ARE DIFFERENT NUMBERS AND EASY TO CONFUSE.
// `Grimoire.h` states the rule -- SLOT 0x10 for a TPair<FName, 8-aligned-T> value offset,
// sizeof 0x0C for a step to an adjacent FName / an FScriptDelegate stride -- but both answers
// are spelled `bCasePreservingName ? … : 0x08` and the expression does not say which question
// it answers. The call sites go through the two named helpers instead; this pins the helpers.
//
// ⚠ `bCasePreservingName` has two writers inside a live 20-object vote and nothing can force it
// true, so no game exercises the true branch: only a test can go red on it.
static void Test_UeVersionCodeBounds() {
    // The mapping itself.
    EXPECT("UeVersionCode: 5.0 -> 500", Grimoire::UeVersionCode(5, 0) == 500);
    EXPECT("UeVersionCode: 5.4 -> 504", Grimoire::UeVersionCode(5, 4) == 504);
    EXPECT("UeVersionCode: 5.9 -> 509 (the top of the UE5 band)",
           Grimoire::UeVersionCode(5, 9) == 509);
    EXPECT("UeVersionCode: 4.11 -> 411 (MIN_SUPPORTED_UE_VERSION)",
           Grimoire::UeVersionCode(4, 11) == 411);
    EXPECT("UeVersionCode: 4.27 -> 427 (the top of the UE4 band)",
           Grimoire::UeVersionCode(4, 27) == 427);

    // ⭐ The bounds are the load-bearing half: they are what stops a GAME's version being read as
    // an ENGINE version. Every literal below is a real game's ProductVersion.
    EXPECT("UeVersionCode: OCTOPATH's 1.0 is NOT an engine version", Grimoire::UeVersionCode(1, 0) == 0);
    EXPECT("UeVersionCode: DQ7R's 1.1 is NOT an engine version", Grimoire::UeVersionCode(1, 1) == 0);
    EXPECT("UeVersionCode: Elliot's 1.2 is NOT an engine version", Grimoire::UeVersionCode(1, 2) == 0);
    EXPECT("UeVersionCode: Titan Quest II's 63339.64744 is NOT an engine version",
           Grimoire::UeVersionCode(63339, 64744) == 0);

    // Just past each band, and the pre-UE4 major.
    EXPECT("UeVersionCode: 5.10 is out of band (UE_MAX_UE5_MINOR)", Grimoire::UeVersionCode(5, 10) == 0);
    EXPECT("UeVersionCode: 4.28 is out of band (UE_MAX_UE4_MINOR)", Grimoire::UeVersionCode(4, 28) == 0);
    EXPECT("UeVersionCode: UE3 majors are rejected, NOT mapped to the sentinel here",
           Grimoire::UeVersionCode(3, 0) == 0);
    EXPECT("UeVersionCode: major 6 is rejected until a band is added for it",
           Grimoire::UeVersionCode(6, 0) == 0);

    // Every entry of the harvested oracle must map, or the arithmetic has drifted from Epic's
    // real binaries. Values from tools/ue-crc-oracle.json (8 installed UE Editors).
    struct { uint32_t maj, min, want; } kOracle[] = {
        {4, 11, 411}, {4, 15, 415}, {4, 18, 418}, {4, 23, 423},
        {4, 27, 427}, {5, 4, 504},  {5, 7, 507},  {5, 8, 508},
    };
    for (const auto& o : kOracle)
        EXPECT("UeVersionCode: oracle entry maps", Grimoire::UeVersionCode(o.maj, o.min) == o.want);
}

// [VER-410-GATE] The engine's build string in a VERSIONINFO. Every positive below is a ProductVersion read
// off a real exe on this machine, except the 4.9 one, which is the 4.10 shape at the next version down.
static void Test_EngineBuildStringCode() {
    using Grimoire::EngineBuildStringCode;
    // Version first, full branch -- the branch names the release again.
    EXPECT("EngineBuildString: IS Defense (4.10.2) -> 410",
           EngineBuildStringCode("4.10.2-0+++depot+UE4-Releases+4.10") == 410);
    EXPECT("EngineBuildString: the launcher's 4.10.4 UE4Game -> 410",
           EngineBuildStringCode("4.10.4-2872498+++depot+UE4-Releases+4.10") == 410);
    EXPECT("EngineBuildString: the same shape at 4.9 -> 409",
           EngineBuildStringCode("4.9.2-0+++depot+UE4-Releases+4.9") == 409);
    EXPECT("EngineBuildString: the launcher's 4.18.3 CrashReportClient, the later full branch -> 418",
           EngineBuildStringCode("4.18.3-3832480+++UE4+Release-4.18") == 418);
    // Version first, simplified branch.
    EXPECT("EngineBuildString: NEKOPALIVE and its CrashReportClient (4.11) -> 411",
           EngineBuildStringCode("4.11.0-0+UE4") == 411);
    // Branch first.
    EXPECT("EngineBuildString: Extinction (4.15) -> 415", EngineBuildStringCode("++UE4+Release-4.15-CL-0") == 415);
    EXPECT("EngineBuildString: the 4.15.3 corpus build -> 415",
           EngineBuildStringCode("++UE4+Release-4.15-CL-3450819") == 415);
    EXPECT("EngineBuildString: UE4Game 4.18 -> 418", EngineBuildStringCode("++UE4+Release-4.18-CL-3832480") == 418);
    EXPECT("EngineBuildString: DropIn 4.27.2 -> 427", EngineBuildStringCode("++UE4+Release-4.27-CL-18319896") == 427);

    // Not a build string: a version the game team could have typed.
    EXPECT("EngineBuildString: a bare 4.10.1 is 0", EngineBuildStringCode("4.10.1") == 0);
    EXPECT("EngineBuildString: a bare 4.10.3 is 0", EngineBuildStringCode("4.10.3") == 0);
    EXPECT("EngineBuildString: the four-part 4.10.2.0 is 0", EngineBuildStringCode("4.10.2.0") == 0);
    EXPECT("EngineBuildString: Gal*Gun's 1.0.10897.0 is 0", EngineBuildStringCode("1.0.10897.0") == 0);
    EXPECT("EngineBuildString: the b25a marker's 4.5.0.0 is 0", EngineBuildStringCode("4.5.0.0") == 0);
    EXPECT("EngineBuildString: the empty string is 0", EngineBuildStringCode("") == 0);
    // The right shape, the wrong branch.
    EXPECT("EngineBuildString: a full branch naming another release (4.9 after 4.10.2) is 0",
           EngineBuildStringCode("4.10.2-0+++depot+UE4-Releases+4.9") == 0);
    EXPECT("EngineBuildString: the later full branch naming another release (4.11 after 4.10.2) is 0",
           EngineBuildStringCode("4.10.2-0+++UE4+Release-4.11") == 0);
    EXPECT("EngineBuildString: a branch the game named (no UE4) is 0", EngineBuildStringCode("4.10.2-0+MyGame") == 0);
    EXPECT("EngineBuildString: a full branch naming another major is 0",
           EngineBuildStringCode("4.10.2-0+++depot+UE5-Releases+4.10") == 0);
    // [VER-410-GATE] The release the full branch repeats must carry the leading MAJOR too, not just the minor.
    EXPECT("EngineBuildString: a full branch repeating 5.10 after 4.10.2 is 0",
           EngineBuildStringCode("4.10.2-0+++depot+UE4-Releases+5.10") == 0);
    EXPECT("EngineBuildString: a simplified branch naming another major is 0",
           EngineBuildStringCode("4.11.0-0+UE5") == 0);
    EXPECT("EngineBuildString: a branch-first string naming another major is 0",
           EngineBuildStringCode("++UE4+Release-5.4-CL-0") == 0);
    // The digit boundary on a minor: `+4.1` is not 4.10, and 4.100 is not 4.10 either.
    EXPECT("EngineBuildString: a full branch `+4.1` after 4.10.2 is 0",
           EngineBuildStringCode("4.10.2-0+++depot+UE4-Releases+4.1") == 0);
    EXPECT("EngineBuildString: a leading 4.1 against a branch 4.10 is 0",
           EngineBuildStringCode("4.1.0-0+++depot+UE4-Releases+4.10") == 0);
    EXPECT("EngineBuildString: 4.100 is 0", EngineBuildStringCode("4.100.0-0+UE4") == 0);
    // Truncated or trailing text.
    EXPECT("EngineBuildString: no changelist is 0", EngineBuildStringCode("4.10.2-+UE4") == 0);
    EXPECT("EngineBuildString: a branch-first string without -CL- is 0",
           EngineBuildStringCode("++UE4+Release-4.15") == 0);
    EXPECT("EngineBuildString: trailing text after a full branch is 0",
           EngineBuildStringCode("4.10.2-0+++depot+UE4-Releases+4.10x") == 0);
    EXPECT("EngineBuildString: a trailing space after a simplified branch is 0",
           EngineBuildStringCode("4.11.0-0+UE4 ") == 0);
    // [VER-410-GATE] The branch-first shape ends at its changelist, as the others end at their branch.
    EXPECT("EngineBuildString: trailing text after a branch-first changelist is 0",
           EngineBuildStringCode("++UE4+Release-4.15-CL-0x") == 0);
    EXPECT("EngineBuildString: a trailing space after a branch-first changelist is 0",
           EngineBuildStringCode("++UE4+Release-4.15-CL-0 ") == 0);
}

// [VER-410-GATE] What may refuse the scan: a reading below the floor, and a second signal naming the same version.
static void Test_SubFloorReadingCorroborated() {
    using Grimoire::SubFloorReadingCorroborated;
    const char* isDefense = "4.10.2-0+++depot+UE4-Releases+4.10";
    EXPECT("SubFloor: IS Defense's 410 with its own build string is corroborated",
           SubFloorReadingCorroborated(410, isDefense, 0));
    EXPECT("SubFloor: 410 with a CrashReportClient agreeing is corroborated", SubFloorReadingCorroborated(410, "", 410));
    EXPECT("SubFloor: 409 with its own build string is corroborated",
           SubFloorReadingCorroborated(409, "4.9.2-0+++depot+UE4-Releases+4.9", 0));

    EXPECT("SubFloor: 410 with a bare 4.10.3 string is not", !SubFloorReadingCorroborated(410, "4.10.3", 0));
    EXPECT("SubFloor: the b25a marker (405, 4.5.0.0) is not", !SubFloorReadingCorroborated(405, "4.5.0.0", 0));
    EXPECT("SubFloor: 410 with a build string naming 4.11 is not",
           !SubFloorReadingCorroborated(410, "4.11.0-0+UE4", 0));
    EXPECT("SubFloor: 410 with a CrashReportClient saying 411 is not", !SubFloorReadingCorroborated(410, "", 411));
    EXPECT("SubFloor: no reading at all is not", !SubFloorReadingCorroborated(0, "", 0));
    // At or above the floor nothing needs corroborating, however strong the second signal is.
    EXPECT("SubFloor: 427 with a matching build string is not a sub-floor reading",
           !SubFloorReadingCorroborated(427, "++UE4+Release-4.27-CL-18319896", 0));
    EXPECT("SubFloor: the floor itself (411, both signals) is not a sub-floor reading",
           !SubFloorReadingCorroborated(411, "4.11.0-0+UE4", 411));
}

// [UE-OVERRIDE-411] The too-old refusal names the override as the way out, so it must reach the support floor.
static void Test_UeVersionOverrideAccepted() {
    using Grimoire::UeVersionOverrideAccepted;
    const int floor = static_cast<int>(Grimoire::MIN_SUPPORTED_UE_VERSION);
    EXPECT("Override: 0 clears an override", UeVersionOverrideAccepted(0));
    EXPECT("Override: the support floor itself is accepted", UeVersionOverrideAccepted(floor));
    EXPECT("Override: one below the support floor is not", !UeVersionOverrideAccepted(floor - 1));
    for (int v = 411; v <= 417; ++v)
        EXPECT("Override: 4.11-4.17 (NEKOPALIVE, Fantasynth, Extinction) can be set by hand",
               UeVersionOverrideAccepted(v));
    EXPECT("Override: 4.18 still is", UeVersionOverrideAccepted(418));
    EXPECT("Override: 4.27 still is", UeVersionOverrideAccepted(427));
    EXPECT("Override: 5.9 (the top of the UE5 band) still is", UeVersionOverrideAccepted(509));
    EXPECT("Override: 4.10 is not", !UeVersionOverrideAccepted(410));
    EXPECT("Override: the pre-UE4 sentinel is not", !UeVersionOverrideAccepted(
        static_cast<int>(Grimoire::PRE_UE4_SENTINEL_VERSION)));
    EXPECT("Override: past the UE5 band is not", !UeVersionOverrideAccepted(510));
    EXPECT("Override: a negative version is not", !UeVersionOverrideAccepted(-1));
}

static void Test_CrashReportCandidates() {
    // The standard packaged layout: <root>/<Project>/Binaries/Win64/Game.exe, engine binaries at
    // <root>/Engine/Binaries/Win64/. The correct answer is three levels up.
    const std::wstring exe = L"D:\\SteamLibrary\\steamapps\\common\\P3R\\P3R\\Binaries\\Win64\\P3R.exe";
    std::vector<std::wstring> c = Grimoire::CrashReportCandidates(exe);
    const std::wstring want =
        L"D:\\SteamLibrary\\steamapps\\common\\P3R\\Engine\\Binaries\\Win64\\CrashReportClient.exe";
    bool found = false;
    for (const auto& s : c) if (s == want) found = true;
    EXPECT("CrashReportCandidates: the real P3R path is produced", found);
    EXPECT("CrashReportCandidates: nearest ancestor first -- the exe's own dir leads",
           !c.empty() && c[0].find(L"Win64\\Binaries") == std::wstring::npos
           && c[0].rfind(L"D:\\SteamLibrary\\steamapps\\common\\P3R\\P3R\\Binaries\\Win64\\Engine", 0) == 0);

    // Win32 is offered beside every Win64 -- older titles ship a 32-bit CrashReportClient.
    size_t w32 = 0;
    for (const auto& s : c) if (s.find(L"Win32") != std::wstring::npos) ++w32;
    EXPECT("CrashReportCandidates: a Win32 candidate accompanies every Win64 one",
           w32 * 2 == c.size());

    // ⚠ Bounded. An unbounded walk-up would probe the drive root and every folder on the way.
    EXPECT("CrashReportCandidates: at most CRC_MAX_ANCESTORS levels are probed",
           c.size() <= static_cast<size_t>(Grimoire::CRC_MAX_ANCESTORS) * 2);

    // Forward slashes are accepted -- paths reach us from GetModuleFileNameW but also from tests
    // and configs.
    EXPECT("CrashReportCandidates: forward slashes are a separator too",
           !Grimoire::CrashReportCandidates(L"D:/Games/X/Binaries/Win64/X.exe").empty());

    // Degenerate inputs must not walk off the top of the tree.
    EXPECT("CrashReportCandidates: a bare filename yields nothing",
           Grimoire::CrashReportCandidates(L"Game.exe").empty());
    std::vector<std::wstring> root = Grimoire::CrashReportCandidates(L"D:\\Game.exe");
    EXPECT("CrashReportCandidates: a drive root stops the walk rather than probing above it",
           root.empty());
}

static void Test_DynOff_FNameSlotVsSizeof() {
    const bool saved = DynOff::bCasePreservingName;

    DynOff::bCasePreservingName = false;
    EXPECT("FName: sizeof is 8 when not case-preserving", DynOff::SizeofFName() == 0x08);
    EXPECT("FName: the 8-aligned slot is 8 too -- the two questions COINCIDE here",
           DynOff::FNameSlotIn8Aligned() == 0x08);
    EXPECT("FName: ...which is why a wrong site is invisible on every title measured so far",
           DynOff::SizeofFName() == DynOff::FNameSlotIn8Aligned());

    DynOff::bCasePreservingName = true;
    EXPECT("FName: sizeof is 0xC under CasePreservingName (3x int32, alignof 4, NO trailing pad)",
           DynOff::SizeofFName() == 0x0C);
    EXPECT("FName: the slot is 0x10 -- padded by the 8-aligned member that FOLLOWS it",
           DynOff::FNameSlotIn8Aligned() == 0x10);
    EXPECT("FName: and they DIVERGE by exactly the 4 bytes of that padding",
           DynOff::FNameSlotIn8Aligned() - DynOff::SizeofFName() == 4);
    // The regression guard proper: 0x10 must never be reachable as a SIZE.
    EXPECT("FName: sizeof is never 0x10 -- that value is the UObject Name->Outer slot",
           DynOff::SizeofFName() != 0x10);

    DynOff::bCasePreservingName = saved;
}

static void Test_Neu_Legacy_CasePreserving() {
    NeuFakeMem fm;
    std::vector<std::pair<int32_t,int64_t>> es = {{5,0},{6,1},{7,2}};
    // The WRITER still lays out the real padded pair: value @ +0x10, stride 0x18. The
    // READER below is handed only sizeof(FName)=0xC and must derive that padding
    // itself -- so this is a real test, not a tautology.
    NeuPutLegacy(fm, 0x10000000, 0x20000000, es, 0x10);
    auto rd = [&](uintptr_t a, void* o, size_t n){ return fm.Read(a, o, n); };
    Neu::EnumNamesLayout L;
    EXPECT("legacy CPN detect", Neu::DetectLayout(rd, 0x10000000, 0x0C, 16384, L));
    int32_t idx = 0; int64_t v = 0;
    Neu::ReadEntry(rd, L, 2, idx, v);
    EXPECT_EQ_U64("legacy CPN idx2", idx, 7);  EXPECT_EQ_U64("legacy CPN val2", v, 2);
}

static void Test_Neu_FNameData_Basic() {
    NeuFakeMem fm;
    std::vector<std::pair<int32_t,int64_t>> es = {{100,0},{200,1},{300,2},{400,3},{500,4}};
    NeuPutFNameData(fm, 0x10000000, 0x30000000, 0x40000000, es, 8, /*tagged*/true);
    auto rd = [&](uintptr_t a, void* o, size_t n){ return fm.Read(a, o, n); };
    Neu::EnumNamesLayout L;
    EXPECT("fnd detect", Neu::DetectLayout(rd, 0x10000000, 8, 16384, L));
    EXPECT("fnd format", L.format == Neu::EnumNamesFormat::FNameData57);
    EXPECT_EQ_U64("fnd count", L.count, 5);
    EXPECT_EQ_U64("fnd namesPtr masked",  L.namesPtr,  0x30000000);  // tag bit stripped
    EXPECT_EQ_U64("fnd valuesPtr masked", L.valuesPtr, 0x40000000);
    int32_t idx = 0; int64_t v = 0;
    Neu::ReadEntry(rd, L, 0, idx, v);  EXPECT_EQ_U64("fnd idx0", idx, 100);  EXPECT_EQ_U64("fnd val0", v, 0);
    Neu::ReadEntry(rd, L, 4, idx, v);  EXPECT_EQ_U64("fnd idx4", idx, 500);  EXPECT_EQ_U64("fnd val4", v, 4);
}

static void Test_Neu_FNameData_CasePreserving() {
    NeuFakeMem fm;
    std::vector<std::pair<int32_t,int64_t>> es = {{11,0},{22,1},{33,2}};
    // Packed FName[]: the stride IS sizeof(FName), so writer and reader agree on 0xC.
    NeuPutFNameData(fm, 0x10000000, 0x30000000, 0x40000000, es, 0x0C, true);
    auto rd = [&](uintptr_t a, void* o, size_t n){ return fm.Read(a, o, n); };
    Neu::EnumNamesLayout L;
    EXPECT("fnd CPN detect", Neu::DetectLayout(rd, 0x10000000, 0x0C, 16384, L));
    int32_t idx = 0; int64_t v = 0;
    Neu::ReadEntry(rd, L, 1, idx, v);
    EXPECT_EQ_U64("fnd CPN idx1", idx, 22);  EXPECT_EQ_U64("fnd CPN val1", v, 1);
}

static void Test_Neu_FNameData_SparseValues() {
    // Proves we read the ACTUAL values array, not assume sequential [0,1,2,...].
    NeuFakeMem fm;
    std::vector<std::pair<int32_t,int64_t>> es = {{1,0},{2,1},{3,2},{4,4},{5,8},{6,255}};
    NeuPutFNameData(fm, 0x10000000, 0x30000000, 0x40000000, es, 8, true);
    auto rd = [&](uintptr_t a, void* o, size_t n){ return fm.Read(a, o, n); };
    Neu::EnumNamesLayout L;
    EXPECT("fnd sparse detect", Neu::DetectLayout(rd, 0x10000000, 8, 16384, L));
    int32_t idx = 0; int64_t v = 0;
    Neu::ReadEntry(rd, L, 3, idx, v);  EXPECT_EQ_U64("fnd sparse val3", v, 4);
    Neu::ReadEntry(rd, L, 4, idx, v);  EXPECT_EQ_U64("fnd sparse val4", v, 8);
    Neu::ReadEntry(rd, L, 5, idx, v);  EXPECT_EQ_U64("fnd sparse val5", v, 255);
}

static void Test_Neu_EntryNumber() {
    // [NAME-NUMBER-DROPPED-2026-12-23] Tier_1 and Tier_2 are one text with a number beside it.
    for (const bool packed : { false, true })
        for (const int fname : { 8, 12 }) {
            NeuFakeMem fm;
            const std::vector<std::pair<int32_t,int64_t>> es = {{10,0},{10,1},{10,2}};
            const int pairSlot = fname == 8 ? 8 : 16, stride = packed ? fname : pairSlot + 8;
            if (packed) NeuPutFNameData(fm, 0x10000000, 0x30000000, 0x40000000, es, fname, true);
            else        NeuPutLegacy(fm, 0x10000000, 0x30000000, es, pairSlot);
            const int at = fname == 8 ? 4 : 8;   // Number, after the display index where there is one
            for (int i = 0; i < 3; ++i) {   // in front: the first region that holds an address answers for it
                const int32_t n = i * 5;
                std::vector<uint8_t> b(4);
                std::memcpy(b.data(), &n, 4);
                fm.regions.insert(fm.regions.begin(), { 0x30000000 + static_cast<uintptr_t>(i * stride + at), b });
            }
            auto rd = [&](uintptr_t a, void* o, size_t n){ return fm.Read(a, o, n); };
            Neu::EnumNamesLayout L;
            EXPECT("enum number: layout", Neu::DetectLayout(rd, 0x10000000, fname, 16384, L));
            for (int i = 0; i < 3; ++i) EXPECT_EQ_U64("enum number", Neu::ReadEntryNumber(rd, L, i, at), i * 5);
            EXPECT_EQ_U64("enum number: before the first", Neu::ReadEntryNumber(rd, L, -1, at), 0);
            EXPECT_EQ_U64("enum number: past the last", Neu::ReadEntryNumber(rd, L, 3, at), 0);
            L.fnameSize = at + 3;
            EXPECT_EQ_U64("enum number: a name too small for one has none", Neu::ReadEntryNumber(rd, L, 1, at), 0);
        }
    // UE 4.11-4.14: a uint8 value, and the pair's own stride.
    Neu::EnumNamesLayout B;
    B.count = 3; B.namesPtr = 0x1000; B.valueSize = 1; B.legacyStride = 16;
    EXPECT_EQ_U64("enum number: the byte pair's stride", Neu::EntryNameAddr(B, 2), 0x1020);
    EXPECT_EQ_U64("enum number: memory that does not read", Neu::ReadEntryNumber([](uintptr_t, void*, size_t) { return false; }, B, 1, 4), 0);
}

static void Test_Neu_TagBitMasked() {
    // Untagged (low bit 0) name/value pointers must still mask to the same base.
    NeuFakeMem fm;
    std::vector<std::pair<int32_t,int64_t>> es = {{7,0},{8,1}};
    NeuPutFNameData(fm, 0x10000000, 0x30000000, 0x40000000, es, 8, /*tagged*/false);
    auto rd = [&](uintptr_t a, void* o, size_t n){ return fm.Read(a, o, n); };
    Neu::EnumNamesLayout L;
    EXPECT("fnd untagged detect", Neu::DetectLayout(rd, 0x10000000, 8, 16384, L));
    EXPECT_EQ_U64("fnd untagged namesPtr", L.namesPtr, 0x30000000);
    int32_t idx = 0; int64_t v = 0;
    Neu::ReadEntry(rd, L, 1, idx, v);  EXPECT_EQ_U64("fnd untagged idx1", idx, 8);
}

static void Test_Neu_Disambiguation() {
    // A legacy header whose Num|Max 8-byte word masks into the pointer numeric
    // range but at UNMAPPED memory must still be read as Legacy — the FNameData
    // hypothesis is rejected because its "values pointer" won't dereference.
    NeuFakeMem fm;
    std::vector<std::pair<int32_t,int64_t>> es = {{10,0},{20,1}};
    const int stride = 8; const size_t entryStride = (size_t)stride + 8;
    std::vector<uint8_t> data(es.size() * entryStride, 0);
    for (size_t i = 0; i < es.size(); ++i) {
        std::memcpy(&data[i*entryStride], &es[i].first, 4);
        std::memcpy(&data[i*entryStride + stride], &es[i].second, 8);
    }
    fm.Put(0x20000000, data.data(), data.size());
    // Num=2, Max=0x55 -> w1 = 0x0000005500000002; (&~1) ~= 0x5500000002 is in the
    // pointer numeric range yet unmapped. Bait +0x10 with a plausible "NumValues".
    uint8_t hdr[0x18] = {};
    uint64_t dataU = 0x20000000;  std::memcpy(hdr + 0, &dataU, 8);
    int32_t num = 2, maxN = 0x55;  std::memcpy(hdr + 8, &num, 4);  std::memcpy(hdr + 12, &maxN, 4);
    int32_t bait = 2;              std::memcpy(hdr + 16, &bait, 4);
    fm.Put(0x10000000, hdr, sizeof(hdr));
    auto rd = [&](uintptr_t a, void* o, size_t n){ return fm.Read(a, o, n); };
    Neu::EnumNamesLayout L;
    EXPECT("disambig detect",       Neu::DetectLayout(rd, 0x10000000, 8, 16384, L));
    EXPECT("disambig picks Legacy", L.format == Neu::EnumNamesFormat::Legacy);
    EXPECT_EQ_U64("disambig count", L.count, 2);
}

// [VND583-04] UE 4.9-4.14: TArray<TPair<FName, uint8>> -- one value byte after the FName and
// padding the engine never writes (filled with 0xCD here, as a debug heap would).
static void NeuPutLegacyU8(NeuFakeMem& fm, uintptr_t region, uintptr_t dataAddr,
                           const std::vector<std::pair<int32_t,int>>& es, int fnameSize, int stride) {
    std::vector<uint8_t> data(es.size() * stride, 0xCD);
    for (size_t i = 0; i < es.size(); ++i) {
        std::memcpy(&data[i*stride], &es[i].first, 4);            // FName ComparisonIndex
        std::memset(&data[i*stride + 4], 0, fnameSize - 4);        // the FName's Number (+ DisplayIndex)
        data[i*stride + fnameSize] = static_cast<uint8_t>(es[i].second);   // the uint8 value
    }
    fm.Put(dataAddr, data.data(), data.size());
    uint8_t hdr[0x20] = {};
    uint64_t dataU = dataAddr;         std::memcpy(hdr + 0, &dataU, 8);
    int32_t num = (int32_t)es.size();  std::memcpy(hdr + 8, &num, 4);
    std::memcpy(hdr + 12, &num, 4);
    fm.Put(region, hdr, sizeof(hdr));
}

static void Test_Neu_Legacy_Uint8Values() {
    // Geometry: the value offset and the pair stride per width and alignof(FName).
    EXPECT_EQ_U64("VND583-04: int64 pair, FName 8 -> stride 16",      Neu::LegacyStrideFor(8, 8, 8), 16);
    EXPECT_EQ_U64("VND583-04: int64 pair, CPN FName 12 -> stride 24", Neu::LegacyStrideFor(12, 8, 4), 24);
    EXPECT_EQ_U64("VND583-04: uint8 pair, 8-aligned FName (4.11-4.14) -> 16", Neu::LegacyStrideFor(8, 1, 8), 16);
    EXPECT_EQ_U64("VND583-04: uint8 pair, 4-aligned FName (4.9/4.10) -> 12",  Neu::LegacyStrideFor(8, 1, 4), 12);
    EXPECT_EQ_U64("VND583-04: uint8 pair, CPN FName 12 -> 16, not 24",        Neu::LegacyStrideFor(12, 1, 4), 16);
    EXPECT_EQ_U64("VND583-04: uint8 value sits right after the FName", Neu::LegacyValueOffset(12, 1), 12);
    EXPECT_EQ_U64("VND583-04: int64 value sits at the next 8",         Neu::LegacyValueOffset(12, 8), 16);

    // The width decision.
    EXPECT("VND583-04: garbage above sequential low bytes proves uint8, whatever the version",
           Neu::PickLegacyValueSize(false, true, 418) == 1);
    EXPECT("VND583-04: zero padding (both agree) on 4.11 -> the source's uint8",
           Neu::PickLegacyValueSize(true, true, 411) == 1);
    EXPECT("VND583-04: no evidence on 4.14 -> uint8",  Neu::PickLegacyValueSize(false, false, 414) == 1);
    EXPECT("VND583-04: no evidence on 4.09 -> uint8",  Neu::PickLegacyValueSize(false, false, 409) == 1);
    EXPECT("VND583-04: 4.15 declared int64 -> 8",      Neu::PickLegacyValueSize(true, true, 415) == 8);
    EXPECT("VND583-04: 4.27 -> 8",                     Neu::PickLegacyValueSize(true, true, 427) == 8);
    EXPECT("VND583-04: an unknown version keeps 8",    Neu::PickLegacyValueSize(false, false, 0) == 8);

    // The read: ENetRole-shaped (values 0..4), uint8 column, 0xCD padding, stride 16.
    NeuFakeMem fm;
    std::vector<std::pair<int32_t,int>> es = {{10,0},{20,1},{30,2},{40,3},{50,4}};
    NeuPutLegacyU8(fm, 0x10000000, 0x20000000, es, 8, 16);
    auto rd = [&](uintptr_t a, void* o, size_t n){ return fm.Read(a, o, n); };
    Neu::EnumNamesLayout L;
    EXPECT("VND583-04: the uint8 table still parses as legacy", Neu::DetectLayout(rd, 0x10000000, 8, 16384, L));
    int32_t idx = 0; int64_t v = 0;
    Neu::ReadEntry(rd, L, 2, idx, v);
    EXPECT("VND583-04 the defect: an int64 read of a uint8 column carries the padding",
           idx == 30 && v == static_cast<int64_t>(0xCDCDCDCDCDCDCD02ull));
    EXPECT("VND583-04: ...so ENetRole's int64 column is NOT 0..n-1", !Neu::LegacyValuesSequential(rd, L, 8));
    EXPECT("VND583-04: ...and its low bytes ARE", Neu::LegacyValuesSequential(rd, L, 1));
    L.valueSize = 1;
    L.legacyStride = static_cast<int>(Neu::LegacyStrideFor(8, 1, 8));
    Neu::ReadEntry(rd, L, 2, idx, v);
    EXPECT("VND583-04: read as one byte, entry 2 is (30, 2)", idx == 30 && v == 2);
    Neu::ReadEntry(rd, L, 4, idx, v);
    EXPECT("VND583-04: read as one byte, entry 4 is (50, 4)", idx == 50 && v == 4);

    // 4.9/4.10 shape: 4-aligned FName, stride 12.
    NeuFakeMem fm12;
    NeuPutLegacyU8(fm12, 0x10000000, 0x20000000, es, 8, 12);
    auto rd12 = [&](uintptr_t a, void* o, size_t n){ return fm12.Read(a, o, n); };
    Neu::EnumNamesLayout L12;
    Neu::DetectLayout(rd12, 0x10000000, 8, 16384, L12);
    L12.valueSize = 1;
    L12.legacyStride = static_cast<int>(Neu::LegacyStrideFor(8, 1, 4));
    Neu::ReadEntry(rd12, L12, 3, idx, v);
    EXPECT("VND583-04: a 12-byte pair reads entry 3 as (40, 3)", idx == 40 && v == 3);
}

static void Test_Neu_Edge() {
    Neu::EnumNamesLayout L;
    auto rd_none = [](uintptr_t, void*, size_t){ return false; };
    EXPECT("edge all-fault -> false", !Neu::DetectLayout(rd_none, 0x10000000, 8, 16384, L));

    {   // count over the cap -> rejected
        NeuFakeMem fm;
        std::vector<std::pair<int32_t,int64_t>> es = {{1,0},{2,1},{3,2},{4,3},{5,4}};
        NeuPutLegacy(fm, 0x10000000, 0x20000000, es, 8);
        auto rd = [&](uintptr_t a, void* o, size_t n){ return fm.Read(a, o, n); };
        Neu::EnumNamesLayout L2;
        EXPECT("edge over-cap -> false", !Neu::DetectLayout(rd, 0x10000000, 8, /*maxCount*/3, L2));
    }
    {   // FNameData header present but the arrays are unmapped -> rejected
        NeuFakeMem fm;
        uint8_t hdr[0x18] = {};
        uint64_t tn = 0x30000000ull | 1, tv = 0x40000000ull | 1;  int32_t num = 3;
        std::memcpy(hdr + 0, &tn, 8);  std::memcpy(hdr + 8, &tv, 8);  std::memcpy(hdr + 16, &num, 4);
        fm.Put(0x10000000, hdr, sizeof(hdr));   // arrays intentionally NOT registered
        auto rd = [&](uintptr_t a, void* o, size_t n){ return fm.Read(a, o, n); };
        Neu::EnumNamesLayout L3;
        EXPECT("edge unmapped arrays -> false", !Neu::DetectLayout(rd, 0x10000000, 8, 16384, L3));
    }
    {   // the count is range-checked BEFORE the narrowing cast.
        //
        // Tested after the cast, as `static_cast<int32_t>(numNew) > maxCount`, the FNameData57
        // branch would let the entire upper half of the uint32 range slip past: 0x80000000 casts
        // to -2147483648, which is not greater than maxCount. `out.count` would then come back
        // NEGATIVE from a function whose contract is "parses sanely".
        //
        // The arrays ARE mapped here, so the only thing that can reject these headers is
        // the count check itself — a fixture with unmapped arrays would pass for the
        // wrong reason and prove nothing.
        NeuFakeMem fm;
        uint8_t names[64] = {}, vals[64] = {};
        fm.Put(0x30000000, names, sizeof(names));
        fm.Put(0x40000000, vals,  sizeof(vals));

        auto putHdr = [&](uintptr_t region, uint32_t rawCount) {
            uint8_t hdr[0x18] = {};
            uint64_t tn = 0x30000000ull | 1, tv = 0x40000000ull | 1;
            std::memcpy(hdr + 0,  &tn, 8);
            std::memcpy(hdr + 8,  &tv, 8);
            std::memcpy(hdr + 16, &rawCount, 4);
            fm.Put(region, hdr, sizeof(hdr));
        };
        auto rd = [&](uintptr_t a, void* o, size_t n){ return fm.Read(a, o, n); };

        // Sanity: the same fixture with a PLAUSIBLE count is accepted, so a rejection
        // below is about the count and not about the fixture being unreadable.
        putHdr(0x10000000, 4);
        Neu::EnumNamesLayout ok;
        EXPECT("AF1 control: a sane count on this fixture is accepted",
               Neu::BuildLayout(rd, 0x10000000, Neu::EnumNamesFormat::FNameData57, 8, 16384, ok)
               && ok.count == 4);

        // The sign-bit case, and the two neighbours that bracket it.
        //
        // A DISTINCT region per case, deliberately: NeuFakeMem::Put appends and Read
        // returns the FIRST region that covers the address, so re-using one address
        // would have silently re-read case 1 three times — a loop that reports three
        // passes while testing one value.
        const uint32_t cases[] = { 0x80000000u, 0xFFFFFFFFu, 0x7FFFFFFFu };
        uintptr_t region = 0x11000000;
        for (uint32_t raw : cases) {
            region += 0x1000;
            putHdr(region, raw);
            Neu::EnumNamesLayout bad;
            bool built = Neu::BuildLayout(rd, region,
                                          Neu::EnumNamesFormat::FNameData57, 8, 16384, bad);
            EXPECT("AF1: an implausible uint32 count is rejected", !built);
            // Belt and braces: even if some future change accepts one, it must never
            // publish a negative count — that is the value that reaches the callers.
            EXPECT("AF1: count is never negative", !built || bad.count > 0);
        }
    }
}

// ----- Orden::MatchGroup — multi-value group scan SDR matcher --------------
//
// Orden works on already-read Leaf structs (no memory functor) — the scanner
// produces the leaves, Orden does the pure combinatorial match. Helpers build
// synthetic leaves + multi-width slot targets via the SAME BuildNumericTargets
// machinery the live scan uses.

static Orden::Leaf OrdenLeaf(Radar::DataType width, int32_t pos,
                             const void* raw, size_t n, uint32_t descIdx = 0) {
    Orden::Leaf lf;
    lf.position      = pos;
    lf.width         = width;
    lf.descriptorIdx = descIdx;
    lf.elementIndex  = -1;
    std::memcpy(lf.bytes, raw, n);
    return lf;
}
static Orden::Leaf OrdenLeafI32(int32_t pos, int32_t v, uint32_t descIdx = 0) {
    return OrdenLeaf(Radar::DataType::Int32, pos, &v, 4, descIdx);
}
static Orden::Leaf OrdenLeafI16(int32_t pos, int16_t v) {
    return OrdenLeaf(Radar::DataType::Int16, pos, &v, 2);
}
static Orden::Leaf OrdenLeafFloat(int32_t pos, float v) {
    return OrdenLeaf(Radar::DataType::Float, pos, &v, 4);
}

static void Test_Orden_PerSlotCap() {
    // The cap decides what a LATER refine can re-read, and leaves arrive in field
    // declaration order (base class first). A cap of 8 therefore stores only AActor's
    // early fields for every DumperTestActor candidate, and a Changed refine prunes every
    // candidate to zero -- which reads as "group scan cannot see my property".
    std::vector<Orden::Leaf> leaves;
    for (int i = 0; i < 40; ++i) leaves.push_back(OrdenLeafI32(i * 4, 100 + i));

    Radar::NumericTargetSet lo, hi;
    Radar::BuildNumericTargets(Radar::DataType::NumericNoByte, "0",      lo);
    Radar::BuildNumericTargets(Radar::DataType::NumericNoByte, "100000", hi);
    Orden::SlotTarget st{};
    st.targets = &lo; st.st = Radar::ScanType::Between; st.targets2 = &hi;
    std::vector<Orden::SlotTarget> slots = { st, st };

    std::vector<Orden::SlotMatches> out;
    bool truncated = false;
    EXPECT("cap: 40 leaves still match",
           Orden::MatchGroup(leaves, slots, out, Orden::kDefaultPerSlotCap, &truncated));
    EXPECT("cap: every satisfying leaf kept (the refine re-reads this list)",
           out[0].leafIdx.size() == 40);
    EXPECT("cap: nothing dropped under the default", !truncated);

    std::vector<Orden::SlotMatches> capped;
    bool tr2 = false;
    Orden::MatchGroup(leaves, slots, capped, 8, &tr2);
    EXPECT("cap: an explicit small cap still bounds the list", capped[0].leafIdx.size() == 8);
    EXPECT("cap: and truncation is REPORTED, not silent", tr2);
}

static void Test_Orden_DistinctValues() {
    // Four numeric leaves at scattered offsets; four slots in a DIFFERENT order.
    // Mirrors the spec example: Str 24, Def 10, Dex 14, Int 8.
    std::vector<Orden::Leaf> leaves = {
        OrdenLeafI32(0x18, 8),    // Int  (smallest offset, last input slot)
        OrdenLeafI32(0x1C, 14),   // Dex
        OrdenLeafI32(0x20, 24),   // Str
        OrdenLeafI32(0x24, 10),   // Def
        OrdenLeafI32(0x2C, 99),   // unrelated leaf
    };
    Radar::NumericTargetSet t0, t1, t2, t3;
    Radar::BuildNumericTargets(Radar::DataType::NumericNoByte, "24", t0);
    Radar::BuildNumericTargets(Radar::DataType::NumericNoByte, "10", t1);
    Radar::BuildNumericTargets(Radar::DataType::NumericNoByte, "14", t2);
    Radar::BuildNumericTargets(Radar::DataType::NumericNoByte, "8",  t3);
    std::vector<Orden::SlotTarget> slots = {{&t0},{&t1},{&t2},{&t3}};

    std::vector<Orden::SlotMatches> out;
    EXPECT("group distinct match", Orden::MatchGroup(leaves, slots, out));
    EXPECT("group 4 slots", out.size() == 4);
    // Each value is unique -> each slot resolves to exactly one leaf (locked).
    EXPECT("slot0 (24) singleton", out[0].leafIdx.size() == 1);
    EXPECT("slot0 -> pos 0x20", leaves[out[0].leafIdx[0]].position == 0x20);
    EXPECT("slot3 (8) -> pos 0x18 (order-independent)",
           out[3].leafIdx.size() == 1 && leaves[out[3].leafIdx[0]].position == 0x18);
}

static void Test_Orden_MissingValueRejected() {
    // No leaf holds 10 -> the Def slot has zero matches -> reject whole block.
    std::vector<Orden::Leaf> leaves = {
        OrdenLeafI32(0x10, 24), OrdenLeafI32(0x14, 14), OrdenLeafI32(0x18, 8),
    };
    Radar::NumericTargetSet t0, t1, t2, t3;
    Radar::BuildNumericTargets(Radar::DataType::NumericNoByte, "24", t0);
    Radar::BuildNumericTargets(Radar::DataType::NumericNoByte, "10", t1);
    Radar::BuildNumericTargets(Radar::DataType::NumericNoByte, "14", t2);
    Radar::BuildNumericTargets(Radar::DataType::NumericNoByte, "8",  t3);
    std::vector<Orden::SlotTarget> slots = {{&t0},{&t1},{&t2},{&t3}};
    std::vector<Orden::SlotMatches> out;
    EXPECT("group missing value rejected", !Orden::MatchGroup(leaves, slots, out));
}

static void Test_Orden_DuplicateValuesSDR() {
    // Two slots want 24, one wants 10. Needs TWO distinct leaves holding 24.
    Radar::NumericTargetSet t24a, t24b, t10;
    Radar::BuildNumericTargets(Radar::DataType::NumericNoByte, "24", t24a);
    Radar::BuildNumericTargets(Radar::DataType::NumericNoByte, "24", t24b);
    Radar::BuildNumericTargets(Radar::DataType::NumericNoByte, "10", t10);
    std::vector<Orden::SlotTarget> slots = {{&t24a},{&t24b},{&t10}};

    {   // two leaves hold 24 -> distinct assignment exists
        std::vector<Orden::Leaf> leaves = {
            OrdenLeafI32(0x10, 24), OrdenLeafI32(0x14, 24), OrdenLeafI32(0x18, 10),
        };
        std::vector<Orden::SlotMatches> out;
        EXPECT("dup-value SDR ok (two 24s)", Orden::MatchGroup(leaves, slots, out));
    }
    {   // only ONE leaf holds 24 -> cannot satisfy both 24 slots
        std::vector<Orden::Leaf> leaves = {
            OrdenLeafI32(0x10, 24), OrdenLeafI32(0x18, 10),
        };
        std::vector<Orden::SlotMatches> out;
        EXPECT("dup-value SDR fail (one 24)", !Orden::MatchGroup(leaves, slots, out));
    }
}

// One number read at two widths is two leaves of one storage, and no two slots may both have it.
static void Test_Orden_OneStorageIsOneValue() {
    const int32_t v = 77;
    std::vector<Orden::Leaf> leaves = { OrdenLeafI16(0x6C, 77), OrdenLeaf(Radar::DataType::Int32, 0x6C, &v, 4) };
    leaves[0].storage = leaves[1].storage = 0x1006C;
    Radar::NumericTargetSet t;
    Radar::BuildNumericTargets(Radar::DataType::NumericNoByte, "77", t);
    Orden::SlotTarget st{};
    st.targets = &t;
    std::vector<Orden::SlotMatches> out;
    EXPECT("storage: one value does not fill two slots", !Orden::MatchGroup(leaves, { st, st }, out));
    EXPECT("storage: ...it fills one, and both readings are kept", Orden::MatchGroup(leaves, { st }, out) && out[0].leafIdx.size() == 2);
    leaves.push_back(OrdenLeafI16(0x8C, 77));
    leaves.back().storage = 0x1008C;
    EXPECT("storage: another place holds the second", Orden::MatchGroup(leaves, { st, st }, out) && out[1].leafIdx.size() == 3);
    // The cap counts places, not readings: the many widths of the first never hide the second.
    bool cut = true;
    EXPECT("storage: a cap of two places holds the three readings of two", Orden::MatchGroup(leaves, { st, st }, out, 2, &(cut = false)) && out[0].leafIdx.size() == 3 && !cut);
    EXPECT("storage: a cap of one keeps every reading of the first, and says it was cut",
           Orden::MatchGroup(leaves, { st }, out, 1, &(cut = false)) && out[0].leafIdx == std::vector<int>({ 0, 1 }) && cut);
    leaves[0].storage = leaves[1].storage = leaves[2].storage = 0;
    EXPECT("storage: unknown storages each count", Orden::MatchGroup(leaves, { st }, out, 2, &(cut = false)) && out[0].leafIdx.size() == 2 && cut);
    leaves.pop_back();
    EXPECT("storage: unknown storages are taken as different", Orden::MatchGroup(leaves, { st, st }, out));
}

static void Test_Orden_MultiWidthMatch() {
    // "24" must match the same value stored as Int16, Int32, or Float; "25" must not.
    Radar::NumericTargetSet t24, t25;
    Radar::BuildNumericTargets(Radar::DataType::NumericNoByte, "24", t24);
    Radar::BuildNumericTargets(Radar::DataType::NumericNoByte, "25", t25);

    std::vector<Orden::Leaf> leaves = {
        OrdenLeafI16(0x10, 24), OrdenLeafFloat(0x14, 24.0f), OrdenLeafI32(0x18, 24),
    };
    {   // two slots both want 24 -> match against the int16 + float + int32 pool
        std::vector<Orden::SlotTarget> slots = {{&t24},{&t24}};
        std::vector<Orden::SlotMatches> out;
        EXPECT("multi-width 24 matches", Orden::MatchGroup(leaves, slots, out));
        EXPECT("multi-width slot0 has >=2 leaves", out[0].leafIdx.size() >= 2);
    }
    {   // 25 is absent at every width
        std::vector<Orden::SlotTarget> slots = {{&t25},{&t24}};
        std::vector<Orden::SlotMatches> out;
        EXPECT("multi-width 25 absent rejected", !Orden::MatchGroup(leaves, slots, out));
    }
}

static void Test_Orden_ConvergenceAndAssignment() {
    // HasDistinctAssignment directly models refine convergence: as per-slot lists
    // shrink they stay feasible until one empties.
    std::vector<Orden::SlotMatches> m(2);
    m[0].leafIdx = {0, 1};
    m[1].leafIdx = {1};
    EXPECT("SDR feasible before convergence", Orden::HasDistinctAssignment(m, 2));
    // Refine locks slot1->leaf1, forcing slot0->leaf0 (still feasible).
    m[0].leafIdx = {0};
    EXPECT("SDR feasible after lock", Orden::HasDistinctAssignment(m, 2));
    // Both collapse onto the same single leaf -> no distinct assignment.
    m[0].leafIdx = {1};
    EXPECT("SDR infeasible on collision", !Orden::HasDistinctAssignment(m, 2));
    // An emptied slot (its value vanished on refine) -> reject.
    m[0].leafIdx.clear();
    EXPECT("SDR infeasible on empty slot", !Orden::HasDistinctAssignment(m, 2));
}

static void Test_Orden_OrderedFirstScan() {
    // Per-slot ordered predicates on the FIRST scan (Bigger / Smaller),
    // routed through Radar::ComparePredicate by LeafSatisfiesSlot. Leaves at
    // Str 24, Def 10.
    std::vector<Orden::Leaf> leaves = {
        OrdenLeafI32(0x10, 24), OrdenLeafI32(0x14, 10),
    };
    Radar::NumericTargetSet t20, t15, t30;
    Radar::BuildNumericTargets(Radar::DataType::NumericNoByte, "20", t20);
    Radar::BuildNumericTargets(Radar::DataType::NumericNoByte, "15", t15);
    Radar::BuildNumericTargets(Radar::DataType::NumericNoByte, "30", t30);
    {   // slot0: > 20 (24 ok), slot1: < 15 (10 ok) -> distinct match
        std::vector<Orden::SlotTarget> slots = {
            { &t20, Radar::ScanType::Bigger,  Radar::RoundMode::Round },
            { &t15, Radar::ScanType::Smaller, Radar::RoundMode::Round },
        };
        std::vector<Orden::SlotMatches> out;
        EXPECT("group ordered first-scan match", Orden::MatchGroup(leaves, slots, out));
    }
    {   // slot0: > 30 -> no leaf qualifies -> reject the whole block
        std::vector<Orden::SlotTarget> slots = {
            { &t30, Radar::ScanType::Bigger,  Radar::RoundMode::Round },
            { &t15, Radar::ScanType::Smaller, Radar::RoundMode::Round },
        };
        std::vector<Orden::SlotMatches> out;
        EXPECT("group ordered first-scan reject (no leaf > 30)",
               !Orden::MatchGroup(leaves, slots, out));
    }
}

static void Test_Orden_BetweenFirstScan() {
    // Per-slot Between (inclusive range) on the first scan — needs both the
    // lower (`targets`) and upper (`targets2`) bound. Leaves Str 24, Def 10.
    std::vector<Orden::Leaf> leaves = {
        OrdenLeafI32(0x10, 24), OrdenLeafI32(0x14, 10),
    };
    Radar::NumericTargetSet lo20, hi30, lo5, hi12, hi8;
    Radar::BuildNumericTargets(Radar::DataType::NumericNoByte, "20", lo20);
    Radar::BuildNumericTargets(Radar::DataType::NumericNoByte, "30", hi30);
    Radar::BuildNumericTargets(Radar::DataType::NumericNoByte, "5",  lo5);
    Radar::BuildNumericTargets(Radar::DataType::NumericNoByte, "12", hi12);
    Radar::BuildNumericTargets(Radar::DataType::NumericNoByte, "8",  hi8);
    {   // slot0 in [20,30] (24 ok), slot1 in [5,12] (10 ok) -> distinct match
        std::vector<Orden::SlotTarget> slots = {
            { &lo20, Radar::ScanType::Between, Radar::RoundMode::Round,&hi30 },
            { &lo5,  Radar::ScanType::Between, Radar::RoundMode::Round,&hi12 },
        };
        std::vector<Orden::SlotMatches> out;
        EXPECT("group Between first-scan match", Orden::MatchGroup(leaves, slots, out));
    }
    {   // slot1 in [5,8] -> 10 is out of range -> reject the block
        std::vector<Orden::SlotTarget> slots = {
            { &lo20, Radar::ScanType::Between, Radar::RoundMode::Round,&hi30 },
            { &lo5,  Radar::ScanType::Between, Radar::RoundMode::Round,&hi8 },
        };
        std::vector<Orden::SlotMatches> out;
        EXPECT("group Between first-scan reject (10 not in [5,8])",
               !Orden::MatchGroup(leaves, slots, out));
    }
    {   // missing upper bound -> Between can't evaluate -> no match
        std::vector<Orden::SlotTarget> slots = {
            { &lo20, Radar::ScanType::Between, Radar::RoundMode::Round,nullptr },
            { &lo5,  Radar::ScanType::Between, Radar::RoundMode::Round,&hi12 },
        };
        std::vector<Orden::SlotMatches> out;
        EXPECT("group Between missing upper bound rejected",
               !Orden::MatchGroup(leaves, slots, out));
    }
}

static void Test_ValueScan_BetweenTargets_ClampPerWidth() {
    using DT  = Radar::DataType;
    using ST  = Radar::ScanType;
    using Fit = Radar::NumericTargetSet::Fit;
    // [A4-AB4-BETWEEN] Every consumer needs BOTH of Between's bounds encoded at a width, so two independent
    // BuildNumericTargets calls would make `Between -5 10` (no unsigned -5) skip every UInt16 / UInt32 holding 0..10,
    // and `Between 10 70000` (no int16 70000) every Int16 >= 10. Silently. So they are built jointly: each bound CLAMPED
    // into the width (Between is inclusive, so nothing is lost), a width the range misses skipped, on exact integers.
    auto sval = [](const Radar::NumericTargetSet& s, DT dt, int64_t& v) {
        const uint8_t* p = s.Find(dt);
        if (!p) return false;
        switch (dt) {
            case DT::Int8:  v = *reinterpret_cast<const int8_t*>(p);  return true;
            case DT::Int16: v = *reinterpret_cast<const int16_t*>(p); return true;
            case DT::Int32: v = *reinterpret_cast<const int32_t*>(p); return true;
            case DT::Int64: v = *reinterpret_cast<const int64_t*>(p); return true;
            default:        return false;
        }
    };
    auto uval = [](const Radar::NumericTargetSet& s, DT dt, uint64_t& v) {
        const uint8_t* p = s.Find(dt);
        if (!p) return false;
        switch (dt) {
            case DT::UInt8:  v = *reinterpret_cast<const uint8_t*>(p);  return true;
            case DT::UInt16: v = *reinterpret_cast<const uint16_t*>(p); return true;
            case DT::UInt32: v = *reinterpret_cast<const uint32_t*>(p); return true;
            case DT::UInt64: v = *reinterpret_cast<const uint64_t*>(p); return true;
            default:         return false;
        }
    };
    auto srange = [&](const Radar::NumericTargetSet& l, const Radar::NumericTargetSet& h, DT dt, int64_t a, int64_t b) {
        int64_t x = 0, y = 0;
        return sval(l, dt, x) && sval(h, dt, y) && x == a && y == b;
    };
    auto urange = [&](const Radar::NumericTargetSet& l, const Radar::NumericTargetSet& h, DT dt, uint64_t a, uint64_t b) {
        uint64_t x = 0, y = 0;
        return uval(l, dt, x) && uval(h, dt, y) && x == a && y == b;
    };
    Radar::NumericTargetSet lo, hi;

    EXPECT("BETWEEN setup: -5..10 builds", Radar::BuildNumericBetweenTargets(DT::NumericNoByte, "-5", "10", lo, hi));
    EXPECT("BETWEEN -5..10 keeps UInt16, clamped to 0..10", urange(lo, hi, DT::UInt16, 0, 10));
    EXPECT("BETWEEN -5..10 keeps UInt32, clamped to 0..10", urange(lo, hi, DT::UInt32, 0, 10));
    EXPECT("BETWEEN control: -5..10 on Int32 is unchanged", srange(lo, hi, DT::Int32, -5, 10));
    uint16_t seven = 7;
    EXPECT("BETWEEN a UInt16 of 7 satisfies -5..10",
           Radar::ComparePredicate(DT::UInt16, ST::Between, reinterpret_cast<const uint8_t*>(&seven),
                                   lo.FindEntry(DT::UInt16), hi.Find(DT::UInt16)));
    bool allEncoded = true;
    for (const auto& e : lo.entries) if (e.fit != Fit::Encoded) allEncoded = false;
    for (const auto& e : hi.entries) if (e.fit != Fit::Encoded) allEncoded = false;
    EXPECT("BETWEEN control: only Encoded bounds, never a verdict", allEncoded);

    EXPECT("BETWEEN setup: 10..70000 builds", Radar::BuildNumericBetweenTargets(DT::NumericNoByte, "10", "70000", lo, hi));
    EXPECT("BETWEEN 10..70000 keeps Int16, clamped to 10..32767", srange(lo, hi, DT::Int16, 10, 32767));
    int16_t edge = 32767, below = 9;
    EXPECT("BETWEEN an Int16 of 32767 satisfies 10..70000",
           Radar::ComparePredicate(DT::Int16, ST::Between, reinterpret_cast<const uint8_t*>(&edge),
                                   lo.FindEntry(DT::Int16), hi.Find(DT::Int16)));
    EXPECT("BETWEEN control: an Int16 of 9 does not",
           !Radar::ComparePredicate(DT::Int16, ST::Between, reinterpret_cast<const uint8_t*>(&below),
                                    lo.FindEntry(DT::Int16), hi.Find(DT::Int16)));

    EXPECT("BETWEEN setup: reversed 10..-5 builds", Radar::BuildNumericBetweenTargets(DT::NumericNoByte, "10", "-5", lo, hi));
    EXPECT("BETWEEN reversed 10..-5 is normalised: UInt16 0..10", urange(lo, hi, DT::UInt16, 0, 10));

    EXPECT("BETWEEN setup: 70000..80000 builds", Radar::BuildNumericBetweenTargets(DT::NumericNoByte, "70000", "80000", lo, hi));
    EXPECT("BETWEEN control: a range that misses Int16 leaves no Int16 entry",
           !lo.FindEntry(DT::Int16) && !hi.FindEntry(DT::Int16));
    EXPECT("BETWEEN control: ...and it still bounds Int32", srange(lo, hi, DT::Int32, 70000, 80000));

    EXPECT("BETWEEN setup: -1..18446744073709551615 builds",
           Radar::BuildNumericBetweenTargets(DT::NumericNoByte, "-1", "18446744073709551615", lo, hi));
    EXPECT("BETWEEN 64-bit: UInt64 0..UINT64_MAX, exact", urange(lo, hi, DT::UInt64, 0, UINT64_MAX));
    EXPECT("BETWEEN 64-bit: Int64 -1..INT64_MAX, exact", srange(lo, hi, DT::Int64, -1, INT64_MAX));

    EXPECT("BETWEEN setup: 10..1e30 builds", Radar::BuildNumericBetweenTargets(DT::NumericNoByte, "10", "1e30", lo, hi));
    EXPECT("BETWEEN a float bound beyond 64 bits still bounds Int32: 10..INT32_MAX",
           srange(lo, hi, DT::Int32, 10, INT32_MAX));
    double dlo = 0.0, dhi = 0.0;
    const uint8_t* pd = lo.Find(DT::Double);
    const uint8_t* qd = hi.Find(DT::Double);
    if (pd) std::memcpy(&dlo, pd, 8);
    if (qd) std::memcpy(&dhi, qd, 8);
    EXPECT("BETWEEN control: Double keeps the typed bounds 10..1e30", pd && qd && dlo == 10.0 && dhi == 1e30);
}

static void Test_Orden_OrderedVerdictWidths() {
    // [W2-ORDEN-FINDENTRY] LeafSatisfiesSlot must not look the slot's target up with Find(), which
    // hides an AlwaysTrue entry (EVERY value of this width satisfies the predicate): a
    // Bigger/Smaller group slot would skip a whole width class the single-value scan keeps -- and a
    // group needs ALL slots at DISTINCT leaves, so one lost width drops the object. Fern builds a
    // group slot's targets with the slot's own predicate, so the verdict is there to read.
    using ST = Radar::ScanType;
    Radar::NumericTargetSet neg5, t24, lt70k, gt70k;
    Radar::BuildNumericTargets(Radar::DataType::NumericNoByte, "-5", neg5,
                               Radar::RoundMode::Round, ST::Bigger);
    Radar::BuildNumericTargets(Radar::DataType::NumericNoByte, "24", t24);
    Radar::BuildNumericTargets(Radar::DataType::NumericNoByte, "70000", lt70k,
                               Radar::RoundMode::Round, ST::Smaller);
    Radar::BuildNumericTargets(Radar::DataType::NumericNoByte, "70000", gt70k,
                               Radar::RoundMode::Round, ST::Bigger);

    // Slot 1 (Exact 24) can only take the Int32 leaf, so slot 0 must take the other one.
    uint16_t u16 = 3;
    std::vector<Orden::Leaf> unsignedPair = {
        OrdenLeaf(Radar::DataType::UInt16, 0x10, &u16, 2), OrdenLeafI32(0x14, 24),
    };
    {
        std::vector<Orden::SlotTarget> slots = {
            { &neg5, ST::Bigger, Radar::RoundMode::Round },
            { &t24,  ST::Exact,  Radar::RoundMode::Round },
        };
        std::vector<Orden::SlotMatches> out;
        EXPECT("ORDEN-FINDENTRY ⭐ Bigger(-5) takes an unsigned leaf (3 > -5), so the group matches",
               Orden::MatchGroup(unsignedPair, slots, out));
        EXPECT("ORDEN-FINDENTRY ⭐ ...slot 0 lists BOTH leaves",
               out.size() == 2 && out[0].leafIdx.size() == 2);
    }
    // Smaller 70000 over Int16: every int16 is smaller, including the edge 32767 clamping drops.
    std::vector<Orden::Leaf> int16Pair = { OrdenLeafI16(0x10, 32767), OrdenLeafI32(0x14, 24) };
    {
        std::vector<Orden::SlotTarget> slots = {
            { &lt70k, ST::Smaller, Radar::RoundMode::Round },
            { &t24,   ST::Exact,   Radar::RoundMode::Round },
        };
        std::vector<Orden::SlotMatches> out;
        EXPECT("ORDEN-FINDENTRY ⭐ Smaller(70000) takes the Int16 edge 32767",
               Orden::MatchGroup(int16Pair, slots, out));
    }
    {   // control: nothing 16-bit exceeds 70000, so skipping the width is still right
        std::vector<Orden::SlotTarget> slots = {
            { &gt70k, ST::Bigger, Radar::RoundMode::Round },
            { &t24,   ST::Exact,  Radar::RoundMode::Round },
        };
        std::vector<Orden::SlotMatches> out;
        EXPECT("ORDEN-FINDENTRY control: Bigger(70000) still skips the Int16 leaf",
               !Orden::MatchGroup(int16Pair, slots, out));
    }
    {   // control: Between needs BOTH bounds, so a verdict entry must never satisfy it on its own
        Radar::NumericTargetSet always;
        Radar::NumericTargetSet::Entry e{};
        e.dt  = Radar::DataType::UInt16;
        e.fit = Radar::NumericTargetSet::Fit::AlwaysTrue;
        always.entries.push_back(e);
        Orden::SlotTarget slot{ &always, ST::Between, Radar::RoundMode::Round, &t24 };
        EXPECT("ORDEN-FINDENTRY control: an AlwaysTrue entry never satisfies Between",
               !Orden::LeafSatisfiesSlot(unsignedPair[0], slot));
    }
}

static void Test_Orden_RoundedFloatExact() {
    // Multi-value (group / "multi value search") scan inherits the CE-style rounded
    // float Exact through LeafSatisfiesSlot -> Radar::ComparePredicate: a whole-number
    // target matches a float that ROUNDS to it, so a GAS Health.BaseValue=513.36 is
    // found by Exact "513", as the single-value scan finds it.
    std::vector<Orden::Leaf> leaves = {
        OrdenLeafFloat(0x10, 513.36f),   // e.g. AttributeSet "Health.BaseValue"
        OrdenLeafFloat(0x14, 99.6f),     // e.g. AttributeSet "Mana.BaseValue"
    };
    Radar::NumericTargetSet t513, t100, t98;
    Radar::BuildNumericTargets(Radar::DataType::NumericNoByte, "513", t513);
    Radar::BuildNumericTargets(Radar::DataType::NumericNoByte, "100", t100);
    Radar::BuildNumericTargets(Radar::DataType::NumericNoByte, "98",  t98);
    {   // slot0 Exact 513 (513.36->513), slot1 Exact 100 (99.6->100) -> distinct match
        std::vector<Orden::SlotTarget> slots = {
            { &t513, Radar::ScanType::Exact, Radar::RoundMode::Round },
            { &t100, Radar::ScanType::Exact, Radar::RoundMode::Round },
        };
        std::vector<Orden::SlotMatches> out;
        EXPECT("group rounded float Exact match (513.36~513 + 99.6~100)",
               Orden::MatchGroup(leaves, slots, out));
    }
    {   // slot1 Exact 98 -> neither leaf rounds to 98 -> reject the whole block
        std::vector<Orden::SlotTarget> slots = {
            { &t513, Radar::ScanType::Exact, Radar::RoundMode::Round },
            { &t98,  Radar::ScanType::Exact, Radar::RoundMode::Round },
        };
        std::vector<Orden::SlotMatches> out;
        EXPECT("group rounded float Exact reject (nothing rounds to 98)",
               !Orden::MatchGroup(leaves, slots, out));
    }
    {   // DOUBLE leaves inherit the same rounded Exact (Radar::IsFloatType covers Double).
        double hp = 7421.6, mp = 49.5;   // round half-away-from-zero -> 7422, 50
        std::vector<Orden::Leaf> dleaves = {
            OrdenLeaf(Radar::DataType::Double, 0x20, &hp, 8),
            OrdenLeaf(Radar::DataType::Double, 0x28, &mp, 8),
        };
        Radar::NumericTargetSet t7422, t50;
        Radar::BuildNumericTargets(Radar::DataType::NumericNoByte, "7422", t7422);
        Radar::BuildNumericTargets(Radar::DataType::NumericNoByte, "50",   t50);
        std::vector<Orden::SlotTarget> slots = {
            { &t7422, Radar::ScanType::Exact, Radar::RoundMode::Round },
            { &t50,   Radar::ScanType::Exact, Radar::RoundMode::Round },
        };
        std::vector<Orden::SlotMatches> out;
        EXPECT("group rounded DOUBLE Exact match (7421.6~7422 + 49.5~50)",
               Orden::MatchGroup(dleaves, slots, out));
    }
}

static void Test_Orden_PrevValueRejectedOnFirstScan() {
    // Prev-value predicates (Increased / ...) have no baseline on the first scan,
    // so LeafSatisfiesSlot — and thus MatchGroup — must never match them,
    // regardless of the leaf value. (The refine path is what honours them.)
    std::vector<Orden::Leaf> leaves = {
        OrdenLeafI32(0x10, 24), OrdenLeafI32(0x14, 10),
    };
    Radar::NumericTargetSet t24, t10;
    Radar::BuildNumericTargets(Radar::DataType::NumericNoByte, "24", t24);
    Radar::BuildNumericTargets(Radar::DataType::NumericNoByte, "10", t10);
    std::vector<Orden::SlotTarget> slots = {
        { &t24, Radar::ScanType::Increased, Radar::RoundMode::Round },   // prev-value: never matches here
        { &t10, Radar::ScanType::Exact,     Radar::RoundMode::Round },
    };
    std::vector<Orden::SlotMatches> out;
    EXPECT("group prev-value slot never matches on first scan",
           !Orden::MatchGroup(leaves, slots, out));
    EXPECT("group prev-value slot0 collected zero leaves", out[0].leafIdx.empty());
}

// ----- Ubel: Native-C scan — hole computation + type normalization -----------
//
// Pure helpers (no game memory). ComputeHoles is the interval-complement core
// shared by the Guess-What gap pass (WalkInstance) and the Native-C value scan;
// ComputeClassHoles is the ArrayDim-aware class-level builder the scan uses;
// NormalizeGuessedTypeToProperty maps Guess labels to canonical property strings.

static void Test_Holes_ComputeHoles_Basic() {
    // Two occupied fields in [0x28, 0x40): a gap before, between, and after.
    std::vector<Ubel::Interval> occ = { {0x30, 0x34}, {0x38, 0x3C} };
    auto holes = Ubel::ComputeHoles(occ, 0x28, 0x40);
    EXPECT("3 holes", holes.size() == 3);
    if (holes.size() == 3) {
        EXPECT_EQ_U64("hole0 start", holes[0].start, 0x28); EXPECT_EQ_U64("hole0 end", holes[0].end, 0x30);
        EXPECT_EQ_U64("hole1 start", holes[1].start, 0x34); EXPECT_EQ_U64("hole1 end", holes[1].end, 0x38);
        EXPECT_EQ_U64("hole2 start", holes[2].start, 0x3C); EXPECT_EQ_U64("hole2 end", holes[2].end, 0x40);
    }
}

static void Test_Holes_LeadingGapSurvives() {
    // A field at/after the first real offset must
    // NOT swallow the [windowStart, firstField) leading region.
    std::vector<Ubel::Interval> occ = { {0x40, 0x44} };
    auto holes = Ubel::ComputeHoles(occ, 0x28, 0x80);
    EXPECT("leading + trailing = 2 holes", holes.size() == 2);
    if (holes.size() == 2) {
        EXPECT_EQ_U64("leading hole start", holes[0].start, 0x28);
        EXPECT_EQ_U64("leading hole end",   holes[0].end,   0x40);
        EXPECT_EQ_U64("trailing hole start", holes[1].start, 0x44);
        EXPECT_EQ_U64("trailing hole end",   holes[1].end,   0x80);
    }
}

static void Test_Holes_FullyCovered() {
    std::vector<Ubel::Interval> occ = { {0x28, 0x40} };
    EXPECT("fully covered -> no holes", Ubel::ComputeHoles(occ, 0x28, 0x40).empty());
    // Overlapping + adjacent intervals merge to full coverage.
    std::vector<Ubel::Interval> occ2 = { {0x28, 0x34}, {0x30, 0x3A}, {0x3A, 0x40} };
    EXPECT("merged coverage -> no holes", Ubel::ComputeHoles(occ2, 0x28, 0x40).empty());
}

static void Test_Holes_ClampsOutOfWindow() {
    // A field reaching below windowStart is trimmed (header bytes excluded), and
    // a field with a garbage-huge end is trimmed to windowEnd — neither drops the
    // surrounding holes.
    std::vector<Ubel::Interval> occ = { {0x00, 0x2C}, {0x30, 0x7FFFFFF0} };
    auto holes = Ubel::ComputeHoles(occ, 0x28, 0x40);
    EXPECT("one middle hole", holes.size() == 1);
    if (holes.size() == 1) {
        EXPECT_EQ_U64("hole start (after clamped header field)", holes[0].start, 0x2C);
        EXPECT_EQ_U64("hole end (before clamped huge field)",   holes[0].end,   0x30);
    }
    // Empty / inverted window yields nothing.
    EXPECT("empty window -> no holes", Ubel::ComputeHoles(occ, 0x40, 0x40).empty());
    EXPECT("inverted window -> no holes", Ubel::ComputeHoles(occ, 0x40, 0x28).empty());
}

static void Test_Holes_ComputeClassHoles_ArrayDim() {
    // A static C-array UPROPERTY int Foo[10] at 0x40 (ElementSize 4, ArrayDim 10)
    // occupies [0x40, 0x68) — its tail must NOT be reported as a hole (the
    // phantom-hole bug the ArrayDim read fixes). A scalar int at 0x68 follows.
    ClassInfo ci;
    ci.PropertiesSize = 0x80;
    FieldInfo arr; arr.Offset = 0x40; arr.Size = 4; arr.ArrayDim = 10; ci.Fields.push_back(arr);
    FieldInfo sc;  sc.Offset = 0x68;  sc.Size = 4;  sc.ArrayDim = 1;  ci.Fields.push_back(sc);

    auto holes = Ubel::ComputeClassHoles(ci, 0x28, 0x80);
    // Expect: [0x28,0x40) leading, [0x6C,0x80) trailing. NO [0x44,0x68) phantom.
    EXPECT("array-dim: 2 holes (no phantom)", holes.size() == 2);
    if (holes.size() == 2) {
        EXPECT_EQ_U64("leading hole end == array start", holes[0].end, 0x40);
        EXPECT_EQ_U64("trailing hole start == after scalar", holes[1].start, 0x6C);
    }
    // Sanity: if ArrayDim were ignored (==1) a phantom [0x44,0x68) would appear.
    FieldInfo arrBad = arr; arrBad.ArrayDim = 1;
    ClassInfo ciBad; ciBad.PropertiesSize = 0x80; ciBad.Fields = { arrBad, sc };
    EXPECT("array-dim=1 control yields a phantom hole",
           Ubel::ComputeClassHoles(ciBad, 0x28, 0x80).size() == 3);
}

// [LW-SUBSYSTEM-COLLECTION] A native member the walk knows the layout of -- the subsystem map, 0x50 bytes -- is no hole
// for Guess? to fill, though no reflected field covers it.
static void Test_Holes_ComputeClassHoles_ExtraOccupied() {
    ClassInfo ci;
    ci.PropertiesSize = 0x200;
    FieldInfo gi; gi.Offset = 0x30; gi.Size = 8; gi.ArrayDim = 1; ci.Fields.push_back(gi);

    const auto plain = Ubel::ComputeClassHoles(ci, 0x28, 0x200, {});
    EXPECT("extra holes: control -- with no extra interval the map's bytes lie in the trailing hole",
           plain.size() == 2 && plain[1].start == 0x38 && plain[1].end == 0x200);

    const auto holes = Ubel::ComputeClassHoles(ci, 0x28, 0x200, { { 0x100, 0x150 } });
    EXPECT("extra holes: the map's [0x100, 0x150) splits the trailing hole", holes.size() == 3);
    if (holes.size() == 3) {
        EXPECT_EQ_U64("extra holes: before the map ends at its start", holes[1].end, 0x100);
        EXPECT_EQ_U64("extra holes: after the map starts at its end", holes[2].start, 0x150);
        EXPECT_EQ_U64("extra holes: and runs to the class's end", holes[2].end, 0x200);
    }
    EXPECT("extra holes: a reflected field and the extra interval both count",
           Ubel::ComputeClassHoles(ci, 0x28, 0x200, { { 0x38, 0x200 } }).size() == 1);
}

static void Test_CountContributingClasses() {
    // NOTE: these are unit tests of a pure function, not negative controls. The controls
    // that CAN go red are the C# BuildStatusLine pins.
    // (FUNCDENOM-2026-08-26)
    auto mk = [](std::initializer_list<uintptr_t> addrs) {
        std::vector<Aura::AllFunctionEntry> v;
        for (uintptr_t a : addrs) { Aura::AllFunctionEntry e; e.classAddr = a; v.push_back(e); }
        return v;
    };
    EXPECT("five entries over two classes counts 2",
           Aura::CountContributingClasses(mk({0xA, 0xA, 0xB, 0xB, 0xB})) == 2);
    EXPECT("no entries contribute no classes",
           Aura::CountContributingClasses(mk({})) == 0);
    EXPECT("one entry, one class", Aura::CountContributingClasses(mk({0xA})) == 1);
    // Order independence. Entries are pushed grouped-by-class today (the walk visits one
    // class at a time), so an adjacent-transition implementation would pass every case
    // above and break only when a future change reorders them.
    EXPECT("interleaved entries still count 2, not 3",
           Aura::CountContributingClasses(mk({0xA, 0xB, 0xA})) == 2);
}

static void Test_IsPlausiblePropertiesSize() {
    // Admission control for caches that are NEVER erased: a real
    // UStruct::PropertiesSize is non-negative and at most kMaxPlausiblePropertiesSize.
    // Real-world trigger (Elliot): returning to Live Walker on a freed instance can
    // read class PropertiesSize=867763776 (~827 MB), one giant gap, and GuessGapTypes
    // would spin ~8e8 SEH reads and block the single-threaded pipe.
    EXPECT("UWorld real size (2536) is plausible", Ubel::IsPlausiblePropertiesSize(2536));
    EXPECT("zero is plausible (a field-less UCLASS is legitimate)",
           Ubel::IsPlausiblePropertiesSize(0));
    EXPECT("exactly the ceiling is plausible",
           Ubel::IsPlausiblePropertiesSize(Ubel::kMaxPlausiblePropertiesSize));
    EXPECT("ceiling+1 is NOT plausible",
           !Ubel::IsPlausiblePropertiesSize(Ubel::kMaxPlausiblePropertiesSize + 1));
    EXPECT("negative is NOT plausible", !Ubel::IsPlausiblePropertiesSize(-1));
    EXPECT("the 827 MB garbage value is NOT plausible",
           !Ubel::IsPlausiblePropertiesSize(867763776));

    // Real classes above 1 MB, from P3R: both walk their fields cleanly and stay
    // byte-stable, so a 1 MB ceiling would declare both of them recycled.
    // (SANEPROPS-2026-08-26)
    EXPECT("P3R XRD777SaveGame (3,671,800) IS plausible",
           Ubel::IsPlausiblePropertiesSize(3671800));
    EXPECT("P3R AstreaSaveGame (3,671,816) IS plausible",
           Ubel::IsPlausiblePropertiesSize(3671816));
}

static void Test_GapFillWorkCapIsADifferentQuestion() {
    // The point of the split: ONE number, TWO verdicts. A class can be entirely real
    // (plausible) and still be too large to sweep byte-wise (over the work cap). If
    // the two ever collapse back into one constant, this goes red.
    EXPECT("the work cap is still 1 MB", Ubel::kMaxGapFillBytes == 1 * 1024 * 1024);
    EXPECT("the plausibility ceiling is ABOVE the work cap",
           Ubel::kMaxPlausiblePropertiesSize > Ubel::kMaxGapFillBytes);
    EXPECT("a class just over the work cap is still PLAUSIBLE",
           Ubel::IsPlausiblePropertiesSize(Ubel::kMaxGapFillBytes + 1));
    // P3R's real class is the concrete instance of exactly that: real, not gap-fillable.
    EXPECT("P3R's 3.6 MB SaveGame is plausible AND over the work cap",
           Ubel::IsPlausiblePropertiesSize(3671800) && 3671800 > Ubel::kMaxGapFillBytes);
}

static void Test_ShouldPublishClassWalk() {
    // The class caches are keyed by a raw UClass* the engine recycles and nothing in
    // dll/src ever erases them, so one bad walk is served for the rest of the process.
    // The predicate has to run BEFORE WalkClass publishes, not after in WalkInstance —
    // and call sites hand in addresses that are not UStructs at all (WalkInstance's own
    // pre-gate walk, and
    // UE5_WalkClassBegin, which ue5_dissect.lua uses as its is-this-an-instance probe).

    // The read-ok term is the half IsPlausiblePropertiesSize cannot express: Macht::ReadSafe
    // ZEROES its out-param on an access violation, and 0 is a legitimate
    // PropertiesSize, so an unmapped address is indistinguishable from a UCLASS that
    // declares no own UPROPERTYs unless the return value is carried.
    EXPECT("failed read is never published, even with a sane-looking 0",
           !Ubel::ShouldPublishClassWalk(false, 0));
    EXPECT("failed read is never published, even with a plausible size",
           !Ubel::ShouldPublishClassWalk(false, 512));

    // With a successful read the bound is exactly IsPlausiblePropertiesSize's.
    EXPECT("read ok + real UWorld size is published", Ubel::ShouldPublishClassWalk(true, 2536));
    EXPECT("read ok + zero is published (a field-less UCLASS is legitimate)",
           Ubel::ShouldPublishClassWalk(true, 0));
    EXPECT("read ok + exactly the ceiling is published",
           Ubel::ShouldPublishClassWalk(true, Ubel::kMaxPlausiblePropertiesSize));
    EXPECT("read ok + P3R's real 3.6 MB SaveGame IS published",
           Ubel::ShouldPublishClassWalk(true, 3671816));
    EXPECT("read ok + negative is NOT published", !Ubel::ShouldPublishClassWalk(true, -1));
    EXPECT("read ok + the 827 MB garbage value is NOT published",
           !Ubel::ShouldPublishClassWalk(true, 867763776));
}

// ── the gated version sweep must return EXACTLY what the naive one does ──
//
// The naive references below model the sweep without the gate (pattern-major,
// unconditional memcmp at every offset, per-pattern break, no first-byte reject). They
// are the oracle: the gate's whole safety argument is "same answers, less work", and
// these references are what checks the first half.

struct NaiveResult { uint32_t value = 0; int tier = 0; };

// It models the NAIVE shape — pattern-major, no first-byte gate, unconditional memcmp at
// every offset — so it is an independent oracle for the gated implementation, encoding the
// same RULES:
//   * Tier 2's context is a raw 16-byte clamped search, not an 8-byte strstr, and it
//     requires the same UE anchor Tier 3 does.
//   * a Tier 3 candidate records the pattern's first-T3 fact but does NOT retire it, so a
//     later Tier 2 hit on the same needle is still found.
static NaiveResult NaiveTier23Reference(const uint8_t* scan, size_t size) {
    bool     hasT2[Genau::kVersionNeedleCount] = {};
    bool     hasT3[Genau::kVersionNeedleCount] = {};
    for (size_t k = 0; k < Genau::kVersionNeedleCount; ++k) {
        const char* needle = Genau::kVersionNeedles[k].needle;
        size_t needleLen = strlen(needle);
        for (size_t off = 0; off + needleLen + 10 < size; ++off) {
            const size_t bareLen = needleLen - 1;             // match the BARE needle
            if (memcmp(scan + off, needle, bareLen) != 0) continue;
            if (off > 0) {                                    // the guard covers both tiers
                uint8_t prev = scan[off - 1];
                if ((prev >= '0' && prev <= '9') || prev == '.') continue;
            }
            const uint8_t afterBare = scan[off + bareLen];
            const bool whole = !(afterBare >= '0' && afterBare <= '9');
            if (whole && Genau::HasReleaseBefore(scan, off, 16) &&
                Genau::HasUEAnchorNearby(scan, size, off, 256)) {
                hasT2[k] = true;
                break;                                        // best this pattern can do
            }
            if (scan[off + bareLen] == '.' &&
                scan[off + needleLen] >= '0' && scan[off + needleLen] <= '9') {
                if (!Genau::HasUEAnchorNearby(scan, size, off, 256)) continue;
                hasT3[k] = true;                              // recorded, NOT retired
            }
        }
    }
    for (size_t k = 0; k < Genau::kVersionNeedleCount; ++k)
        if (hasT2[k]) return NaiveResult{ Genau::kVersionNeedles[k].value, 2 };
    for (size_t k = 0; k < Genau::kVersionNeedleCount; ++k)
        if (hasT3[k]) return NaiveResult{ Genau::kVersionNeedles[k].value, 3 };
    return NaiveResult{};
}

static NaiveResult NaiveTier1Reference(const uint8_t* scan, size_t size) {
    const char* prefixes[] = { "++UE5+Release-", "++UE4+Release-" };
    auto widen = [](const std::string& s) {
        std::vector<uint8_t> w;
        for (char c : s) { w.push_back(static_cast<uint8_t>(c)); w.push_back(0); }
        return w;
    };
    for (int wide = 0; wide <= 1; ++wide) {
        for (const char* prefix : prefixes) {
            std::vector<uint8_t> pre = wide ? widen(prefix)
                : std::vector<uint8_t>(prefix, prefix + strlen(prefix));
            if (pre.empty() || size <= pre.size() + 8) continue;
            for (size_t off = 0; off + pre.size() + 8 < size; ++off) {
                if (memcmp(scan + off, pre.data(), pre.size()) != 0) continue;
                for (size_t k = 0; k < Genau::kVersionNeedleCount; ++k) {
                    std::string bare = Genau::kVersionNeedles[k].needle;
                    if (!bare.empty() && bare.back() == '.') bare.pop_back();
                    std::vector<uint8_t> nd = wide ? widen(bare)
                        : std::vector<uint8_t>(bare.begin(), bare.end());
                    if (off + pre.size() + nd.size() <= size &&
                        memcmp(scan + off + pre.size(), nd.data(), nd.size()) == 0)
                        return NaiveResult{ Genau::kVersionNeedles[k].value, 1 };
                }
            }
        }
    }
    return NaiveResult{};
}

static uint32_t GatedValue(const Genau::NeedleScanResult& r) {
    return r.found() ? Genau::kVersionNeedles[r.index].value : 0u;
}

// Build a buffer of `size` filler bytes with `what` planted at `at`.
static void Plant(std::vector<uint8_t>& buf, size_t at, const char* what) {
    size_t n = strlen(what);
    for (size_t i = 0; i < n; ++i) buf[at + i] = static_cast<uint8_t>(what[i]);
}

static void ExpectEquivalent23(const char* label, std::vector<uint8_t>& buf) {
    NaiveResult naive = NaiveTier23Reference(buf.data(), buf.size());
    Genau::NeedleScanResult gated = Genau::ScanVersionTier23(buf.data(), buf.size());
    bool ok = (naive.value == GatedValue(gated)) && (naive.tier == gated.tier);
    EXPECT(label, ok);
}

static void Test_VersionNeedleScan_Equivalence() {
    // Filler is 'x': not '4', not '5', no '.', no anchor — so nothing matches by accident.
    auto fresh = [](size_t n) { return std::vector<uint8_t>(n, 'x'); };

    {   // plain Tier 2
        auto b = fresh(4096); Plant(b, 1000, "Release-5.4.0");
        ExpectEquivalent23("G2 equiv: plain Tier 2 Release-5.4.", b);
    }
    {   // ⚠ THE CASE THAT DISCRIMINATES. Two needles in the SAME first-byte group, the
        // table-LATER one ("5.4.", index 4) at a LOWER address than the table-EARLIER one
        // ("5.8.", index 0). Table order must win -> 508.
        //
        // A cross-group case (4.27 low vs 5.8 high) CANNOT catch an address-order
        // regression, because two separate first-byte walks preserve UE5-before-UE4
        // ordering by construction. Only this intra-group shape fires. Do not "simplify"
        // it away — see the note in VersionNeedleScan.h.
        auto b = fresh(8192);
        Plant(b, 1000, "Release-5.4.0");
        Plant(b, 5000, "Release-5.8.0");
        ExpectEquivalent23("G2 equiv: intra-group table order (5.4@low vs 5.8@high) -> 508", b);
    }
    {   // cross-group, kept as the weaker companion so the contrast is on record
        auto b = fresh(8192);
        Plant(b, 1000, "Release-4.27.0");
        Plant(b, 5000, "Release-5.8.0");
        ExpectEquivalent23("G2 equiv: cross-group table order -> 508", b);
    }
    {   // bare Tier 3 with an anchor in the window
        auto b = fresh(4096);
        Plant(b, 900, "Unreal");
        Plant(b, 1000, " 5.4.0 ");
        ExpectEquivalent23("G2 equiv: Tier 3 bare + anchor", b);
    }
    {   // Tier 3 with NO anchor -> rejected entirely
        auto b = fresh(4096); Plant(b, 1000, " 5.4.0 ");
        ExpectEquivalent23("G2 equiv: Tier 3 without anchor is rejected", b);
    }
    {   // preceding digit -> a game version, not an engine version
        auto b = fresh(4096);
        Plant(b, 900, "Unreal");
        Plant(b, 1000, "15.4.0 ");
        ExpectEquivalent23("G2 equiv: preceding digit rejected (game version)", b);
    }
    {   // a Tier 2 hit must beat a deferred Tier 3 from an EARLIER table entry
        auto b = fresh(8192);
        Plant(b, 900, "Unreal");
        Plant(b, 1000, " 5.8.0 ");        // Tier 3 for index 0
        Plant(b, 5000, "Release-4.27.0"); // Tier 2 for index 9
        ExpectEquivalent23("G2 equiv: Tier 2 beats a deferred Tier 3 -> 427/t2", b);
    }
    {   // same-pattern retirement: a Tier 3 at a LOW offset hides a Tier 2 at a HIGH one.
        // A known quirk of the per-pattern `break`, pinned so that changing it is a
        // decision rather than a silent "fix".
        auto b = fresh(8192);
        Plant(b, 900, "Unreal");
        Plant(b, 1000, " 4.27.0 ");
        Plant(b, 5000, "Release-4.27.0");
        ExpectEquivalent23("G2 equiv: same-pattern Tier 3 retires before a later Tier 2", b);
    }
    {   // ⚠ Trailing bound edge. The needle must actually QUALIFY (digit after it, anchor
        // in window, no digit/dot before) or the bound difference is INVISIBLE and this
        // case silently proves nothing: tightening the walk bound to `off + 16` would
        // leave it green.
        //
        // The naive 4-char bound is `off + 14 < size`; offsets size-16 and size-15 are
        // inside it and outside a `off + 16` bound, so those are the discriminating spots.
        for (size_t back = 14; back <= 17; ++back) {
            const size_t S = 4096;
            auto b = fresh(S);
            // The anchor must be within 256 bytes OF THE NEEDLE, not merely somewhere in
            // the buffer — planting it far away made this case qualify as nothing at all
            // and silently stopped it discriminating.
            Plant(b, S - back - 100, "Unreal");
            Plant(b, S - back, "5.4.0");       // qualifies as Tier 3 when in bounds
            ExpectEquivalent23("G2 equiv: trailing bound edge, qualifying needle", b);
        }
        // 5-char needles have a tighter bound than 4-char ones by exactly one offset;
        // a shared bound would change which trailing offsets are examined.
        for (size_t back = 14; back <= 17; ++back) {
            const size_t S = 4096;
            auto b = fresh(S);
            Plant(b, S - back - 100, "Unreal");
            Plant(b, S - back, "4.27.0");
            ExpectEquivalent23("G2 equiv: trailing bound edge, 5-char needle", b);
        }
    }
    {   // needle at offset 0 (the `off > 0` / `off >= 8` guards)
        auto b = fresh(4096);
        Plant(b, 0, "5.4.0");
        Plant(b, 100, "Unreal");
        ExpectEquivalent23("G2 equiv: needle at offset 0", b);
    }
    {   // Tier 1, narrow and wide
        auto b = fresh(4096); Plant(b, 1500, "++UE5+Release-5.4");
        NaiveResult naive = NaiveTier1Reference(b.data(), b.size());
        Genau::NeedleScanResult g = Genau::ScanVersionTier1(b.data(), b.size());
        EXPECT("G2 equiv: Tier 1 ascii", naive.value == GatedValue(g) && naive.tier == g.tier);
        EXPECT("G2 equiv: Tier 1 ascii finds 504", GatedValue(g) == 504 && g.tier == 1);
    }
    {
        auto b = fresh(4096);
        const char* tag = "++UE4+Release-4.27";
        for (size_t i = 0; tag[i]; ++i) { b[1500 + i * 2] = (uint8_t)tag[i]; b[1500 + i * 2 + 1] = 0; }
        NaiveResult naive = NaiveTier1Reference(b.data(), b.size());
        Genau::NeedleScanResult g = Genau::ScanVersionTier1(b.data(), b.size());
        EXPECT("G2 equiv: Tier 1 utf16", naive.value == GatedValue(g) && naive.tier == g.tier);
        EXPECT("G2 equiv: Tier 1 utf16 finds 427", GatedValue(g) == 427 && g.tier == 1);
    }
    {   // deterministic pseudo-random fuzz over a biased alphabet that makes hits likely.
        // NOTE: fuzz alone does NOT catch an address-order regression — the intra-group
        // case above is what does. Kept for coverage breadth, not as the control.
        uint32_t seed = 0x5EED1234u;
        auto next = [&seed]() { seed = seed * 1664525u + 1013904223u; return seed >> 16; };
        static const char alphabet[] = "45.0123RelaseUnrx ";
        for (int iter = 0; iter < 400; ++iter) {
            std::vector<uint8_t> b(512);
            for (auto& c : b) c = (uint8_t)alphabet[next() % (sizeof(alphabet) - 1)];
            NaiveResult naive = NaiveTier23Reference(b.data(), b.size());
            Genau::NeedleScanResult g = Genau::ScanVersionTier23(b.data(), b.size());
            if (naive.value != GatedValue(g) || naive.tier != g.tier) {
                EXPECT("G2 equiv: fuzz buffer mismatch", false);
                break;
            }
        }
        EXPECT("G2 equiv: 400 fuzz buffers agree", true);
    }
}

static void Test_VersionNeedleScan_GateStillGates() {
    // The PERFORMANCE property, made deterministic — no wall clock, so no CI flake.
    // A buffer with no '4' and no '5' byte anywhere must cost ZERO needle compares.
    // Delete the first-byte reject in ScanVersionTier23 and this jumps to ~19x size.
    std::vector<uint8_t> b(1u << 20, 'x');
    Genau::NeedleScanResult r = Genau::ScanVersionTier23(b.data(), b.size());
    EXPECT("G2 gate: no '4'/'5' byte -> zero needle compares", r.needlesCompared == 0);
    EXPECT("G2 gate: and no detection", !r.found());

    // ⚠ The FIRST-byte gate alone satisfies the buffer above, so that case cannot see the
    // SECOND-byte ('.') gate at all — deleting it left the suite green. This buffer is all
    // '5' with no '.' anywhere: the first-byte gate passes at every offset and only the
    // '.' gate can keep the compare count at zero.
    std::vector<uint8_t> allFives(1u << 20, '5');
    Genau::NeedleScanResult f = Genau::ScanVersionTier23(allFives.data(), allFives.size());
    EXPECT("G2 gate: all-'5' but no '.' -> zero needle compares", f.needlesCompared == 0);
    EXPECT("G2 gate: all-'5' finds nothing", !f.found());

    // Same for Tier 1's '+' gate.
    Genau::NeedleScanResult t1 = Genau::ScanVersionTier1(b.data(), b.size());
    EXPECT("G2 gate: no '+' byte -> zero prefix compares", t1.needlesCompared == 0);

    // And the gate must not be so aggressive that a real hit costs nothing to find:
    // a planted needle MUST produce at least one compare, or the counter is measuring
    // a code path that never runs.
    std::vector<uint8_t> hit(4096, 'x');
    Plant(hit, 900, "Unreal");                 // Tier 2 requires an anchor too
    Plant(hit, 1000, "Release-5.4.0");
    Genau::NeedleScanResult h = Genau::ScanVersionTier23(hit.data(), hit.size());
    EXPECT("G2 gate: a real hit still issues compares", h.needlesCompared > 0);
    EXPECT("G2 gate: a real hit is still found", h.found() && h.tier == 2);
}

// [VND9-05] UE 5.9 reads as 509 at every string tier, and as the newest row it outranks a 5.8 string beside it.
// Without the row, a 5.9 title whose PE version resource does not answer read as 508 through the structural ladder:
// right offsets, but the logs and the UI said 5.8.
static void Test_VersionNeedle_UE59() {
    auto fresh = [](size_t n) { return std::vector<uint8_t>(n, 'x'); };
    {
        auto b = fresh(4096); Plant(b, 1500, "++UE5+Release-5.9");
        Genau::NeedleScanResult g = Genau::ScanVersionTier1(b.data(), b.size());
        EXPECT("VND9-05: Tier 1 ascii ++UE5+Release-5.9 reads 509", GatedValue(g) == 509 && g.tier == 1);
    }
    {
        auto b = fresh(4096);
        const char* tag = "++UE5+Release-5.9";
        for (size_t i = 0; tag[i]; ++i) { b[1500 + i * 2] = (uint8_t)tag[i]; b[1500 + i * 2 + 1] = 0; }
        Genau::NeedleScanResult g = Genau::ScanVersionTier1(b.data(), b.size());
        EXPECT("VND9-05: Tier 1 utf16 ++UE5+Release-5.9 reads 509", GatedValue(g) == 509 && g.tier == 1);
    }
    {
        auto b = fresh(4096); Plant(b, 900, "Unreal"); Plant(b, 1000, "Release-5.9.0");
        Genau::NeedleScanResult g = Genau::ScanVersionTier23(b.data(), b.size());
        EXPECT("VND9-05: Tier 2 Release-5.9.0 reads 509", GatedValue(g) == 509 && g.tier == 2);
        ExpectEquivalent23("VND9-05: Tier 2 5.9 matches the naive reference", b);
    }
    {
        auto b = fresh(4096);
        Plant(b, 900, "Unreal"); Plant(b, 1000, "Release-5.8.4");
        Plant(b, 2900, "Unreal"); Plant(b, 3000, "Release-5.9.0");
        Genau::NeedleScanResult g = Genau::ScanVersionTier23(b.data(), b.size());
        EXPECT("VND9-05: 5.9 at a higher address than 5.8 still wins by table order", GatedValue(g) == 509);
    }
}

// ── the Tier 2/3 rules: the context window and Tier 3 retirement ─────────────
//
// These assert ABSOLUTE answers, not just naive/gated agreement — the equivalence oracle
// alone cannot see a rule that is wrong on BOTH sides. Each case states the wrong answer
// the rule guards against.
static void Test_VersionTierRules_G8_G9() {
    auto fresh = [](size_t n) { return std::vector<uint8_t>(n, 'x'); };
    auto tier23 = [](std::vector<uint8_t>& b) { return Genau::ScanVersionTier23(b.data(), b.size()); };
    auto val = [](const Genau::NeedleScanResult& r) {
        return r.found() ? Genau::kVersionNeedles[r.index].value : 0u;
    };

    // ── the context window is 16 bytes ──
    {   // "Release" separated by more than one byte. An 8-byte window says Tier 3 (the
        // "Release" ends more than 8 bytes before the needle, so the context test never sees it).
        auto b = fresh(4096);
        Plant(b, 900, "Unreal");
        Plant(b, 1000, "Release v5.4.0");
        auto r = tier23(b);
        EXPECT("G8: 'Release v5.4.0' is now Tier 2", r.tier == 2 && val(r) == 504);
    }
    {   auto b = fresh(4096);
        Plant(b, 900, "Unreal");
        Plant(b, 1000, "Release_Build_5.4.0");
        auto r = tier23(b);
        EXPECT("G8: 'Release_Build_5.4.0' is now Tier 2", r.tier == 2 && val(r) == 504);
    }
    {   // ⚠ NUL-IMMUNITY — the case that makes a naive `memcpy(...,16)+strstr` WRONG.
        // A neighbouring string's terminator sits inside the wider window; strstr would stop
        // there and LOSE a match an 8-byte window finds. The raw search must still find it.
        auto b = fresh(4096);
        Plant(b, 900, "Unreal");
        Plant(b, 1000, "AAAAAAA");
        b[1007] = 0x00;                       // NUL inside the 16-byte window
        Plant(b, 1008, "Release-5.4.0");
        auto r = tier23(b);
        EXPECT("G8: a NUL in the wider window does not lose the hit", r.tier == 2 && val(r) == 504);
    }
    {   // ⚠ THE SAFETY HALF. Widening without an anchor gate manufactures a confident
        // detection from ordinary text, so Tier 2 requires an anchor: without one, a
        // release-notes heading gives Tier 2 / 504.
        auto b = fresh(4096);
        Plant(b, 1000, "Release Notes 5.4.0");   // no Engine/Unreal/UE anywhere
        auto r = tier23(b);
        EXPECT("G8: anchorless 'Release Notes 5.4.0' is NOT detected", !r.found());
    }

    // ── a Tier 3 candidate does not retire the pattern before a later Tier 2 ──
    {   // Same needle: Tier 3 at a low offset, Tier 2 later. Retiring on Tier 3 gives 427 / Tier 3.
        auto b = fresh(8192);
        Plant(b, 900, "Unreal");
        Plant(b, 1000, " 4.27.0 ");
        Plant(b, 5000, "Unreal");
        Plant(b, 5100, "Release-4.27.2");
        auto r = tier23(b);
        EXPECT("G9: a later Tier 2 on the same needle now wins", r.tier == 2 && val(r) == 427);
    }
    {   // ⚠ THE CASE THE DESIGN PROMISES: a stray SDK "5.5.0" near the start must not
        // out-race a real "Release-4.27" later in the module. Retiring on Tier 3 gives
        // 505 / Tier 3 — the wrong VERSION, not merely the wrong confidence.
        auto b = fresh(8192);
        Plant(b, 900, "Engine");
        Plant(b, 1000, " 5.5.0 ");            // bundled PhysX-style banner -> Tier 3
        Plant(b, 5000, "Unreal Engine");
        Plant(b, 5100, "Release-4.27.2");     // the real tag -> Tier 2
        auto r = tier23(b);
        EXPECT("G9: a real Release-4.27 beats a stray 5.5.0 SDK string", r.tier == 2 && val(r) == 427);
    }
    {   // RAIL: the canonical shape is Tier 2 under both rules.
        auto b = fresh(4096);
        Plant(b, 900, "Unreal");
        Plant(b, 1000, "Release-5.4.0");
        auto r = tier23(b);
        EXPECT("G8/G9 rail: canonical 'Release-5.4.0' is still Tier 2", r.tier == 2 && val(r) == 504);
    }
}

// ── Tier 2 matches a TWO-component version ─────────────────────────────────
//
// Tier 2 is the fallback for images where the full "++UEx+Release-" tag is stripped but
// "Release-X.Y" survives, and UE's real tag is two-component; where Tier 1 also fires,
// the two detectors cross-validate.
static void Test_VersionTier2_BareNeedle_G11() {
    auto fresh = [](size_t n) { return std::vector<uint8_t>(n, 'x'); };
    auto tier23 = [](std::vector<uint8_t>& b) { return Genau::ScanVersionTier23(b.data(), b.size()); };
    auto val = [](const Genau::NeedleScanResult& r) {
        return r.found() ? Genau::kVersionNeedles[r.index].value : 0u;
    };

    {   // THE CORE CASE. UE's real tag is TWO-component: no trailing dot, so the
        // needle "4.27." taken whole never matches it.
        auto b = fresh(4096);
        Plant(b, 900, "Unreal Engine");
        Plant(b, 1000, "Release-4.27");        // nothing after — two-component
        auto r = tier23(b);
        EXPECT("G11: two-component 'Release-4.27' is now Tier 2", r.tier == 2 && val(r) == 427);
    }
    {   // RAIL: the three-component form must still work.
        auto b = fresh(4096);
        Plant(b, 900, "Unreal Engine");
        Plant(b, 1000, "Release-5.4.2");
        auto r = tier23(b);
        EXPECT("G11 rail: three-component 'Release-5.4.2' is still Tier 2", r.tier == 2 && val(r) == 504);
    }
    {   // ⚠ THE GUARD THAT MAKES THE BARE MATCH SAFE. Without the "next byte is not a
        // digit" test, "5.4" matches inside "5.40" and reports a UE version from a GAME
        // version string. UE 5.40 does not exist; "Release 5.40" in a shipped binary does.
        auto b = fresh(4096);
        Plant(b, 900, "Unreal Engine");
        Plant(b, 1000, "Release 5.40 build");
        auto r = tier23(b);
        EXPECT("G11: 'Release 5.40' does NOT match the bare 5.4 needle", !r.found());
    }
    {   // ⚠ THE SHARED GUARD. Tier 2 rejects a preceding digit as Tier 3 does, and needs
        // it far more, since it matches the shorter bare form.
        auto b = fresh(4096);
        Plant(b, 900, "Unreal Engine");
        Plant(b, 1000, "Release 15.4 patch");
        auto r = tier23(b);
        EXPECT("G11: a preceding digit ('15.4') is rejected by Tier 2 too", !r.found());
    }
    {   // and the dot form of the same trap
        auto b = fresh(4096);
        Plant(b, 900, "Unreal Engine");
        Plant(b, 1000, "Release 1.5.4 patch");
        auto r = tier23(b);
        EXPECT("G11: a preceding dot ('1.5.4') is rejected by Tier 2 too", !r.found());
    }
    {   // Tier 3 is untouched: it still demands the full three-component form.
        auto b = fresh(4096);
        Plant(b, 900, "Unreal");
        Plant(b, 1000, " 5.4.0 ");             // no "Release" -> Tier 3 only
        auto r = tier23(b);
        EXPECT("G11 rail: bare three-component is still Tier 3", r.tier == 3 && val(r) == 504);
    }
    {   // ...and a two-component token with NO "Release" must not become Tier 3, because
        // Tier 3's whole point is the three-component shape.
        auto b = fresh(4096);
        Plant(b, 900, "Unreal");
        Plant(b, 1000, " 5.4 ");
        auto r = tier23(b);
        EXPECT("G11 rail: two-component without 'Release' is NOT Tier 3", !r.found());
    }
}

// ── [GWT-BRANCH] Tier 1's second shape: a licensee's engine branch name ──────
//
// Ghostwire: Tokyo, a customized UE 4.27, carries no "++UE4+Release-4.27" anywhere. Its one engine tag is its own
// branch, UTF-16 "++ue4+ue4_main+4.27", and its PE resource holds the game's 1.0, so without this shape detection falls
// through every tier to the 504 default. These are absolute answers over the shapes found in real UE binaries: the two
// that name an engine version are read, and the licensee branches that name a GAME version are refused.
static void Test_VersionBranchName() {
    auto fresh = [](size_t n) { return std::vector<uint8_t>(n, 'x'); };
    auto plantNarrow = [](std::vector<uint8_t>& b, size_t at, const char* s) {
        size_t i = 0;
        for (; s[i]; ++i) b[at + i] = static_cast<uint8_t>(s[i]);
        b[at + i] = 0;
    };
    auto plantWide = [](std::vector<uint8_t>& b, size_t at, const char* s) {
        size_t i = 0;
        for (; s[i]; ++i) { b[at + i * 2] = static_cast<uint8_t>(s[i]); b[at + i * 2 + 1] = 0; }
        b[at + i * 2] = 0; b[at + i * 2 + 1] = 0;
    };
    auto scan = [](std::vector<uint8_t>& b) { return Genau::ScanVersionBranchName(b.data(), b.size()); };
    auto val = [](const Genau::NeedleScanResult& r) {
        return r.found() ? Genau::kVersionNeedles[r.index].value : 0u;
    };

    {   auto b = fresh(4096);
        plantWide(b, 1500, "++ue4+ue4_main+4.27");
        auto r = scan(b);
        EXPECT("GWT-BRANCH: Ghostwire's utf16 '++ue4+ue4_main+4.27' reads 427 at tier 1",
               r.tier == 1 && val(r) == 427 && r.wide && r.offset == 1500);
        EXPECT_EQ_STR("GWT-BRANCH: ...and names the branch it read", r.branch, "++ue4+ue4_main+4.27");
        EXPECT("GWT-BRANCH: ...where Epic's Release-tag Tier 1 finds nothing",
               !Genau::ScanVersionTier1(b.data(), b.size()).found());
    }
    {   // UTF-16, as Dolls Nest's exe holds it: three wide copies and no narrow one.
        auto b = fresh(4096);
        plantWide(b, 1500, "++UE4+4.27-Nitro");
        auto r = scan(b);
        EXPECT("GWT-BRANCH: Dolls Nest's utf16 '++UE4+4.27-Nitro' reads 427", r.tier == 1 && val(r) == 427 && r.wide);
    }
    {   auto b = fresh(4096);
        plantNarrow(b, 1500, "++UE5+ue5_main+5.4");
        EXPECT("GWT-BRANCH: a UE5 depot's '++UE5+ue5_main+5.4' reads 504", val(scan(b)) == 504);
    }
    {   // Epic's own tag is a branch name of the same grammar, so it reads the same; the caller tries Tier 1 first.
        auto b = fresh(4096);
        plantWide(b, 1500, "++UE4+Release-4.26-CL-0");
        EXPECT("GWT-BRANCH: Epic's '++UE4+Release-4.26-CL-0' reads 426 too", val(scan(b)) == 426);
    }
    static const char* kRefused[] = {
        "++Alabama+release.2.1",         // Avowed: a game release on a licensee depot
        "++Arkansas+release-1.2.0.1",    // The Outer Worlds 2
        "++TQ2S+tq2-beta-no-binaries",   // Titan Quest II
        "++stream+Main_TeamCity_Code",   // Hogwarts Legacy
        "++SNAPSHOTFOOTER+.",            // a footer marker several titles carry
        "++ue4+ue4_main+5.4",            // the version's major disagrees with the depot's
        "++ue4+ue4_main+4.270",          // not a whole token
        "++ue4+ue4_main+4.27.2",         // a token followed by '.', not a separator or the end
        "++ue4+ue4_main+4.27_hotfix",    // ...or by '_'
        "++ue4+ue4_main+14.27",          // a digit before it
        "++ue4+ue4_main_4.27",           // '_' does not separate a branch's parts
        "++ue4+ue4_main+4.17",           // below the needle table's 4.18 floor
        "++ue6+ue6_main+6.0",            // not a UE4 or UE5 depot
    };
    for (const char* s : kRefused) {
        auto b = fresh(4096);
        plantNarrow(b, 1500, s);
        auto w = fresh(4096);
        plantWide(w, 1500, s);
        const std::string label = std::string("GWT-BRANCH: refused, ascii and utf16: '") + s + "'";
        EXPECT(label.c_str(), !scan(b).found() && !scan(w).found());
    }
    {   // A non-printable byte inside an otherwise good, NUL-terminated branch: the printable rule alone refuses it.
        auto b = fresh(4096);
        plantNarrow(b, 1500, "++UE4+4.27-Nitro\x01");
        EXPECT("GWT-BRANCH: a branch holding a non-printable byte before its NUL is refused", !scan(b).found());
    }
    for (int wide = 0; wide <= 1; ++wide) {
        // kBranchMaxChars is the bound on a 97-byte stack buffer: 96 characters are read, 97 are not a branch name.
        const std::string at96 = "++UE4+4.27-" + std::string(Genau::kBranchMaxChars - 11, 'a');
        const std::string at97 = at96 + "a";
        auto b96 = fresh(4096);
        auto b97 = fresh(4096);
        if (wide) { plantWide(b96, 1500, at96.c_str()); plantWide(b97, 1500, at97.c_str()); }
        else      { plantNarrow(b96, 1500, at96.c_str()); plantNarrow(b97, 1500, at97.c_str()); }
        auto r96 = scan(b96);
        EXPECT(wide ? "GWT-BRANCH cap: a 96-character utf16 branch is read whole"
                    : "GWT-BRANCH cap: a 96-character ascii branch is read whole",
               val(r96) == 427 && strlen(r96.branch) == Genau::kBranchMaxChars);
        EXPECT(wide ? "GWT-BRANCH cap: a 97-character utf16 run is refused"
                    : "GWT-BRANCH cap: a 97-character ascii run is refused", !scan(b97).found());
    }
    {   // No NUL before a non-printable byte: the run is not a string, whatever it starts with.
        auto b = fresh(4096);
        Plant(b, 1500, "++ue4+main+4.27");
        b[1500 + 15] = 0x01;
        EXPECT("GWT-BRANCH: a run that ends in a non-printable byte, not a NUL, is refused", !scan(b).found());
    }
    {   // The cost property, as Tier 1's: no '+' byte, no compare.
        std::vector<uint8_t> nb(1u << 20, 'x');
        auto r = Genau::ScanVersionBranchName(nb.data(), nb.size());
        EXPECT("GWT-BRANCH gate: no '+' byte -> zero prefix compares", r.needlesCompared == 0 && !r.found());
        auto b = fresh(4096);
        plantWide(b, 1500, "++ue4+ue4_main+4.27");
        EXPECT("GWT-BRANCH gate: a planted branch issues compares", scan(b).needlesCompared > 0);
    }
}

// ── the sizeof(FProperty) family must move as ONE ──────────────────────────
//
// FSTRUCTPROP_STRUCT / FARRAYPROP_INNER / FBOOLPROP_FIELDSIZE / FBYTEPROP_ENUM all name the
// same slot (the first subclass field, == sizeof(FProperty)); FENUMPROP_ENUM sits 8 bytes
// later because FEnumProperty declares FNumericProperty* UnderlyingProp first.
//
// A writer that sets only some of them leaves the rest at the UE5.0-era 0x78/0x78/0x80, and
// a run taking a "keeping defaults" exit would then ship a SPLIT family for the whole
// session: TArray element descriptors and every enum-name read 8 bytes off while struct
// reads are correct. Deterministic, first run, no concurrency. docs/test-games.md records
// Solarpunk resolving through that heuristic fallback.
//
// This pins the INVARIANT. It cannot pin the wiring, which lives in Genau.cpp / Ubel.cpp and
// reaches only dll_core_test, but making the helper the only sane way to express the family is the
// structural half, and this is the half a build can check.
static void Test_SoftObjectPathSize() {
    // sizeof(FSoftObjectPath). The FName block pads UP to 8 before the trailing
    // FString, so under CasePreservingName the two engine eras want DIFFERENT constants
    // and neither a bare 0x10 nor a bare 0xC is right for both.

    // --- non-CPN: slot and sizeof coincide at 8, so nothing here can go wrong ---
    EXPECT("A9: non-CPN <=5.0  = 8 + 0x10 = 0x18",
           DynOff::FSoftObjectPathSizeFor(0x08, false) == 0x18);
    EXPECT("A9: non-CPN >=5.1  = 0x10 + 0x10 = 0x20",
           DynOff::FSoftObjectPathSizeFor(0x08, true) == 0x20);

    // --- CPN: the whole point ---
    EXPECT("A9: CPN >=5.1 -- two 0xC FNames are ALREADY 8-aligned (0x18) -> 0x28",
           DynOff::FSoftObjectPathSizeFor(0x0C, true) == 0x28);
    EXPECT("A9: CPN <=5.0 -- a LONE 0xC FName pads to 0x10 -> 0x20",
           DynOff::FSoftObjectPathSizeFor(0x0C, false) == 0x20);

    // --- the two wrong answers this function exists to make unreachable ---
    EXPECT("A9: the old bare-0x10 bug gave 0x30 for CPN >=5.1; we must not",
           DynOff::FSoftObjectPathSizeFor(0x0C, true) != 0x30);
    EXPECT("A9: a naive bare-0xC would give 0x1C for CPN <=5.0; we must not",
           DynOff::FSoftObjectPathSizeFor(0x0C, false) != 0x1C);

    // --- ⚠ THE REAL DAMAGE, end to end. With a 0x30 payload, a CPN 5.1 TAGGED
    //     pointer (true ElementSize 0x38) yields 0x08 -- ACCEPTED and LATCHED as a
    //     measurement, silently outranking the version fallback. With the correct
    //     payload the same input yields the true 0x10. ---
    {
        const int trueTagged = 0x10;
        const int elemSize   = trueTagged + DynOff::FSoftObjectPathSizeFor(0x0C, true); // 0x38
        EXPECT("A9: correct payload recovers the TRUE tagged envelope",
               DynOff::PersistentPtrEnvelopeFor(elemSize, DynOff::FSoftObjectPathSizeFor(0x0C, true),
                                                0x10, -1, 502) == trueTagged);
        EXPECT("A9: the stale 0x30 payload silently yields the WRONG 0x08 instead",
               DynOff::PersistentPtrEnvelopeFor(elemSize, 0x30, 0x10, -1, 502) == 0x08);
    }

    // --- the result is always 8-aligned (the FString tail guarantees it) and always
    //     leaves room for the FString itself ---
    for (int fn : { 0x08, 0x0C }) {
        for (bool tlap : { false, true }) {
            const int sz = DynOff::FSoftObjectPathSizeFor(fn, tlap);
            EXPECT("A9: FSoftObjectPath size is 8-aligned", (sz % 8) == 0);
            EXPECT("A9: FSoftObjectPath leaves room for the FString header", sz >= 0x18);
        }
    }
}

static void Test_FunctionFlagsOffset() {
    // [A2-UFUNC-TAIL-4X] the tail behind FunctionFlags: a uint16 RepOffset on 4.11-4.17 ONLY.
    for (unsigned v = 411; v <= 417; ++v)
        EXPECT("UFUNC-TAIL: 4.11-4.17 carry RepOffset -> shift 2", DynOff::FunctionTailShiftFor(v) == 2);
    for (unsigned v : { 418u, 419u, 421u, 422u, 424u, 425u, 427u, 500u, 505u, 508u })
        EXPECT("UFUNC-TAIL: 4.18+ has no RepOffset -> shift 0", DynOff::FunctionTailShiftFor(v) == 0);
    EXPECT("UFUNC-TAIL: an UNKNOWN version (0) keeps the old reads", DynOff::FunctionTailShiftFor(0) == 0);
    EXPECT("UFUNC-TAIL: below the 4.11 floor is not guessed", DynOff::FunctionTailShiftFor(410) == 0);
    // ...and the UProperty subclass start WalkFunctions' Struct / PropertyClass reads use.
    EXPECT("UFUNC-TAIL: 4.15 subclass start 0x50 -> 0x78",
           DynOff::UPropertySubclassStartFor(0x50, 415, false) == 0x78);
    EXPECT("UFUNC-TAIL: 4.18 subclass start 0x44 -> 0x70",
           DynOff::UPropertySubclassStartFor(0x44, 418, false) == 0x70);
    EXPECT("UFUNC-TAIL: an unknown version keeps the old +0x2C",
           DynOff::UPropertySubclassStartFor(0x44, 0, false) == 0x70);
    for (unsigned v = 411; v <= 509; ++v)
        for (bool cpn : { false, true })
            EXPECT("UFUNC-TAIL: the subclass start IS UBoolPropFieldSizeFor at every known version",
                   DynOff::UPropertySubclassStartFor(0x50, v, cpn) == DynOff::UBoolPropFieldSizeFor(0x50, v, cpn));

    // No `>= 550 -> 0xC0` band. 550 is not producible (versions are major*100+minor,
    // capped at 509), and the band must not be retargeted either, because 0xC0 is
    // FirstPropertyToInit (an FProperty*) from UE 5.x. Both readers accept on `!= 0`, so
    // a retarget would latch a pointer's low dword.

    // --- measured rows, from the 31 UVTD MemberVarLayout templates ---
    EXPECT("A3: 4.11 = 0x88", DynOff::FunctionFlagsOffsetFor(411, false) == 0x88);
    EXPECT("A3: 4.21 = 0x88 -- NOT 0x98; the old `>= 421` band was off by one",
           DynOff::FunctionFlagsOffsetFor(421, false) == 0x88);
    EXPECT("A3: 4.22 = 0x98", DynOff::FunctionFlagsOffsetFor(422, false) == 0x98);
    EXPECT("A3: 4.24 = 0x98", DynOff::FunctionFlagsOffsetFor(424, false) == 0x98);
    EXPECT("A3: 4.25 = 0xB0", DynOff::FunctionFlagsOffsetFor(425, false) == 0xB0);

    // --- FLAT for nine consecutive versions, 4.25 through 5.8. This is the property a
    //     0xC0 band would contradict, so assert it across the whole range. ---
    for (unsigned v : { 425u, 426u, 427u, 500u, 501u, 502u, 503u, 504u, 505u, 506u, 507u, 508u }) {
        EXPECT("A3: FunctionFlags is 0xB0 for every version 4.25-5.8",
               DynOff::FunctionFlagsOffsetFor(v, false) == 0xB0);
    }

    // --- 0xC0 IS FirstPropertyToInit. No version, in either case-preserving mode, may
    //     ever resolve to it, and it must not appear in the fallback sweep either. ---
    for (unsigned v = 411; v <= 509; ++v) {
        EXPECT("A3: no version resolves to 0xC0 (FirstPropertyToInit)",
               DynOff::FunctionFlagsOffsetFor(v, false) != 0xC0);
        EXPECT("A3: no CPN version resolves to 0xC0 either",
               DynOff::FunctionFlagsOffsetFor(v, true) != 0xC0);
    }
    for (int off : DynOff::FUNCTIONFLAGS_SWEEP) {
        EXPECT("A3: the sweep never tries 0xC0", off != 0xC0);
        EXPECT("A3: the sweep never tries 0xA8, which matches no version", off != 0xA8);
    }

    // --- case-preserving adds a uniform +8 (measured: 4_27_CasePreserving = 0xB8 vs
    //     4_27's 0xB0), and both readers must apply it. ---
    EXPECT("A3: 4.27 CPN = 0xB8", DynOff::FunctionFlagsOffsetFor(427, true) == 0xB8);
    for (unsigned v = 411; v <= 508; ++v) {
        if (v % 100 > 27 && v < 500) continue;
        EXPECT("A3: CPN is exactly +8 at every version",
               DynOff::FunctionFlagsOffsetFor(v, true)
                   == DynOff::FunctionFlagsOffsetFor(v, false) + 8);
    }

    // --- the sweep must be able to reach every value the table can produce, or the
    //     fallback cannot rescue a version whose primary read came back 0 ---
    for (unsigned v = 411; v <= 508; ++v) {
        if (v % 100 > 27 && v < 500) continue;
        for (bool cpn : { false, true }) {
            const int want = DynOff::FunctionFlagsOffsetFor(v, cpn);
            bool found = false;
            for (int off : DynOff::FUNCTIONFLAGS_SWEEP) if (off == want) found = true;
            EXPECT("A3: the sweep covers every offset the table can produce", found);
        }
    }

    // --- 0xB8 must be tried BEFORE anything that is not a real FunctionFlags offset,
    //     not left last behind 0xC0 and 0xA8. ---
    int idxB8 = -1, idxLast = -1, n = 0;
    for (int off : DynOff::FUNCTIONFLAGS_SWEEP) { if (off == 0xB8) idxB8 = n; idxLast = n; ++n; }
    EXPECT("A3: 0xB8 (the case-preserving 4.25+ value) is in the sweep", idxB8 >= 0);
    EXPECT("A3: 0xB8 is not left until last", idxB8 < idxLast);
    EXPECT("A3: 0xB0 is tried first -- it covers 4.25 through 5.8",
           DynOff::FUNCTIONFLAGS_SWEEP[0] == 0xB0);
    // --- [VND583-01] The version table above is only a FALLBACK. On a layout whose UObject is
    //     shifted it lands inside UStruct::ScriptObjectReferences: DQ XI S (4.18, measured
    //     PropertiesSize 0x50) has FunctionFlags at 0x98 where the table says 0x88, and FF7R's
    //     fork has it at 0x90. FunctionFlags - PropertiesSize is 0x48 in UProperty mode
    //     (4.08-4.24) and 0x58 in FProperty mode (4.25-5.08, case-preserving included) in all
    //     31 UEPseudo tables and the RE-UE4SS MemberVarLayout templates:
    //       4.18/4.21 0x40->0x88   4.22/4.24 0x50->0x98   4.25/4.27/5.01/5.08 0x58->0xB0
    //       4.27 CPN 0x60->0xB8
    EXPECT("VND583-01: 4.18 stock, PropertiesSize 0x40 -> 0x88",
           DynOff::FunctionFlagsFromPropsSize(0x40, false) == 0x88);
    EXPECT("VND583-01: 4.22-4.24, PropertiesSize 0x50 -> 0x98",
           DynOff::FunctionFlagsFromPropsSize(0x50, false) == 0x98);
    EXPECT("VND583-01: 4.25-5.8 FProperty, PropertiesSize 0x58 -> 0xB0",
           DynOff::FunctionFlagsFromPropsSize(0x58, true) == 0xB0);
    EXPECT("VND583-01: 4.27 case-preserving, PropertiesSize 0x60 -> 0xB8",
           DynOff::FunctionFlagsFromPropsSize(0x60, true) == 0xB8);
    // The relation reproduces the version table on every STOCK layout, so measuring can only
    // change the answer where the layout is not stock.
    for (unsigned v : { 411u, 418u, 421u })
        EXPECT("VND583-01: stock 4.11-4.21 agrees with the table",
               DynOff::FunctionFlagsFromPropsSize(0x40, false) == DynOff::FunctionFlagsOffsetFor(v, false));
    for (unsigned v : { 422u, 424u })
        EXPECT("VND583-01: stock 4.22-4.24 agrees with the table",
               DynOff::FunctionFlagsFromPropsSize(0x50, false) == DynOff::FunctionFlagsOffsetFor(v, false));
    for (unsigned v : { 425u, 427u, 501u, 508u })
        EXPECT("VND583-01: stock 4.25-5.8 agrees with the table",
               DynOff::FunctionFlagsFromPropsSize(0x58, true) == DynOff::FunctionFlagsOffsetFor(v, false));
    EXPECT("VND583-01: stock 4.27 CPN agrees with the table",
           DynOff::FunctionFlagsFromPropsSize(0x60, true) == DynOff::FunctionFlagsOffsetFor(427, true));

    // The primary: the MEASURED PropertiesSize when the offsets probe validated, else the table.
    EXPECT("VND583-01: DQ XI S shape -- a measured 0x50 on 4.18 gives 0x98, not the table's 0x88",
           DynOff::FunctionFlagsPrimaryFor(418, false, 0x50, true, false) == 0x98);
    EXPECT("VND583-01: an UNMEASURED PropertiesSize keeps the version table",
           DynOff::FunctionFlagsPrimaryFor(418, false, 0x50, false, false) == 0x88);
    EXPECT("VND583-01: an unmeasured 4.27 CPN keeps the table's +8",
           DynOff::FunctionFlagsPrimaryFor(427, true, 0x58, false, true) == 0xB8);
    EXPECT("VND583-01: a nonsense PropertiesSize (0) is not trusted even if 'validated'",
           DynOff::FunctionFlagsPrimaryFor(425, false, 0, true, true) == 0xB0);
    // [VND10-A1] Phantom Blade Zero: PropertiesSize 0xA8, found past ChildProperties + 8, gives FunctionFlags 0x100.
    EXPECT("VND10-A1: a licensee PropertiesSize 0xA8 gives FunctionFlags 0x100",
           DynOff::FunctionFlagsPrimaryFor(507, false, 0xA8, true, true, true) == 0x100);
    EXPECT("VND10-A1: ...but 0xA8 without the licensee measurement keeps the table, as before",
           DynOff::FunctionFlagsPrimaryFor(507, false, 0xA8, true, true) == 0xB0);
    EXPECT("VND10-A1: ...and an unmeasured run keeps the table even with it",
           DynOff::FunctionFlagsPrimaryFor(507, false, 0xA8, false, true, true) == 0xB0);
    EXPECT("VND10-A1: a stock 0x58 answers the same with or without the licensee flag",
           DynOff::FunctionFlagsPrimaryFor(507, false, 0x58, true, true, true) == 0xB0
           && DynOff::FunctionFlagsPrimaryFor(507, false, 0x58, true, true) == 0xB0);
    EXPECT("VND10-A1: the licensee ceiling still refuses a PropertiesSize past it",
           DynOff::FunctionFlagsPrimaryFor(507, false, 0x108, true, true, true) == 0xB0);

    // The vote's per-sample rule: at the right offset, NumParms equals the function's own
    // CPF_Parm count and ParmsSize covers the last parameter (rounded up by at most 16).
    EXPECT("VND583-01: exact NumParms and ParmsSize match",
           DynOff::FunctionTailMatches(2, 8, 2, 8));
    EXPECT("VND583-01: ParmsSize rounded up past the last param still matches",
           DynOff::FunctionTailMatches(3, 16, 3, 12));
    EXPECT("VND583-01: a wrong NumParms does not match",
           !DynOff::FunctionTailMatches(2, 8, 3, 8));
    EXPECT("VND583-01: a ParmsSize that does not reach the last param does not match",
           !DynOff::FunctionTailMatches(2, 4, 2, 8));
    EXPECT("VND583-01: a function with no parameters cannot vote",
           !DynOff::FunctionTailMatches(0, 0, 0, 0));
    EXPECT("VND583-01: an absurd ParmsSize (a pointer's low bytes) does not match",
           !DynOff::FunctionTailMatches(2, 0x4000, 2, 8));
}

// [UE-OVERRIDE-411] A ProcessEvent buffer is never smaller than the function's own parameter chain, whatever
// ParmsSize the version's tail read gave. The block is K2_SetActorLocation-shaped on a 4.18 layout: NewLocation +0x0
// (12), bSweep +0xC, SweepHitResult +0x10 (0x88), bTeleport +0x98, the bool return +0x99 -- ParmsSize 0x9A,
// ReturnValueOffset 0x99.
static void Test_ProcessEventBufferBytes() {
    using DynOff::ProcessEventBufferBytes;
    EXPECT("PEBuf: a correct ParmsSize stands", ProcessEventBufferBytes(0x9A, 0x9A) == 0x9A);
    // Read with 4.11-4.17's +2 (a 4.17 override on that title): ParmsSize comes from ReturnValueOffset.
    EXPECT("PEBuf ⭐: ParmsSize read from ReturnValueOffset (0x99) still gets the whole block",
           ProcessEventBufferBytes(0x99, 0x9A) == 0x9A);
    // The reverse: a 4.11-4.17 layout read without the shift takes NumParms for ParmsSize.
    EXPECT("PEBuf ⭐: ParmsSize read from NumParms (5) still gets the whole block",
           ProcessEventBufferBytes(5, 0x9A) == 0x9A);
    EXPECT("PEBuf ⭐: a ReturnValueOffset of 0 read as ParmsSize (an FVector getter) still gets the FVector",
           ProcessEventBufferBytes(0, 12) == 12);
    EXPECT("PEBuf: a ParmsSize past the chain's end is kept", ProcessEventBufferBytes(0x10, 0xC) == 0x10);
    EXPECT("PEBuf: no chain read keeps ParmsSize", ProcessEventBufferBytes(0x18, 0) == 0x18);
    EXPECT("PEBuf: a chain end past 0xFFFF is no parameter block (ParmsSize is a uint16)",
           ProcessEventBufferBytes(0x18, 0x10000) == 0x18);
    EXPECT("PEBuf: ...and 0xFFFF itself can be one", ProcessEventBufferBytes(0x18, 0xFFFF) == 0xFFFF);
    EXPECT("PEBuf: a negative end is no chain", ProcessEventBufferBytes(0x18, -4) == 0x18);
    EXPECT("PEBuf: no ParmsSize and no chain is an empty buffer", ProcessEventBufferBytes(0, 0) == 0);
}

// [UE-OVERRIDE-411] An override must keep the readers on the tail the game's own UFunctions measure.
static void Test_CheckTailForVersion() {
    using DynOff::CheckTailForVersion;
    using DynOff::TailCheck;
    EXPECT("TailBase: 4.15 reads the tail 2 behind FunctionFlags", DynOff::FunctionTailBaseFor(415, 0x88, 0) == 0x8A);
    EXPECT("TailBase: 4.18 reads it at FunctionFlags", DynOff::FunctionTailBaseFor(418, 0x88, 0) == 0x88);
    EXPECT("TailBase: the vote's extra adds on top", DynOff::FunctionTailBaseFor(505, 0xB0, 4) == 0xB4);
    // A 4.18 title (OCTOPATH / DQ XI S): FunctionFlags 0x88, NumParms 0x8C -- the tail base is 0x88.
    EXPECT("TailCheck ⭐: 4.17 on a 4.18 tail contradicts it (ParmsSize would come from ReturnValueOffset)",
           CheckTailForVersion(417, 0x88, 0x88) == TailCheck::Contradicts);
    EXPECT("TailCheck ⭐: ...and so does the floor, 4.11", CheckTailForVersion(411, 0x88, 0x88) == TailCheck::Contradicts);
    EXPECT("TailCheck: 4.18 agrees", CheckTailForVersion(418, 0x88, 0x88) == TailCheck::Agrees);
    EXPECT("TailCheck: 4.21 keeps the same tail and agrees", CheckTailForVersion(421, 0x88, 0x88) == TailCheck::Agrees);
    // The inverse the widening lets a user correct: a 4.15 title (RepOffset first, base 0x8A) misdetected as 4.18+.
    EXPECT("TailCheck ⭐: 4.15 on a 4.11-4.17 tail agrees", CheckTailForVersion(415, 0x88, 0x8A) == TailCheck::Agrees);
    EXPECT("TailCheck ⭐: 4.18 on that tail contradicts it", CheckTailForVersion(418, 0x88, 0x8A) == TailCheck::Contradicts);
    // Split Fiction's tail sits +4 later on 5.x. [OVERRIDE-REVIEW2-LOWS] The extra is the one the measurement
    // implies, never the vote's latched one -- a vote run under a version from the wrong side of 4.18 decides nothing
    // and latches 0, and judged with that 0 the version that fits would be refused for the rest of the session (the
    // live route is dll_core_test's OVERRIDEEXTRA).
    EXPECT("TailCheck ⭐: a 5.x tail with the +4 extra agrees at 5.5, whatever the vote latched",
           CheckTailForVersion(505, 0xB0, 0xB4) == TailCheck::Agrees);
    EXPECT("TailCheck: ...and 4.17 on it contradicts", CheckTailForVersion(417, 0xB0, 0xB4) == TailCheck::Contradicts);
    EXPECT("TailCheck ⭐: 4.15 on a +4 4.11-4.17 tail agrees (a vote under 4.18 could not find it)",
           CheckTailForVersion(415, 0x88, 0x8E) == TailCheck::Agrees);
    EXPECT("TailCheck: ...and 4.18 on it contradicts", CheckTailForVersion(418, 0x88, 0x8E) == TailCheck::Contradicts);
    EXPECT("TailCheck control: no extra the vote weighs explains a gap of 8", CheckTailForVersion(505, 0xB0, 0xB8) == TailCheck::Contradicts);
    EXPECT("TailCheck control: ...nor a tail before FunctionFlags", CheckTailForVersion(505, 0xB0, 0xAC) == TailCheck::Contradicts);
    // Nothing to judge is never a refusal.
    EXPECT("TailCheck: nothing measured is Unmeasured", CheckTailForVersion(417, 0x88, -1) == TailCheck::Unmeasured);
    EXPECT("TailCheck: no FunctionFlags offset is Unmeasured", CheckTailForVersion(417, 0, 0x88) == TailCheck::Unmeasured);
    // Whatever FunctionFlags offset is judged, an extra of 0 or 4 explains a measured base for one side of 4.18 only:
    // the two sides' shifts differ by 2.
    int bothSides = 0;
    for (int flags : { 0x88, 0x90, 0x98, 0xA0, 0xB0, 0xB8 })
        for (int base = flags - 8; base <= flags + 12; ++base)
            if (CheckTailForVersion(417, flags, base) == TailCheck::Agrees
                && CheckTailForVersion(418, flags, base) == TailCheck::Agrees)
                ++bothSides;
    EXPECT("TailCheck: no measured base fits both sides of 4.18", bothSides == 0);
}

// [OVERRIDE-REVIEW2-LOWS] An override persisted by an older build, or chosen before any scan, is applied at every
// launch, and the vote that measures the contradiction would say so in the log alone. get_pointers says it, by the
// refusal's own verdict.
static void Test_OverrideContradictsTail() {
    using DynOff::OverrideContradictsTail;
    EXPECT("OverrideTail ⭐: a persisted 4.17 on a 4.18 tail is contradicted", OverrideContradictsTail(true, 417, 0x88, 0x88));
    EXPECT("OverrideTail ⭐: ...and 4.18 on a 4.11-4.17 tail", OverrideContradictsTail(true, 418, 0x88, 0x8A));
    EXPECT("OverrideTail ⭐: ...and 4.17 on a +4 5.x tail", OverrideContradictsTail(true, 417, 0xB0, 0xB4));
    EXPECT("OverrideTail control: an override that fits is not", !OverrideContradictsTail(true, 418, 0x88, 0x88));
    EXPECT("OverrideTail control: ...nor 4.15 on its own tail", !OverrideContradictsTail(true, 415, 0x88, 0x8A));
    EXPECT("OverrideTail control: ...nor 5.5 on the +4 tail, whatever the vote latched",
           !OverrideContradictsTail(true, 505, 0xB0, 0xB4));
    EXPECT("OverrideTail: a DETECTED version is not the user's override to take back",
           !OverrideContradictsTail(false, 417, 0x88, 0x88));
    EXPECT("OverrideTail: nothing measured is never a contradiction", !OverrideContradictsTail(true, 417, 0x88, -1));
    EXPECT("OverrideTail: ...nor a tail with no FunctionFlags offset", !OverrideContradictsTail(true, 417, 0, 0x88));
    // One verdict with the refusal: wherever set_ue_version_override would refuse the version, the note shows.
    int disagree = 0;
    char first[96] = "none";
    for (unsigned v : { 411u, 415u, 417u, 418u, 421u, 427u, 500u, 505u, 508u })
        for (int base : { 0x88, 0x8A, 0x8C, 0x8E, 0xB0, 0xB4 }) {
            const bool refused = DynOff::CheckTailForVersion(v, 0x88, base) == DynOff::TailCheck::Contradicts;
            if (OverrideContradictsTail(true, v, 0x88, base) != refused && disagree++ == 0)
                snprintf(first, sizeof(first), "v %u base 0x%X", v, base);
        }
    if (disagree != 0) std::printf("    OverrideTail: %d disagreement(s), the first %s\n", disagree, first);
    EXPECT("OverrideTail: the note and the refusal give one verdict", disagree == 0);
}

// [UE-OVERRIDE-411] A refusal alone holds only while a measurement exists in-process; a persisted override, a pick made
// before any scan, or a misdetection would reach the readers unchecked and move every tail read by 2. So the
// measurement drives the readers whatever the version.
static void Test_FunctionTailReadBase() {
    using DynOff::FunctionTailReadBase;
    EXPECT("TailRead ⭐: a 4.15 tail measured at +0x8A is read there under 4.18",
           FunctionTailReadBase(418, 0x88, 0, 0x8A) == 0x8A);
    EXPECT("TailRead ⭐: a 4.18 tail measured at +0x88 is read there under 4.17",
           FunctionTailReadBase(417, 0x88, 0, 0x88) == 0x88);
    EXPECT("TailRead ⭐: ...and under the new floor, 4.11", FunctionTailReadBase(411, 0x88, 0, 0x88) == 0x88);
    EXPECT("TailRead: a right version agrees with its measurement (4.18)", FunctionTailReadBase(418, 0x88, 0, 0x88) == 0x88);
    EXPECT("TailRead: Split Fiction's +4 extra agrees with its measurement", FunctionTailReadBase(505, 0xB0, 4, 0xB4) == 0xB4);
    EXPECT("TailRead control: nothing measured keeps the version's base (4.15)", FunctionTailReadBase(415, 0x88, 0, -1) == 0x8A);
    EXPECT("TailRead control: ...and 4.18's", FunctionTailReadBase(418, 0x88, 0, -1) == 0x88);
    EXPECT("TailRead control: ...and the extra", FunctionTailReadBase(505, 0xB0, 4, -1) == 0xB4);
}

// [UE-OVERRIDE-411] The tail measurement's winner, at the FunctionFlags vote's own bar.
static void Test_PickMeasuredTailBase() {
    using DynOff::PickMeasuredTailBase;
    const int bases[] = { 0x88, 0x8A, 0x8C, 0x8E };
    { const int hits[] = { 0, 10, 0, 0 };
      EXPECT("TailPick ⭐: 10 of 10 at one base wins", PickMeasuredTailBase(bases, hits, 4, 10) == 0x8A); }
    { const int hits[] = { 6, 0, 0, 0 };
      EXPECT("TailPick: 6 of 10 is the 60% the vote needs", PickMeasuredTailBase(bases, hits, 4, 10) == 0x88); }
    { const int hits[] = { 5, 0, 0, 0 };
      EXPECT("TailPick: 5 of 10 is not", PickMeasuredTailBase(bases, hits, 4, 10) == -1); }
    { const int hits[] = { 7, 0, 0, 0 };
      EXPECT("TailPick: 7 samples are too few, however unanimous", PickMeasuredTailBase(bases, hits, 4, 7) == -1); }
    { const int hits[] = { 8, 0, 0, 0 };
      EXPECT("TailPick: 8 of 8 is enough", PickMeasuredTailBase(bases, hits, 4, 8) == 0x88); }
    { const int hits[] = { 0, 0, 0, 39 };
      EXPECT("TailPick: 39 of 64 is 60%", PickMeasuredTailBase(bases, hits, 4, 64) == 0x8E); }
    { const int hits[] = { 0, 0, 0, 38 };
      EXPECT("TailPick: 38 of 64 is not", PickMeasuredTailBase(bases, hits, 4, 64) == -1); }
    { const int hits[] = { 9, 9, 0, 0 };
      EXPECT("TailPick: two bases tied at the top decide nothing", PickMeasuredTailBase(bases, hits, 4, 10) == -1); }
    { const int hits[] = { 9, 2, 2, 0 };
      EXPECT("TailPick: a tie below the top does not matter", PickMeasuredTailBase(bases, hits, 4, 10) == 0x88); }
    EXPECT("TailPick: no candidates is -1", PickMeasuredTailBase(bases, bases, 0, 10) == -1);
}

// [VND583-02] UField::Next must be measured in FProperty mode (4.25+) too, not only FField::Next:
// on a 4.25+ title whose UObject has an extra 8-byte tail (The Pathless: UField Next 0x30,
// SuperStruct 0x48) an unmeasured UField::Next makes WalkFunctions step the wrong member. The
// probe walks a UClass's Children chain at each candidate; PickUFieldNextOffset takes the FIRST
// candidate (default first) that chains >= 2 Function hops, and PickUFieldNextOffsetOwned, the
// FProperty probe's, prefers the chain through the class's own functions.
static void Test_UFieldNextFProperty() {
    const int offs[] = { 0x28, 0x30, 0x20, 0x38, 0x40, 0x48 };
    {   const int hops[] = { 3, 0, 0, 0, 0, 0 };
        EXPECT("VND583-02: a stock chain keeps the default 0x28", DynOff::PickUFieldNextOffset(offs, hops, 6) == 0x28); }
    {   const int hops[] = { 0, 3, 0, 0, 0, 0 };
        EXPECT("VND583-02: The Pathless shape (Next at 0x30) is measured, not defaulted",
               DynOff::PickUFieldNextOffset(offs, hops, 6) == 0x30); }
    {   const int hops[] = { 1, 3, 0, 0, 0, 0 };
        EXPECT("VND583-02: ONE hop is not a chain -- a single Function pointer can be a coincidence",
               DynOff::PickUFieldNextOffset(offs, hops, 6) == 0x30); }
    {   const int hops[] = { 0, 0, 0, 0, 0, 0 };
        EXPECT("VND583-02: nothing chains -> -1 (the caller keeps the default and says so)",
               DynOff::PickUFieldNextOffset(offs, hops, 6) == -1); }
    {   const int hops[] = { 2, 3, 0, 0, 0, 0 };
        EXPECT("VND583-02: two candidates chain -> the earlier (the default) wins",
               DynOff::PickUFieldNextOffset(offs, hops, 6) == 0x28); }

    // [VND13-B4] The FProperty probe also counts the hops whose function's Outer is the class walked.
    {   const int hops[] = { 2, 3, 0, 0, 0, 0 }, owned[] = { 0, 3, 0, 0, 0, 0 };
        EXPECT("VND13-B4 ⭐: a chain through another class's functions loses to the class's own, though it comes first",
               DynOff::PickUFieldNextOffsetOwned(offs, hops, owned, 6) == 0x30); }
    {   const int hops[] = { 3, 3, 0, 0, 0, 0 }, owned[] = { 3, 3, 0, 0, 0, 0 };
        EXPECT("VND13-B4: two chains through the class's own functions -> the earlier (the default) wins",
               DynOff::PickUFieldNextOffsetOwned(offs, hops, owned, 6) == 0x28); }
    {   const int hops[] = { 3, 2, 0, 0, 0, 0 }, owned[] = { 1, 2, 0, 0, 0, 0 };
        EXPECT("VND13-B4 ⭐: more owned hops win over more hops",
               DynOff::PickUFieldNextOffsetOwned(offs, hops, owned, 6) == 0x30); }
    {   const int hops[] = { 0, 3, 0, 0, 0, 0 }, owned[] = { 0, 0, 0, 0, 0, 0 };
        EXPECT("VND13-B4: no hop's Outer is readable as the class -> the first chain, as before",
               DynOff::PickUFieldNextOffsetOwned(offs, hops, owned, 6) == 0x30); }
    {   const int hops[] = { 1, 0, 0, 0, 0, 0 }, owned[] = { 1, 0, 0, 0, 0, 0 };
        EXPECT("VND13-B4: one owned hop is still no chain -> -1",
               DynOff::PickUFieldNextOffsetOwned(offs, hops, owned, 6) == -1); }
}

// [VND583-03] alignof(FName) is 8 on non-case-preserving UE 4.11-4.21 (a union with
// uint64 CompositeComparisonValue, removed in 4.22), 4 everywhere else.
static void Test_FNameAlign() {
    for (unsigned v : { 411u, 414u, 417u, 418u, 421u })
        EXPECT("VND583-03: non-CPN 4.11-4.21 -> alignof(FName) 8", DynOff::FNameAlignFor(v, false) == 8);
    for (unsigned v : { 422u, 424u, 425u, 427u, 500u, 504u, 508u })
        EXPECT("VND583-03: 4.22+ dropped the union -> 4", DynOff::FNameAlignFor(v, false) == 4);
    EXPECT("VND583-03: a case-preserving 4.18 has no union -> 4", DynOff::FNameAlignFor(418, true) == 4);
    EXPECT("VND583-03: an unknown version keeps the old 4", DynOff::FNameAlignFor(0, false) == 4);
    EXPECT("VND583-03: below the 4.11 floor keeps 4", DynOff::FNameAlignFor(410, false) == 4);
    // What it changes: TMap<FName, int32> on 4.18 strides 24 (pair 16, align 8), not 20.
    const int a418 = DynOff::FNameAlignFor(418, false);
    EXPECT("VND583-03: TMap<FName,int32> on 4.18 -- value still at +8",
           Macht::ComputeMapValueOffset(8, 4, 4) == 8);
    EXPECT("VND583-03: TMap<FName,int32> on 4.18 strides 24, not 20",
           Macht::ComputeSetElementStride(12, a418 > 4 ? a418 : 4) == 24);
    EXPECT("VND583-03 control: the same map on 4.22 strides 20",
           Macht::ComputeSetElementStride(12, DynOff::FNameAlignFor(422, false)) == 20);
    // The measurement's gate: a single-FName struct's MinAlignment, taken only when its size is
    // FName's own and the value is 4 or 8.
    EXPECT("VND583-03: measured 8 on an 8-byte struct -> 8",  DynOff::PickFNameAlign(8, 8, 8) == 8);
    EXPECT("VND583-03: measured 4 on an 8-byte struct -> 4",  DynOff::PickFNameAlign(4, 8, 8) == 4);
    EXPECT("VND583-03: case-preserving 12-byte struct, 4 -> 4", DynOff::PickFNameAlign(4, 12, 12) == 4);
    EXPECT("VND583-03: a size that is not FName's is refused", DynOff::PickFNameAlign(8, 12, 8) == 0);
    EXPECT("VND583-03: alignment 2 is refused",  DynOff::PickFNameAlign(2, 8, 8) == 0);
    EXPECT("VND583-03: alignment 16 is refused", DynOff::PickFNameAlign(16, 8, 8) == 0);
    EXPECT("VND583-03: an unread alignment (0) is refused", DynOff::PickFNameAlign(0, 8, 8) == 0);
}

// [VND583-07] FName::Number is +8 only where the DisplayIndex sits at +4 (CPN UE4 / 5.0).
static void Test_FNameNumberOffset() {
    EXPECT("A9-11: a standard FName keeps Number at +4", DynOff::PickFNameNumberOffset(false, 100, 0) == 4);
    EXPECT("A9-11: CPN with the DisplayIndex at +4 (UE4 / 5.0) -> Number at +8", DynOff::PickFNameNumberOffset(true, 100, 0) == 8);
    EXPECT("A9-11: CPN with the DisplayIndex at +8 (5.1+) -> Number at +4", DynOff::PickFNameNumberOffset(true, 0, 745) == 4);
    EXPECT("A9-11: CPN with no evidence keeps +4", DynOff::PickFNameNumberOffset(true, 0, 0) == 4);
    EXPECT("VND583-07: a standard FName has no DisplayIndex", DynOff::FNameDisplayOffsetFor(false, 8, 4) == -1);
    EXPECT("VND583-07: CPN 5.1+ has it last", DynOff::FNameDisplayOffsetFor(true, 12, 4) == 8);
    EXPECT("VND583-07: CPN UE4 / 5.0 has it before Number", DynOff::FNameDisplayOffsetFor(true, 12, 8) == 4);
    EXPECT("VND583-07: CPN with Number moved out has it beside the comparison index", DynOff::FNameDisplayOffsetFor(true, 8, 4) == 4);
}

// [VND583-07] sizeof(FName) is measured from the engine's NameProperty ElementSize, within the family.
static void Test_FNameSizePick() {
    EXPECT("A9-1: case-preserving 5.4 editor, 12 on 331 of 331 -> 12", DynOff::PickFNameSize(true, 12, 331, 331) == 12);
    EXPECT("A9-1: standard, 8 on 64 of 64 -> 8", DynOff::PickFNameSize(false, 8, 64, 64) == 8);
    EXPECT("A9-1: standard + UE_FNAME_OUTLINE_NUMBER, 4 -> 4", DynOff::PickFNameSize(false, 4, 20, 20) == 4);
    EXPECT("A9-1: case-preserving + outline number, 8 -> 8", DynOff::PickFNameSize(true, 8, 20, 20) == 8);
    EXPECT("A9-1: 12 on a standard build is not its family -> 0", DynOff::PickFNameSize(false, 12, 50, 50) == 0);
    EXPECT("A9-1: the old 0x10 myth is no FName size -> 0", DynOff::PickFNameSize(true, 16, 50, 50) == 0);
    EXPECT("A9-1: four samples are too few -> 0", DynOff::PickFNameSize(false, 8, 4, 4) == 0);
    EXPECT("A9-1: 6 of 10 is not three quarters -> 0", DynOff::PickFNameSize(false, 8, 6, 10) == 0);
    EXPECT("A9-1: 6 of 8 is three quarters -> 12", DynOff::PickFNameSize(true, 12, 6, 8) == 12);
}

// [VND583-DOC D7-04] Force-null: strong and weak pointers are held; soft / lazy stay refused.
static void Test_ObjectNullShape() {
    using Solide::ObjectNullShape;
    EXPECT("D7-04: a strong ObjectProperty is held at 0", Solide::ObjectNullShapeFor("ObjectProperty", 8) == ObjectNullShape::Strong);
    EXPECT("D7-04: an 8-byte WeakObjectProperty is held at UE's own null", Solide::ObjectNullShapeFor("WeakObjectProperty", 8) == ObjectNullShape::Weak);
    EXPECT("D7-04: a 16-byte (remote-handle) WeakObjectProperty is refused -- serial 0 is not its null",
           Solide::ObjectNullShapeFor("WeakObjectProperty", 16) == ObjectNullShape::Refused);
    EXPECT("D7-04: an unread (0) ElementSize refuses a weak pointer", Solide::ObjectNullShapeFor("WeakObjectProperty", 0) == ObjectNullShape::Refused);
    EXPECT("D7-04: a SoftObjectProperty stays refused (its path re-resolves)", Solide::ObjectNullShapeFor("SoftObjectProperty", 0x28) == ObjectNullShape::Refused);
    EXPECT("D7-04: a SoftClassProperty stays refused", Solide::ObjectNullShapeFor("SoftClassProperty", 0x28) == ObjectNullShape::Refused);
    EXPECT("D7-04: a LazyObjectProperty stays refused (its GUID re-resolves)", Solide::ObjectNullShapeFor("LazyObjectProperty", 0x1C) == ObjectNullShape::Refused);
    EXPECT("D7-04: a numeric type is not a pointer", Solide::ObjectNullShapeFor("IntProperty", 4) == ObjectNullShape::Refused);
    EXPECT("D7-04: UE4 resets a weak ObjectIndex to INDEX_NONE", Solide::WeakNullObjectIndexFor(427) == -1);
    EXPECT("D7-04: so does 5.0",                                 Solide::WeakNullObjectIndexFor(500) == -1);
    EXPECT("D7-04: 5.1+ resets it to 0 (ZEROINIT_FIX)",          Solide::WeakNullObjectIndexFor(501) == 0);
    EXPECT("D7-04: 5.8 too",                                     Solide::WeakNullObjectIndexFor(508) == 0);
    EXPECT("D7-04: an unknown version takes the modern 0",       Solide::WeakNullObjectIndexFor(0) == 0);
}

// [VND583-14] FSoftObjectPath's shape: the measurement wins; the version rule only when nothing was measured.
static void Test_SoftPathShape() {
    EXPECT("VND583-14: measured AssetPathName on a title labelled 5.5 -> NOT top-level",
           !DynOff::SoftPathIsTopLevelFor(0, 505));
    EXPECT("VND583-14: measured AssetPath on a title labelled 5.0 -> top-level", DynOff::SoftPathIsTopLevelFor(1, 500));
    EXPECT("VND583-14: unmeasured 5.1 -> the rule, top-level", DynOff::SoftPathIsTopLevelFor(-1, 501));
    EXPECT("VND583-14: unmeasured 5.0 -> the rule, FName", !DynOff::SoftPathIsTopLevelFor(-1, 500));
    EXPECT("VND583-14: unmeasured 4.27 -> FName", !DynOff::SoftPathIsTopLevelFor(-1, 427));
}

// [VND583-13] A 16-byte Set/Map property on 5.7+ is a compact set; ReadTSparseArray refuses once latched.
static void Test_CompactSetGuard() {
    EXPECT("VND583-13: 0x10 on 5.7 is compact", DynOff::IsCompactSetLayout(0x10, 507));
    EXPECT("VND583-13: 0x10 on 5.8 is compact", DynOff::IsCompactSetLayout(0x10, 508));
    EXPECT("VND583-13: 0x10 on an unknown version is compact (no older engine has one)", DynOff::IsCompactSetLayout(0x10, 0));
    EXPECT("VND583-13: 0x10 on 5.6 is not (the option does not exist there)", !DynOff::IsCompactSetLayout(0x10, 506));
    EXPECT("VND583-13: the sparse 0x50 is never compact", !DynOff::IsCompactSetLayout(0x50, 508));
    // The refusal: a header ReadTSparseArray accepts, until the latch is set.
    struct { uintptr_t data; int32_t num, max; uint8_t rest[0x40]; } hdr{};
    static int dummy[4];
    hdr.data = reinterpret_cast<uintptr_t>(dummy); hdr.num = 2; hdr.max = 4;
    Macht::TSparseArrayView sa;
    EXPECT("VND583-13 control: a sparse header reads", Macht::ReadTSparseArray(reinterpret_cast<uintptr_t>(&hdr), sa));
    DynOff::bCompactSets = true;
    EXPECT("VND583-13: latched, ReadTSparseArray refuses", !Macht::ReadTSparseArray(reinterpret_cast<uintptr_t>(&hdr), sa));
    DynOff::bCompactSets = false;
}

// [VND583-12] The lazy version refine: FNameData enums mean 5.7+, not 5.6+.
static void Test_RefineVersionFromLazyMarkers() {
    EXPECT("VND583-12: FNameData enums raise 5.4 to 5.7", DynOff::RefineVersionFromLazyMarkers(504, false, true) == 507);
    EXPECT("VND583-12: ...and a 5.6 label to 5.7",        DynOff::RefineVersionFromLazyMarkers(506, false, true) == 507);
    EXPECT("VND583-12: a Utf8Str property raises 5.3 to 5.5", DynOff::RefineVersionFromLazyMarkers(503, true, false) == 505);
    EXPECT("VND583-12: both markers: the higher wins",     DynOff::RefineVersionFromLazyMarkers(503, true, true) == 507);
    EXPECT("VND583-12: never lowers a 5.8",                DynOff::RefineVersionFromLazyMarkers(508, true, true) == 508);
    EXPECT("VND583-12: never touches a UE4 label",         DynOff::RefineVersionFromLazyMarkers(427, true, true) == 427);
    EXPECT("VND583-12: no marker, no change",              DynOff::RefineVersionFromLazyMarkers(504, false, false) == 504);
}

// [VND583-09] FFieldVariant shrank in 5.3.0, so 5.2 starts from the LARGE layout; and an unmeasured
// FField::Next of 0x18 is not evidence of the tagged encoding.
static void Test_FFieldVariantDefaults() {
    EXPECT("VND583-09: 5.2 keeps the 16-byte FFieldVariant defaults", !DynOff::UsesSmallFFieldVariantDefault(502));
    EXPECT("VND583-09: 5.1 keeps them too",                          !DynOff::UsesSmallFFieldVariantDefault(501));
    EXPECT("VND583-09: 4.27 keeps them",                             !DynOff::UsesSmallFFieldVariantDefault(427));
    EXPECT("VND583-09: 5.3 starts from the 8-byte layout",            DynOff::UsesSmallFFieldVariantDefault(503));
    EXPECT("VND583-09: 5.8 too",                                      DynOff::UsesSmallFFieldVariantDefault(508));
    EXPECT("VND583-09: an unknown version starts small",              DynOff::UsesSmallFFieldVariantDefault(0));
    EXPECT("VND583-09: a MEASURED Next 0x18 infers the tag",   DynOff::InferTaggedFFieldVariant(true, 0x18, false, true));
    EXPECT("VND583-09: an UNMEASURED Next 0x18 is only the default -- no inference",
           !DynOff::InferTaggedFFieldVariant(true, 0x18, false, false));
    EXPECT("VND583-09: a measured 0x20 infers nothing",        !DynOff::InferTaggedFFieldVariant(true, 0x20, false, true));
    EXPECT("VND583-09: UProperty mode infers nothing",         !DynOff::InferTaggedFFieldVariant(false, 0x18, false, true));
}

// [VND583-08] An unresolved weak pointer is stale only if it was SET: UE's null test is serial == 0.
static void Test_UnresolvedWeakLabel() {
    EXPECT("VND583-08: {0, 0} is null",                     std::string(Ubel::UnresolvedWeakLabel(0, 0)) == "null");
    EXPECT("VND583-08: {N, 0} is null, not stale (serial 0 = explicitly null)",
           std::string(Ubel::UnresolvedWeakLabel(5, 0)) == "null");
    EXPECT("VND583-08: {N, S} that no longer resolves is stale", std::string(Ubel::UnresolvedWeakLabel(5, 77)) == "null (stale)");
    EXPECT("VND583-08: {0, S} is a real slot, so it can be stale", std::string(Ubel::UnresolvedWeakLabel(0, 77)) == "null (stale)");
    EXPECT("VND583-08: a negative index is null",           std::string(Ubel::UnresolvedWeakLabel(-1, 77)) == "null");
}

// [R7-X4] Which CharacterMovementComponent marker means which engine on stock builds: the
// reflected GravityDirection PROPERTY is already in 5.3 (Release-5.3-CL-29314046), the SetGravityDirection UFUNCTION
// only from 5.4. So the property alone must not raise a stock 5.3 title to 504.
static void Test_CmcMarkerVersion() {
    std::printf("\n--- R7-X4: CMC version markers ---\n");
    using DynOff::CmcMarkerVersion;
    EXPECT("R7-X4 ⭐ stock 5.3 (property, no function) stays 503", CmcMarkerVersion(503, true, true, false) == 503);
    EXPECT("R7-X4 ⭐ 5.4 (property + function) is raised to 504", CmcMarkerVersion(503, true, true, true) == 504);
    EXPECT("R7-X4: the function alone is 5.4 too", CmcMarkerVersion(501, true, false, true) == 504);
    EXPECT("R7-X4: a stripped build floored below 5.3 with the property is raised to 503 only",
           CmcMarkerVersion(501, true, true, false) == 503);
    EXPECT("R7-X4: no marker changes nothing", CmcMarkerVersion(502, true, false, false) == 502);
    EXPECT("R7-X4: never lowers a 5.4+ detection", CmcMarkerVersion(506, true, true, false) == 506);
    EXPECT("R7-X4: never raises UE4 (UProperty mode)", CmcMarkerVersion(427, false, true, true) == 427);
    EXPECT("R7-X4: never raises below the 5.x range", CmcMarkerVersion(427, true, true, true) == 427);
}

// [VER-MARKERS-PAST-504] The 5.5 rung's evidence: which slot behind the MEASURED UEnum::Names repeats the name of the
// enum's package. The fakes copy the fixture PDBs' layouts -- DumperTest (5.4) and DumperTest56 (5.6) Shipping, and
// DumperTest51 (5.1) -- and the same layouts on a case-preserving build, whose UObject is 8 longer and FName 12 bytes.
static void Test_EnumPackageProbe() {
    std::printf("\n--- VER-MARKERS-PAST-504: the 5.5 rung's UEnum::EnumPackage probe ---\n");
    using DynOff::EnumPackageTally;
    using DynOff::EnumPackageProves55;
    EXPECT("EnumPkg ⭐: every sampled enum at Names+0x14 proves 5.5", EnumPackageProves55(EnumPackageTally{32, 32, 0}));
    EXPECT("EnumPkg: three quarters is a clear majority", EnumPackageProves55(EnumPackageTally{32, 24, 0}));
    EXPECT("EnumPkg: ...one fewer is not", !EnumPackageProves55(EnumPackageTally{32, 23, 0}));
    EXPECT("EnumPkg: five agreeing samples are enough", EnumPackageProves55(EnumPackageTally{5, 5, 0}));
    EXPECT("EnumPkg: ...four are not", !EnumPackageProves55(EnumPackageTally{4, 4, 0}));
    EXPECT("EnumPkg: the 5.4 layout proves nothing", !EnumPackageProves55(EnumPackageTally{32, 0, 32}));
    EXPECT("EnumPkg: nothing sampled proves nothing", !EnumPackageProves55(EnumPackageTally{}));

    // Fake objects in host memory, read through a plain copy -- or refused at one address.
    struct Obj {
        alignas(8) uint8_t b[0x80] = {};
        uintptr_t at(int off = 0) { return reinterpret_cast<uintptr_t>(b) + static_cast<uintptr_t>(off); }
        void i32(int off, int32_t v) { std::memcpy(b + off, &v, sizeof v); }
        void ptr(int off, uintptr_t v) { std::memcpy(b + off, &v, sizeof v); }
    };
    uintptr_t refuse = 0;
    auto read = [&](uintptr_t a, void* out, size_t n) {
        if (refuse && a <= refuse && refuse < a + n) return false;
        std::memcpy(out, reinterpret_cast<const void*>(a), n);
        return true;
    };
    constexpr int kName = Grimoire::OFF_UOBJECT_NAME;
    constexpr int32_t kPkgName = 0x1B2C4;   // the package's FName ComparisonIndex
    // An enum with three names, its package as its Outer, and its member block after Names as the PDB lays it out.
    enum class Shape { UE51, UE54, UE56 };
    auto makeEnum = [&](Obj& pkg, Obj& en, int outerOff, int namesOff, Shape s) {
        pkg.i32(kName, kPkgName);
        en.ptr(outerOff, pkg.at());
        en.ptr(namesOff, pkg.at());                 // Names.Data (any readable pointer)
        en.i32(namesOff + 0x08, 3);                 // Names.Num
        en.i32(namesOff + 0x0C, 4);                 // Names.Max
        switch (s) {
        case Shape::UE51: en.i32(namesOff + 0x10, 2); en.i32(namesOff + 0x14, 1); en.i32(namesOff + 0x20, kPkgName); break;
        case Shape::UE54: en.i32(namesOff + 0x10, 2); en.b[namesOff + 0x14] = 1; en.i32(namesOff + 0x20, kPkgName); break;
        case Shape::UE56: en.b[namesOff + 0x10] = 2; en.b[namesOff + 0x11] = 1; en.i32(namesOff + 0x14, kPkgName); break;
        }
    };
    auto sample = [&](Obj& en, int namesOff, int outerOff, EnumPackageTally& t) {
        return DynOff::SampleEnumPackage(t, en.at(), namesOff, outerOff, kName, read);
    };
    {
        Obj pkg, e51, e54, e56;
        makeEnum(pkg, e51, 0x20, 0x40, Shape::UE51);
        makeEnum(pkg, e54, 0x20, 0x40, Shape::UE54);
        makeEnum(pkg, e56, 0x20, 0x40, Shape::UE56);
        EnumPackageTally t51, t54, t56;
        EXPECT("EnumPkg ⭐: a 5.4 enum (DumperTest PDB) keeps its package at Names+0x20",
               sample(e54, 0x40, 0x20, t54) && t54.sampled == 1 && t54.at51 == 1 && t54.at55 == 0);
        EXPECT("EnumPkg: ...as a 5.1 one does (DumperTest51 PDB: EnumFlags still int32)",
               sample(e51, 0x40, 0x20, t51) && t51.sampled == 1 && t51.at51 == 1 && t51.at55 == 0);
        EXPECT("EnumPkg ⭐: a 5.6 enum (DumperTest56 PDB) keeps it at Names+0x14",
               sample(e56, 0x40, 0x20, t56) && t56.sampled == 1 && t56.at55 == 1 && t56.at51 == 0);
    }
    {   // Case-preserving: Outer at 0x28, Names at 0x48; both slots keep their place relative to Names.
        Obj pkg, e54, e56;
        makeEnum(pkg, e54, 0x28, 0x48, Shape::UE54);
        makeEnum(pkg, e56, 0x28, 0x48, Shape::UE56);
        EnumPackageTally t54, t56;
        EXPECT("EnumPkg: a case-preserving 5.4 enum, Names at 0x48",
               sample(e54, 0x48, 0x28, t54) && t54.at51 == 1 && t54.at55 == 0);
        EXPECT("EnumPkg: a case-preserving 5.6 enum, Names at 0x48",
               sample(e56, 0x48, 0x28, t56) && t56.at55 == 1 && t56.at51 == 0);
    }
    {   // The comparison is with the OUTERMOST object -- GetPackage() -- not the direct Outer.
        Obj pkg, mid, e56;
        makeEnum(pkg, e56, 0x20, 0x40, Shape::UE56);
        mid.i32(kName, 0x777);
        mid.ptr(0x20, pkg.at());
        e56.ptr(0x20, mid.at());
        EnumPackageTally t;
        EXPECT("EnumPkg: an enum inside another object is compared with its package",
               sample(e56, 0x40, 0x20, t) && t.at55 == 1);
    }
    {   // What is not a sample.
        Obj pkg, e56;
        makeEnum(pkg, e56, 0x20, 0x40, Shape::UE56);
        EnumPackageTally t;
        Obj orphan = e56;
        orphan.ptr(0x20, 0);
        orphan.i32(kName, kPkgName);   // its own name repeats its +0x14 slot, so only the self-as-package guard refuses it
        EXPECT("EnumPkg: an enum with no Outer is not a sample", !sample(orphan, 0x40, 0x20, t) && t.sampled == 0);
        Obj empty = e56;
        empty.i32(0x40 + 0x08, 0);
        EXPECT("EnumPkg ⭐: an enum with no names is not a sample -- Default__Enum never ran SetEnums, so no EnumPackage",
               !sample(empty, 0x40, 0x20, t) && t.sampled == 0);
        Obj nameless;
        Obj e2 = e56;
        e2.ptr(0x20, nameless.at());
        EXPECT("EnumPkg: a package whose name reads None is not a sample", !sample(e2, 0x40, 0x20, t) && t.sampled == 0);
        Obj a, b;
        a.ptr(0x20, b.at());
        b.ptr(0x20, a.at());
        Obj loop = e56;
        loop.ptr(0x20, a.at());
        EXPECT("EnumPkg: an Outer chain that never ends is not a sample", !sample(loop, 0x40, 0x20, t) && t.sampled == 0);
        refuse = e56.at(0x40 + 0x14);
        EXPECT("EnumPkg: a slot that cannot be read is not a sample", !sample(e56, 0x40, 0x20, t) && t.sampled == 0);
        refuse = 0;
        EXPECT("EnumPkg: control -- the same enum read in full is", sample(e56, 0x40, 0x20, t) && t.sampled == 1);
    }
    {   // When the probe reads at all: only behind a Names offset a detection MEASURED, and only the legacy TArray.
        using DynOff::EnumProbeSkip;
        using DynOff::EnumPackageProbeSkip;
        EXPECT("EnumPkg ⭐: the probe reads behind a Names offset a detection found",
               EnumPackageProbeSkip(true, false, false) == EnumProbeSkip::None);
        EXPECT("EnumPkg: ...not before any detection ran",
               EnumPackageProbeSkip(false, false, false) == EnumProbeSkip::NamesNotLocated);
        EXPECT("EnumPkg ⭐: ...nor after a latched FAILED, which leaves only the default offset",
               EnumPackageProbeSkip(true, true, false) == EnumProbeSkip::NamesNotLocated
               && EnumPackageProbeSkip(true, true, true) == EnumProbeSkip::NamesNotLocated);
        EXPECT("EnumPkg ⭐: ...nor behind the UE5.7+ FNameData, which has no EnumPackage slot",
               EnumPackageProbeSkip(true, false, true) == EnumProbeSkip::NamesAreFNameData);
    }
    {   // The probe the 5.5 rung asks: which objects it samples, how many, and where it reads the package's name.
        std::vector<std::pair<std::string, int>> asked;
        Obj pkg, cdo, e[6];
        for (auto& x : e) makeEnum(pkg, x, 0x20, 0x40, Shape::UE56);
        std::vector<uintptr_t> found{ cdo.at() };   // Default__Enum first, as the object array has it: no names
        for (auto& x : e) found.push_back(x.at());
        auto findExact = [&](const char* cls, int limit) { asked.emplace_back(cls, limit); return found; };
        const EnumPackageTally t = DynOff::ProbeEnumPackages(findExact, 0x40, 0x20, read);
        EXPECT("EnumPkg ⭐: the probe asks once for exact Enum instances, kLadderEnumSample of them",
               asked == (std::vector<std::pair<std::string, int>>{ { "Enum", DynOff::kLadderEnumSample } }));
        EXPECT("EnumPkg ⭐: ...samples every enum it is handed that has names, against its package's NamePrivate",
               t.sampled == 6 && t.at55 == 6 && t.at51 == 0 && EnumPackageProves55(t));
    }
}

// [VND10-A1] UStruct::PropertiesSize, found on Guid: ChildProperties + 8 answers whenever it fits, and a licensee
// insert behind it is found only when it does not.
static void Test_PropertiesSizeProbe() {
    std::printf("\n--- VND10-A1: DynOff::PickPropertiesSizeOffset ---\n");
    struct Obj {
        alignas(8) uint8_t b[0x180] = {};
        uintptr_t at(int off = 0) { return reinterpret_cast<uintptr_t>(b) + static_cast<uintptr_t>(off); }
        void i32(int off, int32_t v)   { std::memcpy(b + off, &v, sizeof v); }
        void u16(int off, uint16_t v)  { std::memcpy(b + off, &v, sizeof v); }
        void ptr(int off, uintptr_t v) { std::memcpy(b + off, &v, sizeof v); }
    };
    uintptr_t refuse = 0;
    auto read = [&](uintptr_t a, void* out, size_t n) {
        if (refuse && a <= refuse && refuse < a + n) return false;
        std::memcpy(out, reinterpret_cast<const void*>(a), n);
        return true;
    };
    const uintptr_t head = 0x0000020012345670ull;   // the ChildProperties head; never dereferenced here
    // A Guid tail at `ps`: size 16, alignment 4 (int16 + StructStateFlags 1 on 5.6+, int32 before), PropertyLink 0x18 on.
    auto tail = [&](Obj& o, int ps, bool int16Align) {
        o.i32(ps, 16);
        if (int16Align) { o.u16(ps + 4, 4); o.u16(ps + 6, 1); } else o.i32(ps + 4, 4);
        o.ptr(ps + 0x18, head);
    };
    auto pick = [&](Obj& o, int cp) { return DynOff::PickPropertiesSizeOffset(o.at(), head, cp, read); };

    {
        Obj o; o.ptr(0x50, head); tail(o, 0x58, true);
        EXPECT("PropsSize: stock 5.6+ answers ChildProperties + 8", pick(o, 0x50) == 0x58);
    }
    {
        Obj o; o.ptr(0x50, head); tail(o, 0x58, false);
        EXPECT("PropsSize: stock 5.5 (an int32 MinAlignment) answers +8 too", pick(o, 0x50) == 0x58);
    }
    {
        Obj o; o.ptr(0x58, head); tail(o, 0x60, false);
        EXPECT("PropsSize: case-preserving 4.27 (ChildProperties 0x58) answers 0x60", pick(o, 0x58) == 0x60);
    }
    {
        Obj o; o.ptr(0x50, head);
        o.i32(0x88, 16); o.i32(0x8C, 4);           // a size-and-alignment look-alike inside the insert, no PropertyLink
        tail(o, 0xA8, true);
        EXPECT("PropsSize ⭐: Phantom Blade Zero's 0x50 insert -> 0xA8", pick(o, 0x50) == 0xA8);
    }
    {
        Obj o; o.ptr(0x50, head); tail(o, 0x58, true); tail(o, 0xA8, true);
        EXPECT("PropsSize ⭐: a fitting stock offset wins over a PBZ-shaped one behind it", pick(o, 0x50) == 0x58);
    }
    {
        Obj o; o.ptr(0x50, head);
        EXPECT("PropsSize: nothing fits -> ChildProperties + 8, today's answer", pick(o, 0x50) == 0x58);
    }
    {
        Obj o; o.ptr(0x50, head); o.i32(0x88, 16); o.i32(0x8C, 4);
        EXPECT("PropsSize: size and alignment without PropertyLink is not a fit", pick(o, 0x50) == 0x58);
    }
    {
        Obj o; o.ptr(0x50, head); tail(o, 0x58, true);
        o.i32(0x58, 0x2C);                          // not a Guid's size: an ordinary struct's
        tail(o, 0xA8, true);
        EXPECT("PropsSize: a stock slot with the wrong size lets the search run", pick(o, 0x50) == 0xA8);
    }
    {
        Obj o; o.ptr(0x50, head); tail(o, 0xA8, true);
        refuse = o.at(0xAC);                        // MinAlignment unreadable
        EXPECT("PropsSize: an unreadable MinAlignment is not a fit", pick(o, 0x50) == 0x58);
        refuse = 0;
    }
    {
        Obj o; o.ptr(0x50, head); tail(o, 0x58 + DynOff::kPropsSizeLicenseeSpan + 8, true);
        EXPECT("PropsSize: a fit past the span is not searched", pick(o, 0x50) == 0x58);
    }
}

// [VER-MARKERS-PAST-504] The 5.6 rung's evidence: the word behind UStruct::PropertiesSize + 4. Through 5.5 it is the high
// half of an int32 MinAlignment, 0; from 5.6 MinAlignment is int16 and StructStateFlags follows, which UStruct::Link sets
// to PropertyDataAvailable (1). The fakes copy the fixture PDBs' UStruct: DumperTest (5.4) and DumperTest51 (5.1) put
// an int32 MinAlignment at 0x5C, DumperTest56 (5.6) and DumperTest58 (5.8) an int16 at 0x5C and the flags at 0x5E.
static void Test_StructStateProbe() {
    std::printf("\n--- VER-MARKERS-PAST-504: the 5.6 rung's UStruct::StructStateFlags probe ---\n");
    using DynOff::StructStateTally;
    using DynOff::StructStateProves56;
    EXPECT("StructState ⭐: every sampled struct linked proves 5.6", StructStateProves56(StructStateTally{48, 48}));
    EXPECT("StructState: three quarters is a clear majority", StructStateProves56(StructStateTally{48, 36}));
    EXPECT("StructState: ...one fewer is not", !StructStateProves56(StructStateTally{48, 35}));
    EXPECT("StructState: four samples are too few", !StructStateProves56(StructStateTally{4, 4}));
    EXPECT("StructState: the int32 MinAlignment of 5.4 / 5.5 proves nothing", !StructStateProves56(StructStateTally{48, 0}));
    EXPECT("StructState: nothing sampled proves nothing", !StructStateProves56(StructStateTally{}));

    struct Obj {
        alignas(8) uint8_t b[0xB0] = {};
        uintptr_t at(int off = 0) { return reinterpret_cast<uintptr_t>(b) + static_cast<uintptr_t>(off); }
        void i32(int off, int32_t v) { std::memcpy(b + off, &v, sizeof v); }
        void u16(int off, uint16_t v) { std::memcpy(b + off, &v, sizeof v); }
    };
    uintptr_t refuse = 0;
    auto read = [&](uintptr_t a, void* out, size_t n) {
        if (refuse && a <= refuse && refuse < a + n) return false;
        std::memcpy(out, reinterpret_cast<const void*>(a), n);
        return true;
    };
    // A linked struct of `size` bytes and alignment `align`, as the PDB lays it out at `props` (PropertiesSize).
    auto struct54 = [](Obj& o, int props, int32_t size, int32_t align) { o.i32(props, size); o.i32(props + 4, align); };
    auto struct56 = [](Obj& o, int props, int32_t size, int16_t align, uint16_t state) {
        o.i32(props, size);
        o.u16(props + 4, static_cast<uint16_t>(align));
        o.u16(props + 6, state);
    };
    auto sample = [&](Obj& o, int props, StructStateTally& t) { return DynOff::SampleStructState(t, o.at(), props, read); };
    {
        Obj s54, s56;
        struct54(s54, 0x58, 0x2A8, 8);
        struct56(s56, 0x58, 0x2A8, 8, 1);
        StructStateTally t54, t56;
        EXPECT("StructState ⭐: a 5.4 class (DumperTest PDB) is sampled and is not linked-flagged",
               sample(s54, 0x58, t54) && t54.sampled == 1 && t54.linked == 0);
        EXPECT("StructState ⭐: a linked 5.6 class (DumperTest56 PDB) reads PropertyDataAvailable",
               sample(s56, 0x58, t56) && t56.sampled == 1 && t56.linked == 1);
        Obj big54;
        struct54(big54, 0x58, 0x40, 16);
        StructStateTally tb;
        EXPECT("StructState: a 16-aligned 5.4 struct is no different", sample(big54, 0x58, tb) && tb.linked == 0);
    }
    {   // Case-preserving: PropertiesSize at 0x60, and the flags stay at +6.
        Obj s56;
        struct56(s56, 0x60, 0x10, 4, 1);
        StructStateTally t;
        EXPECT("StructState: a case-preserving 5.6 struct, PropertiesSize at 0x60",
               sample(s56, 0x60, t) && t.sampled == 1 && t.linked == 1);
    }
    {   // What is, and is not, a sample.
        StructStateTally t;
        Obj unlinked;
        struct56(unlinked, 0x58, 0x10, 4, 0);
        EXPECT("StructState: a 5.6 struct not linked yet is sampled, unflagged",
               sample(unlinked, 0x58, t) && t.sampled == 1 && t.linked == 0);
        Obj cdo;   // Default__Class: never linked, all zero
        EXPECT("StructState ⭐: a MinAlignment of 0 is not a struct's -- not a sample", !sample(cdo, 0x58, t) && t.sampled == 1);
        Obj odd;
        struct54(odd, 0x58, 0x10, 3);
        EXPECT("StructState: an alignment that is not a power of two is not a sample", !sample(odd, 0x58, t) && t.sampled == 1);
        Obj huge;
        struct54(huge, 0x58, 0x10, 0x400);
        EXPECT("StructState: an alignment past 256 is not a sample", !sample(huge, 0x58, t) && t.sampled == 1);
        Obj s56;
        struct56(s56, 0x58, 0x10, 8, 1);
        refuse = s56.at(0x58 + 6);
        EXPECT("StructState: a word that cannot be read is not a sample", !sample(s56, 0x58, t) && t.sampled == 1);
        refuse = 0;
        EXPECT("StructState: control -- the same struct read in full is", sample(s56, 0x58, t) && t.sampled == 2 && t.linked == 1);
    }
    {   // The probe the 5.6 rung asks: which objects it samples, and how many of each kind.
        std::vector<std::pair<std::string, int>> asked;
        Obj cls[2], ss[2], fn[2], cdo;   // cdo: Default__Class, never linked -- not a sample
        for (Obj* o : { &cls[0], &cls[1], &ss[0], &ss[1], &fn[0], &fn[1] }) struct56(*o, 0x58, 0x10, 8, 1);
        auto findExact = [&](const char* kind, int limit) {
            asked.emplace_back(kind, limit);
            const std::string k = kind;
            if (k == "Class")        return std::vector<uintptr_t>{ cdo.at(), cls[0].at(), cls[1].at() };
            if (k == "ScriptStruct") return std::vector<uintptr_t>{ ss[0].at(), ss[1].at() };
            if (k == "Function")     return std::vector<uintptr_t>{ fn[0].at(), fn[1].at() };
            return std::vector<uintptr_t>{};
        };
        const StructStateTally t = DynOff::ProbeStructStates(findExact, 0x58, read);
        const int n = DynOff::kLadderStructSample;
        EXPECT("StructState ⭐: the probe asks for exact Class, ScriptStruct and Function instances, kLadderStructSample each",
               asked == (std::vector<std::pair<std::string, int>>{ { "Class", n }, { "ScriptStruct", n }, { "Function", n } }));
        EXPECT("StructState ⭐: ...and every kind votes", t.sampled == 6 && t.linked == 6 && StructStateProves56(t));
    }
}

// [UE-OVERRIDE-HINT-AUTO] The init version ladder as one function: init climbs it after the offsets probe, and Auto
// chosen over an override climbs it from the detection it restores, so a stripped UE5 title is not handed back its
// 4.27 fallback. Pinned rung by rung, in order, with each rung's guard.
static void Test_VersionLadder() {
    std::printf("\n--- UE-OVERRIDE-HINT-AUTO: the init version ladder ---\n");
    using DynOff::StructuralVersionFacts;
    using DynOff::VersionRung;
    using DynOff::EnumPackageTally;
    using DynOff::StructStateTally;
    struct Probe {
        bool present = false, prop = false, func = false; int asked = 0;
        EnumPackageTally enums; int enumAsked = 0;     // [VER-MARKERS-PAST-504] the 5.5 rung's evidence
        StructStateTally structs; int structAsked = 0; // [VER-MARKERS-PAST-504] the 5.6 rung's evidence
    };
    auto run = [](unsigned v, const StructuralVersionFacts& f, Probe& p, std::vector<VersionRung>* rungs = nullptr) {
        return DynOff::ApplyVersionLadder(v, f,
            [&](bool& prop, bool& func) { ++p.asked; prop = p.prop; func = p.func; return p.present; },
            [&]() { ++p.enumAsked; return p.enums; },
            [&]() { ++p.structAsked; return p.structs; },
            [&](VersionRung r, unsigned, unsigned) { if (rungs) rungs->push_back(r); });
    };
    // Every sampled enum keeps its package name at Names+0x14 (UE5.5+), or at Names+0x20 (UE5.1-5.4).
    const EnumPackageTally enums55{32, 32, 0};
    const EnumPackageTally enums54{32, 0, 32};
    // Every sampled linked struct reads PropertyDataAvailable at PropertiesSize+6 (UE5.6+), or 0 there (to 5.5).
    const StructStateTally structs56{48, 48};
    const StructStateTally structs55{48, 0};
    auto measured = [](bool fproperty) {
        StructuralVersionFacts f;
        f.measured  = true;
        f.fproperty = fproperty;
        return f;
    };

    {   // Nothing is a fact before the probe has run.
        StructuralVersionFacts f;
        f.fproperty = true; f.taggedFFieldVariant = true; f.reorderedItem57 = true; f.virtualDtor58 = true;
        Probe p; p.present = true; p.func = true; p.enums = enums55; p.structs = structs56;
        const auto r = run(427, f, p);
        EXPECT("Ladder ⭐: nothing measured leaves a 4.27 label alone", r.version == 427 && !r.loweredToUE4);
        EXPECT("Ladder: ...and walks no object array for a CMC", p.asked == 0);
        EXPECT("Ladder: ...nor for an enum or a struct", p.enumAsked == 0 && p.structAsked == 0);
        StructuralVersionFacts u;
        u.fproperty = false;
        EXPECT("Ladder: nothing measured never lowers a UE5 label", run(504, u, p).version == 504);
    }
    {   // UProperty mode is UE4 before 4.25.
        auto f = measured(false);
        Probe p;
        const auto r = run(504, f, p);
        EXPECT("Ladder ⭐: UProperty mode under a UE5 label is UE4 -- 4.24 on a chunked object array",
               r.version == 424 && r.loweredToUE4);
        f.flatObjectArray = true;
        EXPECT("Ladder: ...4.18 on a flat one", run(504, f, p).version == 418);
        const auto keep = run(427, f, p);
        EXPECT("Ladder: UProperty mode leaves a UE4 label alone, and does not call it lowered",
               keep.version == 427 && !keep.loweredToUE4);
        f.taggedFFieldVariant = true; f.reorderedItem57 = true; f.virtualDtor58 = true;
        Probe q; q.present = true; q.func = true; q.enums = enums55; q.structs = structs56;
        EXPECT("Ladder: no UE5 rung fires in UProperty mode", run(427, f, q).version == 427 && q.asked == 0);
        EXPECT("Ladder: ...nor after the UProperty rung lowered the label", run(508, f, q).version == 418 && q.asked == 0);
        EXPECT("Ladder: ...and UProperty mode never pays the enum or the struct walk",
               q.enumAsked == 0 && q.structAsked == 0);
    }
    {   // Tagged FFieldVariant: UE5.3+.
        auto f = measured(true);
        f.taggedFFieldVariant = true;
        Probe p;
        EXPECT("Ladder ⭐: a 4.27 fallback with a tagged FFieldVariant climbs to 5.3 (Elliot)", run(427, f, p).version == 503);
        EXPECT("Ladder: the tagged rung never lowers a 5.4 detection", run(504, f, p).version == 504);
    }
    {   // The CMC rung, inside its window only.
        auto f = measured(true);
        Probe both; both.present = true; both.prop = true; both.func = true;
        EXPECT("Ladder: CMC's SetGravityDirection lifts 5.1 to 5.4", run(501, f, both).version == 504 && both.asked == 1);
        Probe prop; prop.present = true; prop.prop = true;
        EXPECT("Ladder: CMC's property alone floors 5.1 at 5.3", run(501, f, prop).version == 503);
        Probe func; func.present = true; func.func = true;
        auto g = f;
        g.taggedFFieldVariant = true;
        EXPECT("Ladder ⭐: the tagged rung then the CMC rung -- 4.27 -> 5.3 -> 5.4", run(427, g, func).version == 504);
        Probe ue4; ue4.present = true; ue4.func = true;
        EXPECT("Ladder ⭐: a UE4 label never pays the CMC walk", run(427, f, ue4).version == 427 && ue4.asked == 0);
        Probe top; top.present = true; top.func = true;
        EXPECT("Ladder: 5.4 and above never ask", run(504, f, top).version == 504 && top.asked == 0);
        Probe absent; absent.func = true;
        EXPECT("Ladder: no CMC loaded changes nothing", run(502, f, absent).version == 502 && absent.asked == 1);
        Probe bare; bare.present = true;
        std::vector<VersionRung> heard;
        EXPECT("Ladder: a CMC with neither marker changes nothing, and no rung is reported",
               run(502, f, bare, &heard).version == 502 && heard.empty());
    }
    {   // [VER-MARKERS-PAST-504] UEnum::EnumPackage moved ahead of EnumDisplayNameFn: UE5.5+, inside its window only.
        auto f = measured(true);
        Probe p; p.enums = enums55;
        std::vector<VersionRung> heard;
        EXPECT("Ladder ⭐: EnumPackage at Names+0x14 lifts 5.4 to 5.5, and says so",
               run(504, f, p, &heard).version == 505 && p.enumAsked == 1
               && heard == std::vector<VersionRung>{VersionRung::EnumPackage55});
        auto g = f;
        g.taggedFFieldVariant = true;
        Probe stripped; stripped.present = true; stripped.func = true; stripped.enums = enums55;
        EXPECT("Ladder ⭐: a stripped 5.5 title climbs 4.27 -> 5.3 -> 5.4 -> 5.5",
               run(427, g, stripped).version == 505);
        Probe menu; menu.enums = enums55;
        EXPECT("Ladder: ...and with no CMC loaded yet, 4.27 -> 5.3 -> 5.5", run(427, g, menu).version == 505);
        Probe ue4; ue4.enums = enums55;
        EXPECT("Ladder ⭐: a UE4 label never pays the enum walk", run(427, f, ue4).version == 427 && ue4.enumAsked == 0);
        Probe top; top.enums = enums55;
        EXPECT("Ladder: 5.5 and above never ask",
               run(505, f, top).version == 505 && run(506, f, top).version == 506 && top.enumAsked == 0);
        Probe old; old.enums = enums54;
        EXPECT("Ladder ⭐: the 5.4 enum layout leaves a 5.4 label alone (DumperTest)",
               run(504, f, old).version == 504 && old.enumAsked == 1);
        Probe stock51; stock51.enums = enums54;
        EXPECT("Ladder: ...and a 5.1 one (DumperTest51)", run(501, f, stock51).version == 501 && stock51.enumAsked == 1);
        Probe floor; floor.enums = enums55;
        EXPECT("Ladder: the window opens at 5.0 -- a 5.0 label whose tagged probe missed is asked, and climbs to 5.5",
               run(500, f, floor).version == 505 && floor.enumAsked == 1);
        Probe none;
        EXPECT("Ladder: no enum sampled changes nothing", run(503, f, none).version == 503 && none.enumAsked == 1);
        Probe split; split.enums = EnumPackageTally{32, 20, 12};
        EXPECT("Ladder: no clear majority changes nothing", run(504, f, split).version == 504);
    }
    {   // [VER-MARKERS-PAST-504] UStruct::StructStateFlags behind an int16 MinAlignment: UE5.6+, inside its window only.
        auto f = measured(true);
        Probe p; p.structs = structs56;
        std::vector<VersionRung> heard;
        EXPECT("Ladder ⭐: PropertyDataAvailable at PropertiesSize+6 lifts 5.5 to 5.6, and says so",
               run(505, f, p, &heard).version == 506 && p.structAsked == 1
               && heard == std::vector<VersionRung>{VersionRung::StructStateFlags56});
        Probe both; both.enums = enums55; both.structs = structs56;
        std::vector<VersionRung> two;
        EXPECT("Ladder: 5.4 -> 5.5 -> 5.6, the enum rung first",
               run(504, f, both, &two).version == 506
               && two == (std::vector<VersionRung>{VersionRung::EnumPackage55, VersionRung::StructStateFlags56}));
        Probe structsOnly; structsOnly.structs = structs56;
        EXPECT("Ladder: the struct rung alone lifts 5.4 to 5.6 (enum names not located)",
               run(504, f, structsOnly).version == 506);
        auto g = f;
        g.taggedFFieldVariant = true;
        Probe stripped; stripped.present = true; stripped.func = true; stripped.enums = enums55; stripped.structs = structs56;
        std::vector<VersionRung> climb;
        EXPECT("Ladder ⭐: a stripped 5.6 title climbs 4.27 -> 5.3 -> 5.4 -> 5.5 -> 5.6 (FFRS, Elliot)",
               run(427, g, stripped, &climb).version == 506
               && climb == (std::vector<VersionRung>{VersionRung::TaggedFieldVariant, VersionRung::CmcMarkers,
                                                     VersionRung::EnumPackage55, VersionRung::StructStateFlags56}));
        Probe ue4; ue4.structs = structs56;
        EXPECT("Ladder ⭐: a UE4 label never pays the struct walk", run(427, f, ue4).version == 427 && ue4.structAsked == 0);
        Probe top; top.structs = structs56;
        EXPECT("Ladder: 5.6 and above never ask",
               run(506, f, top).version == 506 && run(508, f, top).version == 508 && top.structAsked == 0);
        Probe old; old.structs = structs55;
        EXPECT("Ladder ⭐: the int32 MinAlignment of 5.4 / 5.5 leaves the label alone (DumperTest)",
               run(504, f, old).version == 504 && old.structAsked == 1);
        Probe none;
        EXPECT("Ladder: no struct sampled changes nothing", run(505, f, none).version == 505 && none.structAsked == 1);
        Probe floor; floor.structs = structs56;
        EXPECT("Ladder: the window opens at 5.0 -- a 5.0 label whose tagged probe missed is asked, and climbs to 5.6",
               run(500, f, floor).version == 506 && floor.structAsked == 1);
        Probe split; split.structs = StructStateTally{48, 30};
        EXPECT("Ladder: no clear majority changes nothing", run(505, f, split).version == 505);
    }
    {   // The reordered FUObjectItem: UE5.7+.
        auto f = measured(true);
        f.reorderedItem57 = true;
        Probe p;
        EXPECT("Ladder: the reordered FUObjectItem lifts 5.4 to 5.7", run(504, f, p).version == 507);
        EXPECT("Ladder: ...and a 4.27 fallback, which no UE4 layout shares", run(427, f, p).version == 507);
        EXPECT("Ladder: the 5.7 rung never lowers 5.8", run(508, f, p).version == 508);
    }
    {   // The virtual ~FFieldClass: UE5.8, and never from a UE4 label.
        auto f = measured(true);
        f.virtualDtor58 = true;
        Probe p;
        EXPECT("Ladder: the virtual ~FFieldClass lifts 5.7 to 5.8", run(507, f, p).version == 508);
        EXPECT("Ladder ⭐: ...but never a UE4 label (a false 0x08 would cross every >= 500 gate)",
               run(427, f, p).version == 427);
        f.reorderedItem57 = true;
        EXPECT("Ladder: the 5.7 rung then the 5.8 rung -- 4.27 -> 5.7 -> 5.8", run(427, f, p).version == 508);
    }
    {   // [VER-MARKERS-PAST-504] A raise rung lifts a user override as it lifts a detection, and the result says which:
        // the rung lines read "version=N" either way, and triage must tell an overruled override from a raised label.
        auto f = measured(true);
        f.userOverride = true;
        Probe p; p.structs = structs56;
        const auto raised = run(504, f, p);
        EXPECT("Ladder ⭐: a 5.4 override on a 5.6 layout is raised to 5.6, and the result says the override was",
               raised.version == 506 && raised.overrideRaised);
        Probe none;
        const auto kept = run(504, f, none);
        EXPECT("Ladder: an override no rung moves is not called raised", kept.version == 504 && !kept.overrideRaised);
        auto d = measured(true);
        Probe q; q.structs = structs56;
        const auto detected = run(504, d, q);
        EXPECT("Ladder ⭐: a raised detection is not called an overruled override",
               detected.version == 506 && !detected.overrideRaised);
        auto u = measured(false);
        u.userOverride = true;
        Probe w;
        const auto lowered = run(508, u, w);
        EXPECT("Ladder: an override the UProperty rung lowers is not called raised -- that rung's own line says so",
               lowered.loweredToUE4 && !lowered.overrideRaised);
        StructuralVersionFacts unmeasured;
        unmeasured.fproperty = true; unmeasured.userOverride = true; unmeasured.virtualDtor58 = true;
        Probe r; r.structs = structs56;
        EXPECT("Ladder: nothing measured raises no override", !run(504, unmeasured, r).overrideRaised);
    }
    {   // The whole ladder.
        auto f = measured(true);
        f.taggedFFieldVariant = true; f.reorderedItem57 = true; f.virtualDtor58 = true;
        Probe p; p.present = true; p.func = true; p.enums = enums55; p.structs = structs56;
        std::vector<VersionRung> rungs;
        const auto r = run(427, f, p, &rungs);
        EXPECT("Ladder: every rung from 4.27 lands on 5.8", r.version == 508 && !r.loweredToUE4);
        EXPECT("Ladder: ...and reports each rung that moved it, in order",
               (rungs == std::vector<VersionRung>{VersionRung::TaggedFieldVariant, VersionRung::CmcMarkers,
                                                  VersionRung::EnumPackage55, VersionRung::StructStateFlags56,
                                                  VersionRung::ReorderedItem, VersionRung::VirtualFieldClassDtor}));
        std::vector<VersionRung> again;
        Probe q; q.present = true; q.func = true; q.enums = enums55; q.structs = structs56;
        EXPECT("Ladder ⭐: climbing again from where it landed changes nothing (a cached value that already climbed)",
               run(r.version, f, q, &again).version == 508 && again.empty() && q.enumAsked == 0 && q.structAsked == 0);
    }
}

// [UE-OVERRIDE-HINT-AUTO] The cached detection, as a launch reuses it -- and so as Auto hands it back -- and the
// too-old refusal's verdict, which decides whether a launch would refuse what Auto restores.
static void Test_CachedDetectionRules() {
    std::printf("\n--- UE-OVERRIDE-HINT-AUTO: the cached detection's rules ---\n");
    Flamme::ScanHints h;
    h.hasVersionHint = true; h.ueVersion = 504; h.versionDetected = true; h.versionDetectRev = 9;
    EXPECT("Cache: a detection the current logic stamped is reused", Flamme::CachedDetectionTrusted(h, 9));
    EXPECT("Cache ⭐: one an older logic stamped is detected again", !Flamme::CachedDetectionTrusted(h, 10));
    EXPECT("Cache: no record is nothing to reuse", !Flamme::CachedDetectionTrusted(Flamme::ScanHints{}, 0));
    Flamme::ScanHints zero = h;
    zero.ueVersion = 0;
    EXPECT("Cache: a zero version is nothing to reuse", !Flamme::CachedDetectionTrusted(zero, 9));
    Flamme::ScanHints unset = h;
    unset.hasVersionHint = false;
    EXPECT("Cache: an unpopulated version hint is nothing to reuse", !Flamme::CachedDetectionTrusted(unset, 9));

    EXPECT("Cache: a confident record with no publisher stays confident", !Flamme::CachedLowConfidence(h, false));
    Flamme::ScanHints low = h;
    low.lowConfidence = true;
    EXPECT("Cache: the record's own low confidence is kept", Flamme::CachedLowConfidence(low, false));
    EXPECT("Cache: a matched publisher flags a supported version", Flamme::CachedLowConfidence(h, true));
    Flamme::ScanHints atFloor = h;
    atFloor.ueVersion = Grimoire::MIN_SUPPORTED_UE_VERSION;
    EXPECT("Cache: ...the support floor included", Flamme::CachedLowConfidence(atFloor, true));
    Flamme::ScanHints below = h;
    below.ueVersion = Grimoire::MIN_SUPPORTED_UE_VERSION - 1;
    EXPECT("Cache ⭐: ...but not a version below it, which is a refusal and not a guess",
           !Flamme::CachedLowConfidence(below, true));

    using Grimoire::RefusedAsTooOld;
    EXPECT("TooOld: a confident 4.10 is refused", RefusedAsTooOld(410, true, false, false));
    EXPECT("TooOld: the pre-UE4 sentinel is refused", RefusedAsTooOld(Grimoire::PRE_UE4_SENTINEL_VERSION, true, false, false));
    EXPECT("TooOld: the support floor is not", !RefusedAsTooOld(Grimoire::MIN_SUPPORTED_UE_VERSION, true, false, false));
    EXPECT("TooOld: a guess is never refused", !RefusedAsTooOld(410, false, false, false));
    EXPECT("TooOld: a low-confidence reading is never refused", !RefusedAsTooOld(410, true, true, false));
    EXPECT("TooOld: a user's override is never refused", !RefusedAsTooOld(410, true, false, true));
}

// [UE-OVERRIDE-HINT-AUTO] Auto chosen over an override must do more than clear the flag, or the session keeps the
// overridden version and the UI shows it unbadged, as if detected. It hands back the detection the next launch would
// start from, or says the override's version holds until that launch.
static void Test_PlanAutoRestore() {
    std::printf("\n--- UE-OVERRIDE-HINT-AUTO: Auto chosen over an override ---\n");
    using Flamme::AutoRestore;
    using Flamme::PlanAutoRestore;
    const uint32_t rev = 9;
    // The Adventures of Elliot's shape: a stripped UE5 title, cached as the 4.27 publisher fallback, low confidence.
    Flamme::ScanHints elliot;
    elliot.hasVersionHint = true; elliot.ueVersion = 427; elliot.versionDetected = false;
    elliot.lowConfidence = true; elliot.versionDetectRev = rev;
    const auto e = PlanAutoRestore(true, elliot, rev, false);
    EXPECT("Auto ⭐: an override over a detection on record hands it back", e.outcome == AutoRestore::Restored);
    EXPECT("Auto: ...the record's version, which init's ladder then climbs", e.version == 427);
    EXPECT("Auto: ...its detected flag verbatim", !e.detected);
    EXPECT("Auto: ...and its low confidence", e.lowConfidence);
    // DumperTest58's shape: a confident 5.8 detection.
    Flamme::ScanHints dt58 = elliot;
    dt58.ueVersion = 508; dt58.versionDetected = true; dt58.lowConfidence = false;
    const auto d = PlanAutoRestore(true, dt58, rev, false);
    EXPECT("Auto: a confident 5.8 detection comes back confident",
           d.outcome == AutoRestore::Restored && d.version == 508 && d.detected && !d.lowConfidence);
    EXPECT("Auto: a matched publisher flags it, as a launch reusing it would",
           PlanAutoRestore(true, dt58, rev, true).lowConfidence);

    EXPECT("Auto: no override in force has nothing to undo",
           PlanAutoRestore(false, dt58, rev, false).outcome == AutoRestore::NotOverridden);
    EXPECT("Auto ⭐: no detection on record waits for the next launch",
           PlanAutoRestore(true, Flamme::ScanHints{}, rev, false).outcome == AutoRestore::NoDetection);
    Flamme::ScanHints zero = dt58;
    zero.ueVersion = 0;
    EXPECT("Auto: a zero version on record is no detection", PlanAutoRestore(true, zero, rev, false).outcome == AutoRestore::NoDetection);
    EXPECT("Auto ⭐: a detection an older logic stamped waits for the launch that detects again",
           PlanAutoRestore(true, dt58, rev + 1, false).outcome == AutoRestore::StaleDetection);
    Flamme::ScanHints isDefense = dt58;   // IS Defense: a confident 4.10 the launch refuses
    isDefense.ueVersion = 410;
    EXPECT("Auto ⭐: a detection the next launch refuses as too old is not handed back",
           PlanAutoRestore(true, isDefense, rev, false).outcome == AutoRestore::TooOld);
    Flamme::ScanHints ue3 = dt58;
    ue3.ueVersion = Grimoire::PRE_UE4_SENTINEL_VERSION;
    EXPECT("Auto: ...nor the pre-UE4 sentinel", PlanAutoRestore(true, ue3, rev, false).outcome == AutoRestore::TooOld);
    Flamme::ScanHints guess410 = isDefense;
    guess410.lowConfidence = true;
    EXPECT("Auto: a low-confidence 4.10 is a guess a launch scans with, so it comes back",
           PlanAutoRestore(true, guess410, rev, false).outcome == AutoRestore::Restored);
    Flamme::ScanHints floor = dt58;
    floor.ueVersion = Grimoire::MIN_SUPPORTED_UE_VERSION;
    EXPECT("Auto: the support floor itself comes back", PlanAutoRestore(true, floor, rev, false).outcome == AutoRestore::Restored);

    using Flamme::AutoPendsUntilNextLaunch;
    EXPECT("Pending ⭐: no detection, persisted -- the override's version holds until the next launch",
           AutoPendsUntilNextLaunch(AutoRestore::NoDetection, true));
    EXPECT("Pending: a stale detection, persisted", AutoPendsUntilNextLaunch(AutoRestore::StaleDetection, true));
    EXPECT("Pending: a too-old detection, persisted", AutoPendsUntilNextLaunch(AutoRestore::TooOld, true));
    EXPECT("Pending: a restored detection is not pending", !AutoPendsUntilNextLaunch(AutoRestore::Restored, true));
    EXPECT("Pending: no override in force is not pending", !AutoPendsUntilNextLaunch(AutoRestore::NotOverridden, true));
    EXPECT("Pending ⭐: unpersisted, the override is still on disk, so nothing is pending",
           !AutoPendsUntilNextLaunch(AutoRestore::NoDetection, false)
           && !AutoPendsUntilNextLaunch(AutoRestore::StaleDetection, false)
           && !AutoPendsUntilNextLaunch(AutoRestore::TooOld, false));

    using Flamme::AutoRestoreName;
    EXPECT("Wire: the five names the UI reads",
           std::string(AutoRestoreName(AutoRestore::Restored)) == "restored"
           && std::string(AutoRestoreName(AutoRestore::NotOverridden)) == "not_overridden"
           && std::string(AutoRestoreName(AutoRestore::NoDetection)) == "no_detection"
           && std::string(AutoRestoreName(AutoRestore::StaleDetection)) == "stale_detection"
           && std::string(AutoRestoreName(AutoRestore::TooOld)) == "too_old");
}

// [VND583-06] Would UE's FWeakObjectPtr::Get() refuse a resolved target?
static void Test_WeakTargetGarbage() {
    EXPECT("VND583-06: UE5 RF_MirroredGarbage in ObjectFlags -> garbage",
           DynOff::IsWeakTargetGarbage(504, 0x40000000u, false, 0));
    EXPECT("VND583-06: UE5.8, the flag among others -> garbage",
           DynOff::IsWeakTargetGarbage(508, 0x40000001u, true, 0));
    EXPECT("VND583-06: UE5 clean flags -> live", !DynOff::IsWeakTargetGarbage(504, 0x00000001u, true, 0));
    EXPECT("VND583-06: UE5 item Garbage (1<<21) -> garbage", DynOff::IsWeakTargetGarbage(504, 0, true, 1u << 21));
    EXPECT("VND583-06: UE5 item Unreachable (1<<28) -> garbage", DynOff::IsWeakTargetGarbage(504, 0, true, 1u << 28));
    EXPECT("VND583-06: UE5 item bit 29 is NOT PendingKill there -> live",
           !DynOff::IsWeakTargetGarbage(504, 0, true, 1u << 29));
    EXPECT("VND583-06: UE5 item flags unread (5.7+ layout) -> the object flag alone",
           !DynOff::IsWeakTargetGarbage(504, 0, false, 1u << 21));
    EXPECT("VND583-06: UE4 item PendingKill (1<<29) -> garbage", DynOff::IsWeakTargetGarbage(427, 0, true, 1u << 29));
    EXPECT("VND583-06: UE4 item Unreachable (1<<28) -> garbage", DynOff::IsWeakTargetGarbage(418, 0, true, 1u << 28));
    EXPECT("VND583-06: UE4 item bit 21 means nothing here -> live", !DynOff::IsWeakTargetGarbage(427, 0, true, 1u << 21));
    EXPECT("VND583-06: UE4 never sets RF 0x40000000 -> ignored", !DynOff::IsWeakTargetGarbage(427, 0x40000000u, true, 0));
    EXPECT("VND583-06: unknown version: the object flag only",
           DynOff::IsWeakTargetGarbage(0, 0x40000000u, true, 0) && !DynOff::IsWeakTargetGarbage(0, 0, true, 1u << 29));
    // [R7-B-01] UE 5.0-5.3 ship gc.PendingKillEnabled=True, so MarkAsGarbage sets RF_PendingKill (0x20000000) and
    // item PendingKill (1<<29) -- not the Garbage bits -- and Get() refuses the target.
    EXPECT("R7-B-01: 5.1 default PendingKill (RF 0x20000000 + item 1<<29) -> garbage",
           DynOff::IsWeakTargetGarbage(501, 0x20000000u, true, 1u << 29));
    EXPECT("R7-B-01: 5.3 default PendingKill -> garbage", DynOff::IsWeakTargetGarbage(503, 0x20000001u, true, 1u << 29));
    EXPECT("R7-B-01: 5.2 RF_PendingKill with the item flags unread -> garbage",
           DynOff::IsWeakTargetGarbage(502, 0x20000000u, false, 0));
    EXPECT("R7-B-01 control: 5.4 0x20000000 is RF_HasPlaceholderType, bit 29 unused -> live",
           !DynOff::IsWeakTargetGarbage(504, 0x20000000u, true, 1u << 29));
    EXPECT("R7-B-01 control: 5.8 0x20000000 is RF_MigratingAsset, bit 29 RefCounted -> live",
           !DynOff::IsWeakTargetGarbage(508, 0x20000000u, true, 1u << 29));
    EXPECT("R7-B-01 control: 5.1 item bit 29 without RF_PendingKill -> live (both must agree)",
           !DynOff::IsWeakTargetGarbage(501, 0, true, 1u << 29));
    EXPECT("R7-B-01 control: 5.1 RF_PendingKill while the readable item says no -> live",
           !DynOff::IsWeakTargetGarbage(501, 0x20000000u, true, 0));
    EXPECT("R7-B-01 control: unknown version ignores 0x20000000", !DynOff::IsWeakTargetGarbage(0, 0x20000000u, true, 1u << 29));

    // [INVOKE-PICK-GARBAGE] The PICK predicate: the same destroyed bits, never Unreachable, which a collection on UE4 and
    // 5.0-5.3 sets on every non-root object before clearing it from the reachable ones.
    EXPECT("INVOKE-PICK-GARBAGE: UE 5.3 item Unreachable alone -> not destroyed",
           !DynOff::IsDestroyedObject(503, 0, true, 1u << 28));
    EXPECT("INVOKE-PICK-GARBAGE: UE4 item Unreachable alone -> not destroyed",
           !DynOff::IsDestroyedObject(427, 0, true, 1u << 28));
    EXPECT("INVOKE-PICK-GARBAGE: UE5 RF_MirroredGarbage -> destroyed", DynOff::IsDestroyedObject(508, 0x40000000u, true, 0));
    EXPECT("INVOKE-PICK-GARBAGE: UE5 item Garbage -> destroyed", DynOff::IsDestroyedObject(504, 0, true, 1u << 21));
    EXPECT("INVOKE-PICK-GARBAGE: UE4 item PendingKill -> destroyed", DynOff::IsDestroyedObject(427, 0, true, 1u << 29));
    EXPECT("INVOKE-PICK-GARBAGE: 5.3 RF_PendingKill + item PendingKill -> destroyed",
           DynOff::IsDestroyedObject(503, 0x20000000u, true, 1u << 29));
    EXPECT("INVOKE-PICK-GARBAGE: Unreachable beside a destroyed bit -> destroyed",
           DynOff::IsDestroyedObject(427, 0, true, (1u << 28) | (1u << 29)));
    EXPECT("INVOKE-PICK-GARBAGE control: clean flags -> not destroyed", !DynOff::IsDestroyedObject(504, 1u, true, 0));
    EXPECT("INVOKE-PICK-GARBAGE control: 5.8 0x20000000 is no PendingKill -> not destroyed",
           !DynOff::IsDestroyedObject(508, 0x20000000u, true, 1u << 29));
    EXPECT("INVOKE-PICK-GARBAGE control: unknown version, the object flag only",
           DynOff::IsDestroyedObject(0, 0x40000000u, true, 0) && !DynOff::IsDestroyedObject(0, 0, true, 1u << 29));
}

static void Test_ProcessEventVTableSlot() {
    // A ladder such as `>= 550 -> 0x228 / >= 500 -> 0x220` is wrong silently: 550 is
    // NOT a producible version -- versions are major*100+minor, capped at 509 -- so every
    // UE5 game would take 0x220. These assertions exist to make that class of defect
    // loud rather than silent.

    // --- six values from sources independent of the oracle ---
    EXPECT("A2: 4.26 = 0x218 (FF7R note's stock 4.26)",
           DynOff::ProcessEventVTableSlotFor(426) == 0x218);
    EXPECT("A2: 4.27 = 0x220 (DropIn PDB + Geri/SBDR/P3R/Elliot)",
           DynOff::ProcessEventVTableSlotFor(427) == 0x220);
    EXPECT("A2: 5.4 = 0x268 (DragonSword)",
           DynOff::ProcessEventVTableSlotFor(504) == 0x268);
    EXPECT("A2: 5.6 = 0x260 (Lushfoil)",
           DynOff::ProcessEventVTableSlotFor(506) == 0x260);
    EXPECT("A2: 5.7 = 0x260 (Solarpunk)",
           DynOff::ProcessEventVTableSlotFor(507) == 0x260);
    EXPECT("A2: 5.8 = 0x250 (5.8 drops PostInterpChange + IsDestructionThreadSafe)",
           DynOff::ProcessEventVTableSlotFor(508) == 0x250);
    EXPECT("A2: 5.9 = 0x250 (DumperTest59's PDB, 5.9.0-preview-2, Shipping and Development)",
           DynOff::ProcessEventVTableSlotFor(509) == 0x250);

    // --- 0x218 is slot 67, OverridePerObjectConfigSection, one slot BEFORE
    //     ProcessEvent on 4.27, and hooking it fails. No version may
    //     resolve to it except 4.26, where it is genuinely correct. ---
    for (unsigned v = 411; v <= 509; ++v) {
        const int slot = DynOff::ProcessEventVTableSlotFor(v);
        EXPECT("A2: only 4.26 may resolve to 0x218", slot != 0x218 || v == 426);
    }

    // --- THE BLANKET VALUE, asserted as unreachable: no UE5 version may return a
    //     blanket 0x220, and none may return 0x228, which only an unreachable >= 550
    //     arm could hold (no engine version has that slot at all). ---
    for (unsigned v = 500; v <= 509; ++v) {
        EXPECT("A2: no UE5 version resolves to the old blanket 0x220",
               DynOff::ProcessEventVTableSlotFor(v) != 0x220);
        EXPECT("A2: 0x228 is not any version's slot",
               DynOff::ProcessEventVTableSlotFor(v) != 0x228);
    }

    // --- the rows a hand-derived `>= 500 -> 0x268` gets WRONG: it is right only for
    //     5.2-5.4. These three are why the slots come from the oracle, not a ladder. ---
    EXPECT("A2: 5.0 is 0x258, NOT 0x268", DynOff::ProcessEventVTableSlotFor(500) == 0x258);
    EXPECT("A2: 5.1 is 0x260, NOT 0x268", DynOff::ProcessEventVTableSlotFor(501) == 0x260);
    EXPECT("A2: 5.5 is 0x278, NOT 0x268 (5.5 inserts GetVersePath + CollectSaveOverrides)",
           DynOff::ProcessEventVTableSlotFor(505) == 0x278);

    // --- NON-MONOTONIC, in both directions. A `>=` ladder cannot express this, which
    //     is exactly the "simplification" that would break these rows. ---
    EXPECT("A2: 4.21 is LOWER than 4.20 (0x200 < 0x208)",
           DynOff::ProcessEventVTableSlotFor(421) < DynOff::ProcessEventVTableSlotFor(420));
    EXPECT("A2: 5.6 is LOWER than 5.5 (0x260 < 0x278)",
           DynOff::ProcessEventVTableSlotFor(506) < DynOff::ProcessEventVTableSlotFor(505));
    EXPECT("A2: 5.8 is LOWER than 5.7 (0x250 < 0x260)",
           DynOff::ProcessEventVTableSlotFor(508) < DynOff::ProcessEventVTableSlotFor(507));

    // --- every version we claim to support has a measurement, and every slot is a
    //     plausible, 8-aligned vtable offset inside the pattern scanner's own window ---
    for (unsigned v = 411; v <= 509; ++v) {
        if (v % 100 > 27 && v < 500) continue;   // 4.28..4.99 are not engine versions
        const int slot = DynOff::ProcessEventVTableSlotFor(v);
        EXPECT("A2: every supported version has a measured slot", slot != 0);
        EXPECT("A2: every slot is 8-aligned", (slot % 8) == 0);
        EXPECT("A2: every slot is inside the pattern scanner's [0x100,0x300) window",
               slot >= 0x100 && slot < 0x300);
    }

    // --- unmeasured versions return 0 so the caller can say "extrapolated" instead of
    //     quietly inventing an offset. 4.07-4.10 are below our floor; 5.10 does not exist. ---
    EXPECT("A2: 4.10 (below the 4.11 floor) has no measurement",
           DynOff::ProcessEventVTableSlotFor(410) == 0);
    EXPECT("A2: 5.10 (past the newest engine) has no measurement",
           DynOff::ProcessEventVTableSlotFor(510) == 0);
    EXPECT("A2: 550 -- the value the dead arm tested for -- has no measurement",
           DynOff::ProcessEventVTableSlotFor(550) == 0);
}

static void Test_PersistentPtrEnvelope() {
    // UE 5.3 deleted TPersistentObjectPtr::TagAtLastTest (present at
    // 5.2.1-release PersistentObjectPtr.h:243, absent at 5.3.2-release:228), so the
    // payload of a soft/lazy pointer moves up -- by 8 for an 8-aligned payload,
    // by only 4 for a 4-aligned one. Neither offset is a fixed 0x10.
    //
    //   payload             align   <=5.2   >=5.3    sizeof <=5.2 / >=5.3
    //   FSoftObjectPath       8     0x10    0x08     0x30|0x28 / 0x28
    //   FUniqueObjectGuid     4     0x0C    0x08     0x1C      / 0x18
    const int UNMEASURED = -1;

    // --- soft, measured from a real ElementSize (the version argument is ignored
    //     on this path -- that is the entire point of measuring) ---
    // UE <= 5.0: path is FName(8) + FString(16) = 0x18, envelope 0x10 -> 0x28
    EXPECT("A1: soft <=5.0 tagged, elem 0x28 - path 0x18 -> +0x10",
           DynOff::PersistentPtrEnvelopeFor(0x28, 0x18, 0x10, UNMEASURED, 427) == 0x10);
    // UE 5.1-5.2: path is FTopLevelAssetPath(16) + FString(16) = 0x20, envelope 0x10 -> 0x30
    EXPECT("A1: soft 5.1-5.2 tagged, elem 0x30 - path 0x20 -> +0x10",
           DynOff::PersistentPtrEnvelopeFor(0x30, 0x20, 0x10, UNMEASURED, 502) == 0x10);
    // UE >= 5.3: same path, tag gone -> 0x28
    EXPECT("A1: soft >=5.3 untagged, elem 0x28 - path 0x20 -> +0x08",
           DynOff::PersistentPtrEnvelopeFor(0x28, 0x20, 0x10, UNMEASURED, 508) == 0x08);

    // ⚠ THE AMBIGUITY THIS FUNCTION EXISTS TO RESOLVE: 0x28 is a legal ElementSize
    // in BOTH eras. Matching whole sizes against a table would be a coin flip; only
    // subtracting the payload size separates them. Same elemSize, opposite answers:
    EXPECT("A1: elem 0x28 is ambiguous alone -- payload 0x18 says tagged",
           DynOff::PersistentPtrEnvelopeFor(0x28, 0x18, 0x10, UNMEASURED, 508) == 0x10);
    EXPECT("A1: elem 0x28 is ambiguous alone -- payload 0x20 says untagged",
           DynOff::PersistentPtrEnvelopeFor(0x28, 0x20, 0x10, UNMEASURED, 427) == 0x08);

    // --- lazy: FUniqueObjectGuid is a bare FGuid at alignof 4, so the tagged
    //     envelope is 0x0C. 0x10 is correct in NO era: it reads 4 bytes into the
    //     GUID and 4 bytes past its end. ---
    EXPECT("A1: lazy <=5.2 tagged, elem 0x1C - guid 0x10 -> +0x0C",
           DynOff::PersistentPtrEnvelopeFor(0x1C, 0x10, 0x0C, UNMEASURED, 502) == 0x0C);
    EXPECT("A1: lazy >=5.3 untagged, elem 0x18 - guid 0x10 -> +0x08",
           DynOff::PersistentPtrEnvelopeFor(0x18, 0x10, 0x0C, UNMEASURED, 508) == 0x08);
    for (unsigned ver : { 411u, 427u, 500u, 502u, 503u, 508u }) {
        EXPECT("A1: lazy never resolves to 0x10 in any era",
               DynOff::PersistentPtrEnvelopeFor(0x1C, 0x10, 0x0C, UNMEASURED, ver) != 0x10);
    }

    // --- CasePreservingName widens both FNames, so the path grows and the
    //     envelope must NOT move with it (it is a property of the tag, not the payload) ---
    // CPN payloads: sizeof(FName) is 0xC, so FTopLevelAssetPath is
    // 2*0xC = 0x18 (already 8-aligned) + FString 0x10 = 0x28. A 0x30 comes from
    // reading the UObject Name->Outer SLOT as a sizeof.
    EXPECT("A1: soft CPN 5.1-5.2, elem 0x38 - path 0x28 -> +0x10",
           DynOff::PersistentPtrEnvelopeFor(0x38, 0x28, 0x10, UNMEASURED, 502) == 0x10);
    EXPECT("A1: soft CPN >=5.3, elem 0x30 - path 0x28 -> +0x08",
           DynOff::PersistentPtrEnvelopeFor(0x30, 0x28, 0x10, UNMEASURED, 508) == 0x08);
    // ⚠ THE TRAP of the slot-sized payload: with a 0x30 payload, a CPN 5.1 TAGGED
    // pointer (real ElementSize 0x38) yields 0x38-0x30 = 0x08, which this function ACCEPTS
    // and the caller LATCHES -- a bogus measurement that then outranks the version fallback.
    EXPECT("A9: the stale 0x30 CPN payload would have been accepted as a bogus 0x08",
           DynOff::PersistentPtrEnvelopeFor(0x38, 0x30, 0x10, UNMEASURED, 502) == 0x08);

    // --- a difference the engine cannot produce must be REFUSED, not trusted ---
    EXPECT("A1: implausible difference falls back, does not invent an offset",
           DynOff::PersistentPtrEnvelopeFor(0x2C, 0x18, 0x10, UNMEASURED, 508) == 0x08);
    EXPECT("A1: elemSize <= payload cannot measure anything",
           DynOff::PersistentPtrEnvelopeFor(0x10, 0x20, 0x10, UNMEASURED, 502) == 0x10);
    EXPECT("A1: a garbage elemSize of 0 falls back to the version default",
           DynOff::PersistentPtrEnvelopeFor(0, 0x20, 0x10, UNMEASURED, 502) == 0x10);

    // --- once latched, an unmeasurable call returns the LATCH, never the version
    //     guess. This is the case the latch is really for: a misdetected version. ---
    EXPECT("A1: a latch beats the version fallback (misdetected version)",
           DynOff::PersistentPtrEnvelopeFor(0, 0x20, 0x10, 0x08, 427) == 0x08);
    EXPECT("A1: a latch beats the version fallback, the other way",
           DynOff::PersistentPtrEnvelopeFor(0, 0x20, 0x10, 0x10, 508) == 0x10);
    // ...but a real measurement still overrides a stale latch.
    EXPECT("A1: a real measurement overrides a stale latch",
           DynOff::PersistentPtrEnvelopeFor(0x28, 0x20, 0x10, 0x10, 427) == 0x08);

    // --- the version fallback's own cut is exactly 5.3, on both sides ---
    EXPECT("A1: fallback at 5.2 is tagged",
           DynOff::PersistentPtrEnvelopeFor(0, 0x20, 0x10, UNMEASURED, 502) == 0x10);
    EXPECT("A1: fallback at 5.3 is untagged",
           DynOff::PersistentPtrEnvelopeFor(0, 0x20, 0x10, UNMEASURED, 503) == 0x08);
}

static void Test_UBoolPropFieldSize() {
    using DynOff::UBoolPropFieldSizeFor;

    // UBOOLPROP_FIELDSIZE is derived from the probed Offset_Internal for UE4 <4.25
    // (UProperty mode) too: without a writer on that arm, such a game keeps the 0x70
    // default no matter what its Offset_Internal probes to.

    // --- the measured rows, from all 31 UVTD MemberVarLayout templates ---
    EXPECT("A6: 4.18-4.24 stock, 0x44 -> 0x70", UBoolPropFieldSizeFor(0x44, 422, false) == 0x70);
    EXPECT("A6: 4.11-4.17 stock, 0x50 -> 0x78", UBoolPropFieldSizeFor(0x50, 415, false) == 0x78);
    EXPECT("A6: 4.27 CasePreserving, 0x4C -> 0x80", UBoolPropFieldSizeFor(0x4C, 427, true) == 0x80);

    // ⚠ THE ROW A FLAT `+ 0x2C` GETS WRONG. The delta is
    // 0x28 for 4.11-4.17 because Offset_Internal and RepNotifyFunc are in the OPPOSITE order
    // there (4.11: RepNotifyFunc 0x48 then Offset_Internal 0x50, total 0x78; 4.18:
    // Offset_Internal 0x44 then RepNotifyFunc 0x48, total 0x70). Seven versions, all inside
    // our 4.11 floor.
    EXPECT("A6: 4.17 uses the 0x28 delta, NOT 0x2C",
           UBoolPropFieldSizeFor(0x50, 417, false) == 0x50 + 0x28);
    EXPECT("A6: 4.18 is where it becomes 0x2C",
           UBoolPropFieldSizeFor(0x44, 418, false) == 0x44 + 0x2C);
    EXPECT("A6: a flat +0x2C would be WRONG at 4.11-4.17",
           UBoolPropFieldSizeFor(0x50, 415, false) != 0x50 + 0x2C);

    // --- THE DQ XI S ROW (UE4.22, UProperty mode, a whole-layout +0x10 shift,
    //     docs/test-games.md). Offset_Internal probes to 0x54, so the true FieldSize is
    //     0x80 -- and a 0x70 default plus Ubel's ±4/+8/-8 spread tops out at 0x78, so NO
    //     probe could reach it. boolFieldMask would stay 0 and the reader fall back to
    //     `byteVal != 0`, reporting a native bitfield bool as true whenever ANY sibling in
    //     its byte is set. ---
    EXPECT("A6: DQ XI S shifted 4.22, 0x54 -> 0x80", UBoolPropFieldSizeFor(0x54, 422, false) == 0x80);
    EXPECT("A6: ...which the old 0x70 default could not reach even with the ±8 spread",
           UBoolPropFieldSizeFor(0x54, 422, false) > 0x70 + 8);

    // --- deriving from the PROBE is what makes a shifted game work: the same version with
    //     an unshifted probe still lands on the stock value. ---
    EXPECT("A6: the same version, unshifted, still gives the stock 0x70",
           UBoolPropFieldSizeFor(0x44, 422, false) == 0x70);
    for (int shift : { 0x00, 0x08, 0x10, 0x18 }) {
        EXPECT("A6: a whole-layout shift moves FieldSize by exactly the same amount",
               UBoolPropFieldSizeFor(0x44 + shift, 422, false) == 0x70 + shift);
    }

    // --- ⚠ WHY UBEL'S PROBE SPREAD MUST STAY. The two live deltas differ by exactly 4
    //     and the CasePreserving case by 8, so a MISDETECTED version is still rescued by
    //     the { base, ±4, +8, -8 } spread. Narrowing it "because the base is derived"
    //     would remove that net. ---
    {
        const int trueAt415 = UBoolPropFieldSizeFor(0x50, 415, false);
        const int guessAs420 = UBoolPropFieldSizeFor(0x50, 420, false);   // version misdetected high
        EXPECT("A6: a wrong-version guess is off by exactly 4 -- inside the spread",
               guessAs420 - trueAt415 == 4);
        const int cpn = UBoolPropFieldSizeFor(0x44, 422, true);
        const int nonCpn = UBoolPropFieldSizeFor(0x44, 422, false);
        EXPECT("A6: a missed CasePreserving is off by exactly 8 -- also inside the spread",
               cpn - nonCpn == 8);

        // ⛔ BUT THE TWO ERROR TERMS DO NOT COMPOSE, and the pair above cannot show that because
        // each pins its term IN ISOLATION. Get BOTH wrong in the SAME direction and the miss is
        // 4 + 8 = 0xC, which is OUTSIDE the spread { 0, -4, +4, +8, -8 } -- so the probe does NOT
        // recover, and describing the spread as an unconditional net is wrong.
        //   true   : 4.20, CasePreserving, Offset_Internal 0x50  -> 0x50 + 0x2C + 8 = 0x84
        //   guessed: misdetected as 4.15 AND CPN missed          -> 0x50 + 0x28 + 0 = 0x78
        // Direction matters and is why this is a THIRD assertion rather than a sum of the two
        // above: a HIGH version miss with a missed CPN is off by 4 only (the counter-case below;
        // before 4.18 case-preserving adds nothing to the tail, so there is no -8 to cancel).
        // Only a LOW version miss stacks with a missed CPN.
        // RE-UE4SS ships a real-world shape that can land here: Kingdom Hearts 3's config carries
        // the pre-4.18 tail order (RepNotifyFunc before Offset_Internal), i.e. exactly the layout
        // that invites a low version guess.
        // ⛔ This is NOT an argument for widening the spread -- [A6-BOOLFIELD-2026-09-05] and the
        // register both say do not. It is an argument for not claiming a net that has a hole.
        const int trueBoth   = UBoolPropFieldSizeFor(0x50, 420, true);
        const int wrongBoth  = UBoolPropFieldSizeFor(0x50, 415, false);
        EXPECT("A6: a LOW version miss AND a missed CPN compose to 0xC",
               trueBoth - wrongBoth == 0xC);
        EXPECT("A6: ...which is OUTSIDE the { base, +-4, +8, -8 } spread -- the net has a hole",
               (trueBoth - wrongBoth) != 0 && (trueBoth - wrongBoth) != 4
               && (trueBoth - wrongBoth) != -4 && (trueBoth - wrongBoth) != 8
               && (trueBoth - wrongBoth) != -8);
        // The counter-case, so the claim above is not mistaken for "any two errors escape". A case-preserving 4.15 at
        // Offset_Internal 0x50 with the +8 is a layout no engine builds: before 4.18 the 12-byte FName moves
        // Offset_Internal itself to 0x58 and adds nothing to the tail. On the real layout a HIGH version miss that
        // also misses CPN is off by 4 -- still inside.
        const int hiMissCpnMiss = UBoolPropFieldSizeFor(0x58, 420, false);
        const int trueLoCpn     = UBoolPropFieldSizeFor(0x58, 415, true);
        EXPECT("A6: a HIGH version miss with a missed CPN on real case-preserving 4.15 is off by 4 -- still inside",
               hiMissCpnMiss - trueLoCpn == 4);
    }

    // --- every result must be a plausible offset, and strictly past Offset_Internal ---
    for (unsigned v : { 411u, 415u, 417u, 418u, 422u, 424u }) {
        for (bool cpn : { false, true }) {
            const int r = UBoolPropFieldSizeFor(0x44, v, cpn);
            EXPECT("A6: FieldSize always lands past Offset_Internal", r > 0x44);
            EXPECT("A6: FieldSize is 4-aligned", (r % 4) == 0);
        }
    }
}

// [FPROP-FAMILY-ALIGN] The FProperty family starts at sizeof(FProperty), which ends in pointers and so is always a
// multiple of 8. A UE 5.7 build that keeps WITH_EDITORONLY_DATA / WITH_METADATA puts an int32 before Offset_Internal
// (UE_5.7 UnrealType.h), so Offset_Internal lands at 0x48 and Offset_Internal + 0x2C is 0x74 -- four short of the
// real 0x78 (on TQ2 the flat sum makes CorrectSubclassOffsets log `delta=4, FSTRUCTPROP 0x74 -> 0x78`).
static void Test_PropertyFamilyForIsAligned() {
    using DynOff::PropertyFamilyFor;
    EXPECT("FPROPALIGN: a UE 5.7 editor-data build, Offset_Internal 0x48 -> the family at 0x78",
           PropertyFamilyFor(0x48, false).structProp == 0x78 && PropertyFamilyFor(0x48, false).enumEnum == 0x80);
    EXPECT("FPROPALIGN control: UE 5.3+ stock, 0x44 -> 0x70", PropertyFamilyFor(0x44, false).structProp == 0x70);
    EXPECT("FPROPALIGN control: UE 4.25-5.2 stock, 0x4C -> 0x78", PropertyFamilyFor(0x4C, false).structProp == 0x78);
    EXPECT("FPROPALIGN control: 4.27 case-preserving, 0x4C -> 0x80", PropertyFamilyFor(0x4C, true).structProp == 0x80);
    // From UE 5.3 RepNotifyFunc FOLLOWS the four link pointers (UE_5.4 / 5.8
    // UnrealType.h), and 4.25-5.2 always put Offset_Internal at 4 mod 8, so an 8-aligned Offset_Internal is a 5.3+
    // editor-data layout: pointers first, then the FName, then sizeof rounds up to 8. Case-preserving at 0x48 is
    // 0x50..0x70 + 0x70..0x7C -> 0x80 (not the 0x78 of a 4.25-5.2 order, which no engine builds at 0x48), and a
    // 5.5+ editor at 0x50 (IndexInOwner) is 0x88. The plain round-up of Offset_Internal + 0x2C / + 0x34 is exact for
    // both orders at every stock value.
    EXPECT("FPROPALIGN: case-preserving with Offset_Internal 0x48 (5.3+ order) -> 0x80",
           PropertyFamilyFor(0x48, true).structProp == 0x80);
    EXPECT("FPROPALIGN: a 5.5+ editor-data build, case-preserving, Offset_Internal 0x50 -> 0x88",
           PropertyFamilyFor(0x50, true).structProp == 0x88);
    EXPECT("FPROPALIGN control: a 5.4 editor, case-preserving, Offset_Internal 0x4C -> 0x80 (the live UnrealEditor log)",
           PropertyFamilyFor(0x4C, true).structProp == 0x80);
    EXPECT("FPROPALIGN control: a 4.27 editor, case-preserving, Offset_Internal 0x54 -> 0x88 (the live UE4Editor log)",
           PropertyFamilyFor(0x54, true).structProp == 0x88);
    for (int off = 0x30; off <= 0x68; off += 4)
        for (bool cpn : { false, true })
            EXPECT("FPROPALIGN: every derived family base is 8-aligned", (PropertyFamilyFor(off, cpn).structProp % 8) == 0);
}

// [UPROP-SUBCLASS-SLOT] The UProperty family: all five slots at the version's subclass start, UEnumProperty::Enum 8 later.
static void Test_UPropertyFamilyFor() {
    using DynOff::UPropertyFamilyFor;
    const auto f423 = UPropertyFamilyFor(0x44, 423, false);
    EXPECT("UPROPSLOT: 4.23 stock, Offset_Internal 0x44 -> the family at 0x70",
           f423.structProp == 0x70 && f423.arrayInner == 0x70 && f423.boolFieldSize == 0x70 && f423.byteEnum == 0x70);
    EXPECT("UPROPSLOT: ...and UEnumProperty::Enum behind UnderlyingProp at 0x78", f423.enumEnum == 0x78);
    EXPECT("UPROPSLOT: DQ XI S's shifted 4.18, 0x54 -> 0x80", UPropertyFamilyFor(0x54, 418, false).structProp == 0x80);
    EXPECT("UPROPSLOT: 4.15 stock, 0x50 -> 0x78 (the 0x28 delta)", UPropertyFamilyFor(0x50, 415, false).structProp == 0x78);
    EXPECT("UPROPSLOT: case-preserving 4.23, 0x4C -> 0x80", UPropertyFamilyFor(0x4C, 423, true).structProp == 0x80);
    // Before 4.18 the 12-byte FName sits BEFORE Offset_Internal and moves it (0x50 ->
    // 0x58); the tail stays 0x28. The +8 belongs to the 4.18+ order only. Case-preserving 4.15: start 0x80.
    EXPECT("UPROPSLOT: case-preserving 4.15, 0x58 -> 0x80 (no +8 before 4.18)",
           UPropertyFamilyFor(0x58, 415, true).structProp == 0x80);
    EXPECT("A6: case-preserving 4.15's bool slot is the same 0x80",
           DynOff::UBoolPropFieldSizeFor(0x58, 415, true) == 0x80);
    // The layout decides the order: Offset_Internal - ElementSize is 0x1C before 4.18, 0x10 from 4.18.
    using DynOff::UPropertySubclassStartFromLayout;
    EXPECT("UPROPSLOT layout: 4.15 stock (0x50, ElementSize 0x34) -> 0x78, whatever the version says",
           UPropertySubclassStartFromLayout(0x50, 0x34, 422, false) == 0x78
           && UPropertySubclassStartFromLayout(0x50, 0x34, 0, false) == 0x78);
    EXPECT("UPROPSLOT layout: case-preserving 4.15 (0x58, 0x3C) -> 0x80",
           UPropertySubclassStartFromLayout(0x58, 0x3C, 415, true) == 0x80);
    EXPECT("UPROPSLOT layout: 4.23 stock (0x44, 0x34) -> 0x70, even labelled 4.15",
           UPropertySubclassStartFromLayout(0x44, 0x34, 415, false) == 0x70);
    EXPECT("UPROPSLOT layout: case-preserving 4.23 (0x4C, 0x3C) -> 0x80",
           UPropertySubclassStartFromLayout(0x4C, 0x3C, 423, true) == 0x80);
    EXPECT("UPROPSLOT layout: DQ XI S shifted 4.18 (0x54, 0x44) -> 0x80",
           UPropertySubclassStartFromLayout(0x54, 0x44, 418, false) == 0x80);
    EXPECT("UPROPSLOT layout: STATS 4.18 (0x4C, 0x3C) -> 0x78",
           UPropertySubclassStartFromLayout(0x4C, 0x3C, 418, false) == 0x78);
    EXPECT("UPROPSLOT layout: an unmeasured ElementSize falls back to the version",
           UPropertySubclassStartFromLayout(0x50, -1, 415, false) == 0x78
           && UPropertySubclassStartFromLayout(0x44, -1, 423, false) == 0x70);
    EXPECT("UPROPSLOT: an unknown version keeps +0x2C", UPropertyFamilyFor(0x44, 0, false).structProp == 0x70);
    // The unmeasured default a give-up ships: none below 4.18, where the FProperty default 0x78 IS the stock start.
    const auto layout = [](int next, unsigned ver, bool cpn, int elem, int off, int start) {
        const DynOff::UPropertyLayout l = DynOff::UPropertyLayoutFor(next, ver, cpn);
        return l.elemSize == elem && l.flags == elem + 4 && l.offsetInternal == off && l.subclassStart == start;
    };
    EXPECT("UPROPSLOT: 4.23's members from its Next", layout(0x28, 423, false, 0x34, 0x44, 0x70));
    EXPECT("UPROPSLOT: ... with stats", layout(0x30, 423, false, 0x3C, 0x4C, 0x78));
    EXPECT("UPROPSLOT: ... case-preserving", layout(0x30, 423, true, 0x3C, 0x4C, 0x80));
    EXPECT("UPROPSLOT: an unknown version gets the 4.18+ order", layout(0x28, 0, false, 0x34, 0x44, 0x70));
    EXPECT("UPROPSLOT: 4.18 is the first of it", layout(0x28, 418, false, 0x34, 0x44, 0x70));
    EXPECT("UPROPSLOT: 4.17 the last of the other", layout(0x28, 417, false, 0x34, 0x50, 0x78));
    EXPECT("UPROPSLOT: ... case-preserving", layout(0x30, 415, true, 0x3C, 0x58, 0x80));
    for (unsigned v : { 411u, 415u, 417u, 418u, 422u, 424u })
        for (bool cpn : { false, true })
            EXPECT("UPROPSLOT: the family's base IS the bool slot A6 derives, at every UProperty version",
                   UPropertyFamilyFor(0x50, v, cpn).structProp == DynOff::UBoolPropFieldSizeFor(0x50, v, cpn));
}

// [UE4-USTRUCT-GIVEUP] The UStruct head a UProperty engine's give-up ships. Every expected tuple below is a PDB's or a
// header's, read with llvm-pdbutil (`pretty -classes -class-definitions=layout -include-types=^UStruct$`).
static void Test_UPropertyUStructHeadFor() {
    auto is = [](DynOff::UStructHead h, int s, int c, int p, int sc) {
        return h.super == s && h.children == c && h.propsSize == p && h.script == sc;
    };
    using DynOff::UPropertyUStructHeadFor;
    EXPECT("USTRUCT-GIVEUP: 4.18 (UE_4.18 Class.h) 30/38/40/48", is(UPropertyUStructHeadFor(0x28, 418), 0x30, 0x38, 0x40, 0x48));
    EXPECT("USTRUCT-GIVEUP: 4.20 Shipping (EVERSPACE's PDB) 30/38/40/48",
           is(UPropertyUStructHeadFor(0x28, 420), 0x30, 0x38, 0x40, 0x48));
    EXPECT("USTRUCT-GIVEUP: 4.11 and 4.21 have no FStructBaseChain either",
           is(UPropertyUStructHeadFor(0x28, 411), 0x30, 0x38, 0x40, 0x48)
           && is(UPropertyUStructHeadFor(0x28, 421), 0x30, 0x38, 0x40, 0x48));
    EXPECT("USTRUCT-GIVEUP: 4.23 Shipping (UE423_Flying's PDB) 40/48/50/58 -- FStructBaseChain first",
           is(UPropertyUStructHeadFor(0x28, 423), 0x40, 0x48, 0x50, 0x58));
    EXPECT("USTRUCT-GIVEUP: 4.22 and 4.24 carry it too",
           is(UPropertyUStructHeadFor(0x28, 422), 0x40, 0x48, 0x50, 0x58)
           && is(UPropertyUStructHeadFor(0x28, 424), 0x40, 0x48, 0x50, 0x58));
    // A STATS build's UObject is 8 longer (TStatId), and so its UField::Next: the head follows Next, not the version --
    // GIVEN that Next. A give-up measures it on the property chains first ([UE4-USTRUCT-GIVEUP-STATS], pinned in
    // dll_core_test's USTRUCT-GIVEUP-STATS cases); these two pin the arithmetic it then applies.
    EXPECT("USTRUCT-GIVEUP: given a measured Next 0x30 at 4.15, UE415_Flyinh's Development PDB head 38/40/48/50",
           is(UPropertyUStructHeadFor(0x30, 415), 0x38, 0x40, 0x48, 0x50));
    EXPECT("USTRUCT-GIVEUP: given a measured Next 0x30 at 4.23, UE423_Flying's Development PDB head 48/50/58/60",
           is(UPropertyUStructHeadFor(0x30, 423), 0x48, 0x50, 0x58, 0x60));
    // Case-preserving names move UField::Next to 0x30 the same way; DQ XI S's shifted 4.18 has it at 0x38.
    EXPECT("USTRUCT-GIVEUP: a shifted 4.18 (Next 0x38) 40/48/50/58", is(UPropertyUStructHeadFor(0x38, 418), 0x40, 0x48, 0x50, 0x58));
    // An unknown version: 4.22-4.24's head, whose Super and Children are the 4.25+ default's.
    EXPECT("USTRUCT-GIVEUP: an unknown version gets 40/48/50/58", is(UPropertyUStructHeadFor(0x28, 0), 0x40, 0x48, 0x50, 0x58));
    // Script follows PropertiesSize + MinAlignment on every one, as Grimoire's USTRUCT_SCRIPT note says.
    for (unsigned v : { 0u, 411u, 418u, 421u, 422u, 424u })
        for (int next : { 0x28, 0x30, 0x38 }) {
            const DynOff::UStructHead h = UPropertyUStructHeadFor(next, v);
            EXPECT("USTRUCT-GIVEUP: Children = Super + 8, PropertiesSize = Children + 8, Script = PropertiesSize + 8",
                   h.children == h.super + 8 && h.propsSize == h.children + 8 && h.script == h.propsSize + 8);
        }
}

// [CPP-HARDENING-2026-11-14] The five family members are corrected while other threads read them, so they are
// RuntimeOffset (relaxed atomics), not plain ints: as ints the lazy corrections would be a data race. No run-time test
// can see that race (an aligned int never tears on x64), so the type is pinned here instead.
static_assert(std::is_same_v<decltype(DynOff::FSTRUCTPROP_STRUCT), DynOff::RuntimeOffset>);
static_assert(std::is_same_v<decltype(DynOff::FARRAYPROP_INNER), DynOff::RuntimeOffset>);
static_assert(std::is_same_v<decltype(DynOff::FBOOLPROP_FIELDSIZE), DynOff::RuntimeOffset>);
static_assert(std::is_same_v<decltype(DynOff::FBYTEPROP_ENUM), DynOff::RuntimeOffset>);
static_assert(std::is_same_v<decltype(DynOff::FENUMPROP_ENUM), DynOff::RuntimeOffset>);
// The other offsets measured lazily, by whichever walk first meets the evidence, while other threads read them: the
// persistent-pointer envelopes (latched from an ElementSize), UEnum::Names' layout and UFunction's Func / flags.
static_assert(std::is_same_v<decltype(DynOff::SOFTPTR_PATH), DynOff::RuntimeOffset>);
static_assert(std::is_same_v<decltype(DynOff::LAZYPTR_GUID), DynOff::RuntimeOffset>);
static_assert(std::is_same_v<decltype(DynOff::UENUM_NAMES), DynOff::RuntimeOffset>);
static_assert(std::is_same_v<decltype(DynOff::UENUM_VALUE_SIZE), DynOff::RuntimeOffset>);
static_assert(std::is_same_v<decltype(DynOff::UENUM_PAIR_STRIDE), DynOff::RuntimeOffset>);
static_assert(std::is_same_v<decltype(DynOff::UFUNCTION_FUNC), DynOff::RuntimeOffset>);
static_assert(std::is_same_v<decltype(DynOff::UFUNCTION_FLAGS), DynOff::RuntimeOffset>);
static_assert(std::is_same_v<decltype(DynOff::UFUNCTION_TAIL_EXTRA), DynOff::RuntimeOffset>);
// The proof that the family lock is held cannot be copied out of the scope that took the lock.
static_assert(!std::is_copy_constructible_v<DynOff::FamilyWriteLock>);

static void Test_PropertyFamilyIsCoherent() {
    // Every real Offset_Internal this repo has measured, plus the neighbours a future
    // engine could plausibly land on.
    for (int propOff : { 0x40, 0x44, 0x48, 0x4C, 0x50 }) {
        DynOff::PropertyFamily f = DynOff::PropertyFamilyFor(propOff);
        EXPECT("G12: ArrayProperty::Inner shares the struct slot",     f.arrayInner    == f.structProp);
        EXPECT("G12: BoolProperty::FieldSize shares the struct slot",  f.boolFieldSize == f.structProp);
        EXPECT("G12: ByteProperty::Enum shares the struct slot",       f.byteEnum      == f.structProp);
        EXPECT("G12: EnumProperty::Enum is exactly 8 past ByteProperty's",
               f.enumEnum == f.byteEnum + 8);
    }

    // The two concrete layouts this repo actually ships against. 0x44 is the UE5.1.1+
    // default Step 2.5 writes; 0x48 is TQ2's value. [FPROP-FAMILY-ALIGN] Its struct slot is 0x78, not the flat
    // +0x2C's 0x74: the link pointers are 8-aligned (TQ2's own log shows `CorrectSubclassOffsets: delta=4,
    // FSTRUCTPROP 0x74 -> 0x78`).
    DynOff::PropertyFamily ue5 = DynOff::PropertyFamilyFor(0x44);
    EXPECT("G12: Offset_Internal 0x44 -> family base 0x70", ue5.structProp == 0x70);
    EXPECT("G12: Offset_Internal 0x44 -> EnumProperty 0x78", ue5.enumEnum == 0x78);

    DynOff::PropertyFamily tq2 = DynOff::PropertyFamilyFor(0x48);
    EXPECT("G12: Offset_Internal 0x48 -> family base 0x78 (TQ2's measured struct slot)", tq2.structProp == 0x78);

    // [VND583-11] Case-preserving: RepNotifyFunc is a 12-byte FName, so the family starts 8 later.
    // RE-UE4SS 4.27: Offset_Internal 0x4C -> Struct 0x78; the CasePreserving template: 0x80.
    EXPECT("VND583-11: 4.27 non-CPN, Offset_Internal 0x4C -> Struct 0x78",
           DynOff::PropertyFamilyFor(0x4C, false).structProp == 0x78);
    EXPECT("VND583-11: 4.27 CPN, Offset_Internal 0x4C -> Struct 0x80",
           DynOff::PropertyFamilyFor(0x4C, true).structProp == 0x80);
    EXPECT("VND583-11: 5.3+ CPN, Offset_Internal 0x44 -> Struct 0x78, EnumProperty 0x80",
           DynOff::PropertyFamilyFor(0x44, true).structProp == 0x78 && DynOff::PropertyFamilyFor(0x44, true).enumEnum == 0x80);
    EXPECT("VND583-11: the default argument is non-CPN", DynOff::PropertyFamilyFor(0x44).structProp == 0x70);

    // The base-taking overload must agree with the offset-taking one — Ubel's corrector has
    // the base in hand, Genau has Offset_Internal, and the two must not diverge.
    EXPECT("G12: the two spellings agree",
           DynOff::PropertyFamilyAtBase(0x70).enumEnum == DynOff::PropertyFamilyFor(0x44).enumEnum);

    // ⚠ THE SPLIT SHAPE, asserted as never producible: STRUCT/BOOLSIZE at 0x70 with
    // INNER/BYTEENUM at 0x78 and ENUMENUM at 0x80. No input may yield a family whose
    // members disagree like that.
    for (int propOff : { 0x40, 0x44, 0x48, 0x4C, 0x50 }) {
        DynOff::PropertyFamily f = DynOff::PropertyFamilyFor(propOff);
        const bool splitShape = (f.arrayInner == f.structProp + 8) || (f.byteEnum == f.structProp + 8);
        EXPECT("G12: the historical split shape is unreachable", !splitShape);
    }
}

static void Test_ShouldPublishEnumTable() {
    // ResolveEnumValue's entry loop `break`s on a mid-table read failure, and a PARTIAL
    // vector published into a cache nothing in dll/src ever erases would permanently
    // split one UEnum: values below the break point resolve and values above render as
    // raw ints.

    // The distinction this predicate exists to hold: a FAILED BuildLayout is a
    // complete answer, a BROKEN loop is not. Getting these backwards is the easy
    // mistake, and it is wrong in both directions — refusing to cache a member-less
    // UEnum re-probes on every lookup; caching a truncated one splits the UEnum.
    EXPECT("BuildLayout failed -> publish (member-less UEnum / not a UEnum at all)",
           Ubel::ShouldPublishEnumTable(false, 0, 0));
    EXPECT("BuildLayout failed -> publish, whatever the count args say",
           Ubel::ShouldPublishEnumTable(false, 12, 0));

    EXPECT("full table is published", Ubel::ShouldPublishEnumTable(true, 12, 12));
    EXPECT("a single-member table is published", Ubel::ShouldPublishEnumTable(true, 1, 1));
    EXPECT("truncated at the last entry is NOT published",
           !Ubel::ShouldPublishEnumTable(true, 12, 11));
    EXPECT("truncated at the first entry is NOT published",
           !Ubel::ShouldPublishEnumTable(true, 12, 0));

    // Neu range-checks count before the narrowing cast, but this
    // predicate must not sign-convert a negative into a huge size_t and call it equal.
    EXPECT("a negative intended count is never published",
           !Ubel::ShouldPublishEnumTable(true, -1, 0));
}

static void Test_NameWitness() {
    // The per-UObject name cache is keyed by an address UE recycles, so without a
    // witness, after a level change every name-bearing reply would serve the DESTROYED
    // object's name while the class is read fresh — the two disagree with no error
    // anywhere, and only restarting the game clears it.
    using Ubel::NameWitness;

    EXPECT("identical witnesses match", (NameWitness{1234, 0} == NameWitness{1234, 0}));

    // `number` is load-bearing. Dropping it makes Slot_1 / Slot_2 / Slot_3 all render
    // as "Slot" — so a witness that ignored it would serve Slot_1's cached string for
    // Slot_2 at a recycled address.
    EXPECT("differing only in Number is NOT a match",
           (NameWitness{1234, 1} != NameWitness{1234, 2}));
    EXPECT("differing only in ComparisonIndex is NOT a match",
           (NameWitness{1234, 7} != NameWitness{5678, 7}));
    EXPECT("differing in both is NOT a match", (NameWitness{1, 1} != NameWitness{2, 2}));

    // NAME_None is {0,0} and is a REAL name, not an "unset" sentinel — a witness that
    // treated zero as "no witness" would refuse to ever serve it from cache.
    EXPECT("NAME_None {0,0} is a legitimate matching witness",
           (NameWitness{0, 0} == NameWitness{0, 0}));
    EXPECT("a default-constructed witness equals NAME_None", (NameWitness{} == NameWitness{0, 0}));

    // Number is int32 and UE uses the full range; no sign-collapse in the compare.
    EXPECT("negative Number is distinguished from its positive twin",
           (NameWitness{9, -1} != NameWitness{9, 1}));
}

static void Test_Holes_NormalizeGuessedType() {
    using DT = Radar::DataType;
    // Every label GuessGapTypes can emit must normalize to a canonical property
    // string that BOTH Radar::TryDataTypeFromPropertyTypeName (DLL) and (verified
    // separately, C# side) SnapshotNumeric.TryFromHex accept — or to "" (drop).
    struct Case { const char* guess; const char* canon; };
    const Case cases[] = {
        {"Float",  "FloatProperty"},  {"Float?",  "FloatProperty"},
        {"Double", "DoubleProperty"}, {"Double?", "DoubleProperty"},
        {"Int32?", "IntProperty"},    {"Int16?",  "Int16Property"},
        {"Byte?",  "ByteProperty"},
    };
    for (const auto& c : cases) {
        std::string canon = Ubel::NormalizeGuessedTypeToProperty(c.guess);
        EXPECT(c.guess, canon == c.canon);
        DT dt;
        EXPECT("normalized resolves in Radar", Radar::TryDataTypeFromPropertyTypeName(canon, dt));
    }
    // Padding / Pointer? have no gameplay-numeric meaning -> dropped.
    EXPECT("Padding -> drop",  Ubel::NormalizeGuessedTypeToProperty("Padding").empty());
    EXPECT("Pointer? -> drop", Ubel::NormalizeGuessedTypeToProperty("Pointer?").empty());
    EXPECT("unknown -> drop",  Ubel::NormalizeGuessedTypeToProperty("Mystery").empty());
}

// ----- Macht::ParsePattern nibble wildcards ----------------------------------
// Mirrors the scanner's per-byte compare so a nibble pattern can be matched
// against a synthetic buffer without linking Macht.cpp (Win32/AVX2).
static bool PatMatchAt(const Macht::ParsedPattern& pat,
                       const uint8_t* mem, size_t memLen, size_t at) {
    if (at + pat.bytes.size() > memLen) return false;
    for (size_t j = 0; j < pat.bytes.size(); ++j)
        if ((mem[at + j] & pat.mask[j]) != pat.bytes[j]) return false;
    return true;
}

// Routine::SafeThread — against a fast-fail no exception guard can touch, because there
// is no exception: `~std::thread()` on a still-joinable thread calls std::terminate()
// DIRECTLY.
//
// This test is its own negative control. Swap SafeThread back to std::thread and the
// test EXECUTABLE dies with 0xC0000409 instead of failing an assertion — the same
// fast-fail a game process takes.
static void Test_Routine_SafeThread() {
    std::printf("Test_Routine_SafeThread\n");

    // shared_ptr, captured BY VALUE, because the worker MUST outlive this frame.
    //
    // SafeThread's destructor DETACHES (Routine.h) — that is the behaviour under
    // test — so the thread below keeps running after its scope ends AND after this
    // whole function returns. Its loop is 50 x sleep_for(1ms), but Windows quantises
    // that to the ~15.6 ms timer tick, so it lives ~780 ms while the function returns
    // in ~25 ms.
    //
    // A by-reference capture of a plain local would therefore leave it doing `lock xadd`
    // into a RECLAIMED STACK FRAME for ~750 ms — across the frames of every later
    // test and then the CRT exit path. When one of those increments lands on a /GS
    // cookie the process dies with STATUS_STACK_BUFFER_OVERRUN (0xC0000409), with no
    // output and no assertion. Which byte gets hit depends on stack layout and timing,
    // so it is intermittent by construction: a local run can stay clean, and adding
    // unrelated tests can move the layout enough to surface it.
    //
    // ⚠ ASAN does NOT catch this by default — `detect_stack_use_after_return` is off
    // unless asked for. A clean ASAN run is not evidence against a stack UAF.
    auto ran = std::make_shared<std::atomic<int>>(0);

    // 1. Destructed while STILL RUNNING. This is the game-close case: the worker is
    //    mid-tick, nothing joined it, and the static destructor runs.
    {
        Routine::SafeThread t;
        t = std::thread([ran] {
            for (int i = 0; i < 50 && ran->load() < 1000; ++i) {
                ran->fetch_add(1);
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
        });
        EXPECT("running thread is joinable", t.joinable());
    }   // <-- std::thread would terminate() here
    EXPECT("survived destruction of a running thread", true);

    // 2. Destructed after the thread FINISHED but was never joined. Still joinable —
    //    the object holds an id — so std::thread terminates here too. This is the more
    //    common shape at process exit, where Windows has already killed the thread.
    {
        Routine::SafeThread t;
        t = std::thread([] {});
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
        EXPECT("finished-but-unjoined is still joinable", t.joinable());
    }
    EXPECT("survived destruction of a finished thread", true);

    // 3. Move-assigned OVER a live thread. std::thread's own move-assign terminates
    //    when the target is joinable — the exact shape Fern's m_stopping flag
    //    dodges by hand.
    {
        Routine::SafeThread t;
        t = std::thread([] { std::this_thread::sleep_for(std::chrono::milliseconds(30)); });
        t = std::thread([] {});   // <-- std::thread would terminate() here
        EXPECT("survived move-assign over a live thread", true);
    }

    // 4. The ordinary path still works: joinable, join, then no longer joinable.
    {
        Routine::SafeThread t;
        std::atomic<bool> done{false};
        t = std::thread([&] { done.store(true); });
        t.join();
        EXPECT("join() ran the body", done.load());
        EXPECT("not joinable after join", !t.joinable());
    }   // destructor on a joined thread is a no-op for both types

    EXPECT("the running thread actually started", ran->load() > 0);
}

// Cheat Engine must never be auto-scanned as if it were the game.
//
// An exact-name list is not enough: the real executable can be a CPU-feature variant such
// as cheatengine-x86_64-SSE4-AVX2.exe, and a guard that misses it lets the DLL scan CE and
// open the game pipe inside it. That exact string is the first assertion here.
static void Test_Grimoire_IsCheatEngineExeName() {
    std::printf("Test_Grimoire_IsCheatEngineExeName\n");

    // The name from the failing capture. If only one line of this test survives, this one.
    EXPECT("SSE4-AVX2 variant (the live miss)",
           IsCheatEngineExeName(L"cheatengine-x86_64-SSE4-AVX2.exe"));

    EXPECT("plain x86_64",   IsCheatEngineExeName(L"cheatengine-x86_64.exe"));
    EXPECT("i386",           IsCheatEngineExeName(L"cheatengine-i386.exe"));
    EXPECT("launcher shim",  IsCheatEngineExeName(L"Cheat Engine.exe"));
    EXPECT("case-insensitive", IsCheatEngineExeName(L"CHEATENGINE-X86_64.EXE"));
    // A variant that does not exist yet must also match — that is the point of a prefix.
    EXPECT("hypothetical future variant",
           IsCheatEngineExeName(L"cheatengine-x86_64-AVX512.exe"));

    // Anchored at the start, so a game that merely CONTAINS the words is not refused.
    EXPECT("substring is not enough",  !IsCheatEngineExeName(L"MyCheatEngineClone.exe"));
    EXPECT("unrelated game",           !IsCheatEngineExeName(L"DQ7R-Win64-Shipping.exe"));
    EXPECT("empty",                    !IsCheatEngineExeName(L""));
    EXPECT("null",                     !IsCheatEngineExeName(nullptr));
}

// DllMain must not start its 1 ms-poll thread in Cheat Engine: CE FreeLibrary's plugin
// DLLs (Settings->Plugins->Add does LoadLibrary -> CEPlugin_GetVersion -> FreeLibrary;
// every CE exit unloads every plugin), and a thread left running in an unmapped image
// crashes CE.
//
// The decision belongs in DllMain, BEFORE the thread is created, not inside the thread.
// DllMain itself is unreachable from any test, so the decision sits somewhere a test can
// reach, taking the FULL path exactly as GetModuleFileNameW(nullptr, ...) hands it over.
static void Test_Grimoire_HostAllowsBackgroundThreads() {
    std::printf("Test_Grimoire_HostAllowsBackgroundThreads\n");

    // Refused for CE — full paths, because that is what the caller actually passes.
    EXPECT("CE full path (the live-miss variant)",
           !HostAllowsBackgroundThreads(
               L"C:\\Program Files\\Cheat Engine 7.7\\cheatengine-x86_64-SSE4-AVX2.exe"));
    EXPECT("CE plain x86_64 full path",
           !HostAllowsBackgroundThreads(L"D:\\CE\\cheatengine-x86_64.exe"));
    EXPECT("CE launcher shim full path",
           !HostAllowsBackgroundThreads(L"C:\\Tools\\Cheat Engine.exe"));
    EXPECT("bare leaf, no directory at all",
           !HostAllowsBackgroundThreads(L"cheatengine-i386.exe"));
    // A path can reach us with forward slashes; the leaf must still be found.
    EXPECT("forward slashes",
           !HostAllowsBackgroundThreads(L"C:/CE/cheatengine-x86_64.exe"));
    EXPECT("mixed separators, last one wins",
           !HostAllowsBackgroundThreads(L"C:\\Tools/CE\\cheatengine-x86_64.exe"));

    // Allowed for anything else — the ONLY host we refuse is CE.
    EXPECT("a real game",
           HostAllowsBackgroundThreads(
               L"D:\\Steam\\steamapps\\common\\DQ7R\\DQ7R-Win64-Shipping.exe"));
    // The directory may say Cheat Engine while the executable does not: only the leaf counts.
    EXPECT("CE in the DIRECTORY name, game as the leaf",
           HostAllowsBackgroundThreads(L"C:\\Cheat Engine 7.7\\SomeGame.exe"));
    EXPECT("substring is not enough",
           HostAllowsBackgroundThreads(L"C:\\Games\\MyCheatEngineClone.exe"));

    // FAILS OPEN. An unreadable host path must not silently disable the DLL for every
    // game; a non-CE host keeps its background threads.
    EXPECT("empty path fails open", HostAllowsBackgroundThreads(L""));
    EXPECT("null path fails open",  HostAllowsBackgroundThreads(nullptr));
}

// [LW-CONTAINER-VIEW-CLASSNAME-ACTIONS] A PIPE dialog stays open across FIREs, holding the instance address it opened
// with, and invoke_function finds the function by NAME on the class read at that address NOW. A slot freed and reused
// by another class meanwhile would run that class's same-named function. So the dialog sends the class its function
// list was read from, and the DLL refuses when the object there is of another class.
static void Test_Renge_InvokeTargetIsExpected() {
    std::printf("Test_Renge_InvokeTargetIsExpected\n");
    EXPECT("the same class: invoked",                   Renge::InvokeTargetIsExpected(0xC100, 0xC100));
    EXPECT("another class at the address: REFUSED",     !Renge::InvokeTargetIsExpected(0xC100, 0xC300));
    EXPECT("no expectation (every older caller): invoked, as before",
           Renge::InvokeTargetIsExpected(0, 0xC300));

    // The refusal's text. The DLL knows only that the class pointer at the address changed: the slot may hold another
    // object or none, so the text names no "class it is now". And re-opening the dialog from a view that was not walked
    // again sends the same address and class, so the remedy is to look the object up again (in the Live Walker, Refresh).
    const std::string text = Renge::InvokeTargetRefusalText("0x21717BB9A00", "BP_Enemy_C");
    EXPECT("refusal: keeps the prefix callers match",        text.rfind("Not invoked: the object at 0x21717BB9A00", 0) == 0);
    EXPECT("refusal: names the class it was opened on",      text.find("BP_Enemy_C") != std::string::npos);
    EXPECT("refusal: claims no class the slot has now",      text.find("is now") == std::string::npos);
    EXPECT("refusal: says to look it up again (Refresh)",    text.find("Refresh") != std::string::npos);
    const std::string unnamed = Renge::InvokeTargetRefusalText("0x1000", "");
    EXPECT("refusal: an unreadable expected name leaves no blank", unnamed.find("the  ") == std::string::npos
                                                                && unnamed.find(" ()") == std::string::npos);
}

// [INVOKE-NONSTATIC-ON-CDO] A user-facing invoke WARNS -- never refuses -- when a function that is not static runs on a
// template (a class-default object or one of its default subobjects). A static function there is the normal case
// (a function library), and a live object is never a template.
static void Test_Mimic_WarnNonStaticOnTemplate() {
    std::printf("Test_Mimic_WarnNonStaticOnTemplate\n");
    using namespace Mimic;
    EXPECT("NONSTATIC-CDO: a native, non-static function on a template warns",
           WarnNonStaticOnTemplate(true, true, FUNC_FLAG_NATIVE));
    EXPECT("NONSTATIC-CDO: a Blueprint (no flags) function on a template warns", WarnNonStaticOnTemplate(true, true, 0));
    EXPECT("NONSTATIC-CDO: an object that is not a UFunction warns -- static-ness unknown",
           WarnNonStaticOnTemplate(true, false, FUNC_FLAG_STATIC));
    EXPECT("NONSTATIC-CDO control: a static function on a template (KismetSystemLibrary) does not warn",
           !WarnNonStaticOnTemplate(true, true, FUNC_FLAG_NATIVE | FUNC_FLAG_STATIC)
           && !WarnNonStaticOnTemplate(true, true, FUNC_FLAG_STATIC));
    EXPECT("NONSTATIC-CDO control: a live object never warns",
           !WarnNonStaticOnTemplate(false, true, 0) && !WarnNonStaticOnTemplate(false, false, 0));
    EXPECT("NONSTATIC-CDO control: the mailbox bit is not the one an older DLL leaves behind",
           static_cast<uint32_t>(INV_OUT_NONSTATIC_ON_TEMPLATE) == 0x2u && MAILBOX_CONTRACT_INVOKE_OUT == 7);
    EXPECT("NONSTATIC-CDO: the template kinds' pipe names",
           std::string(Aura::TemplateKindWire(Aura::TemplateKind::ClassDefault)) == "class_default"
           && std::string(Aura::TemplateKindWire(Aura::TemplateKind::Template)) == "template");
    EXPECT("NONSTATIC-CDO control: a live object's name is empty",
           std::string(Aura::TemplateKindWire(Aura::TemplateKind::None)).empty());
    static_assert(!WarnNonStaticOnTemplate(false, true, 0), "WarnNonStaticOnTemplate must be constexpr-evaluable");
}

// [DEBUGCAM-FORCEON-CDO] A Debug Camera Force whose CheatManager is a template (its class default object: none is
// live) sends no ToggleDebugCamera there. ON is refused with its own code; OFF goes straight to the swap-back.
static void Test_Mimic_DebugCameraForceStep() {
    std::printf("Test_Mimic_DebugCameraForceStep\n");
    using namespace Mimic;
    EXPECT("DBGCAM-CDO: an ON whose CheatManager is a template is refused",
           DebugCameraForceStep(true, true) == DbgCamForceStep::RefuseNoLiveCheatManager);
    EXPECT("DBGCAM-CDO: an OFF there sends no toggle, only the swap-back",
           DebugCameraForceStep(false, true) == DbgCamForceStep::SwapBackOnly);
    EXPECT("DBGCAM-CDO control: a live CheatManager toggles both ways",
           DebugCameraForceStep(true, false) == DbgCamForceStep::Toggle
           && DebugCameraForceStep(false, false) == DbgCamForceStep::Toggle);
    EXPECT("DBGCAM-CDO: the refusal's code is its own", DBGCAM_ERR_NO_LIVE_CHEATMANAGER == -17
           && DBGCAM_ERR_NO_LIVE_CHEATMANAGER != -1
           && DBGCAM_ERR_NO_LIVE_CHEATMANAGER != Stark::kInvokeTimedOutStillQueued
           && DBGCAM_ERR_NO_LIVE_CHEATMANAGER != Stark::kToggleBlockedByQueued
           && (DBGCAM_ERR_NO_LIVE_CHEATMANAGER < MB_ERR_INVOKE_NOT_OWNED || DBGCAM_ERR_NO_LIVE_CHEATMANAGER > MB_ERR_INVOKE_UNRESOLVED)
           && DBGCAM_ERR_NO_LIVE_CHEATMANAGER != Wirbel::TP_ERR_PARENT_RELATIVE);
    static_assert(DebugCameraForceStep(true, false) == DbgCamForceStep::Toggle,
                  "DebugCameraForceStep must be constexpr-evaluable");
}

// [FINDINSTANCE-SUBSTRING-USERFACING] invoke_function names the object a class name resolved to, and a cut-short
// lookup is never reported as an absent class. The UI's Self-Test matches the two openings, so they are pinned too.
static void Test_UserPick_WireAndTexts() {
    std::printf("Test_UserPick_WireAndTexts\n");
    EXPECT("USERPICK wire: live",                 std::string(Aura::UserPickWire(Aura::UserPick::Live)) == "live");
    EXPECT("USERPICK wire: debug_camera_owned",
           std::string(Aura::UserPickWire(Aura::UserPick::DebugCameraOwned)) == "debug_camera_owned");
    EXPECT("USERPICK wire: class_default",
           std::string(Aura::UserPickWire(Aura::UserPick::ClassDefault)) == "class_default");
    EXPECT("USERPICK wire: partial_name",         std::string(Aura::UserPickWire(Aura::UserPick::PartialLive)) == "partial_name");
    EXPECT("USERPICK wire: partial_name_default",
           std::string(Aura::UserPickWire(Aura::UserPick::PartialDefault)) == "partial_name_default");
    EXPECT("USERPICK wire control: None and Cancelled never reach a reply",
           std::string(Aura::UserPickWire(Aura::UserPick::None)).empty()
           && std::string(Aura::UserPickWire(Aura::UserPick::Cancelled)).empty());
    EXPECT("USERPICK wire control: the address pick is the pipe's own word", std::string(Renge::INVOKE_PICK_ADDRESS) == "address");

    EXPECT("USERPICK text control: not-found keeps the opening Self-Test matches",
           Renge::InstanceNotFoundText("Foo") == "No instance found for class: Foo");
    const std::string cut = Renge::InstanceLookupCancelledText("Foo");
    EXPECT("USERPICK text: a cut-short lookup is not reported as an absent class",
           cut.find("No instance found") == std::string::npos && cut.find("Foo") != std::string::npos);
    const std::string nf = Renge::FunctionNotFoundText("God", "AbilitySystemCheatManagerExtension_0",
                                                       "AbilitySystemCheatManagerExtension");
    EXPECT("USERPICK text control: function-not-found keeps the opening Self-Test matches",
           nf.rfind("Function not found: God", 0) == 0);
    EXPECT("USERPICK text: function-not-found names the object and the class it looked on",
           nf.find("AbilitySystemCheatManagerExtension_0") != std::string::npos
           && nf.find("(class AbilitySystemCheatManagerExtension)") != std::string::npos);
}

// TryHexToBytes can fail, so write_mem can report a bad pattern.
static void Test_Renge_TryHexToBytes() {
    std::printf("Test_Renge_TryHexToBytes\n");
    std::vector<uint8_t> out;

    EXPECT("plain hex parses", Renge::TryHexToBytes("DEADBEEF", out));
    EXPECT("plain hex length", out.size() == 4);
    EXPECT("plain hex bytes",
           out.size() == 4 && out[0] == 0xDE && out[1] == 0xAD &&
           out[2] == 0xBE && out[3] == 0xEF);

    EXPECT("lowercase parses", Renge::TryHexToBytes("deadbeef", out));
    EXPECT("lowercase bytes", out.size() == 4 && out[0] == 0xDE && out[3] == 0xEF);

    // A spaced string. A strtoul parse turns every non-hex char into 0x00, so this would
    // be WRITTEN INTO THE GAME as {DE,0A,0D,BE,0E} and answered ok:true.
    out.assign(1, 0xAA);
    EXPECT("spaced hex is REJECTED (not silently mangled)",
           !Renge::TryHexToBytes("DE AD BE EF", out));
    EXPECT("rejected input leaves out untouched", out.size() == 1 && out[0] == 0xAA);

    EXPECT("odd length rejected",     !Renge::TryHexToBytes("ABC", out));
    EXPECT("0x prefix rejected",      !Renge::TryHexToBytes("0xAB", out));
    EXPECT("non-hex letter rejected", !Renge::TryHexToBytes("ZZ", out));
    EXPECT("empty rejected",          !Renge::TryHexToBytes("", out));
}

// [LW-SUBSYSTEM-COLLECTION] walk_instance's origin keys: each sent only when true, and the two independent -- a
// synthetic row is not a guessed one, which the UI would refuse to navigate.
static void Test_Renge_PutFieldOrigin() {
    std::printf("Test_Renge_PutFieldOrigin\n");
    const auto put = [](bool guessed, bool synthetic) {
        nlohmann::json f;
        f["name"] = "x";
        Renge::PutFieldOrigin(f, guessed, synthetic);
        return f;
    };
    const auto reflected = put(false, false);
    EXPECT("origin: a reflected row carries neither key",
           !reflected.contains("guessed") && !reflected.contains("synthetic") && reflected.size() == 1);
    const auto synthetic = put(false, true);
    EXPECT("origin: a synthetic row says so", synthetic.value("synthetic", false) == true);
    EXPECT("origin: and is not guessed", !synthetic.contains("guessed"));
    const auto guessed = put(true, false);
    EXPECT("origin: control -- a guessed row says so, and is not synthetic",
           guessed.value("guessed", false) == true && !guessed.contains("synthetic"));
}

// The response/event envelope must survive its payload.
//
// Splicing the handler payload on with nlohmann's merge_patch (RFC 7386) is wrong for an
// envelope in two ways, neither of which any call site means: a NULL value in the patch
// DELETES the key rather than setting it, and a NON-OBJECT patch replaces the whole target
// — which would drop "id"/"ok" outright. Assignment has neither.
//
// The negative control is the merge_patch line itself: put it back in ApplyPayload and
// the null case loses "value" while the non-object case loses "id" AND "ok".
//
// MakeResponse itself is not called here — it reads Stark::IsGameThreadResponsive, whose
// definition lives in Stark.cpp and is not linked into this target. ApplyPayload is the
// piece that decides, so it is the piece pinned (working-lessons §2.3: put the rule in a
// header and the header IS testable).
static void Test_Renge_ApplyPayloadKeepsEnvelope() {
    std::printf("Test_Renge_ApplyPayloadKeepsEnvelope\n");

    auto envelope = [] {
        nlohmann::json e;
        e["id"] = 7;
        e["ok"] = true;
        e["game_thread_stalled"] = false;
        return e;
    };

    // 1. Ordinary payload: every envelope key survives, every payload key lands.
    {
        nlohmann::json res = envelope();
        nlohmann::json data;
        data["total"] = 42;
        data["name"]  = "Actor";
        Renge::ApplyPayload(res, std::move(data));
        EXPECT("plain payload keeps id",      res.contains("id") && res["id"] == 7);
        EXPECT("plain payload keeps ok",      res.contains("ok") && res["ok"] == true);
        EXPECT("plain payload keeps stalled", res.contains("game_thread_stalled"));
        EXPECT("plain payload adds total",    res.contains("total") && res["total"] == 42);
        EXPECT_EQ_STR("plain payload adds name", res["name"].get<std::string>(), "Actor");
    }

    // 2. A NULL value must be SET, not delete the key. merge_patch removes it, so a
    //    handler answering {"value": null} would send a response with no "value" at all.
    {
        nlohmann::json res = envelope();
        nlohmann::json data;
        data["value"] = nullptr;
        Renge::ApplyPayload(res, std::move(data));
        EXPECT("null payload value is PRESENT", res.contains("value"));
        EXPECT("null payload value is null",    res.contains("value") && res["value"].is_null());
    }

    // 3. A null that COLLIDES with an envelope key must not delete it. This is the one
    //    that turns a success into an unparseable response on the UI side.
    {
        nlohmann::json res = envelope();
        nlohmann::json data;
        data["ok"] = nullptr;
        Renge::ApplyPayload(res, std::move(data));
        EXPECT("colliding null keeps the key", res.contains("ok"));
        EXPECT("id survives a colliding null", res.contains("id") && res["id"] == 7);
    }

    // 4. A handler that deliberately overrides an envelope key still wins (the
    //    game_thread_stalled contract MakeResponse documents).
    {
        nlohmann::json res = envelope();
        nlohmann::json data;
        data["game_thread_stalled"] = true;
        Renge::ApplyPayload(res, std::move(data));
        EXPECT("handler override wins", res["game_thread_stalled"] == true);
    }

    // 5. A non-object payload cannot destroy the envelope. merge_patch REPLACES the
    //    target with it, i.e. "id" and "ok" would simply cease to exist.
    {
        nlohmann::json res = envelope();
        nlohmann::json arr = nlohmann::json::array({1, 2, 3});
        Renge::ApplyPayload(res, std::move(arr));
        EXPECT("non-object payload leaves an object", res.is_object());
        EXPECT("non-object payload keeps id", res.contains("id") && res["id"] == 7);
        EXPECT("non-object payload keeps ok", res.contains("ok") && res["ok"] == true);
    }

    // 6. Nested objects are REPLACED, not recursively merged. merge_patch would have
    //    kept `a` from the envelope's stale sub-object and produced a hybrid neither
    //    side wrote.
    {
        nlohmann::json res = envelope();
        res["inner"] = nlohmann::json{{"a", 1}};
        nlohmann::json data;
        data["inner"] = nlohmann::json{{"b", 2}};
        Renge::ApplyPayload(res, std::move(data));
        EXPECT("nested object replaced, not merged",
               res["inner"].is_object() && !res["inner"].contains("a")
               && res["inner"].contains("b"));
    }

    // 7. The rvalue overload actually MOVES: the source array is left empty rather than
    //    deep-copied. This is the half that matters for cost: a copy would duplicate
    //    8192-object snapshot chunks inside the game process's heap.
    {
        nlohmann::json res = envelope();
        nlohmann::json data;
        data["objects"] = nlohmann::json::array({1, 2, 3, 4});
        Renge::ApplyPayload(res, std::move(data));
        EXPECT("payload landed", res["objects"].size() == 4);
        // Deliberately NOT `is_array() && empty()`: a moved-from nlohmann value is left
        // as `null`, not as an empty array of its old type. Asserting "no longer holds
        // the four elements" detects the copy either way without pinning nlohmann's
        // moved-from representation — asserting the representation would fail against
        // a working move.
        EXPECT("payload was moved out of, not copied",
               !data["objects"].is_array() || data["objects"].empty());
    }
}

// The three ENVELOPE BUILDERS themselves.
//
// Everything in Renge.h is `inline`, but that does not make MakeResponse linkable here:
// it calls `Stark::IsGameThreadResponsive`, which is DECLARED in Stark.h but DEFINED in
// Stark.cpp, which this target does not compile. `inline` makes the builder itself
// linkable; it does nothing for what the builder calls. MakeError and MakeEvent touch
// nothing of Stark's.
//
// The one dependency is supplied below rather than by adding Stark.cpp to the target,
// which would drag in MinHook and the Win32 hook machinery for a JSON test. The stub is
// safe against drift in the way that matters: it has to match the declaration in Stark.h
// that Renge.h already pulls in, so a signature change is a compile error here, not a
// silently diverging fixture. It returns a FIXED value, which is why the assertions
// below pin the presence and type of `game_thread_stalled` and only assert its value in
// the one case that is about precedence rather than about liveness.
namespace Stark {
// Settable, because the envelope's shape DEPENDS on the verdict: an Unknown
// liveness omits the key entirely rather than defaulting it to false.
// (STALLDEFAULT-2026-08-26)
GameThreadLiveness g_testLiveness = GameThreadLiveness::Responsive;
GameThreadLiveness GetGameThreadLiveness(int32_t /*thresholdMs*/) { return g_testLiveness; }
}   // namespace Stark

static void Test_Dunste_ShouldCommitCollision() {
    // InvokeSetCollision must not discard UE5_CallProcessEventEx's int32_t and return "the
    // setter was FOUND" -- a caller reads that as "collision CHANGED". The answer is a
    // TRI-state, and this rule is the load-bearing half of it: which outcomes may the
    // caller commit s_state.collisionOff from.
    using CA = Dunste::CollisionApply;

    EXPECT("D1: an APPLIED invoke commits", Dunste::ShouldCommitCollision(CA::Applied));

    // The absent-setter half, and it must survive: a pawn class with no
    // SetActorEnableCollision is PERMANENT, so retrying cannot conjure a setter and the
    // caller must commit to stop re-emitting every tick. Collapsing this into "failure"
    // would have the caller re-emit the call every tick.
    EXPECT("D1: an ABSENT setter still commits (B8 -- retrying cannot conjure one)",
           Dunste::ShouldCommitCollision(CA::Absent));

    // The refused half. The dispatcher refused (-8 off-game-thread while the PE hook is down,
    // -3 no usable PE offset -- and, under [W3-DUNSTE-QUEUED], NOT -5, which stays queued
    // and lands; see below): NOTHING reached the game, so committing records a disable
    // that never happened -- and on the restore path it wipes the record that keeps a
    // ghosted pawn tracked.
    EXPECT("D1 *: a REFUSED invoke does NOT commit",
           !Dunste::ShouldCommitCollision(CA::Refused));

    // [W3-DUNSTE-QUEUED] -5 is the dispatcher's "the game thread did not drain in time" -- and the request STAYS
    // QUEUED and runs later (Frieren.h, Stark.cpp). Filed under Refused, a queued disable would land after the record
    // says collision is ON, with nothing tracking it: the pawn falls through the world once Fly is off.
    EXPECT("DUNSTE-QUEUED *: a -5 timeout is QUEUED, not refused",
           Dunste::CollisionApplyFromRc(-5) == CA::Queued);
    EXPECT("DUNSTE-QUEUED *: ...and a queued request commits the record (the next toggle emits the undo)",
           Dunste::ShouldCommitCollision(Dunste::CollisionApplyFromRc(-5)));
    EXPECT("DUNSTE-QUEUED control: rc 0 is Applied", Dunste::CollisionApplyFromRc(0) == CA::Applied);
    for (int32_t rc : { -8, -7, -3, -2, -4 })
        EXPECT("DUNSTE-QUEUED control: -8 / -7 / -3 / -2 / -4 stay Refused (nothing was queued)",
               Dunste::CollisionApplyFromRc(rc) == CA::Refused);

    // [SHUTDOWN-SEETHRU-WAIT] A shutdown cuts a queued invoke's wait on a stalled game thread and then Stark::Shutdown
    // answers the request without running it. A Queued RESTORE then must not clear the record, or the pawn stays
    // ghosted with nothing tracking it.
    EXPECT("CUT ⭐: a restore that came back Queued during a shutdown keeps its record",
           !Dunste::ShouldCommitCollision(CA::Queued, /*restoring*/ true, /*shutdown*/ true));
    EXPECT("CUT: a disable that came back Queued during a shutdown commits (an over-reported OFF is undone harmlessly)",
           Dunste::ShouldCommitCollision(CA::Queued, false, true));
    EXPECT("CUT: a Queued restore with no shutdown commits ([W3-DUNSTE-QUEUED] unchanged: it will run)",
           Dunste::ShouldCommitCollision(CA::Queued, true, false));
    EXPECT("CUT: Applied and Absent commit during a shutdown", Dunste::ShouldCommitCollision(CA::Applied, true, true)
           && Dunste::ShouldCommitCollision(CA::Absent, true, true));
    EXPECT("CUT: Refused never commits", !Dunste::ShouldCommitCollision(CA::Refused, true, false)
           && !Dunste::ShouldCommitCollision(CA::Refused, false, true));
}

static void Test_Aura_DescribeSparseDelegateState() {
    // A sparse delegate whose bIsBound byte READ 1, whose InvocationList header then
    // faulted, must not render "(0 bindings, sparse)" — that is positive evidence the
    // delegate WAS bound, printed as the opposite. A walker that clamps an
    // unreadable/implausible Num to 0 leaves the renderer unable to tell that from a
    // genuine zero. bIsBound == 1 is implied here: Ubel only calls this after rejecting
    // the unbound case.
    Aura::SparseDelegateResult sr;
    sr.resolved = sr.ownerFound = sr.nameFound = true;

    sr.listRead = false;                       // the header faulted
    EXPECT("D4: an unreadable invocation list says so",
           Aura::DescribeSparseDelegateState(sr, 0)
               == "(sparse, bound — invocation list unreadable)");

    // ⭐ THE CONTROL. A delegate that IS bound and whose list was READ and is genuinely
    // empty must still say "(0 bindings, sparse)" — otherwise one wrong answer would be
    // swapped for another.
    sr.listRead = true;
    sr.listNum  = 0;
    EXPECT("D4 control: a READ, genuinely-empty list still says 0 bindings",
           Aura::DescribeSparseDelegateState(sr, 0) == "(0 bindings, sparse)");

    // Read a positive Num but resolved none of them: neither "0 bindings" nor a list.
    sr.listNum = 3;
    EXPECT("D4: Num read but no binding resolvable is named, not reported as zero",
           Aura::DescribeSparseDelegateState(sr, 0) == "(3 sparse bindings, none readable)");
    sr.listNum = 1;
    EXPECT("D4: singular", Aura::DescribeSparseDelegateState(sr, 0)
               == "(1 sparse binding, none readable)");

    // Populated: the caller renders it, so the helper must stand aside.
    sr.listNum = 3;
    EXPECT("D4: the populated case is left to the caller",
           Aura::DescribeSparseDelegateState(sr, 2).empty());
}

static void Test_Ubel_DescribeUnreadableField() {
    // ⛔ THE OFFSET MUST BE HEX, AND THIS TEST IS THE ONLY THING THAT SAYS SO.
    // `"+0x" + std::to_string(fi.Offset)` puts DECIMAL digits behind a hex prefix, so a
    // field at 0xFF8 would be announced as "+0x4088". The refusal exists to stop the walker
    // making an unbacked claim about an ADDRESS -- stating the wrong one inside it is the
    // same class of defect it was written to remove. The assertion names the offset the
    // field is actually at; a test that grepped for "unreadable" would stay green.
    // Centralised here, and pinned here, so the call sites cannot drift apart.
    using Ubel::DescribeUnreadableField;

    // ⭐ THE ONE THIS EXISTS FOR: 0xFF8 == 4088 decimal, and the two must not be confused.
    EXPECT("unreadable: the offset is rendered in HEX, not decimal",
           DescribeUnreadableField("interface", 0xFF8)
               == "(interface — unreadable at +0xFF8, not read)");
    EXPECT("unreadable: ...and 4088 decimal is exactly what a %d would have printed",
           DescribeUnreadableField("interface", 0xFF8).find("4088") == std::string::npos);

    // The kind is named, because three handlers share this string and a user reading a row
    // needs to know which one refused.
    EXPECT("unreadable: the kind is carried through",
           DescribeUnreadableField("enum", 0x10) == "(enum — unreadable at +0x10, not read)");
    EXPECT("unreadable: byte enum",
           DescribeUnreadableField("byte enum", 0x1000)
               == "(byte enum — unreadable at +0x1000, not read)");

    // Offset 0 is a real field offset, not a missing one -- it must still be stated.
    EXPECT("unreadable: offset 0 is printed, not elided",
           DescribeUnreadableField("optional", 0)
               == "(optional — unreadable at +0x0, not read)");

    // ⚠ Every caller tests for this substring; keep them agreeing on it.
    EXPECT("unreadable: the word every caller greps for is present",
           DescribeUnreadableField("optional", 0x24).find("unreadable") != std::string::npos);
}

static void Test_Ubel_DescribeScriptDelegate() {
    // ⛔ "(stale)" IS AN AFFIRMATIVE CLAIM -- a target WAS bound and has since been collected.
    // An UNTOUCHED FScriptDelegate must not make it. A site that tests `!funcName.empty()`
    // does, because an untouched slot has FunctionName == NAME_None and Ubel::ReadFName
    // resolves index 0 to the STRING "None": on the Arr_Delegates fixture, element [0] of
    // ReadDelegateArrayElements would render "(stale)::None" for a slot nothing has ever
    // touched.
    using Ubel::DescribeScriptDelegate;

    // ⭐ THE ONE THIS EXISTS FOR.
    EXPECT("stale: an untouched slot is UNBOUND, not stale",
           DescribeScriptDelegate(false, "", 0, 0, "None") == "(unbound)");
    EXPECT("stale: an empty FunctionName is the same case",
           DescribeScriptDelegate(false, "", 0, 0, "") == "(unbound)");
    // [R7-B-02] UE4 / 5.0 FWeakObjectPtr::Reset() writes {INDEX_NONE, 0}, and TScriptDelegate() / Unbind() go
    // through it: every never-bound C++ delegate on those engines holds {-1, 0} + NAME_None. Serial 0 is null.
    EXPECT("R7-B-02: a UE4 / 5.0 reset delegate {INDEX_NONE, 0} is unbound",
           DescribeScriptDelegate(false, "", -1, 0, "None") == "(unbound)");
    EXPECT("R7-B-02: any index with serial 0 is null, so unbound",
           DescribeScriptDelegate(false, "", 5, 0, "None") == "(unbound)");

    // ⭐ THE CONTROL. A genuinely stale binding must STILL say so -- the rule narrows the
    // state, it must not simply delete it.
    EXPECT("stale control: a real name with no live target is still stale",
           DescribeScriptDelegate(false, "", 5, 7, "OnFire") == "(stale)::OnFire");
    EXPECT("stale control: an object index with no name is still stale",
           DescribeScriptDelegate(false, "", 5, 7, "None") == "(stale)");

    // The ordinary bound case, and the reason hasTarget is separate from targetName: a
    // resolved object whose NAME could not be read is not stale.
    EXPECT("stale: a live binding names its target",
           DescribeScriptDelegate(true, "Actor_0", 3, 9, "OnPing") == "Actor_0::OnPing");
    EXPECT("stale: a live target with an unreadable name renders ?, not stale",
           DescribeScriptDelegate(true, "", 3, 9, "OnPing") == "?::OnPing");

    // ⚠ A serial with no index is SOMETHING, so it does not qualify as never-touched.
    EXPECT("stale: serial set without an index is not called unbound",
           DescribeScriptDelegate(false, "", 0, 7, "None") == "(stale)");

    // The preview builder skips nameless bindings, and must agree on what "named" means.
    EXPECT("named: a bound binding is named",
           Ubel::IsNamedDelegateBinding("Actor_0::OnPing"));
    EXPECT("named: a stale-with-name binding is named",
           Ubel::IsNamedDelegateBinding("(stale)::OnFire"));
    EXPECT("named: (unbound) is not", !Ubel::IsNamedDelegateBinding("(unbound)"));
    EXPECT("named: a nameless (stale) is not", !Ubel::IsNamedDelegateBinding("(stale)"));
}

static void Test_Delegate_AccessDetectorPad() {
    // UE 5.3+ gives TScriptDelegate and TMulticastScriptDelegate a
    // TDelegateAccessHandlerBase base class. With DO_CHECK on (Development/Debug/DebugGame)
    // it holds one std::atomic<uint64>, so every delegate payload starts 8 bytes late; with
    // DO_CHECK off the base is empty and EBO applies. On a UE 5.4 Development build the
    // bound OnActorHit reads {State=0, Data=0x1D5F5BF5C40, Num=1, Max=4} at
    // +0/+8/+0x10/+0x14, and reading Num at an unpadded +8 returns 0xF5BF5C40 -- the LOW
    // HALF OF DATA.
    //
    // ⚠ Shipped titles are mostly Shipping builds, i.e. the pad-free side, so a game rarely
    // goes red on this.
    constexpr int32_t kMcd = 16;              // sizeof(FMulticastScriptDelegate), unpadded
    // sizeof(FScriptDelegate) unpadded with an 8-byte FName. A literal, not 8 + SizeofFName(): with a 12- or 4-byte
    // FName "+ 8" is not the padded size ([DELEGATE-PAD-ALIGN]), so global FName state left by another test would turn
    // this into a check of a size no build has.
    constexpr int32_t kSd = 16;

    EXPECT("pad: Shipping FMulticastScriptDelegate (16) -> 0",
           DynOff::DelegatePadFromElementSize(kMcd, kMcd) == 0);
    EXPECT("pad: Development FMulticastScriptDelegate (24) -> 8",
           DynOff::DelegatePadFromElementSize(kMcd + 8, kMcd) == 8);
    EXPECT("pad: Shipping standalone FScriptDelegate -> 0",
           DynOff::DelegatePadFromElementSize(kSd, kSd) == 0);
    EXPECT("pad: Development standalone FScriptDelegate -> 8",
           DynOff::DelegatePadFromElementSize(kSd + 8, kSd) == 8);

    // ⭐ THE CONTROL THAT MATTERS. Anything else must be REFUSED, not rounded to the nearer
    // candidate. `ReadMulticastDelegateArrayElements` reads the engine's own ElementSize
    // rather than a hardcoded 16, and that only helps if an unrecognised size makes the
    // reader say so instead of picking a stride. A wrong stride
    // does not fail loudly -- it publishes confident "(N bindings)" strings read from the
    // middle of the previous element.
    EXPECT("pad: an unrecognised ElementSize is refused, not rounded",
           DynOff::DelegatePadFromElementSize(20, kMcd) < 0);
    EXPECT("pad: 4 bytes short is refused", DynOff::DelegatePadFromElementSize(12, kMcd) < 0);
    EXPECT("pad: double the pad is refused", DynOff::DelegatePadFromElementSize(32, kMcd) < 0);
    EXPECT("pad: garbage ElementSize is refused",
           DynOff::DelegatePadFromElementSize(1073742336, kMcd) < 0);
    EXPECT("pad: a zero baseSize cannot derive anything",
           DynOff::DelegatePadFromElementSize(16, 0) < 0);

    // [DELEGATE-PAD-ALIGN] The detector is a std::atomic<uint64>, so the padded struct is 8-aligned and its size
    // rounds UP to 8. A base that is not a multiple of 8 -- a 12-byte (case-preserving) or a 4-byte
    // (UE_FNAME_OUTLINE_NUMBER) FName after the 8-byte weak pair -- is therefore not padded by exactly 8. The UE 5.4
    // editor's own PDB gives TScriptDelegate<FNotThreadSafeDelegateMode> 0x20 with a 12-byte FName.
    EXPECT("pad: a case-preserving checked FScriptDelegate (8 + 12, + detector, 8-aligned) is 32 -> 8",
           DynOff::DelegatePadFromElementSize(32, 20) == 8);
    EXPECT("pad: ...and 28, base + 8 unaligned, is no build's size", DynOff::DelegatePadFromElementSize(28, 20) < 0);
    EXPECT("pad: a case-preserving Shipping FScriptDelegate (alignof 4) is 20 -> 0",
           DynOff::DelegatePadFromElementSize(20, 20) == 0);
    EXPECT("pad: a 4-byte-FName checked FScriptDelegate (8 + 4, + detector, 8-aligned) is 24 -> 8",
           DynOff::DelegatePadFromElementSize(24, 12) == 8);
    EXPECT("pad: ...and 20 is no build's size", DynOff::DelegatePadFromElementSize(20, 12) < 0);
    EXPECT("pad: a 4-byte-FName Shipping FScriptDelegate is 12 -> 0", DynOff::DelegatePadFromElementSize(12, 12) == 0);
}

static void Test_Delegate_Hex() {
    // [D4B-DELEGATEPAD-2026-09-09] A delegate row names the value's own address and size, so its hex holds all of those
    // bytes -- the detector included, set off by a space -- rather than only the payload 8 bytes in. The bytes are a
    // bound OnActorHit on a Development build: {State=0, Data=0x1D5F5BF5C40, Num=1, Max=4}.
    const uint8_t mcd[24] = { 0, 0, 0, 0, 0, 0, 0, 0,
                              0x40, 0x5C, 0xBF, 0xF5, 0xD5, 0x01, 0x00, 0x00,
                              0x01, 0, 0, 0, 0x04, 0, 0, 0 };
    EXPECT_EQ_STR("hex: a checked multicast shows its detector, then its TArray header",
                  DynOff::DelegateHex(mcd, 24, 8), "0000000000000000 405CBFF5D50100000100000004000000");
    EXPECT_EQ_STR("hex: an unread checked value keeps the same shape in '?'",
                  DynOff::DelegateHex(nullptr, 24, 8), "???????????????? ????????????????????????????????");
    // A case-preserving checked FScriptDelegate: detector, weak pair, 12-byte FName, then 4 bytes of alignment tail.
    uint8_t sd[32] = {};
    sd[0] = 0xAA; sd[31] = 0xBB;
    const std::string sdHex = DynOff::DelegateHex(sd, 32, 8);
    EXPECT("hex: a padded 32-byte element shows all 32 bytes and one space", sdHex.size() == 65);
    EXPECT("hex: ...opening on the detector's first byte", sdHex.compare(0, 2, "AA") == 0);
    EXPECT("hex: ...and closing on the alignment tail's last", sdHex.size() == 65 && sdHex.compare(63, 2, "BB") == 0);
    // ⭐ The control: a Shipping value has no detector, so its hex is the bare header.
    EXPECT_EQ_STR("hex control: a Shipping multicast is its 16-byte header, no space",
                  DynOff::DelegateHex(mcd + 8, 16, 0), "405CBFF5D50100000100000004000000");
    EXPECT_EQ_STR("hex control: an unread Shipping value is 32 '?'",
                  DynOff::DelegateHex(nullptr, 16, 0), "????????????????????????????????");
    EXPECT_EQ_STR("hex: no size, no hex", DynOff::DelegateHex(mcd, 0, 0), "");
}

static void Test_Aura_IsBoundInvocationListHeader() {
    // The predicate that lets the SPARSE path derive the pad it has no ElementSize for: a
    // MulticastSparseDelegateProperty's ElementSize is sizeof(FSparseDelegate) == 1 and says
    // nothing about the delegate. Both candidate offsets are tested against invariants that
    // hold regardless of which is right.
    const uintptr_t kGood = 0x1D5F5BF5C40;   // the real Data measured on the fixture

    EXPECT("inv: the measured live header {Data, Num=1, Max=4} is coherent",
           Aura::IsBoundInvocationListHeader(kGood, 1, 4));

    // ⭐ WHY num >= 1 IS A REQUIREMENT AND NOT A NICETY. Reaching this predicate means the
    // delegate's FName was FOUND in FSparseDelegateStorage, and UE erases that entry the
    // instant the delegate empties -- every remover in SparseDelegate.cpp calls
    // DelegateMap->Remove(DelegateName) as soon as IsBound() reads false. A located entry
    // therefore HAS a subscriber, which is exactly what makes an all-zero reading (the
    // access detector, read as if it were Data) rejectable.
    EXPECT("inv: Num=0 is rejected -- a located sparse entry always has a subscriber",
           !Aura::IsBoundInvocationListHeader(kGood, 0, 4));

    // The checked-build failure, read at the OLD offset: Data lands on the zeroed detector.
    EXPECT("inv: pad=0 on a checked build reads the zeroed detector as Data -> rejected",
           !Aura::IsBoundInvocationListHeader(0, 1, 4));

    // The other direction: pad=8 on a SHIPPING build reads {Num,Max} packed as a pointer.
    // 0x0000000400000001 is ~17 GB and can pass a bare range check, so this one is caught
    // downstream by the element-0 FName read in LocateInvocationList, not here -- the point
    // of the assertion is to record WHICH check is load-bearing for that direction.
    EXPECT("inv: the reversed-direction misread is NOT caught by this predicate alone",
           Aura::IsBoundInvocationListHeader(0x0000000400000001ULL, 1, 4));

    EXPECT("inv: Max < Num is not a TArray", !Aura::IsBoundInvocationListHeader(kGood, 8, 4));
    EXPECT("inv: a negative Num is rejected", !Aura::IsBoundInvocationListHeader(kGood, -1, 4));
    EXPECT("inv: Num past the plausibility ceiling is rejected",
           !Aura::IsBoundInvocationListHeader(
               kGood, Aura::kMaxPlausibleInvocationListNum + 1,
               Aura::kMaxPlausibleInvocationListNum + 1));
    EXPECT("inv: exactly at the ceiling is still allowed",
           Aura::IsBoundInvocationListHeader(kGood, Aura::kMaxPlausibleInvocationListNum,
                                             Aura::kMaxPlausibleInvocationListNum));
    EXPECT("inv: a kernel-range Data is rejected",
           !Aura::IsBoundInvocationListHeader(0xFFFF800000000000ULL, 1, 4));
}

static void Test_Stark_ClassifyGameThreadLiveness() {
    using L = Stark::GameThreadLiveness;
    const uint64_t thr = 500, now = 100000;
    auto cl = [&](bool active, uint64_t last, uint64_t inst) {
        return Stark::ClassifyGameThreadLiveness(active, last, inst, now, thr);
    };

    EXPECT("no hook: UNKNOWN, not a healthy default", cl(false, 0, 0) == L::Unknown);
    EXPECT("fired recently: responsive", cl(true, now - 100, now - 5000) == L::Responsive);
    EXPECT("fired, then went quiet past the threshold: stalled",
           cl(true, now - 1000, now - 5000) == L::Stalled);
    EXPECT("never fired, inside the grace window: still UNKNOWN",
           cl(true, 0, now - 100) == L::Unknown);
    // The connected-while-paused case: active, never fired, past grace. Deleting this
    // branch as a "simplification" would remove working detection.
    EXPECT("never fired, past grace: stalled (connected while paused)",
           cl(true, 0, now - 1000) == L::Stalled);
    EXPECT("active with no install stamp: UNKNOWN", cl(true, 0, 0) == L::Unknown);

    // Saturating guards: a clock that appears to go backwards must not underflow into
    // a huge age and read as a stall.
    EXPECT("last == now is responsive", cl(true, now, now - 5000) == L::Responsive);
    EXPECT("exactly the threshold is still responsive",
           cl(true, now - thr, now - 5000) == L::Responsive);
    EXPECT("a fire stamped in the future does not underflow",
           cl(true, now + 10000, now - 5000) == L::Responsive);
}

static void Test_Stark_LivenessPreservesTheGateContract() {
    // The eight in-DLL gates (Dunste noclip, Schlacht see-through, Wirbel) ask "should
    // I attempt a game-thread invoke?", and unknown must keep meaning YES -- the
    // attempt is what installs the hook. This asserts the three-state REPORT leaves the
    // GATE exactly the boolean rule, by re-deriving that rule (`legacy` below) and comparing.
    //
    // A control that the gate did not move, NOT evidence of a defect.
    using L = Stark::GameThreadLiveness;
    const uint64_t thr = 500, now = 100000;
    struct V { bool active; uint64_t last; uint64_t inst; };
    const V vectors[] = {
        {false, 0, 0}, {true, now - 100, now - 5000}, {true, now - 1000, now - 5000},
        {true, 0, now - 100}, {true, 0, now - 1000}, {true, 0, 0},
        {true, now, now}, {true, now - thr, now - 5000}, {true, now + 10000, now},
    };
    auto legacy = [&](const V& v) -> bool {
        if (!v.active) return true;
        if (v.last != 0) return (now > v.last ? now - v.last : 0) <= thr;
        if (v.inst == 0) return true;
        return (now > v.inst ? now - v.inst : 0) <= thr;
    };
    bool allMatch = true;
    for (const V& v : vectors) {
        const L got = Stark::ClassifyGameThreadLiveness(v.active, v.last, v.inst, now, thr);
        if (Stark::IsResponsiveFromLiveness(got) != legacy(v)) allMatch = false;
    }
    EXPECT("the gate predicate is bit-for-bit what it was before the split", allMatch);
}

static void Test_Renge_EnvelopeBuilders() {
    std::printf("Test_Renge_EnvelopeBuilders\n");

    // MakeResponse: id + ok=true + the liveness hint, with no payload at all.
    {
        Stark::g_testLiveness = Stark::GameThreadLiveness::Responsive;
        nlohmann::json res = Renge::MakeResponse(11);
        EXPECT("MakeResponse sets id", res.contains("id") && res["id"] == 11);
        EXPECT("MakeResponse sets ok=true", res.contains("ok") && res["ok"] == true);
        EXPECT("a MEASURED responsive carries the hint as false",
               res.contains("game_thread_stalled") && res["game_thread_stalled"] == false);
        EXPECT("MakeResponse with no payload has exactly the envelope", res.size() == 3);
    }

    // A measured STALL still carries the hint, as true.
    {
        Stark::g_testLiveness = Stark::GameThreadLiveness::Stalled;
        nlohmann::json res = Renge::MakeResponse(11);
        EXPECT("a MEASURED stall carries the hint as true",
               res.contains("game_thread_stalled") && res["game_thread_stalled"] == true);
        EXPECT("...and the envelope is still exactly 3 keys", res.size() == 3);
    }

    // ⭐ UNKNOWN omits the key. This is the assertion that goes RED on
    // `res["game_thread_stalled"] = !IsGameThreadResponsive()`, which reports a
    // healthy game thread nobody has measured. (STALLDEFAULT-2026-08-26)
    {
        Stark::g_testLiveness = Stark::GameThreadLiveness::Unknown;
        nlohmann::json res = Renge::MakeResponse(11);
        EXPECT("an UNMEASURED liveness omits the key entirely",
               !res.contains("game_thread_stalled"));
        EXPECT("...leaving a 2-key envelope", res.size() == 2);

        // Precedence survives the omission: a handler that sets the key itself still
        // wins. Fails if the omission is implemented as a post-hoc erase.
        nlohmann::json data;
        data["game_thread_stalled"] = true;
        nlohmann::json res2 = Renge::MakeResponse(13, std::move(data));
        EXPECT("a handler's own value wins even when Stark cannot tell",
               res2.contains("game_thread_stalled") && res2["game_thread_stalled"] == true);
    }
    Stark::g_testLiveness = Stark::GameThreadLiveness::Responsive;   // restore for the rest

    // A payload splices in WITHOUT displacing any envelope key.
    {
        nlohmann::json data;
        data["total"] = 3;
        data["items"] = nlohmann::json::array({1, 2, 3});
        nlohmann::json res = Renge::MakeResponse(12, std::move(data));
        EXPECT("payload keeps id", res["id"] == 12);
        EXPECT("payload keeps ok", res["ok"] == true);
        EXPECT("payload keeps liveness hint", res.contains("game_thread_stalled"));
        EXPECT("payload lands", res["total"] == 3 && res["items"].size() == 3);
    }

    // The documented precedence: a handler that sets game_thread_stalled itself WINS,
    // because ApplyPayload runs after the envelope is stamped. This is the one envelope
    // key a payload is allowed to overwrite, and the comment on MakeResponse says so.
    {
        nlohmann::json data;
        data["game_thread_stalled"] = true;
        nlohmann::json res = Renge::MakeResponse(13, std::move(data));
        EXPECT("handler's own liveness value wins over the envelope's",
               res["game_thread_stalled"] == true);
    }

    // A non-object payload is refused rather than allowed to replace the envelope.
    {
        nlohmann::json res = Renge::MakeResponse(14, nlohmann::json::array({9}));
        EXPECT("array payload cannot destroy the response envelope",
               res.is_object() && res["id"] == 14 && res["ok"] == true);
    }

    // MakeError: ok=false and an error string, and NO liveness hint — it does not go
    // through MakeResponse, which is easy to "tidy up" into a shared path by accident.
    {
        nlohmann::json err = Renge::MakeError(15, "boom");
        EXPECT("MakeError sets id", err["id"] == 15);
        EXPECT("MakeError sets ok=false", err.contains("ok") && err["ok"] == false);
        EXPECT_EQ_STR("MakeError carries the message", err["error"].get<std::string>(), "boom");
        EXPECT("MakeError is exactly id+ok+error", err.size() == 3);
    }

    // MakeEvent: an "event" key, NO id (the UI routes on the absence of one), and the
    // same payload rule as MakeResponse.
    {
        nlohmann::json evt = Renge::MakeEvent("scan_progress");
        EXPECT_EQ_STR("MakeEvent names the event", evt["event"].get<std::string>(), "scan_progress");
        EXPECT("MakeEvent carries no id — that is how a push is told from a response",
               !evt.contains("id"));

        nlohmann::json data;
        data["pct"] = 40;
        nlohmann::json evt2 = Renge::MakeEvent("scan_progress", std::move(data));
        EXPECT("event payload lands", evt2["pct"] == 40);
        EXPECT_EQ_STR("event key survives its payload",
                      evt2["event"].get<std::string>(), "scan_progress");

        // The envelope-destroying case for events, same as response #4 above.
        nlohmann::json evt3 = Renge::MakeEvent("tick", nlohmann::json::array({1}));
        EXPECT("array payload cannot destroy the event envelope",
               evt3.is_object() && evt3.contains("event"));
    }
}

// The mailbox poller needs immunity from the PER-COMMAND cancel WITHOUT being
// classified a background worker. Those are two questions, and one flag cannot answer
// both; this asserts they are genuinely independent. The second EXPECT in the poller block is the
// negative control for the tempting one-line "fix": calling MarkBackgroundWorker() on
// the poller would satisfy the first assertion and break this one, which is what would
// make UE5_CallProcessEventEx refuse (-8) the user's one-shot CE invokes.
//
// Each role runs on its own thread because the flags are thread_local; the threads are
// joined one at a time, so the shared g_pass/g_fail counters are never raced.
static void Test_Tot_CancelImmunityVsBackgroundWorker() {
    std::printf("Test_Tot_CancelImmunityVsBackgroundWorker\n");

    Tot::ResetPerCommand();
    Tot::ResetShutdown();

    // A fresh thread starts unmarked — the pipe-command case.
    std::thread([] {
        EXPECT("unmarked thread: no cancel pending",   !Tot::Requested());
        EXPECT("unmarked thread: not a bg worker",     !Tot::IsBackgroundWorker());
        Tot::RequestPerCommand();
        EXPECT("unmarked thread HONOURS per-command",   Tot::Requested());
    }).join();
    // g_perCommand stays latched from here on — exactly the state a CE-only session is
    // stuck in after a UI client dies mid-command (nothing clears it without Fern::Start).

    // The Mimic poller: immune to the pipe's cancel, but NOT a background worker.
    std::thread([] {
        Tot::MarkCancelImmune();
        EXPECT("poller IGNORES the latched per-command", !Tot::Requested());
        EXPECT("poller is NOT a background worker",      !Tot::IsBackgroundWorker());
        Tot::RequestShutdown();
        EXPECT("poller still aborts on real shutdown",    Tot::Requested());
        Tot::ResetShutdown();
    }).join();

    // A re-assert worker: unchanged on both axes (MarkBackgroundWorker sets both flags).
    std::thread([] {
        Tot::MarkBackgroundWorker();
        EXPECT("bg worker ignores per-command",  !Tot::Requested());
        EXPECT("bg worker reports as bg worker",  Tot::IsBackgroundWorker());
        Tot::RequestShutdown();
        EXPECT("bg worker aborts on shutdown",    Tot::Requested());
        Tot::ResetShutdown();
    }).join();

    Tot::ResetPerCommand();
    Tot::ResetShutdown();
}

static void Test_Tot_PerConnectionCancelAndContextPropagation() {
    std::printf("Test_Tot_PerConnectionCancelAndContextPropagation\n");

    Tot::ResetPerCommand();
    Tot::ResetShutdown();

    // Two "connections", each with its own flag. This is the whole point of
    // [MULTIPIPE-CANCEL-2026-09-07]: A dying must not cancel B.
    std::atomic<bool> connA{false};
    std::atomic<bool> connB{false};

    // A bound thread answers for ITS connection only, and ignores the global — which is
    // what stops a foreign client's death truncating this connection's scan.
    std::thread([&] {
        Tot::ConnectionCancelScope bind(&connA);
        EXPECT("bound: quiet while its own flag is clear", !Tot::Requested());
        Tot::RequestPerCommand();                       // someone ELSE dropped
        EXPECT("bound: IGNORES the global per-command",   !Tot::Requested());
        connA.store(true);
        EXPECT("bound: honours ITS OWN flag",              Tot::Requested());
        connA.store(false);
        Tot::RequestShutdown();
        EXPECT("bound: still aborts on real shutdown",     Tot::Requested());
        Tot::ResetShutdown();
    }).join();

    // ⛔ The unbound default MUST stay fail-safe. Making "unbound" identical to "immune"
    // silently un-cancels every thread that forgets to bind (Aura's parallel workers,
    // RunScan/RunRescan, the CE remote thread). If this expectation ever flips to
    // !Requested(), "unbound" has become "immune".
    std::thread([] {
        EXPECT("unbound: still honours the global per-command", Tot::Requested());
    }).join();
    Tot::ResetPerCommand();

    // Context propagation into a spawned worker. A thread inherits neither the binding
    // nor the immunity of its parent, so Aura's parallel workers would otherwise answer
    // differently from chunk 0, which runs inline on the caller.
    std::thread([&] {
        Tot::ConnectionCancelScope bind(&connB);
        const Tot::CancelContext ctx = Tot::CaptureCancelContext();

        std::thread([&] {
            EXPECT("worker WITHOUT adopt: does not see the parent's connection",
                   !Tot::Requested());
        }).join();

        connB.store(true);
        std::thread([&] {
            EXPECT("worker WITHOUT adopt: blind to the parent's cancel", !Tot::Requested());
            Tot::CancelContextScope adopt(ctx);
            EXPECT("worker WITH adopt: sees the parent's cancel",         Tot::Requested());
        }).join();
        connB.store(false);

        // Immunity propagates too, and restores. The parent here is NOT immune, so the
        // scope must put that back rather than leaving the worker's value behind.
        std::thread([&] {
            Tot::MarkCancelImmune();
            const Tot::CancelContext immuneCtx = Tot::CaptureCancelContext();
            EXPECT("captured context carries immunity", immuneCtx.immune);
        }).join();
    }).join();

    // [REENABLE-HOLDS-NO-WORKER-2026-12-22] A shutdown's own restore reads the game with the flag up: its reads must
    // not be cut, on its thread and on the workers it spawns and joins, and nobody else's may be let through.
    Tot::RequestShutdown();
    std::thread([] {
        {
            const Tot::CancelContextScope restoring(Tot::CancelContext{ nullptr, true, true });
            EXPECT("a shutdown's own restore: its reads are not cut", !Tot::Requested());
            EXPECT("...and it still knows a shutdown is under way", Tot::ShutdownRequested());
            const Tot::CancelContext ctx = Tot::CaptureCancelContext();
            std::thread([ctx] {
                EXPECT("...a worker without its context is cut", Tot::Requested());
                const Tot::CancelContextScope adopt(ctx);
                EXPECT("...a worker with it is not", !Tot::Requested());
            }).join();
        }
        EXPECT("...and the scope's end puts the thread back", Tot::Requested());
    }).join();
    Tot::ResetShutdown();

    // The scope RESTORES rather than clearing — nesting must not strand a thread unbound.
    std::thread([&] {
        Tot::ConnectionCancelScope bind(&connA);
        connA.store(true);
        {
            std::atomic<bool> other{false};
            Tot::CancelContextScope inner(Tot::CancelContext{&other, false});
            EXPECT("inner scope answers for the ADOPTED flag", !Tot::Requested());
        }
        EXPECT("outer binding restored after the inner scope", Tot::Requested());
        connA.store(false);
    }).join();

    Tot::ResetPerCommand();
    Tot::ResetShutdown();
}

static void Test_Sig_IsCeReplayableAob() {
    std::printf("Test_Sig_IsCeReplayableAob\n");

    // CE replays the triple as exactly ONE step: addr = match + len + i32[match + pos],
    // which yields the RIP TARGET. So the question is not "is `pattern` bytes?" but "is
    // the answer the RIP target?".
    EXPECT("RipDirect replayable",        IsCeReplayableAob(AobResolve::RipDirect));
    EXPECT("RipBoth replayable (form)",   IsCeReplayableAob(AobResolve::RipBoth));

    // ⚠ RipDeref is NOT replayable.
    // RipDeref's answer is one further load THROUGH the RIP target, and the triple has
    // no field in which to say so; a CE script built from it registers the
    // pointer-to-pointer slot as though it were the pointer.
    EXPECT("RipDeref NOT replayable",    !IsCeReplayableAob(AobResolve::RipDeref));

    // ⛔ RipBoth passing above is NECESSARY, NOT SUFFICIENT, and no publish site may use
    // this predicate alone. Which of RipBoth's two arms won is a RUNTIME fact an enum
    // cannot carry, and the deref arm has RipDeref's exact problem — as does a non-zero
    // `adjustment`, which the triple also cannot express. Genau::CeReplayMatchesResolved
    // settles both by replaying the triple and comparing it to the address published.
    // Every GWorld entry is RipBoth, so that is the live path, not a hypothetical.

    // SymbolExport / SymbolCallFollow keep an MSVC MANGLED NAME in `pattern`. Publishing
    // one would make the UI's "an AOB is available" test (non-empty string) true, and every
    // address in the exported CE table would then resolve to `??`.
    EXPECT("SymbolExport NOT replayable", !IsCeReplayableAob(AobResolve::SymbolExport));
    EXPECT("SymbolCallFollow NOT repl.",  !IsCeReplayableAob(AobResolve::SymbolCallFollow));

    // CallFollow's pattern IS a byte string, but the address comes from following the
    // CALL and scanning the callee — no fixed offset into the match can express that.
    EXPECT("CallFollow NOT replayable",   !IsCeReplayableAob(AobResolve::CallFollow));

    // The structural reason the gate is needed at all: every non-replayable form also
    // carries instrOffset/opcodeLen/totalLen = 0, so the published range would be the
    // degenerate [0,0) even if the pattern itself were scannable. Assert that over the
    // REAL shipped tables rather than trusting the macros.
    int checkedExports = 0, checkedCallFollow = 0;
    auto sweep = [&](const AobSignature* tbl, size_t n) {
        for (size_t i = 0; i < n; ++i) {
            const auto& sig = tbl[i];
            if (IsCeReplayableAob(sig.resolve)) continue;
            // RipDeref is non-replayable but its geometry is REAL and non-zero — it needs
            // instrOffset to reach the RIP target before the extra load. The zero-geometry
            // property below belongs to the forms whose `pattern` is not bytes at all, so
            // asserting it over RipDeref would demand a broken entry. Vacuous today (no
            // table has a RipDeref entry); stated so that adding one is not a false alarm.
            if (sig.resolve == AobResolve::RipDeref) continue;
            EXPECT("non-replayable has zero instrOffset", sig.instrOffset == 0);
            EXPECT("non-replayable has zero opcodeLen",   sig.opcodeLen   == 0);
            EXPECT("non-replayable has zero totalLen",    sig.totalLen    == 0);
            if (sig.resolve == AobResolve::SymbolExport ||
                sig.resolve == AobResolve::SymbolCallFollow) ++checkedExports;
            if (sig.resolve == AobResolve::CallFollow) ++checkedCallFollow;
        }
    };
    sweep(Sig::GOBJECTS_PATTERNS, std::size(Sig::GOBJECTS_PATTERNS));
    sweep(Sig::GNAMES_PATTERNS,   std::size(Sig::GNAMES_PATTERNS));
    sweep(Sig::GWORLD_PATTERNS,   std::size(Sig::GWORLD_PATTERNS));
    sweep(Sig::GENGINE_PATTERNS,  std::size(Sig::GENGINE_PATTERNS));
    // A gate nothing exercises is a gate that silently stops guarding.
    EXPECT("tables still carry symbol entries",     checkedExports > 0);
    EXPECT("tables still carry a CallFollow entry", checkedCallFollow > 0);
}

// The Pass-2 (multi-module) admission rule as a truth table.
//
// The whole legal space is 3 anchor states x 2 candidate placements x 2 producer
// flags = 12 rows, and every one is asserted so the table cannot drift silently.
// (The predicate deliberately does NOT take two booleans for the anchor: that shape
// has 4 combinations of which 1 is unreachable, and the unreachable one is exactly
// a "meaningless, pass false here" parameter.)
//
// How refine treats a container-element candidate whose stored
// ABSOLUTE address may no longer denote the element it was scanned from.
//
// Every case below maps to a mechanism in the vendored 5.8 engine source, and the
// non-regression cases matter as much as the drops: a container-wide "did anything
// change" rule would drop every candidate in an array that merely APPENDED, and
// those candidates are correct today.
static void Test_Radar_RefineContainerAnchor() {
    std::printf("Test_Radar_RefineContainerAnchor\n");
    using Radar::ValueAnchor;
    using Radar::RefineAnchorVerdict;
    const auto V = &Radar::RefineContainerAnchor;

    constexpr uintptr_t kData = 0x2000;
    // anchor, idx, numAtScan, dataAtScan, nowData, nowNum, slotAllocated

    // --- non-container anchors are untouched ---------------------------------
    EXPECT("direct field is never re-anchored",
           V(ValueAnchor::Direct, -1, -1, 0, 0, 0, true) == RefineAnchorVerdict::KeepAddress);
    EXPECT("an UNSTAMPED anchor keeps the pre-A11 behaviour",
           V(ValueAnchor::Unknown, 3, 8, kData, 0x9000, 9, true)
               == RefineAnchorVerdict::KeepAddress);

    // --- the NON-REGRESSION cases (these are why the rule is index-aware) -----
    // Array.h AddUninitialized: `if (ArrayNum == ArrayMax) grow; else ArrayNum++`.
    // Appending into slack relocates NOTHING, so every existing element address is
    // still correct and must survive.
    EXPECT("append with slack does NOT drop",
           V(ValueAnchor::ArrayElement, 3, 8, kData, kData, 9, true)
               == RefineAnchorVerdict::KeepAddress);
    EXPECT("an unchanged container keeps its address",
           V(ValueAnchor::ArrayElement, 3, 8, kData, kData, 8, true)
               == RefineAnchorVerdict::KeepAddress);
    // A sparse Add into a FREE slot elsewhere leaves our slot exactly where it was.
    EXPECT("sparse add elsewhere does NOT drop our slot",
           V(ValueAnchor::SparseElement, 3, 8, kData, kData, 8, /*slotAllocated=*/true)
               == RefineAnchorVerdict::KeepAddress);

    // --- the GAIN: a grown container is recovered, not lost ------------------
    // Today a growth realloc leaves every element address stale and the candidates
    // are simply gone. Slot order is preserved, so they are recomputable.
    EXPECT("growth realloc REPOINTS instead of losing the candidate",
           V(ValueAnchor::ArrayElement, 3, 8, kData, 0x9000, 12, true)
               == RefineAnchorVerdict::Repoint);
    EXPECT("sparse realloc repoints too",
           V(ValueAnchor::SparseElement, 3, 8, kData, 0x9000, 12, true)
               == RefineAnchorVerdict::Repoint);

    // --- the DROPS, each an actual silent-wrong-value today ------------------
    // Array.h RemoveAtImpl -> RelocateConstructItems: the tail shifts DOWN one slot,
    // so the pinned address stays mapped and now holds the NEIGHBOUR's value.
    EXPECT("array shrank (RemoveAt shifted the tail) drops",
           V(ValueAnchor::ArrayElement, 3, 8, kData, kData, 7, true)
               == RefineAnchorVerdict::Drop);
    EXPECT("element index past the end drops",
           V(ValueAnchor::ArrayElement, 9, 8, kData, kData, 5, true)
               == RefineAnchorVerdict::Drop);
    // SparseArray.h AddUninitialized reuses FirstFreeIndex: a removed slot is
    // REFILLED in place, so the address is identical and reads as a live value.
    // The allocation bit is the only exact witness.
    EXPECT("sparse slot freed drops (address is identical — only the bit knows)",
           V(ValueAnchor::SparseElement, 3, 8, kData, kData, 8, /*slotAllocated=*/false)
               == RefineAnchorVerdict::Drop);
    // A sparse MaxIndex shrink means Compact() ran, which DOES relocate.
    EXPECT("sparse compact drops",
           V(ValueAnchor::SparseElement, 3, 8, kData, kData, 6, true)
               == RefineAnchorVerdict::Drop);

    // --- missing bookkeeping degrades, it does not destroy -------------------
    EXPECT("a container anchor with no element index falls back, not drops",
           V(ValueAnchor::ArrayElement, -1, 8, kData, 0x9000, 9, true)
               == RefineAnchorVerdict::KeepAddress);
    EXPECT("a container anchor with no scan-time count falls back, not drops",
           V(ValueAnchor::ArrayElement, 3, -1, kData, 0x9000, 9, true)
               == RefineAnchorVerdict::KeepAddress);
    EXPECT("no scan-time BASE falls back too (that is our bookkeeping, not the game's)",
           V(ValueAnchor::ArrayElement, 3, 8, /*dataAtScan=*/0, 0x9000, 9, true)
               == RefineAnchorVerdict::KeepAddress);

    // --- an EMPTIED container is a FACT, not missing bookkeeping -------------
    // TArray::Empty()/Reset() releases the allocation and sets Data to nullptr.
    // Both callers `continue` on a failed header read BEFORE calling this, so
    // nowData == 0 here always means "read fine, and the buffer is gone".
    // `!nowData` OR-ed into the bookkeeping guard above would return KeepAddress,
    // jumping over both Drop rules below — so the candidate would stay pinned to freed
    // memory, and freed memory that still holds the scanned value reads back as a live
    // hit.
    EXPECT("emptied container (Data=nullptr, Count=0) DROPS",
           V(ValueAnchor::ArrayElement, 3, 8, kData, /*nowData=*/0, /*nowNum=*/0, true)
               == RefineAnchorVerdict::Drop);
    EXPECT("emptied SPARSE container drops too",
           V(ValueAnchor::SparseElement, 3, 8, kData, /*nowData=*/0, /*nowNum=*/0, false)
               == RefineAnchorVerdict::Drop);
    // Even element 0 -- the one whose address equals the buffer base, and so the one
    // most likely to still read a plausible value out of the freed block.
    EXPECT("element 0 of an emptied container drops (its address IS the old base)",
           V(ValueAnchor::ArrayElement, 0, 1, kData, /*nowData=*/0, /*nowNum=*/0, true)
               == RefineAnchorVerdict::Drop);
    // A garbage header (null data but a non-zero count) must not be trusted either.
    EXPECT("null data with a non-zero count is not trusted",
           V(ValueAnchor::ArrayElement, 3, 8, kData, /*nowData=*/0, /*nowNum=*/9, true)
               == RefineAnchorVerdict::Drop);

    // --- the address recomputation ------------------------------------------
    EXPECT("element address = data + idx*stride + intra",
           Radar::ContainerElemAddr(0x1000, 3, 16, 4) == 0x1000u + 3u * 16u + 4u);
    EXPECT("element 0 with no intra offset is the buffer base",
           Radar::ContainerElemAddr(0x1000, 0, 16, 0) == 0x1000u);

    static_assert(Radar::RefineContainerAnchor(ValueAnchor::ArrayElement, 3, 8,
                                               0x2000, 0x2000, 7, true)
                      == RefineAnchorVerdict::Drop,
                  "RefineContainerAnchor must be constexpr-evaluable");
}

// The group-scan half. The RULE is the same one above; what is new is
// the anchor a deep leaf carries to reach it, and the two ways that wiring can be
// silently wrong (the sparse count's UNIT, and the leaf-depth off-by-one).
static void Test_Radar_LeafAnchor() {
    std::printf("Test_Radar_LeafAnchor\n");
    using Radar::ValueAnchor;
    using Radar::RefineAnchorVerdict;

    // --- the depth rule, in the one place it lives -----------------------------
    // Leaves are emitted with `depth + 1`, so the container header is a direct field
    // of the scanned object exactly when the LEAF's depth is 1. Writing this test at
    // the call site with the walker's own `depth` is an off-by-one, so the rule is pinned
    // here rather than at Aura.cpp's call site.
    EXPECT("depth-1 array leaf is anchorable",
           Radar::AnchorKindForLeaf(/*isSparse=*/false, 1) == ValueAnchor::ArrayElement);
    EXPECT("depth-1 sparse leaf is anchorable",
           Radar::AnchorKindForLeaf(/*isSparse=*/true, 1) == ValueAnchor::SparseElement);
    EXPECT("depth-2 leaf is NOT anchorable (its header is inside an outer buffer)",
           Radar::AnchorKindForLeaf(false, 2) == ValueAnchor::UnverifiableNested);
    EXPECT("depth-0 is not a container leaf at all",
           Radar::AnchorKindForLeaf(false, 0) == ValueAnchor::UnverifiableNested);

    // --- UnverifiableNested must behave EXACTLY like Unknown -------------------
    // Its whole reason to exist is to be distinguishable from a dropped stamp while
    // changing nothing, so the "changes nothing" half needs pinning too.
    EXPECT("nested leaf does not Repoint on a moved buffer",
           Radar::RefineContainerAnchor(ValueAnchor::UnverifiableNested, 3, 8,
                                        0x2000, 0x9000, 9, true)
               == RefineAnchorVerdict::KeepAddress);
    EXPECT("nested leaf does not Drop on an out-of-range index",
           Radar::RefineContainerAnchor(ValueAnchor::UnverifiableNested, 9, 8,
                                        0x2000, 0x2000, 5, true)
               == RefineAnchorVerdict::KeepAddress);

    // --- the factories: a defaulted / half-wired anchor must DEGRADE -----------
    // Both downstream hops default-construct their struct, so a dropped assignment has
    // to land on values the rule refuses to act on. `num` defaulting to 0 instead of -1
    // would pass the `numAtScan < 0` guard and then pass the shrink test.
    const Radar::LeafAnchor defaulted{};
    EXPECT("a defaulted anchor is Unknown", defaulted.kind == ValueAnchor::Unknown);
    EXPECT("a defaulted anchor's count is -1, not 0", defaulted.num == -1);
    EXPECT("a defaulted anchor cannot act",
           Radar::RefineContainerAnchor(defaulted.kind, 3, defaulted.num, defaulted.data,
                                        0x9000, 9, true) == RefineAnchorVerdict::KeepAddress);
    const Radar::LeafAnchor direct = Radar::MakeDirectLeafAnchor();
    EXPECT("a direct anchor is Direct, not Unknown", direct.kind == ValueAnchor::Direct);
    // THE half-wired shape that actually matters: a hop copies `kind` faithfully and
    // drops the value fields. The zero `data` is what stops the rule acting — without
    // that guard this Repoints to the buffer base, collapsing every leaf onto element 0.
    EXPECT("a stamped kind with no buffer base cannot act",
           Radar::RefineContainerAnchor(ValueAnchor::ArrayElement, 3, /*numAtScan=*/0,
                                        /*dataAtScan=*/0, 0x9000, 9, true)
               == RefineAnchorVerdict::KeepAddress);

    // --- the sparse UNIT trap -------------------------------------------------
    // The walker's own loop bound is TSparseArray::MaxCapacity; refine re-reads
    // MaxIndex, and MaxCapacity >= MaxIndex is enforced by ReadTSparseArray. Stamping
    // the local that happens to be in hand would make numAtScan exceed nowNum for every
    // TSet/TMap with a spare slot, so the shrink rule would DROP them all on the first
    // Next Scan. The factory takes `maxIndex` by name; this asserts what that buys.
    const auto sparse = Radar::MakeSparseLeafAnchor(0x1000, 0x2000, /*maxIndex=*/8, 1);
    EXPECT("a sparse container with spare capacity is NOT dropped",
           Radar::RefineContainerAnchor(sparse.kind, 3, sparse.num, sparse.data,
                                        /*nowData=*/0x2000, /*nowNum=*/8, true)
               == RefineAnchorVerdict::KeepAddress);
    EXPECT("...but stamping the CAPACITY instead would drop it",
           Radar::RefineContainerAnchor(sparse.kind, 3, /*numAtScan=*/64, sparse.data,
                                        0x2000, /*nowNum=*/8, true)
               == RefineAnchorVerdict::Drop);

    // --- the repoint, which is exact by construction ---------------------------
    // Every leaf in a moved buffer shifts by the same delta, whatever its element
    // index, stride or intra-element offset were — so a wrong intra can only fail to
    // help, and can never relocate a candidate onto a neighbouring field.
    EXPECT("a moved buffer shifts a leaf by exactly the buffer delta",
           Radar::RepointByBufferMove(0x2044, 0x2000, 0x9000) == 0x9044u);
    EXPECT("an unmoved buffer leaves the leaf alone",
           Radar::RepointByBufferMove(0x2044, 0x2000, 0x2000) == 0x2044u);

    // The array factory keeps the logical count (slack slots hold stale data).
    const auto arr = Radar::MakeArrayLeafAnchor(0x1000, 0x2000, /*count=*/8, 1);
    EXPECT("an appended-into-slack array is not dropped",
           Radar::RefineContainerAnchor(arr.kind, 3, arr.num, arr.data, 0x2000, 9, true)
               == RefineAnchorVerdict::KeepAddress);
    EXPECT("a grown+realloc'd array repoints",
           Radar::RefineContainerAnchor(arr.kind, 3, arr.num, arr.data, 0x9000, 12, true)
               == RefineAnchorVerdict::Repoint);

    // Deliberately asserts a DEEP depth, not depth 1: the depth-1 rule is what the
    // negative control reverts, and a static_assert over the controlled line turns that
    // control into a compile abort that structurally cannot show its own
    // "everything else stayed green" half. This still proves constexpr-evaluability.
    static_assert(Radar::AnchorKindForLeaf(true, 5) == ValueAnchor::UnverifiableNested,
                  "AnchorKindForLeaf must be constexpr-evaluable");
    static_assert(Radar::MakeDirectLeafAnchor().num == -1,
                  "a direct anchor must carry the no-count sentinel");
}

// [VND584-04] Interfaces: the by-name lookup UClass::FindFunctionByName does, ImplementsInterface, and
// GetInterfaceAddress -- against a fake hierarchy.
static void Test_Ubel_Interfaces() {
    // Classes: Pawn -> Actor -> Object; Widget -> Object. Interfaces: IBar -> IFoo -> UInterface; IBaz -> UInterface.
    // Actor implements IBar natively at +0x28; Pawn implements IBaz in Blueprint (byK2).
    const uintptr_t Object = 0x1000, Actor = 0x2000, Pawn = 0x3000, Widget = 0x4000;
    const uintptr_t UInterfaceC = 0x5000, IFoo = 0x6000, IBar = 0x7000, IBaz = 0x8000;
    auto readSuper = [&](uintptr_t c, uintptr_t& s) {
        s = c == Pawn ? Actor : c == Actor ? Object : c == Widget ? Object
          : c == IBar ? IFoo : c == IFoo ? UInterfaceC : c == IBaz ? UInterfaceC : 0;
        return true;
    };
    auto listIfaces = [&](uintptr_t c) {
        std::vector<Ubel::ImplementedInterface> v;
        if (c == Actor) v.push_back({ IBar, 0x28, false });
        if (c == Pawn)  v.push_back({ IBaz, 0, true });
        return v;
    };
    auto fn = [](const char* name, uintptr_t addr) { FunctionInfo f; f.name = name; f.address = addr; return f; };
    auto listFuncs = [&](uintptr_t c) {
        std::vector<FunctionInfo> v;
        if (c == Actor) { v.push_back(fn("Tick", 0xA1)); v.push_back(fn("Shared", 0xA2)); }
        if (c == IFoo)  { v.push_back(fn("DoFoo", 0xF1)); v.push_back(fn("Shared", 0xF2)); }
        return v;
    };

    FunctionInfo hit;
    EXPECT("IFACE ⭐: an interface function the class does not redeclare is found through its interfaces",
           Ubel::ResolveFunctionInChainOrInterfaces(Pawn, "DoFoo", listFuncs, readSuper, listIfaces, hit)
           && hit.address == 0xF1);
    EXPECT("IFACE control: the class chain answers first", Ubel::ResolveFunctionInChainOrInterfaces(
           Pawn, "Shared", listFuncs, readSuper, listIfaces, hit) && hit.address == 0xA2);
    EXPECT("IFACE control: a name nowhere is not found",
           !Ubel::ResolveFunctionInChainOrInterfaces(Pawn, "Nope", listFuncs, readSuper, listIfaces, hit));

    // [VND584-04] The function LIST's half: what the class gets only through an interface -- the names an invoke by name
    // reaches through ResolveFunctionInChainOrInterfaces' second pass -- each tagged with the interface level that
    // declares it. UInterface and above are not the interface's own functions.
    auto listFuncsU = [&](uintptr_t c) {
        auto v = listFuncs(c);
        if (c == UInterfaceC) v.push_back(fn("Uber", 0xB1));   // UObject's kind of function, reached by every interface
        return v;
    };
    auto isInterfaceBase = [&](uintptr_t c) { return c == UInterfaceC; };
    const auto viaPawn = Ubel::InterfaceFunctionsOf(Pawn, listFuncsU, readSuper, listIfaces, isInterfaceBase);
    EXPECT("IFACE-LIST ⭐: Pawn lists DoFoo, which only its base's IBar -> IFoo declares, tagged with IFoo",
           viaPawn.size() == 1 && viaPawn[0].name == "DoFoo" && viaPawn[0].viaInterface == IFoo);
    EXPECT("IFACE-LIST control: a name the class chain declares (Shared, on Actor) is not listed as an interface's",
           std::none_of(viaPawn.begin(), viaPawn.end(), [](const FunctionInfo& f) { return f.name == "Shared"; }));
    EXPECT("IFACE-LIST control: UInterface's functions are not an interface's own",
           std::none_of(viaPawn.begin(), viaPawn.end(), [](const FunctionInfo& f) { return f.name == "Uber"; }));
    EXPECT("IFACE-LIST control: a class implementing nothing lists nothing",
           Ubel::InterfaceFunctionsOf(Widget, listFuncsU, readSuper, listIfaces, isInterfaceBase).empty());

    // [VND584-04] Live Walker asks for a struct view's functions too, and a UScriptStruct has no UClass::Interfaces: read
    // at that offset it is whatever the struct holds there. Only a class's meta class names a class.
    EXPECT("IFACE-LIST ⭐: a UScriptStruct's meta class is not a class's", !Ubel::IsClassMetaName("ScriptStruct"));
    EXPECT("IFACE-LIST ⭐: ...nor a user-defined struct's", !Ubel::IsClassMetaName("UserDefinedStruct"));
    EXPECT("IFACE-LIST: a native class's meta class is Class", Ubel::IsClassMetaName("Class"));
    EXPECT("IFACE-LIST: a Blueprint class's is a *Class", Ubel::IsClassMetaName("BlueprintGeneratedClass")
           && Ubel::IsClassMetaName("WidgetBlueprintGeneratedClass"));
    EXPECT("IFACE-LIST control: an unreadable meta class names nothing", !Ubel::IsClassMetaName(""));

    Ubel::ImplementedInterface ii;
    EXPECT("IFACE ⭐: Pawn implements IFoo (through its base's IBar, which derives from IFoo)",
           Ubel::FindImplementedInterface(Pawn, IFoo, false, readSuper, listIfaces, ii) && ii.cls == IBar);
    EXPECT("IFACE control: Widget implements nothing",
           !Ubel::FindImplementedInterface(Widget, IFoo, false, readSuper, listIfaces, ii));
    EXPECT("IFACE: a Blueprint-only implementation is skipped when only native ones count",
           !Ubel::FindImplementedInterface(Pawn, IBaz, true, readSuper, listIfaces, ii)
           && Ubel::FindImplementedInterface(Pawn, IBaz, false, readSuper, listIfaces, ii));

    uintptr_t addr = 1;
    const uintptr_t obj = 0x100000;
    EXPECT("IFACE ⭐: a native interface's address is the object + its PointerOffset",
           Ubel::InterfaceAddressFor(obj, Pawn, IFoo, true, readSuper, listIfaces, addr) && addr == obj + 0x28);
    EXPECT("IFACE ⭐: a native interface implemented only in Blueprint has a null address (the engine's own value)",
           Ubel::InterfaceAddressFor(obj, Pawn, IBaz, true, readSuper, listIfaces, addr) && addr == 0);
    EXPECT("IFACE: a Blueprint interface's address is the object itself",
           Ubel::InterfaceAddressFor(obj, Pawn, IBaz, false, readSuper, listIfaces, addr) && addr == obj);
    EXPECT("IFACE ⭐: a class that does not implement it answers false",
           !Ubel::InterfaceAddressFor(obj, Widget, IFoo, true, readSuper, listIfaces, addr));
}

// [VND584-06] A cached UFunction* must belong to the instance's class chain before CMD_INVOKE runs it.
static void Test_Ubel_IsClassInChain() {
    // A small fake hierarchy: Pawn -> Actor -> Object, and an unrelated Widget class; a cyclic pair for the bound.
    const uintptr_t Object = 0x1000, Actor = 0x2000, Pawn = 0x3000, Widget = 0x4000, CycA = 0x5000, CycB = 0x6000;
    auto readSuper = [&](uintptr_t cls, uintptr_t& super) {
        super = cls == Pawn ? Actor : cls == Actor ? Object : cls == Widget ? Object
              : cls == CycA ? CycB : cls == CycB ? CycA : 0;
        return true;
    };
    EXPECT("OWNED control: the class itself", Ubel::IsClassInChain(Pawn, Pawn, readSuper));
    EXPECT("OWNED control: a function its base declares", Ubel::IsClassInChain(Pawn, Actor, readSuper)
           && Ubel::IsClassInChain(Pawn, Object, readSuper));
    EXPECT("OWNED ⭐: another class's function is not the instance's", !Ubel::IsClassInChain(Pawn, Widget, readSuper));
    EXPECT("OWNED ⭐: a subclass's function is not its base's", !Ubel::IsClassInChain(Actor, Pawn, readSuper));
    EXPECT("OWNED ⭐: a cyclic SuperStruct chain ends, and answers no", !Ubel::IsClassInChain(CycA, Widget, readSuper));
    EXPECT("OWNED: nothing owns a null", !Ubel::IsClassInChain(Pawn, 0, readSuper)
           && !Ubel::IsClassInChain(0, Pawn, readSuper));
}

// [VND584-07] A non-case-preserving FName keeps the casing of its FIRST registration, so a game can carry "a" / "x"
// where stock carries "A" / "X" -- Dumper-7 met FBox2D members spelled "min" / "max". A miss in the FField::Name probe
// leaves UNMEASURED_FFIELD_NAME, and in the Offset_Internal probe the version table's offsets.
static void Test_Genau_ProbeNamesIgnoreCase() {
    EXPECT("PROBENAME ⭐: a lowercase Guid member is still A", Genau::ProbeNameIs("a", "A"));
    EXPECT("PROBENAME ⭐: lowercase Guid / Vector members keep their offsets",
           Genau::ProbeFieldExpectedOffset("a") == 0 && Genau::ProbeFieldExpectedOffset("b") == 4
           && Genau::ProbeFieldExpectedOffset("c") == 8 && Genau::ProbeFieldExpectedOffset("d") == 12
           && Genau::ProbeFieldExpectedOffset("x") == 0 && Genau::ProbeFieldExpectedOffset("y") == 4
           && Genau::ProbeFieldExpectedOffset("z") == 8);
    // CONTROLS: stock casing, and names that are no member.
    EXPECT("PROBENAME control: stock A..D / X..Z", Genau::ProbeFieldExpectedOffset("A") == 0
           && Genau::ProbeFieldExpectedOffset("D") == 12 && Genau::ProbeFieldExpectedOffset("Z") == 8);
    EXPECT("PROBENAME control: other names are no member", Genau::ProbeFieldExpectedOffset("E") == -1
           && Genau::ProbeFieldExpectedOffset("AB") == -1 && Genau::ProbeFieldExpectedOffset("") == -1
           && !Genau::ProbeNameIs("A", "B"));
}

static void Test_Genau_AdmitMultiModuleCandidate() {
    std::printf("Test_Genau_AdmitMultiModuleCandidate\n");
    using Genau::AnchorState;
    using Genau::ModuleAdmission;
    const auto admit = &Genau::AdmitMultiModuleCandidate;

    // --- THE DEFECT: unanchored + foreign + not the anchor producer -----------
    // python.exe / Solarpunk published a GWorld out of an arbitrary loaded module on
    // a run where GObjects never validated at all.
    EXPECT("AA38: unanchored foreign candidate is refused",
           admit(AnchorState::None, /*candIsMainExe=*/false, /*producesAnchor=*/false)
               == ModuleAdmission::RefuseUnanchored);

    // --- GObjects' OWN Pass 2 must still be admitted --------------------------
    // It runs before any anchor can exist. Refusing it would break the modular
    // builds (Satisfactory 4.25) that multi-module scanning exists for.
    EXPECT("AA38: the anchor producer is exempt while unanchored",
           admit(AnchorState::None, false, /*producesAnchor=*/true)
               == ModuleAdmission::Accept);

    // --- today's EOSSDK behaviour must survive unchanged ----------------------
    EXPECT("monolithic anchor + foreign candidate is refused",
           admit(AnchorState::MainExe, false, false) == ModuleAdmission::RefuseForeignMonolithic);
    EXPECT("monolithic anchor refuses the producer too",
           admit(AnchorState::MainExe, false, true) == ModuleAdmission::RefuseForeignMonolithic);

    // --- a genuinely modular build is untouched -------------------------------
    EXPECT("modular anchor admits a foreign candidate",
           admit(AnchorState::ForeignDll, false, false) == ModuleAdmission::Accept);
    EXPECT("modular anchor admits the producer",
           admit(AnchorState::ForeignDll, false, true) == ModuleAdmission::Accept);

    // --- [A2-HEAP-ANCHOR-TEXT] a HEAP anchor: validated, and in no module --------------
    // A data-scan GObjects is a heap FUObjectArray by design, so it has no module. Classified as None, it would make
    // every later refusal print "GObjects never validated this run" on a run where it DID. Refused where None
    // refuses -- a heap anchor is never modular, which would re-admit the Bitdefender GWorld candidate -- with its own
    // verdict.
    EXPECT("HEAPANCHOR: a validated anchor in no module is HEAP, not None",
           Genau::ClassifyAnchor(/*haveAnchor=*/true, /*inAnyModule=*/false, /*inMainExe=*/false)
               == AnchorState::Heap);
    EXPECT("HEAPANCHOR control: no anchor at all is still None",
           Genau::ClassifyAnchor(false, false, false) == AnchorState::None);
    EXPECT("HEAPANCHOR control: an anchor in the exe is MainExe",
           Genau::ClassifyAnchor(true, true, true) == AnchorState::MainExe);
    EXPECT("HEAPANCHOR control: an anchor in a DLL is ForeignDll",
           Genau::ClassifyAnchor(true, true, false) == AnchorState::ForeignDll);
    EXPECT("HEAPANCHOR: a heap anchor refuses a foreign candidate, with its own verdict",
           admit(AnchorState::Heap, false, false) == ModuleAdmission::RefuseHeapAnchored);
    EXPECT("HEAPANCHOR: a heap anchor admits the producer, as None does",
           admit(AnchorState::Heap, false, /*producesAnchor=*/true) == ModuleAdmission::Accept);
    static_assert(Genau::ClassifyAnchor(true, true, true) == AnchorState::MainExe,
                  "ClassifyAnchor must be constexpr-evaluable");

    // --- a MAIN-MODULE candidate is admitted in every state -------------------
    // This is what keeps the FORBIDDEN fix forbidden. GWLD_DI427_1/2 are UE4.27
    // write-site patterns that resolve &GWorld from a `GWorld = nullptr` store before
    // any world exists, so a main-module hit whose *GWorld reads 0 MUST be accepted —
    // tightening `world == 0` globally would delete two Tier-1 patterns.
    for (auto st : { AnchorState::None, AnchorState::MainExe, AnchorState::ForeignDll, AnchorState::Heap }) {
        for (bool prod : { false, true }) {
            EXPECT("main-module candidate is always admitted",
                   admit(st, /*candIsMainExe=*/true, prod) == ModuleAdmission::Accept);
        }
    }

    // The rule must be pure — it reads no global state and cannot be made to depend on
    // one, which is the only reason a table this small is worth anything.
    static_assert(Genau::AdmitMultiModuleCandidate(AnchorState::MainExe, false, false)
                      == ModuleAdmission::RefuseForeignMonolithic,
                  "AdmitMultiModuleCandidate must be constexpr-evaluable");
}

// [AOB-SKIP-OWN-DLL] Which modules the multi-module walk scans. Through a version.dll proxy (as on IS Defense, UE 4.10)
// GOBJ_V1's multi-module matches can land inside that proxy -- our own code -- making the dumper a source of false
// candidates for every Pass 2 scan. A second build of ours can be mapped too (two proxies in one game folder:
// the first-loaded-wins mutex idles the second but its image stays; or UE5Dumper.dll injected beside a proxy by a tool
// that does not check, whose auto-start then scans as well), and its code is the same code.
static void Test_Macht_ClassifyModuleForScan() {
    std::printf("Test_Macht_ClassifyModuleForScan\n");
    using Macht::ModuleScanVerdict;
    const uintptr_t mainBase = 0x140000000ull, ownBase = 0x7FF810000000ull, other = 0x7FF820000000ull;
    const size_t big = 0x200000, tiny = Macht::kMinScannedModuleSize - 1;
    int asked = 0;
    auto ours   = [&] { ++asked; return true; };
    auto theirs = [&] { ++asked; return false; };

    EXPECT("SKIPOWN: the image holding this code is not scanned",
           Macht::ClassifyModuleForScan(ownBase, big, mainBase, ownBase, theirs) == ModuleScanVerdict::SkipOwnModule);
    EXPECT("SKIPOWN: another build of the dumper is not scanned",
           Macht::ClassifyModuleForScan(other, big, mainBase, ownBase, ours) == ModuleScanVerdict::SkipOtherDumper);
    EXPECT("SKIPOWN: any other module above the floor is scanned",
           Macht::ClassifyModuleForScan(other, big, mainBase, ownBase, theirs) == ModuleScanVerdict::Scan);
    EXPECT("SKIPOWN: the main exe is left to the scan ahead of the walk",
           Macht::ClassifyModuleForScan(mainBase, big, mainBase, ownBase, theirs) == ModuleScanVerdict::SkipMainExe);
    // dll_core_test's shape, where this code IS the exe: the exe is still the exe, scanned ahead of the walk.
    EXPECT("SKIPOWN: own image == main exe reads as the main exe",
           Macht::ClassifyModuleForScan(mainBase, big, mainBase, mainBase, theirs) == ModuleScanVerdict::SkipMainExe);
    EXPECT("SKIPOWN: a module below the floor is skipped as today",
           Macht::ClassifyModuleForScan(other, tiny, mainBase, ownBase, theirs) == ModuleScanVerdict::SkipTiny);
    EXPECT("SKIPOWN: the floor itself is scanned, as today",
           Macht::ClassifyModuleForScan(other, Macht::kMinScannedModuleSize, mainBase, ownBase, theirs)
               == ModuleScanVerdict::Scan);

    // The question reads a module's export table, so it is asked only of a module every cheaper arm let through.
    asked = 0;
    (void)Macht::ClassifyModuleForScan(mainBase, big, mainBase, ownBase, ours);
    (void)Macht::ClassifyModuleForScan(ownBase, big, mainBase, ownBase, ours);
    (void)Macht::ClassifyModuleForScan(other, tiny, mainBase, ownBase, ours);
    EXPECT_EQ_U64("SKIPOWN: not asked of the exe, our own image, or a module below the floor", asked, 0);
    (void)Macht::ClassifyModuleForScan(other, big, mainBase, ownBase, theirs);
    EXPECT_EQ_U64("SKIPOWN: asked once of a module the other arms let through", asked, 1);

    static_assert(Macht::ClassifyModuleForScan(2, 0x20000, 1, 3, [] { return false; }) == ModuleScanVerdict::Scan,
                  "ClassifyModuleForScan must be constexpr-evaluable");
}

static void Test_Macht_ParsePattern_Nibble() {
    std::printf("Test_Macht_ParsePattern_Nibble\n");
    Macht::ParsedPattern p;

    // Classic full-byte + full-wildcard still parses correctly.
    EXPECT("parse classic",           Macht::ParsePattern("48 8B 05 ?? ?? ?? ??", p));
    EXPECT("classic size 7",          p.bytes.size() == 7);
    EXPECT("classic mask[0]=0xFF",    p.mask[0]  == 0xFF);
    EXPECT("classic byte[0]=0x48",    p.bytes[0] == 0x48);
    EXPECT("classic mask[3]=0x00",    p.mask[3]  == 0x00);   // wildcard
    EXPECT("classic byte[3]=0x00",    p.bytes[3] == 0x00);
    EXPECT("classic anchor at 0",     p.anchorOffset == 0);
    EXPECT("classic anchorByte 0x48", p.anchorByte == 0x48);

    // High-nibble fixed: "4?" matches 0x40-0x4F only (any REX.WRXB).
    EXPECT("parse 4?",       Macht::ParsePattern("4?", p));
    EXPECT("4? mask 0xF0",   p.mask[0]  == 0xF0);
    EXPECT("4? byte 0x40",   p.bytes[0] == 0x40);
    { uint8_t m40[1]={0x40}, m4f[1]={0x4F}, m50[1]={0x50}, m3f[1]={0x3F};
      EXPECT("4? matches 0x40",  PatMatchAt(p, m40,1,0));
      EXPECT("4? matches 0x4F",  PatMatchAt(p, m4f,1,0));
      EXPECT("4? rejects 0x50", !PatMatchAt(p, m50,1,0));
      EXPECT("4? rejects 0x3F", !PatMatchAt(p, m3f,1,0)); }
    EXPECT("4? never anchors", p.anchorOffset == -1);   // nibble can't AVX2-broadcast

    // Low-nibble fixed: "?5" matches low nibble 5.
    EXPECT("parse ?5",     Macht::ParsePattern("?5", p));
    EXPECT("?5 mask 0x0F", p.mask[0]  == 0x0F);
    EXPECT("?5 byte 0x05", p.bytes[0] == 0x05);
    { uint8_t a[1]={0x35}, b[1]={0xF5}, c[1]={0x34};
      EXPECT("?5 matches 0x35",  PatMatchAt(p, a,1,0));
      EXPECT("?5 matches 0xF5",  PatMatchAt(p, b,1,0));
      EXPECT("?5 rejects 0x34", !PatMatchAt(p, c,1,0)); }

    // Anchor selection skips nibble bytes, picks the first FULL literal.
    EXPECT("parse ?? 4? 8B",       Macht::ParsePattern("?? 4? 8B", p));
    EXPECT("anchor at full lit 2", p.anchorOffset == 2);
    EXPECT("anchorByte 0x8B",      p.anchorByte == 0x8B);

    // Real tightening use: "4? 8B" accepts a REX.W mov, rejects a non-REX byte.
    EXPECT("parse 4? 8B", Macht::ParsePattern("4? 8B", p));
    { uint8_t good[2]={0x4C,0x8B}, bad[2]={0x3C,0x8B};
      EXPECT("4? 8B matches 4C 8B",  PatMatchAt(p, good,2,0));
      EXPECT("4? 8B rejects 3C 8B", !PatMatchAt(p, bad,2,0)); }

    // Malformed / empty tokens rejected.
    EXPECT("rejects G5",    !Macht::ParsePattern("G5", p));
    EXPECT("rejects empty", !Macht::ParsePattern("", p));
}

// ----- GNames on non-Shipping UE 5.4+ [GNAMES-NONSHIP-LLM54] ------------------
// UE 5.4 added LLM(FLowLevelMemTracker::Get().FinishInitialise()) to GetNamePool()'s one-time
// init (UnrealNames.cpp). LLM is compiled out of Shipping, so only Development / DebugGame
// codegen changed -- and every GNames pattern but the 4-byte GNAM_V1 stopped reaching
// NamePoolData there, after ~2,200-2,400 rejected candidates (tools/ghidra/GROUND-TRUTH.md).
// The fixtures are REAL bytes cut from PDB-paired binaries, and
// each resolution is checked against that binary's PDB truth, not against the pattern's own
// description: the RIP arithmetic is the DLL's (target = site + io + tot + disp32 + adj).
static const AobSignature* FindGNamesSig(const char* id) {
    for (const auto& s : Sig::GNAMES_PATTERNS)
        if (std::strcmp(s.id, id) == 0) return &s;
    return nullptr;
}

static void Test_Himmel_GNames_NonShipping54() {
    std::printf("Test_Himmel_GNames_NonShipping54\n");
    const AobSignature* llm = FindGNamesSig("GNAM_LLM54_1");
    const AobSignature* iwb = FindGNamesSig("GNAM_IWB_1");
    EXPECT("GNAM_LLM54_1 is in GNAMES_PATTERNS", llm != nullptr);
    EXPECT("GNAM_IWB_1 is in GNAMES_PATTERNS",   iwb != nullptr);
    if (!llm || !iwb) return;

    auto matchesAndResolves = [](const AobSignature& sig, const uint8_t* b, size_t n,
                                 uint64_t siteVa, uint64_t truthVa, const char* what) {
        Macht::ParsedPattern p;
        EXPECT(what, Macht::ParsePattern(sig.pattern, p));
        EXPECT(what, PatMatchAt(p, b, n, 0));
        int32_t disp = 0;
        std::memcpy(&disp, b + sig.instrOffset + sig.opcodeLen, sizeof(disp));
        const int64_t rel = int64_t(sig.instrOffset) + sig.totalLen + disp + sig.adjustment;
        EXPECT(what, rel == int64_t(truthVa - siteVa));
    };

    // UE 5.4.4 ThirdPerson Development, FName::GetEntry's inlined GetNamePool() init; the pool
    // pointer lands in rsi (48 8B F0). PDB truth NamePoolData = 0x14FBFA7C0.
    static const uint8_t k54Dev[] = {
        0x48, 0x8D, 0x0D, 0x1D, 0x56, 0x57, 0x0E, 0xE8, 0xE8, 0x4D, 0x00, 0x00, 0x48, 0x8B, 0xF0,
        0xC6, 0x05, 0x4C, 0x8D, 0x54, 0x0E, 0x01, 0x48, 0x8B, 0x05, 0x7F, 0xD8, 0x4D, 0x0E, 0x48,
        0x85, 0xC0, 0x75, 0x05, 0xE8, 0x2D, 0xBD, 0xBE, 0xFF, 0x48, 0x8B, 0xC8, 0xE8 };
    matchesAndResolves(*llm, k54Dev, sizeof(k54Dev), 0x14168519CULL, 0x14FBFA7C0ULL,
                       "LLM54_1 on 5.4 Dev (rsi) -> NamePoolData");
    // UE 5.8.3 DumperTest58 Development: same site shape, the pool in r15 (4C 8B F8).
    static const uint8_t k583Dev[] = {
        0x48, 0x8D, 0x0D, 0xB9, 0x55, 0x2A, 0x11, 0xE8, 0x04, 0x0D, 0x02, 0x00, 0x4C, 0x8B, 0xF8,
        0xC6, 0x05, 0x14, 0x32, 0x2A, 0x11, 0x01, 0x48, 0x8B, 0x05, 0x9B, 0x12, 0x23, 0x11, 0x48,
        0x85, 0xC0, 0x75, 0x05, 0xE8, 0x09, 0x01, 0xC1, 0xFF, 0x48, 0x8B, 0xC8, 0xE8 };
    matchesAndResolves(*llm, k583Dev, sizeof(k583Dev), 0x141ACE680ULL, 0x152D73C40ULL,
                       "LLM54_1 on 5.8.3 Dev (r15) -> NamePoolData");
    // Negative control: UE 5.3 Development's init has no LLM tail -- mov rdx,rax then straight
    // into the FName math. LLM54_1 must not claim it (5.3 is served by GNAM_ES53_1).
    {
        static const uint8_t k53Dev[] = {
            0x48, 0x8D, 0x0D, 0xA2, 0xB2, 0x52, 0x0D, 0xE8, 0xDD, 0x6A, 0xFF, 0xFF, 0x48, 0x8B, 0xD0,
            0xC6, 0x05, 0x6D, 0x6E, 0x50, 0x0D, 0x01, 0x0F, 0xB7, 0xC3, 0x8B, 0xCB, 0xC1, 0xE9, 0x10,
            0x89, 0x44, 0x24, 0x7C, 0x89, 0x4C, 0x24, 0x78, 0x48, 0x8B, 0x44, 0x24, 0x78 };
        Macht::ParsedPattern p;
        EXPECT("parse LLM54_1", Macht::ParsePattern(llm->pattern, p));
        EXPECT("LLM54_1 does not match 5.3 Dev's init", !PatMatchAt(p, k53Dev, sizeof(k53Dev), 0));
    }

    // FName::IsWithinBounds reads Pool.Entries.CurrentBlock = NamePoolData+8, identical bytes from
    // 4.23 to 5.8.3 in every config. The -8 is load-bearing: Pool+8 alone still passes
    // ValidateGNames (its +0x08 alias reaches Blocks) and would publish a base 8 bytes too high.
    static const uint8_t kIwb54Dev[] = {
        0x8B, 0x05, 0x72, 0xCA, 0x54, 0x0E, 0xFF, 0xC0, 0xC1, 0xE9, 0x10, 0x3B, 0xC8, 0x0F, 0x92,
        0xC0, 0xC3 };
    matchesAndResolves(*iwb, kIwb54Dev, sizeof(kIwb54Dev), 0x1416ADD50ULL, 0x14FBFA7C0ULL,
                       "IWB_1 on 5.4 Dev -> NamePoolData (after -8)");
    static const uint8_t kIwb583Ship[] = {
        0x8B, 0x05, 0x72, 0x71, 0x22, 0x08, 0xFF, 0xC0, 0xC1, 0xE9, 0x10, 0x3B, 0xC8, 0x0F, 0x92,
        0xC0, 0xC3 };
    matchesAndResolves(*iwb, kIwb583Ship, sizeof(kIwb583Ship), 0x1414108D0ULL, 0x149637A40ULL,
                       "IWB_1 on 5.8.3 Shipping -> NamePoolData (after -8)");
    EXPECT("IWB_1 keeps its -8", iwb->adjustment == -8);

    // Priority: few games ship non-Shipping builds, so both sit BELOW the bands every 4.23+
    // Shipping build in the corpus resolves in (they end with GNAM_PS2 at 620) and only need
    // to come before the V-series, whose ~1,200 decoys per pattern are what make non-Shipping
    // expensive. Pre-4.23 titles cross them at zero hits:
    // there is no FNamePool before 4.23.
    const AobSignature* ps2 = FindGNamesSig("GNAM_PS2");
    const AobSignature* v5  = FindGNamesSig("GNAM_V5");
    EXPECT("GNAM_PS2 and GNAM_V5 still exist", ps2 && v5);
    if (ps2 && v5) {
        EXPECT("LLM54_1 below the 4.23+ Shipping bands", llm->priority > ps2->priority);
        EXPECT("LLM54_1 before the V-series",       llm->priority < v5->priority);
        EXPECT("IWB_1 after LLM54_1",               iwb->priority > llm->priority);
        EXPECT("IWB_1 before the V-series",         iwb->priority < v5->priority);
    }
}


// ============================================================
// DynOff — FFieldClass::Name offset probe (the UE 5.8 drill-down fix)
//
// UE 5.8 made ~FFieldClass() virtual, inserting a vfptr at +0x00 and moving
// FName Name from +0x00 to +0x08. When this offset is wrong the damage is total
// but silent: the ChildProperties probe matches
// nothing at any offset, validation gives up on defaults, and the walker types
// every property as Scalar -> no drill-down in the Live Walker.
//
// The picker is reader-templated exactly so it can be tested here with no game.
// ============================================================
// ================================================================
// Ubel::PreviewScalarValue — the layout half of the struct preview
//
// The byte-blind decoder cannot tell 3 doubles from 6 floats, because size does
// not determine member width and neither does the engine version — one UE5 game
// holds fields of both. The only thing that settles it is the property's OWN
// declared width, which is what this reads. Everything below is the case the
// byte-blind tests leave asserted as a known gap.
// ================================================================
// ================================================================
// Ubel::ClassifyBoolLayout — [A3-BOOL-NATIVE-NOWRITE]. A mask published only for a single bit
// would deliver a NATIVE bool (FieldMask 0xFF) as "no mask", indistinguishable from a missed
// probe, and the UI's write would be a no-op that printed "Written".
// ================================================================
static void Test_Ubel_ClassifyBoolLayout() {
    std::printf("Test_Ubel_ClassifyBoolLayout\n");
    using Ubel::BoolLayout;
    // The REAL native layout. Every engine's SetBoolSize (PropertyBool.cpp, 4.11 → 5.8, and the
    // UE4-era UBoolProperty) does `if (bIsNativeBool) { ByteMask = true; FieldMask = 255; }`, so
    // ByteMask is 0x01, NOT 0xFF. Pinning {1,0,FF,FF}, a tuple no engine writes, would have the
    // classifier refuse every native bool on a real game.
    EXPECT("native: 1 / 0 / 01 / FF (SetBoolSize)", Ubel::ClassifyBoolLayout(1, 0, 0x01, 0xFF) == BoolLayout::Native);
    // ByteMask is held strict: an all-FF read is what a probe landing on 0xFF fill presents,
    // and no engine writes it for a bool.
    EXPECT("1 / 0 / FF / FF is NOT native (no engine writes it)",
           Ubel::ClassifyBoolLayout(1, 0, 0xFF, 0xFF) == BoolLayout::Unresolved);
    EXPECT("native layout at a non-zero byte offset is not native",
           Ubel::ClassifyBoolLayout(1, 2, 0x01, 0xFF) == BoolLayout::Unresolved);
    EXPECT("packed: one bit",         Ubel::ClassifyBoolLayout(1, 0, 0x04, 0x04) == BoolLayout::Packed);
    EXPECT("packed: bit 7",           Ubel::ClassifyBoolLayout(1, 3, 0x80, 0x80) == BoolLayout::Packed);
    EXPECT("all-zero (a missed probe) is UNRESOLVED, never native",
           Ubel::ClassifyBoolLayout(0, 0, 0, 0) == BoolLayout::Unresolved);
    EXPECT("FieldSize 1 but mask 0 is unresolved", Ubel::ClassifyBoolLayout(1, 0, 0, 0) == BoolLayout::Unresolved);
    EXPECT("two bits is not a bool mask", Ubel::ClassifyBoolLayout(1, 0, 0x06, 0x06) == BoolLayout::Unresolved);
    EXPECT("a wider native bool is not the 1-byte layout", Ubel::ClassifyBoolLayout(4, 0, 0xFF, 0xFF) == BoolLayout::Unresolved);
    EXPECT("FF mask at a non-zero byte offset is not native", Ubel::ClassifyBoolLayout(1, 2, 0xFF, 0xFF) == BoolLayout::Unresolved);
}

// ================================================================
// Ubel::ClassifyOptionalLayout -- [A2-TOPTIONAL-INTRUSIVE]. UE's CalcSize, matched exactly:
// intrusive == sizeof(T); trailing flag == Align(sizeof(T) + 1, alignof(T)); anything else refused.
// ================================================================
static void Test_Ubel_ClassifyOptionalLayout() {
    std::printf("Test_Ubel_ClassifyOptionalLayout\n");
    using Ubel::OptionalLayout;
    using Ubel::ClassifyOptionalLayout;
    // Intrusive: the optional IS sizeof(T).
    EXPECT("intrusive TArray / FString (5.5+): 16 == 16", ClassifyOptionalLayout(16, 16, 8) == OptionalLayout::Intrusive);
    EXPECT("intrusive non-nullable object: 8 == 8",      ClassifyOptionalLayout(8, 8, 8) == OptionalLayout::Intrusive);
    // Trailing flag: Align(sizeof(T) + 1, alignof(T)).
    EXPECT("TOptional<int32>: Align(5,4) = 8",           ClassifyOptionalLayout(8, 4, 4) == OptionalLayout::TrailingFlag);
    EXPECT("TOptional<UObject*>: Align(9,8) = 16",       ClassifyOptionalLayout(16, 8, 8) == OptionalLayout::TrailingFlag);
    EXPECT("TOptional<FString> (5.3/5.4): Align(17,8) = 24", ClassifyOptionalLayout(24, 16, 8) == OptionalLayout::TrailingFlag);
    EXPECT("TOptional<FName> (5.3/5.4): Align(9,4) = 12", ClassifyOptionalLayout(12, 8, 4) == OptionalLayout::TrailingFlag);
    EXPECT("TOptional<uint8>: Align(2,1) = 2",           ClassifyOptionalLayout(2, 1, 1) == OptionalLayout::TrailingFlag);
    EXPECT("TOptional<FVector> UE5 (doubles): Align(25,8) = 32", ClassifyOptionalLayout(32, 24, 8) == OptionalLayout::TrailingFlag);
    EXPECT("TOptional<FVector> UE4 (floats): Align(13,4) = 16",  ClassifyOptionalLayout(16, 12, 4) == OptionalLayout::TrailingFlag);
    // Refused.
    EXPECT("a size fitting neither layout is Unknown",   ClassifyOptionalLayout(20, 8, 8) == OptionalLayout::Unknown);
    EXPECT("a loose 'bigger than T' is NOT a trailing flag", ClassifyOptionalLayout(40, 16, 8) == OptionalLayout::Unknown);
    EXPECT("an unknown alignment cannot prove a trailing flag", ClassifyOptionalLayout(24, 16, 0) == OptionalLayout::Unknown);
    EXPECT("a non-power-of-two alignment is refused",    ClassifyOptionalLayout(24, 16, 3) == OptionalLayout::Unknown);
    EXPECT("an unresolved value size is Unknown",        ClassifyOptionalLayout(16, 0, 8) == OptionalLayout::Unknown);
    EXPECT("a zero optional size is Unknown",            ClassifyOptionalLayout(0, 8, 8) == OptionalLayout::Unknown);
    // TOptional<TLazyObjectPtr>. FLazyObjectPtr is FWeakObjectPtr {int32, int32}
    // (+ the pre-5.3 int32 TagAtLastTest) + a bare FGuid -- alignof 4 in every era.
    EXPECT("TOptional<TLazyObjectPtr> 5.3+: Align(0x19,4) = 0x1C", ClassifyOptionalLayout(0x1C, 0x18, 4) == OptionalLayout::TrailingFlag);
    EXPECT("TOptional<TLazyObjectPtr> 5.2:  Align(0x1D,4) = 0x20", ClassifyOptionalLayout(0x20, 0x1C, 4) == OptionalLayout::TrailingFlag);
    EXPECT("Scharf: alignof(FLazyObjectPtr) is 4, not 8",
           Scharf::RequiredAlignment("LazyObjectProperty", 0x18, false) == 4);
}

static void Test_Ubel_PreviewScalarValue() {
    std::printf("Test_Ubel_PreviewScalarValue\n");

    // --- The LWC case, member by member. 8 bytes read as a double, not two floats.
    {
        double d = 1234.5;
        uint8_t b[8]; memcpy(b, &d, 8);
        EXPECT("DoubleProperty reads all 8 bytes",
               Ubel::PreviewScalarValue("DoubleProperty", b, 8) == "1234.5");
        // The SAME bytes as a float are the garbage a byte-blind read prints. Asserting
        // this pins that width comes from the property, never from the buffer.
        EXPECT("FloatProperty at width 4 is a different, wrong reading",
               Ubel::PreviewScalarValue("FloatProperty", b, 4) != "1234.5");
    }
    {
        double d = -678.25;
        uint8_t b[8]; memcpy(b, &d, 8);
        EXPECT("negative double", Ubel::PreviewScalarValue("DoubleProperty", b, 8) == "-678.25");
    }

    // --- Float stays float.
    {
        float f = 90.0f;
        uint8_t b[4]; memcpy(b, &f, 4);
        EXPECT("FloatProperty", Ubel::PreviewScalarValue("FloatProperty", b, 4) == "90");
    }

    // --- Integers, signed and unsigned, at their real widths. A UInt32 holding
    //     0xFFFFFFFF must not print as -1: that is a sign leak.
    {
        uint8_t b[8] = {};
        int32_t i = -42; memcpy(b, &i, 4);
        EXPECT("IntProperty signed", Ubel::PreviewScalarValue("IntProperty", b, 4) == "-42");
        uint32_t u = 0xFFFFFFFFu; memcpy(b, &u, 4);
        EXPECT("UInt32Property is NOT sign-extended",
               Ubel::PreviewScalarValue("UInt32Property", b, 4) == "4294967295");
        int64_t i64 = -5000000000LL; memcpy(b, &i64, 8);
        EXPECT("Int64Property", Ubel::PreviewScalarValue("Int64Property", b, 8) == "-5000000000");
        int16_t i16 = -300; memcpy(b, &i16, 2);
        EXPECT("Int16Property", Ubel::PreviewScalarValue("Int16Property", b, 2) == "-300");
    }

    // --- Bool / byte.
    {
        uint8_t b[1] = { 0 };
        EXPECT("BoolProperty false", Ubel::PreviewScalarValue("BoolProperty", b, 1) == "false");
        b[0] = 1;
        EXPECT("BoolProperty true",  Ubel::PreviewScalarValue("BoolProperty", b, 1) == "true");
        b[0] = 200;
        EXPECT("ByteProperty",       Ubel::PreviewScalarValue("ByteProperty", b, 1) == "200");
    }

    // --- [INT8-PREVIEW] Int8Property is int8 in every engine, so its byte is SIGNED: the game holds
    //     -1 as 0xFF. Read through uint8_t it would preview 255. ByteProperty is the unsigned one-byte type
    //     and must stay so -- the rule is not "every one-byte value is signed".
    {
        uint8_t b[1] = { 0xFF };
        EXPECT("Int8Property 0xFF is -1, not 255",  Ubel::PreviewScalarValue("Int8Property", b, 1) == "-1");
        b[0] = 0x80;
        EXPECT("Int8Property 0x80 is -128",         Ubel::PreviewScalarValue("Int8Property", b, 1) == "-128");
        b[0] = 0x7F;
        EXPECT("Int8Property 0x7F is 127",          Ubel::PreviewScalarValue("Int8Property", b, 1) == "127");
        b[0] = 0xFF;
        EXPECT("ByteProperty 0xFF stays 255",       Ubel::PreviewScalarValue("ByteProperty", b, 1) == "255");
    }

    // --- [A2-STRUCT-PREVIEW-BOOLMASK] packed bools read THEIR bit, not the byte. A physics actor's
    //     bSimulatedPhysicSleep (0x01) and bRepPhysics (0x02) share a byte; both previewed "true".
    {
        uint8_t b[1] = { 0x02 };                     // bit 1 set, bit 0 clear
        EXPECT("packed bool, its bit set",   Ubel::PreviewScalarValue("BoolProperty", b, 1, 0x02) == "true");
        EXPECT("packed bool, its bit clear", Ubel::PreviewScalarValue("BoolProperty", b, 1, 0x01) == "false");
        // Mask 0 is UNRESOLVED, not "no bits": the whole byte, never a bare (p & 0) == false.
        EXPECT("mask 0 falls back to the byte", Ubel::PreviewScalarValue("BoolProperty", b, 1, 0) == "true");
        uint8_t z[1] = { 0x00 };
        EXPECT("mask 0, zero byte",          Ubel::PreviewScalarValue("BoolProperty", z, 1, 0) == "false");
        uint8_t one[1] = { 0x01 };
        EXPECT("native mask 0xFF",           Ubel::PreviewScalarValue("BoolProperty", one, 1, 0xFF) == "true");
    }

    // --- Impure types return "" so the caller supplies them. This is the seam that
    //     keeps the function pure and therefore testable at all.
    {
        uint8_t b[16] = {};
        EXPECT("NameProperty is deferred",   Ubel::PreviewScalarValue("NameProperty", b, 8).empty());
        EXPECT("ObjectProperty is deferred", Ubel::PreviewScalarValue("ObjectProperty", b, 8).empty());
        EXPECT("unknown type is deferred",   Ubel::PreviewScalarValue("SomeFutureProperty", b, 8).empty());
    }

    // --- A width the property does not have must NOT be guessed at.
    {
        uint8_t b[8] = {};
        EXPECT("DoubleProperty at width 4 is refused",
               Ubel::PreviewScalarValue("DoubleProperty", b, 4).empty());
        EXPECT("null buffer is refused", Ubel::PreviewScalarValue("FloatProperty", nullptr, 4).empty());
    }

    // --- FormatPreviewNumber: readable over the human range, %g only outside it.
    EXPECT("zero",             Ubel::FormatPreviewNumber(0.0) == "0");
    EXPECT("trailing zeros trimmed", Ubel::FormatPreviewNumber(2245.0) == "2245");
    EXPECT("one decimal kept", Ubel::FormatPreviewNumber(129.7) == "129.7");
    EXPECT("no scientific in the human range",
           Ubel::FormatPreviewNumber(18328.64).find('e') == std::string::npos);
    EXPECT("scientific past the human range",
           Ubel::FormatPreviewNumber(1e20).find('e') != std::string::npos);
}

// ================================================================
// Ubel::InterpretStructBytes / LooksLikeVtablePointer
//
// Skipping 8 bytes whenever size > 8, on the theory that structs start with a
// vtable, is true for FGameplayAttributeData (GAS declares a virtual destructor),
// false for nearly every other USTRUCT — and the cost is a SILENT DROP of leading
// members, which is worse than garbage because it looks right.
//
// The four cases below each catch a different wrong rule, and that is the point:
// a rule aimed at only one of them breaks another. In particular "just delete the
// 8-byte skip" passes the first two and BREAKS the third.
// ================================================================
static void Test_Ubel_InterpretStructBytes() {
    std::printf("Test_Ubel_InterpretStructBytes\n");

    auto putF = [](uint8_t* p, int i, float v) { memcpy(p + i * 4, &v, 4); };

    // --- 1. FVector3f: 12 B, 3 floats.
    //     An unconditional skip (floatStart=8) leaves ONE number, the LAST component.
    {
        uint8_t b[12];
        putF(b, 0, 1.0f); putF(b, 1, 2.0f); putF(b, 2, 6203.0f);
        EXPECT("FVector3f keeps all three components",
               Ubel::InterpretStructBytes(b, 12) == "f:[1.0000, 2.0000, 6203.0000]");
    }

    // --- 2. FLinearColor: 16 B, 4 floats. An unconditional skip drops R and G entirely.
    {
        uint8_t b[16];
        putF(b, 0, 0.25f); putF(b, 1, 0.5f); putF(b, 2, 0.75f); putF(b, 3, 1.0f);
        EXPECT("FLinearColor keeps R and G",
               Ubel::InterpretStructBytes(b, 16) == "f:[0.2500, 0.5000, 0.7500, 1.0000]");
    }

    // --- 3. THE GUARD: FGameplayAttributeData really does carry a vtable.
    //     If the skip is deleted outright this yields the two pointer halves
    //     followed by the values, which "looks" right on cases 1 and 2 and
    //     quietly ruins every GAS attribute preview.
    {
        uint8_t b[16];
        uint64_t vt = 0x00007FF6A1B2C3D0ULL;   // module-range, 8-aligned
        memcpy(b, &vt, 8);
        putF(b, 2, 100.0f); putF(b, 3, 75.0f);
        EXPECT("GAS attribute still skips its real vtable",
               Ubel::InterpretStructBytes(b, 16) == "f:[100.0000, 75.0000]");
        EXPECT("...and the pointer is recognised as one",
               Ubel::LooksLikeVtablePointer(b, 16));
    }

    // --- 4. The gate must REJECT non-pointers, or case 3 is passing by luck.
    //     Each of these is the first 8 bytes of a real struct that has no vtable.
    {
        uint8_t b[8];
        putF(b, 0, 1.0f); putF(b, 1, 2.0f);
        EXPECT("two floats are not a vtable pointer", !Ubel::LooksLikeVtablePointer(b, 8));

        double d = 1234.5;                       // UE5 LWC FVector's X
        memcpy(b, &d, 8);
        EXPECT("a double is not a vtable pointer", !Ubel::LooksLikeVtablePointer(b, 8));

        uint64_t tiny = 0x1234ULL;   // small integer member ("small" is a Win32 macro: rpcndr.h #define small char)
        memcpy(b, &tiny, 8);
        EXPECT("a small integer is not a vtable pointer", !Ubel::LooksLikeVtablePointer(b, 8));

        uint64_t unaligned = 0x00007FF6A1B2C3D1ULL;
        memcpy(b, &unaligned, 8);
        EXPECT("an unaligned address is not a vtable pointer",
               !Ubel::LooksLikeVtablePointer(b, 8));

        uint64_t kernel = 0xFFFF800000000000ULL;
        memcpy(b, &kernel, 8);
        EXPECT("a kernel-range address is not a vtable pointer",
               !Ubel::LooksLikeVtablePointer(b, 8));
    }

    // --- 5. Honest fallback: nothing decodable must yield "", not a number.
    {
        uint8_t zeros[16] = {};
        EXPECT("all-zero struct yields no hint", Ubel::InterpretStructBytes(zeros, 16).empty());
        EXPECT("too small yields no hint", Ubel::InterpretStructBytes(zeros, 2).empty());
        uint8_t big[128] = {};
        big[0] = 1;
        EXPECT("beyond 16 floats yields no hint", Ubel::InterpretStructBytes(big, 128).empty());
    }

    // --- 6. DOCUMENTED GAP, asserted so it cannot be
    //     mistaken for covered: a 24-byte LWC FVector is 3 doubles, but the bytes
    //     cannot say that, so this decodes 6 floats. Only the reflected
    //     layout can settle 3-doubles vs 6-floats.
    {
        uint8_t b[24];
        double xyz[3] = { 1234.5, -678.25, 90.0 };
        memcpy(b, xyz, 24);
        std::string got = Ubel::InterpretStructBytes(b, 24);
        EXPECT("LWC vector no longer eats X (skip is gated)", !got.empty());
        // Six values, not four: the leading double is not swallowed. Still
        // wrong values — that is the layout half, not this one.
        EXPECT("LWC still decodes as 6 floats (layout half outstanding)",
               std::count(got.begin(), got.end(), ',') == 5);
    }
}

// ================================================================
// Aura::StructPathGuard
//
// ONE unordered_set threaded through ScanForValue's whole per-class struct walk
// and never erased turns the cycle guard into a global dedupe: only the FIRST
// field of a given UScriptStruct type in a class contributes leaves, and every
// later one is dropped subtree and all, ACROSS UNRELATED BRANCHES. An ordinary
// actor would index `Location` but never `Velocity` / `Scale3D` / `Extent`;
// inside one FTransform, `Translation` would block `Scale3D`. Value Search would
// then report "no match" for a field that is right there — while Group Scan /
// Property-Search-Deep, which scope to the path, find it, which is the
// observable tell.
//
// The semantics live in a header-inline RAII type so this leaf target can pin
// them without a fake object pool. The two cases below are the entire contract, and
// they pull in opposite directions: a *sibling* re-entry MUST be allowed, a
// re-entry *along the active path* MUST NOT.
// ================================================================
static void Test_Aura_StructPathGuard() {
    std::printf("Test_Aura_StructPathGuard\n");

    const uintptr_t kVector    = 0x1000;   // pretend UScriptStruct addresses
    const uintptr_t kTransform = 0x2000;

    std::unordered_set<uintptr_t> path;

    // --- 1. SIBLINGS: the same struct type twice, sequentially. Both must enter.
    //     This is the global-dedupe hazard: with a whole-walk set the second one is refused.
    {
        Aura::StructPathGuard g1(path, kVector);
        EXPECT("first FVector enters", g1.Entered());
    }
    EXPECT("path empty after scope exit", path.empty());
    {
        Aura::StructPathGuard g2(path, kVector);
        EXPECT("SIBLING FVector also enters (A3)", g2.Entered());
    }

    // --- 2. NESTED, DIFFERENT TYPES: FTransform { FVector Translation, ... }.
    //     The inner FVector must enter, and on leaving it the *sibling*
    //     FVector Scale3D must still be able to enter while FTransform is held.
    {
        Aura::StructPathGuard t(path, kTransform);
        EXPECT("FTransform enters", t.Entered());
        {
            Aura::StructPathGuard v1(path, kVector);
            EXPECT("Translation enters inside FTransform", v1.Entered());
        }
        {
            Aura::StructPathGuard v2(path, kVector);
            EXPECT("Scale3D enters inside the SAME FTransform (A3)", v2.Entered());
        }
        EXPECT("FTransform still held while siblings come and go",
               path.count(kTransform) == 1);
    }
    EXPECT("path empty after FTransform scope", path.empty());

    // --- 3. TRUE CYCLE: re-entering a struct already ON the path is refused.
    //     Negative control for case 1 — if the guard allowed this, a
    //     self-referential USTRUCT would recurse until the stack died, and
    //     "siblings work" would be passing for the wrong reason.
    {
        Aura::StructPathGuard outer(path, kVector);
        EXPECT("outer FVector enters", outer.Entered());
        {
            Aura::StructPathGuard inner(path, kVector);
            EXPECT("re-entry ALONG THE PATH is refused", !inner.Entered());
        }
        // The refused guard must not have erased the outer one's entry on
        // destruction — that would reopen the cycle one level up.
        EXPECT("refused guard did not release the outer entry",
               path.count(kVector) == 1);
    }
    EXPECT("path empty at the end", path.empty());
}

static void Test_VersionMarkers() {
    using DynOff::IsReorderedFUObjectItem57;
    using DynOff::IsVirtualDtorFFieldClass58;

    // The raise-only ladder must reach past 507: a string-stripped UE 5.8 title would
    // otherwise badge as 5.7 -- the 507 predicate is satisfied by a 5.8 binary too,
    // because FUObjectItem is byte-identical between them.

    // --- 5.7 reorder: the OFFSET is the signal, the size is a sanity bound ---
    EXPECT("A4: 5.7 Shipping (24B @ +0x08)",     IsReorderedFUObjectItem57(0x08, 24));
    EXPECT("A4: 5.7 Development (32B @ +0x08)",  IsReorderedFUObjectItem57(0x08, 32));
    EXPECT("A4: 5.7 Test (40B @ +0x08)",         IsReorderedFUObjectItem57(0x08, 40));

    // ⚠ THE SIZE GAP. Pinning the size to ==24 would silently exclude every stripped
    // 5.7+ Development or Test build from the raise. Assert that both qualify, and
    // that they are exactly the sizes Lineal advertises for the reordered layout.
    for (int st : Lineal::kItemStrideCandidates) {
        if (st == 16 || st == 20) continue;   // pre-5.7 classic / Avowed packed
        EXPECT("A4: every post-reorder candidate size qualifies for the 5.7 raise",
               IsReorderedFUObjectItem57(0x08, st));
    }

    // --- what must NOT raise ---
    // Avowed: a CUSTOM 20-byte packed UE5.3 item. Object is at +0x00
    // (docs/avowed-gobjects-fix.md), so the offset test excludes it by itself -- the size
    // guard is not the discriminator.
    EXPECT("A4: Avowed 20B @ +0x00 is not a version signal",
           !IsReorderedFUObjectItem57(0x00, 20));
    EXPECT("A4: ...and would not be even if its size were 24",
           !IsReorderedFUObjectItem57(0x00, 24));
    EXPECT("A4: classic 16B @ +0x00 does not raise", !IsReorderedFUObjectItem57(0x00, 16));
    EXPECT("A4: an implausible size at the right offset still does not raise",
           !IsReorderedFUObjectItem57(0x08, 48));
    EXPECT("A4: a zero/undetected item is not a signal", !IsReorderedFUObjectItem57(0x08, 0));

    // --- 5.8: FFieldClass::Name moved 0x00 -> 0x08 when ~FFieldClass() became virtual ---
    EXPECT("A4: Name@+0x08 = UE5.8+",  IsVirtualDtorFFieldClass58(0x08));
    // ⚠ 0x00 is the PRE-PROBE DEFAULT as well as the <=5.7 answer, so it must never raise:
    // a game whose probe never ran would otherwise be indistinguishable from a real 5.7.
    EXPECT("A4: Name@+0x00 (<=5.7, and the pre-probe default) does not raise",
           !IsVirtualDtorFFieldClass58(0x00));
    // -1 is what PickFFieldClassNameOffset returns when NEITHER candidate matched. It is
    // never latched, but assert it cannot raise in case that ever changes.
    EXPECT("A4: a failed probe (-1) does not raise", !IsVirtualDtorFFieldClass58(-1));
    EXPECT("A4: no other offset raises", !IsVirtualDtorFFieldClass58(0x10));
    // [VND10-A1] A licensee Name at +0x30 (Phantom Blade Zero, a 5.7) carries no 5.8 vfptr.
    EXPECT("A4: the licensee +0x30 does not raise", !IsVirtualDtorFFieldClass58(0x30));

    // --- the two markers are INDEPENDENT: a 5.8 binary satisfies BOTH, which is exactly
    //     why 507 alone is not enough to stop at the right version. ---
    EXPECT("A4: a 5.8 Shipping binary satisfies the 5.7 predicate too",
           IsReorderedFUObjectItem57(0x08, 24) && IsVirtualDtorFFieldClass58(0x08));
    EXPECT("A4: a genuine 5.7 satisfies only the first",
           IsReorderedFUObjectItem57(0x08, 24) && !IsVirtualDtorFFieldClass58(0x00));
}

static void Test_FFieldClassName_Probe() {
    std::printf("\n[DynOff::PickFFieldClassNameOffset]\n");

    // <=5.7: Name at +0x00. Must pick 0x00 — this is the no-regression case, and
    // 0x08 must never even be consulted (on 5.7 it holds EClassFlags).
    {
        int consulted = 0;
        auto r = DynOff::PickFFieldClassNameOffset([&](int off) -> std::string {
            ++consulted;
            return off == 0x00 ? "IntProperty" : "SHOULD-NOT-BE-READ";
        });
        EXPECT("5.7 layout picks +0x00", r == 0x00);
        EXPECT("5.7 layout short-circuits", consulted == 1);
    }

    // 5.8: +0x00 is the low dword of a vtable pointer, which decodes to junk or
    // an empty string; the real name is at +0x08.
    {
        auto r = DynOff::PickFFieldClassNameOffset([](int off) -> std::string {
            return off == 0x08 ? "ObjectProperty" : std::string();
        });
        EXPECT("5.8 layout picks +0x08", r == 0x08);
    }

    // The exact 5.8 observation: FName index taken from vtable bits resolved to a
    // real but wrong name. It must not contain "Property" or the 0x00 arm wins.
    {
        auto r = DynOff::PickFFieldClassNameOffset([](int off) -> std::string {
            return off == 0x08 ? "BoolProperty" : "None";
        });
        EXPECT("junk 'None' at +0x00 rejected", r == 0x08);
    }

    // Neither candidate plausible -> -1, so the caller keeps scanning other
    // struct offsets rather than latching a wrong pair.
    {
        auto r = DynOff::PickFFieldClassNameOffset([](int) { return std::string("Actor"); });
        EXPECT("no candidate -> -1", r == -1);
    }

    // Suffix, not substring, on the 0x08 arm. "PropertyBag" contains "Property"
    // but is not a field-class name; accepting it would let garbage latch +0x08
    // on a <=5.7 build, the one way the 0x08 arm can misfire there.
    {
        auto r = DynOff::PickFFieldClassNameOffset([](int off) -> std::string {
            return off == 0x08 ? "PropertyBag" : std::string();
        });
        EXPECT("0x08 arm requires the SUFFIX", r == -1);
    }

    // [VND10-A1] The stock picker never reads a licensee offset: a class whose name only +0x30 holds is no answer.
    {
        bool readLicensee = false;
        auto r = DynOff::PickFFieldClassNameOffset([&](int off) -> std::string {
            if (off == 0x30) readLicensee = true;
            return off == 0x30 ? "IntProperty" : std::string();
        });
        EXPECT("stock picker: a name at +0x30 alone -> -1", r == -1);
        EXPECT("stock picker: +0x30 is never consulted", !readLicensee);
    }
    // The licensee picker reads +0x30 only, by suffix.
    {
        bool readStock = false;
        auto r = DynOff::PickFFieldClassNameOffsetLicensee([&](int off) -> std::string {
            if (off == 0x00 || off == 0x08) readStock = true;
            return off == 0x30 ? "BoolProperty" : "IntProperty";
        });
        EXPECT("licensee picker: Phantom Blade Zero's +0x30", r == 0x30);
        EXPECT("licensee picker: +0x00 / +0x08 are never consulted", !readStock);
        auto bag = DynOff::PickFFieldClassNameOffsetLicensee([](int) { return std::string("PropertyBag"); });
        EXPECT("licensee picker: requires the SUFFIX", bag == -1);
        auto bare = DynOff::PickFFieldClassNameOffsetLicensee([](int) { return std::string("Property"); });
        EXPECT("licensee picker: bare 'Property' -> -1", bare == -1);
        auto none = DynOff::PickFFieldClassNameOffsetLicensee([](int) { return std::string(); });
        EXPECT("licensee picker: nothing -> -1", none == -1);
    }

    // [VND13-B5] Borderlands 4 (RE-UE4SS's MemberVariableLayout.ini): Name at +0x00, a value that is no name at +0x08,
    // a pointer at +0x30. Every reading resolves to a *Property here, the worst case: +0x00 must still answer alone.
    {
        std::string read;
        auto r = DynOff::PickFFieldClassNameOffset([&](int off) -> std::string {
            read += std::to_string(off) + " ";
            return off == 0x00 ? "StructProperty" : off == 0x08 ? "ArrayProperty" : "IntProperty";
        });
        EXPECT("VND13-B5: Borderlands 4's FFieldClass picks +0x00", r == 0x00);
        EXPECT("VND13-B5: ...reading +0x00 alone, never +0x08 or the licensee +0x30", read == "0 ");
    }

    EXPECT("suffix: IntProperty",   DynOff::LooksLikeFieldClassName("IntProperty"));
    EXPECT("suffix: ObjectProperty", DynOff::LooksLikeFieldClassName("ObjectProperty"));
    EXPECT("suffix: bare 'Property' too short", !DynOff::LooksLikeFieldClassName("Property"));
    EXPECT("suffix: prefix-only rejected", !DynOff::LooksLikeFieldClassName("PropertyBag"));
    EXPECT("suffix: empty rejected",  !DynOff::LooksLikeFieldClassName(""));
    EXPECT("suffix: overlong rejected",
           !DynOff::LooksLikeFieldClassName(std::string(60, 'x') + "Property"));
}

// Voll — pipe-accept capacity logging policy ([PIPEBUSY-2026-08-18]). The accept loop
// runs on one thread; the policy is pure so it can be pinned here (no target compiles
// Fern.cpp). The load-bearing invariant is the state machine: ERROR_PIPE_BUSY logs ONCE
// on entry and ONCE on recovery, everything else ALWAYS logs ERROR, and the latch never
// hides a different-errno failure.
static void Test_Voll_CapacityLoggingPolicy() {
    // A different, unexpected errno ALWAYS logs ERROR — regardless of the latch state.
    {
        bool at = false;
        EXPECT("access-denied -> Error", Voll::OnCreateFailure(ERROR_ACCESS_DENIED, at) == Voll::AcceptLog::Error);
        EXPECT("Error leaves latch clear", at == false);
    }

    // ERROR_PIPE_BUSY: announce once, then stay silent while it holds.
    {
        bool at = false;
        EXPECT("first busy -> EnterCapacity",  Voll::OnCreateFailure(ERROR_PIPE_BUSY, at) == Voll::AcceptLog::EnterCapacity);
        EXPECT("latch now set",                at == true);
        EXPECT("second busy -> None",          Voll::OnCreateFailure(ERROR_PIPE_BUSY, at) == Voll::AcceptLog::None);
        EXPECT("third busy -> None",           Voll::OnCreateFailure(ERROR_PIPE_BUSY, at) == Voll::AcceptLog::None);
        EXPECT("still at capacity",            at == true);

        // Recovery: exactly one line, then quiet.
        EXPECT("success -> RecoverCapacity",   Voll::OnCreateSuccess(at) == Voll::AcceptLog::RecoverCapacity);
        EXPECT("latch cleared on recovery",    at == false);
        EXPECT("next success -> None",         Voll::OnCreateSuccess(at) == Voll::AcceptLog::None);
    }

    // Ordinary success while NOT at capacity is silent (no spurious "slot freed").
    {
        bool at = false;
        EXPECT("plain success -> None", Voll::OnCreateSuccess(at) == Voll::AcceptLog::None);
        EXPECT("latch stays clear",     at == false);
    }

    // ADVERSARIAL: a different-errno failure DURING the at-capacity state still logs ERROR
    // and does NOT clear the latch — so the eventual recovery line still fires exactly once
    // and the genuine error is never suppressed.
    {
        bool at = false;
        EXPECT("busy -> EnterCapacity", Voll::OnCreateFailure(ERROR_PIPE_BUSY, at) == Voll::AcceptLog::EnterCapacity);
        EXPECT("other errno mid-capacity -> Error",
               Voll::OnCreateFailure(ERROR_INVALID_PARAMETER, at) == Voll::AcceptLog::Error);
        EXPECT("latch survives the unrelated error", at == true);
        EXPECT("recovery still fires once", Voll::OnCreateSuccess(at) == Voll::AcceptLog::RecoverCapacity);
    }
}

// A byte-width enum member must read UNSIGNED so the UHT MAX=255 sentinel
// (and any enumerator >= 128) matches the UEnum table instead of sign-extending to a
// negative int. Wider widths keep their natural signedness (matching the array-enum
// sibling). Negative control: reverting ReadEnumRawValue's `case 1` to int8_t fails the
// 0xFF / 0x80 rows.
static void Test_Ubel_ReadEnumRawValue() {
    uint8_t b_ff = 0xFF, b_80 = 0x80, b_7f = 0x7F;
    EXPECT_EQ_U64("byte 0xFF unsigned -> 255", Ubel::ReadEnumRawValue(&b_ff, 1), 255);
    EXPECT_EQ_U64("byte 0x80 unsigned -> 128", Ubel::ReadEnumRawValue(&b_80, 1), 128);
    EXPECT_EQ_U64("byte 0x7F -> 127",          Ubel::ReadEnumRawValue(&b_7f, 1), 127);

    // Wider widths: natural signedness — a negative int16 stays negative.
    uint8_t neg16[2] = { 0xFF, 0xFF };            // int16 -1
    EXPECT("int16 0xFFFF -> -1", Ubel::ReadEnumRawValue(neg16, 2) == -1);
    uint8_t v16[2] = { 0x00, 0x01 };              // int16 256
    EXPECT_EQ_U64("int16 0x0100 -> 256", Ubel::ReadEnumRawValue(v16, 2), 256);
    uint8_t v32[4] = { 0x00, 0x00, 0x00, 0x01 };  // int32 0x01000000
    EXPECT_EQ_U64("int32 -> 0x01000000", Ubel::ReadEnumRawValue(v32, 4), 0x01000000);
    uint8_t v64[8] = { 0,0,0,0,0,0,0,1 };         // int64 0x0100000000000000
    EXPECT_EQ_U64("int64 -> high byte", Ubel::ReadEnumRawValue(v64, 8), 0x0100000000000000ULL);

    // Guards: null and unusual size are 0, never a crash.
    EXPECT_EQ_U64("null -> 0",   Ubel::ReadEnumRawValue(nullptr, 1), 0);
    EXPECT_EQ_U64("size 3 -> 0", Ubel::ReadEnumRawValue(&b_ff, 3), 0);

    // With its name: a negative that names nothing is asked for again as the unsigned number of its width.
    const auto named = [](int64_t v) { return std::string(v == 65535 ? "Max" : v == -2 ? "Low" : v == 65533 ? "High" : v == 4294967295 ? "All" : ""); };
    const auto read = [&](std::initializer_list<uint8_t> bytes) {
        std::string name;
        const int64_t raw = Ubel::ReadEnumNamed(bytes.begin(), static_cast<int32_t>(bytes.size()), named, name);
        return std::to_string(raw) + " " + name;
    };
    EXPECT_EQ_STR("uint16 0xFFFF finds its name", read({ 0xFF, 0xFF }), "65535 Max");
    EXPECT_EQ_STR("a negative that names something stays one", read({ 0xFE, 0xFF }), "-2 Low");
    EXPECT_EQ_STR("uint16 0xFFFD", read({ 0xFD, 0xFF }), "65533 High");
    EXPECT_EQ_STR("one that names nothing either way stays signed", read({ 0xF0, 0xFF }), "-16 ");
    EXPECT_EQ_STR("uint32 0xFFFFFFFF", read({ 0xFF, 0xFF, 0xFF, 0xFF }), "4294967295 All");
    EXPECT_EQ_STR("eight bytes have no wider reading", read({ 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF }), "-1 ");
    EXPECT_EQ_STR("a byte is unsigned already", read({ 0xFF }), "255 ");

    std::string none;
    const uint8_t flags[2] = { 0x01, 0x80 };
    EXPECT("one known to be unsigned is that number, named or not", Ubel::ReadEnumNamed(flags, 2, named, none, true) == 0x8001 && none.empty());

    // The integer a wide enum is stored as.
    const auto stored = [](int32_t size, const char* under) { return FieldInfo::StoredAs("EnumProperty", FieldInfo::WideEnumCode(size, under)); };
    EXPECT_EQ_STR("a byte stays an enum", stored(1, "ByteProperty"), "EnumProperty");
    EXPECT_EQ_STR("its underlying type", stored(4, "UInt32Property") + " " + stored(2, "UInt16Property") + " " + stored(8, "UInt64Property"), "UInt32Property UInt16Property UInt64Property");
    EXPECT_EQ_STR("none, or one of another size: signed", stored(2, "") + " " + stored(4, "ByteProperty") + " " + stored(8, ""), "Int16Property IntProperty Int64Property");
    EXPECT_EQ_STR("no integer has this size", stored(3, "IntProperty") + " " + stored(0, "") + " " + stored(70000, ""), "EnumProperty EnumProperty EnumProperty");
}

// The FString/FUtf8String count cap bounds a GARBAGE Count, not display length: a
// realistic long string (a 400-char description, which a 256 cap renders as "(empty)")
// is accepted, while empty/negative and garbage-huge counts are rejected.
// Negative control: dropping kMaxFStringChars back to 256 fails the 400 / cap rows.
static void Test_Ubel_IsPlausibleStringCount() {
    EXPECT("1 accepted",             Ubel::IsPlausibleStringCount(1));
    EXPECT("256 accepted",           Ubel::IsPlausibleStringCount(256));
    EXPECT("400 accepted (was empty)", Ubel::IsPlausibleStringCount(400));
    EXPECT("cap accepted",           Ubel::IsPlausibleStringCount(Ubel::kMaxFStringChars));
    EXPECT("0 rejected",             !Ubel::IsPlausibleStringCount(0));
    EXPECT("negative rejected",      !Ubel::IsPlausibleStringCount(-1));
    EXPECT("garbage count rejected", !Ubel::IsPlausibleStringCount(0x7FFFFFFF));
    EXPECT("just over cap rejected", !Ubel::IsPlausibleStringCount(Ubel::kMaxFStringChars + 1));
}

// The FNamePool block-offset-bits probe at testIdx=1 CANNOT distinguish 14 from 16 (both
// address chunk 0, offset 1*stride), so a detector built on it has a structurally
// unreachable 14-bit arm while it logs the outcome as a measurement. A block-boundary
// index DOES differ, but is unreliable for other reasons (see DetectBlockOffsetBits) —
// so the stock width is kept and this pins the impossibility. Negative control: if
// ComputeBlockProbe stopped masking, the idx-1 indistinguishable assertion flips.
static void Test_Serie_BlockBitsProbe() {
    const int stride = 2;
    EXPECT("idx1 16 vs 14 indistinguishable",
           Serie::BlockBitsAreIndistinguishable(1, 16, 14, stride));
    Serie::BlockProbe p16 = Serie::ComputeBlockProbe(1, 16, stride);
    Serie::BlockProbe p14 = Serie::ComputeBlockProbe(1, 14, stride);
    EXPECT("idx1 chunk 0 both",          p16.chunkIndex == 0 && p14.chunkIndex == 0);
    EXPECT("idx1 offset 1*stride both",  p16.chunkOffset == stride && p14.chunkOffset == stride);

    // At the 14-bit block boundary the widths DO diverge: 16 keeps it in chunk 0 at a
    // large offset, 14 rolls it into chunk 1 offset 0.
    const int32_t boundary = 1 << 14;  // 0x4000
    EXPECT("idx 0x4000 16 vs 14 distinguishes",
           !Serie::BlockBitsAreIndistinguishable(boundary, 16, 14, stride));
    Serie::BlockProbe b16 = Serie::ComputeBlockProbe(boundary, 16, stride);
    Serie::BlockProbe b14 = Serie::ComputeBlockProbe(boundary, 14, stride);
    EXPECT("idx 0x4000 @16 chunk 0",     b16.chunkIndex == 0);
    EXPECT_EQ_U64("idx 0x4000 @16 offset", b16.chunkOffset, (int64_t)boundary * stride);
    EXPECT("idx 0x4000 @14 chunk 1",     b14.chunkIndex == 1);
    EXPECT_EQ_U64("idx 0x4000 @14 offset 0", b14.chunkOffset, 0);

    // ⛔ THE GUARD. A probe at the first REAL entry boundary would not measure the width
    // either — index 3 is still indistinguishable — it would merely start succeeding,
    // printing a "confirmation" beside a number nobody measured.
    EXPECT("idx3 16 vs 14 ALSO indistinguishable",
           Serie::BlockBitsAreIndistinguishable(3, 16, 14, stride));
}

// The lowest non-zero FName index that is a real entry BOUNDARY. An FName index is a
// stride-quantised BYTE OFFSET, not an ordinal, so entry 0 ("None", prefix + 4 chars)
// swallows more than one stride unit and index 1 is ALWAYS interior to it — which is why
// a read of index 1 logs `FName[1]=''` on every game, at every build.
// Pinned against the block[0] bytes observed byte-identically on five games:
//   1E 01 | "None" | 10 03 | "ByteProperty" | C0 02 | "IntProperty" | 00 | 34 03 | "Bool…"
//   idx 0 ───────── idx 3 ─────────────────── idx 10 ──────────────────── idx 17
static void Test_Serie_FirstEntryAfterNone() {
    // Stock UE5: 2-byte header, chars at +2, stride 2 -> Align(2+4,2)/2 = 3.
    EXPECT_EQ_U64("stock -> 3",          Serie::FirstEntryAfterNone(2, 2), 3);
    // Hash-prefixed UE4.26 (FF7Re): [4B hash][2B header], chars at +6, stride 4
    // -> Align(6+4,4)/4 = 12/4 = 3. Same ANSWER, different arithmetic.
    EXPECT_EQ_U64("hash-prefixed -> 3",  Serie::FirstEntryAfterNone(6, 4), 3);

    // ⛔ THE CONTROL THAT MATTERS. Both stock layouts answer 3, which is exactly what
    // would make a hardcoded 3 look correct. An obfuscated fork that inserts a 2-byte tag
    // between header and chars (MindsEye, payloadGap=2 -> noneOffset 4) answers 4. If this
    // ever returns 3, the helper has been constant-folded back into the original bug.
    EXPECT_EQ_U64("payloadGap=2 -> 4",   Serie::FirstEntryAfterNone(4, 2), 4);

    // Index 1 is never the answer on any supported layout — the whole point.
    EXPECT("never 1 (stock)",            Serie::FirstEntryAfterNone(2, 2) != 1);
    EXPECT("never 1 (hash-prefixed)",    Serie::FirstEntryAfterNone(6, 4) != 1);
    EXPECT("never 1 (payloadGap=2)",     Serie::FirstEntryAfterNone(4, 2) != 1);

    // Unmeasured geometry must report "unknown", not a plausible-looking index: DetectStride
    // has two early returns (no chunk[0], no 'None') that leave noneOffset at -1.
    EXPECT_EQ_U64("unmeasured -> -1",    Serie::FirstEntryAfterNone(-1, 2), -1);
    EXPECT_EQ_U64("bad stride -> -1",    Serie::FirstEntryAfterNone(2, 0), -1);
}

// [UE4-WIDE-FNAME] UE 4.10-4.22 keep a name's charset in its entry's first int32: NameTypes.h (4.10 and 4.18 alike)
// declares `NAME_INDEX Index` first, with NAME_WIDE_MASK 0x1 and NAME_INDEX_SHIFT 1, and UnrealNames.cpp's
// AllocateNameEntry stores `(Index << NAME_INDEX_SHIFT) | wide` where Index is the slot the entry is stored at. Serie
// never read it, so every wide name decoded as narrow bytes: cut at its first zero byte, or rejected.
static void Test_Serie_UE4EntryIsWide() {
    std::printf("Test_Serie_UE4EntryIsWide\n");
    EXPECT("UE4WIDE: a wide entry's word, (slot << 1) | 1, is wide", Serie::UE4EntryIsWide((5 << 1) | 1, 5));
    EXPECT("UE4WIDE: at a slot past the first chunk too",
           Serie::UE4EntryIsWide((0x123456 << 1) | 1, 0x123456));
    EXPECT("UE4WIDE: an ANSI entry's word, slot << 1, is not", !Serie::UE4EntryIsWide(5 << 1, 5));
    // The rest of the word names the entry's own slot, so a set bit counts only beside it: a layout whose first int32
    // is something else keeps today's narrow read.
    EXPECT("UE4WIDE: a set bit beside another slot is not believed", !Serie::UE4EntryIsWide((6 << 1) | 1, 5));
    // The whole slot, not its low bits: a word that agrees only within a chunk (the element index GetEntry already
    // has) or only in 16 bits would let a non-stock first int32 with bit 0 set through once in 2^15, not 2^32.
    EXPECT("UE4WIDE: a slot that agrees only within the chunk is not believed",
           !Serie::UE4EntryIsWide(((5 + 0x4000) << 1) | 1, 5));
    EXPECT("UE4WIDE: a slot that agrees only in its low 16 bits is not believed",
           !Serie::UE4EntryIsWide(((5 + 0x10000) << 1) | 1, 5));
    EXPECT("UE4WIDE: a zeroed word is not wide", !Serie::UE4EntryIsWide(0, 1));
    EXPECT("UE4WIDE: an all-ones word is not wide for a real slot", !Serie::UE4EntryIsWide(-1, 5));
    static_assert(!Serie::UE4EntryIsWide(4 << 1, 4), "UE4EntryIsWide must be constexpr-evaluable");
}

// [UE4-WIDE-FNAME-CLEANCHECK] find_by_address's backward scan keeps a candidate only when its name and its class's name
// read as genuine. [UE4-WIDE-FNAME] decodes a pre-4.23 wide name whole, so a gate that refused every non-ASCII byte
// would send a Japanese-named sub-object to 'nearest'. It accepts well-formed UTF-8 -- and must still refuse what the
// DQ3 HD-2D false positive decodes to.
static void Test_Aura_IsCleanFName() {
    std::printf("Test_Aura_IsCleanFName\n");
    using Aura::IsCleanFName;
    // Accepted: ASCII as before, and a localized name in any plane.
    EXPECT("CLEANCHECK control: an ASCII name", IsCleanFName("BackgroundBlur"));
    EXPECT("CLEANCHECK control: a numbered ASCII name", IsCleanFName("Default__BP_Hero_C_3"));
    const wchar_t hpWide[] = { L'H', L'P', 0x4F53, 0x529B, 0 };   // "HP体力", the short CJK name IsImplausibleWideName keeps
    EXPECT("CLEANCHECK ⭐: a wide CJK name, decoded whole", IsCleanFName(Utf8Helpers::EncodeUtf16(hpWide, 4)));
    EXPECT("CLEANCHECK ⭐: katakana", IsCleanFName("\xE3\x82\xAB\xE3\x82\xBF\xE3\x82\xAB\xE3\x83\x8A"));   // カタカナ
    EXPECT("CLEANCHECK ⭐: a Latin-1 letter from a wide entry (Caf\xC3\xA9)", IsCleanFName("Caf\xC3\xA9"));
    EXPECT("CLEANCHECK: a supplementary-plane character, as EncodeUtf16 joins a pair",
           IsCleanFName("Name\xF0\x9F\x98\x80"));
    EXPECT("CLEANCHECK: a numbered wide name", IsCleanFName("\xE5\x89\xA3_1"));   // 剣_1
    EXPECT("CLEANCHECK: 256 bytes is the longest kept", IsCleanFName(std::string(256, 'A')));

    // The DQ3 HD-2D case the gate guards against: a value in raw heap, a junk header 0x20 before it whose name
    // decodes to 'Property??IntProperty' and whose ClassPrivate's name is an ASCII asset path read as UTF-16 -- 435
    // characters of mojibake. Serie::GetString returns "" for that decode; at full length it is also far past the cap.
    EXPECT("CLEANCHECK DQ3 ⭐: the junk object's name is refused ('?')", !IsCleanFName("Property??IntProperty"));
    EXPECT("CLEANCHECK DQ3 ⭐: what Serie returns for the mojibake class (\"\") is refused", !IsCleanFName(""));
    std::string path;
    while (path.size() < 870) path += "/Material/IMP_L_C01_Church_";
    path.resize(870);
    std::wstring moji(435, L'\0');
    for (size_t i = 0; i < 435; ++i)
        moji[i] = static_cast<wchar_t>(static_cast<uint8_t>(path[2 * i]) | (static_cast<uint8_t>(path[2 * i + 1]) << 8));
    EXPECT("CLEANCHECK DQ3: Serie's wide guard still drops the 435-unit mojibake",
           Utf8Helpers::IsImplausibleWideName(moji.data(), moji.size()));
    EXPECT("CLEANCHECK DQ3 ⭐: the 435-unit mojibake, were it decoded, is refused here too",
           !IsCleanFName(Utf8Helpers::EncodeUtf16(moji.data(), moji.size())));

    // Refused: what no decode of a real name produces.
    EXPECT("CLEANCHECK: 257 bytes", !IsCleanFName(std::string(257, 'A')));
    EXPECT("CLEANCHECK: a C0 control", !IsCleanFName("Na\x01me"));
    EXPECT("CLEANCHECK: a tab", !IsCleanFName("Na\tme"));
    EXPECT("CLEANCHECK: DEL", !IsCleanFName("Na\x7Fme"));
    EXPECT("CLEANCHECK: a C1 control (U+0085)", !IsCleanFName("Na\xC2\x85me"));
    EXPECT("CLEANCHECK control: U+00A0 is past the C1 block, and kept", IsCleanFName("Na\xC2\xA0me"));
    const wchar_t lone[] = { L'A', 0xD800, L'B', 0 };   // EncodeUtf16 turns a lone surrogate into '?'
    EXPECT("CLEANCHECK: a lone surrogate in a wide name", !IsCleanFName(Utf8Helpers::EncodeUtf16(lone, 3)));
    EXPECT("CLEANCHECK: a lone continuation byte", !IsCleanFName("Na\x80me"));
    EXPECT("CLEANCHECK: a truncated sequence", !IsCleanFName("Name\xE4\xBD"));
    EXPECT("CLEANCHECK: an overlong encoding", !IsCleanFName("Na\xC0\xAFme"));
    EXPECT("CLEANCHECK: a CESU-8 surrogate", !IsCleanFName("Na\xED\xA0\x80me"));
    EXPECT("CLEANCHECK: a raw Latin-1 byte (an ANSI decode Serie would have dropped)", !IsCleanFName("Caf\xE9"));
}

// The UE4 TNameEntryArray index guard must reject a NEGATIVE nameIndex
// (a poison 0xFFFFFFFF read into an int32 as -1), which under truncating division gives
// chunkIndex 0 / elemIndex -1 and derefs chunk + (-1)*8. Negative control: a guard that
// only bounds chunkIndex accepts -1 (chunkIndex 0).
static void Test_Serie_UE4NameIndexInBounds() {
    const int32_t chunkSize = 0x4000;   // UE4_CHUNK_SIZE
    const int32_t maxChunks = 256;      // UE4_NAME_MAX_CHUNKS
    EXPECT("index 0 (None) ok", Serie::UE4NameIndexInBounds(0, chunkSize, maxChunks));
    EXPECT("index 1 ok",        Serie::UE4NameIndexInBounds(1, chunkSize, maxChunks));
    EXPECT("index 16383 ok",    Serie::UE4NameIndexInBounds(16383, chunkSize, maxChunks));
    EXPECT("last chunk ok",     Serie::UE4NameIndexInBounds(maxChunks * chunkSize - 1, chunkSize, maxChunks));
    EXPECT("past the last chunk rejected", !Serie::UE4NameIndexInBounds(maxChunks * chunkSize, chunkSize, maxChunks));
    // The hazard: a negative index MUST be rejected (a chunkIndex-only guard does not).
    EXPECT("index -1 REJECTED",     !Serie::UE4NameIndexInBounds(-1, chunkSize, maxChunks));
    EXPECT("large negative rejected", !Serie::UE4NameIndexInBounds(-100000, chunkSize, maxChunks));
    EXPECT("past max chunks rejected",
           !Serie::UE4NameIndexInBounds((maxChunks + 1) * chunkSize, chunkSize, maxChunks));
}

// A UE5 name pool of N chunk pointers has chunks 0 to N-1: the word after the last one is another field.
static void Test_Serie_UE5ChunkInBounds() {
    EXPECT("chunk 0 ok",             Serie::UE5ChunkInBounds(0, 8192));
    EXPECT("last chunk ok",          Serie::UE5ChunkInBounds(8191, 8192));
    EXPECT("past the last rejected", !Serie::UE5ChunkInBounds(8192, 8192));
    EXPECT("negative rejected",      !Serie::UE5ChunkInBounds(-1, 8192));
}

// Print the test about to run, when DLL_TEST_TRACE is set. build.ps1 sets it under
// CI. Off locally so the ordinary run stays two lines.
static bool g_trace = false;
// ----- Lager: MinHook's trampoline-block search, modelled ([MH-PRERESERVE-PROXY]) ------------------------------
//
// MH_CreateHook reports MH_ERROR_MEMORY_ALLOC and nothing more, so the DLL summarises the window MinHook searched,
// through this model of vendor/minhook/src/buffer.c. Every map here is a synthetic VirtualQuery walk; the numbers
// are FINAL FANTASY RESONANCE DEMO's where the shape matters: a 474 MB image without ASLR at 0x140000000 and
// ProcessEvent at image + 0x1592D00.

namespace {

constexpr uint64_t kLgAppMin   = 0x10000ull;
constexpr uint64_t kLgAppMax   = 0x7FFFFFFEFFFFull;
constexpr uint64_t kLgGran     = 0x10000ull;
constexpr uint64_t kFfrsBase   = 0x140000000ull;
constexpr uint64_t kFfrsSize   = 0x1DA00000ull;
constexpr uint64_t kFfrsEnd    = kFfrsBase + kFfrsSize;
constexpr uint64_t kFfrsPe     = kFfrsBase + 0x1592D00ull;
constexpr uint64_t kFfrsEntry  = kFfrsBase + 0x1000ull;

Lager::Region LgFree(uint64_t b, uint64_t e)                 { return {b, e - b, Lager::kMemFree, 0, 0}; }
Lager::Region LgCommit(uint64_t b, uint64_t e, uint64_t a)   { return {b, e - b, Lager::kMemCommit, a, Lager::kMemPrivate}; }
Lager::Region LgReserve(uint64_t b, uint64_t e, uint64_t a)  { return {b, e - b, Lager::kMemReserve, a, Lager::kMemPrivate}; }
Lager::Region LgTyped(uint64_t b, uint64_t e, uint64_t a, uint32_t type) { return {b, e - b, Lager::kMemCommit, a, type}; }

// The image as one allocation of three regions (headers, code, data), the way VirtualQuery reports a mapped exe.
void LgPushImage(std::vector<Lager::Region>& m) {
    m.push_back(LgCommit(kFfrsBase, kFfrsBase + 0x1000, kFfrsBase));
    m.push_back(LgCommit(kFfrsBase + 0x1000, kFfrsBase + 0x12000000, kFfrsBase));
    m.push_back(LgCommit(kFfrsBase + 0x12000000, kFfrsEnd, kFfrsBase));
}

// At process start: nothing near the image.
std::vector<Lager::Region> LgEmptyMap() {
    std::vector<Lager::Region> m;
    m.push_back(LgFree(kLgAppMin, kFfrsBase));
    LgPushImage(m);
    m.push_back(LgFree(kFfrsEnd, 0x7FF000000000ull));
    return m;
}

// The heap grown through the whole +-1 GB window: allocations of 256 MB below the image and two above it.
std::vector<Lager::Region> LgFullMap() {
    std::vector<Lager::Region> m;
    m.push_back(LgFree(kLgAppMin, 0xC0000000ull));
    m.push_back(LgCommit(0xC0000000ull, 0x100000000ull, 0xC0000000ull));
    for (uint64_t a = 0x100000000ull; a < kFfrsBase; a += 0x10000000ull)
        m.push_back(LgCommit(a, a + 0x10000000ull, a));
    LgPushImage(m);
    m.push_back(LgCommit(kFfrsEnd, 0x170000000ull, kFfrsEnd));
    m.push_back(LgReserve(0x170000000ull, 0x1C0000000ull, 0x170000000ull));
    m.push_back(LgFree(0x1C0000000ull, 0x7FF000000000ull));
    return m;
}

// The full map with the allocation at `allocBase` cut to `size`: the space it gave up is free.
std::vector<Lager::Region> LgFullMapWithGap(uint64_t allocBase, uint64_t size) {
    std::vector<Lager::Region> out;
    for (const Lager::Region& r : LgFullMap()) {
        if (r.base == allocBase) {
            out.push_back(LgCommit(r.base, r.base + size, r.allocationBase));
            out.push_back(LgFree(r.base + size, r.base + r.size));
        } else {
            out.push_back(r);
        }
    }
    return out;
}

} // namespace

static void Test_Lager_SearchWindowMirrorsGetMemoryBlock() {
    const Lager::Window w = Lager::SearchWindow(kFfrsPe, kLgAppMin, kLgAppMax);
    EXPECT_EQ_U64("FFRS ProcessEvent: minAddr = origin - MAX_MEMORY_RANGE", w.minAddr, kFfrsPe - 0x40000000ull);
    EXPECT_EQ_U64("FFRS ProcessEvent: maxAddr = origin + MAX_MEMORY_RANGE - (MEMORY_BLOCK_SIZE - 1)",
                  w.maxAddr, kFfrsPe + 0x40000000ull - 0xFFFull);

    // buffer.c narrows minAddr only when origin > MAX_MEMORY_RANGE: at exactly 1 GB the bound stays the app minimum.
    EXPECT_EQ_U64("origin == MAX_MEMORY_RANGE keeps lpMinimumApplicationAddress",
                  Lager::SearchWindow(0x40000000ull, kLgAppMin, kLgAppMax).minAddr, kLgAppMin);
    EXPECT_EQ_U64("origin one past MAX_MEMORY_RANGE still keeps it (origin - RANGE = 1 < app min)",
                  Lager::SearchWindow(0x40000001ull, kLgAppMin, kLgAppMax).minAddr, kLgAppMin);
    EXPECT_EQ_U64("near the top: maxAddr = lpMaximumApplicationAddress - 0xFFF",
                  Lager::SearchWindow(kLgAppMax - 0x1000, kLgAppMin, kLgAppMax).maxAddr, kLgAppMax - 0xFFFull);

    // The reuse test is half-open: a block AT maxAddr is "too far".
    EXPECT("a block at minAddr is reused",           Lager::BlockServes(w.minAddr, w));
    EXPECT("a block one below minAddr is too far",  !Lager::BlockServes(w.minAddr - 1, w));
    EXPECT("a block below maxAddr is reused",        Lager::BlockServes(w.maxAddr - 1, w));
    EXPECT("a block AT maxAddr is too far",         !Lager::BlockServes(w.maxAddr, w));
}

static void Test_Lager_FindFreeRegionWalks() {
    const auto empty = LgEmptyMap();
    const Lager::Window w = Lager::SearchWindow(kFfrsPe, kLgAppMin, kLgAppMax);
    // Down: the granule under ProcessEvent's is inside the image, so the walk jumps to the granule under the image's
    // AllocationBase -- the first block lands 64 KB below the image.
    EXPECT_EQ_U64("process start: FindPrevFreeRegion lands just below the image",
                  Lager::FindPrevFreeRegion(empty, kFfrsPe, w.minAddr, kLgGran), kFfrsBase - kLgGran);
    // Up: region by region to the image's end, rounded to a granule.
    EXPECT_EQ_U64("process start: FindNextFreeRegion lands at the image's end",
                  Lager::FindNextFreeRegion(empty, kFfrsPe, w.maxAddr, kLgGran), kFfrsEnd);
    EXPECT_EQ_U64("process start: a new block goes below first",
                  Lager::NewBlockAddress(empty, kFfrsPe, kLgAppMin, kLgAppMax, kLgGran), kFfrsBase - kLgGran);

    // The heap through the whole window: MH_ERROR_MEMORY_ALLOC.
    const auto full = LgFullMap();
    EXPECT_EQ_U64("full window: nothing below", Lager::FindPrevFreeRegion(full, kFfrsPe, w.minAddr, kLgGran), 0);
    EXPECT_EQ_U64("full window: nothing above", Lager::FindNextFreeRegion(full, kFfrsPe, w.maxAddr, kLgGran), 0);
    EXPECT_EQ_U64("full window: no new block", Lager::NewBlockAddress(full, kFfrsPe, kLgAppMin, kLgAppMax, kLgGran), 0);

    // A free tail that holds no granule-aligned address is no use to MinHook: the 0x120000000 allocation ends
    // 44 KB short of the next one, and the walk steps past it.
    const auto tail = LgFullMapWithGap(0x120000000ull, 0xFFF5000ull);
    EXPECT("the tail map holds the free tail", Lager::QueryAt(tail, 0x12FFF5000ull) != nullptr &&
                                               Lager::QueryAt(tail, 0x12FFF5000ull)->state == Lager::kMemFree);
    EXPECT_EQ_U64("a sub-granule free tail is not a block", Lager::FindPrevFreeRegion(tail, kFfrsPe, w.minAddr, kLgGran), 0);

    // One granule-aligned hole is: the allocation under it ends on the granule.
    const auto hole = LgFullMapWithGap(0x120000000ull, 0xFFF0000ull);
    EXPECT_EQ_U64("a granule-aligned hole is found", Lager::FindPrevFreeRegion(hole, kFfrsPe, w.minAddr, kLgGran),
                  0x12FFF0000ull);

    // FindNextFreeRegion rounds a region's END up to a granule: a free run that starts mid-granule is entered at
    // the next granule, not at its own first page.
    std::vector<Lager::Region> up;
    up.push_back(LgFree(kLgAppMin, kFfrsBase));
    LgPushImage(up);
    up.push_back(LgCommit(kFfrsEnd, kFfrsEnd + 0x5000, kFfrsEnd));
    up.push_back(LgFree(kFfrsEnd + 0x5000, 0x7FF000000000ull));
    EXPECT_EQ_U64("FindNextFreeRegion enters a mid-granule free run at the next granule",
                  Lager::FindNextFreeRegion(up, kFfrsPe, w.maxAddr, kLgGran), kFfrsEnd + kLgGran);

    // A VirtualQuery that fails ends the walk: buffer.c breaks, it does not skip ahead.
    std::vector<Lager::Region> gap;
    LgPushImage(gap);
    EXPECT_EQ_U64("an unmapped query ends FindPrevFreeRegion", Lager::FindPrevFreeRegion(gap, kFfrsPe, w.minAddr, kLgGran), 0);
    EXPECT("QueryAt answers nullptr outside the map", Lager::QueryAt(gap, kFfrsBase - 1) == nullptr);
    EXPECT("QueryAt finds the region holding an address", Lager::QueryAt(gap, kFfrsPe) == &gap[1]);
}

static void Test_Lager_SummarizeWindow() {
    const auto full = LgFullMap();
    const Lager::WindowSummary s = Lager::SummarizeWindow(full, kFfrsPe, kLgAppMin, kLgAppMax, kLgGran);
    EXPECT("full: the map covers the window", s.covered);
    EXPECT("full: no free region inside the window", s.freeRegions == 0 && s.freeBytes == 0);
    EXPECT("full: nothing can start a block", s.blockableRegions == 0);
    EXPECT_EQ_U64("full: no pick below", s.pickBelow, 0);
    EXPECT_EQ_U64("full: no pick above", s.pickAbove, 0);
    // Reserved: [0x170000000, 0x1C0000000) clipped at the span's end (maxAddr + one block).
    EXPECT_EQ_U64("full: spanEnd = maxAddr + MEMORY_BLOCK_SIZE", s.spanEnd, kFfrsPe + 0x40000000ull + 1);
    EXPECT_EQ_U64("full: reserved bytes, clipped", s.reservedBytes, s.spanEnd - 0x170000000ull);
    EXPECT_EQ_U64("full: committed bytes, clipped",
                  s.committedBytes, 0x170000000ull - (kFfrsPe - 0x40000000ull));

    const auto hole = LgFullMapWithGap(0x120000000ull, 0xFFF0000ull);
    const Lager::WindowSummary h = Lager::SummarizeWindow(hole, kFfrsPe, kLgAppMin, kLgAppMax, kLgGran);
    EXPECT("hole: one free region, and it can start a block", h.freeRegions == 1 && h.blockableRegions == 1);
    EXPECT_EQ_U64("hole: its bytes", h.freeBytes, 0x10000ull);
    EXPECT_EQ_U64("hole: the largest free region is it", h.largestFreeBase, 0x12FFF0000ull);
    EXPECT_EQ_U64("hole: FindPrevFreeRegion picks it", h.pickBelow, 0x12FFF0000ull);

    const auto tail = LgFullMapWithGap(0x120000000ull, 0xFFF5000ull);
    const Lager::WindowSummary t = Lager::SummarizeWindow(tail, kFfrsPe, kLgAppMin, kLgAppMax, kLgGran);
    EXPECT("tail: free, but cannot start a block", t.freeRegions == 1 && t.blockableRegions == 0);

    std::vector<Lager::Region> gap;
    LgPushImage(gap);
    EXPECT("a walk that stops inside the window is reported as incomplete",
           !Lager::SummarizeWindow(gap, kFfrsPe, kLgAppMin, kLgAppMax, kLgGran).covered);

    // Who took the space: the byte totals are split by VirtualQuery Type, so the heap hypothesis can be confirmed or
    // refuted. Build a window of heap (private), a loaded module (image) and a pak view (mapped), all non-free.
    {
        const uint64_t base = kFfrsPe - 0x20000000ull;   // somewhere low in the window, granule-aligned enough
        std::vector<Lager::Region> m;
        m.push_back(LgFree(kLgAppMin, base));
        m.push_back(LgTyped(base,              base + 0x8000000ull, base,              Lager::kMemPrivate));  // 128 MB heap
        m.push_back(LgTyped(base + 0x8000000ull, base + 0xA000000ull, base + 0x8000000ull, Lager::kMemImage)); // 32 MB module
        m.push_back(LgTyped(base + 0xA000000ull, base + 0xB000000ull, base + 0xA000000ull, Lager::kMemMapped));// 16 MB view
        m.push_back(LgFree(base + 0xB000000ull, 0x7FF000000000ull));
        const Lager::WindowSummary typed = Lager::SummarizeWindow(m, kFfrsPe, kLgAppMin, kLgAppMax, kLgGran);
        EXPECT_EQ_U64("heap bytes are totalled as private", typed.privateBytes, 0x8000000ull);
        EXPECT_EQ_U64("module bytes as image", typed.imageBytes, 0x2000000ull);
        EXPECT_EQ_U64("view bytes as mapped", typed.mappedBytes, 0x1000000ull);
        EXPECT("the largest occupant is the heap allocation",
               typed.largestTakenType == Lager::kMemPrivate && typed.largestTakenBase == base);
        EXPECT("free is not typed", Lager::MemTypeName(0) == std::string("other"));
    }
}

// A PE32+ header in a buffer: MZ, e_lfanew 0x80, three sections.
static std::vector<uint8_t> LgPeHeader(uint16_t magic, uint16_t dllChars, uint32_t entryRva, uint32_t sizeOfImage) {
    std::vector<uint8_t> b(0x400, 0);
    auto put16 = [&](size_t o, uint32_t v) { b[o] = (uint8_t)v; b[o + 1] = (uint8_t)(v >> 8); };
    auto put32 = [&](size_t o, uint32_t v) { put16(o, v & 0xFFFF); put16(o + 2, v >> 16); };
    put16(0, 0x5A4D);
    put32(0x3C, 0x80);
    put32(0x80, 0x00004550);
    put16(0x80 + 4, 0x8664);
    put16(0x80 + 6, 3);              // NumberOfSections
    put16(0x80 + 20, 0xF0);          // SizeOfOptionalHeader
    const size_t opt = 0x80 + 24;
    put16(opt, magic);
    put32(opt + 16, entryRva);
    put32(opt + 56, sizeOfImage);
    put16(opt + 70, dllChars);
    const size_t table = opt + 0xF0;
    struct S { uint32_t va, vs, raw, ch; } secs[3] = {
        {0x1000,   0x12000000, 0x12000000, 0x60000020},   // code: CNT_CODE | MEM_EXECUTE | MEM_READ
        {0x12001000, 0x100000, 0x100000,   0x40000040},   // data: read-only
        {0x13000000, 0,        0x3000,     0xE0000020},   // a protector's RWX section, VirtualSize left 0
    };
    for (int i = 0; i < 3; ++i) {
        put32(table + i * 40 + 8, secs[i].vs);
        put32(table + i * 40 + 12, secs[i].va);
        put32(table + i * 40 + 16, secs[i].raw);
        put32(table + i * 40 + 36, secs[i].ch);
    }
    return b;
}

static void Test_Lager_ParseImageLayout() {
    // FFRS shipped without DYNAMICBASE (0x8120: TS-aware, NX, high-entropy only).
    const auto noAslr = LgPeHeader(0x20B, 0x8120, 0x1000, (uint32_t)kFfrsSize);
    const Lager::ImageLayout a = Lager::ParseImageLayout(noAslr.data(), noAslr.size(), kFfrsBase);
    EXPECT("a PE32+ header parses", a.valid);
    EXPECT_EQ_U64("SizeOfImage", a.sizeOfImage, kFfrsSize);
    EXPECT_EQ_U64("AddressOfEntryPoint", a.entryRva, 0x1000);
    EXPECT("no DYNAMICBASE bit -> dynamicBase false", !a.dynamicBase);
    EXPECT("three sections", a.sections.size() == 3);
    EXPECT("section 3 keeps its zero VirtualSize and its raw size",
           a.sections.size() == 3 && a.sections[2].virtualSize == 0 && a.sections[2].rawSize == 0x3000);

    const auto aslr = LgPeHeader(0x20B, 0x8160, 0x1000, (uint32_t)kFfrsSize);
    EXPECT("DYNAMICBASE bit -> dynamicBase true",
           Lager::ParseImageLayout(aslr.data(), aslr.size(), kFfrsBase).dynamicBase);

    // A short copy loses the sections that do not fit, never the header fields.
    const size_t cut = 0x80 + 24 + 0xF0 + 40 + 39;
    const Lager::ImageLayout s = Lager::ParseImageLayout(noAslr.data(), cut, kFfrsBase);
    EXPECT("a short copy keeps the header", s.valid && s.sizeOfImage == kFfrsSize);
    EXPECT("a short copy keeps only the whole section entries", s.sections.size() == 1);

    const auto pe32 = LgPeHeader(0x10B, 0x8160, 0x1000, (uint32_t)kFfrsSize);
    EXPECT("a PE32 (x86) header is refused", !Lager::ParseImageLayout(pe32.data(), pe32.size(), kFfrsBase).valid);
    auto noMz = noAslr; noMz[0] = 0;
    EXPECT("no MZ -> invalid", !Lager::ParseImageLayout(noMz.data(), noMz.size(), kFfrsBase).valid);
    EXPECT("null bytes -> invalid", !Lager::ParseImageLayout(nullptr, 0x400, kFfrsBase).valid);
}

static void Test_Lager_FormatWindowSummary() {
    const auto noAslr = LgPeHeader(0x20B, 0x8120, 0x1000, (uint32_t)kFfrsSize);
    const Lager::ImageLayout img = Lager::ParseImageLayout(noAslr.data(), noAslr.size(), kFfrsBase);
    const Lager::WindowSummary full =
        Lager::SummarizeWindow(LgFullMap(), kFfrsPe, kLgAppMin, kLgAppMax, kLgGran);
    const std::string line = Lager::FormatWindowSummary(full, kFfrsPe, img, 0);
    EXPECT("names the target", line.find("MinHook block window for 0x141592D00") != std::string::npos);
    EXPECT("names the block-start bounds", line.find("[0x101592D00, 0x181591D01]") != std::string::npos);
    EXPECT("both searches came back empty",
           line.find("FindPrevFreeRegion -> none, FindNextFreeRegion -> none") != std::string::npos);
    EXPECT("no held block", line.find("held block none;") != std::string::npos);
    EXPECT("the image and its ASLR bit",
           line.find("main image 0x140000000 + 0x1DA00000, DYNAMICBASE no") != std::string::npos);
    EXPECT("a complete map says nothing about incompleteness", line.find("INCOMPLETE") == std::string::npos);
    EXPECT("the line names who took the space, split by type", line.find("taken by private 0x") != std::string::npos);

    EXPECT("a full window says nothing about VirtualAlloc being refused",
           line.find("the window is not the cause") == std::string::npos);

    // When the address search found room beside a real MH_ERROR_MEMORY_ALLOC, the failure was not the window: the
    // line says so and carries LastError. A pick below (the held block in reach) is the simplest way to show room.
    const Lager::WindowSummary hole =
        Lager::SummarizeWindow(LgFullMapWithGap(0x120000000ull, 0xFFF0000ull), kFfrsPe, kLgAppMin, kLgAppMax, kLgGran);
    const std::string refusal = Lager::FormatWindowSummary(hole, kFfrsPe, img, 0, Lager::WalkStop::Complete, 1455u);
    EXPECT("a non-zero pick beside MEMORY_ALLOC blames VirtualAlloc / the heap, not the window",
           refusal.find("a block start WAS free, so the window is not the cause") != std::string::npos);
    EXPECT("and carries the captured LastError", refusal.find("LastError 1455") != std::string::npos);
    EXPECT("a held block that serves the target also counts as room found",
           Lager::FormatWindowSummary(full, kFfrsPe, img, kFfrsBase - kLgGran, Lager::WalkStop::Complete, 8u).find(
               "the window is not the cause") != std::string::npos);

    EXPECT("a held block in reach says so",
           Lager::FormatWindowSummary(full, kFfrsPe, img, kFfrsBase - kLgGran).find(
               "held block 0x13FFF0000 (serves this target)") != std::string::npos);
    EXPECT("a held block out of reach says so",
           Lager::FormatWindowSummary(full, kFfrsPe, img, 0x100000000ull).find(
               "(out of this target's reach)") != std::string::npos);
    std::vector<Lager::Region> gap;
    LgPushImage(gap);
    const Lager::WindowSummary gapSum = Lager::SummarizeWindow(gap, kFfrsPe, kLgAppMin, kLgAppMax, kLgGran);
    EXPECT("an incomplete map says so", !gapSum.covered);
    // The incomplete note names the TRUE cause: a budget or cap stop is not blamed on a phantom VirtualQuery failure.
    EXPECT("a query-failed stop reads as a VirtualQuery failure",
           Lager::FormatWindowSummary(gapSum, kFfrsPe, img, 0, Lager::WalkStop::QueryFailed).find(
               "a VirtualQuery failed inside the window") != std::string::npos);
    EXPECT("a budget stop reads as the budget, not a query failure",
           Lager::FormatWindowSummary(gapSum, kFfrsPe, img, 0, Lager::WalkStop::Budget).find(
               "time budget was spent") != std::string::npos);
    EXPECT("a budget stop does NOT claim a VirtualQuery failed",
           Lager::FormatWindowSummary(gapSum, kFfrsPe, img, 0, Lager::WalkStop::Budget).find(
               "a VirtualQuery failed") == std::string::npos);
    EXPECT("a region-cap stop reads as the cap",
           Lager::FormatWindowSummary(gapSum, kFfrsPe, img, 0, Lager::WalkStop::RegionCap).find(
               "region cap was hit") != std::string::npos);
    EXPECT("a complete walk over a covered map prints no note whatever the enum default",
           Lager::FormatWindowSummary(full, kFfrsPe, img, 0, Lager::WalkStop::Budget).find("INCOMPLETE")
               == std::string::npos);
    EXPECT("unreadable headers say so",
           Lager::FormatWindowSummary(full, kFfrsPe, Lager::ImageLayout{}, 0).find("DYNAMICBASE unknown")
               != std::string::npos);

    // The live callback walk and the synthetic-map walk are one implementation: the map overload delegates to the
    // *With core, so FindPrev/FindNextFreeRegionWith over a QueryMap lambda give the map overload's own answers.
    const auto empty = LgEmptyMap();
    const Lager::Window w = Lager::SearchWindow(kFfrsPe, kLgAppMin, kLgAppMax);
    auto q = [&](uint64_t a, Lager::Region& out) { return Lager::QueryMap(empty, a, out); };
    EXPECT_EQ_U64("FindPrevFreeRegionWith matches the map overload",
                  Lager::FindPrevFreeRegionWith(q, kFfrsPe, w.minAddr, kLgGran),
                  Lager::FindPrevFreeRegion(empty, kFfrsPe, w.minAddr, kLgGran));
    EXPECT_EQ_U64("FindNextFreeRegionWith matches the map overload",
                  Lager::FindNextFreeRegionWith(q, kFfrsPe, w.maxAddr, kLgGran),
                  Lager::FindNextFreeRegion(empty, kFfrsPe, w.maxAddr, kLgGran));
}

// ----- Stark::DescribeHookAttempt ([MH-PRERESERVE-PROXY], the forced attempt's log line) -------------------------
//
// A forced install attempt (a feature switched on) is not counted against the automatic budget. A failure line that
// printed the automatic counter as "attempt N/8" all the same would log the same "attempt N/8" twice for each failing
// Live Funcs Start (FINAL FANTASY RESONANCE DEMO is one such game): the counted automatic attempt and the forced one.

static void Test_Stark_DescribeHookAttempt() {
    EXPECT_EQ_STR("an automatic attempt is numbered against the budget",
                  Stark::DescribeHookAttempt(false, 1, 8), "attempt 1/8");
    const std::string forced = Stark::DescribeHookAttempt(true, 1, 8);
    EXPECT("a forced attempt does not read as the automatic attempt with the same counter",
           forced != Stark::DescribeHookAttempt(false, 1, 8));
    EXPECT("a forced attempt says it was forced", forced.find("forced") != std::string::npos);
    EXPECT("and that it was not counted", forced.find("not counted") != std::string::npos);
    EXPECT_EQ_STR("its whole text", forced, "forced attempt, not counted -- 1/8 automatic attempt(s) used");
    EXPECT_EQ_STR("a forced attempt before any automatic one",
                  Stark::DescribeHookAttempt(true, 0, 8), "forced attempt, not counted -- 0/8 automatic attempt(s) used");
}

// ----- Lager: the held block ([MH-PRERESERVE-PROXY]) ------------------------------------------------------------
//
// A hook created early on a target inside the main image and never enabled keeps its MinHook block for the process
// lifetime, and a later hook that the block serves lands in it. These are the rules that decide where that block
// goes, whom it serves, and which target may hold it.

static void Test_Lager_OriginsServedBy() {
    const uint64_t block = kFfrsBase - kLgGran;   // where the block goes at process start: just below the image
    const Lager::Span s = Lager::OriginsServedBy(block, kLgAppMin, kLgAppMax);
    EXPECT("a block in the application range serves something", !s.empty);
    EXPECT_EQ_U64("lowest origin served = block + MEMORY_BLOCK_SIZE - MAX_MEMORY_RANGE", s.lo,
                  block + 0x1000ull - 0x40000000ull);
    EXPECT_EQ_U64("highest origin served = block + MAX_MEMORY_RANGE", s.hi, block + 0x40000000ull);
    // The span is the reuse test solved for origin: check both ends against GetMemoryBlock's own test.
    auto served = [&](uint64_t origin) {
        return Lager::BlockServes(block, Lager::SearchWindow(origin, kLgAppMin, kLgAppMax));
    };
    EXPECT("served at the span's low end",      served(s.lo));
    EXPECT("not served one below it",          !served(s.lo - 1));
    EXPECT("served at the span's high end",     served(s.hi));
    EXPECT("not served one above it",          !served(s.hi + 1));

    EXPECT_EQ_U64("a block under 1 GB serves every origin from 0", Lager::OriginsServedBy(0x20000ull, kLgAppMin, kLgAppMax).lo, 0);
    EXPECT("a block below the application range serves nothing",
           Lager::OriginsServedBy(0x1000ull, kLgAppMin, kLgAppMax).empty);
    EXPECT("a block at the top of the range serves nothing",
           Lager::OriginsServedBy(kLgAppMax - 0xFFFull, kLgAppMin, kLgAppMax).empty);
}

// The arithmetic the change rests on, on FFRS's numbers: the block a holder on the entry point takes at process
// start serves ProcessEvent and every executable byte of the 474 MB image; the same holder on a heap that has
// already filled the space under the image gets a block too far down to serve ProcessEvent.
static void Test_Lager_HeldBlockReachesProcessEvent() {
    const auto noAslr = LgPeHeader(0x20B, 0x8120, 0x1000, (uint32_t)kFfrsSize);
    const Lager::ImageLayout img = Lager::ParseImageLayout(noAslr.data(), noAslr.size(), kFfrsBase);
    const Lager::ExecRange code = Lager::ExecutableRange(img);
    EXPECT_EQ_U64("the executable range starts at the code section", code.lo, kFfrsBase + 0x1000);
    EXPECT_EQ_U64("and ends with the RWX section (raw size standing in for VirtualSize 0)", code.hi,
                  kFfrsBase + 0x13003000ull);

    const uint64_t block = Lager::NewBlockAddress(LgEmptyMap(), kFfrsEntry, kLgAppMin, kLgAppMax, kLgGran);
    EXPECT_EQ_U64("process start: the holder's block lands 64 KB below the image", block, kFfrsBase - kLgGran);
    EXPECT("it serves ProcessEvent",
           Lager::BlockServes(block, Lager::SearchWindow(kFfrsPe, kLgAppMin, kLgAppMax)));
    EXPECT("it serves every executable byte of the image",
           Lager::SpanCovers(Lager::OriginsServedBy(block, kLgAppMin, kLgAppMax), code));

    // Late: the heap took everything from 0x100020000 up to the image. The highest free granule under it,
    // 0x100010000, is just inside the entry point's window (entry - 1 GB = 0x100001000), so the block goes there.
    std::vector<Lager::Region> late;
    late.push_back(LgFree(kLgAppMin, 0x100020000ull));
    late.push_back(LgCommit(0x100020000ull, kFfrsBase, 0x100020000ull));
    LgPushImage(late);
    late.push_back(LgFree(kFfrsEnd, 0x7FF000000000ull));
    const uint64_t deep = Lager::NewBlockAddress(late, kFfrsEntry, kLgAppMin, kLgAppMax, kLgGran);
    EXPECT_EQ_U64("late: the holder's block lands ~1 GB down", deep, 0x100010000ull);
    EXPECT("late: it does not serve ProcessEvent",
           !Lager::BlockServes(deep, Lager::SearchWindow(kFfrsPe, kLgAppMin, kLgAppMax)));
    EXPECT("late: it does not cover the image's executable range",
           !Lager::SpanCovers(Lager::OriginsServedBy(deep, kLgAppMin, kLgAppMax), code));
    EXPECT("an empty executable range is never covered", !Lager::SpanCovers(Lager::OriginsServedBy(block, kLgAppMin, kLgAppMax),
                                                                            Lager::ExecRange{}));
}

static void Test_Lager_ChooseHolderTargets() {
    const auto hdr = LgPeHeader(0x20B, 0x8120, 0x2340, (uint32_t)kFfrsSize);
    const Lager::ImageLayout img = Lager::ParseImageLayout(hdr.data(), hdr.size(), kFfrsBase);
    const auto c = Lager::ChooseHolderTargets(img);
    EXPECT("entry point + two executable section starts", c.size() == 3);
    EXPECT("the entry point comes first",
           c.size() == 3 && c[0].address == kFfrsBase + 0x2340 && c[0].kind == Lager::HolderKind::EntryPoint);
    EXPECT("then the code section's start",
           c.size() == 3 && c[1].address == kFfrsBase + 0x1000 && c[1].kind == Lager::HolderKind::SectionStart);
    EXPECT("then the RWX section's start (the read-only data section is skipped)",
           c.size() == 3 && c[2].address == kFfrsBase + 0x13000000ull);

    // An entry point AT a section start is offered once.
    const auto atStart = LgPeHeader(0x20B, 0x8120, 0x1000, (uint32_t)kFfrsSize);
    const auto d = Lager::ChooseHolderTargets(Lager::ParseImageLayout(atStart.data(), atStart.size(), kFfrsBase));
    EXPECT("an entry point at a section start is not offered twice", d.size() == 2 && d[0].address == kFfrsBase + 0x1000 &&
                                                                     d[0].kind == Lager::HolderKind::EntryPoint);

    const auto noEntry = LgPeHeader(0x20B, 0x8120, 0, (uint32_t)kFfrsSize);
    const auto e = Lager::ChooseHolderTargets(Lager::ParseImageLayout(noEntry.data(), noEntry.size(), kFfrsBase));
    EXPECT("no entry point: section starts only", e.size() == 2 && e[0].kind == Lager::HolderKind::SectionStart);

    const auto outside = LgPeHeader(0x20B, 0x8120, (uint32_t)kFfrsSize, (uint32_t)kFfrsSize);
    const auto f = Lager::ChooseHolderTargets(Lager::ParseImageLayout(outside.data(), outside.size(), kFfrsBase));
    EXPECT("an entry point past SizeOfImage is not offered", f.size() == 2 && f[0].kind == Lager::HolderKind::SectionStart);

    EXPECT("the candidate count is capped", Lager::ChooseHolderTargets(img, 1).size() == 1);
    EXPECT("unreadable headers give no candidate", Lager::ChooseHolderTargets(Lager::ImageLayout{}).empty());

    Lager::ImageLayout empty = img;
    empty.sections[0].virtualSize = 0;
    empty.sections[0].rawSize = 0;
    const auto g = Lager::ChooseHolderTargets(empty);
    EXPECT("an executable section that maps nothing is skipped",
           g.size() == 2 && g[1].address == kFfrsBase + 0x13000000ull);
    EXPECT("the kinds are named for the log",
           std::string(Lager::HolderKindName(Lager::HolderKind::EntryPoint)) == "the image's entry point" &&
           std::string(Lager::HolderKindName(Lager::HolderKind::SectionStart)) == "the start of an executable section");
}

// [D2-3-WRITEMEM] write_mem writes data that is writable as it stands, for every client; anything else is refused.
static void Test_Lager_ClassifyWriteRegion() {
    using namespace Lager;
    EXPECT("a read-write data page is writable", ClassifyWriteRegion(kMemCommit, kPageReadWrite) == WriteTarget::Writable);
    EXPECT("a copy-on-write data page is writable (the write makes its private copy)",
           ClassifyWriteRegion(kMemCommit, kPageWriteCopy) == WriteTarget::Writable);
    EXPECT("execute-read code is refused as code", ClassifyWriteRegion(kMemCommit, kPageExecuteRead) == WriteTarget::Executable);
    EXPECT("read-write-execute is refused as code, though writable",
           ClassifyWriteRegion(kMemCommit, kPageExecuteReadWrite) == WriteTarget::Executable);
    EXPECT("execute-write-copy is refused as code", ClassifyWriteRegion(kMemCommit, kPageExecuteWriteCopy) == WriteTarget::Executable);
    EXPECT("execute-only is refused as code", ClassifyWriteRegion(kMemCommit, kPageExecute) == WriteTarget::Executable);
    EXPECT("a read-only page (a vtable, constants) is refused", ClassifyWriteRegion(kMemCommit, kPageReadOnly) == WriteTarget::NotWritable);
    EXPECT("a guarded read-write page (a stack's tripwire) is refused",
           ClassifyWriteRegion(kMemCommit, kPageReadWrite | kPageGuard) == WriteTarget::NotWritable);
    EXPECT("a no-access page is refused", ClassifyWriteRegion(kMemCommit, kPageNoAccess) == WriteTarget::NotWritable);
    EXPECT("a reserved page is unmapped", ClassifyWriteRegion(kMemReserve, kPageReadWrite) == WriteTarget::Unmapped);
    EXPECT("a free page is unmapped", ClassifyWriteRegion(kMemFree, 0) == WriteTarget::Unmapped);
    EXPECT("a guarded code page is still named as code",
           ClassifyWriteRegion(kMemCommit, kPageExecuteRead | kPageGuard) == WriteTarget::Executable);
    // The modifier bits a data page can carry stay writable; CFG's marker on code stays code.
    EXPECT("read-write with NOCACHE (0x204) is writable", ClassifyWriteRegion(kMemCommit, 0x204) == WriteTarget::Writable);
    EXPECT("read-write with WRITECOMBINE (0x404) is writable", ClassifyWriteRegion(kMemCommit, 0x404) == WriteTarget::Writable);
    EXPECT("execute-read with PAGE_TARGETS_INVALID (0x40000020) is code",
           ClassifyWriteRegion(kMemCommit, 0x40000020) == WriteTarget::Executable);
    EXPECT("a guarded read-only page is refused", ClassifyWriteRegion(kMemCommit, kPageReadOnly | kPageGuard) == WriteTarget::NotWritable);

    EXPECT("writable + code is code", WorseWriteTarget(WriteTarget::Writable, WriteTarget::Executable) == WriteTarget::Executable);
    EXPECT("code + read-only is code", WorseWriteTarget(WriteTarget::Executable, WriteTarget::NotWritable) == WriteTarget::Executable);
    EXPECT("writable + read-only is not writable",
           WorseWriteTarget(WriteTarget::Writable, WriteTarget::NotWritable) == WriteTarget::NotWritable);
    EXPECT("read-only + unmapped is unmapped", WorseWriteTarget(WriteTarget::NotWritable, WriteTarget::Unmapped) == WriteTarget::Unmapped);
    EXPECT("writable + writable is writable", WorseWriteTarget(WriteTarget::Writable, WriteTarget::Writable) == WriteTarget::Writable);

    // [WRITEMEM-OWN-IMAGE] A background client's write_mem never lands in the DLL's own image.
    constexpr uintptr_t kImg = 0x7FF600000000ull;
    constexpr size_t kImgSize = 0x400000;
    EXPECT("own image: a write inside it overlaps", RangeOverlapsImage(kImg + 0x1000, 8, kImg, kImgSize));
    EXPECT("own image: a write straddling its start overlaps", RangeOverlapsImage(kImg - 4, 8, kImg, kImgSize));
    EXPECT("own image: a write straddling its end overlaps", RangeOverlapsImage(kImg + kImgSize - 4, 8, kImg, kImgSize));
    EXPECT("own image: a write covering all of it overlaps", RangeOverlapsImage(kImg - 0x10, kImgSize + 0x20, kImg, kImgSize));
    EXPECT("own image: a write ending exactly at its start does not", !RangeOverlapsImage(kImg - 8, 8, kImg, kImgSize));
    EXPECT("own image: a write starting exactly at its end does not", !RangeOverlapsImage(kImg + kImgSize, 8, kImg, kImgSize));
    EXPECT("own image: an empty write overlaps nothing", !RangeOverlapsImage(kImg + 0x1000, 0, kImg, kImgSize));
    EXPECT("own image: an empty image is overlapped by nothing", !RangeOverlapsImage(kImg, 8, kImg, 0));
    EXPECT("own image: a range wrapping past the top still reaches an image above its start",
           RangeOverlapsImage(kImg - 0x10, ~static_cast<size_t>(0), kImg, kImgSize));

    // [WRITEMEM-ANY-COPY] A later copy that took over serves the earlier copy's CE
    // mailbox, which lives in the EARLIER copy's image -- refused like this copy's own.
    constexpr uintptr_t kEarlier = 0x7FF700000000ull, kGameDll = 0x7FF800000000ull;
    // The module list comes back EMPTY when EnumProcessModules fails (a DLL loading or unloading), which would leave
    // the earlier copy's image unchecked. The region walk asks VirtualQuery instead.
    struct Reg { uintptr_t base; size_t size; bool image; uintptr_t alloc; };
    const std::vector<Reg> regs = {
        {0x20000000ull, 0x10000, false, 0x20000000ull},                // heap
        {kEarlier, 0x1000, true, kEarlier},                            // the earlier copy's headers
        {kEarlier + 0x1000, 0x2FF000, true, kEarlier},                 // ...and its .data (the adopted mailbox)
        {kGameDll, 0x200000, true, kGameDll},                          // a game module
    };
    auto query = [&](uintptr_t p) {
        for (const auto& r : regs)
            if (p >= r.base && p < r.base + r.size) return MemRegion{r.base, r.size, r.image, r.alloc};
        return MemRegion{};
    };
    int askedAt = 0;
    auto dumperAt = [&](uintptr_t alloc) { ++askedAt; return alloc == kEarlier || alloc == 0x30001000ull; };
    EXPECT("* regions: the earlier copy's .data (its adopted mailbox) is refused with no module list",
           RangeTouchesDumperImage(kEarlier + 0x2000, 8, kImg, kImgSize, query, dumperAt));
    // A heap page directly below a copy's image: a write across the boundary reaches the image's second region.
    const std::vector<Reg> joined = { {0x30000000ull, 0x1000, false, 0x30000000ull},
                                      {0x30001000ull, 0x1000, true, 0x30001000ull} };
    auto joinedQuery = [&](uintptr_t p) {
        for (const auto& r : joined)
            if (p >= r.base && p < r.base + r.size) return MemRegion{r.base, r.size, r.image, r.alloc};
        return MemRegion{};
    };
    EXPECT("* regions: a write running from the heap into a copy's image is refused",
           RangeTouchesDumperImage(0x30000FFCull, 8, kImg, kImgSize, joinedQuery, dumperAt));
    EXPECT("regions: this copy's own image is refused before any query",
           RangeTouchesDumperImage(kImg + 8, 8, kImg, kImgSize, [](uintptr_t) { return MemRegion{}; }, dumperAt));
    EXPECT("regions: a game module's image is not", !RangeTouchesDumperImage(kGameDll + 0x10, 8, kImg, kImgSize, query,
                                                                            dumperAt));
    askedAt = 0;
    EXPECT("regions: the heap is not, and no module is asked about it",
           !RangeTouchesDumperImage(0x20000000ull + 0x10, 8, kImg, kImgSize, query, dumperAt) && askedAt == 0);
    EXPECT("regions: an unreadable region ends the walk (write_mem's own check refuses it)",
           !RangeTouchesDumperImage(0x10000ull, 8, kImg, kImgSize, query, dumperAt));
}

static void Test_Lager_HolderCandidateReadable() {
    using namespace Lager;
    EXPECT("execute-read code is readable", ProtectIsReadableCode(kPageExecuteRead));
    EXPECT("execute-read-write code is readable", ProtectIsReadableCode(kPageExecuteReadWrite));
    EXPECT("execute-only code is readable (x86-64 has no user-mode execute-only)", ProtectIsReadableCode(kPageExecute));
    EXPECT("a guard page is NOT readable", !ProtectIsReadableCode(kPageExecuteRead | kPageGuard));
    EXPECT("a read-only page is not code", !ProtectIsReadableCode(0x02));
    EXPECT("MinHook calls execute-only executable", ProtectIsExecutable(kPageExecute));
    EXPECT("MinHook calls read-only not executable", !ProtectIsExecutable(0x02));

    EXPECT("an ordinary entry point is taken",
           HolderCandidateReadable(kMemCommit, kPageExecuteRead, kMemCommit, kPageExecuteRead, kMemCommit, kPageExecuteRead));
    EXPECT("an execute-only target is taken",
           HolderCandidateReadable(kMemCommit, kPageExecute, kMemCommit, kPageExecute, kMemCommit, kPageExecute));
    EXPECT("a guarded target is refused",
           !HolderCandidateReadable(kMemCommit, kPageExecuteRead | kPageGuard, kMemCommit, kPageExecuteRead,
                                    kMemCommit, kPageExecuteRead));
    EXPECT("a target whose next page is not readable is refused",
           !HolderCandidateReadable(kMemCommit, kPageExecuteRead, kMemCommit, 0x01, kMemCommit, kPageExecuteRead));
    EXPECT("a target whose next page is reserved is refused",
           !HolderCandidateReadable(kMemCommit, kPageExecuteRead, kMemReserve, 0, kMemCommit, kPageExecuteRead));
    EXPECT("an uncommitted target is refused",
           !HolderCandidateReadable(kMemReserve, kPageExecuteRead, kMemCommit, kPageExecuteRead, kMemCommit, kPageExecuteRead));
    // target - 5: MinHook reads it only when IsExecutableAddress calls it executable.
    EXPECT("a read-only page before a section start is fine (MinHook does not read it)",
           HolderCandidateReadable(kMemCommit, kPageExecuteRead, kMemCommit, kPageExecuteRead, kMemCommit, 0x02));
    EXPECT("a free page before is fine",
           HolderCandidateReadable(kMemCommit, kPageExecuteRead, kMemCommit, kPageExecuteRead, kMemFree, 0x01));
    EXPECT("an execute-only page before is fine (MinHook reads it, and it reads)",
           HolderCandidateReadable(kMemCommit, kPageExecuteRead, kMemCommit, kPageExecuteRead, kMemCommit, kPageExecute));
    EXPECT("a guarded executable page before is refused (MinHook would read it)",
           !HolderCandidateReadable(kMemCommit, kPageExecuteRead, kMemCommit, kPageExecuteRead, kMemCommit,
                                    kPageExecuteRead | kPageGuard));
}

// buffer.c's boundary rules, each pinned by a map that lands exactly on the boundary -- moving a `>=` to `>`, an `<=`
// to `<`, dropping a window guard or a clip each changes a live log line that a map off the boundary does not notice.
static void Test_Lager_BufferCBoundaryRules() {
    using namespace Lager;

    // buffer.c GetMemoryBlock: minAddr is pulled to origin - MAX_MEMORY_RANGE ONLY when origin > MAX_MEMORY_RANGE.
    // Without that guard, an origin below 1 GB computes origin - 1 GB as a huge wrapped value and inverts the window.
    EXPECT_EQ_U64("origin below 1 GB keeps lpMinimumApplicationAddress (the origin > RANGE guard)",
                  SearchWindow(0x30000000ull, kLgAppMin, kLgAppMax).minAddr, kLgAppMin);

    // FindPrevFreeRegion's loop is `tryAddr >= minAddr`: a free granule EXACTLY at minAddr is found, not skipped.
    {
        const uint64_t origin  = 0x141590000ull;             // 64K-aligned, so the window bounds are too
        const Window   w       = SearchWindow(origin, kLgAppMin, kLgAppMax);
        EXPECT_EQ_U64("aligned origin -> aligned minAddr", w.minAddr, origin - kMaxMemoryRange);
        std::vector<Region> m;
        m.push_back(LgFree(kLgAppMin, w.minAddr + kLgGran));            // the free granule sits at minAddr
        m.push_back(LgCommit(w.minAddr + kLgGran, kFfrsBase, w.minAddr + kLgGran));
        LgPushImage(m);
        m.push_back(LgFree(kFfrsEnd, 0x7FF000000000ull));
        EXPECT_EQ_U64("a free granule at minAddr is found (>= minAddr, not > )",
                      FindPrevFreeRegion(m, origin, w.minAddr, kLgGran), w.minAddr);
    }

    // FindNextFreeRegion's loop is `tryAddr <= maxAddr`: a free granule EXACTLY at maxAddr is found. Pick origin so
    // maxAddr lands on a 64K boundary (origin % 64K == 0xFFF, since maxAddr = origin + RANGE - 0xFFF).
    {
        const uint64_t origin = 0x200000FFFull;
        const Window   w      = SearchWindow(origin, kLgAppMin, kLgAppMax);
        EXPECT_EQ_U64("maxAddr lands on a granule", w.maxAddr, 0x240000000ull);
        std::vector<Region> m;
        m.push_back(LgFree(kLgAppMin, 0x200010000ull));
        m.push_back(LgCommit(0x200010000ull, w.maxAddr, 0x200010000ull));   // committed right up to maxAddr
        m.push_back(LgFree(w.maxAddr, 0x7FF000000000ull));                  // free begins AT maxAddr
        EXPECT_EQ_U64("a free granule at maxAddr is found (<= maxAddr, not < )",
                      FindNextFreeRegion(m, origin, w.maxAddr, kLgGran), w.maxAddr);
    }

    // SummarizeWindow counts a free region as blockable only when its first granule-aligned address is <= maxAddr.
    // A granule that falls between maxAddr and spanEnd (inside the last block's own bytes) can hold no block START.
    {
        const uint64_t origin = 0x1C00007FFull;                  // maxAddr = 0x1FFFFF800, spanEnd = 0x200000800
        const Window   w      = SearchWindow(origin, kLgAppMin, kLgAppMax);
        EXPECT_EQ_U64("maxAddr sits just below a granule", w.maxAddr, 0x1FFFFF800ull);
        std::vector<Region> m;
        m.push_back(LgCommit(kLgAppMin, 0x1FFFFF800ull, kLgAppMin));
        m.push_back(LgFree(0x1FFFFF800ull, 0x200000900ull));     // first aligned addr = 0x200000000, past maxAddr
        m.push_back(LgFree(0x200000900ull, 0x7FF000000000ull));  // starts past spanEnd -> clipped away
        const WindowSummary s = SummarizeWindow(m, origin, kLgAppMin, kLgAppMax, kLgGran);
        EXPECT("the sub-maxAddr free region is seen", s.freeRegions == 1);
        EXPECT("but its only granule is past maxAddr, so it can start no block", s.blockableRegions == 0);
    }

    // SectionSpanEnd clips a section's mapped extent to SizeOfImage: a linker (or a packer) that writes a VirtualSize
    // running past the image must not widen the executable range past the image.
    {
        ImageLayout img; img.valid = true; img.base = kFfrsBase; img.sizeOfImage = 0x1000000;
        Section s; s.rva = 0x1000; s.virtualSize = 0x2000000; s.characteristics = kScnMemExecute;   // overruns
        EXPECT_EQ_U64("an overrunning section is clipped to SizeOfImage", SectionSpanEnd(img, s), img.sizeOfImage);
        img.sections.push_back(s);
        EXPECT_EQ_U64("the executable range is clipped with it", ExecutableRange(img).hi, kFfrsBase + img.sizeOfImage);
    }

    // BlockOfSlot is FreeBuffer's slot -> block rule, one copy: slot rounded down to MEMORY_BLOCK_SIZE.
    EXPECT_EQ_U64("a slot inside a block maps to the block base", BlockOfSlot(0x13FFF0A40ull), 0x13FFF0000ull);
    EXPECT_EQ_U64("a block base maps to itself", BlockOfSlot(0x13FFF0000ull), 0x13FFF0000ull);
    EXPECT_EQ_U64("it is FreeBuffer's (slot / BLOCK) * BLOCK",
                  BlockOfSlot(0x13FFF0A40ull), (0x13FFF0A40ull / kMemoryBlockSize) * kMemoryBlockSize);
}

// The value scan's edges: what a typed number becomes at each width, what the grid shows, filters and sorts by, and
// which leaf a group row shows. Every column and every name on its own, so that one of them lost is seen.
static std::string TargetsText(const Radar::NumericTargetSet& lo, const Radar::NumericTargetSet* hi = nullptr) {
    using namespace Radar;
    auto text = [](const NumericTargetSet::Entry& e) {
        if (e.fit == NumericTargetSet::Fit::AlwaysTrue) return std::string("any");
        Candidate c;
        std::memcpy(c.prevValue, e.bytes, 8);
        return FormatCandidateValue(c, e.dt, {});
    };
    std::string out;
    for (size_t i = 0; i < lo.entries.size(); ++i) {
        out += std::string(out.empty() ? "" : " ") + NameOf(lo.entries[i].dt) + "=" + text(lo.entries[i]);
        if (hi) out += ".." + (i < hi->entries.size() && hi->entries[i].dt == lo.entries[i].dt ? text(hi->entries[i]) : "?");
    }
    return out;
}

static void Test_Radar_TypedNumberAtEveryWidth() {
    using namespace Radar;
    auto one = [](DataType dt, const char* typed, RoundMode m = RoundMode::Round) -> std::string {
        uint8_t b[8];
        std::memset(b, 0xEE, sizeof b);
        if (!BuildNumericTarget(dt, typed, b, m)) {
            for (uint8_t x : b) if (x != 0) return "refused, and bytes left";
            return "refused";
        }
        Candidate c;
        std::memcpy(c.prevValue, b, 8);
        return FormatCandidateValue(c, dt, {});
    };
    EXPECT_EQ_STR("typed: white space of every kind around it", one(DataType::Int32, " \t\r\n\f\v7\v\f\n\r\t "), "7");
    EXPECT_EQ_STR("typed: nothing but white space", one(DataType::Int32, " \n"), "refused");
    EXPECT_EQ_STR("typed: ...for a float too", one(DataType::Float, ""), "refused");
    EXPECT_EQ_STR("typed: 1e19 is past Int64 and inside UInt64", one(DataType::UInt64, "1e19"), "10000000000000000000");
    EXPECT_EQ_STR("typed: ...and no Int64", one(DataType::Int64, "1e19"), "refused");
    EXPECT_EQ_STR("typed: 2^64 is no UInt64", one(DataType::UInt64, "18446744073709551616.0"), "refused");
    EXPECT_EQ_STR("typed: -1e19 is no UInt64", one(DataType::UInt64, "-1e19"), "refused");
    EXPECT_EQ_STR("typed: the lowest Int64, with a fraction", one(DataType::Int64, "-9223372036854775808.0"), "-9223372036854775808");
    EXPECT_EQ_STR("typed: ...and lower than it", one(DataType::Int64, "-9.3e18"), "refused");
    EXPECT_EQ_STR("typed: 2^63 is no Int64", one(DataType::Int64, "9223372036854775808.0"), "refused");
    EXPECT_EQ_STR("typed: -0.4 shows as 0, and is an unsigned 0", one(DataType::UInt8, "-0.4"), "0");
    EXPECT_EQ_STR("typed: -0.4 rounded down in size is 0 as well", one(DataType::UInt8, "-0.9", RoundMode::Trunc), "0");
    EXPECT_EQ_STR("typed: hex for a float is its value", one(DataType::Float, "0x10"), "16");
    EXPECT_EQ_STR("typed: ...negative", one(DataType::Double, "-0x10"), "-16");
    EXPECT_EQ_STR("typed: ...and past Int64", one(DataType::Double, "0x8000000000000000"), "9223372036854775808");
    EXPECT_EQ_STR("typed: hex for an integer that is no float", one(DataType::UInt8, "0xFF"), "255");
    EXPECT_EQ_STR("typed: more than a float holds is not infinity", one(DataType::Float, "1e39"), "refused");
    EXPECT_EQ_STR("typed: ...and less than it holds is not 0", one(DataType::Float, "1e-46"), "refused");
    EXPECT_EQ_STR("typed: a float 0 is", one(DataType::Float, "0.0"), "0");
    EXPECT_EQ_STR("typed: infinity itself can be looked for", one(DataType::Float, "inf"), "inf");

    NumericTargetSet set, hi;
    EXPECT("targets: a width of its own is no set of widths, and what was there is gone",
           BuildNumericTargets(DataType::NumericAll, "5", set) && !BuildNumericTargets(DataType::Int32, "5", set) && set.entries.empty());
    EXPECT("targets: nothing typed", !BuildNumericTargets(DataType::NumericAll, " ", set) && set.entries.empty());
    BuildNumericTargets(DataType::NumericAll, "300", set, RoundMode::Round, ScanType::Smaller);
    EXPECT_EQ_STR("targets: smaller than 300: every byte is, and each other width compares", TargetsText(set),
                  "Int8=any UInt8=any Int16=300 UInt16=300 Int32=300 UInt32=300 Int64=300 UInt64=300 Float=300 "
                  "Double=300");
    BuildNumericTargets(DataType::NumericAll, "128", set, RoundMode::Round, ScanType::Bigger);
    EXPECT_EQ_STR("targets: bigger than 128: no signed byte is", TargetsText(set),
                  "UInt8=128 Int16=128 UInt16=128 Int32=128 UInt32=128 Int64=128 UInt64=128 Float=128 Double=128");
    BuildNumericTargets(DataType::NumericAll, "0x10", set, RoundMode::Round, ScanType::Smaller);
    EXPECT_EQ_STR("targets: hex is an integer's spelling", TargetsText(set),
                  "Int8=16 UInt8=16 Int16=16 UInt16=16 Int32=16 UInt32=16 Int64=16 UInt64=16");

    auto between = [&](const char* a, const char* b, DataType meta = DataType::NumericAll) {
        const bool ok = BuildNumericBetweenTargets(meta, a, b, set, hi, RoundMode::Round);
        return ok ? TargetsText(set, &hi) : std::string("refused") + (set.entries.empty() && hi.entries.empty() ? "" : ", and entries left");
    };
    EXPECT_EQ_STR("between: the widths that hold both", between("5", "9"),
                  "Int8=5..9 UInt8=5..9 Int16=5..9 UInt16=5..9 Int32=5..9 UInt32=5..9 Int64=5..9 UInt64=5..9 "
                  "Float=5..9 Double=5..9");
    EXPECT_EQ_STR("between: each width is asked for what it can hold of it", between("-70000", "1e30"),
                  "Int8=-128..127 UInt8=0..255 Int16=-32768..32767 UInt16=0..65535 Int32=-70000..2147483647 "
                  "UInt32=0..4294967295 Int64=-70000..9223372036854775807 UInt64=0..18446744073709551615 "
                  "Float=-70000..1000000015047466219876688855040 Double=-70000..1000000000000000019884624838656");
    EXPECT_EQ_STR("between: from below every width up to -5: no unsigned one", between("-1e30", "-5"),
                  "Int8=-128..-5 Int16=-32768..-5 Int32=-2147483648..-5 Int64=-9223372036854775808..-5 "
                  "Float=-1000000015047466219876688855040..-5 Double=-1000000000000000019884624838656..-5");
    EXPECT_EQ_STR("between: a range past a width is no entry for it", between("300", "400", DataType::NumericAll),
                  "Int16=300..400 UInt16=300..400 Int32=300..400 UInt32=300..400 Int64=300..400 UInt64=300..400 "
                  "Float=300..400 Double=300..400");
    EXPECT_EQ_STR("between: past every integer", between("1e30", "2e30"),
                  "Float=1000000015047466219876688855040..2000000030094932439753377710080 "
                  "Double=1000000000000000019884624838656..2000000000000000039769249677312");
    EXPECT_EQ_STR("between: two neighbours where a double has one", between("9223372036854775807", "0x8000000000000001"),
                  "Int64=9223372036854775807..9223372036854775807 UInt64=9223372036854775807..9223372036854775809");
    EXPECT_EQ_STR("between: hex bounds, the higher one first", between("0x9", "-0x5"),
                  "Int8=-5..9 UInt8=0..9 Int16=-5..9 UInt16=0..9 Int32=-5..9 UInt32=0..9 Int64=-5..9 UInt64=0..9");
    EXPECT_EQ_STR("between: one bound hex: no float", between("1", "0x2"),
                  "Int8=1..2 UInt8=1..2 Int16=1..2 UInt16=1..2 Int32=1..2 UInt32=1..2 Int64=1..2 UInt64=1..2");
    EXPECT_EQ_STR("between: not a number bounds no integer", between("nan", "5"), "Float=nan..5 Double=nan..5");
    EXPECT_EQ_STR("between: hex no width holds", between("0x1FFFFFFFFFFFFFFFFFF", "5"), "refused");
    between("5", "9");
    EXPECT_EQ_STR("between: no lower bound", between("", "5"), "refused");
    between("5", "9");
    EXPECT_EQ_STR("between: no upper bound", between("5", "\n"), "refused");
    between("5", "9");
    EXPECT_EQ_STR("between: a width of its own is no set of widths", between("5", "9", DataType::Int32), "refused");
}

static void Test_Radar_NamesOnTheWire() {
    using namespace Radar;
    int types = 0, scans = 0, rounds = 0;
    for (int i = 0; i <= static_cast<int>(DataType::NumericAll); ++i) {
        DataType back = i ? DataType::Int8 : DataType::Bool;
        types += TryParseDataType(NameOf(static_cast<DataType>(i)), back) && back == static_cast<DataType>(i);
    }
    for (int i = 0; i <= static_cast<int>(ScanType::EndsWith); ++i) {
        ScanType back = i ? ScanType::Exact : ScanType::EndsWith;
        scans += TryParseScanType(NameOf(static_cast<ScanType>(i)), back) && back == static_cast<ScanType>(i);
    }
    for (RoundMode m : { RoundMode::Round, RoundMode::Trunc, RoundMode::Ceil }) {
        RoundMode back = m == RoundMode::Round ? RoundMode::Ceil : RoundMode::Round;
        rounds += TryParseRoundMode(NameOf(m), back) && back == m;
    }
    EXPECT("names: every data type's own", types == static_cast<int>(DataType::NumericAll) + 1);
    EXPECT("names: every scan type's own", scans == static_cast<int>(ScanType::EndsWith) + 1);
    EXPECT("names: every rounding's own", rounds == 3);
    const std::pair<const char*, SortKey> keys[] = {
        { "", SortKey::ScanOrder }, { "scan", SortKey::ScanOrder }, { "addr", SortKey::Address }, { "address", SortKey::Address },
        { "value", SortKey::Value }, { "class", SortKey::ClassName }, { "field", SortKey::FieldName },
        { "instance", SortKey::InstanceName }, { "type", SortKey::FieldType }, { "offset", SortKey::Offset }, { "index", SortKey::InstanceIndex } };
    for (const auto& [name, key] : keys) {
        SortKey back = key == SortKey::Value ? SortKey::Offset : SortKey::Value;
        EXPECT(name, TryParseSortKey(name, back) && back == key);
    }
    for (const char* t : { "IntProperty", "Int64Property", "UInt32Property", "UInt64Property", "Int16Property", "UInt16Property", "ByteProperty", "Int8Property" })
        EXPECT(t, SelectArrayInnerKey({ "FloatProperty", t, "IntProperty" }, { "X", "A", "B" }) == 1);
    for (const char* f : { "SlotId", "DisplayNAME", "Tag", "KeyOf", "Row" })
        EXPECT(f, SelectArrayInnerKey({ "IntProperty", "NameProperty", "NameProperty" }, { "Id", "Plain", f }) == 2);
    EXPECT("key: of several plain names the first", SelectArrayInnerKey({ "NameProperty", "NameProperty" }, { "Foo", "Bar" }) == 0);
    EXPECT("snapshot: a width of its own captures nothing", SelectSnapshotNumericFields({ "IntProperty" }, DataType::Int32).empty());
}

static void Test_Radar_TextPredicates() {
    using namespace Radar;
    auto is = [](ScanType st, const char* cur, const char* t, bool cs) { return CompareStringPredicate(st, cur, t, cs); };
    EXPECT("text: starts with, either case", is(ScanType::StartsWith, "SwordOfDawn", "SWORD", false) && !is(ScanType::StartsWith, "SwordOfDawn", "SWORD", true));
    EXPECT("text: ...its own case", is(ScanType::StartsWith, "SwordOfDawn", "Sword", true) && !is(ScanType::StartsWith, "SwordOfDawn", "ofD", false));
    EXPECT("text: ends with, either case", is(ScanType::EndsWith, "SwordOfDawn", "DAWN", false) && !is(ScanType::EndsWith, "SwordOfDawn", "DAWN", true));
    EXPECT("text: ...its own case", is(ScanType::EndsWith, "SwordOfDawn", "Dawn", true) && !is(ScanType::EndsWith, "SwordOfDawn", "Dusk", false));
    EXPECT("text: holds, either case", is(ScanType::Contains, "SwordOfDawn", "OFD", false) && !is(ScanType::Contains, "SwordOfDawn", "OFD", true));
    for (bool cs : { false, true })
        for (ScanType st : { ScanType::StartsWith, ScanType::EndsWith, ScanType::Contains }) {
            EXPECT("text: the whole of it", is(st, "abc", "abc", cs));
            EXPECT("text: nothing is in everything", is(st, "abc", "", cs) && is(st, "", "", cs));
            EXPECT("text: a longer one never is", !is(st, "abc", "abcd", cs) && !is(st, "abc", "zabc", cs) && !is(st, "", "a", cs));
        }
    EXPECT("text: a part of it is not it", !is(ScanType::Exact, "abc", "abcd", false) && !is(ScanType::Exact, "abcd", "abc", false) && is(ScanType::Exact, "abc", "ABC", false));
    const double cur[3] = { 1, 2, 3 }, lo[3] = { 0, 0, 0 };
    EXPECT("vector: between with no upper bound", !CompareVectorPredicate(ScanType::Between, cur, lo, nullptr, RoundMode::Round));
    const uint8_t b[8] = { 5 };
    EXPECT("number: between with no upper bound", !ComparePredicate(DataType::Int32, ScanType::Between, b, b, nullptr, RoundMode::Round));
    EXPECT("number: a string has no order as one", !ComparePredicate(DataType::FString, ScanType::Exact, b, b, b, RoundMode::Round));
}

static void Test_Radar_ValueText() {
    using namespace Radar;
    auto number = [](double v) { Candidate c; std::memcpy(c.prevValue, &v, 8); return FormatCandidateValue(c, DataType::Double, {}); };
    EXPECT_EQ_STR("shown: not a number", number(std::nan("")), "nan");
    EXPECT_EQ_STR("shown: infinity", number(HUGE_VAL), "inf");
    EXPECT_EQ_STR("shown: ...below", number(-HUGE_VAL), "-inf");
    EXPECT_EQ_STR("shown: zero", number(0.0), "0");
    EXPECT_EQ_STR("shown: a zero with a sign", number(-0.0), "0");
    EXPECT_EQ_STR("shown: six figures from the first that is one", number(0.000123456789), "0.000123457");
    EXPECT_EQ_STR("shown: whole numbers past six figures", number(1234567.75), "1234568");
    EXPECT_EQ_STR("shown: 100 keeps its zeros", number(100.0), "100");
    EXPECT_EQ_STR("shown: no more places than a double has", number(1.25e-16), "0.00000000000000013");
    Candidate c;
    const double v[3] = { 1.5, -2, 1e20 };
    std::memcpy(c.prevValue, v, sizeof v);
    EXPECT_EQ_STR("shown: a vector", FormatCandidateValue(c, DataType::FVector, {}), "1.5, -2, 100000000000000000000");
    c.prevStr = "Excalibur";
    EXPECT_EQ_STR("shown: a string", FormatCandidateValue(c, DataType::FName, {}), "Excalibur");
    FieldDescriptor odd;
    odd.fieldType = "ObjectProperty";
    EXPECT_EQ_STR("shown: a field that is no number, in a scan over numbers", FormatCandidateValue(c, DataType::NumericAll, odd), "");
}

static void Test_Radar_GridColumns() {
    using namespace Radar;
    auto order = [](const std::vector<uint32_t>& v) { std::string s; for (uint32_t i : v) s += static_cast<char>('0' + i); return s; };
    std::vector<FieldDescriptor> descs(4);
    descs[0] = { "ClsAlpha", "DefKilo", "Zulu", "IntProperty", 0x30 };
    descs[1] = { "ClsBravo", "DefLima", "Mike", "FloatProperty", 0x20 };
    descs[2] = { "ClsCharlie", "DefNovember", "Yankee[].Oscar", "ByteProperty", 0x10 };
    descs[3] = { "", "", "Papa", "NoSuchProperty", 0x40 };
    descs[1].isNativeC = true;
    descs[1].guessedType = "Quebec";
    std::vector<InstanceRecord> insts = { { 0x1000, 7, "InstRomeo" }, { 0x2000, 3, "InstSierra" } };
    std::vector<Candidate> c(4);
    const int32_t whole = 77;
    const float real = 5.5f;
    std::memcpy(c[0].prevValue, &whole, 4);
    std::memcpy(c[1].prevValue, &real, 4);
    c[2].prevValue[0] = 66;
    for (uint32_t i = 0; i < 4; ++i) { c[i].descriptorIdx = i; c[i].instanceIdx = i % 2; c[i].addr = 0xABC000 - i * 0x1000; }
    c[2].elementIndex = 12;
    auto view = [&](const char* filter, SortKey k = SortKey::ScanOrder, bool desc = false) {
        return order(BuildOrderedView(c, descs, insts, DataType::NumericAll, filter, k, desc, {}));
    };
    const std::pair<const char*, const char*> filters[] = {
        { "", "0123" }, { "clsBRAVO", "1" }, { "defnov", "2" }, { "zul", "0" }, { "[12].osc", "2" }, { "[]", "" }, { "byteprop", "2" },
        { "insts", "13" }, { "5.5", "1" }, { "quebec", "1" }, { "reflected", "023" }, { "0x40", "3" }, { "0xaba", "2" }, { "0x", "0123" } };
    for (const auto& [filter, want] : filters) EXPECT_EQ_STR((std::string("filter: ") + filter).c_str(), view(filter), want);
    EXPECT_EQ_STR("sort: by the value of each row's own width", view("", SortKey::Value), "3120");
    EXPECT_EQ_STR("sort: ...from the top", view("", SortKey::Value, true), "0213");
    EXPECT_EQ_STR("sort: by type", view("", SortKey::FieldType), "2103");
    EXPECT_EQ_STR("sort: by field as shown", view("", SortKey::FieldName), "1320");
    EXPECT_EQ_STR("sort: by instance", view("", SortKey::InstanceName), "0213");
    EXPECT_EQ_STR("sort: by address", view("", SortKey::Address), "3210");
    const auto h = BuildClassHistogram({ c[1], c[0], c[1], c[3], c[2] }, descs);
    EXPECT("histogram: the most first, then by name, and no class is not one", h.size() == 3 && h[0] == std::make_pair(std::string("ClsBravo"), 2)
           && h[1].first == "ClsAlpha" && h[2].first == "ClsCharlie");

    // Values that text would order wrongly.
    std::vector<Candidate> v(4);
    const double places[4][3] = { { 100, 0, 0 }, { 20, 5, 1 }, { 20, 5, -3 }, { -4, 9, 9 } };
    for (int i = 0; i < 4; ++i) std::memcpy(v[i].prevValue, places[i], sizeof places[i]);
    EXPECT_EQ_STR("sort: vectors by X, then Y, then Z, as numbers",
                  order(BuildOrderedView(v, descs, insts, DataType::FVector, "", SortKey::Value, false, {})), "3210");
    std::vector<Candidate> s(3);
    s[0].prevStr = "b"; s[1].prevStr = "c"; s[2].prevStr = "a";
    EXPECT_EQ_STR("sort: strings", order(BuildOrderedView(s, descs, insts, DataType::FString, "", SortKey::Value, false, {})), "201");
    // A value that is not a number is neither smaller nor bigger than any, which is no order at all: it goes after all.
    const float nan = std::nanf("");
    std::vector<Candidate> n(8);
    const float reals[8] = { 3, nan, 1, nan, 2, 5, nan, 4 };
    for (int i = 0; i < 8; ++i) std::memcpy(n[i].prevValue, &reals[i], 4);
    EXPECT_EQ_STR("sort: what is not a number comes last",
                  order(BuildOrderedView(n, descs, insts, DataType::Float, "", SortKey::Value, false, {})), "24075136");
}

static void Test_Radar_GroupColumnsAndPicks() {
    using namespace Radar;
    auto order = [](const std::vector<uint32_t>& v) { std::string s; for (uint32_t i : v) s += static_cast<char>('0' + i); return s; };
    std::vector<FieldDescriptor> descs(5);
    descs[0] = { "ClsAlpha", "DefKilo", "Zulu", "IntProperty", 0x30 };
    descs[1] = { "ClsBravo", "DefLima", "Mike", "FloatProperty", 0x20 };
    descs[2] = { "ClsCharlie", "DefKilo", "Yankee[]", "IntProperty", 0x10 };
    descs[3] = { "ClsBravo", "", "Papa", "IntProperty", 0x40 };
    descs[4] = { "ClsBravo", "", "Tango", "IntProperty", 0x44 };
    std::vector<InstanceRecord> insts = { { 0x1000, 7, "InstSierra" }, { 0x2000, 3, "InstRomeo" }, { 0x3000, 5, "InstUniform" } };
    auto whole = [](uint32_t d, uintptr_t addr, int32_t v, int32_t off = 0, int32_t el = -1) {
        GroupSlotMatch m; m.descriptorIdx = d; m.leafAddr = addr; m.offset = off; m.elementIndex = el; std::memcpy(m.prevValue, &v, 4); return m; };
    auto real = [&](uint32_t d, uintptr_t addr, float v, int32_t off = 0) { GroupSlotMatch m = whole(d, addr, 0, off); std::memcpy(m.prevValue, &v, 4); return m; };
    std::vector<SlotSpec> slots(2);
    slots[0].dt = DataType::NumericAll;
    slots[1].dt = DataType::NumericAll;
    std::vector<GroupCandidate> g(3);
    g[0].instanceIdx = 0; g[0].slotMatches = { { whole(0, 0x10, 77, 0x30) }, { real(1, 0x14, 1.5f, 0x20) } };
    g[1].instanceIdx = 1; g[1].slotMatches = { { real(1, 0x20, 5.5f, 0x18) }, { whole(2, 0x24, 66, 0x10, 12) } };
    g[2].instanceIdx = 2; g[2].slotMatches = { { }, { whole(2, 0x34, 9, 0x10, 4) } };
    auto view = [&](const char* filter, SortKey k = SortKey::ScanOrder, bool desc = false, const std::unordered_set<std::string>& ex = {}) {
        return order(BuildGroupOrderedView(g, slots, descs, insts, filter, k, desc, ex)); };
    const std::pair<const char*, const char*> filters[] = {
        { "", "012" }, { "clsalpha", "0" }, { "deflima", "01" }, { "ZULU", "0" }, { "yankee[12]", "1" }, { "[]", "" }, { "66", "1" }, { "1.5", "0" },
        { "romeo", "1" }, { "lima 66", "1" }, { "lima\t77\r\n", "0" }, { "66 77", "" } };
    for (const auto& [filter, want] : filters) EXPECT_EQ_STR((std::string("group filter: ") + filter).c_str(), view(filter), want);
    EXPECT_EQ_STR("group: scan order from the end", view("", SortKey::ScanOrder, true), "210");
    EXPECT_EQ_STR("group sort: value at each row's own width, an empty slot 0", view("", SortKey::Value), "210");
    EXPECT_EQ_STR("group sort: ...from the top", view("", SortKey::Value, true), "012");
    EXPECT_EQ_STR("group sort: offset", view("", SortKey::Offset), "210");
    EXPECT_EQ_STR("group sort: class of the first slot that has one", view("", SortKey::ClassName), "012");
    EXPECT_EQ_STR("group sort: instance", view("", SortKey::InstanceName), "102");
    EXPECT_EQ_STR("group sort: index", view("", SortKey::InstanceIndex), "120");
    EXPECT_EQ_STR("group: a class left out, by the object's own", view("", SortKey::ScanOrder, false, { "ClsBravo" }), "02");
    std::vector<GroupCandidate> none(1);
    none[0].slotMatches.resize(2);
    EXPECT("group histogram: a candidate with no leaf has no class", BuildGroupClassHistogram(none, descs).empty());
    EXPECT_EQ_STR("group sort: ...and is no reason to fall", order(BuildGroupOrderedView(none, slots, descs, insts, "", SortKey::ClassName, false, {})), "0");
    std::vector<GroupCandidate> n(6);
    const float nan = std::nanf(""), reals[6] = { 3, nan, 1, nan, 2, 0.5f };
    for (int i = 0; i < 6; ++i) n[i].slotMatches = { { real(1, 0x100, reals[i]) }, { } };
    EXPECT_EQ_STR("group sort: what is not a number comes last", order(BuildGroupOrderedView(n, slots, descs, insts, "", SortKey::Value, false, {})), "524013");

    auto pick = [&](const std::vector<std::vector<GroupSlotMatch>>& m, const char* filter = "") {
        std::string s;
        for (size_t p : PickGroupWitnessAssignment(m, slots, descs, SplitFilterTerms(filter))) s += static_cast<char>('0' + p);
        return s; };
    EXPECT_EQ_STR("pick: a term's zero gives way to its other leaf", pick({ { whole(0, 1, 0), whole(0, 2, 4) }, { whole(3, 3, 1) } }, "zulu"), "10");
    EXPECT_EQ_STR("pick: the second slot takes the term the first left", pick({ { whole(0, 1, 1) }, { whole(0, 2, 1), whole(1, 3, 1) } }, "zulu mike"), "01");
    EXPECT_EQ_STR("pick: ...and a used one again when no other fits", pick({ { whole(0, 1, 1) }, { whole(3, 4, 1), whole(0, 2, 1) } }, "zulu"), "01");
    EXPECT_EQ_STR("pick: a term's leaf shown above is not shown again", pick({ { whole(0, 1, 1) }, { whole(0, 1, 1), whole(0, 2, 1) } }, "zulu"), "01");
    EXPECT_EQ_STR("pick: a sibling before the first free leaf, not a zero one", pick({ { whole(0, 1, 1) }, { whole(3, 5, 1), whole(2, 6, 0), whole(2, 7, 1) } }), "02");
    EXPECT_EQ_STR("pick: ...a zero one when that is all", pick({ { whole(0, 1, 1) }, { whole(3, 5, 1), whole(2, 6, 0) } }), "01");
    EXPECT_EQ_STR("pick: ...never the one shown", pick({ { whole(0, 1, 1) }, { whole(3, 5, 1), whole(0, 1, 1), whole(2, 6, 1) } }), "02");
    EXPECT_EQ_STR("pick: two that no class declares are not siblings", pick({ { whole(3, 1, 1) }, { whole(0, 5, 1), whole(4, 6, 1) } }), "00");
    EXPECT_EQ_STR("pick: a leaf with no field is taken as the first free one", pick({ { whole(0, 1, 1) }, { whole(9, 5, 1), whole(3, 6, 1) } }), "00");
    EXPECT_EQ_STR("pick: three slots for two leaves: the last shows one again", pick({ { whole(0, 1, 1), whole(3, 2, 1) }, { whole(0, 1, 1) }, { whole(0, 1, 1), whole(3, 2, 1) } }), "101");
    // Shown last where a list of leaves is ordered, and no reason to fall.
    const auto leaves = OrderGroupSlotLeaves({ whole(5, 1, 1), whole(0, 2, 1) }, { { "Own", "Own", "A" } });
    EXPECT("leaves: one with no field is behind the object's own", leaves.size() == 2 && leaves[0] == 1 && leaves[1] == 0);
    EXPECT_EQ_STR("leaf: no field, no text", GroupSlotValueString(whole(5, 1, 7), slots[0], descs), "");
    EXPECT("terms: every kind of white space", SplitFilterTerms("a\tb\nc\rd e").size() == 5);
    EXPECT("zero: a sign and a tab are no digits", IsZeroValueText("+0,\t-0.0"));
}

static void Test_Radar_SessionsLeftIdle() {
    using namespace Radar;
    const uint64_t A = 0xA301;
    const auto past = std::chrono::steady_clock::now() - kScanSessionIdleExpiry - std::chrono::seconds(5);
    auto run = [&](auto& mgr, auto begin, auto read) {
        auto age = [&](uint64_t id) { return read(id, [&](auto& s) { const_cast<std::remove_const_t<std::remove_reference_t<decltype(s)>>&>(s).lastUse = past; }); };
        auto there = [&](uint64_t id) { return read(id, [](auto&) {}); };
        const uint64_t a = begin();
        uint64_t told = 0;
        std::chrono::steady_clock::time_point used{};
        read(a, [&](auto& s) { told = s.id; used = s.lastUse; });
        EXPECT("idle: a session knows its number, and is new", told == a && std::chrono::steady_clock::now() - used < std::chrono::seconds(60));
        age(a);
        const uint64_t b = begin();
        EXPECT("idle: the next one drops the one left", !there(a) && there(b));
        const uint64_t c = begin();
        age(b);
        EXPECT("idle: ending one drops another left", mgr.End(A, c) && !there(b));
        const uint64_t d = begin(), e = begin();
        age(d);
        EXPECT("idle: ...and so does a refine", mgr.RefineWith(A, e, [](auto&) {}) && !there(d) && there(e));
        std::vector<uint64_t> many;
        for (size_t i = 0; i <= kMaxSessionsPerOwner; ++i) many.push_back(begin());
        EXPECT("idle: no more than an owner may have", mgr.DropOwner(A) == kMaxSessionsPerOwner && !there(many.back()));
        const uint64_t f = begin();
        mgr.DropAll();
        EXPECT("idle: all of them", !there(f));
    };
    auto& one = SessionManager::Instance();
    run(one, [&] { return one.Begin(A, DataType::Int32, {}, {}, {}); }, [&](uint64_t id, auto fn) { return one.ViewWith(A, id, fn); });
    // A group session is used by being read: aged from inside the read, it stays so.
    auto& many = GroupSessionManager::Instance();
    run(many, [&] { return many.Begin(A, {}, {}, {}, {}, false, 8); }, [&](uint64_t id, auto fn) { return many.WithSession(A, id, fn); });
}

// [RADAR-REFINE-HOLDS-MU] A refine re-reads the game and can take long: it may hold its own session, never the others.
static void Test_Radar_ARefineHoldsOnlyItsOwnSession() {
    using namespace Radar;
    const uint64_t A = 0xA401, B = 0xA402;
    auto run = [&](auto& mgr, auto begin, auto view) {
        const uint64_t mine = begin(A), ended = begin(A);
        // Runs one refine until told to go on, and `meanwhile` beside it; true when `meanwhile` did not wait for it.
        auto during = [&](uint64_t id, auto meanwhile, auto after) {
            std::promise<void> entered, go;
            std::thread refine([&] {
                mgr.RefineWith(A, id, [&](auto& s) { entered.set_value(); go.get_future().wait(); after(s); });
            });
            entered.get_future().wait();
            auto other = std::async(std::launch::async, meanwhile);
            const bool free = other.wait_for(std::chrono::seconds(2)) == std::future_status::ready;
            go.set_value();
            refine.join();
            other.wait();
            return free;
        };
        bool all = false;
        EXPECT("refine: another client's scan, view, refine, end and leaving do not wait for it", during(mine, [&] {
            const uint64_t b = begin(B);
            all = view(B, b, [](auto&) {}) && mgr.RefineWith(B, b, [](auto&) {}) && mgr.End(B, b) && mgr.DropOwner(B) == 0;
        }, [](auto&) {}) && all);
        bool gone = false;
        size_t left = 99;
        EXPECT("refine: its own session can be ended meanwhile", during(ended, [&] { gone = mgr.End(A, ended); },
               [&](auto& s) { s.instances.resize(3); left = s.instances.size(); }) && gone);
        EXPECT("refine: ...and stays whole for it until it is done", left == 3 && !view(A, ended, [](auto&) {}));
        size_t seen = 0;
        EXPECT("refine: a view of the session being refined waits for the result",
               !during(mine, [&] { view(A, mine, [&](auto& s) { seen = s.instances.size(); }); },
                       [](auto& s) { s.instances.resize(5); }) && seen == 5);
        mgr.DropAll();
    };
    auto& one = SessionManager::Instance();
    run(one, [&](uint64_t o) { return one.Begin(o, DataType::Int32, {}, {}, {}); },
        [&](uint64_t o, uint64_t id, auto fn) { return one.ViewWith(o, id, fn); });
    auto& many = GroupSessionManager::Instance();
    run(many, [&](uint64_t o) { return many.Begin(o, {}, {}, {}, {}, false, 8); },
        [&](uint64_t o, uint64_t id, auto fn) { return many.WithSession(o, id, fn); });
}

#define RUN(fn) do { if (g_trace) std::printf("[run] %s\n", #fn); fn(); } while (0)

// [PATH-MODULE-NAME-UTF8] get_ce_pointer_info's ce_base is never cut: snprintf'd into a char[128], a long stem
// would lose the closing quote and the RVA silently, and on a UTF-8 name a cut can split a sequence that json::dump
// throws on.
static void Test_Renge_CeModuleRelative_NeverTruncates() {
    EXPECT_EQ_STR("short", Renge::CeModuleRelative("Game-Win64-Shipping.exe", 0x8A12340ull),
                  "\"Game-Win64-Shipping.exe\"+8A12340");
    std::string longStem(110, 'A');
    EXPECT_EQ_STR("110-char stem keeps its +RVA",
                  Renge::CeModuleRelative(longStem + ".exe", 0x8A12340ull),
                  "\"" + longStem + ".exe\"+8A12340");
    std::string cjk;
    for (int i = 0; i < 40; ++i) cjk += "\xE9\x81\x8A";   // 40 x 遊 = 120 bytes
    std::string out = Renge::CeModuleRelative(cjk + ".exe", 0x1234ull);
    EXPECT("40 CJK chars keep the suffix", out.size() >= 6 && out.compare(out.size() - 6, 6, "\"+1234") == 0);
    EXPECT_EQ_STR("zero rva", Renge::CeModuleRelative("G.exe", 0), "\"G.exe\"+0");
}

// [CEPTR-OBJECTS-2026-11-19] get_ce_pointer_info's chain, resolved the way Cheat Engine resolves a pointer record
// (MemoryRecordUnit.pas, TMemoryRecord.GetRealAddress): [base] is read before the first offset is added, then one more
// read per offset but offsets[0], which is only added. Each layout row's fake FUObjectArray holds its chunk table at
// that row's Objects offset and a decoy table, of the same shape, in every other qword: a chain that starts from the
// wrong field lands on a decoy object or leaves the fake memory, never on the right object by accident.
namespace {

struct CeFakeMemory {
    std::vector<std::pair<uintptr_t, size_t>> regions;
    void Add(const void* p, size_t n) { regions.emplace_back(reinterpret_cast<uintptr_t>(p), n); }
    bool ReadPtr(uintptr_t addr, uintptr_t& out) const {
        for (const auto& [start, size] : regions) {
            if (addr >= start && size >= sizeof(uintptr_t) && addr - start <= size - sizeof(uintptr_t)) {
                std::memcpy(&out, reinterpret_cast<const void*>(addr), sizeof(out));
                return true;
            }
        }
        return false;
    }
};

// The address CE shows for the record; 0 when one of its reads leaves the fake memory.
uintptr_t CeResolve(const CeFakeMemory& mem, uintptr_t base, const std::vector<int>& offsets) {
    uintptr_t addr = base;
    for (size_t i = offsets.size(); i-- > 0;) {
        uintptr_t value = 0;
        if (!mem.ReadPtr(addr, value)) return 0;
        addr = value + static_cast<uintptr_t>(static_cast<intptr_t>(offsets[i]));
    }
    return addr;
}

}  // namespace

static void Test_Aura_CeChunkedChain_ResolvesAsCheatEngineReadsIt() {
    struct Row { const char* name; int objectsOffset; int itemSize; int itemObjOffset; };
    // Each Objects offset a preset row latches, with the item geometries Aura detects.
    const Row rows[] = {
        { "Default (ObjObjects)",                    0x00, 16, 0x00 },
        { "UE5-Extended (base)",                     0x10, 24, 0x00 },
        { "UE5-Extended (base), 5.7+ unpacked item", 0x10, 24, 0x08 },
        { "MindsEye (ObjObjects)",                   0x18, 32, 0x10 },
        { "MindsEye-Extended (base)",                0x28, 32, 0x10 },
        { "PBZ (ObjObjects)",                        0x08, 24, 0x00 },
        { "PBZ-Base (base)",                         0x18, 24, 0x00 },
    };
    constexpr int kPerChunk = Grimoire::OBJECTS_PER_CHUNK;
    const int32_t indices[] = { 0, 5, kPerChunk + 77, 2 * kPerChunk + 127 };
    constexpr int kChunks = 3, kItemsUsed = 128, kObjBytes = 0x80;
    auto addrOf = [](const void* p) { return reinterpret_cast<uintptr_t>(p); };

    for (const Row& r : rows) {
        CeFakeMemory mem;
        // [0] the real table, [1] the decoy.
        std::vector<uint8_t> objs[2];
        std::vector<std::vector<uint8_t>> chunks[2];
        std::vector<uintptr_t> tables[2];
        for (int t = 0; t < 2; ++t) {
            objs[t].assign(std::size(indices) * kObjBytes, 0);
            chunks[t].assign(kChunks, std::vector<uint8_t>(static_cast<size_t>(kItemsUsed) * r.itemSize, 0));
            tables[t].resize(kChunks);
            for (int c = 0; c < kChunks; ++c) {
                tables[t][c] = addrOf(chunks[t][c].data());
                mem.Add(chunks[t][c].data(), chunks[t][c].size());
            }
            mem.Add(tables[t].data(), tables[t].size() * sizeof(uintptr_t));
            mem.Add(objs[t].data(), objs[t].size());
            for (size_t k = 0; k < std::size(indices); ++k) {
                const int32_t i = indices[k];
                const uintptr_t obj = addrOf(objs[t].data() + k * kObjBytes);
                std::memcpy(chunks[t][i / kPerChunk].data() + static_cast<size_t>(i % kPerChunk) * r.itemSize
                                + r.itemObjOffset, &obj, sizeof(obj));
            }
        }
        alignas(8) uint8_t array[0x40] = {};
        for (int q = 0; q < static_cast<int>(sizeof(array)); q += 8) {
            const uintptr_t tbl = addrOf(tables[q == r.objectsOffset ? 0 : 1].data());
            std::memcpy(array + q, &tbl, sizeof(tbl));
        }
        mem.Add(array, sizeof(array));
        const uintptr_t anchor = addrOf(array);

        for (size_t k = 0; k < std::size(indices); ++k) {
            const int32_t i = indices[k];
            for (int field : { 0x00, 0x44 }) {
                const Aura::CeChunkedChain chain =
                    Aura::BuildCeChunkedChain(anchor, r.objectsOffset, i, r.itemSize, r.itemObjOffset, field);
                char lbl[192];
                std::snprintf(lbl, sizeof lbl, "[CEPTR-OBJECTS] %s: CE resolves slot %d +0x%X onto that object's field",
                              r.name, i, field);
                EXPECT_EQ_U64(lbl, CeResolve(mem, chain.base, chain.offsets),
                              addrOf(objs[0].data() + k * kObjBytes) + static_cast<uintptr_t>(field));
                std::snprintf(lbl, sizeof lbl, "[CEPTR-OBJECTS] %s: slot %d's chunk and place in it", r.name, i);
                EXPECT(lbl, chain.chunkIndex == i / kPerChunk && chain.withinChunk == i % kPerChunk);
            }
        }
    }
}

// [PATH-METHODE-NO8DOT3] The CE-plugin inject path (Methode.cpp) narrows the long path with WC_NO_BEST_FIT_CHARS and
// falls back to the 8.3 alias -- which must be narrowed under the same check. On a volume without 8.3 names
// GetShortPathNameW returns the long path, so a re-narrowing with flags 0 and no used-default check would send a
// '?'-bearing string to CE's InjectDLL (LoadLibraryA), and the user would see the generic "32-bit / anti-cheat /
// administrator" failure.
// [PATH-MODULE-NAME-UTF8] CE's own name for a module, as UTF-8: what ANSI Module32First
// puts in szModule -- best fit, then cut after the ANSI path's last 0x5C byte (a DBCS trail byte can be 0x5C).
// get_ce_pointer_info's ce_base is built from it.
static void Test_Methode_CeModuleNameUtf8() {
    auto n = [](const wchar_t* w, unsigned cp) { return Methode::CeModuleNameUtf8(w, std::wcslen(w), cp); };
    EXPECT_EQ_STR("kana on 950 -> ???", n(L"\u30B2\u30FC\u30E0-Win64-Shipping.exe", 950), "???-Win64-Shipping.exe");
    EXPECT_EQ_STR("e-acute best fit on 950 -> e", n(L"Caf\u00E9-Win64-Shipping.exe", 950), "Cafe-Win64-Shipping.exe");
    EXPECT_EQ_STR("TM on 950 -> ?", n(L"Game\u2122-Win64-Shipping.exe", 950), "Game?-Win64-Shipping.exe");
    EXPECT_EQ_STR("Big5-held name kept (UTF-8)", n(L"\u904A\u6232-Win64-Shipping.exe", 950),
                  "\xE9\x81\x8A\xE6\x88\xB2-Win64-Shipping.exe");
    EXPECT_EQ_STR("0x5C trail byte on 950: gong-fu -> fu", n(L"\u529F\u592B-Win64-Shipping.exe", 950),
                  "\xE5\xA4\xAB-Win64-Shipping.exe");
    EXPECT_EQ_STR("0x5C trail byte on 932: so-do -> do", n(L"\u30BD\u30FC\u30C9-Win64-Shipping.exe", 932),
                  "\xE3\x83\xBC\xE3\x83\x89-Win64-Shipping.exe");
    EXPECT_EQ_STR("ASCII unchanged", n(L"Tony's-Win64-Shipping.exe", 950), "Tony's-Win64-Shipping.exe");
    EXPECT_EQ_STR("empty", n(L"", 950), "");
}

static void Test_Methode_NarrowForAnsiLoad() {
    const wchar_t* tm = L"D:\\Tools\\CE\u2122\\UE5Dumper.dll";
    EXPECT_EQ_STR("TM, no 8.3 alias (short == long): refused",
                  Methode::NarrowForAnsiLoad(tm, tm, 950), "");
    EXPECT_EQ_STR("TM, no short path at all: refused",
                  Methode::NarrowForAnsiLoad(tm, nullptr, 950), "");
    const wchar_t* kana = L"D:\\\u30C4\u30FC\u30EB\\UE5Dumper.dll";
    EXPECT_EQ_STR("katakana, short == long: refused", Methode::NarrowForAnsiLoad(kana, kana, 950), "");
    EXPECT_EQ_STR("TM, ASCII 8.3 alias: the alias",
                  Methode::NarrowForAnsiLoad(tm, L"D:\\Tools\\CE~1\\UE5Dumper.dll", 950),
                  "D:\\Tools\\CE~1\\UE5Dumper.dll");
    const wchar_t* gongju = L"D:\\\u5DE5\u5177\\UE5Dumper.dll";   // 工具: Big5 A4 75 A8 E3
    EXPECT_EQ_STR("Big5-representable: its exact bytes",
                  Methode::NarrowForAnsiLoad(gongju, gongju, 950), "D:\\\xA4u\xA8\xE3\\UE5Dumper.dll");
    const wchar_t* bjork = L"D:\\Bj\u00F6rk\\UE5Dumper.dll";
    EXPECT_EQ_STR("best fit is never taken (Bjork is not Bj\\xF6rk's folder)",
                  Methode::NarrowForAnsiLoad(bjork, bjork, 950), "");
    EXPECT_EQ_STR("1252 holds o-umlaut exactly",
                  Methode::NarrowForAnsiLoad(bjork, bjork, 1252), "D:\\Bj\xF6rk\\UE5Dumper.dll");
    EXPECT_EQ_STR("ASCII is itself", Methode::NarrowForAnsiLoad(L"C:\\CE\\UE5Dumper.dll", nullptr, 950),
                  "C:\\CE\\UE5Dumper.dll");
    EXPECT_EQ_STR("UTF-8 ANSI code page: UTF-8 as is",
                  Methode::NarrowForAnsiLoad(tm, tm, CP_UTF8), "D:\\Tools\\CE\xE2\x84\xA2\\UE5Dumper.dll");
    // An ASCII alias is preferred even when the long path narrows exactly: the bytes are made in
    // CE's code page but decoded in the GAME's (Locale Emulator gives it another).
    EXPECT_EQ_STR("ASCII alias preferred over an exact non-ASCII narrowing",
                  Methode::NarrowForAnsiLoad(gongju, L"D:\\5DE5~1\\UE5Dumper.dll", 950), "D:\\5DE5~1\\UE5Dumper.dll");
    // A REAL 8.3 alias of the FILE shortens the leaf too (UE5DUM~1.DLL), and the game then maps our DLL under that
    // name: the plugin's own post-inject name check misses it and calls every successful inject a manual map. An ASCII
    // path is never aliased; an alias whose leaf is not the DLL's own name is never used.
    EXPECT_EQ_STR("an ASCII path is never aliased",
                  Methode::NarrowForAnsiLoad(L"C:\\Program Files\\CE\\UE5Dumper.dll",
                                             L"C:\\PROGRA~1\\CE\\UE5Dumper.dll", 950),
                  "C:\\Program Files\\CE\\UE5Dumper.dll");
    EXPECT_EQ_STR("a file alias (leaf UE5DUM~1.DLL) is never used: the exact narrowing instead",
                  Methode::NarrowForAnsiLoad(gongju, L"D:\\5DE5~1\\UE5DUM~1.DLL", 950),
                  "D:\\\xA4u\xA8\xE3\\UE5Dumper.dll");
    EXPECT_EQ_STR("a file alias for an unrepresentable path: refused, not a renamed load",
                  Methode::NarrowForAnsiLoad(tm, L"D:\\Tools\\CE~1\\UE5DUM~1.DLL", 950), "");
}

// The alias the plugin hands NarrowForAnsiLoad: the FOLDER's 8.3 form plus the DLL's own long name, built by
// Methode::FolderAliasOf, a pure function this test drives case by case. The FILE's alias (UE5DUM~1.DLL)
// would be discarded by the leaf guard, silently losing the preferred ASCII alias.
// The maintainer's path shapes (tools/verify/path_shape_folders.py): a folder no ANSI code page holds is refused
// without an alias and injects through an ASCII folder alias; CE's name for such an exe is its best-fit view.
static void Test_Methode_MaintainersShapes() {
    const wchar_t* letterlike = L"D:\\™ ℣ ℤ ℥ Ω ℧ ℨ ℩ K Å ℬ ℭ ℮ ℯ ℰ ℱ Ⅎ ℳ ℴ ℵ\\UE5Dumper.dll";
    const wchar_t* signs = L"D:\\™ ℣ ℤ ℥ Ω ℧ ℨ ℩ K Å ℬ ℭ ℮ ℯ ℰ ℱ Ⅎ ℳ ℴ ℵ\\UE5Dumper.dll";
    const wchar_t* emoji = L"D:\\\U0001F600 smile\\UE5Dumper.dll";
    for (const wchar_t* p : { letterlike, signs, emoji }) {
        EXPECT("no ANSI form and no alias: refused", Methode::NarrowForAnsiLoad(p, p, 950).empty());
        EXPECT("  ...but an ASCII folder alias injects",
               Methode::NarrowForAnsiLoad(p, L"D:\\PATHSH~1\\UE5Dumper.dll", 950) == "D:\\PATHSH~1\\UE5Dumper.dll");
    }
    const std::wstring exe = L"™ ℣ ℤ ℥ Ω ℧ ℨ ℩ K Å ℬ ℭ ℮ ℯ ℰ ℱ Ⅎ ℳ ℴ ℵ.exe";
    EXPECT_EQ_STR("CE's name for the letterlike exe: its best-fit view",
                  Methode::CeModuleNameUtf8(exe.c_str(), exe.size(), 950),
                  "? ? ? ? \xCE\xA9 ? ? ? K A ? ? ? ? ? ? ? ? ? ?.exe");
}

static void Test_Methode_FolderAliasOf() {
    std::wstring asked;
    auto fake = [&asked](const std::wstring& p) -> std::wstring {
        asked = p;
        return p == L"D:\\\u5DE5\u5177\\UE5CEDumper" ? std::wstring(L"D:\\5DE5~1\\UE5CED~1") : std::wstring();
    };
    const std::wstring gongju = L"D:\\\u5DE5\u5177\\UE5CEDumper\\UE5Dumper.dll";   // D:\工具\UE5CEDumper\UE5Dumper.dll
    EXPECT("the folder's alias plus the DLL's own name",
           Methode::FolderAliasOf(gongju, fake) == L"D:\\5DE5~1\\UE5CED~1\\UE5Dumper.dll");
    EXPECT("  ...the lookup is asked about the FOLDER, never the file", asked == L"D:\\\u5DE5\u5177\\UE5CEDumper");
    EXPECT("no alias when the lookup fails", Methode::FolderAliasOf(L"D:\\x\\UE5Dumper.dll", fake).empty());
    EXPECT("no alias for a bare name", Methode::FolderAliasOf(L"UE5Dumper.dll", fake).empty());
    // The production lookup on a real folder (%TEMP%): whatever the volume's 8.3 setting, the DLL keeps its name and
    // the folder part exists.
    wchar_t tmp[MAX_PATH] = {};
    GetTempPathW(MAX_PATH, tmp);
    const std::wstring leaf = L"\\UE5Dumper.dll";
    std::wstring dir(tmp);
    while (!dir.empty() && dir.back() == L'\\') dir.pop_back();
    const std::wstring a = Methode::FolderAliasOf(dir + leaf, Methode::ShortDirOf);
    EXPECT("the real lookup answers for %TEMP%", !a.empty());
    EXPECT("  ...and keeps the DLL's own name",
           a.size() > leaf.size() && a.compare(a.size() - leaf.size(), leaf.size(), leaf) == 0);
    EXPECT("  ...under a folder that exists",
           a.size() > leaf.size() && GetFileAttributesW(a.substr(0, a.size() - leaf.size()).c_str()) != INVALID_FILE_ATTRIBUTES);
    // %TEMP% here is already 8.3-legal, so a ShortDirOf that returned its input would pass the three checks above.
    // A folder whose name is NOT 8.3-legal: where the volume keeps 8.3 names, the
    // alias must be exactly the independent GetShortPathNameW answer plus the DLL's name.
    const std::wstring odd = dir + L"\\ue5 alias \U0001F600 " + std::to_wstring(GetCurrentProcessId());
    if (CreateDirectoryW(odd.c_str(), nullptr) || GetLastError() == ERROR_ALREADY_EXISTS) {
        wchar_t sb[MAX_PATH] = {};
        const DWORD n = GetShortPathNameW(odd.c_str(), sb, MAX_PATH);
        const std::wstring independent = (n > 0 && n < MAX_PATH) ? std::wstring(sb, n) : std::wstring();
        const std::wstring got = Methode::FolderAliasOf(odd + leaf, Methode::ShortDirOf);
        if (!independent.empty() && independent != odd) {
            EXPECT("a non-8.3 folder: the alias is GetShortPathNameW's answer plus the DLL's name",
                   got == independent + leaf);
            EXPECT("  ...which differs from the long path", got != odd + leaf);
        } else {
            printf("  (note) %%TEMP%%'s volume makes no 8.3 names: the non-8.3 alias case cannot run here\n");
            EXPECT("no 8.3 names: the folder comes back unchanged", got == odd + leaf);
        }
        RemoveDirectoryW(odd.c_str());
    } else {
        EXPECT("could create the non-8.3 test folder under %TEMP%", false);
    }
}

// ----- Falsch: MinHook trampoline pre-flight ([MH-TRAMPOLINE-PREFLIGHT]) -----------------------------
// Every case is bytes measured in docs/vendor-pin-reviews.md § minhook. A case that is about one hde64 revision's answer
// pins that answer with FalschFake, so the test means the same thing after a bump; the rest run on the linked decoder.

struct FalschOverride { int offset; Falsch::HdeView view; };
struct FalschFakeCtx { const FalschOverride* rows; size_t count; };

// The linked hde64, except at the offsets a test pins to another revision's measured answer.
static Falsch::HdeView FalschFake(const uint8_t* code, int offset, void* ctx) {
    const auto* c = static_cast<const FalschFakeCtx*>(ctx);
    for (size_t i = 0; i < c->count; ++i)
        if (c->rows[i].offset == offset) return c->rows[i].view;
    return Falsch::LinkedHde(code, offset, nullptr);
}

static Falsch::HdeView FalschView(uint8_t len, uint8_t opcode, uint8_t opcode2, uint8_t modrm, uint8_t immBytes,
                                  uint64_t imm, uint32_t disp32 = 0) {
    Falsch::HdeView v;
    v.len = len;
    v.opcode = opcode;
    v.opcode2 = opcode2;
    v.modrm = modrm;
    v.modrmReg = static_cast<uint8_t>((modrm >> 3) & 7);
    v.immBytes = immBytes;
    v.imm = imm;
    v.disp32 = disp32;
    return v;
}

template <size_t N>
static Falsch::Report FalschCheck(const uint8_t (&bytes)[N], const FalschOverride* rows = nullptr, size_t count = 0) {
    FalschFakeCtx ctx{ rows, count };
    return rows ? Falsch::CheckTrampoline(bytes, N, 0x140001000ULL, &FalschFake, &ctx)
                : Falsch::CheckTrampoline(bytes, N, 0x140001000ULL);
}

static void Test_Falsch_SafeTargets() {
    using Falsch::Verdict;
    // UObject::ProcessEvent as shipped (UE 5.x): push rbp/rsi/rdi/r12 is copied, the jump back lands on push r13.
    const uint8_t pe[] = { 0x40, 0x55, 0x56, 0x57, 0x41, 0x54, 0x41, 0x55, 0x41, 0x56, 0x41, 0x57,
                           0x48, 0x81, 0xEC, 0xF0, 0x00, 0x00, 0x00 };
    Falsch::Report r = FalschCheck(pe);
    EXPECT("ProcessEvent prologue is safe", r.verdict == Verdict::Safe);
    EXPECT_EQ_U64("ProcessEvent prologue copies 4 instructions", r.copied, 4);
    EXPECT("a safe report carries no reason", r.why.empty());

    // user32!GetForegroundWindow (10.0.26100): one 5-byte store.
    const uint8_t gfw[] = { 0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x20 };
    r = FalschCheck(gfw);
    EXPECT("GetForegroundWindow prologue is safe", r.verdict == Verdict::Safe);
    EXPECT_EQ_U64("GetForegroundWindow copies 1 instruction", r.copied, 1);

    // user32!ClipCursor: jmp [rip+x] into win32u -- RIP-relative, re-pointed, and the walk ends there.
    const uint8_t clip[] = { 0xFF, 0x25, 0xBA, 0x23, 0x05, 0x00, 0xCC, 0xCC, 0xCC, 0xCC };
    r = FalschCheck(clip);
    EXPECT("an import thunk is safe", r.verdict == Verdict::Safe);
    EXPECT_EQ_U64("an import thunk copies 1 instruction", r.copied, 1);

    // MSVC CRT entry point (the holder's usual target): sub rsp,28h ; call rel32 -- the call becomes CALL_ABS.
    const uint8_t crt[] = { 0x48, 0x83, 0xEC, 0x28, 0xE8, 0x10, 0x02, 0x00, 0x00, 0x48, 0x83, 0xC4, 0x28, 0xE9,
                            0x00, 0x01, 0x00, 0x00 };
    r = FalschCheck(crt);
    EXPECT("a CRT entry point is safe", r.verdict == Verdict::Safe);
    EXPECT_EQ_U64("a CRT entry point copies 2 instructions", r.copied, 2);

    // test rcx,rcx ; jz +10h -- a short Jcc out of the patch becomes JCC_ABS.
    const uint8_t jcc[] = { 0x48, 0x85, 0xC9, 0x74, 0x10, 0x48, 0x8B, 0x01, 0xC3 };
    EXPECT("a short Jcc out of the patch is safe", FalschCheck(jcc).verdict == Verdict::Safe);

    // jz rel32 (0F 84): the near Jcc MinHook finds through hs.opcode2.
    const uint8_t jccNear[] = { 0x0F, 0x84, 0x10, 0x00, 0x00, 0x00, 0xC3 };
    EXPECT("a near Jcc is safe", FalschCheck(jccNear).verdict == Verdict::Safe);

    // jz +2 into the patch itself: copied unchanged, which is right because no length inside it changes.
    const uint8_t inner[] = { 0x74, 0x02, 0x66, 0x90, 0x48, 0x89, 0x5C, 0x24, 0x08, 0xC3 };
    r = FalschCheck(inner);
    EXPECT("a jump inside the patch is safe", r.verdict == Verdict::Safe);
    EXPECT_EQ_U64("a jump inside the patch: all 3 instructions copied", r.copied, 3);

    // A function another hook already patched: jmp rel32, the walk ends after it.
    const uint8_t hooked[] = { 0xE9, 0x00, 0x10, 0x00, 0x00, 0xCC, 0xCC };
    r = FalschCheck(hooked);
    EXPECT("an already-hooked target is safe", r.verdict == Verdict::Safe);
    EXPECT_EQ_U64("an already-hooked target copies 1 instruction", r.copied, 1);

    // RIP-relative with an immediate after the displacement: MinHook re-points the 4 bytes before the immediate.
    const uint8_t ripImm[] = { 0x48, 0x83, 0x3D, 0x10, 0x00, 0x00, 0x00, 0x7F, 0x74, 0x02, 0xC3 };
    EXPECT("cmp qword [rip+x], imm8 is safe", FalschCheck(ripImm).verdict == Verdict::Safe);

    // What MinHook only jumps back to is not copied, so Zydis is not asked about it: 06 is no instruction in 64-bit
    // mode, and the walk is still safe when hde64 does not flag it.
    const uint8_t resume[] = { 0x48, 0x89, 0x5C, 0x24, 0x08, 0x06, 0x90, 0x90 };
    const FalschOverride resumeOk[] = { { 5, FalschView(1, 0x06, 0, 0, 0, 0) } };
    r = FalschCheck(resume, resumeOk, 1);
    EXPECT("the jump-back instruction is not checked against Zydis", r.verdict == Verdict::Safe);
    EXPECT_EQ_U64("the jump-back instruction is not counted as copied", r.copied, 1);
}

static void Test_Falsch_RefusesAWrongTrampoline() {
    using Falsch::Verdict;
    const uint8_t vex[] = { 0xC4, 0xE2, 0x79, 0x8C, 0x00, 0x90, 0x90, 0x90 };
    Falsch::Report r;

    // An hde64 that does not flag xbegin as relative: trampoline.c would copy its rel32 unchanged.
    const uint8_t xbegin[] = { 0xC7, 0xF8, 0x10, 0x00, 0x00, 0x00, 0x90, 0x90 };
    const FalschOverride xbeginPlain[] = { { 0, FalschView(6, 0xC7, 0, 0xF8, 4, 0x10) } };
    r = FalschCheck(xbegin, xbeginPlain, 1);
    EXPECT("xbegin copied unchanged is refused", r.verdict == Verdict::Unsafe);
    EXPECT_EQ_U64("xbegin copied unchanged: the verdict names offset 0", r.offset, 0);
    EXPECT("xbegin copied unchanged: the reason is given", !r.why.empty());

    // hde64 at d94c64d on popcnt: 3 bytes where it is 4 -- a truncated instruction in the trampoline.
    const uint8_t popcnt[] = { 0xF3, 0x0F, 0xB8, 0xC1, 0x48, 0x89, 0x5C, 0x24, 0x08 };
    const FalschOverride popcntPin[] = { { 0, FalschView(3, 0x0F, 0xB8, 0xC1, 0, 0) } };
    r = FalschCheck(popcnt, popcntPin, 1);
    EXPECT("popcnt measured 3 bytes is refused", r.verdict == Verdict::Unsafe);

    // hde64 at d94c64d on 67 8B 05 disp32: 3 bytes with no displacement, so trampoline.c writes below its instBuf.
    const uint8_t eip[] = { 0x67, 0x8B, 0x05, 0x10, 0x20, 0x30, 0x00, 0x90 };
    const FalschOverride eipPin[] = { { 0, FalschView(3, 0x8B, 0, 0x05, 0, 0) } };
    EXPECT("67-addressing measured short is refused", FalschCheck(eip, eipPin, 1).verdict == Verdict::Unsafe);

    // A call whose target hde64 computes differently from Zydis.
    const uint8_t call[] = { 0xE8, 0x20, 0x00, 0x00, 0x00, 0x90 };
    const FalschOverride callWrong[] = { { 0, FalschView(5, 0xE8, 0, 0, 4, 0x10) } };
    EXPECT("a call to the wrong target is refused", FalschCheck(call, callWrong, 1).verdict == Verdict::Unsafe);

    // RIP-relative with an imm32 after the displacement, measured as having none: MinHook would re-point the immediate.
    const uint8_t ripImm[] = { 0x48, 0x81, 0x3D, 0x10, 0x00, 0x00, 0x00, 0x44, 0x33, 0x22, 0x11, 0x90 };
    const FalschOverride ripNoImm[] = { { 0, FalschView(11, 0x81, 0, 0x3D, 0, 0x11223344, 0x10) } };
    EXPECT("a displacement re-pointed at the wrong bytes is refused",
           FalschCheck(ripImm, ripNoImm, 1).verdict == Verdict::Unsafe);

    // Bytes that are no instruction at all, which hde64 accepts: refuse rather than copy garbage.
    const uint8_t junk[] = { 0x06, 0x90, 0x90, 0x90, 0x90, 0x90 };
    const FalschOverride junkOk[] = { { 0, FalschView(1, 0x06, 0, 0, 0, 0) } };
    EXPECT("an undecodable copied byte is refused", FalschCheck(junk, junkOk, 1).verdict == Verdict::Unsafe);

    // A RIP-relative reference MinHook cannot re-point from a trampoline up to 1 GB away (it truncates the
    // displacement without checking it fits): 48 8B 05 with disp32 = 0x50000000. Same answer from every hde64.
    const uint8_t farRef[] = { 0x48, 0x8B, 0x05, 0x00, 0x00, 0x00, 0x50, 0xC3 };
    EXPECT("a RIP-relative reference beyond the trampoline's reach is refused",
           FalschCheck(farRef).verdict == Verdict::Unsafe);

    // The input stops inside the instruction MinHook would copy.
    const uint8_t cut[] = { 0x48, 0x89, 0x5C };
    EXPECT("an instruction cut off by the input is refused", FalschCheck(cut).verdict == Verdict::Unsafe);

    // hde64 flags an error: MinHook refuses by itself, which is safe -- the replay says so instead of "unsafe".
    const FalschOverride err[] = { { 0, [] { Falsch::HdeView v; v.error = true; v.len = 1; return v; }() } };
    r = FalschCheck(vex, err, 1);
    EXPECT("an hde64 error is MinHook's own refusal", r.verdict == Verdict::MinHookRefuses);
    // ... and so is one on the jump-back instruction, which MinHook decodes before deciding not to copy it.
    const uint8_t resume[] = { 0x48, 0x89, 0x5C, 0x24, 0x08, 0xC4, 0xE2, 0x79, 0x8C, 0x00 };
    const FalschOverride errAt5[] = { { 5, [] { Falsch::HdeView v; v.error = true; v.len = 1; return v; }() } };
    r = FalschCheck(resume, errAt5, 1);
    EXPECT("an hde64 error on the jump-back instruction is MinHook's own refusal", r.verdict == Verdict::MinHookRefuses);
    EXPECT_EQ_U64("an hde64 error on the jump-back instruction names offset 5", r.offset, 5);
}

static void Test_Falsch_ReadTarget() {
    using Falsch::Verdict;
    SYSTEM_INFO si{};
    GetSystemInfo(&si);
    const size_t page = si.dwPageSize;
    // Three pages: code ends near the end of the middle one, so MinHook's read span runs into the third.
    auto* base = static_cast<uint8_t*>(VirtualAlloc(nullptr, page * 3, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE));
    EXPECT("VirtualAlloc for the ReadTarget test", base != nullptr);
    if (!base) return;
    const uint8_t gfw[] = { 0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x20 };
    uint8_t* near_end = base + 2 * page - 16;
    std::memset(base, 0xCC, page * 3);
    std::memcpy(near_end, gfw, sizeof(gfw));
    std::memcpy(base + page, gfw, sizeof(gfw));
    DWORD old = 0;
    VirtualProtect(base, page * 3, PAGE_EXECUTE_READ, &old);

    uint8_t out[Falsch::kSpan];
    std::string why;
    EXPECT("readable code across two pages is read", Falsch::ReadTarget(reinterpret_cast<uintptr_t>(near_end), out, why));
    EXPECT("the bytes read are the target's", std::memcmp(out, gfw, sizeof(gfw)) == 0);
    EXPECT("VetHookTarget on readable code is safe",
           Falsch::VetHookTarget(reinterpret_cast<uintptr_t>(near_end)).verdict == Verdict::Safe);

    VirtualProtect(base + 2 * page, page, PAGE_NOACCESS, &old);
    why.clear();
    EXPECT("a span that runs into a no-access page is refused",
           !Falsch::ReadTarget(reinterpret_cast<uintptr_t>(near_end), out, why));
    EXPECT("a refusal says why", !why.empty());
    EXPECT("VetHookTarget on an unreadable span is unsafe",
           Falsch::VetHookTarget(reinterpret_cast<uintptr_t>(near_end)).verdict == Verdict::Unsafe);

    // Execute-only pages read fine on x86-64 (no user-mode execute-only), and the SEH copy proves it per target.
    VirtualProtect(base + page, page, PAGE_EXECUTE, &old);
    VirtualProtect(base + 2 * page, page, PAGE_EXECUTE_READ, &old);
    EXPECT("an execute-only target is read",
           Falsch::ReadTarget(reinterpret_cast<uintptr_t>(base + page), out, why));
    EXPECT("an execute-only target's bytes are its own", std::memcmp(out, gfw, sizeof(gfw)) == 0);

    // target - 5 sits in an executable page: MinHook's IsExecutableAddress says yes, then it reads it.
    VirtualProtect(base, page, PAGE_EXECUTE, &old);
    VirtualProtect(base + page, page * 2, PAGE_EXECUTE_READ, &old);
    EXPECT("a target after an execute-only page is read",
           Falsch::ReadTarget(reinterpret_cast<uintptr_t>(base + page), out, why));
    VirtualProtect(base, page, PAGE_EXECUTE_READ | PAGE_GUARD, &old);
    EXPECT("a target after a guarded executable page is refused",
           !Falsch::ReadTarget(reinterpret_cast<uintptr_t>(base + page), out, why));
    MEMORY_BASIC_INFORMATION mbi{};
    VirtualQuery(base, &mbi, sizeof(mbi));
    EXPECT("... without touching the guard page", (mbi.Protect & PAGE_GUARD) != 0);
    VirtualProtect(base, page, PAGE_READONLY, &old);
    EXPECT("a target after a read-only page is read (MinHook does not read it)",
           Falsch::ReadTarget(reinterpret_cast<uintptr_t>(base + page), out, why));

    // A guard page at the end of the span is refused before anything reads it.
    VirtualProtect(base + 2 * page, page, PAGE_EXECUTE_READ | PAGE_GUARD, &old);
    EXPECT("a span that ends in a guard page is refused",
           !Falsch::ReadTarget(reinterpret_cast<uintptr_t>(near_end), out, why));
    VirtualQuery(base + 2 * page, &mbi, sizeof(mbi));
    EXPECT("... and the guard is still armed", (mbi.Protect & PAGE_GUARD) != 0);

    // Above user space VirtualQuery fails, and MinHook's pinned IsExecutableAddress would then read a stale struct.
    EXPECT("an address above user space is unsafe",
           Falsch::VetHookTarget(0xFFFF800000001000ULL).verdict == Verdict::Unsafe);

    VirtualFree(base, 0, MEM_RELEASE);
}

// [MH-TRAMPOLINE-PREFLIGHT] Every vector here agrees with MinHook's real CreateTrampolineFunction
// (tools/verify/minhook_bump_diff runs it).
static void Test_Falsch_ReviewVectors() {
    using Falsch::Verdict;
    // A jump inside the patch is copied byte for byte. Back over a Jcc that MinHook rebuilt (2 bytes -> 16), it lands
    // inside the rebuilt jump's address in the trampoline.
    const uint8_t backOverJcc[] = { 0x74, 0x10, 0xEB, 0xFC, 0x90, 0x48, 0x89, 0x5C, 0x24, 0x08 };
    Falsch::Report r = FalschCheck(backOverJcc);
    EXPECT("a jump back over a rebuilt Jcc is refused", r.verdict == Verdict::Unsafe);
    EXPECT_EQ_U64("a jump back over a rebuilt Jcc: the verdict names the jump", r.offset, 2);
    const uint8_t spin[] = { 0x38, 0x01, 0x74, 0x10, 0xEB, 0xFA, 0x90, 0x90 };   // cmp [rcx],al / je out / jmp back
    EXPECT("a spin loop over a rebuilt Jcc is refused", FalschCheck(spin).verdict == Verdict::Unsafe);
    // ... and the same shape with nothing rebuilt in between is right, so it stays safe.
    const uint8_t pauseLoop[] = { 0xF3, 0x90, 0xEB, 0xFC, 0x90, 0x48, 0x89, 0x5C, 0x24, 0x08 };
    EXPECT("a jump back over nothing rebuilt is safe", FalschCheck(pauseLoop).verdict == Verdict::Safe);
    // A jump into the middle of a copied instruction lands on other bytes in the trampoline.
    const uint8_t midInsn[] = { 0xEB, 0x01, 0xB8, 0x48, 0x8B, 0x05, 0x00, 0x90, 0x90 };
    EXPECT("a jump into the middle of an instruction is refused", FalschCheck(midInsn).verdict == Verdict::Unsafe);
    const uint8_t midThunk[] = { 0xEB, 0x01, 0xFF, 0x25, 0x10, 0x00, 0x00, 0x00, 0xCC };
    EXPECT("a jump into the middle of jmp [rip+x] is refused", FalschCheck(midThunk).verdict == Verdict::Unsafe);

    // A RIP-relative read of the bytes the hook overwrites reads the hook's jump once it is enabled.
    const uint8_t readsSelf[] = { 0x48, 0x8B, 0x05, 0xF9, 0xFF, 0xFF, 0xFF, 0xC3 };
    EXPECT("a RIP-relative read of the patched bytes is refused", FalschCheck(readsSelf).verdict == Verdict::Unsafe);
    // LEA only computes the address, which stays right.
    const uint8_t leaSelf[] = { 0x48, 0x8D, 0x05, 0xF9, 0xFF, 0xFF, 0xFF, 0xC3 };
    EXPECT("an LEA of the patched bytes is safe", FalschCheck(leaSelf).verdict == Verdict::Safe);

    // Walk termination: jz +1 over a RET into the patch, then a RIP-relative load beyond MinHook's reach -- the walk
    // must go past the RET (it sits before the jump's target) and reach the load.
    const uint8_t pastRet[] = { 0x74, 0x01, 0xC3, 0x48, 0x8B, 0x05, 0x00, 0x00, 0x00, 0x50 };
    r = FalschCheck(pastRet);
    EXPECT("the walk continues past a RET that an internal jump skips", r.verdict == Verdict::Unsafe);
    EXPECT_EQ_U64("... and stops at the far load at +3", r.offset, 3);
    const uint8_t pastRetNear[] = { 0x74, 0x01, 0xC3, 0x48, 0x8B, 0x05, 0x10, 0x00, 0x00, 0x00, 0xC3 };
    r = FalschCheck(pastRetNear);
    EXPECT("the same walk with a near load is safe", r.verdict == Verdict::Safe);
    EXPECT_EQ_U64("the same walk copies 3 instructions", r.copied, 3);
    const uint8_t fourPushes[] = { 0x55, 0x56, 0x57, 0x53, 0x48, 0x8B, 0x05, 0x00, 0x00, 0x00, 0x50 };
    r = FalschCheck(fourPushes);
    EXPECT("a fifth copied instruction is checked too", r.verdict == Verdict::Unsafe);
    EXPECT_EQ_U64("... at +4", r.offset, 4);

    // Negative displacements: the Jcc target arithmetic and the reach check both take the sign.
    const uint8_t jccBack[] = { 0x48, 0x85, 0xC9, 0x74, 0xF0, 0x48, 0x8B, 0x01, 0xC3 };
    EXPECT("a short Jcc backward out of the patch is safe", FalschCheck(jccBack).verdict == Verdict::Safe);
    const uint8_t jccNear[] = { 0x0F, 0x84, 0x10, 0x01, 0x00, 0x00, 0xC3 };
    EXPECT("a near Jcc with a 0x110 displacement is safe", FalschCheck(jccNear).verdict == Verdict::Safe);
    const uint8_t farBack[] = { 0x48, 0x8B, 0x05, 0x00, 0x00, 0x00, 0xB0, 0xC3 };
    EXPECT("a RIP-relative reference far behind is refused", FalschCheck(farBack).verdict == Verdict::Unsafe);

    // A VEX / EVEX / XOP opcode 8x is not a Jcc: trampoline.c wants a 0F escape in front of it, and copies these. The
    // opcode bytes are hde64's own answer (1e2fe86), so the case means the same on any decoder.
    const uint8_t vex[] = { 0xC4, 0xE2, 0x79, 0x8C, 0x00, 0x90, 0x90, 0x90 };   // vpmaskmovd xmm0, xmm0, [rax]
    const FalschOverride vexRow[] = { { 0, FalschView(5, 0xC4, 0x8C, 0x00, 0, 0) } };
    r = FalschCheck(vex, vexRow, 1);
    EXPECT("VEX opcode 8C is copied", r.verdict == Verdict::Safe);
    EXPECT_EQ_U64("VEX opcode 8C: one instruction copied", r.copied, 1);
    const uint8_t xop[] = { 0x8F, 0xE8, 0x78, 0x85, 0xC1, 0x30, 0x90, 0x90 };   // vpmacssww
    const FalschOverride xopRow[] = { { 0, FalschView(6, 0x8F, 0x85, 0xC1, 1, 0x30) } };
    EXPECT("XOP opcode 85 is copied", FalschCheck(xop, xopRow, 1).verdict == Verdict::Safe);
    // ... and one whose bytes are not what hde64 measured is still refused by its length.
    const FalschOverride vexShort[] = { { 0, FalschView(4, 0xC4, 0x8C, 0x00, 0, 0) } };
    EXPECT("VEX opcode 8C measured short is refused", FalschCheck(vex, vexShort, 1).verdict == Verdict::Unsafe);

    // A relative instruction no case of trampoline.c handles: MinHook refuses it by itself.
    auto relativeView = [](uint8_t len, uint8_t opcode, uint8_t opcode2, uint8_t modrm) {
        Falsch::HdeView v = FalschView(len, opcode, opcode2, modrm, 4, 0x10);
        v.relative = true;
        return v;
    };
    const uint8_t xbegin[] = { 0xC7, 0xF8, 0x10, 0x00, 0x00, 0x00, 0x90, 0x90 };
    const FalschOverride xbeginRow[] = { { 0, relativeView(6, 0xC7, 0, 0xF8) } };
    r = FalschCheck(xbegin, xbeginRow, 1);
    EXPECT("xbegin is MinHook's own refusal", r.verdict == Verdict::MinHookRefuses);
    EXPECT_EQ_U64("xbegin: the verdict names offset 0", r.offset, 0);
    const uint8_t jkzd[] = { 0xC4, 0xE1, 0x78, 0x84, 0x10, 0x00, 0x00, 0x00, 0x90 };   // Knights Corner
    const FalschOverride jkzdRow[] = { { 0, relativeView(8, 0xC4, 0x84, 0x00) } };
    EXPECT("jkzd is MinHook's own refusal", FalschCheck(jkzd, jkzdRow, 1).verdict == Verdict::MinHookRefuses);
    // The branches trampoline.c does rebuild carry the flag too, and stay safe.
    const uint8_t callRel[] = { 0xE8, 0x20, 0x00, 0x00, 0x00, 0x90 };
    const FalschOverride callRow[] = { { 0, [&] { auto v = relativeView(5, 0xE8, 0, 0); v.imm = 0x20; return v; }() } };
    EXPECT("a call is rebuilt, not refused", FalschCheck(callRel, callRow, 1).verdict == Verdict::Safe);

    // The linked hde64 itself: it measures what d94c64d's misread or refused.
    EXPECT("linked hde64: vpmaskmovd is copied", FalschCheck(vex).verdict == Verdict::Safe);
    EXPECT("linked hde64: xbegin is MinHook's own refusal", FalschCheck(xbegin).verdict == Verdict::MinHookRefuses);
    EXPECT("linked hde64: jkzd is MinHook's own refusal", FalschCheck(jkzd).verdict == Verdict::MinHookRefuses);
    const uint8_t popcnt[] = { 0xF3, 0x0F, 0xB8, 0xC1, 0x48, 0x89, 0x5C, 0x24, 0x08 };
    EXPECT("linked hde64: popcnt is copied", FalschCheck(popcnt).verdict == Verdict::Safe);
    const uint8_t addr32[] = { 0x67, 0x8B, 0x86, 0x44, 0x33, 0x22, 0x11, 0x90 };
    EXPECT("linked hde64: 67-addressing is copied", FalschCheck(addr32).verdict == Verdict::Safe);
    const uint8_t movups[] = { 0xC5, 0xF8, 0x11, 0x74, 0x24, 0x20, 0x90, 0x90 };
    EXPECT("linked hde64: a VEX store is copied", FalschCheck(movups).verdict == Verdict::Safe);
    const uint8_t ripVex[] = { 0xC5, 0xFA, 0x6F, 0x05, 0x10, 0x20, 0x30, 0x00, 0x90 };
    EXPECT("linked hde64: a RIP-relative VEX load is re-pointed", FalschCheck(ripVex).verdict == Verdict::Safe);

    // MinHook's own refusals, from the linked decoder: a LOCK on a NOP, and a LOOP that leaves the patch.
    const uint8_t lockNop[] = { 0xF0, 0x90, 0x90, 0x90, 0x90, 0x90 };
    EXPECT("LOCK NOP is MinHook's own refusal", FalschCheck(lockNop).verdict == Verdict::MinHookRefuses);
    const uint8_t loopOut[] = { 0xE2, 0x10, 0x90, 0x90, 0x90, 0x90 };
    EXPECT("a LOOP out of the patch is MinHook's own refusal", FalschCheck(loopOut).verdict == Verdict::MinHookRefuses);

    // Two rebuilt Jcc and a 5-byte mov fill 37 bytes; the 14-byte jump back does not fit the slot's 50.
    const uint8_t noRoom[] = { 0x7D, 0x1F, 0x74, 0x1D, 0xBA, 0x08, 0x00, 0x00, 0x00, 0x89, 0x19, 0x90 };
    r = FalschCheck(noRoom);
    EXPECT("a jump back that does not fit is MinHook's own refusal", r.verdict == Verdict::MinHookRefuses);
    EXPECT_EQ_U64("... at the instruction it would jump back to", r.offset, 9);
    const uint8_t room[] = { 0x7D, 0x1F, 0x74, 0x1D, 0x33, 0xC0, 0x89, 0x19, 0x90, 0x90, 0x90, 0x90 };
    EXPECT("two rebuilt Jcc with room for the jump back are safe", FalschCheck(room).verdict == Verdict::Safe);

    // A later branch in the bytes read that lands inside the hook's jump: a strlen-shaped loop whose head is +2.
    const uint8_t loopIntoPatch[] = { 0x33, 0xC0, 0x80, 0x3C, 0x01, 0x00, 0x74, 0x05, 0x48, 0xFF, 0xC0, 0xEB, 0xF5,
                                      0xC3 };
    r = FalschCheck(loopIntoPatch);
    EXPECT("a later branch into +1..+4 is refused", r.verdict == Verdict::Unsafe);
    EXPECT_EQ_U64("... and the verdict names the branch at +11", r.offset, 11);
}

// The pre-flight beside the thing it predicts: MinHook's own builder, over functions put together from the instructions
// prologues are made of, jumps into and out of the patch included. "MinHook refuses" must be what MinHook then does, and
// "safe" must be a trampoline whose every instruction does what the original's did, at the address it now sits at.
static void Test_Falsch_AgainstMinHookItself() {
    using Falsch::Verdict;
    const auto page = static_cast<uint8_t*>(VirtualAlloc(nullptr, 0x3000, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE));
    EXPECT("a page for the functions", page != nullptr);
    if (!page) return;
    uint8_t* const fn = page + 0x1000;
    uint8_t* const tramp = page + 0x2000;
    struct Piece { uint8_t bytes[12]; uint8_t len; int8_t rel8; int8_t rel32; };   // rel8 / rel32: where a random displacement goes, -1 none
    static const Piece pieces[] = {
        { { 0x55 }, 1, -1, -1 }, { { 0x57 }, 1, -1, -1 }, { { 0x41, 0x56 }, 2, -1, -1 }, { { 0x33, 0xC0 }, 2, -1, -1 }, { { 0x48, 0x8B, 0xC4 }, 3, -1, -1 },
        { { 0x48, 0x83, 0xEC, 0x28 }, 4, -1, -1 }, { { 0x48, 0x89, 0x5C, 0x24, 0x08 }, 5, -1, -1 }, { { 0xB8, 1, 0, 0, 0 }, 5, -1, -1 },
        { { 0x74, 0 }, 2, 1, -1 }, { { 0x7F, 0 }, 2, 1, -1 }, { { 0xEB, 0 }, 2, 1, -1 }, { { 0xE2, 0 }, 2, 1, -1 }, { { 0xE3, 0 }, 2, 1, -1 },
        { { 0x0F, 0x85, 0, 0, 0, 0 }, 6, -1, 2 }, { { 0xE9, 0, 0, 0, 0 }, 5, -1, 1 }, { { 0xE8, 0, 0, 0, 0 }, 5, -1, 1 },
        { { 0x48, 0x8D, 0x05, 0, 0, 0, 0 }, 7, -1, 3 }, { { 0x48, 0x8B, 0x0D, 0, 0, 0, 0 }, 7, -1, 3 }, { { 0x80, 0x3D, 0, 0, 0, 0, 7 }, 7, -1, 2 },
        { { 0xFF, 0x25, 0, 0, 0, 0 }, 6, -1, 2 }, { { 0xFF, 0x15, 0, 0, 0, 0 }, 6, -1, 2 }, { { 0xC3 }, 1, -1, -1 }, { { 0xC2, 8, 0 }, 3, -1, -1 },
        { { 0x90 }, 1, -1, -1 }, { { 0xF3, 0x90 }, 2, -1, -1 }, { { 0xF0, 0x90 }, 2, -1, -1 },
    };
    constexpr int kPatch = 5;   // the jump MinHook writes over the start
    uint32_t seed = 20261223;
    auto next = [&](uint32_t n) { seed = seed * 1664525u + 1013904223u; return (seed >> 8) % n; };
    ZydisDecoder dec;
    ZydisDecoderInit(&dec, ZYDIS_MACHINE_MODE_LONG_64, ZYDIS_STACK_WIDTH_64);
    // Where an instruction's own-address-relative operand points; 0 when it has none.
    auto pointsAt = [&](const uint8_t* at, bool& branch) -> uint64_t {
        ZydisDecodedInstruction z;
        ZydisDecodedOperand ops[ZYDIS_MAX_OPERAND_COUNT];
        branch = false;
        if (!ZYAN_SUCCESS(ZydisDecoderDecodeFull(&dec, at, 16, &z, ops))) return 0;
        for (uint8_t i = 0; i < z.operand_count; ++i) {
            const bool rel = ops[i].type == ZYDIS_OPERAND_TYPE_IMMEDIATE && ops[i].imm.is_relative;
            const bool mem = ops[i].type == ZYDIS_OPERAND_TYPE_MEMORY && ops[i].mem.base == ZYDIS_REGISTER_RIP;
            uint64_t to = 0;
            if ((rel || mem) && ZYAN_SUCCESS(ZydisCalcAbsoluteAddress(&z, &ops[i], reinterpret_cast<uint64_t>(at), &to))) { branch = rel; return to; }
        }
        return 0;
    };
    auto qword = [](const uint8_t* p) { uint64_t v = 0; memcpy(&v, p, 8); return v; };
    int safe = 0, refuses = 0, unsafe = 0, wrong = 0;
    for (int n = 0; n < 60000; ++n) {
        memset(fn, 0xCC, 128);
        int len = 0, ends[40] = {}, count = 0;
        while (len < 40) {
            const Piece& p = pieces[next(static_cast<uint32_t>(std::size(pieces)))];
            memcpy(fn + len, p.bytes, p.len);
            if (p.rel8 >= 0) fn[len + p.rel8] = static_cast<uint8_t>(next(3) ? next(12) - 6 : next(256));
            if (p.rel32 >= 0) {
                const int32_t far_ = static_cast<int32_t>(next(3) ? next(0x2000) - 0x1000 : next(40) - 20);
                memcpy(fn + len + p.rel32, &far_, 4);
            }
            len += p.len;
            ends[count++] = len;
        }
        const Falsch::Report r = Falsch::CheckTrampoline(fn, Falsch::kSpan, reinterpret_cast<uint64_t>(fn));
        TRAMPOLINE ct{};
        ct.pTarget = fn;
        ct.pDetour = page;
        ct.pTrampoline = tramp;
        memset(tramp, 0, 128);
        const bool built = CreateTrampolineFunction(&ct) != FALSE;
        bool ok = true;
        if (r.verdict == Verdict::Unsafe) {
            ++unsafe;
        } else if (r.verdict == Verdict::MinHookRefuses) {
            ++refuses;
            ok = !built;
        } else {
            ++safe;
            // A function that ends inside the patch, with something other than padding after it, is MinHook's own refusal
            // too, and the pre-flight leaves that one to it.
            const bool shortFn = r.copied > 0 && ends[r.copied - 1] < kPatch;
            const int copied = static_cast<int>(ct.nIP) - (ct.nIP && ct.oldIPs[ct.nIP - 1] >= kPatch ? 1 : 0);
            ok = (built || shortFn) && copied == r.copied;
            for (int k = 0; ok && k < copied; ++k) {
                const uint8_t *was = fn + ct.oldIPs[k], *is = tramp + ct.newIPs[k];
                bool branch = false, moved = false;
                const uint64_t to = pointsAt(was, branch);
                const size_t size = static_cast<size_t>(ends[k] - ct.oldIPs[k]);
                const uint64_t base = reinterpret_cast<uint64_t>(fn);
                if (!to) { ok = memcmp(was, is, size) == 0; continue; }
                if (!branch) { ok = pointsAt(is, moved) == to; continue; }
                if (to >= base && to < base + kPatch && *was != 0xE8) {   // copied: it must land on the same instruction's copy
                    ok = false;
                    for (int j = 0; j < copied; ++j)
                        if (base + ct.oldIPs[j] == to) ok = pointsAt(is, moved) == reinterpret_cast<uint64_t>(tramp) + ct.newIPs[j];
                } else if (*was == 0xE8) {
                    ok = is[0] == 0xFF && is[1] == 0x15 && qword(is + 8) == to;
                } else if (*was == 0xEB || *was == 0xE9) {
                    ok = is[0] == 0xFF && is[1] == 0x25 && qword(is + 6) == to;
                } else {   // the condition turned round, over a jump to where it went
                    ok = is[0] == ((*was == 0x0F ? was[1] - 0x10 : *was) ^ 1) && is[1] == 0x0E && qword(is + 8) == to;
                }
            }
        }
        if (!ok && ++wrong <= 5) {
            std::printf("    function %d (%s, MinHook %s):", n, Falsch::VerdictName(r.verdict), built ? "builds it" : "refuses");
            for (int i = 0; i < 16; ++i) std::printf(" %02X", fn[i]);
            std::printf("  %s\n", r.why.c_str());
        }
    }
    EXPECT_EQ_U64("the pre-flight says what MinHook does, and calls nothing safe that is not", wrong, 0);
    // How many of each, for this seed: a pre-flight that started refusing what is fine would pass the check above.
    const std::string mix = std::to_string(safe) + " safe, " + std::to_string(refuses) + " refused by MinHook, " + std::to_string(unsafe) + " unsafe";
    EXPECT_EQ_STR("as many of each as before", mix, "43501 safe, 10296 refused by MinHook, 6203 unsafe");
    VirtualFree(page, 0, MEM_RELEASE);
}

// The live user32 exports Grausam hooks, on whatever Windows runs the test. A failure here means the foreground lock
// would refuse to hook on that Windows build: read the reason before changing anything.
static void Test_Falsch_GrausamTargetsOnThisWindows() {
    HMODULE user32 = LoadLibraryW(L"user32.dll");
    EXPECT("user32 loads", user32 != nullptr);
    if (!user32) return;
    for (const char* name : { "GetForegroundWindow", "ClipCursor", "SetCursorPos" }) {
        const auto p = reinterpret_cast<uintptr_t>(GetProcAddress(user32, name));
        const Falsch::Report r = Falsch::VetHookTarget(p);
        if (r.verdict != Falsch::Verdict::Safe)
            std::printf("    user32!%s: %s at +%d: %s\n", name, Falsch::VerdictName(r.verdict), r.offset, r.why.c_str());
        EXPECT("a user32 export Grausam hooks is safe", p != 0 && r.verdict == Falsch::Verdict::Safe);
    }
}

int main() {
    // UNBUFFERED, and this is not a style choice. stdout to a pipe is fully buffered
    // and the buffer dies with the process, so a crash on CI with 0xC0000409
    // (STATUS_STACK_BUFFER_OVERRUN) would leave NOT ONE LINE of this exe's output in
    // the log -- not even the banner below. A harness whose output vanishes exactly
    // when something goes wrong tells you nothing at the only moment it matters, and
    // a crash that does not reproduce locally leaves nothing else to go on.
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    // getenv_s, not std::getenv: the shipping DLL target defines _CRT_SECURE_NO_WARNINGS
    // (dll/CMakeLists.txt) but the test targets deliberately do not, so the deprecation is
    // live here. Fixed at the call rather than by widening the suppression to the whole
    // test target -- a real getenv misuse should still be able to warn.
    size_t traceLen = 0;
    g_trace = (getenv_s(&traceLen, nullptr, 0, "DLL_TEST_TRACE") == 0 && traceLen > 0);

    std::printf("dll_helpers_test (Renge + Scharf + Radar)\n");
    std::printf("------------------------------------------\n");
#ifdef __SANITIZE_ADDRESS__
    // [CPP-HARDENING-2026-11-14] Compiled into the AddressSanitizer build only. build_dll.py --asan --run reads the
    // banner, and first runs this exe with UE5_ASAN_NEGATIVE_CONTROL set: a deliberate one-past-the-end heap write
    // that ASan must report, or a clean run would prove nothing.
    std::printf("asan: on\n");
    {
        size_t negLen = 0;
        if (getenv_s(&negLen, nullptr, 0, "UE5_ASAN_NEGATIVE_CONTROL") == 0 && negLen > 0) {
            char* volatile p = new char[16];
            p[16] = 1;   // heap-buffer-overflow: ASan ends the process here
            delete[] p;
        }
    }
#endif

    RUN(Test_Renge_CeModuleRelative_NeverTruncates);
    RUN(Test_Aura_CeChunkedChain_ResolvesAsCheatEngineReadsIt);
    RUN(Test_Methode_NarrowForAnsiLoad);
    RUN(Test_Methode_FolderAliasOf);
    RUN(Test_Methode_MaintainersShapes);
    RUN(Test_Methode_CeModuleNameUtf8);
    RUN(Test_TryStrToAddr_AcceptsValidHex);
    RUN(Test_TryStrToAddr_RejectsCePlaceholder);
    RUN(Test_TryStrToAddr_RejectsTrailingGarbage);
    RUN(Test_TryStrToAddr_RejectsEmpty);
    RUN(Test_TryStrToAddr_RejectsNonHex);
    RUN(Test_StrToAddr_NoexceptZeroOnFailure);

    RUN(Test_Alignment_PointerProperties_Need8);
    RUN(Test_Alignment_EnumProperty_RespectsElemSize);
    RUN(Test_Alignment_NameProperty_RespectsCpnMode);
    RUN(Test_Alignment_ScalarPrimitives);
    RUN(Test_Alignment_OffsetZeroNeverSuspicious);
    RUN(Test_Alignment_UnknownTypesNotValidated);
    RUN(Test_Alignment_WeakAndSparseDelegate);

    RUN(Test_Aura_DeepLeafCoverage);
    RUN(Test_Ubel_ClassCacheBound);
    RUN(Test_Ubel_EstimateClassInfoBytes);
    RUN(Test_Stark_ShouldUseTrampoline);
    RUN(Test_Stark_ShouldDrainQueue);
    RUN(Test_Stark_DrainOnGameThreadOnly);
    RUN(Test_Stark_ClaimRequest);
    RUN(Test_Stark_CutInvokeWait);
    RUN(Test_Stark_WaitQueuedInvoke);
    RUN(Test_Stark_NarrowedFlagTests);
    RUN(Test_Stark_WideFlagTests);
    RUN(Test_Stark_PickProcessEventSlot);
    RUN(Test_Stark_IsStubFunctionBody);
    RUN(Test_Stark_CheckedVersionTableSlot);
    RUN(Test_Genau_PlanRescan);
    RUN(Test_Genau_PlanRescanApply);
    RUN(Test_Genau_NameSampleOrder);
    RUN(Test_Stark_PeOffsetSentinels);
    RUN(Test_Stark_ShouldRetryPeDetection);
    RUN(Test_Stark_PeValidationFailureVerdict);
    RUN(Test_Stark_StatefulToggleFailure);
    RUN(Test_Stark_QueuedInvoke);
    RUN(Test_Stark_QueuedToggleAnswer);
    RUN(Test_Lineal_StrideSweepRules);
    RUN(Test_Lineal_SerialOffsetForLayout);
    RUN(Test_Mimic_MailboxLayout);
    RUN(Test_Mimic_ListInstancesGeometry);
    RUN(Test_Mimic_CommandNumbering);
    RUN(Test_Wirbel_BugItGoRefusal);
    RUN(Test_Wirbel_RecallMarkerRefusal);
    RUN(Test_Wirbel_StoresUndoPoint);
    RUN(Test_UserPick_WireAndTexts);
    RUN(Test_Mimic_WarnNonStaticOnTemplate);
    RUN(Test_Mimic_DebugCameraForceStep);
    RUN(Test_Mimic_InvokeRouting);
    RUN(Test_Mimic_InvokeSlab);
    RUN(Test_Mimic_InitFastPath);
    RUN(Test_Mimic_CommandRequiresInit);
    RUN(Test_Flamme_AtomicPublishGate);

    RUN(Test_ValueScan_DataTypeSizes);
    RUN(Test_ValueScan_ParseDataTypeRoundTrip);
    RUN(Test_ValueScan_ScanTypePartitioning);
    RUN(Test_ValueScan_Predicate_Int32);
    RUN(Test_ValueScan_Predicate_Int8Negative);
    RUN(Test_ValueScan_Predicate_Float);
    RUN(Test_ValueScan_Predicate_Double);
    RUN(Test_ValueScan_Predicate_Bool);
    RUN(Test_ValueScan_Predicate_UInt64_RangeBoundary);
    RUN(Test_ValueScan_FloatRoundMode_Exact);
    RUN(Test_ValueScan_FloatRoundMode_Ordered);
    RUN(Test_ValueScan_FloatRoundMode_PrevValue);
    RUN(Test_ValueScan_FloatRoundMode_Between);
    RUN(Test_ValueScan_RoundMode_IntegerNoOp);

    // string predicates + family predicates
    RUN(Test_ValueScan_TypeFamilyPredicates);
    RUN(Test_ValueScan_IsScanTypeValidFor);
    RUN(Test_ValueScan_StringPredicate_Exact);
    RUN(Test_ValueScan_StringPredicate_Substring);
    RUN(Test_ValueScan_StringPredicate_PrevValue);
    RUN(Test_ValueScan_StringPredicate_RejectsNumericOrdering);
    // vector predicates
    RUN(Test_ValueScan_VectorPredicate_Exact);
    RUN(Test_ValueScan_VectorPredicate_Ordering);
    RUN(Test_ValueScan_VectorPredicate_Between);
    RUN(Test_ValueScan_VectorPredicate_PrevValue);
    RUN(Test_ValueScan_VectorPredicate_RejectsSubstring);
    RUN(Test_ValueScan_VectorWidth_Accepted);
    RUN(Test_ValueScan_DecodeVectorBytes);
    RUN(Test_ValueScan_StoreVectorCanonical);
    RUN(Test_ValueScan_LwcVectorIsNotReadAsFloats);
    RUN(Test_ValueScan_VectorStructNames);
    // multi-numeric (NumericNoByte) meta type
    RUN(Test_ValueScan_MultiNumericMembers);
    RUN(Test_ValueScan_DataTypeFromPropertyTypeName);
    RUN(Test_ValueScan_PropertyTypeNameOf_Inverse);
    RUN(Test_Macht_PatternScanRange);
    RUN(Test_ValueScan_BuildNumericTargets);
    // snapshot field selection
    RUN(Test_ValueScan_SelectSnapshotNumericFields);
    // struct-array inner-key selection
    RUN(Test_ValueScan_SelectArrayInnerKey);

    RUN(Test_ValueScan_SessionLifecycle);
    RUN(Test_ValueScan_FieldDisplayName);
    RUN(Test_ValueScan_V1cOptionalGate);
    RUN(Test_ValueScan_NarrowStrings);
    RUN(Test_ValueScan_OrderedView);
    RUN(Test_IsEnginePackage);
    RUN(Test_CanonicalizeObjectPath);
    RUN(Test_IsListedEnumObject);
    RUN(Test_IsListedClassObject);
    RUN(Test_SubsystemMapSlotsMatch);    // [LW-SUBSYSTEM-COLLECTION] the shape rule for an unreflected subsystem map
    RUN(Test_IsReflectionMetaClass);
    RUN(Test_KeywordMatch);
    RUN(Test_SnapshotNoise_GuardrailAndSets);
    RUN(Test_NumericFamily_Filter);
    RUN(Test_GroupScan_ExcludeAndHistogram);
    RUN(Test_Radar_PickGroupWitnessAssignment);
    RUN(Test_Radar_PickWitness_DeepDisplayedName);
    RUN(Test_Radar_FormatCandidateOrigin);
    RUN(Test_Radar_GroupLeafBudget);
    RUN(Test_Radar_GroupSessionCarriesPerSlotCap);
    RUN(Test_Radar_GroupSortUsesTheDisplayedLeaf);
    RUN(Test_ValueScan_OrderedViewScale);
    RUN(Test_Radar_TypedNumberAtEveryWidth);
    RUN(Test_Radar_NamesOnTheWire);
    RUN(Test_Radar_TextPredicates);
    RUN(Test_Radar_ValueText);
    RUN(Test_Radar_GridColumns);
    RUN(Test_Radar_GroupColumnsAndPicks);
    RUN(Test_Radar_SessionsLeftIdle);
    RUN(Test_Radar_ARefineHoldsOnlyItsOwnSession);
    RUN(Test_Macht_IsRipRelativeModRM);
    RUN(Test_ValueScan_SparseContainerGeometry);

    // Path 2 — native x64 disassembly (Denken decoder core)
    RUN(Test_Denken_BasicAccesses);
    RUN(Test_Denken_ExcludesStackAndZeroDisp);
    RUN(Test_Denken_FollowsCallHandoff);
    RUN(Test_Denken_FollowedImplOutlivesItsAlias);
    RUN(Test_Denken_DoesNotFollowNonThisCall);
    RUN(Test_Denken_TerminatesAndGuards);
    RUN(Test_Denken_WaysThroughAFunction);
    RUN(Test_Denken_WhatIsAField);
    RUN(Test_Denken_LongFunctions);
    RUN(Test_Denken_KeepsWriteSites);

    // UE5.7+ packed FUObjectItem reconstruction (math-only; no live game exists)
    RUN(Test_Packed_RoundTrip_Basic);
    RUN(Test_Packed_RoundTrip_HighBits);
    RUN(Test_Packed_ZeroAndNull);
    RUN(Test_Packed_FlagsDoNotLeak);
    RUN(Test_Packed_AlignBitsKnob);
    RUN(Test_Packed_PtrMaskKnob);

    // GraphPath BFS core — "Locate in GWorld" shortest-path search (mock graph)
    RUN(Test_GraphPath_DirectChild);
    RUN(Test_GraphPath_RootEqualsTarget);
    RUN(Test_GraphPath_ShortestAmongTwo);
    RUN(Test_GraphPath_Cycle);
    RUN(Test_GraphPath_DepthBound);
    RUN(Test_GraphPath_Unreachable);
    RUN(Test_GraphPath_Abort);
    RUN(Test_GraphPath_VisitedCap);
    RUN(Test_GraphPath_ContainerEdgePreserved);
    RUN(Test_GraphPath_MapSetElementGeometryRoundTrip);
    RUN(Test_GraphPath_Reconstruction);
    RUN(Test_GraphPath_HandleEdgeReachesTheStepAndThePipe);
    RUN(Test_GraphPath_PreferRaw_ReplacesAShorterHandlePath);
    RUN(Test_GraphPath_PreferRaw_KeepsTheHandlePathWhenNoRawOneExists);
    RUN(Test_GraphPath_PreferRaw_ARawShortestPathRunsOnePass);
    RUN(Test_GraphPath_PreferRaw_TheFilterActsBeforeTheVisitedCheck);
    RUN(Test_GraphPath_PreferRaw_AnAbortInTheRawPassKeepsTheHandlePath);
    RUN(Test_GraphPath_PreferRaw_ARawPathPastTheDepthKeepsTheHandlePath);
    RUN(Test_GraphPath_PreferRaw_AVisitedCapInTheRawPassKeepsTheHandlePath);
    RUN(Test_GraphPath_PreferRaw_PipeKeys);
    RUN(Test_ObjectsWithOuterJson);
    RUN(Test_ObjectsWithOuterRequest);

    // Solitar GodMode — FBoolProperty single-bit read-modify-write
    RUN(Test_Solitar_ApplyBoolBit);
    RUN(Test_Solitar_BoolBits);   // [SOLIDE-NATIVE-BOOL] God Mode / Force on a native bool
    RUN(Test_Solitar_TrainerMaskFor);   // ...and the mask the standalone trainer bakes for one
    RUN(Test_Solitar_MatchProtectionBool);
    RUN(Test_Solide_MatchStealthField);
    RUN(Test_Solide_IntWidthAndRange);

    // Neu — UEnum::Names layout: legacy TArray vs UE5.6+ FNameData (synthetic memory)
    RUN(Test_Neu_Legacy_Basic);
    RUN(Test_UeVersionCodeBounds);
    RUN(Test_EngineBuildStringCode);
    RUN(Test_SubFloorReadingCorroborated);
    RUN(Test_UeVersionOverrideAccepted);
    RUN(Test_CrashReportCandidates);
    RUN(Test_DynOff_FNameSlotVsSizeof);
    RUN(Test_Neu_Legacy_CasePreserving);
    RUN(Test_Neu_FNameData_Basic);
    RUN(Test_Neu_FNameData_CasePreserving);
    RUN(Test_Neu_FNameData_SparseValues);
    RUN(Test_Neu_EntryNumber);
    RUN(Test_Neu_TagBitMasked);
    RUN(Test_Neu_Disambiguation);
    RUN(Test_Neu_Edge);
    RUN(Test_Neu_Legacy_Uint8Values);

    // Orden — multi-value group scan SDR matcher (synthetic leaves, no game)
    RUN(Test_Orden_PerSlotCap);
    RUN(Test_Orden_DistinctValues);
    RUN(Test_Orden_MissingValueRejected);
    RUN(Test_Orden_DuplicateValuesSDR);
    RUN(Test_Orden_OneStorageIsOneValue);
    RUN(Test_Orden_MultiWidthMatch);
    RUN(Test_Orden_ConvergenceAndAssignment);
    RUN(Test_Orden_OrderedFirstScan);
    RUN(Test_Orden_BetweenFirstScan);
    RUN(Test_ValueScan_BetweenTargets_ClampPerWidth);
    RUN(Test_Orden_OrderedVerdictWidths);
    RUN(Test_Orden_RoundedFloatExact);
    RUN(Test_Orden_PrevValueRejectedOnFirstScan);

    // Ubel — Native-C scan: hole computation + Guess-type normalization (pure)
    RUN(Test_Holes_ComputeHoles_Basic);
    RUN(Test_Holes_LeadingGapSurvives);
    RUN(Test_Holes_FullyCovered);
    RUN(Test_Holes_ClampsOutOfWindow);
    RUN(Test_Holes_ComputeClassHoles_ArrayDim);
    RUN(Test_Holes_ComputeClassHoles_ExtraOccupied);   // [LW-SUBSYSTEM-COLLECTION] a known native member is no hole
    RUN(Test_CountContributingClasses);
    RUN(Test_IsPlausiblePropertiesSize);
    RUN(Test_GapFillWorkCapIsADifferentQuestion);
    RUN(Test_ShouldPublishClassWalk);
    RUN(Test_ShouldPublishEnumTable);
    RUN(Test_VersionNeedleScan_Equivalence);
    RUN(Test_VersionNeedleScan_GateStillGates);
    RUN(Test_VersionNeedle_UE59);
    RUN(Test_VersionTierRules_G8_G9);
    RUN(Test_VersionTier2_BareNeedle_G11);
    RUN(Test_VersionBranchName);
    RUN(Test_SoftObjectPathSize);
    RUN(Test_FunctionFlagsOffset);
    RUN(Test_ProcessEventBufferBytes);
    RUN(Test_CheckTailForVersion);
    RUN(Test_OverrideContradictsTail);   // [OVERRIDE-REVIEW2-LOWS] get_pointers' override_contradicted
    RUN(Test_FunctionTailReadBase);
    RUN(Test_PickMeasuredTailBase);
    RUN(Test_UFieldNextFProperty);
    RUN(Test_FNameAlign);
    RUN(Test_CmcMarkerVersion);
    RUN(Test_EnumPackageProbe);      // [VER-MARKERS-PAST-504] the 5.5 rung's evidence
    RUN(Test_StructStateProbe);      // [VER-MARKERS-PAST-504] the 5.6 rung's evidence
    RUN(Test_PropertiesSizeProbe);   // [VND10-A1] PropertiesSize past a licensee insert
    RUN(Test_VersionLadder);        // [UE-OVERRIDE-HINT-AUTO] the init ladder, as one function
    RUN(Test_CachedDetectionRules);  // [UE-OVERRIDE-HINT-AUTO] the cache-reuse rule and the too-old verdict
    RUN(Test_PlanAutoRestore);       // [UE-OVERRIDE-HINT-AUTO] what Auto hands back, or that it waits
    RUN(Test_WeakTargetGarbage);
    RUN(Test_UnresolvedWeakLabel);
    RUN(Test_FFieldVariantDefaults);
    RUN(Test_RefineVersionFromLazyMarkers);
    RUN(Test_CompactSetGuard);
    RUN(Test_SoftPathShape);
    RUN(Test_ObjectNullShape);
    RUN(Test_FNameNumberOffset);
    RUN(Test_FNameSizePick);
    RUN(Test_ProcessEventVTableSlot);
    RUN(Test_PersistentPtrEnvelope);
    RUN(Test_UBoolPropFieldSize);
    RUN(Test_UPropertyFamilyFor);
    RUN(Test_UPropertyUStructHeadFor);
    RUN(Test_PropertyFamilyForIsAligned);
    RUN(Test_PropertyFamilyIsCoherent);
    RUN(Test_NameWitness);
    RUN(Test_Holes_NormalizeGuessedType);

    // Macht — AOB pattern parser: nibble wildcards (4? / ?5) + anchor selection
    RUN(Test_Sig_IsCeReplayableAob);
    RUN(Test_Genau_AdmitMultiModuleCandidate);
    RUN(Test_Genau_ProbeNamesIgnoreCase);
    RUN(Test_Ubel_IsClassInChain);
    RUN(Test_Ubel_Interfaces);
    RUN(Test_Macht_ClassifyModuleForScan);       // [AOB-SKIP-OWN-DLL] the walk leaves the dumper's own images out
    RUN(Test_Radar_RefineContainerAnchor);
    RUN(Test_Radar_LeafAnchor);
    RUN(Test_Macht_ParsePattern_Nibble);
    RUN(Test_Himmel_GNames_NonShipping54);

    // Tot — per-command cancel immunity is independent of "is a background worker"
    RUN(Test_Tot_CancelImmunityVsBackgroundWorker);
    RUN(Test_Tot_PerConnectionCancelAndContextPropagation);

    // Routine — SafeThread: ~std::thread on a joinable thread terminates the process
    RUN(Test_Routine_SafeThread);

    // Grimoire — Cheat Engine host detection (prefix, not an exact-name list)
    RUN(Test_Grimoire_IsCheatEngineExeName);
    RUN(Test_Grimoire_HostAllowsBackgroundThreads);

    // Renge — hex parsing has a failure channel (write_mem can refuse a bad pattern)
    RUN(Test_Renge_TryHexToBytes);
    RUN(Test_Renge_InvokeTargetIsExpected);
    RUN(Test_Renge_ApplyPayloadKeepsEnvelope);   // envelope survives its payload
    RUN(Test_Renge_PutFieldOrigin);              // [LW-SUBSYSTEM-COLLECTION] guessed / synthetic, each only when true
    RUN(Test_Dunste_ShouldCommitCollision);
    RUN(Test_Aura_DescribeSparseDelegateState);
    RUN(Test_Ubel_DescribeUnreadableField);   // [UNREADVAL-2026-09-09] hex, not decimal
    RUN(Test_Ubel_DescribeScriptDelegate);
    RUN(Test_Delegate_AccessDetectorPad);
    RUN(Test_Delegate_Hex);   // [D4B-DELEGATEPAD-2026-09-09] element bytes
    RUN(Test_Aura_IsBoundInvocationListHeader);
    RUN(Test_Stark_ClassifyGameThreadLiveness);
    RUN(Test_Stark_LivenessPreservesTheGateContract);
    RUN(Test_Renge_EnvelopeBuilders);            // MakeResponse / MakeError / MakeEvent

    // DynOff — FFieldClass::Name probe (UE 5.8 virtual-dtor member shift)
    RUN(Test_VersionMarkers);
    RUN(Test_FFieldClassName_Probe);

    // Ubel — reflected struct preview: member width comes from the property
    RUN(Test_Ubel_PreviewScalarValue);
    RUN(Test_Ubel_ClassifyBoolLayout);
    RUN(Test_Ubel_ClassifyOptionalLayout);

    // Ubel — byte-blind struct preview: gate the vtable skip on evidence
    RUN(Test_Ubel_InterpretStructBytes);

    // Aura — the struct-walk cycle guard is scoped to the PATH, not the whole walk
    RUN(Test_Aura_StructPathGuard);

    // Voll — pipe-accept capacity logging: ERROR_PIPE_BUSY once, not 1/s ([PIPEBUSY])
    RUN(Test_Voll_CapacityLoggingPolicy);

    // DLL engine decode + safety
    RUN(Test_Ubel_ReadEnumRawValue);          // byte enums read unsigned
    RUN(Test_Ubel_IsPlausibleStringCount);    // FString cap bounds a garbage Count
    RUN(Test_Serie_BlockBitsProbe);           // idx-1 probe cannot distinguish 14 vs 16
    RUN(Test_Serie_FirstEntryAfterNone);      // idx 1 is INTERIOR to "None"; derive the boundary
    RUN(Test_Serie_UE4EntryIsWide);           // [UE4-WIDE-FNAME] the pre-4.23 entry's wide bit, beside its own slot
    RUN(Test_Aura_IsCleanFName);              // [UE4-WIDE-FNAME-CLEANCHECK] the backward scan's name gate keeps wide names
    RUN(Test_Serie_UE4NameIndexInBounds);     // reject negative UE4 name index
    RUN(Test_Serie_UE5ChunkInBounds);

    // [INVOKEINHERIT-2026-08-20] by-name resolution must climb SuperStruct
    RUN(Test_Ubel_ResolveFunctionInChain);
    RUN(Test_Ubel_ResolveFunctionInChain_Overrides);
    RUN(Test_Ubel_ResolveFunctionInChain_ExactBeatsCaseInsensitive);
    RUN(Test_Ubel_ResolveFunctionInChain_MalformedChainTerminates);
    RUN(Test_Ubel_ResolveFunctionInChain_RejectsBadInput);
    RUN(Test_Ubel_DecodedLengthMatchesFString);   // [TEXTEMPTY-2026-09-06] — a decode must
                                                  // account for its own header's claimed length

    // [CDOSCOPE-2026-08-20] preview scope must match what the row's actions do
    RUN(Test_Aura_ChoosePreviewSource);
    RUN(Test_Aura_PreviewSourceSuffix);

    // [RELAUNCHPIPE-2026-08-19] a held pipe must be watched, not surrendered
    RUN(Test_Voll_DecideStart);
    RUN(Test_Voll_DecideStart_SelfPidIsNotSpecialCasedAway);
    RUN(Test_Voll_PipeNameForPid);
    RUN(Test_Voll_ProbeFoundServer);
    RUN(Test_Voll_WaitSaysServed);
    RUN(Test_Voll_ExtractCmdName);
    RUN(Test_Voll_DuringInitNotes);
    RUN(Test_Land_SecondCopy);
    RUN(Test_Routine_OneStart);
    RUN(Test_Voll_Holders);
    RUN(Test_Voll_InvokeParamIndirection);
    RUN(Test_Voll_HoldLedger);
    RUN(Test_D23_InvokeOwnersAndDenyList);
    RUN(Test_Voll_OwedCameraRelease);
    RUN(Test_Voll_ClassifyFirstInstance);
    RUN(Test_Voll_ClientOwnerKey);
    RUN(Test_Schlacht_Owners);
    RUN(Test_Schlacht_FailedDispatchKeepsTheRecord);
    RUN(Test_Schlacht_HandOverRecord);           // [SEETHRU-HANDOFF-LEFTOVER] the record a later copy takes over
    RUN(Test_Schlacht_TickKeepsWhatWasAdded);    // [SEETHRU-HANDOFF-LEFTOVER] ...kept by a tick that ran meanwhile
    RUN(Test_Radar_SessionsAreTheirConnections);
    RUN(Test_Radar_IdleSweepIsPerOwner);
    RUN(Test_Kanne_WatchKeyAndSlot);

    // [MH-PRERESERVE-PROXY] MinHook's trampoline-block search, modelled for the MH_ERROR_MEMORY_ALLOC diagnostic
    RUN(Test_Lager_SearchWindowMirrorsGetMemoryBlock);
    RUN(Test_Lager_FindFreeRegionWalks);
    RUN(Test_Lager_SummarizeWindow);
    RUN(Test_Lager_ParseImageLayout);
    RUN(Test_Lager_FormatWindowSummary);
    RUN(Test_Stark_DescribeHookAttempt);       // the log line: a forced attempt says so
    // [MH-PRERESERVE-PROXY] the held block: where it lands, whom it serves, which target may hold it
    RUN(Test_Lager_OriginsServedBy);
    RUN(Test_Lager_HeldBlockReachesProcessEvent);
    RUN(Test_Lager_ChooseHolderTargets);
    RUN(Test_Lager_ClassifyWriteRegion);
    RUN(Test_Lager_HolderCandidateReadable);
    RUN(Test_Lager_BufferCBoundaryRules);      // buffer.c's >= / <= / clip boundaries, one map each
    RUN(Test_Falsch_SafeTargets);
    RUN(Test_Falsch_RefusesAWrongTrampoline);
    RUN(Test_Falsch_ReviewVectors);
    RUN(Test_Falsch_ReadTarget);
    RUN(Test_Falsch_AgainstMinHookItself);
    RUN(Test_Falsch_GrausamTargetsOnThisWindows);

    std::printf("------------------------------------------\n");
    std::printf("Pass: %d   Fail: %d\n", g_pass, g_fail);
    return g_fail;
}
