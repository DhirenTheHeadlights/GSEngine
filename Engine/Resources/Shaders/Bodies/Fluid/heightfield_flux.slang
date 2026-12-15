void hf_flux_x(uint i, uint k, hf_state here) {
    uint f = i + (pc.grid_x + 1) * k;
    if (i == 0) {
        heightfield_face face = hf_edge(pc.west_kind, pc.west_inflow, pc.west_level, here, true);
        faces_x[f] = face;
        hf_book_edge(hf_cell(0, k), face.mass);
        return;
    }
    if (i == pc.grid_x) {
        heightfield_face face = hf_edge(pc.east_kind, pc.east_inflow, pc.east_level, here, false);
        faces_x[f] = face;
        hf_book_edge(hf_cell(pc.grid_x - 1, k), -face.mass);
        return;
    }
    hf_state a = hf_load(hf_cell(i - 1, k), 0);
    if (hf_closed(i - 1, k) || hf_closed(i, k) || hf_walled(hf_cell(i - 1, k), hf_cell(i, k))) {
        faces_x[f] = hf_closed_face(a, here);
        return;
    }
    faces_x[f] = hf_interior(a, here);
}

void hf_flux_z(uint i, uint k, hf_state here) {
    uint f = i + pc.grid_x * k;
    if (k == 0) {
        heightfield_face face = hf_edge(pc.south_kind, pc.south_inflow, pc.south_level, here, true);
        faces_z[f] = face;
        hf_book_edge(hf_cell(i, 0), face.mass);
        return;
    }
    if (k == pc.grid_z) {
        heightfield_face face = hf_edge(pc.north_kind, pc.north_inflow, pc.north_level, here, false);
        faces_z[f] = face;
        hf_book_edge(hf_cell(i, pc.grid_z - 1), -face.mass);
        return;
    }
    hf_state a = hf_load(hf_cell(i, k - 1), 1);
    if (hf_closed(i, k - 1) || hf_closed(i, k) || hf_walled(hf_cell(i, k - 1), hf_cell(i, k))) {
        faces_z[f] = hf_closed_face(a, here);
        return;
    }
    faces_z[f] = hf_interior(a, here);
}

void heightfield_flux(uint3 dispatch_id) {
    uint c = dispatch_id.x;
    if (c >= pc.grid_x * pc.grid_z) {
        return;
    }
    uint i = c % pc.grid_x;
    uint k = c / pc.grid_x;
    hf_state here = hf_load(c, 0);
    hf_state turned = hf_turned(here);
    hf_flux_x(i, k, here);
    if (i + 1 == pc.grid_x) {
        hf_flux_x(pc.grid_x, k, here);
    }
    hf_flux_z(i, k, turned);
    if (k + 1 == pc.grid_z) {
        hf_flux_z(i, pc.grid_z, turned);
    }
}
