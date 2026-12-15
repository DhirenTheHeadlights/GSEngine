export module gse.gpu:render_graph;

import gse.assert;
import gse.concurrency;
import gse.containers;
import gse.core;
import gse.diag;
import gse.gpu_backend;
import gse.log;
import gse.math;
import gse.meta;
import gse.gpu_profile;
import gse.time;
import std;

import :command_contract;
import :device;
import :frame;
import :frame_output;
import :graph_channel;
import :swap_chain;
import :transient_pool;

export namespace gse::gpu {
	class render_graph;
	struct render_pass_data;
	struct recording_context_init;

	struct color_output_info {
		bool is_swapchain = false;
		id window;
		const image* custom_target = nullptr;
		transient_image_handle transient_target;
		load_op op = load_op::clear;
		color_clear clear_value;
	};

	struct depth_output_info {
		bool is_swapchain = false;
		const image* custom_target = nullptr;
		transient_image_handle transient_target;
		load_op op = load_op::clear;
		depth_clear clear_value;
	};

	struct resource_usage {
		resource_ref resource;
		pipeline_stage_flags stage;
		access_flags access;
	};

	struct framebuffer_image_desc {
		image_format format = image_format::r8g8b8a8_unorm;
		image_usage usage;
		image_aspect_flags aspects = image_aspect_flag::color;
	};


	struct render_pass_data {
		id pass_type{};
		std::string_view pass_name{};
		queue_type queue = queue_type::graphics;
		const shader_program* primary_pipeline = nullptr;
		std::vector<resource_usage> reads;
		std::vector<resource_usage> writes;
		std::vector<id> after_passes;
		std::vector<id> extends;
		id chain_id;
		std::uint32_t chain_index = 0;
		bool early_signal = false;
		std::vector<color_output_info> color_outputs;
		std::optional<depth_output_info> depth_output;
		std::coroutine_handle<> record_handle;
		recording_context_init* record_ctx_slot = nullptr;
	};

	struct rec_touch {
		resource_ref ref;
		pipeline_stage_flags stages;
		access_flags access;
	};

	struct gpu_profile_mark {
		std::uint32_t pass_slot = 0;
		std::uint32_t query = 0;
		id label;
	};

	struct pass_mark_cursor {
		handle<query_pool> pool;
		gpu_profile_mark* marks = nullptr;
		std::atomic<std::uint32_t>* next = nullptr;
		std::uint32_t pass_slot = 0;
		std::uint32_t capacity = 0;
		std::uint32_t query_base = 0;
	};

	struct recording_context_init {
		pass_recorder recorder;
		render_pass_data* pass = nullptr;
		const gpu::transient_pool* transient_pool = nullptr;
		gpu::device* device = nullptr;
		const shader_program* primary = nullptr;
		std::vector<rec_touch> touches;
		pass_mark_cursor marks;
	};

	struct frame_request_drain {
		std::move_only_function<std::vector<render_pass_data>()> drain_passes;
		std::move_only_function<std::vector<transient_image_request>()> drain_images;
		std::move_only_function<std::vector<transient_buffer_request>()> drain_buffers;
	};

	class render_graph {
	public:
		explicit render_graph(
			device& device,
			frame& frame
		);

		~render_graph();

		auto execute(
			frame_request_drain drain
		) -> void;

		[[nodiscard]] auto transient_pool(
			this auto& self
		) -> auto&;

		auto set_gpu_timestamps_enabled(
			bool enabled
		) -> void;

		auto set_gpu_pipeline_stats_enabled(
			bool enabled
		) -> void;

		auto set_gpu_intra_pass_marks_enabled(
			bool enabled
		) -> void;

		auto set_log_render_graph(
			bool enabled
		) -> void;

		auto set_output_clear(
			color_clear value,
			load_op op = load_op::clear
		) -> void;

		auto set_offscreen_output(
			const offscreen_output_desc& desc
		) -> std::expected<void, std::string>;

		auto clear_offscreen_output() -> void;

		[[nodiscard]] auto has_output() const -> bool;

		[[nodiscard]] auto output_ready() const -> bool;

		[[nodiscard]] auto wait_output_ready(
			time timeout
		) const -> bool;

		auto claim_output() -> bool;

		[[nodiscard]] auto exported_output() const -> std::optional<gpu::exported_output>;

		using resize_callback = std::function<void()>;

		auto on_resize(
			resize_callback callback
		) -> void;

		[[nodiscard]] auto current_frame() const -> std::uint32_t;

		[[nodiscard]] auto current_target() const -> image_ref;

		[[nodiscard]] auto target_live(
			id window = {}
		) const -> bool;

		[[nodiscard]] auto extent() const -> vec2u;

		[[nodiscard]] auto extent(
			id window
		) const -> vec2u;

		[[nodiscard]] auto allocated_extent() const -> vec2u;

		[[nodiscard]] auto screen_uv_scale() const -> vec2f;

		[[nodiscard]] auto screen_uv_max() const -> vec2f;

		[[nodiscard]] auto depth_image(
			this auto& self
		) -> auto&;

		auto register_framebuffer_image(
			id name,
			const framebuffer_image_desc& desc
		) -> const image&;

		[[nodiscard]] auto create_readback_channel(
			std::size_t size,
			std::string_view tag = {},
			readback_gate gate = readback_gate::frames_in_flight,
			queue_type queue = queue_type::graphics
		) const -> readback_channel;

		[[nodiscard]] auto create_upload_channel(
			const buffer_desc& desc,
			std::string_view tag = {}
		) const -> upload_channel;

		template <typename Marker>
		auto framebuffer_image(
			this auto& self
		) -> auto&;

		[[nodiscard]] auto frame_in_progress() const -> bool;

		auto reset_pending_submits() -> void;

		[[nodiscard]] auto take_aux_submissions() -> std::vector<queue_submission>;

		[[nodiscard]] auto take_graphics_extra_waits() -> std::vector<semaphore_submit_info>;

		auto add_graphics_signal(
			semaphore_submit_info signal
		) -> void;

		auto add_graphics_wait(
			semaphore_submit_info wait
		) -> void;

		[[nodiscard]] auto take_graphics_extra_signals() -> std::vector<semaphore_submit_info>;

		[[nodiscard]] auto take_graphics_buffers() -> std::vector<command_buffer_handle>;

		[[nodiscard]] auto take_graphics_leading_buffers() -> std::vector<command_buffer_handle>;

	private:
		static constexpr std::uint32_t max_profiled_passes = 128;
		static constexpr std::uint32_t stats_per_pass = 4;
		static constexpr std::uint32_t mark_query_base = 1 + max_profiled_passes * 2;
		static constexpr std::uint32_t initial_mark_capacity = 1024;
		static constexpr std::uint32_t max_mark_capacity = 1u << 14;

		struct gpu_profile_slot {
			handle<query_pool> timestamp_pool;
			handle<query_pool> stats_pool;
			std::vector<id> pass_types;
			std::vector<queue_type> pass_queues;
			std::vector<gpu_profile_mark> marks;
			std::vector<std::uint32_t> mark_order;
			std::uint32_t pass_count = 0;
			std::uint32_t mark_count = 0;
			std::uint32_t mark_capacity = 0;
			bool stats_issued = false;
			time_t<std::uint64_t> recorded_at{};
			std::optional<timestamp_calibration> calibration;
			std::uint64_t frame_counter = 0;
			bool results_valid = false;
		};

		struct perf_frame {
			gpu_profile::sample_window samples;
			std::span<const std::string> metrics;
			time_t<double> sampler_to_cpu;
			time_t<double> interval;
			bool active = false;
		};

		static auto profile_key(
			std::uint64_t frame,
			queue_type queue,
			std::uint32_t index
		) -> std::uint64_t;

		auto open_perf_frame() -> perf_frame;

		auto prune_perf_samples() -> void;

		auto ingest_perf_metrics(
			const perf_frame& perf,
			id row_id,
			time_t<double> start,
			time_t<double> end
		) -> void;

		auto ensure_profile_pools(
			gpu_profile_slot& slot,
			bool allow_stats,
			std::uint32_t mark_capacity
		) const -> void;

		auto read_profile_slot(
			gpu_profile_slot& slot,
			const perf_frame& perf
		) -> void;

		auto log_pass_graph(
			std::span<const render_pass_data> passes
		) -> void;

		auto resize_surface() -> void;

		[[nodiscard]] auto default_output() const -> frame_output;

		auto release_output() -> void;

		auto create_framebuffer_image(
			const framebuffer_image_desc& desc,
			std::string_view tag
		) -> image;

		[[nodiscard]] auto screen_allocated(
			const image* img
		) const -> bool;

		struct registered_image {
			framebuffer_image_desc desc;
			image img;
		};

		struct queue_state {
			queue_timeline<device> timeline;
			std::uint64_t signal_counter = 0;
		};

		struct pending_submits {
			std::vector<queue_submission> aux_submissions;
			std::vector<semaphore_submit_info> graphics_extra_waits;
			std::vector<semaphore_submit_info> graphics_extra_signals;
			std::vector<command_buffer_handle> graphics_buffers;
			std::vector<command_buffer_handle> graphics_leading_buffers;
		};

		static int s_live_count;

		device* m_device;
		frame* m_frame;
		frame_output m_output;
		image m_depth;
		std::vector<resize_callback> m_resize_callbacks;
		std::mutex m_resize_callbacks_mutex;
		gpu::transient_pool m_transient_pool;
		std::unordered_map<id, std::unique_ptr<registered_image>> m_framebuffer_images;
		mutable std::shared_mutex m_framebuffer_images_mutex;
		interval_timer<> m_graph_report{ seconds(5.f) };
		std::size_t m_graph_report_hash = 0;
		std::array<per_frame_resource<gpu_profile_slot>, queue_type_count> m_profile_slots{
			per_frame_resource<gpu_profile_slot>{ gpu_profile_slot{}, gpu_profile_slot{} },
			per_frame_resource<gpu_profile_slot>{ gpu_profile_slot{}, gpu_profile_slot{} },
			per_frame_resource<gpu_profile_slot>{ gpu_profile_slot{}, gpu_profile_slot{} },
		};
		std::atomic<bool> m_gpu_timestamps_enabled{ true };
		std::atomic<bool> m_gpu_pipeline_stats_enabled{ false };
		std::atomic<bool> m_gpu_intra_pass_marks_enabled{ false };
		std::atomic<bool> m_log_render_graph{ false };
		std::uint32_t m_mark_capacity = 0;
		time_t<double> m_timestamp_period_per_tick = nanoseconds(1.0);
		std::uint64_t m_frames_submitted = 0;
		std::array<queue_state, queue_type_count> m_queue_states;
		pending_submits m_pending;
		std::vector<std::vector<resource_usage>> m_usage_lists;
		std::set<std::pair<id, id>> m_warned_ambiguous_pairs;
		std::set<std::pair<std::size_t, std::size_t>> m_warned_queue_cycles;
		std::set<std::pair<std::size_t, std::size_t>> m_warned_dropped_waits;
		std::unordered_map<id, std::array<id, stats_per_pass>> m_stat_ids;
		std::unordered_map<id, std::vector<id>> m_perf_metric_ids;
		std::vector<double> m_perf_metric_means;
		std::vector<std::size_t> m_perf_metric_counts;
		std::vector<time_t<std::uint64_t>> m_perf_sample_times;
		std::vector<double> m_perf_sample_values;
		std::optional<time_t<double>> m_perf_read_floor;
		std::uint64_t m_perf_session_generation = 0;
		color_clear m_output_clear{};
		load_op m_output_load = load_op::clear;
	};
}

template <typename Marker>
auto gse::gpu::render_graph::framebuffer_image(this auto& self) -> auto& {
	const auto& img = self.register_framebuffer_image(trace_id<Marker>(), Marker::desc);
	return img;
}

auto gse::gpu::render_graph::depth_image(this auto& self) -> auto& {
	return (self.m_depth);
}

auto gse::gpu::render_graph::transient_pool(this auto& self) -> auto& {
	return self.m_transient_pool;
}
