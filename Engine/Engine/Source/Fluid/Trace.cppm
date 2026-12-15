export module gse.fluid:trace;

import gse.core;
import gse.math;
import std;

export namespace gse::fluid {
	struct trace_sink_request {
		std::filesystem::path stem;
	};

	struct trace_span_request {
		std::uint64_t ticks = 0;
	};

	struct book_row {
		time_t<double> at;
		time_t<double> step;
		id liquid;
		std::size_t sources = 0;
		std::size_t drains = 0;
		velocity_t<double> rain;
		temperature_t<double> air_temperature;
		area_t<double> extent;
		volume_t<double> held;
		volume_t<double> emitted;
		volume_t<double> drained;
		volume_t<double> precipitated;
		volume_t<double> evaporated;
		volume_t<double> infiltrated;
		volume_t<double> refused;
		volume_t<double> overflowed;
	};

	struct particle_row {
		std::uint64_t tick = 0;
		time_t<double> at;
		id liquid;
		length_t<double> radius;
		std::uint32_t particles = 0;
		std::uint32_t interior = 0;
		double mean_density_ratio = 0.0;
		double max_density_ratio = 0.0;
		std::uint32_t escaped = 0;
		length_t<double> front;
		length_t<double> surface_top;
		length_t<double> surface_relief;
		length_t<double> wall_surface_relief;
		length_t<double> penetration;
		length_t<double> free_level;
		length_t<double> free_relief;
		std::uint32_t free_columns = 0;
		std::uint32_t foreign_close = 0;
		std::optional<length_t<double>> foreign_gap;
		length_t<double> foreign_band;
		length_t<double> body_penetration;
		length_t<double> body_penetration_floor;
		length_t<double> body_penetration_side;
		length_t<double> body_penetration_lid;
		length_t<double> body_penetration_clear;
		std::uint32_t leaving = 0;
		std::uint32_t wall_held = 0;
		std::uint32_t lid_held = 0;
	};

	struct body_row {
		std::uint64_t tick = 0;
		time_t<double> at;
		id owner;
		vec3<position> center;
		quat orientation;
		vec3<velocity> linear_velocity;
		vec3<angular_velocity> spin;
		vec3<impulse> linear_impulse;
		vec3<angular_impulse> angular_impulse;
	};

	using unit_discharge = quotient_t<area_t<double>, time_t<double>>;

	struct heightfield_row {
		std::uint64_t tick = 0;
		time_t<double> at;
		id liquid;
		std::int64_t volume_units = 0;
		std::int64_t inflow_units = 0;
		std::int64_t outflow_units = 0;
		volume_t<double> volume;
		volume_t<double> inflow;
		volume_t<double> outflow;
		double courant = 0.0;
		std::uint32_t negative = 0;
		std::uint32_t wet_cells = 0;
		std::uint32_t crossed = 0;
		std::uint32_t orphans = 0;
		std::int64_t precipitated_units = 0;
		std::int64_t snowfall_units = 0;
		std::int64_t evaporated_units = 0;
		std::int64_t infiltrated_units = 0;
		std::int64_t ice_units = 0;
		std::int64_t snow_units = 0;
		std::uint32_t open_cells = 0;
		std::int32_t forced_rain = 0;
		std::int32_t forced_snow = 0;
		std::int32_t forced_melt = 0;
		std::int32_t forced_evaporation = 0;
		std::int32_t forced_freeze = 0;
		std::int64_t refused_units = 0;
		std::int64_t overflowed_units = 0;
	};

	struct profile_row {
		std::uint64_t tick = 0;
		time_t<double> at;
		std::uint32_t index = 0;
		position_t<double> x;
		position_t<double> bed;
		length_t<double> depth;
		unit_discharge discharge;
	};

	struct exchange_row {
		std::uint64_t tick = 0;
		time_t<double> at;
		id liquid;
		std::int32_t quantum = 0;
		std::uint32_t particles = 0;
		std::uint32_t emitted = 0;
		std::uint32_t absorbed = 0;
		std::uint32_t foreign = 0;
		bool active = false;
		velocity_t<double> peak_speed;
		velocity_t<double> mean_speed;
		length_t<double> deposit_relief;
		length_t<double> deposit_clear_relief;
		length_t<double> deposit_level;
		std::uint32_t deposit_band_cells = 0;
		length_t<double> deposit_region_mean;
		length_t<double> deposit_band_mean;
		std::uint32_t spilled = 0;
		std::int64_t overflowed_units = 0;
		std::uint32_t nonfinite = 0;
	};

	struct border_row {
		std::uint64_t tick = 0;
		time_t<double> at;
		id liquid;
		std::uint32_t crossed_in = 0;
		std::uint32_t crossed_out = 0;
		std::uint32_t pairs = 0;
		std::uint32_t skipped = 0;
		length_t<double> inside;
		length_t<double> outside;
		length_t<double> worst_gap;
		length_t<double> rim_top;
		length_t<double> inner_top;
		std::uint32_t followed_in = 0;
		std::uint32_t followed_out = 0;
		length_t<double> region_gap;
		length_t<double> corner_top;
	};

	struct immersion_row {
		std::uint64_t tick = 0;
		time_t<double> at;
		id owner;
		id liquid;
		std::uint64_t sampled_tick = 0;
		length depth;
		position surface;
		position bottom;
		float submerged = 0.f;
		vec3<velocity> flow;
		vec3<position> center;
		vec3<velocity> body_velocity;
		vec3<force> buoyancy;
		force lead;
		vec3<force> drag;
		volume displaced;
		area_t<double> footprint;
		bool swimming = false;
		volume lifted;
		area_t<double> plan;
		bool footprint_inside = false;
	};

	struct precipitation_row {
		std::uint64_t frame = 0;
		velocity_t<double> rain;
		velocity_t<double> snow;
		std::uint32_t requested = 0;
		std::uint32_t drawn = 0;
		std::uint32_t splashes = 0;
		std::uint32_t sheltered = 0;
		vec2<velocity> drift;
		vec2<velocity> wind;
	};

	struct precipitation_probe_request {
		vec3<position> min;
		vec3<position> max;
	};

	struct neighbour_tally {
		std::uint64_t builds = 0;
		std::uint64_t overflowed = 0;
		std::uint32_t listed_peak = 0;
		length_t<double> drift_peak;

		auto operator+=(
			const neighbour_tally& other
		) -> neighbour_tally&;
	};

	struct step_row {
		std::uint64_t first_tick = 0;
		std::uint32_t ticks = 0;
		std::uint64_t update_allocations = 0;
		std::uint64_t frame_allocations = 0;
		std::uint64_t record_allocations = 0;
		std::uint64_t late_rows = 0;
		neighbour_tally neighbours;
	};

	enum class decision_kind : std::uint8_t {
		table,
		adopt,
		hand_back_settled,
		hand_back_unopened,
		hand_back_left,
		absorbed,
		solve,
		idle,
	};

	struct decision_row {
		std::uint64_t tick = 0;
		decision_kind kind = decision_kind::table;
		id owner;
		std::uint32_t slot = 0;
		std::uint32_t role = 0;
		bool adopt = false;
		std::uint64_t read_tick = 0;
		std::uint64_t newest_tick = 0;
	};

	struct trace_sink {
		std::filesystem::path stem;
		std::vector<decision_row> decisions;
		std::vector<book_row> books;
		std::vector<particle_row> particles;
		std::vector<body_row> bodies;
		std::vector<heightfield_row> heightfield;
		std::vector<profile_row> profiles;
		std::vector<exchange_row> exchange;
		std::vector<border_row> borders;
		std::vector<immersion_row> immersions;
		std::vector<precipitation_row> precipitation;
		std::vector<step_row> steps;
		std::optional<std::uint64_t> particle_span;
	};

	auto in_span(
		const trace_sink& sink,
		std::uint64_t tick
	) -> bool;

	template <typename Row>
	auto row_at(
		std::span<const Row> rows,
		std::uint64_t seen
	) -> const Row*;

	template <typename Row>
	auto keep_readable(
		std::vector<Row>& rows,
		std::uint64_t seen
	) -> void;

	struct written_trace {
		std::filesystem::path path;
		std::uint64_t hash = 0;
	};

	auto write_book_trace(
		const trace_sink& sink
	) -> std::expected<written_trace, std::string>;

	auto write_particle_trace(
		const trace_sink& sink
	) -> std::expected<written_trace, std::string>;

	auto write_body_trace(
		const trace_sink& sink
	) -> std::expected<written_trace, std::string>;

	auto write_heightfield_trace(
		const trace_sink& sink
	) -> std::expected<written_trace, std::string>;

	auto write_profile_trace(
		const trace_sink& sink
	) -> std::expected<written_trace, std::string>;

	auto write_exchange_trace(
		const trace_sink& sink
	) -> std::expected<written_trace, std::string>;

	auto write_border_trace(
		const trace_sink& sink
	) -> std::expected<written_trace, std::string>;

	auto write_immersion_trace(
		const trace_sink& sink
	) -> std::expected<written_trace, std::string>;

	auto write_precipitation_trace(
		const trace_sink& sink
	) -> std::expected<written_trace, std::string>;

	auto write_step_trace(
		const trace_sink& sink
	) -> std::expected<written_trace, std::string>;

	auto write_decision_trace(
		const trace_sink& sink
	) -> std::expected<written_trace, std::string>;

	auto write_run_trace(
		const trace_sink& sink
	) -> std::expected<written_trace, std::string>;
}

namespace gse::fluid {
	auto write_trace_text(
		std::filesystem::path path,
		const std::string& text
	) -> std::expected<written_trace, std::string>;
}

template <typename Row>
auto gse::fluid::row_at(const std::span<const Row> rows, const std::uint64_t seen) -> const Row* {
	const auto read = std::ranges::find_last_if(
		rows,
		[&](const Row& row) {
			return row.tick <= seen;
		}
	);
	return read.empty() ? nullptr : &read.front();
}

template <typename Row>
auto gse::fluid::keep_readable(std::vector<Row>& rows, const std::uint64_t seen) -> void {
	const Row* read = row_at(std::span<const Row>(rows), seen);
	if (!read) {
		return;
	}
	const std::uint64_t oldest = read->tick;
	std::erase_if(
		rows,
		[&](const Row& row) {
			return row.tick < oldest;
		}
	);
}
