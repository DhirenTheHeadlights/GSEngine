void heightfield_weather(uint3 dispatch_id) {
    uint c = dispatch_id.x;
    if (c >= pc.grid_x * pc.grid_z) {
        return;
    }
    uint i = c % pc.grid_x;
    uint k = c / pc.grid_x;
    bool in_particles = hf_closed(i, k);

    uint water_row = pc.row_base + pc.water_slot;
    uint slot = slots[c];
    int64_t h = int64_t(asint(depth[c]));
    int64_t frozen = int64_t(asint(ice[c]));
    int64_t lying = int64_t(asint(snow[c]));
    bool sky = open[c] != 0u;
    bool unheld = in_particles ? slot == hf_unowned : h <= 0 && frozen <= 0;
    bool watery = slot == pc.water_slot || unheld;

    if (sky && pc.snow_units > 0) {
        lying += int64_t(pc.snow_units);
        hf_add_wide(water_row, 4u, uint(pc.snow_units));
    }
    if (sky && pc.rain_units > 0) {
        hf_add_wide(water_row, 3u, uint(pc.rain_units));
        if (watery) {
            slot = pc.water_slot;
            h += int64_t(pc.rain_units);
        } else {
            hf_add_wide(water_row, 9u, uint(pc.rain_units));
        }
    }
    if (lying > 0 && pc.melt_units > 0) {
        int64_t melted = min(int64_t(pc.melt_units), lying);
        lying -= melted;
        if (watery) {
            slot = pc.water_slot;
            h += melted;
        } else {
            hf_add_wide(water_row, 9u, uint(melted));
        }
    }
    if (!in_particles && slot == pc.water_slot && h > 0) {
        int64_t evaporated = min(int64_t(pc.evaporation_units), h);
        h -= evaporated;
        hf_add_wide(water_row, 5u, uint(evaporated));
        int64_t infiltrated = min(int64_t(pc.infiltration_units), h);
        h -= infiltrated;
        hf_add_wide(water_row, 6u, uint(infiltrated));
    }
    if (!in_particles && slot != hf_unowned) {
        int64_t rate = int64_t(hf_freeze_of(slot));
        if (rate > 0) {
            int64_t moved = min(rate, h);
            h -= moved;
            frozen += moved;
        } else if (rate < 0) {
            int64_t moved = min(-rate, frozen);
            frozen -= moved;
            h += moved;
        }
    }

    int64_t water_overflow = 0;
    int64_t slot_overflow = 0;
    int held = hf_hold(h, slot_overflow);
    int kept_ice = hf_hold(frozen, slot_overflow);
    int kept_snow = hf_hold(lying, water_overflow);
    hf_book_overflow(water_row, water_overflow);
    hf_book_overflow(pc.row_base + slot, slot_overflow);

    if (float(held) * pc.depth_unit <= pc.dry_depth) {
        discharge[c] = float2(0.0, 0.0);
    }
    depth[c] = asuint(held);
    ice[c] = asuint(kept_ice);
    snow[c] = asuint(kept_snow);
    slots[c] = slot;
}
