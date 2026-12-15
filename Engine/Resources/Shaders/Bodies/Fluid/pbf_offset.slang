void pbf_offset(uint3 dispatch_id) {
    uint cell = dispatch_id.x;
    if (cell >= pbf_cell_count()) {
        return;
    }
    cell_offsets[cell] += block_sums[cell / pbf_scan_width];
}
