void exchange_probe(uint3 dispatch_id) {
    uint b = dispatch_id.x;
    bool holding = ex_particles_hold();
    if (b == 0u && holding && fluid_region_open()) {
        ex_keep_region_levels();
    }
    GroupMemoryBarrierWithGroupSync();
    if (b >= pc.footprint_count || !holding) {
        return;
    }
    heightfield_body body = bodies[b];
    bool enclosed = hf_probe_enclosed(body, pc.footprint_count);
    bool reaches = false;
    for (uint side = 0u; side < hf_probe_sides; side++) {
        int2 at;
        reaches = reaches || (hf_probe_sampled(body, side, pc.footprint_count, enclosed, at) && ex_in_region(at));
    }
    if (reaches) {
        probes[pc.probe_base + b] = hf_probe_of(b, pc.footprint_count);
    }
}
