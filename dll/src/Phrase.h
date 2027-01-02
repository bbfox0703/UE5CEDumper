#pragma once

// ============================================================
// Phrase — フラーゼ, captain of the Magic Special Forces (Frieren roster, "phrase / expression")
// ScriptDecoder: reads a Blueprint function's bytecode (UStruct::Script) into a tree of expressions, writes each
// statement as one line of text, and answers what runs after what.
//
// Pure: it is given the bytes, and the names of what they point at come through a caller's Names. No game memory,
// no Win32. Aura reads the script and supplies the names.
//
// It never guesses. A byte that is no known opcode, or an operand that runs past the end, stops it there, and Script
// says where and why: after one wrong length everything that follows is misread.
// ============================================================

#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace Phrase {

// The opcodes, as EExprToken names them. Their values did not move from UE 4.11 to 5.9: a later engine adds some.
enum Op : uint8_t {
    OpLocalVariable = 0x00, OpInstanceVariable = 0x01, OpDefaultVariable = 0x02, OpReturn = 0x04,
    OpJump = 0x06, OpJumpIfNot = 0x07, OpAssert = 0x09, OpNothing = 0x0B, OpNothingInt32 = 0x0C,
    OpLet = 0x0F, OpBitFieldConst = 0x11, OpClassContext = 0x12, OpMetaCast = 0x13, OpLetBool = 0x14,
    OpEndParmValue = 0x15, OpEndFunctionParms = 0x16, OpSelf = 0x17, OpSkip = 0x18, OpContext = 0x19,
    OpContextFailSilent = 0x1A, OpVirtualFunction = 0x1B, OpFinalFunction = 0x1C, OpIntConst = 0x1D,
    OpFloatConst = 0x1E, OpStringConst = 0x1F, OpObjectConst = 0x20, OpNameConst = 0x21, OpRotationConst = 0x22,
    OpVectorConst = 0x23, OpByteConst = 0x24, OpIntZero = 0x25, OpIntOne = 0x26, OpTrue = 0x27, OpFalse = 0x28,
    OpTextConst = 0x29, OpNoObject = 0x2A, OpTransformConst = 0x2B, OpIntConstByte = 0x2C, OpNoInterface = 0x2D,
    OpDynamicCast = 0x2E, OpStructConst = 0x2F, OpEndStructConst = 0x30, OpSetArray = 0x31, OpEndArray = 0x32,
    OpPropertyConst = 0x33, OpUnicodeStringConst = 0x34, OpInt64Const = 0x35, OpUInt64Const = 0x36,
    OpDoubleConst = 0x37, OpCast = 0x38, OpSetSet = 0x39, OpEndSet = 0x3A, OpSetMap = 0x3B, OpEndMap = 0x3C,
    OpSetConst = 0x3D, OpEndSetConst = 0x3E, OpMapConst = 0x3F, OpEndMapConst = 0x40, OpVector3fConst = 0x41,
    OpStructMemberContext = 0x42, OpLetMulticastDelegate = 0x43, OpLetDelegate = 0x44,
    OpLocalVirtualFunction = 0x45, OpLocalFinalFunction = 0x46, OpLocalOutVariable = 0x48, OpDeprecated4A = 0x4A,
    OpInstanceDelegate = 0x4B, OpPushExecutionFlow = 0x4C, OpPopExecutionFlow = 0x4D, OpComputedJump = 0x4E,
    OpPopExecutionFlowIfNot = 0x4F, OpBreakpoint = 0x50, OpInterfaceContext = 0x51, OpObjToInterfaceCast = 0x52,
    OpEndOfScript = 0x53, OpCrossInterfaceCast = 0x54, OpInterfaceToObjCast = 0x55, OpWireTracepoint = 0x5A,
    OpSkipOffsetConst = 0x5B, OpAddMulticastDelegate = 0x5C, OpClearMulticastDelegate = 0x5D, OpTracepoint = 0x5E,
    OpLetObj = 0x5F, OpLetWeakObjPtr = 0x60, OpBindDelegate = 0x61, OpRemoveMulticastDelegate = 0x62,
    OpCallMulticastDelegate = 0x63, OpLetValueOnPersistentFrame = 0x64, OpArrayConst = 0x65,
    OpEndArrayConst = 0x66, OpSoftObjectConst = 0x67, OpCallMath = 0x68, OpSwitchValue = 0x69,
    OpInstrumentationEvent = 0x6A, OpArrayGetByRef = 0x6B, OpClassSparseDataVariable = 0x6C,
    OpFieldPathConst = 0x6D, OpRtfmTransact = 0x70, OpRtfmStopTransact = 0x71, OpRtfmAbortIfNot = 0x72,
    OpRtfmAbort = 0x73,
};

// The engine's own name of an opcode without its EX_ ("InstanceVariable"); nullptr for a byte that is none.
const char* OpName(uint8_t op);

// What differs between engine versions. ueVersion is the DLL's 411..509 number.
struct Format {
    unsigned ueVersion      = 0;
    bool     wideVectors    = false;   // FVector and its kin hold doubles (UE 5.0)
    bool     plainText      = false;   // an FText constant is three strings and no kind byte (UE 4.11)
    bool     textNotes      = false;   // a second localized kind, with the notes, sits before the others (UE 5.8)
    int      eventBytes     = 1;       // after an instrumentation event's opcode: 4 up to UE 4.12, then a kind byte
    bool     eventNames     = false;   // ...that an inline event follows with its name (UE 4.14)
    static Format For(unsigned ueVersion);
};

// FScriptName in the bytecode: two name indices and a number, 12 bytes on every version.
constexpr int kScriptNameBytes = 12;

struct Node {
    int32_t  at    = 0;       // the opcode's offset in the script
    int32_t  end   = 0;       // one past the expression's last byte
    int32_t  first = -1;      // its first child in Script::nodes, and the sibling after it
    int32_t  next  = -1;
    uint64_t ptr   = 0;       // the property, function, class, struct or object the opcode names
    int64_t  num   = 0;       // an integer constant's value, a jump's target, an element count, a kind byte
    int32_t  data  = 0;       // where a string, a name or a float constant starts in the script
    uint8_t  op    = 0;
};

enum class Stop : uint8_t {
    None,             // decoded to EX_EndOfScript
    UnknownOpcode,
    PastEnd,          // an operand, a string or a list runs past the last byte
    TooDeep,          // expressions nested deeper than any compiler writes
    NoEndOfScript,    // the bytes ran out where a statement would start
};

struct Script {
    std::vector<uint8_t> bytes;
    Format               format;
    std::vector<Node>    nodes;
    std::vector<int32_t> statements;        // indices into nodes, in script order; EX_EndOfScript is the last
    Stop                 stop    = Stop::None;
    int32_t              stopAt  = 0;       // the offset it stopped at
    uint8_t              stopOp  = 0;       // the byte there (UnknownOpcode)
    int32_t              oddJumps = 0;      // jumps whose target is no statement's start: a sign of a misread script

    bool Complete() const { return stop == Stop::None; }
    // Decoded to its end, and every jump in it leads to a statement: what it says can be relied on.
    bool Sound() const { return Complete() && oddJumps == 0; }
    // The statement whose bytes hold this offset, as an index into `statements`; -1 for none.
    int32_t StatementHolding(int32_t offset) const;
    // The one that starts at it; -1 for none.
    int32_t StatementAt(int32_t offset) const;
};

Script Decode(std::vector<uint8_t> bytes, const Format& format);

// What a decoder's stop means, as a clause with the offset in it ("" when it did not stop).
std::string StopText(const Script& s);

// ── who uses which property ──────────────────────────────────────────────────

struct PropertyUse {
    uint64_t prop      = 0;
    int32_t  at        = 0;       // the offset of the opcode that accesses it
    uint8_t  op        = 0;       // that opcode: which kind of variable it is
    bool     write     = false;   // the statement assigns it, or a part of it
    // Handed to a function as an argument, itself or a part of it: the function can assign it through a reference. Which
    // function that is, and what it does, is not in this script. -1 when it is no argument.
    int32_t  call      = -1;      // the call, as an index into Script::nodes
    int32_t  on        = -1;      // the object it is called on, as one; -1 for the running object
    int32_t  arg       = -1;      // which argument, from 0
};
// Every access, in script order. Assigning Other.Field writes Field and reads Other; assigning Struct.Member writes
// both; assigning Array[i] writes Array and reads i. An argument is the same with `call` in place of `write`: passing
// Array[i] hands Array over and reads i, and a select hands over each value it can give. A broadcast hands over nothing: its receivers get copies.
std::vector<PropertyUse> PropertyUses(const Script& s);

// ── what runs after what ─────────────────────────────────────────────────────

// For each statement, whether it can run in a call that asks for the event at `entry`: what stands before the computed
// jump to it, jumps, the flow stack, and the points a latent call names to go on from. Empty when the script was not decoded to its end or no statement starts there.
std::vector<bool> Reached(const Script& s, int32_t entry);

// ── text ─────────────────────────────────────────────────────────────────────

// What a called function can do to the values around the call. What is not known stands at its worst.
struct Callee {
    bool     readsOnly = false;    // it changes nothing but its out parameters, and no class can override that
    uint64_t outs      = 0;        // the arguments that are results only, one bit each (bit 0 is the first)
    uint64_t writes    = ~0ull;    // the arguments it may assign
};

// The names of what the bytecode points at. A name that cannot be read is "" and prints as the address.
struct Names {
    virtual ~Names() = default;
    virtual std::string Property(uint64_t addr) = 0;
    virtual std::string Function(uint64_t addr) = 0;       // "ApplyDamage"
    virtual std::string FunctionClass(uint64_t addr) = 0;  // the class it is declared in
    virtual std::string Object(uint64_t addr) = 0;         // a constant: "Texture2D'/Game/UI/Icon.Icon'"
    virtual std::string Type(uint64_t addr) = 0;           // a class or a struct: "BP_Hero_C"
    virtual std::string Name(const uint8_t* scriptName) = 0;   // kScriptNameBytes bytes
    virtual uint64_t    OnSelf(const std::string&) { return 0; }   // the running object's function of that name
    virtual Callee      Describe(uint64_t) { return {}; }
};

struct Call {
    uint64_t    func  = 0;        // 0: called by name (a virtual call), so which function runs depends on the object
    std::string name;
    int32_t     entry = -1;       // the first argument, when it is an integer constant
    bool        onSelf = false;   // a call by name on the running object, so its own class says which function it is
};

struct Line {
    int32_t           at = 0;
    uint8_t           op = 0;
    std::string       text;
    int32_t           target = -1;   // where it jumps to, or what it pushes
    std::vector<Call> calls;         // in the order the text names them
};

// The longest string constant, and the longest line, that is written in full; a longer one ends in "…".
constexpr size_t kMaxStringChars = 400;
constexpr size_t kMaxLineChars   = 8000;

// ── temporaries written where they are used ──────────────────────────────────

// A script as fewer lines: a temporary of the compiler's (CallFunc_*, K2Node_*, Temp_*) that is filled once and read once
// is written at the place that reads it. Only where that reads as the same program: the two stand in one straight run of
// statements, and nothing that is evaluated between them can change the value or be changed by computing it later.
struct Folding {
    std::vector<int32_t> lines;     // the statements that stay, as indices into Script::statements
    std::vector<int32_t> from;      // for each, the offset that leads to its line: its own, or that of a folded statement
                                    // right before it, when a jump or an event leads to that one
    std::unordered_map<uint64_t, int32_t> values;   // a folded temporary -> the node of the statement that fills it
};
// `entries` are the offsets where an event graph's events start. A script that is not Sound() keeps all its lines.
Folding Fold(const Script& s, const std::vector<int32_t>& entries, Names& names);

// One statement as text, e.g. `self.Health = KismetMathLibrary.Subtract_DoubleDouble(self.Health, Damage)`.
Line Write(const Script& s, int32_t statement, Names& names, const Folding* folding = nullptr);

} // namespace Phrase
