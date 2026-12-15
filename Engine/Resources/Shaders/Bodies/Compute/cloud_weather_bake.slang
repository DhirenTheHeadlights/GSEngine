void cloud_weather_bake(uint3 dispatch_id) {
    uint3 size;
    cloud_weather_out.GetDimensions(size.x, size.y, size.z);
    if (dispatch_id.x >= size.x || dispatch_id.y >= size.y || dispatch_id.z >= size.z) {
        return;
    }

    float3 uvw = (float3(dispatch_id) + 0.5) / float3(size);

    // Macro cloud banks (tiling 2) + medium fair-weather clusters (tiling 5) for natural sky variety
    float macro = perlin_grad_3d(uvw * 2.0, 2.0) * 0.65 + worley_3d(uvw * 2.0, 2.0) * 0.35;
    float clusters = perlin_grad_3d(uvw * 5.0 + 9.3, 5.0) * 0.5 + worley_3d(uvw * 5.0 + 3.1, 5.0) * 0.5;
    float coverage_raw = macro * 0.65 + clusters * 0.35;
    float coverage = saturate(remap(coverage_raw, 0.36, 0.72, 0.0, 1.0));

    float type_tiling = 2.0;
    float cloud_type = saturate(remap(perlin_grad_3d(uvw * type_tiling + 17.31, type_tiling), 0.25, 0.75, 0.0, 1.0));

    float core_tiling = 4.0;
    float3 core_p = uvw * core_tiling + 41.7;
    float core = saturate(remap(worley_fbm(core_p, core_tiling), 0.35, 0.80, 0.0, 1.0));

    cloud_weather_out[dispatch_id] = float4(coverage, cloud_type, core * coverage, 1.0);
}
