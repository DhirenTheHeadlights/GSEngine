void exchange_border_count(uint3 dispatch_id) {
    uint p = dispatch_id.x;
    if (!ex_particles_hold() || p >= control[fluid_control_count]) {
        return;
    }
    float3 q = positions[p].xyz;
    if (!ex_finite(q)) {
        return;
    }
    int2 at = ex_region_cell_at(q);
    uint local = ex_local_cell(at);
    uint cell = uint(at.x) + pc.grid_x * uint(at.y);
    if ((!ex_in_border(local) && !ex_condenses(cell)) || slots[cell] != liquid_slots[p]) {
        return;
    }
    uint height = uint(clamp((q.y - pc.min_y) / pc.spacing * float(pc.top_steps), 0.0, ex_top_height_max));
    InterlockedAdd(border[ex_border_words * local + ex_border_count], 1u);
    InterlockedMax(border[ex_border_words * local + ex_border_top], (height << ex_top_index_bits) | p);
}
