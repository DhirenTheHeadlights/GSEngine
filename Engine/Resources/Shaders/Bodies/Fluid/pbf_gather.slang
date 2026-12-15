void pbf_gather(uint3 dispatch_id) {
    uint s = dispatch_id.x;
    if (s >= pbf_particle_count()) {
        return;
    }
    uint i = cell_particles[s];
    sorted_predicted[s] = float4(predicted[i].xyz, float(liquid_slots[i]));
}
