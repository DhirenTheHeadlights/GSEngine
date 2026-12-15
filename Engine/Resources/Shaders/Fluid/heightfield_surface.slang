static const uint liquid_unowned = 4;

uint surface_cell(int i, int k) {
    return uint(clamp(i, 0, int(pc.grid_x) - 1)) + pc.grid_x * uint(clamp(k, 0, int(pc.grid_z) - 1));
}

float surface_depth(uint cell) {
    return float(asint(depth[cell])) * pc.depth_unit;
}

float surface_top(uint cell) {
    return hf_floor_over(cell, pc.body_count) + surface_depth(cell);
}

bool surface_wet(uint cell) {
    return surface_depth(cell) > pc.film_depth && slots[cell] < liquid_unowned;
}

bool surface_closed(int2 at) {
    return hf_closed(uint(clamp(at.x, 0, int(pc.grid_x) - 1)), uint(clamp(at.y, 0, int(pc.grid_z) - 1)));
}

float surface_height(int2 at, float fallback) {
    uint cell = surface_cell(at.x, at.y);
    return surface_wet(cell) && !surface_closed(at) ? surface_top(cell) : fallback;
}

float3 surface_normal(int2 at) {
    float top = surface_top(surface_cell(at.x, at.y));
    float west = surface_height(at - int2(1, 0), top);
    float east = surface_height(at + int2(1, 0), top);
    float south = surface_height(at - int2(0, 1), top);
    float north = surface_height(at + int2(0, 1), top);
    return normalize(float3(west - east, 2.0 * pc.cell, south - north));
}
