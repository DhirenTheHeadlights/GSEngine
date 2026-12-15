static const uint hf_plan_corners = 8;
static const uint hf_taper_edges = 4;

float hf_covered(float cell, float from, float to) {
    return clamp(min(cell + 1.0, to) - max(cell, from), 0.0, 1.0);
}

float hf_ramp_integral(float u) {
    return u <= 0.0 ? 0.0 : u < 1.0 ? 0.5 * u * u : u - 0.5;
}

float hf_tapered(float cell, float centre, float half, float taper) {
    float low = centre - half - cell;
    float high = centre + half - cell;
    float spread = 0.5 * taper;
    return (hf_ramp_integral(high + spread) - hf_ramp_integral(high - spread) - hf_ramp_integral(low + spread) + hf_ramp_integral(low - spread)) / taper;
}

float hf_taper_edge(uint edge, float half, float taper) {
    return (edge < 2u ? -half : half) + (edge % 2u == 0u ? -0.5 : 0.5) * taper;
}

float2 hf_taper_line(uint piece, float taper) {
    if (piece == 0u) {
        return float2(0.0, 1.0 / taper);
    }
    if (piece == 1u) {
        return float2(1.0, 0.0);
    }
    return float2(1.0, -1.0 / taper);
}

uint hf_clip_side(inout float2 ring[hf_plan_corners], uint count, float2 n, float limit) {
    float2 kept[hf_plan_corners];
    uint held = 0u;
    for (uint v = 0u; v < count; v++) {
        float2 a = ring[v];
        float2 b = ring[(v + 1u) % count];
        float over_a = dot(a, n) - limit;
        float over_b = dot(b, n) - limit;
        if (over_a <= 0.0) {
            kept[held] = a;
            held += 1u;
        }
        if ((over_a <= 0.0) != (over_b <= 0.0)) {
            kept[held] = a + (b - a) * (over_a / (over_a - over_b));
            held += 1u;
        }
    }
    ring = kept;
    return held;
}

float hf_piece_integral(float2 square[4], float2 low, float2 size, float2 line_u, float2 line_v) {
    float2 ring[hf_plan_corners];
    for (uint v = 0u; v < 4u; v++) {
        ring[v] = square[v] - low;
    }
    uint count = hf_clip_side(ring, 4u, float2(-1.0, 0.0), 0.0);
    count = hf_clip_side(ring, count, float2(1.0, 0.0), size.x);
    count = hf_clip_side(ring, count, float2(0.0, -1.0), 0.0);
    count = hf_clip_side(ring, count, float2(0.0, 1.0), size.y);
    float area = 0.0;
    float along_u = 0.0;
    float along_v = 0.0;
    float along_uv = 0.0;
    for (uint v = 0u; v < count; v++) {
        float2 a = ring[v];
        float2 b = ring[(v + 1u) % count];
        float cross = a.x * b.y - b.x * a.y;
        area += cross;
        along_u += (a.x + b.x) * cross;
        along_v += (a.y + b.y) * cross;
        along_uv += (a.x * b.y + 2.0 * a.x * a.y + 2.0 * b.x * b.y + b.x * a.y) * cross;
    }
    return line_u.x * line_v.x * area / 2.0 + (line_u.x * line_v.y * along_v + line_u.y * line_v.x * along_u) / 6.0 + line_u.y * line_v.y * along_uv / 24.0;
}

float hf_tapered_cover(heightfield_body body, float i, float k) {
    float2 center = float2(body.center_x, body.center_z);
    float2 axis_u = float2(body.axis_x, body.axis_z);
    float2 axis_v = float2(-body.axis_z, body.axis_x);
    float2 corners[4] = { float2(i, k), float2(i + 1.0, k), float2(i + 1.0, k + 1.0), float2(i, k + 1.0) };
    float2 square[4];
    for (uint c = 0u; c < 4u; c++) {
        float2 offset = corners[c] - center;
        square[c] = float2(dot(offset, axis_u), dot(offset, axis_v));
    }
    float2 low = min(min(square[0], square[1]), min(square[2], square[3]));
    float2 high = max(max(square[0], square[1]), max(square[2], square[3]));
    float2 halves = float2(body.half_x, body.half_z);
    float2 flat = halves - 0.5 * body.taper;
    float2 reach = halves + 0.5 * body.taper;
    if (all(low >= -flat) && all(high <= flat)) {
        return 1.0;
    }
    if (any(high <= -reach) || any(low >= reach)) {
        return 0.0;
    }
    float share = 0.0;
    for (uint pu = 0u; pu + 1u < hf_taper_edges; pu++) {
        float u0 = hf_taper_edge(pu, body.half_x, body.taper);
        float u1 = hf_taper_edge(pu + 1u, body.half_x, body.taper);
        if (u1 <= u0 || high.x <= u0 || low.x >= u1) {
            continue;
        }
        for (uint pv = 0u; pv + 1u < hf_taper_edges; pv++) {
            float v0 = hf_taper_edge(pv, body.half_z, body.taper);
            float v1 = hf_taper_edge(pv + 1u, body.half_z, body.taper);
            if (v1 <= v0 || high.y <= v0 || low.y >= v1) {
                continue;
            }
            share += hf_piece_integral(square, float2(u0, v0), float2(u1 - u0, v1 - v0), hf_taper_line(pu, body.taper), hf_taper_line(pv, body.taper));
        }
    }
    return share;
}

float hf_cover_share(heightfield_body body, uint cell, float amount) {
    float i = float(cell % pc.grid_x);
    float k = float(cell / pc.grid_x);
    if (hf_covered(i, body.x0, body.x1) * hf_covered(k, body.z0, body.z1) == 0.0) {
        return 0.0;
    }
    if (body.axis_z == 0.0) {
        return amount * hf_tapered(i, body.center_x, body.half_x, body.taper) * hf_tapered(k, body.center_z, body.half_z, body.taper);
    }
    return amount * hf_tapered_cover(body, i, k);
}

float hf_lift_sum(uint cell, uint count) {
    float sum = 0.0;
    for (uint b = 0; b < count; b++) {
        heightfield_body body = bodies[b];
        sum += hf_cover_share(body, cell, body.lift);
    }
    return sum;
}
