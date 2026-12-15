static const uint fluid_region_idle = 0;
static const uint fluid_region_active = 1;

static const uint fluid_pending_none = 0;
static const uint fluid_pending_emit = 1;
static const uint fluid_pending_absorb = 2;

bool fluid_region_open() {
    return control[fluid_control_state] == fluid_region_active;
}
