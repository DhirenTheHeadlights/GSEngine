static const float particle_splat_scale = 1.85;
static const float particle_cap_height = 0.5;
static const float particle_max_stretch = 1.35;

struct particle_footprint {
    float3 view_pos;
    float2 centre;
    float scale;
    float2 axis;
    float stretch;
    int reach;
    uint slot;
    uint foam;
};

float2 particle_pixel_of(float3 view_pos) {
    float4 clip = mul(camera_ubo.proj, float4(view_pos, 1.0));
    return (clip.xy / clip.w * 0.5 + 0.5) * float2(pc.extent);
}

bool particle_live(uint index) {
    return index < min(control[fluid_control_count], pc.budget);
}

particle_footprint particle_footprint_at(uint index) {
    particle_footprint footprint;
    footprint.view_pos = mul(camera_ubo.view, float4(positions[index].xyz, 1.0)).xyz;
    footprint.slot = liquid_slots[index] & 3u;
    footprint.centre = particle_pixel_of(footprint.view_pos);
    float extent = abs(particle_pixel_of(footprint.view_pos + float3(pc.radius * particle_splat_scale, 0.0, 0.0)).x - footprint.centre.x);
    footprint.scale = max(extent, 0.5);
    float3 view_velocity = mul(camera_ubo.view, float4(velocities[index].xyz, 0.0)).xyz;
    float2 trail = particle_pixel_of(footprint.view_pos + view_velocity * pc.streak_time) - footprint.centre;
    float trail_length = length(trail);
    footprint.axis = trail_length > 1.0e-3 ? trail / trail_length : float2(1.0, 0.0);
    footprint.stretch = min(1.0 + 0.5 * trail_length / footprint.scale, particle_max_stretch);
    footprint.reach = clamp(int(ceil(extent * footprint.stretch)), 1, int(particle_max_footprint));
    float speed_excess = saturate((length(velocities[index].xyz) - pc.foam_speed) / max(pc.foam_speed * 1.8, 1.0e-3));
    footprint.foam = uint(speed_excess * speed_excess * particle_foam_unit);
    return footprint;
}

bool particle_in_front(particle_footprint footprint) {
    return footprint.view_pos.z <= -pc.radius * 2.0;
}

int2 particle_footprint_low(particle_footprint footprint) {
    return int2(footprint.centre) - footprint.reach;
}

int2 particle_footprint_high(particle_footprint footprint) {
    return int2(footprint.centre) + footprint.reach;
}

bool particle_bin_span(particle_footprint footprint, out int2 low, out int2 high) {
    int2 first = max(particle_footprint_low(footprint), particle_rect_first());
    int2 last = min(particle_footprint_high(footprint), particle_rect_end() - 1);
    low = (first - particle_rect_first()) / int(bin_tile);
    high = (last - particle_rect_first()) / int(bin_tile);
    return all(first <= last);
}

uint particle_bin_of(int2 tile) {
    return uint(tile.y) * rect[rect_bin_word] + uint(tile.x);
}

bool particle_covers(particle_footprint footprint, int2 pixel, out uint word, out uint thickness_add) {
    word = 0u;
    thickness_add = 0u;
    float2 offset = (float2(pixel) + 0.5 - footprint.centre) / footprint.scale;
    float along = dot(offset, footprint.axis);
    float2 across = offset - along * footprint.axis;
    float spread = dot(across, across) + (along * along) / (footprint.stretch * footprint.stretch);
    if (spread > 1.0) {
        return false;
    }
    float cap = sqrt(1.0 - spread) * pc.radius;
    float4 clip = mul(camera_ubo.proj, float4(footprint.view_pos.xy, footprint.view_pos.z + cap * particle_cap_height, 1.0));
    float depth = clip.z / clip.w;
    if (depth < scene_depth_in[uint(pixel.x) + uint(pixel.y) * pc.stride]) {
        return false;
    }
    word = (asuint(depth) & ~3u) | footprint.slot;
    thickness_add = uint(2.0 * cap * pc.thickness_gain * pc.thickness_scale / (particle_splat_scale * particle_splat_scale * footprint.stretch));
    return true;
}
