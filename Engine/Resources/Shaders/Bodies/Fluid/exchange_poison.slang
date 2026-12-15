void exchange_poison(uint3 dispatch_id) {
    uint p = dispatch_id.x;
    if (control[fluid_control_pending] != fluid_pending_absorb || p >= pc.poisoned || p >= control[fluid_control_count]) {
        return;
    }
    float nan = asfloat(0x7FC00000u);
    positions[p] = float4(nan, nan, nan, positions[p].w);
}
