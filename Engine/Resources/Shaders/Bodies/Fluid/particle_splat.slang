groupshared uint gs_packed[bin_tile * bin_tile];
groupshared uint gs_thickness[bin_tile * bin_tile];
groupshared uint gs_foam[bin_tile * bin_tile];

void particle_splat(uint3 group_id, uint3 group_thread_id, uint group_index) {
    gs_packed[group_index] = 0u;
    gs_thickness[group_index] = 0u;
    gs_foam[group_index] = 0u;
    GroupMemoryBarrierWithGroupSync();

    int2 tile_low = particle_rect_first() + int2(group_id.xy) * int(bin_tile);
    int2 tile_high = min(tile_low + int(bin_tile), particle_rect_end()) - 1;
    uint bin = particle_bin_of(int2(group_id.xy));
    uint end = bin_ends[bin];
    for (uint at = end - bin_counts[bin] + group_index; at < end; at += bin_tile * bin_tile) {
        particle_footprint footprint = particle_footprint_at(bin_list[at]);
        int2 low = max(particle_footprint_low(footprint), tile_low);
        int2 high = min(particle_footprint_high(footprint), tile_high);
        for (int y = low.y; y <= high.y; ++y) {
            for (int x = low.x; x <= high.x; ++x) {
                uint word;
                uint thickness_add;
                if (!particle_covers(footprint, int2(x, y), word, thickness_add)) {
                    continue;
                }
                uint local = uint(y - tile_low.y) * bin_tile + uint(x - tile_low.x);
                InterlockedMax(gs_packed[local], word);
                InterlockedAdd(gs_thickness[local], thickness_add);
                InterlockedMax(gs_foam[local], footprint.foam);
            }
        }
    }
    GroupMemoryBarrierWithGroupSync();

    int2 pixel = tile_low + int2(group_thread_id.xy);
    if (all(pixel <= tile_high)) {
        uint target = uint(pixel.x) + uint(pixel.y) * pc.stride;
        packed[target] = gs_packed[group_index];
        thickness[target] = gs_thickness[group_index];
        foam[target] = gs_foam[group_index];
    }
}
