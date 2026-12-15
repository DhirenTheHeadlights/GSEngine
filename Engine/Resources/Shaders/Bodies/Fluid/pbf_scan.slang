groupshared uint gs_wave_totals[pbf_scan_width + 1];

void pbf_scan(uint3 group_id, uint3 group_thread_id) {
    uint tid = group_thread_id.x;
    uint cell = group_id.x * pbf_scan_width + tid;
    bool active = cell < pbf_cell_count();
    uint lane_count = WaveGetLaneCount();
    uint wave_index = tid / lane_count;
    uint wave_count = (pbf_scan_width + lane_count - 1u) / lane_count;

    uint count = active ? cell_counts[cell] : 0u;
    uint rank = WavePrefixSum(count);
    uint total = WaveActiveSum(count);
    if (WaveIsFirstLane()) {
        gs_wave_totals[wave_index] = total;
    }
    GroupMemoryBarrierWithGroupSync();

    if (wave_index == 0) {
        uint running = 0;
        for (uint w0 = 0; w0 < wave_count; w0 += lane_count) {
            uint w = w0 + tid;
            bool live = w < wave_count;
            uint wave_total = live ? gs_wave_totals[w] : 0u;
            uint base = running + WavePrefixSum(wave_total);
            if (live) {
                gs_wave_totals[w] = base;
            }
            running += WaveActiveSum(wave_total);
        }
        if (tid == 0) {
            gs_wave_totals[wave_count] = running;
        }
    }
    GroupMemoryBarrierWithGroupSync();

    if (active) {
        cell_offsets[cell] = gs_wave_totals[wave_index] + rank;
        cell_counts[cell] = 0;
    }
    if (tid == 0) {
        block_sums[group_id.x] = gs_wave_totals[wave_count];
    }
}
