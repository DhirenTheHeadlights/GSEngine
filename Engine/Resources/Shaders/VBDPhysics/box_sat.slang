static const float SAT_AXIS_RELATIVE_TOLERANCE = 0.95;
static const float SAT_AXIS_ABSOLUTE_TOLERANCE = 0.01;
static const uint sat_axis_face = 0;
static const uint sat_axis_cross = 1;

struct SatResult {
    bool valid;
    float3 normal;
    float separation;
    bool is_speculative;
};

struct SatAxisChoice {
    float3 axis;
    float overlap;
    float extent_scale;
    uint source;
    bool valid;
};

float projected_radius(float3 axis, float3 he, float3 axes[3]) {
    float radius = 0.0;
    for (int i = 0; i < 3; i++) {
        radius += abs(dot(axis, axes[i]) * he[i]);
    }
    return radius;
}

bool should_replace_sat_choice(SatAxisChoice best, float overlap, float extent_scale) {
    if (!best.valid) {
        return true;
    }

    if (overlap >= best.overlap) {
        return false;
    }

    float replace_threshold =
        best.overlap * SAT_AXIS_RELATIVE_TOLERANCE -
        SAT_AXIS_ABSOLUTE_TOLERANCE * max(extent_scale, 1e-3);

    return overlap < replace_threshold;
}

void update_sat_choice(inout SatAxisChoice best, float3 axis, float overlap, uint source, float extent_scale) {
    if (should_replace_sat_choice(best, overlap, extent_scale)) {
        best.axis = axis;
        best.overlap = overlap;
        best.extent_scale = extent_scale;
        best.source = source;
        best.valid = true;
    }
}

SatAxisChoice prefer_face_sat_axis(SatAxisChoice best, SatAxisChoice best_face) {
    if (!best.valid || best.source != sat_axis_cross || !best_face.valid) {
        return best;
    }

    float cross_replace_threshold =
        best_face.overlap * SAT_AXIS_RELATIVE_TOLERANCE -
        SAT_AXIS_ABSOLUTE_TOLERANCE * max(best_face.extent_scale, 1e-3);

    if (best.overlap >= cross_replace_threshold) {
        return best_face;
    }

    return best;
}

SatResult sat_speculative(
    float3 center_a, float3 he_a, float3 axes_a[3],
    float3 center_b, float3 he_b, float3 axes_b[3],
    float speculative_margin
) {
    SatResult result;
    result.valid = false;
    result.is_speculative = false;
    result.normal = float3(0, 0, 0);
    result.separation = 0.0;

    SatAxisChoice best_axis;
    best_axis.axis = float3(0, 0, 0);
    best_axis.overlap = 0.0;
    best_axis.extent_scale = 0.0;
    best_axis.source = sat_axis_face;
    best_axis.valid = false;

    SatAxisChoice best_face_axis = best_axis;
    bool all_positive = true;

    for (int i = 0; i < 3; i++) {
        float3 axis = axes_a[i];
        float axis_len = length(axis);
        if (axis_len >= 1e-6) {
            axis /= axis_len;

            float r1 = projected_radius(axis, he_a, axes_a);
            float r2 = projected_radius(axis, he_b, axes_b);
            float dist = abs(dot(axis, center_a - center_b));
            float overlap = r1 + r2 - dist;

            if (overlap < -speculative_margin) return result;
            if (overlap <= 0.0) all_positive = false;

            update_sat_choice(best_axis, axis, overlap, sat_axis_face, he_a[i]);
            update_sat_choice(best_face_axis, axis, overlap, sat_axis_face, he_a[i]);
        }
    }

    for (int i = 0; i < 3; i++) {
        float3 axis = axes_b[i];
        float axis_len = length(axis);
        if (axis_len >= 1e-6) {
            axis /= axis_len;

            float r1 = projected_radius(axis, he_a, axes_a);
            float r2 = projected_radius(axis, he_b, axes_b);
            float dist = abs(dot(axis, center_a - center_b));
            float overlap = r1 + r2 - dist;

            if (overlap < -speculative_margin) return result;
            if (overlap <= 0.0) all_positive = false;

            update_sat_choice(best_axis, axis, overlap, sat_axis_face, he_b[i]);
            update_sat_choice(best_face_axis, axis, overlap, sat_axis_face, he_b[i]);
        }
    }

    for (int i = 0; i < 3; i++) {
        for (int j = 0; j < 3; j++) {
            float3 axis = cross(axes_a[i], axes_b[j]);
            float axis_len = length(axis);
            if (axis_len < 1e-6) continue;
            axis /= axis_len;

            float r1 = projected_radius(axis, he_a, axes_a);
            float r2 = projected_radius(axis, he_b, axes_b);
            float dist = abs(dot(axis, center_a - center_b));
            float overlap = r1 + r2 - dist;

            if (overlap < -speculative_margin) return result;
            if (overlap <= 0.0) all_positive = false;

            update_sat_choice(best_axis, axis, overlap, sat_axis_cross, 0.0);
        }
    }

    best_axis = prefer_face_sat_axis(best_axis, best_face_axis);
    if (!best_axis.valid) {
        return result;
    }

    if (dot(best_axis.axis, center_b - center_a) < 0.0) {
        best_axis.axis = -best_axis.axis;
    }

    result.valid = true;
    result.normal = best_axis.axis;
    result.separation = best_axis.overlap;
    result.is_speculative = !all_positive;
    return result;
}
