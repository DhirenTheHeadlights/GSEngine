void heightfield_lift(uint3 dispatch_id) {
    uint c = dispatch_id.x;
    if (c >= pc.grid_x * pc.grid_z) {
        return;
    }
    lift[c] = hf_lift_sum(c, pc.body_count);
}
