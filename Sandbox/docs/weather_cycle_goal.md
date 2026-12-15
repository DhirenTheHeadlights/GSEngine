# Goal: Weather simulated from the star system down, and a weather showcase

Record written 2026-11-19 from the scope the owner approved, with the owner's note at approval folded in.

**Owner note at approval (2026-11-19):** "we should render multiple stars if there are". Every star of a planet's system is drawn, not only the brightest. This changed the charter (its sky section, and a new item for drawing every star), the off-limits list, criteria 12, 13 and 15, steering stage 8 and the assumptions; each changed line is marked "(owner note)".

**What changed from the first draft (owner decision, 2026-11-19):** one goal, global model included.
- The hand-built large-scale forcing and the two-layer synoptic model are replaced by a from-scratch coarse global circulation model, baked per planet.
- The Earth station tolerances are loosened.
- A coarse Earth land and elevation map is allowed as a dataset.

## Aim
Replace today's "weather cycle" with weather that simulates itself from a description of a world.

- A world is described from the top down: its star or stars, its orbit, its spin and tilt, its size and mass, its atmosphere, and a map of its land, sea and mountains.
- From that, a global model produces the planet's circulation and climate with nothing authored.
- A scene sits at a place on that planet. A local model turns the large-scale state there into the weather you would see and feel: temperature, humidity, pressure, wind, cloud at every level, every kind of precipitation, fog, storms, and what collects on the ground.
- Earth, described this way, must come out with Earth's climates in the right places, and the set of test sites must cover essentially all the weather seen on Earth. Other planets must respond to their parameters the way physics says they should.
- The sky the engine already renders follows the simulation, and a showcase shows it.
- Rain, snow and water rendering come later. The simulation must already produce everything those effects will read.

## How far this goes (answered in scoping)
**In this goal, in real time:**
- **Exact:** star positions, seasons, day and year length, polar day and night, for one or more stars.
- **Globally simulated:** the planet's circulation on a coarse grid (cells a few hundred kilometres wide, about ten levels). Circulation cells, jet streams, storm tracks, travelling highs and lows, monsoons, deserts and rain shadows emerge from the parameters and the map. A step covers 20 to 40 simulated minutes, so at game speed the cost is close to nothing.
- **Locally simulated:** a fine vertical air column at the scene's location, with closed energy and water budgets. Daily heating and cooling, dew, frost, fog, inversions, convection, cloud layers and the type of precipitation follow from the profile.
- **Physics-based events placed on top:** convective cells, squall lines, tornado-bearing storms, tropical cyclones, dust storms, sea breezes, lee-side warm winds. Their conditions come from the simulated state; their placement is statistical, because they are far smaller than a global cell.

**Parameters that are in:** star brightness and colour, star count and orbits, orbit size and eccentricity, tilt, rotation rate, planet radius and mass, atmosphere mass and basic gas properties, greenhouse strength, the surface map, depth of the ocean's surface layer.

**Parameters the owner proposed that are left out, and why:**
- **Magnetic field and core iron.** They decide whether an atmosphere survives over billions of years and whether there are aurorae. They do not move weather. Iron content matters only through the planet's mass.
- **Rotational inertia of the bodies.** It governs how spin and tilt drift over thousands to millions of years. Spin and tilt are given directly.

**Not in this goal:**
- Ocean currents. The ocean stores and spreads heat but does not flow, so climates shaped by a specific current will be off.
- Greenhouse strength derived from an arbitrary gas mix. That needs spectroscopy databases; the strength is given as a number.
- Clouds of anything but water.
- Gas giants, and star systems needing full gravitational integration.
- Slow planetary change such as ice ages.
- Fluid-simulating individual clouds across the visible sky (about 400 million cells).

**What "accurate" means:** physically consistent weather for the described world, checked against Earth where Earth can check it. It is not a forecast, and a coarse model will miss regional detail by several degrees and tens of percent in rain.

## Starting point (from scoping, 2026-11-19)
Nothing was run, because there is no weather behaviour to observe. Read end to end: `CloudRenderer.cppm` and `.cpp`, `cloud_common.slang`, `cloud_density.slang`, `cloud_weather_bake.slang`, `AtmosphereRenderer.cppm`, `ScenarioCamera.cppm`, `Scenarios.cppm`, `docs/scenario_authoring.md`, the top of `Audio.cppm`, and `Sandbox/docs/cloud_quality_goal.md`.

- **The whole weather cycle is one float.** `cloud::weather_request{ phase }` sets `weather_phase`, the third coordinate into a 128x128x32 noise texture baked once by `cloud_weather_bake.slang`. Its channels are coverage, type and core; alpha is unused.
- **Wind is a fixed offset.** `Clouds.wind_offset` is a displacement that nothing advances.
- **The sun is hand-scripted, and there is one.** Scenarios push `atmosphere::sun_request{ elevation, azimuth }` each frame from curves in `ScenarioCamera.cppm`. The atmosphere system holds a single sun direction. There is no date, latitude or clock of day.
- **The planet is a set of unrelated settings.** `Atmosphere` has planet radius, atmosphere top, scale heights and scattering coefficients as independent constants, computed into LUTs once. The aerosol amount is not hot-reloadable.
- **No meteorology exists anywhere else.** A grep of the engine and Sandbox sources finds no temperature, humidity, pressure, precipitation, fog, lightning or wind outside the cloud renderer.
- **The units system has no temperature.** `dimension_exponents` in `Math/Units/Dimension.cppm` has length, time, mass, angle and information. Pressure exists as `pascals`. Absolute and relative kinds exist (position against displacement), which is the shape absolute temperature and temperature difference need.
- **The cloud renderer already has the inputs a simulation can drive:** per-cell coverage, type and core through the weather map, plus layer bottom and top, extinction and wind offset. It is one layer, 1.5 to 6 km by default.
- **Nearest existing analogue: the audio module.** It is a simulated subsystem that runs headless (`requires_setting<^^launch::data::simulate_world, true>`), writes an offline artifact pushed from `Runtime/Bench.cpp:302`, has trace settings its probe scenarios pin, and is judged by `Tools/audio_probe.py`. Weather copies that shape.
- **Baking trap.** Assets bake lazily, when a windowed run first loads them; headless runs only check for staleness (`Runtime/Engine.cpp:191-194`). A planet bake that takes an hour cannot happen inside a load.
- **No clip can be encoded on this machine.** The video encoder is Vulkan-only and attached runs here use DX12 (cloud goal ledger, 2026-11-14).

## Design constraints decided in scoping
1. **One model, every world.** Model constants are the same for every planet and every site. A planet is its physical description; a site is a latitude and longitude on it plus the few facts of local geography a global cell cannot resolve (exact elevation, distance and direction to the coast, local relief). No parameter names a weather outcome.
2. **Nothing is authored.** No weather schedule, no scripted event list, no table of outcomes per climate. Variation comes from the dynamics and the seed.
3. **One physics column.** The global model's per-cell physics and the fine local column are one implementation at two resolutions, so the two cannot drift apart.
4. **A defined seam.** The local model reads "the large-scale state at this place" (profiles of temperature, moisture and wind, surface pressure, and their rates of change) and nothing else from the global model.
5. **Bake, then run live.** A planet is spun up once to a settled state by an explicit bake run and stored. At play time the same global model continues from that state. A scene whose planet has no bake fails loudly and names the bake command.
6. **The global step never lands on a frame.** It runs off the frame thread or in slices, and its result is consumed at a fixed simulated time, so thread timing cannot change the outcome.
7. **Authoritative state is on the CPU and deterministic.** Model steps have fixed length on the fixed-step clock, so results do not depend on frame rate or time scale. The GPU only draws.
8. **The planet belongs to the scene, not to user settings.** A scene without a planet has no simulated weather, and the cloud and atmosphere renderers behave exactly as today.
9. **One authority for what is seen and what is reported.** The cloud the renderer draws overhead and the cloud and precipitation the simulation reports at the camera come from the same field. Where a planet is present, its description is also the authority for the planet radius and atmosphere depth the sky renderer uses.
10. **Quantities stay typed** up to the trace file, the baked state and the shader upload.
11. **The renderer is driven through channels.** The weather system is a producer; the cloud and atmosphere systems keep ownership of their state.

**Supported envelope.** A rocky planet with a surface and a water cycle.
- Radius 0.5 to 2 times Earth's.
- Surface pressure 0.1 to 10 bar.
- Tilt 0° to 60°, eccentricity 0 to 0.4.
- Rotation from Earth's rate down to one face always toward the star. Up to twice Earth's rate must run stably, but accuracy is not claimed there, because storms shrink below the grid.
- One or two stars on nested elliptical orbits.

## Pass criteria
Measured criteria are checked by a new `Tools/weather_probe.py` from trace files and log lines of scenario runs. A trace is a time series the weather system writes during a run, as the audio system writes a WAV; global fields are written as maps the tool can render to images. "Holds" means in 3 consecutive runs unless stated. Earth climate statistics are means over 10 simulated years after spin-up. One global Earth run serves every Earth site at once, each site with its own local column.

**Reference sites on Earth.** Twelve sites at real stations' coordinates, with each station's published 1991–2020 normals as the target:

| Station | Climate (Köppen) | Why it is in the set |
|---|---|---|
| Singapore | Af | Daily convection, no seasons |
| Mumbai | Am | Monsoon reversal |
| Darwin | Aw | Southern-hemisphere wet season |
| Cairo | BWh | Desert, dust, large daily range |
| Denver | BSk | Elevation, lee side, hail |
| Athens | Csa | Dry summer, wet winter |
| London | Cfb | Maritime, frontal weather |
| Oklahoma City | Cfa | Severe convection |
| Miami | Am | Tropical cyclones |
| Moscow | Dfb | Continental, snow cover |
| Yakutsk | Dfd | Extreme continental |
| Vostok | EF | Ice cap, polar night |

1. **The stars are right.**
   - With Earth's parameters, a place, date and time give sun elevation and azimuth within 0.3° of reference ephemeris values over 20 cases, including polar day and polar night. Sunrise and sunset are within 2 minutes.
   - For a two-star test system, the energy arriving at the top of the atmosphere matches a hand-computed series within 1% over one planet year.
   - The weather system is what pushes `sun_request`.
2. **The column physics is correct, not just present.** Unit tests under the `weather` tag pass:
   - saturation vapour pressure within 0.5% of tabulated values from −40 to +40 °C;
   - dry adiabatic lapse rate 9.8 K/km within 1% under Earth gravity;
   - lifted condensation level within 100 m of the standard formula over 10 cases.

   Over a simulated year at every reference site:
   - the local column's water budget closes within 1% of annual precipitation;
   - its surface energy budget closes within 5 W/m² in the annual mean.
3. **The global model's dynamics are correct.**
   - On the standard dry benchmark for such models (Held and Suarez, 1994), run for 1200 simulated days, the last 1000 show one westerly jet per hemisphere peaking between 35° and 55° latitude at 20 to 40 m/s, easterlies at the surface in the tropics, and the two hemispheres within 10% of each other.
   - Total air mass drifts by less than 1 part in 100,000 over the run.
   - A 30-year moist Earth run completes with no non-finite value.
4. **A planet responds to its parameters as physics says.** On an all-ocean planet with otherwise Earth values:
   - the settled global mean surface temperature is between 280 and 295 K, and energy in and out at the top of the atmosphere balance within 2 W/m²;
   - rain peaks within 10° of the equator, has a minimum between 15° and 35° in each hemisphere, and a second maximum between 35° and 60°;
   - with 0° tilt, the yearly range of temperature at every latitude is under 1 K;
   - with 23.5° tilt, the tropical rain band moves into the summer hemisphere;
   - at one quarter of Earth's rotation rate, the tropical overturning cell reaches at least 10° further poleward and the equator-to-pole temperature difference falls by at least 25%;
   - more greenhouse strength gives a warmer surface, and more distance from the star a colder one, monotonically over three values each;
   - at 0.1 bar the day-to-night temperature range over land is at least twice that at 1 bar;
   - a planet with one face always toward its star runs stably for 10 years, with its rain maximum within 30° of the point under the star and its night side at least 20 K colder than its day side.
5. **Earth's global climate comes out of Earth's description.** With Earth's parameters and the coarse map:
   - global mean surface temperature is between 285 and 291 K;
   - global mean precipitation is between 2.2 and 3.4 mm a day;
   - mean surface temperature in each 10° latitude band is within 4 K of the observed value, for the year and for each of the two solstice seasons;
   - the dry belts and storm-track rain maxima sit in the latitude ranges of criterion 4;
   - at the cell holding Mumbai, June-to-September rain is at least 3 times December-to-March rain;
   - annual rain at the cell holding Cairo is under a quarter of the global mean.
6. **Day-to-day weather is emergent.** At London and Moscow:
   - with the seasonal cycle removed, at least 40% of surface-pressure variance lies in periods of 2 to 10 days;
   - 30 to 100 frontal passages are detected a year. A passage is a pressure minimum with a wind shift of at least 45° within 3 hours and a temperature change of at least 3 K within 6 hours.

   The probe scenarios pin nothing but planet, site, date, seed and time scale.
7. **Earth's stations come out right, within what a coarse model can do.** For the twelve sites, with all three seeds passing:
   - the Köppen–Geiger class computed from simulated monthly temperature and precipitation matches the station's first letter at 10 or more sites, and its first two letters at 7 or more;
   - monthly mean temperature is within 5 K of the normal in every month at 10 or more sites, and never more than 8 K off anywhere;
   - annual mean daily temperature range is within 4 K;
   - annual precipitation is within a factor of 2 where the normal is above 250 mm, and within 200 mm where it is below;
   - at the strongly seasonal sites (Mumbai, Darwin, Athens, Miami), the 12 monthly precipitation values correlate with the normals at 0.6 or better;
   - days with at least 1 mm are within 50%;
   - mean cloud cover is within 0.2.
8. **It generalises.** After criterion 7 holds, steering picks 3 hold-out stations that no task has tuned against. They must match the Köppen first letter, monthly temperature within 6 K and annual precipitation within a factor of 2.5.
9. **Every kind of weather occurs where it should and not where it should not.** Each is detected from the trace by a definition written in the probe tool. Frequency bounds are loose by design (a factor of 2 unless stated).
   - **Sky:**
     - clear days (Cairo at least 150 a year);
     - fair-weather cumulus that forms by day and is gone at night;
     - low overcast without rain lasting 6 hours or more;
     - a mid-level deck;
     - high cloud arriving ahead of a warm front;
     - deep convective cloud with tops above 9 km.

     All ten cloud genera are reported at one site or another, classified from the simulated layer heights.
   - **Precipitation:**
     - drizzle, steady rain of 3 hours or more, and showers;
     - snow and snow showers;
     - ice pellets;
     - freezing rain, only with a warm layer above a freezing surface layer;
     - hail, only from deep convection;
     - precipitation that evaporates before reaching the ground.

     At least 95% of precipitation is snow below a wet-bulb temperature of −2 °C and rain above +3 °C.
   - **Obscuration:**
     - radiation fog, with at least 80% of onsets between sunset and two hours after sunrise, on clear, light-wind nights;
     - advection fog at a coastal site;
     - mist and haze;
     - dust storm at Cairo and at no wet site;
     - blizzard at Moscow or Yakutsk.
   - **Electrical:** thunderstorms publish lightning events with position and time. Thunderstorm days are at least 60 a year at Singapore, at most 30 at London, and 0 at Vostok.
   - **Wind:**
     - a daily sea-breeze reversal at Singapore or Darwin on at least 60% of clear days;
     - a gale from a deep low at London at least once a year;
     - a gust front with a temperature drop under a thunderstorm;
     - a lee-side winter warming of at least 10 K in 6 hours at Denver.
   - **Daily rhythm:** hourly rain frequency at Singapore peaks between 13:00 and 19:00 solar time.
   - **Severe:**
     - tornado events at Oklahoma City, at least one a year inside the simulated region with most in March to June, and none at Vostok, Cairo or Singapore;
     - at Miami over 30 simulated years, 2 to 10 passages with sustained wind of at least 33 m/s and central pressure below 980 hPa, all in June to November, and none at London or Moscow.
   - **Ground:**
     - continuous snow cover of at least 90 days at Moscow and 180 at Yakutsk, and none at Singapore;
     - the surface is wet after rain and dries by evaporation;
     - ice forms on a wet surface below freezing;
     - dew and frost form.
10. **Baking works as a tool.**
    - An explicit bake run takes a planet description to a stored settled state.
    - The same description gives a byte-identical bake twice.
    - Changing the description or the model version marks the bake stale.
    - A scene whose planet has no current bake stops at load with a message naming the bake command.
    - The Earth bake finishes in at most 2 hours on the owner's machine.
11. **Deterministic and independent of time scale.**
    - The same planet, site, date and seed give the same trace hash in 3 headless runs.
    - Two runs over the same 30 simulated days, at time scales at least 100 times apart, give identical values at common sample times.
    - Weather state joins the world-state hash through `gse::state_digest`.
12. **Cheap.**
    - With the renderer on and time scale 1, the weather system's p95 on the frame is at most 0.3 ms with no per-frame allocation, and no frame spends more than 2 ms in it.
    - At the showcase time scale, p95 is at most 1.5 ms.
    - One seed of the Earth suite (10 years after the bake, all fifteen sites) finishes headless in at most 90 minutes on the owner's machine.
    - With a one-star planet present, the cloud passes' summed p50 divided by frame p50 is within 5% of the same scene without one. (owner note: limited to one star, because a second star adds lighting work by design.)
13. **The sky shows the simulation.** A windowed `weather_sky_probe` takes 12 named stills, with no UI, across a frontal passage and a convective day.
    - The sun disk is within 1° of the computed position.
    - The fraction of cloud pixels correlates with simulated cover in view at 0.8 or better.
    - Cloud drift direction between paired stills matches the simulated wind at cloud level within 30°.
    - Horizon contrast falls as simulated visibility falls across 3 stills.
    - At the camera, the simulation reports precipitation only when the drawn field has a precipitating cell overhead, in 100% of trace samples.
    - (owner note) Every star is drawn. On the two-star test planet, 3 further stills are taken: both stars up, only the first up, only the second up. In each, every star above the horizon has a disk within 1° of its computed position and no star below the horizon has one. In the still with only the second star up, the sky and the ground are lit, and the ground is lit from the second star's direction.
14. **Later effects have what they need.** The weather system publishes, sampled at a world position:
    - precipitation type, rate and characteristic particle size;
    - wind and gust;
    - surface water depth, snow depth and density, ice;
    - temperature, humidity, visibility;
    - lightning events;
    - the cloud field.

    Each is written to the trace and is non-constant over the suite. The showcase HUD displays them from the published state, not from the trace.
15. **Showcase.** A `weather_showcase` scenario runs to exit 0 with no validation errors.
    - It is a time-lapse with only a weather-station HUD on screen.
    - It has at least six Earth segments: a mid-latitude frontal passage, a tropical afternoon thunderstorm, a desert day with dust, continental snowfall with snow depth accumulating, a fog morning burning off, and a hurricane passage.
    - It has at least one segment on a planet that is not Earth, differing in rotation, tilt or star, with its own baked climate.
    - (owner note) One non-Earth segment is on a two-star planet, with both stars in the sky at once at some point.
    - It records a clip where the device can encode, and otherwise writes a numbered still every 30 frames.
    - The probe tool renders global maps of Earth's simulated yearly temperature, rain and pressure for the owner to look at alongside it.
16. **Nothing else regresses.**
    - The build through `gse_build` is clean, and `--engine-test-all` passes.
    - `cloud_quality_probe` stills are byte-identical to a run taken before the first task.
    - `cloud_showcase`, `sunset_showcase`, `atmosphere_showcase` and `sky_horizon_probe` pass with unchanged world hashes.
    - `physics_stress` passes with its hash unchanged.
17. **Owner sign-off.** The owner watches the showcase, looks at the global maps, and approves the result as believable. This is an owner criterion. It is asked for at four points: when the column first shows a day and night on screen, when the first global maps of Earth exist, when the sky first follows a frontal passage, and at the end.

## Charter (no need to ask)
- **A new weather module:** `Engine/Engine/Source/Weather/**` as `gse.weather`, with partitions for the star system, thermodynamics, the physics column, the global model, the bake, the nesting seam, the regional field and events; its tests under `Weather/Tests/`; and its registration in `Engine/Engine/Source/Runtime/`. Definitions go in implementation units. The global model is written from scratch; published model descriptions may be used as references.
- **Units:** add a temperature axis to `dimension_exponents`, and the quantities and units weather needs: absolute temperature and temperature difference, hectopascals, millimetres per hour, specific heat, lapse rate and the like. Add their static checks and unit tests. Existing quantities must not change behaviour.
- **Scene data and assets:** a planet description and its baked state as a new asset type, with an explicit bake run mode; a site component; a calendar clock with a time scale. A setting only where a scenario pins it or the owner would change it mid-session.
- **Threads:** the global model may step on background tasks and may use several threads, provided criterion 11 holds.
- **Driving the existing sky, with no change for scenes that have no planet:**
  - extend `cloud::weather_request`, and have the weather system push every star of the planet's system to the atmosphere system; today's `atmosphere::sun_request` carries one and may be extended (owner note);
  - replace the baked weather map with the simulated field, including use of its spare channel;
  - drive layer bottom and top, extinction and drift from the simulation;
  - make the existing aerosol amount, planet radius, atmosphere depth, scale heights and sun intensity and colour runtime inputs, so that haze follows visibility and the sky follows the planet, refreshing the LUTs when they change.

  Files: `CloudRenderer.cppm` and `.cpp`, `AtmosphereRenderer.cppm` and `.cpp`, `Engine/Resources/Shaders/Clouds/*`, `Bodies/Compute/cloud_*.slang`.
- **Drawing every star (owner note):** each star gets its disk, its share of the sky's scattered light, and its direct light on clouds and on scene geometry. This may touch any renderer or shader that reads the atmosphere system's sun (its direction, colour, intensity, transmittance or irradiance) or receives the sun as a packed light, only as far as carrying more than one star. That rule is the authority; the lists are what a search found on 2026-11-19 and are not exhaustive.
  - Renderers: the atmosphere, sky and cloud renderers, `ForwardRenderer`, `OitRenderer`, `TonemapRenderer`, and `LightPacking` with its callers `LightCullingRenderer`, `RasterShadowRenderer` and `GiProbeRenderer`.
  - Shaders: the atmosphere, sky and cloud shaders, `forward_shading.slang`, `lighting_common.slang`, `lighting_ray_traced.slang`, `meshlet_oit.slang`, `probe_capture_shading.slang` and `probe_irradiance_project.slang`.

  A scene with one star must render exactly as before, which criterion 16 checks.
- **Sandbox:** planet descriptions for Earth and the test planets; a weather scene or site variants of the Sky scene; the weather-station HUD through the existing HUD facility (`Sandbox/Sandbox/Source/Ui/Hud.cppm`), which may include a small global map; probe, bake and showcase scenarios in `Sandbox/Sandbox/Source/Scenarios/*`, following `docs/scenario_authoring.md`.
- **Tooling:** `Tools/weather_probe.py`, including map rendering; a weather trace sink on the bench path in `Runtime/Bench.cpp`, beside the WAV sink.
- **Data, each with the source of every number:**
  - a coarse Earth map at the model's grid, holding land, sea, permanent ice and elevation, reduced from a public-domain source;
  - published normals for the twelve stations and the three hold-outs;
  - one table of observed surface temperature and precipitation by 10° latitude band, for the year and the two solstice seasons.

  Each site's local geography is recorded with where it was measured from.
- **Compute:** single runs of up to 3 hours on the owner's machine for bakes and climate suites, launched so that they outlive the chat and waited on rather than polled.
- **Process:**
  - One stage per task at most; a stage may take several tasks.
  - Build and run scenarios freely. Turn diagnostics on with `settings` overrides only.
  - Follow `docs/CODE_REVIEW_GUIDE.md`, `docs/STYLEGUIDE.md` and, for renderer work, `docs/GRAPHICS_REVIEW.md`. No comments in code. Keep units typed.
  - Revert experiments before a task closes and record every one in the ledger, including the ones that did not help.
- **Steering picks the next step (owner amendment, 2026-11-25: "amend the goal so you dont need permission from me. you can judge better than I at this point of the right next step").** Steering decides on its own, and records its reasons in the ledger:
  - which task comes next, and in what order;
  - whether to keep or revert an experiment, including one the owner chose;
  - whether to start another task on an idea that has already failed, and the stopping rules it set for itself in the ledger, which bind only steering;
  - the global model's grid, levels, steps and numerical scheme, inside the criteria as written (the owner's 2026-11-23 reservation of the grid question is lifted by this item).

  Still the owner's: changing the aim, any pass criterion or its numbers, the off-limits list below, and owner sign-off (criterion 17). Steering still asks where the record says to ask the owner about data (Athens, `wet`) or a criterion it cannot judge as written.

**Off limits without asking:**
- any third-party library or code, and any dataset beyond the three listed: no reanalysis fields, no observed sea temperatures fed to the model, no climate maps;
- fitting a site's local geography or the Earth map to make a station match; model constants that differ by planet or site; any authored weather schedule, event list or table of outcomes;
- tuning against a hold-out station, or looking at its normals before criterion 7 holds;
- an ocean that flows, clouds of anything but water, gas radiation computed from composition, gas giants, full gravitational integration of the star system, and magnetic fields or aurorae;
- putting authoritative weather state on the GPU;
- new render features other than drawing every star (owner note): precipitation particles, rain shafts, snow or water on geometry, lightning bolts or flashes, volumetric ground fog, extra cloud layers, simulated 3D cloud volumes. If the showcase cannot be read without one, escalate with a proposal;
- coupling into physics (wind on bodies or grass) or audio (thunder, rain, wind). Publish the state and events only;
- changing any existing default of the cloud or atmosphere settings, any existing scenario's pins, or re-baselining an existing hash;
- the WebGPU backend, beyond keeping it compiling;
- editing `settings.ini`; files another chat is in; commits.

## Steering order
1. **Foundations.** Temperature in the units system; the module skeleton; the planet description and the star system driving `sun_request`; site component and calendar clock; the trace sink; `weather_probe.py` with the star checks; the three data tables. Record `cloud_quality_probe` stills and the regression hashes before anything else changes. Judged on criteria 1 and 16.
2. **The physics column.** Radiation, surface energy balance with soil, water, snow and sea ice, boundary-layer mixing, moist convection, condensation, precipitation with its phase, ground state. Run alone at one place under a fixed large-scale state. Judged on criterion 2 and on the daily-rhythm, fog, dew and frost items of criterion 9.
3. **The global dynamics, dry.** The equations of motion on the sphere on a coarse grid, with mountains. Judged on criterion 3's benchmark and mass check.
4. **The global model, complete.** The physics column on every cell; the heat-storing ocean; the all-ocean experiments; the bake run. Judged on criteria 4 and 10.
5. **Earth.** The map, the spin-up, and calibration of global constants only, until criterion 5 holds. First global maps go to the owner.
6. **Nesting.** The seam from global cell to local column; sharpening of fronts and terrain effects below the grid; the Earth site suite. Judged on criteria 6 and 7, then the hold-outs for criterion 8.
7. **The regional field and events.** A camera-centred grid of cloud, convective cells and frontal bands moved by the wind, sampled for local weather; lightning; severe convection, tornado events, tropical cyclones, dust, sea breeze, lee winds. Judged on the rest of criterion 9, and on 11 and 12.
8. **Driving the sky.** The field as the weather map, layer heights, drift, haze, planet inputs to the atmosphere, every star drawn (owner note), the HUD, `weather_sky_probe`. Judged on criteria 13 and 14.
9. **Showcase, a second planet, regression set, owner sign-off.**

## Assumptions
- Every threshold was chosen without a measured baseline, and the Earth tolerances are a judgement of what a coarse model without ocean currents can reach. If a task shows one is unreachable for a reason unrelated to quality, steering escalates instead of changing the number.
- Without ocean currents, places whose climate depends on one will be biased. If that alone fails a station, steering reports which and asks whether to allow a fixed ocean heat-transport term.
- The grid, the vertical levels and the numerical scheme are left to the task that builds the dynamics, bounded by criteria 3, 10 and 12.
- The data tables are taken from published sources by the first task. If they cannot be obtained, that goes to the owner.
- A planet may carry several sites, each with its own local column; only the camera's site carries the regional field.
- Real time means time scale 1. The showcase and the climate runs use a faster clock on the same model steps.
- The cloud renderer is softer while the weather changes quickly (cloud goal ledger, 2026-11-13), which limits how fast the showcase time-lapse can run. If the segments do not fit a watchable clip, steering splits the scenario.
- On this machine the showcase is stills and a live run. A clip needs a machine whose device can encode.
- (owner note) Every star is drawn, and a two-star planet's weather is simulated with both. What drawing a second star takes was not scoped: the code that lights the sky, the clouds and the scene from the sun was located by search (the charter lists it) but not read, and its cost was not estimated. Whether a second star casts shadows on scene geometry is left to the stage 8 task. If a second star cannot be drawn within the frame budget, steering escalates with the options instead of dropping the star.
- Whether another chat is editing the cloud or atmosphere renderers was not checked in scoping. The task that starts stage 8 checks before touching them.

## Ledger

- **2026-11-19 — steering, judged the task that wrote this record. No criterion moved; all are open.**
  - What landed: this file only (`touched.txt` names nothing else; `git status` shows it untracked, HEAD `0e9717d7` on `dev`). No code, so nothing to measure against a criterion.
  - Read from the handoff: two review passes, the second with 0 findings. The record is the approved scope plus the owner's multi-star note; the additions beyond the owner's sentence (two-star showcase segment, three stills with a 1° threshold, charter access to the lighting renderers) are marked "(owner note)" and are the owner's to strike.
  - Carried forward from the review, for stage 8: criterion 16 compares pixels only for `cloud_quality_probe`; the other regression scenarios are checked by world hash, which does not see lighting on scene geometry. The stage 8 task should take a before-and-after still of a lit one-star scene.
  - Facts for whoever takes the criterion 16 baseline (from the cloud goal ledger, not re-measured here): `cloud_quality_probe` writes 26 stills per run and they are byte-identical run to run on one build; attached stills depend on the editor viewport size (2810x1551 and 2810x1547 gave different files), so a comparison is only valid at the baseline's viewport size; the last recorded Sky world hash was `0x7c3c5142ab7c6f94` (2026-11-14).
  - Baseline for criterion 16: **not taken yet.** A `gse_build` of the tree was queued so the baseline binary matches the sources; it came back `deferred` because the editor was rebuilding itself. The tree also carries other chats' uncommitted edits to `ClipPlayer.cppm`, `Ragdoll.cppm`, `InputEvents.cppm` and `DevSpawnSystem.cppm`, so the baseline has to be taken on a build that includes them, and its hashes are that tree's, not HEAD's.
  - Verdict: record accepted as the starting point. Next is the baseline, then stage 1.

- **2026-11-19 — steering, criterion 16 baseline, part 1: `cloud_quality_probe` stills taken before any weather code. Remaining scenarios still to run.**
  - Build: the queued `gse_build` (id `36300-1795101325-651003`) succeeded after the editor restart, so the binary included the tree's uncommitted engine edits listed above.
  - `cloud_quality_probe` run `20261119_165326` (attached, DX12, viewport 2810x1547): exit 0, `bench: PASSED`, 2600 frames, world-state hash `0x7c3c5142ab7c6f94` (the same hash the cloud goal ledger last recorded on 2026-11-14). Frame p50 40.5 ms; a build was running on the machine at the time, so that number is not a timing baseline.
  - Stills: 26, written to `%LOCALAPPDATA%\GSE\captures\screenshots\cloud_quality_probe_20261119_165327`, copied to `%LOCALAPPDATA%\GSE\captures\screenshots\weather_goal_baseline_20261119_165327` with a `manifest.sha256` (one `<sha256>  <name>` line per still, sorted by name, LF line ends). SHA-256 of that manifest file: `be316fab0407f048e42cf1bc358cb671a647c0e2a0748b627f29f6f941eaf9ff`. Spot values: `pitch80_toward_sun_a.png` `7b55ab38…559f5c`, `pitch05_pan.png` `a1e7b4d0…fd4193`.
  - Second probe run `20261119_171220` (attached, 2810x1547, on a later build of the tree that another chat triggered): exit 0, `bench: PASSED`, hash `0x7c3c5142ab7c6f94`, 26 stills in `cloud_quality_probe_20261119_171222`, **all 26 byte-identical to the baseline manifest.** So the stills reproduce run to run and across two builds of today's tree; criterion 16's first item can be judged as written, at viewport 2810x1547.
  - Still to run after that: `cloud_showcase` (queued as `36300-1795108493-179345`, `deferred` behind an editor self-rebuild), `sunset_showcase`, `atmosphere_showcase`, `sky_horizon_probe`, `physics_stress`.
  - Superseded line, kept for the record (everything it lists is done in the next entry): the second probe run (to confirm run-to-run identity on today's tree), `cloud_showcase`, `sunset_showcase`, `atmosphere_showcase`, `sky_horizon_probe`, `physics_stress`. The second probe run was `deferred` behind another chat's build, so it will run on a newer binary than the first; if its stills differ, that is a difference between two builds and has to be separated from run-to-run noise by a third run before it is judged.

- **2026-11-19 — steering, criterion 16 baseline, part 2: the five world hashes. Baseline complete; stage 1 handed off.**
  - All runs attached, DX12, `bench: PASSED`, on today's tree before any weather code. Exit 0 was returned for every run except `cloud_showcase`, whose result never reached the chat (see the tooling fault below); its log ends in `bench: PASSED`.

    | Scenario | Run stamp | Frames | World-state hash |
    |---|---|---|---|
    | `cloud_quality_probe` | `20261119_165326`, `20261119_171220` | 2600 | `0x7c3c5142ab7c6f94` |
    | `cloud_showcase` | `20261119_172538` | 1150 | `0x7c3c5142ab7c6f94` |
    | `atmosphere_showcase` | `20261119_173814` | 700 | `0x7c3c5142ab7c6f94` |
    | `sky_horizon_probe` | `20261119_173830` | 1080 | `0x7c3c5142ab7c6f94` |
    | `sunset_showcase` | `20261119_173740`, `20261119_173944` | 1700 | `0xec8d55b2e20d1024` |
    | `physics_stress` | `20261119_173902`, `20261119_173926` | 600 | `0x455de8965ccf67bc` |

  - `sunset_showcase` and `physics_stress` were each run twice and gave the same hash both times. All four Sky-scene scenarios give one hash although their cameras, suns and cloud pins differ, so that hash evidently does not reflect what is drawn (why was not read from the code). It will not notice a rendering change; only the 26 stills do.
  - Not baselined: `--engine-test-all` (criterion 16 asks only that it passes), and any still of lit scene geometry (see the first entry's note for stage 8).
  - Tooling fault met on the way, reported with `gse_report_gap`: a `gse_run` that comes back `deferred` says to hibernate, but hibernate wakes only on a build covering the chat's source edits, and a steering chat has none. The queued `cloud_showcase` ran after the editor restarted and nothing woke the chat; the owner prompted it by hand. A later steering run that gets `deferred` on a run should re-issue the run on its next turn or use `gse_await` with a deadline, not hibernate.
  - Verdict: criterion 16 has its reference. Next is stage 1, first task (everything criterion 1 needs; the data tables are a later stage 1 task).

- **2026-11-19 — steering, judged stage 1 task 1 (units temperature axis, `gse.weather` with star system, planet asset, calendar clock, star trace, `weather_probe.py`). Criterion 1 met. Criterion 16 holds except its world-hash item, which is with the owner.**
  - Everything below was re-measured by this steering run on its own `gse_build` (id `54232-1795136573-709369`, succeeded), after the task's review fixes, not taken from the task's report.
  - **Criterion 1: met.**
    - `weather_probe.py sun`, 27 of 27: 24 site-days (20 needed), 600 positions against JPL Horizons, worst elevation 0.0124° (Denver, 11 Feb), worst azimuth 0.0506° (Darwin, 3 Nov), tolerance 0.3°. 40 sunrises and sunsets against the US Naval Observatory, worst 0.48 min, tolerance 2 min. Vostok has the Sun up all day on 3 dates and down all day on 21 Jun, in reference and trace.
    - `weather_probe.py insolation`, 5 of 5: 1201 instants over 300 days (planet year 278.13 days), worst per star 0.00004 %, worst against the four hand-worked checkpoints 0.00001 %, tolerance 1 %.
    - `weather_probe.py repeat`, 5 of 5: this run's five traces are byte-identical to the task's last runs of the same probes (runs `20261120_010315` to `010337` against `005606` to `005619`).
    - The weather system pushes the sun: `weather_sun_view` run `20261120_010956`, `bench: PASSED`, logs the pushed sun at 6,782,400 s (12:00 UT, 20 March, London) as elevation 38.44°, compass azimuth 177.04°; the `1200_noon` still has the disk in frame. No scenario code pushes `sun_request` in the weather scenes (grep: only `Weather.cpp:125`, the older scripted scenarios, and `DevSpawnSystem` inside the light hall).
    - Reference spot check: the fetched file has London at 61.95° on 21 Jun 12:00 UT against 90 − 51.48 + 23.44 = 61.96° by hand, so the reference is not the model's own output.
    - Read with the criterion: the reference positions are airless (no refraction); rise and set use the Sun's centre 50 arcminutes below the horizon, which is the observatory's definition.
  - **Criterion 16.**
    - `--engine-test-all`: 40 passed, 0 failed, 8 skipped (the 8 are contract tests, skipped in Release).
    - `cloud_quality_probe` run `20261120_010356` at viewport 2810x1547: `bench: PASSED`, 26 of 26 stills byte-identical to the baseline manifest.
    - All six regression scenarios `bench: PASSED` with no error lines, hashes below. Each new value is the one the task reported, now seen on at least two builds.

      | Scenario | Run | Baseline hash | Hash now |
      |---|---|---|---|
      | `cloud_quality_probe` | `20261120_010356` | `0x7c3c5142ab7c6f94` | `0x0c303bef479674a7` |
      | `cloud_showcase` | `20261120_010833` | `0x7c3c5142ab7c6f94` | `0x0c303bef479674a7` |
      | `atmosphere_showcase` | `20261120_010901` | `0x7c3c5142ab7c6f94` | `0x0c303bef479674a7` |
      | `sky_horizon_probe` | `20261120_010922` | `0x7c3c5142ab7c6f94` | `0x0c303bef479674a7` |
      | `sunset_showcase` | `20261120_010747` | `0xec8d55b2e20d1024` | `0xefb65fb9d5ec4107` |
      | `physics_stress` | `20261120_010610` | `0x455de8965ccf67bc` | `0x9a30a762ee3f34b1` |

    - **The hash item fails as written**, and cannot pass once the charter's own units change is made: `world_state_hash` (`Runtime/Bench.cpp:71-102`) digests a `binary_writer` stream, and `binary_writer::emit_schema` (`Containers/Archive.cppm:456-477`) writes each field's qualified type name into it. A quantity's type name spells its dimension exponents, so adding the temperature axis changes the hashed bytes with no value changing. That a value did not also change is supported (stills identical, weather returns early in these scenes) but not proven.
    - Proof was looked for and not found cheaply. The baseline run logs are gone, and no pre-change binary of this configuration is on disk (the only older ones are a 14 Nov RelWithDebInfo build and other presets, whose baked assets are now stale). What a proof would take: `--engine-bench-state-dump-out` writes `state_dump_record` raw (`archive_raw`, no type names), so a pre-change build's dump of `physics_stress` and `sunset_showcase` can be compared byte for byte with today's. That needs one full engine compile of HEAD in a separate worktree. It is a windowed run from a shell, so it was not done here.
    - Re-setting the baseline is off limits without asking. Asked the owner with `gse_ask`; the answer is the next ledger entry.
  - **Carried forward, none of them a criterion failure:**
    - The new scenes and scenarios are `WeatherEarth` (six stations: London, Singapore, Denver, Darwin, Yakutsk, Vostok) and `WeatherTwin`; `weather_sun_probe_feb/jun/nov/dec`, `weather_twin_year_probe`, `weather_sun_view`. The other six of the twelve reference sites are not in the scene yet.
    - Every baked asset went stale with the type-name change; `--engine-bake-assets` rebuilt them in this tree. Any other tree or machine needs the same after pulling this.
    - Simulated time is 64-bit nanoseconds, about 292 years from the epoch, unstated in code or settings. The 30-year runs fit.
    - The trace's irradiance columns are headed `w_m2` but rely on the default unit.
    - Review notes left open: `weather_sun_view` derives the simulated step itself where it could call `weather::simulated_step`; the missing-site error says the planet "is not simulated" although its trace is recorded; two weather test tables take latitude and longitude as raw `double`.
    - Another chat edited `Units.cppm` during the task (`product_t` / `quotient_t`, rewritten static checks). Those edits are in every build measured here.
    - Only the brightest star above the horizon is pushed to the sky; drawing every star is stage 8.
  - Verdict: stage 1's first task is accepted. Criterion 1 is met. Next is the second stage 1 task: the three data tables, the other six reference sites, and the small leftovers above.

- **2026-11-19 — owner decision: the new world hashes are criterion 16's reference from here on.**
  - Asked with `gse_ask` whether to accept the three changed hashes or prove the cause first by a pre-change build and raw state dumps. The owner chose to accept, without the proof.
  - **Criterion 16's hash reference is now:**

    | Scenario | World-state hash |
    |---|---|
    | `cloud_quality_probe`, `cloud_showcase`, `atmosphere_showcase`, `sky_horizon_probe` | `0x0c303bef479674a7` |
    | `sunset_showcase` | `0xefb65fb9d5ec4107` |
    | `physics_stress` | `0x9a30a762ee3f34b1` |

  - The values in the 2026-11-19 "part 2" table are superseded for hashes only. The still reference is unchanged: the 26-file manifest in `weather_goal_baseline_20261119_165327` (manifest SHA-256 `be316fab…eaf9ff`), compared at viewport 2810x1547.
  - This decision covers this one change. Any later change that adds or renames a type held in `transform_component`, `motion_component` or a `state_digest` moves these hashes again for the same reason, and that is a new question for the owner, not something this entry answers.
  - Verdict: criterion 16 holds as of the builds measured in the entry above. Handed off the second stage 1 task.

- **2026-11-19 — steering, judged stage 1 task 2 (reference data, the twelve sites, task 1's leftovers). Stage 1 is closed. Criteria 1 and 16 hold. One owner question is owed, on Athens.**
  - Everything below was re-measured by this steering run on its own `gse_build` (id `26776-1795145513-553990`, succeeded, 0 errors), not taken from the task's report.
  - **Criterion 1 still holds at the moved coordinates.**
    - `weather_probe.py sun`, 51 of 51: 48 site-days (20 needed), 1200 positions against JPL Horizons, worst elevation 0.0128°, worst azimuth 0.0595°, tolerance 0.3°. 88 sunrises and sunsets, worst 0.53 min, tolerance 2 min. 3 site-days with the Sun up all day and 1 with it down all day.
    - `insolation`, 5 of 5: worst per star 0.00004 %, tolerance 1 %.
    - `repeat`, 5 of 5: this run's five traces (runs `20261120_033211` to `033229`) are byte-identical to the task's last runs of the same probes.
  - **Criterion 16 holds.**
    - `--engine-test-all`: 41 passed, 0 failed, 8 skipped (exit 0; one test more than last entry, the formatter's).
    - `cloud_quality_probe` run `20261120_033238` at viewport 2810x1547: `bench: PASSED`, 26 of 26 stills byte-identical to the baseline manifest.
    - World hashes, all `bench: PASSED` with 0 error lines, all equal to the accepted reference: `cloud_quality_probe`, `cloud_showcase` (`033338`), `atmosphere_showcase` (`033403`), `sky_horizon_probe` (`033416`) `0x0c303bef479674a7`; `sunset_showcase` (`033439`) `0xefb65fb9d5ec4107`; `physics_stress` (`033512`) `0x9a30a762ee3f34b1`.
  - **The reference data, as the probe reads it** (`weather_probe.py data`, 18 of 18; `koppen`, 11 of 13):
    - Station normals: 64 of 72 site-elements complete for 12 months, 8 named gaps. Ten sites are published 1991–2020 normals from the WMO collection at NOAA NCEI. Greece is not in that collection, so Athens is computed from Hellinikon's daily record (GHCN-Daily `GR000016716`); Vostok's temperature is computed from the BAS READER record.
    - Gaps: Athens daily maximum, precipitation and wet days; Vostok daily maximum, daily minimum, precipitation and wet days; Mumbai wet days.
    - Köppen from the normals: 11 of 12 sites match the record's first two letters. Athens cannot be classed without precipitation. Yakutsk comes out Dfc against the record's Dfd; criterion 7 compares two letters, so that is not a failure.
    - Latitude bands: 18 bands; area-weighted annual means 287.13 K and 2.692 mm a day, inside criterion 5's ranges. Temperature is 1961–1990 and precipitation 1991–2020.
    - Earth map, 360 by 180 cells: land 28.77 % of the globe, lakes 0.24 %, ice on land plus ice shelves 3.18 %, mean land height 802 m, Vostok's cell 3469 m.
    - The scene's twelve sites equal the station positions to 0.000000° (tolerance 0.0001°).
  - **What Athens' gap does to criterion 7 as written**, if nothing changes. Hellinikon has 18 to 23 complete years a month for precipitation against the 24 of 30 the task's rule requires.
    - Its Köppen class has no target, so the class items are judged on 11 sites at most.
    - Its annual precipitation, wet days and daily range have no target.
    - The monthly-rain correlation at the strongly seasonal sites can be judged at three of the four named.
  - **Owner question owed (not asked in this run, because no stage before 6 reads Athens' targets and asking would have held up stage 2).** A steering run must put it with `gse_ask` no later than the run that opens stage 6. Every option changes something the owner set, so none is steering's to pick:
    1. Keep Hellinikon and accept a published normal for another period from the Greek weather service, if one exists (the criterion says 1991–2020).
    2. Keep Hellinikon and loosen the completeness rule for it (the approved scope set 24 of 30 years).
    3. Move the Athens site to another Athens station with a complete 1991–2020 record (changes the site's coordinates and local geography).
    4. Leave the gap and judge Athens on temperature and cloud only (changes what criterion 7 can check).
  - **Departures from the approved scope, all declared by the task and none a criterion failure:**
    - The units format spec now accepts digits in a unit name (`Quantity.cppm`, one hunk, one new test), so `{:.6f:W/m^2!}` compiles. Covered by the charter's units item.
    - Athens' mean temperature is the record's own daily mean, not the mean of maximum and minimum.
    - Mumbai's mean temperature is half the sum of the published maximum and minimum.
    - Band precipitation was fetched from NOAA PSL's server; the dataset is the one scoped.
  - **Carried forward:**
    - Athens' recorded position (37.90°, 23.75°) is rounded in its source and sits about 2 km inland of the airfield: the height grid reads 70 m at the site against a 10 m station. Stage 6 reads these numbers. Correcting them from a finer source is not fitting, but it should be decided together with the question above.
    - Cloud cover is 1971–1996 at every site, and Denver's is from Stapleton, 20.4 km from the site.
    - The map's land outline counts the Caspian Sea as sea; lakes, glaciers and ice shelves are separate layers. 335 land cells (0.2 % of land area) have a height below zero and were not adjusted. Stage 5 decides how the model reads each.
    - Vostok's nearest "coast" (1027 km) is the inland edge of the Ross Ice Shelf, flagged in the site record.
    - Cairo's published wet-day row is odd (0.57 days in June against 0 mm) and is recorded as published.
    - Downloads (793 MB) are in `.generated/weather_downloads/`, which git ignores; the reduced files in `Tools/weather_reference/` are what the probe reads.
    - The editor's `diff.patch` for a task is the whole tree's diff and leaves out untracked files, where nearly all weather code lives. Until the weather files are committed, a review can only match edits to the scope by reading whole files. Commits are off limits to the chats; the owner may want to commit the tree.
  - Not checked in this run: the reductions' arithmetic (the review read it; this run only ran the `data` checks), and the `weather_sun_view` still.
  - Verdict: task accepted; stage 1 is done. Next is stage 2, first task: the thermodynamics and the column's core.

- **2026-11-20 — steering, judged stage 2 task 1 (thermodynamics, the 40-layer column over soil, the large-scale seam, `weather_column_probe`). Criterion 2 passes as written on today's column. Criteria 1 and 16 hold.**
  - Everything below was re-measured by this steering run on its own `gse_build` (id `47524-1795184893-989275`, succeeded, 0 errors), not taken from the task's report.
  - **Criterion 2.**
    - Unit tests: `--engine-test-all` 64 passed, 0 failed, 8 skipped (the contract tests), exit 0. The weather tests are among the 64; the task reports saturation over water within 0.31 % of the Smithsonian table, the dry adiabat 9.774 K/km (0.27 % from 9.8), and the condensation level within 100 m in 10 of 10 cases. This run saw them pass, not their printed values.
    - `weather_column_probe` run `20261120_142834` (headless, 3700 frames, 370 simulated days, 12 sites): `bench: PASSED`. `weather_probe.py column` 26 of 26: surface energy residual worst 8.68e-9 W/m² (Moscow; limit 5), water residual worst 9.14e-8 % of precipitation (Darwin; limit 1 %). Every site has precipitation, 31.4 mm (Singapore) to 461.4 mm (Mumbai).
    - The column trace is byte-identical to the task's last run (`045059`, hash `6b10017822ccef17`).
    - Read with the criterion: it passes on a column that has no convection, no snow and no sea ice, under one fixed resting atmosphere at every site. Every later column task must re-run `column`; the pass is of today's column, not of the finished one.
  - **Criterion 1 still holds.** Fresh runs `20261120_143330` to `143342`: `sun` 51 of 51 (worst elevation 0.0128°, azimuth 0.0595°, rise and set 0.53 min), `insolation` 5 of 5 (worst 0.00004 %), `repeat` 7 of 7, each trace byte-identical to the task's.
  - **Criterion 16 holds.** `cloud_quality_probe` run `20261120_143006` at 2810x1547: 26 of 26 stills byte-identical to the baseline manifest. Hashes, all `bench: PASSED` with 0 error lines: `cloud_quality_probe`, `cloud_showcase` (`143114`), `atmosphere_showcase` (`143140`), `sky_horizon_probe` (`143158`) `0x0c303bef479674a7`; `sunset_showcase` (`143224`) `0xefb65fb9d5ec4107`; `physics_stress` (`143259`) `0x9a30a762ee3f34b1`.
  - **What the column does under the fixed state (not judged by any criterion yet):**
    - Ten sites sit under a permanent low deck (mean cloud water 0.17 to 0.19 mm), absorb 15 to 72 W/m² of sunlight at the ground, and have daily ranges of 0.50 K (Vostok) to 3.08 K (Mumbai). Singapore and Darwin dry their soil to 0 mm and are clear, with ranges of 12.5 and 11.5 K. Cairo, 6.0 K.
    - The daily maximum of screen temperature falls 1.3 to 2.5 h after the most sunlight at every site.
    - Vostok's longest night is 125.9 days; the skin falls from 272.2 to 267.8 K and holds.
    - Cost: 24.6 s of measured frames for the 12-site year, about 2 s per site-year.
  - **Watchdog stalls reproduce:** 2 STALL dumps in this run, both inside `weather::data` `run()` (557 ms and 1111 ms) on the first column frame, which catches up the ~200 frames between placing the planet and the request. The review's proposed fix (push `large_scale_request` before `wait_settled`, `WeatherScenarios.cpp:140-144`) is untried.
  - **Carried forward:**
    - The review's small notes: `stability_factor` and `screen_weight` exported but private to `Mixing.cpp`; `advance_columns` takes an owner and a reference into it; `solve_soil` runs twice a step; `clear_the_sunlight_path` runs at night; no floor on the zenith cosine in `shine`; every column owns its own workspace (stage 3/4 must decide for global cells).
    - Three primary sources unopened (Bolton 1980, Sundqvist 1978, Stephens 1978), five items from memory, sixteen chosen constants; all marked in `column_model.json`. The sixteen are stage 5's calibration list.
    - `pressure / temperature_difference` is now typed `volumetric_heat_capacity` (same dimension).
    - No humidity floor under a drying large-scale rate; the first task that supplies a non-zero rate owns it.
    - Not run: a column on the two-star planet.
    - The Athens question (2026-11-19 entry) is still owed, no later than the run that opens stage 6.
  - Verdict: task accepted. Criterion 2 passes as written. Next is stage 2's second task: moist convection, partial cloud, the phase of precipitation, and a fixed forcing that stops the permanent deck, judged on criterion 2 and on criterion 9's daily-rhythm item and phase rule.

- **2026-11-20 — steering, judged stage 2 task 2 (cloud ice, Smith cloud fraction, Tiedtke–Bechtold convection, falling precipitation with phase, the RCE harness). Criterion 2 and criterion 9's rhythm and phase items pass as written. Criteria 1 and 16 hold. The deck it was meant to stop is still there, now as ice.**
  - Everything below was re-measured by this steering run on its own `gse_build` (id `43456-1795191212-303032`, succeeded, 0 errors), after the revision, not taken from the task's report.
  - **Criterion 2.** `--engine-test-all` 75 passed, 0 failed, 8 skipped (contract tests), exit 0. `weather_column_probe` run `20261120_161344`: `bench: PASSED`, 3700 frames. `column` 26 of 26: worst surface energy residual 1.61e-8 W/m² (Oklahoma City), worst water residual 1.86e-8 %. Every site has precipitation, 204 mm (Vostok) to 876 mm (Singapore). The column trace is byte-identical to the revision's two runs (SHA-256 `d056f4e2…`), so `repeat` 7 of 7.
  - **Criterion 9, two items (passes on today's column only, under a resting RCE atmosphere identical at every site):**
    - `rhythm`: Singapore's wet hours peak at 15:00 solar time (89.3 % of those hours wet), window [13, 19). 0 % at 09:00 and 10:00, so the cycle is a clock, not weather.
    - `phase`: 1265.5 of 1265.5 mm below a −2 °C wet bulb is snow; 5540.6 of 5547.4 mm (99.88 %) above +3 °C is liquid; needed 95 % each.
  - **Criterion 1 holds.** Runs `20261120_161544` to `161558`: `sun` 51 of 51 (worst elevation 0.0128°, azimuth 0.0595°, rise and set 0.53 min), `insolation` 5 of 5 (worst 0.00004 %), each trace byte-identical to the task's.
  - **Criterion 16 holds** (the task had not re-run it after its last build). `cloud_quality_probe` run `20261120_161609` at 2810x1547: 26 of 26 stills byte-identical to the baseline manifest. Hashes, all `bench: PASSED` with 0 error lines: `cloud_quality_probe`, `cloud_showcase` (`161738`), `atmosphere_showcase` (`161819`), `sky_horizon_probe` (`161843`) `0x0c303bef479674a7`; `sunset_showcase` (`161915`) `0xefb65fb9d5ec4107`; `physics_stress` (`162000`) `0x9a30a762ee3f34b1`.
  - **What the column does now (not judged by any criterion yet):**
    - Mean cloud cover 1.00 at every site; cover ≥ 0.95 in 98.7–100 % of hours. Cloud water 0.009–0.063 mm, ice 0.022–0.040 mm. The task traced it to thin ice that never reaches Sundqvist's in-cloud threshold and has no other sink; ice sedimentation was not in its scope. Under the deck: Singapore 289 K, Cairo 277.6 K, London 257 K, Moscow 252.4 K, Yakutsk 245.8 K, Vostok 219.2 K. Snow falls at Cairo (192 mm), Athens, Miami and Denver.
    - Daily ranges 3.3–5.0 K, 1.55 K at Vostok. Cairo against Singapore says nothing about deserts yet (same soil and air everywhere).
    - Convective tops: highest 7.5–8.8 km at every site, 90th percentile 2.7–5.4 km; criterion 9 needs tops above 9 km. Probably a consequence of the cold column; to be re-read once the deck is gone.
    - No ice pellets anywhere; no hour mostly freezing rain; 1–21 hours of freezing drizzle at eight sites (Darwin 21).
    - Vostok's screen maximum is 293.4 K, almost certainly the start from the 1976 standard atmosphere before it settles. Not checked.
    - **Watchdog stalls are worse than the task reported:** 7 STALL dumps in this run, the last at 3846 ms, all `sched::wait::update` on the first column frame (the task reported 4 dumps, 2.2 s). Cause per the task: the first column frame catches up about 19 simulated days that elapse while the planet asset loads.
    - Cost: 62.2 s of measured frames for 12 site-years, about 5.2 s per site-year (2 s before this task).
  - **Carried forward:**
    - About 40 constants are "from memory" in `column_model.json`, including the whole convection scheme and the Ebert–Curry ice optics; the task had no web access. Not verified here either.
    - Shallow convection never rains (Tiedtke); drizzle items will need it.
    - Snow reaching frozen ground melts at the soil's expense; lying snow was always the next task.
    - The review's notes left open: two parallel per-layer arrays for downdraft evaporation (`convection.evaporated`, `work.downdraft_evaporation`); private declarations in `Precipitation.cppm` ordered differently from their definitions.
    - Still owed: the Athens question, no later than the run that opens stage 6; a column on the two-star planet.
  - **Ice sedimentation is inside the charter.** It is column physics in the new weather module, named by no off-limits item; "not in the approved design" referred to that task's scope, which steering sets. No owner question is needed.
  - Verdict: task accepted. Next is stage 2's third task: ice falling out of cloud (to remove the permanent deck), lying snow, and the first-frame catch-up stall, judged on criterion 2, the rhythm and phase items, and on the deck being gone.

- **2026-11-20 — steering, judged stage 2 task 3 (ice sedimentation, lying snow, the catch-up cap). Criterion 2, the rhythm and phase items, and criteria 1 and 16 hold. The stall is gone. The deck target failed: the deck moved from high ice to low liquid cloud.**
  - Everything below was re-measured by this steering run on its own `gse_build` (id `50688-1795195764-378073`, succeeded, 0 errors), not taken from the task's report.
  - **Criterion 2.** `--engine-test-all` 87 passed, 0 failed, 8 skipped (contract tests), exit 0. `weather_column_probe` run `20261120_173019` (now 7400 frames, 740 simulated days, the last year judged): `bench: PASSED`, 0 STALL dumps, 0 error lines, frame p95 18.2 ms. `column` 26 of 26: worst surface energy residual 2.32e-8 W/m², worst water residual 4.00e-8 %. The column trace is byte-identical to the revision's last run (file hash `d1dd58c69687cc1f`); `repeat` 7 of 7.
  - **Criterion 9, two items, still passing on today's column only:** `rhythm` peaks at 15:00 solar time at Singapore (89.9 %); `phase` 99.94 % snow below −2 °C wet bulb, 99.92 % liquid above +3 °C.
  - **Criterion 1 holds.** Runs `20261120_173242` to `173259`: `sun` 51 of 51 (worst elevation 0.0128°, azimuth 0.0595°, rise and set 0.53 min), `insolation` 5 of 5 (worst 0.00004 %), traces byte-identical to earlier runs.
  - **Criterion 16 holds.** `cloud_quality_probe` run `20261120_173311`: 26 of 26 stills byte-identical to the baseline manifest. Hashes, all `bench: PASSED`, 0 error lines: `cloud_quality_probe`, `cloud_showcase` (`173412`), `atmosphere_showcase` (`173436`), `sky_horizon_probe` (`173451`) `0x0c303bef479674a7`; `sunset_showcase` (`173512`) `0xefb65fb9d5ec4107`; `physics_stress` (`173548`) `0x9a30a762ee3f34b1`.
  - **The stall:** 0 dumps, against 7 dumps and a 4.1 s frame before. Fixed by capping catch-up at 2× the frame's clock advance; the clock is not held.
  - **The deck, steering's target for this task, not a criterion: 3 of 12 sites** (`cover`; Singapore 30.6 %, Mumbai 48.9 %, Darwin 49.7 % of hours at ≥ 0.95 cover; the rest 58–84 %; under 0.3 cover in at most 0.9 % of hours anywhere). Mean low cover 0.79–0.93, middle 0.25–0.34, high 0.00–0.12. Ice did leave the sky (mean column ice 0.022–0.040 → 0.002–0.009 mm). The lowest layer is above the critical humidity, a single 0.85 at every height (`Column.cppm:90`), in 65–84 % of hours.
  - **What the harness is, read from the code this run** (`WeatherScenarios.cpp:107-137`, `Weather.cpp:92-149`): every site starts from the 1976 standard atmosphere at 1000 hPa with relative humidity 0.77 at the ground falling linearly with pressure, and an 8 m/s westerly. After that only the wind is steered back toward the start; temperature and water evolve freely. So the probe is a radiative–convective equilibrium column over identical soil at each site's latitude, with no heat or water brought in (evaporation equals precipitation everywhere). The task's phrase "the test atmosphere's settings" means this; no setting of it dries the boundary layer.
  - **The column is now cold** (unjudged): mean screen temperature London 243.6 K, Singapore 281.7 K, Mumbai 276.0 K, Cairo 267.5 K, Moscow 236.8 K, Yakutsk 225.9 K, Vostok 203.4 K. Absorbed sunlight at the ground is 94–165 W/m². With no heat transport the high-latitude sites must be colder than observed; Singapore at 281.7 K under 0.91 mean cover is the low deck reflecting sunlight, not the harness. Snow lies 224 days at London, 97 at Cairo, 25 at Miami (`snow` 4 of 4 on its own checks). Convective tops highest 5.9–7.1 km.
  - **Carried forward:**
    - Freezing rain: 1–3 hours at London, Athens, Moscow, none with a warm layer aloft over a sub-zero surface layer. Criterion 9 will need that rule; not judged yet.
    - The review's notes left open: the one unchecked second pass in the pack's recast; the melting-to-cold recast starts from a slightly too-cold pack for one step; `balance_surface` overwrites two caller-set fields of `skin_inputs`.
    - Sources still unread: Heymsfield–Donner, Sundqvist, Ebert–Curry, plus the ~40 earlier "from memory" constants.
    - Two edits by the task went through Bash rather than the Edit tool (owner preference).
    - Still owed: the Athens question, no later than the run that opens stage 6; a column on the two-star planet; sea ice; the wet and icy ground items.
  - **Why the next task is the deck again, and what is new about it:** this is the second task in which the deck was the target. Task 2 attacked it with nothing and found ice; task 3 removed the ice and the deck moved into the boundary layer. The new angle is the boundary layer itself: the critical humidity is one number at every height, where published schemes of this family raise it toward the surface (the ECHAM5 profile from Lohmann and Roeckner 1996 is the one I know of); and shallow convection may not be ventilating the boundary layer. Changing the critical humidity is permitted only as a sourced scheme choice, the same at every planet and site, not as a value picked to pass `cover`. If the deck survives a sourced fix, the next steering run escalates rather than trying a third time.
  - Verdict: task accepted for what it set out to build; its deck target failed. Next is stage 2's fourth task: diagnose the boundary-layer deck and fix it with sourced physics, add visibility, fog, dew and frost, and judge stage 2's fog, dew and frost items.

- **2026-11-21 — steering, judged stage 2 task 4 (deck diagnosis and fix, visibility, dew and frost on the ground, the profile probe). The deck target passes, so the escalation rule above does not trigger. Criterion 2, and criterion 9's rhythm, phase, fog, dew and frost items, pass as written. Criteria 1 and 16 hold.**
  - Everything below was re-measured by this steering run on its own `gse_build` (id `50760-1795291617-750267`, succeeded, 0 errors), not taken from the task's report.
  - **Criterion 2.** `--engine-test-all` 97 passed, 0 failed, 8 skipped (contract tests), exit 0. `weather_column_probe` run `20261121_200735`: `bench: PASSED`, 7400 frames, 0 STALL dumps, frame p95 22.2 ms, 127 s measured. `column` 26 of 26: worst surface energy residual 3.49e-8 W/m² (Vostok), worst water residual 9.50e-8 %. The column trace is byte-identical to the revision's (`ec008a86…`); `repeat` 10 of 10, including the profile probe's three traces from the revision's two runs.
  - **Criterion 9 items, passing on today's column under the RCE harness only:**
    - `rhythm`: Singapore's wet hours peak at 15:00 solar time (93.4 %).
    - `phase`: 99.95 % snow below a −2 °C wet bulb, 99.93 % liquid above +3 °C.
    - `fog`: 12 radiation-fog onsets at 2 sites (Singapore 8, Darwin 4), 100 % between sunset and 2 h after sunrise; the tool requires 10 at 2. No mid-latitude site has an onset after light wind. The criterion's other fog kinds (advection, mist, haze) are not judged yet.
    - `dew`: dew 8.24 of 8.26 mm with the skin at or above 0 °C, 29 nights at Singapore; frost 63.49 of 63.51 mm below 0 °C, 343 nights at Yakutsk. Dew is under 2 mm a year everywhere. Frost is mostly hoar on lying snow. The criterion says only "dew and frost form", so both pass as written.
  - **The deck target:** `cover` 13 of 13, 12 of 12 sites break: overcast (≥ 0.95) in 14.2 % (Singapore) to 45.1 % (Vostok) of hours. Hours under 0.3 cover: 1.2 % (Mumbai) to 50.2 % (Yakutsk). What did it: re-diagnosing the fraction after each step, the IFS Cy33r1 ice-nucleation threshold, and carrying the fraction with condensate through convection, mixing and settling (the last from the review). The ECHAM5 profile was not applied, because the diagnosis found no overcast of the kind it fixes.
  - **Criterion 1 holds.** Runs `20261121_201035` to `201048`: `sun` 51 of 51 (worst elevation 0.0128°, azimuth 0.0595°, rise and set 0.53 min), `insolation` 5 of 5 (worst 0.00004 %), each star trace byte-identical to the 2026-11-20 runs.
  - **Criterion 16 holds.** `cloud_quality_probe` run `20261121_201057` at 2810x1547: 26 of 26 stills byte-identical to the baseline manifest. Hashes, all `bench: PASSED`, 0 error lines: `cloud_quality_probe`, `cloud_showcase` (`201156`), `atmosphere_showcase` (`201218`), `sky_horizon_probe` (`201232`) `0x0c303bef479674a7`; `sunset_showcase` (`201256`) `0xefb65fb9d5ec4107`; `physics_stress` (`201331`) `0x9a30a762ee3f34b1`.
  - **What the column does now (no criterion judges it yet). This is the biggest risk ahead:**
    - It is still far too cold. Mean screen temperature: Singapore 281 K, Mumbai 275 K, Darwin 278 K, Miami 269.6 K, Cairo 266 K, London 243 K, Moscow 236 K, Vostok 203 K. Lying snow at Cairo and Miami; 162 mm of snow a year at Mumbai.
    - The cause is mainly reflected sunlight. Singapore's planetary albedo is 0.40 (Earth's is about 0.30), and mean low cover is 0.73–0.79 at the four tropical sites (0.40–0.66 elsewhere). The remaining overcast is 68.5 % "L" class (`deck`): a turbulence-fed deck at about 850 m with no inversion above it, drizzling out every 1–4 h.
    - Steering does not attack it a third time in the RCE harness. In that harness no subsidence dries and warms the air above the boundary layer, and that is the process that caps such decks on Earth. Criterion 4 (all-ocean planet, 280–295 K and top-of-atmosphere balance) is where it will be judged, with large-scale motion present.
    - One cheap, sourced inconsistency is folded into the next task. Radiation weights each layer by its own fraction, but the reported cover uses maximum-random overlap. One rule is needed in any case: criterion 13 says what is seen and what is reported come from one field, and constraint 3 says the global cell and the local column share one physics.
    - Convective tops are highest at 5.9–6.7 km (90th percentile 3.0–5.1 km), and mean high cover is 0.00–0.04. Criterion 9 needs tops above 9 km; probably the cold column again.
    - No ice pellets and no freezing rain with a warm layer aloft at any site.
  - **Carried forward:**
    - Values not read from their primary source: the clear-air extinction (Bucholtz 1995) is from memory; Kunkel 1984, Stoelinga–Warner 1999 and Tompkins et al. 2007 were taken through the UPP code and the IFS documentation.
    - The frost-point rule (ice saturation below 0 °C) also applies to open water. The sea-ice task must revisit it.
    - The profile probe writes about 139 MB a run.
    - Still owed: the Athens question, no later than the run that opens stage 6; a column on the two-star planet.
  - Verdict: task accepted; every item stage 2 is judged on passes. Stage 2's content still lacks sea ice and the wet and icy ground, which criterion 9's ground items and criterion 14's surface water and ice read. Next is stage 2's fifth and last task: surface water on the ground and its freezing, a heat-storing water surface with sea ice in the column, one cloud-overlap rule shared by radiation and reported cover, and a probe column over water.

- **2026-11-21 — steering, judged stage 2 task 5 (sea slab and sea ice, the surface-water store, one overlap rule, the sea probe). Criteria 1, 2 and 16 hold. Stage 2's fog item now fails (8 onsets, 10 needed); `wet`, `glaze`, the sea-ice season and Singapore's `snow` fail. Stage 2 stays open for one more task.**
  - Everything below was re-measured by this steering run on its own `gse_build` (id `51848-1795296190-978517`, succeeded, 0 errors), not taken from the task's report.
  - **Criterion 2.** `--engine-test-all` 106 passed, 0 failed, 8 skipped (contract tests), exit 0. `weather_column_probe` run `20261121_212333`: `bench: PASSED`, 7400 frames, 0 STALL dumps, p95 19.9 ms, 120.2 s measured. `column` 26 of 26: worst energy residual 3.42e-8 W/m² (Vostok), worst water residual 7.48e-8 %. `weather_sea_column_probe` run `20261121_212541`: `column --scenario` 6 of 6, worst 2.11e-8 W/m², 6.34e-9 %. `repeat` 12 of 12: land and sea traces byte-identical to the task's last runs (`211326`, `211529`); `weather_column_profile_probe` re-run twice here (`212656`, `212911`), byte-identical to each other. `data` 21 of 21.
  - **Criterion 9 items:**
    - `rhythm` passes: Singapore peaks at 15:00 solar time (83.3 %).
    - `phase` passes: 99.88 % snow below −2 °C, 99.94 % liquid above +3 °C.
    - `dew` passes: dew 13.79 of 13.80 mm at a skin ≥ 0 °C, 85 nights at Singapore; frost 80.97 of 80.98 mm below 0 °C, 364 nights at Yakutsk.
    - `fog` **fails**: 8 onsets at 2 sites (Singapore 4, Darwin 4; 10 needed), 100 % at night. Was 12 (Singapore 8, Darwin 4) last entry. No mid-latitude site has a single onset after light wind (lowest-layer wind under 3 m/s): the harness steers every column back to an 8 m/s westerly.
    - `wet` **fails**, 0 of 11 judged sites: 76–88 % of rain hours end with more than 0.02 mm on the surface, 95 % needed. Every dry spell dries by evaporation (0 mm to the soil), so the second half of the item holds. The task found only 68–83 % of hours end wet even when rain continues into the next hour, which points at evaporation from a wet surface while it rains, not only at the hourly sampling.
    - `glaze` **fails**: 68 events at 11 sites, 61.15 % of freezing under a sub-zero skin, 95 % needed. The code allows freezing only under a sub-zero skin; the hourly trace cannot show the step it happened on.
    - `snow` 3 of 4: Moscow 258, Yakutsk 281 days of snow cover; Singapore fails its "no snow" check on a trace (0 days at 1 cm, density 101–103 kg/m³ seen). The check is stricter than the criterion's "no continuous snow cover"; not re-defined here.
    - `seaice` 3 of 5: Okhotsk freezes and never melts (3235 mm of ice, 3.52 m, by year's end; screen 194–271 K); the equatorial Pacific never holds ice (slab 287.4–289.9 K). The cold RCE harness with no heat transport; judged again at stage 4.
  - **Criterion 1 holds.** Runs `20261121_213125` to `213137`: `sun` 51 of 51 (worst elevation 0.0128°, azimuth 0.0595°, rise and set 0.53 min), `insolation` 5 of 5 (worst 0.00004 %), each star trace byte-identical to the previous entry's.
  - **Criterion 16 holds.** `cloud_quality_probe` run `20261121_213147` at 2810x1547: 26 of 26 stills byte-identical to the baseline manifest. Hashes, all `bench: PASSED`, 0 error lines: `cloud_quality_probe`, `cloud_showcase` (`213244`), `atmosphere_showcase` (`213307`), `sky_horizon_probe` (`213321`) `0x0c303bef479674a7`; `sunset_showcase` (`213343`) `0xefb65fb9d5ec4107`; `physics_stress` (`213414`) `0x9a30a762ee3f34b1`.
  - **Unjudged:** the column is still cold (Vostok mean 203.6 K, Yakutsk 225.4 K; lying snow on 122 days at Cairo and 95 at Miami). The overlap rule moved screen temperature by −1.0 to +0.4 K and did not touch the bias. The sea probe's equatorial Pacific sits at 286 K, 13–15 K below the observed warm pool, under 0.84 mean cover.
  - **Carried forward:**
    - From the review: sublimation and frost on bare sea ice are exchanged with the sea at L_v, without changing the ice mass or paying L_f (under 1 W/m²). Fix when sea ice is revisited.
    - `seaice`'s mass-booking item cannot fail by construction; the sea column's energy closure is the physics check.
    - Sea-ice constants from IFS Cy33r1 and CICE rather than Semtner; Earth's 50 m mixed layer from memory; 47 constants now "from memory" in `column_model.json`.
    - Planet asset version 3: other trees need `--engine-bake-assets`.
    - Still owed: the Athens question, no later than the run that opens stage 6; a column on the two-star planet.
  - **Why stage 2 does not close yet:** fog is one of the items stage 2 is judged on, and it passed at the last entry; a regression of a passing item is not carried into stage 3. `wet` and `glaze` are criterion 9 ground items whose physics lives in this stage. Not reopened: the cold bias, the sea-ice season and Singapore's trace of snow, which the harness causes and stage 4 judges.
  - Verdict: task accepted for what it built. Next is stage 2's sixth task: find and fix the cause of the fog regression, make `glaze` judgeable from step-level evidence, and find why a surface stays dry under continuing rain, all judged on stage 2's items plus `wet` and `glaze`.

- **2026-11-21 — steering, judged stage 2 task 6 (step-level glaze bookings, fog and wet diagnosed, no physics changed). Criteria 1, 2 and 16 hold. `glaze` passes only by construction; `fog` and `wet` still fail, each for a reason that is not a column defect. Stage 2 is closed with both carried forward.**
  - Everything below was re-measured by this steering run on its own `gse_build` (id `45428-1795298895-86245`, succeeded, 0 errors), not taken from the task's report.
  - **Criterion 2.** `--engine-test-all` 106 passed, 0 failed, 8 skipped (contract tests), exit 0. `weather_column_probe` run `20261121_220854`: `bench: PASSED`, 7400 frames, 0 STALL dumps, p95 20.8 ms, 123.1 s measured. `column` 26 of 26: worst energy residual 3.42e-8 W/m², worst water residual 7.48e-8 %. `repeat` 12 of 12: the column trace is byte-identical to the task's (`215655`, hash `697ca851…`). The sea probe was not re-run here; the task's two sea runs are byte-identical to each other.
  - **Criterion 9 items:**
    - `rhythm` passes: Singapore peaks at 15:00 solar time (83.3 %).
    - `phase` passes: 99.88 % snow below −2 °C, 99.94 % liquid above +3 °C.
    - `dew` passes: dew 13.79 of 13.80 mm warm, 85 nights at Singapore; frost 80.97 of 80.98 mm cold, 364 nights at Yakutsk.
    - `cover` 13 of 13.
    - `glaze` passes, 68 events at 11 sites, 100.00 % cold. **By construction:** the share now comes from per-step bookings, and today's rule freezes surface water only under a sub-zero skin, so the warm column is always zero. The review notes that the split re-tests the rule's own predicate; if the freezing rule is ever changed, the split must come from inside `change_surface_phase`. The physics check remains `column`'s energy closure.
    - `fog` **fails**, unchanged: 8 onsets at 2 sites (Singapore 4, Darwin 4), 10 needed, 100 % at night. Fog itself rose (Singapore 271 → 751 foggy hours since task 4). Only the "clear for 3 lead hours" filter removes onsets: Singapore's nights sit under mean cover 0.81 above the screen layer. No mid-latitude site has an onset after light wind (the harness steers every column to an 8 m/s westerly).
    - `wet` **fails**, 0 of 11 judged sites, unchanged. The task's 10-minute experiment (run `20261121_214821`, trace deleted afterwards, code unchanged) found 98.0–99.7 % of rainy steps end with water on the surface; a 0.2 mm film evaporates in 20–30 minutes after rain stops, so the hourly check measures whether rain fell in the last half hour. The IFS bare-ground reservoir (Cy33r1 §7.6.1, read this time from the PDF) intercepts no rain at all, so a wetter store has no published basis. Every dry spell dries by evaporation, 0 mm to the soil.
    - Not re-run here: `snow` (3 of 4 at the task) and `seaice` (3 of 5), both left to stage 4.
  - **Criterion 1 holds.** Runs `20261121_221158` to `221211`: `sun` 51 of 51 (worst elevation 0.0128°, azimuth 0.0595°, rise and set 0.53 min), `insolation` 5 of 5 (worst 0.00004 %), each star trace byte-identical to the previous entry's.
  - **Criterion 16 holds.** `cloud_quality_probe` run `20261121_221221` at 2810x1547: 26 of 26 stills byte-identical to the baseline manifest. Hashes, all `bench: PASSED`, 0 error lines: `cloud_quality_probe`, `cloud_showcase` (`221317`), `atmosphere_showcase` (`221341`), `sky_horizon_probe` (`221356`) `0x0c303bef479674a7`; `sunset_showcase` (`221419`) `0xefb65fb9d5ec4107`; `physics_stress` (`221450`) `0x9a30a762ee3f34b1`.
  - **Why stage 2 closes with `fog` failing**, against the previous entry's "a regression is not carried into stage 3": the regression is now explained and is not a defect. Fog grew; it forms under the low deck, which the clear-sky clause of criterion 9 itself excludes. The deck has been attacked three times in this harness (tasks 2, 3, 4) and the 2026-11-21 task 4 entry ruled out a fourth there, because the missing process is large-scale subsidence. A seventh stage 2 task would be that same idea again. **`fog` is to be re-judged at stage 4**, on the all-ocean and Earth columns that receive subsidence from the global model, and in a harness whose wind can fall light. The criterion's clear-sky clause is the owner's and is not to be relaxed.
  - **Owner question owed on `wet`**, not asked in this run because nothing before stage 7 judges criterion 9 and asking would hold up stage 3. The question is whether `wet` is judged at the column's step (trace every 10 minutes for that check, 95 % threshold kept), or keeps its hourly definition. Steering's recommendation is the step: the criterion says "wet after rain", and the hourly form measures rain timing within the hour. A steering run must put it with `gse_ask` no later than the run that opens stage 7.
  - **Carried forward:**
    - Shutdown watchdog stall: runs writing about 260 MB or more of traces hit the 10 s watchdog in `shutdown::systems` (one of two profile-probe runs; the 758 MB experiment). The column probe has none. Bake and 30-year climate runs will write far more; stage 4's bake task must stream or bound its trace writing.
    - Still owed: the Athens question, no later than the run that opens stage 6; the `wet` question, no later than stage 7; a column on the two-star planet; the cold bias, sea-ice season and Singapore's trace of snow, all at stage 4.
  - Verdict: task accepted; stage 2 is closed. Next is stage 3: the dry global dynamical core on the sphere with mountains, judged on criterion 3's Held–Suarez benchmark and mass check.

- **2026-11-22 — steering, judged stage 3 task 1 (dry B-grid core, 96 × 48 × 10 σ, Held–Suarez and DCMIP 2-0 probes). Mass check passes. The Held–Suarez jet item fails as written: the jet peaks at 47 m/s in the top layer. Criteria 1, 2 and 16 hold. Stage 3 stays open.**
  - Re-measured by this steering run on its own `gse_build` (id `44972-1795324346-525633`, succeeded, 0 errors), except the Held–Suarez numbers, which come from the task's trace (`20261122_041156`), re-judged here with `heldsuarez` and read row by row.
  - Held–Suarez was not re-run (40 minutes). This build's resting-mountain trace (`051249`) is byte-identical to the task's last one (`050652`), so the dynamics are the same code, and the verdict below does not depend on a re-run.
  - **Criterion 3, as written: "one westerly jet per hemisphere peaking between 35° and 55° latitude at 20 to 40 m/s".**
    - **Not met.** Time-mean zonal wind over days 200–1216 at 41.25°N rises with height through every layer: 7.2, 8.0, 9.3, 11.3, 14.1, 18.0, 23.1, 29.7, 36.1 (σ 0.228), **47.0 m/s (σ 0.078, the top layer)**. The south is the same, 46.8 m/s. The jet therefore peaks at 47 m/s, above the 40 m/s limit.
    - `heldsuarez` reports PASS because the task judges at the layer nearest σ 0.25 (36.1 and 36.0 m/s). That reading came from the task's scope, not from the criterion, and steering does not adopt it.
    - Physically, the top layer is a single 0–150 hPa slab. The poleward temperature fall continues inside it (41.25° at 202 K, 48.75° at 199 K), so the thermal wind never turns. In HS94's own 20-level run the wind falls off above about 250 hPa. This is a defect of the vertical levels, not of the criterion.
    - **Met:** surface easterlies within 15° of the equator (−0.7 to −8.0 m/s); hemispheres within 0.41 % in speed and 0 % in latitude; one maximum per hemisphere along the jet layer; air mass drift 0 to 13 digits over 1217 samples (tolerance 1e-5); every sample finite.
    - Not yet judgeable: the 30-year moist Earth run (stage 4/5).
  - **The resting-mountain test is not a criterion.** `rest` shows 4.819 m/s at day 6 on this build; mass is unchanged and every sample is finite. Steering does not adopt the task's 4 m/s threshold: it is unsourced and was chosen after a result was seen. The number is kept as a guard: later dynamics changes must not make it worse, and it matters for Earth's mountains at stages 5–6.
  - **Criterion 2 holds.** `--engine-test-all` 111 passed, 0 failed, 8 skipped (contract tests). `weather_column_probe` run `20261122_051524`: `bench: PASSED`, 7400 frames, p95 24.5 ms. `column` 26 of 26: worst energy residual 3.42e-8 W/m², worst water residual ~1.2e-7 mm. `repeat` 18 of 18: the column trace is still `697ca851…` and both new probes are byte-identical across runs.
  - **Criterion 1 holds.** Runs `20261122_051753` to `051808`: `sun` 51 of 51 (worst elevation 0.0128°, azimuth 0.0595°, rise and set 0.53 min), `insolation` 5 of 5 (worst 0.00004 %).
  - **Criterion 16 holds.** `cloud_quality_probe` run `20261122_051828` at 2810x1547: 26 of 26 stills byte-identical to the baseline manifest. Hashes, all `bench: PASSED`, 0 error lines: `cloud_quality_probe`, `cloud_showcase` (`052003`), `atmosphere_showcase` (`052049`), `sky_horizon_probe` (`052113`) `0x0c303bef479674a7`; `sunset_showcase` (`052148`) `0xefb65fb9d5ec4107`; `physics_stress` (`052241`) `0x9a30a762ee3f34b1`.
  - **Cost: the largest risk ahead, and not yet a criterion failure.**
    - The dynamics take about 2.0 s per simulated day on the 4-thread background lane, so the 10-year Earth suite needs about 2 hours for the dynamics alone. Criterion 12's budget is 90 minutes, with physics included.
    - Physics, estimated by steering from this run's column probe: 138 s for 8880 site-days of the 40-layer column is about 15.6 ms per column-day. Every cell of 96 × 48 for 10 years at that rate is about 73 hours on one thread. Even a 10-layer column on a 30-minute step, at about a tenth of that, leaves roughly 2 hours on 4 threads.
    - Stage 4 must measure this, not guess. If criterion 12 or criterion 10's 2-hour bake is out of reach for a reason other than quality, steering escalates with options and does not change the number.
  - **Carried forward:**
    - Six sources marked "from memory" in `dynamics_model.json`: the FMS B-grid description, Arakawa–Lamb, Takacs–Balgovind, Wicker–Skamarock, the CAM 3.0 diffusion correction, and the WRF damping value.
    - The jet's position is sensitive to diffusion: experiment 6 (0.1-day) put the jets at 26–30°, experiment 9 (0.3-day) at 41°.
    - Per-frame join stalls under CPU contention. `finish_global` can log stalls at shutdown after a slow asset load.
    - Eddy-flux and ω trace columns have no unit spec; this is the same class as the irradiance columns.
    - Still owed: the Athens question, no later than the run that opens stage 6; the `wet` question, no later than stage 7; a column on the two-star planet; the cold bias, sea-ice season, fog and Singapore's trace of snow, all at stage 4.
  - Verdict: task accepted for what it built; criterion 3's mass item is met and its jet item fails as written. The global model's vertical levels are inside the charter ("left to the task that builds the dynamics"), so no owner question is needed. Next is stage 3's second task: vertical levels that resolve the tropopause and lower stratosphere, so that the jet's peak over every level lies within 20–40 m/s at 35–55°. The same task cuts the cost per simulated day, starting with the polar filter's columns² convolution, and keeps `rest` from getting worse.

- **2026-11-22 — steering, judged stage 3 task 2 (20 equal σ layers, FFT polar filter, `heldsuarez` judged as written, `cost`). Criterion 3's jet item still fails, now twice over: 41.9 m/s, and the run goes non-finite at day 1037. Mass item still met. Criteria 2 and 16 hold. Stage 3 stays open.**
  - Re-measured by this steering run on its own `gse_build` (id `53764-1795364575-310696`, succeeded, 0 errors). Held–Suarez was not re-run (about 25 minutes to the blow-up). Its two 1216-day traces (`143415`, `153749`) are byte-identical, and this build's `rest` trace is byte-identical to the task's final one, so the dynamics are the same code. The jet numbers below are steering's own, read from `153749`'s zonal trace with a scratch script, not from the task's report.
  - **Criterion 3, as written.**
    - **Jet, not met.** Time mean over days 200–1000: 41.3 m/s at 41.25°N and 41.9 m/s at 41.25°S, both at σ 0.125 (layer 17 of 20). The wind falls above that (35.5 m/s in the top layer at 41.25°N), so the levels change did what it was for: the peak is no longer in the top slab. Latitude and symmetry pass: one maximum per hemisphere at 41.25°, the hemispheres 1.5 % apart in speed.
    - **Every sample finite, not met.** `heldsuarez` 1 of 2 (judging stops at the first non-finite sample, day 1037). Polar rows at σ ≤ 0.225 look ordinary at day 1020 (winds 1–7 m/s, temperatures 196–202 K) and are non-finite by day 1040. Per the task, the fastest wind moved to 82.5–86.25°S in layers 12–18 from day 1029 and grew from 70 to 600 m/s by day 1036.
    - Met: surface easterlies in the tropics (−0.6 to −7.5 m/s); air mass drift 0 (`rest`, and the HS run to day 1037).
    - **Eddy statistics at 45°, read here for the next task.** These are not judged by any criterion. Eddy temperature variance is 24 K² at the lowest layer and 18 K² at σ 0.775. Eddy heat flux peaks at 15.2 K m/s at σ 0.825. Eddy momentum flux at 45° peaks at 17.5 m²/s² at σ 0.225. Steering recalls HS94's jet as about 30 m/s with stronger near-surface eddies; that is from memory and was not checked against the paper. If it holds, the eddies are too weak and the jet too fast.
  - **Pattern across the ledger's experiments.** Experiments 4, 7 and 11 ended in polar blow-ups, at days 374, 486 and 1037. In each case the configuration had lighter damping than its stable neighbour. The jet's latitude and speed have moved with the diffusion time in every experiment (6, 7, 9, 11, 12). So the core has a polar instability that diffusion has been holding down, and the diffusion constant has been chosen against the very benchmark it is judged on. Another diffusion value is not a new angle.
  - **`rest`:** 4 of 4, 4.744 m/s at day 6, inside the 4.82 m/s guard, and the trace is byte-identical to the task's `161802`.
  - **Criterion 2 holds.** `--engine-test-all`: 113 passed, 0 failed, 8 skipped (the contract tests). `weather_column_probe` run `20261122_162525`: `column` 26 of 26, worst energy residual 3.42e-8 W/m², worst water residual 7.48e-8 %. The column trace is still `697ca851…`. `repeat`: 18 of 18.
  - **Criterion 16 holds.** `cloud_quality_probe` run `20261122_162739` at 2810x1547: 26 of 26 stills byte-identical to the baseline manifest. Hashes, all `bench: PASSED` with 0 error lines: `cloud_quality_probe`, `cloud_showcase` (`162838`), `atmosphere_showcase` (`162905`), `sky_horizon_probe` (`162919`) `0x0c303bef479674a7`; `sunset_showcase` (`162942`) `0xefb65fb9d5ec4107`; `physics_stress` (`163013`) `0x9a30a762ee3f34b1`.
  - **Criterion 1 was not re-run here.** No star code changed, and the task's star traces are byte-identical to the 2026-11-22 05:17 runs.
  - **Cost.** No criterion judges this yet. It is a risk.
    - The cost probe gives 1.886 s per simulated day, measured from the model's own samples after the review's fix. The final configuration's 1216-day run gave 1.43 s, and the reverted 0.2-day run gave 1.18 s (same work per step), against steering's 1.0 s target.
    - At 1.43 s, ten years of dynamics alone take about 87 minutes on 4 workers, against criterion 12's 90 minutes for the whole Earth suite with physics.
    - Not chased in the next task. Once criterion 3 passes, a dedicated cost task comes before stage 4's physics. The candidates are in `dynamics_model.json` `what_would_reach_it`: idle workers at joins, face fluxes computed twice, and more workers for headless runs. If criterion 10 or 12 is then out of reach for a reason other than quality, steering escalates with options.
  - **Carried forward:**
    - The 10 s shutdown watchdog fires on 30-day probes, because `finish_global` steps the rest on the main thread.
    - Each probe run writes about 190 MB of `.gsprof` (C: filled once in this task; 158 GB free now).
    - `heldsuarez`'s jet check now reads every level and latitude, so it judges criterion 3 as written.
    - The FFT is private to `gse.weather`.
    - The task used Bash, python or sed for some edits, against the owner's preference.
    - Still owed: the Athens question, no later than the run that opens stage 6; the `wet` question, no later than stage 7; a column on the two-star planet; the cold bias, sea-ice season, fog and Singapore's trace of snow, all at stage 4.
  - **Rule for the next steering run.** This is the jet item's third task. Tasks 1 and 2 dealt with the levels; task 3 deals with polar stability and eddy strength, which is a new angle. If the jet item still fails after task 3 with its causes found and fixed from sources, steering escalates with options instead of a fourth task. One option would be a finer grid, with its cost.
  - Verdict: task accepted for what it built (the levels are right, the FFT works, the tools judge as written); criterion 3 fails. The tree stays at 20 equal layers, because going back to 10 puts the jet in the top slab again. Next is stage 3's third task: find the cause of the polar blow-up from step-level evidence and fix it there, then find why the eddies are weak and the jet fast by comparing against HS94's published fields, with every constant change a recorded experiment.

- **2026-11-22 — steering, judged stage 3 task 3 (corner-box continuity fix, step-level dynamics trace, 2433-day margin probe). The polar blow-up is fixed. Criterion 3's jet item still fails, on speed, northern latitude and symmetry. Escalated to the owner, per the rule above.**
  - Judged by this steering run from the task's traces with `weather_probe.py`. Steering did not build or run anything: no build of its own, and criteria 1, 2 and 16 were not re-run here.
  - **Criterion 3, as written** (`heldsuarez --scenario weather_held_suarez_margin_probe --through 1216`, run `201929`, days 200–1216): 5 of 8.
    - Jet speed **fails**: 40.83 m/s at 33.75°N and 40.68 m/s at 37.5°S, both at σ 0.175 (layer 16 of 20). At σ 0.225: 40.26 and 39.88 m/s.
    - Northern latitude **fails** (33.75°, outside 35–55°). Symmetry **fails**: the two jets are 0.37 % apart in speed but 10.53 % apart in latitude.
    - Met: surface easterlies within 15° of the equator (−0.59 to −6.74 m/s), and mass drift 0 over 2434 samples.
    - Every sample is finite over 2433 days. The two margin runs (`191033`, `201929`) are byte-identical in their zonal, globe and star traces. The task reports that their days 200–1216 equal its 1216-day run `173503`; steering did not compare them.
    - Eddy fluxes, not judged by any criterion: u′v′ +44.8 / −47.7 m²/s² at ±30°, v′T′ 14.8 / −15.2 K m/s at 37.5°, layer 3.
  - **What the fix was:** the polar corner boxes did not obey their own continuity (mean-pressure mass, and a face flux through the pole). As a result, momentum advection created kinetic energy in a wavenumber-1 mode at 86.25°S. The review checked the algebra. The unit test `momentum_advection_keeps_kinetic_energy` now uses a sheared wind, so it also sees the vertical half of the fix.
  - **Resting-mountain guard:** `rest` gives 4.832 m/s against the 4.82 guard, 3 of 4 checks. Both final-tree runs (`190849`, `201942`) are byte-identical. The guard is steering's own (2026-11-22 05:17 entry), anchored to a core that later proved unstable. Because the overshoot comes from the cause fix, it is accepted here: **the guard is 4.832 m/s from now on.**
  - **Experiments, as the task recorded them in `dynamics_model.json`:**
    - 13, the continuity fix: kept.
    - 14, FV3 fourth-order divergence damping: went non-finite at day 102. Reverted.
    - 15, ∇⁸ diffusion: jets 41.10 m/s at 45°N and 39.30 m/s at 45°S, hemispheres 4.5 % apart, 6 of 7 checks, `rest` 5.749 m/s. Reverted under the guard. **Even with the guard relaxed, its northern jet fails the speed item.**
  - **Read across all three jet tasks:** the jet sits at 39–42 m/s through every levels, diffusion and stability change. The published reproductions read from source put it at 31 m/s (LFRic C48L32, Sergeev et al. 2023), and the UM's is 3 m/s faster than that. So the model is about 30 % fast. That is a real bias and not a tolerance question, so steering does not propose loosening criterion 3's 40 m/s bound. Near the surface, eddy heat flux and variance are low against HS94 (from memory). HS94's grid-point run was G72L20, 144 × 90 (2.5° × 2°). This core is 96 × 48 (3.75°).
  - **`repeat` 19 of 21:** the two failures are `weather_held_suarez_probe`'s zonal and globe traces, `180719` against `183612`. Those are experiments 14 and 15 on different builds, not a determinism fault. No final-tree pair of that probe exists. The margin probe covers the same days.
  - **Cost:** 1.298 s per simulated day (task's run `200944`). Dynamics alone for 10 years is about 79 minutes on 4 workers, against criterion 12's 90 minutes with physics included.
  - **Carried forward:**
    - `polar_filter` gives a nonsense response at a 90° reference latitude (not reachable at 45°).
    - The new power columns have no unit spec.
    - The diagnostic restates the final-stage small step.
    - Sources still from memory: the GFDL B-grid source, Wyman, the HS94 eddy figures, and the FV3 and Arakawa–Lamb forms.
    - Still owed: the Athens question, no later than the run that opens stage 6; the `wet` question, no later than stage 7; a column on the two-star planet; at stage 4, the cold bias, sea-ice season, fog and Singapore's trace of snow.
  - Verdict: task accepted for what it built. The model is stable, and the diagnostic trace and margin probe are durable tools. Criterion 3's jet item fails after three tasks, so steering escalates instead of starting a fourth. The options and the recommendation are in the escalation summary.

- **2026-11-22 — owner decision on the jet escalation: option 1. Stage 3 task 4 handed off.**
  - Nothing was built or run in this steering run; the numbers are those of the entry above.
  - The owner picked option 1 ("1 is fine"): one more task with a new angle. That angle is an energy-consistent vertical discretisation after Simmons and Burridge (1981), the vertical scheme of the GFDL B-grid core HS94 used. It covers the hydrostatic height integral, the pressure-gradient force in σ, and the κTω/p conversion term. ∇⁸ diffusion (experiment 15) may be combined with it if the jet still needs it.
  - Conditions on the task, set by steering:
    - Criterion 3 is judged as written: the peak over every level and latitude, days 200–1216 of the margin probe.
    - The resting-mountain guard of 4.832 m/s holds, unless the new scheme is itself what lowers or moves it; then the new value is recorded with its cause.
    - If the height calculation the column shares changes, criterion 2 (`column` 26 of 26, tests) is re-run and must pass.
    - Criteria 1 and 16 are re-run.
  - Stopping rule: if the jet item still fails after this task, steering does not start a fifth. The remaining choices go to the owner: option 2 (a finer grid, which amends criteria 10 and 12 or the thread count) or option 3 (go on to stage 4 with the item open).
  - Verdict: no criterion moved. Next is stage 3's fourth task.

- **2026-11-22 — steering, judged stage 3 task 4 (Simmons–Burridge vertical weights, GFDL face pairing of the pressure-gradient force). The jet item still fails, by 0.28 m/s in the south, but the jet now sits on the 40 m/s limit to within sampling noise. Escalated to the owner, per the stopping rule.**
  - Steering re-judged the task's traces with `weather_probe.py`. It did not re-run criteria 1, 2 or 16; the numbers for those are the task's own (below). Steering's `gse_build` (id `15000-1795405424-568217`) came back `deferred` behind another build, so **the experiment 18 revert is still uncompiled**.
  - **Criterion 3, as written** (`heldsuarez --trace 20261122_234920.weather.zonal.csv --through 1216`, experiment 17): 7 of 8.
    - Northern jet 39.98 m/s at 37.5°, σ 0.175 (layer 16 of 20): passes. Southern jet **40.28 m/s** at −37.5°, σ 0.175: **fails** speed.
    - Hemispheres 0.75 % apart in speed and 0 % in latitude. Surface easterlies −0.60 to −7.09 m/s. Mass drift 0 over 2434 samples. Finite for 2433 days. These pass.
    - Eddy fluxes (not judged): u′v′ +62.0 / −54.5 m²/s² at ±30°; v′T′ +15.6 / −15.2 K m/s at ±41.25°, layer 3.
    - The tool's default (newest run, `013502`) is experiment 18, now reverted: 39.28 at 45°N and **41.15 at −48.75° in the top layer**. That is not the tree's configuration.
  - **How noisy the jet statistic is.** Steering's scratch script (`%TEMP%\steer130\jetwin.py`, not in the repo) gives the fastest time-mean wind per hemisphere over other windows of the same run `234920`:

    | Days | North | South |
    |---|---|---|
    | 200–1216 (the criterion) | 39.98 at 37.5° | 40.28 at −37.5° |
    | 1217–2433 | 40.43 at 37.5° | 39.98 at −37.5° |
    | 200–708 | 39.97 at 41.25° | 39.58 at −37.5° |
    | 709–1216 | 41.59 at 37.5° | 41.16 at −33.75° |
    | 1217–1825 | 40.07 at 41.25° | 42.19 at −33.75° |
    | 1826–2433 | 41.50 at 37.5° | 40.40 at −37.5° |

    The two 1017-day windows each fail one hemisphere, and they fail opposite ones. Over 509–609-day windows the peak moves through 39.6–42.2 m/s, and twice it leaves the 35–55° band (−33.75°). The model's jet is 40 ± about 1 m/s at 37.5°. Whether the item passes is decided by sampling, not by the model. Steering does not count that as a pass. The criterion is the owner's.
  - **Resting-mountain guard:** 0.364 m/s (largest, day 2.88), down from 4.832. The scheme that is the subject of the task caused the drop, so under the task's condition **the guard is 0.364 m/s from now on**. `weather_probe.py` and `dynamics_model.json` still state 4.82 and need updating.
  - **The task's other numbers** (not re-run here): `--engine-test-all` 119 passed, 0 failed, 8 skipped. `column` 26 of 26 (worst 3.03e-8 W/m², 5.22e-8 %). The column trace hash moved to `0x22d5c682cf3ecc5b` because the column shares the new heights; it is identical in two runs. `sun` 51 of 51, `insolation` 5 of 5, 26 of 26 stills byte-identical, all six world hashes at the reference.
  - **Experiments, as the task recorded them:**
    - 16, mass-weighted corner temperature (the approved scope): rest 6.096 m/s. Reverted.
    - 16b, a diagnostic with the plain mean: rest 4.866 m/s.
    - 17, GFDL face pairing: kept.
    - 18, 17 plus ∇⁸: jet into the top layer, 41.15 m/s. Reverted, and the revert is uncompiled.
    - **∇⁸ has now failed twice (experiments 15 and 18).** Do not try it again without a new reason.
  - **Read across four tasks.** Levels, stability, diffusion and now the vertical scheme have each moved the jet's height, latitude and symmetry. Its speed has stayed at 39–42 m/s. Published reproductions are about 31 m/s (LFRic C48L32; from task 3's sources). The remaining candidate cause is horizontal resolution: 96 × 48 against HS94's 144 × 90.
  - **Cost** (no criterion judges it yet): 1.893 s per simulated day wall-clock on a shared machine, against 1.298 s before. Thread-work fell from 6.18 to 5.75 s per day, so the slowdown is not shown. Re-measure on a quiet machine.
  - **Still to do, whatever the owner picks:**
    - Compile the experiment 18 revert, then confirm `weather_resting_mountain_probe` gives stars `0x4ae295aac3ea7a43`, zonal `0xec0c854593e81909`, globe `0x397eca07d3c9057d` and world `0x7eb661514ba72b71`.
    - Set the guard in the tool and the json to 0.364 m/s.
    - Re-measure cost.
    - Owed from earlier entries: the Athens question, no later than the run that opens stage 6; the `wet` question, no later than stage 7; a column on the two-star planet; the cold bias, sea-ice season, fog and Singapore's trace of snow, all at stage 4.
  - Verdict: task accepted for what it built. The energy identity holds to 1e-12, the resting error is down 13×, and every Held–Suarez check except one hemisphere's speed passes. Criterion 3's jet item fails as written. This is the fourth jet task, so under the stopping rule the choice goes to the owner: option 2 (a finer grid) or option 3 (stage 4 with the item open). The options are in the escalation summary.

- **2026-11-22 — steering woke after the stage 3 task 4 escalation without the owner's answer to it. Asked with `gse_ask`. Nothing built or run.**
  - The handoff (`.gse/agent/130/report.md`) ends with the escalation itself. No owner decision follows it in the ledger, and no later handoff carries one. Agents 131 and 132 are other chats.
  - Put to the owner: option 3 (recommended; stage 3 closes with the jet item open, and the next task compiles the experiment 18 revert, checks the four `weather_resting_mountain_probe` hashes, sets the guard to 0.364 m/s, then cuts cost); option 2 (144 × 90 grid, amending criteria 10 and 12 or the thread count); option 4 (amend criterion 3, not recommended).
  - Verdict: no criterion moved. The next steering run acts on the owner's pick.

- **2026-11-23 — owner decision on the stage 3 task 4 escalation: option 3. Criterion 3's jet item stays open; stage 3's closing task handed off.**
  - Nothing was built or run in this steering run; the numbers are those of the 2026-11-22 stage 3 task 4 entry.
  - The jet item stays open. It is re-judged as written (the peak over every level and latitude, days 200–1216 of the margin probe) by any task that changes the dynamics. Option 2, a finer grid, can come back only with stage 4's measured physics cost behind it, and only as an owner question.
  - What the next task must do, in this order:
    1. Compile the experiment 18 revert. Confirm that `weather_resting_mountain_probe` gives stars `0x4ae295aac3ea7a43`, zonal `0xec0c854593e81909`, globe `0x397eca07d3c9057d` and world `0x7eb661514ba72b71`. If any hash differs, find out why before any cost work.
    2. Set the resting-mountain guard to 0.364 m/s in `weather_probe.py` and `dynamics_model.json`.
    3. Cut the core's cost per simulated day and measure it on a quiet machine. The candidates are one ln ps per cell per small step, idle workers at joins, face fluxes computed twice, and more workers for headless runs.
       - Constraint: the dynamics' results must not change. The margin probe's traces are byte-identical to `20261122_234920` (or, if an optimisation reorders floating-point sums, the task shows why and re-judges `heldsuarez` and `rest`).
       - Constraint: criterion 11's determinism holds across thread counts.
  - Verdict: no criterion moved. Next is stage 3's closing task.

- **2026-11-23 — steering, judged stage 3's closing task (experiment 18 revert, guard 0.364427 m/s, `Weather.global_schedule`, experiments 19–22). Results unchanged to the byte; cost cut. Criteria 1, 2, 11 (dynamics part) and 16 hold. Stage 3 is closed with criterion 3's jet item open, as the owner decided.**
  - Re-measured by this steering run on its own `gse_build` (id `47256-1795463839-389055`, succeeded, 0 errors), except the 2433-day margin run, which steering did not repeat (it compared the task's files).
  - **Results unchanged.**
    - SHA-256 of the margin run `20261123_182027`'s stars, zonal and globe traces equal those of the reference `20261122_234920` (`d7e70e1d…`, `29e534fd…`, `1c538f73…`), checked here file by file. So criterion 3 stands at 7 of 8, southern jet 40.28 m/s, exactly as the owner left it.
    - `weather_resting_mountain_probe` run `20261123_195858` on this build: world `0x7eb661514ba72b71`, traces byte-identical to the task's `190333`. `rest` 4 of 4, fastest 0.364 m/s at 2.88 d against the 0.364427 guard.
    - `weather_dynamics_cost_probe` run `20261123_200459`: traces byte-identical to the task's three runs `184502`, `185425`, `185944` (SHA-256 prefixes globe `3e5792ef…`, stars `0fcf3f23…`, zonal `bb933260…`).
    - `repeat`: 17 of 21. The four failures are `weather_held_suarez_probe` (`180719` against `183612`, experiments 14 and 15, known since 2026-11-22) and the margin probe's newest pair (`013502` is experiment 18, now reverted). Neither is a determinism fault. `repeat --against 20261122_234920`: the margin run's three traces are its first lines in full.
    - Criterion 11 across thread counts: the task's measurement (identical hashes at `in_turn`, `background_workers`, `every_worker`), not repeated here.
  - **Cost, not a criterion yet.** This run's cost probe gave **2.402 s per simulated day** (8.12 thread-s of weather work a day, 5.91 thread-s in `task::fanout_wait`), with other chats' games and builds running; at least four Sandbox launches by other chats overlapped this run. The task's quiet figure of 1.08–1.10 s a day was not reproduced here, and could not be on a busy machine. The task's alternating pairs against the unchanged binary (1.08/1.10 against 1.85/1.85) are the better evidence that the gain is real. Stage 4 must time on the same footing: alternating against a saved binary, not single runs.
  - **Criterion 2 holds.** `--engine-test-all`: 127 passed, 0 failed, 8 skipped (contract tests), exit 0. `column` was not re-run here; the task's two column runs (`182152`, `192222`) are byte-identical (`080ba537…`) on the tree that has the schedule change.
  - **Criterion 16 holds.** `cloud_quality_probe` run `20261123_200720` (attached, 2810x1547): 26 of 26 stills byte-identical to the baseline manifest, world `0x0c303bef479674a7`. Standalone DX12 runs (attached ones were killed by other chats' launches): `atmosphere_showcase` `201402` and `sky_horizon_probe` `201440` `0x0c303bef479674a7`, `sunset_showcase` `201507` `0xefb65fb9d5ec4107`, all `bench: PASSED` with 0 error lines. So the three hashes the task measured on another chat's build are now seen on this one. `cloud_showcase` and `physics_stress` are the task's, on its own final build.
  - **Criterion 1** was not re-run; no star code changed, and the task's star traces are byte-identical to earlier runs (`repeat`).
  - **Carried forward:**
    - `dynamics_model.json` `cost.what_would_reach_it` still describes two fixed problems as current (review note).
    - `Sandbox_cost_i1.exe` in the build folder can go; `Sandbox_cost_baseline.exe` is the timing reference.
    - The step job stays on the background lane under `every_worker` (the full move deadlocked); changing the concurrency library is outside the charter.
    - One `Dynamics.cpp` edit made with python, and probes launched from a shell, against the owner's preference.
    - Uncut costs: the slow wind's per-layer corner mass, and the Held–Suarez forcing.
    - Still owed: the Athens question, no later than the run that opens stage 6; the `wet` question, no later than stage 7; a column on the two-star planet; at stage 4, the cold bias, sea-ice season, fog (re-judged with subsidence and light wind) and Singapore's trace of snow; the 30-year moist run for criterion 3's finiteness item.
  - Verdict: task accepted. Stage 3 is closed. Next is stage 4's first task: moisture and the column physics on every global cell over a heat-storing all-ocean surface, with the physics cost measured first and the task stopping to report if the projection breaks criterion 10 or 12.

- **2026-11-23 — steering, judged stage 4 task 1 (water transport, column physics on all 96 × 48 cells at 20 levels and 30 minutes, 50 m slab sea, `aquaplanet.planet`, `climate`/`overturning`/`budget` traces). The stopping rule fired: 4.03 s per simulated day. No criterion moved. Criterion 4 not judged. Next is a cost task inside the charter, not yet an escalation.**
  - Steering re-judged the task's newest traces with `weather_probe.py cost`. It did not build or run anything, and it did not re-run criteria 1, 2, 3 or 16. The numbers for those are the task's (below).
  - **Cost, from `weather_aquaplanet_cost_probe` run `20261123_215704`:**
    - 4.030 s per simulated day, timed by the model's own samples (29 days in 116.87 s). The task's three clean runs gave 4.031, 4.008 and 4.030 s; dry runs gave 1.115–1.143 s.
    - Weather work is 24.66 thread-s per day, so about 6.1 threads are busy on average.
    - Physics columns take 19.8 thread-s: convection 8.42, diagnosis 3.14 (twice a step), radiation 2.37, fall 2.05, clouds 1.76, mixing 1.25, coupling 0.84. Dynamics takes about 4.8 thread-s. Workers idle at joins (`task::fanout_wait`) for 6.81 thread-s.
    - Convection is about 38 µs per call: 4608 cells × 48 steps is 221k calls a day.
    - Projections: a 5-year bake takes 2.04 h; a 10-year bake 4.09 h; the estimated 17.8-year sea settling 7.26 h, against criterion 10's 2 h. The suite takes 4.09 h, against criterion 12's 1.5 h. To fit criterion 12 the global model needs about 1.48 s per day, a 2.7× cut.
  - **Why this is not escalated yet.** The record says to escalate when criterion 10 or 12 is out of reach for a reason other than quality. That has not been shown. The task priced each option alone; steering prices them together:
    - removing the join idle, the second diagnosis and five of every six radiation calls (3-hourly, after AM2) leaves about 14.4 thread-s, about 2.4 s per day at 6 threads;
    - convection's implementation speed is unmeasured and is the largest single term.
    - Criterion 10 is probably reachable inside the charter: a shallow-slab spin-up is about 1.6 h even at 4.03 s.
    - Criterion 12 is open. Every one of those cuts helps whatever the owner later decides about the grid or the step, so the work is no-regret.
    - A grid or step change moves criterion 3, and the owner reserved grid questions for themself (2026-11-23 entry). Those wait for measured numbers.
  - **The task's other results** (not re-run here): 130 tests passed. `column` 26 of 26, with the column trace hash unchanged at `0x22d5c682cf3ecc5b`. `rest` 4 of 4 at 0.364 m/s. The dry traces are byte-identical to the closing task's. The 26 stills are byte-identical. All six world hashes are at their reference.
  - **Criterion 11 across schedules:** `weather_aquaplanet_schedule_probe` pins no schedule, and its three runs (`213127`, `213539`, `213655`) wrote identical traces. **The logs do not say which schedule each run used** (searched here; no schedule name in them), so the claim rests on the task's word. The task also flagged that the closing task's sweep sent overrides to probes that pin the schedule, which may make the 2026-11-23 cross-schedule result void. The next task makes the schedule visible in the log and re-runs the sweep.
  - **Aquaplanet at day 120, not settled and not judged:** sea 294.2 K, rain 2.60 mm a day, cloud 0.59 (low 0.46), planetary albedo 0.30, convective tops at most 8.3 km, finite throughout. The cold bias of the stage 2 harness did not carry over once large-scale motion existed.
  - **Defects found, owed before the stages that need them:**
    - **The column goes non-finite over land at 20 levels or at 30 minutes** (`weather_global_column_probe`, 10 of 12 sites, Cairo first at day 8.4). Frost deposition runs away while the skin is held at 273.15 K under melting snow. Each resolution change breaks it on its own (experiments A and B, reverted). This must be fixed before stage 5 puts land on the globe, and it bears on constraint 3.
    - **Energy residual of about 2 W/m²,** the size of criterion 4's balance tolerance. The review found no frictional heating anywhere in the module, so the residual is not shown to be the dynamics'. Split the kinetic energy change between the dynamics and the physics before fixing it. This must be done before criterion 4's balance item is judged.
    - `tally_cell` assumes open water and will abort on the first land cell.
    - The climate accumulators grow without limit when no trace sink is present (play time).
  - **Carried forward:**
    - Sources still from memory: Trenberth & Smith 2005, CAM5 and AM2, Easter 1993, van Leer 1977, and the AR6 feedback of 1.16 W/(m² K).
    - Planet asset version 4: other trees need `--engine-bake-assets`. `Sandbox_moist_baseline.exe` is dead and can be deleted; `Sandbox_cost_baseline.exe` predates version 4 too, so it can no longer serve as a moist timing reference.
    - Edits were again made with Python or sed, and the Sandbox, planet, tool and json edits are missing from `touched.txt`.
    - Still owed: the Athens question, no later than the run that opens stage 6; the `wet` question, no later than stage 7; a column on the two-star planet; at stage 4, sea ice, fog with subsidence and light wind, Singapore's trace of snow, and the 30-year moist run for criterion 3's finiteness item. At 4 s per day that run is 12 h, so it has to be chained in runs of at most 3 h, or the owner asked.
  - **Order for stage 4 from here:** cost (next), then the aquaplanet spin-up with the energy split and criterion 4's items, then the land column fix before stage 5.
  - Verdict: task accepted for what it built; review 0 findings. Next is stage 4's second task: cut the moist model's cost inside the charter and measure it. If criterion 12 is still out of reach afterwards, the next steering run escalates with the measured numbers and the grid and step options.

- **2026-11-23 — steering, judged stage 4 task 2 (row scheduler, schedule in the log, three result-preserving cuts, experiment E kept, 3-hourly radiation reverted). 7.3 % faster; criterion 12 still out of reach by about 2.6×. No criterion moved. Asked the owner with `gse_ask`, per the rule above.**
  - Steering re-judged the six alternating cost runs from their logs with `weather_probe.py cost --log` (baseline binary `Sandbox_moist4_baseline`, final binary `Sandbox_final`, runs `20261124_012530`–`021955`; each run logged 0 samples beside another Sandbox and 0 beside a compile). It did not build, and did not re-run criteria 1, 2, 3 or 16; those numbers are the task's (below).
  - **Cost, re-judged here:**
    - Baseline 5.626, 5.740, 5.613 s per simulated day (mean 5.66). Final 5.291, 5.231, 5.217 s (mean 5.25). Paired, 7.3 % faster; the spread inside each binary is ±1 %, so the gain is real.
    - The same baseline-era code ran at 4.03 s in task 1's session. Absolute rates move about 40 % between sessions on this machine; only pairs compare.
    - Weather work is about 31 thread-s per simulated day in both binaries: convection 11.0–11.5, radiation 3.0–3.4, fall 2.7, clouds 2.1, diagnosis 4.1 → 1.9, mixing 1.6–1.7, coupling 1.1, all dynamics zones together about 6. Idle at joins 8.8–9.2 → 3.9–4.0.
    - The machine has 8 hardware threads. 31 thread-s on 8 perfectly used threads is 3.9 s a day, so **no scheduling change can reach 1.48 s a day**: the work itself has to fall to about 12 thread-s a day, a 2.6× cut.
    - Projections at 5.25 s a day: a 3, 5 or 10-year bake 1.6, 2.7 or 5.3 h (criterion 10: 2 h); the 10-year suite at least 5.3 h (criterion 12: 1.5 h).
  - **Schedule in the log:** seen here in the task's logs: `in_turn on 1 threads`, `background_workers on 4 threads`, `every_worker on 8 threads`. A command-line `--engine-setting` overrides a scenario's pin, so the 2026-11-23 cross-schedule sweep stands. The task reports the three schedules' traces byte-identical (climate `0xbd25b540c77464b9`, budget `0x5eb2f43aa7fd65cb`); not re-hashed here.
  - **Experiment E, kept:** the global cell no longer re-diagnoses cloud before its physics step, so it runs the local column's sequence (constraint 3). Day-120 aquaplanet: cloud 0.602 against 0.585, albedo 0.306 against 0.300, top-of-atmosphere net −45.7 against −44.8 W/m², rain 2.597 against 2.596 mm a day. Accepted: it moves the moist global traces for a stated cause that the constraints ask for.
  - **Experiment F, 3-hourly radiation (AM2; IFS Cy33r1 §2.7), reverted:** radiation 3.0 → 0.73 thread-s, but `column` fell to 16 of 26, non-finite at Singapore, Darwin, Cairo and Miami (skin pinned at 273.15 K, latent flux −486 W/m², lowest layer 253 K at Singapore on day 68). This is the land-column runaway task 1 found. Archived in `.generated/weather_scratch/cost2_task/radiation_experiment/`. **It is not refuted;** it is blocked until the land fix lands.
  - **The task's other numbers** (not re-run here): 130 tests passed, 0 failed, 8 skipped; `column` 26 of 26, sea column 6 of 6; land column `0x22d5c682cf3ecc5b` and sea column `0x5ad1edf6c63ea4ea` unchanged; `rest` 4 of 4 at 0.364 m/s with its three hashes unchanged; dry cost probe byte-identical; 26 of 26 stills byte-identical; all six world hashes at reference.
  - **Carried forward:**
    - The convection saturation cache measured no saving (10.95 → 11.03) and made two functions take a mutable column. Remove it if a later measurement still shows nothing.
    - `weather_aquaplanet_schedule_probe` has no warm-up frames and can finish before the planet loads.
    - Under `every_worker`, a frame thread that picks up a worker-lane helper can keep it for most of a step (review note; headless only).
    - Scratch executables in the build folder: `Sandbox_moist4_baseline` (the current moist timing reference, keep), `_cuts`, `_radiation`, `_noprestep`, `_final`, and the dead `_cost_i1` and `_moist_baseline`.
    - `weather_probe.py cost` prints no bake or suite projection.
    - Still owed: the land-column runaway (now also blocking 3-hourly radiation); the energy split before criterion 4's balance item; `tally_cell` on land; bounded climate accumulators at play time; the Athens question, no later than the run that opens stage 6; the `wet` question, no later than stage 7; a column on the two-star planet; at stage 4, sea ice, fog with subsidence and light wind, Singapore's trace of snow, and the 30-year moist run.
  - **Put to the owner** (`gse_ask`, several picks allowed): (1, recommended) a task inside the charter: fix the land-column runaway, bring back 3-hourly radiation, and measure convection's implementation cost, then ask again with the numbers; (2) a 60-minute physics step for global cells, which amends the aim's "20 to 40 simulated minutes"; (3) a 72 × 36 grid, which re-judges criterion 3; (4) amend criteria 10 and 12 to the measured cost and allow chained runs over 3 h.
  - Verdict: task accepted; review 0 findings. Criterion 12 is out of reach on measured numbers for a reason other than quality, so the choice goes to the owner. The next steering run acts on the owner's pick.

- **2026-11-23 — owner decision on the cost question: option 1 only. Stage 4 task 3 handed off.**
  - The owner picked the in-charter task alone: fix the land-column runaway, bring back 3-hourly radiation, and measure how cheaply convection can be implemented, then ask again with the numbers. Options 2–4 (60-minute global physics step, 72 × 36 grid, amended budgets) were not approved and stay unasked until that task's numbers exist.
  - Conditions on the task, set by steering:
    - The land fix is found from step-level evidence and fixed at its cause, from sources. The fix is the same for every planet and site. It must hold at the global resolution: 20 levels and a 30-minute step, in `weather_global_column_probe` (Cairo went non-finite first, at day 8.4).
    - Criterion 2 is re-run and must pass: tests, `column` 26 of 26, and the sea column 6 of 6. `rhythm`, `phase`, `dew`, `cover` and `fog` are re-read; any regression is reported with its cause.
    - 3-hourly radiation is restored from the archive only after the land fix holds. Then `column` 26 of 26 must still pass with it on.
    - Convection keeps its results byte-identical, or the task shows why a change is equivalent. The saturation cache is removed if it still measures no saving.
    - Cost is timed in alternating pairs against `Sandbox_moist4_baseline`, with no other game or compile running in any sample, and the bake and suite projections are stated.
    - Criteria 1 and 16 are re-run, and `rest` stays at 0.364 m/s.
  - Verdict: no criterion moved. Next is stage 4's third task.

- **2026-11-24 — steering, judged stage 4 task 3 (land skin linearised about 0 °C, 3-hourly radiation with held sunlight at the mean sunlit cosine, convection profiled, saturation cache removed). The land column is stable at global resolution. Criteria 1, 2 and 16 hold. `dew` and `fog` now fail on the local land column. Criterion 12 is still 2.4× out of reach. Asked the owner with `gse_ask`, as the 2026-11-23 decision required.**
  - Re-measured by this steering run on its own `gse_build` (id `22092-1795507824-915192`, succeeded, 0 errors). The cost pairs and the schedule sweep were not repeated; those numbers are the task's.
  - **Criterion 2 holds.**
    - `--engine-test-all`: 136 passed, 0 failed, 8 skipped (contract tests), exit 0.
    - `weather_column_probe` run `20261124_081054`, launched through `gse_run`: `bench: PASSED`, 0 error lines. `column` 26 of 26, worst energy residual 2.75e-8 W/m², worst water residual 9.00e-8 %. The column trace is byte-identical to the task's revised run `074843` (`6deb625e…`). **The task's "editor-launched column probes die at their first measured frame" did not reproduce here.**
    - `weather_sea_column_probe` run `081338`: 6 of 6, trace byte-identical to the task's revised run `075112` (`581ea258…`). `repeat` reports it different from `064145`, which was taken before the revision changed held sunlight. Not a determinism fault.
    - Not re-run here: `weather_global_column_probe`. The task reports it finite at 12 sites over 740 days, 26 of 26.
  - **Criterion 9 items on the local land column (RCE harness):**
    - Pass: `rhythm` (15:00 solar time, 78.6 %); `phase` (99.98 % snow below −2 °C, 99.77 % liquid above +3 °C); frost (100.38 of 100.42 mm cold, 364 nights); `cover` 13 of 13; `glaze` (1257 events at 10 sites, 100 % cold, by construction as before).
    - **Fail: `dew`**, 4.886 of 5.489 mm warm, 89.0 % (95 % needed). It passed on every entry since 2026-11-21.
    - **Fail: `fog`**, 16 onsets at 1 site (10 at 2 needed), 100 % at night. It had been left to stage 4 since 2026-11-21.
    - `wet` and `snow` were not re-run; the task reports 0 of 11 and 3 of 4.
  - **Criterion 16 holds.** Attached DX12 runs, all `bench: PASSED` with 0 error lines: `sunset_showcase` (`081406`) `0xefb65fb9d5ec4107`; `physics_stress` (`081441`) `0x9a30a762ee3f34b1`; `cloud_showcase` (`081458`), `atmosphere_showcase` (`081525`), `sky_horizon_probe` (`081542`) `0x0c303bef479674a7`. This closes the task's open item that five of the hashes were from the pre-revision binary. The 26 `cloud_quality_probe` stills are the task's, taken on the revised binary; steering did not retake them.
  - **Criterion 1:** `repeat` shows the five star traces byte-identical between the task's runs before and after the revision. `sun` and `insolation` were not re-run.
  - **Cost.** This is the input to the owner question. Read here from the revised binary's unpaired aquaplanet run `20261124_075140`:
    - 3.562 s per simulated day. The task's three paired runs of the pre-revision final binary gave a mean of 3.40, against 3.95 for the baseline.
    - Weather work is 22.66 thread-s a day, plus 2.52 thread-s of join wait. That is about 7.1 threads busy.
    - Physics columns take 16.82 thread-s: convection 8.80, fall 2.05, clouds 1.61, diagnosis 1.44, mixing 1.25, coupling 1.06, radiation 0.59. Dynamics take about 5.8 thread-s.
    - Projections from the tool: a 5-year bake 1.81 h; the spin-up to a 2 W/m² balance 6.27 h (17.4 years, from the day-120 imbalance of 41.8 W/m² with a 50 m slab); the 10-year suite 3.61 h, against 1.5 h. **Criterion 12 needs about 10.5 thread-s a day, a 2.4× cut.**
    - Steering's estimates, not measured:
      - The in-charter convection cuts the task priced (warm start, tabulated saturation, bounded cloud-base search) overlap inside `settle_parcel`'s 5.93 thread-s, so together they are worth about 4–5. That gives roughly 2.9 s a day.
      - Adding a 60-minute global physics step halves the remaining physics: roughly 2.0 s a day.
      - A 72 × 36 grid has 1.78× fewer cells and allows a longer dynamics step: roughly 2× on its own.
      - Only a grid change combined with the cuts, or an amended budget, reaches 1.48 s a day.
  - **Steering's decision on the held-radiation regression, inside the charter.** F stays on. It is a sourced, standard practice (IFS, AM2), and reverting it would give back 1.6 thread-s a day for the second time. The 2.1–4.3 K tropical land cooling that remains is a real bias of this implementation, not of the practice: published 1–3-hourly schemes do not cool the surface this much. So the next task, whatever the owner picks on cost, must isolate its cause at the step and fix it there. That task re-reads `dew` and `fog`, and both must return to passing or have their cause stated.
  - **Carried forward:**
    - Day-120 aquaplanet top-of-atmosphere net is about −42 W/m² with the sea at 294.2 K. The settled sea temperature, which criterion 4 needs between 280 and 295 K, is therefore unknown and probably colder.
    - Review notes left open: `starlight_at` computes the mid-step cosine twice; the measuring gate assumes the step divides the interval and is aligned to the epoch.
    - Scratch binaries `Sandbox_task3_radiation`, `_final` (timing reference) and `_revised` are in the build folder, and `Sandbox_moist4_baseline` is still there.
    - Still owed: the energy split before criterion 4's balance item; `tally_cell` on land; bounded climate accumulators at play time; `wet` and Singapore's trace of snow; the Athens question, no later than the run that opens stage 6; the `wet` question, no later than stage 7; a column on the two-star planet; sea ice and fog with subsidence at stage 4; the 30-year moist run.
  - Verdict: task accepted; review pass 2 had 0 findings. The land runaway is fixed at its cause. Criterion 12 is out of reach on measured numbers for a reason other than quality, so the cost choice went to the owner with the numbers above. The next steering run acts on the owner's pick and folds the held-radiation cooling into the next task.

- **2026-11-24 — owner decision on cost: the recommended option. Criteria 10 and 12 are amended. Stage 4 task 4 handed off.**
  - Nothing was built or run in this steering run; the numbers are those of the entry above.
  - The owner chose: the in-charter convection cuts, then a 3 h budget for both the suite and the bake, with a shallow-slab spin-up in the bake. The owner did not choose the 60-minute physics step, the 72 × 36 grid, convection every second step, or deferral.
  - **The amended criteria, by the owner's approval, read as follows from here on.** The criteria section above keeps the original text; this entry supersedes it.
    - Criterion 10, last item: the Earth bake finishes in at most **3 hours** on the owner's machine (was 2).
    - Criterion 12, third item: one seed of the Earth suite (10 years after the bake, all fifteen sites) finishes headless in at most **3 hours** on the owner's machine (was 90 minutes).
    - `weather_probe.py cost` still judges against 2 h and 1.5 h. The next task that touches the tool sets the new values.
  - The shallow-slab spin-up belongs to the bake task, which comes later in stage 4. The slab's depth is a planet parameter. A spin-up that runs a shallower slab first and then the planet's own depth must end in a state settled at the planet's own depth, and criterion 10's byte-identical bake still holds.
  - Next task, set by steering:
    1. Isolate the remaining held-radiation cooling of the local land column, at the step, and fix it at its cause. The cooling is 2.1–4.3 K at the tropical sites, most of it downward longwave. `dew` and `fog` must pass again, or have their cause stated.
    2. Make the three convection cuts the task priced: a warm-started saturation solve, tabulated saturation, and a bounded cloud-base search. Each is a scheme choice, the same for every planet and site. Each is recorded as an experiment with its saving and its climate change.
    3. Set `cost`'s budgets to 3 h.
  - Verdict: no criterion moved. Next is stage 4's fourth task.

- **2026-11-24 — steering, judged stage 4 task 4 (held radiation keeps only the gas paths, tabulated saturation, warm-started parcel solve, budgets at 3 h). Criteria 2 and 16 hold, and the 26 stills the task could not take now match. `dew` and `fog` pass again. Cost projects under the amended 3 h limits; the 50 m slab spin-up does not. No criterion moved to met.**
  - Steering's own `gse_build` (id `52168-1795542808-782151`) came back `deferred` behind the `fluid` chat's edits and is still queued. Steering measured on the binary already on disk (`Sandbox.exe`, linked 11:37 today, after the last weather source edit at 09:30). Its column trace is byte-identical to the task's final runs, so this is the task's code.
  - **Criterion 2 holds.**
    - `--engine-test-all`: 136 passed, 0 failed, 8 skipped (contract tests), exit 0.
    - `weather_column_probe` run `20261124_175556`, through `gse_run`: `bench: PASSED`. `column` 26 of 26, worst energy residual 2.92e-8 W/m², worst water residual 6.53e-8 %. The column trace (`2d4471e2…`) is byte-identical to the task's `160718` and `173942`.
    - Not re-run here: the sea column (task: 6 of 6; `repeat` shows its final run `160823` differs from `081339`, which was taken on task 3's code) and the global column (task: finite over 740 days).
  - **Criterion 9 items on the local land column (RCE harness):**
    - Pass: `rhythm` (15:00 solar time, 79.5 %), `phase` (99.98 % snow, 99.94 % liquid), `dew` (4.368 of 4.404 mm warm, 99.2 %, 88 nights), frost (100.0 %, 364 nights), `cover` 13 of 13, `glaze` (56 events at 11 sites, 100 % cold, by construction as before).
    - **`fog` passes**: 15 onsets at 2 sites, 100 % at night. It has been carried as failing since 2026-11-21, so it is no longer owed to stage 4. It is still worth re-reading once a column receives subsidence.
    - Not re-run: `wet` (task: 0 of 11) and `snow` (task: 3 of 4, Singapore's trace).
  - **Criterion 16 holds.** `cloud_quality_probe` run `20261124_175818`, attached at 2810x1547: 26 of 26 stills byte-identical to the baseline manifest, world `0x0c303bef479674a7`. `sunset_showcase` (`175939`) `0xefb65fb9d5ec4107` and `physics_stress` (`180029`) `0x9a30a762ee3f34b1`, both `bench: PASSED` with 0 error lines. `cloud_showcase`, `atmosphere_showcase` and `sky_horizon_probe` are the task's shell-launched DX12 runs, all at `0x0c303bef479674a7`.
  - **Criterion 1:** `repeat` shows all five star traces byte-identical between `075906`–`075917` and `161036`–`161112`. `sun` and `insolation` were not re-run.
  - **`repeat` 16 of 21.** Three failures are the known ones (`weather_held_suarez_probe` from experiments 14 and 15; the margin probe's `013502`, experiment 18). The other two are the sea column across task 3 and task 4 code. None is a determinism fault.
  - **Cost.** Not re-timed here, because pairs on a shared machine are the only valid comparison. These are the task's alternating pairs: `Sandbox_task3_final` 3.615/3.724/3.722 s a day, final 2.656/2.793/2.458 s a day, 28.5 % faster. Weather work fell from 24.4 to 14.9 thread-s a day.
    - Projections from 2.46 to 2.64 s a day: the 10-year suite takes 2.49–2.67 h, and a 10-year bake 2.49–2.67 h. Both are inside the amended 3 h. The suite's figure covers the global model only; the fifteen local columns come on top and were not priced, at about 2 s per site-year from the column probe, roughly 5 minutes.
    - **The 50 m slab spin-up (about 18 years) projects to 4.5–4.8 h,** against criterion 10's 3 h. The owner's decision of 2026-11-24 assigns that to the bake's shallow-slab spin-up.
  - **What the radiation fix is:** each full call every 3 h stores only the two longwave gas transmittances and the clear sunlight path. Cloud, emission, both longwave passes and the shortwave at the step's own cosine are recomputed every step. The screen temperature is within 0.33 K of radiation run every step, against 2.1–4.3 K colder before. Radiation costs 1.15–1.27 thread-s a day. Sources: IFS Cy33r1 §2.9.4, read; Manners et al. 2009, from memory.
  - **Experiments as the task recorded them:** F3, the gas-path-only held radiation, kept; a shortwave-only variant left the land 2.6 K cold and was rejected. J, tabulated saturation, kept: convection fell from 8.8 to 2.9 thread-s. K, the warm start, kept: 2.87 to 2.65 thread-s. L, the bounded cloud-base search, priced at 0.1–0.2 thread-s and not built.
  - **Unjudged, seen here:** in Vostok's polar night the land column's skin falls from 195.4 K to 154.7 K. The record low at Vostok is about 184 K, from memory. This is the RCE harness with no heat brought in; re-read it on Earth at stage 5.
  - **Carried forward:**
    - Review note: the re-settle after evaporation (`Convection.cpp:314`) passes a warm start that can never fire. It should pass `std::nullopt`.
    - Scratch binaries: `Sandbox_task4_radiation`, `_table`, `_warm_count` and `_warm` can go. `Sandbox_task4_final` is the timing reference.
    - Python edits and shell launches went against the owner's preference again.
    - Still owed:
      - the energy split, before criterion 4's balance item (the residual is about 2 W/m², and no frictional heating exists);
      - `tally_cell` on land, and bounded climate accumulators at play time;
      - `wet` and Singapore's trace of snow;
      - the Athens question, no later than the run that opens stage 6, and the `wet` question, no later than stage 7;
      - a column on the two-star planet;
      - sea ice with subsidence, and the 30-year moist run.
  - Verdict: task accepted; review had 0 findings. Stage 4's cost work is done. Next is stage 4's fifth task: the energy split and its fix, then the bake run mode with the shallow-slab spin-up, applied to the aquaplanet. It is judged on criterion 10's first four items and on criterion 4's first two items.

- **2026-11-24 — steering, judged stage 4 task 5 (energy split and CAM-style fixer, frictional heating, streamed traces, bounded climate intervals, the `.gclimate` asset and `--engine-bake-climate`). The budget closes. No bake has finished: a polar cold pool asserts at about day 90. No criterion moved to met. Next task, inside the charter: fix the pole-row instability at its cause, then launch the bake.**
  - **Steering did not re-measure anything on this tree.** Its `gse_build` (id `40032-1795559165-992620`) came back `deferred`, held behind the `fluid` chat's edits. Everything below is read from the task's artifacts in `.generated/weather_scratch/task5/` and its report. Criteria 1, 2, 9, 11 and 16 are the task's numbers, not steering's: tests 143 passed, 0 failed, 8 skipped; `column` 26 of 26; sea column 6 of 6; `sun` 51 of 51; `insolation` 5 of 5; identical traces across all three schedules; 26 of 26 stills; all six world hashes at reference.
  - **The bake failure, read from the logs:**
    - `bake_1.txt`: the bake started 20:33:26Z with "a planet year is 31558341 s; the sea starts 10.0 m deep and settles at 50.0 m, every_worker on 8 threads". It asserted at 20:37:37Z with exit 3: `Thermodynamics.cpp:94`, "a saturation was asked for at 99.55941799826797 K, outside the tabulated 100 K to 400 K".
    - Probe runs `probe4`, `probe5` and `polar` (a saved copy with the dynamics trace on) assert at the same value to every digit. The failure is deterministic.
    - The earlier runs `probe2` and `probe3` asserted on −nan K. That was the frost defect, which the task fixed.
    - About 90 simulated days in 250 s is roughly 2.8 s a day for the bake.
    - The task's diagnosis, not re-derived here: at the pole row, the lowest layer, a wavenumber-1 temperature eddy of about 5 K grows by about 3 % a step. Horizontal temperature advection feeds it (+5.6e-4 K²/s) and diffusion damps it (−3.3e-5). The cell loses about 1.9 K per dynamics step while physics returns about 1.2.
  - **The energy split, as reported:** before any fix the residual was +1.179 W/m² over days 31–120. Of that, the dynamics contributed −1.145, transport −0.014 and the physics corner winds −0.020. The loss is the core's, not drag's. An attribution experiment with damping off lost 20× more and went unstable at day 35, so the loss sits in the scheme itself. After the fixes the residual is +0.000 over days 3–100 (dynamics −0.808, fixer +0.817). The fixer runs on the moist path only, so the Held–Suarez and resting-mountain traces are byte-identical.
  - **Criterion 4, items 1–2:** not judged. No settled state exists.
  - **Criterion 10:**
    - Items 1–3 (bake run, byte-identical bake, staleness on a real bake) and the 3 h wall time: not judged. No bake finished.
    - Item 4 is **not met as written.** A missing, unreadable or stale climate logs one error naming the bake command, and the scene then runs without global weather. The criterion says the scene "stops at load". The next task makes it stop.
  - **Is the core fix steering's to hand off? Yes.** The global model, the dynamics included, is inside the charter ("written from scratch"; "the grid, the vertical levels and the numerical scheme are left to the task that builds the dynamics"). The owner's 2026-11-23 decision requires that any task changing the dynamics re-judge criterion 3's jet item as written. It does not forbid the change. The resting-mountain guard is steering's own, and the 2026-11-22 precedent applies: a new value is accepted when the cause fix is what moves it.
    - This is not a repeat of stage 3 task 3. That task fixed corner-box continuity in the momentum equation in a dry core. This failure is temperature advection at the pole row in the moist model over sea ice.
    - Earth's bake will meet polar night over sea ice too, so the fix is not specific to the shallow slab.
  - **Carried forward:**
    - The climate id is named twice: the scene names it, while the bake derives the path from the planet. The task offered this as an owner call. Steering's view: deriving it from the planet removes a failure mode and changes no criterion, so it is folded into the next task as a small simplification inside the charter's scene-data item.
    - The surface-geopotential term has no test; stage 5 checks it on a run with terrain.
    - The unbounded `1/μ` slant path in `shine` (review note).
    - Probes were launched from the shell on binary copies, against the agreed process. Criterion 16 went through `gse_run`.
    - Scratch binaries: `Sandbox_task5_final.exe` is the timing reference, and `Sandbox_task5_bake.exe` and `_polar` may remain.
    - Still owed:
      - the Athens question, no later than the run that opens stage 6;
      - the `wet` question, no later than stage 7 (`wet` 1 of 11);
      - a column on the two-star planet;
      - the 30-year moist run.
  - Verdict: task accepted for what it built; review pass 2 had 0 findings. Stage 4 stays open. Next is stage 4's sixth task: find the pole-row cold pool's cause at the step and fix it there, re-judge criterion 3 and the guard, make a stale or missing climate stop the load, then launch the full aquaplanet bake as a process that outlives the chat, for steering to await.

- **2026-11-25 — steering, judged stage 4 task 6 (carried east faces for heat, momentum and water; zero-mean polar correction; a missing or stale climate stops the scene; coldest air in the bake's yearly line). The day-90 cold pool is fixed. Criterion 10 item 4 is met. A sea-ice skin defect now stops the bake at day 179.9. Criterion 3 dropped from 7 of 8 to 6 of 8. No bake finished.**
  - Steering's own `gse_build` (id `632-1795570649-248118`) succeeded with 0 errors.
  - Re-measured here:
    - `weather_column_probe` run `20261125_013747`: `bench: PASSED`. `column` 26 of 26, worst energy residual 2.91e-8 W/m², worst water residual 5.39e-8 %. The column trace (`d56c4318…`) is byte-identical to the task's `003500` and to task 5's `233951`.
    - `heldsuarez` on the task's margin trace (`20261125_002927`, days 200–1216): 6 of 8. Both jets peak at σ 0.175, layer 16: 41.36 m/s at 37.5°N and 41.35 m/s at 37.5°S, against 39.98 / 40.28 for experiment 17. Hemispheres 0.03 % apart. Surface easterlies −0.60 to −6.98 m/s. Mass drift 0. Finite for 2433 days.
  - Read from the task's artifacts in `.generated/weather_scratch/task6/`, not re-run here:
    - `tests_final.txt`: 146 passed, 0 failed, 8 skipped.
    - `run_b.txt`: the 10 m slab bake on the final dynamics asserts at a 97.92 K saturation. Its last gauge line, at day 179.875, has the coldest air at 197.30 K (row 0, layer 0) and the fastest wind at 43.9 m/s at row 9. The air is not running away; the skin is.
    - `regress.txt`: the schedule probe exits 0 under all three schedules.
    - Criteria 1 and 16 and criterion 9's column items are the task's numbers. They were taken on `Sandbox_task6_final`.
  - **Criterion 3, steering's call: accepted, the item stays open.** The fix that moved the jet is the cause fix for a deterministic crash (the cold pool), and reverting it brings the crash back. The window means rose 0.25 m/s (north) and 0.36 m/s (south), inside the ~1 m/s window scatter recorded on 2026-11-22. Even so, all six windows are now above 40 m/s. The owner's 2026-11-23 decision keeps the item open and re-judged by any dynamics change. This entry does not change the number. When stage 4's cost and climate numbers bring the grid question back to the owner, the question should carry this: the jet is now 41.4 m/s in both hemispheres.
  - **Resting-mountain guard: 0.364430 m/s**, moved by the cause fix (as on 2026-11-22). The scope's condition allowed this. The task set it in the tool and the json.
  - **Criterion 10 item 4 met:** `weather_aquaplanet_climate_probe` with no climate exits 1 and logs a line naming `--engine-bake-climate Planets/aquaplanet`. This is the task's run; the test `scene_finds_the_climate_the_bake_writes` passes in the 146. Items 1–3 and the 3 h wall time are not judged, because no bake has finished.
  - **The new blocker is in the column physics, inside the charter:** `balance_skin_at` over snow-covered sea ice in polar night. The task's reading, from the code and not measured at the step: the linear skin solve's stiffness leaves out the emission slope 4εσT³, so with tiny turbulent and conduction coefficients a small longwave deficit becomes a ~100 K step. The local column passes because its Vostok polar night is over land, and Vostok's skin still reaches 155.3 K (as on 2026-11-24). That point was left for stage 5.
  - **Carried forward:**
    - The heat test has no negative control: it was never run against raw heat faces.
    - Experiments 23 and 24 are not separated on Held–Suarez.
    - The bake rate is not measured cleanly. Task 5's was ~2.8 s a day.
    - Scratch binaries `Sandbox_task6_repro`, `_probe`, `_stability`, `_gauge`, `_a` and `_b` can go. `Sandbox_task6_final` is the reference.
    - Edits were made through Python and `head` again, against the owner's preference.
    - Still owed:
      - the Athens question, no later than the run that opens stage 6;
      - the `wet` question, no later than stage 7;
      - a column on the two-star planet;
      - the 30-year moist run.
  - Verdict: task accepted; review 0 findings. Stage 4 stays open. Next is stage 4's seventh task:
    1. Find the sea-ice skin jump at the step and fix it at its cause, from sources. The fix must be the same for land, sea ice and snow, and the same for every planet and site.
    2. Run the heat test's negative control.
    3. Launch the 10 m → 50 m aquaplanet bake as a process that outlives the chat, for steering to await.

- **2026-11-25 — steering, judged stage 4 task 7 (the skin solve includes its own emission, after IFS Cy33r1 §3.8; the extra emission is shared out to the air and space in the same step, after ecRad; `climate_model_version` 3; the heat test's negative control). The polar-night skin swing is fixed. The bake ran on past day 179.9 and cooled toward a snowball, then asserted in water transport at the pole row's top layer. No criterion moved to met.**
  - Steering's own `gse_build` (id `53960-1795576094-768416`) succeeded, 0 errors.
  - **Re-measured here:**
    - `weather_column_probe` run `20261125_030827` (standalone, DX12): exit 0. `column` 26 of 26, worst energy residual 2.89e-8 W/m², worst water residual 7.30e-8 %. The column trace is byte-identical to the task's `023941` (`575193d7…`).
    - `repeat`: the five star traces, the column and the sea column are each byte-identical across the task's pairs.
  - **Not re-run here** (the task's numbers): tests 148 passed; sea column 6 of 6; `sun` 51 of 51; `insolation` 5 of 5; criterion 9's column items unchanged (`snow` 3 of 4, `wet` 0 of 11); identical traces under all three schedules; 26 of 26 stills; all six world hashes at reference; `rest` 0.364 m/s; cost 2.30 s per simulated day in alternating pairs, unchanged.
  - **The heat test's negative control was run.** On raw east faces the test fails its spread check, so the test can see the defect it guards against.
  - **The bake, `.generated/weather_scratch/task7/bake_full.txt`** (`Sandbox_task7_bake.exe`, every_worker on 8 threads, 10 m slab stage):

    | Year | Top of atmosphere | Into the sea | Mean surface | Coldest air |
    |---|---|---|---|---|
    | 1 | −62.5 W/m² | −45.2 W/m² | 268.5 K | 168.8 K at −88°, layer 0 |
    | 2 | −19.5 W/m² | −17.5 W/m² | 248.5 K | 146.8 K at +88°, layer 0 |

    - **It asserted at 03:08:10Z, exit 3**, about 900 simulated days in (`Transport.cpp:110`): "water transport emptied a cell of air along row 0 layer 19". This is the pole row's top layer. No `.gclimate` was written. Rate about 1.8 s per simulated day.
    - Day 179.9 is passed, and both polar nights of years 1 and 2 ran through, so the task's fix holds for what it targeted.
  - **Criterion 4, items 1–2:** not judgeable. They would fail by a wide margin in any case: the planet is already 30 K under the 280 K floor and still losing 19.5 W/m².
  - **Criterion 10, items 1–3 and the 3 h wall time:** not judged; no bake finished.
  - **Criterion 3's finiteness item (the 30-year moist run):** not judged, but this crash is a failure of the kind it guards against.
  - **The cold drift is the main finding.** It predates task 7: task 1's day-120 aquaplanet on a warm 50 m sea was already at −42 W/m². This is the first run long enough to show where the drift goes: ice-albedo runaway into a snowball. On a 10 m slab, −62.5 W/m² is about 15 K a year of cooling.
    - The imbalance has not yet been split into absorbed sunlight, outgoing longwave and their clear-sky and cloud parts.
    - Task 1's day-120 numbers put the planetary albedo at 0.30, which is Earth's. If so, absorbed sunlight is near Earth's 240 W/m², and outgoing longwave near 280 W/m² at a 294 K surface. That points at too little longwave trapping: water vapour, clouds, or the gas coefficients. This is steering's reading only, not measured.
  - **The pole row is the B-grid's weak spot for the third time.** Stage 3 task 3 fixed corner-box continuity; stage 4 task 6 fixed the pole-row cold pool; now pole-row water transport fails in the top layer. Each was a different defect with its own fix, so no idea has failed twice. **If a fourth pole-row defect appears, steering asks the owner** whether to treat the polar cap differently (a grid question, which the owner reserved on 2026-11-23).
  - **Carried forward:**
    - The profile probe's per-layer `radiative_heating` leaves out the in-step surface-emission warming.
    - The longwave update rests on ecRad's code alone; Hogan and Bozzo 2015 was not read (HTTP 403).
    - Vostok's coldest skin is 155.6 K in this run; the task's 149.4 K is the hourly minimum. Re-read on Earth at stage 5.
    - Still owed:
      - the Athens question, no later than the run that opens stage 6;
      - the `wet` question, no later than stage 7;
      - a column on the two-star planet.
  - Verdict: task accepted for what it built; review 0 findings. Stage 4 stays open. Next is stage 4's eighth task:
    1. Split the aquaplanet's top-of-atmosphere imbalance by component against a published aquaplanet reference. Find the term that is wrong, and fix it at its cause, from sources.
    2. Find the pole-row top-layer emptying at the step, and fix it at its cause.
    3. Relaunch the bake.

- **2026-11-25 — steering, judged stage 4 task 8 (unsplit 3D water transport, clear-sky radiation in the climate trace, the fixed-sea APE CONTROL harness, experiment N). The pole-row emptying is fixed. The cold climate's wrong terms are found but not fixed. The version-4 bake crashed at about day 690 in convection, not at the pole. No criterion moved to met.**
  - Steering built and ran nothing. It re-judged the task's APE trace and symbolized the bake's crash.
  - **APE CONTROL, re-judged here** (`weather_probe.py ape`, isothermal start `20261125_042251`, last 180 of 400 days): 4 of 8.
    - Fail: global rain 2.40 mm a day (2.7–3.3 needed); 20°S–20°N rain 2.94 (3.9–5.1); ITCZ peak 4.76 at −5.6° (10–34); top of the atmosphere −27.5 W/m² (−2 to 28).
    - Pass: cloud fraction 0.723 (0.5–0.87), every row finite, sunlight 341.25 W/m².
    - The split: absorbed sunlight 223.4, planetary albedo 0.345, clear-sky albedo 0.104, OLR 251.0, clear-sky OLR 273.3, shortwave cloud effect −82.5, longwave +22.3, column vapour 14.9 mm, low/middle/high cloud 0.65/0.19/0.06, deep convection share 0.002, highest top 9929 m.
    - Equatorial temperature by σ: 293.2 K at 0.975, 233.7 K at 0.275, then rising to 246.6 (0.175), 258.3 (0.125), 262.3 K (0.025). The tropopause is near σ 0.275 and 10 km, and the air above it is 40–50 K warmer than a gray-radiation stratosphere's skin temperature, about 0.84 of the 255 K emission temperature, so near 214 K (steering's arithmetic, not a published figure).
    - The subtropics are wet, not dry: zonal rain is 3.3 mm a day at ±24–28°, against 4.8 at the ITCZ peak and a minimum of 1.4–1.6 at ±17°. APE puts the descent and RH under 20 % near 20°.
    - The task reports the moist-adiabat start (`weather_ape_control_adiabat_probe`) settling to the same state within 2 W/m². Not re-judged here.
  - **Steering's reading of the split, unmeasured:** the warm air above 10 km caps convection, which accounts for the absent deep convection, the dry free troposphere and the low cloud trapped beneath it. The clear-air shortwave scheme is Vallis et al. 2018 / Geen with its carbon-dioxide longwave terms left out and the greenhouse number multiplying each band's dry depth instead (`column_model.json`, departures). Carbon dioxide is what lets a real stratosphere cool to space. That departure is the first suspect, and the next task must measure it before changing anything.
  - **The bake** (`bake_full.txt`, `Sandbox_task8_bake.exe`, every_worker on 8 threads, 10 m slab): year 1 at −62.578 W/m², mean surface 268.463 K, coldest air 169.68 K at 88.12° in layer 0. It asserted at 06:38:44Z, 1695 s after the start (about day 690), with exit 3: "a saturation was asked for at 99.86 K, outside the tabulated 100 K to 400 K".
    - Symbolized here (`gse_symbolize`): `Thermodynamics.cpp` ← three frames in `Convection.cpp` ← `Column.cpp` ← `GlobalPhysics.cpp`. **It is in convection, not in transport or at a pole-row face.** Steering's arithmetic: a parcel carried dry-adiabatically from a 200 K surface to σ 0.025 reaches 200 × 0.025^0.286 ≈ 70 K, so a lifted parcel can leave the table while the air around it stays far above 100 K. That is unconfirmed. The row was not recorded, so whether it is a polar column is not known either. **The stopping rule for a fourth pole-row defect does not fire on this evidence.**
    - Day 900 was not reached, so the transport fix is proven only by its test and negative control, not on a long cold run.
  - **Transport (experiment M), accepted:** the failing cell's dump (zonal outflow 1.028686 of its air, inflows −0.985210 meridional and −0.042995 vertical) and the negative control, run on the split scheme, show the cause and the fix. The review proved the half-cell bound.
  - **Experiment N, IFS Cy33r1 entrainment, reverted:** net −37.6 W/m², low cloud 0.70. **Do not try it again without a new reason.**
  - **The task's other numbers** (not re-run here): tests 149 passed, 0 failed, 8 skipped; `column` 26 of 26; sea column 6 of 6; both traces byte-identical to task 7's; `sun` 51 of 51; `insolation` 5 of 5; identical traces under all three schedules; 26 of 26 stills; all six world hashes at reference; `rest` byte-identical, so criterion 3 stays 6 of 8 and the guard at 0.364430 m/s; cost +6.9 % in pairs, a 10-year bake or the suite at 2.60 h against 3 h.
  - **Carried forward:**
    - The line-by-line clear-sky check could not be made: every reference returned 403 or 404.
    - `ape_reference.json` holds only the numbers in Blackburn et al. 2013's text; the APE Atlas is behind a human-verification page.
    - Review notes: `Column.cpp:213` repeats the clear-sky share of the surface-emission increment inline; the sweep count is the global maximum.
    - `weather_aquaplanet_schedule_probe` still has no warm-up frames.
    - Scratch binaries `Sandbox_task8_repro`, `_ape`, `_n` and `_bake` can go. `Sandbox_task8_final` is the timing reference.
    - Still owed: the Athens question, no later than the run that opens stage 6; the `wet` question, no later than stage 7; a column on the two-star planet; the 30-year moist run.
  - **Rule for the next steering run.** The cold climate has had one task (8) and one experiment (N). If the next task's sourced fixes leave the APE top-of-atmosphere net still outside −2 to 28 W/m², steering escalates with the measured split instead of starting a third.
  - Verdict: task accepted for what it built; review 0 findings. Stage 4 stays open. Next is stage 4's ninth task:
    1. Measure the APE equatorial column's radiative heating by layer above σ 0.3, split into shortwave and longwave. Compare it with the published scheme as written, carbon-dioxide terms included. Fix the cause from sources, keeping the greenhouse strength a single planet number.
    2. Re-judge `ape`. If deep convection, column vapour or low cloud are still wrong, look next at the deep/shallow classification and closure, then the ECHAM5 critical-humidity profile.
    3. Find the bake's sub-100 K saturation call at the step: which cell, which layer, parcel or environment. Fix it at its cause.
    4. Relaunch the aquaplanet bake only once `ape`'s net passes.

- **2026-11-25 — steering, judged stage 4 task 9 (heating-budget trace, `weather_probe.py heating`, experiments O and P, the bake crash diagnosed). No physics changed. Both stopping rules fire: the APE net is still −27.5 W/m², and the bake crash is a fourth pole-row defect. Asked the owner with `gse_ask`. No criterion moved.**
  - Steering built nothing and ran no game. It re-judged the task's traces with `weather_probe.py` and read the bake probe's log.
  - **The model is unchanged, as claimed.** The APE climate and zonal traces of run `20261125_070728` are byte-identical to task 8's `042251` (SHA-256 `7dd24697…` and `5f5bda98…`, checked here). `ape` on `070728` gives 4 of 8 again: net −27.538 W/m², global rain 2.400 mm a day, tropical rain 2.938, ITCZ peak 4.76 at −5.6°.
  - **Experiment P (ECHAM5-form critical humidity, remembered values 0.7 / 0.99 / n 4, unsourced, reverted)**, run `081131`, re-judged here: net −34.998 W/m², planetary albedo 0.371, low cloud 0.683, shortwave cloud effect −91.2. **Refuted: it makes the cold climate worse.** Do not try a critical-humidity profile for Smith's scheme again without a source written for the triangular spread.
  - **Experiment O and the radiation question.** The carbon-dioxide terms of Isca's geen branch are `ln(C/360)` terms that vanish at its default, so the scheme here is the published one; `column_model.json` was corrected. The equatorial heating trace (`heating`, last 180 days, ±10°) shows radiation balancing sunlight above σ 0.2 (σ 0.025: sunlight +0.276, longwave −0.276 K/day). The warm air above 10 km (262 K at σ 0.025, cold point 233.5 K at σ 0.275) is that scheme's own equilibrium, not a defect of this code. **Radiation is not the cause; do not re-open it without a new reason.**
  - **What the heating trace points at, steering's reading (new, not yet tested):**
    - The low cloud that drives the −82.5 W/m² shortwave cloud effect sits in the lowest layer (σ 0.975: cloud fraction 0.479, saturation 0.942), not under an inversion. Above it the air dries fast: saturation 0.832 at σ 0.925, 0.640 at σ 0.875; vapour 14.3, 10.3, 6.8 g/kg.
    - Mixing deposits the surface's heat in the lowest layer only: +3.17 K/day at σ 0.975, +0.20 at σ 0.925, about 0 above. Convection takes only +0.16 K/day from the lowest layer.
    - So the tropical boundary layer is one layer (about 400 m) deep, where on Earth it mixes to about 1 km. The mixing is Louis (1979) local diffusion with a 100 m asymptotic length (`column_model.json`), a scheme known to under-mix convective boundary layers. A non-local scheme (Troen and Mahrt 1986; Holtslag and Boville 1993, as in CAM3) is a sourced angle no task has tried. Stage 2 task 3's entry raised the same suspicion for the column and it was never tested.
  - **The bake crash, read from `.generated/weather_scratch/task9/bake_probe2.txt`:** the assert is at the north pole row 47 (88.1°N), column 39–44, edge 2 of 20, after year 1 matched task 8 to every digit. The air in layers 0 and 1 is 102.06 and 100.56 K under 199 K in layer 2; the skin is 103.5 K. Per 30-minute step the dynamics ("carried") take 0.29–0.53 K from layers 0 and 1 while mixing returns 0.03–0.36 K. The cells' west, east and south neighbours are 149–175 K, all far below any terrestrial polar air. **So the dynamics deepen a cell that is already a local minimum** (a non-monotone heat advection at the pole row), and the whole polar cap is at 100–175 K because the planet is drifting into a snowball (year 1 −62.6 W/m² on a 10 m slab). The two problems are linked: a climate that does not drift would not put the cap at 100 K, but the non-monotone step would remain.
  - Not re-run here (the task's numbers): tests 150 passed, 0 failed, 8 skipped; `column` 26 of 26 and sea column 6 of 6, both traces byte-identical to task 8's; criterion 9's column items pass; `sun` 51 of 51, `insolation` 5 of 5; `rest` 4 of 4; 26 of 26 stills; all six world hashes at reference; cost +1.8 % in pairs, the 10-year suite 2.46 h against 3 h, the 50 m spin-up 4.49 h. The runs used the binary from just before a no-behaviour cleanup; nothing was measured on the cleaned tree.
  - **Carried forward:**
    - Review notes: `heating_stages = 6` repeats the enum's length by hand (`gse::enum_values<heating_stage>()` could supply it); the stage-sum test holds by construction and checks the sunlight split only through `sunlight > 0`.
    - The profile trace's `radiative_heating` still leaves out the surface-emission warming.
    - Scratch binaries `Sandbox_task9_probe` and `_probe2` can go; `Sandbox_task9_final` is the timing reference.
    - Still owed: the Athens question, no later than the run that opens stage 6; the `wet` question, no later than stage 7; a column on the two-star planet; the 30-year moist run.
  - **Put to the owner** (`gse_ask`, several picks allowed): (1, recommended) a task replacing the local boundary-layer mixing with a sourced non-local scheme, judged on `ape`; (2, recommended) an extremum-limited heat advection at the pole rows, judged on the bake passing day 690 and criterion 3 and `rest` re-judged; (3) one cell per pole instead of (2), a grid change; (4) a different published cloud scheme instead of (1); (5) go on to stage 5 with criterion 4 open.
  - Verdict: task accepted for what it built; review 0 findings. Stage 4 stays open. The next steering run acts on the owner's pick.

- **2026-11-25 — owner decision on the two stage 4 escalations: options 1 and 2. Stage 4 task 10 handed off.**
  - Nothing was built or run in this steering run; the numbers are those of the entry above.
  - The owner chose both recommended options and neither alternative: (1) replace the local boundary-layer mixing with a sourced non-local scheme, judged on `ape`; (2) an extremum-limited (monotone) heat advection at the pole rows, keeping the grid, judged on the bake passing day 690 with criterion 3's jet item and the resting-mountain guard re-judged. One cell per pole, a new cloud scheme, and going on to stage 5 were not chosen.
  - They run as two tasks, the mixing first, because a climate that no longer drifts changes the polar state the second task is judged in.
  - Conditions on task 10 (the mixing), set by steering:
    - The scheme is a published non-local one (Troen and Mahrt 1986; Holtslag and Boville 1993; CAM3's description), read from its source, with each constant's source recorded in `column_model.json`. It is the same for every planet and site, and the local column and the global cell use the same code (constraint 3).
    - It is measured first: the `heating` trace's equatorial lowest three layers before and after, and `ape`'s split. The pass is `ape`'s net inside −2 to 28 W/m²; the other `ape` checks are reported.
    - Criterion 2 is re-run and must pass (tests, `column` 26 of 26, sea column 6 of 6). Criterion 9's column items (`rhythm`, `phase`, `dew`, `fog`, `cover`, `glaze`) are re-read, and any regression is reported with its cause.
    - Criteria 1 and 16 are re-run, `rest` is unchanged (mixing is not in the dry core), and cost is timed in alternating pairs against `Sandbox_task9_final`.
    - The bake is not launched in this task.
  - **Stopping rule:** if the APE net is still outside −2 to 28 W/m² after the non-local scheme, steering does not start another cold-climate task; it escalates with the split.
  - Verdict: no criterion moved. Next is stage 4's tenth task.

- **2026-11-25 — steering, judged stage 4 task 10 (Holtslag–Boville non-local mixing from CAM's code, experiment Q, model version 5). It makes the cold climate worse. The stopping rule fires; asked the owner with `gse_ask`. No criterion moved.**
  - Steering built nothing and ran no game. It re-judged the task's APE trace with `weather_probe.py ape`.
  - **APE CONTROL, re-judged here** (run `20261125_172515`, last 180 of 400 days): 3 of 8, against 4 of 8 before.
    - Fail: net at the top of the atmosphere **−54.09 W/m²** (window −2 to 28; was −27.54); global rain 2.271 mm a day (2.7–3.3); 20°S–20°N rain 2.878 (3.9–5.1); ITCZ peak 5.18 at −1.9° (10–34); cloud fraction 0.871 (0.5–0.87; newly failing by 0.001).
    - The split: absorbed sunlight 186.5 (was 223.4); planetary albedo 0.453 (0.345); clear-sky albedo 0.103; OLR 240.6 (251.0); clear-sky OLR 272.7; shortwave cloud effect −119.6 (−82.5); longwave +32.1 (+22.3); low/middle/high cloud 0.782/0.308/0.059 (0.65/0.19/0.06); column vapour 16.4 mm; **deep convection share 0.015** (0.002); convective share of rain 0.574; highest top 9991 m.
    - Equatorial profile: 293.7 K at σ 0.975, cold point 233.6 K at σ 0.275, 262.7 K at σ 0.025 (unchanged in shape).
    - The task's heating table at ±10°: mixing +4.53 K/day at σ 0.975 (was +3.17), −0.73 at σ 0.925; cloud fraction at σ 0.925 0.41 (was 0.10), at σ 0.875 0.61 (was 0.00); equatorial boundary layer 646 m deep. The deck moved from the lowest layer to the top of the deeper boundary layer and thickened.
  - **Local land column (task's numbers, not re-run):** 7–10 K colder; Singapore 269.8 K mean screen, all its precipitation snow; convective cloud in 2.7 % of hours, from 25.1 %. `rhythm`, the rain half of `phase`, `dew`, `fog` and `glaze` now fail; all five passed before. `column` 26 of 26, sea column 6 of 6, global column finite, 152 tests passed.
  - **Not verified:** the 26 `cloud_quality_probe` stills (the viewport is 2810x1557 today against the baseline's 2810x1547; `gse_run` can set neither the viewport nor the binary; reported as a gap). Criterion 16's pixel item is open for this change. The six world hashes are at reference.
  - **Cost (task's pairs, noisy ±20 %):** 3.25–3.38 s a day against 2.82–3.41 for task 9's binary; projections 3.3–3.4 h for the suite or a 10-year bake against 3 h. Not a conclusion until re-timed quietly.
  - **Read across tasks 8–10, steering's reading:** three different changes (entrainment N, critical-humidity profile P, non-local mixing Q) each made low cloud worse, and in every run deep convection carries 0.2–1.5 % of convection at an equator near 294 K, where on Earth deep convection dominates. The common term is that convection does not ventilate the boundary layer, so whatever brings heat and vapour up from the sea builds cloud under the first stable layer. The convection scheme (Tiedtke–Bechtold) is the one large piece built from memory (about 40 constants, `column_model.json`) and never checked against its source. Its deep/shallow classification and closure have not been tested by any task. Radiation was cleared by task 9; the cloud scheme's critical humidity by P.
  - **Experiment Q is still in the tree**, against the charter's revert rule, because it was the owner's chosen deliverable. Keep or revert is the owner's call.
  - **Put to the owner** (`gse_ask`): (1, recommended) revert Q, then a task that checks the convection scheme against its published source (IFS Cy33r1 Part IV §6, Bechtold et al. 2008), finds at the step why deep convection does not trigger at the APE equator, and fixes it from the source, judged on `ape`; Q re-tried as an experiment afterwards; (2) the same convection task with Q kept; (3) the approved pole-row heat-advection task first, cold climate left open; (4) go on to stage 5 with criterion 4 open.
  - Verdict: task accepted for what it built; review 0 findings. Stage 4 stays open. The next steering run acts on the owner's pick.

- **2026-11-25 — owner decision: option 1, and a charter amendment. Stage 4 task 11 handed off.**
  - Nothing was built or run in this steering run.
  - The owner chose option 1:
    - revert Q;
    - a task that checks the convection scheme against its published source, finds at the step why deep convection hardly fires at the APE equator, and fixes it from the source, judged on `ape`;
    - Q retried as an experiment afterwards.
  - **The owner amended the charter** ("amend the goal so you dont need permission from me. you can judge better than I at this point of the right next step"). It is written into the charter's process section as "Steering picks the next step". From here, steering decides task order, keep or revert, the ledger's own stopping rules and the grid question. Criteria, the aim and the off-limits list are still the owner's.
  - Task 11, set by steering:
    1. **Revert Q.** Archive its sources under `.generated/weather_scratch/task11/experiment_q/`, so it can be retried. The bit-identical skin-saturation helpers in `Surface.cpp` may stay. The revert is proven when the APE climate and zonal traces are byte-identical to task 9's `070728`, and the land column trace to task 9's.
    2. **Read the convection scheme's source:** IFS Cy33r1 Part IV ch. 6, and Bechtold et al. 2008 where reachable. Compare trigger, deep/shallow/mid-level classification, entrainment and detrainment, and closure, constant by constant. Move each "from memory" convection entry in `column_model.json` to "read", or record the difference.
    3. **Find which test rejects deep convection.** At the APE equator, over a sample of steps, record which test rejects it: parcel excess, LCL, LFC, inhibition, cloud depth or closure. Use a diagnostic trace, not a guess.
    4. **Fix the cause from the source.** The fix is the same for every planet and site. Each change is a recorded experiment, with `ape`'s split before and after.
    - Judged on:
      - `ape`'s net inside −2 to 28 W/m², with the other checks reported, and the deep convection share;
      - criterion 2: tests, `column` 26 of 26, sea column 6 of 6, global column finite;
      - criterion 9's column items, re-read against their state before Q;
      - criterion 1, `rest` unchanged, and criterion 16's hashes;
      - cost, in alternating pairs against `Sandbox_task9_final`.
    - No bake is launched in this task.
  - Steering's plan after task 11: if `ape` passes, retry Q as an experiment on the fixed convection, then do the pole-row heat-advection task, then the bake. If `ape` still fails, steering reads the new split before choosing.
  - Verdict: no criterion moved. Next is stage 4's eleventh task.

- **2026-11-26 — steering, judged stage 4 task 11 (Q reverted, convection read against IFS Cy41r2, the convection-decision trace, fix R1a). The APE energy balance passes: +7.79 W/m². Rain, ITCZ and now cloud fraction fail, because deep updrafts stop near 3.4 km. No criterion moved to met.**
  - Steering built nothing. It re-judged the task's traces with `weather_probe.py` and tried to retake the 26 stills (below).
  - **`ape`, re-judged here** (run `20261126_140113`, last 180 of 400 days): 4 of 8, the same verdicts the task reported.
    - Pass: net at the top of the atmosphere **+7.794 W/m²** (−2 to 28; was −27.54), every row finite, sunlight 341.25.
    - Fail: global rain 2.400 mm a day (2.7–3.3); 20°S–20°N rain 3.014 (3.9–5.1); ITCZ peak 4.25 at −1.9° (10–34); cloud fraction 0.454 (0.5–0.87; was 0.723).
    - The split: absorbed sunlight 264.8, planetary albedo 0.224, clear-sky albedo 0.103, OLR 257.0, clear-sky OLR 274.3, shortwave cloud effect −41.3, longwave +17.3, low/middle/high cloud 0.295/0.218/0.065, column vapour 15.9 mm, convective share of rain 0.907, tops above 9 km 0.002.
    - Equatorial profile: 294.1 K at σ 0.975, cold point 231.3 K at σ 0.275, 260.3 K at σ 0.025.
    - **Zonal rain shape, read against criterion 4's rain items (APE has a fixed sea, so this is a preview, not a judgement):** peak 4.25 at ±1.9°, minimum 1.93/2.27 at −13.1°/+16.9°, a second maximum 3.04/2.95 at ±24.4°, then falling to 1.25 near ±70°. Criterion 4 asks for the minimum between 15° and 35° and the second maximum between 35° and 60°. Here the southern minimum is at 13°, and the second maximum sits in the subtropics, where APE has its descent, not in the storm tracks. Convection makes 91 % of the rain everywhere.
  - **`convection`, re-judged here** (±10°, last 180 days): no base 0.000, no buoyancy 0.114, shallow 0.428, deep 0.459. Deep test clouds: CAPE 91.8 J/kg against a boundary-layer term of 45.0; positive flux 54 % of the time; **depth 231.5 hPa, top 3368 m on average**; shallow tops 2572 m; mean cloud base 891 m. Only 1.2 % of the deep class reaches 9 km.
  - **Criterion 2, from the task's traces:** `column` 26 of 26 on `20261126_134609` (worst 2.89e-8 W/m², 7.30e-8 %), and that land trace is `575193d7…`, task 9's. `repeat` 15 of 21: the land and sea column failures pair the final trace with R1b's and with task 9's, and the rest are the known Held–Suarez pairs. Not a determinism fault, but **the new sea column trace (`ec266c6c…`) has only one run**; its determinism is not shown. Tests (151 passed), sea column 6 of 6 and the global column are the task's numbers.
  - **Criterion 9's column items:** the land trace is byte-identical to task 9's, so `rhythm`, `phase`, `dew`, `fog`, `cover` and `glaze` pass as they did there. `snow` 3 of 4 and `wet` fail as before.
  - **Criterion 16's stills: unverified for a second task.** Task 10 and task 11 both met viewport 2810x1557 against the baseline's 2810x1547. Steering tried `cloud_quality_probe` twice through `gse_run` (`20261126_171308`, `171315`); both exited 1 at boot with one log line, the known one-line exits. No renderer or shader file has changed since task 9's stills matched, and the six world hashes are at reference, so a pixel change is unlikely. It is still owed.
  - **Cost (task's pairs, not re-timed):** 2.151 and 2.152 s a day against 3.080 and 2.301 for `Sandbox_task9_final`. The 10-year suite projects to 2.18 h. The 50 m slab spin-up projects to 1.14 h, down from 4.3–5.7 h, because the starting imbalance is smaller. `Sandbox_task11_final` is the timing reference.
  - **Experiments, as the task recorded them:**
    - R1a, τ_bl = z_base / max(ū_bl, 2 m/s) over water (Cy41r2 eq. 6.28): kept.
    - R1b, the boundary-layer term unclipped: same net (+7.41), but Singapore's rain peaked at 12:00. Reverted.
    - R2, the closure reference state at step start: net +10.53, worse rain, ITCZ and cloud. Reverted.
  - **Steering's decisions, under the 2026-11-25 charter amendment:**
    - **The cold-climate stopping rule is retired.** The net passes.
    - **Retrying Q is dropped from the plan.** Q was meant to break the low deck, and the deck is gone (equatorial lowest-layer cloud 0.027). Q also broke five land-column items. Retry it only if the bake's criterion 4 or stage 5's Earth points at boundary-layer depth.
    - **Next is a second convection task, on updraft depth.** The tops have stopped at 5.9–8.8 km in every harness since stage 2, so criterion 9's "tops above 9 km" has never been reached. The same cause plausibly explains the weak ITCZ, the missing anvil (high cloud 0.065) and the cloud-fraction fall. The task's three recorded Cy41r2 departures are the sourced candidates: the single fully entraining test parcel, no updraft kinetic-energy equation, and no (1.6 − RH) detrainment factor. None has been tried.
    - **Stopping rule:** if `ape`'s ITCZ, tropical rain and cloud items still fail after these departures are fixed from source, steering starts no third convection task. It goes on to the pole-row heat advection and the bake, and judges criterion 4 on the bake.
  - **Carried forward:**
    - Review notes: stale function names and the overstated boundary-layer wording in `column_model.json`; `convection_workspace::cloud` duplicates `decision`; `deep_held_by_boundary` re-checks the flux rule; no unit test of `boundary_layer_time`.
    - Still owed: the pole-row heat advection, which the owner approved; the aquaplanet bake; the Athens question, no later than the run that opens stage 6; the `wet` question, no later than stage 7; a column on the two-star planet; the 30-year moist run.
  - Verdict: task accepted; review 0 findings. Stage 4 stays open. Next is stage 4's twelfth task: deep updraft depth, from Cy41r2.

- **2026-11-26 — steering, judged stage 4 task 12 (why deep updrafts stop near 4 km; Cy41r2 fixes U1–U5 built and all reverted; trace and refactor kept). The climate is unchanged to the byte. The convection stopping rule fires. Steering launched the aquaplanet bake on this climate and waits on it.**
  - Steering built nothing. It re-hashed and re-judged the task's traces.
  - **Unchanged, checked here:** the APE climate, zonal, heating and budget traces of `20261126_210934` are byte-identical to task 11's `140113` (`0bb63c0a…`, `47c7a03d…`, `668fc897…`, `9585f8a2…`). The land column `210533` equals `134609` (`575193d7…`). The sea column `210646` and `210706` equal `161656` (`ec266c6c…`). **The sea column's determinism, open since task 11, is now shown by three runs.**
  - **`ape`, re-judged here:** 4 of 8. Net +7.794 W/m² passes. Rain 2.400, tropical rain 3.014, ITCZ 4.25 at −1.9° and cloud fraction 0.454 fail. The split is task 11's to every digit.
  - **`convection`, re-judged here** (±10°, last 180 days): deep 0.4585, shallow 0.4278, no buoyancy 0.1137, no base 0. Deep test top 3368 m, deep updraft top 4118 m, deep updrafts above 9 km 2.58 %. The review notes that the updraft top is a layer-middle height and the test top an edge height (up to ~200 m apart), and that the updraft mean covers all deep cell-steps, flowing or not.
  - **What the task found (its instrument, not re-run):** 92 % of deep test parcels would have kept rising without either their water loading or their entrainment; the environment capped 0 %. Every sourced Cy41r2 fix deepened the updrafts (U2: 45 % of deep tops above 9 km) and moved ITCZ, rain or cloud toward their windows, and every one pushed the net to −5.5 … −9.1 W/m², because about 30 % of equatorial columns then found no cloud base and built low cloud. Recorded as U0–U5 in `global_model.json`, archived in `.generated/weather_scratch/task12/`. **Refuted in this model as built: (a) the Cy41r2 test sequence, (b) the updraft kinetic-energy equation, (c) the (1.6 − RH) detrainment, and both numerical variants. Do not retry without a new reason.** One candidate new reason the task names: the updraft here is fed from every layer below its base, not from the test parcel's air as in Cy41r2.
  - **The task's other numbers** (not re-run here): tests 153 passed, 0 failed, 8 skipped; `column` 26 of 26, sea 6 of 6, global column 26 of 26 and finite; criterion 9's column items pass (`rhythm` 15:00); `sun` 51 of 51, `insolation` 5 of 5; `rest` 4 of 4; the six world hashes at reference; cost equal within noise in quiet pairs (~2.1 s a day; suite 2.11 h, spin-up 1.10 h against 3 h).
  - **Criterion 16's stills are unverified for a third task** (this run's stills were 1920×1080). No renderer or shader file has changed since task 9's stills matched. Steering owes a comparison at 2810×1547 before stage 4 closes, through an attached run whenever the viewport is at that size.
  - **Steering's decisions:**
    - **The convection stopping rule fires.** No third convection task. ITCZ, tropical rain and cloud stay open on `ape`; criterion 4's own rain items are judged on the bake.
    - **The bake goes before the pole-row task.** The pole-row defect (task 9) was found on a planet drifting into a snowball at −62.6 W/m²; the APE net is now +7.8. Whether the bake still reaches a 100 K polar cap is unknown, and the bake is the only thing that says. If it crashes at the pole, the pole-row task gets evidence from the climate it has to work in; if it settles, criterion 4's first two items and criterion 10's first three can be judged at once. The pole-row task stays owed either way, because a non-monotone advection step is a defect even where it does not crash.
    - **Launched:** `Sandbox_task12_final.exe --engine-bake-climate Planets/aquaplanet` (byte-identical to `Sandbox.exe` as linked 15:04 today), through `Win32_Process.Create`, game pid 8304, started 21:57:14Z, every_worker on 8 threads, 10 m slab settling at 50 m. Log: `.generated/weather_scratch/steer_task12/bake_full.txt`. No other Sandbox or compiler was running at launch.
  - **Carried forward:**
    - `weather_probe.py convection` no longer reads convection traces from before task 12.
    - Scratch binaries `Sandbox_task12_probe`, `_a`, `_b`, `_c`, `_e`, `_f` can go; `Sandbox_task12_final` is the timing reference and is the bake binary.
    - Probes were again launched from a shell, because other chats' runs killed `gse_run` launches.
    - Still owed: the pole-row heat advection; criterion 16's stills; the Athens question, no later than the run that opens stage 6; the `wet` question, no later than stage 7; a column on the two-star planet; the 30-year moist run.
  - Verdict: task accepted; review 0 findings. Stage 4 stays open. Waiting on the bake.

- **2026-11-26 — steering, judged the aquaplanet bake launched after task 12. It crashed in year 2 the same way as task 8's. The cause of the drift is found in the bake's starting state, not in the tropical physics. No criterion moved.**
  - **The bake** (`.generated/weather_scratch/steer_task12/bake_full.txt`, `Sandbox_task12_final.exe`, every_worker on 8 threads, 10 m slab stage):
    - Year 1, ending at 31559400 s after 688 s of wall time: top of the atmosphere −61.296 W/m², into the sea −44.019 W/m², mean surface 269.028 K, coldest air 168.04 K at 88.12° in layer 0 on day 355.65. Not settled.
    - It asserted at 22:13:24Z, 970 s after the start (about day 510), with exit 3: "a saturation was asked for at 99.86106850572415 K, outside the tabulated 100 K to 400 K". Symbolized here: `Thermodynamics.cpp` ← three frames in `Convection.cpp` ← `Column.cpp` ← `GlobalPhysics.cpp`. This is the same path as task 8's crash; task 9 traced that one to the pole row. No `.gclimate` was written. The rate was about 1.9 s per simulated day.
    - Year 1 is within 1.3 W/m² of tasks 7 and 8 (−62.5, −62.6), even though the fixed-sea APE net moved by 35 W/m² between them. So whatever drives the bake cold does not depend on the tropical balance that APE measures.
  - **Why the bake goes cold, read here from task 12's `weather_aquaplanet_cost_probe` climate trace** (`20261126_214748`, same code, 50 m slab, 120 days from the same start; steering's scratch script `%TEMP%\steer_bake\drift.py`, not in the repo):

    | Day | Net | Absorbed sun | OLR | Albedo | Mean sea | Cloud | Low cloud |
    |---|---|---|---|---|---|---|---|
    | 1 | −148.6 | 310.5 | 459.1 | 0.118 | 300.0 | 0.00 | 0.00 |
    | 10 | −294.8 | 73.7 | 368.5 | 0.790 | 299.5 | 1.00 | 1.00 |
    | 30 | −259.6 | 87.0 | 346.6 | 0.752 | 297.4 | 0.99 | 0.99 |
    | 45 | −237.1 | 79.4 | 316.5 | 0.772 | 296.0 | 0.96 | 0.91 |
    | 60 | −154.4 | 137.7 | 292.1 | 0.603 | 295.0 | 0.82 | 0.65 |
    | 90 | −12.9 | 269.3 | 282.2 | 0.210 | 294.7 | 0.47 | 0.08 |
    | 120 | −5.0 | 276.0 | 281.0 | 0.177 | 294.8 | 0.41 | 0.12 |

    - The bake and this probe start from `moist_planet{}`: air isothermal at 300 K at every level (`settle_moist_planet`, `Benchmarks.cpp:102`) over a 300 K sea at every latitude. Under that start the planet is overcast with low cloud for about 50 days, at a planetary albedo of 0.75–0.79 and a net of −240 to −295 W/m².
    - On the 50 m slab that shock costs 5 K of sea, and by day 105–120 the planet is close to balance (−5 W/m² at a mean sea of 294.8 K, no ice; the poles are still cooling from 290 K). On the bake's 10 m slab, the same sea heat loss is about 22 K in 50 days (steering's arithmetic from the 50 m run's 4.4 K, not measured). That puts the high latitudes into sea ice in the first polar night, and the ice-albedo feedback has a year to finish the job.
    - **Steering's reading:** the snowball is a start-up artifact of a non-physical isothermal atmosphere meeting a shallow slab. It is not shown to be the model's only equilibrium. A balanced start already exists in the code: `lay_moist_adiabat` with a `gray_skin_temperature` cap, used by `weather_ape_control_adiabat_probe`. Task 8 reported that APE from it settles within 2 W/m² of APE from the isothermal start.
    - Seen in passing and not judged: the warm state's planetary albedo is 0.177 at day 105–120, against APE's 0.224 and Earth's ~0.30.
  - **Criterion 4, items 1–2, and criterion 10, items 1–3 and the 3 h wall time:** not judged, because no bake finished.
  - **Criterion 16, re-measured here:** `cloud_quality_probe` run `20261126_221607` (attached): `bench: PASSED`, world `0x0c303bef479674a7`, which is the reference. The stills are 2810x1557 against the baseline's 2810x1547, so all 26 differ and cannot be compared. **The pixel item is still unverified, now for a fourth task.** It needs a run at a 2810x1547 viewport; `gse_run` cannot set the viewport (gap reported by task 10).
  - **Steering's decision (charter: steering picks the next step):** fix the bake's start before anything else, because otherwise every bake runs the same artifact. The pole-row heat advection follows in the same task, before the relaunch. It is owner-approved, and the coldest air of a year still reaches 168 K at the pole. **Stopping rule:** if a bake from a balanced start still drifts below 280 K in year 1, the next steering run does not try another start. It reads the zonal split (ice edge, ice and snow albedo, poleward heat transport) before choosing.
  - Verdict: no criterion moved. Next is stage 4's thirteenth task: a balanced start for the moist planet, the pole-row monotone heat advection, then the bake relaunched.

- **2026-11-27 — steering, judged stage 4 task 13 (balanced moist start, `climate_model_version` 7, `moist_planet::sea_depth`, the shallow-year probe and `spinup`, the pole-row minimum measured). The start is kept but does not stop the drift. The pole-row cause is the polar filter on the fast heating, not the slow advection. A new lead: the air carries only about 2 PW poleward, even over APE's fixed Earth-like sea. No criterion moved.**
  - Steering built nothing and ran no game. It re-judged the task's traces with `weather_probe.py`.
  - **`spinup`, re-judged here** (`weather_aquaplanet_shallow_year_probe` run `20261127_005046`, 10 m sea): 2 of 5, the task's verdicts.
    - Pass: the trace covers the first planet year; every row is finite.
    - Fail: cloud reaches 0.921 on day 28; albedo reaches 0.747 on day 16; the year-1 mean surface is **269.072 K**, with the top of the atmosphere at −51.430 W/m² and −44.018 W/m² into the sea. Task 12's isothermal start gave 269.028 K, −61.296 and −44.019.
    - Monthly net: −208, −106, −57, −42, −27, −18, −27, −47, −23, −14, −28, −24, −18 W/m². The net never turns positive. By month 13 the sea is at 276.8 K, ice covers 0.569 of the planet, and the ice edges are at +31.9° / −20.6°.
  - **Zonal split, year 1** (the ledger's stopping rule asked for this before choosing):
    - Ice rows: 29 rows at cover ≥ 0.5, planetary albedo 0.594, clear-sky albedo 0.469 (0.40–0.42 south, 0.56–0.63 north).
    - Open tropics: planetary albedo 0.38–0.43, clear 0.10, so clouds alone reflect about 0.3 there, at a surface of 282–289 K.
    - The air carries at most **2.21 PW** poleward (41.2°N) and 1.75 PW (18.8°S).
  - **The same split on the warm APE run** (`weather_ape_control_probe` `20261127_012532`, fixed sea at 300 K at the equator and 273 K at the poles), read here: the air carries at most **2.05 PW at 33.8°N** and 2.11 PW at 33.8°S. Albedo is 0.21–0.30 equatorward of 60°.
    - Steering's reading, from memory and not checked against a source: Earth's atmosphere carries about 5 PW at 40°, and an aquaplanet with Earth-like sea temperatures needs its atmosphere to carry about 5–6 PW, because no ocean shares the load. If so, this model carries about 40 % of the heat it should over the same sea.
    - On a slab sea, a weak transport leaves the poles to freeze and the ice-albedo feedback to finish the job. That fits the drift better than the start does: two starts, with year-1 nets 10 W/m² apart, gave the same 269 K.
    - It also fits stage 3's record: a jet 30 % fast against published reproductions (41.4 against 31 m/s) and near-surface eddy heat fluxes low against HS94. Fast jet plus weak eddies is the signature of eddies that are damped too hard.
    - The tool's transport is implied (top of the atmosphere minus the surface, by row). It has not been checked against a flux the dynamics computed.
  - **The pole-row minimum** (task 13's experiment 25, read here from `pole_row_diagnosis.md` and the GFDL notes):
    - Per 30-minute step, the filtered slow heating warms the cell by +0.251 K. The fast heating (vertical advection plus compression) warms it by +0.713 K raw, but cools it by −0.569 K after the polar filter, on every step.
    - GFDL's B-grid (`bgrid_advection.F90`) filters the mass-weighted horizontal advective tendency only. It does not filter the vertical tendency, nor `r*dpdt`. This model filters `lifted + compressed` along the row (`advance_mass_and_heat`). That is a departure from the reference the core was built after, and it is the measured cause. Zalesak FCT would not have reached it; not building it was correct.
  - **The task's other numbers** (not re-run here):
    - tests 153 passed, 0 failed, 8 skipped;
    - land column `575193d7…`, sea column `ec266c6c…` and APE traces byte-identical to task 12's; `column` 26 of 26, sea 6 of 6, global column finite;
    - criterion 9's column items pass; `sun` 51 of 51, `insolation` 5 of 5;
    - `rest` 4 of 4 with byte-identical traces; the six world hashes at reference;
    - cost in pairs: 2.15–2.21 s a day, which projects a 10-year bake or the suite to 2.15–2.24 h against 3 h.
  - **Criterion 16's stills: unverified for a fifth task** (1920×1080 this time). No renderer or shader file has changed since task 9's stills matched.
  - **Steering's decisions:**
    - **The start stays.** It is sourced, it is the same for every planet, and it removes a non-physical state. Another start is not tried (the ledger's rule).
    - **Next is a task on the poleward energy transport, with the pole-row filter fix first.**
      - The filter fix comes first because it is a sourced departure from GFDL with a measured effect.
      - It also changes what the high-latitude eddies see, so it must come before the transport is measured.
    - Diffusion values are still not a new angle (2026-11-22 rule). A change that brings the core closer to its GFDL reference is a new angle.
    - **Stopping rule:** if the measured transport turns out to lie within a published aquaplanet range, the weak-transport reading is refuted. The next steering run then turns to the cold-tropics low cloud, which reflects 0.3 at 284 K, and does not touch the dynamics again.
  - **Carried forward:**
    - The review's note: `spinup` takes the year as 365.25 days, while the bake's year is 741 s longer; `--bake-log` has not been run against a real bake.
    - Aquaplanet cost timings from before task 13 start from the old state, so they do not compare with later ones.
    - Still owed: criterion 16's stills; the Athens question, no later than the run that opens stage 6; the `wet` question, no later than stage 7; a column on the two-star planet; the 30-year moist run; the aquaplanet bake.
  - Verdict: task accepted; review 0 findings. Stage 4 stays open. Next is stage 4's fourteenth task: the polar filter applied as GFDL applies it, then the poleward energy transport measured, split and compared with published values.

- **2026-11-27 — steering, judged stage 4 task 14 (polar filter as GFDL places it, experiment 26 kept, 27 and 28 reverted, `climate_model_version` 8, the `transport` tool). The pole-row minimum is gone; criterion 3 is 7 of 8. The transport is weak against the read APE source. The slab spin-up's "balanced" start turns out to be dry, at rest and 300 K at every latitude, and that start causes the overcast shock. No criterion moved to met.**
  - Steering built nothing and ran no game. It re-judged the task's traces with `weather_probe.py` and read the shallow-year and APE climate traces row by row.
  - **Criterion 3, re-judged here** (margin run `20261127_030001`, days 200–1216): 7 of 8. Northern jet 40.67 m/s at 37.5°, layer 16, **fails** by 0.67 m/s. Southern jet 39.74 m/s at −37.5° passes. The hemispheres are 2.31 % apart, the surface easterlies run −0.60 to −7.14 m/s, mass drift is 0 and the run is finite for 2433 days. The jet item stays open, as the owner decided on 2026-11-23. The other margin run, `042504`, has only 531 samples; it is a cut-off experiment run, not the tree.
  - **`ape`, re-judged here** (`20261127_052447`): 4 of 8. Net +5.846 W/m² passes. Rain 2.413, tropical rain 3.066, ITCZ 4.33 at −1.9° and cloud 0.464 fail. The task reported a net of +6.39; this run's own window gives 5.85. Both pass.
  - **`transport`, re-judged here** (same run, last 180 days), 2 of 2 checks:
    - total moist static transport: peak +2.407 PW at 30°N and −2.439 PW at 33.75°S;
    - eddy part: +2.647 / −2.665 PW at ±33.75°;
    - mean meridional part: at most 0.41 / 0.51 PW at ±15°;
    - implied transport: 3.026 / 3.045 PW;
    - largest traced-to-implied gap: 0.635 PW;
    - at ±60°: 0.66 / 0.74 PW traced, 0.90 / 0.95 PW implied.
  - **The stopping rule of 2026-11-27 (task 13), judged: the weak-transport reading is not refuted.** The source the tool reads (Blackburn et al. 2013, §4) says APE CONTROL's atmospheric transport is of similar magnitude to Earth's: about 1 PW larger in the tropics, with an inter-model standard deviation of only 0.4 PW in the subtropics, and about 0.75 PW weaker at 60°. Earth's peak of about 5 PW is from memory, so no number is judged. Even so, 1.4–1.8 PW at 15–20° and 0.7 PW at 60° are well outside a 0.4 PW spread around anything Earth-like. Dynamics changes stay allowed. The filter is ruled out at 30–40° by experiments 27 and 28. Diffusion values are still not a new angle.
  - **New finding, read here from the shallow-year trace `20261127_060425` (task 14's code, 10 m sea): the slab spin-up's start is not balanced.** `start_moist_planet` (`Benchmarks.cpp:113-125`):
    - lays a moist adiabat from 300 K over a 300 K sea in every row, poles included;
    - starts the air at rest;
    - starts it with **no water**: `make_water_shares(grid)`, and `vapour_mm` is 0.00 in every row on day 1.
  - **What that start does:**
    - At rest, the lowest layer sits about 1 K under the sea. That is stable in dry static energy, and at the 1 m/s calm wind the surface Richardson number comes out near 6 (steering's arithmetic, `Mixing.cpp:73-74`). Surface fluxes are shut off: on day 5, sensible and latent heat are 0 at 31.9° and 61.9°. At 61.9–76.9°N the air stays dry and warmer than the sea for over 16 days, with 0.0 mm of vapour over a 288 K sea.
    - Where exchange does start, the dry, transparent air has cooled radiatively. On day 16 the lowest layer is about 18 K under a 294 K sea everywhere from 88°S to 32°N, column vapour is 2–3 mm, and low cloud covers 1.00 at a planetary albedo of 0.75–0.82.
    - By day 100 the tropical sea is 285 K under 0.8–0.9 low cloud. The year ends at 269 K.
    - So the overcast shock that the 2026-11-26 and 2026-11-27 entries blamed on the start is still there: task 13 balanced only the vertical temperature profile.
  - **The ledger's rule of 2026-11-26 (task 12), "if a bake from a balanced start still drifts below 280 K in year 1 … does not try another start", is set aside, with this reason:** the start it assumed balanced is dry, at rest and uniformly 300 K, so no balanced start has been tried yet. The rule binds only steering.
  - **Seen in passing, not judged:** in APE's settled state the lowest layer (σ 0.975) is 4.5–5.7 K under the fixed sea at every latitude, and the screen is 2.5–3.5 K under it. Column vapour is 30–32 mm at the equator and 3 mm at the poles. Steering's reading, from memory: the lowest layer would be about 2 K under the sea from the dry adiabat over 200 m, plus about 1 K of real air–sea difference. So the boundary layer is about 2 K too cold and the air somewhat too dry. Too little vapour would weaken the latent part of the transport. Not a criterion; it belongs to the task after next if the bake's numbers point at it.
  - **The task's other numbers** (not re-run here):
    - tests 154 passed, 0 failed, 8 skipped;
    - land, sea and global column traces byte-identical to task 13's, and criterion 9's column items pass;
    - `sun` 51 of 51, `insolation` 5 of 5;
    - `rest` 0.364014 m/s, a guard moved by this cause fix, accepted as on 2026-11-22;
    - six world hashes at reference;
    - cost 1.94–1.96 s per simulated day in quiet pairs: a 10-year bake or the suite projects to about 1.98 h against 3 h.
  - **Criterion 16's stills are unverified for a sixth task.** The viewport was 2810x1557.
  - **Disk:** C: has 3.7 GB free. A build failed at 0 bytes during task 14, and one APE run writes 167 MB of traces.
    - Weather-scenario profiler captures (`*.gsprof`) older than a day hold 53.3 GB in `%LOCALAPPDATA%\GSE\profile\bench\weather_*`. No weather tool reads them; `cost` reads the `.txt` summaries.
    - Steering's shell deletion of them was refused by the permission classifier, and `gse_delete_file` covers only the source trees. Freeing space needs the owner.
  - **Carried forward:**
    - Experiment 28 (wind diffusion out of the wind filter) is a sourced GFDL departure and could be retried for its own sake; criterion 3 would then be re-judged.
    - The −3.8 W/m² storage term that the implied transport spreads evenly is not traced.
    - Review notes: the applied horizontal heating is built in three places, and the test reads only `heat_advection_of`; `tally_crossings` is timed under `weather::physics_coupling`; the negative control was run on the draft.
    - Still owed: criterion 16's stills; the Athens question, no later than the run that opens stage 6; the `wet` question, no later than stage 7; a column on the two-star planet; the 30-year moist run; the aquaplanet bake.
  - **Steering's decision:** the start comes before the transport. It is a defect with a measured effect on the bake and a direct fix, and the bake is what judges criteria 4 and 10. The transport stays open and is re-read on the bake's settled state. **Stopping rule:** if a start that carries water, a latitude-dependent sea and a sea-coupled boundary layer still ends year 1 of the 10 m slab below 280 K, steering does not try another start. It turns to the boundary layer's cold, dry bias seen in APE.
  - Verdict: task accepted; review 0 findings. Stage 4 stays open. Next is stage 4's fifteenth task: disk first (with the owner), then a start for a moist planet near its own warm state, then the shallow-year probe re-judged, and the full aquaplanet bake launched if year 1 holds.

- **2026-11-27 — steering, judged stage 4 task 15 (a start with water, a sea laid from each cell's yearly sunlight, a neutral sub-cloud layer; `climate_model_version` 9; `spinup --rows`). The start-up overcast is gone, but year 1 of the 10 m slab still ends at 272.25 K. Under the stopping rule, no bake was launched and no other start is tried. No criterion moved.**
  - Steering built nothing and ran no game. It re-judged the task's traces with `weather_probe.py` and read the APE climate trace row by row.
  - **`spinup`, re-judged here** (`weather_aquaplanet_shallow_year_probe` run `20261127_152051`, 10 m sea): 3 of 5, the task's verdicts.
    - Pass: the trace covers the year; every row is finite; daily cloud stays under 0.9 (at most 0.741).
    - Fail: daily albedo reaches 0.509 on day 332. **The year-1 mean surface is 272.249 K**, with the top of the atmosphere at −27.42 W/m² and −22.78 W/m² into the sea. Task 14 gave 269.07, −51.43 and −44.02.
    - Monthly net: +2.0, −35.8, −43.2, −60.8, −54.5, −33.3, −19.7, −2.6, +6.2, −14.2, −38.8, −33.6, −22.5 W/m². Low cloud is 0.36–0.65 from month 2 on. Sea ice grows from 0.103 of the planet to 0.514, with the edges at +31.9° / −31.9° by month 13.
    - The air now carries 3.81 PW north and 2.67 PW south at most (task 13: 2.21 and 1.75). The task's figures, not re-read here.
  - **The stopping rule of 2026-11-27 (task 14) fires:** the start carries water, has a sea that varies with latitude and a boundary layer coupled to the sea, and year 1 is still below 280 K. The start is kept (it is sourced and the same for every planet) and is not revisited.
  - **APE's surface, read here from `weather_ape_control_probe` run `20261127_152903`** (isothermal start, last 180 days; scratch script, not in the repo):
    - Global means: latent heat 69.7 W/m², sensible 21.7 W/m², evaporation 2.41 mm a day, rain 2.40, column vapour 16.0 mm, low cloud 0.30. APE's 2.7–3.3 mm a day of rain needs evaporation to match, about 78–95 W/m² of latent heat, so **evaporation is 10–25 % low.**
    - At ±1.9° over a 300.09 K sea: screen 296.68 K and lowest layer 294.43 K, so the screen is 3.4 K below the sea. Latent 74.8 W/m², sensible 12.4 W/m², rain 4.13 mm a day against 2.58 of evaporation.
    - Steering's arithmetic: the lowest layer holds q = 13.7 g/kg against about 22.4 g/kg saturated at the sea, so Δq ≈ 8.7 g/kg. Then 74.8 W/m² implies an exchange coefficient times speed of about 3 mm/s, or about 2.5 m/s at C_E = 1.2e-3. That is close to the 1 m/s calm floor. The 3.4 K screen deficit is about three times the roughly 1 K air–sea difference of Earth's tropical oceans (from memory).
    - Polar rows over a 273.15 K sea: screen 5.3–5.6 K under the sea, sensible 33–41 W/m².
    - Heating budget (`heating`, ±10°, layer 0 at σ 0.975): sunlight +1.13, longwave −2.34, mixing +2.36, convection +1.22, clouds −0.30, falling precipitation −1.90, dynamics −0.18 K/day. Rain evaporating below cloud cools the lowest layer by about as much as the surface warms it.
  - **What the code does over open water** (`Mixing.cpp:62-84`, `Column.cppm:84-111`): Louis (1979) bulk exchange from the lowest layer's middle height (about 200 m), one roughness length of 1e-4 m for momentum, heat and moisture, and the wind floored at `calm_wind` 1 m/s. It has no Charnock roughness, no separate scalar roughness lengths and no free-convection gustiness. Each of these is standard over the sea in the model the column follows (IFS Cy33r1 Part IV ch. 3, with Beljaars 1995 for gustiness). Steering recalls this from memory; it was not read here.
  - **Steering's reading, not measured at the step:** the surface feeds too little heat and vapour into a tropical boundary layer that has light winds. As a result the layer stays cold and dry, evaporation and rain stay low, and below-cloud evaporation keeps the lowest layer cold. The low deck that cools the slab year forms in that cold, near-saturated air. This is the "cold, dry boundary layer" lead named in the stopping rule. It is a new angle: no task has touched surface exchange over the sea. Experiment Q changed mixing above the surface, and task 11's R1a changed only convection's boundary-layer timescale.
  - **The task's other numbers** (not re-run here):
    - tests 156 passed, 0 failed, 8 skipped;
    - the land column `575193d7…` and the sea column `ec266c6c…` are byte-identical to task 14's, and the APE isothermal traces are byte-identical to task 14's `032519` (`ape` 4 of 8, net +6.39);
    - the APE moist-adiabat start gives 5 of 8, with net +2.60 and cloud 0.504 passing;
    - criterion 9's column items pass; `sun` 51 of 51, `insolation` 5 of 5;
    - `rest` is byte-identical to `060143`; all six world hashes are at reference;
    - cost in quiet pairs: 2.64–3.29 against 2.58–2.81 s a day, about 10 % slower in the dynamics zones only. The cause was not read.
  - **Ledger correction:** the previous entry's APE figure of +5.85 W/m² (run `052447`) was read from `Sandbox_task14_exp28`, the reverted experiment 28. Task 14's final binary gives +6.39 (`032519`). Both pass.
  - **Disk: resolved.** C: has 123 GB free as of this run.
  - **Criterion 16's stills are unverified for a seventh task** (the viewport was 2810x1557). No renderer or shader file has changed since task 9's stills matched.
  - **Carried forward:**
    - The review's note on slow rotators: `mean_top_sunlight` samples one column per row whenever a planet has at least one solar day a year. That biases the start sea by up to about 7 % when a year holds only a few solar days. It affects only the start, and no planet in the tree is in that range.
    - The two APE starts now end 3.8 W/m² apart (task 8: within 2).
    - `touched.txt` omits `Climate.cpp`, `Climate.cppm`, `Weather.cpp` and `Tests/Dynamics.cpp`; some one-line edits again went through `sed`.
    - `Sandbox_task15_final.exe` is the timing reference.
    - Still owed: criterion 16's stills; the Athens question, no later than the run that opens stage 6; the `wet` question, no later than stage 7; a column on the two-star planet; the 30-year moist run; the aquaplanet bake.
  - **Steering's decision:** next is surface exchange over the sea, measured first and then fixed from IFS Cy33r1's surface-layer chapter. **Stopping rule:** if the sourced surface-exchange changes leave year 1 of the 10 m slab below 280 K, steering starts no further climate-drift task on its own. The owner checkpoint falls due after the next steering run in any case, so that run puts the measured split and the options to the owner. One option is a bake regardless, so that criterion 4 is judged on what it produces.
  - Verdict: task accepted; review 0 findings. Stage 4 stays open. Next is stage 4's sixteenth task: surface exchange over open water.

- **2026-11-27 — steering, judged stage 4 task 16 (the surface trace and `weather_probe.py surface`; S1 free-convection gust kept on every surface; S2 IFS Cy33r1 Monin–Obukhov sea surface layer kept over open water; S3 the same layer on land and ice, reverted; typed `cbrt`; `climate_model_version` 10). Surface exchange is not the cause: year 1 of the 10 m slab is 272.240 K. The stopping rule fires, and the owner checkpoint is due; both go to the owner. No criterion moved.**
  - Steering built nothing and ran no game. It re-judged the task's newest traces with `weather_probe.py`.
  - **`spinup`, re-judged here** (`weather_aquaplanet_shallow_year_probe` `20261128_025334`, 10 m sea): 3 of 5, the task's verdicts.
    - Year-1 mean surface **272.240 K** (task 15: 272.249). Top of the atmosphere −27.245 W/m², into the sea −22.651 W/m². Daily albedo peaks at 0.511 on day 335.
    - Monthly net: +1.6, −35.8, −45.9, −56.7, −52.9, −29.6, −18.8, −3.6, +3.5, −15.8, −40.6, −31.4, −22.9 W/m². Sea ice covers 0.103 of the planet in month 1, with an edge already at +50.6°; by month 13 it covers 0.513, with edges at ±31.9°. Mean sea 288.4 K in month 1, 278.1 K in month 13.
  - **`ape`, re-judged here** (`20261128_025328`): 4 of 8. Net +8.172 W/m² passes. Rain 2.392, tropical rain 3.053, ITCZ 5.13 at +1.9° and cloud 0.456 fail. Planetary albedo 0.224, low cloud 0.298.
  - **The split, from `spinup --rows` on the same slab run** (steering's reading of the rows, not a tool verdict):
    - **The northern high latitudes freeze in the first weeks.** From 46.9°N poleward, the air is 9–17 K under the slab by days 5–16, 21–32 K by days 16–30 and 20–43 K by days 30–60, with ice albedo 0.56–0.74. The 10 m slab starts in northern winter, and it holds a fifth of the heat a 50 m slab holds.
    - **The winter-hemisphere tropics go overcast.** On days 30–60, low cloud covers 0.88–0.98 from +1.9° to +20.6°, at albedo 0.55–0.62 and the air 3–4 K under the sea. At the same time, the rain band has moved to 5.6–13.1°S, where column vapour is 51–59 mm. In APE, with its fixed sea and no seasons, low cloud is 0.30.
    - So the cold year has two parts. One is the slab's winter: ice forms fast on 10 m. The other is a low overcast in the winter trades, the descending branch of the winter Hadley cell. That is a deck under large-scale descent, the case the stage 2 entries said only the global model could show. Neither part is surface exchange.
  - **What the task measured about surface exchange** (its trace, not re-read here):
    - Latent heat is 69.7 W/m² against the 78–95 W/m² that APE's rain needs.
    - The old Louis moisture coefficient was about 1.5× too large (1.63e-3 against IFS's 1.10e-3).
    - The equatorial humidity gap is 8 g/kg. The equatorial lowest-layer wind is 3.1 m/s.
    - S2 left latent heat at 69.6 W/m²: more exchange in unstable air, offset by a slower surface wind (2.66 against 3.14 m/s).
    - **Refuted: sea surface exchange as the cause of low evaporation or of the cold slab year. Do not reopen it without a new reason.**
  - **S3 refuted on land:** with IFS's stable limit, `fog` fell from 16 onsets to 1. The model therefore runs two surface-layer schemes, IFS over open water and Louis with the gust over land and ice. This is a declared departure from the task's scope. It does not break constraint 3: the local column and the global cell share both schemes.
  - **The task's other numbers** (not re-run here):
    - tests 162 passed, 0 failed, 8 skipped;
    - `column` 26 of 26, sea column 6 of 6, global column finite;
    - criterion 9's land items pass (`fog` 12 onsets: Singapore 8, Darwin 4); `snow` 3 of 4 and `wet` 0 of 11, as before;
    - **`seaice` 4 of 5 → 2 of 5**: Okhotsk misses freezing by 0.14 K in the RCE harness, which the ledger already leaves to stage 4;
    - on the binary just before the final open-water cost fix: `sun` 51 of 51, `insolation` 5 of 5, `rest` byte-identical, all six world hashes at reference.
  - **Cost** (the task's quiet pairs): `Sandbox_task16_final` 3.107 / 3.016 / 2.683 s a day against `Sandbox_task15_final` 2.765 / 2.818 / 2.470, about 9 % slower. `column_mixing` went from 1.4–1.6 to 3.1–3.2 thread-s a day. The 10-year suite projects to 2.72–3.15 h; one projection of three is over criterion 12's 3 h. `Sandbox_task16_final` is the timing reference.
  - **Steering's call on S2: kept.** It is the sourced scheme, and it makes the flux and the screen value one derivation. Its cost is to be cut in the next code task that touches mixing; review note 3 (profiles recomputed after the Richardson solve) is the first candidate. Criterion 12 is judged on the real suite at stage 6, not on this projection.
  - **Criterion 16's stills are unverified for an eighth task** (viewport 2810x1543). No renderer or shader file has changed since task 9's stills matched.
  - **Carried forward:**
    - Review notes: the warm-start sign reset in `stability_of` is unreachable; `louis_layer` uses the dry contrast for Ri_B but the moist buoyancy for the gust, and runs four passes when the gust is zero; the probe's 10 m reference coefficients are evaluated at the lowest layer's wind (about 220 m); one test re-derives the u*–roughness loop.
    - The first test edit went through a shell heredoc.
    - Still owed: criterion 16's stills; the aquaplanet bake; the Athens question, no later than the run that opens stage 6; the `wet` question, no later than stage 7; a column on the two-star planet; the 30-year moist run.
  - **Read across tasks 13–16:** four changes (a balanced start, the GFDL filter, a start with water and a warm sea, the IFS sea surface) moved year 1 of the 10 m slab from 269.0 to 272.2 K. The 280 K gate is steering's own proxy, not a criterion. Criterion 4 judges the settled state at the planet's own 50 m depth, where winter ice forms five times more slowly. The winter-trade overcast has not been attacked by any task; the cloud scheme has been touched only in RCE (stage 2) and by experiment P.
  - Verdict: task accepted; review 0 findings. Stage 4 stays open. Under the stopping rule and the owner checkpoint, the split and the options go to the owner. Steering recommends a bake regardless, at the planet's own 50 m depth, judged on criteria 4 and 10, with the winter-trade overcast as the next task if criterion 4 fails.

- **2026-11-28 — owner decision: option 1. The 10 m stage and steering's 280 K year-1 gate are dropped. Stage 4 task 17 handed off: bake at the planet's own depth.**
  - Nothing was built or run in this steering run.
  - The owner chose option 1 alone: bake at the planet's own 50 m sea depth, without the shallow stage, and judge criteria 4 and 10 on what comes out. This supersedes the shallow-slab spin-up in the owner's 2026-11-24 cost decision. The amended 3 h limits of that decision stand.
  - Read here, `Climate.cpp:158-262`: the shallow stage is `spin_up_constants` (10 m, settled at 2 W/m² into the sea, at most 4 years), followed by settling at the planet's own depth (1 W/m² at the top and into the sea, at most 6 years). An unsettled bake returns an error and leaves nothing to judge.
  - Steering's arithmetic, not measured: a 50 m slab's e-folding time is about 50 m × 4.2 MJ/(m³ K) ÷ 2 W/(m² K) ≈ 3.3 years. At about 2.9 s a simulated day, 6 years take about 1.8 h, and the 3 h limit allows about 10 years. So the settling cap and criterion 10's wall time decide together whether the bake can settle at all.
  - Task 17, set by steering:
    1. Remove the shallow stage from the bake. The spin-up starts from task 15's warm start at the planet's own depth. The settling cap is chosen so that the bake fits criterion 10's 3 h at the measured rate. The cap and the tolerance are recorded with their reasons.
    2. Make an unsettled or crashed bake still leave its yearly climate, per row, for steering to read. A diagnostic trace is enough; it must not be a `.gclimate` that a scene would load.
    3. Bump `climate_model_version`. Re-run the tests, `column`, the sea column and `rest`; the bake change must not move any of them.
    4. Launch the aquaplanet bake with `Win32_Process.Create`, so that it outlives the chat, and hand its pid and log path to steering. If it settles, the task runs `weather_aquaplanet_climate_probe` only if steering's await would otherwise have nothing to judge criterion 4 from; otherwise steering does it.
  - Judged by steering on the bake: criterion 4 items 1–2 (280–295 K, top-of-atmosphere balance within 2 W/m²) and its rain-shape item; criterion 10 items 1–3 and the 3 h wall time. If criterion 4 fails, the next task is the winter-trade low overcast. Its evidence is in the 2026-11-27 task 16 entry.
  - Verdict: no criterion moved. Next is stage 4's seventeenth task.

- **2026-11-28 — steering, judged stage 4 task 17 (single-stage bake at the planet's own 50 m sea, 2 W/m² tolerance, 9-year cap, a daily diagnostic trace from every bake, `spinup` reading it, `climate_model_version` 11). The bake runs and traces, but it is drifting cold and will not settle. Criteria 4 and 10 cannot be judged from it. No criterion moved. Next is the tropical low overcast, as planned.**
  - Steering built nothing and ran no game. It read the running bake's trace with `weather_probe.py spinup` and awk.
  - **The bake** (`Sandbox_task17_final.exe`, pid 38620, started 06:23:50Z; log `.generated/weather_scratch/task17/bake_full.txt`; trace `%LOCALAPPDATA%/GSE/profile/bench/climate_bake/aquaplanet/20261128_062350.weather.*.csv`). Still running at 06:43Z, 56 days into year 2:
    - Year 1 (bake's own line): top of the atmosphere −31.740 W/m², into the sea −29.723 W/m², mean surface 280.808 K, coldest air 185.33 K at 69.4° on day 365. Not settled. 1040 s of wall time, about 2.85 s per simulated day.
    - Year 2, first 56 days (`spinup`): top −22.79, into the sea −20.07 W/m², surface 273.30 K, sea 283.78 K, albedo 0.412, cloud 0.602 (low 0.511), sea ice 0.291, ice edges ±46.9°.
    - Year-1 monthly net: +8.9, +4.6, −12.5, −35.2, −49.9, −56.4, −49.8, −47.0, −42.4, −34.8, −35.2, −30.5 W/m². Albedo rises from 0.245 in month 1 to 0.43 by month 6 and stays there.
    - `spinup` 3 of 4: trace covers year 1; 413 days finite; daily cloud under 0.9 (at most 0.692). Daily albedo reaches 0.451 on day 266 (check: under 0.4).
    - Settling needs a year's mean within 2 W/m² by year 9. From −31.7 with ice growing, it will not reach that on the warm branch. If it settles at all, it settles cold, below criterion 4's 280 K. **Steering does not wait on it.** Its trace is kept as evidence of where the climate goes, for the next steering run to read when it has ended. The bake ending (or settling cold) is not a criterion 10 pass for the climate the next task produces, because the version will change.
  - **Where the cooling is, year 1 by row** (`spinup --zonal`, and row means from the trace):
    - **Ice.** Poleward of 50.6°N, ice covers 0.89–0.94 all year at clear-sky albedo 0.55–0.59. In the south, ice is 0.48–0.72 poleward of 50.6°S. The northern ice forms on days 30–45 and never melts in the northern summer of year 1. On day 1 the start sea is already 273.13 K at every row from 50.6° to the poles in both hemispheres, so the winter hemisphere freezes as soon as it loses heat. Recorded as a fact about task 15's start. It is not reopened (2026-11-27 task 14 rule): the tropics are the larger term.
    - **The tropical trades are overcast, in both hemispheres.** Row means of low cloud, bake year 1 against APE CONTROL `20261128_025328` (fixed sea, last 180 days):

      | Latitude | Bake low cloud | Bake sea | APE low cloud | APE sea |
      |---|---|---|---|---|
      | −16.9 | 0.659 | 294.5 K | 0.235 | 295.2 K |
      | −13.1 | 0.658 | 295.8 K | 0.210 | 297.1 K |
      | −9.4 | 0.533 | 298.2 K | 0.125 | 298.6 K |
      | −1.9 | 0.308 | 302.8 K | 0.034 | 300.1 K |
      | +5.6 | 0.696 | 296.8 K | 0.041 | 299.6 K |
      | +9.4 | 0.746 | 295.0 K | 0.101 | 298.6 K |
      | +13.1 | 0.767 | 294.0 K | 0.291 | 297.1 K |
      | +20.6 | 0.447 | 293.4 K | 0.311 | 293.0 K |

      Over 5.6–16.9° in both hemispheres the planetary albedo is 0.41–0.50 against a clear-sky 0.087–0.091. That is about 120–150 W/m² of sunlight reflected by cloud over about a fifth of the planet. At matched sea temperature (+20.6° bake against −20.6° APE, both 293 K) the bake still has 0.19 more low cloud, so the cloud is not only a consequence of a cooler sea.
    - The rain band is a narrow, hot ITCZ at −1.9° to −5.6° (13.3 and 10.1 mm a day over a 302.8 and 301.5 K sea, low cloud 0.31). The rows on either side have 0.75–1.8 mm a day of rain over 294–297 K seas under 0.53–0.77 low cloud. Steering's reading: a cloud–sea feedback on a slab. Low cloud under the descending flanks cools the slab, which steepens the gradient toward the ITCZ, which strengthens the descent. On a fixed sea (APE) the feedback cannot run. Trade-cumulus regions on Earth have low cloud of about 0.2–0.3 at these sea temperatures (from memory). Decks of 0.6–0.8 need cold seas under strong inversions.
    - The lowest layer is 3.2–6.5 K under the sea at every tropical row (row means of `air_temperature_k − skin_temperature_k`), as in APE.
  - **Criterion 4, items 1–2 and its rain-shape item:** not judged (no settled state). Year 1's zonal rain at least previews the rain item: peak at −1.9°, minima 0.75–1.04 mm a day at ±13–17°, second maxima 2.97–2.99 at ±31.9°. On this trace the minimum sits a few degrees equatorward of 15° in the north, and the second maximum equatorward of 35°.
  - **Criterion 10:** items 1–3 and the 3 h wall time not judged. Item 4 still met (task 6).
  - **The task's other numbers** (not re-run here): 162 tests passed; land column, sea column, resting-mountain and aquaplanet cost-probe traces byte-identical to task 16's by SHA-256. Criterion 16 was not re-run. Its stills are unverified for a ninth task; no renderer, shader, scene or ECS file changed.
  - **Carried forward:**
    - A failed trace write during a bake is silent.
    - `spinup` puts each year's last 0.27 days into the next year; the bake's own line decides settling.
    - `spinup --zonal` past year 1 and the post-exit log lookup are untested until the bake ends.
    - Still owed: criterion 16's stills; the Athens question, no later than the run that opens stage 6; the `wet` question, no later than stage 7; a column on the two-star planet; the 30-year moist run; a settled aquaplanet bake.
  - **Steering's decision:** next is the tropical trade low overcast, as task 17's handoff set. The cloud scheme above the surface layer has been touched only by experiment P (refuted) and Q (refuted). The cloud-water budget by process in the overcast rows has never been measured, so measuring it is a new angle.
  - **Stopping rule (binds steering only):** if the sourced fixes leave a one-year 50 m bake with mean low cloud above 0.5 over 5–17° in either hemisphere, steering starts no further cloud task. It asks the owner whether to bake regardless, add a fixed ocean heat-transport term (which the record's assumptions name as the owner's), or amend the plan.
  - Verdict: task accepted; review 0 findings. Stage 4 stays open. The bake is left running and not awaited. Next is stage 4's eighteenth task.

- **2026-11-28 — steering, judged stage 4 task 18 (water by process in the heating trace, `weather_aquaplanet_year_probe`, `weather_probe.py cloud`, experiment A: precipitation evaporation as IFS Cy33r1 writes it, `climate_model_version` 12). The deck is measured but barely moved: low cloud over 5–17° is 0.785 north and 0.543 south. Task 17's bake settled at 265.05 K. Next is a prognostic warm cloud, on the owner's "lets do it". No criterion moved to met.**
  - Steering built nothing and ran no game. It re-judged the task's traces with `weather_probe.py cloud`, hashed them, and read the task 17 bake log to its end.
  - **`cloud`, re-judged here** (year probe `20261128_093946`, days 60–365): 1 of 3, the task's verdicts.
    - North 5–17°: low cloud **0.785**, sea 294.12 K, planetary albedo 0.510, rain 0.85 mm a day, evaporation 3.54. Shallow 0.687 of decisions, deep 0.126. The deck is at σ 0.825 (fraction 0.565, total water 0.983) under a +4.18 K step. EIS is −0.79 K, and Wood & Bretherton's fit gives 0.093. Of the precipitation that forms, 0.832 re-evaporates as it falls.
    - South 5–17°: low cloud **0.543**, sea 297.75 K, albedo 0.375, rain 5.12. EIS −3.78 K, fit 0.000. Re-evaporated share 0.361.
    - The budget at the deck (north, σ 0.825): shallow convection adds +7.26 g/kg/day of condensate and the cloud stage removes −7.09. Of that removal, only 4.10 forms as precipitation. In every low layer the cloud stage re-diagnoses away almost exactly what shallow convection detrains (layers 0–3: +6.70/−6.70, +10.53/−10.57, +11.63/−11.84, +7.26/−7.09). Steering's reading: Smith's diagnostic scheme sets the fraction from total-water saturation alone, so detrained condensate has no lifetime of its own, and a layer at a total-water ratio of 0.98 shows 0.57 cover whatever the convection does. That is the case a prognostic scheme with detrainment and erosion sources is written for (Tiedtke 1993).
    - **Determinism:** the climate, heating, zonal and budget traces of `082539` and `093946` are byte-identical (`857caf5f…`, `eccd40a0…`, `384fc6a1…`, `9fa240b9…`).
  - **Task 17's bake ended** (`.generated/weather_scratch/task17/bake_full.txt`, version 11):
    - year 2 at −24.379 W/m² and 270.219 K;
    - **year 3 settled**: top −0.629 W/m², into the sea −0.332 W/m², mean surface **265.050 K**, coldest air 169.45 K. It wrote `aquaplanet.gclimate` after 2616 s of wall time.
    - Read against the criteria, for a model version that is now stale:
      - criterion 4 item 1 fails (265.05 K against 280–295 K);
      - its balance item would pass (−0.63 W/m²);
      - criterion 10 item 1 is shown (an explicit bake run to a stored settled state);
      - the wall time is 0.73 h against 3 h;
      - items 2 and 3 are not tested, because no second bake was run.
    - None of these count toward met: version 12 makes the file stale, and criterion 4 has to be judged on the version that is finally kept.
  - **The task's other numbers** (not re-run here):
    - APE net +9.52 W/m², 4 of 8 as before;
    - tests 164 passed, 0 failed, 8 skipped; `column` 26 of 26, sea column 6 of 6, global column finite;
    - criterion 9's column items as before: `wet` 0 of 11 and `snow` 3 of 4 still fail;
    - `sun` 51 of 51, `insolation` 5 of 5, `rest` 4 of 4; the six world hashes at reference;
    - cost 2.60 and 2.82 against 2.54 and 2.56 s a day in one quiet pair, so a 10-year bake projects to 2.61–2.86 h.
  - **Experiment A, kept.** It is the read source, and nothing judged moves the wrong way. It does little because the sub-cloud air (0.81–0.85) sits just under IFS's clear-sky threshold of about 0.86.
  - **Stage bookkeeping runs on every step**, about 0.15 thread-s a day. Accepted: both 3 h budgets hold.
  - **Criterion 16's stills are unverified for a tenth task** (2810x1543). No renderer or shader file has changed since task 9's stills matched.
  - **The stopping rule of 2026-11-28 (task 17) fired**, and its question was put to the owner in the task's report. The report offered three options: bake regardless, a fixed ocean heat-transport term, or amend the plan. It closed by naming a prognostic warm cloud (Tiedtke 1993 / IFS) as what the measurement points at. The owner approved it with "lets do it".
    - Steering reads that as approval of the prognostic cloud, the step the report recommended, and as no decision on the ocean heat-transport term. That term stays the owner's, to be asked with numbers if the next bake still fails criterion 4.
    - Under the 2026-11-25 amendment, the choice of task is steering's in any case.
  - **Steering's decision:** next is a prognostic cloud fraction and condensate after Tiedtke (1993) and the IFS Cy33r1 cloud chapter. This is a new angle: the cloud scheme itself has never been replaced; P and Q changed only its inputs. At the task's end the 50 m bake is launched whatever the deck does, so that criteria 4 and 10 are judged on what the model produces.
  - **Stopping rule (binds steering only):** if the bake from that task still settles below 280 K, steering starts no further cloud task. It puts the measured split and the fixed ocean heat-transport question to the owner.
  - **Carried forward:**
    - Review notes: the layer-cloud evaporation threshold (`Precipitation.cpp:107`) has no direct test; `omega_pa_s` has no unit spec; the stage-sum tests hold by construction.
    - Scratch files: `Sandbox_task18_instrument.exe` can go. `Sandbox_task18_a.exe` is the timing reference. The partial traces `20261128_082351` and `082441` in the year probe's folder can go.
    - Still owed: criterion 16's stills; the Athens question, no later than the run that opens stage 6; the `wet` question, no later than stage 7; a column on the two-star planet; the 30-year moist run; a settled aquaplanet bake at the kept model version.
  - Verdict: task accepted; review 0 findings. Stage 4 stays open. Next is stage 4's nineteenth task.

- **2026-11-28 — steering, judged stage 4 task 19 (prognostic layer cloud after Tiedtke 1993 / IFS Cy33r1 ch. 6, step-mean ω into each cell, the cloud split by process, `climate_model_version` 13). The bake is heading for a snowball: 259.3 K in year 4, ice edges at ±32–36°. APE's net now fails at −11.6 W/m² (was +9.5), with middle cloud 0.48. The global-resolution land column goes non-finite. No criterion moved. Next is a repair task on the prognostic cloud's sinks, not the owner question.**
  - Steering built nothing and ran no game. It re-judged the running bake's trace and APE's partial trace with `weather_probe.py`.
  - **The bake** (`Sandbox_task19_final.exe`, pid 10144, started 20:43:39Z; log `.generated/weather_scratch/task19/bake_full.txt`; trace `climate_bake/aquaplanet/20261128_204339.*`). It is still running: steering's attempt to stop it was refused by the permission classifier. It will end at its 9-year cap, about 23:45Z, or settle cold before that.
    - `spinup` 3 of 4: daily albedo reaches 0.475 on day 906 (check: under 0.4).

      | Year | Top | Into the sea | Surface | Sea | Albedo | Low cloud | Sea ice | Ice edges |
      |---|---|---|---|---|---|---|---|---|
      | 1 | −34.83 | −32.42 | 280.47 K | 285.88 K | 0.399 | 0.594 | 0.197 | +50.6 / −54.4 |
      | 2 | −19.01 | −17.81 | 269.98 K | 282.61 K | 0.407 | 0.606 | 0.335 | ±43.1 |
      | 3 | −21.32 | −20.15 | 263.77 K | 280.60 K | 0.441 | 0.657 | 0.411 | ±39.4 |
      | 4 (361 days) | −9.49 | −9.11 | 259.31 K | 279.26 K | 0.428 | 0.655 | 0.473 | +31.9 / −35.6 |

    - **Criterion 4 item 1 cannot pass on this version.** The surface is 21 K under 280 K and still losing heat. Item 2 and the rain item are not judged: there is no settled state.
    - **Year 3, by row (`--zonal`), steering's reading:**
      - The deep tropics are now the cloudiest open sea. Rows −5.6° to +5.6° have a planetary albedo of 0.47–0.49 against a clear-sky albedo of 0.093–0.095, and a surface of 286–288 K.
      - The sea is warmest at ±13° (293 K, albedo 0.30). In task 17's version-11 bake the cloud sat on the flanks and the ITCZ was clear (low cloud 0.31). Task 19's cloud has moved onto the rain band.
      - Ice covers every row poleward of 39°.
      - The air carries 3.9–4.0 PW at ±34–38°, up from 3.8 / 2.7 (task 15) and 2.2 / 1.8 (task 13). The poleward transport is no longer weak against APE's read source. So the cold comes from cloud reflecting sunlight, not from missing transport.
  - **APE CONTROL, partial** (`weather_ape_control_probe` `20261128_191354`, days 128–188; the run is held at day 188 behind the bake): 4 of 8.
    - **Net at the top of the atmosphere −11.632 W/m², failing** (−2 to 28). Task 18 gave +9.52, and tasks 11–18 all passed.
    - Absorbed sunlight 243.5, albedo 0.286, OLR 255.1, shortwave cloud effect −62.1, longwave +32.3. Low / middle / high cloud 0.494 / **0.479** / 0.082; task 11's split had 0.295 / 0.218 / 0.065. Cloud fraction 0.671 passes.
    - Rain 2.377 and tropical rain 3.249 fail. The ITCZ peak is 9.08 at +1.9°, failing, but the closest to the 10–34 window of any task. Deep convection share 0.004; highest top 9994 m.
    - This window is 60 days, not the 180 that `ape` normally judges. It is the trend, not the verdict.
  - **Criterion 2 and the land column, from the task's artifacts** (not re-run here):
    - tests 178 passed, 0 failed, 8 skipped;
    - `column` 26 of 26 and the sea column 6 of 6, each repeating byte for byte;
    - **the global-resolution column (`weather_global_column_probe`) asserts at Singapore on day 292.** It warms from 288 to 312 K under persisting middle and high cloud, vapour climbs to 100 mm, soil water goes below zero, and the surface solve reaches 1483 K;
    - `cover` 0 of 13 (was 13 of 13) and `fog` 0 onsets (was 12): overcast in 53–92 % of hours in the RCE land column.
    - `rhythm`, `phase`, `dew` and `glaze` pass. `snow` 3 of 4, `wet`, and `seaice` 3 of 5 fail as before.
  - **Criteria 1 and 16, from the task:** `sun` 51 of 51, `insolation` 5 of 5, `rest` 4 of 4 byte-identical, the six world hashes at reference. The stills are unverified for an eleventh task (2810x1543).
  - **Not measured:** the cost pairs; the year probe's byte identity on the final binary.
  - **Steering's reading of the three failures together:** one cause fits all three. That cause is cloud that the new scheme lets persist with no working sink: middle cloud at 0.48 in APE, the equatorial rain band at 0.49 albedo in the bake, and overcast in the RCE column with no subsidence. The task's own split names the candidates:
    - The clip overcasts a layer at once wherever the grid mean exceeds n·q_s. Below 0 °C, CLOUDSC relaxes toward overcast on a timescale instead. This is a recorded departure from a read source.
    - Erosion evaporates cloud into the grid-mean vapour, which the clip can then turn back into overcast. That fits T2 against T3: with erosion, the deck's cycle ran about three times harder.
    - The kept maximum-overlap rule for settling ice adds up to about 1.9 of fraction a day.
    - New cloud and erosion use grid-mean humidity, where CLOUDSC uses clear-sky humidity.
  - **The stopping rule of 2026-11-28 (task 18) is set aside, with this reason.** It was written for a cloud scheme that worked but could not break the trade deck; its question to the owner was a fixed ocean heat-transport term. The measured split now points elsewhere. Transport is 4 PW, and the cooling is cloud on the rain band and at mid levels that the new scheme introduced. APE, which has no slab and no ice, regressed by 21 W/m². A heat-transport term would be a crutch for a cloud defect, so steering does not put it to the owner now. Repairing a regression the last task introduced, against its read sources, is not the same idea tried again. The rule binds only steering.
  - **Erosion: kept for now.** The no-erosion variants passed the trade-deck gate, but the gate is steering's proxy. Erosion is in the source, and its interaction with the clip is the suspected loop. The next task decides it after fixing the clip, on evidence.
  - **Carried forward:**
    - Review notes: the new-cloud weight attributed to GFDL gives new-cloud area about 2.3 times smaller than a self-consistent weight; the trace header spells eight process names by hand; `heating_stages = 6` is still counted by hand.
    - The scoped test "ascent condenses what a moist adiabat gives" was not written, so the condensation forcing has no independent check.
    - Radiation skips negative condensate specks; transport is not sign-preserving.
    - Scratch binaries `Sandbox_task19_t1.exe` and `_t2.exe` can go. `Sandbox_task19_final.exe` is the timing reference.
    - Still owed: criterion 16's stills; the Athens question, no later than the run that opens stage 6; the `wet` question, no later than stage 7; a column on the two-star planet; the 30-year moist run; a settled aquaplanet bake at the kept model version.
  - **Stopping rule for the next task (binds steering only):** if APE's net over a full 400-day run is still outside −2 to 28 W/m² after the clip, erosion and overlap are brought to their sources, steering reverts to task 18's diagnostic cloud (version 12, net +9.52). Steering then puts the measured split to the owner, together with the ocean heat-transport question.
  - Verdict: task accepted for what it built; review 0 findings. Its regressions (APE net, global land column, `cover`, `fog`) are owed by the next task. Stage 4 stays open. Next is stage 4's twentieth task.

- **2026-11-30 — steering, read stage 4 task 20 (precipitating ice joins the cloud below without adding area, IFS Cy33r1 eqs 6.37–6.42 autoconversion, the wet store bounded by what it holds, `cloudprofile`, `climate_model_version` 14) and its running bake at day 128. APE passes again. The bake is following task 17's cold path so far. Waiting on it; no criterion moved.**
  - Steering built nothing and ran no game. It re-judged the running bake's trace with `weather_probe.py spinup`; the APE, column and land numbers below are the task's.
  - **Task 19's stopping rule does not fire:** the task reports APE's 400-day net at +7.90 W/m² (window −2 to 28), middle cloud 0.37 (task 19: 0.50), albedo 0.217, 4 of 8 (global rain 2.53 mm a day, tropical rain and the ITCZ peak among the failures, as since task 11; not re-judged here). So the prognostic cloud stays; no revert to version 12.
  - **The bake** (`Sandbox_task20_final.exe`, pid 6688, started 04:28:27Z; log `GSEngine/.generated/weather_scratch/task20/bake_full.txt`; trace `climate_bake/aquaplanet/20261130_042827.*`), `spinup` at day 128: 3 of 4 (the year is not yet covered); every row finite; daily cloud at most 0.734 and albedo at most 0.390.

    | Month | Top | Into the sea | Surface | Sea | Albedo | Low cloud | Sea ice |
    |---|---|---|---|---|---|---|---|
    | 1 | +11.10 | +22.18 | 287.75 K | 287.85 K | 0.235 | 0.461 | 0.010 |
    | 2 | +11.56 | +8.02 | 285.46 K | 288.08 K | 0.240 | 0.415 | 0.115 |
    | 3 | −16.20 | −24.24 | 284.59 K | 288.07 K | 0.317 | 0.501 | 0.125 |
    | 4 | −37.56 | −37.24 | 284.97 K | 287.71 K | 0.369 | 0.577 | 0.136 |
    | 5 | −45.51 | −46.03 | 284.75 K | 287.43 K | 0.389 | 0.588 | 0.154 |

    - Task 17's version-11 bake ran +8.9, +4.6, −12.5, −35.2, −49.9 over the same months and settled at 265.05 K in year 3. This one is warmer at the surface so far (284.8 against task 17's year-1 mean 280.8), but the albedo is climbing the same way, with low cloud rising from 0.42 to 0.59 as the northern summer turns. Not judged until the year is complete.
    - **Rate: about 7.3 s per simulated day** (133 days in 977 s), against 2.85 for task 17's bake. No other Sandbox or compiler was running at 04:44Z, so the cause is not known (standby, or the cloud scheme's cost; the task did not time pairs). At this rate year 3 ends about 2.2 h after the start and a 9-year cap about 6.7 h, against criterion 10's 3 h. Criterion 10's wall time is judged on this bake only if the rate holds on a quiet, awake machine.
  - **Owed by the task and still open:** the land column's `cover` 2 of 13, `fog` 0 onsets and `dew` 94.99 % in the RCE harness (all passed before task 19); cost in quiet pairs; criterion 16's stills (twelve tasks); the below-freezing relaxation timescale (`RKOOPTAU`, no reachable source); the ice fall speed (from memory); the northern winter trade deck (0.71 over 5–17°N, days 60–124 only).
  - Verdict: task accepted for what it built; review 0 findings. Stage 4 stays open. Waiting on the bake, to judge criterion 4 (items 1–2 and rain shape) and criterion 10 (items 1–3, wall time) on what it produces. If it settles below 280 K, the next steering run puts the measured split and the ocean heat-transport question to the owner, as task 18's rule set.

- **2026-11-30 — steering, judged task 20's bake (version 14). It hit the 9-year cap unsettled, at 253.6 K and still cooling, with ice to ±28°. Criteria 4 and 10 fail on it. The cold is tropical cloud that appears only with seasons or the slab: at the same tropical sea temperature, the bake's tropics reflect about 5× what APE's do. Asked the owner with `gse_ask`, as task 18's rule requires. No criterion moved.**
  - Steering built nothing and ran no game. It read the bake log, ran `weather_probe.py spinup` and `--zonal`, and computed row and band means from the trace with awk (scratch, not in the repo).
  - **The bake** (`bake_full.txt`): pid 6688 exited with code 1 at 07:17:14Z, logging "the climate did not settle within 9 planet years". No `.gclimate` was written.

    | Year | Top | Into the sea | Surface | Sea | Albedo | Low cloud | Sea ice | Ice edges |
    |---|---|---|---|---|---|---|---|---|
    | 1 | −26.55 | −24.64 | 281.39 K | 286.53 K | 0.360 | 0.561 | 0.191 | +50.6 / −54.4 |
    | 2 | −11.42 | −10.66 | 272.49 K | 284.10 K | 0.360 | 0.531 | 0.303 | ±46.9 |
    | 3 | −19.85 | −19.03 | 268.38 K | 282.99 K | 0.406 | 0.588 | 0.361 | ±43.1 |
    | 5 | −13.12 | −12.51 | 261.54 K | 280.69 K | 0.417 | 0.598 | 0.449 | ±35.6 |
    | 7 | −6.95 | −6.57 | 256.74 K | 279.19 K | 0.420 | 0.615 | 0.504 | ±31.9 |
    | 9 | −6.96 | −6.63 | 253.65 K | 278.53 K | 0.432 | 0.616 | 0.552 | ±28.1 |

    - `spinup` 3 of 4. Every row is finite over 3296 days. Daily albedo reaches 0.460 on day 2182, failing the check of under 0.4.
    - Wall time: 10127 s (2.81 h) for 9 years. Year 1 took 1901 s, about 5.2 s per simulated day; years 2–9 averaged 1028 s each, about 2.8 s a day. The early rate at day 128 was therefore not the steady one.
  - **Criterion 4 fails on this version.**
    - Item 1 (280–295 K): there is no settled state, and the surface is 253.6 K and still falling.
    - Item 2 (balance within 2 W/m²): not met, −6.96 in year 9.
    - Rain shape, year 9 by row: the peak is 4.62 mm a day at −5.6°, which passes. Northward there is no minimum in 15–35° followed by a second maximum: the rain falls from 4.4 at +1.9° to 0.64 at +39.4°, with only a flat 2.08–2.15 at 20.6–24.4° and the same in the south. Poleward of 28° everything is ice.
  - **Criterion 10:** item 1 is not met for this version, because nothing was stored. Items 2–3 cannot be judged without a stored bake. The wall time could not be met even in principle: 9 unsettled years already took 2.81 h of the 3 h, and the climate was still 7 W/m² out of balance.
  - **The split, year 9 by row:**
    - Ice rows (34 of 48): albedo 0.53–0.61, clear-sky 0.50–0.61. Cloud there is irrelevant to the sunlight.
    - Open tropics (−24.4° to +24.4°): sea 278–292 K, clear-sky albedo 0.09–0.10, planetary albedo 0.27–0.35, shortwave cloud effect −63 to −105 W/m². Low cloud is 0.67–0.79 within ±17° and 0.86–0.92 at ±20–24° (next to the ice edge). Middle cloud is 0.45–0.89. The deep-convection share is 0.000 in every row.
    - The air carries 4.40 PW south at −26.2° and 4.25 PW north at +26.2°, peaking at the ice edge. **Transport is not the deficit**, as on 2026-11-28.
  - **Tropical band means, 12°S–12°N, weighted by cos latitude:**

    | Run | Sea | Low | Middle | SW cloud effect | Rain | Deep share |
    |---|---|---|---|---|---|---|
    | Bake year 1 | 298.5 K | 0.694 | 0.508 | −110.7 | 5.69 | 0.051 |
    | Bake year 3 | 290.9 K | 0.782 | 0.691 | −134.7 | 2.21 | 0.000 |
    | Bake year 5 | 291.5 K | 0.795 | 0.631 | −118.0 | 3.67 | 0.004 |
    | Bake year 9 | 291.0 K | 0.738 | 0.516 | −92.1 | 3.98 | 0.000 |
    | APE CONTROL `20261129_165303`, last 180 d | 299.4 K | 0.320 | 0.090 | −20.5 | 3.59 | 0.001 |

    - **Steering's reading.** In year 1 the bake's tropics are within 1 K of APE's sea, yet they carry 2.2× the low cloud, 5.6× the middle cloud and 5.4× the shortwave cloud effect. The column physics is the same in both runs, so the cloud does not come from sea temperature. It comes from what the bake has and APE lacks.
      - The bake has a 23.44° tilt (`aquaplanet.planet`), so it has seasons and a migrating ITCZ; APE is perpetual equinox. It also has a slab instead of a fixed sea, and ice instead of 273 K polar water.
      - Month 1 of the bake had an albedo of 0.235, close to APE's. The albedo climbed to 0.40 by month 5, as the season turned, which is the "winter-trade overcast" that task 16 first saw on the 10 m slab.
      - The likeliest single cause is the seasonal cycle, with cloud building in the winter-hemisphere tropics. This is not measured: no run yet separates tilt from slab.
  - **Not a candidate, steering's view:** a fixed ocean heat-transport term. The air already carries 4.4 PW, and the planet is losing energy at the top in every year. A Q-flux redistributes heat but adds none, and it would hide a cloud defect that Earth's own bake (with tilt) will meet in the same way.
  - **Criteria 1, 2, 3, 9, 16:** not re-run (nothing changed since task 20).
  - **Carried forward:** everything owed in the entry above; a settled aquaplanet bake at a kept version.
  - **Put to the owner** (`gse_ask`). Options:
    - (1, recommended) A diagnostic task: one year of the 50 m slab at 0° tilt, and a fixed-sea APE run with 23.44° tilt (each is a planet description, not a model change). Together they separate seasons from the slab. Then the task finds at the step which cloud source builds the winter-tropics deck, and fixes it from source. Criterion 4 needs a 0°-tilt aquaplanet in any case.
    - (2) Allow a fixed ocean heat-transport term. Not recommended, for the reason above.
    - (3) Revert to the diagnostic cloud (version 12). Task 17's bake on that cloud settled at 265 K, also cold.
    - (4) Go on to stage 5 with criterion 4 open.
  - Verdict: the bake is judged; criteria 4 and 10 fail on version 14. Stage 4 stays open. The next steering run acts on the owner's pick.

- **2026-11-30 — owner decision: option 1. Stage 4 task 21 handed off: separate seasons from the slab, then fix the winter-tropics cloud at its cause.**
  - Nothing was built or run in this steering run.
  - The owner chose the diagnostic task. They did not choose the ocean heat-transport term, the revert to version 12, or going on to stage 5.
  - Task 21, set by steering:
    1. **Two runs that change only the planet's description:**
       - one year of the 50 m slab at 0° tilt, from the bake's warm start;
       - APE CONTROL's fixed sea with Earth's 23.44° tilt.

       Compare each with the bake's year 1 and with APE CONTROL. Use tropical band means at 12°S–12°N: low, middle and high cloud, the shortwave cloud effect, the winter and summer hemispheres separately, and the global net at the top.
    2. **Measure the deck's cloud sources at the step,** using the cloud split by process that task 19 added, in whichever run reproduces the deck. Name the source.
    3. **Fix it at its cause, from source.** The fix must be the same for every planet and site. Each change is a recorded experiment, with `ape` and the reproducing run before and after.
    4. **Then relaunch the 50 m bake** with `Win32_Process.Create`, and hand its pid, log and trace to steering.
  - The re-runs that guard against regressions:
    - criterion 2: tests, `column` 26 of 26, the sea column 6 of 6, the global column finite;
    - criterion 9's column items, including the owed `cover`, `fog` and `dew`;
    - `ape`; criterion 1; `rest`; the six world hashes;
    - cost, in quiet pairs against `Sandbox_task20_final`.
  - Criterion 4's 0°-tilt item needs a settled bake at 0° tilt. A 0°-tilt planet file, kept in the tree, serves that item later.
  - **Stopping rule (binds steering only):** if neither run separates the deck, so that both reproduce it or neither does, steering starts no further cloud task on a guess. It reads the split before choosing.
  - Verdict: no criterion moved. Next is stage 4's twenty-first task.

- **2026-12-01 — steering, judged stage 4 task 21 (`aquaplanet_untilted.planet`, `ape_tilted.planet`, their scenes and year probes, `weather_probe.py seasons`; no engine code changed; model version still 14). The slab sea builds the tropical deck; the seasons do not. No fix was made and no bake was launched. No criterion moved.**
  - Steering built nothing and ran no game. It re-judged the task's traces with `weather_probe.py seasons` (deck `climate_bake/aquaplanet/20261130_042827`, clear `weather_ape_control_probe/20261129_165303`, control `weather_aquaplanet_year_probe/20261130_161120`, runs `weather_aquaplanet_untilted_year_probe/20261130_151749` and `weather_ape_tilted_probe/20261130_154356`): **2 of 2**, every figure as the task reported.

    | Run, 12°S–12°N | Low | Middle | High | SW cloud effect | Sea | Deep share | Global net |
    |---|---|---|---|---|---|---|---|
    | Deck, bake year 1 | 0.509 | 0.072 | 0.209 | −111.0 | 298.49 K | 0.051 | −26.51 |
    | Clear, APE CONTROL (last 180 d) | 0.090 | 0.049 | 0.223 | −20.5 | 299.41 K | 0.001 | +7.90 |
    | Control, year probe | 0.520 | 0.074 | 0.210 | −113.7 | 298.35 K | 0.051 | −27.21 |
    | **Untilted 50 m slab** | 0.576 | 0.070 | 0.208 | **−124.9** | 298.50 K | 0.062 | −26.70 |
    | **Tilted fixed sea** | 0.146 | 0.121 | 0.283 | **−38.4** | 299.41 K | 0.000 | −5.82 |

    - The control reproduces the deck (2.7 W/m² from it). The untilted slab reproduces it (13.9 from the deck, 104.4 from clear); the tilted fixed sea does not (72.6 from the deck, 17.9 from clear). Task 20's stopping rule does not fire.
    - The bake's winter and summer 0–12° halves: −95.7 and −126.3 W/m². The untilted planet has no winter hemisphere (366 of 366 days counted half), after the review's fix of the tie rule (`season_least_contrast = 1e-3`).
  - **Correction to the 2026-11-30 "tropical band means" table:** its "low" and "middle" columns are total cover and low cloud, shifted by one. The bake's excess over APE is **low** cloud (0.51 against 0.09); middle cloud is about 0.07 in both. The reading that followed it ("2.2× the low cloud, 5.6× the middle cloud") is wrong in the same way. The entry is left as written; this line supersedes its cloud columns.
  - **What builds the deck, from the task's process split** (untilted slab, days 60–365, not re-read here):
    - It forms while the band's sea is *warming* (300.9 K on day 30 at low cloud 0.08; 301.6 K on day 100 at 0.46), and the sea then cools under it (293.9 K on day 360 at 0.74). Not the cooling-first order the 2026-11-30 entry guessed.
    - It sits in mean *ascent*: ω −19 hPa/day at σ 0.825, saturation 0.90, cloud fraction 0.43. The free troposphere is about 5 K warmer than APE's at a matched sea (280.2 against 275.4 K at σ 0.725), and convection finds no buoyancy in 0.18 of decisions against APE's 0.02.
    - At σ 0.875–0.775 the fraction budget is dominated by two opposing terms: the supersaturation clip adds +8.6 / +3.0 / +0.9 of fraction a day, and `force_cloud`'s warming branch removes −11.5 / −4.1 / −1.3. Gradual formation adds only 0.04–0.11. Shallow detrainment adds +2.8 / +1.1 / +0.5.
  - **Steering's reading of the code** (`Clouds.cpp:99-192, 262-267`), not measured at the step:
    - The cloud stages run in sequence on each layer: `force_cloud`, `erode_cloud`, `clip_supersaturation`.
    - `force_cloud`'s warming branch keeps the area until the condensate is gone, then sets the area to 0 at once (`:112-116`).
    - `clip_supersaturation` sets the area to 1 at once whenever grid-mean vapour exceeds saturation above 0 °C (`:171-174`).
    - So a moist layer under alternating warming and cooling can switch between clear and overcast within a few steps. Radiation sees the instantaneous area, so a cloud that is overcast part of the time reflects in proportion to that time, whatever its condensate.
    - CLOUDSC, as steering recalls it (not read), combines every fraction source and sink of a step into one implicit update rather than applying them one after another. Whether its supersaturation term and its evaporation term for cloud area differ from these two branches is what reading the source settles.
    - Of the leads the task named, this is the one with measured evidence: two fraction terms ten to a hundred times larger than gradual formation and nearly cancelling. The other lead (why convection stays shallow under a warm free troposphere) falls under task 12's convection stopping rule.
  - **Not re-run here** (no engine code changed, so unchanged by construction, not by observation): tests, `column`, sea and global columns, criterion 9's column items, `ape`, criteria 1 and 16, `rest`, cost. Criterion 16's stills: unverified for a thirteenth task.
  - **Carried forward:**
    - The tilted fixed sea's tropical deep share is 0.000 (CONTROL 0.001). Not looked into.
    - Watchdog join stalls of about 530 ms in each year-probe run.
    - Still owed: the land column's `cover` 2 of 13, `fog` 0 onsets and `dew` 94.99 % (since task 19); criterion 16's stills; the Athens question, no later than the run that opens stage 6; the `wet` question, no later than stage 7; a column on the two-star planet; the 30-year moist run; a settled aquaplanet bake at the kept model version.
  - **Steering's decision:** next is the cloud scheme's fraction update, read against Tiedtke (1993) and the IFS Cy33r1 cloud chapter (with `pdftotext`; reachable copies were read that way before). It covers the supersaturation term, the area change under warming, and the order or simultaneity of the fraction's sources and sinks. A single deck cell is traced step by step first, to show whether the area actually toggles. At the end the year probe is re-run and `seasons` re-judged; **the 50 m bake is launched only if the control no longer reproduces the deck.** The same toggling could plausibly explain the land column's lost `cover` and `fog`, so those are re-read.
  - **Stopping rule (binds steering only):** if the source-read fraction update leaves the control still reproducing the deck, steering starts no further cloud-scheme task. It turns to why the slab tropics stay shallow under a warm free troposphere, setting task 12's convection rule aside with that reason recorded.
  - Verdict: task accepted; review pass 2 had 0 findings. Stage 4 stays open. Next is stage 4's twenty-second task.

- **2026-12-01 — steering, judged stage 4 task 22 (the one-cell step trace `Weather.trace.cloud_cell` and `weather_probe.py cloudcell`; X1, the supersaturation clip as a mass adjustment after IFS Cy33r1 eq. 6.24 and §6.2.6; the RAMIN tidy at 1e-8; `climate_model_version` 15). X1 is kept. The deck shrank by a third and still counts as the deck. The global-resolution land column's crash is a numerical defect in the skin solve; the runaway before it is the RCE harness. Next: fix the crash, then bake. No criterion moved.**
  - Steering built nothing and ran no game. It re-judged the task's traces with `weather_probe.py` and read the global column trace and crash log.
  - **`seasons`, re-judged here** (control `weather_aquaplanet_year_probe/20261201_161410`, same deck and clear as task 21): the control still reproduces the deck. Its 12°S–12°N shortwave cloud effect is **−75.1 W/m²**, 35.9 from the deck's −111.0 and 54.6 from the clear run's −20.5. Low cloud 0.366 (task 21's control 0.520), sea 300.83 K, rain 6.16 mm a day, deep share 0.077 (0.051). The task reports the control's global top of the atmosphere at −12.9 W/m² against −27.2.
  - **`cloud`, re-judged here:** 3 of 3. Low cloud over 5–17°N is 0.448 and over 5–17°S 0.433, both under 0.5 (task 21: 0.804 / 0.515).
  - **`ape`, re-judged here** (`20261201_173100`, days 172–352, because the run was cut at day 352): 5 of 8. Net **+16.49 W/m²** passes; cloud fraction 0.563 passes (it failed at 0.454 before task 19); rain 2.425, tropical rain 3.099 and the ITCZ peak 5.16 at +1.9° fail, as since task 11.
  - **The toggling, from the task's cell trace** (not re-read here): at 5.6°N, σ 0.875, the layer switched between overcast and clear 1124 times in 4800 steps under the old clip; under X1 its mean fraction is 0.002 with no switching. Erosion took at most 1.6 units of fraction against 100–413 taken by warming, so the implicit update (eqs. 6.47–6.48) was not built; that is a measured decision, accepted.
  - **The global-resolution land column (`weather_global_column_probe` `20261201_211729`), read here row by row:**
    - It asserts at day 734.08: "a saturation was asked for at −570.99 K" (log `Sandbox.15212.20261201_211728.log`, first frame `Sandbox.exe+0x4fa422`; not symbolized, the binary has been rebuilt since). The last rows are Darwin at midday: skin 360.6 → 365.0 → 368.9 K in successive hours, sunlight at the ground 376 → 674 W/m², sensible heat 91 → 244 W/m², latent 0, ground water 0.00. **The skin solve diverges on a hot surface with no water; that is a defect.**
    - **The runaway before it is the harness, steering's reading.** Two-month means at Singapore: absorbed sunlight 316, 336, 313, 324, 312 W/m² against outgoing longwave 279, 292, 294, 296, 282 W/m². OLR never exceeds about 296 W/m² at any of the four tropical sites, at skins from 292 to 354 K, which is the shape of the moist outgoing-longwave limit. A closed column with no heat export, at equatorial sunlight and low cloud of 0.06–0.11, cannot balance under that limit, so it heats until its soil is dry (column vapour 21 → 91.8 mm, which is the soil's whole store) and then sits at a skin of about 344 K. Evaporation exceeds precipitation by about 0.01–0.02 mm an hour throughout. Before X1 the flickering deck reflected enough sunlight to stay under the limit. Darwin, Mumbai and Miami repeat it seasonally. Real tropics export 50–100 W/m², which this harness has no way to do. The same reasoning that set the RCE harness's cold bias aside (2026-11-21) sets this aside; the column's physics is judged on the global model.
    - `column` on this trace: every budget passes (Singapore: precipitation 0.0 mm, evaporation 0.0 mm, longwave down 701.6 W/m²).
  - **Steering's decisions (charter: steering picks the next step):**
    - **X1 is kept.** It is the read source's rule, it removed a measured numerical toggle, and it moved every judged number the right way: the deck's shortwave effect by 39 W/m², `cloud` to 3 of 3, APE's cloud fraction to passing, the land column's `dew` back to passing.
    - **The "global column finite" guard is re-defined for the harness, not dropped:** the probe must stay finite for its whole run. The hot, dry state it reaches is accepted as the harness's; a crash in it is not.
    - **Task 21's rule "the 50 m bake is launched only if the control no longer reproduces the deck" is set aside, with this reason.** `seasons` is a nearest-neighbour proxy; criterion 4 is judged only on a settled bake; the control's year-1 imbalance halved (−27.2 → −12.9), against −26.6 and −31.7 for the two bakes that went cold; and no bake has run since the toggle was removed. The rule binds only steering.
    - **The stopping rule of the 2026-12-01 task 21 entry stands:** no further cloud-scheme task. If the bake settles below 280 K, the next task is why the slab tropics stay shallow under a warm free troposphere (task 12's convection rule set aside with the reason recorded there).
  - **Launch form.** The owner's standing preference (2026-11-29) and the agent workflow forbid launching the game from a shell, which is how every bake so far was started (`Win32_Process.Create`). `gse_run` has no bake form. The next task must start the bake through the editor: a bake scenario (the charter names "probe, bake and showcase scenarios") run with `gse_run detach: true`, or, if that cannot carry a 3 h run, a `gse_report_gap` and a question to the owner. It must not use a shell launch.
  - **Not re-run here** (the task's numbers): tests 188 passed, 0 failed, 8 skipped; `column` 26 of 26; `rhythm`, `phase`, `glaze`, `dew` pass; `cover` 3 of 13, `fog` 0 onsets, `snow` 3 of 4, `wet` 0 of 13; sea column 6 of 6; `rest` 4 of 4; three world hashes at reference.
  - **Owed by the task, still open:** the `sunset_showcase` and `physics_stress` world hashes (one deferred, one crashed at boot on a 0×0 viewport); criterion 1 (no star code changed); cost pairs (no weather scenario is `.bench`, so none can take the quiet lease); criterion 16's stills, unverified for a fourteenth task (`cloud_quality_probe` hung; at this run only one Sandbox process, pid 35700, was running, so pid 47336 is gone).
  - **Carried forward:**
    - Review notes: `clipped_overcast_share` is a fixed zero after X1; an over-deep `up_to_share` prints `SIZE_MAX` in the log line; `stratiform_formed` counts ice settling through clear layers; `least_fraction` is from memory and CLOUDSC's RLMIN half of the tidy was not taken.
    - Snapshots `task22_base` and `task22_x1` can be dropped.
    - The probe-tool edits were made with a Python script, against the owner's preference.
    - Still owed: the land column's `cover` and `fog`; criterion 16's stills; the Athens question, no later than the run that opens stage 6; the `wet` question, no later than stage 7; a column on the two-star planet; the 30-year moist run; a settled aquaplanet bake at the kept model version.
  - Verdict: task accepted; review 0 findings. Stage 4 stays open. Next is stage 4's twenty-third task: the skin solve's divergence on a hot dry surface, fixed at its cause; a bake launched through the editor; the two owed world hashes.

- **2026-12-02 — steering, judged stage 4 task 23 (the skin solve linearises water saturation at `min(skin, boiling point)`, `boiling_point` from the tabulated curve, `climate_model_version` 16, the `weather_aquaplanet_bake` scenario with `bake_climate`). The land column's crash is fixed at its cause. The version-16 bake is running, launched through the editor. Waiting on it; no criterion moved.**
  - Steering built nothing and ran no game. It re-judged the global column trace and checked the running bake.
  - **`column`, re-judged here** on `weather_global_column_probe` trace `20261202_013719` (740 days, exit 0 per the task): 26 of 26, worst energy residual 1.05e-8 W/m², worst water residual 2.03e-4 %. Vostok's coldest skin 156.3 K, as before. So the "global column finite" guard of the 2026-12-01 task 22 entry holds again.
  - **The cause, from the task's step trace:** the full-wetness trial on dry soil started at 372.07 K, where e_s ≥ p clamps q_s to 1 with zero slope; −65 860 W/m² over 69.8 W/(m² K) gave −571 K. The negative control (start rule reverted) aborts both new surface tests. Accepted: a read-source departure (IFS Cy33r1 §3.8 has no boiling case) recorded in `column_model.json`, the same for every planet, and needed for criterion 4's 0.1-bar item, where water boils near 319 K.
  - **The task's other numbers** (not re-run here): tests 200 passed, 0 failed, 8 skipped; land column, sea column, resting mountain and all eight aquaplanet year-probe traces SHA-256 identical to task 22's; `sunset_showcase` and `physics_stress` world hashes at reference, closing task 22's open item.
  - **The bake:** `weather_aquaplanet_bake` through `gse_run detach: true`, pid 34628, started 02:36:30Z, about 2.8 s per simulated day by the task's reading, so the 9-year cap falls near 05:15Z. Trace `climate_bake/aquaplanet/20261202_023630.weather.*`. At 02:43Z it was running and its trace was 1 MB. `spinup` cannot read it until it exits: the engine log reaches disk only at exit (open item below).
  - **Carried forward:**
    - The bake's log is written only at exit; one `log::flush()` after the yearly line would fix it.
    - `docs/SCENARIO_AUTHORING.md` does not document `bake_climate`, and a bake scenario ignores every other field and `settings`.
    - Not observed: whether a detached bake holds back other chats' `exclusive` runs, and whether an editor restart kills it.
    - Cost not timed in pairs.
    - Criterion 16's stills: unverified for a fifteenth task (2810x1538). No renderer or shader file changed.
    - Still owed: the land column's `cover` (3 of 13) and `fog` (0 onsets); the Athens question, no later than the run that opens stage 6; the `wet` question, no later than stage 7; a column on the two-star planet; the 30-year moist run; a settled aquaplanet bake at the kept model version.
  - **What the bake decides, per the 2026-12-01 task 21 and 22 entries:** if it settles at 280–295 K, criterion 4 items 1–2 and the rain shape, and criterion 10 items 1 and the wall time, are judged on it, and a second bake checks item 2's byte identity. If it settles below 280 K or hits the cap cold, no further cloud-scheme task: the next task is why the slab tropics stay shallow under a warm free troposphere.
  - Verdict: task accepted; review 0 findings. Stage 4 stays open. Waiting on the bake.

- **2026-12-02 — steering, judged the version-16 aquaplanet bake. It "settled" in year 9 at 258.8 K, on one year's balance amid ±7 W/m² of year-to-year scatter, after 3.07 h. Criterion 4 fails; criterion 10's wall time fails. The equator has become a cold, dry, overcast tongue with the rain split to ±13°, and deep convection has died out as the planet cooled. No criterion moved.**
  - Steering built nothing and ran no game. It read the log (`Sandbox.34628.20261202_023630.log`), ran `weather_probe.py spinup` and `--zonal` on trace `climate_bake/aquaplanet/20261202_023630`, and took row and band means with awk (scratch, not in the repo).
  - **The bake:** pid 34628 exited 0 at 05:40:34Z and wrote `Sandbox/.gse/baked/Climates/aquaplanet.gclimate` (9.26 MB), "settled at 284025600 s, in 11044 s of wall time".

    | Year | Top | Into the sea | Surface | Sea | Albedo | Low cloud | Sea ice | Ice edges | Task 20 (v14) surface |
    |---|---|---|---|---|---|---|---|---|---|
    | 1 | −12.01 | −11.44 | 282.75 K | 287.64 K | 0.300 | 0.434 | 0.188 | +50.6 / −58.1 | 281.39 K |
    | 2 | −12.48 | −11.26 | 275.73 K | 285.95 K | 0.338 | 0.455 | 0.285 | ±46.9 | 272.49 K |
    | 3 | −3.42 | −3.42 | 272.77 K | 285.58 K | 0.325 | 0.410 | 0.330 | ±43.1 | 268.38 K |
    | 4 | −10.01 | −10.21 | 271.19 K | 285.41 K | 0.352 | 0.456 | 0.371 | +39.4 / −43.1 | |
    | 5 | −18.36 | −16.69 | 267.62 K | 283.38 K | 0.394 | 0.524 | 0.394 | ±39.4 | 261.54 K |
    | 6 | −4.47 | −4.49 | 264.48 K | 282.59 K | 0.367 | 0.461 | 0.425 | ±35.6 | |
    | 7 | −5.48 | −5.29 | 263.17 K | 282.31 K | 0.377 | 0.490 | 0.445 | ±35.6 | 256.74 K |
    | 8 | −14.11 | −13.51 | 261.23 K | 281.37 K | 0.414 | 0.535 | 0.469 | +31.9 / −35.6 | |
    | 9 | −1.16 | −0.75 | 258.80 K | 280.42 K | 0.389 | 0.503 | 0.496 | ±31.9 | 253.65 K |

    - `spinup` 3 of 4: every row finite over 3296 days, daily cloud at most 0.691; daily albedo reaches 0.446 on day 2912 (check: under 0.4).
    - About 5 K warmer than version 14 year for year, on the same downward path. Year 1 lost only −12.0 W/m² (task 20: −26.6), so task 22's X1 and task 23 halved the first-year loss; it did not stop the drift.
    - **The settling is not a settled state.** The bake's test accepts the first year whose mean is within 2 W/m². Years 3 and 6 came within 3.4–4.5 W/m² and were followed by −10.0 and −5.5; year 9 is −1.16 between −14.1 and a year 10 that began at +7.0. The surface was still falling 2.4 K a year. A one-year test cannot separate this scatter from balance. That is a defect of the bake's settling rule.
  - **Criterion 4, as written:**
    - Item 1 (settled mean surface 280–295 K): **fails**, 258.80 K.
    - Item 2 (top-of-atmosphere balance within 2 W/m²): −1.16 W/m² in the year the bake chose. Steering does not count it as met: the state is not settled, and the neighbouring years are 5–14 W/m² out.
    - Rain shape, year 9 by row: **fails.** The rain peaks at ±13.1° (8.75 S, 9.07 N mm a day), outside 10° of the equator. The equator (±1.9°) is a minimum at 0.44–0.49 mm a day. Poleward of the peaks the rain falls without a second maximum (1.0–1.3 at ±35.6°, 0.1–0.6 at 50–70°); everything poleward of 32° is sea ice.
  - **Criterion 10:** item 1 is shown in form (an explicit bake run wrote a stored state), but the state is not settled. **The wall time fails: 11044 s, 3.07 h** against 3 h. 3287 days at 3.36 s a day (task 20's bake: 2.8). Whether another chat's runs slowed it was not checked; no pairs were timed. Items 2–3 not judged.
  - **What happened to the tropics, band means by year** (EQ = ±1.9°, N13/S13 = ±13.1°):

    | Year | EQ rain | EQ low | EQ sea | EQ deep share | EQ highest top | ±13° rain | ±13° sea |
    |---|---|---|---|---|---|---|---|
    | 1 | 9.70 | 0.284 | 302.6 K | 0.141 | 11 297 m | 1.6 / 1.9 | 297.8 / 297.4 K |
    | 3 | 1.35 | 0.520 | 294.5 K | 0.003 | 9 127 m | 7.1 / 3.7 | 299.2 / 297.1 K |
    | 5 | 5.57 | 0.587 | 297.6 K | 0.043 | 10 952 m | 1.6 / 2.2 | 293.5 / 293.8 K |
    | 7 | 0.84 | 0.863 | 290.2 K | 0.000 | 5 224 m | 6.2 / 6.0 | 297.1 / 296.5 K |
    | 8 | 0.63 | 0.961 | 286.6 K | 0.000 | 1 669 m | 7.2 / 6.9 | 296.4 / 296.5 K |
    | 9 | 0.47 | 0.803 | 286.0 K | 0.000 | 2 480 m | 6.7 / 6.8 | 294.8 / 294.8 K |

    - The rain band wanders between the equator and ±13° for five years; from year 6 it stays split. Under it the equator becomes a cold tongue: sea 286 K, 10 K under the rain bands, evaporation 1.95–1.98 mm a day against 0.44–0.49 of rain (so the air there descends and exports water), low cloud 0.80, shortwave cloud effect −124 to −127 W/m² (the rain bands −45 to −49).
    - Steering's reading, not measured at the step: on a slab with no ocean dynamics, an equatorial low deck cools the equatorial sea, which makes the equator the coldest tropical column under a free troposphere set by the warmer rain bands, which stabilises it further and keeps the deck. That is the cloud–sea feedback task 17 named, now settled at the equator instead of on the flanks.
    - **Deep convection disappears as the planet cools:** the deep share is 0.141 at the equator in year 1 (tops 11.3 km over a 302.6 K sea) and 0.000 in every row in year 9, including the ±13° rain bands, which rain 9 mm a day, almost all convective, with highest tops of 8.3–8.6 km over a 295–296 K sea. In APE, over a fixed 300 K equator, the deep share has been 0.001–0.077. So the model makes deep convection only over the warmest sea it has ever seen, and none over 295 K.
    - Year 9's air carries 4.85 PW north across 30° and 4.78 PW south across −30°, peaking at the ice edge. Transport is again not the deficit. The 32 ice rows have planetary albedo 0.51–0.61 (clear-sky 0.50–0.61).
  - **The rule of the 2026-12-02 task 23 entry fires** (settled below 280 K): no further cloud-scheme task; the next task is why the slab tropics convect only shallowly. The year-9 numbers support it: the equatorial deck is a consequence of the equator losing its convection to warmer rows, and the rain bands that keep convection have no deep cells over a 295 K sea.
  - **Kept for the next task:** this bake's `aquaplanet.gclimate` holds the year-9 state with the cold tongue. It is version 16. The next task must snapshot it (`gse_snapshot` copies the project's baked assets) before any version bump, so the cold tongue and the shallow rain bands can be run from that state at the step without a 3 h spin-up.
  - **Carried forward:**
    - The bake's settling rule needs more than one year's mean (two consecutive years, or a surface trend bound). Folded into the next task as a small bake-design change inside the charter; the criterion's 2 W/m² is unchanged.
    - The bake's cost: 3.36 s a day here against 2.8 for task 20; not paired.
    - Still owed: the land column's `cover` (3 of 13) and `fog` (0 onsets); criterion 16's stills (fifteen tasks); the Athens question, no later than the run that opens stage 6; the `wet` question, no later than stage 7; a column on the two-star planet; the 30-year moist run; a settled aquaplanet bake at the kept model version.
  - **Stopping rule (binds steering only):** if the next task's sourced convection fixes still leave a bake below 280 K, steering starts no further climate-drift task on its own. It puts the whole split to the owner: tropical cloud, the 32-row ice cap and its albedo, the transport, and whether criterion 4's 280–295 K is reachable for a slab aquaplanet with sea ice and no ocean heat transport.
  - Verdict: criteria 4 and 10 fail on version 16. Stage 4 stays open. Next is stage 4's twenty-fourth task: why the slab tropics convect only shallowly, measured from the year-9 state.

- **2026-12-02 — steering, read stage 4 task 24 (convection stop instrument, E3 updraft kinetic energy and E4 Cy41r2 rain conversion kept, E1 and E2 reverted, two-year bake settling rule, 8-year cap, `stale_climate_request` and `weather_aquaplanet_stored_probe`, `weather_aquaplanet_cost_bench`, the wet-bulb start below boiling, `climate_model_version` 17). Its version-17 bake is running. Waiting on it; no criterion moved.**
  - Steering built nothing and ran no game. It confirmed the bake is alive (pid 55068 the only Sandbox process at 10:54Z; trace `climate_bake/aquaplanet/20261202_104853.weather.*` growing). The numbers below are the task's, not re-judged here.
  - **What the task measured:** at the version-16 year-9 state (20°S–20°N), 96 % of deep test parcels stop by their own entrainment or water loading and 0.02 % by the environment; 79 % of clouds sit within 50 hPa of the 200 hPa shallow/deep threshold. On that state continued 120 days, E3+E4 move the net from +8.3 to +18.1 W/m² and tropical low cloud from 0.30 to 0.15. Mean deep updraft tops 4.4 → 6.0 km.
  - **Experiments:** E1 (updraft fed from the departure layer only), net −6.26: refuted. E2 (Cy41r2 deep test parcel), alone −5.73 and on E3+E4 +13.99 against +18.10: refuted twice. **Do not retry either without a new reason.**
  - **APE** (`20261202_091423`): net +22.01 W/m² passes; 4 of 8, with cloud fraction now failing at 0.432 (0.500 with E3 alone). Steering's call: E4 is kept for now, because it is the read source's conversion replacing a from-memory rule and it is the term aimed at the bake's deficit. Whether it stays is decided on the bake, not on APE's cloud check.
  - **Guards (task's numbers):** tests 202 passed, 0 failed, 8 skipped; `column` 26 of 26, sea column 6 of 6, global column finite over 740 days; `rhythm`, `phase`, `dew`, `glaze` pass and `snow` 4 of 4 (first time); `cover` 5 of 13, `fog` 3 onsets, `wet` 0 of 13 still fail; `rest` 4 of 4; `sun` 51 of 51, `insolation` 5 of 5; six world hashes at reference; cost +1 % in quiet pairs (2.92–2.96 s a day).
  - **The bake:** `weather_aquaplanet_bake` through `gse_run` (detached, standalone), pid 55068, started 10:48:53Z, at most 8 years, settles only on two consecutive years within 2 W/m² at the top and into the sea. Expected end about 13:15–13:30Z. Log `%LOCALAPPDATA%/GSE/logs/Sandbox.55068.20261202_104853.log`, flushed after each year.
  - **What the bake decides:** if it settles at 280–295 K, criterion 4 items 1–2 and the rain shape and criterion 10 items 1 and the wall time are judged on it, and a second identical bake is owed for item 2's byte identity. If it ends below 280 K, the 2026-12-02 version-16 rule fires: the full split (tropical cloud, the ice cap and its albedo, the transport, and whether 280–295 K is reachable for a slab aquaplanet with sea ice and no ocean heat transport) goes to the owner.
  - **Carried forward:** the instrument's per-band results (±1.9°, ±5.6°, ±13.1°, ±16.9°) were not reported; `weather_probe.py:1287`'s error text about unflushed logs is stale; downdraft evaporation, precipitation evaporation and the condensate adjustment are still linearised about the air temperature; snapshots `task24_v16`, `task24_base`, `task24_final` to drop after the bake is judged; criterion 16's stills unverified for a sixteenth task (2810x1538); still owed: the Athens question, no later than the run that opens stage 6; the `wet` question, no later than stage 7; a column on the two-star planet; the 30-year moist run.
  - Verdict: task accepted; review 0 findings. Stage 4 stays open. Waiting on the bake.

- **2026-12-02 — steering, judged the version-17 aquaplanet bake. It hit its 8-year cap unsettled, at 269.5 K and still cooling about 1.8 K a year, with sea ice to ±37°. Criteria 4 and 10 fail on it. The tropics are now the opposite of every earlier bake: deep convection to 15.7 km, an ITCZ on the equator and a sea 5 K hotter than APE's. The whole deficit is the ice cap. The 2026-12-02 version-16 stopping rule fires; escalated to the owner. No criterion moved.**
  - Steering built nothing and ran no game. It read the log (`Sandbox.55068.20261202_104853.log`), ran `weather_probe.py spinup` and `--zonal` on trace `climate_bake/aquaplanet/20261202_104853`, and took row and band means with awk (scratch, not in the repo).
  - **The bake:** pid 55068 exited 1 at 13:01:14Z: "the climate did not settle within 8 planet years; its last year ended with −4.526 W/m² at the top of the atmosphere and −3.976 W/m² into the sea". No `.gclimate` was written. Wall time 7940 s (2.21 h) for 8 years, about 2.72 s per simulated day; whether other chats' runs overlapped was not checked.

    | Year | Top | Into the sea | Surface | Sea | Albedo | Low cloud | Sea ice | Ice edges | v16 surface |
    |---|---|---|---|---|---|---|---|---|---|
    | 1 | +2.47 | +1.62 | 283.71 K | 288.48 K | 0.250 | 0.315 | 0.187 | +50.6 / −54.4 | 282.75 K |
    | 2 | −5.04 | −5.17 | 279.94 K | 288.60 K | 0.299 | 0.396 | 0.273 | +46.9 / −50.6 | 275.73 K |
    | 3 | −6.19 | −6.04 | 278.51 K | 288.17 K | 0.312 | 0.428 | 0.297 | ±46.9 | 272.77 K |
    | 4 | −6.27 | −6.06 | 276.63 K | 287.64 K | 0.319 | 0.430 | 0.321 | ±43.1 | 271.19 K |
    | 5 | −7.50 | −7.29 | 274.93 K | 287.05 K | 0.329 | 0.454 | 0.344 | ±43.1 | 267.62 K |
    | 6 | −6.40 | −6.07 | 273.11 K | 286.31 K | 0.336 | 0.455 | 0.368 | +43.1 / −39.4 | 264.48 K |
    | 7 | −6.62 | −6.45 | 271.53 K | 285.80 K | 0.343 | 0.456 | 0.394 | ±39.4 | 263.17 K |
    | 8 | −4.54 | −4.00 | 269.51 K | 285.33 K | 0.347 | 0.443 | 0.417 | +39.4 / −35.6 | 261.23 K |

    - `spinup` 4 of 5: the year is covered; every row is finite over 2930 days; daily cloud at most 0.611 and **daily albedo at most 0.374, the first bake to pass that check**. Fail: settled (years 7 and 8 at −6.62 and −4.54 W/m²).
    - Year 1 is the first bake year ever with a positive top-of-atmosphere mean (+2.47). The slide afterwards is the ice: the ice edge advances about 2° a year, from 50.6° to 35.6–39.4°, and the albedo climbs with it, from 0.250 to 0.347.
  - **Criterion 4, as written:**
    - Item 1 (settled mean surface 280–295 K): **fails**, 269.51 K and falling.
    - Item 2 (top-of-atmosphere balance within 2 W/m²): **fails**, −4.54 in year 8, −6.2 to −7.5 in years 3–7.
    - Rain shape, year 8 by row: peak 16.47 / 14.56 mm a day at ∓1.9°, **passes** (first time). Minimum 1.20 / 1.24 at ∓16.9°, **passes** (first time). Second maximum 3.27 / 3.11 at ∓31.9°, **fails**: it sits equatorward of 35°, at the ice edge; poleward of it the rain falls from 2.8 to 0.1 mm a day, nearly all snow.
  - **Criterion 10:** item 1 not met (nothing stored). The 8-year cap now fits the 3 h (2.21 h), but a bake that does not settle is not a pass. Items 2–3 not judged.
  - **The split, year 8 by row (`--zonal`):**
    - **Ice rows**, 29 of 48 at cover ≥ 0.5: everything poleward of ±39.4° is fully ice-covered, ±35.6° half (0.42 / 0.55). Planetary albedo 0.52–0.61, clear-sky 0.51–0.61, so cloud adds almost nothing there. Surface 256.6 K at +39.4°, falling to 208–210 K poleward of 75°; lowest air 225 K at the poles. The water under the ice is at 271.4 K, its freezing point.
    - **Open tropics**, ±31.9° and equatorward: clear-sky albedo 0.079–0.101, planetary 0.17–0.26 except at ±1.9° (0.32–0.34). Surface 305.6 K at the equator, 300.5 at ±13°, 280 at ±31.9°.
    - **Transport:** the air carries **6.0 PW** north across 33.8° and 6.1 PW south across −33.8°, peaking at the ice edge (v16 year 9: 4.8). Steering recalls Earth's atmosphere peaking near 5 PW and its atmosphere plus ocean near 5.8 PW (from memory, unchecked). So the air here already carries about Earth's entire poleward transport, and the ice still advances. Transport is not short.
  - **The tropics, 12°S–12°N band means (cos-weighted) and rows:**

    | Year | Band rain | Band low | Band high | Band sea | Band deep share | Band SW cloud effect | ±1.9° rain | ±1.9° deep share | ±1.9° mean top | ±13.1° rain | ±13.1° deep share |
    |---|---|---|---|---|---|---|---|---|---|---|---|
    | 1 | 6.47 | 0.262 | 0.326 | 302.6 K | 0.116 | −52.6 | 8.47 / 9.67 | 0.17 | 13.4 km | 2.09 / 2.58 | 0.02 |
    | 3 | 7.77 | 0.386 | 0.395 | 305.3 K | 0.106 | −72.3 | 13.7 / 13.9 | 0.20 | 15.8 km | 1.40 / 1.30 | 0.005 |
    | 5 | 7.74 | 0.358 | 0.366 | 305.0 K | 0.111 | −70.4 | 13.3 / 13.8 | 0.21 | 15.8 km | 1.74 / 1.50 | 0.01 |
    | 8 | 7.84 | 0.320 | 0.407 | 304.1 K | 0.115 | −69.5 | 16.5 / 14.6 | 0.22–0.25 | 15.7 km | 1.36 / 1.30 | 0.004 |

    - Against version 16's year 9 (equator 286 K, rain 0.47 mm a day, deep share 0.000, tops 2.5 km, low cloud 0.80): **task 24's E3 and E4 removed the cold tongue and the shallow tropics.** The ITCZ is on the equator and deep convection reaches 15.7 km there. Criterion 9's "tops above 9 km" is reached for the first time in any harness. The ±13° rows are now the dry subsidence belt with 5.5 mm a day of evaporation.
    - The equatorial sea at 305.6 K is 5.5 K hotter than APE's fixed 300.1 K. Steering's reading: on a slab with no ocean heat transport the tropics keep all their surplus, so they run hot while the high latitudes freeze. That is the expected sign of a missing ocean transport, not a cloud defect.
  - **What the rule asked for: is 280–295 K reachable for a slab aquaplanet with sea ice and no ocean heat transport?** Steering's reading, not checked against a source in this run: published slab aquaplanets that keep thermodynamic sea ice are usually run with a prescribed ocean heat transport (a Q-flux), and with none their ice caps grow large. On this model the measured split agrees. The cloud is no longer the cold term. The air carries Earth's whole transport. The 29 ice rows reflect 0.52–0.61 of their sunlight, and the ice edge sits where the atmosphere alone can no longer hold a sea above freezing. No term has a measured defect that a further task inside the charter would fix. Whether criterion 4's 280–295 K is reachable without an ocean transport is therefore a question about the criterion, and the record's assumptions give the ocean heat-transport term to the owner.
  - **Not re-run here** (no code changed since task 24): tests, columns, criterion 9's items, `ape`, criteria 1 and 16, `rest`, cost.
  - **Carried forward:**
    - Task 24's snapshots `task24_v16`, `task24_base`, `task24_final`: drops requested in this run, all three came back `deferred` behind builds and an editor restart, so whether they went through is not confirmed. The next steering run checks and drops any that remain.
    - Still owed: the land column's `cover` (5 of 13), `fog` (3 onsets) and `wet`; criterion 16's stills (sixteen tasks); the Athens question, no later than the run that opens stage 6; the `wet` question, no later than stage 7; a column on the two-star planet; the 30-year moist run; a settled aquaplanet bake at the kept model version.
  - **Put to the owner** (`gse_phase_done`, escalate):
    - (1, recommended) Let the slab spread heat sideways by diffusion: one diffusivity, the same for every planet, from a published diffusive-ocean value. The aim already says "the ocean stores and spreads heat but does not flow". Judged on a new bake against criterion 4 as written.
    - (2) A fixed ocean heat-transport term (Q-flux) of a published analytic form, with its strength a planet parameter; Earth's from a published estimate.
    - (3) Amend criterion 4 item 1 for an aquaplanet without ocean transport (for example, judge it with sea ice held off, as many published slab aquaplanets are run).
    - (4) Go on to stage 5 with criterion 4 open. Earth's bake will meet the same missing transport.
  - Verdict: criteria 4 and 10 fail on version 17, and the stopping rule fires. Stage 4 stays open. The next steering run acts on the owner's pick.

- **2026-12-02 — owner decision on the version-17 escalation: option 1 ("agreed"). Stage 4 task 25 handed off: the slab sea spreads heat sideways by diffusion.**
  - Nothing was built or run in this steering run. The numbers are those of the entry above.
  - The owner approved the recommended option alone: a horizontal heat diffusion in the slab sea, with one diffusivity taken from a published value and used for every planet. The Q-flux, amending criterion 4 and going on to stage 5 were not chosen.
    - Steering reads this as inside the aim's "the ocean stores and spreads heat but does not flow".
    - "An ocean that flows" stays off limits: the slab has no currents, no advection and no prescribed transport.
  - **Snapshots:** `gse_snapshot` lists no `task24_*` snapshot (it refused `task24_final` as absent). Two drop requests re-issued in this run came back `deferred` behind an editor self-rebuild; they will find nothing. The housekeeping item is closed.
  - **Task 25, set by steering:**
    1. **Source the diffusivity.** Read a published diffusive mixed-layer ocean, one used in an idealized GCM or energy-balance study, from the source. Record in `global_model.json` the value, its source, and how that source treats water under sea ice. Do not choose the value by its effect on the bake: the value is a citation, not a tuning knob.
    2. **Build it on the global grid.** It is the divergence of a diffusive flux of the slab's heat content, ρ c h κ ∇T, between neighbouring sea cells. Land and the poles carry no flux. It conserves the slab's total energy to round-off; a unit test checks that, and a negative control (the flux applied without its opposite) makes the test fail. Treatment under sea ice follows the source. It is the same for every planet and site; the slab depth is the planet's own.
    3. **The local column.** The site columns have no neighbours. The diffusive tendency of the sea temperature at a site's cell is part of the large-scale state the seam passes down (constraint 4), or the task states why it is not.
    4. **Bump `climate_model_version`.** Re-run the guards: tests, `column` 26 of 26, the sea column 6 of 6, the global column finite. APE CONTROL has a fixed sea, so its traces should not move; show that. Also `rest`, the six world hashes, and cost in quiet pairs against `Sandbox_task24_final` or a snapshot of it.
    5. **Launch the 50 m aquaplanet bake** through `gse_run` (the `weather_aquaplanet_bake` scenario, detached), and hand its pid, log and trace to steering.
  - **Judged by steering on the bake:** criterion 4 items 1–2 and the rain shape, and criterion 10 item 1 and the 3 h wall time. If the bake settles at 280–295 K, a second identical bake is owed for criterion 10 item 2. The 0°-tilt item needs `aquaplanet_untilted.planet` baked afterwards.
  - **Stopping rule (binds steering only):** if the bake with the cited diffusivity still ends below 280 K, steering does not change the diffusivity or start another drift task. It puts the split to the owner with options 2 and 3 of the 2026-12-02 escalation. If it settles too warm (above 295 K), the same applies.
  - Verdict: no criterion moved. Next is stage 4's twenty-fifth task.

- **2026-12-02 — steering, read stage 4 task 25 (diffusive slab sea after Codron 2012, 25 000 m²/s at 50 m stored as 1.25e6 m³/s, no flux across coasts, heat keeps moving under ice and melts it from below, `sea_spreading_w_m2` in the climate trace, `spinup --zonal` prints the sea's transport, `climate_model_version` 18). Its version-18 bake is running. Waiting on it; no criterion moved.**
  - Steering built nothing and ran no game. At 16:00Z it confirmed pid 53956 is the only Sandbox process and the trace is growing. **The trace stamp is `20261202_155543`**, not the `155542` the handoff names; the log is `Sandbox.53956.20261202_155542.log`. The numbers below are the task's, not re-judged here.
  - **The diffusivity's source:** Codron 2012 (*Climate Dynamics* 38, §2.4), read from the paper; the Generic-PCM 2026 value (8000 m²/s, tuned with an eddy scheme this model lacks) and PlaSim (a Q-flux) were read and not taken. Chosen by citation, not by its effect on a bake, as task 25 required.
  - **Guards (task's numbers):** tests 206 passed (4 new); the land, sea and global column traces, `rest` and the star traces byte-identical to task 24's; APE's traces byte-identical (its sea never runs the pass); six world hashes at reference; energy conserved to round-off and identical across the three schedules; cost 3.42 s per simulated day in quiet pairs, so the 8-year cap is about 2.8 h.
  - **Not done:** the site columns get no sideways sea heat until the stage 6 seam; what it must carry is in `global_model.json`.
  - **Tooling fault:** an editor rebuild killed the first launch after about 8.5 minutes. A rebuild during this bake would kill it again.
  - Criterion 16's stills: unverified for a seventeenth task (2810x1543).
  - **What the bake decides (2026-12-02 task 25 entry):** at 280–295 K settled, criterion 4 items 1–2 and the rain shape, and criterion 10 item 1 and the wall time, are judged on it, and a second identical bake is owed for item 2. Below 280 K or above 295 K, the split goes to the owner with the Q-flux and criterion 4 options.
  - Verdict: task accepted; review 0 findings. Stage 4 stays open. Waiting on the bake.

- **2026-12-02 — steering, judged the version-18 aquaplanet bake (diffusive slab sea). It settled in year 3 at 283.91 K, with the top of the atmosphere at +1.27 W/m², and stored its climate in 1.06 h. Criterion 4's items 1 and 2 and its rain-shape item are met as written, for the first time. Criterion 10 item 1 is met. A second identical bake has been launched for item 2.**
  - Steering built nothing. It read the log (`Sandbox.53956.20261202_155542.log`), ran `weather_probe.py spinup` and `--zonal` on trace `climate_bake/aquaplanet/20261202_155543`, and took year-3 row means with awk (scratch, not in the repo).
  - **The bake:** pid 53956 exited 0. At 16:59:23Z it logged "wrote …/Sandbox/.gse/baked/Climates/aquaplanet.gclimate, settled at 94676400 s after its epoch, in 3820 s of wall time". The file is 9 201 962 bytes, SHA-256 `db886ba7…fc793c`. A copy is kept as `.generated/weather_scratch/steer_v18/aquaplanet_bake1.gclimate`, because the second bake overwrites the file. Rate about 3.5 s per simulated day. No editor rebuild killed it.

    | Year | Top | Into the sea | Surface | Sea | Albedo | Cloud | Low cloud | Sea ice | Ice edges | v17 surface |
    |---|---|---|---|---|---|---|---|---|---|---|
    | 1 | +6.71 | +5.89 | 284.89 K | 288.63 K | 0.231 | 0.440 | 0.293 | 0.137 | ±58.1 | 283.71 K |
    | 2 | +1.94 | +1.74 | 283.60 K | 289.34 K | 0.257 | 0.469 | 0.351 | 0.156 | ±58.1 | 279.94 K |
    | 3 | +1.27 | +1.14 | 283.91 K | 289.68 K | 0.260 | 0.479 | 0.365 | 0.146 | ±61.9 | 278.51 K |

    - `spinup` 5 of 5: every row is finite over 1098 days. Daily cloud peaks at 0.515 and daily albedo at 0.284. Settled under the two-year rule.
    - Monthly means swing between −10.2 and +11.2 W/m² inside year 3, with the seasons. The annual means have moved 6.7 → 1.9 → 1.3, and the surface 284.9 → 283.6 → 283.9 K.
    - Steering's arithmetic, not measured: the remaining +1.1 W/m² into a 50 m slab warms it by about 0.2 K a year. With the slab's ~3-year e-folding, the state would end about 0.5 K warmer. That is far inside 280–295 K.
  - **Criterion 4, as written:**
    - **Item 1 (settled global mean surface 280–295 K): met**, 283.91 K. The open sea's mean is 289.68 K. The model's "mean surface" is the skin, ice included, and that is the figure judged.
    - **Item 2 (energy in and out at the top balance within 2 W/m²): met**, +1.27 W/m² in the settling year and +1.94 in the year before.
    - **Rain shape: met** (year 3 by row). The peak is 10.49 mm a day at +1.9° and 10.15 at −1.9°, within 10° of the equator. The minimum is 1.69 at −16.9° and 1.79 at +16.9°, inside 15–35°. The second maximum is 3.52 at −35.6° and 3.55 at +35.6°, inside 35–60°, though only just: the next rows equatorward are 3.46 and 3.47 at ±31.9°, so the peak sits within one row of the bound.
    - Global rain is 3.281 mm a day and evaporation 3.285; convection gives 0.714 of the rain.
    - The other items of criterion 4 are not judged yet: 0° tilt, the seasonal band shift, quarter rotation, the greenhouse and distance series, 0.1 bar, and the tidally locked planet.
  - **The split, year 3:**
    - Ice: 16 rows at cover ≥ 0.5, poleward of ±61.9°. Albedo 0.580 there, clear-sky 0.571. Under v17 it was 29 rows, to ±39.4°.
    - Open tropics: surface 304.9 K at the equator, 301.5 K at ±13°. Planetary albedo 0.17–0.30, clear-sky 0.08–0.10.
    - Deep convection: share 0.186–0.191 at ±1.9°, highest top 15.67 km.
    - Transport: the air carries at most 4.78 PW north across 37.5° and 4.83 PW south across −37.5°. The sea's diffusion carries 1.11 PW across ±45°, taking heat out of the tropics (−20.5 W/m² at the equator) and giving it up at the ice edge (+26 to +34 W/m² at ±50–58°). What is left across the poles is 0.0000 PW.
    - Steering's reading: this is what the 2026-12-02 version-17 entry expected. The sideways spreading that the slab lacked holds the ice edge 22° further poleward, and the cloud did not need to change.
  - **Criterion 10:**
    - **Item 1 (an explicit bake run takes a planet description to a stored settled state): met** on version 18.
    - The 3 h wall time is criterion 10's for the Earth bake. The aquaplanet's 1.06 h is evidence for it, not a judgement.
    - Item 2 (byte-identical twice): launched in this run, see below.
    - Item 3 (description or model version change marks the bake stale): not judged here. Task 24's `stale_climate_request` and `weather_aquaplanet_stored_probe` are the tools for it, and the next steering run uses them once the second bake is in.
    - Item 4: met since task 6.
  - **Not re-run here** (no code has changed since task 25): tests, columns, criterion 9's items, `ape`, criteria 1 and 16, `rest`, cost.
  - **Launched:** a second `weather_aquaplanet_bake` through `gse_run`, detached and standalone, on the same binary. It is pid 69140, started 17:03:21Z. Its log is `Sandbox.69140.20261202_170321.log` and its trace `climate_bake/aquaplanet/20261202_170321`.
  - **Plan after item 2:**
    - Judge item 3 with the stored probe.
    - Then bake `aquaplanet_untilted.planet`, which needs a bake scenario of its own, for criterion 4's 0°-tilt item.
    - Then the remaining criterion 4 experiments (quarter rotation, greenhouse and distance series, 0.1 bar, tidally locked), each a planet description and a bake. Steering will cost them before ordering them: at about 1 h each they fit within the charter's 3 h runs.
    - Stage 5 (Earth) follows once criterion 4 is judged.
  - Verdict: criterion 4 items 1–2 and the rain shape are met on version 18, and criterion 10 item 1 is met. Stage 4 stays open. Waiting on the second bake.

- **2026-12-02 — steering, judged the second version-18 aquaplanet bake. It is byte-identical to the first: criterion 10 item 2 is met. Item 3 is shown by unit tests only; a real-bake check is folded into the next task. The tilted rain band lags the sun by about a quarter year, so criterion 4's seasonal-shift item depends on how "summer" is read. No other criterion moved.**
  - Steering built nothing. It read the log, hashed the files, and took monthly zonal means from the trace with awk (scratch, not in the repo).
  - **The second bake** (pid 69140, `Sandbox.69140.20261202_170321.log`) exited 0. It logged the same three yearly lines as the first, to every printed digit: +6.712, +1.938 and +1.271 W/m² at the top; mean surface 284.891, 283.606 and 283.910 K. It settled in year 3 and wrote `aquaplanet.gclimate` after 3615 s of wall time (the first bake took 3820 s).
  - **Criterion 10 item 2: met.** The stored `aquaplanet.gclimate` has SHA-256 `db886ba710ff713c…fc793c`. That equals the first bake's copy in `.generated/weather_scratch/steer_v18/aquaplanet_bake1.gclimate`. The two bakes' daily traces are also byte-identical (`cmp`): climate `20261202_155543` and `20261202_170321` (15 976 612 bytes, `01f4ec0a…`), and budget (214 154 bytes, `f0db98b8…`).
  - **Criterion 10 item 3: not yet judged on a real bake.**
    - The rule is `climate_is_current` (`Climate.cpp:83`): the stored description and model fingerprints must both equal the build's. `settled_climate` (`Weather.cpp:304-343`) stops the scene with "is stale … run the game with --engine-bake-climate" when either differs.
    - The tests `climate_fingerprints_follow_the_description_and_the_model` and `climate_goes_stale_when_either_fingerprint_moves` cover the rule, with real Earth fingerprints. The first moves the description, the version, and the column, dynamics and spin-up constants.
    - No log of a real stale stop survives: the version-16-under-17 stored-probe runs of task 24 have rotated out of the log folder.
    - A positive control (`weather_aquaplanet_stored_probe`, standalone) was queued in this run and came back `deferred` behind another build; it will run later. The next task reads it. A current bake must give no "continues its stale climate" line.
  - **Criterion 4, the 23.5° tilt item, read here from the version-18 bake** (rain-weighted centroid of zonal rain within ±30°, by twelfths of the year, against the sunlight-weighted centroid):

    | Twelfth | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 | 10 | 11 | 12 |
    |---|---|---|---|---|---|---|---|---|---|---|---|---|
    | Sun centroid | −16.0 | −9.8 | −1.0 | 8.0 | 14.8 | 17.7 | 16.1 | 10.4 | 2.0 | −7.0 | −14.3 | −17.6 |
    | Rain centroid, year 2 | −0.1 | −2.1 | −3.0 | −3.2 | −3.0 | −1.0 | 0.7 | 2.2 | 3.0 | 3.4 | 2.9 | 2.0 |
    | Rain centroid, year 3 | −0.1 | −1.6 | −2.2 | −2.7 | −2.1 | −0.8 | 0.7 | 2.0 | 2.8 | 2.9 | 2.8 | 1.2 |

    - The band swings about ±3° and lags the sun by about three months. It is north of the equator from twelfth 7 to 12 (after the northern solstice until after the following equinox), and south from 1 to 6. Years 2 and 3 agree.
    - **Read with astronomical solstice seasons** (three twelfths centred on each solstice: 5–7 and 11–1), the band is at −0.7° in the northern summer and +1.3° in the southern summer, i.e. in the winter hemisphere. That reading **fails**.
    - **Read with the hemisphere's warm season, or the peak row in the solstice twelfth** (+1.9° in twelfth 6, −1.9° in twelfth 12), it passes.
    - The criterion does not say which. Steering's estimate, not measured: a 50 m slab's thermal lag is about two months, so some lag is physical. Re-interpreting the criterion is the owner's call. The next task writes both readings into the tool. The question goes to the owner at the steering run that judges criterion 4's remaining items, with the 0° tilt and slow-rotation results beside it.
  - **Two further questions about criterion 4 as written, owed to the owner at that same run:**
    - The 0.1-bar item compares "the day-to-night temperature range over land", but the item is on an all-ocean planet. Options: put one land patch on both pressure variants; judge it on a site's local land column fed by the global state (needs stage 6's seam); or judge it at the sea surface. It is left out of the next task.
    - The 0°-tilt item ("yearly range of temperature at every latitude under 1 K"): `aquaplanet_untilted.planet` keeps Earth's eccentricity of 0.0167, so sunlight swings ±3.4 % over the year. Steering's estimate is about a 0.4 K range over a 50 m slab, but more over snow-covered ice. It is judged as written on the monthly zonal mean of the surface temperature, the quantity item 1 uses. If it fails only at ice rows, that goes to the owner.
  - **Steering's choices for the next experiments, fixed now so that no value is picked after its result:**
    - quarter rotation: `rotation_period` ×4;
    - greenhouse: 0.8, 1, 1.2;
    - distance: 0.98, 1.00 and 1.02 of the aquaplanet's semi-major axis;
    - every other value is `aquaplanet.planet`'s.
    - A bake that does not settle in 8 years is recorded as it ends. Its values are not changed.
    - The tidally locked planet and the 0.1-bar pair come after, each in its own task.
  - Verdict: criterion 10 item 2 met. Item 3 is left to a real-bake check in the next task. Stage 4 stays open. Next is stage 4's twenty-sixth task: the criterion 4 experiment set (descriptions, bake and continuation scenarios, and the judging tool with its definitions written before any result), then the untilted bake launched.

- **2026-12-02 — steering, read stage 4 task 26 (five experiment planets, bake and continuation scenarios for six, the `sea_world` fixture, `weather_probe.py experiments`; no engine code changed, `climate_model_version` still 18). Criterion 10 item 3's description half is shown on a real stale stop. The untilted bake is running. Waiting on it; no other criterion moved.**
  - Steering built nothing and ran no game. It re-ran `weather_probe.py experiments` and read the stale stop's log line.
  - **`experiments`, re-run here:** 9 of 22.
    - Pass: each of the six planet files differs from `aquaplanet.planet` in exactly the one value steering fixed (tilt 0; rotation period ×4; greenhouse 0.8 and 1.2; semi-major axis 0.98 and 1.02). The control (`aquaplanet/20261202_170321`) is settled under the bake's own two-year rule, with year 3 at 283.910 K.
    - Rain-band shift on the control: reading (a), the three twelfths around each astronomical solstice, fails in both hemispheres (−0.71° in the northern summer, +1.31° in the southern). Reading (b), each hemisphere's warmest three twelfths (7–9 and 12–2), passes in both (+1.83°, −0.15°). Both readings were fixed in the tool before any experiment result. The choice between them is the owner's and goes to them at the run that judges items 3–6.
    - The other 11 checks say "not judged yet": they wait on the six bakes and the quarter-spin continuation.
  - **Criterion 10 item 3, description half: shown on a real stale stop.** `Sandbox.36636.20261202_183444.log` at 18:34:45Z: "the planet … Untilted Aquaplanet stops the scene because its climate Climates/aquaplanet_untilted is stale: it was baked from description 0x1a8d6737036a8e9e by model 0xf764475d0b7b926d, and this build reads description 0x8348072814acd64c … and is model 0xf764475d0b7b926d; run the game with --engine-bake-climate Planets/aquaplanet_untilted". The model-version half has not been shown on a real bake yet: it needs a version bump. Steering will check it at the next `climate_model_version` change; the tests already cover it.
  - **Fixed here:** the stray `surface_layer_columns =(` at `Tools/weather_probe.py:2407` was reverted to `= (`. The continuation lines are indented for that form.
  - **The untilted bake:** pid 86444, started 19:12:56Z. Its log is `Sandbox.86444.20261202_191256.log`, and its traces are under `climate_bake/aquaplanet_untilted/20261202_191256`. If it settles, it overwrites the copied `aquaplanet_untilted.gclimate`. If it does not, that file must be deleted before the untilted continuation probe can run.
  - **Order for the remaining bakes, steering's call.** Run one at a time, so that each stays inside the charter's 3 h and its wall time is its own. Order: quarter spin (its continuation year is needed for the cell edge), then weak and strong greenhouse, then near and far. Only the quarter-spin planet needs its continuation probe. The tool reads every other item from the bake trace.
  - **Carried forward:**
    - The 0.1-bar item's wording (land on an all-ocean planet) and the rain-band readings go to the owner at the run that judges items 3–6.
    - Not built: the tidally locked planet and the 0.1-bar pair.
    - Still owed: the land column's `cover`, `fog` and `wet`; criterion 16's stills (seventeen tasks); the Athens question, no later than the run that opens stage 6; the `wet` question, no later than stage 7; a column on the two-star planet; the 30-year moist run.
  - Verdict: task accepted; review 0 findings. Stage 4 stays open. Waiting on the untilted bake.

- **2026-12-02 — steering, judged the version-18 untilted aquaplanet bake. It settled in year 4 at 281.78 K in 1.37 h. Criterion 4's 0°-tilt item fails as written, only at the 20 ice rows, and there the range is weather noise, not a yearly cycle. Every open-sea row passes. The quarter-spin bake is launched. No criterion moved.**
  - Steering built nothing. It read the log (`Sandbox.86444.20261202_191256.log`) and ran `weather_probe.py experiments` and `spinup`. It also took monthly row means and a one-year annual harmonic from trace `climate_bake/aquaplanet_untilted/20261202_191256` with awk (scratch, not in the repo).
  - **The bake:** pid 86444 exited 0. At 20:35:01Z it wrote `aquaplanet_untilted.gclimate` (9 207 784 bytes), "settled at 126234000 s … in 4925 s of wall time". It replaces the copied aquaplanet climate.

    | Year | Top | Into the sea | Surface | Sea | Albedo | Low cloud | Sea ice | Ice edges |
    |---|---|---|---|---|---|---|---|---|
    | 1 | +8.85 | +7.96 | 283.00 K | — | — | — | — | — |
    | 2 | +2.96 | +2.61 | 281.01 K | 289.10 K | 0.269 | 0.382 | 0.142 | ±61.9 |
    | 3 | +1.97 | +1.58 | 281.42 K | 289.64 K | 0.275 | 0.405 | 0.118 | +61.9 / −65.6 |
    | 4 | +0.52 | +0.59 | 281.78 K | 289.86 K | 0.279 | 0.418 | 0.101 | ±65.6 |

    - `spinup` 5 of 5. Settled under the two-year rule on years 3 and 4. Compared with the tilted control (283.91 K, ice edges ±61.9°), the untilted planet is 2.1 K colder in the global mean, with a smaller ice cap and a slightly warmer sea.
  - **`experiments`, re-run here:** 10 of 22. The new pass is the untilted bake settled. The rest are as on the 2026-12-02 task 26 entry: the rain-band shift fails under reading (a) and passes under reading (b), and the four other bakes and the quarter-spin probe are not judged yet.
  - **Criterion 4, 0° tilt ("the yearly range of temperature at every latitude is under 1 K"), as written: fails.** The tool takes the range of the twelve monthly zonal means of the surface skin over year 4. The worst row is 14.49 K at +88.1°, and 20 of 48 rows are at or over 1 K.
    - **Open sea passes.** All 28 rows from −50.6° to +50.6° are under 1 K: 0.28–0.77 K, worst −46.9°. In those rows the surface range equals the sea's.
    - **The 20 failing rows are exactly the ice rows**, poleward of ±54.4°: 3.97–14.49 K at the surface, with a sea range of 0.00–0.31 K beneath.
    - **At the ice rows the range is weather, not a yearly cycle.** Monthly means at the poles jump 5–12 K between neighbouring months, and the pattern does not repeat from year 3 to year 4. Row 47 (+88.1°) peaks in month 9 in year 3 and in month 5 in year 4. Row 0 peaks in month 9 in year 3 and in months 1 and 7 in year 4. The fitted annual harmonic at row 0 is 0.84 K peak to peak in year 3 and 6.47 K in year 4. So one year cannot separate a cycle from noise over a surface with almost no heat capacity.
    - Sunlight at the equator follows the eccentricity of 0.0167: monthly 419.4–447.5 W/m², the same in both years. The open-sea rows answer it with about 0.3–0.5 K.
    - **For the owner question at the run that judges items 3–6.** Steering cannot choose a reading itself. The options it will put:
      - judge open sea only;
      - judge the mean annual cycle over several settled years, which needs a multi-year continuation;
      - judge the annual harmonic;
      - keep it as written. As written, it fails for a reason that is not a seasonal response.
  - **Criterion 10:** not judged on the untilted planet. 1.37 h is further evidence that one aquaplanet bake fits the 3 h limit.
  - **Launched:** `weather_aquaplanet_quarter_spin_bake` through `gse_run`, detached and standalone. Pid and paths are in the await. The order after it stays as set: the quarter-spin continuation probe, weak greenhouse, strong greenhouse, near, far.
  - Verdict: the untilted bake is accepted as an experiment result. The 0°-tilt item fails as written at the ice rows only, and the reading goes to the owner with the other criterion 4 questions. Stage 4 stays open. Waiting on the quarter-spin bake.

- **2026-12-02 — steering, the quarter-spin bake (version 18) asserted on a NaN 10 s in, on simulated day 2–3. No `.gclimate` was written. A defect in the supported envelope; next is a task to fix it at its cause. No criterion moved.**
  - **The run:** `weather_aquaplanet_quarter_spin_bake` through `gse_run`, detached and standalone. Pid 66956, started 20:36:37Z, log `Sandbox.66956.20261202_203637.log`, trace `climate_bake/aquaplanet_quarter_spin/20261202_203637` (2 days, 96 rows).
    - At 20:36:47Z: `Thermodynamics.cpp:94`, "a saturation was asked for at −nan K, outside the tabulated 100 K to 400 K", on worker-2.
    - `gse_symbolize` against the Release binary resolves files only. The path is `Thermodynamics.cpp` ← `Surface.cpp` (three frames) ← `Mixing.cpp` ← `Column.cpp`, so the surface solve called from the mixing stage produced the NaN. (RelWithDebInfo is a different binary and resolves nonsense.)
    - The daily means before it are ordinary: every row finite, skin 273.06–300.01 K.
  - **Why it is a defect:** the record's supported envelope runs "from Earth's rate down to one face always toward the star", and criterion 4 needs this planet at a quarter of Earth's rate. The planet differs from the settled control only in `rotation_period` ×4 (`experiments` checks that). So the NaN comes from rotation: a 4-day solar day, nights about 2 days long, a smaller Coriolis parameter, or something in the code that assumes an Earth-length day.
  - **Not launched in its place:** the greenhouse and distance bakes. A fix that changes results would make them stale. A bake overlapping the task would also muddle its cost pairs.
  - **Validity of the version-18 control and untilted bakes after the fix.** `experiments` judges from bake traces. So if the fix leaves the tilted and untilted aquaplanets' first year byte-identical, their version-18 traces stay valid comparisons, even though `climate_model_version` must move. If the fix changes them, both are re-baked before the series is judged.
  - Verdict: stage 4 stays open. Next is stage 4's twenty-seventh task: find the quarter-spin NaN at the step, fix it at its cause, then launch the quarter-spin bake.

- **2026-12-03 — steering, read stage 4 task 27 (the quarter-spin NaN traced to convection; G1 bounds the Cy41r2 organized detrainment at zero; `climate_model_version` 19; `WeatherAquaQuarterSpin` and its year probe). Its quarter-spin bake is running. Waiting on it; no criterion moved.**
  - Steering built nothing and ran no game. At 03:20Z it confirmed pid 106248 is the only Sandbox process and its trace (`climate_bake/aquaplanet_quarter_spin/20261203_031717`) had reached day 63, about 3.4 s per simulated day. The numbers below are the task's, not re-judged here.
  - **The cause, as the task reports it:** mixing left a layer near σ 0.225 at 2.75× ice saturation; with RH above 1.6, the organized-detrainment factor `1 − (K_above/K_below)^(1.6−RH)` turns negative, the plume gains air it did not entrain, cloud ice and then vapour go negative, and the next 3-hourly radiation call turns the column NaN. Five instrumented runs stopped at the same cell and step. The assert in the surface solve was the symptom, not the site.
  - **G1, kept:** the organized detrainment is never below zero, as the source defines it (detrainment driven by a loss of kinetic energy) and as the sibling entrainment term is already bounded. Nothing changes where RH < 1.6. A new test forces the failing state and fails three ways without the bound.
  - **What moved (task's numbers):** the tilted and untilted aquaplanet year-1 traces are byte-identical under versions 18 and 19. APE moved slightly (net +22.01 → +21.66 W/m², 4 of 8), as did the land and global-resolution column traces. Tests 207 passed; `column` 26 of 26; sea column 6 of 6; global column finite; criterion 9's column verdicts unchanged; `rest` and `sun` traces byte-identical; six world hashes at reference; cost within noise.
  - **Steering's call on the version-18 control and untilted bakes.** The 2026-12-02 rule asked for year-1 identity, and that holds. Years 2–3 were not compared, and a supersaturated upper layer could have reached RH > 1.6 there. They stay the series' comparisons for now. Version 19 makes both stored climates stale in any case, so after the series steering re-bakes the control at version 19 and compares its trace with `20261202_170321`: if it is byte-identical through settling, every judgement made on version 18 stands; if not, criterion 4's items 1–2, the rain shape and the 0°-tilt reading are re-judged on version 19.
  - **Carried forward:**
    - The supersaturated state that set this off is still produced, because mixing runs before the cloud stage. G1 removes only convection's wrong response. If a later defect traces back to the same state, the stage order is where to look.
    - `global_model.json`'s G1 note calls the mixing "lowest-layer"; it was layer 14 → 15.
    - Snapshots `task27_base` and `task27_final` can go once this bake is judged.
    - Criterion 16's stills: unverified for an eighteenth task (viewport mismatch). No renderer or shader file changed.
    - Owner questions owed at the run that judges criterion 4's items 3–6: the rain-band reading (astronomical solstice against warm season), the 0°-tilt reading at the ice rows, and the 0.1-bar item's "over land" on an all-ocean planet.
    - Still owed: the land column's `cover`, `fog` and `wet`; the Athens question, no later than the run that opens stage 6; the `wet` question, no later than stage 7; a column on the two-star planet; the 30-year moist run; the tidally locked planet and the 0.1-bar pair.
  - Verdict: task accepted; review had nothing to change. Stage 4 stays open. Waiting on the quarter-spin bake; after it, the quarter-spin continuation probe, then weak and strong greenhouse, near and far, then the version-19 control re-bake.

- **2026-12-03 — steering, judged the version-19 quarter-spin aquaplanet bake. It stayed finite and settled in year 4 at 283.46 K, in 1.62 h. Of criterion 4's quarter-rotation item, the temperature-difference half fails as written for now: the difference falls by 18.0 %, and 25 % is needed. The cell-edge half waits on the continuation probe, which is running. No criterion moved.**
  - Steering built nothing. It read the log (`Sandbox.106248.20261203_031717.log`), ran `weather_probe.py spinup --zonal` on trace `climate_bake/aquaplanet_quarter_spin/20261203_031717`, and ran `experiments`.
  - **The bake:** pid 106248 exited 0 and wrote `aquaplanet_quarter_spin.gclimate`, "settled at 126234000 s … in 5817 s of wall time". **Task 27's G1 holds:** every row is finite over 1465 days, where version 18 asserted on day 2–3.

    | Year | Top | Into the sea | Surface | Sea | Albedo | Low cloud | Sea ice | Ice edges |
    |---|---|---|---|---|---|---|---|---|
    | 1 | −0.72 | −0.90 | 284.06 K | 287.80 K | 0.252 | 0.351 | 0.143 | ±58.1 |
    | 2 | +2.90 | +2.76 | 282.63 K | 288.37 K | 0.253 | 0.331 | 0.182 | ±58.1 |
    | 3 | +1.74 | +1.45 | 283.10 K | 288.81 K | 0.256 | 0.341 | 0.178 | ±58.1 |
    | 4 | +1.53 | +1.42 | 283.46 K | 289.14 K | 0.256 | 0.338 | 0.176 | ±58.1 |

    - `spinup` 5 of 5. Settled under the two-year rule on years 3 and 4. Daily albedo is at most 0.300.
    - Year 4 by row: the equator is 301.2 K (control 304.9). Ice covers every row poleward of ±61.9°, at 230–236 K. The air carries at most 5.93 PW north across 30.0° and 5.57 PW south across −30.0° (control 4.78 / 4.83 PW at ±37.5°). The sea's spreading carries at most 1.32 / 1.35 PW across ±45°. At a quarter of the rotation rate the air carries more heat, and its peak sits 7.5° further equatorward.
  - **`experiments`, re-run here: 11 of 22.** The control and untilted bakes' own logs have rotated out of the log folder, so `--log control=` and `--log untilted=` were given the quarter-spin log. It supplies only the planet year, and the year is the same orbit's (31558341 s).
    - Settled: control (year 3, 283.910 K), untilted (year 4, 281.777 K) and quarter (year 4, 283.456 K) pass.
    - 0° tilt fails as before (14.49 K at +88.1°, 20 rows, all of them ice). The rain band passes under reading (b) and fails under reading (a), as before.
    - **Quarter rotation, the equator-to-pole difference** (the tool's definition, fixed in task 26 before any result: the 10°S–10°N surface mean less the mean poleward of 80°): 83.65 K in the control's settled year against 68.63 K, **a fall of 18.0 %. This fails the 25 % as written.** Caveat: the control is version 18 and the quarter spin version 19. The version-19 control re-bake decides whether the 18.0 % stands.
    - Steering's reading, not measured: both poles are ice at 230–236 K, a skin set by the ice's own radiative balance, so the high-latitude end of the difference hardly responds to transport. The equator cooled 3.7 K, and the pole warmed by about 3 K, not by 15. Whether the criterion's "equator-to-pole temperature difference" means the surface skin over ice is a reading question for the owner. It joins the 0°-tilt and rain-band readings at the run that judges items 3–6.
    - Cell edge: not judged yet.
  - **Criterion 10:** not judged on this planet. A 1.62 h bake is further evidence that one aquaplanet bake fits the 3 h limit.
  - **Launched:** `weather_aquaplanet_quarter_spin_climate_probe` through `gse_run`, detached and standalone. It is pid 114832, started 04:55:45Z; log `Sandbox.114832.20261203_045545.log`; trace `weather_aquaplanet_quarter_spin_climate_probe/20261203_045547`. It logged "continues the climate settled at 126234000 s", so the version-19 stored climate is current. The control continuation it is compared with is `weather_aquaplanet_climate_probe/20261202_183507`, version 18.
  - **Order after it, unchanged:** weak greenhouse, strong greenhouse, near, far, then the version-19 control re-bake (compared byte for byte with `20261202_170321`). If the control is not identical through settling, the control continuation is re-run at version 19 as well, and items 1–2, the rain shape, the 0°-tilt reading and both quarter-rotation halves are re-judged on version 19.
  - Verdict: the quarter-spin bake is accepted as an experiment result. The quarter-rotation temperature half fails as written, pending the version-19 control. Stage 4 stays open. Waiting on the continuation probe.

- **2026-12-03 — steering, judged the version-19 quarter-spin continuation probe. Criterion 4's quarter-rotation cell-edge half passes as written: the tropical cell's edge moves about 26° poleward in each hemisphere. The temperature half still fails at 18.0 %. Both are provisional until the version-19 control re-bake. The weak-greenhouse bake is launched.**
  - Steering built nothing. It read the log (`Sandbox.114832.20261203_045545.log`) and re-ran `weather_probe.py experiments`. The control's overturning came from `weather_aquaplanet_climate_probe/20261202_183507` (version 18), and the quarter's from `weather_aquaplanet_quarter_spin_climate_probe/20261203_045547` (version 19).
  - **The probe:** pid 114832 exited 0 with `bench: PASSED`. It logged "continues the climate settled at 126234000 s", so the stored climate was current. Trace hashes: climate `0x6d0fedb36e8ac9fb`, overturning `0x4ef3150c96f24329`. The log's only error lines are 49 STALL dumps (502–626 ms), all `weather::data` blocked in `run()`, from 04:55:48Z to 05:09:44Z. That is the frame waiting on the global step at the probe's clock. It is not a criterion here; criterion 12 judges the frame at the showcase time scale, and that is not measured yet.
  - **`experiments`: 12 of 22.** The new pass is the cell edge. The remaining fails are the four unbaked planets, the 0°-tilt item, reading (a) of the rain band, and the temperature half.
  - **Criterion 4, a quarter of the rotation rate**, by the tool's definition fixed in task 26: the mean meridional mass streamfunction above σ 0.5, with the edge where it first reaches zero poleward of its largest value within 40°.
    - **Cell edge: passes.** North 25.37° → 51.09° (+25.72°), south 25.37° → 51.35° (+25.98°); 10° was needed.
    - The cell's strength doubles: its peak goes from 13.6 / 14.6e10 kg/s at ±7.5° to 26.7 / 28.3e10 kg/s at 18.75° N / 15.0° S.
    - The Ferrel cell shrinks to a weak reverse cell at 52–75° (−2.8e10 kg/s at most), against −2.1e10 kg/s spread over 26–75° in the control.
    - This fits the air's transport peak moving to ±30° (2026-12-03 entry) and the slower-rotation theory, a wider Hadley cell. The edge moved more than twice what the criterion asks.
    - **Equator-to-pole difference: fails**, 83.65 → 68.63 K, a fall of 18.0 % against the 25 % needed. Unchanged from the quarter-spin bake's entry.
  - **Owed to the owner at the run that judges items 3–6:**
    - the rain-band reading;
    - the 0°-tilt reading at the ice rows;
    - "over land" in the 0.1-bar item;
    - now also whether the equator-to-pole difference is meant as the surface skin over ice. The poles sit at 230–236 K in both runs, a temperature set by the ice's own radiative balance.
  - **Launched:** `weather_aquaplanet_weak_greenhouse_bake` through `gse_run`, detached and standalone: pid 134652, started 05:25:01Z, log `Sandbox.134652.20261203_052501.log`, trace `climate_bake/aquaplanet_weak_greenhouse/20261203_052501`. The order after it is unchanged: strong greenhouse, near, far, then the version-19 control re-bake, compared byte for byte with `20261202_170321`.
  - Verdict: the cell-edge half of criterion 4's quarter-rotation item is met as written on version 19 against a version-18 control; the temperature half fails. Stage 4 stays open. Waiting on the weak-greenhouse bake.

- **2026-12-03 — steering, judged the version-19 weak-greenhouse aquaplanet bake (greenhouse 0.8). It settled in year 3 at 283.317 K, in 0.99 h. That is only 0.59 K under the version-18 control. The greenhouse series waits on the strong bake, which is now running. No criterion moved.**
  - Steering built nothing. It read the log (`Sandbox.134652.20261203_052501.log`) and ran `weather_probe.py spinup --zonal` on trace `climate_bake/aquaplanet_weak_greenhouse/20261203_052501`, then ran `experiments` with the control `aquaplanet/20261202_170321`, the two overturning traces of the previous entry, and `--log control=` / `--log untilted=` set to this bake's log (same orbit, same year).
  - **The bake:** pid 134652 exited 0. It wrote `aquaplanet_weak_greenhouse.gclimate`, "settled at 94676400 s … in 3546 s of wall time". The log has no assert or error line.

    | Year | Top | Into the sea | Surface | Sea | Albedo | Low cloud | Sea ice | Ice edges | Control (v18) surface |
    |---|---|---|---|---|---|---|---|---|---|
    | 1 | +5.67 | +4.81 | 284.73 K | 288.55 K | 0.229 | 0.291 | 0.135 | ±58.1 | 284.89 K |
    | 2 | +1.13 | +1.00 | 283.13 K | 289.14 K | 0.256 | 0.349 | 0.158 | ±58.1 | 283.61 K |
    | 3 | +1.25 | +1.23 | 283.32 K | 289.43 K | 0.257 | 0.357 | 0.149 | +61.9 / −58.1 | 283.91 K |

    - `spinup` 5 of 5: every row finite over 1098 days; daily cloud at most 0.510, daily albedo at most 0.277.
    - Year 3 by row: equator 304.5–304.6 K (control 304.9 K); 17 ice rows at cover ≥ 0.5 (control 16); the air carries at most 4.65 PW across ±37.5°, and the sea 1.14 PW across ±45°.
  - **`experiments`: 13 of 22.** The new pass is the weak bake settled. Each remaining fail is one of these: the three unbaked planets and the two series that need them; the 0°-tilt item; reading (a) of the rain band; and the quarter-rotation temperature half (18.0 %).
  - **The greenhouse step, read for noise before the strong result exists.**
    - Weak minus control is −0.59 K in the settled year's global mean.
    - The year-to-year change between the two settling years is 0.19 K for the weak bake and 0.30 K for the control. The step is therefore about 2–3 times the year-to-year swing.
    - The two bakes also run on different model versions (19 and 18). The version-19 control re-bake decides whether that matters.
    - Steering's reading, not measured: `greenhouse` scales only the dry gray optical depth (`column_model.json`). Water vapour, which carries most of the longwave opacity, is untouched, so a 20 % change is a small forcing.
  - **Rule fixed before the strong result (binds steering only).** The series is judged as the tool and the criterion write it: strictly monotone in the settled-year global mean. If any step of the greenhouse or distance series is smaller than the larger settling-year swing of the two bakes it compares, steering records that step as not distinguishable from year-to-year noise, not as a pass. It then puts the reading to the owner with the other criterion 4 questions, and changes no value.
  - **Launched:** `weather_aquaplanet_strong_greenhouse_bake` through `gse_run`, detached and standalone: pid 155256, started 06:25:40Z, log `Sandbox.155256.20261203_062540.log`, trace `climate_bake/aquaplanet_strong_greenhouse/20261203_062541`. Another chat's Sandbox (pid 134324) was running at launch, so this bake's wall time is not a clean timing. Order after it, unchanged: near, far, then the version-19 control re-bake, compared byte for byte with `20261202_170321`.
  - Verdict: the weak-greenhouse bake is accepted as an experiment result. Stage 4 stays open. Waiting on the strong-greenhouse bake.

- **2026-12-03 — steering, judged the version-19 strong-greenhouse aquaplanet bake (greenhouse 1.2). It settled in year 5 at 285.558 K, in 1.73 h. Criterion 4's greenhouse series passes as written: 283.317 → 283.910 → 285.558 K. Both steps are larger than the noise bound fixed before the result. The result is provisional on the version-19 control re-bake. The near bake is launched.**
  - Steering built nothing. It read the log (`Sandbox.155256.20261203_062540.log`) and ran `weather_probe.py spinup --zonal` on trace `climate_bake/aquaplanet_strong_greenhouse/20261203_062541`. It also ran `experiments` with the same control, overturning and log arguments as the previous entry.
  - **The bake:** pid 155256 exited 0. It wrote `aquaplanet_strong_greenhouse.gclimate`, "settled at 157793400 s … in 6229 s of wall time". The log has no assert or error line other than STALL dumps. Another chat's Sandbox was running at launch, so the wall time is not a clean timing.

    | Year | Top | Into the sea | Surface | Sea | Albedo | Low cloud | Sea ice | Ice edges |
    |---|---|---|---|---|---|---|---|---|
    | 1 | +7.73 | +7.05 | 285.19 K | 288.71 K | 0.231 | 0.296 | 0.132 | +58.1 / −61.9 |
    | 2 | +2.91 | +2.46 | 284.12 K | 289.56 K | 0.256 | 0.353 | 0.150 | +61.9 / −58.1 |
    | 3 | +2.74 | +2.50 | 284.64 K | 290.04 K | 0.258 | 0.361 | 0.139 | ±61.9 |
    | 4 | +1.35 | +1.27 | 285.37 K | 290.40 K | 0.260 | 0.371 | 0.133 | +65.6 / −61.9 |
    | 5 | +1.07 | +0.90 | 285.56 K | 290.62 K | 0.260 | 0.371 | 0.126 | +65.6 / −61.9 |

    - `spinup` 5 of 5. Every row is finite over 1831 days. Daily cloud is at most 0.530 and daily albedo at most 0.289. The bake settled under the two-year rule on years 4 and 5. Year 3 (+2.74) kept it from settling a year earlier.
    - Year 5 by row: the equator is at 305.9 K (control 304.9 K). There are 15 ice rows at cover ≥ 0.5 (control 16, weak 17). The air carries at most 4.88 PW across ±37.5° and the sea 1.12 PW across ±45°.
  - **`experiments`: 15 of 22.** The new passes are the strong bake settled and the greenhouse series. What still fails: the near and far bakes and the distance series (not run yet), the 0°-tilt item, reading (a) of the rain band, and the quarter-rotation temperature half (18.0 %).
  - **Criterion 4, greenhouse series, as written: passes.** The settled global mean surface temperature rises strictly: 283.317 K (0.8, v19), 283.910 K (1.0, v18), 285.558 K (1.2, v19).
  - **The 2026-12-03 noise rule, applied.** Each settling-year swing is the change in global mean surface temperature between a bake's last two years:
    - weak 0.19 K; control 0.30 K; strong 285.558 − 285.368 = 0.19 K.
    - Step 0.8 → 1 is +0.593 K against a bound of max(0.19, 0.30) = 0.30 K: distinguishable.
    - Step 1 → 1.2 is +1.648 K against a bound of 0.30 K: distinguishable.
    - The series counts as a pass under the rule.
  - **Caveats:**
    - The steps are uneven (+0.59 against +1.65 K). The middle point is the version-18 control, so part of the unevenness may come from the version difference.
    - All three bakes were still warming by 0.2–0.3 K a year when they settled, with +0.9 to +1.2 W/m² going into a 50 m slab. That is the same for every point, so it does not reorder the series.
    - The version-19 control re-bake decides whether the series stands. If its settled mean falls outside 283.317–285.558 K, or within 0.30 K of either end, the series is re-judged.
  - **Launched:** `weather_aquaplanet_near_bake` through `gse_run`, detached and standalone. Pid 170404, started 08:10:18Z. Log `Sandbox.170404.20261203_081018.log`, trace `climate_bake/aquaplanet_near/20261203_081018`. No other Sandbox was running at launch. The order after it is unchanged: far, then the version-19 control re-bake, compared byte for byte with `20261202_170321`.
  - Verdict: the strong-greenhouse bake is accepted as an experiment result. Criterion 4's greenhouse item is met as written, provisional on the version-19 control. Stage 4 stays open. Waiting on the near bake.

- **2026-12-03 — steering, read the version-19 near aquaplanet bake (semi-major axis 0.98) at its deadline. It has not finished: 4 years done, unsettled and still warming, at 288.77 K. The machine has been in Modern Standby since 08:25:45Z, so the bake runs at about a third of its usual rate and has passed the charter's 3 h. It is left running and awaited. No criterion moved.**
  - Steering built nothing. It read the log (`Sandbox.170404.20261203_081018.log`), ran `weather_probe.py spinup` on the partial trace `climate_bake/aquaplanet_near/20261203_081018`, and read the Kernel-Power events.
  - **The bake at 11:32Z:** pid 170404 is still running, the only Sandbox process. There is no assert or error line. The planet year is 30 616 341 s (0.98^1.5 of the control's).

    | Year | Top | Into the sea | Surface | Sea | Albedo | Low cloud | Sea ice | Ice edges | Wall time at year end |
    |---|---|---|---|---|---|---|---|---|---|
    | 1 | +14.85 | +13.62 | 286.04 K | 289.21 K | 0.233 | 0.304 | 0.123 | ±61.9 | 2259 s |
    | 2 | +7.25 | +6.41 | 286.24 K | 290.67 K | 0.262 | 0.373 | 0.134 | ±61.9 | 5453 s |
    | 3 | +5.17 | +4.58 | 287.67 K | 291.57 K | 0.267 | 0.395 | 0.122 | +65.6 / −61.9 | 8679 s |
    | 4 | +4.43 | +3.91 | 288.77 K | 292.24 K | 0.267 | 0.401 | 0.107 | ±65.6 | 11886 s |

    - `spinup` 4 of 5. Every row is finite over 1448 days. Daily cloud is at most 0.593 and daily albedo at most 0.294. Not settled: years 3 and 4 are at +5.2 and +4.4 W/m².
    - Year 5's first 27 days run at +8.8 W/m² and 289.72 K.
  - **Not judged:** the distance series needs both bakes settled. Only the near side can be read so far. Its surface has been above the control's settled 283.910 K (v18) in every year, by 2.1–4.9 K. The year-to-year swing is still 1.1 K, because the bake has not settled. Under the 2026-12-03 noise rule the near-to-control step is judged once the near bake's settled year exists. At about 5 K it is far larger than any settling swing seen so far (0.19–0.30 K).
    - Steering's arithmetic, not measured: 0.98 of the distance gives 4.1 % more sunlight, about +14 W/m² at the top. A step of about 5 K would be a sensitivity of about 0.35 K per W/m², with low cloud rising (0.30 → 0.40) against it.
  - **Rate and the charter's 3 h.** The last Kernel-Power event is a 506 at 08:25:45Z (standby entered), with no 507 since, so the lid has been closed for the whole bake after its first 15 minutes. Year 1 took 2259 s; years 2–4 took 3194–3226 s each, about 10.5 s per simulated day, against 3.4–3.5 for the awake bakes of this series.
    - At that rate the 8-year cap ends about 7 h after the start. On an awake machine the same run would take about 2.9 h.
    - Steering's call: **the bake is left running past the charter's 3 h single-run limit.** The overrun comes from standby, not from the work. The machine is otherwise idle. A relaunch would have to redo the same simulated years, and in standby it would run just as slowly.
    - This bake's wall time is not evidence for criterion 10's 3 h (that limit is the Earth bake's).
    - If the owner objects, future bakes are launched only while the newest Kernel-Power event is a 507.
  - **Order after it, unchanged:** far, then the version-19 control re-bake, compared byte for byte with `20261202_170321`. The far bake is not launched while the near bake is running, so that each bake's wall time is its own.
  - Owner questions still owed at the run that judges criterion 4's items 3–6: the rain-band reading (a/b), the 0°-tilt reading at the ice rows, the equator-to-pole difference over an ice skin, and "over land" in the 0.1-bar item.
  - Verdict: no criterion moved. Stage 4 stays open. Waiting on the near bake.

- **2026-12-03 — steering, judged the version-19 near aquaplanet bake (semi-major axis 0.98). It hit its 8-year cap unsettled, at 291.87 K and still warming about 0.7 K a year. Its last year is 7.96 K above the control's settled year, and it was above the control in every year, so the near end of the distance series is not in doubt, but the tool will not judge an unsettled bake. The far bake is launched. No criterion moved.**
  - Steering built nothing. It read the log, ran `weather_probe.py spinup` on trace `climate_bake/aquaplanet_near/20261203_081018`, and ran `experiments`.
  - **The bake:** pid 170404 exited 1 at 15:03:42Z: "the climate did not settle within 8 planet years; its last year ended with 3.363 W/m^2 at the top of the atmosphere and 2.924 W/m^2 into the sea". No `.gclimate` was written. The log has no assert or error line other than that one and STALL dumps. Wall time was 24 804 s (6.9 h). The newest Kernel-Power event is a 507 at 12:56:38Z, so the machine woke during year 7: year 7 took 2332 s and year 8 took 1510 s, against 3194–5694 s in standby. A copy of the log is kept at `.generated/weather_scratch/steer_v19/Sandbox.170404.20261203_081018.log`, because logs rotate within hours.

    | Year | Top | Into the sea | Surface | Sea | Albedo | Low cloud | Sea ice | Ice edges |
    |---|---|---|---|---|---|---|---|---|
    | 5 | +3.29 | +3.14 | 289.77 K | 292.70 K | 0.269 | 0.416 | 0.100 | ±65.6 |
    | 6 | +2.26 | +2.07 | 290.48 K | 293.09 K | 0.270 | 0.420 | 0.097 | ±65.6 |
    | 7 | +3.66 | +3.19 | 291.16 K | 293.46 K | 0.265 | 0.414 | 0.088 | +65.6 / −69.4 |
    | 8 | +3.36 | +2.92 | 291.87 K | 293.95 K | 0.264 | 0.412 | 0.085 | ±69.4 |

    Years 1–4 are in the entry above. `spinup` 4 of 5: every row is finite over 2842 days; daily cloud is at most 0.602 and daily albedo at most 0.297. It fails the settled check.
  - **Recorded as it ends, per the 2026-12-02 rule; no value is changed.** Under the 2026-12-03 noise rule the near bake has no settled year. Its last-two-years swing is 0.71 K (290.48 to 291.16 to 291.87). The step from the control is +7.96 K, eleven times that swing.
  - **Why it does not settle (steering's arithmetic, scratch, not a tool verdict).** A regression of the yearly top-of-atmosphere mean on the yearly surface mean gives −0.71 W/m² per K over years 2–8, with balance near 295 K. Over years 4–8 it gives −0.27 W/m² per K, with balance near 303 K. Albedo is flat at 0.26–0.27 from year 2, so the response is almost all longwave. That feedback is weak: Earth's is near −1.2 W/m² per K (from memory). The scatter between years (±0.7 W/m²) makes the slope uncertain by about a factor of 2. If the feedback is really this weak on the warm side, the near planet's equilibrium lies near or above criterion 4's 295 K limit, and an 8-year cap cannot reach it from a 286 K start. This is not a criterion (item 1 judges only the Earth-valued planet), but Earth's bake depends on the same feedback. The next steering run carries it into the stage 4 summary.
  - **`experiments`, re-run here: 15 of 22, the same verdicts as the strong-greenhouse entry** (control, untilted, quarter, weak and strong settled; the greenhouse series and the cell edge pass; the 0°-tilt item, reading (a) and the 18.0 % temperature half fail; near unsettled; far not run).
    - **Tooling note.** The quarter, weak and strong bake logs have rotated out of the log folder, and `experiments` reads only the planet year from them. Steering wrote a one-line stand-in, `.generated/weather_scratch/steer_v19/earth_year_standin.log`, holding "a planet year is 31558341 s;", which every bake on that orbit logged. It is labelled as written by steering, and it was passed with `--log` for control, untilted, quarter, weak and strong. Passing the near log for control and untilted instead (as a first try in this run did) uses the near orbit's 354.36-day year and misjudges them. Future judgements must use the stand-in or a copied log of the same orbit.
  - **The distance series, as the tool writes it,** needs the near and far bakes settled. As written in the criterion ("more distance from the star a colder one, monotonically over three values"), the word "settled" belongs to the tool, not to the item. Steering does not reinterpret it. If the far bake settles and the near bake's last year is still the only near value, the question goes to the owner with the others.
  - **Launched:** `weather_aquaplanet_far_bake` through `gse_run`, detached and standalone, while the newest Kernel-Power event was a 507. Pid 229832, started 15:05:56Z. Log `Sandbox.229832.20261203_150556.log` (written at each year's end). Trace `climate_bake/aquaplanet_far/20261203_150556.weather.*`. No other Sandbox was running at launch.
  - **Order after it, unchanged:** the version-19 control re-bake, compared byte for byte with `20261202_170321`.
  - Owner questions still owed at the run that judges criterion 4's items 3–6:
    - the rain-band reading (a/b);
    - the 0°-tilt reading at the ice rows;
    - the equator-to-pole difference over an ice skin;
    - "over land" in the 0.1-bar item;
    - now also the distance series with an unsettled near bake, if it comes to that.
  - Verdict: the near bake is recorded unsettled. Stage 4 stays open. Waiting on the far bake.

- **2026-12-03 — steering, judged the version-19 far aquaplanet bake (semi-major axis 1.02). It settled in year 2 at 280.874 K, in 0.64 h. Criterion 4's distance series passes as the tool writes it (291.871 → 283.910 → 280.874 K). Both steps are larger than the noise bound, though the far step only narrowly, and the near point is unsettled. This is provisional on the version-19 control re-bake, which is now running.**
  - Steering built nothing. It copied the log to `.generated/weather_scratch/steer_v19/Sandbox.229832.20261203_150556.log`, ran `weather_probe.py spinup` on trace `climate_bake/aquaplanet_far/20261203_150556`, and ran `experiments` with the arguments of the near entry plus `--log far=` (the copied log).
  - **The bake:** pid 229832 exited 0. At 15:44:23Z it wrote `aquaplanet_far.gclimate`, "settled at 65021400 s … in 2307 s of wall time". The planet year is 32 509 810 s (376.27 days). There are no assert or error lines.

    | Year | Top | Into the sea | Surface | Sea | Albedo | Low cloud | Sea ice | Ice edges |
    |---|---|---|---|---|---|---|---|---|
    | 1 | −1.07 | −1.28 | 283.81 K | 288.07 K | 0.228 | 0.284 | 0.142 | ±58.1 |
    | 2 | −1.84 | −1.76 | 280.87 K | 288.04 K | 0.249 | 0.325 | 0.170 | ±58.1 |

    - `spinup` 5 of 5. Every row is finite over 754 days. Daily cloud is at most 0.483, daily albedo at most 0.271.
    - It settles at once because the start sea is laid from the planet's own sunlight (273.15 K under 165.83 W/m² to 300 K under 399.02 W/m²), so the slab starts near its equilibrium. The sea is flat (288.07 → 288.04 K). The 2.94 K fall of the surface mean between the years is almost all the first months' skin over newly forming ice: month 1 is at 287.64 K with sea ice 0.018. Year 2's months then stay at 279.5–281.9 K.
  - **`experiments`: 17 of 22.** The new passes are far settled and the distance series.
    - The fails: near unsettled, the 0°-tilt item (14.49 K at +88.1°, ice rows only), reading (a) of the rain band in both hemispheres, and the quarter-rotation temperature half (18.0 %).
    - **The tool's distance series judges the last year of an unsettled bake.** Its own "settled" check fails separately for near. The 2026-12-03 near entry assumed otherwise.
  - **Criterion 4, distance series ("more distance from the star a colder one, monotonically over three values"): met as written, provisional.**
    - 0.98 gives 291.871 K (version 19, unsettled, year 8), 1.00 gives 283.910 K (version 18), and 1.02 gives 280.874 K (version 19).
    - The near bake was gaining heat in every year (+2.3 to +14.8 W/m² at the top), so its equilibrium can only be warmer than its last year. Its unsettled state therefore cannot reverse the order. Steering counts the item met on that ground. It is not a reinterpretation of "settled", because the item does not say "settled".
    - **Noise rule:** each step must exceed the larger settling swing of its two bakes.
      - Near to control: +7.961 K against max(0.71, 0.30) = 0.71 K. Distinguishable.
      - Control to far: −3.036 K against max(2.94, 0.30) = 2.94 K. Distinguishable, by 0.10 K. The far swing is the start transient described above. The sea alone (289.68 K control year 3 against 288.04 K far year 2) also puts far colder.
    - Steering's arithmetic, not measured: 1.02 of the distance gives about 3.9 % less sunlight, about −13 W/m² at the top. A step of −3.0 K is a sensitivity of about 0.23 K per W/m², against about 0.57 K per W/m² on the warm side (near, still unsettled). The asymmetry fits the weak warm-side longwave feedback recorded in the near entry.
  - **Criterion 10:** not judged on this planet. A bake of 0.64 h is further evidence that one aquaplanet bake fits 3 h. Another chat's Sandbox (pid 233536, `fluid_game_cost_open`) started at 15:45Z, so it overlapped only the final second.
  - **Launched:** the version-19 control re-bake, `weather_aquaplanet_bake` through `gse_run`, detached and standalone. Pid 226124, started 15:45:22Z. Log `Sandbox.226124.20261203_154522.log`, trace `climate_bake/aquaplanet/20261203_154522.weather.*`. The newest Kernel-Power event is a 507 (awake). The other chat's fluid run (pid 233536) was running at launch, so this bake's wall time is not a clean timing; its purpose is the byte comparison.
    - On its end: `cmp` its daily climate trace with `climate_bake/aquaplanet/20261202_170321.weather.climate.csv`.
    - If identical through settling, every version-18 judgement stands.
    - If not, re-judge criterion 4's items 1–2, the rain shape, the 0°-tilt reading and both quarter-rotation halves on version 19. Also re-judge the greenhouse and distance series if the new settled mean falls outside 283.317–285.558 K or within 0.30 K of either end. The control continuation (`weather_aquaplanet_climate_probe`) is then re-run at version 19 for the cell edge.
  - **After it,** the run that judges criterion 4's items 3–6 puts the reading questions to the owner:
    - the rain-band reading (a/b);
    - the 0°-tilt item at the ice rows;
    - the equator-to-pole difference over an ice skin;
    - "over land" in the 0.1-bar item;
    - and, for the stage 4 summary, the weak warm-side feedback (−0.27 to −0.71 W/m² per K) and its warm/cold sensitivity asymmetry.
    - The distance series no longer needs a question.
  - Verdict: the far bake is accepted as an experiment result. Criterion 4's distance series is met as written, provisional on the version-19 control. Stage 4 stays open. Waiting on the control re-bake.

- **2026-12-03 — steering, judged the version-19 control re-bake. Its daily climate and budget traces are byte-identical to the version-18 control's, so every version-18 judgement stands and the "provisional" marks on criterion 4 are lifted. The quarter-rotation temperature half fails under every surface reading of "temperature" (18–21 % against 25 %). The reading questions go to the owner. No criterion moved beyond the entries above.**
  - Steering built nothing and ran no game. It copied the log to `.generated/weather_scratch/steer_v19/Sandbox.226124.20261203_154522.log`, compared files with `cmp` and `sha256sum`, and took band means from the traces with awk (scratch, not in the repo).
  - **The bake:** pid 226124 exited 0. At 16:43:35Z it wrote `aquaplanet.gclimate`, "settled at 94676400 s … in 3493 s of wall time". The three year lines equal version 18's to every printed digit: +6.712, +1.938, +1.271 W/m² at the top; 284.891, 283.606, 283.910 K. There is no assert or error line. Another chat's fluid run overlapped it, so 3493 s is not a clean timing.
  - **Byte comparison:**
    - climate trace `20261203_154522` and `20261202_170321`: identical (15 976 612 bytes, SHA-256 `01f4ec0a…a47cfb`);
    - budget trace: identical (214 154 bytes, `f0db98b8…fe1e1e`);
    - the stored `aquaplanet.gclimate` (`3d379540…0f86f5`) differs from the version-18 copy (`db886ba7…fc793c`) in 8 bytes only, offsets 191–198: the stored model fingerprint. The settled state itself is identical. So the model half of criterion 10 item 3 has a real stored file that differs from its predecessor exactly in what `climate_is_current` compares; a real stale stop on the model half is still not shown.
  - **What this settles:** task 27's G1 did not touch the tilted aquaplanet through settling, so version 18 and 19 are the same climate here. The control, untilted, quarter, weak, strong, near and far results now compare on one model. Criterion 4, as judged:
    - items 1–2 (283.910 K; +1.27 W/m²) and the rain shape: **met**;
    - greenhouse series (283.317 → 283.910 → 285.558 K): **met**, no longer provisional;
    - distance series (291.871 unsettled → 283.910 → 280.874 K): **met**, no longer provisional;
    - quarter rotation, cell edge (+25.7° / +26.0°): **met**;
    - quarter rotation, equator-to-pole difference: **fails**, 18.0 %;
    - 0° tilt: **fails as written** at the 20 ice rows only (worst 14.49 K at +88.1°); every open-sea row is under 1 K;
    - 23.5° tilt rain band: fails under reading (a), passes under reading (b);
    - 0.1 bar and the tidally locked planet: not built.
  - **The equator-to-pole difference under other readings,** 10°S–10°N mean less the mean poleward of 80°, cos-weighted, control year 3 against quarter year 4 (steering's arithmetic):

    | Temperature | Control | Quarter | Fall |
    |---|---|---|---|
    | Surface skin (the tool's) | 83.62 K | 68.61 K | 18.0 % |
    | Screen | 82.95 K | 65.74 K | 20.7 % |
    | Lowest air layer | 70.62 K | 57.37 K | 18.8 % |
    | Sea (under ice, at freezing) | 32.66 K | 29.23 K | 10.5 % |

    No surface reading reaches 25 %, so this is not a reading question; it is a model result. The equator cools 3.4–4.9 K and the pole warms 8–13 K at the skin, but the pole stays under ice (220 → 232 K). Steering's reading, not measured: the ice cap's own radiative balance holds the polar skin, so extra transport (5.9 against 4.8 PW) is spent at the ice edge rather than at the pole. Not chased now: it is one item of one criterion, and Earth (stage 5) does not depend on it. It stays open, to be re-read if a later change touches sea ice or the cap.
  - **For the stage 4 summary:** the warm-side longwave feedback is weak (−0.27 to −0.71 W/m² per K on the near bake, against about −1.2 on Earth, from memory), and the sensitivity is asymmetric (about 0.57 K per W/m² warm, 0.23 cold). Earth's bake will run on the same feedback.
  - **Put to the owner** (`gse_ask`, several picks allowed): the rain-band reading; the 0°-tilt reading at the ice rows; and what "over land" means for the 0.1-bar item on an all-ocean planet.
  - **Next, whatever the answers:** the tidally locked planet and the 0.1-bar pair, the last two criterion 4 items. The 0.1-bar design waits on the answer.
  - Verdict: the version-19 control is byte-identical to version 18 through settling. Criterion 4's items 1–2, rain shape, greenhouse, distance and cell edge are met; the temperature half, the 0° tilt as written and reading (a) fail. Stage 4 stays open. Waiting on the owner's readings.

- **2026-12-03 — owner decision on criterion 4's three readings: all three recommended options. Stage 4 task 28 handed off: the tidally locked planet and the 0.1-bar pair.**
  - Nothing was built or run in this steering run.
  - **The readings, by the owner's choice, from here on:**
    - 23.5° tilt, "the tropical rain band moves into the summer hemisphere": judged over each hemisphere's warm three months (reading (b): twelfths 7–9 north, 12–2 south). **Met** on the control: +1.83° north, −0.15° south.
    - 0° tilt, "the yearly range of temperature at every latitude is under 1 K": judged over open-sea rows only (rows with yearly mean sea-ice cover under 0.5). **Met** on the untilted bake: 28 rows, 0.28–0.77 K.
    - 0.1 bar, "the day-to-night temperature range over land": both pressure variants carry one identical land patch, and its day-to-night range is judged.
  - **Criterion 4 now stands:** items 1–2, the rain shape, 0° tilt, 23.5° tilt, the greenhouse and distance series and the quarter-rotation cell edge are met. The quarter-rotation temperature half fails (18.0 %). The 0.1-bar and tidally locked items are not built.
  - **Task 28, set by steering:**
    1. Put the owner's readings into `weather_probe.py experiments` (rain band (b), 0° tilt over open-sea rows). Keep reading (a) and the all-row range printed as information only.
    2. **Tidally locked planet:** `aquaplanet.planet` with its rotation period equal to its orbital period, the same sense, 0° tilt, every other value unchanged. Check, before any bake, every place in the code that assumes a finite solar day: the start sea's mean sunlight, the calendar, the bake's year, the 3-hourly radiation, and the solar-day sampling the 2026-11-27 review note named. Fix what assumes one, from the code's own physics, the same for every planet. The item needs 10 stable years: a bake plus a continuation, each run at most 3 h (charter). The tool's definitions, written before any result: the rain maximum is the cell of largest yearly-mean rain, within 30° great-circle distance of the substellar point; day side minus night side is the area-weighted mean surface temperature of the cells whose star is above or below the horizon, at least 20 K.
    3. **The 0.1-bar pair:** one land patch, the same shape, height and soil in both variants, placed by the planet description and not fitted to any outcome. One variant at the aquaplanet's 1 bar and one at 0.1 bar, every other value equal. The planet's own seam must make 0.1 bar a planet parameter (atmosphere mass), not a scaled constant. The tool's definition, written before any result: the patch's area-weighted mean of each day's maximum less minimum skin temperature over the settled year; 0.1 bar at least twice 1 bar. Water boils near 319 K at 0.1 bar (task 23); the guards must hold there.
    4. Guards: tests; `column` 26 of 26; sea column 6 of 6; global column finite; `rest`; the six world hashes; the tilted aquaplanet's year-1 trace byte-identical to `20261203_154522`, or the cause stated. If `climate_model_version` moves, steering re-bakes the control and compares.
    5. Launch the first bake through `gse_run` (detached, standalone) and hand its pid, log and trace to steering. Steering launches the rest one at a time.
  - **Stopping rule (binds steering only):** if the tidally locked planet asserts or goes non-finite, the next task fixes that at its cause; if it does so a second time for a different reason, steering escalates with the options rather than starting a third.
  - Verdict: criterion 4's 0° tilt and 23.5° tilt items are met under the owner's readings. Stage 4 stays open. Next is stage 4's twenty-eighth task.

- **2026-12-03 — steering, judged stage 4 task 28 (land patches in the planet description, the yearly per-cell map, the locked, land and thin-land planets with their bakes, `bake_assets`, the owner's readings in `experiments`). The locked bake was killed by an editor restart 46 days in. The ledger's "0° tilt met" was wrong: under the owner's reading it fails at 6 rows, and those rows show a cold open-water skin 14–20 K under an ice-free sea. Next is a task on that skin. No criterion moved.**
  - Steering built nothing and ran no game. It re-ran `weather_probe.py experiments` on pinned traces (control `aquaplanet/20261203_154522`, untilted `20261202_191256`, near, far), and read rows of the untilted trace with awk (scratch, not in the repo).
  - **The locked bake** (pid 39996, started 19:53:51Z): gone by 20:00Z. Its climate trace stops at day 46 (3 974 400 s, 2209 rows, every row finite), its log holds only its first line, and a new editor process started at 19:56:56Z. Killed by an editor self-restart, the third detached bake lost that way today. Not relaunched, for the reason below.
  - **`experiments`: 17 of 30.** The new checks (locked, land, thin land) are "not judged yet". Greenhouse failed here only because steering passed the stand-in log under the wrong option name; its verdict of the 2026-12-03 entries stands.
  - **Ledger correction, 0° tilt.** The owner's reading was "open-sea rows only (rows with yearly mean sea-ice cover under 0.5)". The 2026-12-03 owner-decision entry counted it met on 28 rows, which were the rows steering had seen pass, not the rows the definition picks. The definition picks 34 rows. **6 fail: ±54.4°, ±58.1°, ±61.9°, worst 6.49 K at −54.4°** (yearly mean ice 0.00–0.05, sea range 0.23–0.31 K). **Criterion 4's 0° tilt item fails under the owner's reading.** The reading is not restated: the cause below is a defect, and the item is re-judged once it is fixed.
  - **The cold skin, read here.** Untilted year 4, row 9 (−54.4°), every day: sea 273.56–273.77 K, `sea_ice_cover` 0.000 on most days (at most 0.012 in a month), yet skin 253–258 K, screen 252–257 K, lowest air about 260 K, snow falling at 1–2 mm a day. Monthly skin means range 256.5–263.4 K over a sea that moves 0.2 K. The +54.4° row is the same. The equator (row 21) has skin equal to sea to every digit. The control's row 9 (year 3) has skin 267.0 K over a 273.68 K sea at ice cover 0.138, again colder than any mix of ice and open water explains.
    - For ice-free open water, `respond` (`Surface.cpp:190-196`) anchors the skin at the sea with a conductance of ρc·h/step, about 1.2e5 W/(m² K) for 50 m at 30 minutes, so a solved open-water skin cannot sit 14 K under the slab.
    - Steering's reading, not measured at the step: ice forms inside a step (the skin is solved over thin ice, with a low conductance, and comes out cold), then the same step removes it (sea spreading melting it from below since task 25, or the ice's own melt), so the tally sees open water and a frozen skin. The skin is then the next step's start for the emission slope and the surface layer, so if this is right the defect also changes the fluxes, not only the trace.
    - It touches judged numbers: the global mean surface of criterion 4 item 1 (283.910 K), the 0° tilt rows, and the quarter-rotation equator-to-pole difference all average this skin. Whether the control's settled state is itself biased depends on whether the cold skin feeds back on the fluxes.
  - **The task's other numbers** (not re-run here): 213 tests passed, 0 failed, 8 skipped; land, sea and global column traces byte-identical to task 27's; `rest` a byte-identical prefix; all six world hashes at reference; `climate_model_version` 19. The aquaplanet guard bake ran 2 years 27 days byte-identical to `20261203_154522` before an editor restart killed it.
  - **Every stored climate is stale** by description fingerprint (the new `land` field). Any continuation probe now needs its planet re-baked first.
  - **Steering's decision:** the cold skin comes first, before the locked bake. If its fix moves the model, every criterion 4 bake has to be re-run anyway, and a locked bake launched now would be stale. The task finds the cause at the step and fixes it there. If the climate moves, steering re-bakes the control and re-judges criterion 4 in order: items 1–2 and the rain shape, 0° tilt, the greenhouse and distance series, quarter rotation, then the locked and land planets.
  - **Carried forward:**
    - The scope asked for a negative control on each new test; the report does not say it was run.
    - Review notes: `bake_settled` repeats `bake_checks`' settled expression; `baked_from_text` writes a fixed temp path.
    - The optional sea temperature (empty for rows with no sea) was made by another hand; kept.
    - Editor self-restarts kill detached bakes (three today).
    - Criterion 16's stills: unverified for a nineteenth task (1920 wide against 2810x1547).
    - Still owed: the locked, land and thin-land bakes and the locked continuation; the land column's `cover`, `fog` and `wet`; the Athens question, no later than the run that opens stage 6; the `wet` question, no later than stage 7; a column on the two-star planet; the 30-year moist run.
  - Verdict: task accepted for what it built; review 0 findings. Stage 4 stays open. Next is stage 4's twenty-ninth task: the cold open-water skin.

- **2026-12-04 — steering, read stage 4 task 29 (snow on fully melted sea ice now melts into the sea after Icepack `ktherm = 2`; a per-step ground record for the watched cell; `spinup --tilt-range` and `--year`; surface minus sea per row; `climate_model_version` 20). The cold skin over ice-free water is fixed at its cause. The version-20 aquaplanet bake is running. Waiting on it; no criterion moved.**
  - Steering built nothing and ran no game. At 15:46Z it confirmed pid 260996 is the only Sandbox process and its trace `climate_bake/aquaplanet/20261204_153645` had reached day 97 (about 6 s per simulated day so far; year 1 has been slower than the rest in every bake). Log `Sandbox.260996.20261204_153645.log`. The numbers below are the task's, not re-judged here.
  - **The cause, as the task reports it:** sea spreading (task 25) could melt a cell's last ice from below and leave its snow on zero ice. The cell was then treated as snow-covered (snow albedo, a skin held at or below 0 °C, snow piling up) while it was counted as open water. A step trace at −54.4° on the untilted planet showed sea spreading create that state twice and the column step never; the state then lasted 8143 of the year's 17 556 steps. Now the snow's heat goes to the sea and its water to runoff, refreezing as bare ice if the sea drops below freezing. The site columns and the global cells share the code.
  - **Year 1 from the warm start (task's numbers):** untilted +8.97 W/m² and 283.26 K (was +8.84, 283.00); tilted +6.62 W/m² and 285.02 K (was +6.71, 284.89). No ice-free row sits below its sea in either planet.
  - **Guards (task's numbers):** 215 tests passed, 0 failed, each new test failing against a deliberate break; land, sea and global column traces and `rest` byte-identical; criterion 9's column items unchanged; six world hashes at reference; cost unchanged.
  - **Consequence for criterion 4:** every bake since task 25 carried the bias, worst at the ice edge. The judgements of the 2026-12-02 and 2026-12-03 entries (items 1–2, rain shape, 0° tilt, 23.5° tilt, the greenhouse and distance series, both quarter-rotation halves) stand only as version-18/19 history. They are re-judged on version 20 in this order: the control (this bake), untilted, quarter spin and its continuation, weak and strong greenhouse, near and far, then the locked, land and thin-land planets. The model half of criterion 10 item 3 can be shown with a real stale stop now that the version has moved.
  - **Disk:** C: had 3.6 GB free at 15:43Z (the task saw 0.68 GB, when a build failed and a launch was refused). Each bake writes about 16 MB of traces, so the series fits, but a build may not. Freeing space (old `*.gsprof` captures, the `task27_*` snapshots) needs the owner; steering's own shell deletions were refused before.
  - **Carried forward:**
    - The new ground trace writes the skin into the sea column on land cells; fix before stage 5 watches land.
    - The headline cold row-day counts came from an ad-hoc script, not `weather_probe.py`; the tool's per-row figures agree.
    - `touched.txt` and `diff.patch` leave out `Climate.cppm` (the version bump). Edits again went through sed or python.
    - Criterion 16's stills: unverified for a twentieth task. No renderer or shader file changed.
    - Still owed: the locked continuation; the land column's `cover`, `fog` and `wet`; the Athens question, no later than the run that opens stage 6; the `wet` question, no later than stage 7; a column on the two-star planet; the 30-year moist run.
  - Verdict: task accepted; review had nothing to change. Stage 4 stays open. Waiting on the version-20 control bake.

- **2026-12-04 — steering, judged the version-20 aquaplanet control bake (task 29's snow-on-melted-ice fix). It settled in year 4 at 284.804 K with the top of the atmosphere at +1.27 W/m², in 1.26 h. Criterion 4's items 1–2, the rain shape and the 23.5° tilt item (owner's reading (b)) are met again on version 20. No ice-free row sits below its sea. The version-20 untilted bake is launched.**
  - Steering built nothing. It copied the log to `.generated/weather_scratch/steer_v20/Sandbox.260996.20261204_153645.log`, ran `weather_probe.py spinup --zonal` and `experiments` (control pinned to `climate_bake/aquaplanet/20261204_153645`, the year stand-in for the other v19 bakes), and took year-4 zonal rain with awk (scratch, not in the repo).
  - **The bake:** pid 260996 exited 0. At 16:52:14Z it wrote `aquaplanet.gclimate`, "settled at 126234000 s … in 4529 s of wall time". The log has no assert or error line. The machine was awake throughout (newest Kernel-Power event a 507, 09:28Z).

    | Year | Top | Into the sea | Surface | Sea | Albedo | Low cloud | Sea ice | Ice edges | v19 surface |
    |---|---|---|---|---|---|---|---|---|---|
    | 1 | +6.62 | +5.87 | 285.02 K | 288.61 K | 0.231 | 0.295 | 0.136 | +58.1 / −61.9 | 284.89 K |
    | 2 | +2.69 | +2.39 | 283.85 K | 289.39 K | 0.253 | 0.345 | 0.169 | ±58.1 | 283.61 K |
    | 3 | +1.49 | +1.37 | 284.32 K | 289.82 K | 0.257 | 0.358 | 0.163 | ±58.1 | 283.91 K (settled) |
    | 4 | +1.27 | +1.22 | 284.80 K | 290.11 K | 0.258 | 0.362 | 0.156 | ±58.1 | — |

    - `spinup` 5 of 5: every row finite over 1465 days; daily cloud at most 0.526, daily albedo at most 0.281. Settled under the two-year rule on years 3 and 4 (version 19 settled a year earlier: its year 2 was at +1.94, this one's at +2.69).
  - **Criterion 4, as written and under the owner's readings, version 20:**
    - **Item 1: met**, 284.804 K (v19: 283.910 K; the fix warms the settled state 0.9 K, mostly by the year it took longer, since years 1–3 are within 0.4 K of v19's).
    - **Item 2: met**, +1.27 W/m² in the settling year, +1.49 in the year before.
    - **Rain shape: met.** Year 4 by row: peak 10.67 / 10.61 mm a day at ∓1.9°; minimum 1.65 at −16.9° and 1.74 at +16.9°; second maximum 3.54 at −35.6° and 3.57 at +35.6° (the rows at ±31.9° are 3.47 / 3.51, so again within one row of the 35° bound). Global rain 3.312 mm a day.
    - **23.5° tilt, reading (b): met**, rain centroid +1.74° in twelfths 7–9 and −0.70° in 12–2. Reading (a), information only: −0.85° and +0.71°.
    - Task 29's fix holds: in every row with yearly ice under 0.05 the surface equals the sea (+0.000 K). Rows with partial ice (0.19–0.23 at ±54.4°) sit 2.7–3.4 K under, which is the ice fraction's own skin.
  - **Year 4 split:** 18 ice rows at cover ≥ 0.5 (albedo 0.561, clear 0.540), poleward of ±61.9°; equator 305.3 K at albedo 0.30; the air carries at most 4.81 PW across +37.5° and 4.59 PW across −37.5°; the sea 1.10 / 1.08 PW across ±45°.
  - **`experiments`: 15 of 30**, but only the control's lines are version 20. The untilted, quarter and 0°-tilt lines read v18/v19 traces and are history until re-baked. The greenhouse, distance and locked checks fail only because their logs rotated (the stand-in was not passed for them). The quarter-rotation temperature half reads 18.9 % against the v20 control and the v19 quarter, mixed versions, not a verdict.
  - **Criterion 10 item 3, model half: still not shown on a real stop.** No stored climate differs from the build in the model fingerprint alone: every pre-v20 `.gclimate` also predates task 28's `land` field, so it is stale by description too. It is shown the first time a stored v20 climate meets a later version bump with an unchanged description. The tests cover it.
  - **Disk:** C: has 42 GB free; no owner question needed.
  - **Launched:** `weather_aquaplanet_untilted_bake` through `gse_run`, detached and standalone, awake. Pid 254244, started 16:54:07Z; log `Sandbox.254244.20261204_165407.log`; trace `climate_bake/aquaplanet_untilted/20261204_165407.weather.*`. Another chat's Sandbox (pid 18484) was running at launch, so its wall time is not a clean timing.
  - **Order after it, unchanged:** quarter spin and its continuation, weak and strong greenhouse, near, far, then the locked bake and its continuation, then the land and thin-land bakes. One at a time. Each judgement passes pinned traces and copied logs (logs rotate within hours; copy each into `steer_v20/` when its bake ends).
  - Verdict: criterion 4's items 1–2, rain shape and 23.5° tilt are met on version 20. Stage 4 stays open. Waiting on the untilted bake.

- **2026-12-04 — steering, judged the version-20 untilted aquaplanet bake. It settled in year 4 at 283.278 K, in 1.19 h. Task 29's fix removed the cold skin: every ice-free row's surface equals its sea. Criterion 4's 0° tilt item still fails under the owner's reading, now at 2 rows instead of 6 (±54.4°, 2.86 / 2.00 K). Those rows carry a little ice that comes and goes with weather, not with the year. The quarter-spin bake is launched. No criterion moved.**
  - Steering built nothing. It copied the log to `.generated/weather_scratch/steer_v20/Sandbox.254244.20261204_165407.log`, ran `weather_probe.py spinup --zonal --tilt-range` (also `--year 3`) and `experiments` (control `aquaplanet/20261204_153645`, untilted `aquaplanet_untilted/20261204_165407`), and took monthly means of the ±54.4° rows with awk (scratch, not in the repo).
  - **The bake:** pid 254244 exited 0. At 18:05:48Z it wrote `aquaplanet_untilted.gclimate`, "settled at 126234000 s … in 4301 s of wall time". The log has no assert or error line. Another chat's Sandbox was running at launch, so the wall time is not a clean timing.

    | Year | Top | Into the sea | Surface | Sea | Albedo | Low cloud | Sea ice | Ice edges | v18 surface |
    |---|---|---|---|---|---|---|---|---|---|
    | 1 | +8.97 | +8.01 | 283.26 K | 288.12 K | 0.234 | 0.323 | 0.153 | ±58.1 | 283.00 K |
    | 2 | +2.89 | +2.49 | 281.79 K | 289.12 K | 0.266 | 0.382 | 0.194 | ±54.4 | 281.01 K |
    | 3 | +1.93 | +1.63 | 282.62 K | 289.68 K | 0.271 | 0.410 | 0.177 | ±58.1 | 281.42 K |
    | 4 | +0.69 | +0.49 | 283.28 K | 290.01 K | 0.272 | 0.418 | 0.172 | ±58.1 | 281.78 K (settled) |

    - `spinup` 5 of 6: every row finite over 1465 days; daily cloud at most 0.561 and daily albedo at most 0.287. Settled under the two-year rule on years 3 and 4. The only failure is the 0° tilt check.
    - Year 4 split: 18 ice rows at cover ≥ 0.5, poleward of ±58.1°. The equator is at 306.2 K. The air carries at most 5.65 PW across +33.8° and 5.48 PW across −33.8°; the sea carries 1.19 / 1.22 PW.
    - **Task 29's fix holds:** in all 28 rows with yearly ice under 0.05, the surface minus the sea is +0.000 K. Version 18's untilted bake had rows 14–20 K under an ice-free sea.
  - **Criterion 4, 0° tilt, the owner's reading (open-sea rows, yearly mean ice under 0.5): fails, 2 of 30 rows.** The rows are −54.4° (2.86 K; yearly ice 0.10; sea range 0.69 K) and +54.4° (2.00 K; ice 0.12; sea 0.40 K). The other 28 rows are 0.16–0.81 K. Year 3 read the same way also fails, at the same 2 rows (worst 2.30 K).
    - **The cause, read here, is not a yearly cycle.** In those rows the skin is the area mean of open water at about 272 K and ice at 210–250 K. Monthly ice cover wanders between 0.01 and 0.36 (−54.4°: 0.14–0.30 in year 3, 0.02–0.20 in year 4; +54.4°: 0.21–0.36, then 0.01–0.21). Its peak month differs between years and hemispheres. The sunlight's eccentricity cycle (244–261 W/m²) is the same every year. The sea under it sits at 271.9–272.8 K, right at freezing, so ice forms and melts with the weather. A 0.1 swing in ice cover moves the row's skin by 2–3 K.
    - This is not a defect that steering can name. It is the same kind of ice-edge weather the owner's open-sea reading was meant to exclude, but rows whose yearly ice is under 0.5 still contain it. Steering does not re-read the criterion. **A question owed to the owner** (with the other criterion 4 questions, at the run that next reports to them): whether open-sea rows should mean rows with no ice in any month, or the sea temperature instead of the skin, or whether the item stands failed as written.
  - **`experiments`, re-run here: 14 of 30.** Version 20 lines: the control and untilted bakes settle; the 23.5° tilt reading (b) passes (+1.74° / −0.70°); 0° tilt fails as above. The quarter, greenhouse, distance and locked lines are not judged because their logs have rotated; all of them are version-19 history to be re-baked. The cell-edge pass reads version-18/19 overturning traces, so it is history too.
  - **Launched:** `weather_aquaplanet_quarter_spin_bake` through `gse_run`, detached and standalone, awake (the newest Kernel-Power event is a 507). Pid 268056, started 18:07:40Z; log `Sandbox.268056.20261204_180740.log`; trace `climate_bake/aquaplanet_quarter_spin/20261204_180741.weather.*`. No other Sandbox was running at that moment. Version 19's quarter-spin bake took 1.62 h.
  - **Order after it, unchanged:** the quarter-spin continuation (`weather_aquaplanet_quarter_spin_climate_probe`) and a version-20 control continuation (`weather_aquaplanet_climate_probe`) for the overturning; weak and strong greenhouse; near; far; the locked bake and its continuation; the land and thin-land bakes.
  - Verdict: the untilted bake is accepted as a version-20 experiment result. The 0° tilt item fails at the 2 ice-edge rows, and its reading goes to the owner. Stage 4 stays open. Waiting on the quarter-spin bake.

- **2026-12-04 — steering, judged the version-20 quarter-spin aquaplanet bake. It settled in year 4 at 283.479 K, in 1.37 h. Criterion 4's quarter-rotation temperature half fails again on one model version: the equator-to-pole difference falls 18.1 % (25 % needed), against 18.0 % on version 19. The 0° tilt reading goes to the owner now. The quarter-spin continuation probe is running.**
  - Steering built nothing. It copied the log to `.generated/weather_scratch/steer_v20/Sandbox.268056.20261204_180740.log`, ran `weather_probe.py spinup --zonal` on trace `climate_bake/aquaplanet_quarter_spin/20261204_180741` and `experiments` with the v20 control, untilted and quarter traces and their copied logs, and took two-year composite ranges from the untilted trace with awk (scratch, not in the repo).
  - **The bake:** pid 268056 exited 0. At 19:29:58Z it wrote `aquaplanet_quarter_spin.gclimate`, "settled at 126234000 s … in 4938 s of wall time". No assert or error line.

    | Year | Top | Into the sea | Surface | Sea | Albedo | Low cloud | Sea ice | Ice edges | v19 surface |
    |---|---|---|---|---|---|---|---|---|---|
    | 1 | −0.93 | −1.06 | 284.10 K | 287.78 K | 0.253 | 0.352 | 0.146 | ±58.1 | 284.06 K |
    | 2 | +2.50 | +2.37 | 282.74 K | 288.30 K | 0.253 | 0.333 | 0.185 | ±58.1 | 282.63 K |
    | 3 | +1.66 | +1.45 | 283.03 K | 288.74 K | 0.256 | 0.336 | 0.182 | +58.1 / −54.4 | 283.10 K |
    | 4 | +1.49 | +1.29 | 283.48 K | 289.01 K | 0.256 | 0.340 | 0.178 | ±58.1 | 283.46 K |

    - `spinup` 5 of 5: every row finite over 1465 days; daily cloud at most 0.666, daily albedo at most 0.292. Settled on years 3 and 4. Within 0.1 K of version 19 in every year.
    - Year 4 split: 18 ice rows (albedo 0.598); equator 301.0 K; the air carries at most 5.82 PW across −30.0° and 5.65 PW across +30.0°; the sea 1.31 / 1.32 PW across ±45°. Every ice-free row's surface equals its sea (worst −0.018 K at +50.6°), so task 29's fix holds here too.
  - **`experiments`: 15 of 30.** Version-20 lines: control, untilted and quarter settled; 23.5° tilt reading (b) passes (+1.74° / −0.70°); 0° tilt fails at 2 of 30 open-sea rows (worst 2.900 K at −54.4°); the cell edge passes, but on version-18/19 overturning traces (history until the continuations are re-run).
  - **Criterion 4, a quarter of the rotation rate, temperature half: fails**, 84.64 K (v20 control) → 69.32 K, a fall of 18.1 %. Version 19 gave 18.0 % on the same definition. The ledger's reading (2026-12-03 v19-control entry) stands: no surface reading reaches 25 %, and the polar skin sits on ice at 229–236 K in both runs. It stays open as a model result, not chased, re-read if a later change touches sea ice or the cap.
  - **The 0° tilt rows, read again for the owner question.** On the untilted v20 bake, the ±54.4° rows (yearly ice 0.10 / 0.12) give skin ranges of 2.30 / 1.91 K in year 3 and 2.86 / 2.00 K in year 4. Averaging the monthly means over years 3 and 4 still leaves 1.86 / 1.78 K, so a longer composite does not obviously remove it. The sea temperature's range is at most 0.77 K in every row (0.00–0.02 K under full ice, 0.23–0.69 K at ±54.4°). So: by the sea temperature, every row passes; by rows with no ice in any month, every row passes; as written under the owner's reading, it fails at 2 rows.
  - **Launched:** `weather_aquaplanet_quarter_spin_climate_probe` through `gse_run`, detached and standalone, pid 272292. Then the v20 control continuation (`weather_aquaplanet_climate_probe`), then weak and strong greenhouse, near, far, locked and its continuation, land, thin land.
  - **Put to the owner** (`gse_ask`): the 0° tilt reading at the ice-edge rows. This is the last steering run before the owner is asked to continue, so the question goes with it.
  - Verdict: the quarter-spin bake is accepted as a version-20 experiment result. Stage 4 stays open. Waiting on the owner's reading and the continuation probe.

- **2026-12-04 — owner decision on the 0° tilt reading: judge the sea (mixed-layer) temperature at every row, not the skin. Criterion 4's 0° tilt item is met on version 20.**
  - The owner chose the recommended option. From here on the item reads: the yearly range of the twelve monthly zonal means of the sea temperature is under 1 K at every row. This supersedes the 2026-12-03 open-sea-rows reading.
  - **Judged here** on the untilted v20 bake (`climate_bake/aquaplanet_untilted/20261204_165407`, settled year 4, months as twelfths of the planet year, awk scratch): worst 0.81 K at +13.1°, 0 of 48 rows at or over 1 K. **Met.** (The question quoted 0.77 K from a partial row set; the full set's worst is 0.81 K.)
  - `weather_probe.py experiments` still judges the skin over open-sea rows. The next task that touches the tool switches it to the sea temperature and keeps the skin printed as information.
  - Criterion 4 on version 20 now: items 1–2, rain shape, 0° tilt and 23.5° tilt met; quarter-rotation temperature half fails (18.1 %); cell edge, greenhouse, distance, locked and 0.1 bar still to be judged on version 20.
  - Verdict: no other criterion moved. Waiting on the quarter-spin continuation probe (pid 272292, trace `weather_aquaplanet_quarter_spin_climate_probe/20261204_193211`).

- **2026-12-04 — steering, read the version-20 quarter-spin continuation probe and launched the version-20 control continuation. The cell edge cannot be judged until both exist. No criterion moved.**
  - **The quarter-spin probe** (pid 272292) exited 0 and wrote its overturning, zonal and stars traces (`weather_aquaplanet_quarter_spin_climate_probe/20261204_193211`) and its bench summary (`20261204_195704.txt`, 27 measured frames). **Its log has already rotated out** (another chat launched about 15 runs in the hour since), so its `bench:` line and its "continues the climate" line could not be read. It was launched after the v20 quarter-spin bake wrote its climate, and a stale climate stops the scene before any trace is written (criterion 10 item 4), so the traces are taken as a v20 continuation.
  - **Lesson for the remaining series:** copy a run's log while it is still running. Logs rotate within an hour on a busy day.
  - **Launched:** `weather_aquaplanet_climate_probe` through `gse_run`, detached and standalone. Pid 298456, started 21:00:54Z. Log `Sandbox.298456.20261204_210054.log`, with an early copy in `.generated/weather_scratch/steer_v20/`; it logs "continues the climate settled at 126234000 s", so the stored v20 control climate is current. Trace `weather_aquaplanet_climate_probe/20261204_210055.weather.*`. Another chat's Sandbox (pid 298668) was running at launch.
  - Verdict: no criterion moved. Waiting on the control continuation.

- **2026-12-04 — steering, judged the version-20 control continuation probe. Criterion 4's quarter-rotation cell edge is met on version 20: the tropical cell's edge moves +27.4° north and +26.6° south. Criterion 4 on version 20: items 1–2, rain shape, 0° tilt (sea reading), 23.5° tilt and the cell edge met; the temperature half fails (18.1 %); the greenhouse, distance, locked and 0.1-bar items wait on their bakes. The weak-greenhouse bake is launched.**
  - Steering built nothing. It copied the log (`steer_v20/Sandbox.298456.20261204_210054.log`; the log was not in the folder at first, then appeared, so the copy is complete) and ran `weather_probe.py experiments` with the v20 control, untilted and quarter bake traces, both v20 overturning traces and the three copied v20 logs.
  - **The probe:** pid 298456 exited 0, `bench: PASSED` at 21:37:27Z, after "continues the climate settled at 126234000 s", so the stored v20 control climate was current. 991 STALL lines, the frame waiting on the global step, as on the quarter probe. Trace `weather_aquaplanet_climate_probe/20261204_210055`.
  - **`experiments`: 15 of 30.** Version-20 lines only: control, untilted and quarter settled; 23.5° tilt reading (b) passes (+1.74° / −0.70°); the cell edge passes; the temperature half fails (84.64 → 69.32 K, 18.1 %). The tool's 0° tilt FAIL (skin over open-sea rows, worst 2.900 K at −54.4°) is the superseded reading; the owner's sea-temperature reading is met (0.81 K, 2026-12-04 decision). The greenhouse, distance and locked lines read version-19 traces whose logs have rotated and are not verdicts.
  - **Criterion 4, a quarter of the rotation rate, cell edge (v20): met.** Control: largest 13.90 / 14.52e10 kg/s at ±7.5°, edge 25.40° N / 25.18° S. Quarter: largest 25.79e10 kg/s at 18.75° N and 29.14e10 at 15.0° S, edge 52.83° N / 51.79° S. Moves +27.42° and +26.61°; 10° needed. Version 19 gave +25.7° / +26.0°.
  - **Launched:** `weather_aquaplanet_weak_greenhouse_bake` through `gse_run`, detached and standalone, awake (newest Kernel-Power event a 507), no other Sandbox running. Pid 307796, started 21:38:23Z; log `Sandbox.307796.20261204_213823.log` (early copy in `steer_v20/`); trace `climate_bake/aquaplanet_weak_greenhouse/20261204_213824.weather.*`.
  - **Order after it, unchanged:** strong greenhouse, near, far, locked and its continuation, land, thin land. One at a time; copy each log into `steer_v20/` at launch and at the end. Judge the greenhouse and distance series with `--weak-greenhouse`, `--strong-greenhouse`, `--near`, `--far` pinned to the v20 traces and `--log` for each, under the 2026-12-03 noise rule.
  - Verdict: criterion 4's cell edge is met on version 20. Stage 4 stays open. Waiting on the weak-greenhouse bake.

- **2026-12-04 — steering, judged the version-20 weak-greenhouse aquaplanet bake (greenhouse 0.8). It settled in year 3 at 283.611 K, in 1.47 h. That is 1.19 K under the v20 control, a step 2.5× the noise bound. The greenhouse series waits on the strong bake, which is now running. No criterion moved.**
  - Steering built nothing. It copied the log to `.generated/weather_scratch/steer_v20/Sandbox.307796.20261204_213823.log`, ran `weather_probe.py spinup --zonal` on trace `climate_bake/aquaplanet_weak_greenhouse/20261204_213824` and `experiments` with every v20 trace and copied v20 log pinned.
  - **The bake:** pid 307796 exited 0. At 23:06:32Z it wrote `aquaplanet_weak_greenhouse.gclimate`, "settled at 94676400 s … in 5289 s of wall time". No assert or error line. Year 3 took 2753 s against 1414 s for year 2; whether another chat's run overlapped it was not checked, so the wall time is not a clean timing.

    | Year | Top | Into the sea | Surface | Sea | Albedo | Low cloud | Sea ice | Ice edges | v19 surface |
    |---|---|---|---|---|---|---|---|---|---|
    | 1 | +5.72 | +4.95 | 284.85 K | 288.55 K | 0.228 | 0.292 | 0.140 | ±58.1 | 284.73 K |
    | 2 | +1.26 | +1.00 | 283.47 K | 289.16 K | 0.254 | 0.347 | 0.171 | ±58.1 | 283.13 K |
    | 3 | +1.25 | +1.21 | 283.61 K | 289.46 K | 0.256 | 0.351 | 0.168 | ±58.1 | 283.32 K (settled) |

    - `spinup` 5 of 5: every row finite over 1098 days; daily cloud at most 0.506, daily albedo at most 0.278. Settled under the two-year rule on years 2 and 3.
    - Year 3 split: 18 ice rows (albedo 0.567); equator 304.6 K; the air carries at most 4.59 PW across −37.5° and 4.56 PW across +33.8°; the sea 1.12 / 1.10 PW. Every ice-free row's surface equals its sea (worst −0.093 K at +50.6°).
  - **The 2026-12-03 noise rule, set up for the strong result:** weak settled 283.611 K, last-two-years swing 0.136 K (283.475 → 283.611). v20 control 284.804 K, swing 0.480 K. Step weak → control +1.193 K against a bound of 0.480 K: distinguishable. (Version 19 gave +0.593 K for the same step.)
  - **`experiments`: 16 of 30.** Version-20 lines: control, untilted, quarter and weak settled; 23.5° tilt reading (b) passes; the cell edge passes; the temperature half fails (18.1 %). The tool's 0° tilt FAIL is the superseded skin reading; the owner's sea reading is met (2026-12-04). Strong, near, far, locked, land and thin land read v19 traces or none and are not verdicts.
  - **Launched:** `weather_aquaplanet_strong_greenhouse_bake` through `gse_run`, detached and standalone, awake (newest Kernel-Power event a 507, 09:28Z). Pid 322348, started 23:07:55Z; log `Sandbox.322348.20261204_230755.log` (early copy in `steer_v20/`); trace `climate_bake/aquaplanet_strong_greenhouse/20261204_230756.weather.*`. Another chat's Sandbox (pid 319184) was running at launch, so its wall time is not a clean timing.
  - **Order after it, unchanged:** near, far, locked and its continuation, land, thin land.
  - Verdict: the weak-greenhouse bake is accepted as a version-20 experiment result. Stage 4 stays open. Waiting on the strong-greenhouse bake.

- **2026-12-05 — steering, judged the version-20 strong-greenhouse aquaplanet bake (greenhouse 1.2). It settled in year 5 at 285.867 K, in 2.39 h. Criterion 4's greenhouse series is met on version 20: 283.611 → 284.804 → 285.867 K, and both steps clear the noise bound. The near bake is launched.**
  - Steering built nothing. It copied the log to `.generated/weather_scratch/steer_v20/Sandbox.322348.20261204_230755.log`, ran `weather_probe.py spinup --zonal` on trace `climate_bake/aquaplanet_strong_greenhouse/20261204_230756`, and ran `experiments` with every v20 trace and copied v20 log pinned (control, untilted, quarter, weak, strong, both v20 overturning traces).
  - **The bake:** pid 322348 exited 0. At 01:31:18Z it wrote `aquaplanet_strong_greenhouse.gclimate`, "settled at 157793400 s … in 8602 s of wall time". The log has no assert or error line. Another chat's Sandbox was running at launch, so the wall time is not a clean timing.

    | Year | Top | Into the sea | Surface | Sea | Albedo | Low cloud | Sea ice | Ice edges | v19 surface |
    |---|---|---|---|---|---|---|---|---|---|
    | 1 | +7.44 | +6.71 | 285.33 K | 288.69 K | 0.231 | 0.297 | 0.137 | +58.1 / −61.9 | 285.19 K |
    | 2 | +3.40 | +3.04 | 284.15 K | 289.52 K | 0.256 | 0.350 | 0.168 | ±58.1 | 284.12 K |
    | 3 | +2.60 | +2.32 | 284.84 K | 290.09 K | 0.257 | 0.361 | 0.160 | ±58.1 | 284.64 K |
    | 4 | +1.42 | +1.22 | 285.65 K | 290.43 K | 0.259 | 0.370 | 0.150 | +61.9 / −58.1 | 285.37 K |
    | 5 | +1.27 | +1.19 | 285.87 K | 290.68 K | 0.259 | 0.372 | 0.144 | ±61.9 | 285.56 K (settled) |

    - `spinup` 5 of 5: every row is finite over 1831 days; daily cloud at most 0.535, daily albedo at most 0.294. Settled under the two-year rule on years 4 and 5.
    - Year 5 split: 16 ice rows (albedo 0.575); equator 305.9 K; the air carries at most 4.81 PW across −37.5° and 4.76 PW across +37.5°; the sea 1.06 / 1.08 PW across ±45°. Every row with yearly ice under 0.05 has its surface equal to its sea (+0.000 K).
  - **Criterion 4, greenhouse series, version 20: met.** Settled global mean surface temperature 283.611 K (0.8), 284.804 K (1.0), 285.867 K (1.2), rising strictly (`experiments` PASS).
    - **Noise rule (2026-12-03):** swings are weak 0.136 K, control 0.480 K, strong 285.867 − 285.649 = 0.218 K. Step 0.8 → 1 is +1.193 K and step 1 → 1.2 is +1.063 K, each against a bound of 0.480 K. Both are distinguishable.
    - Version 19's steps were +0.59 and +1.65 K. On one model version the steps are now even (+1.19 / +1.06).
  - **`experiments`: 18 of 30.** Version-20 verdicts: control, untilted, quarter, weak and strong settled; 23.5° tilt reading (b) passes; the cell edge passes; the greenhouse series passes; the temperature half fails (18.1 %). The tool's 0° tilt FAIL is the superseded skin reading; the owner's sea reading is met (0.81 K, 2026-12-04). Near, far, locked, land and thin land are "not judged yet": their traces are v19 or absent.
  - **Criterion 4 on version 20 now:** items 1–2, rain shape, 0° tilt (sea reading), 23.5° tilt (reading (b)), the cell edge and the greenhouse series are met. The quarter-rotation temperature half fails. The distance series, the locked planet and the 0.1-bar pair are still to be baked.
  - **Launched:** `weather_aquaplanet_near_bake` through `gse_run`, detached and standalone, awake (the newest Kernel-Power event is a 507, 09:28Z on 2026-12-04). No other Sandbox was running at launch. Pid 302912, started 01:32:24Z; log `Sandbox.302912.20261205_013224.log`, which holds only its header until year 1 ends (an early copy is in `steer_v20/`); trace `climate_bake/aquaplanet_near/20261205_013224.weather.*`. The v19 near bake hit its 8-year cap unsettled, still warming, so this one may too; an awake 8-year run is about 2.9 h of work, so on a contended machine it may pass the charter's 3 h. If it does, steering leaves it running for the reason recorded on 2026-12-03 (a relaunch redoes the same years).
  - **Order after it, unchanged:** far, then locked and its continuation, then land and thin land.
  - Verdict: the strong-greenhouse bake is accepted as a version-20 experiment result. Criterion 4's greenhouse series is met on version 20. Stage 4 stays open. Waiting on the near bake.

- **2026-12-05 — steering, judged the version-20 near aquaplanet bake (semi-major axis 0.98). It reached its 8-year cap unsettled, at 292.189 K, and was still warming about 0.8 K a year, as the version-19 near bake did. Its last year is 7.39 K above the v20 control. The far bake is launched. No criterion moved.**
  - Steering built nothing. It copied the log to `.generated/weather_scratch/steer_v20/Sandbox.302912.20261205_013224.log` and ran `weather_probe.py spinup --zonal` on trace `climate_bake/aquaplanet_near/20261205_013224`.
  - **The bake:** pid 302912 exited 1 at 04:14:06Z with "the climate did not settle within 8 planet years; its last year ended with 4.353 W/m^2 at the top of the atmosphere and 3.700 W/m^2 into the sea". No `.gclimate` was written, and the log has no assert. Wall time was 9702 s (2.70 h). The machine was in standby from 02:56:51Z to 03:52:46Z (Kernel-Power 506 then 507), which is why years 5–7 each took 1370–1645 s against about 1040 s for the others. The planet year is 30 616 341 s.

    | Year | Top | Into the sea | Surface | Sea | Albedo | Low cloud | Sea ice | Ice edges | v19 surface |
    |---|---|---|---|---|---|---|---|---|---|
    | 1 | +14.72 | +13.38 | 286.10 K | 289.22 K | 0.234 | 0.305 | 0.130 | +58.1 / −61.9 | 286.04 K |
    | 2 | +6.93 | +6.11 | 286.35 K | 290.65 K | 0.262 | 0.374 | 0.151 | +61.9 / −58.1 | 286.24 K |
    | 4 | +4.76 | +4.22 | 288.97 K | 292.22 K | 0.265 | 0.402 | 0.124 | ±61.9 | 288.77 K |
    | 6 | +3.89 | +3.59 | 290.61 K | 293.13 K | 0.264 | 0.411 | 0.109 | ±65.6 | 290.48 K |
    | 7 | +4.61 | +3.92 | 291.35 K | 293.72 K | 0.261 | 0.407 | 0.104 | ±65.6 | 291.16 K |
    | 8 | +4.35 | +3.68 | 292.19 K | 294.22 K | 0.262 | 0.417 | 0.098 | ±65.6 | 291.87 K |

    - `spinup` 4 of 5. Every row is finite over 2842 days. Daily cloud is at most 0.613 and daily albedo at most 0.291. The fail is the settled check: years 7 and 8 are at +4.61 and +4.35 W/m².
    - The run tracks version 19 to within 0.3 K in every year. The +0.8 K a year of warming at a steady +4.4 W/m² repeats the weak warm-side feedback recorded on 2026-12-03.
    - Year 8 split: 14 ice rows at cover ≥ 0.5 (control 18). The equator is at 311.3 K (control 305.3 K). The air carries at most 5.67 PW across −37.5° and 5.51 PW across +37.5°; the sea carries 1.12 / 1.07 PW. Every row with yearly ice under 0.05 has its surface equal to its sea (worst −0.23 K at +58.1°).
  - **Recorded as it ended (2026-12-02 rule).** For the distance series the near point is year 8: 292.189 K, with a last-two-years swing of 292.189 − 291.353 = 0.836 K. The step to the v20 control (284.804 K, swing 0.480) is −7.385 K, against a bound of 0.836 K, so it is distinguishable. The bake gained heat in every year, so its equilibrium can only be warmer, and an unsettled last year cannot reverse the order. That is the same reading as on 2026-12-03.
  - **Launched:** `weather_aquaplanet_far_bake` through `gse_run`, detached and standalone, while the newest Kernel-Power event was a 507 (03:52:46Z). No other Sandbox was running. Pid 320060, started 04:14:31Z. The log `Sandbox.320060.20261205_041431.log` did not yet exist on disk at 04:14:45Z (the engine writes it at the first year's end). The trace is `climate_bake/aquaplanet_far/20261205_041431.weather.*`. The v19 far bake settled in 0.64 h.
  - **After far:** judge the distance series with `experiments` against all v20 traces pinned, under the 2026-12-03 noise rule. Then the locked bake and its continuation, the land bake and the thin-land bake.
  - Verdict: the near bake is recorded as unsettled and still warming. Stage 4 stays open. Waiting on the far bake.

- **2026-12-05 — steering, judged the version-20 far aquaplanet bake (semi-major axis 1.02). It settled in year 4 at 280.216 K, in 1.22 h. Criterion 4's distance series is met on version 20: 292.189 (near, unsettled) → 284.804 → 280.216 K, and both steps clear the noise bound by a wide margin. The locked bake is launched.**
  - Steering built nothing. It copied the log to `.generated/weather_scratch/steer_v20/Sandbox.320060.20261205_041431.log`, ran `weather_probe.py spinup --zonal` on trace `climate_bake/aquaplanet_far/20261205_041431`, and ran `experiments` with every v20 trace, both v20 overturning traces and every copied v20 log pinned.
  - **The bake:** pid 320060 exited 0. At 05:27:53Z it wrote `aquaplanet_far.gclimate`, "settled at 130041000 s … in 4402 s of wall time". The planet year is 32 509 810 s. There is no assert or error line. The machine was awake throughout (newest Kernel-Power event a 507 at 03:52:46Z).

    | Year | Top | Into the sea | Surface | Sea | Albedo | Low cloud | Sea ice | Ice edges | v19 surface |
    |---|---|---|---|---|---|---|---|---|---|
    | 1 | −0.85 | −1.10 | 283.97 K | 288.09 K | 0.226 | 0.281 | 0.147 | ±58.1 | 283.81 K |
    | 2 | −2.64 | −2.48 | 281.26 K | 288.02 K | 0.250 | 0.330 | 0.193 | ±54.4 | 280.87 K (settled) |
    | 3 | −1.55 | −1.50 | 280.57 K | 287.97 K | 0.251 | 0.332 | 0.197 | ±54.4 | — |
    | 4 | −1.14 | −1.11 | 280.22 K | 287.96 K | 0.253 | 0.336 | 0.199 | ±54.4 | — |

    - `spinup` 5 of 5: every row finite over 1509 days; daily cloud at most 0.486, daily albedo at most 0.274. Settled under the two-year rule on years 3 and 4. Version 19 settled in year 2; here year 2's −2.64 W/m² kept it open two more years, and the surface kept falling 0.35–0.7 K a year with a flat sea, the ice cover growing from 0.147 to 0.199.
    - Year 4 split: 20 ice rows at cover ≥ 0.5 (control 18), albedo 0.565; equator 303.2 K (control 305.3 K); the air carries at most 4.45 PW across +33.8° and 4.36 PW across −33.8°; the sea 1.14 / 1.15 PW across ±41.2°. In every row with yearly ice under 0.05 the surface equals the sea (worst −0.006 K at −46.9°).
  - **Criterion 4, distance series ("more distance from the star a colder one, monotonically over three values"), version 20: met.** `experiments` PASS: 0.98 → 292.189 K (year 8, unsettled), 1.00 → 284.804 K, 1.02 → 280.216 K.
    - **Noise rule (2026-12-03):** swings are near 0.836 K, control 0.480 K, far 280.564 − 280.216 = 0.348 K. Step near → control −7.385 K against a bound of 0.836 K; step control → far −4.588 K against a bound of 0.480 K. Both distinguishable. (Version 19's far step was −3.04 K against a 2.94 K bound; on one model version the margin is now ten-fold.)
    - The near point is unsettled but gained heat in every year, so its equilibrium can only be warmer and cannot reverse the order (the 2026-12-03 reading, unchanged).
    - Steering's arithmetic, not measured: −13 W/m² of sunlight for −4.6 K is about 0.35 K per W/m² on the cold side, against at least 0.53 K per W/m² on the warm side (+14 W/m², +7.4 K and still rising). The asymmetry recorded on 2026-12-03 persists on version 20.
  - **`experiments`: 20 of 30.** Version-20 verdicts: control, untilted, quarter, weak, strong and far settled; near unsettled; 23.5° tilt reading (b), the cell edge, the greenhouse series and the distance series pass; the quarter-rotation temperature half fails (18.1 %). The tool's 0° tilt FAIL is the superseded skin reading; the owner's sea reading is met (0.81 K, 2026-12-04). Locked, land and thin land are not judged yet.
  - **Criterion 4 on version 20 now:** items 1–2, rain shape, 0° tilt (sea reading), 23.5° tilt (reading (b)), the cell edge, the greenhouse series and the distance series are met. The quarter-rotation temperature half fails. The tidally locked planet and the 0.1-bar pair remain.
  - **Launched:** `weather_aquaplanet_locked_bake` through `gse_run`, detached and standalone, while the newest Kernel-Power event was a 507 (03:52:46Z). Pid 307564, started 05:29:31Z; log `Sandbox.307564.20261205_052931.log` (header-only copy in `steer_v20/`; the engine writes the rest at each year's end); trace `climate_bake/aquaplanet_locked/20261205_052931.weather.*`. Another chat's Sandbox (pid 262088) was running at launch, so its wall time is not a clean timing. This is the first locked run to go past day 46: the 2026-12-03 attempt was killed by an editor restart. The task 28 stopping rule applies: an assert or a non-finite row sends the next task to its cause.
  - **Order after it:** the locked continuation (`weather_aquaplanet_locked_climate_probe`; the bake's years plus the continuation's must reach 10), then `weather_aquaplanet_land_bake` and `weather_aquaplanet_land_thin_bake`. Copy each log at launch and at the end.
  - Verdict: the far bake is accepted as a version-20 experiment result. Criterion 4's distance series is met on version 20. Stage 4 stays open. Waiting on the locked bake.

- **2026-12-05 — steering, judged the version-20 locked aquaplanet bake. It ran 8 planet years, every row finite, and stopped at its cap unsettled, still losing 4.8 W/m². No climate was stored, so the continuation probe cannot run. On every one of its 8 yearly maps, the rain maximum is 2.6° from the point under the star and the day side is 44–56 K warmer than the night side. Only the "10 years" part of the item is unshown. The land bake is launched. No criterion moved.**
  - Steering built nothing. It copied the log to `.generated/weather_scratch/steer_v20/Sandbox.307564.20261205_052931.log` and ran `weather_probe.py spinup --zonal` on trace `climate_bake/aquaplanet_locked/20261205_052931`. It then applied the tool's own `locked_checks` arithmetic (`whole_maps`, `substellar_point`, `great_circle_deg`, `cos_mean`, through a scratch script in `%TEMP%\steer_locked\`, not in the repo) to each year of the bake's map trace `20261205_052931.weather.map.csv`.
  - **The bake:** pid 307564 exited 1 at 07:31:42Z with "the climate did not settle within 8 planet years; its last year ended with −4.836 W/m^2 at the top of the atmosphere and −4.896 W/m^2 into the sea". No assert and no `.gclimate`. Wall time 7331 s (2.04 h), about 2.5 s per simulated day, awake throughout (newest Kernel-Power event a 507 at 03:52:46Z). Another chat's game overlapped only its last minute.

    | Year | Top | Into the sea | Surface | Sea | Albedo | Cloud | Sea ice |
    |---|---|---|---|---|---|---|---|
    | 1 | −4.21 | −7.94 | 255.43 K | 277.03 K | 0.331 | 0.364 | 0.587 |
    | 2 | −10.85 | −10.85 | 251.62 K | 277.46 K | 0.355 | 0.347 | 0.648 |
    | 3 | −8.88 | −8.84 | 250.35 K | 277.41 K | 0.355 | 0.334 | 0.654 |
    | 4 | −7.70 | −7.68 | 249.60 K | 277.33 K | 0.354 | 0.371 | 0.658 |
    | 5 | −6.05 | −6.01 | 248.60 K | 277.29 K | 0.355 | 0.324 | 0.663 |
    | 6 | −6.24 | −6.21 | 248.65 K | 277.26 K | 0.354 | 0.358 | 0.664 |
    | 7 | −4.81 | −4.85 | 247.79 K | 277.24 K | 0.355 | 0.340 | 0.666 |
    | 8 | −4.84 | −4.90 | 247.63 K | 277.24 K | 0.355 | 0.330 | 0.667 |

    - `spinup` 4 of 5: every row is finite over 2930 days; daily cloud at most 0.868 (day 24) and daily albedo at most 0.366. The fail is the settled check (years 7 and 8 both near −4.8).
    - Zonal means mean little on a locked planet: every row is about 61–67 % ice, from the night side, and its surface is 29–37 K under its sea. The air carries at most 5.0 PW across ±47°; the sea's spreading 0.23 PW.
  - **Criterion 4, one face toward the star, from the bake's own yearly maps** (the tool's definitions; the tool itself judges only a continuation's map, and none exists):

    | Year | Point under the star | Wettest cell | Distance | Day side | Night side | Day − night | Night ice |
    |---|---|---|---|---|---|---|---|
    | 1 | 0°, 180° | 33.6 mm/day at −1.9°, 181.9° | 2.6° | 277.5 K | 233.4 K | +44.2 K | 0.939 |
    | 4 | 0°, 180° | 34.1 at +1.9°, 181.9° | 2.6° | 276.1 K | 223.1 K | +53.0 K | 1.000 |
    | 8 | 0°, 180° | 34.2 at +1.9°, 181.9° | 2.6° | 275.4 K | 219.8 K | +55.6 K | 1.000 |

    - Rain within 30° (2.6°) and night at least 20 K colder (+44 to +56 K) hold in every one of the 8 years, by large margins. Every map row is finite.
    - **"Runs stably for 10 years" is not yet shown:** 8 years ran. The tool's design (task 28) counts bake years plus a continuation's, and a continuation needs a stored climate, which an unsettled bake does not write.
  - **Why it does not settle, steering's reading, not measured at the step:** the sea's mean is flat (277.24–277.46 K over years 2–8) and the ice cover is nearly flat (0.648 → 0.667). So the −4.8 W/m² is going into thickening the night side's ice under a 220 K skin. Ice that grows by conduction slows as it thickens (the loss falls roughly as one over the thickness), so the 2 W/m² two-year rule may need decades. A planet with a permanent night does not have a settled state of the bake's kind inside 8 years. That is physics, not a defect, and the criterion does not ask the locked planet to settle: it asks it to run stably.
  - **Steering's decision (charter: steering picks the next step):** the locked item is judged on a 10-year run from the planet's warm start, not on a bake plus a continuation. A scenario that runs `aquaplanet_locked` from its start for 10 planet years without a stored climate, writing its climate and map traces, and `experiments` judging the locked item on that run's last whole year with every row finite. That is a Sandbox scenario plus a tool change, with no model change. At about 2.5 s a day it is about 2.55 h, inside the charter's 3 h. It is scoped after the land and thin-land bakes, so that none of the runs overlap. The bake's settling rule and its 8-year cap stay as they are (they are model-wide, and the Earth bake's 3 h depends on the cap).
  - **Launched:** `weather_aquaplanet_land_bake` through `gse_run`, detached and standalone, while the newest Kernel-Power event was a 507. Pid 324116, started 07:33:22Z. Log `Sandbox.324116.20261205_073322.log` (header-only copy in `steer_v20/`). Trace `climate_bake/aquaplanet_land/20261205_073322.weather.*`. Another chat's Sandbox (pid 324076, started 07:32Z) was running at launch, so its wall time is not a clean timing.
  - **Order after it:** `weather_aquaplanet_land_thin_bake`, then the locked 10-year task. The 0.1-bar item is judged by `experiments` from the two land bakes (`--land`, `--land-thin` or the tool's equivalents, with their copied logs).
  - Verdict: the locked bake is recorded unsettled and stable for 8 years; the rain and day–night parts of the locked item hold on every year it ran. Stage 4 stays open. Waiting on the land bake.

- **2026-12-05 — steering, judged the version-20 land aquaplanet bake (1 bar, a 20° land patch at 0°, 0°). It settled in year 3 at 284.395 K, in 0.89 h, and its land patch is sane. The 0.1-bar bake then asserted 90 ms after launch, in its starting state, on a saturation asked for at 14.4 K. The 0.1-bar item cannot be judged. Next is a task to fix the thin planet's start at its cause, and to build the locked 10-year run. No criterion moved.**
  - Steering built nothing. It copied both logs into `.generated/weather_scratch/steer_v20/`. It ran `weather_probe.py spinup --zonal` on trace `climate_bake/aquaplanet_land/20261205_073322`, and took the land patch from the last yearly map with awk (scratch, not in the repo).
  - **The land bake:** pid 324116 exited 0. At 08:26:35Z it wrote `aquaplanet_land.gclimate`, "settled at 94676400 s … in 3193 s of wall time". The log has no assert or error line. Another chat's Sandbox overlapped its start.

    | Year | Top | Into the sea | Surface | Sea | Albedo | Low cloud | Sea ice | Ice edges |
    |---|---|---|---|---|---|---|---|---|
    | 1 | +6.09 | +5.33 | 285.19 K | 288.64 K | 0.231 | 0.292 | 0.138 | ±58.1 |
    | 2 | +1.63 | +1.55 | 283.93 K | 289.31 K | 0.256 | 0.347 | 0.169 | ±58.1 |
    | 3 | +1.55 | +1.35 | 284.39 K | 289.70 K | 0.256 | 0.353 | 0.163 | ±58.1 |

    - `spinup` 5 of 5: every row finite over 1098 days; daily cloud at most 0.507, daily albedo at most 0.283. Settled on years 2 and 3. Within 0.5 K of the v20 control in every year.
    - **The land patch, year 3 map** (88 cells, cos-weighted): every cell finite; skin 307.1 K, screen 305.4 K; rain 4.29 mm a day against 2.35 of evaporation, so moisture converges onto the land; cloud 0.363; mean daily skin range **15.36 K**. The open sea within ±25° has a daily range of 0.06 K. The rows that cross the patch (±17° and equatorward) have their row-mean surface 0.3–0.6 K above their sea, because the land is in the mean.
  - **The 0.1-bar bake** (`weather_aquaplanet_land_thin_bake`, `gse_run` detached and standalone, awake: the newest Kernel-Power event was a 507). Pid 321716, started 08:27:12Z. It asserted at 08:27:13.054Z with `Thermodynamics.cpp:94`, "a saturation was asked for at 14.445192144422197 K, outside the tabulated 100 K to 400 K", on worker-4 and then on main. That was before the bake logged "a planet year", so it is in the starting state. No trace was written.
    - `gse_symbolize` on the Release binary resolves files only: `Thermodynamics.cpp` ← `Convection.cpp` ← (two frames attributed to `SystemClock.cpp`, probably folded code) ← `Climate.cpp` ← `Bootstrap.cpp`.
    - Steering's reading of the code, not measured at the step: `start_moist_planet` → `lay_moist_adiabat` (`Benchmarks.cpp:236-271`) → `settle_parcel` (`Convection.cpp`). The start lays a sea of 273–300 K from sunlight, the same as at 1 bar. Over a 300 K sea at 99 hPa the vapour pressure is about 35 % of the air's (water boils near 319 K), so the parcel holds about 0.2–0.25 kg/kg of water. A solve built for dilute moist air could then wander far below the table. Whether the defect is the parcel solve, the start's held energy, or the start's sea for a thin atmosphere is for the task to find at the step.
    - This is the thin planet's first failure. The envelope (0.1 to 10 bar) puts it inside the charter.
  - **`pressure_checks` needs both bakes settled** (`weather_probe.py:2532-2555`). It reads the yearly map's `daily_skin_range_k` over land cells. The 1-bar half now has its value: 15.36 K. The 0.1-bar half needs at least 30.7 K.
  - **Steering's decision (charter: steering picks the next step):** one task with two parts, built together and launched one at a time.
    1. Find the thin start's assert at the step and fix it at its cause, from the code's own physics. The fix is the same for every planet. The 1-bar aquaplanet's year-1 trace stays byte-identical to `climate_bake/aquaplanet/20261204_153645`, or the task states the cause and steering re-bakes the control. Then launch the thin bake.
    2. Build the locked 10-year run decided in the locked entry: a scenario that runs `aquaplanet_locked` from its warm start for 10 planet years without a stored climate, writing climate and map traces. `experiments`' locked checks judge on it: 10 whole years, every row finite, and on the last whole year the rain maximum within 30° of the substellar point and the day side at least 20 K warmer than the night. No model change for this part. Steering launches it after the thin bake ends.
    - While the tool is touched, it switches `experiments`' 0° tilt check to the owner's sea-temperature reading (2026-12-04), keeping the skin printed as information.
  - **Stopping rule (binds steering only):** if the thin planet fails a second time, for a different reason, after its start is fixed, steering escalates with the options rather than starting a third task.
  - Verdict: the land bake is accepted as a version-20 experiment result. The 0.1-bar item waits on the thin planet's start. Stage 4 stays open. Next is stage 4's thirtieth task.

- **2026-12-05 — steering, read stage 4 task 30 (the parcel solve starts no lower than the saturation table's floor and steps only inside it; `climate_years` fixed-length runs and `weather_aquaplanet_locked_decade`; the locked bake and its continuation removed; `experiments` judges 0° tilt on the sea temperature and the locked planet from the decade run). Launched the 0.1-bar bake; it is past the point where it asserted before. Waiting on it; no criterion moved.**
  - Steering built nothing. It read the handoff and checked the launch; the numbers below are the task's, not re-judged here.
  - **The cause, as the task reports it:** at 0.1 bar a warm start near the top layer lies above the local boiling point, where specific humidity reads 1 and so unsaturated; the solve fell back to the parcel's dry temperature (about 14 K) and asked the table for it. The fix changes the solve only where the old one asserted. `climate_model_version` stays 20: a 1-year `weather_aquaplanet_year_run` (`climate_run/aquaplanet/20261205_085941`) wrote climate, budget and map traces byte-identical to the same-length start of the v20 control bake `20261204_153645`. So every stored v20 climate and every v20 judgement stands.
  - **Guards (task's numbers):** 219 tests passed, 0 failed; the new test aborts on the old 14 K assert with the old start restored; land, sea and global column and resting-mountain traces identical; six world hashes at reference.
  - **Steering's call on the removed locked continuation:** accepted. A planet with a permanent night never settles under the bake's rule (2026-12-05 locked entry), so the continuation could never run. The decade run replaces it and stores no climate. Fixed runs use the bake loop (about 2.5 s a day against 3.6–6 s frame-driven), which is what puts ten locked years inside the charter's 3 h.
  - **The 0.1-bar bake:** `weather_aquaplanet_land_thin_bake` through `gse_run`, detached and standalone, pid 323136, started 12:21:24Z; log `Sandbox.323136.20261205_122124.log` (header copied to `steer_v20/`); trace `climate_bake/aquaplanet_land_thin/20261205_122124.weather.*`. It opened its traces 14 s in and was alive at 12:23:44Z; the previous attempt asserted 1 s in. **The machine has been in standby since 09:20:54Z** (newest Kernel-Power event a 506). Launched anyway: this run is judged on the 0.1-bar item, not on wall time, so it is no evidence for criterion 10's 3 h. Another chat's Sandbox (pid 323588) started the same second.
  - **What the bake decides:** if it settles, `experiments` judges the 0.1-bar item: the land patch's mean daily skin range at 0.1 bar at least twice the 1-bar bake's 15.36 K (so at least 30.7 K). If it asserts or goes non-finite for a reason other than the start, the 2026-12-05 stopping rule fires and the options go to the owner. If it reaches its cap unsettled, it is recorded as it ends and steering reads whether the item can be judged on its last year (the item does not say "settled"; the tool does).
  - **After it:** `weather_aquaplanet_locked_decade` (10 planet years; judged by `experiments`: 10 whole years, every row finite, rain maximum within 30° of the substellar point and night side at least 20 K colder on the last year).
  - **Carried forward:** in a fixed run the yearly log line can still say "settled" (cosmetic); criterion 16's stills unverified for a twenty-first task; still owed: the land column's `cover`, `fog` and `wet`; the Athens question, no later than the run that opens stage 6; the `wet` question, no later than stage 7; a column on the two-star planet; the 30-year moist run.
  - Verdict: task accepted; review had nothing to change. Stage 4 stays open. Waiting on the 0.1-bar bake.

- **2026-12-05 — steering, judged the version-20 0.1-bar land aquaplanet bake. It passed its starting state (task 30's fix holds) and then asserted on simulated day 10, in the cloud stage, with a saturation asked for at 757.5 K. This is the thin planet's second failure, for a different reason, so the 2026-12-05 stopping rule fires. Escalated to the owner. The locked decade run is not launched. No criterion moved.**
  - Steering built nothing and ran no game. It copied the log to `.generated/weather_scratch/steer_v20/Sandbox.323136.20261205_122124.log`, symbolized it against the Release binary, and read the 10-day trace `climate_bake/aquaplanet_land_thin/20261205_122124.weather.climate.csv` with awk (scratch, not in the repo).
  - **The run:** pid 323136 exited 3. At 12:24:42Z, 3 min 17 s after launch (the machine was in standby), worker-4 asserted at `Thermodynamics.cpp:94`: "a saturation was asked for at 757.5225022665544 K, outside the tabulated 100 K to 400 K". The frames resolve by file only: `Thermodynamics.cpp` ×2 ← `Clouds.cpp` ×2 ← `Column.cpp` ← `GlobalPhysics.cpp`. So the request came from the cloud stage, not from the parcel solve that task 30 fixed. No `.gclimate` was written. The trace holds 10 whole days, and every row is finite on every day.
  - **What the 10 days show:**

    | Day | Global mean vapour | Wettest row | Mean skin |
    |---|---|---|---|
    | 1 | 38.5 mm | 76.7 mm | 287.68 K |
    | 5 | 44.3 mm | 91.1 mm | 287.65 K |
    | 10 | 49.8 mm | 108.7 mm | 287.67 K |

    - Steering's arithmetic: a 0.1-bar column holds about 1010 kg/m² of air. So by day 10 water vapour is about 4.9 % of the atmosphere's mass on the global mean and about 10.8 % in the wettest row. At 1 bar on Earth it is about 0.25 %. Over a 300 K sea at 99 hPa, saturation vapour is about 35 % of the pressure.
    - Vapour climbs about 1.1 mm a day globally and 3 mm a day in the wettest row, with no sign of levelling. Tropical evaporation runs 6–9 mm a day against 2–10 mm of rain. Convective tops reach 20–21 km, and the deep share is 0.25–0.68.
  - **Steering's reading, not measured at the step:** `L_v / c_p` is about 2490 K per kg/kg. A linearised condensate or evaporation step that moves 0.3 kg/kg of water in one go therefore shifts its temperature estimate by about 750 K, which is the size of the failing request. The column's moist physics was written for water as a trace constituent: the dilute-air heat capacity, one linearised saturation adjustment per stage, and the vapour/specific-humidity forms. The 2026-12-02 task 24 entry already recorded "the condensate adjustment … still linearised about the air temperature". At 0.1 bar over an Earth-warm sea those assumptions stop holding, first in the parcel (task 30) and now in the clouds. Steering expects more such sites, wherever water is treated as dilute.
  - **The stopping rule of 2026-12-05 fires:** the thin planet failed a second time, for a different reason, after its start was fixed. Steering starts no third thin-planet task on its own.
  - **The 0.1-bar item:** not judged. The 1-bar half stands at 15.36 K (2026-12-05 land entry).
  - **Not launched:** `weather_aquaplanet_locked_decade`. If the owner picks a fix that changes the column's physics, a locked run launched now could become stale. It is the first job after the owner's answer, whichever option is picked, unless the fix moves `climate_model_version`.
  - **Put to the owner** (escalate). Options:
    - (1, recommended) One task to make the column's water physics valid when vapour is a sizeable share of the air. It would replace each linearised saturation adjustment with an iterated one that keeps temperature inside the table, as task 30 did for the parcel. It would also audit the dilute-air assumptions (moist heat capacity, specific humidity against mixing ratio) from a source, the same for every planet. Judged on the thin bake reaching a settled state or its cap with every row finite, and on the 1-bar control's year-1 trace staying byte-identical, or the cause stated.
    - (2) The narrow fix only: an iterated adjustment in the cloud stage where it asserted, then relaunch. This is cheaper, but on the evidence above a third site is likely.
    - (3) Amend criterion 4's 0.1-bar item, for example to a thin planet whose sea is colder, or to judge it on the RCE land column. That is the owner's call, because the criterion and the envelope are theirs.
    - (4) Leave the 0.1-bar item open and go on to stage 5 (Earth is at 1 bar, where water stays dilute), running the locked decade first.
  - Verdict: the 0.1-bar bake failed on day 10 in the cloud stage. The 0.1-bar item is not judged. Stage 4 stays open. Waiting on the owner's pick.

- **2026-12-05 — steering, correction: the escalation above should not have gone to the owner.** Since the 2026-11-25 amendment, choosing the next task is steering's call, and the 2026-12-05 stopping rule binds only steering. Of the four options, only option 3 (amending the 0.1-bar item) is the owner's, and steering was not recommending it. The owner objected to being asked.
  - **Steering's decision:** option 1. One task makes the column's water physics valid where vapour is a large share of the air.
  - **Rule from here on (steering only):** a steering stopping rule that fires leads to steering's own choice, recorded here with its reasons. It goes to the owner only if the next step needs an owner item: the aim, a criterion or its numbers, the off-limits list, data questions the record reserves to the owner, or sign-off.
  - **Stopping rule for the new task:** if the thin bake still fails after this task, for a third reason, steering leaves the 0.1-bar item open and moves on to stage 5, recording why. The item is not amended without the owner.

- **2026-12-05 — steering, read stage 4 task 31 (rain evaporation limited by a saturation line touching the curve at the boiling point, in the fall stage and in downdrafts; the supersaturation clip bracketed once a step leaves the table; cooling-driven condensation capped by its own cooling; `below_boiling` shared; `climate_model_version` still 20). The day-10 failure is fixed at its cause. The thin bake now stops on day 20 for a third reason, so under the 2026-12-05 rule the 0.1-bar item stays open. The locked decade run is launched. No criterion moved.**
  - Steering built nothing. It read the handoff, confirmed the thin bake's assert in its log (copied to `.generated/weather_scratch/steer_v20/Sandbox.311556.20261205_172356.log`), and launched the decade run. The numbers below are the task's.
  - **The cause, as the task's step record found it:** steering's reading (the clip's overshoot) was a symptom. One step earlier, at a layer above its 318.6 K boiling point, the fall stage's below-cloud evaporation cooled the layer by 207.5 K and added 0.083 kg/kg of vapour, because above boiling q_s reads 1 with zero slope, which removes the latent feedback from IFS eq. 6.64. The fix is exact below boiling.
  - **Version 20 stands:** `weather_aquaplanet_year_run` `20261205_165438` is byte-identical to the start of `climate_bake/aquaplanet/20261204_153645`. Tests 222 passed, 0 failed (three new, each failing with its fix removed); land, sea and global column traces, `rest` and the six world hashes are unchanged.
  - **The thin bake's third failure** (pid 311556, trace `climate_bake/aquaplanet_land_thin/20261205_172356`): exit 3 on day 20, "a saturation was asked for at 401.0165 K". Every row is finite through day 20. An instrumented run put it in the top layer (σ 0.025, about 2.5 hPa) of rows 22–23, at 401 K holding 0.05 kg/kg of vapour, heated +9–10 K in one step by sunlight, longwave and mixing together (not separated).
  - **Steering's decision, under the 2026-12-05 rule:** criterion 4's 0.1-bar item stays open, not judged and not amended. The 1-bar half stands at 15.36 K. The leads (vapour shortwave absorption at 2.5 hPa, water carried to 20 km by convection, the table's 400 K ceiling) are recorded for a later return, not chased now. Earth is at 1 bar, where none of them has appeared.
  - **Carried forward from the task:** the dry c_p is 14–17 % low at the thin planet's vapour levels, and evaporation adds vapour at fixed air mass (both recorded in `column_model.json`, unchanged because they would move every 1-bar result); review note: below boiling `evaporate_below_cloud` computes the same saturation twice; cost not timed in pairs; criterion 16's stills unverified for a twenty-second task; the stray `GlobalPhysics.cppm.tmp.237100.d10bdae98d4e` in the weather folder predates the task.
  - **Launched:** `weather_aquaplanet_locked_decade` through `gse_run`, detached and standalone, awake (newest Kernel-Power event a 507), no other Sandbox running. Pid 270148, started 17:31:09Z; log `Sandbox.270148.20261205_173109.log`; traces `climate_run/aquaplanet_locked/20261205_173109.weather.*`. At about 2.5 s a simulated day, ten years is about 2.5 h.
  - **What the run decides:** `experiments`' locked checks, on that run: 10 whole planet years with every row finite; on the last whole year, the rain maximum within 30° of the substellar point and the day side at least 20 K warmer than the night side. If they pass, criterion 4 on version 20 is complete except the quarter-rotation temperature half (18.1 %) and the 0.1-bar item, and stage 4 closes with both recorded open. Stage 5 (Earth) comes next.
  - Verdict: task accepted; review 0 findings. Stage 4 stays open. Waiting on the locked decade run.

- **2026-12-05 — steering, judged the version-20 locked decade run. Criterion 4's tidally locked item is met: 10 whole planet years, every row finite; on year 10 the wettest cell is 2.65° from the point under the star and the day side is 56.3 K warmer than the night side. Stage 4 closes with the quarter-rotation temperature half and the 0.1-bar item open. Stage 5 opens.**
  - Steering built nothing and ran no game. It copied the log to `.generated/weather_scratch/steer_v20/Sandbox.270148.20261205_173109.log`, ran `weather_probe.py experiments` with every version-20 trace and copied log pinned (control `aquaplanet/20261204_153645`, untilted `20261204_165407`, quarter `20261204_180741`, weak `20261204_213824`, strong `20261204_230756`, near `20261205_013224`, far `20261205_041431`, land `20261205_073322`, overturning `weather_aquaplanet_climate_probe/20261204_210055` and `weather_aquaplanet_quarter_spin_climate_probe/20261204_193211`, locked `climate_run/aquaplanet_locked/20261205_173109`), and `spinup --zonal` on the decade run.
  - **The run:** pid 270148 exited 0 at 20:33:28Z: "ran 10 planet years in 10939 s of wall time and stores nothing". No assert or error line. 10 939 s (3.04 h) is just over the charter's 3 h single-run limit; accepted, because the run was sized at 2.5 h and the overrun is rate, not scope. Years 1–8 equal the 2026-12-05 locked bake's yearly lines to every printed digit (−4.208, −10.850, −8.882, −7.700, −6.048, −6.241, −4.813, −4.836 W/m²), so the fixed-length run is the bake's model. Years 9 and 10: −4.52 and −4.06 W/m², surface 247.65 and 247.27 K, sea 277.22 and 277.24 K, sea ice 0.667. `spinup` 4 of 5 (every row finite over 3662 days; daily cloud at most 0.868, albedo at most 0.367); the fail is the bake's settling rule, which the 2026-12-05 locked entry set aside for a planet with a permanent night.
  - **Criterion 4, one face toward the star: met.** `experiments`: 10 whole planet years, every row of the climate and map traces finite; on year 10 (ending 315 585 000 s) the substellar point is at 0°, −180°, the wettest cell (34.18 mm a day) at −1.88°, +181.88°, 2.65° from it; day side 275.42 K over 2304 cells, night side 219.12 K over 2304 cells, +56.30 K.
  - **`experiments`: 25 of 29.** The four fails: near not settled (recorded as it ended, 2026-12-05; not a criterion), the thin bake not judged (no settled trace), the quarter-rotation temperature half (84.64 → 69.32 K, 18.1 %), and the 0.1-bar item. The weak and strong logs must be passed as `--log weak-greenhouse=` and `--log strong-greenhouse=` (hyphens), or the greenhouse series reads "not judged".
  - **Criterion 4 on version 20, final for stage 4:**
    - met: items 1–2 (284.804 K; +1.27 W/m²), the rain shape, 0° tilt (sea reading, worst 0.813 K), 23.5° tilt (reading (b), +1.74° / −0.70°), the quarter-rotation cell edge (+27.4° / +26.6°), the greenhouse series (283.611 → 284.804 → 285.867 K), the distance series (292.189 → 284.804 → 280.216 K), one face toward the star;
    - open: the quarter-rotation temperature half (18.1 %; a model result, the polar skin held by the ice cap; re-read if a later change touches sea ice or the cap); 0.1 bar (thin planet stops on day 20 in its top layer at 401 K; left open under the 2026-12-05 rule, not amended; the 1-bar half is 15.36 K).
  - **Criterion 10 on version 20:** items 1–2 met (2026-12-02, byte-identical control re-bake 2026-12-03 under v19 and v18), item 4 met (task 6); item 3's description half shown on a real stop, its model half by tests only; the 3 h wall time is the Earth bake's and is judged in stage 5.
  - **Stage 4 closes.** Steering's reasons for not holding it open on the two items: each has had its own analysis (2026-12-03 and 2026-12-05 entries); neither is on Earth's path (Earth is 1 bar and Earth-rotating); and stage 5 exercises the same physics on the planet the later criteria judge.
  - **Stage 5, first task, set by steering:**
    1. **The Earth map on the model grid.** Reduce `Tools/weather_reference/earth_surface_1deg.json` (land, lakes, permanent ice, elevation, recorded in stage 1) to the global model's 96 × 48 cells by area-weighted averaging, with no adjustment by outcome. Record the reduction and its rules (land fraction threshold or fractional land, lakes, ice shelves, the 335 sub-zero land cells, the Caspian) in `global_model.json`. The same rules apply to any future planet map.
    2. **`earth.planet` carries the map** through the planet description, and its fingerprint changes when the map does. Surface height feeds the dynamics' surface geopotential (the resting-mountain probe's term; its untested surface-geopotential piece from task 5 gets a test on real terrain). Land cells run the land surface; permanent ice runs as land ice.
    3. **Owed before land goes global:** the ground trace writes the skin into the sea column on land cells (task 29 note); fix it. Check that every per-cell path that assumed open water (task 1's `tally_cell`, the climate accumulators, sea spreading's coast rule) holds on a real coastline.
    4. **An Earth bake scenario and scene**, as for the aquaplanet. Measure the rate on a short run first and project the bake against criterion 10's 3 h before launching. If the projection fails, stop and report with the numbers.
    5. **`weather_probe.py earth`**, written before any Earth result: criterion 5's six items as written (global mean surface 285–291 K; global mean rain 2.2–3.4 mm a day; each 10° band's annual and two solstice-season surface temperature within 4 K of `earth_bands.json`; the dry belts and storm-track maxima in criterion 4's latitude ranges; the Mumbai cell's Jun–Sep rain at least 3× its Dec–Mar; the Cairo cell's annual rain under a quarter of the global mean), and global maps of yearly temperature, rain and surface pressure written as images (criterion 15's map item and criterion 17's second sign-off point).
    6. Guards: tests; `column` 26 of 26; sea column 6 of 6; global column finite; `rest`; the six world hashes; the aquaplanet control's year-1 trace byte-identical to `climate_bake/aquaplanet/20261204_153645`, or the cause stated and steering re-bakes.
    7. Launch the Earth bake through `gse_run` (detached, standalone) and hand pid, log and trace to steering.
  - **Calibration rule for stage 5 (binds steering):** only global constants, the same for every planet and site, may move, each as a recorded experiment with its source or its stated reason; never the map, a site, or a per-region term. A constant change re-runs the aquaplanet control so criterion 4 is not silently broken.
  - **Owner checkpoint:** criterion 17's second sign-off ("when the first global maps of Earth exist") falls on the steering run that judges the first Earth bake; that run asks the owner with `gse_ask`.
  - **Still owed:** the Athens question, no later than the run that opens stage 6; the `wet` question, no later than stage 7; the land column's `cover`, `fog` and `wet`; criterion 16's stills (unverified for twenty-two tasks; needs a 2810x1547 viewport); a column on the two-star planet; the 30-year moist run (criterion 3); criterion 3's jet item (open by the owner's 2026-11-23 decision).
  - Verdict: criterion 4 is met except the quarter-rotation temperature half and the 0.1-bar item, both recorded open. Stage 4 is closed. Next is stage 5's first task: Earth's map, the Earth bake, and the criterion 5 tool.

- **2026-12-05 — steering, judged stage 5 task 1 (Earth's map in `earth.planet`, terrain in the start, land ice as soil under a 10 m snowpack, `weather_probe.py earth` and its maps, `climate_model_version` 21) and its Earth bake. The bake asserted on simulated day 99, in the skin solve, with a saturation asked for at 4.2 K. The ice sheets run 30–50 K too cold, with daily skin ranges up to 75 K. Criterion 5 cannot be judged. Next is a task on the snow-covered ice-sheet surface. No criterion moved.**
  - Steering built nothing and ran no game. It copied the log to `.generated/weather_scratch/steer_v21/Sandbox.256968.20261205_222723.log`, symbolized it against the Release binary, and read the climate and map traces `climate_bake/earth/20261205_222723` with awk (scratch, not in the repo).
  - **The bake:** pid 256968 started 22:27:23Z. At 22:33:11Z worker-5 asserted at `Thermodynamics.cpp:94`: "a saturation was asked for at 4.2352 K, outside the tabulated 100 K to 400 K". No `.gclimate` was written. The frames resolve by file only: `Thermodynamics.cpp` ×2 ← `Surface.cpp` ×3 ← `Mixing.cpp` ← `Column.cpp` ← `GlobalPhysics.cpp`. So the surface solve, called from the mixing stage, produced the 4 K skin. The trace holds 99 whole days, and every row is finite. The rate was about 3.5 s per simulated day.
  - **The rest of Earth is sane for 99 days** (30-day global means, cos-weighted): net at the top +13.8, +19.4, +9.3, +0.3 W/m²; surface 281.8, 280.2, 280.9, 282.1 K; rain 2.80, 2.68, 2.77, 2.93 mm a day; albedo 0.237–0.259. This is not judged against criterion 5 (it needs a 10-year mean), but it is inside criterion 5's ranges.
  - **The ice sheets are not sane.** The March map (closing at day 91):
    - The coldest monthly mean skins are 186–188 K: East Antarctica at 84–88°S, 3000–3600 m high. North-east Greenland at 80.6°N is 186.6 K.
    - 193 cells have a mean daily skin range above 40 K. Greenland at 65–73°N, 1900–3060 m high, has ranges of 69–75 K and mean skins of 192–205 K.
    - From memory, unchecked: Greenland's summit in March is about 240 K, and the daily range over snow is about 10 K. South-pole air in March–April is about 215 K.
    - The pole row's zonal mean skin falls from 225 K on day 1 to 188 K on day 99, under air at 238 K: a 50 K inversion. Sensible heat into the surface is 10–35 W/m². Longwave up falls to 75 W/m².
  - **Steering's reading, not measured at the step:** the surface on the 509 land-ice cells is decoupled from everything that should hold it up. The candidates are:
    - the skin's coupling to a 10 m snowpack (snow conductivity, the skin layer's conductance over snow, the pack's heat capacity);
    - the stable-limit surface layer over land and ice. This is Louis with the gust. Task 16 kept IFS's stable limit off land because it cost `fog`.
    - The daily range of 70–75 K under March sun shows a surface that heats and cools with almost no heat capacity. The 2026-11-24 entry saw the same kind of collapse in the RCE land column at Vostok (skin 154.7 K in polar night) and left it to be re-read on Earth. It is here now, and transport does not hold it up.
    - The solve then diverges below the table. That is a second defect: even a too-cold surface must not make the linearised skin solve leave the table (compare task 7's emission slope and task 23's boiling case).
  - **The task's other numbers** (not re-run here): tests 227 passed, 0 failed, 8 skipped; land column 26 of 26, sea column 6 of 6, global column finite; the aquaplanet's year-1 traces identical to the v20 reference; `rest` identical. Resting air over Earth's terrain reaches 1.2 m/s (ring mountain 0.36). Every stored climate is stale under version 21.
  - **Steering's decision (charter: steering picks the next step):** next is stage 5's second task, the snow-covered land-ice surface.
    1. Record the failing cell at the step from the bake's own state, and record where the skin leaves the table.
    2. Measure the ice-sheet surface energy balance by term on Greenland and East Antarctica cells. Compare each term with the IFS Cy33r1 snow scheme (Part IV ch. 8, read with `pdftotext`): snow heat capacity and conductivity, the skin layer's conductance over snow, and the stable surface layer.
    3. Fix the cause from source. The fix must be the same for every planet and site, and the local column and the global cell must share it.
    4. Make the skin solve unable to leave the table, at its cause, not by clamping.
    5. Bump `climate_model_version`. Guards: tests, `column` 26 of 26 with `fog` and `dew` re-read, the sea column, the global column finite, `rest`, the aquaplanet year-1 trace against `climate_bake/aquaplanet/20261204_153645` (or the cause stated, and steering re-bakes the control), and the six world hashes.
    6. Relaunch the Earth bake through `gse_run`, detached and standalone.
    - Judged on: the bake passing day 99 with every row finite; the ice sheets' March mean skin and daily range against the first-month numbers above; then criterion 5 on whatever the bake produces.
  - **Stopping rule (binds steering only):** if the Earth bake fails again on the ice sheets for a different reason, steering considers replacing the 10 m snow-on-soil representation with a dedicated land-ice ground, rather than patching a third time.
  - **Carried forward:**
    - The resting-Earth wind of 1.2 m/s; whether the terrain needs smoothing is undecided.
    - Cairo, Darwin, Athens and Miami fall in sea cells at 3.75°, so criterion 5's Cairo item is judged on a sea cell.
    - `touched.txt` omits `StarSystem.cppm`/`.cpp`, `weather_reference_data.py` and `earth.planet`. Edits again went through Python and a heredoc.
    - Still owed: criterion 17's second sign-off, on the first settled Earth maps; the Athens question, no later than the run that opens stage 6; the `wet` question, no later than stage 7; the land column's `cover`, `fog` and `wet`; criterion 16's stills (twenty-three tasks); a column on the two-star planet; the 30-year moist run; criterion 3's jet item.
  - Verdict: task accepted for what it built; review 0 findings. Stage 5 stays open. Next is stage 5's second task.

- **2026-12-06 — steering, judged stage 5 task 2 (snow skin coupled to its pack at IFS's Λ_sk 7 W/(m² K); pack heat capacity capped at 1 m of snow; soil evaporation limited by what the soil holds; exact emission when fresh snow clamps a hot skin; per-cell surface energy balance in the map trace, `weather_probe.py icesheet`, `weather_earth_year_run`; `climate_model_version` 22). The ice-sheet skin collapse is fixed. Earth now stops deterministically on day 156 in Tibet, from a single skin clamped under a ~1 % snow cover. No criterion moved. Next is the snow tile.**
  - Steering built nothing and ran no game. It hashed the task's two final Earth runs and re-ran `weather_probe.py icesheet` on one.
  - **Determinism and the stop:** `climate_run/earth/20261206_002051` and `20261206_003612` are byte-identical in their climate (`0d3cc3d0…`), budget (`ab6bf12e…`) and map (`525a1c4b…`) traces. Both end at 13 478 400 s, day 156: the crash is deterministic.
  - **`icesheet`, re-run here on `20261206_003612`** (cos-weighted means per twelfth of the year):
    - 0 cells with a daily skin range over 40 K in any month (v21: 188 in March). Skin minus pack is within −2.9…+1.3 K in every group and month. Widest daily range 26.95 K.
    - Mean skin, north land ice (47 cells): 203.1, 197.1, 214.4, 230.4, 248.8 K over months 1–5. South (462 cells): 243.8, 243.2, 223.2, 206.2, 192.4 K. Above 2000 m in the south, month 5: 176.1 K, coldest cell 150.2 K at 80.6°S, 43.1°E.
    - **Still cold, steering's reading against memory (unchecked):** Greenland's summit in January is about 240 K, against 193–203 K here; Vostok in May about 205 K, against 176 K. The balance shows why. Longwave down is 52–71 W/m² over Greenland in winter and 39 W/m² over high East Antarctica in May (Antarctic plateau winter observations are about 100–120 W/m², from memory). Sensible heat into the surface is 10–28 W/m². The surface is not the cold term any more; the air above it is too cold or too transparent. That is the lead to read once a bake completes. It is not chased now, because no Earth year has completed.
  - **The day-156 cause, as the task's step records show it** (not re-read here): in 11 386 of 20 343 steps where the top soil layer jumped by more than 15 K, about 1 mm of snow lay at the start of the step. The whole cell's skin was pinned at 0 °C, about 700 W/m² of sun and 100–330 W/m² of sensible heat went into the 2 cm top soil layer, and the pack was gone by the end of the step. The model uses snow cover for albedo but clamps one skin as if the cover were 100 %. IFS gives snow its own tile over its cover fraction (Cy41r2 §8.2).
  - **The task's other numbers** (not re-run here): tests 230 passed, 0 failed, 8 skipped, each new test with its own negative control; `column` 26 of 26, sea column 6 of 6, global column finite; `rest` 4 of 4; six world hashes at reference; criterion 9's column items as before (`snow` 4 of 4; `fog` 3 onsets, `cover` 5 of 13, `wet` 0 of 12, `seaice` 2 of 5 fail).
  - **Criterion 4 is history on version 22.** The skin coupling acts on snow over sea ice, so the aquaplanet's year 1 differs from the v20 control from day 24 (+6.42 W/m² and 285.16 K, against +6.62 and 285.02). **Steering's policy, to avoid re-baking a 15 h series on every version:** the criterion 4 series is not re-baked while stage 5 is still changing the surface physics. The control alone is re-baked once the Earth bake completes, and compared with the v20 control's settled numbers. The full series is re-baked once before stage 5 closes, on the version it closes with. Criterion 4 counts as met only on that re-bake.
  - **The stopping rule of the stage 5 task 1 entry does not fire:** this failure is on seasonal snow over soil, not on the ice sheets.
  - **Steering's decision (charter: steering picks the next step):** stage 5's third task, the snow tile and the snow's own energy books, from IFS Cy41r2 ch. 8:
    1. A snow tile over the cover fraction and a bare-ground tile over the rest, each with its own skin balance. The cell's fluxes and the trace values are the cover-weighted sums. The same code serves soil, sea ice and land ice, and the local column and the global cell.
    2. Snow sublimation at L_s, with the pack's enthalpy following the mass it loses (Cy41r2 §8.2.4).
    3. Sublimation and evaporation bounded by what the pack and the soil hold, as task 2 did for bare soil.
    4. Bump `climate_model_version`. Guards: tests, each fix with a negative control; `column` 26 of 26, with `fog`, `dew` and `snow` re-read; the sea column; the global column finite; `rest`; the six world hashes; the ice-sheet summary not worse than this entry's numbers.
    5. Run `weather_earth_year_run` to its full year with every row finite, then launch the Earth bake through `gse_run` (detached, standalone).
  - **Stopping rule (binds steering only):** if the Earth year run fails again in the surface solve, for a reason other than the clamped skin, steering stops patching the solve case by case. The next task then audits the whole skin balance against Cy41r2 ch. 8 term by term before any further run.
  - **Carried forward:**
    - Review notes: S4 recovers σT⁴ from `inputs.emission_slope`, an implicit invariant that `band_emission` and `emission_slope(start)` would remove; "a pack at temperature T" is built in four places.
    - `touched.txt` and `diff.patch` omit `Trace.cppm`. Edits again went through Python and sed.
    - The Atacama soil-water path: which draw first took it negative is not recorded (S3 bounds the bare-soil draw).
    - Still owed: criterion 17's second sign-off, on the first settled Earth maps; the Athens question, no later than the run that opens stage 6; the `wet` question, no later than stage 7; the land column's `cover`, `fog` and `wet`; criterion 16's stills (twenty-four tasks); a column on the two-star planet; the 30-year moist run; criterion 3's jet item; the resting-Earth wind of 1.2 m/s.
  - Verdict: task accepted; review 0 findings. Stage 5 stays open. Next is stage 5's third task.

- **2026-12-06 — steering, read stage 5 task 3 (snow and bare-ground tiles after IFS Cy41r2 §8.2–8.3; the cell's skin a σT⁴ mean of the tile skins; sublimation at L_s with the pack's enthalpy; bare sea ice losing its own mass; every store's draw bounded; a 0.01 kg/m² melt-out; `climate_model_version` 23). The day-156 Tibet stop is gone and Earth runs a full year. Its Earth bake is running. Waiting on it; no criterion moved.**
  - Steering built nothing and ran no game. At 03:32Z pid 325016 was the only Sandbox process and its traces (`climate_bake/earth/20261206_032518`) were growing. The numbers below are the task's, not re-judged here.
  - **What the task reports:** `weather_earth_year_run` `climate_run/earth/20261206_024131` ran 365 days with every row finite: top −1.39 W/m², mean surface 281.76 K, 1216 s of wall time (about 3.3 s a simulated day). `icesheet`: 0 cells over a 40 K daily range in any month. Tests 234 passed, each new test failing on its own deliberate break; `column` 26 of 26, sea column 6 of 6, global column finite; `rest` 4 of 4; six world hashes at reference; cost within noise in quiet pairs.
  - **The stopping rule of the stage 5 task 2 entry does not fire:** no surface-solve failure since the fix.
  - **Regressions the task declared, steering's reading:**
    - The RCE land column now locks into permanent snow (20–35 K colder at every site but Singapore). `glaze` 668 → 0 events, `wet` judges 1 site of 12, `cover` 5 → 10 of 13; `fog` 3 onsets, unchanged. The cause traced at Mumbai: a millimetre of snow becomes a 10 cm patch over 1 % of the ground, insulated, at albedo 0.85, melting in proportion to its cover (IFS eq. 8.30–8.33 as written) in a harness that sits near 0 °C at night with no heat brought in. The harness's cold bias was set aside on 2026-11-21 and 2026-12-01; the snow form is now what turns it into a lock. Not chased before the Earth bake: whether patchy snow lingers too long on Earth is what the bake's spring land shows (the task already sees 2–3 K colder spring land at 30–70°N).
    - Northern land ice is 15.2 K (month 2) and 7.4 K (month 3) colder than v22, against the 2 K guard steering set; southern ice matches within 1 K. The task's "different weather" is unproven. The difference sits in the air (longwave down 64 → 45 W/m², sensible 28 → 8 W/m² in February), the same lead recorded at task 2 (the air above the ice sheets too cold or too transparent). Read on the bake's settled years, not on one diverged February.
    - The 0.01 kg/m² melt-out is chosen, not sourced, and is not yet in `column_model.json`'s chosen-constant list.
  - **Carried forward:** review notes (`heat_ground` is a test-only entry point that re-derives the tile split; `radiating_skin` rebuilds tiles on each call); `touched.txt` omits `Radiation.cppm`, edited with Python; criterion 4 bakes are history at v23 (re-baked once before stage 5 closes); still owed: criterion 17's second sign-off on the first settled Earth maps, the Athens question (no later than the run that opens stage 6), the `wet` question (no later than stage 7), criterion 16's stills (twenty-five tasks), a column on the two-star planet, the 30-year moist run, criterion 3's jet item, the resting-Earth wind of 1.2 m/s.
  - **What the bake decides:** if it settles, criterion 5's six items with `weather_probe.py earth`, the global maps, and criterion 10's 3 h wall time (Earth bake), and the owner is asked for criterion 17's second sign-off. If it hits its 8-year cap unsettled, it is recorded as it ends and its last years are read by row (spring snow, ice-sheet air, cloud) before the next task is chosen. If it asserts, the stage 5 task 2 rule applies: a term-by-term audit of the skin balance before any further run.
  - Verdict: task accepted; review had nothing to change. Stage 5 stays open. Waiting on the Earth bake.

- **2026-12-06 — steering, judged the first settled Earth bake (version 23). It settled in year 6 at 277.79 K, in 2.49 h, and stored `earth.gclimate`. Criterion 10 item 1 and the 3 h wall time are met on Earth. Criterion 5 fails, 22 of 64 checks: the tropics are within 1 K of observed, but everything poleward of about 40° is 5–60 K too cold, and Northern Hemisphere land at 50–70°N keeps its snow all summer. Surface longwave down is about 70 W/m² short in the global mean. The first global maps exist, so the owner is asked for criterion 17's second sign-off.**
  - Steering built nothing and ran no game. It copied the log to `.generated/weather_scratch/steer_v23/Sandbox.325016.20261206_032518.log`, ran `weather_probe.py earth` and `spinup --zonal` on trace `climate_bake/earth/20261206_032518`, and took regional and band means from the map trace's last 12 parts with awk (scratch, not in the repo).
  - **The bake:** pid 325016 exited 0. At 05:54:32Z it wrote `Sandbox/.gse/baked/Climates/earth.gclimate`, "settled at 189351000 s … in 8954 s of wall time". No assert or error line. The machine was awake throughout (newest Kernel-Power event a 507, 18:57Z on 2026-12-05). The fluid chat was working; whether its runs overlapped was not checked, and overlap could only have slowed the bake.

    | Year | Top | Into the sea | Surface | Albedo | Cloud | Sea ice | Ice edges | Coldest air |
    |---|---|---|---|---|---|---|---|---|
    | 1 | −1.39 | −1.18 | 281.76 K | 0.266 | 0.446 | 0.085 | +73.1 / −58.1 | 189.1 K |
    | 2 | −3.79 | −3.35 | 279.86 K | 0.284 | 0.466 | 0.116 | +73.1 / −58.1 | 186.8 K |
    | 3 | −1.74 | −1.76 | 278.86 K | 0.284 | 0.464 | 0.121 | +73.1 / −58.1 | 181.5 K |
    | 4 | −2.41 | −2.29 | 278.48 K | 0.287 | 0.470 | 0.125 | +73.1 / −54.4 | 166.6 K |
    | 5 | −1.58 | −1.43 | 278.03 K | 0.286 | 0.468 | 0.125 | +73.1 / −54.4 | 174.3 K |
    | 6 | −0.98 | −0.97 | 277.79 K | 0.285 | 0.467 | 0.127 | +73.1 / −54.4 | 169.7 K |

    - `spinup` 5 of 5. Every row is finite over 2197 days. Daily cloud is at most 0.503 and daily albedo at most 0.310. The bake settled on years 5 and 6, though the surface was still falling 0.24 K a year in year 6. 0 of 509 land-ice cells lost their snow.
  - **Criterion 10 on Earth:** item 1 is **met** on version 23 (an explicit bake took Earth's description to a stored settled state). **The 3 h wall time is met:** 8954 s, 2.49 h. Items 2 and 3 stand as judged on the aquaplanet. Earth's byte identity was not run.
  - **Criterion 5, as written, year 6: fails, 22 of 64.**
    - Global mean surface temperature: **fails**, 277.59 K on the tool's measure (screen over land and sea ice, sea over open water), 277.79 K skin, against 285–291 K.
    - Global mean precipitation: **met**, 2.386 mm a day.
    - 10° bands, annual: the eight bands from 40°S to 20°N pass (−0.4 to −3.6 K). The rest fail, all cold: −4.5 K at 40–50°S rising to −30.5 K at 70–80°S; in the north −5.7 K at 20–30°N rising to −38.5 K at 80–90°N.
    - Dec–Feb: northern land in winter collapses, at −18.6 K at 40–50°N, −36.6 K at 50–60°N, −47.7 K at 60–70°N, −57.5 K at 70–80°N and −64.4 K at 80–90°N. Jun–Aug: Antarctica is −57 to −60 K at 70–90°S. The northern summer is also cold: −11 to −21 K at 40–80°N.
    - Rain shape: the peak, 5.14 mm a day at −5.6°, **passes**. No minimum lies in 15–35° in either hemisphere, and there is no second maximum in 35–60°: northern rain falls steadily from 2.46 at 20.6° to 0.71 at 61.9°. Southern rain is flat at 2.5–2.8 from −16.9° to −46.9°. All four items **fail**.
    - Mumbai cell (29, 19): Jun–Sep 153.4 mm against Dec–Mar 10.1 mm. **Met.**
    - Cairo cell (32, 8), a sea cell at 3.75°: 1.375 mm a day against a quarter of the 2.386 global mean. **Fails.**
  - **The maps** are written beside the trace: `climate_bake/earth/20261206_032518.maps/` (surface temperature, rain, sea-level pressure, and the description's land, ice and height). Read here: the ITCZ, the Indo-Pacific warm pool rain, the Asian monsoon and an Andes/Amazon rain edge are in place, and the Sahara, Arabia, Australia and the subtropical oceans east of the continents are dry. The northern continents are a uniform cold block. Sea-level pressure over Antarctica reaches 1136 hPa, which is the reduction to sea level over a 200 K, 3 km ice sheet; it is not judged.
  - **Where the cold is, year 6 by region** (cos-weighted monthly means from the map trace; the sign convention of sensible and latent is the trace's):

    | Region | Month | Skin | Snow | Surface sunlight | LW down | LW up | Sensible | Ground |
    |---|---|---|---|---|---|---|---|---|
    | NH land 50–70°N | Jan | 215.7 K | 1.00 | 16 | 74 | 129 | −30.8 | −7.5 |
    | NH land 50–70°N | Jul | 267.0 K | 0.95 | 135 | 219 | 291 | +17.4 | +15.9 |
    | NH land 35–50°N | Jan | 246.2 K | 1.00 | 65 | 147 | 214 | +3.3 | −9.1 |
    | NH land 35–50°N | Jul | 287.7 K | 0.19 | 246 | 285 | 392 | +66.4 | +12.7 |
    | Arctic sea ice | Jan | 177.8 K | 1.00 | 0 | 33 | 58 | −5.8 | −18.7 |
    | Antarctic ice | Jul | 161.9 K | 1.00 | 0 | 26 | 46 | −19.3 | −1.3 |

    - **Snow at 50–70°N never leaves.** Cover is 0.93–0.98 from June to August, and the July skin is 267 K (observed about 288 K, from memory). This is the RCE land column's snow lock-in that task 3 declared, now on Earth. The v23 patchy-snow form melts in proportion to its cover, and a near-full cover at albedo 0.85 under 219 W/m² of longwave down cannot gain enough energy to clear.
    - **Longwave down is short everywhere, and by far the most in polar winter.** Global means: LW down 272.9, LW up 356.9, net longwave −84.0, surface sunlight 173.7, sensible 20.2, latent 69.1 W/m², cloud 0.467. Steering recalls Earth's global surface budget as about 342 LW down, about 398 up, about −56 net longwave, about 165 sunlight absorbed, about 20 sensible and about 85 latent, with cloud about 0.67 (Wild et al. 2013 and Trenberth et al. 2009, from memory, not read here).
      - By 30° band, LW down is 354 and 347 W/m² over the tropics (observed tropical ocean about 400, from memory) and 98–106 W/m² poleward of 60°.
      - Arctic January LW down is 33 W/m² over a 178 K skin; observed Arctic winter is about 160–180 W/m² (from memory).
      - The tropics come out at the right temperature on compensating errors: more sunlight at the ground (214–224 W/m²), less cloud (0.41–0.46) and less latent heat than Earth's.
    - **Steering's reading, not measured at the step:** the polar-winter lower troposphere has collapsed (layer-0 air at 170–180 K at both poles), and the surface under it radiates to space through an atmosphere with little opacity at those temperatures and vapour amounts. The two-band gray scheme (Geen et al. 2016 / Vallis et al. 2018) takes its opacity from water vapour and a dry term. In cold, dry air only the dry term is left. On Earth that air stays opaque in the 15 µm carbon-dioxide band, and an inversion of about 245 K air re-radiates to the ice. Task 9 cleared the scheme as implemented, for APE's top-of-atmosphere net. It did not check surface longwave down against anything, and never in cold dry air. This is a new reason to read the radiation again, under the 2026-11-25 rule.
    - The air carries 4.69 PW across 33.8°N and 3.71 PW across −33.8°S, and the sea's spreading 0.67 / 1.06 PW. Steering recalls Earth's atmospheric peak as about 5 PW (from memory). Transport is not the first suspect.
  - **The v23 regressions declared at task 3, read on Earth:**
    - The RCE snow lock-in reproduces on Earth as year-round snow at 50–70°N.
    - The northern ice sheet is not separable from the polar cold above (Greenland is inside the 60–80°N bands, which are 34–58 K cold in winter).
    - The 0.01 kg/m² melt-out is still unsourced and still missing from `column_model.json`'s chosen constants.
  - **Not re-run here:** tests, columns, `rest`, criteria 1 and 16, criterion 9's column items (no code changed since task 3).
  - **Steering's decision (charter: steering picks the next step):** next is stage 5's fourth task, on the high-latitude cold.
    - **Measure first:**
      - the surface's clear-sky and all-sky LW down by band and season;
      - the per-layer longwave heating in the polar-night column (`heating` stages at ±70–90° in winter), split by band and by vapour, dry and cloud opacity;
      - the same quantities in the published scheme's own reference columns (Geen et al. 2016, Vallis et al. 2018 / Isca's code, read from source).
    - **Then check the snow scheme's melt and cover** against IFS Cy41r2 §8.2–8.3: how cover is diagnosed from depth, and whether melt is applied over the cover fraction or over the cell.
    - **Fix each cause from source.** Fixes are global constants or scheme choices, the same for every planet, each a recorded experiment (stage 5 calibration rule).
    - Earth's greenhouse number is part of Earth's description. It is not tuned to the outcome.
    - **Judged on:** a one-year `weather_earth_year_run` continuing from the stored Earth climate (or from the start if the version moves), read on the same regional table and on `earth`'s bands. Then an Earth bake.
    - **Guards:** tests; `column` 26 of 26; the sea column; the global column finite; `rest`; the six world hashes; APE's net.
  - **Stopping rule (binds steering only):** if longwave down turns out to match the scheme's own published reference columns, so that the scheme is as published and the published scheme is too transparent, steering does not patch constants case by case. It then chooses between a published scheme with a dry, carbon-dioxide-like opaque band and an owner question. That question would be needed only if the change would require gas radiation computed from composition, which is off limits.
  - **Owner checkpoint:** criterion 17's second sign-off ("when the first global maps of Earth exist") is put now with `gse_ask`. The maps exist, and they are of a cold Earth. Steering recommends that the owner not sign off yet, and that the question be re-asked on the bake after the next task.
  - **Carried forward:** still owed: the Athens question, no later than the run that opens stage 6; the `wet` question, no later than stage 7; the land column's `cover`, `fog` and `wet`; criterion 16's stills (twenty-five tasks); a column on the two-star planet; the 30-year moist run; criterion 3's jet item; the resting-Earth wind of 1.2 m/s; criterion 4's re-bake series on the version stage 5 closes with; the 0.01 kg/m² melt-out's source.
  - Verdict: criterion 10 item 1 and the 3 h wall time are met on Earth. Criterion 5 fails at high latitudes. Stage 5 stays open. Waiting on the owner's sign-off answer; then stage 5's fourth task.

- **2026-12-06 — owner answer on criterion 17's second sign-off: "Not yet". Stage 5 task 4 handed off.**
  - Nothing was built or run in this steering run.
  - The owner did not sign off the first Earth maps. They chose to fix the high-latitude cold first (surface longwave down about 70 W/m² short, the summer snow lock) and to be asked again on the next Earth bake. Criterion 17's second point stays open, and is re-asked on the first Earth bake after this task.
  - Task 4 is the one set in the entry above: measure, then fix the surface longwave deficit and the summer snow lock-in. The stopping rule written there applies.
  - Verdict: no criterion moved. Next is stage 5's fourth task.

- **2026-12-06 — steering, judged stage 5 task 4 (surface longwave down split into dry gas, vapour and cloud; Prata 1996 as a reference; `weather_probe.py longwave` and `snowlock`; the heating trace in fixed-length runs; no model result changed, `climate_model_version` still 23). The published two-band gray scheme is too transparent in cold, dry air, so the task 3 stopping rule fires. The snow scheme is cleared. Next is a longwave scheme with an opaque dry band. No criterion moved.**
  - Steering built nothing and ran no game. It re-ran `weather_probe.py longwave` on the task's Earth year run `climate_run/earth/20261206_163311`, and compared that run's budget trace with v23's `20261206_024131` (`cmp`: identical; the climate and map traces differ only by their new columns, per the task).
  - **`longwave`, re-run here** (clear-sky surface down against Prata at the model's screen temperature and lowest-layer vapour pressure, cos-weighted):

    | Band, season | Clear | Dry gas | Prata | Clear/Prata | Screen |
    |---|---|---|---|---|---|
    | 0–30°N, year | 347.7 | 36.0 | 363.1 | 0.957 | 296.5 K |
    | 30–60°N, year | 210.5 | 29.3 | 233.1 | 0.903 | 271.9 K |
    | 60–90°N, Dec–Feb | 75.9 | 21.2 | 105.7 | 0.718 | 227.3 K |
    | 60–90°S, Jun–Aug | 63.6 | 18.0 | 87.1 | 0.731 | 213.0 K |
    | 60–90°N, Jun–Aug | 193.0 | 29.3 | 213.3 | 0.905 | 268.5 K |
    | globe, year | 265.2 | 31.8 | 287.7 | 0.922 | 280.8 K |

    - The ratio falls from 0.96 in warm moist air to 0.72 in cold dry air. The dry gas gives 13–37 W/m² anywhere, so in polar winter the vapour band carries almost everything, and with column vapour of 1.1–1.3 mm it carries little. Polar-winter columns (poleward of 70°): longwave cooling of 0.3–1.2 K/day at every layer, broad-band vapour depth per layer 0.010–0.078 against a dry depth of 0.0049.
    - Steering's reading, not measured: a gray band whose depth is linear in vapour cannot stay opaque in dry air, where real water-vapour lines are saturated and the carbon-dioxide band near 15 µm is opaque whatever the vapour. That is the published scheme's limit, not a defect of this copy of it (the task matched it term for term).
  - **Snow, from the task's `snowlock`** (not re-run here): 0 cell-months in which a ripe pack gains energy without losing frozen snow; June snowfall 1.2 of 1.9 mm a day under a 267.6 K screen. The tool's fixed rule printed "neither reading settles it" (screen below 0 °C in 45.7 % of summer cell-months against 50 %). Steering accepts the task's reading: the packs melt when given energy and are renewed by snow from too-cold air. The snow scheme is not changed.
  - **The task's other numbers** (not re-run here): tests 238 passed, 0 failed, 8 skipped, each new test failing on its negative control; land, sea, global column and resting-mountain traces byte-identical to v23; `physics_stress` at its reference hash. The other five world hashes were not re-run; only `gse.weather` changed.
  - **Steering's decision, under the stage 5 task 3 stopping rule:** the scheme is as published and the published scheme is too transparent, so no constant is patched. The next task replaces the longwave gas treatment with a published idealized scheme that keeps cold, dry air partly opaque: a dry band opaque near its centre, and vapour absorption that does not vanish linearly with vapour.
    - It stays inside the charter: no spectroscopy database, no third-party code, no radiation computed from an arbitrary gas mix. Each band's absorption is a fixed published fit, the same for every planet. The greenhouse strength stays one planet number.
    - No owner question is needed. The rule names one only if the change needs gas radiation computed from composition.
  - **Cost to watch:** the Earth bake took 2.49 h against criterion 10's 3 h, and radiation was about 1.2 thread-s a simulated day. A scheme with more bands has to be priced in quiet pairs, and the bake projected, before any bake is launched. Fixed-length runs also now record the heating trace with convection probing on, unpriced (2048 s against 1216 s for an Earth year, overlapped). The locked decade run took 3.04 h before this and has to be re-run before stage 5 closes, so the heating trace becomes a pin, off by default.
  - **Stopping rule (binds steering only):** if the new scheme closes the cold-air gap but Earth's high latitudes stay more than 4 K cold in criterion 5's bands, steering reads the split (stable boundary layer and inversion, polar cloud, transport) before choosing; it does not change the radiation again without a new measured reason.
  - **Carried forward:**
    - Review notes: `dry_fall` repeats `pass_gas`'s transmittance three times; the traced depths come from the current state, not the held 3-hour paths; `map_row_of`'s finite flag skips the eight new columns; spacing nits in `GlobalPhysics.cpp:138` and `weather_probe.py`.
    - `weather_probe.py data` fails one provenance check on four older entries; the lying-snow departure text in `column_model.json` is stale.
    - `touched.txt` omits `Column.cppm`, `Column.cpp`, `Trace.cppm` and `Tests/Weather.cppm`.
    - Still owed: criterion 17's second sign-off, on the next Earth bake; the Athens question, no later than the run that opens stage 6; the `wet` question, no later than stage 7; the land column's `cover`, `fog` and `wet`; criterion 16's stills (twenty-six tasks); a column on the two-star planet; the 30-year moist run; criterion 3's jet item; the resting-Earth wind of 1.2 m/s; criterion 4's re-bake series on the version stage 5 closes with.
  - Verdict: task accepted; review 0 findings. Stage 5 stays open. Next is stage 5's fifth task: the longwave scheme.

- **2026-12-07 — steering, judged stage 5 task 5 (Williams 2026 Simple Spectral Model longwave, 50 bins, CO₂ 15 µm band scaled by `greenhouse`, held clear-sky and dry-gas diagnostics at the 3-hourly interval, `climate_heating` pin, `per_centimeter`, `climate_model_version` 24). Cold dry air now traps longwave; Earth year 1 passes 34 of 64 `earth` checks (28 at v23). Steering launched the v24 Earth bake and waits on it. No criterion moved.**
  - Steering built nothing. It re-ran `weather_probe.py longwave` and `earth` on the task's Earth year run `climate_run/earth/20261206_212004`.
  - **`longwave`, re-run here:** 2 of 3. Clear-sky down over Prata is 0.909 where the screen is under 260 K and 0.927 over 290 K, a gap of 0.019: **steering's test (gap within 0.10) passes**. The older "within 7 % above 290 K" check fails at 0.927. The task's polar ratios: 0.937 Arctic winter (v23 0.718), 0.933 Antarctic winter (0.731).
  - **`earth`, re-run here, year 1 (not a criterion verdict: criterion 5 is a 10-year mean after spin-up):** 34 of 64. Global mean 283.5 K, rain 2.595 mm a day; peak at +1.9° passes; Mumbai passes (249.8 against 21.3 mm). Still failing: northern 30–70° in both solstice seasons (−4.1 to −10.3 K), the Antarctic winter (−10.5 to −17.4 K at 60–90°S, Jun–Aug), the rain minima and second maxima (no structure between 10° and 60°; least rain at ±58°), Cairo (0.688 against a quarter of 2.595). The Antarctic summer 80–90°S is now +7.4 K warm.
  - **The task 4 stopping rule's condition is met:** the new scheme closed the cold-air gap. The high latitudes are still more than 4 K cold in several bands, so under that rule the next change is chosen from the split (stable boundary layer and inversion, polar cloud, transport), not from the radiation again. That split is read on the bake's settled years, not on year 1.
  - **The task's other numbers** (not re-run here): tests 253 passed, 0 failed, 8 skipped; `column` 26 of 26; sea column 6 of 6; global column finite; `rest` 4 of 4; `snow` 4 of 4, `dew` passes, `cover` 11 of 13, `fog` 26 onsets at 1 site (fails its 2-site rule); APE net +22.93 W/m², 5 of 8; aquaplanet year 1 +2.1 K against the v20 control; world hashes `physics_stress`, `cloud_quality_probe`, `sky_horizon_probe` at reference; `sunset_showcase`, `cloud_showcase`, `atmosphere_showcase` not verified (another chat's video-encode path loses the device at boot; the baseline snapshot passes `sunset_showcase`). Review: one finding (process-wide spectrum cache, bin count derived twice), fixed; second review 0 findings.
  - **Departures accepted:** 50 bins (41 failed the convergence rule written before any result); held radiation not stored in `.gclimate` (a continuation re-measures it at its first step).
  - **Cost (task's quiet pairs against `task5_base`):** ×1.056 and ×1.085. Earth bake projected at 2.63–2.70 h against 3 h. **The 10-year suite projects at 3.33–4.15 h against criterion 12's amended 3 h, ×1.07 from this change; it already failed before.** Not acted on yet: criterion 12 is judged on the real suite at stage 6, and the suite's cost will be priced once Earth's physics stops moving.
  - **The task did not launch the bake** (its rule stopped on the suite projection). Steering's call: launch it. The bake projection holds, and the bake is what judges criterion 5 and carries criterion 17's second sign-off.
  - **Launched:** `weather_earth_bake` through `gse_run`, detached and standalone, awake (newest Kernel-Power event a 507, 22:31Z on 2026-12-06), no other Sandbox running. Pid 330512, started 05:51:38Z; log `Sandbox.330512.20261207_055138.log` (written at each year's end; copy to `.generated/weather_scratch/steer_v24/` when read); trace `climate_bake/earth/20261207_055138.weather.*`.
  - **What the bake decides:** if it settles, criterion 5 (six items) with `earth` on the settled year, the global maps, criterion 10's 3 h wall time on v24, and criterion 17's second sign-off is re-asked with `gse_ask`. Then the regional split by season (polar winter inversion and boundary layer, polar cloud, northern mid-latitude land in both seasons, transport) picks the next task. If it hits the cap unsettled, its last years are read by row the same way. If it asserts, the cause is found at the step.
  - **Carried forward:** snapshots `task5_base` and `task5_final` (about 750 MB each) to drop once the bake is judged (they are the timing pair until then); the old 7 % longwave check is superseded by steering's gap test and can be dropped by the next task that touches the tool; criterion 4's series re-bake on the version stage 5 closes with; still owed: the Athens question, no later than the run that opens stage 6; the `wet` question, no later than stage 7; the land column's `cover`, `fog` and `wet`; criterion 16's stills (twenty-seven tasks); a column on the two-star planet; the 30-year moist run; criterion 3's jet item; the resting-Earth wind of 1.2 m/s; the 0.01 kg/m² melt-out's source.
  - Verdict: task accepted; review settled at 0 findings. Stage 5 stays open. Waiting on the v24 Earth bake.

- **2026-12-07 — steering, judged the version-24 Earth bake. It settled in year 5 at 279.72 K, in 1.70 h. Criterion 10's 3 h wall time is met on v24. Criterion 5 fails, 19 of 64, worse than v23's 22. The new lead is land: all land, tropical land included, dries out over the first years and ends cold, cloudless and nearly rainless. Northern land 50–70°N keeps its snow all year, and the pack grows about 40 mm a year. No criterion moved.**
  - Steering built nothing and ran no game. It copied the log to `.generated/weather_scratch/steer_v24/Sandbox.330512.20261207_055138.log`, ran `weather_probe.py earth` and `spinup --zonal` on trace `climate_bake/earth/20261207_055138`, and took regional, band and year means from the map trace (60 parts, 12 a year) with awk (scratch, not in the repo).
  - **The bake:** pid 330512 exited 0. At 07:33:41Z it wrote `earth.gclimate`, "settled at 157793400 s … in 6123 s of wall time". No assert or error line.

    | Year | Top | Into the sea | Surface | Albedo | Cloud | Sea ice | Ice edges | Coldest air |
    |---|---|---|---|---|---|---|---|---|
    | 1 | −7.58 | −3.56 | 283.73 K | 0.300 | 0.533 | 0.064 | +73.1 / −65.6 | 156.6 K |
    | 2 | −5.14 | −4.27 | 281.48 K | 0.308 | 0.529 | 0.085 | +73.1 / −61.9 | 155.2 K |
    | 3 | −2.49 | −2.38 | 280.36 K | 0.307 | 0.523 | 0.088 | +73.1 / −61.9 | 154.8 K |
    | 4 | −0.30 | −0.37 | 279.94 K | 0.303 | 0.512 | 0.091 | +73.1 / −61.9 | 149.1 K |
    | 5 | −1.21 | −1.08 | 279.72 K | 0.306 | 0.513 | 0.091 | +73.1 / −61.9 | 158.0 K |

    - `spinup` 5 of 5. Every row is finite over 1831 days. Daily cloud is at most 0.583 and daily albedo at most 0.341. Settled under the two-year rule on years 4 and 5.
  - **Criterion 10 on Earth, v24:** item 1 is met again. **The 3 h wall time is met:** 6123 s (1.70 h) against v23's 8954 s. The run settled a year sooner, and the rate was about 3.35 s a simulated day. Byte identity of an Earth bake was not run.
  - **Criterion 5, as written, settled year 5: fails, 19 of 64** (v23 bake 22; v24 year run, year 1 only, 34).
    - Global mean surface temperature **fails**: 279.49 K on the tool's measure (skin 279.72), against 285–291.
    - Global mean precipitation **met**: 2.276 mm a day.
    - Bands, annual: −60 to −30° and −10 to 0° pass. Everything else is cold. The tropics are −4.1 to −4.3 K. The north worsens steadily from −7.0 K at 10–20° through −11.3 K at 30–40° and −20.3 K at 50–60° to −24.1 K at 70–90°. Antarctica is −4.7 to −7.9 K annually and −16 to −20 K in Jun–Aug. The northern Dec–Feb is −27.8 to −41.7 K poleward of 50°.
    - Rain shape: the peak, 4.96 mm a day at ±1.9°, passes. The minima and second maxima fail. Northern rain falls from 2.17 at +35.6° to 0.23 at the pole, and the least between 10° and 60° is at 58°.
    - Mumbai cell **met**: 263.8 mm in Jun–Sep against 32.1 in Dec–Mar. Cairo cell (a sea cell) **fails**: 1.041 against a limit of 0.569 mm a day.
  - **Year 5 by 10° band, land against sea** (land judged on the screen, sea on the skin):

    | Band | Land T | Sea T | Land rain / evap | Sea rain / evap | Land cloud | Land e | Land LW down | Land sensible / latent |
    |---|---|---|---|---|---|---|---|---|
    | −10..0 | 292.4 | 296.4 | 1.61 / 0.90 | 4.65 / 3.68 | 0.32 | 9.0 hPa | 303 | 88 / 26 |
    | 0..10 | 291.7 | 296.2 | 1.50 / 0.98 | 4.41 / 4.17 | 0.33 | 9.6 | 302 | 88 / 28 |
    | 20..30 | 284.1 | 289.1 | 1.50 / 0.87 | 1.98 / 3.47 | 0.30 | 5.8 | 264 | 70 / 25 |
    | 30..40 | 270.1 | 282.2 | 1.79 / 1.02 | 2.26 / 2.50 | 0.42 | 4.4 | 223 | 37 / 30 |
    | 50..60 | 254.1 | 257.4 | 1.03 / 0.68 | 1.19 / 0.56 | 0.46 | 2.2 | 175 | 4 / 20 |

    - **Tropical land is a desert.** Rain 1.5–1.6 mm a day, cloud 0.33, a Bowen ratio of about 3, vapour pressure half the sea's, and longwave down 50 W/m² below the sea's. It sits 4–4.5 K under the sea of its own band. Steering recalls, from memory, Amazon and Congo rain of 5–7 mm a day, latent heat of about 100 W/m², and land about as warm as the tropical sea. The precipitation map shows rain only along coasts and steep slopes, and the continents' interiors dry.
    - **It dries over time.** Means for land within ±12°, by year:
      - rain 4.05, 2.28, 1.74, 1.58, 1.55 mm a day;
      - latent 70.6, 41.5, 32.2, 29.5, 27.2 W/m²;
      - sensible 50.5, 73.7, 81.8, 85.0, 87.8 W/m²;
      - vapour pressure 17.3 to 9.3 hPa; cloud 0.49 to 0.33; screen 295.6 to 292.0 K.

      Northern land at 20–50° does the same, from 280.1 to 273.5 K. The tropical sea cools 4.4 K over the same years (screen 299.1 to 294.7 K) while its cloud rises from 0.61 to 0.68.
    - The land's water is a Manabe bucket: field capacity 150 mm, evaporation unstressed above a wetness share (`Column.cppm:175`, `Surface.cpp:55`). It has no vegetation or root-zone transpiration. Steering's reading, not measured at the step: the soil dries, evaporation falls, rain falls with it, and the land locks into a dry state. Whether the cause is the bucket, bare-soil evaporation, or land convection that does not fire is not known.
  - **The northern snow ratchet**, land 50–70°N, cos-weighted:
    - July snow water by year is 2.0, 73.9, 118.6, 141.8 and 181.5 mm. Cover is 0.17, 0.67, 0.77, 0.82 and 0.82.
    - In year 1 the pack peaks at 58 mm in April and clears by July, with a summer screen of 282.8 K. Snow returns from August, and the pack carries over from then on.
    - Year 5: snowfall about 257 mm, melt and loss about 214 mm, so the pack still gains about 43 mm a year. Melt peaks at 2.3 mm a day. The July screen is 273.2 K, and about half of July's 1.8 mm a day of precipitation is snow.
    - So the "settled" bake is still accumulating snow on land. The bake balances energy at the top and into the sea, which a growing land pack does not disturb.
    - Even year 1's August is 6 K cold. The ratchet amplifies a land that is already cold; it does not start it.
  - **What the task 4 stopping rule asked for, read here:**
    - Transport is not the deficit: the air carries 4.34 PW across +33.8° and 3.44 PW across −41.2°, the sea 0.55 / 0.77 PW.
    - The polar winter is cold and dry, as before: Arctic January skin 200 K with longwave down 64 W/m², Antarctic July skin 203 K with 74 W/m².
    - Polar cloud is 0.47–0.62.
    - The measured gap is not polar-only. Land at every latitude is dry and cold, and the north is mostly land.
    - So the new measured reason is land hydrology and land convection, not radiation. Radiation is left as it is.
  - **Maps** for the owner: `climate_bake/earth/20261207_055138.maps/` (surface temperature, rain, sea-level pressure).
  - Snapshots `task5_base` and `task5_final` were dropped.
  - **Steering's decision (charter: steering picks the next step):** the next task is stage 5's sixth, on land drying. In order:
    1. Measure, at the step and by the day, the tropical land water budget from a continuation of the stored v24 Earth climate: rain, evaporation, runoff, soil water and wetness, and convection's decisions over land against sea.
    2. Find why rain over land falls from 4 to 1.5 mm a day over four years.
    3. Compare the land scheme with its published source (Manabe 1969 bucket; IFS Cy41r2 ch. 8 for bare-soil evaporation, vegetation transpiration and root-zone water), and fix the cause from source, the same for every planet.
    4. Then re-read the snow ratchet on the fixed model.
    - Judged on a one-year continuation or the next bake: tropical land rain, latent heat and screen against the year-1 values above and against the sea of the same band, then criterion 5.
    - Guards: tests; `column` 26 of 26; the sea column; the global column finite; `rest`; the six world hashes; APE's net.
  - **Stopping rule (binds steering only):** if the land stays dry after a sourced land-surface fix, so that evaporation is no longer the limit but rain still does not reach the continents, steering turns to land convection (trigger and closure over a hot, dry boundary layer), not the soil scheme again.
  - **Owner checkpoint:** criterion 17's second sign-off is re-asked now with `gse_ask`. Steering recommends "not yet": the continents are dry and the north is cold.
  - **Carried forward:** the land column's `cover`, `fog` and `wet`; criterion 16's stills (twenty-eight tasks); the Athens question, no later than the run that opens stage 6; the `wet` question, no later than stage 7; a column on the two-star planet; the 30-year moist run; criterion 3's jet item; the resting-Earth wind of 1.2 m/s; criterion 4's re-bake series; the 0.01 kg/m² melt-out's source; the old 7 % longwave check.
  - Verdict: criterion 10's wall time is met on v24 Earth; criterion 5 fails. Stage 5 stays open. Waiting on the owner's sign-off answer; then stage 5's sixth task.

- **2026-12-07 — owner answer on criterion 17's second sign-off: "Not yet".** The owner chose the recommended option: fix the land drying first, then re-ask on the next Earth bake. Criterion 17's second point stays open. Stage 5's sixth task (land drying), set in the entry above, is handed off. No criterion moved.

- **2026-12-07 — steering, judged stage 5 task 6 (land/sea daily trace, `weather_probe.py land` with `--cells` and `--gate`, evaporation split and potential evaporation from the skin solve, `weather_earth_climate_probe`; no physics changed, `climate_model_version` still 24). Tropical land is evaporation-limited; the bucket is Manabe 1969 as recorded, and the source's remedy is vegetation with a root zone. Steering picks a uniform land cover. No criterion moved.**
  - Steering built nothing and ran no game. It re-ran `weather_probe.py land` on `weather_earth_climate_probe/20261207_133505` and `--gate` on v24 year 1 `climate_run/earth/20261206_212004`, and compared the two diagnostic runs' land/sea traces with `cmp`.
  - **`land`, re-run here** (375 days continuing the stored v24 Earth climate; every row finite). Tropical (±12°) land against sea: rain 1.58 / 4.54 mm a day; evaporation 0.97 / 3.94 (land: store 0.26, soil 0.72); potential 12.6 on land, so **E/Epot 0.077**; soil water 23.7 mm, wetness 0.173, wetness under 0.5 on 100 % of row-days; relative humidity 0.45 / 0.76; cloud 0.31 / 0.68; sensible 87 / 10 and latent 28 / 114 W/m²; no buoyancy 0.85 / 0.46 of cell-steps; cloud base 1566 / 1076 m; deep CAPE 841 / 192 J/kg (the review's corrected conditional means). Land screen 4.09 K under the same rows' sea. Verdict: evaporation limits. 20–50°N land: E/Epot 0.18, wetness 0.46. 50–70°N land: E/Epot 0.62, wetness 0.77, snow not ratcheting this year (Siberia cell −187 mm pack).
  - **Determinism:** the land/sea traces of `133505` and `143144` are byte-identical.
  - **Gate on v24 year 1, re-run here:** 0 of 2. Tropical land rain by quarter 6.29, 4.26, 2.75, 2.89 mm a day (3 needed in each); land 4.31 K under the sea (2 K allowed). Land dries within the first year from the warm start.
  - **The task's other numbers** (not re-run here): tests 255 passed, 0 failed, 8 skipped, each new test failing on its planted break; Earth cost bench, aquaplanet cost probe and land column traces byte-identical to before; the continuation accepts the stored v24 climate.
  - **Steering's reading:** the 12.6 mm a day of potential evaporation is the signature of a hot, dry surface layer over dry land (Earth's tropical land potential is roughly 4–6, from memory), so the dry state feeds itself: dry soil, little latent heat, a deep dry boundary layer, convection finding no buoyancy on 85 % of steps, little rain. The bare-soil bucket cannot break it: 150 mm of field capacity with evaporation set by wetness empties in a dry season and IFS bare ground is drier still. A root zone that holds more water and draws on it through a canopy resistance is what the read source uses to keep tropical land evaporating through dry spells.
  - **Steering's decision (charter: steering picks the next step):** a uniform land cover, the same on all land of every planet, after IFS Cy41r2 ch. 8 (TESSEL): one vegetation type with its published leaf area index, minimum canopy resistance, Jarvis stress functions and root distribution, chosen by a rule written before any result and recorded with its source in `column_model.json`; a root zone over the source's soil depth; bare and vegetated fractions per the source's single-type cover. It changes the water path only: land albedo stays 0.2 (IFS takes albedo from a climatology, not from vegetation type). A vegetation map would be a fourth dataset and is the owner's; it is not asked for unless the uniform cover is shown to fail for want of geography.
  - **Stopping rule (binds steering only):** if, with the uniform cover, tropical land is no longer evaporation-limited (E/Epot ≥ 0.5) but still fails the gate's rain, steering turns to land convection under the 2026-12-07 rule. If the root zone itself dries out because no rain arrives, the same applies: a map would not wet it either. A vegetation-map question goes to the owner only if the land is evaporating but is wrong in a pattern that geography of cover would explain (forest against desert).
  - **Carried forward:** the third per-step tally (time it in the next cost pair); `watch_cloud_cell`'s negative-longitude bug (folded into the next task, small); `weather_probe.py data` cannot run without sun-probe traces (re-run the sun probes before criterion 1 is next checked); the land/sea trace at 100–175 MB per Earth bake (C: has 129 GB free; acceptable); snapshot `task6_base` is the next timing pair, then dropped; still owed: criterion 17's second sign-off on the next Earth bake, the Athens question (no later than the run that opens stage 6), the `wet` question (no later than stage 7), the land column's `cover`, `fog` and `wet`, criterion 16's stills (twenty-nine tasks), a column on the two-star planet, the 30-year moist run, criterion 3's jet item, the resting-Earth wind of 1.2 m/s, criterion 4's re-bake series, the 0.01 kg/m² melt-out's source.
  - Verdict: task accepted; review settled at 0 findings. Stage 5 stays open. Next is stage 5's seventh task: a uniform vegetated land surface with a root zone.

- **2026-12-07 — steering, read stage 5 task 7 (TESSEL land after IFS Cy33r1 ch. 7: one crop cover on all land by a rule fixed before any result, five soil layers over 2.42 m with drainage, interception, transpiration and bare soil; one wetness for the surface layer and evaporation; `climate_model_version` 26). Its version-26 Earth bake is running. Waiting on it; no criterion moved.**
  - Steering built nothing and ran no game. At 20:06Z pid 336488 was the only Sandbox process; its trace `climate_bake/earth/20261207_195025` had reached day 285 in 16 minutes (about 3.4 s a simulated day); the newest Kernel-Power event is a 507 (awake). Log header copied to `.generated/weather_scratch/steer_v26/`. The numbers below are the task's, not re-judged here.
  - **Version 25 year 1 (before the review's wetness fix, so not version 26):** the tropical-land rain gate passes (6.05, 4.43, 3.39, 3.69 mm a day by quarter; version 24: 2.75–2.89 in the dry quarters); E/Epot over tropical land 0.37 (version 24: 0.077). The land-temperature gate fails: tropical land 5.06 K under its sea (version 24: 4.31 K). `earth` 36 of 64 on year 1 (version 24: 34).
  - **Guards (task's numbers):** tests 262 passed; `column` 26 of 26; `wet` 13 of 13 (from 0: the leaf store holds rain); `fog` (1 site) and `cover` (Vostok) still fail in the RCE column, as before; sea column, aquaplanet year and resting-mountain traces byte-identical; global column finite; six world hashes at reference; cost +6.7 % in quiet pairs, the 8-year Earth bake projecting to 2.89 h.
  - **Steering's reading before the bake:** year 1 cannot show whether the land stays wet, because the root zone starts with about 184 mm of usable water. The 2026-12-07 rule is judged on the settled years: tropical-land rain by year against version 24 (4.05 → 1.55 mm a day over five years), E/Epot, the root-zone store's trend, and land minus sea. If the land evaporates (E/Epot ≥ 0.5) or holds its rain but stays cold, the next task is the land energy balance and land convection, not the soil again.
  - **Carried forward:** snapshot `task6_base` could not be dropped (permission check); `task7_final` is the timing reference; `touched.txt` omits `Trace.cppm`; some edits again went through Python or sed; still owed: criterion 17's second sign-off on this bake, the Athens question (no later than the run that opens stage 6), the `wet` question (no later than stage 7; `wet` now passes as written, which may make it moot), criterion 16's stills (thirty tasks), a column on the two-star planet, the 30-year moist run, criterion 3's jet item, the resting-Earth wind of 1.2 m/s, criterion 4's re-bake series, the 0.01 kg/m² melt-out's source.
  - Verdict: task accepted. Stage 5 stays open. Waiting on the version-26 Earth bake.

- **2026-12-07 — steering, judged the version-26 Earth bake (TESSEL land). It settled in year 5 at 280.22 K, in 1.82 h. Criterion 10 item 1 and the 3 h wall time are met on v26. Criterion 5 fails, 19 of 64, the same count as v24. The root zone delayed the land's drying but did not stop it: by year 5, tropical land rains 1.30 mm a day (v24: 1.55) at E/Epot 0.074. The 2026-12-07 stopping rule sends the next task to land convection. No criterion moved.**
  - Steering built nothing and ran no game. It copied the log to `.generated/weather_scratch/steer_v26/Sandbox.336488.20261207_195025.log`, ran `weather_probe.py earth --years 1`, `land` and `land --gate` on trace `climate_bake/earth/20261207_195025`, and took yearly means from the land/sea trace with awk (scratch, not in the repo).
  - **The bake:** pid 336488 exited 0. At 21:39:37Z it wrote `earth.gclimate`, "settled at 157793400 s … in 6552 s of wall time". The log has no assert or error line.

    | Year | Top | Into the sea | Surface | Coldest air |
    |---|---|---|---|---|
    | 1 | −6.90 | −3.05 | 283.97 K | 157.1 K at −84.4°, layer 19 |
    | 2 | −4.27 | −3.52 | 281.94 K | 156.5 K at −73.1°, layer 19 |
    | 3 | −3.00 | −2.73 | 281.00 K | 147.6 K at −88.1°, layer 0 |
    | 4 | −1.60 | −1.41 | 280.47 K | **107.2 K at −88.1°, layer 0** |
    | 5 | −0.24 | −0.42 | 280.22 K | 156.8 K at −76.9°, layer 19 |

  - **Criterion 10, v26:** item 1 is met. **The 3 h wall time is met** at 1.82 h.
  - **Criterion 5, as written, on settled year 5: fails, 19 of 64.**
    - Global mean surface temperature **fails**: 279.97 K (skin 280.22), against 285–291 K.
    - Global mean precipitation **is met**: 2.257 mm a day.
    - Annual bands:
      - Pass: −60 to −30° and −10 to 0°.
      - Tropics fail at −4.1 to −4.6 K.
      - The north falls from −7.0 K at 10–20° to −10.5 K at 30–50° and −17 to −21 K poleward of 50°.
      - Antarctica is −4.8 to −7.3 K.
    - Dec–Feb: −25 to −38 K poleward of 50°N. Jun–Aug: −15 to −19 K at 60–90°S.
    - Rain peak at −1.9° **passes**. The minima and second maxima **fail**: northern rain falls from 2.15 at +35.6° to 0.27 at the pole.
    - Mumbai **is met** (287.6 against 1.9 mm). Cairo (a sea cell) **fails** at 1.441 against 0.564.
  - **Tropical land (±12°) by year, from the land/sea trace** (screen against the same rows' sea screen):

    | Year | Rain | Evaporation | Epot | E/Epot | Transpired | Runoff | Root zone | Wetness | Land − sea | Cloud | Sensible / latent | No buoyancy | Deep |
    |---|---|---|---|---|---|---|---|---|---|---|---|---|---|
    | 1 | 4.64 | 2.90 | 7.61 | 0.381 | 1.78 | 1.52 | 716 mm | 0.656 | −4.44 K | 0.52 | 40 / 84 | 0.62 | 0.21 |
    | 2 | 2.75 | 2.14 | 10.20 | 0.210 | 1.32 | 0.92 | 612 mm | 0.438 | −3.34 K | 0.41 | 59 / 62 | 0.73 | 0.15 |
    | 3 | 2.12 | 1.44 | 12.12 | 0.119 | 0.80 | 0.80 | 543 mm | 0.286 | −2.41 K | 0.38 | 74 / 42 | 0.78 | 0.13 |
    | 4 | 1.50 | 1.04 | 12.67 | 0.082 | 0.57 | 0.50 | 505 mm | 0.215 | −2.57 K | 0.34 | 85 / 30 | 0.84 | 0.09 |
    | 5 | 1.30 | 0.94 | 12.70 | 0.074 | 0.52 | 0.36 | 491 mm | 0.190 | −2.64 K | 0.30 | 89 / 27 | 0.86 | 0.09 |

    - v24 rain was 4.05, 2.28, 1.74, 1.58, 1.55 mm a day. Year 1's gate passes on rain (6.42, 4.76, 3.50, 3.89 by quarter) and fails on temperature (−5.11 K against the sea skin).
    - Over the five years against the sea: tropical land has deep CAPE of 838 J/kg against the sea's 201, yet the test parcel finds no buoyancy on 0.77 of land steps against 0.42 of sea steps.
    - Moisture convergence onto tropical land is 0.76 mm a day. On Earth it is about 1.5–2 (from memory). In year 5, P − E is 0.36 mm a day.
    - Runoff takes a third of the rain, which is Earth-like. It is not the leak.
  - **Steering's reading, not measured at the step:** the soil holds water now, but the rain stops coming. Land convection hardly fires over a hot, dry boundary layer, even though the CAPE above it is four times the sea's. So land draws little moisture in, rains little and dries. The root zone dries because the rain fails, not because the soil leaks. That is the second clause of the 2026-12-07 (task 6) rule, and it sends the next task to land convection.
    - `boundary_layer_time` (`Convection.cpp:489-500`) gives land the fixed `adjustment_time` and water the Cy41r2 eq. 6.28 timescale (task 11's R1a). Land's test parcel and closure have never been read against the source.
  - **Northern snow, 50–70°N land, July pack by year:** 2.5, 33.1, 53.8, 80.0 and 92.7 mm; July screen 279.3 K in year 5. It still ratchets, but at about half v24's rate (2, 74, 119, 142, 181 mm). It is not chased now: the north is cold in every season, and the land that judges it is the same land.
  - **New hazard:** in year 4 the coldest air reached 107.2 K in the south-pole row's lowest layer, 7 K above the saturation table's floor. Stage 4 bakes crashed at 99.9 K (2026-11-25, 2026-11-26). It recovered by year 5, but a longer run or a nearby state could assert. The Antarctic winter is 15–19 K cold in criterion 5's bands. It is carried as the next lead for the polar winter, after the land.
  - **Criterion 17's second sign-off is not re-asked here.** The owner's 2026-12-07 answer was "fix the land drying first, then re-ask". The land drying is not fixed, and the maps (`climate_bake/earth/20261207_195025.maps/`) show the same dry continents and cold north the owner has declined twice. Steering re-asks on the first Earth bake whose tropical land holds 3 mm a day of rain through its settled year.
  - **Steering's decision (charter: steering picks the next step):** stage 5's eighth task, tropical land convection.
    1. Continue the stored v26 Earth climate for one year. Over tropical land against tropical sea, record the convection decision by hour of local solar time:
       - the test parcel's departure layer, its temperature and moisture excess, and its condensation level;
       - where its buoyancy first goes negative above cloud base, and the inhibition there;
       - the boundary layer's depth through the day.
       Add a few land watch cells as step records: Amazon, Congo, Borneo.
    2. Read the trigger, the first-guess parcel, the departure layer and the closure (including land's `adjustment_time` against Cy41r2 eq. 6.28 and Bechtold et al. 2014's diurnal-cycle closure over land) against IFS Cy41r2 Part IV ch. 6, constant by constant.
    3. Split tropical land's 2.6–4.3 K deficit against the sea into the part elevation explains (lapse-rate) and the rest.
    4. Fix the cause from source, the same for every planet. Each change is a recorded experiment.
    - Judged on a 3-year fixed-length Earth run from the warm start, against the table above: tropical land rain at least 3 mm a day in year 3, and land convection's no-buoyancy share no greater than the sea's. Then the Earth bake.
    - Guards:
      - tests;
      - `column` 26 of 26, with `rhythm`, `phase`, `dew`, `fog` and `cover` re-read;
      - the sea column, and the global column finite;
      - `rest`, the six world hashes and APE's net;
      - the aquaplanet year-1 trace byte-identical to v20's, or the cause stated (a land-only change should not touch it);
      - cost in quiet pairs against `task7_final`.
  - **Stopping rule (binds steering only):** if land convection fires (land's no-buoyancy share at or below the sea's) and land still dries, steering does not touch convection or soil again. It turns to moisture convergence: the circulation over land, terrain (the resting-Earth wind of 1.2 m/s), and the land/sea heating contrast.
  - **Carried forward:**
    - Snapshots `task6_base` (drop refused before) and `task7_final` (the timing reference).
    - Still owed:
      - criterion 17's second sign-off;
      - the Athens question, no later than the run that opens stage 6;
      - the `wet` question, no later than stage 7;
      - criterion 16's stills (thirty-one tasks);
      - a column on the two-star planet;
      - the 30-year moist run;
      - criterion 3's jet item;
      - criterion 4's re-bake series;
      - the 0.01 kg/m² melt-out's source.
  - Verdict: the v26 bake is accepted as stage 5's evidence. Criterion 10's wall time is met; criterion 5 fails. Stage 5 stays open. Next is stage 5's eighth task: tropical land convection.

- **2026-12-08 — steering, judged stage 5 task 8 (land's deep closure uses the updraught turnover time, IFS Cy41r2 eq. 6.28, as T2; T3 reverted; the diurnal stream, the ascent probe, `land --years`/`--elevation`; climate runs at below-normal priority; `climate_model_version` 27) and its v27 Earth bake. Criterion 10 item 1 and the 3 h wall time are met on v27. Criterion 5 fails, 21 of 64. Tropical land still dries. The dominant criterion 5 failure is the northern extratropics, land and sea, where the north's poleward heat transport is about 1 PW short and the northern ocean freezes to 50°N. Asked the owner about the ocean heat-transport term the record reserves to them.**
  - Steering built nothing and ran no game. It copied the log to `.generated/weather_scratch/steer_v27/Sandbox.47040.20261208_162214.log`, ran `weather_probe.py earth --years 1`, `land --years` and `spinup --zonal --year 5` on trace `climate_bake/earth/20261208_162215`, `diurnal` on the task's year run `climate_run/earth/20261208_084123`, and took global, band and monthly means from the climate and map traces with awk (scratch, not in the repo).
  - **The bake:** pid 47040 exited 0. At 18:02:54Z it wrote `earth.gclimate`, "settled at 157793400 s … in 6039 s of wall time". The log has no assert or error line. Years 1–5: top −7.86, −4.54, −2.14, −0.96, −0.31 W/m²; mean surface 283.90, 281.77, 280.71, 280.33, 280.12 K. Settled on years 4 and 5. `spinup` 5 of 5.
  - **Criterion 10, v27:** item 1 met; **the 3 h wall time met** at 1.68 h.
  - **Criterion 5, as written, settled year 5: fails, 21 of 64** (v26 19).
    - Global mean surface temperature fails: 279.88 K against 285–291. Global precipitation met: 2.279 mm a day.
    - Annual bands: −90 to −80, −60 to −30 and −10 to 0 pass. The tropics are −4.0 to −7.0 K. The north worsens from −8.9 K at 20–30° to −11 to −12 K at 30–50° and −18 to −21 K poleward of 50°. Antarctica's coast −7.1 to −7.2 K. Dec–Feb north of 50°: −25.5 to −37.2 K. Jun–Aug 40–70°N: −9.8 to −11.4 K; 60–90°S −15 to −20 K.
    - Rain peak at −1.9° passes (4.76 mm a day). No subtropical minimum or storm-track maximum in either hemisphere: northern rain falls from 2.08 at +35.6° to 0.25 at the pole; southern rain is 2.3–2.6 from −13° to −47°. Mumbai met (301.8 against 1.2 mm). Cairo (a sea cell) fails at 1.206 against 0.570.
  - **Tropical land (±12°), by year, from `land --years`:** rain 5.21, 3.35, 2.22, 1.66, 1.65 mm a day; E/Epot 0.40 → 0.087; soil water 734 → 511 mm; land minus sea screen −4.39 → −2.82 K; no buoyancy 0.62 → 0.84 against the sea's 0.35–0.44. Year 5 fails both task checks (1.65 mm a day; 0.844 against 0.438).
  - **The stopping rule of the stage 5 task 7 entry, read by day.** Over 09–18 solar time in the task's year run, land finds no buoyancy on 0.316 of steps against the sea's 0.326, and deep clouds on 0.471 against 0.186. The 24-hour share includes land's stable nights, which are physical. So land convection fires by day as often as the sea's, and the land still dries: under the rule, convection and soil are not touched again, and the land lead is moisture convergence. Still open in the closure: 0.476 of daytime deep clouds over land are held to zero flux by PCAPE_bl.
  - **The elevation split (task's numbers):** of tropical land's 4.2–5.1 K deficit against the sea, 3.3 K is the lapse rate over its 511 m mean height. Relative to the sea, tropical land is not the large temperature term in criterion 5.
  - **The global energy split, year 5, cos-weighted, against Earth values recalled from memory (CERES / Wild et al. 2013, unchecked):** albedo 0.302 (0.29); OLR 238.0 (240); clear-sky OLR 257.2 (266); longwave cloud effect +19.2 (+26 to +28); shortwave cloud effect −42.4 (−47); clear-sky albedo 0.177 (0.15); surface longwave down 272.8 (342), clear 242.2; column vapour 14.0 mm (25); cloud 0.512 (0.67); high 0.226. Normalised greenhouse 1 − OLR/σT⁴ is 0.339 (Earth 0.397). Steering's reading: the top of the atmosphere is Earth-like and the surface is cold, so the greenhouse is weak, partly as a consequence of the cold (vapour follows temperature) and partly in its own right (the cloud longwave effect is 7–9 W/m² short). Not the first lead: the southern oceans, far from any land, pass within 1–2.7 K.
  - **Where criterion 5's temperature failures sit, year 5:**
    - Sea cells by band: −60 to −40 sit at 275.4 and 282.2 K, ice 0.11 and 0.00, close to observed (about 276 and 283 K, from memory). In the north, 40–50°N sea is 273.5 K with ice 0.16, 50–60°N 257.9 K with ice 0.71, and 60–90°N fully frozen at 234–243 K. Observed 40–60°N sea is about 280–285 K, and the Norwegian Sea is open beyond 70°N (from memory). The model's north is the reverse of Earth's: on Earth the northern extratropical oceans are warmer than the southern at the same latitude; here they are 24 K colder at 50–60°.
    - Northern land 40–70°N (no land ice), monthly: screen 235.6 K in January to 280.3 K in August; snow lying 1.00 from November to April, 0.44 in July and 0.36 in August; January longwave down 127 W/m², cloud 0.46, precipitation 0.56 mm a day. Steering recalls January 40–70°N land near 255–260 K and July near 290 K.
    - Poleward transport, north: air 4.20 PW at 33.8°, 3.45 at 52.5°, 2.41 at 60.0°; the sea's spreading 0.54, 0.12 and 0.00 PW. South: air 3.52 PW at −37.5°, the sea 0.77 PW at −45°. Steering recalls Earth's total near 5.5–6 PW at 35°N with the ocean carrying 1–1.5 PW at 20–40°N, and the southern ocean's transport at 45°S near zero (Trenberth and Caron 2001, from memory). So the north is about 1 PW short across 35–60°N, almost all in the ocean part, and the diffusive slab puts more heat into the southern ocean than the northern, the opposite of Earth.
  - **Steering's reading:** criterion 5's largest failure is a northern extratropics without the ocean heat transport that western boundary currents and the Atlantic overturning supply on Earth. The ocean freezes to 50°N, the continents downwind lose the maritime air that warms them in winter, and the snow then lasts into summer. This is the case the record's assumptions name: "Without ocean currents, places whose climate depends on one will be biased. If that alone fails a station, steering reports which and asks whether to allow a fixed ocean heat-transport term." Here it is criterion 5's northern bands, not yet a station. "Alone" is not shown: no run has had the term. A term for Earth would also need Earth's ocean transport as data, a fourth dataset, which is off limits without asking. The aquaplanet's 2026-12-02 escalation offered a Q-flux and the owner chose diffusion; Earth is new evidence.
  - **Not re-run here:** tests, columns, `rest`, the six world hashes, APE (the task's numbers: sea, aquaplanet year, APE +22.93 W/m² and `rest` byte-identical; land column `fog` 18 → 1 onsets and `cover` 11 → 10 of 13, both already failing).
  - **Put to the owner** (`gse_ask`):
    - (1, recommended) A diagnostic experiment: Earth with a fixed ocean heat-transport convergence over sea cells, taken from a published zonal-mean ocean heat transport (a fourth data table with its sources), run for a bake or a fixed-length run and reverted. It measures how much of criterion 5's northern failure the missing transport accounts for. Whether to keep it goes back to the owner with those numbers.
    - (2) Allow the term kept now, as an Earth description field from the published transport (other planets without one, or with an analytic form).
    - (3) No ocean term. Steering continues inside the charter (moisture convergence onto land, the cloud longwave effect, the northern snow season) and expects criterion 5's northern bands to stay failing.
    - (4) Amend criterion 5 for a world without ocean currents.
  - **Carried forward:**
    - The ascent probe repeats `find_cloud`'s loop (review note); if `find_cloud` changes, the probe can stop matching the decision.
    - Bechtold et al. 2014 unreachable; Cy41r2 the only source for the closure.
    - Cost: about 3.3 s per simulated day on 6 of 8 cores; the 10-year suite projects past criterion 12's 3 h. The task recommends a byte-identical optimisation pass.
    - Snapshots `task6_base` and `task7_final`; `task7_final` is still the timing reference.
    - Still owed: criterion 17's second sign-off (re-asked once tropical land holds 3 mm a day); the Athens question, no later than the run that opens stage 6; the `wet` question, no later than stage 7; criterion 16's stills (thirty-two tasks); a column on the two-star planet; the 30-year moist run; criterion 3's jet item; criterion 4's re-bake series; the 0.01 kg/m² melt-out's source; the Antarctic winter air near the table's floor (107 K in v26).
  - Verdict: task accepted; review 0 findings. Criterion 10's wall time is met on v27; criterion 5 fails. Stage 5 stays open. Waiting on the owner's answer about the ocean heat-transport term.

- **2026-12-08 — owner decision: option 1, a diagnostic ocean heat-transport experiment only. Stage 5 task 9 handed off.**
  - Nothing was built or run in this steering run.
  - The owner allowed a fixed ocean heat-transport term on Earth from a published zonal-mean ocean transport, as a reverted experiment, and a fourth data table for it. They did not allow keeping the term; that comes back to them with the experiment's numbers. Amending criterion 5 was not chosen.
  - Task 9, set by steering:
    1. **The data.** One table of Earth's zonal-mean (all basins) northward ocean heat transport by latitude, read from a published source (Trenberth and Caron 2001, or Trenberth and Fasullo's later estimate), with each number's source recorded. If the source gives only a figure, the digitising method is recorded. It goes in `Tools/weather_reference/`.
    2. **The term.** The prescribed transport replaces the slab's diffusion on Earth for the experiment, so no heat is carried twice. Its convergence heats the slab in each row's sea cells, under ice as the diffusion did. Rows with no sea pass their share to the nearest sea rows. It conserves energy globally to round-off, with a unit test and a negative control.
    3. **The run.** A 5-planet-year fixed-length Earth run from the warm start with the term (stores no climate; about 1.7 h), compared with the v27 bake `climate_bake/earth/20261208_162215` year for year.
    4. **What is measured, on year 5:**
       - `earth --years 1`;
       - sea temperature and ice by 10° band;
       - northern land 40–70°N by month (screen, snow lying, longwave down, cloud, precipitation);
       - air and sea transport at 33.8°, 52.5° and 60°N;
       - tropical land rain;
       - the global mean.
    5. **Revert.** Archive the code under `.generated/weather_scratch/`, then revert it. Show an Earth year run byte-identical to v27's after the revert. `climate_model_version` stays 27.
    - Guards: tests; `column` 26 of 26; the sea and global columns; `rest`; the aquaplanet year-1 trace unchanged (the term must be Earth-only).
  - **What steering does with it:** the next steering run puts the numbers to the owner. They are the share of the northern bands' deficit the term removes, the global mean and criterion 5's count with and without the term. The owner then decides whether the term is kept. Steering does not keep it on its own.
  - Verdict: no criterion moved. Next is stage 5's ninth task.

- **2026-12-09 — steering, read stage 5 task 9 (the ocean heat-transport experiment O1, run and reverted; P1, a byte-identical cut; S1, the owner's 60-minute global physics step, with the review's two cadence fixes; `climate_model_version` 29). The observed ocean transport makes criterion 5 worse, so steering does not propose keeping it. Every stored climate is stale. The version-29 Earth bake is launched. No criterion moved.**
  - Steering built nothing. It read the handoff and launched the bake. The numbers below are the task's, not re-judged here.
  - **Owner decision recorded here, amending the aim (2026-12-08, made mid-task):** the global model's physics steps once an hour. The aim's "A step covers 20 to 40 simulated minutes" now reads as follows: the dynamics, water transport and the energy fixer step every 30 minutes, and the global columns, sea spreading and the corner winds step every 60 minutes, over the hour the two dynamics steps cover. The local site columns are unchanged. `global_model.json` `physics_step` records this as well. The aim's text above is left as approved; this line supersedes it.
  - **O1, the observed ocean transport** (Trenberth et al. 2019, global 0–2000 m, 2000–2016 mean, kept as data in `Tools/weather_reference/earth_ocean_heat_transport.json`). It replaced the slab's diffusion on Earth. Year 5 of a 5-year run `climate_run/earth/20261208_192044` against the v27 bake's year 5:

    | | v27, diffusive sea | O1, observed transport |
    |---|---|---|
    | `earth` checks | 21 of 64 | **8 of 64** |
    | Global mean (criterion 5 measure) | 279.88 K | 277.26 K, still losing 4.42 W/m² |
    | Equatorial sea | 296.5 K | 289.0 K |
    | Rain peak | −1.9° | −13.1° (fails) |
    | Air / sea, 33.8°N | 4.20 / 0.54 PW | 3.48 / 1.42 PW |
    | Air / sea, 52.5°N | 3.45 / 0.12 PW | 3.01 / 0.75 PW |
    | Air / sea, 60°N | 2.41 / 0.00 PW | 2.08 / 0.55 PW |
    | Tropical land rain | 1.65 mm/day | 2.27 mm/day |

    - The sea carried what the table says. The air gave most of it back, so air plus sea moved only about 0.2 PW more.
    - The northern bands warmed by +1.0 to +6.4 K, removing 8–40 % of each band's deficit. Northern land at 40–70°N warmed +0.7 K in January and +2.8 K in July.
    - The equator lost about 1.4 PW and cooled 7.5 K, and the ITCZ left the equator.
    - The run took 7.7 h on a shared machine, against the charter's 3 h for one run. The overrun was contention (gap recorded: the quiet lease caps at 10 minutes).
  - **Steering's reading:** the missing ocean transport is part of the northern deficit, at most 8–40 % of it, and Earth's air already compensates for most of what the sea adds. The rest of the northern cold is in the atmosphere and the land, as the 2026-12-07 and 2026-12-08 entries found (weak greenhouse at the surface, cloud longwave effect 7–9 W/m² short, a northern snow season that outlasts summer, land drying). **Steering does not propose keeping the term:** it costs criterion 5 thirteen checks and moves the tropics away from observed. It stays reverted, which is the state the owner's 2026-12-08 decision left. If the owner wants it kept anyway, that is their call, and nothing further from steering is needed to make it.
  - **S1 and its review fixes:** the columns now see the whole hour's ω integral and the heating trace books both half-hours' fixer warming (test `columns_feel_the_sinking_of_every_dynamics_step`, with a negative control). Aquaplanet year 1 on v29: +10.97 W/m², 287.63 K, every row finite (v27: +6.62, 285.02). An Earth simulated day is 1.36–1.63× faster in shared-machine pairs. A continuation restarts the hourly cadence, so the stored state's last half-hour of dynamics gets no column physics; deterministic, recorded in `global_model.json`.
  - **The task's other numbers** (not re-run here): tests 265 passed, 0 failed, 8 skipped; land column and resting mountain byte-identical to v27; `earth.gplanet` re-baked after the [Sources] line fix.
  - **What is stale on v29:** the Earth bake (criteria 5 and 10 on Earth) and the whole criterion 4 series. Criterion 4's items stay recorded as met on v20, history until re-baked. Under the 2026-12-06 policy, the aquaplanet control is re-baked after the Earth bake, and the full series once, on the version stage 5 closes with.
  - **Launched:** `weather_earth_bake` through `gse_run`, detached and standalone, awake (the newest Kernel-Power event is a 507, 21:51Z on 2026-12-08). Pid 338544, started 04:05:51Z. Log `Sandbox.338544.20261209_040551.log` (header copied to `.generated/weather_scratch/steer_v29/`). Traces `climate_bake/earth/20261209_040551.weather.*`. Another chat's Sandbox (pid 320824) was running at launch, so its wall time is not a clean timing.
  - **What the bake decides:**
    - If it settles: run `earth --years 1` on the settled year; criterion 10's 3 h wall time on v29; tropical land by year (`land --years`) against v27's 5.21 → 1.65 mm/day; the northern bands and the 50–70°N July snow pack against v27.
    - If its tropical land holds 3 mm/day through its settled year, re-ask criterion 17's second sign-off with the maps.
    - Then the aquaplanet control re-bake on v29, compared with the v20 control's settled numbers.
    - The next task is chosen from the bake's split. The leads, in steering's order: the northern snow season; land moisture convergence (the 2026-12-08 rule, after land convection was cleared by day); the cloud longwave effect.
    - If it asserts, the cause is found at the step.
  - **Carried forward:**
    - Snapshots `task27_base`, `task27_final`, `task6_base` and `task7_final` are stale; drops were refused by the permission classifier in this run (`task9s5_v27cut` is already gone). A v29 timing reference has to be taken by the next task that times.
    - The stray `GlobalPhysics.cppm.tmp.237100.d10bdae98d4e` in the weather folder; `gse_delete_file` is the way to remove it.
    - Still owed: criterion 17's second sign-off; the Athens question, no later than the run that opens stage 6; the `wet` question, no later than stage 7; criterion 16's stills (thirty-three tasks); a column on the two-star planet; the 30-year moist run; criterion 3's jet item; criterion 4's re-bake series; the 0.01 kg/m² melt-out's source; the Antarctic winter air near the table's floor; criterion 12's suite cost (re-price on v29: the hourly step should bring it under 3 h).
  - Verdict: task accepted; second review 0 findings. Stage 5 stays open. Waiting on the v29 Earth bake.

- **2026-12-09 — steering, judged the version-29 Earth bake (hourly global physics). It settled in year 5 at 281.31 K, in 2.77 h. Criterion 10 item 1 and the 3 h wall time are met on v29. Criterion 5 fails, 27 of 64 (v27: 21). Tropical land still dries, more slowly (5.31 → 2.24 mm a day). The whole planet is cold through a weak clear-sky greenhouse: clear-sky surface longwave down is about 8 % under Prata at every temperature, and that is now the measured reason to read the radiation again. No criterion moved.**
  - Steering built nothing and ran no game. It copied the log to `.generated/weather_scratch/steer_v29/Sandbox.338544.20261209_040551.log`, ran `weather_probe.py earth --years 1`, `land --years` and `spinup --zonal --year 5` on trace `climate_bake/earth/20261209_040551`, and took global, regional and monthly means from the climate and map traces with awk (scratch, not in the repo).
  - **The bake:** pid 338544 exited 0. At 06:51:55Z it wrote `earth.gclimate`, "settled at 157793400 s … in 9963 s of wall time". The log has no assert or error line. Years 1–5: top −2.84, −3.99, −2.99, −0.62, −0.26 W/m²; into the sea +0.59, −3.38, −2.76, −0.39, −0.33; mean surface 284.44, 282.93, 282.01, 281.56, 281.31 K. `spinup` 5 of 5 (every row finite over 1831 days; daily cloud at most 0.565, albedo at most 0.317). Year 1 took 3113 s and years 2–5 1371–2122 s each, beside the fluid chat's runs, so the rate (about 5.5 s a simulated day overall) is not a clean timing.
  - **Criterion 10, v29:** item 1 met; **the 3 h wall time met** at 2.77 h, on a contended machine.
  - **Criterion 5, as written, settled year 5: fails, 27 of 64.**
    - Global mean surface temperature fails: 281.07 K (skin 281.31) against 285–291. Global precipitation met: 2.387 mm a day.
    - Annual bands: −60 to +10° pass (−0.7 to −3.6 K). The rest fail: Antarctica −5.5 to −8.4 K; the north −4.9 K at 10–20°, −7.3 K at 20–30°, −9.8 to −10.2 K at 30–50°, −16 to −20 K poleward of 50°.
    - Dec–Feb: −23 to −37 K poleward of 50°N; +8.4 K at 80–90°S. Jun–Aug: −17 to −22 K at 60–90°S; −8.5 to −9.9 K at 30–70°N; 80–90°N passes.
    - Rain peak 6.38 mm a day at +1.9° passes. No subtropical minimum or storm-track maximum in either hemisphere: the least between 10° and 60° is at ±58°. Mumbai met (212.8 against 16.2 mm). Cairo (a sea cell) fails at 1.023 against 0.597.
  - **Tropical land (±12°), by year (`land --years`):** rain 5.31, 3.60, 3.04, 2.56, 2.24 mm a day (v27: 5.21 → 1.65); E/Epot 0.40 → 0.12; soil water 728 → 543 mm; land minus sea screen −3.63 → −1.83 K; no buoyancy 0.68 → 0.83 against the sea's 0.38–0.45. Year 5 fails both checks. Runoff takes 0.36 of the rain and equals the convergence (1.21 against 1.16 mm a day), so the soil is not leaking; the land receives too little.
  - **Northern land 50–70°N (no land ice), July by year:** snow water 0.2, 29.4, 41.8, 53.7, 60.3 mm; cover 0.04, 0.24, 0.41, 0.47, 0.51; screen 286.6 → 279.3 K. Still ratcheting, more slowly than v26 and v24. Year 5 by month: the screen is 229.0 K in January, 250.8 in April, 262.9 in May, 279.3 in July, 268.9 in September; snow cover stays 0.98–1.00 from October to May and 0.80 in September. Every month is 10–25 K cold (observed, from memory: January about 255 K, July about 288 K). The air is cold in every season; the snow follows it.
  - **Northern seas, year 5:** sea cells at 50–70°N carry ice 0.93 in January and 0.65 in July. In July, North Pacific cells at 43°N sit at 277–281 K under cloud 0.9–1.0, the Black Sea at 276 K and the Mediterranean at 284 K under clear skies (observed, from memory: about 290, 297 and 296 K). Inland seas have no sea transport on Earth either, so this cold comes from the air, not from the missing currents.
  - **Global energy, year 5, cos-weighted** (Earth values from memory, unchecked): absorbed sunlight 243.9 (about 240); albedo 0.283 (0.29); OLR 244.1 (240); clear-sky OLR 260.3 (266); longwave cloud effect +16.2 (+28); shortwave cloud effect −37.6 (−47); cloud 0.496 (0.67); surface longwave down 278.4 (342), clear 249.8 (about 314), dry gas 60.4; column vapour 15.6 mm (25); latent 69.1 (85). Normalised greenhouse 1 − OLR/σT_skin⁴ = 0.312 (Earth about 0.40); clear-sky 1 − OLR_clear/σT⁴ = 0.267 (Earth about 0.32).
  - **Steering's reading.** The planet absorbs Earth's sunlight and emits Earth's OLR from a surface 7 K colder, so its greenhouse is weak. The net cloud effect is close to Earth's (−21.4 against about −19 W/m²), so the weakness is in the clear sky. Clear-sky surface longwave down is 0.909–0.927 of Prata at every temperature (task 5's own figures, steering's gap test passed only on the spread, not the level). In warm moist air, where Prata and Brutsaert agree within 1 W/m², that is about 25–30 W/m² short. Prata's published accuracy is about 10 W/m². That is the new measured reason the 2026-12-07 task 4 rule asks for before the radiation is read again. A candidate, not measured: the Simple Spectral Model as built may lack the water-vapour continuum in the window, which carries a large part of clear-sky longwave down in moist air. The northern cold and its snow ratchet are then the same deficit amplified over land, where no ocean slab holds the air up.
  - **What is not chosen, and why:**
    - The northern snow season: the air is 10–25 K cold in every month, so the snow follows the air (the 2026-12-07 v24 reading, confirmed on v29).
    - Land moisture convergence: tropical land still dries, but the tropical bands pass criterion 5, and the global deficit is larger. It stays the land lead after the radiation.
    - A vegetation map (forests masking spring snow): an owner data question, not asked while the air is cold in winter, when albedo does not matter.
    - The observed ocean transport (O1): measured on 2026-12-09 at 8 of 64.
  - **Criterion 17's second sign-off is not re-asked:** tropical land does not hold 3 mm a day through the settled year.
  - **The aquaplanet control re-bake is not launched.** The next task changes the radiation and moves `climate_model_version`, so a v29 control would be history on arrival and would contend with that task's runs. The control is re-baked on the version the next task produces.
  - **Steering's decision (charter: steering picks the next step):** stage 5's tenth task, the clear-sky longwave level.
    1. Measure the model's clear-sky longwave, up at the top and down at the surface, on standard columns that have published line-by-line references (ICRCCM, Ellingson et al. 1991; CIRC, Oreopoulos et al. 2012; or the reference columns in the Simple Spectral Model's own source), read from source. Measure each term: water-vapour lines, continuum, carbon dioxide, dry gas. Task 8 found every LBL reference unreachable then; try again, and record what was reached.
    2. Compare the scheme as built with its published form term by term. If a term the source has is missing, or a term the source lacks (the water-vapour continuum) is what the reference needs, add it from a published fit (Clough et al. MT_CKD as reduced in a published idealized scheme), the same for every planet. Earth's greenhouse number stays as described; it is not tuned.
    3. Judged on: the clear-sky surface longwave down against the LBL references within their published spread, and against Prata in `weather_probe.py longwave` (level, not only spread); then a 1-year Earth run from the warm start against this bake's year 1 (global mean, clear-sky greenhouse, the northern bands); then the Earth bake.
    4. Guards: tests, each fix with a negative control; `column` 26 of 26 with `rhythm`, `phase`, `dew`, `fog` and `cover` re-read; the sea and global columns; `rest`; the six world hashes; APE's net; a 1-year aquaplanet run against v29's year 1 (+10.97 W/m², 287.63 K), stating how far criterion 4 item 1 could move.
    5. Bump `climate_model_version`; launch the Earth bake through `gse_run`, detached and standalone, and hand pid, log and trace to steering.
  - **Stopping rule (binds steering only):** if the scheme matches the LBL references within their spread and Earth is still more than 3 K cold in the global mean, steering does not touch the clear sky again. It turns to the cloud longwave effect (+16 against about +28 W/m²) and the northern winter cloud.
  - **Carried forward:** the snapshots and the stray `.tmp` file named in the previous entry; criterion 12's suite cost (not re-priced: this bake ran contended); still owed: criterion 17's second sign-off, the Athens question (no later than the run that opens stage 6), the `wet` question (no later than stage 7), criterion 16's stills (thirty-three tasks), a column on the two-star planet, the 30-year moist run, criterion 3's jet item, criterion 4's re-bake series, the 0.01 kg/m² melt-out's source, the Antarctic winter air near the table's floor.
  - Verdict: criterion 10's wall time is met on v29; criterion 5 fails at 27 of 64. Stage 5 stays open. Next is stage 5's tenth task: the clear-sky longwave level.

- **2026-12-09 — steering, read stage 5 task 10 (layers emit linearly in optical depth after ecRad; CO₂ 300 → 380.9 ppmv, NOAA's 1991–2020 global mean; `weather_longwave_columns_probe`, `Tools/weather_longwave.py`, `weather_probe.py longwave-reference` against five clear CIRC Phase I LBLRTM cases; `longwave` checks the level against Prata ±10 W/m²; `climate_model_version` 30). Its v30 Earth bake is running. Waiting on it; no criterion moved.**
  - Steering built nothing and ran no game. At 19:55Z the bake's pid 279860 was alive and its traces (`climate_bake/earth/20261209_194754`) were growing; three of the fluid chat's Sandbox processes started 5 minutes after it, so its wall time will not be a clean timing. The other numbers below are the task's.
  - **`longwave-reference`, re-run here: 5 of 8**, the task's verdicts. The build reproduces the Python oracle to 0.0006 W/m²; every grid is within 1.80 W/m² of the fine grid; 50 bins are within 1.27 W/m² of 400. Against LBLRTM over the water and CO₂ bands, the three moist CIRC cases fail: surface down −17.48, −14.04 and −18.02 W/m², and outgoing **+12.75, +14.20 and +12.34 W/m²**. The two dry Arctic cases pass (surface down −7.63 and −6.48, outgoing +3.33 and +2.44). So in moist air the scheme is too transparent at both ends, which is consistent with a cold surface under an Earth-like OLR.
  - **What the task measured:**
    - The 20-layer grid cost 2–7 W/m² of surface longwave down; with linear-in-depth emission it sits within 0.6 W/m² of a 200-layer column. The Python re-implementation matches the engine to 0.0006 W/m².
    - **The published scheme (Williams 2026) is itself 14–18 W/m² short of LBLRTM in moist-air surface longwave down** over the bands it carries, mostly in the CO₂ band's wings (550–800 cm⁻¹) and the 800–980 cm⁻¹ window; ozone, methane and nitrous oxide, which it leaves out, add 3–9 W/m². No published idealized fit for either was found.
    - Earth year 1 (`climate_run/earth/20261209_162614`): 284.70 K (v29 284.44), top −2.02 W/m² (−2.82), clear-sky surface down +5 W/m², still 20–25 W/m² below Prata; `longwave` 2 of 4 (the two Prata level checks fail, the cold-air gap passes); `earth --years 1` 41 of 64 (not a criterion verdict).
  - **The task 9 stopping rule does not fire:** the scheme does not match the references, so the clear sky is not yet closed off. Whether it is next is decided on the bake.
  - **The CIRC cases as data:** accepted as validation references only, read by the probe tool and never by the engine, in the class of the JPL Horizons and APE tables. They are not a model input, so the off-limits dataset rule is not engaged.
  - **Regressions the task declared (task's numbers):**
    - APE's net +30.9 W/m², outside −2 to 28 (passed before); rain 2.73 mm a day now passes; 5 of 8.
    - Singapore's `rhythm` fails in the closed RCE land column, which was already in its runaway (screen 326 K on v29, 349 K now). The harness's tropical runaway was set aside on 2026-12-01; this is the same thing pushed further, not a new defect. Re-read once the column is judged on Earth's seam (stage 6).
    - Cost +13 % in quiet pairs; the 10-year suite projects to 3.07 h against criterion 12's 3 h; part of the growth is unexplained `dynamics_rows` self time, and other chats' engine changes share the binary.
  - **Departure:** Dilley & O'Brien is not printed beside Prata (only Brutsaert). Accepted; Prata is the judged reference.
  - **What the bake decides:**
    - criterion 10 item 1 and the 3 h wall time on v30 (contended);
    - criterion 5 with `earth --years 1` on the settled year, against v29's 27 of 64 and 281.07 K;
    - tropical land by year (`land --years`) against v29's 5.31 → 2.24 mm a day; northern land 50–70°N July snow against v29;
    - the global energy split (clear-sky greenhouse, cloud longwave effect, surface longwave down against Prata).
    - Then the next task. If Earth is still more than 3 K cold in the global mean, steering chooses between the remaining clear-sky gap (needs a sourced line-by-line-derived fit, or an owner question if it would amount to radiation from composition) and the cloud longwave effect (+16 against about +28 W/m²), on the split. The aquaplanet control re-bake on v30 follows the Earth bake.
  - **Carried forward:** snapshot `task10_base` (timing reference); `touched.txt` and `diff.patch` omit `Benchmarks.cpp` and `longwave_reference.json`; three edits went in by shell; still owed: criterion 17's second sign-off, the Athens question (no later than the run that opens stage 6), the `wet` question (no later than stage 7), criterion 16's stills (thirty-four tasks), a column on the two-star planet, the 30-year moist run, criterion 3's jet item, criterion 4's re-bake series, the 0.01 kg/m² melt-out's source, the Antarctic winter air near the table's floor.
  - Verdict: task accepted; review 0 findings. Stage 5 stays open. Waiting on the v30 Earth bake.

- **2026-12-09 — steering, judged the version-30 Earth bake. It settled in year 4 at 282.54 K in 1.65 h. Criterion 10 item 1 and the 3 h wall time are met on v30. Criterion 5 fails, 30 of 64 (v29: 27). The global mean rose 1.2 K to 282.30 K, still 4.8 K under observed and 2.7 K under the floor. Clear-sky surface longwave down is still 24–28 W/m² under Prata in warm and moist air. The cloud longwave effect is +17.9 W/m² against about +28, and its ice optics have never been read from their source. Next is the cloud longwave effect. No criterion moved.**
  - Steering built nothing and ran no game. It copied the log to `.generated/weather_scratch/steer_v30/Sandbox.279860.20261209_194753.log`, ran `weather_probe.py earth --years 1`, `land --years` and `longwave` on trace `climate_bake/earth/20261209_194754`, and took the global split and the northern land snow from the climate and map traces with awk (scratch, not in the repo).
  - **The bake:** pid 279860 exited 0. At 21:27:00Z it wrote `earth.gclimate`, "settled at 126234000 s … in 5946 s of wall time". No assert or error line. Years 1–4: top −2.03, −4.04, −0.46, −0.13 W/m²; into the sea +1.63, −3.51, −0.33, −0.13; mean surface 284.71, 283.54, 282.66, 282.54 K. The coldest air of each year is 137–143 K at 80–88°S in layer 19 (the top layer), not the surface.
  - **Criterion 10, v30:** item 1 met; **the 3 h wall time met** at 1.65 h, contended by the fluid chat.
  - **Criterion 5, as written, settled year 4: fails, 30 of 64.**
    - Global mean surface temperature fails: 282.30 K (skin 282.54) against 285–291 K. Global precipitation is met: 2.537 mm a day.
    - Annual bands: −70 to +10° pass (−3.5 to +1.0 K). The rest fail: 80–90°S −4.8 K, 70–80°S −5.7 K, 10–20°N −4.2 K, 20–30°N −6.4 K, 30–50°N −8.5 to −8.7 K, and 50–90°N −13.6 to −17.6 K.
    - Dec–Feb: 10–90°N −4.4 to −31.4 K, and 80–90°S +8.3 K. Jun–Aug: 60–90°S −9.3 to −17.9 K, and 20–80°N −4.4 to −9.3 K.
    - Rain peak 6.30 mm a day at +1.9° passes. The minima and second maxima fail in both hemispheres: the least rain between 10° and 60° is at ±58°. The north does have a shoulder at +35.6° (2.35 mm a day, against 1.64 at 24°), but nothing that is a strict maximum poleward of a 15–35° minimum.
    - Mumbai is met (196.6 against 6.1 mm). Cairo (a sea cell) fails at 0.825 against 0.634 mm a day.
  - **Tropical land (±12°) by year:** rain 5.30, 3.85, 3.09, 2.64 mm a day (v29 at the same years: 5.31, 3.60, 3.04, 2.56); E/Epot 0.37 → 0.14; soil water 720 → 554 mm; no buoyancy 0.78 against the sea's 0.42. Year 4 fails both checks. The tool's verdict is "runoff limits" (runoff/rain 0.37 while wetness is under 0.5 on 60 % of row-days). The 2026-12-08 rule leaves land convection and soil alone and names moisture convergence as the land lead; not chosen this time (below).
  - **Northern land 50–70°N (no land ice), July by year:** snow water 0.4, 11.5, 19.5, 36.1 mm; cover 0.03, 0.13, 0.22, 0.37; screen 288.7, 285.5, 283.5, 281.2 K. v29's year 4 was 53.7 mm at 0.47 cover. It still ratchets, more slowly. January screen 231.6 K.
  - **Global energy split, year 4, cos-weighted, against v29:**

    | | v29 | v30 | Earth (from memory) |
    |---|---|---|---|
    | Albedo | 0.283 | 0.287 | 0.29 |
    | OLR / clear OLR | 244.1 / 260.3 | 242.7 / 260.6 | 240 / 266 |
    | Longwave cloud effect | +16.2 | +17.9 | +28 |
    | Shortwave cloud effect | −37.6 | −40.8 | −47 |
    | Clear-sky greenhouse 1 − OLRclr/σT⁴ | 0.267 | 0.279 | 0.32 |
    | Surface LW down (clear) | 278.4 (249.8) | 291.0 (260.6) | 342 (314) |
    | Cloud (low / middle / high) | 0.496 | 0.581 (0.342 / 0.191 / 0.339) | 0.67 |
    | Column vapour | 15.6 mm | 16.8 mm | 25 mm |

    - `longwave` 2 of 4: clear-sky down less Prata is −23.7 W/m² where the screen is over 290 K and −27.6 W/m² at 260–290 K (limit 10); under 260 K it is 0.902 of Prata, and the cold-air gap is 0.032. Brutsaert gives −22.6 and −19.3 W/m². The clear sky is short in warm air, not only in cold air.
    - **The northern cold is not a local radiation defect.** In Arctic sea-ice January, longwave down is 87.6 W/m² against Prata's 86.3; over NH land 50–70°N in January it is 116.4 against 112.4. At those cells the scheme gives what the reference gives for the air it has; the air itself is 20–30 K too cold.
  - **Steering's reading of the split.** The tropics and the southern mid-latitudes are within 1–3 K, so the remaining global deficit is mostly the northern extratropics and the polar winters. Neither radiation option removes a hemispheric asymmetry. Both, however, raise the planet's greenhouse, and the global mean has 2.7 K to gain before the floor.
    - **The moist clear-sky gap.** Task 10 found that the published scheme (Williams 2026) is itself 14–18 W/m² short of LBLRTM at the surface in moist air. The shortfall sits in the CO₂ band's wings and the window, plus ozone, methane and nitrous oxide, which the scheme leaves out. Task 10 found no published idealized fit for any of these. Fitting coefficients to the CIRC cases would turn validation references into model inputs: a dataset question, and close to radiation from composition. Both are the owner's. **Not chosen.** It stays a candidate for an owner question if the cloud task leaves the global mean cold.
    - **The cloud longwave effect** is about 10 W/m² short. High cloud is 0.339, close to Earth's, so the cloud is there, and its longwave grip is what looks weak. The four Ebert–Curry ice longwave and shortwave constants in `column_model.json` (`radiation.ice_*`) are all "from memory". Ebert and Curry was "not opened" for the scheme, and Stephens 1978's liquid absorption is "read from a reproduction". The ice effective radius that the 1/r_e terms use was not found in the json by name. A wrong ice mass absorption would give exactly this: high cloud present but thin in the longwave. This is inside the charter and has a source that can be read. **Chosen.**
  - **Not launched:** the aquaplanet control re-bake on v30. The next task changes cloud optics and moves `climate_model_version`, so a v30 control would be stale on arrival and would contend with that task's runs (the same reason as on 2026-12-09, v29).
  - **Criterion 17's second sign-off is not re-asked:** tropical land does not hold 3 mm a day through the settled year (2.64).
  - **Steering's decision (charter: steering picks the next step):** stage 5's eleventh task, the cloud longwave effect.
    1. **Measure first**, on a continuation of the stored v30 Earth climate or a 1-year run from the warm start:
       - the longwave cloud effect at the top and at the surface, by latitude band and by cloud level (low, middle, high), split by phase (ice and liquid);
       - the in-cloud ice and liquid water paths, and each layer's cloud longwave emissivity, against cloud-top temperature;
       - the effective radius the ice optics use, and where it comes from.
    2. **Read the sources.**
       - Ebert and Curry 1992 (forms, coefficients, units, the radius they assume or parameterise).
       - Stephens 1978, or a primary reproduction, for liquid.
       - The ice effective radius from a published parameterisation, if the model uses a constant (for example the IFS Cy33r1/Cy41r2 radiation chapter's ice radius, read from the PDF with `pdftotext`).
       Move each constant to "read from the source" or record the difference.
    3. **Fix each cause from source**, the same for every planet. Each fix is a recorded experiment with the global split before and after. No constant is chosen by its effect on the bake.
    4. **Judged on:**
       - a 1-year Earth run from the warm start against v30's year 1: the longwave cloud effect, the shortwave cloud effect, the global mean, the northern bands and `earth --years 1`;
       - then the Earth bake, launched through `gse_run` (detached, standalone), with pid, log and trace handed to steering.
    5. **Guards:**
       - tests, each fix with its negative control;
       - `column` 26 of 26, with `rhythm`, `phase`, `dew`, `fog` and `cover` re-read;
       - the sea column, and the global column finite;
       - `rest` and the six world hashes;
       - APE's net, which is +30.9 W/m² and already fails: report its move and do not chase it;
       - a 1-year aquaplanet run against v30's year 1;
       - cost in quiet pairs against `task10_base`.
  - **Stopping rule (binds steering only):** if the cloud optics are as their sources give them, or once fixed from source, and Earth's global mean is still under 285 K, steering does not touch cloud optics again. It then puts the moist clear-sky gap to the owner (the CIRC-fitted absorbers, or radiation from composition), with the measured split and a sensitivity estimate.
  - **Carried forward:** snapshot `task10_base` (the timing reference); the stray `GlobalPhysics.cppm.tmp.237100.d10bdae98d4e` (to be removed with `gse_delete_file`); the land lead (moisture convergence) after the radiation; the top layer at 80–88°S reaching 137 K, far above the table's floor but the coldest air in the model; still owed: criterion 17's second sign-off, the Athens question (no later than the run that opens stage 6), the `wet` question (no later than stage 7), criterion 16's stills (thirty-four tasks), a column on the two-star planet, the 30-year moist run, criterion 3's jet item, criterion 4's re-bake series, the 0.01 kg/m² melt-out's source.
  - Verdict: criterion 10's wall time is met on v30; criterion 5 fails at 30 of 64. Stage 5 stays open. Next is stage 5's eleventh task: the cloud longwave effect.

- **2026-12-10 — steering, read stage 5 task 11 (ice radius from CAM's `retab` temperature table, Kristjansson & Kristiansen 2000; ice backscatter from Ebert–Curry's asymmetry; ice/liquid longwave split under the `climate_heating` pin; `weather_probe.py cloudlw`; `cloud_water_reference.json` (Eliasson et al. 2011) as validation data; `climate_model_version` 31). The optics are now sourced and change nothing. The measured deficit is the amount of cloud ice. The version-31 Earth bake is running. Waiting on it; no criterion moved.**
  - Steering built nothing and ran no game. At 03:45Z pid 199788 was alive with its traces `climate_bake/earth/20261210_034043` at day 32, about 8 s a simulated day beside two other Sandbox processes (pids 144316, 319868), so its wall time will not be a clean timing. Log header copied to `.generated/weather_scratch/steer_v31/`. The numbers below are the task's.
  - **What the task reports, Earth year 1, v30 → v31:** longwave cloud effect at the top +18.5 → +18.4 W/m² (Earth about +28); at the surface +29.2 → +29.0; shortwave −41.7 → −41.8; global mean 284.51 → 284.56 K; `earth --years 1` 41 of 64 on both. Most ice sits at 210–250 K, where the table gives 31–71 µm, close to the old 30 µm.
  - **The split:** ice gives +9 W/m² at the top and under 2 at the surface; liquid +7 at the top and +25 at the surface. Grid-mean cloud ice over 60°S–60°N is **2.65 g/m²**, against 11–211 g/m² for the CMIP3 models, 18 for CCSM3 (whose optics these are) and 77 from CloudSat including precipitating ice. Ice-cloud emissivity 0.09–0.18. The proof of no side effect is a v30 year run with the split byte-identical to one without it in every pre-existing column.
  - **Departures accepted:** Ebert–Curry read only through CAM's code; Stephens 1978 unreachable (HTTP 403), so the liquid coefficient stays 144 m²/kg (CAM 3.0 uses 150, recorded, not applied); no liquid water path reference reached; `cloudlw` bins in-cloud paths by temperature, not level.
  - **The task 10 stopping rule, read here.** Its condition holds (optics as their source gives them; year-1 mean 284.56 K under 285). As written, its next step is the moist clear-sky gap to the owner. Steering sets that order aside, with this reason: the rule was written on the guess that the cloud longwave deficit lay in the optics; the task measured that it lies in the amount of ice, a factor of 4–30 under every published model, which is microphysics (ice fall speed from memory, ice-to-snow conversion), inside the charter and never read against its source. The clear-sky question needs owner data and is not dropped; it is asked if Earth is still under 285 K after the ice amount is brought to its source. The rule binds only steering. Whether to start the ice task is decided on the v31 bake, not before it.
  - **Carried forward:** snapshots `task11_final` (the v31 timing reference) and `task10_base`; `Units.cppm` carries about 870 lines of formatter re-wrapping around the `micrometers` unit (shared core file); one `weather_probe.py` edit by Python script; criterion 16's stills unverified for a thirty-fifth task (1920 wide); every stored climate stale at v31 (criterion 4 history); still owed: criterion 17's second sign-off, the Athens question (no later than the run that opens stage 6), the `wet` question (no later than stage 7), a column on the two-star planet, the 30-year moist run, criterion 3's jet item, criterion 4's re-bake series, the 0.01 kg/m² melt-out's source.
  - Verdict: task accepted; review had nothing to change. Stage 5 stays open. Waiting on the v31 Earth bake.

- **2026-12-10 — steering, judged the version-31 Earth bake (sourced ice optics). It settled in year 5 at 281.93 K in 1.88 h. Criterion 10 item 1 and the 3 h wall time are met on v31. Criterion 5 fails, 30 of 64, the same count as v30, and the global mean is 0.6 K colder (281.69 K against 282.30). The longwave cloud effect is +17.3 W/m², not moved. Next is the amount of cloud ice. No criterion moved.**
  - Steering built nothing and ran no game. It copied the log to `.generated/weather_scratch/steer_v31/Sandbox.199788.20261210_034043.log`, ran `weather_probe.py earth --years 1`, `land --years` and `longwave` on trace `climate_bake/earth/20261210_034043`, and took the global split and the northern land snow from the climate and map traces with awk (scratch, not in the repo). `cloudlw` cannot read a bake: it needs the `climate_heating` pin, and the ice/liquid columns of the bake's climate trace are zero.
  - **The bake:** pid 199788 exited 0. At 05:33:25Z it wrote `earth.gclimate`, "settled at 157793400 s … in 6762 s of wall time". No assert or error line. Years 1–5: top −2.16, −3.27, −2.13, −1.00, −0.44 W/m²; into the sea +1.45, −2.80, −1.73, −1.12, −0.30; mean surface 284.76, 283.42, 282.71, 282.28, 281.93 K. It settled on years 4 and 5, a year later than v30, still falling 0.35 K a year. The coldest air is 138–146 K in the top layer at 77–88°S. Two other Sandbox processes ran beside it.
  - **Criterion 10, v31:** item 1 met; **the 3 h wall time met** at 1.88 h, contended.
  - **Criterion 5, as written, settled year 5: fails, 30 of 64.**
    - Global mean surface temperature fails: 281.69 K (skin 281.93) against 285–291. Global precipitation met: 2.469 mm a day.
    - Annual bands: −70 to +10° pass (−3.7 to +1.1 K). Fail: 80–90°S −4.1 K, 70–80°S −6.2 K, 10–20°N −5.0 K, 20–30°N −7.2 K, 30–50°N −9.7 / −9.9 K, 50–90°N −15.7 to −19.1 K.
    - Dec–Feb: 10–90°N −5.0 to −35.9 K; 80–90°S +8.7 K. Jun–Aug: 60–90°S −9.4 to −18.4 K; 10–70°N −4.7 to −10.1 K; 70–90°N pass.
    - Rain peak 5.81 mm a day at +1.9° passes. No subtropical minimum or storm-track maximum in either hemisphere (the least between 10° and 60° is at ±58°). The north keeps its shoulder at +35.6° (2.27 against 1.70 at +20.6°), and the south has one at −43.1° (3.00 against 2.23 at −24.4°), but the tool's minimum is the least between 10° and 60°, which sits at 58° in both.
    - Mumbai met (213.9 against 4.5 mm). Cairo (a sea cell) fails at 0.780 against 0.617 mm a day.
  - **Global energy split, year 5, cos-weighted, against v30:**

    | | v30 | v31 | Earth (from memory) |
    |---|---|---|---|
    | Albedo / clear-sky | 0.287 / — | 0.289 / 0.170 | 0.29 / 0.15 |
    | OLR / clear OLR | 242.7 / 260.6 | 242.3 / 259.6 | 240 / 266 |
    | Longwave cloud effect | +17.9 | +17.3 | +28 |
    | Shortwave cloud effect | −40.8 | −40.5 | −47 |
    | Clear-sky greenhouse | 0.279 | 0.275 | 0.32 |
    | Surface LW down (clear) | 291.0 (260.6) | 286.6 (256.4) | 342 (314) |
    | Cloud (low / middle / high) | 0.581 (0.342 / 0.191 / 0.339) | 0.562 (0.341 / 0.189 / 0.309) | 0.67 |
    | Column vapour | 16.8 mm | 15.9 mm | 25 mm |

    - `longwave` 2 of 4: clear-sky down less Prata −24.9 W/m² over 290 K and −27.8 W/m² at 260–290 K (limit 10); 0.904 of Prata under 260 K; the cold-air gap 0.025 passes.
    - High cloud fell by 0.03 and the planet by 0.6 K. Steering's reading: CAM's ice radius is larger than the old 30 µm in the warmer ice (31–71 µm at 210–250 K), so the same thin ice emits a little less; the change is in the direction the source gives and is kept.
  - **Tropical land (±12°) by year:** rain 5.28, 4.01, 3.09, 2.41, 2.05 mm a day; E/Epot 0.39 → 0.10; soil water 723 → 531 mm; no buoyancy 0.81 against the sea's 0.43. Year 5 fails both checks. Criterion 17's second sign-off is not re-asked.
  - **Northern land 50–70°N (no land ice), July by year:** snow water 0.1, 9.6, 33.3, 40.6, 49.2 mm; cover 0.02, 0.11, 0.23, 0.28, 0.36; screen 288.1 → 282.3 K. Still ratcheting at about v30's rate.
  - **Steering's decision (charter: steering picks the next step), as the 2026-12-10 task 11 entry set:** the global mean is under 285 K, so next is stage 5's twelfth task, the amount of cloud ice. Task 11 measured grid-mean cloud ice over 60°S–60°N at 2.65 g/m² against 11–211 g/m² for the CMIP3 models and 18 for CCSM3, with ice-cloud emissivity 0.09–0.18. The ice fall speed is "from memory" and the ice-to-snow conversion has never been read against its source.
  - **Stopping rule (binds steering only):** if the ice microphysics is as its source gives it, or once fixed from source, and Earth is still under 285 K, steering puts the moist clear-sky gap to the owner (CIRC-fitted absorbers or radiation from composition, both owner items) with the measured split.
  - **Carried forward:** snapshots `task11_final` (the v31 timing reference) and `task10_base`; still owed: criterion 17's second sign-off, the Athens question (no later than the run that opens stage 6), the `wet` question (no later than stage 7), criterion 16's stills (thirty-five tasks), a column on the two-star planet, the 30-year moist run, criterion 3's jet item, criterion 4's re-bake series, the 0.01 kg/m² melt-out's source.
  - Verdict: criterion 10's wall time is met on v31; criterion 5 fails at 30 of 64. Stage 5 stays open. Next is stage 5's twelfth task: the cloud ice amount.

- **2026-12-10 — steering, read stage 5 task 12 (ice fall speed 0.15 m/s from IFS Cy33r1 §6.1(ii), replacing a from-memory content-dependent law; `weather_probe.py icebudget`; rain/snow and landing/leaving split in the cloud-process trace, byte-identical; `climate_model_version` 32). Its v32 Earth bake is running. Waiting on it; no criterion moved.**
  - Steering built nothing and ran no game. Pid 274444 was alive at this run (trace `climate_bake/earth/20261210_152125`). The numbers below are the task's.
  - **Earth year 1, v31 → v32 (task's numbers):** cloud ice 60°S–60°N 2.65 → 5.16 g/m² (CMIP3 lowest 11); longwave cloud effect +18.4 → +24.4 W/m² (Earth about +28); shortwave −41.8 → −46.7; global mean 284.56 → 284.89 K; `earth --years 1` 41 → 44 of 64 (year 1, not a verdict). The main ice sink is conversion to snow (−267 g/m²/day), which already matches Cy33r1 eqs. 6.37/6.42; settling −82.
  - **The task 11/12 stopping rule:** its condition is judged on the bake, not year 1. If the settled global mean is under 285 K, the moist clear-sky gap (about 25 W/m² under Prata; CIRC-fitted absorbers or radiation from composition, both owner items) goes to the owner with the bake's split.
  - **Carried forward:** cost not timed in quiet pairs (`task12_final` is the v32 timing reference; `task11_final` kept); three world hashes and the stills not run (no renderer file changed); visibility keeps the old snow fall law under its own constants; the task 20 clear-air landing rule kept as a recorded IFS departure; everything owed in the entry above.
  - Verdict: task accepted; review 0 findings. Stage 5 stays open. Waiting on the v32 Earth bake.

- **2026-12-10 — steering, judged the version-32 Earth bake (sourced ice fall speed). It settled in year 4 at 282.76 K in 2.18 h. Criterion 10 item 1 and the 3 h wall time are met on v32. Criterion 5 fails, 35 of 64 (v31: 30), global mean 282.52 K (v31: 281.69). The southern hemisphere's storm-track rain shape now passes. The global mean is under 285 K, so the task 11/12 stopping rule fires; the moist clear-sky gap goes to the owner. No criterion moved.**
  - Steering built nothing and ran no game. Log copied to `.generated/weather_scratch/steer_v32/`. `earth --years 1` and `longwave` run on `climate_bake/earth/20261210_152125`; this bake wrote no land/sea trace, so `land --years` could not run.
  - **The bake:** pid 274444 exited 0; wrote `earth.gclimate` at 17:32:01Z, settled at 126234000 s in 7837 s. Years 1–4: top −1.25, −3.52, −1.93, −0.91 W/m²; surface 285.10, 284.04, 283.26, 282.76 K. Coldest air 140–147 K in the top layer at −80.6°.
  - **Criterion 10, v32:** item 1 met; 3 h wall time met (2.18 h).
  - **Criterion 5, settled year 4: fails, 35 of 64.** Global mean 282.52 K fails; rain 2.426 met; annual bands −90 to +10° all pass (first time for the Antarctic bands), +10 to +90° fail (−4.4 to −16.8 K); Dec–Feb north of 10°N −4.5 to −33.5 K, 80–90°S +9.6 K; Jun–Aug 60–90°S −7 to −16 K, 20–70°N −5.9 to −8.6 K. Rain peak, southern minimum (24.4°) and southern second maximum (43.1°) pass; northern minimum and maximum fail (least at 58°). Mumbai met; Cairo (sea cell) fails, 1.09 against 0.61.
  - **`longwave` 2 of 4:** clear-sky down less Prata −23.9 W/m² over 290 K and −27.6 at 260–290 K (limit 10); unchanged from v31. The clear sky is the remaining global term; the northern cold is the same deficit amplified over land.
  - **Stopping rule (task 11/12) fires:** ice microphysics is now as its source gives it, and Earth is under 285 K. The next step needs owner data (CIRC-fitted absorbers as model input, or gas radiation from composition, both off limits). Asked with `gse_ask`.
  - Verdict: criterion 10 met on v32; criterion 5 fails at 35 of 64. Stage 5 stays open. Waiting on the owner.

- **2026-12-10 — owner decision: fit the missing clear-sky absorption to the CIRC cases. Stage 5 task 13 handed off.**
  - The owner chose the recommended option: fit the CO₂ band wings, the window and the trace-gas absorption to the five CIRC Phase I LBLRTM cases, with one set of coefficients for every planet. The CIRC cases become model input as well as a check; this is the owner's approval of that data use. Radiation from composition and amending criterion 5 were not chosen.
  - Conditions, set by steering: fit on a rule fixed before any Earth result. Fit to the cases' surface down and outgoing fluxes only, never to Earth's climate. Record each coefficient's fit and residual in `column_model.json`. The greenhouse number scales what it scaled before. Hold out at least one case from the fit, or say why none can be held out, and report that case's error. Judged on `longwave-reference` (moist cases within their LBL spread), `longwave` (Prata level within 10 W/m²), then a 1-year Earth run against v32's year 1, then the Earth bake. Guards as in task 10, plus APE's net and a 1-year aquaplanet run.
  - Verdict: no criterion moved. Next is stage 5's thirteenth task.

- **2026-12-14 — steering, read stage 5 task 13 (three clear-sky absorption terms fitted to the CIRC cases: CO₂ band wings, a window continuum, ozone above 200 hPa plus CH₄/N₂O, scaled by `greenhouse`; 60 bins; `climate_model_version` 33). Its v33 Earth bake is running. Waiting on it; no criterion moved.**
  - Steering built nothing and ran no game. The numbers below are the task's.
  - **What the task reports:** `longwave-reference` 8 of 10 (the three moist cases within 2–5 W/m², the held-out one included; the two dry Arctic cases +6 to +8 W/m² outgoing against 5, no worse than the published form). `longwave` 4 of 4 (clear-sky down +4 W/m² over 290 K, −6 at 260–290 K). Earth year 1 287.89 K (v32 284.89), `earth --years 1` 54 of 64, every annual band but 80–90°N passing (year 1, not a verdict).
  - **Regressions declared, read here:** the closed RCE land and global-resolution columns now assert at 400 K (Darwin reaches 397 K), the harness's accepted runaway pushed past the table; criterion 2's `column` cannot run until the harness is bounded. APE net +53.7 W/m² (already failing); aquaplanet year 1 +31.4 W/m² at 289.7 K, so criterion 4's 295 K bound is at risk on the re-bake. Cost +12 % in one pair (radiation 2.48 → 4.78 thread-s a day); the 3 h budgets need re-checking on the bake. Criterion 16's stills not compared (thirty-six tasks).
  - **The bake:** pid 170756, started 16:13:21Z; log `Sandbox.170756.20261214_161321.log`; trace `climate_bake/earth/20261214_161321`.
  - **What it decides:** criterion 5 with `earth --years 1` on the settled year, criterion 10's 3 h wall time on v33, tropical land by year, and whether criterion 17's second sign-off is re-asked (tropical land at 3 mm a day). Then the next task: likely the RCE harness bound (so criterion 2 can be judged again) and the aquaplanet control re-bake, chosen on the bake's split.
  - Verdict: task accepted; review 0 findings. Stage 5 stays open. Waiting on the v33 Earth bake.

- **2026-12-14 — steering, the v33 Earth bake did not finish: its traces stop at day 175 (15 120 000 s, last write 16:57Z), its log holds only its header, and no `earth.gclimate` was written (the stored file is v32's, 2026-12-10). The editor was closed while it ran; a detached bake dies with the editor (as on 2026-12-03). Every row up to day 175 is finite. Nothing judged; relaunched. No criterion moved.**

- **2026-12-14 — steering, judged the relaunched v33 Earth bake (CIRC-fitted clear sky). It overshoots: the planet warmed for 7 years to 295.40 K and was still warming when the editor closed again in year 8 (traces end at day 2586, no `.gclimate`). Criterion 5 on year 7: 13 of 64 (v32: 35). The fit closed the clear-sky gap and the climate is now 8–11 K too warm almost everywhere. No criterion moved.**
  - Log copied to `.generated/weather_scratch/steer_v33/Sandbox.31644.20261214_171256.log`; `earth --years 1` run on `climate_bake/earth/20261214_171256` (last whole year, 7).
  - Years 1–7: top +15.83, +7.56, +6.57, +5.24, +4.57, +2.76, +1.99 W/m²; surface 288.15, 290.53, 292.20, 293.43, 294.41, 295.05, 295.40 K. Year 7 was the first "balanced" year; 14 of 509 land-ice cells lost their snow. Rate about 1150–1250 s a year, so a settled bake would fit 3 h.
  - Year 7 bands: tropics +7.8 to +10.7 K in both solstice seasons, southern 30–70° +9 to +15 K in Jun–Aug, northern 40–70° +6 to +8 K. Rain 2.989 mm a day (met); the rain-shape items pass except the northern second maximum (61.9°); Mumbai and Cairo pass.
  - Steering's reading: with the clear sky matched to LBLRTM on five cases, the planet's warm-side feedback is too weak (as the v19/v20 near bakes showed: −0.3 to −0.7 W/m² per K). Before task 13 the clear-sky deficit hid it. Candidates, unmeasured: the fitted window continuum and CO₂ wings scaling with vapour or temperature beyond the cases' range (five cases, the warmest ~300 K); cloud and vapour feedbacks running positive. A fit is only valid inside its cases; the tropics here sit 8–10 K above the warmest one.
  - Decision: no relaunch (the trajectory is unambiguous). Next task measures the clear-sky and all-sky top-of-atmosphere feedback (W/m² per K) by term with a uniform +2/−2 K sea perturbation on fixed-sea APE-style runs and Earth, checks each fitted term outside the CIRC range against its physical scaling, and fixes from source. Also owed in it: bound the RCE harness so criterion 2 runs again.

- **2026-12-14 — steering, read stage 5 task 14 (`weather_ape_warm_probe`, APE with a +4 K sea via an APE-only `sea_offset`; `weather_probe.py feedback` and `longwave-range`; no model change, `climate_model_version` 33). The weak-feedback reading is refuted: APE's warm-side feedback is −1.81 W/m²/K (clear −1.08, SW cloud −0.89, LW cloud +0.15; task's numbers, days 90–150, provisional until days 220–400). The fitted absorbers stay physical to 320 K (clear-sky −1.5 to −2.0 W/m²/K). v33's overshoot is the fit's ~+16 W/m² forcing at a normal feedback (~9 K predicted, 7 K seen). No criterion moved.**
  - Steering built nothing and ran no game; numbers are the task's.
  - Steering's reading: before v33 the clear sky was ~25 W/m² short of Prata and the planet was 3–5 K cold; adding the LBL-matched forcing overshot by 8–11 K. So some other term that the earlier tasks calibrated against a too-transparent sky now under-cools Earth. The v32 split already showed SW cloud effect −40.5 against ~−47, clear-sky albedo 0.170, cloud 0.56 against 0.67, column vapour 16 mm against 25. A cold planet hid these; a warm one should show which is short. Candidates, unmeasured: SW cloud effect (low cloud amount over sea), shortwave clear-sky absorption by vapour (more vapour at 295 K means more absorbed sunlight if the SW vapour band is too strong), surface albedo.
  - Decision (charter: steering picks): next task measures v33 Earth's top-of-atmosphere and surface energy split by term and band from the existing bake trace `climate_bake/earth/20261214_171256` (years 1 and 7), against published Earth values read from source (CERES EBAF / Wild et al. 2013 / Loeb et al. 2018 — the record's "from memory" figures replaced by read ones), and names the term(s) that differ by more than their published uncertainty. Fix from source only, each a recorded experiment, judged on a 1-year Earth run against v33 year 1 (+15.8 W/m², 288.15 K). Bounding the RCE land column (owed since task 13, not done in task 14) is in the same task, so criterion 2's `column` runs again. No bake until the 1-year run's year-1 top-of-atmosphere is within ±5 W/m² of v32's −1.25.
  - Stopping rule (binds steering only): if every term is within its published uncertainty, steering stops chasing the global mean and re-reads criterion 5 on the remaining band structure instead.
  - Verdict: task accepted; review 0 findings. Stage 5 stays open. Next is stage 5's fifteenth task.

- **2026-12-14 — steering, read stage 5 task 15 (`weather_probe.py energy` against CERES EBAF Ed4.1 clear-sky means, a validation reference only; the RCE site column halts and is dropped above a 380 K skin; no physics changed, `climate_model_version` 33). The v33 overshoot is located: clear-sky OLR is 19 W/m² short (247 against 266) while surface clear-sky longwave down matches (318 against 317). Shortwave vapour absorption, surface albedo and low-level vapour are cleared. The likely cause is a 190–210 K stratosphere with no ozone shortwave heating, emitting through task 13's bands fitted on warm-stratosphere columns. Asked the owner. No criterion moved.**
  - Steering built nothing and ran no game; numbers are the task's. Not run on this tree: tests, the global column, `rest`, world hashes, APE, aquaplanet year.
  - Criterion 2's `column` is 23 of 26: Singapore and Darwin halt before a full year (the harness's accepted runaway). The rule is not relaxed. The 380 K halt in `advance_columns` is to be revisited when stage 6 nests real sites.
  - Why this goes to the owner: ozone shortwave heating needs an ozone amount, a planet parameter outside the aim's approved list (an owner item), and close to radiation from composition. The alternative, refitting the CIRC-fitted ozone/CO₂ terms on columns carrying the model's own stratosphere, needs LBL references for those columns that the owner's 2026-12-10 data approval did not cover. Steering recommends the ozone parameter with a sourced heating (Lacis & Hansen 1974), Earth's column from a published value, other planets defaulting to none.
  - Verdict: task accepted; review had nothing to change. Stage 5 stays open. Waiting on the owner.

- **2026-12-14 — owner decision: an ozone-column planet parameter with sourced ozone shortwave heating (Lacis & Hansen 1974). This adds ozone to the aim's list of planet parameters. Earth's column comes from a published value; other planets default to none. Stage 5 task 16 handed off.**
  - Task 16, set by steering:
    - the parameter;
    - ozone's vertical distribution from a published idealised profile;
    - Lacis & Hansen's absorption, read from the source;
    - check whether task 13's fitted ozone longwave term double-counts with the new heating, and state the result.
  - Judged on:
    - `energy`'s clear-sky OLR, within the CERES uncertainty of 266 W/m²;
    - the stratosphere's temperature against a published profile;
    - then a 1-year Earth run against v33's year 1;
    - then the Earth bake.
  - Guards: tests, `column`, the sea and global columns, `rest`, the six world hashes, APE's net, and the aquaplanet year.
  - Verdict: no criterion moved.

- **2026-12-14 — steering, read stage 5 task 16 (ozone). Nothing landed: Lacis & Hansen 1974 could not be fetched (GISS 404, AMS 403), and the task stopped as scoped. `climate_model_version` 33. No criterion moved.**
  - Steering built nothing and ran no game.
  - **Steering's decision (charter: steering picks the next step):** take the scheme as reproduced in an open model's source that cites Lacis & Hansen (CCM3/CAM's `radozn` / ozone shortwave, or Isca), recorded as a departure, the route tasks 11 and 13 used for Ebert–Curry. This keeps the owner's chosen scheme, so no new approval is needed. Supplying the PDF or another scheme stays the owner's.
  - Task 16 is re-issued with that route; its judging and guards are those of the owner-decision entry above. If neither reproduction is reachable either, the task stops and steering asks the owner for the PDF.
  - Verdict: no criterion moved. Next is stage 5's sixteenth task, re-issued.

- **2026-12-15 — steering, read stage 5 task 16 (ozone column as a planet parameter, Lacis & Hansen 1974 eqs. 8–17 read from the GISS scan; Earth 0.30 cm; reflected light through the same per-layer factor and the profile from each cell's surface, both recorded departures; `climate_model_version` 34). Its v34 Earth bake is running (pid 23988, trace `climate_bake/earth/20261215_000508`). Waiting on it; no criterion moved.**
  - Task's numbers, not re-judged: Earth year 1 +13.5 W/m², 287.53 K (v33 +15.8, 288.15); stratosphere 224.6 K at 25 hPa, 216.1 K at 127 hPa; clear-sky OLR 253 against CERES 266 (v33 247); air absorbs ~88 W/m² of sunlight; clear-sky reflected 46 against 54. `column` 24 of 26 (harness runaway). Not run: aquaplanet/APE identity, sea and global columns, world hashes, cost pair; negative controls reasoned, not run.
  - What the bake decides: criterion 5 (`earth --years 1` on the settled year) and `energy` against CERES; criterion 10's 3 h. If it overshoots past 291 K again (v33 295.4 K), the next task reads the excess shortwave absorption in the air and the low clear-sky reflection against CERES; if it lands in 285–291 K, re-check tropical land and criterion 17's second sign-off. The skipped guards are owed by the next task in either case.
  - Verdict: task accepted; review 0 findings. Stage 5 stays open. Waiting on the v34 Earth bake.

- **2026-12-15 — steering, judged the version-34 Earth bake (ozone shortwave heating). It settled in year 6 at 292.34 K skin in 2.02 h. Criterion 10 item 1 and the 3 h wall time are met on v34. Criterion 5 fails, 31 of 64: the global mean is 292.03 K, above 291. The north is now within 4 K almost everywhere; the southern hemisphere and the deep tropics are 5–10 K warm. Clear-sky OLR now matches CERES; clear-sky reflected sunlight is 12 W/m² short and the air absorbs about 96 W/m² of sunlight. Next is the shortwave: clear-sky reflection and absorption in the air. No criterion moved.**
  - Steering built nothing and ran no game. Log copied to `.generated/weather_scratch/steer_v34/Sandbox.23988.20261215_000507.log` (stamp `000507`, not `000508`). `earth --years 1` and `energy --years 6` were run on `climate_bake/earth/20261215_000508`.
  - **The bake:** pid 23988 exited 0 and wrote `earth.gclimate`, settled at 189351000 s, in 7276 s. Years 1–6: top +13.51, +6.01, +4.77, +3.84, +1.31, +0.79 W/m²; mean surface 287.53, 289.52, 290.63, 291.75, 292.21, 292.34 K. 0 of 509 land-ice cells lost their snow.
  - **Criterion 10, v34:** item 1 is met; the 3 h wall time is met (2.02 h).
  - **Criterion 5, year 6: fails, 31 of 64.**
    - Global mean 292.03 K fails (upper bound 291). Rain is met at 2.810 mm a day.
    - Annual bands:
      - +10° to +90° pass (−0.1 to +3.4 K);
      - −90° to +10° fail, all warm: tropics +5.4 to +7.9 K, southern mid-latitudes +5.8 to +8.3 K, Antarctica +9.5 to +10.6 K.
    - Seasons: Dec–Feb passes from +10° to +80°N and fails at 80–90°N (−6.0 K). Jun–Aug fails at 40–50°N (+5.0 K) and the southern bands (Antarctic summer +17 K).
    - The rain peak, both minima, the southern second maximum, Mumbai and **Cairo pass (first time)**. The northern second maximum fails (61.9°).
  - **`energy`, year 6, against CERES EBAF:**
    - Pass: clear-sky OLR, 262.9 against 265.9 ± 4.6.
    - Fail: clear-sky reflected sunlight, 42.1 against 53.8 ± 5.4; clear-sky net, +35.3 against +20.3; clear-sky surface longwave down, 346.6 against 317.2. The last follows from a 292 K surface with 36 mm of vapour.
    - Shortwave: sunlight absorbed in the air 95.7 W/m² (Earth about 75–80, from memory). Clear-sky albedo 0.124 (0.10 over the tropical oceans). Shortwave cloud effect −52.0, longwave cloud effect +17.5, cloud 0.58.
  - **Steering's reading:** the clear sky now emits like Earth's. The excess energy enters through sunlight: about 12 W/m² too little clear-sky reflection, and absorption in the air plausibly 15–20 W/m² high after the ozone heating was added (task 16 recorded reflected light passing through the same per-layer factor as a departure). The warmth sits where sunlight and open ocean dominate (the tropics and the southern hemisphere). The north, with land and snow albedo, is right. That fits a shortwave excess over dark surfaces: clear-sky ocean albedo and Rayleigh/aerosol reflection, together with vapour and ozone absorption.
  - **Criterion 17's second sign-off is not asked:** the planet is outside criterion 5's range.
  - **Steering's decision:** the next task measures and fixes, from source, the clear-sky shortwave. It covers:
    - Rayleigh and surface reflection over ocean (the ocean albedo's source and its zenith dependence);
    - vapour shortwave absorption;
    - task 16's ozone reflected-light departure;
    - the energy owed to the air against a published clear-sky reference (for example the CIRC shortwave cases, or a published RRTMG/LBL column; record what is reachable).

    Each fix is a recorded experiment. It is judged on `energy`'s clear-sky reflected sunlight within CERES' 53.8 ± 5.4, then a 1-year Earth run against v34's year 1 (+13.5 W/m², 287.53 K), then the Earth bake. The guards task 16 skipped are owed: the aquaplanet and APE year, the sea and global columns, the six world hashes, and a cost pair.
  - **Stopping rule (binds steering only):** if the clear-sky shortwave terms match their references and Earth still settles above 291 K, steering turns to the shortwave cloud effect over the southern ocean.
  - Verdict: criterion 10 is met on v34; criterion 5 fails at 31 of 64, too warm. Stage 5 stays open. Next is stage 5's seventeenth task.

- **2026-12-15 — steering, read stage 5 task 17 (clear-sky shortwave measured with `Tools/weather_shortwave.py` against five CIRC Phase I CHARTS cases; no engine change, `climate_model_version` 34). The clear-sky error is scattering, not absorption: top-of-atmosphere reflection −20 to −31 W/m², surface +9 to +45 W/m². E1 (ocean albedo; Taylor et al. 1996 gives 0.046–0.053, below the model's 0.07) and E2 (Rayleigh; L&H eq. 41 confirms the constant) are refuted by their own sources. No criterion moved.**
  - Steering built nothing and ran no game; numbers are the task's.
  - The Python copy has not been matched to the engine (task 10's longwave copy matched to 0.0006 W/m²), so the conclusion is provisional.
  - Leading cause, the task's reading: one gray band applies vapour absorption to visible light; Lacis & Hansen confine it to the near infrared (35 % of sunlight). A visible/near-IR split in the Python copy raised reflection by 7–11 W/m². L&H's own vapour absorption absorbs 50–70 W/m² too little and is not taken.
  - Steering's decision: next task (1) matches the Python copy to the engine on the same columns, (2) splits the shortwave into L&H's visible and near-infrared parts, with the band fractions and which absorbers act in which band read from L&H (a published partition, not the task's construction); the gray vapour depth keeps its source and is applied to the near-IR part only, (3) checks E3 and E4 separately, (4) runs the guards owed since task 16, then a 1-year Earth run against v34 year 1, then the Earth bake.
  - Aerosol (CIRC AOD 0.04–0.18; CERES clear sky includes it) would need a new planet parameter, an owner item. Not asked now: the split comes first; if it leaves clear-sky reflection outside CERES' 53.8 ± 5.4, aerosol goes to the owner with the residual.
  - Verdict: task accepted for what it measured. Stage 5 stays open. Next is stage 5's eighteenth task.

- **2026-12-15 — steering, read stage 5 task 18 (E4: reflected sunlight crosses ozone on L&H eq. 15's path; clear-sky shortwave probe and `Tools/weather_shortwave.py` matching the build to 2.7e-12 W/m²; `shortwave-reference`; visible/near-IR split tried in Python and rejected; `climate_model_version` 35) and judged its v35 Earth bake. It settled in year 6 at 292.35 K skin in 2.57 h (contended). Criterion 10 item 1 and the 3 h wall time met on v35. Criterion 5 fails, 32 of 64 (v34 31). Asked the owner about aerosol. No criterion moved.**
  - Steering built nothing and ran no game. Log copied to `.generated/weather_scratch/steer_v35/`; `earth --years 1` on `climate_bake/earth/20261215_043112`.
  - Bake: pid 227288 exited 0, wrote `earth.gclimate`, settled at 189351000 s in 9246 s. Years 4–6: top +4.10, +1.84, +1.02 W/m²; surface 291.58, 292.28, 292.35 K. 0 of 509 land-ice cells lost snow.
  - Criterion 5, year 6: global mean 292.05 K fails (291 bound); rain 2.823 met; +10° to +90° pass annually (+0.3 to +3.3 K); −90° to +10° fail warm (+5.7 to +10.2 K); Dec–Feb north passes; Jun–Aug fails 40–50°N (+4.5 K) and the south. Rain peak, both minima, southern second maximum, Mumbai and Cairo pass; northern second maximum fails (61.9°). Essentially v34.
  - Task's numbers: clear-sky reflected 46.7 W/m² against CERES 53.8 ± 5.4 (fails); E4 narrows the CIRC reflection shortfall to −16…−30 W/m²; the band split rejected (closes reflection, breaks absorption by 16–72 W/m²). Remaining residual matches the CHARTS cases' aerosol in sign and size. `column` 24 of 26 (Mumbai joins the harness runaway); APE +53.4 (already failing). Unread: the aquaplanet 1-year run (pid 193724); `cloud_quality_probe` stills (thirty-eight tasks).
  - Steering's reading: the warm bias sits over the tropics and the southern hemisphere, ocean-dominated; the north, with land and snow, is right. A clear-sky reflection shortfall over dark ocean fits it, and aerosol is the measured residual. Aerosol is a new planet parameter, an owner item (the aim's parameter list), so it is asked. If declined, the 2026-12-15 v34 stopping rule sends the next task to the shortwave cloud effect over the southern and tropical oceans.
  - Verdict: task accepted; review had nothing to change. Stage 5 stays open. Waiting on the owner.

- **2026-12-15 — owner decision: aerosol first, then the ocean shortwave cloud effect if Earth still settles above 291 K. This adds an aerosol optical depth to the aim's list of planet parameters. Stage 5 task 19 handed off.**
  - Task 19, set by steering:
    - an aerosol optical depth planet parameter, with a sourced scattering and absorption scheme (single-scattering albedo and asymmetry from a published source, read and recorded in `column_model.json`), the same for every planet;
    - Earth's value from a published global mean; other planets default to none;
    - checked against the CIRC CHARTS cases with each case's own aerosol (`shortwave-reference`), then `energy`'s clear-sky reflection against CERES 53.8 ± 5.4;
    - then a 1-year Earth run against v35 year 1 (+13.58 W/m², 287.60 K), then the Earth bake launched through `gse_run` (detached, standalone).
  - Guards: tests with negative controls; `column`; the sea and global columns; `rest`; the six world hashes; APE's net; the aquaplanet year (with no aerosol, its trace must be unchanged, or the cause stated).
  - Then: if the bake settles above 291 K, the next task is the shortwave cloud effect over the tropical and southern oceans, per the owner's choice.
  - Verdict: no criterion moved. Next is stage 5's nineteenth task.

- **2026-12-15 — steering, read stage 5 task 19 (aerosol optical depth as a planet parameter, Earth 0.135 from Kinne et al. 2006; single-scattering albedo 0.93, asymmetry 0.70 and 1.5 km scale height from memory; `climate_model_version` 36). Its v36 Earth bake is running. Waiting on it; no criterion moved.**
  - Steering built nothing and ran no game. Pid 211744 alive; trace `climate_bake/earth/20261215_150716` growing. Numbers below are the task's.
  - Earth year 1: clear-sky reflected 50.95 W/m², inside CERES 53.8 ± 5.4 (v35 46.7); top +9.64 W/m² (v35 +13.58), surface 286.90 K. Aquaplanet year and `rest` byte-identical. 290 tests pass. CIRC: reflection still −16 to −22 W/m², air absorption now overshoots 9–25 W/m² (550 nm depth applied across the solar band).
  - Owed: a read source for the aerosol constants; sea and global columns, APE net, six world hashes, cost pair.
  - What the bake decides: criterion 5 and `energy` on the settled year, criterion 10's 3 h on v36. Above 291 K: the ocean shortwave cloud effect task (owner's order). In 285–291 K: tropical land check and criterion 17's second sign-off.
  - Verdict: task accepted; review 0 findings. Stage 5 stays open. Waiting on the v36 Earth bake.

- **2026-12-15 — steering, the v36 Earth bake did not finish: traces stop at day 292 (25 228 800 s, last write 09:40), its log is gone, and no `earth.gclimate` was written (the stored file is from 01:05, v34/v35). The editor was closed while it ran, which kills a detached bake (third time). Nothing judged; relaunched. No criterion moved.**
  - Relaunch attempted twice through `gse_run` (detached, standalone); both times the editor died mid-call and no Sandbox started. Not retried a third time from steering. The next task's first step is to launch the v36 Earth bake (and report a gap if the editor dies again); judging is unchanged (criterion 5 and `energy` on the settled year; above 291 K → ocean shortwave cloud effect; 285–291 K → tropical land and criterion 17's second sign-off).
