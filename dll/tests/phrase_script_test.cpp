// ============================================================
// Phrase self-test: Blueprint bytecode into statements, their text, the properties they use and what runs after what.
//
// The scripts are written here byte by byte, in the order UE's own SerializeExpr reads them. Exit code = failures.
// ============================================================

#include <windows.h>

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <random>
#include <string>
#include <vector>

#include "../src/Phrase.h"

using namespace Phrase;

static int g_pass = 0;
static int g_fail = 0;

static void Is(const char* label, bool ok) {
    if (ok) { ++g_pass; return; }
    ++g_fail;
    std::printf("  FAIL: %s\n", label);
}
static void Eq(const char* label, const std::string& got, const std::string& want) {
    if (got == want) { ++g_pass; return; }
    ++g_fail;
    std::printf("  FAIL: %s\n    got:  %s\n    want: %s\n", label, got.c_str(), want.c_str());
}
static void Eq(const char* label, long long got, long long want) {
    if (got == want) { ++g_pass; return; }
    ++g_fail;
    std::printf("  FAIL: %s got %lld want %lld\n", label, got, want);
}

// A script under construction.
struct Code {
    std::vector<uint8_t> b;
    int32_t at() const { return static_cast<int32_t>(b.size()); }
    Code& op(uint8_t o) { b.push_back(o); return *this; }
    template <class T> Code& raw(T v) {
        const size_t n = b.size();
        b.resize(n + sizeof(T));
        std::memcpy(b.data() + n, &v, sizeof(T));
        return *this;
    }
    Code& ptr(uint64_t p) { return raw<uint64_t>(p); }
    Code& i32(int32_t v) { return raw(v); }
    Code& name(uint32_t id, uint32_t number = 0) { return raw(id).raw(id).raw(number); }
    Code& str(const char* s) { op(OpStringConst); while (*s) b.push_back(static_cast<uint8_t>(*s++)); b.push_back(0); return *this; }
    Code& wstr(const wchar_t* s) { op(OpUnicodeStringConst); while (*s) raw(static_cast<uint16_t>(*s++)); raw<uint16_t>(0); return *this; }
    Code& var(uint8_t o, uint64_t p) { return op(o).ptr(p); }
    Code& self(uint64_t p) { return var(OpInstanceVariable, p); }
    Code& local(uint64_t p) { return var(OpLocalVariable, p); }
    Code& ctx(uint8_t o = OpContext) { return op(o); }           // then the object, then mid(), then the member
    Code& mid(uint64_t p = 0) { return i32(99).ptr(p); }
    Code& intc(int32_t v) { return op(OpIntConst).i32(v); }
    Code& fl(float v) { return op(OpFloatConst).raw(v); }
    Code& dbl(double v) { return op(OpDoubleConst).raw(v); }
    Code& done() { return op(OpReturn).op(OpNothing).op(OpEndOfScript); }
};

// Addresses and what they are called.
enum : uint64_t {
    Health = 0x1000, Damage, Owner_, Stats, Armor, Items, Index, Flag, OnHit, Tmp, Sparse, Frame,
    Subtract = 0x2000, Heal, Graph, IsDead, Library = 0x3000, Hero, Hit, Icon = 0x4000,
};
struct Fake : Names {
    std::map<uint64_t, std::string> n{
        { Health, "Health" }, { Damage, "Damage" }, { Owner_, "Owner" }, { Stats, "Stats" }, { Armor, "Armor" },
        { Items, "Items" }, { Index, "Index" }, { Flag, "bDead" }, { OnHit, "OnHit" }, { Tmp, "Tmp" },
        { Sparse, "Tuning" }, { Frame, "K2Node_Event_Delta" }, { Subtract, "Subtract" }, { Heal, "Heal" },
        { Graph, "ExecuteUbergraph_BP_Hero" }, { IsDead, "IsDead" }, { Hero, "BP_Hero_C" }, { Hit, "HitResult" },
        { Icon, "Texture2D'/Game/Icon.Icon'" } };
    std::string of(uint64_t a) { auto it = n.find(a); return it == n.end() ? "" : it->second; }
    std::string Property(uint64_t a) override { return of(a); }
    std::string Function(uint64_t a) override { return of(a); }
    std::string FunctionClass(uint64_t a) override { return a == Subtract ? "MathLib" : a == Heal ? "Hero" : ""; }
    std::string Object(uint64_t a) override { return of(a); }
    std::string Type(uint64_t a) override { return of(a); }
    std::string Name(const uint8_t* p) override {
        uint32_t id = 0, number = 0;
        std::memcpy(&id, p, 4);
        std::memcpy(&number, p + 8, 4);
        const std::string base = id == 1 ? "OnDamaged" : id == 2 ? "Socket" : "";
        return base.empty() || !number ? base : base + "_" + std::to_string(number - 1);
    }
};

static std::string First(const Code& c, unsigned ue = 504) {
    const Script s = Decode(c.b, Format::For(ue));
    if (!s.Complete()) return "STOPPED: " + StopText(s);
    Fake f;
    return Write(s, 0, f).text;
}
// One expression, as the right side of an assignment.
static std::string Value(const Code& expr, unsigned ue = 504) {
    Code c;
    c.op(OpLetObj).local(Tmp);
    c.b.insert(c.b.end(), expr.b.begin(), expr.b.end());
    c.done();
    const std::string t = First(c, ue);
    return t.rfind("Tmp = ", 0) == 0 ? t.substr(6) : t;
}

static void Constants() {
    Eq("K.01 int", Value(Code().intc(-7)), "-7");
    Eq("K.02 int64", Value(Code().op(OpInt64Const).raw<int64_t>(-5000000000)), "-5000000000");
    Eq("K.03 uint64", Value(Code().op(OpUInt64Const).raw<uint64_t>(~0ull)), "18446744073709551615");
    Eq("K.04 a whole float keeps its point", Value(Code().fl(10.0f)), "10.0");
    Eq("K.05 the shortest text of a float", Value(Code().fl(0.1f)), "0.1");
    Eq("K.06 double", Value(Code().dbl(0.1)), "0.1");
    Eq("K.07 byte", Value(Code().op(OpByteConst).op(200)), "200");
    Eq("K.08 zero", Value(Code().op(OpIntZero)), "0");
    Eq("K.09 one", Value(Code().op(OpIntOne)), "1");
    Eq("K.10 true", Value(Code().op(OpTrue)), "true");
    Eq("K.11 no object", Value(Code().op(OpNoObject)), "None");
    Eq("K.12 string", Value(Code().str("say \"hi\"\n")), "\"say \\\"hi\\\"\\n\"");
    Eq("K.13 wide string", Value(Code().wstr(L"\u653B\u6483")), "\"\xE6\x94\xBB\xE6\x92\x83\"");
    Eq("K.14 empty wide string", Value(Code().wstr(L"")), "\"\"");
    Eq("K.15 name", Value(Code().op(OpNameConst).name(2)), "'Socket'");
    Eq("K.16 a name's number", Value(Code().op(OpNameConst).name(2, 4)), "'Socket_3'");
    Eq("K.17 a name that cannot be read", Value(Code().op(OpNameConst).name(9)), "'?'");
    Eq("K.18 object", Value(Code().var(OpObjectConst, Icon)), "Texture2D'/Game/Icon.Icon'");
    Eq("K.19 no object by pointer", Value(Code().var(OpObjectConst, 0)), "None");
    Eq("K.20 an object with no name", Value(Code().var(OpObjectConst, 0xABC)), "0xABC");
    Eq("K.21 soft object", Value(Code().op(OpSoftObjectConst).str("/Game/A.A")), "Soft(\"/Game/A.A\")");
    Eq("K.22 struct", Value(Code().op(OpStructConst).ptr(Hit).i32(8).intc(3).op(OpTrue).op(OpEndStructConst)),
       "HitResult(3, true)");
    Eq("K.23 array", Value(Code().op(OpArrayConst).ptr(Index).i32(2).intc(1).intc(2).op(OpEndArrayConst)), "[1, 2]");
    Eq("K.24 set", Value(Code().op(OpSetConst).ptr(Index).i32(1).intc(1).op(OpEndSetConst)), "{1}");
    Eq("K.25 map", Value(Code().op(OpMapConst).ptr(Index).ptr(Health).i32(2).intc(1).fl(2).intc(3).fl(4).op(OpEndMapConst)),
       "{1: 2.0, 3: 4.0}");
    Eq("K.26 bit field", Value(Code().op(OpBitFieldConst).ptr(Flag).op(1)), "bit(bDead, 1)");
    Eq("K.27 property", Value(Code().var(OpPropertyConst, Health)), "property'Health'");
    Eq("K.28 field path", Value(Code().op(OpFieldPathConst).str("X")), "FieldPath(\"X\")");
    const std::string longText(600, 'x');
    Eq("K.29 a long string is cut", Value(Code().str(longText.c_str())), "\"" + std::string(400, 'x') + "\xE2\x80\xA6\"");
}

static void Versions() {
    // Vectors are floats before UE 5 and doubles from it on; what follows is misread with the wrong width.
    Eq("V.01 a float vector", Value(Code().op(OpVectorConst).raw(1.f).raw(2.5f).raw(-3.f), 427), "Vector(1.0, 2.5, -3.0)");
    Eq("V.02 a double vector", Value(Code().op(OpVectorConst).raw(1.).raw(2.5).raw(-3.), 500), "Vector(1.0, 2.5, -3.0)");
    Is("V.03 the old width does not read on UE 5", Value(Code().op(OpVectorConst).raw(1.f).raw(2.5f).raw(-3.f), 500)
           .rfind("STOPPED", 0) == 0);
    Eq("V.04 a rotation", Value(Code().op(OpRotationConst).raw(0.).raw(90.).raw(0.), 509), "Rotator(0.0, 90.0, 0.0)");
    Code t;
    t.op(OpTransformConst);
    for (int i = 0; i < 10; ++i) t.raw(static_cast<double>(i));
    Eq("V.05 a transform", Value(t), "Transform(rot=(0.0, 1.0, 2.0, 3.0), loc=(4.0, 5.0, 6.0), scale=(7.0, 8.0, 9.0))");
    Code t4;
    t4.op(OpTransformConst);
    for (int i = 0; i < 10; ++i) t4.raw(static_cast<float>(i));
    Eq("V.06 a UE4 transform", Value(t4, 418), "Transform(rot=(0.0, 1.0, 2.0, 3.0), loc=(4.0, 5.0, 6.0), scale=(7.0, 8.0, 9.0))");
    Eq("V.07 a float vector on UE 5", Value(Code().op(OpVector3fConst).raw(1.f).raw(2.f).raw(3.f)), "Vector3f(1.0, 2.0, 3.0)");

    // A text constant: three strings (4.11), then a kind and its strings, and one more kind in front of the others (5.8).
    Eq("V.08 text, 4.11", Value(Code().op(OpTextConst).str("Hi").str("K").str("N"), 411), "Text(\"Hi\", key=\"K\", ns=\"N\")");
    Eq("V.09 localized text", Value(Code().op(OpTextConst).op(1).str("Hi").str("K").str("N"), 507), "Text(\"Hi\", key=\"K\", ns=\"N\")");
    Eq("V.10 invariant text, 5.7", Value(Code().op(OpTextConst).op(2).str("Hi"), 507), "Text(\"Hi\")");
    Eq("V.11 text with notes, 5.8", Value(Code().op(OpTextConst).op(2).str("Hi").str("K").str("N").str("note"), 508),
       "Text(\"Hi\", key=\"K\", ns=\"N\")");
    Eq("V.12 invariant text, 5.8", Value(Code().op(OpTextConst).op(3).str("Hi"), 508), "Text(\"Hi\")");
    Eq("V.13 a literal string, 4.27", Value(Code().op(OpTextConst).op(3).str("Hi"), 427), "Text(\"Hi\")");
    Eq("V.14 a string table's text, 5.4", Value(Code().op(OpTextConst).op(4).ptr(Icon).str("Table").str("Key")), "TableText(\"Table\", key=\"Key\")");
    Eq("V.15 a string table's text, 5.8", Value(Code().op(OpTextConst).op(5).ptr(Icon).str("Table").str("Key"), 508), "TableText(\"Table\", key=\"Key\")");
    Eq("V.16 empty text", Value(Code().op(OpTextConst).op(0)), "Text(\"\")");
    Is("V.17 an unknown kind stops", Value(Code().op(OpTextConst).op(9)).rfind("STOPPED: unknown byte 0x09", 0) == 0);

    Eq("V.18 a UE4 cast to bool", Value(Code().op(OpCast).op(0x47).self(Owner_), 427), "bool(self.Owner)");
    Eq("V.19 a UE5 cast to bool", Value(Code().op(OpCast).op(1).self(Owner_)), "bool(self.Owner)");
    Eq("V.20 a cast to float", Value(Code().op(OpCast).op(3).self(Health)), "float(self.Health)");
    Eq("V.21 a cast to double", Value(Code().op(OpCast).op(4).self(Health), 501), "double(self.Health)");
    Eq("V.22 5.0 numbers it apart", Value(Code().op(OpCast).op(6).self(Health), 500), "double(self.Health)");
    Eq("V.23 an unknown cast", Value(Code().op(OpCast).op(0x77).self(Health)), "cast#119(self.Health)");

    // The editor's markers, in case a build kept them: an int on 4.12, a byte on 4.13, a name after one kind from 4.14.
    auto marker = [](unsigned ue, int bytes, uint8_t kind) {
        Code c;
        c.op(OpInstrumentationEvent).op(kind);
        for (int i = 1; i < bytes; ++i) c.op(0);
        c.done();
        const Script s = Decode(c.b, Format::For(ue));
        return s.Complete() && s.statements.size() == 3;
    };
    Is("V.24 a marker on 4.12", marker(412, 4, 4));
    Is("V.25 a marker on 4.13", marker(413, 1, 4));
    Is("V.26 an inline event from 4.14", marker(414, 13, 4));
    Is("V.27 another event from 4.14", marker(414, 1, 3));
}

static void Expressions() {
    Eq("X.01 a member of this object", Value(Code().self(Health)), "self.Health");
    Eq("X.02 a local", Value(Code().local(Damage)), "Damage");
    Eq("X.03 an out parameter", Value(Code().var(OpLocalOutVariable, Damage)), "Damage");
    Eq("X.04 a class default", Value(Code().var(OpDefaultVariable, Health)), "default.Health");
    Eq("X.05 sparse class data", Value(Code().var(OpClassSparseDataVariable, Sparse)), "sparse.Tuning");
    Eq("X.06 another object's member", Value(Code().ctx().self(Owner_).mid(Health).self(Health)), "self.Owner.Health");
    Eq("X.07 two objects away", Value(Code().ctx().ctx().self(Owner_).mid().self(Owner_).mid().self(Health)),
       "self.Owner.Owner.Health");
    Eq("X.08 a struct's member", Value(Code().op(OpStructMemberContext).ptr(Armor).self(Stats)), "self.Stats.Armor");
    Eq("X.09 another object's struct's member",
       Value(Code().ctx().self(Owner_).mid().op(OpStructMemberContext).ptr(Armor).self(Stats)), "self.Owner.Stats.Armor");
    Eq("X.10 an element, the index being this object's",
       Value(Code().ctx().self(Owner_).mid().op(OpArrayGetByRef).self(Items).self(Index)), "self.Owner.Items[self.Index]");
    Eq("X.11 a static call", Value(Code().op(OpCallMath).ptr(Subtract).self(Health).local(Damage).op(OpEndFunctionParms)),
       "MathLib.Subtract(self.Health, Damage)");
    Eq("X.12 a call on another object, its argument this one's",
       Value(Code().ctx().self(Owner_).mid().op(OpFinalFunction).ptr(Heal).self(Health).op(OpEndFunctionParms)),
       "self.Owner.Heal(self.Health)");
    Eq("X.13 a call by name", Value(Code().op(OpVirtualFunction).name(1).op(OpTrue).op(OpEndFunctionParms)), "OnDamaged(true)");
    Eq("X.14 a local call by name", Value(Code().op(OpLocalVirtualFunction).name(1).op(OpEndFunctionParms)), "OnDamaged()");
    Eq("X.15 a cast", Value(Code().op(OpDynamicCast).ptr(Hero).self(Owner_)), "Cast<BP_Hero_C>(self.Owner)");
    Eq("X.16 a class cast", Value(Code().op(OpMetaCast).ptr(Hero).self(Owner_)), "ClassCast<BP_Hero_C>(self.Owner)");
    Eq("X.17 through an interface", Value(Code().ctx().op(OpInterfaceContext).self(Owner_).mid().op(OpVirtualFunction).name(1)
                                              .op(OpEndFunctionParms)), "self.Owner.OnDamaged()");
    Eq("X.18 a choice", Value(Code().op(OpSwitchValue).raw<uint16_t>(2).i32(0).self(Index).intc(0).i32(0).fl(1).intc(1).i32(0)
                                  .fl(2).fl(3)), "select(self.Index, 0: 1.0, 1: 2.0, else 3.0)");
    Eq("X.19 this object", Value(Code().op(OpSelf)), "self");
    Eq("X.20 a delegate made in place", Value(Code().op(OpInstanceDelegate).name(1)), "bind(self, 'OnDamaged')");
    Eq("X.21 a property with no name", Value(Code().self(0x99)), "self.0x99");
}

static void Statements() {
    Eq("S.01 let", First(Code().op(OpLet).ptr(Health).self(Health).fl(1).done()), "self.Health = 1.0");
    Eq("S.02 let bool", First(Code().op(OpLetBool).self(Flag).op(OpTrue).done()), "self.bDead = true");
    Eq("S.03 into the event graph's frame", First(Code().op(OpLetValueOnPersistentFrame).ptr(Frame).local(Damage).done()),
       "frame.K2Node_Event_Delta = Damage");
    Eq("S.04 an array", First(Code().op(OpSetArray).self(Items).intc(1).intc(2).op(OpEndArray).done()), "self.Items = [1, 2]");
    Eq("S.05 a set", First(Code().op(OpSetSet).self(Items).i32(1).intc(1).op(OpEndSet).done()), "self.Items = {1}");
    Eq("S.06 a map", First(Code().op(OpSetMap).self(Items).i32(1).intc(1).fl(2).op(OpEndMap).done()), "self.Items = {1: 2.0}");
    Eq("S.07 bind", First(Code().op(OpBindDelegate).name(1).local(Tmp).op(OpSelf).done()), "Tmp = bind(self, 'OnDamaged')");
    Eq("S.08 add", First(Code().op(OpAddMulticastDelegate).self(OnHit).local(Tmp).done()), "self.OnHit += Tmp");
    Eq("S.09 remove", First(Code().op(OpRemoveMulticastDelegate).self(OnHit).local(Tmp).done()), "self.OnHit -= Tmp");
    Eq("S.10 clear", First(Code().op(OpClearMulticastDelegate).self(OnHit).done()), "self.OnHit.Clear()");
    Eq("S.11 broadcast", First(Code().op(OpCallMulticastDelegate).ptr(Heal).self(OnHit).intc(5).op(OpEndFunctionParms).done()),
       "self.OnHit.Broadcast(5)");
    Eq("S.12 jump", First(Code().op(OpJump).i32(5).done()), "goto 0x0005");
    Eq("S.13 jump if not", First(Code().op(OpJumpIfNot).i32(14).self(Flag).done()), "if not (self.bDead) goto 0x000E");
    Eq("S.14 push", First(Code().op(OpPushExecutionFlow).i32(5).done()), "push 0x0005");
    Eq("S.15 pop", First(Code().op(OpPopExecutionFlow).done()), "pop");
    Eq("S.16 pop if not", First(Code().op(OpPopExecutionFlowIfNot).self(Flag).done()), "if not (self.bDead) pop");
    Eq("S.17 computed jump", First(Code().op(OpComputedJump).local(Index).done()), "goto [Index]");
    Eq("S.18 return a value", First(Code().op(OpReturn).var(OpLocalOutVariable, Health).op(OpEndOfScript)), "return Health");
    Eq("S.19 return", First(Code().done()), "return");
    Eq("S.20 end", First(Code().op(OpEndOfScript)), "end");
    Eq("S.21 a tracepoint", First(Code().op(OpTracepoint).done()), "nop (debug)");
    Eq("S.22 a transaction", First(Code().op(OpRtfmTransact).i32(1).i32(0).op(OpLetBool).self(Flag).op(OpTrue)
                                       .op(OpRtfmStopTransact).i32(1).op(0).done()), "transaction { self.bDead = true, stop }");
    Eq("S.23 assert", First(Code().op(OpAssert).raw<uint16_t>(7).op(0).op(OpTrue).done()), "assert(true)");
    Eq("S.24 a latent call", First(Code().op(OpVirtualFunction).name(1).op(OpStructConst).ptr(Hit).i32(24)
                                       .op(OpSkipOffsetConst).i32(0).op(OpEndStructConst).op(OpEndFunctionParms).done()),
       "OnDamaged(HitResult(@0x0000))");
}

static void Calls() {
    Fake f;
    Code c;
    c.op(OpLet).ptr(Health).self(Health)
        .op(OpCallMath).ptr(Subtract).op(OpVirtualFunction).name(1).op(OpEndFunctionParms).local(Damage).op(OpEndFunctionParms);
    const int32_t second = c.at();
    c.op(OpLocalFinalFunction).ptr(Graph).intc(1234).op(OpEndFunctionParms);
    c.op(OpJumpIfNot).i32(0).self(Flag).done();
    const Script s = Decode(c.b, Format::For(504));
    const Line a = Write(s, 0, f);
    Eq("C.01 two calls in one line", a.calls.size(), 2);
    Is("C.02 the first has an address", a.calls[0].func == Subtract && a.calls[0].name == "Subtract" && a.calls[0].entry == -1);
    Is("C.03 the second is by name", a.calls[1].func == 0 && a.calls[1].name == "OnDamaged");
    const Line b = Write(s, 1, f);
    Is("C.04 the event graph's entry", b.at == second && b.calls.size() == 1 && b.calls[0].func == Graph && b.calls[0].entry == 1234);
    Eq("C.05 the line", b.text, "ExecuteUbergraph_BP_Hero(1234)");
    Eq("C.06 a jump's target", Write(s, 2, f).target, 0);
    Eq("C.07 no target", b.target, -1);
    Eq("C.08 what an event passes", EntryPassedTo(s, Graph), 1234);
    Eq("C.09 a function that is not called", EntryPassedTo(s, Heal), -1);
    Eq("C.10 its first argument is no constant", EntryPassedTo(s, Subtract), -1);
}

static void Uses() {
    auto uses = [](const Code& c) {
        std::string out;
        Fake f;
        for (const PropertyUse& u : PropertyUses(Decode(c.b, Format::For(504))))
            out += (out.empty() ? "" : " ") + f.of(u.prop) + (u.write ? ":w" : ":r");
        return out;
    };
    Eq("U.01 an assignment", uses(Code().op(OpLet).ptr(Health).self(Health).self(Damage).done()), "Health:w Damage:r");
    Eq("U.02 another object's field", uses(Code().op(OpLet).ptr(Health).ctx().self(Owner_).mid(Health).self(Health).fl(1).done()),
       "Owner:r Health:w");
    Eq("U.03 a struct's member writes the struct too",
       uses(Code().op(OpLet).ptr(Armor).op(OpStructMemberContext).ptr(Armor).self(Stats).fl(1).done()), "Armor:w Stats:w");
    Eq("U.04 an element writes the array, and reads the index",
       uses(Code().op(OpLet).ptr(Items).op(OpArrayGetByRef).self(Items).self(Index).fl(1).done()), "Items:w Index:r");
    Eq("U.05 reading one reads both", uses(Code().op(OpLet).ptr(Tmp).local(Tmp).op(OpArrayGetByRef).self(Items).self(Index).done()),
       "Tmp:w Items:r Index:r");
    Eq("U.06 the frame", uses(Code().op(OpLetValueOnPersistentFrame).ptr(Frame).local(Damage).done()),
       "K2Node_Event_Delta:w Damage:r");
    Eq("U.07 a delegate is changed by add", uses(Code().op(OpAddMulticastDelegate).self(OnHit).local(Tmp).done()), "OnHit:w Tmp:r");
    Eq("U.08 a broadcast reads it", uses(Code().op(OpCallMulticastDelegate).ptr(Heal).self(OnHit).op(OpEndFunctionParms).done()), "OnHit:r");
    Eq("U.09 an argument is read", uses(Code().op(OpFinalFunction).ptr(Heal).self(Health).op(OpEndFunctionParms).done()), "Health:r");
    Eq("U.10 a whole array", uses(Code().op(OpSetArray).self(Items).self(Index).op(OpEndArray).done()), "Items:w Index:r");
    Eq("U.11 the same one twice", uses(Code().op(OpLet).ptr(Health).self(Health)
           .op(OpCallMath).ptr(Subtract).self(Health).self(Health).op(OpEndFunctionParms).done()), "Health:w Health:r Health:r");
    Eq("U.12 another object's struct's member",
       uses(Code().op(OpLet).ptr(Armor).ctx().self(Owner_).mid().op(OpStructMemberContext).ptr(Armor).self(Stats).fl(1).done()),
       "Owner:r Armor:w Stats:w");
}

static void Flow() {
    // The shape of an event graph: the computed jump, two events, a part both reach, and a latent call.
    Code c;
    c.op(OpComputedJump).local(Index);                                   // 0
    const int32_t eventA = c.at();
    c.op(OpPushExecutionFlow);
    const int32_t patchPush = c.at();
    c.i32(0);                                                            // 1: push C
    c.op(OpLetBool).self(Flag).op(OpTrue);                               // 2
    c.op(OpPopExecutionFlow);                                            // 3
    const int32_t c4 = c.at();
    c.op(OpLetBool).self(Flag).op(OpFalse);                              // 4: C
    c.op(OpJump);
    const int32_t patchJump = c.at();
    c.i32(0);                                                            // 5: goto shared
    const int32_t eventB = c.at();
    c.op(OpJumpIfNot);
    const int32_t patchIf = c.at();
    c.i32(0).self(Flag);                                                 // 6: if not goto latent
    c.op(OpPopExecutionFlowIfNot).self(Flag);                            // 7
    const int32_t shared = c.at();
    c.op(OpLet).ptr(Health).self(Health).fl(1);                          // 8: shared
    c.op(OpPopExecutionFlow);                                            // 9
    const int32_t latent = c.at();
    c.op(OpVirtualFunction).name(1).op(OpStructConst).ptr(Hit).i32(24).op(OpSkipOffsetConst);
    const int32_t patchLatent = c.at();
    c.i32(0).op(OpEndStructConst).op(OpEndFunctionParms);                // 10: latent call
    c.op(OpPopExecutionFlow);                                            // 11
    const int32_t resume = c.at();
    c.op(OpLetBool).self(Flag).op(OpTrue);                               // 12: where it goes on
    c.done();                                                            // 13 return, 14 end
    auto put = [&](int32_t at, int32_t v) { std::memcpy(c.b.data() + at, &v, 4); };
    put(patchPush, c4);
    put(patchJump, shared);
    put(patchIf, latent);
    put(patchLatent, resume);

    const Script s = Decode(c.b, Format::For(504));
    Is("F.01 decoded", s.Complete() && s.statements.size() == 15 && s.oddJumps == 0);
    auto reach = [&](int32_t at) {
        std::string out;
        const std::vector<bool> r = Reached(s, at);
        for (size_t i = 0; i < r.size(); ++i) if (r[i]) out += (out.empty() ? "" : " ") + std::to_string(i);
        return out;
    };
    Eq("F.02 the first event", reach(eventA), "1 2 3 4 5 8 9");
    Eq("F.03 the second, past its latent call", reach(eventB), "6 7 8 9 10 11 12 13");
    Eq("F.04 an entry that is no statement", reach(eventB + 1), "");
    Eq("F.05 the computed jump goes nowhere by itself", reach(0), "0");
    put(patchJump, shared + 1);
    Eq("F.06 a jump into a statement is counted", Decode(c.b, Format::For(504)).oddJumps, 1);
    c.b.resize(c.b.size() - 1);
    Is("F.07 a script with no end has no flow", Reached(Decode(c.b, Format::For(504)), eventA).empty());
}

static void Stops() {
    auto stop = [](const Code& c) { const Script s = Decode(c.b, Format::For(504)); return StopText(s); };
    Eq("E.01 no byte", stop(Code()), "no end of script at 0x0000");
    Eq("E.02 an unknown opcode", stop(Code().op(OpNothing).op(0xEE)), "unknown byte 0xEE at 0x0001");
    Eq("E.03 an operand past the end", stop(Code().op(OpInstanceVariable).i32(0)), "the expression at 0x0001 runs past the end");
    Eq("E.04 a string with no end", stop(Code().op(OpStringConst).op('a')), "the expression at 0x0002 runs past the end");
    Eq("E.05 a list with no end", stop(Code().op(OpFinalFunction).ptr(Heal).op(OpTrue)), "the expression at 0x000A runs past the end");
    Eq("E.06 no end of script", stop(Code().op(OpNothing)), "no end of script at 0x0001");
    {
        // What was decoded before the bad byte stays, so a caller can show it.
        const Script s = Decode(Code().op(OpLetBool).self(Flag).op(OpTrue).op(0xEE).b, Format::For(504));
        Is("E.07 the statements before it stay", !s.Complete() && s.statements.size() == 1);
        Is("E.08 and have their uses", PropertyUses(s).size() == 1);
    }
    Code deep;
    for (int i = 0; i < 70; ++i) deep.op(OpInterfaceContext);
    deep.op(OpSelf).op(OpEndOfScript);
    Is("E.09 nested too deep", stop(deep).rfind("the expressions are nested too deep", 0) == 0);

    const Script after = Decode(Code().done().op(0xEE).op(0xEE).b, Format::For(504));
    Is("E.10 nothing is read after the end", after.Complete() && after.nodes[after.statements.back()].end == 3);
}

// The deepest expression, decoded and written on the quarter of a 1 MB stack.
static DWORD WINAPI DeepThread(void* result) {
    Code c;
    for (int i = 0; i < 31; ++i) c.op(OpArrayConst).ptr(0).i32(1).op(OpStructConst).ptr(Hit).i32(1);
    c.op(OpTrue);
    for (int i = 0; i < 31; ++i) c.op(OpEndStructConst).op(OpEndArrayConst);
    c.op(OpEndOfScript);
    Fake f;
    const Script s = Decode(c.b, Format::For(504));
    *static_cast<bool*>(result) = s.Complete() && Write(s, 0, f).text.find("true") != std::string::npos
                               && PropertyUses(s).empty();
    return 0;
}
static void Deep() {
    bool ok = false;
    HANDLE t = CreateThread(nullptr, 256 * 1024, DeepThread, &ok, STACK_SIZE_PARAM_IS_A_RESERVATION, nullptr);
    WaitForSingleObject(t, 30000);
    CloseHandle(t);
    Is("D.01 the deepest expression fits a small stack", ok);
}

// Whatever the bytes are, every node lies inside them and a complete script ends where it says.
static void Fuzz() {
    std::mt19937 rng(20270101);
    Fake f;
    int bad = 0, complete = 0;
    for (int round = 0; round < 60000; ++round) {
        std::vector<uint8_t> b(rng() % 120);
        for (uint8_t& x : b) x = static_cast<uint8_t>(rng() % 4 ? rng() % 0x74 : rng());
        const unsigned versions[] = { 0, 411, 412, 427, 500, 504, 508 };
        const Script s = Decode(b, Format::For(versions[rng() % 7]));
        if (s.Complete()) ++complete;
        int32_t prev = 0;
        for (size_t i = 0; i < s.statements.size(); ++i) {
            const Node& n = s.nodes[s.statements[i]];
            if (n.at != prev || n.end <= n.at || n.end > static_cast<int32_t>(b.size())) ++bad;
            prev = n.end;
            const Line l = Write(s, static_cast<int32_t>(i), f);
            if (l.text.empty() || l.text.size() > kMaxLineChars + 3) ++bad;
        }
        (void)PropertyUses(s);
        if (s.Complete()) (void)Reached(s, 0);
    }
    Eq("Z.01 nothing out of place", bad, 0);
    Is("Z.02 some of them decode", complete > 100);
}

int main() {
    Constants();
    Versions();
    Expressions();
    Statements();
    Calls();
    Uses();
    Flow();
    Stops();
    Deep();
    Fuzz();
    std::printf("phrase_script_test: %d passed, %d failed\n", g_pass, g_fail);
    return g_fail;
}
