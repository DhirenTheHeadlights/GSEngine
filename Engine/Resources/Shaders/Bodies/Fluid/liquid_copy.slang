void liquid_copy(uint3 dispatch_id) {
    if (any(dispatch_id.xy >= pc.extent)) {
        return;
    }
    int2 pixel = int2(dispatch_id.xy);
    color_out[pixel] = hdr_in.Load(int3(pixel, 0));
    depth_out[uint(pixel.x) + uint(pixel.y) * pc.stride] = depth_in.Load(int3(pixel, 0)).r;
}
