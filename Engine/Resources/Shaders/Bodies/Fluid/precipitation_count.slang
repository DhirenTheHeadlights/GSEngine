void precipitation_count(uint3 dispatch_id) {
    uint index = dispatch_id.x;
    if (index == 0u) {
        InterlockedAdd(stats[0].requested, pc.count);
    }
    if (index >= pc.count) {
        return;
    }
    drop_state drop = drop_at(index, camera_eye());
    if (drop.splash && pc.snow == 0u) {
        InterlockedAdd(stats[0].splashes, 1u);
    }
    if (!drop.drawn) {
        return;
    }
    InterlockedAdd(stats[0].drawn, 1u);
    InterlockedAdd(stats[0].drift_x, int(round(drop.velocity.x * 100.0)));
    InterlockedAdd(stats[0].drift_z, int(round(drop.velocity.z * 100.0)));
    if (all(drop.position >= pc.shelter_min) && all(drop.position <= pc.shelter_max)) {
        InterlockedAdd(stats[0].sheltered, 1u);
    }
}
