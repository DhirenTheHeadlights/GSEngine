export module gse.physics:skeleton;

import gse.math;
import gse.meta;
import std;

import :bounding_box;
import :convex_hull;
import :joint_spec;
import :motion_component;
import :muscle_component;

export namespace gse::physics {
	constexpr std::uint16_t no_bone = std::numeric_limits<std::uint16_t>::max();

	struct bone {
		std::string name;
		std::uint16_t parent_index = no_bone;
		vec3<displacement> local_offset;
		quat local_rotation = quat(1.f, 0.f, 0.f, 0.f);
		bone_shape shape;
		mass mass = kilograms(1.f);
		std::optional<mass_distribution> distribution;
		std::uint32_t collision_layers = 0;
		std::uint32_t collision_mask = 0;
	};

	struct skeletal_joint {
		std::uint16_t bone_a = no_bone;
		std::uint16_t bone_b = no_bone;
		joint_config config;
	};

	struct muscle_joint_frame {
		std::uint16_t joint = 0;
		std::uint32_t frame = 0;
	};

	struct muscle_point {
		std::uint16_t bone = no_bone;
		vec3<displacement> local_point;
		std::optional<muscle_joint_frame> joint_frame;
	};

	struct muscle_bone_wrap {
		std::uint16_t bone = no_bone;
		muscle_wrap_cylinder cylinder;
	};

	struct muscle {
		std::vector<muscle_point> path;
		std::vector<muscle_bone_wrap> wraps;
		muscle_properties properties;
	};

	struct skeleton {
		std::string name;
		std::vector<bone> bones;
		std::vector<skeletal_joint> joints;
		std::vector<muscle> muscles;
		std::vector<std::pair<std::uint16_t, std::uint16_t>> collision_exclusions;
		bool grouped_self_collision = false;
	};

	auto bone_index_of(
		const skeleton& s,
		std::string_view name
	) -> std::uint16_t;

	auto volume_of(
		const bone_shape& shape,
		const convex_hull* hull
	) -> volume;

	auto mass_from_density(
		const bone_shape& shape,
		density d,
		const convex_hull* hull
	) -> mass;
}

auto gse::physics::bone_index_of(const skeleton& s, const std::string_view name) -> std::uint16_t {
	for (std::size_t i = 0; i < s.bones.size(); ++i) {
		if (s.bones[i].name == name) {
			return static_cast<std::uint16_t>(i);
		}
	}
	return no_bone;
}

auto gse::physics::volume_of(const bone_shape& shape, const convex_hull* hull) -> volume {
	volume result;
	match(shape)
		.if_is(
			[&](const box_shape& s) {
				result = s.size.x() * s.size.y() * s.size.z();
			}
		)
		.else_if_is(
			[&](const sphere_shape& s) {
				const float k = 4.f / 3.f * std::numbers::pi_v<float>;
				result = k * s.radius * s.radius * s.radius;
			}
		)
		.else_if_is(
			[&](const capsule_shape& s) {
				const float pi = std::numbers::pi_v<float>;
				const auto cylinder = 2.f * pi * s.radius * s.radius * s.half_height;
				const auto caps = 4.f / 3.f * pi * s.radius * s.radius * s.radius;
				result = cylinder + caps;
			}
		)
		.else_if_is(
			[&](const hull_shape&) {
				if (hull != nullptr && hull->valid()) {
					result = integrate_hull(*hull).total_volume;
				}
			}
		);
	return result;
}

auto gse::physics::mass_from_density(const bone_shape& shape, const density d, const convex_hull* hull) -> mass {
	return volume_of(shape, hull) * d;
}
