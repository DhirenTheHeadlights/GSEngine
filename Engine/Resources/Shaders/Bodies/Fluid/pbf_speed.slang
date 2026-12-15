void pbf_speed(uint3 dispatch_id) {
    uint i = dispatch_id.x;
    if (i >= pbf_particle_count()) {
        return;
    }
    InterlockedAdd(control[fluid_control_speed_sum], uint(round(length(velocities[i].xyz) * pbf_speed_sum_scale)));
}
