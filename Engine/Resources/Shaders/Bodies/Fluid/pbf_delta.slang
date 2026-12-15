void pbf_delta(uint3 dispatch_id) {
    uint s = dispatch_id.x;
    if (s >= pbf_particle_count()) {
        return;
    }
    float h = pc.smoothing;
    float4 self = sorted_predicted[s];
    uint slot = uint(self.w);
    float rest = liquids[slot].rest_density;
    float3 pi = self.xyz;
    float lambda_i = lambdas[s];
    float reach = pbf_tensile_reach * h;
    float reference = pbf_poly6(reach * reach, h);
    pbf_neighbour_cursor cursor = pbf_neighbours_of(s, pbf_cell_of_index(cell_of[cell_particles[s]]));

    float3 delta = float3(0.0, 0.0, 0.0);
    uint t;
    while (cursor.next(t)) {
        if (t == s) {
            continue;
        }
        float4 neighbour = sorted_predicted[t];
        float3 r = pbf_separation(pi, neighbour.xyz);
        float r2 = dot(r, r);
        if (r2 >= h * h) {
            continue;
        }
        float ratio = pbf_poly6(r2, h) / reference;
        float ratio2 = ratio * ratio;
        float correction = -pc.tensile * ratio2 * ratio2 * h * h;
        uint other = uint(neighbour.w);
        if (other != slot) {
            float volume = liquids[other].particle_mass / liquids[other].rest_density;
            delta += volume * (lambda_i + lambdas[t] + correction) * pbf_spiky_gradient(r, h);
            continue;
        }
        float mass = liquids[other].particle_mass;
        delta += (mass / rest) * (lambda_i + lambdas[t] + correction) * pbf_spiky_gradient(r, h);
    }
    delta += lambda_i * fraction_gradients[s].xyz;
    if (pc.body_count > 0) {
        float3 body_delta = lambda_i * pbf_body_fraction_gradient(pi);
        delta += body_delta;
        body_deltas[s] = float4(body_delta, 0.0);
    }
    deltas[s] = float4(delta, 0.0);
}
