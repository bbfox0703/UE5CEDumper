#!/usr/bin/env python3
"""find_anchors.py - which engine source files a PE names, and the functions that refer to each.

A shipped UE game can keep the engine's `__FILE__` strings. They lead to the code around a global that no AOB finds:
the function that names `UObjectArray.cpp` when it allocates is the one that fills GObjects. This lists the strings
found and, for each, the functions (from `.pdata`) with a `lea` to it, ready for disasm_function.py. Steps 0 and 1 of
the re-derivation playbook in docs/mindseye-fork-notes.md.

Deps:  pefile, from the project environment (pyproject.toml)
Usage: uv run python tools/pe/find_anchors.py <game.exe> [name.cpp ...]
       With no name it looks for the four files the playbook uses. Exit 0 = every name found, 1 = one is missing.
       uv run python tools/pe/find_anchors.py --selftest
"""
import argparse
import bisect
import re
import struct
import sys

ANCHORS = ("UnrealNames.cpp", "UObjectArray.cpp", "UObjectHash.cpp", "UObjectGlobals.cpp")
EXECUTABLE = 0x20000000
CHAINED = 4                                                    # UNW_FLAG_CHAININFO
LEA = re.compile(rb"[\x48\x4c]\x8d[\x05\x0d\x15\x1d\x25\x2d\x35\x3d]", re.S)   # lea r64, [rip + disp32]


def strings_naming(data, name):
    """(offset, text) of each zero-ended string in `data` that ends with the file name, one byte a letter or two."""
    out = []
    for wide in (False, True):
        step = 2 if wide else 1
        needle = name.encode("utf-16-le" if wide else "ascii")
        at = data.find(needle)
        while at >= 0:
            end = at + len(needle)
            start = at
            while start >= step and 0x20 <= data[start - step] < 0x7F and (not wide or data[start - 1] == 0):
                start -= step
            text = data[start:end].decode("utf-16-le" if wide else "ascii")
            # `MyUObjectArray.cpp` is another file, and `UObjectArray.cpp:12` is a message.
            if data[end:end + step] == bytes(step) and (len(text) == len(name) or text[-len(name) - 1] in "\\/"):
                out.append((start, text))
            at = data.find(needle, at + 1)
    return sorted(set(out))


def leas_to(code, code_rva, wanted):
    """{target rva: [rva of each lea to it]} for the targets in `wanted`."""
    out = {}
    pos = 0
    while m := LEA.search(code, pos):
        pos = m.start() + 1                                    # an instruction can start inside a false match
        if m.end() + 4 > len(code):
            break
        target = code_rva + m.end() + 4 + struct.unpack_from("<i", code, m.end())[0]
        if target in wanted:
            out.setdefault(target, []).append(code_rva + m.start())
    return out


class Functions:
    """The functions `.pdata` lists. A chained piece answers with the function it belongs to."""

    def __init__(self, pdata, read):
        rows = [r for r in struct.iter_unpack("<III", pdata[:len(pdata) // 12 * 12]) if r[0]]
        self.rows, self.read = sorted(rows), read
        self.starts = [r[0] for r in self.rows]

    def of(self, rva):
        i = bisect.bisect_right(self.starts, rva) - 1
        if i < 0 or rva >= self.rows[i][1]:
            return None
        row = self.rows[i]
        for _ in range(32):                                    # a chain is short; a damaged one could be a ring
            head = self.read(row[2], 4)
            if len(head) < 4 or not (head[0] >> 3) & CHAINED:
                break
            parent = self.read(row[2] + 4 + (head[2] + 1) // 2 * 4, 12)
            if len(parent) < 12:
                break
            row = struct.unpack("<III", parent)
        return row[0], row[1]


def run(path, names):
    import pefile
    pe = pefile.PE(path, fast_load=True)
    base = pe.OPTIONAL_HEADER.ImageBase
    sections = [(s.VirtualAddress, s.get_data(), bool(s.Characteristics & EXECUTABLE)) for s in pe.sections]

    def read(rva, n):
        for at, data, _ in sections:
            if at <= rva < at + len(data):
                return data[rva - at:rva - at + n]
        return b""

    found = {n: [(at + o, t) for at, data, code in sections if not code for o, t in strings_naming(data, n)]
             for n in names}
    wanted = {rva for hits in found.values() for rva, _ in hits}
    refs = {}
    for at, data, code in sections:
        if code and wanted:
            for target, sites in leas_to(data, at, wanted).items():
                refs.setdefault(target, []).extend(sites)
    d = pe.OPTIONAL_HEADER.DATA_DIRECTORY[3]                   # IMAGE_DIRECTORY_ENTRY_EXCEPTION
    functions = Functions(read(d.VirtualAddress, d.Size), read)

    print(f"ImageBase = 0x{base:X}")
    for name in names:
        print(f"\n{name}: {len(found[name]) or 'NOT FOUND'}")
        for rva, text in found[name]:
            print(f"  0x{base + rva:X}  {text}")
            sites = {}
            for site in refs.get(rva, []):
                sites.setdefault(functions.of(site), []).append(site)
            for fn, at in sorted(sites.items(), key=lambda kv: kv[1][0]):
                where = f"function 0x{base + fn[0]:X} (+0x{fn[1] - fn[0]:X})" if fn else "no .pdata row"
                print(f"      {where}  lea at " + " ".join(f"0x{base + s:X}" for s in at))
            if not sites:
                print("      no lea refers to it")
    missing = [n for n in names if not found[n]]
    if missing:
        print("\nMissing: " + ", ".join(missing) + ". Those steps need another anchor "
              "(docs/reversing-nonstandard-ue-games.md).")
    return 1 if missing else 0


def selftest():
    ok = []
    text = b"\0D:\\E\\UObjectArray.cpp\0MyUObjectArray.cpp\0UObjectArray.cpp:12\0" + b"UObjectArray.cpp\0"
    ok.append([t for _, t in strings_naming(text, "UObjectArray.cpp")] == ["D:\\E\\UObjectArray.cpp", "UObjectArray.cpp"])
    ok.append(strings_naming(b"\0" * 4 + "a/b.cpp\0".encode("utf-16-le"), "b.cpp") == [(4, "a/b.cpp")])
    # At rva 0x1000: a 48 that starts no lea, then lea rcx,[rip+0x100] and lea r8,[rip-0x10].
    code = b"\x48" + b"\x48\x8d\x0d" + struct.pack("<i", 0x100) + b"\x4c\x8d\x05" + struct.pack("<i", -0x10)
    ok.append(leas_to(code, 0x1000, {0x1108, 0xFFF}) == {0x1108: [0x1001], 0xFFF: [0x1008]})
    ok.append(leas_to(code[:5], 0x1000, {0x1108}) == {})
    # 0x10..0x20 is a function; 0x40..0x50 is a piece of it, with three unwind codes, so padded to four.
    unwind = {0x900: b"\x01\0\0\0", 0x910: bytes([1 | CHAINED << 3, 0, 3, 0]), 0x91C: struct.pack("<III", 0x10, 0x20, 0x900)}
    f = Functions(struct.pack("<IIIIII", 0x40, 0x50, 0x910, 0x10, 0x20, 0x900), lambda a, n: unwind.get(a, b"")[:n])
    ok.append([f.of(a) for a in (0x0F, 0x10, 0x1F, 0x20, 0x44)] == [None, (0x10, 0x20), (0x10, 0x20), None, (0x10, 0x20)])
    print(f"find_anchors selftest: {sum(ok)} of {len(ok)} passed")
    return 0 if all(ok) else 1


def main():
    if sys.argv[1:] == ["--selftest"]:
        return selftest()
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("exe")
    ap.add_argument("names", nargs="*", default=list(ANCHORS))
    a = ap.parse_args()
    return run(a.exe, a.names or list(ANCHORS))


if __name__ == "__main__":
    sys.exit(main())
