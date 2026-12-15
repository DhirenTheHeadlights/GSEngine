"""Clear-sky longwave of the Simple Spectral Model, written from its paper, as a test oracle for the weather module.

The form is A. I. L. Williams (2026), Bridging Clarity and Accuracy: A Simple Spectral Longwave Radiation Scheme
for Idealized Climate Modeling, JAMES 18, section 2, equations 1 to 9 and Table 1, with the departures the
weather module records in Tools/weather_reference/column_model.json: the Planck function integrated over each
bin (the lowest bin from 0, the highest to infinity) and a planet's greenhouse number multiplying the carbon
dioxide mass share. The saturation vapour pressure over water that sets the continuum's reference is Bolton's
(1980) fit, the one the module tabulates.

Layers are given from the surface up. A layer's source is either its own temperature (isothermal layers, the
source's form) or linear in optical depth between the temperatures of its two edges, as ecRad's
calc_no_scattering_transmittance_lw computes it, with the mean of the two edges' emission times the layer's
emissivity below an optical depth of 1e-3. Unless a column gives its edge temperatures, an interior edge is
interpolated in the logarithm of pressure between the two layers it divides, the top edge takes the top layer's
temperature, and the surface edge is the lowest layer's temperature plus half the skin's excess over the first
interior edge, as ecRad's IFS interface sets it (ifs/radiation_scheme.F90)."""

import math
from dataclasses import dataclass, field

stefan_boltzmann = 5.670374419e-8
second_radiation = 1.438776877e-2
thin_layer_depth = 1.0e-3
opaque_depth = 40.0


@dataclass(frozen=True)
class Scheme:
    lowest_cm: float = 10.0
    highest_cm: float = 2500.0
    bins: int = 60
    diffusivity: float = 1.5
    reference_pressure_pa: float = 50_000.0
    reference_temperature_k: float = 260.0
    rotation: float = 37.0
    rotation_flat_end_cm: float = 200.0
    rotation_decay_cm: float = 56.0
    rotation_end_cm: float = 1000.0
    vibration_rotation: float = 5.0
    vibration_rotation_rise_cm: float = 37.0
    vibration_rotation_peak_cm: float = 1450.0
    vibration_rotation_flat_end_cm: float = 1700.0
    vibration_rotation_fall_cm: float = 52.0
    continuum: float = 0.004
    far_continuum: float = 0.0002
    continuum_split_cm: float = 1700.0
    continuum_cooling_per_k: float = 0.02
    carbon_dioxide: float = 110.0
    carbon_dioxide_centre_cm: float = 667.0
    carbon_dioxide_width_cm: float = 12.0
    carbon_dioxide_lowest_cm: float = 500.0
    carbon_dioxide_highest_cm: float = 850.0
    carbon_dioxide_wing: float = 0.129
    carbon_dioxide_wing_width_cm: float = 52.8
    foreign_continuum: float = 0.00369
    foreign_continuum_lowest_cm: float = 800.0
    foreign_continuum_highest_cm: float = 1250.0
    ozone: float = 0.160
    ozone_lowest_cm: float = 990.0
    ozone_highest_cm: float = 1070.0
    ozone_ceiling_pa: float = 20_000.0
    methane: float = 633.0
    methane_lowest_cm: float = 1250.0
    methane_highest_cm: float = 1350.0
    linear_source: bool = False

    def wavenumbers(self) -> list[float]:
        return [self.lowest_cm + (self.highest_cm - self.lowest_cm) * bin / (self.bins - 1) for bin in range(self.bins)]

    def lines(self, wavenumber: float) -> float:
        if wavenumber <= self.rotation_flat_end_cm:
            return self.rotation
        if wavenumber <= self.rotation_end_cm:
            return self.rotation * math.exp(-(wavenumber - self.rotation_flat_end_cm) / self.rotation_decay_cm)
        if wavenumber <= self.vibration_rotation_peak_cm:
            return self.vibration_rotation * math.exp(-(self.vibration_rotation_peak_cm - wavenumber) / self.vibration_rotation_rise_cm)
        if wavenumber <= self.vibration_rotation_flat_end_cm:
            return self.vibration_rotation
        return self.vibration_rotation * math.exp(-(wavenumber - self.vibration_rotation_flat_end_cm) / self.vibration_rotation_fall_cm)

    def continuum_at(self, wavenumber: float) -> float:
        return self.continuum if wavenumber < self.continuum_split_cm else self.far_continuum

    def carbon_dioxide_at(self, wavenumber: float) -> float:
        if wavenumber < self.carbon_dioxide_lowest_cm or wavenumber > self.carbon_dioxide_highest_cm:
            return 0.0
        return self.carbon_dioxide * math.exp(-abs(wavenumber - self.carbon_dioxide_centre_cm) / self.carbon_dioxide_width_cm)

    def carbon_dioxide_wing_at(self, wavenumber: float) -> float:
        return self.carbon_dioxide_wing * math.exp(-abs(wavenumber - self.carbon_dioxide_centre_cm) / self.carbon_dioxide_wing_width_cm)

    def foreign_continuum_at(self, wavenumber: float) -> float:
        return self.foreign_continuum if self.foreign_continuum_lowest_cm <= wavenumber < self.foreign_continuum_highest_cm else 0.0

    def ozone_at(self, wavenumber: float) -> float:
        return self.ozone if self.ozone_lowest_cm <= wavenumber < self.ozone_highest_cm else 0.0

    def methane_at(self, wavenumber: float) -> float:
        return self.methane if self.methane_lowest_cm <= wavenumber < self.methane_highest_cm else 0.0


@dataclass
class Column:
    edge_pressure_pa: list[float]
    temperature_k: list[float]
    specific_humidity: list[float]
    skin_k: float
    gravity: float
    vapour_share: float
    carbon_dioxide_share: float
    greenhouse: float = 1.0
    edge_temperature_k: list[float] = field(default_factory=list)

    def layers(self) -> int:
        return len(self.temperature_k)

    def layer_pressure(self, layer: int) -> float:
        return 0.5 * (self.edge_pressure_pa[layer] + self.edge_pressure_pa[layer + 1])


@dataclass
class Fluxes:
    outgoing: float
    surface_down: float
    outgoing_by_bin: list[float]
    surface_down_by_bin: list[float]
    wavenumbers: list[float]
    edges: list[float]


def planck_above(reduced: float) -> float:
    above = 0.0
    term = 1.0
    while True:
        exponent = term * reduced
        above += math.exp(-exponent) * (reduced ** 3 / term + 3.0 * reduced ** 2 / term ** 2 + 6.0 * reduced / term ** 3 + 6.0 / term ** 4)
        if exponent >= 50.0:
            break
        term += 1.0
    return above * 15.0 / math.pi ** 4


def bin_edges(wavenumbers: list[float]) -> list[float]:
    return [0.0] + [0.5 * (wavenumbers[bin] + wavenumbers[bin + 1]) for bin in range(len(wavenumbers) - 1)] + [math.inf]


def bin_emission(edges: list[float], temperature: float) -> list[float]:
    black = stefan_boltzmann * temperature ** 4
    above = [1.0] + [planck_above(second_radiation * edge * 100.0 / temperature) for edge in edges[1:-1]] + [0.0]
    return [black * (above[bin] - above[bin + 1]) for bin in range(len(edges) - 1)]


def bolton_saturation_pa(temperature: float) -> float:
    celsius = temperature - 273.15
    return 611.2 * math.exp(17.67 * celsius / (celsius + 243.5))


def vapour_pressure_pa(specific_humidity: float, pressure: float, vapour_share: float) -> float:
    return pressure * specific_humidity / (vapour_share + (1.0 - vapour_share) * specific_humidity)


def layer_depths(scheme: Scheme, column: Column, layer: int, absorbers: frozenset[str], wavenumbers: list[float]) -> list[float]:
    pressure = column.layer_pressure(layer)
    vapour = max(column.specific_humidity[layer], 0.0)
    mass = (column.edge_pressure_pa[layer] - column.edge_pressure_pa[layer + 1]) / column.gravity * scheme.diffusivity
    broadening = pressure / scheme.reference_pressure_pa
    self_broadening = vapour_pressure_pa(vapour, pressure, column.vapour_share) / bolton_saturation_pa(scheme.reference_temperature_k)
    warming = math.exp(scheme.continuum_cooling_per_k * (scheme.reference_temperature_k - column.temperature_k[layer]))
    lines_path = mass * vapour * broadening if "lines" in absorbers else 0.0
    continuum_path = mass * vapour * self_broadening * warming if "continuum" in absorbers else 0.0
    foreign_path = mass * vapour * broadening if "continuum" in absorbers else 0.0
    carbon_path = mass * column.carbon_dioxide_share * broadening if "carbon_dioxide" in absorbers else 0.0
    methane_path = mass * column.greenhouse * broadening if "trace" in absorbers else 0.0
    ozone_path = mass * column.greenhouse if "trace" in absorbers and pressure <= scheme.ozone_ceiling_pa else 0.0
    return [
        scheme.lines(wavenumber) * lines_path
        + scheme.continuum_at(wavenumber) * continuum_path
        + scheme.foreign_continuum_at(wavenumber) * foreign_path
        + (scheme.carbon_dioxide_at(wavenumber) + scheme.carbon_dioxide_wing_at(wavenumber)) * carbon_path
        + scheme.ozone_at(wavenumber) * ozone_path
        + scheme.methane_at(wavenumber) * methane_path
        for wavenumber in wavenumbers
    ]


def passed(depth: float) -> float:
    return 0.0 if depth >= opaque_depth else math.exp(-depth)


def layer_sources(depth: float, nearer: float, further: float) -> float:
    transmittance = passed(depth)
    if depth < thin_layer_depth:
        return (1.0 - transmittance) * 0.5 * (nearer + further)
    gradient = (further - nearer) / depth
    return (gradient + nearer) - transmittance * (gradient + further)


def edge_temperatures(column: Column) -> list[float]:
    if column.edge_temperature_k:
        return column.edge_temperature_k
    layers = column.layers()
    edges = []
    for edge in range(1, layers):
        lower = math.log(column.layer_pressure(edge - 1))
        upper = math.log(column.layer_pressure(edge))
        weight = (lower - math.log(column.edge_pressure_pa[edge])) / (lower - upper)
        edges.append(column.temperature_k[edge - 1] + (column.temperature_k[edge] - column.temperature_k[edge - 1]) * weight)
    surface = column.temperature_k[0] + 0.5 * (column.skin_k - edges[0])
    return [surface] + edges + [column.temperature_k[-1]]


all_absorbers = frozenset({"lines", "continuum", "carbon_dioxide", "trace"})


def clear_sky(scheme: Scheme, column: Column, absorbers: frozenset[str] = all_absorbers) -> Fluxes:
    wavenumbers = scheme.wavenumbers()
    edges = bin_edges(wavenumbers)
    bins = len(wavenumbers)
    layers = column.layers()
    depths = [layer_depths(scheme, column, layer, absorbers, wavenumbers) for layer in range(layers)]
    middle = [bin_emission(edges, temperature) for temperature in column.temperature_k]
    if scheme.linear_source:
        edge_emission = [bin_emission(edges, temperature) for temperature in edge_temperatures(column)]

    def rising_source(layer: int, bin: int) -> float:
        if not scheme.linear_source:
            return middle[layer][bin] * (1.0 - passed(depths[layer][bin]))
        return layer_sources(depths[layer][bin], edge_emission[layer + 1][bin], edge_emission[layer][bin])

    def falling_source(layer: int, bin: int) -> float:
        if not scheme.linear_source:
            return middle[layer][bin] * (1.0 - passed(depths[layer][bin]))
        return layer_sources(depths[layer][bin], edge_emission[layer][bin], edge_emission[layer + 1][bin])

    rising = bin_emission(edges, column.skin_k)
    for layer in range(layers):
        rising = [rising[bin] * passed(depths[layer][bin]) + rising_source(layer, bin) for bin in range(bins)]
    falling = [0.0] * bins
    for layer in reversed(range(layers)):
        falling = [falling[bin] * passed(depths[layer][bin]) + falling_source(layer, bin) for bin in range(bins)]
    return Fluxes(
        outgoing=sum(rising),
        surface_down=sum(falling),
        outgoing_by_bin=rising,
        surface_down_by_bin=falling,
        wavenumbers=wavenumbers,
        edges=edges,
    )


def region_sum(fluxes: Fluxes, by_bin: list[float], low: float, high: float) -> float:
    return sum(value for value, wavenumber in zip(by_bin, fluxes.wavenumbers) if low <= wavenumber < high)
