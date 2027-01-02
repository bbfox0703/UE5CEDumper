// aura_search_test.cpp
// UE5CEDumper — what the searches over the object pool find (Aura.cpp), in a world laid out here (reflection_world.h).
//
// HOW A CASE WORKS
//   A case builds classes and objects, runs one search, and writes out everything the search published. That text is
//   compared with the one in aura_search_rows.h, which this program writes (AURA_SEARCH_ROWS names the file) and a
//   person reads before it is committed. The same case runs on an engine with FProperty (4.25 and later) and on one
//   with UProperty: one text when the two agree, a second one marked [U] when they do not.
//
// Aura.cpp is #included, for its file-local parts; the other core files come from ue5_testcore.

#include <thread>
#include <Windows.h>

// The CPU a walk shares its work over: one the test names, since where each thread's part of the pool ends decides what a
// search that stops early has looked at. 16 cores of one class, two threads each, whatever this machine has.
static constexpr DWORD kCores = 16;
static constexpr unsigned kLogical = 2 * kCores;
static BOOL WINAPI NamedCpu(LOGICAL_PROCESSOR_RELATIONSHIP, PSYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX to, PDWORD len) {
    constexpr DWORD each = sizeof(SYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX);
    const bool room = to && *len >= kCores * each;
    *len = kCores * each;
    if (!room) { SetLastError(ERROR_INSUFFICIENT_BUFFER); return FALSE; }
    for (DWORD i = 0; i < kCores; ++i) { to[i] = {}; to[i].Relationship = RelationProcessorCore; to[i].Size = each; }
    return TRUE;
}
#define GetLogicalProcessorInformationEx NamedCpu
#define hardware_concurrency() hardware_concurrency() * 0 + kLogical
#include "../src/Aura.cpp"
#undef hardware_concurrency
#undef GetLogicalProcessorInformationEx
#include "aura_search_rows.h"
static constexpr const char* kRowsVariable = "AURA_SEARCH_ROWS";
static constexpr const char* kRowsWriter = "aura_search_test.cpp";
#include "reflection_world.h"

using Radar::DataType;
using Radar::ScanType;

static uintptr_t P(const char* type, const char* name, int32_t off, int32_t size, uintptr_t a = 0, uintptr_t b = 0) { return Prop(type, name, off, size, a, b); }
static std::string N(int64_t v) { return std::to_string(v); }
static void Fields(uintptr_t owner, std::vector<uintptr_t>& list, uintptr_t prop) { list.push_back(prop); Members(owner, list); }

// ── a value, wherever a class can keep one ────────────────────────────────────────────────────────────────────

// One type of value: its property type, its size, and how one is written. `meta`: the struct it is, for a vector.
struct Kind {
    const char* prop;
    int32_t size;
    std::function<void(uintptr_t)> put;
    std::function<uintptr_t()> meta;
    int32_t align = 0;
};
// The places of one value: each container a class can hold it in, and a hole no property names.
struct Vault {
    uintptr_t cls = 0, obj = 0;
    std::vector<uintptr_t> list;
    int32_t at = 0x30;
    int32_t Take(int32_t size) { const int32_t o = (at + 7) & ~7; at = o + size; return o; }
};
// An enum's `meta` is its UnderlyingProp, which is read once its Enum slot holds one.
static uintptr_t Leaf(const Kind& k, const char* name, int32_t off, uintptr_t meta) {
    return P(k.prop, name, off, k.size, meta, meta && std::string(k.prop) == "EnumProperty" ? Enum("EWide", { { "EWide::None", 0 } }) : 0);
}

// `where`: which of the places, in this order; empty means all.
static uintptr_t Many(uintptr_t prop, int32_t count) {
    Put<int32_t>(prop + (DynOff::bUseFProperty ? DynOff::FPROPERTY_ELEMSIZE : DynOff::UPROPERTY_ELEMSIZE) - 4, count);
    return prop;
}
// An object with a fixed number of each kind of thing: 4242 and the hero are never in the first of them.
static uintptr_t Shelf(int slot = 20) {
    const auto number = [](const char* n, int32_t at) { return P("IntProperty", n, at, 4); };
    const uintptr_t kit = Struct("Kit", 16, 8, { number("Count", 0), P("ObjectProperty", "Owner", 8, 8) });
    const uintptr_t line = Struct("Line", 12, 4, { Many(number("Vals", 0), 3) });
    const uintptr_t o = Obj(Class("BP_Shelf_C", 0xE0, {
        Many(number("Stats", 0x30), 4), Many(P("StructProperty", "Kits", 0x40, 16, kit), 3), Many(P("ObjectProperty", "Slots", 0x70, 8), 3),
        Many(P("ArrayProperty", "Bags", 0x88, 16, number("Bags", 0)), 2), P("ArrayProperty", "Lines", 0xA8, 16, P("StructProperty", "Lines", 0, 12, line)),
        Many(P("ArrayProperty", "Boxes", 0xB8, 16, P("ObjectProperty", "Boxes", 0, 8)), 2), number("Last", 0xD8) }), "Shelf");
    const uintptr_t bag = Data(12), lines = Data(24), box = Data(24);
    for (const uintptr_t at : { o + 0x38, o + 0x60, bag + 4, lines + 20, o + 0xD8 }) Put<int32_t>(at, 4242);
    for (const uintptr_t at : { o + 0x58, o + 0x78, box + 16 }) Put(at, g_hero);
    Head(o + 0x98, bag, 3, 3); Head(o + 0xA8, lines, 2, 2); Head(o + 0xC8, box, 3, 3);
    Slot(slot, o, 0);
    return o;
}

static Vault Keep(const Kind& k, const std::string& where = {}, const char* name = "BP_Vault_C", int slot = 20) {
    Vault v;
    v.cls = Class(name, 0x800);
    v.obj = Obj(v.cls, "Vault", 0, 0x900);
    const uintptr_t meta = k.meta ? k.meta() : 0;
    const int32_t align = k.align ? k.align : std::min(k.size, 8), pitch = std::max(k.size, align);
    const auto wanted = [&](const char* w) { return where.empty() || (" " + where + " ").find(std::string(" ") + w + " ") != std::string::npos; };
    const auto add = [&](uintptr_t prop) { Fields(v.cls, v.list, prop); };
    const auto head = [&](int32_t off, uintptr_t data, int n) { Head(v.obj + off, data, n, n + 1); };
    // An element of 8 bytes of something else, then the value; and one that holds such an element.
    const auto element = [&] { return Struct("Element", 8 + ((k.size + 7) & ~7), 8, { P("DoubleProperty", "Other", 0, 8), Leaf(k, "Inner", 8, meta) }); };
    const int32_t elem = 8 + ((k.size + 7) & ~7);
    if (wanted("direct")) { const int32_t o = v.Take(k.size); add(Leaf(k, "Direct", o, meta)); k.put(v.obj + o); }
    if (wanted("struct")) {
        const int32_t o = v.Take(elem + 8);
        add(P("StructProperty", "Outer", o, elem + 8, Struct("Outer", elem + 8, 8, { P("StructProperty", "Middle", 8, elem, element()) })));
        k.put(v.obj + o + 16);
    }
    if (wanted("optional") && DynOff::bUseFProperty) {
        // A value and a byte that says it is there: one that is, one that was.
        for (const bool set : { true, false }) {
            const int32_t size = (k.size + align) / align * align, o = v.Take(size);
            add(P("OptionalProperty", set ? "Maybe" : "Gone", o, size, Leaf(k, "Maybe", 0, meta)));
            k.put(v.obj + o);
            B(v.obj + o)[k.size] = set;
        }
    }
    if (wanted("array")) {
        const int32_t o = v.Take(16);
        const uintptr_t data = Data(static_cast<size_t>(pitch) * 3);
        add(P("ArrayProperty", "List", o, 16, Leaf(k, "List", 0, meta)));
        k.put(data + static_cast<uintptr_t>(pitch) * 2);
        head(o, data, 3);
    }
    if (wanted("array-of-struct")) {
        const int32_t o = v.Take(16), whole = elem + 8;
        const uintptr_t data = Data(static_cast<size_t>(whole) * 3);
        add(P("ArrayProperty", "Items", o, 16, P("StructProperty", "Items", 0, whole, Struct("Item", whole, 8, { P("StructProperty", "Part", 8, elem, element()) }))));
        k.put(data + static_cast<uintptr_t>(whole) + 16);
        head(o, data, 3);
    }
    if (wanted("set")) {
        const int32_t o = v.Take(80), stride = Macht::ComputeSetElementStride(k.size, align);
        const uintptr_t data = Data(static_cast<size_t>(stride) * 3);
        add(P("SetProperty", "Bag", o, 80, Leaf(k, "Bag", 0, meta)));
        k.put(data + static_cast<uintptr_t>(stride));       // one that was there: its place is free
        k.put(data + static_cast<uintptr_t>(stride) * 2);
        Sparse(v.obj + o, data, 3, { 1 });
    }
    const auto map = [&](const char* label, uintptr_t key, int32_t keySize, int32_t keyAlign, uintptr_t value, int32_t valueSize, int32_t valueAlign, bool onKey, int32_t within) {
        const int32_t o = v.Take(80), at = Macht::ComputeMapValueOffset(keySize, valueSize, valueAlign);
        const int32_t stride = Macht::ComputeSetElementStride(at + valueSize, std::max(keyAlign, valueAlign));
        const uintptr_t data = Data(static_cast<size_t>(stride) * 3);
        add(P("MapProperty", label, o, 80, key, value));
        k.put(data + static_cast<uintptr_t>(stride) * 2 + static_cast<uintptr_t>((onKey ? 0 : at) + within));
        Sparse(v.obj + o, data, 3, { 1 });
    };
    const auto plain = [&](const char* n) { return P("Int64Property", n, 0, 8); };
    if (wanted("map-value")) map("ByNumber", plain("ByNumber_Key"), 8, 8, Leaf(k, "ByNumber", 0, meta), k.size, align, false, 0);
    if (wanted("map-key")) map("OfNumber", Leaf(k, "OfNumber_Key", 0, meta), k.size, align, plain("OfNumber"), 8, 8, true, 0);
    // Further in: only a deep search goes there.
    if (wanted("set-of-struct")) {
        const int32_t o = v.Take(80), stride = Macht::ComputeSetElementStride(elem, 8);
        const uintptr_t data = Data(static_cast<size_t>(stride) * 3);
        add(P("SetProperty", "Parts", o, 80, P("StructProperty", "Parts", 0, elem, element())));
        k.put(data + static_cast<uintptr_t>(stride) * 2 + 8);
        Sparse(v.obj + o, data, 3, { 1 });
    }
    if (wanted("map-to-struct")) map("Stock", plain("Stock_Key"), 8, 8, P("StructProperty", "Stock", 0, elem, element()), elem, 8, false, 8);
    if (wanted("map-from-struct")) map("Known", P("StructProperty", "Known_Key", 0, elem, element()), elem, 8, plain("Known"), 8, 8, true, 8);
    if (wanted("nested")) {
        const int32_t o = v.Take(16);
        const uintptr_t data = Data(16 * 3), inner = Data(static_cast<size_t>(pitch) * 3);
        add(P("ArrayProperty", "Slots", o, 16, P("StructProperty", "Slots", 0, 16, Struct("Slot", 16, 8, { P("ArrayProperty", "Held", 0, 16, Leaf(k, "Held", 0, meta)) }))));
        k.put(inner + static_cast<uintptr_t>(pitch) * 2);
        Head(data + 16, inner, 3, 3);
        head(o, data, 3);
    }
    if (wanted("hole")) k.put(v.obj + v.Take(k.size + 8));
    Put<int32_t>(v.cls + DynOff::USTRUCT_PROPSSIZE, (v.at + 15) & ~15);
    Slot(slot, v.obj, 0);
    return v;
}

// ── a search for a value ──────────────────────────────────────────────────────────────────────────────────────

struct Search {
    DataType dt = DataType::Int32;
    ScanType st = ScanType::Exact;
    std::string text, text2;      // as a person types them
    bool gameOnly = true, match = false, batch = true, deep = false, native = false, newest = false, noNoise = false, parallel = false;
    int32_t most = 100, align = 4;
};
static std::string Shown(const Aura::ValueScanResult& r, DataType dt) {
    std::string s = "found " + N(static_cast<int64_t>(r.candidates.size())) + " in " + N(r.stats.scannedObjects) + " objects of " + N(r.stats.scannedClasses) + " classes" + (r.stats.deadlineHit ? ", cut short" : "");
    for (const Radar::Candidate& c : r.candidates) {
        const Radar::FieldDescriptor& d = r.descriptors[c.descriptorIdx];
        const Radar::InstanceRecord& i = r.instances[c.instanceIdx];
        Line l;
        l.s = "\n    " + i.instanceName + "#" + N(i.instanceIndex) + " " + d.className + "." + Radar::FieldDisplayName(d, c.elementIndex) + ":" + d.fieldType + "@" + N(d.fieldOffset) + " = " + Radar::FormatCandidateValue(c, dt, d);
        if (d.definingClassName != d.className) l.Str("of", d.definingClassName.empty() ? "nobody" : d.definingClassName);
        l.Ptr("at", c.addr); l.Int("num", c.containerNum, -1); l.Int("anchor", static_cast<int>(d.anchor)); l.Int("stride", d.elemStride); l.Int("intra", d.elemIntra);
        l.Int("mask", d.boolFieldMask, 0xFF); l.Yes("native", d.isNativeC); l.Str("guess", d.guessedType); l.Int("width", d.vectorWidth);
        l.Int("flag", d.optionalFlagOffset, -1); l.Int("sentinel", d.optionalSentinel);
        s += l.s;
    }
    return s;
}
// What was typed, as the numbers a search compares with.
struct Typed { const uint8_t* a; const uint8_t* b; const Radar::NumericTargetSet* many; const Radar::NumericTargetSet* many2; };
template <typename Fn> static auto Parsed(const Search& q, Fn&& use) {
    uint8_t a[24] = {}, b[24] = {};
    const auto parse = [&](const std::string& s, uint8_t* out) {
        if (q.dt == DataType::Bool) { out[0] = s == "1"; return true; }
        if (!Radar::IsVectorDataType(q.dt)) return Radar::BuildNumericTarget(q.dt, s, out);
        double v[3];
        if (sscanf_s(s.c_str(), "%lf,%lf,%lf", &v[0], &v[1], &v[2]) != 3) return false;
        Radar::StoreVectorCanonical(v, out);
        return true;
    };
    Radar::NumericTargetSet many, many2;
    const bool multi = Radar::IsMultiNumericDataType(q.dt), text = Radar::IsStringDataType(q.dt), two = q.st == ScanType::Between;
    if (Radar::IsPrevValueScanType(q.st)) return use(Typed{});
    if (multi) {
        if (two) check("both ends parse", Radar::BuildNumericBetweenTargets(q.dt, q.text, q.text2, many, many2));
        else check("the numbers parse", Radar::BuildNumericTargets(q.dt, q.text, many, Radar::RoundMode::Round, q.st));
    } else if (!text) {
        check("the value parses", parse(q.text, a));
        if (two) check("the other parses", parse(q.text2, b));
    }
    return use(Typed{ text || multi ? nullptr : a, two && !multi ? b : nullptr, multi ? &many : nullptr, multi && two ? &many2 : nullptr });
}
static Aura::ValueScanResult Look(const Search& q) {
    return Parsed(q, [&](const Typed& t) {
        return Aura::ScanForValue(q.dt, q.st, t.a, t.b, q.gameOnly, q.most, Radar::RoundMode::Round, Radar::IsStringDataType(q.dt) ? q.text : "", q.match, t.many, t.many2, q.parallel, q.batch, q.deep, q.native, q.align, q.newest, 0, q.noNoise);
    });
}
// The same objects looked at once more.
static std::string Again(Aura::ValueScanResult& r, const Search& q) {
    const auto st = Parsed(q, [&](const Typed& t) { return Aura::RefineCandidates(q.dt, q.st, t.a, t.b, r.candidates, r.descriptors, r.instances, Radar::RoundMode::Round, Radar::IsStringDataType(q.dt) ? q.text : "", q.match, t.many, t.many2); });
    r.stats.scannedObjects = st.scannedObjects;
    return "\n  then " + Shown(r, q.dt);
}
static std::string Found(const Search& q) { return Shown(Look(q), q.dt); }

template <typename T> static std::function<void(uintptr_t)> Num(T v) { return [v](uintptr_t at) { Put(at, v); }; }
template <typename T> static uintptr_t Triple(const char* name) {
    const char* const t = sizeof(T) == 8 ? "DoubleProperty" : "FloatProperty";
    const int32_t w = sizeof(T);
    return Struct(name, w * 3, w, { P(t, "X", 0, w), P(t, "Y", w, w), P(t, "Z", w * 2, w) });
}
template <typename T> static std::function<void(uintptr_t)> Three(T x, T y, T z) { return [=](uintptr_t at) { Put(at, x); Put(at + sizeof(T), y); Put(at + sizeof(T) * 2, z); }; }
static Kind Int() { return { "IntProperty", 4, Num<int32_t>(4242), {} }; }

static void Values() {
    blk("VALUES: a value of every type, in every place a class can keep one");
    struct Type { const char* label; DataType dt; const char* text; Kind kind; };
    const std::vector<Type> types = {
        { "int8", DataType::Int8, "-42", { "Int8Property", 1, Num<int8_t>(-42), {} } },
        { "int16", DataType::Int16, "-4242", { "Int16Property", 2, Num<int16_t>(-4242), {} } },
        { "int32", DataType::Int32, "4242", Int() },
        { "int64", DataType::Int64, "4242424242", { "Int64Property", 8, Num<int64_t>(4242424242), {} } },
        { "uint8", DataType::UInt8, "242", { "ByteProperty", 1, Num<uint8_t>(242), {} } },
        { "uint16", DataType::UInt16, "42424", { "UInt16Property", 2, Num<uint16_t>(42424), {} } },
        { "uint32", DataType::UInt32, "4242424242", { "UInt32Property", 4, Num<uint32_t>(4242424242u), {} } },
        { "uint64", DataType::UInt64, "14242424242424242424", { "UInt64Property", 8, Num<uint64_t>(14242424242424242424ull), {} } },
        { "float", DataType::Float, "42.5", { "FloatProperty", 4, Num<float>(42.5f), {} } },
        { "double", DataType::Double, "42.25", { "DoubleProperty", 8, Num<double>(42.25), {} } },
        // [WIDE-ENUM-LOW-BYTE] An enum is the integer it is stored as: a byte, or a wider one by its underlying type, or by its size alone.
        { "enum", DataType::UInt8, "242", { "EnumProperty", 1, Num<uint8_t>(242), [] { return P("ByteProperty", "Under", 0, 1); } } },
        { "wide-enum", DataType::Int32, "24000", { "EnumProperty", 4, Num<int32_t>(24000), [] { return P("IntProperty", "Under", 0, 4); } } },
        { "wide-enum.unsigned", DataType::UInt16, "42424", { "EnumProperty", 2, Num<uint16_t>(42424), [] { return P("UInt16Property", "Under", 0, 2); } } },
        { "wide-enum.of-its-size", DataType::Int64, "-4242424242", { "EnumProperty", 8, Num<int64_t>(-4242424242), {} } },
        { "string", DataType::FString, "Sword", { "StrProperty", 16, [](uintptr_t at) { Wide(at, L"A sword"); }, {}, 8 } },
        { "utf8", DataType::FString, "Sword", { "Utf8StrProperty", 16, [](uintptr_t at) { Narrow(at, "A sword"); }, {}, 8 } },
        { "name", DataType::FName, "Sword", { "NameProperty", 8, [](uintptr_t at) { Name(at, "Sword"); }, {}, 4 } },
        { "text", DataType::FText, "Sword", { "TextProperty", 0x18, [](uintptr_t at) { Text(at, L"A sword"); }, {}, 8 } },
        { "vector", DataType::FVector, "1,2,3", { "StructProperty", 12, Three(1.0f, 2.0f, 3.0f), [] { return Triple<float>("Vector"); }, 4 } },
        { "wide-vector", DataType::FVector, "1,2,3", { "StructProperty", 24, Three(1.0, 2.0, 3.0), [] { return Triple<double>("Vector"); }, 8 } },
        { "rotator", DataType::FRotator, "10,20,30", { "StructProperty", 12, Three(10.0f, 20.0f, 30.0f), [] { return Triple<float>("Rotator"); }, 4 } },
    };
    // Without the deep search a value further in is out of reach -- unless a container's elements hold containers.
    for (const Type& t : types) for (const bool deep : { false, true })
        Row(std::string("values.") + t.label + (deep ? ".deep" : ""), FU, [&] {
            Keep(t.kind, deep ? "set-of-struct map-to-struct map-from-struct nested direct" : "direct struct optional array array-of-struct set map-value map-key set-of-struct map-to-struct map-from-struct");
            Search q;
            q.dt = t.dt; q.text = t.text; q.deep = deep;
            if (Radar::IsStringDataType(t.dt)) q.st = ScanType::Contains;
            return Found(q);
        });
    // A search for a number of any width.
    for (const Type& t : types) if (Radar::SizeOf(t.dt) > 0)
        Row(std::string("values.any.") + t.label, F, [&] { Keep(t.kind); Search q; q.dt = DataType::NumericAll; q.text = t.text; q.deep = true; return Found(q); });
    // Three numbers in a struct that is no vector.
    for (const bool deep : { false, true })
        Row(std::string("values.no-vector") + (deep ? ".deep" : ""), F, [&] {
            Keep({ "StructProperty", 12, Three(1.0f, 2.0f, 3.0f), [] { return Triple<float>("Rgb"); }, 4 }, deep ? "set-of-struct map-to-struct map-from-struct nested direct" : "direct struct optional array array-of-struct set map-value map-key");
            Search q; q.dt = DataType::FVector; q.text = "1,2,3"; q.deep = deep;
            return Found(q);
        });
    // [VECTOR-IN-STRUCT-NOT-SCANNED-2026-12-23] A vector a struct holds, one or more structs and containers in; and each again where it is.
    for (const bool deep : { false, true })
        Row(std::string("values.vector.held") + (deep ? ".deep" : ""), F, [&] {
            const uintptr_t vec = Triple<float>("Vector"), odd = Struct("Vector_NetQuantize", 16, 4, { P("FloatProperty", "X", 0, 4), P("FloatProperty", "Y", 4, 4), P("FloatProperty", "Z", 8, 4) });
            const auto at = [&](const char* name, int32_t off) { return P("StructProperty", name, off, 12, vec); };
            const uintptr_t place = Struct("Transform", 32, 4, { P("FloatProperty", "Turn", 0, 4), at("Translation", 16) });
            // An element with three numbers in a place that is no vector: an FText of the size of one, a vector of a size none has.
            const uintptr_t wide = Struct("Vector3d", 64, 8, { P("FloatProperty", "X", 0, 4) });
            const uintptr_t leg = Struct("Leg", 0x80, 8, { P("StructProperty", "Place", 0, 32, place), P("TextProperty", "Title", 0x20, 24), P("StructProperty", "Wide", 0x40, 64, wide) });
            const uintptr_t route = Struct("Route", 0x90, 8, { at("Start", 0), P("ArrayProperty", "Stops", 0x10, 16, at("Stops", 0)), P("MapProperty", "ByNumber", 0x20, 80, P("Int64Property", "ByNumber_Key", 0, 8), at("ByNumber", 0)),
                P("ArrayProperty", "Bends", 0x70, 16, P("StructProperty", "Bends", 0, 0x80, leg)), P("ArrayProperty", "Wide", 0x80, 16, P("StructProperty", "Wide", 0, 64, wide)) });
            const uintptr_t o = Obj(Class("BP_Trip_C", 0xE0, { Many(P("StructProperty", "Places", 0x30, 32, place), 2), P("ArrayProperty", "Seen", 0x70, 16, P("StructProperty", "Seen", 0, 32, place)),
                P("ArrayProperty", "Routes", 0x80, 16, P("StructProperty", "Routes", 0, 0x90, route)), P("StructProperty", "Odd", 0x90, 16, odd), P("StructProperty", "Holds", 0xA0, 16, Struct("Holds", 16, 4, { P("StructProperty", "Odd", 0, 16, odd) })) }), "Trip", 0, 0xE0);
            const uintptr_t seen = Data(64), routes = Data(0x120), stops = Data(24), map = Data(64), bends = Data(0x100), odds = Data(128), one = routes + 0x90;
            const auto put = Three(1.0f, 2.0f, 3.0f);
            const uintptr_t all[] = { o + 0x40, o + 0x60, seen + 0x30, one, stops + 12, map + 8, bends + 0x90 };
            for (const uintptr_t a : all) put(a);
            put(o + 0x90); put(o + 0xA0); put(bends + 0xC0); put(odds + 64);   // of a size no vector has
            Three(1.0, 2.0, 3.0)(bends + 0xA0);
            Head(o + 0x70, seen, 2, 2); Head(o + 0x80, routes, 2, 2); Head(one + 0x10, stops, 2, 2); Head(one + 0x70, bends, 2, 2); Head(one + 0x80, odds, 2, 2);
            Sparse(one + 0x20, map, 1, {});
            Slot(20, o, 0);
            Search q; q.dt = DataType::FVector; q.text = "1,2,3"; q.deep = deep;
            auto r = Look(q);
            std::string s = Shown(r, q.dt);
            for (const uintptr_t a : all) Three(1.0f, 2.0f, 4.0f)(a);
            q.text = "1,2,4";
            return s + Again(r, q);
        });
    // [FIXED-ARRAY-PAST-FIRST-2026-12-23] A member of a fixed number of values: each is looked at.
    Row("values.fixed-array", FU, [] {
        const uintptr_t p = Many(P("IntProperty", "Stats", 0x30, 4), 4), cls = Class("BP_Row_C", 0x40, { p }), obj = Obj(cls, "Row");
        Put<int32_t>(obj + 0x30, 4242); Put<int32_t>(obj + 0x38, 4242);
        Slot(20, obj, 0);
        Search q; q.text = "4242"; q.deep = true; q.native = true;
        return Found(q);
    });
    for (const bool deep : { false, true })
        for (const bool batch : { true, false })
            Row(std::string("values.fixed-array.every") + (deep ? ".deep" : "") + (batch ? "" : ".one-by-one"), F, [&] { Shelf(); Search q; q.text = "4242"; q.deep = deep; q.batch = batch; return Found(q); });
    Row("values.fixed-array.again", F, [&] {   // each is read again where it is
        const uintptr_t o = Shelf();
        Search q; q.text = "4242"; q.deep = true;
        auto r = Look(q);
        Put<int32_t>(o + 0x38, 4243); Put<int32_t>(o + 0x60, 4243);
        q.text = "4243";
        return Again(r, q);
    });
    Row("values.fixed-array.long", F, [] {   // 1024 of one are looked at, 4000 of a class; what comes after is not left out
        std::string s;
        for (const int each : { 1024, 1025 }) {
            std::vector<uintptr_t> props;
            const int32_t whole = each * 4;
            for (int i = 0; i < 5; ++i) props.push_back(Many(P("IntProperty", ("Long" + N(i)).c_str(), 0x30 + i * whole, 4), each));
            props.push_back(P("IntProperty", "Last", 0x30 + 5 * whole, 4));
            const uintptr_t o = Obj(Class("BP_Long" + N(each) + "_C", 0x40 + 5 * whole, props), "Long", 0, static_cast<size_t>(5 * whole) + 0x80);
            for (int i = 0; i < 5; ++i) for (const int at : { 1022, 1023, 1024 }) if (at < each) Put<int32_t>(o + 0x30 + static_cast<uintptr_t>(i * whole + at * 4), 4242);
            Put<int32_t>(o + 0x30 + static_cast<uintptr_t>(5 * whole), 4242);
            Slot(20, o, 0);
            Search q; q.text = "4242";
            s += "\n  " + N(each) + ": " + Found(q);
        }
        return s;
    });
    Row("values.fixed-array.beside", F, [] {   // a buffer longer than those looked at: what is in the arrays beside it is found once
        const uintptr_t slot = Struct("Slot", 24, 8, { P("IntProperty", "Count", 0, 4), P("ArrayProperty", "Mods", 8, 16, P("IntProperty", "Mods", 0, 4)) });
        const uintptr_t o = Obj(Class("BP_Raw_C", 0x880, { Many(P("ByteProperty", "Raw", 0x30, 1), 2048), P("ArrayProperty", "Slots", 0x830, 16, P("StructProperty", "Slots", 0, 24, slot)), P("ArrayProperty", "Bag", 0x840, 16, P("IntProperty", "Bag", 0, 4)) }), "Raw", 0, 0x880);
        const uintptr_t slots = Data(48), bag = Data(8);
        Put<int32_t>(slots + 24, 4242); Put<int32_t>(bag + 4, 4242);
        Head(o + 0x830, slots, 2, 2); Head(o + 0x840, bag, 2, 2);
        Slot(20, o, 0);
        std::string s;
        for (const bool deep : { false, true }) { Search q; q.text = "4242"; q.deep = deep; s += "\n  " + Found(q); }
        return s;
    });
    Row("values.fixed-array.ill-told", F, [] {   // a count the class has no room for is no count
        const uintptr_t o = Obj(Class("BP_Row_C", 0x40, { Many(P("IntProperty", "Stats", 0x30, 4), 5) }), "Row");
        for (int i = 0; i < 5; ++i) Put<int32_t>(o + 0x30 + static_cast<uintptr_t>(i) * 4, 4242);
        Slot(20, o, 0);
        Search q; q.text = "4242"; q.deep = true;
        return Found(q);
    });
    // A class's fields are looked at up to a number of them, its containers' among them.
    for (const bool batch : { true, false })
        Row(std::string("values.many-fields") + (batch ? "" : ".one-by-one"), F, [&] {
            constexpr int kMost = 4000;
            std::string s;
            for (const int ahead : { kMost - 2, kMost - 1, kMost }) {
                std::vector<uintptr_t> props;
                for (int i = 0; i < ahead; ++i) props.push_back(P("IntProperty", "N", 0x30, 4));
                props.push_back(P("IntProperty", "Last", 0x34, 4));
                props.push_back(P("ArrayProperty", "List", 0x38, 16, P("IntProperty", "List", 0, 4)));
                const uintptr_t obj = Obj(Class("BP_Many_C", 0x50, props), "Many"), list = Data(8);
                Put<int32_t>(obj + 0x34, 4242); Put<int32_t>(list, 4242); Head(obj + 0x38, list, 1, 1);
                Slot(20, obj, 0);
                Search q; q.text = "4242"; q.batch = batch;
                s += "\n " + N(ahead) + " ahead: " + Found(q);
            }
            return s;
        });
}

// ── the bits of a byte ────────────────────────────────────────────────────────────────────────────────────────

static void Flags() {
    blk("FLAGS: a bool that is one bit of a byte, next to others");
    // Three of one byte: bit 0 is set, bit 2 (the one asked about) is not, bit 5 is.
    const auto flags = [](int32_t at) {
        std::vector<uintptr_t> f;
        for (const int bit : { 0, 2, 5 }) {
            static const char* const names[] = { "First", "", "Third", "", "", "Sixth" };
            f.push_back(Bits(P("BoolProperty", names[bit], at, 1), 1, 0, static_cast<uint8_t>(1 << bit), static_cast<uint8_t>(1 << bit)));
        }
        return f;
    };
    for (const char* want : { "1", "0" }) for (const char* where : { "direct", "array", "set", "map" })
        Row(std::string("flags.") + where + "." + want, F, [&] {
            const std::string w = where;
            const uintptr_t s = Struct("Flags", 4, 4, flags(0));
            uintptr_t cls = 0, obj = 0;
            const uintptr_t data = Data(64);
            if (w == "direct") { cls = Class("BP_Flags_C", 0x40, flags(0x30)); obj = Obj(cls, "Flagged"); B(obj)[0x30] = 0x21; }
            if (w == "array") { cls = Class("BP_Flags_C", 0x40, { P("ArrayProperty", "List", 0x30, 16, P("StructProperty", "List", 0, 4, s)) }); obj = Obj(cls, "Flagged"); B(data)[4] = 0x21; Head(obj + 0x30, data, 2, 2); }
            if (w == "set") { cls = Class("BP_Flags_C", 0x80, { P("SetProperty", "Bag", 0x30, 80, P("StructProperty", "Bag", 0, 4, s)) }); obj = Obj(cls, "Flagged"); B(data)[12] = 0x21; Sparse(obj + 0x30, data, 2); }
            if (w == "map") { cls = Class("BP_Flags_C", 0x80, { P("MapProperty", "By", 0x30, 80, P("IntProperty", "By_Key", 0, 4), P("StructProperty", "By", 0, 4, s)) }); obj = Obj(cls, "Flagged"); B(data)[16 + 4] = 0x21; Sparse(obj + 0x30, data, 2); }
            Slot(20, obj, 0);
            Search q;
            q.dt = DataType::Bool; q.text = want; q.deep = true;
            return Found(q);
        });
}

// ── what a class has none of, and yet holds ───────────────────────────────────────────────────────────────────

static void Holes() {
    blk("HOLES: a value no property names, or one only a deep search reaches, in a class with no property of its type");
    // The class has one property, a name.
    const auto only = [](const char* where) {
        Kind k = Int();
        Vault v = Keep(k, where);
        Fields(v.cls, v.list, P("NameProperty", "Tag", v.Take(8), 8));
        Put<int32_t>(v.cls + DynOff::USTRUCT_PROPSSIZE, (v.at + 15) & ~15);
    };
    for (const char* where : { "map-to-struct", "map-from-struct", "set-of-struct", "nested" })
        Row(std::string("holes.deep-only.") + where, FU, [&] { only(where); Search q; q.text = "4242"; q.deep = true; return Found(q); });
    Row("holes.native-only", FU, [&] { only("hole"); Search q; q.text = "4242"; q.native = true; return Found(q); });
    Row("holes.native-only.any", FU, [&] { only("hole"); Search q; q.dt = DataType::NumericNoByte; q.text = "4242"; q.native = true; return Found(q); });
}

// ── a snapshot ────────────────────────────────────────────────────────────────────────────────────────────────

struct Capture {
    DataType scope = DataType::NumericAll;
    int32_t from = 0, count = 1000, cap = 100;
    bool gameOnly = false, native = false, noNoise = false;
    Aura::NumericFamily family = Aura::NumericFamily::Any;
};
static std::string Taken(const Capture& q = {}) {
    const Aura::SnapshotChunkResult r = Aura::CaptureSnapshotChunk(q.from, q.count, q.gameOnly, q.scope, q.cap, q.native, q.noNoise, q.family);
    std::string s = "took " + N(r.scanned) + " of " + N(r.total);
    if (r.arraysCut) s += ", " + N(r.arraysCut) + " cut";
    if (r.arraysCapped) s += ", " + N(r.arraysCapped) + " capped";
    const auto field = [](const Aura::SnapshotField& f) { return " " + f.name + ":" + f.type + "@" + N(f.offset) + "=" + f.hex; };
    for (const Aura::SnapshotObject& o : r.objects) {
        Line l;
        l.s = "\n    #" + N(o.index) + " " + o.className + " " + o.name + " in " + o.outerClassName + " " + o.path;
        l.Ptr("at", o.addr); l.Yes("cut", o.arraysCut); l.Yes("capped", o.arraysCapped);
        for (const auto& f : o.fields) l.s += "\n       " + field(f);
        for (const auto& a : o.arrays) for (const auto& e : a.elements) {
            l.s += "\n        " + a.field + "[" + N(e.index) + "]" + (e.keyName.empty() ? "" : " " + e.keyName + "=" + e.keyValue) + ":";
            for (const auto& f : e.fields) l.s += field(f);
        }
        s += l.s;
    }
    return s;
}
static void Snapshots() {
    blk("SNAPSHOT: what is written down of every object");
    Row("snapshot.everything", FU, [&] { Keep(Int()); return Taken(); });
    Row("snapshot.fixed-array", FU, [&] { Shelf(); return Taken(); });
    // [WIDE-ENUM-LOW-BYTE] All of its bytes, as the integer it is; beside a one-byte enum, which a scope without bytes leaves out.
    Row("snapshot.wide-enum", FU, [&] { Keep({ "EnumProperty", 4, Num<int32_t>(24000), [] { return P("IntProperty", "Under", 0, 4); } }); return Taken(); });
    Row("snapshot.wide-enum.no-byte", F, [&] {
        const uintptr_t o = Obj(Class("BP_Door_C", 0x40, { P("EnumProperty", "Wide", 0x30, 4), P("EnumProperty", "Small", 0x34, 1) }), "Door");
        Put<int32_t>(o + 0x30, 24000); B(o)[0x34] = 7;
        Slot(20, o, 0);
        std::string s = Taken();
        Capture q; q.scope = DataType::NumericNoByte;
        return s + "\n  " + Taken(q);
    });
    Row("snapshot.fixed-array.many", F, [&] {   // 512 of an object past the first, in structs and out; the field after them is there
        const uintptr_t pair = Struct("Pair", 8, 4, { P("IntProperty", "A", 0, 4), P("IntProperty", "B", 4, 4) });
        const uintptr_t o = Obj(Class("BP_Long_C", 0x3000, { Many(P("IntProperty", "Long", 0x30, 4), 600), Many(P("StructProperty", "Pairs", 0x1000, 8, pair), 600), P("IntProperty", "Last", 0x2FF0, 4) }), "Long", 0, 0x3000);
        Slot(20, o, 0);
        const auto r = Aura::CaptureSnapshotChunk(0, 100, true, Capture().scope, Capture().cap, false, false, Aura::NumericFamily::Any);
        const auto& f = r.objects.at(0).fields;
        std::string s = N(static_cast<int64_t>(f.size()));
        for (size_t i = 1; i < f.size(); ++i) if (f[i].name.substr(0, 4) != f[i - 1].name.substr(0, 4)) s += " " + f[i - 1].name + "|" + f[i].name;
        return s + " " + f.back().name;
    });
    Row("snapshot.native", FU, [&] { Keep(Int(), "direct hole"); Capture q; q.native = true; q.gameOnly = true; return Taken(q); });
    Row("snapshot.native-only", F, [&] {   // a class that declares nothing
        const uintptr_t cls = Class("BP_Bare_C", 0x40), obj = Obj(cls, "Bare");
        Put<int32_t>(obj + 0x30, 4242);
        Slot(20, obj, 0);
        Capture q; q.native = true; q.gameOnly = true;
        return Taken(q);
    });
    // One number of each type, directly, in a struct, and in an array of structs.
    const auto numbers = [](const char* name = "BP_Numbers_C", int slot = 20) {
        static const std::pair<const char*, int32_t> kTypes[] = { { "Int8Property", 1 }, { "ByteProperty", 1 }, { "Int16Property", 2 }, { "UInt16Property", 2 }, { "IntProperty", 4 }, { "UInt32Property", 4 }, { "Int64Property", 8 }, { "UInt64Property", 8 }, { "FloatProperty", 4 }, { "DoubleProperty", 8 }, { "BoolProperty", 1 }, { "NameProperty", 8 }, { "ObjectProperty", 8 } };
        const auto fields = [](int32_t from) {
            std::vector<uintptr_t> f;
            for (const auto& [type, size] : kTypes) { from = (from + size - 1) / size * size; f.push_back(P(type, (std::string("A") + type).substr(0, strlen(type) - 7).c_str(), from, size)); from += size; }
            return f;
        };
        const uintptr_t in = Struct("Numbers", 72, 8, fields(0)), nest = Struct("Nest", 80, 8, { P("StructProperty", "Deep", 8, 72, in) });
        std::vector<uintptr_t> all = fields(0x30);
        all.push_back(P("StructProperty", "In", 0x80, 80, nest));
        all.push_back(P("ArrayProperty", "Rows", 0xD0, 16, P("StructProperty", "Rows", 0, 72, in)));
        const uintptr_t cls = Class(name, 0xE0, all), obj = Obj(cls, "Numbers"), data = Data(72);
        for (int i = 0; i < 0xA0; ++i) B(obj)[0x30 + i] = static_cast<uint8_t>(i + 1);
        for (int i = 0; i < 72; ++i) B(data)[i] = static_cast<uint8_t>(i + 0x81);
        Head(obj + 0xD0, data, 1, 1);
        Slot(slot, obj, 0);
    };
    for (const auto& [what, family] : { std::pair<const char*, Aura::NumericFamily>{ "any", Aura::NumericFamily::Any }, { "integers", Aura::NumericFamily::IntegersOnly }, { "floats", Aura::NumericFamily::FloatsOnly } })
        for (const DataType scope : { DataType::NumericAll, DataType::NumericNoByte, DataType::Int32 })
            Row(std::string("snapshot.numbers.") + what + (scope == DataType::NumericAll ? "" : scope == DataType::NumericNoByte ? ".no-byte" : ".not-a-scope"), F, [&] {
                numbers();
                Capture q; q.scope = scope; q.family = family;
                return Taken(q);
            });
    Row("snapshot.native.families", F, [&] {   // an integer and a float no property names, and a byte and a pointer
        const uintptr_t cls = Class("BP_Bare_C", 0x60), obj = Obj(cls, "Bare");
        Put<int32_t>(obj + 0x30, 4242);
        Put<float>(obj + 0x38, 12.5f);
        Put<uintptr_t>(obj + 0x40, g_hero);
        B(obj)[0x48] = 7;
        Slot(20, obj, 0);
        std::string s;
        for (const auto family : { Aura::NumericFamily::Any, Aura::NumericFamily::IntegersOnly, Aura::NumericFamily::FloatsOnly }) for (const DataType scope : { DataType::NumericAll, DataType::NumericNoByte, DataType::Int32 }) {
            Capture q; q.native = true; q.gameOnly = true; q.family = family; q.scope = scope;
            s += "\n  " + Taken(q);
        }
        return s;
    });
    Row("snapshot.native.many", F, [&] {   // 256 of an object
        const uintptr_t cls = Class("BP_Bare_C", 0x700), obj = Obj(cls, "Bare", 0, 0x800);
        for (int i = 0; i < 400; ++i) Put<int32_t>(obj + 0x30 + static_cast<uintptr_t>(i) * 4, 100000 + i);   // two of them are no address
        Slot(20, obj, 0);
        Capture q; q.native = true; q.from = 20; q.count = 1;
        const auto r = Aura::CaptureSnapshotChunk(q.from, q.count, false, q.scope, q.cap, true, false, q.family);
        const auto& f = r.objects.at(0).fields;
        return N(static_cast<int64_t>(f.size())) + ", the last " + f.back().name + "=" + f.back().hex;
    });
    Row("snapshot.range", F, [&] {
        for (int i = 0; i < 4; ++i) Keep(Int(), "direct", ("BP_V" + N(i) + "_C").c_str(), 20 + i);
        std::string s;
        for (const auto& [from, count] : { std::pair<int32_t, int32_t>{ 21, 2 }, { 22, 100 }, { -5, 21 }, { 23, 0 }, { 24, 5 }, { 0, -1 }, { 100, 5 } }) {
            Capture q; q.from = from; q.count = count; q.gameOnly = true;
            s += "\n  " + N(from) + " and " + N(count) + ": " + Taken(q);
        }
        return s;
    });
    Row("snapshot.who", F, [&] {   // no name, no class, an engine's class, one with nothing in it
        Keep(Int(), "direct", "BP_Good_C", 20);
        Put<int32_t>(Keep(Int(), "direct", "BP_Nameless_C", 21).obj + Grimoire::OFF_UOBJECT_NAME, kNoText);
        Slot(22, Obj(0, "Classless"), 0);
        const Vault e = Keep(Int(), "direct", "Level", 23);
        Put(e.cls + DynOff::UOBJECT_OUTER, Obj(Meta("Package"), "/Script/Engine"));
        Slot(24, Obj(Class("BP_Bare_C", 0x40), "Bare"), 0);
        Capture q;
        std::string s = Taken(q);
        q.gameOnly = true;
        return s + "\n  " + Taken(q);
    });
    Row("snapshot.quiet", F, [&] {   // the classes left out as the engine's, and those kept in spite of it
        const uintptr_t engine = Obj(Meta("Package"), "/Script/Engine"), game = Obj(Meta("Package"), "/Script/MyGame");
        int slot = 20;
        const auto kind = [&](const char* name, uintptr_t pkg, uintptr_t super) {
            const uintptr_t c = Class(name, 0x40, { P("IntProperty", "Size", 0x30, 4) }, super);
            Put(c + DynOff::UOBJECT_OUTER, pkg);
            for (int i = 0; i < 2; ++i) Slot(slot++, Obj(c, std::string("A ") + name + N(i)), 0);
            return c;
        };
        const uintptr_t actor = kind("Actor", engine, 0), widget = kind("UserWidget", engine, 0);
        kind("Light", engine, actor); kind("GameActor", game, actor); kind("GameWidget", game, widget); kind("GameThing", game, 0); kind("World", engine, 0);
        std::string s;
        for (const bool quiet : { false, true }) { Capture q; q.noNoise = quiet; q.from = 20; s += "\n  " + Taken(q); }
        return s;
    });
    Row("snapshot.gameplay", F, [&] {   // an array of plain numbers is kept for an actor, and for nobody else
        std::string s;
        const uintptr_t actor = Class("Actor", 0x30);
        for (const bool is : { true, false }) {
            const uintptr_t c = Class(is ? "BP_Pawn_C" : "BP_Thing_C", 0xA0, { P("ArrayProperty", "Gauge", 0x30, 16, P("FloatProperty", "Gauge", 0, 4)), P("SetProperty", "Ids", 0x40, 80, P("IntProperty", "Ids", 0, 4)) }, is ? actor : 0), o = Obj(c, "It"), d = Data(12), e = Data(36);
            for (int i = 0; i < 3; ++i) { Put<float>(d + 4u * static_cast<uintptr_t>(i), 1.5f + static_cast<float>(i)); Put<int32_t>(e + 12u * static_cast<uintptr_t>(i), 7 + i); }
            Head(o + 0x30, d, 3, 3);
            Sparse(o + 0x40, e, 3, { 1 });
            Slot(is ? 20 : 21, o, 0);
        }
        Capture q; q.from = 20;
        s = Taken(q);
        for (const int32_t cap : { 2, 0, -1 }) { q.cap = cap; s += "\n  at most " + N(cap) + ": " + Taken(q); }
        return s;
    });
    // What tells one element of an array from another, whatever its place.
    const auto keyed = [](const std::vector<std::tuple<const char*, const char*, int32_t>>& key) {
        std::vector<uintptr_t> in = { P("FloatProperty", "Load", 0, 4) };
        int32_t at = 8;
        for (const auto& [type, name, size] : key) { in.push_back(P(type, name, at, size)); at += 8; }
        const uintptr_t c = Class("BP_Cargo_C", 0x40, { P("ArrayProperty", "Cargo", 0x30, 16, P("StructProperty", "Cargo", 0, at, Struct("Slot", at, 8, in))) }), o = Obj(c, "Hold"), d = Data(static_cast<size_t>(at) * 2);
        for (int i = 0; i < 2; ++i) {
            const uintptr_t e = d + static_cast<uintptr_t>(at) * static_cast<uintptr_t>(i);
            Put<float>(e, 2.0f);
            int32_t to = 8;
            for (const auto& k : key) {
                if (std::string(std::get<0>(k)) == "NameProperty") Name(e + to, i ? "Fuel" : "Ore", i ? 3 : 0);
                else Put<int64_t>(e + to, i ? -2 : 1);
                to += 8;
            }
        }
        Head(o + 0x30, d, 2, 2);
        Slot(20, o, 0);
        Capture q; q.from = 20; q.family = Aura::NumericFamily::FloatsOnly;
        return Taken(q);
    };
    for (const auto& [type, size] : { std::pair<const char*, int32_t>{ "Int8Property", 1 }, { "ByteProperty", 1 }, { "Int16Property", 2 }, { "UInt16Property", 2 }, { "IntProperty", 4 }, { "UInt32Property", 4 }, { "Int64Property", 8 }, { "UInt64Property", 8 }, { "NameProperty", 8 }, { "BoolProperty", 1 } })
        Row(std::string("snapshot.key.") + type, F, [&] { return keyed({ { type, "Kind", size } }); });
    Row("snapshot.key.choice", F, [&] {
        std::string s = keyed({ { "IntProperty", "Count", 4 }, { "NameProperty", "Colour", 8 }, { "NameProperty", "ItemID", 8 } });
        s += "\n  " + keyed({ { "IntProperty", "Count", 4 }, { "NameProperty", "Colour", 8 } });
        return s;
    });
    Row("snapshot.key.of-a-map", F, [&] {   // structs on both sides
        const uintptr_t key = Struct("Key", 8, 4, { P("IntProperty", "Id", 0, 4), P("FloatProperty", "Rank", 4, 4) }), value = Struct("Value", 16, 4, { P("NameProperty", "Tag", 0, 8), P("FloatProperty", "Load", 8, 4) });
        const uintptr_t c = Class("BP_Book_C", 0x80, { P("MapProperty", "Book", 0x30, 80, P("StructProperty", "Book_Key", 0, 8, key), P("StructProperty", "Book", 0, 16, value)) }), o = Obj(c, "Book"), d = Data(64);
        for (int i = 0; i < 2; ++i) {
            const uintptr_t e = d + 32u * static_cast<uintptr_t>(i);
            Put<int32_t>(e, 70 + i); Put<float>(e + 4, 1.0f); Name(e + 8, i ? "Fuel" : "Ore"); Put<float>(e + 16, 2.0f);
        }
        Sparse(o + 0x30, d, 2);
        Slot(20, o, 0);
        Capture q; q.from = 20;
        return Taken(q);
    });
    Row("snapshot.too-much", F, [&] {   // more elements than one object may cost, and an object beside it that is whole
        const uintptr_t row = Struct("Row", 16, 8, { P("ArrayProperty", "Cells", 0, 16, P("IntProperty", "Cells", 0, 4)) });
        const uintptr_t c = Class("BP_Sheet_C", 0x40, { P("ArrayProperty", "Rows", 0x30, 16, P("StructProperty", "Rows", 0, 16, row)) }), o = Obj(c, "Sheet"), rows = Data(16 * 60), cells = Data(4 * 1000);
        for (int i = 0; i < 1000; ++i) Put<int32_t>(cells + 4u * static_cast<uintptr_t>(i), i);
        for (int i = 0; i < 60; ++i) Head(rows + 16u * static_cast<uintptr_t>(i), cells, 1000, 1000);
        Head(o + 0x30, rows, 60, 60);
        Slot(20, o, 0);
        Keep(Int(), "array-of-struct", "BP_Small_C", 21);
        const auto usual = Aura::g_snapshotObjectBackstop;
        Aura::g_snapshotObjectBackstop = std::chrono::hours(1);   // the count decides, however slow the build under test
        const auto r = Aura::CaptureSnapshotChunk(20, 2, false, DataType::NumericAll, 1000, false, false, Aura::NumericFamily::Any);
        Aura::g_snapshotObjectBackstop = std::chrono::milliseconds(-1);   // no time at all
        const auto late = Aura::CaptureSnapshotChunk(20, 1, false, DataType::NumericAll, 1000, false, false, Aura::NumericFamily::Any);
        Aura::g_snapshotObjectBackstop = usual;
        std::string s = N(r.arraysCut) + " cut, with no time " + N(late.arraysCut) + " cut of " + N(static_cast<int64_t>(late.objects.empty() ? 0 : late.objects[0].arrays.size())) + " arrays";
        for (const auto& so : r.objects) { size_t n = 0; for (const auto& a : so.arrays) n += a.elements.size(); s += "\n  " + so.className + ": " + N(static_cast<int64_t>(n)) + " in " + N(static_cast<int64_t>(so.arrays.size())) + (so.arraysCut ? ", cut" : ""); }
        return s + "\n  said " + N(static_cast<int64_t>(Said("budget")));
    });
    Row("snapshot.longer", F, [&] {   // containers longer than what is kept of one, and those that only look it
        int32_t at = 20;
        const auto put = [&](const char* name, uintptr_t prop, const std::function<void(uintptr_t)>& fill, uintptr_t super = 0) {
            const uintptr_t o = Obj(Class((std::string("BP_") + name + "_C").c_str(), 0x80, { prop }, super), name);
            fill(o + 0x30);
            Slot(at++, o, 0);
        };
        const auto ints = [](int n) { const uintptr_t d = Data(4 * 8); for (int i = 0; i < n; ++i) Put<int32_t>(d + 4u * static_cast<uintptr_t>(i), i + 1); return d; };
        const uintptr_t row = Struct("Row", 4, 4, { P("IntProperty", "Id", 0, 4) });
        const auto rows = [&] { return P("ArrayProperty", "Rows", 0x30, 16, P("StructProperty", "Rows", 0, 4, row)); };
        put("Same", rows(), [&](uintptr_t a) { Head(a, ints(3), 3, 8); });      // as long as the cap, with room for more
        put("Longer", rows(), [&](uintptr_t a) { Head(a, ints(4), 4, 4); });
        put("Names", P("ArrayProperty", "Tags", 0x30, 16, P("NameProperty", "Tags", 0, 8)), [&](uintptr_t a) { Head(a, Data(8 * 8), 8, 8); });
        put("Plain", P("ArrayProperty", "Nums", 0x30, 16, P("IntProperty", "Nums", 0, 4)), [&](uintptr_t a) { Head(a, ints(4), 4, 4); });   // not a class whose own arrays are kept
        const uintptr_t grid = Struct("Grid", 16, 8, { P("ArrayProperty", "Cells", 0, 16, P("IntProperty", "Cells", 0, 4)) });
        put("Nested", P("ArrayProperty", "Grids", 0x30, 16, P("StructProperty", "Grids", 0, 16, grid)), [&](uintptr_t a) { const uintptr_t d = Data(16); Head(d, ints(4), 4, 4); Head(a, d, 1, 1); });
        const auto set = [&] { return P("SetProperty", "Parts", 0x30, 80, P("StructProperty", "Parts", 0, 4, row)); };
        put("SetFree", set(), [&](uintptr_t a) { Sparse(a, Data(12 * 5), 5, { 3, 4 }); });   // the slots past the cap hold nothing
        put("SetHeld", set(), [&](uintptr_t a) { Sparse(a, Data(12 * 5), 5, { 3 }); });
        put("SetLate", set(), [&](uintptr_t a) { Sparse(a, Data(12 * 5), 5, { 0, 1, 2 }); });   // all it holds is past the cap
        const auto grids = [&] { return P("ArrayProperty", "Grids", 0x30, 16, P("StructProperty", "Grids", 0, 16, grid)); };
        put("GridLate", grids(), [&](uintptr_t a) { const uintptr_t d = Data(16 * 4); Head(d + 48, ints(2), 2, 2); Head(a, d, 4, 4); });
        const auto map = [&](const char* name, const char* value, uintptr_t super = 0) {
            put(name, P("MapProperty", "Book", 0x30, 80, P("NameProperty", "Key", 0, 8), P(value, "Value", 0, 8)), [&](uintptr_t a) { Sparse(a, Data(24 * 5), 5, { 0, 1, 2 }); }, super);
        };
        map("MapPlain", "DoubleProperty");   // as Plain
        map("MapLate", "DoubleProperty", Class("Actor", 0x30, {}));
        map("MapNames", "NameProperty");
        const uintptr_t tags = Struct("Tags", 16, 8, { P("ArrayProperty", "Words", 0, 16, P("NameProperty", "Words", 0, 8)) });
        put("TagRows", P("ArrayProperty", "Lists", 0x30, 16, P("StructProperty", "Lists", 0, 16, tags)), [&](uintptr_t a) { Head(a, Data(16 * 5), 5, 5); });
        const uintptr_t kids = P("StructProperty", "Kids", 0, 16, tags), node = Struct("Node", 16, 8, { P("ArrayProperty", "Kids", 0, 16, kids) });
        Put(kids + DynOff::FSTRUCTPROP_STRUCT, node);   // holds more of itself, and no number
        put("Tree", P("ArrayProperty", "Nodes", 0x30, 16, P("StructProperty", "Nodes", 0, 16, node)), [&](uintptr_t a) { Head(a, Data(16 * 5), 5, 5); });
        Capture q; q.from = 20; q.cap = 3;
        return Taken(q);
    });
    Row("snapshot.wide-struct", F, [&] {   // 512 numbers of an object's structs
        std::vector<uintptr_t> in, out;
        for (int i = 0; i < 100; ++i) in.push_back(P("IntProperty", ("N" + N(i)).c_str(), i * 4, 4));
        const uintptr_t s = Struct("Wide", 400, 4, in);
        for (int i = 0; i < 6; ++i) out.push_back(P("StructProperty", ("S" + N(i)).c_str(), 0x30 + i * 400, 400, s));
        out.push_back(P("StructProperty", "NoStruct", 0x990, 8));
        Slot(20, Obj(Class("BP_Wide_C", 0x1000, out), "Wide", 0, 0x1000), 0);
        const auto r = Aura::CaptureSnapshotChunk(20, 1, false, DataType::NumericAll, 100, false, false, Aura::NumericFamily::Any);
        const auto& f = r.objects.at(0).fields;
        return N(static_cast<int64_t>(f.size())) + ", the last " + f.back().name + "@" + N(f.back().offset);
    });
    Row("snapshot.unreadable", F, [&] {   // an object that ends before its class does
        const uintptr_t cls = Class("BP_Torn_C", 0x80, { P("IntProperty", "Here", 0x30, 4), P("IntProperty", "Gone", 0x50, 4), P("StructProperty", "Half", 0x38, 0x20, Struct("Half", 0x20, 4, { P("IntProperty", "In", 0, 4), P("IntProperty", "Out", 0x1C, 4) })) });
        const uintptr_t o = Edge(0, 0x48, "torn");
        Put(o + Grimoire::OFF_UOBJECT_CLASS, cls);
        Put<int32_t>(o + Grimoire::OFF_UOBJECT_NAME, FName("Torn"));
        Put<int32_t>(o + 0x30, 5);
        Slot(20, o, 0);
        Capture q; q.from = 20;
        return Taken(q);
    });
    Row("snapshot.cancelled", F, [&] { Keep(Int()); Tot::g_perCommand.store(true); const std::string s = Taken(); Tot::g_perCommand.store(false); return s + "\n  said " + N(static_cast<int64_t>(Said("cancelled"))); });
}

// ── how a search is asked ─────────────────────────────────────────────────────────────────────────────────────

static const char* Of(ScanType st) {
    switch (st) {
        case ScanType::Exact: return "exact";            case ScanType::Bigger: return "bigger";
        case ScanType::Smaller: return "smaller";        case ScanType::Between: return "between";
        case ScanType::Contains: return "contains";      case ScanType::StartsWith: return "starts";
        case ScanType::EndsWith: return "ends";          
        case ScanType::Changed: return "changed";        case ScanType::Unchanged: return "unchanged";
        case ScanType::Increased: return "increased";    case ScanType::Decreased: return "decreased";
        default: return "other";
    }
}
// An array of numbers in a class of its own: five values around the one asked about.
static uintptr_t Ladder(const char* prop, int32_t size, const std::function<void(uintptr_t, int)>& put, const char* name = "BP_Ladder_C", int slot = 20) {
    const uintptr_t cls = Class(name, 0x40, { P("ArrayProperty", "Steps", 0x30, 16, P(prop, "Steps", 0, size)) }), obj = Obj(cls, "Ladder"), data = Data(static_cast<size_t>(size) * 5);
    for (int i = 0; i < 5; ++i) put(data + static_cast<uintptr_t>(size) * static_cast<uintptr_t>(i), i);
    Head(obj + 0x30, data, 5, 8);
    Slot(slot, obj, 0);
    return obj;
}
static void Asked() {
    blk("ASKED: every way to compare, and the limits of a search");
    // 10, 20, 30, 40, 50 (or their negatives, for a type that has them), asked about 30, and 20 to 40.
    for (const ScanType st : { ScanType::Exact, ScanType::Bigger, ScanType::Smaller, ScanType::Between, ScanType::Changed, ScanType::Unchanged, ScanType::Increased, ScanType::Decreased })
        for (const DataType dt : { DataType::Int32, DataType::NumericNoByte })
            Row(std::string("asked.") + Of(st) + (dt == DataType::Int32 ? ".int32" : ".any"), F, [&] {
                Ladder("IntProperty", 4, [](uintptr_t at, int i) { Put<int32_t>(at, 10 * i + 10); });
                Search q;
                q.dt = dt; q.st = st; q.text = st == ScanType::Between ? "20" : "30"; q.text2 = "40";
                return Found(q);
            });
    Row("asked.bigger.negative", F, [&] {   // every unsigned number is above it, and so is one
        Ladder("UInt32Property", 4, [](uintptr_t at, int i) { Put<uint32_t>(at, static_cast<uint32_t>(i)); });
        Ladder("IntProperty", 4, [](uintptr_t at, int i) { Put<int32_t>(at, -3 * i); }, "BP_Signed_C", 21);
        Search q;
        q.dt = DataType::NumericAll; q.st = ScanType::Bigger; q.text = "-5";
        return Found(q);
    });
    static const wchar_t* const words[] = { L"Iron Sword", L"iron sword", L"Sword", L"Swordfish", L"Bow" };
    for (const ScanType st : { ScanType::Exact, ScanType::Contains, ScanType::StartsWith, ScanType::EndsWith, ScanType::Bigger, ScanType::Changed }) for (const bool match : { false, true })
        Row(std::string("asked.") + Of(st) + (match ? ".string.case" : ".string"), F, [&] {
            Ladder("StrProperty", 16, [](uintptr_t at, int i) { Wide(at, words[i]); });
            Search q;
            q.dt = DataType::FString; q.st = st; q.text = "Sword"; q.match = match;
            return Found(q);
        });
    Row("asked.string.nothing", F, [&] {
        Ladder("StrProperty", 16, [](uintptr_t at, int i) { Wide(at, words[i]); });
        Search q;
        q.dt = DataType::FString; q.st = ScanType::Contains;
        return Found(q);
    });
    for (const ScanType st : { ScanType::Exact, ScanType::Bigger, ScanType::Smaller, ScanType::Between })
        Row(std::string("asked.") + Of(st) + ".vector", F, [&] {
            const uintptr_t v = Triple<float>("Vector"), cls = Class("BP_Ladder_C", 0x40, { P("ArrayProperty", "Steps", 0x30, 16, P("StructProperty", "Steps", 0, 12, v)) });
            const uintptr_t obj = Obj(cls, "Ladder"), data = Data(60);
            for (int i = 0; i < 5; ++i) Three<float>(10.0f * i, 20.0f, 30.0f)(data + 12u * static_cast<uintptr_t>(i));
            Head(obj + 0x30, data, 5, 5);
            Slot(20, obj, 0);
            Search q;
            q.dt = DataType::FVector; q.st = st; q.text = st == ScanType::Bigger ? "20,10,10" : st == ScanType::Smaller ? "20,30,40" : "20,20,30"; q.text2 = "30,20,30";
            return Found(q);
        });

    // Three objects of a game class, one of the engine's and one of an engine's kind of noise.
    const auto crowd = [] {
        for (int i = 0; i < 3; ++i) Keep(Int(), "direct", i ? "BP_Vault_C" : "BP_First_C", 20 + i);
        const uintptr_t pkg = Obj(Meta("Package"), "/Script/Engine"), cls = Class("Texture2D", 0x40, { P("IntProperty", "Size", 0x30, 4) });
        Put(cls + DynOff::UOBJECT_OUTER, pkg);
        const uintptr_t obj = Obj(cls, "Grass");
        Put<int32_t>(obj + 0x30, 4242);
        Slot(30, obj, 0);
        const uintptr_t none = Obj(cls, "None");
        Put<int32_t>(none + 0x30, 4242);
        Slot(31, none, 0);
        Slot(32, cls, 0);   // a class is not an instance
        const uintptr_t lost = Obj(0, "Classless");
        Slot(33, lost, 0);
    };
    Row("asked.crowd", F, [&] { crowd(); Search q; q.text = "4242"; q.gameOnly = false; return Found(q); });
    Row("asked.crowd.game", F, [&] { crowd(); Search q; q.text = "4242"; return Found(q); });
    Row("asked.crowd.quiet", F, [&] { crowd(); Search q; q.text = "4242"; q.gameOnly = false; q.noNoise = true; return Found(q); });
    Row("asked.crowd.newest", F, [&] { crowd(); Search q; q.text = "4242"; q.gameOnly = false; q.newest = true; return Found(q); });
    Row("asked.crowd.two", F, [&] { crowd(); Search q; q.text = "4242"; q.gameOnly = false; q.most = 2; return Found(q); });
    Row("asked.crowd.cancelled", F, [&] {
        crowd();
        Search q; q.text = "4242";
        Tot::g_perCommand.store(true);
        const std::string s = Found(q);
        Tot::g_perCommand.store(false);
        return s;
    });
    // A limit met inside each kind of container.
    for (const char* where : { "array", "array-of-struct", "set", "map-value", "map-key", "set-of-struct", "map-to-struct", "nested" })
        Row(std::string("asked.most.") + where, F, [&] {
            Kind k = Int();
            k.put = [](uintptr_t) {};
            Keep(k, where);   // every element is 0
            Search q; q.text = "0"; q.most = 1; q.deep = true;
            return Found(q);
        });
    // One read of an object's body, or one of every field: the same answer.
    for (const bool batch : { true, false })
        Row(std::string("asked.body.") + (batch ? "once" : "by-field"), F, [&] {
            std::vector<uintptr_t> f;
            for (int i = 0; i < 24; ++i) f.push_back(P(i % 3 ? "IntProperty" : "FloatProperty", ("F" + N(i)).c_str(), 0x30 + i * 4, 4));
            f.push_back(P("OptionalProperty", "Maybe", 0x90, 8, P("IntProperty", "Maybe", 0, 4)));
            const uintptr_t obj = Obj(Class("BP_Wide_C", 0xA0, f), "Wide");
            for (int i = 0; i < 24; ++i) { if (i % 3) Put<int32_t>(obj + 0x30 + static_cast<uintptr_t>(i) * 4, i % 2 ? 7 : 8); else Put<float>(obj + 0x30 + static_cast<uintptr_t>(i) * 4, 7.0f); }
            Put<int32_t>(obj + 0x90, 7);
            B(obj)[0x94] = 1;
            Slot(20, obj, 0);
            Search q; q.dt = DataType::NumericNoByte; q.text = "7"; q.batch = batch;
            return Found(q);
        });
    // An object whose last fields are on a page nobody can read.
    for (const bool batch : { true, false })
        Row(std::string("asked.body.torn.") + (batch ? "once" : "by-field"), F, [&] {
            std::vector<uintptr_t> f;
            for (int i = 0; i < 24; ++i) f.push_back(P("IntProperty", ("F" + N(i)).c_str(), 0x30 + i * 4, 4));
            const uintptr_t cls = Class("BP_Torn_C", 0x90, f), obj = Edge(0, 0x40, "Torn");
            Put(obj + Grimoire::OFF_UOBJECT_CLASS, cls);
            Put<int32_t>(obj + Grimoire::OFF_UOBJECT_NAME, FName("Torn"));
            for (int i = 0; i < 4; ++i) Put<int32_t>(obj + 0x30 + static_cast<uintptr_t>(i) * 4, 7);
            Slot(20, obj, 0);
            Search q; q.text = "7"; q.batch = batch;
            return Found(q);
        });
    // A class that inherits: each field says who declared it.
    Row("asked.inherited", F, [&] {
        const uintptr_t base = Class("BP_Base_C", 0x38, { P("IntProperty", "Old", 0x30, 4) });
        const uintptr_t obj = Obj(Class("BP_Derived_C", 0x40, { P("IntProperty", "New", 0x38, 4) }, base), "Heir");
        Put<int32_t>(obj + 0x30, 5); Put<int32_t>(obj + 0x38, 5);
        Slot(20, obj, 0);
        Search q; q.text = "5";
        return Found(q);
    });
}

// ── what is not there to be read ──────────────────────────────────────────────────────────────────────────────

static void Broken() {
    blk("BROKEN: containers that are empty, damaged or gone");
    struct Bad { const char* label; std::function<void(uintptr_t, uintptr_t)> make; };
    const std::vector<Bad> bad = {
        { "empty", [](uintptr_t at, uintptr_t d) { Head(at, d, 0, 4); } },
        { "negative", [](uintptr_t at, uintptr_t d) { Head(at, d, -1, 4); } },
        { "huge", [](uintptr_t at, uintptr_t d) { Head(at, d, 10'000'001, 10'000'001); } },
        { "more-than-room", [](uintptr_t at, uintptr_t d) { Head(at, d, 3, 2); } },
        { "no-data", [](uintptr_t at, uintptr_t) { Head(at, 0, 3, 3); } },
        { "gone", [](uintptr_t at, uintptr_t) { Head(at, 0x10, 3, 3); } },
    };
    for (const char* where : { "array", "array-of-struct", "set", "map-value", "map-key", "set-of-struct", "map-to-struct", "nested" }) for (const Bad& b : bad)
        Row(std::string("broken.") + where + "." + b.label, F, [&] {
            const Vault v = Keep(Int(), where);
            uintptr_t d = 0;
            memcpy(&d, B(v.obj) + 0x30, 8);
            b.make(v.obj + 0x30, d);
            Search q; q.text = "4242"; q.deep = true;
            const std::string s = Found(q);
            return s;
        });
    // Memory that does not read is no 0.
    struct Nought { const char* label; DataType dt; const char* text; Kind kind; };
    const auto nothing = [](uintptr_t) {};
    const std::vector<Nought> noughts = {
        { "int32", DataType::Int32, "0", { "IntProperty", 4, nothing, {} } },
        { "bool", DataType::Bool, "0", { "BoolProperty", 1, nothing, {} } },
        { "any", DataType::NumericAll, "0", { "IntProperty", 4, nothing, {} } },
        { "vector", DataType::FVector, "0,0,0", { "StructProperty", 12, nothing, [] { return Triple<float>("Vector"); }, 4 } },
        { "wide-vector", DataType::FVector, "0,0,0", { "StructProperty", 24, nothing, [] { return Triple<double>("Vector"); }, 8 } },
    };
    for (const Nought& n : noughts) for (const char* where : { "array", "array-of-struct", "set", "map-value", "map-key", "set-of-struct", "map-to-struct" })
        Row(std::string("broken.nought.") + n.label + "." + where, F, [&] {
            std::string s;
            int slot = 20;
            for (const Bad& b : bad) {
                const Vault v = Keep(n.kind, where, "BP_Vault_C", slot);
                b.make(v.obj + 0x30, Get(v.obj + 0x30));
                Search q; q.dt = n.dt; q.text = n.text; q.deep = true;
                const auto r = Look(q);
                s += std::string("\n  ") + b.label + ": " + N(static_cast<int64_t>(r.candidates.size()));
                Slot(slot, 0, 0);
            }
            {   // the last of three elements is on a page nobody can read
                const Vault v = Keep(n.kind, where, "BP_Vault_C", slot);
                const uintptr_t old = Get(v.obj + 0x30), whole = g_named.lower_bound(old)->second.size, cut = whole / 3 * 2, torn = Edge(0, cut, "Torn");
                memcpy(B(torn), B(old), cut);
                Put(v.obj + 0x30, torn);
                Search q; q.dt = n.dt; q.text = n.text; q.deep = true;
                s += "\n  torn: " + Found(q);
            }
            return s;
        });
    for (const Nought& n : noughts) for (const bool batch : { true, false })
        Row(std::string("broken.nought.") + n.label + (batch ? ".body" : ".body.by-field"), F, [&] {
            const uintptr_t meta = n.kind.meta ? n.kind.meta() : 0;
            std::vector<uintptr_t> f;
            const int32_t step = (n.kind.size + 7) & ~7;
            for (int i = 0; i < 6; ++i) f.push_back(Leaf(n.kind, ("F" + N(i)).c_str(), 0x30 + i * step, meta));
            f.push_back(P("OptionalProperty", "Maybe", 0x30 + 6 * step, step + 8, Leaf(n.kind, "Maybe", 0, meta)));
            const uintptr_t cls = Class("BP_Torn_C", 0x38 + 7 * step, f), obj = Edge(0, 0x30 + static_cast<size_t>(step) * 2, "Torn");
            Put(obj + Grimoire::OFF_UOBJECT_CLASS, cls);
            Put<int32_t>(obj + Grimoire::OFF_UOBJECT_NAME, FName("Torn"));
            Slot(20, obj, 0);
            Search q; q.dt = n.dt; q.text = n.text; q.batch = batch;
            return Found(q);
        });
    // What an optional without a value of its own to say "set" looks like, when it is and when it is not.
    struct Slim { const char* label; const char* prop; int32_t size; DataType dt; std::function<void(uintptr_t)> set, unset; };
    const std::vector<Slim> slim = {
        { "string", "StrProperty", 16, DataType::FString, [](uintptr_t at) { Wide(at, L"Sword"); }, [](uintptr_t at) { Wide(at, L"Sword"); Put<int32_t>(at + 12, -1); } },
        { "name", "NameProperty", 8, DataType::FName, [](uintptr_t at) { Name(at, "Sword"); }, [](uintptr_t at) { Put<uint64_t>(at, ~0ull); } },
        { "text", "TextProperty", 24, DataType::FText, [](uintptr_t at) { Text(at, L"Sword"); }, [](uintptr_t at) { Text(at, L"Sword"); Put<uintptr_t>(at, 0); } },
        { "int", "IntProperty", 4, DataType::Int32, [](uintptr_t at) { Put<int32_t>(at, 7); }, [](uintptr_t at) { Put<int32_t>(at, 7); } },
    };
    for (const Slim& s : slim)
        Row(std::string("broken.optional.") + s.label, F, [&] {
            const uintptr_t obj = Obj(Class("BP_Maybe_C", 0x70, { P("OptionalProperty", "Set", 0x30, s.size, P(s.prop, "Set", 0, s.size)), P("OptionalProperty", "Unset", 0x50, s.size, P(s.prop, "Unset", 0, s.size)) }), "Maybe");
            s.set(obj + 0x30);
            s.unset(obj + 0x50);
            Slot(20, obj, 0);
            Search q; q.dt = s.dt; q.text = s.dt == DataType::Int32 ? "7" : "Sword";
            return Found(q);
        });
}

// ── bytes no property names ───────────────────────────────────────────────────────────────────────────────────

static void Native() {
    blk("NATIVE: where a value may start, how far the search goes, and the holes of a container's elements");
    for (const int32_t align : { 1, 2, 4, 8, 3 })
        Row("native.align." + N(align), F, [&] {
            const uintptr_t obj = Obj(Class("BP_Bare_C", 0x80), "Bare");
            for (const int32_t at : { 0x30, 0x3A, 0x45, 0x54, 0x7C, 0x7E }) Put<int32_t>(obj + static_cast<uintptr_t>(at), 0x01020304);
            Slot(20, obj, 0);
            Search q; q.text = "16909060"; q.native = true; q.align = align;
            return Found(q);
        });
    const auto bare = [](int32_t size, size_t room) { const uintptr_t obj = Obj(Class("BP_Bare_C", size), "Bare", 0, room); Slot(20, obj, 0); return obj; };
    Row("native.between", F, [&] { const uintptr_t o = bare(0x60, 0x100); for (int i = 0; i < 5; ++i) Put<int32_t>(o + 0x30 + static_cast<uintptr_t>(i) * 8, 10 * i + 10); Search q; q.st = ScanType::Between; q.text = "20"; q.text2 = "40"; q.native = true; return Found(q); });
    Row("native.between.any", F, [&] { const uintptr_t o = bare(0x60, 0x100); for (int i = 0; i < 5; ++i) Put<float>(o + 0x30 + static_cast<uintptr_t>(i) * 8, 10.5f * i); Search q; q.dt = DataType::NumericNoByte; q.st = ScanType::Between; q.text = "20"; q.text2 = "40"; q.native = true; return Found(q); });
    Row("native.no-size", F, [&] { const uintptr_t o = bare(0, 0x500); for (const uintptr_t at : { 0x30, 0x424, 0x428 }) Put<int32_t>(o + at, 77); Search q; q.text = "77"; q.native = true; return Found(q); });
    Row("native.very-large", F, [&] { const uintptr_t o = bare(0x10010, 0x10020); for (const uintptr_t at : { 0x30, 0xFFFC, 0x10000 }) Put<int32_t>(o + at, 77); Search q; q.text = "77"; q.native = true; return Found(q); });
    Row("native.torn", F, [&] { const uintptr_t cls = Class("BP_Bare_C", 0x80), o = Edge(0, 0x40, "Bare"); Put(o + Grimoire::OFF_UOBJECT_CLASS, cls); Put<int32_t>(o + Grimoire::OFF_UOBJECT_NAME, FName("Bare")); Put<int32_t>(o + 0x30, 77); Slot(20, o, 0); Search q; q.text = "77"; q.native = true; return Found(q); });
    Row("native.many", F, [&] { bare(0x600, 0x600); Search q; q.text = "0"; q.native = true; q.most = 1000; const auto r = Look(q); return N(static_cast<int64_t>(r.candidates.size())) + (r.stats.deadlineHit ? " cut short" : ""); });
    Row("native.most", F, [&] { bare(0x600, 0x600); Search q; q.text = "0"; q.native = true; q.most = 3; return Found(q); });
    for (const DataType dt : { DataType::Bool, DataType::FString })
        Row(std::string("native.never.") + (dt == DataType::Bool ? "bool" : "string"), F, [&] { const uintptr_t o = bare(0x60, 0x100); B(o)[0x30] = 1; Search q; q.dt = dt; q.text = "1"; q.native = true; return Found(q); });
    // Bytes that make the number only together with the property behind them: 0x34..0x35 are nobody's, 0x36 has a name.
    for (const char* where : { "object", "array" })
        Row(std::string("native.into-the-next.") + where, F, [&] {
            const std::string w = where;
            const auto fields = [](int32_t from) { return std::vector<uintptr_t>{ P("Int16Property", "Next", from + 6, 2) }; };
            const uintptr_t data = Data(32), cls = w == "array" ? Class("BP_Edge_C", 0x40, { P("ArrayProperty", "List", 0x30, 16, P("StructProperty", "List", 0, 8, Struct("Pair", 8, 4, fields(0)))) }) : Class("BP_Edge_C", 0x38, fields(0x30)), obj = Obj(cls, "Edge");
            const uintptr_t at = w == "array" ? data : obj + 0x30;
            if (w == "array") Head(obj + 0x30, data, 1, 1);
            Put<int32_t>(at, 11); Put<int32_t>(at + 4, 0x00020005);
            Slot(20, obj, 0);
            std::string s;
            for (const DataType dt : { DataType::Int32, DataType::NumericNoByte }) for (const char* text : { "131077", "5" }) { Search q; q.dt = dt; q.text = text; q.native = true; q.deep = true; s += "\n " + std::string(text) + ": " + Found(q); }
            return s;
        });
    // An element with one property and a value beside it, and one with nothing but the value.
    for (const char* where : { "array", "set", "map" }) for (const bool named : { true, false }) for (const DataType dt : { DataType::Int32, DataType::NumericNoByte })
        Row(std::string("native.in-") + where + (named ? ".beside" : ".alone") + (dt == DataType::Int32 ? "" : ".any"), F, [&] {
            const std::string w = where;
            const uintptr_t s = named ? Struct("Timer", 16, 4, { P("NameProperty", "Tag", 0, 8) }) : Struct("Timer", 16, 4, {});
            const uintptr_t at = P("StructProperty", "Timers", 0, 16, s), data = Data(24 * 4);
            const uintptr_t prop = w == "array" ? P("ArrayProperty", "Timers", 0x30, 16, at) : w == "set" ? P("SetProperty", "Timers", 0x30, 80, at) : P("MapProperty", "Timers", 0x30, 80, P("IntProperty", "Timers_Key", 0, 4), at);
            const uintptr_t obj = Obj(Class("BP_Timed_C", 0x80, { prop }), "Timed");
            const int32_t pitch = w == "array" ? 16 : w == "set" ? 24 : 28, value = w == "map" ? 4 : 0;
            for (int i = 0; i < 3; ++i) Put<int32_t>(data + static_cast<uintptr_t>(i * pitch + value + 12), 4242);
            if (w == "array") Head(obj + 0x30, data, 3, 3); else Sparse(obj + 0x30, data, 3, { 1 });
            Slot(20, obj, 0);
            Search q; q.dt = dt; q.text = "4242"; q.native = true; q.deep = true;
            return Found(q);
        });
    Row("native.in-array.many", F, [&] {
        const uintptr_t s = Struct("Timer", 16, 4, {}), data = Data(16 * 200), obj = Obj(Class("BP_Timed_C", 0x40, { P("ArrayProperty", "Timers", 0x30, 16, P("StructProperty", "Timers", 0, 16, s)) }), "Timed");
        Head(obj + 0x30, data, 200, 200);
        Slot(20, obj, 0);
        Search q; q.text = "0"; q.native = true; q.deep = true; q.most = 1000;
        const auto r = Look(q);
        return N(static_cast<int64_t>(r.candidates.size())) + (r.stats.deadlineHit ? " cut short" : "");
    });
}

// ── who points at an object, and at whom it points ────────────────────────────────────────────────────────────

// A class with one field of every kind that can hold an object, or with the ones named. All of them point at Hero.
struct Tie { const char* label; int32_t size; std::function<uintptr_t(int32_t)> prop; std::function<void(uintptr_t)> put; bool optional = false; };
static std::vector<Tie> Ties() {
    const auto hero = [](uintptr_t at) { Put(at, g_hero); };
    const auto weak = [](uintptr_t at) { Weak(at, kHero, kHeroSerial); };
    const auto list = [](int32_t size, const std::function<void(uintptr_t)>& put) {
        return [=](uintptr_t at) { const uintptr_t d = Data(static_cast<size_t>(size) * 4); put(d + static_cast<uintptr_t>(size) * 2); Head(at, d, 3, 4); };
    };
    // Three slots, the one in the middle free and holding what was there.
    const auto bag = [](int32_t pitch, const std::function<void(uintptr_t)>& put) {
        return [=](uintptr_t at) { const uintptr_t d = Data(static_cast<size_t>(pitch) * 3); put(d + static_cast<uintptr_t>(pitch)); put(d + static_cast<uintptr_t>(pitch) * 2); Sparse(at, d, 3, { 1 }); };
    };
    const auto one = [](const char* type, const char* name, int32_t size) { return [=](int32_t o) { return P(type, name, o, size); }; };
    const auto many = [](const char* type, const char* name, int32_t size) { return [=](int32_t o) { return P("ArrayProperty", name, o, 16, P(type, name, 0, size)); }; };
    const auto maybe = [](const char* type, const char* name, int32_t size, int32_t inner) { return [=](int32_t o) { return P("OptionalProperty", name, o, size, P(type, name, 0, inner)); }; };
    const auto map = [](const char* k, int32_t ks, const char* v, int32_t vs, const char* name) { return [=](int32_t o) { return P("MapProperty", name, o, 80, P(k, "K", 0, ks), P(v, "V", 0, vs)); }; };
    const auto set = [](const char* type, const char* name, int32_t size) { return [=](int32_t o) { return P("SetProperty", name, o, 80, P(type, name, 0, size)); }; };
    const auto bound = [](uintptr_t at) { Bound(at, kHero, kHeroSerial, "OnHit"); };
    const int32_t soft = 0x28, lazy = DynOff::bUseFProperty ? 0x18 : 0x1C;
    const auto flagged = [](int32_t flag, bool set, const std::function<void(uintptr_t)>& put) { return [=](uintptr_t at) { put(at); B(at)[flag] = set; }; };
    // A struct with an object, a weak one and a list, for the ties that hold a struct.
    const auto pack = [](const char* name) { return Struct(name, 32, 8, { P("ObjectProperty", "Item", 0, 8), P("WeakObjectProperty", "Mark", 8, 8), P("ArrayProperty", "Row", 16, 16, P("ObjectProperty", "Row", 0, 8)) }); };
    const auto packed = [=](uintptr_t at) { hero(at); weak(at + 8); list(8, hero)(at + 16); };
    return {
        { "object", 8, one("ObjectProperty", "Object", 8), hero },
        { "class", 8, one("ClassProperty", "Kind", 8), hero },
        { "interface", 16, one("InterfaceProperty", "Face", 16), hero },
        { "weak", 8, one("WeakObjectProperty", "Weak", 8), weak },
        { "soft", soft, one("SoftObjectProperty", "Soft", soft), weak },
        { "soft-class", soft, one("SoftClassProperty", "SoftKind", soft), weak },
        { "lazy", lazy, one("LazyObjectProperty", "Lazy", lazy), weak },
        { "delegate", 16, one("DelegateProperty", "Call", 16), [](uintptr_t at) { Bound(at, kHero, kHeroSerial, "OnHit"); } },
        { "delegate-checked", 24, one("DelegateProperty", "CallChecked", 24), [](uintptr_t at) { Bound(at + 8, kHero, kHeroSerial, "OnHit"); } },
        { "delegate-odd", 20, one("DelegateProperty", "CallOdd", 20), [](uintptr_t at) { Bound(at, kHero, kHeroSerial, "OnHit"); } },
        { "multicast", 16, one("MulticastInlineDelegateProperty", "Calls", 16), list(16, [](uintptr_t at) { Bound(at, kHero, kHeroSerial, "OnHit"); }) },
        { "multicast-old", 16, one("MulticastDelegateProperty", "OldCalls", 16), list(16, [](uintptr_t at) { Bound(at, kHero, kHeroSerial, "OnHit"); }) },
        { "multicast-checked", 24, one("MulticastInlineDelegateProperty", "CallsChecked", 24), [=](uintptr_t at) { list(16, [](uintptr_t d) { Bound(d, kHero, kHeroSerial, "OnHit"); })(at + 8); } },
        { "multicast-odd", 20, one("MulticastInlineDelegateProperty", "CallsOdd", 20), list(16, [](uintptr_t at) { Bound(at, kHero, kHeroSerial, "OnHit"); }) },
        { "objects", 16, many("ObjectProperty", "Objects", 8), list(8, hero) },
        { "classes", 16, many("ClassProperty", "Kinds", 8), list(8, hero) },
        { "interfaces", 16, many("InterfaceProperty", "Faces", 16), list(16, hero) },
        { "weaks", 16, many("WeakObjectProperty", "Weaks", 8), list(8, weak) },
        { "softs", 16, many("SoftObjectProperty", "Softs", soft), list(soft, weak) },
        { "lazies", 16, many("LazyObjectProperty", "Lazies", lazy), list(lazy, weak) },
        { "delegates", 16, many("DelegateProperty", "Bindings", 16), list(16, [](uintptr_t at) { Bound(at, kHero, kHeroSerial, "OnHit"); }) },
        { "delegates-checked", 16, many("DelegateProperty", "BindingsChecked", 24), list(24, [](uintptr_t at) { Bound(at + 8, kHero, kHeroSerial, "OnHit"); }) },
        { "delegates-odd", 16, many("DelegateProperty", "BindingsOdd", 20), list(16, [](uintptr_t at) { Bound(at, kHero, kHeroSerial, "OnHit"); }) },
        { "set", 80, [](int32_t o) { return P("SetProperty", "Bag", o, 80, P("ObjectProperty", "Bag", 0, 8)); }, bag(16, hero) },
        { "map-key", 80, map("ObjectProperty", 8, "IntProperty", 4, "ByObject"), bag(24, hero) },
        { "map-value", 80, map("IntProperty", 4, "ClassProperty", 8, "ByNumber"), bag(24, [=](uintptr_t at) { hero(at + 8); }) },
        { "map-both", 80, map("ObjectProperty", 8, "ObjectProperty", 8, "Pairs"), bag(24, [=](uintptr_t at) { hero(at); hero(at + 8); }) },
        // [REFS-HANDLE-IN-BAG-2026-12-29] A handle or an interface on a side of one: read as a field of that kind is.
        { "set-of-weaks", 80, set("WeakObjectProperty", "WeakBag", 8), bag(16, weak) },
        { "set-of-softs", 80, set("SoftObjectProperty", "SoftBag", soft), bag(soft + 8, weak) },
        { "set-of-lazies", 80, set("LazyObjectProperty", "LazyBag", lazy), bag(lazy + 8, weak) },
        { "set-of-interfaces", 80, set("InterfaceProperty", "FaceBag", 16), bag(24, hero) },
        { "set-of-delegates", 80, set("DelegateProperty", "CallBag", 16), bag(24, bound) },
        { "set-of-delegates-checked", 80, set("DelegateProperty", "CallBagChecked", 24), bag(32, [=](uintptr_t at) { bound(at + 8); }) },
        { "map-weak-key", 80, map("WeakObjectProperty", 8, "IntProperty", 4, "ByWeak"), bag(20, weak) },
        { "map-weak-value", 80, map("NameProperty", 8, "WeakObjectProperty", 8, "WeakByName"), bag(24, [=](uintptr_t at) { weak(at + 8); }) },
        { "map-soft-value", 80, map("IntProperty", 4, "SoftObjectProperty", soft, "SoftByNumber"), bag(soft + 16, [=](uintptr_t at) { weak(at + 8); }) },
        { "map-soft-class-key", 80, map("SoftClassProperty", soft, "ObjectProperty", 8, "BySoftKind"), bag(soft + 16, [=](uintptr_t at) { weak(at); hero(at + soft); }) },
        { "map-interface-value", 80, map("IntProperty", 4, "InterfaceProperty", 16, "FaceByNumber"), bag(32, [=](uintptr_t at) { hero(at + 8); }) },
        { "map-delegate-value", 80, map("IntProperty", 4, "DelegateProperty", 16, "CallByNumber"), bag(28, [=](uintptr_t at) { bound(at + 4); }) },
        { "map-delegate-value-checked", 80, map("IntProperty", 4, "DelegateProperty", 24, "CallByNumberChecked"), bag(40, [=](uintptr_t at) { bound(at + 16); }) },
        { "struct", 40, [=](int32_t o) { return P("StructProperty", "Outer", o, 40, Struct("Outer", 40, 8, { P("StructProperty", "Pack", 8, 32, pack("Pack")) })); }, [=](uintptr_t at) { packed(at + 8); } },
        { "structs", 16, [=](int32_t o) { return P("ArrayProperty", "Packs", o, 16, P("StructProperty", "Packs", 0, 32, pack("Pack2"))); }, list(32, packed) },
        { "set-of-structs", 80, [=](int32_t o) { return P("SetProperty", "PackSet", o, 80, P("StructProperty", "PackSet", 0, 32, pack("Pack3"))); }, bag(40, packed) },
        { "map-of-structs", 80, [=](int32_t o) { return P("MapProperty", "PackMap", o, 80, P("StructProperty", "K", 0, 32, pack("Pack4")), P("StructProperty", "V", 0, 32, pack("Pack5"))); }, bag(72, [=](uintptr_t at) { packed(at); packed(at + 32); }) },
        { "maybe-object", 8, maybe("ObjectProperty", "MaybeObject", 8, 8), hero, true },
        { "maybe-weak", 12, maybe("WeakObjectProperty", "MaybeWeak", 12, 8), flagged(8, true, weak), true },
        { "maybe-weak-unset", 12, maybe("WeakObjectProperty", "GoneWeak", 12, 8), flagged(8, false, weak), true },
        { "maybe-interface", 24, maybe("InterfaceProperty", "MaybeFace", 24, 16), flagged(16, true, hero), true },
        { "maybe-interface-unset", 24, maybe("InterfaceProperty", "GoneFace", 24, 16), flagged(16, false, hero), true },
        { "maybe-struct", 40, [=](int32_t o) { return P("OptionalProperty", "MaybePack", o, 40, P("StructProperty", "MaybePack", 0, 32, pack("Pack6"))); }, flagged(32, true, packed), true },
        { "maybe-struct-unset", 40, [=](int32_t o) { return P("OptionalProperty", "GonePack", o, 40, P("StructProperty", "GonePack", 0, 32, pack("Pack7"))); }, flagged(32, false, packed), true },
    };
}
// An object that holds the ties named in `which` (empty: all of them), each in a field of its own.
static uintptr_t Holder(const std::string& which = {}, int slot = 20, const char* name = "Holder") {
    std::vector<uintptr_t> props;
    std::vector<std::pair<int32_t, std::function<void(uintptr_t)>>> puts;
    int32_t at = 0x30;
    for (const Tie& t : Ties()) {
        if ((!which.empty() && which != t.label) || (t.optional && !DynOff::bUseFProperty)) continue;
        props.push_back(t.prop(at));
        puts.push_back({ at, t.put });
        at = (at + t.size + 7) & ~7;
    }
    const uintptr_t obj = Obj(Class(std::string("BP_") + name + "_C", at, props), name, 0, static_cast<size_t>(at) + 16);
    for (const auto& p : puts) p.second(obj + static_cast<uintptr_t>(p.first));
    Slot(slot, obj, 0);
    return obj;
}
static std::string Pointing(uintptr_t target, int32_t most = 100) {
    Aura::ContainerScanStats st;
    const auto r = Aura::FindReferencesToUObject(target, most, &st);
    std::string s = N(static_cast<int64_t>(r.size())) + " of " + N(st.objectsScanned) + "/" + N(st.objectsTotal) + " objects, " + N(st.classesPrimed) + " with ties"
        + (st.deadlineHit ? ", cut short" : "") + (st.capHit ? ", at the limit of " + N(st.cap) : "") + (st.sparseSkipped ? ", sparse delegates not read" : "") + (st.sparseUnlocated ? ", " + N(st.sparseUnlocated) + " without a list" : "");
    for (const auto& m : r) s += "\n    " + m.ownerName + "#" + N(m.ownerIndex) + " " + m.ownerClassName + "." + m.fieldName + (m.elementIndex >= 0 ? "[" + N(m.elementIndex) + "]" : "") + "@" + N(m.fieldOffset) + ":" + m.fieldType + (m.innerType.empty() ? "" : "<" + m.innerType + ">") + (m.ownerObj == 0 ? " nobody" : "");
    return s;
}
static std::string Edge1(const Aura::OutgoingPtr& e) {
    return "\n    " + e.fieldName + (e.elementIndex >= 0 ? "[" + N(e.elementIndex) + "]" : "") + "@" + N(e.fieldOffset) + ":" + e.fieldType + (e.innerType.empty() ? "" : "<" + e.innerType + ">") + " -> " + At(e.target)
        + (e.elemStride ? " pitch " + N(e.elemStride) : "") + (e.elemValueOffset ? " +" + N(e.elemValueOffset) : "") + (e.viaHandle ? " by handle" : "");
}
static std::string Pointed(uintptr_t obj, int32_t most = 1024) {
    std::vector<Aura::OutgoingPtr> out;
    Aura::CollectOutgoingObjectPtrs(obj, out, most);
    std::string s = N(static_cast<int64_t>(out.size()));
    for (const auto& e : out) s += Edge1(e);
    return s;
}
static void References() {
    blk("REFERENCES: who points at an object, and at whom it points");
    Row("references.every", FU, [&] { Holder(); return Pointing(g_hero); });
    Row("references.out.every", FU, [&] { return Pointed(Holder()); });
    Row("references.fixed-array", FU, [&] { const uintptr_t o = Shelf(); return Pointing(g_hero) + "\n    out: " + Pointed(o); });
    std::vector<std::string> labels;
    Reset(true);
    for (const Tie& t : Ties()) labels.push_back(t.label);
    for (const std::string& label : labels) {
        // The first answer is the last one asked for; and the search goes on to the next object only when it is not.
        Row("references.first." + label, F, [&] { Holder(label); Holder(label, 21, "Other"); return Pointing(g_hero, 1); });
        Row("references.out.first." + label, F, [&] { return Pointed(Holder(label), 1); });
    }
    // Each in a struct an optional holds: one that is there, and one that was.
    for (const Tie& t : Ties()) {
        if (t.optional) continue;
        const std::string label = t.label;
        Row("references.in-optional." + label, F, [&] {
            std::vector<uintptr_t> f;
            const std::vector<Tie> ties = Ties();
            const Tie tie = *std::find_if(ties.begin(), ties.end(), [&](const Tie& x) { return label == x.label; });
            const int32_t whole = (tie.size + 7) & ~7, step = whole + 8;
            for (const bool set : { true, false }) f.push_back(P("OptionalProperty", set ? "There" : "Gone", set ? 0x30 : 0x30 + step, step, P("StructProperty", "In", 0, whole, Struct("Held", whole, 8, { tie.prop(0) }))));
            const uintptr_t obj = Obj(Class("BP_Holder_C", 0x30 + 2 * step, f), "Holder", 0, 0x40 + 2 * static_cast<size_t>(step));
            tie.put(obj + 0x30); B(obj)[0x30 + whole] = 1;
            tie.put(obj + 0x30 + static_cast<uintptr_t>(step));
            Slot(20, obj, 0);
            return Pointing(g_hero) + "\n    out: " + Pointed(obj);
        });
    }
    // Each in a struct an optional holds in a struct another one holds: both there, and one or the other gone.
    // [REFS-OPTIONAL-IN-OPTIONAL-2026-12-23]
    for (const Tie& t : Ties()) {
        const std::string label = t.label;
        Row("references.in-two-optionals." + label, F, [&] {
            const std::vector<Tie> ties = Ties();
            const Tie tie = *std::find_if(ties.begin(), ties.end(), [&](const Tie& x) { return label == x.label; });
            const int32_t whole = (tie.size + 7) & ~7, step = whole + 16;
            struct Way2 { const char* name; bool outer, inner; };
            const std::vector<Way2> ways = { { "Both", true, true }, { "InnerGone", true, false }, { "OuterGone", false, true } };
            const uintptr_t inner = Struct("Inner", whole, 8, { tie.prop(0) });
            const uintptr_t outer = Struct("Outer2", whole + 8, 8, { P("OptionalProperty", "In", 0, whole + 8, P("StructProperty", "In", 0, whole, inner)) });
            std::vector<uintptr_t> f;
            for (size_t i = 0; i < ways.size(); ++i) f.push_back(P("OptionalProperty", ways[i].name, 0x30 + static_cast<int32_t>(i) * step, step, P("StructProperty", "Out", 0, whole + 8, outer)));
            const uintptr_t obj = Obj(Class("BP_Holder_C", 0x30 + 3 * step, f), "Holder", 0, 0x40 + 3 * static_cast<size_t>(step));
            for (size_t i = 0; i < ways.size(); ++i) {
                const uintptr_t at = obj + 0x30 + i * static_cast<size_t>(step);
                tie.put(at);
                B(at)[whole] = ways[i].inner; B(at)[whole + 8] = ways[i].outer;
            }
            Slot(20, obj, 0);
            return Pointing(g_hero) + "\n    out: " + Pointed(obj);
        });
    }
    Row("references.odd-optionals", F, [&] {   // no telling whether these are set: a size that fits no layout, and none of a weak one's own
        const uintptr_t held = Struct("Held", 8, 8, { P("ObjectProperty", "Item", 0, 8) });
        const uintptr_t obj = Obj(Class("BP_Odd_C", 0xA0, { P("OptionalProperty", "Object", 0x30, 20, P("ObjectProperty", "Object", 0, 8)), P("OptionalProperty", "Weak", 0x48, 8, P("WeakObjectProperty", "Weak", 0, 8)),
            P("OptionalProperty", "Face", 0x50, 16, P("InterfaceProperty", "Face", 0, 16)), P("OptionalProperty", "Struct", 0x60, 20, P("StructProperty", "Struct", 0, 8, held)), P("OptionalProperty", "Known", 0x78, 16, P("StructProperty", "Known", 0, 8, held)) }), "Odd");
        for (const int32_t at : { 0x30, 0x50, 0x60, 0x78 }) { Put(obj + static_cast<uintptr_t>(at), g_hero); if (at != 0x50) B(obj)[at + 8] = 1; }
        Weak(obj + 0x48, kHero, kHeroSerial);
        Slot(20, obj, 0);
        return Pointing(g_hero) + "\n    out: " + Pointed(obj);
    });
    // A header that lost its data, or says there is none.
    for (const char* label : { "objects", "interfaces", "weaks", "softs", "delegates", "set", "map-key", "map-value", "structs", "set-of-structs", "map-of-structs" })
        Row(std::string("references.broken.") + label, F, [&] {
            std::string s;
            const uintptr_t h = Holder(label), data = Get(h + 0x30);
            const auto say = [&](const char* what) { s += std::string("\n  ") + what + ": " + Pointing(g_hero) + "\n    out: " + Pointed(h); };
            Put<int32_t>(h + 0x38, 0); say("none");
            Put<int32_t>(h + 0x38, 3); Put<uintptr_t>(h + 0x30, 0); say("no data");
            Put<uintptr_t>(h + 0x30, data); Put<int32_t>(h + 0x38, -1); say("negative");
            return s;
        });
    Row("references.itself", F, [&] { const uintptr_t h = Holder("object"); Put(h + 0x30, h); return Pointing(h) + "\n    out: " + Pointed(h); });
    Row("references.nobody", F, [&] { Holder(); return Pointing(g_noName) + "\n    none: " + Pointing(0) + "\n    out of none: " + Pointed(0); });
    Row("references.dying", F, [&] {   // a weak pointer to an object on its way out, and to a slot that has a new object
        const uintptr_t h = Holder("weaks");
        uintptr_t d = 0;
        memcpy(&d, B(h) + 0x30, 8);
        Weak(d, kDying, kDyingSerial);
        Weak(d + 8, kHero, kHeroSerial - 1);
        return Pointing(g_dying) + "\n    " + Pointing(g_hero) + "\n    out: " + Pointed(h);
    });
    Row("references.cancelled", F, [&] { Holder(); Tot::g_perCommand.store(true); const std::string s = Pointing(g_hero); Tot::g_perCommand.store(false); return s; });
    for (const char* label : { "objects", "interfaces", "weaks", "set", "map-both" })
        Row(std::string("references.gone.") + label, F, [&] { const uintptr_t h = Holder(label); Put<uintptr_t>(h + 0x30, 0x10); return Pointing(g_hero) + "\n    out: " + Pointed(h); });
    // Structs in structs: how deep a tie may be.
    Row("references.depth", F, [&] {
        uintptr_t s = Struct("S0", 8, 8, { P("ObjectProperty", "End", 0, 8) });
        std::vector<uintptr_t> f = { P("ObjectProperty", "D0", 0x30, 8) };
        for (int i = 1; i <= 5; ++i) {
            f.push_back(P("StructProperty", ("D" + N(i)).c_str(), 0x30 + 8 * i, 8, s));
            s = Struct("S" + N(i), 8, 8, { P("StructProperty", ("In" + N(i)).c_str(), 0, 8, s) });
        }
        const uintptr_t obj = Obj(Class("BP_Deep_C", 0x60, f), "Deep");
        for (int i = 0; i <= 5; ++i) Put(obj + 0x30 + 8u * static_cast<uintptr_t>(i), g_hero);
        Slot(20, obj, 0);
        return Pointing(g_hero);
    });
}

// ── whose container, or whose object, an address is in ───────────────────────────────────────────

static std::string Hop(const std::string& field, const std::string& type, const std::string& inner, int32_t off, int32_t index, int32_t size, int32_t in, uintptr_t data, int32_t count, const std::string& note) {
    return field + "[" + N(index) + "]+" + N(in) + " @" + N(off) + ":" + type + "<" + inner + "> of " + N(count) + "x" + N(size) + " at " + At(data) + (note.empty() ? "" : " " + note);
}
static std::string Lies(const std::vector<Aura::ContainerMatch>& r) {
    std::string s;
    for (const auto& m : r) {
        s += "\n        " + m.ownerName + "#" + N(m.ownerIndex) + " " + m.ownerClassName + "." + Hop(m.fieldName, m.fieldType, m.innerType, m.fieldOffset, m.elementIndex, m.elementSize, m.intraOffset, m.dataAddr, m.count, m.note) + (m.mapValueSide ? " value" : "");
        for (const auto& h : m.nestedChain) s += "\n            > " + Hop(h.fieldName, h.fieldType, h.innerType, h.fieldOffset, h.elementIndex, h.elementSize, h.intraOffset, h.dataAddr, h.count, h.note) + (h.mapValueSide ? " value" : "");
    }
    return s.empty() ? " nowhere" : s;
}
static std::string Within(uintptr_t addr, int32_t most = 16, int32_t depth = 4, int32_t probe = 256, const char* spot = nullptr) {
    Aura::ContainerScanStats a, b;
    const std::string shallow = Lies(Aura::FindInContainers(addr, most, &a)), deep = Lies(Aura::FindInContainersDeep(addr, most, depth, probe, &b));
    std::string s = "\n    " + (spot ? std::string(spot) : At(addr)) + " (" + N(a.objectsScanned) + "/" + N(a.objectsTotal) + ", " + N(a.classesPrimed) + " with containers" + (a.deadlineHit ? ", cut short" : "") + "):" + shallow;
    if (deep != shallow) s += "\n      deep" + std::string(b.deadlineHit ? ", cut short" : "") + ":" + deep;
    return s;
}
// A list of lists, `levels` deep, with a number at the end; where that number is.
static uintptr_t Nest(int levels, uintptr_t& obj, int width = 1) {
    uintptr_t inner = P("IntProperty", "L0", 0, 4), at = 0;
    std::vector<uintptr_t> data;
    for (int i = 0; i < levels; ++i) data.push_back(Data(16u * static_cast<size_t>(width)));
    for (int i = 1; i < levels; ++i) inner = P("StructProperty", ("L" + N(i)).c_str(), 0, 16, Struct("Level" + N(i), 16, 8, { P("ArrayProperty", ("List" + N(i)).c_str(), 0, 16, inner) }));
    obj = Obj(Class("BP_Nest_C", 0x40, { P("ArrayProperty", "Top", 0x30, 16, inner) }), "Nest");
    Slot(20, obj, 0);
    uintptr_t head = obj + 0x30;
    for (const uintptr_t d : data) { Head(head, d, width, width); head = d + 16u * static_cast<uintptr_t>(width - 1); at = d; }
    return at;
}
static const Kind kNumber = { "IntProperty", 4, [](uintptr_t a) { Put(a, 4242); }, nullptr, 4 };
static std::string Way(uintptr_t from, uintptr_t to, int32_t depth, bool deep);
static void Containers() {
    blk("CONTAINERS: whose container an address is in");
    for (const char* where : { "array", "array-of-struct", "set", "map-value", "map-key", "set-of-struct", "map-to-struct", "map-from-struct" })
        Row(std::string("containers.") + where, FU, [&] {
            const Vault v = Keep(kNumber, where);
            const uintptr_t data = Get(v.obj + 0x30);
            const auto first = Aura::FindInContainers(data);
            if (first.size() != 1) return "not one: " + N(static_cast<int64_t>(first.size()));
            const auto pitch = static_cast<uintptr_t>(first[0].elementSize);
            std::string s;
            const std::pair<const char*, uintptr_t> spots[] = { { "a byte before", data - 1 }, { "the first", data }, { "the second", data + pitch + 1 }, { "the last byte of the third", data + pitch * 3 - 1 }, { "the fourth", data + pitch * 3 }, { "the fifth", data + pitch * 4 } };
            for (const auto& [spot, at] : spots) s += Within(at, 16, 4, 256, spot);
            return s;
        });
    Row("containers.fixed-array", FU, [] { const uintptr_t o = Shelf(); return Within(Get(o + 0x98) + 4) + Within(Get(o + 0xC8) + 16) + Within(Get(o + 0xA8) + 20); });
    Row("containers.nested", FU, [] {
        const Vault v = Keep(kNumber, "nested");
        const uintptr_t inner = Get(Get(v.obj + 0x30) + 16);
        return Within(inner) + Within(inner + 11) + Within(inner + 12, 16, 4, 256, "past its end");
    });
    for (int levels = 1; levels <= 6; ++levels)
        Row("containers.levels." + N(levels), F, [&] { uintptr_t o = 0; const uintptr_t at = Nest(levels, o); return Within(at) + "\n   two at most:" + Within(at, 16, 2) + "\n   none at most:" + Within(at, 16, 0); });
    Row("containers.wide", F, [] {   // only so many elements of a list are looked into
        uintptr_t o = 0;
        const uintptr_t last = Nest(2, o, 256);
        const std::string s = Within(last);
        const uintptr_t beyond = Nest(2, o, 257);
        return s + Within(beyond) + "\n   by default:" + Within(beyond, 16, 4, 0) + "\n   300 of them:" + Within(beyond, 16, 4, 300);
    });
    // A set and a map whose elements hold a list: the element that is gone is not looked into, and either side of a pair is.
    for (const char* kind : { "set", "map-value", "map-key", "map-both" })
        Row(std::string("containers.inside.") + kind, F, [&] {
            const std::string k = kind;
            const auto bag = [](const char* n) { return P("StructProperty", n, 0, 16, Struct(std::string("Bag") + n, 16, 8, { P("ArrayProperty", "Held", 0, 16, P("IntProperty", "Held", 0, 4)) })); };
            const bool set = k == "set", onKey = k != "map-value", onValue = k == "map-value" || k == "map-both";
            const uintptr_t prop = set ? P("SetProperty", "Bags", 0x30, 80, bag("E")) : P("MapProperty", "Bags", 0x30, 80, onKey ? bag("K") : P("Int64Property", "K", 0, 8), onValue ? bag("V") : P("Int64Property", "V", 0, 8));
            const uintptr_t at = onKey ? 16 : 8, pitch = set ? 24 : k == "map-both" ? 40 : 32;
            const uintptr_t obj = Obj(Class("BP_Bags_C", 0x80, { prop }), "Bags"), data = Data(pitch * 3);
            Slot(20, obj, 0);
            Sparse(obj + 0x30, data, 3, { 1 });
            std::string s;
            std::vector<uintptr_t> ends;
            for (uintptr_t i = 0; i < 3; ++i)
                for (const bool key : { true, false }) {
                    if (key ? !(set || onKey) : !onValue) continue;
                    const uintptr_t d = Data(8);
                    Head(data + pitch * i + (key ? 0 : at), d, 2, 2);
                    ends.push_back(d);
                }
            for (const uintptr_t d : ends) s += Within(d + 4);
            return s;
        });
    for (const bool set : { true, false })
        Row(std::string("containers.optional.") + (set ? "set" : "unset"), F, [&] {
            const uintptr_t s = Struct("Kit", 16, 8, { P("ArrayProperty", "Tools", 0, 16, P("IntProperty", "Tools", 0, 4)) });
            const uintptr_t obj = Obj(Class("BP_Kit_C", 0x60, { P("OptionalProperty", "Kit", 0x30, 24, P("StructProperty", "Kit", 0, 16, s)) }), "Kit");
            const uintptr_t d = Data(8);
            Head(obj + 0x30, d, 2, 2);
            B(obj + 0x40)[0] = set;
            Slot(20, obj, 0);
            return Within(d + 4);
        });
    // A list, a set and maps of a struct the object has, or may have: whose the memory is, what a search finds there,
    // and who holds the object they point at.
    for (const char* held : { "plain", "set", "unset" })
        Row(std::string("containers.of-a-struct.") + held, F, [&] {
            const bool optional = std::string(held) != "plain";
            const auto item = [](const char* n) { return P("StructProperty", n, 0, 16, Struct("Item", 16, 8, { P("ObjectProperty", "Who", 0, 8), P("IntProperty", "Count", 8, 4) })); };
            const uintptr_t kit = Struct("Kit", 0x110, 8, { P("ArrayProperty", "List", 0, 16, item("List")), P("SetProperty", "Bag", 16, 80, item("Bag")), P("MapProperty", "ByKey", 96, 80, item("ByKey_Key"), P("Int64Property", "ByKey", 0, 8)),
                P("MapProperty", "ByValue", 176, 80, P("Int64Property", "ByValue_Key", 0, 8), item("ByValue")), P("ArrayProperty", "Numbers", 256, 16, P("IntProperty", "Numbers", 0, 4)) });
            const uintptr_t in = P("StructProperty", "Kit", optional ? 0 : 0x30, 0x110, kit);
            const uintptr_t obj = Obj(Class("BP_Kit_C", 0x150, { optional ? P("OptionalProperty", "Kit", 0x30, 0x118, in) : in }), "Kit", 0, 0x150);
            B(obj)[0x140] = std::string(held) == "set";
            Slot(20, obj, 0);
            std::string s;
            const auto fill = [&](uintptr_t at, int32_t pitch, uintptr_t from) {
                const uintptr_t d = Data(static_cast<size_t>(pitch) * 2);
                Put(d + static_cast<uintptr_t>(pitch) + from, g_hero); Put<int32_t>(d + static_cast<uintptr_t>(pitch) + from + 8, 4242);
                if (at == 0) Head(obj + 0x30, d, 2, 2); else Sparse(obj + 0x30 + at, d, 2);
                return d + static_cast<uintptr_t>(pitch) + from + 8;
            };
            for (const uintptr_t at : { fill(0, 16, 0), fill(16, 24, 0), fill(96, 32, 0), fill(176, 32, 8) }) s += Within(at);
            const uintptr_t d = Data(8);
            Put<int32_t>(d + 4, 4242); Head(obj + 0x30 + 256, d, 2, 2);
            s += Within(d + 4);
            for (const bool deep : { false, true }) { Search q; q.text = "4242"; q.deep = deep; s += std::string("\n  ") + (deep ? "deep: " : "a value: ") + Found(q); }
            for (const bool deep : { false, true }) s += std::string("\n  ") + (deep ? "a way further in: " : "a way: ") + Way(obj, g_hero, 1, deep);
            return s;
        });
    Row("containers.shared", F, [] {   // two objects with the same list
        const Vault a = Keep(kNumber, "array"), b = Keep(kNumber, "array", "BP_Other_C", 21);
        const uintptr_t data = Get(a.obj + 0x30);
        Put(b.obj + 0x30, data);
        return Within(data) + "\n   one at most:" + Within(data, 1) + "\n   by default:" + Within(data, 0);
    });
    Row("containers.none", F, [] { Keep(kNumber); return Within(0) + Within(g_hero) + Within(0x10); });
    Row("containers.cancelled", F, [] { const Vault v = Keep(kNumber, "array"); Tot::g_perCommand.store(true); const std::string s = Within(Get(v.obj + 0x30)); Tot::g_perCommand.store(false); return s; });
}

static std::string Whose(uintptr_t addr) {
    const auto r = Aura::FindByAddress(addr);
    if (!r.found) return "\n    " + At(addr) + ": nobody's" + (r.matchKind.empty() ? "" : " " + r.matchKind);
    return "\n    " + At(addr) + ": " + r.matchKind + (r.exactMatch ? "!" : "") + " " + r.name + "#" + N(r.index) + " " + r.className + "+" + N(r.offsetFromBase) + (r.outer ? " in " + At(r.outer) : "") + (At(r.objectAddr) == "<" + r.name + ">" ? "" : " at " + At(r.objectAddr));
}
static void Addresses() {
    blk("ADDRESSES: whose object an address is in");
    Row("addresses.object", FU, [] { return Whose(g_hero) + Whose(g_hero + 1) + Whose(g_hero + 0xFF) + Whose(g_hero + 0x100) + Whose(0) + Whose(0x10); });
    Row("addresses.within", F, [] {   // an object inside another's bytes: the smaller one is it
        const uintptr_t big = Obj(Class("BP_Big_C", 0x400), "Big", g_hero, 0x400), small = big + 0x100;
        Put<uintptr_t>(small + Grimoire::OFF_UOBJECT_CLASS, Class("BP_Small_C", 0x40));
        Put<int32_t>(small + Grimoire::OFF_UOBJECT_NAME, FName("Small"));
        Slot(20, small, 0);
        Slot(21, big, 0);
        return Whose(small + 8) + Whose(small + 0x3F) + Whose(small + 0x40) + Whose(big + 0x3FF);
    });
    Row("addresses.crowd", F, [] {   // of the many below, the nearest are looked at
        const uintptr_t cls = Class("BP_Row_C", 0x40), row = Mem(0x40 * 40, "Row");
        for (int i = 0; i < 40; ++i) {
            const uintptr_t o = row + 0x40u * static_cast<uintptr_t>(i * 7 % 40);
            Put<uintptr_t>(o + Grimoire::OFF_UOBJECT_CLASS, cls);
            Put<int32_t>(o + Grimoire::OFF_UOBJECT_NAME, FName("Item"));
            Slot(20 + i, o, 0);
        }
        return Whose(row + 0x40 * 39 + 5) + Whose(row + 0x40 * 20 + 5) + Whose(row + 5);
    });
    for (const int32_t size : { 0, -1, Grimoire::SANITY_MAX_STRUCT_BYTES + 1 })
        Row("addresses.size." + N(size), F, [&] { Put<int32_t>(g_heroClass + DynOff::USTRUCT_PROPSSIZE, size); return Whose(g_hero + 4); });
    Row("addresses.far", F, [] {   // 256 KB on, nobody is near
        const uintptr_t last = Obj(Class("BP_Last_C", 0x40), "Last"), room = Mem(0x50000, "Room");
        Slot(20, last, 0);
        return Whose(last + 0x3FFFF) + Whose(last + 0x40000) + Whose(room + 0x4FFFF);
    });
    // An object the pool does not list, found by its look: code to call, a class with code to call, a name.
    struct Look { const char* label; std::function<void(uintptr_t, uintptr_t)> spoil; };
    const uintptr_t code = reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr)) + 0x1000;
    for (const Look& look : std::vector<Look>{
             { "whole", [](uintptr_t, uintptr_t) {} },
             { "no-code", [](uintptr_t o, uintptr_t) { Put<uintptr_t>(o, 0); } },
             { "code-elsewhere", [](uintptr_t o, uintptr_t) { Put<uintptr_t>(o, 0x10000); } },
             { "code-beyond", [](uintptr_t o, uintptr_t) { Put<uintptr_t>(o, Macht::GetModuleBase(nullptr) + Macht::GetModuleSize(nullptr)); } },
             { "no-class", [](uintptr_t o, uintptr_t) { Put<uintptr_t>(o + Grimoire::OFF_UOBJECT_CLASS, 0); } },
             { "class-gone", [](uintptr_t o, uintptr_t) { Put<uintptr_t>(o + Grimoire::OFF_UOBJECT_CLASS, 0x10); } },
             { "class-no-code", [](uintptr_t, uintptr_t c) { Put<uintptr_t>(c, 0); } },
             { "class-no-name", [](uintptr_t, uintptr_t c) { Put<int32_t>(c + Grimoire::OFF_UOBJECT_NAME, kNoText); } },
             { "class-no-size", [](uintptr_t, uintptr_t c) { Put<int32_t>(c + DynOff::USTRUCT_PROPSSIZE, 0); } },
             { "class-too-small", [](uintptr_t, uintptr_t c) { Put<int32_t>(c + DynOff::USTRUCT_PROPSSIZE, 0x24); } },
             { "index-negative", [](uintptr_t o, uintptr_t) { Put<int32_t>(o + Grimoire::OFF_UOBJECT_INDEX, -1); } },
             { "index-huge", [](uintptr_t o, uintptr_t) { Put<int32_t>(o + Grimoire::OFF_UOBJECT_INDEX, Grimoire::SANITY_MAX_UOBJECTS + 1); } },
             { "name-none", [](uintptr_t o, uintptr_t) { Put<int32_t>(o + Grimoire::OFF_UOBJECT_NAME, 0); } },
             { "name-bad", [](uintptr_t o, uintptr_t) { Put<int32_t>(o + Grimoire::OFF_UOBJECT_NAME, kNoText); } } })
        Row(std::string("addresses.unlisted.") + look.label, F, [&] {
            const uintptr_t cls = Class("BP_New_C", 0x80);
            Mem(0x20000, "Gap");
            const uintptr_t obj = Obj(cls, "New", g_hero);
            Put(obj, code);
            Put(cls, code);
            look.spoil(obj, cls);
            return Whose(obj + 0x24);
        });
    Row("addresses.cancelled", F, [] { Tot::g_perCommand.store(true); const std::string s = Whose(g_hero); Tot::g_perCommand.store(false); return s; });
}

// ── the way from one object to another ───────────────────────────────────────────────────────────────

static std::string Way(uintptr_t from, uintptr_t to, int32_t depth = 5, bool deep = false) {
    const auto r = Aura::FindObjectGraphPath(from, to, depth, 20000, deep);
    std::string s = r.status + (r.found ? "" : ", none") + (r.aborted ? ", cut short" : "") + ", " + N(r.depthReached) + " steps, " + N(r.visited) + " seen" + (r.rawPass.empty() ? "" : ", raw " + r.rawPass) + (r.skippedHandleHops ? ", " + N(r.skippedHandleHops) + " handles left out" : "");
    for (const auto& e : r.steps)
        s += "\n    " + At(e.fromObj) + "." + e.fieldName + (e.elementIndex >= 0 ? "[" + N(e.elementIndex) + "]" : "") + "@" + N(e.fieldOffset) + ":" + e.fieldType + (e.innerType.empty() ? "" : "<" + e.innerType + ">") + " -> " + At(e.toObj) + " '" + e.toName + "' " + e.toClassName
            + (e.elemStride ? " pitch " + N(e.elemStride) : "") + (e.elemValueOffset ? " +" + N(e.elemValueOffset) : "") + (e.viaHandle ? " by handle" : "");
    return s;
}
// An object with one field per letter of `ties`: o = a pointer, w = a weak one.
static uintptr_t Knot(const char* name, int slot, const char* ties, uintptr_t outer = 0, const char* cls = nullptr) {
    std::vector<uintptr_t> f;
    for (int i = 0; ties[i]; ++i) f.push_back(P(ties[i] == 'w' ? "WeakObjectProperty" : "ObjectProperty", (std::string(1, ties[i]) + N(i)).c_str(), 0x30 + 8 * i, 8));
    const uintptr_t o = Obj(Class(cls ? cls : std::string("BP_") + name + "_C", 0x80, f), name, outer);
    Slot(slot, o, slot * 10);
    return o;
}
static uintptr_t At30(uintptr_t o, int i) { return o + 0x30 + 8u * static_cast<uintptr_t>(i); }
static void Paths() {
    blk("PATHS: the way from one object to another");
    Row("paths.chain", FU, [] {
        const uintptr_t a = Knot("A", 20, "oo"), b = Knot("B", 21, "o"), c = Knot("C", 22, "o"), d = Knot("D", 23, "o");
        Put(At30(a, 1), b); Put(At30(b, 0), c); Put(At30(c, 0), d); Put(At30(d, 0), a);
        return Way(a, d) + "\n   itself: " + Way(a, a) + "\n   two steps: " + Way(a, d, 2) + "\n   three: " + Way(a, d, 3) + "\n   by default: " + Way(a, d, 0) + "\n   many: " + Way(a, d, 1000)
            + "\n   nobody points there: " + Way(a, g_hero) + "\n   nobody: " + Way(0, a) + "\n   to nobody: " + Way(a, 0);
    });
    Row("paths.fixed-array", F, [] { const uintptr_t o = Shelf(); std::string s = Way(o, g_hero); Put<uintptr_t>(o + 0x58, 0); s += Way(o, g_hero); Put<uintptr_t>(o + 0x78, 0); return s + Way(o, g_hero); });
    Row("paths.handle", F, [] {   // a shorter way through a handle, and a longer one that is pointers all along
        const uintptr_t a = Knot("A", 20, "wo"), b = Knot("B", 21, "o"), c = Knot("C", 22, "");
        Weak(At30(a, 0), 22, 220);
        const std::string s = Way(a, c);
        Put(At30(a, 1), b); Put(At30(b, 0), c);
        return s + "\n   and by pointers: " + Way(a, c);
    });
    Row("paths.every", F, [] {   // each kind of tie as a step
        std::string s;
        int slot = 30;
        for (const Tie& t : Ties()) s += std::string("\n  ") + t.label + ": " + Way(Holder(t.label, slot++), g_hero, 1) + "\n   deep: " + Way(Holder(t.label, slot++), g_hero, 1, true);
        return s;
    });
    Row("paths.every [before 4.25]", U, [] {
        std::string s;
        int slot = 30;
        for (const Tie& t : Ties()) if (!t.optional) s += std::string("\n  ") + t.label + ": " + Way(Holder(t.label, slot++), g_hero, 1, true);
        return s;
    });
    for (const int n : { 256, 257 })
        Row("paths.deep.of." + N(n), F, [&] {   // the last of a long list of structs
            const uintptr_t s = Struct("Pair", 16, 8, { P("Int64Property", "Count", 0, 8), P("ObjectProperty", "Item", 8, 8) });
            const uintptr_t o = Obj(Class("BP_Long_C", 0x40, { P("ArrayProperty", "Pairs", 0x30, 16, P("StructProperty", "Pairs", 0, 16, s)) }), "Long"), d = Data(16u * static_cast<size_t>(n));
            Head(o + 0x30, d, n, n);
            Put(d + 16u * static_cast<uintptr_t>(n - 1) + 8, g_hero);
            Slot(20, o, 0);
            return Way(o, g_hero, 1, true);
        });
    for (const char* label : { "structs", "set-of-structs", "map-of-structs" })
        Row(std::string("paths.deep.gone.") + label, F, [&] { const uintptr_t h = Holder(label); const std::string s = Way(h, g_hero, 1, true); Put<uintptr_t>(h + 0x30, 0); const std::string t = Way(h, g_hero, 1, true); Put<uintptr_t>(h + 0x30, 0x10); return s + "\n   none: " + t + "\n   gone: " + Way(h, g_hero, 1, true); });
    Row("paths.deep.in-two-optionals", F, [] {   // in the last struct of a list; then with one optional gone, and the other
        const uintptr_t in = Struct("Inner", 16, 8, { P("ObjectProperty", "Item", 0, 8), P("WeakObjectProperty", "Mark", 8, 8) });
        const uintptr_t out = Struct("Outer2", 24, 8, { P("OptionalProperty", "In", 0, 24, P("StructProperty", "In", 0, 16, in)) });
        const uintptr_t slot = Struct("Place", 32, 8, { P("OptionalProperty", "Out", 0, 32, P("StructProperty", "Out", 0, 24, out)) });
        const uintptr_t o = Obj(Class("BP_Row_C", 0x40, { P("ArrayProperty", "Places", 0x30, 16, P("StructProperty", "Places", 0, 32, slot)) }), "Row"), d = Data(64), last = d + 32;
        Head(o + 0x30, d, 2, 2);
        Put(last, g_hero); Weak(last + 8, kHero, kHeroSerial);
        Slot(20, o, 0);
        const auto say = [&](bool inner, bool outer) { B(last)[16] = inner; B(last)[24] = outer; return Way(o, g_hero, 1, true); };
        std::string s = say(true, true) + "\n   inner gone: " + say(false, true) + "\n   outer gone: " + say(true, false);
        Put<uintptr_t>(last, 0);
        return s + "\n   by handle: " + say(true, true) + "\n   inner gone: " + say(false, true) + "\n   outer gone: " + say(true, false);
    });
    // An actor of a level the world does not point at: the level says whose it is.
    struct Stage { uintptr_t world, level, actor, part; };
    const auto stage = [](bool owning, const char* parts = "o") {
        Stage s{};
        s.world = Knot("Map", 20, "o", 0, "World");
        s.level = owning ? Knot("PersistentLevel", 21, "", s.world, "Level") : Knot("PersistentLevel", 21, "", s.world, "Level");
        if (owning) {
            Members(Ubel::GetClass(s.level), { P("ObjectProperty", "OwningWorld", 0x38, 8) });
            Put(s.level + 0x38, s.world);
        }
        s.actor = Knot("Actor", 22, parts, s.level);
        s.part = Knot("Part", 23, "", s.actor);
        return s;
    };
    Row("paths.level", FU, [&] {
        const Stage s = stage(true);
        std::string r = Way(s.world, s.actor) + "\n   its part, with no pointer to it: " + Way(s.world, s.part);
        Put(At30(s.actor, 0), s.part);
        r += "\n   its part: " + Way(s.world, s.part) + "\n   from the actor's own: " + Way(s.actor, s.level) + "\n   the level: " + Way(s.world, s.level) + "\n   nobody's: " + Way(s.world, g_dying);
        Put(s.level + 0x38, g_hero);
        r += "\n   of another world: " + Way(s.world, s.actor);
        Put<uintptr_t>(s.level + 0x38, 0);
        return r + "\n   of none: " + Way(s.world, s.actor);
    });
    Row("paths.level.no-owner", F, [&] { const Stage s = stage(false); return Way(s.world, s.actor); });
    Row("paths.level.handle", F, [&] {
        const Stage s = stage(true, "wo");
        Weak(At30(s.actor, 0), 23, 230);
        const uintptr_t between = Knot("Between", 24, "o", s.actor);
        const std::string r = Way(s.world, s.part);
        Put(At30(s.actor, 1), between);
        Put(At30(between, 0), s.part);
        return r + "\n   and by pointers: " + Way(s.world, s.part);
    });
    Row("paths.level.deep", F, [&] {
        const Stage s = stage(true);
        const uintptr_t holder = Holder("structs", 25);
        Put(holder + DynOff::UOBJECT_OUTER, s.level);
        Put(g_hero + DynOff::UOBJECT_OUTER, holder);
        return Way(s.world, g_hero) + "\n   deep: " + Way(s.world, g_hero, 5, true);
    });
    Row("paths.level.climb", F, [&] {   // how far up the owner is looked for
        const Stage s = stage(true);
        uintptr_t o = s.actor;
        std::string r;
        for (int i = 1; i <= 8; ++i) { o = Knot(("P" + N(i)).c_str(), 30 + i, "", o); if (i >= 6) r += "\n  " + N(i) + " in: " + Way(s.world, o); }
        return r;
    });
    Row("paths.cancelled", F, [] { const uintptr_t a = Knot("A", 20, "o"); Put(At30(a, 0), g_hero); Tot::g_perCommand.store(true); const std::string s = Way(a, g_hero); Tot::g_perCommand.store(false); return s; });
}

// ── the subsystems an object owns ─────────────────────────────────────────────────────────────────────

struct Court { uintptr_t owner = 0, cls = 0, data = 0; std::vector<uintptr_t> subs, kinds; };
constexpr uintptr_t kCourtAt = 0x100;
// An owner whose class says nothing about the map of `n` subsystems at kCourtAt; every third place is free.
static Court Hold(int n = 3, const char* base = "World", int32_t size = 0x200, int slot = 40, const char* name = "BP_Court_C") {
    Court c;
    const uintptr_t subsystem = Class("Subsystem", 0x40), b = Class(base, 0x40);
    c.cls = Class(name, size, { P("ObjectProperty", "Before", 0x40, 8) }, b);
    c.owner = Obj(c.cls, "Court", 0, static_cast<size_t>(size) + 0x40);
    Slot(slot, c.owner, 0);
    const auto pitch = static_cast<uintptr_t>(Aura::SubsystemMapPairStride()), at = static_cast<uintptr_t>(Aura::SubsystemMapValueOffset());
    c.data = Data(pitch * static_cast<size_t>(n));
    std::vector<int> free;
    for (int i = 0; i < n; ++i) {
        const uintptr_t kind = Class("Sub" + N(i % 100), 0x40, {}, subsystem), sub = Obj(kind, "Office" + N(i % 100), c.owner);
        Slot(slot + 1 + i, sub, 0);
        c.kinds.push_back(kind);
        c.subs.push_back(sub);
        Put(c.data + pitch * static_cast<uintptr_t>(i), kind);
        Put(c.data + pitch * static_cast<uintptr_t>(i) + at, sub);
        if (i % 3 == 1) free.push_back(i);
    }
    Sparse(c.owner + kCourtAt, c.data, n, free);
    return c;
}
static std::string Office(const Court& c, const std::vector<uintptr_t>& known) {
    const int32_t at = Aura::FindSubsystemMapOffset(c.owner, known);
    return N(at) + (Said("refused") ? " (two of them)" : "");
}
static void Subsystems() {
    blk("SUBSYSTEMS: the ones an object owns, which its class does not name");
    Row("subsystems.found", FU, [] {
        const Court c = Hold();
        Macht::TSparseArrayView sa;
        std::vector<Aura::SubsystemSlot> slots;
        std::string s = "at " + Office(c, { c.subs[0] }) + ", again at " + Office(c, { c.subs[0] }) + ", unasked at " + Office(c, {}) + ", for a walk at " + N(Aura::SubsystemMapOffsetFor(c.owner, c.cls)) + ", pitch " + N(Aura::SubsystemMapPairStride()) + " +" + N(Aura::SubsystemMapValueOffset());
        s += Aura::ReadSubsystemMapSlots(c.owner, static_cast<int32_t>(kCourtAt), sa, slots) ? "" : ", not read";
        for (const auto& e : slots) s += "\n    [" + N(e.index) + "] " + At(e.key) + " " + At(e.value);
        return s + "\n    " + Way(c.owner, c.subs[2]) + "\n    " + Way(c.owner, c.subs[1]);
    });
    struct Fault { const char* label; std::function<void(Court&)> spoil; };
    const auto pitch = [] { return static_cast<uintptr_t>(Aura::SubsystemMapPairStride()); };
    const auto at = [] { return static_cast<uintptr_t>(Aura::SubsystemMapValueOffset()); };
    const uintptr_t m = kCourtAt;
    for (const Fault& f : std::vector<Fault>{
             { "empty", [=](Court& c) { Put<int32_t>(c.owner + m + 8, 0); } },
             { "negative", [=](Court& c) { Put<int32_t>(c.owner + m + 8, -1); } },
             { "more-than-room", [=](Court& c) { Put<int32_t>(c.owner + m + 12, 2); } },
             { "few-bits", [=](Court& c) { Put<int32_t>(c.owner + m + 0x28, 2); } },
             { "no-data", [=](Court& c) { Put<uintptr_t>(c.owner + m, 0); } },
             { "data-gone", [=](Court& c) { Put<uintptr_t>(c.owner + m, 0x7FF000000000); } },
             { "all-free", [=](Court& c) { Put<int32_t>(c.owner + m + 0x10, 0); } },
             { "no-key", [=](Court& c) { Put<uintptr_t>(c.data, 0); } },
             { "no-value", [=](Court& c) { Put<uintptr_t>(c.data + at(), 0); } },
             { "free-is-junk", [=](Court& c) { Put<uintptr_t>(c.data + pitch(), 1); } },
             { "other-key", [=](Court& c) { Put(c.data, c.kinds[1]); } },
             { "other-owner", [](Court& c) { Put(c.subs[2] + DynOff::UOBJECT_OUTER, g_hero); } },
             { "not-a-subsystem", [](Court& c) { Put<uintptr_t>(c.kinds[2] + DynOff::USTRUCT_SUPER, 0); } },
             { "twice", [=](Court& c) { memcpy(B(c.owner + 0x180), B(c.owner + m), 0x40); } },
             { "covered", [=](Court& c) { Members(c.cls, { P("MapProperty", "Named", static_cast<int32_t>(m), 80, P("ClassProperty", "K", 0, 8), P("ObjectProperty", "V", 0, 8)) }); } },
             { "at-the-end", [=](Court& c) { Put<int32_t>(c.cls + DynOff::USTRUCT_PROPSSIZE, static_cast<int32_t>(m) + 0x38); } },
             { "past-the-end", [=](Court& c) { Put<int32_t>(c.cls + DynOff::USTRUCT_PROPSSIZE, static_cast<int32_t>(m) + 0x30); } },
             { "small", [](Court& c) { Put<int32_t>(c.cls + DynOff::USTRUCT_PROPSSIZE, 0x40); } } })
        Row(std::string("subsystems.") + f.label, F, [&] { Court c = Hold(); f.spoil(c); return Office(c, { c.subs[0] }) + ", unasked " + Office(c, {}); });
    Row("subsystems.unknown", F, [] { const Court c = Hold(); return Office(c, { c.subs[1] }) + ", one of them " + Office(c, { c.subs[1], c.subs[2] }); });
    Row("subsystems.moved", F, [] {   // what was remembered of the class is checked again
        const Court c = Hold();
        std::string s = Office(c, {});
        memcpy(B(c.owner + 0x180), B(c.owner + kCourtAt), 0x40);
        memset(B(c.owner + kCourtAt), 0, 0x40);
        return s + ", then " + Office(c, {}) + ", and " + Office(c, {});
    });
    Row("subsystems.compact", F, [] { const Court c = Hold(); DynOff::bCompactSets = true; const std::string s = Office(c, {}); DynOff::bCompactSets = false; return s; });
    for (const char* base : { "World", "GameInstance", "LocalPlayer", "Engine", "Actor" })
        Row(std::string("subsystems.walk.") + base, F, [&] {   // a walk looks for them in the engine's owners, elsewhere once they were found
            const Court c = Hold(3, base);
            std::string s = N(Aura::SubsystemMapOffsetFor(c.owner, c.cls));
            s += ", found at " + Office(c, {});   // one at a time: what the search leaves is what the next one reads
            return s + ", then " + N(Aura::SubsystemMapOffsetFor(c.owner, c.cls));
        });
    Row("subsystems.most", F, [] { const Court a = Hold(130); std::string s = Office(a, {}); Put<int32_t>(a.owner + kCourtAt + 8, 1025); Put<int32_t>(a.owner + kCourtAt + 12, 1025); Put<int32_t>(a.owner + kCourtAt + 0x28, 1025); return s + ", 1025 places: " + Office(a, {}); });
    Row("subsystems.large", F, [] { return Office(Hold(3, "World", 0x10000), {}) + ", larger " + Office(Hold(3, "World", 0x10008, 50, "BP_Larger_C"), {}); });
    Row("subsystems.nobody", F, [] {
        const Court c = Hold();
        Macht::TSparseArrayView sa;
        std::vector<Aura::SubsystemSlot> slots;
        const uintptr_t noClass = Data(0x100);
        return N(Aura::FindSubsystemMapOffset(0)) + N(Aura::FindSubsystemMapOffset(noClass)) + N(Aura::SubsystemMapOffsetFor(0, c.cls)) + N(Aura::SubsystemMapOffsetFor(c.owner, 0)) + N(Aura::ReadSubsystemMapSlots(0, 8, sa, slots)) + N(Aura::ReadSubsystemMapSlots(c.owner, -1, sa, slots));
    });
}

// ── the objects around one ───────────────────────────────────────────────────────────────────────────────

static std::string Around(uintptr_t target, int32_t most = 128, const Aura::RelatedObjectsLimits& limits = {}) {
    Aura::RelatedObjectsStats st;
    const auto r = Aura::GetRelatedObjects(target, most, &st, limits);
    std::string s = N(static_cast<int64_t>(r.size())) + " of at most " + N(st.maxResults) + (st.resultCapHit ? ", full" : "") + (st.ownedCapHit ? ", more than " + N(st.maxOwnedSubs) + " owned" : "") + (st.visitCapHit ? ", past " + N(st.maxVisited) + " ties" : "") + (st.deadlineHit ? ", out of time" : "") + (st.cancelled ? ", cancelled" : "");
    for (const auto& o : r) s += "\n    " + o.relation + ": " + o.name + "#" + N(o.index) + " " + o.className + (o.fieldName.empty() ? "" : " by " + At(o.parentAddr) + "." + o.fieldName + "@" + N(o.fieldOffset)) + (o.depth ? " depth " + N(o.depth) : "");
    return s;
}
// A pawn with a controller, components, and what those own.
struct Cast { uintptr_t pawn, controller, health, ability, attributes, item, deep; };
static Cast Crew(const char* pawnField = "AcknowledgedPawn") {
    Cast c{};
    c.controller = Obj(Class("BP_Controller_C", 0x80, { P("ObjectProperty", pawnField, 0x30, 8) }), "Controller", g_hero);
    const uintptr_t pawnClass = Class("BP_Pawn_C", 0x100, { P("ObjectProperty", "Controller", 0x30, 8), P("ObjectProperty", "Health", 0x38, 8), P("ArrayProperty", "Owned", 0x40, 16, P("ObjectProperty", "Owned", 0, 8)), P("ObjectProperty", "Foe", 0x50, 8) });
    c.pawn = Obj(pawnClass, "Pawn", g_hero);
    c.health = Obj(Class("HealthComponent", 0x40, { P("ObjectProperty", "Back", 0x30, 8) }), "Health", c.pawn);
    c.ability = Obj(Class("BP_AbilitySystemComponent_C", 0x40, { P("ObjectProperty", "Set", 0x30, 8) }), "Ability", c.pawn);
    c.attributes = Obj(Class("LifeAttributeSet", 0x40, { P("ObjectProperty", "Item", 0x30, 8) }), "Attributes", c.ability);
    c.item = Obj(Class("BP_Item_C", 0x40, { P("ObjectProperty", "Deep", 0x30, 8) }), "Item", c.attributes);
    c.deep = Obj(Class("BP_Deep_C", 0x40), "Deep", c.item);
    int slot = 20;
    for (const uintptr_t o : { c.controller, c.pawn, c.health, c.ability, c.attributes, c.item, c.deep }) Slot(slot++, o, 0);
    Put(c.controller + 0x30, c.pawn);
    Put(c.pawn + 0x30, c.controller);
    Put(c.pawn + 0x38, c.health);
    const uintptr_t d = Data(32);
    Put(d, c.health);
    Put(d + 8, c.ability);
    Put(d + 24, g_dying);
    Head(c.pawn + 0x40, d, 4, 4);
    Put(c.pawn + 0x50, g_dying);
    Put(c.health + 0x30, c.pawn);
    Put(c.ability + 0x30, c.attributes);
    Put(c.attributes + 0x30, c.item);
    Put(c.item + 0x30, c.deep);
    return c;
}
static void Relations() {
    blk("RELATIONS: the objects around one");
    Row("relations.pawn", FU, [] { return Around(Crew().pawn); });
    Row("relations.controller", F, [] { return Around(Crew().controller) + "\n   by its other name: " + Around(Crew("Pawn").controller); });
    Row("relations.component", F, [] { const Cast c = Crew(); return Around(c.ability) + "\n   " + Around(c.deep); });
    Row("relations.attribute-component", F, [] {   // a component named after an attribute set is a component
        const Cast c = Crew();
        Put<int32_t>(Ubel::GetClass(c.health) + Grimoire::OFF_UOBJECT_NAME, FName("AttributeSetComponent"));
        return Around(c.pawn);
    });
    Row("relations.nearest", F, [] {   // an item two steps away by one road and three by another: what it holds is within reach
        const Cast c = Crew();
        Put(c.health + 0x30, c.item);
        Put(c.item + DynOff::UOBJECT_OUTER, c.pawn);
        return Around(c.pawn);
    });
    Row("relations.limits", F, [] {
        const Cast c = Crew();
        std::string s;
        for (int32_t most = 0; most <= 9; ++most) s += "\n  " + Around(c.pawn, most);
        for (int32_t owned = 0; owned <= 4; ++owned) s += "\n  owned " + N(owned) + ": " + Around(c.pawn, 128, { owned, 1000, 8000 });
        for (int64_t ties = 0; ties <= 12; ++ties) s += "\n  ties " + N(ties) + ": " + Around(c.pawn, 128, { 128, ties, 8000 });
        return s + "\n  no time: " + Around(c.pawn, 128, { 128, 1000, -1 });
    });
    Row("relations.nobody", F, [] { return Around(0) + "\n    " + Around(Data(0x100)); });
    Row("relations.cancelled", F, [] { const Cast c = Crew(); Tot::g_perCommand.store(true); const std::string s = Around(c.pawn); Tot::g_perCommand.store(false); return s; });
}

// ── a search for a property ───────────────────────────────────────────────────────────────────────────────────

struct Ask { std::string text; std::vector<std::string> types; bool gameOnly = false; int most = 200; bool deep = false; };
static std::string Listed(const Aura::PropertySearchResult& r) {
    std::string s = N(static_cast<int64_t>(r.results.size())) + " in " + N(r.scannedObjects) + " objects of " + N(r.scannedClasses) + " classes" + (r.truncated ? ", full" : "") + (r.aborted ? ", cut short" : "");
    for (const Aura::PropertyMatch& m : r.results) {
        Line l;
        l.s = "\n    " + m.classPath + (m.superName.empty() ? "" : " : " + m.superName) + " ." + m.propName + ":" + m.propType + "@" + N(m.propOffset) + "x" + N(m.propSize);
        l.Str("struct", m.structType); l.Str("inner", m.innerType); l.Str("key", m.keyType); l.Str("value", m.valueType);
        l.Int("others", m.inheritedByCount); l.Int("flags", static_cast<int64_t>(m.propertyFlags)); l.Int("mask", m.boolFieldMask); l.Yes("native", m.boolNative); l.Yes("nested", m.isNested);
        if (m.className != Ubel::GetName(m.classAddr)) l.Str("class", m.className);
        if (m.definingClassAddr != m.classAddr || m.definingClassName != m.className || m.definingClassPath != m.classPath) l.Str("of", m.definingClassPath);
        l.Ptr("in", m.previewClassAddr); l.Int("bytes", m.previewPropertiesSize); l.Ptr("prop", m.fieldAddr); l.Str("shows", m.preview);
        s += l.s;
    }
    return s;
}
static std::string Props(const Ask& q) { return Listed(Aura::SearchProperties(q.text, q.types, q.gameOnly, q.most, q.deep)); }
static std::string Batch(const std::vector<std::string>& texts, const Ask& q = {}) {
    std::string s;
    for (const auto& r : Aura::SearchPropertiesBatch(texts, q.types, q.gameOnly, q.most)) s += "\n  " + Listed(r);
    return s;
}
// Actor in the engine; a pawn and an enemy of the game under it, and a boss under the enemy. In this order in the pool.
struct Kin { uintptr_t engine, game, actor, pawn, enemy, boss; };
static Kin Family(const char* order = "apeb") {
    Kin k{};
    k.engine = Obj(Meta("Package"), "/Script/Engine");
    k.game = Obj(Meta("Package"), "/Game/Pawns");
    k.actor = Class("Actor", 0x40, { Bits(P("BoolProperty", "bCanBeDamaged", 0x30, 1), 1, 0, 4, 4), P("FloatProperty", "Life", 0x34, 4) });
    k.pawn = Class("BP_Pawn_C", 0x50, { P("FloatProperty", "Health", 0x40, 4), P("IntProperty", "MaxHealth", 0x44, 4), P("StrProperty", "Label", 0x48, 16) }, k.actor);
    k.enemy = Class("BP_Enemy_C", 0x48, { P("IntProperty", "Health", 0x40, 4) }, k.actor);
    k.boss = Class("BP_Boss_C", 0x60, { P("ArrayProperty", "HealthBars", 0x48, 16, P("FloatProperty", "HealthBars", 0, 4)) }, k.enemy);
    Put(k.actor + DynOff::UOBJECT_OUTER, k.engine);
    for (const uintptr_t c : { k.pawn, k.enemy, k.boss }) Put(c + DynOff::UOBJECT_OUTER, k.game);
    int slot = 20;
    for (const char* o = order; *o; ++o) Slot(slot++, *o == 'a' ? k.actor : *o == 'p' ? k.pawn : *o == 'e' ? k.enemy : k.boss, 0);
    return k;
}
static void Properties() {
    blk("PROPERTIES: which classes have a property of that name");
    for (const char* order : { "apeb", "bepa" }) {
        const std::string label = std::string("properties.") + (*order == 'a' ? "parents-first." : "children-first.");
        Row(label + "health", FU, [&] { Family(order); return Props({ "health" }); });
        Row(label + "all", F, [&] { Family(order); return Props({ "" }); });
        Row(label + "inherited", F, [&] { Family(order); return Props({ "BCANBE" }) + "\n   of the game: " + Props({ "life", {}, true }); });
        Row(label + "together", F, [&] { Family(order); return Batch(std::vector<std::string>{ "HEALTH", "life", "nothing" }) + "\n   of the game: " + Batch(std::vector<std::string>{ "life", "bars" }, { "", {}, true }); });
        Row(label + "at most", F, [&] {
            Family(order);
            std::string s;
            for (const int most : { 0, 1, 2, 4, 5 }) s += "\n   " + N(most) + ": " + Props({ "health", {}, false, most }) + Batch(std::vector<std::string>{ "health", "l" }, { "", {}, false, most });
            return s;
        });
    }
    Row("properties.of-a-type", F, [] {
        Family();
        std::string s;
        for (const std::vector<std::string>& types : { std::vector<std::string>{ "FloatProperty" }, { "intproperty", "ARRAYPROPERTY" }, { "NoProperty" } })
            s += "\n   " + Props({ "", types }) + Batch(std::vector<std::string>{ "", "max" }, { "", types });
        return s;
    });
    Row("properties.metadata", FU, [] {   // what a row says of its property, by type
        const uintptr_t vec = Struct("Vector", 24, 8, { P("DoubleProperty", "X", 0, 8) });
        const uintptr_t c = Class("BP_Kinds_C", 0x200, { P("StructProperty", "AtStruct", 0x30, 24, vec), P("ArrayProperty", "AtArray", 0x48, 16, P("NameProperty", "AtArray", 0, 8)),
            P("MapProperty", "AtMap", 0x58, 80, P("NameProperty", "Key", 0, 8), P("IntProperty", "Value", 0, 4)), Bits(P("BoolProperty", "AtNative", 0xA8, 1), 1, 0, 1, 0xFF), Bits(P("BoolProperty", "AtBit", 0xA9, 1), 1, 0, 8, 8) });
        Put<uint64_t>(Get(c + (DynOff::bUseFProperty ? DynOff::USTRUCT_CHILDPROPS : DynOff::USTRUCT_CHILDREN)) + (DynOff::bUseFProperty ? DynOff::FPROPERTY_FLAGS : DynOff::UPROPERTY_FLAGS), 0x1000004);
        Slot(20, c, 0);
        return Props({ "At" }) + Batch(std::vector<std::string>{ "At" });
    });
    Row("properties.which-classes", F, [] {   // an object is a class by the class it has
        int slot = 20;
        for (const char* meta : { "Class", "BlueprintGeneratedClass", "AnimBlueprintGeneratedClass", "WidgetBlueprintGeneratedClass", "DynamicClass", "ScriptStruct", "Function", "BP_Hero_C" }) {
            const uintptr_t c = Record(meta, std::string("Of") + meta, 0x40, { P("IntProperty", "Gold", 0x30, 4) }, 0, 8);
            Slot(slot++, c, 0);
        }
        Slot(slot++, Record("BlueprintGeneratedClass", "Default__BlueprintGeneratedClass", 0x40, { P("IntProperty", "Gold", 0x30, 4) }, 0, 8), 0);
        Slot(slot++, Class("BP_Bare_C", 0x40), 0);
        const uintptr_t twice = Class("BP_Twice_C", 0x40, { P("IntProperty", "Gold", 0x30, 4) });
        Slot(slot++, twice, 0);
        Slot(slot++, twice, 0);
        const uintptr_t classless = Obj(0, "Classless");
        Slot(slot++, classless, 0);
        Slot(slot++, Obj(0x10, "OfNowhere"), 0);
        Slot(slot++, Obj(Edge(0, 8, "short class"), "OfShort"), 0);
        return Props({ "gold" }) + Batch(std::vector<std::string>{ "gold" });
    });
    Row("properties.fixed-arrays", FU, [] {   // [FIXED-ARRAY-REST-2026-12-23] a row for each value, in one place each
        const auto many = [](uintptr_t p, int32_t dim) { Put<int32_t>(p + (DynOff::bUseFProperty ? DynOff::FPROPERTY_ELEMSIZE : DynOff::UPROPERTY_ELEMSIZE) - 4, dim); return p; };
        const uintptr_t base = Class("BP_Gun_C", 0x400, { many(P("IntProperty", "Ammo", 0x30, 4), 3), many(P("FloatProperty", "Track", 0x40, 4), 100), many(P("IntProperty", "AmmoWrong", 0x3FC, 4), 9),
            many(Bits(P("BoolProperty", "bAmmoUsed", 0x3D0, 1), 1, 0, 1, 0xFF), 2) });
        Slot(22, Class("BP_Tape_C", 0x900, { many(P("ByteProperty", "Tape", 0x100, 1), 2000) }), 0);
        Slot(20, base, 0);
        Slot(21, Class("BP_BigGun_C", 0x410, {}, base), 0);
        const uintptr_t gun = Obj(base, "Gun");
        for (int i = 0; i < 3; ++i) Put<int32_t>(gun + 0x30 + 4 * i, 10 * (i + 1));
        Put<uint8_t>(gun + 0x3D1, 1);
        Slot(30, gun, 0);
        return Props({ "ammo" }) + "\n   one: " + Props({ "ammo[1]" }) + "\n   at most 2: " + Props({ "ammo", {}, false, 2 })
            + "\n   a long one: " + N(static_cast<int64_t>(Aura::SearchProperties("track", {}, false).results.size())) + "\n   far in it: " + Props({ "track[99]" })
            + "\n   past it: " + Props({ "track[100]" })
            + "\n   a very long one: " + Props({ "tape[1500]" }) + Props({ "tape[1023]" }) + "\n   part of a place: " + Props({ "tape[99" }) + "\n   past that: " + Props({ "tape[2000]" })
            + "\n   a place of a place: " + Props({ "ammo[1][2]" }) + Props({ "[1][2]" }) + "\n   a place alone: " + Props({ "[2]", { "IntProperty" } }) + "\n   together: " + Batch(std::vector<std::string>{ "ammo", "track", "ammo[1]" });
    });
    Row("properties.cancelled", F, [] {
        Family();
        Tot::g_perCommand.store(true);
        const std::string s = Props({ "health" }) + Batch(std::vector<std::string>{ "health", "life" });
        Tot::g_perCommand.store(false);
        return s;
    });
    Row("properties.whose", F, [] {   // the class that brings the field at an offset
        const Kin k = Family();
        const uintptr_t odd = Class("BP_Odd_C", 0x80, {}, Class("Hollow", 0)), torn = Class("BP_Torn_C", 0x80, {}, Edge(0, 0x48, "torn")), loop = Class("Loop", 0x80);
        Put(loop + DynOff::USTRUCT_SUPER, loop);
        std::string s;
        for (const uintptr_t c : { uintptr_t(0), k.actor, k.pawn, k.enemy, k.boss, odd, torn, loop })
            for (const int32_t off : { 0, 0x3F, 0x40, 0x47, 0x48, 0x100 }) s += (off ? " " : "\n    " + At(c) + ":") + (off ? "" : " ") + At(Aura::FindDefiningClass(c, off));
        return s;
    });
}

// A class whose fields lead to a `Gold` in each kind of place.
static void Hoard(int slot = 20) {
    const auto purse = [] { return Struct("Purse", 16, 8, { P("DoubleProperty", "Weight", 0, 8), P("IntProperty", "Gold", 8, 4), P("NameProperty", "Goldsmith", 12, 8) }); };
    const auto of = [](const char* n, uintptr_t s, int32_t size = 16) { return P("StructProperty", n, 0, size, s); };
    std::vector<uintptr_t> list = {
        P("IntProperty", "Gold", 0x30, 4),
        P("StructProperty", "Pocket", 0x38, 16, purse()),
        P("StructProperty", "Coat", 0x48, 24, Struct("Coat", 24, 8, { P("StructProperty", "Inside", 8, 16, purse()) })),
        P("ArrayProperty", "Chests", 0x60, 16, of("Chests", purse())),
        P("ArrayProperty", "Coins", 0x70, 16, P("IntProperty", "Gold", 0, 4)),
        P("SetProperty", "Bags", 0x80, 80, of("Bags", purse())),
        P("SetProperty", "Marks", 0xD0, 80, P("IntProperty", "Gold", 0, 4)),
        P("MapProperty", "ByName", 0x120, 80, P("NameProperty", "Key", 0, 8), of("Value", purse())),
        P("MapProperty", "ByPurse", 0x170, 80, of("Key", purse()), P("IntProperty", "Value", 0, 4)),
        P("MapProperty", "Trades", 0x1C0, 80, of("Key", purse()), of("Value", purse())),
        P("MapProperty", "Plain", 0x210, 80, P("NameProperty", "Key", 0, 8), P("IntProperty", "Value", 0, 4)),
    };
    if (DynOff::bUseFProperty) {
        list.push_back(P("OptionalProperty", "Maybe", 0x260, 24, of("Maybe", purse())));
        list.push_back(P("OptionalProperty", "Perhaps", 0x278, 8, P("IntProperty", "Perhaps", 0, 4)));
    }
    Slot(slot, Class("BP_Hoard_C", 0x280, list), 0);
}
static void DeepProperties() {
    blk("DEEP: properties inside the structs a class holds");
    Row("deep.everywhere", FU, [] { Hoard(); return Props({ "gold", {}, false, 200, true }); });
    Row("deep.of-a-type", F, [] { Hoard(); return Props({ "", { "NameProperty" }, false, 200, true }); });
    Row("deep.at most", F, [] {
        Hoard();
        std::string s;
        for (const int most : { 1, 2, 3, 13 }) s += "\n   " + Props({ "gold", {}, false, most, true });
        return s;
    });
    Row("deep.inherited", F, [] {   // the row is the class's that brings the struct
        std::string s;
        for (const bool parentFirst : { true, false }) {
            Reset(true);
            const uintptr_t base = Class("BP_Base_C", 0x40, { P("StructProperty", "Stats", 0x30, 8, Struct("Stats", 8, 4, { P("IntProperty", "Gold", 4, 4) })) });
            const uintptr_t kid = Class("BP_Kid_C", 0x50, { P("StructProperty", "More", 0x40, 8, Struct("More", 8, 4, { P("IntProperty", "Gold", 0, 4) })) }, base), other = Class("BP_Other_C", 0x40, {}, base);
            int slot = 20;
            for (const uintptr_t c : { parentFirst ? base : kid, parentFirst ? kid : other, parentFirst ? other : base }) Slot(slot++, c, 0);
            s += "\n   " + Props({ "gold", {}, false, 200, true });
        }
        return s;
    });
    Row("deep.how-far", F, [] {   // five structs one in another, and one that holds a list of its own kind
        uintptr_t s = 0;
        for (int i = 5; i >= 1; --i) {
            std::vector<uintptr_t> in = { P("IntProperty", "Gold", 0, 4) };
            if (s) in.push_back(P("StructProperty", "In", 8, 8 * (6 - i), s));
            s = Struct("Level" + N(i), 8 * (7 - i), 8, in);
        }
        const uintptr_t self = Struct("Node", 32, 8, {});
        Members(self, { P("IntProperty", "Gold", 0, 4), P("ArrayProperty", "Kids", 8, 16, P("StructProperty", "Kids", 0, 32, self)) });
        Slot(20, Class("BP_Far_C", 0x100, { P("StructProperty", "In", 0x30, 48, s), P("StructProperty", "One", 0x60, 32, self), P("StructProperty", "Two", 0x80, 32, self) }), 0);
        return Props({ "gold", {}, false, 200, true });
    });
    Row("deep.nothing-there", F, [] {   // a struct property that names no struct
        const uintptr_t bad = P("StructProperty", "Bad", 0x48, 8);
        Slot(20, Class("BP_Holes_C", 0x100, { P("StructProperty", "None", 0x30, 8), P("ArrayProperty", "Nones", 0x38, 16, P("StructProperty", "Nones", 0, 8)), bad, P("SetProperty", "Sets", 0x50, 80, P("StructProperty", "Sets", 0, 8)),
            P("OptionalProperty", "Maybe", 0xA0, 8, P("StructProperty", "Maybe", 0, 8)), P("OptionalProperty", "Nobody", 0xA8, 8) }), 0);
        return Props({ "", {}, false, 200, true });
    });
    Row("deep.too-many", F, [] {   // 4,000 of a class are looked at
        std::vector<uintptr_t> in, out;
        for (int i = 0; i < 70; ++i) in.push_back(P("IntProperty", ("Gold" + N(i)).c_str(), i * 4, 4));
        const uintptr_t s = Struct("Wide", 280, 4, in);
        for (int i = 0; i < 60; ++i) out.push_back(P("StructProperty", ("Row" + N(i)).c_str(), 0x30 + i * 280, 280, s));
        Slot(20, Class("BP_Wide_C", 0x5000, out), 0);
        const auto r = Aura::SearchProperties("gold", {}, false, 10000, true);
        return N(static_cast<int64_t>(r.results.size())) + ", the last " + (r.results.empty() ? "" : r.results.back().propName) + (r.truncated ? ", full" : "");
    });
}
static void Previews() {
    blk("PREVIEWS: the value a property search shows, and whose it is");
    // One class with a number, its class default and what else `more` puts in the pool.
    const auto shown = [](const std::function<void(uintptr_t cls, uintptr_t kid)>& more) {
        const uintptr_t cls = Class("BP_Chest_C", 0x40, { P("IntProperty", "Gold", 0x30, 4) }), kid = Class("BP_BigChest_C", 0x50, { P("IntProperty", "Silver", 0x40, 4) }, cls);
        Slot(20, cls, 0);
        Slot(21, kid, 0);
        more(cls, kid);
        return Props({ "gold" });
    };
    const auto one = [](uintptr_t cls, const char* name, int slot, int32_t gold, uint32_t flags = 0, uintptr_t outer = 0) {
        const uintptr_t o = Obj(cls, name, outer);
        Put(o + Grimoire::OFF_UOBJECT_FLAGS, flags);
        Put(o + 0x30, gold);
        Put(o + 0x40, gold + 1);
        Slot(slot, o, 0);
        return o;
    };
    constexpr uint32_t kDefault = 0x10, kArchetype = 0x20;
    Row("previews.nobody", F, [&] { return shown([](uintptr_t, uintptr_t) {}); });
    Row("previews.live-after-default", F, [&] { return shown([&](uintptr_t c, uintptr_t) { one(c, "Default__BP_Chest_C", 30, 1, kDefault); one(c, "Chest", 31, 500); one(c, "Chest2", 32, 600); }); });
    Row("previews.default-only", F, [&] { return shown([&](uintptr_t c, uintptr_t) { one(c, "Default__BP_Chest_C", 30, 1, kDefault); one(c, "Default__Second", 31, 2, kDefault); }); });
    Row("previews.of-a-child", F, [&] { return shown([&](uintptr_t c, uintptr_t k) { one(c, "Default__BP_Chest_C", 30, 1, kDefault); one(k, "Default__BP_BigChest_C", 31, 2, kDefault); one(k, "Big", 32, 700); }); });
    Row("previews.child-before-own", F, [&] { return shown([&](uintptr_t c, uintptr_t k) { one(k, "Big", 30, 700); one(k, "Big2", 31, 800); one(c, "Chest", 32, 500); }); });
    Row("previews.default-of-a-child", F, [&] { return shown([&](uintptr_t, uintptr_t k) { one(k, "Default__BP_BigChest_C", 31, 2, kDefault); }); });
    Row("previews.templates", F, [&] { return shown([&](uintptr_t c, uintptr_t) { const uintptr_t d = one(g_heroClass, "Default__Hero", 30, 9, kDefault); one(c, "Chest_GEN_VARIABLE", 31, 3, kArchetype); one(c, "InDefault", 32, 4, 0, d); }); });
    Row("previews.two-classes", F, [&] {   // one object is a sample for its class and for every one above it
        std::string s = shown([&](uintptr_t, uintptr_t k) { one(k, "Big", 30, 700); });
        return s + Props({ "", { "IntProperty" } });
    });
    Row("previews.enum", F, [&] {
        const uintptr_t e = Enum("EMetal", { { "EMetal::Iron", 0 }, { "EMetal::Gold", 1 } });
        const uintptr_t c = Class("BP_Bar_C", 0x40, { P("EnumProperty", "Metal", 0x30, 1, P("ByteProperty", "Under", 0, 1), e) });
        Slot(20, c, 0);
        const uintptr_t o = Obj(c, "Bar");
        Put<uint8_t>(o + 0x30, 1);
        Slot(30, o, 0);
        return Props({ "metal" });
    });
    Row("previews.deep", F, [&] {   // a row inside a struct shows none, also beside one that does
        const uintptr_t c = Class("BP_Both_C", 0x40, { P("IntProperty", "Gold", 0x30, 4), P("StructProperty", "Purse", 0x34, 8, Struct("Purse", 8, 4, { P("IntProperty", "Gold", 0, 4) })) });
        Slot(20, c, 0);
        one(c, "Both", 30, 5);
        return Props({ "gold", {}, false, 200, true });
    });
}

// ── several values of one object ──────────────────────────────────────────────────────────────────────────────

struct Wish { std::string text, text2; ScanType st = ScanType::Exact; DataType dt = DataType::NumericNoByte; };
struct Group {
    std::vector<Wish> wishes;
    bool gameOnly = false, deep = false, owned = false, native = false, newest = false, noNoise = false;
    int32_t most = 100, time = 0;
    int perSlot = Orden::kDefaultPerSlotCap;
};
static std::vector<Radar::SlotSpec> Slots(const std::vector<Wish>& wishes) {
    std::vector<Radar::SlotSpec> out;
    for (const Wish& w : wishes) {
        Radar::SlotSpec s;
        s.dt = w.dt; s.st = w.st; s.value = w.text; s.value2 = w.text2;
        if (w.st == ScanType::Between) Radar::BuildNumericBetweenTargets(w.dt, w.text, w.text2, s.targets, s.targets2);
        else if (!w.text.empty()) Radar::BuildNumericTargets(w.dt, w.text, s.targets, Radar::RoundMode::Round, w.st);
        out.push_back(s);
    }
    return out;
}
static std::string Shown(const Aura::GroupScanResult& r) {
    std::string s = N(static_cast<int64_t>(r.candidates.size())) + " in " + N(r.stats.scannedObjects) + " objects of " + N(r.stats.scannedClasses) + " classes" + (r.stats.deadlineHit ? ", cut short" : "") + (r.perSlotCapHit ? ", more than kept" : "");
    for (const auto& c : r.candidates) {
        const auto& i = r.instances[c.instanceIdx];
        s += "\n    " + i.instanceName + "#" + N(i.instanceIndex) + (i.instanceAddr == Aura::GetByIndex(i.instanceIndex) ? "" : " (not there)");
        for (const auto& slot : c.slotMatches) {
            s += "\n      -";
            for (const auto& m : slot) {
                const auto& d = r.descriptors[m.descriptorIdx];
                Line l;
                l.s = " " + d.className + "." + Radar::FieldDisplayName(d, m.elementIndex) + ":" + d.fieldType + "@" + N(d.fieldOffset) + "=" + Aura::SnapshotBytesToHex(m.prevValue, Radar::SizeOf([&] { DataType t{}; Radar::TryDataTypeFromPropertyTypeName(d.fieldType, t); return t; }()));
                if (d.definingClassName != d.className) l.Str("of", d.definingClassName.empty() ? "nobody" : d.definingClassName);
                if (m.ownerAddr != i.instanceAddr) l.s += " in " + At(m.ownerAddr) + " " + m.ownerClass; else if (m.ownerClass != d.className) l.Str("owner", m.ownerClass);
                l.Ptr("at", m.leafAddr); l.Int("off", m.offset, d.fieldOffset); l.Int("anchor", static_cast<int>(m.anchor.kind)); l.Int("num", m.anchor.num, -1); l.Int("mask", d.boolFieldMask, 0xFF); l.Yes("native", d.isNativeC); l.Str("guess", d.guessedType);
                s += l.s;
            }
        }
    }
    return s;
}
static Aura::GroupScanResult Seek(const Group& q) {
    return Aura::ScanForValueGroup(Slots(q.wishes), q.gameOnly, q.most, q.deep, q.owned, q.native, q.newest, q.time, q.noNoise, q.perSlot);
}
static std::string Together(const Group& q) { return Shown(Seek(q)); }
// Strength, dexterity and life: two in a struct, one of them also a field of the base.
static uintptr_t Hero(const char* name = "BP_Sheet_C", int slot = 20, int32_t shift = 0, uintptr_t super = 0) {
    const uintptr_t stats = Struct("Stats", 12, 4, { P("IntProperty", "Str", 0, 4), P("FloatProperty", "Dex", 4, 4), P("ByteProperty", "Level", 8, 1) });
    const uintptr_t cls = Class(name, 0x60, { P("IntProperty", "Life", 0x30, 4), P("StructProperty", "Stats", 0x34, 12, stats), P("StructProperty", "Bad", 0x50, 8) }, super), o = Obj(cls, "Sheet");
    Put<int32_t>(o + 0x30, 100 + shift);
    Put<int32_t>(o + 0x34, 17 + shift);
    Put<float>(o + 0x38, 12.0f);
    B(o)[0x3C] = 5;
    Slot(slot, o, 0);
    return o;
}
static void Groups() {
    blk("GROUPS: objects that hold several values at once");
    const std::vector<Wish> three = { { "100", "" }, { "17", "" }, { "12", "" } };
    Row("groups.fields", FU, [&] { Hero(); return Together({ three }); });
    Row("groups.fixed-array", F, [&] {
        const uintptr_t o = Shelf();
        Put<int32_t>(o + 0x3C, 17); Put<int32_t>(o + 0x50, 100);
        return Together({ { { "17", "" }, { "100", "" } } });
    });
    Row("groups.fixed-array.long", F, [&] {   // the many of one leave room for those after it
        const uintptr_t o = Obj(Class("BP_Long_C", 0x5000, { Many(P("IntProperty", "Long", 0x30, 4), 1024), Many(P("IntProperty", "More", 0x1030, 4), 1024), P("IntProperty", "Last", 0x4FF0, 4) }), "Long", 0, 0x5000);
        Put<int32_t>(o + 0x30 + 4 * 1023, 17); Put<int32_t>(o + 0x4FF0, 100); Put<int32_t>(o + 0x1034, 18); Put<int32_t>(o + 0x1038, 19);
        Slot(20, o, 0);
        return Together({ { { "17", "" }, { "100", "" } } }) + "\n   " + Together({ { { "18", "" }, { "100", "" } } }) + "\n   past the limit: " + Together({ { { "19", "" }, { "100", "" } } });
    });
    Row("groups.fixed-array.element", F, [&] {   // ...in an element of an array too
        const uintptr_t unit = Struct("Unit", 0x2010, 4, { Many(P("FloatProperty", "Curve", 0, 4), 1024), Many(P("FloatProperty", "Slope", 0x1000, 4), 1024), P("IntProperty", "Life", 0x2000, 4), P("IntProperty", "Mana", 0x2004, 4) });
        const uintptr_t o = Obj(Class("BP_Squad_C", 0x60, { P("ArrayProperty", "Units", 0x30, 16, P("StructProperty", "Units", 0, 0x2010, unit)) }), "Squad"), units = Data(0x4020);
        Put<int32_t>(units + 0x2010 + 0x2000, 100); Put<int32_t>(units + 0x2010 + 0x2004, 50);
        Head(o + 0x30, units, 2, 2);
        Slot(20, o, 0);
        Group q{ { { "100", "" }, { "50", "" } } }; q.deep = true;
        return Together(q);
    });
    Row("groups.wide-enum", F, [&] {   // [WIDE-ENUM-LOW-BYTE] of the object, and of an element of an array
        const auto kind = [] { return P("EnumProperty", "Kind", 0, 4); };
        const uintptr_t unit = Struct("Unit", 8, 4, { kind(), P("IntProperty", "Life", 4, 4) });
        const uintptr_t o = Obj(Class("BP_Squad_C", 0x60, { P("ArrayProperty", "Units", 0x30, 16, P("StructProperty", "Units", 0, 8, unit)), P("EnumProperty", "Kind", 0x40, 4), P("IntProperty", "Life", 0x44, 4) }), "Squad"), units = Data(16);
        for (const uintptr_t at : { o + 0x40, units + 8 }) { Put<int32_t>(at, 24000); Put<int32_t>(at + 4, 100); }
        Head(o + 0x30, units, 2, 2);
        Slot(20, o, 0);
        Group q{ { { "24000", "" }, { "100", "" } } }; q.deep = true;
        return Together(q) + "\n   its low byte: " + Together({ { { "192", "", ScanType::Exact, DataType::NumericAll }, { "100", "" } } });
    });
    Row("groups.missing-one", F, [&] { Hero(); return Together({ { { "100", "" }, { "18", "" } } }) + "\n   the same value twice: " + Together({ { { "17", "" }, { "17", "" } } }); });
    Row("groups.ill-asked", F, [&] { Hero(); return Together({ { { "17", "" } } }) + "\n   " + Together({ {} }) + "\n   " + Together({ { { "17", "" }, { "", "" } } }) + "\n   " + Together({ { { "17", "" }, { "x", "" } } }); });
    Row("groups.byte", F, [&] {   // one is read when it is asked for
        Hero();
        std::string s;
        for (const DataType dt : { DataType::NumericNoByte, DataType::NumericAll }) s += "\n   " + Together({ { { "17", "" }, { "5", "", ScanType::Exact, dt } } });
        return s;
    });
    Row("groups.compared", F, [&] {
        Hero();
        return Together({ { { "90", "", ScanType::Bigger }, { "15", "", ScanType::Smaller } } }) + "\n   " + Together({ { { "10", "13", ScanType::Between }, { "16", "101", ScanType::Between } } });
    });
    Row("groups.crowd", F, [&] {   // which objects are looked at, and how the search can be cut
        const uintptr_t engine = Obj(Meta("Package"), "/Script/Engine");
        for (int i = 0; i < 3; ++i) Hero(i == 2 ? "Level" : "BP_Sheet_C", 20 + i);
        Put(Ubel::GetClass(Aura::GetByIndex(22)) + DynOff::UOBJECT_OUTER, engine);
        Put<int32_t>(Hero("BP_Nameless_C", 23) + Grimoire::OFF_UOBJECT_NAME, kNoText);
        Slot(24, Obj(0, "Classless"), 0);
        const std::vector<Wish> two = { { "100", "" }, { "17", "" } };
        std::string s;
        const auto say = [&](const char* what, const Group& q) { s += std::string("\n  ") + what + ": " + Together(q); };
        Group q{ two }; say("all", q);
        q.gameOnly = true; say("of the game", q);
        q = { two }; q.noNoise = true; say("quiet", q);
        q = { two }; q.newest = true; say("newest first", q);
        q.most = 1; say("the newest", q);
        q = { two }; q.most = 1; say("one", q);
        q.deep = true; say("one, deep", q);
        q = { two }; q.time = -1; say("the usual time", q);
        Tot::g_perCommand.store(true); say("cancelled", { two }); Tot::g_perCommand.store(false);
        return s;
    });
    Row("groups.more-than-kept", F, [&] {   // eight equal numbers, of which some are kept
        std::vector<uintptr_t> f;
        for (int i = 0; i < 8; ++i) f.push_back(P("IntProperty", ("N" + N(i)).c_str(), 0x30 + i * 4, 4));
        const uintptr_t o = Obj(Class("BP_Many_C", 0x60, f), "Many");
        for (int i = 0; i < 8; ++i) Put<int32_t>(o + 0x30 + static_cast<uintptr_t>(i) * 4, i < 7 ? 5 : 6);
        Slot(20, o, 0);
        Group q{ { { "5", "" }, { "6", "" } } };
        std::string s;
        for (const int keep : { 2, 7, 8 }) { q.perSlot = keep; s += "\n  " + Together(q); }
        return s;
    });
    // Two numbers side by side in each kind of container, and one of them alone in the object.
    for (const bool deep : { true, false }) Row(std::string("groups.containers") + (deep ? "" : ".not-deep"), FU, [&] {
        const uintptr_t pair = Struct("Pair", 8, 4, { P("IntProperty", "A", 0, 4), P("IntProperty", "B", 4, 4) }), row = Struct("Row", 16, 8, { P("ArrayProperty", "Cells", 0, 16, P("IntProperty", "Cells", 0, 4)) });
        const uintptr_t c = Class("BP_Box_C", 0x200, { P("ArrayProperty", "Plain", 0x30, 16, P("IntProperty", "Plain", 0, 4)), P("ArrayProperty", "Pairs", 0x40, 16, P("StructProperty", "Pairs", 0, 8, pair)), P("SetProperty", "Bag", 0x50, 80, P("IntProperty", "Bag", 0, 4)),
            P("MapProperty", "ToPair", 0xA0, 80, P("IntProperty", "ToPair_Key", 0, 4), P("StructProperty", "ToPair", 0, 8, pair)), P("MapProperty", "OfPair", 0xF0, 80, P("StructProperty", "OfPair_Key", 0, 8, pair), P("IntProperty", "OfPair", 0, 4)), P("ArrayProperty", "Rows", 0x140, 16, P("StructProperty", "Rows", 0, 16, row)),
            P("ArrayProperty", "Split", 0x150, 16, P("StructProperty", "Split", 0, 8, pair)) });
        const uintptr_t o = Obj(c, "Box", 0, 0x200), d = Data(12), e = Data(24), f = Data(36), g = Data(40), h = Data(40), r = Data(32), cells = Data(12), split = Data(16);
        const auto two = [](uintptr_t at, int32_t a, int32_t b) { Put(at, a); Put(at + 4, b); };
        two(d, 1, 41); Put<int32_t>(d + 8, 42);
        two(e + 8, 41, 42);
        Put<int32_t>(f, 41); Put<int32_t>(f + 24, 42);
        Put<int32_t>(g + 20, 9); two(g + 24, 42, 41);
        two(h + 20, 41, 42);
        two(cells, 41, 42);
        two(split, 41, 0); two(split + 8, 0, 42);   // not in one element
        Head(o + 0x30, d, 3, 3); Head(o + 0x40, e, 3, 3); Sparse(o + 0x50, f, 3, { 1 }); Sparse(o + 0xA0, g, 2); Sparse(o + 0xF0, h, 2);
        Head(r + 16, cells, 2, 2); Head(o + 0x140, r, 2, 2); Head(o + 0x150, split, 2, 2);
        Slot(20, o, 0);
        Group q{ { { "41", "" }, { "42", "" } } }; q.deep = deep;
        std::string s = Together(q);
        if (deep) for (const int32_t most : { 1, 3 }) { q.most = most; const auto got = Seek(q); s += "\n  at most " + N(most) + ": " + N(static_cast<int64_t>(got.candidates.size())) + (got.stats.deadlineHit ? ", cut short" : ""); }
        return s;
    });
    // The pawn of `relations`, with a number on each of them.
    const auto crew = [] {
        const Cast c = Crew();
        const auto number = [](uintptr_t o, const char* name, int32_t v) {
            const uintptr_t cls = Ubel::GetClass(o), last = P("IntProperty", name, 0x38, 4), first = Get(cls + DynOff::USTRUCT_CHILDPROPS);
            Put(last + DynOff::FFIELD_NEXT, first);
            Put(cls + DynOff::USTRUCT_CHILDPROPS, last);
            Put(o + 0x38, v);
        };
        number(c.health, "Life", 700); number(c.ability, "Mana", 300); number(c.attributes, "Power", 55); number(c.item, "Price", 12); number(c.controller, "Score", 9);
        return c;
    };
    for (const bool owned : { true, false }) Row(std::string("groups.owned") + (owned ? "" : ".not-asked"), F, [&] {
        crew();
        std::string s;
        for (const auto& w : { std::vector<Wish>{ { "700", "" }, { "300", "" } }, { { "300", "" }, { "55", "" } }, { { "700", "" }, { "12", "" } }, { { "700", "" }, { "9", "" } } }) { Group q{ w }; q.owned = owned; s += "\n  " + w[0].text + " and " + w[1].text + ": " + Together(q); }
        return s;
    });
    Row("groups.owned.many", F, [&] {   // 64 of an object's own
        const uintptr_t part = Class("Part", 0x40, { P("IntProperty", "N", 0x30, 4) }), o = Obj(Class("BP_Swarm_C", 0x40, { P("ArrayProperty", "Parts", 0x30, 16, P("ObjectProperty", "Parts", 0, 8)) }), "Swarm"), d = Data(8 * 70);
        for (int i = 0; i < 70; ++i) { const uintptr_t p = Obj(part, "Part", o); Put<int32_t>(p + 0x30, i); Put(d + 8u * static_cast<uintptr_t>(i), p); }
        Head(o + 0x30, d, 70, 70);
        Slot(20, o, 0);
        std::string s;
        for (const char* last : { "63", "64" }) { Group q{ { { "1", "" }, { last, "" } } }; q.owned = true; s += "\n  " + Together(q); }
        return s;
    });
    Row("groups.native", F, [&] {   // a number no property names, and one that has a name
        const uintptr_t c = Class("BP_Half_C", 0x60, { P("IntProperty", "Life", 0x30, 4) }), o = Obj(c, "Half");
        Put<int32_t>(o + 0x30, 100); Put<int32_t>(o + 0x40, 41); Put<float>(o + 0x48, 12.5f);
        Slot(20, o, 0);
        std::string s;
        for (const auto& w : { std::vector<Wish>{ { "100", "" }, { "41", "" } }, { { "41", "" }, { "12.5", "" } }, { { "41", "" }, { "12", "13", ScanType::Between } }, { { "40", "", ScanType::Bigger }, { "100", "" } } }) for (const bool native : { true, false }) { Group q{ w }; q.native = native; s += "\n  " + Together(q); }
        return s;
    });
    Row("groups.native.into-the-next", F, [&] {
        const uintptr_t obj = Obj(Class("BP_Edge_C", 0x38, { P("Int16Property", "Next", 0x36, 2) }), "Edge");
        Put<int32_t>(obj + 0x30, 11); Put<int32_t>(obj + 0x34, 0x00020005);
        Slot(20, obj, 0);
        Group q{ { { "11", "" }, { "131077", "" } } };
        q.native = true;
        std::string s = Together(q);
        q.wishes[1].text = "5";
        return s + "\n   " + Together(q);
    });
    Row("groups.native.many", F, [&] {   // 64 of an object
        const uintptr_t o = Obj(Class("BP_Bare_C", 0x400), "Bare", 0, 0x400);
        for (int i = 0; i < 200; ++i) Put<int32_t>(o + 0x30 + static_cast<uintptr_t>(i) * 4, 70000);
        Slot(20, o, 0);
        Group q{ { { "70000", "" }, { "70000", "" } } }; q.native = true; q.perSlot = 1000;
        const auto r = Seek(q);
        return N(static_cast<int64_t>(r.candidates.size())) + " with " + (r.candidates.empty() ? "" : N(static_cast<int64_t>(r.candidates[0].slotMatches[0].size())));
    });
}

// ── the next search ───────────────────────────────────────────────────────────────────────────────────────────

static void Next() {
    blk("NEXT: a group looked at again after the game went on");
    const auto again = [](Aura::GroupScanResult& r, const std::vector<Wish>& wishes) {
        const auto st = Aura::RefineGroupCandidates(Slots(wishes), r.candidates, r.descriptors, r.instances);
        r.stats.scannedObjects = st.scannedObjects;
        r.perSlotCapHit = false;
        return "\n  then " + Shown(r);
    };
    for (const auto& [what, st, by] : { std::tuple<const char*, ScanType, int32_t>{ "changed", ScanType::Changed, 1 }, { "changed-not", ScanType::Changed, 0 }, { "unchanged", ScanType::Unchanged, 0 }, { "unchanged-not", ScanType::Unchanged, 1 }, { "increased", ScanType::Increased, 1 }, { "increased-not", ScanType::Increased, -1 }, { "decreased", ScanType::Decreased, -1 } })
        Row(std::string("next.") + what, F, [&] {
            const uintptr_t o = Hero();
            Group q{ { { "100", "" }, { "17", "" } } };
            auto r = Seek(q);
            Put<int32_t>(o + 0x30, 100 + by); Put<int32_t>(o + 0x34, 17 + by);
            std::string s = again(r, { { "", "", st }, { "", "", st } });
            s += again(r, { { "", "", ScanType::Unchanged }, { "", "", ScanType::Unchanged } });   // against what was just seen
            return s;
        });
    Row("next.asked", F, [&] {   // two objects; one goes on fitting
        const uintptr_t a = Hero("BP_Sheet_C", 20), b = Hero("BP_Sheet_C", 21);
        Group q{ { { "100", "" }, { "17", "" } } };
        auto r = Seek(q);
        Put<int32_t>(a + 0x30, 90); Put<int32_t>(b + 0x34, 16);
        std::string s = again(r, { { "80", "95", ScanType::Between }, { "17", "" } });
        s += again(r, { { "90", "" }, { "20", "", ScanType::Bigger } });
        return s;
    });
    Row("next.fixed-array", F, [&] {   // the many that fit are kept after the fields that do
        const uintptr_t o = Obj(Class("BP_Long_C", 0x900, { Many(P("IntProperty", "Counts", 0x30, 4), 512), P("IntProperty", "Life", 0x830, 4), P("IntProperty", "Mana", 0x834, 4) }), "Long", 0, 0x900);
        Put<int32_t>(o + 0x830, 80); Put<int32_t>(o + 0x834, 40);
        Slot(20, o, 0);
        Group q{ { { "0", "100", ScanType::Between }, { "0", "100", ScanType::Between } } };
        auto r = Seek(q);
        std::string s = N(static_cast<int64_t>(r.candidates.at(0).slotMatches.at(0).size())) + (r.perSlotCapHit ? ", more than kept" : "");
        Put<int32_t>(o + 0x830, 70); Put<int32_t>(o + 0x834, 30);
        return s + again(r, { { "", "", ScanType::Decreased }, { "", "", ScanType::Decreased } });
    });
    Row("next.gone", F, [&] {   // an object whose memory is no longer there
        const uintptr_t cls = Class("BP_Torn_C", 0x60, { P("IntProperty", "A", 0x30, 4), P("IntProperty", "B", 0x34, 4) }), o = Edge(0, 0x40, "torn");
        Put(o + Grimoire::OFF_UOBJECT_CLASS, cls); Put<int32_t>(o + Grimoire::OFF_UOBJECT_NAME, FName("Torn"));
        Put<int32_t>(o + 0x30, 1); Put<int32_t>(o + 0x34, 2);
        Slot(20, o, 0);
        auto r = Seek({ { { "1", "" }, { "2", "" } } });
        std::string s = Shown(r);
        DWORD was = 0;
        VirtualProtect(B(o), 8, PAGE_NOACCESS, &was);
        s += again(r, { { "1", "" }, { "2", "" } });
        VirtualProtect(B(o), 8, was, &was);
        return s;
    });
    // An array and a set of numbers whose memory moves, shrinks, or goes.
    for (const char* what : { "stays", "moves", "shrinks", "goes", "frees" }) for (const bool set : { false, true })
        Row(std::string("next.container.") + what + (set ? ".set" : ".array"), F, [&] {
            const uintptr_t c = set ? Class("BP_Box_C", 0x80, { P("SetProperty", "Bag", 0x30, 80, P("IntProperty", "Bag", 0, 4)) }) : Class("BP_Box_C", 0x80, { P("ArrayProperty", "Bag", 0x30, 16, P("IntProperty", "Bag", 0, 4)) });
            const uintptr_t o = Obj(c, "Box"), d = Data(48), e = Data(48), step = set ? 12 : 4;
            Put<int32_t>(d + step, 41); Put<int32_t>(d + step * 2, 42);
            memcpy(B(e), B(d), 48);
            const auto hold = [&](uintptr_t data, int n, const std::vector<int>& free) { memset(B(o + 0x30), 0, 80); if (set) Sparse(o + 0x30, data, n, free); else Head(o + 0x30, data, n, n); };
            hold(d, 3, {});
            Slot(20, o, 0);
            Group q{ { { "41", "" }, { "42", "" } } }; q.deep = true;
            auto r = Seek(q);
            const std::string w = what;
            if (w == "moves") { hold(e, 3, {}); Put<int32_t>(d + step, 0); }
            if (w == "shrinks") hold(d, 2, {});
            if (w == "goes") hold(0, 0, {});
            if (w == "frees") hold(d, 3, { 1 });
            std::string s = Shown(r);
            s += again(r, { { "", "", ScanType::Unchanged }, { "", "", ScanType::Unchanged } });
            return s + again(r, { { "41", "" }, { "42", "" } });
        });
    // Two values of every width in one element, and few places kept for each.
    struct Pair { const char* label; Kind kind; const char* text; };
    const std::vector<Pair> pairs = {
        { "int8", { "Int8Property", 1, Num<int8_t>(-42), {} }, "-42" }, { "byte", { "ByteProperty", 1, Num<uint8_t>(200), {} }, "200" },
        { "int16", { "Int16Property", 2, Num<int16_t>(-4242), {} }, "-4242" }, { "uint32", { "UInt32Property", 4, Num<uint32_t>(4000000000u), {} }, "4000000000" },
        { "int64", { "Int64Property", 8, Num<int64_t>(1LL << 40), {} }, "1099511627776" }, { "float", { "FloatProperty", 4, Num<float>(42.5f), {} }, "42.5" },
        { "double", { "DoubleProperty", 8, Num<double>(42.5), {} }, "42.5" },
    };
    for (const Pair& p : pairs) for (const char* where : { "array", "array-of-struct", "set-of-struct", "map-to-struct" })
        Row(std::string("next.pair.") + p.label + "." + where, F, [&] {
            const Vault v = Keep(p.kind, where);
            Group q{ { { p.text, "", ScanType::Exact, DataType::NumericAll }, { "0", "", ScanType::Exact, DataType::NumericAll } } }; q.deep = true;
            auto r = Seek(q);
            std::string s = Shown(r);
            q.perSlot = 1; s += "\n  one each: " + Together(q);
            s += again(r, q.wishes);
            Put<uintptr_t>(v.obj + 0x30, 0x10);
            return s + again(r, q.wishes);
        });
    Row("next.pair.native", F, [&] {
        const uintptr_t o = Obj(Class("BP_Bare_C", 0x60), "Bare");
        for (int i = 0; i < 4; ++i) { Put<int32_t>(o + 0x30 + static_cast<uintptr_t>(i) * 8, 77); Put<int32_t>(o + 0x34 + static_cast<uintptr_t>(i) * 8, 99); }
        Slot(20, o, 0);
        Group q{ { { "77", "" }, { "99", "" } } }; q.native = true;
        std::string s = Together(q);
        q.perSlot = 2;
        return s + "\n  two each: " + Together(q);
    });
    Row("next.nought.gone", F, [&] {   // what does not read is no 0
        const uintptr_t cls = Class("BP_Torn_C", 0x60, { P("IntProperty", "A", 0x30, 4), P("IntProperty", "B", 0x34, 4) }), o = Edge(0, 0x60, "torn");
        Put(o + Grimoire::OFF_UOBJECT_CLASS, cls); Put<int32_t>(o + Grimoire::OFF_UOBJECT_NAME, FName("Torn"));
        Slot(20, o, 0);
        auto r = Seek({ { { "0", "" }, { "0", "" } } });
        std::string s = Shown(r);
        DWORD was = 0;
        VirtualProtect(B(o), 8, PAGE_NOACCESS, &was);
        s += again(r, { { "0", "" }, { "0", "" } });
        VirtualProtect(B(o), 8, was, &was);
        return s;
    });
    Row("next.ill-kept", F, [&] {   // lists that do not fit each other
        Hero();
        const std::vector<Wish> two = { { "100", "" }, { "17", "" } };
        std::string s;
        { auto r = Seek({ two }); s += again(r, { { "100", "" } }); }
        { auto r = Seek({ two }); r.candidates[0].instanceIdx = 9; s += again(r, two); }
        { auto r = Seek({ two }); r.candidates[0].slotMatches[0][0].descriptorIdx = 99; s += again(r, two); }
        { auto r = Seek({ two }); r.descriptors[0].fieldType = "NameProperty"; s += again(r, two); }
        { auto r = Seek({ two }); r.candidates[0].slotMatches[1] = r.candidates[0].slotMatches[0]; s += again(r, { { "", "", ScanType::Unchanged }, { "", "", ScanType::Unchanged } }); }
        return s;
    });
}

// ── what a struct holds that an object may have ────────────────────────────────────────────────────────────
// [OPTIONAL-STRUCT-VALUES-NOT-SCANNED-2026-12-23]

// Two optionals of one struct, one set and one not, with the same in both; and the bytes that say what is there.
struct Kits { uintptr_t obj = 0; std::vector<std::pair<const char*, uintptr_t>> flags; };
static Kits Packed() {
    const uintptr_t vec = Triple<float>("Vector"), pocket = Struct("Pocket", 4, 4, { P("IntProperty", "Count", 0, 4) });
    const auto maybe = [](const char* name, int32_t off, int32_t size, uintptr_t in) { return P("OptionalProperty", name, off, size, in); };
    const auto pouch = [&](const char* name, int32_t off) { return maybe(name, off, 8, P("StructProperty", name, 0, 4, pocket)); };
    const auto extra = [&](const char* name, int32_t off) { return maybe(name, off, 8, P("IntProperty", name, 0, 4)); };
    const uintptr_t deep = Struct("Deep", 8, 4, { pouch("Pouch", 0) });
    const uintptr_t item = Struct("Item", 0x38, 8, { P("IntProperty", "Count", 0, 4), pouch("Pouch", 4), extra("Extra", 12), maybe("Spot", 0x14, 16, P("StructProperty", "Spot", 0, 12, vec)), P("ArrayProperty", "Row", 0x28, 16, P("StructProperty", "Row", 0, 8, deep)) });
    const uintptr_t bit = Bits(P("BoolProperty", "Ready", 4, 1), 1, 0, 4, 4);
    const uintptr_t kit = Struct("Kit", 0x60, 8, { P("IntProperty", "Count", 0, 4), bit, P("StrProperty", "Title", 8, 16), P("StructProperty", "Spot", 0x18, 12, vec), P("StructProperty", "Pocket", 0x24, 4, pocket),
        extra("Extra", 0x28), pouch("Pouch", 0x30), P("ArrayProperty", "Numbers", 0x38, 16, P("IntProperty", "Numbers", 0, 4)), P("ArrayProperty", "List", 0x48, 16, P("StructProperty", "List", 0, 0x38, item)) });
    const auto of = [&](const char* name, int32_t off) { return maybe(name, off, 0x68, P("StructProperty", name, 0, 0x60, kit)); };
    const uintptr_t o = Obj(Class("BP_Packed_C", 0x110, { P("IntProperty", "Life", 0x30, 4), of("Kit", 0x38), of("Gone", 0xA0) }), "Packed", 0, 0x110);
    Kits k;
    k.obj = o;
    const auto on = [&](const char* name, uintptr_t at) { B(at)[0] = 1; k.flags.push_back({ name, at }); };
    Put<int32_t>(o + 0x30, 100);
    for (const bool set : { true, false }) {
        const uintptr_t s = o + (set ? 0x38 : 0xA0), numbers = Data(8), list = Data(0x70), row = Data(16);
        for (const uintptr_t at : { s, s + 0x24, s + 0x28, s + 0x30, numbers + 4, list + 0x38, list + 0x3C, list + 0x44, row + 8, list + 4, list + 12, row }) Put<int32_t>(at, 4242);
        B(s)[4] = 4;
        Wide(s + 8, L"4242");
        for (const uintptr_t at : { s + 0x18, list + 0x38 + 0x14, list + 0x14 }) Three(1.0f, 2.0f, 3.0f)(at);
        Head(s + 0x38, numbers, 2, 2); Head(s + 0x48, list, 2, 2); Head(list + 0x38 + 0x28, row, 2, 2);
        if (!set) { for (const uintptr_t at : { s + 0x2C, s + 0x34, list + 0x38 + 8, list + 0x38 + 0x10, list + 0x38 + 0x20, row + 12 }) B(at)[0] = 1; continue; }
        on("Kit", s + 0x60); on("Extra", s + 0x2C); on("Pouch", s + 0x34);
        on("List[1].Pouch", list + 0x38 + 8); on("List[1].Extra", list + 0x38 + 0x10); on("List[1].Spot", list + 0x38 + 0x20); on("List[1].Row[1].Pouch", row + 12);
    }
    Slot(20, o, 0);
    return k;
}
static void Held() {
    blk("HELD: values of a struct an object may have");
    for (const auto& [what, dt, text] : { std::tuple<const char*, DataType, const char*>{ "number", DataType::Int32, "4242" }, { "any", DataType::NumericAll, "4242" }, { "text", DataType::FString, "4242" }, { "flag", DataType::Bool, "1" }, { "vector", DataType::FVector, "1,2,3" } })
        for (const bool deep : { false, true }) {
            Row(std::string("held.") + what + (deep ? ".deep" : ""), F, [&] {
                Packed();
                Search q; q.dt = dt; q.text = text; q.deep = deep;
                std::string s = Found(q);
                q.batch = false;
                return s + "\n  one by one: " + Found(q);
            });
            Row(std::string("held.") + what + ".again" + (deep ? ".deep" : ""), F, [&] {   // each let go in turn
                std::string s;
                for (size_t i = 0; i < 7; ++i) {
                    const Kits k = Packed();
                    Search q; q.dt = dt; q.text = text; q.deep = deep;
                    auto r = Look(q);
                    B(k.flags[i].second)[0] = 0;
                    q.st = ScanType::Unchanged;
                    s += std::string("\n  without ") + k.flags[i].first + Again(r, q);
                }
                return s;
            });
        }
    for (const bool deep : { false, true })
        Row(std::string("held.group") + (deep ? ".deep" : ""), F, [&] {
            std::string s;
            for (size_t i = 0; i < 7; ++i) {
                const Kits k = Packed();
                Group q{ { { deep ? "1" : "100", "" }, { "4242", "" } } }; q.deep = deep; q.perSlot = 64;   // an element is a group of its own
                auto r = Seek(q);
                if (i == 0) s = Shown(r);
                B(k.flags[i].second)[0] = 0;
                const auto st = Aura::RefineGroupCandidates(Slots({ { "", "", ScanType::Unchanged }, { "", "", ScanType::Unchanged } }), r.candidates, r.descriptors, r.instances);
                r.stats.scannedObjects = st.scannedObjects; r.perSlotCapHit = false;
                s += std::string("\n  without ") + k.flags[i].first + ": " + Shown(r);
            }
            return s;
        });
    // Three of a kind, the middle one not set; and one whose unset state only its own type can tell.
    Row("held.fixed-array", F, [] {
        const uintptr_t pocket = Struct("Pocket", 4, 4, { P("IntProperty", "Count", 0, 4) }), own = Struct("Own", 16, 8, { P("ArrayProperty", "Numbers", 0, 16, P("IntProperty", "Numbers", 0, 4)) });
        const uintptr_t o = Obj(Class("BP_Row_C", 0x60, { Many(P("OptionalProperty", "Slots", 0x30, 8, P("StructProperty", "Slots", 0, 4, pocket)), 3), P("OptionalProperty", "Own", 0x48, 16, P("StructProperty", "Own", 0, 16, own)) }), "Row");
        for (int i = 0; i < 3; ++i) { Put<int32_t>(o + 0x30 + static_cast<uintptr_t>(i) * 8, 4242 + i / 2); B(o)[0x34 + i * 8] = i != 1; }
        const uintptr_t numbers = Data(8);
        Put<int32_t>(numbers + 4, 4242); Head(o + 0x48, numbers, 2, 2); B(o)[0x58] = 1;
        Slot(20, o, 0);
        std::string s;
        for (const bool deep : { false, true }) { Search q; q.st = ScanType::Between; q.text = "4242"; q.text2 = "4243"; q.deep = deep; s += "\n  " + Found(q); }
        return s + "\n  together: " + Together({ { { "4242", "" }, { "4243", "" } } }) + "\n  " + Taken();
    });
    // Values further in: past an optional in an optional, and an optional in an element of an array; each optional is let
    // go in turn, and the array's buffer moves. BP_Rack_C { TOptional<{ TOptional<{ TMap<int64, FItem>; TArray<int> }> }>;
    // TArray<{ TOptional<{ TArray<int>, TArray<FItem> }> }> }, FItem { int Count; four bytes no property names }.
    struct Rack { uintptr_t obj, slots; std::vector<std::pair<const char*, uintptr_t>> flags; };
    const auto rack = [](int slot, int32_t shift) {
        const auto of = [](const char* type, const char* name, int32_t off, int32_t size, uintptr_t s) { return P(type, name, off, size, P("StructProperty", name, 0, size > 16 ? size - 8 : size, s)); };
        const uintptr_t item = Struct("Item", 8, 4, { P("IntProperty", "Count", 0, 4) });
        const auto list = [](const char* name, int32_t off, uintptr_t in) { return P("ArrayProperty", name, off, 16, in); };
        const auto numbers = [&](int32_t off) { return list("Numbers", off, P("IntProperty", "Numbers", 0, 4)); };
        const auto items = [&](int32_t off) { return list("Items", off, P("StructProperty", "Items", 0, 8, item)); };
        const uintptr_t inner = Struct("Inner", 96, 8, { P("MapProperty", "ByNumber", 0, 80, P("Int64Property", "ByNumber_Key", 0, 8), P("StructProperty", "ByNumber", 0, 8, item)), numbers(80) });
        const uintptr_t outer = Struct("Outer", 104, 8, { of("OptionalProperty", "In", 0, 104, inner) });
        const uintptr_t bag = Struct("Bag", 32, 8, { numbers(0), items(16) });
        const uintptr_t place = Struct("Place", 40, 8, { of("OptionalProperty", "Bag", 0, 40, bag) });
        const uintptr_t o = Obj(Class("BP_Rack_C", 0x130, { of("OptionalProperty", "Out", 0x30 + shift, 112, outer), list("Places", 0xB0 + shift, P("StructProperty", "Places", 0, 40, place)), of("OptionalProperty", "Bag", 0xC8 + shift, 40, bag) }), "Rack", 0, 0x130);
        const uintptr_t at = o + 0x30 + static_cast<uintptr_t>(shift), map = Data(48), n1 = Data(8), places = Data(80), n2 = Data(8), i2 = Data(16), n3 = Data(8), i3 = Data(16);
        for (const uintptr_t v : { map + 24 + 8, map + 24 + 12, n1 + 4, n2 + 4, i2 + 8, i2 + 12, n3 + 4, i3 + 8, i3 + 12 }) Put<int32_t>(v, 4242);
        Sparse(at, map, 2); Head(at + 80, n1, 2, 2);
        Head(at + 0x80, places, 2, 2); Head(places + 40, n2, 2, 2); Head(places + 56, i2, 2, 2);
        Head(at + 0x98, n3, 2, 2); Head(at + 0xA8, i3, 2, 2);
        Rack r{ o, places, { { "Out", at + 104 }, { "Out.In", at + 96 }, { "Places[1].Bag", places + 40 + 32 }, { "Bag", at + 0xB8 } } };
        for (const auto& f : r.flags) B(f.second)[0] = 1;
        Slot(slot, o, 0);
        return r;
    };
    const auto each = [&](const std::function<std::string(const Rack&, const std::function<void()>&)>& look) {
        std::string s;
        for (size_t i = 0; i < 5; ++i) {
            const Rack r = rack(20, 0);
            s += std::string("\n  ") + (i < 4 ? std::string("without ") + r.flags[i].first : "after the array moved") + ": ";
            s += look(r, [&] {
                if (i < 4) { B(r.flags[i].second)[0] = 0; return; }
                const uintptr_t to = Data(80);
                memcpy(B(to), B(r.slots), 80); memset(B(r.slots), 0, 80);
                Put(r.obj + 0xB0, to);
            });
        }
        return s;
    };
    for (const bool native : { false, true })
        Row(std::string("held.further") + (native ? ".native" : ""), F, [&] {
            return each([&](const Rack&, const std::function<void()>& change) {
                Search q; q.dt = DataType::Int32; q.text = "4242"; q.deep = true; q.native = native;
                auto r = Look(q);
                std::string s = Shown(r, q.dt);
                change();
                q.st = ScanType::Unchanged;
                s += Again(r, q);
                q.st = ScanType::Exact;
                return s + "\n  a new one: " + Found(q);
            });
        });
    Row("held.further.group", F, [&] {
        return each([&](const Rack& k, const std::function<void()>& change) {
            for (const uintptr_t at : { k.obj + 0x80, k.slots + 40, k.obj + 0xC8 }) { uintptr_t d = 0; memcpy(&d, B(at), 8); Put<int32_t>(d, 17); }
            Group q{ { { "17", "" }, { "4242", "" } } }; q.deep = true;
            auto r = Seek(q);
            std::string s = Shown(r);
            change();
            const auto st = Aura::RefineGroupCandidates(Slots({ { "", "", ScanType::Unchanged }, { "", "", ScanType::Unchanged } }), r.candidates, r.descriptors, r.instances);
            r.stats.scannedObjects = st.scannedObjects;
            return s + "\n  then " + Shown(r);
        });
    });
    Row("held.further.map", F, [&] {   // a map of plain values in an element: its key and its value
        const uintptr_t shelf = Struct("Shelf", 88, 8, { P("OptionalProperty", "Prices", 0, 88, P("StructProperty", "Prices", 0, 80, Struct("Prices", 80, 8, { P("MapProperty", "ByNumber", 0, 80, P("IntProperty", "ByNumber_Key", 0, 4), P("IntProperty", "ByNumber", 0, 4)) }))) });
        const uintptr_t o = Obj(Class("BP_Shop_C", 0x40, { P("ArrayProperty", "Shelves", 0x30, 16, P("StructProperty", "Shelves", 0, 88, shelf)) }), "Shop"), shelves = Data(176), map = Data(32);
        Head(o + 0x30, shelves, 2, 2); Sparse(shelves + 88, map, 2); B(shelves)[88 + 80] = 1;
        Put<int32_t>(map + 16, 4242); Put<int32_t>(map + 20, 4242);
        Slot(20, o, 0);
        Search q; q.dt = DataType::Int32; q.text = "4242"; q.deep = true;
        auto r = Look(q);
        std::string s = Shown(r, q.dt);
        B(shelves)[88 + 80] = 0;
        q.st = ScanType::Unchanged;
        return s + Again(r, q);
    });
    // Two classes of one short name with the flags in other places: each is looked at again by its own.
    for (const bool native : { false, true })
        Row(std::string("held.of-one-name") + (native ? ".native" : ""), F, [&] {
            const Rack a = rack(20, 0), b = rack(21, 8);
            for (const Rack* r : { &a, &b }) B(r->flags[2].second)[0] = 0;
            Search q; q.dt = DataType::Int32; q.text = "4242"; q.deep = true; q.native = native;
            auto r = Look(q);
            std::string s = Shown(r, q.dt);
            for (const int i : { 0, 3 }) B(b.flags[static_cast<size_t>(i)].second)[0] = 0;
            q.st = ScanType::Unchanged;
            return s + Again(r, q);
        });
    Row("held.snapshot", F, [] {
        const Kits k = Packed();
        std::string s = Taken();
        for (const auto& f : k.flags) if (std::string(f.first) != "Kit") B(f.second)[0] = 0;
        s += "\n  without what the kit may have: " + Taken();
        B(k.flags[0].second)[0] = 0;
        return s + "\n  without the kit: " + Taken();
    });
}

// ── a value looked at again ───────────────────────────────────────────────────────────────────────────────────

static void Refined() {
    blk("REFINED: a value looked at again after the game went on");
    // Everywhere a class can keep it: as it was, then after the game wrote another value there.
    struct Change { const char* label; DataType dt; const char* was; const char* is; Kind kind; std::function<void(uintptr_t)> next; };
    const std::vector<Change> changes = {
        { "int32", DataType::Int32, "4242", "4243", Int(), Num<int32_t>(4243) },
        { "int64", DataType::Int64, "-7", "-8", { "Int64Property", 8, Num<int64_t>(-7), {} }, Num<int64_t>(-8) },
        { "float", DataType::Float, "42.5", "43.25", { "FloatProperty", 4, Num<float>(42.5f), {} }, Num<float>(43.25f) },
        { "float.far", DataType::Float, "42.5", "45.25", { "FloatProperty", 4, Num<float>(42.5f), {} }, Num<float>(45.25f) },   // (the one before shows the same whole number)
        { "any", DataType::NumericNoByte, "4242", "4243", Int(), Num<int32_t>(4243) },
        { "string", DataType::FString, "Sword", "Shield", { "StrProperty", 16, [](uintptr_t at) { Wide(at, L"Sword"); }, {}, 8 }, [](uintptr_t at) { Wide(at, L"Shield"); } },
        { "name", DataType::FName, "Sword", "Shield", { "NameProperty", 8, [](uintptr_t at) { Name(at, "Sword"); }, {}, 4 }, [](uintptr_t at) { Name(at, "Shield"); } },
        { "vector", DataType::FVector, "1,2,3", "1,2,4", { "StructProperty", 12, Three(1.0f, 2.0f, 3.0f), [] { return Triple<float>("Vector"); }, 4 }, Three(1.0f, 2.0f, 4.0f) },
        { "wide-vector", DataType::FVector, "1,2,3", "1,2,4", { "StructProperty", 24, Three(1.0, 2.0, 3.0), [] { return Triple<double>("Vector"); }, 8 }, Three(1.0, 2.0, 4.0) },
    };
    for (const Change& c : changes) for (const ScanType st : { ScanType::Unchanged, ScanType::Changed, ScanType::Increased, ScanType::Decreased, ScanType::Exact }) for (const bool went : { false, true }) {
        const bool number = !Radar::IsStringDataType(c.dt) && !Radar::IsVectorDataType(c.dt);
        if (!number && (st == ScanType::Increased || st == ScanType::Decreased)) continue;
        Row(std::string("refined.") + c.label + "." + Of(st) + (went ? ".went" : ".stayed"), F, [&] {
            Keep(c.kind, "direct optional array array-of-struct set map-value map-key nested");
            Search q; q.dt = c.dt; q.text = c.was; q.deep = true;
            auto r = Look(q);
            if (went) for (const auto& x : r.candidates) c.next(x.addr);
            q.st = st; q.text = c.is;
            std::string s = Again(r, q);
            q.st = ScanType::Unchanged;   // against what was just seen
            return s + Again(r, q);
        });
    }
    // Between, and the ends of a text.
    Row("refined.between", F, [] { Keep(Int(), "direct"); Search q; q.text = "4242"; auto r = Look(q); q.st = ScanType::Between; q.text = "4000"; q.text2 = "5000"; std::string s = Again(r, q); q.text2 = "4100"; return s + Again(r, q); });
    Row("refined.between.any", F, [] { Keep(Int(), "direct"); Search q; q.dt = DataType::NumericAll; q.text = "4242"; auto r = Look(q); q.st = ScanType::Between; q.text = "4000"; q.text2 = "5000"; std::string s = Again(r, q); q.text2 = "4100"; return s + Again(r, q); });
    Row("refined.between.vector", F, [] { Keep({ "StructProperty", 12, Three(1.0f, 2.0f, 3.0f), [] { return Triple<float>("Vector"); }, 4 }, "direct"); Search q; q.dt = DataType::FVector; q.text = "1,2,3"; auto r = Look(q); q.st = ScanType::Between; q.text = "0,0,0"; q.text2 = "9,9,9"; std::string s = Again(r, q); q.text2 = "9,9,1"; return s + Again(r, q); });
    for (const bool match : { false, true })
        Row(std::string("refined.text.ends") + (match ? ".case" : ""), F, [&] {
            Keep({ "StrProperty", 16, [](uintptr_t at) { Wide(at, L"A Sword"); }, {}, 8 }, "direct");
            Search q; q.dt = DataType::FString; q.st = ScanType::Contains; q.text = "sword";
            auto r = Look(q);
            q.st = ScanType::EndsWith; q.match = match;
            return Again(r, q);
        });
    Row("refined.flag", F, [] {   // one bit of a byte: its neighbours change, then it does
        const uintptr_t obj = Obj(Class("BP_Flags_C", 0x40, { Bits(P("BoolProperty", "Third", 0x30, 1), 1, 0, 4, 4) }), "Flagged");
        B(obj)[0x30] = 0x04;
        Slot(20, obj, 0);
        Search q; q.dt = DataType::Bool; q.text = "1";
        auto r = Look(q);
        B(obj)[0x30] = 0xFF; q.st = ScanType::Unchanged;
        std::string s = Again(r, q);
        B(obj)[0x30] = 0xFB; q.st = ScanType::Changed;
        return s + Again(r, q);
    });
    Row("refined.flag.whole-byte", F, [] {
        const uintptr_t obj = Obj(Class("BP_Flags_C", 0x40, { Bits(P("BoolProperty", "Whole", 0x30, 1), 1, 0, 1, 0xFF) }), "Flagged");
        B(obj)[0x30] = 1;
        Slot(20, obj, 0);
        Search q; q.dt = DataType::Bool; q.text = "1";
        auto r = Look(q);
        std::string s = Again(r, q);
        B(obj)[0x30] = 0; q.text = "0";
        return s + Again(r, q);
    });
    // A container that changes under the value.
    for (const char* where : { "array", "array-of-struct", "set", "map-value", "map-key" }) for (const char* what : { "moves", "moves.other-value", "shrinks", "grows", "goes", "frees", "unreadable" })
        Row(std::string("refined.") + where + "." + what, F, [&] {
            const Vault v = Keep(Int(), where);
            const uintptr_t at = v.obj + 0x30;
            Search q; q.text = "4242";
            auto r = Look(q);
            const std::string w = what;
            const bool list = std::string(where).rfind("array", 0) == 0;
            const uintptr_t old = Get(at), fresh = Data(0x100);
            memcpy(B(fresh), B(old), 0x60);
            const auto num = [&](int32_t n) { Put(at + 8, n); Put(at + 12, std::max(n, 3)); if (!list) Put(at + 0x28, n); };
            if (w.rfind("moves", 0) == 0) { Put(at, fresh); Put<uint64_t>(r.candidates[0].addr, 0); }
            if (w == "moves.other-value") for (const auto& c : r.candidates) Put<int32_t>(fresh + (c.addr - old), 4243);
            if (w == "shrinks") num(2);
            if (w == "grows") num(4);
            if (w == "goes") { Put<uintptr_t>(at, 0); num(0); }
            if (w == "frees" && !list) B(at + 0x10)[0] = 3;
            if (w == "unreadable") Put<uintptr_t>(at, 0x10);
            q.st = ScanType::Unchanged;
            std::string s = Again(r, q);
            return s + Again(r, q);
        });
    // An optional that is emptied keeps its bytes.
    Row("refined.optional.emptied", F, [] { Keep(Int(), "optional"); Search q; q.text = "4242"; auto r = Look(q); B(r.candidates[0].addr)[4] = 0; q.st = ScanType::Unchanged; return Again(r, q); });
    Row("refined.optional.emptied.text", F, [] {
        const uintptr_t obj = Obj(Class("BP_Maybe_C", 0x70, { P("OptionalProperty", "Set", 0x30, 16, P("StrProperty", "Set", 0, 16)) }), "Maybe");
        Wide(obj + 0x30, L"Sword");
        Slot(20, obj, 0);
        Search q; q.dt = DataType::FString; q.text = "Sword";
        auto r = Look(q);
        q.st = ScanType::Unchanged;
        std::string s = Again(r, q);
        Put<int32_t>(obj + 0x3C, -1);
        return s + Again(r, q);
    });
    // The object's memory is gone.
    for (const Change& c : changes)
        Row(std::string("refined.") + c.label + ".gone", F, [&] {
            const uintptr_t cls = Class("BP_Torn_C", 0x60, { Leaf(c.kind, "A", 0x30, c.kind.meta ? c.kind.meta() : 0) }), o = Edge(0, 0x60, "torn");
            Put(o + Grimoire::OFF_UOBJECT_CLASS, cls); Put<int32_t>(o + Grimoire::OFF_UOBJECT_NAME, FName("Torn"));
            c.kind.put(o + 0x30);
            Slot(20, o, 0);
            Search q; q.dt = c.dt; q.text = c.was;
            auto r = Look(q);
            DWORD was = 0;
            VirtualProtect(B(o), 8, PAGE_NOACCESS, &was);
            q.st = ScanType::Changed;
            const std::string s = Again(r, q);
            VirtualProtect(B(o), 8, was, &was);
            return s;
        });
    Row("refined.ill-asked", F, [] {
        Keep(Int(), "direct");
        Search q; q.text = "4242";
        const auto first = Look(q);
        std::string s;
        const auto ask = [&](const char* what, DataType dt, ScanType st, const uint8_t* a, const uint8_t* b, const Radar::NumericTargetSet* many, const Radar::NumericTargetSet* many2, const char* type = "IntProperty") {
            auto r = first;
            for (auto& d : r.descriptors) d.fieldType = type;
            const auto n = Aura::RefineCandidates(dt, st, a, b, r.candidates, r.descriptors, r.instances, Radar::RoundMode::Round, "", false, many, many2).scannedObjects;
            s += std::string("\n  ") + what + ": looked at " + N(n) + ", left " + N(static_cast<int64_t>(r.candidates.size()));
        };
        uint8_t v[24] = {};
        Radar::NumericTargetSet none, some;
        check("the number parses", Radar::BuildNumericTargets(DataType::NumericAll, "4242", some));
        ask("no such type", static_cast<DataType>(200), ScanType::Exact, v, nullptr, nullptr, nullptr);
        ask("no value", DataType::Int32, ScanType::Exact, nullptr, nullptr, nullptr, nullptr);
        ask("one end", DataType::Int32, ScanType::Between, v, nullptr, nullptr, nullptr);
        ask("no numbers", DataType::NumericAll, ScanType::Exact, nullptr, nullptr, nullptr, nullptr);
        ask("empty numbers", DataType::NumericAll, ScanType::Exact, nullptr, nullptr, &none, nullptr);
        ask("one end of numbers", DataType::NumericAll, ScanType::Between, nullptr, nullptr, &some, nullptr);
        ask("an empty end", DataType::NumericAll, ScanType::Between, nullptr, nullptr, &some, &none);
        ask("a type that is no number", DataType::NumericAll, ScanType::Exact, nullptr, nullptr, &some, nullptr, "NameProperty");
        ask("a vector without its width", DataType::FVector, ScanType::Unchanged, nullptr, nullptr, nullptr, nullptr);
        return s;
    });
}

// ── a game with many objects ──────────────────────────────────────────────────────────────────────────────────

static void Threads() {
    blk("THREADS: so many objects that several threads share them");
    const auto spread = [](const char* where, int extra = 0) {
        int i = 0;
        for (const int slot : { 20, 2500, 5000, 7000, 8990 }) Keep(Int(), where, ++i % 2 ? "BP_Vault_C" : "BP_Chest_C", slot);
        for (int k = 0; k < extra; ++k) Holder("objects", 3000 * k + 100);
        check("enough for several threads", g_objects > 8192 && Aura::ScanThreadCount(g_objects) == kCores - 2);
    };
    const auto wide = [](const std::string& label, const std::function<std::string()>& body) {
        Row("threads." + label, F, [&] { std::string s = body(); memset(g_items + 24 * 256, 0, 24 * 9000); return s; });
    };
    for (const bool parallel : { false, true }) {
        const std::string way = parallel ? "many" : "one";
        wide("value." + way, [&] { spread("direct array"); Search q; q.text = "4242"; q.parallel = parallel; return Found(q); });
        wide("value.most." + way, [&] { spread("direct array"); Search q; q.text = "4242"; q.parallel = parallel; q.most = 5; return Found(q); });
        wide("value.newest." + way, [&] { spread("direct array"); Search q; q.text = "4242"; q.parallel = parallel; q.newest = true; q.most = 5; return Found(q); });
    }
    wide("group", [&] { spread("direct array-of-struct"); Group q{ { { "4242", "" }, { "0", "" } } }; q.gameOnly = q.deep = true; return Together(q); });
    wide("snapshot", [&] { spread("direct array-of-struct"); Capture q; q.count = 9000; q.gameOnly = true; return Taken(q); });
    wide("references", [&] { spread("direct", 3); return Pointing(g_hero); });
    wide("references.most", [&] { spread("direct", 3); return Pointing(g_hero, 2); });
}

// ── how the object array is laid out ──────────────────────────────────────────────────────────────────────────

// An object array as a game would hold it: `objects` of them, every `stride` bytes, the pointer at `at` in each.
struct Pool {
    int stride = 24, at = 0, objects = 240;
    bool packed = false, flat = false, nameless = false;
    int first = 0;          // the number of the first object
    int every = 1;          // the objects between two, of which `between` says what is there
    uintptr_t between = 0;
    int32_t count = 240, serial = 1000;
    size_t room = 0x10000;
    std::vector<uintptr_t> made;
    uintptr_t items = 0, table = 0, header = 0;
};
static void Lay(Pool& p) {
    p.items = Data(p.room); p.table = Data(p.flat ? 8 : p.room); p.header = Data(0x60);
    const Lineal::PackedConsts consts;
    for (int i = 0; i < p.objects; ++i) {
        const bool real = i % p.every == 0;
        const uintptr_t o = real ? Obj(g_heroClass, "One" + N(i)) : p.between, item = p.items + static_cast<uintptr_t>(p.first + i) * static_cast<uintptr_t>(p.stride);
        if (real && p.nameless) Put<int32_t>(o + Grimoire::OFF_UOBJECT_NAME, kNoText);
        p.made.push_back(o);
        if (p.packed) { uint64_t flags = 0; uint32_t low = 0; Lineal::Encode(o, consts, flags, low, 0x21); Put(item, flags); Put(item + 8, low); Put<int32_t>(item + 12, 1000 + i); }
        else {
            Put(item + static_cast<uintptr_t>(p.at), o);
            if (p.at == 8) Put<uint64_t>(item, 0x2100000001ull);
            if (p.at == 0) Put<uint32_t>(item + 8, 0x20u + static_cast<uint32_t>(i));
            Put<int32_t>(item + (p.at ? static_cast<uintptr_t>(p.at) + 8 : p.stride == 16 ? 12u : 16u), p.serial + i);
        }
    }
    Put(p.table, p.items);
    Put(p.header + 0x10, p.flat ? p.items : p.table);
    Put<int32_t>(p.header + 0x20, 0x10000); Put<int32_t>(p.header + 0x24, p.count); Put<int32_t>(p.header + 0x28, 1); Put<int32_t>(p.header + 0x2C, 1);
}
static std::string Read(const Pool& p) {
    Line l;
    l.s = std::string(Aura::GetItemDetect()) + " " + N(Aura::GetItemDetectValidated()) + " of " + N(Aura::GetItemDetectProbes()) + ": every " + N(Aura::GetItemSize()) + " at +" + N(Aura::GetItemObjOffset());
    l.Yes("flat", Aura::IsFlat()); l.Yes("packed", Aura::IsPacked()); l.Int("count", Aura::GetCount(), 240); l.Int("table", Aura::GetObjectsOffset(), 0x10);
    int right = 0;
    for (int i = 0; i < p.objects; ++i) right += Aura::GetByIndex(p.first + i) == p.made[static_cast<size_t>(i)];
    l.Int("right", right, -1);
    uint32_t flags = 0;
    if (Aura::GetItemFlags(p.first + 3, flags)) l.s += flags == 35 ? " flags" : " other flags";
    l.Int("serial", Aura::GetSerialNumber(p.first + 3), p.serial + 3);
    return l.s;
}
static std::string Found(Pool p) { Lay(p); Aura::InitWithExtendedLayout(p.header, 0); return Read(p); }
static void Items() {
    blk("ITEMS: what an object array's items look like, found by reading them");
    // The array every other case uses, and the constants, put back whatever a case leaves.
    const auto Own = [](const std::string& label, const std::function<std::string()>& body) {
        Row(label, F, body);
        Aura::SetPackedConsts(3, 0x3FFF, false, 0x0C);
        Aura::InitWithExtendedLayout(reinterpret_cast<uintptr_t>(g_header), 24);
    };
    Own("items.sizes", [] {
        std::string s;
        for (const int stride : { 16, 20, 24, 32, 40 }) for (const int at : { 0, 8 }) { if (at && stride < 24) continue; Pool p; p.stride = stride; p.at = at; s += "\n  " + N(stride) + " at " + N(at) + ": " + Found(p); }
        return s;
    });
    Own("items.nameless", [] {   // objects whose names do not resolve: three of them are enough, two are not
        std::string s;
        for (const int n : { 240, 3, 2 }) { Pool p; p.objects = n; p.nameless = true; s += "\n  " + N(n) + ": " + Found(p); }
        return s;
    });
    Own("items.few", [] {
        std::string s;
        for (const int n : { 3, 2, 1, 0 }) { Pool p; p.objects = n; s += "\n  " + N(n) + ": " + Found(p); }
        return s;
    });
    Own("items.late", [] {   // the first thousand are free
        std::string s;
        for (const int stride : { 16, 24, 32 }) { Pool p; p.stride = stride; p.first = 24000 / stride; p.count = 2000; s += "\n  " + N(stride) + ": " + Found(p); }
        return s;
    });
    Own("items.between", [] {   // free places, and places that hold something else
        const uintptr_t junk = Data(0x40), dead = Edge(0, 8, "short");
        std::string s;
        for (const auto& [what, v, every] : { std::tuple<const char*, uintptr_t, int>{ "free", 0, 2 }, { "junk", junk, 2 }, { "junk mostly", junk, 4 }, { "a class of junk", 0, 2 }, { "not to be read", dead, 2 }, { "a small number", 0x77, 2 } }) {
            uintptr_t between = v;
            if (std::string(what) == "a class of junk") { between = Data(0x40); Put(between + Grimoire::OFF_UOBJECT_CLASS, junk); }
            Pool p; p.every = every; p.between = between; s += std::string("\n  ") + what + ": " + Found(p);
        }
        return s;
    });
    Own("items.wide-named-half", [] {   // an item twice the widest known size: half of the places are something else
        std::string s;
        for (const bool junk : { false, true }) { Pool p; p.stride = 48; Lay(p); if (junk) for (int i = 0; i < p.objects; ++i) Put(p.items + static_cast<uintptr_t>(i) * 48 + 24, g_header); Aura::InitWithExtendedLayout(p.header, 0); s += "\n  " + Read(p); }
        return s;
    });
    Own("items.flat", [] {   // no table of chunks
        std::string s;
        for (const int stride : { 16, 24 }) {
            Pool p; p.stride = stride; p.flat = true; p.serial = 100000;   // with the flags before it, no address
            p.count = Grimoire::OBJECTS_PER_CHUNK + 1;
            s += "\n  of two chunks, " + N(stride) + ": " + Found(p);
            // As the header of a flat array has it, by its own fields.
            p.count = 0x1000; p.made.clear(); Lay(p);
            Put(p.header, p.items); Put<int32_t>(p.header + 8, 0x2000); Put<int32_t>(p.header + 12, 0x1000); Put<uint64_t>(p.header + 16, 0);
            Aura::Init(p.header);
            s += "\n  by its header, " + N(stride) + ": " + Read(p);
        }
        return s;
    });
    Own("items.packed", [] {   // a pointer in two parts
        std::string s;
        { Pool p; p.packed = true; s += "\n  " + Found(p); }
        { Pool p; p.packed = true; p.stride = 16; s += "\n  " + Found(p); }
        { Pool p; p.packed = true; p.nameless = true; s += "\n  nameless: " + Found(p); }
        { Pool p; p.packed = true; p.objects = 1; s += "\n  one: " + Found(p); }
        { Pool p; p.packed = true; p.every = 2; p.between = 0; s += "\n  free between: " + Found(p); }
        return s;
    });
    Own("items.packed.asked", [] {   // the same, told how
        Pool p; p.packed = true; Lay(p);
        Aura::InitWithExtendedLayout(p.header, 24);
        std::string s = "\n  " + Read(p);
        Aura::SetPackedConsts(0, 0, false, -1); s += "\n  not told: " + Read(p);
        Aura::SetPackedConsts(0, 0, true, -1);  s += "\n  told: " + Read(p);
        Aura::SetPackedConsts(4, 0, true, -1);  s += "\n  another shift: " + Read(p);
        Aura::SetPackedConsts(3, 0xF, true, 8); s += "\n  another place of the serial number: " + std::string(static_cast<uint32_t>(Aura::GetSerialNumber(3)) == static_cast<uint32_t>(Get(p.items + 3 * 24 + 8)) ? "read there" : "read elsewhere");
        return s;
    });
    // The fork whose item is 32 bytes with the pointer at +0x10; its header is a layout of its own.
    const auto fork = [](Pool p) {
        Lay(p);
        memset(B(p.header), 0, 0x60);
        Put(p.header + 0x28, p.table); Put<int32_t>(p.header + 0x10, 0x200000); Put<int32_t>(p.header + 0x24, 0x1000); Put<int32_t>(p.header + 0x20, 32); Put<int32_t>(p.header + 0x14, 1);
        Aura::Init(p.header);
        return Read(p);
    };
    Own("items.fork", [&] {
        const uintptr_t junk = Data(0x40);
        std::string s;
        const auto say = [&](const char* what, Pool p) { p.stride = 32; p.at = 16; s += std::string("\n  ") + what + ": " + fork(p); };
        { Pool p; say("whole", p); }
        { Pool p; p.objects = 8; say("eight", p); }
        { Pool p; p.every = 2; p.between = junk; say("half of them junk", p); }
        { Pool p; p.nameless = true; say("nameless", p); }
        { Pool p; s += "\n  a stock item in it: " + fork(p); }
        return s;
    });
    Own("items.chunks", [] {   // one past the end of the first chunk
        Pool p; p.count = Grimoire::OBJECTS_PER_CHUNK + 2; Lay(p);
        const uintptr_t next = Data(0x100), late = Obj(g_heroClass, "Late");
        Put(p.table + 8, next); Put(next + 24, late); Put<int32_t>(next + 24 + 16, 5); Put<uint32_t>(next + 24 + 8, 6);
        Aura::InitWithExtendedLayout(p.header, 0);
        std::string s = Read(p);
        const int32_t i = Grimoire::OBJECTS_PER_CHUNK + 1;
        uint32_t flags = 0;
        s += "\n  " + std::string(Aura::GetByIndex(i) == late ? "found" : "not found") + ", serial " + N(Aura::GetSerialNumber(i)) + (Aura::GetItemFlags(i, flags) ? ", flags " + N(flags) : "") + "; past the end " + N(static_cast<int64_t>(Aura::GetByIndex(i + 1))) + " " + N(Aura::GetSerialNumber(i + 1)) + "; before it " + N(static_cast<int64_t>(Aura::GetByIndex(-1))) + " " + N(Aura::GetSerialNumber(-1));
        Put<uintptr_t>(p.table + 8, 0);
        s += "\n  no chunk: " + N(static_cast<int64_t>(Aura::GetByIndex(i))) + " " + N(Aura::GetSerialNumber(i)) + (Aura::GetItemFlags(i, flags) ? " flags" : "");
        Put<uintptr_t>(p.header + 0x10, 0);
        s += "\n  no table: " + N(static_cast<int64_t>(Aura::GetByIndex(3))) + " " + N(Aura::GetSerialNumber(3)) + (Aura::GetItemFlags(3, flags) ? " flags" : "");
        return s;
    });
    Own("items.not-there", [] {   // no table, a table of nothing, items nobody can read
        std::string s;
        { Pool p; Lay(p); Put<uintptr_t>(p.header + 0x10, 0); Aura::InitWithExtendedLayout(p.header, 0); s += "\n  no table: " + Read(p); }
        { Pool p; Lay(p); Put<uintptr_t>(p.table, 0); Aura::InitWithExtendedLayout(p.header, 0); s += "\n  no chunk: " + Read(p); }
        { Pool p; Lay(p); Put(p.table, Edge(0, 16, "dead")); Aura::InitWithExtendedLayout(p.header, 0); s += "\n  not to be read: " + Read(p); }
        { Pool p; p.objects = 0; Lay(p); for (int i = 0; i < 2000; ++i) Put<uint64_t>(p.items + static_cast<uintptr_t>(i) * 8, 0x7Full); Aura::InitWithExtendedLayout(p.header, 0); s += "\n  small numbers: " + Read(p); }
        { Aura::InitWithExtendedLayout(0, 24); s += "\n  no array: " + N(Aura::GetCount()) + " " + N(Aura::GetMax()) + " " + N(static_cast<int64_t>(Aura::GetByIndex(0))) + " " + N(Aura::GetSerialNumber(0)); }
        return s;
    });
}

// ── an object by its name, its class, its path or its owner ──────────────────────────────────────────

constexpr uint32_t kGone = 1u << 21;   // the pool's mark of a destroyed object on UE5
static uintptr_t Put20(int slot, uintptr_t obj, int32_t number = 0, uint32_t flags = 0, uint32_t item = 0) {
    Put<int32_t>(obj + Grimoire::OFF_UOBJECT_NAME + 4, number);
    Put<uint32_t>(obj + Grimoire::OFF_UOBJECT_FLAGS, flags);
    Slot(slot, obj, 0, item);
    return obj;
}
// A game of two maps: classes above and below each other, their default objects, parts of those, and coins that share
// a name but for its number.
struct Town { uintptr_t maps, other, thing, coin, gold, bag, d, part, tpl, c0, c1, c2, twin, bagged, inner; };
static Town MakeTown() {
    Town t{};
    t.maps = Put20(20, Obj(Meta("Package"), "/Game/Maps"));
    t.other = Put20(21, Obj(Meta("Package"), "/Game/Other"));
    t.thing = Put20(22, Class("Thing", 0x60));
    t.coin = Put20(23, Class("Coin", 0x60, {}, t.thing));
    t.gold = Put20(24, Class("GoldCoin", 0x60, {}, t.coin));
    t.bag = Put20(25, Class("Bag", 0x60));
    t.d = Put20(26, Obj(t.coin, "Default__Coin", t.maps), 0, 0x10);
    t.part = Put20(27, Obj(t.coin, "Part", t.d));
    t.tpl = Put20(28, Obj(t.coin, "Coin_GEN", t.bag), 0, 0x20);
    t.c0 = Put20(30, Obj(t.coin, "Coin", t.maps), 3);
    t.c1 = Put20(31, Obj(t.coin, "Coin", t.maps), 1);
    t.c2 = Put20(32, Obj(t.gold, "Coin", t.other));
    t.twin = Put20(33, Obj(t.gold, "Coin.Twin", t.other), 2);
    t.bagged = Put20(34, Obj(t.bag, "Bag", t.maps));
    t.inner = Put20(35, Obj(t.coin, "Coin", t.bagged), 3);
    Slot(36, 0, 0);
    Slot(37, Edge(0, 0x10, "torn"), 0);
    { const uintptr_t odd = Obj(0, "Classless", t.maps); Put20(38, odd); }
    { const uintptr_t odd = Obj(t.coin, "Odd", t.maps); Put<int32_t>(odd + Grimoire::OFF_UOBJECT_NAME, kNoText); Put20(39, odd); }
    return t;
}
static std::string Which(uintptr_t obj) {
    if (!obj) return "none";
    for (int i = 0; i < Aura::GetCount(); ++i) if (Aura::GetByIndex(i) == obj) return Ubel::GetName(obj) + "#" + N(i);
    return "not in the pool";
}
static std::string Set(const Aura::SearchResultSet& r) {
    std::string s = N(static_cast<int64_t>(r.results.size())) + " of " + N(r.scanned) + "/" + N(r.nonNull) + "/" + N(r.named) + (r.truncated ? ", more" : "") + (r.aborted ? ", cut short" : "") + (r.templatesSkipped ? ", " + N(r.templatesSkipped) + " templates" : "") + ":";
    for (const auto& x : r.results)
        s += " " + x.name + "#" + N(x.index) + (Aura::GetByIndex(x.index) == x.addr ? "" : "(another)") + ":" + x.className + (x.classAddr && Ubel::GetName(x.classAddr) != x.className ? "(another)" : "") + (x.outer ? "<" + Ubel::GetName(x.outer) : "");
    if (!r.classHistogram.empty()) { s += "\n     of " + N(r.classDistinct) + ":"; for (const auto& h : r.classHistogram) s += " " + h.first + "=" + N(h.second); }
    return s;
}
static std::string Cut(const std::function<std::string()>& f) {   // the client has gone
    Tot::g_perCommand.store(true);
    const std::string s = f();
    Tot::g_perCommand.store(false);
    return s;
}
static void Names() {
    blk("NAMES: an object by its name, its class, its path or its owner");
    Row("names.one", F, [] {
        MakeTown();
        std::string s;
        const auto say = [&](const char* q) {
            bool a = false, b = false, c = false;
            const std::string plain = Which(Aura::FindByName(q, &a)), path = Which(Aura::FindByFullName(q, &b)), either = Which(Aura::FindByNameOrPath(q, &c));
            s += "\n  '" + std::string(q) + "': " + plain + " | path " + path + " | either " + either + (a || b || c ? " cut short" : "");
        };
        for (const char* q : { "Coin", "Coin_2", "Coin_0", "Coin_1", "Coin_", "Coi", "coin", "Part", "Coin.Twin", "Coin.Twin_1", "Nothing", "", "/Game/Maps.Coin_2", "/Game/Maps.Coin", "/Game/Other.Coin", "/Game/Other.Coin_2",
                                "/Game/Maps.Bag.Coin_2", "/Game/Maps/Bag.Coin_2", "/Game/Maps.Bag:Coin_2", "Package /Game/Maps", "/Game/Maps", "Coin /Game/Maps.Coin_2", "/Game/None.Coin_2", ".", "/" }) say(q);
        s += "\n  gone: " + Cut([&] { bool a = false; const std::string w = Which(Aura::FindByName("Coin", &a)); bool b = false; const std::string p = Which(Aura::FindByFullName("/Game/Maps.Coin_2", &b)); bool c = false; const std::string e = Which(Aura::FindByNameOrPath("/Game/Maps.Coin_2", &c)); return w + (a ? " cut " : " ") + p + (b ? " cut " : " ") + e + (c ? " cut" : "") + "; and nobody asks: " + Which(Aura::FindByName("Coin")) + " " + Which(Aura::FindByFullName("/Game/Maps.Coin_2")); });
        return s;
    });
    Row("names.search", F, [] {
        MakeTown();
        std::string s;
        for (const char* q : { "coin", "COIN_2", "coin gold", "gold twin", "  gold   coin ", "class", "nothing", "package game" }) {
            s += "\n  '" + std::string(q) + "': " + Set(Aura::SearchByName(q, 100, false));
            s += "\n    things only: " + Set(Aura::SearchByName(q, 100, true));
        }
        for (const int most : { 2, 1, 0 }) s += "\n  at most " + N(most) + ": " + Set(Aura::SearchByName("coin", most, true));
        return s + "\n  gone: " + Cut([] { return Set(Aura::SearchByName("coin", 5)); });
    });
    Row("names.outer", F, [] {
        const Town t = MakeTown();
        std::string s = Set(Aura::FindObjectsWithOuter(t.maps)) + "\n  other: " + Set(Aura::FindObjectsWithOuter(t.other));
        for (const int most : { 6, 2, 1, 0, -1 }) s += "\n  at most " + N(most) + ": " + Set(Aura::FindObjectsWithOuter(t.maps, most));
        return s + "\n  nobody: " + Set(Aura::FindObjectsWithOuter(0)) + "\n  gone: " + Cut([&] { return Set(Aura::FindObjectsWithOuter(t.maps)); });
    });
    Row("names.instances", F, [] {
        MakeTown();
        std::string s;
        struct Ask { const char* label; const char* cls; bool exact; int most; bool newest; const char* name; std::vector<std::string> without; bool count; bool live; };
        const std::vector<Ask> asks = {
            { "part of the name", "coin", false, 50, false, "", {}, false, false }, { "the whole name", "COIN", true, 50, false, "", {}, false, false }, { "newest", "coin", false, 50, true, "", {}, false, false },
            { "two", "coin", false, 2, false, "", {}, false, false }, { "two newest", "coin", false, 2, true, "", {}, false, false }, { "two, all counted", "coin", false, 2, false, "", {}, true, false },
            { "six, all counted", "coin", false, 6, false, "", {}, true, false }, { "eight, all counted", "coin", false, 8, false, "", {}, true, false }, { "live", "coin", false, 50, false, "", {}, true, true }, { "one live", "coin", false, 1, false, "", {}, false, true },
            { "named", "coin", false, 50, false, "COIN_2", {}, true, false }, { "by name alone", "", false, 50, false, "coin", {}, true, false }, { "by name alone, exactly", "", true, 50, false, "coin", {}, true, false },
            { "without gold", "coin", false, 50, false, "", { "GoldCoin" }, true, false }, { "without gold, no count", "coin", false, 50, false, "", { "GoldCoin", "None" }, false, false }, { "without gold, two", "coin", false, 2, true, "", { "GoldCoin" }, true, false },
            { "without goldcoin", "coin", false, 50, false, "", { "goldcoin" }, true, false }, { "everything", "", false, 3, false, "", {}, true, false }, { "nothing", "nothing", false, 50, false, "", {}, true, false }, { "none", "coin", false, 0, false, "", {}, false, false },
        };
        for (const Ask& a : asks) s += "\n  " + std::string(a.label) + ": " + Set(Aura::FindInstancesByClass(a.cls, a.exact, a.most, a.newest, a.name, a.without, a.count, a.live));
        return s + "\n  gone: " + Cut([] { return Set(Aura::FindInstancesByClass("coin")); });
    });
    Row("names.derived", F, [] {
        const Town t = MakeTown();
        std::string s;
        const auto say = [&](const std::string& what, const std::function<Aura::SearchResultSet(int32_t*)>& f) {
            int32_t total = -7;
            const std::string counted = Set(f(&total)), plain = Set(f(nullptr));
            s += "\n  " + what + ": " + counted + (total == -7 ? "" : " (" + N(total) + ")") + (plain != counted ? "\n    not counted: " + plain : "");
        };
        for (const char* q : { "THING", "coin", "GoldCoin", "Bag", "Package", "Coi", "" }) say(q, [&](int32_t* n) { return Aura::FindInstancesDerivedFrom(q, 50, 0, n); });
        for (const int most : { 5, 4, 2, 0, -1 }) say("at most " + N(most), [&](int32_t* n) { return Aura::FindInstancesDerivedFrom("Thing", most, 0, n); });
        say("in the map", [&](int32_t* n) { return Aura::FindInstancesDerivedFrom("Thing", 50, t.maps, n); });
        say("one in the map", [&](int32_t* n) { return Aura::FindInstancesDerivedFrom("Thing", 1, t.maps, n); });
        say("under a default", [&](int32_t* n) { return Aura::FindInstancesDerivedFrom("Thing", 50, t.d, n); });
        say("in no level", [&](int32_t* n) { return Aura::FindActorsInLevel(0, 50, n); });
        s += "\n  gone: " + Cut([] { return Set(Aura::FindInstancesDerivedFrom("Thing")); });
        // A class that is its own parent, and a line of 70.
        Put(t.thing + DynOff::USTRUCT_SUPER, t.thing);
        say("a ring", [&](int32_t* n) { return Aura::FindInstancesDerivedFrom("Bag2", 50, 0, n); });
        uintptr_t c = Class("Root", 0x60);
        for (int i = 1; i < 70; ++i) { c = Class("Step" + N(i), 0x60, {}, c); if (i == 62 || i == 63 || i == 64) Put20(40 + i - 62, Obj(c, "At" + N(i))); }
        say("far below", [&](int32_t* n) { return Aura::FindInstancesDerivedFrom("Root", 50, 0, n); });
        return s;
    });
    Row("names.class-at", F, [] {
        const Town t = MakeTown();
        Put(t.coin + DynOff::UOBJECT_OUTER, t.maps);
        std::string s;
        for (const char* q : { "/Game/Maps.Coin", "/Game/Maps.Coin_2", "Coin", "/Game/Other.Coin", "" }) s += "\n  '" + std::string(q) + "': " + Which(Aura::FindClassByPath(q));
        return s;
    });
}

// ── the one object a class name stands for ───────────────────────────────────────────────────────────

static std::string Pick(const Aura::UserInstance& u) {
    static const char* const kinds[] = { "None", "Cancelled", "Live", "DebugCameraOwned", "ClassDefault", "PartialLive", "PartialDefault" };
    return std::string(kinds[static_cast<int>(u.pick)]) + " " + Which(u.obj) + (u.cls ? " of " + Ubel::GetName(u.cls) + (u.cls == Ubel::GetClass(u.obj) ? "" : " (another)") : "") + (u.scanned == Aura::GetCount() ? "" : " of " + N(u.scanned));
}
static std::string Picks(const char* q) {
    // The words of the log, once: the same question asked again must answer the same.
    const size_t before = g_warns.size();
    std::string s = "\n  '" + std::string(q) + "'\n    invoke: " + Pick(Aura::ResolveUserInstance(q)) + "\n    exact first: " + Pick(Aura::FindLiveInstanceOf(q))
        + "\n    state: " + Which(Aura::FindLiveOrDefaultOf(q)) + ", not a debug camera's: " + Which(Aura::FindLiveOrDefaultOf(q, "DebugCameraController"));
    for (size_t i = before; i < g_warns.size(); ++i) s += "\n    ! " + Tidy(g_warns[i]);
    const size_t again = g_warns.size();
    std::ignore = Aura::ResolveUserInstance(q); std::ignore = Aura::FindLiveInstanceOf(q); std::ignore = Aura::FindLiveOrDefaultOf(q); std::ignore = Aura::FindLiveOrDefaultOf(q, "DebugCameraController");
    if (g_warns.size() != again) s += "\n    and said again";
    return s;
}
static void PicksOf() {
    blk("PICKS: the one object a class name stands for");
    const auto forget = [] { Aura::s_lastPickAnswer.clear(); };
    Row("picks.town", F, [&] {
        forget(); MakeTown();
        std::string s;
        for (const char* q : { "Thing", "coin", "GoldCoin", "Bag", "Coi", "old", "ag", "Nothing", "" }) s += Picks(q);
        return s + "\n  gone: " + Cut([] { return Pick(Aura::ResolveUserInstance("Coin")) + " " + Which(Aura::FindLiveOrDefaultOf("Coin")); });
    });
    // One kind of object after the other taken away, and what stands in for it.
    Row("picks.less", F, [&] {
        forget();
        const Town t = MakeTown();
        std::string s;
        const auto say = [&](const char* what) { s += "\n " + std::string(what) + Picks("Coin") + Picks("Thing") + Picks("Coi"); };
        for (const int i : { 30, 31, 35 }) Slot(i, Aura::GetByIndex(i), 0, kGone);
        say("the coins are dying:");
        for (const int i : { 32, 33 }) Slot(i, Aura::GetByIndex(i), 0, kGone);
        say("the gold ones too:");
        for (const int i : { 30, 31, 32, 33, 35 }) Slot(i, 0, 0);
        say("none is left:");
        Slot(26, 0, 0);
        say("nor a default object:");
        for (const int i : { 27, 28, 39 }) Slot(i, 0, 0);
        say("nor its parts:");
        std::ignore = t;
        return s;
    });
    // What belongs to a debug camera: the thing itself, by outer, by owner; near and far.
    Row("picks.camera", F, [&] {
        forget();
        const uintptr_t actor = Class("Actor", 0x80, { P("ObjectProperty", "Owner", 0x40, 8) }), pc = Class("PlayerController", 0x80, {}, actor), cam = Class("DebugCameraController", 0x80, {}, pc), fly = Class("MyCamera", 0x80, {}, cam), cheat = Class("CheatManager", 0x40), hud = Class("HUD", 0x80, {}, actor), odd = Class("OddHUD", 0x80, { P("IntProperty", "Owner", 0x40, 4) });
        const uintptr_t c = Put20(20, Obj(fly, "Cam")), h = Put20(21, Obj(hud, "CamHud")), m = Put20(22, Obj(cheat, "CamCheat", c)), part = Put20(23, Obj(cheat, "CamExtension", m)), menu = Put20(24, Obj(hud, "CamMenu")), o = Put20(25, Obj(odd, "Odd"));
        Put(h + 0x40, c); Put(menu + 0x40, h); Put(o + 0x40, c);
        std::string s;
        const auto say = [&](const char* what) { s += "\n " + std::string(what); for (const char* q : { "PlayerController", "DebugCameraController", "MyCamera", "HUD", "CheatManager", "OddHUD", "Actor" }) s += Picks(q); };
        say("only the camera's:");
        const uintptr_t p = Put20(26, Obj(pc, "Player")), ph = Put20(27, Obj(hud, "PlayerHud"));
        Put20(28, Obj(cheat, "PlayerCheat", p));
        Put(ph + 0x40, p);
        say("and the player's:");
        std::ignore = part;
        // How far up an owner may be: 16 steps.
        s += "\n far up:";
        for (const bool outer : { true, false }) for (const int steps : { 15, 16, 17 }) {
            uintptr_t top = c;
            for (int i = 1; i < steps; ++i) { const uintptr_t n = Obj(outer ? cheat : hud, "Step", outer ? top : 0); if (!outer) Put(n + 0x40, top); top = n; }
            const uintptr_t deep = Class("Deep", 0x80, {}, hud), d = Obj(deep, "Deep", outer ? top : 0);
            if (!outer) Put(d + 0x40, top);
            Slot(29, d, 0);
            s += " " + N(steps) + (outer ? " outers " : " owners ") + Pick(Aura::ResolveUserInstance("Deep")) + ";";
        }
        // Rings, and links that do not read.
        const uintptr_t deep = Class("Loop", 0x80, {}, hud), d = Obj(deep, "Loop");
        Slot(29, d, 0);
        Put(d + 0x40, d); Put(d + DynOff::UOBJECT_OUTER, d);
        s += "\n its own owner: " + Pick(Aura::ResolveUserInstance("Loop"));
        Put<uintptr_t>(d + 0x40, 0x10); Put<uintptr_t>(d + DynOff::UOBJECT_OUTER, 0x10);
        s += "\n nobody's: " + Pick(Aura::ResolveUserInstance("Loop"));
        const uintptr_t bare = Obj(0, "Bare");
        Put(d + 0x40, bare); Put(d + DynOff::UOBJECT_OUTER, bare);
        s += "\n of something without a class: " + Pick(Aura::ResolveUserInstance("Loop"));
        return s;
    });
    Row("picks.template", F, [&] {   // what is a template, and whose
        const Town t = MakeTown();
        std::string s;
        const auto say = [&](const char* what, uintptr_t obj) {
            const Aura::TemplateInfo i = Aura::TemplateOf(obj);
            Aura::TemplateOuterMemo memo;
            const Aura::TemplateInfo j = Aura::TemplateOf(obj, memo), k = Aura::TemplateOf(obj, memo);
            s += "\n  " + std::string(what) + ": " + (i.kind == Aura::TemplateKind::None ? "no" : Aura::TemplateKindWire(i.kind)) + (i.owner ? " of " + At(i.owner) : "") + (j.kind == i.kind && k.kind == i.kind && j.owner == i.owner && k.owner == i.owner ? "" : " or not");
        };
        say("default", t.d); say("part", t.part); say("blueprint", t.tpl); say("coin", t.c0); say("nothing", 0);
        Put<uint32_t>(t.d + 8, 0); say("default by name", t.d); say("part of it", t.part);
        const uintptr_t flagged = Obj(t.coin, "Odd", t.maps); Put<uint32_t>(flagged + 8, 0x10); say("default by flag", flagged);
        const uintptr_t lone = Obj(t.coin, "Lone"); Put<uint32_t>(lone + 8, 0x20); say("template of nobody", lone);
        Put(lone + DynOff::UOBJECT_OUTER, lone); say("template of itself", lone);
        for (const int steps : { 15, 16, 17 }) { uintptr_t o = t.d; for (int i = 1; i < steps; ++i) o = Obj(t.bag, "Step", o); say((N(steps) + " under a default").c_str(), Obj(t.coin, "Deep", o)); }
        { const uintptr_t a = Obj(t.bag, "A"); Put(a + DynOff::UOBJECT_OUTER, a); say("in a ring", Obj(t.coin, "Deep", a)); }
        say("under what does not read", Obj(t.coin, "Deep", 0x10));
        return s;
    });
    // The player's own controller, when no chain leads to it.
    Row("picks.player", F, [&] {
        const uintptr_t actor = Class("Actor", 0x80), pc = Class("PlayerController", 0x80, { P("ObjectProperty", "Player", 0x40, 8) }, actor), cam = Class("DebugCameraController", 0x80, {}, pc), local = Class("LocalPlayer", 0x40), net = Class("NetConnection", 0x40);
        const uintptr_t me = Obj(Class("MyLocalPlayer", 0x40, {}, local), "Me"), you = Obj(net, "You");
        static const char* const kinds[] = { "None", "Cancelled", "LocalPlayer", "OtherPlayer", "NoPlayer" };
        std::string s;
        const auto say = [&](const char* what) { const auto r = Aura::ScanForLocalPlayerController(); s += "\n  " + std::string(what) + ": " + kinds[static_cast<int>(r.pick)] + " " + Which(r.pc); };
        say("none");
        const uintptr_t c = Put20(20, Obj(cam, "Cam")); say("a camera with no player");
        const uintptr_t idle = Put20(21, Obj(pc, "Idle")); Put20(22, Obj(pc, "Idle2")); say("one with no player");
        const uintptr_t far1 = Put20(23, Obj(pc, "Remote")); Put(far1 + 0x40, you); const uintptr_t far2 = Put20(24, Obj(pc, "Remote2")); Put(far2 + 0x40, you); say("another's");
        const uintptr_t old = Put20(25, Obj(pc, "Old"), 0, 0, kGone); Put(old + 0x40, me); say("a dying one of mine");
        const uintptr_t mine = Put20(26, Obj(pc, "Mine")); Put(mine + 0x40, me); say("mine");
        Put(c + 0x40, me); say("the camera is mine");
        s += "\n  gone: " + Cut([&] { const auto r = Aura::ScanForLocalPlayerController(); return std::string(kinds[static_cast<int>(r.pick)]) + " " + Which(r.pc); });
        std::ignore = idle;
        return s;
    });
}

// ── the list of classes, and which of them are noise ─────────────────────────────────────────────────

static std::string Listing(const Aura::ClassListResult& r) {
    std::string s = N(static_cast<int64_t>(r.results.size())) + " of " + N(r.totalClasses) + " in " + N(r.scannedObjects) + (r.truncated ? ", more" : "") + ":";
    for (const auto& c : r.results) s += "\n      " + N(c.heuristicScore) + " " + c.className + " : " + c.superName + " (" + c.classPath + ") " + N(c.propertyCount) + " fields, " + N(c.propertiesSize) + " bytes" + (Ubel::GetName(c.classAddr) == c.className ? "" : " (another)");
    return s;
}
static uintptr_t In(uintptr_t package, uintptr_t obj) { Put(obj + DynOff::UOBJECT_OUTER, package); return obj; }
static void Classes() {
    blk("CLASSES: the list of classes, what each is worth, and which are noise");
    Row("classes.worth", FU, [] {   // of one field, by its type
        std::string s;
        for (const char* t : { "FloatProperty", "DoubleProperty", "ArrayProperty", "IntProperty", "Int8Property", "Int16Property", "Int32Property", "Int64Property", "UInt16Property", "UInt32Property", "UInt64Property", "StructProperty", "ObjectProperty",
                                "ClassProperty", "WeakObjectProperty", "LazyObjectProperty", "SoftObjectProperty", "SoftClassProperty", "InterfaceProperty", "AssetObjectProperty", "AssetClassProperty", "MapProperty", "SetProperty", "EnumProperty", "BoolProperty",
                                "StrProperty", "TextProperty", "NameProperty", "ByteProperty", "OddProperty" }) s += " " + std::string(t) + "=" + N(Aura::GetFieldTypeWeight(t));
        s += "\n  below:";
        for (const char* t : { "", "Object", "Character", "MyPawn", "PlayerController", "AIController", "Controller", "PlayerState", "GameState", "GameStateBase", "GameMode", "GameInstance", "Actor", "INFO_ACTOR", "ActorComponent", "SceneComponent", "UserWidget", "Widget", "AnimInstance", "PrimaryDataAsset", "CharacterMovementComponent" })
            s += " '" + std::string(t) + "'=" + N(Aura::GetSuperClassBonus(t));
        s += "\n  sizes:";
        for (const int32_t size : { -1, 0, 1, 0x100, 0x101, 0x400, 0x401 }) for (const bool field : { false, true }) {
            ClassInfo c; c.PropertiesSize = size; c.SuperName = field ? "" : "Actor";
            if (field) { FieldInfo f; f.TypeName = "BoolProperty"; c.Fields.push_back(f); }
            s += " " + N(size) + (field ? "f=" : "=") + N(Aura::ComputeHeuristicScore(c));
        }
        ClassInfo bare; bare.PropertiesSize = 0x28; s += " bare=" + N(Aura::ComputeHeuristicScore(bare));
        return s;
    });
    const auto town = [] {
        const uintptr_t engine = Obj(Meta("Package"), "/Script/Engine"), game = Obj(Meta("Package"), "/Game/Hero"), umg = Obj(Meta("Package"), "/Script/UMG");
        const uintptr_t object = In(engine, Class("Object", 0x28)), actor = In(engine, Class("Actor", 0x200, { P("IntProperty", "Tick", 0x30, 4) }, object)), widget = In(umg, Class("UserWidget", 0x80, {}, object)), part = In(engine, Class("ActorComponent", 0x80, {}, object));
        const uintptr_t hero = In(game, Record("BlueprintGeneratedClass", "BP_Boss_C", 0x500, { P("FloatProperty", "Health", 0x300, 4), P("ArrayProperty", "Loot", 0x308, 16, P("IntProperty", "Loot", 0, 4)) }, actor, 8)), bar = In(game, Class("W_Bar_C", 0x90, { P("FloatProperty", "Percent", 0x80, 4) }, widget)), bag = In(game, Class("BP_Bag_C", 0x90, { P("ArrayProperty", "Items", 0x80, 16, P("IntProperty", "Items", 0, 4)) }, part));
        const uintptr_t twin = In(game, Class("Actor", 0x40, {}, object)), twinBar = In(game, Class("W_Bar_C", 0x90, {}, object));
        int at = 20;
        for (const uintptr_t c : { object, actor, widget, part, hero, bar, bag, bag }) Slot(at++, c, 0);
        Slot(at++, In(game, Struct("S_Stat", 8, 4, {})), 0);
        Slot(at++, In(game, Obj(Meta("Class"), "Default__Class")), 0);
        Slot(at++, In(game, Obj(hero, "Boss")), 0);
        Slot(at++, Edge(0, 0x10, "torn"), 0);
        Slot(at++, Obj(0, "Classless"), 0);
        Slot(40, twin, 0); Slot(41, twinBar, 0);
        return 0;
    };
    Row("classes.list", FU, [&] {
        town();
        std::string s = Listing(Aura::ListClasses(false)) + "\n  the game's: " + Listing(Aura::ListClasses(true));
        for (const int most : { 9, 8, 2, 0 }) s += "\n  at most " + N(most) + ": " + Listing(Aura::ListClasses(false, most));
        return s + "\n  gone: " + Cut([] { return Listing(Aura::ListClasses(false)); });
    });
    Row("classes.noise", F, [&] {
        town();
        const auto say = [](const std::vector<std::string>& names) { std::string s; for (const auto& v : Aura::ClassifyNoiseClasses(names)) s += "\n    " + v.className + (v.isNoise ? ": noise, " + v.reason : ": kept" + (v.reason.empty() ? "" : " though " + v.reason)); return s; };
        std::string s = say({ "W_Bar_C", "Actor", "UserWidget", "BP_Boss_C", "BP_Bag_C", "", "UserWidget", "Nothing", "S_Stat", "ActorComponent", "Object" });
        Slot(40, 0, 0); s += "\n  no namesake:" + say({ "Actor", "W_Bar_C" });
        Slot(41, 0, 0); s += "\n  nor the other:" + say({ "W_Bar_C", "Actor" });
        return s + "\n  none asked:" + say({}) + say({ "" }) + "\n  gone:" + Cut([&] { return say({ "Actor" }); });
    });
    Row("classes.walked", FU, [&] {
        town();
        const auto say = [](const std::vector<uintptr_t>& which) { std::string s; for (const ClassInfo& c : Aura::WalkClassesBatch(which)) s += " " + (c.Name.empty() ? "nobody" : c.Name) + "=" + N(static_cast<int64_t>(c.Fields.size())); return s; };
        std::vector<uintptr_t> all;
        for (int i = 20; i < 34; ++i) all.push_back(Aura::GetByIndex(i));
        return say(all) + ";" + say({}) + "; gone:" + Cut([&] { return say(all); });
    });
}

// ── functions: which there are, what they take, and what they touch ──────────────────────────────────

// Machine code in the program's own image, where a function's entry is looked for:
//   mov rax,[rcx+40h] / mov [rcx+48h],eax / mov eax,[rcx+7Ch] / ret
#pragma section(".fncode", execute, read)
// Outside ASan: a scan reads the whole section, and the bytes ASan would forbid after the array are in it.
__declspec(no_sanitize_address) __declspec(allocate(".fncode")) static const uint8_t kNativeBody[64] = { 0x48, 0x8B, 0x41, 0x40, 0x89, 0x41, 0x48, 0x8B, 0x41, 0x7C, 0xC3 };

struct Code {   // a function's bytecode, piece by piece
    std::vector<uint8_t> b;
    Code& Op(uint8_t x) { b.push_back(x); return *this; }
    Code& Ptr(uintptr_t p) { for (int i = 0; i < 8; ++i) b.push_back(static_cast<uint8_t>(p >> (8 * i))); return *this; }
    Code& Int(int32_t v) { for (int i = 0; i < 4; ++i) b.push_back(static_cast<uint8_t>(static_cast<uint32_t>(v) >> (8 * i))); return *this; }
    Code& Fill(int n) { while (n-- > 0) b.push_back(0x0B); return *this; }
};
static constexpr int kFuncAt = 0xE8;   // where these functions keep their entry
static int FlagsAt() { return DynOff::FunctionFlagsPrimaryFor(g_cachedUEVersion, false, DynOff::USTRUCT_PROPSSIZE, false, DynOff::bUseFProperty, false); }
static uintptr_t Fn(const char* name, uintptr_t owner, const std::vector<uintptr_t>& chain = {}, uint32_t flags = 0x400, const Code& code = {}) {
    const uintptr_t f = Obj(Meta("Function"), name, owner, 0x200);
    Members(f, chain);
    const uintptr_t head = owner ? Get(owner + DynOff::USTRUCT_CHILDREN) : 0;
    Put(f + DynOff::UFIELD_NEXT, head);
    if (owner) Put(owner + DynOff::USTRUCT_CHILDREN, f);
    Put<uint32_t>(f + FlagsAt(), flags);
    Put<uint8_t>(f + FlagsAt() + 4, static_cast<uint8_t>(chain.size()));
    Put<uint16_t>(f + FlagsAt() + 6, static_cast<uint16_t>(chain.size() * 8));
    if (!code.b.empty()) {
        const uintptr_t d = Data(code.b.size());
        memcpy(B(d), code.b.data(), code.b.size());
        Head(f + DynOff::USTRUCT_SCRIPT, d, static_cast<int32_t>(code.b.size()), static_cast<int32_t>(code.b.size()));
    }
    return f;
}
static uintptr_t Flagged(uintptr_t prop, uint64_t flags) { Put<uint64_t>(prop + (DynOff::bUseFProperty ? DynOff::FPROPERTY_FLAGS : DynOff::UPROPERTY_FLAGS), flags); return prop; }
static std::string Xrefs(const Aura::PropertyXrefResult& r) {
    std::string s = N(static_cast<int64_t>(r.xrefs.size())) + " from " + N(r.stats.functionsWithScript) + "/" + N(r.stats.functionsScanned) + " functions of " + N(r.stats.objectsTotal) + (r.stats.capHit ? ", full at " + N(r.stats.cap) : "") + (r.stats.deadlineHit ? ", cut short" : "");
    for (const auto& x : r.xrefs) s += "\n      " + x.funcFullName + " (" + x.funcName + (Ubel::GetName(x.funcAddr) == x.funcName ? "" : " another") + ") of " + (x.ownerClassAddr ? x.ownerClassName : "nobody" + x.ownerClassName) + ": " + x.kind + " x" + N(x.occurrences) + (x.writeCount ? ", " + N(x.writeCount) + " written" : "") + (x.eventName.empty() ? "" : " in " + x.eventName) + (x.ubergraphOffsets.empty() ? "" : " (offsets left)");
    return s;
}
static std::string Touched(const Aura::FunctionPropRefResult& r) {
    std::string s = r.method + " " + N(r.scriptBytes) + " bytes" + (r.unmappedAccesses ? ", " + N(r.unmappedAccesses) + " unmapped" : "") + (r.budgetHit ? ", cut short" : "");
    for (const auto& p : r.refs) s += "\n      " + p.name + ":" + p.type + " " + p.scope + " x" + N(p.occurrences) + (p.writeCount ? ", " + N(p.writeCount) + " written" : "") + (p.offset >= 0 ? " @" + N(p.offset) : "") + (p.confidence.empty() ? "" : " " + p.confidence) + (p.writeSites.empty() ? "" : " at +" + N(static_cast<int64_t>(p.writeSites[0] - reinterpret_cast<uintptr_t>(kNativeBody)))) + (p.sharedOffset ? " one of " + N(p.sharedOffset) : "");
    return s;
}
static void Functions() {
    blk("FUNCTIONS: which there are, what they take and what they touch");
    const auto list = [](const Aura::AllFunctionsResult& r) {
        std::string s = N(static_cast<int64_t>(r.entries.size())) + "/" + N(r.totalFunctions) + " from " + N(r.scannedClasses) + " classes of " + N(r.scannedObjects) + (r.truncated ? ", more" : "") + (r.aborted ? ", cut short" : "");
        for (const auto& f : r.entries) s += "\n      " + f.className + (Ubel::GetName(f.classAddr) == f.className ? "" : " (another)") + " : " + f.superName + " (" + f.classPath + ") " + f.funcName + (Ubel::GetName(f.funcAddr) == f.funcName ? "" : " (another)") + " flags " + N(f.functionFlags) + ", " + N(f.numParms) + " parameters, " + N(f.parmsSize) + " bytes, buffer " + N(f.bufferBytes);
        return s;
    };
    Row("functions.list", FU, [&] {
        const uintptr_t engine = Obj(Meta("Package"), "/Script/Engine"), game = Obj(Meta("Package"), "/Game/Hero");
        const uintptr_t actor = In(engine, Class("Actor", 0x200)), hero = In(game, Class("BP_Boss_C", 0x500, { P("FloatProperty", "Health", 0x300, 4) }, actor)), none = In(game, Class("BP_Idle_C", 0x40));
        Slot(20, actor, 0); Slot(21, hero, 0); Slot(22, none, 0); Slot(23, hero, 0);
        Slot(24, In(game, Obj(Meta("Class"), "Default__Class")), 0); Slot(25, Edge(0, 0x10, "torn"), 0); Slot(26, Obj(0, "Classless"), 0);
        Fn("Destroy", actor); Fn("Hit", hero, { Flagged(P("FloatProperty", "Amount", 0, 4), 0x80), Flagged(P("IntProperty", "ReturnValue", 8, 4), 0x480) }, 0x04000401); Fn("Idle", hero, {}, 0x800);
        std::string s = list(Aura::EnumerateAllFunctions(false, 100)) + "\n  the game's: " + list(Aura::EnumerateAllFunctions(true, 100));
        for (const int most : { 4, 3, 2, 1, 0 }) s += "\n  at most " + N(most) + ": " + list(Aura::EnumerateAllFunctions(false, most));
        return s + "\n  gone: " + Cut([&] { return list(Aura::EnumerateAllFunctions(false, 100)); });
    });
    // Which functions take a class, or give one: by each type a parameter can have.
    Row("functions.taking", FU, [&] {
        const uintptr_t want = Class("Item", 0x40), other = Class("Other", 0x40), holder = Class("Shop", 0x40);
        int at = 20;
        for (const char* t : { "StructProperty", "ObjectProperty", "ClassProperty", "WeakObjectProperty", "SoftObjectProperty", "SoftClassProperty", "InterfaceProperty", "LazyObjectProperty", "AssetObjectProperty", "AssetClassProperty", "IntProperty", "EnumProperty", "ByteProperty" })
            Slot(at++, Fn((std::string("Take") + t).c_str(), holder, { Flagged(P(t, "What", 0, 8, want), 0x80) }), 0);
        const auto item = [&](uint64_t flags) { return Flagged(P("ObjectProperty", "It", 0, 8, want), flags); };
        Slot(at++, Fn("Give", holder, { item(0x80), item(0x480) }), 0);
        Slot(at++, Fn("Make", holder, { Flagged(P("ObjectProperty", "It", 0, 8, other), 0x80), item(0x480) }), 0);
        Slot(at++, Fn("Local", holder, { item(0) }), 0);
        Slot(at++, Fn("LocalResult", holder, { item(0x400) }), 0);
        Slot(at++, Fn("OtherOne", holder, { Flagged(P("ObjectProperty", "It", 0, 8, other), 0x80) }), 0);
        Slot(at++, Fn("Nothing", holder), 0);
        Slot(at++, Fn("Nobodys", 0, { item(0x80) }), 0);
        const uintptr_t ring = item(0x80);   // its next is itself
        Put(ring + (DynOff::bUseFProperty ? DynOff::FFIELD_NEXT : DynOff::UFIELD_NEXT), ring);
        const uintptr_t round = Fn("Ring", holder); Put(round + (DynOff::bUseFProperty ? DynOff::USTRUCT_CHILDPROPS : DynOff::USTRUCT_CHILDREN), ring);
        Slot(at++, round, 0);
        const uintptr_t torn = item(0x80); Put<uintptr_t>(torn + (DynOff::bUseFProperty ? DynOff::FFIELD_NEXT : DynOff::UFIELD_NEXT), 0x10);
        const uintptr_t cut = Fn("Torn", holder); Put(cut + (DynOff::bUseFProperty ? DynOff::USTRUCT_CHILDPROPS : DynOff::USTRUCT_CHILDREN), torn);
        Slot(at++, cut, 0);
        std::vector<uintptr_t> many; for (int i = 0; i < 300; ++i) many.push_back(item(0x80));
        Slot(at++, Fn("Many", holder, many), 0);
        return Xrefs(Aura::FindFunctionsByClassParam(want, false, 100)) + "\n  another: " + Xrefs(Aura::FindFunctionsByClassParam(other, false, 100));
    });
    Row("functions.taking.how-many", F, [&] {
        const uintptr_t engine = Obj(Meta("Package"), "/Script/Engine"), game = Obj(Meta("Package"), "/Game/Hero"), want = In(game, Class("Item", 0x40)), a = In(engine, Class("Lib", 0x40)), b = In(game, Class("Shop", 0x40));
        const auto fn = [&](int at, const char* name, uintptr_t owner) { Slot(at, Fn(name, owner, { Flagged(P("ObjectProperty", "It", 0, 8, want), 0x80) }), 0); };
        fn(20, "InEngine", a); fn(21, "Buy", b); fn(22, "Sell", b); fn(23, "Nobodys", 0); Slot(24, Edge(0, 0x10, "torn"), 0); Slot(25, Obj(0, "Classless"), 0);
        std::string s = "the game's: " + Xrefs(Aura::FindFunctionsByClassParam(want, true, 100));
        for (const int most : { 4, 3, 1, 0, -1 }) s += "\n  at most " + N(most) + ": " + Xrefs(Aura::FindFunctionsByClassParam(want, false, most));
        return s + "\n  of nothing: " + Xrefs(Aura::FindFunctionsByClassParam(0, false, 100)) + "\n  gone: " + Cut([&] { return Xrefs(Aura::FindFunctionsByClassParam(want, false, 100)); });
    });
    // The bytecode forms of reading and writing a field.
    struct Form { const char* label; std::function<Code(uintptr_t x, uintptr_t y)> code; };
    const std::vector<Form> forms = {
        { "instance", [](uintptr_t x, uintptr_t) { return Code().Fill(3).Op(0x01).Ptr(x).Op(0x16); } },
        { "local", [](uintptr_t x, uintptr_t) { return Code().Fill(3).Op(0x00).Ptr(x).Op(0x16); } },
        { "default", [](uintptr_t x, uintptr_t) { return Code().Fill(3).Op(0x02).Ptr(x).Op(0x16); } },
        { "out", [](uintptr_t x, uintptr_t) { return Code().Fill(3).Op(0x48).Ptr(x).Op(0x16); } },
        { "sparse", [](uintptr_t x, uintptr_t) { return Code().Fill(3).Op(0x6C).Ptr(x).Op(0x16); } },
        { "member", [](uintptr_t x, uintptr_t) { return Code().Fill(3).Op(0x42).Ptr(x).Op(0x16); } },
        { "frame", [](uintptr_t x, uintptr_t) { return Code().Fill(3).Op(0x64).Ptr(x).Op(0x16); } },
        { "let", [](uintptr_t x, uintptr_t y) { return Code().Op(0x0F).Ptr(x).Op(0x01).Ptr(x).Op(0x01).Ptr(y); } },
        { "let-other", [](uintptr_t x, uintptr_t y) { return Code().Op(0x0F).Ptr(y).Op(0x01).Ptr(y).Op(0x01).Ptr(x); } },
        { "let-no-property", [](uintptr_t x, uintptr_t) { return Code().Op(0x0F).Ptr(5).Op(0x01).Ptr(x).Op(0x16); } },
        { "let-late", [](uintptr_t x, uintptr_t y) { return Code().Fill(2).Op(0x0F).Ptr(y).Op(0x48).Ptr(x).Op(0x16); } },
        { "let-bool", [](uintptr_t x, uintptr_t) { return Code().Op(0x14).Op(0x01).Ptr(x).Op(0x27); } },
        { "let-multicast", [](uintptr_t x, uintptr_t) { return Code().Op(0x43).Op(0x00).Ptr(x).Op(0x27); } },
        { "let-delegate", [](uintptr_t x, uintptr_t) { return Code().Op(0x44).Op(0x02).Ptr(x).Op(0x27); } },
        { "let-object", [](uintptr_t x, uintptr_t) { return Code().Op(0x5F).Op(0x48).Ptr(x).Op(0x27); } },
        { "let-weak", [](uintptr_t x, uintptr_t) { return Code().Op(0x60).Op(0x6C).Ptr(x).Op(0x27); } },
        { "let-bool-member", [](uintptr_t x, uintptr_t) { return Code().Op(0x14).Op(0x42).Ptr(x).Op(0x01).Ptr(1); } },
        { "context", [](uintptr_t x, uintptr_t y) { return Code().Op(0x19).Op(0x01).Ptr(y).Int(9).Ptr(x).Op(0x01).Ptr(x).Op(0x16); } },
        { "twice", [](uintptr_t x, uintptr_t) { return Code().Fill(1).Op(0x01).Ptr(x).Op(0x01).Ptr(x).Op(0x16); } },
        { "local-then-instance", [](uintptr_t x, uintptr_t) { return Code().Op(0x00).Ptr(x).Op(0x16).Op(0x01).Ptr(x).Op(0x14).Op(0x01).Ptr(x); } },
        { "named-only", [](uintptr_t x, uintptr_t y) { return Code().Op(0x0F).Ptr(x).Op(0x42).Ptr(y).Op(0x16); } },
        { "at-start", [](uintptr_t x, uintptr_t) { return Code().Ptr(x).Op(0x16).Fill(9); } },
        { "at-end", [](uintptr_t x, uintptr_t) { return Code().Fill(3).Op(0x01).Ptr(x); } },
        { "cut-off", [](uintptr_t x, uintptr_t) { Code c = Code().Fill(3).Op(0x01).Ptr(x); c.b.pop_back(); return c; } },
        { "no-operation", [](uintptr_t x, uintptr_t) { return Code().Fill(3).Op(0x33).Ptr(x).Op(0x16); } },
        { "both", [](uintptr_t x, uintptr_t y) { return Code().Op(0x01).Ptr(y).Op(0x01).Ptr(y).Op(0x16).Op(0x00).Ptr(x).Op(0x14).Op(0x01).Ptr(x); } },
    };
    for (const Form& f : forms)
        Row(std::string("functions.form.") + f.label, FU, [&] {
            const uintptr_t x = P("IntProperty", "X", 0x30, 4), y = P("FloatProperty", "Y", 0x34, 4), c = Class("BP_Code_C", 0x40, { x, y }), fn = Fn("Run", c, {}, 0x800, f.code(x, y));
            Slot(20, fn, 0);
            return "X: " + Xrefs(Aura::FindPropertyXrefs(x, false, 100)) + "\n  Y: " + Xrefs(Aura::FindPropertyXrefs(y, false, 100)) + "\n  touched: " + Touched(Aura::WalkFunctionPropertyRefs(fn));
        });
    Row("functions.xrefs", F, [&] {
        const uintptr_t engine = Obj(Meta("Package"), "/Script/Engine"), game = Obj(Meta("Package"), "/Game/Hero"), x = P("IntProperty", "X", 0x30, 4);
        const uintptr_t lib = In(engine, Class("Lib", 0x40)), hero = In(game, Class("BP_Boss_C", 0x40, { x }));
        const Code read = Code().Fill(2).Op(0x01).Ptr(x).Op(0x16);
        Slot(20, Fn("InEngine", lib, {}, 0x800, read), 0); Slot(21, Fn("One", hero, {}, 0x800, read), 0); Slot(22, Fn("Two", hero, {}, 0x800, read), 0); Slot(23, Fn("Nobodys", 0, {}, 0x800, read), 0); Slot(24, Fn("Native", hero), 0);
        const uintptr_t lost = Fn("Lost", hero, {}, 0x800, read), huge = Fn("Huge", hero, {}, 0x800, read), minus = Fn("Minus", hero, {}, 0x800, read);
        Put(lost + DynOff::USTRUCT_SCRIPT, Edge(4, 4, "script") - 4); Put<int32_t>(huge + DynOff::USTRUCT_SCRIPT + 8, (1 << 22) + 1); Put<int32_t>(minus + DynOff::USTRUCT_SCRIPT + 8, -1);
        Slot(25, lost, 0); Slot(26, huge, 0); Slot(27, minus, 0); Slot(28, Edge(0, 0x10, "torn"), 0); Slot(29, Obj(0, "Classless"), 0);
        std::string s = Xrefs(Aura::FindPropertyXrefs(x, false, 100)) + "\n  the game's: " + Xrefs(Aura::FindPropertyXrefs(x, true, 100));
        for (const int most : { 4, 3, 1, 0, -1 }) s += "\n  at most " + N(most) + ": " + Xrefs(Aura::FindPropertyXrefs(x, false, most));
        for (const uintptr_t f : { lost, huge, minus, uintptr_t{ 0 } }) s += "\n  touched: " + Touched(Aura::WalkFunctionPropertyRefs(f));
        return s + "\n  of nothing: " + Xrefs(Aura::FindPropertyXrefs(0, false, 100)) + "\n  gone: " + Cut([&] { return Xrefs(Aura::FindPropertyXrefs(x, false, 100)); });
    });
    // An event graph holds the code of every event; the stubs say where each begins.
    Row("functions.events", F, [&] {
        const uintptr_t x = P("IntProperty", "X", 0x30, 4), c = Class("BP_Boss_C", 0x40, { x });
        Code body;
        const std::vector<int> spots = { 5, 40, 60, 100, 140 };
        for (const int at : spots) { body.Fill(at - 1 - static_cast<int>(body.b.size())); body.Op(0x01).Ptr(x); }
        body.Fill(20);
        const uintptr_t graph = Fn("ExecuteUbergraph_BP_Boss", c, {}, 0x800, body);
        const auto stub = [&](const char* name, int32_t entry, uint8_t call = 0x46, uint8_t constant = 0x1D, uintptr_t to = 0, int cut = 0) { Code k = Code().Op(call).Ptr(to ? to : graph).Op(constant).Int(entry).Op(0x16); while (cut-- > 0) k.b.pop_back(); return Fn(name, c, {}, 0x800, k); };
        stub("ReceiveTick", 90); stub("ReceiveBeginPlay", 10); stub("ReceiveHit", 50, 0x1C);
        stub("NoCall", 0, 0x45); stub("NoConstant", 0, 0x46, 0x1E); stub("OtherGraph", 0, 0x46, 0x1D, c); stub("TooShort", 0, 0x46, 0x1D, 0, 2); Fn("Native", c);
        const uintptr_t lost = stub("Lost", 0); Put(lost + DynOff::USTRUCT_SCRIPT, Edge(4, 4, "script") - 4);
        Slot(20, graph, 0);
        std::string s = Xrefs(Aura::FindPropertyXrefs(x, false, 100));
        for (const auto& e : Aura::BuildUbergraphEntryTable(c, graph)) s += "\n    " + N(e.first) + " " + e.second;
        s += "\n  nobody's: " + N(static_cast<int64_t>(Aura::BuildUbergraphEntryTable(0, graph).size())) + N(static_cast<int64_t>(Aura::BuildUbergraphEntryTable(c, 0).size()));
        stub("TooShortByOne", 0, 0x46, 0x1D, 0, 1); s += "\n  whole to the last byte: " + N(static_cast<int64_t>(Aura::BuildUbergraphEntryTable(c, graph).size()));
        return s;
    });
    // What compiled code touches, read from the machine code itself.
    Row("functions.native", FU, [&] {
        std::string s;
        for (const int others : { 6, 7 }) for (const int wrong : { 0, 1, 2 }) {
            Aura::ResetUFunctionFuncDetection();
            const uintptr_t c = Class("Boss", 0x80, { P("ObjectProperty", "Target", 0x40, 8), P("IntProperty", "Count", 0x48, 4) });
            const uintptr_t fn = Fn("Update", c), script = Fn("Script", c, {}, 0x800), unknown = Fn("Unknown", c, {}, 0), nobody = Fn("Nobodys", 0);
            int at = 20;
            const uintptr_t code = reinterpret_cast<uintptr_t>(kNativeBody);
            for (const uintptr_t f : { fn, script, unknown, nobody }) { Put(f + kFuncAt, code); Slot(at++, f, 0); }
            for (int i = 4; i < others + 1; ++i) { const uintptr_t f = Fn(("More" + N(i)).c_str(), c); if (i - 4 >= wrong) Put(f + kFuncAt, code); Slot(at++, f, 0); }
            while (at < 32) Slot(at++, 0, 0);
            s += "\n " + N(others + 1) + " functions, " + N(wrong) + " without code: entry " + (Aura::GetFunctionCodeAddr(fn) == code ? "found" : "not found") + " at " + N(DynOff::UFUNCTION_FUNC) + ", of a script " + (Aura::GetFunctionCodeAddr(script) ? "found" : "none") + ", of none " + N(static_cast<int64_t>(Aura::GetFunctionCodeAddr(0)));
            if (wrong) continue;
            for (const uintptr_t f : { fn, script, unknown, nobody }) s += "\n  touched: " + Touched(Aura::WalkFunctionPropertyRefs(f));
            Put<uintptr_t>(fn + kFuncAt, 0x10); s += "\n  no code: " + Touched(Aura::WalkFunctionPropertyRefs(fn));
        }
        Aura::ResetUFunctionFuncDetection();
        return s;
    });
    // Which function a piece of code is: every function's entry, sorted.
    Row("functions.index", F, [] {
        const uintptr_t c = Class("BP_Native_C", 0x80), code = reinterpret_cast<uintptr_t>(kNativeBody);
        std::string s;
        int at = 20;
        const auto put = [&](const char* kind, const char* name, uintptr_t entry) {
            const uintptr_t f = Fn(name, c);
            Put(f + Grimoire::OFF_UOBJECT_CLASS, Meta(kind)); Put(f + kFuncAt, entry); Slot(at++, f, 0);
            return f;
        };
        std::map<uintptr_t, const char*> who;
        who[put("Function", "Second", code + 8)] = "Second"; who[put("DelegateFunction", "First", code)] = "First"; who[put("SparseDelegateFunction", "Third", code + 16)] = "Third";
        who[put("Function", "Shares", code + 8)] = "Shares"; who[put("Function", "NoEntry", 0)] = "NoEntry"; who[put("Function", "InData", reinterpret_cast<uintptr_t>(g_header))] = "InData";
        who[put("Function", "InHeap", Data(16))] = "InHeap"; who[put("Function", "Low", 0x10)] = "Low"; who[put("Package", "NoFunction", code + 24)] = "NoFunction";
        for (int i = 0; i < 24; ++i) who[put("Function", "Common", code + 32)] = "Common";
        const uintptr_t noClass = Obj(Meta("Function"), "NoClass"); Put<uintptr_t>(noClass + Grimoire::OFF_UOBJECT_CLASS, 0); Slot(at++, noClass, 0);
        std::vector<Aura::CodeEntry> index;
        Aura::CodeIndexStats st;
        const auto show = [&](bool whole) {
            s += "\n " + N(static_cast<int64_t>(index.size())) + " entries of " + N(static_cast<int64_t>(st.functions)) + " functions in " + N(static_cast<int64_t>(st.objects)) + " objects" + (whole ? "" : ", cut short") + (st.totalMicros < st.codeMicros ? ", the part took longer than the whole" : "");
            for (const auto& e : index) if (std::string(who[e.ufunc]) != "Common") s += "\n   +" + N(static_cast<int64_t>(e.code - code)) + " " + who[e.ufunc];
            for (const int off : { 0, 8, 16, 24, 32, 40 }) { uintptr_t f = 0; const size_t n = Aura::LookupCodeEntry(index, code + static_cast<uintptr_t>(off), f); s += "\n   at +" + N(off) + ": " + N(static_cast<int64_t>(n)) + (f ? std::string(" ") + who[f] : ""); }
        };
        DynOff::UFUNCTION_FUNC = kFuncAt; DynOff::bUFunctionFuncDetected = true;
        show(Aura::CollectCodeEntries(index, &st));
        st = {};
        show(Aura::CollectCodeEntries(index));
        Tot::g_perCommand.store(true); const bool whole = Aura::CollectCodeEntries(index, &st); Tot::g_perCommand.store(false);
        show(whole);
        Aura::ResetUFunctionFuncDetection();
        return s;
    });
}

// ── where the pool keeps its table and its counts ───────────────────────────────────────────────────

static std::string Slots5(const Aura::ArrayLayout& l) {
    const auto x = [](int v) { return v < 0 ? std::string("-") : N(v); };
    return "objects " + x(l.objectsOffset) + ", most " + x(l.maxElementsOffset) + ", count " + x(l.numElementsOffset) + ", most chunks " + x(l.maxChunksOffset) + ", chunks " + x(l.numChunksOffset);
}
// What a header with these values is taken for.
static std::string Taken4(uintptr_t header) {
    const size_t before = g_warns.size();
    Aura::s_isFlat = false;
    const bool ok = Aura::DetectLayout(header);
    std::string s = (ok ? "" : "refused: ") + Slots5(Aura::s_layout) + (Aura::s_isFlat ? ", flat" : "") + (Aura::s_presetIsFlat != Aura::s_isFlat ? " (not agreed)" : "") + (Aura::s_hintItemStride ? ", items of " + N(Aura::s_hintItemStride) + " from " + N(Aura::s_hintItemObjOff) : "");
    for (size_t i = before; i < g_warns.size(); ++i) s += "\n      ! " + Tidy(g_warns[i]);
    return s;
}
struct Counts { int32_t num = 70000, max = 0x200000, chunks = 2, maxChunks = 32; };
static uintptr_t Table(int chunks = 2) {
    const uintptr_t t = Data(0x100);
    for (int i = 0; i < chunks; ++i) Put(t + 8u * static_cast<uintptr_t>(i), Data(0x100));
    return t;
}
static uintptr_t Written(const Aura::ArrayLayout& l, const Counts& c, uintptr_t table) {
    const uintptr_t h = Data(0x80);
    Put(h + static_cast<uintptr_t>(l.objectsOffset), table);
    Put(h + static_cast<uintptr_t>(l.maxElementsOffset), c.max); Put(h + static_cast<uintptr_t>(l.numElementsOffset), c.num);
    if (l.maxChunksOffset >= 0) Put(h + static_cast<uintptr_t>(l.maxChunksOffset), c.maxChunks);
    if (l.numChunksOffset >= 0) Put(h + static_cast<uintptr_t>(l.numChunksOffset), c.chunks);
    return h;
}
static void Layouts() {
    blk("LAYOUTS: where the pool keeps its table and its counts");
    const auto Own = [](const std::string& label, const std::function<std::string()>& body) {
        Row(label, F, body);
        Aura::SetPackedConsts(3, 0x3FFF, false, 0x0C);
        Aura::InitWithExtendedLayout(reinterpret_cast<uintptr_t>(g_header), 24);
    };
    Own("layouts.known", [] {   // each of the known ones, whole and as a table whose first chunk is not there yet
        std::string s;
        const auto say = [&](const Aura::LayoutPreset& p) {
            Counts c;
            if (p.layout.numChunksOffset < 0) c.max = 100000;
            s += "\n  " + std::string(p.name) + ": " + Taken4(Written(p.layout, c, Table()));
            const std::string empty = Taken4(Written(p.layout, c, Data(0x100)));
            s += "\n    no chunk yet: " + empty;
        };
        for (const auto& p : Aura::s_chunkedPresets) say(p);
        for (const auto& p : Aura::s_ue4ExtendedPresets) say(p);
        for (const auto& p : Aura::s_flatPresets) say(p);
        return s;
    });
    Own("layouts.counts", [] {   // which counts a chunked array can have
        std::string s;
        const Aura::ArrayLayout l = Aura::s_chunkedPresets[0].layout;
        const auto say = [&](const char* what, const Counts& c) { s += "\n  " + std::string(what) + " " + N(c.num) + "/" + N(c.max) + " in " + N(c.chunks) + "/" + N(c.maxChunks) + ": " + (Aura::ValidateChunkedLayout(Written(l, c, Table(8)), l) ? "yes" : "no"); };
        say("stock", {});
        for (const int32_t n : { 0xFFF, 0x1000, 0x1001 }) say("few", { n, 0x200000, 1, 32 });
        for (const int32_t n : { 0x3FFFFF, 0x400000, 0x400001 }) say("many", { n, 0x1000000, n / 0x80000 + 1, 32 });
        say("more than fit", { 0x200010, 0x200000, 33, 32 });
        for (const int32_t n : { 0x2000000, 0x2000010 }) say("ceiling", { 70000, n, 1, 64 });
        for (const int n : { 0, 1, 2, 3 }) say("chunks", { 70000, 0x200000, n, 32 });
        for (const int n : { 19, 20, 21 }) say("chunks", { 0x10000 * (n - 1) + 5, 0x200000, n, 32 });
        for (const int n : { 5, 6 }) say("most chunks", { 70000, 0x10000 * n, 2, n });
        for (const int n : { 0x5FF, 0x600 }) say("most chunks", { 0x4005, 0x5000 * n, 1, n });
        for (const int n : { 0x3FF, 0x400, 0x401 }) say("most chunks", { 0x4005, 0x8000 * n, 1, n });
        for (const int32_t per : { 0x7FF0, 0x8000, 0x8008, 0x8010, 0x80000, 0x80010 }) say("a chunk of", { 0x4005, per * 8, 1, 8 });
        say("most is odd", { 70000, 0x200008, 2, 32 }); say("most is no whole number of chunks", { 70000, 0x200000, 2, 31 });
        say("a chunk exactly", { 0x10000, 0x200000, 2, 32 }); say("a chunk exactly", { 0x10000, 0x200000, 1, 32 }); say("a chunk less one", { 0xFFFF, 0x200000, 1, 32 });
        return s;
    });
    Own("layouts.tables", [] {   // what the table may be
        std::string s;
        const Aura::ArrayLayout l = Aura::s_chunkedPresets[0].layout;
        const auto say = [&](const char* what, uintptr_t table, const Counts& c = {}) { s += "\n  " + std::string(what) + ": " + (Aura::ValidateChunkedLayout(Written(l, c, table), l) ? "yes" : "no"); };
        say("none", 0); say("a small number", 0x1000); say("not to be read", 0x7FF000000000ull); say("in the image", reinterpret_cast<uintptr_t>(g_items));
        { const uintptr_t t = Table(8); Put<uintptr_t>(t, 0x1000); say("first chunk a small number", t); }
        for (const int bad : { 1, 4, 5 }) for (const int chunks : { 2, 5, 6 }) { const uintptr_t t = Table(8); Put<uintptr_t>(t + 8u * static_cast<uintptr_t>(bad), 0x1000); say(("chunk " + N(bad) + " of " + N(chunks) + " a small number").c_str(), t, { 0x10000 * (chunks - 1) + 5, 0x200000, chunks, 32 }); }
        { const uintptr_t t = Table(8); Put<uintptr_t>(t + 8, 0); say("second chunk not there", t); }
        { const uintptr_t t = Edge(0, 8, "short table"); Put(t, Data(16)); say("a table of one, said to have two", t); say("a table of one", t, { 5000, 0x200000, 1, 32 }); }
        { const uintptr_t t = Table(1); const uintptr_t h = Written(l, {}, t); Put(t, Get(h + 0x10)); s += "\n  its first entry is the counts themselves: " + std::string(Aura::ValidateChunkedLayout(h, l) ? "yes" : "no"); }
        for (const size_t left : { size_t{ 0x10 }, size_t{ 0x14 }, size_t{ 0x18 }, size_t{ 0x1C } }) { const uintptr_t h = Edge(0, left, "short header"); const uintptr_t whole = Written(l, {}, Table()); memcpy(B(h), B(whole), left); s += "\n  a header of " + N(static_cast<int64_t>(left)) + ": " + (Aura::ValidateChunkedLayout(h, l) ? "yes" : "no"); }
        return s;
    });
    // Counts that do not agree with each other: the looser rules, each with its floor, its ceiling and its look-alikes.
    Own("layouts.loose", [] {
        std::string s;
        const auto say = [&](const std::string& what, const std::function<void(uintptr_t)>& write) { const uintptr_t h = Data(0x80); write(h); s += "\n  " + what + ": " + Taken4(h); };
        const auto put = [](uintptr_t h, std::initializer_list<std::pair<int, int32_t>> v) { for (const auto& [at, x] : v) Put(h + static_cast<uintptr_t>(at), x); };
        for (const int32_t n : { 0xFFF, 0x1000, 70000 }) say("first, " + N(n), [&](uintptr_t h) { Put(h, Table()); put(h, { { 0x14, n }, { 0x10, 100001 } }); });
        say("first, as many as fit", [&](uintptr_t h) { Put(h, Table()); put(h, { { 0x14, 70001 }, { 0x10, 70001 } }); });
        say("first, more than fit", [&](uintptr_t h) { Put(h, Table()); put(h, { { 0x14, 70001 }, { 0x10, 70000 } }); });
        say("first, past all sense", [&](uintptr_t h) { Put(h, Table()); put(h, { { 0x14, Grimoire::SANITY_MAX_UOBJECTS + 1 }, { 0x10, 0x7FFFFFFF } }); });
        say("first, no table", [&](uintptr_t h) { put(h, { { 0x14, 70000 }, { 0x10, 100001 } }); });
        for (const int32_t n : { 0xFFF, 0x1000, 70000 }) say("second, " + N(n), [&](uintptr_t h) { Put(h + 0x10, Table()); put(h, { { 4, n }, { 8, 3 }, { 12, 1 } }); });
        say("second, all chunks", [&](uintptr_t h) { Put(h + 0x10, Table()); put(h, { { 4, 70000 }, { 8, 1 }, { 12, 1 } }); });
        say("second, more chunks than fit", [&](uintptr_t h) { Put(h + 0x10, Table()); put(h, { { 4, 70000 }, { 8, 1 }, { 12, 2 } }); });
        say("second, no chunks", [&](uintptr_t h) { Put(h + 0x10, Table()); put(h, { { 4, 70000 }, { 8, 1 }, { 12, 0 } }); });
        say("second, no table", [&](uintptr_t h) { put(h, { { 4, 70000 }, { 8, 3 }, { 12, 1 } }); });
        for (const int32_t n : { 0xFFF, 0x1000, 70000 }) say("5.8, " + N(n), [&](uintptr_t h) { Put(h, Table()); put(h, { { 8, n }, { 12, 0x200000 }, { 0x10, 5 }, { 0x14, 32 } }); });
        say("5.8, more chunks than fit", [&](uintptr_t h) { Put(h, Table()); put(h, { { 8, 70000 }, { 12, 0x200000 }, { 0x10, 33 }, { 0x14, 32 } }); });
        say("5.8, no whole chunks", [&](uintptr_t h) { Put(h, Table()); put(h, { { 8, 70000 }, { 12, 0x200001 }, { 0x10, 5 }, { 0x14, 32 } }); });
        for (const int32_t per : { 0x7FFF, 0x8000, 0x80000, 0x80001 }) say("5.8, a chunk of " + N(per), [&](uintptr_t h) { Put(h, Table()); put(h, { { 8, 0x4000 }, { 12, per * 4 }, { 0x10, 3 }, { 0x14, 4 } }); });
        say("5.8, table of nothing", [&](uintptr_t h) { Put(h, Data(0x100)); put(h, { { 8, 70000 }, { 12, 0x200000 }, { 0x10, 5 }, { 0x14, 32 } }); });
        for (const int32_t n : { 0xFFF, 0x1000, 70000 }) say("UE4, " + N(n), [&](uintptr_t h) { Put(h + 0x10, Table()); put(h, { { 0x1C, n }, { 0x18, 100001 }, { 0x20, 1 }, { 0x24, 9 } }); });
        say("UE4, more than fit", [&](uintptr_t h) { Put(h + 0x10, Table()); put(h, { { 0x1C, 70001 }, { 0x18, 70000 } }); });
        say("UE4, no table", [&](uintptr_t h) { put(h, { { 0x1C, 70000 }, { 0x18, 100001 } }); });
        for (const int32_t n : { 0, 1, 70000 }) say("UE5, " + N(n), [&](uintptr_t h) { Put(h + 0x10, Table()); put(h, { { 0x24, n }, { 0x20, 100001 } }); });
        say("UE5, as many as fit", [&](uintptr_t h) { Put(h + 0x10, Table()); put(h, { { 0x24, 70001 }, { 0x20, 70001 } }); });
        say("UE5, more than fit", [&](uintptr_t h) { Put(h + 0x10, Table()); put(h, { { 0x24, 70001 }, { 0x20, 70000 } }); });
        for (const int32_t n : { 0x2000000, 0x2000001 }) say("UE5, room for " + N(n), [&](uintptr_t h) { Put(h + 0x10, Table()); put(h, { { 0x24, 70001 }, { 0x20, n } }); });
        say("UE5, no table", [&](uintptr_t h) { put(h, { { 0x24, 70001 }, { 0x20, 100001 } }); });
        say("nothing", [](uintptr_t) {});
        return s;
    });
}

struct Block { const char* name; void (*run)(); };
static const Block kBlocks[] = { { "values", Values }, { "flags", Flags }, { "holes", Holes }, { "snapshot", Snapshots }, { "asked", Asked }, { "broken", Broken }, { "native", Native }, { "references", References }, { "containers", Containers }, { "addresses", Addresses },
                                { "paths", Paths }, { "subsystems", Subsystems }, { "relations", Relations }, { "properties", Properties }, { "deep", DeepProperties }, { "previews", Previews }, { "names", Names }, { "picks", PicksOf }, { "classes", Classes }, { "functions", Functions }, { "groups", Groups }, { "next", Next }, { "held", Held }, { "refined", Refined }, { "threads", Threads }, { "layouts", Layouts }, { "items", Items } };

int main(int argc, char** argv) {
    printf("aura_search_test\n\n");
    AsanControl();
    BuildWorld();
    const std::string want = argc > 1 ? argv[1] : "";
    for (const Block& b : kBlocks)
        if (want.empty() || want == b.name) b.run();
    WriteRows();
    printf("\n%d checks, %d failure(s)\n", g_pass + g_fail, g_fail);
    return g_fail == 0 ? 0 : 1;
}
