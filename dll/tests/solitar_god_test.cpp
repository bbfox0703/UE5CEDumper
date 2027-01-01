// solitar_god_test.cpp
// UE5CEDumper — God Mode (Solitar.cpp) in a world laid out here (reflection_world.h): which pawn it reaches, which of the
// pawn's flags it writes and how, what it answers when one cannot be read or written, and what its worker does.
//
// HOW A CASE WORKS: as in aura_search_test.cpp. The texts are in solitar_god_rows.h, written by this program
// (SOLITAR_GOD_ROWS names the file) and read by a person before they are committed.

#include "../src/Solitar.h"
#include "../src/Macht.h"
#include "../src/Tot.h"
#include <thread>
#include "solitar_god_rows.h"
static constexpr const char* kRowsVariable = "SOLITAR_GOD_ROWS";
static constexpr const char* kRowsWriter = "solitar_god_test.cpp";
#include "reflection_world.h"

static std::string N(int64_t v) { return std::to_string(v); }

// ── the player ────────────────────────────────────────────────────────────────────────────────────────────────

struct Flag { const char* name; int32_t off; uint8_t mask; const char* type = "BoolProperty"; };   // mask 0xFF: a byte of its own; 0: a layout nobody wrote
static uintptr_t Bool(const Flag& f) {
    const uintptr_t p = Prop(f.type, f.name, f.off, 1);
    if (f.mask) Bits(p, 1, 0, f.mask == 0xFF ? 1 : f.mask, f.mask);
    return p;
}
static const std::vector<Flag> kUsual = { { "bHidden", 0x40, 0x02 }, { "bCanBeDamaged", 0x40, 0x04 }, { "bInvincible", 0x48, 0xFF } };

// The world, its game instance, the player and the controller, down to the pawn. What a case takes out is put back by none.
struct Player {
    uintptr_t slot = 0, world = 0, game = 0, players = 0, player = 0, controller = 0, pawn = 0, pawnClass = 0;
};
static Player Play(const std::vector<Flag>& flags = kUsual, uintptr_t body = 0) {
    Player p;
    std::vector<uintptr_t> props;
    for (const Flag& f : flags) props.push_back(Bool(f));
    p.pawnClass = Class("BP_Pawn_C", 0x80, props);
    if (body) {   // memory the case has made: an object of that class in it
        p.pawn = body;
        Put(body + Grimoire::OFF_UOBJECT_CLASS, p.pawnClass);
    } else {
        p.pawn = Obj(p.pawnClass, "Pawn");
        B(p.pawn)[0x40] = 0xFF;
    }
    p.controller = Obj(Class("BP_Controller_C", 0x80, { Prop("ObjectProperty", "Pawn", 0x40, 8), Prop("ObjectProperty", "AcknowledgedPawn", 0x48, 8) }), "Controller");
    Put(p.controller + 0x40, p.pawn);
    p.player = Obj(Class("LocalPlayer", 0x80, { Prop("ObjectProperty", "PlayerController", 0x40, 8) }), "Player");
    Put(p.player + 0x40, p.controller);
    p.players = Data(16);
    Put(p.players, p.player);
    p.game = Obj(Class("GameInstance", 0x80, { Prop("ArrayProperty", "LocalPlayers", 0x40, 16, Prop("ObjectProperty", "LocalPlayers", 0, 8)) }), "Game");
    Head(p.game + 0x40, p.players, 1, 2);
    p.world = Obj(Class("World", 0x80, { Prop("ObjectProperty", "OwningGameInstance", 0x40, 8) }), "World");
    Put(p.world + 0x40, p.game);
    p.slot = Data(8);
    Put(p.slot, p.world);
    g_cachedGWorld = p.slot;
    return p;
}
static std::string Hex(const Player& p, std::initializer_list<int> offs) {
    std::string s;
    char b[8];
    for (const int o : offs) { snprintf(b, sizeof b, " %02X", B(p.pawn)[o]); s += b; }
    return s;
}
// ON, what every reader says of it, and OFF; the bytes after each.
static std::string Turn(const Player& p, std::initializer_list<int> offs = { 0x40, 0x48 }) {
    const auto say = [] {
        Solitar::State st{ 9, 9, true };
        const int32_t rc = Solitar::GetState(st);
        return ", reads " + N(Solitar::GetGodMode()) + ", state " + N(rc) + ": wanted " + N(st.want) + " live " + N(st.live) + (st.resolvable ? "" : " unresolved") + (Solitar::IsGodModeWanted() ? ", wanted" : "");
    };
    // One statement each: the parts of one expression may be evaluated in any order.
    std::string s = "ON " + N(Solitar::SetGodMode(true));
    s += say();
    if (p.pawn) s += ":" + Hex(p, offs);
    s += "\n     OFF " + N(Solitar::SetGodMode(false));
    s += say();
    if (p.pawn) s += ":" + Hex(p, offs);
    return s;
}
static std::string Trainer() {
    std::vector<Solitar::ProtectBit> bits(3);
    std::string s = N(Solitar::ResolveProtectBits(bits));
    s += ", " + N(static_cast<int64_t>(bits.size()));
    for (const auto& b : bits) s += "\n     " + b.name + " +" + N(b.byteOffset) + " mask " + N(b.mask) + " protected at " + N(b.protect);
    return s;
}

// ── who it reaches ────────────────────────────────────────────────────────────────────────────────────────────

static void Reach() {
    blk("REACH: the pawn, along every step from the world");
    Row("reach.pawn", FU, [] { const Player p = Play(); std::string s = Turn(p); return s + "\n  trainer " + Trainer(); });
    const std::pair<const char*, void (*)(Player&)> breaks[] = {
        { "no-world-pointer", [](Player&) { g_cachedGWorld = 0; } },
        { "world-pointer-unreadable", [](Player&) { g_cachedGWorld = Edge(0, 8, "short") + 8; } },
        { "no-world", [](Player& p) { Put<uintptr_t>(p.slot, 0); } },
        { "no-game", [](Player& p) { Put<uintptr_t>(p.world + 0x40, 0); } },
        { "a-world-without-the-field", [](Player& p) { Put(p.world + Grimoire::OFF_UOBJECT_CLASS, Class("Odd", 0x80)); } },
        { "a-game-without-the-field", [](Player& p) { Put(p.game + Grimoire::OFF_UOBJECT_CLASS, Class("Odd", 0x80)); } },
        { "no-players", [](Player& p) { Head(p.game + 0x40, 0, 0, 0); } },
        { "no-players-but-room", [](Player& p) { Head(p.game + 0x40, p.players, 0, 2); } },
        { "no-player", [](Player& p) { Put<uintptr_t>(p.players, 0); } },
        { "no-controller", [](Player& p) { Put<uintptr_t>(p.player + 0x40, 0); } },
        { "no-pawn", [](Player& p) { Put<uintptr_t>(p.controller + 0x40, 0); } },
        { "no-pawn-but-one-acknowledged", [](Player& p) { Put<uintptr_t>(p.controller + 0x40, 0); Put(p.controller + 0x48, p.pawn); } },
        { "a-pawn-without-a-class", [](Player& p) { Put<uintptr_t>(p.pawn + Grimoire::OFF_UOBJECT_CLASS, 0); } },
    };
    for (const auto& [name, take] : breaks) Row(std::string("reach.") + name, F, [take = take] { Player p = Play(); take(p); std::string s = Turn(p); return s + "\n  trainer " + Trainer(); });
}

// ── what it writes ────────────────────────────────────────────────────────────────────────────────────────────

// One object seen through two views of the same memory: one the test writes through, one nobody can write through.
struct Glass {
    HANDLE section = CreateFileMappingW(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, 0x1000, nullptr);
    uint8_t* rw = static_cast<uint8_t*>(MapViewOfFile(section, FILE_MAP_WRITE, 0, 0, 0x1000));
    uint8_t* ro = static_cast<uint8_t*>(MapViewOfFile(section, FILE_MAP_READ, 0, 0, 0x1000));
    ~Glass() { UnmapViewOfFile(rw); UnmapViewOfFile(ro); CloseHandle(section); }
};

static void Writes() {
    blk("WRITES: which of the pawn's flags, and what it says when one cannot be written or read");
    Row("writes.names", FU, [] {   // a flag by its name; the other way round; and names that are no such flag
        const Player p = Play({ { "bIsInvulnerable", 0x40, 0x01 }, { "bCanTakeDamage", 0x40, 0x02 }, { "bCanDamage", 0x40, 0x08 }, { "bImmortal", 0x40, 0x10, "IntProperty" }, { "bGodMode", 0x50, 0 }, { "bCanBeDamaged", 0x40, 0x80 } });
        B(p.pawn)[0x40] = 0xAA;
        std::string s = Turn(p, { 0x40, 0x50 });
        return s + "\n  trainer " + Trainer();
    });
    Row("writes.none", F, [] { const Player p = Play({ { "bHidden", 0x40, 0x02 } }); std::string s = Turn(p); return s + "\n  trainer " + Trainer(); });
    Row("writes.no-usual-one", F, [] { const Player p = Play({ { "bInvincible", 0x48, 0xFF } }); std::string s = Turn(p); return s + "\n  trainer " + Trainer(); });
    Row("writes.many", F, [] {   // sixteen, and no more
        static const char* const names[] = { "bGodMode0", "bGodMode1", "bGodMode2", "bGodMode3", "bGodMode4", "bGodMode5", "bGodMode6", "bGodMode7", "bGodMode8", "bGodMode9", "bGodMode10", "bGodMode11", "bGodMode12", "bGodMode13", "bGodMode14", "bGodMode15", "bGodMode16", "bGodMode17" };
        std::vector<Flag> flags;
        for (int i = 0; i < 18; ++i) flags.push_back({ names[i], 0x40 + i, 0xFF });
        const Player p = Play(flags);
        std::string s = Turn(p, { 0x40, 0x4E, 0x4F, 0x50, 0x51 });
        std::vector<Solitar::ProtectBit> bits;
        s += "\n  trainer " + N(Solitar::ResolveProtectBits(bits));
        return s + ", " + N(static_cast<int64_t>(bits.size()));
    });
    // The usual flag, or one of another name, in memory that takes no write.
    for (const bool usual : { true, false }) for (const bool set : { true, false })
        Row(std::string("writes.refused") + (usual ? "" : ".another-name") + (set ? "" : ".is-so-already"), F, [&] {
            Glass g;
            const Player p = Play({ { usual ? "bCanBeDamaged" : "bInvincible", 0x40, 0x04 } }, reinterpret_cast<uintptr_t>(g.rw));
            g.rw[0x40] = set == usual ? 0xFF : 0xFB;
            Put(p.controller + 0x40, reinterpret_cast<uintptr_t>(g.ro));
            return Turn(p, { 0x40 });
        });
    Row("writes.unreadable", F, [] {   // the pawn ends before its flags
        const uintptr_t body = Edge(0, 0x40, "torn");
        const Player p = Play(kUsual, body);
        return Turn(p, { 0x20 });
    });
    Row("writes.half-unreadable", F, [] {   // the flag is there, and a second one is not
        const uintptr_t body = Edge(0, 0x48, "torn");
        const Player p = Play(kUsual, body);
        B(body)[0x40] = 0xFF;
        return Turn(p, { 0x40 });
    });
}

// ── one flag of any object ────────────────────────────────────────────────────────────────────────────────────

static void Actor() {
    blk("ACTOR: one named flag of an object");
    Row("actor.flag", FU, [] {
        const Player p = Play();
        std::string s;
        for (const char* name : { "bHidden", "bInvincible", "Hidden", "bNoSuchFlag" }) {
            s += std::string("\n  ") + name + ": " + N(Solitar::GetActorBool(p.pawn, p.pawnClass, name));
            for (const bool on : { false, true, true }) { s += std::string(on ? ", on " : ", off ") + N(Solitar::SetActorBool(p.pawn, p.pawnClass, name, on)); s += ":" + Hex(p, { 0x40, 0x48 }); }
        }
        return s;
    });
    Row("actor.ill-asked", F, [] {
        const Player p = Play({ { "bHidden", 0x40, 0x02 }, { "bOdd", 0x41, 0 }, { "bCount", 0x42, 0x01, "IntProperty" } });
        std::string s;
        const auto say = [&](const char* what, uintptr_t obj, uintptr_t cls, const char* name) { s += std::string("\n  ") + what + ": " + N(Solitar::GetActorBool(obj, cls, name)); s += " " + N(Solitar::SetActorBool(obj, cls, name, false)); };
        say("no object", 0, p.pawnClass, "bHidden");
        say("no class", p.pawn, 0, "bHidden");
        say("no name", p.pawn, p.pawnClass, nullptr);
        say("no layout", p.pawn, p.pawnClass, "bOdd");
        say("no flag", p.pawn, p.pawnClass, "bCount");
        const uintptr_t torn = Edge(0, 0x40, "torn");
        say("not to be read", torn, p.pawnClass, "bHidden");
        return s + "\n " + Hex(p, { 0x40, 0x41, 0x42 });
    });
    Row("actor.refused", F, [] {   // memory that takes no write: only a change is one
        Glass g;
        const Player p = Play();
        g.rw[0x40] = 0x02;
        const uintptr_t o = reinterpret_cast<uintptr_t>(g.ro);
        std::string s = N(Solitar::SetActorBool(o, p.pawnClass, "bHidden", true));
        s += " " + N(Solitar::SetActorBool(o, p.pawnClass, "bHidden", false));
        return s + " " + N(Solitar::GetActorBool(o, p.pawnClass, "bHidden"));
    });
}

// ── the worker ────────────────────────────────────────────────────────────────────────────────────────────────

template <typename Fn> static bool Until(Fn&& done, int ms = 5000) {
    for (int i = 0; i < ms / 5 && !done(); ++i) std::this_thread::sleep_for(std::chrono::milliseconds(5));
    return done();
}
static void Worker() {
    blk("WORKER: a game that sets its flag back");
    Reset(true);
    const Player p = Play();
    volatile uint8_t* const flag = B(p.pawn) + 0x40;
    check("WORKER.01 on", Solitar::SetGodMode(true) == 1 && *flag == 0xFB);
    bool each = true;
    for (int i = 0; i < 7; ++i) { *flag = 0xFF; each &= Until([&] { return *flag == 0xFB; }); }
    check("WORKER.02 every time the game sets it, it is put back", each);
    Solitar::StopWorker();   // joined: what it said can be read
    check("WORKER.03 the first five are said", Said("re-asserted protection flag(s)") == 5, N(static_cast<int64_t>(Said("re-asserted protection flag(s)"))));
    check("WORKER.04 a stopped worker leaves God Mode wanted", Solitar::IsGodModeWanted());
    *flag = 0xFF;
    std::this_thread::sleep_for(std::chrono::milliseconds(Grimoire::PROTECT_REASSERT_MS * 2));
    check("WORKER.05 ...and the flag to the game", *flag == 0xFF);
    Solitar::StopWorker();
    g_warns.clear();
    check("WORKER.06 on again starts another", Solitar::SetGodMode(true) == 1);
    std::this_thread::sleep_for(std::chrono::milliseconds(Grimoire::PROTECT_REASSERT_MS * 2));
    Put<uintptr_t>(p.controller + 0x40, 0);   // no pawn for a while, then the same one
    *flag = 0xFF;
    std::this_thread::sleep_for(std::chrono::milliseconds(Grimoire::PROTECT_REASSERT_MS * 2));
    check("WORKER.07 with no pawn nothing is written", *flag == 0xFF);
    Put(p.controller + 0x40, p.pawn);
    check("WORKER.08 the pawn that comes back is covered", Until([&] { return *flag == 0xFB; }));
    check("WORKER.09 off puts it back", Solitar::SetGodMode(false) == 0 && *flag == 0xFF);
    check("WORKER.10 a flag nobody touched is not a change to tell", Said("re-asserted protection flag(s)") == 1, N(static_cast<int64_t>(Said("re-asserted protection flag(s)"))));
}

// ── what the game had set itself ──────────────────────────────────────────────────────────────────────────────

// [GODMODE-OFF-STRIPS-GAME-PROTECTION] OFF ends our protection, not the game's: a cutscene's, or a tutorial's that
// lasts the level.
static void Own() {
    blk("OWN: a pawn the game protects itself");
    const auto at = [](uintptr_t pawn, int a, int b) { return B(pawn)[0x40] == a && B(pawn)[0x48] == b; };
    const auto dump = [](uintptr_t pawn) { char s[16]; snprintf(s, sizeof s, "%02X %02X", B(pawn)[0x40], B(pawn)[0x48]); return std::string(s); };
    Reset(true);
    Player p = Play();
    B(p.pawn)[0x40] = 0xFB; B(p.pawn)[0x48] = 0x01;
    check("OWN.01 on, over a pawn that cannot be hurt already", Solitar::SetGodMode(true) == 1 && at(p.pawn, 0xFB, 0x01));
    int32_t rc = Solitar::SetGodMode(false);
    check("OWN.02 off leaves it as the game made it, and says so", rc == 1 && at(p.pawn, 0xFB, 0x01), N(rc) + ": " + dump(p.pawn));
    rc = Solitar::SetGodMode(false);
    check("OWN.03 off once more, with nothing held, is asked of the usual flag: it can be hurt", rc == 0 && at(p.pawn, 0xFF, 0x01), N(rc) + ": " + dump(p.pawn));

    check("OWN.04 setup: one of the two is the game's", Solitar::SetGodMode(true) == 1 && at(p.pawn, 0xFB, 0x01));
    rc = Solitar::SetGodMode(false);
    check("OWN.05 off puts back the other", rc == 0 && at(p.pawn, 0xFF, 0x01), N(rc) + ": " + dump(p.pawn));

    B(p.pawn)[0x40] = 0xFB;
    check("OWN.06 setup: on, over the game's own", Solitar::SetGodMode(true) == 1);
    B(p.pawn)[0x40] = 0xFF; B(p.pawn)[0x48] = 0x00;   // the cutscene is over
    check("OWN.07 ...which the game ends: held now", Until([&] { return at(p.pawn, 0xFB, 0x01); }));
    rc = Solitar::SetGodMode(false);
    check("OWN.08 off: as the game left it", rc == 0 && at(p.pawn, 0xFF, 0x00), N(rc) + ": " + dump(p.pawn));

    B(p.pawn)[0x40] = 0xFB;
    check("OWN.09 setup: on, over the game's own", Solitar::SetGodMode(true) == 1);
    Tot::RequestShutdown();
    Solitar::Shutdown();
    Tot::ResetShutdown();
    check("OWN.10 a shutdown leaves it too", at(p.pawn, 0xFB, 0x00), dump(p.pawn));

    // The player leaves a pawn we hold for one the game protects, and comes back after OFF.
    B(p.pawn)[0x40] = 0xFF;
    const uintptr_t other = Obj(p.pawnClass, "Other");
    B(other)[0x40] = 0xFB; B(other)[0x48] = 0x01;
    check("OWN.11 setup: on", Solitar::SetGodMode(true) == 1 && at(p.pawn, 0xFB, 0x01));
    Put(p.controller + 0x40, other);
    rc = Solitar::SetGodMode(false);
    check("OWN.12 off, on a pawn we never wrote: untouched", rc == 1 && at(other, 0xFB, 0x01), N(rc) + ": " + dump(other));
    Put(p.controller + 0x40, p.pawn);
    rc = Solitar::SetGodMode(false);
    check("OWN.13 off on the one we did: both flags put back", rc == 0 && at(p.pawn, 0xFF, 0x00), N(rc) + ": " + dump(p.pawn));
}

struct Block { const char* name; void (*run)(); };
static const Block kBlocks[] = { { "reach", Reach }, { "writes", Writes }, { "actor", Actor }, { "worker", Worker }, { "own", Own } };

int main(int argc, char** argv) {
    printf("solitar_god_test\n\n");
    AsanControl();
    BuildWorld();
    const std::string want = argc > 1 ? argv[1] : "";
    for (const Block& b : kBlocks)
        if (want.empty() || want == b.name) b.run();
    WriteRows();
    printf("\n%d checks, %d failure(s)\n", g_pass + g_fail, g_fail);
    return g_fail == 0 ? 0 : 1;
}
