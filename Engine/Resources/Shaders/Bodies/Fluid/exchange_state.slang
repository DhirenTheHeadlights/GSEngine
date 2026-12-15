void exchange_state(uint3 dispatch_id) {
    if (dispatch_id.x != 0u) {
        return;
    }
    uint peak = control[fluid_control_peak];
    uint sum = control[fluid_control_speed_sum];
    uint count = control[fluid_control_count];
    control[fluid_control_peak] = 0u;
    control[fluid_control_speed_sum] = 0u;
    uint mean = count > 0u ? sum / count : 0u;
    uint state = control[fluid_control_state];
    uint pending = fluid_pending_none;
    if (state == fluid_region_idle) {
        if (peak > pc.activate_speed) {
            pending = fluid_pending_emit;
        }
    } else {
        bool still = peak < pc.quiet_speed && mean < pc.quiet_mean;
        uint quiet = still ? control[fluid_control_quiet] + 1u : 0u;
        control[fluid_control_quiet] = quiet;
        if (quiet >= pc.quiet_ticks) {
            pending = fluid_pending_absorb;
        }
    }
    control[fluid_control_pending] = pending;

    for (uint slot = 0u; slot < pc.slot_count; slot++) {
        exchange_stats_row row;
        row.tick = pc.tick;
        row.emitted = tally[ex_tally_emitted + slot];
        row.absorbed = tally[ex_tally_absorbed + slot];
        row.crossed_in = tally[ex_tally_crossed_in + slot];
        row.crossed_out = tally[ex_tally_crossed_out + slot];
        row.followed_in = tally[ex_tally_followed_in + slot];
        row.followed_out = tally[ex_tally_followed_out + slot];
        row.spilled = tally[ex_tally_spilled + slot];
        row.overflowed_lo = tally[ex_tally_overflowed + slot];
        row.overflowed_hi = tally[ex_tally_overflowed_high + slot];
        row.nonfinite = tally[ex_tally_nonfinite + slot];
        row.particles = ex_live_particles(slot);
        row.foreign = tally[ex_tally_foreign];
        row.state = state;
        row.peak = peak;
        row.mean = mean;
        row.pairs = 0u;
        row.skipped = 0u;
        row.inside_sum = 0.0;
        row.outside_sum = 0.0;
        row.worst_gap = 0.0;
        row.rim_top_sum = 0.0;
        row.inner_top_sum = 0.0;
        row.region_gap = 0.0;
        row.deposit_relief = 0.0;
        row.deposit_clear_relief = 0.0;
        row.deposit_level = 0.0;
        row.deposit_band_cells = 0u;
        row.deposit_region_mean = 0.0;
        row.deposit_band_mean = 0.0;
        row.corner_top_sum = 0.0;
        row.corners = 0u;
        stats[pc.row_base + slot] = row;
    }
}
