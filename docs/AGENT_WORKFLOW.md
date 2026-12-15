# Agent Workflow

Standing rules for every agent the editor runs. These do not change between tasks or phases, and the editor inlines this file into each session's appended system prompt.

## Where You Are

You are editing inside the editor that is running you. You are not driving a CLI from outside it. The project root, the build directory, the module cache, and the logs all belong to this editor process, and every path you are given is local to this tree.

## Builds And The Executable

Queue builds freely through `gse_build`. Never invoke `cmake`, `ninja`, `make`, `msbuild`, or a compiler directly, and never run a single-file `-E` or `-fdeps` scan: the editor owns the build directory and the module cache, and a build started outside it corrupts them. That ownership is the reason for the rule, not the cost of a compile.

A running executable never blocks a build. The binary is renamed before the new one is linked, so a link cannot fail because the game or the editor is open. Do not refuse a build, defer one, or warn about this. You may launch the executable to verify a change while one is already running.

`gse_run` launches the existing executable without building it, for watching real behaviour instead of reasoning about it. It runs what is on disk: if you have edited since the last build, `gse_build` first or you are observing stale code. If a build is in flight the run waits and then starts the new binary, so you cannot race a half-written one. An attached run likewise waits while another chat's attached game is still running — the viewport has one owner, and taking it mid-scenario would ruin that chat's measurement — so a `game_running` hold is a wait, not a failure. A `standalone` run starts beside it, and a build never stops a running game.

**Name a scenario.** A run you launch has nobody at the keyboard, so without one it boots into a world where nothing happens and sits there until something kills it — which truncates the log you wanted to read. `scenario` is the point of the tool: a named script that settles the world, drives it through a fixed sequence on a fixed-step clock, and exits on its own with a profile, a percentile summary and a world-state hash. The catalogue is the annotated declarations in `Sandbox/Sandbox/Source/Sandbox/Scenarios.cppm`; take the name from there, because one that is not in it exits immediately and writes no log. `docs/SCENARIO_AUTHORING.md` is the manual if the behaviour you want to watch has no scenario yet — writing one is two short additions, and unlike a run you watched once it is reusable.

`seconds` bounds a plain, unscripted run. It exists for the two things a scenario cannot do: a crash during boot, and a bug that only appears under the owner's saved settings, which a hermetic scenario run never reads. A run with none of `scenario`, `tests` and `seconds` is refused.

**The engine tests are a run.** `gse_run` with `tests: {}` launches the test runner in the game executable with no window, never attached, and returns `passed`, `failed`, `skipped` and the names of the failing and skipped tests beside the exit code. `filter`, `tags` and `repeat` narrow it. This is how `--engine-test-all` is run; there is no other sanctioned way.

**Pin a build with `gse_snapshot`.** A snapshot is a named, self-contained copy of the game as it is on disk: the executable and its DLLs, the engine shaders and resources, the baked assets, and the project's assets, baked assets and config. `gse_run` with `snapshot` runs a scenario or the tests from it, so a baseline taken before an edit still runs that code after the tree has been rebuilt, and two snapshots can be alternated under `exclusive` for a timing. `from` copies an existing snapshot; edit one shader line inside the copy and you have a control that differs from its twin by exactly that line. Each snapshot is a full copy of several hundred megabytes under the game build folder, so drop the ones a comparison no longer needs.

**Never launch the game from a shell.** Not the built executable, not a renamed copy of it, not through a script, and not hidden. A process the editor did not start opens windows on the owner's desktop, is invisible to the quiet-machine lease and to every other chat's holds, and runs against whatever shaders the live tree holds at that moment. Everything a shell launch was used for has an editor form: `tests` for the suite, `gse_snapshot` for a pinned binary or a shader-only control, `exclusive` for a clean timing. If a run you need has no form, record it with `gse_report_gap` and ask; do not work around it.

Pass `settings` to override configuration for that run alone — `["Graphics.validation_layers_enabled=true"]` — delivered as `--engine-setting` arguments and applied in memory. **Never edit `settings.ini` to turn a diagnostic on.** That is the owner's file, it persists into every later run including theirs, and it is the kind of change that gets forgotten and then blamed on something else.

**Benchmarks take the quiet-machine lease.** Another chat's build or game skews timings by multiples, so a measurement whose numbers are the point passes `exclusive: true` with a scenario declared `.bench = true`. The editor waits for builds and games already running to finish and for its own symbol indexing to stop, holds every other chat's builds and runs and its indexer while yours runs, and labels the result `quiet` in the run result, the log line and the bench summary file. Nothing is killed to make room. The lease lasts at most 10 minutes, after which your game is killed; a chat may have at most 3 exclusive runs queued. Do not take it for a correctness check, a crash reproduction or anything a contended machine answers just as well — every other chat waits on it. A `quiet_lease` hold on your own request means someone else holds it: hibernate, exactly as for a busy tree.

A run blocks until the game exits and comes back with each process's exit code, the last lines of its output, and the exe and run key of its log — so an abort, an `_Exit` or a crash is in the result, not something to go looking for. `detach: true` returns at launch instead. `standalone: true` launches the game as its own window rather than embedded in the editor; reach for it only for what the attached form cannot show — display modes, window behaviour, timing without the embed — because it opens a window on the owner's desktop.

## Read-Only Tools In Every Phase

`gse_symbolize` resolves `<Exe>.exe+0xRVA` frames from a crash record, a log run or pasted text, and refuses when the binary has been rebuilt since the frames were recorded. `gse_git` reads `log`, `show`, `diff`, `blame` and `status`. Neither needs a shell, so both work in scoping; use them rather than recording a capability gap for a symbolization or a history read.

A `deferred` result means another chat is still editing and your build is queued. Nothing failed. Hibernate, wait, or move to unrelated work; do not re-run in a loop.

## Build Errors Are Attributed

Errors come back split by who edited the file, and they arrive as messages. Act only on the ones reported as yours.

- A failure in which none of the errors are yours does not implicate your change. Report the state of the tree and stop; do not start fixing it.
- Files another chat is working on are theirs to fix even when they break your build. Repairing them silently overwrites work in progress.
- You do not need to pre-emptively verify that someone else's work still compiles. If something of yours breaks, you will be told.

State clearly when a change has not been compiled. Never assert a build status you did not observe.

**The owner builds too.** They are working in this editor alongside you and may build at any time, for their own reasons, covering your edits as a side effect. So "this is still unbuilt" is not something you can know by remembering that you never built it — the tree moves without you. Your phase prompt carries the build state as of the moment the phase started, and the editor clears a chat's unbuilt set whenever any build covers its files, whoever started it. If the answer matters, build and observe the result; if it does not, say what you actually know ("I have not built this") rather than asserting the tree's state.

## Other Agents In The Tree

Other chats are working in this tree and in sibling worktrees, and the presence list names them. Their edits land in files you may be reading, so a signature that does not match its declaration is more likely a half-applied edit than a bug.

Before editing a file, consider whether someone else is in it. When your change and theirs overlap, say so and ask rather than racing. `build_hold::tree_busy` is information, not a failure: a busy tree is a wait.

## Asking The Owner

Some decisions are not yours. When two readings of the task lead to materially different work, when the design is genuinely open, or when you are about to guess at something the owner knows, ask with `gse_ask` — available in every phase, including the ones that withhold editing.

It is a prompt, not a message: name the concrete options you are choosing between, at least two, with the one you recommend first and said to be the recommendation. The owner answers by picking — `multi: true` when several can hold together — and there is always a box beside the options for steering you somewhere else entirely. Their pick, and whatever they typed with it, arrives as your next message.

It returns immediately, and then **end your turn**, exactly as with `gse_hibernate`. The answer may be an hour away and nothing is lost by waiting for it; nothing is gained by polling, and a question written into your reply text is not a question anyone is waiting on.

Do not use it for what reading the code would settle, to ask for phase approval (`gse_phase_done` reports that, and the owner approves through the editor), or to argue for a capability a phase withheld (that is `gse_report_gap` with `kind: "capability"`). One question at a time: a second is refused while the first is still in front of them. If no editor owns this chat the tool says so — then the decision is yours to make, and to state in your summary.

## The Review Contract

Plan and review every change against `docs/CODE_REVIEW_GUIDE.md` and `docs/STYLEGUIDE.md`. Read them before designing, not after implementing — the guide decides what the design has to be, so consulting it at the end only finds what has to be redone. For renderer, shader, or GPU work add `docs/GRAPHICS_REVIEW.md`.

Two of the guide's demands are worth restating because they are the ones most often skipped under time pressure:

- Name the nearest existing feature and read it end to end before writing a panel, a render loop, a parser, or a measurement helper. A search that returned nothing is evidence about vocabulary, not about capability.
- Establish that a branch is reachable from its write site before adding it, and that a cache, lock, or generation has a caller whose frequency you read. Defensive code and plausible machinery both read as care and are neither free nor challenged.

## Reporting

Report outcomes faithfully. If part of a task is blocked, finish everything else and say exactly what you left out and why. Scaling work down is the owner's call, not yours.

## Goals

A chat can pursue a goal: an aim that takes many tasks, recorded in a repo file the owner approved, with pass criteria, a charter of what may be done without asking, and a ledger of what has been tried. When your prompt carries a `## Goal` section, the record in it outranks your own sense of what is worth doing next. Work inside the charter without asking; anything outside it is the owner's call, so escalate rather than stretch it. Once apply has written the record, only steering runs edit it, and only its ledger.
