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
#include "../src/Himmel.h"
#include "ubel_walk_rows.h"
static constexpr const char* kRowsVariable = "UBEL_WALK_ROWS";
static constexpr const char* kRowsWriter = "ubel_walk_test.cpp";
#include "reflection_world.h"

using namespace Ubel;

// ── what a walk published, as text ────────────────────────────────────────────────────────────────────────────

static std::string Elements(const std::vector<LiveFieldValue::ArrayElement>& list) {
    std::string out;
    Each(out, "el", list, [](Line& l, const LiveFieldValue::ArrayElement& e) {
        l.s += "[" + std::to_string(e.index) + "]";
        l.Str("value", e.value); l.Str("hex", e.hex); l.Str("enum", e.enumName); l.Int("raw", e.rawIntValue);
        l.Ptr("ptr", e.ptrAddr); l.Str("ptrName", e.ptrName); l.Str("ptrClass", e.ptrClassName);
        for (const auto& f : e.structFields) {
            l.s += "\n      ." + f.name + ":" + f.typeName + "@" + std::to_string(f.offset) + "/" + std::to_string(f.size);
            l.Str("value", f.value); l.Ptr("ptr", f.ptrAddr); l.Str("ptrName", f.ptrName); l.Str("ptrClass", f.ptrClassName); l.Ptr("ptrClassAt", f.ptrClassAddr); l.Ptr("enumAt", f.enumAddr);
        }
    });
    return out;
}
static std::string Fields(const std::vector<LiveFieldValue>& list);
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
    l.Int("of", f.fixedCount, 1);
    if (!f.fixedElements.empty()) l.s += "\n  {\n" + Fields(f.fixedElements) + "\n  }";
    Each(l.s, "entry", f.enumEntries, [](Line& e, const LiveFieldValue::EnumEntry& v) { e.s += " " + v.name + "=" + std::to_string(v.value); });
    Each(l.s, "elemEntry", f.arrayEnumEntries, [](Line& e, const LiveFieldValue::EnumEntry& v) { e.s += " " + v.name + "=" + std::to_string(v.value); });
    for (const auto& table : f.memberEnums) {
        l.s += "\n    memberEnum"; l.Ptr("at", table.addr);
        for (const auto& v : table.entries) l.s += " " + v.name + "=" + std::to_string(v.value);
    }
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

// ── the common shapes of a case ───────────────────────────────────────────────────────────────────────────────

constexpr int kAt = 0x30;   // where the one field is
// In the last 64 KB a user process may name, which Windows never gives out: whatever else is mapped, a sanitizer's shadow
// included, nothing is there.
constexpr uintptr_t kNowhere = 0x7FFFFFFF1230ull;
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
    // An unsigned underlying type: the width alone reads its upper half as negative, which names nothing.
    const auto high = [] { return Enum("EHigh", { { "EHigh::Low", -2 }, { "EHigh::Max", 65535 }, { "EHigh::All", 4294967295 } }); };
    Row("enum.2.max", FU, [&] { const uintptr_t e = high(); return One("EnumProperty", 2, [](uintptr_t at) { Put(at, uint16_t(65535)); }, Prop("UInt16Property", "Under", 0, 2), e); });
    Row("enum.2.negative", FU, [&] { const uintptr_t e = high(); return One("EnumProperty", 2, [](uintptr_t at) { Put(at, int16_t(-2)); }, Prop("Int16Property", "Under", 0, 2), e); });
    Row("enum.4.max", FU, [&] { const uintptr_t e = high(); return One("EnumProperty", 4, [](uintptr_t at) { Put(at, uint32_t(4294967295)); }, Prop("UInt32Property", "Under", 0, 4), e); });
    Row("enum.4.unknown", FU, [&] { const uintptr_t e = high(); return One("EnumProperty", 4, [](uintptr_t at) { Put(at, int32_t(-7)); }, Prop("IntProperty", "Under", 0, 4), e); });
    Row("enum.2.unknown.unsigned", FU, [&] { const uintptr_t e = high(); return One("EnumProperty", 2, [](uintptr_t at) { Put(at, uint16_t(0x8001)); }, Prop("UInt16Property", "Under", 0, 2), e); });
    Row("enum.4.unknown.unsigned", FU, [&] { const uintptr_t e = high(); return One("EnumProperty", 4, [](uintptr_t at) { Put(at, uint32_t(0x80000001)); }, Prop("UInt32Property", "Under", 0, 4), e); });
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
            Row(t + ".wild", FU, [&] { return One(type, size, [](uintptr_t at) { Put(at, kNowhere); }); });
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
    Row("array.enum.wide", FU, [] { const uintptr_t e = Enum("EHigh", { { "EHigh::Max", 65535 } }); return Arr("EnumProperty", 2, 2, [](uintptr_t d) { Put(d, uint16_t(65535)); Put(d + 2, uint16_t(0x8001)); }, Prop("UInt16Property", "Under", 0, 2), e); });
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
    Row("array.fieldpath.no-path", FU, [&] { return Arr("FieldPathProperty", 32, 3, [&](uintptr_t d) {
        Head(d + 16, Data(16), Grimoire::SANITY_MAX_CONTAINER_NUM + 1, Grimoire::SANITY_MAX_CONTAINER_NUM + 1);   // no count
        Head(d + 48, Edge(0, 4, "gone"), 1, 1);
        const uintptr_t half = Edge(0, 12, "half"); Name(half, "Health"); Head(d + 80, half, 2, 2); }); });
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
    // An element whose size is not there has its struct's, if that is a size.
    for (int32_t n : { 12, 65536, 65537, 0, -4 })
        Row("set.struct-no-size." + std::to_string(n), FU, [n] {
            return SetOf(Prop("StructProperty", "E", 0, 0, Struct("Vector", n, 4, { Prop("FloatProperty", "X", 0, 4) })), 2, 20, [](uintptr_t d) { Put(d, 1.0f); Put(d + 20, 2.0f); }); });
    Row("set.struct-no-size.gone", FU, [] {
        const uintptr_t s = Edge(static_cast<size_t>(DynOff::USTRUCT_PROPSSIZE), 2, "gone") - static_cast<uintptr_t>(DynOff::USTRUCT_PROPSSIZE);
        return SetOf(Prop("StructProperty", "E", 0, 0, s), 2, 20, {}); });
    Row("set.no-size", FU, [] { return SetOf(Prop("OddProperty", "E", 0, 0), 1, 32, {}); });
    Row("set.odd", FU, [] { return SetOf(Prop("OddProperty", "E", 0, 24), 1, 32, [](uintptr_t d) { B(d)[0] = 1; B(d)[15] = 2; B(d)[16] = 3; }); });
    Row("set.compact", F, [] { DynOff::bCompactSets = true; return One("SetProperty", 0x20, [](uintptr_t at) { Head(at, Data(64), 3, 4); }, Prop("IntProperty", "E", 0, 4)); });
    Row("set.compact.empty", F, [] { DynOff::bCompactSets = true; return One("SetProperty", 0x20, {}, Prop("IntProperty", "E", 0, 4)); });
}

// ── delegates ─────────────────────────────────────────────────────────────────────────────────────────────────

// The engine's one map of every bound sparse delegate, object -> { delegate name -> its listeners }, and the code of
// this image that leads to it. It is looked for once in a run, and is empty then.
#pragma section(".fxcode", read, execute)
// Outside ASan: a scan reads the whole section, and the bytes ASan would forbid after the array are in it.
__declspec(no_sanitize_address) __declspec(allocate(".fxcode")) static uint8_t kCode[0x100] = { 0xCC };
alignas(16) static uint8_t g_sparse[0x50] = { 0 };
static void PlantSparse() {
    const AobSignature& sig = Sig::SPARSE_PATTERNS[0];
    uint8_t* const code = kCode + 0x40;
    DWORD old = 0;
    if (!VirtualProtect(code, 0x80, PAGE_EXECUTE_READWRITE, &old)) return;
    size_t n = 0;
    for (const char* p = sig.pattern; *p; ) {
        if (*p == ' ') { ++p; continue; }
        code[n++] = *p == '?' ? 0 : static_cast<uint8_t>(strtoul(std::string(p, 2).c_str(), nullptr, 16));
        while (*p && *p != ' ') ++p;
    }
    const int32_t disp = static_cast<int32_t>(reinterpret_cast<intptr_t>(g_sparse) - reinterpret_cast<intptr_t>(code + 7));
    memcpy(code + 3, &disp, 4);
}
// The delegate "It" of `owner`, with `listeners` of them; `pad`: what a checked build has ahead of the list.
struct SparseKit { int listeners = 1, pad = 0; int32_t num = -1; bool listGone = false, noList = false; const char* field = "It"; int32_t number = 0; bool otherOwner = false; int32_t entries = 1; };
static void SparseMap(uintptr_t owner, const SparseKit& k) {
    const uintptr_t map = reinterpret_cast<uintptr_t>(g_sparse), slot = static_cast<uintptr_t>(DynOff::FNameSlotIn8Aligned());
    const uintptr_t outer = Data(0x60 * 3), inner = Data((slot + 0x18) * 3), call = Data(0x20), one = 8 + static_cast<uintptr_t>(DynOff::SizeofFName());
    // The first entry of each map is free, though what it held is still there.
    Put(outer, owner); Put(outer + 0x60, k.otherOwner ? g_dying : g_hero); Put(outer + 0xC0, k.otherOwner ? g_hero : owner);
    Sparse(map, outer, k.entries ? 3 : 0, { 0 });
    if (k.entries > 0) Sparse(outer + 0xC8, inner, 3, { 0 });
    const auto entry = [&](int i, const char* name, int32_t number) { const uintptr_t at = inner + static_cast<uintptr_t>(i) * (slot + 0x18); Name(at, name, number); return at + slot; };
    Put(entry(0, k.field, k.number), g_hero);
    Put(entry(1, "Other", 0), g_hero);
    Put(entry(2, k.field, k.number), k.noList ? 0 : call);
    const uintptr_t list = k.listGone ? Edge(0, one, "gone") : Data(static_cast<size_t>(k.listeners) * one + 8);
    for (int i = 0; i < (k.listGone ? 1 : k.listeners); ++i)
        Bound(list + static_cast<uintptr_t>(i) * one, i == 1 ? kDying : i == 3 ? kNoName : kHero, i == 1 ? kDyingSerial : i == 2 ? 71 : i == 3 ? kNoNameSerial : kHeroSerial, ("On" + std::to_string(i)).c_str());
    const int32_t num = k.num < 0 ? k.listeners : k.num;
    Head(call + static_cast<uintptr_t>(k.pad), list, num, num);
}
static std::string SparseOne(const SparseKit& k) {
    const std::string s = One("MulticastSparseDelegateProperty", 1, [&](uintptr_t at) { B(at)[0] = 1; SparseMap(at - kAt, k); });
    memset(g_sparse, 0, sizeof g_sparse);
    return s;
}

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
    // The search for the map stopped half way: this time there is none, and the next time looks again.
    Tot::RequestPerCommand();
    Row("multicast.sparse.bound", FU, [] { return One("MulticastSparseDelegateProperty", 1, [](uintptr_t at) { B(at)[0] = 1; }); });
    Tot::ResetPerCommand();
    PlantSparse();
    check("multicast.sparse: the map is found", Genau::FindSparseDelegateStorage() == reinterpret_cast<uintptr_t>(g_sparse));
    const auto sparse = [](const char* label, const SparseKit& k) { Row(std::string("multicast.sparse.") + label, FU, [&] { return SparseOne(k); }); };
    sparse("1", {});
    { SparseKit k; k.listeners = 5; sparse("5", k); }
    { SparseKit k; k.listeners = 10; sparse("10", k); }
    { SparseKit k; k.listeners = 9; k.pad = 8; sparse("checked", k); }
    Row("multicast.sparse.limited", FU, [] { g_limit = 2; SparseKit k; k.listeners = 5; return SparseOne(k); });
    Row("multicast.sparse.limit.0", FU, [] { g_limit = 0; SparseKit k; k.listeners = 2; return SparseOne(k); });
    { SparseKit k; k.num = 0; sparse("no-listeners", k); }
    { SparseKit k; k.num = Aura::kMaxPlausibleInvocationListNum + 1; sparse("nonsense", k); }
    { SparseKit k; k.listeners = 3; k.listGone = true; sparse("list-half-gone", k); }
    { SparseKit k; k.noList = true; sparse("no-list", k); }
    { SparseKit k; k.field = "Else"; sparse("other-name", k); }
    { SparseKit k; k.number = 3; sparse("other-number", k); }
    { SparseKit k; k.otherOwner = true; sparse("other-owner", k); }
    { SparseKit k; k.entries = 0; sparse("empty-map", k); }
    Row("multicast.sparse.twelve", F, [] { DynOff::bCasePreservingName = true; SparseKit k; k.listeners = 2; return SparseOne(k); });
    Row("multicast.sparse.compact", F, [] { DynOff::bCompactSets = true; return SparseOne({}); });
    Row("multicast.sparse.keys-no-objects", FU, [] {
        const std::string s = One("MulticastSparseDelegateProperty", 1, [](uintptr_t at) {
            B(at)[0] = 1;
            const uintptr_t outer = Data(0x60 * 2);
            Put(outer, uint64_t(0x0000000500000003)); Put(outer + 0x60, uint64_t(0x0000000600000008));
            Sparse(reinterpret_cast<uintptr_t>(g_sparse), outer, 2); });
        memset(g_sparse, 0, sizeof g_sparse);
        return s; });
    Row("multicast.sparse.gone", FU, [] { return Gone("MulticastSparseDelegateProperty", 1); });

    // Who points to an object, when only a sparse delegate's list says so.
    const auto held = [](uintptr_t target, int32_t most = 100) {
        Aura::ContainerScanStats st;
        const auto r = Aura::FindReferencesToUObject(target, most, &st);
        std::string s = std::to_string(r.size()) + (st.sparseSkipped ? ", not read" : "") + (st.sparseUnlocated ? ", " + std::to_string(st.sparseUnlocated) + " without a list" : "") + (st.capHit ? ", at the limit" : "") + (st.deadlineHit ? ", cut short" : "");
        for (const auto& m : r) s += "\n    " + m.ownerName + "#" + std::to_string(m.ownerIndex) + " " + m.ownerClassName + "." + m.fieldName + "[" + std::to_string(m.elementIndex) + "]@" + std::to_string(m.fieldOffset) + ":" + m.fieldType;
        return s;
    };
    const auto refs = [&](const char* label, int worlds, const SparseKit& k, uintptr_t target = 0, int32_t most = 100, const std::function<void()>& also = {}) {
        Row(std::string("sparse.refs.") + label, worlds, [&] {
            const uintptr_t owner = Obj(Class("BP_Bell_C", 0x40), "Bell");
            Put(owner + Grimoire::OFF_UOBJECT_INDEX, int32_t{ 12 });
            SparseMap(owner, k);
            if (also) also();
            const std::string s = held(target ? target : g_hero, most);
            memset(g_sparse, 0, sizeof g_sparse);
            return s;
        });
    };
    { SparseKit k; k.listeners = 5; refs("5", FU, k); refs("5.at-most-2", FU, k, 0, 2); refs("5.at-most-3", FU, k, 0, 3); refs("5.dying", FU, k, g_dying); refs("5.nobody", FU, k, g_heroClass); }
    { SparseKit k; k.listeners = 9; k.pad = 8; refs("checked", FU, k); }
    { SparseKit k; k.num = 0; refs("no-listeners", FU, k); }
    { SparseKit k; k.num = Aura::kMaxPlausibleInvocationListNum + 1; refs("nonsense", FU, k); }
    { SparseKit k; k.listeners = 3; k.listGone = true; refs("list-half-gone", FU, k); }
    { SparseKit k; k.noList = true; refs("no-list", FU, k); }
    { SparseKit k; k.entries = 0; refs("empty-map", FU, k); }
    { SparseKit k; refs("names-gone", FU, k, 0, 100, [] { Put(Get(reinterpret_cast<uintptr_t>(g_sparse)) + 0xC8, Edge(0, 0, "names gone")); }); }
    { SparseKit k; refs("names-nonsense", FU, k, 0, 100, [] { Put(Get(reinterpret_cast<uintptr_t>(g_sparse)) + 0xC8 + 8, int32_t{ -1 }); }); }
    { SparseKit k; k.number = 3; refs("numbered", FU, k); }
    { SparseKit k; k.otherOwner = true; refs("its-own", FU, k); }   // what an object listens to on itself is no reference
    refs("4.22", F, {}, 0, 100, [] { g_cachedUEVersion = 422; });
    refs("4.23", F, {}, 0, 100, [] { g_cachedUEVersion = 423; });
    refs("no-version", F, {}, 0, 100, [] { g_cachedUEVersion = 0; });
    refs("compact", F, {}, 0, 100, [] { DynOff::bCompactSets = true; });
    refs("too-many", FU, {}, 0, 100, [] { Put(reinterpret_cast<uintptr_t>(g_sparse) + 8, Grimoire::SANITY_MAX_CONTAINER_NUM + 1); });
    refs("keys-gone", FU, {}, 0, 100, [] { Put(reinterpret_cast<uintptr_t>(g_sparse), uintptr_t{ 0x7FF000000000 }); });
    refs("keys-no-objects", FU, {}, 0, 100, [] { const uintptr_t outer = Get(reinterpret_cast<uintptr_t>(g_sparse)); Put(outer + 0x60, uint64_t(0x0000000500000003)); Put(outer + 0xC0, uint64_t(0x0000000600000008)); });
    Row("sparse.refs.twelve", F, [&] {
        DynOff::bCasePreservingName = true;
        const uintptr_t owner = Obj(Class("BP_Bell_C", 0x40), "Bell");
        Put(owner + Grimoire::OFF_UOBJECT_INDEX, int32_t{ 12 });
        SparseKit k; k.listeners = 5; SparseMap(owner, k);
        const std::string s = held(g_hero);
        memset(g_sparse, 0, sizeof g_sparse);
        return s; });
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
    Row("optional.weak.no-name", F, [] { return One("OptionalProperty", 12, [](uintptr_t at) { Weak(at, kNoName, kNoNameSerial); B(at)[8] = 1; }, Prop("WeakObjectProperty", "V", 0, 8)); });
    Row("optional.struct.nothing-to-show", F, [] { return One("OptionalProperty", 16, [](uintptr_t at) { B(at)[12] = 1; }, Prop("StructProperty", "V", 0, 12, Struct("Bare", 12, 4, {}))); });
    // The bytes of the struct that are read for its preview: as many as the property says, else as the struct does.
    for (auto [inner, own] : { std::pair{ 1024, 1024 }, { 1032, 16 }, { 1032, 1032 }, { 0, 16 }, { 0, 0 } })
        Row("optional.struct.size." + std::to_string(inner) + "." + std::to_string(own), F, [inner, own] {
            return One("OptionalProperty", (inner ? inner : 16) + 8, [inner](uintptr_t at) { Put(at, int64_t(77)); B(at)[inner ? inner : 16] = 1; },
                Prop("StructProperty", "V", 0, inner, Struct("Wide", own, 8, { Prop("Int64Property", "First", 0, 8) }))); });
    Row("optional.unsized", F, [] { return One("OptionalProperty", 8, [](uintptr_t at) { Put(at, ~uint64_t(0)); }, Prop("OddProperty", "V", 0, 0)); });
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

// ── a whole object ────────────────────────────────────────────────────────────────────────────────────────────

static uintptr_t Dead() { static uintptr_t s = 0; if (!s) s = Edge(0, 0, "dead"); return s; }

static void Objects() {
    blk("OBJECT: what is said about the object itself, and when nothing is walked");
    Row("object", FU, [] {
        const uintptr_t base = Class("Base", 0x34, { Prop("IntProperty", "Old", 0x30, 4) });
        const uintptr_t cls = Class("BP_Thing_C", 0x40, { Prop("IntProperty", "New", 0x38, 4) }, base);
        const uintptr_t o = Obj(cls, "Thing", g_hero);
        Put(o + 0x30, 3); Put(o + 0x38, 4);
        return Whole(WalkInstance(o));
    });
    // [FIXED-ARRAY-PAST-FIRST-2026-12-23] A property of a fixed number of values: one row, which holds one for each.
    const auto shelf = [&] {
        const auto many = [](uintptr_t prop, int32_t n) { Put<int32_t>(prop + (DynOff::bUseFProperty ? DynOff::FPROPERTY_ELEMSIZE : DynOff::UPROPERTY_ELEMSIZE) - 4, n); return prop; };
        const uintptr_t kit = Struct("Kit", 8, 4, { Prop("IntProperty", "A", 0, 4), many(Prop("ByteProperty", "B", 4, 1), 4) });
        const uintptr_t o = Obj(Class("BP_Shelf_C", 0xC0, {
            many(Prop("IntProperty", "Stats", 0x30, 4), 3), many(Prop("StructProperty", "Kits", 0x40, 8, kit), 2), many(Prop("ObjectProperty", "Slots", 0x50, 8), 2),
            many(Prop("ArrayProperty", "Bags", 0x60, 16, Prop("IntProperty", "Bags", 0, 4)), 2), many(Prop("StrProperty", "Names", 0x80, 16), 2),
            Prop("ArrayProperty", "Lines", 0xA0, 16, Prop("StructProperty", "Lines", 0, 8, kit)), Prop("IntProperty", "Last", 0xB0, 4) }), "Shelf");
        for (int i = 0; i < 3; ++i) Put<int32_t>(o + 0x30 + static_cast<uintptr_t>(i) * 4, 10 * (i + 1));
        Put<int32_t>(o + 0x48, 77); B(o)[0x4E] = 9;
        Put(o + 0x58, g_hero);
        const uintptr_t bag = Data(8), line = Data(8);
        Put<int32_t>(bag, 5); Put<int32_t>(bag + 4, 6); Head(o + 0x70, bag, 2, 2);
        B(line)[6] = 3; Head(o + 0xA0, line, 1, 1);
        Wide(o + 0x90, L"Two");
        Put<int32_t>(o + 0xB0, 99);
        return o;
    };
    Row("fixed.every", FU, [&] { return Whole(WalkInstance(shelf())); });
    Row("fixed.limit", F, [&] { const uintptr_t o = shelf(); return Whole(WalkInstance(o, 0, 2)) + "\n" + Whole(WalkInstance(o, 0, 1)) + "\n" + Whole(WalkInstance(o, 0, 0)); });
    Row("fixed.guess", F, [&] { return Whole(WalkInstance(shelf(), 0, 64, 2, true)); });   // none of them is a gap
    Row("fixed.raw", F, [&] { const uintptr_t o = shelf(); return Whole(WalkInstance(o + 0x48, WalkInstance(o).fields.at(1).structClassAddr)); });
    Row("fixed.half-gone", F, [&] {
        const uintptr_t p = Prop("IntProperty", "Stats", 0x30, 4), cls = Class("BP_Row_C", 0x40, { p }), o = Edge(0, 0x38, "Row");
        Put<int32_t>(p + DynOff::FPROPERTY_ELEMSIZE - 4, 4);
        Put(o + Grimoire::OFF_UOBJECT_CLASS, cls); Put<int32_t>(o + Grimoire::OFF_UOBJECT_NAME, FName("Row"));
        return Whole(WalkInstance(o));
    });
    Row("object.fieldless", FU, [] { return Whole(WalkInstance(Obj(Class("BP_Thing_C", 0x40), "Thing"))); });
    Row("object.address-0", FU, [] { return Whole(WalkInstance(0)); });
    Row("object.gone", FU, [] { return Whole(WalkInstance(Edge(0, 0, "gone"))); });
    // The class pointer is the last thing that has to be there.
    Row("object.half-gone", FU, [] { return Whole(WalkInstance(Edge(0, Grimoire::OFF_UOBJECT_CLASS + 7, "gone"))); });
    Row("object.no-class", FU, [] { return Whole(WalkInstance(Data(0x100))); });
    Row("object.class-gone", FU, [] { const uintptr_t o = Obj(Edge(0, 0, "gone"), "Thing"); return Whole(WalkInstance(o)); });
    Row("object.stale", FU, [] { return Whole(WalkInstance(Obj(Class("BP_Thing_C", 65 << 20), "Thing"))); });
    Row("object.stale.negative", FU, [] { return Whole(WalkInstance(Obj(Class("BP_Thing_C", -8), "Thing"))); });
    Row("object.outer-gone", FU, [] { return Whole(WalkInstance(Obj(Class("BP_Thing_C", 0x40), "Thing", Edge(0, 0, "gone")))); });

    // A struct in memory, walked by the struct it is: there is no object header to read.
    Row("raw", FU, [] { const uintptr_t v = Vec(), d = Data(0x40); Put(d, 1.0f); Put(d + 4, 2.0f); return Whole(WalkInstance(d, v)); });
    Row("raw.odd-bytes", FU, [] { const uintptr_t v = Vec(), d = Data(0x40); Put(d + Grimoire::OFF_UOBJECT_CLASS, 0x1234ull); return Whole(WalkInstance(d, v)); });
    Row("raw.nameless", FU, [] { const uintptr_t v = Vec(), d = Data(0x40); Put(d + Grimoire::OFF_UOBJECT_CLASS, Data(0x100)); Put(Get(d + Grimoire::OFF_UOBJECT_CLASS) + Grimoire::OFF_UOBJECT_NAME, kNoText); return Whole(WalkInstance(d, v)); });
    Row("raw.class-gone", FU, [] { return Whole(WalkInstance(Data(0x40), Edge(0, 0, "gone"))); });

    // A class or a struct itself: what it declares, no values.
    const auto declares = [](const char* meta) {
        const uintptr_t v = Vec();
        return Record(meta, "Def", 0x60, { Prop("StructProperty", "Where", 0, 12, v), Prop("ObjectProperty", "Who", 0x10, 8, g_heroClass),
                                           Prop("EnumProperty", "Hue", 0x18, 1, Prop("ByteProperty", "Under", 0, 1), Color()), Prop("IntProperty", "Num", 0x1C, 4) }, 0, 8);
    };
    for (const char* meta : { "ScriptStruct", "UserDefinedStruct", "Class", "BlueprintGeneratedClass", "WidgetBlueprintGeneratedClass", "AnimBlueprintGeneratedClass", "DynamicClass" })
        Row(std::string("definition.") + meta, FU, [&] { g_gaps = true; return Whole(WalkInstance(declares(meta), 0, 64, 2, true)); });

    const auto list = [](int32_t limit) { return [limit] { g_limit = limit; return Arr("IntProperty", 4, 20, [](uintptr_t d) { for (int i = 0; i < 20; ++i) Put(d + i * 4, i); }); }; };
    Row("limit.0", FU, list(0));
    Row("limit.1", FU, list(1));
    Row("limit.20", FU, list(20));
    Row("limit.huge", FU, list(1 << 30));
    for (const int preview : { -1, 0, 1, 6, 9 })
        Row("preview." + std::to_string(preview), FU, [preview] {
            g_preview = preview;
            std::vector<uintptr_t> props;
            static const char* const names[] = { "A", "B", "C", "D", "E", "F", "G", "H" };
            for (int i = 0; i < 8; ++i) props.push_back(Prop("IntProperty", names[i], i * 4, 4));
            return One("StructProperty", 32, [](uintptr_t at) { for (int i = 0; i < 8; ++i) Put(at + i * 4, i + 1); }, Struct("Eight", 32, 4, props));
        });

    // Every field a plain number under a type name nobody knows: the property types were not read.
    const auto warned = [](const char* type, int count) {
        Reset(true);
        std::vector<uintptr_t> props;
        for (int i = 0; i < count; ++i) props.push_back(Prop(type, ("P" + std::to_string(i)).c_str(), 0x28 + i * 4, 4));
        std::ignore = WalkInstance(Obj(Class("BP_Many_C", 0x28 + count * 4, props), "Many", 0, 0x200));
        return Said("probably broken");
    };
    check("nine fields of an unknown type: said to be misread", warned("OddProperty", 9) == 1);
    check("eight are too few to say so", warned("OddProperty", 8) == 0);
    check("nine numbers are nine numbers", warned("IntProperty", 9) == 0);
}

// ── what the bytes nobody declared are guessed to be ──────────────────────────────────────────────────────────

static std::string Guess(const std::vector<uint8_t>& bytes, int32_t start = 0) {
    const uintptr_t d = Data(bytes.size() + 0x100);
    memcpy(B(d) + start, bytes.data(), bytes.size());
    std::vector<LiveFieldValue> out;
    GuessGapTypes(d, start, start + static_cast<int32_t>(bytes.size()), out);
    return Fields(out);
}
template <typename... T> static std::vector<uint8_t> Bytes(T... v) {
    std::vector<uint8_t> out;
    const auto add = [&](const auto& x) { const auto* p = reinterpret_cast<const uint8_t*>(&x); out.insert(out.end(), p, p + sizeof x); };
    (add(v), ...);
    return out;
}

static void Gaps() {
    blk("GAP: guesses over the bytes no property covers");
    Row("gap.zeros", F, [] { return Guess(std::vector<uint8_t>(8, 0)); });
    Row("gap.zeros.4", F, [] { return Guess(std::vector<uint8_t>(4, 0)); });
    Row("gap.zeros.3", F, [] { return Guess(std::vector<uint8_t>(3, 0)); });
    Row("gap.zeros.24", F, [] { return Guess(std::vector<uint8_t>(24, 0)); });
    Row("gap.zeros.300", F, [] { return Guess(std::vector<uint8_t>(300, 0)); });
    Row("gap.zeros.uneven", F, [] { std::vector<uint8_t> v(12, 0); v[10] = 5; return Guess(v); });
    // [GUESS-ZERO-RUN-2026-12-23] The zeros before a round double are its own low bytes.
    Row("gap.zeros.double", F, [] { return Guess(Bytes(0.0, 0.0, 0.0, 1.0)); });
    Row("gap.zeros.double.88", F, [] { return Guess(Bytes(0.0, 0.0, 88.0)); });
    Row("gap.zeros.double.start4", F, [] { std::vector<uint8_t> v = Bytes(7, 0, 0.0, 1.0); return Guess(v, 4); });
    Row("gap.zeros.float", F, [] { return Guess(Bytes(0, 0, 0, 1.5f, 0, 0.3f)); });
    Row("gap.zeros.int", F, [] { return Guess(Bytes(0, 0, 0, 5)); });
    Row("gap.start.odd", F, [] { return Guess({ 1, 0, 0, 0, 0, 0, 0, 0, 9, 9, 9 }, 1); });
    Row("gap.pointer", F, [] { return Guess(Bytes(g_hero, g_heroClass)); });
    Row("gap.pointer.dead", F, [] { return Guess(Bytes(0x0000666600001000ull)); });   // high: ASan's own memory answers at a low one
    { Reset(true); const std::string got = Guess(Bytes(7, g_hero, 7)); check("gap: a pointer sits at a multiple of 8", got.find("Int32?") != std::string::npos && got.find("Pointer?") == std::string::npos, got); }
    Row("gap.floats", F, [] { return Guess(Bytes(1.5f, -1000.0f, 1000.5f, 0.1f, 123456.789f, 1e6f, 2e6f, 0.001f, 0.0009f, 3e8f)); });
    Row("gap.floats.not", F, [] { return Guess(Bytes(0x7F800000, 0x7FC00000, 0x00000001, 0x80000000, 1e-12f, 1e20f)); });
    // Bits that read as a round number are that number.
    Row("gap.ints", F, [] { return Guess(Bytes(1, -1, 10000, -10000, 1065353300, 100000, 0x3E4CCCCD, 1036831900)); });
    Row("gap.doubles", F, [] { return Guess(Bytes(100.0, 12.5, 0.1, -123456.789, 0.875, 1e9, 1.1e9, 1000.1)); });
    Row("gap.doubles.not", F, [] { return Guess(Bytes(0x7FF0000000000001ull, 0xFFF8000000000001ull, 1e-30, 1e200)); });
    Row("gap.small", F, [] { return Guess({ 1, 2, 3, 4, 5, 6, 7 }); });
    Row("gap.small.2", F, [] { return Guess({ 0xFE, 0xFF }); });
    Row("gap.small.1", F, [] { return Guess({ 200 }); });
    Row("gap.none", F, [] { std::vector<LiveFieldValue> out; GuessGapTypes(g_hero, 8, 8, out); GuessGapTypes(g_hero, 8, 0, out); return Fields(out); });
    Row("gap.tail-gone", F, [] {
        const uintptr_t d = Edge(0, 24, "gone");
        Put(d, 5); Put(d + 4, 1.5f); Put(d + 8, g_hero); Put(d + 16, 6); Put(d + 20, 7);
        std::vector<LiveFieldValue> out;
        GuessGapTypes(d, 0, 64, out);
        return Fields(out);
    });
    // Past what is read at once, each piece is read on its own, and says the same.
    {
        Reset(true);
        const int32_t big = 0x10010;
        const uintptr_t d = Data(big);
        for (int32_t i = 0; i < big; i += 16) { Put(d + i, 5); Put(d + i + 4, 1.5f); Put(d + i + 8, g_hero); }
        std::vector<LiveFieldValue> whole, half;
        GuessGapTypes(d, 0, big, whole);
        GuessGapTypes(d, 0, 0x10000, half);
        check("gap: read piece by piece as in one go", whole.size() == big / 16 * 2 && half.size() == 0x1000 * 2 && Fields({ whole.begin(), whole.begin() + 12 }) == Fields({ half.begin(), half.begin() + 12 }),
              std::to_string(whole.size()) + " " + std::to_string(half.size()));
        std::vector<LiveFieldValue> none;
        GuessGapTypes(d, 0, kMaxGapFillBytes + 1, none);
        check("gap: more than an object can hold is refused", none.empty() && Said("exceeds sane bound") == 1);
        Tot::RequestPerCommand();
        std::vector<LiveFieldValue> cut;
        GuessGapTypes(d, 0, big, cut);
        Tot::ResetPerCommand();
        check("gap: a cancelled guess stops", cut.size() == 0x3FF, std::to_string(cut.size()));
    }

    Row("guess", FU, [] {
        const uintptr_t cls = Class("BP_Thing_C", 0x60, { Prop("IntProperty", "Num", 0x30, 4), Prop("BoolProperty", "Yes", 0x48, 1) });
        const uintptr_t o = Obj(cls, "Thing", g_hero);
        for (uintptr_t i = 0x28; i < 0x60; i += 4) Put(o + i, static_cast<int32_t>(i));
        return Whole(WalkInstance(o, 0, 64, 2, true));
    });
    Row("guess.off", FU, [] { return Whole(WalkInstance(Obj(Class("BP_Thing_C", 0x60), "Thing"))); });
    Row("guess.fieldless", FU, [] { return Whole(WalkInstance(Obj(Class("BP_Thing_C", 0x40), "Thing"), 0, 64, 2, true)); });
    Row("guess.raw", FU, [] {
        const uintptr_t s = Struct("Odd", 24, 8, { Prop("IntProperty", "Num", 8, 4) }), d = Data(24);
        for (int i = 0; i < 24; i += 4) Put(d + i, i + 1);
        return Whole(WalkInstance(d, s, 64, 2, true));
    });
    // Every element of a static array is the array's.
    Row("guess.static-array", FU, [] {
        const uintptr_t p = Prop("IntProperty", "Ints", 0x28, 4);
        Put<int32_t>(p + (DynOff::bUseFProperty ? DynOff::FPROPERTY_ELEMSIZE : DynOff::UPROPERTY_ELEMSIZE) - 4, 4);
        const uintptr_t o = Obj(Class("BP_Thing_C", 0x40, { p }), "Thing");
        for (uintptr_t i = 0x28; i < 0x40; i += 4) Put(o + i, static_cast<int32_t>(i));
        return Whole(WalkInstance(o, 0, 64, 2, true));
    });
    Row("guess.at-most", FU, [] {
        const uintptr_t o = Obj(Class("BP_Thing_C", kMaxGapFillBytes, { Prop("IntProperty", "Rest", 0x38, kMaxGapFillBytes - 0x38) }), "Thing", 0, 0x100);
        return Whole(WalkInstance(o, 0, 64, 2, true));
    });
    Row("guess.too-large", FU, [] {
        const uintptr_t o = Obj(Class("BP_Thing_C", kMaxGapFillBytes + 8, { Prop("IntProperty", "Num", 0x30, 4) }), "Thing", 0, 0x100);
        return Whole(WalkInstance(o, 0, 64, 2, true)) + "\n" + Whole(WalkInstance(o));
    });
}

// ── the value beside a property a search found ────────────────────────────────────────────────────────────────

// What the search shows for one property of an object: `readable` bytes of the value are there.
static std::string Shown(const char* type, int32_t size, const Fill& fill = {}, const std::function<void(Aura::PropertyMatch&)>& more = {}, int readable = -1) {
    const uintptr_t inst = readable < 0 ? Data(static_cast<size_t>(size) + 0x100) : Edge(0x30, static_cast<size_t>(readable), "gone") - 0x30;
    std::vector<Aura::PropertyMatch> list(1);
    Aura::PropertyMatch& m = list[0];
    m.classAddr = g_heroClass; m.propType = type; m.propOffset = 0x30; m.propSize = size;
    if (more) more(m);
    if (fill) fill(inst + 0x30);
    ResolvePropertyPreviews(list, { { g_heroClass, inst } });
    return "'" + list[0].preview + "'";
}
static void Previews() {
    blk("PREVIEW: the value a property search shows");
    using M = Aura::PropertyMatch;
    const auto shown = [](const char* label, const char* type, int32_t size, const Fill& fill = {}, const std::function<void(M&)>& more = {}) {
        Row(std::string("shown.") + label, FU, [&] { return Shown(type, size, fill, more); });
    };
    shown("float", "FloatProperty", 4, [](uintptr_t at) { Put(at, 1.5f); });
    shown("double", "DoubleProperty", 8, [](uintptr_t at) { Put(at, 2.25); });
    shown("int", "IntProperty", 4, [](uintptr_t at) { Put(at, -7); });
    shown("uint32", "UInt32Property", 4, [](uintptr_t at) { Put(at, ~0u); });
    shown("int64", "Int64Property", 8, [](uintptr_t at) { Put(at, -7ll); });
    shown("uint64", "UInt64Property", 8, [](uintptr_t at) { Put(at, ~0ull); });
    shown("int16", "Int16Property", 2, [](uintptr_t at) { Put(at, int16_t(-7)); });
    shown("uint16", "UInt16Property", 2, [](uintptr_t at) { Put(at, uint16_t(65000)); });
    shown("int8", "Int8Property", 1, [](uintptr_t at) { Put(at, int8_t(-7)); });
    shown("byte", "ByteProperty", 1, [](uintptr_t at) { Put(at, uint8_t(200)); });
    shown("name", "NameProperty", 8, [](uintptr_t at) { Name(at, "Sword", 3); });
    shown("int.no-size", "IntProperty", 0);
    shown("int.wrong-size", "IntProperty", 65);
    shown("bool", "BoolProperty", 1, [](uintptr_t at) { Put(at, uint8_t(1)); });
    shown("bool.off", "BoolProperty", 1);
    shown("bool.packed", "BoolProperty", 1, [](uintptr_t at) { Put(at + 1, uint8_t(4)); }, [](M& m) { m.boolByteOffset = 1; m.boolFieldMask = 4; });
    shown("bool.packed.off", "BoolProperty", 1, [](uintptr_t at) { Put(at + 1, uint8_t(0xFB)); }, [](M& m) { m.boolByteOffset = 1; m.boolFieldMask = 4; });
    shown("string", "StrProperty", 16, [](uintptr_t at) { Wide(at, L"Hello"); });
    shown("string.long", "StrProperty", 16, [](uintptr_t at) { Wide(at, L"一二三四五六七八九十一二三四五六七八九十"); });
    shown("string.empty", "StrProperty", 16);
    shown("string.utf8", "Utf8StrProperty", 16, [](uintptr_t at) { Narrow(at, "Hello"); });
    shown("string.ansi", "AnsiStrProperty", 16, [](uintptr_t at) { Narrow(at, "Hello"); });
    for (const char* t : { "VValueProperty", "VRestValueProperty", "VCellProperty", "VerseStringProperty" }) shown(t, t, 16);
    for (const int size : { 1, 2, 4, 8, 3 })
        shown(("enum." + std::to_string(size)).c_str(), "EnumProperty", size, [](uintptr_t at) { Put(at, 1ull); }, [](M& m) { m.enumAddr = Color(); });
    shown("enum.negative", "EnumProperty", 4, [](uintptr_t at) { Put(at, -5); });
    shown("enum.max", "EnumProperty", 2, [](uintptr_t at) { Put(at, uint16_t(65535)); }, [](M& m) { m.enumAddr = Enum("EHigh", { { "EHigh::Max", 65535 } }); });
    shown("enum.unknown.unsigned", "EnumProperty", 2, [](uintptr_t at) { Put(at, uint16_t(0x8001)); }, [](M& m) {
        m.enumAddr = Enum("EHigh", { { "EHigh::Max", 65535 } });
        m.fieldAddr = Prop("EnumProperty", "It", 0, 2, Prop("UInt16Property", "Under", 0, 2), m.enumAddr);
    });
    shown("enum.unknown", "EnumProperty", 1, [](uintptr_t at) { Put(at, uint8_t(9)); }, [](M& m) { m.enumAddr = Color(); });
    for (const char* t : { "WeakObjectProperty", "LazyObjectProperty" }) {
        const std::string n = t;
        const int32_t size = n[0] == 'W' ? 8 : 24;
        shown((n + ".bound").c_str(), t, size, [](uintptr_t at) { Weak(at, kHero, kHeroSerial); });
        shown((n + ".dying").c_str(), t, size, [](uintptr_t at) { Weak(at, kDying, kDyingSerial); });
        shown((n + ".nameless").c_str(), t, size, [](uintptr_t at) { Weak(at, kNoName, kNoNameSerial); Put(g_noName + Grimoire::OFF_UOBJECT_NAME, kNoText); });
        shown((n + ".stale").c_str(), t, size, [](uintptr_t at) { Weak(at, kHero, 5); if (g_cachedUEVersion > 503) Guid(at + 8, 1, 2, 3, 4); });
        shown((n + ".null").c_str(), t, size);
    }
    for (const char* t : { "SoftObjectProperty", "SoftClassProperty", "AssetObjectProperty", "AssetClassProperty" }) {
        const std::string n = t;
        const bool asset = n[0] == 'A';
        const auto path = [asset](uintptr_t at) {
            if (asset) { Wide(at + ASSETPTR_PATH, L"/Game/A.A"); return; }
            if (DynOff::bUseFProperty) { Name(at + 8, "/Game/A"); Name(at + 16, "A"); }
            else Name(at + 16, "/Game/A.A");
        };
        const int32_t size = asset ? 0x20 : 0x28;
        shown((n + ".path").c_str(), t, size, path);
        shown((n + ".loaded").c_str(), t, size, [](uintptr_t at) { Weak(at, kHero, kHeroSerial); });
        shown((n + ".dying").c_str(), t, size, [](uintptr_t at) { Weak(at, kDying, kDyingSerial); });
        shown((n + ".null").c_str(), t, size);
    }
    for (const char* t : { "ObjectProperty", "ClassProperty", "InterfaceProperty" }) {
        const std::string n = t;
        shown((n + ".hero").c_str(), t, 8, [](uintptr_t at) { Put(at, g_hero); });
        shown((n + ".null").c_str(), t, 8);
        shown((n + ".nameless").c_str(), t, 8, [](uintptr_t at) { const uintptr_t o = Obj(g_heroClass, "None"); Put(o + Grimoire::OFF_UOBJECT_NAME, kNoText); Put(at, o); });
    }
    shown("struct", "StructProperty", 12, [](uintptr_t at) { Put(at, 1.0f); Put(at + 4, 2.0f); Put(at + 8, 3.0f); }, [](M& m) { m.structType = "Vector"; });
    shown("struct.zero", "StructProperty", 12, {}, [](M& m) { m.structType = "Vector"; });
    // With the property at hand its struct's own members are read, each at its own width.
    shown("struct.members", "StructProperty", 24, [](uintptr_t at) { Put(at, 1.5); Put(at + 8, -20.0); Put(at + 16, 3.25); }, [](M& m) {
        m.structType = "Vector";
        m.fieldAddr = Prop("StructProperty", "Where", 0x30, 24, Struct("Vector", 24, 8, { Prop("DoubleProperty", "X", 0, 8), Prop("DoubleProperty", "Y", 8, 8), Prop("DoubleProperty", "Z", 16, 8) }));
    });
    shown("struct.not-a-struct", "StructProperty", 12, [](uintptr_t at) { Put(at, 1.0f); }, [](M& m) { m.structType = "Vector"; m.fieldAddr = Prop("StructProperty", "Where", 0x30, 12, g_hero); });
    shown("struct.big", "StructProperty", 257, {}, [](M& m) { m.structType = "Vector"; });
    shown("struct.no-type", "StructProperty", 257);
    shown("array", "ArrayProperty", 16, [](uintptr_t at) { Head(at, Data(16), 3, 4); }, [](M& m) { m.innerType = "IntProperty"; });
    shown("array.empty", "ArrayProperty", 16);
    shown("array.nonsense", "ArrayProperty", 16, [](uintptr_t at) { Head(at, Data(16), -3, 4); });
    shown("map", "MapProperty", 0x50, [](uintptr_t at) { Sparse(at, Data(0x100), 5, { 1, 2 }); }, [](M& m) { m.keyType = "NameProperty"; m.valueType = "Property"; });
    shown("map.empty", "MapProperty", 0x50);
    shown("map.nonsense", "MapProperty", 0x50, [](uintptr_t at) { Head(at, Data(16), -3, 4); });
    shown("map.compact", "MapProperty", 0x18, [](uintptr_t at) { DynOff::bCompactSets = true; Head(at, Data(0x100), 3, 4); });
    shown("set", "SetProperty", 0x50, [](uintptr_t at) { Sparse(at, Data(0x100), 5, { 1, 2 }); });
    shown("set.nonsense", "SetProperty", 0x50, [](uintptr_t at) { Head(at, Data(16), -3, 4); });
    shown("text", "TextProperty", 0x18);
    shown("delegate", "DelegateProperty", 0x10);
    // A field of a struct deep in the class: its offset is not one in the object.
    shown("nested", "IntProperty", 4, [](uintptr_t at) { Put(at, 7); }, [](M& m) { m.isNested = true; });
    shown("no-instance", "IntProperty", 4, [](uintptr_t at) { Put(at, 7); }, [](M& m) { m.classAddr = 1; });
    // Memory that cannot be read has no value to show.
    for (const auto& [type, size] : std::vector<std::pair<const char*, int32_t>>{
             { "FloatProperty", 4 }, { "BoolProperty", 1 }, { "StrProperty", 16 }, { "Utf8StrProperty", 16 }, { "EnumProperty", 1 }, { "EnumProperty", 8 },
             { "WeakObjectProperty", 8 }, { "LazyObjectProperty", 24 }, { "SoftObjectProperty", 40 }, { "AssetObjectProperty", 32 }, { "ObjectProperty", 8 },
             { "InterfaceProperty", 16 }, { "StructProperty", 12 }, { "ArrayProperty", 16 }, { "MapProperty", 80 }, { "SetProperty", 80 } }) {
        const std::string label = std::string("shown.gone.") + type + "." + std::to_string(size);
        Row(label, FU, [&, t = type, s = size] { return Shown(t, s, {}, [](M& m) { m.structType = "Vector"; }, 0); });
    }
    Row("shown.string.text-gone", FU, [] { return Shown("StrProperty", 16, [](uintptr_t at) { Head(at, Edge(0, 0, "text"), 5, 5); }); });
    Row("shown.lazy.half-gone", FU, [] { return Shown("LazyObjectProperty", 24, {}, {}, 8); });
}

// ── the rows of a table ───────────────────────────────────────────────────────────────────────────────────────

struct TableRow { const char* name; Fill fill; };
struct TableKit {
    std::vector<TableRow> rows;
    std::vector<int> free;
    int32_t offset = 0, limit = 64;
    int mapAt = 0x30;
    std::function<void(uintptr_t table, uintptr_t elements)> spoil;
    std::vector<uintptr_t> tableProps;
    size_t rowBytes = 0;   // 0: as large as the struct says
    int32_t tableSize = 0xA0;
    const char* structType = "ObjectProperty";
    bool subclass = false;   // the object is of a class derived from DataTable, with a map of its own behind the table's part
};
static std::string Rows(const DataTableWalkResult& r) {
    Line l;
    l.Yes("ok", r.ok); l.Str("error", r.error); l.Int("rows", r.rowCount); l.Int("mapAt", r.rowMapOffset); l.Ptr("struct", r.rowStructAddr);
    l.Str("structName", r.rowStructName); l.Int("fname", r.fnameSize); l.Int("stride", r.stride);
    std::string out = "table" + l.s;
    for (const DataTableRow& row : r.rows) {
        out += "\n  row[" + std::to_string(row.sparseIndex) + "] '" + row.rowName + "' at " + At(row.rowDataAddr);
        if (!row.fields.empty()) out += "\n" + Fields(row.fields);
    }
    return out;
}
static uintptr_t TableOf(uintptr_t rowStruct, const TableKit& k) {
    const uintptr_t base = Class("Object", 0x28);
    std::vector<uintptr_t> props = k.tableProps;
    props.insert(props.begin(), Prop(k.structType, "RowStruct", 0x28, 8, g_heroClass));
    uintptr_t cls = Class("DataTable", k.tableSize, props, base);
    if (k.subclass) cls = Class("CompositeDataTable", k.tableSize + 0x40, {}, cls);
    const uintptr_t t = Obj(cls, "DT_Items", 0, static_cast<size_t>(k.tableSize) + 0x100);
    Put(t + 0x28, rowStruct);
    const int32_t rowSize = rowStruct && k.rowBytes == 0 ? [&] { int32_t n = 0; memcpy(&n, B(rowStruct + DynOff::USTRUCT_PROPSSIZE), 4); return n; }() : static_cast<int32_t>(k.rowBytes);
    const int stride = Macht::ComputeSetElementStride(DynOff::FNameSlotIn8Aligned() + 8, 8);
    const uintptr_t elements = Data(k.rows.size() * static_cast<size_t>(stride) + 16);
    for (size_t i = 0; i < k.rows.size(); ++i) {
        const uintptr_t at = elements + i * static_cast<size_t>(stride), row = Data(static_cast<size_t>(rowSize));
        Name(at, k.rows[i].name);
        Put(at + DynOff::FNameSlotIn8Aligned(), row);
        if (k.rows[i].fill) k.rows[i].fill(row);
    }
    Sparse(t + k.mapAt, elements, static_cast<int32_t>(k.rows.size()), k.free);
    if (k.spoil) k.spoil(t, elements);
    return t;
}
static std::string Table(uintptr_t rowStruct, const TableKit& k) { return Rows(WalkDataTableRows(TableOf(rowStruct, k), k.offset, k.limit)); }
static uintptr_t Item() { return Struct("Item", 8, 4, { Prop("IntProperty", "Price", 0, 4), Prop("FloatProperty", "Weight", 4, 4) }); }
static Fill Priced(int price) { return [price](uintptr_t at) { Put(at, price); Put(at + 4, static_cast<float>(price) / 2); }; }

static void Tables() {
    blk("TABLE: a data table's rows");
    const std::vector<TableRow> three = { { "Sword", Priced(10) }, { "Shield", Priced(20) }, { "Potion", Priced(30) } };
    const auto table = [&](const char* label, const std::function<void(TableKit&)>& change) {
        Row(std::string("table.") + label, FU, [&] { TableKit k; k.rows = three; if (change) change(k); return Table(Item(), k); });
    };
    table("rows", {});
    table("page", [](TableKit& k) { k.offset = 1; k.limit = 1; });
    table("page.past-the-end", [](TableKit& k) { k.offset = 3; });
    table("page.none", [](TableKit& k) { k.limit = 0; });
    table("holes", [](TableKit& k) { k.free = { 1 }; k.offset = 1; });
    table("first-free", [](TableKit& k) { k.free = { 0 }; });
    table("elsewhere", [](TableKit& k) { k.mapAt = 0x60; });
    table("last-place", [](TableKit& k) { k.mapAt = 0xA0 - 0x38; });
    // The header would end one word past the object.
    table("past-the-object", [](TableKit& k) { k.mapAt = 0xA0 - 0x30; });
    // The map is under a property whose size was misread, and is still found.
    table("claimed", [](TableKit& k) { k.tableProps = { Prop("IntProperty", "Wide", 0x30, 0x40) }; });
    // A declared map is not the one that holds the rows while there is another.
    table("declared-map-first", [](TableKit& k) {
        k.mapAt = 0x68; k.tableProps = { Prop("MapProperty", "Other", 0x30, 0x38) };
        k.spoil = [](uintptr_t t, uintptr_t) { const uintptr_t e = Data(48); Name(e, "Wrong"); Put(e + 8, g_hero); Sparse(t + 0x30, e, 1); };
    });
    table("no-map", [](TableKit& k) { k.spoil = [](uintptr_t t, uintptr_t) { memset(B(t + 0x30), 0, 0x38); }; });
    table("all-free", [](TableKit& k) { k.free = { 0, 1, 2 }; });
    table("first-unnamed", [](TableKit& k) { k.spoil = [](uintptr_t, uintptr_t e) { Name(e, "None"); }; });
    table("first-row-null", [](TableKit& k) { k.spoil = [](uintptr_t, uintptr_t e) { Put(e + 8, uintptr_t(0)); }; });
    table("second-row-null", [](TableKit& k) { k.spoil = [](uintptr_t, uintptr_t e) { Put(e + 24 + 8, uintptr_t(0)); }; });
    table("second-unnamed", [](TableKit& k) { k.spoil = [](uintptr_t, uintptr_t e) { Put(e + 24, kNoText); }; });
    table("second-row-gone", [](TableKit& k) { k.spoil = [](uintptr_t, uintptr_t e) { Put(e + 24 + 8, Edge(0, 0, "gone")); }; });
    table("second-row-half-gone", [](TableKit& k) { k.spoil = [](uintptr_t, uintptr_t e) { const uintptr_t g = Edge(0, 4, "gone"); Put(g, 99); Put(e + 24 + 8, g); }; });
    table("elements-gone", [](TableKit& k) { k.spoil = [](uintptr_t t, uintptr_t) { Put(t + 0x30, Edge(0, 0, "gone")); }; });
    table("negative-free", [](TableKit& k) { k.spoil = [](uintptr_t t, uintptr_t) { Put(t + 0x30 + 0x34, -1); }; });
    table("tiny", [](TableKit& k) { k.tableSize = 0x58; });

    // [DATATABLE-SUBCLASS-2026-12-23] The rows of a table made of other tables are where every table's are.
    table("subclass", [](TableKit& k) { k.subclass = true; });
    // What the derived class keeps behind them is not the rows, even when there are none.
    table("subclass.its-own-map", [](TableKit& k) {
        k.subclass = true;
        k.spoil = [](uintptr_t t, uintptr_t) {
            memset(B(t + 0x30), 0, 0x38);
            const uintptr_t e = Data(48); Name(e, "Wrong"); Put(e + 8, g_hero); Sparse(t + 0xA0, e, 1);
        };
    });
    table("struct-as-a-class", [](TableKit& k) { k.structType = "ClassProperty"; });
    table("struct-as-a-number", [](TableKit& k) { k.structType = "Int64Property"; });
    Row("table.address-0", FU, [] { return Rows(WalkDataTableRows(0)); });
    Row("table.other-class", FU, [] { return Rows(WalkDataTableRows(g_hero)); });
    Row("table.fieldless", FU, [] { return Rows(WalkDataTableRows(Obj(Class("DataTable", 0xA0), "DT_Items"))); });
    Row("table.no-struct", FU, [&] { TableKit k; k.rows = three; k.rowBytes = 8; return Table(0, k); });
    Row("table.fieldless-struct", FU, [&] { TableKit k; k.rows = three; return Table(Struct("Bare", 8, 4, {}), k); });
    Row("table.padded-names", F, [&] { DynOff::bCasePreservingName = true; TableKit k; k.rows = three; return Table(Item(), k); });

    // [FIXED-ARRAY-REST-2026-12-23] A column of a fixed number of values: a value each, as an object's field has.
    Row("table.fixed", FU, [&] {
        const auto many = [](uintptr_t p, int32_t n) { Put<int32_t>(p + (DynOff::bUseFProperty ? DynOff::FPROPERTY_ELEMSIZE : DynOff::UPROPERTY_ELEMSIZE) - 4, n); return p; };
        const uintptr_t s = Struct("Levels", 0x198, 8, {
            many(Prop("IntProperty", "Costs", 0, 4), 3), Prop("IntProperty", "Tier", 0xC, 4), many(Prop("StructProperty", "Spots", 0x10, 12, Vec()), 2),
            many(Prop("StrProperty", "Notes", 0x28, 16), 2), many(Prop("ObjectProperty", "Gear", 0x48, 8, g_heroClass), 2), many(Prop("ByteProperty", "Blob", 0x58, 1), 70),
            many(Prop("IntProperty", "Beyond", 0x190, 4), 9) });
        TableKit k;
        k.rows = { { "First", [](uintptr_t at) { for (int i = 0; i < 4; ++i) Put(at + 4u * static_cast<uintptr_t>(i), 10 + i); Put(at + 0x1C, 7.5f); Wide(at + 0x38, L"two"); Put(at + 0x50, g_hero); Put<int32_t>(at + 0x190, 5); } } };
        return Table(s, k);
    });
    // A checked build's detector stands before a delegate's own bytes, and the row says so.
    Row("table.delegates", FU, [] {
        const uintptr_t s = Struct("Calls", 0x70, 8, {
            Prop("DelegateProperty", "OnPicked", 0, 24), Prop("DelegateProperty", "OnPlain", 0x18, 16), Prop("MulticastInlineDelegateProperty", "OnMany", 0x28, 24),
            Prop("MulticastDelegateProperty", "OnOld", 0x40, 16), Prop("DelegateProperty", "OnOdd", 0x50, 20) });
        TableKit k; k.rows = { { "One", [](uintptr_t at) { Bound(at + 8, kHero, kHeroSerial, "OnHit"); } } };
        return Table(s, k);
    });
    // One row with a field of every kind.
    Row("table.kinds", FU, [] {
        const uintptr_t v = Vec(), e = Color();
        const uintptr_t s = Struct("Kinds", 0xB0, 8, {
            Prop("IntProperty", "Num", 0, 4), Bits(Prop("BoolProperty", "Packed", 4, 1), 1, 1, 4, 4), Bits(Prop("BoolProperty", "Yes", 6, 1), 1, 0, 1, 0xFF),
            Prop("ObjectProperty", "Who", 8, 8, g_heroClass), Prop("ClassProperty", "What", 0x10, 8, g_heroClass, g_heroClass), Prop("ObjectProperty", "Nobody", 0x18, 8, g_heroClass),
            Prop("StructProperty", "Where", 0x20, 12, v), Prop("StrProperty", "Text", 0x30, 16), Prop("Utf8StrProperty", "Utf8", 0x40, 16), Prop("AnsiStrProperty", "Ansi", 0x50, 16),
            Prop("TextProperty", "Caption", 0x60, 0x18), Prop("TextProperty", "NoCaption", 0x78, 0x18), Prop("EnumProperty", "Hue", 0x90, 1, Prop("ByteProperty", "Under", 0, 1), e),
            Prop("ByteProperty", "Tint", 0x91, 1, e), Prop("ByteProperty", "Plain", 0x92, 1), Prop("NameProperty", "Tag", 0x94, 8), Prop("IntProperty", "Beyond", 0xAE, 4) });
        TableKit k;
        k.rows = { { "One", [](uintptr_t at) {
            Put(at, 7); Put(at + 5, uint8_t(4)); Put(at + 6, uint8_t(1)); Put(at + 8, g_hero); Put(at + 0x10, g_heroClass); Put(at + 0x20, 1.0f); Put(at + 0x28, 3.0f);
            Wide(at + 0x30, L"Hello"); Narrow(at + 0x40, "Eight"); Narrow(at + 0x50, "Ansi"); Text(at + 0x60, L"Caption"); Put(at + 0x90, uint8_t(1)); Put(at + 0x91, uint8_t(1));
            Put(at + 0x92, uint8_t(9)); Name(at + 0x94, "Sword", 2); } } };
        return Table(s, k);
    });
    Row("table.wide-enum", FU, [] {
        const uintptr_t s = Struct("Wide", 8, 4, { Prop("EnumProperty", "Kind", 0, 2, Prop("UInt16Property", "Under", 0, 2), Enum("EHigh", { { "EHigh::Max", 65535 } })), Prop("IntProperty", "Num", 4, 4) });
        TableKit k; k.rows = { { "One", [](uintptr_t at) { Put(at, uint16_t(65535)); } }, { "Two", [](uintptr_t at) { Put(at, uint16_t(0x8001)); } } };
        return Table(s, k);
    });
    // Text whose memory has gone is not the empty one: in a row, and in the structs of an array.
    const auto gone = [](uintptr_t at) { Head(at, Edge(0, 0, "gone"), 5, 5); };
    const auto texts = [] { return Struct("Texts", 0x48, 8, { Prop("StrProperty", "Text", 0, 16), Prop("Utf8StrProperty", "Utf8", 0x10, 16), Prop("TextProperty", "Caption", 0x20, 0x18), Prop("StrProperty", "None", 0x38, 16) }); };
    Row("table.freed", FU, [&] {
        TableKit k; k.rows = { { "One", [&](uintptr_t at) { gone(at); gone(at + 0x10); gone(at + 0x20); } } };
        return Table(texts(), k);
    });
    Row("array.struct.freed", FU, [&] { return Arr("StructProperty", 0x48, 1, [&](uintptr_t d) { gone(d); gone(d + 0x10); gone(d + 0x20); }, texts()); });
    Row("array.struct.wide-enum", FU, [] {
        const uintptr_t s = Struct("Wide", 8, 4, { Prop("EnumProperty", "Kind", 0, 2, Prop("UInt16Property", "Under", 0, 2), Enum("EHigh", { { "EHigh::Max", 65535 } })), Prop("IntProperty", "Num", 4, 4) });
        return Arr("StructProperty", 8, 2, [](uintptr_t d) { Put(d, uint16_t(65535)); Put(d + 8, uint16_t(0x8001)); }, s);
    });
    // A row larger than a page is read whole, and one whose size makes no sense not at all.
    Row("table.row.5000", FU, [] {
        TableKit k; k.rows = { { "One", [](uintptr_t at) { Put(at + 200, 1); Put(at + 4992, 2); } } };
        return Table(Struct("Wide", 5000, 4, { Prop("IntProperty", "Near", 200, 4), Prop("IntProperty", "Far", 4992, 4) }), k);
    });
    Row("table.row.no-size", FU, [] {
        TableKit k; k.rowBytes = 16; k.rows = { { "One", [](uintptr_t at) { Put(at + 4, 1); } } };
        return Table(Struct("Odd", 0, 4, { Prop("IntProperty", "Near", 4, 4) }), k);
    });
    Row("table.field.negative-size", FU, [] {
        TableKit k; k.rows = { { "One", [](uintptr_t at) { Put(at + 4, 1); } } };
        return Table(Struct("Odd", 16, 4, { Prop("OddProperty", "Strange", 0, -8), Prop("IntProperty", "Near", 4, 4) }), k);
    });
}

// ── an owner's subsystems, which no property declares ─────────────────────────────────────────────────────────

static void Subsystems() {
    blk("SUBSYSTEM: the map an owner keeps them in");
    struct Kit { uintptr_t owner, elements; };
    // An owner of `kind` with a map of two subsystems and a hole at +0x40.
    const auto build = [](const char* kind) {
        const uintptr_t object = Class("Object", 0x28), root = Class("Subsystem", 0x30, {}, object);
        const uintptr_t quests = Class("QuestSubsystem", 0x40, {}, root), saves = Class("SaveSubsystem", 0x40, {}, root);
        const uintptr_t cls = Class("BP_Owner_C", 0xC0, { Prop("IntProperty", "Before", 0x30, 4), Prop("IntProperty", "After", 0xB0, 4) }, Class(kind, 0x30, {}, object));
        const uintptr_t owner = Obj(cls, "Owner");
        const uintptr_t e = Data(3 * 24);
        Put(e, quests); Put(e + 8, Obj(quests, "Quests", owner));
        Put(e + 48, saves); Put(e + 56, Obj(saves, "Saves", owner));
        Sparse(owner + 0x40, e, 3, { 1 });
        return Kit{ owner, e };
    };
    Row("subsystem", FU, [&] { return Whole(WalkInstance(build("GameInstance").owner)); });
    Row("subsystem.guess", FU, [&] { return Whole(WalkInstance(build("GameInstance").owner, 0, 64, 2, true)); });
    Row("subsystem.limit", FU, [&] { return Whole(WalkInstance(build("GameInstance").owner, 0, 1)); });
    for (const char* kind : { "World", "LocalPlayer", "Engine", "Actor" })
        Row(std::string("subsystem.") + kind, FU, [&] { return Whole(WalkInstance(build(kind).owner)); });
    Row("subsystem.of-another", FU, [&] { const Kit k = build("GameInstance"); Put(Get(k.elements + 56) + DynOff::UOBJECT_OUTER, g_hero); return Whole(WalkInstance(k.owner)); });
    Row("subsystem.wrong-key", FU, [&] { const Kit k = build("GameInstance"); Put(k.elements, g_heroClass); return Whole(WalkInstance(k.owner)); });
    // Found once, and gone at the next walk.
    Row("subsystem.emptied", FU, [&] {
        const Kit k = build("GameInstance");
        std::ignore = WalkInstance(k.owner);
        memset(B(k.owner + 0x40), 0, 0x38);
        return Whole(WalkInstance(k.owner));
    });
}

// ── the layout of a container, for the readers that step through one ─────────────────────────────

static std::string Layout(uintptr_t prop) {
    Line l;
    MapPairLayout m;
    l.Int("elemSize", GetArrayInnerElemSize(prop)); l.Int("setStride", GetSetElementStride(prop)); l.Ptr("elemStruct", GetContainerInnerStructAddr(prop));
    l.Yes("map", GetMapPairLayout(prop, m)); l.Int("key", m.keySize); l.Int("value", m.valueSize); l.Int("valueAt", m.valueOffset); l.Int("stride", m.pairStride);
    l.Ptr("keyStruct", m.keyStructAddr); l.Ptr("valueStruct", m.valueStructAddr); l.Int("pairStride", GetMapPairStride(prop));
    return "layout" + l.s;
}

static void Layouts() {
    blk("LAYOUT: what a container's elements measure");
    // The searches step through a container by these; the object's own walk has its own reading of the same property.
    const auto of = [](const char* inner, int32_t size, uintptr_t a = 0) { return Layout(Prop("ArrayProperty", "It", 0, 16, Prop(inner, "It", 0, size, a))); };
    for (const char* type : { "FloatProperty", "DoubleProperty", "BoolProperty", "Int16Property", "NameProperty", "ObjectProperty", "WeakObjectProperty", "InterfaceProperty", "StrProperty", "OddProperty" })
        Row(std::string("layout.array.") + type, FU, [&] { return of(type, 16); });
    Row("layout.array.struct", FU, [&] { return of("StructProperty", 12, Vec()); });
    Row("layout.array.struct.no-size", FU, [&] { return of("StructProperty", 0, Vec()); });
    Row("layout.array.struct.huge", FU, [&] { return of("StructProperty", 65537, Struct("Huge", 65537, 4, {})); });
    Row("layout.array.struct.65536", FU, [&] { return of("StructProperty", 65536, Struct("Huge", 65536, 4, {})); });
    Row("layout.array.struct.none", FU, [&] { return of("StructProperty", 0); });
    Row("layout.array.no-size", FU, [&] { return of("OddProperty", 0); });
    Row("layout.array.lazy", FU, [&] { return of("LazyObjectProperty", DynOff::bUseFProperty ? 0x18 : 0x1C); });
    Row("layout.array.lazy.no-size", FU, [&] { return of("LazyObjectProperty", 0); });
    Row("layout.nothing", FU, [] { return Layout(0); });
    Row("layout.no-inner", FU, [] { return Layout(Prop("ArrayProperty", "It", 0, 16)); });
    Row("layout.inner-not-a-property", FU, [] { return Layout(Prop("ArrayProperty", "It", 0, 16, g_hero)); });

    const auto set = [](const char* elem, int32_t size, uintptr_t a = 0) { return Layout(Prop("SetProperty", "It", 0, 80, Prop(elem, "It", 0, size, a))); };
    Row("layout.set.byte", FU, [&] { return set("ByteProperty", 1); });
    Row("layout.set.object", FU, [&] { return set("ObjectProperty", 8); });
    Row("layout.set.struct.align16", FU, [&] { return set("StructProperty", 32, Struct("Quat", 32, 16, {})); });

    const auto map = [](uintptr_t k, uintptr_t v) { return Layout(Prop("MapProperty", "It", 0, 80, k, v)); };
    const auto p = [](const char* type, int32_t size, uintptr_t a = 0) { return Prop(type, "It", 0, size, a); };
    Row("layout.map.name-int", FU, [&] { return map(p("NameProperty", 8), p("IntProperty", 4)); });
    Row("layout.map.name-int.4.21", U, [&] { g_cachedUEVersion = 421; return map(p("NameProperty", 8), p("IntProperty", 4)); });   // an FName was 8-aligned until 4.22
    Row("layout.map.int-delegate", FU, [&] { return map(p("IntProperty", 4), p("DelegateProperty", 16)); });
    Row("layout.map.int-delegate.4.21", U, [&] { g_cachedUEVersion = 421; return map(p("IntProperty", 4), p("DelegateProperty", 16)); });
    Row("layout.map.byte-double", FU, [&] { return map(p("ByteProperty", 1), p("DoubleProperty", 8)); });
    Row("layout.map.int-struct", FU, [&] { return map(p("IntProperty", 4), p("StructProperty", 12, Vec())); });
    Row("layout.map.struct-object", FU, [&] { return map(p("StructProperty", 12, Vec()), p("ObjectProperty", 8)); });
    Row("layout.map.align16-byte", FU, [&] { return map(p("StructProperty", 32, Struct("Quat", 32, 16, {})), p("ByteProperty", 1)); });
    Row("layout.map.no-value", FU, [&] { return map(p("IntProperty", 4), 0); });
    Row("layout.map.no-key", FU, [&] { return map(0, p("IntProperty", 4)); });
    Row("layout.map.value-not-a-property", FU, [&] { return map(p("IntProperty", 4), g_hero); });
    Row("layout.map.no-size", FU, [&] { return map(p("IntProperty", 4), p("OddProperty", 0)); });
    Row("layout.map.struct-gone", FU, [&] {
        const uintptr_t v = Edge(static_cast<size_t>(Base()), 0, "half a property") - Base();
        const uintptr_t like = p("StructProperty", 12);
        memcpy(B(v), B(like), static_cast<size_t>(Base()));
        return map(p("IntProperty", 4), v);
    });
}

// ── what the searches find inside a container ─────────────────────────────────────

static void Searches() {
    blk("SEARCH: a value, an address and an object, each inside a container");
    struct Kit { uintptr_t obj, numbers, bag, items, sockets, sets, byName; };
    const auto build = [] {
        const auto p = [](const char* type, const char* name, int32_t off, int32_t size, uintptr_t a = 0, uintptr_t b = 0) { return Prop(type, name, off, size, a, b); };
        const uintptr_t bag = Struct("Bag", 8, 4, { p("IntProperty", "Kind", 0, 4), p("IntProperty", "Amount", 4, 4) });
        const uintptr_t cls = Class("BP_Chest_C", 0x240, {
            p("ArrayProperty", "Numbers", 0x30, 16, p("IntProperty", "Numbers", 0, 4)),
            p("ArrayProperty", "Bags", 0x40, 16, p("StructProperty", "Bags", 0, 8, bag)),
            p("ArrayProperty", "Friends", 0x50, 16, p("ObjectProperty", "Friends", 0, 8, g_heroClass)),
            p("ArrayProperty", "Seen", 0x60, 16, p("WeakObjectProperty", "Seen", 0, 8, g_heroClass)),
            p("SetProperty", "Sockets", 0x70, 80, p("IntProperty", "Sockets", 0, 4)),
            p("SetProperty", "Party", 0xC0, 80, p("ObjectProperty", "Party", 0, 8, g_heroClass)),
            p("MapProperty", "Prices", 0x110, 80, p("NameProperty", "Prices_Key", 0, 8), p("IntProperty", "Prices", 0, 4)),
            p("MapProperty", "Owners", 0x160, 80, p("IntProperty", "Owners_Key", 0, 4), p("ObjectProperty", "Owners", 0, 8, g_heroClass)) });
        Kit k{};
        k.obj = Obj(cls, "Chest", 0, 0x240);
        k.numbers = Data(12);  Put(k.numbers + 8, 4242);                                         Head(k.obj + 0x30, k.numbers, 3, 3);
        k.bag = Data(16);      Put(k.bag + 8 + 4, 4242);                                         Head(k.obj + 0x40, k.bag, 2, 2);
        const uintptr_t friends = Data(16), seen = Data(16);
        Put(friends + 8, g_hero);                                                                Head(k.obj + 0x50, friends, 2, 2);
        Weak(seen + 8, kHero, kHeroSerial);                                                      Head(k.obj + 0x60, seen, 2, 2);
        k.sockets = Data(3 * 12); Put(k.sockets + 24, 4242);                                     Sparse(k.obj + 0x70, k.sockets, 3, { 1 });
        const uintptr_t party = Data(3 * 16); Put(party + 32, g_hero);                           Sparse(k.obj + 0xC0, party, 3, { 1 });
        k.byName = Data(3 * 20); Name(k.byName + 40, "Sword"); Put(k.byName + 48, 4242);         Sparse(k.obj + 0x110, k.byName, 3, { 1 });
        const uintptr_t owners = Data(3 * 24); Put(owners + 48 + 8, g_hero);                     Sparse(k.obj + 0x160, owners, 3, { 1 });
        Slot(20, k.obj, 0);
        return k;
    };
    Row("search.value", FU, [&] {
        build();
        const int32_t want = 4242;
        const auto r = Aura::ScanForValue(Radar::DataType::Int32, Radar::ScanType::Exact, reinterpret_cast<const uint8_t*>(&want), nullptr, false, 100,
                                          Radar::RoundMode::Round, "", false, nullptr, nullptr, false);
        std::string s = "found " + std::to_string(r.candidates.size());
        for (const auto& c : r.candidates) {
            const auto& d = r.descriptors[c.descriptorIdx];
            s += "\n    " + d.fieldName + ":" + d.fieldType + "@" + std::to_string(d.fieldOffset) + " [" + std::to_string(c.elementIndex) + "] of " + std::to_string(c.containerNum) + " at " + At(c.addr);
        }
        return s;
    });
    Row("search.object", FU, [&] {
        build();
        const auto r = Aura::FindReferencesToUObject(g_hero);
        std::string s = "found " + std::to_string(r.size());
        for (const auto& m : r) s += "\n    " + m.fieldName + ":" + m.fieldType + "@" + std::to_string(m.fieldOffset) + " [" + std::to_string(m.elementIndex) + "] of " + m.innerType;
        return s;
    });
    for (const char* what : { "numbers", "bag", "sockets", "map" })
        Row(std::string("search.address.") + what, FU, [&] {
            const Kit k = build();
            const uintptr_t at = what[0] == 'n' ? k.numbers + 8 : what[0] == 'b' ? k.bag + 12 : what[0] == 's' ? k.sockets + 24 : k.byName + 48;
            std::string s = "found";
            for (const auto& m : Aura::FindInContainers(at))
                s += "\n    " + m.ownerName + "." + m.fieldName + ":" + m.fieldType + "@" + std::to_string(m.fieldOffset) + " [" + std::to_string(m.elementIndex) + "] +" + std::to_string(m.intraOffset) +
                     " of " + std::to_string(m.count) + " x " + std::to_string(m.elementSize) + " " + m.innerType + " " + m.note;
            return s;
        });
}

// ── one page of an array, for a list that is scrolled ────────────────────────────────────

static void Pages() {
    blk("PAGE: a part of an array, by each of the readers");
    struct Reader { const char* name; int32_t size; std::function<void(uintptr_t at, int i)> fill; std::function<ReadArrayResult(uintptr_t obj, int32_t off, int32_t size, int32_t from, int32_t limit)> read; };
    const std::vector<Reader> readers = {
        { "number", 4, [](uintptr_t at, int i) { Put(at, 100 + i); }, [](uintptr_t o, int32_t f, int32_t s, int32_t a, int32_t n) { return ReadArrayElements(o, f, 0, "IntProperty", s, a, n); } },
        { "name", 8, [](uintptr_t at, int i) { Name(at, "Sword", i); }, [](uintptr_t o, int32_t f, int32_t s, int32_t a, int32_t n) { return ReadArrayElements(o, f, 0, "NameProperty", s, a, n); } },
        { "object", 8, [](uintptr_t at, int i) { if (i % 2) Put(at, g_hero); }, [](uintptr_t o, int32_t f, int32_t s, int32_t a, int32_t n) { return ReadPointerArrayElements(o, f, s, a, n); } },
        { "weak", 8, [](uintptr_t at, int i) { if (i % 2) Weak(at, kHero, kHeroSerial); }, [](uintptr_t o, int32_t f, int32_t s, int32_t a, int32_t n) { return ReadWeakObjectArrayElements(o, f, s, a, n); } },
        { "string", 16, [](uintptr_t at, int i) { if (i % 2) Wide(at, L"Hello"); }, [](uintptr_t o, int32_t f, int32_t s, int32_t a, int32_t n) { return ReadStringArrayElements(o, f, "StrProperty", s, a, n); } },
        { "utf8", 16, [](uintptr_t at, int i) { if (i % 2) Narrow(at, "Hello"); }, [](uintptr_t o, int32_t f, int32_t s, int32_t a, int32_t n) { return ReadStringArrayElements(o, f, "Utf8StrProperty", s, a, n); } },
        { "soft", 0x28, [](uintptr_t at, int i) { if (i % 2) Name(at + (DynOff::bUseFProperty ? 8 : 0x10), "/Game/Map"); }, [](uintptr_t o, int32_t f, int32_t s, int32_t a, int32_t n) { return ReadSoftObjectArrayElements(o, f, s, a, n, false); } },
        { "lazy", 0x18, [](uintptr_t at, int i) { if (i % 2) Weak(at, kHero, kHeroSerial); }, [](uintptr_t o, int32_t f, int32_t s, int32_t a, int32_t n) { return ReadLazyObjectArrayElements(o, f, s, a, n); } },
        { "interface", 16, [](uintptr_t at, int i) { if (i % 2) Put(at, g_hero); }, [](uintptr_t o, int32_t f, int32_t s, int32_t a, int32_t n) { return ReadInterfaceArrayElements(o, f, s, a, n); } },
        { "fieldpath", 32, [](uintptr_t at, int i) { if (i % 2) { const uintptr_t p = Data(16); Name(p, "Health"); Name(p + 8, "Hero"); Head(at + 16, p, 2, 2); } }, [](uintptr_t o, int32_t f, int32_t s, int32_t a, int32_t n) { return ReadFieldPathArrayElements(o, f, s, a, n); } },
        { "delegate", 16, [](uintptr_t at, int i) { if (i % 2) Bound(at, kHero, kHeroSerial, "OnHit"); }, [](uintptr_t o, int32_t f, int32_t s, int32_t a, int32_t n) { return ReadDelegateArrayElements(o, f, s, a, n); } },
        { "multicast", 16, [](uintptr_t at, int i) { if (i % 2) { const uintptr_t b = Data(16); Bound(b, kHero, kHeroSerial, "OnHit"); Head(at, b, 1, 1); } }, [](uintptr_t o, int32_t f, int32_t s, int32_t a, int32_t n) { return ReadMulticastDelegateArrayElements(o, f, s, a, n); } },
        { "struct", 8, [](uintptr_t at, int i) { Put(at + 4, 100 + i); }, [](uintptr_t o, int32_t f, int32_t s, int32_t a, int32_t n) {
            return ReadStructArrayElements(o, f, Struct("Bag", 8, 4, { Prop("IntProperty", "Kind", 0, 4), Prop("IntProperty", "Amount", 4, 4) }), s, a, n); } },
    };
    for (const Reader& r : readers) {
        const std::string t = std::string("page.") + r.name;
        // An array of `count` elements, the elements from `whole` on in memory that is gone.
        const auto page = [&](int count, int32_t from, int32_t limit, int whole = -1, int32_t size = 0) {
            const size_t bytes = static_cast<size_t>(r.size) * static_cast<size_t>(whole < 0 ? count : whole);
            const uintptr_t data = whole < 0 ? Data(bytes) : Edge(0, bytes, "gone"), o = Data(0x40);
            for (int i = 0; i < (whole < 0 ? count : whole); ++i) r.fill(data + static_cast<uintptr_t>(i) * r.size, i);
            Head(o + 0x20, data, count, count);
            return Read(r.read(o, 0x20, size ? size : r.size, from, limit));
        };
        Row(t + ".first-two", FU, [&] { return page(5, 0, 2); });
        Row(t + ".middle", FU, [&] { return page(5, 2, 2); });
        Row(t + ".last", FU, [&] { return page(5, 4, 2); });
        Row(t + ".past-the-end", FU, [&] { return page(5, 5, 2); });
        Row(t + ".before-the-start", FU, [&] { return page(5, -3, 2); });
        Row(t + ".none-asked", FU, [&] { return page(5, 0, 0); });
        Row(t + ".empty", FU, [&] { return page(0, 0, 8); });
        Row(t + ".gone-from-one", FU, [&] { return page(3, 0, 8, 1); });
        Row(t + ".size-negative", FU, [&] { return page(3, 0, 8, -1, -1); });
        if (t != "page.fieldpath") Row(t + ".size-huge", FU, [&] { return page(3, 0, 8, -1, 70000); });   // the pipe refuses it for that one
        Row(t + ".header-gone", FU, [&] { return Read(r.read(Edge(0, 8, "gone"), 0, r.size, 0, 8)); });
        Row(t + ".null", FU, [&] { const uintptr_t o = Data(0x40); Head(o, 0, 3, 3); return Read(r.read(o, 0, r.size, 0, 8)); });
        Row(t + ".most", FU, [&] { std::string s = page(5000, 100, 5000); return s.substr(0, s.find('\n')); });
    }
}

// ── a class or a struct as it is described ─────────────────────────────────────────────

// A container's side, as the property it is.
static std::string Side(const std::shared_ptr<const FieldInfo>& of) {
    if (!of) return {};
    std::string s = of->TypeName + "/" + std::to_string(of->Size);
    for (const std::string* t : { &of->innerType, &of->elemType, &of->keyType, &of->valueType, &of->structType, &of->innerStructType, &of->enumName, &of->enumUnderlyingType })
        if (!t->empty()) s += " " + *t;
    for (const auto* deeper : { &of->innerOf, &of->elemOf, &of->keyOf, &of->valueOf })
        if (*deeper) s += " (" + Side(*deeper) + ")";
    return s;
}
static std::string Described(const ClassInfo& c) {
    Line l;
    l.Str("name", c.Name); l.Str("path", c.FullPath); l.Ptr("at", c.Address); l.Ptr("super", c.SuperClass); l.Str("superName", c.SuperName);
    l.Int("size", c.PropertiesSize); l.Int("superSize", c.SuperPropertiesSize); l.Int("ownFrom", c.OwnPropertiesStart, -1);
    Each(l.s, "", c.Fields, [](Line& f, const FieldInfo& i) {
        f.s += i.Name + ":" + i.TypeName + "@" + std::to_string(i.Offset) + "/" + std::to_string(i.Size);
        f.Int("dim", i.ArrayDim, 1); f.Int("flags", static_cast<int64_t>(i.PropertyFlags)); f.Str("struct", i.structType); f.Str("class", i.objClassName); f.Str("meta", i.metaClassName);
        f.Str("inner", i.innerType); f.Str("innerStruct", i.innerStructType); f.Str("innerClass", i.innerObjClass); f.Str("innerMeta", i.innerMetaClass); f.Str("innerEnum", i.innerEnumName);
        f.Str("elem", i.elemType); f.Str("elemStruct", i.elemStructType); f.Str("elemClass", i.elemObjClass); f.Str("elemMeta", i.elemMetaClass); f.Str("elemEnum", i.elemEnumName);
        f.Str("key", i.keyType); f.Str("keyStruct", i.keyStructType); f.Str("keyClass", i.keyObjClass); f.Str("keyMeta", i.keyMetaClass); f.Str("keyEnum", i.keyEnumName);
        f.Str("value", i.valueType); f.Str("valueStruct", i.valueStructType); f.Str("valueClass", i.valueObjClass); f.Str("valueMeta", i.valueMetaClass); f.Str("valueEnum", i.valueEnumName);
        f.Str("enum", i.enumName); f.Str("under", i.enumUnderlyingType); f.Int("mask", i.boolFieldMask); f.Yes("native", i.boolNative);
        f.Str("innerOf", Side(i.innerOf)); f.Str("elemOf", Side(i.elemOf)); f.Str("keyOf", Side(i.keyOf)); f.Str("valueOf", Side(i.valueOf));
    });
    return "class" + l.s;
}
static uintptr_t Flags(uintptr_t prop, uint64_t flags) { Put(prop + (DynOff::bUseFProperty ? DynOff::FPROPERTY_FLAGS : DynOff::UPROPERTY_FLAGS), flags); return prop; }

static void Classes() {
    blk("CLASS: a class or struct, and what each property adds to its line");
    const auto p = [](const char* type, int32_t size, uintptr_t a = 0, uintptr_t b = 0) { return Prop(type, "It", kAt, size, a, b); };
    const auto one = [](uintptr_t prop) { const ClassInfo& c = WalkClassEx(Class("BP_Thing_C", 0x100, { prop })); return c.Fields.size() == 1 ? Described(c).substr(Described(c).find('\n') + 1) : Described(c); };
    // The class an object is of, which is what a class-valued property points at.
    const auto classes = [] { const uintptr_t c = Meta("Class"); return c; };

    for (const char* type : { "ObjectProperty", "WeakObjectProperty", "SoftObjectProperty", "LazyObjectProperty", "InterfaceProperty" })
        Row(std::string("class.") + type, FU, [&] { return one(p(type, 8, g_heroClass)); });
    for (const char* type : { "ClassProperty", "SoftClassProperty" }) {
        const std::string t = std::string("class.") + type;
        Row(t, FU, [&] { return one(p(type, 8, classes(), g_heroClass)); });
        Row(t + ".any", FU, [&] { return one(p(type, 8, classes())); });
        Row(t + ".meta-not-a-class", FU, [&] { return one(p(type, 8, classes(), g_hero)); });
        Row(t + ".no-class", FU, [&] { return one(p(type, 8, 0, g_heroClass)); });
        Row(t + ".of-objects", FU, [&] { return one(p(type, 8, g_heroClass, g_heroClass)); });
    }
    for (const char* type : { "AssetObjectProperty", "AssetClassProperty" }) Row(std::string("class.") + type, U, [&] { return one(p(type, 0x20, classes(), g_heroClass)); });
    Row("class.object.not-a-class", FU, [&] { return one(p("ObjectProperty", 8, g_hero)); });
    Row("class.struct", FU, [&] { return one(p("StructProperty", 12, Vec())); });
    Row("class.struct.not-a-struct", FU, [&] { return one(p("StructProperty", 12, g_heroClass)); });
    Row("class.enum", FU, [&] { return one(p("EnumProperty", 1, Prop("ByteProperty", "Under", 0, 1), Color())); });
    Row("class.enum.signed", FU, [&] { return one(p("EnumProperty", 1, Prop("Int8Property", "Under", 0, 1), Color())); });
    Row("class.enum.odd-under", FU, [&] { return one(p("EnumProperty", 1, Prop("FloatProperty", "Under", 0, 4), Color())); });
    Row("class.enum.no-under", FU, [&] { return one(p("EnumProperty", 1, 0, Color())); });
    Row("class.enum.none", FU, [&] { return one(p("EnumProperty", 1)); });
    Row("class.enum.unnamed", FU, [&] { const uintptr_t e = Color(); Put(e + Grimoire::OFF_UOBJECT_NAME, kNoText); return one(p("EnumProperty", 1, 0, e)); });
    Row("class.byte", FU, [&] { return one(p("ByteProperty", 1)); });
    Row("class.byte.enum", FU, [&] { return one(p("ByteProperty", 1, Color())); });
    Row("class.bool.packed", FU, [&] { return one(Bits(p("BoolProperty", 1), 1, 0, 8, 8)); });
    Row("class.bool.native", FU, [&] { return one(Bits(p("BoolProperty", 1), 1, 0, 1, 0xFF)); });
    Row("class.bool.unknown", FU, [&] { return one(Bits(p("BoolProperty", 1), 9, 9, 9, 9)); });
    for (const char* type : { "ArrayProperty", "SetProperty", "OptionalProperty" }) {
        const std::string t = std::string("class.") + type;
        const int engines = type[0] == 'O' ? F : FU;
        const auto in = [&](const char* inner, int32_t size, uintptr_t a = 0, uintptr_t b = 0) { return one(p(type, 16, Prop(inner, "It", 0, size, a, b))); };
        Row(t + ".int", engines, [&] { return in("IntProperty", 4); });
        Row(t + ".struct", engines, [&] { return in("StructProperty", 12, Vec()); });
        Row(t + ".object", engines, [&] { return in("ObjectProperty", 8, g_heroClass); });
        Row(t + ".class", engines, [&] { return in("ClassProperty", 8, classes(), g_heroClass); });
        Row(t + ".byte-enum", engines, [&] { return in("ByteProperty", 1, Color()); });
        Row(t + ".enum", engines, [&] { return in("EnumProperty", 1, 0, Color()); });
        Row(t + ".none", engines, [&] { return one(p(type, 16)); });
        // [USMAP-NESTED-CONTAINER-2026-12-30]
        Row(t + ".wide-enum", engines, [&] { return in("EnumProperty", 4, Prop("UInt32Property", "Under", 0, 4), Color()); });
        Row(t + ".list", engines, [&] { return in("ArrayProperty", 16, Prop("StructProperty", "It", 0, 12, Vec())); });
        Row(t + ".map", engines, [&] { return in("MapProperty", 80, Prop("NameProperty", "K", 0, 8), Prop("EnumProperty", "V", 0, 2, Prop("Int16Property", "Under", 0, 2), Color())); });
    }
    const auto map = [&](uintptr_t k, uintptr_t v) { return one(p("MapProperty", 80, k, v)); };
    Row("class.map.name-int", FU, [&] { return map(Prop("NameProperty", "K", 0, 8), Prop("IntProperty", "V", 0, 4)); });
    Row("class.map.struct-struct", FU, [&] { return map(Prop("StructProperty", "K", 0, 12, Vec()), Prop("StructProperty", "V", 0, 12, Vec())); });
    Row("class.map.enum-object", FU, [&] { return map(Prop("EnumProperty", "K", 0, 1, 0, Color()), Prop("ObjectProperty", "V", 0, 8, g_heroClass)); });
    Row("class.map.class-byte", FU, [&] { return map(Prop("ClassProperty", "K", 0, 8, classes(), g_heroClass), Prop("ByteProperty", "V", 0, 1, Color())); });
    Row("class.map.object-class", FU, [&] { return map(Prop("ObjectProperty", "K", 0, 8, g_heroClass), Prop("ClassProperty", "V", 0, 8, classes(), g_heroClass)); });
    Row("class.map.no-value", FU, [&] { return map(Prop("NameProperty", "K", 0, 8), 0); });
    Row("class.map.value-not-a-property", FU, [&] { return map(Prop("NameProperty", "K", 0, 8), g_hero); });

    // The class itself: whose members, in what order, from where.
    const auto line = [] {
        const uintptr_t object = Class("Object", 0x28), actor = Class("Actor", 0x40, { Flags(Prop("IntProperty", "Team", 0x30, 4), 0x5), Prop("IntProperty", "Id", 0x28, 4) }, object);
        return Class("BP_Door_C", 0x60, { Prop("FloatProperty", "Width", 0x48, 4), Prop("FloatProperty", "Height", 0x40, 4) }, actor);
    };
    Row("class.inherited", FU, [&] { return Described(WalkClassEx(line())); });
    Row("class.inherited.plain", FU, [&] { return Described(WalkClass(line())); });
    Row("class.inherited.super-first", FU, [&] { const uintptr_t c = line(); std::ignore = WalkClass(Get(c + DynOff::USTRUCT_SUPER)); return Described(WalkClass(c)); });
    Row("class.outer", FU, [&] { const uintptr_t c = line(); Put(c + DynOff::UOBJECT_OUTER, Obj(Meta("Package"), "/Game/Door")); return Described(WalkClassEx(c)); });
    Row("class.static-array", FU, [&] { const uintptr_t f = p("IntProperty", 4); Put(f + (DynOff::bUseFProperty ? DynOff::FPROPERTY_ELEMSIZE : DynOff::UPROPERTY_ELEMSIZE) - 4, 5); return one(f); });
    Row("class.unnamed-property", FU, [&] { const uintptr_t f = p("IntProperty", 4); Put(f + (DynOff::bUseFProperty ? DynOff::FFIELD_NAME : Grimoire::OFF_UOBJECT_NAME), kNoText); return one(f); });
    Row("class.cycle", FU, [&] { const uintptr_t f = p("IntProperty", 4); Put(f + (DynOff::bUseFProperty ? DynOff::FFIELD_NEXT : DynOff::UFIELD_NEXT), f); return one(f); });
    Row("class.bare", FU, [&] { return Described(WalkClassEx(Class("Bare", 0x28))); });
    Row("class.zero", FU, [&] { return Described(WalkClassEx(0)) + Described(WalkClass(0)); });
    Row("class.gone", FU, [&] { const uintptr_t g = Edge(0, 0x20, "gone"); return Described(WalkClassEx(g)) + Described(WalkClass(g)); });
    Row("class.negative-size", FU, [&] { const uintptr_t c = Class("Odd", -4, { p("IntProperty", 4) }); return Described(WalkClassEx(c)) + "\n" + Described(WalkClass(c)); });
    for (const char* name : { "DateTime", "Timespan", "Moment" }) Row(std::string("class.engine-struct.") + name, FU, [&] { return Described(WalkClassEx(Struct(name, 8, 8, {}))); });

    // Another class at the address: what is there now.
    for (const bool plain : { false, true })
        Row(std::string("class.replaced") + (plain ? ".plain" : ""), FU, [&] {
            const uintptr_t c = line();
            const auto look = [&] { return plain ? Described(WalkClass(c)) : Described(WalkClassEx(c)); };
            const std::string was = look();
            Put(c + Grimoire::OFF_UOBJECT_NAME, FName("BP_Gate_C"));
            Members(c, { p("IntProperty", 4) });
            return look() == was ? "the old one" : look();
        });

    // A member by its name.
    Row("class.find", FU, [&] {
        const uintptr_t c = line();
        std::string s;
        const auto find = [&](const char* exact, const char* contains, const char* excluding, const char* type) {
            FieldInfo f;
            const bool ok = FindField(c, exact, contains, excluding, type, f);
            s += (ok ? f.Name + "@" + std::to_string(f.Offset) : std::string("-")) + "/" + std::to_string(FindFieldOffset(c, exact, contains, excluding, type)) + " ";
        };
        find("Width", nullptr, nullptr, nullptr); find("width", nullptr, nullptr, nullptr); find("Wid", nullptr, nullptr, nullptr); find("Wid", "eig", nullptr, nullptr);
        find(nullptr, "I", nullptr, nullptr); find(nullptr, "i", "id", nullptr); find(nullptr, "i", nullptr, "FloatProperty"); find("Team", nullptr, nullptr, "FloatProperty");
        find("Nope", "nope", nullptr, nullptr); find("", "", nullptr, nullptr); find(nullptr, nullptr, nullptr, nullptr); find("Id", "eam", nullptr, nullptr);
        return s;
    });
}

// ── a class's functions and their parameters ──────────────────────────────────────────

constexpr uint64_t kConst = 0x2, kParm = 0x80, kOut = 0x100, kReturn = 0x400, kReference = 0x08000000;
static int FlagsAt() { return DynOff::FunctionFlagsOffsetFor(g_cachedUEVersion, DynOff::bCasePreservingName); }
struct Tail { uint32_t flags; uint8_t parms; uint16_t size; uint16_t ret; };
static uintptr_t Func(const std::string& name, uintptr_t cls, const Tail& t, const std::vector<uintptr_t>& chain = {}) {
    const uintptr_t f = Obj(Meta("Function"), name, cls, 0x180), at = f + FlagsAt() + DynOff::FunctionTailShiftFor(g_cachedUEVersion);
    Put(f + FlagsAt(), t.flags); Put(at + 4, t.parms); Put(at + 6, t.size); Put(at + 8, t.ret);
    Members(f, chain);
    return f;
}
// The functions of a class, hung on the chain its fields share.
static void Functions(uintptr_t cls, const std::vector<uintptr_t>& list) {
    uintptr_t at = cls + DynOff::USTRUCT_CHILDREN;
    while (Get(at)) at = Get(at) + DynOff::UFIELD_NEXT;
    for (uintptr_t f : list) { Put(at, f); at = f + DynOff::UFIELD_NEXT; }
}
static std::string FuncText(const FunctionInfo& f) {
    Line l;
    char flags[24];
    snprintf(flags, sizeof flags, " flags=%X", f.functionFlags);
    l.s = " " + f.name + flags;
    l.Str("full", f.fullName); l.Ptr("at", f.address); l.Int("parms", f.numParms); l.Int("size", f.parmsSize); l.Int("ret", f.returnValueOffset, 0xFFFF); l.Str("returns", f.returnType); l.Ptr("via", f.viaInterface);
    Each(l.s, "", f.params, [](Line& p, const FunctionParam& i) {
        p.s += i.name + ":" + i.typeName + "@" + std::to_string(i.offset) + "/" + std::to_string(i.size);
        p.Yes("parm", i.isParm); p.Yes("out", i.isOut); p.Yes("return", i.isReturn); p.Str("struct", i.structType); p.Str("class", i.objClassName);
        for (const auto& m : i.structFields) p.s += " ." + m.name + ":" + m.typeName + "@" + std::to_string(m.offset) + "/" + std::to_string(m.size) + (m.boolFieldMask ? "&" + std::to_string(m.boolFieldMask) : "");
    });
    return "function" + l.s;
}
static std::string Listed(uintptr_t cls) {
    std::string s;
    for (const FunctionInfo& f : WalkFunctions(cls)) s += (s.empty() ? "" : "\n") + FuncText(f);
    return s.empty() ? "no functions" : s;
}
static std::string Kept(const std::vector<ParamField>& list, const std::string& pad = "\n    ") {
    static const char* const kKinds[] = { "in", "const-ref", "out", "in-out", "return" };
    std::string s;
    for (const ParamField& p : list) {
        Line l;
        l.s = pad + kKinds[static_cast<int>(p.kind)] + " " + p.name + ":" + p.typeName + "@" + std::to_string(p.offset) + "/" + std::to_string(p.size);
        l.Int("dim", p.arrayDim, 1); l.Int("flags", static_cast<int64_t>(p.flags)); l.Int("mask", p.boolMask); l.Yes("native", p.boolNative); l.Str("struct", p.structType); l.Str("class", p.objClass);
        l.Ptr("interface", p.interfaceClass); l.Str("enum", p.enumName); l.Yes("unsigned", p.enumUnsigned); l.Int("optional", p.optLayout); l.Str("optInner", p.optInnerType); l.Int("optSize", p.optInnerSize);
        for (const auto& [value, name] : p.enumEntries) l.s += " " + name + "=" + std::to_string(value);
        s += l.s + Kept(p.sub, pad + "  ");
    }
    return s;
}
static std::string Layed(uintptr_t func) {
    ParamLayout p;
    std::string why;
    Line l;
    l.Yes("ok", CaptureParamLayout(func, p, why)); l.Str("why", why); l.Ptr("at", p.func); l.Str("name", p.funcName); l.Str("class", p.className); l.Int("flags", p.functionFlags);
    l.Int("size", p.parmsSize); l.Int("parms", p.numParms); l.Int("end", p.layoutEnd); l.Yes("cut", p.truncated);
    return "layout" + l.s + Kept(p.params);
}

static void Calls() {
    blk("CALL: a class's functions, their parameters, and one kept for later");
    const auto in = [](const char* type, const char* name, int32_t off, int32_t size, uint64_t flags, uintptr_t a = 0, uintptr_t b = 0) { return Flags(Prop(type, name, off, size, a, b), flags); };
    // bool Deal(int Amount, const FVector& Where, AHero* Who, FVector& Push), with a local behind them.
    const auto deal = [&](uintptr_t cls) {
        return Func("Deal", cls, { 0x04020400, 5, 0x31, 0x30 }, {
            in("IntProperty", "Amount", 0, 4, kParm), in("StructProperty", "Where", 4, 12, kParm | kOut | kConst | kReference, Vec()), in("ObjectProperty", "Who", 0x10, 8, kParm, g_heroClass),
            in("StructProperty", "Push", 0x18, 12, kParm | kOut | kReference, Vec()), Bits(in("BoolProperty", "ReturnValue", 0x30, 1, kParm | kOut | kReturn), 1, 0, 1, 0xFF), in("IntProperty", "Local", 0x34, 4, 0) });
    };
    Row("call.list", FU, [&] {
        const uintptr_t c = Class("BP_Door_C", 0x60, { Prop("FloatProperty", "Width", 0x48, 4) });
        Functions(c, { deal(c), Func("Open", c, { 0x400, 0, 0, 0xFFFF }) });
        return Listed(c);
    });
    Row("call.list.none", FU, [&] { return Listed(Class("Bare", 0x28)); });
    Row("call.list.zero", FU, [&] { return Listed(0); });
    Row("call.list.gone", FU, [&] { return Listed(Edge(0, 0x20, "gone")); });
    Row("call.list.cycle", FU, [&] { const uintptr_t c = Class("Loop", 0x28), f = Func("Open", c, { 1, 0, 0, 0xFFFF }); Functions(c, { f }); Put(f + DynOff::UFIELD_NEXT, f); return Listed(c) + " said " + std::to_string(Said("cycle")); });
    Row("call.list.next-gone", FU, [&] {
        const uintptr_t c = Class("Loop", 0x28), f = Func("Open", c, { 1, 0, 0, 0xFFFF }), g = Edge(0, 0, "gone");
        Functions(c, { f, }); Put(f + DynOff::UFIELD_NEXT, g);
        return Listed(c);
    });
    Row("call.list.param-cycle", FU, [&] {
        const uintptr_t c = Class("Loop", 0x28), p = in("IntProperty", "Amount", 0, 4, kParm);
        Functions(c, { Func("Open", c, { 1, 1, 4, 0xFFFF }, { p }) });
        Put(p + (DynOff::bUseFProperty ? DynOff::FFIELD_NEXT : DynOff::UFIELD_NEXT), p);
        return Listed(c) + " said " + std::to_string(Said("cycle"));
    });
    Row("call.list.kinds", FU, [&] {
        const uintptr_t c = Class("Kinds", 0x28), s = Struct("Bag", 8, 4, { Bits(Prop("BoolProperty", "Open", 0, 1), 1, 0, 2, 2), Prop("IntProperty", "Amount", 4, 4) });
        Functions(c, { Func("Take", c, { 1, 6, 0x60, 0xFFFF }, { in("StructProperty", "Bag", 0, 8, kParm, s), in("StructProperty", "Odd", 8, 8, kParm, g_heroClass), in("SoftObjectProperty", "Path", 0x10, 0x28, kParm, g_heroClass),
            in("InterfaceProperty", "Face", 0x38, 16, kParm, g_heroClass), in("ObjectProperty", "NotAClass", 0x48, 8, kParm, g_hero), in("NameProperty", "Tag", 0x50, 8, kParm) }) });
        return Listed(c);
    });
    // FunctionFlags elsewhere than the version says, found by looking at the other places it has been.
    Row("call.list.other-place", FU, [&] {
        const uintptr_t c = Class("BP_Door_C", 0x60), f = Func("Open", c, { 0, 0, 0, 0 });
        const int at = DynOff::bUseFProperty ? 0x98 : 0xB0;
        Put(f + at, 0x400u); Put(f + at + 4, uint8_t(3)); Put(f + at + 6, uint16_t(24)); Put(f + at + 8, uint16_t(16));
        Functions(c, { f });
        return Listed(c);
    });
    Row("call.list.no-flags", FU, [&] { const uintptr_t c = Class("BP_Door_C", 0x60); Functions(c, { Func("Open", c, { 0, 0, 0, 0 }) }); return Listed(c); });
    Row("call.list.4.15", U, [&] { g_cachedUEVersion = 415; const uintptr_t c = Class("BP_Door_C", 0x60); Functions(c, { Func("Open", c, { 0x400, 2, 16, 8 }) }); return Listed(c); });

    // One function by its address.
    Row("call.one", FU, [&] { const uintptr_t c = Class("BP_Door_C", 0x60); FunctionInfo f; const bool ok = ResolveFunctionInfo(deal(c), f); return FuncText(f) + (ok ? " ok" : " no"); });
    for (const char* what : { "zero", "object", "gone", "classless" })
        Row(std::string("call.one.") + what, FU, [&] {
            FunctionInfo f;
            const uintptr_t at = what[0] == 'z' ? 0 : what[0] == 'o' ? g_hero : what[0] == 'g' ? Edge(0, 0, "gone") : Obj(0, "Orphan");
            return std::string(ResolveFunctionInfo(at, f) ? "ok" : "no");
        });
    // Flags that are none, and flags that did not read.
    Row("call.one.flags", FU, [&] {
        const int wasAt = DynOff::UFUNCTION_FLAGS;
        const bool was = DynOff::bUFunctionFlagsDetected;
        const uintptr_t none = Func("Open", 0, { 0, 0, 0, 0 }), some = Func("Shut", 0, { 1, 0, 0, 0xFFFF });
        std::string s;
        const auto say = [&](uintptr_t f) { FunctionInfo i; const bool ok = ResolveFunctionInfo(f, i); s += std::string(ok ? "ok" : "no") + (i.flagsRead ? " read" : " unread") + ", "; };
        say(some); say(none);   // no place decided: nothing but zeros anywhere says nothing
        DynOff::UFUNCTION_FLAGS = DynOff::bUseFProperty ? 0xB0 : 0x88;
        DynOff::bUFunctionFlagsDetected = true;
        say(none);              // decided: a zero there is the flags
        const size_t before = static_cast<size_t>(static_cast<int>(DynOff::UFUNCTION_FLAGS));
        const uintptr_t cut = Edge(0, before, "cut");   // the memory ends where its flags would be
        memcpy(B(cut), B(some), before);
        say(cut);
        DynOff::UFUNCTION_FLAGS = wasAt;
        DynOff::bUFunctionFlagsDetected = was;
        return s;
    });
    const auto ret = [](uintptr_t f) { int32_t o = -7, s = -7; const bool ok = ReadReturnSlot(f, o, s); return std::string(ok ? "ok " : "no ") + std::to_string(o) + "/" + std::to_string(s); };
    const auto lone = [&](uintptr_t prop) { return Func("Ask", 0, { 1, 1, 8, 0 }, { prop }); };
    Row("call.return", FU, [&] { return ret(deal(0)); });
    Row("call.return.none", FU, [&] { return ret(lone(in("IntProperty", "Amount", 0, 4, kParm))); });
    Row("call.return.first", FU, [&] { return ret(lone(in("IntProperty", "ReturnValue", 0, 4, kParm | kOut | kReturn))); });
    Row("call.return.negative", FU, [&] { return ret(lone(in("IntProperty", "ReturnValue", -1, 4, kParm | kOut | kReturn))); });
    Row("call.return.no-size", FU, [&] { return ret(lone(in("IntProperty", "ReturnValue", 0, 0, kParm | kOut | kReturn))); });
    Row("call.return.zero", FU, [&] { return ret(0); });
    Row("call.return.gone", FU, [&] { return ret(Edge(0, 0, "gone")); });
    Row("call.return.chain-gone", FU, [&] { const uintptr_t f = Func("Ask", 0, { 1, 1, 8, 0 }); Members(f, { }); Put(f + (DynOff::bUseFProperty ? DynOff::USTRUCT_CHILDPROPS : DynOff::USTRUCT_CHILDREN), Edge(0, 0, "gone")); return ret(f); });
    Row("call.buffer", FU, [&] {
        std::string s;
        const auto both = [&](uintptr_t f, uint16_t size) {
            const uintptr_t c = Class("BP_Door_C", 0x60);
            Functions(c, { f });
            auto list = WalkFunctions(c);
            list.at(0).parmsSize = size;
            s += std::to_string(ParamBufferSize(list.at(0))) + "/" + std::to_string(ParamBufferSize(f, size)) + " ";
        };
        both(deal(0), 0x31); both(deal(0), 8); both(deal(0), 0x100);
        both(lone(in("IntProperty", "Amount", -1, 4, kParm)), 8); both(lone(in("IntProperty", "Amount", 8, 0, kParm)), 8); both(lone(in("IntProperty", "Local", 64, 4, 0)), 8);
        both(lone(in("IntProperty", "Amount", 0x10001, 4, kParm)), 8); both(lone(in("IntProperty", "Amount", 0, 0x10001, kParm)), 8);
        both(Func("Ask", 0, { 1, 2, 8, 0 }, { in("IntProperty", "Amount", -1, 4, kParm), in("IntProperty", "ReturnValue", 24, 4, kParm | kOut | kReturn) }), 8);
        return s;
    });

    // Its parameters kept by value, for a call that is read after the function is gone.
    Row("call.kept", FU, [&] { return Layed(deal(Class("BP_Door_C", 0x60))); });
    Row("call.kept.kinds", FU, [&] {
        const uintptr_t bag = Struct("Bag", 8, 4, { Bits(Prop("BoolProperty", "Open", 0, 1), 1, 0, 2, 2), Prop("IntProperty", "Amount", 4, 4) });
        const uintptr_t sack = Struct("Sack", 12, 4, { Prop("StructProperty", "Bag", 4, 8, bag) });
        Put(sack + DynOff::USTRUCT_SUPER, Struct("Cloth", 4, 4, { Prop("IntProperty", "Weave", 0, 4) }));
        return Layed(Func("Take", g_heroClass, { 1, 7, 0x68, 0xFFFF }, { in("StructProperty", "Sack", 0, 12, kParm, sack), in("EnumProperty", "Hue", 12, 1, kParm, Prop("ByteProperty", "Under", 0, 1), Color()),
            in("ByteProperty", "Tint", 13, 1, kParm, Color()), in("ByteProperty", "Plain", 14, 1, kParm), in("InterfaceProperty", "Face", 16, 16, kParm, g_heroClass),
            in("ObjectProperty", "Who", 32, 8, kParm, g_heroClass), in("ObjectProperty", "NotAClass", 40, 8, kParm, g_hero), in("StructProperty", "NotAStruct", 48, 8, kParm, g_heroClass) }));
    });
    Row("call.kept.enum-unsigned", FU, [&] { return Layed(Func("Take", g_heroClass, { 1, 1, 2, 0xFFFF }, { in("EnumProperty", "Flags", 0, 2, kParm, Prop("UInt16Property", "Under", 0, 2), Color()) })); });
    Row("call.kept.optional", F, [&] { return Layed(Func("Take", g_heroClass, { 1, 1, 8, 0xFFFF }, { in("OptionalProperty", "Maybe", 0, 8, kParm, Prop("IntProperty", "Maybe", 0, 4)) })); });
    Row("call.kept.static-array", FU, [&] { const uintptr_t p = in("IntProperty", "Four", 8, 4, kParm); Put(p + (DynOff::bUseFProperty ? DynOff::FPROPERTY_ELEMSIZE : DynOff::UPROPERTY_ELEMSIZE) - 4, 4); return Layed(Func("Take", g_heroClass, { 1, 1, 24, 0xFFFF }, { p })); });
    Row("call.kept.none", FU, [&] { return Layed(Func("Open", g_heroClass, { 1, 0, 0, 0xFFFF })); });
    Row("call.kept.locals-only", FU, [&] { return Layed(Func("Open", g_heroClass, { 1, 0, 0, 0xFFFF }, { in("IntProperty", "Local", 0, 4, 0) })); });
    Row("call.kept.not-a-function", FU, [&] { return Layed(g_hero); });
    for (const auto& [name, off, size] : { std::tuple{ "negative", -1, 4 }, { "far", 0x10001, 4 }, { "edge", 0x10000, 4 }, { "no-size", 0, 0 }, { "huge", 0, 0x10001 } })
        Row(std::string("call.kept.") + name, FU, [&, o = off, z = size] { return Layed(lone(in("IntProperty", "Amount", o, z, kParm))); });
    Row("call.kept.nested", FU, [&] {   // deeper than is kept
        uintptr_t s = Struct("S0", 4, 4, { Prop("IntProperty", "V", 0, 4) });
        for (int i = 1; i <= 5; ++i) s = Struct("S" + std::to_string(i), 4, 4, { Prop("StructProperty", "In", 0, 4, s) });
        return Layed(lone(in("StructProperty", "Deep", 0, 4, kParm, s)));
    });
    Row("call.kept.nested.just", FU, [&] {
        uintptr_t s = Struct("S0", 4, 4, { Prop("IntProperty", "V", 0, 4) });
        for (int i = 1; i <= 3; ++i) s = Struct("S" + std::to_string(i), 4, 4, { Prop("StructProperty", "In", 0, 4, s) });
        return Layed(lone(in("StructProperty", "Deep", 0, 4, kParm, s)));
    });
    for (const int members : { 255, 256, 300 })
        Row("call.kept.members." + std::to_string(members), FU, [&] {
            std::vector<uintptr_t> m;
            for (int i = 0; i < members; ++i) m.push_back(Prop("IntProperty", "V", i * 4, 4));
            const std::string s = Layed(lone(in("StructProperty", "Wide", 0, members * 4, kParm, Struct("Wide", members * 4, 4, m))));
            return s.substr(0, s.find('\n')) + " x" + std::to_string(std::count(s.begin(), s.end(), '\n'));
        });

    // The text of a string a call gave back.
    const auto strings = [&](const std::vector<int32_t>& own, const std::function<void(uintptr_t)>& fill, size_t size = 0x60) {
        const uintptr_t f = Func("Say", 0, { 1, 6, 0x60, 0x50 }, { in("StrProperty", "Given", 0, 16, kParm), in("StrProperty", "Filled", 16, 16, kParm | kOut), in("Utf8StrProperty", "Narrow", 32, 16, kParm | kOut),
            in("IntProperty", "Count", 48, 4, kParm | kOut), in("StrProperty", "Local", 56, 16, kOut), in("StrProperty", "ReturnValue", 80, 16, kParm | kOut | kReturn) });
        const uintptr_t b = Data(0x60);
        if (fill) fill(b);
        std::string s = "strings";
        for (const StringResult& r : ReadStringResultsFor(f, B(b), size, own)) s += "\n    " + r.name + "@" + std::to_string(r.offset) + " '" + r.text + "'" + (r.read ? "" : " not read");
        return s;
    };
    const auto said = [](uintptr_t b) { Wide(b, L"in"); Wide(b + 16, L"out"); Narrow(b + 32, "narrow"); Wide(b + 56, L"local"); Wide(b + 80, L"back"); };
    Row("call.text", FU, [&] { return strings({}, said); });
    Row("call.text.own", FU, [&] { return strings({ 16, 80 }, said); });
    Row("call.text.empty", FU, [&] { return strings({}, {}); });
    Row("call.text.terminator", FU, [&] { return strings({}, [](uintptr_t b) { Wide(b + 80, L""); }); });
    Row("call.text.freed", FU, [&] { return strings({}, [](uintptr_t b) { Head(b + 80, Edge(0, 0, "gone"), 5, 5); }); });
    Row("call.text.short-buffer", FU, [&] { return strings({}, said, 0x5F); });
    check("call.text: no buffer, no strings", ReadStringResultsFor(g_hero, nullptr, 0x60, {}).empty());

    // Who a recorded function is, now and when it fired.
    const auto who = [](const FunctionDescription& d) {
        static const char* const kStates[] = { "live", "unloaded", "recycled", "unnamed" };
        Line l;
        l.s = kStates[static_cast<int>(d.state)];
        l.Str("name", d.name); l.Str("class", d.className); l.Int("flags", d.functionFlags); l.Int("parms", d.numParms); l.Int("size", d.parmsSize); l.Yes("widget-known", d.widgetKnown); l.Yes("widget", d.isWidget);
        return l.s;
    };
    const auto fired = [&](const std::function<void(uintptr_t f, uintptr_t cls)>& after, bool captured = true, const char* cls = "BP_Door_C", bool widget = false) {
        const uintptr_t base = Class("UserWidget", 0x30), mid = Class("Menu", 0x30, {}, base), c = Class(cls, 0x60, {}, widget ? mid : 0), f = Func("Open", c, { 0x400, 2, 24, 16 });
        Slot(30, f, 0);
        FunctionCaptureSetup setup;
        setup.flagsOffset = setup.tailOffset = FlagsAt();
        setup.widgetBases = { base };
        SetFunctionCapture(setup);
        Linie::FuncIdentity id;
        if (captured) id.captured = CaptureFunctionIdentity(f, id);
        Line l;
        l.Int("ret", id.returnValueOffset, 0xFFFF); l.Ptr("outer", static_cast<uintptr_t>(id.outer));
        if (after) after(f, c);
        return who(DescribeFunction(f, id)) + " |" + l.s;
    };
    const auto unload = [](uintptr_t, uintptr_t) { Slot(30, 0, 0); };
    Row("call.fired", FU, [&] { return fired({}); });
    Row("call.fired.never-read", FU, [&] { return fired({}, false); });
    Row("call.fired.unloaded", FU, [&] { return fired(unload); });
    Row("call.fired.unloaded.widget", FU, [&] { return fired(unload, true, "WBP_Menu_C", true); });
    Row("call.fired.unloaded.never-read", FU, [&] { return fired(unload, false); });
    Row("call.fired.renamed", FU, [&] { return fired([](uintptr_t f, uintptr_t) { Name(f + Grimoire::OFF_UOBJECT_NAME, "Close"); }); });
    Row("call.fired.renumbered", FU, [&] { return fired([](uintptr_t f, uintptr_t) { Name(f + Grimoire::OFF_UOBJECT_NAME, "Open", 3); }); });
    Row("call.fired.other-class", FU, [&] { return fired([](uintptr_t f, uintptr_t) { Put(f + DynOff::UOBJECT_OUTER, g_heroClass); }); });
    Row("call.fired.other-class-number", FU, [&] { return fired([](uintptr_t, uintptr_t c) { Name(c + Grimoire::OFF_UOBJECT_NAME, "BP_Door_C", 5); }); });
    Row("call.fired.classless", FU, [&] { return fired([](uintptr_t f, uintptr_t) { Put(f + DynOff::UOBJECT_OUTER, uintptr_t(0)); }); });
    Row("call.fired.not-a-function", FU, [&] { return fired([](uintptr_t f, uintptr_t) { Put(f + Grimoire::OFF_UOBJECT_CLASS, Meta("DelegateFunction")); }); });
    Row("call.fired.not-a-function.never-read", FU, [&] { return fired([](uintptr_t f, uintptr_t) { Put(f + Grimoire::OFF_UOBJECT_CLASS, Meta("DelegateFunction")); }, false); });
    // Enumerators told apart by a number at the end.
    const auto tier = [] { return Enum("ETier", { { "ETier::Tier_1", 1 }, { "ETier::Tier_2", 2 }, { "ETier::Tier_0", 3 }, { "ETier::Tier", 4 }, { "ETier::ETier_MAX", 5 } }); };
    for (const int value : { 1, 2, 3, 4, 5, 6 })
        Row("enum.numbered." + std::to_string(value), FU, [&] { return One("EnumProperty", 1, [=](uintptr_t at) { *B(at) = static_cast<uint8_t>(value); }, Prop("ByteProperty", "Under", 0, 1), tier()); });
    Row("enum.numbered.kept", FU, [&] { return Layed(Func("Take", g_heroClass, { 1, 1, 1, 0xFFFF }, { in("EnumProperty", "Tier", 0, 1, kParm, Prop("ByteProperty", "Under", 0, 1), tier()) })); });
    Row("enum.numbered.preserving", FU, [&] { DynOff::bCasePreservingName = true; DynOff::FNAME_NUMBER = 8; return One("EnumProperty", 1, [=](uintptr_t at) { *B(at) = 0; }, Prop("ByteProperty", "Under", 0, 1), Enum("ETier", { { "ETier::Tier_1", 0 } })); });
    Row("enum.numbered.four-byte-names", F, [&] {   // a name of 4 bytes has no number beside it
        DynOff::FNAME_SIZE_MEASURED = 4; DynOff::bFNameSizeProbed = true;
        return One("EnumProperty", 1, [=](uintptr_t at) { *B(at) = 1; }, Prop("ByteProperty", "Under", 0, 1), tier());
    });
    Row("name.four-byte-names", F, [&] {   // ...nor has a field's own name, or a value: another field follows each
        DynOff::FNAME_SIZE_MEASURED = 4; DynOff::bFNameSizeProbed = true;
        const uintptr_t a = Prop("NameProperty", "Tag", kAt, 4), b = Prop("NameProperty", "Kind", kAt + 4, 4);
        for (uintptr_t p : { a, b }) Put(p + DynOff::FFIELD_NAME + 4, 0x41);
        const uintptr_t obj = Obj(Class("BP_Thing_C", 0x60, { a, b }), "Thing");
        Put(obj + kAt, FName("Sword")); Put(obj + kAt + 4, FName("Blade"));
        return Walk(obj);
    });
    Row("call.key", FU, [&] {
        const uintptr_t c = Class("BP_Door_C", 0x60), f = Func("Open", c, { 1, 0, 0, 0 });
        Name(f + Grimoire::OFF_UOBJECT_NAME, "Open", 2);
        const auto key = [&](uintptr_t at) {
            int32_t i = -1, n = -1;
            uint64_t o = 1;
            Linie::NameKey k;
            const bool one = ReadFunctionKey(at, i, n, o), two = ReadNameKey(at, k);
            Linie::FuncIdentity id;
            return std::string(one ? "yes " : "no ") + (two ? "yes " : "no ") + std::to_string(n) + " " + At(static_cast<uintptr_t>(o)) + " " + std::to_string(k.fnNum) + (NameKeyMatches(k, "BP_Door_C", "Open_1") ? " its" : " another's") +
                   (NameKeyMatches(k, "BP_Door_C", "Open") ? " its" : " another's") + (NameKeyMatches(k, "BP_Gate_C", "Open_1") ? " its" : " another's") + (CaptureFunctionIdentity(at, id) ? " captured" : " not") + "\n";
        };
        const uintptr_t orphan = Func("Open", 0, { 1, 0, 0, 0 }), lost = Func("Open", Edge(0, 0, "gone"), { 1, 0, 0, 0 });
        return key(f) + key(orphan) + key(lost) + key(0) + key(Edge(0, 0, "gone too"));
    });
}

// ── a kept parameter block, decoded ─────────────────────────────────────────────────────

static const char* MarkText(SnapMark m) {
    static const char* const k[] = { "", " (now)", " (gone)", " (missing)", " (header)", " (raw)" };
    return k[static_cast<int>(m)];
}
static std::string Shown(const SnapValue& v) {
    std::string s = "'" + v.text + "'" + MarkText(v.mark);
    for (const SnapValue& m : v.sub) s += " <" + Shown(m) + ">";
    return s;
}
static SnapDecodeCtx LiveCtx() {
    SnapDecodeCtx c;
    c.fname = [](int32_t i, int32_t n) { return i == kNoText ? std::string() : Serie::GetString(i, n); };
    c.object = [](uintptr_t p, std::string& n, std::string& cls) {
        if (p != g_hero && p != g_dying) return false;
        n = GetName(p); cls = GetName(GetClass(p));
        return true;
    };
    c.weak = [](int32_t i, int32_t s) { return ResolveWeakObjectPtr(i, s); };
    c.garbageTag = [](uintptr_t t, int32_t i) { return WeakTargetGarbageTag(t, i); };
    return c;
}

static void Snapshots() {
    blk("SNAP: each type, out of a copy of the parameter block");
    using More = std::function<void(ParamField& f)>;
    using Ctx = std::function<void(SnapDecodeCtx& c)>;
    const auto snap = [](const char* type, int32_t size, const Fill& fill = {}, const More& more = {}, const Ctx& ctx = {}, int32_t len = -1) {
        ParamLayout l;
        ParamField f;
        f.name = "It"; f.typeName = type; f.offset = 8; f.size = size;
        if (more) more(f);
        l.params.push_back(f);
        const int32_t whole = 8 + std::max(size, 1) * std::max(f.arrayDim, 1);
        const uintptr_t b = Data(static_cast<size_t>(whole) + 8);
        memset(B(b), 0xEE, 8);   // what lies around the value is not it
        memset(B(b) + whole, 0xEE, 8);
        if (fill) fill(b + 8);
        SnapDecodeCtx c = LiveCtx();
        if (ctx) ctx(c);
        const auto v = DecodeParamSnapshot(l, B(b), static_cast<uint32_t>(len < 0 ? whole : len), false, c);
        return v.size() == 1 ? Shown(v[0]) : "values: " + std::to_string(v.size());
    };
    const auto hero = [](uintptr_t at) { Put(at, g_hero); };
    for (const char* type : { "ObjectProperty", "ClassProperty", "InterfaceProperty" }) {
        const std::string t = std::string("snap.") + type;
        const int32_t size = type[0] == 'I' ? 16 : 8;
        Row(t, F, [&] { return snap(type, size, hero); });
        Row(t + ".null", F, [&] { return snap(type, size); });
        Row(t + ".gone", F, [&] { return snap(type, size, [](uintptr_t at) { Put(at, uintptr_t(0x123456789A0)); }); });
        Row(t + ".unasked", F, [&] { return snap(type, size, hero, {}, [](SnapDecodeCtx& c) { c.object = nullptr; }); });
    }
    Row("snap.weak", F, [&] { return snap("WeakObjectProperty", 8, [](uintptr_t at) { Weak(at, kHero, kHeroSerial); }); });
    Row("snap.weak.null", F, [&] { return snap("WeakObjectProperty", 8); });
    Row("snap.weak.stale", F, [&] { return snap("WeakObjectProperty", 8, [](uintptr_t at) { Weak(at, kHero, 5); }); });
    Row("snap.weak.dying", F, [&] { return snap("WeakObjectProperty", 8, [](uintptr_t at) { Weak(at, kDying, kDyingSerial); }); });
    Row("snap.weak.unasked", F, [&] { return snap("WeakObjectProperty", 8, [](uintptr_t at) { Weak(at, kHero, kHeroSerial); }, {}, [](SnapDecodeCtx& c) { c.weak = nullptr; }); });
    Row("snap.name", F, [&] { return snap("NameProperty", 8, [](uintptr_t at) { Name(at, "Sword", 3); }); });
    Row("snap.name.unnumbered", F, [&] { return snap("NameProperty", 4, [](uintptr_t at) { Put(at, FName("Sword")); }); });
    Row("snap.name.unasked", F, [&] { return snap("NameProperty", 8, [](uintptr_t at) { Name(at, "Sword", 3); }, {}, [](SnapDecodeCtx& c) { c.fname = nullptr; }); });
    Row("snap.name.number-at-8", F, [&] { DynOff::FNAME_NUMBER = 8; return snap("NameProperty", 12, [](uintptr_t at) { Name(at, "Sword", 77); Put(at + 8, 3); }); });
    for (const char* type : { "SoftObjectProperty", "SoftClassProperty" }) {
        const std::string t = std::string("snap.") + type;
        const auto path = [](const char* pkg, const char* asset, int32_t sub) { return [=](uintptr_t at) { Name(at + 8, pkg); Name(at + 16, asset); Head(at + 24, sub ? 0x1000 : 0, sub, sub); }; };
        Row(t, F, [&] { return snap(type, 0x28, path("/Game/Map", "Map", 0)); });
        Row(t + ".sub-path", F, [&] { return snap(type, 0x28, path("/Game/Map", "Map", 25)); });
        Row(t + ".terminator-only", F, [&] { return snap(type, 0x28, path("/Game/Map", "Map", 1)); });
        Row(t + ".no-asset", F, [&] { return snap(type, 0x28, path("/Game/Map", "None", 0)); });
        Row(t + ".null", F, [&] { return snap(type, 0x28, path("None", "None", 25)); });
        Row(t + ".one-name", F, [&] { return snap(type, 0x28, [](uintptr_t at) { Name(at + 0x10, "/Game/Map.Map"); Head(at + 0x18, 0x1000, 25, 25); }, {}, [](SnapDecodeCtx& c) { c.softTopLevel = 0; c.softPathOffset = 0x10; }); });
        Row(t + ".wider-names", F, [&] { return snap(type, 0x30, [](uintptr_t at) { Name(at + 8, "/Game/Map"); Name(at + 20, "Map"); Head(at + 32, 0x1000, 9, 9); }, {}, [](SnapDecodeCtx& c) { c.fnameSize = 12; c.softPathOffset = 8; }); });
        Row(t + ".too-small-for-a-sub-path", F, [&] { return snap(type, 0x20, [](uintptr_t at) { Name(at + 8, "/Game/Map"); Name(at + 16, "Map"); }, {}, [](SnapDecodeCtx& c) { c.softPathOffset = 8; }); });
        Row(t + ".unasked", F, [&] { return snap(type, 0x28, path("/Game/Map", "Map", 0), {}, [](SnapDecodeCtx& c) { c.fname = nullptr; }); });
        Row(t + ".4.22", U, [&] { return snap(type, 0x28, [](uintptr_t at) { Name(at + 0x10, "/Game/Map.Map"); Head(at + 0x18, 0x1000, 25, 25); }); });
    }
    for (const char* type : { "AssetObjectProperty", "AssetClassProperty" }) {
        const std::string t = std::string("snap.") + type;
        Row(t, U, [&] { return snap(type, 0x20, [](uintptr_t at) { Head(at + 0x10, 0x1000, 20, 20); }); });
        Row(t + ".null", U, [&] { return snap(type, 0x20); });
        Row(t + ".terminator-only", U, [&] { return snap(type, 0x20, [](uintptr_t at) { Head(at + 0x10, 0x1000, 1, 1); }); });
        Row(t + ".no-data", U, [&] { return snap(type, 0x20, [](uintptr_t at) { Head(at + 0x10, 0, 20, 20); }); });
    }
    Row("snap.lazy", F, [&] { return snap("LazyObjectProperty", 0x1C, [](uintptr_t at) { Guid(at + 0xC, 1, 2, 3, 4); }, {}, [](SnapDecodeCtx& c) { c.lazyGuidOffset = 0xC; }); });
    Row("snap.lazy.asked", FU, [&] { return snap("LazyObjectProperty", 0x18, [](uintptr_t at) { Guid(at + 8, 1, 2, 3, 4); }); });
    for (const char* type : { "StrProperty", "Utf8StrProperty", "AnsiStrProperty", "ArrayProperty", "MulticastInlineDelegateProperty", "MulticastDelegateProperty" }) {
        Row(std::string("snap.") + type, F, [&] { return snap(type, 16, [](uintptr_t at) { Head(at, 0x1000, 5, 8); }); });
        Row(std::string("snap.") + type + ".empty", F, [&] { return snap(type, 16); });
    }
    for (const char* type : { "MulticastInlineDelegateProperty", "MulticastDelegateProperty" }) {
        Row(std::string("snap.") + type + ".checked", F, [&] { return snap(type, 24, [](uintptr_t at) { Head(at, 0x77, 7, 7); Head(at + 8, 0x1000, 5, 8); }); });
        Row(std::string("snap.") + type + ".odd-size", F, [&] { return snap(type, 20, [](uintptr_t at) { Head(at, 0x1000, 5, 8); }); });
    }
    for (const char* type : { "SetProperty", "MapProperty" }) {
        Row(std::string("snap.") + type, F, [&] { return snap(type, 80, [](uintptr_t at) { Sparse(at, 0x1000, 5, { 1, 2 }); }); });
        Row(std::string("snap.") + type + ".compact", F, [&] { DynOff::bCompactSets = true; return snap(type, 48, [](uintptr_t at) { Head(at, 0x1000, 5, 8); }); });
        Row(std::string("snap.") + type + ".small", F, [&] { return snap(type, 0x30, [](uintptr_t at) { Head(at, 0x1000, 5, 8); }); });
    }
    Row("snap.text", F, [&] { return snap("TextProperty", 16, [](uintptr_t at) { Put(at, uintptr_t(0x1000)); }); });
    Row("snap.text.empty", F, [&] { return snap("TextProperty", 16); });
    Row("snap.delegate", F, [&] { return snap("DelegateProperty", 16, [](uintptr_t at) { Bound(at, kHero, kHeroSerial, "OnHit"); }); });
    Row("snap.delegate.checked", F, [&] { return snap("DelegateProperty", 24, [](uintptr_t at) { Put(at, uint64_t(0x4500000009)); Bound(at + 8, kHero, kHeroSerial, "OnHit"); }); });
    Row("snap.delegate.unbound", F, [&] { return snap("DelegateProperty", 16); });
    Row("snap.delegate.stale", F, [&] { return snap("DelegateProperty", 16, [](uintptr_t at) { Bound(at, kHero, 5, "OnHit"); }); });
    Row("snap.delegate.dying", F, [&] { return snap("DelegateProperty", 16, [](uintptr_t at) { Bound(at, kDying, kDyingSerial, "OnHit"); }); });
    Row("snap.delegate.odd-size", F, [&] { return snap("DelegateProperty", 20, [](uintptr_t at) { Bound(at, kHero, kHeroSerial, "OnHit"); }); });
    Row("snap.delegate.unasked", F, [&] { return snap("DelegateProperty", 16, [](uintptr_t at) { Bound(at, kHero, kHeroSerial, "OnHit"); }, {}, [](SnapDecodeCtx& c) { c.object = nullptr; c.weak = nullptr; }); });
    Row("snap.sparse", F, [&] { return snap("MulticastSparseDelegateProperty", 1, [](uintptr_t at) { *B(at) = 1; }); });

    const auto bits = [](uint8_t mask, bool native) { return [=](ParamField& f) { f.boolMask = mask; f.boolNative = native; }; };
    for (const int value : { 0, 4, 2 }) {
        const auto put = [=](uintptr_t at) { *B(at) = static_cast<uint8_t>(value); };
        Row("snap.bool.packed." + std::to_string(value), F, [&] { return snap("BoolProperty", 1, put, bits(4, false)); });
        Row("snap.bool.native." + std::to_string(value), F, [&] { return snap("BoolProperty", 1, put, bits(0, true)); });
        Row("snap.bool.unknown." + std::to_string(value), F, [&] { return snap("BoolProperty", 1, put, bits(0, false)); });
    }
    const auto color = [](ParamField& f) { f.enumName = "EColor"; f.enumEntries = { { 0, "Red" }, { 1, "Green" }, { 255, "MAX" }, { -1, "Less" } }; };
    for (const char* type : { "EnumProperty", "ByteProperty" })
        for (const int size : { 1, 2, 8 })
            for (const int value : { 1, 7, -1 })
                Row(std::string("snap.") + type + "." + std::to_string(size) + "." + std::to_string(value), F, [&] { return snap(type, size, [=](uintptr_t at) { const int64_t v = value; memcpy(B(at), &v, static_cast<size_t>(size)); }, color); });
    Row("snap.EnumProperty.2.max", F, [&] { return snap("EnumProperty", 2, [](uintptr_t at) { Put(at, uint16_t(65535)); }, [](ParamField& f) { f.enumName = "EHigh"; f.enumEntries = { { 65535, "Max" } }; }); });
    Row("snap.EnumProperty.2.unsigned", F, [&] { return snap("EnumProperty", 2, [](uintptr_t at) { Put(at, uint16_t(0x8001)); }, [](ParamField& f) { f.enumName = "EHigh"; f.enumUnsigned = true; f.enumEntries = { { 65535, "Max" } }; }); });
    for (const char* type : { "EnumProperty", "ByteProperty" }) Row(std::string("snap.") + type + ".unnamed", F, [&] { return snap(type, 1, [](uintptr_t at) { *B(at) = 7; }); });

    const auto part = [](const char* name, const char* type, int32_t off, int32_t size) { ParamField f; f.name = name; f.typeName = type; f.offset = off; f.size = size; return f; };
    const auto bag = [&](ParamField& f) { f.structType = "Bag"; f.sub = { part("Amount", "IntProperty", 0, 4), part("Who", "ObjectProperty", 8, 8), part("Far", "IntProperty", 40, 4), part("Before", "IntProperty", -4, 4), part("Across", "IntProperty", 14, 4) }; };
    Row("snap.struct", F, [&] { return snap("StructProperty", 16, [](uintptr_t at) { Put(at, 7); Put(at + 8, g_hero); }, bag); });
    Row("snap.struct.bare", F, [&] { return snap("StructProperty", 4, [](uintptr_t at) { Put(at, 7); }); });
    Row("snap.array", F, [&] { return snap("IntProperty", 4, [](uintptr_t at) { for (int i = 0; i < 8; ++i) Put(at + i * 4, i); }, [](ParamField& f) { f.arrayDim = 8; }); });
    Row("snap.array.nine", F, [&] { return snap("IntProperty", 4, [](uintptr_t at) { for (int i = 0; i < 9; ++i) Put(at + i * 4, i); }, [](ParamField& f) { f.arrayDim = 9; }); });
    Row("snap.array.cut", F, [&] { return snap("IntProperty", 4, {}, [](ParamField& f) { f.arrayDim = 9; }, {}, 8 + 35); });
    Row("snap.array.whole", F, [&] { return snap("IntProperty", 4, {}, [](ParamField& f) { f.arrayDim = 9; }, {}, 8 + 36); });
    Row("snap.array.of-structs", F, [&] { return snap("StructProperty", 16, [](uintptr_t at) { Put(at, 7); Put(at + 16, 8); Put(at + 24, g_hero); }, [&](ParamField& f) { bag(f); f.arrayDim = 2; }); });
    Row("snap.array.no-size", F, [&] { return snap("IntProperty", 0, {}, [](ParamField& f) { f.arrayDim = 2; }); });
    Row("snap.no-size", F, [&] { return snap("IntProperty", 0); });
    Row("snap.cut", F, [&] { return snap("IntProperty", 4, {}, {}, {}, 11); });
    Row("snap.starts-past", F, [&] { return snap("IntProperty", 4, {}, {}, {}, 8); });
    Row("snap.negative", F, [&] { return snap("IntProperty", 4, {}, [](ParamField& f) { f.offset = -4; }); });
    Row("snap.unknown", F, [&] { return snap("OddProperty", 4, [](uintptr_t at) { Put(at, 0x04030201); }); });
    Row("snap.unknown.32", F, [&] { return snap("OddProperty", 32, [](uintptr_t at) { *B(at + 31) = 0xAB; }); });
    Row("snap.unknown.33", F, [&] { return snap("OddProperty", 33, [](uintptr_t at) { *B(at + 31) = 0xAB; }); });
    Row("snap.no-copy", F, [&] { ParamLayout l; l.params.push_back(part("It", "IntProperty", 0, 4)); return Shown(DecodeParamSnapshot(l, nullptr, 8, false, LiveCtx())[0]); });
    for (const bool after : { false, true })
        Row(std::string("snap.which-way.") + (after ? "after" : "before"), F, [&] {
            ParamLayout l;
            for (const ParamKind k : { ParamKind::In, ParamKind::ConstRef, ParamKind::Out, ParamKind::InOut, ParamKind::Return }) { l.params.push_back(part("It", "IntProperty", 0, 4)); l.params.back().kind = k; }
            const uintptr_t b = Data(4);
            Put(b, 9);
            std::string s;
            for (const SnapValue& v : DecodeParamSnapshot(l, B(b), 4, after, LiveCtx())) s += Shown(v) + " ";
            return s;
        });

    // A TOptional: whether it is set, by each of the ways there are to say so.
    const auto maybe = [&](const char* inner, int32_t innerSize, int32_t size, const Fill& fill) {
        const OptionalLayoutInfo r = ResolveOptionalLayout(Prop("OptionalProperty", "It", 0, size, Prop(inner, "It", 0, innerSize)), size, "");
        return snap("OptionalProperty", size, fill, [&](ParamField& f) { f.optLayout = static_cast<uint8_t>(r.layout); f.optInnerType = r.innerType; f.optInnerSize = r.innerSize; });
    };
    Row("snap.optional.int", F, [&] { return maybe("IntProperty", 4, 8, [](uintptr_t at) { Put(at, 7); *B(at + 4) = 1; }); });
    Row("snap.optional.int.unset", F, [&] { return maybe("IntProperty", 4, 8, [](uintptr_t at) { Put(at, 7); }); });
    Row("snap.optional.name", F, [&] { return maybe("NameProperty", 8, 8, [](uintptr_t at) { Name(at, "Sword"); }); });
    Row("snap.optional.name.unset", F, [&] { return maybe("NameProperty", 8, 8, [](uintptr_t at) { Put(at, -1); }); });
    Row("snap.optional.string", F, [&] { return maybe("StrProperty", 16, 16, [](uintptr_t at) { Head(at, 0x1000, 5, 8); }); });
    Row("snap.optional.string.unset", F, [&] { return maybe("StrProperty", 16, 16, [](uintptr_t at) { Head(at, 0, 0, -1); }); });
    Row("snap.optional.text", F, [&] { return maybe("TextProperty", 16, 16, [](uintptr_t at) { Put(at, uintptr_t(0x1000)); }); });
    Row("snap.optional.text.unset", F, [&] { return maybe("TextProperty", 16, 16, {}); });
    Row("snap.optional.object", F, [&] { return maybe("ObjectProperty", 8, 16, [](uintptr_t at) { Put(at, g_hero); *B(at + 8) = 1; }); });
    Row("snap.optional.odd", F, [&] { return maybe("IntProperty", 4, 32, [](uintptr_t at) { Put(at, 7); }); });

    // Which load of a function a copy is of.
    Row("snap.arm", F, [&] {
        const auto layout = std::make_shared<ParamLayout>();
        layout->params.push_back(part("It", "IntProperty", 0, 4));
        std::vector<Linie::ArmView> arms(3);
        arms[0].index = 0; arms[0].state = Linie::ArmLayoutState::Read; arms[0].layout = layout;
        arms[1].index = 5; arms[1].state = Linie::ArmLayoutState::Failed; arms[1].why = "no parameters";
        arms[2].index = 1; arms[2].state = Linie::ArmLayoutState::Doubtful; arms[2].layout = layout;
        const uintptr_t b = Data(4);
        Put(b, 9);
        std::string s;
        for (const uint32_t arm : { 0u, 1u, 2u, 5u, 9u }) {
            const SlotDecode d = DecodeSlot(arms, arm, B(b), 4, false, LiveCtx());
            s += std::to_string(arm) + ": state " + std::to_string(static_cast<int>(d.state)) + " '" + d.why + "' " + (d.layout == layout.get() ? "its layout" : d.layout ? "another" : "none");
            for (const SnapValue& v : d.values) s += " " + Shown(v);
            s += "\n";
        }
        return s;
    });
}

// ── what is measured once, on the game's own classes ─────────────────────────────────────────────────

static void Measures() {
    blk("MEASURE: a name's size, a soft path's shape, a function's tail, and a class's interfaces");
    int at = 0;
    const auto put = [&](uintptr_t obj) { Slot(at++, obj, 0); return obj; };
    const auto ready = [&] { at = 40; DynOff::bOffsetsProbeRan = true; DynOff::bOffsetsValidated = true; };

    // A name's size, on NameProperty fields.
    const auto names = [&](const std::vector<int32_t>& sizes, bool preserving = false) {
        ready();
        DynOff::bCasePreservingName = preserving;
        std::vector<uintptr_t> props;
        for (int32_t s : sizes) { props.push_back(Prop("NameProperty", "Tag", 0, s)); props.push_back(Prop("IntProperty", "Id", 0, 4)); }
        if (DynOff::bUseFProperty) put(Class("Tagged", 0x40, props));
        else for (uintptr_t p : props) put(p);
        const int one = DynOff::SizeofFName();
        const int asked = FNameSize();
        return std::to_string(one) + " then " + std::to_string(asked) + ", kept " + std::to_string(DynOff::FNAME_SIZE_MEASURED.load()) + (DynOff::bFNameSizeProbed ? " probed" : "") + (Said("no agreed NameProperty") ? " warned" : "");
    };
    Row("measure.name-size.none", FU, [&] { return names({}); });
    Row("measure.name-size.4", FU, [&] { return names({ 4, 4, 4, 4 }); });
    Row("measure.name-size.5", FU, [&] { return names({ 4, 4, 4, 4, 4 }); });
    Row("measure.name-size.8", FU, [&] { return names({ 8, 8, 8, 8, 8, 8 }); });
    Row("measure.name-size.odd", FU, [&] { return names({ 9, 9, 9, 9, 9, 9 }); });
    Row("measure.name-size.most", FU, [&] { return names({ 8, 4, 4, 4, 4, 4, 4 }); });
    Row("measure.name-size.split", FU, [&] { return names({ 8, 8, 8, 4, 4, 4, 4, 4, 4 }); });
    Row("measure.name-size.preserving", FU, [&] { return names({ 12, 12, 12, 12, 12 }, true); });
    Row("measure.name-size.unready", FU, [&] { const int s = FNameSize(); return std::to_string(s) + (DynOff::bFNameSizeProbed ? " probed" : " not probed"); });
    Row("measure.name-size.on-structs", F, [&] {
        ready();
        std::vector<uintptr_t> p;
        for (int i = 0; i < 6; ++i) p.push_back(Prop("NameProperty", "Tag", 0, 4));
        put(Struct("Tagged", 4, 4, p)); put(Obj(Meta("Package"), "Other"));
        return std::to_string(FNameSize());
    });

    // How a name is aligned, on a struct that is one name.
    const auto align = [&](const std::vector<std::tuple<const char*, int32_t, int32_t>>& list, const char* meta = "ScriptStruct") {
        ready();
        for (const auto& [name, size, a] : list) put(Record(meta, name, size, {}, 0, a));
        const int got = FNameAlignment();
        return std::to_string(got) + ", kept " + std::to_string(DynOff::FNAME_ALIGN_MEASURED.load()) + (Said("no single-FName") ? " warned" : "");
    };
    Row("measure.name-align.none", FU, [&] { return align({}); });
    for (const char* s : { "CollisionProfileName", "PrimaryAssetType", "GameplayTag" }) Row(std::string("measure.name-align.") + s, FU, [&] { return align({ { s, 8, 8 } }); });
    Row("measure.name-align.first-wins", FU, [&] { return align({ { "GameplayTag", 8, 4 }, { "CollisionProfileName", 8, 8 } }); });
    Row("measure.name-align.next-best", FU, [&] { return align({ { "CollisionProfileName", 16, 8 }, { "GameplayTag", 8, 8 }, { "PrimaryAssetType", 8, 4 } }); });
    Row("measure.name-align.a-second-one", FU, [&] { return align({ { "GameplayTag", 8, 8 }, { "GameplayTag", 8, 4 } }); });
    Row("measure.name-align.a-class", FU, [&] { return align({ { "GameplayTag", 8, 8 } }, "Class"); });

    // A soft path, on its own struct.
    const auto path = [&](const std::vector<uintptr_t>& props, int32_t size, const char* meta = "ScriptStruct") {
        put(Record(meta, "SoftObjectPath", size, props, 0, 8));
        const uintptr_t v = Data(0x40);
        Name(v + 8, "/Game/Map"); Name(v + 16, "Map"); Wide(v + 24, L"Sub");
        const uintptr_t cls = Class("BP_Thing_C", 0x60, { Prop("SoftObjectProperty", "It", kAt, 8 + size, g_heroClass) }), obj = Obj(cls, "Thing");
        memcpy(B(obj + kAt), B(v), 0x38);
        const std::string shown = Walk(obj);
        return shown + "\n    top " + std::to_string(DynOff::SOFTPATH_TOPLEVEL_MEASURED.load()) + " size " + std::to_string(DynOff::SOFTPATH_SIZE_MEASURED.load()) + " sub " + std::to_string(DynOff::SOFTPATH_SUBPATH_OFFSET.load()) + "/" +
               std::to_string(DynOff::SOFTPATH_SUBPATH_WIDTH.load()) + (DynOff::bSoftPathProbed ? " probed" : "") + (Said("not measured") ? " warned" : "");
    };
    const auto sub = [](const char* type, int32_t off) { return Prop(type, "SubPathString", off, 16); };
    const auto top = [] { return Prop("StructProperty", "AssetPath", 0, 16); };
    const auto flat = [] { return Prop("NameProperty", "AssetPathName", 0, 8); };
    Row("measure.path.top", F, [&] { ready(); return path({ top(), sub("StrProperty", 16) }, 0x20); });
    Row("measure.path.sub-first", F, [&] { ready(); return path({ sub("StrProperty", 16), top() }, 0x20); });
    Row("measure.path.utf8", F, [&] { ready(); return path({ top(), sub("Utf8StrProperty", 16) }, 0x20); });
    Row("measure.path.flat", F, [&] { ready(); return path({ flat(), sub("StrProperty", 8) }, 0x18); });
    Row("measure.path.flat-by-version", F, [&] { ready(); g_cachedUEVersion = 427; return path({}, 0x18); });
    Row("measure.path.no-members", F, [&] { ready(); return path({}, 0x20); });
    Row("measure.path.no-sub", F, [&] { ready(); return path({ top() }, 0x20); });
    for (const int32_t off : { 0, 0x30, 0x31, 17 }) Row("measure.path.sub-at." + std::to_string(off), F, [&] { ready(); return path({ top(), sub("StrProperty", off) }, off == 0x30 || off == 0x31 ? 0x50 : 0x20); });
    Row("measure.path.after-eight", F, [&] { ready(); std::vector<uintptr_t> p; for (int i = 0; i < 8; ++i) p.push_back(Prop("IntProperty", "Pad", 0, 4)); p.push_back(top()); return path(p, 0x20); });
    Row("measure.path.eighth", F, [&] { ready(); std::vector<uintptr_t> p; for (int i = 0; i < 7; ++i) p.push_back(Prop("IntProperty", "Pad", 0, 4)); p.push_back(flat()); return path(p, 0x20); });
    Row("measure.path.a-class", F, [&] { ready(); return path({ flat() }, 0x20, "Class"); });
    Row("measure.path.first-one", F, [&] { ready(); put(Struct("SoftObjectPath", 0x18, 8, { flat() })); return path({ top() }, 0x20); });
    Row("measure.path.unready", F, [&] { at = 40; return path({ flat() }, 0x20); });

    // Where a function keeps its flags and its parameter count.
    const auto vote = [&](int count, int flagsAt, int tailAt, int liars = 0, bool measured = false) {
        ready();
        DynOff::bOffsetsValidated = measured;
        const uintptr_t c = Class("BP_Door_C", 0x60);
        for (int i = 0; i < count; ++i) {
            const uintptr_t f = Obj(Meta("Function"), "F" + std::to_string(i), c, 0x180);
            std::vector<uintptr_t> p;
            for (int k = 0; k <= i % 3; ++k) p.push_back(Flags(Prop("IntProperty", "P", k * 4, 4), kParm));
            Members(f, p);
            Put(f + flagsAt, 0x400u); Put(f + tailAt + 4, static_cast<uint8_t>(i < liars ? 99 : i % 3 + 1)); Put(f + tailAt + 6, static_cast<uint16_t>((i % 3 + 1) * 4));
            put(f);
        }
        const int got = FunctionFlagsOffset();
        char b[160];
        snprintf(b, sizeof b, "flags +%X extra %d tail %d%s%s%s", got, static_cast<int>(DynOff::UFUNCTION_TAIL_EXTRA), DynOff::UFUNCTION_TAIL_MEASURED.load(), DynOff::bUFunctionFlagsDetected ? " decided" : "", Said("inconclusive") ? " inconclusive" : "", Said("does not fit") ? " does not fit" : "");
        return std::string(b);
    };
    const auto here = []() -> int { return FlagsAt(); };
    Row("measure.tail.no-functions", FU, [&] { return vote(0, 0xB0, 0xB0); });
    Row("measure.tail.no-functions.measured", FU, [&] { return vote(0, 0xB0, 0xB0, 0, true); });
    Row("measure.tail.seven", FU, [&] { return vote(7, here(), here()); });
    Row("measure.tail.eight", FU, [&] { return vote(8, here(), here()); });
    Row("measure.tail.eight.measured", FU, [&] { return vote(8, here(), here(), 0, true); });
    Row("measure.tail.two-lie", FU, [&] { return vote(8, here(), here(), 2); });
    Row("measure.tail.three-lie", FU, [&] { return vote(8, here(), here(), 3); });
    Row("measure.tail.of-twenty.eight-lie", FU, [&] { return vote(20, here(), here(), 8); });
    Row("measure.tail.of-twenty.nine-lie", FU, [&] { return vote(20, here(), here(), 9); });
    Row("measure.tail.later", FU, [&] { return vote(12, here() + 8, here() + 8); });
    Row("measure.tail.extra", FU, [&] { return vote(12, here(), here() + 4); });
    Row("measure.tail.4.15", U, [&] { g_cachedUEVersion = 415; return vote(12, here(), here() + 2); });
    Row("measure.tail.4.15-is-4.22", U, [&] { g_cachedUEVersion = 415; return vote(12, 0x98, 0x98); });
    Row("measure.tail.unready", FU, [&] { const int f = FunctionFlagsOffset(); return std::to_string(f) + (DynOff::bUFunctionFlagsDetected ? " decided" : " open"); });
    Row("measure.tail.reset", FU, [&] { std::string s = vote(8, here(), here()); ResetFunctionFlagsVote(); return s + " then " + std::to_string(static_cast<int>(DynOff::UFUNCTION_FLAGS)) + "/" + std::to_string(static_cast<int>(DynOff::UFUNCTION_TAIL_EXTRA)) + "/" + std::to_string(DynOff::UFUNCTION_TAIL_MEASURED.load()) + (DynOff::bUFunctionFlagsDetected ? " decided" : " open"); });

    // A version somebody asks for, against that tail.
    const auto fits = [&](unsigned version) {
        static const char* const k[] = { "fits", "contradicts", "unmeasured" };
        const OverrideTailCheck r = CheckVersionOverrideTail(version);
        return std::to_string(version) + " " + (static_cast<size_t>(r.verdict) < 3 ? k[static_cast<size_t>(r.verdict)] : "?") + " " + std::to_string(r.versionBase) + "/" + std::to_string(r.measuredBase) + (OverrideInForceContradicted(version, true) ? " noted" : "") + (OverrideInForceContradicted(version, false) ? " noted without one" : "") + "; ";
    };
    for (const bool measured : { false, true })
        Row(std::string("measure.override") + (measured ? ".measured" : ""), FU, [&] { vote(12, here(), here(), 0, measured); return fits(415) + fits(417) + fits(418) + fits(422) + fits(427) + fits(500) + fits(504); });
    Row("measure.override.4.15", U, [&] { g_cachedUEVersion = 415; vote(12, here(), here() + 2); return fits(415) + fits(418) + fits(422) + fits(504); });
    Row("measure.override.unready", FU, [&] { return fits(415) + fits(504); });
    Row("measure.override.too-few", FU, [&] { vote(4, here(), here()); return fits(415) + fits(504); });
    Row("measure.override.loaded-later", FU, [&] {
        vote(4, here(), here());
        const int kept = DynOff::UFUNCTION_TAIL_MEASURED;
        const bool was = DynOff::bUFunctionFlagsDetected;
        const uintptr_t c = Class("BP_More_C", 0x60);
        for (int i = 0; i < 8; ++i) put(Func("G" + std::to_string(i), c, { 0x400, 1, 4, 0xFFFF }, { Flags(Prop("IntProperty", "P", 0, 4), kParm) }));
        return std::to_string(kept) + (was ? " decided " : " open ") + fits(415) + fits(504);
    });
    Row("measure.override.held", FU, [&] { vote(12, here(), here()); DynOff::bOffsetsProbeRan = false; return fits(415) + fits(504); });

    // The parameter shapes the vote is taken on.
    Row("measure.shapes", FU, [&] {
        ready();
        const uintptr_t c = Class("BP_Door_C", 0x60);
        const auto p = [](int32_t off, int32_t size, uint64_t flags) { return Flags(Prop("IntProperty", "P", off, size), flags); };
        for (const auto& chain : std::vector<std::vector<uintptr_t>>{ { p(0, 4, kParm), p(8, 8, kParm | kOut), p(4, 4, kParm), p(32, 4, 0) }, {}, { p(0, 4, 0) }, { p(-1, 4, kParm) }, { p(0, 0, kParm) }, { p(0x10000, 0x10000, kParm) }, { p(0x10001, 4, kParm) }, { p(0, 0x10001, kParm) } })
            put(Func("F" + std::to_string(at), c, { 1, 0, 0, 0 }, chain));
        put(g_hero); put(Obj(0, "Orphan"));
        std::string s;
        for (const auto& shape : SampleParamShapes(64)) s += At(shape.f) + " " + std::to_string(shape.count) + " to " + std::to_string(shape.end) + "; ";
        return s + "of one: " + std::to_string(SampleParamShapes(1).size());
    });

    // The interfaces of a class, and the functions it has through them.
    const auto faces = [](uintptr_t cls, int32_t where, const std::vector<std::tuple<uintptr_t, int32_t, uint8_t>>& list, int32_t num = -1, int32_t max = -1) {
        const uintptr_t t = Data(list.size() * 16 + 16);
        for (size_t i = 0; i < list.size(); ++i) { Put(t + i * 16, std::get<0>(list[i])); Put(t + i * 16 + 8, std::get<1>(list[i])); Put(t + i * 16 + 12, std::get<2>(list[i])); }
        const int32_t n = num < 0 ? static_cast<int32_t>(list.size()) : num;
        Head(cls + where, t, n, max < 0 ? n : max);
    };
    const auto world = [&](const std::function<void(uintptr_t comp, uintptr_t face)>& fill) {
        ready();
        const uintptr_t pkg = put(Obj(Meta("Package"), "/Script/Engine"));
        const uintptr_t comp = put(Class("ActorComponent", 0x40)), face = put(Class("Interface_AssetUserData", 0x28));
        Put(comp + DynOff::UOBJECT_OUTER, pkg); Put(face + DynOff::UOBJECT_OUTER, pkg);
        if (fill) fill(comp, face);
        const bool ok = ClassInterfacesMeasured();
        std::string s = std::string(ok ? "measured " : "not measured ") + std::to_string(DynOff::UCLASS_INTERFACES.load());
        for (const ImplementedInterface& i : ClassInterfaces(comp)) s += " " + At(i.cls) + "+" + std::to_string(i.pointerOffset) + (i.byK2 ? " by a Blueprint" : "");
        return s;
    };
    const auto someFace = [] { return Class("Interface_Other", 0x28); };
    Row("measure.faces", FU, [&] { return world([&](uintptr_t c, uintptr_t f) { faces(c, 0xD0, { { someFace(), 0, 1 }, { f, 0x28, 0 } }); }); });
    Row("measure.faces.none", FU, [&] { return world({}); });
    Row("measure.faces.not-it", FU, [&] { return world([&](uintptr_t c, uintptr_t) { faces(c, 0xD0, { { someFace(), 0, 0 } }); }); });
    Row("measure.faces.far-pointer", FU, [&] { return world([&](uintptr_t c, uintptr_t f) { faces(c, 0xD0, { { f, 0x10000, 0 } }); }); });
    Row("measure.faces.too-far-pointer", FU, [&] { return world([&](uintptr_t c, uintptr_t f) { faces(c, 0xD0, { { f, 0x10001, 0 } }); }); });
    Row("measure.faces.negative-pointer", FU, [&] { return world([&](uintptr_t c, uintptr_t f) { faces(c, 0xD0, { { f, -8, 0 } }); }); });
    Row("measure.faces.odd-flag", FU, [&] { return world([&](uintptr_t c, uintptr_t f) { faces(c, 0xD0, { { f, 0, 2 } }); }); });
    Row("measure.faces.one-odd", FU, [&] { return world([&](uintptr_t c, uintptr_t f) { faces(c, 0xD0, { { f, 0, 0 }, { 0, 0, 0 } }); }); });
    Row("measure.faces.max-below-num", FU, [&] { return world([&](uintptr_t c, uintptr_t f) { faces(c, 0xD0, { { f, 0, 0 }, { f, 0, 0 } }, 2, 1); }); });
    Row("measure.faces.max-huge", FU, [&] { return world([&](uintptr_t c, uintptr_t f) { faces(c, 0xD0, { { f, 0, 0 } }, 1, 100000); }); });
    Row("measure.faces.data-gone", FU, [&] { return world([&](uintptr_t c, uintptr_t) { Head(c + 0xD0, Edge(0, 0, "gone"), 1, 1); }); });
    Row("measure.faces.later-loaded", FU, [&] { ready(); const bool a = ClassInterfacesMeasured(); return std::string(a ? "measured" : "open") + " " + world([&](uintptr_t c, uintptr_t f) { faces(c, 0xD0, { { f, 0, 0 } }); }); });
    Row("measure.faces.functions", FU, [&] {
        uintptr_t door = 0, bag = 0;
        const std::string s = world([&](uintptr_t c, uintptr_t f) {
            faces(c, 0xD0, { { f, 0, 0 } });
            const uintptr_t root = Class("Interface", 0x28), use = Class("Interface_Use", 0x28, {}, root), pull = Class("Interface_Pull", 0x28, {}, use), base = Class("Prop", 0x40);
            Functions(root, { Func("ExecuteUbergraph", root, { 1, 0, 0, 0xFFFF }) });
            Functions(use, { Func("Use", use, { 1, 0, 0, 0xFFFF }), Func("Open", use, { 2, 0, 0, 0xFFFF }) });
            Functions(pull, { Func("Pull", pull, { 1, 0, 0, 0xFFFF }) });
            Functions(base, { Func("Open", base, { 1, 0, 0, 0xFFFF }) });
            door = Class("BP_Door_C", 0x60, {}, base);
            faces(door, 0xD0, { { pull, 0x20, 0 } });
            bag = Struct("Bag", 8, 4, {});
            faces(bag, 0xD0, { { use, 0, 0 } });
        });
        std::string t = s;
        for (const FunctionInfo& f : WalkInterfaceFunctions(door)) t += "\n" + FuncText(f);
        return t + "\nof a struct: " + std::to_string(WalkInterfaceFunctions(bag).size()) + ", of nothing: " + std::to_string(WalkInterfaceFunctions(0).size());
    });
}

// ── words ──────────────────────────────────────────────────────────────────────────────────────────────────────

static std::string Quoted(const std::string& s) { return "'" + (s.size() > 60 ? s.substr(0, 40) + "...' x" + std::to_string(s.size()) : s + "'"); }
// A string's text, and whether the value could be read at all: the two must agree on what is missing.
static std::string Spoken(const char* type, uintptr_t at) {
    return Quoted(ReadStringPropertyAt(type, at, 0)) + (StringValueReadable(type, at) ? " readable" : " unreadable");
}
static void EnumLayout(int nameSize, int valueSize, int stride) {
    DynOff::UENUM_VALUE_SIZE = valueSize;
    DynOff::UENUM_PAIR_STRIDE = stride;
    DynOff::bEnumNamesNewContainer = nameSize != 0;
}
static std::string Entries(uintptr_t e) {
    const auto list = GetEnumEntries(e);
    std::string s = std::to_string(list.size()) + ":";
    for (size_t i = 0; i < list.size() && i < 6; ++i) s += " " + list[i].name + "=" + std::to_string(list[i].value);
    return s;
}
static FieldInfo Member(const char* type, const char* name, int32_t off, int32_t size, uint8_t mask = 0) {
    FieldInfo f{};
    f.TypeName = type; f.Name = name; f.Offset = off; f.Size = size; f.boolFieldMask = mask;
    return f;
}

static void Words() {
    blk("WORDS: names, strings, texts and enumerators, and where each stops being one");
    Row("word.name", FU, [] {
        const uintptr_t p = Data(0x40);
        Name(p, "Sword"); Name(p + 8, "Sword", 1); Name(p + 16, "Sword", 12); Name(p + 24, "None", 3); Put(p + 32, 5000);
        std::string s;
        for (int off = 0; off <= 40; off += 8) s += Quoted(ReadFNameAt(p, off)) + " ";
        return s + "| of nothing " + Quoted(ReadFNameAt(0, 8));
    });
    Row("word.name.edge", FU, [] {   // the number is past the end: the text still reads
        const uintptr_t p = Edge(0, 4, "edge"), none = Edge(0, 0, "gone");
        Put(p, FName("Sword"));
        return Quoted(ReadFNameAt(p, 0)) + " " + Quoted(ReadFNameAt(none, 0));
    });
    Row("word.name.preserving", FU, [] {   // UE 4 and 5.0: the number after the display index; 5.1 on: before it
        DynOff::bCasePreservingName = true;
        const uintptr_t p = Data(0x40);
        Put(p, FName("Sword")); Put(p + 4, FName("SWORD")); Put(p + 8, 3);
        DynOff::FNAME_NUMBER = 8;
        const std::string s = Quoted(ReadFNameAt(p, 0));
        Put(p + 4, 5);
        DynOff::FNAME_NUMBER = 4;
        return s + " " + Quoted(ReadFNameAt(p, 0));
    });
    Row("word.object", FU, [] {
        const uintptr_t o = Obj(g_heroClass, "Sword");
        std::string s = Quoted(GetName(o)) + " again " + Quoted(GetName(o));
        Name(o + Grimoire::OFF_UOBJECT_NAME, "Shield", 4);   // the address is another object's now
        s += " then " + Quoted(GetName(o)) + " of nothing " + Quoted(GetName(0)) + " gone " + Quoted(GetName(Edge(0, 0, "gone")));
        Put(o + Grimoire::OFF_UOBJECT_INDEX, 321);
        return s + " index " + std::to_string(GetIndex(o)) + " of nothing " + std::to_string(GetIndex(0)) + " gone " + std::to_string(GetIndex(Edge(0, 0, "gone")));
    });
    Row("word.object.four-byte-names", FU, [] {   // what follows the name is not its number
        DynOff::FNAME_SIZE_MEASURED = 4; DynOff::bFNameSizeProbed = true;
        const uintptr_t o = Obj(g_heroClass, "Sword");
        Put(o + Grimoire::OFF_UOBJECT_NAME + 4, 9);
        return Quoted(GetName(o));
    });
    Row("word.full", FU, [] {
        const uintptr_t pkg = Obj(Meta("Package"), "Pkg"), map = Obj(Meta("World"), "Map", pkg), level = Obj(Meta("Level"), "Level", map), door = Obj(g_heroClass, "Door", level);
        const uintptr_t lost = Obj(g_heroClass, "Lost", Edge(0, 0, "gone")), self = Obj(g_heroClass, "Self");
        const uintptr_t odd = Obj(g_heroClass, "Odd", pkg), inOdd = Obj(g_heroClass, "InOdd", odd);
        Put(odd + Grimoire::OFF_UOBJECT_NAME, kNoText);
        Put(self + DynOff::UOBJECT_OUTER, self);
        std::string s;
        for (uintptr_t o : { pkg, map, level, door, lost, inOdd, odd, uintptr_t(0) }) s += Quoted(GetFullName(o)) + " ";
        const std::string loop = GetFullName(self);
        return s + "loop of " + std::to_string(std::count(loop.begin(), loop.end(), 'S'));
    });
    for (const char* type : { "StrProperty", "Utf8StrProperty", "AnsiStrProperty" }) {
        const std::string t = std::string("word.string.") + type;
        const int w = type[0] == 'S' ? 2 : 1;
        Row(t, FU, [=] {
            const uintptr_t at = Data(0x20), text = Data(0x5000);
            const auto fill = [&](int n) { for (int i = 0; i < n; ++i) if (w == 2) Put<wchar_t>(text + i * 2, L'a'); else Put<char>(text + i, 'a'); };
            std::string s;
            const auto one = [&](const char* what, uintptr_t data, int32_t num) { Head(at, data, num, num); s += std::string(what) + " " + Spoken(type, at) + "\n"; };
            fill(8300);
            one("zero", text, 0); one("zero, no data", 0, 0); one("one", text, 1); one("two", text, 2); one("negative", text, -1);
            one("longest", text, 8192); one("too long", text, 8193); one("no data", 0, 5); one("data gone", Edge(0, 0, "gone"), 5);
            one("data half gone", Edge(0, 4, "half"), 5); one("data to the last byte", Edge(0, static_cast<size_t>(5) * w, "full"), 5);
            Put<char>(text + 3 * w, 0); if (w == 2) Put<char>(text + 7, 0);
            one("ends early", text, 9);
            return s + "no header " + Spoken(type, Edge(0, 8, "short")) + " of nothing " + Spoken(type, 0);
        });
    }
    Row("word.string.other", FU, [] {
        const uintptr_t at = Data(0x20), name = Data(8), text = Data(0x20), badText = Data(8);
        Wide(at, L"Hello"); Name(name, "Sword"); Text(text, L"Press Start"); Put(badText, Edge(0, 0, "gone"));
        return "as int " + Spoken("IntProperty", at) + ", name " + Spoken("NameProperty", name) + ", name gone " + Spoken("NameProperty", Edge(0, 0, "gone2"))
             + ", text " + Spoken("TextProperty", text) + ", text null " + Spoken("TextProperty", Data(8)) + ", text's data gone " + Spoken("TextProperty", badText)
             + ", text gone " + Spoken("TextProperty", Edge(0, 0, "gone3")) + ", wide " + Quoted(ReadFStringAt(at, 0)) + Quoted(ReadFStringAt(at - 8, 8)) + Quoted(ReadFStringAt(0, 8))
             + ", text " + Quoted(ReadFTextStringAt(text - 8, 8)) + Quoted(ReadFTextStringAt(0, 8));
    });
    // Where in a text's data its string may be.
    Row("word.text.where", FU, [] {
        std::string s = "inline:";
        for (int off = 0; off <= 0xA0; off += 4) {
            const uintptr_t at = Data(8), t = Data(0x140);
            Put(at, t);
            Wide(t + off, L"Start");
            if (ReadFTextStringAt(at, 0) == "Start") { char b[8]; snprintf(b, sizeof b, " %X", off); s += b; }
        }
        s += "\nbehind a pointer:";
        for (int off = 0; off <= 0xA0; off += 8)
            for (int in = 0; in <= 0x28; in += 8) {
                const uintptr_t at = Data(8), t = Data(0x140), inner = Data(0x60);
                Put(at, t);
                Put(t + off, inner);
                Narrow(inner + in, "Start");
                if (ReadFTextStringAt(at, 0) == "Start") { char b[12]; snprintf(b, sizeof b, " %X:%X", off, in); s += b; }
            }
        return s;
    });
    Row("word.text.first", FU, [] {   // in the data before behind a pointer, and the first of two
        const uintptr_t at = Data(8), t = Data(0x140), inner = Data(0x40);
        Put(at, t); Put(t + 8, inner); Wide(inner, L"Pointed"); Wide(t + 0x28, L"Source"); Wide(t + 0x40, L"Later");
        std::string s = Quoted(ReadFTextStringAt(at, 0));
        Head(t + 0x28, 0, 0, 0);   // FText::GetEmpty's
        return s + " " + Quoted(ReadFTextStringAt(at, 0));
    });
    // [FTEXT-DISPLAYED-2026-12-23] The text a history DISPLAYS, in the layouts the engine sources declare. A vtable is a
    // table of functions in a module; an empty key of UE 5.0 to 5.4 points into the module too, at an empty string.
    static const void* const kTable[] = { reinterpret_cast<const void*>(&GetModuleHandleW), reinterpret_cast<const void*>(&GetModuleHandleW) };
    static const wchar_t kEmptyKey[8] = {};
    const auto kVt = [] { return reinterpret_cast<uintptr_t>(kTable); };
    const auto counted = [](const wchar_t* s) { const uintptr_t b = Data(0x18); Put(b, 1); Wide(b + 8, s); return b; };   // FRefCountedDisplayString, 5.4 on
    const auto shared = [](const wchar_t* s) { const uintptr_t b = Data(0x10); Wide(b, s); return b; };                   // TSharedPtr<FString>, up to 5.3
    const auto read = [](uintptr_t t) { const uintptr_t at = Data(8); Put(at, t); return Quoted(ReadFTextStringAt(at, 0)); };
    Row("word.text.translated", FU, [=] {   // the translation, not the source beside it
        std::string s;
        const uintptr_t v56 = Data(0x38); Put(v56, kVt()); Put(v56 + 8, 1); Wide(v56 + 0x20, L"SAVE"); Put(v56 + 0x30, counted(L"Speichern"));
        s += "5.6 " + read(v56);
        const uintptr_t v55 = Data(0x30); Put(v55, kVt()); Put(v55 + 8, 1); Wide(v55 + 0x18, L"SAVE"); Put(v55 + 0x28, counted(L"Speichern"));
        s += " 5.5 " + read(v55);
        const uintptr_t key = Data(0x20); memcpy(B(key), L"MENU_SAVE", 20);
        const uintptr_t v54 = Data(0x40); Put(v54, kVt()); Put(v54 + 8, 1); Put(v54 + 0x10, key); Put(v54 + 0x18, key); Put(v54 + 0x20, 0x9E3779B97F4A7C15ull);
        Wide(v54 + 0x28, L"SAVE"); Put(v54 + 0x38, counted(L"Speichern"));
        s += " 5.4 " + read(v54);
        const uintptr_t v50 = Data(0x50); Put(v50, kVt()); Put(v50 + 0x10, key); Put(v50 + 0x18, 0x9E3779B9u); Put(v50 + 0x20, key); Put(v50 + 0x28, 0x7F4A7C15u);
        Wide(v50 + 0x30, L"SAVE"); Put(v50 + 0x40, shared(L"Speichern"));
        s += " 5.0 " + read(v50);
        const uintptr_t none = reinterpret_cast<uintptr_t>(kEmptyKey);   // FText::FromString, and a key without a namespace
        Put(v54 + 0x10, none); s += " no namespace " + read(v54); Put(v54 + 0x18, none); s += read(v54);
        Put(v50 + 0x10, none); s += read(v50); Put(v50 + 0x20, none); s += read(v50);
        // 5.6 leaves the bytes after the revision as they were: here an address in the code.
        Put(v56 + 0x10, reinterpret_cast<uintptr_t>(kTable[0])); s += " stale " + read(v56); Put(v56 + 0x10, kVt()); s += read(v56);
        const uintptr_t v4 = Data(0x38); Put(v4, kVt()); Put(v4 + 8, shared(L"Speichern")); Put(v4 + 0x18, kVt()); Wide(v4 + 0x28, L"SAVE");
        s += " 4.27 " + read(v4);
        Put(v56 + 0x30, uintptr_t(0)); Put(v4 + 8, uintptr_t(0));
        s += " untranslated " + read(v56) + read(v4);
        Put(v56 + 0x30, Edge(0, 0, "gone"));
        Put(v55 + 0x20, 0ull); Put(v55 + 0x18, 0ull);
        return s + " gone " + read(v56) + " no source " + read(v55);
    });
    Row("word.text.formatted", FU, [=] {   // what follows a formatted text's string is its pattern, not a translation
        const uintptr_t t = Data(0x48), fmt = Data(0x40), patternText = Data(0x38);
        Put(patternText, kVt()); Put(patternText + 8, 1); Wide(patternText + 0x20, L"{0} left");
        Put(fmt, 1); Put(fmt + 8, patternText); Put(fmt + 0x10, 18); Put(fmt + 0x14, 18); Wide(fmt + 0x18, L"{0} left");
        Put(t, kVt()); Put(t + 8, 1); Wide(t + 0x18, L"3 left"); Put(t + 0x28, fmt);
        std::string s = read(t);
        Put<int32_t>(t + 0x18 + 12, 7 * 4 + 4096);   // FText::Format reserves room for its arguments
        return s + " with room " + read(t);
    });
    Row("word.text.generated.4", FU, [=] {   // UE4 keeps the shown text AFTER the history: a zone or a currency code comes first
        const auto lock = [](uintptr_t at) { Put(at, ~0ull); Put(at + 8, -1); Put(at + 12, 0); };
        std::string s;
        const uintptr_t date = Data(0x90); Put(date, kVt()); Put(date + 0x18, kVt()); Wide(date + 0x38, L"Asia/Tokyo"); Wide(date + 0x58, L"1 May"); lock(date + 0x68);
        s += "date " + read(date);
        const uintptr_t cost = Data(0xD0); Put(cost, kVt()); Put(cost + 0x18, kVt()); Wide(cost + 0x88, L"USD"); Wide(cost + 0x98, L"$5.00"); lock(cost + 0xA8);
        s += " cost " + read(cost);
        Put(cost + 8, shared(L"5,00 $"));
        return s + " persisted " + read(cost);
    });
    Row("word.text.table", FU, [=] {   // a string table entry's text, not its key
        std::string s;
        const auto entry = [&](const wchar_t* source, uintptr_t display) { const uintptr_t e = Data(0x40); Put(e, Data(8)); Put(e + 8, Data(8)); Wide(e + 0x10, source); Put(e + 0x20, display); return e; };
        for (const int at : { 0x18, 0x10 }) {   // 5.6; 5.0 to 5.5
            const uintptr_t t = Data(at + 0x10), ref = Data(0x60);
            Put(t, kVt()); Put(t + 8, 1); Put(t + at, ref); Put(t + at + 8, Data(0x18));
            Put(ref + 0x20, entry(L"Attack", 0)); Put(ref + 0x30, at == 0x18 ? counted(L"Angriff") : shared(L"Angriff"));
            s += (at == 0x18 ? "5.6 " : " 5.0 ") + read(t);
            Put(ref + 0x30, uintptr_t(0));
            s += " not asked for yet " + read(t);
        }
        const auto counts = [&](uintptr_t of) { const uintptr_t c = of - 0x10; Put(c, kVt()); Put(c + 8, 1); Put(c + 12, 2); return c; };
        const auto inBlock = [&](size_t n) { return Data(n + 0x10) + 0x10; };   // an object right after its counts
        {   // 5.8: one pointer fewer in front, and no translation in the entry
            const uintptr_t t = Data(0x28), ref = inBlock(0x60), e = inBlock(0x28);
            Put(t, kVt()); Put(t + 8, 1); Put(t + 0x18, ref); Put(t + 0x20, counts(ref));
            Put(ref, counts(ref)); Name(ref + 8, "Menu"); Put(ref + 0x10, 0x536D8); Put(ref + 0x14, 2); Put(ref + 0x18, e); Put(ref + 0x20, counts(e));
            Put(e, Data(8)); Put(e + 8, Data(8)); Wide(e + 0x10, L"Attack"); Put(e + 0x20, 0x536D8);
            s += " 5.8 not asked for yet " + read(t);
            Put(ref + 0x28, counted(L"Angriff"));
            s += " " + read(t);
        }
        const uintptr_t late = Data(0x28), ref = Data(0x60);   // 4.22 to 4.27
        Put(late, kVt()); Put(late + 8, kVt()); Put(late + 0x18, ref); Wide(ref + 0x20, L"MENU_ATTACK"); Put(ref + 0x30, entry(L"Attack", shared(L"Angriff")));
        s += " 4.27 " + read(late);
        for (const int at : { 0x38, 0x30 }) {   // 4.19 to 4.21; 4.18
            const uintptr_t t = Data(0x70);
            Put(t, kVt()); Put(t + 8, kVt()); Wide(t + 0x20, L"MENU_ATTACK"); Put(t + at, entry(L"Attack", at == 0x38 ? shared(L"Angriff") : 0));
            s += (at == 0x38 ? " 4.21 " : " 4.18 ") + read(t);
            Put(t + at, uintptr_t(0));
            s += " unloaded " + read(t);
        }
        return s;
    });
    Row("word.text.neighbour", FU, [=] {   // [FTEXT-NEIGHBOR-GARBAGE] the next object in the heap is not this text's
        const uintptr_t t = Data(0x100);
        Put(t, kVt()); Put(t + 8, 1); Put(t + 0x40, kVt()); Wide(t + 0x60, L"The next text");
        std::string s = "empty " + read(t);
        const uintptr_t own = Data(0x100), pointers = Data(0x20);
        Put(own, kVt()); Put(own + 8, 1); Put(pointers, kVt()); Head(own + 0x80, pointers, 8, 8);
        return s + " a pointer's bytes " + read(own);
    });
    Row("word.text.transformed", FU, [=] {   // a text in capitals: its string, then the text it was made from
        const uintptr_t source = Data(0x50); Put(source, kVt()); Put(source + 8, 4); Put(source + 12, 0x1F3); Wide(source + 0x30, L"Save");
        const uintptr_t t = Data(0x40); Put(t, kVt()); Wide(t + 0x10, L"SAVE"); Put(t + 0x20, source); Put(t + 0x28, Data(0x18));
        return read(t);
    });
    Row("word.text.formatted.empty", FU, [=] {   // a pattern whose arguments are all empty shows nothing, not an argument's name
        const uintptr_t argument = Data(0x40), t = Data(0x60), pattern = Data(0x38);
        Wide(argument, L"PlayerName");
        Put(pattern, kVt()); Put(pattern + 8, 1);
        std::string s;
        for (const int at : { 0x10, 0x18 }) {   // 5.0 to 5.5; 5.6
            memset(B(t), 0, 0x60);
            Put(t, kVt()); Put(t + 8, 1); Put(t + at + 0x10, pattern); Head(t + at + 0x18, argument, 1, 4);
            s += read(t) + " ";
        }
        return s;
    });
    Row("word.text.header", FU, [] {
        const uintptr_t at = Data(8), t = Data(0x100), text = Data(0x5000);
        Put(at, t);
        for (int i = 0; i < 8300; ++i) Put<wchar_t>(text + i * 2, L'a');
        std::string s;
        const auto one = [&](const char* what, uintptr_t data, int32_t num, int32_t max) { Head(t + 0x28, data, num, max); Put<wchar_t>(text + num * 2 - 2, num > 0 ? 0 : L'a'); s += std::string(what) + " " + Quoted(ReadFTextStringAt(at, 0)) + "\n"; if (num > 0) Put<wchar_t>(text + num * 2 - 2, L'a'); };
        one("one", text, 1, 1); one("two", text, 2, 2); one("longest", text, 8192, 8192); one("too long", text, 8193, 8193);
        one("max below num", text, 9, 8); one("much room", text, 9, 9 * 4 + 4096); one("too much room", text, 9, 9 * 4 + 4097);
        one("low data", 0xFFFF, 9, 9); one("data gone", Edge(0, 0, "gone"), 9, 9);
        const uintptr_t narrow = Edge(0, 6, "narrow");
        memcpy(B(narrow), "Start", 6);
        one("narrow at the end of memory", narrow, 6, 6);
        const uintptr_t stray = Data(0x200);
        Put<wchar_t>(stray, L'H'); Put<wchar_t>(stray + 2, L'i');
        for (int32_t num : { 3, 17, 18, 40, 200 }) one(("Hi, said to be " + std::to_string(num)).c_str(), stray, num, num);
        return s;
    });
    Row("word.property", FU, [] {
        std::string s;
        const auto one = [&](const char* what, uintptr_t p) { std::string n = "x", t = "x"; const bool ok = ResolvePropertyNameType(p, n, t); s += std::string(what) + (ok ? " yes '" : " no '") + n + "' '" + t + "'\n"; };
        one("one", Prop("IntProperty", "Level", 0, 4)); one("nothing", 0); one("another object", Prop("Package", "Level", 0, 4));
        one("gone", Edge(0, 0, "gone")); one("a name that is no name", Prop("IntProperty", "\x01\x02", 0, 4)); one("a digit first", Prop("IntProperty", "3D", 0, 4));
        const uintptr_t blank = Prop("IntProperty", "Blank", 0, 4);
        Put(blank + (DynOff::bUseFProperty ? static_cast<int>(DynOff::FFIELD_NAME) : Grimoire::OFF_UOBJECT_NAME), kNoText);
        one("no name", blank);
        return s;
    });
    // An enum's table.
    Row("word.enum.short", FU, [] {   // its end cannot be read: what was read answers, and is not kept
        const uintptr_t e = Enum("EColor", { { "EColor::Red", 0 }, { "EColor::Green", 1 }, { "EColor::Blue", 2 } });
        const uintptr_t t = Get(e + DynOff::UENUM_NAMES), cut = Edge(0, 40, "cut");
        memcpy(B(cut), B(t), 40);
        Put(e + DynOff::UENUM_NAMES, cut);
        const auto value = [&](int v) { return One("EnumProperty", 1, [&](uintptr_t at) { *B(at) = static_cast<uint8_t>(v); }, Prop("ByteProperty", "Under", 0, 1), e); };
        std::string s = value(1) + "\n" + value(2) + "\n" + Entries(e);
        s += " warned " + std::to_string(Said("truncated read"));
        Put(e + DynOff::UENUM_NAMES, t);
        return s + "\nthen " + value(2) + "\n" + Entries(e);
    });
    Row("word.enum.kept", FU, [] {   // read once
        const uintptr_t e = Color();
        std::string s = Entries(e);
        Put(e + DynOff::UENUM_NAMES + 8, 1);
        return s + " then " + Entries(e) + " of nothing " + Entries(0);
    });
    Row("word.enum.none", FU, [] {
        const uintptr_t e = Enum("ENone", {}), many = Color(), negative = Enum("EOdd", { { "EOdd::A", 0 } });
        Put(many + DynOff::UENUM_NAMES + 8, 16385); Put(many + DynOff::UENUM_NAMES + 12, 16385);
        Put(negative + DynOff::UENUM_NAMES + 8, -1);
        const std::string s = Entries(e) + " " + Entries(many) + " " + Entries(negative);
        return s + " warned " + std::to_string(Said("truncated read"));
    });
    Row("word.enum.byte-values", FU, [] {   // UE 4.11 to 4.14
        const uintptr_t e = Obj(Meta("Enum"), "EOld"), t = Data(0x80);
        int i = 0;
        for (const char* n : { "EOld::A", "EOld::B", "EOld::C" }) { Name(t + i * 12, n, i); *B(t + i * 12 + 8) = static_cast<uint8_t>(i * 100); ++i; }
        Head(e + DynOff::UENUM_NAMES, t, 3, 3);
        EnumLayout(0, 1, 12);
        const std::string s = Entries(e);
        EnumLayout(0, 8, 0);
        return s;
    });
    for (const int size : { 8, 12 })
        Row("word.enum.packed." + std::to_string(size), F, [size] {   // UE 5.7 on: the names, then the values
            DynOff::bCasePreservingName = size == 12;
            const uintptr_t e = Obj(Meta("Enum"), "ENew"), names = Data(0x80), values = Data(0x80);
            int i = 0;
            for (const char* n : { "ENew::A", "ENew::B", "ENew::C" }) { Name(names + i * size, n, i); Put<int64_t>(values + i * 8, i - 1); ++i; }
            Put(e + DynOff::UENUM_NAMES, names | 1); Put(e + DynOff::UENUM_NAMES + 8, values | 1); Put(e + DynOff::UENUM_NAMES + 16, 3);
            EnumLayout(1, 8, 0);
            const std::string s = Entries(e);
            EnumLayout(0, 8, 0);
            return s;
        });
    Row("word.enum.not-located", FU, [] {
        const uintptr_t e = Color();
        DynOff::bUEnumNamesFailed = true;
        std::string s = Entries(e);
        s += " warned " + std::to_string(g_warns.size());
        DynOff::bUEnumNamesFailed = false;
        DynOff::bUEnumNamesDetected = false;   // and a search for it that was called off says nothing either
        Tot::RequestPerCommand();
        s += " | " + Entries(e);
        s += " warned " + std::to_string(Said("truncated read")) + (DynOff::bUEnumNamesDetected || DynOff::bUEnumNamesFailed ? " decided" : " open");
        Tot::ResetPerCommand();
        DynOff::bUEnumNamesDetected = true;
        return s + " | " + Entries(e);
    });
    // A struct's one-line preview.
    Row("word.preview", FU, [] {
        const uintptr_t b = Data(0x200);
        Put(b, 7); Put(b + 4, 1.5f); Name(b + 8, "Sword", 3); Put(b + 16, g_hero); *B(b + 32) = 0x04; Put(b + 40, 2.25);
        ClassInfo si{};
        si.Fields = { Member("IntProperty", "I", 0, 4), Member("FloatProperty", "F", 4, 4), Member("NameProperty", "N", 8, 8), Member("ObjectProperty", "O", 16, 8), Member("ClassProperty", "C", 24, 8),
                      Member("BoolProperty", "B", 32, 1, 4), Member("BoolProperty", "NotB", 32, 1, 8), Member("DoubleProperty", "D", 40, 8), Member("StrProperty", "S", 48, 16), Member("IntProperty", "Wrong", 0, 2),
                      Member("IntProperty", "Before", -4, 4), Member("IntProperty", "Past", 0x100, 4), Member("NameProperty", "None", 0x60, 8), Member("ObjectProperty", "Small", 16, 4) };
        std::string s;
        for (int limit : { -1, 0, 1, 2, 99 }) s += std::to_string(limit) + " " + InterpretStructByLayout(B(b), 0x100, si, limit) + "\n";
        s += "to the end of I " + InterpretStructByLayout(B(b), 4, si, 99) + ", nothing " + InterpretStructByLayout(nullptr, 4, si, 99) + InterpretStructByLayout(B(b), 0, si, 99) + "\n";
        Put(b + 0x60, kNoText);
        si.Fields = { Member("NameProperty", "Odd", 0x60, 8), Member("StrProperty", "S", 48, 16) };
        s += InterpretStructByLayout(B(b), 0x100, si, 99) + "\n";
        si.Fields.clear();
        Put(b + 16, uintptr_t(0));
        for (int i = 0; i < 30; ++i) si.Fields.push_back(Member("IntProperty", ("I" + std::to_string(i)).c_str(), i * 4, 4));
        return s + InterpretStructByLayout(B(b), 0x100, si, 99) + "\n" + InterpretStructByLayout(B(b), 0x100, si, 20);
    });
    // The size of an element, by what the engine says of it.
    for (const char* type : { "FloatProperty", "IntProperty", "UInt32Property", "DoubleProperty", "Int64Property", "UInt64Property", "Int16Property", "UInt16Property", "Int8Property", "ByteProperty", "BoolProperty",
                              "NameProperty", "StrProperty", "Utf8StrProperty", "AnsiStrProperty", "TextProperty", "ObjectProperty", "ClassProperty", "WeakObjectProperty", "LazyObjectProperty", "InterfaceProperty",
                              "SoftObjectProperty", "DelegateProperty", "EnumProperty", "OddProperty" })
        Row(std::string("word.size.") + type, FU, [type] {
            std::string s;
            for (int32_t says : { -8, 0, 1, 3, 8, 12, 16, 0x1C, 0x28, 65536, 65537 }) {
                const uintptr_t cls = Class("BP_Thing_C", 0x40, { Prop("ArrayProperty", "It", kAt, 16, Prop(type, "It", 0, says)) }), obj = Obj(cls, "Thing");
                Head(obj + kAt, Data(8), 1, 1);
                const auto r = WalkInstance(obj, 0, 1, 1, false);
                s += (s.empty() ? "" : " ") + std::to_string(says) + ":" + (r.fields.empty() ? std::string("-") : std::to_string(r.fields[0].arrayElemSize));
            }
            return s;
        });
    // Where a struct property keeps its struct, found by looking.
    Row("word.struct-slot", FU, [] {
        std::string s;
        const bool f = DynOff::bUseFProperty;
        for (int delta : { 0, 4, -4, 8, -8, 0xC, -0xC, 0x10 }) {
            Reset(f);
            const int from = DynOff::FSTRUCTPROP_STRUCT;
            for (int base : { from + 0x40, from }) {   // a change of family opens the question again
                const DynOff::FamilyWriteLock lk;
                DynOff::ApplyPropertyFamily(DynOff::PropertyFamilyAtBase(base), lk);
            }
            const uintptr_t in = Struct("Pair", 8, 4, { Prop("IntProperty", "A", 0, 4) }), p = Prop("StructProperty", "It", kAt, 8);
            Put(p + from + delta, in);
            const ClassInfo ci = WalkClassEx(Class("BP_Thing_C", 0x40, { p }));
            s += (s.empty() ? "" : " ") + std::to_string(delta) + ":" + std::to_string(DynOff::FSTRUCTPROP_STRUCT - from) + (ci.Fields.empty() || ci.Fields[0].structType.empty() ? "" : "=" + ci.Fields[0].structType);
        }
        return s;
    });
    Row("word.kept-classes", FU, [] {
        size_t e0 = 0, f0 = 0, b0 = 0, e1 = 0, f1 = 0, b1 = 0, parked0 = 0, stopped0 = 0, parked1 = 0, stopped1 = 0;
        s_walkClassCache.clear();   // each row's classes lie where an earlier row's did, and one of those may be kept
        GetClassCacheStats(e0, f0, b0);
        GetParkedClassWalks(parked0, stopped0);
        const uintptr_t c = Class("BP_Thing_C", 0x40, { Prop("IntProperty", "A", kAt, 4), Prop("IntProperty", "B", kAt + 4, 4) });
        WalkClassEx(c); WalkClassEx(c);
        GetClassCacheStats(e1, f1, b1);
        GetParkedClassWalks(parked1, stopped1);
        return "classes +" + std::to_string(e1 - e0) + " fields +" + std::to_string(f1 - f0) + (b1 > b0 ? " more bytes" : " no more bytes") + " parked +" + std::to_string(parked1 - parked0) + " stopped +" + std::to_string(stopped1 - stopped0);
    });
    // Names of 12 bytes, everywhere a value is one.
    const auto twelve = [] { DynOff::bCasePreservingName = true; };
    const auto put12 = [](uintptr_t at, const char* s, int32_t number) { Put(at, FName(s)); Put(at + 4, number); Put(at + 8, FName(s)); };
    Row("twelve.name", FU, [=] { twelve(); return One("NameProperty", 12, [=](uintptr_t at) { put12(at, "Sword", 3); }); });
    Row("twelve.array", FU, [=] { twelve(); return Arr("NameProperty", 12, 3, [=](uintptr_t d) { put12(d, "Sword", 1); put12(d + 12, "Sword", 2); put12(d + 24, "Shield", 0); }); });
    Row("twelve.map", FU, [=] { twelve(); return One("MapProperty", 0x50, [=](uintptr_t at) {
        const uintptr_t d = Data(0x80);   // { FName 12, int32 4 } and the two hash words
        put12(d, "Sword", 1); Put(d + 12, 10); put12(d + 24, "Sword", 2); Put(d + 36, 20);
        Sparse(at, d, 2);
    }, Prop("NameProperty", "Key", 0, 12), Prop("IntProperty", "Value", 0, 4)); });
    Row("twelve.set", FU, [=] { twelve(); return One("SetProperty", 0x50, [=](uintptr_t at) {
        const uintptr_t d = Data(0x80);
        put12(d, "Sword", 1); put12(d + 20, "Sword", 2);
        Sparse(at, d, 2);
    }, Prop("NameProperty", "It", 0, 12)); });
    Row("twelve.delegate", FU, [=] { twelve(); return One("DelegateProperty", 20, [=](uintptr_t at) { Weak(at, kHero, kHeroSerial); put12(at + 8, "OnOpen", 2); }); });
    Row("twelve.soft", FU, [=] { twelve(); return One("SoftObjectProperty", DynOff::bUseFProperty ? 0x30 : 0x30, [=](uintptr_t at) {
        Weak(at, -1, 0);
        if (DynOff::bUseFProperty) { put12(at + 8, "/Game/Map", 0); put12(at + 20, "Map", 0); } else put12(at + 0x10, "/Game/Map.Map", 0);
    }); });
}

// ── what is remembered of a class ─────────────────────────────────────────────────────────────────────────────

static std::string FieldList(const ClassInfo& c) {
    std::string s;
    for (const FieldInfo& f : c.Fields) s += (s.empty() ? "" : " ") + f.Name;
    return s;
}
static void Names() {
    blk("NAMES: the names kept are let go once there are too many, not only when the last client leaves");
    Reset(true);
    const uintptr_t hero = Obj(g_heroClass, "Hero_1"), other = Obj(g_heroClass, "Hero_2");
    ClearNameCache();
    for (size_t i = 1; s_nameCache.size() < kMaxNameCacheEntries - 1; ++i) s_nameCache.emplace(i, NameCacheEntry{});   // addresses nothing has
    check("names.up-to-the-bound", GetName(hero) == "Hero_1" && s_nameCache.size() == kMaxNameCacheEntries, std::to_string(s_nameCache.size()));
    check("names.one-kept-stays-at-it", GetName(hero) == "Hero_1" && s_nameCache.size() == kMaxNameCacheEntries, std::to_string(s_nameCache.size()));
    Put<int32_t>(hero + Grimoire::OFF_UOBJECT_NAME, FName("Hero_9"));
    check("names.another-in-its-place-needs-no-room", GetName(hero) == "Hero_9" && s_nameCache.size() == kMaxNameCacheEntries, std::to_string(s_nameCache.size()));
    check("names.one-more", GetName(other) == "Hero_2" && s_nameCache.size() == 1, std::to_string(s_nameCache.size()));
    check("names.and-on", GetName(hero) == "Hero_9" && s_nameCache.size() == 2, std::to_string(s_nameCache.size()));
    ClearNameCache();
}

static void Memos() {
    blk("MEMO: a class is walked once, until another takes its place or it is the one longest unasked for");
    const auto sized = [](uintptr_t cls, int32_t size) { Put(cls + DynOff::USTRUCT_PROPSSIZE, size); };   // nothing the memo looks at
    const auto kept = [&](uintptr_t cls) { sized(cls, 0x77); const bool yes = WalkClass(cls).PropertiesSize != 0x77; return yes; };
    const auto rename = [](uintptr_t cls, const char* name) { Put<int32_t>(cls + Grimoire::OFF_UOBJECT_NAME, FName(name)); };
    for (const bool fprop : { true, false }) {
        const std::string on = fprop ? "" : " [U]";
        Reset(fprop);
        const auto i32 = [](const char* n) { return Prop("IntProperty", n, 0x30, 4); };
        {
            const uintptr_t c = Class("BP_A_C", 0x40, { i32("Health") });
            check("memo.once" + on, WalkClass(c).PropertiesSize == 0x40 && kept(c));
            rename(c, "BP_B_C");
            const ClassInfo now = WalkClass(c);
            check("memo.another-in-its-place" + on, now.Name == "BP_B_C" && now.PropertiesSize == 0x77, now.Name);
        }
        {   // what a class inherits comes from the walk of its parent, unless the parent is another since
            const uintptr_t base = Class("Base", 0x40, { i32("Health") });
            check("memo.parent" + on, FieldList(WalkClass(Class("Child", 0x50, { i32("Mana") }, base))) == "Health Mana");
            Put<int32_t>(Get(base + (fprop ? DynOff::USTRUCT_CHILDPROPS : DynOff::USTRUCT_CHILDREN)) + (fprop ? DynOff::FFIELD_NAME : Grimoire::OFF_UOBJECT_NAME), FName("Renamed"));
            std::ignore = WalkClass(base);
            Put<int32_t>(Get(base + (fprop ? DynOff::USTRUCT_CHILDPROPS : DynOff::USTRUCT_CHILDREN)) + (fprop ? DynOff::FFIELD_NAME : Grimoire::OFF_UOBJECT_NAME), FName("Again"));
            const std::string cached = FieldList(WalkClass(Class("Child2", 0x50, { i32("Mana") }, base)));
            check("memo.parent.as-walked" + on, cached == "Renamed Mana", cached);
            rename(base, "Other");
            const std::string fresh = FieldList(WalkClass(Class("Child3", 0x50, { i32("Mana") }, base)));
            check("memo.parent.another-in-its-place" + on, fresh == "Again Mana", fresh);
        }
        {   // the bound: the one longest unasked for goes, and being a parent is being asked for
            const auto small = [](uintptr_t super = 0) { return Class("BP_Many_C", 0x40, {}, super); };
            const uintptr_t asked = small(), parent = small(), forgotten = small(), next = small();
            for (uintptr_t c : { asked, parent, forgotten, next }) std::ignore = WalkClass(c);
            for (size_t i = 4; i < kMaxWalkClassCacheEntries; ++i) std::ignore = WalkClass(small());
            check("memo.bound.full" + on, s_walkClassCache.size() == kMaxWalkClassCacheEntries && s_walkLru.size() == kMaxWalkClassCacheEntries
                  && s_walkLruPos.size() == kMaxWalkClassCacheEntries, std::to_string(s_walkClassCache.size()));
            std::ignore = WalkClass(asked);
            std::ignore = WalkClass(small(parent));   // one more than there is room for
            check("memo.bound.kept" + on, s_walkClassCache.size() == kMaxWalkClassCacheEntries && s_walkLru.size() == kMaxWalkClassCacheEntries
                  && s_walkLruPos.size() == kMaxWalkClassCacheEntries);
            check("memo.bound.asked-for" + on, kept(asked));
            check("memo.bound.a-parent" + on, kept(parent));
            check("memo.bound.the-next" + on, kept(next));
            check("memo.bound.forgotten" + on, !kept(forgotten));
        }
        {   // the fuller walk hands out references, so what it replaces is kept: up to a limit, said once
            const uintptr_t c = Class("BP_First_C", 0x40, { i32("Health") }), d = Class("BP_Second_C", 0x40, { i32("Health") });
            std::ignore = WalkClassEx(c); std::ignore = WalkClassEx(d);
            const size_t was = s_walkClassExParkedBytes;
            s_walkClassExParkedBytes = kMaxParkedBytes;
            g_warns.clear();
            rename(c, "BP_New_C"); rename(d, "BP_New_C");
            check("memo.parked.full" + on, WalkClassEx(c).Name == "BP_First_C" && WalkClassEx(d).Name == "BP_Second_C" && Said("no more are kept") == (fprop ? 1u : 0u), WalkClassEx(c).Name);
            s_walkClassExParkedBytes = kMaxParkedBytes - 1;
            check("memo.parked.room" + on, WalkClassEx(c).Name == "BP_New_C" && s_walkClassExParkedBytes > kMaxParkedBytes - 1, WalkClassEx(c).Name);
            s_walkClassExParkedBytes = was;
        }
        {   // a field by its name, or by a part of it
            const uintptr_t c = Class("BP_Find_C", 0x60, { Prop("FloatProperty", "MaxHealthBase", 0x30, 4), Prop("IntProperty", "HealthMax", 0x34, 4), Prop("FloatProperty", "OldHealth", 0x38, 4), Prop("FloatProperty", "HEALTH", 0x3C, 4) });
            const auto find = [&](const char* exact, const char* part, const char* not_ = nullptr, const char* type = nullptr) {
                FieldInfo f; return FindField(c, exact, part, not_, type, f) ? f.Name : std::string("none");
            };
            check("find.exact-before-a-part" + on, find("Health", "Health") == "HEALTH");
            check("find.first-part" + on, find("Life", "health") == "MaxHealthBase");
            check("find.not" + on, find("Life", "health", "maxhealth") == "HealthMax");
            check("find.type" + on, find("Life", "health", nullptr, "IntProperty") == "HealthMax");
            check("find.type-and-not" + on, find("Life", "health", "MAX", "FloatProperty") == "OldHealth");
            check("find.none" + on, find("Life", "mana") == "none" && find("Life", nullptr) == "none" && find("Life", "health", "h") == "none");
            FieldInfo f;
            check("find.nothing-to-look-in" + on, !FindField(0, "Health", nullptr, nullptr, nullptr, f) && !FindField(c, nullptr, "Health", nullptr, nullptr, f));
        }
        {   // what reads the live game for a recording
            const uintptr_t c = Class("BP_Door_C", 0x60), fn = Func("Open", c, { 0x400, 0, 0, 0xFFFF });
            const ArmCaptureOps ops = DefaultArmCaptureOps();
            Linie::NameKey key{};
            uint64_t outer = 0;
            const bool read = ops.readKey(fn, key, outer);
            check("arm.key" + on, read && outer == c && key.fnIdx == FName("Open") && key.clsIdx == FName("BP_Door_C"));
            check("arm.key.gone" + on, !ops.readKey(Edge(0, 0, "gone"), key, outer));
            const uint64_t t = ops.nowMs();
            check("arm.ops" + on, ops.classify && ops.capture && t > 0 && ops.nowMs() - t < 60000 && !ops.tailDecided);
            DynOff::UFUNCTION_FLAGS = 0xB0;
            check("arm.ops.tail" + on, DefaultArmCaptureOps().tailDecided);
            ResetFunctionFlagsVote();
        }
    }
    // A set or a map of sixteen bytes says the engine keeps them the compact way.
    for (const char* type : { "SetProperty", "MapProperty" })
        for (const int32_t size : { 16, 80 }) {
            Row(std::string("memo.compact.") + type + "." + std::to_string(size), FU, [=] {
                g_cachedUEVersion = 507;
                const uintptr_t i = Prop("IntProperty", "K", 0, 4);
                std::ignore = WalkClass(Class("BP_Bag_C", 0x90, { Prop(type, "Bag", 0x30, size, i, i) }));
                return std::string(DynOff::bCompactSets ? "compact" : "not compact");
            });
        }
    Row("unread.compact-set", FU, [] { DynOff::bCompactSets = true; return Gone("SetProperty", 16, Prop("IntProperty", "K", 0, 4)); });
    Row("unread.optional.weak.no-name", F, [] {
        const uintptr_t o = Obj(g_heroClass, "Nameless");
        Put<int32_t>(o + Grimoire::OFF_UOBJECT_NAME, 0x7FFFFF);
        Slot(kNoName, o, kNoNameSerial);
        return One("OptionalProperty", 12, [](uintptr_t at) { Weak(at, kNoName, kNoNameSerial); B(at)[8] = 1; }, Prop("WeakObjectProperty", "V", 0, 8));
    });
    Row("unread.optional.lazy.half", F, [] { return One("OptionalProperty", 0x18, [](uintptr_t at) { Weak(at, kHero, 71); }, Prop("LazyObjectProperty", "V", 0, 0x18), 0, 12); });
    for (const bool value : { false, true })
        Row(std::string("unread.map.name-") + (value ? "value" : "key"), FU, [=] {
            const uintptr_t i = Prop("IntProperty", "I", 0, 4), n = Prop("NameProperty", "N", 0, 8);
            return MapOf(value ? i : n, value ? n : i, 2, 24, [](uintptr_t d) { for (int k = 0; k < 48; k += 4) Put(d + k, 0x7FFFFF); });
        });
    Row("unread.set.name", FU, [] { return SetOf(Prop("NameProperty", "N", 0, 8), 2, 16, [](uintptr_t d) { for (int k = 0; k < 32; k += 4) Put(d + k, 0x7FFFFF); }); });
    Row("unread.property-class", U, [] {
        const uintptr_t odd = Prop("IntProperty", "Odd", 0x30, 4);
        Put<uintptr_t>(odd + Grimoire::OFF_UOBJECT_CLASS, 0);
        return Described(WalkClass(Class("BP_Odd_C", 0x40, { Prop("IntProperty", "First", 0x2C, 4), odd, Prop("IntProperty", "Last", 0x34, 4) })));
    });
}

struct Block { const char* name; void (*run)(); };
static const Block kBlocks[] = {
    { "scalars", Scalars }, { "refs", Refs }, { "strings", Strings }, { "arrays", Arrays }, { "structs", Structs }, { "containers", Containers },
    { "delegates", Delegates }, { "optionals", Optionals },
    { "objects", Objects }, { "gaps", Gaps }, { "previews", Previews }, { "tables", Tables }, { "subsystems", Subsystems },
    { "layouts", Layouts }, { "searches", Searches }, { "pages", Pages }, { "classes", Classes }, { "calls", Calls }, { "snapshots", Snapshots }, { "measures", Measures }, { "words", Words },
    { "memos", Memos }, { "names", Names },
};

int main(int argc, char** argv) {
    printf("ubel_walk_test\n\n");
    AsanControl();
    BuildWorld();

    const std::string want = argc > 1 ? argv[1] : "";
    for (const Block& b : kBlocks)
        if (want.empty() || want == b.name) b.run();
    WriteRows();
    printf("\n%d checks, %d failure(s)\n", g_pass + g_fail, g_fail);
    return g_fail == 0 ? 0 : 1;
}
