void cloud_detail_bake(uint3 dispatch_id) {
    uint3 size;
    cloud_detail_out.GetDimensions(size.x, size.y, size.z);
    if (dispatch_id.x >= size.x || dispatch_id.y >= size.y || dispatch_id.z >= size.z) {
        return;
    }

    float3 uvw = (float3(dispatch_id) + 0.5) / float3(size);
    float3 tiling = cloud_detail_tiling * cloud_detail_octave_frequencies;

    // Contrast-stretched Worley billows so the 64^3 detail volume carries full [0, 1] carving punch
    float w0 = saturate(remap(worley_3d(uvw * tiling.x, tiling.x), 0.22, 0.88, 0.0, 1.0));
    float w1 = saturate(remap(worley_3d(uvw * tiling.y, tiling.y), 0.22, 0.88, 0.0, 1.0));
    float w2 = saturate(remap(worley_3d(uvw * tiling.z, tiling.z), 0.26, 0.86, 0.0, 1.0));

    cloud_detail_out[dispatch_id] = float4(w0, w1, w2, 1.0);
}
