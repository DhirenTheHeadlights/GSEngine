void pbf_neighbours(uint3 dispatch_id) {
    uint s = dispatch_id.x;
    if (s >= pbf_particle_count() || pbf_list_holds()) {
        return;
    }
    if (s == 0) {
        InterlockedAdd(listing[0].builds, 1);
    }
    float reach = pc.smoothing + pc.listed_skin;
    float3 pi = sorted_predicted[s].xyz;
    pbf_neighbour_cursor cursor = pbf_walk_of(pbf_cell_of_index(cell_of[cell_particles[s]]));

    uint count = 0;
    uint t;
    while (cursor.next(t)) {
        float3 r = pbf_separation(pi, sorted_predicted[t].xyz);
        if (dot(r, r) >= reach * reach) {
            continue;
        }
        if (count < pc.listed_capacity) {
            neighbours[count * pc.listed_stride + s] = t;
        }
        count++;
    }

    bool overflowed = count > pc.listed_capacity;
    listed[s] = float4(pi, overflowed ? pbf_listed_overflow : float(count));
    if (overflowed) {
        InterlockedAdd(listing[0].overflowed, 1);
    }
    uint peak = WaveActiveMax(count);
    if (WaveIsFirstLane()) {
        InterlockedMax(listing[0].listed_peak, peak);
    }
}
