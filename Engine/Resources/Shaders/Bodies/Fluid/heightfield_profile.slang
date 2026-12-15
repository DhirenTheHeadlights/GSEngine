void heightfield_profile(uint3 dispatch_id) {
    uint i = dispatch_id.x;
    if (i >= pc.line_count) {
        return;
    }
    uint c = hf_cell(i, pc.line_z);
    heightfield_sample sample;
    sample.tick = pc.tick;
    sample.depth = max(hf_depth_of(c), 0.0);
    sample.discharge = discharge[c].x;
    sample.bed = bed[c];
    profile[pc.profile_base + i] = sample;
}
