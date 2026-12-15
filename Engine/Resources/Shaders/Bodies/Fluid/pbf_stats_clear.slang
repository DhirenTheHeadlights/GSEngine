void pbf_stats_clear(uint3 dispatch_id) {
    uint slot = dispatch_id.x;
    if (slot >= pc.slot_count) {
        return;
    }
    pbf_stats_row row;
    row.tick = pc.tick;
    row.particles = 0;
    row.interior = 0;
    row.density_sum = 0;
    row.density_max = 0;
    row.escaped = 0;
    row.front = 0;
    row.top_max = 0;
    row.top_min = 0xFFFFFFFFu;
    row.wall_top_max = 0;
    row.wall_top_min = 0xFFFFFFFFu;
    row.penetration = 0;
    row.free_level_sum = 0;
    row.free_columns = 0;
    row.free_top_max = 0;
    row.free_top_min = 0xFFFFFFFFu;
    row.foreign_close = 0;
    row.foreign_gap = 0xFFFFFFFFu;
    row.foreign_x_min = 0xFFFFFFFFu;
    row.foreign_x_max = 0;
    row.builds = listing[0].builds;
    row.overflowed = listing[0].overflowed;
    row.listed_peak = listing[0].listed_peak;
    row.drift_peak = listing[0].drift_peak;
    row.body_penetration = 0;
    row.body_penetration_floor = 0;
    row.body_penetration_side = 0;
    row.body_penetration_lid = 0;
    row.body_penetration_clear = 0;
    row.leaving = 0;
    row.wall_held = 0;
    row.lid_held = 0;
    stats[pc.row_base + slot] = row;
}
