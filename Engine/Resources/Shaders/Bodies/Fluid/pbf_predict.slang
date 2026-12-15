void pbf_predict(uint3 dispatch_id) {
    uint i = dispatch_id.x;
    if (i >= pbf_particle_count()) {
        return;
    }
    float4 v = velocities[i];
    v.y += pc.gravity * pc.dt;
    float4 at = positions[i];
    uint slot = liquid_slots[i];
    pbf_held q = pbf_collide(at.xyz + v.xyz * pc.dt, at.w, slot);
    if (pc.body_count > 0) {
        pbf_held pushed = pbf_body_collide(q.p, q.mark, slot);
        body_push[i] = float4(pushed.p - q.p, float(pbf_nearest_body(pushed.p)));
        q = pushed;
    }
    velocities[i] = v;
    predicted[i] = float4(q.p, q.mark);
    uint cell = pbf_cell_index(pbf_cell_coord(q.p));
    cell_of[i] = cell;
    InterlockedAdd(cell_counts[cell], 1);
}
