
void vbd_apply_impulses(uint3 dispatch_id) {
    uint ii = dispatch_id.x;
    if (ii >= pc.impulse_count) return;

    impulse_constraint imp = impulse_data[pc.impulse_offset + ii];
    if (imp.body_index >= pc.body_count) return;

    body_state body = body_data[imp.body_index];
    if (body.locked != 0) return;

    body.velocity += imp.delta_velocity;
    if (body.update_orientation != 0) {
        body.angular_velocity += imp.delta_angular_velocity;
    }
    body.sleep_counter = 0;
    body_data[imp.body_index] = body;
}
