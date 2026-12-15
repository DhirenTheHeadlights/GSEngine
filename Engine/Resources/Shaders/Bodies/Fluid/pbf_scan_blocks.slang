void pbf_scan_blocks(uint3 dispatch_id) {
    if (dispatch_id.x != 0u) {
        return;
    }
    uint blocks = (pbf_cell_count() + pbf_scan_width - 1u) / pbf_scan_width;
    uint running = 0u;
    for (uint block = 0u; block < blocks; block++) {
        uint total = block_sums[block];
        block_sums[block] = running;
        running += total;
    }
}
