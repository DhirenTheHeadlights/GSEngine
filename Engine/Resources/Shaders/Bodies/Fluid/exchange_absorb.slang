void exchange_absorb(uint3 dispatch_id) {
    uint p = dispatch_id.x;
    if (control[fluid_control_pending] != fluid_pending_absorb || p >= control[fluid_control_count]) {
        return;
    }
    float3 q = positions[p].xyz;
    uint slot = liquid_slots[p];
    int i = int(pc.region_i0 + ex_region_width() / 2u);
    int k = int(pc.region_k0 + (pc.region_k1 - pc.region_k0) / 2u);
    if (ex_finite(q)) {
        int2 at = ex_region_cell_at(q);
        i = at.x;
        k = at.y;
    } else {
        InterlockedAdd(tally[ex_tally_nonfinite + slot], 1u);
    }
    int2 target = int2(i, k);
    bool found = slots[uint(i) + pc.grid_x * uint(k)] == slot;
    int reach = int(max(ex_region_width(), pc.region_k1 - pc.region_k0));
    for (int r = 1; r < reach && !found; r++) {
        for (int dk = -r; dk <= r && !found; dk++) {
            for (int di = -r; di <= r && !found; di++) {
                if (max(abs(di), abs(dk)) != r) {
                    continue;
                }
                int ci = i + di;
                int ck = k + dk;
                if (ci < int(pc.region_i0) || ci >= int(pc.region_i1) || ck < int(pc.region_k0) || ck >= int(pc.region_k1)) {
                    continue;
                }
                if (slots[uint(ci) + pc.grid_x * uint(ck)] == slot) {
                    target = int2(ci, ck);
                    found = true;
                }
            }
        }
    }
    if (!found) {
        InterlockedAdd(tally[ex_tally_foreign], 1u);
    }
    InterlockedAdd(tally[ex_tally_absorbed + slot], 1u);
    InterlockedAdd(absorb_counts[ex_local_cell(target)], 1u);
}
