static const uint hf_wall = 0;
static const uint hf_inflow = 1;
static const uint hf_level = 2;
static const uint hf_unowned = 4;
static const uint hf_group_threads = 64;

struct hf_state {
    float h;
    float u;
    float v;
    float bed;
};

uint hf_cell(uint i, uint k) {
    return i + pc.grid_x * k;
}

float hf_depth_of(uint cell) {
    return float(asint(depth[cell])) * pc.depth_unit;
}

float probe_column(uint cell) {
    return hf_depth_of(cell);
}

bool hf_walled(uint a, uint b) {
    return slots[a] != slots[b];
}

void hf_offer(uint neighbour, uint current, inout uint best, inout bool keep) {
    uint owner = slots[neighbour];
    if (asint(depth[neighbour]) <= 0 || owner == hf_unowned) {
        return;
    }
    keep = keep || owner == current;
    best = min(best, owner);
}

void hf_offer_basin(uint current, inout uint best, inout bool keep) {
    keep = keep || current == 0u;
    best = 0u;
}

heightfield_face hf_closed_face(hf_state a, hf_state b) {
    heightfield_face face;
    face.mass = 0;
    face.left = 0.5 * pc.gravity * a.h * a.h;
    face.right = 0.5 * pc.gravity * b.h * b.h;
    face.tangential = 0.0;
    return face;
}

hf_state hf_load(uint cell, uint axis) {
    hf_state s;
    s.h = hf_depth_of(cell);
    s.bed = hf_floor_over(cell, pc.body_count);
    float2 q = discharge[cell].xy;
    float qn = axis == 0 ? q.x : q.y;
    float qt = axis == 0 ? q.y : q.x;
    if (s.h > pc.dry_depth) {
        s.u = qn / s.h;
        s.v = qt / s.h;
    } else {
        s.u = 0.0;
        s.v = 0.0;
    }
    return s;
}

hf_state hf_turned(hf_state s) {
    hf_state turned = s;
    turned.u = s.v;
    turned.v = s.u;
    return turned;
}

float3 hf_physical(float h, float u, float v) {
    return float3(h * u, h * u * u + 0.5 * pc.gravity * h * h, h * u * v);
}

float3 hf_hll(float hl, float ul, float vl, float hr, float ur, float vr) {
    if (hl <= pc.dry_depth && hr <= pc.dry_depth) {
        return float3(0.0, 0.0, 0.0);
    }
    float cl = sqrt(pc.gravity * hl);
    float cr = sqrt(pc.gravity * hr);
    float sl = min(ul - cl, ur - cr);
    float sr = max(ul + cl, ur + cr);
    float3 fl = hf_physical(hl, ul, vl);
    float3 fr = hf_physical(hr, ur, vr);
    float3 f;
    if (sl >= 0.0) {
        f = fl;
    } else if (sr <= 0.0) {
        f = fr;
    } else {
        float3 ql = float3(hl, hl * ul, hl * vl);
        float3 qr = float3(hr, hr * ur, hr * vr);
        f = (sr * fl - sl * fr + sl * sr * (qr - ql)) / (sr - sl);
    }
    f.z = f.x >= 0.0 ? f.x * vl : f.x * vr;
    return f;
}

int hf_quantise(float mass_flux) {
    return int(mass_flux * pc.dt / pc.cell / pc.depth_unit);
}

heightfield_face hf_interior(hf_state a, hf_state b) {
    float zf = max(a.bed, b.bed);
    float ha = max(0.0, a.h + a.bed - zf);
    float hb = max(0.0, b.h + b.bed - zf);
    float3 f = hf_hll(ha, a.u, a.v, hb, b.u, b.v);
    heightfield_face face;
    face.mass = hf_quantise(f.x);
    face.left = f.y + 0.5 * pc.gravity * (a.h * a.h - ha * ha);
    face.right = f.y + 0.5 * pc.gravity * (b.h * b.h - hb * hb);
    face.tangential = f.z;
    return face;
}

heightfield_face hf_edge(uint kind, int inflow, float level, hf_state s, bool domain_right) {
    heightfield_face face;
    float wall = 0.5 * pc.gravity * s.h * s.h;
    face.mass = 0;
    face.left = wall;
    face.right = wall;
    face.tangential = 0.0;
    if (kind == hf_inflow) {
        face.mass = domain_right ? inflow : -inflow;
        float q = float(inflow) * pc.depth_unit * pc.cell / pc.dt;
        float momentum = s.h > pc.dry_depth ? q * q / s.h + wall : 0.0;
        face.left = momentum;
        face.right = momentum;
    } else if (kind == hf_level) {
        float hg = max(level - s.bed, 0.0);
        float3 f = domain_right ? hf_hll(hg, s.u, s.v, s.h, s.u, s.v) : hf_hll(s.h, s.u, s.v, hg, s.u, s.v);
        face.mass = hf_quantise(f.x);
        face.left = f.y;
        face.right = f.y;
        face.tangential = f.z;
    }
    return face;
}

uint hf_carry(uint original, uint value) {
    return original + value < original ? 1u : 0u;
}

void hf_add_wide(uint row, uint field, uint value, uint high) {
    if (value == 0u && high == 0u) {
        return;
    }
    uint original;
    if (field == 0u) {
        InterlockedAdd(stats[row].volume_lo, value, original);
        uint carried = high + hf_carry(original, value);
        if (carried != 0u) {
            InterlockedAdd(stats[row].volume_hi, carried);
        }
    } else if (field == 1u) {
        InterlockedAdd(stats[row].inflow_lo, value, original);
        uint carried = high + hf_carry(original, value);
        if (carried != 0u) {
            InterlockedAdd(stats[row].inflow_hi, carried);
        }
    } else if (field == 2u) {
        InterlockedAdd(stats[row].outflow_lo, value, original);
        uint carried = high + hf_carry(original, value);
        if (carried != 0u) {
            InterlockedAdd(stats[row].outflow_hi, carried);
        }
    } else if (field == 3u) {
        InterlockedAdd(stats[row].precipitated_lo, value, original);
        uint carried = high + hf_carry(original, value);
        if (carried != 0u) {
            InterlockedAdd(stats[row].precipitated_hi, carried);
        }
    } else if (field == 4u) {
        InterlockedAdd(stats[row].snowfall_lo, value, original);
        uint carried = high + hf_carry(original, value);
        if (carried != 0u) {
            InterlockedAdd(stats[row].snowfall_hi, carried);
        }
    } else if (field == 5u) {
        InterlockedAdd(stats[row].evaporated_lo, value, original);
        uint carried = high + hf_carry(original, value);
        if (carried != 0u) {
            InterlockedAdd(stats[row].evaporated_hi, carried);
        }
    } else if (field == 6u) {
        InterlockedAdd(stats[row].infiltrated_lo, value, original);
        uint carried = high + hf_carry(original, value);
        if (carried != 0u) {
            InterlockedAdd(stats[row].infiltrated_hi, carried);
        }
    } else if (field == 7u) {
        InterlockedAdd(stats[row].ice_lo, value, original);
        uint carried = high + hf_carry(original, value);
        if (carried != 0u) {
            InterlockedAdd(stats[row].ice_hi, carried);
        }
    } else if (field == 8u) {
        InterlockedAdd(stats[row].snow_lo, value, original);
        uint carried = high + hf_carry(original, value);
        if (carried != 0u) {
            InterlockedAdd(stats[row].snow_hi, carried);
        }
    } else if (field == 9u) {
        InterlockedAdd(stats[row].refused_lo, value, original);
        uint carried = high + hf_carry(original, value);
        if (carried != 0u) {
            InterlockedAdd(stats[row].refused_hi, carried);
        }
    } else {
        InterlockedAdd(stats[row].overflowed_lo, value, original);
        uint carried = high + hf_carry(original, value);
        if (carried != 0u) {
            InterlockedAdd(stats[row].overflowed_hi, carried);
        }
    }
}

void hf_book_overflow(uint row, int64_t overflowed) {
    hf_add_wide(row, 10u, hf_low(overflowed), hf_high(overflowed));
}

void hf_add_wide(uint row, uint field, uint value) {
    hf_add_wide(row, field, value, 0u);
}

void hf_sum_wide(inout uint low, inout uint high, uint value) {
    low += value;
    high += low < value ? 1u : 0u;
}

int hf_freeze_of(uint slot) {
    if (slot == 0u) {
        return pc.freeze_0;
    }
    if (slot == 1u) {
        return pc.freeze_1;
    }
    if (slot == 2u) {
        return pc.freeze_2;
    }
    if (slot == 3u) {
        return pc.freeze_3;
    }
    return 0;
}

void hf_book_edge(uint cell, int into_domain) {
    uint row = pc.row_base + slots[cell];
    if (into_domain > 0) {
        hf_add_wide(row, 1u, uint(into_domain));
    } else if (into_domain < 0) {
        hf_add_wide(row, 2u, uint(-into_domain));
    }
}
