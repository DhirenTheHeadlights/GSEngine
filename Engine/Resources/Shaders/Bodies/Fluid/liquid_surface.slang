static const int surface_tile_cells = 16;

static const int2 quad_corners[6] = {
    int2(0, 0), int2(1, 0), int2(1, 1),
    int2(0, 0), int2(1, 1), int2(0, 1),
};

struct VS_OUT {
    float4 clip_pos : SV_Position;
    float3 world_pos : TEXCOORD0;
    float3 world_normal : TEXCOORD1;
    float foam : TEXCOORD2;
    float ice : TEXCOORD4;
    nointerpolation uint slot : TEXCOORD3;
};

bool surface_tile_hidden(int i0, int k0) {
    float3 first = float3(float(i0 / surface_tile_cells * surface_tile_cells) - 0.5, -1.0, float(k0 / surface_tile_cells * surface_tile_cells) - 0.5) * pc.cell;
    float3 size = float3(float(surface_tile_cells + 2) * pc.cell, pc.ceiling + 2.0 * pc.cell, float(surface_tile_cells + 2) * pc.cell);
    float4x4 view_proj = mul(camera_ubo.proj, camera_ubo.view);
    float4 base = mul(view_proj, float4(pc.origin + first, 1.0));
    float4 along_x = mul(view_proj, float4(size.x, 0.0, 0.0, 0.0));
    float4 along_y = mul(view_proj, float4(0.0, size.y, 0.0, 0.0));
    float4 along_z = mul(view_proj, float4(0.0, 0.0, size.z, 0.0));
    uint outside = 31u;
    for (uint corner = 0u; corner < 8u; corner++) {
        float4 clip = base;
        if ((corner & 1u) != 0u) {
            clip += along_x;
        }
        if ((corner & 2u) != 0u) {
            clip += along_y;
        }
        if ((corner & 4u) != 0u) {
            clip += along_z;
        }
        uint planes = 0u;
        planes |= clip.x < -clip.w ? 1u : 0u;
        planes |= clip.x > clip.w ? 2u : 0u;
        planes |= clip.y < -clip.w ? 4u : 0u;
        planes |= clip.y > clip.w ? 8u : 0u;
        planes |= clip.w < 0.0 ? 16u : 0u;
        outside &= planes;
    }
    return outside != 0u;
}

[shader("vertex")]
VS_OUT vs_main(uint vid : SV_VertexID) {
    uint quad = vid / 6u;
    int2 corner = quad_corners[vid % 6u];
    int i0 = int(quad % (pc.grid_x - 1u));
    int k0 = int(quad / (pc.grid_x - 1u));

    VS_OUT output;
    output.clip_pos = float4(0.0, 0.0, -2.0, 1.0);
    output.world_pos = float3(0.0, 0.0, 0.0);
    output.world_normal = float3(0.0, 1.0, 0.0);
    output.foam = 0.0;
    output.ice = 0.0;
    output.slot = 0u;

    if (surface_tile_hidden(i0, k0)) {
        return output;
    }

    uint slot = liquid_unowned;
    for (int c = 0; c < 4; ++c) {
        int2 corner_at = int2(i0 + (c & 1), k0 + (c >> 1));
        if (surface_closed(corner_at)) {
            continue;
        }
        uint corner_cell = surface_cell(corner_at.x, corner_at.y);
        if (!surface_wet(corner_cell) || (slot != liquid_unowned && slots[corner_cell] != slot)) {
            return output;
        }
        slot = slots[corner_cell];
    }
    if (slot == liquid_unowned) {
        return output;
    }

    int2 at = int2(i0, k0) + corner;
    int2 row_mate = int2(i0 + 1 - corner.x, k0 + corner.y);
    int2 column_mate = int2(i0 + corner.x, k0 + 1 - corner.y);
    bool closed = surface_closed(at);
    bool row_closed = surface_closed(row_mate);
    bool column_closed = surface_closed(column_mate);
    int2 source = at;
    float2 plane = (float2(at) + 0.5) * pc.cell;
    if (closed) {
        source = !row_closed ? row_mate : !column_closed ? column_mate : int2(i0 + 1 - corner.x, k0 + 1 - corner.y);
        if (column_closed && !row_closed) {
            plane.x = float(i0 + 1) * pc.cell;
        }
        if (row_closed && !column_closed) {
            plane.y = float(k0 + 1) * pc.cell;
        }
    }

    uint cell = surface_cell(source.x, source.y);
    float h = surface_depth(cell);
    float top = surface_top(cell);

    float3 world = pc.origin + float3(plane.x, top, plane.y);
    output.world_pos = world;
    output.world_normal = surface_normal(source);
    float speed = length(discharge[cell].xy) / max(h, pc.film_depth);
    float frozen = max(float(asint(ice[cell])), float(asint(snow[cell])) * pc.snow_per_water) * pc.depth_unit / pc.ice_opaque;
    output.foam = saturate(speed / pc.foam_speed - 1.0);
    output.ice = saturate(frozen);
    output.slot = slot;
    output.clip_pos = mul(camera_ubo.proj, mul(camera_ubo.view, float4(world, 1.0)));
    return output;
}

[shader("fragment")]
float4 fs_main(VS_OUT input) : SV_Target0 {
    if (input.clip_pos.z < liquid_scene_depth(int2(input.clip_pos.xy))) {
        discard;
    }
    liquid_optic optic = optics[input.slot];
    float3 normal = normalize(input.world_normal);
    float3 surface_view = mul(camera_ubo.view, float4(input.world_pos, 1.0)).xyz;
    float3 view_normal = normalize(mul(camera_ubo.view, float4(normal, 0.0)).xyz);
    int2 pixel = int2(input.clip_pos.xy);

    float3 behind;
    float thickness = liquid_refracted(pixel, surface_view, view_normal, liquid_behind(pixel, surface_view, behind), optic.refractive_index, behind);
    float foam_lacy = min(input.foam * optic.foam * smoothstep(0.18, 0.82, liquid_foam_pattern(input.world_pos) * 0.65 + input.foam * 0.72), 0.72);
    float cover = max(foam_lacy, input.ice);
    float3 submerged = liquid_submerged_world(pixel, surface_view, view_normal, thickness, optic.refractive_index);
    float caustic = liquid_caustics(submerged, pc.sun_direction, thickness) * (1.0 - cover);
    behind += pc.sun_color * (caustic * 0.22);
    float3 reflected = liquid_reflect(surface_view, view_normal);
    float3 eye = mul(camera_ubo.inv_view, float4(0.0, 0.0, 0.0, 1.0)).xyz;
    float3 to_eye = normalize(eye - input.world_pos);
    float3 color = liquid_shade(optic, normal, to_eye, thickness, behind, reflected, liquid_ambient(), pc.sun_direction, pc.sun_color, cover);
    return float4(color, 1.0);
}
