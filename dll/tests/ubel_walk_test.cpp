// ubel_walk_test.cpp
// UE5CEDumper — what one object's fields are shown as (Ubel.cpp), over reflection data and memory laid out here.
//
// HOW A CASE WORKS
//   A case builds a class with the property it is about, an object that holds a value of it, walks the object, and
//   writes out EVERYTHING the walk published: each member that is not at its default, each element, each sub-field.
//   That text is compared with the one in ubel_walk_rows.h, which this program writes (UBEL_WALK_ROWS names the file)
//   and a person reads before it is committed. A member nobody thought of asserting is in the text all the same.
//   The same case runs on an engine with FProperty (4.25 and later) and on one with UProperty: one text when the two
//   agree, a second one marked [U] when they do not.
//
// WHAT IS FAKED
//   * The reflection data, the objects and the object array. Addresses are written as names, so a text does not change
//     with where memory was given out.
//   * Memory that cannot be read: a value placed across the end of the readable page.
//
// Ubel.cpp is #included, for its file-local readers; the other core files come from ue5_testcore.

#include <windows.h>
#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <functional>
#include <map>
#include <string>
#include <vector>

#include "../src/Ubel.cpp"
#include "ubel_walk_rows.h"

using namespace Ubel;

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
    if (i >= (type ? kNames : kTypeNames) || s.size() + 0x11 > sizeof g_nameText[0]) { printf("fixture: name table full\n"); exit(2); }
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
    const uintptr_t e = Obj(Meta("Enum"), name), t = Mem(values.size() * 16 + 16, std::string(name) + " table");
    for (size_t i = 0; i < values.size(); ++i) {
        Put<int32_t>(t + i * 16, FName(values[i].first));
        Put<int64_t>(t + i * 16 + 8, values[i].second);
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

// ── what a walk published, as text ────────────────────────────────────────────────────────────────────────────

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
static std::string Elements(const std::vector<LiveFieldValue::ArrayElement>& list) {
    std::string out;
    Each(out, "el", list, [](Line& l, const LiveFieldValue::ArrayElement& e) {
        l.s += "[" + std::to_string(e.index) + "]";
        l.Str("value", e.value); l.Str("hex", e.hex); l.Str("enum", e.enumName); l.Int("raw", e.rawIntValue);
        l.Ptr("ptr", e.ptrAddr); l.Str("ptrName", e.ptrName); l.Str("ptrClass", e.ptrClassName);
        for (const auto& f : e.structFields) {
            l.s += "\n      ." + f.name + ":" + f.typeName + "@" + std::to_string(f.offset) + "/" + std::to_string(f.size);
            l.Str("value", f.value); l.Ptr("ptr", f.ptrAddr); l.Str("ptrName", f.ptrName); l.Str("ptrClass", f.ptrClassName); l.Ptr("ptrClassAt", f.ptrClassAddr);
        }
    });
    return out;
}
static std::string Field(const LiveFieldValue& f) {
    Line l;
    char off[32];
    snprintf(off, sizeof off, "@%X/%d", f.offset, f.size);
    l.s = f.name + ":" + f.typeName + off;
    l.Str("typed", f.typedValue); l.Str("hex", f.hexValue);
    l.Ptr("ptr", f.ptrValue); l.Str("ptrName", f.ptrName); l.Str("ptrClass", f.ptrClassName); l.Ptr("ptrClassAt", f.ptrClassAddr); l.Yes("viaHandle", f.ptrViaHandle);
    l.Int("bit", f.boolBitIndex, -1); l.Int("mask", f.boolFieldMask); l.Int("byte", f.boolByteOffset); l.Yes("native", f.boolNative);
    l.Int("count", f.arrayCount, -1); l.Str("inner", f.arrayInnerType); l.Str("innerStruct", f.arrayInnerStructType); l.Int("elemSize", f.arrayElemSize);
    l.Ptr("innerProp", f.arrayInnerFFieldAddr); l.Ptr("innerStructAt", f.arrayInnerStructAddr); l.Ptr("data", f.arrayDataAddr); l.Ptr("elemEnum", f.arrayEnumAddr);
    l.Int("softName", f.softArrayFNameSize); l.Yes("softTop", f.softArrayIsTopLevelAssetPath); l.Int("softPath", f.softArrayPathOffset);
    l.Int("pad", f.delegatePad); l.Int("elemPad", f.arrayElemDelegatePad);
    l.Int("mapCount", f.mapCount, -1); l.Str("key", f.mapKeyType); l.Str("val", f.mapValueType); l.Int("keySize", f.mapKeySize); l.Int("valSize", f.mapValueSize);
    l.Ptr("mapData", f.mapDataAddr); l.Ptr("keyStructAt", f.mapKeyStructAddr); l.Str("keyStruct", f.mapKeyStructType);
    l.Ptr("valStructAt", f.mapValueStructAddr); l.Str("valStruct", f.mapValueStructType); l.Int("valAt", f.mapValueOffset); l.Int("stride", f.mapStride);
    l.Int("setCount", f.setCount, -1); l.Str("elem", f.setElemType); l.Int("setElemSize", f.setElemSize); l.Int("setStride", f.setStride);
    l.Ptr("setData", f.setDataAddr); l.Ptr("elemStructAt", f.setElemStructAddr); l.Str("elemStruct", f.setElemStructType);
    l.Ptr("structAt", f.structDataAddr); l.Ptr("structClass", f.structClassAddr); l.Str("struct", f.structTypeName);
    l.Int("enum", f.enumValue); l.Str("enumName", f.enumName); l.Ptr("enumAt", f.enumAddr); l.Str("str", f.strValue);
    l.Yes("guessed", f.guessed); l.Yes("synthetic", f.synthetic);
    Each(l.s, "entry", f.enumEntries, [](Line& e, const LiveFieldValue::EnumEntry& v) { e.s += " " + v.name + "=" + std::to_string(v.value); });
    Each(l.s, "elemEntry", f.arrayEnumEntries, [](Line& e, const LiveFieldValue::EnumEntry& v) { e.s += " " + v.name + "=" + std::to_string(v.value); });
    l.s += Elements(f.arrayElements);
    Each(l.s, "pair", f.containerElements, [](Line& e, const LiveFieldValue::ContainerElement& c) {
        e.s += "[" + std::to_string(c.index) + "]";
        e.Str("key", c.key); e.Str("keyHex", c.keyHex); e.Ptr("keyPtr", c.keyPtrAddr); e.Str("keyPtrName", c.keyPtrName); e.Str("keyPtrClass", c.keyPtrClassName);
        e.Str("value", c.value); e.Str("valueHex", c.valueHex); e.Ptr("valuePtr", c.valuePtrAddr); e.Str("valuePtrName", c.valuePtrName); e.Str("valuePtrClass", c.valuePtrClassName);
    });
    return l.s;
}
static std::string Fields(const std::vector<LiveFieldValue>& list) {
    std::string out;
    for (const LiveFieldValue& f : list) out += (out.empty() ? "" : "\n") + Field(f);
    return out;
}
static std::string Whole(const InstanceWalkResult& r) {
    Line l;
    l.Ptr("at", r.addr); l.Str("name", r.name); l.Str("class", r.className); l.Ptr("classAt", r.classAddr);
    l.Ptr("outer", r.outerAddr); l.Str("outerName", r.outerName); l.Str("outerClass", r.outerClassName);
    l.Yes("definition", r.isDefinition); l.Yes("stale", r.isStale); l.Yes("unreadable", r.unreadable); l.Yes("noHeader", r.noHeader);
    l.Int("size", r.propsSize); l.Yes("gapFillSkipped", r.gapFillSkipped);
    const std::string f = Fields(r.fields);
    return "object" + l.s + (f.empty() ? "" : "\n" + f);
}
static std::string Read(const ReadArrayResult& r) {
    Line l;
    l.Yes("ok", r.ok); l.Str("error", r.error); l.Int("total", r.totalCount); l.Int("read", r.readCount); l.Ptr("enumAt", r.enumAddr);
    return "read" + l.s + Elements(r.elements);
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
    DynOff::bUEnumNamesDetected = true;
    DynOff::SOFTPTR_PATH = -1;
    DynOff::LAZYPTR_GUID = -1;
    g_cachedUEVersion = fprop ? 504 : 422;
    memset(g_items, 0, 24 * 256);
    g_objects = 0;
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
    if (engines & F) { Reset(true); f = Tidy(body()); Is(label, f); }
    if (engines & U) {
        Reset(false);
        const std::string u = Tidy(body());
        if (!(engines & F) || u != f) Is(label + " [U]", u);
        else check(label + " on UProperty", true);
    }
}
static void WriteRows() {
    char path[MAX_PATH] = {};
    size_t n = 0;
    if (getenv_s(&n, path, sizeof path, "UBEL_WALK_ROWS") != 0 || !n) return;
    for (const auto& [name, text] : kRows) g_seen.emplace(name, text);   // a block that did not run keeps its own
    std::ofstream f(path, std::ios::binary);
    f << "#pragma once\n// Written by ubel_walk_test.cpp (see `Is` there), read by eye. Not by hand.\n"
         "static constexpr std::pair<const char*, const char*> kRows[] = {\n";
    for (const auto& [name, text] : g_seen) {
        if (name == "-") continue;
        f << "    { \"" << name << "\",";
        for (size_t i = 0; i == 0 || i < text.size(); i += 8000) f << "\n      R\"~~(" << text.substr(i, 8000) << ")~~\"";
        f << " },\n";
    }
    f << "    { \"-\", \"\" },\n};\n";
}

// ── the common shapes of a case ───────────────────────────────────────────────────────────────────────────────

constexpr int kAt = 0x30;   // where the one field is
using Fill = std::function<void(uintptr_t at)>;
static std::string Walk(uintptr_t obj) { return Fields(WalkInstance(obj, 0, g_limit, g_preview, g_gaps).fields); }
// One property, one object holding it. `readable`: how much of the value is there before memory ends (-1: all of it).
static std::string OneProp(uintptr_t prop, int32_t size, const Fill& fill, int readable = -1) {
    const int32_t total = (kAt + std::max(size, 1) + 7) & ~7;
    const uintptr_t cls = Class("BP_Thing_C", total, { prop });
    uintptr_t obj = 0;
    if (readable < 0) obj = Obj(cls, "Thing", 0, static_cast<size_t>(total) + 0x100);
    else {
        obj = Edge(kAt, static_cast<size_t>(readable), "Thing") - kAt;
        Put(obj + Grimoire::OFF_UOBJECT_CLASS, cls);
        Put(obj + Grimoire::OFF_UOBJECT_NAME, FName("Thing"));
    }
    if (fill) fill(obj + kAt);
    return Walk(obj);
}
static std::string One(const char* type, int32_t size, const Fill& fill = {}, uintptr_t a = 0, uintptr_t b = 0, int readable = -1) {
    return OneProp(Prop(type, "It", kAt, size, a, b), size, fill, readable);
}
static std::string Gone(const char* type, int32_t size, uintptr_t a = 0, uintptr_t b = 0, int readable = 0) {
    return One(type, size, {}, a, b, readable);
}
// An array of `count` elements. `fill` gets the elements' memory.
static std::string Arr(const char* inner, int32_t elemSize, int count, const Fill& fill, uintptr_t a = 0, uintptr_t b = 0, int stride = 0) {
    const uintptr_t data = Data(static_cast<size_t>(count) * (stride ? stride : elemSize) + 0x40);
    if (fill) fill(data);
    return One("ArrayProperty", 16, [&](uintptr_t at) { Head(at, data, count, count + 2); }, Prop(inner, "It", 0, elemSize, a, b));
}
// An array whose elements end in memory that cannot be read: `readable` bytes of them are there.
static std::string ArrGone(const char* inner, int32_t elemSize, int count, int readable, uintptr_t a = 0, uintptr_t b = 0, const Fill& fill = {}) {
    const uintptr_t data = Edge(0, static_cast<size_t>(readable), "gone");
    if (fill) fill(data);
    return One("ArrayProperty", 16, [&](uintptr_t at) { Head(at, data, count, count); }, Prop(inner, "It", 0, elemSize, a, b));
}

static uintptr_t Color() { return Enum("EColor", { { "EColor::Red", 0 }, { "EColor::Green", 1 }, { "EColor::MAX", 255 } }); }
static uintptr_t Vec() {
    return Struct("Vector", 12, 4, { Prop("FloatProperty", "X", 0, 4), Prop("FloatProperty", "Y", 4, 4), Prop("FloatProperty", "Z", 8, 4) });
}

// ── numbers, bools, enums, names ──────────────────────────────────────────────────────────────────────────────

static void Scalars() {
    blk("SCALAR: numbers, bools, enums and names");
    Row("scalar.float", FU, [] { return One("FloatProperty", 4, [](uintptr_t at) { Put(at, 1.5f); }); });
    Row("scalar.float.whole", FU, [] { return One("FloatProperty", 4, [](uintptr_t at) { Put(at, -300.0f); }); });
    Row("scalar.double", FU, [] { return One("DoubleProperty", 8, [](uintptr_t at) { Put(at, 0.1); }); });
    Row("scalar.double.whole", FU, [] { return One("DoubleProperty", 8, [](uintptr_t at) { Put(at, 12345678901.0); }); });
    Row("scalar.int", FU, [] { return One("IntProperty", 4, [](uintptr_t at) { Put(at, -7); }); });
    Row("scalar.uint32", FU, [] { return One("UInt32Property", 4, [](uintptr_t at) { Put(at, 4000000000u); }); });
    Row("scalar.int64", FU, [] { return One("Int64Property", 8, [](uintptr_t at) { Put(at, int64_t(-9000000000)); }); });
    Row("scalar.uint64", FU, [] { return One("UInt64Property", 8, [](uintptr_t at) { Put(at, ~uint64_t(0)); }); });
    Row("scalar.int16", FU, [] { return One("Int16Property", 2, [](uintptr_t at) { Put(at, int16_t(-300)); }); });
    Row("scalar.uint16", FU, [] { return One("UInt16Property", 2, [](uintptr_t at) { Put(at, uint16_t(65000)); }); });
    Row("scalar.int8", FU, [] { return One("Int8Property", 1, [](uintptr_t at) { Put(at, int8_t(-3)); }); });
    Row("scalar.byte", FU, [] { return One("ByteProperty", 1, [](uintptr_t at) { Put(at, uint8_t(200)); }); });
    Row("scalar.name", FU, [] { return One("NameProperty", 8, [](uintptr_t at) { Name(at, "Sword"); }); });
    Row("scalar.name.numbered", FU, [] { return One("NameProperty", 8, [](uintptr_t at) { Name(at, "Sword", 4); }); });
    Row("scalar.name.none", FU, [] { return One("NameProperty", 8); });
    // The size the type fixes is the size read, whatever a misread property says.
    Row("scalar.int.wrong-size", FU, [] { return One("IntProperty", 4096, [](uintptr_t at) { Put(at, 5); }); });
    Row("scalar.unknown", FU, [] { return One("OddProperty", 6, [](uintptr_t at) { Put(at, 0x060504030201ull); }); });
    Row("scalar.unknown.256", FU, [] { return One("OddProperty", 256, [](uintptr_t at) { Put(at + 255, uint8_t(9)); }); });
    Row("scalar.unknown.257", FU, [] { return One("OddProperty", 257); });
    Row("scalar.unknown.empty", FU, [] { return One("OddProperty", 0); });
    Row("scalar.gone", FU, [] { return Gone("FloatProperty", 4); });
    Row("scalar.unknown.gone", FU, [] { return Gone("OddProperty", 16, 0, 0, 8); });

    Row("bool.native", FU, [] { return OneProp(Bits(Prop("BoolProperty", "It", kAt, 1), 1, 0, 1, 0xFF), 1, [](uintptr_t at) { Put(at, uint8_t(1)); }); });
    Row("bool.native.off", FU, [] { return OneProp(Bits(Prop("BoolProperty", "It", kAt, 1), 1, 0, 1, 0xFF), 1, {}); });
    Row("bool.packed", FU, [] { return OneProp(Bits(Prop("BoolProperty", "It", kAt, 1), 1, 0, 4, 4), 1, [](uintptr_t at) { Put(at, uint8_t(0x06)); }); });
    Row("bool.packed.off", FU, [] { return OneProp(Bits(Prop("BoolProperty", "It", kAt, 1), 1, 0, 4, 4), 1, [](uintptr_t at) { Put(at, uint8_t(0xFB)); }); });
    Row("bool.packed.second-byte", FU, [] { return OneProp(Bits(Prop("BoolProperty", "It", kAt, 1), 1, 2, 0x80, 0x80), 4, [](uintptr_t at) { Put(at + 2, uint8_t(0x80)); }); });
    Row("bool.no-layout", FU, [] { return One("BoolProperty", 1, [](uintptr_t at) { Put(at, uint8_t(2)); }); });
    Row("bool.gone", FU, [] { return Gone("BoolProperty", 1); });

    Row("enum.1", FU, [] { const uintptr_t e = Color(); return One("EnumProperty", 1, [](uintptr_t at) { Put(at, uint8_t(1)); }, Prop("ByteProperty", "Under", 0, 1), e); });
    Row("enum.1.max", FU, [] { const uintptr_t e = Color(); return One("EnumProperty", 1, [](uintptr_t at) { Put(at, uint8_t(255)); }, Prop("ByteProperty", "Under", 0, 1), e); });
    Row("enum.1.unknown", FU, [] { const uintptr_t e = Color(); return One("EnumProperty", 1, [](uintptr_t at) { Put(at, uint8_t(9)); }, Prop("ByteProperty", "Under", 0, 1), e); });
    Row("enum.2", FU, [] { const uintptr_t e = Color(); return One("EnumProperty", 2, [](uintptr_t at) { Put(at, uint16_t(1)); }, Prop("UInt16Property", "Under", 0, 2), e); });
    Row("enum.4.negative", FU, [] { const uintptr_t e = Enum("EDebt", { { "EDebt::Owed", -5 } }); return One("EnumProperty", 4, [](uintptr_t at) { Put(at, -5); }, Prop("IntProperty", "Under", 0, 4), e); });
    Row("enum.8", FU, [] { const uintptr_t e = Color(); return One("EnumProperty", 8, [](uintptr_t at) { Put(at, int64_t(1)); }, Prop("Int64Property", "Under", 0, 8), e); });
    Row("enum.no-size", FU, [] { const uintptr_t e = Color(); return One("EnumProperty", 0, [](uintptr_t at) { Put(at, uint8_t(1)); }, 0, e); });
    Row("enum.huge-size", FU, [] { const uintptr_t e = Color(); return One("EnumProperty", 70000, [](uintptr_t at) { Put(at, uint8_t(1)); }, 0, e); });
    Row("enum.not-an-enum", FU, [] { return One("EnumProperty", 1, [](uintptr_t at) { Put(at, uint8_t(1)); }, 0, g_hero); });
    Row("enum.gone", FU, [] { const uintptr_t e = Color(); return Gone("EnumProperty", 1, 0, e); });
    Row("byte.enum", FU, [] { const uintptr_t e = Color(); return One("ByteProperty", 1, [](uintptr_t at) { Put(at, uint8_t(255)); }, e); });
    Row("byte.enum.unknown", FU, [] { const uintptr_t e = Color(); return One("ByteProperty", 1, [](uintptr_t at) { Put(at, uint8_t(3)); }, e); });
    Row("byte.enum.gone", FU, [] { const uintptr_t e = Color(); return Gone("ByteProperty", 1, e); });
}

// ── what points at an object ──────────────────────────────────────────────────────────────────────────────────

static void Refs() {
    blk("REF: weak, strong, soft, lazy, interface");
    for (const char* type : { "WeakObjectProperty", "ObjectProperty", "ClassProperty", "InterfaceProperty" }) {
        const bool weak = type[0] == 'W';
        const int size = type[0] == 'I' ? 16 : 8;
        auto to = [weak](int index, int serial, uintptr_t obj) { return [=](uintptr_t at) { if (weak) Weak(at, index, serial); else Put(at, obj); }; };
        const std::string t = std::string("ref.") + type;
        Row(t, FU, [&] { return One(type, size, to(kHero, kHeroSerial, g_hero)); });
        Row(t + ".null", FU, [&] { return One(type, size); });
        Row(t + ".no-name", FU, [&] { return One(type, size, to(kNoName, kNoNameSerial, g_noName)); });
        Row(t + ".gone", FU, [&] { return Gone(type, size); });
        if (weak) {
            Row(t + ".stale", FU, [&] { return One(type, size, to(kHero, 71, 0)); });
            Row(t + ".dying", FU, [&] { return One(type, size, to(kDying, kDyingSerial, 0)); });
            Row(t + ".half-gone", FU, [&] { return Gone(type, size, 0, 0, 4); });
        } else {
            Row(t + ".wild", FU, [&] { return One(type, size, [](uintptr_t at) { Put(at, uintptr_t(0x123456789ABCull)); }); });
            Row(t + ".no-class", FU, [&] { return One(type, size, [](uintptr_t at) { const uintptr_t o = Obj(0, "Orphan"); Put(at, o); }); });
        }
        if (size == 16) Row(t + ".implementation", FU, [&] { return One(type, size, [](uintptr_t at) { Put(at, g_hero); Put(at + 8, g_hero + 0x48); }); });
        if (size == 16) Row(t + ".half-gone", FU, [&] { return Gone(type, size, 0, 0, 8); });
    }

    // The path sits behind the weak pointer: at +0x08 from 5.3, at +0x10 with the tag before that.
    for (const char* type : { "SoftObjectProperty", "SoftClassProperty" }) {
        const std::string t = std::string("ref.") + type;
        Row(t + ".5.4", F, [&] { return One(type, 0x28, [](uintptr_t at) { Weak(at, kHero, kHeroSerial); Name(at + 8, "/Game/Map"); Name(at + 0x10, "Map"); }); });
        Row(t + ".5.4.inside", F, [&] { return One(type, 0x28, [](uintptr_t at) { Name(at + 8, "/Game/Map"); Name(at + 0x10, "Map"); Wide(at + 0x18, L"PersistentLevel.Door"); }); });
        Row(t + ".5.2", F, [&] { g_cachedUEVersion = 502; return One(type, 0x30, [](uintptr_t at) { Name(at + 0x10, "/Game/Map"); Name(at + 0x18, "Map"); }); });
        Row(t + ".5.0", F, [&] { g_cachedUEVersion = 500; return One(type, 0x28, [](uintptr_t at) { Name(at + 0x10, "/Game/Map.Map"); }); });
        Row(t + ".4.22", U, [&] { return One(type, 0x28, [](uintptr_t at) { Weak(at, kHero, kHeroSerial); Name(at + 0x10, "/Game/Map.Map"); Wide(at + 0x18, L"Inside"); }); });
        Row(t + ".null", FU, [&] { return One(type, 0x28); });
        Row(t + ".pathless", FU, [&] { return One(type, 0x28, [](uintptr_t at) { Weak(at, kHero, kHeroSerial); }); });
        Row(t + ".pathless.dying", FU, [&] { return One(type, 0x28, [](uintptr_t at) { Weak(at, kDying, kDyingSerial); }); });
        Row(t + ".pathless.no-name", FU, [&] { return One(type, 0x28, [](uintptr_t at) { Weak(at, kNoName, kNoNameSerial); }); });
        Row(t + ".pathless.stale", FU, [&] { return One(type, 0x28, [](uintptr_t at) { Weak(at, kHero, 71); }); });
        Row(t + ".no-size", FU, [&] { return One(type, 0, [](uintptr_t at) { Name(at + 8, "/Game/Map"); Name(at + 0x10, "/Game/Other"); }); });
        Row(t + ".gone", FU, [&] { return Gone(type, 0x28); });
        Row(t + ".half-gone", FU, [&] { return Gone(type, 0x28, 0, 0, 0x10); });
    }
    for (const char* type : { "AssetObjectProperty", "AssetClassProperty" }) {
        const std::string t = std::string("ref.") + type;
        Row(t, U, [&] { return One(type, 0x20, [](uintptr_t at) { Weak(at, kHero, kHeroSerial); Wide(at + 0x10, L"/Game/Map.Map"); }); });
        Row(t + ".null", U, [&] { return One(type, 0x20); });
        Row(t + ".pathless", U, [&] { return One(type, 0x20, [](uintptr_t at) { Weak(at, kHero, kHeroSerial); }); });
        Row(t + ".gone", U, [&] { return Gone(type, 0x20); });
    }
    Row("ref.LazyObjectProperty.5.4", F, [] { return One("LazyObjectProperty", 0x18, [](uintptr_t at) { Weak(at, kHero, kHeroSerial); Guid(at + 8, 1, 2, 3, 0xABCDEF01); }); });
    Row("ref.LazyObjectProperty.4.22", U, [] { return One("LazyObjectProperty", 0x1C, [](uintptr_t at) { Guid(at + 0xC, 1, 2, 3, 0xABCDEF01); }); });
    Row("ref.LazyObjectProperty.null", FU, [] { return One("LazyObjectProperty", DynOff::bUseFProperty ? 0x18 : 0x1C); });
    Row("ref.LazyObjectProperty.dying", FU, [] { return One("LazyObjectProperty", DynOff::bUseFProperty ? 0x18 : 0x1C, [](uintptr_t at) { Weak(at, kDying, kDyingSerial); }); });
    Row("ref.LazyObjectProperty.no-size", FU, [] { return One("LazyObjectProperty", 0, [](uintptr_t at) { for (int i = 0; i < 8; ++i) Put(at + 4 * static_cast<uintptr_t>(i), i); }); });
    Row("ref.LazyObjectProperty.gone", FU, [] { return Gone("LazyObjectProperty", 0x18); });
    Row("ref.LazyObjectProperty.half-gone", FU, [] { return Gone("LazyObjectProperty", 0x18, 0, 0, 0x10); });
}

// ── text ──────────────────────────────────────────────────────────────────────────────────────────────────────

static void Strings() {
    blk("STRING: FString and its narrow siblings, FText, Verse");
    Row("string.wide", FU, [] { return One("StrProperty", 16, [](uintptr_t at) { Wide(at, L"Gr\u00FC\u00DFe \u4F60\u597D"); }); });
    Row("string.wide.null", FU, [] { return One("StrProperty", 16); });
    Row("string.wide.freed", FU, [] { return One("StrProperty", 16, [](uintptr_t at) { Head(at, Edge(0, 0, "gone"), 5, 5); }); });
    Row("string.wide.gone", FU, [] { return Gone("StrProperty", 16); });
    Row("string.wide.half-gone", FU, [] { return Gone("StrProperty", 16, 0, 0, 8); });
    for (const char* type : { "Utf8StrProperty", "AnsiStrProperty" }) {
        const std::string t = std::string("string.") + type;
        Row(t, FU, [&] { return One(type, 16, [](uintptr_t at) { Narrow(at, "Plain \xC3\xBC"); }); });
        Row(t + ".null", FU, [&] { return One(type, 16); });
        Row(t + ".gone", FU, [&] { return Gone(type, 16); });
    }
    Row("text", FU, [] { return One("TextProperty", 0x18, [](uintptr_t at) { Text(at, L"Press Start"); }); });
    Row("text.behind-pointer", FU, [] { return One("TextProperty", 0x18, [](uintptr_t at) {
        const uintptr_t t = Data(0x100), s = Data(0x40);
        Put(at, t);
        Put(t + 0x18, s);
        Narrow(s + 8, "Press Start");
    }); });
    Row("text.none", FU, [] { return One("TextProperty", 0x18, [](uintptr_t at) { Put(at, Data(0x100)); }); });
    Row("text.null", FU, [] { return One("TextProperty", 0x18); });
    Row("text.gone", FU, [] { return Gone("TextProperty", 0x18); });
    for (const char* type : { "VValueProperty", "VRestValueProperty", "VCellProperty", "VerseStringProperty" }) {
        const std::string t = std::string("verse.") + type;
        Row(t, FU, [&] { return One(type, 8, [](uintptr_t at) { Put(at, uint64_t(0xABCD)); }); });
        Row(t + ".gone", FU, [&] { return Gone(type, 8); });
    }
}

// ── arrays ────────────────────────────────────────────────────────────────────────────────────────────────────

static void Arrays() {
    blk("ARRAY: every kind of element");
    Row("array.int", FU, [] { return Arr("IntProperty", 4, 3, [](uintptr_t d) { Put(d, 10); Put(d + 4, -20); Put(d + 8, 30); }); });
    Row("array.empty", FU, [] { return One("ArrayProperty", 16, {}, Prop("IntProperty", "It", 0, 4)); });
    Row("array.empty.reserved", FU, [] { return One("ArrayProperty", 16, [](uintptr_t at) { Head(at, Data(64), 0, 16); }, Prop("IntProperty", "It", 0, 4)); });
    Row("array.no-data", FU, [] { return One("ArrayProperty", 16, [](uintptr_t at) { Head(at, 0, 3, 3); }, Prop("IntProperty", "It", 0, 4)); });
    Row("array.nonsense", FU, [] { return One("ArrayProperty", 16, [](uintptr_t at) { Head(at, Data(64), 9, 4); }, Prop("IntProperty", "It", 0, 4)); });
    Row("array.negative", FU, [] { return One("ArrayProperty", 16, [](uintptr_t at) { Head(at, Data(64), -1, 4); }, Prop("IntProperty", "It", 0, 4)); });
    Row("array.gone", FU, [] { return Gone("ArrayProperty", 16, Prop("IntProperty", "It", 0, 4)); });
    Row("array.half-gone", FU, [] { return Gone("ArrayProperty", 16, Prop("IntProperty", "It", 0, 4), 0, 8); });
    Row("array.inner-unknown", FU, [] { return One("ArrayProperty", 16, [](uintptr_t at) { Head(at, Data(64), 2, 2); }, g_hero); });
    Row("array.no-inner", FU, [] { return One("ArrayProperty", 16, [](uintptr_t at) { Head(at, Data(64), 2, 2); }); });
    Row("array.odd-inner", FU, [] { return Arr("OddProperty", 24, 2, {}); });
    Row("array.odd-inner.no-size", FU, [] { return Arr("OddProperty", 0, 2, {}); });
    Row("array.odd-inner.huge", FU, [] { return Arr("OddProperty", 70000, 1, {}); });
    Row("array.cut-short", FU, [] { g_limit = 2; return Arr("IntProperty", 4, 5, [](uintptr_t d) { for (int i = 0; i < 5; ++i) Put(d + 4 * static_cast<uintptr_t>(i), i); }); });
    Row("array.limit.0", FU, [] { g_limit = 0; return Arr("IntProperty", 4, 2, {}); });
    Row("array.limit.negative", FU, [] { g_limit = -5; return Arr("IntProperty", 4, 2, {}); });
    Row("array.elements-gone", FU, [] { return ArrGone("IntProperty", 4, 3, 4); });
    for (int moved : { -16, -8, -4, 4, 8, 12, 16 }) {
        // A family off by a word or two: the inner is not where it should be.
        Row("array.inner-moved." + std::to_string(moved), FU, [moved] {
            const uintptr_t p = Prop("ArrayProperty", "It", kAt, 16), data = Data(16);
            Put(p + Base() + moved, Prop("IntProperty", "It", 0, 4));
            Put(data, 77);
            return OneProp(p, 16, [&](uintptr_t at) { Head(at, data, 1, 1); });
        });
    }

    const struct { const char* type; int size; } scalars[] = { { "FloatProperty", 4 }, { "DoubleProperty", 8 }, { "UInt32Property", 4 }, { "Int64Property", 8 }, { "UInt64Property", 8 },
        { "Int16Property", 2 }, { "UInt16Property", 2 }, { "ByteProperty", 1 }, { "Int8Property", 1 }, { "BoolProperty", 1 } };
    for (const auto& s : scalars) {
        Row(std::string("array.") + s.type, FU, [&] { return Arr(s.type, s.size, 2, [&](uintptr_t d) { B(d)[0] = 0xFE; B(d)[2 * s.size - 1] = 0x40; }); });
        // The inner's size is often a misread; what the type fixes is used.
        Row(std::string("array.wrong-size.") + s.type, FU, [&] { return Arr(s.type, 524808, 2, [&](uintptr_t d) { B(d)[0] = 1; B(d)[s.size] = 2; }, 0, 0, 8); });
    }
    Row("array.name", FU, [] { return Arr("NameProperty", 8, 2, [](uintptr_t d) { Name(d, "Sword"); Name(d + 8, "Shield", 2); }); });
    Row("array.enum", FU, [] { const uintptr_t e = Color(); return Arr("EnumProperty", 1, 3, [](uintptr_t d) { B(d)[0] = 1; B(d)[1] = 255; B(d)[2] = 9; }, Prop("ByteProperty", "Under", 0, 1), e); });
    Row("array.byte-enum", FU, [] { const uintptr_t e = Color(); return Arr("ByteProperty", 1, 2, [](uintptr_t d) { B(d)[0] = 0; B(d)[1] = 1; }, e); });

    auto people = [](uintptr_t d, size_t step) {
        Put(d, g_hero); Put(d + step, uintptr_t(0)); Put(d + 2 * step, g_noName); Put(d + 3 * step, Obj(0, "Orphan"));
    };
    for (const char* type : { "ObjectProperty", "ClassProperty" })
        Row(std::string("array.") + type, FU, [&] { return Arr(type, 8, 4, [&](uintptr_t d) { people(d, 8); }); });
    Row("array.object.gone", FU, [] { return ArrGone("ObjectProperty", 8, 3, 8); });
    Row("array.object.wrong-size", FU, [&] { return Arr("ObjectProperty", 524808, 4, [&](uintptr_t d) { people(d, 8); }, 0, 0, 8); });
    Row("array.interface", FU, [&] { return Arr("InterfaceProperty", 16, 4, [&](uintptr_t d) { people(d, 16); Put(d + 8, g_hero + 0x50); }); });
    Row("array.interface.gone", FU, [] { return ArrGone("InterfaceProperty", 16, 3, 24); });
    Row("array.weak", FU, [] { return Arr("WeakObjectProperty", 8, 5, [](uintptr_t d) {
        Weak(d, kHero, kHeroSerial); Weak(d + 16, kHero, 71); Weak(d + 24, kDying, kDyingSerial); Weak(d + 32, kNoName, kNoNameSerial); }); });
    Row("array.weak.gone", FU, [] { return ArrGone("WeakObjectProperty", 8, 3, 12); });

    auto soft = [](uintptr_t d, int size, int path) {
        const uintptr_t n = static_cast<uintptr_t>(size), p = static_cast<uintptr_t>(path);
        Weak(d, kHero, kHeroSerial); Name(d + p, "/Game/Map"); Name(d + p + 8, "Map");
        Weak(d + 2 * n, kHero, kHeroSerial);
        Weak(d + 3 * n, kDying, kDyingSerial);
        Weak(d + 4 * n, kNoName, kNoNameSerial);
        Weak(d + 5 * n, kHero, 71);
    };
    for (const char* type : { "SoftObjectProperty", "SoftClassProperty" }) {
        const std::string t = std::string("array.") + type;
        Row(t + ".5.4", F, [&] { return Arr(type, 0x28, 6, [&](uintptr_t d) { soft(d, 0x28, 8); }); });
        Row(t + ".5.2", F, [&] { g_cachedUEVersion = 502; return Arr(type, 0x30, 6, [&](uintptr_t d) { soft(d, 0x30, 0x10); }); });
        Row(t + ".4.22", U, [&] { return Arr(type, 0x28, 6, [&](uintptr_t d) { soft(d, 0x28, 0x10); Put(d + 0x18, uint64_t(0)); }); });
        Row(t + ".wrong-size", FU, [&] { return Arr(type, 524808, 2, [&](uintptr_t d) { Name(d + 0x28 + 8, "/Game/Map"); Name(d + 0x28 + 0x10, "/Game/Other"); }, 0, 0, 0x40); });
        Row(t + ".gone", FU, [&] { return ArrGone(type, 0x28, 3, 0x28); });
    }
    for (const char* type : { "AssetObjectProperty", "AssetClassProperty" }) {
        const std::string t = std::string("array.") + type;
        Row(t, U, [&] { return Arr(type, 0x20, 3, [](uintptr_t d) { Wide(d + 0x10, L"/Game/Map.Map"); Weak(d + 0x20, kHero, kHeroSerial); }); });
        Row(t + ".wrong-size", U, [&] { return Arr(type, 0x28, 2, [](uintptr_t d) { Wide(d + 0x30, L"/Game/Map.Map"); }); });
        Row(t + ".gone", U, [&] { return ArrGone(type, 0x20, 2, 0x20); });
    }
    auto lazy = [](uintptr_t d, int size, int guid) {
        const uintptr_t n = static_cast<uintptr_t>(size), g = static_cast<uintptr_t>(guid);
        Weak(d, kHero, kHeroSerial); Guid(d + g, 1, 2, 3, 4);
        Weak(d + 2 * n, kDying, kDyingSerial); Guid(d + 2 * n + g, 5, 6, 7, 8);
        Weak(d + 3 * n, kNoName, kNoNameSerial);
    };
    Row("array.lazy.5.4", F, [&] { return Arr("LazyObjectProperty", 0x18, 4, [&](uintptr_t d) { lazy(d, 0x18, 8); }); });
    Row("array.lazy.4.22", U, [&] { return Arr("LazyObjectProperty", 0x1C, 4, [&](uintptr_t d) { lazy(d, 0x1C, 0xC); }); });
    Row("array.lazy.wrong-size", FU, [&] { return Arr("LazyObjectProperty", 524808, 4, [&](uintptr_t d) { if (DynOff::bUseFProperty) lazy(d, 0x18, 8); else lazy(d, 0x1C, 0xC); }, 0, 0, 0x20); });
    Row("array.lazy.gone", FU, [] { return ArrGone("LazyObjectProperty", DynOff::bUseFProperty ? 0x18 : 0x1C, 3, 0x20); });

    for (const char* type : { "StrProperty", "Utf8StrProperty", "AnsiStrProperty" }) {
        const std::string t = std::string("array.") + type;
        const bool wide = type[0] == 'S';
        Row(t, FU, [&] { return Arr(type, 16, 2, [&](uintptr_t d) { if (wide) Wide(d, L"One"); else Narrow(d, "One"); }); });
        Row(t + ".wrong-size", FU, [&] { return Arr(type, 524808, 2, [&](uintptr_t d) { if (wide) Wide(d + 16, L"Two"); else Narrow(d + 16, "Two"); }, 0, 0, 16); });
        Row(t + ".gone", FU, [&] { return ArrGone(type, 16, 2, 20); });
    }
    auto path = [](uintptr_t at, std::initializer_list<const char*> hops) {
        const uintptr_t p = Data(hops.size() * 8);
        uintptr_t h = p;
        for (const char* s : hops) { Name(h, s); h += 8; }
        Head(at, p, static_cast<int32_t>(hops.size()), static_cast<int32_t>(hops.size()));
    };
    Row("array.fieldpath", FU, [&] { return Arr("FieldPathProperty", 32, 4, [&](uintptr_t d) {
        path(d + 16, { "Health", "BP_Hero_C" });
        path(d + 48, { "a", "b", "c", "d", "e", "f", "g", "h", "i", "j" });
        Head(d + 112, Edge(0, 8, "gone"), 2, 2);
        Name(Get(d + 112), "Stamina"); }); });
    Row("array.fieldpath.small", FU, [] { return Arr("FieldPathProperty", 16, 1, {}); });
    Row("array.fieldpath.gone", FU, [] { return ArrGone("FieldPathProperty", 32, 2, 40); });

    Row("array.delegate", FU, [] { return Arr("DelegateProperty", 16, 5, [](uintptr_t d) {
        Bound(d, kHero, kHeroSerial, "OnHit"); Bound(d + 32, kHero, 71, "OnDone"); Bound(d + 48, kDying, kDyingSerial, "OnHit"); Bound(d + 64, kNoName, kNoNameSerial, "OnHit"); }); });
    Row("array.delegate.checked", FU, [] { return Arr("DelegateProperty", 24, 2, [](uintptr_t d) { Bound(d + 8, kHero, kHeroSerial, "OnHit"); Bound(d + 32, kHero, kHeroSerial, "OnDone"); }); });
    Row("array.delegate.odd-size", FU, [] { return Arr("DelegateProperty", 20, 2, {}); });
    Row("array.delegate.gone", FU, [] { return ArrGone("DelegateProperty", 16, 3, 20); });
    auto listeners = [](uintptr_t at, int n) {
        const uintptr_t l = Data(static_cast<size_t>(n) * 16);
        for (int i = 0; i < n; ++i) Bound(l + 16 * static_cast<uintptr_t>(i), i == 1 ? kDying : kHero, i == 1 ? kDyingSerial : i == 2 ? 71 : kHeroSerial, ("On" + std::to_string(i)).c_str());
        Head(at, l, n, n);
    };
    for (const char* type : { "MulticastDelegateProperty", "MulticastInlineDelegateProperty" }) {
        const std::string t = std::string("array.") + type;
        Row(t, FU, [&] { return Arr(type, 16, 7, [&](uintptr_t d) {
            listeners(d, 1); listeners(d + 32, 4); listeners(d + 48, 6);
            Head(d + 64, Data(32), 2, 2);                 // two that were never bound
            Head(d + 80, Edge(0, 0, "gone"), 2, 2);
            Head(d + 96, Data(8), 5000000, 5000000); }); });
        Row(t + ".checked", FU, [&] { return Arr(type, 24, 2, [&](uintptr_t d) { listeners(d + 8, 1); listeners(d + 32, 2); }); });
        Row(t + ".odd-size", FU, [&] { return Arr(type, 20, 2, {}); });
        Row(t + ".gone", FU, [&] { return ArrGone(type, 16, 2, 20); });
        Row(t + ".checked.gone", FU, [&] { return ArrGone(type, 24, 2, 30); });
    }
    Row("array.sparse-delegate", FU, [] { return Arr("MulticastSparseDelegateProperty", 1, 2, {}); });
    for (const char* type : { "MapProperty", "SetProperty", "ArrayProperty", "TextProperty", "OptionalProperty" })
        Row(std::string("array.of.") + type, FU, [&] { return Arr(type, type[0] == 'M' || type[0] == 'S' ? 0x50 : 0x18, 2, {}, Prop("IntProperty", "In", 0, 4), Prop("IntProperty", "In2", 0, 4)); });
}

// ── structs, alone and in arrays ──────────────────────────────────────────────────────────────────────────────

static std::vector<uintptr_t> KitFields() {
    const uintptr_t color = Color(), vec = Vec();
    const bool f = DynOff::bUseFProperty;
    return {
        Prop("IntProperty", "Count", 0x00, 4), Prop("FloatProperty", "Weight", 0x04, 4),
        Bits(Prop("BoolProperty", "bOn", 0x08, 1), 1, 0, 2, 2), Bits(Prop("BoolProperty", "bRaw", 0x09, 1), 1, 0, 1, 0xFF),
        Prop("EnumProperty", "Tint", 0x0A, 1, Prop("ByteProperty", "Under", 0, 1), color), Prop("ByteProperty", "Shade", 0x0B, 1, color), Prop("ByteProperty", "Plain", 0x0C, 1),
        Prop("StructProperty", "Place", 0x10, 12, vec), Prop("StructProperty", "Lost", 0x1C, 4),
        Prop("WeakObjectProperty", "Weak", 0x20, 8), Prop("WeakObjectProperty", "Stale", 0x28, 8), Prop("WeakObjectProperty", "Dying", 0x30, 8), Prop("WeakObjectProperty", "NoName", 0x38, 8),
        Prop("ObjectProperty", "Owner", 0x40, 8), Prop("ObjectProperty", "Nobody", 0x48, 8), Prop("ClassProperty", "Kind", 0x50, 8), Prop("ObjectProperty", "NoName2", 0x58, 8),
        Prop("InterfaceProperty", "Iface", 0x60, 16),
        Prop("SoftObjectProperty", "Soft", 0x70, 0x28), Prop("SoftClassProperty", "SoftNull", 0x98, 0x28),
        Prop("AssetObjectProperty", "Asset", 0xC0, 0x20), Prop("AssetClassProperty", "AssetNull", 0xE0, 0x20),
        Prop("LazyObjectProperty", "Lazy", 0x100, f ? 0x18 : 0x1C),
        Prop("TextProperty", "Title", 0x120, 0x18), Prop("TextProperty", "TitleNull", 0x138, 0x18),
        Prop("StrProperty", "Note", 0x150, 16), Prop("StrProperty", "NoteNull", 0x160, 16), Prop("Utf8StrProperty", "Note8", 0x170, 16), Prop("AnsiStrProperty", "NoteA", 0x180, 16),
        Prop("ArrayProperty", "List", 0x190, 16), Prop("MapProperty", "Table", 0x1A0, 0x50), Prop("SetProperty", "Bag", 0x1F0, 0x50),
        Prop("NameProperty", "Tag", 0x240, 8), Prop("DelegateProperty", "Call", 0x248, 16), Prop("OddProperty", "Odd", 0x258, 3), Prop("OddProperty", "Nothing", 0x25C, 0),
        Prop("ObjectProperty", "WrongSize", 0x260, 1), Prop("WeakObjectProperty", "WrongWeak", 0x268, 1), Prop("IntProperty", "WrongInt", 0x270, 5000), Prop("OddProperty", "TooBig", 0x274, 5000),
    };
}
static void KitValues(uintptr_t at) {
    Put(at, 3); Put(at + 4, 2.5f); B(at)[8] = 2; B(at)[9] = 1; B(at)[0xA] = 1; B(at)[0xB] = 255; B(at)[0xC] = 6;
    Put(at + 0x10, 1.0f); Put(at + 0x14, 2.0f); Put(at + 0x18, 3.0f);
    Weak(at + 0x20, kHero, kHeroSerial); Weak(at + 0x28, kHero, 71); Weak(at + 0x30, kDying, kDyingSerial); Weak(at + 0x38, kNoName, kNoNameSerial);
    Put(at + 0x40, g_hero); Put(at + 0x50, g_heroClass); Put(at + 0x58, g_noName); Put(at + 0x60, g_hero);
    if (DynOff::bUseFProperty) { Name(at + 0x78, "/Game/Map"); Name(at + 0x80, "Map"); } else Name(at + 0x80, "/Game/Map.Map");
    Wide(at + 0xD0, L"/Game/Map.Map");
    Guid(at + 0x100 + (DynOff::bUseFProperty ? 8 : 0xC), 1, 2, 3, 4);
    Text(at + 0x120, L"Title"); Wide(at + 0x150, L"Note"); Narrow(at + 0x170, "Note8"); Narrow(at + 0x180, "NoteA");
    Name(at + 0x240, "Tag", 3); Bound(at + 0x248, kHero, kHeroSerial, "OnHit"); B(at)[0x258] = 0xAA; B(at)[0x25A] = 0xBB;
    Put(at + 0x260, g_hero); Weak(at + 0x268, kHero, kHeroSerial); Put(at + 0x270, 42);
}

static void Structs() {
    blk("STRUCT: a struct on its own, and arrays of them");
    auto point = [](uintptr_t at) { Put(at, 1.5f); Put(at + 4, -2.0f); Put(at + 8, 90.0f); };
    Row("struct", FU, [&] { return One("StructProperty", 12, point, Vec()); });
    for (int limit : { -1, 0, 1, 3, 6, 7 })
        Row("struct.preview." + std::to_string(limit), FU, [&] { g_preview = limit; return One("StructProperty", 12, point, Vec()); });
    Row("struct.no-size", FU, [&] { return One("StructProperty", 0, point, Vec()); });
    Row("struct.none", FU, [&] { return One("StructProperty", 12, point); });
    Row("struct.not-a-struct", FU, [&] { return One("StructProperty", 12, point, g_hero); });
    Row("struct.fieldless", FU, [&] { return One("StructProperty", 12, point, Struct("Bare", 12, 4, {})); });
    Row("struct.gone", FU, [&] { return Gone("StructProperty", 12, Vec()); });
    Row("struct.half-gone", FU, [&] { return Gone("StructProperty", 12, Vec(), 0, 8); });
    for (int moved : { -16, -8, -4, 4, 8, 16 }) {
        Row("struct.moved." + std::to_string(moved), FU, [&] {
            const uintptr_t p = Prop("StructProperty", "It", kAt, 12);
            Put(p + Base() + moved, Vec());
            return OneProp(p, 12, point);
        });
    }
    Row("struct.kit", FU, [] { g_preview = 6; return One("StructProperty", 0x278, KitValues, Struct("Kit", 0x278, 8, KitFields())); });
    Row("struct.names-and-pointers", FU, [] { g_preview = 6; return One("StructProperty", 0x38, [](uintptr_t at) { Name(at, "Tag", 3); Put(at + 0x10, g_hero); Put(at + 0x20, g_heroClass); Put(at + 0x28, g_noName); },
        Struct("Links", 0x38, 8, { Prop("NameProperty", "Tag", 0, 8), Prop("NameProperty", "NoTag", 8, 8), Prop("ObjectProperty", "Owner", 0x10, 8), Prop("ObjectProperty", "Nobody", 0x18, 8),
                                   Prop("ClassProperty", "Kind", 0x20, 8), Prop("ObjectProperty", "NoName", 0x28, 8), Prop("IntProperty", "Outside", 0x38, 4) })); });
    Row("struct.1024", FU, [] { return One("StructProperty", 1024, [](uintptr_t at) { Put(at + 1020, 7); }, Struct("Big", 1024, 4, { Prop("IntProperty", "Last", 1020, 4) })); });
    Row("struct.1025", FU, [] { return One("StructProperty", 1028, [](uintptr_t at) { Put(at + 1020, 7); }, Struct("Big", 1028, 4, { Prop("IntProperty", "Last", 1020, 4) })); });

    Row("array.struct", FU, [&] { return Arr("StructProperty", 12, 2, [&](uintptr_t d) { point(d + 12); }, Vec()); });
    Row("array.struct.size-from-struct", FU, [&] { return Arr("StructProperty", 0, 2, [&](uintptr_t d) { point(d + 12); }, Vec(), 0, 12); });
    Row("array.struct.kit", FU, [] { return Arr("StructProperty", 0x278, 1, KitValues, Struct("Kit", 0x278, 8, KitFields())); });
    Row("array.struct.fieldless", FU, [] { return Arr("StructProperty", 12, 2, {}, Struct("Bare", 12, 4, {})); });
    Row("array.struct.none", FU, [] { return Arr("StructProperty", 12, 2, {}); });
    Row("array.struct.gone", FU, [] { return ArrGone("StructProperty", 12, 3, 16, Vec()); });
    Row("array.struct.wide", FU, [] { return Arr("StructProperty", 2048, 2, [](uintptr_t d) { Put(d + 2048, 5); Put(d + 2048 + 2040, 6); },
        Struct("Big", 2048, 4, { Prop("IntProperty", "First", 0, 4), Prop("IntProperty", "Last", 2040, 4) })); });
}

// ── maps and sets ─────────────────────────────────────────────────────────────────────────────────────────────

static std::string MapOf(uintptr_t key, uintptr_t value, int slots, int stride, const std::function<void(uintptr_t)>& fill, const std::vector<int>& free = {}) {
    const uintptr_t data = Data(static_cast<size_t>(slots) * stride + 64);
    if (fill) fill(data);
    return One("MapProperty", 0x50, [&](uintptr_t at) { Sparse(at, data, slots, free); }, key, value);
}
static std::string SetOf(uintptr_t elem, int slots, int stride, const std::function<void(uintptr_t)>& fill, const std::vector<int>& free = {}) {
    const uintptr_t data = Data(static_cast<size_t>(slots) * stride + 64);
    if (fill) fill(data);
    return One("SetProperty", 0x50, [&](uintptr_t at) { Sparse(at, data, slots, free); }, elem);
}

static void Containers() {
    blk("MAP and SET");
    Row("map.int-float", FU, [] { return MapOf(Prop("IntProperty", "K", 0, 4), Prop("FloatProperty", "V", 0, 4), 3, 16, [](uintptr_t d) { Put(d, 5); Put(d + 4, 1.5f); Put(d + 32, 6); Put(d + 36, 2.5f); }, { 1 }); });
    Row("map.empty", FU, [] { return One("MapProperty", 0x50, {}, Prop("IntProperty", "K", 0, 4), Prop("FloatProperty", "V", 0, 4)); });
    Row("map.gone", FU, [] { return Gone("MapProperty", 0x50, Prop("IntProperty", "K", 0, 4), Prop("FloatProperty", "V", 0, 4)); });
    Row("map.half-gone", FU, [] { return Gone("MapProperty", 0x50, Prop("IntProperty", "K", 0, 4), Prop("FloatProperty", "V", 0, 4), 0x20); });
    Row("map.nonsense", FU, [] { return One("MapProperty", 0x50, [](uintptr_t at) { Head(at, Data(8), 9, 3); }, Prop("IntProperty", "K", 0, 4), Prop("FloatProperty", "V", 0, 4)); });
    Row("map.no-key", FU, [] { return MapOf(0, Prop("FloatProperty", "V", 0, 4), 1, 16, {}); });
    Row("map.no-value", FU, [] { return MapOf(Prop("IntProperty", "K", 0, 4), 0, 1, 16, {}); });
    Row("map.elements-gone", FU, [] {
        const uintptr_t k = Prop("IntProperty", "K", 0, 4), v = Prop("FloatProperty", "V", 0, 4), d = Edge(0, 20, "gone");
        Put(d, 5);
        return One("MapProperty", 0x50, [&](uintptr_t at) { Sparse(at, d, 3); }, k, v); });
    Row("map.cut-short", FU, [] { g_limit = 2; return MapOf(Prop("IntProperty", "K", 0, 4), Prop("IntProperty", "V", 0, 4), 5, 16, [](uintptr_t d) { for (int i = 0; i < 5; ++i) Put(d + 16 * static_cast<uintptr_t>(i), i); }, { 0 }); });
    Row("map.many", FU, [] { g_limit = 500; return MapOf(Prop("IntProperty", "K", 0, 4), Prop("IntProperty", "V", 0, 4), 200, 16, [](uintptr_t d) { for (int i = 0; i < 200; ++i) Put(d + 16 * static_cast<uintptr_t>(i), i); }, { 3, 150, 199 }); });
    Row("map.name-object", FU, [] { return MapOf(Prop("NameProperty", "K", 0, 8), Prop("ObjectProperty", "V", 0, 8), 3, 24, [](uintptr_t d) { Name(d, "A"); Put(d + 8, g_hero); Name(d + 24, "B"); Name(d + 48, "C"); Put(d + 56, g_noName); }); });
    Row("map.object-int64", FU, [] { return MapOf(Prop("ObjectProperty", "K", 0, 8), Prop("Int64Property", "V", 0, 8), 2, 24, [](uintptr_t d) { Put(d, g_hero); Put(d + 8, int64_t(-2)); Put(d + 24, uintptr_t(0)); }); });
    Row("map.int-object", FU, [] { return MapOf(Prop("IntProperty", "K", 0, 4), Prop("ClassProperty", "V", 0, 8), 1, 24, [](uintptr_t d) { Put(d, 5); Put(d + 8, g_heroClass); }); });
    Row("map.string-text", FU, [] { return MapOf(Prop("StrProperty", "K", 0, 16), Prop("TextProperty", "V", 0, 0x18), 2, 48, [](uintptr_t d) { Wide(d, L"key"); Text(d + 16, L"value"); }); });
    Row("map.utf8-ansi", FU, [] { return MapOf(Prop("Utf8StrProperty", "K", 0, 16), Prop("AnsiStrProperty", "V", 0, 16), 2, 40, [](uintptr_t d) { Narrow(d, "key"); Narrow(d + 16, "value"); }); });
    Row("map.enum-enum", FU, [] { const uintptr_t e = Color(); return MapOf(Prop("EnumProperty", "K", 0, 1, Prop("ByteProperty", "U", 0, 1), e), Prop("ByteProperty", "V", 0, 1, e), 2, 12, [](uintptr_t d) { B(d)[0] = 1; B(d)[1] = 255; B(d)[12] = 9; B(d)[13] = 8; }); });
    Row("map.weak-weak", FU, [] { return MapOf(Prop("WeakObjectProperty", "K", 0, 8), Prop("WeakObjectProperty", "V", 0, 8), 2, 24, [](uintptr_t d) { Weak(d, kHero, kHeroSerial); Weak(d + 8, kDying, kDyingSerial); Weak(d + 24, kHero, 71); }); });
    Row("map.soft-soft", FU, [] { return MapOf(Prop("SoftObjectProperty", "K", 0, 0x28), Prop("SoftClassProperty", "V", 0, 0x28), 2, 0x58, [](uintptr_t d) {
        const uintptr_t p = DynOff::bUseFProperty ? 8u : 0x10u; Name(d + p, "/Game/Map"); Name(d + 0x28 + p, "/Game/Kind"); }); });
    Row("map.interface-lazy", FU, [] { return MapOf(Prop("InterfaceProperty", "K", 0, 16), Prop("LazyObjectProperty", "V", 0, DynOff::bUseFProperty ? 0x18 : 0x1C), 2, 56, [](uintptr_t d) { Put(d, g_hero); Weak(d + 16, kHero, kHeroSerial); }); });
    Row("map.bool-double", FU, [] { return MapOf(Prop("BoolProperty", "K", 0, 1), Prop("DoubleProperty", "V", 0, 8), 2, 24, [](uintptr_t d) { B(d)[0] = 1; Put(d + 8, 2.5); }); });
    Row("map.struct-struct", FU, [] {
        const uintptr_t v = Vec();
        return MapOf(Prop("StructProperty", "K", 0, 12, v), Prop("StructProperty", "V", 0, 12, v), 2, 32, [](uintptr_t d) { Put(d, 1.0f); Put(d + 12, 2.0f); }); });
    Row("map.int-struct16", FU, [] {
        const uintptr_t q = Struct("Quat", 32, 16, { Prop("DoubleProperty", "X", 0, 8), Prop("DoubleProperty", "W", 24, 8) });
        return MapOf(Prop("IntProperty", "K", 0, 4), Prop("StructProperty", "V", 0, 32, q), 2, 64, [](uintptr_t d) { Put(d, 1); Put(d + 16, 1.5); Put(d + 40, 2.5); Put(d + 64, 2); Put(d + 80, 3.5); }); });
    Row("map.int-struct-unread", FU, [] { return MapOf(Prop("IntProperty", "K", 0, 4), Prop("StructProperty", "V", 0, 12), 1, 32, {}); });
    Row("map.struct-unread-int", FU, [] { return MapOf(Prop("StructProperty", "K", 0, 12), Prop("IntProperty", "V", 0, 4), 1, 32, {}); });
    Row("map.wrong-sizes", FU, [] { return MapOf(Prop("IntProperty", "K", 0, 0), Prop("ObjectProperty", "V", 0, 524808), 1, 24, [](uintptr_t d) { Put(d, 5); Put(d + 8, g_hero); }); });
    Row("map.no-size", FU, [] { return MapOf(Prop("IntProperty", "K", 0, 4), Prop("OddProperty", "V", 0, 0), 1, 24, {}); });
    Row("map.odd-values", FU, [] { return MapOf(Prop("IntProperty", "K", 0, 4), Prop("OddProperty", "V", 0, 40), 1, 56, [](uintptr_t d) { Put(d, 5); B(d)[8] = 1; B(d)[23] = 2; B(d)[24] = 3; }); });
    Row("map.compact", F, [] { DynOff::bCompactSets = true; return One("MapProperty", 0x20, [](uintptr_t at) { Head(at, Data(64), 3, 4); }, Prop("IntProperty", "K", 0, 4), Prop("FloatProperty", "V", 0, 4)); });
    Row("map.compact.empty", F, [] { DynOff::bCompactSets = true; return One("MapProperty", 0x20, {}, Prop("IntProperty", "K", 0, 4), Prop("FloatProperty", "V", 0, 4)); });
    Row("map.compact.nonsense", F, [] { DynOff::bCompactSets = true; return One("MapProperty", 0x20, [](uintptr_t at) { Head(at, Data(64), 5, 4); }, Prop("IntProperty", "K", 0, 4), Prop("FloatProperty", "V", 0, 4)); });
    Row("map.compact.gone", F, [] { DynOff::bCompactSets = true; return Gone("MapProperty", 0x20, Prop("IntProperty", "K", 0, 4), Prop("FloatProperty", "V", 0, 4)); });

    Row("set.int", FU, [] { return SetOf(Prop("IntProperty", "E", 0, 4), 3, 12, [](uintptr_t d) { Put(d, 5); Put(d + 24, 7); }, { 1 }); });
    Row("set.empty", FU, [] { return One("SetProperty", 0x50, {}, Prop("IntProperty", "E", 0, 4)); });
    Row("set.gone", FU, [] { return Gone("SetProperty", 0x50, Prop("IntProperty", "E", 0, 4)); });
    Row("set.no-elem", FU, [] { return SetOf(0, 2, 16, {}); });
    Row("set.elements-gone", FU, [] {
        const uintptr_t e = Prop("IntProperty", "E", 0, 4), d = Edge(0, 14, "gone");
        Put(d, 5);
        return One("SetProperty", 0x50, [&](uintptr_t at) { Sparse(at, d, 3); }, e); });
    Row("set.cut-short", FU, [] { g_limit = 2; return SetOf(Prop("IntProperty", "E", 0, 4), 5, 12, [](uintptr_t d) { for (int i = 0; i < 5; ++i) Put(d + 12 * static_cast<uintptr_t>(i), i); }); });
    Row("set.name", FU, [] { return SetOf(Prop("NameProperty", "E", 0, 8), 2, 16, [](uintptr_t d) { Name(d, "A", 2); Name(d + 16, "B"); }); });
    Row("set.object", FU, [] { return SetOf(Prop("ObjectProperty", "E", 0, 8), 3, 16, [](uintptr_t d) { Put(d, g_hero); Put(d + 32, g_noName); }); });
    Row("set.string", FU, [] { return SetOf(Prop("StrProperty", "E", 0, 16), 2, 24, [](uintptr_t d) { Wide(d, L"one"); Wide(d + 24, L"two"); }); });
    Row("set.utf8", FU, [] { return SetOf(Prop("Utf8StrProperty", "E", 0, 16), 1, 24, [](uintptr_t d) { Narrow(d, "one"); }); });
    Row("set.enum", FU, [] { const uintptr_t e = Color(); return SetOf(Prop("EnumProperty", "E", 0, 1, Prop("ByteProperty", "U", 0, 1), e), 2, 12, [](uintptr_t d) { B(d)[0] = 1; B(d)[12] = 9; }); });
    Row("set.weak", FU, [] { return SetOf(Prop("WeakObjectProperty", "E", 0, 8), 3, 16, [](uintptr_t d) { Weak(d, kHero, kHeroSerial); Weak(d + 16, kHero, 71); }); });
    Row("set.soft", FU, [] { return SetOf(Prop("SoftObjectProperty", "E", 0, 0x28), 1, 0x30, [](uintptr_t d) { Name(d + (DynOff::bUseFProperty ? 8 : 0x10), "/Game/Map"); }); });
    Row("set.struct", FU, [] { return SetOf(Prop("StructProperty", "E", 0, 12, Vec()), 2, 20, [](uintptr_t d) { Put(d, 1.0f); Put(d + 20, 2.0f); }); });
    // Aligned to 16, so an element with its two hash words ends on a 16-byte boundary.
    Row("set.struct16", FU, [] {
        const uintptr_t q = Struct("Quat", 32, 16, { Prop("DoubleProperty", "X", 0, 8), Prop("DoubleProperty", "W", 24, 8) });
        return SetOf(Prop("StructProperty", "E", 0, 32, q), 2, 48, [](uintptr_t d) { Put(d, 1.5); Put(d + 48, 2.5); Put(d + 72, 3.5); }); });
    Row("set.struct-unread", FU, [] { return SetOf(Prop("StructProperty", "E", 0, 12), 1, 32, {}); });
    Row("set.no-size", FU, [] { return SetOf(Prop("OddProperty", "E", 0, 0), 1, 32, {}); });
    Row("set.odd", FU, [] { return SetOf(Prop("OddProperty", "E", 0, 24), 1, 32, [](uintptr_t d) { B(d)[0] = 1; B(d)[15] = 2; B(d)[16] = 3; }); });
    Row("set.compact", F, [] { DynOff::bCompactSets = true; return One("SetProperty", 0x20, [](uintptr_t at) { Head(at, Data(64), 3, 4); }, Prop("IntProperty", "E", 0, 4)); });
    Row("set.compact.empty", F, [] { DynOff::bCompactSets = true; return One("SetProperty", 0x20, {}, Prop("IntProperty", "E", 0, 4)); });
}

// ── delegates ─────────────────────────────────────────────────────────────────────────────────────────────────

static void Delegates() {
    blk("DELEGATE: single, multicast, sparse");
    Row("delegate", FU, [] { return One("DelegateProperty", 16, [](uintptr_t at) { Bound(at, kHero, kHeroSerial, "OnHit"); }); });
    Row("delegate.unbound", FU, [] { return One("DelegateProperty", 16); });
    Row("delegate.stale", FU, [] { return One("DelegateProperty", 16, [](uintptr_t at) { Bound(at, kHero, 71, "OnHit"); }); });
    Row("delegate.dying", FU, [] { return One("DelegateProperty", 16, [](uintptr_t at) { Bound(at, kDying, kDyingSerial, "OnHit"); }); });
    Row("delegate.checked", FU, [] { return One("DelegateProperty", 24, [](uintptr_t at) { Bound(at + 8, kHero, kHeroSerial, "OnHit"); }); });
    Row("delegate.odd-size", FU, [] { return One("DelegateProperty", 20); });
    Row("delegate.gone", FU, [] { return Gone("DelegateProperty", 16); });
    Row("delegate.half-gone", FU, [] { return Gone("DelegateProperty", 16, 0, 0, 4); });
    Row("delegate.name-gone", FU, [] { return Gone("DelegateProperty", 16, 0, 0, 8); });
    auto listeners = [](uintptr_t at, int n) {
        const uintptr_t l = Data(static_cast<size_t>(n) * 16);
        for (int i = 0; i < n; ++i) Bound(l + 16 * static_cast<uintptr_t>(i), i == 1 ? kDying : kHero, i == 1 ? kDyingSerial : i == 2 ? 71 : kHeroSerial, ("On" + std::to_string(i)).c_str());
        Head(at, l, n, n);
    };
    for (const char* type : { "MulticastDelegateProperty", "MulticastInlineDelegateProperty" }) {
        const std::string t = std::string("multicast.") + type;
        Row(t, FU, [&] { return One(type, 16, [&](uintptr_t at) { listeners(at, 1); }); });
        Row(t + ".3", FU, [&] { return One(type, 16, [&](uintptr_t at) { listeners(at, 3); }); });
        Row(t + ".10", FU, [&] { return One(type, 16, [&](uintptr_t at) { listeners(at, 10); }); });
        Row(t + ".limited", FU, [&] { g_limit = 2; return One(type, 16, [&](uintptr_t at) { listeners(at, 10); }); });
        Row(t + ".empty", FU, [&] { return One(type, 16); });
        Row(t + ".blank", FU, [&] { return One(type, 16, [&](uintptr_t at) { Head(at, Data(32), 2, 2); }); });
        Row(t + ".no-data", FU, [&] { return One(type, 16, [&](uintptr_t at) { Head(at, 0, 2, 2); }); });
        Row(t + ".nonsense", FU, [&] { return One(type, 16, [&](uintptr_t at) { Head(at, Data(16), 5000000, 5000000); }); });
        Row(t + ".negative", FU, [&] { return One(type, 16, [&](uintptr_t at) { Head(at, Data(16), -1, 0); }); });
        Row(t + ".checked", FU, [&] { return One(type, 24, [&](uintptr_t at) { listeners(at + 8, 2); }); });
        Row(t + ".odd-size", FU, [&] { return One(type, 20); });
        Row(t + ".gone", FU, [&] { return Gone(type, 16); });
        Row(t + ".list-gone", FU, [&] { return One(type, 16, [&](uintptr_t at) { Head(at, Edge(0, 16, "gone"), 3, 3); }); });
    }
    Row("multicast.sparse.unbound", FU, [] { return One("MulticastSparseDelegateProperty", 1); });
    Row("multicast.sparse.bound", FU, [] { return One("MulticastSparseDelegateProperty", 1, [](uintptr_t at) { B(at)[0] = 1; }); });
    Row("multicast.sparse.gone", FU, [] { return Gone("MulticastSparseDelegateProperty", 1); });
}

// ── optionals ─────────────────────────────────────────────────────────────────────────────────────────────────

static void Optionals() {
    blk("OPTIONAL: every wrapped type, with a flag behind it or none");
    struct Case { const char* name; int size, flag; std::function<uintptr_t()> inner; Fill value; };
    const std::vector<Case> cases = {
        { "int", 8, 4, [] { return Prop("IntProperty", "V", 0, 4); }, [](uintptr_t at) { Put(at, -9); } },
        { "byte", 2, 1, [] { return Prop("ByteProperty", "V", 0, 1); }, [](uintptr_t at) { B(at)[0] = 200; } },
        { "bool", 2, 1, [] { return Prop("BoolProperty", "V", 0, 1); }, [](uintptr_t at) { B(at)[0] = 1; } },
        { "double", 16, 8, [] { return Prop("DoubleProperty", "V", 0, 8); }, [](uintptr_t at) { Put(at, 2.5); } },
        { "enum", 2, 1, [] { const uintptr_t e = Color(); return Prop("EnumProperty", "V", 0, 1, Prop("ByteProperty", "U", 0, 1), e); }, [](uintptr_t at) { B(at)[0] = 1; } },
        { "enum.unknown", 2, 1, [] { const uintptr_t e = Color(); return Prop("EnumProperty", "V", 0, 1, Prop("ByteProperty", "U", 0, 1), e); }, [](uintptr_t at) { B(at)[0] = 9; } },
        { "byte-enum", 2, 1, [] { return Prop("ByteProperty", "V", 0, 1, Color()); }, [](uintptr_t at) { B(at)[0] = 255; } },
        { "name", 12, 8, [] { return Prop("NameProperty", "V", 0, 8); }, [](uintptr_t at) { Name(at, "Sword", 2); } },
        { "string", 24, 16, [] { return Prop("StrProperty", "V", 0, 16); }, [](uintptr_t at) { Wide(at, L"hello"); } },
        { "utf8", 24, 16, [] { return Prop("Utf8StrProperty", "V", 0, 16); }, [](uintptr_t at) { Narrow(at, "hello"); } },
        { "text", 0x18, 0x10, [] { return Prop("TextProperty", "V", 0, 0x10); }, [](uintptr_t at) { Text(at, L"hello"); } },
        { "object", 16, 8, [] { return Prop("ObjectProperty", "V", 0, 8); }, [](uintptr_t at) { Put(at, g_hero); } },
        { "object.no-name", 16, 8, [] { return Prop("ObjectProperty", "V", 0, 8); }, [](uintptr_t at) { Put(at, g_noName); } },
        { "class", 16, 8, [] { return Prop("ClassProperty", "V", 0, 8); }, [](uintptr_t at) { Put(at, g_heroClass); } },
        { "interface", 24, 16, [] { return Prop("InterfaceProperty", "V", 0, 16); }, [](uintptr_t at) { Put(at, g_hero); } },
        { "weak", 12, 8, [] { return Prop("WeakObjectProperty", "V", 0, 8); }, [](uintptr_t at) { Weak(at, kHero, kHeroSerial); } },
        { "weak.dying", 12, 8, [] { return Prop("WeakObjectProperty", "V", 0, 8); }, [](uintptr_t at) { Weak(at, kDying, kDyingSerial); } },
        { "weak.stale", 12, 8, [] { return Prop("WeakObjectProperty", "V", 0, 8); }, [](uintptr_t at) { Weak(at, kHero, 71); } },
        { "soft", 0x30, 0x28, [] { return Prop("SoftObjectProperty", "V", 0, 0x28); }, [](uintptr_t at) { Name(at + 8, "/Game/Map"); } },
        { "soft-class", 0x30, 0x28, [] { return Prop("SoftClassProperty", "V", 0, 0x28); }, [](uintptr_t at) { Weak(at, kHero, kHeroSerial); } },
        { "lazy", 0x1C, 0x18, [] { return Prop("LazyObjectProperty", "V", 0, 0x18); }, [](uintptr_t at) { Guid(at + 8, 1, 2, 3, 4); } },
        { "struct", 16, 12, [] { return Prop("StructProperty", "V", 0, 12, Vec()); }, [](uintptr_t at) { Put(at, 1.5f); Put(at + 8, 2.5f); } },
        { "struct.none", 16, 12, [] { return Prop("StructProperty", "V", 0, 12); }, [](uintptr_t at) { Put(at, 1.5f); } },
        { "struct.not-a-struct", 16, 12, [] { return Prop("StructProperty", "V", 0, 12, g_hero); }, [](uintptr_t at) { Put(at, 1.5f); } },
        { "array", 24, 16, [] { return Prop("ArrayProperty", "V", 0, 16, Prop("IntProperty", "E", 0, 4)); }, [](uintptr_t at) { Head(at, Data(16), 3, 4); } },
        { "map", 0x58, 0x50, [] { return Prop("MapProperty", "V", 0, 0x50, Prop("IntProperty", "K", 0, 4), Prop("IntProperty", "W", 0, 4)); }, [](uintptr_t at) { Sparse(at, Data(64), 2); } },
        { "delegate", 20, 16, [] { return Prop("DelegateProperty", "V", 0, 16); }, [](uintptr_t at) { Bound(at, kHero, kHeroSerial, "OnHit"); } },
        { "odd", 12, 8, [] { return Prop("OddProperty", "V", 0, 8); }, [](uintptr_t at) { Put(at, uint64_t(0x1122334455667788)); } },
    };
    for (const Case& c : cases) {
        const std::string t = std::string("optional.") + c.name;
        Row(t + ".set", F, [&] { return One("OptionalProperty", c.size, [&](uintptr_t at) { c.value(at); B(at)[c.flag] = 1; }, c.inner()); });
        Row(t + ".unset", F, [&] { return One("OptionalProperty", c.size, [&](uintptr_t at) { c.value(at); }, c.inner()); });
        Row(t + ".blank", F, [&] { return One("OptionalProperty", c.size, [&](uintptr_t at) { B(at)[c.flag] = 1; }, c.inner()); });
        Row(t + ".intrusive", F, [&] { return One("OptionalProperty", c.flag, c.value, c.inner()); });
        Row(t + ".intrusive.blank", F, [&] { return One("OptionalProperty", c.flag, {}, c.inner()); });
        Row(t + ".gone", F, [&] { return Gone("OptionalProperty", c.size, c.inner()); });
    }
    Row("optional.string.intrusive.unset", F, [] { return One("OptionalProperty", 16, [](uintptr_t at) { Head(at, 0, 0, -1); }, Prop("StrProperty", "V", 0, 16)); });
    Row("optional.name.intrusive.unset", F, [] { return One("OptionalProperty", 8, [](uintptr_t at) { Put(at, ~uint64_t(0)); }, Prop("NameProperty", "V", 0, 8)); });
    Row("optional.odd-size", F, [] { return One("OptionalProperty", 40, [](uintptr_t at) { Put(at, 5); }, Prop("IntProperty", "V", 0, 4)); });
    Row("optional.no-size", F, [] { return One("OptionalProperty", 0, [](uintptr_t at) { Put(at, 5); }, Prop("IntProperty", "V", 0, 4)); });
    Row("optional.no-inner", F, [] { return One("OptionalProperty", 8, [](uintptr_t at) { Put(at, 5); }); });
    Row("optional.big-struct", F, [] { return One("OptionalProperty", 0x140, [](uintptr_t at) { B(at)[0xFF] = 1; B(at)[0x100] = 2; B(at)[0x138] = 1; },
        Prop("StructProperty", "V", 0, 0x138, Struct("Wide", 0x138, 8, { Prop("Int64Property", "First", 0, 8) }))); });
    for (int moved : { -8, 8 })
        Row("optional.struct.moved." + std::to_string(moved), F, [&] {
            const uintptr_t v = Prop("StructProperty", "V", 0, 12);
            Put(v + Base() + moved, Vec());
            return One("OptionalProperty", 16, [](uintptr_t at) { Put(at, 1.5f); B(at)[12] = 1; }, v);
        });
    Row("optional.struct.beyond-object", F, [] {   // a named object that is no struct, then the struct
        const uintptr_t v = Prop("StructProperty", "V", 0, 12, g_hero, Vec());
        return One("OptionalProperty", 16, [](uintptr_t at) { Put(at, 1.5f); B(at)[12] = 1; }, v);
    });
    Row("struct.beyond-object", FU, [] { return One("StructProperty", 12, [](uintptr_t at) { Put(at, 1.5f); }, g_hero, Vec()); });
}

struct Block { const char* name; void (*run)(); };
static const Block kBlocks[] = {
    { "scalars", Scalars }, { "refs", Refs }, { "strings", Strings }, { "arrays", Arrays }, { "structs", Structs }, { "containers", Containers },
    { "delegates", Delegates }, { "optionals", Optionals },
};

int main(int argc, char** argv) {
    printf("ubel_walk_test\n\n");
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
    g_arena = static_cast<uint8_t*>(VirtualAlloc(nullptr, kArena, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
    if (!g_arena) { printf("fixture: no memory\n"); return 2; }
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

    const std::string want = argc > 1 ? argv[1] : "";
    for (const Block& b : kBlocks)
        if (want.empty() || want == b.name) b.run();
    WriteRows();
    printf("\n%d checks, %d failure(s)\n", g_pass + g_fail, g_fail);
    return g_fail == 0 ? 0 : 1;
}
