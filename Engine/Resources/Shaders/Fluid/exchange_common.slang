static const uint ex_tally_emitted = 0;
static const uint ex_tally_absorbed = 4;
static const uint ex_tally_foreign = 8;
static const uint ex_tally_crossed_in = 9;
static const uint ex_tally_crossed_out = 13;
static const uint ex_tally_followed_in = 17;
static const uint ex_tally_followed_out = 21;
static const uint ex_tally_spilled = 25;
static const uint ex_tally_overflowed = 29;
static const uint ex_tally_overflowed_high = 33;
static const uint ex_tally_nonfinite = 37;

static const uint ex_slot_capacity = 4;
static const uint ex_follow_stride = 7919;

static const uint ex_group_threads = 64;

static const uint ex_border_words = 2;
static const uint ex_border_count = 0;
static const uint ex_border_top = 1;
static const uint ex_top_index_bits = 17;
static const uint ex_top_index_mask = 0x1FFFF;
static const float ex_top_height_max = 32767.0;
static const uint ex_border_spent = 0x80000000;

uint ex_region_width() {
    return pc.region_i1 - pc.region_i0;
}

uint ex_region_length() {
    return pc.region_k1 - pc.region_k0;
}

uint ex_region_cells() {
    return ex_region_width() * ex_region_length();
}

uint ex_basin_cell(uint local) {
    uint i = pc.region_i0 + local % ex_region_width();
    uint k = pc.region_k0 + local / ex_region_width();
    return i + pc.grid_x * k;
}

bool ex_in_region(int2 at) {
    return at.x >= int(pc.region_i0) && at.x < int(pc.region_i1) && at.y >= int(pc.region_k0) && at.y < int(pc.region_k1);
}

bool ex_finite(float3 q) {
    return all(!isnan(q)) && all(!isinf(q));
}

int2 ex_region_cell_at(float3 q) {
    int i = clamp(int(floor((q.x - pc.min_x) / pc.cell)), int(pc.region_i0), int(pc.region_i1) - 1);
    int k = clamp(int(floor((q.z - pc.min_z) / pc.cell)), int(pc.region_k0), int(pc.region_k1) - 1);
    return int2(i, k);
}

uint ex_local_cell(int2 at) {
    return uint(at.x) - pc.region_i0 + ex_region_width() * (uint(at.y) - pc.region_k0);
}

bool ex_ring_whole() {
    return ex_region_width() < 3u || ex_region_length() < 3u;
}

uint ex_ring_cells() {
    return ex_ring_whole() ? ex_region_cells() : 2u * (ex_region_width() + ex_region_length()) - 4u;
}

uint ex_ring_local(uint r) {
    uint width = ex_region_width();
    if (ex_ring_whole() || r < width) {
        return r;
    }
    if (r < 2u * width) {
        return (ex_region_length() - 1u) * width + r - width;
    }
    uint side = r - 2u * width;
    return (1u + side / 2u) * width + ((side & 1u) == 0u ? 0u : width - 1u);
}

uint ex_band_cells() {
    uint b = pc.band_cells;
    return (ex_region_width() + 2u * b) * (ex_region_length() + 2u * b) - ex_region_cells();
}

uint ex_band_cell(uint n) {
    uint b = pc.band_cells;
    uint wide = ex_region_width() + 2u * b;
    uint above = b * wide;
    uint beside = 2u * b * ex_region_length();
    uint i;
    uint k;
    if (n < above) {
        i = pc.region_i0 - b + n % wide;
        k = pc.region_k0 - b + n / wide;
    } else if (n < above + beside) {
        uint m = n - above;
        uint j = m % (2u * b);
        i = j < b ? pc.region_i0 - b + j : pc.region_i1 + j - b;
        k = pc.region_k0 + m / (2u * b);
    } else {
        uint m = n - above - beside;
        i = pc.region_i0 - b + m % wide;
        k = pc.region_k1 + m / wide;
    }
    return i + pc.grid_x * k;
}

float ex_surface(uint c) {
    return hf_floor_over(c, pc.footprint_count) + float(asint(depth[c])) * pc.depth_unit;
}

bool ex_in_border(uint local) {
    uint width = ex_region_width();
    uint i = local % width;
    uint k = local / width;
    return min(min(i, width - 1u - i), min(k, ex_region_length() - 1u - k)) < pc.border_cells;
}

float ex_top_height(uint top) {
    return float(top >> ex_top_index_bits) / float(pc.top_steps) * pc.spacing;
}

uint ex_live_particles(uint slot) {
    return tally[ex_tally_emitted + slot] - tally[ex_tally_absorbed + slot] + tally[ex_tally_crossed_in + slot] - tally[ex_tally_crossed_out + slot] - tally[ex_tally_spilled + slot];
}

float ex_region_displaced(uint slot, float pool) {
    float level = pc.min_y + pool;
    float displaced = 0.0;
    for (uint k = 0u; k < pc.body_count; k++) {
        if (!pbf_body_live(k) || body_state[k].immersed != 0u) {
            continue;
        }
        pbf_body_state body = body_state[k];
        int2 at = ex_region_cell_at(body.center);
        if (slots[uint(at.x) + pc.grid_x * uint(at.y)] != slot) {
            continue;
        }
        float reach = abs(pbf_rotate(body.orientation, float3(body.half_extents.x, 0.0, 0.0)).y)
            + abs(pbf_rotate(body.orientation, float3(0.0, body.half_extents.y, 0.0)).y)
            + abs(pbf_rotate(body.orientation, float3(0.0, 0.0, body.half_extents.z)).y);
        float volume = 8.0 * body.half_extents.x * body.half_extents.y * body.half_extents.z;
        displaced += volume * clamp((level - body.center.y + reach) / (2.0 * reach), 0.0, 1.0);
    }
    return displaced / (pc.cell * pc.cell);
}

struct ex_region_tally {
    float surface[ex_slot_capacity];
    uint owned[ex_slot_capacity];
};

ex_region_tally ex_region_surfaces() {
    ex_region_tally sums;
    for (uint slot = 0u; slot < ex_slot_capacity; slot++) {
        sums.surface[slot] = 0.0;
        sums.owned[slot] = 0u;
    }
    uint cells = ex_region_cells();
    for (uint local = 0u; local < cells; local++) {
        uint c = ex_basin_cell(local);
        uint slot = slots[c];
        if (slot >= pc.slot_count) {
            continue;
        }
        sums.owned[slot] += 1u;
        sums.surface[slot] += ex_surface(c);
    }
    return sums;
}

float ex_region_held(ex_region_tally sums, uint slot) {
    return sums.surface[slot] + float(ex_live_particles(slot)) * float(pc.quantum) * pc.depth_unit;
}

float ex_region_level(ex_region_tally sums, uint slot, float pool) {
    return (ex_region_held(sums, slot) + ex_region_displaced(slot, pool)) / float(sums.owned[slot]);
}

bool ex_particles_hold() {
    uint pending = control[fluid_control_pending];
    return pending == fluid_pending_absorb || (pending == fluid_pending_none && fluid_region_open());
}

groupshared float ex_region_levels[ex_slot_capacity];

void ex_keep_region_levels() {
    ex_region_tally sums = ex_region_surfaces();
    for (uint slot = 0u; slot < pc.slot_count; slot++) {
        if (sums.owned[slot] == 0u) {
            continue;
        }
        ex_region_levels[slot] = ex_region_level(sums, slot, ex_region_held(sums, slot) / float(sums.owned[slot]));
    }
}

float probe_column(uint cell) {
    int2 at = int2(int(cell % pc.grid_x), int(cell / pc.grid_x));
    if (ex_in_region(at) && fluid_region_open() && slots[cell] < pc.slot_count) {
        return ex_region_levels[slots[cell]] - bed[cell];
    }
    return float(asint(depth[cell])) * pc.depth_unit;
}

void ex_resize(uint total) {
    control[fluid_control_count] = total;
    control[fluid_control_groups] = (total + ex_group_threads - 1u) / ex_group_threads;
}

float2 ex_flow(uint cell) {
    float d = float(asint(depth[cell])) * pc.depth_unit;
    float2 q = discharge[cell].xy;
    return d > pc.dry_depth ? q / d : float2(0.0, 0.0);
}

float2 ex_lattice(uint cell, uint p) {
    uint across = p % (pc.layer * pc.layer);
    float x = pc.min_x + pc.cell * float(cell % pc.grid_x) + pc.spacing * (float(across % pc.layer) + 0.5);
    float z = pc.min_z + pc.cell * float(cell / pc.grid_x) + pc.spacing * (float(across / pc.layer) + 0.5);
    return float2(x, z);
}

bool ex_condenses(uint cell) {
    return pc.weathered != 0u && asint(depth[cell]) >= pc.quantum;
}

float3 ex_column_top(uint cell, uint count, uint top) {
    if (count > 0u) {
        float3 below = positions[top & ex_top_index_mask].xyz;
        return float3(below.x, below.y + pc.spacing, below.z);
    }
    float2 at = ex_lattice(cell, 0u);
    return float3(at.x, pc.min_y + bed[cell] + 0.5 * pc.spacing, at.y);
}

void ex_remove(uint p) {
    uint last = control[fluid_control_count] - 1u;
    if (p != last) {
        positions[p] = positions[last];
        velocities[p] = velocities[last];
        liquid_slots[p] = liquid_slots[last];
    }
    ex_resize(last);
}

void ex_book_overflow(uint slot, int64_t amount) {
    if (amount == 0) {
        return;
    }
    uint low = tally[ex_tally_overflowed + slot];
    uint added = hf_low(amount);
    tally[ex_tally_overflowed + slot] = low + added;
    tally[ex_tally_overflowed_high + slot] += hf_high(amount) + (low + added < low ? 1u : 0u);
}

void ex_store_depth(uint cell, int64_t amount) {
    int64_t overflowed = 0;
    depth[cell] = asuint(hf_hold(amount, overflowed));
    ex_book_overflow(slots[cell], overflowed);
}

void ex_border_pool(int2 cell, int2 outward, int amount) {
    int share = amount / int(pc.border_cells);
    for (uint d = 0u; d < pc.border_cells; d++) {
        int2 at = cell + outward * int(d + 1u);
        uint n = uint(at.x) + pc.grid_x * uint(at.y);
        int part = d == 0u ? amount - share * (int(pc.border_cells) - 1) : share;
        ex_store_depth(n, int64_t(asint(depth[n])) + int64_t(part));
    }
}

void ex_append(float3 at, float2 flow, uint slot) {
    uint total = control[fluid_control_count];
    positions[total] = float4(at, 0.0);
    velocities[total] = float4(flow.x, 0.0, flow.y, 0.0);
    liquid_slots[total] = slot;
    ex_resize(total + 1u);
}
