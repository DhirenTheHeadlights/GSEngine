bool ex_in_body(float3 at) {
    for (uint k = 0; k < pc.body_count; k++) {
        float2 span;
        if (pbf_body_live(k) && pbf_body_span(body_state[k], at.xz, span) && at.y >= span.x - 0.5 * pc.spacing && at.y <= span.y + 0.5 * pc.spacing) {
            return true;
        }
    }
    return false;
}

void exchange_condense(uint3 dispatch_id) {
    if (dispatch_id.x != 0u || !fluid_region_open() || control[fluid_control_pending] != fluid_pending_none) {
        return;
    }
    uint cells = ex_region_cells();
    for (uint local = 0u; local < cells; local++) {
        uint c = ex_basin_cell(local);
        uint slot = slots[c];
        if (!ex_condenses(c) || slot >= pc.slot_count || control[fluid_control_count] >= pc.budget) {
            continue;
        }
        uint record = ex_border_words * local;
        uint word = border[record + ex_border_count];
        if ((word & ex_border_spent) != 0u) {
            continue;
        }
        float3 at = ex_column_top(c, word, border[record + ex_border_top]);
        if (ex_in_body(at)) {
            continue;
        }
        depth[c] = asuint(asint(depth[c]) - pc.quantum);
        ex_append(at, float2(0.0, 0.0), slot);
        tally[ex_tally_emitted + slot] += 1u;
    }
}
