struct ex_pair {
    bool judged;
    bool skipped;
    int2 cell;
    int2 outward;
    uint slot;
    uint beyond;
    int64_t gap;
    float inside;
    float outside;
    float rim_top;
    float inner_top;
    bool spent;
    uint counted;
    uint highest;
    int shallowest;
    uint fewest;
    uint fewest_cell;
    uint fewest_top;
};

void ex_border_remove(uint p) {
    uint last = control[fluid_control_count] - 1u;
    float3 q = positions[last].xyz;
    if (p != last && ex_finite(q)) {
        uint record = ex_border_words * ex_local_cell(ex_region_cell_at(q));
        uint top = border[record + ex_border_top];
        if ((border[record + ex_border_count] & ~ex_border_spent) > 0u && (top & ex_top_index_mask) == last) {
            border[record + ex_border_top] = (top & ~ex_top_index_mask) | p;
        }
    }
    ex_remove(p);
}

void ex_border_spend(int2 cell, int2 inward) {
    for (uint d = 0u; d < pc.border_cells; d++) {
        border[ex_border_words * ex_local_cell(cell + inward * int(d)) + ex_border_count] |= ex_border_spent;
    }
}

ex_pair ex_border_measure(uint local) {
    ex_pair pair;
    pair.judged = false;
    pair.skipped = false;
    pair.outward = int2(0, 0);
    pair.beyond = 0u;
    pair.gap = 0;
    pair.inside = 0.0;
    pair.outside = 0.0;
    pair.rim_top = 0.0;
    pair.inner_top = 0.0;
    pair.spent = false;
    pair.counted = 0u;
    pair.highest = 0u;
    pair.shallowest = 0x7FFFFFFF;
    pair.fewest = 0xFFFFFFFFu;
    pair.fewest_top = 0u;

    uint c = ex_basin_cell(local);
    pair.cell = int2(int(c % pc.grid_x), int(c / pc.grid_x));
    pair.fewest_cell = c;
    uint faces = 0u;
    for (uint side = 0u; side < 4u; side++) {
        if (!ex_in_region(pair.cell + rl_sides[side])) {
            faces++;
            pair.outward = rl_sides[side];
        }
    }
    pair.slot = slots[c];
    int2 beyond = pair.cell + pair.outward;
    pair.beyond = uint(beyond.x) + pc.grid_x * uint(beyond.y);
    if (faces != 1u || pair.slot >= pc.slot_count) {
        return pair;
    }

    int64_t held = 0;
    int64_t outside = 0;
    float floor_sum = 0.0;
    float outside_floor = 0.0;
    for (uint d = 0u; d < pc.border_cells; d++) {
        int2 at = pair.cell - pair.outward * int(d);
        if (!ex_in_region(at)) {
            return pair;
        }
        uint s = uint(at.x) + pc.grid_x * uint(at.y);
        int2 past = pair.cell + pair.outward * int(d + 1u);
        uint o = uint(past.x) + pc.grid_x * uint(past.y);
        if (slots[s] != pair.slot || slots[o] != pair.slot) {
            return pair;
        }
        outside += int64_t(asint(depth[o]));
        pair.shallowest = min(pair.shallowest, asint(depth[o]));
        outside_floor += bed[o];
        uint record = ex_border_words * ex_local_cell(at);
        uint word = border[record + ex_border_count];
        uint count = word & ~ex_border_spent;
        uint top = border[record + ex_border_top];
        pair.spent = pair.spent || (word & ex_border_spent) != 0u;
        held += int64_t(asint(depth[s])) + int64_t(count) * int64_t(pc.quantum);
        floor_sum += bed[s];
        pair.counted += count;
        pair.highest = max(pair.highest, top);
        pair.inner_top = count > 0u ? ex_top_height(top) : bed[s];
        if (d == 0u) {
            pair.rim_top = pair.inner_top;
        }
        if (count < pair.fewest) {
            pair.fewest = count;
            pair.fewest_cell = s;
            pair.fewest_top = top;
        }
    }

    float cells = float(pc.border_cells);
    float2 middle = float2(pc.min_x, pc.min_z) + (float2(pair.cell) + 0.5 - 0.5 * (cells - 1.0) * float2(pair.outward)) * pc.cell;
    if (pbf_body_over(middle, 0.5 * cells * pc.cell + pc.spacing)) {
        pair.skipped = true;
        return pair;
    }

    pair.gap = held - outside + int64_t(round((floor_sum - outside_floor) / pc.depth_unit));
    pair.inside = (floor_sum + float(held) * pc.depth_unit) / cells;
    pair.outside = (outside_floor + float(outside) * pc.depth_unit) / cells;
    pair.judged = true;
    return pair;
}

bool ex_border_can_leave(ex_pair pair) {
    return pair.counted > 0u;
}

bool ex_border_can_enter(ex_pair pair) {
    return pair.shallowest >= pc.quantum && control[fluid_control_count] < pc.budget;
}

void ex_border_leave(ex_pair pair) {
    ex_border_remove(pair.highest & ex_top_index_mask);
    ex_border_pool(pair.cell, pair.outward, pc.quantum);
    tally[ex_tally_crossed_out + pair.slot] += 1u;
    ex_border_spend(pair.cell, -pair.outward);
}

void ex_border_enter(ex_pair pair) {
    ex_border_pool(pair.cell, pair.outward, -pc.quantum);
    ex_append(ex_column_top(pair.fewest_cell, pair.fewest, pair.fewest_top), ex_flow(pair.beyond), pair.slot);
    tally[ex_tally_crossed_in + pair.slot] += 1u;
    ex_border_spend(pair.cell, -pair.outward);
}

void ex_border_corners() {
    uint width = ex_region_width();
    uint length = ex_region_length();
    uint corners[4] = { 0u, width - 1u, (length - 1u) * width, length * width - 1u };
    for (uint n = 0u; n < 4u; n++) {
        uint local = corners[n];
        uint c = ex_basin_cell(local);
        uint slot = slots[c];
        if (slot >= pc.slot_count) {
            continue;
        }
        uint count = border[ex_border_words * local + ex_border_count] & ~ex_border_spent;
        uint top = border[ex_border_words * local + ex_border_top];
        uint row = pc.row_base + slot;
        stats[row].corner_top_sum += count > 0u ? ex_top_height(top) : bed[c];
        stats[row].corners += 1u;
    }
}

static const int64_t ex_word_max = 0x7FFFFFFF;

int ex_narrow(int64_t value) {
    return int(clamp(value, -ex_word_max, ex_word_max));
}

int ex_follow_owed(uint slot) {
    return asint(border_follow[slot]);
}

void ex_follow_owe(uint slot, int debt) {
    border_follow[slot] = asuint(debt);
}

int ex_typical_gap(uint slot) {
    return asint(border_follow[ex_slot_capacity + slot]);
}

void ex_keep_typical_gap(uint slot, int gap) {
    border_follow[ex_slot_capacity + slot] = asuint(gap);
}

int ex_follow_settle(int debt, int crossed) {
    int64_t paid = int64_t(crossed) * int64_t(pc.quantum);
    return debt > 0 ? int(max(int64_t(debt) - paid, int64_t(0))) : debt < 0 ? int(min(int64_t(debt) + paid, int64_t(0))) : 0;
}

void exchange_border(uint3 dispatch_id) {
    if (dispatch_id.x != 0u || !fluid_region_open() || control[fluid_control_pending] != fluid_pending_none) {
        return;
    }
    float gap_sum[ex_slot_capacity];
    float pool_sum[ex_slot_capacity];
    uint judged[ex_slot_capacity];
    int left[ex_slot_capacity];
    int entered[ex_slot_capacity];
    for (uint slot = 0u; slot < ex_slot_capacity; slot++) {
        gap_sum[slot] = 0.0;
        pool_sum[slot] = 0.0;
        judged[slot] = 0u;
        left[slot] = 0;
        entered[slot] = 0;
    }

    ex_border_corners();
    uint ring = ex_ring_cells();
    for (uint r = 0u; r < ring; r++) {
        uint local = ex_ring_local(r);
        ex_pair pair = ex_border_measure(local);
        uint row = pc.row_base + pair.slot;
        if (pair.skipped) {
            stats[row].skipped += 1u;
            border_gap[local] = 0u;
            continue;
        }
        if (!pair.judged) {
            continue;
        }

        int64_t shape = pair.gap - int64_t(ex_typical_gap(pair.slot));
        int settled = asint(border_gap[local]);
        settled += (int(clamp(shape, int64_t(-pc.border_gap_limit), int64_t(pc.border_gap_limit))) - settled) / pc.border_window;
        stats[row].pairs += 1u;
        stats[row].inside_sum += pair.inside;
        stats[row].outside_sum += pair.outside;
        stats[row].worst_gap = max(stats[row].worst_gap, abs(float(pair.gap)) * pc.depth_unit / float(pc.border_cells));
        stats[row].rim_top_sum += pair.rim_top;
        stats[row].inner_top_sum += pair.inner_top;
        border_gap[local] = asuint(settled);
        gap_sum[pair.slot] += float(pair.gap);
        pool_sum[pair.slot] += pair.outside;
        judged[pair.slot] += 1u;
        if (pair.spent) {
            continue;
        }
        if (min(shape, int64_t(settled)) > int64_t(pc.border_slack) && ex_border_can_leave(pair)) {
            ex_border_leave(pair);
            left[pair.slot] += 1;
        } else if (max(shape, int64_t(settled)) < int64_t(-pc.border_slack) && ex_border_can_enter(pair)) {
            ex_border_enter(pair);
            entered[pair.slot] += 1;
        }
    }

    ex_region_tally sums = ex_region_surfaces();

    bool owing = false;
    for (uint slot = 0u; slot < pc.slot_count; slot++) {
        if (judged[slot] == 0u || sums.owned[slot] == 0u) {
            continue;
        }
        ex_keep_typical_gap(slot, ex_narrow(int64_t(round(gap_sum[slot] / float(judged[slot])))));
        float pool = pool_sum[slot] / float(judged[slot]);
        rl_keep_pool(slot, pc.min_y + pool);
        float region = ex_region_level(sums, slot, pool);
        float gap = (region - pool) / pc.depth_unit;
        stats[pc.row_base + slot].region_gap = gap * pc.depth_unit;
        float slack = float(pc.border_follow_slack);
        float excess = gap > slack ? gap - slack : gap < -slack ? gap + slack : 0.0;
        int64_t cap = min(int64_t(judged[slot]) * int64_t(pc.quantum), ex_word_max);
        int64_t step = int64_t(round(clamp(excess * float(sums.owned[slot]) / float(pc.border_follow_ticks), -float(cap), float(cap))));
        int debt = int(clamp(int64_t(ex_follow_owed(slot)) + step, -cap, cap));
        int net_left = left[slot] - entered[slot];
        debt = debt > 0 ? ex_follow_settle(debt, max(net_left, 0)) : ex_follow_settle(debt, max(-net_left, 0));
        ex_follow_owe(slot, debt);
        owing = owing || abs(debt) >= pc.quantum;
    }
    if (!owing) {
        return;
    }

    bool crossed[ex_slot_capacity];
    for (uint slot = 0u; slot < ex_slot_capacity; slot++) {
        crossed[slot] = false;
    }
    uint start = (pc.tick * ex_follow_stride) % ring;
    for (uint r = 0u; r < ring && owing; r++) {
        uint local = ex_ring_local((start + r) % ring);
        ex_pair pair = ex_border_measure(local);
        if (!pair.judged || pair.spent) {
            continue;
        }
        float typical = gap_sum[pair.slot] / float(judged[pair.slot]);
        int debt = ex_follow_owed(pair.slot);
        if (debt >= pc.quantum && float(pair.gap) > typical && ex_border_can_leave(pair)) {
            crossed[pair.slot] = true;
            ex_border_leave(pair);
            tally[ex_tally_followed_out + pair.slot] += 1u;
            ex_follow_owe(pair.slot, debt - pc.quantum);
        } else if (debt <= -pc.quantum && float(pair.gap) < typical && ex_border_can_enter(pair)) {
            crossed[pair.slot] = true;
            ex_border_enter(pair);
            tally[ex_tally_followed_in + pair.slot] += 1u;
            ex_follow_owe(pair.slot, debt + pc.quantum);
        } else {
            continue;
        }
        owing = false;
        for (uint slot = 0u; slot < pc.slot_count; slot++) {
            owing = owing || abs(ex_follow_owed(slot)) >= pc.quantum;
        }
    }
    for (uint slot = 0u; slot < pc.slot_count; slot++) {
        if (!crossed[slot] && abs(ex_follow_owed(slot)) >= pc.quantum) {
            ex_follow_owe(slot, 0);
        }
    }
}
