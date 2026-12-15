export module gse.physics:narrow_phase_collision;

import gse.concurrency;
import gse.containers;
import gse.core;
import gse.diag;
import gse.ecs;
import gse.math;
import gse.meta;
import gse.time;
import std;

import :bounding_box;
import :contact_manifold;
import :convex_hull;
import :hull_collision;
import :transform_component;

export namespace gse::narrow_phase_collision {
	struct sat_result {
		vec3f normal;
		separation separation;
		bool is_speculative;
	};

	struct shape_data {
		const physics::transform_component* tc = nullptr;
		const physics::collision_shape* shape = nullptr;
		const physics::convex_hull* hull = nullptr;
		std::uint32_t body_index = 0;
	};

	auto sat_speculative(
		const bounding_box& bb1,
		const bounding_box& bb2,
		length speculative_margin
	) -> std::optional<sat_result>;

	auto generate_manifold(
		const bounding_box& bb1,
		const bounding_box& bb2,
		const vec3f& normal,
		separation separation,
		bool prefer_reference_a
	) -> contact_manifold;

	auto speculative_test(
		const shape_data& a,
		const shape_data& b,
		length speculative_margin
	) -> std::optional<sat_result>;

	auto generate_shape_manifold(
		const shape_data& a,
		const shape_data& b,
		const vec3f& normal,
		separation separation
	) -> contact_manifold;

	struct obb_query_result {
		vec3<position> closest;
		vec3f normal;
		length signed_distance;
	};

	struct segment_obb_hit {
		length distance;
		vec3f normal;
	};

	auto query_obb(
		const bounding_box& bb,
		const vec3<position>& point
	) -> obb_query_result;

	auto segment_obb_query(
		const bounding_box& bb,
		const vec3<position>& seg_start,
		const vec3<position>& seg_end
	) -> std::pair<vec3<position>, obb_query_result>;

	auto segment_obb_first_hit(
		const bounding_box& bb,
		const vec3<position>& seg_start,
		const vec3<position>& seg_end
	) -> std::optional<segment_obb_hit>;
}

namespace gse::narrow_phase_collision {
	constexpr float sat_axis_relative_tolerance = 0.95f;
	constexpr float sat_axis_absolute_tolerance = 0.01f;

	enum class sat_axis_source {
		face,
		cross,
	};

	struct minkowski_point {
		vec3<length> point;
		vec3<position> support_a;
		vec3<position> support_b;
	};

	struct face_info {
		std::uint8_t face_index = 0;
		std::array<vec3<position>, 4> vertices;
		vec3f normal;
		float max_dot = -std::numeric_limits<float>::max();
	};

	struct active_sides {
		std::array<std::uint8_t, 2> values = { feature_side_none, feature_side_none };
		std::uint8_t count = 0;
	};

	struct clip_vertex {
		vec3<position> point;
		active_sides reference_sides;
		active_sides incident_sides;
	};

	struct clipped_face_contacts {
		std::inplace_vector<clip_vertex, 9> vertices;
		bool reference_is_a = true;
		std::uint8_t reference_face = 0;
		std::uint8_t incident_face = 0;
	};

	// FIXME(GCC): TEMPORARY COMPILER WORKAROUND. GCC trunk 20260602 corrupts
	// the module CMI when this partition serializes direct or implicit default
	// construction of std::inplace_vector<clip_vertex, 9> under -freflection.
	// Copying an existing empty vector is clean. Remove this seed and restore
	// normal local default construction once the upstream modules bug is fixed.
	// The definition lives in NarrowPhaseCollisions.cpp so the bad construction
	// path is kept out of this exported partition BMI.
	extern const std::inplace_vector<clip_vertex, 9> empty_clip_vertices;

	struct plane {
		vec3f normal;
		vec3<position> point;
	};

	struct sat_axis_choice {
		vec3f axis = {};
		length overlap = meters(std::numeric_limits<float>::max());
		length extent_scale = {};
		sat_axis_source source = sat_axis_source::face;
		bool valid = false;
	};

	auto support_obb(
		const bounding_box& bb,
		const vec3f& dir
	) -> vec3<position>;

	auto minkowski_difference(
		const bounding_box& bb1,
		const bounding_box& bb2,
		const vec3f& dir
	) -> minkowski_point;

	auto add_side(
		active_sides& sides,
		std::uint8_t side
	) -> void;

	auto shared_sides(
		const active_sides& lhs,
		const active_sides& rhs
	) -> active_sides;

	auto vertex_side_set(
		std::uint8_t ordinal
	) -> active_sides;

	auto feature_type_from_sides(
		const active_sides& sides
	) -> feature_type;

	auto find_best_face_info(
		const bounding_box& bb,
		const vec3f& dir
	) -> face_info;

	auto reference_edge_side_id(
		std::size_t edge_index
	) -> std::uint8_t;

	auto clip_polygon(
		const std::inplace_vector<clip_vertex, 9>& subject,
		const plane& p,
		bool keep_greater,
		bool tag_reference_side,
		std::uint8_t reference_side
	) -> std::inplace_vector<clip_vertex, 9>;

	auto build_clipped_face_contacts(
		const bounding_box& bb1,
		const bounding_box& bb2,
		const vec3f& collision_normal,
		bool prefer_reference_a
	) -> std::optional<clipped_face_contacts>;

	auto build_feature_from_clip_vertex(
		const clipped_face_contacts& clipped,
		const clip_vertex& vertex
	) -> feature_id;

	auto should_replace_sat_choice(
		const sat_axis_choice& best,
		length overlap,
		length extent_scale
	) -> bool;

	auto update_sat_choice(
		sat_axis_choice& best,
		const vec3f& axis,
		length overlap,
		sat_axis_source source,
		length extent_scale
	) -> void;

	auto prefer_face_sat_axis(
		sat_axis_choice best,
		const sat_axis_choice& best_face
	) -> sat_axis_choice;

	auto sat_penetration(
		const bounding_box& bb1,
		const bounding_box& bb2
	) -> std::pair<vec3f, length>;

	auto pose_of(
		const shape_data& s
	) -> physics::hull_pose;

	auto hull_sat_to_result(
		const physics::hull_sat& sat
	) -> std::optional<sat_result>;

	auto box_hull_speculative(
		const shape_data& box,
		const physics::box_shape& box_shape,
		const shape_data& hull,
		length margin
	) -> std::optional<sat_result>;

	auto sphere_hull_speculative(
		const vec3<position>& center,
		length radius,
		const shape_data& hull,
		length margin
	) -> std::optional<sat_result>;

	auto capsule_hull_speculative(
		const bounding_box& cap_bb,
		length half_height,
		length radius,
		const shape_data& hull,
		length margin
	) -> std::optional<sat_result>;

	auto hull_hull_speculative(
		const shape_data& a,
		const shape_data& b,
		length margin
	) -> std::optional<sat_result>;

	auto box_hull_manifold(
		const shape_data& box,
		const physics::box_shape& box_shape,
		const shape_data& hull,
		const vec3f& normal
	) -> contact_manifold;

	auto sphere_hull_manifold(
		const vec3<position>& center,
		length radius,
		const shape_data& hull,
		const vec3f& normal
	) -> contact_manifold;

	auto capsule_hull_manifold(
		const bounding_box& cap_bb,
		length half_height,
		length radius,
		const shape_data& hull,
		const vec3f& normal
	) -> contact_manifold;

	auto hull_hull_manifold(
		const shape_data& a,
		const shape_data& b,
		const vec3f& normal
	) -> contact_manifold;

	constexpr std::uint8_t hull_surface_index = 9;
	constexpr std::uint8_t sphere_surface_index = 6;
	constexpr std::uint8_t capsule_barrel_index = 6;
	constexpr std::uint8_t capsule_cap_a_index = 7;
	constexpr std::uint8_t capsule_cap_b_index = 8;

	auto capsule_endpoints(
		const bounding_box& bb,
		length half_height
	) -> std::pair<vec3<position>, vec3<position>>;

	auto closest_point_on_segment(
		const vec3<position>& a,
		const vec3<position>& b,
		const vec3<position>& p
	) -> vec3<position>;

	auto segment_segment_closest_params(
		const vec3<position>& p1,
		const vec3<position>& q1,
		const vec3<position>& p2,
		const vec3<position>& q2
	) -> std::pair<float, float>;

	auto classify_box_face(
		const bounding_box& bb,
		const vec3f& direction
	) -> std::uint8_t;

	auto classify_capsule_feature(
		float t_param
	) -> std::pair<feature_type, std::uint8_t>;

	auto sphere_sphere_speculative(
		const vec3<position>& ca,
		length ra,
		const vec3<position>& cb,
		length rb,
		length margin
	) -> std::optional<sat_result>;

	auto box_sphere_speculative(
		const bounding_box& bb,
		const vec3<position>& center,
		length radius,
		length margin
	) -> std::optional<sat_result>;

	auto capsule_capsule_speculative(
		const bounding_box& bb_a,
		length ha,
		length ra,
		const bounding_box& bb_b,
		length hb,
		length rb,
		length margin
	) -> std::optional<sat_result>;

	auto box_capsule_speculative(
		const bounding_box& bb,
		const bounding_box& cap_bb,
		length half_h,
		length radius,
		length margin
	) -> std::optional<sat_result>;

	auto sphere_capsule_speculative(
		const vec3<position>& sph_center,
		length sph_r,
		const bounding_box& cap_bb,
		length cap_h,
		length cap_r,
		length margin
	) -> std::optional<sat_result>;

	auto sphere_sphere_manifold(
		const vec3<position>& ca,
		length ra,
		const vec3<position>& cb,
		length rb,
		const vec3f& normal,
		separation separation
	) -> contact_manifold;

	auto box_sphere_manifold(
		const bounding_box& bb,
		const vec3<position>& center,
		length radius,
		const vec3f& normal,
		separation separation
	) -> contact_manifold;

	auto capsule_capsule_manifold(
		const bounding_box& bb_a,
		length ha,
		length ra,
		const bounding_box& bb_b,
		length hb,
		length rb,
		const vec3f& normal,
		separation separation
	) -> contact_manifold;

	auto box_capsule_manifold(
		const bounding_box& bb,
		const bounding_box& cap_bb,
		length cap_h,
		length cap_r,
		const vec3f& normal,
		separation separation
	) -> contact_manifold;

	auto sphere_capsule_manifold(
		const vec3<position>& sph_center,
		length sph_r,
		const bounding_box& cap_bb,
		length cap_h,
		length cap_r,
		const vec3f& normal,
		separation separation
	) -> contact_manifold;
}

auto gse::narrow_phase_collision::support_obb(const bounding_box& bb, const vec3f& dir) -> vec3<position> {
	auto result = bb.center();
	const auto he = bb.half_extents();
	const auto obb = bb.obb();

	for (int i = 0; i < 3; ++i) {
		constexpr float tol = 1e-6f;
		const float d = dot(dir, obb.axes[i]);

		float s = 0.0f;
		if (d > tol) {
			s = 1.0f;
		}
		if (d < -tol) {
			s = -1.0f;
		}

		result += obb.axes[i] * he[i] * s;
	}

	return result;
}

auto gse::narrow_phase_collision::minkowski_difference(const bounding_box& bb1, const bounding_box& bb2, const vec3f& dir) -> minkowski_point {
	minkowski_point result{
		.support_a = support_obb(bb1, dir),
		.support_b = support_obb(bb2, -dir),
	};
	result.point = result.support_a - result.support_b;
	return result;
}

auto gse::narrow_phase_collision::add_side(active_sides& sides, const std::uint8_t side) -> void {
	if (side == feature_side_none) {
		return;
	}

	for (std::uint8_t i = 0; i < sides.count; ++i) {
		if (sides.values[i] == side) {
			return;
		}
	}

	if (sides.count >= sides.values.size()) {
		return;
	}

	sides.values[sides.count++] = side;
	std::ranges::sort(sides.values.begin(), sides.values.begin() + sides.count);
}

auto gse::narrow_phase_collision::shared_sides(const active_sides& lhs, const active_sides& rhs) -> active_sides {
	active_sides shared;
	for (std::uint8_t i = 0; i < lhs.count; ++i) {
		for (std::uint8_t j = 0; j < rhs.count; ++j) {
			if (lhs.values[i] == rhs.values[j]) {
				add_side(shared, lhs.values[i]);
			}
		}
	}
	return shared;
}

auto gse::narrow_phase_collision::vertex_side_set(const std::uint8_t ordinal) -> active_sides {
	active_sides sides;
	switch (ordinal % 4) {
		case 0:
			add_side(sides, 0);
			add_side(sides, 2);
			break;
		case 1:
			add_side(sides, 1);
			add_side(sides, 2);
			break;
		case 2:
			add_side(sides, 1);
			add_side(sides, 3);
			break;
		default:
			add_side(sides, 0);
			add_side(sides, 3);
			break;
	}
	return sides;
}

auto gse::narrow_phase_collision::feature_type_from_sides(const active_sides& sides) -> feature_type {
	if (sides.count == 0) {
		return feature_type::face;
	}
	return (sides.count == 1 ? feature_type::edge : feature_type::vertex);
}

auto gse::narrow_phase_collision::find_best_face_info(const bounding_box& bb, const vec3f& dir) -> face_info {
	face_info best;
	const auto& normals = bb.face_normals();
	for (std::uint8_t i = 0; i < normals.size(); ++i) {
		if (const float score = dot(normals[i], dir); score > best.max_dot) {
			best.face_index = i;
			best.vertices = bb.face_vertices(i);
			best.normal = normals[i];
			best.max_dot = score;
		}
	}
	return best;
}

auto gse::narrow_phase_collision::reference_edge_side_id(const std::size_t edge_index) -> std::uint8_t {
	static constexpr std::array<std::uint8_t, 4> side_ids = { 2, 1, 3, 0 };
	return side_ids[edge_index % side_ids.size()];
}

auto gse::narrow_phase_collision::clip_polygon(const std::inplace_vector<clip_vertex, 9>& subject, const plane& p, const bool keep_greater, const bool tag_reference_side, const std::uint8_t reference_side) -> std::inplace_vector<clip_vertex, 9> {
	auto out = subject;
	out.clear();
	if (subject.empty()) {
		return out;
	}

	constexpr length clip_epsilon = meters(1e-4f);
	const auto inside = [&](const length signed_distance) {
		return keep_greater ? signed_distance >= -clip_epsilon : signed_distance <= clip_epsilon;
	};

	auto prev = subject.back();
	length prev_dist = dot(p.normal, prev.point - p.point);
	bool prev_inside = inside(prev_dist);

	for (auto curr : subject) {
		const length curr_dist = dot(p.normal, curr.point - p.point);
		const bool curr_inside = inside(curr_dist);

		if (prev_inside != curr_inside) {
			const length denom = prev_dist - curr_dist;
			if (abs(denom) > meters(1e-6f)) {
				const float t = prev_dist / denom;
				clip_vertex intersection{
					.point = prev.point + (curr.point - prev.point) * t,
					.reference_sides = shared_sides(prev.reference_sides, curr.reference_sides),
					.incident_sides = shared_sides(prev.incident_sides, curr.incident_sides),
				};
				if (tag_reference_side) {
					add_side(intersection.reference_sides, reference_side);
				}
				out.push_back(intersection);
			}
		}

		if (curr_inside) {
			if (tag_reference_side && abs(curr_dist) <= clip_epsilon) {
				add_side(curr.reference_sides, reference_side);
			}
			out.push_back(curr);
		}

		prev = curr;
		prev_dist = curr_dist;
		prev_inside = curr_inside;
	}

	return out;
}

auto gse::narrow_phase_collision::build_clipped_face_contacts(const bounding_box& bb1, const bounding_box& bb2, const vec3f& collision_normal, const bool prefer_reference_a) -> std::optional<clipped_face_contacts> {
	vec3f n = normalize(collision_normal);
	if (dot(n, bb2.center() - bb1.center()) < length{}) {
		n = -n;
	}

	const auto info1 = find_best_face_info(bb1, n);
	const auto info2 = find_best_face_info(bb2, -n);

	if (constexpr float reference_face_similarity_threshold = 0.85f; std::max(info1.max_dot, info2.max_dot) < reference_face_similarity_threshold) {
		return std::nullopt;
	}

	constexpr float reference_face_preference_margin = 0.02f;
	const bool reference_is_a = std::abs(info1.max_dot - info2.max_dot) <= reference_face_preference_margin ? prefer_reference_a : info1.max_dot > info2.max_dot;
	const auto& reference_info = reference_is_a ? info1 : info2;
	const auto& incident_info = reference_is_a ? info2 : info1;

	auto polygon = empty_clip_vertices;
	for (std::uint8_t i = 0; i < incident_info.vertices.size(); ++i) {
		polygon.push_back({
			.point = incident_info.vertices[i],
			.incident_sides = vertex_side_set(i),
		});
	}

	const auto reference_normal = normalize(reference_info.normal);
	auto reference_center = reference_info.vertices[0];
	for (std::size_t i = 1; i < reference_info.vertices.size(); ++i) {
		reference_center += (reference_info.vertices[i] - reference_info.vertices[0]) * 0.25f;
	}

	for (std::size_t i = 0; i < reference_info.vertices.size(); ++i) {
		if (polygon.empty()) {
			break;
		}

		const auto& v1 = reference_info.vertices[i];
		const auto& v2 = reference_info.vertices[(i + 1) % reference_info.vertices.size()];

		const auto edge_vec = v2 - v1;
		if (magnitude(edge_vec) < meters(1e-6f)) {
			continue;
		}

		const auto edge = normalize(edge_vec);
		vec3f plane_normal = cross(reference_normal, edge);
		const float plane_length = magnitude(plane_normal);
		if (plane_length < 1e-6f) {
			continue;
		}
		plane_normal /= plane_length;

		if (dot(plane_normal, reference_center - v1) < meters(0.0f)) {
			plane_normal = -plane_normal;
		}

		polygon = clip_polygon(
			polygon,
			plane{ .normal = plane_normal, .point = v1 },
			true,
			true,
			reference_edge_side_id(i)
		);
	}

	if (polygon.empty()) {
		return clipped_face_contacts{
			.vertices = empty_clip_vertices,
			.reference_is_a = reference_is_a,
			.reference_face = reference_info.face_index,
			.incident_face = incident_info.face_index,
		};
	}

	const plane reference_plane{ .normal = reference_normal, .point = reference_info.vertices[0] };

	polygon = clip_polygon(polygon, reference_plane, false, false, feature_side_none);

	const float face_alignment = dot(reference_normal, -normalize(incident_info.normal));
	if (constexpr float slanted_face_alignment_threshold = 0.985f; !polygon.empty() && face_alignment < slanted_face_alignment_threshold) {
		length max_incident_span = meters(0.f);
		for (std::size_t i = 0; i < incident_info.vertices.size(); ++i) {
			const length edge_length = magnitude(
				incident_info.vertices[(i + 1) % incident_info.vertices.size()] - incident_info.vertices[i]
			);
			max_incident_span = std::max(max_incident_span, edge_length);
		}

		const length contact_band = std::clamp(
			max_incident_span * 0.1f,
			meters(0.01f),
			meters(0.1f)
		);
		length closest_plane_distance = meters(std::numeric_limits<float>::lowest());
		for (const auto& vertex : polygon) {
			const auto vertex_distance = dot(
				reference_normal,
				vertex.point - reference_plane.point
			);
			closest_plane_distance = std::max<length>(closest_plane_distance, vertex_distance);
		}

		auto filtered = polygon;
		filtered.clear();
		for (const auto& vertex : polygon) {
			if (const length dist = dot(reference_normal, vertex.point - reference_plane.point); closest_plane_distance - dist <= contact_band) {
				filtered.push_back(vertex);
			}
		}

		if (!filtered.empty()) {
			polygon = std::move(filtered);
		}
	}

	for (auto& vertex : polygon) {
		const length dist = dot(reference_normal, vertex.point - reference_plane.point);
		vertex.point -= reference_normal * dist;
	}

	return clipped_face_contacts{
		.vertices = std::move(polygon),
		.reference_is_a = reference_is_a,
		.reference_face = reference_info.face_index,
		.incident_face = incident_info.face_index,
	};
}

auto gse::narrow_phase_collision::build_feature_from_clip_vertex(const clipped_face_contacts& clipped, const clip_vertex& vertex) -> feature_id {
	if (clipped.reference_is_a) {
		return feature_id{
			.type_a = feature_type_from_sides(vertex.reference_sides),
			.type_b = feature_type_from_sides(vertex.incident_sides),
			.index_a = clipped.reference_face,
			.index_b = clipped.incident_face,
			.side_a0 = vertex.reference_sides.values[0],
			.side_a1 = vertex.reference_sides.values[1],
			.side_b0 = vertex.incident_sides.values[0],
			.side_b1 = vertex.incident_sides.values[1],
		};
	}

	return feature_id{
		.type_a = feature_type_from_sides(vertex.incident_sides),
		.type_b = feature_type_from_sides(vertex.reference_sides),
		.index_a = clipped.incident_face,
		.index_b = clipped.reference_face,
		.side_a0 = vertex.incident_sides.values[0],
		.side_a1 = vertex.incident_sides.values[1],
		.side_b0 = vertex.reference_sides.values[0],
		.side_b1 = vertex.reference_sides.values[1],
	};
}

auto gse::narrow_phase_collision::should_replace_sat_choice(const sat_axis_choice& best, const length overlap, const length extent_scale) -> bool {
	if (!best.valid) {
		return true;
	}

	if (overlap >= best.overlap) {
		return false;
	}

	const length replace_threshold = best.overlap * sat_axis_relative_tolerance - sat_axis_absolute_tolerance * std::max(
		extent_scale,
		meters(1e-3f)
	);

	return overlap < replace_threshold;
}

auto gse::narrow_phase_collision::update_sat_choice(sat_axis_choice& best, const vec3f& axis, const length overlap, const sat_axis_source source, const length extent_scale) -> void {
	if (should_replace_sat_choice(best, overlap, extent_scale)) {
		best = sat_axis_choice{
			.axis = axis,
			.overlap = overlap,
			.extent_scale = extent_scale,
			.source = source,
			.valid = true,
		};
	}
}

auto gse::narrow_phase_collision::prefer_face_sat_axis(sat_axis_choice best, const sat_axis_choice& best_face) -> sat_axis_choice {
	if (!best.valid || best.source != sat_axis_source::cross || !best_face.valid) {
		return best;
	}

	const length cross_replace_threshold = best_face.overlap * sat_axis_relative_tolerance - sat_axis_absolute_tolerance * std::max(
		best_face.extent_scale,
		meters(1e-3f)
	);

	if (best.overlap >= cross_replace_threshold) {
		return best_face;
	}

	return best;
}

auto gse::narrow_phase_collision::sat_penetration(const bounding_box& bb1, const bounding_box& bb2) -> std::pair<vec3f, length> {
	sat_axis_choice best_axis;
	sat_axis_choice best_face_axis;

	auto test_axis = [&](vec3f axis, const sat_axis_source source, const length extent_scale) {
		if (is_zero(axis)) {
			return;
		}
		axis = normalize(axis);

		auto project = [&](const bounding_box& bb) {
			length r = meters(0);
			const auto he = bb.half_extents();
			for (int i = 0; i < 3; ++i) {
				r += abs(dot(axis, bb.obb().axes[i]) * he[i]);
			}
			return r;
		};

		length r1 = project(bb1);
		length r2 = project(bb2);
		length dist = abs(dot(axis, bb1.center() - bb2.center()));
		length overlap = r1 + r2 - dist;

		if (overlap > meters(0.f)) {
			update_sat_choice(best_axis, axis, overlap, source, extent_scale);
			if (source == sat_axis_source::face) {
				update_sat_choice(best_face_axis, axis, overlap, source, extent_scale);
			}
		}
	};

	auto half = bb1.half_extents();
	auto half2 = bb2.half_extents();

	for (int i = 0; i < 3; ++i) {
		test_axis(bb1.obb().axes[i], sat_axis_source::face, half[i]);
		test_axis(bb2.obb().axes[i], sat_axis_source::face, half2[i]);
	}
	for (int i = 0; i < 3; ++i) {
		for (int j = 0; j < 3; ++j) {
			test_axis(
				cross(bb1.obb().axes[i], bb2.obb().axes[j]),
				sat_axis_source::cross,
				length{}
			);
		}
	}

	best_axis = prefer_face_sat_axis(best_axis, best_face_axis);
	return { best_axis.axis, best_axis.overlap };
}

auto gse::narrow_phase_collision::sat_speculative(const bounding_box& bb1, const bounding_box& bb2, const length speculative_margin) -> std::optional<sat_result> {
	sat_axis_choice best_axis;
	sat_axis_choice best_face_axis;
	bool all_positive = true;
	const auto obb1 = bb1.obb();
	const auto obb2 = bb2.obb();
	const auto half = bb1.half_extents();
	const auto half2 = bb2.half_extents();

	auto test_axis = [&](vec3f axis, const sat_axis_source source, const length extent_scale) {
		if (is_zero(axis)) {
			return true;
		}
		axis = normalize(axis);

		auto project = [&](const gse::obb& box, const vec3<displacement>& he) {
			length r = meters(0.f);
			for (int i = 0; i < 3; ++i) {
				r += abs(dot(axis, box.axes[i]) * he[i]);
			}
			return r;
		};

		const length r1 = project(obb1, half);
		const length r2 = project(obb2, half2);
		const length dist = abs(dot(axis, bb1.center() - bb2.center()));
		const length overlap = r1 + r2 - dist;

		if (overlap < -speculative_margin) {
			return false;
		}

		if (overlap <= meters(0.f)) {
			all_positive = false;
		}

		update_sat_choice(best_axis, axis, overlap, source, extent_scale);
		if (source == sat_axis_source::face) {
			update_sat_choice(best_face_axis, axis, overlap, source, extent_scale);
		}
		return true;
	};

	for (int i = 0; i < 3; ++i) {
		if (!test_axis(obb1.axes[i], sat_axis_source::face, half[i])) {
			return std::nullopt;
		}
		if (!test_axis(obb2.axes[i], sat_axis_source::face, half2[i])) {
			return std::nullopt;
		}
	}

	for (int i = 0; i < 3; ++i) {
		for (int j = 0; j < 3; ++j) {
			if (!test_axis(cross(obb1.axes[i], obb2.axes[j]), sat_axis_source::cross, length{})) {
				return std::nullopt;
			}
		}
	}

	best_axis = prefer_face_sat_axis(best_axis, best_face_axis);
	if (dot(best_axis.axis, bb2.center() - bb1.center()) < meters(0.0f)) {
		best_axis.axis = -best_axis.axis;
	}

	return sat_result{
		.normal = best_axis.axis,
		.separation = best_axis.overlap,
		.is_speculative = !all_positive,
	};
}

auto gse::narrow_phase_collision::generate_manifold(const bounding_box& bb1, const bounding_box& bb2, const vec3f& normal, const separation separation, const bool prefer_reference_a) -> contact_manifold {
	contact_manifold manifold;

	auto [tangent_u, tangent_v] = compute_tangent_basis(normal);
	manifold.tangent_u = tangent_u;
	manifold.tangent_v = tangent_v;

	struct manifold_candidate {
		vec3<position> position_on_a;
		vec3<position> position_on_b;
		feature_id feature;
	};

	const length contact_gap = -separation;
	const auto candidate_midpoint = [](const manifold_candidate& candidate) {
		return candidate.position_on_b + (candidate.position_on_a - candidate.position_on_b) * 0.5f;
	};

	const auto quantize = [](const length value) -> int {
		const float v = internal::to_storage(value);
		return static_cast<int>(std::floor(v * 10000.f + (v >= 0.f ? 0.5f : -0.5f)));
	};

	const auto derive_fallback_feature = [&](const vec3<position>& point) -> feature_id {
		const auto classify = [](const bounding_box& bb, const vec3f& support_dir, const vec3<position>& world_point) {
			struct detail {
				feature_type type = feature_type::face;
				std::uint8_t face = 0;
				std::uint8_t side0 = feature_side_none;
				std::uint8_t side1 = feature_side_none;
			};

			const auto normals = bb.face_normals();
			std::uint8_t face_index = 0;
			float best_dot = -std::numeric_limits<float>::max();
			for (std::uint8_t i = 0; i < normals.size(); ++i) {
				if (const float score = dot(normals[i], support_dir); score > best_dot) {
					best_dot = score;
					face_index = i;
				}
			}

			const auto half_extents = bb.half_extents();
			const auto box = bb.obb();
			const std::array<length, 3> local = { dot(world_point - box.center, box.axes[0]),
				dot(world_point - box.center, box.axes[1]),
				dot(world_point - box.center, box.axes[2]) };

			const std::uint8_t axis_idx = face_index / 2;
			const std::uint8_t u_axis = (axis_idx + 1) % 3;
			const std::uint8_t v_axis = (axis_idx + 2) % 3;
			const length tangent_scale = std::max(half_extents[u_axis], half_extents[v_axis]);
			const length boundary_threshold = std::clamp(
				tangent_scale * 0.002f,
				meters(0.0005f),
				meters(0.01f)
			);

			detail result{ .face = face_index };

			auto boundary_distance = [&](const std::uint8_t axis) -> length {
				const length half_extent = half_extents[axis];
				return half_extent - std::clamp(
					abs(local[axis]),
					length{},
					half_extent
				);
			};

			if (boundary_distance(u_axis) <= boundary_threshold) {
				result.side0 = local[u_axis] >= length{} ? 0 : 1;
			}
			if (boundary_distance(v_axis) <= boundary_threshold) {
				const std::uint8_t side = local[v_axis] >= length{} ? 2 : 3;
				if (result.side0 == feature_side_none) {
					result.side0 = side;
				}
				else if (result.side0 != side) {
					result.side1 = side;
				}
			}

			if (result.side0 == feature_side_none) {
				result.type = feature_type::face;
			}
			else {
				result.type = (result.side1 == feature_side_none ? feature_type::edge : feature_type::vertex);
			}
			if (result.side1 != feature_side_none && result.side1 < result.side0) {
				std::swap(result.side0, result.side1);
			}
			return result;
		};

		const auto detail_a = classify(bb1, normal, point);
		const auto detail_b = classify(bb2, -normal, point);
		return feature_id{
			.type_a = detail_a.type,
			.type_b = detail_b.type,
			.index_a = detail_a.face,
			.index_b = detail_b.face,
			.side_a0 = detail_a.side0,
			.side_a1 = detail_a.side1,
			.side_b0 = detail_b.side0,
			.side_b1 = detail_b.side1,
		};
	};

	std::vector<manifold_candidate> candidates;
	if (const auto clipped = build_clipped_face_contacts(bb1, bb2, normal, prefer_reference_a)) {
		candidates.reserve(clipped->vertices.size());
		for (const auto& vertex : clipped->vertices) {
			const vec3<position> position_on_a = clipped->reference_is_a ? vertex.point : (vertex.point - normal * contact_gap);
			const vec3<position> position_on_b = clipped->reference_is_a ? (vertex.point + normal * contact_gap) : vertex.point;
			candidates.push_back(
				manifold_candidate{
					.position_on_a = position_on_a,
					.position_on_b = position_on_b,
					.feature = build_feature_from_clip_vertex(*clipped, vertex),
				}
			);
		}
	}

	const auto sort_origin = bb1.center();
	std::ranges::sort(
		candidates,
		[&](const manifold_candidate& lhs, const manifold_candidate& rhs) {
			const std::uint64_t lhs_key = pack_feature(lhs.feature);
			const std::uint64_t rhs_key = pack_feature(rhs.feature);
			if (lhs_key != rhs_key) {
				return lhs_key < rhs_key;
			}

			const int lhs_u = quantize(dot(candidate_midpoint(lhs) - sort_origin, tangent_u));
			const int rhs_u = quantize(dot(candidate_midpoint(rhs) - sort_origin, tangent_u));
			if (lhs_u != rhs_u) {
				return lhs_u < rhs_u;
			}

			const int lhs_v = quantize(dot(candidate_midpoint(lhs) - sort_origin, tangent_v));
			const int rhs_v = quantize(dot(candidate_midpoint(rhs) - sort_origin, tangent_v));
			if (lhs_v != rhs_v) {
				return lhs_v < rhs_v;
			}

			return dot(candidate_midpoint(lhs) - sort_origin, normal) < dot(
				candidate_midpoint(rhs) - sort_origin,
				normal
			);
		}
	);

	std::vector<manifold_candidate> unique_candidates;
	unique_candidates.reserve(candidates.size());
	for (const auto& candidate : candidates) {
		if (!unique_candidates.empty() && unique_candidates.back().feature == candidate.feature) {
			continue;
		}
		unique_candidates.push_back(candidate);
	}

	for (const auto& [position_on_a, position_on_b, feature] : unique_candidates) {
		if (manifold.point_count >= 4) {
			break;
		}

		manifold.add_point(
			contact_point{
				.position_on_a = position_on_a,
				.position_on_b = position_on_b,
				.normal = normal,
				.separation = meters(0.f),
				.feature = feature,
			}
		);
	}

	if (manifold.point_count == 0) {
		const auto mk = minkowski_difference(bb1, bb2, normal);
		const auto cp = mk.support_b + (mk.support_a - mk.support_b) * 0.5f;

		manifold.add_point(
			contact_point{
				.position_on_a = mk.support_a,
				.position_on_b = mk.support_b,
				.normal = normal,
				.separation = meters(0.f),
				.feature = derive_fallback_feature(cp),
			}
		);
	}

	return manifold;
}

auto gse::narrow_phase_collision::capsule_endpoints(const bounding_box& bb, const length half_height) -> std::pair<vec3<position>, vec3<position>> {
	const auto axis = mat3_cast(bb.obb().orientation) * vec3f(0.f, 1.f, 0.f);
	return { bb.center() + axis * half_height, bb.center() - axis * half_height };
}

auto gse::narrow_phase_collision::closest_point_on_segment(const vec3<position>& a, const vec3<position>& b, const vec3<position>& p) -> vec3<position> {
	const auto ab = b - a;
	if (magnitude(ab) < meters(1e-8f)) {
		return a;
	}
	const auto ap = p - a;

	const auto numer = dot(ap, ab);
	const auto denom = dot(ab, ab);

	const float t = std::clamp<float>(numer / denom, 0.f, 1.f);
	return a + ab * t;
}

auto gse::narrow_phase_collision::segment_segment_closest_params(const vec3<position>& p1, const vec3<position>& q1, const vec3<position>& p2, const vec3<position>& q2) -> std::pair<float, float> {
	const auto d1 = q1 - p1;
	const auto d2 = q2 - p2;
	const auto r = p1 - p2;

	const auto a = dot(d1, d1);
	const auto e = dot(d2, d2);
	const auto f = dot(d2, r);

	constexpr auto eps = meters(1e-4f) * meters(1e-4f);

	if (a <= eps && e <= eps) {
		return { 0.f, 0.f };
	}

	float s;
	float t;
	if (a <= eps) {
		s = 0.f;
		t = std::clamp<float>(f / e, 0.f, 1.f);
	}
	else {
		const auto c = dot(d1, r);
		if (e <= eps) {
			t = 0.f;
			s = std::clamp<float>(-c / a, 0.f, 1.f);
		}
		else {
			const auto b_val = dot(d1, d2);
			const auto denom = a * e - b_val * b_val;
			if (denom > eps * eps) {
				s = std::clamp<float>((b_val * f - c * e) / denom, 0.f, 1.f);
			}
			else {
				s = 0.f;
			}
			t = (b_val * s + f) / e;
			if (t < 0.f) {
				t = 0.f;
				s = std::clamp<float>(-c / a, 0.f, 1.f);
			}
			else if (t > 1.f) {
				t = 1.f;
				s = std::clamp<float>((b_val - c) / a, 0.f, 1.f);
			}
		}
	}

	return { s, t };
}

auto gse::narrow_phase_collision::query_obb(const bounding_box& bb, const vec3<position>& point) -> obb_query_result {
	const auto o = bb.obb();
	const auto he = bb.half_extents();
	const auto diff = point - o.center;

	std::array<displacement, 3> local;
	bool inside = true;
	for (int i = 0; i < 3; ++i) {
		local[i] = dot(o.axes[i], diff);
		if (abs(local[i]) > he[i]) {
			inside = false;
		}
	}

	if (!inside) {
		auto cp = o.center;
		for (int i = 0; i < 3; ++i) {
			cp += o.axes[i] * std::clamp(local[i], -he[i], he[i]);
		}
		const auto to_point = point - cp;
		const auto dist = magnitude(to_point);
		const vec3f normal = (dist > meters(1e-6f)) ? normalize(to_point) : o.axes[0];
		return { cp, normal, dist };
	}

	int min_axis = 0;
	auto min_depth = he[0] - abs(local[0]);
	for (int i = 1; i < 3; ++i) {
		if (auto depth = he[i] - abs(local[i]); depth < min_depth) {
			min_depth = depth;
			min_axis = i;
		}
	}

	const float sign = local[min_axis] >= displacement{} ? 1.f : -1.f;
	auto cp = o.center;
	for (int i = 0; i < 3; ++i) {
		const auto offset = (i == min_axis) ? he[i] * sign : local[i];
		cp += o.axes[i] * offset;
	}
	return { cp, o.axes[min_axis] * sign, -min_depth };
}

auto gse::narrow_phase_collision::segment_obb_query(const bounding_box& bb, const vec3<position>& seg_start, const vec3<position>& seg_end) -> std::pair<vec3<position>, obb_query_result> {
	auto seg_pt = closest_point_on_segment(seg_start, seg_end, bb.center());
	auto best = query_obb(bb, seg_pt);
	auto best_pt = seg_pt;

	for (int iter = 0; iter < 3; ++iter) {
		seg_pt = closest_point_on_segment(seg_start, seg_end, best.closest);
		if (auto result = query_obb(bb, seg_pt); result.signed_distance < best.signed_distance) {
			best = result;
			best_pt = seg_pt;
		}
	}

	for (const auto& pt : { seg_start, seg_end }) {
		if (auto result = query_obb(bb, pt); result.signed_distance < best.signed_distance) {
			best = result;
			best_pt = pt;
		}
	}

	return { best_pt, best };
}

auto gse::narrow_phase_collision::segment_obb_first_hit(const bounding_box& bb, const vec3<position>& seg_start, const vec3<position>& seg_end) -> std::optional<segment_obb_hit> {
	const auto o = bb.obb();
	const auto he = bb.half_extents();

	const auto seg_vec = seg_end - seg_start;
	const auto seg_length = magnitude(seg_vec);
	if (seg_length < meters(1e-6f)) {
		return std::nullopt;
	}

	const vec3f dir = normalize(seg_vec);
	const auto origin_diff = seg_start - o.center;

	auto t_enter = meters(0.f);
	auto t_exit = seg_length;
	int hit_axis = -1;
	float hit_sign = 1.0f;

	for (int i = 0; i < 3; ++i) {
		const float dir_d = dot(dir, o.axes[i]);
		const auto origin_d = dot(o.axes[i], origin_diff);
		const auto half = he[i];

		if (std::abs(dir_d) < 1e-6f) {
			if (abs(origin_d) > half) {
				return std::nullopt;
			}
			continue;
		}

		const auto t1 = (-half - origin_d) / dir_d;
		const auto t2 = (half - origin_d) / dir_d;
		const auto t_near = std::min(t1, t2);
		const auto t_far = std::max(t1, t2);

		if (t_near > t_enter) {
			t_enter = t_near;
			hit_axis = i;
			hit_sign = dir_d > 0.f ? -1.0f : 1.0f;
		}
		if (t_far < t_exit) {
			t_exit = t_far;
		}

		if (t_enter > t_exit) {
			return std::nullopt;
		}
	}

	if (t_enter > seg_length || hit_axis < 0) {
		return std::nullopt;
	}
	return segment_obb_hit{ .distance = t_enter, .normal = o.axes[hit_axis] * hit_sign };
}

auto gse::narrow_phase_collision::classify_box_face(const bounding_box& bb, const vec3f& direction) -> std::uint8_t {
	const auto normals = bb.face_normals();
	std::uint8_t best = 0;
	float best_dot = -std::numeric_limits<float>::max();
	for (std::uint8_t i = 0; i < 6; ++i) {
		if (const float d = dot(normals[i], direction); d > best_dot) {
			best_dot = d;
			best = i;
		}
	}
	return best;
}

auto gse::narrow_phase_collision::classify_capsule_feature(const float t) -> std::pair<feature_type, std::uint8_t> {
	constexpr float cap_threshold = 0.01f;
	if (t < cap_threshold) {
		return { feature_type::vertex, capsule_cap_a_index };
	}
	if (t > 1.f - cap_threshold) {
		return { feature_type::vertex, capsule_cap_b_index };
	}
	return { feature_type::edge, capsule_barrel_index };
}

auto gse::narrow_phase_collision::sphere_sphere_speculative(const vec3<position>& ca, const length ra, const vec3<position>& cb, const length rb, const length margin) -> std::optional<sat_result> {
	const auto diff = cb - ca;
	const auto dist = magnitude(diff);
	const separation separation = ra + rb - dist;

	if (separation < -margin) {
		return std::nullopt;
	}

	const vec3f normal = (dist > meters(1e-6f)) ? normalize(diff) : vec3f(0.f, 1.f, 0.f);

	return sat_result{
		.normal = normal,
		.separation = separation,
		.is_speculative = separation < length{},
	};
}

auto gse::narrow_phase_collision::box_sphere_speculative(const bounding_box& bb, const vec3<position>& center, const length radius, const length margin) -> std::optional<sat_result> {
	const auto [_, normal, signed_dist] = query_obb(bb, center);
	const separation separation = radius - signed_dist;

	if (separation < -margin) {
		return std::nullopt;
	}

	return sat_result{
		.normal = normal,
		.separation = separation,
		.is_speculative = separation < length{},
	};
}

auto gse::narrow_phase_collision::capsule_capsule_speculative(const bounding_box& bb_a, const length ha, const length ra, const bounding_box& bb_b, const length hb, const length rb, const length margin) -> std::optional<sat_result> {
	const auto [a0, a1] = capsule_endpoints(bb_a, ha);
	const auto [b0, b1] = capsule_endpoints(bb_b, hb);

	auto [s, t] = segment_segment_closest_params(a0, a1, b0, b1);
	const auto closest_a = a0 + (a1 - a0) * s;
	const auto closest_b = b0 + (b1 - b0) * t;

	const auto diff = closest_b - closest_a;
	const auto dist = magnitude(diff);
	const separation separation = ra + rb - dist;

	if (separation < -margin) {
		return std::nullopt;
	}

	const vec3f normal = (dist > meters(1e-6f)) ? normalize(diff) : vec3f(0.f, 1.f, 0.f);

	return sat_result{
		.normal = normal,
		.separation = separation,
		.is_speculative = separation < length{},
	};
}

auto gse::narrow_phase_collision::box_capsule_speculative(const bounding_box& bb, const bounding_box& cap_bb, const length half_h, const length radius, const length margin) -> std::optional<sat_result> {
	const auto [seg_start, seg_end] = capsule_endpoints(cap_bb, half_h);
	const auto [_, obb_result] = segment_obb_query(bb, seg_start, seg_end);

	const separation separation = radius - obb_result.signed_distance;

	if (separation < -margin) {
		return std::nullopt;
	}

	return sat_result{
		.normal = obb_result.normal,
		.separation = separation,
		.is_speculative = separation < length{},
	};
}

auto gse::narrow_phase_collision::sphere_capsule_speculative(const vec3<position>& sph_center, const length sph_r, const bounding_box& cap_bb, const length cap_h, const length cap_r, const length margin) -> std::optional<sat_result> {
	const auto [seg_start, seg_end] = capsule_endpoints(cap_bb, cap_h);
	const auto closest_on_seg = closest_point_on_segment(seg_start, seg_end, sph_center);

	const auto diff = closest_on_seg - sph_center;
	const auto dist = magnitude(diff);
	const separation separation = sph_r + cap_r - dist;

	if (separation < -margin) {
		return std::nullopt;
	}

	const vec3f normal = (dist > meters(1e-6f)) ? normalize(diff) : vec3f(0.f, 1.f, 0.f);

	return sat_result{
		.normal = normal,
		.separation = separation,
		.is_speculative = separation < length{},
	};
}

auto gse::narrow_phase_collision::sphere_sphere_manifold(const vec3<position>& ca, const length ra, const vec3<position>& cb, const length rb, const vec3f& normal, const separation separation) -> contact_manifold {
	contact_manifold manifold;
	auto [tu, tv] = compute_tangent_basis(normal);
	manifold.tangent_u = tu;
	manifold.tangent_v = tv;

	manifold.add_point(
		contact_point{
			.position_on_a = ca + normal * ra,
			.position_on_b = cb - normal * rb,
			.normal = normal,
			.separation = meters(0.f),
			.feature = feature_id{
				.type_a = feature_type::face,
				.type_b = feature_type::face,
				.index_a = sphere_surface_index,
				.index_b = sphere_surface_index,
			},
		}
	);

	return manifold;
}

auto gse::narrow_phase_collision::box_sphere_manifold(const bounding_box& bb, const vec3<position>& center, const length radius, const vec3f& normal, const separation separation) -> contact_manifold {
	contact_manifold manifold;
	auto [tu, tv] = compute_tangent_basis(normal);
	manifold.tangent_u = tu;
	manifold.tangent_v = tv;

	const auto [closest, _, _] = query_obb(bb, center);
	const auto box_face = classify_box_face(bb, normal);

	if (const auto face_normals = bb.face_normals(); dot(normal, face_normals[box_face]) > 0.9f) {
		const length ring_radius = radius * 0.3f;
		constexpr int ring_count = 4;

		for (int i = 0; i < ring_count; ++i) {
			const float angle = static_cast<float>(i) * (2.f * std::numbers::pi_v<float> / ring_count);
			const auto offset = tu * (ring_radius * libm::cos(angle)) + tv * (ring_radius * libm::sin(angle));

			const auto box_point = closest + offset;
			const auto sphere_point = center + normalize(box_point - center) * radius;

			manifold.add_point(
				contact_point{
					.position_on_a = box_point,
					.position_on_b = sphere_point,
					.normal = normal,
					.separation = meters(0.f),
					.feature = feature_id{
						.type_a = feature_type::face,
						.type_b = feature_type::face,
						.index_a = box_face,
						.index_b = sphere_surface_index,
						.side_b0 = static_cast<std::uint8_t>(i),
					},
				}
			);
		}
	}
	else {
		manifold.add_point(
			contact_point{
				.position_on_a = closest,
				.position_on_b = center - normal * radius,
				.normal = normal,
				.separation = meters(0.f),
				.feature = feature_id{
					.type_a = feature_type::face,
					.type_b = feature_type::face,
					.index_a = box_face,
					.index_b = sphere_surface_index,
				},
			}
		);
	}

	return manifold;
}

auto gse::narrow_phase_collision::capsule_capsule_manifold(const bounding_box& bb_a, const length ha, const length ra, const bounding_box& bb_b, const length hb, const length rb, const vec3f& normal, const separation separation) -> contact_manifold {
	contact_manifold manifold;
	auto [tu, tv] = compute_tangent_basis(normal);
	manifold.tangent_u = tu;
	manifold.tangent_v = tv;

	const auto [a0, a1] = capsule_endpoints(bb_a, ha);
	const auto [b0, b1] = capsule_endpoints(bb_b, hb);

	auto [s, t] = segment_segment_closest_params(a0, a1, b0, b1);
	const auto closest_a = a0 + (a1 - a0) * s;
	const auto closest_b = b0 + (b1 - b0) * t;

	auto [type_a, index_a] = classify_capsule_feature(s);
	auto [type_b, index_b] = classify_capsule_feature(t);

	manifold.add_point(
		contact_point{
			.position_on_a = closest_a + normal * ra,
			.position_on_b = closest_b - normal * rb,
			.normal = normal,
			.separation = meters(0.f),
			.feature = feature_id{
				.type_a = type_a,
				.type_b = type_b,
				.index_a = index_a,
				.index_b = index_b,
			},
		}
	);

	return manifold;
}

auto gse::narrow_phase_collision::box_capsule_manifold(const bounding_box& bb, const bounding_box& cap_bb, const length cap_h, const length cap_r, const vec3f& normal, const separation separation) -> contact_manifold {
	contact_manifold manifold;
	auto [tu, tv] = compute_tangent_basis(normal);
	manifold.tangent_u = tu;
	manifold.tangent_v = tv;

	const auto [seg_start, seg_end] = capsule_endpoints(cap_bb, cap_h);
	const auto [seg_pt, obb_result] = segment_obb_query(bb, seg_start, seg_end);

	float t_param = 0.5f;
	if (const auto seg_diff = seg_end - seg_start; magnitude(seg_diff) > meters(1e-6f)) {
		const auto p = seg_pt - seg_start;
		t_param = std::clamp<float>(dot(p, seg_diff) / dot(seg_diff, seg_diff), 0.f, 1.f);
	}

	auto [cap_type, cap_index] = classify_capsule_feature(t_param);

	manifold.add_point(
		contact_point{
			.position_on_a = obb_result.closest,
			.position_on_b = seg_pt - normal * cap_r,
			.normal = normal,
			.separation = meters(0.f),
			.feature = feature_id{
				.type_a = feature_type::face,
				.type_b = cap_type,
				.index_a = classify_box_face(bb, normal),
				.index_b = cap_index,
			},
		}
	);

	return manifold;
}

auto gse::narrow_phase_collision::sphere_capsule_manifold(const vec3<position>& sph_center, const length sph_r, const bounding_box& cap_bb, const length cap_h, const length cap_r, const vec3f& normal, const separation separation) -> contact_manifold {
	contact_manifold manifold;
	auto [tu, tv] = compute_tangent_basis(normal);
	manifold.tangent_u = tu;
	manifold.tangent_v = tv;

	const auto [seg_start, seg_end] = capsule_endpoints(cap_bb, cap_h);
	const auto closest_on_seg = closest_point_on_segment(seg_start, seg_end, sph_center);

	float t_param = 0.5f;
	if (const auto seg_diff = seg_end - seg_start; magnitude(seg_diff) > meters(1e-6f)) {
		const auto p = closest_on_seg - seg_start;
		t_param = std::clamp<float>(dot(p, seg_diff) / dot(seg_diff, seg_diff), 0.f, 1.f);
	}

	auto [cap_type, cap_index] = classify_capsule_feature(t_param);

	manifold.add_point(
		contact_point{
			.position_on_a = sph_center + normal * sph_r,
			.position_on_b = closest_on_seg - normal * cap_r,
			.normal = normal,
			.separation = meters(0.f),
			.feature = feature_id{
				.type_a = feature_type::face,
				.type_b = cap_type,
				.index_a = sphere_surface_index,
				.index_b = cap_index,
			},
		}
	);

	return manifold;
}

auto gse::narrow_phase_collision::pose_of(const shape_data& s) -> physics::hull_pose {
	return {
		.center = s.tc->position,
		.orientation = s.tc->orientation,
		.body_index = s.body_index,
	};
}

auto gse::narrow_phase_collision::hull_sat_to_result(const physics::hull_sat& sat) -> std::optional<sat_result> {
	if (!sat.hit) {
		return std::nullopt;
	}
	return sat_result{
		.normal = sat.normal,
		.separation = sat.separation,
		.is_speculative = sat.is_speculative,
	};
}

auto gse::narrow_phase_collision::box_hull_speculative(const shape_data& box, const physics::box_shape& box_shape, const shape_data& hull, const length margin) -> std::optional<sat_result> {
	if (hull.hull == nullptr || !hull.hull->valid()) {
		return std::nullopt;
	}
	const auto box_poly = physics::make_box_polytope(box_shape.size * 0.5f);
	return hull_sat_to_result(
		physics::polytope_sat(
			box_poly.view(),
			pose_of(box),
			physics::hull_polytope(*hull.hull),
			pose_of(hull),
			margin
		)
	);
}

auto gse::narrow_phase_collision::sphere_hull_speculative(const vec3<position>& center, const length radius, const shape_data& hull, const length margin) -> std::optional<sat_result> {
	if (hull.hull == nullptr || !hull.hull->valid()) {
		return std::nullopt;
	}
	const auto query = physics::query_polytope(
		physics::hull_polytope(*hull.hull),
		pose_of(hull),
		center
	);
	const separation separation = radius - query.signed_distance;
	if (separation < -margin) {
		return std::nullopt;
	}
	return sat_result{
		.normal = -query.normal,
		.separation = separation,
		.is_speculative = separation < length{},
	};
}

auto gse::narrow_phase_collision::capsule_hull_speculative(const bounding_box& cap_bb, const length half_height, const length radius, const shape_data& hull, const length margin) -> std::optional<sat_result> {
	if (hull.hull == nullptr || !hull.hull->valid()) {
		return std::nullopt;
	}
	const auto [seg_start, seg_end] = capsule_endpoints(cap_bb, half_height);
	vec3<position> best_point;
	const auto query = physics::segment_polytope_query(
		physics::hull_polytope(*hull.hull),
		pose_of(hull),
		seg_start,
		seg_end,
		best_point
	);
	const separation separation = radius - query.signed_distance;
	if (separation < -margin) {
		return std::nullopt;
	}
	return sat_result{
		.normal = -query.normal,
		.separation = separation,
		.is_speculative = separation < length{},
	};
}

auto gse::narrow_phase_collision::hull_hull_speculative(const shape_data& a, const shape_data& b, const length margin) -> std::optional<sat_result> {
	if (a.hull == nullptr || b.hull == nullptr || !a.hull->valid() || !b.hull->valid()) {
		return std::nullopt;
	}
	return hull_sat_to_result(
		physics::polytope_sat(
			physics::hull_polytope(*a.hull),
			pose_of(a),
			physics::hull_polytope(*b.hull),
			pose_of(b),
			margin
		)
	);
}

auto gse::narrow_phase_collision::box_hull_manifold(const shape_data& box, const physics::box_shape& box_shape, const shape_data& hull, const vec3f& normal) -> contact_manifold {
	if (hull.hull == nullptr || !hull.hull->valid()) {
		return {};
	}
	const auto box_poly = physics::make_box_polytope(box_shape.size * 0.5f);
	return physics::polytope_manifold(
		box_poly.view(),
		pose_of(box),
		physics::hull_polytope(*hull.hull),
		pose_of(hull),
		normal
	);
}

auto gse::narrow_phase_collision::sphere_hull_manifold(const vec3<position>& center, const length radius, const shape_data& hull, const vec3f& normal) -> contact_manifold {
	contact_manifold manifold;
	if (hull.hull == nullptr || !hull.hull->valid()) {
		return manifold;
	}
	auto [tu, tv] = compute_tangent_basis(normal);
	manifold.tangent_u = tu;
	manifold.tangent_v = tv;

	const auto query = physics::query_polytope(
		physics::hull_polytope(*hull.hull),
		pose_of(hull),
		center
	);

	manifold.add_point(
		contact_point{
			.position_on_a = center + normal * radius,
			.position_on_b = query.closest,
			.normal = normal,
			.separation = meters(0.f),
			.feature = feature_id{
				.type_a = feature_type::face,
				.type_b = feature_type::face,
				.index_a = sphere_surface_index,
				.index_b = query.face_index,
			},
		}
	);
	return manifold;
}

auto gse::narrow_phase_collision::capsule_hull_manifold(const bounding_box& cap_bb, const length half_height, const length radius, const shape_data& hull, const vec3f& normal) -> contact_manifold {
	contact_manifold manifold;
	if (hull.hull == nullptr || !hull.hull->valid()) {
		return manifold;
	}
	auto [tu, tv] = compute_tangent_basis(normal);
	manifold.tangent_u = tu;
	manifold.tangent_v = tv;

	const auto [seg_start, seg_end] = capsule_endpoints(cap_bb, half_height);
	vec3<position> best_point;
	const auto query = physics::segment_polytope_query(
		physics::hull_polytope(*hull.hull),
		pose_of(hull),
		seg_start,
		seg_end,
		best_point
	);

	float t_param = 0.5f;
	if (const auto seg_diff = seg_end - seg_start; magnitude(seg_diff) > meters(1e-6f)) {
		t_param = std::clamp<float>(
			dot(best_point - seg_start, seg_diff) / dot(seg_diff, seg_diff),
			0.f,
			1.f
		);
	}

	auto [cap_type, cap_index] = classify_capsule_feature(t_param);

	manifold.add_point(
		contact_point{
			.position_on_a = best_point + normal * radius,
			.position_on_b = query.closest,
			.normal = normal,
			.separation = meters(0.f),
			.feature = feature_id{
				.type_a = cap_type,
				.type_b = feature_type::face,
				.index_a = cap_index,
				.index_b = query.face_index,
			},
		}
	);
	return manifold;
}

auto gse::narrow_phase_collision::hull_hull_manifold(const shape_data& a, const shape_data& b, const vec3f& normal) -> contact_manifold {
	if (a.hull == nullptr || b.hull == nullptr || !a.hull->valid() || !b.hull->valid()) {
		return {};
	}
	return physics::polytope_manifold(
		physics::hull_polytope(*a.hull),
		pose_of(a),
		physics::hull_polytope(*b.hull),
		pose_of(b),
		normal
	);
}

auto gse::narrow_phase_collision::speculative_test(const shape_data& a, const shape_data& b, const length margin) -> std::optional<sat_result> {
	const bool swap = a.shape->index() > b.shape->index();
	const auto& lo = swap ? b : a;
	const auto& hi = swap ? a : b;

	std::optional<sat_result> result;

	match(*lo.shape)
		.if_is(
			[&](const physics::box_shape& lo_box) {
				const bounding_box lo_bb(*lo.tc, lo_box);
				match(*hi.shape)
					.if_is(
						[&](const physics::box_shape& hi_box) {
							const bounding_box hi_bb(*hi.tc, hi_box);
							result = sat_speculative(lo_bb, hi_bb, margin);
						}
					)
					.else_if_is(
						[&](const physics::sphere_shape& hi_sph) {
							result = box_sphere_speculative(
								lo_bb,
								hi.tc->position,
								hi_sph.radius,
								margin
							);
						}
					)
					.else_if_is(
						[&](const physics::capsule_shape& hi_cap) {
							const bounding_box hi_bb(*hi.tc);
							result = box_capsule_speculative(
								lo_bb,
								hi_bb,
								hi_cap.half_height,
								hi_cap.radius,
								margin
							);
						}
					)
					.else_if_is(
						[&](const physics::hull_shape&) {
							result = box_hull_speculative(lo, lo_box, hi, margin);
						}
					);
			}
		)
		.else_if_is(
			[&](const physics::sphere_shape& lo_sph) {
				match(*hi.shape)
					.if_is(
						[&](const physics::sphere_shape& hi_sph) {
							result = sphere_sphere_speculative(
								lo.tc->position,
								lo_sph.radius,
								hi.tc->position,
								hi_sph.radius,
								margin
							);
						}
					)
					.else_if_is(
						[&](const physics::capsule_shape& hi_cap) {
							const bounding_box hi_bb(*hi.tc);
							result = sphere_capsule_speculative(
								lo.tc->position,
								lo_sph.radius,
								hi_bb,
								hi_cap.half_height,
								hi_cap.radius,
								margin
							);
						}
					)
					.else_if_is(
						[&](const physics::hull_shape&) {
							result = sphere_hull_speculative(
								lo.tc->position,
								lo_sph.radius,
								hi,
								margin
							);
						}
					);
			}
		)
		.else_if_is(
			[&](const physics::capsule_shape& lo_cap) {
				const bounding_box lo_bb(*lo.tc);
				match(*hi.shape)
					.if_is(
						[&](const physics::capsule_shape& hi_cap) {
							const bounding_box hi_bb(*hi.tc);
							result = capsule_capsule_speculative(
								lo_bb,
								lo_cap.half_height,
								lo_cap.radius,
								hi_bb,
								hi_cap.half_height,
								hi_cap.radius,
								margin
							);
						}
					)
					.else_if_is(
						[&](const physics::hull_shape&) {
							result = capsule_hull_speculative(
								lo_bb,
								lo_cap.half_height,
								lo_cap.radius,
								hi,
								margin
							);
						}
					);
			}
		)
		.else_if_is(
			[&](const physics::hull_shape&) {
				match(*hi.shape).if_is(
					[&](const physics::hull_shape&) {
						result = hull_hull_speculative(lo, hi, margin);
					}
				);
			}
		);

	if (swap && result) {
		result->normal = -result->normal;
	}

	return result;
}

auto gse::narrow_phase_collision::generate_shape_manifold(const shape_data& a, const shape_data& b, const vec3f& normal, const separation separation) -> contact_manifold {
	const bool swap = a.shape->index() > b.shape->index();
	const auto& lo = swap ? b : a;
	const auto& hi = swap ? a : b;
	const auto n = swap ? -normal : normal;
	const bool prefer_reference_lo = lo.body_index < hi.body_index;

	contact_manifold manifold;

	match(*lo.shape)
		.if_is(
			[&](const physics::box_shape& lo_box) {
				const bounding_box lo_bb(*lo.tc, lo_box);
				match(*hi.shape)
					.if_is(
						[&](const physics::box_shape& hi_box) {
							const bounding_box hi_bb(*hi.tc, hi_box);
							manifold = generate_manifold(
								lo_bb,
								hi_bb,
								n,
								separation,
								prefer_reference_lo
							);
						}
					)
					.else_if_is(
						[&](const physics::sphere_shape& hi_sph) {
							manifold = box_sphere_manifold(
								lo_bb,
								hi.tc->position,
								hi_sph.radius,
								n,
								separation
							);
						}
					)
					.else_if_is(
						[&](const physics::capsule_shape& hi_cap) {
							const bounding_box hi_bb(*hi.tc);
							manifold = box_capsule_manifold(
								lo_bb,
								hi_bb,
								hi_cap.half_height,
								hi_cap.radius,
								n,
								separation
							);
						}
					)
					.else_if_is(
						[&](const physics::hull_shape&) {
							manifold = box_hull_manifold(lo, lo_box, hi, n);
						}
					);
			}
		)
		.else_if_is(
			[&](const physics::sphere_shape& lo_sph) {
				match(*hi.shape)
					.if_is(
						[&](const physics::sphere_shape& hi_sph) {
							manifold = sphere_sphere_manifold(
								lo.tc->position,
								lo_sph.radius,
								hi.tc->position,
								hi_sph.radius,
								n,
								separation
							);
						}
					)
					.else_if_is(
						[&](const physics::capsule_shape& hi_cap) {
							const bounding_box hi_bb(*hi.tc);
							manifold = sphere_capsule_manifold(
								lo.tc->position,
								lo_sph.radius,
								hi_bb,
								hi_cap.half_height,
								hi_cap.radius,
								n,
								separation
							);
						}
					)
					.else_if_is(
						[&](const physics::hull_shape&) {
							manifold = sphere_hull_manifold(lo.tc->position, lo_sph.radius, hi, n);
						}
					);
			}
		)
		.else_if_is(
			[&](const physics::capsule_shape& lo_cap) {
				const bounding_box lo_bb(*lo.tc);
				match(*hi.shape)
					.if_is(
						[&](const physics::capsule_shape& hi_cap) {
							const bounding_box hi_bb(*hi.tc);
							manifold = capsule_capsule_manifold(
								lo_bb,
								lo_cap.half_height,
								lo_cap.radius,
								hi_bb,
								hi_cap.half_height,
								hi_cap.radius,
								n,
								separation
							);
						}
					)
					.else_if_is(
						[&](const physics::hull_shape&) {
							manifold = capsule_hull_manifold(
								lo_bb,
								lo_cap.half_height,
								lo_cap.radius,
								hi,
								n
							);
						}
					);
			}
		)
		.else_if_is(
			[&](const physics::hull_shape&) {
				match(*hi.shape).if_is(
					[&](const physics::hull_shape&) {
						manifold = hull_hull_manifold(lo, hi, n);
					}
				);
			}
		);

	if (swap) {
		for (std::uint32_t i = 0; i < manifold.point_count; ++i) {
			std::swap(manifold.points[i].position_on_a, manifold.points[i].position_on_b);
			manifold.points[i].normal = -manifold.points[i].normal;
			auto& [type_a, type_b, index_a, index_b, side_a0, side_a1, side_b0, side_b1] = manifold.points[i].feature;
			std::swap(type_a, type_b);
			std::swap(index_a, index_b);
			std::swap(side_a0, side_b0);
			std::swap(side_a1, side_b1);
		}
		auto [tu, tv] = compute_tangent_basis(normal);
		manifold.tangent_u = tu;
		manifold.tangent_v = tv;
	}

	return manifold;
}
