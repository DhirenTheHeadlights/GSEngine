static const float pbf_pi = 3.14159265358979;
static const uint pbf_interior_neighbours = 20;
static const uint pbf_body_neighbours = 6;
static const float pbf_tensile_reach = 0.2;
static const int pbf_collision_passes = 2;
static const float pbf_speed_sum_scale = 1000.0;
static const uint pbf_scan_width = 256;
static const float pbf_listed_overflow = -1.0;
static const float pbf_listed_margin = 1.0e-3;
static const float pbf_slip_floor = 1.0e-9;
static const uint pbf_contact_clear = 0;
static const uint pbf_contact_floor = 1;
static const uint pbf_contact_side = 2;
static const uint pbf_contact_lid = 3;
static const uint pbf_walls_periodic = 1;
static const uint pbf_walls_leaving = 2;
static const float pbf_pressed_slack = 0.05;

bool pbf_periodic() {
    return (pc.walls & pbf_walls_periodic) != 0u;
}

bool pbf_walls_leave() {
    return (pc.walls & pbf_walls_leaving) != 0u;
}

uint pbf_particle_count() {
    return control[fluid_control_count];
}

float pbf_poly6(float r2, float h) {
    float h2 = h * h;
    if (r2 >= h2) {
        return 0.0;
    }
    float d = h2 - r2;
    float h3 = h2 * h;
    return 315.0 / (64.0 * pbf_pi * h3 * h3 * h3) * d * d * d;
}

float3 pbf_spiky_gradient(float3 r, float h) {
    float l = length(r);
    if (l >= h || l < 1e-9) {
        return float3(0.0, 0.0, 0.0);
    }
    float d = h - l;
    float h3 = h * h * h;
    return -45.0 / (pbf_pi * h3 * h3) * d * d * (r / l);
}

float pbf_depth() {
    return pc.max_z - pc.min_z;
}

float3 pbf_separation(float3 a, float3 b) {
    float3 d = a - b;
    if (pbf_periodic()) {
        float depth = pbf_depth();
        d.z -= depth * round(d.z / depth);
    }
    return d;
}

float pbf_wrap_depth(float z) {
    if (!pbf_periodic()) {
        return z;
    }
    float depth = pbf_depth();
    return pc.min_z + (z - pc.min_z) - depth * floor((z - pc.min_z) / depth);
}

float3 pbf_confine(float3 p) {
    float r = pc.spacing * 0.5;
    p.x = clamp(p.x, pc.min_x + r, pc.max_x - r);
    p.y = clamp(p.y, pc.min_y + r, pc.max_y - r);
    if (!pbf_periodic()) {
        p.z = clamp(p.z, pc.min_z + r, pc.max_z - r);
    }
    return p;
}

bool pbf_beside_wall(float3 p, float reach) {
    bool across = p.x <= pc.min_x + reach || p.x >= pc.max_x - reach;
    bool along = !pbf_periodic() && (p.z <= pc.min_z + reach || p.z >= pc.max_z - reach);
    return across || along;
}

uint pbf_contact_of(float3 p) {
    float reach = pc.spacing * 0.5 + rl_contact_reach;
    if (pbf_beside_wall(p, reach)) {
        return pbf_contact_side;
    }
    if (p.y >= pc.max_y - reach) {
        return pbf_contact_lid;
    }
    if (p.y <= pc.min_y + reach) {
        return pbf_contact_floor;
    }
    return pbf_contact_clear;
}

bool pbf_sprays(float3 p, uint slot) {
    return pbf_walls_leave() && p.y > rl_pool(slot) + pc.smoothing;
}

struct pbf_held {
    float3 p;
    float mark;
};

pbf_held pbf_held_at(float3 p, float mark) {
    pbf_held held;
    held.p = p;
    held.mark = mark;
    return held;
}

float3 pbf_floor(float3 p) {
    p.y = max(p.y, pc.min_y + pc.spacing * 0.5);
    return p;
}

uint pbf_nearest_side(float3 p) {
    float4 gaps = float4(p.x - pc.min_x, pc.max_x - p.x, p.z - pc.min_z, pc.max_z - p.z);
    uint side = 0u;
    for (uint s = 1u; s < 4u; s++) {
        side = gaps[s] < gaps[side] ? s : side;
    }
    return side;
}

bool pbf_leaving_side(float3 p, uint slot, out uint side) {
    float r = pc.spacing * 0.5;
    side = 0u;
    if (pbf_sprays(p, slot)) {
        bool4 beyond = bool4(p.x < pc.min_x + r, p.x > pc.max_x - r, p.z < pc.min_z + r, p.z > pc.max_z - r);
        for (uint s = 0u; s < 4u; s++) {
            if (beyond[s]) {
                side = s;
                return true;
            }
        }
    }
    if (p.y > pc.max_y - r) {
        side = pbf_nearest_side(p);
        return true;
    }
    return false;
}

int3 pbf_cell_coord(float3 p) {
    float h = pc.smoothing;
    int3 c = int3(floor((float3(p.x, p.y, pbf_wrap_depth(p.z)) - float3(pc.min_x, pc.min_y, pc.min_z)) / h));
    c.x = clamp(c.x, 0, int(pc.grid_x) - 1);
    c.y = clamp(c.y, 0, int(pc.grid_y) - 1);
    c.z = clamp(c.z, 0, int(pc.grid_z) - 1);
    return c;
}

uint pbf_cell_index(int3 c) {
    return uint(c.x) + pc.grid_x * (uint(c.y) + pc.grid_y * uint(c.z));
}

int3 pbf_cell_of_index(uint cell) {
    uint x = cell % pc.grid_x;
    uint y = (cell / pc.grid_x) % pc.grid_y;
    uint z = cell / (pc.grid_x * pc.grid_y);
    return int3(int(x), int(y), int(z));
}

uint pbf_column_index(uint slot, uint cx, uint cz) {
    return slot * pc.grid_x * pc.grid_z + cx + pc.grid_x * cz;
}

uint pbf_cell_count() {
    return pc.grid_x * pc.grid_y * pc.grid_z;
}

bool pbf_neighbour_cell(int3 base, int k, out uint cell) {
    int3 c = base + int3(k % 3 - 1, (k / 3) % 3 - 1, k / 9 - 1);
    cell = 0;
    if (c.x < 0 || c.y < 0 || c.x >= int(pc.grid_x) || c.y >= int(pc.grid_y)) {
        return false;
    }
    if (pbf_periodic()) {
        c.z = (c.z + int(pc.grid_z)) % int(pc.grid_z);
    }
    else if (c.z < 0 || c.z >= int(pc.grid_z)) {
        return false;
    }
    cell = pbf_cell_index(c);
    return true;
}

struct pbf_neighbour_cursor {
    int3 base;
    bool use_list;
    int k;
    uint t;
    uint end;

    [mutating]
    bool next(out uint neighbour) {
        neighbour = 0;
        if (use_list) {
            if (t >= end) {
                return false;
            }
            neighbour = neighbours[t];
            t += pc.listed_stride;
            return true;
        }
        while (t >= end) {
            k++;
            if (k >= 27) {
                return false;
            }
            uint cell;
            if (!pbf_neighbour_cell(base, k, cell)) {
                continue;
            }
            t = cell_offsets[cell];
            end = t + cell_counts[cell];
        }
        neighbour = t;
        t++;
        return true;
    }
};

pbf_neighbour_cursor pbf_walk_of(int3 base) {
    pbf_neighbour_cursor cursor;
    cursor.base = base;
    cursor.use_list = false;
    cursor.k = -1;
    cursor.t = 0;
    cursor.end = 0;
    return cursor;
}

bool pbf_list_holds() {
    return 2.0 * asfloat(listing[0].drift) + pbf_listed_margin * pc.smoothing < pc.listed_skin;
}

pbf_neighbour_cursor pbf_neighbours_of(uint s, int3 base) {
    pbf_neighbour_cursor cursor = pbf_walk_of(base);
    float count = listed[s].w;
    if (count != pbf_listed_overflow) {
        cursor.use_list = true;
        cursor.t = s;
        cursor.end = s + uint(count) * pc.listed_stride;
    }
    return cursor;
}

void pbf_record_drift(uint s, float3 q) {
    uint moved = asuint(length(pbf_separation(q, listed[s].xyz)));
    uint wave_moved = WaveActiveMax(moved);
    if (WaveIsFirstLane()) {
        InterlockedMax(listing[0].drift, wave_moved);
        InterlockedMax(listing[0].drift_peak, wave_moved);
    }
}

uint pbf_field_index(int3 c) {
    c.x = clamp(c.x, 0, int(pc.field_x) - 1);
    c.y = clamp(c.y, 0, int(pc.field_y) - 1);
    if (pbf_periodic()) {
        c.z = ((c.z % int(pc.field_z)) + int(pc.field_z)) % int(pc.field_z);
    }
    else {
        c.z = clamp(c.z, 0, int(pc.field_z) - 1);
    }
    return uint(c.x) + pc.field_x * (uint(c.y) + pc.field_y * uint(c.z));
}

float pbf_field_weight(int k, float3 f) {
    float wx = (k & 1) != 0 ? f.x : 1.0 - f.x;
    float wy = (k & 2) != 0 ? f.y : 1.0 - f.y;
    float wz = (k & 4) != 0 ? f.z : 1.0 - f.z;
    return wx * wy * wz;
}

int3 pbf_field_corner(int k) {
    return int3(k & 1, (k >> 1) & 1, (k >> 2) & 1);
}

float pbf_distance(float3 p) {
    float3 g = (p - float3(pc.min_x, pc.min_y, pc.min_z)) / pc.field_cell;
    float3 lo = floor(g);
    float3 f = g - lo;
    int3 c = int3(lo);
    float value = 0.0;
    for (int k = 0; k < 8; k++) {
        value += pbf_field_weight(k, f) * boundary_distance[pbf_field_index(c + pbf_field_corner(k))];
    }
    return value;
}

float pbf_fraction(float3 p) {
    float3 g = (p - float3(pc.min_x, pc.min_y, pc.min_z)) / pc.field_cell;
    float3 lo = floor(g);
    float3 f = g - lo;
    int3 c = int3(lo);
    float value = 0.0;
    for (int k = 0; k < 8; k++) {
        value += pbf_field_weight(k, f) * boundary_fraction[pbf_field_index(c + pbf_field_corner(k))];
    }
    return pc.boundary_scale * value;
}

float3 pbf_distance_gradient(float3 p) {
    float e = pc.field_cell * 0.5;
    return float3(
        pbf_distance(p + float3(e, 0.0, 0.0)) - pbf_distance(p - float3(e, 0.0, 0.0)),
        pbf_distance(p + float3(0.0, e, 0.0)) - pbf_distance(p - float3(0.0, e, 0.0)),
        pbf_distance(p + float3(0.0, 0.0, e)) - pbf_distance(p - float3(0.0, 0.0, e))
    ) / (2.0 * e);
}

float3 pbf_fraction_gradient(float3 p) {
    float e = pc.field_cell * 0.5;
    return float3(
        pbf_fraction(p + float3(e, 0.0, 0.0)) - pbf_fraction(p - float3(e, 0.0, 0.0)),
        pbf_fraction(p + float3(0.0, e, 0.0)) - pbf_fraction(p - float3(0.0, e, 0.0)),
        pbf_fraction(p + float3(0.0, 0.0, e)) - pbf_fraction(p - float3(0.0, 0.0, e))
    ) / (2.0 * e);
}

struct pbf_body_pose {
    float3 center;
    float4 orientation;
    float3 half_extents;
    float3 velocity;
    float3 spin;
    uint shape;
    float radius;
};

pbf_body_pose pbf_body_pose_of(uint slot) {
    pbf_body_state state = body_state[slot];
    pbf_body_pose pose;
    pose.center = state.center;
    pose.orientation = state.orientation;
    pose.half_extents = state.half_extents;
    pose.velocity = state.linear_velocity;
    pose.spin = state.spin;
    pose.shape = state.shape;
    pose.radius = state.radius;
    return pose;
}

float4 pbf_quat_multiply(float4 a, float4 b) {
    return float4(a.x * b.x - dot(a.yzw, b.yzw), a.x * b.yzw + b.x * a.yzw + cross(a.yzw, b.yzw));
}

float4 pbf_quat_turn(float4 q, float3 angle) {
    float4 turn = pbf_quat_multiply(float4(0.0, angle * 0.5), q);
    return normalize(q + turn);
}

bool pbf_body_solved(pbf_body_state state) {
    return state.role == pbf_body_owned && (state.immersed == 0u || pbf_particle_count() > 0u || fluid_region_open());
}

float3 pbf_body_inverse_inertia_apply(pbf_body_state state, float3 v) {
    float4 inverse = float4(state.orientation.x, -state.orientation.yzw);
    return pbf_rotate(state.orientation, state.inverse_inertia * pbf_rotate(inverse, v));
}

float3 pbf_body_corner(pbf_body_state state, uint corner) {
    float3 side = float3((corner & 1u) != 0u ? 1.0 : -1.0, (corner & 2u) != 0u ? 1.0 : -1.0, (corner & 4u) != 0u ? 1.0 : -1.0);
    return pbf_rotate(state.orientation, side * state.half_extents);
}

float pbf_body_contact_weight(pbf_body_state state, float3 arm, float3 n) {
    float3 lever = cross(arm, n);
    return 1.0 / state.mass + dot(lever, pbf_body_inverse_inertia_apply(state, lever));
}

pbf_body_state pbf_body_shift(pbf_body_state state, float3 arm, float3 correction) {
    state.center += correction / state.mass;
    state.orientation = pbf_quat_turn(state.orientation, pbf_body_inverse_inertia_apply(state, cross(arm, correction)));
    return state;
}

float3 pbf_body_travel(pbf_body_state state, float3 point) {
    float4 inverse = float4(state.orientation.x, -state.orientation.yzw);
    float3 local = pbf_rotate(inverse, point - state.center);
    return point - (state.previous_center + pbf_rotate(state.previous_orientation, local));
}

bool pbf_body_slip(float3 travel, float3 n, out float3 along, out float reach) {
    float3 tangent = travel - dot(travel, n) * n;
    reach = length(tangent);
    along = tangent / max(reach, pbf_slip_floor);
    return reach > pbf_slip_floor;
}

float pbf_body_grip(float reach, float pressed, float weight) {
    return min(reach / weight, pc.friction * pressed);
}

float pbf_body_distance(pbf_body_pose body, float3 p) {
    if (body.shape == pbf_shape_capsule) {
        return pbf_capsule_distance(body.center, pbf_capsule_half_axis(body.orientation, body.half_extents, body.radius), body.radius, p);
    }
    float4 inverse = float4(body.orientation.x, -body.orientation.yzw);
    float3 d = abs(pbf_rotate(inverse, p - body.center)) - body.half_extents;
    return length(max(d, float3(0.0, 0.0, 0.0))) + min(max(d.x, max(d.y, d.z)), 0.0);
}

float3 pbf_body_normal(pbf_body_pose body, float3 p) {
    float e = pc.field_cell * 0.5;
    float3 n = float3(
        pbf_body_distance(body, p + float3(e, 0.0, 0.0)) - pbf_body_distance(body, p - float3(e, 0.0, 0.0)),
        pbf_body_distance(body, p + float3(0.0, e, 0.0)) - pbf_body_distance(body, p - float3(0.0, e, 0.0)),
        pbf_body_distance(body, p + float3(0.0, 0.0, e)) - pbf_body_distance(body, p - float3(0.0, 0.0, e))
    );
    float l = length(n);
    return l < 1e-9 ? float3(0.0, 1.0, 0.0) : n / l;
}

float pbf_kernel_tail(float x) {
    float x2 = x * x;
    return x * (1.0 + x2 * (-4.0 / 3.0 + x2 * (6.0 / 5.0 + x2 * (-4.0 / 7.0 + x2 / 9.0))));
}

float pbf_half_space(float d) {
    float u = max(d / pc.smoothing, 0.0);
    if (u >= 1.0) {
        return 0.0;
    }
    return 315.0 / 256.0 * (pbf_kernel_tail(1.0) - pbf_kernel_tail(u));
}

float pbf_body_fraction_at(float d) {
    float f = d >= 0.0 ? pbf_half_space(d) : 1.0 - pbf_half_space(-d);
    return pc.boundary_scale * f;
}

float pbf_body_fraction_slope(float d) {
    float u = abs(d) / pc.smoothing;
    if (u >= 1.0) {
        return 0.0;
    }
    float g = 1.0 - u * u;
    return -pc.boundary_scale * 315.0 / 256.0 * g * g * g * g / pc.smoothing;
}

float pbf_body_fraction(float3 p) {
    float value = 0.0;
    for (uint k = 0; k < pc.body_count; k++) {
        if (!pbf_body_live(k)) {
            continue;
        }
        value += pbf_body_fraction_at(pbf_body_distance(pbf_body_pose_of(k), p));
    }
    return value;
}

float3 pbf_body_fraction_gradient(float3 p) {
    float3 value = float3(0.0, 0.0, 0.0);
    for (uint k = 0; k < pc.body_count; k++) {
        if (!pbf_body_live(k)) {
            continue;
        }
        pbf_body_pose body = pbf_body_pose_of(k);
        float d = pbf_body_distance(body, p);
        value += pbf_body_fraction_slope(d) * pbf_body_normal(body, p);
    }
    return value;
}

uint pbf_nearest_body(float3 p) {
    uint nearest = 0;
    float best = pc.smoothing;
    for (uint k = 0; k < pc.body_count; k++) {
        if (!pbf_body_live(k)) {
            continue;
        }
        float d = pbf_body_distance(pbf_body_pose_of(k), p);
        if (d < best) {
            best = d;
            nearest = k + 1u;
        }
    }
    return nearest;
}

bool pbf_pressed_side(float3 pushed, float3 held, out uint side) {
    side = 0u;
    float2 moved = held.xz - pushed.xz;
    if (all(moved == float2(0.0, 0.0))) {
        return false;
    }
    float r = pc.spacing * 0.5;
    bool pressed = false;
    for (uint k = 0; k < pc.body_count && !pressed; k++) {
        if (body_state[k].role == pbf_body_prescribed) {
            pressed = pbf_body_distance(pbf_body_pose_of(k), held) < r - pbf_pressed_slack * pc.spacing;
        }
    }
    if (!pressed) {
        return false;
    }
    side = abs(moved.x) >= abs(moved.y) ? (moved.x > 0.0 ? 0u : 1u) : (moved.y > 0.0 ? 2u : 3u);
    return true;
}

pbf_held pbf_body_collide(float3 p, float mark, uint slot) {
    float r = pc.spacing * 0.5;
    for (uint k = 0; k < pc.body_count; k++) {
        if (!pbf_body_live(k)) {
            continue;
        }
        pbf_body_pose body = pbf_body_pose_of(k);
        float d = pbf_body_distance(body, p);
        if (d < r) {
            p += (r - d) * pbf_body_normal(body, p);
        }
    }
    if (rl_leaving(mark)) {
        return pbf_held_at(pbf_floor(p), mark);
    }
    if (!pbf_walls_leave()) {
        return pbf_held_at(pbf_confine(p), mark);
    }
    uint side;
    if (pbf_leaving_side(p, slot, side)) {
        return pbf_held_at(pbf_floor(p), rl_mark(side));
    }
    float3 held = pbf_confine(p);
    if (pbf_pressed_side(p, held, side)) {
        return pbf_held_at(pbf_floor(p), rl_mark(side));
    }
    return pbf_held_at(held, mark);
}

pbf_held pbf_collide(float3 p, float mark, uint slot) {
    if (rl_leaving(mark)) {
        return pbf_held_at(pbf_floor(p), mark);
    }
    uint side;
    if (pbf_walls_leave() && pbf_leaving_side(p, slot, side)) {
        return pbf_held_at(pbf_floor(p), rl_mark(side));
    }
    float r = pc.spacing * 0.5;
    for (int pass = 0; pass < pbf_collision_passes; pass++) {
        float d = pbf_distance(p);
        if (d >= r) {
            break;
        }
        float3 n = pbf_distance_gradient(p);
        float l = length(n);
        if (l < 1e-6) {
            break;
        }
        p += (r - d) * n / l;
    }
    return pbf_held_at(pbf_confine(p), mark);
}
