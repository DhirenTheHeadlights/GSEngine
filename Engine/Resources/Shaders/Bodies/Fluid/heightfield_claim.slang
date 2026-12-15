void heightfield_claim(uint3 dispatch_id) {
    uint c = dispatch_id.x;
    if (c >= pc.grid_x * pc.grid_z) {
        return;
    }
    uint i = c % pc.grid_x;
    uint k = c / pc.grid_x;
    uint current = slots[c];
    if (hf_closed(i, k)) {
        next_slots[c] = current;
        return;
    }
    bool wet = asint(depth[c]) > 0;
    uint next = current;
    bool pinned = false;
    for (uint s = 0; s < pc.source_count; s++) {
        if (sources[s].cell == c && pc.tick < sources[s].until_tick) {
            next = sources[s].slot;
            pinned = true;
        }
    }
    if (!pinned && !wet && asint(ice[c]) <= 0) {
        uint best = hf_unowned;
        bool keep = false;
        if (i > 0) {
            hf_offer(hf_cell(i - 1, k), current, best, keep);
        } else if (pc.west_kind != hf_wall) {
            hf_offer_basin(current, best, keep);
        }
        if (i + 1 < pc.grid_x) {
            hf_offer(hf_cell(i + 1, k), current, best, keep);
        } else if (pc.east_kind != hf_wall) {
            hf_offer_basin(current, best, keep);
        }
        if (k > 0) {
            hf_offer(hf_cell(i, k - 1), current, best, keep);
        } else if (pc.south_kind != hf_wall) {
            hf_offer_basin(current, best, keep);
        }
        if (k + 1 < pc.grid_z) {
            hf_offer(hf_cell(i, k + 1), current, best, keep);
        } else if (pc.north_kind != hf_wall) {
            hf_offer_basin(current, best, keep);
        }
        next = keep ? current : best;
    }
    if (wet && current != hf_unowned && next != current) {
        InterlockedAdd(stats[pc.row_base + next].crossed, 1u);
    }
    next_slots[c] = next;
}
