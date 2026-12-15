void pbf_apply(uint3 dispatch_id) {
    uint s = dispatch_id.x;
    if (s >= pbf_particle_count()) {
        return;
    }
    uint i = cell_particles[s];
    float4 self = sorted_predicted[s];
    uint slot = uint(self.w);
    pbf_held q = pbf_collide(self.xyz + deltas[s].xyz, predicted[i].w, slot);
    if (pc.body_count > 0) {
        pbf_held pushed = pbf_body_collide(q.p, q.mark, slot);
        float4 push = body_push[i];
        body_push[i] = float4(push.xyz + body_deltas[s].xyz + pushed.p - q.p, push.w);
        q = pushed;
    }
    predicted[i] = float4(q.p, q.mark);
    sorted_predicted[s] = float4(q.p, self.w);
    pbf_record_drift(s, q.p);
}
