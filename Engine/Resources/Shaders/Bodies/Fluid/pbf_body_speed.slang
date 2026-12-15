void pbf_body_speed(uint3 dispatch_id) {
    uint slot = dispatch_id.x;
    if (slot >= pc.body_count || body_state[slot].role == pbf_body_empty) {
        return;
    }
    InterlockedMax(control[fluid_control_peak], uint(round(length(body_state[slot].linear_velocity) * pc.length_scale)));
}
