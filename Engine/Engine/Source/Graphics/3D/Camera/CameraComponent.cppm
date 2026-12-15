export module gse.graphics:camera_component;

import gse.math;

import :camera_data;

export namespace gse::camera {
	struct follow_component {
		vec3<length> offset{};
		int priority = 50;
		time blend_in_duration = milliseconds(300.f);
		bool active = true;
		bool use_entity_position = true;
		vec3<position> position{};
		quat orientation = identity<float>();
		latch latch{};
	};
}
