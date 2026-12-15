void pbf_sort(uint3 dispatch_id) {
    uint cell = dispatch_id.x;
    if (cell >= pbf_cell_count()) {
        return;
    }
    uint start = cell_offsets[cell];
    uint count = cell_counts[cell];
    for (uint a = 1u; a < count; a++) {
        uint particle = cell_particles[start + a];
        uint b = a;
        while (b > 0u && cell_particles[start + b - 1u] > particle) {
            cell_particles[start + b] = cell_particles[start + b - 1u];
            b--;
        }
        cell_particles[start + b] = particle;
    }
}
