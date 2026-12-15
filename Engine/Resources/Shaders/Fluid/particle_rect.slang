static const uint particle_rect_groups = 0;
static const uint particle_rect_low = 3;
static const uint particle_rect_high = 5;
static const float particle_foam_unit = 65535.0;

int2 particle_rect_first() {
    return int2(int(rect[particle_rect_low]), int(rect[particle_rect_low + 1]));
}

int2 particle_rect_end() {
    return int2(int(rect[particle_rect_high]), int(rect[particle_rect_high + 1]));
}

bool particle_in_rect(int2 pixel) {
    return all(pixel >= particle_rect_first()) && all(pixel < particle_rect_end());
}
