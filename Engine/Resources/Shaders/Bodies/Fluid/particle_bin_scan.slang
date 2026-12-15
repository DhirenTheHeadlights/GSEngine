groupshared uint gs_bin_sums[bin_scan_threads];

void particle_bin_scan(uint3 group_thread_id) {
    uint tid = group_thread_id.x;
    uint tiles = rect[rect_bin_word] * rect[rect_bin_word + 1];
    uint chunk = (tiles + bin_scan_threads - 1u) / bin_scan_threads;
    uint first = min(tid * chunk, tiles);
    uint last = min(first + chunk, tiles);
    uint total = 0u;
    for (uint tile = first; tile < last; ++tile) {
        total += bin_counts[tile];
    }
    gs_bin_sums[tid] = total;
    GroupMemoryBarrierWithGroupSync();
    for (uint stride = 1u; stride < bin_scan_threads; stride <<= 1u) {
        uint before = tid >= stride ? gs_bin_sums[tid - stride] : 0u;
        GroupMemoryBarrierWithGroupSync();
        gs_bin_sums[tid] += before;
        GroupMemoryBarrierWithGroupSync();
    }
    uint running = gs_bin_sums[tid] - total;
    for (uint tile = first; tile < last; ++tile) {
        bin_ends[tile] = running;
        running += bin_counts[tile];
    }
}
