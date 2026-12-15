export module gse.graphics:camera_system;

import gse.assets;
import gse.concurrency;
import gse.containers;
import gse.core;
import gse.diag;
import gse.ecs;
import gse.gpu;
import gse.math;
import gse.network;
import gse.os;
import gse.time;
import std;

import :camera_component;
import :camera_data;

export namespace gse::camera {
	struct viewport_update {
		vec2f size{ 1920.f, 1080.f };
	};

	struct jitter_request {
		bool enabled = true;
	};

	struct world_visibility_update {
		bool visible = false;
	};

	struct temporal_reset_request {};
}

export namespace gse::camera {
	struct [[= system_state<"Camera">{}, = requires_setting<^^launch::data::simulate_world, true>{}, = deferred_system{}]]
	data {
		target current{};
		target blend_from{};
		target blend_to{};
		time blend_elapsed{};
		time blend_duration{};
		bool blending = false;

		[[= shared]] id active_controller_entity{};
		int active_priority = -1;

		target scripted_target{};
		id scripted_requester{};
		int scripted_priority = -1;
		time scripted_blend_duration = milliseconds(300.f);
		bool scripted_continuous = true;
		bool scripted_active = false;

		angle yaw = degrees(0.f);

		[[= shared]] gse::view_matrix view_matrix{};
		[[= shared]] gse::projection_matrix projection_matrix{};
		[[= shared]] gse::view_matrix prev_view_matrix{};
		[[= shared]] gse::projection_matrix prev_projection_matrix{};
		[[= shared]] vec2f jitter_ndc{};
		[[= shared]] vec2f prev_jitter_ndc{};
		[[= shared]] latch latch{};
		[[= shared]] input::mouse_totals latch_consumed{};

		std::uint32_t jitter_index = 1;
		bool jitter_enabled = false;
		vec2f viewport{ 1920.f, 1080.f };
		[[= shared]] bool ui_focus = false;
		[[= shared]] bool world_visible = false;
	};

	[[= system_init{}]]
	auto init(
		data& d
	) -> async::task<>;

	[[= system_run<>{}]]
	auto run(
		context& ctx,
		data& d,
		channel_read<ui_focus_request, viewport_update, request, jitter_request, world_visibility_update, temporal_reset_request> requests_in,
		read<follow_component> cameras,
		shared_view<input::data> input_s
	) -> async::task<>;

	auto scripted_requester_id() -> id;

	auto position(
		const data& d
	) -> vec3<gse::position>;

	auto orientation(
		const data& d
	) -> quat;

	auto direction_relative_to_origin(
		const data& d,
		const vec3f& direction
	) -> vec3f;

	auto interpolate_target(
		const target& from,
		const target& to,
		float t
	) -> target;

	auto compute_view_matrix(
		const target& t
	) -> view_matrix;

	auto compute_projection_matrix(
		const target& t,
		const vec2f& viewport
	) -> projection_matrix;
}
