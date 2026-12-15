import argparse
import collections
import csv
import hashlib
import math
import os
import re
import statistics
import struct
import sys
from pathlib import Path

seam_probe_scenario = "fluid_seam_probe"
tank_probe_scenario = "fluid_tank_probe"
book_suffix = ".fluid.book.csv"
particle_suffix = ".fluid.particles.csv"
body_suffix = ".fluid.bodies.csv"
heightfield_suffix = ".fluid.heightfield.csv"
profile_suffix = ".fluid.profile.csv"
exchange_suffix = ".fluid.exchange.csv"
border_suffix = ".fluid.border.csv"
immersion_suffix = ".fluid.immersion.csv"
step_suffix = ".fluid.steps.csv"
run_suffix = ".fluid.run.csv"
decision_suffix = ".fluid.decisions.csv"
trace_suffixes = {"book": book_suffix, "particles": particle_suffix, "bodies": body_suffix, "heightfield": heightfield_suffix, "profile": profile_suffix, "exchange": exchange_suffix, "border": border_suffix, "immersion": immersion_suffix, "decisions": decision_suffix}
wade_scenarios = {"water": "fluid_player_wade_water", "glycerol": "fluid_player_wade_glycerol"}
displace_scenario = "fluid_player_displace"
player_densities = {"water": 998.2, "glycerol": 1261.0}
player_body_density = 985.0
wade_bin_m = 0.2
wade_bin_samples = 5
wade_settle_s = 1.0
swim_fraction = 0.7
swim_shallow_depth_m = 1.0
swim_transition_ticks = 2
float_window_s = 5.0
float_tolerance = 0.05
displace_level = 0.0
displace_window_s = 5.0
displace_tolerance = 0.05
exchange_scenario = "fluid_hf_exchange"
two_liquids_scenario = "fluid_hf_two_liquids"
two_liquids_count = 2
particle_budget = 65536
exchange_closure_limit = 0.005
exchange_quiet_ticks = 60
exchange_quiet_mean = 0.06
exchange_quiet_body = 0.02
border_scenario = "fluid_game_exchange_open"
border_closed_scenario = "fluid_game_exchange"
release_scenario = "fluid_game_release_500"
release_region = (0.4, 0.6)
release_ticks_per_second = 60
release_float_s = 5.0
release_swing_ticks = 30
lab_spacing = 0.005
cost_family = "fluid_cost"
game_cost_family = "fluid_game_cost"
game_shallow_cost_family = "fluid_game_cost_shallow"
cost_families = {
    cost_family: {
        "particles": 64000,
        "substeps": 32,
        "iterations": 8,
        "gated": False,
        "limits_ms": {"full": {"fluid step": 2.0, "precipitation": 0.8, "surface and screen-space fluid": 1.5}},
    },
    game_cost_family: {
        "particles": 38400,
        "substeps": 5,
        "iterations": 6,
        "gated": True,
        "limits_ms": {
            "full": {"precipitation": 0.8},
            "closed": {"fluid step": 6.0, "surface and screen-space fluid": 7.0},
            "open": {"fluid step": 45.0, "surface and screen-space fluid": 15.0},
        },
    },
    game_shallow_cost_family: {
        "particles": 6400,
        "substeps": 5,
        "iterations": 6,
        "gated": True,
        "limits_ms": {"open": {"fluid step": 20.0}},
    },
}
cost_clock_tag = "gse::renderer::sdf_grid::frame"
cost_clock_gate_ms = 0.52
cost_window_cases = ("open", "closed")
cost_window_frames = 60
cost_window_coverage = 50
profile_magic = 0x47535250
profile_version = 5
profile_header_bytes = 12
nanoseconds_per_microsecond = 1000.0
nanoseconds_per_millisecond = 1000000.0
step_mark_prefix = "fluid::"
parity_listed_passes = 12
cost_fluid_segments = ("update", "frame")
cost_recording_segments = ("record",)
cost_allocation_listed = 5
cost_groups = {
    "fluid step": {"tags": ["gse::fluid::exchange_step_stage"]},
    "precipitation": {"tags": ["gse::renderer::precipitation::frame", "gse::renderer::precipitation::stats_pass"]},
    "surface and screen-space fluid": {"tags": ["gse::renderer::liquid::copy_pass", "gse::renderer::liquid::surface_pass", "gse::renderer::liquid::particle_splat_pass", "gse::renderer::liquid::particle_smooth_pass", "gse::renderer::liquid::particle_composite_pass"]},
}
liquid_pass_tags = ("gse::renderer::liquid::particle_splat_pass", "gse::renderer::liquid::particle_smooth_pass", "gse::renderer::liquid::surface_pass", "gse::renderer::liquid::copy_pass", "gse::renderer::liquid::particle_composite_pass", "gse::renderer::depth_prepass::frame")
run_pass_tags = (*liquid_pass_tags, "gse::renderer::forward::frame", "gse::renderer::taa::frame", "gse::renderer::sdf_grid::frame")
slow_run_tags = ("gse::renderer::liquid::particle_splat_pass", "gse::renderer::liquid::copy_pass", "gse::renderer::liquid::particle_composite_pass", "gse::renderer::depth_prepass::frame")
slow_run_ratio = 2.0
build_classes = ("unidentified", "other build", "unpinned")
leased_build_classes = ("counted", "slow clock", "no control")
game_scenarios = {"tank": "fluid_game_tank", "dam": "fluid_game_dam", "crate": "fluid_game_crate_500", "still": "fluid_game_crate_still", "exchange": "fluid_game_exchange"}
game_spacing = 0.02
game_tank_columns = 40
game_relief_radii = 1.488
game_crate_density = 500.0
dry_region_scenario = "fluid_dry_region"
dry_plinth_top = 0.3
dry_crate_side = 0.16
dry_crate = "Fluid Crate"
ceiling_scenario = "fluid_hf_ceiling"
ceiling_cells = 16
ceiling_cell_m = 0.1
depth_unit_m = 1e-8
depth_store_max = 2**31 - 1
heightfield_scenarios = {"bump": "fluid_hf_bump", "basin": "fluid_hf_basin", "conserve": "fluid_hf_conserve", "rest": "fluid_hf_rest"}
courant_limit = 0.5
bump_discharge = 4.42
bump_outflow_depth = 2.0
bump_tolerance = 0.05
spill_rim = 0.3
spill_pool_end = 2.0
spill_inflow = 0.01
spill_level_tolerance = 0.01
spill_head_limit = 0.05
spill_rate_window_s = 10.0
spill_rate_tolerance = 0.05
conserve_duration_s = 600.0
conserve_tolerance = 1e-5
conserve_motion = 1e-3
rest_level = 0.5
rest_tolerance = 1e-6
crate_still_scenario = "fluid_crate_still"
wake_scenario = "fluid_wake"
crate_size = (0.08, 0.04, 0.08)
joining_crate_size = (0.03, 0.03, 0.03)
paired_crate_size = (0.06, 0.04, 0.06)
overlap_scenario = "fluid_game_release_pair"
overlap_chance_meeting = ("fluid_game_release_2000",)
release_bodies = {
    "fluid_game_release_500": {"Fluid Crate": crate_size},
    "fluid_game_release_2000": {"Fluid Crate": crate_size, "Fluid Crate 2": joining_crate_size},
    "fluid_game_release_cross": {"Fluid Crate": crate_size, "Fluid Crate 2": crate_size},
    "fluid_game_release_pair": {"Fluid Crate": paired_crate_size, "Fluid Crate 2": paired_crate_size},
    "fluid_game_release_stack": {"Fluid Crate": crate_size, "Fluid Crate 2": joining_crate_size},
}
release_stacked = {"fluid_game_release_cross": ("Fluid Crate 2",), "fluid_game_release_stack": ("Fluid Crate 2",)}
showcase_scenario = "fluid_showcase"
showcase_water = "engine:Liquids/water"
showcase_tinted = "Liquids/test_tinted"
showcase_cell = 0.04
showcase_depth_unit = 1e-8
showcase_region = ((2.7, 3.5), (-12.4, -11.6))
showcase_line_z = -12.0
showcase_basin_floor = -2.5
showcase_pond_x = (2.3, 3.9)
showcase_weir_level = 0.2
showcase_weir_tolerance = 0.01
showcase_spring_rate = 1.0e-3
showcase_tinted_rate = 5.0e-3
showcase_tinted_s = 8.0
showcase_evaporation = 2.0 / 1000.0 / 3600.0
showcase_snow_air = 271.15
showcase_player = "Character 0.Proxy"
showcase_flow_tolerance = 0.005
showcase_identical_kinds = ("particles", "bodies", "heightfield", "profile", "exchange", "border", "immersion")
showcase_still_prefix = "fluid_showcase_"
showcase_views = ("overview", "pond", "pit", "lane", "deep_end")
showcase_mesh_fraction = 0.10
mesh_sample_step = 8
mesh_red = (30, 120)
mesh_green = (25, 105)
mesh_blue_limit = 150
mesh_blue_over_red = 60
physics_substeps = 2
overlap_parallel = 1e-6
overlap_touch_radii = 0.1
crate_tank_area = 0.3 * 0.2
crate_window_s = 2.0
submersion_tolerance = 0.05
displacement_tolerance = 0.05
sunk_rest_speed = 0.01
sunk_floor_gap = 2e-3
wake_settle_s = 0.2
wake_relief_ratio = 2.0
wake_ticks = 60
liquid_densities = {"water": 998.2, "test_900": 900.0}
dam_probe_scenario = "fluid_dam_break_probe"
viscous_probe_scenario = "fluid_viscous_dam_probe"
obstacle_probe_scenario = "fluid_obstacle_probe"
penetration_tolerance = 0.5e-3
koshizuka_oka_column = 0.146
koshizuka_oka_front = [
    (0.092031603, 1.128),
    (0.190699774, 1.244),
    (0.266343115, 1.464),
    (0.32214447, 1.695),
    (0.368058691, 1.903),
    (0.413950339, 2.123),
    (0.446591422, 2.365),
    (0.495801354, 2.584),
    (0.521851016, 2.804),
    (0.56462754, 3.034),
    (0.594018059, 3.219),
    (0.636591422, 3.462),
    (0.669255079, 3.704),
    (0.70214447, 3.9),
    (0.751331828, 4.132),
]
water_front_tolerance = 0.15
huppert_area = 0.2 * 0.2
huppert_kinematic_viscosity = 1.412 / 1261.0
huppert_coefficient = 1.411
huppert_window_s = (3.0, 10.0)
viscous_front_tolerance = 0.25
gravity = 9.80665
tank_density_tolerance = 0.03
tank_settle_time_s = 10.0
sweep_step_tag = "gse::fluid::pbf_step_stage"
sweep_pairing_slack_s = 2.0
sweep_relief_window_s = 5.0
book_tolerance = 1e-9
seconds_per_hour = 3600.0
millimeters_per_meter = 1000.0
weather_scenarios = {"rain": ("fluid_rain_basin", "engine:Liquids/water"), "snow": ("fluid_rain_basin_snow", "engine:Liquids/water"), "glycerol": ("fluid_cold_glycerol", "Liquids/glycerol")}
region_weather_cases = {
    "region": {"scenario": "fluid_game_rain", "cell": 0.04, "region_cells": 20 * 20, "rain_ticks": 300, "snow_ticks": 100, "other": None},
    "refuse": {"scenario": "fluid_hf_two_liquids_rain", "cell": 0.01, "region_cells": 20 * 20, "rain_ticks": 100, "snow_ticks": 0, "other": "Liquids/test_900"},
}
weather_cell = 0.1
weather_cells = 30 * 240
weather_depth_unit = 1e-8
weather_unit_volume = weather_cell * weather_cell * weather_depth_unit
weather_tolerance = 0.10
weather_book_tolerance = 0.005
rain_rate = 1.0e-3
rain_evaporation = 2.0 / millimeters_per_meter / seconds_per_hour
dry_evaporation = 36.0 / millimeters_per_meter / seconds_per_hour
snow_rate = 2.0e-4
surface_heat_transfer = 20.0
water_density = 998.2
water_latent_heat = 333550.0
water_freezing = 273.15
cold_air = 263.15
glycerol_density = 1261.0
glycerol_latent_heat = 199000.0
glycerol_freezing = 291.0
glycerol_air = 283.15
precip_scenario = "fluid_precip_probe"
precipitation_suffix = ".fluid.precipitation.csv"
precip_settle_rows = 10
precip_count_tolerance = 0.20
precip_drift_limit_deg = 15.0
rain_far_wall_z = -24.0
rain_wall_clearance = 1.0
rain_wade_depth = 0.1
screenshot_root = Path(os.environ.get("LOCALAPPDATA", "")) / "GSE" / "captures" / "screenshots"
log_root = Path(os.environ.get("LOCALAPPDATA", "")) / "GSE" / "logs"
log_search_after_s = 900.0
cover_still_prefix = "fluid_render_cover_"
two_still_prefix = "fluid_render_two_liquids_"
cover_floor_box = (0.10, 0.62, 0.42, 0.95)
cover_puddle_box = (0.30, 0.42, 0.50, 0.50)
two_amber_box = (0.25, 0.55, 0.38, 0.72)
two_water_box = (0.62, 0.60, 0.76, 0.80)
wet_darkening = 0.90
snow_brightening = 1.20
puddle_blue_gain = 1.20
two_liquid_delta_e = 20.0
region_still_prefix = "fluid_render_region_"
region_still_names = ("splash", "calm", "closed")
region_top_boxes = {"near": (0.404, 0.491, 0.443, 0.542), "far": (0.470, 0.450, 0.565, 0.473)}
region_surface_boxes = ((0.130, 0.500, 0.208, 0.556), (0.651, 0.519, 0.740, 0.602))
region_wall_box = (0.380, 0.546, 0.443, 0.630)
region_wall_beside_boxes = ((0.250, 0.611, 0.3125, 0.657), (0.625, 0.685, 0.719, 0.731))
region_splash_box = (0.410, 0.325, 0.620, 0.400)
region_crate_box = (0.4635, 0.519, 0.5365, 0.611)
region_tile = 16
region_tile_rows = 1080
region_blank_spread = 1.0e-3
region_crate_delta_e = 5.0
region_dark_fraction = 0.6
splash_regions = {"fluid_player_splash": -2.4, "fluid_player_drop": -3.2}
splash_region_half = 0.4
splash_capsule_radius = 0.1603494
splash_opening_ticks = 10
splash_contact_faces = ("side", "lid", "floor", "clear")
player_proxy_suffix = ".Proxy"
region_top_delta_e = 2.5
region_grain_ratio = 2.0
region_wall_delta_e = 2.0
region_wall_grain_ratio = 2.0
region_sweep_scenario = "fluid_render_region_sweep"
region_sweep_prefix = "fluid_render_region_sweep_"
region_sweep_pairing_s = 120
region_sweep_grain_ratio = 1.8
region_sweep_offset_reach = 20
region_sweep_close_frames = 3
drop_still_prefix = "fluid_render_player_drop_"
drop_closed_series = tuple(f"c{frame:04}" for frame in range(400, 901, 50)) + ("settled",)
drop_still_names = ("open", "closed", "landing") + drop_closed_series
drop_aspect = 2810 / 1543
drop_aspect_tolerance = 0.01
drop_region_quad = ((0.4612, 0.4459), (0.5879, 0.4861), (0.5480, 0.6235), (0.4028, 0.5586))
drop_band_rows = 24 / 1543
drop_comb_box = (0.5516, 0.2204, 0.8007, 0.2787)
drop_glint_box = (0.4626, 0.3629, 0.6762, 0.5185)
drop_glint_red = 150
drop_landing_glint = 23
drop_closed_glint = 0
drop_interior_delta_e = 1.0
drop_interior_grain_ratio = 1.53
drop_band_grain_ratio = 1.55
splash_still_prefix = "fluid_render_player_splash_"
splash_still_names = ("entry", "crossing", "exit", "closed")
splash_glint_box = (0.36, 0.685, 0.48, 0.77)
lifted_tolerance = 1.0e-4


def bench_dir(scenario):
    return Path(os.environ["LOCALAPPDATA"]) / "GSE" / "profile" / "bench" / scenario


def traces(scenario, suffix):
    return sorted(bench_dir(scenario).glob(f"*{suffix}"), key=lambda path: path.stat().st_mtime)


def book_traces(scenario):
    return traces(scenario, book_suffix)


def read_rows(path):
    with path.open(newline="") as handle:
        return list(csv.DictReader(handle))


def contiguous_ticks(rows):
    ticks = sorted({int(row["tick"]) for row in rows})
    return [b for a, b in zip(ticks, ticks[1:]) if b != a + 1]


def particle_scale(rows):
    return 2.0 * float(rows[0]["radius_m"]) / lab_spacing


def read_book(path):
    with path.open(newline="") as handle:
        return list(csv.DictReader(handle))


def relative_gap(found, expected):
    return abs(found - expected) / max(abs(expected), 1e-30)


def book_closing(row):
    inflows = float(row["emitted_m3"]) + float(row["precipitated_m3"])
    outflows = float(row["drained_m3"]) + float(row["evaporated_m3"]) + float(row["infiltrated_m3"])
    removed = float(row.get("refused_m3") or 0.0) + float(row.get("overflowed_m3") or 0.0)
    return inflows - outflows - removed


def check_book(path):
    rows = read_book(path)
    failures = []
    previous = {}
    for index, row in enumerate(rows):
        liquid = row["liquid"]
        held = float(row["held_m3"])
        precipitated = float(row["precipitated_m3"])
        closing = book_closing(row)
        if relative_gap(held, closing) > book_tolerance and abs(held - closing) > 1e-15:
            failures.append(f"row {index} {liquid}: held {held:.12e} m3 but the flows close at {closing:.12e} m3")

        if liquid in previous:
            step = float(row["step_s"])
            rain = float(row["rain_mm_h"]) / millimeters_per_meter / seconds_per_hour
            extent = float(row["extent_m2"])
            fallen = precipitated - previous[liquid]
            expected = rain * extent * step
            if expected > 0.0 and relative_gap(fallen, expected) > 1e-6:
                failures.append(f"row {index} {liquid}: {fallen:.12e} m3 fell but the published rain gives {expected:.12e} m3")
        previous[liquid] = precipitated

    for message in failures[:20]:
        print(f"  FAIL {message}")
    verdict = "PASS" if rows and not failures else "FAIL"
    print(f"book {path.name}: {len(rows)} rows, {len(failures)} failures: {verdict}")
    return verdict == "PASS"


def command_book(args):
    traces = book_traces(args.scenario)
    if not traces:
        print(f"book: no {book_suffix} under {bench_dir(args.scenario)}")
        return 1
    return 0 if check_book(traces[-1]) else 1


def measure_tank(rows):
    failures = []
    gaps = contiguous_ticks(rows)
    if gaps:
        failures.append(f"ticks are not contiguous, first gap before tick {gaps[0]}")
    settled = next((row for row in rows if float(row["time_s"]) >= tank_settle_time_s), None)
    if settled is None:
        failures.append(f"the trace ends at {float(rows[-1]['time_s']) if rows else 0.0:.3f} s, before {tank_settle_time_s} s")
    worst_mean = max((abs(float(row["mean_density_ratio"]) - 1.0) for row in rows), default=0.0)
    worst_max = max((float(row["max_density_ratio"]) - 1.0 for row in rows), default=0.0)
    escaped = max((int(row["escaped"]) for row in rows), default=0)
    if worst_mean > tank_density_tolerance:
        failures.append(f"interior density strays {worst_mean:.4f} from rest, over {tank_density_tolerance}")
    if worst_max > tank_density_tolerance:
        failures.append(f"peak density exceeds rest by {worst_max:.4f}, over {tank_density_tolerance}")
    if escaped:
        failures.append(f"{escaped} particles escaped")
    if settled is not None:
        relief = float(settled["surface_relief_m"])
        radius = float(settled["radius_m"])
        if relief > radius:
            failures.append(f"surface relief {relief * 1000:.3f} mm at {float(settled['time_s']):.3f} s, over one radius {radius * 1000:.3f} mm")
    return {"failures": failures, "worst_mean": worst_mean, "worst_max": worst_max, "escaped": escaped, "settled": settled}


def check_tank(path):
    rows = read_rows(path)
    found = measure_tank(rows)
    settled = found["settled"]
    if settled is not None:
        print(f"  relief at {float(settled['time_s']):.3f} s: interior columns {float(settled['surface_relief_m']) * 1000:.3f} mm, all columns {float(settled['wall_surface_relief_m']) * 1000:.3f} mm")
    for message in found["failures"]:
        print(f"  FAIL {message}")
    last = rows[-1] if rows else {}
    print(f"tank {path.name}: {len(rows)} rows, worst mean density {found['worst_mean']:.4f}, worst peak {found['worst_max']:.4f}, escaped {found['escaped']}, final relief {float(last.get('surface_relief_m', 0)) * 1000:.3f} mm: {'PASS' if rows and not found['failures'] else 'FAIL'}")
    return bool(rows) and not found["failures"]


def command_tank(args):
    found = traces(args.scenario, particle_suffix)
    if not found:
        print(f"tank: no {particle_suffix} under {bench_dir(args.scenario)}")
        return 1
    return 0 if check_tank(found[-1]) else 1


def check_obstacle(path):
    rows = read_rows(path)
    failures = []
    gaps = contiguous_ticks(rows)
    if gaps:
        failures.append(f"ticks are not contiguous, first gap before tick {gaps[0]}")
    if not rows or float(rows[-1]["time_s"]) < tank_settle_time_s:
        failures.append(f"the trace ends before {tank_settle_time_s} s")
    escaped = max((int(row["escaped"]) for row in rows), default=0)
    if escaped:
        failures.append(f"{escaped} particles escaped")
    deepest = max(rows, key=lambda row: float(row["penetration_m"]), default=None)
    penetration = float(deepest["penetration_m"]) if deepest else 0.0
    if penetration > penetration_tolerance:
        failures.append(f"a particle sits {penetration * 1000:.3f} mm inside the boundary at {float(deepest['time_s']):.3f} s, over {penetration_tolerance * 1000:.3f} mm")
    worst_max = max((float(row["max_density_ratio"]) - 1.0 for row in rows), default=0.0)
    for message in failures:
        print(f"  FAIL {message}")
    print(f"obstacle {path.name}: {len(rows)} rows, escaped {escaped}, deepest penetration {penetration * 1000:.4f} mm, worst peak density {worst_max:.4f}: {'PASS' if rows and not failures else 'FAIL'}")
    return bool(rows) and not failures


def command_obstacle(args):
    found = traces(args.scenario, particle_suffix)
    if not found:
        print(f"obstacle: no {particle_suffix} under {bench_dir(args.scenario)}")
        return 1
    return 0 if check_obstacle(found[-1]) else 1


def front_at(rows, time_s):
    times = [float(row["time_s"]) for row in rows]
    fronts = [float(row["front_m"]) + float(row["radius_m"]) for row in rows]
    for (t0, x0), (t1, x1) in zip(zip(times, fronts), zip(times[1:], fronts[1:])):
        if t0 <= time_s <= t1:
            return x0 + (x1 - x0) * (time_s - t0) / (t1 - t0)
    return None


def reference_time(column_time, column=koshizuka_oka_column):
    return column_time * math.sqrt(column)


def check_water_dam(path):
    rows = read_rows(path)
    failures = []
    gaps = contiguous_ticks(rows)
    if gaps:
        failures.append(f"ticks are not contiguous, first gap before tick {gaps[0]}")
    column = koshizuka_oka_column * particle_scale(rows) if rows else koshizuka_oka_column
    if column != koshizuka_oka_column:
        print(f"  column {column:.3f} m wide at a particle spacing of {2000.0 * float(rows[0]['radius_m']):.1f} mm")
    for column_time, measured in koshizuka_oka_front:
        time_s = reference_time(column_time, column)
        front = front_at(rows, time_s)
        if front is None:
            failures.append(f"the trace does not reach {time_s:.3f} s")
            continue
        simulated = front / column
        gap = relative_gap(simulated, measured)
        print(f"  t {time_s:.3f} s: front {simulated:.3f} a, Koshizuka and Oka {measured:.3f} a, off {gap * 100:.1f} %")
        if gap > water_front_tolerance:
            failures.append(f"at {time_s:.3f} s the front is {simulated:.3f} a, {gap * 100:.1f} % from {measured:.3f} a")
    for message in failures:
        print(f"  FAIL {message}")
    print(f"dam water {path.name}: {len(failures)} failures: {'PASS' if rows and not failures else 'FAIL'}")
    return bool(rows) and not failures


def huppert_front(time_s):
    return huppert_coefficient * (gravity * huppert_area ** 3 * time_s / (3.0 * huppert_kinematic_viscosity)) ** 0.2


def check_viscous_dam(path, water_path):
    rows = read_rows(path)
    failures = []
    gaps = contiguous_ticks(rows)
    if gaps:
        failures.append(f"ticks are not contiguous, first gap before tick {gaps[0]}")
    window = [row for row in rows if huppert_window_s[0] <= float(row["time_s"]) <= huppert_window_s[1]]
    if not window or float(window[-1]["time_s"]) < huppert_window_s[1] - 0.05:
        failures.append(f"the trace does not cover {huppert_window_s[0]} to {huppert_window_s[1]} s")
    worst = 0.0
    for row in window:
        time_s = float(row["time_s"])
        front = float(row["front_m"]) + float(row["radius_m"])
        gap = relative_gap(front, huppert_front(time_s))
        worst = max(worst, gap)
    for time_s in (3.0, 5.0, 7.5, 10.0):
        front = front_at(rows, time_s)
        if front is not None:
            print(f"  t {time_s:.1f} s: front {front:.4f} m, Huppert {huppert_front(time_s):.4f} m")
    if worst > viscous_front_tolerance:
        failures.append(f"the front strays {worst * 100:.1f} % from Huppert's law inside the window, over {viscous_front_tolerance * 100:.0f} %")

    water = read_rows(water_path)
    span = (reference_time(koshizuka_oka_front[0][0]), reference_time(koshizuka_oka_front[-1][0]))
    viscous_start, viscous_end = front_at(rows, span[0]), front_at(rows, span[1])
    water_start, water_end = front_at(water, span[0]), front_at(water, span[1])
    if None in (viscous_start, viscous_end, water_start, water_end):
        failures.append("the water and viscous traces do not both cover the comparison span")
    else:
        viscous_rate = (viscous_end - viscous_start) / (span[1] - span[0])
        water_rate = (water_end - water_start) / (span[1] - span[0])
        print(f"  front speed over {span[0]:.3f} to {span[1]:.3f} s: viscous {viscous_rate:.4f} m/s, water {water_rate:.4f} m/s")
        if viscous_rate >= water_rate:
            failures.append(f"the viscous front advances at {viscous_rate:.4f} m/s, not slower than water's {water_rate:.4f} m/s")
    for message in failures:
        print(f"  FAIL {message}")
    print(f"dam viscous {path.name}: worst {worst * 100:.1f} % from Huppert, {len(failures)} failures: {'PASS' if rows and not failures else 'FAIL'}")
    return bool(rows) and not failures


def command_dam(args):
    if args.liquid == "water":
        found = traces(args.scenario, particle_suffix)
        if not found:
            print(f"dam: no {particle_suffix} under {bench_dir(args.scenario)}")
            return 1
        return 0 if check_water_dam(found[-1]) else 1
    water = traces(dam_probe_scenario, particle_suffix)
    if not water:
        print(f"dam: no {particle_suffix} under {bench_dir(dam_probe_scenario)}")
        return 1
    viscous = traces(viscous_probe_scenario, particle_suffix)
    if not viscous:
        print(f"dam: no {particle_suffix} under {bench_dir(viscous_probe_scenario)}")
        return 1
    return 0 if check_viscous_dam(viscous[-1], water[-1]) else 1


def newest(scenario, suffix):
    found = traces(scenario, suffix)
    if not found:
        print(f"no {suffix} under {bench_dir(scenario)}")
        return None
    return found[-1]


def mean(values):
    return sum(values) / len(values) if values else float("nan")


def check_bodies(body_path, particle_path, still_path, liquid_density, crate_density):
    bodies = read_rows(body_path)
    particles = {int(row["tick"]): row for row in read_rows(particle_path)}
    still = {int(row["tick"]): row for row in read_rows(still_path)}
    failures = []
    if not bodies:
        print(f"bodies {body_path.name}: no body rows: FAIL")
        return False
    gaps = contiguous_ticks(bodies)
    if gaps:
        failures.append(f"body ticks are not contiguous, first gap before tick {gaps[0]}")

    radius = float(next(iter(particles.values()))["radius_m"])
    scale = 2.0 * radius / lab_spacing
    width, height, depth = (side * scale for side in crate_size)
    volume = width * height * depth
    tank_area = crate_tank_area * scale * scale
    window_s = crate_window_s * math.sqrt(scale)
    end = float(bodies[-1]["time_s"])
    window = [row for row in bodies if float(row["time_s"]) >= end - window_s and int(row["tick"]) in particles]
    if not window:
        failures.append("no body rows inside the judging window share a tick with the particle trace")
    if scale != 1.0:
        print(f"  crate {width:.3f} x {height:.3f} x {depth:.3f} m in a {tank_area:.3f} m2 tank at a particle spacing of {2000.0 * radius:.1f} mm")

    floats = crate_density < liquid_density
    expected_submerged = min(crate_density / liquid_density, 1.0)
    submersions = []
    for row in window:
        surface = float(particles[int(row["tick"])]["free_level_m"]) + radius
        bottom = float(row["center_y_m"]) - height * 0.5
        submersions.append(min(max((surface - bottom) / height, 0.0), 1.0))
    submersion = mean(submersions)
    buoyant_volume = mean([float(row["impulse_y_n_s"]) for row in window]) / (liquid_density * gravity * (1.0 / 60.0))
    print(f"  submersion over the last {window_s:.1f} s: {submersion:.4f} (expected {expected_submerged:.4f}); buoyancy-implied submerged volume {buoyant_volume:.3e} m3 of {volume:.3e} m3")

    if floats:
        if relative_gap(submersion, expected_submerged) > submersion_tolerance:
            failures.append(f"the crate floats {submersion:.4f} submerged, {relative_gap(submersion, expected_submerged) * 100:.1f} % from {expected_submerged:.4f}")
    else:
        last = bodies[-1]
        rest_gap = float(last["center_y_m"]) - height * 0.5
        speed = math.sqrt(sum(float(last[f"velocity_{axis}_m_s"]) ** 2 for axis in "xyz"))
        print(f"  final bottom {rest_gap * 1000:.2f} mm above the floor, speed {speed:.4f} m/s")
        if rest_gap > sunk_floor_gap * scale or speed > sunk_rest_speed * math.sqrt(scale):
            failures.append(f"the crate did not come to rest on the floor: bottom {rest_gap * 1000:.2f} mm up, speed {speed:.4f} m/s")

    levels = [float(particles[int(row["tick"])]["free_level_m"]) - float(still[int(row["tick"])]["free_level_m"]) for row in window if int(row["tick"]) in still]
    if not levels:
        failures.append("the still-water twin does not cover the judging window")
    else:
        displaced = mean(levels) * tank_area
        expected_displaced = volume * expected_submerged
        gap = relative_gap(displaced, expected_displaced)
        print(f"  displaced volume {displaced:.4e} m3 against {expected_displaced:.4e} m3, off {gap * 100:.1f} %")
        if gap > displacement_tolerance:
            failures.append(f"the displaced volume is {gap * 100:.1f} % from {expected_displaced:.4e} m3")

    for message in failures:
        print(f"  FAIL {message}")
    print(f"bodies {body_path.name}: {len(bodies)} rows, {len(failures)} failures: {'PASS' if not failures else 'FAIL'}")
    return not failures


def command_bodies(args):
    body_path = newest(args.scenario, body_suffix)
    particle_path = newest(args.scenario, particle_suffix)
    still_path = newest(args.still_scenario, particle_suffix)
    if None in (body_path, particle_path, still_path):
        return 1
    return 0 if check_bodies(body_path, particle_path, still_path, liquid_densities[args.liquid], args.crate_density) else 1


def check_wake(body_path, particle_path, still_path):
    bodies = read_rows(body_path)
    particles = {int(row["tick"]): row for row in read_rows(particle_path)}
    still = {int(row["tick"]): row for row in read_rows(still_path)}
    failures = []
    if not bodies:
        print(f"wake {body_path.name}: no body rows: FAIL")
        return False
    if len(particles) < wake_ticks:
        failures.append(f"the particle trace holds {len(particles)} of the tow's {wake_ticks} ticks")
    start = float(bodies[0]["time_s"])
    towed = [row for row in bodies if float(row["time_s"]) - start >= wake_settle_s]
    if not towed:
        failures.append(f"the tow is shorter than {wake_settle_s} s")
    opposing = [row for row in towed if float(row["impulse_x_n_s"]) * float(row["velocity_x_m_s"]) < 0.0]
    mean_drag = mean([float(row["impulse_x_n_s"]) for row in towed]) * 60.0
    mean_velocity = mean([float(row["velocity_x_m_s"]) for row in towed])
    print(f"  drag opposes the tow on {len(opposing)} of {len(towed)} ticks after {wake_settle_s} s, mean {mean_drag:.4e} N")
    if not towed or mean_drag * mean_velocity >= 0.0:
        failures.append(f"the mean drag {mean_drag:.4e} N does not oppose the tow at mean {mean_velocity:.4e} m/s")

    ratios = []
    for row in towed:
        tick = int(row["tick"])
        if tick in particles and tick in still:
            ratios.append(float(particles[tick]["free_relief_m"]) / max(float(still[tick]["free_relief_m"]), 1e-9))
    ratio = mean(ratios)
    print(f"  free-surface relief {ratio:.2f} x the still-water relief at the same ticks")
    if not ratios or ratio < wake_relief_ratio:
        failures.append(f"the wake relief is {ratio:.2f} x still water, under {wake_relief_ratio}")

    for message in failures:
        print(f"  FAIL {message}")
    print(f"wake {body_path.name}: {len(failures)} failures: {'PASS' if not failures else 'FAIL'}")
    return not failures


def command_wake(args):
    body_path = newest(wake_scenario, body_suffix)
    particle_path = newest(wake_scenario, particle_suffix)
    still_path = newest(crate_still_scenario, particle_suffix)
    if None in (body_path, particle_path, still_path):
        return 1
    return 0 if check_wake(body_path, particle_path, still_path) else 1


def bump_depth(bed):
    shift = bed - bump_outflow_depth - bump_discharge ** 2 / (2.0 * gravity * bump_outflow_depth ** 2)
    depth = bump_outflow_depth - bed
    for _ in range(100):
        residual = depth ** 3 + shift * depth ** 2 + bump_discharge ** 2 / (2.0 * gravity)
        depth -= residual / (3.0 * depth ** 2 + 2.0 * shift * depth)
    return depth


def profiles_by_tick(rows):
    by_tick = {}
    for row in rows:
        by_tick.setdefault(int(row["tick"]), []).append(row)
    return by_tick


def check_ledger(rows, failures):
    gaps = contiguous_ticks(rows)
    if gaps:
        failures.append(f"heightfield ticks are not contiguous, first gap before tick {gaps[0]}")
    first = rows[0]
    base = int(first["volume_units"]) - int(first["inflow_units"]) + int(first["outflow_units"])
    for row in rows:
        closing = base + int(row["inflow_units"]) - int(row["outflow_units"])
        if int(row["volume_units"]) != closing:
            failures.append(f"tick {row['tick']}: {row['volume_units']} depth units held but the edges close at {closing}")
            break
    negative = max(int(row["negative_cells"]) for row in rows)
    courant = max(float(row["courant"]) for row in rows)
    print(f"  {len(rows)} ticks, worst Courant number {courant:.4f}, most negative cells {negative}")
    if negative:
        failures.append(f"{negative} cells went below zero depth")
    if courant > courant_limit:
        failures.append(f"the Courant number reached {courant:.4f}, over {courant_limit}")


def check_bump(rows, profiles, failures):
    final = profiles[max(profiles)]
    worst = 0.0
    worst_x = 0.0
    for sample in final:
        bed = float(sample["bed_m"])
        expected = bump_depth(bed)
        gap = relative_gap(float(sample["depth_m"]), expected)
        if gap > worst:
            worst, worst_x = gap, float(sample["x_m"])
    flow = max(relative_gap(float(sample["discharge_m2_s"]), bump_discharge) for sample in final)
    print(f"  tick {max(profiles)}: depth worst {worst * 100:.3f} % from Bernoulli at x = {worst_x:.2f} m, discharge worst {flow * 100:.3f} % from {bump_discharge}")
    if worst > bump_tolerance:
        failures.append(f"the steady depth is {worst * 100:.2f} % from the analytic solution at x = {worst_x:.2f} m")
    if flow > bump_tolerance:
        failures.append(f"the steady discharge is {flow * 100:.2f} % from {bump_discharge} m2/s")


def pool_level(samples):
    pool = [float(s["bed_m"]) + float(s["depth_m"]) for s in samples if float(s["x_m"]) < spill_pool_end]
    return mean(pool)


def check_basin(rows, profiles, failures):
    spilled = next((row for row in rows if int(row["outflow_units"]) > 0), None)
    if spilled is None:
        failures.append("the basin never spilled")
        return
    spill_tick = int(spilled["tick"])
    before = [tick for tick in profiles if tick <= spill_tick]
    level_at_spill = pool_level(profiles[max(before)]) if before else 0.0
    final_level = pool_level(profiles[max(profiles)])
    end = float(rows[-1]["time_s"])
    window = [row for row in rows if float(row["time_s"]) >= end - spill_rate_window_s]
    rate = (float(window[-1]["outflow_m3"]) - float(window[0]["outflow_m3"])) / (float(window[-1]["time_s"]) - float(window[0]["time_s"]))
    print(f"  first outflow at tick {spill_tick}, pool level {level_at_spill:.4f} m before it, final level {final_level:.4f} m against the {spill_rim} m rim, outflow {rate:.5f} m3/s over the last {spill_rate_window_s} s")
    if level_at_spill < spill_rim - spill_level_tolerance:
        failures.append(f"outflow began with the pool at {level_at_spill:.4f} m, below the rim")
    if final_level < spill_rim - spill_level_tolerance or final_level > spill_rim + spill_head_limit:
        failures.append(f"the pool settled at {final_level:.4f} m, not at the {spill_rim} m rim")
    if relative_gap(rate, spill_inflow) > spill_rate_tolerance:
        failures.append(f"the spill carries {rate:.5f} m3/s against the {spill_inflow} m3/s spring")


def check_conserve(rows, profiles, failures):
    duration = float(rows[-1]["time_s"]) - float(rows[0]["time_s"])
    first = float(rows[0]["volume_m3"])
    drift = relative_gap(float(rows[-1]["volume_m3"]), first)
    motion = max(abs(float(sample["discharge_m2_s"])) for samples in profiles.values() for sample in samples)
    settled = max(abs(float(sample["discharge_m2_s"])) for sample in profiles[max(profiles)])
    print(f"  {duration:.1f} s simulated, volume drift {drift:.3e}, peak discharge {motion:.4e} m2/s, {settled:.4e} m2/s at the end")
    if duration < conserve_duration_s - 1.0:
        failures.append(f"only {duration:.1f} s were simulated, under {conserve_duration_s}")
    if drift > conserve_tolerance:
        failures.append(f"the volume drifted {drift:.3e}, over {conserve_tolerance}")
    if motion < conserve_motion:
        failures.append(f"the basin stopped moving ({motion:.3e} m2/s), so the run did not exercise the flux")


def check_rest(rows, profiles, failures):
    motion = 0.0
    tilt = 0.0
    for samples in profiles.values():
        for sample in samples:
            motion = max(motion, abs(float(sample["discharge_m2_s"])))
            if float(sample["depth_m"]) > 0.0:
                tilt = max(tilt, abs(float(sample["bed_m"]) + float(sample["depth_m"]) - rest_level))
    print(f"  peak discharge {motion:.3e} m2/s, worst wet surface {tilt:.3e} m from {rest_level} m")
    if motion > rest_tolerance:
        failures.append(f"the lake at rest moved, peak discharge {motion:.3e} m2/s")
    if tilt > rest_tolerance:
        failures.append(f"the lake at rest is not flat, {tilt:.3e} m off")


def command_heightfield(args):
    scenario = heightfield_scenarios[args.case]
    ledger_path = newest(scenario, heightfield_suffix)
    profile_path = newest(scenario, profile_suffix)
    if None in (ledger_path, profile_path):
        return 1
    rows = read_rows(ledger_path)
    profiles = profiles_by_tick(read_rows(profile_path))
    failures = []
    if not rows or not profiles:
        print(f"heightfield {ledger_path.name}: empty trace: FAIL")
        return 1
    check_ledger(rows, failures)
    {"bump": check_bump, "basin": check_basin, "conserve": check_conserve, "rest": check_rest}[args.case](rows, profiles, failures)
    for message in failures:
        print(f"  FAIL {message}")
    print(f"heightfield {args.case} {ledger_path.name}: {len(failures)} failures: {'PASS' if not failures else 'FAIL'}")
    return 0 if not failures else 1


def series_by_liquid(rows):
    by_liquid = {}
    for row in rows:
        by_liquid.setdefault(row["liquid"], []).append(row)
    for series in by_liquid.values():
        series.sort(key=lambda row: int(row["tick"]))
    return by_liquid


def last_open_run(series):
    opened = [index for index, row in enumerate(series) if row["active"] == "1"]
    if not opened:
        return None
    last = opened[-1]
    first = last
    while first > 0 and series[first - 1]["active"] == "1":
        first -= 1
    return first, last


def exchange_closure(series):
    def held(row):
        return int(row["heightfield_units"]) + int(row["particle_units"])
    def edge(row):
        return int(row["inflow_units"]) - int(row["outflow_units"]) - int(row.get("overflowed_units") or 0)
    start = held(series[0]) - edge(series[0])
    return max(abs(held(row) - start - edge(row)) / max(start + edge(row), 1) for row in series)


def check_exchange(rows, failures, edges_only=True, exchanged=None):
    gaps = contiguous_ticks(rows)
    if gaps:
        failures.append(f"exchange ticks are not contiguous, first gap at {gaps[0]}")
    for liquid, series in series_by_liquid(rows).items():
        peak = max(int(row["particles"]) for row in series)
        emitted = int(series[-1]["emitted"])
        absorbed = int(series[-1]["absorbed"])
        opened = sum(1 for a, b in zip(series, series[1:]) if a["active"] == "0" and b["active"] == "1")
        if edges_only:
            worst = exchange_closure(series)
            print(f"  {liquid}: {len(series)} ticks, closure worst {worst:.3e} (limit {exchange_closure_limit}), peak particles {peak} (budget {particle_budget}), emitted {emitted}, absorbed {absorbed}, opened {opened}x")
            if worst > exchange_closure_limit:
                failures.append(f"{liquid}: volume closes to {worst:.3e}, over {exchange_closure_limit}")
        else:
            print(f"  {liquid}: {len(series)} ticks, peak particles {peak} (budget {particle_budget}), emitted {emitted}, absorbed {absorbed}, opened {opened}x")
        if peak > particle_budget:
            failures.append(f"{liquid}: {peak} particles, over the budget of {particle_budget}")
        if exchanged is not None and liquid not in exchanged:
            continue
        if emitted == 0:
            failures.append(f"{liquid}: no particles were emitted")
        if absorbed == 0:
            failures.append(f"{liquid}: no particles were absorbed")
        run = last_open_run(series)
        left = [row for row in series[run[1] + 1:] if int(row["particles"]) != 0] if run else []
        if left:
            failures.append(f"{liquid}: {left[0]['particles']} particles remain at tick {left[0]['tick']}, after the region closed")


def report_quiet(rows, scale):
    mean_limit = exchange_quiet_mean * math.sqrt(scale)
    body_limit = exchange_quiet_body * math.sqrt(scale)
    for liquid, series in series_by_liquid(rows).items():
        run = last_open_run(series)
        if run is None:
            print(f"  {liquid}: the region never opened, so there is no quiet window")
            continue
        first, last = run
        open_run = series[first:last + 1]
        window = open_run[-exchange_quiet_ticks:]
        speeds = [float(row["mean_particle_speed_m_s"]) for row in window]
        bodies = [float(row["peak_body_speed_m_s"]) for row in window]
        lowest = min(float(row["mean_particle_speed_m_s"]) for row in open_run)
        closed = f"closed after tick {series[last]['tick']}" if last + 1 < len(series) else "was still open when the trace ended"
        print(f"  {liquid}: open for {len(open_run)} ticks from tick {open_run[0]['tick']}; over its last {len(window)} open ticks the mean particle speed is {mean(speeds):.3f} m/s (peak {max(speeds):.3f}, lowest while open {lowest:.3f}) against the quiet limit {mean_limit:.3f} m/s, {mean(speeds) / mean_limit:.2f} of it; peak body speed {max(bodies):.4f} against {body_limit:.3f} m/s; the region {closed}")


def report_deposit(row, reference=None, pool=None):
    if "deposit_level_m" not in row:
        print("      this trace predates the deposit columns")
        return
    level = float(row["deposit_level_m"])
    parts = [
        f"relief {float(row['deposit_relief_m']) * millimeters_per_meter:.2f} mm over its wet region cells",
        f"{float(row['deposit_clear_relief_m']) * millimeters_per_meter:.2f} mm over cells no body covers",
        f"a filled level of {level * millimeters_per_meter:.2f} mm",
    ]
    if reference is not None:
        parts.append(f"{(level - reference) * millimeters_per_meter:+.2f} mm from the region's free level")
    if pool is not None:
        parts.append(f"{(level - pool) * millimeters_per_meter:+.2f} mm from the outside strip's mean on the last judged open tick")
    if "deposit_band_cells" in row:
        banded = int(row["deposit_band_cells"])
        region = float(row["deposit_region_mean_m"])
        if banded > 0:
            band = float(row["deposit_band_mean_m"])
            parts.append(f"before levelling the region's mean surface stands {(region - band) * millimeters_per_meter:+.2f} mm from the mean over its {banded} band cells, and the filled level {(level - band) * millimeters_per_meter:+.2f} mm")
        else:
            parts.append(f"no band cells (walled region), region mean surface {region * millimeters_per_meter:.2f} mm before levelling")
    print(f"      the close after tick {row['tick']} deposits {', '.join(parts)} (reported)")


def check_nonfinite(rows, expected, failures):
    for liquid, series in series_by_liquid(rows).items():
        if "nonfinite" not in series[-1]:
            print(f"  {liquid}: this trace predates the nonfinite column")
            continue
        absorbed = int(series[-1]["nonfinite"])
        print(f"  {liquid}: {absorbed} particles absorbed from a non-finite position (expected {expected})")
        if absorbed != expected:
            failures.append(f"{liquid}: {absorbed} particles absorbed from a non-finite position, not {expected}")
        if expected > 0 and exchange_closure(series) != 0:
            failures.append(f"{liquid}: volume does not close exactly with non-finite particles absorbed")


def command_exchange(args):
    path = newest(args.scenario, exchange_suffix)
    if path is None:
        return 1
    rows = read_rows(path)
    if not rows:
        print(f"exchange {path.name}: empty trace: FAIL")
        return 1
    failures = []
    check_exchange(rows, failures)
    check_nonfinite(rows, args.nonfinite, failures)
    if args.runs > 1:
        check_identical_runs(args.scenario, ("exchange", "heightfield", "particles"), args.runs, failures)
    for series in series_by_liquid(rows).values():
        for _, last in open_runs(series):
            if last is not None:
                report_deposit(series[last])
    particles = traces(args.scenario, particle_suffix)
    if particles:
        report_quiet(rows, particle_scale(read_rows(particles[-1])))
    for message in failures:
        print(f"  FAIL {message}")
    print(f"exchange {path.name}: {len(failures)} failures: {'PASS' if not failures else 'FAIL'}")
    return 0 if not failures else 1


def check_game_tank(path, failures):
    rows = read_rows(path)
    tank = measure_tank(rows)
    settled = tank["settled"]
    if settled is None:
        failures.append(f"{path.name}: the tank trace ends before {tank_settle_time_s} s")
        return
    radius = float(settled["radius_m"])
    relief = float(settled["surface_relief_m"]) / radius
    free_columns = (game_tank_columns // 2 - 2) ** 2
    print(f"  tank {path.name}: spacing {2000.0 * radius:.1f} mm, {settled['particles']} particles, interior density off {tank['worst_mean']:.4f} and peak over by {tank['worst_max']:.4f} (limit {tank_density_tolerance}), relief {relief:.3f} radii at {float(settled['time_s']):.3f} s (limit {game_relief_radii}, the 5 mm lab default's on {game_tank_columns} columns), escaped {tank['escaped']}")
    if abs(2.0 * radius - game_spacing) > 1e-9:
        failures.append(f"{path.name}: the tank ran at a spacing of {2000.0 * radius:.1f} mm, not the game level's {game_spacing * 1000.0:.1f} mm")
    if int(settled["free_columns"]) != free_columns:
        failures.append(f"{path.name}: {settled['free_columns']} interior columns hold water where a tank {game_tank_columns} particles wide has {free_columns}, so the relief limit does not apply")
    if max(tank["worst_mean"], tank["worst_max"]) > tank_density_tolerance:
        failures.append(f"{path.name}: density strays {max(tank['worst_mean'], tank['worst_max']):.4f} from rest, over {tank_density_tolerance}")
    if relief > game_relief_radii:
        failures.append(f"{path.name}: relief {relief:.3f} radii, over {game_relief_radii}")
    if tank["escaped"]:
        failures.append(f"{path.name}: {tank['escaped']} particles escaped")


def check_game_exchange(path, failures):
    rows = read_rows(path)
    if not rows:
        failures.append(f"{path.name}: empty exchange trace")
        return
    check_exchange(rows, failures)
    for liquid, series in series_by_liquid(rows).items():
        run = last_open_run(series)
        closure = exchange_closure(series)
        if run is None:
            failures.append(f"{liquid}: the region never opened")
        elif run[1] + 1 >= len(series):
            failures.append(f"{liquid}: the region was still open when the trace ended")
        else:
            print(f"  exchange {path.name}: {liquid} closed after tick {series[run[1]]['tick']}")
        if closure != 0.0:
            failures.append(f"{liquid}: volume closes to {closure:.3e}, not exactly")


def command_game(args):
    paths = {
        "tank": newest(game_scenarios["tank"], particle_suffix),
        "dam": newest(game_scenarios["dam"], particle_suffix),
        "crate bodies": newest(game_scenarios["crate"], body_suffix),
        "crate particles": newest(game_scenarios["crate"], particle_suffix),
        "still": newest(game_scenarios["still"], particle_suffix),
        "exchange": newest(game_scenarios["exchange"], exchange_suffix),
    }
    if None in paths.values():
        return 1
    failures = []
    check_game_tank(paths["tank"], failures)
    if not check_water_dam(paths["dam"]):
        failures.append(f"{paths['dam'].name}: the dam front is not within {water_front_tolerance * 100.0:.0f} % of Koshizuka and Oka")
    if not check_bodies(paths["crate bodies"], paths["crate particles"], paths["still"], liquid_densities["water"], game_crate_density):
        failures.append(f"{paths['crate bodies'].name}: the {game_crate_density:.0f} kg/m3 crate does not float and displace within {submersion_tolerance * 100.0:.0f} %")
    check_game_exchange(paths["exchange"], failures)
    for message in failures:
        print(f"  FAIL {message}")
    print(f"game: {len(failures)} failures: {'PASS' if not failures else 'FAIL'}")
    return 0 if not failures else 1


def courant_after_close(scenario):
    exchange = newest(scenario, exchange_suffix)
    heightfield = newest(scenario, heightfield_suffix)
    if exchange is None or heightfield is None:
        return {}
    surface = series_by_liquid(read_rows(heightfield))
    found = {}
    for liquid, series in series_by_liquid(read_rows(exchange)).items():
        run = last_open_run(series)
        if run is None or run[1] + 1 >= len(series):
            continue
        closed = int(series[run[1]]["tick"])
        after = [float(row["courant"]) for row in surface.get(liquid, []) if int(row["tick"]) > closed]
        if after:
            found[liquid] = (closed, max(after))
    return found


def check_border(scenario, closed_scenario, failures):
    paths = [newest(scenario, suffix) for suffix in (border_suffix, exchange_suffix, particle_suffix)]
    if any(path is None for path in paths):
        failures.append(f"{scenario} is missing a border, exchange or particle trace")
        return
    borders, exchanges, particles = (series_by_liquid(read_rows(path)) for path in paths)
    closes = courant_after_close(scenario)
    twin = courant_after_close(closed_scenario)
    for liquid, series in exchanges.items():
        run = last_open_run(series)
        if run is None:
            failures.append(f"{liquid}: the region never opened")
            continue
        first, last = run
        radius = float(particles[liquid][0]["radius_m"])
        calm = {int(row["tick"]) for row in series[first:last + 1][-exchange_quiet_ticks:]}
        judged = [row for row in borders.get(liquid, []) if int(row["pairs"]) > 0]
        if not judged:
            failures.append(f"{liquid}: the border judged no pair of cells while the region was open")
            continue
        opening = judged[0]
        print(f"  {liquid}: first judged at tick {opening['tick']} with the region {(float(opening['inside_m']) - float(opening['outside_m'])) * millimeters_per_meter:+.2f} mm against the pool over {opening['pairs']} pairs")
        window = [row for row in judged if int(row["tick"]) in calm]
        if not window:
            failures.append(f"{liquid}: the border judged no pair of cells over the last {len(calm)} open ticks")
            continue
        outside = {int(row["tick"]): float(row["outside_m"]) for row in window}
        level = [abs(float(row["inside_m"]) - float(row["outside_m"])) for row in window]
        free = [abs(float(row["free_level_m"]) + radius - outside[int(row["tick"])]) for row in particles[liquid] if int(row["tick"]) in outside and int(row["free_columns"]) > 0]
        crossed = [int(row["crossed_in"]) + int(row["crossed_out"]) for row in window]
        skipped = max(int(row["skipped"]) for row in judged)
        pair = max(float(row["worst_gap_m"]) for row in window)
        print(f"    calm window: ticks {min(calm)} to {max(calm)}, {len(window)} judged")
        print(f"    region level against the pool: mean {mean(level) * millimeters_per_meter:.2f} mm, worst {max(level) * millimeters_per_meter:.2f} mm (limit one radius, {radius * millimeters_per_meter:.2f} mm)")
        print(f"    free surface against the pool: mean {mean(free) * millimeters_per_meter:.2f} mm, worst {max(free, default=float('nan')) * millimeters_per_meter:.2f} mm over {len(free)} ticks (same limit)")
        print(f"    worst single pair {pair * millimeters_per_meter:.2f} mm, {(crossed[-1] - crossed[0]) / max(len(window) - 1, 1):.2f} particles crossing a tick, {int(window[-1]['crossed_in'])} in and {int(window[-1]['crossed_out'])} out so far, at most {skipped} pairs skipped under a body (reported)")
        if "region_gap_m" in window[0]:
            followed = [int(row["followed_in"]) + int(row["followed_out"]) for row in window]
            gaps = [float(row["region_gap_m"]) for row in window]
            print(f"    level following: {(followed[-1] - followed[0]) / max(len(window) - 1, 1):.2f} of those a tick, {int(window[-1]['followed_in'])} in and {int(window[-1]['followed_out'])} out so far; the region's volume level stands {mean(gaps) * millimeters_per_meter:+.2f} mm mean, worst {max(gaps, key=abs) * millimeters_per_meter:+.2f} mm from the pool beside it (reported)")
        if "rim_top_m" in window[0]:
            interior = {int(row["tick"]): float(row["free_level_m"]) for row in particles[liquid] if int(row["free_columns"]) > 0}
            step = [float(row["rim_top_m"]) - float(row["inner_top_m"]) for row in window]
            rim = [float(row["rim_top_m"]) - interior[int(row["tick"])] for row in window if int(row["tick"]) in interior]
            print(f"    wall step: the rim cells' highest particle stands {mean(step) * millimeters_per_meter:+.2f} mm mean (worst {max(step, key=abs) * millimeters_per_meter:+.2f} mm) from the strip's innermost cells, and {mean(rim) * millimeters_per_meter:+.2f} mm mean from the interior free level; a quarter radius is {radius * 0.25 * millimeters_per_meter:.2f} mm (reported)")
        if "corner_top_m" in window[0]:
            corner = [float(row["corner_top_m"]) - float(row["inner_top_m"]) for row in window]
            print(f"    corner step: the four corner cells' highest particles stand {mean(corner) * millimeters_per_meter:+.2f} mm mean (worst {max(corner, key=abs) * millimeters_per_meter:+.2f} mm) from the strip's innermost cells (reported)")
        if max(level) > radius:
            failures.append(f"{liquid}: the region stands {max(level) * millimeters_per_meter:.2f} mm from the pool, over one radius of {radius * millimeters_per_meter:.2f} mm")
        if not free:
            failures.append(f"{liquid}: no free column was measured over the calm window")
        elif max(free) > radius:
            failures.append(f"{liquid}: the region's free surface stands {max(free) * millimeters_per_meter:.2f} mm from the pool, over one radius of {radius * millimeters_per_meter:.2f} mm")
        if liquid not in closes:
            failures.append(f"{liquid}: the region was still open when the trace ended")
            continue
        closed, peak = closes[liquid]
        free_levels = [float(row["free_level_m"]) + radius for row in particles[liquid] if int(row["tick"]) in calm and int(row["free_columns"]) > 0]
        report_deposit(series[last], mean(free_levels) if free_levels else None, outside[max(outside)])
        compared = f" against {twin[liquid][1]:.6f} in {closed_scenario} (closed after tick {twin[liquid][0]})" if liquid in twin else f"; {closed_scenario} has no closed region"
        print(f"    closed after tick {closed}; peak heightfield Courant afterwards {peak:.6f}{compared} (reported: the walled twin's pool stands still while its region is open, so an exchanging border, which moves pool water all through the open phase, is not judged against it; a body's close is judged by release's level step)")


def command_border(args):
    failures = []
    check_border(args.scenario, args.closed_scenario, failures)
    for message in failures:
        print(f"  FAIL {message}")
    print(f"border {args.scenario}: {len(failures)} failures: {'PASS' if not failures else 'FAIL'}")
    return 0 if not failures else 1


def open_runs(series):
    runs = []
    first = None
    for index, row in enumerate(series):
        active = row["active"] == "1"
        if active and first is None:
            first = index
        if not active and first is not None:
            runs.append((first, index - 1))
            first = None
    if first is not None:
        runs.append((first, None))
    return runs


def release_footprints(bodies, tick, line_z):
    spans = []
    for series in bodies.values():
        row = series.get(tick)
        if row is None:
            continue
        side = math.sqrt(float(row["footprint_m2"]))
        if abs(float(row["center_z_m"]) - line_z) <= side * 0.5:
            spans.append((float(row["center_x_m"]) - side * 0.5, float(row["center_x_m"]) + side * 0.5))
    return spans


def clear_of(x, spans, margin):
    return not any(lo - margin <= x <= hi + margin for lo, hi in spans)


def release_level(close, until, reference, radius, bodies, profiles, region, cell, line_z, failures):
    worst = 0.0
    window = exchange_quiet_ticks
    levels = {}
    dry = []
    for name, series in bodies.items():
        sampled = {int(row["sampled_tick"]): float(row["surface_m"]) for row in series.values() if float(row["depth_m"]) > 0.0}
        after = [sampled[tick] for tick in range(close, min(close + window, until)) if tick in sampled]
        around = [sampled[tick] for tick in range(close - window, min(close + window, until)) if tick in sampled]
        if not after:
            if any(tick in series for tick in range(close + 1, min(close + window, until))):
                dry.append(name)
            continue
        gaps = [abs(level - reference) for level in after]
        seam = max((abs(b - a) for a, b in zip(around, around[1:])), default=0.0)
        worst = max(worst, max(gaps))
        levels[name] = mean(after)
        swing = after[:release_swing_ticks]
        print(f"      {name}: level sampled beside it over the next {len(after)} ticks stands {mean(gaps) * millimeters_per_meter:.2f} mm mean, {max(gaps) * millimeters_per_meter:.2f} mm worst from the region's free level; largest tick-to-tick step within {window} ticks of the close {seam * millimeters_per_meter:.2f} mm; it swings {(max(swing) - min(swing)) * millimeters_per_meter:.2f} mm over the first {len(swing)} sampled ticks after the close (reported)")
    for name in dry:
        failures.append(f"{name}: reads no liquid beside it over the {window} ticks after the close after tick {close}, while {sorted(levels) or 'no other body'} read the pool")
    if len(levels) > 1:
        apart = max(levels.values()) - min(levels.values())
        print(f"      the bodies' sampled levels agree within {apart * millimeters_per_meter:.2f} mm of each other (limit one radius, {radius * millimeters_per_meter:.2f} mm)")
        if apart > radius:
            failures.append(f"the bodies sample levels {apart * millimeters_per_meter:.2f} mm apart after the close after tick {close}, over one radius")
    later = sorted(tick for tick in profiles if close < tick < until)
    if not later:
        print("      no profile row lies between the close and the next opening")
        return worst
    tick = later[0]
    covered = release_footprints(bodies, tick, line_z)
    levels = []
    for row in profiles[tick]:
        x = float(row["x_m"])
        if region[0] <= x <= region[1] and clear_of(x, covered, cell):
            levels.append(abs(float(row["bed_m"]) + float(row["depth_m"]) - reference))
    if levels:
        worst = max(worst, max(levels))
        print(f"      pool over {len(levels)} region cells clear of the bodies at tick {tick}: {mean(levels) * millimeters_per_meter:.2f} mm mean, {max(levels) * millimeters_per_meter:.2f} mm worst from the region's free level")
    return worst


def release_handed_back(scenario):
    path = newest(scenario, decision_suffix)
    handed_back = {}
    if path is None:
        return handed_back
    for row in read_rows(path):
        if row["kind"].startswith("hand_back"):
            handed_back.setdefault(row["body"], []).append(int(row["tick"]))
    return handed_back


def release_bridge(close, until, reference, deposit, bodies, handed_back):
    for name, series in bodies.items():
        back = min((tick for tick in handed_back.get(name, ()) if close < tick < until), default=None)
        last = back if back is not None else min(close + exchange_quiet_ticks, until - 1)
        rows = [series[tick] for tick in range(close + 1, last + 1) if tick in series]
        if not rows:
            continue
        stale =[row for row in rows if int(row["sampled_tick"]) <= close]
        held = "until its hand-back on tick " + str(back) if back is not None else f"over the {len(rows)} ticks after it (no hand-back traced)"
        if not stale:
            print(f"      {name}: no tick after the close after tick {close} reads a sample taken while the region was open, {held} (reported)")
            continue
        against = [("the region's free level", reference)] + ([("the filled level", deposit)] if deposit is not None else [])
        gaps = "; ".join(f"{', '.join(f'{(float(row['surface_m']) - level) * millimeters_per_meter:+.2f}' for row in stale)} mm from {label}" for label, level in against)
        reads = ", ".join(f"{row['tick']}<-{row['sampled_tick']} ({float(row['submerged']):.4f})" for row in stale)
        print(f"      {name}: {len(stale)} ticks after the close after tick {close} read a sample taken at or before it, {held}: tick<-sample (submerged) {reads}; their surfaces stand {gaps} (reported)")


def family_layout(scenario, twin):
    return {
        "bodies": release_bodies[scenario],
        "stacked": release_stacked.get(scenario, ()),
        "region": None,
        "line_z": None,
        "twin": twin,
        "weathered": False,
        "others": (),
        "floor": 0.0,
    }


def showcase_layout():
    return {
        "bodies": {"Fluid Crate": paired_crate_size, "Fluid Crate 2": paired_crate_size},
        "stacked": (),
        "region": showcase_region,
        "line_z": showcase_line_z,
        "twin": None,
        "weathered": True,
        "others": (showcase_player,),
        "floor": showcase_basin_floor,
    }


def check_release(scenario, layout, crate_density, liquid_density, failures):
    suffixes = (exchange_suffix, particle_suffix, heightfield_suffix, immersion_suffix, profile_suffix)
    paths = {suffix: newest(scenario, suffix) for suffix in suffixes}
    if None in paths.values():
        failures.append(f"{scenario} is missing an exchange, particle, heightfield, immersion or profile trace")
        return
    weathered = layout["weathered"]
    exchange_rows = read_rows(paths[exchange_suffix])
    exchanges = series_by_liquid(exchange_rows)
    liquid = next(iter(exchanges))
    check_exchange(exchange_rows, failures, edges_only=not weathered, exchanged={liquid} if weathered else None)
    for name, series in exchanges.items():
        closure = exchange_closure(series)
        if not weathered and closure != 0.0:
            failures.append(f"{name}: volume closes to {closure:.3e}, not exactly")
    series = exchanges[liquid]
    ticks = [int(row["tick"]) for row in series]
    particles = series_by_liquid(read_rows(paths[particle_suffix]))[liquid]
    radius = float(particles[0]["radius_m"])
    scale = 2.0 * radius / lab_spacing
    free = {int(row["tick"]): float(row["free_level_m"]) + radius for row in particles if int(row["free_columns"]) > 0}
    courant = {int(row["tick"]): float(row["courant"]) for row in read_rows(paths[heightfield_suffix]) if row["liquid"] == liquid}
    profiles = profiles_by_tick(read_rows(paths[profile_suffix]))
    immersed = {}
    immersion_rows = read_rows(paths[immersion_suffix])
    check_lifted(immersion_rows, failures)
    for row in immersion_rows:
        immersed.setdefault(row["body"], {})[int(row["tick"])] = row
    sizes = layout["bodies"]
    stacked = layout["stacked"]
    bodies = {name: rows for name, rows in immersed.items() if name in sizes}
    unknown = sorted(set(immersed) - set(sizes) - set(layout["others"]))
    if unknown or not bodies:
        failures.append(f"the immersion trace names {unknown or 'no body'}, where {scenario} spawns {sorted(sizes)}")
        return
    border_path = traces(scenario, border_suffix)
    border_rows = [row for row in read_rows(border_path[-1]) if int(row["pairs"]) > 0] if border_path else []
    inside = {int(row["tick"]): float(row["inside_m"]) + layout["floor"] for row in border_rows}
    outside = {int(row["tick"]): float(row["outside_m"]) + layout["floor"] for row in border_rows}

    first_profile = profiles[min(profiles)]
    cell = float(first_profile[1]["x_m"]) - float(first_profile[0]["x_m"])
    basin_area = (len(first_profile) * cell) ** 2
    lab_region = tuple(edge * scale for edge in release_region)
    region, region_z = layout["region"] or (lab_region, lab_region)
    line_z = layout["line_z"] if layout["line_z"] is not None else len(first_profile) * cell * 0.5
    ratio = min(crate_density / liquid_density, 1.0)
    floats = crate_density < liquid_density
    float_ticks = int(release_float_s * release_ticks_per_second)

    runs = open_runs(series)
    closes = [(first, last) for first, last in runs if last is not None]
    print(f"  {liquid}: particle spacing {2.0 * radius * millimeters_per_meter:.1f} mm, the region opened {len(runs)}x at ticks {[ticks[first] for first, _ in runs]} and closed {len(closes)}x after ticks {[ticks[last] for _, last in closes]}")
    if not closes:
        failures.append("the region never closed, so no body was handed back")
        return
    if runs[-1][1] is None:
        failures.append("the region was still open when the trace ended")

    spawned = {name: min(rows) for name, rows in bodies.items()}
    handed = []
    for order, (_, last) in enumerate(closes):
        earlier = ticks[closes[order - 1][1]] if order > 0 else 0
        handed.append(any(earlier < tick <= ticks[last] for tick in spawned.values()))

    peaks = []
    references = {}
    handed_back = release_handed_back(scenario)
    for order, (first, last) in enumerate(closes):
        close = ticks[last]
        until = ticks[runs[order + 1][0]] if order + 1 < len(runs) else ticks[-1] + 1
        calm = [ticks[index] for index in range(first, last + 1)][-exchange_quiet_ticks:]
        before = [free[tick] for tick in calm if tick in free]
        if not before:
            failures.append(f"no free column was measured over the last open ticks before tick {close}")
            continue
        reference = mean(before)
        references[order] = reference
        counted = [inside[tick] for tick in calm if tick in inside]
        print(f"    close after tick {close}: the region's free level over its last {len(before)} open ticks is {reference * millimeters_per_meter:.2f} mm, its counted border level {mean(counted) * millimeters_per_meter:.2f} mm")
        pooled = [outside[tick] for tick in calm if tick in outside]
        report_deposit(series[last], reference, pooled[-1] if pooled else None)
        worst = release_level(close, until, reference, radius, bodies, profiles, region, cell, line_z, failures)
        deposit = float(series[last]["deposit_level_m"]) if float(series[last].get("deposit_level_m", 0.0)) > 0.0 else None
        release_bridge(close, until, reference, deposit, bodies, handed_back)
        if worst > radius:
            failures.append(f"the level steps {worst * millimeters_per_meter:.2f} mm across the close after tick {close}, over one radius of {radius * millimeters_per_meter:.2f} mm")
        after = [courant[tick] for tick in range(close + 1, until) if tick in courant]
        if after:
            peaks.append(max(after))
            print(f"      peak heightfield Courant until the next opening {max(after):.6f}; the region stayed closed for {until - close - 1} ticks")
        if handed[order] and floats and until - close - 1 < float_ticks:
            failures.append(f"the region re-opened {until - close - 1} ticks after the close after tick {close}, inside the {float_ticks} ticks a crate handed back there must float for")

    twin = layout["twin"]
    reference_close = courant_after_close(twin) if twin else {}
    if twin and liquid not in reference_close:
        failures.append(f"{twin} has no closed region to compare the close against")
    elif twin and peaks:
        print(f"  peak heightfield Courant after a close {max(peaks):.6f} against {reference_close[liquid][1]:.6f} in {twin}")
        if max(peaks) > reference_close[liquid][1]:
            failures.append(f"the pool is disturbed more after a close, Courant {max(peaks):.6f} over {reference_close[liquid][1]:.6f} in {twin}")

    last_tick = ticks[-1]
    final = range(last_tick - float_ticks + 1, last_tick + 1)
    settled = all(row["active"] == "0" for row in series[-float_ticks:])
    if not settled:
        failures.append(f"the region is open inside the last {float_ticks} ticks, so the heightfield does not hold the bodies there")
    pool = []
    for tick in final:
        covered = release_footprints(bodies, tick, line_z)
        pool += [float(row["bed_m"]) + float(row["depth_m"]) for row in profiles.get(tick, []) if region[0] <= float(row["x_m"]) <= region[1] and clear_of(float(row["x_m"]), covered, cell)]
    expected_total = 0.0
    footprint_total = 0.0
    for name, rows in bodies.items():
        width, height, depth = (side * scale for side in sizes[name])
        volume = width * height * depth
        expected = volume * ratio
        window = [rows[tick] for tick in final if tick in rows]
        if not window:
            failures.append(f"{name}: no immersion row in the last {float_ticks} ticks")
            continue
        if name in stacked:
            if not pool:
                failures.append(f"{name}: no clear pool cell in the last {float_ticks} ticks to measure its draft from")
                continue
            draft = min(max(mean(pool) - mean([float(row["bottom_m"]) for row in window]), 0.0), height)
            expected = width * depth * draft
            print(f"  {name}: rests on another body with its bottom {draft * millimeters_per_meter:.2f} mm under the clear pool's level of {mean(pool) * millimeters_per_meter:.2f} mm")
        displaced = mean([float(row["displaced_m3"]) for row in window])
        gap = relative_gap(displaced, expected)
        expected_total += expected
        footprint_total += mean([float(row["footprint_m2"]) for row in window])
        print(f"  {name}: {width:.3f} x {height:.3f} x {depth:.3f} m at {crate_density:.0f} kg/m3; displaces {displaced * 1e3:.3f} L in the heightfield over the last {float_ticks} ticks against {expected * 1e3:.3f} L, off {gap * 100:.1f} %")
        if settled and gap > displacement_tolerance:
            failures.append(f"{name}: displaces {displaced * 1e3:.3f} L, {gap * 100:.1f} % from {expected * 1e3:.3f} L")

        strayed = [row for row in rows.values() if not (region[0] <= float(row["center_x_m"]) <= region[1] and region_z[0] <= float(row["center_z_m"]) <= region_z[1])]
        first_row, last_row = rows[min(rows)], rows[max(rows)]
        drift = math.hypot(float(last_row["center_x_m"]) - float(first_row["center_x_m"]), float(last_row["center_z_m"]) - float(first_row["center_z_m"]))
        if weathered:
            print(f"    it ends {drift * millimeters_per_meter:.1f} mm from where it was dropped, {'inside the region throughout' if not strayed else 'leaving the region at tick ' + strayed[0]['tick']} (reported)")
        elif strayed:
            failures.append(f"{name}: left the region at tick {strayed[0]['tick']}")
        for order, (_, last) in enumerate(closes):
            close = ticks[last]
            if not floats or spawned[name] > close:
                continue
            after = [rows[tick] for tick in range(close + 1, close + 1 + float_ticks) if tick in rows]
            afloat = [float(row["submerged"]) for row in after]
            off = [value for value in afloat if relative_gap(value, ratio) > submersion_tolerance]
            if afloat:
                print(f"    over the {len(afloat)} ticks after the close after tick {close} it floats {mean(afloat):.4f} submerged (from {min(afloat):.4f} to {max(afloat):.4f}) against {ratio:.4f}; {len(off)} ticks stand over {submersion_tolerance * 100:.0f} % away{'' if handed[order] else ' (reported)'}")
            if afloat:
                stored = mean([float(row["velocity_y_m_s"]) for row in after])
                lag = gravity / release_ticks_per_second * (physics_substeps - 1) / (2 * physics_substeps)
                print(f"      its stored vertical velocity over those ticks averages {stored * 100.0:.2f} cm/s, where a body held at rest by per-step impulses stores {-lag * 100.0:.2f} cm/s (reported)")
            if order in references and afloat:
                drafts = [(references[order] - float(row["bottom_m"])) / height for row in after]
                print(f"      its bottom stands {mean(drafts):.4f} of its height (from {min(drafts):.4f} to {max(drafts):.4f}) under the region's free level before that close (reported)")
            if handed[order] and (len(afloat) < float_ticks or off):
                failures.append(f"{name}: does not float within {submersion_tolerance * 100:.0f} % of {ratio:.4f} on every one of the {float_ticks} ticks after the close after tick {close}: {len(off)} of {len(afloat)} ticks are away")
        if not floats and name not in stacked:
            lifted = max(abs(float(row["bottom_m"])) for row in window)
            print(f"    over the last {len(window)} ticks its bottom stays within {lifted * millimeters_per_meter:.2f} mm of the bed (limit one radius, {radius * millimeters_per_meter:.2f} mm)")
            if lifted > radius:
                failures.append(f"{name}: its bottom stands {lifted * millimeters_per_meter:.2f} mm from the bed, over one radius")

    if weathered:
        return
    still = {float(row["x_m"]): float(row["bed_m"]) + float(row["depth_m"]) for row in first_profile}
    rises = []
    for tick in final:
        covered = release_footprints(bodies, tick, line_z)
        for row in profiles.get(tick, []):
            x = float(row["x_m"])
            if (x < region[0] - cell or x > region[1] + cell) and clear_of(x, covered, cell):
                rises.append(float(row["bed_m"]) + float(row["depth_m"]) - still[x])
    if settled and rises and expected_total > 0.0:
        held = mean(rises) * (basin_area - footprint_total)
        gap = relative_gap(held, expected_total)
        print(f"  the pool outside the region stands {mean(rises) * millimeters_per_meter:.3f} mm above its level before the drop over the last {float_ticks} ticks, {held * 1e3:.3f} L over the basin against {expected_total * 1e3:.3f} L displaced, off {gap * 100:.1f} %")
        if gap > displacement_tolerance:
            failures.append(f"the pool holds {held * 1e3:.3f} L of displacement, {gap * 100:.1f} % from {expected_total * 1e3:.3f} L")
    elif settled:
        failures.append(f"no profile row lies in the last {float_ticks} ticks to measure the displaced volume from")


def command_release(args):
    failures = []
    check_release(args.scenario, family_layout(args.scenario, args.twin), args.crate_density, liquid_densities[args.liquid], failures)
    for message in failures:
        print(f"  FAIL {message}")
    print(f"release {args.scenario}: {len(failures)} failures: {'PASS' if not failures else 'FAIL'}")
    return 0 if not failures else 1


def cross(a, b):
    return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])


def dot(a, b):
    return sum(x * y for x, y in zip(a, b))


def rotate_by(quaternion, vector):
    w, axis = quaternion[0], quaternion[1:]
    turned = cross(axis, vector)
    return tuple(2.0 * dot(axis, vector) * axis[i] + (w * w - dot(axis, axis)) * vector[i] + 2.0 * w * turned[i] for i in range(3))


def traced_box(row, size):
    quaternion = tuple(float(row[f"orientation_{part}"]) for part in "wxyz")
    return {
        "center": tuple(float(row[f"center_{axis}_m"]) for axis in "xyz"),
        "axes": [rotate_by(quaternion, axis) for axis in ((1.0, 0.0, 0.0), (0.0, 1.0, 0.0), (0.0, 0.0, 1.0))],
        "half": tuple(side * 0.5 for side in size),
    }


def box_reach(box, axis):
    return sum(abs(dot(axis, edge)) * half for edge, half in zip(box["axes"], box["half"]))


def box_separation(first, second):
    apart = tuple(b - a for a, b in zip(first["center"], second["center"]))
    candidates = first["axes"] + second["axes"]
    for a in first["axes"]:
        for b in second["axes"]:
            normal = cross(a, b)
            length = math.sqrt(dot(normal, normal))
            if length > overlap_parallel:
                candidates.append(tuple(part / length for part in normal))
    return max(abs(dot(axis, apart)) - box_reach(first, axis) - box_reach(second, axis) for axis in candidates)


def check_overlap(scenario, failures):
    body_path = newest(scenario, body_suffix)
    particle_path = newest(scenario, particle_suffix)
    if None in (body_path, particle_path):
        failures.append(f"{scenario} is missing a body or particle trace")
        return
    particles = read_rows(particle_path)
    radius = float(particles[0]["radius_m"])
    scale = particle_scale(particles)
    sizes = release_bodies[scenario]
    bodies = {}
    for row in read_rows(body_path):
        bodies.setdefault(row["body"], {})[int(row["tick"])] = row
    unknown = sorted(set(bodies) - set(sizes))
    if unknown or len(bodies) < 2:
        failures.append(f"the body trace names {sorted(bodies)}, where overlap needs two of {sorted(sizes)} held together in {scenario}")
        return
    names = sorted(bodies)
    for index, first in enumerate(names):
        for second in names[index + 1:]:
            shared = sorted(set(bodies[first]) & set(bodies[second]))
            if not shared:
                failures.append(f"{first} and {second} are never held by the particle solve on the same tick")
                continue
            separations = {}
            for tick in shared:
                separations[tick] = box_separation(
                    traced_box(bodies[first][tick], [side * scale for side in sizes[first]]),
                    traced_box(bodies[second][tick], [side * scale for side in sizes[second]]),
                )
            deepest = min(shared, key=separations.get)
            penetration = max(-separations[deepest], 0.0)
            touching = [tick for tick in shared if separations[tick] < overlap_touch_radii * radius]
            print(f"  {first} and {second}: held together over {len(shared)} ticks ({shared[0]} to {shared[-1]}); within {overlap_touch_radii:.1f} radius of each other on {len(touching)} of them{f', first at tick {touching[0]}' if touching else ''}")
            print(f"    deepest penetration {penetration * millimeters_per_meter:.3f} mm at tick {deepest} (limit one radius, {radius * millimeters_per_meter:.2f} mm)")
            if penetration > radius:
                failures.append(f"{first} and {second} overlap by {penetration * millimeters_per_meter:.2f} mm at tick {deepest}, over one radius of {radius * millimeters_per_meter:.2f} mm")
            if not touching and scenario in overlap_chance_meeting:
                print(f"    {first} and {second} never come within {overlap_touch_radii:.1f} radius of each other; in {scenario} they meet only by chance, so this is reported, not judged")
            elif not touching:
                failures.append(f"{first} and {second} never come within {overlap_touch_radii:.1f} radius of each other, so the trace does not exercise their contact")


def command_overlap(args):
    failures = []
    check_overlap(args.scenario, failures)
    for message in failures:
        print(f"  FAIL {message}")
    print(f"overlap {args.scenario}: {len(failures)} failures: {'PASS' if not failures else 'FAIL'}")
    return 0 if not failures else 1


def check_separation(heightfield_rows, exchange_rows, failures, walled=True):
    liquids = sorted({row["liquid"] for row in heightfield_rows})
    if len(liquids) != two_liquids_count:
        failures.append(f"the heightfield books {len(liquids)} liquids, not {two_liquids_count}")
    for liquid in liquids:
        series = [row for row in heightfield_rows if row["liquid"] == liquid]
        crossed = sum(int(row["crossed_cells"]) for row in series)
        wet = max(int(row["wet_cells"]) for row in series)
        print(f"  {liquid}: up to {wet} wet cells, {crossed} cells taken over while wet")
        if wet == 0:
            failures.append(f"{liquid}: never wet a cell")
        if crossed:
            failures.append(f"{liquid}: took over {crossed} cells still wet with the other liquid")
    orphans = max(int(row["orphan_cells"]) for row in heightfield_rows)
    if orphans:
        failures.append(f"{orphans} cells held liquid with no owner")
    foreign = max(int(row["foreign_absorbed"]) for row in exchange_rows)
    print(f"  orphan cells {orphans}, particles absorbed outside their liquid {foreign}")
    if foreign:
        failures.append(f"{foreign} particles found no cell of their own liquid to return to")
    if not walled:
        return
    for liquid in liquids:
        series = sorted((row for row in exchange_rows if row["liquid"] == liquid), key=lambda row: int(row["tick"]))
        if series and int(series[-1]["absorbed"]) != int(series[-1]["emitted"]):
            failures.append(f"{liquid}: {series[-1]['emitted']} particles emitted but {series[-1]['absorbed']} absorbed")


def command_two(args):
    heightfield_path = newest(args.scenario, heightfield_suffix)
    exchange_path = newest(args.scenario, exchange_suffix)
    if None in (heightfield_path, exchange_path):
        return 1
    heightfield_rows = read_rows(heightfield_path)
    exchange_rows = read_rows(exchange_path)
    if not heightfield_rows or not exchange_rows:
        print(f"two {exchange_path.name}: empty trace: FAIL")
        return 1
    failures = []
    check_exchange(exchange_rows, failures)
    check_separation(heightfield_rows, exchange_rows, failures)
    for message in failures:
        print(f"  FAIL {message}")
    print(f"two {exchange_path.name}: {len(failures)} failures: {'PASS' if not failures else 'FAIL'}")
    return 0 if not failures else 1


def horizontal_speed(row):
    return math.hypot(float(row["velocity_x_m_s"]), float(row["velocity_z_m_s"]))


def wade_bins(rows):
    first_swim = next((index for index, row in enumerate(rows) if row["swimming"] == "1"), len(rows))
    moving = next((index for index, row in enumerate(rows) if horizontal_speed(row) > 0.0), first_swim)
    start = float(rows[moving]["time_s"]) + wade_settle_s if moving < len(rows) else float("inf")
    bins = {}
    for row in rows[:first_swim]:
        if row["liquid"] == "none" or float(row["time_s"]) < start:
            continue
        bins.setdefault(int(float(row["depth_m"]) // wade_bin_m), []).append(horizontal_speed(row))
    return {index: mean(speeds) for index, speeds in bins.items() if len(speeds) >= wade_bin_samples}


def check_wade(name, rows, failures):
    bins = wade_bins(rows)
    print(f"  {name} speed by depth: " + ", ".join(f"{index * wade_bin_m:.1f}-{(index + 1) * wade_bin_m:.1f} m {speed:.3f} m/s" for index, speed in sorted(bins.items())))
    if len(bins) < 2:
        failures.append(f"{name}: only {len(bins)} depth bins were waded through")
    ordered = sorted(bins.items())
    for (shallow, slow), (deep, slower) in zip(ordered, ordered[1:]):
        if slower >= slow:
            failures.append(f"{name}: {slower:.3f} m/s at {deep * wade_bin_m:.1f} m is not slower than {slow:.3f} m/s at {shallow * wade_bin_m:.1f} m")
    return bins


def check_swim(name, rows, failures):
    swimming = [row["swimming"] == "1" for row in rows]
    above = [float(row["submerged"]) >= swim_fraction for row in rows]
    crossings = [index for index in range(1, len(rows)) if above[index] != above[index - 1]]
    near = lambda index: any(abs(index - crossing) <= swim_transition_ticks for crossing in crossings)
    wrong = [index for index in range(len(rows)) if swimming[index] != above[index] and not near(index)]
    shallow = [row for row in rows if row["swimming"] == "1" and row["liquid"] != "none" and float(row["depth_m"]) < swim_shallow_depth_m]
    print(f"  {name} swims on {sum(swimming)} of {len(rows)} ticks; {len(wrong)} ticks disagree with the {swim_fraction} threshold away from a crossing; {len(shallow)} swimming ticks under {swim_shallow_depth_m} m")
    if not any(swimming):
        failures.append(f"{name}: never swam")
    if wrong:
        failures.append(f"{name}: tick {rows[wrong[0]]['tick']} swims={swimming[wrong[0]]} at submerged {rows[wrong[0]]['submerged']}")
    if shallow:
        failures.append(f"{name}: swims at {shallow[0]['depth_m']} m deep on tick {shallow[0]['tick']}")


def check_float(name, rows, liquid_density, failures):
    end = float(rows[-1]["time_s"])
    window = [float(row["submerged"]) for row in rows if float(row["time_s"]) >= end - float_window_s]
    submerged = mean(window)
    expected = player_body_density / liquid_density
    gap = relative_gap(submerged, expected)
    print(f"  {name} floats {submerged:.4f} submerged over the last {float_window_s} s against {expected:.4f}, off {gap * 100:.1f} %")
    if gap > float_tolerance:
        failures.append(f"{name}: floats {submerged:.4f} submerged, {gap * 100:.1f} % from {expected:.4f}")


def command_wade(args):
    failures = []
    bins = {}
    for name, scenario in wade_scenarios.items():
        path = newest(scenario, immersion_suffix)
        if path is None:
            return 1
        rows = read_rows(path)
        if not rows:
            print(f"player {path.name}: empty trace: FAIL")
            return 1
        print(f"player {path.name}")
        bins[name] = check_wade(name, rows, failures)
        check_swim(name, rows, failures)
        check_float(name, rows, player_densities[name], failures)
    shared = sorted(set(bins["water"]) & set(bins["glycerol"]))
    if not shared:
        failures.append("water and glycerol share no waded depth bin")
    for index in shared:
        if bins["glycerol"][index] >= bins["water"][index]:
            failures.append(f"glycerol {bins['glycerol'][index]:.3f} m/s is not slower than water {bins['water'][index]:.3f} m/s at {index * wade_bin_m:.1f} m")
    for message in failures:
        print(f"  FAIL {message}")
    print(f"player wade: {len(failures)} failures: {'PASS' if not failures else 'FAIL'}")
    return 0 if not failures else 1


def check_lifted(rows, failures):
    if rows and "footprint_inside" not in rows[0]:
        failures.append("the immersion trace predates the footprint_inside column, so the lift cannot be judged")
        return
    placed = {}
    for row in rows:
        placed.setdefault(row["body"], {})[int(row["tick"])] = float(row["displaced_m3"])
    worst = 0.0
    judged = 0
    outside = 0
    for row in rows:
        displaced = placed[row["body"]].get(int(row["sampled_tick"]), 0.0)
        if displaced <= 0.0:
            continue
        if row["footprint_inside"] != "1":
            outside += 1
            continue
        judged += 1
        worst = max(worst, relative_gap(float(row["lifted_m3"]), displaced))
    print(f"  lift laid in the heightfield against the volume displaced at the sampled tick: worst off {worst:.2e} over {judged} samples, {outside} skipped with the spread footprint past the basin edge")
    if not judged:
        failures.append("no immersion row samples a tick with displaced volume")
    elif worst > lifted_tolerance:
        failures.append(f"the heightfield holds a body's lift {worst:.2e} off its displaced volume, over {lifted_tolerance:.0e}")


def command_displace(args):
    immersion_path = newest(displace_scenario, immersion_suffix)
    heightfield_path = newest(displace_scenario, heightfield_suffix)
    profile_path = newest(displace_scenario, profile_suffix)
    if None in (immersion_path, heightfield_path, profile_path):
        return 1
    immersion_rows = read_rows(immersion_path)
    immersions = {int(row["tick"]): row for row in immersion_rows}
    heightfield_rows = read_rows(heightfield_path)
    profiles = profiles_by_tick(read_rows(profile_path))
    failures = []
    check_ledger(heightfield_rows, failures)
    check_lifted(immersion_rows, failures)
    orphans = max(int(row["orphan_cells"]) for row in heightfield_rows)
    crossed = sum(int(row["crossed_cells"]) for row in heightfield_rows)
    if orphans or crossed:
        failures.append(f"{orphans} orphan and {crossed} crossed cells")

    end = max(profiles)
    rises = []
    expected = []
    covered = []
    for tick, samples in profiles.items():
        body = immersions.get(tick)
        if body is None or tick < end - displace_window_s * 60.0:
            continue
        side = math.sqrt(float(body["footprint_m2"]))
        centre = float(body["center_x_m"])
        cell = float(samples[1]["x_m"]) - float(samples[0]["x_m"])
        open_water = [float(row["bed_m"]) + float(row["depth_m"]) - displace_level for row in samples if abs(float(row["x_m"]) - centre) > side * 0.5 + cell]
        wet_area = len(samples) * cell * len(samples) * cell
        rises.append(mean(open_water))
        expected.append(float(body["displaced_m3"]) / (wet_area - float(body["plan_m2"])))
        covered.append(float(body["displaced_m3"]) / (wet_area - float(body["footprint_m2"])))
    if not rises:
        failures.append("no profile shares a tick with the immersion trace in the judging window")
    else:
        rise = mean(rises)
        target = mean(expected)
        gap = relative_gap(rise, target)
        print(f"  free surface rises {rise * 1000:.3f} mm against {target * 1000:.3f} mm from the displaced volume over the body's plan, off {gap * 100:.1f} %")
        print(f"  against the covered cells' area it would be {mean(covered) * 1000:.3f} mm, off {relative_gap(rise, mean(covered)) * 100:.1f} % (reported)")
        if gap > displace_tolerance:
            failures.append(f"the free surface rises {rise * 1000:.3f} mm, {gap * 100:.1f} % from {target * 1000:.3f} mm")
    for message in failures:
        print(f"  FAIL {message}")
    print(f"player displace {immersion_path.name}: {len(failures)} failures: {'PASS' if not failures else 'FAIL'}")
    return 0 if not failures else 1


def command_player(args):
    return {"wade": command_wade, "displace": command_displace}[args.case](args)


def weather_rows(scenario, liquid):
    path = newest(scenario, heightfield_suffix)
    if path is None:
        return None, []
    return path, [row for row in read_rows(path) if row["liquid"] == liquid]


def held_units(row):
    return int(row["volume_units"]) + int(row["ice_units"]) + int(row["snow_units"])


def refused_units(row):
    return int(row.get("refused_units") or 0)


def overflowed_units(row):
    return int(row.get("overflowed_units") or 0)


def booked_units(row):
    return int(row["inflow_units"]) + int(row["precipitated_units"]) + int(row["snowfall_units"]) - int(row["outflow_units"]) - int(row["evaporated_units"]) - int(row["infiltrated_units"]) - refused_units(row) - overflowed_units(row)


def check_ceiling(path, cells):
    rows = read_rows(path)
    failures = []
    if not rows:
        print(f"ceiling {path.name}: no rows: FAIL")
        return False
    gaps = contiguous_ticks(rows)
    if gaps:
        failures.append(f"ticks are not contiguous, first gap before tick {gaps[0]}")
    base = held_units(rows[0]) - booked_units(rows[0])
    unclosed = [row for row in rows if held_units(row) != base + booked_units(row)]
    if unclosed:
        failures.append(f"tick {unclosed[0]['tick']}: {held_units(unclosed[0])} units held but the flows book {base + booked_units(unclosed[0])}, on {len(unclosed)} ticks")
    negative = max(int(row["negative_cells"]) for row in rows)
    if negative:
        failures.append(f"up to {negative} cells hold a negative depth, so a store wrapped")
    limit = cells * depth_store_max
    over = max(int(row["volume_units"]) for row in rows)
    if over > limit:
        failures.append(f"{over} units held over {cells} cells, beyond the store's {limit}")
    overflowed = overflowed_units(rows[-1])
    if overflowed <= 0:
        failures.append("nothing overflowed, so the scene never reached the store's limit")
    inflows = [int(after["inflow_units"]) - int(before["inflow_units"]) for before, after in zip(rows, rows[1:])]
    if len(set(inflows)) > 1:
        failures.append(f"the spring delivered between {min(inflows)} and {max(inflows)} units a tick, not a fixed rate")
    for before, after in zip(rows, rows[1:]):
        rained = int(after["precipitated_units"]) - int(before["precipitated_units"])
        if rained != int(after["forced_rain"]) * int(after["open_cells"]):
            failures.append(f"tick {after['tick']}: {rained} rain units booked, not the forcing times the {after['open_cells']} open cells")
            break
    first_over = next((row["tick"] for row in rows if overflowed_units(row) > 0), None)
    print(f"  {len(rows)} ticks; first overflow at tick {first_over}; {overflowed} units overflowed ({overflowed * depth_unit_m * ceiling_cell_m ** 2:.6e} m3); held peak {over} of {limit}; spring {inflows[0] if inflows else 0} units a tick")
    for message in failures:
        print(f"  FAIL {message}")
    verdict = "PASS" if not failures else "FAIL"
    print(f"ceiling {path.name}: {len(failures)} failures: {verdict}")
    return verdict == "PASS"


def check_absorb_overflow(series, liquid, failures):
    closes = [(before, after) for before, after in zip(series, series[1:]) if int(after["absorbed"]) > int(before["absorbed"])]
    booked = [(after["tick"], int(after["overflowed_units"]) - int(before["overflowed_units"])) for before, after in closes]
    print(f"  {liquid}: exchange overflow booked on the absorbing ticks {booked}")
    if not any(units > 0 for _, units in booked):
        failures.append(f"{liquid}: no absorbing tick overflowed, so the close never reached a full cell")


def check_exchange_ceiling(scenario, ledger, nonfinite, failures):
    exchange = newest(scenario, exchange_suffix)
    if exchange is None:
        failures.append("no exchange trace")
        return
    pool = {(row["tick"], row["liquid"]): row for row in read_rows(ledger)}
    for liquid, series in series_by_liquid(read_rows(exchange)).items():
        def held(row):
            return int(row["heightfield_units"]) + int(row["particle_units"])
        def booked(row):
            return int(row["inflow_units"]) - int(row["outflow_units"]) - int(row["overflowed_units"]) - overflowed_units(pool[(row["tick"], liquid)])
        gaps = contiguous_ticks(series)
        if gaps:
            failures.append(f"{liquid}: exchange ticks are not contiguous, first gap before tick {gaps[0]}")
        base = held(series[0]) - booked(series[0])
        broken = [row for row in series if held(row) != base + booked(row)]
        spilled = int(series[-1]["spilled"])
        exchanged = int(series[-1]["overflowed_units"])
        pooled = overflowed_units(pool[(series[-1]["tick"], liquid)])
        first = next((row["tick"] for row in series if int(row["overflowed_units"]) > 0), None)
        print(f"  {liquid}: {len(series)} ticks; {spilled} particles spilled; exchange overflowed {exchanged} units from tick {first}, the heightfield {pooled}; particles and cells {'close exactly' if not broken else 'do not close'} against the flows")
        if broken:
            failures.append(f"{liquid}: tick {broken[0]['tick']} holds {held(broken[0])} units where the flows book {base + booked(broken[0])}, on {len(broken)} ticks")
        if exchanged <= 0:
            failures.append(f"{liquid}: nothing overflowed on the exchange side, so no spill or crossing reached a full cell")
        if nonfinite:
            check_absorb_overflow(series, liquid, failures)
    check_nonfinite(read_rows(exchange), nonfinite, failures)
    check_identical_runs(scenario, ("exchange", "heightfield", "particles", "book"), 3, failures)


def command_ceiling(args):
    ledger = newest(args.scenario, heightfield_suffix)
    book = newest(args.scenario, book_suffix)
    if ledger is None or book is None:
        return 1
    if args.scenario != ceiling_scenario:
        failures = []
        check_exchange_ceiling(args.scenario, ledger, args.nonfinite, failures)
        negative = max(int(row["negative_cells"]) for row in read_rows(ledger))
        if negative:
            failures.append(f"up to {negative} cells hold a negative depth, so a store wrapped")
        for message in failures:
            print(f"  FAIL {message}")
        print(f"ceiling {ledger.name}: {len(failures)} failures: {'PASS' if not failures else 'FAIL'}")
        closed = not failures
    else:
        closed = check_ceiling(ledger, ceiling_cells)
    rows = read_book(book)
    unclosed = [row for row in rows if abs(float(row["held_m3"]) - book_closing(row)) > 1e-15 and relative_gap(float(row["held_m3"]), book_closing(row)) > book_tolerance]
    for row in unclosed[:5]:
        print(f"  FAIL book at {row['time_s']} s: held {float(row['held_m3']):.12e} m3 but the flows close at {book_closing(row):.12e} m3")
    print(f"book {book.name}: {len(rows)} rows, overflowed {float(rows[-1]['overflowed_m3']) if rows else 0.0:.6e} m3, {len(unclosed)} unclosed: {'PASS' if rows and not unclosed else 'FAIL'}")
    return 0 if closed and rows and not unclosed else 1


def check_weather_ledger(rows, failures):
    gaps = contiguous_ticks(rows)
    if gaps:
        failures.append(f"heightfield ticks are not contiguous, first gap before tick {gaps[0]}")
    base = held_units(rows[0]) - booked_units(rows[0])
    for row in rows:
        if held_units(row) != base + booked_units(row):
            failures.append(f"tick {row['tick']}: {held_units(row)} units held as liquid, ice and snow but the weather and edges book {base + booked_units(row)}")
            break
    for before, after in zip(rows, rows[1:]):
        open_cells = int(after["open_cells"])
        rained = int(after["precipitated_units"]) - int(before["precipitated_units"])
        snowed = int(after["snowfall_units"]) - int(before["snowfall_units"])
        if rained != int(after["forced_rain"]) * open_cells or snowed != int(after["forced_snow"]) * open_cells:
            failures.append(f"tick {after['tick']}: {rained} rain and {snowed} snow units fell, not the forcing times the {open_cells} open cells, so a covered cell was wetted")
            break
    covered = weather_cells - int(rows[0]["open_cells"])
    print(f"  {len(rows)} ticks, {rows[0]['open_cells']} cells open to the sky and {covered} under the roof; the liquid, ice and snow book closes {'exactly' if not failures else 'with errors'}")


def phase(rows, test):
    return [row for row in rows if test(row)]


def tick_seconds(rows):
    return (float(rows[-1]["time_s"]) - float(rows[0]["time_s"])) / max(int(rows[-1]["tick"]) - int(rows[0]["tick"]), 1)


def judge(name, found, expected, failures, tolerance=weather_tolerance):
    gap = relative_gap(found, expected)
    print(f"  {name}: {found:.6e} against {expected:.6e}, off {gap * 100:.2f} %")
    if gap > tolerance:
        failures.append(f"{name} is {gap * 100:.2f} % off, over {tolerance * 100:.0f} %")


def check_rain(rows, failures):
    dt = tick_seconds(rows)
    area = weather_cell * weather_cell
    volume = weather_unit_volume
    rain = phase(rows, lambda row: int(row["forced_rain"]) > 0)
    spill = next((row for row in rain if int(row["outflow_units"]) > 0), None)
    if spill is not None:
        rain = [row for row in rain if int(row["tick"]) < int(spill["tick"])]
    if len(rain) < 2:
        failures.append("the rain phase is missing")
        return
    open_area = int(rain[0]["open_cells"]) * area
    span = dt * (len(rain) - 1)
    wet_time = sum(int(row["wet_cells"]) for row in rain[1:]) * area * dt
    expected = rain_rate * open_area * span - rain_evaporation * wet_time
    found = (int(rain[-1]["volume_units"]) - int(rain[0]["volume_units"])) * volume
    judge(f"rain phase pooled volume over {span:.1f} s", found, expected, failures)

    dry = phase(rows, lambda row: int(row["forced_rain"]) == 0 and int(row["forced_evaporation"]) > 0)
    if len(dry) < 2:
        failures.append("the dry phase is missing")
        return
    wet_time = sum(int(row["wet_cells"]) for row in dry[1:]) * area * dt
    fall = (int(dry[0]["volume_units"]) - int(dry[-1]["volume_units"])) * volume
    judge(f"dry phase fall over {dt * (len(dry) - 1):.1f} s", fall, dry_evaporation * wet_time, failures)

    cold = phase(rows, lambda row: int(row["forced_freeze"]) > 0)
    if len(cold) < 2:
        failures.append("the cold phase is missing")
        return
    grown = judge_ice(cold, dt, area, volume, cold_air, failures)
    melted = (int(cold[0]["volume_units"]) - int(cold[-1]["volume_units"])) * volume
    if melted != grown:
        failures.append(f"the liquid fell by {melted:.6e} m3 while {grown:.6e} m3 froze")


def judge_ice(cold, dt, area, volume, air, failures):
    wet_time = sum(int(row["wet_cells"]) for row in cold[1:]) * area * dt
    grown = (int(cold[-1]["ice_units"]) - int(cold[0]["ice_units"])) * volume
    expected_ice = surface_heat_transfer * (water_freezing - air) / (water_density * water_latent_heat) * wet_time
    judge(f"ice grown over {dt * (len(cold) - 1):.1f} s", grown, expected_ice, failures)
    return grown


def judge_snow(snowing, dt, area, volume, failures):
    open_area = int(snowing[0]["open_cells"]) * area
    lying = (int(snowing[-1]["snow_units"]) - int(snowing[0]["snow_units"])) * volume
    judge(f"snow lying after {dt * (len(snowing) - 1):.1f} s", lying, snow_rate * open_area * dt * (len(snowing) - 1), failures)


def check_rain_player(scenario, failures):
    path = newest(scenario, immersion_suffix)
    if path is None:
        failures.append("no immersion trace")
        return
    rows = read_rows(path)
    moving = [row for row in rows if horizontal_speed(row) > 0.0 and float(row["center_z_m"]) > rain_far_wall_z + rain_wall_clearance]
    dry = sorted(horizontal_speed(row) for row in moving if row["liquid"] == "none")
    wet = sorted(horizontal_speed(row) for row in moving if row["liquid"] != "none" and float(row["depth_m"]) >= rain_wade_depth)
    if not dry or not wet:
        failures.append(f"the player crossed {len(dry)} dry and {len(wet)} wet ticks clear of the far wall")
        return
    dry_speed = dry[len(dry) // 2]
    wet_speed = wet[len(wet) // 2]
    deepest = max(float(row["depth_m"]) for row in moving if row["liquid"] != "none")
    print(f"  player walks {dry_speed:.3f} m/s on the dry ramp and {wet_speed:.3f} m/s through rain water up to {deepest:.3f} m deep, over {len(dry)} dry and {len(wet)} wet ticks")
    if wet_speed >= dry_speed:
        failures.append(f"the player is not slowed by the pooled rain ({wet_speed:.3f} against {dry_speed:.3f} m/s)")


def check_rain_book(scenario, rows, failures, unit_volume=weather_unit_volume):
    path = newest(scenario, book_suffix)
    if path is None:
        failures.append("no book trace")
        return
    liquid = rows[0]["liquid"]
    book = [row for row in read_book(path) if row["liquid"] == liquid]
    if not book:
        failures.append(f"the book has no {liquid} rows")
        return
    last = book[-1]
    held = float(last["held_m3"])
    traced = held_units(rows[-1]) * unit_volume
    judge(f"{liquid} book held against the heightfield", held, traced, failures, weather_book_tolerance)
    fallen = (int(rows[-1]["precipitated_units"]) + int(rows[-1]["snowfall_units"])) * unit_volume
    if fallen > 0.0:
        judge(f"{liquid} book precipitation against the heightfield", float(last["precipitated_m3"]), fallen, failures, weather_book_tolerance)


def check_snow(rows, failures):
    snowing = phase(rows, lambda row: int(row["forced_snow"]) > 0)
    melting = phase(rows, lambda row: int(row["forced_melt"]) > 0)
    if len(snowing) < 2 or len(melting) < 2:
        failures.append(f"{len(snowing)} snowing and {len(melting)} melting ticks")
        return
    dt = tick_seconds(rows)
    judge_snow(snowing, dt, weather_cell * weather_cell, weather_unit_volume, failures)
    melted = (int(melting[0]["snow_units"]) - int(melting[-1]["snow_units"])) * weather_unit_volume
    pooled = (int(melting[-1]["volume_units"]) + int(melting[-1]["ice_units"]) - int(melting[0]["volume_units"]) - int(melting[0]["ice_units"])) * weather_unit_volume
    print(f"  {melted:.6e} m3 of snow melted and {pooled:.6e} m3 gathered as liquid and ice")
    if melted <= 0.0 or pooled != melted:
        failures.append("the melt did not move snow into the liquid one for one")


def check_cold_glycerol(rows, failures):
    cold = phase(rows, lambda row: int(row["forced_freeze"]) > 0)
    if len(cold) < 2:
        failures.append("glycerol never froze")
        return
    dt = tick_seconds(rows)
    wet_time = sum(int(row["wet_cells"]) for row in cold[1:]) * weather_cell * weather_cell * dt
    grown = (int(cold[-1]["ice_units"]) - int(cold[0]["ice_units"])) * weather_unit_volume
    expected = surface_heat_transfer * (glycerol_freezing - glycerol_air) / (glycerol_density * glycerol_latent_heat) * wet_time
    judge(f"glycerol ice grown over {dt * (len(cold) - 1):.1f} s at {glycerol_air - 273.15:.1f} C", grown, expected, failures)


def command_weather(args):
    if args.case in region_weather_cases:
        return command_region_weather(args)
    scenario, liquid = weather_scenarios[args.case]
    path, rows = weather_rows(scenario, liquid)
    if path is None:
        return 1
    failures = []
    if not rows:
        print(f"weather {path.name}: no {liquid} rows: FAIL")
        return 1
    check_weather_ledger(rows, failures)
    if args.case == "rain":
        if weather_cells - int(rows[0]["open_cells"]) <= 0:
            failures.append("no cell is under the roof, so the covered-cell check is empty")
        check_rain(rows, failures)
        check_rain_player(scenario, failures)
        check_rain_book(scenario, rows, failures)
    elif args.case == "snow":
        check_snow(rows, failures)
    else:
        check_cold_glycerol(rows, failures)
    for message in failures:
        print(f"  FAIL {message}")
    print(f"weather {args.case} {path.name}: {len(failures)} failures: {'PASS' if not failures else 'FAIL'}")
    return 0 if not failures else 1


def check_identical_runs(scenario, kinds, runs, failures):
    for kind in kinds:
        found = traces(scenario, trace_suffixes[kind])[-runs:]
        digests = sorted({hashlib.sha256(path.read_bytes()).hexdigest()[:16] for path in found})
        same = len(found) == runs and len(digests) == 1
        print(f"  {kind}: {len(found)} of {runs} runs, {'byte-identical' if same else 'differ'} {' '.join(digests)}")
        if not same:
            failures.append(f"the {kind} trace is not byte-identical over {runs} runs")


def check_showcase_ledger(liquid, rows, particles, failures):
    def total(row):
        return held_units(row) + particles.get(int(row["tick"]), 0)
    gaps = contiguous_ticks(rows)
    if gaps:
        failures.append(f"{liquid}: heightfield ticks are not contiguous, first gap before tick {gaps[0]}")
    base = total(rows[0]) - booked_units(rows[0])
    broken = next((row for row in rows if total(row) != base + booked_units(row)), None)
    crossed = sum(int(row["crossed_cells"]) for row in rows)
    orphans = max(int(row["orphan_cells"]) for row in rows)
    negative = max(int(row["negative_cells"]) for row in rows)
    print(f"  {liquid}: {len(rows)} ticks; liquid, ice, snow and particles close against the booked flows {'exactly' if broken is None else 'with errors'}; {crossed} crossed, {orphans} orphan and {negative} negative cells; peak Courant {max(float(row['courant']) for row in rows):.4f} (reported)")
    if broken is not None:
        failures.append(f"{liquid}: tick {broken['tick']} holds {total(broken)} units where the flows book {base + booked_units(broken)}")
    if crossed or orphans or negative:
        failures.append(f"{liquid}: {crossed} crossed, {orphans} orphan and {negative} negative cells")


def check_refused(water, other_wet, volume, failures):
    refused = refused_units(water[-1]) - refused_units(water[0])
    expected = sum(int(row["forced_rain"]) * other_wet.get(int(row["tick"]), 0) for row in water[1:])
    melting = sum(1 for row in water[1:] if int(row["forced_melt"]) > 0 and other_wet.get(int(row["tick"]), 0) > 0)
    if melting:
        failures.append(f"snow melted over the other liquid on {melting} ticks, which the refused-rain expectation does not model")
    if expected == 0:
        print(f"  refused: {refused * volume:.6e} m3, with no rain over a cell another liquid holds")
        if refused != 0:
            failures.append(f"{refused} units of rain were refused although no other liquid stood under the rain")
        return
    judge("rain refused over the cells the other liquid holds", refused * volume, expected * volume, failures, showcase_flow_tolerance)


def check_showcase_weather(water, tinted, exchange, dt, area, volume, failures):
    open_cells = int(water[0]["open_cells"])
    region_cells = round((showcase_region[0][1] - showcase_region[0][0]) / showcase_cell) * round((showcase_region[1][1] - showcase_region[1][0]) / showcase_cell)
    held_open = {int(row["tick"]) for row in exchange if row["active"] == "1"}
    other = {int(row["tick"]): int(row["wet_cells"]) for row in tinted}
    for kind, forced, booked in (("rain", "forced_rain", "precipitated_units"), ("snow", "forced_snow", "snowfall_units")):
        published = sum(int(row[forced]) * open_cells for row in water[1:])
        fallen = int(water[-1][booked]) - int(water[0][booked])
        over_region = sum(int(row[forced]) * region_cells for row in water[1:] if int(row["tick"]) in held_open)
        if published == 0:
            failures.append(f"no {kind} was published")
            continue
        short = 1.0 - fallen / published
        print(f"  {kind}: {fallen * volume:.6e} m3 booked of {published * volume:.6e} m3 published over the {open_cells} open cells, {short * 100:.3f} % short (limit {showcase_flow_tolerance * 100:.1f} %); {over_region / published * 100:.3f} % of it fell on the open particle region (reported)")
        if abs(short) > showcase_flow_tolerance:
            failures.append(f"{short * 100:.3f} % of the published {kind} is not booked, over {showcase_flow_tolerance * 100:.1f} %")
    check_refused(water, other, volume, failures)

    raining = phase(water, lambda row: int(row["forced_rain"]) > 0)
    if len(raining) < 2:
        failures.append("the rain phase is missing")
        return
    span = dt * (len(raining) - 1)
    wet_time = sum(int(row["wet_cells"]) for row in raining[1:]) * area * dt
    turned_away = (refused_units(raining[-1]) - refused_units(raining[0])) * volume
    expected = rain_rate * open_cells * area * span + showcase_spring_rate * span - showcase_evaporation * wet_time - turned_away
    pooled = (int(raining[-1]["volume_units"]) - int(raining[0]["volume_units"])) * volume
    judge(f"rain phase pooled volume over {span:.1f} s", pooled, expected, failures)

    span = dt * (len(water) - 1)
    sprung = (int(water[-1]["inflow_units"]) - int(water[0]["inflow_units"])) * volume
    judge(f"water spring inflow over {span:.1f} s", sprung, showcase_spring_rate * span, failures, showcase_flow_tolerance)
    judge("tinted spring inflow", int(tinted[-1]["inflow_units"]) * volume, showcase_tinted_rate * showcase_tinted_s, failures, showcase_flow_tolerance)

    snowing = phase(water, lambda row: int(row["forced_snow"]) > 0)
    freezing = [index for index, row in enumerate(water) if int(row["forced_freeze"]) > 0]
    cold = water[freezing[0]:freezing[-1] + 1] if freezing else []
    if len(snowing) < 2 or len(cold) < 2:
        failures.append(f"{len(snowing)} snowing and {len(cold)} freezing ticks")
        return
    judge_snow(snowing, dt, area, volume, failures)
    judge_ice(cold, dt, area, volume, showcase_snow_air, failures)


def mesh_fraction(image):
    width, height, channels, pixels = image
    found = 0
    sampled = 0
    for y in range(0, height, mesh_sample_step):
        for x in range(0, width, mesh_sample_step):
            at = (y * width + x) * channels
            red, green, blue = pixels[at], pixels[at + 1], pixels[at + 2]
            sampled += 1
            if mesh_red[0] <= red <= mesh_red[1] and mesh_green[0] <= green <= mesh_green[1] and blue < mesh_blue_limit and blue - red < mesh_blue_over_red:
                found += 1
    return found / sampled


def check_showcase_stills(step, failures):
    folder = newest_stills(showcase_still_prefix)
    if folder is None:
        failures.append("no showcase stills were captured")
        return
    by_view = {}
    for path in sorted(folder.glob("*.png")):
        by_view.setdefault(path.stem.split("_", 1)[1], []).append(path)
    print(f"showcase: stills in {folder.name}, every {step} of each view")
    for view in showcase_views:
        judged = by_view.get(view, [])[::step]
        if not judged:
            failures.append(f"the {view} view has no still")
            continue
        fractions = [(mesh_fraction(read_png(path)), path.name) for path in judged]
        lowest, name = min(fractions)
        print(f"  {view}: {len(judged)} stills, the scene's meshes cover from {lowest * 100:.1f} % ({name}) to {max(fractions)[0] * 100:.1f} % of the frame (limit {showcase_mesh_fraction * 100:.0f} %)")
        empty = [still for fraction, still in fractions if fraction < showcase_mesh_fraction]
        if empty:
            failures.append(f"the {view} view draws no scene meshes on {len(empty)} of {len(judged)} stills, first {empty[0]}")


def check_region_weather(layout, failures):
    scenario = layout["scenario"]
    paths = {suffix: newest(scenario, suffix) for suffix in (heightfield_suffix, exchange_suffix)}
    if None in paths.values():
        failures.append(f"{scenario} is missing a heightfield or exchange trace")
        return
    heightfield = series_by_liquid(read_rows(paths[heightfield_suffix]))
    exchange_rows = read_rows(paths[exchange_suffix])
    exchange = series_by_liquid(exchange_rows)
    water = heightfield.get(showcase_water)
    if not water or showcase_water not in exchange:
        failures.append(f"{scenario} books no water")
        return
    volume = layout["cell"] * layout["cell"] * weather_depth_unit

    print(f"weather {paths[heightfield_suffix].name}: ledger")
    check_exchange(exchange_rows, failures, edges_only=False)
    for liquid, rows in heightfield.items():
        particles = {int(row["tick"]): int(row["particle_units"]) for row in exchange.get(liquid, [])}
        check_showcase_ledger(liquid, rows, particles, failures)
    check_rain_book(scenario, water, failures, volume)

    series = exchange[showcase_water]
    active = {int(row["tick"]): row["active"] == "1" for row in series}
    open_cells = int(water[0]["open_cells"])
    unbooked = []
    for before, after in zip(water, water[1:]):
        rained = int(after["precipitated_units"]) - int(before["precipitated_units"])
        snowed = int(after["snowfall_units"]) - int(before["snowfall_units"])
        if rained != int(after["forced_rain"]) * open_cells or snowed != int(after["forced_snow"]) * open_cells:
            unbooked.append(int(after["tick"]))
    rain_open = sum(1 for row in water[1:] if int(row["forced_rain"]) > 0 and active.get(int(row["tick"])))
    snow_open = sum(1 for row in water[1:] if int(row["forced_snow"]) > 0 and active.get(int(row["tick"])))
    print(f"  the region was open on {rain_open} ticks of rain and {snow_open} ticks of snow (at least {layout['rain_ticks']} and {layout['snow_ticks']}); rain and snow booked differ from forcing x the {open_cells} open cells on {len(unbooked)} ticks")
    if unbooked:
        failures.append(f"on {len(unbooked)} ticks the rain or snow booked is not the forcing times the open cells, first tick {unbooked[0]} with the region {'open' if active.get(unbooked[0]) else 'closed'}")
    if rain_open < layout["rain_ticks"] or snow_open < layout["snow_ticks"]:
        failures.append(f"the region was open on {rain_open} ticks of rain and {snow_open} of snow, under the {layout['rain_ticks']} and {layout['snow_ticks']} the case needs")

    other = layout["other"]
    other_wet = {int(row["tick"]): int(row["wet_cells"]) for row in heightfield.get(other, [])}
    check_refused(water, other_wet, volume, failures)

    forced = {int(row["tick"]): int(row["forced_rain"]) + (int(row["forced_melt"]) if int(row["snow_units"]) > 0 else 0) for row in water}
    quantum = next(int(row["particle_units"]) // int(row["particles"]) for row in series if int(row["particles"]) > 0)
    other_emitted = {int(row["tick"]): int(row["emitted"]) for row in exchange.get(other, [])}
    for first, last in open_runs(series):
        if last is None:
            failures.append(f"the region opened at tick {series[first]['tick']} was still open when the trace ended")
            continue
        gained = int(series[last]["emitted"]) - int(series[first]["emitted"])
        fallen = sum(forced.get(int(row["tick"]), 0) for row in series[first + 1:last + 1])
        line = f"  open from tick {series[first]['tick']} to {series[last]['tick']}: {gained} water particles condensed"
        if other is None:
            expected = fallen * layout["region_cells"] / quantum
            print(f"{line} against {expected:.0f} from the rain and melt on the region's {layout['region_cells']} cells (within one particle a cell)")
            if abs(gained - expected) > layout["region_cells"]:
                failures.append(f"{gained} particles condensed while the region was open from tick {series[first]['tick']}, over one particle a cell from the {expected:.0f} the rain and melt hold")
        else:
            stray = other_emitted[int(series[last]["tick"])] - other_emitted[int(series[first]["tick"])]
            print(f"{line}, and {stray} of {other}")
            if fallen > 0 and gained == 0:
                failures.append(f"no water particle condensed while it rained on the region open from tick {series[first]['tick']}")
            if stray:
                failures.append(f"{stray} particles of {other} condensed from rain it refuses")


def command_region_weather(args):
    failures = []
    check_region_weather(region_weather_cases[args.case], failures)
    for message in failures:
        print(f"  FAIL {message}")
    print(f"weather {args.case} {region_weather_cases[args.case]['scenario']}: {len(failures)} failures: {'PASS' if not failures else 'FAIL'}")
    return 0 if not failures else 1


def check_showcase_pond(water, profiles, failures):
    def pond(tick):
        return [row for row in profiles[tick] if showcase_pond_x[0] <= float(row["x_m"]) <= showcase_pond_x[1]]
    raining = [int(row["tick"]) for row in water if int(row["forced_rain"]) > 0]
    first = min(profiles)
    after = [tick for tick in profiles if raining and tick <= raining[-1]]
    if not after:
        failures.append("no profile row lies inside the rain phase")
        return
    dry = max(float(row["depth_m"]) for row in pond(first))
    level = mean([float(row["bed_m"]) + float(row["depth_m"]) for row in pond(max(after))])
    print(f"  pond: deepest cell {dry * millimeters_per_meter:.3f} mm at tick {first}, level {level * millimeters_per_meter:.2f} mm at tick {max(after)} against the weir at {showcase_weir_level * millimeters_per_meter:.0f} mm")
    if dry > showcase_weir_tolerance:
        failures.append(f"the pond already holds {dry * millimeters_per_meter:.2f} mm at tick {first}, so it did not fill from dry")
    if level < showcase_weir_level - showcase_weir_tolerance:
        failures.append(f"the pond stands at {level * millimeters_per_meter:.2f} mm at the end of the rain, under its weir")


def command_showcase(args):
    scenario = showcase_scenario
    paths = {suffix: newest(scenario, suffix) for suffix in (heightfield_suffix, exchange_suffix, profile_suffix, immersion_suffix)}
    if None in paths.values():
        return 1
    failures = []
    if args.runs > 1:
        print(f"showcase: the newest {args.runs} runs")
        check_identical_runs(scenario, showcase_identical_kinds, args.runs, failures)

    heightfield = series_by_liquid(read_rows(paths[heightfield_suffix]))
    exchange = series_by_liquid(read_rows(paths[exchange_suffix]))
    profiles = profiles_by_tick(read_rows(paths[profile_suffix]))
    if set(heightfield) != {showcase_water, showcase_tinted}:
        print(f"showcase {paths[heightfield_suffix].name}: the heightfield books {sorted(heightfield)}, not water and the tinted liquid: FAIL")
        return 1
    water = heightfield[showcase_water]
    tinted = heightfield[showcase_tinted]
    dt = tick_seconds(water)
    area = showcase_cell * showcase_cell
    volume = area * showcase_depth_unit

    print(f"showcase {paths[heightfield_suffix].name}: ledger")
    for liquid, rows in heightfield.items():
        particles = {int(row["tick"]): int(row["particle_units"]) for row in exchange.get(liquid, [])}
        check_showcase_ledger(liquid, rows, particles, failures)
        check_rain_book(scenario, rows, failures, volume)
    check_separation(read_rows(paths[heightfield_suffix]), read_rows(paths[exchange_suffix]), failures, walled=False)

    print("showcase: weather, pooling and the springs")
    check_showcase_weather(water, tinted, exchange.get(showcase_water, []), dt, area, volume, failures)
    check_showcase_pond(water, profiles, failures)

    print("showcase: crates")
    check_release(scenario, showcase_layout(), game_crate_density, liquid_densities["water"], failures)

    print("showcase: player")
    player = [row for row in read_rows(paths[immersion_suffix]) if row["body"] == showcase_player]
    if not player:
        failures.append(f"the immersion trace has no {showcase_player} rows")
    else:
        check_wade("player", player, failures)
        check_swim("player", player, failures)
        check_float("player", player, player_densities["water"], failures)

    check_showcase_stills(args.stills, failures)

    for message in failures:
        print(f"  FAIL {message}")
    print(f"showcase {paths[heightfield_suffix].name}: {len(failures)} failures: {'PASS' if not failures else 'FAIL'}")
    return 0 if not failures else 1


def command_precip(args):
    path = newest(precip_scenario, precipitation_suffix)
    if path is None:
        return 1
    rows = read_rows(path)
    failures = []
    phases = {}
    for row in rows:
        phases.setdefault((float(row["rain_m_s"]), float(row["snow_m_s"])), []).append(row)
    settled = {key: group[precip_settle_rows:] for key, group in phases.items() if len(group) > precip_settle_rows}
    rain = sorted((key[0], group) for key, group in settled.items() if key[0] > 0.0)
    if len(rain) < 3:
        failures.append(f"only {len(rain)} rain rates were drawn")
    ratios = []
    for rate, group in rain:
        drawn = mean([int(row["drawn"]) for row in group])
        ratios.append(drawn / rate)
        print(f"  rain {rate * millimeters_per_meter * seconds_per_hour:.1f} mm/h: {drawn:.0f} drops drawn over {len(group)} frames")
    if ratios:
        reference = mean(ratios)
        for (rate, group), ratio in zip(rain, ratios):
            gap = relative_gap(ratio, reference)
            if gap > precip_count_tolerance:
                failures.append(f"at {rate * millimeters_per_meter * seconds_per_hour:.1f} mm/h the drawn count is {gap * 100:.1f} % off linear in the rate")
    sheltered = max(int(row["sheltered"]) for row in rows) if rows else 0
    print(f"  most drops drawn under the shelter in any frame: {sheltered}")
    if sheltered:
        failures.append(f"{sheltered} drops were drawn under the roof")
    worst = 0.0
    for group in settled.values():
        for row in group:
            if int(row["drawn"]) == 0:
                continue
            drift = math.atan2(float(row["drift_z_m_s"]), float(row["drift_x_m_s"]))
            wind = math.atan2(float(row["wind_z_m_s"]), float(row["wind_x_m_s"]))
            worst = max(worst, abs(math.degrees(math.remainder(drift - wind, 2.0 * math.pi))))
    print(f"  worst drift direction {worst:.2f} degrees from the wind")
    if worst > precip_drift_limit_deg:
        failures.append(f"the drift is {worst:.2f} degrees from the wind")
    splashes = sum(int(row["splashes"]) for _, group in rain for row in group)
    print(f"  {splashes} splashes counted in the rain phases")
    if not splashes:
        failures.append("no splash appeared on collision")
    if not any(key[1] > 0.0 for key in settled):
        failures.append("the snow phase is missing")
    for message in failures:
        print(f"  FAIL {message}")
    print(f"precip {path.name}: {len(failures)} failures: {'PASS' if not failures else 'FAIL'}")
    return 0 if not failures else 1


def read_png(path):
    import struct
    import zlib
    data = path.read_bytes()
    position = 8
    width = height = channels = 0
    compressed = bytearray()
    while position < len(data):
        length, kind = struct.unpack(">I4s", data[position:position + 8])
        body = data[position + 8:position + 8 + length]
        if kind == b"IHDR":
            width, height, depth, colour, _, _, interlace = struct.unpack(">IIBBBBB", body)
            if depth != 8 or interlace != 0 or colour not in (2, 6):
                raise ValueError(f"{path.name}: only 8-bit non-interlaced RGB or RGBA is read")
            channels = 3 if colour == 2 else 4
        elif kind == b"IDAT":
            compressed += body
        position += 12 + length
    raw = zlib.decompress(bytes(compressed))
    stride = width * channels
    pixels = bytearray(height * stride)
    previous = bytearray(stride)
    for y in range(height):
        start = y * (stride + 1)
        mode = raw[start]
        line = bytearray(raw[start + 1:start + 1 + stride])
        for x in range(stride):
            left = line[x - channels] if x >= channels else 0
            up = previous[x]
            corner = previous[x - channels] if x >= channels else 0
            if mode == 1:
                line[x] = (line[x] + left) & 0xFF
            elif mode == 2:
                line[x] = (line[x] + up) & 0xFF
            elif mode == 3:
                line[x] = (line[x] + (left + up) // 2) & 0xFF
            elif mode == 4:
                guess = left + up - corner
                pa, pb, pc = abs(guess - left), abs(guess - up), abs(guess - corner)
                line[x] = (line[x] + (left if pa <= pb and pa <= pc else up if pb <= pc else corner)) & 0xFF
        pixels[y * stride:(y + 1) * stride] = line
        previous = line
    return width, height, channels, pixels


def mean_colour(image, box):
    width, height, channels, pixels = image
    x0, y0, x1, y1 = int(box[0] * width), int(box[1] * height), int(box[2] * width), int(box[3] * height)
    total = [0.0, 0.0, 0.0]
    count = 0
    for y in range(y0, y1, 2):
        for x in range(x0, x1, 2):
            at = (y * width + x) * channels
            for c in range(3):
                total[c] += pixels[at + c] / 255.0
            count += 1
    return [value / count for value in total]


def luminance(colour):
    return 0.2126 * colour[0] + 0.7152 * colour[1] + 0.0722 * colour[2]


def to_lab(colour):
    linear = [c / 12.92 if c <= 0.04045 else ((c + 0.055) / 1.055) ** 2.4 for c in colour]
    x = (0.4124 * linear[0] + 0.3576 * linear[1] + 0.1805 * linear[2]) / 0.95047
    y = 0.2126 * linear[0] + 0.7152 * linear[1] + 0.0722 * linear[2]
    z = (0.0193 * linear[0] + 0.1192 * linear[1] + 0.9505 * linear[2]) / 1.08883
    f = [t ** (1.0 / 3.0) if t > 0.008856 else 7.787 * t + 16.0 / 116.0 for t in (x, y, z)]
    return (116.0 * f[1] - 16.0, 500.0 * (f[0] - f[1]), 200.0 * (f[1] - f[2]))


def newest_stills(prefix):
    found = sorted(screenshot_root.glob(f"{prefix}*"), key=lambda path: path.stat().st_mtime)
    return found[-1] if found else None


def png_extent(path):
    import struct
    return struct.unpack(">II", path.read_bytes()[16:24])


def check_cover(folder, failures):
    floor = {name: mean_colour(read_png(folder / f"{name}.png"), cover_floor_box) for name in ("dry", "wet", "snow", "puddle")}
    for name, colour in floor.items():
        print(f"  {name}: floor rgb ({colour[0]:.3f}, {colour[1]:.3f}, {colour[2]:.3f}) luminance {luminance(colour):.3f}")
    dry = luminance(floor["dry"])
    if luminance(floor["wet"]) > dry * wet_darkening:
        failures.append(f"rain did not darken the floor: {luminance(floor['wet']):.3f} against dry {dry:.3f}")
    if luminance(floor["snow"]) < dry * snow_brightening:
        failures.append(f"snow did not brighten the floor: {luminance(floor['snow']):.3f} against dry {dry:.3f}")
    blue_ratio = lambda colour: colour[2] / max(colour[0], 1e-6)
    pooled = {name: mean_colour(read_png(folder / f"{name}.png"), cover_puddle_box) for name in ("dry", "puddle")}
    print(f"  puddle box blue/red: dry {blue_ratio(pooled['dry']):.3f}, puddle {blue_ratio(pooled['puddle']):.3f}")
    if blue_ratio(pooled["puddle"]) < blue_ratio(pooled["dry"]) * puddle_blue_gain:
        failures.append(f"no puddle reflection: blue/red {blue_ratio(pooled['puddle']):.3f} against dry {blue_ratio(pooled['dry']):.3f}")


def check_two_stills(folder, failures):
    image = read_png(folder / "pools.png")
    amber = mean_colour(image, two_amber_box)
    water = mean_colour(image, two_water_box)
    lab_amber, lab_water = to_lab(amber), to_lab(water)
    delta = math.dist(lab_amber, lab_water)
    print(f"  amber pool rgb ({amber[0]:.3f}, {amber[1]:.3f}, {amber[2]:.3f}), water pool rgb ({water[0]:.3f}, {water[1]:.3f}, {water[2]:.3f}), delta E {delta:.1f}")
    if delta < two_liquid_delta_e:
        failures.append(f"the two liquids differ by delta E {delta:.1f}, under {two_liquid_delta_e}")


def luminance_grid(image, box):
    width, height, channels, pixels = image
    x0, y0, x1, y1 = int(box[0] * width), int(box[1] * height), int(box[2] * width), int(box[3] * height)
    return [[luminance([pixels[(y * width + x) * channels + c] / 255.0 for c in range(3)]) for x in range(x0, x1)] for y in range(y0, y1)]


def tile_of(image):
    return max(round(region_tile * image[1] / region_tile_rows), 2)


def tile_spreads(grid, tile):
    spreads = []
    for row, top in enumerate(range(0, len(grid) - tile + 1, tile)):
        for column, left in enumerate(range(0, len(grid[0]) - tile + 1, tile)):
            spreads.append((statistics.pstdev(grid[y][x] for y in range(top, top + tile) for x in range(left, left + tile)), row, column))
    return spreads


def local_spread(grid, tile):
    return mean([spread for spread, _, _ in tile_spreads(grid, tile)])


def mean_of_boxes(image, boxes):
    colours = [mean_colour(image, box) for box in boxes]
    return [mean([colour[c] for colour in colours]) for c in range(3)]


def delta_e(first, second):
    return math.dist(to_lab(first), to_lab(second))


def blank_still(image):
    width, height, channels, pixels = image
    sampled = [luminance([pixels[(y * width + x) * channels + c] / 255.0 for c in range(3)]) for y in range(0, height, 16) for x in range(0, width, 16)]
    return statistics.pstdev(sampled) < region_blank_spread


def read_region_stills(folder):
    stills = {}
    for name in region_still_names:
        path = folder / f"{name}.png"
        if not path.is_file():
            return None, f"{name}.png is missing"
        stills[name] = read_png(path)
        if blank_still(stills[name]):
            return None, f"{name}.png is blank"
    sizes = {name: image[:2] for name, image in stills.items()}
    if len(set(sizes.values())) > 1:
        return None, "the stills differ in size: " + ", ".join(f"{name} {width}x{height}" for name, (width, height) in sizes.items())
    closed = stills["closed"]
    if delta_e(mean_colour(closed, region_crate_box), mean_colour(closed, region_wall_box)) < region_crate_delta_e:
        return None, "the crate does not show through the closed pool, so the scene behind the liquid was not captured"
    return stills, ""


def measure_region(stills):
    calm, closed, splash = stills["calm"], stills["closed"], stills["splash"]
    surface = mean_of_boxes(calm, region_surface_boxes)
    tile = tile_of(calm)
    found = {"width": calm[0], "height": calm[1], "tile": tile}
    for half, box in region_top_boxes.items():
        found[f"top_{half}"] = delta_e(mean_colour(calm, box), surface)
        found[f"top_{half}_closed"] = delta_e(mean_colour(calm, box), mean_colour(closed, box))
    top_spread = mean([local_spread(luminance_grid(calm, box), tile) for box in region_top_boxes.values()])
    surface_spread = mean([local_spread(luminance_grid(calm, box), tile) for box in region_surface_boxes])
    found["top_spread"] = top_spread
    found["surface_spread"] = surface_spread
    found["grain"] = top_spread / max(surface_spread, 1.0 / 255.0)
    wall = mean_colour(calm, region_wall_box)
    found["wall"] = delta_e(wall, mean_of_boxes(calm, region_wall_beside_boxes))
    found["wall_closed"] = delta_e(wall, mean_colour(closed, region_wall_box))
    found["wall_spread"] = local_spread(luminance_grid(calm, region_wall_box), tile)
    found["wall_grain"] = found["wall_spread"] / max(surface_spread, 1.0 / 255.0)
    found["crate_closed"] = delta_e(mean_colour(calm, region_crate_box), mean_colour(closed, region_crate_box))
    reference = statistics.median(value for row in luminance_grid(closed, region_splash_box) for value in row)
    above = [value for row in luminance_grid(splash, region_splash_box) for value in row]
    found["dark"] = sum(1 for value in above if value < reference * region_dark_fraction) / len(above)
    return found


def check_region(runs, folder_override):
    failures = []
    folders = [Path(folder_override)] if folder_override else sorted(screenshot_root.glob(f"{region_still_prefix}*"), key=lambda path: path.stat().st_mtime, reverse=True)
    measured = []
    for folder in folders:
        if len(measured) == runs:
            break
        stills, reason = read_region_stills(folder)
        if stills is None:
            print(f"  {folder.name}: rejected, {reason}")
            continue
        found = measure_region(stills)
        measured.append(found)
        print(f"  {folder.name}: stills {found['width']}x{found['height']}, grain measured over {found['tile']} px tiles ({region_tile} px per {region_tile_rows} rows)")
        top = max(found["top_near_closed"], found["top_far_closed"])
        print(f"    top against the closed pool: near delta E {found['top_near_closed']:.1f}, far delta E {found['top_far_closed']:.1f}; against the surface beside it (reported): near {found['top_near']:.1f}, far {found['top_far']:.1f}")
        print(f"    grain: local luminance spread {found['top_spread']:.4f} on the top against {found['surface_spread']:.4f} on the surface, {found['grain']:.2f}x")
        print(f"    wall band: delta E {found['wall_closed']:.1f} against the closed pool, local luminance spread {found['wall_spread']:.4f}, {found['wall_grain']:.2f}x the surface; delta E {found['wall']:.1f} against the surface beside it (reported)")
        print(f"    crate seen through the region: delta E {found['crate_closed']:.1f} against the closed pool (reported)")
        print(f"    splash: {found['dark'] * 100.0:.2f} % of the pixels above the region are darker than {region_dark_fraction} of the closed pool there (reported)")
        if top > region_top_delta_e:
            failures.append(f"{folder.name}: the region's top differs from the closed pool by delta E {top:.1f}, over {region_top_delta_e}")
        if found["grain"] > region_grain_ratio:
            failures.append(f"{folder.name}: the region's top is {found['grain']:.2f}x as grainy as the surface, over {region_grain_ratio}")
        if found["wall_closed"] > region_wall_delta_e:
            failures.append(f"{folder.name}: the band under the region's near rim differs from the closed pool by delta E {found['wall_closed']:.1f}, over {region_wall_delta_e}")
        if found["wall_grain"] > region_wall_grain_ratio:
            failures.append(f"{folder.name}: the band under the region's near rim is {found['wall_grain']:.2f}x as grainy as the surface, over {region_wall_grain_ratio}")
    if len(measured) < runs:
        failures.append(f"only {len(measured)} of {runs} runs have usable stills")
    return failures


def stamp_seconds(stamp):
    day, time = stamp.split("_")
    return int(day) * 86400 + int(time[:2]) * 3600 + int(time[2:4]) * 60 + int(time[4:6])


def sweep_trace(folder):
    taken = stamp_seconds(folder.name[len(region_sweep_prefix):])
    found = [(abs(stamp_seconds(path.name[:15]) - taken), path) for path in traces(region_sweep_scenario, exchange_suffix)]
    near = [entry for entry in found if entry[0] <= region_sweep_pairing_s]
    return min(near)[1] if near else None


def sweep_ticks(exchange, scale):
    mean_limit = exchange_quiet_mean * math.sqrt(scale)
    body_limit = exchange_quiet_body * math.sqrt(scale)
    ticks = {}
    for row in exchange:
        if row["active"] == "1":
            quiet = float(row["mean_particle_speed_m_s"]) < mean_limit and float(row["peak_body_speed_m_s"]) < body_limit
            ticks[int(row["tick"])] = "quiet" if quiet else "impact"
    return ticks


def sweep_offset(rows, close_tick):
    steps = {}
    for before, after in zip(rows, rows[1:]):
        if after[0] == before[0] + 1:
            steps[after[0]] = abs(after[3] - before[3]) + abs(after[5] - before[5])
    window = {frame: step for frame, step in steps.items() if close_tick - region_sweep_offset_reach <= frame <= close_tick}
    if not window:
        return None
    return close_tick - max(window, key=window.get)


def wall_steps(path):
    if not path.exists():
        return {}
    rows = [row for row in read_rows(path) if int(row["pairs"]) > 0 and "corner_top_m" in row]
    return {int(row["tick"]): (float(row["rim_top_m"]) - float(row["inner_top_m"]), float(row["corner_top_m"]) - float(row["inner_top_m"])) for row in rows}


def check_sweep(folder_override):
    failures = []
    folders = [Path(folder_override)] if folder_override else sorted(screenshot_root.glob(f"{region_sweep_prefix}*"), key=lambda path: path.stat().st_mtime)
    if not folders:
        return [f"no stills under {screenshot_root} for {region_sweep_scenario}"]
    folder = folders[-1]
    trace = sweep_trace(folder)
    if trace is None:
        return [f"{folder.name}: no exchange trace of {region_sweep_scenario} written within {region_sweep_pairing_s} s of the stills"]
    particles = trace.with_name(trace.name.replace(exchange_suffix, particle_suffix))
    ticks = sweep_ticks(read_rows(trace), particle_scale(read_rows(particles)))
    closed = read_png(folder / "closed.png")
    tile = tile_of(closed)
    stills = sorted(path for path in folder.glob("f*.png"))
    print(f"  {folder.name}: {len(stills)} stills, exchange trace {trace.name}, grain over {tile} px tiles")
    measured = []
    for path in stills:
        frame = int(path.stem[1:])
        image = read_png(path)
        if image[:2] != closed[:2]:
            failures.append(f"{path.name} is {image[0]}x{image[1]}, closed.png is {closed[0]}x{closed[1]}")
            continue
        surface_spread = mean([local_spread(luminance_grid(image, box), tile) for box in region_surface_boxes])
        floor = max(surface_spread, 1.0 / 255.0)
        band_tiles = tile_spreads(luminance_grid(image, region_wall_box), tile)
        band_grain = mean([spread for spread, _, _ in band_tiles]) / floor
        worst_tile = max(band_tiles)
        top_grain = mean([local_spread(luminance_grid(image, box), tile) for box in region_top_boxes.values()]) / floor
        band_delta = delta_e(mean_colour(image, region_wall_box), mean_colour(closed, region_wall_box))
        top_delta = max(delta_e(mean_colour(image, box), mean_colour(closed, box)) for box in region_top_boxes.values())
        measured.append((frame, band_grain, band_delta, top_grain, top_delta, (worst_tile[0] / floor, worst_tile[1], worst_tile[2])))
    if not ticks:
        return failures + [f"{trace.name}: the region never opened"]
    close_tick = max(ticks) + 1
    offset = sweep_offset([(frame, None, *values) for frame, *values in measured], close_tick)
    if offset is None:
        return failures + [f"{folder.name}: no stills within {region_sweep_offset_reach} frames before the close at tick {close_tick}, so stills cannot be matched to ticks"]
    print(f"  frame-to-tick: the trace holds the region open over ticks {min(ticks)}-{max(ticks)}; the stills change most sharply on frame {close_tick - offset}, read as the close at tick {close_tick}, so tick = frame + {offset}")
    rows = [(frame, ticks.get(frame + offset, "closed"), *values) for frame, *values in measured]
    steps = wall_steps(trace.with_name(trace.name.replace(exchange_suffix, border_suffix)))
    for frame, state, band_grain, band_delta, top_grain, top_delta, worst in rows:
        step = steps.get(frame + offset)
        walls = f"; rim step {step[0] * millimeters_per_meter:+.2f} mm, corner step {step[1] * millimeters_per_meter:+.2f} mm" if step else ""
        print(f"    f{frame:04} tick {frame + offset:4} {state:6s} rim band grain {band_grain:.2f}x delta E {band_delta:.1f}, worst tile {worst[0]:.2f}x at row {worst[1]} column {worst[2]}; top grain {top_grain:.2f}x delta E {top_delta:.1f}{walls}")
    quiet_steps = [steps[row[0] + offset] for row in rows if row[1] == "quiet" and row[0] + offset in steps]
    if quiet_steps:
        print(f"  quiet open ticks' wall steps (reported): rim {mean([step[0] for step in quiet_steps]) * millimeters_per_meter:+.2f} mm mean, corner {mean([step[1] for step in quiet_steps]) * millimeters_per_meter:+.2f} mm mean from the strip's innermost cells")
    quiet = [row for row in rows if row[1] == "quiet"]
    impact = [row for row in rows if row[1] == "impact"]
    if impact:
        print(f"  impact ticks (reported): {len(impact)}, rim band grain {min(row[2] for row in impact):.2f}-{max(row[2] for row in impact):.2f}x")
    closing = [row for row in rows if row[1] == "closed" and close_tick <= row[0] + offset < close_tick + region_sweep_close_frames]
    if closing:
        print(f"  close (reported): rim band grain " + ", ".join(f"{row[2]:.2f}x on tick {row[0] + offset}" for row in closing))
    if quiet:
        tiles = collections.Counter((row[6][1], row[6][2]) for row in quiet)
        print(f"  quiet open ticks' worst band tile (reported): " + ", ".join(f"row {at[0]} column {at[1]} on {count}" for at, count in tiles.most_common()))
    if not quiet:
        failures.append(f"{folder.name}: no still falls on a quiet open tick")
    else:
        worst = max(quiet, key=lambda row: row[2])
        print(f"  quiet open ticks (judged): {len(quiet)}, rim band grain {min(row[2] for row in quiet):.2f}-{worst[2]:.2f}x against {region_sweep_grain_ratio}x, mean {mean([row[2] for row in quiet]):.2f}x")
        for frame, _, band_grain, *_ in quiet:
            if band_grain > region_sweep_grain_ratio:
                failures.append(f"f{frame:04}: the rim band is {band_grain:.2f}x as grainy as the surface, over {region_sweep_grain_ratio}")
    return failures


def pixel_luminance(image, x, y):
    width, _, channels, pixels = image
    at = (y * width + x) * channels
    return luminance([pixels[at + c] / 255.0 for c in range(3)])


def mean_of_pixels(image, points):
    width, _, channels, pixels = image
    total = [0.0, 0.0, 0.0]
    for x, y in points:
        at = (y * width + x) * channels
        for c in range(3):
            total[c] += pixels[at + c] / 255.0
    return [value / len(points) for value in total]


def pixel_spread(image, points, tile):
    tiles = collections.defaultdict(list)
    for x, y in points:
        tiles[(x // tile, y // tile)].append(pixel_luminance(image, x, y))
    return mean([statistics.pstdev(values) for values in tiles.values() if 2 * len(values) >= tile * tile])


def drop_region_pixels(image):
    width, height = image[:2]
    corners = [(x * width, y * height) for x, y in drop_region_quad]
    (ax, ay), (bx, by) = corners[0], corners[1]
    band_rows = drop_band_rows * height
    interior, band = [], []
    for y in range(int(min(c[1] for c in corners)), int(max(c[1] for c in corners)) + 1):
        for x in range(int(min(c[0] for c in corners)), int(max(c[0] for c in corners)) + 1):
            sides = [(qx - px) * (y - py) - (qy - py) * (x - px) for (px, py), (qx, qy) in zip(corners, corners[1:] + corners[:1])]
            if not (all(side >= 0.0 for side in sides) or all(side <= 0.0 for side in sides)):
                continue
            below = y - (ay + (x - ax) * (by - ay) / (bx - ax))
            (band if below <= band_rows else interior).append((x, y))
    return interior, band


def comb_ratio(image, box):
    width, height = image[:2]
    x0, y0, x1, y1 = int(box[0] * width), int(box[1] * height), int(box[2] * width), int(box[3] * height)
    across = down = 0.0
    for y in range(y0, y1 - 1):
        for x in range(x0, x1 - 1):
            here = pixel_luminance(image, x, y)
            across += abs(pixel_luminance(image, x + 1, y) - here)
            down += abs(pixel_luminance(image, x, y + 1) - here)
    return across / max(down, 1.0e-9)


def glint_pixels(image, box):
    width, height, channels, pixels = image
    count = 0
    for y in range(int(box[1] * height), int(box[3] * height)):
        for x in range(int(box[0] * width), int(box[2] * width)):
            at = (y * width + x) * channels
            if pixels[at] > drop_glint_red and pixels[at] > pixels[at + 2]:
                count += 1
    return count


def read_drop_stills(folder):
    stills = {}
    for name in drop_still_names:
        path = folder / f"{name}.png"
        if not path.is_file():
            return None, f"{name}.png is missing"
        stills[name] = read_png(path)
        if blank_still(stills[name]):
            return None, f"{name}.png is blank"
    sizes = {image[:2] for image in stills.values()}
    if len(sizes) > 1:
        return None, "the stills differ in size: " + ", ".join(f"{width}x{height}" for width, height in sorted(sizes))
    width, height = sizes.pop()
    if abs(width / height / drop_aspect - 1.0) > drop_aspect_tolerance:
        return None, f"the stills are {width}x{height}; the region boxes are placed for the attached aspect {drop_aspect:.3f}"
    return stills, ""


def measure_drop(stills):
    closed = stills["closed"]
    tile = tile_of(closed)
    interior, band = drop_region_pixels(closed)
    closed_interior, closed_band = mean_of_pixels(closed, interior), mean_of_pixels(closed, band)
    floor_interior = max(pixel_spread(closed, interior, tile), 1.0 / 255.0)
    floor_band = max(pixel_spread(closed, band, tile), 1.0 / 255.0)

    def against_closed(name):
        image = stills[name]
        return {
            "interior": delta_e(mean_of_pixels(image, interior), closed_interior),
            "interior_grain": pixel_spread(image, interior, tile) / floor_interior,
            "band": delta_e(mean_of_pixels(image, band), closed_band),
            "band_grain": pixel_spread(image, band, tile) / floor_band,
        }

    found = {name: against_closed(name) for name in ("open", "landing") + drop_closed_series}
    found["comb"] = comb_ratio(closed, drop_comb_box)
    found["glint"] = glint_pixels(stills["landing"], drop_glint_box)
    found["closed_glint"] = {name: glint_pixels(stills[name], drop_glint_box) for name in ("closed",) + drop_closed_series}
    found["tile"] = tile
    return found


def check_drop(runs, folder_override):
    failures = []
    folders = [Path(folder_override)] if folder_override else sorted(screenshot_root.glob(f"{drop_still_prefix}*"), key=lambda path: path.stat().st_mtime, reverse=True)
    judged = 0
    for folder in folders:
        if judged == runs:
            break
        stills, reason = read_drop_stills(folder)
        if stills is None:
            print(f"  {folder.name}: rejected, {reason}")
            continue
        judged += 1
        found = measure_drop(stills)
        series = [found[name] for name in drop_closed_series]
        print(f"  {folder.name}: grain over {found['tile']} px tiles")
        print(f"    closed series against closed.png (reported): interior delta E up to {max(row['interior'] for row in series):.2f}, grain up to {max(row['interior_grain'] for row in series):.2f}x; far band delta E up to {max(row['band'] for row in series):.2f}, grain up to {max(row['band_grain'] for row in series):.2f}x")
        open_row = found["open"]
        print(f"    open region at rest: interior delta E {open_row['interior']:.2f}, grain {open_row['interior_grain']:.2f}x; far band grain {open_row['band_grain']:.2f}x, delta E {open_row['band']:.2f} (reported)")
        print(f"    streaks under the pool's far edge (reported): horizontal over vertical luminance gradient {found['comb']:.3f}")
        landing = found["landing"]
        print(f"    landing (reported): interior delta E {landing['interior']:.2f}, grain {landing['interior_grain']:.2f}x; far band delta E {landing['band']:.2f}, grain {landing['band_grain']:.2f}x")
        ringed = max(found["closed_glint"].items(), key=lambda item: item[1])
        print(f"    warm glint pixels around the feet: {found['glint']} on landing, at most {ringed[1]} on the closed stills ({ringed[0]})")
        if found["glint"] > drop_landing_glint:
            failures.append(f"{folder.name}: {found['glint']} warm glint pixels around the feet on landing, over {drop_landing_glint}")
        if ringed[1] > drop_closed_glint:
            failures.append(f"{folder.name}: {ringed[1]} warm glint pixels around the feet on {ringed[0]}, over {drop_closed_glint}")
        if open_row["interior"] > drop_interior_delta_e:
            failures.append(f"{folder.name}: the open region differs from the closed pool by delta E {open_row['interior']:.2f}, over {drop_interior_delta_e}")
        if open_row["interior_grain"] > drop_interior_grain_ratio:
            failures.append(f"{folder.name}: the open region is {open_row['interior_grain']:.2f}x as grainy as the closed pool, over {drop_interior_grain_ratio}")
        if open_row["band_grain"] > drop_band_grain_ratio:
            failures.append(f"{folder.name}: the band along the region's far edge is {open_row['band_grain']:.2f}x as grainy as the closed pool, over {drop_band_grain_ratio}")
    if judged < runs:
        failures.append(f"only {judged} of {runs} runs have usable stills")
    return failures


def report_splash(folder_override):
    folder = Path(folder_override) if folder_override else newest_stills(splash_still_prefix)
    if folder is None or not folder.is_dir():
        print(f"render splash: no stills under {screenshot_root}")
        return 1
    for name in splash_still_names:
        path = folder / f"{name}.png"
        if not path.is_file():
            print(f"render splash {folder.name}: {name}.png is missing")
            return 1
        print(f"  {name}: {glint_pixels(read_png(path), splash_glint_box)} warm glint pixels where the arcs stood ahead of the feet")
    print(f"render splash {folder.name}: reported, not judged")
    return 0


def command_render(args):
    if args.case == "splash":
        return report_splash(args.folder)
    if args.case == "drop":
        failures = check_drop(1 if args.folder else args.runs, args.folder)
        for message in failures:
            print(f"  FAIL {message}")
        print(f"render drop: {len(failures)} failures: {'PASS' if not failures else 'FAIL'}")
        return 0 if not failures else 1
    if args.case == "sweep":
        failures = check_sweep(args.folder)
        for message in failures:
            print(f"  FAIL {message}")
        print(f"render sweep: {len(failures)} failures: {'PASS' if not failures else 'FAIL'}")
        return 0 if not failures else 1
    if args.case == "region":
        failures = check_region(1 if args.folder else args.runs, args.folder)
        for message in failures:
            print(f"  FAIL {message}")
        print(f"render region: {len(failures)} failures: {'PASS' if not failures else 'FAIL'}")
        return 0 if not failures else 1
    folder = Path(args.folder) if args.folder else newest_stills(cover_still_prefix if args.case == "cover" else two_still_prefix)
    if folder is None or not folder.is_dir():
        print(f"render: no stills for {args.case} under {screenshot_root}")
        return 1
    failures = []
    if args.case == "cover":
        check_cover(folder, failures)
    else:
        check_two_stills(folder, failures)
    for message in failures:
        print(f"  FAIL {message}")
    print(f"render {args.case} {folder.name}: {len(failures)} failures: {'PASS' if not failures else 'FAIL'}")
    return 0 if not failures else 1


def command_contact(args):
    found = traces(args.scenario, particle_suffix)
    if not found:
        print(f"contact: no particle trace under {bench_dir(args.scenario)}")
        return 1
    rows = [row for row in read_rows(found[-1]) if row.get("foreign_close", "") != ""]
    if not rows:
        print(f"contact {found[-1].name}: the trace has no contact columns")
        return 1
    for liquid in sorted({row["liquid"] for row in rows}):
        own = [row for row in rows if row["liquid"] == liquid]
        gaps = [float(row["foreign_gap_m"]) for row in own if row["foreign_gap_m"]]
        close = max(int(row["foreign_close"]) for row in own)
        band = max(float(row["foreign_band_m"]) for row in own)
        gap = f"{min(gaps) * 1000.0:.3f} mm" if gaps else "never in contact"
        print(f"  {liquid}: closest foreign neighbour {gap}, at most {close} particles closer than half a spacing, contact band up to {band * 1000.0:.1f} mm wide")
    print(f"contact {found[-1].name}: reported, not judged")
    return 0


def bench_tables(path):
    percentiles = {}
    peaks = {}
    section = None
    for line in path.read_text().splitlines():
        if line.startswith("tag "):
            section = "tags"
            continue
        if line.startswith("pass "):
            section = "gpu"
            continue
        fields = line.split()
        if not fields or section is None or not fields[0][0] in ":g":
            continue
        name = fields[0].lstrip(":").split("#")[0]
        if section == "tags" and len(fields) >= 10:
            percentiles[name] = {"p50": float(fields[1]), "p95": float(fields[3]), "peak": float(fields[7])}
        elif section == "gpu" and len(fields) >= 6:
            peaks[name] = float(fields[3])
    return percentiles, peaks


class profile_cursor:
    def __init__(self, data):
        self.data = data
        self.at = profile_header_bytes

    def word(self):
        value = struct.unpack_from("<I", self.data, self.at)[0]
        self.at += 4
        return value

    def text(self):
        length = self.word()
        value = self.data[self.at:self.at + length].decode()
        self.at += length
        return value

    def schema(self):
        return [(self.text(), self.text(), self.word()) for _ in range(self.word())]

    def block_end(self):
        length = self.word()
        return self.at + length


def profile_nodes(cursor, schemas):
    if "frame" not in schemas:
        schemas["frame"] = cursor.schema()
    nodes = []
    for name, _, size in schemas["frame"]:
        if size:
            cursor.at += size
            continue
        end = cursor.block_end()
        if name == "nodes":
            count = cursor.word()
            if "node" not in schemas:
                fields = {}
                stride = 0
                for field, _, width in cursor.schema():
                    if not width:
                        raise ValueError(f"the profile's node field {field} has no fixed width")
                    fields[field] = (stride, width)
                    stride += width
                schemas["node"] = (fields, stride)
            fields, stride = schemas["node"]
            for _ in range(count):
                if not cursor.data[cursor.at + fields["open"][0]]:
                    nodes.append({field: int.from_bytes(cursor.data[cursor.at + offset:cursor.at + offset + width], "little") for field, (offset, width) in fields.items() if field in ("tag", "trace_id", "start", "stop", "self")})
                cursor.at += stride
        cursor.at = end
    return nodes


def profile_frame(cursor, schemas):
    totals = {}
    for node in profile_nodes(cursor, schemas):
        totals[node["tag"]] = totals.get(node["tag"], 0) + node["self"]
    return totals


def profile_timeline(path):
    cursor = profile_cursor(path.read_bytes())
    magic, version = struct.unpack_from("<II", cursor.data, 0)
    if magic != profile_magic or version != profile_version:
        raise ValueError(f"{path.name} is not a version {profile_version} profile")
    tags = []
    frames = []
    schemas = {}
    for name, _, size in cursor.schema():
        if size:
            cursor.at += size
            continue
        end = cursor.block_end()
        if name == "tags":
            tags = [cursor.text().lstrip(":").split("#")[0] for _ in range(cursor.word())]
        elif name == "recorded":
            frames = [profile_nodes(cursor, schemas) for _ in range(cursor.word())]
        cursor.at = end
    return [[{**node, "name": tags[node["tag"]]} for node in frame] for frame in frames]


def profile_series(path, names):
    cursor = profile_cursor(path.read_bytes())
    magic, version = struct.unpack_from("<II", cursor.data, 0)
    if magic != profile_magic or version != profile_version:
        raise ValueError(f"{path.name} is not a version {profile_version} profile")
    tags = []
    frames = []
    schemas = {}
    for name, _, size in cursor.schema():
        if size:
            cursor.at += size
            continue
        end = cursor.block_end()
        if name == "tags":
            tags = [cursor.text() for _ in range(cursor.word())]
        elif name == "recorded":
            frames = [profile_frame(cursor, schemas) for _ in range(cursor.word())]
        cursor.at = end
    found = {}
    for index, tag in enumerate(tags):
        name = tag.lstrip(":").split("#")[0]
        samples = [frame.get(index, 0) / nanoseconds_per_microsecond for frame in frames]
        if name in names and any(samples):
            found[name] = samples
    return found


def profile_percentiles(path, names, active_only=False):
    found = {}
    for name, series in profile_series(path, names).items():
        samples = sorted(sample for sample in series if sample > 0 or not active_only)
        found[name] = {key: samples[min(int(fraction * (len(samples) - 1) + 0.5), len(samples) - 1)] for key, fraction in (("p50", 0.5), ("p95", 0.95), ("peak", 1.0))}
    return found


def pass_tables(summary):
    percentiles, peaks = bench_tables(summary)
    profile = summary.with_suffix(".gsprof")
    if profile.exists():
        percentiles.update(profile_percentiles(profile, {cost_clock_tag} | {name for group in cost_groups.values() for name in group["tags"]}))
    return percentiles, peaks


def allocating_steps(rows, segments):
    found = []
    for row in rows:
        counts = {segment: int(row[f"{segment}_allocations"]) for segment in segments}
        if any(counts.values()):
            found.append((int(row["first_tick"]), counts))
    return found


def describe_allocations(found):
    return ", ".join(f"tick {tick} ({' '.join(f'{segment} {count}' for segment, count in counts.items() if count)})" for tick, counts in found)


def cost_family_of(args):
    family = cost_families[args.family]
    return {
        "particles": family["particles"] if args.particles is None else args.particles,
        "substeps": family["substeps"] if args.substeps is None else args.substeps,
        "iterations": family["iterations"] if args.iterations is None else args.iterations,
        "gated": family["gated"],
        "limits_ms": family["limits_ms"].get(args.case, {}),
    }


def read_run_record(path):
    with path.open(newline="") as handle:
        return {row["key"]: row["value"] for row in csv.DictReader(handle)}


def build_of(record):
    root = Path(record["resource_root"])
    snapshot = root.parent.name if root.name == "root" and root.parent.parent.name == "snapshots" else None
    key = (record["resource_root"], record["executable"], record["executable_bytes"], record["executable_written"])
    return {"key": key, "snapshot": snapshot, "record": record}


def describe_build(build):
    record = build["record"]
    where = f"snapshot {build['snapshot']}" if build["snapshot"] else "the live tree, whose shaders are compiled from the tree at run time and so are not pinned"
    return f"{where}: {record['executable']}, {record['executable_bytes']} bytes, written {record['executable_written']}, resources {record['resource_root']}"


def select_build(classified, wanted, allow_unpinned):
    identified = [run["build"] for run in classified if run["build"] is not None]
    if wanted is not None:
        named = [build for build in identified if build["snapshot"] == wanted]
        return named[-1] if named else None
    eligible = [build for build in identified if build["snapshot"] is not None or allow_unpinned]
    return eligible[-1] if eligible else None


def cost_run_class(summary, clock_ms, gated, paired, build, selected, allow_unpinned):
    if build is None:
        return "unidentified"
    if build["snapshot"] is None and not allow_unpinned:
        return "unpinned"
    if selected is None or build["key"] != selected["key"]:
        return "other build"
    if not paired:
        return "no traces"
    if not gated:
        return "counted"
    if not summary_quiet(summary):
        return "unleased"
    if clock_ms is None:
        return "no control"
    if clock_ms > cost_clock_gate_ms:
        return "slow clock"
    return "counted"


def cost_runs(scenario, family, args, suffixes, required):
    every = sorted((path for path in bench_dir(scenario).glob("*.txt") if not path.name.endswith(".diff.txt")), key=lambda path: path.stat().st_mtime)
    candidates = [(summary, every[index - 1] if index else None, every[index + 1] if index + 1 < len(every) else None) for index, summary in enumerate(every) if summary.stem >= args.since]
    if not family["gated"]:
        candidates = candidates[-args.runs:]
    found = {suffix: traces(scenario, suffix) for suffix in (*suffixes, run_suffix)}
    classified = []
    for summary, earlier, later in candidates:
        percentiles, peaks = pass_tables(summary)
        paired = {suffix: trace_written_by(summary, later, found[suffix]) for suffix in suffixes}
        record = trace_written_by(summary, later, found[run_suffix])
        clock_ms = percentiles[cost_clock_tag]["p50"] / 1000.0 if cost_clock_tag in percentiles else None
        classified.append({"summary": summary, "earlier": earlier, "percentiles": percentiles, "peaks": peaks, "traces": paired, "clock_ms": clock_ms, "build": build_of(read_run_record(record)) if record is not None else None, "paired": all(paired[suffix] is not None for suffix in required)})
    selected = select_build(classified, args.build, args.allow_unpinned)
    for run in classified:
        run["class"] = cost_run_class(run["summary"], run["clock_ms"], family["gated"], run["paired"], run["build"], selected, args.allow_unpinned)
    judged = [run for run in classified if run["class"] == "counted"][-args.runs:]
    return classified, judged, selected


def report_cost_runs(classified, judged, selected, runs, failures):
    if selected is None:
        failures.append("no run since --since carries a run record of the build asked for, so nothing can be judged")
    else:
        print(f"  judged build: {describe_build(selected)}")
    for run in classified:
        clock = f"{run['clock_ms']:.4f} ms" if run["clock_ms"] is not None else "absent"
        build = run["build"]
        origin = "no run record" if build is None else (f"snapshot {build['snapshot']}" if build["snapshot"] else "live tree")
        print(f"  {run['summary'].stem}: {origin}, sdf_grid p50 {clock} against the {cost_clock_gate_ms:.2f} ms clock gate, quiet machine {'yes' if summary_quiet(run['summary']) else 'no'}, {run['class']}{', judged' if run in judged else ''}")
    if len(judged) < runs:
        tally = {}
        for run in classified:
            if run["class"] != "counted":
                tally[run["class"]] = tally.get(run["class"], 0) + 1
        reasons = ", ".join(f"{count} {name}" for name, count in sorted(tally.items()))
        failures.append(f"{len(judged)} counted of {len(classified)} candidate runs, {runs} needed{': ' + reasons if reasons else ''}")


def least_squares(xs, ys):
    x_mean = mean(xs)
    y_mean = mean(ys)
    spread_x = sum((x - x_mean) ** 2 for x in xs)
    if spread_x == 0:
        return None
    slope = sum((x - x_mean) * (y - y_mean) for x, y in zip(xs, ys)) / spread_x
    return y_mean - slope * x_mean, slope


def report_cost_frames(run, stepped, every_row):
    profile = run["summary"].with_suffix(".gsprof")
    tag = cost_groups["fluid step"]["tags"][0]
    series = profile_series(profile, {tag, cost_clock_tag}) if profile.exists() else {}
    if tag not in series or cost_clock_tag not in series or len(series[tag]) != len(stepped):
        print(f"    per frame: the profile's {len(series.get(tag, []))} recorded frames cannot be paired with the {len(stepped)} measured steps (reported)")
        return
    frames = [{"tick": int(row["first_tick"]), "builds": int(row["list_builds"]), "step": step / 1000.0, "clock": clock / 1000.0} for row, step, clock in zip(stepped, series[tag], series[cost_clock_tag])]
    fast = [frame for frame in frames if frame["clock"] <= cost_clock_gate_ms]
    print(f"    per frame, paired in order with the step trace (reported): sdf_grid {spread([frame['clock'] for frame in frames])} ms, step over sdf_grid {spread([frame['step'] / frame['clock'] for frame in frames], digits=1)}, {len(fast)} of {len(frames)} frames at or under the {cost_clock_gate_ms:.2f} ms clock gate")
    if fast:
        steps = sorted(frame["step"] for frame in fast)
        fit = least_squares([frame["builds"] for frame in fast], [frame["step"] for frame in fast])
        line = f"step = {fit[0]:.3f} ms + {fit[1]:.3f} ms a list build" if fit else "list builds do not vary, so no fit"
        print(f"    on those frames: step p50 {steps[len(steps) // 2]:.3f} ms, peak {steps[-1]:.3f} ms; {line}")
    if every_row:
        for frame in frames:
            print(f"      tick {frame['tick']}: {frame['builds']} list builds, step {frame['step']:.3f} ms, sdf_grid {frame['clock']:.3f} ms")


def gpu_passes(frame, trace_id):
    return [node for node in frame if node["trace_id"] == trace_id and not node["name"].startswith(step_mark_prefix) and node["stop"] > node["start"]]


def overlap_ms(node, others):
    return sum(max(0, min(other["stop"], node["stop"]) - max(other["start"], node["start"])) for other in others) / nanoseconds_per_millisecond


def idle_before_ms(node, frame, previous_frame):
    if previous_frame is None:
        return None
    earlier = gpu_passes(previous_frame, node["trace_id"])
    if not earlier:
        return None
    since = max(other["stop"] for other in earlier)
    busy = sum(max(0, min(other["stop"], node["start"]) - max(other["start"], since)) for other in gpu_passes(frame, node["trace_id"]) if other is not node)
    return (node["start"] - since - busy) / nanoseconds_per_millisecond


def step_timeline(frame, tag, previous_frame):
    steps = [node for node in frame if node["name"] == tag]
    if len(steps) != 1:
        return None
    step = steps[0]
    lane = [node for node in frame if node["trace_id"] == step["trace_id"] and node is not step]
    marks = [node for node in lane if node["name"].startswith(step_mark_prefix) and step["start"] <= node["start"] <= step["stop"]]
    passes = [node for node in gpu_passes(frame, step["trace_id"]) if node is not step]
    sections = {}
    for node in marks:
        sections[node["name"]] = sections.get(node["name"], 0.0) + (node["stop"] - node["start"]) / nanoseconds_per_millisecond
    before = [node for node in passes if node["start"] < step["start"]]
    previous = max(before, key=lambda node: node["start"]) if before else None
    return {
        "step": (step["stop"] - step["start"]) / nanoseconds_per_millisecond,
        "lead": (min(node["start"] for node in marks) - step["start"]) / nanoseconds_per_millisecond if marks else None,
        "sections": sections,
        "previous": previous["name"] if previous else None,
        "gap": (step["start"] - previous["stop"]) / nanoseconds_per_millisecond if previous else None,
        "idle": idle_before_ms(step, frame, previous_frame),
        "overlap": overlap_ms(step, passes),
        "passes": {name: sum((node["stop"] - node["start"]) / nanoseconds_per_millisecond for node in passes if node["name"] == name) for name in {node["name"] for node in passes}},
    }


def pearson(xs, ys):
    if len(xs) < 2:
        return None
    x_mean = mean(xs)
    y_mean = mean(ys)
    spread_x = math.sqrt(sum((x - x_mean) ** 2 for x in xs))
    spread_y = math.sqrt(sum((y - y_mean) ** 2 for y in ys))
    if spread_x == 0 or spread_y == 0:
        return None
    return sum((x - x_mean) * (y - y_mean) for x, y in zip(xs, ys)) / (spread_x * spread_y)


def liquid_pass_figures(profile):
    series = profile_series(profile, set(run_pass_tags))
    timeline = profile_timeline(profile)
    figures = {}
    for tag in run_pass_tags:
        samples = sorted(sample / 1000.0 for sample in series.get(tag, []) if sample > 0)
        if not samples:
            continue
        overlaps = []
        for frame in timeline:
            for node in frame:
                if node["name"] == tag:
                    overlaps.append(overlap_ms(node, [other for other in gpu_passes(frame, node["trace_id"]) if other is not node]))
        figures[tag] = {
            "mean": mean(samples),
            "p95": samples[min(int(0.95 * (len(samples) - 1) + 0.5), len(samples) - 1)],
            "overlap": mean(overlaps) if overlaps else None,
        }
    return figures


def stills_before(summary, earlier, prefix):
    start = earlier.stat().st_mtime if earlier is not None else float("-inf")
    end = summary.stat().st_mtime
    found = [folder for folder in screenshot_root.glob(f"{prefix}*") if (folder / "open.png").exists() and start < (folder / "open.png").stat().st_mtime <= end]
    return max(found, key=lambda folder: (folder / "open.png").stat().st_mtime) if found else None


def run_log_facts(summary, scenario):
    written = summary.stat().st_mtime
    wrote = re.compile(rf"bench: wrote .*[\\/]{re.escape(scenario)}[\\/]{re.escape(summary.stem)}\.txt")
    for log in log_root.glob("*.log"):
        if not written - sweep_pairing_slack_s <= log.stat().st_mtime <= written + log_search_after_s:
            continue
        text = log.read_text(errors="replace")
        if not wrote.search(text):
            continue
        framebuffer = re.search(r"fb=(\d+x\d+)", text)
        return {"log": log.name, "framebuffer": framebuffer.group(1) if framebuffer else None, "debug_layer": "debug layer enabled" in text}
    return None


def pass_label(tag):
    return tag.split("::")[-2] if tag.endswith("::frame") else tag.split("::")[-1]


def report_liquid_passes(classified, scenario):
    listed = []
    for run in classified:
        profile = run["summary"].with_suffix(".gsprof")
        if run["class"] not in build_classes and profile.exists():
            figures = liquid_pass_figures(profile)
            if cost_clock_tag in figures:
                listed.append((run, figures, {tag: figure["mean"] / figures[cost_clock_tag]["mean"] for tag, figure in figures.items()}))
    if not listed:
        print("  pass means: no run of the judged build left a profile with the clock control in it (reported)")
        return
    median = {tag: statistics.median(scaled[tag] for _, _, scaled in listed if tag in scaled) for tag in run_pass_tags if any(tag in scaled for _, _, scaled in listed)}
    print(f"  pass means per run of the judged build, GPU ms; each ratio is the pass's mean over the run's own sdf_grid mean, against the median of that over the build's {len(listed)} runs, so the GPU clock cancels (reported):")
    slow_runs = 0
    for run, figures, scaled in listed:
        parts = []
        for tag in run_pass_tags:
            if tag not in figures:
                continue
            figure = figures[tag]
            overlap = f", overlapped {figure['overlap']:.3f}" if figure["overlap"] else ""
            ratio = "" if tag == cost_clock_tag else f" {scaled[tag] / median[tag]:.2f}x"
            parts.append(f"{pass_label(tag)} mean {figure['mean']:.3f} p95 {figure['p95']:.3f}{ratio}{overlap}")
        slow = [pass_label(tag) for tag in slow_run_tags if tag in scaled and scaled[tag] >= slow_run_ratio * median[tag]]
        slow_runs += 1 if slow else 0
        clock = f"{run['clock_ms']:.3f}" if run["clock_ms"] is not None else "absent"
        print(f"    {run['summary'].stem} ({run['class']}, sdf_grid p50 {clock}){', WHOLE-RUN SLOW in ' + ', '.join(slow) if slow else ''}: {'; '.join(parts)}")
        stills = stills_before(run["summary"], run["earlier"], f"{scenario}_2")
        extent = "no open still in this run's window" if stills is None else "still {}x{} in {}".format(*png_extent(stills / "open.png"), stills.name)
        facts = run_log_facts(run["summary"], scenario)
        logged = "its log has been rotated away" if facts is None else f"framebuffer {facts['framebuffer'] or 'not logged'}, DX12 debug layer {'on' if facts['debug_layer'] else 'off'}, log {facts['log']}"
        print(f"      {extent}; {logged}")
    print(f"  whole-run slow: {slow_runs} of {len(listed)} runs of the judged build (a splat, copy, composite or depth prepass mean, over the run's sdf_grid mean, at least {slow_run_ratio:.1f}x the build's median of that) (reported)")


def parity_line(name, even, odd):
    def part(values):
        return f"mean {mean(values):.3f} peak {max(values):.3f}" if values else "none"
    difference = mean(odd) - mean(even) if even and odd else 0.0
    return f"      {name}: even {part(even)}, odd {part(odd)}, odd - even {difference:+.3f} ms"


def report_cost_parity(run, stepped):
    profile = run["summary"].with_suffix(".gsprof")
    if not profile.exists():
        print("    parity: no profile beside the summary (reported)")
        return
    tag = cost_groups["fluid step"]["tags"][0]
    frames = profile_timeline(profile)
    timed = [timeline for timeline in (step_timeline(frame, tag, frames[index - 1] if index else None) for index, frame in enumerate(frames)) if timeline is not None]
    if len(timed) != len(stepped):
        print(f"    parity: {len(timed)} recorded frames carry one fluid step each, against {len(stepped)} measured steps, so they cannot be paired (reported)")
        return
    split = {0: [], 1: []}
    for row, timeline in zip(stepped, timed):
        split[int(row["first_tick"]) % 2].append(timeline)
    even, odd = split[0], split[1]
    marked = any(timeline["sections"] for timeline in timed)
    print(f"    parity of the fluid step on the GPU timeline, {len(even)} even and {len(odd)} odd ticks{'' if marked else ', no section marks recorded (run with Graphics.gpu_profiling.intra_pass_marks=true to split the step)'} (reported):")
    print(parity_line("fluid step span", [t["step"] for t in even], [t["step"] for t in odd]))
    if marked:
        print(parity_line("lead before the first section", [t["lead"] for t in even if t["lead"] is not None], [t["lead"] for t in odd if t["lead"] is not None]))
        for name in sorted({name for t in timed for name in t["sections"]}):
            print(parity_line(name, [t["sections"].get(name, 0.0) for t in even], [t["sections"].get(name, 0.0) for t in odd]))
    print(parity_line("other passes overlapping the step", [t["overlap"] for t in even], [t["overlap"] for t in odd]))
    print(parity_line("gap after the previous pass", [t["gap"] for t in even if t["gap"] is not None], [t["gap"] for t in odd if t["gap"] is not None]))
    print(parity_line("GPU idle since the previous frame's last pass", [t["idle"] for t in even if t["idle"] is not None], [t["idle"] for t in odd if t["idle"] is not None]))
    idled = [(row, t) for row, t in zip(stepped, timed) if t["idle"] is not None]
    correlation = pearson([t["idle"] for _, t in idled], [t["step"] for _, t in idled])
    print(f"      correlation of the step span with the GPU idle before it over {len(idled)} frames: {'none, no spread' if correlation is None else f'{correlation:+.2f}'}")
    for row, t in idled:
        print(f"        tick {row['first_tick']}: GPU idle {t['idle']:.3f} ms, step span {t['step']:.3f} ms")
    for parity, timelines in (("even", even), ("odd", odd)):
        counted = collections.Counter(t["previous"] for t in timelines)
        print(f"      previous pass on {parity} ticks: {', '.join(f'{name} {count}' for name, count in counted.most_common())}")
    names = {name for t in timed for name in t["passes"]}
    differing = sorted(((mean([t["passes"].get(name, 0.0) for t in odd]) - mean([t["passes"].get(name, 0.0) for t in even]), name) for name in names), key=lambda pair: -abs(pair[0]))
    print("      other passes on the step's GPU lane whose mean differs most between parities:")
    for _, name in differing[:parity_listed_passes]:
        print(parity_line(f"  {name}", [t["passes"].get(name, 0.0) for t in even], [t["passes"].get(name, 0.0) for t in odd]))


def judge_cost_group(name, group_name, total_ms, limits, failures):
    if group_name not in limits:
        return "reported"
    limit = limits[group_name]
    if total_ms > limit:
        failures.append(f"{name}: {group_name} p95 {total_ms:.3f} ms over {limit:.1f} ms")
        return f"against {limit:.1f} ms, OVER"
    return f"against {limit:.1f} ms, within"


def command_cost_window(args):
    family = cost_family_of(args)
    limits = family["limits_ms"]
    scenario = f"{args.family}_{args.case}"
    suffixes = (exchange_suffix, step_suffix, particle_suffix)
    classified, judged, selected = cost_runs(scenario, family, args, suffixes, suffixes)
    passes = family["substeps"] * (2 * family["iterations"] + 1)
    tag = cost_groups["fluid step"]["tags"][0]
    failures = []
    report_cost_runs(classified, judged, selected, args.runs, failures)
    report_liquid_passes(classified, scenario)
    if args.frames:
        for run in classified:
            if run["class"] not in ("no traces", *build_classes):
                print(f"  {run['summary'].name} ({run['class']})")
                report_cost_frames(run, read_rows(run["traces"][step_suffix])[-cost_window_frames:], True)
                report_cost_parity(run, read_rows(run["traces"][step_suffix])[-cost_window_frames:])
    allocation_judged = [run for run in classified if run["class"] in leased_build_classes]
    for run in allocation_judged:
        name = run["summary"].name
        stepped = read_rows(run["traces"][step_suffix])[-cost_window_frames:]
        allocating = allocating_steps(stepped, cost_fluid_segments)
        if allocating:
            failures.append(f"{name}: fluid code allocated on {len(allocating)} of the {len(stepped)} measured frames: {describe_allocations(allocating[:cost_allocation_listed])}")
        recording = allocating_steps(stepped, cost_recording_segments)
        if recording:
            per_frame = mean([counts[segment] for _, counts in recording for segment in cost_recording_segments])
            failures.append(f"{name}: recording the fluid pass allocated on {len(recording)} of the {len(stepped)} measured frames, {per_frame:.1f} a frame, inside the render graph's recording context")
    for run in judged:
        summary = run["summary"]
        percentiles = run["percentiles"]
        if tag not in percentiles:
            failures.append(f"{summary.name}: {tag} is not in the percentile table")
            continue
        stepped = read_rows(run["traces"][step_suffix])[-cost_window_frames:]
        first = int(stepped[0]["first_tick"])
        last = int(stepped[-1]["first_tick"]) + int(stepped[-1]["ticks"]) - 1
        if max(int(row["ticks"]) for row in stepped) != 1:
            failures.append(f"{summary.name}: a measured frame stepped more than one tick, so the pass time is not a cost per tick")
        window = [row for row in read_rows(run["traces"][exchange_suffix]) if first <= int(row["tick"]) <= last]
        if len(window) < cost_window_coverage:
            failures.append(f"{summary.name}: only {len(window)} of the measured ticks {first}-{last} were traced")
        if args.case == "open":
            stray = [row for row in window if int(row["active"]) != 1 or int(row["particles"]) < family["particles"]]
        else:
            stray = [row for row in window if int(row["active"]) != 0 or int(row["particles"]) != 0]
        if stray:
            failures.append(f"{summary.name}: tick {stray[0]['tick']} has the region {'open' if int(stray[0]['active']) else 'closed'} with {stray[0]['particles']} particles, so the window is not all {args.case}")
        dense = [row for row in read_rows(run["traces"][particle_suffix]) if first <= int(row["tick"]) <= last and int(row["interior"]) > 0]
        stage = {name: value / 1000.0 for name, value in percentiles[tag].items()}
        print(f"  {summary.name}: ticks {first}-{last}, {len(window)} traced, {window[0]['particles'] if window else 0} particles as the window opens")
        print(f"    fluid step per tick: p50 {stage['p50']:.3f} ms, p95 {stage['p95']:.3f} ms, peak {stage['peak']:.3f} ms")
        print(f"    CPU allocations over the {len(stepped)} measured frames: {' '.join(str(sum(int(row[f'{segment}_allocations']) for row in stepped)) + ' ' + segment for segment in cost_fluid_segments + cost_recording_segments)}")
        listed = [row for row in stepped if row.get("list_builds")]
        if listed:
            forced = sum(int(row["ticks"]) for row in listed) * family["substeps"]
            print(f"    neighbour lists read back over those frames: {sum(int(row['list_builds']) for row in listed)} builds against {forced} forced at substep starts, {sum(int(row['overflowed']) for row in listed)} lists overflowed, longest {max(int(row['listed_peak']) for row in listed)}, peak drift {max(float(row['drift_peak_m']) for row in listed) * 1000.0:.2f} mm (reported)")
            report_cost_frames(run, stepped, False)
        for group_name, group in cost_groups.items():
            timed = [name for name in group["tags"] if name in percentiles]
            idle = [name.rsplit("::", 1)[-1] for name in group["tags"] if name not in percentiles]
            total = sum(percentiles[name]["p95"] for name in timed) / 1000.0
            verdict = judge_cost_group(summary.name, group_name, total, limits, failures)
            print(f"    {group_name}: p95 {total:.3f} ms over {len(timed)} of {len(group['tags'])} passes, {verdict}{' (no time recorded for: ' + ', '.join(idle) + ')' if idle else ''}")
        if args.case == "open":
            print(f"    per neighbour pass over {passes} passes ({family['substeps']} substeps x {family['iterations']} iterations): p50 {stage['p50'] / passes:.4f} ms, p95 {stage['p95'] / passes:.4f} ms")
        if dense:
            print(f"    density over the window: peak {max(float(row['max_density_ratio']) for row in dense):.4f}, mean {mean([float(row['mean_density_ratio']) for row in dense]):.4f}")
    for message in failures:
        print(f"  FAIL {message}")
    against = f"judged against {', '.join(f'{name} {limit:.1f} ms' for name, limit in limits.items())}" if limits else "the pass times are reported, not judged against a limit"
    gate = f", on counted runs only (leased, sdf_grid p50 at most {cost_clock_gate_ms:.2f} ms)" if family["gated"] else ""
    print(f"cost {args.family} {args.case}: {len(judged)} runs judged{gate}, allocations checked on {len(allocation_judged)}, {len(failures)} failures: {('PASS' if limits else 'MEASURED') if not failures else 'FAIL'} ({against}; a measured frame that allocates fails)")
    return 0 if not failures else 1


def command_cost(args):
    if args.case != "full":
        return command_cost_window(args)
    family = cost_family_of(args)
    limits = family["limits_ms"]
    cost_scenario = args.family
    classified, judged, selected = cost_runs(cost_scenario, family, args, (exchange_suffix, step_suffix, precipitation_suffix), ())
    failures = []
    report_cost_runs(classified, judged, selected, args.runs, failures)
    report_liquid_passes(classified, cost_scenario)
    for run in judged:
        path = run["summary"]
        percentiles = run["percentiles"]
        peaks = run["peaks"]
        print(f"  {path.name}")
        for group_name, group in cost_groups.items():
            total = 0.0
            for tag in group["tags"]:
                if tag in percentiles:
                    total += percentiles[tag]["p95"]
                    print(f"    {tag}: p95 {percentiles[tag]['p95'] / 1000.0:.3f} ms")
                elif tag in peaks:
                    total += peaks[tag]
                    print(f"    {tag}: not in the percentile table, its peak {peaks[tag] / 1000.0:.3f} ms counted instead")
                elif group_name in limits:
                    failures.append(f"{path.name}: {tag} is in neither the percentile nor the gpu table, so {group_name} cannot be judged")
            print(f"    {group_name}: {total / 1000.0:.3f} ms, {judge_cost_group(path.name, group_name, total / 1000.0, limits, failures)}")
        exchange = run["traces"][exchange_suffix]
        if exchange is not None:
            peak = max(int(row["particles"]) for row in read_rows(exchange))
            print(f"    peak particles {peak} (budget {particle_budget})")
            if peak < family["particles"]:
                failures.append(f"{path.name}: only {peak} particles were live, short of the {family['particles']} this cost is measured at")
        steps = run["traces"][step_suffix]
        if steps is not None:
            stepped = read_rows(steps)
            counts = [int(row["ticks"]) for row in stepped]
            print(f"    fluid steps: {len(counts)} frames stepped, ticks per stepped frame mean {sum(counts) / len(counts):.3f}, max {max(counts)}")
            allocating = allocating_steps(stepped, cost_fluid_segments)
            recording = allocating_steps(stepped, cost_recording_segments)
            print(f"    CPU allocations: fluid code allocated on {len(allocating)} of {len(stepped)} stepped frames, pass recording on {len(recording)} (informational; judged over the windows of cost open and cost closed)")
            if allocating:
                print(f"      fluid code: {describe_allocations(allocating)}")
            total = sum(percentiles[tag]["p95"] if tag in percentiles else peaks.get(tag, 0.0) for tag in cost_groups["fluid step"]["tags"])
            print(f"    fluid step p95 per tick at the worst case of {max(counts)} ticks per frame {total / 1000.0 / max(counts):.3f} ms (informational)")
        precipitation = run["traces"][precipitation_suffix]
        if precipitation is not None:
            requested = max(int(row["requested"]) for row in read_rows(precipitation))
            print(f"    precipitation requested {requested} drops at the cap")
    for message in failures:
        print(f"  FAIL {message}")
    gate = f", on counted runs only (leased, sdf_grid p50 at most {cost_clock_gate_ms:.2f} ms)" if family["gated"] else ""
    print(f"cost {args.family} full: {len(judged)} runs judged{gate}, {len(failures)} failures: {'PASS' if not failures else 'FAIL'} (judged against {', '.join(f'{name} {limit:.1f} ms' for name, limit in limits.items())})")
    return 0 if not failures else 1


def summary_quiet(path):
    labels = [line.split(":", 1)[1].strip() for line in path.read_text().splitlines() if line.startswith("quiet:")]
    return bool(labels) and labels[-1] == "yes"


def trace_written_by(summary, later, found):
    start = summary.stat().st_mtime - sweep_pairing_slack_s
    end = later.stat().st_mtime - sweep_pairing_slack_s if later is not None else float("inf")
    return next((path for path in found if start <= path.stat().st_mtime < end), None)


def spread(values, scale=1.0, digits=3):
    low = min(values) * scale
    high = max(values) * scale
    return f"{low:.{digits}f}" if f"{low:.{digits}f}" == f"{high:.{digits}f}" else f"{low:.{digits}f}-{high:.{digits}f}"


def command_sweep(args):
    every = sorted((path for path in bench_dir(args.scenario).glob("*.txt") if not path.name.endswith(".diff.txt")), key=lambda path: path.stat().st_mtime)
    summaries = every[-args.runs:]
    found = traces(args.scenario, particle_suffix)
    if len(summaries) < args.runs:
        print(f"sweep: {len(summaries)} bench summaries under {bench_dir(args.scenario)}, {args.runs} needed")
        return 1
    passes = args.substeps * (2 * args.iterations + 1)
    free_columns = (args.columns // 2 - 2) ** 2
    failures = []
    measured = []
    digests = []
    for index, summary in enumerate(summaries):
        later = summaries[index + 1] if index + 1 < len(summaries) else None
        trace = trace_written_by(summary, later, found)
        if trace is None:
            failures.append(f"{summary.name}: no particle trace was written by this run")
            continue
        profile = summary.with_suffix(".gsprof")
        stage = profile_percentiles(profile, {sweep_step_tag}, active_only=True).get(sweep_step_tag) if profile.exists() else None
        if stage is None:
            failures.append(f"{summary.name}: {sweep_step_tag} has no time in the run's profile")
            continue
        rows = read_rows(trace)
        tank = measure_tank(rows)
        settled = tank["settled"]
        if settled is None:
            failures.append(f"{trace.name}: the trace ends before {tank_settle_time_s} s, so the tank cannot be judged")
            continue
        radius = float(settled["radius_m"])
        relief = float(settled["surface_relief_m"])
        late = [float(row["surface_relief_m"]) / radius for row in rows if float(row["time_s"]) >= sweep_relief_window_s]
        within = sum(1 for value in late if value <= 1.0)
        quiet = summary_quiet(summary)
        if int(settled["free_columns"]) != free_columns:
            failures.append(f"{trace.name}: {settled['free_columns']} interior columns hold water where a tank {args.columns} particles wide has {free_columns}, so the neighbour grid is not the one the relief measure assumes")
        digests.append(hashlib.sha256(trace.read_bytes()).hexdigest())
        measured.append({"mean": tank["worst_mean"], "peak": tank["worst_max"], "relief": relief / radius, "late_mean": mean(late), "late_peak": max(late), "late_within": within / len(late), "escaped": tank["escaped"], "holds": not tank["failures"], "p50": stage["p50"] / 1000.0, "p95": stage["p95"] / 1000.0, "quiet": quiet, "spacing": 2.0 * radius, "particles": int(settled["particles"])})
        print(f"  {summary.name} with {trace.name} {digests[-1][:16]}")
        print(f"    spacing {2000.0 * radius:.3f} mm, {settled['particles']} particles, worst interior density {tank['worst_mean']:.4f} and peak {tank['worst_max']:.4f} against {tank_density_tolerance}, relief {relief * 1000:.3f} mm = {relief / radius:.3f} radius at {float(settled['time_s']):.3f} s, escaped {tank['escaped']}: criterion 1 {'holds' if not tank['failures'] else 'FAILS'}")
        print(f"    relief from {sweep_relief_window_s} s on, which criterion 1 does not judge: mean {mean(late):.3f} radius, peak {max(late):.3f} radius, within one radius on {within} of {len(late)} ticks")
        print(f"    fluid step per tick: p50 {stage['p50'] / 1000.0:.3f} ms, p95 {stage['p95'] / 1000.0:.3f} ms; per neighbour pass over {passes} passes ({args.substeps} substeps x {args.iterations} iterations): p50 {stage['p50'] / 1000.0 / passes:.4f} ms, p95 {stage['p95'] / 1000.0 / passes:.4f} ms; quiet machine {'yes' if quiet else 'NO, so this cost is not a measurement'}")
        for message in tank["failures"]:
            print(f"    criterion 1: {message}")
    for message in failures:
        print(f"  FAIL {message}")
    if len(measured) == args.runs:
        same = len(set(digests)) == 1
        timed = [run for run in measured if run["quiet"]]
        cost = f"{spread([run['p50'] for run in timed])} / {spread([run['p95'] for run in timed])} ms a tick, {spread([run['p50'] / passes for run in timed], digits=4)} / {spread([run['p95'] / passes for run in timed], digits=4)} ms a pass (p50 / p95 over {len(timed)} quiet runs)" if timed else "no quiet run, so no cost"
        print(f"  row: spacing {spread([run['spacing'] for run in measured], 1000.0)} mm, {args.substeps} x {args.iterations}, {measured[0]['particles']} particles, density {spread([run['mean'] for run in measured], 100.0, 2)} % mean {spread([run['peak'] for run in measured], 100.0, 2)} % peak, relief {spread([run['relief'] for run in measured])} radius at {tank_settle_time_s} s (mean {spread([run['late_mean'] for run in measured])}, peak {spread([run['late_peak'] for run in measured])}, within one radius {spread([run['late_within'] for run in measured], 100.0, 0)} % of ticks from {sweep_relief_window_s} s), escaped {max(run['escaped'] for run in measured)}, criterion 1 {'holds' if all(run['holds'] for run in measured) else 'FAILS'}, {cost}, traces {'byte-identical' if same else 'DIFFER'}")
    print(f"sweep {args.scenario}: {len(measured)} of {args.runs} runs reported, {len(failures)} failures: {'REPORTED' if not failures else 'FAIL'} (criterion 1 and the cost are reported, not judged)")
    return 0 if not failures else 1


def stamped(scenario, suffix, stamps, runs):
    if stamps:
        return [next(iter(sorted(bench_dir(scenario).glob(f"{stamp}*{suffix}"))), bench_dir(scenario) / f"{stamp}{suffix}") for stamp in stamps]
    return traces(scenario, suffix)[-runs:]


def first_difference(runs, key):
    keyed = [sorted(rows, key=key) for rows in runs]
    for index in range(min(len(rows) for rows in keyed)):
        if len({tuple(rows[index].values()) for rows in keyed}) > 1:
            return [rows[index] for rows in keyed]
    if len({len(rows) for rows in keyed}) > 1:
        return [rows[min(len(rows) for rows in keyed)] if len(rows) > min(len(r) for r in keyed) else None for rows in keyed]
    return None


def lost_bodies(decisions, bodies):
    written = {(int(row["tick"]), row["body"]) for row in bodies}
    last = max((int(row["tick"]) for row in bodies), default=0)
    lost = {}
    for row in decisions:
        tick = int(row["tick"])
        if row["kind"] == "table" and tick <= last and (tick, row["body"]) not in written:
            lost.setdefault(row["body"], []).append(row)
    return lost


def command_decisions(args):
    found = stamped(args.scenario, decision_suffix, args.stamps, args.runs)
    missing = [path for path in found if not path.exists()]
    if missing or len(found) < max(args.runs if not args.stamps else 1, 1):
        print(f"decisions: missing traces {', '.join(path.name for path in missing) or f'({len(found)} of {args.runs})'} under {bench_dir(args.scenario)}")
        return 1
    failures = []
    runs = []
    body_runs = []
    for path in found:
        rows = read_rows(path)
        stem = path.name[: -len(decision_suffix)]
        body_path = bench_dir(args.scenario) / f"{stem}{body_suffix}"
        bodies = read_rows(body_path) if body_path.exists() else []
        runs.append(rows)
        body_runs.append(bodies)
        print(f"  {path.name}: {len(rows)} decision rows, {len(bodies)} body rows")
        lags = {}
        for row in rows:
            if row["kind"] == "table" or int(row["read_tick"]) == 0:
                continue
            lags.setdefault(row["kind"], []).append(int(row["tick"]) - int(row["read_tick"]))
        for kind, values in sorted(lags.items()):
            spread_of = sorted(set(values))
            print(f"    {kind}: {len(values)} decisions, readback lag {min(values)}-{max(values)} ticks (distinct {spread_of[:8]})")
        for body, lost in lost_bodies(rows, bodies).items():
            first = lost[0]
            print(f"    LOST {body}: held in the uploaded table on {len(lost)} ticks with no GPU body row, first at tick {first['tick']} in slot {first['slot']} role {first['role']} adopt {first['adopt']}")
            failures.append(f"{path.name}: {body} is in the body table on {len(lost)} ticks the GPU wrote no row for")
    if len(runs) > 1:
        differs = first_difference(runs, lambda row: (int(row["tick"]), row["kind"], row["body"]))
        print(f"  decisions: {'identical' if differs is None else 'first difference ' + ' | '.join(str(dict(row)) if row else 'missing' for row in differs)}")
        bodies_differ = first_difference(body_runs, lambda row: (int(row["tick"]), row["body"]))
        print(f"  bodies: {'identical' if bodies_differ is None else 'first difference at tick ' + ' | '.join(row['tick'] + ' ' + row['body'] if row else 'missing' for row in bodies_differ)}")
        if differs is not None or bodies_differ is not None:
            failures.append("the runs differ")
    for message in failures:
        print(f"  FAIL {message}")
    print(f"decisions {args.scenario}: {len(found)} runs, {len(failures)} failures: {'PASS' if not failures else 'FAIL'}")
    return 0 if not failures else 1


def splash_wall_gap(x, z, centre_z):
    half = splash_region_half
    return min(abs(x - half), abs(x + half), abs(z - (centre_z - half)), abs(z - (centre_z + half))) - splash_capsule_radius


def report_region_contact(particles, radius):
    if "body_penetration_side_m" not in particles[0]:
        print("    the particle trace predates the contact columns, so penetration by region face and held particles are not reported")
        return
    for face in splash_contact_faces:
        column = f"body_penetration_{face}_m"
        deepest = max(particles, key=lambda row: float(row[column]))
        depth = float(deepest[column])
        over = sum(1 for row in particles if float(row[column]) > radius)
        where = f" at tick {deepest['tick']}" if depth > 0.0 else ""
        print(f"    deepest body penetration of a particle at the region's {face}: {depth * millimeters_per_meter:.2f} mm{where}, over one radius on {over} ticks (reported)")
    for column in ("wall_held", "lid_held", "leaving"):
        counts = [int(row[column]) for row in particles]
        peak = max(range(len(counts)), key=lambda index: counts[index])
        print(f"    {column}: peak {counts[peak]} particles at tick {particles[peak]['tick']}, {sum(counts)} particle-ticks, on {sum(1 for count in counts if count > 0)} ticks (reported)")


def check_splash(scenario, stem, failures):
    directory = bench_dir(scenario)
    paths = {kind: directory / f"{stem}{suffix}" for kind, suffix in trace_suffixes.items()}
    missing = [kind for kind in ("exchange", "particles", "decisions", "immersion", "bodies") if not paths[kind].exists()]
    if missing:
        failures.append(f"{stem}: missing {', '.join(missing)} traces")
        return
    exchange = read_rows(paths["exchange"])
    particles = read_rows(paths["particles"])
    decisions = read_rows(paths["decisions"])
    immersion = read_rows(paths["immersion"])
    bodies = read_rows(paths["bodies"])
    print(f"  {stem}:")

    admitted = sorted(int(row["tick"]) for row in decisions if row["kind"] == "table" and row["body"].endswith(player_proxy_suffix) and row["role"] == "1")
    if not admitted:
        failures.append(f"{stem}: the player is never in the body table as a prescribed body")
        return
    opens = [int(b["tick"]) for a, b in zip(exchange, exchange[1:]) if a["active"] == "0" and b["active"] == "1"]
    print(f"    player in the body table as a prescribed body on {len(admitted)} ticks, {admitted[0]}-{admitted[-1]}; region opened at ticks {opens}")
    if not opens or opens[0] < admitted[0]:
        failures.append(f"{stem}: the region did not open after the player was admitted at tick {admitted[0]}")

    check_exchange(exchange, failures)
    if exchange[-1]["active"] != "0":
        failures.append(f"{stem}: the region is still open when the trace ends at tick {exchange[-1]['tick']}")
    if "spilled" in exchange[-1]:
        print(f"    particles spilled through the region's walls and lid into the pool outside: {exchange[-1]['spilled']} (reported)")
    report_quiet(exchange, particle_scale(particles))

    if "body_penetration_m" not in particles[0]:
        failures.append(f"{stem}: the particle trace predates the body_penetration_m column")
        return
    radius = float(particles[0]["radius_m"])
    centre_z = splash_regions[scenario]
    player = {int(row["tick"]): row for row in immersion if row["body"].endswith(player_proxy_suffix)}
    posed = {int(row["tick"]): row for row in bodies if row["body"].endswith(player_proxy_suffix)}
    escaped = [row for row in particles if int(row["escaped"]) > 0]
    if escaped:
        failures.append(f"{stem}: {escaped[0]['escaped']} particles escaped at tick {escaped[0]['tick']}, {len(escaped)} ticks with escapes")
    worst = {"straddling": (0.0, None, None), "clear": (0.0, None, None)}
    over = {"straddling": 0, "clear": 0}
    for row in particles:
        depth = float(row["body_penetration_m"])
        if depth <= 0.0:
            continue
        tick = int(row["tick"])
        at = posed.get(tick)
        gap = splash_wall_gap(float(at["center_x_m"]), float(at["center_z_m"]), centre_z) if at else None
        kind = "straddling" if gap is not None and gap < 0.0 else "clear"
        if depth > radius:
            over[kind] += 1
        if depth > worst[kind][0]:
            worst[kind] = (depth, tick, gap)
    for kind, (depth, tick, gap) in worst.items():
        where = f" at tick {tick}, capsule {gap * millimeters_per_meter:+.1f} mm from the nearest region side wall in the fluid's own pose" if tick is not None else ""
        print(f"    deepest body penetration on ticks the capsule is {kind} of a region wall: {depth * millimeters_per_meter:.2f} mm{where} (limit {radius * millimeters_per_meter:.1f} mm), over the limit on {over[kind]} ticks")
    deepest = max(worst.values(), key=lambda entry: entry[0])
    if deepest[0] > radius:
        failures.append(f"{stem}: a particle sits {deepest[0] * millimeters_per_meter:.2f} mm inside the player's capsule at tick {deepest[1]}, over one particle radius ({radius * millimeters_per_meter:.1f} mm), on {over['straddling'] + over['clear']} ticks")
    report_region_contact(particles, radius)

    if opens:
        opening = [row for row in particles if opens[0] <= int(row["tick"]) < opens[0] + splash_opening_ticks]
        peak = max((float(row["max_density_ratio"]) for row in opening), default=0.0)
        print(f"    peak density over the {splash_opening_ticks} ticks from the opening: {peak:.4f} of rest (reported)")
    inside = [row for tick, row in sorted(player.items()) if abs(float(row["center_x_m"])) < splash_region_half and abs(float(row["center_z_m"]) - centre_z) < splash_region_half]
    if inside:
        speeds = [horizontal_speed(row) for row in inside]
        print(f"    player inside the region on {len(inside)} ticks, horizontal speed {min(speeds):.2f}-{max(speeds):.2f} m/s (reported)")
    pushed = [row for row in bodies if row["body"].endswith(player_proxy_suffix)]
    if pushed:
        drag = [float(row["impulse_z_n_s"]) for row in pushed]
        print(f"    particle reaction on the player along z over {len(pushed)} body rows: mean {mean(drag):+.3e} N s a tick, extremes {min(drag):+.3e} / {max(drag):+.3e} (traced, not applied; reported)")


def command_splash(args):
    found = traces(args.scenario, exchange_suffix)[-args.runs:]
    if len(found) < args.runs:
        print(f"splash: {len(found)} exchange traces under {bench_dir(args.scenario)}, {args.runs} needed")
        return 1
    failures = []
    for path in found:
        check_splash(args.scenario, path.name[: -len(exchange_suffix)], failures)
    if args.runs > 1:
        check_identical_runs(args.scenario, ["exchange", "particles", "bodies", "heightfield", "immersion", "border", "decisions"], args.runs, failures)
    for message in failures:
        print(f"  FAIL {message}")
    print(f"splash {args.scenario}: {len(found)} runs, {len(failures)} failures: {'PASS' if not failures else 'FAIL'}")
    return 0 if not failures else 1


def command_dry(args):
    paths = {kind: newest(args.scenario, suffix) for kind, suffix in (("exchange", exchange_suffix), ("immersion", immersion_suffix), ("decisions", decision_suffix))}
    if None in paths.values():
        return 1
    failures = []
    radius = game_spacing * 0.5
    exchanges = series_by_liquid(read_rows(paths["exchange"]))
    if not exchanges:
        failures.append(f"{paths['exchange'].name}: empty exchange trace")
    closed_after = None
    for liquid, series in exchanges.items():
        runs = open_runs(series)
        emitted = int(series[-1]["emitted"])
        held = max(int(row["particles"]) for row in series)
        closure = exchange_closure(series)
        print(f"  {liquid}: {len(series)} ticks, opened {len(runs)}x, emitted {emitted}, at most {held} particles, closure {closure:.3e}")
        if not runs:
            failures.append(f"{liquid}: the region never opened")
            continue
        if emitted != 0 or held != 0:
            failures.append(f"{liquid}: the region over the dry plinth emitted {emitted} particles and held up to {held}, where it has no liquid to emit")
        first, last = runs[0]
        if last is None:
            failures.append(f"{liquid}: the region opened at tick {series[first]['tick']} and was still open when the trace ended")
            continue
        closed_after = int(series[last]["tick"])
        print(f"    opened at tick {series[first]['tick']}, closed after tick {closed_after}")
        if len(runs) > 1:
            failures.append(f"{liquid}: the region opened again at tick {series[runs[1][0]]['tick']} after it closed")
        if closure != 0.0:
            failures.append(f"{liquid}: volume closes to {closure:.3e}, not exactly")
    crate = [row for row in read_rows(paths["immersion"]) if row["body"] == dry_crate]
    if not crate:
        failures.append(f"{paths['immersion'].name}: no immersion row for {dry_crate}")
    else:
        last = max(crate, key=lambda row: int(row["tick"]))
        bottom = float(last["center_y_m"]) - dry_crate_side * 0.5
        speed = math.sqrt(sum(float(last[f"velocity_{axis}_m_s"]) ** 2 for axis in "xyz"))
        print(f"  {dry_crate} at tick {last['tick']}: bottom {bottom * millimeters_per_meter:.2f} mm against the plinth top at {dry_plinth_top * millimeters_per_meter:.2f} mm (limit one radius, {radius * millimeters_per_meter:.2f} mm), speed {speed:.4f} m/s (limit {exchange_quiet_body:.3f} m/s)")
        if abs(bottom - dry_plinth_top) > radius:
            failures.append(f"{dry_crate} ends {abs(bottom - dry_plinth_top) * millimeters_per_meter:.2f} mm from the plinth top, over one radius")
        if speed > exchange_quiet_body:
            failures.append(f"{dry_crate} ends moving at {speed:.4f} m/s, over the quiet limit of {exchange_quiet_body:.3f} m/s")
    handed = sorted(int(row["tick"]) for row in read_rows(paths["decisions"]) if row["body"] == dry_crate and row["kind"].startswith("hand_back"))
    print(f"  {dry_crate} handed back on ticks {handed or 'none'}")
    if not handed:
        failures.append(f"{dry_crate} was never handed back to physics")
    elif closed_after is not None and handed[-1] <= closed_after:
        failures.append(f"{dry_crate} was last handed back on tick {handed[-1]}, before the region closed after tick {closed_after}")
    for message in failures:
        print(f"  FAIL {message}")
    print(f"dry {args.scenario}: {len(failures)} failures: {'PASS' if not failures else 'FAIL'}")
    return 0 if not failures else 1


def command_repeat(args):
    found = traces(args.scenario, trace_suffixes[args.kind])[-args.runs:]
    if len(found) < args.runs:
        print(f"repeat: {len(found)} {args.kind} traces under {bench_dir(args.scenario)}, {args.runs} needed")
        return 1
    digests = [hashlib.sha256(path.read_bytes()).hexdigest() for path in found]
    for path, digest in zip(found, digests):
        print(f"  {path.name} {digest[:16]}")
    same = len(set(digests)) == 1
    print(f"repeat: {len(found)} runs {'byte-identical' if same else 'differ'}: {'PASS' if same else 'FAIL'}")
    return 0 if same else 1


def main():
    parser = argparse.ArgumentParser(description="Checks the fluid traces scenario runs write.")
    commands = parser.add_subparsers(dest="command", required=True)

    book = commands.add_parser("book", help="the newest book closes per liquid and matches the published weather")
    book.add_argument("--scenario", default=seam_probe_scenario)
    book.set_defaults(run=command_book)

    tank = commands.add_parser("tank", help="the newest tank trace holds density, keeps every particle and settles flat")
    tank.add_argument("--scenario", default=tank_probe_scenario)
    tank.set_defaults(run=command_tank)

    obstacle = commands.add_parser("obstacle", help="the newest obstacle trace keeps every particle and stays out of the static boundary")
    obstacle.add_argument("--scenario", default=obstacle_probe_scenario)
    obstacle.set_defaults(run=command_obstacle)

    dam = commands.add_parser("dam", help="the newest dam break front matches Koshizuka and Oka (water) or Huppert (viscous)")
    dam.add_argument("--liquid", choices=["water", "viscous"], default="water")
    dam.add_argument("--scenario", default=dam_probe_scenario, help="the water dam scenario to judge; its column width and time scale follow the particle spacing in its trace")
    dam.set_defaults(run=command_dam)

    bodies = commands.add_parser("bodies", help="the newest crate trace floats at the density ratio or sinks, and displaces its submerged volume")
    bodies.add_argument("--scenario", required=True)
    bodies.add_argument("--liquid", choices=sorted(liquid_densities), required=True)
    bodies.add_argument("--crate-density", type=float, required=True)
    bodies.add_argument("--still-scenario", default=crate_still_scenario, help="the still-water twin the displaced volume is measured against")
    bodies.set_defaults(run=command_bodies)

    wake = commands.add_parser("wake", help="the newest towed crate is dragged against its motion and leaves a measurable wake")
    wake.set_defaults(run=command_wake)

    heightfield = commands.add_parser("heightfield", help="the newest heightfield trace closes its edge book exactly and meets its case: the bump's analytic depth, the basin's spill, ten minutes of conservation, or a lake at rest")
    heightfield.add_argument("case", choices=sorted(heightfield_scenarios))
    heightfield.set_defaults(run=command_heightfield)

    exchange = commands.add_parser("exchange", help="the newest exchange trace emits and absorbs particles, closes its volume per liquid within 0.5 %% and stays inside the particle budget")
    exchange.add_argument("--scenario", default=exchange_scenario)
    exchange.add_argument("--nonfinite", type=int, default=0, help="particles the scenario poisons to a non-finite position before the close, all of which must be absorbed and booked")
    exchange.add_argument("--runs", type=int, default=1, help="newest runs whose exchange, heightfield and particle traces must be byte-identical")
    exchange.set_defaults(run=command_exchange)

    border = commands.add_parser("border", help="the newest open-border exchange trace keeps the region's level and free surface within one particle radius of the pool over its last open ticks and closes; crossings, skipped pairs, wall and corner steps, the close's deposit and the pool's disturbance after it beside the closed-border twin's are reported")
    border.add_argument("--scenario", default=border_scenario)
    border.add_argument("--closed-scenario", default=border_closed_scenario, help="the closed-border twin whose pool's disturbance after its close is reported beside this scene's")
    border.set_defaults(run=command_border)

    release = commands.add_parser("release", help="the newest release trace hands its immersed crates from the particle region to the heightfield: the volume closes exactly through every opening and close, the level beside each crate and over the clear pool stays within one particle radius of the region's free level across every close, the pool is disturbed no more than in the twin without the hand-over, the heightfield holds each crate's displaced volume within 5 %%, and a floating crate stays at its density ratio within 5 %% for the 5 s after every close that hands a crate back for the first time while a sunk one stays on the bed; a floater's figures after other closes are reported")
    release.add_argument("--scenario", default=release_scenario, choices=sorted(release_bodies))
    release.add_argument("--liquid", choices=sorted(liquid_densities), default="water")
    release.add_argument("--crate-density", type=float, default=game_crate_density)
    release.add_argument("--twin", default=border_scenario, help="the scene with the same region and no hand-over, whose close the pool's disturbance is compared against")
    release.set_defaults(run=command_release)

    overlap = commands.add_parser("overlap", help="the newest body trace of a scene with two crates held by the particle solve: on every tick both are held, their boxes penetrate by no more than one particle radius, and they do come into contact (reported only where they meet by chance)")
    overlap.add_argument("--scenario", default=overlap_scenario, choices=sorted(name for name, sizes in release_bodies.items() if len(sizes) > 1))
    overlap.set_defaults(run=command_overlap)

    game = commands.add_parser("game", help="the game particle level holds its five measures at its own radius in the newest fluid_game_tank, fluid_game_dam, fluid_game_crate_500 and fluid_game_exchange traces: density within 3 %%, dam within 15 %%, the 500 kg/m3 crate within 5 %%, the exchange closing with exact volume closure, and relief no worse than the 5 mm lab default's 1.488 radii on a 40-column tank")
    game.set_defaults(run=command_game)

    two = commands.add_parser("two", help="the newest two-liquid trace closes each liquid's volume within 0.5 %%, never hands a wet cell to the other liquid, and returns every particle to a cell of its own liquid")
    two.add_argument("--scenario", default=two_liquids_scenario)
    two.set_defaults(run=command_two)

    player = commands.add_parser("player", help="wade: the player slows with depth and more in glycerol, swims past the threshold and floats at the density ratio; displace: the pool's free surface rises by the displaced volume while the book closes")
    player.add_argument("case", choices=["wade", "displace"])
    player.set_defaults(run=command_player)

    weather = commands.add_parser("weather", help="rain: published rain pools at rate x open catchment x time less evaporation, falls at the published evaporation, ices below freezing, slows the player and books exactly; snow: snow lies and melts one for one; glycerol: glycerol ices below its own freezing point; region: rain and snow over an open particle region are booked exactly, reach the region as condensed particles within one particle a cell, and the region closes; refuse: rain on the cells another liquid holds is refused and booked, in and out of an open region")
    weather.add_argument("case", choices=sorted(weather_scenarios) + sorted(region_weather_cases))
    weather.set_defaults(run=command_weather)

    showcase = commands.add_parser("showcase", help="the newest fluid_showcase run on the pinned-weather fixture: each liquid's liquid, ice, snow and particles close exactly against its booked flows with no crossed or orphan cells, the booked rain and snow stand within 0.5 %% of the published flows, the rain pools at rate x open catchment x time plus the spring less evaporation within 10 %%, the pond fills from dry to its weir, snow lies and ice grows at the published rates, both crates float within 5 %% on every tick of the 300 after their hand-back with the region closed, the player slows with depth, swims and floats, the rain refused over the other liquid stands within 0.5 %% of rate x its cells x time, and every still of the five views draws the scene's meshes; with --runs N the traces of the newest N runs must be byte-identical")
    showcase.add_argument("--runs", type=int, default=1)
    showcase.add_argument("--stills", type=int, default=1, help="judge every Nth still of each view; 1 judges every still")
    showcase.set_defaults(run=command_showcase)

    precip = commands.add_parser("precip", help="the drawn drop count scales linearly over three rain rates within 20 %%, nothing is drawn under the shelter, the drift follows the wind within 15 degrees, splashes appear, and snow is drawn")
    precip.set_defaults(run=command_precip)

    render = commands.add_parser("render", help="cover: rain darkens the floor, snow brightens it and a puddle reflects, from the newest paired stills; two: water and the amber test liquid differ by more than delta E 20; region: over the newest N runs, an open particle region's top and the band under its near rim match the same pixels of closed.png, the still of the pool after the region closed, and neither is grainier than the pool surface beside it; sweep: in the newest fluid_render_region_sweep run, every still from frame 60 to 240 measured against closed.png, each tick classed open-quiet, open-impact or closed from the paired exchange trace, the rim band judged at 1.8x on quiet open ticks and reported on the rest; drop: over the newest N runs of fluid_render_player_drop, the region open at rest around the player (open.png) against the closed pool of the same pose (closed.png) by delta E and grain over its interior and grain along its far edge, the closed series c0400-c0900 reported as the pool's own spread, the streaks seen through the pool's far edge reported, and the warm glint around the feet judged on the landing still (at most 23 pixels) and on every closed still (none); splash: the warm glint pixels ahead of the feet on each still of the newest fluid_render_player_splash run, reported")
    render.add_argument("case", choices=["cover", "two", "region", "sweep", "drop", "splash"])
    render.add_argument("--folder", default=None, help="judge the stills in this one folder instead of the newest runs")
    render.add_argument("--runs", type=int, default=3, help="region and drop only: how many runs with usable stills to judge; ignored with --folder")
    render.set_defaults(run=command_render)

    contact = commands.add_parser("contact", help="reports how close particles of two liquids come and how wide their contact band is, from the newest particle trace")
    contact.add_argument("--scenario", default=two_liquids_scenario)
    contact.set_defaults(run=command_contact)

    cost = commands.add_parser("cost", help="over the newest N runs of a cost family, the GPU p95 of the fluid step, the precipitation and the liquid surface plus screen-space fluid against that family's limits: fluid_game_cost and fluid_game_cost_shallow carry criterion 12's amended limits and judge only counted runs, leased and on the fast GPU clock (the sdf_grid pass's p50 at most the clock gate), the newest N of those since --since, with allocations checked on every leased run since --since; fluid_cost keeps 2.0, 0.8 and 1.5 ms on its full run and reports its windows. Only runs of one build are judged, paired with the .fluid.run.csv record each run writes; each run of that build is listed with its pass means against the build's median and flagged when it is slow for the whole run")
    cost.add_argument("case", nargs="?", choices=["full", *cost_window_cases], default="full", help="full reads <family>; open and closed read the measured window of <family>_open and <family>_closed")
    cost.add_argument("--family", default=cost_family, choices=sorted(cost_families), help="scenario family to read: the full run is <family> and the windows are <family>_open and <family>_closed")
    cost.add_argument("--particles", type=int, default=None, help="live particles the open region must hold for the cost to count; the family's own count when omitted")
    cost.add_argument("--runs", type=int, default=3)
    cost.add_argument("--since", default="", help="only runs whose bench summary stamp is at or after this one, for example 20261205_120000; every run when omitted")
    cost.add_argument("--substeps", type=int, default=None, help="the family's own level when omitted")
    cost.add_argument("--iterations", type=int, default=None, help="the family's own level when omitted")
    cost.add_argument("--build", default=None, help="the snapshot whose runs are judged, by name; the build of the newest run that carries a run record when omitted. Runs of any other build are listed as other build and never judged")
    cost.add_argument("--allow-unpinned", action="store_true", help="admit runs of the live tree, grouped by executable identity; their shaders compile from the tree at run time, so a shader edit between them is not seen")
    cost.add_argument("--frames", action="store_true", help="for open and closed, every candidate run's measured frames: list builds, fluid step and the sdf_grid clock control, paired in order; then the fluid step's GPU timeline split by tick parity: its span, the lead before its first section mark, each fluid:: section (with Graphics.gpu_profiling.intra_pass_marks=true), the other passes overlapping it, the gap after the pass before it, the GPU idle since the previous frame's last pass with its correlation to the step and its value on every tick, and the other passes whose mean differs most between parities")
    cost.set_defaults(run=command_cost)

    sweep = commands.add_parser("sweep", help="reports the newest N runs of a tank scenario at its own particle scale: density against 3 %%, relief in particle radii, escapes, the fluid step per tick and per neighbour pass, whether the machine was quiet and whether the traces are byte-identical")
    sweep.add_argument("--scenario", required=True)
    sweep.add_argument("--runs", type=int, default=3)
    sweep.add_argument("--substeps", type=int, default=32)
    sweep.add_argument("--iterations", type=int, default=8)
    sweep.add_argument("--columns", type=int, default=20)
    sweep.set_defaults(run=command_sweep)

    decisions = commands.add_parser("decisions", help="reports each coupling decision's readback lag in ticks, any body the uploaded table holds on a tick the GPU wrote no body row for, and the first decision and body row where the runs differ")
    decisions.add_argument("--scenario", default="fluid_showcase_drop")
    decisions.add_argument("--runs", type=int, default=2)
    decisions.add_argument("--stamps", nargs="*", default=None, help="judge these run stamps instead of the newest runs")
    decisions.set_defaults(run=command_decisions)

    splash = commands.add_parser("splash", help="over the newest N runs of a player splash scenario: the player is admitted to the particle solve as a prescribed body and the region opens after it, emits and absorbs with each liquid's volume closing exactly, stays inside the particle budget and closes, no particle escapes, and no particle sits deeper than one particle radius inside the player's capsule on any tick; penetration while the capsule straddles a region wall, density at the opening, the player's speed through the region and the particle reaction on it are reported; with N above 1 the traces must be byte-identical")
    splash.add_argument("--scenario", default="fluid_player_splash", choices=sorted(splash_regions))
    splash.add_argument("--runs", type=int, default=3)
    splash.set_defaults(run=command_splash)

    dry = commands.add_parser("dry", help="the newest run of a particle region over a dry plinth that an immersed crate lands on: the region opens with nothing to emit and holds no particle, closes and does not open again, closes its volume exactly, and the crate ends at rest on the plinth within one particle radius and is handed back to physics after the close")
    dry.add_argument("--scenario", default=dry_region_scenario)
    dry.set_defaults(run=command_dry)

    ceiling = commands.add_parser("ceiling", help="the newest run of a walled basin fed by a spring and rain until its cells reach the depth store's limit: no cell wraps negative or holds past the store, the excess is booked as overflowed, the heightfield's held volume and the book both close exactly against every flow, the spring delivers a fixed rate and the rain booked is the forcing over the open cells; with --scenario fluid_exchange_ceiling, an exchanging region spilling into full cells: the exchange side books an overflow, particles and cells close exactly against the flows every tick, no cell wraps, and 3 runs are byte-identical")
    ceiling.add_argument("--scenario", default=ceiling_scenario)
    ceiling.add_argument("--nonfinite", type=int, default=0, help="particles the scenario poisons to a non-finite position before the close; when non-zero the close itself must overflow the cell they fall to")
    ceiling.set_defaults(run=command_ceiling)

    repeat = commands.add_parser("repeat", help="the newest N book traces are byte-identical")
    repeat.add_argument("--scenario", default=seam_probe_scenario)
    repeat.add_argument("--runs", type=int, default=3)
    repeat.add_argument("--kind", choices=sorted(trace_suffixes), default="book")
    repeat.set_defaults(run=command_repeat)

    args = parser.parse_args()
    return args.run(args)


if __name__ == "__main__":
    sys.exit(main())
