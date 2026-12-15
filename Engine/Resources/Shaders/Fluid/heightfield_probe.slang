static const uint hf_probe_sides = 4;

int2 hf_probe_centre(heightfield_body body) {
    return int2(int((body.i0 + body.i1) / 2u), int((body.k0 + body.k1) / 2u));
}

int2 hf_probe_past(int2 at, heightfield_body cover, uint side) {
    if (side == 0u) {
        return int2(int(cover.i0) - 1, at.y);
    }
    if (side == 1u) {
        return int2(int(cover.i1), at.y);
    }
    if (side == 2u) {
        return int2(at.x, int(cover.k0) - 1);
    }
    return int2(at.x, int(cover.k1));
}

int2 hf_probe_cell(heightfield_body body, uint side) {
    return hf_probe_past(hf_probe_centre(body), body, side);
}

bool hf_probe_inside(int2 at) {
    return at.x >= 0 && at.x < int(pc.grid_x) && at.y >= 0 && at.y < int(pc.grid_z);
}

bool hf_probe_masked(int2 at, uint count, out uint by) {
    uint cell = uint(at.x) + pc.grid_x * uint(at.y);
    for (uint b = 0u; b < count; b++) {
        if (bodies[b].lift > 0.0 && hf_cover_share(bodies[b], cell, 1.0) > 0.0) {
            by = b;
            return true;
        }
    }
    by = count;
    return false;
}

bool hf_probe_enclosed(heightfield_body body, uint count) {
    for (uint side = 0u; side < hf_probe_sides; side++) {
        int2 at = hf_probe_cell(body, side);
        uint by;
        if (hf_probe_inside(at) && !hf_probe_masked(at, count, by)) {
            return false;
        }
    }
    return true;
}

bool hf_probe_sampled(heightfield_body body, uint side, uint count, bool enclosed, out int2 at) {
    at = hf_probe_cell(body, side);
    uint jumps = enclosed ? count : 0u;
    for (uint jump = 0u; jump <= jumps; jump++) {
        if (!hf_probe_inside(at)) {
            return false;
        }
        uint by;
        if (!hf_probe_masked(at, count, by)) {
            return true;
        }
        at = hf_probe_past(at, bodies[by], side);
    }
    return false;
}

void hf_probe_add(uint cell, inout uint wet, inout float surface, inout float h, inout float2 flow, inout uint slot) {
    float d = probe_column(cell);
    if (d <= pc.dry_depth) {
        return;
    }
    wet += 1u;
    surface += bed[cell] + d;
    h += d;
    flow += discharge[cell].xy / d;
    slot = min(slot, slots[cell]);
}

heightfield_probe hf_probe_of(uint b, uint count) {
    heightfield_body body = bodies[b];
    uint wet = 0u;
    float surface = 0.0;
    float h = 0.0;
    float2 flow = float2(0.0, 0.0);
    uint slot = pc.slot_count;
    bool enclosed = hf_probe_enclosed(body, count);
    for (uint side = 0u; side < hf_probe_sides; side++) {
        int2 at;
        if (hf_probe_sampled(body, side, count, enclosed, at)) {
            hf_probe_add(uint(at.x) + pc.grid_x * uint(at.y), wet, surface, h, flow, slot);
        }
    }
    heightfield_probe probe;
    probe.tick = pc.tick;
    probe.slot = slot;
    probe.lifted = lifted[b];
    if (wet > 0u) {
        probe.surface = surface / float(wet);
        probe.depth = h / float(wet);
        probe.flow_x = flow.x / float(wet);
        probe.flow_z = flow.y / float(wet);
    } else {
        int2 centre = hf_probe_centre(body);
        probe.surface = bed[uint(centre.x) + pc.grid_x * uint(centre.y)];
        probe.depth = 0.0;
        probe.flow_x = 0.0;
        probe.flow_z = 0.0;
    }
    return probe;
}
