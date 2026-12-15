# Living World Architecture: From Planet to Embodied Minds

A unifying technical design for GSEngine's closed-loop, physically and biologically simulated 3D worlds — from planetary climate and hydrology to terrain, foliage biomass, ecosystems, and embodied RL/LLM characters.

---

## 1. Core Principle: First-Principles, No Earth Constants

Every layer in the world stack is **data-driven in typed physical units** with no Earth-hardcoded constants:

- **Planet & Climate (`gse.weather`):** Arbitrary star flux and spectrum, orbital year, rotation rate, axial tilt, gravity, atmospheric composition, and land/sea layout.
- **Liquids (`gse.fluid`):** A `liquid` is an asset (rest density, dynamic viscosity, surface tension, freezing point, latent heat, optical absorption/scattering, refractive index). Water is one instance; liquid methane, dense brine, and silicate lava run on the exact same solver.
- **Terrain & Soil:** Parameterized by gravity, rock hardness/erodibility, tectonic uplift, sediment transport, and soil permeability/chemistry.
- **Foliage & Life:** Defined by **functional traits** (pigment absorption bands, wood yield stress, solvent/temperature/drought tolerances, carbon allocation) rather than hardcoded Earth species.

Because every layer responds to the same underlying **energy, fluid, momentum, and mass/biomass budgets**, any world parameterized by physical constants — Earth-like or completely alien — emerges **internally cohesive** without hand-painted biome rules.

---

## 2. System Stack & Coupling

```mermaid
flowchart TD
    Star["Star, Orbit & Gravity"] --> Weather["Climate & Atmosphere (gse.weather)"]
    Weather -->|"PAR, temp, wind, rain, snow, evap"| Terrain["Terrain, Geology & Soil"]
    Weather -->|"rain, snow, evap, freezing"| Fluid["Liquids & Hydrology (gse.fluid)"]
    Weather -->|"PAR, temp, wind, CO2"| Foliage["Foliage & Primary Biomass"]

    Terrain -->|"orography, albedo"| Weather
    Terrain -->|"watersheds, beds, infiltration"| Fluid
    Terrain -->|"soil depth, water, nutrients, slope"| Foliage
    Terrain -->|"heightfield/mesh colliders"| Physics["AVBD Physics & Muscles (gse.physics)"]

    Fluid -->|"soil moisture, surface water, snowpack"| Foliage
    Fluid -->|"erosion, sediment"| Terrain
    Fluid <-->|"two-way buoyancy, drag, wakes"| Physics

    Foliage -->|"windbreak, interception, transpiration"| Weather
    Foliage -->|"root stabilization, organic topsoil"| Terrain
    Foliage <-->|"branches, trampling, fracture"| Physics
    Foliage -->|"living biomass & necromass/litter"| Eco["Ecosystem, Decomposers & Fauna"]

    Eco -->|"nutrients, decomposition"| Terrain
    Eco -->|"grazing, seed dispersal"| Foliage
    Eco <-->|"embodied bodies & locomotion"| Physics

    Physics <-->|"60 Hz RL motor control"| Minds["Embodied Agents (RL Body + LLM Brain)"]
    Eco <-->|"foraging, shelter, trade, social memory"| Minds
```

### Current Engine Foundation vs. Planned Layers

| Layer | Status in GSEngine | Existing Foundation | Key Next Steps |
| :--- | :--- | :--- | :--- |
| **Climate (`gse.weather`)** | In progress (Stage 5) | Global column/GCM, radiation, clouds, snow/ice, non-Earth planets, climate bakes | Stage 7 surface-weather publication seam; canopy/orography feedback |
| **Liquids (`gse.fluid`)** | Core complete (waiting on Stage 7 live seam) | Hybrid 512² heightfield + 64k GPU PBF, multi-liquid assets, two-way AVBD coupling, ≤2 ms GPU step | Toroidal/tiled streaming heightfields, moving PBF bubble, FFT ocean LOD, splash smoothing + foam |
| **Physics (`gse.physics`)** | Mature solver core | CPU+GPU AVBD, deterministic rollback, 8 joint types (`coupled_joint`), Hill-type muscles | Heightfield/triangle-mesh/compound colliders, BVH scene queries (sweeps/overlaps), swept CCD |
| **Terrain & Soil** | Planned | Baked static SDF for fluid; OBB/convex static geometry | Multi-resolution terrain + stratigraphy (bedrock/topsoil), hydraulic/thermal erosion, soil water/nutrient pools |
| **Foliage & Biomass** | Early foundation | GPU mesh-shader + RT-TLAS grass (`GrassRenderer`, `grass_simulate`, wake/settle tiles) | Hierarchical Cosserat/AVBD trees, PROSPECT leaf optics, FSPM carbon/water growth & biomass ledger |
| **Ecosystem & Fauna** | Planned | Skeletons, muscles, AVBD ragdolls | Decomposition/nutrient closure, trophic level 2+ fauna, pure-RL survival locomotion & foraging |
| **LLM-Driven Humanoids** | Planned | Headless deterministic sim (ideal for RL & trajectory rollouts) | 3-tier control (RL body + C++ midbrain + async local LLM), constrained tool-calling, GSEngine LoRA |

---

## 3. The Unifying Pattern: 3-Tier Spatial & Temporal Hierarchy

Simulating an entire world at 60 Hz micro-resolution is impossible on any hardware. Every physical and biological subsystem uses the **same 3-tier hierarchy** already established by `gse.fluid` (heightfield + local PBF):

1. **Macro (World / Biome Grid — slow ticks: minutes to days, supports offline spin-up bakes):**
   - Global weather columns, watershed/soil-moisture grids, dynamic vegetation cohorts (biomass, LAI, species age classes, nutrients), and off-screen population statistics.
   - Fast **spin-up bakes** (like existing climate bakes) bring climate, erosion, watersheds, and mature forests to equilibrium before play.
2. **Meso (Visible Kilometers — streamed clipmaps / tiles):**
   - Toroidal/tiled terrain and shallow-liquid heightfields, distant FFT ocean, and deterministic procedural vegetation morphology synthesized directly from the macro biological state.
3. **Micro (Active Camera / Agent Bubble — 60 Hz GPU):**
   - Moving PBF particle fluid window, full AVBD rigid/articulated physics, Cosserat/AVBD grass & branch mechanics, mesh-shader + RT-shadow foliage, and embodied RL + LLM agents.

---

## 4. Layer-by-Layer Design

### Layer 1: Planet, Star & Climate (`gse.weather`)
- Drives the entire biosphere via a single authoritative **surface-weather seam**: photosynthetically active radiation (PAR), solar spectrum, air temperature, wind vector, precipitation rate/phase (rain, snow, hail), and evaporation demand.
- Receives macro feedback from lower layers: surface albedo (rock, snow, canopy), aerodynamic roughness/windbreak drag, and evapotranspiration moisture return.

### Layer 2: Terrain, Geology & Soil
- **Why it comes before world-scale foliage:** Provides the elevation, slope, aspect, watersheds, and soil substrate that both `gse.fluid` and vegetation depend on.
- **Stratigraphy:** At minimum two layers — **bedrock** (hard, impermeable) and **regolith/topsoil** (porous, erodible, holds soil moisture, organic matter, and mineral nutrients).
- **Dynamics:** Hydraulic and thermal erosion during world spin-up (and optionally slow runtime erosion during storms/floods).
- **Physics integration:** Adds heightfield/clipmap and triangle-mesh colliders plus a BVH query layer to `gse.physics`.

### Layer 3: Liquids & Hydrology (`gse.fluid`)
- Graduates from single bounded test arenas to open-world scale via:
  - **Far:** FFT/Gerstner ocean/sea surface to the horizon.
  - **Mid:** Streamed/toroidal shallow-liquid heightfield tiles covering rivers, lakes, puddles, and shorelines, conserving volume against `gse.weather` and soil infiltration.
  - **Near:** A camera/activity-following GPU PBF bubble for 3D splashes, waterfalls, wakes, and dense two-way body coupling.
- **Rendering:** Screen-space particle surface reconstruction (lifted footprint clamp, silhouette smoothing, foam/spray/mist) seamlessly blended into the heightfield and ocean layers.

### Layer 4: Research-Grade Foliage & Primary Biomass
#### Physical Fidelity
- **Herbaceous (grass, reeds, crops):** Per-blade elastic cantilevers driven by turbulent wind, raindrop impulse, snowpack load, and creature trampling with plastic deformation + viscoelastic recovery.
- **Woody plants (shrubs, trees):** Hierarchical Cosserat rods or reduced-coordinate AVBD branch chains (trunk → primary boughs → twigs) with modal wind sway, snow sag, and **yield-stress fracture** — snapped branches detach into real rigid-body deadwood.
- **Canopy feedback:** Acts as a windbreak (momentum sink), rain interceptor (drip/evaporation before reaching the heightfield), and transpiration pump.

#### Graphical Fidelity
- **Geometry-first rendering:** Individual blades, needles, and leaf clusters via **mesh shaders** up close, transitioning into stochastic thinning / voxel or ellipsoid canopy LODs at distance (zero alpha-card pop-in).
- **Physically based leaf optics (PROSPECT / Kubelka-Munk):** Reflectance and backlit subsurface transmittance computed from pigment concentrations (chlorophyll, carotenoid, anthocyanin) and leaf water content — so young shoots, drought stress, autumn senescence, and dead leaves emerge automatically from physiology.
- **Micro-shading & RT:** Wet waxy specular roughness drop from rain, per-normal frost/snow buildup, and ray-traced canopy shadows / dappled GI (extending `grass_tlas_instances.slang`).

#### Biological Fidelity (Functional–Structural Plant Models)
- **Photosynthesis:** Farquhar / Light-Use-Efficiency carbon assimilation driven by weather PAR, temperature, and soil moisture.
- **Light competition & succession:** Canopy attenuation (Beer-Lambert or RT sun probes) drives vertical height competition, self-thinning, and natural succession (pioneer grass → shrubs → canopy trees → shade-tolerant understory).
- **Pipe-model growth:** Carbon allocates into **roots** (water/nutrient uptake), **wood** (structural thickness scaled to support crown mass under local gravity), **leaves** (photosynthetic area), and **seeds/fruit** (reproduction + herbivore food).
- **Conserved biomass ledger:** Tracks living biomass (foliage, wood, roots, seeds) and **necromass** (leaf litter, fallen deadwood). Grazing physically removes leaf biomass, reducing photosynthesis and visible density.

### Layer 5: Ecosystem & Nutrient Closure
- **Decomposition:** Soil biogeochemistry turns plant/animal necromass back into soil organic matter and mineral nutrients (rate driven by temperature and soil moisture), closing the mass loop.
- **Fauna (Trophic Levels 2+):** Herbivores and predators with real metabolic energy budgets (basal cost + locomotion work + thermoregulation against weather), foraging on conserved plant/prey biomass, reproduction, and population dynamics.
- **Non-human minds:** Animals and alien creatures use **pure RL / learned survival policies** trained directly against hunger, cold, predators, and terrain — no human-language bias required.

### Layer 6: Embodied Creatures & LLM-Driven Humanoids

#### 3-Tier Control Architecture
1. **Cerebellum / Motor Cortex (60 Hz — RL + AVBD + Muscles):**
   - Compact neural motor policies (small MLPs trained in headless GSEngine) driving skeletons and Hill-type muscles.
   - Owns balance, uneven/wet terrain locomotion, swimming in river currents, climbing, grasping, carrying, and stumble recovery.
   - Exposes high-level physical skills (`walk_to`, `climb`, `swim`, `pick_up`, `haul`, `build_shelter`, `eat`, `speak`).
2. **Midbrain / Perception & Reflexes (5–15 Hz — Native C++):**
   - Aggregates real physical state (core temp, wetness, calories, stamina, carried load), nearby affordances, threats, and local navigation.
   - Executes instant reflexes (catching balance, dodging falling branches) and triggers **event-driven LLM wakeups** only when a goal finishes, a surprise occurs, a physiological threshold crosses, or social interaction starts.
3. **Prefrontal Cortex (Event-driven — Open-Weight Local LLM):**
   - Receives compact grounded observations + retrieved episodic memory.
   - Outputs **grammar-constrained JSON / tool calls (GBNF)** selecting valid skills, targets, and short utterances — eliminating hallucinated actions.
   - Real physical failures from the RL layer ("current knocked me back while crossing the river") feed back into episodic memory so the agent adapts.

#### Inference & LoRA Strategy
- **Day 1 (zero LLM training):** Off-the-shelf open-weight models (`4B–8B` dense such as Qwen3-4B/8B or Gemma-3, or a small-active MoE like `Qwen3-30B-A3B` for 30B-class reasoning at 3B token speed).
- **Runtime scaling:** Shared KV-cache prefix for world rules + skill schema, continuous batching across active agents, and asynchronous inference off the 60 Hz GPU critical path (separate process/queue or NPU/CPU offload) so rendering and physics never hitch.
- **GSEngine LoRA Distillation (optimization pass):** Log high-quality decision trajectories from a large model living in GSEngine and fine-tune a **LoRA adapter** onto a tiny `1.5B–4B` base model — yielding near-frontier in-world judgment at 200+ tok/s with minimal prompt overhead.

---

## 5. Alien Worlds on the Same Stack

With zero Earth hardcoding, swapping planet, liquid, rock, and trait data produces cohesive non-Earth worlds automatically:

| World | Gravity & Sky | Climate & Weather | Liquids (`liquid` asset) | Terrain & Geology | Foliage / Life Traits |
| :--- | :--- | :--- | :--- | :--- | :--- |
| **Earth** | `1.0 g`, N₂/O₂, G-star | 24 h day, 23.5° tilt, H₂O cycle | Water (`1000 kg/m³`) | Silicate rock + organic topsoil | Green chlorophyll, wood/grasses, full food web |
| **Titan (Saturn)** | `0.14 g`, `1.45 atm` N₂ + amber tholin haze | `94 K`, 16-day rotation, slow giant methane raindrops | Liquid methane/ethane (`~450 kg/m³`, dark hydrocarbon optics) | Water-ice bedrock + hydrocarbon sand dunes | Optional speculative cryo-methanogenic shoreline flora |
| **Io (Jupiter)** | `0.18 g`, near-vacuum, Jupiter in sky | Extreme tidal heating, ballistic volcanic plumes | High-viscosity silicate/sulfur lava with crusting freeze point | Sulfur-stained volcanic basalt cliffs | Abiotic (or extreme thermophile mineral crusts) |
| **Tidally Locked Eyeball** | `0.8–1.5 g`, red-dwarf M-star | Permanent day desert, fierce terminator storm ring, night glacier | Water (or heavy brine) fed by glacier melt | Wind-scoured day rock, deeply eroded twilight rivers | Near-IR absorbing **black/deep-purple** wind-bent twilight forests |

---

## 6. Recommended Build Order

1. **Close the Weather ↔ Fluid loop:** Land Weather Stage 7 publication seam and verify live weather-driven pooling, rain, snowpack, and ice.
2. **Terrain, Soil & World Colliders:** Add multi-resolution terrain + topsoil/bedrock stratigraphy, heightfield/triangle-mesh/compound colliders, and BVH scene queries to `gse.physics`.
3. **Open-World Streaming Wrapper:** Upgrade `gse.fluid` (toroidal heightfield tiles + moving PBF bubble + FFT ocean) and terrain to share one continuous streamed world, plus finish splash surface smoothing & foam.
4. **Foliage & Biomass:** Extend the existing mesh-shader/TLAS grass stack into hierarchical Cosserat/AVBD trees, PROSPECT leaf optics, and the macro/meso/micro FSPM biomass & decomposition ledger.
5. **RL Embodied Locomotion:** Train muscle/AVBD motor policies in headless GSEngine for locomotion, terrain adaptation, swimming, and manipulation; add pure-RL fauna.
6. **Embodied LLM + GSEngine LoRA:** Wire asynchronous local open-weight LLM inference with constrained skill calls, episodic memory, and event-driven wakeups — then distill trajectories into a fast GSEngine-specific LoRA.
