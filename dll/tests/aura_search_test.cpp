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
    std::vector<std::string> labels;
    Reset(true);
    for (const Tie& t : Ties()) labels.push_back(t.label);
    for (const std::string& label : labels) {
        // The first answer is the last one asked for; and the search goes on to the next object only when it is not.
        Row("references.first." + label, F, [&] { Holder(label); Holder(label, 21, "Other"); return Pointing(g_hero, 1); });
        Row("references.out.first." + label, F, [&] { return Pointed(Holder(label), 1); });
    }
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

struct Block { const char* name; void (*run)(); };
static const Block kBlocks[] = { { "values", Values }, { "flags", Flags }, { "holes", Holes }, { "snapshot", Snapshots }, { "asked", Asked }, { "broken", Broken }, { "native", Native }, { "references", References } };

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
