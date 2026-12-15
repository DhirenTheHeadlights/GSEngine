void exchange_spill_mark(uint3 dispatch_id) {
    uint p = dispatch_id.x;
    if (!fluid_region_open() || control[fluid_control_pending] != fluid_pending_none || p >= control[fluid_control_count]) {
        return;
    }
    if (rl_leaving(positions[p].w)) {
        InterlockedOr(spill_bits[p / 32u], 1u << (p % 32u));
    }
}
