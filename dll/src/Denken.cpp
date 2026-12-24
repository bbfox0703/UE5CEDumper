// ============================================================
// Denken — 鄧肯, 著重探知魔法的過程 native-code disassembly for Path 2 (see Denken.h)
// ============================================================

#include "Denken.h"

#include <Zydis/Zydis.h>

#include <array>
#include <unordered_map>
#include <unordered_set>

namespace Denken {
namespace {

// --- Tuning constants ---------------------------------------------------
// Total decoded-instruction budget across the thunk + any followed impls.
constexpr int    kInstrBudget   = 8192;
// Per-block guard (a single basic-block run before a terminator).
constexpr int    kBlockGuard    = 4096;
// Bytes read at a time. 4KB holds the vast majority of exec thunks and simple
// getter/setter impls whole; a longer body is read window by window, up to
// kBlockGuard instructions.
constexpr size_t kReadChunk     = 0x1000;
// Plausible field-displacement ceiling (128KB). UObjects can be large but a
// disp past this is almost certainly not a member field.
constexpr int64_t kDispLimit    = 0x20000;
// Max thunk->impl handoffs to follow (bounds fan-out on multi-call thunks).
constexpr int    kMaxFollow     = 6;

// Canonicalize a register to its largest enclosing GPR (eax/ax/al -> rax) so
// sub-register writes/reads compare cleanly. Returns the input unchanged for
// non-GPR / NONE.
inline ZydisRegister Canon(ZydisRegister r) {
    if (r == ZYDIS_REGISTER_NONE) return r;
    ZydisRegister c = ZydisRegisterGetLargestEnclosing(ZYDIS_MACHINE_MODE_LONG_64, r);
    return c != ZYDIS_REGISTER_NONE ? c : r;
}

// Volatile (caller-saved) GPRs under the Microsoft x64 ABI. A CALL clobbers
// these, so any this-alias living in one is dropped afterwards.
constexpr std::array<ZydisRegister, 7> kVolatile = {
    ZYDIS_REGISTER_RAX, ZYDIS_REGISTER_RCX, ZYDIS_REGISTER_RDX,
    ZYDIS_REGISTER_R8,  ZYDIS_REGISTER_R9,  ZYDIS_REGISTER_R10,
    ZYDIS_REGISTER_R11,
};

// Tracks which canonical GPRs currently alias the `this` pointer.
struct ThisRegs {
    std::vector<ZydisRegister> regs;
    bool Has(ZydisRegister r) const {
        r = Canon(r);
        for (auto x : regs) if (x == r) return true;
        return false;
    }
    void Add(ZydisRegister r) {
        r = Canon(r);
        if (r == ZYDIS_REGISTER_NONE) return;
        if (!Has(r)) regs.push_back(r);
    }
    void Remove(ZydisRegister r) {
        r = Canon(r);
        for (size_t i = 0; i < regs.size(); ++i)
            if (regs[i] == r) { regs.erase(regs.begin() + i); return; }
    }
    bool Empty() const { return regs.empty(); }
};

// Accumulates per-offset access stats; flushed to NativeFieldAccess at the end.
struct Accum {
    int32_t occurrences = 0;
    int32_t writeCount  = 0;
    uint8_t accessSize  = 0;
    bool    highConf    = false;
    // [DENKEN-WRITE-SITES] Distinct write sites, decode order, at most kMaxWriteSites between them: through a proven
    // `this`, and through any other base.
    std::vector<uintptr_t> thisSites;
    std::vector<uintptr_t> otherSites;
    bool    writeSitesTruncated = false;
};

struct Ctx {
    const MemReader&                       reader;
    const FunctionOf&                      functionOf;
    std::unordered_map<uint32_t, Accum>    byOffset;
    int                                    instrs       = 0;
    int                                    callsFollowed = 0;
    bool                                   budgetHit    = false;
};

// Record one [base+disp] access by the instruction at `ip`. highConf when base is a tracked this-alias.
void RecordAccess(Ctx& ctx, int64_t disp, uint8_t sizeBytes, bool isWrite, bool highConf, uintptr_t ip) {
    if (disp < 0 || disp >= kDispLimit) return;
    auto& a = ctx.byOffset[static_cast<uint32_t>(disp)];
    a.occurrences++;
    if (isWrite) {
        a.writeCount++;
        // [DENKEN-WRITE-SITES] Each writing instruction once: an impl reached by two calls is decoded twice, and its
        // write is one site however often it counts.
        bool known = false;
        for (uintptr_t s : a.thisSites) known = known || s == ip;
        for (uintptr_t s : a.otherSites) known = known || s == ip;
        if (!known) {
            auto& list = highConf ? a.thisSites : a.otherSites;
            if (a.thisSites.size() + a.otherSites.size() < kMaxWriteSites) {
                list.push_back(ip);
            } else if (highConf && !a.otherSites.empty()) {
                // A write through `this` is worth more than one through some other base: it takes the last of those.
                a.otherSites.pop_back();
                list.push_back(ip);
                a.writeSitesTruncated = true;
            } else {
                a.writeSitesTruncated = true;
            }
        }
    }
    if (sizeBytes && !a.accessSize) a.accessSize = sizeBytes;
    a.highConf = a.highConf || highConf;
}

// Walk the code from `startAddr` with `this` in `tr`: every way through the function where its extent is known, else
// the straight line.
// `depth` bounds thunk->impl recursion (0 = top thunk, 1 = followed impl).
void TraceBlock(Ctx& ctx, uintptr_t startAddr, ThisRegs tr, int depth);

// On a direct relative CALL/JMP whose target resolves into readable code,
// follow it as a thunk->impl handoff (this preserved in RCX). Returns true
// when a follow was performed.
bool TryFollow(Ctx& ctx, const ZydisDecodedInstruction& instr,
               const ZydisDecodedOperand* ops, uintptr_t ip,
               const ThisRegs& tr, int depth) {
    if (depth != 0) return false;                       // depth-1 only
    if (ctx.callsFollowed >= kMaxFollow) return false;
    if (!tr.Has(ZYDIS_REGISTER_RCX)) return false;       // not a this handoff
    if (instr.operand_count_visible < 1) return false;
    if (ops[0].type != ZYDIS_OPERAND_TYPE_IMMEDIATE) return false;  // indirect
    ZyanU64 target = 0;
    if (!ZYAN_SUCCESS(ZydisCalcAbsoluteAddress(&instr, &ops[0], ip, &target)))
        return false;
    if (target == 0 || target == ip) return false;
    ctx.callsFollowed++;
    ThisRegs callee;
    callee.Add(ZYDIS_REGISTER_RCX);                      // impl gets this in RCX
    TraceBlock(ctx, static_cast<uintptr_t>(target), callee, depth + 1);
    return true;
}

void TraceBlock(Ctx& ctx, uintptr_t startAddr, ThisRegs tr, int depth) {
    ZydisDecoder decoder;
    if (!ZYAN_SUCCESS(ZydisDecoderInit(&decoder, ZYDIS_MACHINE_MODE_LONG_64, ZYDIS_STACK_WIDTH_64))) return;

    std::vector<uint8_t> buf(kReadChunk);
    uintptr_t winAddr = 0;   // what buf holds: got bytes from here
    size_t    got     = 0;

    // Places still to be walked from, each with the registers that hold `this` on arrival. One instruction is walked
    // once, with the state of the way that reached it first.
    struct Way { uintptr_t at; ThisRegs tr; };
    std::vector<Way> ways{ { startAddr, tr } };
    std::unordered_set<uintptr_t> seen;
    int handoffs = 0;

    while (!ways.empty()) {
        uintptr_t ip = ways.back().at;
        tr = std::move(ways.back().tr);
        ways.pop_back();
        // [DENKEN-BRANCHES-2026-12-23] 0 = nobody knows: then no jump can be called one inside the function.
        const uintptr_t home = ctx.functionOf ? ctx.functionOf(ip) : 0;

        for (int step = 0; ; ++step) {
            if (seen.count(ip)) break;
            // Stopped with code still ahead: what was found is not all of it.
            if (ctx.instrs >= kInstrBudget) { ctx.budgetHit = true; return; }
            if (step >= kBlockGuard) { ctx.budgetHit = true; break; }
            // Outside the window, or a full window whose end the next instruction may cross: read on from here.
            if (ip < winAddr || ip - winAddr >= got ||
                (got == buf.size() && got - (ip - winAddr) < ZYDIS_MAX_INSTRUCTION_LENGTH)) {
                got = ctx.reader(ip, buf.data(), buf.size());
                winAddr = ip;
                if (got == 0) break;   // the end of readable memory
            }

            ZydisDecodedInstruction instr;
            ZydisDecodedOperand     ops[ZYDIS_MAX_OPERAND_COUNT];
            if (!ZYAN_SUCCESS(ZydisDecoderDecodeFull(
                    &decoder, buf.data() + (ip - winAddr), got - (ip - winAddr), &instr, ops)))
                break;   // undecodable byte (likely padding / past the body)
            seen.insert(ip);
            ctx.instrs++;

            // --- record [reg+disp] memory accesses ----------------------
            // (The long forms of NOP carry a memory operand and touch no memory.)
            for (uint8_t i = 0; i < instr.operand_count_visible && instr.mnemonic != ZYDIS_MNEMONIC_NOP; ++i) {
                const auto& op = ops[i];
                if (op.type != ZYDIS_OPERAND_TYPE_MEMORY) continue;
                if (op.mem.index != ZYDIS_REGISTER_NONE) continue;   // skip SIB-indexed
                if (op.mem.disp.size == 0) continue;                 // no displacement (Zydis v5: has_displacement removed; size is width in bits, 0 == absent)
                const ZydisRegister base = Canon(op.mem.base);
                if (base == ZYDIS_REGISTER_NONE) continue;           // absolute / RIP-less
                if (base == ZYDIS_REGISTER_RIP) continue;            // global, not a field
                const bool isThis = tr.Has(base);
                // Low-confidence path excludes stack-relative bases (locals).
                if (!isThis &&
                    (base == ZYDIS_REGISTER_RSP || base == ZYDIS_REGISTER_RBP))
                    continue;
                const bool isWrite =
                    (op.actions & ZYDIS_OPERAND_ACTION_MASK_WRITE) != 0;
                const uint8_t sz = static_cast<uint8_t>(op.size / 8);
                RecordAccess(ctx, op.mem.disp.value, sz, isWrite, isThis, ip);
            }

            const ZydisInstructionCategory cat = instr.meta.category;

            // --- terminators / transfers --------------------------------
            if (cat == ZYDIS_CATEGORY_RET) break;
            // Where every branch is followed, what comes after a trap is reached by one or is padding.
            if (home != 0 && instr.mnemonic == ZYDIS_MNEMONIC_INT3) break;

            if (cat == ZYDIS_CATEGORY_UNCOND_BR || cat == ZYDIS_CATEGORY_COND_BR) {
                ZyanU64 to = 0;
                if (instr.operand_count_visible < 1 || ops[0].type != ZYDIS_OPERAND_TYPE_IMMEDIATE ||
                    !ZYAN_SUCCESS(ZydisCalcAbsoluteAddress(&instr, &ops[0], ip, &to)))
                    to = 0;
                const auto target = static_cast<uintptr_t>(to);
                const bool leaves = cat == ZYDIS_CATEGORY_UNCOND_BR;
                if (target != 0 && home != 0 && ctx.functionOf(target) == home) {
                    if (!seen.count(target)) ways.push_back({ target, tr });
                } else if (leaves && target != 0 && depth == 0 && tr.Has(ZYDIS_REGISTER_RCX) && handoffs <= kMaxFollow) {
                    // Tail-call: it hands `this` (RCX) to other code, which is walked in its place.
                    ++handoffs;
                    ways.push_back({ target, tr });
                }
                if (leaves) break;
            }
            else if (cat == ZYDIS_CATEGORY_CALL) {
                TryFollow(ctx, instr, ops, ip, tr, depth);
                // The call clobbers volatile registers regardless.
                for (auto r : kVolatile) tr.Remove(r);
            }
            else if (instr.mnemonic == ZYDIS_MNEMONIC_MOV &&
                     instr.operand_count_visible >= 2 &&
                     ops[0].type == ZYDIS_OPERAND_TYPE_REGISTER &&
                     ops[1].type == ZYDIS_OPERAND_TYPE_REGISTER) {
                // reg<-reg MOV: propagate the this-tag (read src before clobber).
                const ZydisRegister dst = Canon(ops[0].reg.value);
                const ZydisRegister src = Canon(ops[1].reg.value);
                const bool srcIsThis = tr.Has(src);
                tr.Remove(dst);
                if (srcIsThis) tr.Add(dst);
            }
            else {
                // Standard clobber: drop the tag from any written register.
                for (uint8_t i = 0; i < instr.operand_count_visible; ++i) {
                    const auto& op = ops[i];
                    if (op.type != ZYDIS_OPERAND_TYPE_REGISTER) continue;
                    if ((op.actions & ZYDIS_OPERAND_ACTION_MASK_WRITE) == 0) continue;
                    tr.Remove(op.reg.value);
                }
            }

            // [W5-DENKEN-DEADGUARD] No "bail to save budget in a followed impl" guard here.
            // `if (tr.Empty() && ctx.callsFollowed == 0) { if (depth > 0) return; }` would be DEAD in every
            // reachable state: TryFollow counts the follow BEFORE it recurses, so callsFollowed is >= 1
            // whenever depth > 0. The same guard without the callsFollowed term would stop a followed impl
            // the moment its this-alias dies and lose its later low-confidence accesses (dll_helpers_test's
            // Test_Denken_FollowedImplOutlivesItsAlias). kInstrBudget and kBlockGuard bound the cost instead.

            ip += instr.length;
        }
    }
}

} // namespace

NativeAnalysisResult Analyze(uintptr_t startAddr, const MemReader& reader, const FunctionOf& functionOf) {
    NativeAnalysisResult result;
    if (!startAddr || !reader) return result;

    Ctx ctx{ reader, functionOf };
    ThisRegs tr;
    tr.Add(ZYDIS_REGISTER_RCX);   // MS x64: Context(this) arrives in RCX

    // Pre-flight: if the very first bytes aren't readable, report not-ok.
    {
        uint8_t probe[1] = {};
        if (reader(startAddr, probe, sizeof(probe)) == 0)
            return result;
    }

    TraceBlock(ctx, startAddr, tr, 0);

    result.ok            = true;
    result.instrsDecoded = ctx.instrs;
    result.callsFollowed = ctx.callsFollowed;
    result.budgetHit     = ctx.budgetHit;
    result.accesses.reserve(ctx.byOffset.size());
    for (const auto& [off, a] : ctx.byOffset) {
        NativeFieldAccess fa;
        fa.offset         = off;
        fa.accessSize     = a.accessSize;
        fa.occurrences    = a.occurrences;
        fa.writeCount     = a.writeCount;
        fa.highConfidence = a.highConf;
        fa.writeSites = a.thisSites;
        fa.writeSites.insert(fa.writeSites.end(), a.otherSites.begin(), a.otherSites.end());
        fa.writeSitesViaThis = static_cast<uint8_t>(a.thisSites.size());
        fa.writeSitesTruncated = a.writeSitesTruncated;
        result.accesses.push_back(fa);
    }
    return result;
}

} // namespace Denken
