void pbf_velocity(uint3 dispatch_id) {
    uint s = dispatch_id.x;
    if (s >= pbf_particle_count()) {
        return;
    }
    uint i = cell_particles[s];
    float4 self = sorted_predicted[s];
    float3 q = self.xyz;
    float3 v = (q - positions[i].xyz) / pc.dt;
    float mark = predicted[i].w;
    q.z = pbf_wrap_depth(q.z);
    velocities[i] = float4(v, 0.0);
    positions[i] = float4(q, mark);
    predicted[i] = float4(q, mark);
    sorted_predicted[s] = float4(q, self.w);
    sorted_velocities[s] = float4(v, 0.0);
    pbf_record_drift(s, q);
}
