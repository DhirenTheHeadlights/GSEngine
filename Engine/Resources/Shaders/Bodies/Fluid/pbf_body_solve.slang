static const uint pbf_solve_width = 256;

groupshared float3 gs_solve_linear[pbf_solve_width];
groupshared float3 gs_solve_angular[pbf_solve_width];

void pbf_tank_side(float side, float3 inward, inout float gap, inout float3 n) {
    if (side < gap) {
        gap = side;
        n = inward;
    }
}

float pbf_tank_gap(float3 p, out float3 n) {
    float gap = p.y - pc.min_y;
    n = float3(0.0, 1.0, 0.0);
    pbf_tank_side(pc.max_y - p.y, float3(0.0, -1.0, 0.0), gap, n);
    pbf_tank_side(p.x - pc.min_x, float3(1.0, 0.0, 0.0), gap, n);
    pbf_tank_side(pc.max_x - p.x, float3(-1.0, 0.0, 0.0), gap, n);
    if (!pbf_periodic()) {
        pbf_tank_side(p.z - pc.min_z, float3(0.0, 0.0, 1.0), gap, n);
        pbf_tank_side(pc.max_z - p.z, float3(0.0, 0.0, -1.0), gap, n);
    }
    return gap;
}

pbf_body_state pbf_body_contact(pbf_body_state state) {
    for (uint corner = 0; corner < 8u; corner++) {
        float3 arm = pbf_body_corner(state, corner);
        float3 point = state.center + arm;
        float3 n;
        float d = pbf_tank_gap(point, n);
        float field = pbf_distance(point);
        if (field < d) {
            float3 g = pbf_distance_gradient(point);
            float l = length(g);
            if (l >= 1e-6) {
                d = field;
                n = g / l;
            }
        }
        if (d >= 0.0) {
            continue;
        }
        float pressed = -d / pbf_body_contact_weight(state, arm, n);
        state = pbf_body_shift(state, arm, pressed * n);
        float3 held = pbf_body_corner(state, corner);
        float3 slide;
        float reach;
        if (!pbf_body_slip(pbf_body_travel(state, state.center + held), n, slide, reach)) {
            continue;
        }
        float grip = pbf_body_grip(reach, pressed, pbf_body_contact_weight(state, held, slide));
        state = pbf_body_shift(state, held, -grip * slide);
    }
    return state;
}

void pbf_body_solve(uint3 group_id, uint3 group_thread_id) {
    uint slot = group_id.x;
    uint tid = group_thread_id.x;
    pbf_body_state state = body_state[slot];
    if (state.role == pbf_body_empty) {
        return;
    }

    float3 linear = float3(0.0, 0.0, 0.0);
    float3 angular = float3(0.0, 0.0, 0.0);
    for (uint i = tid; i < pbf_particle_count(); i += pbf_solve_width) {
        float4 push = body_push[i];
        if (uint(push.w) != slot + 1u) {
            continue;
        }
        float3 moved = liquids[liquid_slots[i]].particle_mass * push.xyz;
        linear += moved;
        angular += cross(predicted[i].xyz - state.center, moved);
        body_push[i] = float4(0.0, 0.0, 0.0, push.w);
    }
    gs_solve_linear[tid] = linear;
    gs_solve_angular[tid] = angular;
    GroupMemoryBarrierWithGroupSync();

    for (uint stride = pbf_solve_width / 2u; stride > 0u; stride /= 2u) {
        if (tid < stride) {
            gs_solve_linear[tid] += gs_solve_linear[tid + stride];
            gs_solve_angular[tid] += gs_solve_angular[tid + stride];
        }
        GroupMemoryBarrierWithGroupSync();
    }

    if (tid != 0u) {
        return;
    }
    state.linear_impulse -= gs_solve_linear[0] / pc.dt;
    state.angular_impulse -= gs_solve_angular[0] / pc.dt;
    if (pbf_body_solved(state)) {
        state.center -= pc.body_relaxation * gs_solve_linear[0] / state.mass;
        state.orientation = pbf_quat_turn(state.orientation, -pc.body_relaxation * pbf_body_inverse_inertia_apply(state, gs_solve_angular[0]));
        state = pbf_body_contact(state);
    }
    body_state[slot] = state;
}
