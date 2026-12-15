static const float particle_smooth_falloff = 2.0;
static const float particle_fill_reaches = 0.5;
static const float particle_fill_sides = 3.0;

float particle_linear_depth(uint2 pixel, uint word) {
    if (word == 0u) {
        return 0.0;
    }
    float2 uv = (float2(pixel) + 0.5) / float2(pc.extent);
    float4 world = mul(camera_ubo.inv_view_proj, float4(uv * 2.0 - 1.0, asfloat(word & ~3u), 1.0));
    world /= world.w;
    return -mul(camera_ubo.view, float4(world.xyz, 1.0)).z;
}

float particle_reach_pixels(float distance) {
    float2 centre = mul(camera_ubo.proj, float4(0.0, 0.0, -distance, 1.0)).xw;
    float2 aside = mul(camera_ubo.proj, float4(pc.smooth_reach, 0.0, -distance, 1.0)).xw;
    return abs(aside.x / aside.y - centre.x / centre.y) * 0.5 * float(pc.extent.x);
}

float particle_smooth_at(int2 pixel) {
    return particle_in_rect(pixel) ? smooth_in[uint(pixel.x) + uint(pixel.y) * pc.stride] : 0.0;
}

float particle_covered_depth(int2 pixel) {
    if (!particle_in_rect(pixel)) {
        return 0.0;
    }
    uint word = packed[uint(pixel.x) + uint(pixel.y) * pc.stride];
    float sheet = pc.sheet != 0u ? sheet_in.Load(int3(pixel, 0)).r : 0.0;
    if (word == 0u || sheet >= asfloat(word & ~3u)) {
        return 0.0;
    }
    return particle_linear_depth(uint2(pixel), word);
}

float particle_filled_depth(int2 pixel) {
    static const int2 sides[4] = { int2(1, 0), int2(-1, 0), int2(0, 1), int2(0, -1) };
    float sum = 0.0;
    float found = 0.0;
    float nearest = 1.0e30;
    bool hit[4] = { false, false, false, false };
    for (int side = 0; side < 4; ++side) {
        for (int step = 1; step <= int(pc.smooth_taps); ++step) {
            float depth = particle_covered_depth(pixel + sides[side] * step);
            if (depth > 0.0) {
                if (float(step) <= particle_reach_pixels(depth) * particle_fill_reaches) {
                    sum += depth;
                    found += 1.0;
                    nearest = min(nearest, depth);
                    hit[side] = true;
                }
                break;
            }
        }
    }
    bool bridged = (hit[0] && hit[1]) || (hit[2] && hit[3]);
    if (found < particle_fill_sides && !bridged) {
        return 0.0;
    }
    float mean = sum / found;
    return mean - nearest > pc.smooth_depth ? 0.0 : mean;
}

void particle_smooth(uint3 dispatch_id) {
    int2 at = particle_rect_first() + int2(dispatch_id.xy);
    if (!particle_in_rect(at)) {
        return;
    }
    uint2 pixel = uint2(at);
    uint index = pixel.x + pixel.y * pc.stride;
    if (pc.mode == 0u) {
        float own = particle_covered_depth(at);
        smooth_out[index] = own > 0.0 ? own : particle_filled_depth(at);
        return;
    }
    float centre = smooth_in[index];
    if (centre <= 0.0) {
        smooth_out[index] = 0.0;
        return;
    }
    float reach = particle_reach_pixels(centre);
    int taps = clamp(int(ceil(reach)), 1, int(pc.smooth_taps));
    float stride = max(reach / float(taps), 1.0);
    int2 axis = (pc.mode & 1u) != 0u ? int2(1, 0) : int2(0, 1);
    int half_reach = max(int(round(float(taps) * stride * 0.5)), 1);
    float before = particle_smooth_at(at - axis * half_reach);
    float after = particle_smooth_at(at + axis * half_reach);
    float slope = before > 0.0 && after > 0.0 ? (after - before) / float(2 * half_reach) : 0.0;
    float sum = centre;
    float weight = 1.0;
    for (int tap = -taps; tap <= taps; ++tap) {
        if (tap == 0) {
            continue;
        }
        int offset = int(round(float(tap) * stride));
        float value = particle_smooth_at(at + axis * offset);
        if (value <= 0.0) {
            continue;
        }
        float plane = centre + slope * float(offset);
        if (value - plane > pc.smooth_depth) {
            continue;
        }
        float spatial = float(tap) / float(taps);
        float w = exp(-particle_smooth_falloff * spatial * spatial);
        sum += max(value, plane - pc.smooth_depth) * w;
        weight += w;
    }
    smooth_out[index] = sum / weight;
}
