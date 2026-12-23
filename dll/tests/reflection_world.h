// reflection_world.h
// A small Unreal world for the core tests: names, classes, properties, objects and the object array, laid out in memory
// the test owns, with FProperty (4.25 and later) or UProperty; and the texts a test compares its results with.
//
// A program that includes it says first where its texts are and who writes them:
//   kRows          label and text, from its own rows file
//   kRowsVariable  the environment variable that names the file to write them to
//   kRowsWriter    the test's file name, for the head of that file
// It is one translation unit with the test: the externals the core files leave open are defined here.
#pragma once

#include <windows.h>
#include <algorithm>
#include <atomic>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <functional>
#include <map>
#include <string>
#include <vector>

#include "../src/Aura.h"
#include "../src/Grimoire.h"
#include "../src/Serie.h"
#include "../src/Ubel.h"

// ── the externals the core files leave to the test ────────────────────────────────────────────────────────────

static std::vector<std::string> g_warns;
namespace Sein {
void Info(const char*, const char*, ...) {}
void Error(const char*, const char*, ...) {}
void Warn(const char*, const char* fmt, ...) {
    char buf[1024];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    g_warns.emplace_back(buf);
}
void Debug(const char*, const char*, ...) {}
void Summary(const char*, ...) {}
}  // namespace Sein

namespace Stark {
void SetInvokeTimeoutMs(int32_t) {}
bool IsGameThreadResponsive(int32_t) { return true; }
}  // namespace Stark

uint32_t g_cachedUEVersion = 0;
uintptr_t g_cachedGWorld = 0;
std::atomic<bool> g_initInProgress{false};

// ── harness ───────────────────────────────────────────────────────────────────────────────────────────────────

static int g_pass = 0, g_fail = 0;
static void check(const std::string& label, bool cond, const std::string& got = {}) {
    if (cond) { ++g_pass; return; }
    ++g_fail;
    printf("  FAIL  %s%s%s\n", label.c_str(), got.empty() ? "" : "   got: ", got.c_str());
}
static void blk(const char* name) { printf("- %s\n", name); }
static size_t Said(const char* needle) {
    size_t n = 0;
    for (const std::string& w : g_warns) if (w.find(needle) != std::string::npos) ++n;
    return n;
}

// ── memory ────────────────────────────────────────────────────────────────────────────────────────────────────

constexpr size_t kArena = size_t(256) << 20, kPage = 0x1000;
static uint8_t* g_arena = nullptr;
static size_t g_used = 0;
struct Named { size_t size; std::string name; };
static std::map<uintptr_t, Named> g_named;   // what the current case allocated
static int g_dataCount = 0;
static uint8_t* g_caseMark = nullptr;        // where in the arena it began

static uint8_t* B(uintptr_t a) { return reinterpret_cast<uint8_t*>(a); }
static uintptr_t Mem(size_t n, const std::string& name) {
    g_used = (g_used + 63) & ~size_t(63);
    if (g_used + n > kArena) { printf("fixture: out of memory\n"); exit(2); }
    const uintptr_t a = reinterpret_cast<uintptr_t>(g_arena) + g_used;
    g_used += n;
    g_named[a] = { n, name };
    return a;
}
static uintptr_t Data(size_t n) { return Mem(n ? n : 1, "#" + std::to_string(++g_dataCount)); }
// An address with exactly `readable` bytes behind it, `before` bytes ahead of it, and then a page nobody can read.
static uintptr_t Edge(size_t before, size_t readable, const std::string& name) {
    const size_t span = (before + readable + kPage - 1) & ~(kPage - 1);
    g_used = (g_used + kPage - 1) & ~(kPage - 1);
    uint8_t* const p = g_arena + g_used;
    g_used += span + kPage;
    DWORD was = 0;
    if (g_used > kArena || !VirtualProtect(p + span, kPage, PAGE_NOACCESS, &was)) { printf("fixture: no dead page\n"); exit(2); }
    const uintptr_t at = reinterpret_cast<uintptr_t>(p) + span - readable;
    g_named[at - before] = { before + readable + kPage, name };
    return at;
}
static uintptr_t Get(uintptr_t at) { uintptr_t v = 0; memcpy(&v, B(at), sizeof v); return v; }
template <typename T> static void Put(uintptr_t at, T v) { memcpy(B(at), &v, sizeof v); }

// The name of an address: its allocation, and the distance into it.
static bool NameOf(uintptr_t a, std::string& out) {
    auto it = g_named.upper_bound(a);
    if (it == g_named.begin()) return false;
    --it;
    if (a - it->first >= it->second.size) return false;
    char off[24] = "";
    if (a != it->first) snprintf(off, sizeof off, "+%llX", static_cast<unsigned long long>(a - it->first));
    out = "<" + it->second.name + off + ">";
    return true;
}
static std::string At(uintptr_t a) {
    std::string s;
    if (NameOf(a, s)) return s;
    char b[32];
    snprintf(b, sizeof b, "0x%llX", static_cast<unsigned long long>(a));
    return b;
}
// Text with every address written in hex, as a number or as the bytes in memory, replaced by its name.
static std::string Tidy(const std::string& s) {
    std::string out;
    for (size_t i = 0; i < s.size();) {
        if (s.compare(i, 2, "0x") == 0) {
            size_t end = i + 2;
            while (end < s.size() && isxdigit(static_cast<unsigned char>(s[end]))) ++end;
            std::string name;
            if (end > i + 2 && NameOf(strtoull(s.substr(i + 2, end - i - 2).c_str(), nullptr, 16), name)) { out += name; i = end; continue; }
        }
        if (i + 16 <= s.size() && std::all_of(s.begin() + i, s.begin() + i + 16, [](char c) { return isxdigit(static_cast<unsigned char>(c)) != 0; })) {
            const uint64_t v = strtoull(s.substr(i, 16).c_str(), nullptr, 16);
            std::string name;
            if (NameOf(v, name) || NameOf(_byteswap_uint64(v), name)) { out += name; i += 16; continue; }
        }
        out += s[i++];
    }
    return out;
}

// ── names ─────────────────────────────────────────────────────────────────────────────────────────────────────

constexpr int kNoText = 1023;   // a name nobody is given: it reads as no text at all
constexpr int kNames = 2048, kTypeNames = 1024;   // a type's name sits apart, so the order types are met in moves nobody
static uint8_t g_nameText[kNames][0x80];
static uintptr_t g_nameChunk[kNames], g_nameChunks[2];
static std::map<std::string, int32_t> g_nameAt;
static int g_nextName = 1, g_nextType = kTypeNames;
static int32_t FName(const std::string& s) {
    if (s == "None") return 0;
    auto it = g_nameAt.find(s);
    if (it != g_nameAt.end()) return it->second;
    const bool type = s.size() > 8 && s.compare(s.size() - 8, 8, "Property") == 0;
    const int i = type ? g_nextType++ : g_nextName++;
    if (i >= (type ? kNames : kNoText) || s.size() + 0x11 > sizeof g_nameText[0]) { printf("fixture: name table full\n"); exit(2); }
    memcpy(g_nameText[i] + 0x10, s.c_str(), s.size() + 1);
    g_nameAt[s] = i;
    return i;
}

// ── reflection ────────────────────────────────────────────────────────────────────────────────────────────────

static uintptr_t Meta(const std::string& name) {   // the class of classes, structs, enums and (UProperty) properties
    static std::map<std::string, uintptr_t>* s = nullptr;
    static uint8_t* tag = nullptr;   // every case has its own
    if (!s || tag != g_caseMark) { delete s; s = new std::map<std::string, uintptr_t>; tag = g_caseMark; }
    auto it = s->find(name);
    if (it != s->end()) return it->second;
    const uintptr_t c = Mem(0x100, name);
    (*s)[name] = c;
    Put<int32_t>(c + Grimoire::OFF_UOBJECT_NAME, FName(name));
    Put<uintptr_t>(c + Grimoire::OFF_UOBJECT_CLASS, Meta("Class"));
    return c;
}

static uintptr_t Obj(uintptr_t cls, const std::string& name, uintptr_t outer = 0, size_t size = 0x100) {
    const uintptr_t o = Mem(size, name);
    Put<uintptr_t>(o + Grimoire::OFF_UOBJECT_CLASS, cls);
    Put<int32_t>(o + Grimoire::OFF_UOBJECT_NAME, FName(name));
    Put<uintptr_t>(o + DynOff::UOBJECT_OUTER, outer);
    return o;
}

static uint8_t g_items[Grimoire::OBJECTS_PER_CHUNK * 24], g_header[0x40];
static uintptr_t g_chunkTable[1];
static int g_objects = 0;
static void Slot(int i, uintptr_t obj, int32_t serial, uint32_t flags = 0) {
    uint8_t* const item = g_items + static_cast<size_t>(i) * 24;
    memcpy(item, &obj, 8);
    memcpy(item + 8, &flags, 4);
    memcpy(item + 12, &i, 4);
    memcpy(item + 16, &serial, 4);
    if (obj) Put<int32_t>(obj + Grimoire::OFF_UOBJECT_INDEX, i);
    if (i >= g_objects) g_objects = i + 1;
    memcpy(g_header + 0x24, &g_objects, 4);
}

static int Base() { return DynOff::FSTRUCTPROP_STRUCT; }   // what a property type adds starts here
// A property. `a` and `b` are the two pointers its type adds: the struct, the inner, the key and the value, the
// underlying property and the enum.
static uintptr_t Prop(const char* type, const char* name, int32_t off, int32_t size, uintptr_t a = 0, uintptr_t b = 0) {
    const uintptr_t f = Mem(0xC0, std::string("prop ") + name);
    if (DynOff::bUseFProperty) {
        const uintptr_t fc = Mem(0x40, type);
        Put<int32_t>(fc + DynOff::FFIELDCLASS_NAME, FName(type));
        Put<uintptr_t>(f + DynOff::FFIELD_CLASS, fc);
        Put<int32_t>(f + DynOff::FFIELD_NAME, FName(name));
        Put<int32_t>(f + DynOff::FPROPERTY_OFFSET, off);
        Put<int32_t>(f + DynOff::FPROPERTY_ELEMSIZE, size);
        Put<int32_t>(f + DynOff::FPROPERTY_ELEMSIZE - 4, 1);
    } else {
        Put<uintptr_t>(f + Grimoire::OFF_UOBJECT_CLASS, Meta(type));
        Put<int32_t>(f + Grimoire::OFF_UOBJECT_NAME, FName(name));
        Put<int32_t>(f + DynOff::UPROPERTY_OFFSET, off);
        Put<int32_t>(f + DynOff::UPROPERTY_ELEMSIZE, size);
        Put<int32_t>(f + DynOff::UPROPERTY_ELEMSIZE - 4, 1);
    }
    Put<uintptr_t>(f + Base(), a);
    Put<uintptr_t>(f + Base() + 8, b);
    return f;
}
static uintptr_t Bits(uintptr_t prop, uint8_t fieldSize, uint8_t byteOffset, uint8_t byteMask, uint8_t fieldMask) {
    const uint8_t b[4] = { fieldSize, byteOffset, byteMask, fieldMask };
    memcpy(B(prop) + Base(), b, 4);
    return prop;
}
static void Members(uintptr_t owner, const std::vector<uintptr_t>& props) {
    const bool f = DynOff::bUseFProperty;
    uintptr_t at = owner + (f ? DynOff::USTRUCT_CHILDPROPS : DynOff::USTRUCT_CHILDREN);
    for (uintptr_t p : props) {
        Put<uintptr_t>(at, p);
        at = p + (f ? DynOff::FFIELD_NEXT : DynOff::UFIELD_NEXT);
    }
}
static uintptr_t Record(const char* meta, const std::string& name, int32_t size, const std::vector<uintptr_t>& props, uintptr_t super, int32_t align) {
    const uintptr_t s = Obj(Meta(meta), name);
    Put<uintptr_t>(s + DynOff::USTRUCT_SUPER, super);
    Put<int32_t>(s + DynOff::USTRUCT_PROPSSIZE, size);
    Put<int32_t>(s + DynOff::USTRUCT_PROPSSIZE + 4, align);
    Members(s, props);
    return s;
}
static uintptr_t Struct(const std::string& name, int32_t size, int32_t align, const std::vector<uintptr_t>& props) {
    return Record("ScriptStruct", name, size, props, 0, align);
}
static uintptr_t Class(const std::string& name, int32_t size, const std::vector<uintptr_t>& props = {}, uintptr_t super = 0) {
    return Record("Class", name, size, props, super, 8);
}
static uintptr_t Enum(const char* name, const std::vector<std::pair<const char*, int64_t>>& values) {
    const uintptr_t e = Obj(Meta("Enum"), name), t = Mem(values.size() * 24 + 24, std::string(name) + " table");
    const size_t slot = static_cast<size_t>(DynOff::FNameSlotIn8Aligned()), stride = slot + 8;
    for (size_t i = 0; i < values.size(); ++i) {
        // The engine makes an FName of it, which keeps a trailing "_7" as a number (8), apart from the text.
        std::string text = values[i].first;
        const size_t cut = text.find_last_not_of("0123456789");
        if (cut != std::string::npos && cut + 1 < text.size() && text[cut] == '_') {
            Put<int32_t>(t + i * stride + DynOff::FNAME_NUMBER, atoi(text.c_str() + cut + 1) + 1);
            text.resize(cut);
        }
        Put<int32_t>(t + i * stride, FName(text));
        Put<int64_t>(t + i * stride + slot, values[i].second);
    }
    Put<uintptr_t>(e + DynOff::UENUM_NAMES, t);
    Put<int32_t>(e + DynOff::UENUM_NAMES + 8, static_cast<int32_t>(values.size()));
    Put<int32_t>(e + DynOff::UENUM_NAMES + 12, static_cast<int32_t>(values.size()));
    return e;
}

// ── values ────────────────────────────────────────────────────────────────────────────────────────────────────

static void Head(uintptr_t at, uintptr_t data, int32_t num, int32_t max) { Put(at, data); Put(at + 8, num); Put(at + 12, max); }
static void Weak(uintptr_t at, int32_t index, int32_t serial) { Put(at, index); Put(at + 4, serial); }
static void Name(uintptr_t at, const char* s, int32_t number = 0) { Put(at, FName(s)); Put(at + 4, number); }
static void Wide(uintptr_t at, const wchar_t* s) {
    const int32_t n = static_cast<int32_t>(wcslen(s)) + 1;
    const uintptr_t d = Data(static_cast<size_t>(n) * 2);
    memcpy(B(d), s, static_cast<size_t>(n) * 2);
    Head(at, d, n, n);
}
static void Narrow(uintptr_t at, const char* s) {
    const int32_t n = static_cast<int32_t>(strlen(s)) + 1;
    const uintptr_t d = Data(static_cast<size_t>(n));
    memcpy(B(d), s, static_cast<size_t>(n));
    Head(at, d, n, n);
}
static void Text(uintptr_t at, const wchar_t* s) {
    const uintptr_t t = Data(0x100);
    Wide(t + 0x28, s);
    Put(at, t);
}
static void Bound(uintptr_t at, int32_t index, int32_t serial, const char* function) { Weak(at, index, serial); Name(at + 8, function); }
static void Guid(uintptr_t at, uint32_t a, uint32_t b, uint32_t c, uint32_t d) { Put(at, a); Put(at + 4, b); Put(at + 8, c); Put(at + 12, d); }
// A sparse array's header: `slots` entries, those in `free` not in use.
static void Sparse(uintptr_t at, uintptr_t data, int32_t slots, const std::vector<int>& free = {}) {
    Head(at, data, slots, slots);
    uintptr_t words = at + 0x10;
    if (slots > 128) { words = Data(static_cast<size_t>(slots) / 8 + 8); Put(at + 0x20, words); }
    for (int i = 0; i < slots; ++i)
        if (std::find(free.begin(), free.end(), i) == free.end()) B(words)[i / 8] |= static_cast<uint8_t>(1u << (i % 8));
    Put(at + 0x28, slots);
    Put(at + 0x2C, slots);
    Put(at + 0x34, static_cast<int32_t>(free.size()));
}

// ── results as text ───────────────────────────────────────────────────────────────────────────────────────────

struct Line {
    std::string s;
    void Str(const char* k, const std::string& v) { if (!v.empty()) s += std::string(" ") + k + "='" + v + "'"; }
    void Int(const char* k, int64_t v, int64_t unset = 0) { if (v != unset) s += std::string(" ") + k + "=" + std::to_string(v); }
    void Ptr(const char* k, uintptr_t v) { if (v) s += std::string(" ") + k + "=" + At(v); }
    void Yes(const char* k, bool v) { if (v) s += std::string(" ") + k; }
};
constexpr size_t kListed = 9;   // of a longer list: these, and the last
template <typename List, typename Fn> static void Each(std::string& out, const char* what, const List& list, Fn one) {
    for (size_t i = 0; i < list.size(); ++i) {
        if (i == kListed && list.size() > kListed + 1) { out += std::string("\n    ... ") + what + " x" + std::to_string(list.size()); i = list.size() - 1; }
        Line l;
        one(l, list[i]);
        out += std::string("\n    ") + what + l.s;
    }
}

// ── a case ────────────────────────────────────────────────────────────────────────────────────────────────────

// The people every case may point at, by their place in the object array and their serial number.
constexpr int kHero = 7, kHeroSerial = 70, kDying = 8, kDyingSerial = 80, kNoName = 9, kNoNameSerial = 90;
static uintptr_t g_hero = 0, g_dying = 0, g_noName = 0, g_heroClass = 0;
static int32_t g_limit = 64, g_preview = 2;
static bool g_gaps = false;

static void Reset(bool fprop) {
    g_caseMark = g_arena + g_used;
    g_named.clear();
    g_dataCount = 0;
    g_nameAt.clear();
    g_nextName = 1;
    g_nextType = kTypeNames;
    g_warns.clear();
    g_limit = 64;
    g_preview = 2;
    g_gaps = false;
    DynOff::bUseFProperty = fprop;
    {
        const DynOff::FamilyWriteLock lk;
        DynOff::ApplyPropertyFamily(DynOff::PropertyFamilyAtBase(fprop ? 0x78 : 0x70), lk);
    }
    DynOff::bCompactSets = false;
    DynOff::bCasePreservingName = false;
    DynOff::bOffsetsValidated = false;
    DynOff::bOffsetsProbeRan = false;
    DynOff::FNAME_NUMBER = 4;
    DynOff::USTRUCT_PROPSSIZE = fprop ? 0x58 : 0x50;   // before 4.25 there is no ChildProperties ahead of it
    DynOff::UCLASS_INTERFACES = 0;
    Ubel::ResetFunctionFlagsVote();
    Ubel::ResetValidatedLayoutProbes();
    DynOff::bUEnumNamesDetected = true;
    DynOff::SOFTPTR_PATH = -1;
    DynOff::LAZYPTR_GUID = -1;
    g_cachedUEVersion = fprop ? 504 : 422;
    memset(g_items, 0, 24 * 256);
    g_objects = 0;
    Put<int32_t>(Meta("Package") + DynOff::USTRUCT_PROPSSIZE, 0x100);
    g_heroClass = Class("BP_Hero_C", 0x100);
    g_hero = Obj(g_heroClass, "Hero", Obj(Meta("Package"), "/Game/Map"));
    g_dying = Obj(g_heroClass, "Dying");
    g_noName = Obj(g_heroClass, "None");
    Slot(0, Obj(Meta("Package"), "/Script/CoreUObject"), 0);
    Slot(kHero, g_hero, kHeroSerial);
    Slot(kDying, g_dying, kDyingSerial, 1u << 28);   // unreachable: on its way to being deleted
    Slot(kNoName, g_noName, kNoNameSerial);
}

static std::map<std::string, std::string> g_seen;
static void Is(const std::string& label, const std::string& got) {
    g_seen[label] = got;
    const char* want = nullptr;
    for (const auto& [name, text] : kRows) if (label == name) want = text;
    check(label, want && got == want, "\n" + got + (want ? "\n   want:\n" + std::string(want) : "\n   (not on file)"));
}
enum Engine { F = 1, U = 2, FU = 3 };
static void Row(const std::string& label, int engines, const std::function<std::string()>& body) {
    std::string f;
    const auto run = [&](bool fprop) {
        Reset(fprop);
        try { return Tidy(body()); } catch (const std::exception& e) { return std::string("threw: ") + e.what(); }
    };
    if (engines & F) { f = run(true); Is(label, f); }
    if (engines & U) {
        const std::string u = run(false);
        if (!(engines & F) || u != f) Is(label + " [U]", u);
        else check(label + " on UProperty", true);
    }
}
static void WriteRows() {
    char path[MAX_PATH] = {};
    size_t n = 0;
    if (getenv_s(&n, path, sizeof path, kRowsVariable) != 0 || !n) return;
    for (const auto& [name, text] : kRows) g_seen.emplace(name, text);   // a block that did not run keeps its own
    std::ofstream f(path, std::ios::binary);
    f << "#pragma once\n// Written by " << kRowsWriter << " (see `Is` in reflection_world.h), read by eye. Not by hand.\n"
         "static constexpr std::pair<const char*, const char*> kRows[] = {\n";
    for (const auto& [name, text] : g_seen) {
        if (name == "-") continue;
        f << "    { \"" << name << "\",";
        for (size_t i = 0; i == 0 || i < text.size(); i += 8000) f << "\n      R\"~~(" << text.substr(i, 8000) << ")~~\"";
        f << " },\n";
    }
    f << "    { \"-\", \"\" },\n};\n";
}

// ── the start of a program ────────────────────────────────────────────────────────────────────────────────────

static void AsanControl() {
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
}

// The memory, the name table and the object array every case uses.
static void BuildWorld() {
    g_arena = static_cast<uint8_t*>(VirtualAlloc(nullptr, kArena, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
    if (!g_arena) { printf("fixture: no memory\n"); exit(2); }
    memcpy(g_nameText[0] + 0x10, "None", 5);
    for (int i = 0; i < kNames; ++i) g_nameChunk[i] = reinterpret_cast<uintptr_t>(g_nameText[i]);
    g_nameChunks[0] = reinterpret_cast<uintptr_t>(g_nameChunk);
    Serie::InitUE4(reinterpret_cast<uintptr_t>(g_nameChunks), 0x10);
    g_chunkTable[0] = reinterpret_cast<uintptr_t>(g_items);
    const uintptr_t table = reinterpret_cast<uintptr_t>(g_chunkTable);
    const int32_t maxElements = Grimoire::OBJECTS_PER_CHUNK, chunks = 1;
    memcpy(g_header + 0x10, &table, 8);
    memcpy(g_header + 0x20, &maxElements, 4);
    memcpy(g_header + 0x28, &chunks, 4);
    memcpy(g_header + 0x2C, &chunks, 4);
    Aura::InitWithExtendedLayout(reinterpret_cast<uintptr_t>(g_header), 24);
}
