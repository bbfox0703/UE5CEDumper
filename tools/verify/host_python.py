"""The Python executable a rig starts a child with when the child's PID matters.

    uv run python tools/verify/host_python.py              # print it, and the one this interpreter was started as
    uv run python tools/verify/host_python.py --selftest   # the gate: the PID holds, and no rig starts a child another way

WHY. `.venv\\Scripts\\python.exe` is a launcher: it starts uv's own python.exe as a CHILD and waits for it. So
`subprocess.Popen([sys.executable, ...]).pid` is the launcher's PID, while the process that opens a pipe, owns the
clipboard or loads a DLL is another one. A rig that injects into that PID, or compares it with the PID the DLL reports,
measures the wrong process. The launcher forwards the exit code and dies with its child, so `subprocess.run` and a kill
are not affected -- only the PID is.

`host_python()` is the interpreter behind the launcher. It sees the standard library only (the project's packages are in
.venv), which is all these children use.
"""
from __future__ import annotations

import ast
import os
import pathlib
import subprocess
import sys

sys.stdout.reconfigure(encoding="utf-8", errors="replace")

ROOT = pathlib.Path(__file__).resolve().parents[2]


def host_python() -> str:
    """The real interpreter: `sys.executable` outside a virtual environment, the one it was made from inside."""
    return getattr(sys, "_base_executable", None) or sys.executable


# ── The gate ─────────────────────────────────────────────────────────────────────────────────────
def _is_sys_executable(node: ast.AST) -> bool:
    return (isinstance(node, ast.Attribute) and node.attr == "executable"
            and isinstance(node.value, ast.Name) and node.value.id == "sys")


def launcher_popens(source: str) -> list[int]:
    """The lines that start a child with subprocess.Popen on sys.executable: directly, through a name bound to it, or
    through a name bound to an argument list that begins with it."""
    tree = ast.parse(source)
    names: set[str] = set()

    def head(node: ast.AST | None) -> bool:
        if node is None:
            return False
        if isinstance(node, ast.BinOp):
            return head(node.left)
        if isinstance(node, (ast.List, ast.Tuple)):
            return bool(node.elts) and head(node.elts[0])
        if isinstance(node, ast.Starred):
            return head(node.value)
        return _is_sys_executable(node) or (isinstance(node, ast.Name) and node.id in names)

    grown = True
    while grown:                                          # a name bound through another name
        grown = False
        for node in ast.walk(tree):
            pairs = []
            if isinstance(node, ast.Assign):
                pairs = [(t, node.value) for t in node.targets]
            elif isinstance(node, ast.AnnAssign):
                pairs = [(node.target, node.value)]
            for target, value in pairs:
                if isinstance(target, ast.Name) and target.id not in names and head(value):
                    names.add(target.id)
                    grown = True

    out = []
    for node in ast.walk(tree):
        if not isinstance(node, ast.Call):
            continue
        called = node.func.attr if isinstance(node.func, ast.Attribute) else getattr(node.func, "id", "")
        if called != "Popen":
            continue
        first = node.args[0] if node.args else next((k.value for k in node.keywords if k.arg == "args"), None)
        if head(first):
            out.append(node.lineno)
    return sorted(out)


_CONTROLS = [
    ("direct", "import subprocess, sys\np = subprocess.Popen([sys.executable, '-c', 'x'])\n", [2]),
    ("through a list bound to a name", "argv = [sys.executable, 'a']\np = subprocess.Popen(argv)\n", [2]),
    ("through list concatenation", "a = [sys.executable] + extra\nPopen(a)\n", [2]),
    ("through a name bound to sys.executable", "PY = sys.executable\nsubprocess.Popen([PY, 'x'])\n", [2]),
    ("two names deep", "PY = sys.executable\nargv = [PY, 'x']\nsubprocess.Popen(argv)\n", [3]),
    ("as the args keyword", "subprocess.Popen(args=[sys.executable])\n", [1]),
    ("a starred list", "a = [sys.executable]\nsubprocess.Popen([*a, 'x'])\n", [2]),
    ("an annotated name", "a: list = [sys.executable]\nsubprocess.Popen(a)\n", [2]),
    ("subprocess.run exposes no PID", "subprocess.run([sys.executable, 'x'])\n", []),
    ("host_python() is the answer", "subprocess.Popen([host_python(), 'x'])\n", []),
    ("another program", "subprocess.Popen([str(exe), sys.executable])\n", []),
]


def tracked_python() -> list[pathlib.Path]:
    out = subprocess.run(["git", "-C", str(ROOT), "ls-files", "-z", "*.py"], capture_output=True, check=True).stdout
    return [ROOT / p for p in out.decode("utf-8").split("\0") if p]


def child_pid_holds(exe: str) -> tuple[int, int]:
    """(Popen's pid, the pid the child says it has)"""
    p = subprocess.Popen([exe, "-c", "import os; print(os.getpid())"], stdout=subprocess.PIPE, text=True)
    out = p.communicate(timeout=60)[0].strip()
    return p.pid, int(out)


def selftest() -> int:
    failed = []
    for what, source, want in _CONTROLS:
        got = launcher_popens(source)
        if got != want:
            failed.append(f"control '{what}': want lines {want}, got {got}")
    popen, child = child_pid_holds(host_python())
    if popen != child:
        failed.append(f"host_python() is itself a launcher: Popen's pid {popen}, the child's own {child}")
    files = tracked_python()
    if not files:
        failed.append("git lists no tracked .py file, so nothing was checked")
    for f in files:
        for line in launcher_popens(f.read_text(encoding="utf-8-sig")):
            failed.append(f"{f.relative_to(ROOT).as_posix()}: line {line} starts a child with Popen on sys.executable. "
                          f"Its pid is the .venv launcher's: use host_python()")
    for msg in failed:
        print("FAIL  " + msg)
    if failed:
        print(f"host_python selftest: FAILED ({len(failed)})")
        return 1
    print(f"host_python selftest OK: {len(_CONTROLS)} controls, {len(files)} file(s), the child's pid is Popen's")
    return 0


def main() -> int:
    if "--selftest" in sys.argv[1:]:
        return selftest()
    print(f"started as {sys.executable}\nhost       {host_python()}\npid        {os.getpid()}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
