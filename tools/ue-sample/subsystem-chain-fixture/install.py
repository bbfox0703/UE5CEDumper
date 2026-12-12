r"""Install (or remove, or verify) the portable subsystem-chain fixture in a UE C++ project.

    uv run python tools/ue-sample/subsystem-chain-fixture/install.py --project DumperTest
    uv run python tools/ue-sample/subsystem-chain-fixture/install.py --project DumperTest58 --verify
    uv run python tools/ue-sample/subsystem-chain-fixture/install.py --project UE427_3rdPerson --remove

WHAT IT DOES. Copies `SubsystemChainFixture.{h,cpp}` into the project's single Source module and
stamps their mtime to NOW (UnrealHeaderTool ignores a header older than its last run: see the
delegate fixture's install.py for the whole trap). Nothing else is needed: a UWorldSubsystem and a
UGameInstanceSubsystem in a game module are created by the engine, and the world subsystem spawns
its own holder actor, so no level and no other source file of the host project changes.

WHY IT IMPORTS THE DELEGATE FIXTURE'S INSTALLER. Finding the module and choosing between the two
opposite PCH rules is the same job for every portable fixture; one copy of that logic means a fix
there reaches both.

⚠ VERIFY, DO NOT ASSUME, that the fixture reached the package: run the game, inject, and
    uv run python tools/verify/subsystem_chain_fixture.py --pid <pid>
which fails when the SCF classes are absent.
"""
from __future__ import annotations

import argparse
import importlib.util
import os
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
FILES = ("SubsystemChainFixture.h", "SubsystemChainFixture.cpp")

_spec = importlib.util.spec_from_file_location(
    "delegate_fixture_install", HERE.parent / "ue4-delegate-fixture" / "install.py")
_dfi = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(_dfi)


def wanted(name: str, pch: str, has_pch: bool) -> str:
    """Exactly what the installed file should contain, so --verify cannot drift from install."""
    text = (HERE / name).read_text(encoding="utf-8")
    if name.endswith(".cpp") and has_pch:
        text = _dfi.PCH_NOTE + ('#include "%s"\n' % pch) + text
    return text


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--project", required=True, help="folder name under %s" % _dfi.PROJECTS)
    ap.add_argument("--module", help="the Source module to install into, when the project's Source holds more than "
                                     "one folder (a backup beside the module, say)")
    ap.add_argument("--remove", action="store_true", help="delete the fixture files again")
    ap.add_argument("--verify", action="store_true",
                    help="compare the installed copy with what this script would write; non-zero on a difference")
    a = ap.parse_args()

    if a.module:
        mod = _dfi.PROJECTS / a.project / "Source" / a.module
        if not (mod / (a.module + ".Build.cs")).is_file():
            raise SystemExit("%s holds no %s.Build.cs: not a module" % (mod, a.module))
    else:
        mod = _dfi.module_dir(a.project)
    pch, iwyu, has_pch = _dfi.pch_mode(mod)
    print("module     : %s" % mod)

    if a.verify:
        bad = 0
        for n in FILES:
            p = mod / n
            if not p.is_file():
                print("  %-28s ABSENT" % n)
                bad += 1
                continue
            got = p.read_text(encoding="utf-8", errors="replace").replace("\r\n", "\n")
            want = wanted(n, pch, has_pch).replace("\r\n", "\n")
            print("  %-28s %s" % (n, "matches" if got == want else "*** DIFFERS ***"))
            bad += got != want
        print("\n%s" % ("in step with the repo copy" if not bad
                        else "%d file(s) differ -- re-run without --verify to reinstall" % bad))
        return 1 if bad else 0

    if a.remove:
        gone = 0
        for n in FILES:
            p = mod / n
            if p.is_file():
                p.unlink()
                gone += 1
                print("  removed %s" % n)
        print("removed %d file(s). Rebuild to drop the classes from the module." % gone)
        return 0

    for n in FILES:
        dst = mod / n
        dst.write_text(wanted(n, pch, has_pch), encoding="utf-8", newline="\n")
        os.utime(dst, None)
        print("  installed %s (%d B, mtime stamped to now%s)"
              % (n, dst.stat().st_size, ", module PCH prepended" if n.endswith(".cpp") and has_pch else ""))
    print("\nInstalled. Next:\n"
          "  uv run python tools/ue-sample/repackage.py --engine <ver> --project %s --configs Shipping\n"
          "  uv run python tools/verify/subsystem_chain_fixture.py --exe <packaged Shipping exe>" % a.project)
    return 0


if __name__ == "__main__":
    sys.exit(main())
