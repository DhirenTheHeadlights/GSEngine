static const float liquid_reflection_reach = 18.0;
static const float liquid_reflection_thickness = 0.08;
static const float liquid_refraction_strength = 0.16;

int2 liquid_clamp_pixel(int2 pixel) {
    return clamp(pixel, int2(0, 0), int2(pc.extent) - 1);
}

float liquid_scene_depth(int2 pixel) {
    int2 clamped = liquid_clamp_pixel(pixel);
    return scene_depth_in[uint(clamped.x) + uint(clamped.y) * pc.stride];
}

float3 liquid_scene_color(int2 pixel) {
    return scene_color_in.Load(int3(liquid_clamp_pixel(pixel), 0)).rgb;
}

float2 liquid_pixel_uv(float2 pixel) {
    return pixel / float2(pc.extent);
}

float3 liquid_view_at(float2 uv, float depth) {
    float4 world = mul(camera_ubo.inv_view_proj, float4(uv * 2.0 - 1.0, depth, 1.0));
    world /= world.w;
    return mul(camera_ubo.view, float4(world.xyz, 1.0)).xyz;
}

float liquid_ndc_depth(float3 view_pos) {
    float4 clip = mul(camera_ubo.proj, float4(view_pos, 1.0));
    return clip.z / clip.w;
}

float liquid_view_depth(float4 inv_z, float4 inv_w, float2 uv, float depth) {
    float4 ndc = float4(uv * 2.0 - 1.0, depth, 1.0);
    return dot(inv_z, ndc) / dot(inv_w, ndc);
}

bool liquid_clip_uv(float4 clip, out float2 uv) {
    uv = float2(0.0, 0.0);
    if (clip.w <= 1.0e-4) {
        return false;
    }
    uv = clip.xy / clip.w * 0.5 + 0.5;
    return all(uv >= 0.0) && all(uv <= 1.0);
}

float3 liquid_world_direction(float3 view_dir) {
    return normalize(mul(camera_ubo.inv_view, float4(view_dir, 0.0)).xyz);
}

float3 liquid_sky(float3 world_dir) {
    float3 lookup = world_dir;
    if (lookup.y < 0.02) {
        lookup.y = 0.02;
        lookup = normalize(lookup);
    }
    return sky_view_in.SampleLevel(sky_view_sampler, sky_view_dir_to_uv(lookup), 0).rgb * atmosphere_ubo.sun_irradiance;
}

float3 liquid_ambient() {
    return liquid_sky(float3(0.0, 1.0, 0.0)) + pc.sun_color * saturate(pc.sun_direction.y) / 3.14159265;
}

float3 liquid_reflect(float3 origin, float3 normal) {
    float3 dir = reflect(normalize(origin), normal);
    float3 sky = liquid_sky(liquid_world_direction(dir));
    float4 clip_origin = mul(camera_ubo.proj, float4(origin, 1.0));
    float4 clip_dir = mul(camera_ubo.proj, float4(dir, 0.0));
    float4 inv_z = mul(camera_ubo.view[2], camera_ubo.inv_view_proj);
    float4 inv_w = mul(camera_ubo.view[3], camera_ubo.inv_view_proj);
    for (uint step = 1; step <= pc.reflection_steps; ++step) {
        float f = float(step) / float(pc.reflection_steps);
        float t = 0.03 + liquid_reflection_reach * f * f;
        float2 uv;
        if (!liquid_clip_uv(clip_origin + clip_dir * t, uv)) {
            break;
        }
        int2 pixel = int2(uv * float2(pc.extent));
        float depth = liquid_scene_depth(pixel);
        if (depth <= 0.0) {
            continue;
        }
        float gap = liquid_view_depth(inv_z, inv_w, uv, depth) - (origin.z + dir.z * t);
        if (gap > 0.0 && gap < liquid_reflection_thickness + t * 0.04) {
            float2 edge = min(uv, 1.0 - uv);
            float fade = saturate(min(edge.x, edge.y) * 10.0) * (1.0 - f);
            return lerp(sky, liquid_scene_color(pixel), fade);
        }
    }
    return sky;
}

float liquid_behind(int2 pixel, float3 surface_view, out float3 behind) {
    behind = liquid_scene_color(pixel);
    float depth = liquid_scene_depth(pixel);
    if (depth <= 0.0) {
        return 1.0e3;
    }
    return max(length(liquid_view_at(liquid_pixel_uv(float2(pixel) + 0.5), depth)) - length(surface_view), 0.0);
}

float liquid_refracted(int2 pixel, float3 surface_view, float3 view_normal, float thickness, float refractive_index, out float3 behind) {
    float depth_factor = sqrt(min(max(thickness, 0.0), 0.5) * 2.0);
    float bend = liquid_refraction_strength * depth_factor * (1.0 - 1.0 / max(refractive_index, 1.0)) * 4.0;
    int2 shifted = pixel + int2(round(float2(view_normal.x, -view_normal.y) * bend * float(pc.extent.y)));
    if (liquid_scene_depth(shifted) > liquid_ndc_depth(surface_view)) {
        return liquid_behind(pixel, surface_view, behind);
    }
    return liquid_behind(shifted, surface_view, behind);
}

float3 liquid_submerged_world(int2 pixel, float3 surface_view, float3 view_normal, float thickness, float refractive_index) {
    float depth_factor = sqrt(min(max(thickness, 0.0), 0.5) * 2.0);
    float bend = liquid_refraction_strength * depth_factor * (1.0 - 1.0 / max(refractive_index, 1.0)) * 4.0;
    int2 shifted = pixel + int2(round(float2(view_normal.x, -view_normal.y) * bend * float(pc.extent.y)));
    int2 sample_px = liquid_scene_depth(shifted) > liquid_ndc_depth(surface_view) ? pixel : shifted;
    float depth = liquid_scene_depth(sample_px);
    if (depth <= 0.0) {
        return mul(camera_ubo.inv_view, float4(surface_view, 1.0)).xyz;
    }
    float3 view_pos = liquid_view_at(liquid_pixel_uv(float2(sample_px) + 0.5), depth);
    return mul(camera_ubo.inv_view, float4(view_pos, 1.0)).xyz;
}
