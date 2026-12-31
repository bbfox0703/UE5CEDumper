#!/usr/bin/env python3
r"""Author the Blueprint-made properties of DumperTest: Content/BpFields and one variable on the player's Blueprint.

    uv run python tools/ue-sample/repackage.py --engine 5.4 --project DumperTest --compile-only
    uv run python tools/ue-sample/make_blueprint_fields.py
    uv run python tools/ue-sample/repackage.py --engine 5.4 --project DumperTest --configs Shipping

A C++ UPROPERTY cannot be these: UHT takes ASCII names only, and a Blueprint's bool is what most games' own bools are.

  * BP_FieldsA and BP_FieldsB, two siblings under AActor, each with `Shared` (11 and 22), `bBpFlag` and an int whose
    name starts with a Chinese character; A also holds a struct whose TYPE name does. ADumperTestActor spawns one of each
    (BpFieldActors).
  * `bInvincible` on BP_ThirdPersonCharacter, which God Mode takes for a protection flag.

Re-running keeps what is there. Python cannot add a Blueprint variable on UE 5.4, so the module's own
UDumperTestAuthoring does it: compile the editor target first.
"""
import os
import subprocess
import sys
import tempfile

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from repackage import ENGINE_ROOT, PROJECTS_ROOT  # noqa: E402

sys.stdout.reconfigure(encoding="utf-8", errors="replace")
ENGINE, PROJECT, PKG = "5.4", "DumperTest", "/Game/BpFields"
COOK_CLAUSE = '+DirectoriesToAlwaysCook=(Path="%s")' % PKG
SECTION = "[/Script/UnrealEd.ProjectPackagingSettings]\n"

UE_SCRIPT = r'''
import unreal

E, L, A = unreal.EditorAssetLibrary, unreal.BlueprintEditorLibrary, unreal.DumperTestAuthoring
TOOLS = unreal.AssetToolsHelpers.get_asset_tools()
PKG = "/Game/BpFields"
bad = []


def say(*parts):
    print("BPFIELDS:", " ".join(str(p) for p in parts))


def asset(name, cls, factory):
    full = PKG + "/" + name
    return E.load_asset(full) if E.does_asset_exist(full) else TOOLS.create_asset(name, PKG, cls, factory)


def variables(bp, *rows):
    for name, kind, default, struct in rows:
        if not A.add_variable(bp, name, kind, default, struct):
            bad.append(name)
    L.compile_blueprint(bp)
    say(bp.get_name(), "saved:", E.save_asset(bp.get_path_name(), only_if_is_dirty=False), [r[0] for r in rows])


if not E.does_directory_exist(PKG):
    E.make_directory(PKG)
attributes = asset("屬性", unreal.UserDefinedStruct, unreal.StructureFactory())
E.save_asset(attributes.get_path_name(), only_if_is_dirty=False)
for name, shared, life in (("BP_FieldsA", "11.0", "4177"), ("BP_FieldsB", "22.0", "4178")):
    factory = unreal.BlueprintFactory()
    factory.set_editor_property("parent_class", unreal.Actor)
    rows = [("Shared", "float", shared, None), ("bBpFlag", "bool", "true", None), ("生命值", "int", life, None)]
    if name == "BP_FieldsA":
        rows.append(("能力", "struct", "", attributes))
    variables(asset(name, unreal.Blueprint, factory), *rows)
variables(E.load_asset("/Game/ThirdPerson/Blueprints/BP_ThirdPersonCharacter"), ("bInvincible", "bool", "false", None))
say("VERDICT:", "MISSING " + str(bad) if bad else "OK")
'''


def main() -> int:
    project = os.path.join(PROJECTS_ROOT, PROJECT)
    ini = os.path.join(project, "Config", "DefaultGame.ini")
    text = open(ini, encoding="utf-8-sig").read()
    if COOK_CLAUSE not in text:
        # Loaded by path only, so nothing tells the cook about them.
        assert SECTION in text, "run make_usmap_probe.py first: it adds the packaging section"
        open(ini, "w", encoding="utf-8", newline="\n").write(text.replace(SECTION, SECTION + COOK_CLAUSE + "\n", 1))
    script = os.path.join(tempfile.mkdtemp(prefix="bp_fields_"), "author.py")
    open(script, "w", encoding="utf-8", newline="\n").write(UE_SCRIPT)
    editor = os.path.join(ENGINE_ROOT % ENGINE, "Engine", "Binaries", "Win64", "UnrealEditor-Cmd.exe")
    r = subprocess.run([editor, os.path.join(project, PROJECT + ".uproject"), "-run=pythonscript", "-script=" + script,
                        "-unattended", "-nosplash", "-stdout", "-FullStdOutLogOutput"],
                       capture_output=True, encoding="utf-8", errors="replace", timeout=900)
    lines = r.stdout.splitlines()
    for ln in lines:
        if "BPFIELDS:" in ln or "LogPython: Error" in ln:
            print(ln.split("BPFIELDS:", 1)[-1].strip())
    ok = any("BPFIELDS: VERDICT: OK" in ln for ln in lines) and r.returncode == 0
    if not ok:
        print("\n".join(lines[-20:]))
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
