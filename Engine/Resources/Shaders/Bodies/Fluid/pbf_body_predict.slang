void pbf_body_predict(uint3 dispatch_id) {
    uint slot = dispatch_id.x;
    if (slot >= pc.body_count) {
        return;
    }
    pbf_body upload = bodies[slot];
    pbf_body_state state = body_state[slot];
    if (pc.tick_offset == 0u && pc.substep == 0u && upload.adopt != 0u) {
        state.role = upload.role;
        state.gravity = upload.gravity;
        state.immersed = upload.immersed;
        state.center = upload.center;
        state.orientation = upload.orientation;
        state.half_extents = upload.half_extents;
        state.linear_velocity = upload.linear_velocity;
        state.spin = upload.spin;
        state.mass = upload.mass;
        state.inverse_inertia = upload.inverse_inertia;
        state.shape = upload.shape;
        state.radius = upload.radius;
    }
    if (pc.substep == 0u) {
        state.linear_impulse = float3(0.0, 0.0, 0.0);
        state.angular_impulse = float3(0.0, 0.0, 0.0);
    }
    state.previous_center = state.center;
    state.previous_orientation = state.orientation;

    if (state.role == pbf_body_prescribed) {
        float t = float(pc.tick_offset) * pc.tick_dt + float(pc.substep + 1u) * pc.dt;
        state.center = upload.center + upload.linear_velocity * t;
        state.orientation = pbf_quat_turn(upload.orientation, upload.spin * t);
        state.linear_velocity = upload.linear_velocity;
        state.spin = upload.spin;
    }
    else if (pbf_body_solved(state)) {
        if (state.gravity != 0u) {
            state.linear_velocity.y += pc.gravity * pc.dt;
        }
        state.center += state.linear_velocity * pc.dt;
        state.orientation = pbf_quat_turn(state.orientation, state.spin * pc.dt);
    }
    body_state[slot] = state;
}
