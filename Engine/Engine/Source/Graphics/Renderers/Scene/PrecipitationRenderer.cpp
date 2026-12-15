module gse.graphics:precipitation_renderer_impl;

import std;

import gse.concurrency;
import gse.containers;
import gse.core;
import gse.ecs;
import gse.fluid;
import gse.gpu;
import gse.gpu_record;
import gse.math;
import gse.meta;
import gse.surface_weather;

import :atmosphere_renderer;
import :camera_latch_renderer;
import :forward_renderer;
import :precipitation_renderer;
import :render_targets;
import :shared_shaders;
import :sky_renderer;
import :world_text_renderer;

namespace gse::renderer::precipitation {
	struct [[= shaders::shader_struct]] precipitation_push_constants {
		vec3<length_t<float, meters>> box;
		time_t<float, seconds> time;
		vec2<velocity_t<float, meters_per_second>> wind;
		velocity_t<float, meters_per_second> fall_speed;
		velocity_t<float, meters_per_second> gust;
		vec2<length_t<float, meters>> sky_min;
		length_t<float, meters> sky_cell;
		std::uint32_t sky_x;
		std::uint32_t sky_z;
		std::uint32_t count;
		std::uint32_t snow;
		time_t<float, seconds> splash_time;
		vec3<length_t<float, meters>> shelter_min;
		length_t<float, meters> drop_length;
		vec3<length_t<float, meters>> shelter_max;
		length_t<float, meters> drop_width;
		vec3f color;
		length_t<float, meters> splash_size;
	};

	struct [[= shaders::shader_struct]] precipitation_stats {
		std::uint32_t requested;
		std::uint32_t drawn;
		std::uint32_t splashes;
		std::uint32_t sheltered;
		std::int32_t drift_x;
		std::int32_t drift_z;
	};

	struct precipitation_bindings {
		shaders::ssbo_readonly<float> sky_top;
		shaders::ssbo_readwrite<precipitation_stats> stats;
	};

	using draw_entry = gpu::graphics_entry<
		gpu::body_path<"Fluid/precipitation_draw">,
		gpu::types<type_pack<precipitation_stats>>,
		gpu::bindings<shaders::standard_3d::camera, precipitation_bindings>,
		gpu::helpers<"Fluid/precipitation_common">,
		gpu::vertex_stage<>,
		gpu::fragment_stage<>,
		gpu::push_constant<precipitation_push_constants>,
		gpu::rasterization<gpu::polygon_mode::fill, gpu::cull_mode::none>,
		gpu::color_targets<gpu::color_format::hdr>,
		gpu::depth<true, false, gpu::compare_op::greater_or_equal>,
		gpu::blend<gpu::blend_preset::alpha>
	>;

	using stats_entry = gpu::compute_entry<
		gpu::body_path<"Fluid/precipitation_count">,
		gpu::specs<
			gpu::types<type_pack<precipitation_stats>>,
			gpu::bindings<shaders::standard_3d::camera, precipitation_bindings>,
			gpu::push_constant<precipitation_push_constants>,
			gpu::helpers<"Fluid/precipitation_common">
		>,
		gpu::threads<64>
	>;

	constexpr float drift_scale = 100.f;

	auto terminal_speed(
		const surface_weather::published& weather,
		bool snow
	) -> velocity;

	auto drop_count(
		const surface_weather::published& weather
	) -> std::uint32_t;

	auto upload_sky(
		data& d,
		gpu::device& device,
		const fluid::sky_map& sky
	) -> void;

	auto collect(
		data& d
	) -> void;
}

auto gse::renderer::precipitation::terminal_speed(const surface_weather::published& weather, const bool snow) -> velocity {
	if (snow) {
		return limits.snow_fall;
	}
	const double diameter = weather.drop_size.as<meters>();
	return meters_per_second(static_cast<float>(9.65 - 10.3 * std::exp(-600.0 * diameter)));
}

auto gse::renderer::precipitation::drop_count(const surface_weather::published& weather) -> std::uint32_t {
	const bool snow = weather.snow + weather.ice_pellets > weather.rain + weather.freezing_rain;
	const velocity_t<double> rate = snow ? weather.snow + weather.ice_pellets : weather.rain + weather.freezing_rain;
	if (rate <= velocity_t<double>{} || weather.drop_size <= length_t<double>{}) {
		return 0;
	}
	const volume_t<double> drop = weather.drop_size * weather.drop_size * weather.drop_size * (std::numbers::pi / 6.0);
	const volume_t<double> box = quantity_cast<volume_t<double>>(limits.box.x() * limits.box.y() * limits.box.z());
	const double drops = rate / (quantity_cast<velocity_t<double>>(terminal_speed(weather, snow)) * drop) * box * limits.visual_fraction;
	return static_cast<std::uint32_t>(std::min(std::round(drops), static_cast<double>(limits.capacity)));
}

auto gse::renderer::precipitation::upload_sky(data& d, gpu::device& device, const fluid::sky_map& sky) -> void {
	std::vector<float> top;
	top.reserve(sky.top.size());
	for (const position_t<double> y : sky.top) {
		top.push_back(static_cast<float>(y.as<meters>()));
	}
	d.sky_top = device.create_buffer<float>(
		top.size(),
		{
			.usage = gpu::buffer_flag::storage,
		},
		"precipitation.sky_top"
	);
	d.sky_top.host_write(std::span<const float>(top));
	d.uploaded = &sky;
}

auto gse::renderer::precipitation::collect(data& d) -> void {
	const gpu::readback_view view = d.readback->latest();
	if (view.bytes.empty() || view.generation <= d.collected || !d.weather) {
		return;
	}
	d.collected = view.generation;
	const precipitation_stats& stats = *reinterpret_cast<const precipitation_stats*>(view.bytes.data());
	const float drawn = static_cast<float>(std::max(stats.drawn, 1u));
	d.rows.push_back({
		.frame = view.generation,
		.rain = d.weather->rain + d.weather->freezing_rain,
		.snow = d.weather->snow + d.weather->ice_pellets,
		.requested = stats.requested,
		.drawn = stats.drawn,
		.splashes = stats.splashes,
		.sheltered = stats.sheltered,
		.drift = vec2<velocity>(meters_per_second(static_cast<float>(stats.drift_x) / drift_scale / drawn), meters_per_second(static_cast<float>(stats.drift_z) / drift_scale / drawn)),
		.wind = vec2<velocity>(quantity_cast<velocity>(d.weather->wind.x()), quantity_cast<velocity>(d.weather->wind.y())),
	});
}

auto gse::renderer::precipitation::init(context& ctx, const shared_view<gpu::context::data> gpu_s, data& d) -> async::task<> {
	d.draw_pipeline = gpu::build_graphics_program(*gpu_s.device, draw_entry::pod);
	d.stats_pipeline = gpu::build_compute_program(*gpu_s.device, stats_entry::pod);
	d.stats = gpu_s.device->create_buffer<precipitation_stats>(
		1,
		{
			.usage = { gpu::buffer_flag::storage, gpu::buffer_flag::transfer_src, gpu::buffer_flag::transfer_dst },
		},
		"precipitation.stats"
	);
	d.readback = gpu_s.render_graph->create_readback_channel(sizeof(precipitation_stats), "precipitation.stats_readback");
	return {};
}

auto gse::renderer::precipitation::run(context& ctx, data& d, const channel_read<surface_weather::published, fluid::precipitation_probe_request> weather_in, const channel_write<fluid::precipitation_row> rows_out) -> async::task<> {
	d.weather.reset();
	for (const surface_weather::published& weather : weather_in.of<surface_weather::published>()) {
		d.weather = weather;
	}
	for (const fluid::precipitation_probe_request& request : weather_in.of<fluid::precipitation_probe_request>()) {
		d.shelter = request;
	}
	for (const fluid::precipitation_row& row : d.rows) {
		rows_out.push<fluid::precipitation_row>(row);
	}
	d.rows.clear();
	return {};
}

auto gse::renderer::precipitation::frame(const context& ctx, const shared_view<gpu::context::data> gpu_s, data& d, const channel_write<gpu::render_pass_request> pass_out, const shared_view<camera_latch::data> latch_s, const std::optional<shared_view<fluid::data>> fluid_s, const shared_view<atmosphere::data> atm_state) -> async::task<> {
	if (!gpu_s.render_graph->frame_in_progress()) {
		co_return;
	}
	collect(d);
	if (!d.weather) {
		co_return;
	}
	const std::uint32_t count = drop_count(*d.weather);
	if (count == 0) {
		co_return;
	}
	if (fluid_s && fluid_s->sky && fluid_s->sky.get() != d.uploaded) {
		upload_sky(d, *gpu_s.device, *fluid_s->sky);
	}
	if (!d.sky_top.valid()) {
		co_return;
	}

	d.elapsed += system_clock::dt<time>();
	const bool snow = d.weather->snow + d.weather->ice_pellets > d.weather->rain + d.weather->freezing_rain;
	const fluid::sky_map& sky = *d.uploaded;
	const auto metres = [](const auto value) {
		return quantity_cast<length_t<float, meters>>(value);
	};
	const auto speed = [](const auto value) {
		return quantity_cast<velocity_t<float, meters_per_second>>(value);
	};
	const fluid::precipitation_probe_request shelter = d.shelter.value_or(fluid::precipitation_probe_request{});
	const float albedo = snow ? 0.9f : 0.25f;
	const float radiance = (atm_state.sun_intensity * (0.5f / std::numbers::pi_v<float> + atm_state.sun_ambient_strength)).as<watts_per_square_meter>() * albedo;
	const vec3f light = atm_state.sun_color * atm_state.sun_transmittance * radiance;

	const precipitation_push_constants pc{
		.box = vec3<length_t<float, meters>>(metres(limits.box.x()), metres(limits.box.y()), metres(limits.box.z())),
		.time = quantity_cast<time_t<float, seconds>>(d.elapsed),
		.wind = vec2<velocity_t<float, meters_per_second>>(speed(d.weather->wind.x()), speed(d.weather->wind.y())),
		.fall_speed = speed(terminal_speed(*d.weather, snow)),
		.gust = speed(d.weather->gust),
		.sky_min = vec2<length_t<float, meters>>(metres(length_t<double>(sky.min_x - position_t<double>{})), metres(length_t<double>(sky.min_z - position_t<double>{}))),
		.sky_cell = metres(sky.cell),
		.sky_x = sky.x,
		.sky_z = sky.z,
		.count = count,
		.snow = snow ? 1u : 0u,
		.splash_time = quantity_cast<time_t<float, seconds>>(limits.splash_time),
		.shelter_min = vec3<length_t<float, meters>>(metres(shelter.min.x() - position{}), metres(shelter.min.y() - position{}), metres(shelter.min.z() - position{})),
		.drop_length = metres(snow ? limits.flake_size : limits.rain_length),
		.shelter_max = vec3<length_t<float, meters>>(metres(shelter.max.x() - position{}), metres(shelter.max.y() - position{}), metres(shelter.max.z() - position{})),
		.drop_width = metres(snow ? limits.flake_size : limits.rain_width),
		.color = light,
		.splash_size = metres(limits.splash_size),
	};

	const auto frame_index = gpu_s.render_graph->current_frame();

	{
		auto rec = co_await gpu::pass<stats_pass>(pass_out)
			.pipeline(d.stats_pipeline)
			.after<^^camera_latch::frame>();
		rec.fill_buffer(d.stats, 0, sizeof(precipitation_stats));
		rec.bind(d.stats_pipeline);
		rec.dispatch<stats_entry>(
			pc,
			{
				.camera_ubo = latch_s.camera_buffers[frame_index],
				.sky_top = d.sky_top,
				.stats = d.stats,
			},
			gpu::group_count<stats_entry>(count)
		);
		rec.copy_buffer(d.stats, d.readback->publish_target(++d.generation, sizeof(precipitation_stats)), sizeof(precipitation_stats));
	}

	const auto ext = gpu_s.render_graph->extent();
	auto rec = co_await gpu::pass<^^frame>(pass_out)
		.pipeline(d.draw_pipeline)
		.color(gpu::load_color(gpu_s.render_graph->framebuffer_image<targets::hdr_color>()))
		.depth(gpu::load_depth())
		.after<^^camera_latch::frame, ^^forward::frame, ^^sky::frame>()
		.extends<^^world_text::frame>();

	rec.set_viewport(ext);
	rec.set_scissor(ext);
	rec.push_bindings<draw_entry>(
		pc,
		{
			.camera_ubo = latch_s.camera_buffers[frame_index],
			.sky_top = d.sky_top,
			.stats = d.stats,
		}
	);
	rec.draw(count * 6);
}
