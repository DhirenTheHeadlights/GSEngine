float ex_above_bodies(float2 at, float y) {
    for (uint k = 0; k < pc.body_count; k++) {
        float2 span;
        if (pbf_body_live(k) && body_state[k].shape == pbf_shape_box && pbf_body_span(body_state[k], at, span) && y >= span.x) {
            y += span.y - span.x;
        }
    }
    return y;
}

float3 ex_beside_capsules(float3 p) {
    float clear = 0.5 * pc.spacing;
    for (uint k = 0; k < pc.body_count; k++) {
        if (!pbf_body_live(k) || body_state[k].shape != pbf_shape_capsule) {
            continue;
        }
        pbf_body_state body = body_state[k];
        float3 half_axis = pbf_capsule_half_axis(body.orientation, body.half_extents, body.radius);
        if (pbf_capsule_distance(body.center, half_axis, body.radius, p) >= clear) {
            continue;
        }
        float3 axis = pbf_capsule_nearest(body.center, half_axis, p);
        float2 out_of = p.xz - axis.xz;
        float reach = length(out_of);
        float2 direction = reach > 1.0e-9 ? out_of / reach : float2(1.0, 0.0);
        float rise = p.y - axis.y;
        float wide = body.radius + clear;
        p.xz = axis.xz + direction * sqrt(max(wide * wide - rise * rise, 0.0));
    }
    return p;
}

void exchange_emit(uint3 dispatch_id) {
    uint local = dispatch_id.x;
    if (control[fluid_control_pending] != fluid_pending_emit || local >= ex_region_cells()) {
        return;
    }
    uint c = ex_basin_cell(local);
    uint base = offsets[local];
    uint n = offsets[local + 1u] - base;
    int h = asint(depth[c]);
    float2 u = ex_flow(c);
    depth[c] = asuint(h - int(n) * pc.quantum);
    discharge[c] = float2(0.0, 0.0);

    uint per_layer = pc.layer * pc.layer;
    for (uint p = 0u; p < n; p++) {
        float2 at = ex_lattice(c, p);
        float y = ex_above_bodies(at, pc.min_y + bed[c] + pc.spacing * (float(p / per_layer) + 0.5));
        positions[base + p] = float4(ex_beside_capsules(float3(at.x, y, at.y)), 0.0);
        velocities[base + p] = float4(u.x, 0.0, u.y, 0.0);
        liquid_slots[base + p] = slots[c];
    }
}
