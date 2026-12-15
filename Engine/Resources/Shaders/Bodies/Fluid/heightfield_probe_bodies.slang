void heightfield_probe_bodies(uint3 dispatch_id) {
    uint b = dispatch_id.x;
    if (b >= pc.body_count) {
        return;
    }
    probes[pc.probe_base + b] = hf_probe_of(b, pc.body_count);
}
