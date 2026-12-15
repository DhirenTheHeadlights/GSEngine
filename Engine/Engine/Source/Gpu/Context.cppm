export module gse.gpu:context;

import gse.concurrency;
import gse.containers;
import gse.core;
import gse.diag;
import gse.ecs;
import gse.gpu_backend;
import gse.log;
import gse.math;
import gse.meta;
import gse.os;
import gse.save;
import gse.time;
import std;

import :device;
import :frame;
import :render_graph;
import :shared_output;
import :swap_chain;

export namespace gse::gpu {
	struct gpu_resume_request;
}

export namespace gse::gpu::offscreen {
	struct [[
		= system_state<"Offscreen Output">{},
		= requires_setting<^^launch::data::presents, false>{},
		= requires_setting<^^launch::data::render, true>{},
		= settings::category<"Graphics">{}
	]] data {
		[[
			= settings::describe<"Width of the offscreen render target a windowless run draws into.">{},
			= shared
		]]
		std::uint32_t offscreen_width = 1920;

		[[
			= settings::describe<"Height of the offscreen render target a windowless run draws into.">{},
			= shared
		]]
		std::uint32_t offscreen_height = 1080;
	};
}

export namespace gse::gpu::context {
	constexpr std::string_view default_gpu_perf_metrics =
		"tpc__warps_active_shader_cs_realtime.avg.pct_of_peak_sustained_elapsed,"
		"sm__inst_executed_realtime.avg.per_cycle_active,"
		"sm__pipe_fma_cycles_active_realtime.avg.pct_of_peak_sustained_elapsed,"
		"lts__t_sectors_realtime.sum.per_second,"
		"dram__bytes.sum.per_second";

	struct window_presentation {
		id window;
		gpu::surface surface;
		std::unique_ptr<swap_chain> swapchain;
	};

	struct gpu_profiling_settings {
		[[
			= settings::describe<"Record GPU timestamp queries around each render pass for the profiler.">{}
		]]
		bool timestamps = true;

		[[
			= settings::describe<"Collect pipeline statistics (invocations, primitives) per pass. Has measurable overhead.">{}
		]]
		bool pipeline_stats = false;

		[[
			= settings::describe<"Record intra-pass GPU timestamp marks for passes that place them. Adds one query per mark.">{}
		]]
		bool intra_pass_marks = false;
	};

	struct gpu_perf_metrics_settings {
		[[
			= settings::describe<"Sample NVIDIA GPU hardware counters (SM throughput, warp occupancy, stall reasons) and "
								  "attribute them to render graph passes and marks. Needs the Nsight Perf SDK at build time, "
								  "GPU timestamps at run time, and performance counter permission from the driver.">{}
		]]
		bool enabled = false;

		[[
			= settings::describe<"Comma separated Nsight Perf metric names to sample. The set must fit a single "
								  "configuration pass; the periodic sampler cannot replay, so an oversized set is refused "
								  "whole rather than trimmed.">{}
		]]
		std::string names{ default_gpu_perf_metrics };

		[[
			= settings::describe<"Index of the NVIDIA device to sample, for machines holding more than one.">{}
		]]
		std::uint32_t device = 0;

		[[
			= settings::describe<"Hardware counter sampling period. Shorter periods resolve shorter dispatches and cost "
								  "more decode work; a pass shorter than two periods gets no row.">{}
		]]
		time interval = microseconds(10.f);

		[[
			= settings::describe<"Lock GPU clocks to rated TDP while sampling. Makes stall ratios repeatable but moves "
								  "every microsecond figure away from the profile tables the rest of the work is measured "
								  "against.">{}
		]]
		bool lock_clocks = false;
	};

	struct [[= system_state<"Gpu">{}, = requires_setting<^^launch::data::gpu, true>{}, = settings::category<"Graphics">{}]] data {
		[[
			= settings::describe<"Enable Vulkan validation layers. Catches API misuse but adds significant "
									  "overhead. Requires a restart.">{},
			= settings::restart_required{}
		]]
		bool validation_layers_enabled = false;

		[[
			= settings::describe<"Reuse compiled shader code from the per-user cache when a program's sources are "
								  "unchanged. Off recompiles every program on every boot, for timing a cold boot or "
								  "ruling the cache out when a shader misbehaves. Requires a restart.">{},
			= settings::restart_required{}
		]]
		bool shader_cache_enabled = true;

		[[
			= settings::describe<"GPU backend to initialize on startup. Vulkan falls back to dx12 if it is unsupported. Requires a restart.">{},
			= settings::restart_required{}
		]]
		backend_kind backend = backend_kind::vulkan;

		[[
			= settings::describe<"Vulkan device tracking and naming options.">{}
		]]
		gpu::device_settings device_settings;

		[[
			= settings::describe<"What the render graph records for the profiler each pass.">{}
		]]
		gpu_profiling_settings gpu_profiling;

		[[
			= settings::describe<"Dump every render graph pass with its reads, writes and attachments to the log whenever "
								  "the graph changes shape. Verbose: one block per pass.">{}
		]]
		bool log_render_graph = false;

		[[
			= settings::describe<"Sampling NVIDIA GPU hardware counters and attributing them to render graph passes.">{}
		]]
		gpu_perf_metrics_settings gpu_perf_metrics;

		[[= stable_shared]] std::unique_ptr<gpu::device> device;
		[[= stable_shared]] std::unique_ptr<swap_chain> swapchain;
		[[= stable_shared]] std::unique_ptr<gpu::frame> frame;
		[[= stable_shared]] std::unique_ptr<gpu::render_graph> render_graph;
		std::vector<std::unique_ptr<window_presentation>> secondaries;
		shared_output_state shared_output;

		[[
			= settings::describe<"Clear the swapchain to a dark neutral tone instead of black.">{},
			= settings::app_scope{}
		]]
		bool dark_background = false;
	};

	auto create_device(
		data& d,
		std::optional<shared_view<window::data>> window_s,
		save::registry* save_reg
	) -> void;

	[[= system_init{}]] auto init(
		std::optional<shared_view<window::data>> window_s,
		std::optional<shared_view<offscreen::data>> offscreen_s,
		data& d
	) -> async::task<>;

	[[= system_run<>{}]] auto run(
		gse::context& ctx,
		data& d,
		channel_read<gpu_resume_request, window_opened, window_closed> resume_in
	) -> async::task<>;

	[[= system_shutdown{}]] auto shutdown(
		data& d
	) -> void;

	auto apply_pending_resizes(
		data& d
	) -> void;

	[[nodiscard]]
	auto begin_frame(
		data& d,
		window::window_surface* window_s
	) -> std::expected<frame_token, frame_status>;

	auto end_frame(
		data& d
	) -> void;

	[[nodiscard]] auto create_presentation(
		data& d,
		const window_opened& win
	) -> window_presentation*;

	auto destroy_presentation(
		data& d,
		id window
	) -> void;

	[[nodiscard]] auto find_presentation(
		data& d,
		id window
	) -> window_presentation*;

	auto sync_present_targets(
		data& d,
		window::data& windows
	) -> void;

	auto wait_idle(
		const data& d
	) -> void;

	auto request_shared_output(
		data& d
	) -> void;

	auto resize_shared_output(
		data& d,
		vec2u extent
	) -> void;

	auto await_shared_output_slot(
		data& d
	) -> void;

	[[nodiscard]] auto shared_output(
		const data& d
	) -> std::optional<shared_output_announcement>;
}

namespace gse::gpu::context {
	auto advance_shared_output(
		data& d
	) -> void;
}

export namespace gse::gpu {
	struct gpu_resume_request {
		async::resume_slot<context::data> resume;
	};

	struct on_gpu_awaitable {
		channel_write<gpu_resume_request> channels;
		context::data* state = nullptr;

		auto await_ready() const noexcept -> bool;

		auto await_suspend(
			std::coroutine_handle<> h
		) -> void;

		auto await_resume() -> context::data&;
	};

	[[nodiscard]] auto on_gpu(
		channel_write<gpu_resume_request> channels
	) -> on_gpu_awaitable;

	template <std::meta::info Capability>
	struct requires_capability : activation_gate_tag {
		static constexpr std::meta::info gate_state = ^^context::data;
		static constexpr std::string_view requirement = std::meta::identifier_of(Capability);

		static auto holds(
			const void* state
		) -> bool;
	};
}

template <std::meta::info Capability>
auto gse::gpu::requires_capability<Capability>::holds(const void* state) -> bool {
	const auto& device = static_cast<const context::data*>(state)->device;
	return !device || device->capabilities().[:Capability:];
}

auto gse::gpu::on_gpu_awaitable::await_ready() const noexcept -> bool {
	return false;
}

auto gse::gpu::on_gpu_awaitable::await_suspend(std::coroutine_handle<> h) -> void {
	channels.push<gpu_resume_request>({
		.resume = { h, state }
	});
}

auto gse::gpu::on_gpu_awaitable::await_resume() -> context::data& {
	return *state;
}

auto gse::gpu::on_gpu(const channel_write<gpu_resume_request> channels) -> on_gpu_awaitable {
	return { channels };
}