void heightfield_clear(uint3 dispatch_id) {
    uint slot = dispatch_id.x;
    if (slot >= pc.slot_count) {
        return;
    }
    heightfield_stats_row row;
    row.tick = pc.tick;
    row.volume_lo = 0;
    row.volume_hi = 0;
    row.inflow_lo = 0;
    row.inflow_hi = 0;
    row.outflow_lo = 0;
    row.outflow_hi = 0;
    row.courant = 0;
    row.negative = 0;
    row.wet_cells = 0;
    row.crossed = 0;
    row.orphans = 0;
    row.precipitated_lo = 0;
    row.precipitated_hi = 0;
    row.snowfall_lo = 0;
    row.snowfall_hi = 0;
    row.evaporated_lo = 0;
    row.evaporated_hi = 0;
    row.infiltrated_lo = 0;
    row.infiltrated_hi = 0;
    row.ice_lo = 0;
    row.ice_hi = 0;
    row.snow_lo = 0;
    row.snow_hi = 0;
    row.forced_rain = pc.rain_units;
    row.forced_snow = pc.snow_units;
    row.forced_melt = pc.melt_units;
    row.forced_evaporation = pc.evaporation_units;
    row.forced_freeze = hf_freeze_of(slot);
    row.refused_lo = 0;
    row.refused_hi = 0;
    row.overflowed_lo = 0;
    row.overflowed_hi = 0;
    stats[pc.row_base + slot] = row;
}
