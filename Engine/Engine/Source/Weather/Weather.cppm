export module gse.weather;

import gse.assets;
import gse.concurrency;
import gse.containers;
import gse.core;
import gse.ecs;
import gse.graphics;
import gse.math;
import gse.meta;
import std;

export import :benchmarks;
export import :calendar;
export import :climate;
export import :clouds;
export import :column;
export import :convection;
export import :dynamics;
export import :fourier;
export import :global_physics;
export import :large_scale;
export import :mixing;
export import :planet;
export import :precipitation;
export import :radiation;
export import :star_system;
export import :surface;
export import :thermodynamics;
export import :trace;
export import :transport;
export import :visibility;

export namespace gse::weather {
	using asset_types = type_pack<planet, climate>;

	constexpr double fastest_time_scale = 10'000'000.0;

	struct trace_sink_request {
		std::filesystem::path stem;
	};

	enum class column_resolution : std::uint8_t {
		local,
		global,
	};

	struct column_harness_request {
		large_scale_state start;
		column_resolution resolution = column_resolution::local;
	};

	struct global_harness_request {
		benchmark test;
	};

	struct stale_climate_request {};

	struct longwave_probe_request {};

	struct profile_settings {
		[[
			= settings::describe<
				"Simulated time between per-layer profiles of every site's column, on the same grid from the "
				"planet's epoch as the trace rows, so a profile falls on a row when it is a whole number of "
				"trace intervals. 0 writes no profile."
			>{}
		]]
		time_t<double, seconds> interval = seconds(0.0);

		[[
			= settings::describe<
				"Simulated time, counted from the planet's epoch, before which no profile is written."
			>{}
		]]
		time_t<double, seconds> from = seconds(0.0);
	};

	struct dynamics_trace_settings {
		[[
			= settings::describe<
				"Simulated time, counted from the planet's epoch, from which every step of the global model "
				"writes a row per layer of the rows poleward of the latitude below: the zonal spectrum of the "
				"wind, temperature and divergence, and the size and eddy power of each tendency term before "
				"and after the polar filter. It is for finding how an instability of the global model grows; "
				"a run sets it from the command line."
			>{}
		]]
		time_t<double, seconds> from = seconds(0.0);

		[[
			= settings::describe<
				"Simulated time over which those rows are written. 0 writes none: one simulated day of them "
				"is several megabytes."
			>{}
		]]
		time_t<double, seconds> span = seconds(0.0);

		[[
			= settings::describe<
				"Latitude poleward of which, in either hemisphere, the global model's rows are recorded."
			>{}
		]]
		angle_t<double, degrees> poleward_of = degrees(75.0);
	};

	struct cloud_cell_trace_settings {
		[[
			= settings::describe<
				"Simulated time, counted from the planet's epoch, from which every step of the global model "
				"writes a row per layer of one cell's layer-cloud stage: the state it opens with, the change each "
				"earlier stage and the dynamics brought, the forcing it was given, what each of its processes did "
				"to the cloud fraction and condensate, and the state it closed with; and a row per step of the "
				"cell's ground as the step opened and closed: its sea ice, the snow lying on it, the sea, the skin, "
				"the water sent to the sea and the soil's water, with the step's rain and snow, its evaporation "
				"split by the store it came from beside what a wet surface would have given, and what convection "
				"decided. It is for finding what makes or breaks a cloud, the ice or the land's water; a run sets "
				"it from the command line."
			>{}
		]]
		time_t<double, seconds> from = seconds(0.0);

		[[
			= settings::describe<
				"Simulated time over which those rows are written. 0 writes none."
			>{}
		]]
		time_t<double, seconds> span = seconds(0.0);

		[[
			= settings::describe<
				"Latitude of the place whose nearest global cell is recorded."
			>{}
		]]
		angle_t<double, degrees> latitude = degrees(0.0);

		[[
			= settings::describe<
				"Longitude, east of the planet's prime meridian, of the place whose nearest global cell is recorded."
			>{}
		]]
		angle_t<double, degrees> longitude = degrees(0.0);

		[[
			= settings::describe<
				"Layers from the surface up to the last whose sigma is at least this are recorded. Above 1, "
				"no layer is, and only the ground rows are written."
			>{}
		]]
		double up_to_share = 0.7;
	};

	struct trace_settings {
		[[
			= settings::describe<
				"Simulated time between rows of the weather trace a scenario run writes, counted from "
				"the planet's epoch, so two runs sample the same instants whatever their time scale. "
				"Anything shorter than one second is taken as one second. The weather probe scenarios pin it."
			>{}
		]]
		time_t<double, seconds> interval = seconds(60.0);

		[[
			= settings::describe<
				"Log the sun the weather system pushes to the atmosphere on every frame: the simulated "
				"time, the elevation and the compass azimuth of the star it chose. The sun view scenario "
				"pins it on; it is a line a frame, so it is off otherwise."
			>{}
		]]
		bool sun = false;

		[[
			= settings::describe<
				"Per-layer profiles of the columns, written beside the column trace for Tools/weather_probe.py "
				"deck. Only the column profile probe scenario pins them on: a simulated year of them is over a "
				"hundred megabytes."
			>{}
		]]
		profile_settings profile;

		[[
			= settings::describe<
				"Step-by-step rows of the global model's polar dynamics, written beside its zonal trace."
			>{}
		]]
		dynamics_trace_settings dynamics;

		[[
			= settings::describe<
				"Step-by-step rows of one global cell's layer-cloud stage and ground, written beside the climate trace."
			>{}
		]]
		cloud_cell_trace_settings cloud_cell;

		[[
			= settings::describe<
				"Write, beside the climate trace, a row per latitude and layer of the global model every "
				"climate interval: the warming of each physical process (sunlight, longwave, mixing, "
				"convection, cloud and the fall of precipitation), of the dynamics and of the energy fixer, "
				"with the mean temperature, humidity and cloud; and a row per latitude of how often the "
				"convection scheme found no cloud base, no buoyancy above it, or closed a shallow or deep "
				"cloud, with the deep closure's CAPE and boundary-layer term. Only the APE probe scenarios pin it on."
			>{}
		]]
		bool heating = false;
	};

	struct column_run {
		instant stepped_to;
		instant next_sample;
		std::optional<instant> next_profile;
		id_mapped_collection<column> columns;
		std::vector<id> halted;
	};

	struct dynamics_window {
		instant from;
		instant until;
		angle_t<double> poleward_of;
	};

	struct global_slice {
		global_model model;
		global_forcing forcing;
		row_schedule schedule = row_schedule::background_workers;
		instant stepped_to;
		instant promised_to;
		instant next_sample;
		instant next_climate;
		instant next_map;
		std::optional<dynamics_window> recording;
		std::vector<zonal_row> zonal;
		std::vector<globe_row> globe;
		climate_trace climate;
		dynamics_record dynamics;
		task::group stepping{ trace_id<"weather::global">(), task::lane::background };
	};

	struct simulation {
		id owner;
		resource::handle<planet> description;
		instant now;
		instant next_sample;
		instant sample_interval;
		time_t<double, seconds> opening;
		bool reported_unusable = false;
		std::optional<column_run> columns;
		std::unique_ptr<global_slice> global;
	};

	struct [[
		= system_state<"Weather">{},
		= settings::category<"Weather">{},
		= requires_setting<^^launch::data::simulate_world, true>{},
		= deferred_system{}
	]]
	data {
		[[
			= settings::describe<
				"Simulated time, counted from the epoch of the scene's planet, at which a scene with a "
				"planet starts. Read when the planet is placed in the scene. Scenarios pin it to choose a date. "
				"Simulated time is kept as whole nanoseconds in 64 bits, so it reaches about 292 years "
				"either side of the epoch."
			>{}
		]]
		time_t<double, seconds> start = seconds(0.0);

		[[
			= settings::describe<
				"Simulated seconds that pass per second of the fixed-step clock. 1 is real time and 0 "
				"holds the date still; values outside 0 to 10 million are taken as the nearer end. "
				"Scenarios pin it to cover days or a year in one run."
			>{},
			= settings::hot_reloadable
		]]
		double time_scale = 1.0;

		[[
			= settings::describe<
				"What a scenario run records about the simulated weather, read by Tools/weather_probe.py."
			>{}
		]]
		trace_settings trace;

		[[
			= settings::describe<
				"Which threads step the global model's rows. Background workers is the background lane, half "
				"the machine's threads, which leaves the frame's worker pool to the frame. Every worker steps "
				"them on the frame's worker pool and the background lane together, up to one thread for each of "
				"the machine's, for headless runs whose frame does nothing but wait on the global model: the "
				"dynamics probes pin it. In turn steps every row on one background thread. "
				"The model's results are the same, bit for bit, under all three."
			>{}
		]]
		row_schedule global_schedule = row_schedule::background_workers;

		std::optional<simulation> running;
		std::optional<trace_sink> sink;
		std::optional<column_harness_request> harness;
		std::optional<benchmark> global_harness;
		bool continues_stale_climate = false;
		bool longwave_probe_owed = false;
	};

	[[= system_run<>{}]]
	auto run(
		data& d,
		shared_view<asset::data> assets_s,
		channel_read<trace_sink_request, column_harness_request, global_harness_request, stale_climate_request, longwave_probe_request> requests_in,
		channel_write<renderer::atmosphere::sun_request> sun_out,
		write<planet_component> planets,
		read<site_component> sites
	) -> async::task<>;

	[[= system_shutdown{}]]
	auto shutdown(
		data& d
	) -> void;
}

namespace gse::weather {
	constexpr std::size_t local_column_layers = 40;
	constexpr std::size_t longwave_probe_fine_layers = 200;
	constexpr std::int64_t catch_up_pace = 2;
	constexpr temperature_t<double> harness_skin_limit = kelvins(380.0);
	constexpr std::int64_t global_catch_up_steps = 1;

	struct seen_star {
		sky_position sky;
		irradiance_t<double> normal_irradiance;
	};

	auto column_step_of(
		column_resolution resolution
	) -> time_t<double, seconds>;

	auto column_levels_of(
		column_resolution resolution,
		const model_constants& constants
	) -> sigma_levels;

	auto place_simulation(
		const data& d,
		id owner,
		const planet_component& placed,
		shared_view<asset::data> assets_s
	) -> simulation;

	auto report_unusable(
		simulation& sim,
		std::string_view statement
	) -> void;

	auto record_samples(
		trace_sink& sink,
		simulation& sim,
		const planetary_system& system,
		const read<site_component>& sites
	) -> void;

	auto record_longwave_probe(
		trace_sink& sink,
		const planetary_system& system
	) -> void;

	auto leading_star(
		const planetary_system& system,
		const site_location& site,
		time_t<double> at
	) -> sky_position;

	auto raise_column(
		const large_scale_state& start,
		const sigma_levels& levels,
		site_surface surface,
		const column_world& world,
		const model_constants& constants
	) -> column;

	auto advance_columns(
		data& d,
		simulation& sim,
		const planetary_system& system,
		const read<site_component>& sites,
		instant advanced
	) -> void;

	auto open_slice(
		row_schedule schedule,
		global_model model,
		global_forcing forcing,
		instant opening,
		instant sample_interval,
		std::optional<dynamics_window> recording
	) -> std::unique_ptr<global_slice>;

	auto start_global(
		row_schedule schedule,
		const benchmark& test,
		const planetary_system& system,
		instant opening,
		instant sample_interval,
		std::optional<dynamics_window> recording
	) -> std::unique_ptr<global_slice>;

	auto continue_global(
		row_schedule schedule,
		const climate::baked& stored,
		const planetary_system& system,
		time_t<double> start,
		instant sample_interval,
		std::optional<dynamics_window> recording
	) -> std::unique_ptr<global_slice>;

	auto settled_climate(
		const simulation& sim,
		const planet& description,
		shared_view<asset::data> assets_s,
		bool accepts_stale
	) -> std::shared_ptr<const climate>;

	[[noreturn]] auto refuse_scene(
		const simulation& sim,
		std::string_view statement
	) -> void;

	auto dynamics_window_of(
		const data& d
	) -> std::optional<dynamics_window>;

	auto watch_physics(
		const data& d,
		global_slice& slice
	) -> void;

	auto run_global_slice(
		global_slice& slice,
		std::int64_t steps,
		std::optional<instant> sample_interval
	) -> void;

	auto collect_global(
		std::optional<trace_sink>& sink,
		global_slice& slice
	) -> void;

	auto finish_global(
		std::optional<trace_sink>& sink,
		global_slice& slice,
		instant now,
		instant sample_interval
	) -> void;

	auto advance_global(
		data& d,
		simulation& sim,
		instant advanced
	) -> void;

	auto report_trace(
		const trace_stream& stream
	) -> void;
}
