static const float liquid_pi = 3.14159265;

float liquid_fresnel(float cos_incident, float refractive_index) {
    float r0 = (refractive_index - 1.0) / (refractive_index + 1.0);
    r0 *= r0;
    return r0 + (1.0 - r0) * pow(saturate(1.0 - cos_incident), 5.0);
}

float3 liquid_extinction(liquid_optic optic) {
    return optic.absorption + optic.scattering;
}

float3 liquid_transmittance(liquid_optic optic, float thickness) {
    return exp(-liquid_extinction(optic) * max(thickness, 0.0));
}

float3 liquid_transmit(liquid_optic optic, float thickness, float3 behind, float3 ambient) {
    float3 extinction = liquid_extinction(optic);
    float3 transmittance = liquid_transmittance(optic, thickness);
    float3 albedo = optic.scattering / max(extinction, float3(1.0e-6));
    return behind * transmittance + ambient * albedo * (1.0 - transmittance);
}

float3 liquid_refract_offset(float3 view_normal, float refractive_index, float thickness) {
    float3 bent = refract(float3(0.0, 0.0, -1.0), view_normal, 1.0 / max(refractive_index, 1.0));
    return bent * min(thickness, 0.5);
}

float liquid_hash31(float3 p) {
    p = frac(p * 0.1031);
    p += dot(p, p.yzx + 33.33);
    return frac((p.x + p.y) * p.z);
}

float liquid_noise3(float3 p) {
    float3 i = floor(p);
    float3 f = frac(p);
    f = f * f * (3.0 - 2.0 * f);
    float n000 = liquid_hash31(i + float3(0.0, 0.0, 0.0));
    float n100 = liquid_hash31(i + float3(1.0, 0.0, 0.0));
    float n010 = liquid_hash31(i + float3(0.0, 1.0, 0.0));
    float n110 = liquid_hash31(i + float3(1.0, 1.0, 0.0));
    float n001 = liquid_hash31(i + float3(0.0, 0.0, 1.0));
    float n101 = liquid_hash31(i + float3(1.0, 0.0, 1.0));
    float n011 = liquid_hash31(i + float3(0.0, 1.0, 1.0));
    float n111 = liquid_hash31(i + float3(1.0, 1.0, 1.0));
    float nx00 = lerp(n000, n100, f.x);
    float nx10 = lerp(n010, n110, f.x);
    float nx01 = lerp(n001, n101, f.x);
    float nx11 = lerp(n011, n111, f.x);
    float nxy0 = lerp(nx00, nx10, f.y);
    float nxy1 = lerp(nx01, nx11, f.y);
    return lerp(nxy0, nxy1, f.z);
}

float liquid_foam_pattern(float3 world_pos) {
    float coarse = liquid_noise3(world_pos * 24.0);
    float fine = liquid_noise3(world_pos * 58.0 + float3(7.3, 13.1, 4.7));
    return coarse * 0.65 + fine * 0.35;
}

float liquid_caustic_layer(float2 uv) {
    float2 i = floor(uv);
    float2 f = frac(uv);
    float min_dist = 1.0;
    float second_dist = 1.0;
    for (int dy = -1; dy <= 1; ++dy) {
        for (int dx = -1; dx <= 1; ++dx) {
            float2 cell = float2(float(dx), float(dy));
            float3 seed = float3(i + cell, 1.0);
            float2 jitter = float2(liquid_hash31(seed), liquid_hash31(seed + float3(19.7, 37.3, 11.1)));
            float2 diff = cell + 0.15 + 0.7 * jitter - f;
            float d = length(diff);
            if (d < min_dist) {
                second_dist = min_dist;
                min_dist = d;
            } else if (d < second_dist) {
                second_dist = d;
            }
        }
    }
    float edge = second_dist - min_dist;
    return pow(saturate(1.0 - edge * 2.8), 3.0);
}

float liquid_caustics(float3 submerged_world, float3 sun_direction, float thickness) {
    float sun_up = saturate(sun_direction.y);
    if (sun_up <= 0.05 || thickness <= 0.005) {
        return 0.0;
    }
    float2 projected = submerged_world.xz - sun_direction.xz / max(sun_direction.y, 0.25) * submerged_world.y;
    float c1 = liquid_caustic_layer(projected * 13.0);
    float c2 = liquid_caustic_layer(projected * 21.0 + float2(3.7, -5.2));
    float pattern = saturate(c1 * 0.65 + c2 * 0.55);
    float depth_window = smoothstep(0.008, 0.055, thickness) * exp(-thickness * 1.4);
    return pattern * depth_window * sun_up;
}

float liquid_ggx_d(float ndh, float roughness) {
    float a = roughness * roughness;
    float a2 = a * a;
    float denom = ndh * ndh * (a2 - 1.0) + 1.0;
    return a2 / max(liquid_pi * denom * denom, 1.0e-6);
}

float3 liquid_shade(liquid_optic optic, float3 normal, float3 to_eye, float thickness, float3 behind, float3 reflected, float3 ambient, float3 sun_direction, float3 sun_color, float foam) {
    float cos_incident = saturate(dot(normal, to_eye));
    float fresnel = liquid_fresnel(cos_incident, optic.refractive_index);

    float3 extinction = liquid_extinction(optic);
    float3 transmittance = liquid_transmittance(optic, thickness);
    float3 albedo = optic.scattering / max(extinction, float3(1.0e-6));

    // Sun-driven subsurface / internal scattering (glows brightest through thin splashes and crests)
    float back_lit = pow(saturate(dot(-to_eye, sun_direction)), 3.0);
    float wrap_ndl = saturate(dot(normal, sun_direction) * 0.55 + 0.45);
    float thin_crest = saturate(thickness * 6.0) * exp(-thickness * 1.35);
    float sun_scatter = (0.28 + 0.52 * wrap_ndl + 1.25 * back_lit) * (0.45 + 0.85 * thin_crest);
    float3 body = behind * transmittance
        + (ambient * 0.55 + sun_color * (sun_scatter / liquid_pi)) * albedo * (1.0 - transmittance);

    // Physically-based dual-lobe GGX specular (crisp sun sparkle + broader wet sheen)
    float ndl = saturate(dot(normal, sun_direction));
    float3 half_vector = normalize(sun_direction + to_eye);
    float ndh = saturate(dot(normal, half_vector));
    float vdh = saturate(dot(to_eye, half_vector));
    float spec_fresnel = liquid_fresnel(vdh, optic.refractive_index);
    float d_sharp = liquid_ggx_d(ndh, 0.055);
    float d_sheen = liquid_ggx_d(ndh, 0.17);
    float spec_vis = 0.25 / max(cos_incident * ndl + 0.08, 0.08);
    float specular = (d_sharp * 0.35 + d_sheen * 0.14) * spec_vis * spec_fresnel * ndl;
    float3 glint_color = sun_color * min(specular, 18.0);

    float3 surface = lerp(body, reflected, fresnel) + glint_color;

    // Softly shaded, slightly cool wet foam (no double-counted sun, keeps subtle wet sparkle)
    float foam_ndl = saturate(dot(normal, sun_direction) * 0.6 + 0.4);
    float3 foam_albedo = float3(0.92, 0.96, 0.99);
    float3 foam_color = foam_albedo * (ambient * 0.38 + sun_color * (foam_ndl / liquid_pi) * 0.65)
        + glint_color * 0.22;
    return lerp(surface, foam_color, saturate(foam));
}
