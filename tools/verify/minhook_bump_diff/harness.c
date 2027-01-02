/*
 * minhook_bump_diff harness: runs MinHook's REAL CreateTrampolineFunction twice per input, once as the base revision
 * ("old": its trampoline.c and hde64.c) and once as the candidate ("new"), and checks each trampoline against Zydis for
 * instruction length and meaning. The candidate's answer is also compared with the REAL dll/src/Falsch.cpp, linked with
 * the candidate's hde64. minhook_bump_diff.py builds it (both copies get renamed symbols) and says what each count means.
 *
 *   harness selftest
 *   harness run <records.bin> <details.tsv> <summary.txt>
 *
 * OLD_GUARDED / NEW_GUARDED: 1 when that revision's trampoline.c takes an 8x opcode2 as a Jcc only after a 0F escape and
 * refuses the relative instructions no case handles. Only fail_reason's wording reads them.
 */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <stdlib.h>

#include "trampoline.h"
#include "buffer.h"
#include "hde/hde64.h"
#include <Zydis/Zydis.h>

/* falsch_shim.cpp: 0 safe, 1 MinHook refuses, 2 unsafe. */
int falsch_check(const uint8_t *code, size_t len, uint64_t address, char *why, size_t whysz);

BOOL CreateTrampolineFunction_old(PTRAMPOLINE ct);
BOOL CreateTrampolineFunction_new(PTRAMPOLINE ct);
unsigned int hde64_disasm_old(const void *code, hde64s *hs);
unsigned int hde64_disasm_new(const void *code, hde64s *hs);

typedef BOOL (*CTF)(PTRAMPOLINE);
typedef unsigned int (*HDEF)(const void *, hde64s *);
static const struct { const char *name; CTF ctf; HDEF hde; int guarded; } V[2] = {
    {"old", CreateTrampolineFunction_old, hde64_disasm_old, OLD_GUARDED},
    {"new", CreateTrampolineFunction_new, hde64_disasm_new, NEW_GUARDED},
};

#pragma pack(push, 1)
typedef struct {
    uint32_t id;
    uint32_t kind;
    uint8_t flags;      /* bit0: target-5 is executable memory; bit1: always write a detail line */
    uint8_t pad[3];
    uint8_t pre[16];    /* the 16 bytes before the start, as mapped */
    uint8_t code[64];   /* the 64 bytes from the start, as mapped (zero past raw data, like the loader) */
} REC;
#pragma pack(pop)

#define REC_PRE_EXEC 1
#define REC_DETAIL 2

static uint8_t *g_region;
#define TGT_NOEXEC_PRE (g_region + 0x1000) /* page 0 is PAGE_READWRITE: target-5 not executable */
#define TGT_EXEC_PRE (g_region + 0x2800)
#define TRAMP (g_region + 0x8000)
#define DETOUR ((LPVOID)0x00007FF012345670ULL)
#define SENT 0xA5
#define FILL 0xCC

static ZydisDecoder g_dec;
static ZydisFormatter g_fmt;

enum { ST_OK = 0, ST_CORRUPT_LEN = 1, ST_CORRUPT_SEM = 2, ST_FAIL = 3 };
static const char *ST_NAME[] = {"OK", "CORRUPT_LEN", "CORRUPT_SEM", "FAIL"};

typedef struct {
    BOOL ok;
    TRAMPOLINE ct;
    uint8_t slot[64];
    int overrun;
    int status;
    int second;         /* IP map entries for the second instruction of a CALL_ABS / JCC_ABS, folded away */
    char why[256];
} VRES;

static uint8_t *place(const uint8_t *pre, const uint8_t *code, int preExec) {
    uint8_t *t = preExec ? TGT_EXEC_PRE : TGT_NOEXEC_PRE;
    memset(TGT_NOEXEC_PRE - 64, FILL, 64 + 256);
    memset(TGT_EXEC_PRE - 64, FILL, 64 + 256);
    memcpy(t - 16, pre, 16);
    memcpy(t, code, 64);
    return t;
}

static int zdecode(const uint8_t *p, size_t avail, uint64_t rt, ZydisDecodedInstruction *zi,
                   ZydisDecodedOperand *zo) {
    (void)rt;
    if (!ZYAN_SUCCESS(ZydisDecoderDecodeFull(&g_dec, p, avail, zi, zo))) return 0;
    return zi->length;
}

static void zfmt(const uint8_t *p, size_t avail, uint64_t rt, char *out, size_t outsz) {
    ZydisDecodedInstruction zi;
    ZydisDecodedOperand zo[ZYDIS_MAX_OPERAND_COUNT];
    if (!zdecode(p, avail, rt, &zi, zo)) {
        snprintf(out, outsz, "(bad)");
        return;
    }
    if (!ZYAN_SUCCESS(ZydisFormatterFormatInstruction(&g_fmt, &zi, zo, zi.operand_count_visible, out, outsz,
                                                      ZYDIS_RUNTIME_ADDRESS_NONE, ZYAN_NULL)))
        snprintf(out, outsz, "(fmt?)");
}

static int is_jmp_abs(const uint8_t *b, uint64_t addr) {
    return b[0] == 0xFF && b[1] == 0x25 && *(uint32_t *)(b + 2) == 0 && *(uint64_t *)(b + 6) == addr;
}

/* Validate a successful trampoline against Zydis. Returns ST_OK / ST_CORRUPT_LEN / ST_CORRUPT_SEM. */
static int validate(int v, uint8_t *t, VRES *r) {
    TRAMPOLINE *ct = &r->ct;
    UINT n = ct->nIP, i;
    size_t relay = (uint8_t *)ct->pRelay - TRAMP;
    if (n == 0) { snprintf(r->why, sizeof r->why, "nIP=0"); return ST_CORRUPT_SEM; }
    if (ct->oldIPs[0] != 0) { snprintf(r->why, sizeof r->why, "oldIPs[0]!=0"); return ST_CORRUPT_SEM; }
    if (relay > 50 || !is_jmp_abs(r->slot + relay, (uint64_t)DETOUR)) {
        snprintf(r->why, sizeof r->why, "relay bad at +%zu", relay);
        return ST_CORRUPT_SEM;
    }
    for (i = 0; i < n; i++) {
        uint8_t op = ct->oldIPs[i], np = ct->newIPs[i];
        size_t nend = (i + 1 < n) ? ct->newIPs[i + 1] : relay;
        size_t S = nend - np;
        const uint8_t *tb = r->slot + np;
        ZydisDecodedInstruction zi, ti;
        ZydisDecodedOperand zo[ZYDIS_MAX_OPERAND_COUNT], to[ZYDIS_MAX_OPERAND_COUNT];
        unsigned hl;
        int zl, k, relimm = -1, riprel = -1;
        uint64_t rtOrig = (uint64_t)(t + op), rtTr = (uint64_t)(TRAMP + np);

        if (op >= sizeof(JMP_REL)) {
            /* the jump back into the target: has to be the last entry, and land on op */
            if (i != n - 1) { snprintf(r->why, sizeof r->why, "resume entry not last"); return ST_CORRUPT_SEM; }
            if (S != sizeof(JMP_ABS) || !is_jmp_abs(tb, (uint64_t)(t + op))) {
                snprintf(r->why, sizeof r->why, "jump back at +%u malformed", op);
                return ST_CORRUPT_SEM;
            }
            continue;
        }
        if (i + 1 < n) hl = ct->oldIPs[i + 1] - op;
        else { hde64s hs; hl = V[v].hde(t + op, &hs); }
        zl = zdecode(t + op, 128 - op, rtOrig, &zi, zo);
        if (!zl) { snprintf(r->why, sizeof r->why, "Zydis cannot decode the copied bytes at +%u", op); return ST_CORRUPT_LEN; }
        if ((unsigned)zl != hl) {
            snprintf(r->why, sizeof r->why, "instr at +%u: HDE len %u, Zydis len %d", op, hl, zl);
            return ST_CORRUPT_LEN;
        }
        for (k = 0; k < zi.operand_count; k++) {
            if (zo[k].type == ZYDIS_OPERAND_TYPE_IMMEDIATE && zo[k].imm.is_relative) relimm = k;
            if (zo[k].type == ZYDIS_OPERAND_TYPE_MEMORY &&
                (zo[k].mem.base == ZYDIS_REGISTER_RIP || zo[k].mem.base == ZYDIS_REGISTER_EIP)) riprel = k;
        }
        if (relimm >= 0) {
            ZyanU64 T;
            int internal;
            ZydisCalcAbsoluteAddress(&zi, &zo[relimm], rtOrig, &T);
            internal = T >= (uint64_t)t && T < (uint64_t)t + sizeof(JMP_REL);
            if (internal) {
                UINT j;
                ZyanU64 T2;
                int found = -1;
                if (S != (size_t)zl || memcmp(tb, t + op, zl)) {
                    snprintf(r->why, sizeof r->why, "internal branch at +%u not copied verbatim", op);
                    return ST_CORRUPT_SEM;
                }
                for (j = 0; j < n; j++) if (ct->oldIPs[j] == T - (uint64_t)t) found = (int)j;
                if (!zdecode(tb, S, rtTr, &ti, to)) { snprintf(r->why, sizeof r->why, "copy undecodable"); return ST_CORRUPT_SEM; }
                ZydisCalcAbsoluteAddress(&ti, &to[relimm], rtTr, &T2);
                if (found < 0 || T2 != (uint64_t)(TRAMP + ct->newIPs[found])) {
                    snprintf(r->why, sizeof r->why, "internal branch at +%u lands off a trampoline boundary", op);
                    return ST_CORRUPT_SEM;
                }
            } else if (zi.meta.category == ZYDIS_CATEGORY_CALL) {
                if (!(S == sizeof(CALL_ABS) && tb[0] == 0xFF && tb[1] == 0x15 && *(uint32_t *)(tb + 2) == 2 &&
                      tb[6] == 0xEB && tb[7] == 0x08 && *(uint64_t *)(tb + 8) == T)) {
                    snprintf(r->why, sizeof r->why, "call at +%u not rebuilt as CALL_ABS to its target", op);
                    return ST_CORRUPT_SEM;
                }
            } else if (zi.meta.category == ZYDIS_CATEGORY_UNCOND_BR) {
                if (!(S == sizeof(JMP_ABS) && is_jmp_abs(tb, T))) {
                    snprintf(r->why, sizeof r->why, "jmp at +%u not rebuilt as JMP_ABS to its target", op);
                    return ST_CORRUPT_SEM;
                }
            } else if (zi.meta.category == ZYDIS_CATEGORY_COND_BR &&
                       ((zi.opcode_map == ZYDIS_OPCODE_MAP_DEFAULT && (zi.opcode & 0xF0) == 0x70) ||
                        (zi.opcode_map == ZYDIS_OPCODE_MAP_0F && (zi.opcode & 0xF0) == 0x80))) {
                uint8_t cond = zi.opcode & 0x0F;
                if (!(S == sizeof(JCC_ABS) && tb[0] == (uint8_t)(0x71 ^ cond) && tb[1] == 0x0E &&
                      is_jmp_abs(tb + 2, T))) {
                    snprintf(r->why, sizeof r->why, "jcc at +%u not rebuilt as inverted JCC_ABS", op);
                    return ST_CORRUPT_SEM;
                }
            } else {
                snprintf(r->why, sizeof r->why, "relative non-branch at +%u (%s) copied: target not relocated", op,
                         ZydisMnemonicGetString(zi.mnemonic));
                return ST_CORRUPT_SEM;
            }
        } else {
            if (S != (size_t)zl) {
                snprintf(r->why, sizeof r->why, "non-branch %s at +%u became %zu bytes (was %d)",
                         ZydisMnemonicGetString(zi.mnemonic), op, S, zl);
                return ST_CORRUPT_SEM;
            }
            if (!zdecode(tb, S, rtTr, &ti, to) || ti.length != zi.length || ti.mnemonic != zi.mnemonic ||
                ti.operand_count != zi.operand_count) {
                snprintf(r->why, sizeof r->why, "copy of %s at +%u decodes differently",
                         ZydisMnemonicGetString(zi.mnemonic), op);
                return ST_CORRUPT_SEM;
            }
            if (riprel >= 0) {
                ZyanU64 a1, a2;
                int b;
                ZydisCalcAbsoluteAddress(&zi, &zo[riprel], rtOrig, &a1);
                ZydisCalcAbsoluteAddress(&ti, &to[riprel], rtTr, &a2);
                if (a1 != a2) {
                    snprintf(r->why, sizeof r->why, "rip-relative %s at +%u: address 0x%llX became 0x%llX",
                             ZydisMnemonicGetString(zi.mnemonic), op, (unsigned long long)a1, (unsigned long long)a2);
                    return ST_CORRUPT_SEM;
                }
                for (b = 0; b < zl; b++) {
                    if (b >= zi.raw.disp.offset && b < zi.raw.disp.offset + 4) continue;
                    if (tb[b] != t[op + b]) {
                        snprintf(r->why, sizeof r->why, "rip-relative %s at +%u: byte %d altered outside disp",
                                 ZydisMnemonicGetString(zi.mnemonic), op, b);
                        return ST_CORRUPT_SEM;
                    }
                }
            } else if (memcmp(tb, t + op, zl)) {
                snprintf(r->why, sizeof r->why, "%s at +%u altered", ZydisMnemonicGetString(zi.mnemonic), op);
                return ST_CORRUPT_SEM;
            }
        }
    }
    return ST_OK;
}

static BOOL is_padding(const uint8_t *p, UINT size) {
    UINT i;
    if (p[0] != 0x00 && p[0] != 0x90 && p[0] != 0xCC) return FALSE;
    for (i = 1; i < size; ++i) if (p[i] != p[0]) return FALSE;
    return TRUE;
}

/* Mirror of CreateTrampolineFunction's decisions (lengths and flags only), to name why it returned FALSE. */
static void fail_reason(int v, uint8_t *t, int preExec, char *out, size_t outsz) {
    UINT8 pos = 0, newPos = 0;
    uintptr_t jmpDest = 0;
    BOOL finished = FALSE;
    UINT nip = 0;
    do {
        hde64s hs;
        UINT copy;
        uintptr_t pOld = (uintptr_t)t + pos;
        copy = V[v].hde(t + pos, &hs);
        if (hs.flags & F_ERROR) {
            int k, m = hs.len < 8 ? 8 : hs.len;
            char hex[64] = {0};
            for (k = 0; k < m && k < 15; k++) sprintf(hex + k * 3, "%02X ", t[pos + k]);
            snprintf(out, outsz, "F_ERROR at +%u (%s) flags=%08X bytes=%s", pos,
                     pos >= sizeof(JMP_REL) ? "the resume point, never copied" : "stolen instruction", hs.flags, hex);
            return;
        }
        if (pos >= sizeof(JMP_REL)) { copy = sizeof(JMP_ABS); finished = TRUE; }
        else if ((hs.modrm & 0xC7) == 0x05) { if (hs.opcode == 0xFF && hs.modrm_reg == 4) finished = TRUE; }
        else if (hs.opcode == 0xE8) copy = sizeof(CALL_ABS);
        else if ((hs.opcode & 0xFD) == 0xE9) {
            uintptr_t dest = pOld + hs.len + (hs.opcode == 0xEB ? (INT8)hs.imm.imm8 : (INT32)hs.imm.imm32);
            if ((uintptr_t)t <= dest && dest < (uintptr_t)t + sizeof(JMP_REL)) { if (jmpDest < dest) jmpDest = dest; }
            else { copy = sizeof(JMP_ABS); finished = (pOld >= jmpDest); }
        } else if ((hs.opcode & 0xF0) == 0x70 || (hs.opcode & 0xFC) == 0xE0 ||
                   ((!V[v].guarded || hs.opcode == 0x0F) && (hs.opcode2 & 0xF0) == 0x80)) {
            uintptr_t dest = pOld + hs.len;
            if ((hs.opcode & 0xF0) == 0x70 || (hs.opcode & 0xFC) == 0xE0) dest += (INT8)hs.imm.imm8;
            else dest += (INT32)hs.imm.imm32;
            if ((uintptr_t)t <= dest && dest < (uintptr_t)t + sizeof(JMP_REL)) { if (jmpDest < dest) jmpDest = dest; }
            else if ((hs.opcode & 0xFC) == 0xE0) { snprintf(out, outsz, "LOOP/JRCXZ at +%u leaves the stolen bytes", pos); return; }
            else copy = sizeof(JCC_ABS);
        } else if ((hs.opcode & 0xFE) == 0xC2) finished = (pOld >= jmpDest);
        else if (V[v].guarded && (hs.flags & F_RELATIVE)) {
            snprintf(out, outsz, "a relative instruction at +%u that no case handles", pos);
            return;
        }
        if (pOld < jmpDest && copy != hs.len) { snprintf(out, outsz, "length change inside an internal branch at +%u", pos); return; }
        if (newPos + copy > MEMORY_SLOT_SIZE - sizeof(JMP_ABS)) { snprintf(out, outsz, "trampoline too large at +%u", pos); return; }
        if (nip >= 8) { snprintf(out, outsz, "more than 8 instructions"); return; }
        nip++;
        newPos += (UINT8)copy;
        pos += hs.len;
    } while (!finished);
    if (pos < sizeof(JMP_REL) && !is_padding(t + pos, sizeof(JMP_REL) - pos)) {
        if (pos < sizeof(JMP_REL_SHORT) && !is_padding(t + pos, sizeof(JMP_REL_SHORT) - pos)) {
            snprintf(out, outsz, "function ends at +%u, not even 2 bytes to patch", pos);
            return;
        }
        if (!preExec) { snprintf(out, outsz, "function ends at +%u; hot-patch area above is not executable", pos); return; }
        if (!is_padding(t - sizeof(JMP_REL), sizeof(JMP_REL))) {
            snprintf(out, outsz, "function ends at +%u; 5 bytes above are not padding", pos);
            return;
        }
    }
    snprintf(out, outsz, "unclassified");
}

/* A revision may map the second instruction of a rebuilt CALL (the JMP after it) or Jcc (its JMP [RIP]) as well. Those
 * entries are for moving a suspended thread and say nothing about the code, so each one that is exactly right is taken
 * out and counted. A wrong one stays, and validate() then reports the trampoline. */
static void fold_second(int v, const uint8_t *t, VRES *r) {
    TRAMPOLINE *ct = &r->ct;
    UINT i, n = 1;
    for (i = 1; i < ct->nIP; i++) {
        const uint8_t po = ct->oldIPs[n - 1], pn = ct->newIPs[n - 1], o = ct->oldIPs[i], w = ct->newIPs[i];
        const uint8_t *tb = r->slot + pn;
        int second = 0;
        if (w == pn + 6 && !memcmp(tb, "\xFF\x15\x02\x00\x00\x00\xEB\x08", 8)) {
            hde64s hs;
            second = o == po + V[v].hde(t + po, &hs);
        } else if (w == pn + 2 && (tb[0] & 0xF0) == 0x70 && tb[1] == 0x0E && !memcmp(tb + 2, "\xFF\x25\x00\x00\x00\x00", 6)) {
            second = o == po;
        }
        if (second) { r->second++; continue; }
        ct->oldIPs[n] = o;
        ct->newIPs[n] = w;
        n++;
    }
    if (ct->nIP == 0) return;
    for (i = n; i < ARRAYSIZE(ct->oldIPs); i++) ct->oldIPs[i] = ct->newIPs[i] = 0;
    ct->nIP = n;
}

static void run_version(int v, uint8_t *t, int preExec, VRES *r) {
    int k;
    memset(r, 0, sizeof *r);
    memset(TRAMP - 64, SENT, 64 + 256);
    r->ct.pTarget = t;
    r->ct.pDetour = DETOUR;
    r->ct.pTrampoline = TRAMP;
    r->ok = V[v].ctf(&r->ct);
    memcpy(r->slot, TRAMP, 64);
    for (k = 64; k < 256; k++) if (TRAMP[k] != SENT) r->overrun = 1;
    for (k = -64; k < 0; k++) if (TRAMP[k] != SENT) r->overrun = 1;
    if (!r->ok) {
        r->status = ST_FAIL;
        fail_reason(v, t, preExec, r->why, sizeof r->why);
    } else {
        fold_second(v, t, r);
        r->status = validate(v, t, r);
        if (r->overrun) { r->status = ST_CORRUPT_SEM; snprintf(r->why, sizeof r->why, "wrote outside its 64-byte slot"); }
    }
}

static int same_result(const VRES *a, const VRES *b) {
    if (a->ok != b->ok) return 0;
    if (!a->ok) return 1;
    return a->ct.nIP == b->ct.nIP && a->ct.patchAbove == b->ct.patchAbove && a->ct.pRelay == b->ct.pRelay &&
           !memcmp(a->ct.oldIPs, b->ct.oldIPs, 8) && !memcmp(a->ct.newIPs, b->ct.newIPs, 8) &&
           !memcmp(a->slot, b->slot, 64);
}

enum { C_SAME = 0, C_DIFF, C_OLDFAIL_NEWOK, C_OLDOK_NEWFAIL, C_BOTHFAIL, C_N };
static const char *C_NAME[] = {"both_ok_identical", "both_ok_different", "old_fail_new_ok", "old_ok_new_fail",
                               "both_fail"};

static void ips(const VRES *r, char *out, size_t outsz) {
    size_t o = 0;
    UINT i;
    if (!r->ok) { snprintf(out, outsz, "-"); return; }
    for (i = 0; i < r->ct.nIP; i++) o += snprintf(out + o, outsz - o, "%s%u>%u", i ? "," : "", r->ct.oldIPs[i], r->ct.newIPs[i]);
    if (r->ct.patchAbove) snprintf(out + o, outsz - o, ",patchAbove");
}

static void zchain(const uint8_t *t, char *lens, size_t lsz, char *dis, size_t dsz) {
    size_t lo = 0, dz = 0;
    int pos = 0, n = 0;
    lens[0] = dis[0] = 0;
    while (pos < 20 && n < 8) {
        ZydisDecodedInstruction zi;
        ZydisDecodedOperand zo[ZYDIS_MAX_OPERAND_COUNT];
        char buf[96];
        int l = zdecode(t + pos, 128 - pos, (uint64_t)(t + pos), &zi, zo);
        if (!l) { lo += snprintf(lens + lo, lsz - lo, "%s?", n ? "," : ""); dz += snprintf(dis + dz, dsz - dz, "%s(bad)", n ? " ; " : ""); break; }
        zfmt(t + pos, 128 - pos, (uint64_t)(t + pos), buf, sizeof buf);
        lo += snprintf(lens + lo, lsz - lo, "%s%d", n ? "," : "", l);
        dz += snprintf(dis + dz, dsz - dz, "%s%s", n ? " ; " : "", buf);
        pos += l;
        n++;
    }
}

static void slothex(const VRES *r, char *out) {
    int k, len;
    if (!r->ok) { strcpy(out, "-"); return; }
    len = (int)((uint8_t *)r->ct.pRelay - TRAMP);
    for (k = 0; k < len && k < 64; k++) sprintf(out + k * 2, "%02X", r->slot[k]);
    out[len * 2] = 0;
}

static void detail_line(FILE *f, const REC *rec, int cat, uint8_t *t, VRES r[2]) {
    char hex[3 * 24 + 1], lens[64], dis[600], ip0[96], ip1[96], s0[140], s1[140];
    int k;
    for (k = 0; k < 24; k++) sprintf(hex + k * 2, "%02X", rec->code[k]);
    zchain(t, lens, sizeof lens, dis, sizeof dis);
    ips(&r[0], ip0, sizeof ip0);
    ips(&r[1], ip1, sizeof ip1);
    slothex(&r[0], s0);
    slothex(&r[1], s1);
    fprintf(f, "%u\t%u\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\n", rec->id, rec->kind, C_NAME[cat],
            ST_NAME[r[0].status], r[0].why, ST_NAME[r[1].status], r[1].why, ip0, ip1, lens, hex, dis, s0, s1);
}

static int init_all(void) {
    DWORD oldp;
    g_region = (uint8_t *)VirtualAlloc(NULL, 0x10000, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE);
    if (!g_region) return 0;
    if (!VirtualProtect(g_region, 0x1000, PAGE_READWRITE, &oldp)) return 0;
    if (!ZYAN_SUCCESS(ZydisDecoderInit(&g_dec, ZYDIS_MACHINE_MODE_LONG_64, ZYDIS_STACK_WIDTH_64))) return 0;
    if (!ZYAN_SUCCESS(ZydisFormatterInit(&g_fmt, ZYDIS_FORMATTER_STYLE_INTEL))) return 0;
    return 1;
}

/* ------------------------------------------------------------------ selftest (negative controls) */
typedef struct { const char *name; uint8_t len; uint8_t b[24]; } CTRL;
static const CTRL CTRLS[] = {
    {"popcnt rax,rcx (F3 48 0F B8 C1)", 5, {0xF3, 0x48, 0x0F, 0xB8, 0xC1}},
    {"mov eax,[esi+disp32] with 67 (67 8B 86 d32)", 7, {0x67, 0x8B, 0x86, 0x44, 0x33, 0x22, 0x11}},
    {"lahf (9F)", 1, {0x9F}},
    {"sahf (9E)", 1, {0x9E}},
    {"ud2 (0F 0B)", 2, {0x0F, 0x0B}},
    {"vzeroupper (C5 F8 77)", 3, {0xC5, 0xF8, 0x77}},
    {"vmovdqu xmm0,[rip+d32] (C5 FA 6F 05)", 8, {0xC5, 0xFA, 0x6F, 0x05, 0x10, 0x20, 0x30, 0x00}},
    {"vmovups [rsp+20h],xmm6 (C5 F8 11 74 24 20)", 6, {0xC5, 0xF8, 0x11, 0x74, 0x24, 0x20}},
    {"vpmaskmovd xmm1,xmm0,[rax] (C4 E2 79 8C 08) VEX opcode 8C", 5, {0xC4, 0xE2, 0x79, 0x8C, 0x08}},
    {"vexpandps zmm0,zmm1 (62 F2 7D 48 88 C1) EVEX opcode 88", 6, {0x62, 0xF2, 0x7D, 0x48, 0x88, 0xC1}},
    {"vmovups zmm0,[rip+d32] (EVEX 62 F1 7C 48 10 05)", 10, {0x62, 0xF1, 0x7C, 0x48, 0x10, 0x05, 0x10, 0x20, 0x30, 0x00}},
    {"pshufb xmm0,xmm1 (66 0F 38 00 C1)", 5, {0x66, 0x0F, 0x38, 0x00, 0xC1}},
    {"pshufb xmm0,[rip+d32] (66 0F 38 00 05)", 9, {0x66, 0x0F, 0x38, 0x00, 0x05, 0x10, 0x20, 0x30, 0x00}},
    {"palignr xmm0,xmm1,4 (66 0F 3A 0F C1 04)", 6, {0x66, 0x0F, 0x3A, 0x0F, 0xC1, 0x04}},
    {"test rax,imm32 with 66+REX.W (66 48 F7 C0 i32)", 8, {0x66, 0x48, 0xF7, 0xC0, 0x11, 0x22, 0x33, 0x44}},
    {"mov rax,[moffs64] (48 A1 q)", 10, {0x48, 0xA1, 1, 2, 3, 4, 5, 6, 7, 8}},
    {"mov eax,[moffs32] with 67 (67 A1 d)", 6, {0x67, 0xA1, 1, 2, 3, 4}},
    {"xbegin rel32 (C7 F8 d32)", 6, {0xC7, 0xF8, 0x10, 0, 0, 0}},
    {"vpmacssww xmm0,xmm0,xmm1,xmm3 (8F E8 78 85 C1 30) XOP opcode 85", 6, {0x8F, 0xE8, 0x78, 0x85, 0xC1, 0x30}},
    {"jkzd (C4 E1 78 84 rel32), Knights Corner", 8, {0xC4, 0xE1, 0x78, 0x84, 0x10, 0, 0, 0}},
    {"REX2 map 1 opcode 84 (D5 80 84 rel32)", 7, {0xD5, 0x80, 0x84, 0x10, 0, 0, 0}},
    {"control: mov [rsp+8],rbx (48 89 5C 24 08)", 5, {0x48, 0x89, 0x5C, 0x24, 0x08}},
    {"control: push rbx (40 53)", 2, {0x40, 0x53}},
    {"control: sub rsp,20h (48 83 EC 20)", 4, {0x48, 0x83, 0xEC, 0x20}},
    {"control: endbr64 (F3 0F 1E FA)", 4, {0xF3, 0x0F, 0x1E, 0xFA}},
    {"control: mov rax,[rip+d32] (48 8B 05)", 7, {0x48, 0x8B, 0x05, 0x10, 0x20, 0x30, 0x00}},
    {"control: jmp rel32 (E9)", 5, {0xE9, 0x10, 0x20, 0x30, 0x00}},
    {"control: call rel32 (E8)", 5, {0xE8, 0x10, 0x20, 0x30, 0x00}},
    {"control: jz rel32 (0F 84)", 6, {0x0F, 0x84, 0x10, 0x20, 0x30, 0x00}},
};

static int same_result(const VRES *a, const VRES *b);

static int selftest(void) {
    size_t c;
    int distinct = 0, changed = 0;
    printf("== HDE single-instruction decode (truth = Zydis)\n");
    printf("%-58s %-16s %-16s %s\n", "bytes", "old len/F_ERROR", "new len/F_ERROR", "Zydis");
    for (c = 0; c < sizeof CTRLS / sizeof CTRLS[0]; c++) {
        uint8_t buf[64];
        hde64s h0, h1;
        ZydisDecodedInstruction zi;
        ZydisDecodedOperand zo[ZYDIS_MAX_OPERAND_COUNT];
        unsigned l0, l1;
        int zl;
        char z[96];
        memset(buf, 0xCC, sizeof buf);
        memcpy(buf, CTRLS[c].b, CTRLS[c].len);
        l0 = hde64_disasm_old(buf, &h0);
        l1 = hde64_disasm_new(buf, &h1);
        zl = zdecode(buf, 64, 0, &zi, zo);
        zfmt(buf, 64, 0, z, sizeof z);
        if (l0 != l1 || (h0.flags & F_ERROR) != (h1.flags & F_ERROR)) distinct++;
        printf("%-58s %2u %-13s %2u %-13s %d %s\n", CTRLS[c].name, l0, (h0.flags & F_ERROR) ? "F_ERROR" : "ok", l1,
               (h1.flags & F_ERROR) ? "F_ERROR" : "ok", zl, z);
    }
    printf("\n== Through CreateTrampolineFunction: instr + 6x nop + ret, target-5 executable padding\n");
    for (c = 0; c < sizeof CTRLS / sizeof CTRLS[0]; c++) {
        uint8_t pre[16], code[64];
        uint8_t *t;
        VRES r[2];
        int v;
        memset(pre, 0xCC, sizeof pre);
        memset(code, 0x90, sizeof code);
        memcpy(code, CTRLS[c].b, CTRLS[c].len);
        code[CTRLS[c].len + 6] = 0xC3;
        t = place(pre, code, 1);
        for (v = 0; v < 2; v++) { t = place(pre, code, 1); run_version(v, t, 1, &r[v]); }
        if (!same_result(&r[0], &r[1]) || r[0].second != r[1].second) changed++;
        printf("%-58s", CTRLS[c].name);
        for (v = 0; v < 2; v++) {
            char ip[96];
            ips(&r[v], ip, sizeof ip);
            printf(" | %s %-11s %s second=%d %s", V[v].name, ST_NAME[r[v].status], ip, r[v].second, r[v].why);
        }
        printf("\n");
        for (v = 0; v < 2; v++) {
            if (r[v].status == ST_CORRUPT_LEN || r[v].status == ST_CORRUPT_SEM) {
                char sh[140];
                slothex(&r[v], sh);
                printf("      %s trampoline bytes: %s   (target %p, trampoline %p)\n", V[v].name, sh, (void *)t,
                       (void *)TRAMP);
            }
        }
    }
    printf("\nselftest: of %zu controls, %d decode differently and %d get a different trampoline\n",
           sizeof CTRLS / sizeof CTRLS[0], distinct, changed);
    return distinct + changed > 0 ? 0 : 2;
}

/* ------------------------------------------------------------------ corpus run */
#define MAXKIND 16
static unsigned long long g_cnt[MAXKIND][C_N], g_st[MAXKIND][2][4], g_diffz[MAXKIND][2], g_total[MAXKIND];
static unsigned long long g_samecorrupt[MAXKIND];
static unsigned long long g_second[MAXKIND][2];
static unsigned long long g_falsch[MAXKIND][3][3]; /* [falsch verdict][0 OK, 1 corrupt, 2 refused] */
static const char *F_NAME[] = {"safe", "refuses", "unsafe"};
static unsigned long long g_falschflag[MAXKIND];
static const char *N_NAME[] = {"ok", "corrupt", "fail"};

static int run_file(const char *in, const char *det, const char *sum) {
    FILE *fi = fopen(in, "rb"), *fd = fopen(det, "w"), *fs;
    REC rec;
    int k;
    if (!fi || !fd) { fprintf(stderr, "open failed\n"); return 3; }
    fprintf(fd, "id\tkind\tcat\told_status\told_why\tnew_status\tnew_why\told_ips\tnew_ips\tzydis_lens\tbytes24\tzydis\told_tramp\tnew_tramp\n");
    while (fread(&rec, sizeof rec, 1, fi) == 1) {
        VRES r[2];
        int v, cat, kd = rec.kind < MAXKIND ? rec.kind : MAXKIND - 1;
        int preExec = rec.flags & REC_PRE_EXEC;
        uint8_t *t = NULL;
        char fwhy[256];
        int fv, fn, flag;
        for (v = 0; v < 2; v++) { t = place(rec.pre, rec.code, preExec); run_version(v, t, preExec, &r[v]); }
        if (r[0].ok && r[1].ok) cat = same_result(&r[0], &r[1]) ? C_SAME : C_DIFF;
        else if (!r[0].ok && r[1].ok) cat = C_OLDFAIL_NEWOK;
        else if (r[0].ok && !r[1].ok) cat = C_OLDOK_NEWFAIL;
        else cat = C_BOTHFAIL;
        g_total[kd]++;
        g_cnt[kd][cat]++;
        for (v = 0; v < 2; v++) g_st[kd][v][r[v].status]++;
        for (v = 0; v < 2; v++) if (r[v].second) g_second[kd][v]++;
        if (cat == C_DIFF) for (v = 0; v < 2; v++) if (r[v].status == ST_OK) g_diffz[kd][v]++;
        if (cat == C_SAME && r[0].status != ST_OK) g_samecorrupt[kd]++;
        fv = falsch_check(rec.code, 64, (uint64_t)t, fwhy, sizeof fwhy);
        fn = r[1].status == ST_OK ? 0 : r[1].status == ST_FAIL ? 2 : 1;
        g_falsch[kd][fv][fn]++;
        /* Falsch does not model the room to patch, so its Safe beside MinHook's "function ends" is expected. */
        flag = (fv == 0 && fn == 1) || (fv == 1 && fn == 0) || (fv == 0 && fn == 2 && strncmp(r[1].why, "function ends", 13));
        if (flag) {
            char hex[3 * 24 + 1];
            for (k = 0; k < 24; k++) sprintf(hex + k * 2, "%02X", rec.code[k]);
            fprintf(fd, "FALSCH\t%u\t%u\t%s\t%s\t%s\t%s\t%s\n", rec.id, rec.kind, F_NAME[fv], N_NAME[fn], hex,
                    r[1].why, fwhy);
            g_falschflag[kd]++;
        }
        if (cat != C_SAME || r[0].status != ST_OK || r[1].status != ST_OK || (rec.flags & REC_DETAIL))
            detail_line(fd, &rec, cat, t, r);
    }
    fclose(fi);
    fclose(fd);
    fs = fopen(sum, "w");
    if (!fs) return 3;
    for (k = 0; k < MAXKIND; k++) {
        int c;
        if (!g_total[k]) continue;
        fprintf(fs, "kind=%d total=%llu", k, g_total[k]);
        for (c = 0; c < C_N; c++) fprintf(fs, " %s=%llu", C_NAME[c], g_cnt[k][c]);
        fprintf(fs, " old_OK=%llu old_CORRUPT_LEN=%llu old_CORRUPT_SEM=%llu old_FAIL=%llu", g_st[k][0][0],
                g_st[k][0][1], g_st[k][0][2], g_st[k][0][3]);
        fprintf(fs, " new_OK=%llu new_CORRUPT_LEN=%llu new_CORRUPT_SEM=%llu new_FAIL=%llu", g_st[k][1][0],
                g_st[k][1][1], g_st[k][1][2], g_st[k][1][3]);
        fprintf(fs, " diff_old_valid=%llu diff_new_valid=%llu identical_but_corrupt=%llu", g_diffz[k][0],
                g_diffz[k][1], g_samecorrupt[k]);
        for (c = 0; c < 9; c++)
            fprintf(fs, " falsch_%s_%s=%llu", F_NAME[c / 3], N_NAME[c % 3], g_falsch[k][c / 3][c % 3]);
        fprintf(fs, " old_second_ip=%llu new_second_ip=%llu", g_second[k][0], g_second[k][1]);
        fprintf(fs, " falsch_flagged=%llu\n", g_falschflag[k]);
    }
    fclose(fs);
    return 0;
}

int main(int argc, char **argv) {
    if (!init_all()) { fprintf(stderr, "init failed\n"); return 3; }
    if (argc >= 2 && !strcmp(argv[1], "selftest")) return selftest();
    if (argc >= 5 && !strcmp(argv[1], "run")) return run_file(argv[2], argv[3], argv[4]);
    fprintf(stderr, "usage: harness selftest | run <records.bin> <details.tsv> <summary.txt>\n");
    return 1;
}
