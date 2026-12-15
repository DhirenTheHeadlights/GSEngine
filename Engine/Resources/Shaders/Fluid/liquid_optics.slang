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

float3 liquid_shade(liquid_optic optic, float3 normal, float3 to_eye, float thickness, float3 behind, float3 reflected, float3 ambient, float3 sun_direction, float3 sun_color, float foam) {
    float cos_incident = saturate(dot(normal, to_eye));
    float fresnel = liquid_fresnel(cos_incident, optic.refractive_index);
    float3 body = liquid_transmit(optic, thickness, behind, ambient);
    float3 half_vector = normalize(sun_direction + to_eye);
    float glint = pow(saturate(dot(normal, half_vector)), 512.0) * fresnel * 8.0;
    float3 surface = lerp(body, reflected, fresnel) + sun_color * glint;
    float3 foam_color = ambient + sun_color * saturate(dot(normal, sun_direction)) / 3.14159265;
    return lerp(surface, foam_color, saturate(foam));
}
