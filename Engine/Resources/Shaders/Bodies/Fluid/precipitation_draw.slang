struct VS_OUT {
    float4 clip_pos : SV_Position;
    float2 corner : TEXCOORD0;
    float strength : TEXCOORD1;
};

static const float2 drop_corners[6] = {
    float2(0.0, 0.0), float2(1.0, 0.0), float2(1.0, 1.0),
    float2(0.0, 0.0), float2(1.0, 1.0), float2(0.0, 1.0),
};

[shader("vertex")]
VS_OUT vs_main(uint vid : SV_VertexID) {
    uint index = vid / 6u;
    float2 corner = drop_corners[vid % 6u];
    float3 eye = camera_eye();
    drop_state drop = drop_at(index, eye);

    VS_OUT output;
    output.corner = corner;
    output.strength = 0.0;
    output.clip_pos = float4(0.0, 0.0, -2.0, 1.0);
    if (!drop.drawn && !(drop.splash && pc.snow == 0u)) {
        return output;
    }

    float3 right = normalize(mul(camera_ubo.inv_view, float4(1.0, 0.0, 0.0, 0.0)).xyz);
    float3 up = normalize(mul(camera_ubo.inv_view, float4(0.0, 1.0, 0.0, 0.0)).xyz);
    float3 world;
    if (drop.drawn && pc.snow == 0u) {
        float3 axis = normalize(drop.velocity);
        float3 side = cross(axis, normalize(eye - drop.position));
        float side_length = length(side);
        side = side_length > 1.0e-4 ? side / side_length : right;
        float width = max(pc.drop_width, length(eye - drop.position) * 0.0015);
        world = drop.position - axis * pc.drop_length * corner.y + side * width * (corner.x - 0.5);
        output.strength = 0.35;
    } else if (drop.drawn) {
        float size = max(pc.drop_length, length(eye - drop.position) * 0.003);
        world = drop.position + (right * (corner.x - 0.5) + up * (corner.y - 0.5)) * size;
        output.strength = 0.85;
    } else {
        float3 at = float3(drop.position.x, drop.surface + 0.01, drop.position.z);
        world = at + (right * (corner.x - 0.5) + up * corner.y * 0.5) * pc.splash_size;
        output.strength = 0.5;
    }
    output.clip_pos = mul(camera_ubo.proj, mul(camera_ubo.view, float4(world, 1.0)));
    return output;
}

[shader("fragment")]
float4 fs_main(VS_OUT input) : SV_Target0 {
    float2 centred = input.corner * 2.0 - 1.0;
    float fade = saturate(1.0 - dot(centred, centred) * 0.5);
    return float4(pc.color, input.strength * fade);
}
