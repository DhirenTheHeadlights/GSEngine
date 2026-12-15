# Authoring and Running a Scenario

A scenario is a named C++ coroutine that drives the engine through a fixed sequence of world events on a fixed-step clock, then exits with a `.gsprof`, a percentile summary, and a world-state hash. Frame *N* holds the same simulated world every run, so anything measured at frame *N* is comparable across runs, builds, and configurations.

This document is the operating manual. Read the traps at the end once before authoring.

## Adding one

Two files, both in the Sandbox. Nothing central needs editing — the registry is a reflection sweep over `sandbox::scenarios`, so an annotated function in that namespace is discovered automatically.

Declaration, in `Sandbox/Sandbox/Source/Scenarios/Scenarios.cppm`:

```cpp
export namespace sandbox::scenarios {
    [[= gse::scenario::info{ .name = "my_scenario", .scene = "Sandbox", .headless = true }]]
    auto my_scenario(
        gse::scenario::context& ctx
    ) -> gse::async::task<>;
}
```

Body, in `Sandbox/Sandbox/Source/Scenarios/Scenarios.cpp`:

```cpp
auto sandbox::scenarios::my_scenario(gse::scenario::context& ctx) -> gse::async::task<> {
    co_await gse::scenario::wait_settled(ctx);
    ctx.channels().push<spawn_stress_request>({});
}
```

The body **must** live in the `.cpp`. A coroutine body in the partition interface does not survive this toolchain.

## The annotation

| Field | Meaning |
|---|---|
| `name` | Selects the scenario, and names the artifacts. |
| `scene` | Activated before the settle gate. Empty means no scene, which measures an empty world. |
| `headless` | `true` runs with no window or renderer. Only ever *forces* headless — a `false` here leaves the command line's choice alone. |
| `gpu_solver` | Pins `Physics.use_gpu_solver` to this value in **both** directions, unlike `headless`. A `false` here is a positive assertion that the scenario runs on the CPU solver, not a shrug. |
| `bench` | `true` declares the scenario a performance measurement, which is what allows `gse_run` with `exclusive: true` (the quiet-machine lease) to run it. An exclusive run of a scenario without it exits at boot. Set it only when the timings are what the scenario exists for; a correctness probe does not need a quiet machine. |
| `pacing` | How the clock steps. `lockstep` (default): one fixed step per frame, and an attached run holds each frame until the editor takes it. `unpaced`: one fixed step per frame, frames never held, so a bench measures real frame time on a deterministic world. `wall_clock`: steps follow the wall clock, for networked or timed-wakeup scenarios that need real time; such a run is not deterministic. |
| `warmup_frames` | Discarded frames before measurement. Default 120. |
| `frames` | Measured frames. Default 600. Also sizes the profiler's recording ring. |
| `bake_climate` | A planet tag such as `"Planets/aquaplanet"`. When set, the run is a climate bake and nothing else: it compiles that planet description, spins the global weather model up until it settles, writes the settled state as the planet's `.gclimate`, and exits. Every other field, every pin and every `settings` override is ignored, and the body never runs, so it is `co_return;`. See [Climate bakes and continuations](#climate-bakes-and-continuations). |
| `climate_years` | Only with `bake_climate`. `0` (default) bakes until the climate settles. A positive count makes the run a fixed-length climate run instead: the same loop runs that many planet years from the planet's start, writes the same daily and yearly traces under `profile/bench/climate_run/<planet>/`, stores no `.gclimate`, and exits 0. For a planet that cannot settle, or a guard run whose traces are compared with a bake's. |
| `climate_heating` | Only with a positive `climate_years`. `false` (default) writes no heating by layer. `true` also records each part of the year's heating and water by layer, with its longwave depths, into the run's `.heating.csv`, and turns on convection's decision probing in every cell; it slows the run, so pin it only where those traces are read, as `weather_earth_year_run` does for `weather_probe.py longwave`. |
| `bake_assets` | `true` makes the run an asset bake and nothing else: it compiles every catalog asset whose baked file is missing or stale, the same as `--engine-bake-assets`, and exits within seconds with no window. Every other field, pin and override is ignored, and the body is `co_return;`. Headless scenarios never author assets, so run `weather_bake_assets` through `gse_run` after a source asset is added or its format version moves. |

### Pinning settings

A scenario that needs a non-default setting pins it with a `gse::scenario::pin` annotation beside its `info`, naming the settings member itself rather than spelling its key:

```cpp
[[= gse::scenario::info{
	.name = "render_stress",
	.scene = "Sandbox",
},
	= gse::scenario::pin<^^gse::window::data::present_mode>{ gse::gpu::present_mode::immediate },
	= gse::scenario::pin<^^sandbox::dev_spawn::data::stress, ^^sandbox::stress_scene_params::tumbler_radial_cubes>{ 6 }
]]
```

The template arguments are the member path, from a member of a `settings::category` struct down to the scalar setting, one reflection per nested level. The value has the member's own type, so a length is `gse::meters(4.f)` and an enum is its enumerator. Renaming, retyping or un-describing a pinned member is a compile error in the scenario file, not a scenario that silently runs on the code default. Each pin is lowered to the same `Section.key=value` text an `--engine-setting` carries, written by the ini's own field writer. The engine's own pins and app defaults take the same member path, as `registry::pin<^^window::data::title>(...)` and `registry::default_for<...>(...)`, so `settings::member_path` is the one validator for both.

A vector setting pins as its own `vec` value, one element per component: `pin<^^gse::renderer::cloud::data::wind_offset>{ { gse::kilometers(0.f), gse::kilometers(0.f), gse::kilometers(0.f) } }`. Its text form is the parenthesised list the formatter writes, `(0 km, 0 km, 0 km)`, and a vector of quantities needs a unit suffix on every element.

`--engine-setting` stays text, because it is runtime input. It is checked when settings register: an assignment that is not `Section.key=value`, a key its section does not declare, or a dimensioned value without a valid unit suffix stops the run with exit code 2. A section no system registered in this run mode, such as `Window` in a headless run, is only a warning.

Every field is overridable on the command line. `apply_scenario` writes the annotation's value only where the parsed config still holds `bench_config`'s default, so an explicit `--engine-bench-frames 900` survives.

### Climate bakes and continuations

A planet's settled climate comes from a bake scenario, one per planet, because the planet tag is part of the annotation:

```cpp
[[= gse::scenario::info{
	.name = "weather_aquaplanet_bake",
	.bake_climate = "Planets/aquaplanet",
	.headless = true,
}]]
```

A bake takes one to three hours, so launch it with `gse_run` `detach: true`. It flushes its log after each planet year, and it writes a daily climate and budget trace under `profile/bench/climate_bake/<planet>/` whether or not it settles. `weather_probe.py spinup` reads them while it runs.

A planet that never settles, such as one with a permanent night side whose ice keeps thickening, is run for a fixed number of years instead, with `.climate_years` beside `.bake_climate`. `weather_aquaplanet_locked_decade` runs the tidally locked planet for ten years. It takes the bake's own start, steps and traces but writes under `climate_run/` and stores nothing, so it neither needs nor overwrites a stored climate. `weather_aquaplanet_year_run` runs the control planet for one year, so its traces can be compared byte for byte with the start of a bake's.

A scene continues a stored climate when its `weather::planet_component` has `continues_climate = true`; the sea scenes take it through `sea_world({ ..., .continues_climate = true })`. Such a scene stops at load, with exit code 1 and a line naming the bake command, when the climate is missing, unreadable, or stale: baked from another description or by another model version. A continuation probe that must run a stale climate anyway pushes `gse::weather::stale_climate_request`, and the run then logs that it continues a stale climate. A planet description that has never been compiled does not stop a headless scene; the weather system logs once that the planet is not simulated and the probe runs empty, so run a new planet's bake before its continuation probe.

## Scenario runs are hermetic

A scenario run sets `load_settings = false`, so **neither ini is read** — not `%APPDATA%/GSE/<Exe>.ini`, not `<Project>/Config/settings.ini`. The run is code defaults plus the annotation's pins plus any `--engine-setting` you pass. It also never writes an ini (`persist_settings = false`). The GUI layout file follows the same two switches: the engine pins `UI.restore_layout` and `UI.persist_layout` to them, so a scenario run neither inherits the panels docked in `gui_layout.ini` nor writes its own layout back over them.

This is not tidiness. A scenario is a measurement instrument, and a bench whose result depends on whatever the developer last tuned locally is not a baseline. The rule that follows: **whatever a scenario depends on, it must declare.** If a scenario needs a non-default value, it goes in a `pin`, where it is visible in the file and in `--engine-dump-settings`.

The failure this prevents, which cost a real debugging session: `parity_*_cpu` carried no `use_gpu_solver` setting and relied on the code default `false`. When scenarios briefly did read the ini, `Sandbox.ini`'s `use_gpu_solver = true` won, every CPU scenario silently ran on the GPU, and the CPU and GPU halves of the parity ladder returned the same hash — which the gate reads as agreement. A pairing that collapses looks exactly like a pairing that passes.

To run a scenario against your local tuning, pass `--engine-load-settings`. The annotation's pins still outrank the ini, so the CPU/GPU pairing survives even then; you get your tuning for everything the scenario has not pinned.

## What a body may do

`context` grants exactly two things: `frame()` and `channels()`. That is deliberate — a scenario is suspended across hundreds of frames, which makes it the worst possible holder of a borrowed reference. There is no `engine&`, no `registry&`, no system state.

So a scenario **acts** by pushing channel requests, which the owning system applies at its own safe point:

```cpp
ctx.channels().push<spawn_stress_request>({});
ctx.channels().push<spawn_joints_request>({});
ctx.channels().push<spawn_character_request>({});
ctx.channels().push<gse::input::synthetic_input_request>({
    .value = gse::input::key_pressed{ .key_code = gse::key::w },
});
```

Synthetic input goes through the same per-frame event set the window feeds, so it drives actions and bindings exactly as a real key would.

A scenario **waits** with:

```cpp
co_await gse::scenario::wait_settled(ctx);
co_await gse::scenario::wait_frames(ctx, 30);
co_await gse::scenario::wait(ctx, gse::seconds(2.f));
```

`wait_settled` is required before the first push. It waits for scheduler quiescence *and* a populated world; a request that arrives before the scene is active is dropped silently.

It also waits for **content still loading**. A system whose content takes wall-clock time to become usable (a bake, an asset it cannot run without) holds the world with a `gse::content_loading{ .holder }` component and removes it when the content has landed. While any entity carries one, the bench does not call the world ready: no fixed step runs, the frame budget does not start, and `wait_settled` does not resume. So the scenario's first frame is the content's first tick, whatever the load took. A hold has to exist by the frame the scene is activated, so the scene's builder adds it beside the component that starts the load, not the system on first sight. Fluid does this through `gse::fluid::loading()` on every `fluid_basin` and `fluid_block`, and logs a warning once if its content is still waiting on a bake or a liquid while no entity carries that hold, so a builder that leaves it out is caught at the first run. A hold that outlives 120 s of wall time fails the run, naming each holder.

A scenario **reads** world state through `ctx.owners<C>()`, `ctx.components<C>()` and `ctx.try_component<C>(id)`. `wait_until<State>(predicate)` is specified and not built, so a scenario that has to wait on something no hold covers polls instead: `wait_frames(ctx, 1)` and a read in a loop with a frame bound, failing the run through `ctx.expect` when the bound passes. `fluid_clock` and `immersed_player` in `FluidScenarios.cpp` are the pattern. What still needs it is content spawned on request rather than built with the scene — characters especially: a spawn request that lands before its asset is ready is dropped silently, and the run still produces a valid deterministic hash for an empty world, so the scenario has to read back that the thing exists before relying on it.

The cheapest check that a scenario spawned anything at all is to run the same scene with no scenario and compare hashes. Identical hashes mean the scenario did nothing.

Do not end the body with a wait sized to the frame budget. The budget is the sole authority on run length; the body scripts what happens, and `finish_bench` warns if the budget expired while the scenario was still suspended.

## Running

From an agent chat a scenario runs through the editor: `gse_run` with `scenario: "my_scenario"`, plus `snapshot` to run a build pinned with `gse_snapshot` and `exclusive` for a `.bench` scenario's timing. An agent does not launch the executable from a shell; `docs/AGENT_WORKFLOW.md` says why.

By hand:

```bash
./Sandbox.exe --engine-bench-scenario my_scenario
```

Run from the Sandbox build directory with the GCC runtime on `PATH`:

```bash
export PATH="/c/Users/Dhiren/.gcc-trunk/current/bin:$PATH"
```

Useful overrides:

```bash
--engine-bench-frames 900          # measured frames
--engine-bench-warmup-frames 30    # warmup frames
--engine-bench-profile-out a.gsprof
--engine-bench-summary-out a.txt
--engine-setting Physics.use_gpu_solver=true   # if the scenario does not declare it
```

Artifacts land under `%LOCALAPPDATA%/GSE/profile/bench/<scenario>/`, one timestamped `.gsprof` and `.txt` per run.

Artifacts expire. Every scenario run, as it leaves settling, keeps the newest 20 runs of its own scenario, then trims the whole `profile/bench` folder oldest-first to 16 GiB and the per-run still folders under `captures/screenshots/` oldest-first to 4 GiB. `baseline.gsprof`, loose screenshots that are not in a folder, clips and recordings are never removed. Copy anything a later comparison needs out of those folders, or pin the build with `gse_snapshot` and re-run it. A run that starts or ends with under 1 GiB free on that volume fails with the free space in its reason, because a full disk otherwise writes empty traces and exits 0.

The run prints one summary line carrying both the timings and the digest:

```
bench: 120 frames measured, p50 9.4 ms p95 12.7 ms p99 16.9 ms, world-state hash 0x6d3576e5fbf1029c
```

The hash covers every transform and motion component, ordered by owner id, digested through `binary_writer`'s reflection walk — so it follows fields added later without anyone maintaining a list. State that lives in GPU buffers rather than components, such as the Sandbox grass field's blades, joins the hash through a `gse::state_digest` component: the bench pushes a `gse::state_digest_request` 8 frames before the end, the owning system answers by filling the component, and the bench folds every `state_digest` (value and step, ordered by owner id) into the hash after the bodies. An owner whose digest is never taken fails the run, and each digest is also logged on its own `bench: owner` line.

## Rules that will otherwise cost you a cycle

**Windowed scenarios were unusable until 2026-08-14, for a reason worth knowing.** `step_bench` activated `info.scene` on its first step behind a one-shot latch. In render mode `app_setup` — and therefore every `add_scene` call — is deferred behind the loading screen, so the activation named a scene that did not exist yet, was dropped, and was never reissued. The world stayed empty and the run aborted at the settle cap after ~40 s. Headless was unaffected because it runs `app_setup` inline before the bench loop starts.

Fixed by not latching until `find_scene` confirms the scene is registered. If you are writing a windowed scenario and it aborts, read the settle-cap message: it now reports the bench phase by name and `registered=`, `populated=`, and `settled=` separately, which is what tells you which of those four stages failed. A phase of `awaiting_scene` means the scene was never activated; `settling` means it was.

Two earlier explanations in this file were wrong and are recorded here so they are not re-derived: the boot gate was never at fault — it fires within a frame of the loading screen drawing — and the claim that successful runs succeeded because a human clicked the window does not survive reading `engine::reveal_window`, which `engine::render` calls after each presented frame and where `window::show` is not called until the boot stage has left `presenting` and two further frames have been presented.

**A bench run never shows its window.** `engine::render` skips the show step entirely when `bench.enabled`, so a windowed scenario renders and presents to a hidden window and never steals focus. That is what makes an unattended windowed scenario tolerable to run ten times in a row, and it is why a scenario can record itself with no keypress. One consequence: present-timing feedback does not exist against a hidden window, so do not take present-pacing measurements from a bench run.

Do not trust a windowed hash as a baseline. A run that completes because someone interacted with it took real input into a scripted scenario, and the digest reflects that.

**A scenario can drive capture**, because the capture triggers are channel messages like any other:

```cpp
ctx.channels().push<gse::renderer::capture::start_recording_request>({
	.path = std::format("my_scenario_{}.mp4", gse::system_clock::timestamp_filename()),
});
ctx.channels().push<gse::renderer::capture::stop_recording_request>({});
```

A screenshot request names its file: `screenshot_request{ .path = "my_run/view_a.png" }` writes under `captures/screenshots/` (an absolute path is used as given), and an empty path keeps the timestamped name. The timestamp has one-second granularity, so a scenario that takes several stills must name them or two taken in the same second overwrite each other. Each request is captured on the frame it is consumed, one per frame, and is not held back by an earlier still that is still being encoded. `cloud_quality_probe` is the worked example, and logs one `capture <file> frame <n>` line per still.

A capture is the presented frame, HUD and panels included. A scenario whose stills or clips are compared or shown pins `gse::gui::data::visible` to `false`, which drops all UI and its input for the run.

`record_clip` is the worked example for recording — settle, spawn, toggle on, wait a declared span, toggle off. Recording needs the renderer, so such a scenario must not declare `headless = true`. Clips land in `%LOCALAPPDATA%/GSE/captures/recordings/`.

Under a scenario the encoder stamps presentation timestamps from *content* time, not wall time, so every frame is exactly 1/60 s apart and the clip is constant-rate 60 fps no matter how slowly it rendered. Verify a clip with `ffmpeg -v error -i <file> -f null -` and require zero output — a file playing in a desktop player proves nothing, as VLC and Windows Media Player both happily played a file that decoded zero frames in dav1d.

**A tripped assert does not terminate the process.** It logs `[fatal]` and hangs forever. Always run under an external timeout, and read the newest `%LOCALAPPDATA%/GSE/logs/Sandbox.<pid>.<stamp>.log` when a run produces no summary line.

**Headless has a narrower asset loader set than render** — `model` only. Anything needing `skinned_model` or `clip_asset`, such as character spawning, asserts headless. This is a known open gap; see the trap entry in the plan for two corrections that were tried and were both worse than the gap.

**Check the machine is quiet before trusting a timing.** A run taken during a compile returned p95 232 ms against a normal 13 ms — with a bit-identical hash, because the fixed-step clock decouples world state from wall time. Determinism cannot detect a contaminated measurement.

```bash
tasklist | grep -E "cc1plus|ninja"
```

**The hash is the regression key, not the timing.** p50 drifts a few percent between builds on an identical world. A hash that moves is only expected when the solver, scene, or a tunable changed; a hash that moves without one is the thing to investigate.

## Detecting a regression

Each scenario has one baseline, `bench/<scenario>/baseline.gsprof`. Record one from a run you trust:

```bash
./Sandbox.exe --engine-bench-scenario my_scenario --engine-bench-update-baseline
```

Every later run of that scenario compares against it automatically, writes `<timestamp>.diff.txt` beside the run, and prints a verdict:

```
bench: frame p50 9.412 ms -> 9.530 ms (1.013x against a 1.100x threshold), p95 ... ; within threshold
```

A regression logs at error level. The threshold is a ratio on frame p50, defaulting to 1.10, overridable with `--engine-bench-regression-threshold 1.05`. Pick it against the measured noise band — p50 drifts a few percent run to run and between builds on an identical world, so a threshold inside that band produces false alarms. p99 is far looser than p50 and is the wrong statistic to gate on.

The per-tag table joins on tag id rather than tag text, so it survives renames and process boundaries, and it marks tags that appear in only one of the two runs as `added` or `removed` instead of silently dropping them. Rows sort by absolute change, so the biggest movers are at the top and improvements at the bottom.

Two things the diff cannot tell you, both of which will otherwise read as regressions:

- A run taken while a compile was in progress. Check the machine is quiet first.
- A run whose world changed. The diff compares timings; the world-state hash on the summary line is what tells you whether you are comparing the same workload at all. A hash change plus a timing change is a different benchmark, not a slower one.

## Comparing two configurations

The intended shape for a CPU-versus-GPU comparison is a declared pair, so each gets its own artifacts instead of overwriting a shared name:

```cpp
[[= gse::scenario::info{ .name = "parity_cpu", .scene = "Sandbox", .headless = true }]]
[[= gse::scenario::info{ .name = "parity_gpu", .scene = "Sandbox", .headless = true, .gpu_solver = true }]]
```

Both should `co_await` one shared workload coroutine declared in the implementation partition, so the only difference between them is the declared configuration. A copied body drifts the first time either changes, and then the comparison is measuring the wrong thing. The helper is invisible to the sweep because it carries no annotation.

Note before relying on a GPU hash: the GPU VBD solver is known non-deterministic, so a `gpu_solver` scenario reproduces its timings but not its world state.

## Traps already paid for

Each of these cost a build-and-run cycle. Do not rediscover them.

- **Negative boolean flags read backwards.** `build_arg_flag` prefixes the *fully qualified* name, so headless is `--no-engine-create-window`, never `--engine-no-create-window`. The natural spelling silently does nothing.
- **`all_settled()` is not "the world exists."** It reports scheduler quiescence and goes true long before scene content spawns. The gate requires `all_settled() && world_populated()`. Both the settling phase and `wait_settled` route through `bench_world_ready`, so there is one copy of that predicate — do not re-spell it at a third call site.
- **`world_loader_setup` registers a scene; it does not activate one.** Nothing in a headless or bench run activates it, so without `--engine-bench-scene` the registry stays empty and every measurement is of nothing.
- **Headless disables `gui::data` and `window::data`.** Any app-side system reading them must be registered behind the render flag or the closed-graph assert fires at boot.
- **`report_frame::span` is not the frame duration.** It spans from the earliest node start, including long-lived open spans. Frame percentiles derive from the frame's root node instead (`profile::frame_duration`).
- **Entity identity is the hash of the name, so a spawn helper with fixed names can only ever build one instance.** `registry::create(name)` is FNV over the string. Spawning a helper that uses `"Character"` eight times puts every character on the same ids, each stomping the last; `count=1` and `count=2` then produce identical world hashes. Any spawn helper called more than once needs an index in its names, as `spawn_tumbler` does.
- **`wait_settled` does not cover asset residency.** It waits for scheduler quiescence and a populated world, neither of which implies a queued asset has resolved. A scenario that pushes a spawn the instant the world settles can get a silent no-op and then measure an empty scene with a perfectly valid deterministic hash. Compare against a no-scenario run of the same scene: an identical hash means nothing spawned.
- **Headless and render register the same asset pack.** Render adds `install_recompile_fns`, headless adds `install_stale_checks`, which fails the load rather than baking. Do not narrow the headless loader set: `gse::material` holds a `handle<texture>` and both model types gate readiness on `textures_ready()`, so a pack with models but no textures cannot load.
- **A renderer setting can overwrite a programmatic one.** Any per-frame `set_*` pushed from system state clobbers a scenario's `begin_bench`. Push only on change.
- **A windowed scenario cannot run unattended.** Render-mode world systems are deferred until the loading screen's first draw, which moves the boot stage from `presenting` to `app_setup`, so the window must present a frame before the scene populates, and roughly half of back-to-back unattended runs never do. The click that makes it boot is also real input into a scripted run, so the hash is not a baseline. Headless has no such gate.
- **A windowed scenario accepts real input.** Do not touch the window during a measurement.
- **A valid hash does not mean valid timings.** World state keys off frame index, not wall time, so a run contaminated by a background compile hashes identically to a quiet one. Confirm no build is running before recording a baseline; `tasklist | grep -E "cc1plus|ninja"` settles it.
- **A scenario body cannot live in the partition interface.** The annotated declaration stays in `Scenarios.cppm`; the coroutine body goes in `Scenarios.cpp`.
- **A tripped assert does not terminate the process.** It logs `[fatal]` and hangs. Any unattended run needs an external timeout.
