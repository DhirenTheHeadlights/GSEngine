# Testing

The master record of what GSE verifies, how each check runs, and where the gaps are. Update the status table when a check is added, wired or retired. When a planned item lands, delete its plan text and keep only the row.

What the testing effort is converging on, with status per check, lives in the testing goal record, [Sandbox/docs/testing_program_goal.md](../Sandbox/docs/testing_program_goal.md). This file is what verifies today; that one is the goal.

## Status

| Tier | Check | Where | How it runs | Verdict | Automated |
|---|---|---|---|---|---|
| Compile | `static_assert` blocks | `Math/Units/Units.cppm:468`, `Ecs/SystemManifest.cppm`, `Graphics/AssetTypes.cppm`, `Ecs/SharedView.cppm`, `Json/Value.cppm`, `Syntax/Lexer.cppm` and others | every compile | compile error | yes |
| Compile | Lossy integer unit construction | `Math/Units/Quantity.cppm`, `internal::unit::operator()` | every compile | `static_assert`; names the remedy | yes |
| Compile | Push-constant layout portability | `GpuRecord/PipelineBuilder.cppm:261`, `shaders::push_constant_layout_is_portable` | every compile, per `push_constant<T>` | `static_assert`; names the remedy | yes |
| Compile | Binding-set membership | `GpuRecord/PipelineBuilder.cppm`, `gpu::is_binding_set` | every compile, per `bindings<Sets...>` | constraint failure: a set member that is not a `shaders::` binding wrapper; the wrappers are uint32-only, so the memcpy'd args block is flat by construction | yes |
| Compile | Semantic token contract | `Engine/Tools/TokenPlugin/SemanticContract.cpp`, `Engine/Tools/TokenPlugin/CheckSemanticContract.cmake` | custom command on `gse_tokens_plugin` | build error | yes, every build that calls `gse_token_plugin` |
| Runtime | Math contracts (`pre`, `contract_assert`) | `gse.math`: vec/mat indexing, inverse, asin/acos, sqrt, fmod, look_at, perspective, orthographic, SIMD spans, rect/circle | Debug and RelWithDebInfo; `ignore` in Release | `assert_fail` exits 3 | only when a run hits one |
| Runtime | `gse::assert` | everywhere | any run | logs `[Assertion Failure]`, exits 3 | only when a run hits one |
| Unit | Units, vector/matrix/quaternion math, binary archive, bitstream and packet sequencing, ring buffers and work stealing, settings merge-on-save, SDK feed ordering and round trip, command-line argument round trip, test report text | `Math/Tests/Units.cppm`, `Math/Tests/Math.cppm`, `Containers/Tests/Archive.cppm`, `Network/Tests/Net.cppm`, `Concurrency/Tests/Concurrency.cppm`, `Save/Tests/SaveRegistry.cppm`, `Sdk/Tests/Feed.cppm`, `Meta/Tests/Args.cppm`, `Test/Tests/Report.cppm` | `Sandbox.exe --engine-test-all`, `--engine-test-tags units,math,archive,net,concurrency,save_registry,feed,args,report`; from an agent chat, `gse_run` with `tests: {}` | non-zero exit, `[error]` lines under the `test` category; `gse_run` also returns the counts and the failing names | yes, `ci.yml` on push and pull request |
| Violation | Math `pre` / `contract_assert` reporting | `Math/Tests/Contracts.cppm` | the same run re-launches the exe with `--engine-test-only <name>` per test | passes only when the child exits 3 and its report names the predicate | runs in CI but reports skipped: the preset is Release, where contracts are `ignore` |
| Scenario | 61 annotated scenarios | `Sandbox/Source/Sandbox/Scenarios.cppm` | `Sandbox.exe --engine-bench-scenario <name>` | logs p50/p95/p99 and a world-state hash; exits 1 on any recorded failure | `pyramid_cpu` and `rollback_reference` in `ci.yml` |
| Scenario | Scenario expectations | `gse::scenario::context`, the `expect` family inherited from `test::check_sink`; first user is `expect_bodies_sane` in `Scenarios.cpp` | any scenario run | logs the failure at the frame it happens, and `bench: FAILED` with every reason at the end; exit 1 | yes, for the scenarios CI runs |
| Scenario | Perf baseline | `Runtime/Bench.cpp` `compare_against_baseline` | `--engine-bench-update-baseline`, then a normal run | logs `REGRESSED` and exits 1 | yes, wherever a `baseline.gsprof` exists beside the run |
| Gate | CPU/GPU parity + determinism | `Tools/parity_gate.py` | `python Tools/parity_gate.py [--backend both]` | exits 1 on a `require` failure | no |
| Gate | Stress invariants | `Tools/stress_battery.py` | manual, on state dumps | exits 1 on a jointed failure | no |
| Data | State dump scan/compare | `Startup/StateDumpTools.cpp` | `--scan-states`, `--compare-states-a/-b` | prints the divergence | no |
| Data | Divergence sweep | `Tools/divergence_sweep.py` | manual | report only | no |
| Tool | Semantic audit | `Editor/Source/Tools/SemanticAudit.cpp` | `SemanticAudit --db ... --plugin ...` | exits 1 on failure | no |
| Tool | Time report self-test | `Tools/TimeReport/time_report_check.py` | manual | exits 1 on failure | no |
| CI | GCC trunk toolchain | `.github/workflows/build-gcc-trunk.yml` | weekly | toolchain only, never builds the engine | yes |
| CI | Engine builds and the suite runs | `.github/workflows/ci.yml` | `push` on `main`/`dev`, every `pull_request`, or `workflow_dispatch` | build failure, a non-zero suite exit, or a non-zero scenario exit | yes |
| CI | Engine builds on `windows-latest` | `.github/workflows/release.yml` `build` job | `push` on tag `v*`, or `workflow_dispatch` | build failure | yes, but only on a release tag |
| CI | SDK image verify | `.github/workflows/release.yml:178` | the same job | non-zero exit; builds and runs the shipped consumer through `GSEEngineSdk.cmake`, so it catches an image staged without `gse.link`/`gse.modules` | yes, on a release tag |
| CI | Packed game scenario verify | `.github/workflows/release.yml:210` | `workflow_dispatch` with `verify_game=true` | non-zero exit | no; staged off because `render_stress` needs a window |

## Gaps

- **The unit tier covers `gse.math`, the binary archive, the network bitstream, the concurrent queues, settings merge-on-save and the SDK feed.** Everything else in the priority list below is unwritten.
- **The queue tests are soak tests, not proofs.** A publish-before-write or a lost steal is detected only if the interleaving happens to occur, which is why `ci.yml` runs them under `--engine-test-repeat 100`; passing once says less than passing a hundred times.
- **The violation tier has never run.** Contracts are `ignore` in Release, which is both the configuration the editor's build row produces and the preset `ci.yml` builds, so all eight report as skipped. They need a RelWithDebInfo run to mean anything, and a second CI configuration doubles runner cost for one tier.
- **Only two scenarios are gated in CI.** `pyramid_cpu` and `rollback_reference` are headless, so they need no window. Whether the rest of the headless set runs usefully on a hosted runner is untested, and the renderer ones cannot: see `release.yml`'s `verify_game`.
- **Rollback pairs are never compared.** For each `rollback_reference` / `rollback_replay` pair, a matching hash is the pass condition, but nothing checks it. This is priority A item 1.
- **Most math contracts still have no violation test.** `Contracts.cppm` covers eight predicates. `acos`, `orthographic`, `epsilon_equal_index`, `rotate`, the sixteen SIMD span contracts and `Circle.cppm` are untested. `rect_t`'s unconditionally-true `contract_assert` was deleted rather than tested.
- **Stale docs.** `SCENARIO_AUTHORING.md:143,208` says a tripped assert hangs. It now exits 3.

## Framework: `gse.test`

Built. `Engine/Engine/Source/Test/Test.cppm` plus `Runner.cpp`. It reuses what the engine already does: registration by reflection over annotated functions (the same shape as `gse.scenario` and the system manifest), argument parsing through `parse_args`, and failure reporting through `gse.log` under the `test` category. There are no macros and no DSL. A test is a plain function taking `test::context&` and returning `void`, declared in a `Tests/` folder beside the code it covers. The test name comes from `identifier_of`, so it is never typed twice.

- `test::unit{ .tags, .needs_gpu, .isolated }` marks an in-process test; `test::violation{ .expect }` marks one that must end in a contract or `gse::assert` failure whose comment contains `.expect`.
- Checks return `bool` so a test can stop early with `if (!ctx.expect(...)) return;`: `expect`, `expect_eq`, `expect_near`, `expect_value`, `expect_error`. Each is constrained on `std::formattable`, so quantities, vectors and matrices print through their own formatters and `expect_near` never strips units.
- The checks live on `test::check_sink`, which `test::context` and `scenario::context` both derive from, so a scenario expectation reads the same as a unit one. A sink constructed with a `test::report_fn` reports each failure as it is recorded rather than only through its `failures()` span; the runner uses the span, and a scenario run logs live because its body can run for thousands of frames after a failure.
- `test::registry<^^Ns>()` sweeps a namespace tree with `members_of`. There is no static-init registration, and the sweep must happen in the executable's own TU.
- `test::run({ .tables, .options, .flag_prefix })` returns 0 on a pass and 1 on any failure. `test::config` is reflected into flags by `parse_args`: `filter`, `tags`, `only`, `list`, `repeat`, `report_out`. `report_out` names a file the runner writes its tally to (`test::report_text`): the three counts, then one `failed_test` or `skipped_test` line per name. It is how a caller that cannot read the log gets the verdict.
- A violation test and an `.isolated` test run out of process: the runner re-launches its own executable with `<prefix>-only <name>` through `gse::process::run_capture` and reads the child's captured output. A violation passes when the child exits 3 and that output names the predicate. In Release, where contracts are `ignore`, violation tests report as skipped.
- A `.needs_gpu` test reports as skipped; nothing hands the runner a device yet.

`seed` is not implemented. Nothing randomises yet, so there is nothing for it to seed.

### Hooks

`test::config` is a nested member of `engine_config`, so every executable that parses it gets `--engine-test-*` for free. `main` calls `test::run` and returns its code before the engine starts a window whenever `test::requested(config)` is true. Engine test modules are gathered by the `gse.tests` umbrella, so a consumer imports one module and sweeps `^^gse::tests`.

`GSETests` exists for the same sweep with no game attached, but the editor's build row only ever builds the game target, so nothing an agent can invoke compiles it. Until the build row can name it, `Sandbox.exe --engine-test-all` is the way the suite actually runs.

The editor runs it for agents. `gse_run` with `tests: { filter, tags, repeat }` goes through the same queue and launch path as every other game run (`build_runner::test_run` in `Editor/Source/BuildRunner/Profiles.cppm`): the game executable is started with no window and never attached, `--engine-test-report-out` points at a temporary file, and the tool returns `passed`, `failed`, `skipped`, `failed_tests` and `skipped_tests` beside the exit code. With `snapshot` it runs a pinned build's tests instead of the live one's. An agent never starts the executable from a shell to run the suite.

| Executable | Sweeps | Invoked as | State |
|---|---|---|---|
| `Sandbox.exe` | `^^gse::tests` | `Sandbox.exe --engine-test-all`, `--engine-test-filter units` | built, and the only one the editor's build row produces |
| `GSETests` | `^^gse::tests` | `GSETests --test-all` | target exists, never built |
| `Editor.exe` | `^^gse::tests`, `^^gse::editor::tests` | `Editor.exe --engine-test-filter lint` | not wired |


## What is worth testing here

Running the game is already a dense test of every reachable path with an observable symptom, and that covers most defects. A test earns its place only by reaching something the game does not:

- **Silent wrongness.** The run succeeds and a value is quietly wrong. Determinism divergence, a mis-scaled conversion, a serialized field that reads back as something else.
- **Counters that need years to wrap.** The ack bitfield desync needs 2^32 packets. No amount of playing reaches it.
- **Failure paths.** The happy path runs every launch and the error path never, until a user's file is truncated or their JSON is malformed.
- **Hostile interleavings.** A frame picks one thread ordering. It does not pick the adversarial one.

Before writing a test, check whether something stronger can state the same rule, because a test only fires when someone runs it:

1. **Compile time.** The lossy-integer `static_assert` in `unit::operator()` retired a runtime test outright: it covers every call site that will ever exist and cannot be skipped. Prefer this always.
2. **A contract.** `pre` and `contract_assert` check on every real run, including the game, not only under the runner.
3. **One shared authority.** `sequence_more_recent` removed a whole bug class by leaving only one place where sequences are compared. A helper that makes the defect unwritable beats a test that detects it.
4. **A test**, when none of the above can express it.

Tests also cost build time on a tree that is already critical-path bound, so fewer and sharper beats thorough.

## Priority list

### A: silent, and found late

1. **Rollback pairs** (scenario tier, `.compare_with`). Each `rollback_replay*` must match its reference hash. The pass condition already exists and nothing checks it, which makes this the largest unguarded correctness property in the engine.
2. **CPU/GPU identity and run-to-run determinism** (scenario tier). The same scenario twice, and CPU against GPU, must produce one world-state hash. Retires the identity half of `parity_gate.py`.
3. **State dump** (`Runtime/StateDump`). Write/read round trip, and a version mismatch is rejected rather than misread.
4. **Settings scope split** (`Save`). A `project_scope` field lands in the project file and everything else in the user ini, both round-tripping against a temp root. Gets this wrong and a user's project silently loses settings. `SaveRegistry.cppm` covers merge-on-save against a single `.user` path; the scope split is the remaining half.
5. **Archive across a schema change** (`Containers/Archive`). Extends the existing round trip: a field added, removed and `archive_skip`ed still reads, and `skipped_fields()` reports it.

### B: unreachable by playing

1. **ID and slot map** (`Core`, `Containers`). Generation reuse and stale-handle rejection. A stale handle that resolves is silent and arbitrarily delayed.
2. **Reliable channel and peer liveness** (`Network`, loopback). A resend rebinds the sequence, a silent peer is reaped, a goodbye tears the peer down.
3. **Malformed input returns an error** (`Json`, `Syntax`). Parsers must reject bad input rather than assert or read past the end.
4. **Scheduler graph** (`Ecs`). Declared dependencies outrank derived ones — the cycle that used to assert — and an external resource has exactly one writer.

### C: cheap, narrow, keep if the cost stays low

1. **GUI interaction policy** (engine GUI, headless `draw_context`). `clip_for(layer)` above and below `popup`, and `dismissed_by_outside_press` with `keep_open` and `suppressed`. Worth it despite the game exercising these, because the symptom of getting them wrong points at rendering rather than input.
2. **`parse_args` exit paths only** (`Meta/Args`, isolated tier). Unknown flag and bad value exit 2. Kept mostly because they exercise the out-of-process runner without needing contracts enabled.
3. **Build output parsing** (`Editor/BuildRunner`). SARIF display columns versus byte columns.
4. **Markdown formatter idempotence** (`Editor`). `format(format(x))` equals `format(x)`.
5. **Lint rules on fixture sources** (`Editor/Lint`).

### Deliberately not tested

- **`parse_args` flag naming, `--no-` negation, nested groups.** Every editor and sandbox launch parses them; a break is immediate and loud.
- **Common lexer token kinds.** The editor repaints them continuously.
- **Further math identities.** Anything the renderer would scream about on frame one is already covered by running it. The existing math tests stay; no more are worth adding.
- **Sandbox gameplay and `net_walk_*` with expectations.** The game is its own harness for these.
- **Anything a `static_assert`, a contract, or a shared helper can state instead.** See the hierarchy above.

## Verdict plumbing

**A scenario run can now fail.** `bench_state::failures` is the one authority for whether a run was sound; every site that used to only log — the settle-cap abort, a stale scenario coroutine, a `REGRESSED` baseline, zero measured frames, and the scenario's own expectations — pushes a reason into it. `bench_exit_code` prints `bench: PASSED` or `bench: FAILED` with every reason, `gse::start` returns that code, and `main` returns it. Deliberately not a failure: the frame budget expiring while a scenario body is still running, which several showcase bodies do today.

**A scenario can read the world.** `scenario::context` holds the registry and exposes `owners<C>()`, `components<C>()` and `try_component<C>(id)` as const views, read after the frame's `engine::flip_channels()` where `drive_scenario` already runs.

What remains:

1. `scenario::info` gains `.compare_with = "rollback_reference"`, running the paired scenario and requiring equal world-state hashes. `parity_gate.py` keeps its positional and cascade checks until those move into scenarios as `expect_near` on state records.
2. `wait_until(ctx, predicate)`, which the world read makes possible. Not written yet because nothing needs a predicate wait until the comparison gates do.
