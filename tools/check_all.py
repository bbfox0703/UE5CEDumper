#!/usr/bin/env python3
"""Run every doc/source gate CI runs, in CI's order, from one command.

    uv run python tools/check_all.py            # every pre-build gate
    uv run python tools/check_all.py --quick    # skip the two that need a Ghidra-pattern re-extract
    uv run python tools/check_all.py --list     # print the sequence and exit
    uv run python tools/check_all.py --selftest # the result classifier's controls only (every run does them first)

WHY THIS EXISTS. CI runs the gates as inline `pwsh` lines in
`.github/workflows/ci.yml`, each with its own `throw`, and a session that knows only
some of them runs those, sees green, opens a PR and reddens CI on a gate it has never
heard of. This runs them all from one command.

⛔ DERIVE THE COUNT, never type it: a number in prose does not move when someone
appends a tuple. `--list` prints it, and the run's own final line reports
"N gate(s) run".

⚠ ADDING A GATE MEANS ADDING IT TO BOTH LISTS (this file and `ci.yml`) -- enforced by
the `check_ci_gate_parity` gate, which also requires each CI line's exit check
([CI-GATE-DRIFT-2026-09-25]). CI additionally runs `check_proxy_exports --artifacts`
post-build, which needs a build and is deliberately not here. Compare them with:
    uv run python tools/check_ci_gate_parity.py --list

⚠ A GATE THAT CANNOT RUN HERE says so on its LAST line ("SKIPPED: ...", "SKIP: ...", or
"<gate>: SKIP -- ...") and exits 0; it is counted as skipped, not run (classify below).

⚠ ORDER MATTERS. `aob_specificity` reads the TSV that `extract_patterns --check`
writes, so it cannot run first. The sequence below is CI's, not alphabetical.

⚠ This deliberately does NOT build anything. `check_proxy_exports --artifacts`
inspects the BUILT proxy DLLs -- what the game's loader actually sees -- and is left
to CI (or to a local `build.ps1 -Target DLL` followed by
`uv run python tools/check_proxy_exports.py --artifacts --list`).

The failure text under each gate is CI's own, copied so a local failure reads the
same as the one that will appear on the PR.
"""
from __future__ import annotations

import argparse
import os
import re
import subprocess
import sys
import time

sys.stdout.reconfigure(encoding="utf-8", errors="replace")

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TSV = os.path.join("out", "sweep", "patterns.tsv")

# Gates whose failure is REPORTED but does not fail the run.
#
# The rule this encodes: a red build must mean "the software is wrong", never
# "someone forgot a tick". Every blocking gate here fails in the SAME commit as the
# change that broke it, so its fix is local and the noise is ~zero. An advisory gate
# is one that fails LATER, decoupled from the change -- which is how a team learns to
# read red as "probably just docs" and then misses a real one.
#
# check_audit_register is not a gate (the SCRIPT stays -- `--list` is the documented
# way to derive the register count; never hand-tally it). It keeps an audit's open
# count honest WHILE a fix programme runs, and none is running. An advisory gate is the
# worst of both worlds -- it cannot fail the build, so it is a ::warning:: nobody
# reads, while still costing a run every time. Re-open an audit round => re-add it,
# BLOCKING.
ADVISORY = set()

# (name, argv, why-it-failed text from ci.yml, needs_pattern_extract)
GATES = [
    ("extract_patterns --check",
     ["tools/ghidra/extract_patterns.py", "dll/src/Himmel.h", TSV, "--check"],
     "the Himmel.h pattern tables disagree with the counts CLAUDE.md/docs assert, "
     "or a table is unsorted / carries a dead constant", True),

    ("blocktest",
     ["tools/ghidra/blocktest.py"],
     "the AOB code-block library (tools/ghidra/blocks/blocks.json) no longer matches "
     "what the extractor produces", False),

    ("check_live_verification",
     ["tools/check_live_verification.py"],
     "a roadmap 'In-game verification pending' caveat is untagged or untracked in "
     "the verification register", False),

    ("check_pipe_request_parity",
     ["tools/check_pipe_request_parity.py"],
     "the UI sends the DLL a pipe command it does not handle, or a request key that command does not read (the DLL "
     "then takes its default and still answers ok). The output names each line", False),

    ("check_open_index",
     ["tools/check_open_index.py"],
     "docs/open-items.md, the one index of open work, disagrees with docs/todo.md or docs/verification-register.md: an "
     "open heading or census row with no row in the index, or a row whose item is gone. The output names each line",
     False),

    ("aob_specificity --check",
     ["tools/pe/aob_specificity.py", "--tsv", TSV,
      "--baseline", "tools/pe/aob-specificity-baseline.tsv", "--check"],
     "an AOB pattern's n-gram specificity moved against the golden baseline", True),

    ("pe_scan_selftest",
     ["tools/ghidra/pe_scan_selftest.py"],
     "the PE scanner self-test failed", False),

    # [VND583-16] the CRC oracle must MERGE, never overwrite: its rows outlive the Editors they came from
    ("crc_oracle_selftest",
     ["tools/verify/crc_authority_survey.py", "--selftest"],
     "the CRC oracle merge self-test failed", False),

    # [VER-410-GATE] rev 9: the offline mirror of Genau's VERSIONINFO reader ports EngineBuildStringCode; a port that
    # drifts mis-plans every row chosen by which tier a title's resource reaches
    ("pe_version_probe_selftest",
     ["tools/verify/pe_version_probe.py", "--selftest"],
     "pe_version_probe.py's port of Grimoire::EngineBuildStringCode no longer gives the C++ helper test's answers",
     False),

    # [SDK-METACLASS] the engine-source oracle for SDK headers: its verdicts are evidence, so every known blind spot
    # is a fixture that must keep its verdict
    ("sdk_source_oracle_selftest",
     ["tools/verify/sdk_source_oracle.py", "--selftest"],
     "the SDK engine-source oracle self-test failed -- a verdict it gives on real headers can no longer be trusted",
     False),

    # [PROXYREFRESH-NONSHIPPING-EXE] the rig every proxy-mode game row runs first: a deployment it cannot see is
    # never refreshed, and the game then answers with an old build. Temp trees only, no library is read.
    ("proxy_refresh_selftest",
     ["tools/verify/proxy_refresh.py", "--selftest"],
     "proxy_refresh.py's controls failed -- it would miss a deployed proxy, touch a DLL that is not ours, refresh "
     "one a running game maps, or lose a backup. Run 'uv run python tools/verify/proxy_refresh.py --selftest'", False),

    # [RIG-PIPE-DOUBLE-CONNECT] the pipe rigs open through PipeClient: a second connect that opens again while its
    # first handle is held needs one more pipe instance than the UI leaves (it holds two of three), so the rig cannot
    # connect while the UI is up; and a reopened connection must start clean
    ("pipe_client_selftest",
     ["tools/verify/pipe_client.py", "--selftest"],
     "PipeClient.connect() opened again on an open client (with the UI connected, a rig then finds no free pipe "
     "instance), did not reopen a closed one, or carried bytes into a new connection. "
     "Run 'uv run python tools/verify/pipe_client.py --selftest'", False),

    # [UV-PYTHON-2026-11-29] .venv's python.exe is a launcher, so Popen([sys.executable]).pid is not the process that
    # runs the script; a rig that injects into that pid or compares it measures the wrong process.
    ("host_python_selftest",
     ["tools/verify/host_python.py", "--selftest"],
     "a rig starts a Python child with subprocess.Popen on sys.executable, whose pid is the .venv launcher's and not the "
     "child's. Use host_python() from tools/verify/host_python.py. Run 'uv run python tools/verify/host_python.py --selftest'", False),

    ("check_axaml_strings",
     ["tools/check_axaml_strings.py"],
     "an en.axaml key is referenced-but-undefined (a load-time crash) or "
     "defined-but-unreferenced (dead), or a view hard-codes a user-visible string. "
     "Run 'uv run python tools/check_axaml_strings.py --list'", False),

    ("check_res_format",
     ["tools/check_res_format.py"],
     "an en.axaml template a call formats does not fit the call's arguments (too few, an unused one, a gap) or "
     "holds a stray brace -- Res.FormatTemplate would degrade that line. Run 'uv run python tools/check_res_format.py --list'", False),

    ("check_vm_status_literals",
     ["tools/check_vm_status_literals.py"],
     "a view model's StatusText literal count moved off the baseline -- a NEW literal belongs "
     "in en.axaml ([VM-INLINE-STRINGS]); a removed one means 'uv run python tools/check_vm_status_literals.py --update'", False),

    ("check_ui_literals",
     ["tools/check_ui_literals.py"],
     "a file's count of hard-coded UI text outside the views' markup and the status lines moved off the baseline -- "
     "a NEW one (code-behind Text / Content / Title / ToolTip, a ConfirmDialog / SetError / SetOperationResult / "
     "Complete message, ErrorMessage) belongs in en.axaml; a removed one means 'uv run python tools/check_ui_literals.py --update'", False),

    ("check_comment_history",
     ["tools/check_comment_history.py"],
     "a file's count of history lines in comments moved off the baseline ([COMMENT-NO-HISTORY-2026-11-18]) -- a NEW "
     "one (a fix narrative, a review id, 'used to', a measurement, a build number) goes to dev-log.md under a [TAG] and "
     "the comment keeps the tag and its date; a removed one means 'uv run python tools/check_comment_history.py --update'", False),

    ("check_mailbox_contract",
     ["tools/check_mailbox_contract.py"],
     "the CE Lua mailbox contract changed without a version bump, or "
     "CeMailboxLayout.ContractVersion disagrees with Mimic::MAILBOX_CONTRACT", False),

    # The .cpp / .asm / .def trio of the winmm proxy is generated: a hand edit to one of them, or to a template, is lost
    # or comes back at the next run
    ("gen_proxy_forwarders --check",
     ["scripts/gen_proxy_forwarders.py", "winmm", "--check", "--from-def"],
     "a tracked winmm proxy file is not what scripts/gen_proxy_forwarders.py writes. Change the template there and "
     "re-run it, never the generated file", False),

    # The rig that calls an export in the game picks its process by name: an exact name first, then a name's start
    ("call_export_selftest",
     ["tools/verify/call_export.py", "--selftest"],
     "call_export.py no longer finds the process it is asked for. Run 'uv run python tools/verify/call_export.py --selftest'",
     False),

    ("check_derived_counts",
     ["tools/check_derived_counts.py"],
     "a doc states a count that disagrees with the tree, or a registered claim was "
     "reworded so the check silently stopped covering it", False),

    ("check_ue_sample_values",
     ["tools/check_ue_sample_values.py"],
     "tools/ue-sample/README.md and the DumperTest sources disagree. "
     "Run 'uv run python tools/check_ue_sample_values.py --list'", False),

    ("check_no_local_paths",
     ["tools/check_no_local_paths.py"],
     "a tracked file carries a concrete user home path. Use %LOCALAPPDATA% / "
     "%APPDATA% / %USERPROFILE%, or a placeholder", False),

    ("check_text_integrity",
     ["tools/check_text_integrity.py"],
     "a tracked text file holds a control byte (NUL, backspace, vertical tab ...): a backslash escape that a "
     "shell heredoc collapsed before a patch script ran. The output names the file, line and byte", False),

    ("check_engine_prefixes",
     ["tools/check_engine_prefixes.py"],
     "the engine-package lists in Aura.h, DumpAllService.cs and scripts/analysis/engine_paths.py name "
     "different modules, so the DLL, Dump All and the analysis scripts disagree about which classes are the "
     "engine's. Aura.h is the source",
     False),

    ("check_analysis_selftests",
     ["tools/check_analysis_selftests.py"],
     "a script under scripts/analysis/ fails its own --self-test (diff_dumps.py: the patch diff no longer "
     "reports what its specification says). The output names each failed assertion", False),

    ("check_md_links",
     ["tools/check_md_links.py"],
     "a relative link in a tracked .md file does not resolve. Run "
     "'uv run python tools/check_md_links.py --list'; --fix previews the provable rewrites. "
     "NOTE it checks the FILE, never the :LINE -- line drift is invisible to it", False),

    ("check_evidence_index",
     ["tools/check_evidence_index.py"],
     "docs/evidence/ drifted from the claims it serves -- an artifact whose claim tag no "
     "longer appears anywhere else under docs/ (an ORPHAN), or a directory missing from the "
     "index. Age is never the reason to delete evidence; orphanhood is", False),

    ("check_inert_trimming",
     ["tools/check_inert_trimming.py"],
     "a TextBlock asks for TextTrimming inside a horizontal StackPanel, where it can "
     "never fire, and no ancestor carries a ToolTip.Tip -- so the clipped tail is "
     "unreadable. This defect class has shipped four times", False),

    ("check_proxy_exports",
     ["tools/check_proxy_exports.py"],
     "a dll/src/Proxy*.def omits a real export or fails to pin its real ordinal. "
     "A .def line exports nothing on its own; it needs an implementation in the "
     "matching Lugner_*.cpp/.asm", False),

    ("check_processevent_slots",
     ["tools/check_processevent_slots.py"],
     "Grimoire.h's ProcessEvent vtable slot table disagrees with the vendored "
     "RE-UE4SS templates it was transcribed from. It is DERIVED data -- run "
     "'uv run python tools/check_processevent_slots.py --list'. ⚠ The runtime pattern scan is "
     "still primary and a per-BUILD difference is not a bug; this only pins the "
     "fallback table against its own source", False),

    # [UE-OVERRIDE-411] review 2: the call sites that size a ProcessEvent buffer live in files no test target compiles
    ("check_processevent_buffers",
     ["tools/check_processevent_buffers.py"],
     "a buffer handed to ProcessEvent is sized from a UFunction ParmsSize without Ubel::ParamBufferSize / "
     "DynOff::ProcessEventBufferBytes, or a UE5_CallProcessEventEx size is not its buffer's own size. ParmsSize is "
     "read from the UFunction's tail, which a UE version from the wrong side of 4.18 misplaces, and ProcessEvent then "
     "writes the return value past the buffer ([UE-OVERRIDE-411]). Size it with Ubel::ParamBufferSize", False),

    ("check_property_family",
     ["tools/check_property_family.py"],
     "somebody assigned a DynOff sizeof(FProperty) family member directly instead of "
     "going through ApplyPropertyFamily. A split family does NOT crash -- struct reads "
     "stay correct while TArray element descriptors and every enum name read 8 bytes "
     "off -- which is why audit #5 G12 found it late and why its own fix missed a third "
     "writer. Run 'uv run python tools/check_property_family.py --list'", False),

    # [MH-PRERESERVE-PROXY] dll/src/Lager.h is a pure transcription of vendor/minhook's buffer.c; a submodule bump that
    # moved a walk or a constant would leave the model -- and every live "serves/covers" verdict -- silently wrong.
    ("check_lager_vendor_sync",
     ["tools/check_lager_vendor_sync.py"],
     "vendor/minhook moved out of sync with dll/src/Lager.h or dll/src/Falsch.cpp: a block/range/slot constant, "
     "one of the FindPrev/FindNext/GetMemoryBlock walks, or trampoline.c's CreateTrampolineFunction changed, and "
     "Lager.h / Falsch's replay still model the old MinHook. Re-verify them (and their dll_helpers_test cases), then "
     "update the constant / GOLDEN it names. Run "
     "'uv run python tools/check_lager_vendor_sync.py --list'", False),

    ("check_ce_untick_placement",
     ["tools/check_ce_untick_placement.py"],
     "a CE Lua bail-out unticks its record with an IMMEDIATE 'memrec.Active = false' "
     "inside [ENABLE], which CE silently ignores -- setActive early-exits while "
     "autoassemble is still running, so the row ends up TICKED over a cheat that "
     "applied nothing. Use the deferred form (CeLuaHygiene.AppendDeferredUntick). "
     "Run 'uv run python tools/check_ce_untick_placement.py --list' for every site and its "
     "verdict, or '--selftest' for the negative controls", False),

    ("check_badge_prime_symmetry",
     ["tools/check_badge_prime_symmetry.py"],
     "a gameplay card's badge is reset to Unknown on disconnect and primed by NOTHING on "
     "connect, so after a UI reconnect it reads 'never asked' over state the DLL is still "
     "holding -- a live Fly or Move Speed hold with no sign the game is modified. Add the "
     "read to TeleportViewModel.PrimeHeldBadgesAsync, quietly (no IsBusy, no StatusText). "
     "It counts Apply*State SYMBOLS, so the two time lanes are one entry. "
     "Run 'uv run python tools/check_badge_prime_symmetry.py --list' or '--selftest'", False),

    ("check_ce_idlewait_scope",
     ["tools/check_ce_idlewait_scope.py"],
     "a CE mailbox emitter's bounded wait-for-IDLE is conditioned on the "
     "enable/disable discriminator, so only ONE of the two blocks gets it -- while the "
     "cmd store below is emitted for both. The unguarded block then writes operands, "
     "clears status and stores cmd while another command may still be in flight "
     "(a write over the in-flight command). Emit the call unconditionally and pass "
     "the [ENABLE] block's untick mode and MailboxTimeout.SilentReturn for [DISABLE] "
     "('enable ? MailboxTimeout.UntickWithoutDisableAndReturn : MailboxTimeout.SilentReturn' in a stateful toggle). "
     "It deliberately does NOT flag a guard that is not the enable discriminator "
     "(if (dll), if (verifyReturn)) -- that split is what keeps the check baseline-free. "
     "Run 'uv run python tools/check_ce_idlewait_scope.py --list' or '--selftest'", False),

    ("check_clipboard_delivery",
     ["tools/check_clipboard_delivery.py"],
     "a DELIVERY clipboard copy (the payload is a generated CE script / memory-record "
     "XML) discards CopyToClipboardAsync's result, so the status can claim a paste-able "
     "script the clipboard never took -- and the user then pastes the PREVIOUS script "
     "into Cheat Engine and runs it. Route it through Helpers/ClipboardDelivery. "
     "Convenience copies (an address, a name) are deliberately NOT flagged: that split "
     "is what keeps this check baseline-free. "
     "Run 'uv run python tools/check_clipboard_delivery.py --list' or '--selftest'", False),

    ("check_json_default_ignore",
     ["tools/check_json_default_ignore.py"],
     "a value-type property whose initializer differs from default(T) is serialized under "
     "WhenWritingDefault, so a user choosing the type-default (0 / false) has the key OMITTED "
     "and the next load silently re-runs the initializer -- [W1-QUOTA-UNLIMITED] deleted "
     "snapshots that way. Drop WhenWritingDefault from the context (the spec rule), or mark a "
     "property that can never take default(T) [JsonIgnore(Condition = JsonIgnoreCondition.Never)]. "
     "Run 'uv run python tools/check_json_default_ignore.py --list' or '--selftest'", False),

    ("check_session_gate",
     ["tools/check_session_gate.py"],
     "a command hands a STORED snapshot's address (Live Walker / Locate / Copy) to the running game "
     "with nothing enabling it that reaches the game session (GameSessionId / _currentSessionId), so a "
     "previous launch's address is walked in this one. Gate it the way Snapshot Diff and SPC do "
     "([W1-PIVOT-SESSION]). Run 'uv run python tools/check_session_gate.py --list' or '--selftest'", False),

    ("check_pipe_reference",
     ["tools/check_pipe_reference.py"],
     "docs/pipe-commands.md -- the pipe reference every release ships as Pipe-Commands.md for AI clients -- no "
     "longer matches the DLL: a command in Renge.h has no section (or a section names no command), a request or "
     "response key a Fern.cpp branch reads or sets is not named in its section, the stated count is stale, or "
     "build.ps1 stopped copying it. Edit the section in the same commit as the code; "
     "'uv run python tools/check_pipe_reference.py --skeleton' prints one for a new command", False),

    # [COMMENT-INTEGRITY-2026-09-26] A comment may not point at code by line number (a `File:NNN` drifts with every
    # edit above it), claim "no test target compiles X" when one does, or name a .md / section / [TAG] that
    # does not exist. docs/comment-integrity-eval.md has the measurements; cite a symbol instead of a line.
    ("check_comment_refs",
     ["tools/check_comment_refs.py"],
     "a comment points at code by line number, claims no test target compiles a file that one does, or names a "
     ".md / section / [TAG] that is not there. Cite the function / constant / [TAG] instead of the line. "
     "Run 'uv run python tools/check_comment_refs.py --list' or '--selftest'", False),

    # [CI-GATE-DRIFT-2026-09-25] Enforces the docstring's both-lists rule: every gate here also runs in ci.yml, with
    # the same arguments, and CI runs no pre-build gate this list lacks.
    ("check_ci_gate_parity",
     ["tools/check_ci_gate_parity.py"],
     "a gate runs in tools/check_all.py but not in .github/workflows/ci.yml, or the other way round -- add it to "
     "BOTH lists with the same arguments. Run 'uv run python tools/check_ci_gate_parity.py --list'", False),

    # [PATH-SHAPE-2026-09-25] The Lua suites -- the only behavioural tests of the .CT and of the Lua the
    # UI emits -- on CE's own VM. SKIPS (exit 0, counted as skipped) where out/ce_lua53 is not built, e.g. CI: building it needs a local
    # Cheat Engine, which a gate must not reach for. Machine-bound suites are excluded (the script says which).
    ("check_lua_suites",
     ["tools/check_lua_suites.py"],
     "a scripts/tests/*.lua suite failed on Cheat Engine's own Lua VM -- the .CT or an emitted CE script regressed. "
     "Run 'uv run python tools/check_lua_suites.py' (and --list for what runs and what is excluded)", False),

    # The local-LLM helper's pure logic -- above all the game guard, whose regression would leave a ~14 GB model
    # on the GPU while a commercial game runs. No network and no processes, so it runs identically in CI.
    ("ollama_local --selftest",
     ["tools/llm/ollama_local.py", "--selftest"],
     "tools/llm/ollama_local.py's controls failed -- the commercial-game / DumperTest classification, the model "
     "tag match, the chunker or the settings.local.json hook merge regressed. Run "
     "'uv run python tools/llm/ollama_local.py --selftest' for the failing control", False),
]


def last_line(stdout: str) -> str:
    return ([ln for ln in (stdout or "").splitlines() if ln.strip()][-1:] or [""])[0]


def classify(name: str, returncode: int, stdout: str) -> str:
    """ok / skip / warn / fail for one gate's result."""
    if returncode == 0:
        # "SKIPPED: ..." / "SKIP: ...", or "<gate>: SKIP -- ..." (check_processevent_slots). Upper case only: a
        # summary's "skipped 0" or prose is not a skip.
        return "skip" if re.match(r"\s*(?:[\w.-]+:\s*)?SKIP(?:PED)?\b", last_line(stdout)) else "ok"
    return "warn" if name in ADVISORY else "fail"


# A gate that cannot run here says so and exits 0 (check_lua_suites without its CE host: "SKIPPED: ...";
# check_ue_sample_values without its sample: "SKIP: ..."). Counting that as a pass would make the summary say
# "0 skipped" on a machine where the Lua suites never ran.
_CLASSIFY_SELFTEST = [
    ("a pass", ("g", 0, "  ok  x\nCHECK OK: all fine\n"), "ok"),
    ("a failure", ("g", 1, "CHECK FAILED\n"), "fail"),
    ("a gate that could not run and said SKIPPED", ("g", 0, "SKIPPED: the host is not built here.\n"), "skip"),
    ("the SKIP: spelling too", ("g", 0, "SKIP: tools/ue-sample not present\n\n"), "skip"),
    ("a skip line that is not the LAST line is not a skip", ("g", 0, "SKIPPED: one part\nCHECK OK: the rest\n"), "ok"),
    ("a failure that printed SKIPPED is still a failure", ("g", 2, "SKIPPED: x\n"), "fail"),
    # check_processevent_slots names itself first -- and skips on
    # every fresh clone and on CI, where vendor/RE-UE4SS/ is gitignored.
    ("a gate that names itself before SKIP",
     ("g", 0, "check_processevent_slots: SKIP -- no vendored templates under vendor\\RE-UE4SS\n"), "skip"),
    ("a summary that counts skipped rows is not a skip", ("g", 0, "blocks 340   ok 340   FAIL 0   skipped 0\n"), "ok"),
    ("a lower-case 'skip' in prose is not a skip", ("g", 0, "check_x: skip list empty, all checked\n"), "ok"),
    # Upper case too: SKIP must START the line (after an optional
    # '<gate>:'), and be a whole word -- re.search, a dropped \b or a '.*' prefix would take these.
    ("an upper-case SKIPPED count later in a summary is not a skip", ("g", 0, "blocks 3   ok 3   SKIPPED 0\n"), "ok"),
    ("SKIPPING is not SKIP", ("g", 0, "check_x: SKIPPING nothing, all checked\n"), "ok"),
]


def selftest(verbose: bool) -> bool:
    ok_all = True
    for what, args_, want in _CLASSIFY_SELFTEST:
        got = classify(*args_)
        ok_all &= got == want
        if verbose or got != want:
            print("  %s  %s%s" % ("PASS" if got == want else "FAIL", what,
                                  "" if got == want else "   want %s, got %s" % (want, got)))
    return ok_all


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--quick", action="store_true",
                    help="skip the two gates that re-extract the Ghidra pattern TSV")
    ap.add_argument("--list", action="store_true", help="print the sequence and exit")
    ap.add_argument("--selftest", action="store_true", help="run the result classifier's controls and exit")
    args = ap.parse_args()

    if not selftest(args.selftest):
        print("check_all: its result classifier misses its own controls (above) -- the summary would lie.")
        return 1
    if args.selftest:
        print("selftest: PASS")
        return 0

    if args.list:
        for i, (name, argv, _, slow) in enumerate(GATES, 1):
            print("%2d. %-28s %s%s" % (i, name, "uv run python " + " ".join(argv),
                                       "   [--quick skips]" if slow else ""))
        return 0

    os.makedirs(os.path.join(ROOT, "out", "sweep"), exist_ok=True)
    failed, skipped, advisory = [], [], []
    t0 = time.time()

    for name, argv, why, slow in GATES:
        if args.quick and slow:
            skipped.append(name)
            print("  SKIP  %s" % name)
            continue
        t = time.time()
        r = subprocess.run([sys.executable] + argv, cwd=ROOT,
                           capture_output=True, text=True,
                           encoding="utf-8", errors="replace")
        dt = time.time() - t
        verdict = classify(name, r.returncode, r.stdout)
        if verdict == "ok":
            print("  ok    %-28s %5.1fs  %s" % (name, dt, last_line(r.stdout)[:96]))
        elif verdict == "skip":
            skipped.append(name)
            print("  SKIP  %-28s %5.1fs  %s" % (name, dt, last_line(r.stdout).strip()[:96]))
        elif verdict == "warn":
            advisory.append((name, why, r))
            print("  warn  %-28s %5.1fs  exit=%d  (advisory -- does not fail the run)"
                  % (name, dt, r.returncode))
        else:
            failed.append((name, why, r))
            print("  FAIL  %-28s %5.1fs  exit=%d" % (name, dt, r.returncode))

    print()
    print("%d gate(s) run, %d failed, %d advisory, %d skipped, %.1fs total"
          % (len(GATES) - len(skipped), len(failed), len(advisory), len(skipped),
             time.time() - t0))

    for name, why, r in advisory:
        print()
        print("-" * 78)
        print("ADVISORY (not a build failure): %s" % name)
        print("what drifted: %s" % why)
        out = ((r.stdout or "") + (r.stderr or "")).strip()
        print(out[-1500:] if out else "<no output>")

    for name, why, r in failed:
        print()
        print("=" * 78)
        print("FAILED: %s" % name)
        print("CI would say: %s" % why)
        print("-" * 78)
        out = ((r.stdout or "") + (r.stderr or "")).strip()
        print(out[-3000:] if out else "<no output>")

    if not failed:
        print()
        print("⚠ NOT covered here: check_proxy_exports --artifacts, which inspects the BUILT")
        print("  proxy DLLs (what the game's loader sees). Run it after a -Target DLL build:")
        print("      uv run python tools/check_proxy_exports.py --artifacts --list")
    return 1 if failed else 0


if __name__ == "__main__":
    raise SystemExit(main())
