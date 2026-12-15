void exchange_absorb_store(uint3 dispatch_id) {
    if (dispatch_id.x != 0u || control[fluid_control_pending] != fluid_pending_absorb) {
        return;
    }
    uint cells = ex_region_cells();
    for (uint local = 0u; local < cells; local++) {
        uint count = absorb_counts[local];
        if (count == 0u) {
            continue;
        }
        absorb_counts[local] = 0u;
        uint cell = ex_basin_cell(local);
        ex_store_depth(cell, int64_t(asint(depth[cell])) + int64_t(count) * int64_t(pc.quantum));
    }
}
