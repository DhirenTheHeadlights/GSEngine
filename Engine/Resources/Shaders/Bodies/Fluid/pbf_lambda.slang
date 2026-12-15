void pbf_lambda(uint3 dispatch_id) {
    uint s = dispatch_id.x;
    if (s >= pbf_particle_count()) {
        return;
    }
    float h = pc.smoothing;
    float4 self = sorted_predicted[s];
    uint slot = uint(self.w);
    float rest = liquids[slot].rest_density;
    float3 pi = self.xyz;
    pbf_neighbour_cursor cursor = pbf_neighbours_of(s, pbf_cell_of_index(cell_of[cell_particles[s]]));

    float density = 0.0;
    float3 gradient_self = float3(0.0, 0.0, 0.0);
    float gradient_others = 0.0;
    uint t;
    while (cursor.next(t)) {
        float4 neighbour = sorted_predicted[t];
        float3 r = pbf_separation(pi, neighbour.xyz);
        float r2 = dot(r, r);
        if (r2 >= h * h) {
            continue;
        }
        uint other = uint(neighbour.w);
        if (other != slot) {
            float volume = liquids[other].particle_mass / liquids[other].rest_density;
            density += rest * volume * pbf_poly6(r2, h);
            float3 g = volume * pbf_spiky_gradient(r, h);
            gradient_self += g;
            gradient_others += dot(g, g);
            continue;
        }
        float mass = liquids[other].particle_mass;
        density += mass * pbf_poly6(r2, h);
        if (t != s) {
            float3 g = (mass / rest) * pbf_spiky_gradient(r, h);
            gradient_self += g;
            gradient_others += dot(g, g);
        }
    }

    density += rest * pbf_fraction(pi);
    float3 fraction_gradient = pbf_fraction_gradient(pi);
    fraction_gradients[s] = float4(fraction_gradient, 0.0);
    gradient_self += fraction_gradient;
    if (pc.body_count > 0) {
        density += rest * pbf_body_fraction(pi);
        gradient_self += pbf_body_fraction_gradient(pi);
    }

    float constraint = density / rest - 1.0;
    float lambda = 0.0;
    if (constraint > 0.0) {
        lambda = -constraint / (gradient_others + dot(gradient_self, gradient_self) + pc.relaxation / (h * h));
    }
    lambdas[s] = lambda;
}
