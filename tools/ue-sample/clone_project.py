"""Make the fixture project of a new engine version out of an existing one.

    uv run python tools/ue-sample/clone_project.py --from DumperTest58 --to DumperTest59 --engine 5.9

Copies the project's source, config and content, renames the module, and points it at the new engine. The content's
blueprints still name the old module and its classes, so the new config carries a redirect for each. Nothing is compiled
or cooked: `repackage.py --engine 5.9 --project DumperTest59` does that. An existing target is refused, never merged into.
"""
import argparse
import os
import pathlib
import re
import shutil
import sys

sys.stdout.reconfigure(encoding="utf-8", errors="replace")

PROJECTS_ROOT = pathlib.Path("D:/Unreal Projects")
# Per-machine output of the old engine; the new one writes its own.
SKIP_DIRS = {"Binaries", "Intermediate", "Saved", "DerivedDataCache", ".vs"}
SKIP_SUFFIXES = {".sln", ".slnx"}
TEXT_SUFFIXES = {".cs", ".cpp", ".h", ".ini", ".rc", ".uproject"}


def read_text(path):
    """(text, encoding), or None for a file that is not text we rename in."""
    if path.suffix.lower() not in TEXT_SUFFIXES:
        return None
    raw = path.read_bytes()
    if raw[:2] in (b"\xff\xfe", b"\xfe\xff"):
        return raw.decode("utf-16"), "utf-16"
    return raw.decode("utf-8"), "utf-8"


def renamed_types(source_dir, old):
    """{"Class"|"Struct"|"Enum": names without the C++ prefix} for the reflected types whose name holds `old`."""
    found = {"Class": set(), "Struct": set(), "Enum": set()}
    for h in source_dir.rglob("*.h"):
        text = h.read_text(encoding="utf-8", errors="replace")
        for kind, name in re.findall(r"\b(UCLASS|USTRUCT|UENUM)\s*\([^;{]*?\)\s*(?:class|struct|enum\s+class|enum)\s+"
                                     r"(?:\w+_API\s+)?(\w+)", text):
            if old in name:
                if kind == "UENUM":
                    found["Enum"].add(name)
                else:
                    found["Class" if kind == "UCLASS" else "Struct"].add(name[1:])
    return found


def redirects(types, old, new):
    lines = ["", "[CoreRedirects]",
             '+PackageRedirects=(OldName="/Script/%s",NewName="/Script/%s")' % (old, new)]
    for kind in ("Class", "Struct", "Enum"):
        for name in sorted(types[kind]):
            lines.append('+%sRedirects=(OldName="/Script/%s.%s",NewName="/Script/%s.%s")'
                         % (kind, old, name, new, name.replace(old, new)))
    return "\n".join(lines) + "\n"


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--from", dest="src", required=True, help="existing project, e.g. DumperTest58")
    ap.add_argument("--to", dest="dst", required=True, help="new project, e.g. DumperTest59")
    ap.add_argument("--engine", required=True, help='engine association, e.g. "5.9"')
    ap.add_argument("--root", type=pathlib.Path, default=PROJECTS_ROOT)
    args = ap.parse_args()
    src, dst = args.root / args.src, args.root / args.dst
    if not (src / (args.src + ".uproject")).is_file():
        print("!! no project at %s" % src)
        return 2
    if dst.exists():
        print("!! %s exists; refusing to write into it" % dst)
        return 2

    types = renamed_types(src / "Source", args.src)
    order = "Unreal" + args.engine.replace(".", "_")
    files = renamed = 0
    for cur, dirs, names in os.walk(src):
        dirs[:] = [d for d in dirs if d not in SKIP_DIRS]
        for n in names:
            p = pathlib.Path(cur) / n
            if p.suffix.lower() in SKIP_SUFFIXES:
                continue
            rel = str(p.relative_to(src)).replace(args.src, args.dst)
            out = dst / rel
            out.parent.mkdir(parents=True, exist_ok=True)
            files += 1
            got = read_text(p)
            if got is None:
                shutil.copyfile(p, out)
                continue
            text, enc = got
            changed = text.replace(args.src, args.dst).replace(args.src.upper(), args.dst.upper())
            if p.suffix == ".uproject":
                changed, n_sub = re.subn(r'("EngineAssociation"\s*:\s*)"[^"]*"', r'\g<1>"%s"' % args.engine, changed)
                assert n_sub == 1, n_sub
            if p.name.endswith("Target.cs"):
                changed, n_sub = re.subn(r"EngineIncludeOrderVersion\.Unreal\d+_\d+",
                                         "EngineIncludeOrderVersion." + order, changed)
                assert n_sub == 1, (p.name, n_sub)
                # An older settings version changes build products shared with the installed engine, and UBT refuses the
                # target ("modifies the values of properties").
                changed, n_sub = re.subn(r"BuildSettingsVersion\.\w+", "BuildSettingsVersion.Latest", changed)
                assert n_sub == 1, (p.name, n_sub)
            if rel.replace("\\", "/") == "Config/DefaultEngine.ini":
                assert "[CoreRedirects]" not in changed
                changed = changed.rstrip() + "\n" + redirects(types, args.src, args.dst)
            renamed += changed != text
            out.write_bytes(changed.encode(enc))
    print("%d files copied to %s, %d of them renamed inside; redirects: %s"
          % (files, dst, renamed, {k: len(v) for k, v in types.items()}))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
