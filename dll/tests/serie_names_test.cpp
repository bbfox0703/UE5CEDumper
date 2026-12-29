// ============================================================================
// UE5CEDumper — the name pool (Serie.cpp), over pools laid out in this process.
//
//   Every name the dumper shows comes through this file: the pool's layout is found once, at the start, and an index is
//   turned into text ever after. A layout read wrong is not an error anywhere, only wrong names.
//
//   Each pool here is laid out as the engine lays one out: blocks of 128 KB, entries packed one after another at the
//   engine's alignment, a two-byte header before each name, in every combination of where the block table sits, whether
//   a hash comes before the header, and which bits hold the length.
//
// WHY IT #includes THE .cpp: the layout found is Serie.cpp's file statics, and some of what is checked is the layout.
// ============================================================================
#include <algorithm>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

// The log lines Serie writes, formatted: the diagnosis is only there.
static std::vector<std::string> g_log;
static void Capture(const char* level, const char* fmt, va_list ap) {
    char line[1024];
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

#include "../src/Serie.cpp"  // NOLINT -- see "WHY IT #includes THE .cpp" above

// ── harness ─────────────────────────────────────────────────────────────────────────────────────────────────────

static int g_pass = 0, g_fail = 0;
static void check(const std::string& label, bool cond, const std::string& got = {}) {
    if (cond) { ++g_pass; }
    else { ++g_fail; printf("  FAIL  %s%s%s\n", label.c_str(), got.empty() ? "" : "   got: ", got.c_str()); }
}
static void blk(const char* name) { printf("- %s\n", name); }
static int Said(const char* part) {
    return static_cast<int>(std::count_if(g_log.begin(), g_log.end(), [&](const std::string& l) { return l.find(part) != std::string::npos; }));
}

// ── memory ──────────────────────────────────────────────────────────────────────────────────────────────────────

// `size` readable bytes, zeroed, whose end is the start of memory nobody can read.
static uint8_t* Edge(size_t size) {
    const size_t pages = (size + 0xFFF) & ~size_t{ 0xFFF };
    auto* p = static_cast<uint8_t*>(VirtualAlloc(nullptr, pages + 0x1000, MEM_RESERVE, PAGE_NOACCESS));
    if (!p || !VirtualAlloc(p, pages, MEM_COMMIT, PAGE_READWRITE)) { printf("fixture: no memory\n"); exit(2); }
    return p + (pages - size);
}
static uint8_t* Unreadable() { return static_cast<uint8_t*>(VirtualAlloc(nullptr, 0x1000, MEM_RESERVE, PAGE_NOACCESS)); }
static void Ptr(uint8_t* at, const void* v) { memcpy(at, &v, sizeof v); }

// ── a pool, as the engine lays one out ──────────────────────────────────────────────────────────────────────────

constexpr size_t kBlock = 0x20000;
enum class Bits { LengthFromSix, LengthFromOne };

struct Pool {
    int  tableAt;       // where the block pointers start in the pool
    int  before;        // bytes of an entry before its header: 0, or 4 where a hash comes first
    Bits bits;
    int  align;
    uint8_t* base = Edge(0x40 + 8 * 16);
    std::vector<uint8_t*> blocks;
    size_t cursor = 0;

    Pool(int table, int prefix, Bits b) : tableAt(table), before(prefix), bits(b), align(prefix ? 4 : 2) {
        // Words the engine keeps in front of the table are not pointers to a block, and none may be taken for one.
        for (int off = 0; off < tableAt; off += 8) base[off] = 0x11;
        NewBlock();
    }
    uintptr_t At() const { return reinterpret_cast<uintptr_t>(base); }
    void NewBlock() {
        blocks.push_back(Edge(kBlock));
        Ptr(base + tableAt + 8 * (blocks.size() - 1), blocks.back());
        cursor = 0;
    }
    uint16_t Header(int len, bool wide) const {
        // The bits beside the length and the wide flag are a hash of the name. They are never zero for every name.
        if (bits == Bits::LengthFromSix) return static_cast<uint16_t>((len << 6) | (0x15 << 1) | (wide ? 1 : 0));
        return static_cast<uint16_t>((len << 1) | (wide ? 1 : 0));
    }
    int32_t Raw(uint16_t header, const void* text, size_t bytes) {
        uint8_t* e = blocks.back() + cursor;
        const int32_t index = static_cast<int32_t>(((blocks.size() - 1) << 16) | (cursor / align));
        if (before) memset(e, 0xA5, before);
        memcpy(e + before, &header, 2);
        memcpy(e + before + 2, text, bytes);
        cursor += (before + 2 + bytes + align - 1) / align * align;
        return index;
    }
    int32_t Add(const std::string& s) { return Raw(Header(static_cast<int>(s.size()), false), s.data(), s.size()); }
    int32_t Add(const std::wstring& s) { return Raw(Header(static_cast<int>(s.size()), true), s.data(), s.size() * 2); }
};

static std::string Where(const Pool& p) {
    char b[80];
    snprintf(b, sizeof b, "table +0x%02X, header +%d, length from bit %d", p.tableAt, p.before, p.bits == Bits::LengthFromSix ? 6 : 1);
    return b;
}

// ── the blocks ──────────────────────────────────────────────────────────────────────────────────────────────────

static void Layouts() {
    blk("LAYOUT - every place a pool is found at, its names come out");
    // The places the scanner accepts a pool at (Genau's ValidateGNames): one the scanner takes and the pool does not find
    // gives a dumper that is connected and names everything wrong.
    for (int table : { 0x10, 0x00, 0x08, 0x18, 0x20, 0x28, 0x40 })
        for (int before : { 0, 4 })
            for (Bits bits : { Bits::LengthFromSix, Bits::LengthFromOne }) {
                Pool p(table, before, bits);
                p.Add("None");
                const int32_t byteProp = p.Add("ByteProperty"), x = p.Add("X");
                const int32_t longest = p.Add(std::string(1000, 'q')), cafe = p.Add(std::wstring(L"Caf\u00E9"));
                p.NewBlock();
                const int32_t second = p.Add("InTheSecondBlock"), clef = p.Add(std::wstring(L"\U0001D11E"));
                g_log.clear();
                Serie::Init(p.At(), before);
                const std::string got = Serie::GetString(byteProp) + "," + Serie::GetString(x) + "," + Serie::GetString(cafe) + ","
                                        + Serie::GetString(second) + "," + Serie::GetString(clef);
                check("LAYOUT.01 " + Where(p), got == "ByteProperty,X,Caf\xC3\xA9,InTheSecondBlock,\xF0\x9D\x84\x9E"
                      && Serie::GetString(longest) == std::string(1000, 'q'), got);
                check("LAYOUT.02 ...nothing doubted, and the log's sample is the name after None, " + Where(p),
                      Said("WARN") == 0 && Said("ERROR") == 0 && Said("='ByteProperty'") == 1, g_log.empty() ? "" : g_log.back());
            }
}

static void HeaderElsewhere() {
    blk("HEADER - a pool whose header is not where the scanner said");
    for (int before : { 0, 4 }) {
        Pool p(0x10, before, Bits::LengthFromSix);
        p.Add("None");
        const int32_t a = p.Add("Actor"), b = p.Add("PlayerController");
        Serie::Init(p.At(), 4 - before);
        const std::string got = Serie::GetString(a) + "," + Serie::GetString(b);
        check("HEADER.01 the place None was found at is the one read: " + Where(p), got == "Actor,PlayerController", got);
    }
}

static void Numbers() {
    blk("NUMBER - the number of a name, and the indices that are no name");
    Pool p(0x10, 0, Bits::LengthFromSix);
    p.Add("None");
    const int32_t hero = p.Add("Hero"), wide = p.Add(std::wstring(L"\u540D"));
    Serie::Init(p.At());
    std::string got = Serie::GetString(hero) + "," + Serie::GetString(hero, 1) + "," + Serie::GetString(hero, 12) + "," + Serie::GetString(wide, 3);
    check("NUMBER.01 stored one higher than shown, and none is 0", got == "Hero,Hero_0,Hero_11,\xE5\x90\x8D_2", got);
    got = Serie::GetString(0) + "," + Serie::GetString(-1) + "," + Serie::GetString(0, 4) + ",[" + Serie::GetString(-5, 1) + "]";
    check("NUMBER.02 the first index is None, with its number too; a negative one is no entry", got == "None,None,None_3,[]", got);
}

static void Refused() {
    blk("REFUSED - an entry that cannot be one is no name, and never garbage");
    Pool p(0x10, 0, Bits::LengthFromOne);
    p.Add("None");
    const int32_t empty = p.Raw(p.Header(0, false), "", 0), most = p.Add(std::string(1024, 'm')), more = p.Add(std::string(1025, 'n'));
    const int32_t junk = p.Raw(p.Header(5, false), "ab\x01" "de", 5), high = p.Raw(p.Header(3, false), "a\xC3z", 3);
    const std::wstring mojibake(30, L'\u6F22');
    const int32_t wideJunk = p.Add(mojibake), wideCut = p.Raw(p.Header(6, true), L"ab\0xyz", 12);
    // The last names of a block end where memory ends.
    p.cursor = kBlock - 8;
    const int32_t last = p.Raw(p.Header(6, false), "LastOk", 6);
    p.cursor = kBlock - 8;
    const int32_t over = last;
    Serie::Init(p.At());
    std::string got = Serie::GetString(last);
    check("REFUSED.01 a name that ends where the memory does is read", got == "LastOk", got);
    p.Raw(p.Header(7, false), "LastOk", 6);
    check("REFUSED.02 one that would go past it is not", Serie::GetString(over).empty(), Serie::GetString(over));
    p.cursor = kBlock - 8;
    p.Raw(p.Header(4, true), L"abc", 6);
    check("REFUSED.03 ...nor a wide one", Serie::GetString(over).empty(), Serie::GetString(over));
    check("REFUSED.04 no length", Serie::GetString(empty).empty());
    check("REFUSED.05 the longest a name can be, and one more", Serie::GetString(most).size() == 1024 && Serie::GetString(more).empty());
    check("REFUSED.06 bytes no name holds", Serie::GetString(junk).empty() && Serie::GetString(high).empty() && Serie::GetString(wideJunk).empty(),
          Serie::GetString(wideJunk));
    check("REFUSED.07 a wide name ends at its zero", Serie::GetString(wideCut) == "ab", Serie::GetString(wideCut));

    // Blocks: none there, one that cannot be read, and the table's end.
    Ptr(p.base + 0x10 + 8 * 2, Unreadable());
    check("REFUSED.08 a block that is not there", Serie::GetEntry(3 << 16) == 0 && Serie::GetString((3 << 16) | 5).empty());
    check("REFUSED.09 one that cannot be read has entries and no names", Serie::GetEntry(2 << 16) != 0 && Serie::GetString((2 << 16) | 5).empty());
    uint8_t* table = Edge(0x10 + 8 * 8193);
    Ptr(table + 0x10, p.blocks[0]);
    Ptr(table + 0x10 + 8 * 8191, p.blocks[0]);
    Ptr(table + 0x10 + 8 * 8192, p.blocks[0]);   // the word after the last one: not a block
    Serie::Init(reinterpret_cast<uintptr_t>(table));
    check("REFUSED.10 the last block a pool can have, and one more", Serie::GetEntry(8191 << 16) == reinterpret_cast<uintptr_t>(p.blocks[0])
          && Serie::GetEntry(8192 << 16) == 0);
    Serie::s_initialized = false;
    check("REFUSED.11 before a pool is known there is no entry", Serie::GetEntry(1) == 0 && !Serie::IsInitialized());
    Serie::s_initialized = true;
    Serie::s_poolAddr = 0;
    check("REFUSED.12 ...nor with no address", Serie::GetEntry(1) == 0);
}

static void Undetected() {
    blk("UNDETECTED - a pool where None is nowhere to be found");
    // A pool of another kind first: what was found for it must not be left standing.
    Pool odd(0x10, 4, Bits::LengthFromOne);
    odd.Add("None");
    odd.Add("Before");
    Serie::Init(odd.At(), 4);
    check("UNDETECTED.01 setup: the pool before reads its length from bit 1", Serie::s_lenShift == 1 && Serie::s_stride == 4 && Serie::s_noneOffset == 6);

    // None of the three first places holds a block: a small number, memory that cannot be read, no user address.
    uint8_t* pool = Edge(0x80);
    uint8_t* block = Edge(0x1000);
    memset(block, 0x7A, 0x1000);
    Ptr(pool + 0x10, reinterpret_cast<void*>(uintptr_t{ 0x8000 }));
    Ptr(pool + 0x00, Unreadable());
    Ptr(pool + 0x08, reinterpret_cast<void*>(uintptr_t{ 0xFFFF800000000000 }));
    Ptr(pool + 0x20, block);
    g_log.clear();
    Serie::Init(reinterpret_cast<uintptr_t>(pool));
    check("UNDETECTED.02 the first pointer that can be read is taken, and said to be a guess", Serie::s_chunksOffset == 0x20
          && Said("Chunks at offset 0x20 (unvalidated fallback)") == 1, std::to_string(Serie::s_chunksOffset));
    check("UNDETECTED.03 the length is read as most engines have it, not as the pool before", Serie::s_lenShift == 6 && Serie::s_lenMask == 0x3FF
          && Said("using default (shift=6)") == 1, std::to_string(Serie::s_lenShift));
    check("UNDETECTED.04 ...and the log does not name a first entry it has not found", Serie::s_noneOffset == -1 && Serie::s_stride == 2
          && Said("FName[?]=<entry geometry not established>") == 1, std::to_string(Serie::s_noneOffset));

    g_log.clear();
    Serie::Init(reinterpret_cast<uintptr_t>(Edge(0x80)));
    check("UNDETECTED.05 no block anywhere is an error, and the usual place is assumed", Serie::s_chunksOffset == 0x10
          && Said("ERROR FNamePool: Could not detect chunks offset at all") == 1, std::to_string(Serie::s_chunksOffset));

    // Entry 0 names something else, or None with another length: neither is None.
    for (const auto& [header, text] : std::vector<std::pair<uint16_t, const char*>>{ { uint16_t{ 4 << 6 }, "Nope" }, { uint16_t{ 4 << 1 }, "Nope" }, { uint16_t{ 5 << 6 }, "None" } }) {
        uint8_t* b = Edge(0x100);
        memcpy(b, &header, 2);
        memcpy(b + 2, text, 4);
        uint8_t* q = Edge(0x80);
        Ptr(q + 0x10, b);
        g_log.clear();
        Serie::Init(reinterpret_cast<uintptr_t>(q));
        check(std::string("UNDETECTED.06 '") + text + "' under " + std::to_string(header) + " is not None",
              Said("validated with") == 0 && Said("unvalidated fallback") == 1);
    }
}

static void Stride() {
    blk("STRIDE - how far apart entries are, by where None's letters start");
    uint8_t* pool = Edge(0x80);
    Serie::s_poolAddr = reinterpret_cast<uintptr_t>(pool);
    Serie::s_chunksOffset = 0x10;
    for (const auto& [at, stride] : std::vector<std::pair<int, int>>{ { 0, 2 }, { 2, 2 }, { 3, 4 }, { 4, 4 }, { 6, 4 }, { 12, 4 } }) {
        uint8_t* b = Edge(0x40);
        memcpy(b + at, "None", 4);
        Ptr(pool + 0x10, b);
        Serie::s_stride = stride == 2 ? 4 : 2;
        Serie::s_noneOffset = -1;
        Serie::DetectStride();
        check("STRIDE.01 letters at +" + std::to_string(at), Serie::s_stride == stride && Serie::s_noneOffset == at,
              std::to_string(Serie::s_stride) + " " + std::to_string(Serie::s_noneOffset));
    }
    uint8_t* far13 = Edge(0x40);
    memcpy(far13 + 13, "None", 4);
    for (uint8_t* b : { far13, Edge(15), static_cast<uint8_t*>(nullptr) }) {
        Ptr(pool + 0x10, b);
        Serie::s_stride = 4;
        Serie::s_noneOffset = -1;
        Serie::DetectStride();
        check("STRIDE.02 letters too far in, a block too short, no block: nothing is changed", Serie::s_stride == 4 && Serie::s_noneOffset == -1);
    }
}

// A pool whose names are stored XORed, and the game's own table of which key each tag stands for.
struct KeyedPool {
    static constexpr int32_t kCapacity = 16;
    Pool pool{ 0x10, 0, Bits::LengthFromSix };
    uint8_t* ctx = Edge(0x60);
    uint8_t* entries = Edge(24 * 8);
    uint8_t* buckets = Edge(4 * kCapacity);
    int32_t count = 0;

    KeyedPool() {
        memset(buckets, 0xFF, 4 * kCapacity);
        Ptr(ctx + 0x10, entries);
        Ptr(ctx + 0x50, buckets);
        memcpy(ctx + 0x58, &kCapacity, 4);
        const int32_t never = 0x7FFFFFFF;
        memcpy(ctx + 0x44, &never, 4);
    }
    void Key(uint16_t tag, uint8_t key) {
        uint8_t* e = entries + 24 * count;
        int32_t head = -1;
        memcpy(&head, buckets + 4 * (tag % kCapacity), 4);
        memcpy(e, &tag, 2);
        e[8] = key;
        memcpy(e + 16, &head, 4);
        memcpy(buckets + 4 * (tag % kCapacity), &count, 4);
        ++count;
        memcpy(ctx + 0x18, &count, 4);
    }
    int32_t Add(const std::string& s, uint16_t tag, uint8_t key) {
        std::string body(reinterpret_cast<const char*>(&tag), 2);
        for (char c : s) body += static_cast<char>(c ^ key);
        return pool.Raw(pool.Header(static_cast<int>(s.size()), false), body.data(), body.size());
    }
    void Init() const { Serie::InitObfuscated(pool.At(), 0x10, 2, reinterpret_cast<uintptr_t>(ctx)); }
};

static void Keyed() {
    blk("KEYED - names stored under a key the game keeps in a table");
    KeyedPool k;
    k.Key(0x0101, 0x5A);
    k.Key(0x0111, 0xC3);   // the same bucket: a chain of two
    k.Add("None", 0x0101, 0x5A);
    // What the two pools before it left behind is of no use to it.
    Pool odd(0x20, 4, Bits::LengthFromOne);
    odd.Add("None");
    Serie::Init(odd.At(), 4);
    Serie::InitUE4(reinterpret_cast<uintptr_t>(Edge(8)));
    const int32_t a = k.Add("ByteProperty", 0x0111, 0xC3), b = k.Add("Object", 0x0101, 0x5A), plain = k.Add("Plain", 0x0222, 0);
    g_log.clear();
    k.Init();
    std::string got = Serie::GetString(a) + "," + Serie::GetString(b, 2) + "," + Serie::GetString(plain);
    check("KEYED.01 each name by its own tag's key; a tag the table does not hold is stored as it is", got == "ByteProperty,Object_1,Plain", got);
    check("KEYED.02 the log's sample is the name after None, two bytes further on", Said("FName[4]='ByteProperty'") == 1, g_log.empty() ? "" : g_log[0]);

    // The table grows while the game runs: a tag taken for unkeyed gets a key, and names made with it follow.
    const int32_t late = k.Add("LateName", 0x0222, 0x99);
    k.Key(0x0222, 0x99);
    got = Serie::GetString(late);
    check("KEYED.03 a key that no longer fits is asked for again", got == "LateName", got);
    const int32_t bad = k.Add("BadKey", 0x0101, 0x91);
    check("KEYED.04 ...once: what no key opens is no name", Serie::GetString(bad).empty(), Serie::GetString(bad));

    // Tags that cannot be read, and a table that cannot be: no name rather than the stored bytes.
    k.pool.cursor = kBlock - 2;
    const int32_t noTag = static_cast<int32_t>((kBlock - 2) / 2);
    const uint16_t header = k.pool.Header(4, false);
    memcpy(k.pool.blocks[0] + kBlock - 2, &header, 2);
    check("KEYED.05 a tag past the end of memory", Serie::GetString(noTag).empty());
    k.pool.cursor = 0x1000;
    const int32_t unknown = k.Add("Unknown", 0x0333, 0);
    Serie::s_keyTableCtx = 0;
    check("KEYED.06 a tag never asked for, and no table to ask", Serie::GetString(unknown).empty(), Serie::GetString(unknown));
    Serie::s_keyTableCtx = reinterpret_cast<uintptr_t>(k.ctx);

    // A small table keeps its buckets inside itself and its bucket pointer empty.
    KeyedPool small;
    small.Key(0x0441, 0x21);
    const int32_t two = 2, none = -1, first = 0;
    memcpy(small.ctx + 0x58, &two, 4);
    Ptr(small.ctx + 0x50, nullptr);
    memcpy(small.ctx + 0x48, &none, 4);
    memcpy(small.ctx + 0x4C, &first, 4);
    small.Add("None", 0x0441, 0x21);
    const int32_t inlined = small.Add("Inline", 0x0441, 0x21);
    small.Init();
    check("KEYED.09 a table whose buckets are inside it", Serie::GetString(inlined) == "Inline", Serie::GetString(inlined));
    k.Init();

    g_log.clear();
    for (int i = 0; i < 40; ++i) std::ignore = Serie::GetString(a);
    check("KEYED.07 the sample of decodes in the log ends", Said("obf idx=") > 0 && Said("obf idx=") < 24, std::to_string(Said("obf idx=")));

    // A pool stored plainly after it: neither the gap nor the keys stay, whatever its letters would be a tag for.
    k.Key(uint16_t{ 'H' | ('e' << 8) }, 0x33);
    Pool p(0x10, 0, Bits::LengthFromSix);
    p.Add("None");
    const int32_t hero = p.Add("Hero");
    Serie::Init(p.At());
    check("KEYED.08 the next pool is read as it is", Serie::GetString(hero) == "Hero", Serie::GetString(hero));
}

static void OlderEngines() {
    blk("OLDER - a table of pointers to entries, before the pool");
    uint8_t* table = Edge(8 * 2);
    uint8_t* chunk = Edge(8 * 4);
    auto entry = [&](int32_t index, const void* text, size_t bytes, bool wide) {
        uint8_t* e = Edge(0x0C + bytes);
        const int32_t word = (index << 1) | (wide ? 1 : 0);
        memcpy(e, &word, 4);
        memcpy(e + 0x0C, text, bytes);
        Ptr(chunk + 8 * index, e);
    };
    Ptr(table, chunk);
    entry(0, "None", 5, false);
    entry(1, "Actor", 6, false);
    entry(2, L"Caf\u00E9", 10, true);
    g_log.clear();
    Serie::InitUE4(reinterpret_cast<uintptr_t>(table), 0x0C);
    const std::string got = Serie::GetString(1, 2) + "," + Serie::GetString(2) + ",[" + Serie::GetString(3) + "],[" + Serie::GetString(0x4000) + "]";
    check("OLDER.01 narrow, wide, an empty slot, a chunk that is not there", got == "Actor_1,Caf\xC3\xA9,[],[]" && Serie::IsUE4Mode(), got);
    check("OLDER.02 the log names the first two", Said("FName[0]='None', FName[1]='Actor'") == 1);
    Pool p(0x10, 0, Bits::LengthFromSix);
    p.Add("None");
    const int32_t hero = p.Add("Hero");
    Serie::Init(p.At());
    check("OLDER.03 a pool after it is read as a pool", !Serie::IsUE4Mode() && Serie::GetString(hero) == "Hero", Serie::GetString(hero));
}

static void Diagnosis() {
    blk("DIAGNOSIS - what the log says of a pool whose names do not come out, once");
    Serie::s_initialized = false;
    g_log.clear();
    Serie::LogDiagnostics();
    check("DIAGNOSIS.01 with no pool there is nothing to say, and it can be asked again", g_log.size() == 1 && Said("not initialized") == 1);

    // One block for each way an entry fails. Indices 1, 48, 95, 142 and 189 of each are tried; the first block's 1 is
    // inside None, and reads as too long.
    Pool p(0x10, 0, Bits::LengthFromOne);
    p.Add("None");
    auto put = [&](uint8_t* block, uint16_t header, const char* text) {
        for (int i = 1; i < 200; i += 47) {
            memcpy(block + 2 * i, &header, 2);
            memcpy(block + 2 * i + 2, text, strlen(text));
        }
    };
    put(p.blocks[0], p.Header(9, false), "ninechars");                                       // 0: names
    memcpy(p.blocks[0], "\x08\0None", 6);
    p.NewBlock();                                                                             // 1: no length
    p.NewBlock(); put(p.blocks[2], p.Header(1025, false), "x");                               // 2: too long
    p.NewBlock(); put(p.blocks[3], p.Header(3, false), "\x01\x02\x7F");                       // 3: nothing printable
    p.NewBlock(); Ptr(p.base + 0x10 + 8 * 4, nullptr);                                        // 4: no block
    p.NewBlock(); Ptr(p.base + 0x10 + 8 * 5, Unreadable());                                   // 5: no header
    p.NewBlock();                                                                             // 6: a header, and no letters after it
    uint8_t* edge = Edge(2 * 189 + 2);
    put(p.blocks[6], 0, "");
    for (int i = 1; i <= 189; i += 47) { const uint16_t h = p.Header(4, false); memcpy(edge + 2 * i, &h, 2); if (i < 189) memcpy(edge + 2 * i + 2, " ~~~", 4); }
    Ptr(p.base + 0x10 + 8 * 6, edge);
    Serie::Init(p.At());
    g_log.clear();
    Serie::LogDiagnostics();
    auto line = [](const char* part) {
        const auto it = std::find_if(g_log.begin(), g_log.end(), [&](const std::string& l) { return l.find(part) != std::string::npos; });
        return it == g_log.end() ? std::string("(no such line)") : *it;
    };
    check("DIAGNOSIS.02 the blocks", Said("Chunk scan: 6 valid chunks, max index=6") == 1, line("Chunk scan"));
    check("DIAGNOSIS.03 what became of each entry tried", Said("Probe results (35 tested): success=8, entryNull=5, headerFail=5, lenZero=5, "
          "lenOverflow=6, stringFail=1, empty=5") == 1, line("Probe results"));
    check("DIAGNOSIS.04 the first five failures one by one, no more", Said("  FAIL idx=") == 5 && Said("FAIL idx=0x00010001 chunk=1 off=1 ") == 1
          && Said("(overflow)") == 1, std::to_string(Said("  FAIL idx=")));
    check("DIAGNOSIS.05 the first two blocks' bytes, and the layout", Said("Chunk[0] @") == 1 && Said("Chunk[1] @") == 1
          && Said(": 08 00 4E 6F 6E 65") == 1 && Said("chunksOffset=0x10, stride=2") == 1, line("Chunk[0]"));
    g_log.clear();
    Serie::LogDiagnostics();
    check("DIAGNOSIS.06 said once", g_log.empty());
}

// Alone in its own run: the diagnosis is said once a process.
static void DiagnosisOfNothing() {
    blk("NOTHING - a pool with no block that can be read");
    uint8_t* pool = Edge(0x80 + 8 * 600);
    Ptr(pool + 0x10, Unreadable());
    Serie::Init(reinterpret_cast<uintptr_t>(pool));
    g_log.clear();
    Serie::LogDiagnostics();
    check("NOTHING.01 the zeros of a failed read are not shown as bytes", Said("Chunk[0] @") == 1 && Said("(UNREADABLE: the zeros are a failed read)") == 1);
    check("NOTHING.02 every entry failed at its header", Said("Probe results (5 tested): success=0, entryNull=0, headerFail=5") == 1);
}
static void DiagnosisOfOlder() {
    blk("OLDERSAID - an older engine's table has no blocks to look at");
    uint8_t* table = Edge(8);
    Serie::InitUE4(reinterpret_cast<uintptr_t>(table));
    g_log.clear();
    Serie::LogDiagnostics();
    check("OLDERSAID.01 the layout, and no more", g_log.size() == 2 && Said("isUE4=1") == 1, std::to_string(g_log.size()));
}

int main(int argc, char** argv) {
    // UNBUFFERED: a crash mid-run still shows what was already established.
    setvbuf(stdout, nullptr, _IONBF, 0);
    printf("serie_names_test — the name pool, over pools laid out in this process\n");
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
    struct Block { const char* name; void (*run)(); };
    static const Block kBlocks[] = {
        { "layouts", Layouts }, { "header", HeaderElsewhere }, { "numbers", Numbers }, { "refused", Refused },
        { "undetected", Undetected }, { "stride", Stride }, { "keyed", Keyed }, { "older", OlderEngines },
        { "diagnosis", Diagnosis }, { "nothing", DiagnosisOfNothing }, { "oldersaid", DiagnosisOfOlder },
    };
    // With no name: every block, the two that need a process of their own in one each.
    const std::string want = argc > 1 ? argv[1] : "";

    for (const Block& b : kBlocks) {
        const bool alone = b.run == DiagnosisOfNothing || b.run == DiagnosisOfOlder;
        if (want == b.name || (want.empty() && !alone)) b.run();
        if (want.empty() && alone) {
            char self[MAX_PATH] = {};
            GetModuleFileNameA(nullptr, self, MAX_PATH);
            std::string cmd = std::string("\"") + self + "\" " + b.name;
            STARTUPINFOA si{};
            si.cb = sizeof si;
            PROCESS_INFORMATION pi{};
            DWORD code = 1;
            if (CreateProcessA(nullptr, cmd.data(), nullptr, nullptr, TRUE, 0, nullptr, nullptr, &si, &pi)) {
                WaitForSingleObject(pi.hProcess, 60000);
                GetExitCodeProcess(pi.hProcess, &code);
                CloseHandle(pi.hThread);
                CloseHandle(pi.hProcess);
            }
            check(std::string("the block '") + b.name + "' passes in a process of its own", code == 0);
        }
    }
    printf("\n%d checks, %d failure(s)\n", g_pass + g_fail, g_fail);
    return g_fail == 0 ? 0 : 1;
}
