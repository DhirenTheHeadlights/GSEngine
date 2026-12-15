void pbf_body_axes(pbf_body_state state, out float3 axes[3]) {
    axes[0] = pbf_rotate(state.orientation, float3(1.0, 0.0, 0.0));
    axes[1] = pbf_rotate(state.orientation, float3(0.0, 1.0, 0.0));
    axes[2] = pbf_rotate(state.orientation, float3(0.0, 0.0, 1.0));
}

float pbf_pair_weight(pbf_body_state body, bool body_free, pbf_body_state other, bool other_free, float3 point, float3 direction) {
    float weight = 0.0;
    if (body_free) {
        weight += pbf_body_contact_weight(body, point - body.center, direction);
    }
    if (other_free) {
        weight += pbf_body_contact_weight(other, point - other.center, direction);
    }
    return weight;
}

void pbf_pair_react(inout pbf_body_state state, float3 point, float3 correction) {
    state.linear_impulse += correction / pc.dt;
    state.angular_impulse += cross(point - state.center, correction) / pc.dt;
}

void pbf_pair_shift(inout pbf_body_state body, bool body_free, inout pbf_body_state other, bool other_free, float3 point, float3 correction) {
    if (body_free) {
        body = pbf_body_shift(body, point - body.center, correction);
    }
    else if (body.role == pbf_body_prescribed) {
        pbf_pair_react(body, point, correction);
    }
    if (other_free) {
        other = pbf_body_shift(other, point - other.center, -correction);
    }
    else if (other.role == pbf_body_prescribed) {
        pbf_pair_react(other, point, -correction);
    }
}

void pbf_body_press(inout pbf_body_state body, inout pbf_body_state other, float3 n) {
    bool body_free = pbf_body_solved(body);
    bool other_free = pbf_body_solved(other);
    for (uint axis = 0; axis < 3u; axis++) {
        uint far = 1u << axis;
        for (uint corner = 0; corner < 8u; corner++) {
            if ((corner & far) != 0u) {
                continue;
            }
            float3 start = pbf_body_corner(body, corner);
            float3 from = body.center + start;
            float3 along = pbf_body_corner(body, corner | far) - start;
            float2 span;
            if (!pbf_body_clip(other, from, along, span)) {
                continue;
            }
            float entry = max(span.x, 0.0);
            float leave = min(span.y, 1.0);
            if (entry > leave) {
                continue;
            }
            float3 point = from + along * (0.5 * (entry + leave));
            float3 other_axes[3];
            pbf_body_axes(other, other_axes);
            float depth = projected_radius(n, other.half_extents, other_axes) - dot(point - other.center, n);
            if (depth <= 0.0) {
                continue;
            }
            float pressed = depth / pbf_pair_weight(body, body_free, other, other_free, point, n);
            pbf_pair_shift(body, body_free, other, other_free, point, pressed * n);
            float3 slide;
            float reach;
            if (!pbf_body_slip(pbf_body_travel(body, point) - pbf_body_travel(other, point), n, slide, reach)) {
                continue;
            }
            float grip = pbf_body_grip(reach, pressed, pbf_pair_weight(body, body_free, other, other_free, point, slide));
            pbf_pair_shift(body, body_free, other, other_free, point, -grip * slide);
        }
    }
}

void pbf_body_pairs(uint3 dispatch_id) {
    if (dispatch_id.x != 0u) {
        return;
    }
    for (uint first = 0; first + 1u < pc.body_count; first++) {
        for (uint second = first + 1u; second < pc.body_count; second++) {
            pbf_body_state a = body_state[first];
            pbf_body_state b = body_state[second];
            if (a.role == pbf_body_empty || b.role == pbf_body_empty || a.shape != pbf_shape_box || b.shape != pbf_shape_box) {
                continue;
            }
            if (!pbf_body_solved(a) && !pbf_body_solved(b)) {
                continue;
            }
            float3 apart = b.center - a.center;
            float reach = length(a.half_extents) + length(b.half_extents);
            if (dot(apart, apart) > reach * reach) {
                continue;
            }
            float3 axes_a[3];
            float3 axes_b[3];
            pbf_body_axes(a, axes_a);
            pbf_body_axes(b, axes_b);
            SatResult sat = sat_speculative(a.center, a.half_extents, axes_a, b.center, b.half_extents, axes_b, 0.0);
            if (!sat.valid || sat.is_speculative) {
                continue;
            }
            pbf_body_press(a, b, -sat.normal);
            pbf_body_press(b, a, sat.normal);
            body_state[first] = a;
            body_state[second] = b;
        }
    }
}
