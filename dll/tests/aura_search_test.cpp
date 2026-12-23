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

#include "../src/Aura.cpp"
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
static uintptr_t Leaf(const Kind& k, const char* name, int32_t off, uintptr_t meta) { return P(k.prop, name, off, k.size, meta); }

// `where`: which of the places, in this order; empty means all.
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
static Aura::ValueScanResult Look(const Search& q) {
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
    if (multi) {
        if (two) check("both ends parse", Radar::BuildNumericBetweenTargets(q.dt, q.text, q.text2, many, many2));
        else check("the numbers parse", Radar::BuildNumericTargets(q.dt, q.text, many, Radar::RoundMode::Round, q.st));
    } else if (!text) {
        check("the value parses", parse(q.text, a));
        if (two) check("the other parses", parse(q.text2, b));
    }
    return Aura::ScanForValue(q.dt, q.st, text || multi ? nullptr : a, two && !multi ? b : nullptr, q.gameOnly, q.most, Radar::RoundMode::Round, text ? q.text : "", q.match,
                              multi ? &many : nullptr, multi && two ? &many2 : nullptr, q.parallel, q.batch, q.deep, q.native, q.align, q.newest, 0, q.noNoise);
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
        Put<int32_t>(Meta("Package") + DynOff::USTRUCT_PROPSSIZE, DynOff::UOBJECT_OUTER + 9);   // the world's packages: nothing of their own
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
    const auto field = [](const Aura::SnapshotField& f) { return " " + f.name + ":" + f.type + "@" + N(f.offset) + "=" + f.hex; };
    for (const Aura::SnapshotObject& o : r.objects) {
        Line l;
        l.s = "\n    #" + N(o.index) + " " + o.className + " " + o.name + " in " + o.outerClassName + " " + o.path;
        l.Ptr("at", o.addr); l.Yes("cut", o.arraysCut);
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
    Row("snapshot.native", FU, [&] { Keep(Int(), "direct hole"); Capture q; q.native = true; q.gameOnly = true; return Taken(q); });
    Row("snapshot.native-only", F, [&] {   // a class that declares nothing
        const uintptr_t cls = Class("BP_Bare_C", 0x40), obj = Obj(cls, "Bare");
        Put<int32_t>(obj + 0x30, 4242);
        Slot(20, obj, 0);
        Capture q; q.native = true; q.gameOnly = true;
        return Taken(q);
    });
}

struct Block { const char* name; void (*run)(); };
static const Block kBlocks[] = { { "values", Values }, { "flags", Flags }, { "holes", Holes }, { "snapshot", Snapshots } };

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
