static const uint pbf_commit_width = 256;

groupshared float3 gs_commit_linear[pbf_commit_width];
groupshared float3 gs_commit_angular[pbf_commit_width];

void pbf_body_commit(uint3 group_id, uint3 group_thread_id) {
    uint slot = group_id.x;
    uint tid = group_thread_id.x;
    pbf_body_state state = body_state[slot];
    if (state.role == pbf_body_empty) {
        return;
    }

    float3 linear = float3(0.0, 0.0, 0.0);
    float3 angular = float3(0.0, 0.0, 0.0);
    for (uint i = tid; i < pbf_particle_count(); i += pbf_commit_width) {
        float4 push = body_push[i];
        if (uint(push.w) != slot + 1u) {
            continue;
        }
        float3 moved = liquids[liquid_slots[i]].particle_mass * push.xyz;
        linear += moved;
        angular += cross(positions[i].xyz - state.center, moved);
    }
    gs_commit_linear[tid] = linear;
    gs_commit_angular[tid] = angular;
    GroupMemoryBarrierWithGroupSync();

    for (uint stride = pbf_commit_width / 2u; stride > 0u; stride /= 2u) {
        if (tid < stride) {
            gs_commit_linear[tid] += gs_commit_linear[tid + stride];
            gs_commit_angular[tid] += gs_commit_angular[tid + stride];
        }
        GroupMemoryBarrierWithGroupSync();
    }

    if (tid != 0u) {
        return;
    }
    float3 drag = -gs_commit_linear[0] / pc.dt;
    float3 drag_turn = -gs_commit_angular[0] / pc.dt;
    state.linear_impulse += drag;
    state.angular_impulse += drag_turn;
    if (pbf_body_solved(state)) {
        float4 step = pbf_quat_multiply(state.orientation, float4(state.previous_orientation.x, -state.previous_orientation.yzw));
        if (step.x < 0.0) {
            step = -step;
        }
        state.linear_velocity = (state.center - state.previous_center) / pc.dt + drag / state.mass;
        state.spin = 2.0 * step.yzw / pc.dt + pbf_body_inverse_inertia_apply(state, drag_turn);
    }
    body_state[slot] = state;

    pbf_body_load load;
    load.tick = pc.tick;
    load.center = state.center;
    load.orientation = state.orientation;
    load.linear_velocity = state.linear_velocity;
    load.spin = state.spin;
    load.linear_impulse = state.linear_impulse;
    load.angular_impulse = state.angular_impulse;
    body_loads[pc.body_row_base + slot] = load;
}
