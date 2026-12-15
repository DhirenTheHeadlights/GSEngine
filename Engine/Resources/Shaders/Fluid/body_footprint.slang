static const uint pbf_body_empty = 0;
static const uint pbf_body_prescribed = 1;
static const uint pbf_body_owned = 2;
static const uint pbf_shape_box = 0;
static const uint pbf_shape_capsule = 1;

float3 pbf_rotate(float4 q, float3 v) {
    float3 u = q.yzw;
    float s = q.x;
    return 2.0 * dot(u, v) * u + (s * s - dot(u, u)) * v + 2.0 * s * cross(u, v);
}

bool pbf_body_live(uint slot) {
    return body_state[slot].role != pbf_body_empty;
}

bool pbf_body_clip(pbf_body_state body, float3 from, float3 along, out float2 span) {
    float4 inverse = float4(body.orientation.x, -body.orientation.yzw);
    float3 origin = pbf_rotate(inverse, from - body.center);
    float3 direction = pbf_rotate(inverse, along);
    span = float2(-1.0e30, 1.0e30);
    for (uint axis = 0; axis < 3u; axis++) {
        float reach = body.half_extents[axis];
        if (abs(direction[axis]) < 1.0e-6) {
            if (abs(origin[axis]) > reach) {
                return false;
            }
            continue;
        }
        float first = (-reach - origin[axis]) / direction[axis];
        float second = (reach - origin[axis]) / direction[axis];
        span.x = max(span.x, min(first, second));
        span.y = min(span.y, max(first, second));
    }
    return span.x <= span.y;
}

float3 pbf_capsule_half_axis(float4 orientation, float3 half_extents, float radius) {
    return pbf_rotate(orientation, float3(0.0, half_extents.y - radius, 0.0));
}

float3 pbf_capsule_nearest(float3 center, float3 half_axis, float3 p) {
    float along = clamp(dot(p - center, half_axis) / max(dot(half_axis, half_axis), 1.0e-12), -1.0, 1.0);
    return center + along * half_axis;
}

float pbf_capsule_distance(float3 center, float3 half_axis, float radius, float3 p) {
    return length(p - pbf_capsule_nearest(center, half_axis, p)) - radius;
}

void pbf_span_join(float2 piece, inout float2 span) {
    span = float2(min(span.x, piece.x), max(span.y, piece.y));
}

bool pbf_capsule_span(pbf_body_state body, float2 at, out float2 span) {
    float3 half_axis = pbf_capsule_half_axis(body.orientation, body.half_extents, body.radius);
    float r2 = body.radius * body.radius;
    span = float2(1.0e30, -1.0e30);
    for (int end = -1; end <= 1; end += 2) {
        float3 tip = body.center + float(end) * half_axis;
        float2 h = at - tip.xz;
        float rest = r2 - dot(h, h);
        if (rest >= 0.0) {
            float s = sqrt(rest);
            pbf_span_join(float2(tip.y - s, tip.y + s), span);
        }
    }

    float reach = length(half_axis);
    if (reach > 1.0e-9) {
        float3 u = half_axis / reach;
        float3 w = float3(at.x, 0.0, at.y) - body.center;
        float wu = dot(w, u);
        float2 inside = float2(-1.0e30, 1.0e30);
        if (abs(u.y) < 1.0e-6) {
            if (abs(wu) > reach) {
                return span.x <= span.y;
            }
        } else {
            float first = (-reach - wu) / u.y;
            float second = (reach - wu) / u.y;
            inside = float2(min(first, second), max(first, second));
        }
        float3 dp = float3(0.0, 1.0, 0.0) - u.y * u;
        float3 wp = w - wu * u;
        float a = dot(dp, dp);
        float b = 2.0 * dot(wp, dp);
        float c = dot(wp, wp) - r2;
        if (a < 1.0e-12) {
            if (c > 0.0) {
                return span.x <= span.y;
            }
        } else {
            float disc = b * b - 4.0 * a * c;
            if (disc < 0.0) {
                return span.x <= span.y;
            }
            float root = sqrt(disc);
            inside = float2(max(inside.x, (-b - root) / (2.0 * a)), min(inside.y, (-b + root) / (2.0 * a)));
        }
        if (inside.x <= inside.y) {
            pbf_span_join(inside, span);
        }
    }
    return span.x <= span.y;
}

bool pbf_body_span(pbf_body_state body, float2 at, out float2 span) {
    if (body.shape == pbf_shape_capsule) {
        return pbf_capsule_span(body, at, span);
    }
    return pbf_body_clip(body, float3(at.x, 0.0, at.y), float3(0.0, 1.0, 0.0), span);
}

bool pbf_body_over(float2 at, float margin) {
    for (uint k = 0; k < pc.body_count; k++) {
        if (!pbf_body_live(k)) {
            continue;
        }
        pbf_body_state body = body_state[k];
        float3 ax = abs(pbf_rotate(body.orientation, float3(body.half_extents.x, 0.0, 0.0)));
        float3 ay = abs(pbf_rotate(body.orientation, float3(0.0, body.half_extents.y, 0.0)));
        float3 az = abs(pbf_rotate(body.orientation, float3(0.0, 0.0, body.half_extents.z)));
        float3 reach = ax + ay + az + margin;
        if (abs(at.x - body.center.x) <= reach.x && abs(at.y - body.center.z) <= reach.z) {
            return true;
        }
    }
    return false;
}
