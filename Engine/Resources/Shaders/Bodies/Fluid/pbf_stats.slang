static const uint pbf_stats_unset_min = 0xFFFFFFFFu;
static const uint pbf_stats_slot_capacity = 4;
static const uint pbf_stats_particles = 0;
static const uint pbf_stats_leaving = 1;
static const uint pbf_stats_escaped = 2;
static const uint pbf_stats_interior = 3;
static const uint pbf_stats_density_sum = 4;
static const uint pbf_stats_density_max = 5;
static const uint pbf_stats_front = 6;
static const uint pbf_stats_penetration = 7;
static const uint pbf_stats_foreign_gap = 8;
static const uint pbf_stats_foreign_x_min = 9;
static const uint pbf_stats_foreign_x_max = 10;
static const uint pbf_stats_foreign_close = 11;
static const uint pbf_stats_body_penetration = 12;
static const uint pbf_stats_body_by_contact = 13;
static const uint pbf_stats_wall_held = pbf_stats_body_by_contact + pbf_contact_lid + 1;
static const uint pbf_stats_lid_held = pbf_stats_wall_held + 1;
static const uint pbf_stats_fields = pbf_stats_lid_held + 1;

groupshared uint pbf_stats_group[pbf_stats_slot_capacity * pbf_stats_fields];

struct pbf_stats_sample {
    bool leaving;
    bool escaped;
    bool interior;
    bool foreign_close;
    bool wall_held;
    bool lid_held;
    uint ratio;
    uint front;
    uint penetration;
    uint foreign_gap;
    uint foreign_x_min;
    uint foreign_x_max;
    uint body_overlap;
    uint contact;
};

pbf_stats_sample pbf_stats_sample_of(bool leaving, bool escaped) {
    pbf_stats_sample sample;
    sample.leaving = leaving;
    sample.escaped = escaped;
    sample.interior = false;
    sample.foreign_close = false;
    sample.wall_held = false;
    sample.lid_held = false;
    sample.ratio = 0;
    sample.front = 0;
    sample.penetration = 0;
    sample.foreign_gap = pbf_stats_unset_min;
    sample.foreign_x_min = pbf_stats_unset_min;
    sample.foreign_x_max = 0;
    sample.body_overlap = 0;
    sample.contact = pbf_contact_clear;
    return sample;
}

pbf_stats_sample pbf_stats_measure(uint i, uint slot, float3 pi) {
    pbf_stats_sample sample = pbf_stats_sample_of(false, false);
    float h = pc.smoothing;
    float rest = liquids[slot].rest_density;
    int3 base = pbf_cell_of_index(cell_of[i]);
    float density = 0.0;
    uint neighbours = 0;
    float foreign_r2 = h * h;
    bool foreign = false;
    for (int k = 0; k < 27; k++) {
        uint cell;
        if (!pbf_neighbour_cell(base, k, cell)) {
            continue;
        }
        uint start = cell_offsets[cell];
        uint end = start + cell_counts[cell];
        for (uint s = start; s < end; s++) {
            uint j = cell_particles[s];
            float3 r = pbf_separation(pi, positions[j].xyz);
            float r2 = dot(r, r);
            if (r2 >= h * h) {
                continue;
            }
            uint other = liquid_slots[j];
            if (other == slot) {
                density += liquids[other].particle_mass * pbf_poly6(r2, h);
            } else {
                density += rest * liquids[other].particle_mass / liquids[other].rest_density * pbf_poly6(r2, h);
                foreign = true;
                foreign_r2 = min(foreign_r2, r2);
            }
            if (j != i) {
                neighbours++;
            }
        }
    }

    if (foreign) {
        float gap = sqrt(foreign_r2);
        uint x = uint(round((pi.x - pc.min_x) * pc.length_scale));
        sample.foreign_gap = uint(round(gap * pc.length_scale));
        sample.foreign_x_min = x;
        sample.foreign_x_max = x;
        sample.foreign_close = gap < pc.spacing * 0.5;
    }

    density += rest * pbf_fraction(pi);
    float penetration = max(pc.spacing * 0.5 - pbf_distance(pi), 0.0);
    sample.penetration = uint(round(penetration * pc.length_scale));
    float body_overlap = 0.0;
    for (uint k = 0; k < pc.body_count; k++) {
        if (pbf_body_live(k)) {
            body_overlap = max(body_overlap, pc.spacing * 0.5 - pbf_body_distance(pbf_body_pose_of(k), pi));
        }
    }
    sample.body_overlap = uint(round(body_overlap * pc.length_scale));
    sample.contact = pbf_contact_of(pi);
    sample.wall_held = sample.contact == pbf_contact_side && pbf_sprays(pi, slot);
    sample.lid_held = pbf_walls_leave() && sample.contact == pbf_contact_lid;

    sample.ratio = uint(round(density / rest * pc.density_scale));
    sample.interior = neighbours >= pbf_interior_neighbours;
    if (neighbours >= pbf_body_neighbours) {
        sample.front = uint(round((pi.x - pc.min_x) * pc.length_scale));
    }

    int3 c = pbf_cell_coord(pi);
    uint column = pbf_column_index(slot, uint(c.x), uint(c.z));
    InterlockedMax(column_tops[column], uint(round((pi.y - pc.min_y) * pc.length_scale)) + 1u);
    return sample;
}

uint pbf_stats_at(uint slot, uint field) {
    return slot * pbf_stats_fields + field;
}

bool pbf_stats_takes_min(uint field) {
    return field == pbf_stats_foreign_gap || field == pbf_stats_foreign_x_min;
}

void pbf_stats_gather(uint slot, pbf_stats_sample sample) {
    InterlockedAdd(pbf_stats_group[pbf_stats_at(slot, pbf_stats_particles)], 1u);
    if (sample.leaving) {
        InterlockedAdd(pbf_stats_group[pbf_stats_at(slot, pbf_stats_leaving)], 1u);
        return;
    }
    if (sample.escaped) {
        InterlockedAdd(pbf_stats_group[pbf_stats_at(slot, pbf_stats_escaped)], 1u);
        return;
    }
    if (sample.interior) {
        InterlockedAdd(pbf_stats_group[pbf_stats_at(slot, pbf_stats_interior)], 1u);
        InterlockedAdd(pbf_stats_group[pbf_stats_at(slot, pbf_stats_density_sum)], sample.ratio);
    }
    InterlockedMax(pbf_stats_group[pbf_stats_at(slot, pbf_stats_density_max)], sample.ratio);
    InterlockedMax(pbf_stats_group[pbf_stats_at(slot, pbf_stats_front)], sample.front);
    InterlockedMax(pbf_stats_group[pbf_stats_at(slot, pbf_stats_penetration)], sample.penetration);
    InterlockedMin(pbf_stats_group[pbf_stats_at(slot, pbf_stats_foreign_gap)], sample.foreign_gap);
    InterlockedMin(pbf_stats_group[pbf_stats_at(slot, pbf_stats_foreign_x_min)], sample.foreign_x_min);
    InterlockedMax(pbf_stats_group[pbf_stats_at(slot, pbf_stats_foreign_x_max)], sample.foreign_x_max);
    if (sample.foreign_close) {
        InterlockedAdd(pbf_stats_group[pbf_stats_at(slot, pbf_stats_foreign_close)], 1u);
    }
    InterlockedMax(pbf_stats_group[pbf_stats_at(slot, pbf_stats_body_penetration)], sample.body_overlap);
    InterlockedMax(pbf_stats_group[pbf_stats_at(slot, pbf_stats_body_by_contact + sample.contact)], sample.body_overlap);
    if (sample.wall_held) {
        InterlockedAdd(pbf_stats_group[pbf_stats_at(slot, pbf_stats_wall_held)], 1u);
    }
    if (sample.lid_held) {
        InterlockedAdd(pbf_stats_group[pbf_stats_at(slot, pbf_stats_lid_held)], 1u);
    }
}

void pbf_stats_publish(uint slot) {
    uint row = pc.row_base + slot;
    uint particles = pbf_stats_group[pbf_stats_at(slot, pbf_stats_particles)];
    if (particles == 0u) {
        return;
    }
    InterlockedAdd(stats[row].particles, particles);
    InterlockedAdd(stats[row].leaving, pbf_stats_group[pbf_stats_at(slot, pbf_stats_leaving)]);
    InterlockedAdd(stats[row].escaped, pbf_stats_group[pbf_stats_at(slot, pbf_stats_escaped)]);
    InterlockedAdd(stats[row].interior, pbf_stats_group[pbf_stats_at(slot, pbf_stats_interior)]);
    InterlockedAdd(stats[row].density_sum, pbf_stats_group[pbf_stats_at(slot, pbf_stats_density_sum)]);
    InterlockedMax(stats[row].density_max, pbf_stats_group[pbf_stats_at(slot, pbf_stats_density_max)]);
    InterlockedMax(stats[row].front, pbf_stats_group[pbf_stats_at(slot, pbf_stats_front)]);
    InterlockedMax(stats[row].penetration, pbf_stats_group[pbf_stats_at(slot, pbf_stats_penetration)]);
    InterlockedMin(stats[row].foreign_gap, pbf_stats_group[pbf_stats_at(slot, pbf_stats_foreign_gap)]);
    InterlockedMin(stats[row].foreign_x_min, pbf_stats_group[pbf_stats_at(slot, pbf_stats_foreign_x_min)]);
    InterlockedMax(stats[row].foreign_x_max, pbf_stats_group[pbf_stats_at(slot, pbf_stats_foreign_x_max)]);
    InterlockedAdd(stats[row].foreign_close, pbf_stats_group[pbf_stats_at(slot, pbf_stats_foreign_close)]);
    InterlockedMax(stats[row].body_penetration, pbf_stats_group[pbf_stats_at(slot, pbf_stats_body_penetration)]);
    InterlockedMax(stats[row].body_penetration_clear, pbf_stats_group[pbf_stats_at(slot, pbf_stats_body_by_contact + pbf_contact_clear)]);
    InterlockedMax(stats[row].body_penetration_floor, pbf_stats_group[pbf_stats_at(slot, pbf_stats_body_by_contact + pbf_contact_floor)]);
    InterlockedMax(stats[row].body_penetration_side, pbf_stats_group[pbf_stats_at(slot, pbf_stats_body_by_contact + pbf_contact_side)]);
    InterlockedMax(stats[row].body_penetration_lid, pbf_stats_group[pbf_stats_at(slot, pbf_stats_body_by_contact + pbf_contact_lid)]);
    InterlockedAdd(stats[row].wall_held, pbf_stats_group[pbf_stats_at(slot, pbf_stats_wall_held)]);
    InterlockedAdd(stats[row].lid_held, pbf_stats_group[pbf_stats_at(slot, pbf_stats_lid_held)]);
}

void pbf_stats(uint3 dispatch_id, uint group_index) {
    if (group_index < pbf_stats_slot_capacity) {
        for (uint field = 0u; field < pbf_stats_fields; field++) {
            pbf_stats_group[pbf_stats_at(group_index, field)] = pbf_stats_takes_min(field) ? pbf_stats_unset_min : 0u;
        }
    }
    GroupMemoryBarrierWithGroupSync();

    uint i = dispatch_id.x;
    if (i < pbf_particle_count()) {
        uint slot = liquid_slots[i];
        float3 pi = positions[i].xyz;
        bool leaving = rl_leaving(positions[i].w);
        bool finite = all(!isnan(pi)) && all(!isinf(pi));
        bool inside = pi.x >= pc.min_x && pi.x <= pc.max_x && pi.y >= pc.min_y && pi.y <= pc.max_y && pi.z >= pc.min_z && pi.z <= pc.max_z;
        bool escaped = !leaving && (!finite || !inside);
        pbf_stats_sample sample = pbf_stats_sample_of(leaving, escaped);
        if (!leaving && !escaped) {
            sample = pbf_stats_measure(i, slot, pi);
        }
        pbf_stats_gather(slot, sample);
    }
    GroupMemoryBarrierWithGroupSync();

    if (group_index < pc.slot_count) {
        pbf_stats_publish(group_index);
    }
}
