export module gse.fluid:exchange;

import gse.containers;
import gse.core;
import gse.gpu;
import gse.gpu_record;
import gse.math;
import std;

import :heightfield;
import :pbf;
import :sdf;
import :trace;

export namespace gse::fluid {
	struct exchange_scene {
		fluid_basin basin;
		basin_region region;
		std::uint32_t x = 0;
		std::uint32_t z = 0;
		std::int32_t quantum = 0;
		std::uint32_t layer = 0;
		length_t<double> spacing;
		region_border border = region_border::walled;
		std::uint32_t border_cells = 0;
		std::int32_t border_slack = 0;
		std::int32_t border_follow_slack = 0;
		std::uint32_t top_steps = 0;
		std::vector<id> liquids;
	};

	struct exchange_limits {
		std::uint32_t ring_ticks = 256;
		std::uint32_t quiet_ticks = 60;
		double border_radii = 2.0;
		double border_slack_radii = 1.0;
		std::int32_t border_window = 16;
		std::int32_t border_gap_limit = 1 << 29;
		double border_follow_slack_radii = 0.1;
		std::int32_t border_follow_ticks = 16;
		std::uint32_t top_steps = 256;
		double region_height_share = 0.9;
	};

	constexpr exchange_limits exchange = {};

	struct exchange_speeds {
		velocity_t<double> activate;
		velocity_t<double> quiet;
		velocity_t<double> quiet_mean;
	};

	auto exchange_speeds_of(
		length_t<double> spacing
	) -> exchange_speeds;

	auto opens_region(
		const vec3<velocity>& body_velocity,
		length_t<double> spacing
	) -> bool;

	auto particles_across_cell(
		length_t<double> cell,
		length_t<double> spacing
	) -> std::optional<std::uint32_t>;

	auto particle_quantum(
		const fluid_basin& basin,
		length_t<double> spacing
	) -> std::int32_t;

	auto region_of(
		const fluid_basin& basin,
		const fluid_tank& tank
	) -> basin_region;

	auto exchange_scene_of(
		const heightfield_scene& basin,
		const fluid_tank& tank
	) -> exchange_scene;

	struct exchange_step_stage {};

	class exchange_solver {
	public:
		auto seed(
			shared_view<gpu::context::data> gpu_s,
			const exchange_scene& scene
		) -> void;

		auto seeded() const -> bool;

		auto begin(
			gpu::recording_context& rec
		) -> void;

		auto record_tick(
			gpu::recording_context& rec,
			std::uint64_t tick,
			const heightfield_exchange_view& basin,
			const pbf_exchange_view& particles,
			std::uint32_t poisoned
		) -> void;

		auto finish(
			gpu::recording_context& rec
		) -> void;

		auto collect(
			std::vector<exchange_row>& rows,
			std::vector<border_row>& borders
		) -> void;

	private:
		struct programs {
			gpu::shader_program state;
			gpu::shader_program absorb;
			gpu::shader_program absorb_store;
			gpu::shader_program poison;
			gpu::shader_program plan;
			gpu::shader_program emit;
			gpu::shader_program border_count;
			gpu::shader_program border;
			gpu::shader_program condense;
			gpu::shader_program probe;
			gpu::shader_program spill_mark;
			gpu::shader_program spill;
		};

		struct step_marks {
			id state;
			id spill;
			id border;
			id condense;
			id absorb;
			id plan;
			id emit;
			id probe;
			id finish;
		};

		struct live {
			programs shaders;
			step_marks marks;
			gpu::buffer offsets;
			gpu::buffer tally;
			gpu::buffer stats;
			gpu::buffer border;
			gpu::buffer border_gap;
			gpu::buffer border_follow;
			gpu::buffer spill_bits;
			gpu::buffer absorb_counts;
			gpu::readback_channel readback;
			exchange_scene scene;
			bool cleared = false;
			std::uint64_t generation = 0;
		};

		std::optional<live> m_live;
		std::uint64_t m_collected_tick = 0;
	};
}
