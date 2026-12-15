import csv
import io
import itertools
import json
import math
import re
import struct
import time
import urllib.parse
import urllib.request
import zipfile
from dataclasses import dataclass
from datetime import date, datetime, timedelta, timezone
from pathlib import Path

from repo_paths import GENERATED_ROOT, REPO_ROOT

reference_dir = REPO_ROOT / "Tools" / "weather_reference"
sites_path = reference_dir / "earth_sites.json"
normals_path = reference_dir / "earth_normals.json"
bands_path = reference_dir / "earth_bands.json"
surface_path = reference_dir / "earth_surface_1deg.json"
thermodynamics_path = reference_dir / "thermodynamics.json"
column_model_path = reference_dir / "column_model.json"
longwave_reference_path = reference_dir / "longwave_reference.json"
download_root = GENERATED_ROOT / "weather_downloads"

user_agent = "weather-probe"

wmo_normals_url = "https://www.ncei.noaa.gov/data/oceans/archive/arc0216/0253808/1.1/data/0-data/"
ghcn_daily_url = "https://www.ncei.noaa.gov/data/global-historical-climatology-network-daily/access/"
reader_url = "https://legacy.bas.ac.uk/met/READER/surface/"
cloud_url = "https://atmos.washington.edu/~rmeast/NDP-026D_data/"
cru_url = "https://crudata.uea.ac.uk/cru/data/temperature/absolute_v5.nc"
gpcp_url = "https://psl.noaa.gov/thredds/dodsC/Datasets/gpcp/precip.mon.mean.nc"
etopo_url = "https://www.ngdc.noaa.gov/mgg/global/relief/ETOPO1/data/ice_surface/grid_registered/binary/etopo1_ice_g_i2.zip"
natural_earth_url = "https://raw.githubusercontent.com/nvkelso/natural-earth-vector/v5.1.2/geojson/"
circ_files_url = "https://earth.gsfc.nasa.gov/sites/default/files/lab_climate/"
circ_pages = {
    "results": "https://earth.gsfc.nasa.gov/climate/models/circ/results",
    "cases": "https://earth.gsfc.nasa.gov/climate/models/circ/cases",
    "input": "https://earth.gsfc.nasa.gov/climate/models/circ/input",
    "output": "https://earth.gsfc.nasa.gov/climate/models/circ/output",
}
circ_clear_cases = {
    1: "ARM Southern Great Plains, 25 September 2000, low precipitable water",
    2: "ARM Southern Great Plains, 19 July 2000, high precipitable water",
    3: "ARM Southern Great Plains, 4 May 2000, moderate precipitable water",
    4: "ARM North Slope of Alaska, 3 May 2004, very low precipitable water",
    5: "as case 4 with carbon dioxide doubled",
}
circ_band_width_cm = 10.0
circ_lowest_cm = 10.0
dry_air_molar_mass = 28.964
water_molar_mass = 18.0154

normal_first_year = 1991
normal_last_year = 2020
normal_years_needed = 24
most_missing_days = 10
longest_missing_run = 4
least_reader_coverage = 90
month_days = (31.0, 28.25, 31.0, 30.0, 31.0, 30.0, 31.0, 31.0, 30.0, 31.0, 30.0, 31.0)
month_names = ("January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December")

normal_elements = {
    "mean_temperature_c": "monthly mean air temperature, degrees Celsius",
    "daily_maximum_c": "monthly mean of the daily maximum air temperature, degrees Celsius",
    "daily_minimum_c": "monthly mean of the daily minimum air temperature, degrees Celsius",
    "precipitation_mm": "monthly precipitation total, millimetres",
    "wet_days": "days in the month with at least 1 mm of precipitation",
    "cloud_cover": "monthly mean total cloud cover, as a fraction of the sky",
}

seasons = {
    "year": tuple(range(12)),
    "dec_feb": (11, 0, 1),
    "jun_aug": (5, 6, 7),
}

gpcp_first_year = 1979
gpcp_rows = 72
gpcp_columns = 144

earth_radius_km = 6371.0088
relief_radius_km = 100.0
shelf_edge_reach_km = 1.0

etopo_columns = 21601
etopo_rows = 10801
nodes_per_degree = 60

placeholder_feature = "Null island"

surface_layers = {
    "land_fraction": "ne_10m_land",
    "lake_fraction": "ne_10m_lakes",
    "glaciated_fraction": "ne_10m_glaciated_areas",
    "ice_shelf_fraction": "ne_10m_antarctic_ice_shelves_polys",
}


def utc_now() -> str:
    return datetime.now(timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")


def fetch(url: str) -> bytes:
    request = urllib.request.Request(url, headers={"User-Agent": user_agent})
    for attempt in range(4):
        try:
            with urllib.request.urlopen(request, timeout=600) as response:
                return response.read()
        except OSError:
            if attempt == 3:
                raise
            time.sleep(5.0 * (attempt + 1))
    raise RuntimeError("unreachable")


@dataclass
class download:
    path: Path
    url: str
    retrieved_utc: str


def cached(source: str, name: str, url: str) -> download:
    folder = download_root / source
    path = folder / name
    stamp = folder / (name + ".retrieved")
    if not path.exists():
        folder.mkdir(parents=True, exist_ok=True)
        partial = folder / (name + ".part")
        partial.write_bytes(fetch(url))
        partial.replace(path)
        stamp.write_text(utc_now(), encoding="utf-8")
        print(f"downloaded {url}")
    return download(path=path, url=url, retrieved_utc=stamp.read_text(encoding="utf-8").strip())


def uncompress(data: bytes) -> bytes:
    if data[:2] != b"\x1f\x9d":
        raise ValueError("not a compress (.Z) stream")
    widest = data[2] & 0x1F
    block_mode = bool(data[2] & 0x80)
    stream = int.from_bytes(data[3:], "little")
    total_bits = (len(data) - 3) * 8

    prefix = [0] * (1 << widest)
    suffix = bytearray(1 << widest)
    width = 9
    last_entry = 256 if block_mode else 255
    group_start = 0
    position = 0
    out = bytearray()
    previous = -1
    final = 0

    def next_group() -> int:
        span = width * 8
        return group_start + -(-(position - group_start) // span) * span

    while position + width <= total_bits:
        if last_entry >= (1 << width) - 1 and width < widest:
            position = group_start = next_group()
            width += 1
            continue
        code = (stream >> position) & ((1 << width) - 1)
        position += width
        if previous < 0:
            if code > 255:
                raise ValueError("compress stream does not start with a literal")
            previous = final = code
            out.append(code)
            continue
        if code == 256 and block_mode:
            position = group_start = next_group()
            width = 9
            last_entry = 255
            continue
        current = code
        match = bytearray()
        if code > last_entry:
            if code != last_entry + 1 or previous > last_entry:
                raise ValueError("compress stream names a code it has not defined")
            match.append(final)
            code = previous
        while code >= 256:
            match.append(suffix[code])
            code = prefix[code]
        match.append(code)
        final = code
        if last_entry < (1 << width) - 1:
            last_entry += 1
            prefix[last_entry] = previous
            suffix[last_entry] = final
        previous = current
        match.reverse()
        out += match
    return bytes(out)


@dataclass
class netcdf_variable:
    dimensions: tuple[str, ...]
    shape: tuple[int, ...]
    attributes: dict[str, object]
    values: list[float]


netcdf_types = {1: ("b", 1), 2: ("c", 1), 3: ("h", 2), 4: ("i", 4), 5: ("f", 4), 6: ("d", 8)}


def read_netcdf(path: Path) -> dict[str, netcdf_variable]:
    data = path.read_bytes()
    if data[:3] != b"CDF" or data[3] not in (1, 2):
        raise ValueError(f"{path.name} is not a classic netCDF file")
    offset_format = ">i" if data[3] == 1 else ">q"
    cursor = 4

    def take(fmt: str) -> tuple:
        nonlocal cursor
        values = struct.unpack_from(fmt, data, cursor)
        cursor += struct.calcsize(fmt)
        return values

    def take_name() -> str:
        nonlocal cursor
        (length,) = take(">i")
        name = data[cursor : cursor + length].decode("utf-8")
        cursor += (length + 3) // 4 * 4
        return name

    def take_attributes() -> dict[str, object]:
        nonlocal cursor
        _, count = take(">ii")
        attributes: dict[str, object] = {}
        for _ in range(count):
            name = take_name()
            kind, length = take(">ii")
            code, size = netcdf_types[kind]
            if code == "c":
                attributes[name] = data[cursor : cursor + length].decode("utf-8", errors="replace")
            else:
                values = struct.unpack_from(f">{length}{code}", data, cursor)
                attributes[name] = values[0] if length == 1 else list(values)
            cursor += (length * size + 3) // 4 * 4
        return attributes

    (records,) = take(">i")
    _, dimension_count = take(">ii")
    dimensions = []
    for _ in range(dimension_count):
        name = take_name()
        (length,) = take(">i")
        dimensions.append((name, length))
    take_attributes()

    _, variable_count = take(">ii")
    headers = []
    for _ in range(variable_count):
        name = take_name()
        (rank,) = take(">i")
        dimension_ids = take(f">{rank}i")
        attributes = take_attributes()
        kind, padded_size = take(">ii")
        (begin,) = take(offset_format)
        headers.append((name, dimension_ids, attributes, kind, padded_size, begin))

    along_records = [header for header in headers if header[1] and dimensions[header[1][0]][1] == 0]
    record_size = sum(header[4] for header in along_records)
    if len(along_records) == 1:
        name, dimension_ids, _, kind, _, _ = along_records[0]
        record_size = math.prod(dimensions[index][1] for index in dimension_ids[1:]) * netcdf_types[kind][1]

    variables: dict[str, netcdf_variable] = {}
    for name, dimension_ids, attributes, kind, _, begin in headers:
        code, _ = netcdf_types[kind]
        names = tuple(dimensions[index][0] for index in dimension_ids)
        shape = tuple(dimensions[index][1] for index in dimension_ids)
        if shape and shape[0] == 0:
            shape = (records, *shape[1:])
            each = math.prod(shape[1:])
            values = [value for record in range(records) for value in struct.unpack_from(f">{each}{code}", data, begin + record * record_size)]
        else:
            values = list(struct.unpack_from(f">{math.prod(shape)}{code}", data, begin))
        variables[name] = netcdf_variable(dimensions=names, shape=shape, attributes=attributes, values=values)
    return variables


def read_json(path: Path) -> dict:
    return json.loads(path.read_text(encoding="utf-8"))


def write_json(path: Path, document: dict) -> None:
    text = json.dumps(document, indent=1, ensure_ascii=False)
    text = re.sub(r"\[\n\s*([^\[\]{}]*?)\n\s*\]", lambda found: "[" + re.sub(r"\s*\n\s*", " ", found.group(1)) + "]", text)
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(text + "\n", encoding="utf-8", newline="\n")


def sourced(found: download) -> dict:
    return {"source": found.url, "retrieved_utc": found.retrieved_utc}


def gap(reason: str, found: download) -> dict:
    return {"gap": reason, **sourced(found)}


def mean(values: list[float]) -> float:
    return math.fsum(values) / len(values)


def parse_angle(text: str) -> float:
    parts = [part for part in re.split(r"[|\s]+", text.strip()) if part]
    hemisphere = parts.pop().upper() if parts[-1].upper() in ("N", "S", "E", "W") else ""
    degrees = math.fsum(float(part) / 60.0**index for index, part in enumerate(parts))
    return -degrees if hemisphere in ("S", "W") else degrees


wmo_elements = {
    "precipitation_mm": (1, 4, "precipitation_total"),
    "wet_days": (2, 5, "number_of_days_with_precipitation_>=_1_mm"),
    "daily_maximum_c": (3, 1, "daily_maximum_temperature"),
    "daily_minimum_c": (4, 1, "daily_minimum_temperature"),
    "mean_temperature_c": (5, 1, "daily_mean_temperature"),
}
wmo_years_code = 98


def wmo_site(source: dict) -> tuple[dict, dict]:
    found = cached("wmo_normals", Path(source["path"]).name, wmo_normals_url + source["path"])
    text = found.path.read_text(encoding="utf-8", errors="replace")
    rows = [[cell.strip() for cell in row] for row in csv.reader(io.StringIO(text))]

    at = next(index for index, row in enumerate(rows) if row[:2] == ["WMO_Number", "Latitude"])
    number, latitude, longitude, height = rows[at + 1][:4]
    name = next(row[1] for row in rows if row and row[0].lower().replace(" ", "_") == "station_name")
    station = {
        "name": name,
        "wmo_number": number,
        "latitude_deg": round(parse_angle(latitude), 6),
        "longitude_deg": round(parse_angle(longitude), 6),
        "elevation_m": float(height),
        "as_written": {"latitude": latitude, "longitude": longitude, "station_height": height},
        **sourced(found),
    }
    if not re.search(r"[NSEWnsew]", latitude + longitude):
        station["note"] = "the file gives the coordinates without a hemisphere letter; they are taken as north and east, as written"

    block = ""
    lines = []
    for index, row in enumerate(rows):
        if row[:2] == ["Parameter_Code", "Parameter_Name"]:
            block = rows[index + 1][1].lower().replace(" ", "_")
        elif len(row) >= 16 and row[0].lstrip("0") == number.lstrip("0") and row[1].isdigit() and row[3].isdigit():
            lines.append((int(row[1]), int(row[3]), block, row[4:16]))

    elements = {}
    for element, (parameter, calculation, expected) in wmo_elements.items():
        values = [line for line in lines if line[0] == parameter and line[1] == calculation]
        years = [line for line in lines if line[0] == parameter and line[1] == wmo_years_code]
        if not values:
            elements[element] = gap("the station's file in the WMO 1991-2020 normals has no row for this element", found)
            continue
        if len(values) > 1 or values[0][2] != expected:
            raise ValueError(f"{found.path.name}: parameter {parameter} is not one row named {expected}: {[line[2] for line in values]}")
        cells = values[0][3]
        if "" in cells:
            elements[element] = gap(f"the station's file leaves {cells.count('')} of the 12 months empty", found)
            continue
        elements[element] = {
            "monthly": [float(cell) for cell in cells],
            "kind": "published",
            "period": "1991-2020",
            **({"years_used": [int(float(cell)) for cell in years[0][3]]} if years else {}),
            **sourced(found),
        }
    return station, elements


def month_dates(year: int, month: int) -> list[date]:
    first = date(year, month, 1)
    following = date(year + month // 12, month % 12 + 1, 1)
    return [first + timedelta(days=offset) for offset in range((following - first).days)]


def month_mean(values: dict[date, float], days: list[date]) -> float | None:
    present = [day in values for day in days]
    longest = max((len(list(run)) for held, run in itertools.groupby(present) if not held), default=0)
    if present.count(False) > most_missing_days or longest > longest_missing_run:
        return None
    return mean([values[day] for day in days if day in values])


def month_total(values: dict[date, float], days: list[date]) -> float | None:
    return math.fsum(values[day] for day in days) if all(day in values for day in days) else None


def month_wet_days(values: dict[date, float], days: list[date]) -> float | None:
    return float(sum(1 for day in days if values[day] >= 1.0)) if all(day in values for day in days) else None


def thirty_year_normal(found: download, monthly_of, method: str) -> dict:
    by_month = [
        [value for year in range(normal_first_year, normal_last_year + 1) if (value := monthly_of(year, month)) is not None]
        for month in range(1, 13)
    ]
    years_used = [len(values) for values in by_month]
    if min(years_used) < normal_years_needed:
        short = ", ".join(f"{month_names[month]} {years}" for month, years in enumerate(years_used) if years < normal_years_needed)
        return gap(f"fewer than {normal_years_needed} of the 30 years have a usable month ({short}); {method}", found)
    return {
        "monthly": [round(mean(values), 2) for values in by_month],
        "kind": "computed",
        "period": f"{normal_first_year}-{normal_last_year}",
        "method": method,
        "years_used": years_used,
        **sourced(found),
    }


def ghcn_site(source: dict) -> tuple[dict, dict]:
    found = cached("ghcn_daily", source["station"] + ".csv", ghcn_daily_url + source["station"] + ".csv")
    rows = list(csv.DictReader(io.StringIO(found.path.read_text(encoding="utf-8"))))
    series: dict[str, dict[date, float]] = {"PRCP": {}, "TMAX": {}, "TMIN": {}, "TAVG": {}}
    for row in rows:
        day = date.fromisoformat(row["DATE"])
        for element, values in series.items():
            raw = row[element].strip()
            if raw and not row[element + "_ATTRIBUTES"].split(",")[1]:
                values[day] = float(raw) / 10.0

    first = rows[0]
    station = {
        "name": first["NAME"],
        "wmo_number": source["station"][-5:],
        "latitude_deg": float(first["LATITUDE"]),
        "longitude_deg": float(first["LONGITUDE"]),
        "elevation_m": float(first["ELEVATION"]),
        "as_written": {"latitude": first["LATITUDE"], "longitude": first["LONGITUDE"], "station_height": first["ELEVATION"]},
        **sourced(found),
    }

    daily = "from the station's daily record in NOAA GHCN-Daily, leaving out values that failed a quality check; "
    mean_rule = f"a month's mean needs at most {most_missing_days} missing days and no more than {longest_missing_run} in a row"
    whole_rule = "a month counts only when every day is present"
    elements = {
        "precipitation_mm": thirty_year_normal(found, lambda year, month: month_total(series["PRCP"], month_dates(year, month)), daily + whole_rule),
        "wet_days": thirty_year_normal(found, lambda year, month: month_wet_days(series["PRCP"], month_dates(year, month)), daily + "days of at least 1.0 mm; " + whole_rule),
        "daily_maximum_c": thirty_year_normal(found, lambda year, month: month_mean(series["TMAX"], month_dates(year, month)), daily + mean_rule),
        "daily_minimum_c": thirty_year_normal(found, lambda year, month: month_mean(series["TMIN"], month_dates(year, month)), daily + mean_rule),
        "mean_temperature_c": thirty_year_normal(found, lambda year, month: month_mean(series["TAVG"], month_dates(year, month)), daily + "the record's own daily mean temperature; " + mean_rule),
    }
    return station, elements


def reader_site(source: dict) -> tuple[dict, dict]:
    index = cached("reader", "stationpt.html", reader_url + "stationpt.html")
    listed = re.search(
        rf"<th>(\d+)</th><th>{re.escape(source['station'])}</th><th>([\d.]+)([NS])</th><th>([\d.]+)([EW])</th>\s*<th>([\d.]+)m</th>",
        index.path.read_text(encoding="latin-1"),
    )
    if listed is None:
        raise ValueError(f"the READER station list has no entry for {source['station']}")
    number, latitude, north_south, longitude, east_west, height = listed.groups()
    station = {
        "name": source["station"],
        "wmo_number": number,
        "latitude_deg": parse_angle(f"{latitude} {north_south}"),
        "longitude_deg": parse_angle(f"{longitude} {east_west}"),
        "elevation_m": float(height),
        "as_written": {"latitude": latitude + north_south, "longitude": longitude + east_west, "station_height": height + "m"},
        "note": "the READER station list gives the position to a tenth of a degree",
        **sourced(index),
    }

    name = source["station"] + ".All.temperature.html"
    found = cached("reader", name, reader_url + name)
    table: dict[int, list[float | None]] = {}
    for line in re.finditer(r"<tr><th><h5>\s*(\d{4})</h5>(.*)", found.path.read_text(encoding="latin-1")):
        cells = [re.sub(r"<[^>]+>", "", cell).strip() for cell in line.group(2).split("<th>")[1:]]
        if len(cells) != 12:
            raise ValueError(f"{name}: the row for {line.group(1)} has {len(cells)} months")
        covered = [re.fullmatch(r"(-?\d+\.\d+)\(\s*(\d+)\)", cell) for cell in cells]
        table[int(line.group(1))] = [float(cell.group(1)) if cell and int(cell.group(2)) >= least_reader_coverage else None for cell in covered]

    method = (
        "from the monthly means in the SCAR READER table of all synoptic hours, using only months READER marks as holding "
        f"at least {least_reader_coverage} % of their observations"
    )
    not_held = "READER holds monthly mean temperature and pressure for this station and nothing else"
    elements = {
        "precipitation_mm": gap(not_held + "; no published precipitation normal was found for the station", found),
        "wet_days": gap(not_held, found),
        "daily_maximum_c": gap(not_held, found),
        "daily_minimum_c": gap(not_held, found),
        "mean_temperature_c": thirty_year_normal(found, lambda year, month: table[year][month - 1], method),
    }
    return station, elements


normals_readers = {"wmo_normals": wmo_site, "ghcn_daily": ghcn_site, "reader": reader_site}


def site_normals(site: dict) -> tuple[dict, dict]:
    station, elements = normals_readers[site["normals"]["kind"]](site["normals"])
    highest = elements["daily_maximum_c"]
    lowest = elements["daily_minimum_c"]
    if "gap" in elements["mean_temperature_c"] and "gap" not in highest and "gap" not in lowest:
        elements["mean_temperature_c"] = {
            "monthly": [round((high + low) / 2.0, 2) for high, low in zip(highest["monthly"], lowest["monthly"])],
            "kind": "computed",
            "period": highest["period"],
            "method": "half the sum of the daily maximum and daily minimum normals, because the source gives no mean temperature",
            "source": highest["source"],
            "retrieved_utc": highest["retrieved_utc"],
        }
    return station, elements


def unit_vector(latitude: float, longitude: float) -> tuple[float, float, float]:
    phi = math.radians(latitude)
    lam = math.radians(longitude)
    return (math.cos(phi) * math.cos(lam), math.cos(phi) * math.sin(lam), math.sin(phi))


def dot(a: tuple[float, float, float], b: tuple[float, float, float]) -> float:
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]


def cross(a: tuple[float, float, float], b: tuple[float, float, float]) -> tuple[float, float, float]:
    return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])


def angle_between(a: tuple[float, float, float], b: tuple[float, float, float]) -> float:
    turned = cross(a, b)
    return math.atan2(math.sqrt(dot(turned, turned)), dot(a, b))


def nearest_on_arc(point: tuple[float, float, float], start: tuple[float, float, float], end: tuple[float, float, float]) -> tuple[float, tuple[float, float, float]]:
    normal = cross(start, end)
    length = math.sqrt(dot(normal, normal))
    if length > 0.0:
        normal = (normal[0] / length, normal[1] / length, normal[2] / length)
        off = dot(point, normal)
        foot = (point[0] - off * normal[0], point[1] - off * normal[1], point[2] - off * normal[2])
        reach = math.sqrt(dot(foot, foot))
        if reach > 0.0:
            foot = (foot[0] / reach, foot[1] / reach, foot[2] / reach)
            if dot(cross(start, foot), normal) >= 0.0 and dot(cross(foot, end), normal) >= 0.0:
                return angle_between(point, foot), foot
    to_start = angle_between(point, start)
    to_end = angle_between(point, end)
    return (to_start, start) if to_start <= to_end else (to_end, end)


def cloud_cover(site: dict, station: dict) -> dict:
    wanted = site["cloud"]["station"]
    listing = cached("ndp026d", "01_STID", cloud_url + "cat01/01_STID")
    listed = next((line.split() for line in listing.path.read_text(encoding="ascii").splitlines()[1:] if int(line.split()[0]) == wanted), None)
    if listed is None:
        return gap(f"station {wanted} is not in the land-station cloud climatology", listing)
    latitude = int(listed[1]) / 100.0
    longitude = round((int(listed[2]) / 100.0 + 180.0) % 360.0 - 180.0, 2)

    monthly = []
    periods = set()
    for month in range(1, 13):
        name = f"08_MMCA.{month:02d}.tc.Z"
        found = cached("ndp026d", name, cloud_url + "cat08-09/" + name)
        lines = uncompress(found.path.read_bytes()).decode("ascii").splitlines()
        header = lines[0].split()
        if int(header[7]) != month or header[8] != "121":
            raise ValueError(f"{name}: unexpected header {lines[0]!r}")
        periods.add(f"19{header[6][:2]}-19{header[6][2:]}")
        record = next(line for line in lines[1:] if int(line[0:5]) == wanted)
        if int(record[44:46]) == 0:
            return gap(f"the cloud climatology has no day-and-night average for station {wanted} in {month_names[month - 1]}", found)
        monthly.append(round(int(record[38:44]) / 10000.0, 4))
    if len(periods) != 1:
        raise ValueError(f"the monthly cloud files cover different periods: {sorted(periods)}")

    apart = earth_radius_km * angle_between(unit_vector(station["latitude_deg"], station["longitude_deg"]), unit_vector(latitude, longitude))
    same = int(station["wmo_number"]) == wanted
    return {
        "monthly": monthly,
        "kind": "published",
        "period": periods.pop(),
        "quantity": "total cloud cover as a fraction of the sky, from human surface observations, the average of the day mean and the night mean",
        "station": {"wmo_number": wanted, "latitude_deg": latitude, "longitude_deg": longitude, "elevation_m": float(listed[3])},
        "same_station": same,
        "distance_from_site_km": round(apart, 1),
        **({} if same else {"note": site["cloud"]["note"]}),
        "source": cloud_url + "cat08-09/08_MMCA.01.tc.Z to 08_MMCA.12.tc.Z",
        "retrieved_utc": listing.retrieved_utc,
    }


def read_rings(layer: str) -> tuple[list[list[list[float]]], download]:
    found = cached("natural_earth", layer + ".geojson", natural_earth_url + layer + ".geojson")
    rings = []
    for feature in read_json(found.path)["features"]:
        if feature["properties"]["featurecla"] == placeholder_feature:
            continue
        geometry = feature["geometry"]
        polygons = [geometry["coordinates"]] if geometry["type"] == "Polygon" else geometry["coordinates"]
        rings.extend(ring for polygon in polygons for ring in polygon)
    return rings, found


def coast_arcs(rings: list[list[list[float]]]) -> list[tuple[tuple[float, float, float], tuple[float, float, float]]]:
    arcs = []
    for ring in rings:
        for (west, south), (east, north) in zip(ring, ring[1:]):
            along_seam = abs(west) == 180.0 and abs(east) == 180.0
            at_pole = south == -90.0 and north == -90.0
            if not along_seam and not at_pole:
                arcs.append((unit_vector(south, west), unit_vector(north, east)))
    return arcs


def row_latitude(row: int) -> float:
    return 90.0 - row / nodes_per_degree


def raster_crossings(rings: list[list[list[float]]], first_row: int, last_row: int) -> list[list[float]]:
    crossings: list[list[float]] = [[] for _ in range(first_row, last_row + 1)]
    for ring in rings:
        for (x1, y1), (x2, y2) in zip(ring, ring[1:]):
            if y1 == y2:
                continue
            low, high = (y1, y2) if y1 < y2 else (y2, y1)
            start = max(first_row, math.floor((90.0 - high) * nodes_per_degree))
            stop = min(last_row, math.ceil((90.0 - low) * nodes_per_degree))
            for row in range(start, stop + 1):
                y = row_latitude(row)
                if low <= y < high:
                    crossings[row - first_row].append(x1 + (y - y1) * (x2 - x1) / (y2 - y1))
    for row in crossings:
        row.sort()
    return crossings


def covered_columns(crossings: list[float]) -> list[tuple[int, int]]:
    spans = []
    for west, east in zip(crossings[0::2], crossings[1::2]):
        first = max(0, math.ceil((west + 180.0) * nodes_per_degree))
        stop = min(etopo_columns - 1, math.ceil((east + 180.0) * nodes_per_degree))
        if first < stop:
            spans.append((first, stop))
    return spans


def etopo_grid() -> download:
    archive = cached("etopo1", "etopo1_ice_g_i2.zip", etopo_url)
    grid = archive.path.with_suffix(".bin")
    if not grid.exists():
        partial = archive.path.with_suffix(".bin.part")
        with zipfile.ZipFile(archive.path) as packed, packed.open("etopo1_ice_g_i2.bin") as member, partial.open("wb") as out:
            while block := member.read(1 << 24):
                out.write(block)
        partial.replace(grid)
    if grid.stat().st_size != etopo_columns * etopo_rows * 2:
        raise ValueError(f"{grid.name} is {grid.stat().st_size} bytes, not a {etopo_columns} by {etopo_rows} grid of 2-byte heights")
    return download(path=grid, url=archive.url, retrieved_utc=archive.retrieved_utc)


def etopo_row(file, row: int) -> tuple[int, ...]:
    file.seek(row * etopo_columns * 2)
    return struct.unpack(f"<{etopo_columns}h", file.read(etopo_columns * 2))


def site_geography(latitude: float, longitude: float, arcs: list, shelf_arcs: list, land: tuple[list[list[list[float]]], download], grid: download) -> dict:
    here = unit_vector(latitude, longitude)
    away, foot = min((nearest_on_arc(here, start, end) for start, end in arcs), key=lambda found: found[0])
    to_shelf = earth_radius_km * min(nearest_on_arc(foot, start, end)[0] for start, end in shelf_arcs)
    foot_latitude = math.degrees(math.asin(foot[2]))
    foot_longitude = math.degrees(math.atan2(foot[1], foot[0]))
    turn = math.radians(foot_longitude - longitude)
    bearing = math.degrees(math.atan2(
        math.sin(turn) * math.cos(math.radians(foot_latitude)),
        math.cos(math.radians(latitude)) * math.sin(math.radians(foot_latitude)) - math.sin(math.radians(latitude)) * math.cos(math.radians(foot_latitude)) * math.cos(turn),
    ))

    reach = math.degrees(relief_radius_km / earth_radius_km)
    first_row = max(0, math.floor((90.0 - latitude - reach) * nodes_per_degree))
    last_row = min(etopo_rows - 1, math.ceil((90.0 - latitude + reach) * nodes_per_degree))
    crossings = raster_crossings(land[0], first_row, last_row)
    heights = []
    on_land = 0
    nearest = (math.inf, 0)
    with grid.path.open("rb") as file:
        for row in range(first_row, last_row + 1):
            values = etopo_row(file, row)
            spans = covered_columns(crossings[row - first_row])
            y = row_latitude(row)
            half_width = reach / max(math.cos(math.radians(y)), 1e-6)
            first_column = math.floor((longitude - half_width + 180.0) * nodes_per_degree)
            last_column = math.ceil((longitude + half_width + 180.0) * nodes_per_degree)
            for column in range(first_column, last_column + 1):
                wrapped = column % (etopo_columns - 1)
                apart = earth_radius_km * angle_between(here, unit_vector(y, wrapped / nodes_per_degree - 180.0))
                if apart > relief_radius_km:
                    continue
                dry = any(first <= wrapped < stop for first, stop in spans)
                heights.append(float(values[wrapped]) if dry else 0.0)
                on_land += dry
                if apart < nearest[0]:
                    nearest = (apart, values[wrapped])

    average = mean(heights)
    return {
        "coast": {
            "distance_km": round(earth_radius_km * away, 1),
            "direction_deg": round(bearing % 360.0, 1),
            "nearest_point": {"latitude_deg": round(foot_latitude, 4), "longitude_deg": round(foot_longitude, 4)},
            "meets_ice_shelf": to_shelf < shelf_edge_reach_km,
            "measured_from": "the nearest point of the Natural Earth 1:10m land outline, as a great-circle distance and the compass bearing from the site to that point; the outline leaves out lakes and the Antarctic ice shelves, so where meets_ice_shelf is true the point is the inland edge of an ice shelf and not open water",
            **sourced(land[1]),
        },
        "relief": {
            "radius_km": relief_radius_km,
            "highest_m": max(heights),
            "lowest_m": min(heights),
            "range_m": max(heights) - min(heights),
            "standard_deviation_m": round(math.sqrt(mean([(height - average) ** 2 for height in heights])), 1),
            "mean_m": round(average, 1),
            "land_share": round(on_land / len(heights), 4),
            "height_at_site_m": float(nearest[1]),
            "measured_from": "ETOPO1 ice-surface heights at every arc-minute node within the radius, taking nodes outside the Natural Earth land outline as sea level; the height at the site is the nearest node's",
            **sourced(grid),
        },
    }


def band_edges() -> list[tuple[float, float]]:
    return [(float(south), float(south + 10)) for south in range(-90, 90, 10)]


def sine_span(south: float, north: float) -> float:
    return math.sin(math.radians(north)) - math.sin(math.radians(south))


def band_means(zonal: list[list[float]], row_centres: list[float], row_height: float) -> list[dict[str, float]]:
    bands = []
    for south, north in band_edges():
        inside = [(index, sine_span(centre - row_height / 2.0, centre + row_height / 2.0)) for index, centre in enumerate(row_centres) if south < centre < north]
        weight = math.fsum(share for _, share in inside)
        monthly = [math.fsum(zonal[month][index] * share for index, share in inside) / weight for month in range(12)]
        bands.append({
            season: round(math.fsum(monthly[month] * month_days[month] for month in months) / math.fsum(month_days[month] for month in months), 3)
            for season, months in seasons.items()
        })
    return bands


def temperature_bands() -> tuple[list[dict[str, float]], dict]:
    found = cached("cru", "absolute_v5.nc", cru_url)
    variables = read_netcdf(found.path)
    field = variables["tem"]
    months, rows, columns = field.shape
    if field.attributes["_FillValue"] in field.values:
        raise ValueError("the CRU absolute temperature grid has empty cells, which the band means do not allow for")
    scale = field.attributes["scale_factor"]
    zonal = [
        [mean(field.values[(month * rows + row) * columns : (month * rows + row + 1) * columns]) * scale for row in range(rows)]
        for month in range(months)
    ]
    centres = variables["lat"].values
    described = {
        "quantity": "surface temperature: air temperature at 2 m over land and sea-surface temperature over the ocean",
        "period": "1961-1990",
        "dataset": "CRU absolute temperature climatology on a 5 degree grid; Jones, New, Parker, Martin and Rigor (1999), Reviews of Geophysics 37, 173-199; Climatic Research Unit (University of East Anglia) and Met Office, Open Government Licence v3",
        "method": "mean around each 5 degree row of latitude, rows joined into 10 degree bands by their area",
        **sourced(found),
    }
    return band_means(zonal, centres, abs(centres[1] - centres[0])), described


def precipitation_bands() -> tuple[list[dict[str, float]], dict]:
    totals = [[0.0] * gpcp_rows for _ in range(12)]
    centres: list[float] = []
    stamps = []
    years = range(normal_first_year, normal_last_year + 1)
    for year in years:
        first = (year - gpcp_first_year) * 12
        query = f"precip[{first}:{first + 11}][0:{gpcp_rows - 1}][0:{gpcp_columns - 1}]"
        found = cached("gpcp", f"precip_{year}.dods", gpcp_url + ".dods?" + urllib.parse.quote(query, safe=":"))
        stamps.append(found.retrieved_utc)
        data = found.path.read_bytes()
        cursor = data.index(b"Data:\n") + 6
        arrays = []
        for code, size in (("f", 4), ("d", 8), ("f", 4), ("f", 4)):
            (count,) = struct.unpack_from(">i", data, cursor)
            arrays.append(struct.unpack_from(f">{count}{code}", data, cursor + 8))
            cursor += 8 + count * size
        values, days, latitudes, _ = arrays
        held = [date(1800, 1, 1) + timedelta(days=day) for day in days]
        if held != [date(year, month, 1) for month in range(1, 13)] or len(values) != 12 * gpcp_rows * gpcp_columns:
            raise ValueError(f"the GPCP reply for {year} holds {held[0]} to {held[-1]} and {len(values)} values")
        if min(values) < 0.0:
            raise ValueError(f"the GPCP grid for {year} has empty cells, which the band means do not allow for")
        centres = list(latitudes)
        for month in range(12):
            for row in range(gpcp_rows):
                begin = (month * gpcp_rows + row) * gpcp_columns
                totals[month][row] += mean(values[begin : begin + gpcp_columns])
    zonal = [[total / len(years) for total in month] for month in totals]
    described = {
        "quantity": "precipitation rate, rain and snow together as depth of water",
        "period": f"{normal_first_year}-{normal_last_year}",
        "dataset": "GPCP Version 2.3 Combined Precipitation Dataset on a 2.5 degree grid, a merge of satellite estimates and rain gauges; Adler et al. (2003), Journal of Hydrometeorology 4, 1147-1167; the copy held by the NOAA Physical Sciences Laboratory",
        "method": "each calendar month averaged over the 30 years, then the mean around each 2.5 degree row of latitude, rows joined into 10 degree bands by their area",
        "source": gpcp_url,
        "retrieved_utc": max(stamps),
    }
    return band_means(zonal, centres, abs(centres[1] - centres[0])), described


def latitude_bands() -> dict:
    temperature, temperature_source = temperature_bands()
    precipitation, precipitation_source = precipitation_bands()
    return {
        "bands": "18 bands of 10 degrees of latitude, from the south pole to the north pole",
        "seasons": "year, December to February and June to August, each a mean of its months weighted by their length with February as 28.25 days",
        "area_weight": "the band's share of the globe's surface, half the difference of the sines of its edges",
        "temperature": temperature_source,
        "precipitation": precipitation_source,
        "rows": [
            {
                "south_deg": south,
                "north_deg": north,
                "area_weight": round(sine_span(south, north) / 2.0, 6),
                "temperature_c": temperature[index],
                "precipitation_mm_per_day": precipitation[index],
            }
            for index, (south, north) in enumerate(band_edges())
        ],
    }


def add_spans(counts: list[float], spans: list[tuple[int, int]], weight: float) -> None:
    for first, stop in spans:
        for cell in range(first // nodes_per_degree, (stop - 1) // nodes_per_degree + 1):
            base = cell * nodes_per_degree
            inside = min(stop, base + nodes_per_degree) - max(first, base + 1)
            if inside > 0:
                counts[cell] += weight * inside
            if first <= base:
                counts[cell] += 0.5 * weight
                counts[cell - 1] += 0.5 * weight


def add_heights(sums: list[float], spans: list[tuple[int, int]], weight: float, values: tuple[int, ...], running: list[int]) -> None:
    for first, stop in spans:
        for cell in range(first // nodes_per_degree, (stop - 1) // nodes_per_degree + 1):
            base = cell * nodes_per_degree
            low = max(first, base + 1)
            high = min(stop, base + nodes_per_degree)
            if low < high:
                sums[cell] += weight * (running[high] - running[low])
            if first <= base:
                sums[cell] += 0.5 * weight * values[base]
                sums[cell - 1] += 0.5 * weight * values[base]


def surface_map() -> dict:
    grid = etopo_grid()
    lon_cells = (etopo_columns - 1) // nodes_per_degree
    lat_cells = (etopo_rows - 1) // nodes_per_degree
    fields: dict[str, list[list[float | None]]] = {}
    sources = {}
    for field, layer in surface_layers.items():
        rings, found = read_rings(layer)
        sources[field] = {"layer": layer, **sourced(found)}
        crossings = raster_crossings(rings, 0, etopo_rows - 1)
        counts = [[0.0] * lon_cells for _ in range(lat_cells)]
        sums = [[0.0] * lon_cells for _ in range(lat_cells)]
        weights = [0.0] * lat_cells
        with grid.path.open("rb") as file:
            for row in range(etopo_rows):
                spans = covered_columns(crossings[row])
                cosine = math.cos(math.radians(row_latitude(row)))
                on_edge = row % nodes_per_degree == 0
                shared = [(row // nodes_per_degree - 1, 0.5), (row // nodes_per_degree, 0.5)] if on_edge else [(row // nodes_per_degree, 1.0)]
                values = etopo_row(file, row) if field == "land_fraction" else ()
                running = [0, *itertools.accumulate(values)]
                for band, share in shared:
                    if 0 <= band < lat_cells:
                        weights[band] += cosine * share * nodes_per_degree
                        add_spans(counts[band], spans, cosine * share)
                        if values:
                            add_heights(sums[band], spans, cosine * share, values, running)
        fields[field] = [[round(min(count / weights[band], 1.0), 4) for count in counts[band]] for band in range(lat_cells)]
        if field == "land_fraction":
            fields["land_height_m"] = [
                [round(total / count, 1) if count > 0.0 else None for total, count in zip(sums[band], counts[band])]
                for band in range(lat_cells)
            ]
        print(f"reduced {layer}")
    sources["land_height_m"] = {
        "dataset": "ETOPO1 1 arc-minute global relief model, ice surface, grid-registered; Amante and Eakins (2009), NOAA Technical Memorandum NESDIS NGDC-24",
        **sourced(grid),
    }
    return {
        "grid": {
            "lon_cells": lon_cells,
            "lat_cells": lat_cells,
            "west_deg": -180.0,
            "north_deg": 90.0,
            "order": "rows from north to south, each row from west to east",
        },
        "fields_described": {
            "land_fraction": "share of the cell inside the Natural Earth 1:10m land outline, which counts lakes and grounded ice as land and leaves out the Antarctic ice shelves and the Caspian Sea; the source's 'Null island' marker at 0 N 0 E is not land and is not read",
            "lake_fraction": "share of the cell inside a Natural Earth 1:10m lake",
            "glaciated_fraction": "share of the cell inside a Natural Earth 1:10m glaciated area: ice sheets, ice caps and glaciers on land",
            "ice_shelf_fraction": "share of the cell inside a Natural Earth 1:10m Antarctic ice shelf",
            "land_height_m": "mean ETOPO1 ice-surface height over the part of the cell inside the land outline; null where the cell has no land. It is below zero where the land is below sea level, where a lake's bed is, and where the outline has an islet the height grid shows as sea bed",
        },
        "method": "each outline is filled at ETOPO1's arc-minute nodes, row by row, and every node is weighted by the cosine of its latitude, with nodes on a cell's edge shared between the cells either side; no cell is adjusted afterwards",
        "sources": sources,
        "fields": fields,
    }


def overlaps(source_edges: list[float], target_edges: list[float]) -> list[list[tuple[int, float]]]:
    return [
        [
            (index, min(high, upper) - max(low, lower))
            for index, (lower, upper) in enumerate(zip(source_edges, source_edges[1:]))
            if min(high, upper) > max(low, lower)
        ]
        for low, high in zip(target_edges, target_edges[1:])
    ]


def regrid_surface(surface: dict, lon_cells: int, lat_cells: int) -> dict:
    grid = surface["grid"]
    source_lon = [grid["west_deg"] + 360.0 * index / grid["lon_cells"] for index in range(grid["lon_cells"] + 1)]
    target_lon = [grid["west_deg"] + 360.0 * index / lon_cells for index in range(lon_cells + 1)]
    source_lat = [-math.sin(math.radians(grid["north_deg"] - 180.0 * index / grid["lat_cells"])) for index in range(grid["lat_cells"] + 1)]
    target_lat = [-math.sin(math.radians(grid["north_deg"] - 180.0 * index / lat_cells)) for index in range(lat_cells + 1)]
    across = overlaps(source_lon, target_lon)
    down = overlaps(source_lat, target_lat)

    land = surface["fields"]["land_fraction"]
    height = surface["fields"]["land_height_m"]
    fields: dict[str, list[list[float | None]]] = {field: [] for field in (*surface_layers, "land_height_m")}
    for rows in down:
        for field in surface_layers:
            values = surface["fields"][field]
            fields[field].append([
                round(
                    math.fsum(values[row][column] * tall * wide for row, tall in rows for column, wide in columns)
                    / math.fsum(tall * wide for row, tall in rows for column, wide in columns),
                    4,
                )
                for columns in across
            ])
        line: list[float | None] = []
        for columns in across:
            area = math.fsum(land[row][column] * tall * wide for row, tall in rows for column, wide in columns)
            lifted = math.fsum(height[row][column] * land[row][column] * tall * wide for row, tall in rows for column, wide in columns if height[row][column] is not None)
            line.append(round(lifted / area, 1) if area > 0.0 else None)
        fields["land_height_m"].append(line)
    return {
        "grid": {**grid, "lon_cells": lon_cells, "lat_cells": lat_cells},
        "fields_described": surface["fields_described"],
        "method": surface["method"] + f"; then carried from the {grid['lon_cells']} by {grid['lat_cells']} grid to this one by the exact area each cell shares, heights weighted by land area",
        "sources": surface["sources"],
        "fields": fields,
    }


model_columns = 96
model_rows = 48
planet_surface_source = (
    "the Earth map of earth_surface_1deg.json (Natural Earth 1:10m land, lakes, glaciated areas and Antarctic ice shelves, ETOPO1 ice-surface height) "
    "carried by weather_probe.py planet-surface to the global model's grid by the exact area each cell shares; land is the land outline, which holds lakes, "
    "plus the Antarctic ice shelves; ice is the glaciated area plus the ice shelves, as shares of the whole cell; height is the land-weighted mean ETOPO1 height "
    "over land and shelf with the shelf at 0 m, kept below zero where the source is; no cell is adjusted by any result; columns run east from 0 deg and rows north from the south pole"
)


def planet_surface(surface: dict, columns: int, rows: int) -> dict[str, list[float]]:
    regridded = regrid_surface(surface, columns, rows)["fields"]
    half = columns // 2
    land: list[float] = []
    ice: list[float] = []
    height: list[float] = []
    for row in range(rows):
        source_row = rows - 1 - row
        for column in range(columns):
            source_column = (column + half) % columns
            outline = regridded["land_fraction"][source_row][source_column]
            shelf = regridded["ice_shelf_fraction"][source_row][source_column]
            glaciated = regridded["glaciated_fraction"][source_row][source_column]
            lifted = regridded["land_height_m"][source_row][source_column]
            covered = min(outline + shelf, 1.0)
            land.append(round(covered, 4))
            ice.append(round(min(glaciated + shelf, covered), 4))
            height.append(round(lifted * outline / (outline + shelf), 1) if lifted is not None and outline + shelf > 0.0 else 0.0)
    return {"land": land, "ice": ice, "height": height}


def planet_surface_lines(surface: dict, columns: int, rows: int) -> list[str]:
    cells = planet_surface(surface, columns, rows)
    return [
        "[Surface]",
        f"columns = {columns}",
        f"rows = {rows}",
        "land = " + ",".join(f"{value:g}" for value in cells["land"]),
        "ice = " + ",".join(f"{value:g}" for value in cells["ice"]),
        "height = " + ",".join(f"{value:g} m" for value in cells["height"]),
    ]


def with_planet_surface(text: str, lines: list[str]) -> str:
    kept: list[str] = []
    section = ""
    for raw in text.splitlines():
        stripped = raw.strip()
        if stripped.startswith("[") and stripped.endswith("]"):
            section = stripped[1:-1]
            if section == "Sources":
                kept.extend(lines)
                kept.append("")
        if section == "Surface" or (section == "Sources" and stripped.startswith("surface =")):
            continue
        kept.append(raw)
    while len(kept) > 1 and kept[-2] == "" and kept[-1] == "":
        kept.pop()
    if kept and kept[-1] == "":
        kept.pop()
    kept.append(f"surface = {planet_surface_source}")
    return "\n".join(kept) + "\n"


def circ_member(archive: zipfile.ZipFile, name: str) -> list[str]:
    member = next(entry for entry in archive.namelist() if entry.endswith(name) and "__MACOSX" not in entry)
    return archive.read(member).decode("utf-8", errors="replace").splitlines()


def numeric_rows(lines: list[str]) -> list[list[float]]:
    rows = []
    for line in lines:
        fields = line.split()
        try:
            rows.append([float(field) for field in fields])
        except ValueError:
            continue
    return [row for row in rows if row]


def circ_case(case: int) -> dict:
    inputs = cached("circ", f"case{case}_input.zip", circ_files_url + f"case{case}_input.zip")
    outputs = cached("circ", f"case{case}_output.zip", circ_files_url + f"case{case}_output.zip")
    with zipfile.ZipFile(inputs.path) as archive:
        surface = numeric_rows(circ_member(archive, f"Tsfc_sza_nlev_case{case}.txt"))
        levels = numeric_rows(circ_member(archive, f"level_input_case{case}.txt"))
        layers = numeric_rows(circ_member(archive, f"layer_input_case{case}.txt"))
    with zipfile.ZipFile(outputs.path) as archive:
        broadband = numeric_rows(circ_member(archive, f"LW_lblrtm_bb_case{case}.txt"))
        spectral = numeric_rows(circ_member(archive, f"LW_lblrtm_1cm-1_case{case}.txt"))
    level_count = int(surface[0][0])
    top = max(broadband, key=lambda row: row[0])
    bottom = min(broadband, key=lambda row: row[0])
    bands = int(math.ceil((max(row[0] for row in spectral) - circ_lowest_cm) / circ_band_width_cm))
    outgoing = [0.0] * bands
    surface_down = [0.0] * bands
    for wavenumber, up, down in spectral:
        band = int((wavenumber - circ_lowest_cm) // circ_band_width_cm)
        outgoing[band] += up
        surface_down[band] += down
    return {
        "case": case,
        "description": circ_clear_cases[case],
        "input_url": inputs.url,
        "output_url": outputs.url,
        "retrieved_utc": inputs.retrieved_utc,
        "surface_temperature_k": surface[1][0],
        "levels": [{"pressure_hpa": row[2], "temperature_k": row[3]} for row in levels[:level_count]],
        "layers": [
            {"pressure_hpa": row[1], "temperature_k": row[2], "water_vapour_vmr": row[3], "carbon_dioxide_vmr": row[4], "ozone_vmr": row[5]}
            for row in layers
        ],
        "lblrtm": {
            "outgoing_w_m2": top[2],
            "surface_down_w_m2": bottom[3],
            "surface_up_w_m2": bottom[2],
        },
        "lblrtm_bands": {
            "outgoing_w_m2": [round(value, 6) for value in outgoing],
            "surface_down_w_m2": [round(value, 6) for value in surface_down],
        },
    }


def longwave_reference() -> dict:
    return {
        "about": "Clear-sky longwave fluxes by the line-by-line model LBLRTM for the five clear cases of CIRC Phase I, with the columns they were computed on, reduced for weather_probe.py longwave-reference. The weather module never reads this file; it is a validation reference for its longwave scheme, as earth_sun.json is for its star positions.",
        "source": "CIRC, the Continual Intercomparison of Radiation Codes, Phase I (L. Oreopoulos and others, The Continual Intercomparison of Radiation Codes: Results from Phase I, Journal of Geophysical Research 117, D06118, 2012); the case pages and files of NASA Goddard's Climate and Radiation Laboratory",
        "pages": circ_pages,
        "model": "LBLRTM v11.1 with the line file AER_V_2.0 and the water vapour continuum MT_CKD_2.0, 3 streams, surface emissivity 1, no aerosol in the longwave (the output page)",
        "gases": "H2O, CO2, O3, N2O, CO, CH4, O2, CCl4, CFC-11 and CFC-12 by layer; the gases other than H2O, CO2 and O3 from the US Standard Atmosphere (the input page). CO2 is 360 ppmv in cases 1 to 3, 375 in case 4 and 750 in case 5 (the case page)",
        "columns": "ARM radiosonde columns below about 20 km and climatological profiles above (the case page)",
        "units": "pressures in hPa, temperatures in K, volume mixing ratios per the input files, fluxes in W/m^2; lblrtm_bands are sums of the 1 cm^-1 spectral output over 10 cm^-1 bands starting at 10 cm^-1, upward at the top and downward at the surface",
        "band_width_cm": circ_band_width_cm,
        "lowest_cm": circ_lowest_cm,
        "dry_air_molar_mass": dry_air_molar_mass,
        "water_molar_mass": water_molar_mass,
        "retrieved_utc": utc_now(),
        "cases": [circ_case(case) for case in circ_clear_cases],
    }
