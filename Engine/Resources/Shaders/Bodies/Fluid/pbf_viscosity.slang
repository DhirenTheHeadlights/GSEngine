void pbf_viscosity(uint3 dispatch_id) {
    uint s = dispatch_id.x;
    if (s >= pbf_particle_count()) {
        return;
    }
    float h = pc.smoothing;
    uint i = cell_particles[s];
    float4 self = sorted_predicted[s];
    uint slot = uint(self.w);
    float smoothing = liquids[slot].viscosity_smoothing;
    float volume = liquids[slot].particle_mass / liquids[slot].rest_density;
    float3 pi = self.xyz;
    float3 vi = sorted_velocities[s].xyz;
    pbf_neighbour_cursor cursor = pbf_neighbours_of(s, pbf_cell_of_index(cell_of[i]));

    float3 pull = float3(0.0, 0.0, 0.0);
    uint t;
    while (cursor.next(t)) {
        float4 neighbour = sorted_predicted[t];
        if (t == s || uint(neighbour.w) != slot) {
            continue;
        }
        float3 r = pbf_separation(pi, neighbour.xyz);
        pull += volume * pbf_poly6(dot(r, r), h) * (sorted_velocities[t].xyz - vi);
    }
    pull -= pbf_fraction(pi) * vi;
    if (pc.body_count > 0) {
        float3 drag = float3(0.0, 0.0, 0.0);
        for (uint k = 0; k < pc.body_count; k++) {
            if (!pbf_body_live(k)) {
                continue;
            }
            pbf_body_pose body = pbf_body_pose_of(k);
            float3 surface = body.velocity + cross(body.spin, pi - body.center);
            drag += pbf_body_fraction_at(pbf_body_distance(body, pi)) * (surface - vi);
        }
        pull += drag;
        float4 push = body_push[i];
        body_push[i] = float4(push.xyz + smoothing * drag * pc.dt, push.w);
    }
    velocities[i] = float4(vi + smoothing * pull, 0.0);
}
