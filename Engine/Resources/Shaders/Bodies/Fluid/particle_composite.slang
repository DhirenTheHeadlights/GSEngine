static const int particle_thickness_taps = 2;
static const float particle_seam_reaches = 4.0;
static const float particle_normal_spacings = 0.55;
static const float particle_thickness_falloff = 0.5;
static const float particle_spray_spacings = 2.0;
static const float particle_gather_reaches = 0.5;
static const float particle_lone_coverage = 0.45;
static const float particle_body_coverage = 0.85;

[shader("vertex")]
screen_vs_out vs_main(uint vid : SV_VertexID) {
    return screen_pass_vertex(vid, screen_depth_far);
}

float3 particle_view_position(int2 pixel) {
    int2 clamped = liquid_clamp_pixel(pixel);
    uint index = uint(clamped.x) + uint(clamped.y) * pc.stride;
    float distance = smooth_in[index];
    float3 ray = liquid_view_at(liquid_pixel_uv(float2(clamped) + 0.5), 0.5);
    return ray * (distance / max(-ray.z, 1.0e-6));
}

bool particle_present(int2 pixel) {
    int2 clamped = liquid_clamp_pixel(pixel);
    return particle_in_rect(clamped) && smooth_in[uint(clamped.x) + uint(clamped.y) * pc.stride] > 0.0;
}

float3 particle_slope(int2 pixel, int2 step, float3 centre) {
    bool has_after = particle_present(pixel + step);
    bool has_before = particle_present(pixel - step);
    float3 after = has_after ? particle_view_position(pixel + step) - centre : float3(0.0, 0.0, 0.0);
    float3 before = has_before ? centre - particle_view_position(pixel - step) : float3(0.0, 0.0, 0.0);
    if (has_after && has_before) {
        if (abs(after.z - before.z) < pc.radius) {
            return (after + before) * 0.5;
        }
        return abs(after.z) < abs(before.z) ? after : before;
    }
    return has_after ? after : before;
}

float particle_spacing_pixels(float3 centre) {
    float4 here = mul(camera_ubo.proj, float4(centre, 1.0));
    float4 aside = mul(camera_ubo.proj, float4(centre + float3(2.0 * pc.radius, 0.0, 0.0), 1.0));
    return abs(aside.x / aside.w - here.x / here.w) * 0.5 * float(pc.extent.x);
}

float3 particle_normal_ring(int2 pixel, float3 centre, int stride) {
    float3 dx = particle_slope(pixel, int2(stride, 0), centre);
    float3 dy = particle_slope(pixel, int2(0, stride), centre);
    float3 n = cross(dy, dx);
    if (dot(n, n) < 1.0e-12) {
        return normalize(-centre);
    }
    n = normalize(n);
    return dot(n, -centre) < 0.0 ? -n : n;
}

float3 particle_normal(int2 pixel, float3 centre) {
    int stride = max(int(round(particle_spacing_pixels(centre) * particle_normal_spacings)), 1);
    float3 n_inner = particle_normal_ring(pixel, centre, stride);
    float3 n_outer = particle_normal_ring(pixel, centre, stride * 2);
    float3 blended = n_inner * 0.6 + n_outer * 0.4;
    return dot(blended, blended) > 1.0e-12 ? normalize(blended) : n_inner;
}

int2 particle_outside_cell(float3 world, float2 inside, float2 beyond) {
    bool across_x = min(inside.x, beyond.x) < min(inside.y, beyond.y);
    int2 outward = across_x ? int2(inside.x < beyond.x ? -1 : 1, 0) : int2(0, inside.y < beyond.y ? -1 : 1);
    float2 wall = lerp(pc.region_min.xz, pc.region_max.xz, max(float2(outward), 0.0));
    float2 at = float2(across_x ? wall.x : world.x, across_x ? world.z : wall.y) + float2(outward) * 0.5 * pc.cell;
    return int2(floor((at - pc.origin.xz) / pc.cell));
}

struct particle_pool {
    float seam;
    float3 normal;
};

particle_pool particle_pool_at(float3 centre, float3 view_normal) {
    float3 world = mul(camera_ubo.inv_view, float4(centre, 1.0)).xyz;
    float2 inside = world.xz - pc.region_min.xz;
    float2 beyond = pc.region_max.xz - world.xz;
    float reach = min(min(inside.x, beyond.x), min(inside.y, beyond.y));
    int2 outside = particle_outside_cell(world, inside, beyond);
    float above = world.y - pc.origin.y - surface_top(surface_cell(outside.x, outside.y));
    float level = saturate(1.0 - above / (2.0 * pc.radius));
    particle_pool pool;
    if (level == 0.0) {
        pool.seam = 0.0;
        pool.normal = normalize(view_normal);
        return pool;
    }
    float3 pool_normal = normalize(mul(camera_ubo.view, float4(surface_normal(outside), 0.0)).xyz);
    pool.seam = saturate(1.0 - reach / (particle_seam_reaches * pc.smooth_reach)) * level;
    pool.normal = normalize(lerp(view_normal, pool_normal, level));
    return pool;
}

struct particle_splat_sample {
    float thickness;
    float foam;
    float coverage;
};

particle_splat_sample particle_splat_gather(int2 pixel, float3 centre) {
    float reach_pixels = particle_spacing_pixels(centre) * pc.smooth_reach / (2.0 * pc.radius);
    int stride = max(int(round(reach_pixels * particle_gather_reaches / float(particle_thickness_taps))), 1);
    float sum = 0.0;
    float froth = 0.0;
    float found = 0.0;
    float total = 0.0;
    for (int dy = -particle_thickness_taps; dy <= particle_thickness_taps; ++dy) {
        for (int dx = -particle_thickness_taps; dx <= particle_thickness_taps; ++dx) {
            int2 at = liquid_clamp_pixel(pixel + int2(dx, dy) * stride);
            uint tap_index = uint(at.x) + uint(at.y) * pc.stride;
            uint tap = thickness[tap_index];
            float w = exp(-particle_thickness_falloff * float(dx * dx + dy * dy));
            total += w;
            if (particle_in_rect(at) && tap != 0u) {
                sum += float(tap) * w;
                froth += float(foam[tap_index]) * w;
                found += w;
            }
        }
    }
    particle_splat_sample gathered;
    gathered.thickness = found > 0.0 ? sum / (found * pc.thickness_scale) : 0.0;
    gathered.foam = found > 0.0 ? froth / (found * particle_foam_unit) : 0.0;
    gathered.coverage = found / total;
    return gathered;
}

float particle_whitewater(particle_splat_sample gathered, float path, float3 world_pos) {
    float spray = 1.0 - saturate(path / (particle_spray_spacings * 2.0 * pc.radius));
    float body = smoothstep(particle_lone_coverage, particle_body_coverage, gathered.coverage);
    float raw = saturate(gathered.foam * body * (1.0 + 0.35 * spray * body));
    float pattern = liquid_foam_pattern(world_pos);
    float lacy = smoothstep(0.18, 0.82, pattern * 0.65 + raw * 0.72);
    return min(raw * lacy, 0.68);
}

float3 particle_ripple_normal(float3 normal, float3 world_pos, float foam_amount) {
    float strength = lerp(0.014, 0.055, saturate(foam_amount * 2.5));
    float3 p = world_pos * 34.0;
    float c = liquid_noise3(p);
    float gx = liquid_noise3(p + float3(0.35, 0.0, 0.0)) - c;
    float gz = liquid_noise3(p + float3(0.0, 0.0, 0.35)) - c;
    float3 delta = float3(gx, 0.0, gz) * (strength * 4.0);
    return normalize(normal + delta - normal * dot(delta, normal));
}

float particle_liquid_path(int2 pixel, float3 centre, particle_splat_sample gathered, out float reach) {
    float splat = gathered.thickness;
    float3 unused;
    reach = liquid_behind(pixel, centre, unused);
    if (pc.sheet == 0u) {
        return min(splat, reach);
    }
    float3 dir = liquid_world_direction(normalize(centre));
    float3 from = mul(camera_ubo.inv_view, float4(centre, 1.0)).xyz;
    float2 along = float2(abs(dir.x) > 1.0e-6 ? dir.x : 1.0e-6, abs(dir.z) > 1.0e-6 ? dir.z : 1.0e-6);
    float2 walls = max((pc.region_min.xz - from.xz) / along, (pc.region_max.xz - from.xz) / along);
    float leave = max(min(walls.x, walls.y), 0.0);
    if (leave >= reach) {
        return min(splat, reach);
    }
    float3 at = from + dir * leave;
    float2 outward = walls.x < walls.y ? float2(sign(dir.x), 0.0) : float2(0.0, sign(dir.z));
    int2 beyond = int2(floor((at.xz + outward * 0.5 * pc.cell - pc.origin.xz) / pc.cell));
    uint cell = surface_cell(beyond.x, beyond.y);
    bool pooled = surface_wet(cell) && pc.origin.y + surface_top(cell) > at.y;
    return min(splat, leave) + (pooled ? reach - leave : 0.0);
}

uint particle_covering_word(int2 pixel) {
    static const int2 sides[4] = { int2(1, 0), int2(-1, 0), int2(0, 1), int2(0, -1) };
    uint word = packed[uint(pixel.x) + uint(pixel.y) * pc.stride];
    for (int step = 1; word == 0u && step <= int(pc.smooth_taps); ++step) {
        for (int side = 0; side < 4 && word == 0u; ++side) {
            int2 at = pixel + sides[side] * step;
            word = particle_in_rect(at) ? packed[uint(at.x) + uint(at.y) * pc.stride] : 0u;
        }
    }
    return word;
}

[shader("fragment")]
float4 fs_main(screen_vs_out input) : SV_Target {
    int2 pixel = int2(input.clip_pos.xy);
    if (!particle_in_rect(pixel)) {
        discard;
    }
    uint index = uint(pixel.x) + uint(pixel.y) * pc.stride;
    if (smooth_in[index] <= 0.0) {
        discard;
    }
    uint word = particle_covering_word(pixel);
    float sheet = pc.sheet != 0u ? sheet_in.Load(int3(pixel, 0)).r : 0.0;
    if (word == 0u || sheet >= asfloat(word & ~3u)) {
        discard;
    }
    liquid_optic optic = optics[pc.optic_base + (word & 3u)];
    float3 centre = particle_view_position(pixel);
    float4 clip = mul(camera_ubo.proj, float4(centre, 1.0));
    if (clip.z / clip.w < liquid_scene_depth(pixel)) {
        discard;
    }
    particle_pool pool;
    pool.seam = 0.0;
    pool.normal = particle_normal(pixel, centre);
    if (pc.sheet != 0u) {
        pool = particle_pool_at(centre, pool.normal);
    }
    float3 world_pos = mul(camera_ubo.inv_view, float4(centre, 1.0)).xyz;
    particle_splat_sample gathered = particle_splat_gather(pixel, centre);
    float3 normal = particle_ripple_normal(liquid_world_direction(pool.normal), world_pos, gathered.foam);
    float3 view_normal = normalize(mul(camera_ubo.view, float4(normal, 0.0)).xyz);
    float3 reflected = liquid_reflect(centre, view_normal);
    float3 to_eye = liquid_world_direction(normalize(-centre));
    float edge_alpha = smoothstep(0.04, 0.26, gathered.coverage);

    if (sheet > 0.0) {
        float through = float(thickness[index]) / pc.thickness_scale;
        float above = -liquid_view_at(liquid_pixel_uv(float2(pixel) + 0.5), sheet).z + centre.z;
        float ww = particle_whitewater(gathered, through, world_pos) * optic.foam;
        float3 own = liquid_shade(optic, normal, to_eye, through, float3(0.0, 0.0, 0.0), reflected, liquid_ambient(), pc.sun_direction, pc.sun_color, ww);
        float3 transmittance = liquid_transmittance(optic, through);
        float passed = dot(transmittance, float3(1.0, 1.0, 1.0)) / 3.0 * (1.0 - liquid_fresnel(saturate(dot(normal, to_eye)), optic.refractive_index));
        float opaque = max(1.0 - passed, 1.0e-4);
        return float4(own / opaque, opaque * saturate(above / (2.0 * pc.radius)) * edge_alpha);
    }

    float reach;
    float path = particle_liquid_path(pixel, centre, gathered, reach);
    float through = lerp(path, reach, pool.seam);
    float3 behind;
    liquid_refracted(pixel, centre, view_normal, through, optic.refractive_index, behind);
    float ww = particle_whitewater(gathered, path, world_pos) * optic.foam;
    float3 submerged = liquid_submerged_world(pixel, centre, view_normal, through, optic.refractive_index);
    float caustic = liquid_caustics(submerged, pc.sun_direction, through) * (1.0 - ww);
    behind += pc.sun_color * (caustic * 0.22);
    float3 color = liquid_shade(optic, normal, to_eye, through, behind, reflected, liquid_ambient(), pc.sun_direction, pc.sun_color, ww);
    return float4(color, edge_alpha);
}
