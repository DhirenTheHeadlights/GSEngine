void particle_bin_fill(uint3 dispatch_id) {
    uint index = dispatch_id.x;
    if (!particle_live(index)) {
        return;
    }
    particle_footprint footprint = particle_footprint_at(index);
    int2 low;
    int2 high;
    if (!particle_in_front(footprint) || !particle_bin_span(footprint, low, high)) {
        return;
    }
    for (int y = low.y; y <= high.y; ++y) {
        for (int x = low.x; x <= high.x; ++x) {
            uint at;
            InterlockedAdd(bin_ends[particle_bin_of(int2(x, y))], 1u, at);
            bin_list[at] = index;
        }
    }
}
