#!/usr/bin/env python3
"""Gate: every pipe command the UI sends is handled by the DLL, and every key of the request is read by THAT command.

  uv run python tools/check_pipe_request_parity.py              # the repository
  uv run python tools/check_pipe_request_parity.py --list       # the keys compared, per command
  uv run python tools/check_pipe_request_parity.py --selftest   # the rules, on made-up sources (every run does them first)

WHY. Both sides type the names by hand. A wrong command name fails loudly ("unknown command"); a wrong request KEY does
not: the DLL takes its default and still answers ok:true. The comparison is per command, because a key that is right for
one command and unknown to another is the likely mistake (`addr` where a command reads `instance_addr`).

WHAT IT DOES NOT SEE, so a pass is not a proof:
  * a key whose name is not a literal at the assignment (`request[key] = v`);
  * a request without a literal `["cmd"]`, or one that another method completes;
  * the other direction. A key the DLL reads and the UI never sends is normal: Cheat Engine scripts and the rigs are
    clients too.
"""
from __future__ import annotations

import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parents[1]
KEY = r'"([a-z_][a-z_0-9]*)"'
COMMENT_OR_STRING = re.compile(r'"(?:\\.|[^"\\\n])*"|//[^\n]*|/\*.*?\*/', re.S)


def strip_comments(text: str) -> str:
    """Comments out, string literals kept: a key named only in a comment is not read."""
    return COMMENT_OR_STRING.sub(lambda m: m.group(0) if m.group(0)[0] == '"' else ' ', text)


def block(text: str, open_at: int) -> str:
    """The text inside the brace at `open_at`, without the outer pair. A brace inside a string does not count."""
    depth = 0
    for m in re.compile(r'"(?:\\.|[^"\\\n])*"|\'(?:\\.|[^\'\\\n])\'|[{}]').finditer(text, open_at):
        if m.group(0) == '{':
            depth += 1
        elif m.group(0) == '}':
            depth -= 1
            if depth == 0:
                return text[open_at + 1:m.start()]
    raise ValueError(f'unbalanced brace at {open_at}')


def keys_read(body: str, name: str = 'request') -> set[str]:
    """Keys read from the json called `name`: a member call, an index, or a helper given it and the key."""
    return set(re.findall(r'\b' + name + r'\s*(?:\.\s*\w+(?:<[^>]*>)?\s*\(|\[|,)\s*' + KEY, body))


def dll_side(header: str, fern: str) -> dict[str, set[str]]:
    """-> {command: keys its branch reads}, following a helper that is given the whole request."""
    const = dict(re.findall(r'(CMD_[A-Z_0-9]+)\s*(?:\[\]\s*)?=\s*"([a-z_0-9]+)"', strip_comments(header)))
    fern = strip_comments(fern)
    helpers: dict[str, set[str]] = {}
    for text in (strip_comments(header), fern):
        for m in re.finditer(r'\b(\w+)\s*\(([^(){};]*\bjson\s*&\s*(\w+)[^(){};]*)\)\s*(?:const\s*)?\{', text):
            helpers.setdefault(m.group(1), set()).update(keys_read(block(text, m.end() - 1), m.group(3)))
    out: dict[str, set[str]] = {}
    for m in re.finditer(r'\bif\s*\(([^{};]*\bcmd == Renge::CMD_[^{};]*)\)\s*\{', fern):
        body = block(fern, m.end() - 1)
        reads = keys_read(body)
        for h, keys in helpers.items():
            if re.search(r'\b' + h + r'\s*\((?:[^();]*,\s*)?request\b', body):
                reads |= keys
        for c in re.findall(r'cmd == Renge::(CMD_[A-Z_0-9]+)', m.group(1)):
            if c in const:
                out.setdefault(const[c], set()).update(reads)
    return out


def depth_one(body: str) -> str:
    """An initialiser's own level: nested braces out, so an array item's keys are not taken for the request's."""
    out, i = [], 0
    for m in re.finditer(r'"(?:\\.|[^"\\\n])*"|\{', body):
        if m.start() < i or m.group(0) != '{':
            continue
        out.append(body[i:m.start()])
        i = m.start() + len(block(body, m.start())) + 2
    out.append(body[i:])
    return ''.join(out)


NEW = re.compile(r'(?:\b(\w+)\s*=\s*)?new\s*(?:JsonObject\s*)?(?:\(\s*\)\s*)?\{')
METHOD = re.compile(r'^    (?:public|private|internal|protected)\b', re.M)


def ui_side(text: str) -> list[tuple[str, str, int]]:
    """-> [(command, key, offset)], and (command, '', offset) once per request."""
    text = COMMENT_OR_STRING.sub(
        lambda m: m.group(0) if m.group(0)[0] == '"' else re.sub(r'[^\n]', ' ', m.group(0)), text)
    found = []
    for m in NEW.finditer(text):
        try:
            own = depth_one(block(text, m.end() - 1))
        except ValueError:
            continue
        cmd = re.search(r'\[\s*"cmd"\s*\]\s*=\s*' + KEY, own)
        if not cmd:
            continue
        at = m.start()
        found.append((cmd.group(1), '', at))
        found += [(cmd.group(1), k, at) for k in re.findall(r'\[\s*' + KEY + r'\s*\]\s*=(?!=)', own) if k != 'cmd']
        if not m.group(1):
            continue
        # Keys added to the same variable later, up to where it is assigned again or the method ends.
        name, start = m.group(1), m.end()
        ends = [e.start() for e in (METHOD.search(text, start),
                                    re.compile(r'\b' + name + r'\s*=\s*new\b').search(text, start)) if e]
        tail = text[start:min(ends, default=len(text))]
        found += [(cmd.group(1), k, at)
                  for k in re.findall(r'\b' + name + r'\s*\[\s*' + KEY + r'\s*\]\s*=(?!=)', tail) if k != 'cmd']
    return found


def problems(dll: dict[str, set[str]], sent, envelope=frozenset()) -> list[str]:
    """`envelope`: keys the DLL reads before it dispatches, whatever the command."""
    bad = []
    for cmd, key, where in sent:
        if cmd not in dll:
            if not key:
                bad.append(f'{where}: sends "{cmd}", which no branch of Fern.cpp handles')
        elif key and key not in dll[cmd] and key not in envelope:
            bad.append(f'{where}: "{cmd}" is sent with "{key}", which its branch does not read')
    return sorted(set(bad))


def envelope_keys(fern: str) -> set[str]:
    """Keys read outside every command branch."""
    fern = strip_comments(fern)
    spans = []
    for m in re.finditer(r'\bif\s*\(([^{};]*\bcmd == Renge::CMD_[^{};]*)\)\s*\{', fern):
        spans.append((m.start(), m.end() + len(block(fern, m.end() - 1))))
    out, i = [], 0
    for a, b in spans:
        if a >= i:
            out.append(fern[i:a])
            i = b
    out.append(fern[i:])
    return keys_read('\n'.join(out))


def selftest() -> int:
    header = 'constexpr const char* CMD_WALK = "walk"; constexpr const char* CMD_READ = "read"; // CMD_OLD = "old"\n' \
             'inline bool ParseOuter(const nlohmann::json& q, int& n) { n = q.find("outer") != q.end(); return true; }\n'
    fern = '''
static int IntOf(const json& j, const char* k, int d) { return j.value(k, d); }
static Opt Parse(const json& q) { return q.value("limit", 5); }
std::string F(const json& request) {
  auto grant = request.value("grant", false);
  if (cmd == Renge::CMD_WALK) { auto a = request.value("addr", "}"); IntOf(request, "depth", 1); /* request["ghost"] */ }
  else if (cmd == Renge::CMD_READ) { Parse(request); if (!Aura::ParseOuter(request, n)) return; if (request.contains("size")) {} }
}'''
    dll, env = dll_side(header, fern), envelope_keys(fern)

    def run(cs: str) -> list[str]:
        return problems(dll, ui_side(cs), env)

    cases = [
        ('the two commands are found', set(dll) == {'walk', 'read'}),
        ('a member call, a helper with the key, and a brace in a string', dll['walk'] == {'addr', 'depth'}),
        ('a helper given the whole request', dll['read'] == {'limit', 'size', 'outer'}),
        ('right keys pass', not run('var r = new JsonObject { ["cmd"] = "walk", ["addr"] = a, ["depth"] = 2 };')),
        ("another command's key fails", len(run('var r = new JsonObject { ["cmd"] = "walk", ["size"] = 2 };')) == 1),
        ('a key read only in a comment fails', len(run('new JsonObject { ["cmd"] = "walk", ["ghost"] = 2 };')) == 1),
        ('an unknown command fails once', len(run('new JsonObject { ["cmd"] = "wallk", ["addr"] = 2 };')) == 1),
        ('a key added later fails', len(run('var r = new JsonObject { ["cmd"] = "read" };\nif (x) r["dept"] = 1;')) == 1),
        ('a key added after a new request is not the first one\'s',
         not run('var r = new JsonObject { ["cmd"] = "read" };\nr = new JsonObject { ["cmd"] = "walk" };\nr["addr"] = 1;')),
        ('a nested item\'s keys are its own',
         not run('new JsonObject { ["cmd"] = "read", ["size"] = new JsonArray(new JsonObject { ["off"] = 1 }) };')),
        ('a target-typed new', len(run('JsonObject r = new() { ["cmd"] = "walk", ["nope"] = 1 };')) == 1),
        ('a key read before the dispatch is any command\'s', not run('new JsonObject { ["cmd"] = "read", ["grant"] = 1 };')),
        ('a comparison is not an assignment', not run('var r = new JsonObject { ["cmd"] = "read" };\nif (r["x"] == null) {}')),
        ('commented-out code is not sent', not run('// new JsonObject { ["cmd"] = "wallk" };')),
    ]
    failed = [n for n, ok in cases if not ok]
    for n in failed:
        print(f'  selftest FAILED: {n}')
    print(f'check_pipe_request_parity selftest: {len(cases) - len(failed)} of {len(cases)} passed')
    return 1 if failed else 0


def main() -> int:
    if selftest():
        return 1
    if '--selftest' in sys.argv:
        return 0
    src = ROOT / 'dll' / 'src'
    fern = (src / 'Fern.cpp').read_text(encoding='utf-8')
    dll = dll_side('\n'.join(p.read_text(encoding='utf-8') for p in sorted(src.glob('*.h'))), fern)
    sent = []
    for p in sorted((ROOT / 'ui' / 'UE5DumpUI').rglob('*.cs')):
        if {'obj', 'bin'} & set(p.relative_to(ROOT).parts):
            continue
        text = p.read_text(encoding='utf-8')
        for cmd, key, at in ui_side(text):
            sent.append((cmd, key, f'{p.relative_to(ROOT).as_posix()}:{text.count(chr(10), 0, at) + 1}'))
    commands = {c for c, k, _ in sent if not k}
    pairs = {(c, k) for c, k, _ in sent if k}
    if '--list' in sys.argv:
        for c in sorted(commands):
            print(f'  {c}: {" ".join(sorted(k for d, k in pairs if d == c)) or "-"}')
    # An extraction that stopped matching would pass by comparing nothing.
    if len(dll) < 90 or len(commands) < 80 or len(pairs) < 150:
        print(f'CHECK FAILED: only {len(dll)} handled commands, {len(commands)} sent and {len(pairs)} keys were found: '
              f'the sources no longer have the shape this gate reads')
        return 1
    bad = problems(dll, sent, envelope_keys(fern))
    for b in bad:
        print('  ' + b)
    if bad:
        print(f'CHECK FAILED: {len(bad)} request(s) the DLL does not read as sent')
        return 1
    print(f'CHECK OK: {len(commands)} commands and {len(pairs)} command/key pairs the UI sends are read by the DLL')
    return 0


if __name__ == '__main__':
    sys.exit(main())
