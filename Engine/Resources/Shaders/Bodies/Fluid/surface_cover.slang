static const uint cover_unowned = 4;

void surface_cover(uint3 dispatch_id) {
    if (dispatch_id.x >= pc.grid_x || dispatch_id.y >= pc.grid_z || hf_closed(dispatch_id.x, dispatch_id.y)) {
        return;
    }
    uint cell = dispatch_id.x + dispatch_id.y * pc.grid_x;
    float held = float(asint(depth[cell])) * pc.depth_unit;
    bool wet = held > pc.dry_depth && slots[cell] < cover_unowned;
    float lying = max(float(asint(snow[cell])) * pc.depth_unit * pc.snow_per_water, 0.0);
    cover_cell previous = cover_out[cell];
    float wetness = wet ? 1.0 : max(previous.wetness - pc.dry_step, 0.0);
    if (pc.raining != 0u && open[cell] != 0u) {
        wetness = 1.0;
    }
    cover_cell next;
    next.held = wet ? held : 0.0;
    next.lying = lying;
    next.wetness = wetness;
    next.top = hf_floor_over(cell, pc.body_count) + max(held, 0.0);
    next.bed = bed[cell];
    cover_out[cell] = next;
}
