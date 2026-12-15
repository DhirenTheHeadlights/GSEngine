static const float particle_bounds_near = 1.0e-4;

void particle_bounds(uint3 dispatch_id) {
    if (any(dispatch_id != uint3(0u, 0u, 0u))) {
        return;
    }
    float3 low = pc.tank_min - pc.reach;
    float3 high = pc.tank_max + pc.reach;
    float2 extent = float2(pc.extent);
    float2 first = extent;
    float2 last = float2(0.0, 0.0);
    bool behind = false;
    for (uint corner = 0u; corner < 8u; corner++) {
        float3 world = float3(
            (corner & 1u) != 0u ? high.x : low.x,
            (corner & 2u) != 0u ? high.y : low.y,
            (corner & 4u) != 0u ? high.z : low.z
        );
        float4 clip = mul(camera_ubo.proj, mul(camera_ubo.view, float4(world, 1.0)));
        if (clip.w <= particle_bounds_near) {
            behind = true;
            continue;
        }
        float2 pixel = (clip.xy / clip.w * 0.5 + 0.5) * extent;
        first = min(first, pixel);
        last = max(last, pixel);
    }
    if (behind) {
        first = float2(0.0, 0.0);
        last = extent;
    }
    float margin = float(pc.margin);
    int2 begin = int2(clamp(floor(first) - margin, float2(0.0, 0.0), extent));
    int2 end = max(int2(clamp(ceil(last) + margin, float2(0.0, 0.0), extent)), begin);
    uint2 size = uint2(end - begin);
    rect[particle_rect_groups] = (size.x + pc.tile - 1u) / pc.tile;
    rect[particle_rect_groups + 1] = (size.y + pc.tile - 1u) / pc.tile;
    rect[particle_rect_groups + 2] = 1u;
    rect[particle_rect_low] = uint(begin.x);
    rect[particle_rect_low + 1] = uint(begin.y);
    rect[particle_rect_high] = uint(end.x);
    rect[particle_rect_high + 1] = uint(end.y);
    rect[rect_bin_word] = (size.x + bin_tile - 1u) / bin_tile;
    rect[rect_bin_word + 1] = (size.y + bin_tile - 1u) / bin_tile;
    rect[rect_bin_word + 2] = 1u;
}
