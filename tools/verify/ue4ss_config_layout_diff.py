"""Compare RE-UE4SS's per-game layout configs with the stock layout of the game's engine version.

    uv run python tools/verify/ue4ss_config_layout_diff.py                      # every game, Markdown on stdout
    uv run python tools/verify/ue4ss_config_layout_diff.py --out out/ue4ss_cfg_diff.md
    uv run python tools/verify/ue4ss_config_layout_diff.py --game "Silent Hill F"
    uv run python tools/verify/ue4ss_config_layout_diff.py --self-test

WHY. RE-UE4SS ships `assets/CustomGameConfigs/<Game>/` for games whose engine was modified: a
MemberVariableLayout.ini (member offsets), a VTableLayout.ini (virtual order) and signatures. It also ships the stock
layout of every engine version as templates (`MemberVarLayoutTemplates/`, `VTableLayoutTemplates/`) in the same ini
format. A member that differs from the stock template for the game's version is a licensee change; when it is one
our DLL reads, a dump can read the wrong field without any error. This script compares every config at once, so
only the games it flags need reading against the DLL.

WHAT IT REPORTS, per game (and per variant folder, e.g. Stalker2/steam and Stalker2/gamepass):
- the engine version and where it came from (UE4SS-settings.ini's [EngineVersionOverride], else a "UE x.y" in a
  config's header comment); with neither, a guess, marked as one: the template whose UObject virtuals share the
  longest prefix with the game's, else the one whose core members differ least, where one class moved by one amount
  counts as one change. Either guess considers only the templates of the game's property model -- a UStruct with no
  ChildProperties is UProperty-era (before 4.25), whatever the section names say;
- every member of a CORE class (the reflection, object-array and name types the DLL reads by offset) whose value
  differs from the template, plus members the template does not have;
- how many members of other classes (AActor, UWorld, ...) differ -- the DLL reads those through reflection;
- UObject's ProcessEvent slot from the game's VTableLayout.ini against the template's, and which function the game
  has at the template's slot -- the slot a version-table guess would take (VND13-A1).

VTABLE SLOTS. A VTableLayout lists each class's virtuals in declaration order, the destructor and overrides included.
An override shares its base's slot, so slots are numbered over [UObjectBase], [UObjectBaseUtility], [UObject] in
order, giving a name already seen its first slot. `--self-test` checks this against measured ProcessEvent slots.

It reads `vendor/RE-UE4SS` (gitignored, unpinned) and writes nothing but --out. No game is needed.
"""
from __future__ import annotations

import argparse
import re
import sys
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]
DEFAULT_ASSETS = REPO / "vendor" / "RE-UE4SS" / "assets"

# Classes whose members the DLL reads by offset (Genau / Aura / Ubel / Serie). Members of any other class are read
# through reflection, so a licensee shift there is reported only as a count.
CORE = (
    "UObjectBase", "UField", "UStruct", "UScriptStruct", "UFunction", "UClass", "UEnum",
    "FField", "FFieldClass", "FProperty", "FObjectPropertyBase", "FClassProperty", "FSoftClassProperty",
    "FStructProperty", "FArrayProperty", "FMapProperty", "FSetProperty", "FBoolProperty", "FByteProperty",
    "FEnumProperty", "FDelegateProperty", "FMulticastDelegateProperty", "FInterfaceProperty", "FFieldPathProperty",
    "FUObjectItem", "FUObjectArray", "TUObjectArray",
)

# The CORE classes built on UObject: a longer UObject moves all of them by the same amount.
UOBJECT_DERIVED = ("UField", "UStruct", "UScriptStruct", "UFunction", "UClass", "UEnum")

# Measured ProcessEvent slots (Grimoire.h DynOff::ProcessEventVTableSlotFor), the self-test's oracle.
MEASURED_PE = {(4, 27): 0x220, (5, 0): 0x258, (5, 1): 0x260, (5, 4): 0x268, (5, 6): 0x260, (5, 8): 0x250}

VERSION_RE = re.compile(r"\bUE\s*([45])\.(\d{1,2})\b")


def parse_members(path: Path) -> dict[str, dict[str, int]]:
    """[Class] -> {member: offset}. `;` comments and blank lines skipped; a value that is not a number is skipped."""
    out: dict[str, dict[str, int]] = {}
    cur = None
    for raw in path.read_text(encoding="utf-8", errors="replace").splitlines():
        line = raw.split(";", 1)[0].strip()
        if not line:
            continue
        if line.startswith("[") and line.endswith("]"):
            cur = out.setdefault(line[1:-1].strip(), {})
            continue
        if cur is None or "=" not in line:
            continue
        k, v = (s.strip() for s in line.split("=", 1))
        try:
            cur[k] = int(v, 0)
        except ValueError:
            continue
    return out


def parse_vtable(path: Path) -> dict[str, list[str]]:
    """[Class] -> virtual names in order."""
    out: dict[str, list[str]] = {}
    cur = None
    for raw in path.read_text(encoding="utf-8", errors="replace").splitlines():
        line = raw.split(";", 1)[0].strip()
        if not line:
            continue
        if line.startswith("[") and line.endswith("]"):
            cur = out.setdefault(line[1:-1].strip(), [])
            continue
        if cur is not None:
            cur.append(line.split("=", 1)[0].strip())
    return out


def uobject_slots(vt: dict[str, list[str]]) -> dict[str, int] | None:
    """name -> byte offset over UObjectBase, UObjectBaseUtility, UObject; None when [UObject] is not listed."""
    if "UObject" not in vt:
        return None
    slots: dict[str, int] = {}
    for cls in ("UObjectBase", "UObjectBaseUtility", "UObject"):
        for name in vt.get(cls, []):
            if name not in slots:
                slots[name] = len(slots) * 8
    return slots


def settings_version(folder: Path) -> tuple[int, int] | None:
    s = folder / "UE4SS-settings.ini"
    if not s.is_file():
        return None
    sec, major, minor = None, None, None
    for raw in s.read_text(encoding="utf-8", errors="replace").splitlines():
        line = raw.split(";", 1)[0].strip()
        if line.startswith("["):
            sec = line.strip("[]").strip()
        elif sec == "EngineVersionOverride" and "=" in line:
            k, v = (x.strip() for x in line.split("=", 1))
            if v.isdigit():
                major = int(v) if k == "MajorVersion" else major
                minor = int(v) if k == "MinorVersion" else minor
    return (major, minor) if major and minor is not None else None


def header_version(folder: Path) -> tuple[int, int] | None:
    for name in ("MemberVariableLayout.ini", "VTableLayout.ini", "Readme.md", "README.md"):
        p = folder / name
        if p.is_file():
            head = "\n".join(p.read_text(encoding="utf-8", errors="replace").splitlines()[:20])
            m = VERSION_RE.search(head)
            if m:
                return int(m.group(1)), int(m.group(2))
    return None


class Templates:
    def __init__(self, assets: Path):
        self.members: dict[tuple[int, int], dict] = {}
        self.vtables: dict[tuple[int, int], dict] = {}
        for p in (assets / "MemberVarLayoutTemplates").glob("MemberVariableLayout_*_*_Template.ini"):
            m = re.match(r"MemberVariableLayout_(\d)_(\d\d)_Template\.ini$", p.name)
            if m:
                self.members[(int(m.group(1)), int(m.group(2)))] = parse_members(p)
        for p in (assets / "VTableLayoutTemplates").glob("VTableLayout_*_*_Template.ini"):
            m = re.match(r"VTableLayout_(\d)_(\d\d)_Template\.ini$", p.name)
            if m:
                self.vtables[(int(m.group(1)), int(m.group(2)))] = parse_vtable(p)

    def nearest(self, ver, table):
        """The template for `ver`, else the newest one not newer than it."""
        if ver in table:
            return ver
        older = [v for v in table if v <= ver]
        return max(older) if older else None


def property_model(members: dict) -> str | None:
    """"F" (FProperty, 4.25+) when UStruct lists ChildProperties, "U" when it lists members but not that one, None
    when the config says nothing about UStruct. RE-UE4SS names its property sections FProperty on every version, so
    the section names cannot tell."""
    us = members.get("UStruct")
    if not us:
        return None
    return "F" if "ChildProperties" in us else "U"


def templates_of_model(tpl: Templates, model: str | None, table: dict) -> dict:
    """`table` (versions -> templates) cut to the versions whose member template has `model`; whole when None."""
    if model is None:
        return table
    out = {}
    for ver, v in table.items():
        mt = tpl.nearest(ver, tpl.members)
        if mt and property_model(tpl.members[mt]) == model:
            out[ver] = v
    return out


def shift_score(game: dict, stock: dict) -> int:
    """Core changes against a template, a class moved by one amount counting once: per core class, the number of
    distinct non-zero deltas, plus every member the template lacks. A licensee that lengthens a base type moves a
    whole class by one amount, and counting each member would place it at whichever version happens to share the
    shifted values."""
    score = 0
    for cls, members in game.items():
        if cls not in CORE:
            continue
        st = stock.get(cls, {})
        deltas = set()
        for k, v in members.items():
            if k not in st:
                score += 1
            elif st[k] != v:
                deltas.add(v - st[k])
        score += len(deltas)
    return score


def core_diffs(game: dict, stock: dict) -> tuple[list[str], int]:
    diffs, other = [], 0
    for cls, members in game.items():
        st = stock.get(cls)
        for k, v in members.items():
            if st is None or k not in st:
                if cls in CORE:
                    diffs.append(f"{cls}::{k} (not in stock) = {v:#x}")
                continue
            if st[k] != v:
                if cls in CORE:
                    diffs.append(f"{cls}::{k} {st[k]:#x} -> {v:#x}")
                else:
                    other += 1
    return diffs, other


def vtable_match(game_v: dict, tpl: Templates, model: str | None = None) -> tuple[int, int] | None:
    """The version whose UObject virtual list shares the longest common prefix with the game's, newest on a tie.

    A licensee usually inserts or removes a few virtuals; the names before the change are still the stock ones, and
    the virtual set changes between almost every engine version, so the prefix places the game well."""
    names = [n for c in ("UObjectBase", "UObjectBaseUtility", "UObject") for n in game_v.get(c, [])]
    if len(names) < 8:
        return None
    game_pe = (uobject_slots(game_v) or {}).get("ProcessEvent")
    best = None
    for ver, vt in templates_of_model(tpl, model, tpl.vtables).items():
        stock = [n for c in ("UObjectBase", "UObjectBaseUtility", "UObject") for n in vt.get(c, [])]
        same = 0
        for a, b in zip(names, stock):
            if a != b:
                break
            same += 1
        exact = names == stock
        # On a prefix tie, a version whose ProcessEvent slot equals the game's explains the config without a licensee
        # change, so a guess never invents a moved slot.
        pe_same = game_pe is not None and (uobject_slots(vt) or {}).get("ProcessEvent") == game_pe
        key = (exact, same, pe_same, ver)
        best = max(best, key) if best else key
    return best[3] if best and best[1] >= 8 else None


def best_match(game: dict, tpl: Templates) -> tuple[int, int] | None:
    """The template of the game's property model with the fewest core changes (shift_score), newest on a tie."""
    core = {c: m for c, m in game.items() if c in CORE}
    if not any(core.values()):
        return None
    scored = [(shift_score(core, stock), -ver[0], -ver[1], ver)
              for ver, stock in templates_of_model(tpl, property_model(game), tpl.members).items()]
    return min(scored)[3] if scored else None


def variants(game_dir: Path) -> list[Path]:
    """Folders under a game that hold a layout file: the game folder itself and any subfolder."""
    found = sorted({p.parent for p in game_dir.rglob("*.ini")
                    if p.name in ("MemberVariableLayout.ini", "VTableLayout.ini")})
    return found


def analyse(folder: Path, configs: Path, tpl: Templates) -> dict:
    name = str(folder.relative_to(configs)).replace("\\", "/")
    mv = folder / "MemberVariableLayout.ini"
    vt = folder / "VTableLayout.ini"
    game_m = parse_members(mv) if mv.is_file() else {}
    game_v = parse_vtable(vt) if vt.is_file() else {}
    ver = settings_version(folder) or settings_version(folder.parent)
    src = "settings"
    if ver is None:
        ver, src = header_version(folder), "header"
    if ver is None and game_v:
        ver, src = vtable_match(game_v, tpl, property_model(game_m)), "vtable match (guess)"
    if ver is None and game_m:
        ver, src = best_match(game_m, tpl), "member match (guess)"
    row = {"game": name, "version": ver, "source": src if ver else "unknown",
           "core": [], "other": 0, "pe": None, "pe_stock": None, "at_stock_slot": None, "files": []}
    row["files"] = [p.name for p in (mv, vt) if p.is_file()]
    if ver is None:
        return row
    mt = tpl.nearest(ver, tpl.members)
    if game_m and mt:
        row["core"], row["other"] = core_diffs(game_m, tpl.members[mt])
        row["member_template"] = mt
    vtt = tpl.nearest(ver, tpl.vtables)
    gs = uobject_slots(game_v) if game_v else None
    ss = uobject_slots(tpl.vtables[vtt]) if vtt else None
    if ss and "ProcessEvent" in ss:
        row["pe_stock"] = ss["ProcessEvent"]
    if gs and "ProcessEvent" in gs:
        row["pe"] = gs["ProcessEvent"]
        if row["pe_stock"] is not None and row["pe"] != row["pe_stock"]:
            at = [n for n, o in gs.items() if o == row["pe_stock"]]
            row["at_stock_slot"] = at[0] if at else "(past the listed virtuals)"
    return row


def fmt_ver(v):
    return f"{v[0]}.{v[1]}" if v else "?"


def report(rows: list[dict]) -> str:
    flagged = [r for r in rows if r["core"] or (r["pe"] is not None and r["pe"] != r["pe_stock"])]
    out = ["# RE-UE4SS CustomGameConfigs against stock layouts", "",
           f"{len(rows)} config folder(s); **{len(flagged)} differ from stock in a core class or in ProcessEvent's slot**.",
           "Core classes are the ones the DLL reads by offset; other-class differences are counted only.", "",
           "| game | UE (source) | core members that differ | other-class diffs | ProcessEvent game / stock | at stock slot |",
           "|---|---|---|---:|---|---|"]
    for r in sorted(rows, key=lambda r: (not (r in flagged), r["game"].lower())):
        core = "<br>".join(r["core"]) if r["core"] else "—"
        pe = "—" if r["pe"] is None else f"`{r['pe']:#x}` / `{r['pe_stock']:#x}`" if r["pe_stock"] is not None \
            else f"`{r['pe']:#x}` / ?"
        if r["pe"] is not None and r["pe"] == r["pe_stock"]:
            pe = f"stock `{r['pe']:#x}`"
        out.append(f"| {r['game']} | {fmt_ver(r['version'])} ({r['source']}) | {core} | {r['other']} | {pe} | "
                   f"{r['at_stock_slot'] or '—'} |")
    return "\n".join(out) + "\n"


def self_test(tpl: Templates) -> int:
    fails = 0
    for ver, want in sorted(MEASURED_PE.items()):
        vt = tpl.vtables.get(ver)
        if not vt:
            print(f"  skip {fmt_ver(ver)}: no template")
            continue
        got = (uobject_slots(vt) or {}).get("ProcessEvent")
        ok = got == want
        fails += not ok
        print(f"  {'ok  ' if ok else 'FAIL'} {fmt_ver(ver)} template ProcessEvent {got if got is None else hex(got)} "
              f"(measured {want:#x})")
    # Controls on the member diff: a template against itself is clean; a shifted copy is caught.
    for ver, stock in sorted(tpl.members.items())[-2:]:
        d, o = core_diffs(stock, stock)
        fails += bool(d or o)
        shifted = {c: dict(m) for c, m in stock.items()}
        shifted["UStruct"]["ChildProperties"] -= 0x10
        d2, _ = core_diffs(shifted, stock)
        fails += len(d2) != 1
        print(f"  {'ok  ' if not d and len(d2) == 1 else 'FAIL'} {fmt_ver(ver)} member diff: self clean, one shift caught")
    # The property model: the last UProperty-era template and the first FProperty one.
    for ver, want in (((4, 24), "U"), ((4, 25), "F")):
        if ver in tpl.members:
            got = property_model(tpl.members[ver])
            fails += got != want
            print(f"  {'ok  ' if got == want else 'FAIL'} {fmt_ver(ver)} property model {got} (want {want})")
    # A UObject 8 bytes longer moves every class built on it by 8 (Atomic Heart, The Pathless): the template is still
    # placed at its own version, and a UProperty-era one never at an FProperty version.
    for ver in ((4, 17), (4, 27)):
        if ver not in tpl.members:
            continue
        shifted = {c: ({k: v + 8 for k, v in m.items()} if c in UOBJECT_DERIVED else dict(m))
                   for c, m in tpl.members[ver].items()}
        got = best_match(shifted, tpl)
        fails += got != ver
        print(f"  {'ok  ' if got == ver else 'FAIL'} {fmt_ver(ver)} with every UObject-derived class moved by 8 is "
              f"placed at {fmt_ver(got)}")
    # The Outer Worlds' shape: UProperty-era members and a vtable that matches 4.25's longest. The vtable guess keeps
    # to the templates of the members' model.
    if (4, 25) in tpl.vtables and (4, 24) in tpl.members:
        got = vtable_match(tpl.vtables[(4, 25)], tpl, property_model(tpl.members[(4, 24)]))
        ok = got is not None and property_model(tpl.members[tpl.nearest(got, tpl.members)]) == "U"
        fails += not ok
        print(f"  {'ok  ' if ok else 'FAIL'} a UProperty-era game with 4.25's virtuals is placed at {fmt_ver(got)}, "
              f"not past 4.24")
    print("SELF-TEST", "PASS" if fails == 0 else f"FAIL ({fails})")
    return 1 if fails else 0


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--assets", type=Path, default=DEFAULT_ASSETS, help="RE-UE4SS's assets folder")
    ap.add_argument("--game", help="only this CustomGameConfigs folder")
    ap.add_argument("--out", type=Path, help="write the Markdown report here")
    ap.add_argument("--self-test", action="store_true")
    a = ap.parse_args()
    if not (a.assets / "CustomGameConfigs").is_dir():
        print(f"no CustomGameConfigs under {a.assets}", file=sys.stderr)
        return 2
    tpl = Templates(a.assets)
    if a.self_test:
        return self_test(tpl)
    configs = a.assets / "CustomGameConfigs"
    games = [configs / a.game] if a.game else sorted(p for p in configs.iterdir() if p.is_dir())
    rows = [analyse(v, configs, tpl) for g in games for v in variants(g)]
    text = report(rows)
    if a.out:
        a.out.parent.mkdir(parents=True, exist_ok=True)
        a.out.write_text(text, encoding="utf-8")
        print(f"wrote {a.out} ({len(rows)} config folder(s))")
    else:
        sys.stdout.reconfigure(encoding="utf-8")
        print(text)
    return 0


if __name__ == "__main__":
    sys.exit(main())
