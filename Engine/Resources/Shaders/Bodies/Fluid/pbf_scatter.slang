void pbf_scatter(uint3 dispatch_id) {
    uint i = dispatch_id.x;
    if (i >= pbf_particle_count()) {
        return;
    }
    uint cell = cell_of[i];
    uint slot;
    InterlockedAdd(cell_counts[cell], 1, slot);
    cell_particles[cell_offsets[cell] + slot] = i;
}
