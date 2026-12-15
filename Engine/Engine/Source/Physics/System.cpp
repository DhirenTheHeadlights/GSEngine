module gse.physics:system_impl;

import gse.concurrency;
import gse.containers;
import gse.core;
import gse.diag;
import gse.ecs;
import gse.gpu;
import gse.log;
import gse.math;
import gse.meta;
import gse.save;
import gse.time;
import std;

import :collision_component;
import :contact_events;
import :contact_manifold;
import :hull_collision;
import :joint_drive_component;
import :joint_spec;
import :motion_component;
import :muscle_component;
import :narrow_phase_collision;
import :system;
import :vbd_constraints;
import :vbd_contact_cache;
import :vbd_gpu_solver;
import :vbd_solver;

namespace gse::physics {
	auto make_joint_definition(
		data& d,
		id a,
		id b,
		const joint_config& config
	) -> joint_definition;

	auto make_muscle_definition(
		const muscle_spec& spec
	) -> muscle_definition;

	auto coupled_coordinate_count(
		const spatial_curve& curve
	) -> std::uint32_t;

	auto append_spatial_curve(
		std::vector<std::uint32_t>& block,
		const spatial_curve& curve,
		std::uint32_t count
	) -> void;

	auto intern_curve_block(
		data& d,
		std::vector<std::uint32_t> block
	) -> std::uint32_t;

	auto intern_coupled_joint(
		data& d,
		const coupled_joint& joint,
		std::uint32_t count
	) -> std::uint32_t;

	auto resolve_muscle_frames(
		const data& d,
		muscle_definition& md
	) -> bool;

	auto intern_muscle_wraps(
		data& d,
		muscle_definition& md
	) -> void;

	auto clear_runtime_state(
		data& d
	) -> void;

	auto clear_step_caches(
		data& d
	) -> void;

	auto absorb_upload_report(
		data& d,
		const gpu_upload_report& report
	) -> void;

	auto record_consumed_resets(
		data& d,
		write<transform_component>& transform,
		write<motion_component>& motion
	) -> void;

	template <typename Flagged>
	auto flagged_indices(
		std::size_t count,
		Flagged flagged,
		id trace
	) -> std::vector<std::uint32_t>;

	auto reset_pending_indices(
		data& d,
		write<motion_component>& motion
	) -> std::vector<std::uint32_t>;

	auto flag_body_reset(
		data& d,
		motion_component& mc,
		id owner,
		std::uint8_t mode
	) -> void;

	auto consume_body_resets(
		data& d,
		write<motion_component>& motion
	) -> void;

	auto apply_solver_seeds(
		data& d,
		write<motion_component>& motion,
		std::span<const solver_seed_request> seeds
	) -> bool;

	auto initialize_joint_rest_orientations(
		data& d,
		write<transform_component>& transform
	) -> void;

	auto trace_island_convergence(
		data& d
	) -> void;

	auto accumulate_island_convergence(
		data& d,
		std::span<const std::uint32_t> counts
	) -> void;

	auto report_island_convergence(
		data& d
	) -> void;
}

auto gse::physics::make_joint_definition(data& d, const id a, const id b, const joint_config& config) -> joint_definition {
	joint_definition result;
	match(config)
		.if_is([&](const fixed_joint& cfg) {
			result = {
				.entity_a = a,
				.entity_b = b,
				.type = vbd::joint_type::fixed,
				.local_anchor_a = cfg.anchor_a,
				.local_anchor_b = cfg.anchor_b,
			};
		})
		.else_if_is([&](const distance_joint& cfg) {
			result = {
				.entity_a = a,
				.entity_b = b,
				.type = vbd::joint_type::distance,
				.target_distance = cfg.target,
			};
		})
		.else_if_is([&](const hinge_joint& cfg) {
			result = {
				.entity_a = a,
				.entity_b = b,
				.type = vbd::joint_type::hinge,
				.local_anchor_a = cfg.anchor_a,
				.local_anchor_b = cfg.anchor_b,
				.local_axis_a = cfg.axis,
				.local_axis_b = cfg.axis,
			};
			if (cfg.limits) {
				result.limit_lower[vbd::limits.hinge_limit_row] = cfg.limits->first;
				result.limit_upper[vbd::limits.hinge_limit_row] = cfg.limits->second;
				result.limited_rows = 1u << vbd::limits.hinge_limit_row;
			}
		})
		.else_if_is([&](const slider_joint& cfg) {
			result = {
				.entity_a = a,
				.entity_b = b,
				.type = vbd::joint_type::slider,
				.local_axis_a = cfg.axis,
				.local_axis_b = cfg.axis,
			};
		})
		.else_if_is([&](const spring_joint& cfg) {
			result = {
				.entity_a = a,
				.entity_b = b,
				.type = vbd::joint_type::distance,
				.target_distance = cfg.target,
				.compliance = cfg.compliance,
				.damping = cfg.damping,
			};
		})
		.else_if_is([&](const ball_joint& cfg) {
			result = {
				.entity_a = a,
				.entity_b = b,
				.type = vbd::joint_type::ball,
				.local_anchor_a = cfg.anchor_a,
				.local_anchor_b = cfg.anchor_b,
				.soft_ang_stiffness = cfg.rest_stiffness,
			};
			for (std::uint32_t k = 0; k < 3; ++k) {
				if (cfg.limits[k]) {
					result.limit_lower[k] = cfg.limits[k]->first;
					result.limit_upper[k] = cfg.limits[k]->second;
					result.limited_rows |= 1u << k;
				}
			}
		})
		.else_if_is([&](const universal_joint& cfg) {
			result = {
				.entity_a = a,
				.entity_b = b,
				.type = vbd::joint_type::universal,
				.local_anchor_a = cfg.anchor_a,
				.local_anchor_b = cfg.anchor_b,
				.local_axis_a = cfg.twist_axis,
				.local_axis_b = cfg.twist_axis,
			};
		})
		.else_if_is([&](const coupled_joint& cfg) {
			const std::uint32_t count = coupled_coordinate_count(cfg.transform);
			result = {
				.entity_a = a,
				.entity_b = b,
				.type = vbd::joint_type::coupled,
				.local_anchor_a = cfg.anchor_a,
				.local_anchor_b = cfg.anchor_b,
				.curve_words = intern_coupled_joint(d, cfg, count),
			};
			for (std::uint32_t k = 0; k < 3; ++k) {
				if (!cfg.limits[k]) {
					continue;
				}
				assert(k < count, "coupled joint limit {} names a coordinate the joint does not have ({} coordinates)", k, count);
				const std::uint32_t slot = 3 - count + k;
				result.limit_lower[slot] = cfg.limits[k]->first;
				result.limit_upper[slot] = cfg.limits[k]->second;
				result.limited_rows |= 1u << slot;
			}
		});
	return result;
}

auto gse::physics::coupled_coordinate_count(const spatial_curve& curve) -> std::uint32_t {
	std::uint32_t count = 0;
	for (std::uint32_t k = 0; k < 6; ++k) {
		if (const auto& axis_curve = k < 3 ? curve.rotations[k] : curve.translations[k - 3]; axis_curve.coordinate) {
			count = std::max(count, *axis_curve.coordinate + 1);
		}
	}
	return count;
}

auto gse::physics::append_spatial_curve(std::vector<std::uint32_t>& block, const spatial_curve& curve, const std::uint32_t count) -> void {
	const auto header = static_cast<std::uint32_t>(block.size());
	block.resize(header + vbd::limits.curve_spatial_uints);
	for (std::uint32_t k = 0; k < 6; ++k) {
		const auto& axis_curve = k < 3 ? curve.rotations[k] : curve.translations[k - 3];
		const bool constant = axis_curve.segments.size() <= 1 && std::ranges::all_of(axis_curve.segments, [](const curve_segment& s) {
			return s.coefficients[1] == 0.f && s.coefficients[2] == 0.f && s.coefficients[3] == 0.f;
		});
		assert(axis_curve.coordinate || constant, "a curve axis without a coordinate must be a single constant segment");
		assert(axis_curve.coordinate.value_or(0) < count, "a curve axis names coordinate {} of a joint with {} coordinates", axis_curve.coordinate.value_or(0), count);
		const std::uint32_t at = header + k * vbd::limits.curve_axis_uints;
		for (std::uint32_t i = 0; i < 3; ++i) {
			block[at + i] = std::bit_cast<std::uint32_t>(axis_curve.axis[i]);
		}
		block[at + 3] = axis_curve.coordinate.value_or(0);
		block[at + 4] = static_cast<std::uint32_t>(block.size());
		block[at + 5] = static_cast<std::uint32_t>(axis_curve.segments.size());
		for (const auto& segment : axis_curve.segments) {
			block.push_back(std::bit_cast<std::uint32_t>(segment.start / rad));
			for (std::uint32_t i = 0; i < 4; ++i) {
				block.push_back(std::bit_cast<std::uint32_t>(segment.coefficients[i]));
			}
		}
	}
}

auto gse::physics::intern_coupled_joint(data& d, const coupled_joint& joint, const std::uint32_t count) -> std::uint32_t {
	assert(count == 1 || count == 3, "a coupled joint has 1 or 3 coordinates, not {}", count);
	for (std::uint32_t k = 0; k < count; ++k) {
		const auto& curve = joint.transform.rotations[k];
		const bool identity = curve.coordinate == k && curve.segments.size() == 1 && curve.segments[0].start == angle{} && curve.segments[0].coefficients == vec4f(0.f, 1.f, 0.f, 0.f);
		assert(identity, "rotation {} of a coupled joint is coordinate {}, so its curve must be the identity", k, k);
	}
	if (count == 3) {
		const auto& r = joint.transform.rotations;
		const bool orthonormal = std::abs(dot(r[0].axis, r[1].axis)) < 1e-6f && std::abs(dot(r[1].axis, r[2].axis)) < 1e-6f && std::abs(dot(r[0].axis, r[2].axis)) < 1e-6f && std::abs(magnitude(r[0].axis) - 1.f) < 1e-6f && std::abs(magnitude(r[1].axis) - 1.f) < 1e-6f && std::abs(magnitude(r[2].axis) - 1.f) < 1e-6f;
		assert(orthonormal, "a three-coordinate coupled joint's rotation axes must be orthonormal for the Euler initial guess");
	}
	const bool closed_form = count == 3 || std::ranges::all_of(std::span(joint.transform.rotations).subspan(1), [](const coordinate_curve& rotation) {
		return !rotation.coordinate && std::ranges::all_of(rotation.segments, [](const curve_segment& s) {
			return s.coefficients == vec4f(0.f, 0.f, 0.f, 0.f);
		});
	});

	std::vector<std::uint32_t> block(vbd::limits.coupled_header_uints + joint.frames.size());
	const auto push_quat = [&block](const std::uint32_t at, const quat& q) {
		for (std::uint32_t i = 0; i < 4; ++i) {
			block[at + i] = std::bit_cast<std::uint32_t>(q[i]);
		}
	};
	push_quat(0, joint.frame_a);
	push_quat(4, joint.frame_b);
	block[vbd::limits.coupled_spatial_index] = static_cast<std::uint32_t>(block.size());
	block[vbd::limits.coupled_frame_count_index] = static_cast<std::uint32_t>(joint.frames.size());
	block[vbd::limits.coupled_coordinate_count_index] = count;
	block[vbd::limits.coupled_newton_iterations_index] = closed_form ? 0u : vbd::limits.coupled_coordinate_iterations;
	append_spatial_curve(block, joint.transform, count);

	for (std::size_t f = 0; f < joint.frames.size(); ++f) {
		const auto& frame = joint.frames[f];
		const auto at = static_cast<std::uint32_t>(block.size());
		block[vbd::limits.coupled_header_uints + f] = at;
		block.resize(at + vbd::limits.curve_frame_header_uints);
		block[at] = at;
		for (std::uint32_t i = 0; i < 3; ++i) {
			block[at + 1 + i] = std::bit_cast<std::uint32_t>(frame.anchor[i] / meters(1.f));
		}
		push_quat(at + 4, frame.orientation);
		append_spatial_curve(block, frame.transform, count);
	}

	return intern_curve_block(d, std::move(block));
}

auto gse::physics::intern_curve_block(data& d, std::vector<std::uint32_t> block) -> std::uint32_t {
	if (const auto it = d.curve_blocks.find(block); it != d.curve_blocks.end()) {
		return it->second;
	}
	const auto offset = static_cast<std::uint32_t>(d.curve_words.size());
	d.curve_words.insert(d.curve_words.end(), block.begin(), block.end());
	d.curve_blocks.emplace(std::move(block), offset);
	return offset;
}

auto gse::physics::clear_runtime_state(data& d) -> void {
	d.joints.clear();
	d.muscles.clear();
	d.contact_cache.clear();
	d.contact_history.clear();
	d.moving_contacts.clear();
	d.sleep_counters.clear();
	++d.joints_generation;
	++d.muscles_generation;
	d.id_to_body_index.clear();
	d.id_to_body_index_entries.clear();
	++d.body_index_generation;
	d.kinematic_step_start.clear();
	d.gpu_pending_impulses.clear();
	d.gpu_reset_ticks.clear();
	d.gpu_plan.active = false;
	d.body_airborne.clear();
	d.body_sleeping.clear();
	d.vbd_solver.begin_frame(
		std::span<const vbd::body_state>{},
		std::span<const id>{},
		d.contact_cache
	);
	d.vbd_solver.seed_previous_velocities(std::span<const vec3<velocity>>{});
}

auto gse::physics::clear_step_caches(data& d) -> void {
	d.sleep_counters.clear();
	d.contact_cache.clear();
	d.kinematic_step_start.clear();
}

auto gse::physics::absorb_upload_report(data& d, const gpu_upload_report& report) -> void {
	if (report.body_index) {
		d.id_to_body_index = *report.body_index;
		d.id_to_body_index_entries.clear();
		++d.body_index_generation;
		d.gpu_body_owners.assign(d.id_to_body_index.size(), id{});
		for (const auto& [owner, index] : d.id_to_body_index) {
			if (index >= d.gpu_body_owners.size()) {
				d.gpu_body_owners.resize(index + 1, id{});
			}
			d.gpu_body_owners[index] = owner;
		}
	}
	for (const auto& [owner, rest_orientation] : report.rest_orientations) {
		if (auto* jd = d.joints.try_get(owner)) {
			jd->rest_orientation = rest_orientation;
			jd->rest_orientation_initialized = true;
		}
	}
	const auto history = d.rollback_ring.size();
	if (history == 0) {
		return;
	}
	for (const auto& recorded : report.recorded) {
		auto& entry = d.rollback_ring[recorded.tick % history];
		if (entry.step == recorded.tick) {
			entry.inputs = recorded.inputs;
		}
	}
}

auto gse::physics::record_consumed_resets(data& d, write<transform_component>& transform, write<motion_component>& motion) -> void {
	trace::scope_guard _{ trace_id<"physics::record_consumed_resets">() };
	const auto consumed_tick = d.gpu_plan.first_tick + static_cast<std::uint64_t>(d.gpu_plan.total_ticks);
	const auto owners = motion.owner_ids();
	for (const auto i : reset_pending_indices(d, motion)) {
		if (!d.gpu_reset_ticks.contains(owners[i]) && transform.find(owners[i])) {
			d.gpu_reset_ticks.try_emplace(owners[i], consumed_tick);
		}
	}
}

template <typename Flagged>
auto gse::physics::flagged_indices(const std::size_t count, Flagged flagged, const id trace) -> std::vector<std::uint32_t> {
	constexpr std::size_t chunk = 4096;
	const auto chunk_count = (count + chunk - 1) / chunk;
	std::vector<std::vector<std::uint32_t>> found(chunk_count);
	task::coarse_parallel(
		chunk_count,
		1,
		[&found, &flagged, count](const std::size_t c) {
			const auto end = std::min(count, (c + 1) * chunk);
			for (auto i = c * chunk; i < end; ++i) {
				if (flagged(i)) {
					found[c].push_back(static_cast<std::uint32_t>(i));
				}
			}
		},
		trace
	);
	std::vector<std::uint32_t> indices;
	for (const auto& part : found) {
		indices.insert(indices.end(), part.begin(), part.end());
	}
	return indices;
}

auto gse::physics::reset_pending_indices(data& d, write<motion_component>& motion) -> std::vector<std::uint32_t> {
	const auto* motion_data = motion.data();
	const auto owners = motion.owner_ids();
	if (!std::ranges::equal(owners, d.reset_scan_owners)) {
		auto indices = flagged_indices(
			motion.size(),
			[motion_data](const std::size_t i) {
				return motion_data[i].reset_pending != 0;
			},
			trace_id<"physics::reset_pending_scan">()
		);
		d.reset_scan_owners.assign(owners.begin(), owners.end());
		d.reset_bodies.clear();
		for (const auto i : indices) {
			d.reset_bodies.push_back(owners[i]);
		}
		return indices;
	}
	std::vector<std::uint32_t> indices;
	std::erase_if(d.reset_bodies, [&](const id owner) {
		const auto* mc = motion.find(owner);
		if (mc == nullptr || mc->reset_pending == 0) {
			return true;
		}
		indices.push_back(static_cast<std::uint32_t>(mc - motion_data));
		return false;
	});
	std::ranges::sort(indices);
	const auto duplicates = std::ranges::unique(indices);
	indices.erase(duplicates.begin(), duplicates.end());
	return indices;
}

auto gse::physics::flag_body_reset(data& d, motion_component& mc, const id owner, const std::uint8_t mode) -> void {
	if (mc.reset_pending == 0) {
		d.reset_bodies.push_back(owner);
	}
	mc.reset_pending = mode;
}

template <typename T>
auto gse::physics::publish_component_events(const write<T>& components, const channel_write<component_events<transform_component>, component_events<motion_component>, component_events<collision_component>> events_out) -> void {
	auto added = components.drain(component_event::added);
	auto updated = components.drain(component_event::updated);
	auto removed = components.drain(component_event::removed);
	if (added.empty() && updated.empty() && removed.empty()) {
		return;
	}
	events_out.push<component_events<T>>({
		.added = std::move(added),
		.updated = std::move(updated),
		.removed = std::move(removed),
	});
}

template <std::meta::info Member>
auto gse::physics::set_request_target(const id target, write<transform_component>& transform, write<motion_component>& motion, write<collision_component>& collision) -> auto* {
	if constexpr (std::meta::parent_of(Member) == ^^transform_component) {
		return transform.find(target);
	}
	else if constexpr (std::meta::parent_of(Member) == ^^motion_component) {
		return motion.find(target);
	}
	else {
		return collision.find(target);
	}
}

auto gse::physics::apply_set_requests(data& d, const set_request_read& requests, write<transform_component>& transform, write<motion_component>& motion, write<collision_component>& collision) -> void {
	template for (constexpr auto member : std::define_static_array(settable_members())) {
		for (const auto& request : requests.of<set_request<member>>()) {
			auto* target = set_request_target<member>(request.target, transform, motion, collision);
			if (target == nullptr) {
				continue;
			}
			target->[:member:] = request.value;
			if (auto* mc = motion.find(request.target); mc != nullptr) {
				if constexpr (member == ^^transform_component::orientation) {
					if (mc->reset_pending == 0) {
						flag_body_reset(d, *mc, request.target, reset_orientation);
					}
				}
				else if (mc->reset_pending == 0 || mc->reset_pending == reset_orientation) {
					flag_body_reset(d, *mc, request.target, reset_pose_keep_solver_state);
				}
			}
			d.sleep_counters.set(request.target, 0);
		}
	}
	for (const auto& request : requests.of<reset_request>()) {
		if (auto* mc = motion.find(request.target); mc != nullptr) {
			flag_body_reset(d, *mc, request.target, reset_pose);
			d.sleep_counters.set(request.target, 0);
		}
	}
}

auto gse::physics::consume_body_resets(data& d, write<motion_component>& motion) -> void {
	const auto indices = reset_pending_indices(d, motion);
	if (indices.empty()) {
		return;
	}
	const auto owners = motion.owner_ids();
	std::flat_set<id> reset;
	for (const auto i : indices) {
		if (motion[i].reset_pending == reset_pose) {
			reset.insert(owners[i]);
		}
		motion[i].reset_pending = 0;
	}
	for (auto& jd : d.joints.items()) {
		if (reset.contains(jd.entity_a) || reset.contains(jd.entity_b)) {
			jd.pos_lambda = {};
			jd.pos_penalty = {};
			jd.ang_lambda = {};
			jd.ang_penalty = {};
		}
	}
	for (auto& md : d.muscles.items()) {
		const auto path = std::span(md.path).first(md.path_count);
		if (std::ranges::any_of(path, [&](const muscle_attachment& a) { return reset.contains(a.entity); })) {
			md.fiber_projection = {};
			if (d.muscle_reset_activation) {
				md.activation = std::clamp(md.excitation, 0.f, 1.f);
			}
		}
	}
}

auto gse::physics::apply_solver_seeds(data& d, write<motion_component>& motion, const std::span<const solver_seed_request> seeds) -> bool {
	if (seeds.empty()) {
		return false;
	}
	std::flat_map<std::pair<id, id>, const joint_seed*> joint_seeds;
	for (const auto& seed : seeds) {
		for (const auto& js : seed.joints) {
			joint_seeds.insert_or_assign(std::pair(js.entity_a, js.entity_b), &js);
		}
		for (const auto& ms : seed.muscles) {
			if (auto* md = d.muscles.try_get(ms.owner)) {
				md->activation = ms.activation;
				md->fiber_projection = ms.fiber_projection;
			}
		}
	}
	for (auto& jd : d.joints.items()) {
		if (const auto it = joint_seeds.find(std::pair(jd.entity_a, jd.entity_b)); it != joint_seeds.end()) {
			jd.pos_lambda = it->second->pos_lambda;
			jd.pos_penalty = it->second->pos_penalty;
			jd.ang_lambda = it->second->ang_lambda;
			jd.ang_penalty = it->second->ang_penalty;
			for (const auto owner : { jd.entity_a, jd.entity_b }) {
				if (auto* mc = motion.find(owner); mc && mc->reset_pending != 0) {
					mc->reset_pending = reset_pose_keep_solver_state;
				}
			}
		}
	}
	for (const auto& seed : seeds) {
		d.pending_contact_seeds.insert(d.pending_contact_seeds.end(), seed.contacts.begin(), seed.contacts.end());
		d.pending_body_seeds.insert(d.pending_body_seeds.end(), seed.bodies.begin(), seed.bodies.end());
	}
	return true;
}

auto gse::physics::initialize_joint_rest_orientations(data& d, write<transform_component>& transform) -> void {
	if (!d.joint_rest_orientations_pending) {
		return;
	}
	bool pending = false;
	for (auto& jd : d.joints.items()) {
		if (jd.rest_orientation_initialized || jd.type == vbd::joint_type::distance) {
			continue;
		}
		const auto* tc_a = transform.find(jd.entity_a);
		const auto* tc_b = transform.find(jd.entity_b);
		if (!tc_a || !tc_b) {
			pending = true;
			continue;
		}
		jd.rest_orientation = tc_b->orientation * conjugate(tc_a->orientation);
		jd.rest_orientation_initialized = true;
	}
	d.joint_rest_orientations_pending = pending;
}

auto gse::physics::create_joint(data& d, const id owner, const joint_definition& def) -> void {
	d.joints.add(owner, def);
	d.joint_rest_orientations_pending = true;
	++d.joints_generation;
}

auto gse::physics::remove_joint(data& d, const id owner) -> void {
	d.joints.remove(owner);
	++d.joints_generation;
}

auto gse::physics::query_transform(const shared_view<data> d, const id entity_id) -> std::optional<transform_snapshot> {
	const auto it = d.id_to_body_index.find(entity_id);
	if (it == d.id_to_body_index.end()) {
		return std::nullopt;
	}
	if (!gpu_solver_active(d)) {
		const auto cpu_bodies = d.vbd_solver.body_states();
		if (it->second >= cpu_bodies.size()) {
			return std::nullopt;
		}
		const auto& cpu_body = cpu_bodies[it->second];
		return transform_snapshot{
			.position = origin_from_com(cpu_body.position, cpu_body.orientation, cpu_body.com_local),
			.orientation = cpu_body.orientation,
		};
	}

	const auto body = d.gpu_solver.query_body_snapshot(it->second);
	if (!body) {
		return std::nullopt;
	}
	return transform_snapshot{
		.position = origin_from_com(body->position, body->orientation, body->com_local),
		.orientation = body->orientation,
	};
}

auto gse::physics::sim_transform(const transform_component& tc, const motion_component* mc, const interpolation_state& interpolation) -> transform_component {
	if (!mc || interpolation.readback_age_steps <= 0 || !is_dynamic(*mc)) {
		return tc;
	}

	const auto age = system_clock::fixed_dt() * static_cast<float>(interpolation.readback_age_steps);
	return interpolated_transform(tc, mc, vec3<displacement>{}, -age);
}

auto gse::physics::render_lag(const interpolation_state& interpolation) -> time_t<float, seconds> {
	if (!interpolation.advancing) {
		return {};
	}
	return system_clock::fixed_lag();
}

auto gse::physics::render_transform(const transform_component& tc, const motion_component* mc, const interpolation_state& interpolation) -> transform_component {
	return interpolated_transform(sim_transform(tc, mc, interpolation), mc, vec3<displacement>{}, render_lag(interpolation));
}

auto gse::physics::is_airborne(const shared_view<data> d, const id entity_id) -> bool {
	const auto it = d.id_to_body_index.find(entity_id);
	if (it == d.id_to_body_index.end() || it->second >= d.body_airborne.size()) {
		return true;
	}
	return d.body_airborne[it->second] != 0;
}

auto gse::physics::is_sleeping(const shared_view<data> d, const id entity_id) -> bool {
	const auto it = d.id_to_body_index.find(entity_id);
	if (it == d.id_to_body_index.end() || it->second >= d.body_sleeping.size()) {
		return false;
	}
	return d.body_sleeping[it->second] != 0;
}

auto gse::physics::solver_config_from_settings(const data& d) -> vbd::solver_config {
	assert(d.max_linear_step >= meters(1e-4f), "Physics.max_linear_step must be at least 1e-4 m: a zero or negative trust region freezes every body");
	assert(d.max_angular_step >= radians(1e-4f), "Physics.max_angular_step must be at least 1e-4 rad: a zero or negative trust region freezes every body");
	return {
		.iterations = static_cast<std::uint32_t>(d.solver_iterations),
		.alpha = d.solver_alpha,
		.beta = d.solver_beta,
		.ang_beta = d.solver_ang_beta,
		.gamma = d.solver_gamma,
		.post_stabilize = d.solver_post_stabilize ? 1u : 0u,
		.penalty_min = d.penalty_min,
		.penalty_max = d.penalty_max,
		.collision_margin = d.collision_margin,
		.stick_threshold = d.stick_threshold,
		.friction_coefficient = d.friction_coefficient,
		.velocity_sleep_threshold = d.velocity_sleep_threshold,
		.angular_sleep_threshold = d.angular_sleep_threshold,
		.speculative_margin = d.speculative_margin,
		.speculative_margin_floor = d.speculative_margin_floor,
		.convergence_threshold_linear = d.convergence_threshold_linear,
		.convergence_threshold_angular = d.convergence_threshold_angular,
		.convergence_speed_scale = d.convergence_speed_scale,
		.adaptive = d.adaptive_solver_iterations ? 1u : 0u,
		.use_jacobi = d.use_jacobi,
		.jacobi_omega = d.jacobi_omega,
		.max_linear_step = d.max_linear_step,
		.max_angular_step = d.max_angular_step,
		.trace_hashes = d.trace.hashes,
		.use_solve_fold = (d.gpu_solve_fold && !d.gpu_sweep_fold_bailed) ? 1u : 0u,
		.color_cap = static_cast<std::uint32_t>(d.gpu_color_cap < 0 ? d.gpu_color_cap_resolved : d.gpu_color_cap),
		.sweep_workgroups = static_cast<std::uint32_t>(d.gpu_sweep_workgroups),
		.trace_body = trace_body_index(d).value_or(0xFFFFFFFFu),
		.trace_island_convergence = d.trace.island_convergence ? 1u : 0u,
		.island_colored_sweep = d.gpu_island_colored_sweep ? 1u : 0u,
		.iterations_per_submit = static_cast<std::uint32_t>(d.gpu_solve_iterations_per_submit),
		.convergence_probe_iterations = static_cast<std::uint32_t>(d.convergence_probe_iterations),
		.convergence_probe_interval = static_cast<std::uint32_t>(d.convergence_probe_interval),
		.coupled_limit_normalized = d.solver_coupled_limit_normalized ? 1u : 0u,
		.joint_correction_speed = d.joint_correction_speed,
		.muscle_reset_activation = d.muscle_reset_activation ? 1u : 0u,
	};
}

auto gse::physics::trace_island_convergence(data& d) -> void {
	const auto generation = d.gpu_solver.retired_generation();
	if (generation == 0 || generation == d.island_convergence_generation) {
		return;
	}
	d.island_convergence_generation = generation;
	accumulate_island_convergence(d, d.gpu_solver.read_narrow_phase_debug().subspan(vbd::limits.state_island_convergence_base_index, vbd::limits.island_convergence_count));
	report_island_convergence(d);
}

auto gse::physics::accumulate_island_convergence(data& d, const std::span<const std::uint32_t> counts) -> void {
	std::ranges::transform(d.island_convergence_totals, counts, d.island_convergence_totals.begin(), std::plus{});
}

auto gse::physics::report_island_convergence(data& d) -> void {
	if (++d.island_convergence_samples < d.trace.island_convergence_ticks) {
		return;
	}

	const std::span<const std::uint64_t> totals = d.island_convergence_totals;
	const auto slots = vbd::limits.iteration_trace_slots;
	std::string fractions;
	double expected_iterations = 0.0;
	double previous_fraction = 0.0;
	std::size_t iterations = 0;
	const auto sampled = [](const auto& pair) {
		return std::get<0>(pair) > 0;
	};
	for (const auto [counted, under] : std::views::zip(totals.first(slots), totals.subspan(slots)) | std::views::take_while(sampled)) {
		const double fraction = static_cast<double>(under) / static_cast<double>(counted);
		expected_iterations += 1.0 - previous_fraction;
		previous_fraction = fraction;
		fractions += std::format("{}{:.3f}", iterations == 0 ? "" : " ", fraction);
		++iterations;
	}
	log::println(
		log::category::physics,
		"island convergence: ticks={} island_iterations={} under_tolerance_by_iteration=[{}] early_out_mean_iterations={:.2f} of {}",
		d.island_convergence_samples,
		totals.front(),
		fractions,
		expected_iterations,
		iterations
	);
	d.island_convergence_totals.fill(0);
	d.island_convergence_samples = 0;
}

auto gse::physics::trace_body_index(const data& d) -> std::optional<std::uint32_t> {
	if (d.trace.body == 0) {
		return std::nullopt;
	}
	const auto it = d.id_to_body_index.find(generate_temp_id(d.trace.body));
	return it == d.id_to_body_index.end() ? std::nullopt : std::optional(it->second);
}

auto gse::physics::trace_body_index(const shared_view<data> d) -> std::optional<std::uint32_t> {
	if (d.trace.body == 0) {
		return std::nullopt;
	}
	const auto it = d.id_to_body_index.find(generate_temp_id(d.trace.body));
	return it == d.id_to_body_index.end() ? std::nullopt : std::optional(it->second);
}

auto gse::physics::gpu_solver_active(const data& d) -> bool {
	return d.use_gpu_solver && d.gpu_solver.buffers_created();
}

auto gse::physics::gpu_solver_active(const shared_view<data> d) -> bool {
	return d.use_gpu_solver && d.gpu_solver.buffers_created();
}

auto gse::physics::gpu_solver_driving(const data& d) -> bool {
	return d.use_gpu_solver && d.gpu_solver.compute_initialized();
}

auto gse::physics::gpu_solver_driving(const shared_view<data> d) -> bool {
	return d.use_gpu_solver && d.gpu_solver.compute_initialized();
}

auto gse::physics::gpu_solver_frame_info_of(const data& d) -> gpu_solver_frame_info {
	gpu_solver_frame_info info{
		.snapshot = d.gpu_solver.render_body_buffer().handle(),
		.body_count = d.gpu_solver.body_count(),
		.body_stride = sizeof(vbd::body_state),
		.position_offset = static_cast<std::uint32_t>(std::meta::offset_of(^^vbd::body_state::position).bytes),
		.external_force_stamp_word = d.gpu_solver.external_force_stamp_word(),
	};
	for (std::uint32_t frame_index = 0; frame_index < gpu::max_frames_in_flight; ++frame_index) {
		info.external_force[frame_index] = d.gpu_solver.external_force_accumulator(frame_index).handle();
	}
	return info;
}

auto gse::physics::resolve_hull(const collision_shape& shape, const std::span<const convex_hull> hulls) -> const convex_hull* {
	const convex_hull* result = nullptr;
	match(shape).if_is([&](const hull_shape& s) {
		if (s.index < hulls.size()) {
			result = std::addressof(hulls[s.index]);
		}
	});
	return result;
}

auto gse::physics::body_mass_properties(const motion_component& mc, const collision_shape* shape, const convex_hull* hull) -> mass_properties {
	if (const auto* body = std::get_if<dynamic_body>(&mc.body); body && body->distribution) {
		return {
			.inv_inertia_body = body->distribution->tensor.inverse(),
			.centroid = body->distribution->center
		};
	}
	if (shape == nullptr) {
		return {};
	}
	return mass_properties_of(*shape, mass_of(mc), hull);
}

auto gse::physics::build_mass_properties(const body_build_view& view, std::vector<mass_properties>& out) -> void {
	const auto body_count = view.motions.size();

	const bool collision_order_matches =
		view.collisions.size() == body_count && std::ranges::equal(view.motion_owners, view.collision_owners);

	if (collision_order_matches) {
		out.resize(body_count);
		task::parallel_invoke_range(
			0,
			body_count,
			[&](std::size_t i) {
				out[i] = body_mass_properties(
					view.motions[i],
					std::addressof(view.collisions[i].shape),
					resolve_hull(view.collisions[i].shape, view.hulls)
				);
			},
			trace_id<"physics::mass_props_fill">()
		);
		return;
	}

	out.resize(body_count);
	std::flat_map<id, std::uint32_t> body_by_owner;
	std::vector<std::pair<id, std::uint32_t>> staging;
	staging.reserve(body_count);
	for (std::size_t i = 0; i < body_count; ++i) {
		out[i] = body_mass_properties(view.motions[i], nullptr, nullptr);
		staging.emplace_back(view.motion_owners[i], static_cast<std::uint32_t>(i));
	}
	body_by_owner.insert(staging.begin(), staging.end());

	for (std::size_t j = 0; j < view.collisions.size(); ++j) {
		const auto it = body_by_owner.find(view.collision_owners[j]);
		if (it == body_by_owner.end()) {
			continue;
		}
		out[it->second] = body_mass_properties(
			view.motions[it->second],
			std::addressof(view.collisions[j].shape),
			resolve_hull(view.collisions[j].shape, view.hulls)
		);
	}
}

auto gse::physics::body_scan_fill::active(const std::size_t body_count) const -> bool {
	return entries.size() == body_count;
}

auto gse::physics::body_scan_fill::filled(const std::size_t body_index) const -> bool {
	return !sparse || entries[body_index].locked != 0 || entries[body_index].reset_pending != 0;
}

auto gse::physics::body_state_of(const motion_component& mc, const transform_component& tc, const mass_properties& props, const std::uint32_t sleep_counter) -> vbd::body_state {
	const auto* dyn = std::get_if<dynamic_body>(&mc.body);
	const bool is_static_body = std::holds_alternative<static_body>(mc.body);
	const auto com = com_from_origin(tc.position, tc.orientation, props.centroid);
	const auto inv_inertia = inv_inertial_tensor(props.inv_inertia_body, tc.orientation);
	return {
		.predicted_position = com,
		.predicted_orientation = tc.orientation,
		.mass = dyn ? dyn->mass : kilograms(0.f),
		.locked = dyn == nullptr ? 1u : 0u,
		.old_orientation = tc.orientation,
		.velocity = is_static_body ? vec3<velocity>{} : mc.current_velocity,
		.angular_velocity = is_static_body ? vec3<angular_velocity>{} : mc.angular_velocity,
		.update_orientation = (dyn && dyn->update_orientation && is_rotatable(inv_inertia)) ? 1u : 0u,
		.sleep_counter = sleep_counter,
		.inertia_target = com,
		.angular_inertia_target = tc.orientation,
		.inv_inertia = inv_inertia,
		.position = com,
		.old_position = com,
		.orientation = tc.orientation,
		.affected_by_gravity = (dyn && dyn->affected_by_gravity) ? 1u : 0u,
		.accel_weight = 0.f,
		.restitution = dyn ? dyn->restitution : 0.f,
		.com_local = props.centroid,
		.reset_pending = mc.reset_pending,
	};
}

auto gse::physics::build_body_states(const body_build_view& view, const sleep_counter_table& sleep_counters, std::vector<vbd::body_state>& bodies, std::flat_map<id, std::uint32_t>& id_to_body_index, std::vector<std::pair<id, std::uint32_t>>& id_to_body_index_entries, std::vector<std::uint8_t>& has_transform, const body_scan_fill& scan) -> bool {
	const auto body_count = view.motions.size();
	const bool write_scan = scan.active(body_count);
	const bool sparse = write_scan && scan.sparse;
	assert(
		view.mass_props.size() == body_count,
		"body_build_view carries {} mass properties for {} bodies; call build_mass_properties first",
		view.mass_props.size(),
		body_count
	);

	bodies.resize(body_count);
	has_transform.assign(body_count, 0);

	std::vector<std::pair<id, std::uint32_t>> id_to_body_index_staging(body_count);

	const bool transform_order_matches =
		view.transforms.size() == body_count && std::ranges::equal(view.motion_owners, view.transform_owners);

	std::flat_map<id, std::uint32_t> transform_by_owner;
	if (!transform_order_matches) {
		std::vector<std::pair<id, std::uint32_t>> staging;
		staging.reserve(view.transform_owners.size());
		for (std::size_t i = 0; i < view.transform_owners.size(); ++i) {
			staging.emplace_back(view.transform_owners[i], static_cast<std::uint32_t>(i));
		}
		transform_by_owner.insert(staging.begin(), staging.end());
	}

	const auto sleep_view = sleep_counters.view(view.motion_owners);
	std::atomic<bool> index_differs = false;

	task::parallel_invoke_range(
		0,
		body_count,
		[&](std::size_t i) {
			const auto& mc = view.motions[i];
			const auto eid = view.motion_owners[i];
			const transform_component* tc = nullptr;
			if (transform_order_matches) {
				tc = std::addressof(view.transforms[i]);
			}
			else if (const auto ti = transform_by_owner.find(eid); ti != transform_by_owner.end()) {
				tc = std::addressof(view.transforms[ti->second]);
			}
			if (!tc) {
				index_differs.store(true, std::memory_order_relaxed);
				bodies[i] = {
					.locked = 1u,
					.update_orientation = 0u,
					.affected_by_gravity = 0u,
				};
				if (write_scan) {
					scan.entries[i] = { .locked = 1u };
				}
				return;
			}
			id_to_body_index_staging[i] = { eid, static_cast<std::uint32_t>(i) };
			has_transform[i] = 1;
			if (i >= id_to_body_index_entries.size() || id_to_body_index_entries[i] != id_to_body_index_staging[i]) {
				index_differs.store(true, std::memory_order_relaxed);
			}

			const auto* dyn = std::get_if<dynamic_body>(&mc.body);
			const bool locked = dyn == nullptr;
			if (write_scan) {
				scan.entries[i] = {
					.locked = locked ? 1u : 0u,
					.reset_pending = mc.reset_pending,
				};
			}
			if (sparse && !locked && mc.reset_pending == 0) {
				return;
			}

			const auto sc = sleep_view ? (*sleep_view)[i] : sleep_counters.get(eid);
			bodies[i] = body_state_of(mc, *tc, view.mass_props[i], sc);
		},
		trace_id<"physics::body_states_fill">()
	);

	if (!index_differs.load(std::memory_order_relaxed) && id_to_body_index_entries.size() == body_count && id_to_body_index.size() == body_count) {
		return false;
	}

	std::size_t kept = 0;
	bool unchanged = id_to_body_index.size() == id_to_body_index_entries.size();
	for (std::size_t i = 0; i < body_count && unchanged; ++i) {
		if (has_transform[i] == 0) {
			continue;
		}
		unchanged = kept < id_to_body_index_entries.size() && id_to_body_index_entries[kept] == id_to_body_index_staging[i];
		++kept;
	}
	if (unchanged && kept == id_to_body_index_entries.size()) {
		return false;
	}

	trace::scope_guard _{ trace_id<"physics::body_index_rebuild">() };
	std::vector<std::pair<id, std::uint32_t>> entries;
	entries.reserve(body_count);
	for (std::size_t i = 0; i < body_count; ++i) {
		if (has_transform[i] != 0) {
			entries.push_back(id_to_body_index_staging[i]);
		}
	}
	id_to_body_index.clear();
	id_to_body_index.insert(entries.begin(), entries.end());
	id_to_body_index_entries = std::move(entries);
	return true;
}

auto gse::physics::shape_bounds_of(const collision_component& cc, const transform_component& tc, const std::span<const convex_hull> hulls, const std::span<const std::uint32_t> hull_offsets, vec3<displacement>& shape_params, std::uint32_t& hull_offset) -> bounding_box {
	bounding_box bb;
	match(cc.shape)
		.if_is([&](const box_shape& s) {
			bb = bounding_box(tc, s);
		})
		.else_if_is([&](const sphere_shape& s) {
			bb = bounding_box(tc, s);
			shape_params = vec3<displacement>(s.radius, displacement{}, displacement{});
		})
		.else_if_is([&](const capsule_shape& s) {
			bb = bounding_box(tc, s);
			shape_params = vec3<displacement>(s.radius, s.half_height, displacement{});
		})
		.else_if_is([&](const hull_shape& s) {
			if (const auto* hull = resolve_hull(cc.shape, hulls)) {
				bb = bounding_box(tc, *hull);
			}
			if (s.index < hull_offsets.size()) {
				hull_offset = hull_offsets[s.index];
			}
		});
	return bb;
}

auto gse::physics::rest_max_half_extent(const collision_component& cc, const std::span<const convex_hull> hulls, const std::span<const std::uint32_t> hull_offsets) -> displacement {
	vec3<displacement> shape_params;
	std::uint32_t hull_offset = 0;
	const auto he = shape_bounds_of(cc, transform_component{}, hulls, hull_offsets, shape_params, hull_offset).half_extents();
	return std::max({ he.x(), he.y(), he.z() });
}

auto gse::physics::write_body_bounds(vbd::body_state& b, const collision_component& cc, const std::span<const convex_hull> hulls, const std::span<const std::uint32_t> hull_offsets) -> displacement {
	vec3<displacement> shape_params;
	std::uint32_t hull_offset = 0;
	const transform_component body_tc{
		.position = origin_from_com(b.position, b.orientation, b.com_local),
		.orientation = b.orientation,
	};
	const auto bb = shape_bounds_of(cc, body_tc, hulls, hull_offsets, shape_params, hull_offset);
	const auto [max, min] = bb.aabb();
	b.shape_kind = static_cast<std::uint32_t>(cc.shape.index());
	b.shape_params = shape_params;
	b.hull_offset = hull_offset;
	b.half_extents = bb.half_extents();
	b.aabb_min = min;
	b.aabb_max = max;
	return std::max({ b.half_extents.x(), b.half_extents.y(), b.half_extents.z() });
}

auto gse::physics::build_body_bounds(const body_build_view& view, const std::flat_map<id, std::uint32_t>& id_to_body_index, const std::span<const std::uint8_t> has_transform, const std::span<vbd::body_state> bodies, const body_scan_fill& scan) -> void {
	const bool write_scan = scan.active(bodies.size());
	const bool sparse = write_scan && scan.sparse;
	const auto write_bounds = [&](const std::size_t index, const collision_component& cc) {
		if (sparse && !scan.filled(index)) {
			scan.entries[index].max_half_extent = rest_max_half_extent(cc, view.hulls, view.hull_offsets);
			return;
		}
		const auto extent = write_body_bounds(bodies[index], cc, view.hulls, view.hull_offsets);
		if (write_scan) {
			scan.entries[index].max_half_extent = extent;
		}
	};
	const auto reset_bounds = [&](const std::size_t index) {
		if (sparse && !scan.filled(index)) {
			return;
		}
		bodies[index].aabb_min = vec3<position>(meters(1e30f));
		bodies[index].aabb_max = vec3<position>(meters(-1e30f));
	};

	if (std::ranges::equal(view.collision_owners, view.motion_owners)) {
		task::parallel_invoke_range(
			0,
			bodies.size(),
			[&](std::size_t i) {
				reset_bounds(i);
				if (const auto& cc = view.collisions[i]; cc.resolve_collisions && has_transform[i] != 0) {
					write_bounds(i, cc);
				}
			},
			trace_id<"physics::body_bounds_fill">()
		);
		return;
	}

	task::parallel_invoke_range(
		0,
		bodies.size(),
		[&](std::size_t i) {
			reset_bounds(i);
		},
		trace_id<"physics::body_bounds_reset">()
	);

	task::parallel_invoke_range(
		0,
		view.collisions.size(),
		[&](std::size_t i) {
			const auto& cc = view.collisions[i];
			if (!cc.resolve_collisions) {
				return;
			}
			const auto it = id_to_body_index.find(view.collision_owners[i]);
			if (it == id_to_body_index.end() || has_transform[it->second] == 0) {
				return;
			}
			write_bounds(it->second, cc);
		},
		trace_id<"physics::body_bounds_fill">()
	);
}

auto gse::physics::build_joint_constraints(const std::span<joint_definition> definitions, const std::flat_map<id, std::uint32_t>& id_to_body_index, const std::span<const vbd::body_state> bodies, std::vector<vbd::joint_constraint>& out, std::vector<std::uint32_t>* definition_slots) -> void {
	constexpr auto unresolved = std::numeric_limits<std::uint32_t>::max();
	const auto count = definitions.size();
	auto* definition_data = definitions.data();

	std::vector<std::pair<std::uint32_t, std::uint32_t>> resolved(count, { unresolved, unresolved });
	auto* resolved_data = resolved.data();

	task::coarse_parallel(
		count,
		64,
		[definition_data, resolved_data, &id_to_body_index, bodies](const std::size_t i) {
			auto& jd = definition_data[i];
			const auto it_a = id_to_body_index.find(jd.entity_a);
			const auto it_b = id_to_body_index.find(jd.entity_b);
			if (it_a == id_to_body_index.end() || it_b == id_to_body_index.end()) {
				return;
			}

			if (!jd.rest_orientation_initialized && jd.type != vbd::joint_type::distance) {
				jd.rest_orientation = bodies[it_b->second].orientation * conjugate(bodies[it_a->second].orientation);
				jd.rest_orientation_initialized = true;
			}

			resolved_data[i] = { it_a->second, it_b->second };
		},
		trace_id<"physics::resolve_joint_bodies">()
	);

	std::vector<std::uint32_t> slots(count);
	auto* slot_data = slots.data();
	std::uint32_t kept = 0;
	for (std::size_t i = 0; i < count; ++i) {
		slot_data[i] = kept;
		if (resolved_data[i].first != unresolved) {
			++kept;
		}
	}

	if (definition_slots) {
		definition_slots->resize(count);
		for (std::size_t i = 0; i < count; ++i) {
			(*definition_slots)[i] = resolved_data[i].first != unresolved ? slot_data[i] : unresolved;
		}
	}

	out.resize(kept);
	auto* out_data = out.data();

	task::coarse_parallel(
		count,
		64,
		[definition_data, resolved_data, slot_data, out_data, unresolved](const std::size_t i) {
			const auto [body_index_a, body_index_b] = resolved_data[i];
			if (body_index_a == unresolved) {
				return;
			}

			const auto& jd = definition_data[i];
			out_data[slot_data[i]] = {
				.body_a = body_index_a,
				.body_b = body_index_b,
				.type = jd.type,
				.limited_rows = jd.limited_rows,
				.local_anchor_a = jd.local_anchor_a,
				.local_anchor_b = jd.local_anchor_b,
				.local_axis_a = jd.local_axis_a,
				.local_axis_b = jd.local_axis_b,
				.target_distance = jd.target_distance,
				.compliance = jd.compliance,
				.damping = jd.damping,
				.limit_lower = jd.limit_lower,
				.limit_upper = jd.limit_upper,
				.rest_orientation = jd.rest_orientation,
				.pos_lambda = jd.pos_lambda,
				.pos_penalty = jd.pos_penalty,
				.ang_lambda = jd.ang_lambda,
				.ang_penalty = jd.ang_penalty,
				.soft_ang_stiffness = jd.soft_ang_stiffness,
				.drive_target = jd.drive_target,
				.drive_stiffness = jd.drive_stiffness,
				.drive_damping = jd.drive_damping,
				.drive_max_torque = jd.drive_max_torque,
				.curve_words = jd.curve_words,
			};
		},
		trace_id<"physics::write_joint_constraints">()
	);
}

auto gse::physics::make_muscle_definition(const muscle_spec& spec) -> muscle_definition {
	const auto& p = spec.properties;
	return {
		.path = spec.path,
		.path_count = std::min<std::uint32_t>(spec.path_count, max_muscle_path_points),
		.wraps = spec.wraps,
		.wrap_count = std::min<std::uint32_t>(spec.wrap_count, max_muscle_wraps),
		.max_force = p.max_isometric_force,
		.optimal_fiber_length = p.optimal_fiber_length,
		.tendon_slack_length = p.tendon_slack_length,
		.pennation_at_optimal = p.pennation_at_optimal,
		.max_contraction_velocity = p.optimal_fiber_length * p.max_contraction_rate,
		.tendon_shape = p.tendon_strain_at_max_force ? vbd::tendon_shape_of(*p.tendon_strain_at_max_force) : 0.f,
	};
}

auto gse::physics::resolve_muscle_frames(const data& d, muscle_definition& md) -> bool {
	const auto path = std::span(md.path).first(md.path_count);
	for (std::size_t k = 0; k < path.size(); ++k) {
		auto& attachment = path[k];
		if (!attachment.frame) {
			continue;
		}
		const auto* joint = d.joints.try_get(attachment.entity);
		if (!joint) {
			return false;
		}
		assert(joint->type == vbd::joint_type::coupled, "a muscle frame point names a joint that is not a coupled joint");
		const std::uint32_t frame_count = d.curve_words[joint->curve_words + vbd::limits.coupled_frame_count_index];
		assert(*attachment.frame < frame_count, "muscle frame point {} is past the joint's {} frames", *attachment.frame, frame_count);
		const bool child_on_path = std::ranges::any_of(path, [joint](const muscle_attachment& other) {
			return !other.frame && other.entity == joint->entity_b;
		});
		assert(child_on_path, "a moving path point needs its joint's child body as a fixed point on the same path");
		md.frames[k] = muscle_frame{
			.words = joint->curve_words + d.curve_words[joint->curve_words + vbd::limits.coupled_header_uints + *attachment.frame],
			.body = joint->entity_b,
		};
		assert(md.frames[k]->words - d.curve_words[md.frames[k]->words] == joint->curve_words, "muscle frame {} does not lead back to its joint's curve words; the solver could not share the joint's coupled Newton with it", *attachment.frame);
		attachment = {
			.entity = joint->entity_a,
			.local_point = attachment.local_point,
		};
	}
	return true;
}

auto gse::physics::build_muscle_constraints(const std::span<const muscle_definition> definitions, const std::flat_map<id, std::uint32_t>& id_to_body_index, std::vector<vbd::muscle_constraint>& out, std::vector<vbd::muscle_path_point>& out_points, std::vector<std::uint32_t>* definition_slots) -> void {
	constexpr auto unresolved = std::numeric_limits<std::uint32_t>::max();
	out.clear();
	out_points.clear();
	if (definition_slots) {
		definition_slots->assign(definitions.size(), unresolved);
	}
	std::array<std::uint32_t, max_muscle_path_points> bodies{};
	std::array<std::uint32_t, max_muscle_path_points> frame_bodies{};
	for (std::size_t i = 0; i < definitions.size(); ++i) {
		const auto& md = definitions[i];
		if (md.path_count < 2) {
			continue;
		}
		const auto path = std::span(md.path).first(md.path_count);
		std::size_t resolved = 0;
		for (; resolved < path.size(); ++resolved) {
			const auto it = id_to_body_index.find(path[resolved].entity);
			if (it == id_to_body_index.end()) {
				break;
			}
			bodies[resolved] = it->second;
			if (const auto& frame = md.frames[resolved]) {
				const auto frame_it = id_to_body_index.find(frame->body);
				if (frame_it == id_to_body_index.end()) {
					break;
				}
				frame_bodies[resolved] = frame_it->second;
			}
		}
		if (resolved != path.size()) {
			continue;
		}
		const auto wraps = std::span(md.wraps).first(md.wrap_count);
		std::array<std::uint32_t, max_muscle_wraps> wrap_bodies{};
		std::size_t wraps_resolved = 0;
		for (; wraps_resolved < wraps.size(); ++wraps_resolved) {
			const auto it = id_to_body_index.find(wraps[wraps_resolved].entity);
			if (it == id_to_body_index.end()) {
				break;
			}
			wrap_bodies[wraps_resolved] = it->second;
		}
		if (wraps_resolved != wraps.size()) {
			continue;
		}
		std::optional<std::size_t> first_moving;
		for (std::size_t k = 0; k < path.size(); ++k) {
			if (!md.frames[k]) {
				continue;
			}
			if (!first_moving) {
				assert(std::ranges::contains(std::span(bodies).first(path.size()), frame_bodies[k]), "muscle path point {} moves with body {}, which carries no point of the path; the solver only couples a muscle to its path bodies", k, frame_bodies[k]);
				first_moving = k;
				continue;
			}
			const auto& shared = *md.frames[*first_moving];
			assert(md.frames[k]->words == shared.words && md.frames[k]->body == shared.body && bodies[k] == bodies[*first_moving], "muscle path points {} and {} move with different frames; the solver evaluates one moving frame per muscle", *first_moving, k);
		}
		if (definition_slots) {
			(*definition_slots)[i] = static_cast<std::uint32_t>(out.size());
		}
		out.push_back({
			.path_first = static_cast<std::uint32_t>(out_points.size()),
			.path_count = md.path_count,
			.excitation = md.excitation,
			.activation = md.activation,
			.max_force = md.max_force,
			.optimal_fiber_length = md.optimal_fiber_length,
			.tendon_slack_length = md.tendon_slack_length,
			.pennation_at_optimal = md.pennation_at_optimal,
			.max_contraction_velocity = md.max_contraction_velocity,
			.wrap_count = md.wrap_count,
			.tendon_shape = md.tendon_shape,
			.fiber_projection_start = md.fiber_projection,
		});
		for (std::size_t k = 0; k < path.size(); ++k) {
			out_points.push_back({
				.body = bodies[k],
				.local_point = path[k].local_point,
				.frame_words = md.frames[k] ? md.frames[k]->words : vbd::limits.no_curve_words,
				.frame_body = md.frames[k] ? frame_bodies[k] : 0u,
			});
		}
		for (std::size_t w = 0; w < wraps.size(); ++w) {
			out_points.push_back({
				.body = wrap_bodies[w],
				.local_point = wraps[w].cylinder.center,
				.frame_words = md.wrap_words[w],
			});
		}
	}
}

auto gse::physics::intern_muscle_wraps(data& d, muscle_definition& md) -> void {
	for (std::uint32_t w = 0; w < md.wrap_count; ++w) {
		const auto& c = md.wraps[w].cylinder;
		assert(c.first_segment < c.segment_end && c.segment_end < md.path_count, "muscle wrap {} spans segments [{}, {}) of a {}-point path", w, c.first_segment, c.segment_end, md.path_count);
		assert(c.side.z() == 0.f && std::abs(c.side.x()) + std::abs(c.side.y()) <= 1.f && (c.side.x() == 0.f || c.side.y() == 0.f), "muscle wrap {} side must be zero or one signed cylinder x or y axis", w);
		const auto fixed = std::ranges::none_of(std::span(md.frames).first(md.path_count), [](const std::optional<muscle_frame>& f) {
			return f.has_value();
		});
		assert(fixed, "muscle wrap {} sits on a path with a moving point; the wrap walk reads fixed points only", w);
		std::vector<std::uint32_t> block(vbd::limits.wrap_uints);
		for (std::uint32_t i = 0; i < 4; ++i) {
			block[i] = std::bit_cast<std::uint32_t>(c.orientation[i]);
		}
		block[vbd::limits.wrap_radius_index] = std::bit_cast<std::uint32_t>(c.radius / meters(1.f));
		block[vbd::limits.wrap_half_length_index] = std::bit_cast<std::uint32_t>(c.half_length / meters(1.f));
		block[vbd::limits.wrap_side_index] = std::bit_cast<std::uint32_t>(c.side.x());
		block[vbd::limits.wrap_side_index + 1] = std::bit_cast<std::uint32_t>(c.side.y());
		block[vbd::limits.wrap_first_segment_index] = c.first_segment;
		block[vbd::limits.wrap_segment_end_index] = c.segment_end;
		md.wrap_words[w] = intern_curve_block(d, std::move(block));
	}
}

auto gse::physics::pack_gpu_hulls(const std::span<const convex_hull> hulls, std::vector<std::uint32_t>& out_data, std::vector<std::uint32_t>& out_offsets) -> void {
	using vbd::limits;
	out_data.clear();
	out_offsets.assign(hulls.size(), 0u);
	std::map<std::vector<std::uint32_t>, std::uint32_t> interned;
	std::vector<std::uint32_t> words;
	for (std::size_t i = 0; i < hulls.size(); ++i) {
		const auto& hull = hulls[i];
		const auto vertex_count = static_cast<std::uint32_t>(hull.vertices.size());
		const auto face_count = static_cast<std::uint32_t>(hull.face_normals.size());
		const auto edge_count = static_cast<std::uint32_t>(hull.edge_a.size());

		const auto vertices_at = limits.hull_header_uints;
		const auto planes_at = vertices_at + vertex_count * 4;
		const auto faces_at = planes_at + face_count * 4;
		const auto loops_at = faces_at + face_count;
		const auto indices_per_word = 32u / limits.hull_index_bits;
		const auto edges_at = loops_at + static_cast<std::uint32_t>((hull.face_loop.size() + indices_per_word - 1) / indices_per_word);
		const auto edge_faces_at = edges_at + edge_count;

		words.assign(edge_faces_at + edge_count, 0u);
		words[limits.hull_edge_faces_index] = edge_faces_at;
		words[limits.hull_vertex_count_index] = vertex_count;
		words[limits.hull_face_count_index] = face_count;
		words[limits.hull_edge_count_index] = edge_count;
		words[limits.hull_vertices_index] = vertices_at;
		words[limits.hull_planes_index] = planes_at;
		words[limits.hull_faces_index] = faces_at;
		words[limits.hull_loops_index] = loops_at;
		words[limits.hull_edges_index] = edges_at;

		for (std::uint32_t v = 0; v < vertex_count; ++v) {
			const auto& p = hull.vertices[v];
			words[vertices_at + v * 4 + 0] = std::bit_cast<std::uint32_t>(p.x().as<meters>());
			words[vertices_at + v * 4 + 1] = std::bit_cast<std::uint32_t>(p.y().as<meters>());
			words[vertices_at + v * 4 + 2] = std::bit_cast<std::uint32_t>(p.z().as<meters>());
		}
		for (std::uint32_t f = 0; f < face_count; ++f) {
			const auto& n = hull.face_normals[f];
			words[planes_at + f * 4 + 0] = std::bit_cast<std::uint32_t>(n.x());
			words[planes_at + f * 4 + 1] = std::bit_cast<std::uint32_t>(n.y());
			words[planes_at + f * 4 + 2] = std::bit_cast<std::uint32_t>(n.z());
			words[planes_at + f * 4 + 3] = std::bit_cast<std::uint32_t>(hull.face_offsets[f].as<meters>());
			words[faces_at + f] = static_cast<std::uint32_t>(hull.face_first[f]) | static_cast<std::uint32_t>(hull.face_count[f]) << limits.hull_index_bits;
		}
		for (std::size_t k = 0; k < hull.face_loop.size(); ++k) {
			words[loops_at + k / indices_per_word] |= static_cast<std::uint32_t>(hull.face_loop[k]) << (limits.hull_index_bits * (k % indices_per_word));
		}
		for (std::uint32_t e = 0; e < edge_count; ++e) {
			words[edges_at + e] = static_cast<std::uint32_t>(hull.edge_a[e]) | static_cast<std::uint32_t>(hull.edge_b[e]) << limits.hull_index_bits;
			words[edge_faces_at + e] = static_cast<std::uint32_t>(hull.edge_face_a[e]) | static_cast<std::uint32_t>(hull.edge_face_b[e]) << limits.hull_index_bits;
		}

		const auto [it, inserted] = interned.try_emplace(words, static_cast<std::uint32_t>(out_data.size()));
		if (inserted) {
			out_data.insert(out_data.end(), words.begin(), words.end());
		}
		out_offsets[i] = it->second;
	}
}

auto gse::physics::apply_joint_drive(joint_definition& jd, const joint_drive_component& drive) -> void {
	if (!drive.enabled) {
		jd.drive_stiffness = {};
		return;
	}
	jd.drive_target = drive.target;
	jd.drive_stiffness = drive.stiffness;
	jd.drive_damping = drive.damping;
	jd.drive_max_torque = drive.max_torque;
}

auto gse::physics::apply_muscle_excitation(muscle_definition& md, const muscle_component& muscle) -> bool {
	if (md.excitation == muscle.excitation) {
		return false;
	}
	md.excitation = muscle.excitation;
	return true;
}

auto gse::physics::build_body_filters(const std::span<const id> collision_owners, const std::span<const collision_component> collisions, const std::flat_map<id, std::uint32_t>& id_to_body_index, const std::size_t body_count, std::vector<vbd::body_collision_filter>& out) -> void {
	out.assign(body_count, vbd::body_collision_filter{});
	std::flat_map<id, std::uint32_t> group_slots;
	for (std::size_t i = 0; i < collisions.size(); ++i) {
		const auto& filter = collisions[i].filter;
		if (!filter.group.exists()) {
			continue;
		}
		const auto body = id_to_body_index.find(collision_owners[i]);
		if (body == id_to_body_index.end()) {
			continue;
		}
		const auto group = group_slots.try_emplace(filter.group, static_cast<std::uint32_t>(group_slots.size())).first->second;
		out[body->second] = {
			.group = group,
			.layers = filter.layers,
			.mask = filter.mask,
		};
	}
}

auto gse::physics::build_non_colliding_slots(const std::flat_set<std::pair<std::uint64_t, std::uint64_t>>& pairs, const std::flat_map<id, std::uint32_t>& id_to_body_index, std::vector<std::pair<std::uint32_t, std::uint32_t>>& out) -> void {
	out.clear();
	const auto slot_of = [&](const std::uint64_t entity) {
		const auto it = id_to_body_index.find(generate_temp_id(entity));
		return it == id_to_body_index.end() ? std::nullopt : std::optional(it->second);
	};
	for (const auto& [a, b] : pairs) {
		const auto slot_a = slot_of(a);
		const auto slot_b = slot_of(b);
		if (slot_a && slot_b) {
			out.emplace_back(std::min(*slot_a, *slot_b), std::max(*slot_a, *slot_b));
		}
	}
	std::ranges::sort(out);
	const auto duplicates = std::ranges::unique(out);
	out.erase(duplicates.begin(), duplicates.end());
}

auto gse::physics::resolve_body_slot(const std::flat_map<id, std::uint32_t>& id_to_body_index, const body_slot_cache& cache, const std::size_t i, const id owner) -> std::optional<std::uint32_t> {
	const bool cached = i < cache.slots.size();
	if (cached) {
		if (const auto slot = cache.slots[i]; slot < cache.body_owners.size() && slot < cache.has_transform.size() && cache.body_owners[slot] == owner && cache.has_transform[slot] != 0) {
			return slot;
		}
	}
	const auto it = id_to_body_index.find(owner);
	if (it == id_to_body_index.end()) {
		return std::nullopt;
	}
	if (cached) {
		cache.slots[i] = it->second;
	}
	return it->second;
}

auto gse::physics::build_motor_constraints(const std::span<const motor_input> motors, const std::flat_map<id, std::uint32_t>& id_to_body_index, const std::span<const std::uint8_t> body_airborne, const std::span<vbd::body_state> bodies, std::vector<vbd::velocity_motor_constraint>& out, const body_slot_cache& cache, const body_scan_fill& scan) -> void {
	out.clear();

	constexpr auto unresolved = std::numeric_limits<std::uint32_t>::max();
	std::vector<std::uint32_t> resolved(motors.size(), unresolved);
	auto* resolved_data = resolved.data();
	const auto* motor_data = motors.data();
	const bool scan_active = scan.active(bodies.size());
	task::coarse_parallel(
		motors.size(),
		64,
		[motor_data, resolved_data, &id_to_body_index, &cache, &scan, scan_active, bodies, body_airborne](const std::size_t i) {
			const auto& [eid, mt] = motor_data[i];
			const auto slot = resolve_body_slot(id_to_body_index, cache, i, eid);
			if (!slot) {
				return;
			}
			const auto idx = *slot;
			if ((scan_active ? scan.entries[idx].locked : bodies[idx].locked) != 0u) {
				return;
			}
			if (mt.requires_ground_contact && idx < body_airborne.size() && body_airborne[idx] != 0) {
				return;
			}
			resolved_data[i] = idx;
		},
		trace_id<"physics::resolve_motor_bodies">()
	);

	constexpr std::size_t chunk = 2048;
	const std::size_t chunk_count = (motors.size() + chunk - 1) / chunk;
	std::vector<std::size_t> offsets(chunk_count + 1, 0);
	for (std::size_t c = 0; c < chunk_count; ++c) {
		const auto begin = c * chunk;
		const auto end = std::min(motors.size(), begin + chunk);
		std::size_t count = 0;
		for (std::size_t i = begin; i < end; ++i) {
			count += resolved[i] != unresolved ? 1u : 0u;
		}
		offsets[c + 1] = offsets[c] + count;
	}
	out.resize(offsets[chunk_count]);

	auto* out_data = out.data();
	const auto* offsets_data = offsets.data();
	const auto motor_count = motors.size();
	task::coarse_parallel(
		chunk_count,
		1,
		[motor_data, resolved_data, offsets_data, out_data, bodies, motor_count, &scan, scan_active](const std::size_t c) {
			const auto begin = c * chunk;
			const auto end = std::min(motor_count, begin + chunk);
			auto cursor = offsets_data[c];
			for (std::size_t i = begin; i < end; ++i) {
				const auto idx = resolved_data[i];
				if (idx == unresolved) {
					continue;
				}
				const auto& mt = motor_data[i].motor;

				if ((!scan_active || scan.filled(idx)) && bodies[idx].sleeping() && magnitude(mt.velocity_drive_target) > meters_per_second(.01f)) {
					bodies[idx].sleep_counter = 0;
				}

				out_data[cursor++] = {
					.body_index = idx,
					.horizontal_only = mt.horizontal_only ? 1u : 0u,
					.target_velocity = mt.velocity_drive_target,
					.compliance = mt.compliance,
					.max_force = mt.max_force,
				};
			}
		},
		trace_id<"physics::write_motor_constraints">()
	);
}

auto gse::physics::collect_collision_objects(write<transform_component>& transform, write<collision_component>& collision, write<motion_component>& motion, const std::flat_map<id, std::uint32_t>& id_to_body_index, const std::span<const convex_hull> hulls) -> std::vector<collision_pair> {
	trace::scope_guard _{ trace_id<"vbd_cpu::collect_objects">() };
	std::vector<collision_pair> objects;
	objects.reserve(collision.size());
	const auto collision_ids = collision.owner_ids();
	const bool order_matches =
		transform.size() == collision.size() && std::ranges::equal(collision_ids, transform.owner_ids());
	for (std::size_t i = 0; i < collision.size(); ++i) {
		auto& cc = collision[i];
		if (!cc.resolve_collisions) {
			continue;
		}
		const auto eid = collision_ids[i];
		const auto* tc = order_matches ? std::addressof(transform[i]) : transform.find(eid);
		if (!tc) {
			continue;
		}
		const auto body_it = id_to_body_index.find(eid);
		if (body_it == id_to_body_index.end()) {
			continue;
		}
		const auto* mc = motion.find(eid);
		const auto* dyn = mc ? std::get_if<dynamic_body>(&mc->body) : nullptr;
		const auto* hull = resolve_hull(cc.shape, hulls);
		objects.push_back({
			.owner = eid,
			.box = world_aabb_of(*tc, cc, hull),
			.tc = tc,
			.cc = &cc,
			.hull = hull,
			.body_index = body_it->second,
			.restitution = dyn ? dyn->restitution : 0.f,
		});
	}
	return objects;
}

auto gse::physics::non_colliding_pairs_of(const std::span<const joint_definition> joints, read<collision_exclusion>& exclusions) -> std::flat_set<std::pair<std::uint64_t, std::uint64_t>> {
	std::vector<std::pair<std::uint64_t, std::uint64_t>> staging;
	staging.reserve(joints.size() + exclusions.size());
	const auto add = [&staging](const id entity_a, const id entity_b) {
		const auto a = entity_a.number();
		const auto b = entity_b.number();
		staging.emplace_back(std::min(a, b), std::max(a, b));
	};
	for (const auto& jd : joints) {
		add(jd.entity_a, jd.entity_b);
	}
	for (std::size_t i = 0; i < exclusions.size(); ++i) {
		add(exclusions[i].entity_a, exclusions[i].entity_b);
	}
	return { staging.begin(), staging.end() };
}

auto gse::physics::build_pair_set(std::vector<collision_pair>& objects, const std::flat_set<std::pair<std::uint64_t, std::uint64_t>>& jointed_pairs, const gap sweep_margin, const std::size_t chunks_per_worker) -> std::vector<candidate_pair> {
	trace::scope_guard _{ trace_id<"vbd_cpu::broad_phase::enumerate">() };

	{
		trace::scope_guard _{ trace_id<"vbd_cpu::broad_phase::sort">() };
		std::ranges::sort(
			objects,
			[](const collision_pair& a, const collision_pair& b) {
				if (a.box.min.x() != b.box.min.x()) {
					return a.box.min.x() < b.box.min.x();
				}
				return a.owner.number() < b.owner.number();
			}
		);
	}

	const auto worker_count = std::max<std::size_t>(1, task::thread_count());
	const std::size_t target_chunks = std::max<std::size_t>(1, worker_count * chunks_per_worker);
	const std::size_t chunk_size = std::max<std::size_t>(1, (objects.size() + target_chunks - 1) / target_chunks);
	const std::size_t chunk_count = (objects.size() + chunk_size - 1) / chunk_size;
	std::vector<std::vector<candidate_pair>> per_chunk_candidates(chunk_count);

	task::parallel_invoke_range(
		0,
		chunk_count,
		[&](std::size_t c) {
			auto& bucket = per_chunk_candidates[c];

			const std::size_t chunk_begin = c * chunk_size;
			const std::size_t chunk_end = std::min(chunk_begin + chunk_size, objects.size());
			for (std::size_t i = chunk_begin; i < chunk_end; ++i) {
				const auto& obj_a = objects[i];
				const auto x_max_a = obj_a.box.max.x() + sweep_margin;

				for (std::size_t j = i + 1; j < objects.size(); ++j) {
					const auto& obj_b = objects[j];

					if (obj_b.box.min.x() - sweep_margin > x_max_a) {
						break;
					}

					if (!obj_a.box.overlaps(obj_b.box, sweep_margin)) {
						continue;
					}

					const auto a_number = obj_a.owner.number();
					const auto b_number = obj_b.owner.number();
					const auto pair_key = a_number < b_number
						? std::pair(a_number, b_number)
						: std::pair(b_number, a_number);
					if (jointed_pairs.contains(pair_key) || !can_collide(obj_a.cc->filter, obj_b.cc->filter)) {
						continue;
					}

					bucket.push_back({
						.a = static_cast<std::uint32_t>(i),
						.b = static_cast<std::uint32_t>(j),
					});
				}
			}
		},
		trace_id<"vbd_cpu::broad_phase::pair_scan">(),
		chunks_per_worker
	);

	std::size_t candidate_count = 0;
	for (const auto& bucket : per_chunk_candidates) {
		candidate_count += bucket.size();
	}
	std::vector<candidate_pair> candidates;
	candidates.reserve(candidate_count);
	for (const auto& bucket : per_chunk_candidates) {
		candidates.insert(candidates.end(), bucket.begin(), bucket.end());
	}
	return candidates;
}

auto gse::physics::pair_set_valid(std::span<const collision_pair> objects, const length max_travel) -> bool {
	trace::scope_guard _{ trace_id<"vbd_cpu::broad_phase::validate">() };
	for (const auto& obj : objects) {
		const auto current = world_aabb_of(*obj.tc, *obj.cc, obj.hull);
		if (current.min.x() < obj.box.min.x() - max_travel || current.min.y() < obj.box.min.y() - max_travel || current.min.z() < obj.box.min.z() - max_travel || current.max.x() > obj.box.max.x() + max_travel || current.max.y() > obj.box.max.y() + max_travel || current.max.z() > obj.box.max.z() + max_travel) {
			return false;
		}
	}
	return true;
}

auto gse::physics::add_scene_contacts_to_solver(vbd::solver& solver, vbd::contact_cache& contact_cache, std::span<const collision_pair> objects, std::span<const candidate_pair> candidates, const vbd::time_step sub_dt, write<collision_result_component>& results, std::span<std::uint8_t> body_airborne, const std::size_t chunks_per_worker) -> void {
	trace::scope_guard _{ trace_id<"vbd_cpu::broad_phase">() };

	const auto& cfg = solver.config();
	const stiffness penalty_floor = cfg.penalty_min;

	struct pending_pair_meta {
		id owner_a;
		id owner_b;
		std::uint32_t body_a;
		std::uint32_t body_b;
		vec3f sat_normal;
		gap separation;
	};

	struct pending_point {
		vbd::contact_constraint constraint;
		vec3<position> position_on_a;
		id owner_a;
	};

	contact_cache.prepare_pair_queries();

	const auto worker_count = std::max<std::size_t>(1, task::thread_count());
	const std::size_t target_chunks = std::max<std::size_t>(1, worker_count * chunks_per_worker);
	const std::size_t chunk_size = std::max<std::size_t>(1, (candidates.size() + target_chunks - 1) / target_chunks);
	const std::size_t chunk_count = (candidates.size() + chunk_size - 1) / chunk_size;
	std::vector<std::vector<pending_pair_meta>> per_chunk_pairs(chunk_count);
	std::vector<std::vector<pending_point>> per_chunk_points(chunk_count);

	{
		task::parallel_invoke_range(
			0,
			chunk_count,
			[&](std::size_t c) {
				auto& pairs_bucket = per_chunk_pairs[c];
				auto& points_bucket = per_chunk_points[c];

				const std::size_t chunk_begin = c * chunk_size;
				const std::size_t chunk_end = std::min(chunk_begin + chunk_size, candidates.size());
				pairs_bucket.reserve(chunk_end - chunk_begin);
				for (std::size_t ci = chunk_begin; ci < chunk_end; ++ci) {
					const auto& obj_a = objects[candidates[ci].a];
					const auto& obj_b = objects[candidates[ci].b];

					const auto owner_a = obj_a.owner;
					const auto owner_b = obj_b.owner;

					const std::uint32_t body_a = obj_a.body_index;
					const std::uint32_t body_b = obj_b.body_index;
					const auto& bs_a = solver.body_states()[body_a];
					const auto& bs_b = solver.body_states()[body_b];

					if ((bs_a.locked || bs_a.sleeping()) && (bs_b.locked || bs_b.sleeping())) {
						const bool a_is_lo = owner_a.number() <= owner_b.number();
						const auto lo_owner = a_is_lo ? owner_a : owner_b;
						const auto hi_owner = a_is_lo ? owner_b : owner_a;
						const std::uint32_t lo_index = a_is_lo ? body_a : body_b;
						const std::uint32_t hi_index = a_is_lo ? body_b : body_a;
						const auto& bs_lo = a_is_lo ? bs_a : bs_b;
						const auto& bs_hi = a_is_lo ? bs_b : bs_a;

						bool meta_pushed = false;
						const std::size_t replayed = contact_cache.for_each_pair(owner_a, owner_b, [&](const std::uint64_t feature, const vbd::cached_lambda& payload) {
							const vec3<position> point_on_lo = bs_lo.position + rotate_vector(bs_lo.orientation, payload.local_anchor_a);
							if (!meta_pushed) {
								meta_pushed = true;
								const vec3<position> point_on_hi = bs_hi.position + rotate_vector(bs_hi.orientation, payload.local_anchor_b);
								pairs_bucket.push_back(
									pending_pair_meta{
										.owner_a = lo_owner,
										.owner_b = hi_owner,
										.body_a = lo_index,
										.body_b = hi_index,
										.sat_normal = -payload.normal,
										.separation = dot(-payload.normal, point_on_hi - point_on_lo),
									}
								);
							}
							points_bucket.push_back(
								pending_point{
									.constraint =
										vbd::contact_constraint{
											.body_a = lo_index,
											.body_b = hi_index,
											.feature_key = feature,
											.sticking = payload.sticking ? 1u : 0u,
											.normal = payload.normal,
											.tangent_u = payload.tangent_u,
											.tangent_v = payload.tangent_v,
											.local_anchor_a = payload.local_anchor_a,
											.local_anchor_b = payload.local_anchor_b,
											.friction_coeff = cfg.friction_coefficient,
											.penalty_floor = penalty_floor,
											.lambda = payload.lambda,
											.penalty = payload.penalty,
											.replayed = 1u,
										},
									.position_on_a = point_on_lo,
									.owner_a = lo_owner,
								}
							);
						});
						if (replayed > 0) {
							continue;
						}
					}

					const narrow_phase_collision::shape_data sd_a{
						.tc = obj_a.tc,
						.shape = &obj_a.cc->shape,
						.hull = obj_a.hull,
						.body_index = obj_a.body_index,
					};
					const narrow_phase_collision::shape_data sd_b{
						.tc = obj_b.tc,
						.shape = &obj_b.cc->shape,
						.hull = obj_b.hull,
						.body_index = obj_b.body_index,
					};

					const auto relative_velocity = bs_a.velocity - bs_b.velocity;
					const auto center_delta = bs_b.position - bs_a.position;
					const auto center_distance = magnitude(center_delta);
					const velocity closing_speed = center_distance > meters(1e-6f) ? std::max<velocity>(dot(relative_velocity, center_delta) / center_distance, velocity{}) : magnitude(relative_velocity);
					const auto pair_margin = std::clamp<gap>(closing_speed * sub_dt * 2.f, cfg.speculative_margin_floor, cfg.speculative_margin);
					auto sat_result = narrow_phase_collision::speculative_test(sd_a, sd_b, pair_margin);
					if (!sat_result) {
						continue;
					}

					auto& sat = *sat_result;
					if (dot(sat.normal, obj_b.tc->position - obj_a.tc->position) < meters(0.f)) {
						sat.normal = -sat.normal;
					}

					auto manifold = narrow_phase_collision::generate_shape_manifold(sd_a, sd_b, sat.normal, sat.separation);
					if (manifold.point_count == 0) {
						continue;
					}

					const vec3f constraint_normal = -sat.normal;

					pairs_bucket.push_back(
						pending_pair_meta{
							.owner_a = owner_a,
							.owner_b = owner_b,
							.body_a = body_a,
							.body_b = body_b,
							.sat_normal = sat.normal,
							.separation = sat.separation,
						}
					);

					const float pair_restitution = std::max(obj_a.restitution, obj_b.restitution);

					for (std::uint32_t pi = 0; pi < manifold.point_count; ++pi) {
						const auto& [position_on_a, position_on_b, normal, separation, feature] = manifold.points[pi];

						const vec3<lever_arm> world_r_a = position_on_a - bs_a.position;
						const vec3<lever_arm> world_r_b = position_on_b - bs_b.position;

						vec3<lever_arm> local_r_a = inverse_rotate_vector(bs_a.orientation, world_r_a);
						vec3<lever_arm> local_r_b = inverse_rotate_vector(bs_b.orientation, world_r_b);

						auto cached = contact_cache.lookup(owner_a, owner_b, feature);
						const vec3<gap> current_d = position_on_a - position_on_b;
						const length current_normal_gap = dot(constraint_normal, current_d) + cfg.collision_margin;
						const bool reuse_cached_normal =
							cached && (cached->lambda[0] < newtons(-1e-3f) || current_normal_gap < meters(-1e-4f));
						const bool reuse_cached_tangent = reuse_cached_normal && cached.has_value();
						const bool reuse_cached_sticking = reuse_cached_tangent && cached->sticking;
						const bool restore_penalty =
							cached && (cached->lambda[0] < newtons(-1e-3f) || current_normal_gap < cfg.stick_threshold);

						vec3<force> init_lambda;
						vec3<stiffness> init_penalty = { penalty_floor, penalty_floor, penalty_floor };

						if (restore_penalty) {
							init_penalty[0] = std::max(cached->penalty[0], penalty_floor);
							init_penalty[1] = std::max(cached->penalty[1], penalty_floor);
							init_penalty[2] = std::max(cached->penalty[2], penalty_floor);
						}

						if (reuse_cached_normal) {
							const vec3<force> cached_normal_force = cached->normal * cached->lambda[0];
							init_lambda[0] = std::min(
								dot(cached_normal_force, constraint_normal),
								force{}
							);
						}

						if (reuse_cached_tangent) {
							const vec3<force> cached_tangent_force =
								cached->tangent_u * cached->lambda[1] + cached->tangent_v * cached->lambda[2];

							init_lambda[1] = dot(cached_tangent_force, manifold.tangent_u);
							init_lambda[2] = dot(cached_tangent_force, manifold.tangent_v);

							const force friction_bound = abs(init_lambda[0]) * cfg.friction_coefficient;
							init_lambda[1] = std::clamp(init_lambda[1], -friction_bound, friction_bound);
							init_lambda[2] = std::clamp(init_lambda[2], -friction_bound, friction_bound);
						}

						if (reuse_cached_sticking) {
							local_r_a = cached->local_anchor_a;
							local_r_b = cached->local_anchor_b;
						}

						points_bucket.push_back(
							pending_point{
								.constraint =
									vbd::contact_constraint{
										.body_a = body_a,
										.body_b = body_b,
										.feature_key = pack_feature(feature),
										.sticking = (cached && cached->sticking) ? 1u : 0u,
										.normal = constraint_normal,
										.tangent_u = manifold.tangent_u,
										.tangent_v = manifold.tangent_v,
										.local_anchor_a = local_r_a,
										.local_anchor_b = local_r_b,
										.c0 = { separation, gap{}, gap{} },
										.friction_coeff = cfg.friction_coefficient,
										.restitution = pair_restitution,
										.penalty_floor = penalty_floor,
										.lambda = init_lambda,
										.penalty = init_penalty,
										.replayed = cached ? 0u : 2u,
									},
								.position_on_a = position_on_a,
								.owner_a = owner_a,
							}
						);
					}
				}
			},
			trace_id<"vbd_cpu::broad_phase::pair_loop">(),
			chunks_per_worker
		);
	}

	trace::scope_guard _{ trace_id<"vbd_cpu::broad_phase::emit">() };

	const auto airborne_capacity = body_airborne.size();

	for (const auto& m : per_chunk_pairs | std::views::join) {
		if (m.sat_normal.y() > 0.7f && m.body_b < airborne_capacity) {
			body_airborne[m.body_b] = 0;
		}
		if (m.sat_normal.y() < -0.7f && m.body_a < airborne_capacity) {
			body_airborne[m.body_a] = 0;
		}

		if (auto* res_a = results.find(m.owner_a)) {
			res_a->colliding = true;
			res_a->collision_normal = m.sat_normal;
			res_a->penetration = -m.separation;
		}
		if (auto* res_b = results.find(m.owner_b)) {
			res_b->colliding = true;
			res_b->collision_normal = -m.sat_normal;
			res_b->penetration = -m.separation;
		}
	}

	for (const auto& pp : per_chunk_points | std::views::join) {
		solver.add_contact_constraint(pp.constraint);

		if (auto* res_a = results.find(pp.owner_a)) {
			res_a->collision_points.push_back(pp.position_on_a);
		}
	}
}

auto gse::physics::init(context& ctx, const std::optional<shared_view<gpu::context::data>> gpu_s, data& d) -> async::task<> {
	d.vbd_solver.configure(solver_config_from_settings(d));
	d.vbd_solver.set_ordered_sweep(d.use_ordered_sweep);

	if (gpu_s && d.use_gpu_solver) {
		co_await d.gpu_solver.initialize_compute(
			ctx,
			*gpu_s,
			{
				.sync = d.gpu_sync_readback,
				.full_snapshot = d.gpu_full_snapshot,
				.joint_snapshot = d.gpu_joint_snapshot,
				.contact_snapshot = d.gpu_contact_snapshot,
			}
		);
	}

	co_return;
}

auto gse::physics::apply_kinematic_targets(read<kinematic_target_component>& targets, write<transform_component>& transform, write<motion_component>& motion, std::flat_map<id, transform_component>& step_start, const time_t<float, seconds> dt) -> void {
	trace::scope_guard _{ trace_id<"physics::kinematic_targets">() };

	const auto target_owners = targets.owner_ids();
	for (std::size_t i = 0; i < targets.size(); ++i) {
		const auto eid = target_owners[i];
		apply_kinematic_target(eid, targets[i], transform.find(eid), motion.find(eid), step_start, dt);
	}
}

auto gse::physics::apply_kinematic_target(const id owner, const kinematic_target_component& target, transform_component* tc, motion_component* mc, std::flat_map<id, transform_component>& step_start, const time_t<float, seconds> dt) -> void {
	if (!mc || !is_kinematic(*mc)) {
		step_start.erase(owner);
		return;
	}
	if (!tc) {
		return;
	}

	const auto start = step_start.try_emplace(owner, *tc).first;

	*tc = start->second;

	mc->current_velocity = (target.position - tc->position) / dt;
	mc->angular_velocity = difference_axis_angle(tc->orientation, target.orientation) / dt;

	start->second = transform_component{
		.position = target.position,
		.orientation = target.orientation,
	};
}

auto gse::physics::prepare(context& ctx, data& d, const channel_write<interpolation_state> interp_out, const set_request_read set_requests_in, const channel_write<component_events<transform_component>, component_events<motion_component>, component_events<collision_component>> events_out, write<joint_spec> specs, write<muscle_spec> muscle_specs, read<muscle_component> muscles, read<joint_drive_component> drives, read<kinematic_target_component> targets, read<collision_exclusion> exclusions, write<transform_component> transform, write<motion_component> motion, write<collision_component> collision) -> async::task<> {
	apply_set_requests(d, set_requests_in, transform, motion, collision);
	publish_component_events(transform, events_out);
	publish_component_events(motion, events_out);
	publish_component_events(collision, events_out);

	if (const int steps = system_clock::fixed_steps_this_frame(); steps > 0 && d.update_phys) {
		int effective_steps = steps;
		if (d.gpu_async_dispatch && gpu_solver_active(d)) {
			effective_steps = d.gpu_solver.latest_dispatch_complete() ? 1 : 0;
		}
		d.interpolation.steps = effective_steps;
		if (effective_steps > 0) {
			apply_kinematic_targets(
				targets,
				transform,
				motion,
				d.kinematic_step_start,
				system_clock::fixed_dt() * static_cast<float>(effective_steps)
			);
		}
	}
	else {
		d.interpolation.steps = 0;
	}

	{
		trace::scope_guard _{ trace_id<"physics::prepare::specs">() };
		const auto spec_owners = specs.owner_ids();
		const auto* spec_data = specs.data();
		const auto unresolved = flagged_indices(
			specs.size(),
			[spec_data](const std::size_t i) {
				return !spec_data[i].resolved;
			},
			trace_id<"physics::prepare::specs::scan">()
		);
		for (const auto i : unresolved) {
			auto& spec = specs[i];
			const auto def = make_joint_definition(d, spec.entity_a, spec.entity_b, spec.config);
			if (auto* existing = d.joints.try_get(spec_owners[i])) {
				*existing = def;
				d.joint_rest_orientations_pending = true;
				++d.joints_generation;
			}
			else {
				create_joint(d, spec_owners[i], def);
			}
			spec.resolved = true;
		}
	}

	if (exclusions.size() != d.exclusion_count) {
		d.exclusion_count = exclusions.size();
		++d.joints_generation;
	}
	if (d.non_colliding_generation != d.joints_generation) {
		trace::scope_guard _{ trace_id<"physics::prepare::non_colliding_pairs">() };
		d.non_colliding_pairs = non_colliding_pairs_of(d.joints.items(), exclusions);
		d.non_colliding_generation = d.joints_generation;
	}

	{
		trace::scope_guard _{ trace_id<"physics::prepare::muscle_specs">() };
		const auto spec_owners = muscle_specs.owner_ids();
		for (std::size_t i = 0; i < muscle_specs.size(); ++i) {
			auto& spec = muscle_specs[i];
			if (spec.resolved) {
				continue;
			}
			auto def = make_muscle_definition(spec);
			if (!resolve_muscle_frames(d, def)) {
				continue;
			}
			intern_muscle_wraps(d, def);
			if (auto* existing = d.muscles.try_get(spec_owners[i])) {
				*existing = def;
			}
			else {
				d.muscles.add(spec_owners[i], def);
			}
			++d.muscles_generation;
			spec.resolved = true;
		}
	}

	std::atomic<bool> muscles_changed = false;
	const auto muscle_owners = muscles.owner_ids();
	task::coarse_parallel(
		muscles.size(),
		64,
		[&](const std::size_t i) {
			auto* md = d.muscles.try_get(muscle_owners[i]);
			if (!md) {
				return;
			}
			if (apply_muscle_excitation(*md, muscles[i]) && !muscles_changed.load(std::memory_order_relaxed)) {
				muscles_changed.store(true, std::memory_order_relaxed);
			}
		},
		trace_id<"physics::prepare::muscles">()
	);
	if (muscles_changed.load(std::memory_order_relaxed)) {
		++d.muscle_inputs_generation;
	}

	std::atomic<bool> joints_changed = false;
	const auto drive_owners = drives.owner_ids();
	const auto joint_ids = d.joints.ids();
	const auto joint_items = d.joints.items();
	const auto joints_aligned = std::ranges::equal(drive_owners, joint_ids);
	const bool apply_all = d.applied_drives.size() != drives.size() || d.drive_change_marks.size() != joint_items.size() || d.applied_drives_joints_generation != d.joints_generation;
	if (apply_all) {
		d.applied_drives.resize(drives.size());
		d.applied_drive_owners.resize(drives.size());
		d.applied_drives_joints_generation = d.joints_generation;
		d.drive_change_marks.assign(joint_items.size(), 0);
		d.drive_changes.clear();
		d.drive_changes_full = true;
	}
	d.drive_joint_slots.resize(drives.size(), std::numeric_limits<std::uint32_t>::max());
	constexpr std::size_t drive_scan_chunk = 4096;
	d.drive_change_scan.resize((drives.size() + drive_scan_chunk - 1) / drive_scan_chunk);
	std::atomic<bool> drives_changed = false;
	std::atomic<bool> owners_changed = false;
	task::coarse_parallel(
		d.drive_change_scan.size(),
		1,
		[&](const std::size_t c) {
			auto& changes = d.drive_change_scan[c];
			changes.clear();
			const auto end = std::min(drives.size(), (c + 1) * drive_scan_chunk);
			for (auto i = c * drive_scan_chunk; i < end; ++i) {
				auto* jd = joints_aligned ? std::addressof(joint_items[i]) : nullptr;
				if (!joints_aligned) {
					if (const auto slot = d.drive_joint_slots[i]; slot < joint_ids.size() && joint_ids[slot] == drive_owners[i]) {
						jd = std::addressof(joint_items[slot]);
					}
					else if ((jd = d.joints.try_get(drive_owners[i]))) {
						d.drive_joint_slots[i] = static_cast<std::uint32_t>(jd - joint_items.data());
					}
				}
				if (!jd) {
					continue;
				}
				const bool owner_kept = d.applied_drive_owners[i] == drive_owners[i];
				if (!apply_all && owner_kept && d.applied_drives[i] == drives[i]) {
					continue;
				}
				apply_joint_drive(*jd, drives[i]);
				d.applied_drives[i] = drives[i];
				d.applied_drive_owners[i] = drive_owners[i];
				drives_changed.store(true, std::memory_order_relaxed);
				if (!owner_kept) {
					owners_changed.store(true, std::memory_order_relaxed);
				}
				const auto joint = static_cast<std::uint32_t>(jd - joint_items.data());
				if (d.drive_change_marks[joint] == 0) {
					d.drive_change_marks[joint] = 1;
					changes.push_back({ .joint = joint, .drive = static_cast<std::uint32_t>(i) });
				}
			}
		},
		trace_id<"physics::prepare::drives">()
	);
	for (const auto& changes : d.drive_change_scan) {
		d.drive_changes.insert(d.drive_changes.end(), changes.begin(), changes.end());
	}
	if (owners_changed.load(std::memory_order_relaxed)) {
		d.drive_changes_full = true;
	}
	if (drives_changed.load(std::memory_order_relaxed)) {
		++d.joint_inputs_generation;
	}

	d.interpolation.advancing = d.update_phys;
	d.interpolation.readback_age_steps = gpu_solver_active(d) ? d.gpu_solver.readback_age_steps() : 0;

	if (d.trace.readback_age && gpu_solver_active(d)) {
		log::println(
			log::category::physics,
			"gpu readback age: step={} age={} dispatch_gen={} served_gen={} sync={}",
			d.step_index,
			d.interpolation.readback_age_steps,
			d.gpu_solver.dispatch_generation(),
			d.gpu_solver.retired_generation(),
			d.gpu_sync_readback
		);
	}

	interp_out.push<interpolation_state>(d.interpolation);

	if (d.update_phys) {
		d.vbd_solver.set_color_grain(static_cast<std::size_t>(std::max(d.color_chunk_grain, 1)));
		d.vbd_solver.set_ordered_sweep(d.use_ordered_sweep);
		d.vbd_solver.configure(solver_config_from_settings(d));
	}

	co_return;
}

auto gse::physics::ensure_results(context& ctx, data& d, write<collision_component> collision, read<collision_result_component> results) -> async::task<> {
	trace::scope_guard _{ trace_id<"physics::ensure_results">() };
	const auto owners = collision.owner_ids();
	if (std::ranges::equal(owners, d.results_ensured_owners)) {
		co_return;
	}
	for (const auto owner : owners) {
		if (!results.find(owner)) {
			ctx.add_component<collision_result_component>(owner);
		}
	}
	d.results_ensured_owners.assign(owners.begin(), owners.end());
	co_return;
}

auto gse::physics::integrate(context& ctx, data& d, const channel_read<impulse_request, reset_physics_request, solver_seed_request, rollback_request, rollback_history_request, contact_interest_request, gpu_upload_report> requests_in, const channel_write<gpu_solver_frame_info> solver_out, const channel_write<contact_event> contacts_out, write<transform_component> transform, write<motion_component> motion, read<motor_component> motor, write<collision_component> collision, write<collision_result_component> results, write<hull_definition> hull_definitions) -> async::task<> {
	{
		trace::scope_guard _{ trace_id<"physics::integrate::hulls">() };
		const auto definition_owners = hull_definitions.owner_ids();
		std::vector<std::uint32_t> key;
		for (std::size_t i = 0; i < hull_definitions.size(); ++i) {
			auto& definition = hull_definitions[i];
			if (definition.interned) {
				continue;
			}
			definition.interned = true;

			key.clear();
			for (const auto& p : definition.points) {
				key.push_back(std::bit_cast<std::uint32_t>(p.x().as<meters>()));
				key.push_back(std::bit_cast<std::uint32_t>(p.y().as<meters>()));
				key.push_back(std::bit_cast<std::uint32_t>(p.z().as<meters>()));
			}
			if (const auto it = d.hull_blocks.find(key); it != d.hull_blocks.end()) {
				if (auto* cc = collision.find(definition_owners[i])) {
					cc->shape = hull_shape{ .index = it->second };
					++d.shape_generation;
				}
				continue;
			}

			auto hull = build_convex_hull(definition.points);
			if (!hull.valid()) {
				log::println(
					log::category::physics,
					"hull definition on entity {} produced no valid hull from {} points",
					definition_owners[i],
					definition.points.size()
				);
				continue;
			}

			if (auto* cc = collision.find(definition_owners[i])) {
				cc->shape = hull_shape{ .index = static_cast<std::uint32_t>(d.hulls.size()) };
				++d.shape_generation;
			}
			d.hull_blocks.emplace(key, static_cast<std::uint32_t>(d.hulls.size()));
			d.hulls.push_back(std::move(hull));
		}
	}

	if (!d.update_phys) {
		co_return;
	}

	const int steps = system_clock::fixed_steps_this_frame();

	const auto impulses = requests_in.of<impulse_request>();
	const bool seeded = apply_solver_seeds(d, motion, requests_in.of<solver_seed_request>());
	const bool reset = seeded || !requests_in.of<reset_physics_request>().empty();
	const auto rollbacks = requests_in.of<rollback_request>();
	for (const auto& req : requests_in.of<rollback_history_request>()) {
		d.rollback_history_floor = std::max(req.steps, 0);
	}
	for (const auto& req : requests_in.of<contact_interest_request>()) {
		d.contact_interest = req.wanted;
	}
	d.contact_history.set_active(d.contact_interest && (!gpu_solver_driving(d) || d.gpu_contact_snapshot));
	const auto frame_inputs = [&] {
		trace::scope_guard _{ trace_id<"physics::gather_step_inputs">() };
		if (gpu_solver_driving(d)) {
			return step_inputs{
				.impulses = std::vector<impulse_request>(impulses.begin(), impulses.end())
			};
		}
		return gather_step_inputs(motor, transform, motion, impulses);
	}();

	if (d.use_gpu_solver && !d.gpu_solver.compute_initialized() && !d.gpu_unavailable_reported) {
		d.gpu_unavailable_reported = true;
		log::println(
			log::level::error,
			log::category::physics,
			"Physics.use_gpu_solver is on but the gpu solver was never initialized, which is what setting it after startup looks like. The settings panel stages this one for the next boot; a session override or a command-line assignment does not. Stepping the cpu solver instead; restart to run on the gpu"
		);
	}

	if (reset) {
		clear_step_caches(d);
	}

	if (motion.empty() && collision.empty() && motor.empty()) {
		clear_runtime_state(d);
	}
	else if (gpu_solver_driving(d)) {
		trace::scope_guard _{ trace_id<"physics::tick_gpu">() };
		update_vbd_gpu(
			steps,
			d,
			transform,
			motion,
			results,
			frame_inputs,
			rollbacks,
			requests_in.of<gpu_upload_report>(),
			solver_out,
			reset,
			!reset && rollbacks.empty() && motor.empty() && gpu_world_quiescent(frame_inputs, d, motion)
		);
	}
	else {
		trace::scope_guard _{ trace_id<"physics::tick_cpu">() };
		for (const auto& req : rollbacks) {
			rollback(d, req, transform, motion, collision, results);
		}
		std::vector<step_inputs> per_step(static_cast<std::size_t>(std::max(steps, 0)), frame_inputs);
		for (std::size_t s = 1; s < per_step.size(); ++s) {
			per_step[s].impulses.clear();
			per_step[s].kinematics.clear();
		}
		update_vbd(steps, d, transform, motion, collision, results, per_step);
		d.observed_step = d.step_index;
	}

	for (const auto& event : d.contact_events) {
		contacts_out.push<contact_event>(event);
	}
	d.contact_events.clear();

	co_return;
}

auto gse::physics::update_vbd_gpu(const int steps, data& d, write<transform_component>& transform, write<motion_component>& motion, write<collision_result_component>& results, const step_inputs& inputs, const std::span<const rollback_request> rollbacks, const std::span<const gpu_upload_report> reports, const channel_write<gpu_solver_frame_info> frame_info_out, const bool reset, const bool quiescent) -> void {
	{
		trace::scope_guard _{ trace_id<"vbd_gpu::pre_readback">() };
		for (const auto& report : reports) {
			absorb_upload_report(d, report);
		}
		initialize_joint_rest_orientations(d, transform);

		if (reset) {
			d.gpu_reset_ticks.clear();
			d.gpu_sweep_fold_bailed = false;
		}
	}

	if (!reset) {
		trace::scope_guard _{ trace_id<"vbd_gpu::readback">() };
		{
			trace::scope_guard _wait{ trace_id<"vbd_gpu::rb_wait">(), trace::span_kind::wait };
			d.gpu_solver.wait_for_latest_dispatch();
		}
		d.gpu_solver.sync_body_snapshots();
		const auto solved = d.gpu_solver.read_body_snapshots();
		const auto changed = d.gpu_solver.changed_bodies();
		const auto readback = d.gpu_solver.readback_tick();

		if (d.trace.readback_age) {
			log::println(
				log::category::physics,
				"gpu readback serve: step={} age={} dispatch_gen={} served_gen={}",
				d.step_index,
				d.gpu_solver.readback_age_steps(),
				d.gpu_solver.dispatch_generation(),
				d.gpu_solver.retired_generation()
			);
		}

		step_snapshot* observed = nullptr;
		if (readback) {
			d.observed_step = *readback;
			if (!d.rollback_ring.empty()) {
				auto& entry = d.rollback_ring[*readback % d.rollback_ring.size()];
				if (entry.step == *readback) {
					observed = &entry;
					observed->bodies.clear();
				}
			}
		}
		if (!solved.empty()) {
			trace::scope_guard _apply{ trace_id<"vbd_gpu::rb_apply">() };
			const auto rb_motion_ids = motion.owner_ids();
			std::flat_set<std::uint32_t> unconsumed;
			for (const auto i : reset_pending_indices(d, motion)) {
				auto& mc = motion[i];
				const auto consumed = d.gpu_reset_ticks.find(rb_motion_ids[i]);
				if (consumed == d.gpu_reset_ticks.end() || !readback || *readback < consumed->second) {
					unconsumed.insert(i);
					continue;
				}
				mc.reset_pending = 0;
				d.gpu_reset_ticks.erase(consumed);
			}
			for (const auto body_index : changed) {
				if (body_index >= d.gpu_body_owners.size() || body_index >= solved.size()) {
					continue;
				}
				const auto eid = d.gpu_body_owners[body_index];
				auto* mc_ptr = motion.find(eid);
				if (!mc_ptr) {
					continue;
				}
				const auto i = static_cast<std::uint32_t>(mc_ptr - motion.data());
				auto& mc = *mc_ptr;
				const bool orientation_pending = unconsumed.contains(i);
				if (orientation_pending && mc.reset_pending != reset_orientation) {
					continue;
				}
				auto* tc = transform.find(eid);
				const auto* dyn = std::get_if<dynamic_body>(&mc.body);
				if (!tc || !dyn) {
					continue;
				}
				const auto& bs = solved[body_index];
				tc->position = origin_from_com(bs.position, orientation_pending ? tc->orientation : bs.orientation, bs.com_local);
				mc.current_velocity = bs.velocity;
				if (dyn->update_orientation && !orientation_pending) {
					tc->orientation = bs.orientation;
					mc.angular_velocity = bs.angular_velocity;
				}
				d.sleep_counters.set(eid, bs.sleep_counter);
				if (i < d.body_sleeping.size()) {
					d.body_sleeping[i] = bs.sleeping() ? 1 : 0;
				}
				if (observed) {
					observed->bodies.push_back({
						.owner = eid,
						.transform = *tc,
						.motion = mc,
					});
				}
			}
		}
		if (readback && d.contact_history.active()) {
			const auto sub_dt = system_clock::constant_update_time() / static_cast<float>(std::max(d.physics_substeps, 1));
			d.contact_history.fold_readback(d.gpu_solver.read_contact_states(), d.gpu_body_owners, solved, sub_dt, [&motion](const id owner) {
				const auto* mc = motion.find(owner);
				const auto* dyn = mc ? std::get_if<dynamic_body>(&mc->body) : nullptr;
				return dyn ? 1.f / dyn->mass : inverse_mass{};
			});
			d.contact_history.close_step(*readback, d.contact_events);
		}

		const auto diag = d.gpu_solver.diagnostics();
		d.gpu_solver.refresh_launch_hints();
		if (d.trace.island_convergence) {
			trace_island_convergence(d);
		}

		constexpr int color_cap_dwell_frames = 30;
		constexpr std::uint32_t color_pop_floor = 128;
		if (d.gpu_color_cap < 0) {
			if (d.gpu_solver.reseeding()) {
				d.gpu_color_cap_min = 0;
			}
			++d.gpu_color_cap_dwell;
			if (d.gpu_color_cap_dwell >= color_cap_dwell_frames && diag.max_used_color > 0) {
				d.gpu_color_cap_dwell = 0;
				const std::uint32_t conflict_budget = std::max(8u, diag.attempted_contacts / 256u);
				int resolved = d.gpu_color_cap_resolved;
				if (resolved == 0 && diag.attempted_contacts >= 256) {
					resolved = static_cast<int>(std::max(2u, diag.max_used_color));
				}
				if (resolved > 0) {
					if (diag.coloring_conflicts > conflict_budget) {
						resolved = std::min(resolved + 1, static_cast<int>(vbd::limits.max_colors));
						d.gpu_color_cap_min = resolved;
					}
					else if (diag.coloring_conflicts * 2 <= conflict_budget && resolved > std::max(2, d.gpu_color_cap_min) && diag.color_populations[static_cast<std::size_t>(resolved) - 1] < color_pop_floor) {
						--resolved;
					}
					d.gpu_color_cap_resolved = resolved;
				}
			}
		}
		else {
			d.gpu_color_cap_resolved = 0;
			d.gpu_color_cap_dwell = 0;
			d.gpu_color_cap_min = 0;
		}

		constexpr int sweep_retry_cooldown_frames = 600;
		constexpr int sweep_retry_backoff_max = 3;
		if ((d.gpu_solve_fold && !d.gpu_solve_fold_prev) || d.gpu_solver.reseeding()) {
			d.gpu_sweep_fold_bailed = false;
			d.gpu_sweep_retry_cooldown = 0;
			d.gpu_sweep_retry_backoff = 0;
			d.gpu_sweep_calm_frames = 0;
		}
		d.gpu_solve_fold_prev = d.gpu_solve_fold;

		if (d.gpu_sweep_fold_bailed && d.gpu_sweep_retry_cooldown > 0 && --d.gpu_sweep_retry_cooldown == 0) {
			d.gpu_sweep_fold_bailed = false;
		}

		if (!d.gpu_sweep_fold_bailed && d.gpu_sweep_retry_backoff > 0 && diag.sweep_bails == 0) {
			++d.gpu_sweep_calm_frames;
			if (d.gpu_sweep_calm_frames >= sweep_retry_cooldown_frames) {
				d.gpu_sweep_retry_backoff = 0;
				d.gpu_sweep_calm_frames = 0;
			}
		}

		if (diag.sweep_bails > 0 && !d.gpu_sweep_fold_bailed) {
			d.gpu_sweep_fold_bailed = true;
			d.gpu_sweep_retry_cooldown = sweep_retry_cooldown_frames << std::min(d.gpu_sweep_retry_backoff, sweep_retry_backoff_max);
			d.gpu_sweep_retry_backoff = std::min(d.gpu_sweep_retry_backoff + 1, sweep_retry_backoff_max);
			d.gpu_sweep_calm_frames = 0;
			log::println(
				log::level::warning,
				log::category::physics,
				"vbd gpu solve sweep bailed under contention ({} starved leaders); dropping to the unfolded colour loop, retrying in {} frames",
				diag.sweep_bails,
				d.gpu_sweep_retry_cooldown
			);
		}
	}

	int dispatch_steps = steps;
	if (d.gpu_async_dispatch && !reset && steps > 0) {
		dispatch_steps = d.interpolation.steps;
	}

	std::optional<std::uint64_t> restore_tick;
	int replay_ticks = 0;
	const auto ring_history = static_cast<std::uint64_t>(d.gpu_solver.ring_history());
	const auto history = history_steps(d);
	if (history > 0 && d.rollback_ring.size() != history) {
		d.rollback_ring.assign(history, {});
	}
	for (const auto& req : rollbacks) {
		if (req.steps == 0 || ring_history == 0 || history == 0 || req.steps >= ring_history || req.steps >= history || req.steps > d.step_index) {
			log::println(
				log::level::warning,
				log::category::physics,
				"gpu rollback of {} step(s) refused: ring holds {} tick(s) and {} have been simulated",
				req.steps,
				ring_history,
				d.step_index
			);
			continue;
		}
		const auto target = d.step_index - req.steps;
		bool inputs_known = true;
		for (std::uint64_t s = target + 1; s <= d.step_index; ++s) {
			if (d.rollback_ring[s % history].step != s) {
				inputs_known = false;
				break;
			}
		}
		if (!inputs_known) {
			log::println(log::level::warning, log::category::physics, "gpu rollback to tick {} refused: the recorded inputs for the replay window are incomplete", target);
			continue;
		}
		restore_tick = target;
		replay_ticks = static_cast<int>(req.steps);
		for (const auto& body : req.body_overrides) {
			if (body.step != target) {
				continue;
			}
			if (auto* tc = transform.find(body.owner)) {
				*tc = body.transform;
			}
			if (auto* mc = motion.find(body.owner)) {
				*mc = body.motion;
				mc->reset_pending = 0;
				flag_body_reset(d, *mc, body.owner, reset_pose);
				d.sleep_counters.set(body.owner, 0);
				const auto index = static_cast<std::size_t>(mc - motion.data());
				if (index < d.body_sleeping.size()) {
					d.body_sleeping[index] = 0;
				}
			}
		}
		log::println(log::category::physics, "gpu rollback: restoring tick {} and replaying {} tick(s) with this frame's {} step(s)", *restore_tick, replay_ticks, dispatch_steps);
	}

	if (quiescent && replay_ticks == 0) {
		d.step_index += static_cast<std::uint64_t>(std::max(dispatch_steps, 0));
		d.observed_step = d.step_index;
	}

	if ((dispatch_steps <= 0 || quiescent) && replay_ticks == 0) {
		d.gpu_pending_impulses.insert(d.gpu_pending_impulses.end(), inputs.impulses.begin(), inputs.impulses.end());
		if (d.gpu_solver.body_count() > 0) {
			frame_info_out.push<gpu_solver_frame_info>(gpu_solver_frame_info_of(d));
		}
		d.gpu_plan.active = false;
		return;
	}

	std::vector<impulse_request> merged_impulses;
	std::span<const impulse_request> step_impulses = inputs.impulses;
	if (!d.gpu_pending_impulses.empty()) {
		merged_impulses.reserve(d.gpu_pending_impulses.size() + inputs.impulses.size());
		merged_impulses.insert(merged_impulses.end(), d.gpu_pending_impulses.begin(), d.gpu_pending_impulses.end());
		merged_impulses.insert(merged_impulses.end(), inputs.impulses.begin(), inputs.impulses.end());
		d.gpu_pending_impulses.clear();
		step_impulses = std::span<const impulse_request>(merged_impulses.data(), merged_impulses.size());
	}

	{
		trace::scope_guard _{ trace_id<"vbd_gpu::airborne_update">() };
		const auto grounded_bits_raw = d.gpu_solver.read_grounded();
		const auto motion_count = motion.size();
		d.body_airborne.resize(motion_count, 1);
		d.body_sleeping.resize(motion_count, 0);
		auto* airborne_data = d.body_airborne.data();
		if (grounded_bits_raw.empty()) {
			task::coarse_parallel(
				motion_count,
				512,
				[airborne_data](std::size_t i) {
					airborne_data[i] = 1;
				},
				trace_id<"vbd_gpu::airborne_update::all_airborne">()
			);
		}
		else {
			const auto& capacities = d.gpu_solver.capacities();
			d.gpu_grounded_bits.assign(capacities.max_grounded_uints, 0u);
			const auto copy_count = std::min(grounded_bits_raw.size(), d.gpu_grounded_bits.size());
			std::ranges::copy_n(
				grounded_bits_raw.begin(),
				static_cast<std::ptrdiff_t>(copy_count),
				d.gpu_grounded_bits.begin()
			);

			const auto bit_count = std::min<std::size_t>(motion_count, capacities.max_bodies);
			const auto* grounded_bits = d.gpu_grounded_bits.data();
			task::coarse_parallel(
				bit_count,
				512,
				[airborne_data, grounded_bits](std::size_t i) {
					const auto bit = (grounded_bits[i / 32u] >> (i % 32u)) & 1u;
					airborne_data[i] = (bit == 0) ? std::uint8_t{ 1 } : std::uint8_t{ 0 };
				},
				trace_id<"vbd_gpu::airborne_update::bits">()
			);
			task::coarse_parallel(
				motion_count - bit_count,
				512,
				[airborne_data, bit_count](std::size_t i) {
					airborne_data[bit_count + i] = 1;
				},
				trace_id<"vbd_gpu::airborne_update::overflow">()
			);
		}
	}

	{
		trace::scope_guard _{ trace_id<"vbd_gpu::clear_collision_results">() };
		auto* results_data = results.data();
		task::coarse_parallel(
			results.size(),
			512,
			[results_data](std::size_t i) {
				auto& res = results_data[i];
				res.colliding = false;
				res.collision_normal = {};
				res.penetration = {};
				res.collision_points.clear();
			},
			trace_id<"vbd_gpu::clear_collision_results::loop">()
		);
	}

	{
		trace::scope_guard _{ trace_id<"vbd_gpu::impulses_cpu">() };

		for (const auto& req : step_impulses) {
			auto* mc = motion.find(req.target);
			if (!mc || !is_dynamic(*mc)) {
				continue;
			}
			d.sleep_counters.set(req.target, 0);
			const auto idx = static_cast<std::size_t>(mc - motion.data());
			if (idx < d.body_airborne.size()) {
				d.body_airborne[idx] = 1;
				d.body_sleeping[idx] = 0;
			}
		}
	}

	const int total_ticks = std::max(dispatch_steps, 0) + replay_ticks;
	const std::uint64_t first_tick = restore_tick ? *restore_tick : d.step_index;

	auto& plan = d.gpu_plan;
	plan.per_tick.clear();
	plan.per_tick.reserve(static_cast<std::size_t>(total_ticks));
	for (int t = 0; t < total_ticks; ++t) {
		const std::uint64_t tick = first_tick + static_cast<std::uint64_t>(t) + 1;
		if (t < replay_ticks) {
			plan.per_tick.push_back(d.rollback_ring[tick % history].inputs);
			continue;
		}
		step_inputs frame;
		if (t == replay_ticks) {
			frame.impulses.assign(step_impulses.begin(), step_impulses.end());
		}
		if (history > 0) {
			auto& entry = d.rollback_ring[tick % history];
			entry.step = tick;
			entry.inputs = frame;
		}
		plan.per_tick.push_back(std::move(frame));
	}
	if (dispatch_steps <= 0) {
		d.gpu_pending_impulses.assign(step_impulses.begin(), step_impulses.end());
	}

	d.step_index = first_tick + static_cast<std::uint64_t>(total_ticks);

	plan.active = true;
	plan.reset = reset;
	plan.replay_ticks = replay_ticks;
	plan.total_ticks = total_ticks;
	plan.first_tick = first_tick;
	plan.restore_tick = restore_tick;
	plan.joint_drive_changes.swap(d.drive_changes);
	d.drive_changes.clear();
	for (const auto& change : plan.joint_drive_changes) {
		d.drive_change_marks[change.joint] = 0;
	}
	plan.contact_seeds = std::exchange(d.pending_contact_seeds, {});
	plan.body_seeds = std::exchange(d.pending_body_seeds, {});
	plan.full_joint_inputs = std::exchange(d.drive_changes_full, false) || restore_tick.has_value();
	if (restore_tick) {
		++d.joint_inputs_generation;
	}
	++plan.generation;

	record_consumed_resets(d, transform, motion);
}

auto gse::physics::apply_step_inputs(const step_inputs& inputs, data& d, write<transform_component>& transform, write<motion_component>& motion, const std::span<const mass_properties> props) -> void {
	for (const auto& kinematic : inputs.kinematics) {
		auto* mc = motion.find(kinematic.owner);
		auto* tc = transform.find(kinematic.owner);
		if (!mc || !tc || !is_kinematic(*mc)) {
			continue;
		}
		*tc = kinematic.start;
		mc->current_velocity = kinematic.velocity;
		mc->angular_velocity = kinematic.angular_velocity;
	}

	for (const auto& req : inputs.impulses) {
		auto* mc = motion.find(req.target);
		if (!mc || !is_dynamic(*mc)) {
			continue;
		}
		if (req.resumed_at) {
			mc->current_velocity = *req.resumed_at - impulse_velocity_lag(req.impulse, mass_of(*mc), std::max(d.physics_substeps, 1));
		}
		mc->current_velocity += req.impulse / mass_of(*mc);
		const auto idx = static_cast<std::size_t>(mc - motion.data());
		if (const auto* tc = transform.find(req.target); tc && idx < props.size()) {
			const auto inv_inertia = inv_inertial_tensor(props[idx].inv_inertia_body, tc->orientation);
			if (std::get<dynamic_body>(mc->body).update_orientation && is_rotatable(inv_inertia)) {
				mc->angular_velocity += inv_inertia * req.angular_impulse;
			}
		}
		d.sleep_counters.set(req.target, 0);
		if (idx < d.body_sleeping.size()) {
			d.body_sleeping[idx] = 0;
		}
	}
}

auto gse::physics::step_all_asleep(const step_inputs& inputs, const data& d, write<motion_component>& motion) -> bool {
	for (const auto& input : inputs.motors) {
		if (magnitude(input.motor.velocity_drive_target) > meters_per_second(.01f)) {
			return false;
		}
	}

	const auto motion_ids = motion.owner_ids();
	for (std::size_t i = 0; i < motion.size(); ++i) {
		if (!is_dynamic(motion[i])) {
			continue;
		}
		if (d.sleep_counters.get(motion_ids[i]) < vbd::limits.sleep_threshold) {
			return false;
		}
	}
	return true;
}

auto gse::physics::gpu_world_quiescent(const step_inputs& inputs, const data& d, write<motion_component>& motion) -> bool {
	if (!inputs.impulses.empty() || !d.gpu_pending_impulses.empty() || d.gpu_solver.pending_dispatch() || history_steps(d) > 0) {
		return false;
	}
	if (d.drive_changes_full || !d.drive_changes.empty() || !d.pending_contact_seeds.empty() || !d.pending_body_seeds.empty() || d.muscles.size() > 0) {
		return false;
	}
	for (std::size_t i = 0; i < motion.size(); ++i) {
		if (motion[i].reset_pending != 0 || is_kinematic(motion[i])) {
			return false;
		}
	}
	return step_all_asleep(inputs, d, motion);
}

auto gse::physics::history_steps(const data& d) -> std::size_t {
	return static_cast<std::size_t>(std::max({ d.rollback_history_steps, d.rollback_history_floor, 0 }));
}

auto gse::physics::snapshot_step(data& d, write<transform_component>& transform, write<motion_component>& motion, const step_inputs& inputs) -> void {
	const auto history = history_steps(d);
	if (history == 0) {
		if (!d.rollback_ring.empty()) {
			d.rollback_ring.clear();
		}
		return;
	}

	trace::scope_guard _{ trace_id<"physics::snapshot_step">() };

	if (d.rollback_ring.size() != history) {
		d.rollback_ring.assign(history, {});
	}

	auto& snap = d.rollback_ring[d.step_index % history];
	snap.step = d.step_index;

	const auto owners = motion.owner_ids();
	snap.bodies.clear();
	snap.bodies.reserve(motion.size());
	for (std::size_t i = 0; i < motion.size(); ++i) {
		if (const auto* tc = transform.find(owners[i])) {
			snap.bodies.push_back({
				.owner = owners[i],
				.transform = *tc,
				.motion = motion[i],
			});
		}
	}

	const auto previous = d.vbd_solver.previous_velocities();
	const auto weights = d.vbd_solver.accel_weights();
	const auto carried_count = std::min({ previous.size(), weights.size(), owners.size() });
	snap.carried.clear();
	snap.carried.reserve(carried_count);
	for (std::size_t i = 0; i < carried_count; ++i) {
		snap.carried.push_back({
			.owner = owners[i],
			.previous_velocity = previous[i],
			.accel_weight = weights[i],
		});
	}

	snap.sleep_counters = d.sleep_counters;
	snap.joints = d.joints;
	snap.muscles = d.muscles;
	snap.contact_cache = d.contact_cache;
	snap.inputs = inputs;
}

auto gse::physics::restore_step(data& d, const step_snapshot& snap, write<transform_component>& transform, write<motion_component>& motion) -> void {
	trace::scope_guard _{ trace_id<"physics::restore_step">() };

	for (const auto& body : snap.bodies) {
		if (auto* tc = transform.find(body.owner)) {
			*tc = body.transform;
		}
		if (auto* mc = motion.find(body.owner)) {
			*mc = body.motion;
		}
	}

	d.sleep_counters = snap.sleep_counters;
	d.joints = snap.joints;
	d.muscles = snap.muscles;
	d.contact_cache = snap.contact_cache;

	std::vector<vec3<velocity>> previous(motion.size());
	std::vector<float> weights(motion.size(), 0.f);
	for (const auto& carried : snap.carried) {
		const auto* mc = motion.find(carried.owner);
		if (!mc) {
			continue;
		}
		const auto index = static_cast<std::size_t>(mc - motion.data());
		previous[index] = carried.previous_velocity;
		weights[index] = carried.accel_weight;
	}
	d.vbd_solver.seed_carried(previous, weights);

	d.step_index = snap.step;
}

auto gse::physics::rollback(data& d, const rollback_request& request, write<transform_component>& transform, write<motion_component>& motion, write<collision_component>& collision, write<collision_result_component>& results) -> void {
	const auto steps = request.steps;
	const auto history = static_cast<std::uint64_t>(history_steps(d));
	if (steps == 0 || history == 0 || steps >= history || steps > d.step_index || d.rollback_ring.size() != history) {
		log::println(
			log::level::warning,
			log::category::physics,
			"rollback of {} step(s) refused: history holds {} step(s) and {} have been simulated",
			steps,
			history,
			d.step_index
		);
		return;
	}

	const auto target = d.step_index - steps;
	const auto& snap = d.rollback_ring[target % history];
	if (snap.step != target) {
		log::println(
			log::level::warning,
			log::category::physics,
			"rollback to step {} refused: the ring slot holds step {}",
			target,
			snap.step
		);
		return;
	}

	for (const auto& override : request.overrides) {
		if (override.step <= target || override.step > d.step_index) {
			continue;
		}
		auto& entry = d.rollback_ring[override.step % history];
		if (entry.step != override.step) {
			continue;
		}
		if (const auto it = std::ranges::find(entry.inputs.motors, override.owner, &motor_input::owner); it != entry.inputs.motors.end()) {
			it->motor = override.motor;
		}
		else {
			entry.inputs.motors.push_back({
				.owner = override.owner,
				.motor = override.motor,
			});
		}
	}

	std::vector<step_inputs> replay;
	replay.reserve(steps);
	for (std::uint64_t s = target + 1; s <= d.step_index; ++s) {
		const auto& entry = d.rollback_ring[s % history];
		if (entry.step != s) {
			log::println(
				log::level::warning,
				log::category::physics,
				"rollback refused: the ring slot for step {} holds step {}",
				s,
				entry.step
			);
			return;
		}
		replay.push_back(entry.inputs);
	}

	const auto apply_body_overrides = [&](const std::uint64_t at) {
		for (const auto& body : request.body_overrides) {
			if (body.step != at) {
				continue;
			}
			if (auto* tc = transform.find(body.owner)) {
				*tc = body.transform;
			}
			if (auto* mc = motion.find(body.owner)) {
				*mc = body.motion;
				d.sleep_counters.set(body.owner, 0);
				const auto index = static_cast<std::size_t>(mc - motion.data());
				if (index < d.body_sleeping.size()) {
					d.body_sleeping[index] = 0;
				}
			}
		}
	};

	trace::scope_guard _{ trace_id<"physics::rollback">() };
	restore_step(d, snap, transform, motion);
	apply_body_overrides(target);
	for (std::size_t i = 0; i < replay.size(); ++i) {
		update_vbd(1, d, transform, motion, collision, results, std::span<const step_inputs>(replay.data() + i, 1));
		apply_body_overrides(d.step_index);
	}
}

auto gse::physics::update_vbd(const int steps, data& d, write<transform_component>& transform, write<motion_component>& motion, write<collision_component>& collision, write<collision_result_component>& results, const std::span<const step_inputs> per_step) -> void {
	trace::scope_guard _{ trace_id<"vbd_cpu::update">() };

	const auto const_update_time = system_clock::constant_update_time();
	const int substeps = std::max(d.physics_substeps, 1);
	const auto sub_dt = const_update_time / static_cast<float>(substeps);

	d.body_airborne.resize(motion.size(), 1);
	d.body_sleeping.resize(motion.size(), 0);

	if (per_step.size() < static_cast<std::size_t>(std::max(steps, 0))) {
		log::println(
			log::level::error,
			log::category::physics,
			"update_vbd asked for {} step(s) but was given inputs for {}; stepping none",
			steps,
			per_step.size()
		);
		return;
	}

	const auto& solver_cfg = d.vbd_solver.config();
	const length max_travel = solver_cfg.max_linear_speed * sub_dt * static_cast<float>(substeps - 1);
	const auto pair_sweep_margin = solver_cfg.speculative_margin + 2.f * max_travel;
	const auto broad_phase_chunks = static_cast<std::size_t>(std::max(d.broad_phase_chunks_per_worker, 1));

	std::vector<collision_pair> objects;
	std::vector<candidate_pair> pair_candidates;
	std::vector<vbd::velocity_motor_constraint> motor_constraints;
	std::vector<vbd::joint_constraint> joint_constraints;
	std::vector<vbd::muscle_constraint> muscle_constraints;
	std::vector<vbd::muscle_path_point> muscle_points;
	std::vector<std::uint32_t> muscle_slots;
	std::vector<vbd::body_state> bodies;
	std::vector<vbd::body_state> result_bodies;
	std::vector<std::uint8_t> has_transform;

	body_build_view view{
		.motion_owners = motion.owner_ids(),
		.motions = { motion.data(), motion.size() },
		.transform_owners = transform.owner_ids(),
		.transforms = { transform.data(), transform.size() },
		.collision_owners = collision.owner_ids(),
		.collisions = { collision.data(), collision.size() },
		.hulls = d.hulls,
	};

	std::vector<mass_properties> body_props;
	build_mass_properties(view, body_props);
	view.mass_props = body_props;

	const int total_substeps = steps * substeps;
	for (int step = 0; step < total_substeps; ++step) {
		trace::scope_guard _{ trace_id<"vbd_cpu::substep">() };

		const auto& in = per_step[static_cast<std::size_t>(step / substeps)];
		if (step % substeps == 0) {
			apply_step_inputs(in, d, transform, motion, body_props);
			consume_body_resets(d, motion);
			if (step_all_asleep(in, d, motion)) {
				trace::scope_guard _{ trace_id<"vbd_cpu::asleep_skip">() };
				step += substeps - 1;
				++d.step_index;
				d.moving_contacts.clear();
				snapshot_step(d, transform, motion, in);
				continue;
			}
		}

		if (build_body_states(view, d.sleep_counters, bodies, d.id_to_body_index, d.id_to_body_index_entries, has_transform)) {
			++d.body_index_generation;
		}

		std::ranges::fill(
			d.body_airborne,
			std::uint8_t{ 1 }
		);

		for (collision_result_component& res : results) {
			res.colliding = false;
			res.collision_normal = {};
			res.penetration = {};
			res.collision_points.clear();
		}

		{
			trace::scope_guard _{ trace_id<"vbd_cpu::begin_frame">() };
			d.vbd_solver.begin_frame(bodies, view.motion_owners, d.contact_cache);
		}
		if (step == 0) {
			for (const auto& bs : d.pending_body_seeds) {
				if (const auto it = d.id_to_body_index.find(bs.owner); it != d.id_to_body_index.end()) {
					d.vbd_solver.seed_accel_weight(it->second, bs.accel_weight, sub_dt);
				}
			}
			for (const auto& cs : d.pending_contact_seeds) {
				const auto& c = cs.contact;
				d.contact_cache.store(cs.entity_a, cs.entity_b, unpack_feature(c.feature_key), {
					.lambda = c.lambda,
					.penalty = c.penalty,
					.normal = c.normal,
					.tangent_u = c.tangent_u,
					.tangent_v = c.tangent_v,
					.local_anchor_a = c.local_anchor_a,
					.local_anchor_b = c.local_anchor_b,
					.sticking = c.sticking != 0
				});
			}
			d.pending_body_seeds.clear();
			d.pending_contact_seeds.clear();
		}

		const bool rebuild_pairs = step % substeps == 0 || !pair_set_valid(objects, max_travel);
		if (rebuild_pairs) {
			objects = collect_collision_objects(transform, collision, motion, d.id_to_body_index, d.hulls);
			pair_candidates = build_pair_set(objects, d.non_colliding_pairs, pair_sweep_margin, broad_phase_chunks);
		}
		add_scene_contacts_to_solver(
			d.vbd_solver,
			d.contact_cache,
			objects,
			pair_candidates,
			sub_dt,
			results,
			d.body_airborne,
			broad_phase_chunks
		);

		build_motor_constraints(in.motors, d.id_to_body_index, d.body_airborne, d.vbd_solver.body_states(), motor_constraints);
		for (const auto& constraint : motor_constraints) {
			d.vbd_solver.add_motor_constraint(constraint);
		}

		d.vbd_solver.set_curve_words(d.curve_words);
		build_joint_constraints(d.joints.items(), d.id_to_body_index, bodies, joint_constraints);
		for (const auto& constraint : joint_constraints) {
			d.vbd_solver.add_joint_constraint(constraint);
		}

		build_muscle_constraints(d.muscles.items(), d.id_to_body_index, muscle_constraints, muscle_points, &muscle_slots);
		for (const auto& constraint : muscle_constraints) {
			d.vbd_solver.add_muscle_constraint(constraint, std::span(muscle_points).subspan(constraint.path_first, constraint.path_count + constraint.wrap_count));
		}

		d.vbd_solver.solve(sub_dt);
		if (d.contact_history.active()) {
			trace::scope_guard _{ trace_id<"vbd_cpu::contact_fold">() };
			d.contact_history.fold(d.vbd_solver.graph().contact_constraints(), view.motion_owners, std::span<const vbd::body_state>(d.vbd_solver.body_states()), sub_dt);
		}
		if (d.trace.island_convergence) {
			accumulate_island_convergence(d, d.vbd_solver.convergence_counts());
			if ((step + 1) % substeps == 0) {
				report_island_convergence(d);
			}
		}

		{
			std::uint32_t ji = 0;
			const auto& solved_joints = d.vbd_solver.graph().joint_constraints();
			for (auto& jd : d.joints.items()) {
				const auto it_a = d.id_to_body_index.find(jd.entity_a);
				const auto it_b = d.id_to_body_index.find(jd.entity_b);
				if (it_a == d.id_to_body_index.end() || it_b == d.id_to_body_index.end()) {
					continue;
				}
				if (ji < solved_joints.size()) {
					const auto& sj = solved_joints[ji];
					jd.pos_lambda = sj.pos_lambda;
					jd.pos_penalty = sj.pos_penalty;
					jd.ang_lambda = sj.ang_lambda;
					jd.ang_penalty = sj.ang_penalty;
				}
				++ji;
			}
		}

		{
			const auto& solved_muscles = d.vbd_solver.graph().muscle_constraints();
			const auto muscle_items = d.muscles.items();
			for (std::size_t i = 0; i < muscle_items.size() && i < muscle_slots.size(); ++i) {
				if (const auto slot = muscle_slots[i]; slot < solved_muscles.size()) {
					muscle_items[i].activation = solved_muscles[slot].activation;
					muscle_items[i].fiber_projection = solved_muscles[slot].fiber_projection_start;
				}
			}
		}

		{
			trace::scope_guard _{ trace_id<"vbd_cpu::end_frame">() };
			d.vbd_solver.end_frame(result_bodies, d.contact_cache);
		}

		{
			trace::scope_guard _{ trace_id<"vbd_cpu::writeback">() };
			const auto result_motion_ids = motion.owner_ids();
			const bool result_transform_order_matches =
				transform.size() == motion.size() && std::ranges::equal(result_motion_ids, transform.owner_ids());
			for (std::size_t i = 0; i < motion.size(); ++i) {
				auto& mc = motion[i];
				const auto eid = result_motion_ids[i];
				auto* tc = result_transform_order_matches ? std::addressof(transform[i]) : transform.find(eid);
				if (!tc) {
					continue;
				}
				const auto& bs = result_bodies[i];
				const auto* dyn = std::get_if<dynamic_body>(&mc.body);
				if (is_static(mc)) {
					continue;
				}
				if (!dyn) {
					tc->position = origin_from_com(bs.position, bs.orientation, bs.com_local);
					tc->orientation = bs.orientation;
					continue;
				}

				tc->position = origin_from_com(bs.position, bs.orientation, bs.com_local);
				mc.current_velocity = bs.velocity;
				if (dyn->update_orientation) {
					tc->orientation = bs.orientation;
					mc.angular_velocity = bs.angular_velocity;
				}

				d.sleep_counters.set(eid, bs.sleep_counter);
				if (i < d.body_sleeping.size()) {
					d.body_sleeping[i] = bs.sleeping() ? 1 : 0;
				}
			}

		}

		if ((step + 1) % substeps == 0) {
			++d.step_index;
			if (d.contact_history.active()) {
				trace::scope_guard _{ trace_id<"vbd_cpu::contact_close">() };
				d.contact_history.list_moving(std::span<const vbd::body_state>(result_bodies), const_update_time, d.step_index, d.moving_contacts);
				d.contact_history.close_step(d.step_index, d.contact_events);
			}
			else {
				d.moving_contacts.clear();
			}
			snapshot_step(d, transform, motion, in);
		}
	}
}

auto gse::physics::frame(context& ctx, const std::optional<shared_view<gpu::context::data>> gpu_s, data& d, const channel_read<vbd::solver_upload> uploads_in, const channel_write<gpu_solver_frame_info> frame_out, const channel_write<gpu::render_pass_request> pass_out) -> async::task<> {
	if (!gpu_s || !gpu_solver_driving(d)) {
		co_return;
	}

	const auto payloads = ctx.drain_channel<gpu_upload_payload>();
	const auto& uploads = uploads_in.of<vbd::solver_upload>();
	const vbd::solver_upload* payload = nullptr;
	if (!payloads.empty()) {
		payload = &payloads.back().upload;
	}
	else if (!uploads.empty()) {
		payload = &uploads[0];
	}

	if (payload) {
		trace::scope_guard _{ trace_id<"physics::frame::upload">() };
		d.gpu_solver.measure_scene(*payload);
		d.gpu_solver.ensure_capacity(*gpu_s);
		if (d.gpu_solver.buffers_created()) {
			d.gpu_solver.upload(*payload);
		}
	}

	if (!d.gpu_solver.buffers_created()) {
		co_return;
	}

	d.gpu_solver.ensure_ring(*gpu_s->device, static_cast<std::uint32_t>(history_steps(d)));

	if (d.gpu_solver.pending_dispatch()) {
		{
			trace::scope_guard _{ trace_id<"physics::frame::commit_upload">() };
			d.gpu_solver.commit_upload();
		}
		co_await d.gpu_solver.dispatch_compute(ctx, pass_out, gpu_s->render_graph->has_output());
	}

	frame_out.push<gpu_solver_frame_info>(gpu_solver_frame_info_of(d));
}