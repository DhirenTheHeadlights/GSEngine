static const uint hf_reduce_volume = 0;
static const uint hf_reduce_ice = 2;
static const uint hf_reduce_wet = 4;
static const uint hf_reduce_negative = 5;
static const uint hf_reduce_courant = 6;
static const uint hf_reduce_slot_fields = 7;
static const uint hf_reduce_snow = hf_unowned * hf_reduce_slot_fields;
static const uint hf_reduce_orphans = hf_reduce_snow + 2;
static const uint hf_reduce_fields = hf_reduce_orphans + 1;

groupshared uint hf_reduce_lanes[hf_reduce_fields * hf_group_threads];

uint hf_reduce_at(uint field, uint lane) {
    return field * hf_group_threads + lane;
}

void hf_reduce_put(uint field, uint lane, uint value) {
    hf_reduce_lanes[hf_reduce_at(field, lane)] = value;
}

uint hf_reduce_get(uint field, uint lane) {
    return hf_reduce_lanes[hf_reduce_at(field, lane)];
}

void hf_reduce_cell(uint c, uint group_index) {
    for (uint field = 0u; field < hf_reduce_fields; field++) {
        hf_reduce_put(field, group_index, 0u);
    }
    if (c >= pc.grid_x * pc.grid_z) {
        return;
    }
    int h = asint(depth[c]);
    uint slot = slots[c];
    hf_reduce_put(hf_reduce_snow, group_index, snow[c]);
    if (slot == hf_unowned) {
        hf_reduce_put(hf_reduce_orphans, group_index, h != 0 ? 1u : 0u);
        return;
    }
    uint base = slot * hf_reduce_slot_fields;
    hf_reduce_put(base + hf_reduce_ice, group_index, ice[c]);
    if (h < 0) {
        hf_reduce_put(base + hf_reduce_negative, group_index, 1u);
        return;
    }
    hf_reduce_put(base + hf_reduce_volume, group_index, uint(h));
    hf_reduce_put(base + hf_reduce_wet, group_index, h > 0 ? 1u : 0u);
    float d = float(h) * pc.depth_unit;
    if (d > pc.dry_depth) {
        float2 q = discharge[c].xy;
        float speed = max(abs(q.x), abs(q.y)) / d + sqrt(pc.gravity * d);
        hf_reduce_put(base + hf_reduce_courant, group_index, uint(round(speed * pc.dt / pc.cell * pc.courant_scale)));
    }
}

void hf_reduce_merge_wide(uint field, uint into, uint from) {
    uint low = hf_reduce_get(field, into);
    uint high = hf_reduce_get(field + 1u, into) + hf_reduce_get(field + 1u, from);
    hf_sum_wide(low, high, hf_reduce_get(field, from));
    hf_reduce_put(field, into, low);
    hf_reduce_put(field + 1u, into, high);
}

void hf_reduce_merge_count(uint field, uint into, uint from) {
    hf_reduce_put(field, into, hf_reduce_get(field, into) + hf_reduce_get(field, from));
}

void hf_reduce_merge(uint into, uint from) {
    for (uint slot = 0u; slot < hf_unowned; slot++) {
        uint base = slot * hf_reduce_slot_fields;
        hf_reduce_merge_wide(base + hf_reduce_volume, into, from);
        hf_reduce_merge_wide(base + hf_reduce_ice, into, from);
        hf_reduce_merge_count(base + hf_reduce_wet, into, from);
        hf_reduce_merge_count(base + hf_reduce_negative, into, from);
        hf_reduce_put(base + hf_reduce_courant, into, max(hf_reduce_get(base + hf_reduce_courant, into), hf_reduce_get(base + hf_reduce_courant, from)));
    }
    hf_reduce_merge_wide(hf_reduce_snow, into, from);
    hf_reduce_merge_count(hf_reduce_orphans, into, from);
}

void hf_reduce_publish_slot(uint slot) {
    uint base = slot * hf_reduce_slot_fields;
    uint row = pc.row_base + slot;
    hf_add_wide(row, 7u, hf_reduce_get(base + hf_reduce_ice, 0u), hf_reduce_get(base + hf_reduce_ice + 1u, 0u));
    hf_add_wide(row, 0u, hf_reduce_get(base + hf_reduce_volume, 0u), hf_reduce_get(base + hf_reduce_volume + 1u, 0u));
    uint negative = hf_reduce_get(base + hf_reduce_negative, 0u);
    if (negative != 0u) {
        InterlockedAdd(stats[row].negative, negative);
    }
    uint wet = hf_reduce_get(base + hf_reduce_wet, 0u);
    if (wet != 0u) {
        InterlockedAdd(stats[row].wet_cells, wet);
    }
    uint courant = hf_reduce_get(base + hf_reduce_courant, 0u);
    if (courant != 0u) {
        InterlockedMax(stats[row].courant, courant);
    }
}

void hf_reduce_publish_snow() {
    if (pc.water_slot != hf_unowned) {
        hf_add_wide(pc.row_base + pc.water_slot, 8u, hf_reduce_get(hf_reduce_snow, 0u), hf_reduce_get(hf_reduce_snow + 1u, 0u));
    }
    uint orphans = hf_reduce_get(hf_reduce_orphans, 0u);
    if (orphans != 0u) {
        InterlockedAdd(stats[pc.row_base].orphans, orphans);
    }
}

void heightfield_reduce(uint3 dispatch_id, uint group_index) {
    hf_reduce_cell(dispatch_id.x, group_index);
    for (uint stride = hf_group_threads / 2u; stride > 0u; stride /= 2u) {
        GroupMemoryBarrierWithGroupSync();
        if (group_index < stride) {
            hf_reduce_merge(group_index, group_index + stride);
        }
    }
    GroupMemoryBarrierWithGroupSync();
    if (group_index < hf_unowned) {
        hf_reduce_publish_slot(group_index);
    } else if (group_index == hf_unowned) {
        hf_reduce_publish_snow();
    }
}
