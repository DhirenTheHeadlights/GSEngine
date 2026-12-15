void heightfield_update(uint3 dispatch_id) {
    uint c = dispatch_id.x;
    if (c >= pc.grid_x * pc.grid_z) {
        return;
    }
    uint i = c % pc.grid_x;
    uint k = c / pc.grid_x;
    if (hf_closed(i, k)) {
        return;
    }
    uint west = i + (pc.grid_x + 1) * k;
    uint east = west + 1;
    uint south = c;
    uint north = c + pc.grid_x;

    heightfield_face mx_w = faces_x[west];
    heightfield_face mx_e = faces_x[east];
    heightfield_face mz_s = faces_z[south];
    heightfield_face mz_n = faces_z[north];

    int64_t sum = int64_t(asint(depth[c]));
    sum -= int64_t(mx_e.mass) - int64_t(mx_w.mass);
    sum -= int64_t(mz_n.mass) - int64_t(mz_s.mass);
    for (uint s = 0; s < pc.source_count; s++) {
        if (sources[s].cell == c && pc.tick < sources[s].until_tick) {
            sum += int64_t(sources[s].units);
            hf_add_wide(pc.row_base + slots[c], 1u, uint(sources[s].units));
        }
    }
    int64_t overflowed = 0;
    int h = hf_hold(sum, overflowed);
    hf_book_overflow(pc.row_base + slots[c], overflowed);

    float ratio = pc.dt / pc.cell;
    float2 q = discharge[c].xy;
    q.x -= ratio * ((mx_e.left - mx_w.right) + (mz_n.tangential - mz_s.tangential));
    q.y -= ratio * ((mz_n.left - mz_s.right) + (mx_e.tangential - mx_w.tangential));
    if (float(h) * pc.depth_unit <= pc.dry_depth) {
        q = float2(0.0, 0.0);
    }
    depth[c] = asuint(h);
    discharge[c] = q;
}
