struct ex_fill {
    uint owned;
    float base;
    int64_t volume;
    int64_t level;
};

int64_t ex_floor_units(uint c, float base) {
    return int64_t(round((hf_floor_over(c, pc.footprint_count) - base) / pc.depth_unit));
}

uint ex_fill_cells() {
    return ex_region_cells() + ex_band_cells();
}

uint ex_fill_cell(uint n) {
    uint region = ex_region_cells();
    return n < region ? ex_basin_cell(n) : ex_band_cell(n - region);
}

int64_t ex_filled(uint slot, float base, int64_t level) {
    int64_t held = 0;
    uint cells = ex_fill_cells();
    for (uint n = 0u; n < cells; n++) {
        uint c = ex_fill_cell(n);
        if (slots[c] == slot) {
            held += max(level - ex_floor_units(c, base), int64_t(0));
        }
    }
    return held;
}

ex_fill ex_fill_of(uint slot) {
    ex_fill fill;
    fill.owned = 0u;
    fill.base = 0.0;
    fill.volume = 0;
    fill.level = 0;
    uint counted = 0u;
    uint region = ex_region_cells();
    uint cells = ex_fill_cells();
    for (uint n = 0u; n < cells; n++) {
        uint c = ex_fill_cell(n);
        if (slots[c] != slot) {
            continue;
        }
        float under = hf_floor_over(c, pc.footprint_count);
        fill.base = counted == 0u ? under : min(fill.base, under);
        counted += 1u;
        fill.owned += n < region ? 1u : 0u;
        fill.volume += int64_t(asint(depth[c]));
    }
    int64_t low = 0;
    int64_t high = fill.volume;
    while (low < high) {
        int64_t middle = low + (high - low + 1) / 2;
        if (ex_filled(slot, fill.base, middle) <= fill.volume) {
            low = middle;
        } else {
            high = middle - 1;
        }
    }
    fill.level = low;
    return fill;
}

void ex_deposit_stats(uint slot, ex_fill fill) {
    uint wet = 0u;
    uint uncovered = 0u;
    float region_sum = 0.0;
    float top = 0.0;
    float bottom = 0.0;
    float clear_top = 0.0;
    float clear_bottom = 0.0;
    uint cells = ex_region_cells();
    for (uint local = 0u; local < cells; local++) {
        uint c = ex_basin_cell(local);
        if (slots[c] != slot) {
            continue;
        }
        float surface = ex_surface(c);
        region_sum += surface;
        if (float(asint(depth[c])) * pc.depth_unit <= pc.dry_depth) {
            continue;
        }
        top = wet == 0u ? surface : max(top, surface);
        bottom = wet == 0u ? surface : min(bottom, surface);
        wet += 1u;
        if (hf_lift_over(c, pc.footprint_count) == 0.0) {
            clear_top = uncovered == 0u ? surface : max(clear_top, surface);
            clear_bottom = uncovered == 0u ? surface : min(clear_bottom, surface);
            uncovered += 1u;
        }
    }
    uint banded = 0u;
    float band_sum = 0.0;
    uint band = ex_band_cells();
    for (uint n = 0u; n < band; n++) {
        uint c = ex_band_cell(n);
        if (slots[c] == slot) {
            band_sum += ex_surface(c);
            banded += 1u;
        }
    }
    uint row = pc.row_base + slot;
    stats[row].deposit_relief = top - bottom;
    stats[row].deposit_clear_relief = clear_top - clear_bottom;
    stats[row].deposit_level = pc.min_y + fill.base + float(fill.level) * pc.depth_unit;
    stats[row].deposit_band_cells = banded;
    stats[row].deposit_region_mean = pc.min_y + region_sum / float(fill.owned);
    stats[row].deposit_band_mean = banded == 0u ? 0.0 : pc.min_y + band_sum / float(banded);
}

void ex_level(uint slot, ex_fill fill) {
    int64_t remainder = fill.volume - ex_filled(slot, fill.base, fill.level);
    uint cells = ex_fill_cells();
    for (uint n = 0u; n < cells; n++) {
        uint c = ex_fill_cell(n);
        if (slots[c] != slot) {
            continue;
        }
        int64_t under = ex_floor_units(c, fill.base);
        int64_t h = max(fill.level - under, int64_t(0));
        if (remainder > 0 && under <= fill.level) {
            h += 1;
            remainder -= 1;
        }
        ex_store_depth(c, h);
    }
}

void ex_settle(uint slot) {
    ex_fill fill = ex_fill_of(slot);
    if (fill.owned == 0u) {
        return;
    }
    ex_deposit_stats(slot, fill);
    ex_level(slot, fill);
}

void exchange_plan(uint3 dispatch_id) {
    if (dispatch_id.x != 0u) {
        return;
    }
    uint pending = control[fluid_control_pending];
    if (pending == fluid_pending_absorb) {
        for (uint slot = 0u; slot < pc.slot_count; slot++) {
            ex_settle(slot);
        }
        ex_resize(0u);
        control[fluid_control_state] = fluid_region_idle;
        control[fluid_control_quiet] = 0u;
        gate[0] = 0u;
        return;
    }
    if (pending != fluid_pending_emit) {
        return;
    }
    for (uint word = 0u; word < 2u * ex_slot_capacity; word++) {
        border_follow[word] = 0u;
    }
    rl_forget_pools();
    uint cells = ex_region_cells();
    uint total = 0u;
    for (uint local = 0u; local < cells; local++) {
        offsets[local] = total;
        border_gap[local] = 0u;
        int h = asint(depth[ex_basin_cell(local)]);
        uint n = min(h > 0 ? uint(h) / uint(pc.quantum) : 0u, pc.budget - total);
        if (n > 0u) {
            tally[ex_tally_emitted + slots[ex_basin_cell(local)]] += n;
        }
        total += n;
    }
    offsets[cells] = total;
    ex_resize(total);
    control[fluid_control_groups_y] = 1u;
    control[fluid_control_groups_z] = 1u;
    control[fluid_control_state] = fluid_region_active;
    control[fluid_control_quiet] = 0u;
    gate[0] = 1u;
}
