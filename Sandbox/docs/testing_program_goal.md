# Goal: Testing program — every silent-wrongness class caught by something that runs unattended

Origin: this was moved from `docs/testing_program_plan.md`, which engine_docs_cleanup_goal deletes (owner sign-off 2026-12-02). `docs/TESTING.md` covers what verifies today. This record covers what is still to come.

## Aim
Every class of silent wrongness in the engine is caught by a check that runs without anyone remembering to run it: compile-time, contract, unit, scenario or CI.

A check earns its place only by naming a real failure it catches. That means a bug this repo has already paid for, or a named class from TESTING.md's "what is worth testing here".

The order of preference holds:
- a `static_assert` beats a contract;
- a contract beats a test;
- one shared authority beats all three.

## Pass criteria
Each item has one state: `open`, `landed`, `dropped` (by the owner) or `deferred`.
- `landed` means the check exists, passes in the suite or its scenario, and has a TESTING.md row. It must cite the test or assert by name and a green run.

1. **P1 — `shader_struct` layout predicate.**
   - A `consteval` predicate sits beside `push_constant_layout_is_portable` in `Gpu/Shader/ShaderCodegen.cppm`.
   - It is asserted from the wrapper that every buffer-resident shader struct passes through.
   - Its message names the remedy.
   - It catches std140-habit pad fields, which make DXIL write "undefined values to UAV".
2. **P2 — scenario comparison.** Add `scenario::info::compare_with` and `wait_until(ctx, predicate)`. Three checks use them:
   - **Determinism:** the same backend and solver, run twice, must give an identical world hash (`require`).
   - **Rollback:** the reference and its replay must give an identical hash (`require`), across all 6 pairs.
   - **CPU against GPU:** hash identity is `report` only. The real check is position within a 1e-5 tolerance. Never assert bit equality across backends or solvers.
   - `Tools/parity_gate.py` keeps its positional and cascade checks until they move into scenarios as `expect_near`.
3. **P3 — frame gates on a hermetic frame.** The frame index is pinned, adaptation is instant, the AO `frame_phase` is fixed, and cloud and sun time are fixed.
   - A Vulkan/DX12 A/B comparison at a loose threshold: mean absolute error within a few percent.
   - Simple invariants: the frame is not uniformly black, has no NaN or Inf, and its coverage is in range.
   - Where it runs is still open: on the owner's machine, or on WARP. `verify_game` exists to answer that.
4. **P4 — unit tests:**
   - `id_of<T>()` gives the same result across modules.
   - Quantity parse ↔ format round trip. This is partly done: `format_selects_a_unit_named_with_digits` and `vector_text_round_trips` exist.
   - Pack self-containment.
   - `profile_aggregator` self-time.
   - `shared_view` pointer-field decay.
   - `layout_store` read-after-write.
5. **P5:**
   - State dump round trip, plus rejecting a mismatched version.
   - Archive across a schema change: a field added, a field removed, `archive_skip`, and `skipped_fields()`.
   - `id`/`slot_map` generation reuse.
   - Malformed JSON or source returns an error instead of crashing.
   - ECS scheduler graph: declared dependencies outrank derived ones, and each external resource has one writer.
   - Hull and manifold properties.
   - SIMD and scalar results agree.
6. **P6 — networking:**
   - Loopback convergence: hashes agree after N frames, reusing P2. This overrides the TESTING.md non-goal for `net_walk_*`.
   - Reliable channel resend, reaping a silent peer, and goodbye teardown.
   - Already covered: bitstream and seq/ack wrap, in `Network/Tests/Net.cppm`.
7. **P7 — each kept only while it stays cheap:**
   - Settings scope split.
   - GUI interaction policy.
   - `gui_scale` ratio round trip.
   - An asset shadowing the `engine:` namespace is rejected.
   - The asset compiler is deterministic.
   - A missing asset returns an error.
   - `parse_args` exit paths (`Meta/Tests/Args.cppm` has no exit paths yet).
   - HTTP failures: 404, timeout, truncated body.
   - `file_watcher` debounce.
8. **Violation tier runs.** Contracts must be checked in some build configuration so the 8 math-contract violation predicates stop reporting "skipped". Today CI is Release-only (`.github/workflows/ci.yml:67`).
9. **Deferred, kept deferred:**
   - Video encode→decode round trip, until a decoder exists.
   - Golden reference images.
10. **Done** when every item is landed, dropped or deferred, and the owner confirms.

## Charter
- **No asking needed:**
  - Writing tests, compile-time predicates, contracts and scenarios for the listed items, plus the plumbing those items name.
  - Running the suite, scenarios and snapshots.
  - Making a local, obvious engine fix when a new check exposes a bug.
  - Updating the ledger.
  - Adding the TESTING.md row for a landed check.
- **Must ask:**
  - Adding a new item.
  - Dropping an item.
  - CI changes that add runner cost.
  - Engine fixes that are not local.
  - Any other edit to a reference doc.
  - Deciding where P3 runs.
  - Un-deferring an item in 9.
- **Off limits:**
  - `settings.ini`.
  - Vendored code.
  - Comments in code.
  - Files another chat is actively editing.
  - Other goals' records.
- **Non-goals**, carried over from the plan:
  - Backend unit tests (`gse.vulkan`, `gse.dx12`).
  - Thin GPU surfaces.
  - GUI widgets.
  - The `gse.external*` wrappers.
  - Trivial parts of core and containers.
  - Modules every launch already exercises: time, os, audio, http, graph, watchdog, devtools, examples.
  - `gse.test` and `gse.scenario`.
  - `parse_args` flag naming.
  - Lexer token kinds.
  - Further math identities.
  - Sandbox gameplay.
  - Anything a `static_assert`, a contract or a shared authority could state instead.
  - Fewer, sharper tests win, because build time is bound by the critical path.
- **Order:** P1 → P7. Item 8 runs whenever its CI cost is approved.

## Ledger
- **2026-12-01**, carried over from the engine_docs_cleanup triage. This was a code read only; nothing was run.
  - P1: not done. Only `push_constant_layout_is_portable` exists (`ShaderCodegen.cppm:265,910`).
  - P2 and P3: not done.
  - P4: partly done. Only quantity parse/format has tests (`Math/Tests/Units.cppm`, `Math/Tests/Math.cppm`).
  - P5: not done.
  - P6: only bitstream and seq/ack.
  - P7: only `parse_args`, and that without exit paths.
  - Violation tier: not done (`ci.yml:67`).
  - Deferred items: still deferred.
