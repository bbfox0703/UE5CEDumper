# Archived verification-register units — closed 2026-12-29 (build 3831)

Units lifted **byte-identical** out of [`../verification-register.md`](../verification-register.md) on 2026-12-29, when
the maintainer asked for the documents to be tidied. The register went from **1,063,742 bytes / 12,940 lines** to
**997,185 bytes / 12,174 lines** (pointer blocks included); this file holds the **778 moved lines (68,380 bytes)** of
**8 sections**.

⛔ **Kept byte-identical on purpose — do not repair anything in here**, including the relative links, which were
written relative to `docs/` and are therefore wrong from this folder. [`README.md`](README.md) says how to read them.

**How these were selected.** The register's stricter rule of 2026-09-26
(`verification-register-closed-2026-09-26-build-3559.md` states it): a unit stays when its body records an unexercised
leg of its own acceptance, an unexplained observation, an unfiled lead or a standing warning found nowhere else, and no
`⬜` / `🟡` heading moves. One proposer and one adversarial verifier (workflow `wf_1a413b7b-d78`); the verifier sent back
three: `[CEXML-DROPDOWN-SELF-LINK]`, `[START-UNDOES-SHUTDOWN-2026-12-22]` and `[LAND-HANDOFF-GAPS-2026-12-22]`, each of
which records a case that was not reached live. Three units that stayed in 2026-09-26's pass moved this time, because
what held them had closed since: `[SOLIDEHOLD-2026-08-22]`, the `[AE4S2-BUSYBAR-2026-08-24]` batch and the container
geometry batch.

**What moved:** `[LW-SUBSYSTEM-COLLECTION]`, `[CEXML-COLLAPSE-FIELDS]`, `[REVIEW-ELEVEN-2026-12-24]`,
`[SOLIDEHOLD-2026-08-22]`, `[AF25-OPCODE-2026-08-22]`, the Proxy Deploy batch (`[AE4S2-BUSYBAR-2026-08-24]`,
`[AE4-TIMING-2026-08-24]`, `[ORPHANBUSYMSG-2026-08-24]`), the container geometry batch (`[MG2-CONTAINER-2026-08-23]`,
`[U1-ELEMSIZE-2026-11-17]`, `[U2-CPN-2026-11-18]`) and `[CONTAINERCAP-LIVE-2026-08-24]` with `[CAPREFRESH-2026-08-24]`.

-----

### ✅ A subsystem reached through its collection; a CE chain from GWorld (build 3792) — all seven closed 2026-12-12 `[LW-SUBSYSTEM-COLLECTION]`

Built in build 3792; unit-tested on synthetic owners only (edel_target_test EDGE.SUBSYS (a)-(q), k1-k9;
dll_helpers_test `Test_SubsystemMapSlotsMatch`; C# `SubsystemCollectionHopTests`). The DLL side and the UI side are
named in each step. On PUKEY GODDESS SHOT TRICK, in the drinking contest:

1. ✅ **CLOSED 2026-12-12** (PUKEY GODDESS SHOT TRICK, DLL and AOT UI 3792 through the dxgi proxy, in the drinking contest; rigs `live_s_locate.py` / `live_s_drinker.py` / `live_s_chain.py` / `live_s_guess.py` over the pipe, the UI and Cheat Engine 64-bit SSE4-AVX2 by computer use). `find_path_from_gworld` answered one step, World -> `(SubsystemCollection).Value` +0x9F0 element 38, `MapProperty`, inner `ClassProperty → ObjectProperty`, no `via_handle`; the UI's Locate breadcrumbs were `LV_Sandbox_MainGame > (SubsystemCollection) > [38].Value > ...`. *Was:* **Locate `BCS_MainGameSubsystem`.** DLL: `find_path_from_gworld` answers World -> `(SubsystemCollection).Value`
   element 38 (or wherever it sits), `MapProperty`, no `via_handle`; walk-0.log carries the `owners=N subsystems=M`
   line. UI: the breadcrumbs end `(SubsystemCollection)` -> `[N].Value`.
2. ✅ **CLOSED 2026-12-12** (same run). Locate of the bartender's DrinkerStatus, then Copy CE XML: view-0.log `CEXML export ... BC=GWorld(P,0x0) > (SubsystemCollection)(C,0x9F0) > [38].Value(P,0x398) > Bartender(P,0xB8) > DrinkerStatus(P,0x340)`, `AOB=True`, no re-root line. Pasted into Cheat Engine: the GWorld AOB record resolved the World, the chain record resolved 0x7FEDD353E600 (the component Live Walker shows), and AlcoholCurrent (124) / AlcoholMax (12C) read 6 / 72, the bartender's values on screen. The same chain followed by hand from the GWorld static read 6/72 and the player's 2/31. *Was:* **Copy CE XML on one of its fields.** The chain is nested +9F0 -> +N*0x18+8 -> +field with no re-root line in
   view-0.log; Cheat Engine shows the same values Live Walker does (e.g. a `DrinkDeck` glass's `Alcohol`).
3. ✅ **CLOSED 2026-12-12** (same run). OwningGameInstance (+0x228) -> `(SubsystemCollection).Value` +0x108 element 7 (+0xB0), no handle. *Was:* **Locate `BCS_PlayerProgressSubsystem`.** Expect OwningGameInstance -> `(SubsystemCollection)` element 7 (+108,
   +B0). A handle path that wins at equal depth is input for `[LOCATE-PREFER-RAW-PATH]`, not a failure of this row.
4. ✅ **CLOSED 2026-12-12** (same run). Every hop is raw: World +0x9F0 [38] -> MainGame.Bartender (+0xB8) -> DrinkerStatus (+0x340), and the player through MainGame.Player (+0xB0); before this build every path to either went through `OnUpdatedAlcohol`. *Was:* **Locate the bartender.** The path goes through a collection; record whether the hops after the subsystem are raw.
5. ✅ **CLOSED 2026-12-12** (same run). `walk_instance` of the World: +0x9F0 size 0x50 `(SubsystemCollection)` `synthetic: true`, `map_count` 41, 41 elements; with `fill_gaps` the guessed rows are +0x9E8 (the collection's vtable) and +0xA40 on, none inside 0x9F0..0xA40. In the UI the row reads `{Map: 41, ...}`; `[]` listed the elements, [38] drilled into `BCS_MainGameSubsystem`, and Back and Refresh on the container crumb showed the elements (view-0.log `NAV←Back ... BC=... > (SubsystemCollection)(C,0x9F0)`). *Was:* **Live Walker on the World.** `walk_instance` carries a field `(SubsystemCollection)` at +0x9F0 with
   `"synthetic": true` and 41 elements; the grid shows it. Drill an element; Back and Refresh on the container crumb
   show the elements, not the World grid. With Guess? on, no guessed row covers 0x9F0..0xA40.
6. ✅ **CLOSED 2026-12-12** (the game closed and reopened, pid 39316 -> 36312). MainGame stayed element 38 and PlayerProgress element 7, as in the session before this build's first run: three sessions, the same index, so `[LW-SUBSYSTEM-INDEX-GUARD]` is not opened for this game. Bookmark slot 1 (the bartender's DrinkerStatus through the map) re-resolved: `Bookmark re-resolved spine from live GWorld: 5 crumb(s)`, landing on the new component 0x7FEDD4726600. Cheat Engine kept the step-2 table, re-attached to the new process with its scripts re-run: the chain resolved the new World and component and read 6 / 72 again. *Was:* **Restart the game.** A bookmark of a subsystem field re-resolves (not "stale"); record MainGame's and
   PlayerProgress's indices after the restart. If they moved, open `[LW-SUBSYSTEM-INDEX-GUARD]` for the CE table
   (step 2's chain bakes the index); the bookmark follows the class either way.
7. ✅ **CLOSED 2026-12-12** on three Shipping fixtures, each run twice in a fresh process: once with DLL 3792 and once with a control DLL built from the pre-S sources (62b25339's `dll/src`, 3,904,000 bytes, otherwise the same tree), injected by `inject.py`, rig `live_s_fixture.py` (every element of the World's and the GameInstance's collection Located, then the named classes). **Engine subsystems:** UE 4.27 (`UE427_3rdPerson`) World+0x6E0 5 of 5 and GI+0xF0 1 of 1; UE 5.4 (`DumperTest`) World+0x840 19 of 19 and GI+0x108 1 of 1; UE 5.8 (`DumperTest58`) World+0x9F0 27 of 27 and GI+0x108 2 of 2 -- every one a single collection step at its own element (GI ones after `OwningGameInstance`), no refusal, no wrong offset. The control DLL shows no synthetic row and leaves the fixture's own subsystem `not_reachable`. **Plain actors and components are unchanged:** the pawn, PlayerCameraManager, PlayerState, HUD and WorldSettings paths and the `ok_via_level` StaticMeshActors are identical step for step under both DLLs on all three engines; the pawn's own CharacterMovement / mesh components are `ok` under both, and the archetype copies `not_reachable` under both. **One path changed, for the better:** the actor each fixture's subsystem spawns and holds (`DumperTestActor_0`, `DumperTest58Actor_0`) was `ok_via_level` (the level fallback, no chain) and is now `(SubsystemCollection)[n] > SpawnedActor+0x38`, two raw steps. *Was:* **Negative control, DumperTest Shipping (UE 4.27 and one 5.x).** Locate a plain actor or component: the path
   and step shapes are as before. Locate an engine subsystem: a collection step, or a logged refusal; never a wrong
   offset.

### ✅ Small objects collapsed into rows (build 3805) — `[CEXML-COLLAPSE-FIELDS]` — **CLOSED 2026-12-22**

✅ CLOSED 2026-12-22 `[CEXML-LISTS-LIVE-2026-12-22]`, by the same method at `89d88b81`; an array of three pointers to
objects of an int, an FString and an enum, exported in folders and with "Fields at most" at 3.

1. ✅ **The rows read what the folder reads.** All 9 values are the same both ways, the three strings among them.
   *Was:* a pointer to an object with two to eight simple fields, an FString among them if there is one, Drill Depth 1,
   copied with the option off, then on; each `Pointer ▸ Field` row shows the value its folder's row shows.
2. ✅ **An enum keeps its names.** All three items' enum rows show the right name. *Was:* an array of pointers whose
   objects have an enum, copied the same way; the first and the second item's enum rows both show names.

### ✅ The review fixes in Cheat Engine (build 3826) — `[REVIEW-ELEVEN-2026-12-24]`

✅ CLOSED 2026-12-26 `[REVIEW-ELEVEN-2026-12-24]`, build 3826 (`dist\`, AOT), Cheat Engine 7.7 with the AOBMaker
plugin, one CE session for all five. Game A is DumperTest Shipping (UE 5.4), game B the PathShape copy of DumperTest51
Shipping (UE 5.1) with `version.dll` as its proxy; one of them running at a time. Every script came from the UI's own
buttons or from `dist\`; the state was read from the game over the pipe and from CE's Lua. Not covered: a commercial
game, and Development builds.

1. ✅ **Text parameters.** `PlayerController.ServerChangeName`, read back from `PlayerState.PlayerNamePrivate`. The form:
   `2C 6E 66 8A 00 00`, Num 3. Copy AA Script with `測試二𠮷`: Num 6, the last character as its surrogate pair
   `42 D8 B7 DF`; helper 1.7, no message. *Was:* Copy AA Script, and the pushed invoke form, for a function that takes a
   string; enter `測試`. Pass: the game has the two characters (read the property, or the function's log).
2. ✅ **The init record during a proxy's start.** The state it looks for (`initState` 1) lasts about 0.5 s in a proxy: its
   start-up only starts the pipe. With that thread frozen in its delay, the generated record and the table's each said
   the start-up is still running, unticked, and owned nothing; let go, the pipe came up and the UI connected and stayed
   connected. The scan asked for later is another state (2, serving): held half-way, the generated record said "already
   loaded and serving" and unticked, and the UI connected and scanned. *Was:* a fixture with a proxy, started a moment
   ago; tick the record while it scans. Pass: a message that it is still scanning, the record unticks, and the UI
   connects and stays connected.
3. ✅ **The init record and another game.** Both records, each ticked in A; A closed, B opened from CE's process list with
   *Keep the address list* Yes and *Do you want them disabled* No, so the record was still ticked. Unticked: B's pipe
   stayed up and answered, and the ownership flag was cleared, which shows the disable block ran. Control: with the
   recorded process set to B's, the same disable block took B's pipe down, both times. *Was:* tick it in one process,
   attach Cheat Engine to another that has a proxy, untick it. Pass: the second one's pipe stays up.
4. ✅ **The trainer.** With all three ticked: `MOVE_Flying`, `bCanBeDamaged` false. Setup unticked first: `MOVE_Walking`,
   true, both timers gone. WASD, then Numpad, then Numpad unticked: `MOVE_Walking`. Control: with the restores cut out of
   the records in CE, both sequences left the pawn in `MOVE_Flying`, and the first one undamageable. *Was:* tick Setup,
   God Mode and Fly, untick Setup first. Pass: the pawn walks again and can be damaged. Then Fly (WASD), Fly (Numpad),
   untick. Pass: it walks.
5. ✅ **Structure Dissect.** Game A's window: 126 rows, `InstanceComponents` at 0x268. Game B's: a structure of its own,
   125 rows, `InstanceComponents` at 0x260, as B's own class walk has it; 32 rows of the same name sit elsewhere than in A.
   Control: a window opened by the name alone selected A's. *Was:* createInteractive for `/Script/Engine.Actor` in two
   games in one session. Pass: the window shows the second game's structure the second time.

### ✅ M1–M5 steps 2 / 4 / 5 PASS 2026-08-22 `[SOLIDEHOLD-2026-08-22]` — the 256 badge, the release, and the anti-zombie control

DumperTest (`dist` v1.0.0.3314), CE 7.7 attached alongside. Fixture found by measurement, not guess:
`ActorComponent::bIsEditorOnly` (BoolProperty, +0x8B, **+221 inheritors**) as the over-cap class and
`Actor::bIsEditorOnlyActor` (+0x5B) as the under-cap control — 519 component instances in the pool
against 58 actors, so one class crosses 256 and the other cannot.

**Step 4 — the cap badge, with its own control on screen at the same time:**

```
Forced fields:  [Clear all]
✕ ActorComponent · bIsEditorOnly      (256 held)  ⚠ capped
✕ Actor          · bIsEditorOnlyActor  (58 held)
```

Both rows visible together is the point — the badge is not merely present, it is **absent where it
should be**.

⚠ **The status line's clause could NOT be read on screen** — see `[FORCESTATUSCLIP-2026-08-22]`
below. The `⚠ capped` badge and that clause are both driven by `r.Truncated`, so the information
reaches the user, but the sentence the row names does not.

**Step 5 — release, verified as a CROSSOVER rather than a re-read:**

| row | before release | after releasing only the ActorComponent row |
|---|---|---|
| `ActorComponent::bIsEditorOnly` | `true` | **`false`** — restored |
| `Actor::bIsEditorOnlyActor` | `false` → `true` (held) | **still `true`** — untouched |

Both previews come from a fresh Property Search, i.e. a live re-read down a different path than the
one that wrote them. ⭐ The two rows **swapping in opposite directions in one refresh** is what rules
out a global stale-cache artefact: a re-read bug cannot flip one row down and hold the other up.

**Step 2 — hold survives a disconnect, AND is still writing.** The row is explicit that the listing
alone is not a pass ("殭屍 job 會照樣列出來但已經停止 re-assert"), so the witness is a **drift test
run from CE while the UI was disconnected**, on a real instance (`ChaosDebugDrawActor`
@ `0x1565475F240`, +0x5B):

```
UI DISCONNECTED
  before          = 0x23
  wrote 0      -> = 0x00
  +1.5s           = 0x02     <- the worker put ITS bit back
  +3.0s           = 0x02
```

⭐ Three things fall out of one measurement: the worker is alive with no UI attached; the mask is
`0x02`; and **only that bit came back** — `0x01` and `0x20` stayed clear, so Solide re-asserts its
own field and not the byte around it. Reconnecting then showed the strip still listing
`✕ Actor · bIsEditorOnlyActor (58 held)`, read back from the DLL by `get_forced_fields` over a
brand-new connection.

**And the negative control for that detector**, run immediately after releasing the hold:

```
AFTER RELEASE
  byte now        = 0x00      <- best-effort base restore put it back to false
  wrote 0, +2.0s  = 0x00      <- NOT re-asserted; the hold really stopped
  restored to     = 0x23
```

Same probe, same address, opposite answer. Without it, "0x02 came back" is only evidence that
*something* writes there.


> ### ⭐ MOVED HERE FROM THE 繁中 CHECKLIST 2026-08-24 — arm (a) re-scoped, and it is NOT human-only
>
> The 繁中 file's *M1–M5 步驟 1* section was deleted 2026-08-24 because arm (b) is closed exactly as
> written and arm (a) fails that file's one rule: **a row belongs there only if Auto + Computer Use
> cannot finish it.**
>
> ⚠ **But arm (a) is not the arm that closed.** `[SEETHRU-ARMS-AB-2026-08-23]` ran
> `tools/verify/seethrough_arm_a.py`, which tests *"moving RESTORES a hidden actor"*. The 繁中 arm (a)
> was *"close the game **while** moving"* — a different question, and still open.
>
> ▶ **It needs one rig that concatenates two that already work**: the movement loop
> (`seethrough_arm_a.py:97-99`, `teleport_relative` over the same pipe connection that owns the
> See-through session) and the posted close (`seethrough_arm_b.py:147-148`). No person required.
> Recorded here rather than dropped with the section.
>
> ✅ **CLOSED 2026-11-20** `[LIVEPASS-2026-11-20]` with exactly that concatenation (a scratch rig, DumperTest
> **Development**, UE 504, 25,264 objects, DLL 3776 injected, no UI): `seethrough_set enable=true` → `active`,
> `hidden_count` 1; then `teleport_relative(60, horizontal)` every 0.15 s on the SAME connection, and after 5 steps a
> posted **WM_CLOSE** to the game window while the steps kept coming (14 in all, until the pipe closed). The process
> exited **1.8 s** after the close with exit code **0x00000000** (not 0xC0000409); no new `DumperTest*.dmp` in
> `%LOCALAPPDATA%\CrashDumps`; the DLL's logs after the watermark hold **0** `tick threw` and **0** `[ERROR]`, and end
> on `PipeServer: Stop entry (process exit — skipping drain/joins, the OS reclaims this)`.
ℹ️ ✅ **Step 1 (See-through's four disable arms) is CLOSED 2026-08-23** — arms (c)+(d) passed
2026-08-22, arms **(a)** and **(b)** on 2026-08-23, see `[SEETHRU-ARMS-AB-2026-08-23]` below.
✅ **Step 3 (close the game with a Solide hold live) is CLOSED 2026-08-23
`[SOLIDEHOLD-STEP3-2026-08-23]`** — DumperTest dev / DLL 3337: `force_field(numeric, 7777)` on
`DumperTestHolder::HolderValue` reported **held=80** with **8/8** sampled instances actually
reading 7777 (so the hold was demonstrably re-asserting, not merely registered), then a posted
`WM_CLOSE` exited the process in **1.5 s** with **0** `tick threw` / `[ERROR]` lines and **0**
crash dumps.
⚠ Same rule as arm (b): a `taskkill /F` does not test this — the DLL's shutdown path never runs.

⭐⭐ **M1–M5 is now complete: steps 1, 2, 3, 4 and 5 all closed.**

### ✅ AF25 (AC15/AE27/AF25 step 3) PASSES 2026-08-22 `[AF25-OPCODE-2026-08-22]` — teleport opcode still 8, now from the shared constant

Three halves, and the live one was already done earlier today:

1. **The script runs.** The MB3 batch (`[MB3-CT-2026-08-22]`) ticked real `.CT` teleport records
   through CE — `Save marker 1`, `TP facing direction`, `Recall marker 1` — with the pawn's pose as
   the witness (900 → 1000 → back to 900.000/1110.000/92.013 exactly). That is step 3's "實際跑一次".
2. **The content is byte-pinned.** `TeleportScriptGeneratorTests` asserts the emitted literal
   `writeInteger(mb + 0x00, 8)` — plus the per-action op — for Save / Recall / RecallLast / BugIt /
   BugItGo / GetPov / GetPose / ClearAll.
3. **The opcode comes from the shared constant**: `CeMailboxLayout.CmdTeleport = 8`, used at all
   three emit sites in `TeleportScriptGenerator` (the per-generator `private const int CmdTeleport`
   copies are gone).

⭐ **I suspected an unguarded hand-copy and the measurement refuted it.** `check_mailbox_contract.py`
only verifies `CeMailboxLayout.ContractVersion`, so on reading it looked as though a drifted C#
opcode would pass everything. Negative control — set `CmdTeleport = 9` while the DLL still says 8:

| | result |
|---|---|
| `check_mailbox_contract.py` | **CHECK OK** — it does not compare opcode values |
| the test suite | **6 failures**, all in `TeleportScriptGeneratorTests` |

Restored byte-exact. So both directions are covered, just by different mechanisms: a **C#-side**
drift is caught by the tests, and a **DLL-side** change moves the contract surface hash (`Cmd` is in
`CONTRACT_ENUMS`) and forces a bump. ⚠ Worth writing down because the natural conclusion from
reading the gate alone is the opposite one.

ℹ️ Steps 1 (Proxy Deploy: Steam scan vs drive scan must find identical games) and 2 (Game Class
Filter → Package column) are still open. ⭐ Step 1 needs **no game** — it is a UI-only row sitting in
the 第 2 步 bucket, so it can be run in any session that has the UI up.


### ✅ ALL SIX STEPS CLOSED (step 2 on 2026-08-24 `[AE4S2-BUSYBAR-2026-08-24]`; steps 3 + 4 on 2026-08-20 / 2026-08-24; step 4's gate arm is pinned offline, see below) — AE4–AE7: the Proxy Deploy panel, two buttons at once

*No game needed — just the UI and a folder with a couple of detected games. See dev-log build 3038.
Every step is a click sequence; the unit tests cover the logic, not what the panel looks like doing it.*

1. **Two operations no longer overlap.** Scan for games, tick a couple, press **Deploy** and then
   immediately **Remove**. The second must refuse with a line naming what is running
   (*"Busy: Deploy is running…"*) — not the old *"Wait for scan to finish"* when no scan is running,
   and not both operations writing over the same `Binaries` folder.
2. **The busy indicator finally appears for them.** The panel's progress bar is bound to
   `IsScanning`, which Deploy / Remove / Refresh / Update All never set — so they used to look like
   nothing was happening. Confirm the bar now runs during each of the four.
3. **⚠ REGRESSION — the three scans still work and still cancel.** Scan Steam, Scan drives (+ its
   Cancel button), Find leftovers (+ its Cancel). The gate took over `IsScanning` from all three, and
   `IsScanningDrives` / `IsScanningOrphans` still drive the two Cancel buttons independently — a
   ghost Cancel on the wrong card is the failure to watch for (it is what B45 fixed originally).
4. **⚠ REGRESSION — leftover removal is unaffected.** Find leftovers → tick one → Delete. It uses
   `IsRemovingOrphans`, which the gate now also tests; confirm a delete still blocks a scan and vice
   versa.
5. **The proxy-type radios.** Click through version → dinput8 → dxgi quickly. The grid's Status /
   Installed Version columns must end up showing the type the radio shows. Before this they could
   settle on a type nobody selected, with nothing to re-run it.
6. **The drive-selection reset.** Switch source to **Scan drives**, and while the drive list is
   loading switch back to Steam and to Drives again. Tick some drives. They must stay ticked — a
   second load used to `Clear()` the list and silently drop the selection.

> ### 🟡 4-of-6 CLOSED 2026-08-17 `[AE4-UI-2026-08-17]` — UI driven with computer-use, no game
>
> Build **1.0.0.3262** (the AOT `dist` binary), app `Disconnected` throughout. **Two steps are
> recorded NOT TESTED with a measured reason, not waved through.**
>
> | step | verdict | evidence |
> |---|---|---|
> | 1 | ✅ **PASS, via a stated substitution** | Deploy-then-Undeploy **cannot** be made to overlap here: a single 2.8 MB copy finishes faster than one input event, measured twice (`Deployed: 1 success, 0 failed` then `Removed: 1 success, 0 failed` — both ran). The **shared** gate was then exercised with a long first operation: with `Scan drives` running, pressing `Deploy` produced **`Busy: Scan drives is running — wait for it to finish`** — a line that *names what is running*, and not the old wrong *"Wait for scan to finish"*. Designed to risk nothing: **no rows were ticked**, so neither outcome could write a file |
> | 2 | ✅ **CLOSED 2026-08-24 `[AE4S2-BUSYBAR-2026-08-24]` — by a CI test, because the visual step is structurally unobservable** | Bar confirmed by eye during **Scan Steam** (`Checking deploy status...`), **Scan drives** and **Find leftovers**. The last is the one that counts: it runs on `IsScanningOrphans`, *not* `IsScanning`, so the bar is demonstrably no longer bound to `IsScanning` alone.<br>**The other four were re-attempted 2026-08-24 with a REAL workload and are still not observable**: Update All was run against **9 genuinely stale proxies** (~26 MB of copies, `Updated: 9, up-to-date: 2, failed: 0`, independently confirmed on disk — the earlier attempt may have been a no-op loop, this one was not) and it *still* finished inside one screenshot round-trip. So "photograph the bar" is not a procedure that can pass for Deploy / Undeploy / Refresh / Update All on this machine, and no amount of retrying changes that.<br>⭐ **What closed it instead — and the defect found on the way.** The chain is command → `TryBeginExclusive` → `IsScanning = true` (`ProxyDeployViewModel.cs:166`) → bar `IsVisible`/`IsIndeterminate` (`ProxyDeployPanel.axaml:238-239`), and `EveryLongOperation_HoldsTheGate_NotJustTheScans` was supposed to pin the middle link for all four. **It did not**: its mid-flight assertion was guarded by `if (!running.IsCompleted)`, and against the default harness Refresh and UpdateAll *complete synchronously* (`Ready()` deploys no proxy, so Update All hits `!File.Exists(targetDll)` and `continue`s past `DeployAsync` — the only awaited call). The guard was therefore false and the assertion **skipped**, leaving only `Assert.False(IsScanning)` afterwards, which a build that never sets the flag also passes. **The two commands AE5 was about were the two its own regression test silently exempted.**<br>Fixed by making each case reach an await inside the gate (`Ready(deployed: true)` for UpdateAll, `ParkRefreshes` for Refresh) and asserting unconditionally.<br>⚠ **Negative control, and it demonstrates the old test's blindness rather than asserting it.** With `IsScanning = true` commented out of `TryBeginExclusive`, on one identical broken build: **new shape 4 of 4 FAIL** (all at the `Assert.True(vm.IsScanning)` line) while the **old shape passes 2 of 2** — Refresh and UpdateAll both green on a build with no flag at all. Both temporaries reverted; product file byte-identical to HEAD, 11/11 green |
> | 3 | ✅ **PASS on 2 of 3 cancels** | Scan Steam runs; **Scan drives runs AND cancels** with an explicit `Scan cancelled` status. Find leftovers runs, its `Cancel` appears on the **correct card** and clears correctly — but the scan finished before the click **twice** (14 s then <3 s), so the orphan cancel itself is **NOT tested**. ⚠ The B45 failure was checked in **both** directions: no ghost `Cancel` ever appeared on the other card |
> | 4 | ✅ **PASS 2026-08-20 `[AE4S4-ORPHAN-2026-08-20]`** | Staged the synthetic leftover with `tools/verify/stage_synth.py create` — `ZZSynthOrphan\ZZOrphan\Binaries\Win64
ersion.dll`, our proxy with **no exe beside it**. **Find leftovers** → `Found 1 leftover proxy DLL(s) — nothing removed yet`; ticking the row enabled **`Delete checked (1)`** and the row spelled out the plan (`Recycle version.dll, then remove up to 4 folder(s) if it leaves empty, stopping below ZZSynthOrphan`). The confirm dialog listed the four folders **leaf→root, each only if left empty**, and named the boundary `Not touched: …\steamapps\common`. Result: **`Cleaned 1 of 1 leftover(s) — 1 file(s) recycled, 4 folder(s) removed`**.<br>**Verified independently of the panel's own report** (working-lessons §1.4): `ZZSynthOrphan` is gone from disk, `…\steamapps\common` still exists, and the file is genuinely in the bin and recoverable — exactly **2,882,560 bytes** at `D:\$Recycle.Bin\S-1-5-…\$RGOIP98.dll`.<br>⭐ **The negative control is the strongest part**: the sibling tree `ZZSynthProxyTest`, which holds our `dxgi.dll` **beside a real `-Shipping.exe`**, was left completely untouched (both files still present). So the scanner distinguished a true leftover from a proxy that belongs to a game, rather than deleting every proxy it found.<br>⚠ **The mutual-exclusion half of this step was NOT demonstrated** — "a delete blocks a scan and vice versa". The delete completes faster than one input event, the same measured reason step 1 could not be made to overlap. |
> | 5 | ✅ **PASS, both directions** | version→dinput8→**dxgi** clicked quickly: header becomes `Source: dxgi.dll v1.0.0.3262`, the nine `version.dll` titles flip to `DeployedOtherType` with the Version column **cleared**, and **Elliot flips to `DeployedCurrent` 1.0.0.3262** — because its real proxy *is* dxgi. Clicking back to `version.dll` flips both sets symmetrically. So Status **and** Installed Version follow the radio, with a positive and a negative case in one view |
> | 6 | ✅ **PASS** | D: ticked → Source toggled Steam→Scan Drives to force a **second** load of the drive list → D: **still ticked** |
>
> **State left as found, verified independently of the panel's own report** (working-lessons §1.4):
> TQ2 was the deploy target and its `Binaries\Win64` was re-listed from Python afterwards — no
> `version.dll` / `dxgi.dll` / `dinput8.dll` / `winmm.dll` present. `Force Overwrite` and the Source
> radio were both returned to their original values.
>
> **§3a re-confirmed by a second, independent route.** The panel reports `Found 16 UE game(s)` —
> exactly the 16 titles an offline enumeration found — and every deployed proxy reads **1.0.0.3262**:
> nine `version.dll` (ES2, DQ7R, DQ I&II, EVERSPACE, Lushfoil, Manor Lords, OCTOPATH, SEED, Geri) plus
> **Elliot** on `dxgi.dll · confirmed working`. Ten, matching §3a exactly.
>
> ⚠ **NEW, and §3a's inventory does not cover it: an ELEVENTH deployed proxy, and it is STALE.**
> A drive scan surfaces `D:\UE_Analyze_data\Game archive\Satisfactory\UE5.6.1\…` as
> **`DeployedOutdated 1.0.0.2498`**. It is in the reference-build corpus rather than a game, which is
> why the game-only inventory missed it. Two consequences: §3a should say *eleven*, and this row is a
> ready-made **`DeployedOutdated` fixture** — the only one on the machine — for exercising `Update All`
> (AE4 step 2) against something that actually needs updating.
>
> *Incidental lead, not filed as a finding:* launching a **second** instance of the UI writes an
> unhandled exception into `crash.log` — `System.InvalidOperationException: Cannot perform requested
> operation because the Dispatcher shut down` at `ClassicDesktopStyleApplicationLifetime.StartCore` —
> instead of exiting quietly. The first instance is unaffected and keeps running. Worth a look because
> `crash.log` is documented as *the* AOT startup diagnostic, and a benign duplicate launch pollutes it.
>
> ### ✅ STEP 3's ORPHAN CANCEL + STEP 4's MUTUAL EXCLUSION CLOSED 2026-08-24 `[AE4-TIMING-2026-08-24]` — the two "finished before the click" gaps, closed by a bigger fixture
>
> Both gaps had the **same** cause, recorded twice in the table above: *"the scan finished before the
> click **twice** (14 s then <3 s)"* and *"the delete completes faster than one input event"*. Neither
> is a property of the feature — both are a property of the **fixture being one tree**.
>
> ⭐ **600 leftover trees, staged in 1.7 s and costing ~0 disk.** `ae20_orphans.py create --count 600
> --link` hardlinks every proxy to a single staging copy: `st_nlink = 601` on the staged file, so all
> 600 entries share one set of extents — **2.9 MB instead of 1.7 GB**, which is what makes a count
> this large practical at all. ⚠ The links are made from a copy staged *under the Steam library*,
> **never from `dist\proxy\version.dll`** — a hardlink is not subordinate to its "original", every
> link is equal, and the Recycle Bin will move any of them; linking from the repo would put the
> shipped proxy one fixture-delete away. Verified after the run: `dist\proxy\version.dll` intact at
> `nlink = 1`.
>
> **Step 3 — the orphan scan's Cancel, on the correct card.** With 600 trees the scan lasts ~7 s, so
> the button is reachable:
>
> ```
> mid-scan:  Checking 140 folder(s) — 110 leftover(s) found      <- live progress
>            "Find leftovers" greyed; a Cancel appears ON THE LEFTOVER CARD
> after:     Scan cancelled
> ```
> * the Cancel is on the **leftover card**, not a ghost on the drive card ✅ (the B45 failure)
> * ⭐ **Two witnesses, and the second is the load-bearing one.** A completed scan always logs
>   `Orphan scan: N candidate folder(s) examined, M leftover(s) found` — present at **10:36:47**
>   (`640 examined, 600 found`) for the run that finished. The cancelled run logs only
>   `Found 2 Steam library folder(s)` and **no completion line at all**. So the scan demonstrably did
>   not run to the end, independently of the status text that claims it was cancelled.
>
> **Step 4 — "a delete blocks a scan and vice versa", both directions.**
>
> | direction | how | result |
> |---|---|---|
> | **a scan blocks a delete** | Find leftovers → tick 4 → **Scan Steam** → immediately **Delete checked (4)** | refused: `Wait for the current operation to finish`; the scan completed normally (`Found 19 UE game(s)`) and nothing was deleted |
> | **a delete blocks a scan** | tick 4 → Delete → confirm → immediately **Scan Steam** | **no scan started** — the log across the whole delete window (10:41:05.8 → 10:41:06.03) contains no scan-start line, only the delete's own per-row re-plan; the delete finished cleanly (`Cleaned 4 of 4 leftover(s) — 4 file(s) recycled, 16 folder(s) removed`) |
>
> ⚠ **What the second row does NOT show is the refusal TEXT.** `LastOperationResult` is overwritten by
> the delete's own summary ~300 ms later, and a 4-row delete cannot be made to outlast one screenshot
> round-trip (there is no select-all on the leftover card, so ticking 40+ rows is not reachable by
> clicking). The **blocking** is what step 4 asserts and it is measured; the message on that path is
> established from source, not from the screen, and is written up as the finding below.
>
> #### ✅ FIXED 2026-08-24 — `[ORPHANBUSYMSG-2026-08-24]` (LOW) — the leftover delete sat OUTSIDE the busy-naming scheme, in both directions
>
> **Fixed the same day it was found.** `DeleteSelectedOrphansAsync` now reports through
> `BusyMessage()` and takes `TryBeginExclusive("Delete leftovers")`, so **eight** commands share the
> gate where seven did. The scope is taken **after** the confirmation, not at the top of the method
> — holding it across the modal would make the panel report itself busy while the dialog is open,
> which `TheConfirmDialog_IsNotTheGate_AndThatIsDeliberate` explicitly pins against. That placement
> also shuts a window the pre-check alone left open: something invoked *while the dialog was up*
> used to find the delete setting `IsRemovingOrphans` unconditionally on the way out.
>
> ⚠⚠ **The fix shape below is quoted as found and its ⚠ caveat is WRONG — do not follow it.** It
> says `IsRemovingOrphans` is load-bearing because "the leftover card's Cancel binds to it". It does
> not. That Cancel binds to `IsScanningOrphans`, and the comment at `ProxyDeployPanel.axaml:152`
> says so in as many words: *"NOT to the shared IsScanning and NOT to IsRemovingOrphans"* — the very
> line the caveat cites. **Nothing in any `.axaml` binds `IsRemovingOrphans` at all** (`grep -rn
> IsRemovingOrphans ui/UE5DumpUI/Views/` returns only that comment). The flag was kept anyway, for
> the real reasons: it is half of `IsBusy` and the orphan tests assert on it. Working-lessons §2.4,
> exactly — re-derive the PREMISE, not just the location.
>
> ⭐ **A third half of the defect went unreported and is also fixed: the delete showed NO busy bar
> at all.** Blast radius checked rather than assumed — inside this panel `IsScanning` is bound only
> by the progress bar (`ProxyDeployPanel.axaml:238`) and read at `:576` to skip the drive-list
> auto-load. So the one visible change is that a leftover delete finally renders the bar.
>
> ⚠ **The existing tests could not have caught the naming half, and one of them PINNED the defect.**
> `AScan_IsRefused_WhileAnOrphanDeleteIsRunning` asserted only `Contains("Busy")` — which the
> `?? "another operation"` fallback also satisfies, so it was green on the broken wording.
> `AnOrphanDelete_IsRefused_WhileAScanIsRunning` asserted the generic
> `"Wait for the current operation"` **verbatim**, i.e. it asserted the defect. Both now assert the
> holder's own label and `DoesNotContain("another operation")`.
>
> **Two independent negative controls, each isolating one half:**
>
> | control | armed by | result |
> |---|---|---|
> | NC-A | top message → back to the generic string | **only** `AnOrphanDelete_IsRefused_WhileAScanIsRunning` fails |
> | NC-B | `TryBeginExclusive` removed, hand-rolled shape restored | **only** `AScan_IsRefused_WhileAnOrphanDeleteIsRunning` fails |
>
> Both reverted; **4,712 UI tests green, 0 failed**.
>
> <details><summary>the original finding, as recorded</summary>
>
> `TryBeginExclusive(what)` ([ProxyDeployViewModel.cs:162](../ui/UE5DumpUI/ViewModels/ProxyDeployViewModel.cs))
> does three things: tests `IsScanning || IsRemovingOrphans`, sets **`_busyWith = what`**, sets
> `IsScanning = true`. **Seven** commands use it and report through
> `BusyMessage()` → `Busy: {_busyWith} is running — wait for it to finish`.
>
> `DeleteSelectedOrphansAsync` ([:956](../ui/UE5DumpUI/ViewModels/ProxyDeployViewModel.cs)) does not.
> It hand-rolls the same predicate and then:
>
> ⚠ **The line reference above is current (re-derived 2026-09-06); the finding it supports is not.**
> The code at that site now carries `[ORPHANBUSYMSG-2026-08-24]` and a comment saying the message
> *used to* be the generic one this paragraph complains about. Read the block as history — the
> link is accurate about WHERE, and the prose is superseded about WHAT.
>
> * reports **`"Wait for the current operation to finish"`** — a generic line that names nothing, and
>   almost exactly the wording step 1 says the fix exists to replace (*"not the old 'Wait for scan to
>   finish'"*). **Measured on screen**, above;
> * never sets `_busyWith`, so while a delete is running the other seven fall through
>   `BusyMessage()`'s own `?? "another operation"` fallback — **`Busy: another operation is running`**.
>
> ⭐ So the leftover delete is the one operation in the panel that is unnamed **as the blocker and as
> the blocked**. The exclusion itself is correct in both directions — this is wording only, hence LOW.
>
> **Fix shape** (not applied — this session verifies): give the delete the same scope as everything
> else — `using var busy = TryBeginExclusive("Delete leftovers"); if (busy is null) { LastOperationResult
> = BusyMessage(); return; }` — and let `BusyScope.Dispose` clear it, instead of the hand-rolled
> `IsRemovingOrphans = true` in the `try`. ⚠ **`IsRemovingOrphans` is separately load-bearing** — the
> leftover card's Cancel binds to it (`ProxyDeployPanel.axaml:152-158`, deliberately *not* to the
> shared `IsScanning`), so it must keep being set, not be replaced by the scope.
>
> </details>
>
> ℹ️ The `Seven commands` count above was right when written and is now **eight** — derive it with
> `grep -c 'TryBeginExclusive("' ui/UE5DumpUI/ViewModels/ProxyDeployViewModel.cs`, never quote it.

> ### 🟡 STEPS 2 AND 3 CLOSED 2026-08-19 — by the maintainer, on their own machine
>
> The maintainer worked the 繁中 checklist from a NAS copy and ticked its rows **2, 3, 5 and 6**
> (that file's rows are 1:1 with the six numbered steps above). Two of those four were already closed
> here; the other two are exactly the two this block had recorded as **not** settled, and they are the
> reason this row moves from 4-of-6 to 5-of-6:
>
> | step | was | now | what changed |
> |---|---|---|---|
> | 2 | 🟡 PARTIAL — the bar was only observable on the three *scans*; Deploy / Remove / Refresh / Update All each finished inside one screenshot round-trip | ✅ | a human watching the panel live is not bound by the round-trip that blocked the automated pass — this is the measurement the machine could not take |
> | 3 | ✅ on **2 of 3** cancels — Find leftovers finished before the click, twice | ✅ **3 of 3** | the orphan-scan Cancel was finally caught mid-scan |
>
> Steps 5 and 6 were ticked too and were already ✅ above; the ticks corroborate, they do not add.
> **Step 1 was NOT ticked** and does not need to be — it is ✅ above via the stated substitution
> (a long first operation exercising the shared gate).
>
> ⚠ **What remains is step 4, and only half of it.** The *removal* half is closed (see
> "AE4 step 4 — removal half CLOSED" above: 1 file recycled, 4 folders removed, recoverable from the
> Recycle Bin). What is still unproven is the **`IsRemovingOrphans` gate arm** — that an in-flight
> delete refuses a scan and vice versa. The maintainer did not tick step 4, which is consistent:
> forcing that overlap needs a delete slow enough to click through, and nothing on this machine is.
>
> ⚠ **Evidence class, stated plainly:** these two ticks are the maintainer's own observation. No log
> line, screenshot or file hash from that run reached this repo, and nothing here was re-observed to
> confirm them. They are recorded as reported.

### ✅ Container geometry on a real game (build 2830) — MG2 CLOSED 2026-08-23, U1 and U2 CLOSED 2026-11-18

> **MG2 closed in full 2026-08-23** — step 1 + the TSet halves `[MG2-CONTAINER-2026-08-23]`, and the
> UDataTable half once `[DTROWMAP-2026-08-23]` / `[DTTEXT-2026-08-23]` were fixed. **Only U2 is left**,
> and it is D_ENVIRONMENT: `WITH_CASE_PRESERVING_NAME` needs a title that ships with it, and DumperTest
> cannot fake it — the flag is an `#ifndef` in `NameTypes.h:30`, overridable in principle, but this
> machine's UE 5.4 is an INSTALLED BINARY engine (`Engine/Build/InstalledBuild.txt` present) so a game
> module compiled with a 16-byte FName would ABI-mismatch the precompiled Core.
>
> ℹ️ **Two later facts, moved here when the 繁中 checklist that held the first was deleted
> (2026-11-17).** (1) U2's step 1 passed 2026-09-07 with no game: `WITH_CASE_PRESERVING_NAME` defaults
> to `WITH_EDITORONLY_DATA`, so the injected UE 5.4 editor is a CPN process --
> `DetectCasePreservingName: votes standard=0, CPN=20 (tested 20 objects)`, `get_offsets:
> case_preserving=true, probe_ran=true, uobject_outer=40 (0x28)`. That editor resolved no names then
> (`Name sanity: 0/10`), so step 2 (Live Walker on an actor's `Tags`) stayed open. (2) `[VND583-07]`
> (todo.md, 2026-09-24) later found a CPN host that resolves names -- the UE 4.27 editor running a
> project with `-game` -- and measured `sizeof(FName) = 12` and `TArray<FName>` `Tags` / `Layers` at
> stride 12 there. Whether that discharges step 2 is for the next pass over this register to decide.
> ✅ **Decided 2026-11-18:** step 2 was run on the UE 5.4 editor with `-game`, which now resolves names, and passed
> with the element values read back (`[U2-CPN-2026-11-18]` below); U1's degraded branch closed the night before
> (`[U1-ELEMSIZE-2026-11-17]`). Nothing in this section is open.

*Closed here already: **MG1 · MG3 · A2 · U1 · V1** (two sittings below — the DLL half 2026-08-14, the
UI half 2026-08-18). **Still open: three.** **MG2**'s rows-equal-count half (the count half passed;
the rows half is undecidable while the drill-down caps — `[CONTAINERCAP-2026-08-18]`), the
**`TSet<FName>` / `TSet<UObject*>` / `UDataTable` no-regression** check (DumperTest ships none of the
three, so it needs a real game), and **U2** (needs a `CasePreservingName: YES` title — twelve
confirmed non-CPN, zero CPN, so the absence is itself the signal and this stays LOW).*

> ### ⬜ 2026-08-14 — the UI half (build 2830) is NOT yet verified in-game
>
> The ✅ table below is **correct and narrower than it looks**: it verifies that the *DLL* reads map
> elements at the right stride. Audit #5 segment **U1/V2** then found the same formula in **three C#
> copies that `5ef4c2b` did not update**, so the key→value *text* in the grid was right (the DLL read
> it) while every map element **address the UI computed itself** was short by 4+ bytes past index 0.
> Alongside it, **U1/V1** (the audit's only surviving HIGH) had map rows publishing the element base —
> the **key** — as the address the inline editor writes to.
>
> **Fixed in build 2830**: the DLL now publishes `map_stride` / `set_stride`, `Core/ContainerGeometry.cs`
> is the single client-side consumer, all three mirrors are deleted, and a map row's type/address/size
> all describe the value. Unit-verified with a negative control (reverting the fix turns 5 tests red,
> including the seam test).
>
> **What still needs a live process** — the DLL half already has witnesses below; this is the **UI**
> half, which no headless pipe check can see because it is client-side arithmetic:
>
> | Check | On a `TMap<AActor*,float>`-shaped field (8-aligned key, 4-byte value) | Expect |
> |---|---|---|
> | Address column | drill into the map, read element **[1]**'s Address | `MapDataAddr + 24 + 8`, **not** `+20`, and **not** the element base |
> | Inline edit | edit element [1]'s value, then Refresh | the **value** changes; the key text is unchanged |
> | CE record | "+CE" on element [1] | CE shows the value, and freezing it does not corrupt the key |
>
> `DumperTest`'s `Map_I64ToI32` / `Map_StrToInt` already exercise the DLL side; the UI check wants a
> map whose pair alignment is 8 and whose pair size is NOT already a multiple of 8, since that is the
> only shape where the old and new strides differ.

> ### ✅ FIVE OF SIX VERIFIED IN-GAME 2026-08-14 — DumperTest, UE 5.4 Development package
>
> Driven **entirely headlessly**: launch the packaged sample → `scripts/inject-ue.ps1 -ProcessId` →
> a ~10-line PowerShell `NamedPipeClientStream` issuing `find_instances` + `walk_instance`. No UI.
> This is repeatable in one command; the witnesses were added to the sample the same day
> (commit `58ddf76`) precisely because none of the pre-existing containers could discriminate.
>
> | Fix | Verdict | Evidence from the live walk |
> |---|---|---|
> | **MG1** | ✅ | `Map_I64ToI32` all three elements correct (`600000000001..3` → `6001..3`). A stride of 20 makes elements 1–2 read from the previous element's tail; they are exact, so the stride is 24. |
> | **MG1** (2nd witness) | ✅ | `Map_StrToInt` `map_value_offset=16`, values `6101/6102/6103`. Different arithmetic from MG1's first witness, so one wrong assumption cannot satisfy both. |
> | **MG3** | ✅ | `Map_IntToVec3f` reports **`map_value_offset: 4`**. The old size guess yields **8**. This is `Ubel::GetStructAlignment` reading `MinAlignment=4` off a live `UScriptStruct`. Raw hex `00C8C145 00D0C145 00D8C145` decodes to 6201.0/6202.0/6203.0 — all three floats at the right offsets. |
> | **MG2** | ✅ | `Set_Big` `set_count=199` (200 added, 1 removed). Before the fix `NumFreeIndices` always read 0, so this reported **200**. |
> | **A2** | ✅ | `Set_Big` returns 199 elements with **9005 absent** and 9000 / 9004 / 9006 / 9199 all present. 9005 is index 5, i.e. its bit lives in the inline words the `TBitArray` froze when it spilled at 128 — the defect would still list it. |
> | **U2** | ⬜ | **No known vehicle.** See the box below — TQ2 is NOT CasePreservingName on the current build. |
>
> ### ⚠ 2026-08-14 — TQ2 is NOT CasePreservingName, contradicting `test-games.md`
>
> Injected into `TQ2-Win64-Shipping.exe` (PID 53412, Steam, save loaded) to verify U2.
> `get_offsets` returned **`case_preserving=false`**, and the DLL's own detection log is unambiguous:
>
> ```
> [DYNO] DetectCasePreservingName: votes standard=20, CPN=0 (tested 20 objects)
> [DYNO]   CasePreservingName: no
> [SUMMARY] DynOff: CPN=no FProp=yes TagFFV=yes Outer=+0x20 validated=yes
> [SCAN] FindAll: UE Version = 507 (tier=1, detected=yes, lowConfidence=no)
> [OARR] FUObjectItem size=24, object-ptr offset=+0x08 (UE5.7+ reordered item) — 200 named, 200 total, 0 bad
> ```
>
> A **20–0 sweep** is not a marginal or failed detection, and everything around it resolved cleanly
> (correct UE 5.7, correct reordered `FUObjectItem`, 200/200 named). So this is not the detector
> failing — this build genuinely has `WITH_CASE_PRESERVING_NAME` off.
>
> **`docs/test-games.md:13` says the opposite** ("CasePreservingName + DynOff. Stride 16."). One of
> two things is true and they need different responses: the game was **patched** since that row was
> written (then the row needs a date and a re-test note), or the row was **wrong from the start**
> (then every conclusion drawn from "TQ2 is our CPN title" needs re-checking — including the claim,
> made earlier today in commits `58ddf76` and `b281ca1`, that TQ2 is U2's verification vehicle).
> **Do not treat that row as evidence until this is settled.**
>
> **Solarpunk (UE5.7) — 2026-08-14: measurably NOT CasePreservingName.** A first sample 60 s after
> injection returned `case_preserving=false` with `probe_ran=false` — i.e. nothing, the probe had not
> run yet. **Re-queried later on the same still-running process: `case_preserving=false,
> validated=true, probe_ran=true`** — a real measurement. Solarpunk joins TQ2 as a confirmed non-CPN
> title. (The log is misleading here and that is filed as audit G7: its only `DynOff:` summary still
> says `validated=NO (DEFAULTS)` because it is never re-emitted after the later validation.)
>
> **Method note worth keeping:** the first sample was *real* but was not a *verdict*. `probe_ran` is
> the field that separates the two, and reading `case_preserving` without it produces a confident
> wrong answer in either direction.
>
> **U2 therefore has no known verification vehicle right now.** Three candidates are exhausted: TQ2
> is measurably not CPN, Solarpunk is indeterminate, and DumperTest cannot be (engine flag). Options:
> sweep other titles (`case_preserving` is one `get_offsets` call each, so this is cheap), or build UE
> from source with the flag on and repackage DumperTest. Until then U2 stands on the unit tests and
> code review only.
>
> **Sweep, title 3 of N — DQ7R is measurably NOT CPN `[DQ7R-PIPE-2026-08-17]`.** `get_offsets` on the
> live process returned **`case_preserving=false, probe_ran=true, validated=true`** — a verdict, not a
> sample, because `probe_ran` is set (the method note above). Population of confirmed non-CPN titles
> is now **TQ2 · Solarpunk · DQ7R**; still zero CPN titles found. Per the register's own priority
> rule, that growing absence is itself the signal and keeps U2 LOW.
>
> ### ⬜ Sweep completed to 9 titles 2026-08-17 `[SWEEP-2026-08-17]` — still ZERO CPN
>
> Six more titles, each a launch + one `get_offsets`, every one with `probe_ran=true` so every one is
> a verdict rather than a sample:
>
> | title | UE | detected via | objects | `case_preserving` | `validated` | GObj / GNames / GWorld |
> |---|---|---|---|---|---|---|
> | DQ7R | 427 | **memory Tier 1** | 149,497 | false | true | `ES53_1` / `V8` / `TQ_1` |
> | DQ I&II HD-2D | 427 | **memory Tier 1** | 104,867 | false | true | `ES53_1` / `V8` / `TQ_1` |
> | EVERSPACE™ | 420 | PE | 191,363 | false | true | **`G42_4` / `CT3`** / `TQ_1` |
> | The Artisan of Glimmith | 427 | PE | 24,132 | false | true | `ES53_1` / `V8` / `TQ_1` |
> | Lushfoil Photography Sim | 506 | PE | 58,617 | false | true | `ES53_1` / `V8` / `TQ_1` |
> | Manor Lords | 505 | PE | 80,013 | false | true | `ES53_1` / `V8` / **`SP57_1`** |
> | SEED BATTLE DESTINY REMASTERED | 427 | PE | 26,113 | false | true | `ES53_1` / `V8` / `TQ_1` |
> | DragonSword Awakening *(injected)* | 504 | **cached, `rev=5`** | 72,604 | false | true | `ES53_1` / `V8` / `TQ_1` |
> | Star Trek Voyager *(injected)* | 506 | PE | 46,994 | false | true | **`V13`** / `V8` / `TQ_1` |
> | Light Maze *(injected)* | 500 | PE | 14,958 | false | true | **`V13`** / `V8` / `TQ_1` |
>
> The last three carry **no proxy**, so they were injected through the panel's own *Inject into
> running game…* — which also exercises that button on three unrelated titles.
>
> **U2: TWELVE confirmed non-CPN titles, zero CPN** (TQ2 · Solarpunk · DQ7R · DQ I&II · EVERSPACE ·
> Geri · Lushfoil · Manor Lords · SEED · DSA · STVoyager · Light Maze), spanning **UE 4.20 · 4.27 ·
> 5.0 · 5.4 · 5.5 · 5.6 · 5.7**. The population is no longer thin enough to call unrepresentative,
> and the register's own rule — *no environment to test on ⇒ LOW* — now rests on a real sample rather
> than an assumption.
>
> **G8/G9 step 2 corroborated again, on DSA:** `UE Version = 504 (cached, rev=5, detected=yes,
> lowConf=no) — skipped DetectVersion`. The rev stamp is written back and honoured on a second title.
>
> **G1/X3 gains ten more clean hosts and still no amber one.** Every title returned
> `validated=true` with **no `unmeasured` key at all**. Twelve titles, twelve negative controls: the
> partial-offset-failure branch is looking genuinely rare rather than merely unvisited, and screening
> for it stays a single `get_offsets` per title.
>
> ⭐ **A control for the `lowConfidence` rule fell out for free.** Five of these are `tier=1,
> lowConfidence=**no**` with `DetectPublisher: no thumbprint match`, against DQ7R / DQ I&II at
> `tier=1, lowConfidence=**yes**` under `SQUARE_ENIX`. Same tier, opposite flag, publisher the only
> difference — which is exactly what the source says drives it, now observed rather than only read.
>
> **G12 discovery value — four distinct pattern families across twelve titles:** EVERSPACE (UE 4.20) is the only title using `GOBJ_G42_4` + `GNAM_CT3`, and
> Manor Lords the only one on `GWLD_SP57_1`, and STVoyager + Light Maze the only two on `GOBJ_V13`.
> **All twelve resolved all three pointers; no failures.**
>
> ⛔ **OCTOPATH TRAVELER could not be swept at all** — its `version.dll` proxy never loads. ✅ **RESOLVED
> 2026-08-18: use the `winmm.dll` proxy** (`[OCTOPATH-G2T3-2026-08-18]`) — 180/180 exports forwarded,
> full clean scan, 273,956 objects. See the
> `[PROXYLOAD-2026-08-17]` finding; it needs a different flavour or direct injection.
>
> **Incidental — D1/U3 CONFIRMED LIVE as still broken (not yet fixed).** `Map_IntToVec3f` renders as
> `f:[6203.0000]`: one float, the **last** one. The raw hex holds all three correct values, so the
> loss is in `InterpretValue`'s 8-byte "vtable preamble" skip — 12-byte struct − 8 = one float. U3
> moves from inferred to observed.

The remaining unchecked boxes below are superseded by the table above except where noted; U2 and the
`TSet`/`UDataTable` no-regression check still stand.

> ### ✅ THE UI HALF RAN 2026-08-18 — DumperTest Development, dist 3262, CE attached
>
> Every address below was checked against an **independent read of the process's own bytes**
> (`tools/verify/read_mem.py`), never against another number the UI computed — the map's data pointer
> comes from the `TMap` property's first 8 bytes, so the expected value cannot be derived from the
> observed one (working-lessons §1.10a).
>
> | row | verdict | evidence |
> |---|---|---|
> | **MG1** | ✅ | `Map_I64ToI32` property @`0x1F144477D88` → data ptr **`0x1F16D348980`** (ArrayNum 3, ArrayMax 4). UI element[1] Address = **`0x1F16D3489A0`** = ptr + 24 + 8. The old stride-20 arithmetic gives `0x1F16D34899C`, which is *not* what is shown. Element offsets 0x0/0x18/0x30 = stride 24. |
> | **MG3** | ✅ | `Map_IntToVec3f` property @`0x1F144477E28` → data ptr **`0x1F172A9E3E0`**. UI element[0] Address = **`0x1F172A9E3E4` = ptr + 4**, not +8. The 12 bytes there decode as **(6201.0, 6202.0, 6203.0)** — matching the row's `{X=6201, Y=6202, Z=…}`. This is the `MinAlignment` read. |
> | **U1 / V1** | ✅ | The two consumers of the element address both aim at the **value**. In-place edit of element[1] → status `Written: [1] 600000000002 = 7777`; memory at the element base then reads `02 70 C9 B2 8B 00 00 00 | 61 1E 00 00` — key **600000000002 intact**, value **7777** written at +8. `+CE` pushed `1F16D3489A0 / 4 Bytes / 7777` — the value address and the value's width, not the int64 key. |
> | **V1** (freeze control) | ✅ | Ticking that CE record and changing it to **1234** wrote `D2 04 00 00` at +8 while the key stayed `02 70 C9 B2 8B 00 00 00` across repeated freeze writes. The pre-fix bug wrote the user's 4 bytes over the key. |
> | **MG2** | 🟡 PARTIAL | `Set_Big` sparse array: **ArrayNum = 200**, UI header **`{Set: 199}`** — so `NumFreeIndices` is being subtracted and the count is no longer inflated. ⚠ The *rows-equal-count* half is **not decidable here** — see the cap finding below. |
> | **A2** | ✅ | This is the real A2 predicate and `Set_Big` satisfies it exactly. 200 slots > the 128 inline `TBitArray` bits, so the allocation **has spilled to the heap**; the freed slot is at **index 5**, i.e. inside the window the stale inline words used to cover. The walker shows `[4] 9004 → [6] 9006` — **[5] is absent**, and memory confirms slot 5 holds `FF FF FF FF FF FF FF FF 2D 00 00 00`, the sparse-array free-list links, not an element. Pre-fix this read as allocated and rendered a dead element. |
> | **TSet / UDataTable no-regression** | ⬜ **NOT TESTED — do not record as passing** | `TSet<int32>` (`Set_Int`, `Set_Big`) and `TSet<FStruct>` (`Set_Struct`) resolve, but the row asks for **`TSet<FName>` / `TSet<UObject*>` and a `UDataTable`**, and DumperTest ships **none of the three** (`Set_` filter returns exactly 3 matches, all covered above). Needs a real game. |
> | **U2** | ⬜ still open | needs a `CasePreservingName: YES` title; unchanged by this sitting. |

### ✅ CONTAINERCAP steps 1-3 CLOSED 2026-08-24 `[CONTAINERCAP-LIVE-2026-08-24]` — all three disclosures, on the AOT build

`dist/UE5DumpUI.exe` **v1.0.0.3338, the 54.7 MiB Native-AOT binary** (sha256 `1d510af3…`), DumperTest
Shipping (UE504, 24,478 objects), DLL 3338. Live Walker → `DumperTestActor0` → `Set_Big`
(`SetProperty {Set: 199, IntProperty}` @ `0x558`).

| step | what was done | result |
|---|---|---|
| **1** | drill into `Set_Big` at the default cap | breadcrumb `SetBig {Set: 199, IntProperty} ⚠ showing 128 of 199`; header `Set<IntProperty> Set_Big ⚠ showing 128 of 199`; status `Showing the first 128 of 199 entries — raise the "Array Limit" slider in the toolbar and re-open this container to read more.` ✅ all three |
| **2** | `Set_Int` (3 entries) as the clean control | breadcrumb `SetInt {Set: 3, IntProperty}`, header `Set<IntProperty> Set_Int`, **no status line at all** — every disclosure empty on the non-truncated case ✅ |
| **3a** | Array Limit **128 → 64**, re-open | `⚠ showing 64 of 199` in breadcrumb, header and status — **the count tracks the slider** ✅ |
| **3b** | Array Limit **64 → 256** (≥ 199), re-open | **badge absent everywhere**, no status line, and the grid runs to `[199] = 9199` ✅ |

⭐ **Incidental confirmation of the A2/M2 fixture:** the element list goes `[4] → [6]` — index **5**
(value 9005) is the low index the sample removes after the `TBitArray` spills past its 128-bit inline
buffer. Its absence is the walker reading the **heap** copy rather than the inline words frozen at
spill time, which is the thing `Set_Big` was built to catch.

⚠ **The step-3 wording is only half-reachable on this fixture.** *"The shown count rises (e.g.
`showing 256 of N`)"* cannot be seen with N=199, because the slider is exponential — 128 → 256 jumps
straight past it. The substance of that clause (the shown count follows the cap) was measured in the
**other** direction instead, 128 → 64, which is the same claim and is reachable.

#### ✅ CLOSED 2026-11-20 `[CAPREFRESH-2026-08-24]` (LOW) — **Refresh** now updates all three truncation disclosures (it updated only ONE)

✅ **Measured fixed 2026-11-20** `[LIVEPASS-2026-11-20]` (AOT UI 3776, DumperTest Shipping, UE 504,
`DumperTestActor_0.Set_Big`, 199 entries). The fix came with `dbb989b2` `[WALK-REFRESH-SCALAR-SHRINK]` ("a Refresh
inside a container view shows and says what the drill would"), extended by `[LW-EMPTIED-CONTAINER-REFRESH]`: Refresh
now rewrites the current crumb's label and the status line from the same reading as the header. Both sequences of the
table below, re-run:

| sequence | breadcrumb | header | status line |
|---|---|---|---|
| drilled at 64, Array Limit raised to 256, **Refresh** | no badge | no badge | absent; rows run to `[199]` (value 9199) |
| at 256, lowered to 64, **Refresh** | `⚠ showing 64 of 199` | `⚠ showing 64 of 199` | `Showing the first 64 of 199 entries — raise the "Array Limit" slider …` |

The three agreed already when the slider moved, before Refresh, and Refresh kept them agreeing. The slider was left at
64, its value before the check.

*Was:* found while running step 3, by pressing **Refresh** instead of re-opening. Both directions measured
on the same container:

| sequence | breadcrumb | header | status line |
|---|---|---|---|
| navigate at 64, raise to 256, **Refresh** | **`⚠ showing 64 of 199`** (stale) | *(cleared)* | *(absent)* |
| navigate at 256, lower to 64, **Refresh** | **no badge** (stale) | `⚠ showing 64 of 199` | **absent** |

⭐ **The second row is the one that matters: the breadcrumb silently says the container is complete
while 135 of 199 entries are missing.** That is the exact defect `[CONTAINERCAP-2026-08-18]` was
written to remove — *"nothing distinguished a complete 128-entry set from the first 128 of 199"* —
reintroduced through the Refresh path.

**Mechanism, and it is systematic rather than a one-off** (`LiveWalkerViewModel.cs`, every
`ContainerTruncation` call site mapped to its method):

```
NavigateToArrayContainerAsync   BadgeSuffix(crumb) + StatusLine    <- runs ONCE, at navigation
NavigateToMapContainer          BadgeSuffix(crumb) + StatusLine
NavigateToSetContainer          BadgeSuffix(crumb) + StatusLine
NavigateToDataTableContainer    BadgeSuffix(crumb) + StatusLine
PopulateArrayContainerFields    BadgeSuffix(header) only           <- runs on navigation AND Refresh
PopulateMapContainerFields      BadgeSuffix(header) only
PopulateSetContainerFields      BadgeSuffix(header) only
PopulateDataTableRowFields      BadgeSuffix(header) only
```

The crumb label is **baked into the `BreadcrumbItem` at push time** and the status line is written
only from the `Navigate*` path, so a re-populate cannot move either. **No `Populate*` method calls
`StatusLine` at all.** Array, Map, Set and DataTable all share the shape.

**Fix shape** (not applied — this session verifies): move the badge + status computation into the
`Populate*` methods, or have Refresh update the *current* crumb's `Label` from the same helper the
header uses. The pure helper already exists (`ContainerTruncation`), so both disclosures can be
derived from one call rather than computed on two paths — which is audit #4's root cause verbatim,
*the report and the reality are computed by different code paths*.

**Severity LOW**: the header — the most prominent of the three — is always correct, and the user has
to change the Array Limit *and* press Refresh rather than re-open to reach it. It is filed because
the row's own acceptance treats all three disclosures as load-bearing ("Breadcrumb **AND** header …
**and** a status line"), and because the under-reporting direction is the one the original defect was
about.
- ✅ **`TArray<FName>` / `TMap<FName,V>` on a CasePreservingName game (U2) — CLOSED 2026-11-18 on 3733
  `[U2-CPN-2026-11-18]`.** Host: the UE 5.4 editor running the DumperTest project with `-game` (a CPN host, todo.md
  `[VND583-07]`; 39,328 objects, `DynOff: CPN=yes`, walk-0.log `DetectFNameSize: sizeof(FName) = 12, the ElementSize of
  64 of 64 NameProperty field(s)`). `tools/verify/u2_cpn_names_live.py` 9/9 (`out/register/u2_cpn.log`):
  `get_offsets` case_preserving true, probe ran; `Arr_Name` = NameA, NameBB, NameCCC at element size 12;
  `Map_NameToInt` = Alpha 111, Beta 222, Gamma 333 at `map_stride` 24; `Set_Name` = Alpha, Beta, Gamma, Delta at
  `set_stride` 20. Independent bytes (read_mem, 36 bytes at `array_data_addr`): three FNames of 12 bytes, ComparisonIndex
  1563687 / 1563690 / 1563693 at +0 / +12 / +24, Number 0, DisplayIndex beside each — an 8-byte walk would have read
  element 1 from element 0's DisplayIndex. The AOT UI's Live Walker drilled into `Arr_Name` showed `[0] NameA` +0x0,
  `[1] NameBB` +0xC, `[2] NameCCC` +0x18. *Was:* Needs a UE 5.5+/5.7 title where `Genau` logs
  `CasePreservingName: YES` (e.g. Titan Quest II). Expand any actor's `Tags`. Before the fix `InferScalarSize` forced the
  stride to 8 against the engine's real 16, so every element but the first was read from the middle of its predecessor.
- 🟡 **PARTIAL `[DUMPERTEST-LOG-2026-08-17]` — A `TMap`/`TSet` whose ELEMSIZE reads garbage no longer
  wedges the walk (U1).** The **passive half PASSES**: every `KeySz=`/`ValSz=` in the DumperTest
  `walk-0.log` is plausible (8/4, 4/4, 8/4, 16/4, 4/12) — nothing like `1073742336`.
  ⚠ **The degraded branch itself is NOT TESTED and must not be recorded as passing.**
  ✅ **The degraded branch CLOSED 2026-11-17 on 3732 `[U1-ELEMSIZE-2026-11-17]`** (DumperTest **Development**, the
  log folder the rig reads; `tools/verify/u1_map_elemsize.py` PASS, log `out/register/u1.log`): `Map_IntToVec3f`'s
  ValueProp ElementSize poked to `0x40000200` (read back); `walk_instance` answered promptly with `map_count=3` and no
  elements, and walk-0.log gained `Cannot read map elements for 'Map_IntToVec3f': count=3 ... KeySz=4 ValSz=0`. After
  the restore (read back) the map read its 3 elements again, 6201 / 6202 / 6203 by value. ⚠ The rig's first run said
  the warning was absent although it had fired: it sliced the DECODED log by byte marks, and walk-0.log carries
  multi-byte characters. It slices bytes since.

> ### ⛔ U1's PRESCRIBED PROBE CANNOT WORK 2026-08-23 `[U1-PROBE-2026-08-23]` — measured, and the reason is three layers of defence
>
> The row (and the A* classification) says: *"poke a bogus `ElementSize` into a live
> `FMapProperty`"* → expect `Cannot read map elements for '…'`. **Run on DumperTest / DLL 3337
> with `tools/verify/u1_map_elemsize.py`: the poke lands and nothing happens.**
>
> ```
> Map_NameToInt FMapProperty @ 0x2007F24C9A0
> pointer pairs whose ElementSizes are (8, 4): 1   ->  +0x70 KeyProp / ValueProp   (witnessed)
> before:  map_count=3 elements=3
> poke read-back: 0x40000200 (want 0x40000200)     <-- the write DID land
> with a bogus ElementSize: map_count=3 elements=3, oracle_warn=False
> after restore: map_count=3 elements=3
> ```
>
> ⭐ **The read-back is what makes this a finding instead of a defect report.** "The walker still
> worked" has two very different causes — it ignored the garbage, or **the write never landed** —
> and only a read-back separates them. Without it this rig would have filed a false defect.
>
> **Why it cannot work**, from `Ubel.cpp`'s `ResolveInnerSize` — **three** layers, in order:
> 1. `InferScalarSize(innerTn)` is **type-driven and first**. `IntProperty → 4`,
>    `NameProperty → 8` (`0x10` case-preserving), `ObjectProperty → 8`, … For a scalar value the
>    function **returns before `FPROPERTY_ELEMSIZE` is ever read**, so the poke is unobservable
>    *by design*.
> 2. Only if that yields 0 is the raw `ElementSize` read — and it is then passed through
>    **`ValidateArrayElemSize`**, so obvious garbage (`0x40000200`) is rejected rather than used.
> 3. If validation also fails and the type is `StructProperty`, the size is recovered from the
>    `UScriptStruct`'s `PropertiesSize`.
>
> ⇒ **A garbage ElementSize is defended three ways.** The degraded branch is guarded by
> `else if (fv.mapCount > 0 || sa.Data != 0)` ([Ubel.cpp:4713](../dll/src/Ubel.cpp)) and is
> reached only when the pair layout genuinely cannot be resolved.
>
> **What a future attempt must change** (do not repeat the above):
> * use a **StructProperty-valued** map — `Map_IntToVec3f` on `DumperTestActor` — so layer 1
>   returns 0 and the ElementSize is actually consulted;
> * poke a **plausible-but-wrong** size (e.g. 16 where 12 is right), not obvious garbage, so it
>   survives `ValidateArrayElemSize`;
> * and expect layer 3 to still recover the right size from the `UScriptStruct` — so reaching the
>   branch may require breaking the struct pointer too. **It is entirely possible this branch is
>   unreachable by data alone and needs a staged build**, which would move U1 out of "cheapest"
>   and into the staged tier.
>
> ℹ️ Reusable from this run regardless: the rig **witnesses** the ValueProp instead of assuming an
> offset. `get_offsets` does not publish `FSTRUCTPROP_STRUCT`, so it scans the FMapProperty for a
> pointer pair whose ElementSizes match what the field's *name* says they must be (FName=8,
> int32=4) and **refuses to run unless exactly one pair matches**. It found exactly one, at
> `+0x70`. Also: `fproperty_elemsize` is **52** at runtime here, not `Grimoire.h`'s `0x3C`
> default — read it from `get_offsets`. All five maps
  read cleanly (`Read 3/3 map entries … skipped 0 unallocated` on each), so
  `Cannot read map elements for '%s'` (`Ubel.cpp`, `Sein::Warn`) structurally cannot fire here — and
  this file already says the case is hard to force deliberately. The "no multi-second freeze" half is
  a UI-perceived claim and is likewise unmeasured from a log.
- ✅ **DONE `[DUMPERTEST-LOG-2026-08-17]` — `walk-0.log` `Stride=` values are correct.** Grepped
  `WALK:MapP` in `Logs\DumperTest\walk-0.log`; all five maps present with `ValOff=` and `Stride=`:

  | field | KeySz/ValSz | ValOff | Stride | the defect would have shown |
  |---|---|---|---|---|
  | `Map_I64ToI32` | 8 / 4 | 8 | **24** | 20 — the core MG1 witness |
  | `Map_StrToInt` | 16 / 4 | 16 | **32** | 28 — second witness, different arithmetic |
  | `Map_IntToVec3f` | 4 / 12 | **4** | 24 | value at +8; the only one wrong at element 0 (MG3) |
  | `Map_NameToInt` | 8 / 4 | 8 | 20 | unchanged by design |
  | `Map_IntToFloat` | 4 / 4 | 4 | 16 | unchanged by design |

  The two witnesses disagree in their arithmetic, so one wrong assumption cannot satisfy both, and
  `Map_IntToVec3f` exercises the `UScriptStruct::MinAlignment` read specifically. Log is from
  build `5ef4c2b` (1.0.0.2812) — the DLL-side commit for this fix, so it is in scope.
  **This is the log half only**; the UI-side arithmetic remains open in the rows above.

