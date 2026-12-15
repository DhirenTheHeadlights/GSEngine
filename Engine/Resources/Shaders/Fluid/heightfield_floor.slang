float hf_lift_over(uint cell, uint count) {
    return count == 0u ? 0.0 : lift[cell];
}

float hf_floor_over(uint cell, uint count) {
    return bed[cell] + hf_lift_over(cell, count);
}
