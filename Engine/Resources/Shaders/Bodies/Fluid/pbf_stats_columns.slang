void pbf_stats_columns(uint3 dispatch_id) {
    uint columns = pc.grid_x * pc.grid_z;
    uint index = dispatch_id.x;
    if (index >= columns * pc.slot_count) {
        return;
    }
    uint slot = index / columns;
    uint cx = (index % columns) % pc.grid_x;
    uint cz = (index % columns) / pc.grid_x;
    uint top = column_tops[pbf_column_index(slot, cx, cz)];
    if (top == 0u) {
        return;
    }
    uint row = pc.row_base + slot;
    InterlockedMax(stats[row].wall_top_max, top - 1u);
    InterlockedMin(stats[row].wall_top_min, top - 1u);
    if (cx == 0u || cz == 0u || cx + 1u == pc.grid_x || cz + 1u == pc.grid_z) {
        return;
    }
    InterlockedMax(stats[row].top_max, top - 1u);
    InterlockedMin(stats[row].top_min, top - 1u);

    float2 at = float2(pc.min_x, pc.min_z) + (float2(float(cx), float(cz)) + 0.5) * pc.smoothing;
    if (pbf_body_over(at, pc.smoothing)) {
        return;
    }
    InterlockedAdd(stats[row].free_level_sum, top - 1u);
    InterlockedAdd(stats[row].free_columns, 1u);
    InterlockedMax(stats[row].free_top_max, top - 1u);
    InterlockedMin(stats[row].free_top_min, top - 1u);
}
