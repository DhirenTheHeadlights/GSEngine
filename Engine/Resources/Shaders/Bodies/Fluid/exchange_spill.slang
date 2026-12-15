void ex_spill(uint p) {
    float4 at = positions[p];
    uint slot = liquid_slots[p];
    if (!ex_finite(at.xyz)) {
        positions[p] = float4(at.xyz, rl_staying);
        return;
    }
    int2 outward = rl_sides[rl_side_of(at.w)];
    int2 cell = ex_region_cell_at(at.xyz);
    cell.x = outward.x < 0 ? int(pc.region_i0) : outward.x > 0 ? int(pc.region_i1) - 1 : cell.x;
    cell.y = outward.y < 0 ? int(pc.region_k0) : outward.y > 0 ? int(pc.region_k1) - 1 : cell.y;
    for (uint d = 0u; d < pc.border_cells; d++) {
        int2 past = cell + outward * int(d + 1u);
        if (slots[uint(past.x) + pc.grid_x * uint(past.y)] != slot) {
            positions[p] = float4(at.xyz, rl_staying);
            return;
        }
    }
    ex_remove(p);
    ex_border_pool(cell, outward, pc.quantum);
    tally[ex_tally_spilled + slot] += 1u;
}

void exchange_spill(uint3 dispatch_id) {
    if (dispatch_id.x != 0u || !fluid_region_open() || control[fluid_control_pending] != fluid_pending_none) {
        return;
    }
    for (uint word = (control[fluid_control_count] + 31u) / 32u; word > 0u; word--) {
        uint bits = spill_bits[word - 1u];
        while (bits != 0u) {
            uint bit = firstbithigh(bits);
            bits &= ~(1u << bit);
            ex_spill((word - 1u) * 32u + bit);
        }
    }
}
