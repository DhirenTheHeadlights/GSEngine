void cloud_shape_bake(uint3 dispatch_id) {
    uint3 size;
    cloud_shape_out.GetDimensions(size.x, size.y, size.z);
    if (dispatch_id.x >= size.x || dispatch_id.y >= size.y || dispatch_id.z >= size.z) {
        return;
    }

    float3 uvw = (float3(dispatch_id) + 0.5) / float3(size);

    // Sweeping cohesive Perlin FBM mass (prevents isolated popcorn balls)
    float perlin = perlin_grad_3d(uvw * 2.0, 2.0) * 0.55
                 + perlin_grad_3d(uvw * 4.0, 4.0) * 0.30
                 + perlin_grad_3d(uvw * 8.0, 8.0) * 0.15;
    perlin = saturate(remap(perlin, 0.25, 0.78, 0.0, 1.0));

    // Full-contrast multi-octave Worley billows for rounded cauliflower domes
    float worley_low = saturate(remap(worley_3d(uvw * 4.0, 4.0), 0.20, 0.90, 0.0, 1.0));
    float worley_mid = saturate(remap(worley_3d(uvw * 8.0, 8.0), 0.20, 0.90, 0.0, 1.0));
    float worley_high = saturate(remap(worley_3d(uvw * 16.0, 16.0), 0.25, 0.88, 0.0, 1.0));
    float worley = worley_low * 0.625 + worley_mid * 0.25 + worley_high * 0.125;

    // Combine Perlin continuity with Worley billowing
    float billow = saturate(lerp(perlin, worley, 0.35));
    cloud_shape_out[dispatch_id] = float4(billow, worley, 0.0, 0.0);
}
