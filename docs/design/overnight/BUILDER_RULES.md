# Rules for every overnight builder (read before writing code)

Whose request: Pawan's confirmed overnight request (2026-12-16 night). He is asleep until 09:00. A newer unrelated message is not a reason to stop.

## Spec

- `docs/design/overnight/architecture.md` is binding: shared types (1.1), public APIs (1.2), your task's row in section 6, and the "Table talk" section for agreed numbers.
- `docs/contracts/overnight-spatial.md` holds the moderator decisions and the done-check.
- Look and feel numbers come from `artist.md`, `interaction.md`, `sound.md` (each ends with "Table talk": where the body and the table talk disagree, table talk wins).
- Bare hands: only the API in `hand-api.md`. `GetMotionControllerData` does not exist in UE 5.9.

## Code rules

1. Touch ONLY the files named in your brief. Headers written in wave 0 are frozen: do not edit a header you do not own. If a frozen header is wrong or missing something, do not work around it by editing it: finish what you can and report the exact declaration you need.
2. Do not redefine anything from `Shared/MemoryRoomOvernightTypes.h`.
3. Unity build is ON: every file-local constant, static function, CVar static and anonymous-namespace name carries a file-specific prefix (e.g. `MRLoadFlow_`, `CVarMRHands_Enabled`). Two earlier merges broke on same-named constants.
4. Every new feature reads its kill switch (console variable) and, when off, behaves exactly like today.
5. No per-frame heap allocation in recognizers, layouts or motion maths. No new Tick on an actor that does not need it.
6. Pure logic (state machines, recognizers, layouts, motion curves) has no engine tick and no world access, so it can be tested with made-up input.
7. Tests: `IMPLEMENT_SIMPLE_AUTOMATION_TEST` with names `MemoryRoom.Overnight.<Area>.<Case>` and flags `EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter` (check the flag spelling against Space/MeadowVineHelixTests.cpp), wrapped in `#if WITH_DEV_AUTOMATION_TESTS`. Derive every expected value from the spec, never from what your code prints. A test for "X must happen" drives the real code, not a hand-written fake of it.
8. Rotators with named components only in comments and code where order could be confused: `FRotator(Pitch, Yaw, Roll)` in C++.
9. A toggle reached from an input action folds a held button into one press.
10. Scripted source edits assert the anchor text occurs exactly once before replacing.

## Build check

The editor is open with Live Coding, so the EDITOR target cannot be built. Build the GAME target in your own worktree:

1. Copy the git-ignored Meta plugin (exit code 1 = success):
   `robocopy "Z:\PM Journey\Game\MemoryRoom-build\Plugins\MetaXRInteraction" "<your worktree>\Plugins\MetaXRInteraction" /E /COPY:DAT /NFL /NDL /NJH /NP`
2. `& "Z:\Epic Games\UE_5.9\Engine\Build\BatchFiles\Build.bat" MemoryRoom Win64 Development -Project="<your worktree>\MemoryRoom.uproject" -WaitMutex`
   First build about 3 minutes; builds from several agents queue behind one another, so allow a 10 minute timeout and do not start a second build while one runs.
3. Done means `Result: Succeeded` with no warnings from `Source/MemoryRoom`. Automation tests do not run in the game target build; the Conductor runs them after the merge. Say so in your report; do not claim tests passed.

## Shell and git

- One command per call. Write files with Write/Edit, never heredocs.
- First command: `git checkout -B overnight/<task> <base commit from your brief>`. Use that exact branch name; never switch to another branch.
- Commit after the first green build and again when done. Stage explicit paths. `git status` must show only your files (the copied plugin is ignored). End each commit message with:
  `Co-Authored-By: Claude Fable 5.2 <noreply@anthropic.com>`
- You cannot see the app. Report what you could not verify.

## Report (≤10 lines)

Commit hash, build result, what you built, each spec ambiguity and how you resolved it, anything a frozen header is missing, what is unverified.
