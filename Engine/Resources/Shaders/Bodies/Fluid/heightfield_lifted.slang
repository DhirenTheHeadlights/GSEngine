groupshared float hf_lifted_lanes[hf_group_threads];

void heightfield_lifted(uint3 dispatch_id, uint group_index) {
    uint b = dispatch_id.x / hf_group_threads;
    float partial = 0.0;
    if (b < pc.body_count) {
        heightfield_body body = bodies[b];
        uint width = body.i1 - body.i0;
        uint cells = width * (body.k1 - body.k0);
        for (uint n = group_index; n < cells; n += hf_group_threads) {
            partial += hf_cover_share(body, body.i0 + n % width + pc.grid_x * (body.k0 + n / width), body.lift);
        }
    }
    hf_lifted_lanes[group_index] = partial;
    for (uint stride = hf_group_threads / 2u; stride > 0u; stride /= 2u) {
        GroupMemoryBarrierWithGroupSync();
        if (group_index < stride) {
            hf_lifted_lanes[group_index] += hf_lifted_lanes[group_index + stride];
        }
    }
    GroupMemoryBarrierWithGroupSync();
    if (group_index == 0u && b < pc.body_count) {
        lifted[b] = hf_lifted_lanes[0] * pc.cell * pc.cell;
    }
}
