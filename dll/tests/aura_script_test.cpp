// aura_script_test.cpp
// UE5CEDumper — what the DLL says of a Blueprint function (Aura.cpp over Phrase.cpp), in a world laid out here
// (reflection_world.h): its statements, the properties it uses, the functions that use one, and the events behind them.
//
// Every case runs on an engine with FProperty (4.25 and later) and on one with UProperty.

#include <utility>

static constexpr std::pair<const char*, const char*> kRows[] = { { "-", "" } };   // the cases here check by hand
static constexpr const char* kRowsVariable = "AURA_SCRIPT_ROWS";
static constexpr const char* kRowsWriter = "aura_script_test.cpp";
#include <tuple>

#include "reflection_world.h"
#include "script_code.h"

using namespace Phrase;   // the opcodes' names

// ── a Blueprint class with an event graph ─────────────────────────────────────────────────────────────────────

constexpr uint32_t kBlueprint = 0x04000000, kNative = 0x400;
static uintptr_t Func(const std::string& name, uintptr_t cls, uint32_t flags) {
    const uintptr_t f = Obj(Meta("Function"), name, cls, 0x180);
    Put(f + DynOff::FunctionFlagsOffsetFor(g_cachedUEVersion, DynOff::bCasePreservingName), flags);
    return f;
}
static void Functions(uintptr_t cls, const std::vector<uintptr_t>& list) {
    uintptr_t at = cls + DynOff::USTRUCT_CHILDREN;
    while (Get(at)) at = Get(at) + DynOff::UFIELD_NEXT;
    for (uintptr_t f : list) { Put(at, f); at = f + DynOff::UFIELD_NEXT; }
}
static void Body(uintptr_t func, const Code& code) {
    const uintptr_t d = Data(code.b.size());
    memcpy(B(d), code.b.data(), code.b.size());
    Head(func + DynOff::USTRUCT_SCRIPT, d, code.at(), code.at());
}

struct World {
    uintptr_t health, mana, dead, owner, stats, armor, items, index, delta;
    uintptr_t cls, library, subtract, graph, onHit, onHeal, onIdle, respawn, bare, native;
    int32_t hit = 0, heal = 0, idle = 0, shared = 0, resume = 0;
};
static World g;

// The graph: OnHit sets bDead and goes to the shared part, which writes Health. OnHeal waits, and then writes Mana.
// OnIdle starts behind the shared part and writes another object's Health.
static void Build(bool fprop) {
    Reset(fprop);
    g = {};
    g.health = Prop("FloatProperty", "Health", 0x40, 4);
    g.mana   = Prop("FloatProperty", "Mana", 0x44, 4);
    g.dead   = Bits(Prop("BoolProperty", "bDead", 0x48, 1), 1, 0, 1, 1);
    g.armor  = Prop("FloatProperty", "Armor", 0x0, 4);
    const uintptr_t sStats = Struct("HeroStats", 4, 4, { g.armor });
    g.stats  = Prop("StructProperty", "Stats", 0x4C, 4, sStats);
    g.index  = Prop("IntProperty", "Index", 0x50, 4);
    const uintptr_t inner = Prop("IntProperty", "Items", 0, 4);
    g.items  = Prop("ArrayProperty", "Items", 0x58, 16, inner);
    g.owner  = Prop("ObjectProperty", "Owner", 0x68, 8);
    g.delta  = Prop("FloatProperty", "Delta", 0, 4);
    const uintptr_t package = Obj(Meta("Package"), "/Game/BP_Gear");
    g.cls = Class("BP_Gear_C", 0x80, { g.health, g.mana, g.dead, g.stats, g.index, g.items, g.owner });
    Put<uintptr_t>(g.cls + DynOff::UOBJECT_OUTER, package);
    g.library = Class("KismetMathLibrary", 0x28);
    g.subtract = Func("Subtract_FloatFloat", g.library, kNative);
    g.graph   = Func("ExecuteUbergraph_BP_Gear", g.cls, kBlueprint);
    g.onHit   = Func("OnHit", g.cls, kBlueprint);
    g.onHeal  = Func("OnHeal", g.cls, kBlueprint);
    g.onIdle  = Func("OnIdle", g.cls, kBlueprint);
    g.respawn = Func("Respawn", g.cls, kBlueprint);
    g.bare    = Func("Bare", g.cls, kBlueprint);
    g.native  = Func("Native", g.cls, kNative);
    Functions(g.cls, { g.graph, g.onHit, g.onHeal, g.onIdle, g.respawn, g.bare, g.native });

    Code c;
    c.op(OpComputedJump).local(g.index);
    g.hit = c.at();
    c.op(OpLetBool).self(g.dead).op(OpTrue).op(OpJump);
    const int32_t toShared = c.at();
    c.i32(0);
    g.heal = c.at();
    c.op(OpVirtualFunction).name(static_cast<uint32_t>(FName("Delay"))).op(OpSkipOffsetConst);
    const int32_t toResume = c.at();
    c.i32(0).op(OpEndFunctionParms).op(OpPopExecutionFlow);
    g.shared = c.at();
    c.op(OpLet).ptr(g.health).self(g.health)
        .op(OpCallMath).ptr(g.subtract).self(g.health).local(g.delta).op(OpEndFunctionParms);
    c.op(OpPopExecutionFlow);
    g.idle = c.at();
    c.op(OpLet).ptr(g.health).ctx().self(g.owner).mid(g.health).self(g.health).fl(1).op(OpPopExecutionFlow);
    g.resume = c.at();
    c.op(OpLet).ptr(g.mana).self(g.mana).fl(2).done();
    memcpy(c.b.data() + toShared, &g.shared, 4);
    memcpy(c.b.data() + toResume, &g.resume, 4);
    Body(g.graph, c);
    Body(g.onHit, Code().op(OpLocalFinalFunction).ptr(g.graph).intc(g.hit).op(OpEndFunctionParms).done());
    Body(g.onHeal, Code().op(OpFinalFunction).ptr(g.graph).intc(g.heal).op(OpEndFunctionParms).done());
    Body(g.onIdle, Code().op(OpLocalFinalFunction).ptr(g.graph).intc(g.idle).op(OpEndFunctionParms).done());

    int slot = 20;
    for (uintptr_t o : { g.cls, g.library, g.subtract, g.graph, g.onHit, g.onHeal, g.onIdle, g.respawn, g.bare, g.native })
        Slot(slot++, o, 1);
}

static std::string Say(const Aura::FunctionScriptResult& r) {
    std::string s = r.method + " " + std::to_string(r.total) + (r.complete ? "" : " stopped: " + r.stop) + (r.truncated ? " more" : "");
    for (const auto& l : r.lines) {
        s += "\n" + l.code.text;
        for (int32_t e : l.events) s += " <" + r.entries[e].name + ">";
    }
    return s;
}
static void Same(const std::string& label, const std::string& got, const std::string& want) {
    check(label, got == want, "\n" + got + "\n   want:\n" + want);
}

// ── the cases ─────────────────────────────────────────────────────────────────────────────────────────────────

static void Listing(const std::string& on) {
    blk("a function as statements");
    Same("SCR.01 an event graph, and the events behind each statement" + on, Say(Aura::WalkFunctionScript(g.graph, 0, 100)),
         "bytecode 12\n"
         "goto [Index] <OnHit> <OnHeal> <OnIdle>\n"
         "self.bDead = true <OnHit>\n"
         "goto " + [] { char b[16]; snprintf(b, sizeof b, "0x%04X", g.shared); return std::string(b); }() + " <OnHit>\n"
         "Delay(@" + [] { char b[16]; snprintf(b, sizeof b, "0x%04X", g.resume); return std::string(b); }() + ") <OnHeal>\n"
         "pop <OnHeal>\n"
         "self.Health = KismetMathLibrary.Subtract_FloatFloat(self.Health, Delta) <OnHit>\n"
         "pop <OnHit>\n"
         "self.Owner.Health = 1.0 <OnIdle>\n"
         "pop <OnIdle>\n"
         "self.Mana = 2.0 <OnHeal>\n"
         "return <OnHeal>\n"
         "end");
    const auto hit = Aura::WalkFunctionScript(g.onHit, 0, 100);
    check("SCR.02 an event's own function calls the graph at its start" + on,
          hit.lines.size() == 3 && hit.lines[0].code.calls.size() == 1 && hit.lines[0].code.calls[0].func == g.graph
              && hit.lines[0].code.calls[0].entry == g.hit && hit.lines[0].code.calls[0].name == "ExecuteUbergraph_BP_Gear"
              && hit.entries.empty(), Say(hit));
    const auto page = Aura::WalkFunctionScript(g.graph, 5, 2);
    check("SCR.03 a page of it" + on, page.total == 12 && page.first == 5 && page.lines.size() == 2 && page.truncated
              && page.lines[0].code.at == g.shared, Say(page));
    check("SCR.04 the last page" + on, !Aura::WalkFunctionScript(g.graph, 5, 7).truncated);
    check("SCR.05 past the end" + on, Aura::WalkFunctionScript(g.graph, 50, 7).lines.empty());

    const uintptr_t texture = Class("Texture2D", 0x40), icon = Obj(texture, "Icon", Obj(Meta("Package"), "/Game/UI/Icon"));
    Body(g.respawn, Code().op(OpLetObj).self(g.owner).var(OpObjectConst, icon)
                           .op(OpLetObj).self(g.owner).var(OpObjectConst, Obj(texture, "Mip", icon))
                           .op(OpLetObj).self(g.owner).var(OpObjectConst, Obj(texture, "Default__Texture2D", icon))
                           .op(OpVirtualFunction).name(static_cast<uint32_t>(FName("Spawn"))).op(OpNameConst)
                           .name(static_cast<uint32_t>(FName("Socket")), 3)
                           // Compared by the spelling registered first, shown in the one it is written with.
                           .op(OpNameConst).raw(FName("jump")).raw(FName("Jump")).raw(0).op(OpEndFunctionParms).done());
    Same("SCR.06 an object and a name as constants" + on, Say(Aura::WalkFunctionScript(g.respawn, 0, 100)),
         "bytecode 6\nself.Owner = Texture2D'/Game/UI/Icon.Icon'\nself.Owner = Texture2D'/Game/UI/Icon.Icon:Mip'\n"
         "self.Owner = Texture2D\nSpawn('Socket_2', 'Jump')\nreturn\nend");

    Body(g.respawn, Code().op(OpLetBool).self(g.dead).op(OpTrue).op(0xEE).done());
    const auto bad = Aura::WalkFunctionScript(g.respawn, 0, 100);
    Same("SCR.07 a byte it does not know stops it, with what came before" + on, Say(bad),
         "bytecode 1 stopped: unknown byte 0xEE at 0x000B\nself.bDead = true");
    check("SCR.08 ...and where" + on, bad.stopAt == 11 && !bad.complete);
}

// A UE 4.18 event calls its graph by name.
static void ByName(const std::string& on) {
    blk("an event that calls its graph by name");
    const auto stub = [](const char* name, uint8_t op, uint32_t number, int32_t at) {
        return Code().op(op).name(static_cast<uint32_t>(FName(name)), number).intc(at).op(OpEndFunctionParms).done();
    };
    Body(g.onHit, stub("ExecuteUbergraph_BP_Gear", OpVirtualFunction, 0, g.hit));
    Body(g.onHeal, stub("ExecuteUbergraph_BP_Gear", OpLocalVirtualFunction, 0, g.heal));
    Body(g.onIdle, stub("ExecuteUbergraph_BP_Gear", OpVirtualFunction, 3, g.idle));   // ..._2: another graph's
    std::string s;
    for (const auto& e : Aura::WalkFunctionScript(g.graph, 0, 9).entries) s += e.name + " ";
    Same("SCR.40 its events" + on, s, "OnHit OnHeal ");
    const auto hit = Aura::WalkFunctionScript(g.onHit, 0, 9);
    check("SCR.41 the graph it calls" + on, hit.lines.size() == 3 && hit.lines[0].code.calls.size() == 1
              && hit.lines[0].code.calls[0].func == g.graph && hit.lines[0].code.calls[0].entry == g.hit, Say(hit));
    check("SCR.42 a graph this class does not have" + on,
          Aura::WalkFunctionScript(g.onIdle, 0, 9).lines[0].code.calls[0].func == 0);
    Body(g.onIdle, stub("Delay", OpVirtualFunction, 0, g.idle));
    check("SCR.43 another function by name is not looked up" + on,
          Aura::WalkFunctionScript(g.onIdle, 0, 9).lines[0].code.calls[0].func == 0);
}

// A call by name on the running object is of its class; on another object nobody can say.
static void OnSelf(const std::string& on) {
    blk("a call by name on the object itself");
    const uintptr_t base = Class("BP_Item_C", 0x28);
    const uintptr_t drop = Func("Drop", base, kBlueprint), shadowed = Func("Respawn", base, kBlueprint);
    Functions(base, { drop, shadowed });
    Put<uintptr_t>(g.cls + DynOff::USTRUCT_SUPER, base);
    const auto named = [](Code& c, const char* name) { c.op(OpVirtualFunction).name(static_cast<uint32_t>(FName(name))).op(OpEndFunctionParms); };
    Code c;
    named(c, "Respawn");
    named(c, "Drop");
    c.op(OpContext).self(g.owner);
    const int32_t skip = c.at();
    c.i32(0).ptr(0);
    const int32_t from = c.at();
    named(c, "Drop");
    const int32_t size = c.at() - from;
    memcpy(c.b.data() + skip, &size, 4);
    c.op(OpVirtualFunction).name(static_cast<uint32_t>(FName("Nobody"))).op(OpVirtualFunction)
        .name(static_cast<uint32_t>(FName("drop"))).op(OpEndFunctionParms).op(OpEndFunctionParms);
    Body(g.bare, c.done());
    std::vector<uintptr_t> called;
    const auto r = Aura::WalkFunctionScript(g.bare, 0, 9);
    for (const auto& l : r.lines) for (const auto& k : l.code.calls) called.push_back(k.func);
    check("SCR.44 its class's, its base's, another object's, no one's, and an argument's" + on,
          called == std::vector<uintptr_t>{ g.respawn, drop, 0, 0, drop }, Say(r));
    Put<uintptr_t>(g.cls + DynOff::USTRUCT_SUPER, g.cls);
    check("SCR.45 a class that is its own base ends" + on,
          Aura::WalkFunctionScript(g.bare, 0, 9).lines[1].code.calls[0].func == 0);
}

static void Flag(uintptr_t prop, uint64_t flags) {
    Put<uint64_t>(prop + (DynOff::bUseFProperty ? DynOff::FPROPERTY_FLAGS : DynOff::UPROPERTY_FLAGS), flags);
}
// A function's parameters, and then its locals.
static void Params(uintptr_t func, const std::vector<std::pair<uintptr_t, uint64_t>>& list) {
    uintptr_t at = func + (DynOff::bUseFProperty ? DynOff::USTRUCT_CHILDPROPS : DynOff::USTRUCT_CHILDREN);
    for (const auto& [p, flags] : list) {
        Flag(p, flags);
        Put(at, p);
        at = p + (DynOff::bUseFProperty ? DynOff::FFIELD_NEXT : DynOff::UFIELD_NEXT);
    }
}

// What a call may assign, and whether it changes anything, decide what can be written into what.
static void Inlined(const std::string& on) {
    blk("temporaries where they are read");
    constexpr uint64_t kParm = 0x80, kOut = 0x100, kReturn = 0x400, kConst = 0x2;
    constexpr uint32_t kPure = 0x10000000, kEvent = 0x08000000;
    const auto prop = [](const char* name) { return Prop("FloatProperty", name, 0, 4); };
    const auto func = [&](const char* name, uint32_t flags, const std::vector<std::pair<uintptr_t, uint64_t>>& params) {
        const uintptr_t f = Func(name, g.library, flags);
        Params(f, params);
        return f;
    };
    const uintptr_t get = func("Get", kNative | kPure, { { prop("In"), kParm }, { prop("Ret"), kParm | kOut | kReturn }, { prop("Local"), kOut } });
    const uintptr_t scripted = func("Scripted", kPure, {}), event = func("Event", kNative | kPure | kEvent, {});
    const uintptr_t split = func("Split", kNative | kPure, { { prop("Ret"), kParm | kOut | kReturn }, { prop("V"), kParm | kOut | kConst }, { prop("X"), kParm | kOut } });
    const uintptr_t print = func("Print", kNative, { { prop("Text"), kParm | kOut | kConst }, { prop("N"), kParm } });
    uint64_t outs = 9, refs = 9;
    check("INL.01 a result, a const reference and a return value" + on, Ubel::ReadAssignedArgs(split, outs, refs) && outs == 2 && refs == 1);
    check("INL.02 locals are not arguments" + on, Ubel::ReadAssignedArgs(get, outs, refs) && outs == 0 && refs == 0);
    check("INL.03 a chain that does not read" + on, !Ubel::ReadAssignedArgs(0, outs, refs));

    const uintptr_t t = prop("CallFunc_Get_ReturnValue"), mine = prop("Mine");
    const auto text = [&](const Code& c) {
        Body(g.bare, c);
        const auto r = Aura::WalkFunctionScript(g.bare, 0, 50, true);
        return Say(r).substr(0, Say(r).find("\nreturn")) + " (" + std::to_string(r.inlined) + ")";
    };
    // T = f(); print(self.Health, T): a value in front of the call that reads the world.
    const auto across = [&](uintptr_t f) {
        return text(Code().op(OpLet).ptr(t).local(t).op(OpCallMath).ptr(f).op(OpEndFunctionParms)
                          .op(OpCallMath).ptr(print).self(g.health).local(t).op(OpEndFunctionParms).done());
    };
    Same("INL.04 the engine's pure function" + on, across(get), "bytecode 3\nKismetMathLibrary.Print(self.Health, KismetMathLibrary.Get()) (1)");
    Same("INL.05 a Blueprint's pure function can change things" + on, across(scripted),
         "bytecode 4\nCallFunc_Get_ReturnValue = KismetMathLibrary.Scripted()\nKismetMathLibrary.Print(self.Health, CallFunc_Get_ReturnValue) (0)");
    Same("INL.06 so can what replaces an event" + on, across(event),
         "bytecode 4\nCallFunc_Get_ReturnValue = KismetMathLibrary.Event()\nKismetMathLibrary.Print(self.Health, CallFunc_Get_ReturnValue) (0)");
    Same("INL.07 a constant reference takes a value" + on,
         text(Code().op(OpLet).ptr(t).local(t).fl(1).op(OpCallMath).ptr(print).local(t).op(OpEndFunctionParms).done()),
         "bytecode 3\nKismetMathLibrary.Print(1.0) (1)");
    Same("INL.08 a result does not" + on,
         text(Code().op(OpLet).ptr(t).local(t).fl(1).op(OpCallMath).ptr(split).local(mine).local(t).op(OpEndFunctionParms).done()),
         "bytecode 4\nCallFunc_Get_ReturnValue = 1.0\nKismetMathLibrary.Split(Mine, CallFunc_Get_ReturnValue) (0)");

    const auto raw = Aura::WalkFunctionScript(g.bare, 0, 50);
    check("INL.09 not asked for" + on, raw.inlined == -1 && raw.total == 4);
    // Two lines, the second of which starts where the temporary was filled, a page each.
    Code c;
    c.op(OpLet).ptr(g.health).self(g.health).fl(3);
    const int32_t from = c.at();
    c.op(OpLet).ptr(t).local(t).fl(2).op(OpLet).ptr(g.mana).self(g.mana).local(t);
    Body(g.bare, c.done());
    const auto page = Aura::WalkFunctionScript(g.bare, 1, 1, true);
    check("INL.10 a page, and where its line starts" + on, page.total == 4 && page.inlined == 1 && page.truncated && page.lines.size() == 1
              && page.lines[0].code.text == "self.Mana = 2.0" && page.lines[0].code.at > from && page.lines[0].statement == page.lines[0].code.at, Say(page));
    // The same, and a jump leads to where the temporary was filled.
    Code led;
    led.op(OpJumpIfNot).i32(0).self(g.mana);
    const int32_t to = led.at();
    std::memcpy(led.b.data() + 1, &to, 4);
    Body(g.bare, led.op(OpLet).ptr(t).local(t).fl(2).op(OpLet).ptr(g.mana).self(g.mana).local(t).done());
    const auto jump = Aura::WalkFunctionScript(g.bare, 0, 50, true);
    check("INL.12 a jump to it finds the line" + on, jump.lines.size() == 4 && jump.lines[0].code.target == to && jump.lines[1].code.at == to
              && jump.lines[1].statement > to, Say(jump));
    // Drawing from a stream moves it on, whatever its parameter says.
    const auto takes = [&](const char* type) {
        const uintptr_t stream = Prop("StructProperty", "Stream", 0, 8, type ? Struct(type, 8, 4, {}) : 0);
        // A UProperty's slot is where the engine version puts it.
        if (!DynOff::bUseFProperty && type) Put<uintptr_t>(stream + DynOff::UPropertySubclassStart(g_cachedUEVersion), Get(stream + Base()));
        const uintptr_t f = func("Draw", kNative | kPure, { { stream, kParm | kOut | kConst } });
        return Ubel::ReadAssignedArgs(f, outs, refs) ? std::make_pair(outs, refs) : std::make_pair(uint64_t{ 9 }, uint64_t{ 9 });
    };
    check("INL.13 a random stream is changed" + on, takes("RandomStream") == std::make_pair(uint64_t{ 1 }, uint64_t{ 0 }));
    check("INL.14 another struct is not" + on, takes("Vector") == std::make_pair(uint64_t{ 0 }, uint64_t{ 1 }));
    check("INL.15 one that cannot be named may be" + on, takes(nullptr) == std::make_pair(uint64_t{ 1 }, uint64_t{ 0 }));
    // An event's own statements stay its own.
    const auto graph = Aura::WalkFunctionScript(g.graph, 0, 100, true);
    check("INL.11 an event graph" + on, graph.inlined == 0 && graph.total == 12 && graph.entries.size() == 3);
}

static void Without(const std::string& on) {
    blk("a function with no bytecode says why");
    check("SCR.10 no body" + on, Aura::WalkFunctionScript(g.bare, 0, 9).method == "blueprint_no_script");
    check("SCR.11 native" + on, Aura::WalkFunctionScript(g.native, 0, 9).method == "native");
    Head(g.bare + DynOff::USTRUCT_SCRIPT, 0x1000, 16, 16);
    check("SCR.12 a body that does not read" + on, Aura::WalkFunctionScript(g.bare, 0, 9).method == "bytecode_unreadable");
    Head(g.bare + DynOff::USTRUCT_SCRIPT, 0, 16, 16);
    check("SCR.14 nor one with a size and no place" + on, Aura::WalkFunctionScript(g.bare, 0, 9).method == "bytecode_unreadable");
    Head(g.bare + DynOff::USTRUCT_SCRIPT, 0x1000, -1, 16);
    check("SCR.15 nor one of a negative size" + on, Aura::WalkFunctionScript(g.bare, 0, 9).method == "bytecode_unreadable");
    check("SCR.13 no function" + on, Aura::WalkFunctionScript(0, 0, 9).method.empty());
}

static std::string Uses(uintptr_t func, bool* decoded = nullptr) {
    const auto r = Aura::WalkFunctionPropertyRefs(func);
    if (decoded) *decoded = r.decoded;
    std::string s;
    for (const auto& p : r.refs)
        s += (s.empty() ? "" : " ") + p.name + ":" + std::to_string(p.occurrences - p.writeCount) + "r" + std::to_string(p.writeCount) + "w/" + p.scope;
    return s;
}

static void Properties(const std::string& on) {
    blk("the properties a function uses");
    Body(g.respawn, Code().op(OpLet).ptr(g.health).ctx().self(g.owner).mid(g.health).self(g.health).fl(1)
                           .op(OpLet).ptr(g.armor).op(OpStructMemberContext).ptr(g.armor).self(g.stats).fl(1)
                           .op(OpLet).ptr(g.items).op(OpArrayGetByRef).self(g.items).self(g.index).intc(1).done());
    bool decoded = false;
    const std::string uses = Uses(g.respawn, &decoded);
    Same("SCR.20 another object's field, a struct's member and an array's element are written" + on, uses,
         "Health:0r1w/instance Items:0r1w/instance Stats:0r1w/instance Index:1r0w/instance Owner:1r0w/instance Armor:0r1w/struct");
    check("SCR.21 ...and that is exact" + on, decoded);

    Body(g.respawn, Code().op(OpLet).ptr(g.health).ctx().self(g.owner).mid(g.health).self(g.health).fl(1).op(0xEE));
    Same("SCR.22 a script it does not understand is scanned" + on, Uses(g.respawn, &decoded), "Health:1r0w/instance Owner:1r0w/instance");
    check("SCR.23 ...and that is said" + on, !decoded);

    // Bytes that look like an access and are a constant: an int64 beside a byte that reads as its opcode.
    Body(g.respawn, Code().op(OpLetObj).local(g.index).op(OpUInt64Const).ptr(g.mana).done());
    Same("SCR.24 a constant that looks like a property is none" + on, Uses(g.respawn), "Index:0r1w/local");
}

static std::string Users(uintptr_t prop);

// A function that is given a field by reference and assigns it has written it.
static void ByReference(const std::string& on) {
    blk("a field handed to a function that assigns it");
    constexpr uint64_t kIn = 0x80, kOut = 0x180, kRef = 0x08000180, kConstRef = 0x08000182, kReturn = 0x580;
    const auto package = [](const char* path) { return Obj(Meta("Package"), path); };
    const uintptr_t engine = package("/Script/Engine"), game = package("/Game/BP_Kit");
    const auto under = [](uintptr_t outer, uintptr_t cls) { Put<uintptr_t>(cls + DynOff::UOBJECT_OUTER, outer); return cls; };
    const auto value = [](const char* type, const char* name, uintptr_t what = 0) {
        const uintptr_t p = Prop(type, name, 0, 8, what);
        // A UProperty's slot is the measured one, which is set apart here from the FProperty one.
        if (!DynOff::bUseFProperty && what && std::string(type) != "ArrayProperty") {
            Put<uintptr_t>(p + Base(), 0);
            Put<uintptr_t>(p + DynOff::UPROPERTY_SUBCLASS_START, what);
        }
        return p;
    };
    struct Slot {
        int was = DynOff::UPROPERTY_SUBCLASS_START;
        ~Slot() { DynOff::UPROPERTY_SUBCLASS_START = was; }
    } slot;
    DynOff::UPROPERTY_SUBCLASS_START = 0x88;
    const auto num = [&](const char* name) { return value("FloatProperty", name); };
    using List = std::vector<std::pair<uintptr_t, uint64_t>>;
    const auto func = [&](uintptr_t cls, const char* name, const List& params, uint32_t flags = kNative) {
        const uintptr_t f = Func(name, cls, flags);
        Params(f, params);
        return f;
    };
    const auto call = [](uintptr_t f, std::initializer_list<uintptr_t> args) {
        Code c;
        c.op(OpCallMath).ptr(f);
        for (uintptr_t a : args) c.self(a);
        return c.op(OpEndFunctionParms);
    };
    const auto uses = [&](Code c) { Body(g.respawn, c.done()); return Uses(g.respawn); };

    const uintptr_t arrays = under(engine, Class("KismetArrayLibrary", 0x28)), sets = under(engine, Class("BlueprintSetLibrary", 0x28));
    const uintptr_t maps = under(engine, Class("BlueprintMapLibrary", 0x28)), kit = under(engine, Class("KitLibrary", 0x28));
    Same("REF.01 a result" + on, uses(call(func(kit, "Get", { { num("In"), kIn }, { num("Out"), kOut } }), { g.health, g.mana })),
         "Mana:0r1w/instance Health:1r0w/instance");
    Same("REF.02 a reference, a constant one, and a value" + on,
         uses(call(func(kit, "Change", { { num("A"), kRef }, { num("B"), kConstRef }, { num("C"), kIn } }), { g.health, g.mana, g.index })),
         "Health:0r1w/instance Index:1r0w/instance Mana:1r0w/instance");
    Same("REF.03 the return value is no argument" + on,
         uses(call(func(kit, "Calc", { { num("Ret"), kReturn }, { num("A"), kIn }, { num("B"), kOut } }), { g.health, g.mana })),
         "Mana:0r1w/instance Health:1r0w/instance");
    // The container functions declare what they change constant, as they do the item.
    Same("REF.04 Array_Add" + on, uses(call(func(arrays, "Array_Add", { { num("TargetArray"), kConstRef }, { num("NewItem"), kConstRef } }), { g.items, g.index })),
         "Items:0r1w/instance Index:1r0w/instance");
    Same("REF.05 Set_Remove" + on, uses(call(func(sets, "Set_Remove", { { num("TargetSet"), kConstRef }, { num("Item"), kConstRef } }), { g.items, g.index })),
         "Items:0r1w/instance Index:1r0w/instance");
    Same("REF.06 Map_Keys reads the map" + on, uses(call(func(maps, "Map_Keys", { { num("TargetMap"), kConstRef }, { num("Keys"), kOut } }), { g.items, g.index })),
         "Index:0r1w/instance Items:1r0w/instance");
    Same("REF.07 the same name in another class" + on, uses(call(func(kit, "Array_Add", { { num("TargetArray"), kConstRef } }), { g.items })),
         "Items:1r0w/instance");
    Same("REF.08 one whose second argument it is" + on,
         uses(call(func(under(engine, Class("FieldNotificationLibrary", 0x28)), "SetPropertyValueAndBroadcast",
                        { { num("Ok"), kIn }, { num("OldValue"), kConstRef }, { num("NewValue"), kConstRef } }), { g.dead, g.health, g.mana })),
         "Health:0r1w/instance Mana:1r0w/instance bDead:1r0w/instance");
    const auto stream = [&](const char* type) { return value("StructProperty", "Stream", type ? Struct(type, 8, 4, {}) : 0); };
    Same("REF.09 drawing from a random stream moves it on" + on, uses(call(func(kit, "Draw", { { stream("RandomStream"), kConstRef } }), { g.stats })),
         "Stats:0r1w/instance");
    Same("REF.10 a struct that cannot be named is not taken for one" + on, uses(call(func(kit, "Draw2", { { stream(nullptr), kConstRef } }), { g.stats })),
         "Stats:1r0w/instance");
    const uintptr_t math = under(engine, Class("KismetMathLibrary", 0x28));
    Same("REF.16 taking a random stream apart does not" + on,
         uses(call(func(math, "BreakRandomStream", { { stream("RandomStream"), kConstRef }, { num("InitialSeed"), kOut } }), { g.stats, g.index })),
         "Index:0r1w/instance Stats:1r0w/instance");
    Same("REF.17 drawing from one in that class does" + on,
         uses(call(func(math, "RandomFloatFromStream", { { stream("RandomStream"), kConstRef } }), { g.stats })), "Stats:0r1w/instance");
    // Each function of the engine's that changes an argument it declares constant, from its headers (UE 4.15 to 5.8).
    for (const auto& [cls, name, at] : std::initializer_list<std::tuple<const char*, const char*, int>>{
             { "KismetArrayLibrary", "Array_Add", 0 }, { "KismetArrayLibrary", "Array_AddUnique", 0 }, { "KismetArrayLibrary", "Array_Append", 0 },
             { "KismetArrayLibrary", "Array_Clear", 0 }, { "KismetArrayLibrary", "Array_Insert", 0 }, { "KismetArrayLibrary", "Array_Remove", 0 },
             { "KismetArrayLibrary", "Array_RemoveItem", 0 }, { "KismetArrayLibrary", "Array_Resize", 0 }, { "KismetArrayLibrary", "Array_Reverse", 0 },
             { "KismetArrayLibrary", "Array_Set", 0 }, { "KismetArrayLibrary", "Array_Shuffle", 0 }, { "KismetArrayLibrary", "Array_ShuffleFromStream", 0 },
             { "KismetArrayLibrary", "Array_Swap", 0 }, { "BlueprintSetLibrary", "Set_Add", 0 }, { "BlueprintSetLibrary", "Set_AddItems", 0 },
             { "BlueprintSetLibrary", "Set_Clear", 0 }, { "BlueprintSetLibrary", "Set_Remove", 0 }, { "BlueprintSetLibrary", "Set_RemoveItems", 0 },
             { "BlueprintMapLibrary", "Map_Add", 0 }, { "BlueprintMapLibrary", "Map_Clear", 0 }, { "BlueprintMapLibrary", "Map_Remove", 0 },
             { "FieldNotificationLibrary", "SetPropertyValueAndBroadcast", 1 }, { "FieldNotificationLibrary", "SetPropertyValueAndBroadcastFields", 1 },
             { "MVVMViewModelBase", "K2_SetPropertyValue", 0 }, { "KismetRenderingLibrary", "EndDrawCanvasToRenderTarget", 1 },
             { "KismetSystemLibrary", "AddFloatHistorySample", 1 } })
        Same(std::string("REF.18 ") + name + on,
             uses(call(func(under(engine, Class(cls, 0x28)), name, { { num("A"), kConstRef }, { num("B"), kConstRef }, { num("C"), kConstRef } }), { g.health, g.mana, g.index })),
             at == 0 ? "Health:0r1w/instance Index:1r0w/instance Mana:1r0w/instance" : "Mana:0r1w/instance Health:1r0w/instance Index:1r0w/instance");
    Same("REF.11 no function there" + on, uses(call(0x10, { g.health })), "Health:1r0w/instance");
    Same("REF.12 more arguments than parameters" + on, uses(call(func(kit, "Variadic", { { num("A"), kRef } }), { g.health, g.mana })),
         "Health:0r1w/instance Mana:1r0w/instance");

    // A part of a field, and another object's.
    const uintptr_t change = func(kit, "Change1", { { num("A"), kRef } });
    Same("REF.13 a struct's member" + on, uses(Code().op(OpCallMath).ptr(change).op(OpStructMemberContext).ptr(g.armor).self(g.stats).op(OpEndFunctionParms)),
         "Stats:0r1w/instance Armor:0r1w/struct");
    Same("REF.14 an array's element" + on, uses(Code().op(OpCallMath).ptr(change).op(OpArrayGetByRef).self(g.items).self(g.index).op(OpEndFunctionParms)),
         "Items:0r1w/instance Index:1r0w/instance");
    Same("REF.15 another object's field" + on, uses(Code().op(OpCallMath).ptr(change).ctx().self(g.owner).mid().self(g.health).op(OpEndFunctionParms)),
         "Health:0r1w/instance Owner:1r0w/instance");

    // A Blueprint's every array input is a reference that is not constant, so its flags do not say: its statements do.
    const uintptr_t base = under(game, Class("BP_Kit_C", 0x28));
    Put<uintptr_t>(g.cls + DynOff::USTRUCT_SUPER, base);
    const auto scripted = [&](uintptr_t cls, const char* name, const List& params, Code body) {
        const uintptr_t f = func(cls, name, params, kBlueprint);
        Body(f, body.done());
        return f;
    };
    const auto through = [](uint64_t p) { return Code().var(OpLocalOutVariable, p); };
    const auto add = [](Code& c, const Code& more) -> Code& { c.b.insert(c.b.end(), more.b.begin(), more.b.end()); return c; };
    const auto setsIt = [&](uintptr_t p) { return Code().op(OpLet).ptr(p).var(OpLocalOutVariable, p).fl(1); };
    const auto passes = [&](uintptr_t f, uintptr_t p) { return Code().op(OpCallMath).ptr(f).var(OpLocalOutVariable, p).op(OpEndFunctionParms); };
    const uintptr_t arrayAdd = func(arrays, "Array_Append", { { num("TargetArray"), kConstRef }, { num("SourceArray"), kConstRef } });
    const uintptr_t pa = num("List"), pb = num("List"), pc = num("List"), pd = num("List"), pe = num("List"), pf = num("Out"), pg = num("List");
    const uintptr_t looks = scripted(base, "Looks", { { pa, kRef } }, [&] { Code c = Code().op(OpLet).ptr(g.delta).local(g.delta); return add(c, through(pa)); }());
    const uintptr_t fills = scripted(base, "Fills", { { pb, kRef } }, setsIt(pb));
    Same("REF.20 a Blueprint function that only reads it" + on, uses(call(looks, { g.items })), "Items:1r0w/instance");
    Same("REF.21 one that assigns it" + on, uses(call(fills, { g.items })), "Items:0r1w/instance");
    Same("REF.22 one that hands it on to one that does" + on, uses(call(scripted(base, "Hands", { { pc, kRef } }, passes(fills, pc)), { g.items })),
         "Items:0r1w/instance");
    Same("REF.23 ...to Array_Append, though its own is constant" + on,
         uses(call(scripted(base, "Collects", { { pd, kConstRef } }, passes(arrayAdd, pd)), { g.items })), "Items:0r1w/instance");
    Same("REF.24 its result" + on, uses(call(scripted(base, "Gives", { { pf, kOut } }, Code()), { g.health })), "Health:0r1w/instance");
    Same("REF.25 a value is its own copy" + on, uses(call(scripted(base, "Copies", { { pe, kIn } }, Code().op(OpLet).ptr(pe).local(pe).fl(1)), { g.health })),
         "Health:1r0w/instance");
    Same("REF.26 one with no body" + on, uses(call(func(base, "Abstract", { { num("A"), kRef } }, kBlueprint), { g.health })), "Health:1r0w/instance");
    Same("REF.27 a native event with none is as it is declared" + on, uses(call(func(kit, "OnFill", { { num("A"), kRef } }, kBlueprint), { g.health })),
         "Health:0r1w/instance");
    const uintptr_t broken = func(base, "Broken", { { pg, kRef } }, kBlueprint);
    { Code c = setsIt(pg); Body(broken, c.op(0xEE)); }
    Same("REF.28 a body that is not understood" + on, uses(call(broken, { g.health })), "Health:1r0w/instance");
    // Ping hands it to Pong, which hands it back and then to one that assigns it: both do, whichever is asked first.
    const uintptr_t p1 = num("V"), p2 = num("V");
    const uintptr_t ping = func(base, "Ping", { { p1, kRef } }, kBlueprint), pong = func(base, "Pong", { { p2, kRef } }, kBlueprint);
    Body(ping, passes(pong, p1).done());
    { Code c = passes(ping, p2); Body(pong, add(c, passes(fills, p2)).done()); }
    { Code c = call(ping, { g.health }); Same("REF.29 two that call each other" + on, uses(add(c, call(pong, { g.mana }))), "Health:0r1w/instance Mana:0r1w/instance"); }
    Body(pong, passes(ping, p2).done());
    Same("REF.30 ...and neither assigns it" + on, uses(call(ping, { g.health })), "Health:1r0w/instance");

    // Three parameters, each with its own fate: assigned, a copy that is changed, handed on as another's second.
    const uintptr_t m1 = num("List"), m2 = num("Amount"), m3 = num("Other"), m4 = num("Kept");
    const uintptr_t second = func(kit, "Second", { { num("A"), kConstRef }, { num("B"), kRef } });
    Code mixed = setsIt(m1);
    add(mixed, Code().op(OpLet).ptr(m2).local(m2).fl(1)).op(OpCallMath).ptr(second).var(OpLocalOutVariable, m4).var(OpLocalOutVariable, m3).op(OpEndFunctionParms);
    Same("REF.31 each parameter for itself" + on,
         uses(call(scripted(base, "Mixed", { { m1, kRef }, { m2, kIn }, { m3, kRef }, { m4, kRef } }, mixed), { g.health, g.mana, g.index, g.dead })),
         "Health:0r1w/instance Index:0r1w/instance Mana:1r0w/instance bDead:1r0w/instance");

    // By name: on the object itself, and on another whose class the script says.
    Functions(base, { looks, fills });
    Put<uintptr_t>(g.cls + DynOff::UOBJECT_OUTER, game);
    uint8_t byName = OpVirtualFunction;
    const auto named = [&](Code c, const char* name, uintptr_t arg) { return c.op(byName).name(static_cast<uint32_t>(FName(name))).self(arg).op(OpEndFunctionParms); };
    Same("REF.40 by name on the object itself" + on, uses(named({}, "fills", g.items)), "Items:0r1w/instance");
    byName = OpLocalVirtualFunction;
    Same("REF.40 by name, the other way to write it" + on, uses(named({}, "fills", g.items)), "Items:0r1w/instance");
    byName = OpVirtualFunction;
    Same("REF.41 a name nobody has" + on, uses(named({}, "Nobody", g.items)), "Items:1r0w/instance");
    const uintptr_t other = under(game, Class("BP_Other_C", 0x28)), po = num("X");
    Functions(other, { scripted(other, "Takes", { { po, kRef } }, setsIt(po)) });
    const uintptr_t pn = num("X");
    Code inner;
    inner.op(OpLocalVirtualFunction).name(static_cast<uint32_t>(FName("Takes"))).var(OpLocalOutVariable, pn).op(OpEndFunctionParms);
    Same("REF.52 a name in a function of another class is that class's" + on,
         uses(call(scripted(other, "Wraps", { { pn, kRef } }, inner), { g.health })), "Health:0r1w/instance");
    const uintptr_t friendly = value("ObjectProperty", "Friend", other), friends = value("ArrayProperty", "Friends", friendly);
    if (DynOff::bUseFProperty) Put<uintptr_t>(friends + DynOff::FARRAYPROP_INNER, friendly);
    const auto onObject = [&](const Code& object, const char* name) { Code c; c.ctx(); add(c, object).mid(); return uses(named(c, name, g.health)); };
    Same("REF.42 on another object" + on, onObject(Code().self(friendly), "Takes"), "Health:0r1w/instance Friend:1r0w/instance");
    Same("REF.43 on one of a class that has none of that name" + on, onObject(Code().self(friendly), "Fills"), "Friend:1r0w/instance Health:1r0w/instance");
    Same("REF.44 on an array's element" + on, onObject(Code().op(OpArrayGetByRef).self(friends).intc(0), "Takes"), "Health:0r1w/instance Friends:1r0w/instance");
    Same("REF.45 on another object's" + on, onObject(Code().ctx().self(g.owner).mid().self(friendly), "Takes"),
         "Health:0r1w/instance Friend:1r0w/instance Owner:1r0w/instance");
    Same("REF.46 on a struct's" + on, onObject(Code().op(OpStructMemberContext).ptr(friendly).self(g.stats), "Takes"),
         "Health:0r1w/instance Stats:1r0w/instance Friend:1r0w/struct");
    Same("REF.47 on a constant" + on, onObject(Code().var(OpObjectConst, Obj(other, "It")), "Takes"), "Health:0r1w/instance");
    for (const uint8_t op : { OpDynamicCast, OpObjToInterfaceCast, OpCrossInterfaceCast, OpInterfaceToObjCast })
        Same("REF.48 on a cast" + on, onObject(Code().op(op).ptr(other).self(g.owner), "Takes"), "Health:0r1w/instance Owner:1r0w/instance");
    for (const uint8_t op : { OpLocalVariable, OpLocalOutVariable, OpDefaultVariable, OpClassSparseDataVariable }) {
        onObject(Code().var(op, friendly), "Takes");
        check("REF.53 on another kind of variable" + on, Uses(g.respawn).rfind("Health:0r1w/instance ", 0) == 0, Uses(g.respawn));
    }
    Same("REF.54 on a class's default of a field" + on, onObject(Code().op(OpClassContext).self(g.owner).mid().var(OpDefaultVariable, friendly), "Takes"),
         "Health:0r1w/instance Owner:1r0w/instance Friend:1r0w/default");
    Same("REF.49 on itself, said so" + on, onObject(Code().op(OpSelf), "Fills"), "Health:0r1w/instance");
    Same("REF.50 through an interface" + on, onObject(Code().op(OpInterfaceContext).self(value("InterfaceProperty", "Face", other)), "Takes"),
         "Health:0r1w/instance Face:1r0w/instance");
    Same("REF.51 on a field of no known class" + on, onObject(Code().self(g.owner), "Takes"), "Health:1r0w/instance Owner:1r0w/instance");

    // A function the class has through an interface alone, as a native class that implements one does.
    const uintptr_t face = under(engine, Class("TagInterface", 0x28)), faceBase = under(engine, Class("OlderInterface", 0x28));
    Functions(face, { func(face, "GetTags", { { num("Tags"), kRef } }) });
    Functions(faceBase, { func(faceBase, "GetOld", { { num("Tags"), kRef } }) });
    Put<uintptr_t>(face + DynOff::USTRUCT_SUPER, faceBase);
    const uintptr_t implemented = Data(16);
    Put<uintptr_t>(implemented, face);
    Put<int32_t>(implemented + 8, 0x30);
    const int interfacesAt = DynOff::UCLASS_INTERFACES.exchange(0xC0);
    Head(base + 0xC0, implemented, 1, 1);
    Same("REF.55 one of an interface its base implements" + on, uses(named({}, "GetTags", g.health)), "Health:0r1w/instance");
    Same("REF.56 ...or of that interface's own base" + on, uses(named({}, "GetOld", g.health)), "Health:0r1w/instance");
    DynOff::UCLASS_INTERFACES.store(-1);
    Same("REF.57 where interfaces cannot be read" + on, uses(named({}, "GetTags", g.health)), "Health:1r0w/instance");
    DynOff::UCLASS_INTERFACES.store(interfacesAt);

    // The list of functions that use a field counts the same.
    Body(g.respawn, call(fills, { g.armor }).done());
    Same("REF.60 the functions that use it" + on, Users(g.armor), "Respawn:0r1w/instance");
    Body(g.respawn, named({}, "Fills", g.armor).done());
    Same("REF.62 by name" + on, Users(g.armor), "Respawn:0r1w/instance");
    Body(g.respawn, named({}, "Looks", g.armor).done());
    Same("REF.61 one that only reads it" + on, Users(g.armor), "Respawn:1r0w/instance");
}

static std::string Users(uintptr_t prop) {
    std::string s;
    for (const auto& x : Aura::FindPropertyXrefs(prop, false, 50).xrefs)
        s += (s.empty() ? "" : " ") + x.funcName + ":" + std::to_string(x.occurrences - x.writeCount) + "r" + std::to_string(x.writeCount) + "w/" + x.kind
           + (x.eventName.empty() ? "" : "<" + x.eventName + ">");
    return s;
}

static void Xrefs(const std::string& on) {
    blk("the functions that use a property, and their events");
    Same("SCR.30 by the events that lead there, not by what stands before it" + on, Users(g.health),
         "ExecuteUbergraph_BP_Gear:1r2w/instance<OnHit, OnIdle>");
    Same("SCR.31 what a wait goes on with is its event's" + on, Users(g.mana), "ExecuteUbergraph_BP_Gear:0r1w/instance<OnHeal>");
    Body(g.respawn, Code().op(OpLet).ptr(g.armor).op(OpStructMemberContext).ptr(g.armor).self(g.stats).fl(1).done());
    Same("SCR.32 a struct's member" + on, Users(g.armor), "Respawn:0r1w/ref");
    Body(g.respawn, Code().op(OpLetObj).local(g.index).op(OpUInt64Const).ptr(g.armor).done());
    Same("SCR.33 a constant that looks like a property is none" + on, Users(g.armor), "");

    // The graph's last byte becomes none the decoder knows: the nearest event before it, as far as the bytes go.
    const uintptr_t d = Get(g.graph + DynOff::USTRUCT_SCRIPT);
    int32_t n = 0;
    memcpy(&n, B(g.graph + DynOff::USTRUCT_SCRIPT + 8), 4);
    B(d)[n - 1] = 0xEE;
    Same("SCR.34 in a graph it does not understand, the nearest event" + on, Users(g.health),
         "ExecuteUbergraph_BP_Gear:2r1w/instance<OnHeal, OnIdle>");
}

int main() {
    printf("aura_script_test\n\n");
    AsanControl();
    BuildWorld();
    for (const bool fprop : { true, false }) {
        const std::string on = fprop ? "" : " [U]";
        for (void (*run)(const std::string&) : { Listing, ByName, OnSelf, Inlined, Without, Properties, ByReference, Xrefs }) {
            Build(fprop);
            run(on);
        }
    }
    printf("\n%d checks, %d failure(s)\n", g_pass + g_fail, g_fail);
    return g_fail == 0 ? 0 : 1;
}
