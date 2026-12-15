struct drop_state {
    float3 position;
    float3 velocity;
    float surface;
    bool drawn;
    bool splash;
};

uint drop_hash(uint x) {
    x ^= x >> 16;
    x *= 0x7feb352du;
    x ^= x >> 15;
    x *= 0x846ca68bu;
    x ^= x >> 16;
    return x;
}

float drop_unit(uint index, uint salt) {
    return float(drop_hash(index * 4u + salt) & 0xffffffu) / 16777216.0;
}

float sky_surface(float2 xz) {
    float2 local = (xz - pc.sky_min) / pc.sky_cell;
    if (local.x < 0.0 || local.y < 0.0 || local.x >= float(pc.sky_x) || local.y >= float(pc.sky_z)) {
        return -1.0e30;
    }
    uint2 cell = uint2(local);
    return sky_top[cell.x + cell.y * pc.sky_x];
}

float3 camera_eye() {
    return mul(camera_ubo.inv_view, float4(0.0, 0.0, 0.0, 1.0)).xyz;
}

drop_state drop_at(uint index, float3 eye) {
    float period = pc.box.y / pc.fall_speed;
    float tau = frac(pc.time / period + drop_unit(index, 3u)) * period;
    float wind_speed = length(pc.wind);
    float2 along = wind_speed > 0.0 ? pc.wind / wind_speed : float2(0.0, 0.0);
    float2 horizontal = pc.wind + along * pc.gust * (drop_unit(index, 2u) * 2.0 - 1.0);
    float2 start = float2(drop_unit(index, 0u), drop_unit(index, 1u)) * pc.box.xz;
    float2 origin = eye.xz - pc.box.xz * 0.5;
    float2 travelled = start + horizontal * tau - origin;
    float2 xz = origin + travelled - floor(travelled / pc.box.xz) * pc.box.xz;

    drop_state drop;
    drop.position = float3(xz.x, eye.y + pc.box.y * 0.5 - pc.fall_speed * tau, xz.y);
    drop.velocity = float3(horizontal.x, -pc.fall_speed, horizontal.y);
    drop.surface = sky_surface(xz);
    drop.drawn = drop.position.y > drop.surface;
    drop.splash = !drop.drawn && drop.position.y > drop.surface - pc.fall_speed * pc.splash_time;
    return drop;
}
