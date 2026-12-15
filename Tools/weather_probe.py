import argparse
import csv
import hashlib
import json
import math
import os
import re
import struct
import sys
import urllib.parse
import zlib
from dataclasses import dataclass, replace
from datetime import date, datetime, timedelta, timezone
from itertools import groupby
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

import weather_longwave as longwave_oracle
import weather_shortwave as shortwave_oracle
import weather_reference_data as reference
from repo_paths import REPO_ROOT

earth_reference_path = reference.reference_dir / "earth_sun.json"
twin_checkpoints_path = reference.reference_dir / "twin_insolation.json"
earth_planet_path = REPO_ROOT / "Sandbox" / "Assets" / "Planets" / "earth.planet"
twin_planet_path = REPO_ROOT / "Sandbox" / "Assets" / "Planets" / "twin_suns.planet"

sun_probe_scenarios = ("weather_sun_probe_feb", "weather_sun_probe_jun", "weather_sun_probe_nov", "weather_sun_probe_dec")
twin_probe_scenario = "weather_twin_year_probe"
column_probe_scenario = "weather_column_probe"
profile_probe_scenario = "weather_column_profile_probe"
sea_probe_scenario = "weather_sea_column_probe"
held_suarez_scenario = "weather_held_suarez_probe"
held_suarez_margin_scenario = "weather_held_suarez_margin_probe"
resting_mountain_scenario = "weather_resting_mountain_probe"
cost_scenario = "weather_dynamics_cost_probe"
cost_target_s_per_day = 1.0
cost_tag_prefixes = ("weather::", "task::fanout_wait")
global_column_scenario = "weather_global_column_probe"
aquaplanet_cost_scenario = "weather_aquaplanet_cost_probe"
bake_limit_h = 3.0
suite_limit_h = 3.0
suite_years = 10.0
suite_sites = 15
spin_up_table_years = (3.0, 5.0, 10.0)
settled_imbalance_w_m2 = 2.0
settled_years = 2
budget_split_terms = ("dynamics", "transport", "physics_motion", "dissipation", "fixer")
budget_split_tolerance_w_m2 = 0.01
aquaplanet_climate_scenario = "weather_aquaplanet_climate_probe"
aquaplanet_bake_traces = "climate_bake/aquaplanet"
spin_up_transient_days = 5.0
spin_up_overcast_cover = 0.9
spin_up_bright_albedo = 0.4
spin_up_months = 12
spin_up_row_windows_days = ((0.0, 5.0), (5.0, 16.0), (16.0, 30.0), (30.0, 60.0))
ice_edge_cover = 0.5
open_sea_ice_cover = 0.05
aquaplanet_radius_m = 6371008.8
ape_scenario = "weather_ape_control_probe"
ape_reference_path = reference.reference_dir / "ape_reference.json"
ape_window_days = 180.0
ape_warm_scenario = "weather_ape_warm_probe"
ape_warm_offset_k = 4.0
published_all_sky_feedback = (-2.0, -0.5)
published_feedback_source = "aquaplanet aqua4K feedbacks of the CFMIP models span about -2 to -0.5 W/m^2/K (Medeiros et al. 2015, from memory; not read)"
lid_reach_deg = 10.0
aquaplanet_temperature_range_k = (280.0, 295.0)
settled_residual_w_m2 = 0.2
rain_peak_reach_deg = 10.0
dry_search_deg = (10.0, 60.0)
dry_belt_deg = (15.0, 35.0)
storm_track_deg = (35.0, 60.0)
sea_heat_capacity_j_m3_k = 4.18e6
sea_depth_m = 50.0
climate_feedback_w_m2_k = 1.16
year_days = 365.25
held_suarez_least_days = 1200.0
held_suarez_spin_up_days = 200.0
held_suarez_margin_days = 2432.0
jet_latitude_range_deg = (35.0, 55.0)
jet_speed_range_m_s = (20.0, 40.0)
jet_least_m_s = 10.0
jet_level_share = 0.25
tropical_reach_deg = 15.0
hemisphere_tolerance = 0.10
mass_drift_tolerance = 1e-5
rest_days = 6.0
rest_wind_guard_m_s = 0.364014
sea_ice_site = "Sea of Okhotsk"
open_sea_site = "Equatorial Pacific"
sea_ice_season_share = 0.9
sea_ice_least_amplitude = 0.5
sea_ice_closure = 1e-6
wet_store_mm = 0.02
wet_hour_share = 0.95
dry_within_h = 24.0
dry_spell_share = 0.95
dry_by_evaporation_share = 0.99
wet_least_hours = 10
wet_least_sites = 6
glaze_least_events = 10
glaze_least_sites = 2
glaze_cold_share = 0.95
trace_kinds = ("stars", "column", "profile", "zonal", "globe", "climate", "overturning", "budget")
profile_text_columns = ("site", "convection")
visible_cloud_depth = 0.3
ice_haze_below_k = 238.0
overlap_largest_fraction = 0.8
fog_visibility_m = 1000.0
fog_lead_rows = 3
light_wind_m_s = 3.0
fog_after_sunrise_h = 2.0
fog_least_onsets = 10
fog_least_sites = 2
fog_night_share = 0.8
deposit_phase_share = 0.95
deposit_least_nights = 10

surface_energy_tolerance_w_m2 = 5.0
water_budget_tolerance = 0.01
saturation_tolerance = 0.005
budget_year_s = 365.0 * 86400.0
day_s = 86400.0
text_columns = ("site", "precipitation_type")
lying_snow_columns = ("snow_depth_m", "snow_density_kg_m3", "snow_temperature_k")
lying_snow_depth_m = 0.01
cover_bins = 10
clear_cover = 0.3
overcast_hour_share = 0.5
snowy_sites = ("Moscow", "Yakutsk", "Vostok")
snowless_sites = ("Singapore",)
melting_point_k = 273.15
rain_hour_mm_h = 0.1
rhythm_site = "Singapore"
rhythm_window_h = (13.0, 19.0)
snow_below_wet_bulb_c = -2.0
rain_above_wet_bulb_c = 3.0
phase_share = 0.95
overcast_cover = 0.95
provenance_statuses = ("read from the source", "read from a reproduction", "derived", "from memory", "chosen")

horizons_url = "https://ssd.jpl.nasa.gov/api/horizons.api"
usno_url = "https://aa.usno.navy.mil/api/rstt/oneday"

global_temperature_range_k = (285.0, 291.0)
global_precipitation_range_mm_per_day = (2.2, 3.4)
band_tolerance_k = 4.0
monsoon_ratio = 3.0
desert_share = 0.25
sea_level_lapse_k_m = 0.00325
land_share_range = (0.285, 0.30)
ice_share_range = (0.030, 0.034)
land_height_range_m = (750.0, 850.0)
vostok_height_range_m = (3300.0, 3600.0)
ice_sheet_cells = {"central Greenland": (72.5, -40.5), "East Antarctica": (-80.5, 90.5)}

stefan_boltzmann = 5.670374419e-8
prata_precipitable_water_cm = 46.5
cold_screen_k = 260.0
warm_screen_k = 290.0
cold_deficit_limit = 0.15
prata_level_limit_w_m2 = 10.0
cold_warm_ratio_gap = 0.10
early_days = 10.0
longwave_probe_scenario = "weather_longwave_columns_probe"
shortwave_build_tolerance_w_m2 = 1.0e-6
shortwave_lbl_reflected_limit_w_m2 = 5.4
range_skins_k = (280.0, 285.0, 290.0, 295.0, 300.0, 305.0, 310.0, 315.0, 320.0)
range_relative_humidity = 0.75
range_layers = 40
range_substeps = 20
range_surface_pa = 101_325.0
range_top_pa = 1_000.0
range_stratosphere_k = 200.0
range_dry_gas = 287.04
range_heat_capacity = 1004.6
range_latent = 2.501e6
range_vapour_share = 0.622
range_gravity = 9.80665
range_carbon_dioxide_share = 380.9e-6 * 44.01 / 28.97
range_feedback_bounds = (-2.5, -1.0)
range_feedback_source = "fixed relative humidity clear-sky feedback near -2 W/m^2/K at 280-290 K, flattening towards about -1 above 300 K as the window closes (Koll and Cronin 2018, PNAS 115, from memory; not read)"
longwave_build_tolerance_w_m2 = 0.01
longwave_layering_limit_w_m2 = 3.0
longwave_bins_limit_w_m2 = 2.0
longwave_lbl_down_limit_w_m2 = 10.0
longwave_lbl_out_limit_w_m2 = 5.0
longwave_lbl_bins = 2491
longwave_source_ppmv = 300.0
longwave_present_day_ppmv = 380.9
longwave_fit_cases = (1, 3, 4, 5)
longwave_dry_cases = (4, 5)
longwave_fitted_terms = {"carbon_dioxide_wing": 0.0, "foreign_continuum": 0.0, "ozone": 0.0, "methane": 0.0}
longwave_lbl_regions = (
    (10.0, 550.0, "water rotation", True),
    (550.0, 800.0, "carbon dioxide 15 um", True),
    (800.0, 980.0, "window", True),
    (980.0, 1080.0, "ozone 9.6 um", True),
    (1080.0, 1250.0, "window", True),
    (1250.0, 1400.0, "methane and nitrous oxide", True),
    (1400.0, 2000.0, "water vibration-rotation", True),
    (2000.0, 3300.0, "beyond 2000 (carbon dioxide 4.3 um, nitrous oxide)", False),
)
longwave_bands = ((-90.0, -60.0), (-60.0, -30.0), (-30.0, 0.0), (0.0, 30.0), (30.0, 60.0), (60.0, 90.0))
cloud_water_reference_path = reference.reference_dir / "cloud_water_reference.json"
cloud_low_top_sigma = 0.68
cloud_high_base_sigma = 0.44
cloud_least_fraction = 0.01
cloud_top_fraction = 0.05
emissivity_bin_k = 10.0
constant_ice_radius_um = 30.0
cloud_phase_column_names = ("ice_longwave_effect_w_m2", "liquid_longwave_effect_w_m2", "ice_surface_longwave_effect_w_m2", "liquid_surface_longwave_effect_w_m2")
cloud_radiation_columns = ("longwave_out_w_m2", "clear_longwave_out_w_m2", "surface_longwave_down_w_m2", "clear_surface_longwave_down_w_m2", "sunlight_out_w_m2", "clear_sunlight_out_w_m2")
longwave_regions = (
    ("NH land 50-70N", lambda row: row["land"] == 1.0 and row["land_ice"] == 0.0 and 50.0 <= row["latitude_deg"] <= 70.0),
    ("NH land 35-50N", lambda row: row["land"] == 1.0 and row["land_ice"] == 0.0 and 35.0 <= row["latitude_deg"] < 50.0),
    ("Arctic sea ice", lambda row: row["land"] == 0.0 and row["latitude_deg"] >= 60.0 and row["sea_ice_cover"] >= 0.5),
    ("Antarctic land ice", lambda row: row["land_ice"] == 1.0 and row["latitude_deg"] <= -60.0),
)
longwave_region_columns = (
    ("skin_temperature_k", "skin K"),
    ("screen_temperature_k", "screen K"),
    ("air_vapour_pressure_hpa", "e hPa"),
    ("snow_lying", "snow"),
    ("surface_sunlight_w_m2", "sun"),
    ("surface_longwave_down_w_m2", "LW down"),
    ("clear_surface_longwave_down_w_m2", "clear"),
    ("dry_surface_longwave_down_w_m2", "dry gas"),
    ("prata_w_m2", "Prata"),
    ("surface_longwave_up_w_m2", "LW up"),
    ("sensible_w_m2", "sensible"),
    ("latent_w_m2", "latent"),
    ("ground_w_m2", "ground"),
)
polar_column_columns = (
    ("temperature_k", "T K"),
    ("specific_humidity", "q"),
    ("cloud_fraction", "cloud"),
    ("longwave_k_d", "LW K/d"),
    ("dynamics_k_d", "dyn K/d"),
    ("mixing_k_d", "mix K/d"),
    ("total_k_d", "total K/d"),
    ("dry_depth", "dry gas"),
    ("lines_depth", "H2O lines"),
    ("continuum_depth", "continuum"),
    ("cloud_longwave_depth", "cloud"),
)
land_bands = (("tropics", -12.0, 12.0), ("20-50 N", 20.0, 50.0), ("50-70 N", 50.0, 70.0))
land_sea_text_columns = ("ground",)
ground_cell_text_columns = ("convection", "opening_sea_k", "closing_sea_k", "opening_snow_skin_k", "closing_snow_skin_k", "cloud_base_m")
land_outcomes = ("no_base", "no_buoyancy", "shallow", "deep")
land_short_rain_mm_day = 3.0
land_dry_ratio = 0.5
land_wet_ratio = 0.7
land_dry_wetness = 0.5
land_runoff_share = 0.3
land_dry_day_share = 0.5
land_gate_quarters = 4
land_gate_gap_k = 2.0
land_rain_step_mm = 0.1
land_year_rain_mm_day = 3.0
diurnal_day_hours = range(9, 18)
diurnal_no_base_share = 0.5
diurnal_deep_found_share = 0.05
diurnal_held_share = 0.5
diurnal_buoyancy_gap = 0.2
diurnal_freed_share = 0.5
elevation_lapse_k_km = (6.5, 9.8)
snow_lock_band = (50.0, 70.0)
snow_lock_months = (5, 6, 7)
snow_lock_cold_share = 0.5
ripe_share_floor = 0.5
melting_ground_w_m2 = 10.0
snow_lock_columns = (
    ("snowfall_mm_day", "snowfall"),
    ("snow_lost_mm_day", "lost"),
    ("snow_water_mm", "water mm"),
    ("snow_lying", "lying"),
    ("snow_ripe_share", "ripe"),
    ("snow_albedo", "albedo"),
    ("skin_temperature_k", "skin K"),
    ("screen_temperature_k", "screen K"),
    ("surface_sunlight_w_m2", "sun"),
    ("surface_longwave_down_w_m2", "LW down"),
    ("surface_longwave_up_w_m2", "LW up"),
    ("sensible_w_m2", "sensible"),
    ("latent_w_m2", "latent"),
    ("ground_w_m2", "ground"),
    ("precipitation_mm_day", "precip"),
)

ramp = ("cde2fb", "b7d3f6", "9ec5f4", "86b6ef", "6da7ec", "5598e7", "3987e5", "2a78d6", "256abf", "1c5cab", "184f95", "104281", "0d366b")
surface_colour = "fcfcfb"

angle_tolerance_deg = 0.3
event_tolerance_minutes = 2.0
insolation_tolerance = 0.01
coordinate_tolerance_deg = 1e-4
horizon_crossing_deg = -50.0 / 60.0
required_cases = 20

gravitational_constant = 6.67430e-11
unit_scales = {
    "kg": 1.0,
    "W": 1.0,
    "m": 1.0,
    "km": 1000.0,
    "au": 149597870700.0,
    "rad": 1.0,
    "deg": math.pi / 180.0,
    "s": 1.0,
    "min": 60.0,
    "hr": 3600.0,
    "d": 86400.0,
    "J/(kg-K)": 1.0,
}


@dataclass
class check:
    name: str
    passed: bool
    detail: str
    note: bool = False


@dataclass
class star_row:
    time_s: float
    site: str
    latitude: float
    longitude: float
    star: int
    elevation: float
    azimuth: float
    distance_km: float
    normal_irradiance: float
    horizontal_irradiance: float


def report(stage: str, checks: list[check]) -> int:
    for item in checks:
        print(f"{'NOTE' if item.note else 'PASS' if item.passed else 'FAIL'}  {item.name}: {item.detail}")
    judged = [item for item in checks if not item.note]
    failed = [item for item in judged if not item.passed]
    notes = len(checks) - len(judged)
    print(f"{stage}: {len(judged) - len(failed)} of {len(judged)} checks passed" + (f", {notes} notes that are not judged" if notes else ""))
    return 1 if failed else 0


def bench_dir(scenario: str) -> Path:
    return Path(os.environ["LOCALAPPDATA"]) / "GSE" / "profile" / "bench" / scenario


def latest_trace(scenario: str, kind: str = "stars") -> Path:
    traces = sorted(bench_dir(scenario).glob(f"*.weather.{kind}.csv"))
    if not traces:
        raise FileNotFoundError(f"no weather {kind} trace under {bench_dir(scenario)}; run the {scenario} scenario first")
    return traces[-1]


def read_trace(path: Path) -> list[star_row]:
    with path.open(newline="", encoding="utf-8") as file:
        return [
            star_row(
                time_s=float(row["time_s"]),
                site=row["site"],
                latitude=float(row["latitude_deg"]),
                longitude=float(row["longitude_deg"]),
                star=int(row["star"]),
                elevation=float(row["elevation_deg"]),
                azimuth=float(row["azimuth_deg"]),
                distance_km=float(row["distance_km"]),
                normal_irradiance=float(row["normal_irradiance_w_m2"]),
                horizontal_irradiance=float(row["horizontal_irradiance_w_m2"]),
            )
            for row in csv.DictReader(file)
        ]


def read_planet(path: Path) -> dict[str, dict[str, str]]:
    sections: dict[str, dict[str, str]] = {}
    current: dict[str, str] | None = None
    for raw in path.read_text(encoding="utf-8").splitlines():
        line = raw.strip()
        if not line or line.startswith("#"):
            continue
        if line.startswith("[") and line.endswith("]"):
            current = sections.setdefault(line[1:-1], {})
            continue
        if current is None or "=" not in line:
            continue
        key, value = line.split("=", 1)
        current[key.strip()] = value.strip()
    return sections


def quantity(text: str) -> float:
    parts = text.split()
    if len(parts) == 1:
        return float(parts[0])
    return float(parts[0]) * unit_scales[parts[1]]


def planet_epoch(path: Path) -> datetime:
    stamp = read_planet(path)["Epoch"]["utc"]
    return datetime.strptime(stamp, "%Y-%m-%dT%H:%M:%SZ").replace(tzinfo=timezone.utc)


def first_whole_day(rows: list[star_row], epoch: datetime) -> date:
    first = epoch + timedelta(seconds=rows[0].time_s)
    midnight = first.replace(hour=0, minute=0, second=0, microsecond=0)
    return (midnight if midnight == first else midnight + timedelta(days=1)).date()


def trace_sites(rows: list[star_row]) -> dict[str, tuple[float, float]]:
    return {row.site: (row.latitude, row.longitude) for row in rows}


def horizons_query(latitude: float, longitude: float, day: date) -> str:
    following = day + timedelta(days=1)
    fields = {
        "format": "text",
        "COMMAND": "'10'",
        "OBJ_DATA": "'NO'",
        "MAKE_EPHEM": "'YES'",
        "EPHEM_TYPE": "'OBSERVER'",
        "CENTER": "'coord@399'",
        "COORD_TYPE": "'GEODETIC'",
        "SITE_COORD": f"'{longitude:.6f},{latitude:.6f},0'",
        "START_TIME": f"'{day.isoformat()} 00:00'",
        "STOP_TIME": f"'{following.isoformat()} 00:00'",
        "STEP_SIZE": "'1 h'",
        "QUANTITIES": "'4'",
        "APPARENT": "'AIRLESS'",
        "ANG_FORMAT": "'DEG'",
    }
    return horizons_url + "?" + urllib.parse.urlencode(fields, quote_via=urllib.parse.quote, safe="'@,")


def horizons_positions(text: str) -> list[dict]:
    start = text.find("$$SOE")
    end = text.find("$$EOE")
    if start < 0 or end < 0:
        raise ValueError(f"Horizons returned no ephemeris: {text[:400]}")
    positions = []
    for line in text[start + 5 : end].strip().splitlines():
        parts = line.split()
        stamp = datetime.strptime(f"{parts[0]} {parts[1]}", "%Y-%b-%d %H:%M").replace(tzinfo=timezone.utc)
        positions.append({
            "utc": stamp.strftime("%Y-%m-%dT%H:%M:%SZ"),
            "azimuth_deg": float(parts[-2]),
            "elevation_deg": float(parts[-1]),
        })
    return positions


def usno_query(latitude: float, longitude: float, day: date) -> str:
    return f"{usno_url}?date={day.isoformat()}&coords={latitude:.6f},{longitude:.6f}&tz=0"


def fetch_reference(args: argparse.Namespace) -> int:
    epoch = planet_epoch(args.planet)
    traces = args.traces or [latest_trace(scenario) for scenario in sun_probe_scenarios]
    cases = []
    for path in traces:
        rows = read_trace(path)
        day = first_whole_day(rows, epoch)
        for site, (latitude, longitude) in sorted(trace_sites(rows).items()):
            positions_url = horizons_query(latitude, longitude, day)
            events_url = usno_query(latitude, longitude, day)
            sundata = json.loads(reference.fetch(events_url))["properties"]["data"]["sundata"]
            cases.append({
                "site": site,
                "latitude_deg": latitude,
                "longitude_deg": longitude,
                "date": day.isoformat(),
                "positions_url": positions_url,
                "positions": horizons_positions(reference.fetch(positions_url).decode("utf-8")),
                "events_url": events_url,
                "events": sundata,
            })
            print(f"fetched {site} {day.isoformat()}: {len(cases[-1]['positions'])} positions, {len(sundata)} sun events")
    document = {
        "retrieved_utc": datetime.now(timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ"),
        "positions_source": "NASA JPL Horizons API, target 10 (Sun), observer at the site's geodetic coordinates and zero altitude, quantity 4 (azimuth and elevation), airless apparent, degrees; azimuth is clockwise from north",
        "events_source": "US Naval Observatory Astronomical Applications API, rstt/oneday, times in UT1 to the minute; sunrise and sunset are the instants the Sun's centre is 50 arcminutes below the horizon",
        "cases": cases,
    }
    args.out.parent.mkdir(parents=True, exist_ok=True)
    args.out.write_text(json.dumps(document, indent=1) + "\n", encoding="utf-8")
    print(f"wrote {args.out} ({len(cases)} site-days)")
    return 0


def angle_difference(a: float, b: float) -> float:
    return (a - b + 180.0) % 360.0 - 180.0


def horizon_crossings(rows: list[star_row], begin: float, end: float) -> list[tuple[float, bool]]:
    crossings = []
    for before, after in zip(rows, rows[1:]):
        low = before.elevation - horizon_crossing_deg
        high = after.elevation - horizon_crossing_deg
        if (low < 0.0) == (high < 0.0):
            continue
        at = before.time_s + (after.time_s - before.time_s) * low / (low - high)
        if begin <= at < end:
            crossings.append((at, high > low))
    return crossings


def check_sun(args: argparse.Namespace) -> int:
    epoch = planet_epoch(args.planet)
    reference = json.loads(args.reference.read_text(encoding="utf-8"))
    traces = args.traces or [latest_trace(scenario) for scenario in sun_probe_scenarios]

    by_day: dict[str, dict[str, list[star_row]]] = {}
    for path in traces:
        rows = read_trace(path)
        sites: dict[str, list[star_row]] = {}
        for row in rows:
            sites.setdefault(row.site, []).append(row)
        by_day[first_whole_day(rows, epoch).isoformat()] = sites

    checks: list[check] = []
    worst_elevation = 0.0
    worst_azimuth = 0.0
    worst_event = 0.0
    positions_compared = 0
    events_compared = 0
    cases_compared = 0
    polar_days = 0
    polar_nights = 0

    for case in reference["cases"]:
        label = f"{case['site']} {case['date']}"
        rows = by_day.get(case["date"], {}).get(case["site"])
        if not rows:
            checks.append(check(label, False, "no trace covers this site and date"))
            continue
        at_time = {round(row.time_s): row for row in rows}
        offset = max(abs(rows[0].latitude - case["latitude_deg"]), abs(angle_difference(rows[0].longitude, case["longitude_deg"])))
        if offset > coordinate_tolerance_deg:
            checks.append(check(label, False, f"the scene's site is {offset:.5f} deg from the coordinates the reference was fetched for; run fetch-reference again"))
            continue

        case_elevation = 0.0
        case_azimuth = 0.0
        missing = 0
        for position in case["positions"]:
            stamp = datetime.strptime(position["utc"], "%Y-%m-%dT%H:%M:%SZ").replace(tzinfo=timezone.utc)
            row = at_time.get(round((stamp - epoch).total_seconds()))
            if row is None:
                missing += 1
                continue
            case_elevation = max(case_elevation, abs(row.elevation - position["elevation_deg"]))
            case_azimuth = max(case_azimuth, abs(angle_difference(row.azimuth, position["azimuth_deg"])))
            positions_compared += 1

        day_begin = (datetime.fromisoformat(case["date"]).replace(tzinfo=timezone.utc) - epoch).total_seconds()
        crossings = horizon_crossings(rows, day_begin, day_begin + 86400.0)
        phenomena = [event["phen"] for event in case["events"]]
        event_notes = []
        case_event = 0.0
        events_ok = True
        if "Object continuously above the Horizon" in phenomena:
            polar_days += 1
            events_ok = not crossings and all(row.elevation > horizon_crossing_deg for row in rows if day_begin <= row.time_s < day_begin + 86400.0)
            event_notes.append("Sun up all day in both" if events_ok else "the reference has the Sun up all day and the trace does not")
        elif "Object continuously below the Horizon" in phenomena:
            polar_nights += 1
            events_ok = not crossings and all(row.elevation < horizon_crossing_deg for row in rows if day_begin <= row.time_s < day_begin + 86400.0)
            event_notes.append("Sun down all day in both" if events_ok else "the reference has the Sun down all day and the trace does not")
        else:
            for event in case["events"]:
                if event["phen"] not in ("Rise", "Set"):
                    continue
                hours, minutes = event["time"].split(":")
                wanted = day_begin + int(hours) * 3600.0 + int(minutes) * 60.0
                same_way = [at for at, rising in crossings if rising == (event["phen"] == "Rise")]
                if not same_way:
                    events_ok = False
                    event_notes.append(f"no {event['phen'].lower()} in the trace")
                    continue
                error = min(abs(at - wanted) for at in same_way) / 60.0
                case_event = max(case_event, error)
                events_compared += 1
                event_notes.append(f"{event['phen'].lower()} {event['time']} off {error:.2f} min")

        worst_elevation = max(worst_elevation, case_elevation)
        worst_azimuth = max(worst_azimuth, case_azimuth)
        worst_event = max(worst_event, case_event)
        cases_compared += 1
        passed = missing == 0 and case_elevation <= angle_tolerance_deg and case_azimuth <= angle_tolerance_deg and events_ok and case_event <= event_tolerance_minutes
        checks.append(check(
            label,
            passed,
            f"{len(case['positions']) - missing} positions, worst elevation {case_elevation:.4f} deg, worst azimuth {case_azimuth:.4f} deg; {', '.join(event_notes)}"
            + (f"; {missing} reference instants missing from the trace" if missing else ""),
        ))

    checks.append(check(
        "criterion 1: sun elevation and azimuth",
        cases_compared >= required_cases and worst_elevation <= angle_tolerance_deg and worst_azimuth <= angle_tolerance_deg,
        f"{cases_compared} site-days (need {required_cases}), {positions_compared} positions against JPL Horizons, worst elevation {worst_elevation:.4f} deg, "
        f"worst azimuth {worst_azimuth:.4f} deg (tolerance {angle_tolerance_deg} deg)",
    ))
    checks.append(check(
        "criterion 1: sunrise and sunset",
        events_compared > 0 and worst_event <= event_tolerance_minutes,
        f"{events_compared} sunrises and sunsets against the US Naval Observatory, worst {worst_event:.2f} min (tolerance {event_tolerance_minutes} min)",
    ))
    checks.append(check(
        "criterion 1: polar day and polar night",
        polar_days > 0 and polar_nights > 0,
        f"{polar_days} site-days with the Sun up all day and {polar_nights} with it down all day in the reference",
    ))
    return report("sun", checks)


def radius_over_axis(mean_anomaly: float, e: float) -> float:
    return (
        1.0 + e**2 / 2.0
        - (e - 3.0 * e**3 / 8.0 + 5.0 * e**5 / 192.0) * math.cos(mean_anomaly)
        - (e**2 / 2.0 - e**4 / 3.0) * math.cos(2.0 * mean_anomaly)
        - (3.0 * e**3 / 8.0 - 45.0 * e**5 / 128.0) * math.cos(3.0 * mean_anomaly)
        - (e**4 / 3.0) * math.cos(4.0 * mean_anomaly)
        - (125.0 * e**5 / 384.0) * math.cos(5.0 * mean_anomaly)
    )


def true_anomaly(mean_anomaly: float, e: float) -> float:
    return (
        mean_anomaly
        + (2.0 * e - e**3 / 4.0 + 5.0 * e**5 / 96.0) * math.sin(mean_anomaly)
        + (5.0 * e**2 / 4.0 - 11.0 * e**4 / 24.0) * math.sin(2.0 * mean_anomaly)
        + (13.0 * e**3 / 12.0 - 43.0 * e**5 / 64.0) * math.sin(3.0 * mean_anomaly)
        + (103.0 * e**4 / 96.0) * math.sin(4.0 * mean_anomaly)
        + (1097.0 * e**5 / 960.0) * math.sin(5.0 * mean_anomaly)
    )


@dataclass
class flat_orbit:
    semi_major_axis: float
    eccentricity: float
    periapsis_longitude: float
    mean_anomaly_at_epoch: float
    mean_motion: float

    def polar(self, at: float) -> tuple[float, float]:
        mean_anomaly = self.mean_anomaly_at_epoch + self.mean_motion * at
        return (
            self.semi_major_axis * radius_over_axis(mean_anomaly, self.eccentricity),
            self.periapsis_longitude + true_anomaly(mean_anomaly, self.eccentricity),
        )


def flat_orbit_of(section: dict[str, str], attracting_mass: float) -> flat_orbit:
    if quantity(section["inclination"]) != 0.0:
        raise ValueError("the hand check works in one plane, so every inclination must be zero")
    axis = quantity(section["semi_major_axis"])
    return flat_orbit(
        semi_major_axis=axis,
        eccentricity=quantity(section["eccentricity"]),
        periapsis_longitude=quantity(section["ascending_node"]) + quantity(section["periapsis_argument"]),
        mean_anomaly_at_epoch=quantity(section["mean_anomaly_at_epoch"]),
        mean_motion=math.sqrt(gravitational_constant * attracting_mass / axis**3),
    )


@dataclass
class twin_system:
    star_masses: tuple[float, float]
    luminosities: tuple[float, float]
    stars: flat_orbit
    planet: flat_orbit

    def irradiances(self, at: float) -> tuple[float, float]:
        separation, star_longitude = self.stars.polar(at)
        planet_radius, planet_longitude = self.planet.polar(at)
        total = sum(self.star_masses)
        arms = (
            (separation * self.star_masses[1] / total, star_longitude + math.pi),
            (separation * self.star_masses[0] / total, star_longitude),
        )
        found = []
        for (arm, longitude), luminosity in zip(arms, self.luminosities):
            squared = planet_radius**2 + arm**2 - 2.0 * planet_radius * arm * math.cos(planet_longitude - longitude)
            found.append(luminosity / (4.0 * math.pi * squared))
        return found[0], found[1]


def read_twin(path: Path) -> twin_system:
    sections = read_planet(path)
    star_masses = (quantity(sections["Star"]["mass"]), quantity(sections["Companion"]["mass"]))
    return twin_system(
        star_masses=star_masses,
        luminosities=(quantity(sections["Star"]["luminosity"]), quantity(sections["Companion"]["luminosity"])),
        stars=flat_orbit_of(sections["Companion"], sum(star_masses)),
        planet=flat_orbit_of(sections["Orbit"], sum(star_masses) + quantity(sections["Planet"]["mass"])),
    )


def check_insolation(args: argparse.Namespace) -> int:
    system = read_twin(args.planet)
    rows = read_trace(args.trace or latest_trace(twin_probe_scenario))
    checkpoints = json.loads(args.checkpoints.read_text(encoding="utf-8"))["checkpoints"]

    by_time: dict[float, dict[int, star_row]] = {}
    for row in rows:
        by_time.setdefault(row.time_s, {})[row.star] = row

    checks: list[check] = []
    worst = [0.0, 0.0]
    worst_at = [0.0, 0.0]
    worst_total = 0.0
    incomplete = 0
    for at, stars in sorted(by_time.items()):
        if set(stars) != {0, 1}:
            incomplete += 1
            continue
        expected = system.irradiances(at)
        for index in (0, 1):
            error = abs(stars[index].normal_irradiance / expected[index] - 1.0)
            if error > worst[index]:
                worst[index] = error
                worst_at[index] = at
        traced_total = stars[0].normal_irradiance + stars[1].normal_irradiance
        worst_total = max(worst_total, abs(traced_total / sum(expected) - 1.0))

    year = 2.0 * math.pi / system.planet.mean_motion
    span = max(by_time) - min(by_time)
    totals = [stars[0].normal_irradiance + stars[1].normal_irradiance for stars in by_time.values() if set(stars) == {0, 1}]
    checks.append(check(
        "trace covers one planet year",
        span >= year and incomplete == 0,
        f"{len(by_time)} instants over {span / 86400.0:.2f} days against a year of {year / 86400.0:.2f} days, {incomplete} without both stars; "
        f"total at normal incidence from {min(totals):.2f} to {max(totals):.2f} W/m^2",
    ))
    for index in (0, 1):
        checks.append(check(
            f"star {index} against the series",
            worst[index] <= insolation_tolerance,
            f"worst {100.0 * worst[index]:.5f} % at {worst_at[index] / 86400.0:.2f} days (tolerance {100.0 * insolation_tolerance:g} %)",
        ))

    worst_hand = 0.0
    hand_notes = []
    for point in checkpoints:
        stars = by_time.get(float(point["time_s"]))
        if not stars or set(stars) != {0, 1}:
            checks.append(check(f"hand checkpoint at {point['time_s']} s", False, "the trace has no row at this instant"))
            continue
        errors = [abs(stars[index].normal_irradiance / point["irradiance_w_m2"][index] - 1.0) for index in (0, 1)]
        worst_hand = max(worst_hand, *errors)
        hand_notes.append(f"{point['time_s'] / 86400.0:g} d: {100.0 * errors[0]:.5f} % and {100.0 * errors[1]:.5f} %")
    checks.append(check(
        "hand-worked checkpoints",
        len(hand_notes) == len(checkpoints) and len(checkpoints) > 0 and worst_hand <= insolation_tolerance,
        "; ".join(hand_notes),
    ))
    checks.append(check(
        "criterion 1: two-star energy at the top of the atmosphere",
        max(worst[0], worst[1], worst_total, worst_hand) <= insolation_tolerance and span >= year,
        f"worst per star {100.0 * max(worst):.5f} %, worst total {100.0 * worst_total:.5f} %, worst against the hand checkpoints {100.0 * worst_hand:.5f} % "
        f"(tolerance {100.0 * insolation_tolerance:g} %)",
    ))
    return report("insolation", checks)


def trace_beside(trace: Path, kind: str) -> Path:
    return trace.with_name(f"{trace.name.split('.')[0]}.weather.{kind}.csv")


def leading_lines_match(trace: Path, reference: Path) -> tuple[bool, str]:
    compared = 0
    with trace.open("rb") as shorter, reference.open("rb") as longer:
        for line in shorter:
            if line != longer.readline():
                return False, f"line {compared + 1} of {trace.name} differs from {reference.name}"
            compared += 1
    return True, f"all {compared} lines of {trace.name} are the first {compared} lines of {reference.name}"


def check_repeat_against(args: argparse.Namespace) -> int:
    checks: list[check] = []
    for scenario in args.scenarios:
        for kind in trace_kinds:
            written = sorted(bench_dir(scenario).glob(f"*.weather.{kind}.csv"))
            reference = trace_beside(args.against, kind)
            if not written or not reference.exists():
                continue
            matched, detail = leading_lines_match(written[-1], reference)
            checks.append(check(f"{scenario} {kind} against {reference.name}", matched, detail))
    if not checks:
        checks.append(check("a trace kind written by both runs", False, f"no trace of {', '.join(args.scenarios)} has a {', '.join(trace_kinds)} trace beside {args.against}"))
    return report("repeat", checks)


def check_repeat(args: argparse.Namespace) -> int:
    if args.against:
        return check_repeat_against(args)
    checks: list[check] = []
    for scenario in args.scenarios:
        written = {kind: sorted(bench_dir(scenario).glob(f"*.weather.{kind}.csv"))[-2:] for kind in trace_kinds}
        if not any(written.values()):
            checks.append(check(scenario, False, f"needs two runs, found no weather trace under {bench_dir(scenario)}"))
            continue
        for kind, traces in written.items():
            if not traces:
                continue
            if len(traces) < 2:
                checks.append(check(f"{scenario} {kind}", False, f"needs two runs, found 1 trace under {bench_dir(scenario)}"))
                continue
            digests = [hashlib.sha256(path.read_bytes()).hexdigest() for path in traces]
            checks.append(check(
                f"{scenario} {kind}",
                digests[0] == digests[1],
                f"{traces[0].name} {digests[0][:16]} and {traces[1].name} {digests[1][:16]}",
            ))
    return report("repeat", checks)


def read_numeric_trace(path: Path) -> list[dict[str, float]]:
    with path.open(newline="", encoding="utf-8") as file:
        return [{key: float(value) if value else math.nan for key, value in row.items()} for row in csv.DictReader(file)]


def first_non_finite(globe: list[dict[str, float]]) -> float | None:
    return next((row["time_s"] for row in globe if not all(math.isfinite(value) for value in row.values())), None)


def mass_drift(globe: list[dict[str, float]]) -> float:
    opening = globe[0]["air_mass_kg"]
    return max(abs(row["air_mass_kg"] - opening) / opening for row in globe)


def time_mean_zonal_wind(zonal: list[dict[str, float]], since_s: float, until_s: float) -> tuple[dict[tuple[int, int], float], dict[int, float], int]:
    totals: dict[tuple[int, int], float] = {}
    latitudes: dict[int, float] = {}
    times: set[float] = set()
    for row in zonal:
        if not since_s <= row["time_s"] <= until_s:
            continue
        key = (int(row["row"]), int(row["layer"]))
        totals[key] = totals.get(key, 0.0) + row["east_m_s"]
        latitudes[key[0]] = row["latitude_deg"]
        times.add(row["time_s"])
    return {key: total / len(times) for key, total in totals.items()}, latitudes, len(times)


def hemisphere_jet(wind: dict[tuple[int, int], float], latitudes: dict[int, float], north: bool, layer: int) -> tuple[float, float, int, int]:
    rows = sorted(row for row, latitude in latitudes.items() if (latitude > 0.0) == north and latitude != 0.0)
    row, speed = max(((candidate, wind[(candidate, layer)]) for candidate in rows), key=lambda item: item[1])
    profile = [wind[(candidate, layer)] for candidate in rows]
    peaks = sum(
        1
        for index, value in enumerate(profile)
        if value >= jet_least_m_s
        and (index == 0 or value > profile[index - 1])
        and (index + 1 == len(profile) or value >= profile[index + 1])
    )
    return speed, latitudes[row], layer, peaks


def check_dynamics(args: argparse.Namespace) -> int:
    path = args.trace or latest_trace(args.scenario, "dynamics_wind")
    terms = ("across", "lifted", "planetary", "metric", "diffused", "pressure", "spreading")
    strongest: dict[float, dict[str, str]] = {}
    with path.open(newline="", encoding="utf-8") as file:
        for row in csv.DictReader(file):
            eddy = math.hypot(float(row["east_eddy_m_s"]), float(row["north_eddy_m_s"]))
            if not math.isfinite(eddy):
                continue
            time = float(row["time_s"])
            held = strongest.get(time)
            if held is None or eddy > math.hypot(float(held["east_eddy_m_s"]), float(held["north_eddy_m_s"])):
                strongest[time] = row
    checks: list[check] = []
    times = sorted(strongest)
    for time in times[::args.every]:
        row = strongest[time]
        eddy = math.hypot(float(row["east_eddy_m_s"]), float(row["north_eddy_m_s"]))
        powers = ", ".join(f"{term} {float(row[f'{term}_power_m2_s3']):+.1e}" for term in terms)
        checks.append(check(
            f"{time / day_s:.3f} d",
            True,
            f"largest eddy wind {eddy:.2f} m/s at {float(row['latitude_deg']):+.2f} deg layer {row['layer']}, wavenumbers {row['east_wave']} and {row['north_wave']}; eddy power m2/s3: {powers}",
            note=True,
        ))
    return report("dynamics", checks)


def check_held_suarez(args: argparse.Namespace) -> int:
    zonal_path = args.trace or latest_trace(args.scenario, "zonal")
    globe_path = zonal_path.with_name(zonal_path.name.replace(".zonal.csv", ".globe.csv"))
    zonal = read_numeric_trace(zonal_path)
    globe = read_numeric_trace(globe_path)
    checks: list[check] = []

    opening = globe[0]["time_s"]
    closing = globe[-1]["time_s"]
    span_days = (closing - opening) / day_s
    checks.append(check("the run covers 1200 simulated days", span_days >= held_suarez_least_days, f"{span_days:.2f} days from {opening / day_s:.2f} d to {closing / day_s:.2f} d, {len(globe)} samples"))
    broken = first_non_finite(globe)
    checks.append(check("every sample is finite", broken is None, "all finite" if broken is None else f"first non-finite sample at {broken / day_s:.2f} d"))
    if args.through is not None:
        checks.append(check(
            f"stability margin: finite for at least {held_suarez_margin_days:g} simulated days, twice the benchmark",
            broken is None and span_days >= held_suarez_margin_days,
            f"{span_days:.2f} days, " + ("all finite" if broken is None else f"first non-finite sample at {broken / day_s:.2f} d"),
        ))
    if broken is not None:
        return report("heldsuarez", checks)

    since = opening + held_suarez_spin_up_days * day_s
    until = closing if args.through is None else opening + args.through * day_s
    wind, latitudes, samples = time_mean_zonal_wind(zonal, since, until)
    checks.append(check("averaging window", samples > 0, f"{samples} daily samples from {since / day_s:.2f} d to {until / day_s:.2f} d", note=True))

    shares = {int(row["layer"]): row["sigma"] for row in zonal}
    top_layer = max(shares)
    jet_layer = min(shares, key=lambda layer: abs(shares[layer] - jet_level_share))
    jets = {}
    for north in (True, False):
        name = "northern" if north else "southern"
        rows = [row for row, value in latitudes.items() if (value > 0.0) == north and value != 0.0]
        fastest_layer = max(((key, value) for key, value in wind.items() if key[0] in rows), key=lambda item: item[1])[0][1]
        speed, latitude, layer, peaks = hemisphere_jet(wind, latitudes, north, fastest_layer)
        jets[name] = (speed, abs(latitude))
        checks.append(check(
            f"criterion 3: one {name} westerly jet, its fastest time-mean wind over every level and latitude between {jet_latitude_range_deg[0]:g} and {jet_latitude_range_deg[1]:g} deg at {jet_speed_range_m_s[0]:g} to {jet_speed_range_m_s[1]:g} m/s",
            peaks == 1 and jet_latitude_range_deg[0] <= abs(latitude) <= jet_latitude_range_deg[1] and jet_speed_range_m_s[0] <= speed <= jet_speed_range_m_s[1],
            f"peak {speed:.2f} m/s at {latitude:.2f} deg in layer {layer} (sigma {shares[layer]:.3f}); {peaks} maxima of at least {jet_least_m_s:g} m/s along that layer",
        ))
        checks.append(check(
            f"{name} jet below the model top",
            True,
            f"the peak is in layer {layer} of {top_layer + 1}" + (", the top layer" if layer == top_layer else f", {top_layer - layer} below the top layer (sigma {shares[top_layer]:.3f})"),
            note=True,
        ))
        level_speed, level_latitude, _, level_peaks = hemisphere_jet(wind, latitudes, north, jet_layer)
        checks.append(check(
            f"{name} jet at the layer nearest sigma {jet_level_share:g}",
            True,
            f"{level_speed:.2f} m/s at {level_latitude:.2f} deg in layer {jet_layer} (sigma {shares[jet_layer]:.3f}); {level_peaks} maxima of at least {jet_least_m_s:g} m/s along that layer",
            note=True,
        ))

    surface = sorted((latitudes[row], value) for (row, layer), value in wind.items() if layer == 0 and abs(latitudes[row]) <= tropical_reach_deg)
    westerly = [f"{latitude:g} deg {value:+.2f} m/s" for latitude, value in surface if value >= 0.0]
    checks.append(check(
        f"criterion 3: easterlies at the surface within {tropical_reach_deg:g} deg of the equator",
        bool(surface) and not westerly,
        f"{len(surface)} rows, strongest easterly {min(value for _, value in surface):+.2f} m/s, weakest {max(value for _, value in surface):+.2f} m/s" + (f"; westerly at {', '.join(westerly)}" if westerly else ""),
    ))

    north_speed, north_latitude = jets["northern"]
    south_speed, south_latitude = jets["southern"]
    speed_gap = abs(north_speed - south_speed) / (0.5 * (north_speed + south_speed))
    latitude_gap = abs(north_latitude - south_latitude) / (0.5 * (north_latitude + south_latitude))
    checks.append(check(
        f"criterion 3: the hemispheres within {100.0 * hemisphere_tolerance:g} % of each other",
        max(speed_gap, latitude_gap) <= hemisphere_tolerance,
        f"jet speed {north_speed:.2f} and {south_speed:.2f} m/s ({100.0 * speed_gap:.2f} %), latitude {north_latitude:.2f} and {south_latitude:.2f} deg ({100.0 * latitude_gap:.2f} %)",
    ))

    drift = mass_drift(globe)
    checks.append(check(
        "criterion 3: total air mass drifts by less than 1 part in 100,000",
        drift < mass_drift_tolerance,
        f"largest |M - M0| / M0 {drift:.3e} over {len(globe)} samples (tolerance {mass_drift_tolerance:g})",
    ))

    eddies: dict[tuple[int, int], tuple[float, float]] = {}
    counts: dict[tuple[int, int], int] = {}
    for row in zonal:
        if not since <= row["time_s"] <= until:
            continue
        key = (int(row["row"]), int(row["layer"]))
        momentum, heat = eddies.get(key, (0.0, 0.0))
        eddies[key] = (momentum + row["eddy_momentum_flux_m2_s2"], heat + row["eddy_heat_flux_k_m_s"])
        counts[key] = counts.get(key, 0) + 1
    for north in (True, False):
        keys = [key for key in eddies if (latitudes[key[0]] > 0.0) == north and latitudes[key[0]] != 0.0]
        momentum_key = max(keys, key=lambda key: abs(eddies[key][0] / counts[key]))
        heat_key = max(keys, key=lambda key: abs(eddies[key][1] / counts[key]))
        checks.append(check(
            f"{'northern' if north else 'southern'} eddy fluxes",
            True,
            f"largest u'v' {eddies[momentum_key][0] / counts[momentum_key]:+.2f} m2/s2 at {latitudes[momentum_key[0]]:.2f} deg layer {momentum_key[1]}; "
            f"largest v'T' {eddies[heat_key][1] / counts[heat_key]:+.2f} K m/s at {latitudes[heat_key[0]]:.2f} deg layer {heat_key[1]}",
            note=True,
        ))

    window = [row for row in globe if since <= row["time_s"] <= until]
    checks.append(check(
        "global state over the window",
        True,
        f"mean temperature {math.fsum(row['mean_temperature_k'] for row in window) / len(window):.2f} K, fastest wind {max(row['fastest_wind_m_s'] for row in window):.2f} m/s, fastest |omega| {max(row['fastest_omega_pa_s'] for row in window):.3f} Pa/s",
        note=True,
    ))
    return report("heldsuarez", checks)


def check_rest(args: argparse.Namespace) -> int:
    globe_path = args.trace or latest_trace(resting_mountain_scenario, "globe")
    globe = read_numeric_trace(globe_path)
    checks: list[check] = []

    opening = globe[0]["time_s"]
    window = [row for row in globe if row["time_s"] <= opening + rest_days * day_s]
    covered = (window[-1]["time_s"] - opening) / day_s
    checks.append(check(f"the run covers {rest_days:g} days", covered >= rest_days, f"{covered:.2f} days from {opening / day_s:.2f} d, {len(window)} samples"))
    broken = first_non_finite(window)
    checks.append(check("every sample is finite", broken is None, "all finite" if broken is None else f"first non-finite sample at {broken / day_s:.2f} d"))
    if broken is not None:
        return report("rest", checks)

    fastest = max(window, key=lambda row: row["fastest_wind_m_s"])
    checks.append(check(
        f"regression guard: the fastest wind over the ring mountain in {rest_days:g} days is no worse than the {rest_wind_guard_m_s:g} m/s of the Simmons-Burridge weights with the GFDL face pairing, the polar rows' carried faces and the polar filter placed as GFDL places it (experiments 17, 23, 24 and 26)",
        fastest["fastest_wind_m_s"] <= rest_wind_guard_m_s,
        f"fastest {fastest['fastest_wind_m_s']:.3f} m/s at {(fastest['time_s'] - opening) / day_s:.2f} d; {window[-1]['fastest_wind_m_s']:.3f} m/s at day {rest_days:g}; "
        f"fastest |omega| {max(row['fastest_omega_pa_s'] for row in window):.4f} Pa/s",
    ))
    checks.append(check(
        "total air mass is kept",
        mass_drift(window) < mass_drift_tolerance,
        f"largest |M - M0| / M0 {mass_drift(window):.3e}",
    ))
    checks.append(check(
        "mean temperature",
        True,
        f"{window[0]['mean_temperature_k']:.4f} K at the start, {window[-1]['mean_temperature_k']:.4f} K at day {rest_days:g}",
        note=True,
    ))
    return report("rest", checks)


@dataclass
class bench_summary:
    frames: int
    frame_p50_ms: float
    evicted: bool
    tag_p50_us: dict[str, float]


def read_bench_summary(path: Path) -> bench_summary:
    text = path.read_text(encoding="utf-8")
    measured = re.search(r"frames measured:\s*(\d+)\s+p50\s+([\d.]+)\s*ms", text)
    if measured is None:
        raise ValueError(f"{path} has no 'frames measured' line")
    tags = {match[1]: float(match[2]) for match in re.finditer(r"^(\S+)\s+([\d.]+) us\s+[\d.]+ us", text, re.MULTILINE)}
    return bench_summary(frames=int(measured[1]), frame_p50_ms=float(measured[2]), evicted="evicted" in text, tag_p50_us=tags)


@dataclass
class measured_window:
    frames: int
    opened: datetime
    closed: datetime
    summary: Path
    reached: list[tuple[datetime, float]]


log_stamp = r"^\[(\d{4}-\d\d-\d\d \d\d:\d\d:\d\d\.\d+)Z\]"


def log_time(stamp: str) -> datetime:
    return datetime.strptime(stamp, "%Y-%m-%d %H:%M:%S.%f").replace(tzinfo=timezone.utc)


def read_measured_window(log_path: Path) -> measured_window:
    text = log_path.read_text(encoding="utf-8", errors="replace")
    frames = re.search(r"bench: \w+ pacing, \d+ warmup frames then (\d+) measured frames", text)
    opened = re.search(log_stamp + r".*bench: warmup -> measuring after", text, re.MULTILINE)
    closed = re.search(log_stamp + r".*bench: measuring -> done after", text, re.MULTILINE)
    summary = re.search(r"bench: wrote \S+ and (\S+\.txt)$", text, re.MULTILINE)
    if frames is None or opened is None or closed is None or summary is None:
        raise ValueError(f"{log_path} does not name the measured frames, when they began and ended, and the summary it wrote")
    reached = [(log_time(match[1]), float(match[2])) for match in re.finditer(log_stamp + r".*weather: the global model reached ([\d.]+) s after its epoch", text, re.MULTILINE)]
    return measured_window(frames=int(frames[1]), opened=log_time(opened[1]), closed=log_time(closed[1]), summary=Path(summary[1]), reached=reached)


def run_log_of(trace: Path) -> Path:
    stamp = trace.name.split(".")[0]
    named = f"{trace.parent.name}/{trace.name}"
    started = sorted(((path.name.split(".")[-2], path) for path in (Path(os.environ["LOCALAPPDATA"]) / "GSE" / "logs").glob("Sandbox*.*.*.log") if path.name.split(".")[-2] <= stamp), reverse=True)
    for _, path in started:
        if named in path.read_text(encoding="utf-8", errors="replace"):
            return path
    raise FileNotFoundError(f"no Sandbox log started at or before the trace {stamp} names {named}")


def globe_trace_written_by(log_path: Path) -> Path | None:
    written = re.search(r"weather: trace wrote (\S+\.weather\.globe\.csv),", log_path.read_text(encoding="utf-8", errors="replace"))
    return Path(written[1]) if written is not None else None


def check_cost(args: argparse.Namespace) -> int:
    globe = globe_trace_written_by(args.log) if args.log is not None else latest_trace(args.scenario, "globe")
    log_path = args.log or run_log_of(globe)
    scenario = globe.parent.name if globe is not None else args.scenario
    window = read_measured_window(log_path)
    summary = read_bench_summary(window.summary)
    checks: list[check] = []

    inside = [(at, reached) for at, reached in window.reached if window.opened <= at <= window.closed]
    if len(inside) < 2:
        checks.append(check(
            "the global model reports its time at two samples or more inside the measured frames",
            False,
            f"{len(inside)} of {len(window.reached)} 'global model reached' lines of {log_path.name} fall between {window.opened:%H:%M:%S.%f} and {window.closed:%H:%M:%S.%f}",
        ))
        return report("cost", checks)

    stepped_days = (inside[-1][1] - inside[0][1]) / day_s
    stepping_s = (inside[-1][0] - inside[0][0]).total_seconds()
    wall = stepping_s / stepped_days
    window_s = (window.closed - window.opened).total_seconds()
    frames_per_day = window.frames / (window_s / wall)
    checks.append(check(
        "simulated time stepped inside the measured frames",
        True,
        f"{stepped_days:.2f} simulated days between the model's samples at {inside[0][1] / day_s:.2f} d and {inside[-1][1] / day_s:.2f} d, "
        f"{stepping_s:.2f} s apart, inside the {window_s:.2f} s of the {window.frames} measured frames ({log_path.name}); "
        f"{frames_per_day:.3f} measured frames per simulated day; {len(window.reached) - len(inside)} samples fall outside them",
        note=True,
    ))

    checks.append(check(
        f"wall time per simulated day at most {cost_target_s_per_day:g} s",
        wall <= cost_target_s_per_day,
        f"{wall:.3f} s: {stepping_s:.2f} s for {stepped_days:.2f} simulated days, timed by the global model's own samples",
    ))
    tail = summary.frame_p50_ms / 1000.0 * frames_per_day
    checks.append(check(
        "wall time per simulated day at the frame p50 of the summary",
        True,
        f"{tail:.3f} s at {summary.frame_p50_ms:.3f} ms over {summary.frames} frames" + (" (the frame ring evicted frames, so this is the tail of the run)" if summary.evicted else ""),
        note=True,
    ))

    zones = sorted(((tag, value) for tag, value in summary.tag_p50_us.items() if tag.startswith(cost_tag_prefixes)), key=lambda item: -item[1])
    work = math.fsum(value for tag, value in zones if tag.startswith("weather::"))
    checks.append(check(
        "weather work",
        True,
        f"{work / 1e6 * frames_per_day:.4f} thread-seconds per simulated day, the sum of the weather zones' p50 self times",
        note=True,
    ))
    for tag, value in zones:
        checks.append(check(
            tag,
            True,
            f"{value / 1e6 * frames_per_day:.4f} thread-seconds of self time per simulated day ({value / 1000.0:.3f} ms per frame at p50)",
            note=True,
        ))
    if scenario == aquaplanet_cost_scenario:
        checks.extend(projection_checks(wall, trace_beside(globe, "budget") if globe is not None else None))
    return report("cost", checks)


def budget_terms(row: dict[str, float]) -> dict[str, float]:
    return {term: row.get(f"{term}_w_m2", 0.0) for term in budget_split_terms}


def explained_residual(row: dict[str, float]) -> float:
    return -math.fsum(budget_terms(row).values())


def check_budget(args: argparse.Namespace) -> int:
    path = args.trace or latest_trace(args.scenario, "budget")
    rows = read_numeric_trace(path)
    checks: list[check] = []
    missing = [term for term in ("dynamics", "transport", "physics_motion") if f"{term}_w_m2" not in rows[0]]
    if missing:
        checks.append(check("the budget trace carries the energy split", False, f"{path.name} has no {', '.join(missing)} column; it was written before the split existed"))
        return report("budget", checks)

    worst = max(rows, key=lambda row: abs(row["residual_w_m2"] - explained_residual(row)))
    gap = worst["residual_w_m2"] - explained_residual(worst)
    checks.append(check(
        f"the split adds up to the residual within {budget_split_tolerance_w_m2:g} W/m^2 in every interval",
        abs(gap) <= budget_split_tolerance_w_m2,
        f"worst gap {gap:+.2e} W/m^2 at {worst['time_s'] / day_s:.2f} d over {len(rows)} intervals ({path.name}); "
        f"the residual is top net minus the air, ground and motion stores, and the split explains it as minus the energy that the dynamics, the water transport, "
        f"the physics' corner winds, the column's frictional heating and the energy fixer create",
    ))

    since = rows[0]["time_s"] + args.since * day_s
    window = [row for row in rows if row["time_s"] >= since]
    span = math.fsum(row["span_s"] for row in window)
    if span <= 0.0:
        checks.append(check("averaging window", False, f"no interval ends at or after {since / day_s:.2f} d"))
        return report("budget", checks)
    mean = {column: math.fsum(row.get(column, 0.0) * row["span_s"] for row in window) / span for column in ("top_net_w_m2", "residual_w_m2", *(f"{term}_w_m2" for term in budget_split_terms))}
    checks.append(check(
        "mean energy split",
        True,
        f"over {span / day_s:.1f} days from {window[0]['time_s'] / day_s:.2f} d: residual {mean['residual_w_m2']:+.3f}, top net {mean['top_net_w_m2']:+.3f}; "
        + ", ".join(f"{term.replace('_', ' ')} {mean[f'{term}_w_m2']:+.3f}" for term in budget_split_terms)
        + " W/m^2",
        note=True,
    ))
    return report("budget", checks)


def last_climate_year(rows: list[dict[str, float]]) -> list[dict[str, float]]:
    end = max(row["time_s"] for row in rows)
    return [row for row in rows if row["time_s"] > end - budget_year_s]


def zonal_annual_mean(rows: list[dict[str, float]], column: str) -> list[tuple[float, float]]:
    totals: dict[float, list[float]] = {}
    for row in rows:
        held = totals.setdefault(row["latitude_deg"], [0.0, 0.0])
        held[0] += row[column] * row["span_s"]
        held[1] += row["span_s"]
    return sorted((latitude, total / span) for latitude, (total, span) in totals.items())


def area_weighted(profile: list[tuple[float, float]]) -> float:
    weights = [math.cos(math.radians(latitude)) for latitude, _ in profile]
    return math.fsum(weight * value for weight, (_, value) in zip(weights, profile)) / math.fsum(weights)


def finite_climate_row(row: dict[str, float]) -> bool:
    return row["finite"] == 1.0 and all(math.isfinite(value) for column, value in row.items() if column not in cloud_phase_column_names)


def check_aquaplanet(args: argparse.Namespace) -> int:
    climate_path = args.trace or latest_trace(args.scenario, "climate")
    budget_path = trace_beside(climate_path, "budget")
    climate = last_climate_year(read_numeric_trace(climate_path))
    budgets = last_climate_year(read_numeric_trace(budget_path))
    checks: list[check] = []

    span_days = math.fsum(row["span_s"] for row in budgets) / day_s
    checks.append(check("the judged window is a year of daily intervals", span_days >= budget_year_s / day_s - 1.0, f"{span_days:.1f} days in {len(budgets)} intervals from {budgets[0]['time_s'] / day_s:.2f} d to {budgets[-1]['time_s'] / day_s:.2f} d ({climate_path.name})"))
    checks.append(check("every climate row is finite", all(finite_climate_row(row) for row in climate), f"{len(climate)} rows"))

    skin = area_weighted(zonal_annual_mean(climate, "skin_temperature_k"))
    sea = area_weighted(zonal_annual_mean(climate, "sea_temperature_k"))
    checks.append(check(
        f"criterion 4: settled global mean surface temperature between {aquaplanet_temperature_range_k[0]:g} and {aquaplanet_temperature_range_k[1]:g} K",
        within(skin, aquaplanet_temperature_range_k),
        f"surface {skin:.2f} K, sea {sea:.2f} K, area-weighted over the year",
    ))

    weighted = lambda column: math.fsum(row[column] * row["span_s"] for row in budgets) / math.fsum(row["span_s"] for row in budgets)
    top = weighted("top_net_w_m2")
    checks.append(check(
        f"criterion 4: energy in and out at the top of the atmosphere within {settled_imbalance_w_m2:g} W/m^2",
        abs(top) <= settled_imbalance_w_m2,
        f"net {top:+.3f} W/m^2 in (sunlight in {area_weighted(zonal_annual_mean(climate, 'sunlight_in_w_m2')):.2f}, reflected {area_weighted(zonal_annual_mean(climate, 'sunlight_out_w_m2')):.2f}, longwave out {area_weighted(zonal_annual_mean(climate, 'longwave_out_w_m2')):.2f})",
    ))
    every_budget = read_numeric_trace(budget_path)
    end = max(row["time_s"] for row in every_budget)
    before = [row for row in every_budget if end - 2.0 * budget_year_s < row["time_s"] <= end - budget_year_s]
    if math.fsum(row["span_s"] for row in before) >= budget_year_s - day_s:
        checks.append(check(
            f"the year before the judged one, which the bake's rule of {settled_years} balanced years in a row also reads",
            True,
            f"net {span_weighted(before, 'top_net_w_m2'):+.3f} W/m^2 at the top, {span_weighted(before, 'ground_storage_w_m2'):+.3f} W/m^2 into the sea, surface {span_weighted(before, 'skin_temperature_k'):.2f} K",
            note=True,
        ))
    residual = weighted("residual_w_m2")
    checks.append(check(
        f"the energy residual's mean is at most {settled_residual_w_m2:g} W/m^2",
        abs(residual) <= settled_residual_w_m2,
        f"{residual:+.4f} W/m^2; split " + ", ".join(f"{term.replace('_', ' ')} {weighted(f'{term}_w_m2') if f'{term}_w_m2' in budgets[0] else 0.0:+.4f}" for term in budget_split_terms),
    ))

    checks.extend(rain_shape_checks("criterion 4", zonal_annual_mean(climate, "precipitation_mm_day")))
    return report("aquaplanet", checks)


def rain_shape_checks(label: str, rain: list[tuple[float, float]]) -> list[check]:
    checks: list[check] = []
    wettest_latitude, wettest = max(rain, key=lambda item: item[1])
    checks.append(check(
        f"{label}: rain peaks within {rain_peak_reach_deg:g} deg of the equator",
        abs(wettest_latitude) <= rain_peak_reach_deg,
        f"{wettest:.2f} mm/day at {wettest_latitude:+.2f} deg; global mean {area_weighted(rain):.3f} mm/day",
    ))
    for north in (True, False):
        side = sorted(((abs(latitude), value) for latitude, value in rain if (latitude > 0.0) == north and latitude != 0.0))
        span = [(latitude, value) for latitude, value in side if dry_search_deg[0] <= latitude <= dry_search_deg[1]]
        driest_latitude, driest = min(span, key=lambda item: item[1])
        poleward = [(index, latitude, value) for index, (latitude, value) in enumerate(side) if latitude > driest_latitude]
        name = "northern" if north else "southern"
        checks.append(check(
            f"{label}: a {name} rain minimum between {dry_belt_deg[0]:g} and {dry_belt_deg[1]:g} deg",
            within(driest_latitude, dry_belt_deg),
            f"{driest:.2f} mm/day at {driest_latitude:.2f} deg, the least between {dry_search_deg[0]:g} and {dry_search_deg[1]:g} deg",
        ))
        index, storm_latitude, storm = max(poleward, key=lambda item: item[2])
        strict = 0 < index < len(side) - 1 and storm > side[index - 1][1] and storm > side[index + 1][1]
        checks.append(check(
            f"{label}: a second {name} rain maximum between {storm_track_deg[0]:g} and {storm_track_deg[1]:g} deg",
            within(storm_latitude, storm_track_deg) and strict,
            f"{storm:.2f} mm/day at {storm_latitude:.2f} deg, the wettest poleward of the minimum" + ("" if strict else "; it is not a strict local maximum"),
        ))
    checks.append(check("zonal annual mean rain", True, ", ".join(f"{latitude:+.1f} {value:.2f}" for latitude, value in rain), note=True))
    return checks


def global_days(climate: list[dict[str, float]]) -> list[dict[str, float]]:
    days: dict[float, list[dict[str, float]]] = {}
    for row in climate:
        days.setdefault(row["time_s"], []).append(row)
    out = []
    for time_s, rows in sorted(days.items()):
        weights = [math.cos(math.radians(row["latitude_deg"])) for row in rows]
        mean = lambda column: math.fsum(weight * row[column] for weight, row in zip(weights, rows)) / math.fsum(weights)
        out.append({
            "time_s": time_s,
            "span_s": rows[0]["span_s"],
            "albedo": mean("sunlight_out_w_m2") / mean("sunlight_in_w_m2"),
            "cloud_cover": mean("cloud_cover"),
            "low_cloud_cover": mean("low_cloud_cover"),
            "sea_temperature_k": mean("sea_temperature_k"),
            "skin_temperature_k": mean("skin_temperature_k"),
            "sea_ice_cover": mean("sea_ice_cover"),
            "finite": min(row["finite"] for row in rows),
        })
    return out


def ice_edges(climate: list[dict[str, float]]) -> tuple[float | None, float | None]:
    cover = zonal_annual_mean(climate, "sea_ice_cover")
    north = [latitude for latitude, share in cover if latitude > 0.0 and share >= ice_edge_cover]
    south = [latitude for latitude, share in cover if latitude < 0.0 and share >= ice_edge_cover]
    return (min(north) if north else None, max(south) if south else None)


def edge_text(edges: tuple[float | None, float | None]) -> str:
    return " / ".join("none" if edge is None else f"{edge:+.1f}" for edge in edges)


def span_weighted(rows: list[dict[str, float]], column: str) -> float:
    return math.fsum(row[column] * row["span_s"] for row in rows) / math.fsum(row["span_s"] for row in rows)


def read_bake_year_s(log_path: Path) -> float:
    found = re.search(r"a planet year is ([0-9.]+) s;", log_path.read_text(encoding="utf-8", errors="replace"))
    if found is None:
        raise ValueError(f"{log_path} has no line naming the planet year (the moist planet's start line, or before stage 4 task 18 the climate bake's opening line)")
    return float(found[1])


@dataclass
class implied_transport:
    profile: list[tuple[float, dict[str, float]]]
    edges: list[tuple[float, float]]
    stored_per_area: float


def implied_transport_of(climate: list[dict[str, float]]) -> implied_transport:
    rows: dict[float, dict[str, float]] = {}
    for column in ("sunlight_in_w_m2", "sunlight_out_w_m2", "clear_sunlight_out_w_m2", "longwave_out_w_m2", "surface_sunlight_w_m2", "surface_longwave_down_w_m2", "surface_longwave_up_w_m2", "sensible_w_m2", "latent_w_m2", "sea_ice_cover", "skin_temperature_k", "sea_temperature_k"):
        for latitude, value in zonal_annual_mean(climate, column):
            rows.setdefault(latitude, {})[column] = value
    profile = sorted(rows.items())
    step = math.radians(profile[1][0] - profile[0][0])
    heating = []
    areas = []
    for latitude, row in profile:
        top = row["sunlight_in_w_m2"] - row["sunlight_out_w_m2"] - row["longwave_out_w_m2"]
        surface = row["surface_sunlight_w_m2"] + row["surface_longwave_down_w_m2"] - row["surface_longwave_up_w_m2"] - row["sensible_w_m2"] - row["latent_w_m2"]
        area = 2.0 * math.pi * aquaplanet_radius_m ** 2 * (math.sin(math.radians(latitude) + step / 2.0) - math.sin(math.radians(latitude) - step / 2.0))
        heating.append((top - surface) * area)
        areas.append(area)
    stored_per_area = math.fsum(heating) / math.fsum(areas)
    carried = 0.0
    edges = []
    for (latitude, _), absorbed, area in zip(profile, heating, areas):
        carried += absorbed - stored_per_area * area
        edges.append((latitude + math.degrees(step) / 2.0, carried))
    return implied_transport(profile, edges, stored_per_area)


def sea_transport_of(climate: list[dict[str, float]]) -> list[tuple[float, float, float]] | None:
    if "sea_spreading_w_m2" not in climate[0]:
        return None
    profile = zonal_annual_mean(climate, "sea_spreading_w_m2")
    step = math.radians(profile[1][0] - profile[0][0])
    carried = 0.0
    rows = []
    for latitude, heating in profile:
        area = 2.0 * math.pi * aquaplanet_radius_m ** 2 * (math.sin(math.radians(latitude) + step / 2.0) - math.sin(math.radians(latitude) - step / 2.0))
        carried -= heating * area
        rows.append((heating, latitude + math.degrees(step) / 2.0, carried))
    return rows


def zonal_split_checks(climate: list[dict[str, float]]) -> list[check]:
    implied = implied_transport_of(climate)
    profile = implied.profile
    stored_per_area = implied.stored_per_area
    sea = sea_transport_of(climate)
    lines = []
    for index, ((latitude, row), (edge, carried)) in enumerate(zip(profile, implied.edges)):
        sea_text = "" if sea is None else f", sea heated {sea[index][0]:+.2f} W/m^2 and carries {sea[index][2] / 1e15:+.2f} PW north across {sea[index][1]:+.1f}"
        lines.append(
            f"{latitude:+.1f}: ice {row['sea_ice_cover']:.2f}, albedo {row['sunlight_out_w_m2'] / max(row['sunlight_in_w_m2'], 1e-9):.3f} "
            f"(clear {row['clear_sunlight_out_w_m2'] / max(row['sunlight_in_w_m2'], 1e-9):.3f}), surface {row['skin_temperature_k']:.1f} K "
            f"({row['skin_temperature_k'] - row['sea_temperature_k']:+.2f} K from the sea), "
            f"air carries {carried / 1e15:+.2f} PW north across {edge:+.1f}{sea_text}"
        )
    open_rows = [(latitude, row) for latitude, row in profile if row["sea_ice_cover"] < open_sea_ice_cover]
    coldest_open = min(open_rows, key=lambda item: item[1]["skin_temperature_k"] - item[1]["sea_temperature_k"]) if open_rows else None
    ice_rows = [row for _, row in profile if row["sea_ice_cover"] >= ice_edge_cover and row["sunlight_in_w_m2"] > 0.0]
    ice_albedo = math.fsum(row["sunlight_out_w_m2"] for row in ice_rows) / math.fsum(row["sunlight_in_w_m2"] for row in ice_rows) if ice_rows else float("nan")
    ice_clear = math.fsum(row["clear_sunlight_out_w_m2"] for row in ice_rows) / math.fsum(row["sunlight_in_w_m2"] for row in ice_rows) if ice_rows else float("nan")
    checks = [
        check("the zonal split: ice-covered rows", True, f"{len(ice_rows)} rows at cover >= {ice_edge_cover:g}, albedo {ice_albedo:.3f}, clear-sky albedo {ice_clear:.3f}; the air stores {stored_per_area:+.3f} W/m^2 over the window, spread evenly before the transport is summed", note=True),
        check("the zonal split by row", True, "; ".join(lines), note=True),
        check(
            f"the surface less the sea in rows with yearly sea-ice cover under {open_sea_ice_cover:g}",
            True,
            "no such row" if coldest_open is None else
            f"coldest {coldest_open[1]['skin_temperature_k'] - coldest_open[1]['sea_temperature_k']:+.3f} K at {coldest_open[0]:+.2f} deg; "
            + ", ".join(f"{latitude:+.1f} {row['skin_temperature_k'] - row['sea_temperature_k']:+.3f}" for latitude, row in open_rows),
            note=True,
        ),
    ]
    if sea is not None:
        north = max(sea, key=lambda row: row[2])
        south = min(sea, key=lambda row: row[2])
        checks.append(check(
            "the sea's lateral spreading",
            True,
            f"carries at most {north[2] / 1e15:+.2f} PW north across {north[1]:+.1f} and {south[2] / 1e15:+.2f} PW across {south[1]:+.1f}; "
            f"what is left across the north pole is {sea[-1][2] / 1e15:+.4f} PW, which a conserving spread keeps near zero",
            note=True,
        ))
    return checks


def in_window(rows: list[dict[str, float]], begin_s: float, end_s: float) -> list[dict[str, float]]:
    return [row for row in rows if begin_s < row["time_s"] <= end_s + 1.0]


def window_text(budgets: list[dict[str, float]], days: list[dict[str, float]], climate: list[dict[str, float]]) -> str:
    return (
        f"top {span_weighted(budgets, 'top_net_w_m2'):+7.2f} W/m^2, into the sea {span_weighted(budgets, 'ground_storage_w_m2'):+7.2f} W/m^2, surface {span_weighted(budgets, 'skin_temperature_k'):.2f} K, "
        f"sea {span_weighted(days, 'sea_temperature_k'):.2f} K, albedo {span_weighted(days, 'albedo'):.3f}, cloud {span_weighted(days, 'cloud_cover'):.3f} (low {span_weighted(days, 'low_cloud_cover'):.3f}), "
        f"sea ice {span_weighted(days, 'sea_ice_cover'):.3f}, ice edge N/S {edge_text(ice_edges(climate))}"
    )


def month_checks(label: str, begin_s: float, year_s: float, budgets: list[dict[str, float]], days: list[dict[str, float]], climate: list[dict[str, float]]) -> list[check]:
    checks = []
    month_s = year_s / spin_up_months
    for month in range(spin_up_months):
        begin = begin_s + month * month_s
        end = begin + month_s
        in_days = in_window(days, begin, end)
        in_budgets = in_window(budgets, begin, end)
        if in_days and in_budgets:
            checks.append(check(f"{label}, month {month + 1}", True, window_text(in_budgets, in_days, in_window(climate, begin, end)), note=True))
    return checks


def check_spinup(args: argparse.Namespace) -> int:
    climate_path = args.trace or latest_trace(args.scenario, "climate")
    budget_path = trace_beside(climate_path, "budget")
    climate = read_numeric_trace(climate_path)
    budgets = read_numeric_trace(budget_path)
    days = global_days(climate)
    try:
        log_path = args.log or run_log_of(climate_path)
    except FileNotFoundError as missing:
        raise FileNotFoundError(f"{missing}; a bake flushes its engine log after each planet year, so before its first year ends pass --log with the log of the run") from missing
    year_s = read_bake_year_s(log_path)
    checks: list[check] = []

    first_year = in_window(budgets, 0.0, year_s)
    span_days = math.fsum(row["span_s"] for row in first_year) / day_s
    checks.append(check("the trace covers the first planet year", span_days >= year_s / day_s - 1.0, f"{span_days:.2f} of {year_s / day_s:.2f} days in {len(first_year)} budget intervals ({climate_path.name}; the year from {log_path.name})"))
    checks.append(check("every climate row is finite", all(row["finite"] == 1.0 for row in days), f"{len(days)} days"))

    after = [row for row in days if row["time_s"] > spin_up_transient_days * day_s]
    cloudiest = max(after, key=lambda row: row["cloud_cover"])
    brightest = max(after, key=lambda row: row["albedo"])
    checks.append(check(
        f"no global overcast after day {spin_up_transient_days:g}: daily cloud cover under {spin_up_overcast_cover:g}",
        cloudiest["cloud_cover"] < spin_up_overcast_cover,
        f"most {cloudiest['cloud_cover']:.3f} on the day ending {cloudiest['time_s'] / day_s:.2f} d",
    ))
    checks.append(check(
        f"no global overcast after day {spin_up_transient_days:g}: daily planetary albedo under {spin_up_bright_albedo:g}",
        brightest["albedo"] < spin_up_bright_albedo,
        f"most {brightest['albedo']:.3f} on the day ending {brightest['time_s'] / day_s:.2f} d",
    ))
    whole_years = int((max(row["time_s"] for row in budgets) + 1.0) // year_s)
    for year in range(1, whole_years + 2):
        begin = (year - 1) * year_s
        in_budgets = in_window(budgets, begin, begin + year_s)
        in_days = in_window(days, begin, begin + year_s)
        if not in_budgets or not in_days:
            continue
        whole = year <= whole_years
        checks.append(check(f"planet year {year}" + ("" if whole else f", {math.fsum(row['span_s'] for row in in_budgets) / day_s:.1f} days so far"), True, window_text(in_budgets, in_days, in_window(climate, begin, begin + year_s)), note=True))

    balances = [(year, span_weighted(window, "top_net_w_m2"), span_weighted(window, "ground_storage_w_m2")) for year in range(1, whole_years + 1) if (window := in_window(budgets, (year - 1) * year_s, year * year_s))]
    last = balances[-settled_years:]
    checks.append(check(
        f"settled as the bake judges it: the last {settled_years} whole planet years each within {settled_imbalance_w_m2:g} W/m^2 at the top of the atmosphere and into the sea",
        len(last) == settled_years and all(abs(top) <= settled_imbalance_w_m2 and abs(ground) <= settled_imbalance_w_m2 for _, top, ground in last),
        "; ".join(f"year {year}: top {top:+.3f}, into the sea {ground:+.3f} W/m^2" for year, top, ground in last) if last else "no whole year yet",
    ))

    checks.extend(month_checks("planet year 1", 0.0, year_s, budgets, days, climate))
    last_begin = (max(whole_years, 1) - 1) * year_s
    if whole_years > 1:
        checks.extend(month_checks(f"planet year {whole_years}", last_begin, year_s, budgets, days, climate))
    split_begin = (args.year - 1) * year_s if args.year else last_begin
    if args.zonal:
        checks.extend(zonal_split_checks(in_window(climate, split_begin, split_begin + year_s)))
    if args.tilt_range:
        checks.extend(untilted_checks(settled_bake(climate_path.name, year_s, split_begin, between(climate, split_begin, split_begin + year_s + year_end_tolerance_s), [], climate_path)))
    if args.rows:
        checks.extend(row_window_checks(climate, read_numeric_trace(args.against) if args.against else None))
    return report("spinup", checks)


def row_window_summary(climate: list[dict[str, float]], begin_days: float, end_days: float) -> dict[float, dict[str, float]]:
    window = [row for row in climate if begin_days * day_s < row["time_s"] <= end_days * day_s]
    summary: dict[float, dict[str, float]] = {}
    for column in ("cloud_cover", "low_cloud_cover", "sunlight_in_w_m2", "sunlight_out_w_m2", "air_temperature_k", "sea_temperature_k", "vapour_mm"):
        for latitude, value in zonal_annual_mean(window, column):
            summary.setdefault(latitude, {})[column] = value
    return summary


def row_window_text(row: dict[str, float]) -> str:
    albedo = f"{row['sunlight_out_w_m2'] / row['sunlight_in_w_m2']:.2f}" if row["sunlight_in_w_m2"] > 0.0 else "dark"
    return f"cloud {row['cloud_cover']:.2f} (low {row['low_cloud_cover']:.2f}), albedo {albedo}, air - sea {row['air_temperature_k'] - row['sea_temperature_k']:+.1f} K, vapour {row['vapour_mm']:.1f} mm"


def row_window_checks(climate: list[dict[str, float]], against: list[dict[str, float]] | None) -> list[check]:
    checks = []
    for begin, end in spin_up_row_windows_days:
        here = row_window_summary(climate, begin, end)
        there = row_window_summary(against, begin, end) if against is not None else {}
        lines = []
        for latitude, row in sorted(here.items()):
            line = f"{latitude:+.1f}: {row_window_text(row)}"
            if latitude in there:
                line += f" [against {row_window_text(there[latitude])}]"
            lines.append(line)
        checks.append(check(f"days {begin:g} to {end:g} by row", True, "; ".join(lines), note=True))
    return checks


def last_days(rows: list[dict[str, float]], days: float) -> list[dict[str, float]]:
    end = max(row["time_s"] for row in rows)
    return [row for row in rows if row["time_s"] > end - days * day_s]


def radiation_split(climate: list[dict[str, float]]) -> dict[str, float]:
    mean = lambda column: area_weighted(zonal_annual_mean(climate, column))
    arriving = mean("sunlight_in_w_m2")
    reflected = mean("sunlight_out_w_m2")
    clear_reflected = mean("clear_sunlight_out_w_m2")
    longwave = mean("longwave_out_w_m2")
    clear_longwave = mean("clear_longwave_out_w_m2")
    return {
        "sunlight in": arriving,
        "absorbed sunlight": arriving - reflected,
        "clear-sky absorbed sunlight": arriving - clear_reflected,
        "planetary albedo": reflected / arriving,
        "clear-sky albedo": clear_reflected / arriving,
        "outgoing longwave": longwave,
        "clear-sky outgoing longwave": clear_longwave,
        "shortwave cloud effect": clear_reflected - reflected,
        "longwave cloud effect": clear_longwave - longwave,
        "top_net": arriving - reflected - longwave,
        "column vapour": mean("vapour_mm"),
        "cloud_cover": mean("cloud_cover"),
        "low cloud": mean("low_cloud_cover"),
        "middle cloud": mean("middle_cloud_cover"),
        "high cloud": mean("high_cloud_cover"),
        "precipitation_mm_day": mean("precipitation_mm_day"),
        "convective share of rain": mean("convective_precipitation_mm_day") / mean("precipitation_mm_day"),
        "deep convection share": mean("deep_convection_share"),
        "surface temperature": mean("skin_temperature_k"),
    }


def equatorial_lid(zonal_path: Path, days: float) -> str:
    rows = last_days(read_numeric_trace(zonal_path), days)
    profile: dict[int, list[float]] = {}
    for row in rows:
        if abs(row["latitude_deg"]) <= lid_reach_deg:
            held = profile.setdefault(int(row["layer"]), [0.0, 0.0, row["sigma"]])
            held[0] += row["temperature_k"] * math.cos(math.radians(row["latitude_deg"]))
            held[1] += math.cos(math.radians(row["latitude_deg"]))
    layers = [(held[2], held[0] / held[1]) for _, held in sorted(profile.items())]
    steps = [(layers[index][0], layers[index + 1][1] - layers[index][1]) for index in range(len(layers) - 1)]
    sigma, warming = max(steps, key=lambda item: item[1])
    temperatures = ", ".join(f"{share:.3f} {temperature:.1f}" for share, temperature in layers)
    return f"largest warming with height {warming:+.2f} K above sigma {sigma:.3f}; sigma and temperature (K) within {lid_reach_deg:g} deg of the equator: {temperatures}"


def check_ape(args: argparse.Namespace) -> int:
    climate_path = args.trace or latest_trace(args.scenario, "climate")
    climate = last_days(read_numeric_trace(climate_path), args.days)
    published = json.loads(ape_reference_path.read_text(encoding="utf-8"))
    checks: list[check] = []

    span_days = len({row["time_s"] for row in climate}) * climate[0]["span_s"] / day_s
    checks.append(check(f"the judged window is the last {args.days:g} days", span_days >= args.days - 1.0, f"{span_days:.1f} days ending at {max(row['time_s'] for row in climate) / day_s:.2f} d ({climate_path.name})"))
    checks.append(check("every climate row is finite", all(finite_climate_row(row) for row in climate), f"{len(climate)} rows"))

    split = radiation_split(climate)
    checks.append(check(
        "the planet's sunlight is the experiment's",
        abs(split["sunlight in"] - published["insolation_w_m2"]["value"]) <= 0.01 * published["insolation_w_m2"]["value"],
        f"{split['sunlight in']:.2f} W/m^2 against {published['insolation_w_m2']['value']:g} W/m^2 ({published['insolation_w_m2']['source']})",
    ))

    rain = zonal_annual_mean(climate, "precipitation_mm_day")
    for item in published["judged"]:
        if item.get("peak"):
            latitude, value = max(rain, key=lambda entry: entry[1])
            detail = f"{value:.2f} mm/day at {latitude:+.2f} deg"
        elif "reach_deg" in item:
            value = area_weighted([(latitude, amount) for latitude, amount in rain if abs(latitude) <= item["reach_deg"]])
            detail = f"{value:.3f}"
        else:
            value = split[item.get("column", item.get("derived_column"))]
            detail = f"{value:.3f}"
        checks.append(check(
            f"APE CONTROL: {item['name']} between {item['low']:g} and {item['high']:g}",
            item["low"] <= value <= item["high"],
            f"{detail}; {item['source']}" + (f"; range {item['derived']}" if "derived" in item else ""),
        ))
    for item in published["stated_only"]:
        checks.append(check(f"APE CONTROL states: {item['name']}", True, item["statement"], note=True))

    checks.append(check("the radiation split", True, ", ".join(f"{name} {value:.3f}" for name, value in split.items()), note=True))
    checks.append(check("zonal mean rain", True, ", ".join(f"{latitude:+.1f} {value:.2f}" for latitude, value in rain), note=True))
    checks.append(check("the equatorial temperature profile", True, equatorial_lid(trace_beside(climate_path, "zonal"), args.days), note=True))
    highest = max(row["highest_convective_top_m"] for row in climate)
    checks.append(check("the highest convective top in the window", True, f"{highest:.0f} m", note=True))

    if args.against:
        other_path = args.against if args.against.suffix == ".csv" else latest_trace(str(args.against), "climate")
        other = radiation_split(last_days(read_numeric_trace(other_path), args.days))
        for name in ("absorbed sunlight", "outgoing longwave", "top_net"):
            gap = split[name] - other[name]
            checks.append(check(
                f"the two starts settle to one state: {name} within {settled_imbalance_w_m2:g} W/m^2",
                abs(gap) <= settled_imbalance_w_m2,
                f"{split[name]:.3f} here against {other[name]:.3f} in {other_path.name}, {gap:+.3f} W/m^2",
            ))
        checks.append(check("the other start's radiation split", True, ", ".join(f"{name} {value:.3f}" for name, value in other.items()), note=True))
        checks.append(check("the other start's equatorial temperature profile", True, equatorial_lid(trace_beside(other_path, "zonal"), args.days), note=True))
    return report("ape", checks)


def check_feedback(args: argparse.Namespace) -> int:
    control_path = args.control or latest_trace(ape_scenario, "climate")
    warm_path = args.warm or latest_trace(ape_warm_scenario, "climate")
    control = last_days(read_numeric_trace(control_path), args.days)
    warm = last_days(read_numeric_trace(warm_path), args.days)
    checks: list[check] = []
    checks.append(check("every climate row of both runs is finite", all(finite_climate_row(row) for row in control + warm), f"{control_path.name}, {warm_path.name}"))
    before = radiation_split(control)
    after = radiation_split(warm)
    warming = after["surface temperature"] - before["surface temperature"]
    checks.append(check("the sea warmed by the offset", abs(warming - ape_warm_offset_k) <= 0.5, f"{warming:+.3f} K"))
    clear = lambda split: split["clear-sky absorbed sunlight"] - split["clear-sky outgoing longwave"]
    parts = {
        "all-sky": after["top_net"] - before["top_net"],
        "clear-sky": clear(after) - clear(before),
        "clear-sky longwave": before["clear-sky outgoing longwave"] - after["clear-sky outgoing longwave"],
        "shortwave cloud": after["shortwave cloud effect"] - before["shortwave cloud effect"],
        "longwave cloud": after["longwave cloud effect"] - before["longwave cloud effect"],
    }
    feedback = {name: change / warming for name, change in parts.items()}
    low, high = published_all_sky_feedback
    checks.append(check(
        f"the all-sky feedback is between {low:g} and {high:g} W/m^2/K",
        low <= feedback["all-sky"] <= high,
        f"{feedback['all-sky']:+.3f} W/m^2/K; {published_feedback_source}",
    ))
    checks.append(check("the feedback by part, W/m^2/K", True, ", ".join(f"{name} {value:+.3f}" for name, value in feedback.items()), note=True))
    for name in ("low cloud", "middle cloud", "high cloud", "column vapour", "precipitation_mm_day"):
        checks.append(check(f"{name} change", True, f"{before[name]:.3f} -> {after[name]:.3f}", note=True))
    return report("feedback", checks)


transport_parts = ("total", "mean meridional", "steady mean meridional", "transient mean meridional", "eddy")


def transport_by_edge(overturning: list[dict[str, float]]) -> dict[float, dict[str, dict[str, float]]]:
    held: dict[float, dict[str, list[float]]] = {}
    for row in overturning:
        layers = held.setdefault(round(row["latitude_deg"], 4), {})
        sums = layers.setdefault(int(row["layer"]), [0.0] * 8)
        for index, column in enumerate(("northward_kg_s", "dry_static_w", "latent_w", "mean_dry_static_w", "mean_latent_w", "zonal_dry_static_j_kg", "zonal_latent_j_kg")):
            sums[index] += row[column]
        sums[7] += 1.0
    by_edge = {}
    for latitude, layers in sorted(held.items()):
        energy = {"dry static": dict.fromkeys(transport_parts, 0.0), "latent": dict.fromkeys(transport_parts, 0.0)}
        mass = 0.0
        for sums in layers.values():
            count = sums[7]
            northward = sums[0] / count
            mass += northward
            for kind, total, mean, zonal in (("dry static", sums[1], sums[3], sums[5]), ("latent", sums[2], sums[4], sums[6])):
                part = energy[kind]
                part["total"] += total / count
                part["mean meridional"] += mean / count
                part["steady mean meridional"] += northward * zonal / count
        for part in energy.values():
            part["transient mean meridional"] = part["mean meridional"] - part["steady mean meridional"]
            part["eddy"] = part["total"] - part["mean meridional"]
        energy["moist static"] = {name: energy["dry static"][name] + energy["latent"][name] for name in transport_parts}
        energy["air"] = {"northward_kg_s": mass}
        by_edge[latitude] = energy
    return by_edge


def check_transport(args: argparse.Namespace) -> int:
    overturning_path = args.trace or latest_trace(args.scenario, "overturning")
    climate_path = trace_beside(overturning_path, "climate")
    overturning = last_days(read_numeric_trace(overturning_path), args.days)
    climate = last_days(read_numeric_trace(climate_path), args.days)
    published = json.loads(ape_reference_path.read_text(encoding="utf-8")).get("poleward_transport", [])
    checks: list[check] = []

    span_days = len({row["time_s"] for row in overturning})
    checks.append(check(f"the judged window is the last {args.days:g} days", span_days >= args.days - 1.0, f"{span_days} daily intervals ending at {max(row['time_s'] for row in overturning) / day_s:.2f} d ({overturning_path.name})"))
    checks.append(check("every overturning row is finite", all(math.isfinite(value) for row in overturning for value in row.values()), f"{len(overturning)} rows"))

    by_edge = transport_by_edge(overturning)
    implied = {round(edge, 4): carried for edge, carried in implied_transport_of(climate).edges}
    lines = []
    for latitude, energy in by_edge.items():
        moist = energy["moist static"]
        lines.append(
            f"{latitude:+.2f}: moist static {moist['total'] / 1e15:+.3f} PW (dry {energy['dry static']['total'] / 1e15:+.3f}, latent {energy['latent']['total'] / 1e15:+.3f}); "
            f"mean meridional {moist['mean meridional'] / 1e15:+.3f} (steady {moist['steady mean meridional'] / 1e15:+.3f}, transient {moist['transient mean meridional'] / 1e15:+.3f}), eddy {moist['eddy'] / 1e15:+.3f} "
            f"(dry {energy['dry static']['eddy'] / 1e15:+.3f}, latent {energy['latent']['eddy'] / 1e15:+.3f}); "
            f"implied {implied.get(latitude, math.nan) / 1e15:+.3f} PW; net air {energy['air']['northward_kg_s'] / 1e9:+.4f} Tg/s"
        )
    checks.append(check("northward energy transport by edge, from the dynamics' mass fluxes", True, "; ".join(lines), note=True))

    for hemisphere, sign in (("north", 1.0), ("south", -1.0)):
        edges = [(latitude, energy) for latitude, energy in by_edge.items() if latitude * sign > 0.0]
        for kind in ("moist static", "dry static", "latent"):
            for part in ("total", "mean meridional", "eddy"):
                latitude, energy = max(edges, key=lambda item: sign * item[1][kind][part])
                checks.append(check(f"the {hemisphere}ern peak of the {part} {kind} transport", True, f"{energy[kind][part] / 1e15:+.3f} PW across {latitude:+.2f}", note=True))
        latitude, carried = max(((edge, value) for edge, value in implied.items() if edge * sign > 0.0), key=lambda item: sign * item[1])
        checks.append(check(f"the {hemisphere}ern peak of the implied transport", True, f"{carried / 1e15:+.3f} PW across {latitude:+.2f}", note=True))

    gaps = [abs(energy["moist static"]["total"] - implied[latitude]) for latitude, energy in by_edge.items() if latitude in implied]
    largest = max(implied.values(), key=abs)
    checks.append(check("the traced total against the implied transport", True, f"largest gap {max(gaps) / 1e15:.3f} PW, against an implied peak of {abs(largest) / 1e15:.3f} PW; the implied transport spreads the air's storage {implied_transport_of(climate).stored_per_area:+.3f} W/m^2 evenly", note=True))

    for item in published:
        if "low_pw" in item:
            peak = max(abs(energy["moist static"]["total"]) for latitude, energy in by_edge.items() if abs(abs(latitude) - item["latitude_deg"]) <= item.get("reach_deg", 10.0))
            checks.append(check(
                f"{item['name']}: the moist static transport near {item['latitude_deg']:g} deg between {item['low_pw']:g} and {item['high_pw']:g} PW",
                item["low_pw"] <= peak / 1e15 <= item["high_pw"],
                f"{peak / 1e15:.3f} PW; {item['status']}: {item['source']}",
            ))
        else:
            checks.append(check(f"published: {item['name']}", True, f"{item['statement']} ({item['status']}: {item['source']})", note=True))
    return report("transport", checks)


heating_processes = ("sunlight_k_d", "longwave_k_d", "mixing_k_d", "convection_k_d", "clouds_k_d", "fall_k_d", "dynamics_k_d", "fixer_k_d")


def check_heating(args: argparse.Namespace) -> int:
    heating_path = args.trace or latest_trace(args.scenario, "heating")
    rows = last_days(read_numeric_trace(heating_path), args.days)
    checks: list[check] = []
    span_days = len({row["time_s"] for row in rows})
    checks.append(check(f"the judged window is the last {args.days:g} days", span_days >= args.days - 1.0, f"{span_days} daily rows a cell ending at {max(row['time_s'] for row in rows) / day_s:.2f} d ({heating_path.name})"))
    checks.append(check("every heating row is finite", all(math.isfinite(value) for row in rows for value in row.values()), f"{len(rows)} rows"))

    by_layer: dict[int, dict[str, float]] = {}
    for row in rows:
        if abs(row["latitude_deg"]) > args.reach:
            continue
        weight = math.cos(math.radians(row["latitude_deg"]))
        held = by_layer.setdefault(int(row["layer"]), {"weight": 0.0, "sigma": row["sigma"]})
        held["weight"] += weight
        for name, value in row.items():
            if name not in ("time_s", "row", "latitude_deg", "layer", "sigma"):
                held[name] = held.get(name, 0.0) + weight * value
    profile = {layer: {name: (value / held["weight"] if name not in ("weight", "sigma") else value) for name, value in held.items()} for layer, held in sorted(by_layer.items())}

    for layer, mean in profile.items():
        if mean["sigma"] > args.below_sigma:
            continue
        radiative = mean["sunlight_k_d"] + mean["longwave_k_d"]
        other = mean["total_k_d"] - radiative
        processes = ", ".join(f"{name.removesuffix('_k_d')} {mean[name]:+.3f}" for name in heating_processes)
        checks.append(check(
            f"within {args.reach:g} deg of the equator, layer {layer} (sigma {mean['sigma']:.3f})",
            True,
            f"{mean['temperature_k']:.2f} K, q {mean['specific_humidity']:.3e}, saturation {mean['saturation_ratio']:.3f}, cloud fraction {mean['cloud_fraction']:.3f}, ice {mean['cloud_ice']:.3e}; K/day: {processes}; radiation {radiative:+.3f}, everything else {other:+.3f}, total {mean['total_k_d']:+.3f}",
            note=True,
        ))
    return report("heating", checks)


convection_outcomes = ("no_base", "no_buoyancy", "shallow", "deep")
convection_kinds = {"deep": ("deep_available_j_kg", "deep_boundary_j_kg", "deep_depth_hpa", "deep_test_top_m", "deep_updraft_top_m", "deep_tall"), "shallow": ("shallow_depth_hpa", "shallow_test_top_m", "shallow_updraft_top_m")}
ascent_stops = ("loading", "dilution", "either", "both", "environment", "still_buoyant")
ascents = ("test", "updraft")


def latitude_band(text: str) -> tuple[float, float]:
    low, high = (float(value) for value in text.split(","))
    if not 0.0 <= low <= high:
        raise argparse.ArgumentTypeError(f"a band is LO,HI with 0 <= LO <= HI, not {text}")
    return low, high


def check_convection(args: argparse.Namespace) -> int:
    convection_path = args.trace or latest_trace(args.scenario, "convection")
    low, high = args.band or (0.0, args.reach)
    within = lambda row: low <= abs(row["latitude_deg"]) <= high
    where = f"between {low:g} and {high:g} deg from the equator"
    rows = [row for row in last_days(read_numeric_trace(convection_path), args.days) if within(row)]
    checks: list[check] = []
    span_days = len({row["time_s"] for row in rows})
    checks.append(check(f"the judged window is the last {args.days:g} days", span_days >= args.days - 1.0, f"{span_days} daily rows a latitude ending at {max(row['time_s'] for row in rows) / day_s:.2f} d ({convection_path.name})"))
    checks.append(check("every convection row is finite", all(math.isfinite(value) for row in rows for value in row.values()), f"{len(rows)} rows {where}"))

    weights = [math.cos(math.radians(row["latitude_deg"])) for row in rows]
    share = lambda column: math.fsum(weight * row[column] for weight, row in zip(weights, rows)) / math.fsum(weights)
    outcomes = {name: share(name) for name in convection_outcomes}
    checks.append(check(f"{where}, the share of cell-steps by what decided the column's convection", True, ", ".join(f"{name.replace('_', ' ')} {value:.4f}" for name, value in outcomes.items()) + f"; sum {math.fsum(outcomes.values()):.6f}", note=True))

    for kind, columns in convection_kinds.items():
        kind_weights = [weight * row[kind] for weight, row in zip(weights, rows)]
        whole = math.fsum(kind_weights)
        if whole <= 0.0:
            checks.append(check(f"{kind} test clouds", True, "none in the window", note=True))
            continue
        means = {column: math.fsum(weight * row[column] for weight, row in zip(kind_weights, rows)) / whole for column in columns}
        flowing = share(f"{kind}_flowing") / outcomes[kind]
        detail = f"closed with a positive mass flux {flowing:.4f} of the time; " + ", ".join(f"{column} {value:.4f}" if column == "deep_tall" else f"{column} {value:.1f}" for column, value in means.items())
        if kind == "deep":
            detail += f"; held at zero by the boundary-layer term {share('deep_held_by_boundary') / outcomes[kind]:.4f} of the time"
        checks.append(check(f"{kind} test clouds, means over the cell-steps that closed as {kind}", True, detail, note=True))
        if f"{kind}_test_loading" in rows[0]:
            for ascent in ascents:
                stops = {stop: math.fsum(weight * row[f"{kind}_{ascent}_{stop}"] for weight, row in zip(kind_weights, rows)) / whole for stop in ascent_stops}
                checks.append(check(f"what ended the {kind} {ascent} parcel's ascent: at its last edge, buoyant without its condensate (loading), buoyant as its cloud-base air settled there (dilution), either alone, only both, neither (environment), or still buoyant where it stopped, at the model top or where its kinetic energy ran out", True, ", ".join(f"{stop.replace('_', ' ')} {value:.4f}" for stop, value in stops.items()), note=True))
    closed = outcomes["shallow"] + outcomes["deep"]
    if closed > 0.0:
        closed_mean = lambda column: conditional_mean(rows, weights, column, lambda row: row["shallow"] + row["deep"])
        detail = f"mass flux capped by the steadiest flux {share('capped') / closed:.4f} of the time; mean cloud base {closed_mean('cloud_base_m'):.0f} m"
        if "near_deep_threshold" in rows[0]:
            detail += f"; test cloud within 50 hPa of the deep threshold {closed_mean('near_deep_threshold'):.4f} of the time"
        checks.append(check("closed clouds", True, detail, note=True))

    climate_path = trace_beside(convection_path, "climate")
    climate = [row for row in last_days(read_numeric_trace(climate_path), args.days) if within(row)]
    tall = math.fsum(math.cos(math.radians(row["latitude_deg"])) * row["deep_convection_share"] for row in climate) / math.fsum(math.cos(math.radians(row["latitude_deg"])) for row in climate)
    deep_tall = math.fsum(weight * row["deep"] * row["deep_tall"] for weight, row in zip(weights, rows)) / math.fsum(weights)
    checks.append(check("deep updraft tops above 9 km, against the climate trace's 'deep convection share' (flowing updraft tops above 9 km)", True, f"classed deep {outcomes['deep']:.4f}; deep with its updraft top above 9 km {deep_tall:.4f} of all cell-steps ({deep_tall / outcomes['deep'] if outcomes['deep'] > 0.0 else 0.0:.4f} of the deep); any flowing updraft top above 9 km {tall:.4f} ({climate_path.name})", note=True))
    return report("convection", checks)


aquaplanet_year_scenario = "weather_aquaplanet_year_probe"
trade_band_deg = (5.0, 17.0)
trade_window_days = (60.0, 365.0)
trade_top_sigma = 0.6
trade_low_cloud_limit = 0.5
cloud_rate_suffix = "_condensate_1_s"


def cloud_processes_of(row: dict) -> list[str]:
    return [name.removesuffix(cloud_rate_suffix) for name in row if name.endswith(cloud_rate_suffix)]


jump_columns = ("clipped_overcast_share", "warmed_clear_share")


def jump_text(mean: dict[str, float]) -> str:
    return (f"share of cell-steps the clip raised the fraction by at least 0.5 {mean['clipped_overcast_share']:.4f}, "
            f"share warming cleared it by at least 0.5 {mean['warmed_clear_share']:.4f}")
matched_sea_k = 1.0
per_second_to_g_kg_day = 1000.0 * day_s
air_specific_heat_j_kg_k = 1004.0
dry_air_gas_constant_j_kg_k = 287.04
vapour_gas_constant_j_kg_k = 461.5
sublimation_j_kg = 2.834e6
earth_gravity_m_s2 = 9.80665
reference_surface_hpa = 1000.0
wood_bretherton = {"surface_humidity": 0.8, "espy_m_per_k": 125.0, "fit_offset": 0.14, "fit_slope_per_k": 0.060,
                   "source": "R. Wood and C. S. Bretherton, Journal of Climate 19, 6425-6432, 2006: EIS = LTS - Gamma_m(850 hPa, (T0 + T700) / 2) (z700 - LCL), equations 4 and 5; z700 = R_a T0 / g ln(p0 / 700 hPa), equation 6; the LCL from T0 at RH0 = 0.8; stratus cloud fraction 0.14 + 0.060 EIS across the Klein and Hartmann (1993) regions and seasons, read from atmos.uw.edu/~robwood/papers/eis/eis_final.pdf; the LCL here by Espy's 125 m per K of dew-point depression, which the paper leaves to 'standard procedures'"}


def layer_thickness(sigmas: list[float]) -> list[float]:
    edges = [1.0] + [0.5 * (upper + lower) for lower, upper in zip(sigmas, sigmas[1:])] + [0.0]
    return [lower - upper for lower, upper in zip(edges, edges[1:])]


def weighted_profile(rows: list[dict[str, float]]) -> dict[int, dict[str, float]]:
    held: dict[int, dict[str, float]] = {}
    for row in rows:
        weight = math.cos(math.radians(row["latitude_deg"]))
        layer = held.setdefault(int(row["layer"]), {"weight": 0.0})
        layer["weight"] += weight
        for name, value in row.items():
            if name not in ("time_s", "row", "layer"):
                layer[name] = layer.get(name, 0.0) + weight * value
    return {layer: {name: value / sums["weight"] for name, value in sums.items() if name != "weight"} for layer, sums in sorted(held.items())}


def process_change(mean: dict[str, float], process: str, kind: str) -> float:
    if process == "shallow convection":
        return mean[f"shallow_convection_{kind}_1_s"]
    if process == "deep convection":
        return mean[f"convection_{kind}_1_s"] - mean[f"shallow_convection_{kind}_1_s"]
    return mean[f"{process}_{kind}_1_s"]


def process_warming(mean: dict[str, float], process: str) -> float:
    if process == "shallow convection":
        return mean["shallow_convection_k_d"] / day_s
    if process == "deep convection":
        return (mean["convection_k_d"] - mean["shallow_convection_k_d"]) / day_s
    return mean[f"{process}_k_d"] / day_s


def saturation_slope(mean: dict[str, float]) -> float:
    saturated = mean["specific_humidity"] / mean["saturation_ratio"]
    return vaporisation_j_kg * saturated / (vapour_gas_constant_j_kg_k * mean["temperature_k"] ** 2)


def excess_rate(mean: dict[str, float], process: str) -> float:
    water = sum(process_change(mean, process, kind) for kind in ("vapour", "cloud_water", "cloud_ice"))
    liquid_temperature = process_warming(mean, process) - (vaporisation_j_kg * process_change(mean, process, "cloud_water") + sublimation_j_kg * process_change(mean, process, "cloud_ice")) / air_specific_heat_j_kg_k
    return water - saturation_slope(mean) * liquid_temperature


def potential_temperature(temperature_k: float, sigma: float) -> float:
    return temperature_k * sigma ** (-dry_air_gas_constant_j_kg_k / air_specific_heat_j_kg_k)


def at_sigma(profile: dict[int, dict[str, float]], sigma: float, name: str) -> float:
    layers = sorted(profile.values(), key=lambda mean: -mean["sigma"])
    for lower, upper in zip(layers, layers[1:]):
        if upper["sigma"] <= sigma <= lower["sigma"]:
            share = math.log(lower["sigma"] / sigma) / math.log(lower["sigma"] / upper["sigma"])
            return lower[name] + share * (upper[name] - lower[name])
    raise ValueError(f"no layers bracket sigma {sigma}")


def moist_lapse_k_m(temperature_k: float, pressure_hpa: float) -> float:
    saturated = 0.622 * 6.112 * math.exp(17.67 * (temperature_k - melting_point_k) / (temperature_k - 29.65)) / pressure_hpa
    gained = 1.0 + vaporisation_j_kg * saturated / (dry_air_gas_constant_j_kg_k * temperature_k)
    held = 1.0 + vaporisation_j_kg ** 2 * saturated / (air_specific_heat_j_kg_k * vapour_gas_constant_j_kg_k * temperature_k ** 2)
    return earth_gravity_m_s2 / air_specific_heat_j_kg_k * (1.0 - gained / held)


def stability_of(profile: dict[int, dict[str, float]], sea_k: float) -> dict[str, float]:
    temperature_700 = at_sigma(profile, 0.7, "temperature_k")
    lts = potential_temperature(temperature_700, 0.7) - sea_k
    dew_reach = math.log(wood_bretherton["surface_humidity"]) + 17.67 * (sea_k - melting_point_k) / (sea_k - 29.65)
    dew = melting_point_k + 243.5 * dew_reach / (17.67 - dew_reach)
    condensation_level = wood_bretherton["espy_m_per_k"] * (sea_k - dew)
    height_700 = dry_air_gas_constant_j_kg_k * sea_k / earth_gravity_m_s2 * math.log(1.0 / 0.7)
    eis = lts - moist_lapse_k_m(0.5 * (sea_k + temperature_700), 850.0) * (height_700 - condensation_level)
    return {"lts": lts, "eis": eis, "condensation_level": condensation_level, "height_700": height_700, "stratus": wood_bretherton["fit_offset"] + wood_bretherton["fit_slope_per_k"] * eis}


def band_rows(rows: list[dict[str, float]], hemisphere: float, band: tuple[float, float]) -> list[dict[str, float]]:
    return [row for row in rows if band[0] <= hemisphere * row["latitude_deg"] <= band[1]]


def band_mean(rows: list[dict[str, float]], column: str) -> float:
    weights = [math.cos(math.radians(row["latitude_deg"])) for row in rows]
    return math.fsum(weight * row[column] for weight, row in zip(weights, rows)) / math.fsum(weights)


def cloud_budget_checks(label: str, heating: list[dict[str, float]], climate: list[dict[str, float]], convection: list[dict[str, float]], top_sigma: float, judge: bool) -> tuple[list[check], float]:
    checks: list[check] = []
    profile = weighted_profile(heating)
    sea_k = band_mean(climate, "sea_temperature_k")
    low = band_mean(climate, "low_cloud_cover")
    latitudes = sorted({round(row["latitude_deg"], 2) for row in climate})
    summary = (f"{len(latitudes)} rows at {', '.join(f'{latitude:g}' for latitude in latitudes)} deg; sea {sea_k:.2f} K, low cloud {low:.3f}, middle {band_mean(climate, 'middle_cloud_cover'):.3f}, "
               f"high {band_mean(climate, 'high_cloud_cover'):.3f}, planetary albedo {band_mean(climate, 'sunlight_out_w_m2') / band_mean(climate, 'sunlight_in_w_m2'):.3f}, "
               f"rain {band_mean(climate, 'precipitation_mm_day'):.2f} mm/day ({band_mean(climate, 'convective_precipitation_mm_day'):.2f} convective), evaporation {band_mean(climate, 'evaporation_mm_day'):.2f}")
    if judge:
        checks.append(check(f"{label}: mean low cloud at most {trade_low_cloud_limit:g}", low <= trade_low_cloud_limit, summary))
    else:
        checks.append(check(f"{label}", True, summary, note=True))

    shares = {name: band_mean(convection, name) for name in ("no_base", "no_buoyancy", "shallow", "shallow_flowing", "deep", "deep_flowing")}
    checks.append(check(f"{label}: convection decisions", True, ", ".join(f"{name.replace('_', ' ')} {value:.3f}" for name, value in shares.items())
                        + f"; mean cloud base {band_mean(convection, 'cloud_base_m'):.0f} m, shallow updraft top {band_mean([row for row in convection if row['shallow'] > 0.0] or convection, 'shallow_updraft_top_m'):.0f} m", note=True))

    low_layers = {layer: mean for layer, mean in profile.items() if mean["sigma"] >= top_sigma}
    deck = max(low_layers, key=lambda layer: low_layers[layer]["cloud_fraction"])
    above = profile.get(deck + 1)
    stability = stability_of(profile, sea_k)
    theta_step = potential_temperature(above["temperature_k"], above["sigma"]) - potential_temperature(profile[deck]["temperature_k"], profile[deck]["sigma"]) if above else math.nan
    checks.append(check(
        f"{label}: deck and stability",
        True,
        f"cloudiest layer below sigma {top_sigma:g} is layer {deck} (sigma {profile[deck]['sigma']:.3f}), fraction {profile[deck]['cloud_fraction']:.3f}; potential temperature step to the layer above {theta_step:+.2f} K; "
        f"LTS {stability['lts']:.2f} K, EIS {stability['eis']:.2f} K (Wood and Bretherton 2006, with T0 the sea temperature and a {reference_surface_hpa:g} hPa surface; LCL {stability['condensation_level']:.0f} m, z700 {stability['height_700']:.0f} m); "
        f"their stratus fit 0.14 + 0.060 EIS gives {max(stability['stratus'], 0.0):.3f}, against the band's low cloud {low:.3f}",
        note=True,
    ))

    processes = ("sunlight", "longwave", "mixing", "shallow convection", "deep convection", "clouds", "fall", "dynamics")
    for layer, mean in low_layers.items():
        condensate = (mean["cloud_water"] + mean["cloud_ice"]) * 1000.0
        budget = "; ".join(
            f"{process} water {sum(process_change(mean, process, kind) for kind in ('vapour', 'cloud_water', 'cloud_ice')) * per_second_to_g_kg_day:+.3f}, "
            f"condensate {(process_change(mean, process, 'cloud_water') + process_change(mean, process, 'cloud_ice')) * per_second_to_g_kg_day:+.3f}, "
            f"fraction {process_change(mean, process, 'cloud_fraction') * day_s:+.3f}, "
            f"excess {excess_rate(mean, process) * per_second_to_g_kg_day:+.3f}"
            for process in processes
        )
        cloud_split = "; ".join(
            f"{process} {mean[f'{process}_condensate_1_s'] * per_second_to_g_kg_day:+.3f} g/kg/day, fraction {mean[f'{process}_fraction_1_s'] * day_s:+.3f}/day"
            for process in cloud_processes_of(mean)
        )
        checks.append(check(
            f"{label}: layer {layer} (sigma {mean['sigma']:.3f})",
            True,
            f"{mean['temperature_k']:.2f} K, cloud fraction {mean['cloud_fraction']:.3f}, condensate {condensate:.4f} g/kg, saturation {mean['saturation_ratio']:.3f}, total water {mean['total_water_ratio']:.3f}, "
            f"omega {mean['omega_pa_s'] * day_s / 100.0:+.1f} hPa/day; formed as precipitation: layer cloud {mean['stratiform_formed_1_s'] * per_second_to_g_kg_day:.3f}, convective {mean['convective_formed_1_s'] * per_second_to_g_kg_day:.3f} g/kg/day; "
            f"by process (g/kg/day, fraction per day, saturation excess in g/kg/day): {budget}"
            + (f"; inside the cloud stage: {cloud_split}" if cloud_split else "")
            + (f"; {jump_text(mean)}" if jump_columns[0] in mean else ""),
            note=True,
        ))

    thickness = dict(zip(sorted(profile), layer_thickness([profile[layer]["sigma"] for layer in sorted(profile)])))
    formed = math.fsum(thickness[layer] * (mean["stratiform_formed_1_s"] + mean["convective_formed_1_s"]) for layer, mean in profile.items())
    evaporated = math.fsum(thickness[layer] * mean["fall_vapour_1_s"] for layer, mean in profile.items())
    below_deck = math.fsum(thickness[layer] * profile[layer]["fall_vapour_1_s"] for layer in profile if layer <= deck)
    checks.append(check(
        f"{label}: precipitation formed and evaporated as it falls",
        True,
        f"column formation {formed * per_second_to_g_kg_day:.4f} and evaporation in falling {evaporated * per_second_to_g_kg_day:.4f} g/kg/day by sigma thickness ({evaporated / formed if formed > 0.0 else 0.0:.3f} of what forms), {below_deck / formed if formed > 0.0 else 0.0:.3f} of it at or below the deck layer",
        note=True,
    ))
    return checks, sea_k


def ape_rows_at(heating: list[dict[str, float]], climate: list[dict[str, float]], sea_k: float) -> tuple[list[dict[str, float]], list[dict[str, float]]]:
    by_row: dict[float, list[float]] = {}
    for row in climate:
        by_row.setdefault(row["row"], []).append(row["sea_temperature_k"])
    matched = {row for row, seas in by_row.items() if abs(math.fsum(seas) / len(seas) - sea_k) <= matched_sea_k}
    return [row for row in heating if row["row"] in matched], [row for row in climate if row["row"] in matched]


def check_cloud(args: argparse.Namespace) -> int:
    heating_path = args.trace or latest_trace(args.scenario, "heating")
    begin_s, end_s = args.window[0] * day_s, args.window[1] * day_s
    in_span = lambda rows: [row for row in rows if begin_s < row["time_s"] <= end_s]
    heating = in_span(read_numeric_trace(heating_path))
    climate = in_span(read_numeric_trace(trace_beside(heating_path, "climate")))
    convection = in_span(read_numeric_trace(trace_beside(heating_path, "convection")))
    checks: list[check] = [check("the window", True, f"days {args.window[0]:g} to {args.window[1]:g}, {len({row['time_s'] for row in climate})} daily rows ({heating_path.name})", note=True)]
    checks.append(check("every heating row is finite", all(math.isfinite(value) for row in heating for value in row.values()), f"{len(heating)} rows"))

    against = None
    if args.against:
        against_path = args.against if args.against.suffix == ".csv" else latest_trace(str(args.against), "heating")
        against_heating = last_days(read_numeric_trace(against_path), args.against_days)
        against = (against_path, against_heating, last_days(read_numeric_trace(trace_beside(against_path, "climate")), args.against_days), last_days(read_numeric_trace(trace_beside(against_path, "convection")), args.against_days))

    band = (args.band[0], args.band[1])
    for hemisphere, name in ((1.0, "north"), (-1.0, "south")):
        label = f"{name} {band[0]:g}-{band[1]:g} deg"
        found, sea_k = cloud_budget_checks(label, band_rows(heating, hemisphere, band), band_rows(climate, hemisphere, band), band_rows(convection, hemisphere, band), args.top_sigma, True)
        checks.extend(found)
        if against is None:
            continue
        against_path, against_heating, against_climate, against_convection = against
        matched_heating, matched_climate = ape_rows_at(against_heating, against_climate, sea_k)
        if not matched_climate:
            checks.append(check(f"{label}: {against_path.name} at a sea within {matched_sea_k:g} K of {sea_k:.2f} K", True, "no row matches", note=True))
            continue
        matched_rows = {row["row"] for row in matched_climate}
        found, _ = cloud_budget_checks(f"{label}, {against_path.name} at a matched sea", matched_heating, matched_climate, [row for row in against_convection if row["row"] in matched_rows], args.top_sigma, False)
        checks.extend(found)
    return report("cloud", checks)


cell_sources = ("carried", "sunlight", "longwave", "mixing", "convection")
cell_clear_fraction = 0.05


def cell_excess(row: dict[str, float], source: str) -> float:
    water = row[f"{source}_vapour"] + row[f"{source}_cloud_water"] + row[f"{source}_cloud_ice"]
    liquid_temperature = row[f"{source}_temperature_k"] - (vaporisation_j_kg * row[f"{source}_cloud_water"] + sublimation_j_kg * row[f"{source}_cloud_ice"]) / air_specific_heat_j_kg_k
    return water - row["saturation_slope_1_k"] * liquid_temperature


def cell_limit_excess(row: dict[str, float]) -> float:
    area = row["opening_cloud_fraction"]
    held = row["saturation"] * (area + (1.0 - area) * row["clear_limit"])
    return row["opening_vapour"] - held


def cell_state(fraction: float) -> str | None:
    if fraction >= overcast_cover:
        return "overcast"
    if fraction <= cell_clear_fraction:
        return "clear"
    return None


def check_cloud_cell(args: argparse.Namespace) -> int:
    path = args.trace or latest_trace(args.scenario, "cloudcell")
    rows = read_numeric_trace(path)
    if args.window:
        rows = [row for row in rows if args.window[0] * day_s <= row["time_s"] < args.window[1] * day_s]
    checks: list[check] = []
    if not rows:
        checks.append(check("the cloud cell trace has rows", False, f"none in {path.name}" + (f" between days {args.window[0]:g} and {args.window[1]:g}" if args.window else "")))
        return report("cloudcell", checks)
    first = rows[0]
    steps = sorted({row["time_s"] for row in rows})
    checks.append(check("the trace", True, f"{path.name}: row {first['row']:.0f} column at {first['longitude_deg']:.2f} deg, latitude {first['latitude_deg']:.3f} deg, {len(steps)} steps from {steps[0] / day_s:.3f} d to {steps[-1] / day_s:.3f} d", note=True))
    checks.append(check("every cloud cell row is finite", all(math.isfinite(value) for row in rows for value in row.values()), f"{len(rows)} rows"))

    by_layer: dict[int, list[dict[str, float]]] = {}
    for row in rows:
        by_layer.setdefault(int(row["layer"]), []).append(row)
    for layer, series in sorted(by_layer.items()):
        series.sort(key=lambda row: row["time_s"])
        count = len(series)
        states = [cell_state(row["closing_cloud_fraction"]) for row in series]
        switches = 0
        held = None
        for state in states:
            if state is None:
                continue
            if held is not None and state != held:
                switches += 1
            held = state
        warming = [row for row in series if row["forcing_warming_k"] > 0.0]
        cooling = [row for row in series if row["forcing_warming_k"] <= 0.0]
        clipped = [row for row in series if row["clipped_fraction"] > 0.0]
        sums = {name: math.fsum(row[f"{name}_fraction"] for row in series) for name in cloud_cell_processes(first)}
        supplied = {source: math.fsum(cell_excess(row, source) for row in clipped) for source in cell_sources}
        whole = math.fsum(abs(value) for value in supplied.values())
        supply = ", ".join(f"{source} {value * 1000.0:+.4f} g/kg ({value / whole if whole > 0.0 else 0.0:+.3f})" for source, value in supplied.items())
        opening_excess = math.fsum(cell_limit_excess(row) for row in clipped) / len(clipped) if clipped else 0.0
        checks.append(check(
            f"layer {layer} (sigma {series[0]['sigma']:.3f})",
            True,
            f"{count} steps; closing fraction mean {math.fsum(row['closing_cloud_fraction'] for row in series) / count:.3f}, condensate mean {math.fsum(row['closing_cloud_water'] + row['closing_cloud_ice'] for row in series) / count * 1000.0:.4f} g/kg; "
            f"overcast (at least {overcast_cover:g}) {states.count('overcast') / count:.3f}, clear (at most {cell_clear_fraction:g}) {states.count('clear') / count:.3f}, switches between them {switches}; "
            f"forcing warming in {len(warming)} steps, cooling or none in {len(cooling)}; "
            f"fraction added by the clip {math.fsum(row['clipped_fraction'] for row in warming):.3f} under warming and {math.fsum(row['clipped_fraction'] for row in cooling):.3f} under cooling, in {len(clipped)} steps "
            f"({sum(1 for row in clipped if row['clipped_fraction'] >= 0.5)} by at least 0.5); "
            f"fraction moved by each process over the window: " + ", ".join(f"{name} {value:+.3f}" for name, value in sums.items())
            + (f"; in the steps the clip added area, the grid mean opened {opening_excess * 1000.0:+.4f} g/kg above the clip's limit on average, and the saturation excess each source brought since the last step (water change less the saturation slope times the liquid-water temperature change) summed: {supply}" if clipped else ""),
            note=True,
        ))
    return report("cloudcell", checks)


def cloud_cell_processes(row: dict[str, float]) -> list[str]:
    return [name.removesuffix("_condensate") for name in row if name.endswith("_condensate")]


season_scenarios = ("weather_aquaplanet_untilted_year_probe", "weather_ape_tilted_probe")
season_band_deg = (0.0, 12.0)
season_least_contrast = 1e-3
season_columns = ("cloud_cover", "low_cloud_cover", "middle_cloud_cover", "high_cloud_cover", "sea_temperature_k", "precipitation_mm_day", "deep_convection_share",
                  "sea_ice_cover", "sunlight_in_w_m2", "sunlight_out_w_m2", "clear_sunlight_out_w_m2")


def season_trace(given: Path) -> Path:
    return given if given.suffix == ".csv" else latest_trace(str(given), "climate")


def first_days(rows: list[dict[str, float]], days: float) -> list[dict[str, float]]:
    start = min(row["time_s"] for row in rows) - min(row["span_s"] for row in rows)
    return [row for row in rows if row["time_s"] <= start + days * day_s]


def season_means(rows: list[dict[str, float]]) -> dict[str, float]:
    mean = {column: band_mean(rows, column) for column in season_columns}
    mean["albedo"] = mean["sunlight_out_w_m2"] / mean["sunlight_in_w_m2"]
    mean["shortwave_cloud_effect_w_m2"] = mean["clear_sunlight_out_w_m2"] - mean["sunlight_out_w_m2"]
    return mean


def blend_means(means: list[dict[str, float]]) -> dict[str, float]:
    return {column: math.fsum(mean[column] for mean in means) / len(means) for column in means[0]}


def season_split(rows: list[dict[str, float]], band: tuple[float, float]) -> tuple[dict[str, dict[str, float]], int]:
    by_day: dict[float, list[dict[str, float]]] = {}
    for row in rows:
        by_day.setdefault(row["time_s"], []).append(row)
    winter: list[dict[str, float]] = []
    summer: list[dict[str, float]] = []
    even_days = 0
    for day_rows in by_day.values():
        north = season_means(band_rows(day_rows, 1.0, band))
        south = season_means(band_rows(day_rows, -1.0, band))
        if math.isclose(north["sunlight_in_w_m2"], south["sunlight_in_w_m2"], rel_tol=season_least_contrast):
            even = blend_means([north, south])
            winter.append(even)
            summer.append(even)
            even_days += 1
        elif north["sunlight_in_w_m2"] < south["sunlight_in_w_m2"]:
            winter.append(north)
            summer.append(south)
        else:
            winter.append(south)
            summer.append(north)
    whole = [row for row in rows if abs(row["latitude_deg"]) <= band[1]]
    return {"tropics": season_means(whole), "winter": blend_means(winter), "summer": blend_means(summer)}, even_days


def global_top_net(rows: list[dict[str, float]]) -> float:
    return band_mean(rows, "sunlight_in_w_m2") - band_mean(rows, "sunlight_out_w_m2") - band_mean(rows, "longwave_out_w_m2")


def season_text(mean: dict[str, float]) -> str:
    return (f"cloud {mean['cloud_cover']:.3f} (low {mean['low_cloud_cover']:.3f}, middle {mean['middle_cloud_cover']:.3f}, high {mean['high_cloud_cover']:.3f}), "
            f"albedo {mean['albedo']:.3f}, shortwave cloud effect {mean['shortwave_cloud_effect_w_m2']:+.1f} W/m^2, sea {mean['sea_temperature_k']:.2f} K, "
            f"rain {mean['precipitation_mm_day']:.2f} mm/day, deep share {mean['deep_convection_share']:.3f}, sea ice {mean['sea_ice_cover']:.3f}")


def season_checks(label: str, rows: list[dict[str, float]], band: tuple[float, float]) -> tuple[list[check], dict[str, dict[str, float]]]:
    split, even_days = season_split(rows, band)
    days = len({row["time_s"] for row in rows})
    checks = [check(f"{label}: global top of the atmosphere", True, f"{global_top_net(rows):+.2f} W/m^2 over {days} days, from {min(row['time_s'] for row in rows) / day_s:.2f} d to {max(row['time_s'] for row in rows) / day_s:.2f} d", note=True)]
    checks.append(check(f"{label}: days with no winter hemisphere", True, f"{even_days} of {days} days, whose two {band[0]:g}-{band[1]:g} deg bands receive sunlight within {season_least_contrast:g} of each other, count half in winter and half in summer", note=True))
    for part, mean in split.items():
        reach = f"{band[1]:g} S to {band[1]:g} N" if part == "tropics" else f"the {part} hemisphere's {band[0]:g}-{band[1]:g} deg"
        checks.append(check(f"{label}: {reach}", True, season_text(mean), note=True))
    return checks, split


def season_jumps(label: str, climate_path: Path, year: float, band: tuple[float, float]) -> list[check]:
    heating_path = trace_beside(climate_path, "heating")
    if not heating_path.exists():
        return []
    rows = [row for row in last_days(read_numeric_trace(heating_path), year) if abs(row["latitude_deg"]) <= band[1] and row["sigma"] >= trade_top_sigma]
    if not rows or jump_columns[0] not in rows[0]:
        return []
    profile = weighted_profile(rows)
    detail = "; ".join(f"layer {layer} (sigma {mean['sigma']:.3f}) {mean['clipped_overcast_share']:.4f} and {mean['warmed_clear_share']:.4f}" for layer, mean in profile.items())
    return [check(f"{label}: {band[1]:g} S to {band[1]:g} N, share of cell-steps in each layer at or below sigma {trade_top_sigma:g} that the clip raised by at least 0.5 of fraction, and that warming cleared by at least 0.5", True, detail, note=True)]


def deck_likeness(given: Path, year: float, band: tuple[float, float], references: tuple[float, float]) -> tuple[list[check], str, bool, str]:
    path = season_trace(given)
    label = f"{path.parent.name}/{path.name}"
    found, split = season_checks(f"{label}, its last {year:g} days", last_days(read_numeric_trace(path), year), band)
    found.extend(season_jumps(label, path, year, band))
    effect = split["tropics"]["shortwave_cloud_effect_w_m2"]
    deck_effect, clear_effect = references
    deck_like = abs(effect - deck_effect) < abs(effect - clear_effect)
    detail = (f"its {band[1]:g} S to {band[1]:g} N shortwave cloud effect {effect:+.1f} W/m^2 is {abs(effect - deck_effect):.1f} from the deck's {deck_effect:+.1f} "
              f"and {abs(effect - clear_effect):.1f} from the clear run's {clear_effect:+.1f}")
    return found, label, deck_like, detail


def check_seasons(args: argparse.Namespace) -> int:
    band = (args.band[0], args.band[1])
    deck_path = season_trace(args.deck)
    clear_path = season_trace(args.clear)
    deck_rows = first_days(read_numeric_trace(deck_path), args.year)
    clear_rows = last_days(read_numeric_trace(clear_path), args.clear_days)
    checks: list[check] = []
    found, deck = season_checks(f"deck, the first {args.year:g} days of {deck_path.parent.name}/{deck_path.name}", deck_rows, band)
    checks.extend(found)
    found, clear = season_checks(f"clear, the last {args.clear_days:g} days of {clear_path.parent.name}/{clear_path.name}", clear_rows, band)
    checks.extend(found)

    references = (deck["tropics"]["shortwave_cloud_effect_w_m2"], clear["tropics"]["shortwave_cloud_effect_w_m2"])
    found, label, deck_like, detail = deck_likeness(args.control, args.year, band, references)
    checks.extend(found)
    checks.append(check(f"{label}: the control, the deck's planet from the bake's start, reproduces the deck", deck_like, detail))

    reproducing: list[str] = []
    for given in args.runs:
        found, label, deck_like, detail = deck_likeness(given, args.year, band, references)
        checks.extend(found)
        if deck_like:
            reproducing.append(label)
        checks.append(check(f"{label}: reproduces the deck", True, f"{'yes' if deck_like else 'no'}: {detail}", note=True))
    checks.append(check(
        "the runs separate the deck: exactly one of them reproduces it",
        len(reproducing) == 1,
        f"{len(reproducing)} of {len(args.runs)} reproduce it" + (f": {', '.join(reproducing)}" if reproducing else ""),
    ))
    return report("seasons", checks)


@dataclass
class planet_change:
    section: str
    key: str
    factor: float | None = None
    value: float | None = None
    whole_orbit: bool = False


@dataclass
class experiment_planet:
    name: str
    stem: str
    base: str
    changes: tuple[planet_change, ...]
    judged_by_run: bool = False


experiment_control_stem = "aquaplanet"
experiment_planets = (
    experiment_planet("untilted", "aquaplanet_untilted", experiment_control_stem, (planet_change("Spin", "tilt", value=0.0),)),
    experiment_planet("quarter", "aquaplanet_quarter_spin", experiment_control_stem, (planet_change("Spin", "rotation_period", factor=4.0),)),
    experiment_planet("weak-greenhouse", "aquaplanet_weak_greenhouse", experiment_control_stem, (planet_change("Atmosphere", "greenhouse", factor=0.8),)),
    experiment_planet("strong-greenhouse", "aquaplanet_strong_greenhouse", experiment_control_stem, (planet_change("Atmosphere", "greenhouse", factor=1.2),)),
    experiment_planet("near", "aquaplanet_near", experiment_control_stem, (planet_change("Orbit", "semi_major_axis", factor=0.98),)),
    experiment_planet("far", "aquaplanet_far", experiment_control_stem, (planet_change("Orbit", "semi_major_axis", factor=1.02),)),
    experiment_planet("locked", "aquaplanet_locked", "aquaplanet_untilted", (planet_change("Spin", "rotation_period", whole_orbit=True),), judged_by_run=True),
    experiment_planet("land", "aquaplanet_land", experiment_control_stem, (
        planet_change("Land", "centre_latitude", value=0.0),
        planet_change("Land", "centre_longitude", value=0.0),
        planet_change("Land", "radius", value=math.radians(20.0)),
    )),
    experiment_planet("land-thin", "aquaplanet_land_thin", "aquaplanet_land", (planet_change("Atmosphere", "mass", factor=0.1),)),
)
experiment_quarter_scenario = "weather_aquaplanet_quarter_spin_climate_probe"
experiment_locked_runs = "climate_run/aquaplanet_locked"
locked_years = 10
locked_reach_deg = 30.0
locked_day_night_k = 20.0
locked_day_share = 0.5
whole_map_slack_s = 3600.0
thin_range_ratio = 2.0
untilted_ice_cover = 0.5
planets_dir = REPO_ROOT / "Sandbox" / "Assets" / "Planets"
experiment_factor_tolerance = 1e-9
year_end_tolerance_s = 1.0
year_parts = 12
season_parts = 3
untilted_range_k = 1.0
season_reach_deg = 30.0
cell_sigma = 0.5
cell_search_deg = 40.0
cell_shift_deg = 10.0
contrast_equator_deg = 10.0
contrast_pole_deg = 80.0
contrast_fall = 0.25


@dataclass
class settled_bake:
    label: str
    year_s: float
    start_s: float
    climate: list[dict[str, float]]
    balances: list[tuple[float, float]]
    path: Path


def bake_year_ends(budgets: list[dict[str, float]], year_s: float) -> list[float]:
    ends: list[float] = []
    for time_s in sorted({row["time_s"] for row in budgets}):
        if time_s >= (len(ends) + 1) * year_s - year_end_tolerance_s:
            ends.append(time_s)
    return ends


def between(rows: list[dict[str, float]], begin_s: float, end_s: float) -> list[dict[str, float]]:
    return [row for row in rows if begin_s < row["time_s"] <= end_s]


def load_settled_bake(stem: str, given: Path | None, log: Path | None) -> settled_bake | str:
    try:
        path = given or latest_trace(f"climate_bake/{stem}", "climate")
        year_s = read_bake_year_s(log or run_log_of(path))
    except (FileNotFoundError, ValueError) as missing:
        return str(missing)
    budgets = read_numeric_trace(trace_beside(path, "budget"))
    ends = bake_year_ends(budgets, year_s)
    label = f"{path.parent.name}/{path.name}"
    if not ends:
        return f"{label} has no whole planet year of {year_s / day_s:.2f} days yet"
    begins = [0.0, *ends[:-1]]
    balances = [(span_weighted(between(budgets, begin, end), "top_net_w_m2"), span_weighted(between(budgets, begin, end), "ground_storage_w_m2")) for begin, end in zip(begins, ends)]
    return settled_bake(label, year_s, begins[-1], between(read_numeric_trace(path), begins[-1], ends[-1]), balances, path)


def year_part_of(row: dict[str, float], bake: settled_bake) -> int:
    middle = row["time_s"] - row["span_s"] / 2.0
    return min(int((middle - bake.start_s) / (bake.year_s / year_parts)), year_parts - 1)


def cos_span_mean(rows: list[dict[str, float]], column: str) -> float:
    weights = [math.cos(math.radians(row["latitude_deg"])) * row["span_s"] for row in rows]
    return math.fsum(weight * row[column] for weight, row in zip(weights, rows)) / math.fsum(weights)


def rain_centroid(rows: list[dict[str, float]]) -> float:
    picked = [row for row in rows if abs(row["latitude_deg"]) <= season_reach_deg]
    weights = [math.cos(math.radians(row["latitude_deg"])) * row["span_s"] * row["precipitation_mm_day"] for row in picked]
    return math.fsum(weight * row["latitude_deg"] for weight, row in zip(weights, picked)) / math.fsum(weights)


def sun_centroid(rows: list[dict[str, float]]) -> float:
    weights = [math.cos(math.radians(row["latitude_deg"])) * row["sunlight_in_w_m2"] for row in rows]
    return math.fsum(weight * row["latitude_deg"] for weight, row in zip(weights, rows)) / math.fsum(weights)


def parts_text(parts: list[int]) -> str:
    return "-".join(str(part + 1) for part in parts)


def wrapped_parts(first: int) -> list[int]:
    return [(first + offset) % year_parts for offset in range(season_parts)]


def orbital_period_s(planet: dict[str, dict[str, str]]) -> float:
    axis = quantity(planet["Orbit"]["semi_major_axis"])
    masses = quantity(planet["Star"]["mass"]) + quantity(planet["Planet"]["mass"]) + (quantity(planet["Companion"]["mass"]) if "Companion" in planet else 0.0)
    return 2.0 * math.pi * math.sqrt(axis ** 3 / (gravitational_constant * masses))


def change_holds(change: planet_change, base: dict[str, dict[str, str]], changed: dict[str, dict[str, str]]) -> tuple[bool, str]:
    now_text = changed[change.section][change.key]
    now = quantity(now_text)
    was_text = base.get(change.section, {}).get(change.key)
    if change.whole_orbit:
        period = orbital_period_s(changed)
        return math.isclose(now, period, rel_tol=experiment_factor_tolerance), f"[{change.section}] {change.key} {now_text} against the orbital period {period:.6f} s"
    if change.factor is not None:
        was = quantity(was_text)
        return math.isclose(now, was * change.factor, rel_tol=experiment_factor_tolerance), f"[{change.section}] {change.key} {now_text} against {was_text}, a factor of {now / was:.12g} where the experiment sets {change.factor:g}"
    return math.isclose(now, change.value, rel_tol=experiment_factor_tolerance, abs_tol=experiment_factor_tolerance), f"[{change.section}] {change.key} {now_text} against {was_text or 'nothing'}, where the experiment sets {change.value:g}"


def describes_one_change(planet: experiment_planet) -> check:
    base = read_planet(planets_dir / f"{planet.base}.planet")
    changed = read_planet(planets_dir / f"{planet.stem}.planet")
    keys = {(section, key) for sections in (base, changed) for section, values in sections.items() if section != "Sources" for key in values}
    differing = sorted((section, key) for section, key in keys if base.get(section, {}).get(key) != changed.get(section, {}).get(key))
    expected = sorted((change.section, change.key) for change in planet.changes)
    name = f"{planet.stem}.planet differs from {planet.base}.planet only in " + ", ".join(f"[{section}] {key}" for section, key in expected)
    if differing != expected:
        return check(name, False, "differing values: " + (", ".join(f"[{section}] {key}" for section, key in differing) or "none"))
    held = [change_holds(change, base, changed) for change in planet.changes]
    return check(name, all(passed for passed, _ in held), "; ".join(detail for _, detail in held))


def bake_checks(name: str, bake: settled_bake) -> list[check]:
    last = bake.balances[-settled_years:]
    return [
        check(
            f"{name}: settled as the bake judges it, the last {settled_years} whole planet years each within {settled_imbalance_w_m2:g} W/m^2 at the top and into the sea",
            len(last) == settled_years and all(abs(top) <= settled_imbalance_w_m2 and abs(ground) <= settled_imbalance_w_m2 for top, ground in last),
            f"{bake.label}, a planet year of {bake.year_s / day_s:.2f} days; " + "; ".join(f"year {index + 1}: top {top:+.3f}, into the sea {ground:+.3f} W/m^2" for index, (top, ground) in enumerate(bake.balances)),
        ),
        check(f"{name}: the judged year", True, f"planet year {len(bake.balances)}, from {bake.start_s / day_s:.2f} d, {len({row['time_s'] for row in bake.climate})} daily intervals; global mean surface {area_weighted(zonal_annual_mean(bake.climate, 'skin_temperature_k')):.3f} K", note=True),
    ]


def untilted_checks(bake: settled_bake) -> list[check]:
    ranges = []
    for latitude in sorted({row["latitude_deg"] for row in bake.climate}):
        rows = [row for row in bake.climate if row["latitude_deg"] == latitude]
        skin = [span_weighted([row for row in rows if year_part_of(row, bake) == part], "skin_temperature_k") for part in range(year_parts)]
        sea = [span_weighted([row for row in rows if year_part_of(row, bake) == part], "sea_temperature_k") for part in range(year_parts)]
        ranges.append((latitude, max(skin) - min(skin), max(sea) - min(sea), span_weighted(rows, "sea_ice_cover")))
    open_sea = [item for item in ranges if item[3] < untilted_ice_cover]
    worst_open = max(open_sea, key=lambda item: item[1])
    worst = max(ranges, key=lambda item: item[1])
    worst_sea = max(ranges, key=lambda item: item[2])
    return [
        check(
            f"criterion 4, 0 deg tilt, the owner's reading of 2026-12-04: the yearly range of the monthly zonal mean sea (mixed-layer) temperature is under {untilted_range_k:g} K in every row",
            worst_sea[2] < untilted_range_k,
            f"worst {worst_sea[2]:.3f} K at {worst_sea[0]:+.2f} deg; {sum(1 for item in ranges if item[2] >= untilted_range_k)} of {len(ranges)} rows at or over; a month is a twelfth of the planet year",
        ),
        check(
            f"0 deg tilt by the surface skin in open-sea rows (yearly mean sea-ice cover under {untilted_ice_cover:g}), the superseded reading, not judged",
            True,
            f"worst {worst_open[1]:.3f} K at {worst_open[0]:+.2f} deg; {sum(1 for item in open_sea if item[1] >= untilted_range_k)} of {len(open_sea)} open-sea rows at or over",
            note=True,
        ),
        check(
            "0 deg tilt by the surface skin as first written, every row, not judged",
            True,
            f"worst {worst[1]:.3f} K at {worst[0]:+.2f} deg; {sum(1 for item in ranges if item[1] >= untilted_range_k)} of {len(ranges)} rows at or over",
            note=True,
        ),
        check("0 deg tilt: the range by row, surface and sea, with yearly mean sea-ice cover", True, "; ".join(f"{latitude:+.1f} {skin:.2f} K (sea {sea:.2f}, ice {ice:.2f})" for latitude, skin, sea, ice in ranges), note=True),
    ]


def seasonal_shift_checks(bake: settled_bake) -> list[check]:
    by_part = {part: [row for row in bake.climate if year_part_of(row, bake) == part] for part in range(year_parts)}
    by_day: dict[float, list[dict[str, float]]] = {}
    for row in bake.climate:
        by_day.setdefault(row["time_s"], []).append(row)
    centroids = {time_s: sun_centroid(rows) for time_s, rows in by_day.items()}
    solstices = {"northern": max(centroids, key=centroids.get), "southern": min(centroids, key=centroids.get)}
    checks = [check(
        "the year by twelfths: sunlight centroid and rain centroid within 30 deg",
        True,
        "; ".join(f"{part + 1}: sun {sun_centroid(rows):+.1f}, rain {rain_centroid(rows):+.2f}" for part, rows in by_part.items()),
        note=True,
    )]
    for hemisphere, sign in (("northern", 1.0), ("southern", -1.0)):
        solstice_part = year_part_of(by_day[solstices[hemisphere]][0], bake)
        parts = wrapped_parts(solstice_part - 1)
        centroid = rain_centroid([row for part in parts for row in by_part[part]])
        checks.append(check(
            f"23.5 deg tilt, reading (a), not judged: in the {hemisphere} summer of the astronomical solstice season the tropical rain band lies in the {hemisphere} hemisphere ({'holds' if sign * centroid > 0.0 else 'does not hold'})",
            True,
            f"the {hemisphere} solstice, where the sunlight centroid is furthest {'north' if sign > 0 else 'south'} ({centroids[solstices[hemisphere]]:+.2f} deg), ends on day {(solstices[hemisphere] - bake.start_s) / day_s:.2f} of the year in twelfth {solstice_part + 1}; "
            f"twelfths {parts_text(parts)} put the rain centroid within {season_reach_deg:g} deg at {centroid:+.2f} deg",
            note=True,
        ))
        warmth = [cos_span_mean([row for row in by_part[part] if sign * row["latitude_deg"] > 0.0], "skin_temperature_k") for part in range(year_parts)]
        first = max(range(year_parts), key=lambda start: math.fsum(warmth[part] for part in wrapped_parts(start)))
        parts = wrapped_parts(first)
        centroid = rain_centroid([row for part in parts for row in by_part[part]])
        checks.append(check(
            f"criterion 4, 23.5 deg tilt, the owner's reading (b): in the {hemisphere} hemisphere's warmest {season_parts} twelfths the tropical rain band lies in the {hemisphere} hemisphere",
            sign * centroid > 0.0,
            f"twelfths {parts_text(parts)} are the warmest (hemisphere mean surface {math.fsum(warmth[part] for part in parts) / season_parts:.2f} K) and put the rain centroid at {centroid:+.2f} deg",
        ))
    return checks


def mass_stream_above(overturning: list[dict[str, float]]) -> tuple[list[tuple[float, float]], int]:
    sums: dict[tuple[float, int], list[float]] = {}
    for row in overturning:
        if row["sigma"] < cell_sigma:
            held = sums.setdefault((round(row["latitude_deg"], 4), int(row["layer"])), [0.0, 0.0])
            held[0] += row["northward_kg_s"]
            held[1] += 1.0
    stream: dict[float, float] = {}
    for (latitude, _), (total, count) in sums.items():
        stream[latitude] = stream.get(latitude, 0.0) + total / count
    return sorted(stream.items()), len({row["time_s"] for row in overturning})


def cell_edge(stream: list[tuple[float, float]], sign: float) -> tuple[float, float, float, bool]:
    side = sorted((sign * latitude, sign * value) for latitude, value in stream if sign * latitude >= 0.0)
    peak_index = max((index for index, (latitude, _) in enumerate(side) if latitude <= cell_search_deg), key=lambda index: side[index][1])
    for index in range(peak_index + 1, len(side)):
        if side[index][1] <= 0.0:
            (near, before), (far, after) = side[index - 1], side[index]
            return near + (far - near) * before / (before - after), side[peak_index][0], side[peak_index][1], True
    return side[-1][0], side[peak_index][0], side[peak_index][1], False


def equator_to_pole(climate: list[dict[str, float]]) -> float:
    equator = [row for row in climate if abs(row["latitude_deg"]) <= contrast_equator_deg]
    poles = [row for row in climate if abs(row["latitude_deg"]) >= contrast_pole_deg]
    return cos_span_mean(equator, "skin_temperature_k") - cos_span_mean(poles, "skin_temperature_k")


def quarter_rotation_checks(control: settled_bake | str, quarter: settled_bake | str, control_overturning: Path | str, quarter_overturning: Path | str) -> list[check]:
    checks = []
    name = f"criterion 4, a quarter of the rotation rate: the tropical overturning cell's poleward edge, where the mean meridional mass streamfunction above sigma {cell_sigma:g} first reaches zero poleward of its largest value within {cell_search_deg:g} deg, moves at least {cell_shift_deg:g} deg poleward in each hemisphere"
    if isinstance(control_overturning, str) or isinstance(quarter_overturning, str):
        checks.append(check(name, False, "not judged yet: " + "; ".join(text for text in (control_overturning, quarter_overturning) if isinstance(text, str))))
    else:
        found = []
        for label, path in (("control", control_overturning), ("quarter", quarter_overturning)):
            stream, days = mass_stream_above(read_numeric_trace(path))
            edges = {hemisphere: cell_edge(stream, sign) for hemisphere, sign in (("north", 1.0), ("south", -1.0))}
            found.append(edges)
            checks.append(check(
                f"the {label} continuation's streamfunction above sigma {cell_sigma:g}",
                True,
                f"{path.parent.name}/{path.name}, {days} days (the bake writes no overturning, so the edge comes from the continuation's year); "
                + "; ".join(f"{hemisphere}: largest {value / 1e10:.2f}e10 kg/s at {peak:.2f} deg, edge {'at' if crossed else 'reaches the last row edge,'} {edge:.2f} deg" for hemisphere, (edge, peak, value, crossed) in edges.items())
                + "; by edge " + ", ".join(f"{latitude:+.2f} {value / 1e10:+.2f}" for latitude, value in stream),
                note=True,
            ))
        shifts = {hemisphere: found[1][hemisphere][0] - found[0][hemisphere][0] for hemisphere in ("north", "south")}
        checks.append(check(name, all(shift >= cell_shift_deg for shift in shifts.values()), "; ".join(f"{hemisphere}: {found[0][hemisphere][0]:.2f} to {found[1][hemisphere][0]:.2f} deg, {shift:+.2f} deg" for hemisphere, shift in shifts.items())))

    name = f"criterion 4, a quarter of the rotation rate: the equator-to-pole surface temperature difference ({contrast_equator_deg:g} S-{contrast_equator_deg:g} N mean less the mean poleward of {contrast_pole_deg:g} deg) falls by at least {contrast_fall:.0%}"
    if isinstance(control, str) or isinstance(quarter, str):
        checks.append(check(name, False, "not judged yet: " + "; ".join(text for text in (control, quarter) if isinstance(text, str))))
    else:
        was = equator_to_pole(control.climate)
        now = equator_to_pole(quarter.climate)
        checks.append(check(name, 1.0 - now / was >= contrast_fall, f"{was:.2f} K in the control's settled year, {now:.2f} K in the quarter rotation's, a fall of {1.0 - now / was:.1%}"))
    return checks


def series_checks(label: str, members: list[tuple[str, settled_bake | str]], warming: bool) -> list[check]:
    name = f"criterion 4, the {label} series: the settled global mean surface temperature {'rises' if warming else 'falls'} strictly through " + ", ".join(member for member, _ in members)
    missing = [f"{member}: {bake}" for member, bake in members if isinstance(bake, str)]
    if missing:
        return [check(name, False, "not judged yet: " + "; ".join(missing))]
    temperatures = [area_weighted(zonal_annual_mean(bake.climate, "skin_temperature_k")) for _, bake in members]
    steps = [after - before for before, after in zip(temperatures, temperatures[1:])]
    return [check(name, all(step > 0.0 if warming else step < 0.0 for step in steps), ", ".join(f"{member} {temperature:.3f} K" for (member, _), temperature in zip(members, temperatures)))]


def bake_settled(bake: settled_bake) -> bool:
    last = bake.balances[-settled_years:]
    return len(last) == settled_years and all(abs(top) <= settled_imbalance_w_m2 and abs(ground) <= settled_imbalance_w_m2 for top, ground in last)


def map_parts(map_path: Path) -> list[list[dict[str, float]]]:
    groups: dict[float, list[dict[str, float]]] = {}
    for row in read_numeric_trace(map_path):
        groups.setdefault(row["time_s"], []).append(row)
    return [rows for _, rows in sorted(groups.items())]


def joined_map(parts: list[list[dict[str, float]]]) -> list[dict[str, float]]:
    cells: dict[tuple[float, float], list[dict[str, float]]] = {}
    for rows in parts:
        for row in rows:
            cells.setdefault((row["row"], row["column"]), []).append(row)
    joined = []
    for rows in cells.values():
        span = math.fsum(row["span_s"] for row in rows)
        merged = {key: math.fsum(row[key] * row["span_s"] for row in rows) / span for key in rows[0]}
        merged.update(time_s=max(row["time_s"] for row in rows), span_s=span, row=rows[0]["row"], column=rows[0]["column"], land=rows[0]["land"], finite=min(row["finite"] for row in rows))
        joined.append(merged)
    return joined


def whole_maps(map_path: Path, year_s: float) -> list[list[dict[str, float]]]:
    years: dict[int, list[list[dict[str, float]]]] = {}
    for rows in map_parts(map_path):
        years.setdefault(math.ceil((rows[0]["time_s"] - whole_map_slack_s) / year_s), []).append(rows)
    joined = [joined_map(parts) for _, parts in sorted(years.items())]
    return [rows for rows in joined if rows[0]["span_s"] >= year_s - whole_map_slack_s]


def bake_year_map(bake: settled_bake) -> list[dict[str, float]] | str:
    path = trace_beside(bake.path, "map")
    if not path.exists():
        return f"{bake.label} has no map trace beside it; it was baked before the yearly map existed"
    maps = whole_maps(path, bake.year_s)
    return maps[-1] if maps else f"{path.name} holds no whole planet year"


def cos_mean(rows: list[dict[str, float]], column: str) -> float:
    weights = [math.cos(math.radians(row["latitude_deg"])) for row in rows]
    return math.fsum(weight * row[column] for weight, row in zip(weights, rows)) / math.fsum(weights)


def unit_vector(latitude_deg: float, longitude_deg: float) -> tuple[float, float, float]:
    latitude = math.radians(latitude_deg)
    longitude = math.radians(longitude_deg)
    return math.cos(latitude) * math.cos(longitude), math.cos(latitude) * math.sin(longitude), math.sin(latitude)


def substellar_point(year_map: list[dict[str, float]]) -> tuple[float, float]:
    summed = [0.0, 0.0, 0.0]
    for row in year_map:
        weight = row["sunlight_in_w_m2"] * math.cos(math.radians(row["latitude_deg"]))
        for axis, component in enumerate(unit_vector(row["latitude_deg"], row["longitude_deg"])):
            summed[axis] += weight * component
    length = math.sqrt(math.fsum(component * component for component in summed))
    return math.degrees(math.asin(summed[2] / length)), math.degrees(math.atan2(summed[1], summed[0]))


def great_circle_deg(first: tuple[float, float], second: tuple[float, float]) -> float:
    cosine = math.fsum(a * b for a, b in zip(unit_vector(*first), unit_vector(*second)))
    return math.degrees(math.acos(max(-1.0, min(1.0, cosine))))


def locked_checks(run: Path | str) -> list[check]:
    stable = f"criterion 4, one face toward the star: the planet runs {locked_years} planet years from its start, with every row of its climate and map traces finite"
    rain = f"criterion 4, one face toward the star: the cell of largest yearly-mean rain lies within {locked_reach_deg:g} deg of the point under the star"
    contrast = f"criterion 4, one face toward the star: the day side (star up at least {locked_day_share:.0%} of the year) is at least {locked_day_night_k:g} K warmer at the surface than the night side, area-weighted"
    if isinstance(run, str):
        return [check(name, False, f"not judged yet: {run}") for name in (stable, rain, contrast)]

    year_s = orbital_period_s(read_planet(planets_dir / "aquaplanet_locked.planet"))
    traces = [trace_beside(run, "climate"), trace_beside(run, "map")]
    present = [path for path in traces if path.exists()]
    broken = [f"{path.name} row at {row['time_s']:.0f} s" for path in present for row in read_numeric_trace(path) if row["finite"] != 1.0]
    maps = whole_maps(traces[1], year_s) if traces[1].exists() else []
    label = f"{run.parent.name}/{run.name.split('.')[0]}"
    checks = [check(
        stable,
        len(maps) >= locked_years and not broken and len(present) == len(traces),
        f"{label}, a planet year of {year_s / day_s:.2f} days from the planet's orbit; {len(maps)} whole planet years; "
        + (f"{len(broken)} non-finite rows, the first {broken[0]}" if broken else "every row finite")
        + ("" if len(present) == len(traces) else "; missing " + ", ".join(path.name for path in traces if not path.exists())),
    )]
    if not maps:
        return checks + [check(name, False, f"not judged yet: {label} holds no whole planet year") for name in (rain, contrast)]

    judged = maps[-1]
    point = substellar_point(judged)
    wettest = max(judged, key=lambda row: row["precipitation_mm_day"])
    reach = great_circle_deg(point, (wettest["latitude_deg"], wettest["longitude_deg"]))
    day = [row for row in judged if row["star_up"] >= locked_day_share]
    night = [row for row in judged if row["star_up"] < locked_day_share]
    checks.append(check(
        rain,
        reach <= locked_reach_deg,
        f"the run's last whole year, ending at {judged[0]['time_s']:.0f} s: the sunlight-weighted point under the star is at {point[0]:+.2f} deg, {point[1]:+.2f} deg; "
        f"the wettest cell, {wettest['precipitation_mm_day']:.2f} mm a day, is at {wettest['latitude_deg']:+.2f} deg, {wettest['longitude_deg']:+.2f} deg, {reach:.2f} deg from it",
    ))
    if not day or not night:
        checks.append(check(contrast, False, f"{len(day)} day cells and {len(night)} night cells; both sides are needed"))
        return checks
    difference = cos_mean(day, "skin_temperature_k") - cos_mean(night, "skin_temperature_k")
    checks.append(check(
        contrast,
        difference >= locked_day_night_k,
        f"day side {cos_mean(day, 'skin_temperature_k'):.2f} K over {len(day)} cells, night side {cos_mean(night, 'skin_temperature_k'):.2f} K over {len(night)} cells, {difference:+.2f} K",
    ))
    return checks


def pressure_checks(thick: settled_bake | str, thin: settled_bake | str) -> list[check]:
    name = f"criterion 4, 0.1 bar, the owner's reading: the land patch's area-weighted mean daily range of skin temperature over the settled year at 0.1 bar is at least {thin_range_ratio:g} times that at 1 bar"
    ranges = []
    for label, bake in (("1 bar", thick), ("0.1 bar", thin)):
        if isinstance(bake, str):
            return [check(name, False, f"not judged yet: {label}: {bake}")]
        if not bake_settled(bake):
            return [check(name, False, f"not judged yet: the {label} bake {bake.label} has not settled")]
        year_map = bake_year_map(bake)
        if isinstance(year_map, str):
            return [check(name, False, f"not judged yet: {label}: {year_map}")]
        patch = [row for row in year_map if row["land"] == 1.0]
        if not patch:
            return [check(name, False, f"the {label} map {bake.label} has no land cell")]
        ranges.append((label, cos_mean(patch, "daily_skin_range_k"), cos_mean(patch, "skin_temperature_k"), len(patch)))
    (_, thick_range, _, _), (_, thin_range, _, _) = ranges
    return [check(
        name,
        thin_range >= thin_range_ratio * thick_range,
        "; ".join(f"{label}: {daily:.3f} K a day over {cells} land cells at a mean skin of {skin:.2f} K" for label, daily, skin, cells in ranges) + f"; a ratio of {thin_range / thick_range:.3f}",
    )]


def latest_or_reason(scenario: str, kind: str) -> Path | str:
    try:
        return latest_trace(scenario, kind)
    except FileNotFoundError as missing:
        return str(missing)


def check_experiments(args: argparse.Namespace) -> int:
    logs = dict(entry.split("=", 1) for entry in args.log)
    checks: list[check] = [describes_one_change(planet) for planet in experiment_planets]
    bakes: dict[str, settled_bake | str] = {"control": load_settled_bake(experiment_control_stem, args.control, Path(logs["control"]) if "control" in logs else None)}
    for planet in (planet for planet in experiment_planets if not planet.judged_by_run):
        bakes[planet.name] = load_settled_bake(planet.stem, getattr(args, planet.name.replace("-", "_")), Path(logs[planet.name]) if planet.name in logs else None)
    for name, bake in bakes.items():
        if isinstance(bake, str):
            checks.append(check(f"{name}: settled as the bake judges it", False, f"not judged yet: {bake}"))
        else:
            checks.extend(bake_checks(name, bake))

    untilted = bakes["untilted"]
    checks.extend(untilted_checks(untilted) if not isinstance(untilted, str) else [check("criterion 4, 0 deg tilt: the yearly range of the monthly zonal mean sea temperature is under 1 K in every row", False, f"not judged yet: {untilted}")])
    control = bakes["control"]
    checks.extend(seasonal_shift_checks(control) if not isinstance(control, str) else [check("criterion 4, 23.5 deg tilt: the tropical rain band moves into the summer hemisphere", False, f"not judged yet: {control}")])
    checks.extend(quarter_rotation_checks(
        control,
        bakes["quarter"],
        args.control_overturning or latest_or_reason(aquaplanet_climate_scenario, "overturning"),
        args.quarter_overturning or latest_or_reason(experiment_quarter_scenario, "overturning"),
    ))
    checks.extend(series_checks("greenhouse", [("greenhouse 0.8", bakes["weak-greenhouse"]), ("greenhouse 1", control), ("greenhouse 1.2", bakes["strong-greenhouse"])], True))
    checks.extend(series_checks("distance", [("0.98 of the orbit", bakes["near"]), ("the orbit", control), ("1.02 of the orbit", bakes["far"])], False))
    checks.extend(locked_checks(args.locked_run or latest_or_reason(experiment_locked_runs, "map")))
    checks.extend(pressure_checks(bakes["land"], bakes["land-thin"]))
    return report("experiments", checks)


surface_layer_columns = ("open_water", "height_m", "east_m_s", "north_m_s", "resolved_m_s", "speed_m_s", "calm", "unstable", "bulk_richardson",
                         "momentum_roughness_m", "heat_roughness_m", "moisture_roughness_m", "momentum_coefficient", "heat_coefficient", "moisture_coefficient",
                         "neutral_momentum_10m", "neutral_heat_10m", "neutral_moisture_10m", "heat_velocity_m_s", "moisture_velocity_m_s",
                         "static_gap_k", "humidity_gap", "screen_gap_k", "sensible_w_m2", "latent_w_m2")
vaporisation_j_kg = 2.501e6
von_karman = 0.4
ifs_sea_surface = {"smooth_momentum": 0.11, "smooth_moisture": 0.62, "charnock": 0.018, "viscosity_m2_s": 1.5e-5, "gravity_m_s2": 9.80665,
                   "source": "ECMWF, IFS Documentation Cy33r1, Part IV, 2009, section 3.2.4, equation 3.26"}


def ifs_neutral_sea_coefficients(wind_10m: float) -> tuple[float, float]:
    reference = ifs_sea_surface
    friction = 0.035 * max(wind_10m, 0.1)
    for _ in range(30):
        momentum = reference["smooth_momentum"] * reference["viscosity_m2_s"] / friction + reference["charnock"] * friction * friction / reference["gravity_m_s2"]
        friction = von_karman * wind_10m / math.log((10.0 + momentum) / momentum)
    moisture = reference["smooth_moisture"] * reference["viscosity_m2_s"] / friction
    drag = (von_karman / math.log((10.0 + momentum) / momentum)) ** 2
    exchange = von_karman * von_karman / (math.log((10.0 + momentum) / momentum) * math.log((10.0 + momentum) / moisture))
    return drag, exchange


def surface_means(rows: list[dict[str, float]]) -> dict[str, float]:
    weights = [math.cos(math.radians(row["latitude_deg"])) for row in rows]
    whole = math.fsum(weights)
    return {column: math.fsum(weight * row[column] for weight, row in zip(weights, rows)) / whole for column in surface_layer_columns}


def surface_text(mean: dict[str, float]) -> str:
    drag, exchange = ifs_neutral_sea_coefficients(mean["resolved_m_s"])
    return (
        f"wind {mean['resolved_m_s']:.2f} m/s (east {mean['east_m_s']:+.2f}, north {mean['north_m_s']:+.2f}) at {mean['height_m']:.0f} m, effective {mean['speed_m_s']:.2f}, "
        f"below the calm floor {mean['calm']:.3f}, unstable {mean['unstable']:.3f}, Ri_B {mean['bulk_richardson']:+.3f}; "
        f"roughness momentum {mean['momentum_roughness_m']:.2e} m, heat {mean['heat_roughness_m']:.2e}, moisture {mean['moisture_roughness_m']:.2e}; "
        f"C_M {mean['momentum_coefficient']:.3e}, C_H {mean['heat_coefficient']:.3e}, C_Q {mean['moisture_coefficient']:.3e}; "
        f"neutral at 10 m C_D {mean['neutral_momentum_10m']:.3e}, C_E {mean['neutral_moisture_10m']:.3e} (IFS sea surface at this wind: C_D {drag:.3e}, C_E {exchange:.3e}); "
        f"C_H U {mean['heat_velocity_m_s'] * 1e3:.3f} mm/s, C_Q U {mean['moisture_velocity_m_s'] * 1e3:.3f} mm/s; "
        f"skin minus air {mean['static_gap_k']:+.3f} K (static energy), humidity {mean['humidity_gap'] * 1e3:+.3f} g/kg, skin minus screen {mean['screen_gap_k']:+.3f} K; "
        f"sensible {mean['sensible_w_m2']:.2f} W/m^2, latent {mean['latent_w_m2']:.2f} W/m^2"
    )


def check_surface(args: argparse.Namespace) -> int:
    surface_path = args.trace or latest_trace(args.scenario, "surface")
    rows = last_days(read_numeric_trace(surface_path), args.days)
    published = json.loads(ape_reference_path.read_text(encoding="utf-8"))
    checks: list[check] = []
    span_days = len({row["time_s"] for row in rows})
    checks.append(check(f"the judged window is the last {args.days:g} days", span_days >= args.days - 1.0, f"{span_days} daily rows a latitude ending at {max(row['time_s'] for row in rows) / day_s:.2f} d ({surface_path.name})"))
    checks.append(check("every surface row is finite", all(math.isfinite(value) for row in rows for value in row.values()), f"{len(rows)} rows"))

    by_latitude: dict[float, list[dict[str, float]]] = {}
    for row in rows:
        by_latitude.setdefault(round(row["latitude_deg"], 4), []).append(row)
    for latitude, held in sorted(by_latitude.items()):
        mean = surface_means(held)
        checks.append(check(f"{latitude:+.2f} deg", True, surface_text(mean), note=True))

    inner = surface_means([row for row in rows if abs(row["latitude_deg"]) <= args.reach])
    checks.append(check(f"within {args.reach:g} deg of the equator", True, surface_text(inner), note=True))

    world = surface_means(rows)
    checks.append(check("the globe", True, surface_text(world), note=True))
    rain = next(item for item in published["judged"] if item["name"] == "global mean precipitation")
    needed = [bound * vaporisation_j_kg / day_s for bound in (rain["low"], rain["high"])]
    shortfall = [bound / world["latent_w_m2"] for bound in needed]
    checks.append(check(
        "the global latent heat flux against what APE CONTROL's rain needs from evaporation",
        True,
        f"{world['latent_w_m2']:.2f} W/m^2 against {needed[0]:.1f} to {needed[1]:.1f} W/m^2 for {rain['low']:g} to {rain['high']:g} mm/day; "
        f"C_Q U or the humidity gap would have to be {shortfall[0]:.3f} to {shortfall[1]:.3f} times larger; "
        f"the effective air density the means imply, latent / (L_v C_Q U dq), is {world['latent_w_m2'] / (vaporisation_j_kg * world['moisture_velocity_m_s'] * world['humidity_gap']):.3f} kg/m^3",
        note=True,
    ))
    return report("surface", checks)


def check_climate_repeat(args: argparse.Namespace) -> int:
    digests = [hashlib.sha256(path.read_bytes()).hexdigest() for path in args.files]
    checks = [check(
        "criterion 10: two bakes of one description are byte-identical",
        len(set(digests)) == 1,
        "; ".join(f"{path} {digest[:16]} ({path.stat().st_size} bytes)" for path, digest in zip(args.files, digests)),
    )]
    return report("climate-repeat", checks)


def site_day_seconds() -> tuple[float, str]:
    trace = latest_trace(column_probe_scenario, "column")
    window = read_measured_window(run_log_of(trace))
    sites = read_column_trace(trace)
    days = max(len(rows) for rows in sites.values()) * float(next(iter(sites.values()))[0]["span_s"]) / day_s
    seconds = (window.closed - window.opened).total_seconds()
    return seconds / (days * len(sites)), f"{seconds:.1f} s of measured frames for {len(sites)} sites over {days:.0f} simulated days ({trace.name})"


def projection_checks(wall: float, budget: Path | None) -> list[check]:
    checks: list[check] = []
    for years in spin_up_table_years:
        hours = years * year_days * wall / 3600.0
        checks.append(check(f"bake of {years:g} simulated years", True, f"{hours:.2f} h at {wall:.3f} s per simulated day, against criterion 10's {bake_limit_h:g} h", note=True))

    relaxation_years = sea_heat_capacity_j_m3_k * sea_depth_m / climate_feedback_w_m2_k / (year_days * day_s)
    if budget is not None and budget.exists():
        imbalance = abs(read_numeric_trace(budget)[-1]["top_net_w_m2"])
        needed = relaxation_years * math.log(max(imbalance / settled_imbalance_w_m2, 1.0))
        hours = needed * year_days * wall / 3600.0
        checks.append(check(
            f"bake: the spin-up needed to bring the top of the atmosphere within {settled_imbalance_w_m2:g} W/m^2, at most {bake_limit_h:g} h",
            hours <= bake_limit_h,
            f"{hours:.2f} h for {needed:.1f} simulated years: the sea's relaxation time C / lambda = {relaxation_years:.2f} years "
            f"({sea_depth_m:g} m of water at {sea_heat_capacity_j_m3_k:.3g} J/(m^3 K) over a feedback of {climate_feedback_w_m2_k:g} W/(m^2 K)), "
            f"times ln of the run's last imbalance {imbalance:.1f} W/m^2 over {settled_imbalance_w_m2:g} W/m^2 ({budget.name})",
        ))

    global_h = suite_years * year_days * wall / 3600.0
    try:
        site_day, measured = site_day_seconds()
    except FileNotFoundError as missing:
        checks.append(check("suite: the cost of a site column", False, f"{missing}; run {column_probe_scenario} on this build first"))
        return checks
    columns_h = suite_years * year_days * suite_sites * site_day / 3600.0
    checks.append(check(
        f"suite: {suite_years:g} simulated years of the global model and {suite_sites} site columns, at most {suite_limit_h:g} h",
        max(global_h, columns_h) <= suite_limit_h,
        f"{max(global_h, columns_h):.2f} h with the columns beside the global model, {global_h + columns_h:.2f} h with them after it: "
        f"global {global_h:.2f} h at {wall:.3f} s per day; columns {columns_h:.2f} h at {site_day * 1000.0:.2f} ms per site-day ({measured})",
    ))
    return checks


def read_column_trace(path: Path) -> dict[str, list[dict[str, float]]]:
    sites: dict[str, list[dict[str, float]]] = {}
    with path.open(newline="", encoding="utf-8") as file:
        for row in csv.DictReader(file):
            sites.setdefault(row["site"], []).append({key: float(value) for key, value in row.items() if key not in text_columns and value != ""})
    return sites


def read_precipitation_types(path: Path) -> dict[str, list[str]]:
    kinds: dict[str, list[str]] = {}
    with path.open(newline="", encoding="utf-8") as file:
        for row in csv.DictReader(file):
            kinds.setdefault(row["site"], []).append(row["precipitation_type"])
    return kinds


def last_year(rows: list[dict[str, float]]) -> list[dict[str, float]]:
    end = rows[-1]["time_s"]
    return [row for row in rows if row["time_s"] > end - budget_year_s]


def amount_mm(row: dict[str, float], column: str) -> float:
    return row[column] * row["span_s"] / 3600.0


def liquid_mm_h(row: dict[str, float]) -> float:
    return row["rain_mm_h"] + row["freezing_rain_mm_h"] + row["freezing_drizzle_mm_h"]


def solar_noon_s(rows: list[dict[str, float]]) -> float:
    sine = math.fsum(row["sunlight_in_w_m2"] * math.sin(2.0 * math.pi * (row["time_s"] - 0.5 * row["span_s"]) / day_s) for row in rows)
    cosine = math.fsum(row["sunlight_in_w_m2"] * math.cos(2.0 * math.pi * (row["time_s"] - 0.5 * row["span_s"]) / day_s) for row in rows)
    return (math.atan2(sine, cosine) / (2.0 * math.pi) * day_s) % day_s


def solar_hour(row: dict[str, float], noon_s: float) -> float:
    return ((row["time_s"] - 0.5 * row["span_s"] - noon_s) / 3600.0 + 12.0) % 24.0


def weighted_mean(rows: list[dict[str, float]], column: str) -> float:
    return math.fsum(row[column] * row["span_s"] for row in rows) / math.fsum(row["span_s"] for row in rows)


def daily_rhythm(rows: list[dict[str, float]]) -> tuple[float, float | None, int]:
    days: dict[int, list[dict[str, float]]] = {}
    for row in rows:
        days.setdefault(int((row["time_s"] - 0.5 * row["span_s"]) // day_s), []).append(row)
    ranges = []
    lags = []
    for day in days.values():
        warmth = [row["screen_temperature_k"] for row in day]
        ranges.append(max(warmth) - min(warmth))
        brightest = max(day, key=lambda row: row["sunlight_in_w_m2"])
        if brightest["sunlight_in_w_m2"] <= 0.0:
            continue
        warmest = max(day, key=lambda row: row["screen_temperature_k"])
        brightest_at = brightest["time_s"] - 0.5 * brightest["span_s"]
        lags.append(((warmest["time_s"] - brightest_at) / 3600.0 + 12.0) % 24.0 - 12.0)
    return math.fsum(ranges) / len(ranges), (math.fsum(lags) / len(lags) if lags else None), len(lags)


def check_column(args: argparse.Namespace) -> int:
    path = args.trace or latest_trace(args.scenario, "column")
    sites = read_column_trace(path)
    checks: list[check] = []
    worst_energy = 0.0
    worst_water = 0.0
    closed_energy = 0
    closed_water = 0
    rhythm: dict[str, tuple[float, float | None, int]] = {}

    for site, every_row in sites.items():
        end = every_row[-1]["time_s"]
        rows = [row for row in every_row if row["time_s"] > end - budget_year_s]
        span = math.fsum(row["span_s"] for row in rows)
        mean = {column: weighted_mean(rows, column) for column in rows[0] if column not in ("time_s", "span_s", "finite") + lying_snow_columns}
        finite = all(row["finite"] == 1.0 and all(math.isfinite(value) for value in row.values()) for row in every_row)

        surface_radiation = mean["surface_sunlight_w_m2"] + mean["surface_longwave_down_w_m2"] - mean["surface_longwave_up_w_m2"]
        top_radiation = mean["sunlight_in_w_m2"] - mean["sunlight_out_w_m2"] - mean["longwave_out_w_m2"]
        surface_residual = surface_radiation - mean["sensible_w_m2"] - mean["latent_w_m2"] - mean["fallen_ice_w_m2"] - mean["ground_heat_change_w_m2"]
        air_residual = top_radiation - surface_radiation + mean["sensible_w_m2"] + mean["latent_w_m2"] + mean["large_scale_heating_w_m2"] + mean["fallen_ice_w_m2"] + mean.get("dissipation_w_m2", 0.0) - mean["air_energy_change_w_m2"]
        energy_ok = finite and span >= budget_year_s - 1.0 and abs(surface_residual) <= surface_energy_tolerance_w_m2
        worst_energy = max(worst_energy, abs(surface_residual))
        closed_energy += energy_ok
        checks.append(check(
            f"{site}: surface energy budget",
            energy_ok,
            f"residual {surface_residual:+.2e} W/m^2 (tolerance {surface_energy_tolerance_w_m2:g}) over {span / day_s:.1f} days; "
            f"absorbed sunlight {mean['surface_sunlight_w_m2']:.1f}, longwave down {mean['surface_longwave_down_w_m2']:.1f} and up {mean['surface_longwave_up_w_m2']:.1f}, "
            f"sensible {mean['sensible_w_m2']:.1f}, latent {mean['latent_w_m2']:.1f}, carried down as ice {mean['fallen_ice_w_m2']:.2f}, into the ground {mean['ground_heat_change_w_m2']:+.2f} W/m^2; "
            f"air column residual {air_residual:+.2e} W/m^2 with {mean['large_scale_heating_w_m2']:+.1f} W/m^2 from the large scale, {mean.get('dissipation_w_m2', 0.0):.3f} W/m^2 of frictional heating and {top_radiation:+.1f} W/m^2 net at the top"
            + ("" if finite else "; the trace has a non-finite value")
            + ("" if span >= budget_year_s - 1.0 else "; the trace is shorter than a year"),
        ))

        hours = span / 3600.0
        precipitation = mean["precipitation_mm_h"] * hours
        air_water = (mean["evaporation_mm_h"] - mean["precipitation_mm_h"] + mean["large_scale_moistening_mm_h"] - mean["air_water_change_mm_h"]) * hours
        ground_water = (mean["precipitation_mm_h"] - mean["evaporation_mm_h"] - mean["runoff_mm_h"] - mean["ground_water_change_mm_h"]) * hours
        residual = max(abs(air_water), abs(ground_water))
        amounts = (
            f"precipitation {precipitation:.1f} mm, evaporation {mean['evaporation_mm_h'] * hours:.1f} mm, runoff {mean['runoff_mm_h'] * hours:.1f} mm, "
            f"{mean['large_scale_moistening_mm_h'] * hours:+.1f} mm from the large scale, ground store {rows[0]['ground_water_mm']:.1f} to {rows[-1]['ground_water_mm']:.1f} mm"
        )
        if precipitation <= 0.0:
            checks.append(check(f"{site}: water budget", False, f"no precipitation under the fixed state, so there is nothing to close the budget against; residual {residual:.2e} mm; {amounts}"))
        else:
            water_ok = finite and residual <= water_budget_tolerance * precipitation
            worst_water = max(worst_water, residual / precipitation)
            closed_water += water_ok
            checks.append(check(
                f"{site}: water budget",
                water_ok,
                f"residual {residual:.2e} mm, {100.0 * residual / precipitation:.2e} % of precipitation (tolerance {100.0 * water_budget_tolerance:g} %); {amounts}",
            ))

        rhythm[site] = daily_rhythm(rows)
        daily_range, lag, lit_days = rhythm[site]
        checks.append(check(
            f"{site}: daily cycle",
            True,
            f"mean daily range of air temperature at screen height {daily_range:.2f} K; "
            + (f"its maximum falls {lag:+.1f} h from the hour of most sunlight on average over {lit_days} lit days; " if lag is not None else "no lit day; ")
            + f"screen temperature from {min(row['screen_temperature_k'] for row in rows):.1f} to {max(row['screen_temperature_k'] for row in rows):.1f} K, "
            f"mean {mean['screen_temperature_k']:.1f} K; mean cloud water {mean['cloud_water_mm']:.3f} mm and ice {mean['cloud_ice_mm']:.3f} mm",
            note=True,
        ))

        kinds = ("rain", "snow", "ice_pellets", "freezing_rain", "freezing_drizzle")
        totals = {kind: math.fsum(amount_mm(row, f"{kind}_mm_h") for row in rows) for kind in kinds}
        convective = math.fsum(amount_mm(row, "convective_precipitation_mm_h") for row in rows)
        tops = [row["convective_cloud_top_m"] for row in rows if row["convective_cloud_top_m"] > 0.0]
        overcast = sum(row["cloud_cover"] >= overcast_cover for row in rows)
        checks.append(check(
            f"{site}: cloud and precipitation",
            True,
            ", ".join(f"{kind.replace('_', ' ')} {amount:.1f} mm" for kind, amount in totals.items())
            + f"; {100.0 * convective / precipitation:.0f} % convective" if precipitation > 0.0 else "no precipitation",
            note=True,
        ))
        checks.append(check(
            f"{site}: sky",
            True,
            f"mean cloud cover {mean['cloud_cover']:.2f}; cover at or above {overcast_cover:g} in {100.0 * overcast / len(rows):.1f} % of hours; "
            + (f"convective cloud in {100.0 * len(tops) / len(rows):.1f} % of hours, tops {statistics_line(tops)} m" if tops else "no convective cloud"),
            note=True,
        ))

    if "Cairo" in rhythm and "Singapore" in rhythm:
        checks.append(check(
            "daily range at Cairo against Singapore",
            True,
            f"{rhythm['Cairo'][0]:.2f} K against {rhythm['Singapore'][0]:.2f} K; every site has the same soil and the same air above it here, so this says nothing about deserts yet",
            note=True,
        ))
    if "Vostok" in sites:
        dark = [row for row in sites["Vostok"] if row["sunlight_in_w_m2"] <= 0.0]
        longest = max((list(run) for lit, run in groupby(sites["Vostok"], key=lambda row: row["sunlight_in_w_m2"] > 0.0) if not lit), key=len, default=[])
        checks.append(check(
            "polar night at Vostok",
            True,
            (f"{len(dark)} dark hours; the longest unbroken night lasts {len(longest) / 24.0:.1f} days, "
             f"with the skin at {longest[0]['skin_temperature_k']:.1f} K when it begins, {min(row['skin_temperature_k'] for row in longest):.1f} K at its coldest "
             f"and {longest[-1]['skin_temperature_k']:.1f} K when it ends") if longest else "the trace has no dark hour at Vostok",
            note=True,
        ))

    checks.append(check(
        "criterion 2: surface energy budget",
        closed_energy == len(sites) and len(sites) > 0,
        f"{closed_energy} of {len(sites)} sites close within {surface_energy_tolerance_w_m2:g} W/m^2 over a simulated year, worst {worst_energy:.2e} W/m^2; trace {path.name}",
    ))
    checks.append(check(
        "criterion 2: water budget",
        closed_water == len(sites) and len(sites) > 0,
        f"{closed_water} of {len(sites)} sites have precipitation and close within {100.0 * water_budget_tolerance:g} % of it, worst {100.0 * worst_water:.2e} %",
    ))
    return report("column", checks)


def statistics_line(values: list[float]) -> str:
    ordered = sorted(values)
    return f"median {ordered[len(ordered) // 2]:.0f}, 90th percentile {ordered[min(len(ordered) - 1, int(0.9 * len(ordered)))]:.0f}, highest {ordered[-1]:.0f}"


def check_rhythm(args: argparse.Namespace) -> int:
    path = args.trace or latest_trace(column_probe_scenario, "column")
    sites = read_column_trace(path)
    checks: list[check] = []
    if args.site not in sites:
        checks.append(check(f"criterion 9: daily rhythm at {args.site}", False, f"the trace {path.name} has no site {args.site}"))
        return report("rhythm", checks)

    rows = last_year(sites[args.site])
    noon_s = solar_noon_s(rows)
    hours = [0] * 24
    wet = [0] * 24
    for row in rows:
        bin_index = int(solar_hour(row, noon_s)) % 24
        hours[bin_index] += 1
        wet[bin_index] += liquid_mm_h(row) >= rain_hour_mm_h
    frequency = [wet[index] / hours[index] if hours[index] else 0.0 for index in range(24)]
    peak = max(range(24), key=lambda index: frequency[index])
    rained = sum(wet)

    checks.append(check(
        f"{args.site}: hourly frequency of rain",
        True,
        f"solar noon at {noon_s / 3600.0:.2f} h UT on average over {len(rows) / 24.0:.0f} days; an hour is wet at {rain_hour_mm_h:g} mm/h of liquid or more; "
        + " ".join(f"{index:02d}h {100.0 * frequency[index]:.1f}%" for index in range(24)),
        note=True,
    ))
    checks.append(check(
        f"criterion 9: daily rhythm at {args.site}",
        rained > 0 and rhythm_window_h[0] <= peak < rhythm_window_h[1],
        (f"rain is most frequent in the hour from {peak:02d}:00 solar time ({100.0 * frequency[peak]:.1f} % of those hours), "
         f"needed between {rhythm_window_h[0]:02.0f}:00 and {rhythm_window_h[1]:02.0f}:00; {rained} wet hours of {len(rows)}; trace {path.name}") if rained else f"no wet hour at {args.site}; trace {path.name}",
    ))
    return report("rhythm", checks)


def check_phase(args: argparse.Namespace) -> int:
    path = args.trace or latest_trace(column_probe_scenario, "column")
    sites = read_column_trace(path)
    kinds = read_precipitation_types(path)
    checks: list[check] = []

    cold_total = cold_snow = warm_total = warm_liquid = 0.0
    for site, every_row in sites.items():
        rows = last_year(every_row)
        site_cold_total = site_cold_snow = site_warm_total = site_warm_liquid = 0.0
        for row in rows:
            fallen = amount_mm(row, "precipitation_mm_h")
            wet_bulb_c = row["screen_wet_bulb_k"] - melting_point_k
            if wet_bulb_c < snow_below_wet_bulb_c:
                site_cold_total += fallen
                site_cold_snow += amount_mm(row, "snow_mm_h")
            elif wet_bulb_c > rain_above_wet_bulb_c:
                site_warm_total += fallen
                site_warm_liquid += liquid_mm_h(row) * row["span_s"] / 3600.0
        cold_total += site_cold_total
        cold_snow += site_cold_snow
        warm_total += site_warm_total
        warm_liquid += site_warm_liquid

        typed = kinds[site][-len(rows):]
        unusual = [(row, kind) for row, kind in zip(rows, typed) if kind in ("freezing_rain", "freezing_drizzle", "ice_pellets")]
        if unusual:
            freezing_rain = [row for row, kind in unusual if kind == "freezing_rain"]
            layered = sum(row["warm_layer_wet_bulb_k"] > melting_point_k and row["freezing_layer_depth_m"] > 0.0 for row in freezing_rain)
            checks.append(check(
                f"{site}: freezing and icy precipitation",
                True,
                f"{sum(kind == 'freezing_rain' for _, kind in unusual)} hours mostly freezing rain, {sum(kind == 'freezing_drizzle' for _, kind in unusual)} freezing drizzle, "
                f"{sum(kind == 'ice_pellets' for _, kind in unusual)} ice pellets; "
                + (f"{layered} of the {len(freezing_rain)} freezing-rain hours had a wet bulb above 0 C aloft over a sub-zero layer at the ground, "
                   f"that layer {statistics_line([row['freezing_layer_depth_m'] for row in freezing_rain])} m deep" if freezing_rain else "no hour mostly freezing rain"),
                note=True,
            ))
        checks.append(check(
            f"{site}: phase by screen wet bulb",
            True,
            f"below {snow_below_wet_bulb_c:g} C {site_cold_total:.1f} mm, {100.0 * site_cold_snow / site_cold_total if site_cold_total else 0.0:.1f} % snow; "
            f"above {rain_above_wet_bulb_c:g} C {site_warm_total:.1f} mm, {100.0 * site_warm_liquid / site_warm_total if site_warm_total else 0.0:.1f} % liquid",
            note=True,
        ))

    checks.append(check(
        "criterion 9: snow below a wet bulb of -2 C",
        cold_total > 0.0 and cold_snow >= phase_share * cold_total,
        f"{cold_snow:.1f} of {cold_total:.1f} mm, {100.0 * cold_snow / cold_total:.2f} % (needed {100.0 * phase_share:g} %)" if cold_total > 0.0 else "no precipitation fell below that wet bulb at any site",
    ))
    checks.append(check(
        "criterion 9: rain above a wet bulb of +3 C",
        warm_total > 0.0 and warm_liquid >= phase_share * warm_total,
        f"{warm_liquid:.1f} of {warm_total:.1f} mm, {100.0 * warm_liquid / warm_total:.2f} % (needed {100.0 * phase_share:g} %)" if warm_total > 0.0 else "no precipitation fell above that wet bulb at any site",
    ))
    return report("phase", checks)


def check_cover(args: argparse.Namespace) -> int:
    path = args.trace or latest_trace(column_probe_scenario, "column")
    sites = read_column_trace(path)
    checks: list[check] = []
    broken = 0

    for site, every_row in sites.items():
        rows = last_year(every_row)
        counts = [0] * cover_bins
        for row in rows:
            counts[min(int(row["cloud_cover"] * cover_bins), cover_bins - 1)] += 1
        overcast = sum(row["cloud_cover"] >= overcast_cover for row in rows) / len(rows)
        clear = sum(row["cloud_cover"] < clear_cover for row in rows) / len(rows)
        levels = ", ".join(f"{level} {weighted_mean(rows, f'{level}_cloud_cover'):.2f}" for level in ("low", "middle", "high"))
        checks.append(check(
            f"{site}: hourly cloud cover",
            True,
            " ".join(f"{index / cover_bins:.1f}-{(index + 1) / cover_bins:.1f} {100.0 * count / len(rows):.1f}%" for index, count in enumerate(counts))
            + f"; at or above {overcast_cover:g} {100.0 * overcast:.1f}%; mean cover by level {levels}",
            note=True,
        ))
        passed = overcast < overcast_hour_share and clear > 0.0
        broken += passed
        checks.append(check(
            f"{site}: the deck breaks",
            passed,
            f"cover at or above {overcast_cover:g} in {100.0 * overcast:.1f} % of hours (needed under {100.0 * overcast_hour_share:g} %), "
            f"below {clear_cover:g} in {100.0 * clear:.1f} % of hours (needed some)",
        ))

    checks.append(check(
        "no permanent deck",
        broken == len(sites) and len(sites) > 0,
        f"{broken} of {len(sites)} sites break their cloud over the last simulated year; trace {path.name}",
    ))
    return report("cover", checks)


def is_dark(row: dict[str, float]) -> bool:
    return row["sunlight_in_w_m2"] <= 0.0


def wind_speed(row: dict[str, float]) -> float:
    return math.hypot(row["wind_east_m_s"], row["wind_north_m_s"])


def in_fog_window(rows: list[dict[str, float]], index: int) -> bool:
    if is_dark(rows[index]):
        return True
    first_lit = index
    while first_lit > 0 and not is_dark(rows[first_lit - 1]):
        first_lit -= 1
    return first_lit > 0 and rows[index]["time_s"] - rows[first_lit]["time_s"] <= fog_after_sunrise_h * 3600.0


def check_fog(args: argparse.Namespace) -> int:
    path = args.trace or latest_trace(column_probe_scenario, "column")
    sites = read_column_trace(path)
    checks: list[check] = []
    radiation_onsets = 0
    in_window = 0
    fog_sites = 0

    for site, every_row in sites.items():
        rows = last_year(every_row)
        onsets = [index for index in range(fog_lead_rows, len(rows)) if rows[index]["screen_visibility_m"] < fog_visibility_m <= rows[index - 1]["screen_visibility_m"]]
        lead = {index: rows[index - fog_lead_rows:index] for index in onsets}
        clear = [index for index in onsets if all(row["cover_aloft"] < clear_cover for row in lead[index])]
        calm = [index for index in clear if all(wind_speed(row) < light_wind_m_s for row in lead[index])]
        timed = [index for index in calm if in_fog_window(rows, index)]
        foggy_hours = sum(row["screen_visibility_m"] < fog_visibility_m for row in rows)
        radiation_onsets += len(calm)
        in_window += len(timed)
        fog_sites += bool(calm)
        checks.append(check(
            f"{site}: fog",
            True,
            f"{foggy_hours} hours with visibility under {fog_visibility_m:g} m; {len(onsets)} onsets, {len(clear)} after clear hours, {len(calm)} of those also after light wind, "
            f"{len(timed)} of those at night or within {fog_after_sunrise_h:g} h of the first lit hour; screen visibility {statistics_line([row['screen_visibility_m'] for row in rows])} m",
            note=True,
        ))

    share = in_window / radiation_onsets if radiation_onsets else 0.0
    checks.append(check(
        "criterion 9: radiation fog forms at night",
        radiation_onsets >= fog_least_onsets and fog_sites >= fog_least_sites and share >= fog_night_share,
        f"{radiation_onsets} radiation-fog onsets at {fog_sites} sites (needed {fog_least_onsets} at {fog_least_sites}), {100.0 * share:.1f} % of them between sunset and "
        f"{fog_after_sunrise_h:g} h after sunrise (needed {100.0 * fog_night_share:g} %). An onset is an hour with screen visibility under {fog_visibility_m:g} m after one at "
        f"{fog_visibility_m:g} m or more; it is radiation fog when each of the {fog_lead_rows} hours before it had cover above the screen layer under {clear_cover:g} (clear) "
        f"and wind in the lowest layer under {light_wind_m_s:g} m/s (light wind); night is an hour with no sunlight at the top of the column; trace {path.name}",
    ))
    return report("fog", checks)


def check_dew(args: argparse.Namespace) -> int:
    path = args.trace or latest_trace(column_probe_scenario, "column")
    sites = read_column_trace(path)
    checks: list[check] = []
    dew_total = dew_warm = frost_total = frost_cold = 0.0
    most_dew_nights = most_frost_nights = 0

    for site, every_row in sites.items():
        rows = last_year(every_row)
        noon_s = solar_noon_s(rows)
        dew_nights: set[int] = set()
        frost_nights: set[int] = set()
        site_dew = site_dew_warm = site_frost = site_frost_cold = 0.0
        for row in rows:
            dew = amount_mm(row, "dew_mm_h")
            frost = amount_mm(row, "frost_mm_h")
            warm = row["skin_temperature_k"] >= melting_point_k
            night = int((row["time_s"] - 0.5 * row["span_s"] - noon_s) // day_s)
            site_dew += dew
            site_dew_warm += dew if warm else 0.0
            site_frost += frost
            site_frost_cold += 0.0 if warm else frost
            if is_dark(row) and dew > 0.0:
                dew_nights.add(night)
            if is_dark(row) and frost > 0.0:
                frost_nights.add(night)
        dew_total += site_dew
        dew_warm += site_dew_warm
        frost_total += site_frost
        frost_cold += site_frost_cold
        most_dew_nights = max(most_dew_nights, len(dew_nights))
        most_frost_nights = max(most_frost_nights, len(frost_nights))
        checks.append(check(
            f"{site}: dew and frost",
            True,
            f"dew {site_dew:.3f} mm on {len(dew_nights)} nights, {100.0 * site_dew_warm / site_dew if site_dew else 0.0:.1f} % of it in hours with the skin at or above 0 C; "
            f"frost {site_frost:.3f} mm on {len(frost_nights)} nights, {100.0 * site_frost_cold / site_frost if site_frost else 0.0:.1f} % of it below 0 C; "
            f"most held on the surface at once: liquid {max(row['surface_liquid_mm'] for row in rows):.3f} mm, ice {max(row['surface_ice_mm'] for row in rows):.3f} mm",
            note=True,
        ))

    checks.append(check(
        "criterion 9: dew forms above 0 C",
        dew_total > 0.0 and dew_warm >= deposit_phase_share * dew_total and most_dew_nights >= deposit_least_nights,
        f"{dew_warm:.3f} of {dew_total:.3f} mm in hours whose skin is at or above 0 C (needed {100.0 * deposit_phase_share:g} %); dew on {most_dew_nights} nights at the dewiest site (needed {deposit_least_nights})",
    ))
    checks.append(check(
        "criterion 9: frost forms below 0 C",
        frost_total > 0.0 and frost_cold >= deposit_phase_share * frost_total and most_frost_nights >= deposit_least_nights,
        f"{frost_cold:.3f} of {frost_total:.3f} mm in hours whose skin is below 0 C (needed {100.0 * deposit_phase_share:g} %); frost on {most_frost_nights} nights at the frostiest site (needed {deposit_least_nights}); "
        f"a night is a solar day from noon to noon with deposition in an hour without sunlight; trace {path.name}",
    ))
    return report("dew", checks)


def is_wetting(row: dict[str, float]) -> bool:
    return liquid_mm_h(row) >= rain_hour_mm_h and row["skin_temperature_k"] >= melting_point_k and row["snow_water_mm"] == 0.0


def surface_held_mm(row: dict[str, float]) -> float:
    return row["surface_liquid_mm"] + row["surface_ice_mm"]


def dry_spell(rows: list[dict[str, float]], last_wet: int) -> tuple[bool, float, float] | None:
    drawn = spilled = elapsed = 0.0
    for before, row in zip(rows[last_wet:], rows[last_wet + 1:]):
        if row["precipitation_mm_h"] > 0.0:
            return None
        hours = row["span_s"] / 3600.0
        taken = row["surface_evaporation_mm_h"] * hours
        deposited = (row["dew_mm_h"] + row["frost_mm_h"]) * hours
        drawn += taken
        spilled += max(deposited - taken - (surface_held_mm(row) - surface_held_mm(before)), 0.0)
        elapsed += hours
        if surface_held_mm(row) <= wet_store_mm:
            return True, drawn, spilled
        if elapsed >= dry_within_h:
            return False, drawn, spilled
    return None


def check_wet(args: argparse.Namespace) -> int:
    path = args.trace or latest_trace(column_probe_scenario, "column")
    sites = read_column_trace(path)
    checks: list[check] = []
    judged = 0
    passed = 0

    for site, every_row in sites.items():
        rows = last_year(every_row)
        wetting = [index for index, row in enumerate(rows) if is_wetting(row)]
        wet_after = sum(rows[index]["surface_liquid_mm"] > wet_store_mm for index in wetting)
        last_wet = [index for index in wetting if rows[index]["surface_liquid_mm"] > wet_store_mm and not (index + 1 < len(rows) and is_wetting(rows[index + 1]))]
        spells = [spell for spell in (dry_spell(rows, index) for index in last_wet) if spell is not None]
        dried = sum(1 for spell in spells if spell[0])
        drawn = math.fsum(spell[1] for spell in spells)
        spilled = math.fsum(spell[2] for spell in spells)
        lost = drawn + spilled
        detail = (
            f"{len(wetting)} hours of liquid reaching an unfrozen surface, {wet_after} of them ending with more than {wet_store_mm:g} mm of water on it; "
            f"{len(spells)} dry spells that dried or lasted {dry_within_h:g} h, {dried} of them dried within {dry_within_h:g} h; "
            f"the store lost {drawn:.3f} mm to evaporation and {spilled:.3f} mm to the soil in them"
        )
        if len(wetting) < wet_least_hours:
            checks.append(check(f"{site}: wet ground", True, detail + f"; fewer than {wet_least_hours} such hours, so not judged", note=True))
            continue
        judged += 1
        site_passed = wet_after >= wet_hour_share * len(wetting) and spells and dried >= dry_spell_share * len(spells) and lost > 0.0 and drawn >= dry_by_evaporation_share * lost
        passed += bool(site_passed)
        checks.append(check(f"{site}: wet ground", bool(site_passed), detail))

    checks.append(check(
        "criterion 9: the surface is wet after rain and dries by evaporation",
        judged >= wet_least_sites and passed == judged,
        f"{passed} of {judged} judged sites pass (needed every one, and at least {wet_least_sites} judged). A site is judged when it has {wet_least_hours} or more hours "
        f"with at least {rain_hour_mm_h:g} mm/h of liquid precipitation, a skin at or above 0 C and no lying snow. It passes when at least {100.0 * wet_hour_share:g} % of those hours "
        f"end with more than {wet_store_mm:g} mm of liquid on the surface; when, after the last such hour of a wet run that ends wet, the hours with no precipitation of any kind "
        f"bring the surface's water and ice to {wet_store_mm:g} mm or less within {dry_within_h:g} h in at least {100.0 * dry_spell_share:g} % of the spells that dried or lasted that long "
        f"(spells cut short by precipitation are left out); and when at least {100.0 * dry_by_evaporation_share:g} % of what the surface loses in those spells is evaporation rather "
        f"than water spilled to the soil; trace {path.name}",
    ))
    return report("wet", checks)


def check_glaze(args: argparse.Namespace) -> int:
    path = args.trace or latest_trace(column_probe_scenario, "column")
    sites = read_column_trace(path)
    checks: list[check] = []
    events = 0
    event_sites = 0
    freezing = cold_freezing = 0.0

    for site, every_row in sites.items():
        rows = last_year(every_row)
        glazed = [index for index in range(1, len(rows)) if rows[index - 1]["surface_liquid_mm"] > 0.0 and rows[index]["skin_temperature_k"] < melting_point_k and rows[index]["surface_freezing_mm_h"] > 0.0]
        site_cold = math.fsum(amount_mm(row, "surface_frozen_cold_mm_h") for row in rows)
        site_freezing = site_cold + math.fsum(amount_mm(row, "surface_frozen_warm_mm_h") for row in rows)
        events += len(glazed)
        event_sites += bool(glazed)
        freezing += site_freezing
        cold_freezing += site_cold
        checks.append(check(
            f"{site}: ice on a wet surface",
            True,
            f"{len(glazed)} hours in which water on the surface froze under a skin below 0 C; {site_freezing:.3f} mm frozen in all, {site_cold:.3f} mm of it in steps whose skin was below 0 C; "
            f"most ice on the surface at once {max(row['surface_ice_mm'] for row in rows):.3f} mm",
            note=True,
        ))

    share = cold_freezing / freezing if freezing > 0.0 else 0.0
    checks.append(check(
        "criterion 9: ice forms on a wet surface below freezing",
        events >= glaze_least_events and event_sites >= glaze_least_sites and share >= glaze_cold_share,
        f"{events} events at {event_sites} sites (needed {glaze_least_events} at {glaze_least_sites}), {100.0 * share:.2f} % of the surface's freezing under a skin below 0 C "
        f"(needed {100.0 * glaze_cold_share:g} %). An event is an hour that begins with liquid water on the surface, ends with the skin below 0 C, and in which the surface's "
        f"water froze on balance. The share is of the water the column booked as frozen in each step, by that step's own skin, so it shows the rule the column applies "
        f"rather than the skin at the end of the hour; trace {path.name}",
    ))
    return report("glaze", checks)


def check_seaice(args: argparse.Namespace) -> int:
    path = args.trace or latest_trace(sea_probe_scenario, "column")
    sites = read_column_trace(path)
    checks: list[check] = []
    if sea_ice_site not in sites or open_sea_site not in sites:
        checks.append(check("sea test columns", False, f"the trace {path.name} needs both {sea_ice_site} and {open_sea_site}; it has {', '.join(sites)}"))
        return report("seaice", checks)

    rows = last_year(sites[sea_ice_site])
    start = rows[0]["time_s"]
    length = (rows[-1]["time_s"] - start) / 12.0
    month_of = [min(int((row["time_s"] - start) / length), 11) for row in rows]
    warmth = [weighted_mean([row for row, month in zip(rows, month_of) if month == index], "screen_temperature_k") for index in range(12)]
    cold_months = set(sorted(range(12), key=lambda index: warmth[index])[:6])
    hours = [row["span_s"] / 3600.0 for row in rows]
    grown = [row["sea_ice_growth_mm_h"] * span for row, span in zip(rows, hours)]
    melted = [row["sea_ice_melt_mm_h"] * span for row, span in zip(rows, hours)]
    total_grown = math.fsum(grown)
    total_melted = math.fsum(melted)
    cold_grown = math.fsum(amount for amount, month in zip(grown, month_of) if month in cold_months)
    warm_melted = math.fsum(amount for amount, month in zip(melted, month_of) if month not in cold_months)
    most = max(range(len(rows)), key=lambda index: rows[index]["sea_ice_mm"])
    least = min(range(len(rows)), key=lambda index: rows[index]["sea_ice_mm"])
    amplitude = (rows[most]["sea_ice_mm"] - rows[least]["sea_ice_mm"]) / rows[most]["sea_ice_mm"] if rows[most]["sea_ice_mm"] > 0.0 else 0.0
    change = rows[-1]["sea_ice_mm"] - rows[0]["sea_ice_mm"]
    booked = math.fsum(grown[1:]) - math.fsum(melted[1:])
    closure = abs(change - booked)

    months_text = " ".join(f"{index + 1}:{'C' if index in cold_months else 'W'}" for index in range(12))
    checks.append(check(
        f"{sea_ice_site}: the year",
        True,
        f"months of the last year from its start, cold (C) or warm (W) by mean screen temperature: {months_text}; ice {rows[0]['sea_ice_mm']:.1f} mm of water at the start and "
        f"{rows[-1]['sea_ice_mm']:.1f} mm at the end, most {rows[most]['sea_ice_mm']:.1f} mm ({rows[most]['sea_ice_thickness_m']:.2f} m thick) in month {month_of[most] + 1}, "
        f"least {rows[least]['sea_ice_mm']:.1f} mm in month {month_of[least] + 1}; slab {min(row['sea_temperature_k'] for row in rows):.2f} to {max(row['sea_temperature_k'] for row in rows):.2f} K; "
        f"screen temperature {min(row['screen_temperature_k'] for row in rows):.1f} to {max(row['screen_temperature_k'] for row in rows):.1f} K",
        note=True,
    ))
    checks.append(check(
        f"{sea_ice_site}: grows in the cold half",
        total_grown > 0.0 and cold_grown >= sea_ice_season_share * total_grown,
        f"{cold_grown:.1f} of {total_grown:.1f} mm of growth in the six coldest months (needed {100.0 * sea_ice_season_share:g} %)",
    ))
    checks.append(check(
        f"{sea_ice_site}: melts in the warm half",
        total_melted > 0.0 and warm_melted >= sea_ice_season_share * total_melted,
        f"{warm_melted:.1f} of {total_melted:.1f} mm of melt in the six warmest months (needed {100.0 * sea_ice_season_share:g} %)" if total_melted > 0.0 else "no ice melted in the year",
    ))
    checks.append(check(
        f"{sea_ice_site}: most ice in the cold half and least in the warm half",
        month_of[most] in cold_months and month_of[least] not in cold_months and amplitude >= sea_ice_least_amplitude,
        f"most in month {month_of[most] + 1}, least in month {month_of[least] + 1}, the least {100.0 * (1.0 - amplitude):.1f} % of the most (amplitude {100.0 * amplitude:.1f} %, needed {100.0 * sea_ice_least_amplitude:g} %)",
    ))
    checks.append(check(
        f"{sea_ice_site}: ice mass is booked",
        closure <= sea_ice_closure * max(total_grown, total_melted, rows[most]["sea_ice_mm"]),
        f"the ice changed by {change:+.6f} mm over the year and growth less melt booked {booked:+.6f} mm, a difference of {closure:.2e} mm (tolerance {sea_ice_closure:g} of the largest of growth, melt and the most ice)",
    ))
    checks.append(check(
        f"{sea_ice_site}: ice free in summer",
        True,
        "the sea is open at the least" if rows[least]["sea_ice_mm"] == 0.0 else f"ice remains all year, {rows[least]['sea_ice_mm']:.1f} mm at the least",
        note=True,
    ))

    tropical = sites[open_sea_site]
    checks.append(check(
        f"{open_sea_site}: never holds ice",
        max(row["sea_ice_mm"] for row in tropical) == 0.0,
        f"most ice {max(row['sea_ice_mm'] for row in tropical):.6f} mm over {len(tropical)} rows; slab {min(row['sea_temperature_k'] for row in tropical):.2f} to {max(row['sea_temperature_k'] for row in tropical):.2f} K",
    ))
    checks.append(check("trace", True, path.name, note=True))
    return report("seaice", checks)


def read_profiles(path: Path) -> dict[tuple[str, float], list[dict]]:
    instants: dict[tuple[str, float], list[dict]] = {}
    with path.open(newline="", encoding="utf-8") as file:
        for row in csv.DictReader(file):
            parsed = {key: (value if key in profile_text_columns else float(value)) for key, value in row.items()}
            instants.setdefault((row["site"], parsed["time_s"]), []).append(parsed)
    return instants


def column_trace_beside(profile_path: Path) -> Path:
    return profile_path.with_name(profile_path.name.replace(".weather.profile.csv", ".weather.column.csv"))


def median(values: list[float]) -> float:
    ordered = sorted(values)
    return ordered[len(ordered) // 2]


def deck_class(layers: list[dict]) -> str:
    saturated = [layer for layer in layers if layer["saturation_ratio"] >= 1.0]
    if any(layer["in_cloud_optical_depth"] >= visible_cloud_depth for layer in saturated):
        return "L"
    cloudiest = max(layers, key=lambda layer: layer["cloud_fraction"])
    if cloudiest["temperature_k"] < ice_haze_below_k and cloudiest["saturation_ratio"] >= 1.0:
        return "I"
    if not saturated:
        return "F"
    if cloudiest["cloud_fraction"] < overlap_largest_fraction:
        return "O"
    return "other"


def deck_layer(layers: list[dict]) -> int:
    saturated = [layer for layer in layers if layer["saturation_ratio"] >= 1.0]
    return int(max(saturated, key=lambda layer: layer["in_cloud_optical_depth"])["layer"])


def check_cloud_profile(args: argparse.Namespace) -> int:
    path = args.trace or latest_trace(profile_probe_scenario, "profile")
    profiles = read_profiles(path)
    latest = max(at for _, at in profiles)
    since = latest - args.days * day_s
    checks: list[check] = [check("the trace", True, f"{path.name}, the last {args.days:g} days", note=True)]
    if not cloud_processes_of(next(iter(profiles.values()))[0]):
        checks.append(check("the trace carries the cloud split", False, "no per-process columns; the trace is older than stage 4 task 20"))
        return report("cloudprofile", checks)

    for site in sorted({site for site, _ in profiles}):
        sums: dict[int, dict[str, float]] = {}
        samples: dict[int, int] = {}
        for (owner, at), layers in profiles.items():
            if owner != site or at <= since:
                continue
            for layer in layers:
                index = int(layer["layer"])
                held = sums.setdefault(index, {})
                for key, value in layer.items():
                    if key not in profile_text_columns:
                        held[key] = held.get(key, 0.0) + value
                samples[index] = samples.get(index, 0) + 1
        means = {index: {key: value / samples[index] for key, value in held.items()} for index, held in sums.items()}
        for index in sorted(means):
            mean = means[index]
            if mean["pressure_hpa"] < args.top_hpa or mean["cloud_fraction"] < args.least_fraction:
                continue
            condensate = (mean["cloud_water"] + mean["cloud_ice"]) * 1000.0
            split = "; ".join(
                f"{process} {mean[f'{process}_condensate_1_s'] * per_second_to_g_kg_day:+.3f} g/kg/day, fraction {mean[f'{process}_fraction_1_s'] * day_s:+.3f}/day"
                for process in cloud_processes_of(mean)
            )
            checks.append(check(
                f"{site}: layer {index} ({mean['pressure_hpa']:.0f} hPa, {mean['height_m']:.0f} m)",
                True,
                f"{mean['temperature_k']:.2f} K, cloud fraction {mean['cloud_fraction']:.3f}, condensate {condensate:.4f} g/kg, total water over saturation {mean['saturation_ratio']:.3f}; inside the cloud stage: {split}",
                note=True,
            ))
    return report("cloudprofile", checks)


def check_deck(args: argparse.Namespace) -> int:
    path = args.trace or latest_trace(profile_probe_scenario, "profile")
    profiles = read_profiles(path)
    columns = read_column_trace(column_trace_beside(path))
    cover = {(site, row["time_s"]): row["cloud_cover"] for site, rows in columns.items() for row in rows}
    checks: list[check] = []
    classes = ("L", "I", "F", "O", "other")
    totals = {name: 0 for name in classes}

    by_site: dict[str, list[list[dict]]] = {}
    for (site, at), layers in profiles.items():
        if cover[(site, at)] >= overcast_cover:
            by_site.setdefault(site, []).append(sorted(layers, key=lambda layer: layer["layer"]))

    for site in sorted({site for site, _ in profiles}):
        overcast = by_site.get(site, [])
        sampled = sum(1 for key in profiles if key[0] == site)
        sorted_classes: dict[str, list[list[dict]]] = {name: [] for name in classes}
        for layers in overcast:
            sorted_classes[deck_class(layers)].append(layers)
        for name in classes:
            totals[name] += len(sorted_classes[name])
        detail = (
            f"{len(overcast)} of {sampled} profiles overcast; "
            + ", ".join(f"{name} {len(members)}" for name, members in sorted_classes.items())
        )

        if sorted_classes["L"]:
            decks = [(layers, deck_layer(layers)) for layers in sorted_classes["L"]]
            above = [(layers, index) for layers, index in decks if index + 1 < len(layers)]
            lifetimes = [
                (layers[index]["cloud_water"] + layers[index]["cloud_ice"]) / layers[index]["stratiform_production_1_s"] / 3600.0
                for layers, index in decks if layers[index]["stratiform_production_1_s"] > 0.0
            ]
            kinds = [layers[0]["convection"] for layers, _ in decks]
            detail += (
                f"; L decks at {median([layers[index]['height_m'] for layers, index in decks]):.0f} m, {median([layers[index]['temperature_k'] for layers, index in decks]):.1f} K, "
                f"optical depth {median([layers[index]['in_cloud_optical_depth'] for layers, index in decks]):.2f}; "
                f"into the deck layer: detrained {median([layers[index]['detrained_kg_m2_s'] for layers, index in decks]):.2e} and turbulent exchange across its base "
                f"{median([layers[index]['turbulent_exchange_kg_m2_s'] for layers, index in decks]):.2e} kg/(m^2 s); "
                f"convection none {kinds.count('none')}, shallow {kinds.count('shallow')}, deep {kinds.count('deep')}; "
                f"radiative heating in it {median([layers[index]['radiative_heating_k_d'] for layers, index in decks]):+.2f} K/d"
                + (f" and above it {median([layers[index + 1]['radiative_heating_k_d'] for layers, index in above]):+.2f} K/d, "
                   f"temperature step across its top {median([layers[index + 1]['temperature_k'] - layers[index]['temperature_k'] for layers, index in above]):+.2f} K" if above else "")
                + (f"; condensate lasts {median(lifetimes):.1f} h against its stratiform precipitation in {len(lifetimes)} of {len(decks)}" if lifetimes else "; no stratiform precipitation from the deck layer")
            )
        if sorted_classes["I"]:
            haze = [max(layers, key=lambda layer: layer["cloud_fraction"]) for layers in sorted_classes["I"]]
            detail += (
                f"; I haze at {median([layer['height_m'] for layer in haze]):.0f} m, {median([layer['temperature_k'] for layer in haze]):.1f} K, "
                f"saturation ratio {median([layer['saturation_ratio'] for layer in haze]):.3f}, ice {median([layer['cloud_ice'] for layer in haze]):.2e} kg/kg, "
                f"optical depth {median([layer['in_cloud_optical_depth'] for layer in haze]):.1e}"
            )
        if sorted_classes["F"]:
            fringe = [max(layers, key=lambda layer: layer["cloud_fraction"]) for layers in sorted_classes["F"]]
            detail += (
                f"; F cloudiest layer fraction {median([layer['cloud_fraction'] for layer in fringe]):.2f} at saturation ratio {median([layer['saturation_ratio'] for layer in fringe]):.3f}, "
                f"{median([layer['height_m'] for layer in fringe]):.0f} m"
            )
        if sorted_classes["O"]:
            detail += (
                f"; O layers with cloud {median([float(sum(layer['cloud_fraction'] > 0.05 for layer in layers)) for layers in sorted_classes['O']]):.0f}, "
                f"largest fraction {median([max(layer['cloud_fraction'] for layer in layers) for layers in sorted_classes['O']]):.2f}"
            )
        checks.append(check(f"{site}: overcast profiles", True, detail, note=True))

    overcast_total = sum(totals.values())
    checks.append(check(
        "overcast profiles by class",
        True,
        f"{overcast_total} overcast profiles: " + ", ".join(f"{name} {count} ({100.0 * count / overcast_total if overcast_total else 0.0:.1f} %)" for name, count in totals.items())
        + f"; L a saturated layer with in-cloud optical depth {visible_cloud_depth:g} or more, I the cloudiest layer below {ice_haze_below_k:g} K and saturated, "
        f"F no saturated layer, O the largest single fraction under {overlap_largest_fraction:g}; trace {path.name}",
        note=True,
    ))
    return report("deck", checks)


def season_months(rows: list[dict[str, float]]) -> list[list[dict[str, float]]]:
    start = rows[0]["time_s"]
    length = (rows[-1]["time_s"] - start) / 12.0
    months: list[list[dict[str, float]]] = [[] for _ in range(12)]
    for row in rows:
        months[min(int((row["time_s"] - start) / length), 11)].append(row)
    return months


def around(index: int) -> list[int]:
    return [(index + offset) % 12 for offset in (-1, 0, 1)]


def check_snow(args: argparse.Namespace) -> int:
    path = args.trace or latest_trace(column_probe_scenario, "column")
    sites = read_column_trace(path)
    checks: list[check] = []

    for site, every_row in sites.items():
        rows = last_year(every_row)
        days: dict[int, list[dict[str, float]]] = {}
        for row in rows:
            days.setdefault(int((row["time_s"] - 0.5 * row["span_s"]) // day_s), []).append(row)
        lying_days = sum(math.fsum(row.get("snow_depth_m", 0.0) for row in day) / len(day) >= lying_snow_depth_m for day in days.values())
        water = [row["snow_water_mm"] for row in rows]
        covered = [row for row in rows if "snow_depth_m" in row]

        months = season_months(rows)
        warmth = [weighted_mean(month, "screen_temperature_k") for month in months]
        coldest = min(range(12), key=lambda index: warmth[index])
        warmest = max(range(12), key=lambda index: warmth[index])
        winter_most = max(row["snow_water_mm"] for index in around(coldest) for row in months[index])
        summer_least = min(row["snow_water_mm"] for index in around(warmest) for row in months[index])

        detail = (
            f"{lying_days} days with a mean depth of {100.0 * lying_snow_depth_m:g} cm or more; snow water from {min(water):.1f} to {max(water):.1f} mm, "
            f"{winter_most:.1f} mm at most around the coldest month and {summer_least:.1f} mm at least around the warmest"
            + (f"; deepest {max(row['snow_depth_m'] for row in covered):.3f} m, density {min(row['snow_density_kg_m3'] for row in covered):.0f} to {max(row['snow_density_kg_m3'] for row in covered):.0f} kg/m^3, "
               f"snow surface {min(row['snow_temperature_k'] for row in covered):.1f} to {max(row['snow_temperature_k'] for row in covered):.1f} K, snow lying in {100.0 * len(covered) / len(rows):.1f} % of hours" if covered else "; no snow lay at any hour")
        )
        if site in snowy_sites:
            checks.append(check(f"{site}: seasonal snow", max(water) > 0.0 and winter_most > summer_least, detail))
        elif site in snowless_sites:
            checks.append(check(f"{site}: no snow", max(water) == 0.0, detail))
        else:
            checks.append(check(f"{site}: snow", True, detail, note=True))

    checks.append(check("trace", True, path.name, note=True))
    return report("snow", checks)


def chosen_sites(registry: dict, names: list[str] | None) -> list[dict]:
    by_name = {site["name"]: site for site in registry["sites"]}
    unknown = [name for name in names or [] if name not in by_name]
    if unknown:
        raise SystemExit(f"{reference.sites_path.name} has no site named {', '.join(unknown)}; it has {', '.join(by_name)}")
    return [by_name[name] for name in names] if names else registry["sites"]


def fetch_normals(args: argparse.Namespace) -> int:
    registry = reference.read_json(reference.sites_path)
    normals = reference.read_json(reference.normals_path) if reference.normals_path.exists() else {"elements": reference.normal_elements, "sites": {}}
    for site in chosen_sites(registry, args.site):
        station, elements = reference.site_normals(site)
        elements["cloud_cover"] = reference.cloud_cover(site, station)
        site["station"] = station
        normals["sites"][site["name"]] = {element: elements[element] for element in reference.normal_elements}
        gaps = [element for element, entry in elements.items() if "gap" in entry]
        print(f"fetched {site['name']}: {station['name']} ({station['wmo_number']}), {len(elements) - len(gaps)} elements" + (f", gaps: {', '.join(gaps)}" if gaps else ""))
    reference.write_json(reference.sites_path, registry)
    reference.write_json(reference.normals_path, normals)
    print(f"wrote {reference.sites_path} and {reference.normals_path}")
    return 0


def fetch_sites(args: argparse.Namespace) -> int:
    registry = reference.read_json(reference.sites_path)
    sites = chosen_sites(registry, args.site)
    unplaced = [site["name"] for site in sites if "station" not in site]
    if unplaced:
        raise SystemExit(f"no station is recorded for {', '.join(unplaced)}; run fetch-normals for them first")
    land = reference.read_rings(reference.surface_layers["land_fraction"])
    arcs = reference.coast_arcs(land[0])
    shelf_arcs = reference.coast_arcs(reference.read_rings(reference.surface_layers["ice_shelf_fraction"])[0])
    grid = reference.etopo_grid()
    for site in sites:
        station = site["station"]
        site["geography"] = {
            "latitude_deg": station["latitude_deg"],
            "longitude_deg": station["longitude_deg"],
            **reference.site_geography(station["latitude_deg"], station["longitude_deg"], arcs, shelf_arcs, land, grid),
        }
        coast = site["geography"]["coast"]
        relief = site["geography"]["relief"]
        print(f"measured {site['name']}: coast {coast['distance_km']} km toward {coast['direction_deg']} deg, relief {relief['range_m']:.0f} m within {relief['radius_km']:.0f} km")
    reference.write_json(reference.sites_path, registry)
    print(f"wrote {reference.sites_path}")
    return 0


def fetch_bands(args: argparse.Namespace) -> int:
    reference.write_json(reference.bands_path, reference.latitude_bands())
    print(f"wrote {reference.bands_path}")
    return 0


def fetch_surface(args: argparse.Namespace) -> int:
    reference.write_json(reference.surface_path, reference.surface_map())
    print(f"wrote {reference.surface_path}")
    return 0


def is_sourced(entry: dict) -> bool:
    return bool(entry.get("source")) and bool(entry.get("retrieved_utc"))


def is_monthly(entry: dict) -> bool:
    values = entry.get("monthly", [])
    return len(values) == 12 and all(isinstance(value, (int, float)) for value in values) and entry.get("kind") in ("published", "computed") and bool(entry.get("period"))


def cell_areas(grid: dict) -> list[float]:
    step = 180.0 / grid["lat_cells"]
    return [reference.sine_span(grid["north_deg"] - step * (row + 1), grid["north_deg"] - step * row) for row in range(grid["lat_cells"])]


def cell_at(grid: dict, latitude: float, longitude: float) -> tuple[int, int]:
    return (
        int((grid["north_deg"] - latitude) * grid["lat_cells"] / 180.0),
        int((longitude - grid["west_deg"]) * grid["lon_cells"] / 360.0),
    )


def global_share(surface: dict, field: str) -> float:
    areas = cell_areas(surface["grid"])
    return math.fsum(area * math.fsum(row) for area, row in zip(areas, surface["fields"][field])) / (math.fsum(areas) * surface["grid"]["lon_cells"])


def mean_land_height(surface: dict) -> float:
    areas = cell_areas(surface["grid"])
    land = surface["fields"]["land_fraction"]
    height = surface["fields"]["land_height_m"]
    lifted = math.fsum(area * share * high for area, shares, heights in zip(areas, land, height) for share, high in zip(shares, heights) if high is not None)
    return lifted / math.fsum(area * math.fsum(shares) for area, shares in zip(areas, land))


def within(value: float, bounds: tuple[float, float]) -> bool:
    return bounds[0] <= value <= bounds[1]


def check_data(args: argparse.Namespace) -> int:
    checks: list[check] = []
    registry = reference.read_json(reference.sites_path)
    normals = reference.read_json(reference.normals_path)
    bands = reference.read_json(reference.bands_path)
    surface = reference.read_json(reference.surface_path)

    complete = 0
    gaps = 0
    for site in registry["sites"]:
        name = site["name"]
        station = site.get("station", {})
        geography = site.get("geography", {})
        placed = is_sourced(station) and all(key in station for key in ("name", "wmo_number", "latitude_deg", "longitude_deg", "elevation_m"))
        measured = (
            all(is_sourced(geography.get(part, {})) and bool(geography[part].get("measured_from")) for part in ("coast", "relief"))
            and geography.get("latitude_deg") == station.get("latitude_deg")
            and geography.get("longitude_deg") == station.get("longitude_deg")
        )
        entries = normals["sites"].get(name, {})
        held = [element for element in reference.normal_elements if is_monthly(entries.get(element, {})) and is_sourced(entries[element])]
        named = [element for element in reference.normal_elements if entries.get(element, {}).get("gap") and is_sourced(entries[element])]
        loose = [element for element in reference.normal_elements if element not in held and element not in named]
        complete += len(held)
        gaps += len(named)
        checks.append(check(
            name,
            placed and measured and not loose,
            f"{station.get('name', 'no station')} ({station.get('wmo_number', '-')}); {len(held)} elements of 12 months"
            + (f"; gaps: {', '.join(named)}" if named else "")
            + (f"; neither complete nor a named gap: {', '.join(loose)}" if loose else "")
            + ("" if placed else "; the station record is incomplete or unsourced")
            + ("" if measured else "; the local geography is missing, unsourced or measured somewhere else"),
        ))
    checks.append(check(
        "station normals",
        all(item.passed for item in checks),
        f"{len(registry['sites'])} sites, {complete} site-elements complete for 12 months and {gaps} named gaps, every one with its source",
    ))

    trace = trace_sites(read_trace(latest_trace(sun_probe_scenarios[0])))
    apart = {
        site["name"]: max(abs(trace[site["name"]][0] - site["station"]["latitude_deg"]), abs(angle_difference(trace[site["name"]][1], site["station"]["longitude_deg"])))
        for site in registry["sites"]
        if site["name"] in trace and "station" in site
    }
    unmatched = sorted(set(trace) ^ {site["name"] for site in registry["sites"]})
    checks.append(check(
        "the scene's sites are the stations",
        not unmatched and len(apart) == len(trace) and max(apart.values()) <= coordinate_tolerance_deg,
        f"{len(apart)} sites in the newest {sun_probe_scenarios[0]} trace, farthest {max(apart.values()):.6f} deg from its station (tolerance {coordinate_tolerance_deg} deg)"
        + (f"; in one and not the other: {', '.join(unmatched)}" if unmatched else ""),
    ))

    rows = bands["rows"]
    joined = [row["south_deg"] for row in rows] == [south for south, _ in reference.band_edges()] and [row["north_deg"] for row in rows] == [north for _, north in reference.band_edges()]
    filled = all(isinstance(row[quantity][season], (int, float)) for row in rows for quantity in ("temperature_c", "precipitation_mm_per_day") for season in reference.seasons)
    checks.append(check(
        "latitude bands",
        joined and filled and is_sourced(bands["temperature"]) and is_sourced(bands["precipitation"]) and abs(math.fsum(row["area_weight"] for row in rows) - 1.0) < 1e-5,
        f"{len(rows)} bands, temperature for {bands['temperature']['period']} and precipitation for {bands['precipitation']['period']}, each for the year and two seasons",
    ))
    temperature = math.fsum(row["area_weight"] * row["temperature_c"]["year"] for row in rows) + 273.15
    precipitation = math.fsum(row["area_weight"] * row["precipitation_mm_per_day"]["year"] for row in rows)
    checks.append(check(
        "the observed bands lie inside criterion 5's global ranges",
        within(temperature, global_temperature_range_k) and within(precipitation, global_precipitation_range_mm_per_day),
        f"area-weighted annual mean {temperature:.2f} K (range {global_temperature_range_k[0]:g} to {global_temperature_range_k[1]:g}) and "
        f"{precipitation:.3f} mm a day (range {global_precipitation_range_mm_per_day[0]:g} to {global_precipitation_range_mm_per_day[1]:g})",
    ))

    grid = surface["grid"]
    shaped = all(len(rows_of) == grid["lat_cells"] and all(len(row) == grid["lon_cells"] for row in rows_of) for rows_of in surface["fields"].values())
    checks.append(check(
        "surface map",
        shaped and all(is_sourced(source) for source in surface["sources"].values()),
        f"{grid['lon_cells']} by {grid['lat_cells']} cells, fields {', '.join(surface['fields'])}",
    ))
    land = global_share(surface, "land_fraction")
    ice = global_share(surface, "glaciated_fraction") + global_share(surface, "ice_shelf_fraction")
    height = mean_land_height(surface)
    row, column = cell_at(grid, registry_site(registry, "Vostok")["station"]["latitude_deg"], registry_site(registry, "Vostok")["station"]["longitude_deg"])
    vostok = surface["fields"]["land_height_m"][row][column]
    sheets = {name: surface["fields"]["glaciated_fraction"][cell_at(grid, *where)[0]][cell_at(grid, *where)[1]] for name, where in ice_sheet_cells.items()}
    checks.append(check(
        "the map is the Earth",
        within(land, land_share_range) and within(ice, ice_share_range) and within(height, land_height_range_m) and within(vostok, vostok_height_range_m) and min(sheets.values()) >= 0.99,
        f"land {100.0 * land:.2f} % of the globe (expected {100.0 * land_share_range[0]:g} to {100.0 * land_share_range[1]:g}), lakes {100.0 * global_share(surface, 'lake_fraction'):.2f} %, "
        f"ice on land and ice shelves {100.0 * ice:.2f} % (expected {100.0 * ice_share_range[0]:g} to {100.0 * ice_share_range[1]:g}), "
        f"mean land height {height:.0f} m (expected {land_height_range_m[0]:g} to {land_height_range_m[1]:g}), "
        f"Vostok's cell {vostok:.0f} m (expected {vostok_height_range_m[0]:g} to {vostok_height_range_m[1]:g}), "
        + ", ".join(f"{name} {100.0 * share:.0f} % ice" for name, share in sheets.items()),
    ))

    written = read_planet(earth_planet_path).get("Surface", {})
    expected = reference.planet_surface_lines(surface, reference.model_columns, reference.model_rows)[1:]
    checks.append(check(
        "earth.planet carries the map as planet-surface reduces it",
        {key.strip(): value.strip() for key, value in (line.split("=", 1) for line in expected)} == written,
        f"[Surface] of {earth_planet_path.name}: {written.get('columns', '-')} by {written.get('rows', '-')} cells; rewrite it with weather_probe.py planet-surface when the map or the reduction changes",
    ))

    columns = registry.get("test_columns", [])
    sea_fields = ("land_fraction", "lake_fraction", "glaciated_fraction", "ice_shelf_fraction")
    covered = {
        column["name"]: max(surface["fields"][field][cell_at(grid, column["latitude_deg"], column["longitude_deg"])[0]][cell_at(grid, column["latitude_deg"], column["longitude_deg"])[1]] for field in sea_fields)
        for column in columns
    }
    sea_trace = trace_sites(read_trace(latest_trace(sea_probe_scenario)))
    placed = {
        column["name"]: max(abs(sea_trace[column["name"]][0] - column["latitude_deg"]), abs(angle_difference(sea_trace[column["name"]][1], column["longitude_deg"])))
        for column in columns
        if column["name"] in sea_trace
    }
    checks.append(check(
        "the sea test columns lie on open sea",
        len(columns) == 2 and all(column.get("surface") == "sea" and column.get("chosen_by") and is_sourced(column) for column in columns)
        and max(covered.values(), default=1.0) == 0.0 and len(placed) == len(columns) and set(sea_trace) == set(covered) and max(placed.values(), default=1.0) <= coordinate_tolerance_deg,
        ", ".join(f"{name}: land, lake and ice cover of its map cell {share:g}" for name, share in covered.items())
        + f"; the newest {sea_probe_scenario} trace places {len(placed)} of them, farthest {max(placed.values(), default=float('nan')):.6f} deg from the record",
    ))

    thermodynamics = reference.read_json(reference.thermodynamics_path)
    tables = thermodynamics["tables"]
    water = tables["saturation_over_water"]["values"]
    ice = tables["saturation_over_ice"]["values"]
    worst_fit = max(abs(6.112 * math.exp(17.67 * row["celsius"] / (row["celsius"] + 243.5)) / row["pressure"] - 1.0) for row in water)
    worst_ice_fit = max(
        abs(math.exp(9.550426 - 5723.265 / kelvin + 3.53068 * math.log(kelvin) - 0.00728332 * kelvin) / (100.0 * row["pressure"]) - 1.0)
        for row in ice
        for kelvin in (row["celsius"] + 273.15,)
    )
    checks.append(check(
        "saturation tables",
        all(is_sourced(table) and table.get("unit") == "mb" for table in tables.values())
        and [row["celsius"] for row in water] == list(range(-40, 50, 10))
        and [row["celsius"] for row in ice] == list(range(-40, 10, 10))
        and worst_fit <= saturation_tolerance
        and worst_ice_fit <= saturation_tolerance,
        f"{len(water)} values over water from -40 to +40 C and {len(ice)} over ice, each table with its source; the liquid formula is within {100.0 * worst_fit:.2f} % of its table "
        f"and the ice formula within {100.0 * worst_ice_fit:.2f} % (criterion 2 allows {100.0 * saturation_tolerance:g} %)",
    ))

    model = reference.read_json(reference.column_model_path)
    entries = [*thermodynamics["formulas"], *thermodynamics["constants"], *model["schemes"], *model["constants"]]
    unsourced = [entry.get("member") or entry.get("function") or entry.get("name") for entry in entries if not entry.get("source")]
    unlabelled = [entry.get("member") or entry.get("function") or entry.get("name") for entry in entries if entry.get("status") not in provenance_statuses]
    counts = {status: sum(1 for entry in entries if entry.get("status") == status) for status in provenance_statuses}
    probe_state_described = all(model["probe_state"].get(part) for part in ("surface_pressure", "temperature", "humidity", "wind", "rates_of_change"))
    checks.append(check(
        "model provenance",
        not unsourced and not unlabelled and probe_state_described and len(model["constants"]) > 0 and len(model["schemes"]) > 0,
        f"{len(thermodynamics['formulas'])} formulas, {len(model['schemes'])} schemes and {len(thermodynamics['constants']) + len(model['constants'])} constants, each with a source; "
        + ", ".join(f"{count} {status}" for status, count in counts.items())
        + (f"; without a source: {', '.join(unsourced)}" if unsourced else "")
        + (f"; without a known status: {', '.join(unlabelled)}" if unlabelled else ""),
    ))
    return report("data", checks)


def registry_site(registry: dict, name: str) -> dict:
    return next(site for site in registry["sites"] if site["name"] == name)


def koppen(temperature: list[float], precipitation: list[float] | None) -> str | None:
    april_to_september = (3, 4, 5, 6, 7, 8)
    october_to_march = (9, 10, 11, 0, 1, 2)
    summer, winter = april_to_september, october_to_march
    if math.fsum(temperature[month] for month in summer) < math.fsum(temperature[month] for month in winter):
        summer, winter = winter, summer
    annual_temperature = math.fsum(temperature) / 12.0
    hottest = max(temperature)
    coldest = min(temperature)

    if precipitation is None:
        if hottest > 10.0 or 2.0 * annual_temperature + 28.0 > 0.0:
            return None
        return "ET" if hottest > 0.0 else "EF"

    annual = math.fsum(precipitation)
    in_summer = math.fsum(precipitation[month] for month in summer)
    in_winter = math.fsum(precipitation[month] for month in winter)
    threshold = 2.0 * annual_temperature + (0.0 if in_winter >= 0.7 * annual else 28.0 if in_summer >= 0.7 * annual else 14.0)
    if annual < 10.0 * threshold:
        return ("BW" if annual < 5.0 * threshold else "BS") + ("h" if annual_temperature >= 18.0 else "k")
    if coldest >= 18.0:
        driest = min(precipitation)
        return "Af" if driest >= 60.0 else "Am" if driest >= 100.0 - annual / 25.0 else "Aw"
    if hottest <= 10.0:
        return "ET" if hottest > 0.0 else "EF"

    dry_summer = min(precipitation[month] for month in summer) < min(40.0, max(precipitation[month] for month in winter) / 3.0)
    dry_winter = min(precipitation[month] for month in winter) < max(precipitation[month] for month in summer) / 10.0
    if dry_summer and dry_winter:
        dry_summer = in_summer < in_winter
        dry_winter = not dry_summer
    warm_months = sum(1 for value in temperature if value > 10.0)
    return (
        ("C" if coldest > 0.0 else "D")
        + ("s" if dry_summer else "w" if dry_winter else "f")
        + ("a" if hottest >= 22.0 else "b" if warm_months >= 4 else "d" if coldest < -38.0 else "c")
    )


def check_koppen(args: argparse.Namespace) -> int:
    registry = reference.read_json(reference.sites_path)
    normals = reference.read_json(reference.normals_path)
    checks: list[check] = []
    first_letters = 0
    for site in registry["sites"]:
        entries = normals["sites"][site["name"]]
        temperature = entries["mean_temperature_c"].get("monthly")
        precipitation = entries["precipitation_mm"].get("monthly")
        expected = site["climate"]
        found = koppen(temperature, precipitation) if temperature else None
        if found is None:
            checks.append(check(site["name"], False, f"cannot be classed without {'precipitation' if temperature else 'a mean temperature'}; the goal record has {expected}"))
            continue
        first_letters += found[0] == expected[0]
        checks.append(check(
            site["name"],
            found[:2] == expected[:2],
            f"{found} from the normals, {expected} in the goal record"
            + ("; the third letter differs, which criterion 7 does not compare" if found[:2] == expected[:2] and found != expected else "")
            + ("" if precipitation else "; classed from temperature alone, which is enough for an ice climate"),
        ))
    matched = sum(1 for item in checks if item.passed)
    checks.append(check(
        "classes from the normals against the goal record",
        matched == len(checks),
        f"{matched} of {len(checks)} sites match on the first two letters and {first_letters} on the first; rules of Peel, Finlayson and McMahon (2007)",
    ))
    return report("koppen", checks)


def shade(share: float) -> bytes:
    position = min(max(share, 0.0), 1.0) * (len(ramp) - 1)
    lower = min(int(position), len(ramp) - 2)
    return bytes(round(low + (high - low) * (position - lower)) for low, high in zip(bytes.fromhex(ramp[lower]), bytes.fromhex(ramp[lower + 1])))


def png_chunk(kind: bytes, payload: bytes) -> bytes:
    return struct.pack(">I", len(payload)) + kind + payload + struct.pack(">I", zlib.crc32(kind + payload))


def write_map_png(rows: list[list[float | None]], out: Path, field: str, low: float | None = None, high: float | None = None) -> str:
    held = [value for row in rows for value in row if value is not None]
    low = min(held) if low is None else low
    high = max(held) if high is None else high
    if high <= low:
        raise SystemExit(f"{field} runs from {low} to {high}, which leaves nothing to shade")

    scale = max(1, 1440 // len(rows[0]))
    width = len(rows[0]) * scale
    blank = bytes.fromhex(surface_colour)
    lines = []
    for row in rows:
        line = b"".join((blank if value is None else shade((value - low) / (high - low))) * scale for value in row)
        lines.extend([line] * scale)
    lines.extend([blank * width] * (2 * scale))
    lines.extend([b"".join(shade(column / (width - 1)) for column in range(width))] * (4 * scale))

    packed = zlib.compress(b"".join(b"\x00" + line for line in lines), 9)
    header = struct.pack(">IIBBBBB", width, len(lines), 8, 2, 0, 0, 0)
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_bytes(b"\x89PNG\r\n\x1a\n" + png_chunk(b"IHDR", header) + png_chunk(b"IDAT", packed) + png_chunk(b"IEND", b""))
    return f"wrote {out}: {field}, {width} by {len(lines)} pixels, north at the top; the strip under the map runs from {low:g} on the left to {high:g} on the right, and cells with no value are left blank"


def render_map(args: argparse.Namespace) -> int:
    document = reference.read_json(args.file)
    if args.field not in document["fields"]:
        raise SystemExit(f"{args.file.name} has no field {args.field}; it has {', '.join(document['fields'])}")
    print(write_map_png(document["fields"][args.field], args.out, args.field, args.low, args.high))
    return 0


def model_display_rows(values: dict[tuple[int, int], float], columns: int, rows: int) -> list[list[float | None]]:
    half = columns // 2
    return [[values.get((row, (column + half) % columns)) for column in range(columns)] for row in reversed(range(rows))]


def band_mean(profile: list[tuple[float, float]], south: float, north: float, row_height: float) -> float:
    weights = []
    for latitude, value in profile:
        low = max(latitude - row_height / 2.0, south)
        high = min(latitude + row_height / 2.0, north)
        if high > low:
            weights.append((math.sin(math.radians(high)) - math.sin(math.radians(low)), value))
    return math.fsum(weight * value for weight, value in weights) / math.fsum(weight for weight, _ in weights)


def year_part(time_s: float, span_s: float, year_s: float) -> int:
    middle = time_s - span_s / 2.0
    return int(math.floor((middle % year_s) / (year_s / year_parts))) % year_parts


def site_cell(site: dict, columns: int, rows: int) -> tuple[int, int]:
    latitude = site["station"]["latitude_deg"]
    longitude = site["station"]["longitude_deg"] % 360.0
    return min(int((latitude + 90.0) / (180.0 / rows)), rows - 1), min(int(longitude / (360.0 / columns)), columns - 1)


ice_sheet_columns = [
    ("skin_temperature_k", "skin K"),
    ("daily_skin_range_k", "range K"),
    ("skin_over_pack_k", "snow-pack K"),
    ("screen_temperature_k", "screen K"),
    ("surface_sunlight_w_m2", "sun"),
    ("surface_longwave_down_w_m2", "LW down"),
    ("surface_longwave_up_w_m2", "LW up"),
    ("sensible_w_m2", "sensible"),
    ("latent_w_m2", "latent"),
    ("ground_w_m2", "ground"),
]


def ice_sheet_groups(rows: list[dict[str, float]], high_m: float) -> list[tuple[str, list[dict[str, float]]]]:
    ice = [row for row in rows if row["land_ice"] == 1.0]
    groups = []
    for label, north in (("north", True), ("south", False)):
        side = [row for row in ice if (row["latitude_deg"] > 0.0) == north]
        groups.append((f"{label} land ice", side))
        groups.append((f"{label} land ice above {high_m:.0f} m", [row for row in side if row["height_m"] > high_m]))
    return [(label, members) for label, members in groups if members]


def ice_sheet_map(trace: Path | None) -> Path:
    if trace is None:
        return latest_trace("climate_run/earth", "map")
    return trace if trace.name.endswith(".map.csv") else trace_beside(trace, "map")


def check_ice_sheet(args: argparse.Namespace) -> int:
    map_path = ice_sheet_map(args.trace)
    parts = map_parts(map_path)
    if not parts or "land_ice" not in parts[0][0]:
        raise SystemExit(f"{map_path.name} has no surface energy columns; it was written before the map trace carried them (stage 5, second task)")
    print(f"{map_path.parent.name}/{map_path.name}: cos-weighted means over each part of the year; the skin is the cell's radiating skin over its bare and snow tiles, and snow-pack is the snow tile's skin less its pack; the energy terms are W/m^2, sensible and latent leave the surface, latent at the heat of vaporisation the air receives, and the ground term is what the ground stores keep: sunlight plus longwave down less longwave up, sensible and latent")
    print("part ending  group                                cells  " + "  ".join(f"{title:>11}" for _, title in ice_sheet_columns))
    for rows in parts:
        ending_d = rows[0]["time_s"] / day_s
        for label, members in ice_sheet_groups(rows, args.high):
            values = "  ".join(f"{cos_mean(members, column):11.2f}" for column, _ in ice_sheet_columns)
            print(f"{ending_d:9.2f} d  {label:<35}  {len(members):5d}  {values}")
        ice = [row for row in rows if row["land_ice"] == 1.0]
        if ice:
            coldest = min(ice, key=lambda row: row["skin_temperature_k"])
            widest = max(ice, key=lambda row: row["daily_skin_range_k"])
            wide = sum(1 for row in ice if row["daily_skin_range_k"] > args.wide)
            print(f"{'':12} coldest land-ice skin {coldest['skin_temperature_k']:.2f} K at {coldest['latitude_deg']:.2f}, {coldest['longitude_deg']:.2f} ({coldest['height_m']:.0f} m); widest daily range {widest['daily_skin_range_k']:.2f} K at {widest['latitude_deg']:.2f}, {widest['longitude_deg']:.2f} ({widest['height_m']:.0f} m); {wide} cells over {args.wide:g} K")
    return 0


def prata_clear_sky(screen_k: float, vapour_pressure_hpa: float) -> float:
    water_cm = prata_precipitable_water_cm * vapour_pressure_hpa / screen_k
    emissivity = 1.0 - (1.0 + water_cm) * math.exp(-math.sqrt(1.2 + 3.0 * water_cm))
    return emissivity * stefan_boltzmann * screen_k ** 4


def brutsaert_clear_sky(screen_k: float, vapour_pressure_hpa: float) -> float:
    return 1.24 * (vapour_pressure_hpa / screen_k) ** (1.0 / 7.0) * stefan_boltzmann * screen_k ** 4


def with_prata(row: dict[str, float]) -> dict[str, float]:
    return {
        **row,
        "prata_w_m2": prata_clear_sky(row["screen_temperature_k"], row["air_vapour_pressure_hpa"]),
        "brutsaert_w_m2": brutsaert_clear_sky(row["screen_temperature_k"], row["air_vapour_pressure_hpa"]),
    }


def screen_gap(rows: list[dict[str, float]], reference: str) -> tuple[float, int]:
    if not rows:
        return float("nan"), 0
    return cos_mean(rows, "clear_surface_longwave_down_w_m2") - cos_mean(rows, reference), len(rows)


def longwave_trace(given: Path | None) -> Path:
    climate_path = given or latest_trace("climate_run/earth", "climate")
    return climate_path if climate_path.name.endswith(".climate.csv") else trace_beside(climate_path, "climate")


def part_of_year(rows: list[dict[str, float]], year_s: float) -> int:
    return year_part(rows[0]["time_s"], rows[0]["span_s"], year_s)


def last_year_parts(map_path: Path, year_s: float) -> list[list[dict[str, float]]]:
    parts = map_parts(map_path)
    end_s = parts[-1][0]["time_s"]
    return [rows for rows in parts if rows[0]["time_s"] > end_s - year_s + whole_map_slack_s]


def screen_ratio(rows: list[dict[str, float]]) -> tuple[float, int]:
    if not rows:
        return float("nan"), 0
    return cos_mean(rows, "clear_surface_longwave_down_w_m2") / cos_mean(rows, "prata_w_m2"), len(rows)


def band_split_line(label: str, rows: list[dict[str, float]]) -> str:
    if not rows:
        return f"{label:<22} no rows"
    allsky = cos_mean(rows, "surface_longwave_down_w_m2")
    clear = cos_mean(rows, "clear_surface_longwave_down_w_m2")
    dry = cos_mean(rows, "dry_surface_longwave_down_w_m2")
    prata = cos_mean(rows, "prata_w_m2")
    return (
        f"{label:<22} all-sky {allsky:7.1f}  clear {clear:7.1f}  dry gas {dry:7.1f}  cloud {allsky - clear:6.1f}  vapour {clear - dry:6.1f}  "
        f"Prata {prata:7.1f}  clear/Prata {clear / prata:5.3f}  screen {cos_mean(rows, 'screen_temperature_k'):6.1f} K  e {cos_mean(rows, 'air_vapour_pressure_hpa'):6.2f} hPa  "
        f"column vapour {cos_mean(rows, 'vapour_mm') if 'vapour_mm' in rows[0] else float('nan'):6.2f} mm"
    )


def check_longwave(args: argparse.Namespace) -> int:
    climate_path = longwave_trace(args.trace)
    year_s = orbital_period_s(read_planet(args.planet))
    label =f"{climate_path.parent.name}/{climate_path.name.split('.')[0]}"
    climate = [with_prata(row) for row in read_numeric_trace(climate_path)]
    if not climate or "clear_surface_longwave_down_w_m2" not in climate[0]:
        raise SystemExit(f"{label} has no clear-sky or dry-gas longwave columns; it was written before stage 5's fourth task")
    print(
        f"{label}: surface longwave down split into its dry-gas, vapour and cloud parts (W/m^2, cos-weighted). Clear is the gas alone, dry gas is the gas with its vapour removed; "
        f"cloud = all-sky less clear and vapour = clear less dry gas. Prata (1996) is the clear-sky flux of a screen temperature and vapour pressure, "
        f"here the model's screen temperature with its lowest layer's vapour pressure, used as a reference only"
    )
    end_s = climate[-1]["time_s"]
    year_rows = [row for row in climate if row["time_s"] > end_s - year_s]
    windows = {
        f"first {early_days:g} days": [row for row in climate if row["time_s"] <= early_days * day_s],
        "year": year_rows,
        "dec-feb": [row for row in year_rows if year_part(row["time_s"], row["span_s"], year_s) in (11, 0, 1)],
        "jun-aug": [row for row in year_rows if year_part(row["time_s"], row["span_s"], year_s) in (5, 6, 7)],
    }
    for window, rows in windows.items():
        print(f"-- {window}")
        for south, north in longwave_bands:
            print("   " + band_split_line(f"{south:+.0f} to {north:+.0f}", [row for row in rows if south <= row["latitude_deg"] < north]))
        print("   " + band_split_line("globe", rows))

    checks: list[check] = []
    early = windows[f"first {early_days:g} days"]
    early_cold, early_cold_count = screen_ratio([row for row in early if row["screen_temperature_k"] < cold_screen_k])
    early_warm, early_warm_count = screen_ratio([row for row in early if row["screen_temperature_k"] > warm_screen_k])
    checks.append(check(
        f"the first {early_days:g} days, before the polar columns settle: clear-sky down over Prata by zonal row and day",
        True,
        f"screen under {cold_screen_k:g} K {early_cold:.3f} over {early_cold_count} row-days; over {warm_screen_k:g} K {early_warm:.3f} over {early_warm_count} row-days",
        note=True,
    ))

    map_path = trace_beside(climate_path, "map")
    parts = [[with_prata(row) for row in rows] for rows in last_year_parts(map_path, year_s)]
    cells = [row for rows in parts for row in rows]
    cold_cells = [row for row in cells if row["screen_temperature_k"] < cold_screen_k]
    middle_cells = [row for row in cells if cold_screen_k <= row["screen_temperature_k"] <= warm_screen_k]
    warm_cells = [row for row in cells if row["screen_temperature_k"] > warm_screen_k]
    cold, cold_count = screen_ratio(cold_cells)
    warm, warm_count = screen_ratio(warm_cells)
    warm_gap, _ = screen_gap(warm_cells, "prata_w_m2")
    middle_gap, middle_count = screen_gap(middle_cells, "prata_w_m2")
    warm_agrees = abs(warm_gap) <= prata_level_limit_w_m2
    middle_agrees = abs(middle_gap) <= prata_level_limit_w_m2
    cold_holds = cold >= 1.0 - cold_deficit_limit
    checks.append(check(
        f"clear-sky down within {prata_level_limit_w_m2:g} W/m^2 of Prata where the screen is over {warm_screen_k:g} K, by cell and part of the last year",
        warm_agrees,
        f"clear less Prata {warm_gap:+.2f} W/m^2 (clear/Prata {warm:.3f}) over {warm_count} cell-months",
    ))
    checks.append(check(
        f"clear-sky down within {prata_level_limit_w_m2:g} W/m^2 of Prata where the screen is {cold_screen_k:g} to {warm_screen_k:g} K, by cell and part of the last year",
        middle_agrees,
        f"clear less Prata {middle_gap:+.2f} W/m^2 over {middle_count} cell-months",
    ))
    checks.append(check(
        "clear-sky down against Brutsaert (1975), for information",
        True,
        " ".join(
            f"{label} {screen_gap(rows, 'brutsaert_w_m2')[0]:+.2f} W/m^2;"
            for label, rows in ((f"screen over {warm_screen_k:g} K", warm_cells), (f"{cold_screen_k:g} to {warm_screen_k:g} K", middle_cells), (f"under {cold_screen_k:g} K", cold_cells))
        ),
        note=True,
    ))
    checks.append(check(
        f"clear-sky down no more than {cold_deficit_limit:.0%} under Prata where the screen is under {cold_screen_k:g} K, by cell and part of the last year",
        cold_holds,
        f"clear/Prata {cold:.3f} over {cold_count} cell-months",
    ))
    checks.append(check(
        f"clear/Prata where the screen is under {cold_screen_k:g} K within {cold_warm_ratio_gap:g} of clear/Prata where it is over {warm_screen_k:g} K, by cell and part of the last year",
        abs(cold - warm) <= cold_warm_ratio_gap,
        f"under {cold_screen_k:g} K {cold:.3f}, over {warm_screen_k:g} K {warm:.3f}, gap {abs(cold - warm):.3f}",
    ))
    if warm_agrees and not cold_holds:
        verdict = "the scheme matches the reference in warm air and falls short of it in cold air: the published scheme is too transparent in cold air (the stopping rule)"
    elif warm_agrees:
        verdict = "the clear sky matches the reference in warm and cold air: look at cloud and the polar column's heat budget"
    else:
        verdict = "the clear sky departs from the reference in warm air too: the comparison does not single out cold air"
    checks.append(check("verdict", True, verdict, note=True))

    print("-- regions by part of the last year (W/m^2 unless stated)")
    print(f"{'part':>4}  {'region':<20} {'cells':>5}  " + "  ".join(f"{title:>9}" for _, title in longwave_region_columns))
    for rows in parts:
        part = part_of_year(rows, year_s)
        if part not in args.parts:
            continue
        for region, member in longwave_regions:
            members = [row for row in rows if member(row)]
            if members:
                values = "  ".join(f"{cos_mean(members, column):9.2f}" for column, _ in longwave_region_columns)
                print(f"{part + 1:4d}  {region:<20} {len(members):5d}  {values}")

    heating_path = trace_beside(climate_path, "heating")
    heating = read_numeric_trace(heating_path) if heating_path.exists() else []
    if heating and "dry_depth" in heating[0]:
        print(f"-- polar winter columns from {heating_path.name}, poleward of {args.polar:g} deg, by layer (depths are each layer's own, grid means; the gas depths are -ln of the layer's Planck-weighted mean transmittance, diffusivity included)")
        for hemisphere, months in (("north", (11, 0, 1)), ("south", (5, 6, 7))):
            picked = [
                row for row in heating
                if row["time_s"] > end_s - year_s + whole_map_slack_s
                and year_part(row["time_s"], year_s / year_parts, year_s) in months
                and (row["latitude_deg"] >= args.polar if hemisphere == "north" else row["latitude_deg"] <= -args.polar)
            ]
            print(f"   {hemisphere}, parts {', '.join(str(month + 1) for month in months)}: {len(picked)} rows")
            print(f"   {'sigma':>6}  " + "  ".join(f"{title:>10}" for _, title in polar_column_columns))
            for layer in sorted({int(row["layer"]) for row in picked}):
                members = [row for row in picked if int(row["layer"]) == layer]
                values = "  ".join(f"{cos_mean(members, column):10.4g}" for column, _ in polar_column_columns)
                print(f"   {members[0]['sigma']:6.3f}  {values}")
    else:
        checks.append(check("polar winter columns", True, f"{heating_path.name} is missing or has no optical depth columns", note=True))
    return report("longwave", checks)


cloud_levels = (("low", cloud_low_top_sigma, 1.0), ("middle", cloud_high_base_sigma, cloud_low_top_sigma), ("high", 0.0, cloud_high_base_sigma))
cloud_phase_columns = tuple(zip(cloud_phase_column_names, ("ice top", "liquid top", "ice surface", "liquid surface")))


def cloud_level_index(sigma: float) -> int:
    return next(index for index, (_, upper, lower) in enumerate(cloud_levels) if upper < sigma <= lower)


def zonal_surface_pressure_pa(map_path: Path, year_s: float) -> dict[float, float]:
    if not map_path.exists():
        return {}
    maps = whole_maps(map_path, year_s)
    if not maps:
        return {}
    rows: dict[float, list[dict[str, float]]] = {}
    for cell in maps[-1]:
        rows.setdefault(cell["latitude_deg"], []).append(cell)
    return {latitude: 100.0 * math.fsum(cell["surface_pressure_hpa"] for cell in cells) / len(cells) for latitude, cells in rows.items()}


def cloud_layer_rows(heating: list[dict[str, float]], surface_pa: dict[float, float]) -> list[dict[str, float]]:
    sigmas = sorted({row["sigma"] for row in heating}, reverse=True)
    thickness = dict(zip(sigmas, layer_thickness(sigmas)))
    layers = []
    for row in heating:
        mass = thickness[row["sigma"]] * surface_pa.get(row["latitude_deg"], reference_surface_hpa * 100.0) / earth_gravity_m_s2
        fraction = row["cloud_fraction"]
        clouded = fraction >= cloud_least_fraction
        condensate = row["cloud_ice"] + row["cloud_water"]
        layers.append({
            **row,
            "level": cloud_level_index(row["sigma"]),
            "ice_path_g_m2": 1000.0 * row["cloud_ice"] * mass,
            "liquid_path_g_m2": 1000.0 * row["cloud_water"] * mass,
            "in_cloud_ice_path_g_m2": 1000.0 * row["cloud_ice"] * mass / fraction if clouded else math.nan,
            "in_cloud_liquid_path_g_m2": 1000.0 * row["cloud_water"] * mass / fraction if clouded else math.nan,
            "emissivity": 1.0 - math.exp(-row["cloud_longwave_depth"] / fraction) if clouded else math.nan,
            "ice_share": row["cloud_ice"] / condensate if condensate > 0.0 else math.nan,
        })
    return layers


def summed_paths(layers: list[dict[str, float]], column: str) -> float:
    cells: dict[tuple[float, float], float] = {}
    for layer in layers:
        key = (layer["time_s"], layer["latitude_deg"])
        cells[key] = cells.get(key, 0.0) + layer[column]
    weights = {key: math.cos(math.radians(key[1])) for key in cells}
    return math.fsum(weights[key] * value for key, value in cells.items()) / math.fsum(weights.values()) if cells else math.nan


def cloud_tops(layers: list[dict[str, float]]) -> list[dict[str, float]]:
    tops: dict[tuple[float, float], dict[str, float]] = {}
    for layer in layers:
        key = (layer["time_s"], layer["latitude_deg"])
        if layer["cloud_fraction"] >= cloud_top_fraction and (key not in tops or layer["sigma"] < tops[key]["sigma"]):
            tops[key] = layer
    return list(tops.values())


def band_cloud_line(label: str, rows: list[dict[str, float]], layers: list[dict[str, float]], phases: bool) -> str:
    if not rows:
        return f"{label:<14} no rows"
    top_effect = cos_mean(rows, "clear_longwave_out_w_m2") - cos_mean(rows, "longwave_out_w_m2")
    surface_effect = cos_mean(rows, "surface_longwave_down_w_m2") - cos_mean(rows, "clear_surface_longwave_down_w_m2")
    shortwave_effect = cos_mean(rows, "clear_sunlight_out_w_m2") - cos_mean(rows, "sunlight_out_w_m2")
    paths = "  ".join(
        f"{name} I {summed_paths([layer for layer in layers if layer['level'] == index], 'ice_path_g_m2'):6.2f} L {summed_paths([layer for layer in layers if layer['level'] == index], 'liquid_path_g_m2'):6.2f}"
        for index, (name, _, _) in enumerate(cloud_levels)
    )
    tops = cloud_tops(layers)
    top_text = f"{cos_mean(tops, 'temperature_k'):6.1f} K" if tops else "  none"
    phase_text = ""
    if phases:
        split = [row for row in rows if math.isfinite(row[cloud_phase_columns[0][0]])]
        phase_text = ("  " + "  ".join(f"{title} {cos_mean(split, column):+6.1f}" for column, title in cloud_phase_columns)) if split else "  phases: none recorded"
    return (
        f"{label:<14} LW top {top_effect:+6.1f}  LW surface {surface_effect:+6.1f}  SW {shortwave_effect:+7.1f}  "
        f"cover {cos_mean(rows, 'cloud_cover'):5.3f} (low {cos_mean(rows, 'low_cloud_cover'):5.3f} middle {cos_mean(rows, 'middle_cloud_cover'):5.3f} high {cos_mean(rows, 'high_cloud_cover'):5.3f})  "
        f"grid paths g/m^2: {paths}  top {top_text}{phase_text}"
    )


def ice_weighted(members: list[dict[str, float]], column: str) -> float:
    held = [layer for layer in members if math.isfinite(layer[column]) and layer["cloud_ice"] > 0.0]
    weights = [layer["cloud_ice"] * math.cos(math.radians(layer["latitude_deg"])) for layer in held]
    return math.fsum(weight * layer[column] for weight, layer in zip(weights, held)) / math.fsum(weights) if held else math.nan


def ice_radius_text(layers: list[dict[str, float]]) -> str:
    if "ice_radius_um" not in layers[0]:
        return f"the heating trace has no ice radius column, so it was written before stage 5 task 11, whose optics took one radius of {constant_ice_radius_um:g} um for all ice"
    return "ice-weighted effective radius by level: " + ", ".join(
        f"{name} {ice_weighted([layer for layer in layers if layer['level'] == index], 'ice_radius_um'):.1f} um"
        for index, (name, _, _) in enumerate(cloud_levels)
    )


def fraction_weighted(members: list[dict[str, float]], column: str) -> float:
    held = [layer for layer in members if math.isfinite(layer[column])]
    weights = [layer["cloud_fraction"] * math.cos(math.radians(layer["latitude_deg"])) for layer in held]
    return math.fsum(weight * layer[column] for weight, layer in zip(weights, held)) / math.fsum(weights) if held else math.nan


def emissivity_table(layers: list[dict[str, float]]) -> list[str]:
    bins: dict[int, list[dict[str, float]]] = {}
    for layer in layers:
        if math.isfinite(layer["emissivity"]):
            bins.setdefault(int(math.floor(layer["temperature_k"] / emissivity_bin_k)), []).append(layer)
    radius = "ice_radius_um" in layers[0]
    lines = [f"   {'layer K':>11}  {'months':>6}  {'emissivity':>10}  {'ice share':>9}  {'in-cloud ice g/m^2':>18}  {'in-cloud liquid g/m^2':>21}" + ("  ice radius um" if radius else "")]
    for index, members in sorted(bins.items()):
        lines.append(
            f"   {index * emissivity_bin_k:5.0f}-{(index + 1) * emissivity_bin_k:<5.0f}  {len(members):6d}  {fraction_weighted(members, 'emissivity'):10.3f}  {fraction_weighted(members, 'ice_share'):9.3f}  "
            f"{fraction_weighted(members, 'in_cloud_ice_path_g_m2'):18.2f}  {fraction_weighted(members, 'in_cloud_liquid_path_g_m2'):21.2f}"
            + (f"  {ice_weighted(members, 'ice_radius_um'):14.1f}" if radius else "")
        )
    return lines


def cloud_path_reference_checks(layers: list[dict[str, float]]) -> list[check]:
    document = json.loads(cloud_water_reference_path.read_text(encoding="utf-8"))
    checks = []
    for entry in document["values"]:
        south, north = entry["latitude"]
        model = summed_paths([layer for layer in layers if south <= layer["latitude_deg"] <= north], f"{'ice' if entry['kind'] == 'ice' else 'liquid'}_path_g_m2")
        checks.append(check(
            f"grid-mean {entry['kind']} water path {south:+.0f} to {north:+.0f}, against {entry['dataset']}",
            True,
            f"model {model:.2f} g/m^2, observed {entry['value_g_m2']} g/m^2 ({entry['what']}; {entry['source']})",
            note=True,
        ))
    share = document["cloud_ice_share"]
    checks.append(check(
        "the part of observed ice a model's cloud ice compares with",
        True,
        f"CloudSat counts precipitating ice; cloud ice is about {share['convective']:.0%} of it where convection is strongest, {share['westerlies']:.0%} in the westerlies and {share['subsidence']:.0%} under subsidence ({share['source']})",
        note=True,
    ))
    checks.append(check("liquid water path", True, document["liquid"], note=True))
    return checks


energy_reference_path = reference.reference_dir / "earth_energy_reference.json"
energy_terms = (
    ("toa_incoming_w_m2", "incoming sunlight", lambda m: m["sunlight_in_w_m2"]),
    ("absorbed sunlight", "absorbed sunlight", lambda m: m["sunlight_in_w_m2"] - m["sunlight_out_w_m2"]),
    ("albedo", "albedo", lambda m: m["sunlight_out_w_m2"] / m["sunlight_in_w_m2"]),
    ("toa_clear_sunlight_out_w_m2", "clear-sky sunlight out", lambda m: m["clear_sunlight_out_w_m2"]),
    ("clear albedo", "clear-sky albedo", lambda m: m["clear_sunlight_out_w_m2"] / m["sunlight_in_w_m2"]),
    ("shortwave cloud effect", "shortwave cloud effect", lambda m: m["clear_sunlight_out_w_m2"] - m["sunlight_out_w_m2"]),
    ("longwave out", "outgoing longwave", lambda m: m["longwave_out_w_m2"]),
    ("toa_clear_longwave_out_w_m2", "clear-sky outgoing longwave", lambda m: m["clear_longwave_out_w_m2"]),
    ("longwave cloud effect", "longwave cloud effect", lambda m: m["clear_longwave_out_w_m2"] - m["longwave_out_w_m2"]),
    ("toa_clear_net_w_m2", "clear-sky net at the top", lambda m: m["sunlight_in_w_m2"] - m["clear_sunlight_out_w_m2"] - m["clear_longwave_out_w_m2"]),
    ("net", "net at the top", lambda m: m["sunlight_in_w_m2"] - m["sunlight_out_w_m2"] - m["longwave_out_w_m2"]),
    ("surface sunlight", "sunlight absorbed at the surface", lambda m: m["surface_sunlight_w_m2"]),
    ("atmosphere sunlight", "sunlight absorbed in the air", lambda m: m["sunlight_in_w_m2"] - m["sunlight_out_w_m2"] - m["surface_sunlight_w_m2"]),
    ("longwave down", "surface longwave down", lambda m: m["surface_longwave_down_w_m2"]),
    ("surface_clear_longwave_down_w_m2", "clear-sky surface longwave down", lambda m: m["clear_surface_longwave_down_w_m2"]),
    ("longwave up", "surface longwave up", lambda m: m["surface_longwave_up_w_m2"]),
    ("sensible", "sensible heat", lambda m: m["sensible_w_m2"]),
    ("latent", "latent heat", lambda m: m["latent_w_m2"]),
    ("cloud", "cloud cover", lambda m: m["cloud_cover"]),
    ("vapour", "column vapour mm", lambda m: m["vapour_mm"]),
    ("surface", "surface temperature K", lambda m: m["surface_temperature_k"]),
)


def cos_weighted_means(rows: list[dict[str, float]]) -> dict[str, float]:
    weights = [math.cos(math.radians(row["latitude_deg"])) * row["span_s"] for row in rows]
    total = math.fsum(weights)
    return {key: math.fsum(weight * row[key] for weight, row in zip(weights, rows)) / total for key in rows[0]}


def check_energy(args: argparse.Namespace) -> int:
    climate_path = longwave_trace(args.trace)
    year_s = orbital_period_s(read_planet(args.planet))
    label = f"{climate_path.parent.name}/{climate_path.name.split('.')[0]}"
    climate = read_numeric_trace(climate_path)
    observed = json.loads(energy_reference_path.read_text(encoding="utf-8"))
    terms = observed["terms"]
    print(
        f"{label}: the energy split by term, cos-weighted, for whole planet years {', '.join(str(year) for year in args.years)} "
        f"(year length {year_s / day_s:.2f} days), globally and by 30 degree band; terms with an observed value are compared with "
        f"{energy_reference_path.name} ({observed['period']}, clear sky defined for the total region). "
        "Unsourced terms are printed for the record and not judged; Loeb et al. 2018 and Wild et al. 2013 could not be read."
    )
    checks = []
    for year in args.years:
        rows = [row for row in climate if (year - 1) * year_s < row["time_s"] <= year * year_s]
        if not rows or rows[-1]["time_s"] < year * year_s - day_s:
            checks.append(check(f"year {year} is whole in the trace", False, f"the trace ends at day {climate[-1]['time_s'] / day_s:.1f}"))
            continue
        regions = [("globe", rows)] + [(f"{south:+.0f}..{north:+.0f}", [row for row in rows if south <= row["latitude_deg"] < north]) for south, north in longwave_bands]
        means = {name: cos_weighted_means(members) for name, members in regions}
        print(f"-- year {year}")
        print(f"   {'term':<34}" + "".join(f"{name:>10}" for name, _ in regions) + f"{'observed':>18}")
        for key, name, value in energy_terms:
            reference_term = terms.get(key)
            shown = f"{reference_term['value']:9.1f} +-{reference_term['tolerance']:.1f}" if reference_term else ""
            print(f"   {name:<34}" + "".join(f"{value(means[region]):10.3f}" for region, _ in regions) + f"{shown:>18}")
        for key, name, value in energy_terms:
            reference_term = terms.get(key)
            if reference_term is None:
                continue
            modelled = value(means["globe"])
            difference = modelled - reference_term["value"]
            checks.append(check(
                f"year {year} global {name} within its observed tolerance",
                abs(difference) <= reference_term["tolerance"],
                f"{modelled:.2f} against {reference_term['value']:.2f} +-{reference_term['tolerance']:.1f} W/m^2 ({difference:+.2f}; {reference_term['where']})",
            ))
    checks.append(check("terms not judged", True, "all-sky top-of-atmosphere terms and the all-sky surface budget: Loeb et al. 2018 and Wild et al. 2013 were not reached; clear-sky surface sunlight and surface albedo by surface: the trace has no surface sunlight down column", note=True))
    return report("energy", checks)


def check_cloud_longwave(args: argparse.Namespace) -> int:
    climate_path = longwave_trace(args.trace)
    year_s = orbital_period_s(read_planet(args.planet))
    label = f"{climate_path.parent.name}/{climate_path.name.split('.')[0]}"
    climate = read_numeric_trace(climate_path)
    heating_path = trace_beside(climate_path, "heating")
    if not heating_path.exists():
        raise SystemExit(f"{label} has no heating trace beside it; cloudlw reads the water paths and cloud depths from it, so it needs a run with the climate_heating pin")
    end_s = climate[-1]["time_s"]
    year_rows = [row for row in climate if row["time_s"] > end_s - year_s]
    surface_pa = zonal_surface_pressure_pa(trace_beside(climate_path, "map"), year_s)
    heating = [row for row in read_numeric_trace(heating_path) if row["time_s"] > end_s - year_s + whole_map_slack_s]
    layers = cloud_layer_rows(heating, surface_pa)
    phases = cloud_phase_columns[0][0] in climate[0]
    print(
        f"{label}: cloud radiative effects (W/m^2, cos-weighted, the last {year_s / day_s:.2f} days) by band and season. LW top is clear-sky less all-sky outgoing longwave; "
        f"LW surface is all-sky less clear-sky surface longwave down; SW is all-sky less clear-sky absorbed sunlight. Grid-mean ice (I) and liquid (L) water paths come from "
        f"{heating_path.name}'s monthly layer means, each layer's air taken as its sigma thickness of the row's mean surface pressure "
        f"({'from the map trace' if surface_pa else f'{reference_surface_hpa:g} hPa, no map trace'}); levels split at sigma {cloud_low_top_sigma:g} and {cloud_high_base_sigma:g} as the cover is; "
        f"top is the temperature of the highest layer whose monthly cloud fraction is at least {cloud_top_fraction:g}"
        + ("; the phase columns are each phase's own longwave effect, from the 3-hourly passes without it" if phases else "; the trace has no phase split")
    )
    windows = {
        "year": (year_rows, layers),
        "dec-feb": ([row for row in year_rows if year_part(row["time_s"], row["span_s"], year_s) in (11, 0, 1)], [layer for layer in layers if year_part(layer["time_s"], year_s / year_parts, year_s) in (11, 0, 1)]),
        "jun-aug": ([row for row in year_rows if year_part(row["time_s"], row["span_s"], year_s) in (5, 6, 7)], [layer for layer in layers if year_part(layer["time_s"], year_s / year_parts, year_s) in (5, 6, 7)]),
    }
    for window, (rows, members) in windows.items():
        print(f"-- {window}")
        for south, north in longwave_bands:
            print("   " + band_cloud_line(
                f"{south:+.0f} to {north:+.0f}",
                [row for row in rows if south <= row["latitude_deg"] < north],
                [layer for layer in members if south <= layer["latitude_deg"] < north],
                phases,
            ))
        print("   " + band_cloud_line("globe", rows, members, phases))
    print(f"-- in-cloud longwave emissivity 1 - exp(-depth) by layer temperature, over every layer and month with cloud fraction at least {cloud_least_fraction:g}, weighted by cloud fraction; depth is the month's mean cloud longwave depth over its mean fraction")
    for line in emissivity_table(layers):
        print(line)

    months = len({row["time_s"] for row in heating})
    checks = [
        check("the judged window is one planet year", months >= year_parts, f"{months} monthly layer means from {heating_path.name}"),
        check("every judged climate row is finite", all(math.isfinite(row[column]) for row in year_rows for column in cloud_radiation_columns), f"{len(year_rows)} climate rows"),
        check("ice radius the optics used", True, ice_radius_text(layers), note=True),
    ]
    checks.extend(cloud_path_reference_checks(layers))
    return report("cloudlw", checks)


ice_budget_bands = ((-90.0, -60.0), (-60.0, -30.0), (-30.0, 30.0), (30.0, 60.0), (60.0, 90.0))
ice_budget_bin_k = 10.0
all_ice_below_k = 250.16
ice_stage_columns = (("convection", "convection_cloud_ice_1_s"), ("dynamics", "dynamics_cloud_ice_1_s"), ("mixing", "mixing_cloud_ice_1_s"))
ice_closure_share = 0.05
g_per_kg = 1000.0


def banded_mean(layers: list[dict[str, float]], keys: dict[tuple[float, float], float], value) -> float:
    cells: dict[tuple[float, float], float] = {}
    for layer in layers:
        key = (layer["time_s"], layer["latitude_deg"])
        cells[key] = cells.get(key, 0.0) + value(layer)
    return math.fsum(weight * cells.get(key, 0.0) for key, weight in keys.items()) / math.fsum(keys.values()) if keys else math.nan


def ice_budget_terms(layers: list[dict[str, float]], keys: dict[tuple[float, float], float], processes: list[str]) -> dict[str, float]:
    terms = {"burden": banded_mean(layers, keys, lambda layer: layer["ice_path_g_m2"])}
    for name, column in ice_stage_columns:
        terms[name] = banded_mean(layers, keys, lambda layer, column=column: g_per_kg * day_s * layer[column] * layer["air_kg_m2"])
    for process in processes:
        terms[process] = banded_mean(layers, keys, lambda layer, process=process: g_per_kg * day_s * layer[f"{process}{cloud_rate_suffix}"] * layer["air_kg_m2"])
    terms["clouds stage"] = banded_mean(layers, keys, lambda layer: g_per_kg * day_s * layer["clouds_cloud_ice_1_s"] * layer["air_kg_m2"])
    terms["all stages"] = banded_mean(layers, keys, lambda layer: g_per_kg * day_s * math.fsum(layer[column] for column in ice_tendency_columns(layer)) * layer["air_kg_m2"])
    sinks = -math.fsum(min(terms[name], 0.0) for name in [name for name, _ in ice_stage_columns] + processes)
    terms["gross sinks"] = sinks
    terms["residence h"] = 24.0 * terms["burden"] / sinks if sinks > 0.0 else math.inf
    return terms


def ice_tendency_columns(layer: dict[str, float]) -> list[str]:
    return [name for name in layer if name.endswith("_cloud_ice_1_s") and not name.startswith("shallow_convection")]


def ice_budget_line(label: str, terms: dict[str, float], processes: list[str]) -> str:
    named = [name for name, _ in ice_stage_columns] + processes
    return (
        f"{label:<12} burden {terms['burden']:7.3f} g/m^2  " + "  ".join(f"{name} {terms[name]:+8.3f}" for name in named)
        + f"  | clouds stage {terms['clouds stage']:+8.3f}  all stages {terms['all stages']:+8.3f}  gross sinks {terms['gross sinks']:8.3f}  residence {terms['residence h']:7.2f} h"
    )


def check_ice_budget(args: argparse.Namespace) -> int:
    climate_path = longwave_trace(args.trace)
    year_s = orbital_period_s(read_planet(args.planet))
    label = f"{climate_path.parent.name}/{climate_path.name.split('.')[0]}"
    heating_path = trace_beside(climate_path, "heating")
    if not heating_path.exists():
        raise SystemExit(f"{label} has no heating trace beside it; icebudget reads the cloud processes from it, so it needs a run with the climate_heating pin")
    heating = read_numeric_trace(heating_path)
    end_s = heating[-1]["time_s"]
    year = [row for row in heating if row["time_s"] > end_s - year_s + whole_map_slack_s]
    surface_pa = zonal_surface_pressure_pa(trace_beside(climate_path, "map"), year_s)
    sigmas = sorted({row["sigma"] for row in year}, reverse=True)
    thickness = dict(zip(sigmas, layer_thickness(sigmas)))
    layers = cloud_layer_rows(year, surface_pa)
    for layer in layers:
        layer["air_kg_m2"] = thickness[layer["sigma"]] * surface_pa.get(layer["latitude_deg"], reference_surface_hpa * 100.0) / earth_gravity_m_s2
    processes = cloud_processes_of(year[0])
    split = "snowed" in processes and "landed" in processes
    print(
        f"{label}: cloud ice budget over the last {year_s / day_s:.2f} days from {heating_path.name}'s monthly layer means, as grid-mean paths (g/m^2) and fluxes (g/m^2/day), cos-weighted over each band. "
        f"convection, dynamics and mixing are those stages' net cloud-ice tendencies; the named cloud processes are condensate (liquid and ice) rates, which are ice exactly in layers colder than {all_ice_below_k:g} K, where the phase split holds no liquid. "
        f"Sinks are the negative terms; residence is burden over gross sinks"
        + ("" if split else "; this trace was written before stage 5 task 12, so settled is the net of ice landing and leaving and precipitated mixes rain and snow")
    )
    checks = []
    for title, picked in (
        (f"all-ice layers, colder than {all_ice_below_k:g} K", lambda layer: layer["temperature_k"] < all_ice_below_k),
        ("every layer", lambda layer: True),
    ):
        print(f"-- {title}")
        for south, north in ice_budget_bands + ((-60.0, 60.0), (-90.0, 90.0)):
            band = [layer for layer in layers if south <= layer["latitude_deg"] < north or (north == 90.0 and layer["latitude_deg"] == north)]
            keys = {(layer["time_s"], layer["latitude_deg"]): math.cos(math.radians(layer["latitude_deg"])) for layer in band}
            terms = ice_budget_terms([layer for layer in band if picked(layer)], keys, processes)
            print("   " + ice_budget_line(f"{south:+.0f} to {north:+.0f}", terms, processes))
            if (south, north) == (-90.0, 90.0):
                checks.append(check(
                    f"the {title}'s stage ice tendencies close against the burden's change within {ice_closure_share:.0%} of their gross sinks",
                    abs(terms["all stages"]) <= ice_closure_share * terms["gross sinks"],
                    f"all stages {terms['all stages']:+.4f} g/m^2/day against gross sinks {terms['gross sinks']:.4f} g/m^2/day",
                ))
    print(f"-- by monthly-mean layer temperature, {ice_budget_bin_k:g} K bins (warmer bins mix liquid into the process columns), each band's grid mean")
    for south, north in ice_budget_bands:
        band = [layer for layer in layers if south <= layer["latitude_deg"] < north or (north == 90.0 and layer["latitude_deg"] == north)]
        keys = {(layer["time_s"], layer["latitude_deg"]): math.cos(math.radians(layer["latitude_deg"])) for layer in band}
        print(f"   {south:+.0f} to {north:+.0f}")
        for index in sorted({int(math.floor(layer["temperature_k"] / ice_budget_bin_k)) for layer in band}):
            members = [layer for layer in band if int(math.floor(layer["temperature_k"] / ice_budget_bin_k)) == index]
            terms = ice_budget_terms(members, keys, processes)
            if terms["burden"] > 0.0 or terms["gross sinks"] > 0.0:
                print("      " + ice_budget_line(f"{index * ice_budget_bin_k:.0f}-{(index + 1) * ice_budget_bin_k:.0f} K", terms, processes))
    months = len({row["time_s"] for row in year})
    checks.insert(0, check("the judged window is one planet year", months >= year_parts, f"{months} monthly layer means"))
    checks.extend(cloud_path_reference_checks(layers))
    return report("icebudget", checks)


def read_text_trace(path: Path) -> list[dict[str, str]]:
    with path.open(newline="", encoding="utf-8") as file:
        return list(csv.DictReader(file))


def probe_columns(layer_rows: list[dict[str, str]], flux_rows: list[dict[str, str]]) -> dict[tuple[str, str], longwave_oracle.Column]:
    first = {(row["profile"], row["grid"]): row for row in flux_rows}
    columns: dict[tuple[str, str], longwave_oracle.Column] = {}
    for key, rows in groupby(layer_rows, key=lambda row: (row["profile"], row["grid"])):
        rows = sorted(rows, key=lambda row: int(row["layer"]))
        flux = first[key]
        columns[key] = longwave_oracle.Column(
            edge_pressure_pa=[float(row["bottom_pressure_pa"]) for row in rows] + [float(rows[-1]["top_pressure_pa"])],
            temperature_k=[float(row["temperature_k"]) for row in rows],
            specific_humidity=[float(row["specific_humidity"]) for row in rows],
            skin_k=float(flux["skin_temperature_k"]),
            gravity=float(flux["gravity_m_s2"]),
            vapour_share=float(flux["vapour_share"]),
            carbon_dioxide_share=float(flux["carbon_dioxide_share"]),
            greenhouse=float(flux.get("greenhouse") or 1.0),
        )
    return columns


def oracle_absorbers(name: str) -> frozenset[str]:
    return longwave_oracle.all_absorbers if name == "all" else frozenset({name})


def probe_flux(flux_rows: list[dict[str, str]], profile: str, grid: str, bins: int, absorbers: str = "all") -> tuple[float, float]:
    row = next(row for row in flux_rows if row["profile"] == profile and row["grid"] == grid and int(row["bins"]) == bins and row["absorbers"] == absorbers)
    return float(row["clear_longwave_out_w_m2"]), float(row["clear_surface_longwave_down_w_m2"])


def circ_column(case: dict, carbon_dioxide_ppmv: float | None, linear: bool, document: dict) -> longwave_oracle.Column:
    water = document["water_molar_mass"]
    dry = document["dry_air_molar_mass"]
    layers = case["layers"]
    levels = case["levels"][: len(layers) + 1]
    carbon = carbon_dioxide_ppmv * 1e-6 if carbon_dioxide_ppmv is not None else layers[0]["carbon_dioxide_vmr"]
    return longwave_oracle.Column(
        edge_pressure_pa=[level["pressure_hpa"] * 100.0 for level in levels],
        temperature_k=[layer["temperature_k"] for layer in layers],
        specific_humidity=[layer["water_vapour_vmr"] * water / (dry + layer["water_vapour_vmr"] * water) for layer in layers],
        skin_k=case["surface_temperature_k"],
        gravity=9.80665,
        vapour_share=0.62198,
        carbon_dioxide_share=carbon * 44.0098 / dry,
        edge_temperature_k=[level["temperature_k"] for level in levels] if linear else [],
    )


def lbl_scheme(linear: bool) -> longwave_oracle.Scheme:
    return longwave_oracle.Scheme(bins=longwave_lbl_bins, highest_cm=longwave_oracle.Scheme.lowest_cm + longwave_lbl_bins - 1, linear_source=linear)


def lbl_region(case: dict, document: dict, kind: str, low: float, high: float) -> float:
    width = document["band_width_cm"]
    lowest = document["lowest_cm"]
    return math.fsum(value for band, value in enumerate(case["lblrtm_bands"][kind]) if low <= lowest + band * width < high)


def fetch_longwave_reference(args: argparse.Namespace) -> int:
    reference.write_json(reference.longwave_reference_path, reference.longwave_reference())
    print(f"wrote {reference.longwave_reference_path}")
    return 0


def check_longwave_reference(args: argparse.Namespace) -> int:
    checks: list[check] = []
    linear = args.source == "linear"
    flux_path = args.trace or latest_trace(longwave_probe_scenario, "longwave")
    flux_rows = read_text_trace(flux_path)
    layer_rows = read_text_trace(trace_beside(flux_path, "longwave_layers"))
    columns = probe_columns(layer_rows, flux_rows)
    profiles = list(dict.fromkeys(row["profile"] for row in flux_rows))
    grids = list(dict.fromkeys(row["grid"] for row in flux_rows))
    bin_counts = sorted({int(row["bins"]) for row in flux_rows})
    model_bins = bin_counts[0]
    print(f"{flux_path.parent.name}/{flux_path.name}: clear-sky longwave of the probe's columns (W/m^2), the build against the oracle written from Williams (2026) with {args.source} layer sources")

    worst = 0.0
    worst_at = ""
    for row in flux_rows:
        column = columns[(row["profile"], row["grid"])]
        fluxes = longwave_oracle.clear_sky(longwave_oracle.Scheme(bins=int(row["bins"]), linear_source=linear), column, oracle_absorbers(row["absorbers"]))
        for name, built, written in (("out", float(row["clear_longwave_out_w_m2"]), fluxes.outgoing), ("down", float(row["clear_surface_longwave_down_w_m2"]), fluxes.surface_down)):
            if abs(built - written) > worst:
                worst = abs(built - written)
                worst_at = f"{row['profile']} {row['grid']} {row['bins']} bins {row['absorbers']} {name}: build {built:.4f}, oracle {written:.4f}"
    checks.append(check(
        f"the build reproduces the oracle on the probe's own layers within {longwave_build_tolerance_w_m2:g} W/m^2, every profile, grid, bin count and absorber set",
        worst <= longwave_build_tolerance_w_m2,
        f"largest difference {worst:.4f} W/m^2 ({worst_at})",
    ))

    print(f"-- layering: each grid against the fine grid at {model_bins} bins, all absorbers (out / surface down)")
    layering = 0.0
    for profile in profiles:
        fine_out, fine_down = probe_flux(flux_rows, profile, "fine", model_bins)
        parts = []
        for grid in grids:
            out, down = probe_flux(flux_rows, profile, grid, model_bins)
            parts.append(f"{grid} {out:7.2f} / {down:7.2f} ({out - fine_out:+5.2f} / {down - fine_down:+5.2f})")
            layering = max(layering, abs(out - fine_out), abs(down - fine_down))
        print(f"   {profile:<14} " + "  ".join(parts))
    checks.append(check(
        f"every grid within {longwave_layering_limit_w_m2:g} W/m^2 of the fine grid in outgoing and surface down longwave, every profile",
        layering <= longwave_layering_limit_w_m2,
        f"largest difference {layering:.2f} W/m^2",
    ))

    fine_bins = bin_counts[-1]
    binning = max(
        abs(a - b)
        for profile in profiles for grid in grids
        for a, b in zip(probe_flux(flux_rows, profile, grid, model_bins), probe_flux(flux_rows, profile, grid, fine_bins))
    )
    checks.append(check(
        f"{model_bins} bins within {longwave_bins_limit_w_m2:g} W/m^2 of {fine_bins} bins, every profile and grid",
        binning <= longwave_bins_limit_w_m2,
        f"largest difference {binning:.2f} W/m^2",
    ))

    print(f"-- each absorber alone on the fine grid at {fine_bins} bins (out / surface down)")
    for profile in profiles:
        parts = [f"{name} {probe_flux(flux_rows, profile, 'fine', fine_bins, name)[0]:7.2f} / {probe_flux(flux_rows, profile, 'fine', fine_bins, name)[1]:7.2f}" for name in ("all", "lines", "continuum", "carbon_dioxide", "trace")]
        column = columns[(profile, "fine")]
        surface_vapour = longwave_oracle.vapour_pressure_pa(column.specific_humidity[0], column.layer_pressure(0), column.vapour_share) / 100.0
        empirical = f"Prata {prata_clear_sky(column.skin_k, surface_vapour):7.2f}  Brutsaert {brutsaert_clear_sky(column.skin_k, surface_vapour):7.2f} at {column.skin_k:.1f} K and {surface_vapour:.2f} hPa"
        print(f"   {profile:<14} " + "  ".join(parts) + f"  | {empirical}")

    document = reference.read_json(reference.longwave_reference_path)
    print(f"-- CIRC Phase I clear cases against LBLRTM ({document['model']}); the oracle at {longwave_lbl_bins} bins of 1 cm^-1 on each case's own layers and carbon dioxide, with the case's level temperatures for linear sources")
    published = replace(lbl_scheme(linear), **longwave_fitted_terms)
    for case in document["cases"]:
        column = circ_column(case, None, linear, document)
        fluxes = longwave_oracle.clear_sky(lbl_scheme(linear), column)
        before = longwave_oracle.clear_sky(published, column)
        lbl = case["lblrtm"]
        role = "fitted" if case["case"] in longwave_fit_cases else "held out of the fit"
        precipitable = math.fsum((column.edge_pressure_pa[layer] - column.edge_pressure_pa[layer + 1]) / column.gravity * column.specific_humidity[layer] for layer in range(column.layers()))
        print(f"   case {case['case']} ({case['description']}; {precipitable:.1f} mm of water, skin {column.skin_k:.1f} K, {column.carbon_dioxide_share / 44.0098 * document['dry_air_molar_mass'] * 1e6:.0f} ppmv): out {fluxes.outgoing:7.2f} against {lbl['outgoing_w_m2']:7.2f} ({fluxes.outgoing - lbl['outgoing_w_m2']:+6.2f}), surface down {fluxes.surface_down:7.2f} against {lbl['surface_down_w_m2']:7.2f} ({fluxes.surface_down - lbl['surface_down_w_m2']:+6.2f})")
        matched_out = 0.0
        matched_down = 0.0
        before_out = 0.0
        before_down = 0.0
        for low, high, name, matched in longwave_lbl_regions:
            out = longwave_oracle.region_sum(fluxes, fluxes.outgoing_by_bin, low, high)
            down = longwave_oracle.region_sum(fluxes, fluxes.surface_down_by_bin, low, high)
            lbl_out = lbl_region(case, document, "outgoing_w_m2", low, high)
            lbl_down = lbl_region(case, document, "surface_down_w_m2", low, high)
            if matched:
                matched_out += out - lbl_out
                matched_down += down - lbl_down
                before_out += longwave_oracle.region_sum(before, before.outgoing_by_bin, low, high) - lbl_out
                before_down += longwave_oracle.region_sum(before, before.surface_down_by_bin, low, high) - lbl_down
            print(f"      {low:6.0f}-{high:<6.0f} {name:<52} out {out:7.2f} - {lbl_out:7.2f} = {out - lbl_out:+6.2f}   down {down:7.2f} - {lbl_down:7.2f} = {down - lbl_down:+6.2f}")
        checks.append(check(
            f"case {case['case']} ({role}): within {longwave_lbl_down_limit_w_m2:g} W/m^2 of LBLRTM in surface down and {longwave_lbl_out_limit_w_m2:g} W/m^2 in outgoing, summed over the bands whose LBLRTM absorbers the scheme carries (water vapour, carbon dioxide, ozone, methane and nitrous oxide, 10-2000 cm^-1)",
            abs(matched_down) <= longwave_lbl_down_limit_w_m2 and abs(matched_out) <= longwave_lbl_out_limit_w_m2,
            f"surface down {matched_down:+.2f}, outgoing {matched_out:+.2f} W/m^2; the published form without the fitted terms {before_down:+.2f}, {before_out:+.2f}",
        ))
        if case["case"] in longwave_dry_cases:
            checks.append(check(
                f"case {case['case']} (dry): the fitted terms leave surface down and outgoing no further from LBLRTM than the published form, over the same bands",
                abs(matched_down) <= abs(before_down) and abs(matched_out) <= abs(before_out),
                f"surface down {before_down:+.2f} to {matched_down:+.2f}, outgoing {before_out:+.2f} to {matched_out:+.2f} W/m^2",
            ))
        present = longwave_oracle.clear_sky(lbl_scheme(linear), circ_column(case, longwave_present_day_ppmv, linear, document))
        source = longwave_oracle.clear_sky(lbl_scheme(linear), circ_column(case, longwave_source_ppmv, linear, document))
        checks.append(check(
            f"case {case['case']}: carbon dioxide {longwave_source_ppmv:g} against {longwave_present_day_ppmv:g} ppmv, for information",
            True,
            f"outgoing {present.outgoing - source.outgoing:+.2f}, surface down {present.surface_down - source.surface_down:+.2f} W/m^2",
            note=True,
        ))
    return report("longwave-reference", checks)


def shortwave_probe_columns(flux_path: Path) -> list[tuple[dict[str, str], "shortwave_oracle.Column"]]:
    layers: dict[tuple[str, str], list[dict[str, str]]] = {}
    for row in read_text_trace(trace_beside(flux_path, "shortwave_layers")):
        layers.setdefault((row["profile"], row["grid"]), []).append(row)
    out = []
    for row in read_text_trace(flux_path):
        laid = layers[(row["profile"], row["grid"])]
        out.append((row, shortwave_oracle.Column(
            name=f"{row['profile']} {row['grid']}",
            cosine=float(row["zenith_cosine"]),
            incoming=float(row["normal_irradiance_w_m2"]),
            albedo=float(row["albedo"]),
            mass=[float(layer["mass_kg_m2"]) for layer in laid],
            vapour=[float(layer["specific_humidity"]) for layer in laid],
            ozone_above_cm=[float(layer["ozone_above_bottom_cm"]) for layer in laid] + [float(laid[-1]["ozone_above_top_cm"])],
            aerosol_depth=[float(layer.get("aerosol_depth", 0.0)) for layer in laid],
            aerosol_albedo=[shortwave_oracle.build_aerosol_albedo] * len(laid),
            aerosol_asymmetry=[shortwave_oracle.build_aerosol_asymmetry] * len(laid),
        )))
    return out


def check_shortwave_reference(args: argparse.Namespace) -> int:
    checks: list[check] = []
    flux_path = args.trace or latest_trace(longwave_probe_scenario, "shortwave")
    worst = 0.0
    worst_at = ""
    for row, column in shortwave_probe_columns(flux_path):
        fluxes = shortwave_oracle.clear_sky(shortwave_oracle.Scheme(), column)
        for name, built, written in (("reflected", float(row["clear_reflected_w_m2"]), fluxes["toa_up"]), ("surface down", float(row["clear_surface_down_w_m2"]), fluxes["surface_down"])):
            if abs(built - written) > worst:
                worst = abs(built - written)
                worst_at = f"{column.name} at cosine {column.cosine:g} {name}: build {built:.6f}, oracle {written:.6f}"
    print(f"{flux_path.parent.name}/{flux_path.name}: clear-sky shortwave of the probe's columns, the build against Tools/weather_shortwave.py")
    checks.append(check(
        f"the build reproduces the oracle on the probe's own layers within {shortwave_build_tolerance_w_m2:g} W/m^2, every profile, grid and zenith",
        worst <= shortwave_build_tolerance_w_m2,
        f"largest difference {worst:.3e} W/m^2 ({worst_at})",
    ))

    downloads = Path(args.downloads)
    variants = (
        ("the build, each case's own aerosol", shortwave_oracle.Scheme()),
        ("the build without aerosol", shortwave_oracle.Scheme(aerosol=False)),
        ("before E4 (reflected light on the falling ozone path)", shortwave_oracle.Scheme(reflected_ozone_path=False)),
        ("S: Lacis and Hansen's split, vapour depth as written", shortwave_oracle.Scheme(visible_share=shortwave_oracle.lacis_hansen_visible_share, aerosol=False)),
        ("E3: the split, published vapour absorption kept", shortwave_oracle.Scheme(visible_share=shortwave_oracle.lacis_hansen_visible_share, vapour_absorption_kept=True, aerosol=False)),
    )
    print("-- CIRC Phase I clear cases against CHARTS (W/m^2, model minus line-by-line: reflected at the top / surface down / absorbed in the air); with aerosol, each case's own layer depths at 550 nm (from its 1 um depth and Angstrom exponent), single-scattering albedo and asymmetry on the build's form")
    gaps: dict[str, list[float]] = {}
    for case in range(1, 6):
        column, lbl = shortwave_oracle.load_case(downloads, case)
        parts = []
        for name, scheme in variants:
            fluxes = shortwave_oracle.clear_sky(scheme, column)
            gaps.setdefault(name, []).append(fluxes["toa_up"] - lbl["toa_up"])
            parts.append(f"{fluxes['toa_up'] - lbl['toa_up']:+6.1f} / {fluxes['surface_down'] - lbl['surface_down']:+6.1f} / {fluxes['absorbed'] - lbl['absorbed']:+6.1f}")
        print(f"   case {case} (zenith {lbl['zenith_deg']:.1f}, albedo {column.albedo:.3f}, {lbl['vapour_mm']:.1f} mm, aerosol {lbl['aerosol_depth']:.3f}): " + "  |  ".join(parts))
    print("   columns: " + "  |  ".join(name for name, _ in variants))
    for name, _ in variants:
        checks.append(check(
            f"{name}: reflected sunlight at the top within {shortwave_lbl_reflected_limit_w_m2:g} W/m^2 of CHARTS on every case",
            max(abs(gap) for gap in gaps[name]) <= shortwave_lbl_reflected_limit_w_m2,
            f"{min(gaps[name]):+.1f} to {max(gaps[name]):+.1f} W/m^2",
            note=name != variants[0][0],
        ))
    return report("shortwave-reference", checks)


def fixed_humidity_column(skin_k: float, relative_humidity: float) -> "longwave_oracle.Column":
    edges = [range_surface_pa - (range_surface_pa - range_top_pa) * edge / range_layers for edge in range(range_layers + 1)]
    temperatures: list[float] = []
    humidities: list[float] = []
    temperature = skin_k
    pressure = range_surface_pa
    for layer in range(range_layers):
        middle = 0.5 * (edges[layer] + edges[layer + 1])
        step = (middle - pressure) / range_substeps
        for _ in range(range_substeps):
            saturated = range_vapour_share * longwave_oracle.bolton_saturation_pa(temperature) / (pressure - (1.0 - range_vapour_share) * longwave_oracle.bolton_saturation_pa(temperature))
            lapse = (range_dry_gas * temperature / pressure) * (1.0 + range_latent * saturated / (range_dry_gas * temperature)) / (range_heat_capacity + range_latent ** 2 * saturated * range_vapour_share / (range_dry_gas * temperature ** 2))
            temperature += lapse * step
            pressure += step
        held = max(temperature, range_stratosphere_k)
        saturation = longwave_oracle.bolton_saturation_pa(held)
        humidity = relative_humidity * range_vapour_share * saturation / (middle - (1.0 - range_vapour_share) * saturation)
        humidities.append(humidity if temperature > range_stratosphere_k or not humidities else min(humidities[-1], humidity))
        temperatures.append(held)
    return longwave_oracle.Column(edges, temperatures, humidities, skin_k, range_gravity, range_vapour_share, range_carbon_dioxide_share)


def check_longwave_range(args: argparse.Namespace) -> int:
    scheme = longwave_oracle.Scheme(linear_source=True)
    sets = {
        "every absorber": longwave_oracle.all_absorbers,
        "without the continua": longwave_oracle.all_absorbers - {"continuum"},
        "without carbon dioxide": longwave_oracle.all_absorbers - {"carbon_dioxide"},
        "without ozone and trace gases": longwave_oracle.all_absorbers - {"trace"},
    }
    checks: list[check] = []
    for name, absorbers in sets.items():
        outgoing = [(skin, longwave_oracle.clear_sky(scheme, fixed_humidity_column(skin, args.relative_humidity), absorbers).outgoing) for skin in range_skins_k]
        slopes = [(outgoing[index][0], -(outgoing[index + 1][1] - outgoing[index][1]) / (outgoing[index + 1][0] - outgoing[index][0])) for index in range(len(outgoing) - 1)]
        detail = ", ".join(f"{skin:g} K {value:.1f}" for skin, value in outgoing) + "; feedback " + ", ".join(f"from {skin:g} K {slope:+.2f}" for skin, slope in slopes)
        if name == "every absorber":
            low, high = range_feedback_bounds
            checks.append(check(
                f"the clear-sky feedback at fixed relative humidity lies between {low:g} and {high:g} W/m^2/K from {range_skins_k[0]:g} to {range_skins_k[-1]:g} K",
                all(low <= slope <= high for _, slope in slopes),
                f"{detail}; {range_feedback_source}",
            ))
        else:
            checks.append(check(f"outgoing clear-sky longwave {name}", True, detail, note=True))
    return report("longwave-range", checks)


def check_snow_lock(args: argparse.Namespace) -> int:
    climate_path = longwave_trace(args.trace)
    year_s = orbital_period_s(read_planet(args.planet))
    map_path =trace_beside(climate_path, "map")
    parts = last_year_parts(map_path, year_s)
    if not parts or "snow_lost_mm_day" not in parts[0][0]:
        raise SystemExit(f"{map_path.name} has no snow tallies; it was written before stage 5's fourth task")
    south, north = snow_lock_band
    print(
        f"{map_path.parent.name}/{map_path.name}: land outside the ice sheets between {south:g} and {north:g} deg N by part of the last year, cos-weighted. "
        f"Snowfall and lost are mm of water a day; lost is the frozen snow that left the pack, by melt or sublimation, net of frost; "
        f"lying and ripe are shares of the time a pack lay and a pack held liquid water; albedo is the pack's, while it lay"
    )
    print(f"{'part':>4} {'cells':>5}  " + "  ".join(f"{title:>9}" for _, title in snow_lock_columns))
    summer: list[dict[str, float]] = []
    for rows in parts:
        part = part_of_year(rows, year_s)
        members = [row for row in rows if row["land"] == 1.0 and row["land_ice"] == 0.0 and south <= row["latitude_deg"] <= north]
        if part in snow_lock_months:
            summer.extend(members)
        values = "  ".join(f"{cos_mean(members, column):9.3f}" for column, _ in snow_lock_columns)
        print(f"{part + 1:4d} {len(members):5d}  {values}")

    checks: list[check] = []
    months = ", ".join(str(month + 1) for month in snow_lock_months)
    cold_share = sum(1 for row in summer if row["screen_temperature_k"] < melting_point_k) / len(summer)
    snowfall = cos_mean(summer, "snowfall_mm_day")
    lost = cos_mean(summer, "snow_lost_mm_day")
    checks.append(check(f"the screen in parts {months}", True, f"under 0 C in {cold_share:.1%} of {len(summer)} cell-months; mean {cos_mean(summer, 'screen_temperature_k'):.2f} K", note=True))
    checks.append(check(f"snowfall against snow lost in parts {months}", True, f"{snowfall:.3f} against {lost:.3f} mm a day", note=True))
    held_energy = [row for row in summer if row["snow_ripe_share"] >= ripe_share_floor and row["ground_w_m2"] >= melting_ground_w_m2 and row["snow_lost_mm_day"] <= 0.0]
    checks.append(check(
        f"a ripe pack that gains energy loses frozen snow (cell-months ripe at least {ripe_share_floor:.0%} of the time with at least {melting_ground_w_m2:g} W/m^2 into the ground)",
        not held_energy,
        f"{len(held_energy)} cell-months gain energy while ripe and lose no frozen snow" + (f", e.g. {held_energy[0]['latitude_deg']:.2f}, {held_energy[0]['longitude_deg']:.2f}" if held_energy else ""),
    ))
    if cold_share > snow_lock_cold_share and snowfall >= lost:
        verdict = "the screen is under 0 C for most of the summer and snowfall at least matches what is lost: the lock is the cold air, not the snow scheme"
    elif held_energy:
        verdict = "ripe packs gain energy without losing frozen snow: find it at the step"
    else:
        verdict = "neither reading settles it: compare the energy into the ground with the snow lost, cell by cell"
    checks.append(check("verdict", True, verdict, note=True))
    return report("snowlock", checks)


def read_land_trace(path: Path, text: tuple[str, ...]) -> list[dict]:
    with path.open(newline="", encoding="utf-8") as file:
        return [
            {key: value if key in text else (float(value) if value else math.nan) for key, value in row.items()}
            for row in csv.DictReader(file)
        ]


def conditional_mean(rows: list[dict], weights: list[float], column: str, share_of) -> float | None:
    conditioned = [weight * share_of(row) for weight, row in zip(weights, rows)]
    whole = math.fsum(conditioned)
    if whole <= 0.0:
        return None
    return math.fsum(weight * row[column] for weight, row in zip(conditioned, rows)) / whole


def land_weight(row: dict) -> float:
    return math.cos(math.radians(row["latitude_deg"])) * row["cells"]


def land_mean(rows: list[dict], column: str) -> float:
    weights = [land_weight(row) for row in rows]
    return math.fsum(weight * row[column] for weight, row in zip(weights, rows)) / math.fsum(weights)


def land_year_figures(rows: list[dict]) -> dict[str, float | None]:
    rain = land_mean(rows, "precipitation_mm_day")
    evaporation = land_mean(rows, "evaporation_mm_day")
    potential = land_mean(rows, "potential_evaporation_mm_day")
    weights = [land_weight(row) for row in rows]
    dry_days = math.fsum(weight for weight, row in zip(weights, rows) if row["soil_wetness"] < land_dry_wetness) / math.fsum(weights)
    figures = {
        "rain": rain,
        "convective share": land_mean(rows, "convective_precipitation_mm_day") / rain if rain > 0.0 else math.nan,
        "evaporation": evaporation,
        "from store": land_mean(rows, "store_evaporation_mm_day"),
        "transpired": land_mean(rows, "transpiration_mm_day"),
        "from bare soil": land_mean(rows, "soil_evaporation_mm_day"),
        "from snow": land_mean(rows, "snow_evaporation_mm_day"),
        "potential": potential,
        "E/Epot": evaporation / potential if potential > 0.0 else math.nan,
        "runoff": land_mean(rows, "runoff_mm_day"),
        "runoff/rain": land_mean(rows, "runoff_mm_day") / rain if rain > 0.0 else math.nan,
        "convergence": rain - evaporation + land_mean(rows, "air_water_change_mm_day"),
        "soil water mm": land_mean(rows, "soil_water_mm"),
        "wetness": land_mean(rows, "soil_wetness"),
        "dry day share": dry_days,
        "screen K": land_mean(rows, "screen_temperature_k"),
        "skin K": land_mean(rows, "skin_temperature_k"),
        "rel humidity": land_mean(rows, "relative_humidity"),
        "cloud": land_mean(rows, "cloud_cover"),
        "sensible W": land_mean(rows, "sensible_w_m2"),
        "latent W": land_mean(rows, "latent_w_m2"),
        "cloud base m": conditional_mean(rows, weights, "cloud_base_m", lambda row: row["shallow"] + row["deep"]),
        "deep CAPE J/kg": conditional_mean(rows, weights, "deep_available_j_kg", lambda row: row["deep"]),
    }
    for outcome in land_outcomes:
        figures[outcome] = land_mean(rows, outcome)
    return figures


def land_verdict(tropics: dict[str, float]) -> str:
    rain = tropics["rain"]
    ratio = tropics["E/Epot"]
    if rain < land_short_rain_mm_day and ratio < land_dry_ratio and tropics["wetness"] < land_dry_wetness:
        return f"evaporation limits: rain {rain:.2f} < {land_short_rain_mm_day:g} mm a day, E/Epot {ratio:.3f} < {land_dry_ratio:g} and mean soil wetness {tropics['wetness']:.3f} < {land_dry_wetness:g}"
    if rain < land_short_rain_mm_day and ratio >= land_wet_ratio:
        return f"rain limits: rain {rain:.2f} < {land_short_rain_mm_day:g} mm a day while E/Epot {ratio:.3f} >= {land_wet_ratio:g}"
    if tropics["runoff/rain"] >= land_runoff_share and tropics["dry day share"] > land_dry_day_share:
        return f"runoff limits: runoff/rain {tropics['runoff/rain']:.3f} >= {land_runoff_share:g} while the soil wetness is under {land_dry_wetness:g} on {tropics['dry day share']:.1%} of row-days"
    return "mixed: no single rule fires; every number above stands"


def land_cell_summary(path: Path, year_s: float) -> list[check]:
    rows = read_land_trace(path, ground_cell_text_columns)
    if not rows:
        return [check(f"watched cell in {path.name}", False, "no ground rows")]
    first = rows[0]
    label = f"{path.parent.name}/{path.name.split('.')[0]} cell at {first['latitude_deg']:.3f}, {first['longitude_deg']:.3f}"
    land = all(row["opening_sea_k"] == "" for row in rows)
    span_days = (rows[-1]["time_s"] - first["time_s"]) / day_s
    checks = [check(f"{label} is a land cell", land, f"{len(rows)} steps over {span_days:.1f} days" + ("" if land else "; it is a sea cell, so the soil columns mean nothing"))]
    total = lambda column: math.fsum(row[column] for row in rows)
    years = max(span_days * day_s / year_s, 1e-9)
    rain = total("rain_mm") / years
    snow = total("snow_mm") / years
    evaporation = total("evaporation_mm") / years
    potential = total("potential_evaporation_mm") / years
    runoff = math.fsum(row["closing_runoff_mm"] - row["opening_runoff_mm"] for row in rows) / years
    checks.append(check(
        f"{label}: the year's water",
        True,
        f"rain {rain:.1f}, snow {snow:.1f}, evaporation {evaporation:.1f} (store {total('store_evaporation_mm') / years:.1f}, transpired {total('transpiration_mm') / years:.1f}, bare soil {total('soil_evaporation_mm') / years:.1f}, snow {total('snow_evaporation_mm') / years:.1f}), "
        f"potential {potential:.1f}, runoff {runoff:.1f} mm a year; E/Epot {evaporation / potential if potential > 0.0 else math.nan:.3f}",
        note=True,
    ))
    days: dict[int, float] = {}
    for row in rows:
        day = int(row["time_s"] // day_s)
        days[day] = days.get(day, 0.0) + row["rain_mm"] + row["snow_mm"]
    wet_steps = sum(1 for row in rows if row["rain_mm"] + row["snow_mm"] >= land_rain_step_mm)
    checks.append(check(
        f"{label}: rain events",
        True,
        f"{wet_steps} of {len(rows)} steps with at least {land_rain_step_mm:g} mm; {sum(1 for value in days.values() if value >= 1.0)} of {len(days)} days with at least 1 mm",
        note=True,
    ))
    shares = {outcome: sum(1 for row in rows if row["convection"] == outcome) / len(rows) for outcome in land_outcomes}
    bases = [float(row["cloud_base_m"]) for row in rows if row["cloud_base_m"] != ""]
    checks.append(check(
        f"{label}: convection decisions",
        True,
        ", ".join(f"{outcome} {share:.3f}" for outcome, share in shares.items()) + (f"; mean cloud base {math.fsum(bases) / len(bases):.0f} m" if bases else ""),
        note=True,
    ))
    path_text = []
    for part in range(year_parts):
        members = [row for row in rows if year_part(row["time_s"], 0.0, year_s) == part]
        if members:
            path_text.append(f"{part + 1}: {math.fsum(row['closing_soil_water_mm'] for row in members) / len(members):.1f} mm / {math.fsum(row['closing_soil_wetness'] for row in members) / len(members):.2f}")
    checks.append(check(f"{label}: soil water and wetness by part of the year", True, "; ".join(path_text), note=True))
    if any(row["closing_snowed"] == 1.0 for row in rows):
        sublimated = total("snow_evaporation_mm") / years
        opened = first["opening_snow_water_mm"]
        closed = rows[-1]["closing_snow_water_mm"]
        melted = snow - sublimated - (closed - opened) / years
        summer = [row for row in rows if year_part(row["time_s"], 0.0, year_s) == 6]
        july = math.fsum(row["closing_snow_water_mm"] for row in summer) / len(summer) if summer else math.nan
        checks.append(check(
            f"{label}: snow budget",
            True,
            f"fall {snow:.1f}, sublimation {sublimated:.1f}, change in the pack {(closed - opened) / years:+.1f}, so melt and drainage {melted:.1f} mm a year; mean pack in part 7 {july:.1f} mm; snow lies on {sum(1 for row in rows if row['closing_snowed'] == 1.0) / len(rows):.1%} of steps",
            note=True,
        ))
    return checks


def land_gate(map_path: Path, year_s: float) -> list[check]:
    parts = map_parts(map_path)
    label = f"{map_path.parent.name}/{map_path.name.split('.')[0]}"
    tropical = lambda row: abs(row["latitude_deg"]) <= land_bands[0][2]
    on_land = lambda row: row["land"] == 1.0 and row["land_ice"] == 0.0
    on_sea = lambda row: row["land"] == 0.0
    first_year = [rows for rows in parts if rows[0]["time_s"] <= year_s + whole_map_slack_s]
    checks: list[check] = []
    quarter_rain: list[float] = []
    quarter_water: list[float] = []
    quarter_transpired: list[float] = []
    for quarter in range(land_gate_quarters):
        members = [row for rows in first_year if part_of_year(rows, year_s) // (year_parts // land_gate_quarters) == quarter for row in rows if tropical(row) and on_land(row)]
        quarter_rain.append(cos_mean(members, "precipitation_mm_day") if members else math.nan)
        quarter_water.append(cos_mean(members, "soil_water_mm") if members else math.nan)
        quarter_transpired.append(cos_mean(members, "transpiration_mm_day") if members and "transpiration_mm_day" in members[0] else math.nan)
    checks.append(check(
        f"{label}: land within {land_bands[0][2]:g} deg rains at least {land_short_rain_mm_day:g} mm a day in each quarter of the first planet year",
        all(value >= land_short_rain_mm_day for value in quarter_rain),
        ", ".join(f"quarter {quarter + 1}: {value:.2f}" for quarter, value in enumerate(quarter_rain)),
    ))
    checks.append(check(
        f"{label}: the same land's soil water and transpiration by quarter",
        True,
        ", ".join(f"quarter {quarter + 1}: {water:.1f} mm, {transpired:.2f} mm a day" for quarter, (water, transpired) in enumerate(zip(quarter_water, quarter_transpired))),
        note=True,
    ))
    cells = [row for rows in first_year for row in rows if tropical(row)]
    gaps: list[float] = []
    weights: list[float] = []
    for latitude in sorted({row["latitude_deg"] for row in cells}):
        here = [row for row in cells if row["latitude_deg"] == latitude]
        lands = [row for row in here if on_land(row)]
        seas = [row for row in here if on_sea(row)]
        if lands and seas:
            gaps.append(math.fsum(row["screen_temperature_k"] for row in lands) / len(lands) - math.fsum(row["surface_temperature_k"] for row in seas) / len(seas))
            weights.append(math.cos(math.radians(latitude)) * len(lands))
    gap = math.fsum(value * weight for value, weight in zip(gaps, weights)) / math.fsum(weights)
    checks.append(check(
        f"{label}: land screen within {land_gate_gap_k:g} K of the sea surface of the same rows within {land_bands[0][2]:g} deg over the first planet year",
        abs(gap) <= land_gate_gap_k,
        f"land less sea {gap:+.2f} K over {len(first_year)} map parts",
    ))
    return checks


def check_land(args: argparse.Namespace) -> int:
    year_s = orbital_period_s(read_planet(args.planet))
    checks: list[check] = []
    if args.gate:
        for map_path in args.gate:
            checks.extend(land_gate(map_path if map_path.name.endswith(".map.csv") else trace_beside(map_path, "map"), year_s))
        return report("land", checks)

    path = args.trace or latest_trace("weather_earth_climate_probe", "landsea")
    path = path if path.name.endswith(".landsea.csv") else trace_beside(path, "landsea")
    rows = read_land_trace(path, land_sea_text_columns)
    span_days = (rows[-1]["time_s"] - rows[0]["time_s"]) / day_s + rows[0]["span_s"] / day_s
    finite = all(math.isfinite(row["precipitation_mm_day"]) and math.isfinite(row["screen_temperature_k"]) for row in rows)
    checks.append(check(f"{path.parent.name}/{path.name}", finite, f"{span_days:.1f} days of land and sea rows; " + ("every row finite" if finite else "some row not finite")))
    print(
        "Land and sea by band over the run, weighted by cos latitude times cells. Water in mm a day; convergence is rain less evaporation plus the change in the column's water; "
        "wetness is the root zone's water between wilting point and field capacity (the canopy's f2); the dry day share is the share of row-days with wetness under 0.5; decisions are shares of cell-steps"
    )
    figures: dict[str, dict[str, dict[str, float]]] = {}
    for name, south, north in land_bands:
        figures[name] = {}
        for ground in ("land", "sea"):
            members = [row for row in rows if row["ground"] == ground and south <= row["latitude_deg"] <= north]
            if members:
                figures[name][ground] = land_year_figures(members)
    keys = list(next(iter(figures["tropics"].values())))
    print(f"{'':>16}" + "".join(f"{name + ' ' + ground:>18}" for name, grounds in figures.items() for ground in grounds))
    for key in keys:
        print(f"{key:>16}" + "".join(f"{'none':>18}" if values[key] is None else f"{values[key]:18.3f}" for grounds in figures.values() for values in grounds.values()))

    tropics = figures["tropics"]
    checks.append(check("tropical land screen less the same rows' sea skin", True, f"{tropics['land']['screen K'] - tropics['sea']['skin K']:+.2f} K", note=True))
    checks.append(check("verdict for tropical land", True, land_verdict(tropics["land"]), note=True))

    if args.cells is not None:
        cell_paths = args.cells or sorted(bench_dir("weather_earth_climate_probe").glob("*.weather.groundcell.csv"))[-2:]
        for cell_path in cell_paths:
            checks.extend(land_cell_summary(cell_path, year_s))
    if args.years:
        checks.extend(land_by_year(rows, year_s))
    if args.elevation:
        map_path = trace_beside(path, "map")
        for year in args.elevation:
            checks.extend(elevation_split(map_path, year_s, year))
    return report("land", checks)


def year_of_row(row: dict, opened_s: float, year_s: float) -> int:
    return int(math.floor((row["time_s"] - 0.5 * row["span_s"] - opened_s) / year_s))


def land_by_year(rows: list[dict], year_s: float) -> list[check]:
    opened_s = rows[0]["time_s"] - rows[0]["span_s"]
    tropical = lambda row: abs(row["latitude_deg"]) <= land_bands[0][2]
    years: dict[int, list[dict]] = {}
    for row in rows:
        if tropical(row):
            years.setdefault(year_of_row(row, opened_s, year_s), []).append(row)
    whole = [year for year, members in sorted(years.items()) if math.fsum(row["span_s"] for row in members if row["ground"] == "land") / max(len({row["row"] for row in members if row["ground"] == "land"}), 1) >= year_s - day_s]
    columns = ("rain", "evaporation", "potential", "E/Epot", "transpired", "runoff", "soil water mm", "wetness", "land-sea K", "cloud", "sensible W", "latent W", "no_buoyancy", "sea no_buoyancy", "deep")
    print(f"Tropical land (within {land_bands[0][2]:g} deg) by planet year, counted from the run's first row; water in mm a day; land-sea is the land screen less the sea screen of the same band")
    print(f"{'year':>4}" + "".join(f"{name:>16}" for name in columns))
    figures: dict[int, dict[str, float]] = {}
    for year in sorted(years):
        lands = [row for row in years[year] if row["ground"] == "land"]
        seas = [row for row in years[year] if row["ground"] == "sea"]
        land = land_year_figures(lands)
        sea = land_year_figures(seas)
        figures[year] = {
            "rain": land["rain"],
            "evaporation": land["evaporation"],
            "potential": land["potential"],
            "E/Epot": land["E/Epot"],
            "transpired": land["transpired"],
            "runoff": land["runoff"],
            "soil water mm": land["soil water mm"],
            "wetness": land["wetness"],
            "land-sea K": land["screen K"] - sea["screen K"],
            "cloud": land["cloud"],
            "sensible W": land["sensible W"],
            "latent W": land["latent W"],
            "no_buoyancy": land["no_buoyancy"],
            "sea no_buoyancy": sea["no_buoyancy"],
            "deep": land["deep"],
        }
        print(f"{year + 1:>4}" + "".join(f"{figures[year][name]:16.3f}" for name in columns) + ("" if year in whole else "  (part year)"))
    if not whole:
        return [check("tropical land by year", False, "the trace holds no whole planet year")]
    last = whole[-1]
    judged = figures[last]
    return [
        check(f"tropical land rains at least {land_year_rain_mm_day:g} mm a day in year {last + 1}", judged["rain"] >= land_year_rain_mm_day, f"{judged['rain']:.3f} mm a day"),
        check(f"tropical land finds no buoyancy no more often than the sea in year {last + 1}", judged["no_buoyancy"] <= judged["sea no_buoyancy"], f"land {judged['no_buoyancy']:.3f}, sea {judged['sea no_buoyancy']:.3f} of cell-steps"),
    ]


def elevation_split(map_path: Path, year_s: float, year: int) -> list[check]:
    maps = whole_maps(map_path, year_s)
    if year < 1 or year > len(maps):
        return [check(f"elevation split of {map_path.name} in year {year}", False, f"the map trace holds {len(maps)} whole planet years")]
    year_map = maps[year - 1]
    tropical = [row for row in year_map if abs(row["latitude_deg"]) <= land_bands[0][2]]
    seas: dict[float, list[dict]] = {}
    for row in tropical:
        if row["land"] == 0.0:
            seas.setdefault(row["latitude_deg"], []).append(row)
    lands = [row for row in tropical if row["land"] == 1.0 and row["land_ice"] == 0.0 and row["latitude_deg"] in seas]
    sea_of = {latitude: math.fsum(row["surface_temperature_k"] for row in rows) / len(rows) for latitude, rows in seas.items()}
    for row in lands:
        row["deficit_k"] = row["screen_temperature_k"] - sea_of[row["latitude_deg"]]
        row["height_km"] = row["height_m"] / 1000.0
    deficit = cos_mean(lands, "deficit_k")
    height = cos_mean(lands, "height_km")
    parts = ", ".join(f"at {lapse:g} K/km the lapse part is {-lapse * height:+.2f} K and the rest {deficit + lapse * height:+.2f} K" for lapse in elevation_lapse_k_km)
    return [check(
        f"tropical land screen less the same rows' sea surface in year {year} of {map_path.parent.name}/{map_path.name.split('.')[0]}",
        True,
        f"{deficit:+.2f} K over {len(lands)} land cells of mean height {height * 1000.0:.0f} m; {parts}",
        note=True,
    )]


def read_diurnal(path: Path) -> list[dict]:
    with path.open(newline="", encoding="utf-8") as file:
        return [{key: value if key == "ground" else float(value) for key, value in row.items()} for row in csv.DictReader(file)]


def diurnal_mean(rows: list[dict], column: str, weight_of) -> float:
    weights = [math.cos(math.radians(row["latitude_deg"])) * row["steps"] * weight_of(row) for row in rows]
    whole = math.fsum(weights)
    return math.fsum(weight * row[column] for weight, row in zip(weights, rows)) / whole if whole > 0.0 else math.nan


diurnal_columns = (
    ("no_base", "no base", lambda row: 1.0),
    ("no_buoyancy", "no buoy", lambda row: 1.0),
    ("shallow", "shallow", lambda row: 1.0),
    ("deep", "deep", lambda row: 1.0),
    ("deep_flowing", "deep flows", lambda row: row["deep"]),
    ("deep_held_by_boundary", "deep held", lambda row: row["deep"]),
    ("deep_available_j_kg", "CAPE", lambda row: row["deep"]),
    ("deep_boundary_j_kg", "PCAPE_bl", lambda row: row["deep"]),
    ("base_flux_kg_m2_s", "flux", lambda row: 1.0),
    ("condensed", "condensed", lambda row: 1.0),
    ("stalled", "stalled", lambda row: 1.0),
    ("freed", "freed", lambda row: 1.0),
    ("condensation_m", "LCL m", lambda row: row["condensed"]),
    ("free_convection_m", "LFC m", lambda row: row["freed"]),
    ("inhibition_j_kg", "CIN", lambda row: row["freed"]),
    ("mixed_layer_m", "mixed m", lambda row: 1.0),
    ("sensible_w_m2", "sensible", lambda row: 1.0),
    ("latent_w_m2", "latent", lambda row: 1.0),
    ("screen_temperature_k", "screen K", lambda row: 1.0),
    ("relative_humidity", "RH", lambda row: 1.0),
    ("precipitation_mm_day", "rain", lambda row: 1.0),
)


def diurnal_figures(rows: list[dict]) -> dict[str, float]:
    return {column: diurnal_mean(rows, column, weight_of) for column, _, weight_of in diurnal_columns}


def check_diurnal(args: argparse.Namespace) -> int:
    path = args.trace or latest_trace("weather_earth_climate_probe", "diurnal")
    path = path if path.name.endswith(".diurnal.csv") else trace_beside(path, "diurnal")
    rows = read_diurnal(path)
    if args.year is not None:
        year_s = orbital_period_s(read_planet(args.planet))
        first_s = min(row["time_s"] for row in rows)
        rows = [row for row in rows if int(math.floor((row["time_s"] - first_s) / year_s)) == args.year - 1]
    checks = [check(f"{path.parent.name}/{path.name}", bool(rows), f"{len(rows)} rows" if rows else "no rows")]
    if not rows:
        return report("diurnal", checks)
    print(
        "Cells within 12 deg by local solar hour of the primary star, land and sea apart, weighted by cos latitude times cell-steps. "
        "Shares of cell-steps unless named: deep flows and deep held are shares of the deep clouds, CAPE and PCAPE_bl their means; "
        "condensed, stalled and freed are the test parcel's shares that reach a condensation level, stop at the first edge at or above it, "
        "and find free convection within 350 hPa; LCL and LFC are heights above the ground where found; CIN is the inhibition below the LFC; "
        "flux is the mean base mass flux in kg/(m^2 s); rain in mm a day"
    )
    by_ground: dict[str, dict[int, dict[str, float]]] = {}
    for ground in ("land", "sea"):
        members = [row for row in rows if row["ground"] == ground]
        if not members:
            continue
        print(f"\n{ground}")
        print(f"{'hour':>4}" + "".join(f"{title:>11}" for _, title, _ in diurnal_columns))
        by_ground[ground] = {}
        for hour in range(24):
            here = [row for row in members if int(row["solar_hour"]) == hour]
            if not here:
                continue
            figures = diurnal_figures(here)
            by_ground[ground][hour] = figures
            print(f"{hour:>4}" + "".join(f"{figures[column]:11.4g}" for column, _, _ in diurnal_columns))
    if "land" not in by_ground or "sea" not in by_ground:
        checks.append(check("land and sea both present", False, ", ".join(by_ground)))
        return report("diurnal", checks)

    day = {ground: diurnal_figures([row for row in rows if row["ground"] == ground and int(row["solar_hour"]) in diurnal_day_hours]) for ground in ("land", "sea")}
    hours = f"{diurnal_day_hours.start:02d}-{diurnal_day_hours.stop:02d}"
    for ground in ("land", "sea"):
        figures = day[ground]
        checks.append(check(
            f"{ground} by day ({hours} solar time)",
            True,
            f"no base {figures['no_base']:.3f}, no buoyancy {figures['no_buoyancy']:.3f}, shallow {figures['shallow']:.3f}, deep {figures['deep']:.3f}; "
            f"of deep: flowing {figures['deep_flowing']:.3f}, held by PCAPE_bl {figures['deep_held_by_boundary']:.3f}, CAPE {figures['deep_available_j_kg']:.0f}, PCAPE_bl {figures['deep_boundary_j_kg']:.0f} J/kg; "
            f"condensed {figures['condensed']:.3f}, stalled {figures['stalled']:.3f}, freed {figures['freed']:.3f}, LCL {figures['condensation_m']:.0f} m, LFC {figures['free_convection_m']:.0f} m, CIN {figures['inhibition_j_kg']:.1f} J/kg, mixed layer {figures['mixed_layer_m']:.0f} m; rain {figures['precipitation_mm_day']:.2f} mm a day",
            note=True,
        ))
    land = day["land"]
    sea = day["sea"]
    if land["no_base"] > diurnal_no_base_share:
        verdict = f"1, no condensation: land finds no cloud base on {land['no_base']:.3f} > {diurnal_no_base_share:g} of daytime steps; the boundary layer cannot condense, which is not a convection defect"
    elif land["deep"] >= diurnal_deep_found_share and 1.0 - land["deep_flowing"] > diurnal_held_share:
        verdict = f"2, closure: deep clouds on {land['deep']:.3f} of daytime steps, of which {1.0 - land['deep_flowing']:.3f} > {diurnal_held_share:g} close to no flux ({land['deep_held_by_boundary']:.3f} held by PCAPE_bl)"
    elif land["no_buoyancy"] - sea["no_buoyancy"] >= diurnal_buoyancy_gap and land["freed"] / max(land["condensed"], 1e-12) >= diurnal_freed_share:
        verdict = f"3, trigger: land stops at its base {land['no_buoyancy'] - sea['no_buoyancy']:.3f} >= {diurnal_buoyancy_gap:g} more often than the sea, and {land['freed'] / max(land['condensed'], 1e-12):.3f} of its condensing parcels find free convection within reach (CIN {land['inhibition_j_kg']:.1f} J/kg)"
    else:
        verdict = "4, convection already fires by day: no rule above holds"
    checks.append(check("the rule fixed in scoping, on daytime tropical land against sea", True, verdict, note=True))
    return report("diurnal", checks)


def check_earth(args: argparse.Namespace) -> int:
    planet = read_planet(args.planet)
    year_s = orbital_period_s(planet)
    climate_path = args.trace or latest_trace("climate_bake/earth", "climate")
    label = f"{climate_path.parent.name}/{climate_path.name.split('.')[0]}"
    checks: list[check] = []
    budgets = read_numeric_trace(trace_beside(climate_path, "budget"))
    ends = bake_year_ends(budgets, year_s)
    if len(ends) < args.years:
        checks.append(check(f"{args.years} whole planet years to judge", False, f"not judged yet: {label} holds {len(ends)} whole planet years of {year_s / day_s:.2f} days"))
        return report("earth", checks)
    begin_s = ends[-args.years - 1] if len(ends) > args.years else 0.0
    end_s = ends[-1]
    climate = between(read_numeric_trace(climate_path), begin_s, end_s)
    parts = [rows for rows in map_parts(trace_beside(climate_path, "map")) if begin_s + whole_map_slack_s < rows[0]["time_s"] <= end_s + whole_map_slack_s]
    finite = all(row["finite"] == 1.0 for row in climate) and all(row["finite"] == 1.0 for rows in parts for row in rows)
    checks.append(check(
        "the judged window",
        finite and bool(parts),
        f"{label}: planet years {len(ends) - args.years + 1} to {len(ends)} of {year_s / day_s:.2f} days, from {begin_s / day_s:.2f} d to {end_s / day_s:.2f} d; "
        f"{len({row['time_s'] for row in climate})} daily intervals and {len(parts)} map parts, " + ("every row finite" if finite else "some row not finite"),
    ))

    surface = zonal_annual_mean(climate, "surface_temperature_k")
    rain = zonal_annual_mean(climate, "precipitation_mm_day")
    global_surface = area_weighted(surface)
    global_rain = area_weighted(rain)
    checks.append(check(
        f"criterion 5: global mean surface temperature between {global_temperature_range_k[0]:g} and {global_temperature_range_k[1]:g} K",
        within(global_surface, global_temperature_range_k),
        f"{global_surface:.2f} K, the screen over land and sea ice and the sea over open water as earth_bands.json measures it; the skin's mean is {area_weighted(zonal_annual_mean(climate, 'skin_temperature_k')):.2f} K",
    ))
    checks.append(check(
        f"criterion 5: global mean precipitation between {global_precipitation_range_mm_per_day[0]:g} and {global_precipitation_range_mm_per_day[1]:g} mm a day",
        within(global_rain, global_precipitation_range_mm_per_day),
        f"{global_rain:.3f} mm a day",
    ))

    row_height = 180.0 / len(surface)
    seasons = {"year": tuple(range(year_parts)), "dec_feb": (11, 0, 1), "jun_aug": (5, 6, 7)}
    for season, months in seasons.items():
        picked = [row for row in climate if year_part(row["time_s"], row["span_s"], year_s) in months]
        profile = zonal_annual_mean(picked, "surface_temperature_k")
        for band in reference.read_json(reference.bands_path)["rows"]:
            observed = band["temperature_c"][season] + melting_point_k
            simulated = band_mean(profile, band["south_deg"], band["north_deg"], row_height)
            checks.append(check(
                f"criterion 5: {season} surface temperature of the {band['south_deg']:+.0f} to {band['north_deg']:+.0f} deg band within {band_tolerance_k:g} K of observed",
                abs(simulated - observed) <= band_tolerance_k,
                f"{simulated:.2f} K against {observed:.2f} K, {simulated - observed:+.2f} K",
            ))

    checks.extend(rain_shape_checks("criterion 5", rain))

    columns = int(planet["Surface"]["columns"])
    rows = int(planet["Surface"]["rows"])
    registry = reference.read_json(reference.sites_path)
    monthly: dict[tuple[int, int], list[float]] = {}
    for part in parts:
        month = year_part(part[0]["time_s"], part[0]["span_s"], year_s)
        for row in part:
            held = monthly.setdefault((int(row["row"]), int(row["column"])), [0.0] * year_parts)
            held[month] += row["precipitation_mm_day"] * row["span_s"] / day_s
    mumbai_cell = site_cell(registry_site(registry, "Mumbai"), columns, rows)
    mumbai = monthly[mumbai_cell]
    wet = math.fsum(mumbai[month] for month in (5, 6, 7, 8))
    dry = math.fsum(mumbai[month] for month in (11, 0, 1, 2))
    checks.append(check(
        f"criterion 5: at the cell holding Mumbai, June to September rain is at least {monsoon_ratio:g} times December to March rain",
        wet >= monsoon_ratio * dry,
        f"cell {mumbai_cell}: {wet:.1f} mm against {dry:.1f} mm over the window; by month " + ", ".join(f"{month + 1}: {value:.1f}" for month, value in enumerate(mumbai)),
    ))
    cairo_cell = site_cell(registry_site(registry, "Cairo"), columns, rows)
    cairo = math.fsum(monthly[cairo_cell]) * day_s / (end_s - begin_s)
    checks.append(check(
        f"criterion 5: annual rain at the cell holding Cairo is under {desert_share:g} of the global mean",
        cairo < desert_share * global_rain,
        f"cell {cairo_cell}: {cairo:.3f} mm a day against a global mean of {global_rain:.3f} mm a day",
    ))

    joined = joined_map(parts)
    gas_constant = quantity(planet["Atmosphere"]["specific_gas_constant"])
    gravity = gravitational_constant * quantity(planet["Planet"]["mass"]) / quantity(planet["Planet"]["radius"]) ** 2
    fields = {
        "surface_temperature_k": lambda row: row["surface_temperature_k"],
        "precipitation_mm_day": lambda row: row["precipitation_mm_day"],
        "sea_level_pressure_hpa": lambda row: row["surface_pressure_hpa"] * math.exp(gravity * row["height_m"] / (gas_constant * (row["screen_temperature_k"] + sea_level_lapse_k_m * row["height_m"]))),
    }
    out = args.out or climate_path.with_name(f"{climate_path.name.split('.')[0]}.maps")
    for name, value_of in fields.items():
        values = {(int(row["row"]), int(row["column"])): value_of(row) for row in joined}
        checks.append(check(f"map of {name}", True, write_map_png(model_display_rows(values, columns, rows), out / f"{name}.png", name), note=True))
    for name in ("land", "ice", "height"):
        cells = [quantity(text) for text in planet["Surface"][name].split(",")]
        values = {(cell // columns, cell % columns): value for cell, value in enumerate(cells)}
        checks.append(check(f"map of the description's {name}", True, write_map_png(model_display_rows(values, columns, rows), out / f"surface_{name}.png", name), note=True))
    return report("earth", checks)


def write_planet_surface(args: argparse.Namespace) -> int:
    text = args.planet.read_text(encoding="utf-8")
    if list(read_planet(args.planet))[-1] != "Sources":
        raise SystemExit(f"{args.planet.name} must end with its [Sources] section")
    lines = reference.planet_surface_lines(reference.read_json(args.file), reference.model_columns, reference.model_rows)
    args.planet.write_text(reference.with_planet_surface(text, lines), encoding="utf-8")
    cells = reference.planet_surface(reference.read_json(args.file), reference.model_columns, reference.model_rows)
    print(f"wrote the [Surface] of {args.planet}: {reference.model_columns} by {reference.model_rows} cells, {sum(1 for share in cells['land'] if share > 0.0)} with land")
    return 0


def regrid(args: argparse.Namespace) -> int:
    reference.write_json(args.out, reference.regrid_surface(reference.read_json(args.file), args.lon, args.lat))
    print(f"wrote {args.out}: {args.lon} by {args.lat} cells")
    return 0


def main() -> int:
    parser = argparse.ArgumentParser(description="Checks of the weather system against references, from the traces its probe scenarios write.")
    commands = parser.add_subparsers(dest="command", required=True)

    fetching = commands.add_parser("fetch-reference", help="fetch the Sun's position and its rise and set times for every site and date in the Earth sun probe traces")
    fetching.add_argument("--traces", type=Path, nargs="+", help="star traces of weather_sun_probe_* runs; defaults to the newest of each")
    fetching.add_argument("--planet", type=Path, default=earth_planet_path, help="the planet description, for its epoch")
    fetching.add_argument("--out", type=Path, default=earth_reference_path, help="where to write the reference")
    fetching.set_defaults(run=fetch_reference)

    sun = commands.add_parser("sun", help="criterion 1's sun position, sunrise and sunset checks from weather_sun_probe_* traces")
    sun.add_argument("--traces", type=Path, nargs="+", help="star traces of weather_sun_probe_* runs; defaults to the newest of each")
    sun.add_argument("--planet", type=Path, default=earth_planet_path, help="the planet description, for its epoch")
    sun.add_argument("--reference", type=Path, default=earth_reference_path, help="the fetched reference")
    sun.set_defaults(run=check_sun)

    insolation = commands.add_parser("insolation", help="criterion 1's two-star energy check from a weather_twin_year_probe trace")
    insolation.add_argument("--trace", type=Path, help="star trace of a weather_twin_year_probe run; defaults to the newest")
    insolation.add_argument("--planet", type=Path, default=twin_planet_path, help="the two-star planet description")
    insolation.add_argument("--checkpoints", type=Path, default=twin_checkpoints_path, help="the hand-worked checkpoints")
    insolation.set_defaults(run=check_insolation)

    repeat = commands.add_parser("repeat", help="the two newest traces of each probe scenario must be the same file, byte for byte; with --against, the newest trace of each kind must be the opening lines of a reference run's trace")
    repeat.add_argument("--scenarios", nargs="+", default=[*sun_probe_scenarios, twin_probe_scenario, column_probe_scenario, profile_probe_scenario, sea_probe_scenario, held_suarez_scenario, held_suarez_margin_scenario, resting_mountain_scenario], help="probe scenarios to compare")
    repeat.add_argument("--against", type=Path, help="any trace of a longer reference run, such as a weather_held_suarez_margin_probe zonal trace; each kind of the newest trace of every --scenarios run is compared with the reference's trace of that kind, line for line, over the shorter run's length")
    repeat.set_defaults(run=check_repeat)

    held_suarez = commands.add_parser("heldsuarez", help="criterion 3's Held-Suarez benchmark: jets, surface easterlies, hemispheric symmetry and air mass, from a weather_held_suarez_probe trace")
    held_suarez.add_argument("--scenario", default=held_suarez_scenario, help=f"the probe whose newest run is read: {held_suarez_scenario}, or {held_suarez_margin_scenario} with --through 1216")
    held_suarez.add_argument("--trace", type=Path, help="zonal trace of a Held-Suarez probe run; defaults to the newest of --scenario; its globe trace is read from beside it")
    held_suarez.add_argument("--through", type=float, help=f"judge criterion 3's statistics on days {held_suarez_spin_up_days:g} to this many days only, and judge the whole run as the stability margin ({held_suarez_margin_days:g} days, all finite)")
    held_suarez.set_defaults(run=check_held_suarez)

    dynamics = commands.add_parser("dynamics", help="the global model's step-by-step polar record (Weather.trace.dynamics): per step, the corner row and layer with the largest eddy wind, its zonal wavenumbers, and the eddy power of each wind tendency term there")
    dynamics.add_argument("--scenario", default=held_suarez_scenario, help="the probe whose newest dynamics_wind trace is read")
    dynamics.add_argument("--trace", type=Path, help="a dynamics_wind trace; defaults to the newest of --scenario")
    dynamics.add_argument("--every", type=int, default=6, help="report every this many steps")
    dynamics.set_defaults(run=check_dynamics)

    rest = commands.add_parser("rest", help="resting stratified air over the DCMIP 2012 test 2-0 ring mountain stays near rest, from a weather_resting_mountain_probe trace")
    rest.add_argument("--trace", type=Path, help="globe trace of a weather_resting_mountain_probe run; defaults to the newest")
    rest.set_defaults(run=check_rest)

    cost = commands.add_parser("cost", help="wall seconds per simulated day of the global model, timed by its own samples inside the measured frames, and thread-seconds per simulated day of each weather zone from the bench summary that run wrote; for the aquaplanet cost probe, the bake and Earth-suite projections of criteria 10 and 12")
    cost.add_argument("--scenario", default=cost_scenario, help="the probe whose newest run is read")
    cost.add_argument("--log", type=Path, help="Sandbox log of the run, whose scenario and budget trace are read from the globe trace it wrote; defaults to the log of the newest globe trace of --scenario")
    cost.set_defaults(run=check_cost)

    budget = commands.add_parser("budget", help="the global model's energy residual split into what the dynamics, the water transport, the physics' corner winds and the column's frictional heating create, from a moist global run's budget trace")
    budget.add_argument("--scenario", default=aquaplanet_cost_scenario, help="the probe whose newest budget trace is read")
    budget.add_argument("--trace", type=Path, help="a budget trace; defaults to the newest of --scenario")
    budget.add_argument("--since", type=float, default=30.0, help="days after the first interval from which the mean split is taken")
    budget.set_defaults(run=check_budget)

    aquaplanet = commands.add_parser("aquaplanet", help="criterion 4's first two items on the last year of a baked aquaplanet run: the settled surface temperature, the top-of-atmosphere balance, the energy residual, and where rain peaks and dries out")
    aquaplanet.add_argument("--scenario", default=aquaplanet_climate_scenario, help="the probe whose newest climate trace is read")
    aquaplanet.add_argument("--trace", type=Path, help="a climate trace; its budget trace is read from beside it; defaults to the newest of --scenario")
    aquaplanet.set_defaults(run=check_aquaplanet)

    spinup = commands.add_parser("spinup", help="a climate bake's spin-up from the trace it writes as it runs, settled or not: no global overcast after the first days, each planet year's balance, surface, sea, albedo, cloud, sea ice and ice edges, the months of the first and the last whole year, and on request the last whole year's zonal split of ice, albedo and the air's poleward heat transport")
    spinup.add_argument("--scenario", default=aquaplanet_bake_traces, help="the folder under the bench directory whose newest climate trace is read")
    spinup.add_argument("--trace", type=Path, help="a bake's climate trace; its budget trace is read from beside it; defaults to the newest of --scenario")
    spinup.add_argument("--log", type=Path, help="the bake's Sandbox log or console output, whose opening line gives the planet year; defaults to the engine log that names the trace, which a running bake has not written yet")
    spinup.add_argument("--zonal", action="store_true", help="print the last whole year's zonal split: ice cover, albedo, surface temperature and its difference from the sea, the air's northward heat transport and, where the trace has it, the sea's lateral heating and northward transport by row")
    spinup.add_argument("--tilt-range", action="store_true", help="judge the last whole year by criterion 4's 0 deg tilt reading, as experiments does on a settled bake: the yearly range of the monthly zonal mean surface temperature in every open-sea row; for a year probe of a planet without tilt")
    spinup.add_argument("--year", type=int, help="with --zonal or --tilt-range: the planet year they read, counted from 1, instead of the last whole year; a bake's first year compares with a year probe's")
    spinup.add_argument("--rows", action="store_true", help="print, by row, cloud, low cloud, albedo, the lowest air minus the sea and the column's vapour over days 0-5, 5-16, 16-30 and 30-60")
    spinup.add_argument("--against", type=Path, help="with --rows: another run's climate trace, whose rows are printed beside this run's")
    spinup.set_defaults(run=check_spinup)

    ape = commands.add_parser("ape", help="the fixed-sea APE CONTROL diagnostic: the top-of-atmosphere radiation split into absorbed sunlight, outgoing longwave and their clear-sky and cloud parts, judged against the numbers Blackburn and others (2013) state for the experiment's models")
    ape.add_argument("--scenario", default=ape_scenario, help="the probe whose newest climate trace is read")
    ape.add_argument("--trace", type=Path, help="a climate trace; its zonal trace is read from beside it; defaults to the newest of --scenario")
    ape.add_argument("--days", type=float, default=ape_window_days, help="the window at the end of the run that is judged, in days")
    ape.add_argument("--against", type=Path, help="a second run from another start, as a climate trace or a scenario name; the two must settle to one state")
    ape.set_defaults(run=check_ape)

    feedback = commands.add_parser("feedback", help="the top-of-atmosphere feedback, all-sky, clear-sky and by cloud part, from APE CONTROL and its uniformly warmed sea (CFMIP aqua4K), as the change in net radiation per kelvin of surface warming")
    feedback.add_argument("--control", type=Path, help="the control's climate trace; defaults to the newest APE CONTROL probe")
    feedback.add_argument("--warm", type=Path, help="the warmed run's climate trace; defaults to the newest warm probe")
    feedback.add_argument("--days", type=float, default=ape_window_days, help="the window at the end of each run that is averaged, in days")
    feedback.set_defaults(run=check_feedback)

    transport = commands.add_parser("transport", help="the air's northward energy transport by row edge from the dynamics' own mass fluxes, split into dry static and latent energy and into steady and transient mean meridional and eddy parts, against the transport the climate trace implies and the published values in ape_reference.json")
    transport.add_argument("--scenario", default=ape_scenario, help="the probe whose newest overturning trace is read")
    transport.add_argument("--trace", type=Path, help="an overturning trace; its climate trace is read from beside it; defaults to the newest of --scenario")
    transport.add_argument("--days", type=float, default=ape_window_days, help="the window at the end of the run that is averaged, in days")
    transport.set_defaults(run=check_transport)

    heating = commands.add_parser("heating", help="the warming of each process, the dynamics and the energy fixer by layer near the equator, from the heating trace the APE probes write beside their climate trace")
    heating.add_argument("--scenario", default=ape_scenario, help="the probe whose newest heating trace is read")
    heating.add_argument("--trace", type=Path, help="a heating trace; defaults to the newest of --scenario")
    heating.add_argument("--days", type=float, default=ape_window_days, help="the window at the end of the run that is averaged, in days")
    heating.add_argument("--reach", type=float, default=lid_reach_deg, help="the latitude within which rows are averaged, in degrees")
    heating.add_argument("--below-sigma", type=float, default=1.0, help="print only the layers whose sigma is at most this")
    heating.set_defaults(run=check_heating)

    convection = commands.add_parser("convection", help="what decided each column's convection near the equator (no cloud base, no buoyancy above it, a shallow or a deep closure) and the deep closure's CAPE and boundary-layer term, from the convection trace the APE probes write beside their climate trace")
    convection.add_argument("--scenario", default=ape_scenario, help="the probe whose newest convection trace is read")
    convection.add_argument("--trace", type=Path, help="a convection trace; defaults to the newest of --scenario")
    convection.add_argument("--days", type=float, default=ape_window_days, help="the window at the end of the run that is averaged, in days")
    convection.add_argument("--reach", type=float, default=lid_reach_deg, help="the latitude within which rows are averaged, in degrees")
    convection.add_argument("--band", type=latitude_band, help="LO,HI: average the rows whose latitude lies between LO and HI degrees from the equator in either hemisphere, in place of --reach")
    convection.set_defaults(run=check_convection)

    seasons = commands.add_parser("seasons", help="whether the seasons or the heat-storing sea build the aquaplanet bake's tropical cloud: the band near the equator's cloud by level, albedo, shortwave cloud effect, sea, rain and deep share, whole and in each day's winter and summer hemisphere, and the global top-of-atmosphere balance, for the bake's first year (the deck), a fixed-sea run (clear), a control and each run; a run reproduces the deck when its shortwave cloud effect is nearer the deck's than the clear run's")
    seasons.add_argument("runs", type=Path, nargs="*", default=[Path(scenario) for scenario in season_scenarios], help="runs to judge, as climate traces or scenario names, each over its last --year days")
    seasons.add_argument("--deck", type=Path, default=Path(aquaplanet_bake_traces), help="the bake whose first --year days are the deck, as a climate trace or a folder under the bench directory")
    seasons.add_argument("--clear", type=Path, default=Path(ape_scenario), help="the fixed-sea run whose last --clear-days days are the clear reference, as a climate trace or a scenario name")
    seasons.add_argument("--control", type=Path, default=Path(aquaplanet_year_scenario), help="a run of the deck's planet from the bake's start, as a climate trace or a scenario name; it must reproduce the deck")
    seasons.add_argument("--year", type=float, default=year_days, help="the days of the deck and of each run that are judged")
    seasons.add_argument("--clear-days", type=float, default=ape_window_days, help="the days at the end of the clear run that are judged")
    seasons.add_argument("--band", type=float, nargs=2, default=season_band_deg, metavar=("LOW_DEG", "HIGH_DEG"), help="the band of latitude in each hemisphere")
    seasons.set_defaults(run=check_seasons)

    experiments = commands.add_parser("experiments", help="criterion 4's aquaplanet experiments on the settled year of each planet's bake, with the owner's readings: no tilt (yearly range of the sea temperature under 1 K in every row), the rain band's seasonal shift in each hemisphere's warmest season, a quarter of the rotation rate (overturning cell edge and equator-to-pole difference), the greenhouse and distance series, one face toward the star (10 stable years, rain near the point under the star, day side 20 K warmer) and 0.1 bar (the land patch's daily range at least doubled); each experiment planet must differ from its base planet only in its declared values")
    experiments.add_argument("--control", type=Path, help="the control bake's climate trace; defaults to the newest under climate_bake/aquaplanet")
    for planet in (planet for planet in experiment_planets if not planet.judged_by_run):
        experiments.add_argument(f"--{planet.name}", type=Path, help=f"the climate trace of the {planet.stem} bake; defaults to the newest under climate_bake/{planet.stem}")
    experiments.add_argument("--log", action="append", default=[], metavar="NAME=PATH", help="the Sandbox log of a bake, for its planet year, where the log that names the trace cannot be found; NAME is control or an experiment's name")
    experiments.add_argument("--control-overturning", type=Path, help=f"the control continuation's overturning trace; defaults to the newest of {aquaplanet_climate_scenario}")
    experiments.add_argument("--quarter-overturning", type=Path, help=f"the quarter rotation continuation's overturning trace; defaults to the newest of {experiment_quarter_scenario}")
    experiments.add_argument("--locked-run", type=Path, help=f"a trace of the locked planet's fixed-length run (weather_aquaplanet_locked_decade); defaults to the newest map trace under {experiment_locked_runs}")
    experiments.set_defaults(run=check_experiments)

    cloud = commands.add_parser("cloud", help="the low cloud of a latitude band in each hemisphere: what each process (sunlight, longwave, mixing, shallow and deep convection, layer cloud, falling precipitation, the dynamics) does to every low layer's water, condensate, cloud fraction and saturation excess, the deck layer and the stability above it (LTS and EIS), the convection decisions and how much of the precipitation formed evaporates as it falls, from the heating, climate and convection traces of a heating-traced global run; judged on the band's mean low cloud")
    cloud.add_argument("--scenario", default=aquaplanet_year_scenario, help="the probe whose newest heating trace is read")
    cloud.add_argument("--trace", type=Path, help="a heating trace; its climate and convection traces are read from beside it; defaults to the newest of --scenario")
    cloud.add_argument("--window", type=float, nargs=2, default=trade_window_days, metavar=("FROM_DAY", "TO_DAY"), help="the days of the run that are averaged")
    cloud.add_argument("--band", type=float, nargs=2, default=trade_band_deg, metavar=("LOW_DEG", "HIGH_DEG"), help="the band of latitude in each hemisphere")
    cloud.add_argument("--top-sigma", type=float, default=trade_top_sigma, help="the layers at or below this sigma are printed and searched for the deck")
    cloud.add_argument("--against", type=Path, help="another heating-traced run, as a heating trace or a scenario name (such as weather_ape_control_probe), whose rows at the band's sea temperature are printed the same way")
    cloud.add_argument("--against-days", type=float, default=ape_window_days, help="the window at the end of the --against run that is averaged, in days")
    cloud.set_defaults(run=check_cloud)

    cloud_cell = commands.add_parser("cloudcell", help="one global cell's layer-cloud stage step by step (Weather.trace.cloud_cell), by layer: how often it is overcast and clear and switches between them, the fraction the clip adds under warming and under cooling forcing, what each cloud process moves over the window, and which earlier stage or the dynamics brought the saturation excess the clip removes")
    cloud_cell.add_argument("--scenario", default=aquaplanet_year_scenario, help="the probe whose newest cloud cell trace is read")
    cloud_cell.add_argument("--trace", type=Path, help="a cloud cell trace; defaults to the newest of --scenario")
    cloud_cell.add_argument("--window", type=float, nargs=2, metavar=("FROM_DAY", "TO_DAY"), help="only the steps in these days; defaults to every step in the trace")
    cloud_cell.set_defaults(run=check_cloud_cell)

    surface = commands.add_parser("surface", help="the exchange with the surface by latitude: wind, effective wind, stability, roughness, exchange coefficients and their neutral 10 m values against the IFS sea surface, the skin-to-air gaps and the fluxes, from the surface trace the APE probes write beside their climate trace")
    surface.add_argument("--scenario", default=ape_scenario, help="the probe whose newest surface trace is read")
    surface.add_argument("--trace", type=Path, help="a surface trace; defaults to the newest of --scenario")
    surface.add_argument("--days", type=float, default=ape_window_days, help="the window at the end of the run that is averaged, in days")
    surface.add_argument("--reach", type=float, default=lid_reach_deg, help="the latitude within which rows are averaged, in degrees")
    surface.set_defaults(run=check_surface)

    climate_repeat = commands.add_parser("climate-repeat", help="criterion 10: baked climate files of one planet description must be the same file, byte for byte")
    climate_repeat.add_argument("files", type=Path, nargs="+", help="the .gclimate files of two or more bakes")
    climate_repeat.set_defaults(run=check_climate_repeat)

    column = commands.add_parser("column", help="criterion 2's energy and water budgets, and the daily cycle, at every site of a column probe trace")
    column.add_argument("--trace", type=Path, help="column trace of a column probe run; defaults to the newest of --scenario")
    column.add_argument("--scenario", default=column_probe_scenario, choices=(column_probe_scenario, sea_probe_scenario, global_column_scenario), help="the probe whose newest trace is judged: the reference stations, the sea test columns, or the reference stations at the global model's levels and step")
    column.set_defaults(run=check_column)

    wet = commands.add_parser("wet", help="criterion 9's wet ground: the surface is wet after rain and dries by evaporation, at every site of a weather_column_probe trace")
    wet.add_argument("--trace", type=Path, help="column trace of a weather_column_probe run; defaults to the newest")
    wet.set_defaults(run=check_wet)

    glaze = commands.add_parser("glaze", help="criterion 9's icy ground: water on the surface freezes when the surface is below 0 C, at every site of a weather_column_probe trace")
    glaze.add_argument("--trace", type=Path, help="column trace of a weather_column_probe run; defaults to the newest")
    glaze.set_defaults(run=check_glaze)

    seaice = commands.add_parser("seaice", help="sea ice that forms in the cold half of the year and melts in the warm half, with its mass booked, at the sea test columns of a weather_sea_column_probe trace")
    seaice.add_argument("--trace", type=Path, help="column trace of a weather_sea_column_probe run; defaults to the newest")
    seaice.set_defaults(run=check_seaice)

    rhythm = commands.add_parser("rhythm", help="criterion 9's daily rhythm: the solar hour in which rain is most frequent at a site of a weather_column_probe trace")
    rhythm.add_argument("--trace", type=Path, help="column trace of a weather_column_probe run; defaults to the newest")
    rhythm.add_argument("--site", default=rhythm_site, help="the site to judge")
    rhythm.set_defaults(run=check_rhythm)

    phase = commands.add_parser("phase", help="criterion 9's phase rule: snow below a screen wet bulb of -2 C and rain above +3 C, over every site of a weather_column_probe trace")
    phase.add_argument("--trace", type=Path, help="column trace of a weather_column_probe run; defaults to the newest")
    phase.set_defaults(run=check_phase)

    cover = commands.add_parser("cover", help="hourly cloud cover at every site of a weather_column_probe trace: its histogram, its mean by level, and whether the deck breaks")
    cover.add_argument("--trace", type=Path, help="column trace of a weather_column_probe run; defaults to the newest")
    cover.set_defaults(run=check_cover)

    fog = commands.add_parser("fog", help="criterion 9's radiation fog: onsets of screen visibility under 1 km after clear, light-wind hours, and whether they come at night, at every site of a weather_column_probe trace")
    fog.add_argument("--trace", type=Path, help="column trace of a weather_column_probe run; defaults to the newest")
    fog.set_defaults(run=check_fog)

    dew = commands.add_parser("dew", help="criterion 9's dew and frost: whether each forms on the side of 0 C the skin says, and on enough nights, at every site of a weather_column_probe trace")
    dew.add_argument("--trace", type=Path, help="column trace of a weather_column_probe run; defaults to the newest")
    dew.set_defaults(run=check_dew)

    deck = commands.add_parser("deck", help="the overcast profiles of a weather_column_profile_probe trace, sorted by what holds the cloud, with what feeds and drains a visible deck")
    deck.add_argument("--trace", type=Path, help="profile trace of a weather_column_profile_probe run; defaults to the newest; its column trace is read from beside it")
    deck.set_defaults(run=check_deck)

    cloud_profile = commands.add_parser("cloudprofile", help="what each process inside the layer-cloud stage does to every cloudy layer's condensate and cloud fraction at every site of a weather_column_profile_probe trace, averaged over its last days")
    cloud_profile.add_argument("--trace", type=Path, help="profile trace of a weather_column_profile_probe run; defaults to the newest")
    cloud_profile.add_argument("--days", type=float, default=365.0, help="the window at the end of the trace that is averaged, in days")
    cloud_profile.add_argument("--top-hpa", type=float, default=200.0, help="print only layers at or below this pressure")
    cloud_profile.add_argument("--least-fraction", type=float, default=0.2, help="print only layers whose mean cloud fraction is at least this")
    cloud_profile.set_defaults(run=check_cloud_profile)

    snow = commands.add_parser("snow", help="lying snow at every site of a weather_column_probe trace: days it lies, its water, depth and density, and whether it comes and goes with the seasons")
    snow.add_argument("--trace", type=Path, help="column trace of a weather_column_probe run; defaults to the newest")
    snow.set_defaults(run=check_snow)

    normals = commands.add_parser("fetch-normals", help="fetch each site's station record, monthly normals and cloud cover from the sources its entry in earth_sites.json names")
    normals.add_argument("--site", nargs="+", help="sites to fetch, by name; defaults to every site in earth_sites.json")
    normals.set_defaults(run=fetch_normals)

    sites = commands.add_parser("fetch-sites", help="measure each site's distance to the coast and local relief; needs fetch-normals first, for the station's position")
    sites.add_argument("--site", nargs="+", help="sites to measure, by name; defaults to every site in earth_sites.json")
    sites.set_defaults(run=fetch_sites)

    bands = commands.add_parser("fetch-bands", help="reduce observed surface temperature and precipitation to 10 degree latitude bands")
    bands.set_defaults(run=fetch_bands)

    surface = commands.add_parser("fetch-surface", help="reduce land, lakes, ice and height to the 1 degree Earth map")
    surface.set_defaults(run=fetch_surface)

    data = commands.add_parser("data", help="the reference data is complete, sourced and consistent with the scene and with criterion 5")
    data.set_defaults(run=check_data)

    classes = commands.add_parser("koppen", help="Koppen-Geiger class of each site from its normals, against the class in the goal record")
    classes.set_defaults(run=check_koppen)

    rendering = commands.add_parser("map", help="render one field of a latitude-longitude grid file to a PNG")
    rendering.add_argument("--field", required=True, help="the field to render, such as land_fraction or land_height_m")
    rendering.add_argument("--out", type=Path, required=True, help="the PNG to write")
    rendering.add_argument("--file", type=Path, default=reference.surface_path, help="the grid file; defaults to the 1 degree Earth map")
    rendering.add_argument("--low", type=float, help="the value shaded lightest; defaults to the field's least")
    rendering.add_argument("--high", type=float, help="the value shaded darkest; defaults to the field's greatest")
    rendering.set_defaults(run=render_map)

    earth = commands.add_parser("earth", help="criterion 5 on an Earth climate run: global mean surface temperature and rain, each 10 degree band's surface temperature for the year and the two solstice seasons against earth_bands.json, the dry belts and storm tracks, Mumbai's monsoon and Cairo's desert, over the last whole planet years, and the yearly maps of surface temperature, rain and sea-level pressure written as images")
    earth.add_argument("--trace", type=Path, help="the climate trace of an Earth bake or climate run; defaults to the newest climate_bake/earth trace")
    earth.add_argument("--years", type=int, default=1, help="how many of the last whole planet years to judge")
    earth.add_argument("--planet", type=Path, default=earth_planet_path, help="the planet description, for its year, its gas constant, its gravity and its map")
    earth.add_argument("--out", type=Path, help="the folder the map images go to; defaults to <trace stem>.maps beside the trace")
    earth.set_defaults(run=check_earth)

    ice_sheet = commands.add_parser("icesheet", help="the land-ice surface over each part of the year, from a global map trace: skin, daily skin range, skin less snowpack, screen and every surface energy term, by hemisphere and above a height, with the coldest skin and widest range")
    ice_sheet.add_argument("--trace", type=Path, help="a map trace, or any trace beside one; defaults to the newest climate_run/earth map")
    ice_sheet.add_argument("--high", type=float, default=2000.0, help="the height in metres above which land ice is also shown on its own")
    ice_sheet.add_argument("--wide", type=float, default=40.0, help="the daily skin range in kelvins over which cells are counted")
    ice_sheet.set_defaults(run=check_ice_sheet)

    longwave = commands.add_parser("longwave", help="surface longwave down of an Earth climate run split into dry gas, vapour and cloud by 30 degree band for the first days, the year and the solstice seasons, against Prata's (1996) clear-sky reference; the judgement of whether the gas scheme is too transparent in cold air; the surface terms of four regions; and the polar winter columns' heating and optical depths by layer")
    longwave.add_argument("--trace", type=Path, help="the climate trace of an Earth climate run, or any trace beside it; defaults to the newest climate_run/earth trace")
    longwave.add_argument("--planet", type=Path, default=earth_planet_path, help="the planet description, for its year")
    longwave.add_argument("--parts", type=lambda text: [int(part) - 1 for part in text.split(",")], default=[0, 6], help="the parts of the year the regional table shows, counted from 1; defaults to 1,7")
    longwave.add_argument("--polar", type=float, default=70.0, help="the latitude poleward of which the winter columns are averaged")
    longwave.set_defaults(run=check_longwave)

    longwave_fetch = commands.add_parser("fetch-longwave-reference", help="fetch the five clear CIRC Phase I cases and reduce their columns and LBLRTM fluxes to longwave_reference.json")
    longwave_fetch.set_defaults(run=fetch_longwave_reference)

    longwave_reference = commands.add_parser("longwave-reference", help="the clear-sky longwave of the weather_longwave_columns_probe columns: the build against an oracle written from Williams (2026), each grid against the fine grid, the bin counts, each absorber alone, and the published form against LBLRTM on the CIRC Phase I clear cases by spectral band")
    longwave_reference.add_argument("--trace", type=Path, help="the probe's .longwave.csv trace; defaults to the newest")
    longwave_reference.add_argument("--source", choices=("isothermal", "linear"), default="linear", help="the layer source the build was compiled with: isothermal layers (Williams 2026, before stage 5 task 10) or linear in optical depth")
    longwave_reference.set_defaults(run=check_longwave_reference)

    shortwave_reference = commands.add_parser("shortwave-reference", help="the clear-sky shortwave of the weather_longwave_columns_probe columns: the build against Tools/weather_shortwave.py, then the build and the stage 5 task 18 variants (Lacis and Hansen's visible and near-infrared split) against CHARTS on the five CIRC Phase I clear cases")
    shortwave_reference.add_argument("--trace", type=Path, help="the probe's .shortwave.csv trace; defaults to the newest")
    shortwave_reference.add_argument("--downloads", default=str(REPO_ROOT / ".generated" / "weather_downloads" / "circ"), help="the CIRC Phase I case archives")
    shortwave_reference.set_defaults(run=check_shortwave_reference)

    cloud_longwave = commands.add_parser("cloudlw", help="the cloud's radiative effects of an Earth climate run by 30 degree band for the last year and the two solstice seasons (longwave at the top and the surface, shortwave, and each phase's own longwave effect where the run split them), grid-mean ice and liquid water paths by cloud level and cloud-top temperature from the heating trace, in-cloud longwave emissivity against layer temperature, the ice radius the optics used, and the observed water paths of cloud_water_reference.json")
    cloud_longwave.add_argument("--trace", type=Path, help="the climate trace of a heating-traced Earth climate run, or any trace beside it; defaults to the newest climate_run/earth trace")
    cloud_longwave.add_argument("--planet", type=Path, default=earth_planet_path, help="the planet description, for its year")
    cloud_longwave.set_defaults(run=check_cloud_longwave)

    energy = commands.add_parser("energy", help="the top-of-atmosphere and surface energy split by term, globally and by 30 degree band, for chosen whole planet years of an Earth climate run, with each term that has an observed value judged against earth_energy_reference.json")
    energy.add_argument("--trace", type=Path, help="the climate trace of an Earth climate run or bake, or any trace beside it; defaults to the newest climate_run/earth trace")
    energy.add_argument("--planet", type=Path, default=earth_planet_path, help="the planet description, for its year")
    energy.add_argument("--years", type=int, nargs="+", default=[1], help="whole planet years to split, counted from the run's start")
    energy.set_defaults(run=check_energy)

    ice_budget = commands.add_parser("icebudget", help="the cloud ice budget of a heating-traced Earth climate run over its last year: burden, each source and sink (convection, dynamics and mixing stages, and every cloud process) and residence time by latitude band, for the all-ice layers and every layer, and by layer temperature; the stage tendencies' closure; and the observed water paths of cloud_water_reference.json")
    ice_budget.add_argument("--trace", type=Path, help="the climate trace of a heating-traced Earth climate run, or any trace beside it; defaults to the newest climate_run/earth trace")
    ice_budget.add_argument("--planet", type=Path, default=earth_planet_path, help="the planet description, for its year")
    ice_budget.set_defaults(run=check_ice_budget)

    longwave_range = commands.add_parser("longwave-range", help="the oracle's clear-sky outgoing longwave on moist-adiabat columns at fixed relative humidity from 280 to 320 K, with every absorber and with each fitted group left out, and the clear-sky feedback it implies")
    longwave_range.add_argument("--relative-humidity", type=float, default=range_relative_humidity, help="the relative humidity of every layer below the stratosphere")
    longwave_range.set_defaults(run=check_longwave_range)

    snow_lock = commands.add_parser("snowlock", help="the snow on land between 50 and 70 deg N over the last year of an Earth climate run: snowfall against the frozen snow lost, how long a pack lies and holds water, its albedo and every surface term, and whether summer snow lingers because the air is cold or because a melting pack keeps its snow")
    snow_lock.add_argument("--trace", type=Path, help="the climate trace of an Earth climate run, or any trace beside it; defaults to the newest climate_run/earth trace")
    snow_lock.add_argument("--planet", type=Path, default=earth_planet_path, help="the planet description, for its year")
    snow_lock.set_defaults(run=check_snow_lock)

    land = commands.add_parser("land", help="why land dries: rain, evaporation split by store against a wet surface's, runoff, soil water, moisture convergence and convection's decisions over land against the sea of the same rows, by band, from the land and sea trace of an Earth climate run, with the verdict on what limits tropical land rain; the watched cells' year; and the first-year gate on tropical land rain and warmth")
    land.add_argument("--trace", type=Path, help="a land and sea trace, or any trace beside one; defaults to the newest weather_earth_climate_probe trace")
    land.add_argument("--planet", type=Path, default=earth_planet_path, help="the planet description, for its year")
    land.add_argument("--cells", type=Path, nargs="*", help="ground cell traces to summarise; with no paths, the two newest weather_earth_climate_probe ones")
    land.add_argument("--gate", type=Path, nargs="+", help="map traces, or traces beside them, of year runs from the warm start to judge against the first-year gate instead")
    land.add_argument("--years", action="store_true", help="tabulate tropical land by planet year and judge the last whole year: at least 3 mm a day of rain, and no buoyancy no more often than over the sea")
    land.add_argument("--elevation", type=int, nargs="+", help="planet years, counted from 1, in which to split tropical land's screen less the same rows' sea surface into the lapse-rate part of its height and the rest, from the map trace beside the land and sea trace")
    land.set_defaults(run=check_land)

    diurnal = commands.add_parser("diurnal", help="convection's decisions, closure terms, the test parcel's ascent probe and the surface over cells within 12 deg by local solar hour, land against sea, and the rule fixed in stage 5 task 8's scope for whether daytime land convection is limited by condensation, closure or trigger")
    diurnal.add_argument("--trace", type=Path, help="a diurnal trace, or any trace beside one; defaults to the newest weather_earth_climate_probe trace")
    diurnal.add_argument("--planet", type=Path, default=earth_planet_path, help="the planet description, for its year")
    diurnal.add_argument("--year", type=int, help="only this planet year of the trace, counted from 1 from its first row")
    diurnal.set_defaults(run=check_diurnal)

    surfacing = commands.add_parser("planet-surface", help="carry the 1 degree Earth map to the global model's grid and write it as the [Surface] section of a planet description")
    surfacing.add_argument("--planet", type=Path, default=earth_planet_path, help="the planet description to write; defaults to earth.planet")
    surfacing.add_argument("--file", type=Path, default=reference.surface_path, help="the grid file to carry over; defaults to the 1 degree Earth map")
    surfacing.set_defaults(run=write_planet_surface)

    regridding = commands.add_parser("regrid", help="carry the 1 degree Earth map to another regular latitude-longitude grid by area")
    regridding.add_argument("--lon", type=int, required=True, help="cells around the globe")
    regridding.add_argument("--lat", type=int, required=True, help="cells from pole to pole")
    regridding.add_argument("--out", type=Path, required=True, help="the grid file to write")
    regridding.add_argument("--file", type=Path, default=reference.surface_path, help="the grid file to carry over; defaults to the 1 degree Earth map")
    regridding.set_defaults(run=regrid)

    args = parser.parse_args()
    return args.run(args)


if __name__ == "__main__":
    sys.exit(main())
