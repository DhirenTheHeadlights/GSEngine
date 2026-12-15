static const uint rl_pool_slots = 4;
static const float rl_staying = 0.0;
static const float rl_contact_reach = 1.0e-3;

static const int2 rl_sides[4] = {
    int2(-1, 0), int2(1, 0), int2(0, -1), int2(0, 1),
};

bool rl_leaving(float mark) {
    return mark != rl_staying;
}

float rl_mark(uint side) {
    return float(side + 1u);
}

uint rl_side_of(float mark) {
    return uint(mark) - 1u;
}

float rl_pool(uint slot) {
    return asfloat(control[fluid_control_pool + slot]);
}

void rl_keep_pool(uint slot, float height) {
    control[fluid_control_pool + slot] = asuint(height);
}

void rl_forget_pools() {
    for (uint slot = 0u; slot < rl_pool_slots; slot++) {
        rl_keep_pool(slot, asfloat(0x7F800000u));
    }
}
