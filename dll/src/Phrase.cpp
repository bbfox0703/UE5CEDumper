// Phrase — ScriptDecoder: see Phrase.h.

#include "Phrase.h"

#include <algorithm>
#include <charconv>
#include <cstdio>
#include <cstring>

#include "Utf8Helpers.h"

namespace Phrase {

const char* OpName(uint8_t op) {
    switch (op) {
    case OpLocalVariable: return "LocalVariable";
    case OpInstanceVariable: return "InstanceVariable";
    case OpDefaultVariable: return "DefaultVariable";
    case OpReturn: return "Return";
    case OpJump: return "Jump";
    case OpJumpIfNot: return "JumpIfNot";
    case OpAssert: return "Assert";
    case OpNothing: return "Nothing";
    case OpNothingInt32: return "NothingInt32";
    case OpLet: return "Let";
    case OpBitFieldConst: return "BitFieldConst";
    case OpClassContext: return "ClassContext";
    case OpMetaCast: return "MetaCast";
    case OpLetBool: return "LetBool";
    case OpEndParmValue: return "EndParmValue";
    case OpEndFunctionParms: return "EndFunctionParms";
    case OpSelf: return "Self";
    case OpSkip: return "Skip";
    case OpContext: return "Context";
    case OpContextFailSilent: return "Context_FailSilent";
    case OpVirtualFunction: return "VirtualFunction";
    case OpFinalFunction: return "FinalFunction";
    case OpIntConst: return "IntConst";
    case OpFloatConst: return "FloatConst";
    case OpStringConst: return "StringConst";
    case OpObjectConst: return "ObjectConst";
    case OpNameConst: return "NameConst";
    case OpRotationConst: return "RotationConst";
    case OpVectorConst: return "VectorConst";
    case OpByteConst: return "ByteConst";
    case OpIntZero: return "IntZero";
    case OpIntOne: return "IntOne";
    case OpTrue: return "True";
    case OpFalse: return "False";
    case OpTextConst: return "TextConst";
    case OpNoObject: return "NoObject";
    case OpTransformConst: return "TransformConst";
    case OpIntConstByte: return "IntConstByte";
    case OpNoInterface: return "NoInterface";
    case OpDynamicCast: return "DynamicCast";
    case OpStructConst: return "StructConst";
    case OpEndStructConst: return "EndStructConst";
    case OpSetArray: return "SetArray";
    case OpEndArray: return "EndArray";
    case OpPropertyConst: return "PropertyConst";
    case OpUnicodeStringConst: return "UnicodeStringConst";
    case OpInt64Const: return "Int64Const";
    case OpUInt64Const: return "UInt64Const";
    case OpDoubleConst: return "DoubleConst";
    case OpCast: return "Cast";
    case OpSetSet: return "SetSet";
    case OpEndSet: return "EndSet";
    case OpSetMap: return "SetMap";
    case OpEndMap: return "EndMap";
    case OpSetConst: return "SetConst";
    case OpEndSetConst: return "EndSetConst";
    case OpMapConst: return "MapConst";
    case OpEndMapConst: return "EndMapConst";
    case OpVector3fConst: return "Vector3fConst";
    case OpStructMemberContext: return "StructMemberContext";
    case OpLetMulticastDelegate: return "LetMulticastDelegate";
    case OpLetDelegate: return "LetDelegate";
    case OpLocalVirtualFunction: return "LocalVirtualFunction";
    case OpLocalFinalFunction: return "LocalFinalFunction";
    case OpLocalOutVariable: return "LocalOutVariable";
    case OpDeprecated4A: return "DeprecatedOp4A";
    case OpInstanceDelegate: return "InstanceDelegate";
    case OpPushExecutionFlow: return "PushExecutionFlow";
    case OpPopExecutionFlow: return "PopExecutionFlow";
    case OpComputedJump: return "ComputedJump";
    case OpPopExecutionFlowIfNot: return "PopExecutionFlowIfNot";
    case OpBreakpoint: return "Breakpoint";
    case OpInterfaceContext: return "InterfaceContext";
    case OpObjToInterfaceCast: return "ObjToInterfaceCast";
    case OpEndOfScript: return "EndOfScript";
    case OpCrossInterfaceCast: return "CrossInterfaceCast";
    case OpInterfaceToObjCast: return "InterfaceToObjCast";
    case OpWireTracepoint: return "WireTracepoint";
    case OpSkipOffsetConst: return "SkipOffsetConst";
    case OpAddMulticastDelegate: return "AddMulticastDelegate";
    case OpClearMulticastDelegate: return "ClearMulticastDelegate";
    case OpTracepoint: return "Tracepoint";
    case OpLetObj: return "LetObj";
    case OpLetWeakObjPtr: return "LetWeakObjPtr";
    case OpBindDelegate: return "BindDelegate";
    case OpRemoveMulticastDelegate: return "RemoveMulticastDelegate";
    case OpCallMulticastDelegate: return "CallMulticastDelegate";
    case OpLetValueOnPersistentFrame: return "LetValueOnPersistentFrame";
    case OpArrayConst: return "ArrayConst";
    case OpEndArrayConst: return "EndArrayConst";
    case OpSoftObjectConst: return "SoftObjectConst";
    case OpCallMath: return "CallMath";
    case OpSwitchValue: return "SwitchValue";
    case OpInstrumentationEvent: return "InstrumentationEvent";
    case OpArrayGetByRef: return "ArrayGetByRef";
    case OpClassSparseDataVariable: return "ClassSparseDataVariable";
    case OpFieldPathConst: return "FieldPathConst";
    case OpRtfmTransact: return "AutoRtfmTransact";
    case OpRtfmStopTransact: return "AutoRtfmStopTransact";
    case OpRtfmAbortIfNot: return "AutoRtfmAbortIfNot";
    case OpRtfmAbort: return "AutoRtfmAbort";
    default: return nullptr;
    }
}

Format Format::For(unsigned ueVersion) {
    Format f;
    f.ueVersion   = ueVersion;
    f.wideVectors = ueVersion >= 500;
    f.plainText   = ueVersion != 0 && ueVersion <= 411;
    f.textNotes   = ueVersion >= 508;
    f.eventBytes  = ueVersion != 0 && ueVersion <= 412 ? 4 : 1;
    f.eventNames  = ueVersion == 0 || ueVersion >= 414;
    return f;
}

int32_t Script::StatementHolding(int32_t offset) const {
    auto it = std::upper_bound(statements.begin(), statements.end(), offset,
                               [this](int32_t at, int32_t n) { return at < nodes[n].at; });
    if (it == statements.begin()) return -1;
    --it;
    return offset < nodes[*it].end ? static_cast<int32_t>(it - statements.begin()) : -1;
}

int32_t Script::StatementAt(int32_t offset) const {
    const int32_t i = StatementHolding(offset);
    return i >= 0 && nodes[statements[i]].at == offset ? i : -1;
}

// ── decoding ─────────────────────────────────────────────────────────────────

namespace {

// Far above what a compiler nests. Writing an expression this deep fits in a quarter of a 1 MB stack (the test runs it
// on one that size).
constexpr int kMaxDepth = 64;

// A text constant's kinds, as one list for every version (Format::textNotes says how the byte maps to it).
enum TextKind { TextEmpty, TextLocalized, TextLocalizedNotes, TextInvariant, TextLiteral, TextTable, TextUnknown };
TextKind TextKindOf(uint8_t b, const Format& f) {
    const int kind = b > 1 && !f.textNotes ? b + 1 : b;
    return kind < TextUnknown ? static_cast<TextKind>(kind) : TextUnknown;
}

class Reader {
public:
    explicit Reader(Script& s) : s_(s), size_(static_cast<int32_t>(s.bytes.size())) {}

    void Run() {
        while (s_.stop == Stop::None) {
            if (pos_ >= size_) { Fail(Stop::NoEndOfScript, pos_); return; }
            const int32_t n = Expr(0);
            if (n < 0) return;
            s_.statements.push_back(n);
            if (s_.nodes[n].op == OpEndOfScript) break;
        }
    }

private:
    Script& s_;
    int32_t size_;
    int32_t pos_ = 0;

    void Fail(Stop why, int32_t at, uint8_t op = 0) {
        if (s_.stop != Stop::None) return;
        s_.stop = why;
        s_.stopAt = at;
        s_.stopOp = op;
    }
    bool Ok() const { return s_.stop == Stop::None; }
    bool Need(int32_t bytes) {
        if (Ok() && size_ - pos_ >= bytes) return true;
        Fail(Stop::PastEnd, pos_);
        return false;
    }
    template <class T> T Take() {
        T v{};
        if (!Need(sizeof(T))) return v;
        std::memcpy(&v, s_.bytes.data() + pos_, sizeof(T));
        pos_ += sizeof(T);
        return v;
    }
    int32_t Skip(int32_t bytes) {   // over an operand that is read later; where it starts
        const int32_t at = pos_;
        if (Need(bytes)) pos_ += bytes;
        return at;
    }
    int32_t Text(int width) {
        const int32_t at = pos_;
        for (;;) {
            if (!Need(width)) return at;
            bool zero = true;
            for (int i = 0; i < width; ++i) zero = zero && s_.bytes[pos_ + i] == 0;
            pos_ += width;
            if (zero) return at;
        }
    }

    // `last` is the list's previous child, so that appending does not walk the list.
    int32_t Child(int32_t parent, int32_t& last, int depth) {
        if (!Ok()) return -1;
        const int32_t n = Expr(depth + 1);
        if (n < 0) return -1;
        (last < 0 ? s_.nodes[parent].first : s_.nodes[last].next) = n;
        last = n;
        return n;
    }
    void Children(int32_t parent, int32_t& last, int depth, int count) {
        for (int i = 0; i < count; ++i) Child(parent, last, depth);
    }
    // Children up to the list's end token, which is read and not kept.
    void Until(int32_t parent, int32_t& last, int depth, uint8_t endOp) {
        while (Ok()) {
            if (!Need(1)) return;
            if (s_.bytes[pos_] == endOp && endOp != OpRtfmStopTransact) { ++pos_; return; }
            const int32_t n = Child(parent, last, depth);
            if (n >= 0 && s_.nodes[n].op == endOp) return;
        }
    }

    int32_t Expr(int depth) {
        if (!Need(1)) return -1;
        if (depth > kMaxDepth) { Fail(Stop::TooDeep, pos_); return -1; }
        const int32_t at = pos_;
        const uint8_t op = s_.bytes[pos_++];
        const int32_t n = static_cast<int32_t>(s_.nodes.size());
        s_.nodes.push_back({});
        int32_t last = -1;
        // The vector may grow while a child is read, so a field is always set through the index.
        auto me = [&]() -> Node& { return s_.nodes[n]; };
        me().at = at;
        me().op = op;

        switch (op) {
        case OpLocalVariable: case OpInstanceVariable: case OpDefaultVariable: case OpLocalOutVariable:
        case OpClassSparseDataVariable: case OpPropertyConst: case OpObjectConst:
            me().ptr = Take<uint64_t>();
            break;
        case OpLet:                       // the destination's property ahead of the destination
            me().ptr = Take<uint64_t>();
            Children(n, last, depth, 2);
            break;
        case OpLetObj: case OpLetWeakObjPtr: case OpLetBool: case OpLetDelegate: case OpLetMulticastDelegate:
        case OpAddMulticastDelegate: case OpRemoveMulticastDelegate: case OpArrayGetByRef:
            Children(n, last, depth, 2);
            break;
        case OpLetValueOnPersistentFrame: case OpStructMemberContext: case OpMetaCast: case OpDynamicCast:
        case OpObjToInterfaceCast: case OpCrossInterfaceCast: case OpInterfaceToObjCast:
            me().ptr = Take<uint64_t>();
            Child(n, last, depth);
            break;
        case OpCast:
            me().num = Take<uint8_t>();
            Child(n, last, depth);
            break;
        case OpComputedJump: case OpInterfaceContext: case OpReturn: case OpClearMulticastDelegate:
        case OpSoftObjectConst: case OpFieldPathConst: case OpPopExecutionFlowIfNot: case OpRtfmAbortIfNot:
            Child(n, last, depth);
            break;
        case OpJump: case OpPushExecutionFlow: case OpSkipOffsetConst:
            me().num = Take<uint32_t>();
            break;
        case OpJumpIfNot: case OpSkip:
            me().num = Take<uint32_t>();
            Child(n, last, depth);
            break;
        case OpNothingInt32: case OpIntConst:
            me().num = Take<int32_t>();
            break;
        case OpInt64Const: case OpUInt64Const:
            me().num = Take<int64_t>();
            break;
        case OpByteConst: case OpIntConstByte:
            me().num = Take<uint8_t>();
            break;
        case OpFloatConst:
            me().data = Skip(4);
            break;
        case OpDoubleConst:
            me().data = Skip(8);
            break;
        case OpVector3fConst:
            me().data = Skip(3 * 4);
            break;
        case OpVectorConst: case OpRotationConst:
            me().data = Skip(3 * (s_.format.wideVectors ? 8 : 4));
            break;
        case OpTransformConst:
            me().data = Skip(10 * (s_.format.wideVectors ? 8 : 4));
            break;
        case OpStringConst:
            me().data = Text(1);
            break;
        case OpUnicodeStringConst:
            me().data = Text(2);
            break;
        case OpNameConst: case OpInstanceDelegate:
            me().data = Skip(kScriptNameBytes);
            break;
        case OpTextConst:
            if (s_.format.plainText) {
                me().num = TextLocalized;
                Children(n, last, depth, 3);
                break;
            }
            switch (const TextKind kind = TextKindOf(Take<uint8_t>(), s_.format); me().num = kind, kind) {
            case TextEmpty: break;
            case TextLocalized: Children(n, last, depth, 3); break;
            case TextLocalizedNotes: Children(n, last, depth, 4); break;
            case TextInvariant: case TextLiteral: Child(n, last, depth); break;
            case TextTable:
                me().ptr = Take<uint64_t>();
                Children(n, last, depth, 2);
                break;
            default: Fail(Stop::UnknownOpcode, pos_ - 1, s_.bytes[pos_ - 1]); break;
            }
            break;
        case OpFinalFunction: case OpLocalFinalFunction: case OpCallMath: case OpCallMulticastDelegate:
            me().ptr = Take<uint64_t>();
            Until(n, last, depth, OpEndFunctionParms);
            break;
        case OpVirtualFunction: case OpLocalVirtualFunction:
            me().data = Skip(kScriptNameBytes);
            Until(n, last, depth, OpEndFunctionParms);
            break;
        case OpContext: case OpContextFailSilent: case OpClassContext:
            Child(n, last, depth);        // the object
            me().num = Take<uint32_t>();  // how far to skip when it is None
            me().ptr = Take<uint64_t>();  // the result's property
            Child(n, last, depth);        // what is done with it
            break;
        case OpStructConst:
            me().ptr = Take<uint64_t>();
            me().num = Take<int32_t>();
            Until(n, last, depth, OpEndStructConst);
            break;
        case OpSetArray:
            Child(n, last, depth);
            Until(n, last, depth, OpEndArray);
            break;
        case OpSetSet: case OpSetMap:
            Child(n, last, depth);
            me().num = Take<int32_t>();
            Until(n, last, depth, op == OpSetSet ? OpEndSet : OpEndMap);
            break;
        case OpArrayConst: case OpSetConst:
            me().ptr = Take<uint64_t>();
            me().num = Take<int32_t>();
            Until(n, last, depth, op == OpArrayConst ? OpEndArrayConst : OpEndSetConst);
            break;
        case OpMapConst:
            me().ptr = Take<uint64_t>();  // the keys' property
            Skip(8);                      // the values'
            me().num = Take<int32_t>();
            Until(n, last, depth, OpEndMapConst);
            break;
        case OpBitFieldConst:
            me().ptr = Take<uint64_t>();
            me().num = Take<uint8_t>();
            break;
        case OpAssert:
            me().num = Take<uint16_t>();  // the source line
            Take<uint8_t>();
            Child(n, last, depth);
            break;
        case OpBindDelegate:
            me().data = Skip(kScriptNameBytes);
            Children(n, last, depth, 2);
            break;
        case OpSwitchValue: {
            const int cases = Take<uint16_t>();
            me().num = cases;
            Take<uint32_t>();             // where the whole expression ends
            Child(n, last, depth);        // what is compared
            for (int i = 0; i < cases && Ok(); ++i) {
                Child(n, last, depth);
                Take<uint32_t>();         // where the next case starts
                Child(n, last, depth);
            }
            Child(n, last, depth);        // no case matched
            break;
        }
        case OpInstrumentationEvent: {
            constexpr uint8_t kInlineEvent = 4;
            if (s_.format.eventBytes == 1 && s_.format.eventNames && Need(1) && s_.bytes[pos_] == kInlineEvent)
                Skip(kScriptNameBytes);
            Skip(s_.format.eventBytes);
            break;
        }
        case OpRtfmTransact:
            me().num = Take<int32_t>();
            Take<uint32_t>();
            Until(n, last, depth, OpRtfmStopTransact);
            break;
        case OpRtfmStopTransact:
            me().num = Take<int32_t>();
            Take<uint8_t>();
            break;
        case OpNothing: case OpEndOfScript: case OpEndFunctionParms: case OpEndStructConst: case OpEndArray:
        case OpEndArrayConst: case OpEndSet: case OpEndMap: case OpEndSetConst: case OpEndMapConst: case OpIntZero:
        case OpIntOne: case OpTrue: case OpFalse: case OpNoObject: case OpNoInterface: case OpSelf:
        case OpEndParmValue: case OpPopExecutionFlow: case OpDeprecated4A: case OpBreakpoint: case OpWireTracepoint:
        case OpTracepoint: case OpRtfmAbort:
            break;
        default:
            Fail(Stop::UnknownOpcode, at, op);
            break;
        }
        if (!Ok()) return -1;
        me().end = pos_;
        return n;
    }
};

bool IsJump(uint8_t op) { return op == OpJump || op == OpJumpIfNot || op == OpPushExecutionFlow; }

} // namespace

Script Decode(std::vector<uint8_t> bytes, const Format& format) {
    Script s;
    s.bytes = std::move(bytes);
    s.format = format;
    Reader(s).Run();
    if (s.Complete())
        for (const Node& n : s.nodes)
            if ((IsJump(n.op) || n.op == OpSkipOffsetConst) && s.StatementAt(static_cast<int32_t>(n.num)) < 0)
                ++s.oddJumps;
    return s;
}

std::string StopText(const Script& s) {
    char buf[96];
    switch (s.stop) {
    case Stop::None: return "";
    case Stop::UnknownOpcode:
        std::snprintf(buf, sizeof buf, "unknown byte 0x%02X at 0x%04X", s.stopOp, s.stopAt);
        break;
    case Stop::PastEnd:
        std::snprintf(buf, sizeof buf, "the bytes end inside an expression, at 0x%04X", s.stopAt);
        break;
    case Stop::TooDeep:
        std::snprintf(buf, sizeof buf, "the expressions are nested too deep at 0x%04X", s.stopAt);
        break;
    case Stop::NoEndOfScript:
        std::snprintf(buf, sizeof buf, "no end of script at 0x%04X", s.stopAt);
        break;
    }
    return buf;
}

// ── who uses which property ──────────────────────────────────────────────────

namespace {

bool IsVariable(uint8_t op) {
    return op == OpLocalVariable || op == OpInstanceVariable || op == OpDefaultVariable || op == OpLocalOutVariable
        || op == OpClassSparseDataVariable;
}

// Does this opcode assign its first child?
bool AssignsFirst(uint8_t op) {
    switch (op) {
    case OpLet: case OpLetObj: case OpLetWeakObjPtr: case OpLetBool: case OpLetDelegate: case OpLetMulticastDelegate:
    case OpSetArray: case OpSetSet: case OpSetMap: case OpBindDelegate: case OpAddMulticastDelegate:
    case OpRemoveMulticastDelegate: case OpClearMulticastDelegate:
        return true;
    default:
        return false;
    }
}

// Does this opcode call a function that can assign its arguments?
bool IsCall(uint8_t op) {
    return op == OpFinalFunction || op == OpLocalFinalFunction || op == OpCallMath || op == OpVirtualFunction
        || op == OpLocalVirtualFunction;
}

// A select's children: what is compared, a value and a result for each case, and the result when none is equal.
bool IsSwitchResult(const Node& select, int32_t child) {
    return child > 0 && (child % 2 == 0 || child == 2 * select.num + 1);
}

// What becomes of the place an expression names: assigned here, or handed to a call.
struct Fate {
    bool    write = false;
    int32_t call  = -1;
    int32_t on    = -1;
    int32_t arg   = -1;
};

// `on` is the object the expression is evaluated on; -1 is the running one.
void CollectUses(const Script& s, int32_t index, const Fate& fate, int32_t on, std::vector<PropertyUse>& out) {
    const Node& n = s.nodes[index];
    if (IsVariable(n.op) || n.op == OpStructMemberContext)
        out.push_back({ n.ptr, n.at, n.op, fate.write, fate.call, fate.on, fate.arg });
    else if (n.op == OpLetValueOnPersistentFrame)
        out.push_back({ n.ptr, n.at, n.op, true });
    else if (n.op == OpPropertyConst || n.op == OpBitFieldConst)
        out.push_back({ n.ptr, n.at, n.op, false });

    const bool isContext = n.op == OpContext || n.op == OpContextFailSilent || n.op == OpClassContext;
    int32_t i = 0;
    for (int32_t c = n.first; c >= 0; c = s.nodes[c].next, ++i) {
        Fate f;
        if (AssignsFirst(n.op)) f.write = i == 0;
        else if (IsCall(n.op)) f = { false, index, on, i };
        else if (n.op == OpStructMemberContext || n.op == OpInterfaceContext || (n.op == OpArrayGetByRef && i == 0)
                 || (isContext && i == 1) || (n.op == OpSwitchValue && IsSwitchResult(n, i))) f = fate;
        CollectUses(s, c, f, isContext && i == 1 ? n.first : -1, out);
    }
}

} // namespace

std::vector<PropertyUse> PropertyUses(const Script& s) {
    std::vector<PropertyUse> out;
    for (int32_t n : s.statements) CollectUses(s, n, {}, -1, out);
    return out;
}

// ── what runs after what ─────────────────────────────────────────────────────

std::vector<bool> Reached(const Script& s, int32_t entry) {
    if (!s.Complete()) return {};
    const int32_t start = s.StatementAt(entry);
    if (start < 0) return {};
    const int32_t count = static_cast<int32_t>(s.statements.size());
    std::vector<bool> seen(count, false);
    std::vector<int32_t> todo{ start };
    auto go = [&](int32_t i) { if (i >= 0 && i < count && !seen[i]) { seen[i] = true; todo.push_back(i); } };
    seen[start] = true;
    // The call runs from the first statement to the computed jump before it is at the entry. With a flow stack, what it
    // pushes there is the return that the event's last pop leads to.
    go(0);
    while (!todo.empty()) {
        const int32_t i = todo.back();
        todo.pop_back();
        const int32_t root = s.statements[i];
        const Node& n = s.nodes[root];
        if (IsJump(n.op)) go(s.StatementAt(static_cast<int32_t>(n.num)));
        // A statement's nodes are the ones up to the next statement's. What a latent call goes on from is in there.
        const int32_t stop = i + 1 < count ? s.statements[i + 1] : static_cast<int32_t>(s.nodes.size());
        for (int32_t k = root; k < stop; ++k)
            if (s.nodes[k].op == OpSkipOffsetConst) go(s.StatementAt(static_cast<int32_t>(s.nodes[k].num)));
        const bool ends = n.op == OpJump || n.op == OpPopExecutionFlow || n.op == OpComputedJump || n.op == OpReturn
                       || n.op == OpEndOfScript;
        if (!ends) go(i + 1);
    }
    return seen;
}

// ── text ─────────────────────────────────────────────────────────────────────

namespace {

std::string Hex(uint64_t v) {
    char buf[24];
    std::snprintf(buf, sizeof buf, "0x%llX", static_cast<unsigned long long>(v));
    return buf;
}
std::string Offset(int64_t v) {
    char buf[24];
    std::snprintf(buf, sizeof buf, "0x%04llX", static_cast<unsigned long long>(v));
    return buf;
}

// The shortest text that reads back as the same number. A whole number keeps a ".0", so it is not taken for an int.
template <class T> std::string Number(T v) {
    char buf[64];
    const auto r = std::to_chars(buf, buf + sizeof buf, v);
    std::string t(buf, r.ptr);
    if (t.find_first_of(".en") == std::string::npos) t += ".0";   // also leaves "inf" and "nan" alone
    return t;
}

std::string Quoted(const std::string& utf8, bool cut) {
    std::string out = "\"";
    for (const char c : utf8) {
        switch (c) {
        case '"': out += "\\\""; break;
        case '\\': out += "\\\\"; break;
        case '\n': out += "\\n"; break;
        case '\r': out += "\\r"; break;
        case '\t': out += "\\t"; break;
        default:
            if (static_cast<unsigned char>(c) < 0x20) {
                char b[8];
                std::snprintf(b, sizeof b, "\\x%02X", static_cast<unsigned char>(c));
                out += b;
            } else {
                out += c;
            }
        }
    }
    return out + (cut ? "\xE2\x80\xA6\"" : "\"");
}

class Writer {
public:
    Writer(const Script& s, Names& names, std::vector<Call>& calls, const Folding* folding)
        : s_(s), names_(names), calls_(calls), folding_(folding) {}

    std::string Statement(const Node& n) {
        switch (n.op) {
        case OpReturn: {
            const Node* v = Arg(n, 0);
            return !v || v->op == OpNothing ? "return" : "return " + Text(*v);
        }
        case OpJump: return "goto " + Offset(n.num);
        case OpJumpIfNot: return "if not (" + Sub(n, 0) + ") goto " + Offset(n.num);
        case OpComputedJump: return "goto [" + Sub(n, 0) + "]";
        case OpPushExecutionFlow: return "push " + Offset(n.num);
        case OpPopExecutionFlow: return "pop";
        case OpPopExecutionFlowIfNot: return "if not (" + Sub(n, 0) + ") pop";
        case OpEndOfScript: return "end";
        case OpNothing: case OpNothingInt32: case OpDeprecated4A: return "nop";
        case OpTracepoint: case OpWireTracepoint: case OpBreakpoint: case OpInstrumentationEvent: return "nop (debug)";
        default: return Text(n);
        }
    }

private:
    const Script&      s_;
    Names&             names_;
    std::vector<Call>& calls_;
    const Folding*     folding_;
    bool               inContext_ = false;   // the expression belongs to the object that is written before it

    const Node* Arg(const Node& n, int index) const {
        int32_t c = n.first;
        while (c >= 0 && index-- > 0) c = s_.nodes[c].next;
        return c < 0 ? nullptr : &s_.nodes[c];
    }
    std::string Sub(const Node& n, int index) {
        const Node* a = Arg(n, index);
        return a ? Text(*a) : "?";
    }
    std::string List(const Node& n, int from) {
        std::string out;
        int i = 0;
        for (int32_t c = n.first; c >= 0; c = s_.nodes[c].next, ++i) {
            if (i < from) continue;
            if (i > from) out += ", ";
            out += Text(s_.nodes[c]);
            if (out.size() > kMaxLineChars) break;   // the line is cut there anyway
        }
        return out;
    }
    std::string Pairs(const Node& n, int from) {
        std::string out;
        int i = 0;
        for (int32_t c = n.first; c >= 0; c = s_.nodes[c].next, ++i) {
            if (i < from) continue;
            if (i > from) out += (i - from) % 2 ? ": " : ", ";
            out += Text(s_.nodes[c]);
            if (out.size() > kMaxLineChars) break;
        }
        return out;
    }
    std::string Or(std::string name, uint64_t addr) { return name.empty() ? Hex(addr) : name; }
    std::string NameAt(int32_t data) {
        std::string t = names_.Name(s_.bytes.data() + data);
        return t.empty() ? "?" : t;
    }
    template <class T> std::string Numbers(int32_t data, int first, int count) {
        std::string out;
        for (int i = 0; i < count; ++i) {
            T v;
            std::memcpy(&v, s_.bytes.data() + data + (first + i) * sizeof(T), sizeof(T));
            if (i) out += ", ";
            out += Number(v);
        }
        return out;
    }
    std::string Reals(const Node& n, int first, int count) {
        return s_.format.wideVectors ? Numbers<double>(n.data, first, count) : Numbers<float>(n.data, first, count);
    }

    std::string StringAt(const Node& n) {
        std::string t;
        bool cut = false;
        if (n.op == OpUnicodeStringConst) {
            std::u16string wide;
            for (int32_t p = n.data; p + 2 < n.end; p += 2) {
                char16_t c;
                std::memcpy(&c, s_.bytes.data() + p, 2);
                if (wide.size() >= kMaxStringChars) { cut = true; break; }
                wide += c;
            }
            if (cut && (wide.back() & 0xFC00) == 0xD800) wide.pop_back();
            t = Utf8Helpers::EncodeUtf16(reinterpret_cast<const wchar_t*>(wide.data()), wide.size());
        } else {
            // One byte a character, of which only the ASCII ones are written: a wider string is the other kind.
            const char* p = reinterpret_cast<const char*>(s_.bytes.data() + n.data);
            const size_t len = static_cast<size_t>(n.end - 1 - n.data);
            cut = len > kMaxStringChars;
            t = Utf8Helpers::Sanitize(std::string(p, (std::min)(len, kMaxStringChars)));
        }
        return Quoted(t, cut);
    }

    std::string TextConstant(const Node& n) {
        switch (n.num) {
        case TextEmpty: return "Text(\"\")";
        case TextLocalized: case TextLocalizedNotes: {   // source, key, namespace
            const Node* src = Arg(n, 0);
            return "Text(" + (src ? Text(*src) : "?") + ", key=" + Sub(n, 1) + ", ns=" + Sub(n, 2) + ")";
        }
        case TextTable: return "TableText(" + Sub(n, 0) + ", key=" + Sub(n, 1) + ")";
        default: return "Text(" + Sub(n, 0) + ")";
        }
    }

    // What an assignment puts into its left side.
    std::string Filled(const Node& n) {
        switch (n.op) {
        case OpSetArray: return "[" + List(n, 1) + "]";
        case OpSetSet: return "{" + List(n, 1) + "}";
        case OpSetMap: return "{" + Pairs(n, 1) + "}";
        case OpBindDelegate: return "bind(" + Sub(n, 1) + ", '" + NameAt(n.data) + "')";
        default: return Sub(n, 1);
        }
    }

    std::string CallText(const Node& n, bool mine) {
        const size_t slot = calls_.size();
        calls_.push_back({});
        Call c;
        std::string head;
        if (n.op == OpVirtualFunction || n.op == OpLocalVirtualFunction) {
            c.name = NameAt(n.data);
            c.onSelf = mine;
            head = c.name;
        } else {
            c.func = n.ptr;
            c.name = Or(names_.Function(n.ptr), n.ptr);
            head = c.name;
            // A static function belongs to no object, so the line says whose it is.
            if (n.op == OpCallMath)
                if (const std::string cls = names_.FunctionClass(n.ptr); !cls.empty()) head = cls + "." + head;
        }
        if (const Node* a = Arg(n, 0))
            if (a->op == OpIntConst || a->op == OpIntConstByte || a->op == OpIntZero || a->op == OpIntOne)
                c.entry = a->op == OpIntOne ? 1 : static_cast<int32_t>(a->num);
        calls_[slot] = std::move(c);
        return head + "(" + List(n, 0) + ")";
    }

    std::string CastText(const Node& n) {
        // UE4 numbers the three it has apart; UE 5.0 alone has casts for containers and vectors.
        const char* to = nullptr;
        if (s_.format.ueVersion != 0 && s_.format.ueVersion < 500) {
            to = n.num == 0x46 ? "interface" : n.num == 0x47 || n.num == 0x49 ? "bool" : nullptr;
        } else if (n.num <= 2) {
            to = n.num == 0 ? "interface" : "bool";
        } else if (n.num == 3) {
            to = "float";
        } else if (s_.format.ueVersion == 500) {
            static const char* const k50[] = { "float[]", "set<float>", "double", "double[]", "set<double>",
                                               "Vector3f", "Vector" };
            to = n.num >= 4 && n.num <= 10 ? k50[n.num - 4] : n.num <= 0x12 ? "map" : nullptr;
        } else if (n.num == 4) {
            to = "double";
        }
        return (to ? std::string(to) : "cast#" + std::to_string(n.num)) + "(" + Sub(n, 0) + ")";
    }

    std::string Text(const Node& n) {
        // Who an expression belongs to is for its own head only: an argument of it is the running object's again.
        const bool mine = !inContext_;
        inContext_ = false;
        switch (n.op) {
        case OpLocalVariable:
            if (folding_)
                if (const auto it = folding_->values.find(n.ptr); it != folding_->values.end()) return Filled(s_.nodes[it->second]);
            return Or(names_.Property(n.ptr), n.ptr);
        case OpLocalOutVariable:
            return Or(names_.Property(n.ptr), n.ptr);
        case OpInstanceVariable:
            return (mine ? "self." : "") + Or(names_.Property(n.ptr), n.ptr);
        case OpDefaultVariable:
            return (mine ? "default." : "") + Or(names_.Property(n.ptr), n.ptr);
        case OpClassSparseDataVariable:
            return (mine ? "sparse." : "") + Or(names_.Property(n.ptr), n.ptr);
        case OpPropertyConst: return "property'" + Or(names_.Property(n.ptr), n.ptr) + "'";
        case OpBitFieldConst: return "bit(" + Or(names_.Property(n.ptr), n.ptr) + ", " + std::to_string(n.num) + ")";
        case OpSelf: return "self";
        case OpLet: case OpLetObj: case OpLetWeakObjPtr: case OpLetBool: case OpLetDelegate:
        case OpLetMulticastDelegate:
            return Sub(n, 0) + " = " + Sub(n, 1);
        case OpLetValueOnPersistentFrame:
            return "frame." + Or(names_.Property(n.ptr), n.ptr) + " = " + Sub(n, 0);
        case OpSetArray: case OpSetSet: case OpSetMap: case OpBindDelegate:
            return Sub(n, 0) + " = " + Filled(n);
        case OpArrayConst: return "[" + List(n, 0) + "]";
        case OpSetConst: return "{" + List(n, 0) + "}";
        case OpMapConst: return "{" + Pairs(n, 0) + "}";
        case OpArrayGetByRef: {
            inContext_ = !mine;
            std::string head = Sub(n, 0);
            return head + "[" + Sub(n, 1) + "]";
        }
        case OpStructMemberContext: {
            inContext_ = !mine;
            return Sub(n, 0) + "." + Or(names_.Property(n.ptr), n.ptr);
        }
        case OpInterfaceContext: {
            inContext_ = !mine;
            return Sub(n, 0);
        }
        case OpContext: case OpContextFailSilent: case OpClassContext: {
            inContext_ = !mine;
            std::string head = Sub(n, 0);
            inContext_ = true;
            std::string tail = Sub(n, 1);
            inContext_ = false;
            return head + "." + tail;
        }
        case OpFinalFunction: case OpLocalFinalFunction: case OpCallMath: case OpVirtualFunction:
        case OpLocalVirtualFunction:
            return CallText(n, mine);
        case OpCallMulticastDelegate: return Sub(n, 0) + ".Broadcast(" + List(n, 1) + ")";
        case OpAddMulticastDelegate: return Sub(n, 0) + " += " + Sub(n, 1);
        case OpRemoveMulticastDelegate: return Sub(n, 0) + " -= " + Sub(n, 1);
        case OpClearMulticastDelegate: return Sub(n, 0) + ".Clear()";
        case OpInstanceDelegate: return "bind(self, '" + NameAt(n.data) + "')";
        case OpIntConst: case OpIntConstByte: case OpByteConst: case OpInt64Const: return std::to_string(n.num);
        case OpUInt64Const: return std::to_string(static_cast<uint64_t>(n.num));
        case OpIntZero: return "0";
        case OpIntOne: return "1";
        case OpTrue: return "true";
        case OpFalse: return "false";
        case OpNoObject: case OpNoInterface: return "None";
        case OpFloatConst: return Numbers<float>(n.data, 0, 1);
        case OpDoubleConst: return Numbers<double>(n.data, 0, 1);
        case OpVectorConst: return "Vector(" + Reals(n, 0, 3) + ")";
        case OpVector3fConst: return "Vector3f(" + Numbers<float>(n.data, 0, 3) + ")";
        case OpRotationConst: return "Rotator(" + Reals(n, 0, 3) + ")";   // pitch, yaw, roll
        case OpTransformConst:
            return "Transform(rot=(" + Reals(n, 0, 4) + "), loc=(" + Reals(n, 4, 3) + "), scale=(" + Reals(n, 7, 3)
                 + "))";
        case OpStringConst: case OpUnicodeStringConst: return StringAt(n);
        case OpNameConst: return "'" + NameAt(n.data) + "'";
        case OpTextConst: return TextConstant(n);
        case OpObjectConst: return n.ptr ? Or(names_.Object(n.ptr), n.ptr) : "None";
        case OpSoftObjectConst: return "Soft(" + Sub(n, 0) + ")";
        case OpFieldPathConst: return "FieldPath(" + Sub(n, 0) + ")";
        case OpSkipOffsetConst: return "@" + Offset(n.num);
        case OpStructConst: return Or(names_.Type(n.ptr), n.ptr) + "(" + List(n, 0) + ")";
        case OpDynamicCast: case OpInterfaceToObjCast: case OpObjToInterfaceCast: case OpCrossInterfaceCast:
            return "Cast<" + Or(names_.Type(n.ptr), n.ptr) + ">(" + Sub(n, 0) + ")";
        case OpMetaCast: return "ClassCast<" + Or(names_.Type(n.ptr), n.ptr) + ">(" + Sub(n, 0) + ")";
        case OpCast: return CastText(n);
        case OpSwitchValue: {
            std::string out = "select(" + Sub(n, 0);
            int i = 1;
            for (const Node* c = Arg(n, 1); c; c = c->next >= 0 ? &s_.nodes[c->next] : nullptr, ++i) {
                if (i > 2 * n.num) out += ", else " + Text(*c);
                else out += (i % 2 ? ", " : ": ") + Text(*c);
                if (out.size() > kMaxLineChars) break;
            }
            return out + ")";
        }
        case OpAssert: return "assert(" + Sub(n, 0) + ")";
        case OpSkip: return Sub(n, 0);
        case OpRtfmTransact: return "transaction { " + List(n, 0) + " }";
        case OpRtfmStopTransact: return "stop";
        case OpRtfmAbortIfNot: return "abort transaction if not (" + Sub(n, 0) + ")";
        case OpRtfmAbort: return "abort transaction";
        case OpNothing: return "nothing";
        // A statement inside another one: only a transaction holds them.
        case OpReturn: case OpJump: case OpJumpIfNot: case OpComputedJump: case OpPushExecutionFlow:
        case OpPopExecutionFlow: case OpPopExecutionFlowIfNot: case OpNothingInt32: case OpDeprecated4A:
        case OpTracepoint: case OpWireTracepoint: case OpBreakpoint: case OpInstrumentationEvent: case OpEndOfScript:
            return Statement(n);
        default: return OpName(n.op) ? OpName(n.op) : "?";
        }
    }
};

} // namespace

// ── temporaries written where they are used ──────────────────────────────────

namespace {

struct Effect {
    std::vector<uint64_t> reads, writes;   // locals
    bool readsWorld = false, writesWorld = false;

    void Add(const Effect& o) {
        reads.insert(reads.end(), o.reads.begin(), o.reads.end());
        writes.insert(writes.end(), o.writes.begin(), o.writes.end());
        readsWorld |= o.readsWorld;
        writesWorld |= o.writesWorld;
    }
};

bool Meet(const std::vector<uint64_t>& a, const std::vector<uint64_t>& b) {
    return std::any_of(a.begin(), a.end(), [&](uint64_t x) { return std::find(b.begin(), b.end(), x) != b.end(); });
}

// Can the two be evaluated in either order? sharedFrame: the locals are an event graph's, which outlive one event, so a
// call that leads to another event can reach them.
bool Commute(const Effect& a, const Effect& b, bool sharedFrame) {
    if (Meet(a.writes, b.reads) || Meet(a.writes, b.writes) || Meet(a.reads, b.writes)) return false;
    if ((a.writesWorld && (b.readsWorld || b.writesWorld)) || (b.writesWorld && a.readsWorld)) return false;
    if (!sharedFrame) return true;
    return !(a.writesWorld && !(b.reads.empty() && b.writes.empty()))
        && !(b.writesWorld && !(a.reads.empty() && a.writes.empty()));
}

// One step of evaluating a statement.
struct Atom {
    Effect   effect;
    uint64_t local = 0;          // it reads this local, and its value could stand here instead
    bool     sometimes = false;  // in a part that may not be evaluated
    bool     changed   = false;  // the call it is an argument of may assign it
};

// A statement's steps, in the order its text is read: arguments from left to right and then the call, the right side of
// an assignment and then the left.
class Steps {
public:
    Steps(const Script& s, Names& names) : s_(s), names_(names) {}
    std::vector<Atom> atoms;
    bool opaque = false;         // holds statements of its own

    void Eval(int32_t index, bool ofContext = false) {
        const Node& n = s_.nodes[index];
        if (AssignsFirst(n.op)) {
            Value(n);
            Place(n.first, n.op == OpAddMulticastDelegate || n.op == OpRemoveMulticastDelegate, ofContext);
            Assign(n.first);
            return;
        }
        switch (n.op) {
        case OpLocalVariable: Read(n.ptr, n.ptr); return;
        case OpLocalOutVariable: Read(n.ptr, 0); World(false); return;   // the caller's own variable
        case OpInstanceVariable: case OpDefaultVariable: case OpClassSparseDataVariable: World(false); return;
        case OpLetValueOnPersistentFrame: Children(n, 0); World(true); return;
        case OpContext: case OpContextFailSilent: case OpClassContext:
            Eval(n.first, ofContext);
            Member(n, [&](int32_t member) { Eval(member, true); });
            return;
        case OpStructMemberContext: case OpInterfaceContext: Eval(n.first, ofContext); return;
        case OpArrayGetByRef:
            Eval(n.first, ofContext);
            Children(n, 1);
            return;
        case OpSwitchValue: {
            Eval(n.first);
            const Maybe maybe(*this, true);
            Children(n, 1);
            return;
        }
        case OpFinalFunction: case OpLocalFinalFunction: case OpCallMath: case OpVirtualFunction:
        case OpLocalVirtualFunction: {
            const bool byName = n.op == OpVirtualFunction || n.op == OpLocalVirtualFunction;
            const uint64_t func = !byName ? n.ptr : ofContext ? 0 : names_.OnSelf(names_.Name(s_.bytes.data() + n.data));
            Call(n, 0, func ? names_.Describe(func) : Callee{});
            return;
        }
        case OpCallMulticastDelegate: Call(n, 1, {}); return;
        case OpRtfmTransact: case OpRtfmStopTransact: case OpRtfmAbortIfNot: case OpRtfmAbort: opaque = true; return;
        default: Children(n, 0); return;
        }
    }
    // What an assignment puts into its left side.
    void Value(const Node& assignment) { Children(assignment, 1); }

    // Is what this statement assigns another variable's value, so that the two read as one variable?
    bool IsCopy(const Node& assignment) const {
        switch (assignment.op) {
        case OpSetArray: case OpSetSet: case OpSetMap: case OpBindDelegate: return false;
        default: break;
        }
        int32_t c = Holder(s_.nodes[assignment.first].next);
        while (s_.nodes[c].op == OpContext || s_.nodes[c].op == OpContextFailSilent || s_.nodes[c].op == OpClassContext)
            c = Holder(s_.nodes[s_.nodes[c].first].next);
        return IsVariable(s_.nodes[c].op);
    }

private:
    const Script& s_;
    Names&        names_;
    bool          sometimes_ = false;

    struct Maybe {
        Maybe(Steps& steps, bool may) : steps_(steps), was_(steps.sometimes_) { steps_.sometimes_ |= may; }
        ~Maybe() { steps_.sometimes_ = was_; }
        Steps& steps_;
        bool   was_;
    };
    // What follows an object is skipped, arguments and all, when there is no object.
    template <class F> void Member(const Node& context, F each) {
        const Node& object = s_.nodes[context.first];
        const Maybe maybe(*this, object.op != OpSelf && object.op != OpObjectConst);
        each(object.next);
    }

    Atom& Step() {
        atoms.emplace_back();
        atoms.back().sometimes = sometimes_;
        return atoms.back();
    }
    // The value that this one is a part of.
    int32_t Holder(int32_t index) const {
        for (;;) {
            const Node& n = s_.nodes[index];
            if (n.op != OpStructMemberContext && n.op != OpInterfaceContext && n.op != OpArrayGetByRef) return index;
            index = n.first;
        }
    }
    void Read(uint64_t local, uint64_t replaceable) {
        Atom& a = Step();
        a.effect.reads.push_back(local);
        a.local = replaceable;
    }
    void World(bool write) {
        Atom& a = Step();
        a.effect.readsWorld = true;
        a.effect.writesWorld = write;
    }
    void Children(const Node& n, int from) {
        int i = 0;
        for (int32_t c = n.first; c >= 0; c = s_.nodes[c].next, ++i)
            if (i >= from) Eval(c);
    }
    // What is evaluated to find the place that is assigned. `reads`: a local there is also read.
    void Place(int32_t index, bool reads, bool ofContext) {
        const Node& n = s_.nodes[index];
        switch (n.op) {
        case OpLocalVariable: case OpLocalOutVariable: if (reads) Read(n.ptr, 0); return;
        case OpStructMemberContext: case OpInterfaceContext: Place(n.first, true, ofContext); return;
        case OpArrayGetByRef:
            Place(n.first, true, ofContext);
            Children(n, 1);
            return;
        case OpContext: case OpContextFailSilent: case OpClassContext:
            Eval(n.first, ofContext);
            Member(n, [&](int32_t member) { Place(member, reads, true); });
            return;
        default: Eval(index, ofContext); return;
        }
    }
    void Assign(int32_t index) {
        const Node& n = s_.nodes[index];
        switch (n.op) {
        case OpLocalVariable: Step().effect.writes.push_back(n.ptr); return;
        case OpLocalOutVariable: World(true); atoms.back().effect.writes.push_back(n.ptr); return;
        case OpStructMemberContext: case OpInterfaceContext: case OpArrayGetByRef: Assign(n.first); return;
        case OpContext: case OpContextFailSilent: case OpClassContext: Assign(s_.nodes[n.first].next); return;
        case OpInstanceVariable: case OpDefaultVariable: case OpClassSparseDataVariable: World(true); return;
        default: return;             // a value: nobody sees what is written to it
        }
    }
    void Call(const Node& n, int firstArg, const Callee& callee) {
        const auto has = [](uint64_t mask, int i) { return i >= 64 || (mask >> i & 1) != 0; };
        int i = -firstArg;
        for (int32_t c = n.first; c >= 0; c = s_.nodes[c].next, ++i) {
            if (i >= 0 && i < 64 && has(callee.outs, i)) { Place(c, false, false); continue; }
            const size_t first = atoms.size();
            Eval(c);
            // The local that holds the argument is the first thing that was read for it.
            if (i >= 0 && has(callee.writes, i) && s_.nodes[Holder(c)].op == OpLocalVariable) atoms[first].changed = true;
        }
        World(!callee.readsOnly);
        i = -firstArg;
        for (int32_t c = n.first; c >= 0; c = s_.nodes[c].next, ++i)
            if (i >= 0 && has(callee.writes, i)) Assign(c);
    }
};

// The locals a compiler makes up. One that the Blueprint's author named stays a line of its own.
bool IsTemporary(const std::string& name) {
    for (const char* prefix : { "CallFunc_", "K2Node_", "Temp_" })
        if (name.rfind(prefix, 0) == 0) return true;
    return false;
}

} // namespace

Folding Fold(const Script& s, const std::vector<int32_t>& entries, Names& names) {
    constexpr int kMaxInlined = 40;     // nodes: what is written into one line, so that it stays one that can be read
    constexpr size_t kMaxRun  = 64;     // statements back from the one that reads
    const int32_t count = static_cast<int32_t>(s.statements.size());
    std::vector<bool> gone(count, false), target(count, false);   // target: something leads there
    Folding out;

    // A statement of the present run that stays so far. `value`: what it computes, without storing it.
    struct Unit {
        int32_t  statement = 0;
        uint64_t local = 0;              // the temporary it fills, if that is all it does and one place reads it
        int      nodes = 0;
        bool     copy = false;           // it is filled with another variable's value
        Effect   value, all;
    };
    if (s.Sound()) {
        const auto lead = [&](int64_t offset) {
            if (const int32_t i = s.StatementAt(static_cast<int32_t>(offset)); i >= 0) target[i] = true;
        };
        std::unordered_map<uint64_t, int> named;   // how often the script names a local
        bool sharedFrame = false;
        for (const Node& n : s.nodes) {
            if (IsJump(n.op) || n.op == OpSkipOffsetConst) lead(n.num);
            if (n.op == OpComputedJump) sharedFrame = true;
            if (IsVariable(n.op) || n.op == OpLetValueOnPersistentFrame || n.op == OpPropertyConst || n.op == OpBitFieldConst)
                ++named[n.ptr];
        }
        for (const int32_t e : entries) lead(e);

        std::vector<Unit> run;
        for (int32_t i = 0; i < count; ++i) {
            if (target[i]) run.clear();
            const int32_t root = s.statements[i];
            const Node& n = s.nodes[root];
            Steps steps(s, names);
            Unit u;
            u.statement = i;
            u.nodes = (i + 1 < count ? s.statements[i + 1] : static_cast<int32_t>(s.nodes.size())) - root;
            const Node* left = AssignsFirst(n.op) ? &s.nodes[n.first] : nullptr;
            if (left && left->op == OpLocalVariable && s.nodes[n.first].next >= 0 && n.op != OpAddMulticastDelegate
                && n.op != OpRemoveMulticastDelegate && named[left->ptr] == 2 && IsTemporary(names.Property(left->ptr)))
                u.local = left->ptr;
            u.copy = u.local && steps.IsCopy(n);
            if (u.local) steps.Value(n);
            else steps.Eval(root);
            if (steps.opaque) { run.clear(); continue; }

            struct Use { int unit; size_t atom; };
            std::vector<Use> uses;
            for (size_t a = 0; a < steps.atoms.size(); ++a)
                if (const uint64_t local = steps.atoms[a].local)
                    for (size_t k = run.size(); k-- > 0 && run.size() - k <= kMaxRun;)
                        if (run[k].local == local) { uses.push_back({ static_cast<int>(k), a }); break; }
            // The nearest first: what moves later has then only to pass what really stays.
            std::sort(uses.begin(), uses.end(), [](const Use& a, const Use& b) { return a.unit > b.unit; });

            std::vector<Use> taken;
            int inlined = 0;
            for (const Use& use : uses) {
                const Unit& from = run[use.unit];
                const auto passes = [&](const Effect& e) { return Commute(from.value, e, sharedFrame); };
                const Atom& at = steps.atoms[use.atom];
                bool ok = inlined + from.nodes <= kMaxInlined
                       && !(at.sometimes && (from.value.writesWorld || !from.value.writes.empty()))
                       && !(at.changed && from.copy);     // it is the temporary that changes, not what it is a copy of
                for (size_t k = use.unit + 1; ok && k < run.size(); ++k) {
                    const auto t = std::find_if(taken.begin(), taken.end(), [&](const Use& x) { return x.unit == static_cast<int>(k); });
                    if (t == taken.end()) ok = passes(run[k].all);
                    else if (t->atom < use.atom) ok = passes(run[k].value);
                }
                for (size_t a = 0; ok && a < use.atom; ++a)
                    if (std::none_of(taken.begin(), taken.end(), [&](const Use& x) { return x.atom == a; }))
                        ok = passes(steps.atoms[a].effect);
                if (!ok) continue;
                taken.push_back(use);
                inlined += from.nodes;
            }
            for (const Use& use : taken) out.values[run[use.unit].local] = s.statements[run[use.unit].statement];
            if (!taken.empty()) {
                // A line that would be cut short hides what was written into it.
                std::vector<Call> calls;
                if (Writer(s, names, calls, &out).Statement(n).size() > kMaxLineChars) {
                    for (const Use& use : taken) out.values.erase(run[use.unit].local);
                    taken.clear();
                    inlined = 0;
                }
            }
            for (const Use& use : taken) {
                steps.atoms[use.atom].effect = run[use.unit].value;
                gone[run[use.unit].statement] = true;
            }
            u.nodes += inlined;
            for (const Atom& a : steps.atoms) u.value.Add(a.effect);
            u.all = u.value;
            if (u.local) u.all.writes.push_back(u.local);
            for (const Use& use : taken) run.erase(run.begin() + use.unit);   // from the last to the first
            run.push_back(std::move(u));
            switch (n.op) {
            case OpJump: case OpJumpIfNot: case OpComputedJump: case OpPopExecutionFlow: case OpPopExecutionFlowIfNot:
            case OpReturn: case OpEndOfScript: run.clear(); break;
            default: break;
            }
        }
    }
    int32_t from = -1;
    for (int32_t i = 0; i < count; ++i) {
        const int32_t at = s.nodes[s.statements[i]].at;
        if (gone[i]) {
            if (target[i]) from = at;
            continue;
        }
        out.lines.push_back(i);
        out.from.push_back(from < 0 ? at : from);
        from = -1;
    }
    return out;
}

Line Write(const Script& s, int32_t statement, Names& names, const Folding* folding) {
    Line line;
    const Node& n = s.nodes[s.statements[statement]];
    line.at = n.at;
    line.op = n.op;
    if (IsJump(n.op)) line.target = static_cast<int32_t>(n.num);
    line.text = Writer(s, names, line.calls, folding).Statement(n);
    if (line.text.size() > kMaxLineChars) {
        size_t cut = kMaxLineChars;
        while (cut > 0 && (static_cast<unsigned char>(line.text[cut]) & 0xC0) == 0x80) --cut;
        line.text.resize(cut);
        line.text += "\xE2\x80\xA6";
    }
    return line;
}

} // namespace Phrase
