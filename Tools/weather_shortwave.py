import argparse
import json
import math
import zipfile
from dataclasses import dataclass, field
from pathlib import Path

gravity = 9.80
reference_column = 101325.0 / gravity
dobson_molecules_cm2 = 2.6867e19
avogadro = 6.02214076e23
dry_molar_mass = 28.964e-3
lacis_hansen_visible_share = 0.6470
reflected_magnification = 1.9
build_aerosol_albedo = 0.93
build_aerosol_asymmetry = 0.70
mid_visible_um = 0.55


@dataclass
class Scheme:
    dry_depth: float = 0.0596
    near: float = 0.01887
    near_offset: float = 0.009522
    far: float = 1.603
    far_offset: float = 0.5194
    rayleigh: float = 0.039
    slant_gas: bool = False
    ozone: bool = True
    visible_share: float = 1.0
    vapour_absorption_kept: bool = False
    reflected_ozone_path: bool = True
    aerosol: bool = True


@dataclass
class Column:
    name: str
    cosine: float
    incoming: float
    albedo: float
    mass: list[float] = field(default_factory=list)
    vapour: list[float] = field(default_factory=list)
    ozone_above_cm: list[float] = field(default_factory=list)
    aerosol_depth: list[float] = field(default_factory=list)
    aerosol_albedo: list[float] = field(default_factory=list)
    aerosol_asymmetry: list[float] = field(default_factory=list)


def aerosol_terms(scheme: Scheme, column: Column) -> tuple[list[float], list[float], list[float]]:
    layers = len(column.mass)
    if not scheme.aerosol or not column.aerosol_depth:
        return [0.0] * layers, [1.0] * layers, [1.0] * layers
    scattered, falling, rising = [], [], []
    for depth, albedo, asymmetry in zip(column.aerosol_depth, column.aerosol_albedo, column.aerosol_asymmetry):
        scattering = albedo * depth
        absorbing = depth - scattering
        scattered.append(0.5 * (1.0 - asymmetry) * scattering / column.cosine)
        falling.append(math.exp(-(absorbing / column.cosine)))
        rising.append(math.exp(-(absorbing * reflected_magnification)))
    return scattered, falling, rising


def ozone_absorbed(path_cm: float) -> float:
    visible = 0.02118 * path_cm / (1.0 + 0.042 * path_cm + 0.000323 * path_cm * path_cm)
    ultraviolet = 1.082 * path_cm / (1.0 + 138.6 * path_cm) ** 0.805
    tail = 0.0658 * path_cm / (1.0 + (103.6 * path_cm) ** 3)
    return visible + ultraviolet + tail


def ozone_magnification(cosine: float) -> float:
    return 35.0 / math.sqrt(1224.0 * cosine * cosine + 1.0)


def vapour_and_dry_depths(scheme: Scheme, column: Column) -> tuple[list[float], list[float]]:
    layers = len(column.mass)
    vapour = [0.0] * layers
    dry = [0.0] * layers
    depth_above = 0.0
    for layer in reversed(range(layers)):
        far_reach = depth_above + scheme.far_offset
        gain = math.exp(scheme.near / (depth_above + scheme.near_offset) + scheme.far / (far_reach * far_reach))
        share = column.mass[layer] / reference_column
        dry[layer] = scheme.dry_depth * share
        vapour[layer] = gain * column.vapour[layer] * share
        depth_above += dry[layer] + vapour[layer]
    return vapour, dry


def ozone_factors(column: Column, band_share: float, path) -> list[float]:
    passed = lambda x: 1.0 - ozone_absorbed(x) / band_share
    factors = []
    for layer in range(len(column.mass)):
        edges = sorted((path(column.ozone_above_cm[layer]), path(column.ozone_above_cm[layer + 1])))
        factors.append(passed(edges[1]) / passed(edges[0]))
    return factors


def ozone_paths(scheme: Scheme, column: Column):
    magnification = ozone_magnification(column.cosine)
    total = column.ozone_above_cm[0]
    down = lambda above: above * magnification
    if not scheme.reflected_ozone_path:
        return down, down
    return down, lambda above: total * magnification + reflected_magnification * (total - above)


def adding(reflectance: list[float], down: list[float], up: list[float], albedo: float, arriving: float) -> tuple[float, float]:
    below = [0.0] * len(reflectance)
    seen = albedo
    for layer in range(len(reflectance)):
        below[layer] = seen
        seen = reflectance[layer] + down[layer] * up[layer] * seen / (1.0 - reflectance[layer] * seen)
    entering = arriving
    for layer in reversed(range(len(reflectance))):
        entering = entering * down[layer] / (1.0 - reflectance[layer] * below[layer])
    return arriving * seen, entering


def rayleigh_reflectances(coefficient: float, column: Column, extra: list[float] | None = None) -> list[float]:
    out = []
    for layer, mass in enumerate(column.mass):
        scattered = coefficient * (mass / reference_column) / column.cosine + (extra[layer] if extra else 0.0)
        out.append(scattered / (1.0 + scattered))
    return out


def overhead_rayleigh_albedo(coefficient: float, layers: int = 40) -> float:
    column = Column("pure Rayleigh", 1.0, 1.0, 0.0, [reference_column / layers] * layers, [0.0] * layers, [0.0] * (layers + 1))
    reflectance = rayleigh_reflectances(coefficient, column)
    passed = [1.0 - r for r in reflectance]
    return adding(reflectance, passed, passed, 0.0, 1.0)[0]


def rayleigh_in_band(coefficient: float, band_share: float) -> float:
    target = overhead_rayleigh_albedo(coefficient) / band_share
    low, high = 0.0, 1.0
    for _ in range(100):
        middle = 0.5 * (low + high)
        low, high = (middle, high) if overhead_rayleigh_albedo(middle) < target else (low, middle)
    return 0.5 * (low + high)


def kept_band_absorption(vapour: list[float], band_share: float) -> list[float]:
    layers = len(vapour)
    above = [0.0] * (layers + 1)
    for layer in reversed(range(layers)):
        above[layer] = above[layer + 1] + vapour[layer]
    passed = lambda depth: 1.0 - (1.0 - math.exp(-depth)) / band_share
    return [passed(above[layer]) / passed(above[layer + 1]) for layer in range(layers)]


def clear_sky(scheme: Scheme, column: Column) -> dict:
    vapour, dry = vapour_and_dry_depths(scheme, column)
    slant = column.cosine if scheme.slant_gas else 1.0
    layers = len(column.mass)
    down_path, up_path = ozone_paths(scheme, column)
    arriving = column.incoming * column.cosine
    if scheme.visible_share >= 1.0:
        gas = [math.exp(-(vapour[layer] + dry[layer]) / slant) for layer in range(layers)]
        ozone_down = ozone_factors(column, 1.0, down_path) if scheme.ozone else [1.0] * layers
        ozone_up = ozone_factors(column, 1.0, up_path) if scheme.ozone else [1.0] * layers
        aerosol_scattered, aerosol_falling, aerosol_rising = aerosol_terms(scheme, column)
        reflectance = rayleigh_reflectances(scheme.rayleigh, column, aerosol_scattered)
        down = [(1.0 - r) * (a * g * o) for r, g, o, a in zip(reflectance, gas, ozone_down, aerosol_falling)]
        up = [(1.0 - r) * (a * g * o) for r, g, o, a in zip(reflectance, gas, ozone_up, aerosol_rising)]
        toa_up, surface_down = adding(reflectance, down, up, column.albedo, arriving)
    else:
        visible = scheme.visible_share
        near = 1.0 - visible
        dry_passed = [math.exp(-dry[layer] / slant) for layer in range(layers)]
        ozone_down = ozone_factors(column, visible, down_path) if scheme.ozone else [1.0] * layers
        ozone_up = ozone_factors(column, visible, up_path) if scheme.ozone else [1.0] * layers
        reflectance = rayleigh_reflectances(rayleigh_in_band(scheme.rayleigh, visible), column)
        down = [(1.0 - r) * g * o for r, g, o in zip(reflectance, dry_passed, ozone_down)]
        up = [(1.0 - r) * g * o for r, g, o in zip(reflectance, dry_passed, ozone_up)]
        visible_up, visible_down = adding(reflectance, down, up, column.albedo, arriving * visible)
        vapour_passed = kept_band_absorption(vapour, near) if scheme.vapour_absorption_kept else [math.exp(-vapour[layer] / slant) for layer in range(layers)]
        near_passed = [v * d for v, d in zip(vapour_passed, dry_passed)]
        near_up, near_down = adding([0.0] * layers, near_passed, near_passed, column.albedo, arriving * near)
        toa_up = visible_up + near_up
        surface_down = visible_down + near_down
    return {"toa_up": toa_up, "surface_down": surface_down, "absorbed": arriving - toa_up - surface_down * (1.0 - column.albedo)}


def read_rows(text: str) -> list[list[float]]:
    rows = []
    for line in text.splitlines():
        try:
            parts = [float(p) for p in line.split()]
        except ValueError:
            continue
        if parts:
            rows.append(parts)
    return rows


def load_case(downloads: Path, case: int) -> tuple[Column, dict]:
    with zipfile.ZipFile(downloads / f"case{case}_input.zip") as z:
        header = read_rows(z.read(f"Tsfc_sza_nlev_case{case}.txt").decode())
        levels = read_rows(z.read(f"level_input_case{case}.txt").decode())
        layers = read_rows(z.read(f"layer_input_case{case}.txt").decode())
        aerosol_rows = read_rows(z.read(f"aerosol_input_case{case}.txt").decode())
    with zipfile.ZipFile(downloads / f"case{case}_output.zip") as z:
        charts = z.read(f"SW_charts_1cm-1_case{case}.txt").decode().splitlines()
    cosine = math.cos(math.radians(header[2][0]))
    arriving = header[3][0]
    broadband = [float(p) for p in charts[2].split()]
    reference = {"surface_down": broadband[0], "toa_up": broadband[2], "surface_up": broadband[3]}
    pressures = [row[2] * 100.0 for row in levels]
    mass, vapour, ozone_cm = [], [], []
    for index in range(len(pressures) - 1):
        m = (pressures[index] - pressures[index + 1]) / gravity
        h2o, o3 = layers[index][3], layers[index][5]
        mass.append(m)
        vapour.append(h2o * 18.0154 / (h2o * 18.0154 + (1.0 - h2o) * 28.964))
        ozone_cm.append(o3 * m / dry_molar_mass * avogadro / 1.0e4 / dobson_molecules_cm2)
    above = [0.0] * (len(mass) + 1)
    for edge in reversed(range(len(mass))):
        above[edge] = above[edge + 1] + ozone_cm[edge]
    angstrom = aerosol_rows[0][0]
    per_layer = [row for row in aerosol_rows[1:] if len(row) == 4][:len(mass)]
    column = Column(f"CIRC case {case}", cosine, arriving / cosine, reference["surface_up"] / reference["surface_down"], mass, vapour, above,
                    aerosol_depth=[row[1] * mid_visible_um ** -angstrom for row in per_layer],
                    aerosol_albedo=[row[2] for row in per_layer],
                    aerosol_asymmetry=[row[3] for row in per_layer])
    reference["aerosol_depth"] = sum(column.aerosol_depth)
    reference["absorbed"] = arriving - reference["toa_up"] - (reference["surface_down"] - reference["surface_up"])
    reference["zenith_deg"] = header[2][0]
    reference["vapour_mm"] = sum(m * q for m, q in zip(mass, vapour))
    reference["ozone_cm"] = above[0]
    return column, reference


def main() -> None:
    parser = argparse.ArgumentParser(description="the weather module's clear-sky shortwave against the CIRC Phase I CHARTS line-by-line fluxes")
    parser.add_argument("--downloads", default=str(Path(__file__).resolve().parent.parent / ".generated" / "weather_downloads" / "circ"))
    parser.add_argument("--slant-gas", action="store_true")
    parser.add_argument("--rayleigh", type=float, default=0.039)
    parser.add_argument("--dry-depth", type=float, default=0.0596)
    parser.add_argument("--no-ozone", action="store_true")
    parser.add_argument("--split", action="store_true")
    parser.add_argument("--vapour-absorption-kept", action="store_true")
    parser.add_argument("--falling-ozone-path", action="store_true")
    parser.add_argument("--no-aerosol", action="store_true")
    parser.add_argument("--json", action="store_true")
    args = parser.parse_args()
    scheme = Scheme(slant_gas=args.slant_gas, rayleigh=args.rayleigh, dry_depth=args.dry_depth, ozone=not args.no_ozone,
                    visible_share=lacis_hansen_visible_share if args.split else 1.0, vapour_absorption_kept=args.vapour_absorption_kept, reflected_ozone_path=not args.falling_ozone_path,
                    aerosol=not args.no_aerosol)
    rows = []
    for case in range(1, 6):
        column, reference = load_case(Path(args.downloads), case)
        model = clear_sky(scheme, column)
        rows.append({"case": case, "zenith_deg": reference["zenith_deg"], "albedo": column.albedo, "vapour_mm": reference["vapour_mm"], "ozone_cm": reference["ozone_cm"],
                     **{key: [model[key], reference[key]] for key in ("toa_up", "surface_down", "absorbed")}})
    if args.json:
        print(json.dumps(rows, indent=1))
        return
    for row in rows:
        print(f"case {row['case']}: zenith {row['zenith_deg']:.1f}, albedo {row['albedo']:.3f}, vapour {row['vapour_mm']:.1f} mm, ozone {row['ozone_cm']:.3f} cm | "
              + ", ".join(f"{key} {row[key][0]:.1f}/{row[key][1]:.1f} ({row[key][0] - row[key][1]:+.1f})" for key in ("toa_up", "surface_down", "absorbed")))


if __name__ == "__main__":
    main()
