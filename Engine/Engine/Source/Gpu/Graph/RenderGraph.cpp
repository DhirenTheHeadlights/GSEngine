module gse.gpu:render_graph_impl;

import gse.assert;
import gse.concurrency;
import gse.containers;
import gse.core;
import gse.diag;
import gse.gpu_backend;
import gse.log;
import gse.math;
import gse.meta;
import gse.time;
import std;

import :command_contract;
import :device;
import :frame;
import :frame_output;
import :graph_channel;
import :image;
import :render_graph;
import :swap_chain;
import :transient_pool;

namespace gse::gpu {
	constexpr pipeline_statistic_flags profile_stats_flags{ pipeline_statistic_flag::input_assembly_vertices,
		pipeline_statistic_flag::input_assembly_primitives, pipeline_statistic_flag::clipping_invocations,
		pipeline_statistic_flag::fragment_shader_invocations };

	auto record_round_trace_id(const std::size_t round_index) -> id {
		switch (round_index) {
			case 0: return trace_id<"render_graph::record_round0">();
			case 1: return trace_id<"render_graph::record_round1">();
			case 2: return trace_id<"render_graph::record_round2">();
			case 3: return trace_id<"render_graph::record_round3">();
			default: return trace_id<"render_graph::record_round_tail">();
		}
	}

	auto resolve_extensions(
		std::span<render_pass_data> passes
	) -> void;
}

auto gse::gpu::resolve_extensions(const std::span<render_pass_data> passes) -> void {
	for (auto& extension : passes) {
		for (const auto extended : extension.extends) {
			extension.after_passes.push_back(extended);
			for (auto& consumer : passes) {
				if (&consumer != &extension && !std::ranges::contains(consumer.extends, extended) && std::ranges::contains(consumer.after_passes, extended)) {
					consumer.after_passes.push_back(extension.pass_type);
				}
			}
		}
	}
}

int gse::gpu::render_graph::s_live_count = 0;

gse::gpu::render_graph::~render_graph() {
	release_output();
	--s_live_count;
}

gse::gpu::render_graph::render_graph(device& device, frame& frame)
	: m_device(std::addressof(device)), m_frame(std::addressof(frame)), m_transient_pool(device) {
	assert(
		s_live_count++ == 0,
		"gpu::render_graph is one-per-frame: it allocates every pass command buffer from the device's worker pools"
	);
	m_timestamp_period_per_tick = nanoseconds(static_cast<double>(device.timestamp_period()));
	for (auto& q : m_queue_states) {
		q.timeline = queue_timeline<gpu::device>::create(device);
	}
	m_output = default_output();
	if (swap_chain* swapchain = frame.swapchain()) {
		swapchain->on_recreate([this] {
			if (std::holds_alternative<present_output>(m_output)) {
				resize_surface();
			}
		});
		resize_surface();
	}
}

auto gse::gpu::render_graph::create_framebuffer_image(const framebuffer_image_desc& desc, const std::string_view tag) -> image {
	const auto ext = allocated_extent();
	if (ext.x() == 0 || ext.y() == 0) {
		return {};
	}
	auto img = m_device->create_image(
		image_desc{
			.size = ext,
			.format = desc.format,
			.usage = desc.usage,
		},
		tag
	);
	transition_image_to(*m_device, img);
	return img;
}

auto gse::gpu::render_graph::screen_allocated(const image* img) const -> bool {
	if (img == nullptr) {
		return false;
	}
	if (img == std::addressof(m_depth)) {
		return true;
	}
	std::shared_lock lock(m_framebuffer_images_mutex);
	return std::ranges::any_of(
		std::views::values(m_framebuffer_images),
		[img](const auto& slot) {
			return slot && std::addressof(slot->img) == img;
		}
	);
}

auto gse::gpu::render_graph::resize_surface() -> void {
	const auto target = allocated_extent();
	const vec3u target_extent{ target, 1u };
	const auto begin = system_clock::now<time_t<double, seconds>>();
	if (!m_depth.handle() || m_depth.extent() != target_extent) {
		m_depth = create_framebuffer_image(
			{
				.format = image_format::d32_sfloat,
				.usage = { image_flag::depth_attachment, image_flag::sampled },
				.aspects = image_aspect_flag::depth,
			},
			"surface.depth"
		);
	}
	const auto depth_done = system_clock::now<time_t<double, seconds>>();
	std::size_t recreated = 0;
	std::size_t registered = 0;
	{
		std::unique_lock lock(m_framebuffer_images_mutex);
		for (auto& [name, slot] : m_framebuffer_images) {
			if (slot->img.handle() && slot->img.extent() == target_extent) {
				continue;
			}
			slot->img = create_framebuffer_image(slot->desc, name.tag());
			++recreated;
		}
		registered = m_framebuffer_images.size();
	}
	const auto images_done = system_clock::now<time_t<double, seconds>>();
	std::vector<resize_callback> callbacks;
	{
		std::scoped_lock lock(m_resize_callbacks_mutex);
		callbacks = m_resize_callbacks;
	}
	for (const auto& callback : callbacks) {
		callback();
	}
	const auto callbacks_done = system_clock::now<time_t<double, seconds>>();
	log::println(
		log::category::render,
		"[render_graph] resize_surface: extent={}x{} allocated={}x{} depth={:.2f:ms} images={}/{} {:.2f:ms} callbacks={} {:.2f:ms}",
		extent().x(),
		extent().y(),
		target.x(),
		target.y(),
		depth_done - begin,
		recreated,
		registered,
		images_done - depth_done,
		callbacks.size(),
		callbacks_done - images_done
	);
}

auto gse::gpu::render_graph::default_output() const -> frame_output {
	if (swap_chain* swapchain = m_frame->swapchain()) {
		return present_output{
			.swapchain = swapchain,
			.owner = m_frame,
		};
	}
	return no_output{};
}

auto gse::gpu::render_graph::release_output() -> void {
	if (auto* offscreen = std::get_if<offscreen_output>(&m_output)) {
		destroy_offscreen_output(*m_device, *offscreen);
	}
	m_output = default_output();
}

auto gse::gpu::render_graph::set_offscreen_output(const offscreen_output_desc& desc) -> std::expected<void, std::string> {
	m_device->wait_idle();
	release_output();
	auto output = create_offscreen_output(*m_device, desc);
	if (output) {
		m_output = std::move(*output);
	}
	resize_surface();
	if (!output) {
		return std::unexpected(output.error());
	}
	return {};
}

auto gse::gpu::render_graph::clear_offscreen_output() -> void {
	if (!std::holds_alternative<offscreen_output>(m_output)) {
		return;
	}
	m_device->wait_idle();
	release_output();
	resize_surface();
}

auto gse::gpu::render_graph::has_output() const -> bool {
	return !std::holds_alternative<no_output>(m_output);
}

auto gse::gpu::render_graph::output_ready() const -> bool {
	const auto* offscreen = std::get_if<offscreen_output>(&m_output);
	if (!offscreen || !offscreen->exportable()) {
		return true;
	}
	const std::uint64_t next = offscreen->frame_number() + 1;
	const std::uint64_t slots = offscreen->images.size();
	return next <= slots || m_device->semaphore_counter_value(offscreen->timelines.consumed) >= next - slots;
}

auto gse::gpu::render_graph::wait_output_ready(const time timeout) const -> bool {
	if (output_ready()) {
		return true;
	}
	const auto& offscreen = std::get<offscreen_output>(m_output);
	const std::uint64_t next = offscreen.frame_number() + 1;
	return m_device->wait_semaphore_for(offscreen.timelines.consumed, next - offscreen.images.size(), timeout);
}

auto gse::gpu::render_graph::claim_output() -> bool {
	auto* offscreen = std::get_if<offscreen_output>(&m_output);
	if (!offscreen || !offscreen->exportable()) {
		return true;
	}
	offscreen->withheld = !output_ready();
	if (!offscreen->withheld) {
		++offscreen->published;
	}
	return !offscreen->withheld;
}

auto gse::gpu::render_graph::exported_output() const -> std::optional<gpu::exported_output> {
	const auto* offscreen = std::get_if<offscreen_output>(&m_output);
	if (!offscreen || !offscreen->exportable()) {
		return std::nullopt;
	}
	return offscreen->exported();
}

auto gse::gpu::render_graph::on_resize(resize_callback callback) -> void {
	std::scoped_lock lock(m_resize_callbacks_mutex);
	m_resize_callbacks.push_back(std::move(callback));
}

auto gse::gpu::render_graph::register_framebuffer_image(const id name, const framebuffer_image_desc& desc) -> const image& {
	{
		std::shared_lock lock(m_framebuffer_images_mutex);
		if (const auto it = m_framebuffer_images.find(name); it != m_framebuffer_images.end()) {
			return it->second->img;
		}
	}
	std::unique_lock lock(m_framebuffer_images_mutex);
	auto& slot = m_framebuffer_images[name];
	if (!slot) {
		slot = std::make_unique<registered_image>(registered_image{
			.desc = desc,
			.img = create_framebuffer_image(desc, name.tag()),
		});
	}
	return slot->img;
}

auto gse::gpu::render_graph::create_readback_channel(const std::size_t size, const std::string_view tag, const readback_gate gate, const queue_type queue) const -> readback_channel {
	return readback_channel(*m_device, *m_frame, size, tag, gate, queue);
}

auto gse::gpu::render_graph::create_upload_channel(const buffer_desc& desc, const std::string_view tag) const -> upload_channel {
	return upload_channel(*m_device, *m_frame, desc, tag);
}

auto gse::gpu::render_graph::reset_pending_submits() -> void {
	m_pending = {};
}

auto gse::gpu::render_graph::take_aux_submissions() -> std::vector<queue_submission> {
	return std::move(m_pending.aux_submissions);
}

auto gse::gpu::render_graph::take_graphics_extra_waits() -> std::vector<semaphore_submit_info> {
	return std::move(m_pending.graphics_extra_waits);
}

auto gse::gpu::render_graph::add_graphics_signal(semaphore_submit_info signal) -> void {
	m_pending.graphics_extra_signals.push_back(signal);
}

auto gse::gpu::render_graph::add_graphics_wait(semaphore_submit_info wait) -> void {
	m_pending.graphics_extra_waits.push_back(wait);
}

auto gse::gpu::render_graph::take_graphics_extra_signals() -> std::vector<semaphore_submit_info> {
	return std::move(m_pending.graphics_extra_signals);
}

auto gse::gpu::render_graph::take_graphics_buffers() -> std::vector<command_buffer_handle> {
	return std::move(m_pending.graphics_buffers);
}

auto gse::gpu::render_graph::take_graphics_leading_buffers() -> std::vector<command_buffer_handle> {
	return std::move(m_pending.graphics_leading_buffers);
}

auto gse::gpu::render_graph::set_gpu_timestamps_enabled(const bool enabled) -> void {
	m_gpu_timestamps_enabled.store(enabled, std::memory_order_relaxed);
}

auto gse::gpu::render_graph::set_gpu_pipeline_stats_enabled(const bool enabled) -> void {
	m_gpu_pipeline_stats_enabled.store(enabled, std::memory_order_relaxed);
}

auto gse::gpu::render_graph::set_gpu_intra_pass_marks_enabled(const bool enabled) -> void {
	m_gpu_intra_pass_marks_enabled.store(enabled, std::memory_order_relaxed);
}

auto gse::gpu::render_graph::set_log_render_graph(const bool enabled) -> void {
	m_log_render_graph.store(enabled, std::memory_order_relaxed);
}

auto gse::gpu::render_graph::profile_key(const std::uint64_t frame, const queue_type queue, const std::uint32_t index) -> std::uint64_t {
	return (frame << 16) | (static_cast<std::uint64_t>(queue) << 14) | index;
}

auto gse::gpu::render_graph::set_output_clear(const color_clear value, const load_op op) -> void {
	m_output_clear = value;
	m_output_load = op;
}

auto gse::gpu::render_graph::ensure_profile_pools(gpu_profile_slot& slot, const bool allow_stats, const std::uint32_t mark_capacity) const -> void {
	if (slot.timestamp_pool && slot.mark_capacity != mark_capacity) {
		m_device->retire(slot.timestamp_pool);
		slot.timestamp_pool = {};
	}
	if (!slot.timestamp_pool) {
		slot.timestamp_pool = m_device->create_timestamp_query_pool(mark_query_base + mark_capacity);
		slot.mark_capacity = mark_capacity;
		slot.marks.resize(mark_capacity);
		slot.mark_order.resize(mark_capacity);
	}
	if (allow_stats && !slot.stats_pool) {
		slot.stats_pool = m_device->create_pipeline_stats_query_pool(max_profiled_passes, profile_stats_flags);
	}
}

auto gse::gpu::render_graph::open_perf_frame() -> perf_frame {
	const auto session = gpu_profile::info();
	if (session.status != gpu_profile::session_status::running) {
		return {};
	}

	if (session.generation != m_perf_session_generation) {
		m_perf_session_generation = session.generation;
		m_perf_metric_ids.clear();
		m_perf_sample_times.clear();
		m_perf_sample_values.clear();
		profile::set_gpu_metric_names(session.metrics);
	}

	const auto gpu_now = gpu_profile::gpu_timestamp();
	if (!gpu_now) {
		return {};
	}
	const auto sampler_to_cpu = time_t<double>(system_clock::now<trace::tick_step>()) - time_t<double>(*gpu_now);

	const auto decoded = gpu_profile::decode();
	m_perf_sample_times.insert(m_perf_sample_times.end(), decoded.times.begin(), decoded.times.end());
	m_perf_sample_values.insert(m_perf_sample_values.end(), decoded.values.begin(), decoded.values.end());
	m_perf_read_floor.reset();

	return {
		.samples = {
			.times = m_perf_sample_times,
			.values = m_perf_sample_values,
		},
		.metrics = session.metrics,
		.sampler_to_cpu = sampler_to_cpu,
		.interval = time_t<double>(session.sampling_interval),
		.active = true,
	};
}

auto gse::gpu::render_graph::prune_perf_samples() -> void {
	if (!m_perf_read_floor) {
		m_perf_sample_times.clear();
		m_perf_sample_values.clear();
		return;
	}
	const auto floor = *m_perf_read_floor;
	const auto kept_from = std::ranges::lower_bound(m_perf_sample_times, floor, {}, [](const time_t<std::uint64_t> stamp) {
		return time_t<double>(stamp);
	});
	const auto dropped = static_cast<std::size_t>(kept_from - m_perf_sample_times.begin());
	if (dropped == 0) {
		return;
	}
	const auto metric_count = m_perf_sample_values.size() / m_perf_sample_times.size();
	m_perf_sample_times.erase(m_perf_sample_times.begin(), kept_from);
	m_perf_sample_values.erase(m_perf_sample_values.begin(), m_perf_sample_values.begin() + static_cast<std::ptrdiff_t>(dropped * metric_count));
}

auto gse::gpu::render_graph::ingest_perf_metrics(const perf_frame& perf, const id row_id, const time_t<double> start, const time_t<double> end) -> void {
	if (!perf.active) {
		return;
	}
	const auto sampler_start = start - perf.sampler_to_cpu;
	m_perf_read_floor = m_perf_read_floor ? std::min(*m_perf_read_floor, sampler_start) : sampler_start;
	if (end - start < perf.interval * 2.0) {
		return;
	}

	const auto in_sampler_domain = [](const time_t<std::uint64_t> stamp) {
		return time_t<double>(stamp);
	};
	const auto first = std::ranges::lower_bound(perf.samples.times, start - perf.sampler_to_cpu, {}, in_sampler_domain);
	const auto last = std::ranges::lower_bound(perf.samples.times, end - perf.sampler_to_cpu, {}, in_sampler_domain);
	const auto count = static_cast<std::size_t>(last - first);
	if (count == 0) {
		return;
	}

	const auto metric_count = perf.metrics.size();
	const auto base = static_cast<std::size_t>(first - perf.samples.times.begin()) * metric_count;

	m_perf_metric_means.assign(metric_count, 0.0);
	m_perf_metric_counts.assign(metric_count, 0);
	for (std::size_t s = 0; s < count; ++s) {
		const auto sampled = perf.samples.values.subspan(base + s * metric_count, metric_count);
		for (std::size_t m = 0; m < metric_count; ++m) {
			if (!std::isfinite(sampled[m])) {
				continue;
			}
			m_perf_metric_means[m] += sampled[m];
			++m_perf_metric_counts[m];
		}
	}

	std::size_t contributing = 0;
	for (std::size_t m = 0; m < metric_count; ++m) {
		const auto valid = m_perf_metric_counts[m];
		m_perf_metric_means[m] = valid > 0 ? m_perf_metric_means[m] / static_cast<double>(valid) : 0.0;
		contributing = std::max(contributing, valid);
	}
	if (contributing == 0) {
		return;
	}

	auto cached = m_perf_metric_ids.find(row_id);
	if (cached == m_perf_metric_ids.end()) {
		const auto row_name = std::string(row_id.tag());
		std::vector<id> metric_ids;
		metric_ids.reserve(metric_count);
		for (const auto& metric : perf.metrics) {
			metric_ids.push_back(find_or_generate_id(row_name + ":" + metric));
		}
		cached = m_perf_metric_ids.emplace(row_id, std::move(metric_ids)).first;
	}

	for (std::size_t m = 0; m < metric_count; ++m) {
		trace::counter_at(
			cached->second[m],
			m_perf_metric_means[m],
			trace::gpu_stats_virtual_tid,
			time_t<std::uint64_t>(start)
		);
	}

	profile::ingest_gpu_metrics(row_id, m_perf_metric_means, contributing);
}

auto gse::gpu::render_graph::read_profile_slot(gpu_profile_slot& slot, const perf_frame& perf) -> void {
	if (!slot.results_valid || slot.pass_count == 0) {
		return;
	}

	const std::uint32_t timestamp_count = slot.pass_count * 2 + 1;
	const auto [ts_status, timestamps] =
		m_device->query_pool_results(slot.timestamp_pool, 0, timestamp_count, sizeof(std::uint64_t));

	if (ts_status != query_status::success) {
		slot.results_valid = false;
		return;
	}

	const auto period = m_timestamp_period_per_tick;
	const auto mask = slot.calibration ? slot.calibration->valid_bits_mask : ~std::uint64_t{ 0 };
	const auto calibrated_cpu_ref = slot.calibration
		? system_clock::from_query_performance_counter(slot.calibration->host_ticks)
		: time_t<double>{};
	const auto calibrated_gpu_ref = slot.calibration ? slot.calibration->gpu_ticks & mask : 0;
	const auto query_ref_delta = ((timestamps[0] & mask) - calibrated_gpu_ref) & mask;
	const auto calibrated_query_ref = calibrated_cpu_ref + static_cast<double>(query_ref_delta) * period;
	const bool aligned = slot.calibration && calibrated_query_ref + milliseconds(1.0) >= time_t<double>(slot.recorded_at);
	if (slot.calibration && !aligned) {
		static std::atomic<std::uint32_t> reported{ 0 };
		const auto count = reported.fetch_add(1, std::memory_order_relaxed) + 1;
		if (count <= 3 || (count & (count - 1)) == 0) {
			log::println(
				log::level::warning,
				log::category::render,
				"GPU timestamp calibration places query 0 {:.3f:ms} before command recording (frame {}, occurrence {}); suppressing aligned GPU spans for this slot",
				time_t<double>(slot.recorded_at) - calibrated_query_ref,
				slot.frame_counter,
				count
			);
		}
	}
	const auto stamp_to_cpu = [&](const std::uint64_t ticks) {
		return calibrated_cpu_ref + static_cast<double>(((ticks & mask) - calibrated_gpu_ref) & mask) * period;
	};
	const auto span_between = [&](const std::uint64_t start, const std::uint64_t end) -> std::optional<time_t<double>> {
		if (!slot.calibration && end < start) {
			return std::nullopt;
		}
		return static_cast<double>(((end & mask) - (start & mask)) & mask) * period;
	};

	static constexpr std::array<std::uint32_t, queue_type_count> queue_tids{
		trace::gpu_virtual_tid,
		trace::gpu_compute_virtual_tid,
		trace::gpu_video_encode_virtual_tid,
	};

	for (std::uint32_t i = 0; i < slot.pass_count; ++i) {
		const auto span = span_between(timestamps[1 + i * 2], timestamps[2 + i * 2]);
		if (!span) {
			continue;
		}
		const auto gpu_id = slot.pass_types[i];
		profile::ingest_gpu_sample(gpu_id, *span);
		if (!aligned) {
			continue;
		}
		const auto start = stamp_to_cpu(timestamps[1 + i * 2]);
		if (start < time_t<double>{}) {
			continue;
		}
		const auto end = start + *span;
		const auto queue = slot.pass_queues[i];
		const auto key = profile_key(slot.frame_counter, queue, i);
		const auto tid = queue_tids[static_cast<std::size_t>(queue)];

		trace::begin_async_at(gpu_id, key, tid, time_t<std::uint64_t>(start));
		trace::end_async_at(gpu_id, key, tid, time_t<std::uint64_t>(end));
		ingest_perf_metrics(perf, gpu_id, start, end);
	}

	static_assert(queue_type_count == profile::gpu_queue_names.size());
	const auto since_reference = [&](const std::uint64_t ticks) {
		return profile::sample_time(static_cast<double>(((ticks & mask) - (timestamps[0] & mask)) & mask) * period);
	};
	std::array<std::pair<profile::sample_time, profile::sample_time>, max_profiled_passes> intervals;
	for (std::uint32_t q = 0; q < queue_type_count; ++q) {
		std::size_t count = 0;
		for (std::uint32_t i = 0; i < slot.pass_count; ++i) {
			if (static_cast<std::uint32_t>(slot.pass_queues[i]) != q) {
				continue;
			}
			const auto begin = since_reference(timestamps[1 + i * 2]);
			const auto finish = since_reference(timestamps[2 + i * 2]);
			if (finish < begin) {
				continue;
			}
			intervals[count++] = { begin, finish };
		}
		if (count == 0) {
			continue;
		}
		const auto used = std::span(intervals).first(count);
		std::ranges::sort(used, {}, &std::pair<profile::sample_time, profile::sample_time>::first);
		auto busy = profile::sample_time{};
		auto [run_begin, run_end] = used.front();
		for (const auto& [begin, finish] : used.subspan(1)) {
			if (begin > run_end) {
				busy += run_end - run_begin;
				run_begin = begin;
			}
			run_end = std::max(run_end, finish);
		}
		busy += run_end - run_begin;
		profile::ingest_gpu_queue_frame(q, busy, run_end - used.front().first);
	}

	if (slot.mark_count > 0) {
		const auto [mark_status, mark_times] =
			m_device->query_pool_results(slot.timestamp_pool, mark_query_base, slot.mark_count, sizeof(std::uint64_t));

		if (mark_status == query_status::success) {
			const auto order = std::span(slot.mark_order).first(slot.mark_count);
			std::iota(order.begin(), order.end(), 0u);
			std::ranges::sort(order, [&](const std::uint32_t a, const std::uint32_t b) {
				const auto& ma = slot.marks[a];
				const auto& mb = slot.marks[b];
				return ma.pass_slot != mb.pass_slot ? ma.pass_slot < mb.pass_slot : ma.query < mb.query;
			});

			for (std::size_t k = 0; k < order.size(); ++k) {
				const auto index = order[k];
				const auto& m = slot.marks[index];
				const bool last_in_pass = k + 1 == order.size() || slot.marks[order[k + 1]].pass_slot != m.pass_slot;
				const auto end_ticks = last_in_pass ? timestamps[2 + m.pass_slot * 2] : mark_times[order[k + 1]];
				const auto span = span_between(mark_times[index], end_ticks);
				if (!span) {
					continue;
				}
				profile::ingest_gpu_sample(m.label, *span);
				if (!aligned) {
					continue;
				}
				const auto start = stamp_to_cpu(mark_times[index]);
				if (start < time_t<double>{}) {
					continue;
				}
				const auto end = start + *span;
				const auto queue = slot.pass_queues[m.pass_slot];
				const auto key = profile_key(slot.frame_counter, queue, max_profiled_passes + index);
				const auto tid = queue_tids[static_cast<std::size_t>(queue)];

				trace::begin_async_at(m.label, key, tid, time_t<std::uint64_t>(start));
				trace::end_async_at(m.label, key, tid, time_t<std::uint64_t>(end));
				ingest_perf_metrics(perf, m.label, start, end);
			}
		}
	}

	if (slot.stats_issued && aligned) {
		const auto [stats_status, stats] =
			m_device->query_pool_results(slot.stats_pool, 0, slot.pass_count, sizeof(std::uint64_t) * stats_per_pass);

		if (stats_status == query_status::success) {
			static constexpr std::array<const char*, stats_per_pass> labels{ ":ia_verts",
				":ia_prims",
				":clip_invocs",
				":fs_invocs" };
			for (std::uint32_t i = 0; i < slot.pass_count; ++i) {
				const auto start = stamp_to_cpu(timestamps[1 + i * 2]);
				if (start < time_t<double>{}) {
					continue;
				}
				auto cache_it = m_stat_ids.find(slot.pass_types[i]);
				if (cache_it == m_stat_ids.end()) {
					const auto pass_name = std::string(slot.pass_types[i].tag());
					std::array<id, stats_per_pass> ids;
					for (std::uint32_t s = 0; s < stats_per_pass; ++s) {
						ids[s] = find_or_generate_id(pass_name + labels[s]);
					}
					cache_it = m_stat_ids.emplace(slot.pass_types[i], ids).first;
				}
				const auto& stat_ids = cache_it->second;
				for (std::uint32_t s = 0; s < stats_per_pass; ++s) {
					trace::counter_at(
						stat_ids[s],
						static_cast<double>(stats[i * stats_per_pass + s]),
						trace::gpu_stats_virtual_tid,
						time_t<std::uint64_t>(start)
					);
				}
			}
		}
	}

	slot.results_valid = false;
}

auto gse::gpu::render_graph::current_frame() const -> std::uint32_t {
	return m_frame->current_frame();
}

auto gse::gpu::render_graph::current_target() const -> image_ref {
	return std::visit(
		[](const auto& output) {
			return output.target();
		},
		m_output
	);
}

auto gse::gpu::render_graph::target_live(const id window) const -> bool {
	if (!window.exists()) {
		return std::visit(
			[](const auto& output) {
				return output.live();
			},
			m_output
		);
	}
	const present_target* t = m_frame->target(window);
	return t != nullptr && t->acquired;
}

auto gse::gpu::render_graph::extent() const -> vec2u {
	return std::visit(
		[](const auto& output) {
			return output.extent();
		},
		m_output
	);
}

auto gse::gpu::render_graph::extent(const id window) const -> vec2u {
	if (!window.exists()) {
		return extent();
	}
	const present_target* t = m_frame->target(window);
	return t && t->swapchain ? t->swapchain->extent() : vec2u{};
}

auto gse::gpu::render_graph::allocated_extent() const -> vec2u {
	const auto bucketed = screen_allocation_for(extent());
	const auto* present = std::get_if<present_output>(&m_output);
	if (present == nullptr || present->swapchain == nullptr || bucketed.x() == 0 || bucketed.y() == 0) {
		return bucketed;
	}
	const auto swapchain = present->swapchain->allocated();
	return vec2u{ std::max(bucketed.x(), swapchain.x()), std::max(bucketed.y(), swapchain.y()) };
}

auto gse::gpu::render_graph::screen_uv_scale() const -> vec2f {
	return screen_uv_scale_for(extent(), allocated_extent());
}

auto gse::gpu::render_graph::screen_uv_max() const -> vec2f {
	return screen_uv_max_for(extent(), allocated_extent());
}

auto gse::gpu::render_graph::frame_in_progress() const -> bool {
	return m_frame->frame_in_progress();
}

auto gse::gpu::render_graph::log_pass_graph(const std::span<const render_pass_data> passes) -> void {
	if (!m_log_render_graph.load(std::memory_order_relaxed) || !m_graph_report.tick()) {
		return;
	}

	std::unordered_map<std::uint64_t, id> target_of;
	{
		std::shared_lock lock(m_framebuffer_images_mutex);
		for (const auto& [name, reg] : m_framebuffer_images) {
			if (reg->img.handle()) {
				target_of.emplace(std::bit_cast<std::uint64_t>(reg->img.handle()), name);
			}
		}
	}

	std::string report = std::format(
		"[graph] {} passes, {} registered targets",
		passes.size(),
		target_of.size()
	);

	std::string line;

	const auto describe = [&](const std::vector<resource_usage>& list) {
		line.clear();
		std::size_t foreign = 0;
		for (const auto& u : list) {
			if (const auto it = target_of.find(u.resource.id); it != target_of.end()) {
				if (!line.empty()) {
					line += ' ';
				}
				line += it->second.tag();
			}
			else {
				++foreign;
			}
		}
		if (foreign != 0) {
			line += std::format("{}(+{} non-target)", line.empty() ? "" : " ", foreign);
		}
		if (line.empty()) {
			line = "-";
		}
		return line;
	};

	std::string outputs;

	const auto describe_outputs = [&](const render_pass_data& p) {
		outputs.clear();
		for (const auto& c : p.color_outputs) {
			if (!outputs.empty()) {
				outputs += ' ';
			}
			const auto* name = c.is_swapchain ? "swapchain" : c.custom_target != nullptr ? "custom" : "transient";
			outputs += std::format("{}:{}", name, enum_to_string(c.op));
		}
		if (p.depth_output) {
			outputs += std::format(
				"{}depth-{}:{}",
				outputs.empty() ? "" : " ",
				p.depth_output->is_swapchain ? "swapchain" : "custom",
				enum_to_string(p.depth_output->op)
			);
		}
		if (outputs.empty()) {
			outputs = "-";
		}
		return outputs;
	};

	std::vector<std::string> entries;
	entries.reserve(passes.size());

	for (const auto& p : passes) {
		const bool presents = std::ranges::any_of(p.color_outputs, [](const color_output_info& c) { return c.is_swapchain; });
		const auto reads = describe(p.reads);
		const auto writes = describe(p.writes);
		const auto attachments = describe_outputs(p);
		entries.push_back(std::format(
			"\n[graph]   {}{}\n            reads:  {}\n            writes: {}\n            outputs: {}",
			p.pass_name,
			presents ? "  [SWAPCHAIN]" : "",
			reads,
			writes,
			attachments
		));
	}

	std::ranges::sort(entries);
	for (const auto& entry : entries) {
		report += entry;
	}

	const std::size_t report_hash = std::hash<std::string_view>{}(report);
	if (report_hash == m_graph_report_hash) {
		return;
	}
	m_graph_report_hash = report_hash;

	log::println(log::level::info, log::category::general, "{}", report);
	log::flush();
}

auto gse::gpu::render_graph::execute(frame_request_drain drain) -> void {
	if (!m_frame->frame_in_progress()) {
		return;
	}

	const auto frame_idx = m_frame->current_frame();
	const auto graphics_family = m_device->queue_family(queue_type::graphics);
	std::array<bool, queue_type_count> queue_distinct{};
	for (std::size_t qi = 0; qi < queue_type_count; ++qi) {
		queue_distinct[qi] = m_device->queue_family(static_cast<queue_type>(qi)) != graphics_family;
	}
	queue_distinct[static_cast<std::size_t>(queue_type::graphics)] = true;

	auto effective_queue = [&](const queue_type requested) -> queue_type {
		return queue_distinct[static_cast<std::size_t>(requested)] ? requested : queue_type::graphics;
	};

	const auto output_extent = extent();
	const image* output_target = std::visit(
		[](const auto& output) {
			return output.color_target();
		},
		m_output
	);

	if (const auto* offscreen = std::get_if<offscreen_output>(&m_output); offscreen && offscreen->exportable() && !offscreen->withheld) {
		const std::uint64_t number = offscreen->frame_number();
		const std::uint64_t slots = offscreen->images.size();
		if (number > slots) {
			m_pending.graphics_extra_waits.push_back({
				.semaphore = offscreen->timelines.consumed,
				.value = number - slots,
				.stages = pipeline_stage_flag::all_commands,
			});
		}
		m_pending.graphics_extra_signals.push_back({
			.semaphore = offscreen->timelines.produced,
			.value = number,
			.stages = pipeline_stage_flag::all_commands,
		});
	}

	const bool timestamps_enabled = m_gpu_timestamps_enabled.load(std::memory_order_relaxed);
	const bool stats_enabled = m_gpu_pipeline_stats_enabled.load(std::memory_order_relaxed);
	const bool marks_enabled = timestamps_enabled && m_gpu_intra_pass_marks_enabled.load(std::memory_order_relaxed);
	if (!marks_enabled) {
		m_mark_capacity = 0;
	}
	else if (m_mark_capacity == 0) {
		m_mark_capacity = initial_mark_capacity;
	}

	if (m_frames_submitted >= per_frame_resource<gpu_profile_slot>::frames_in_flight) {
		trace::scope_guard _{ trace_id<"render_graph::read_profile_slots">() };
		const auto perf = open_perf_frame();
		for (auto& slots : m_profile_slots) {
			read_profile_slot(slots[frame_idx], perf);
		}
		if (perf.active) {
			prune_perf_samples();
		}
	}

	auto _ = make_scope_exit([this] {
		++m_frames_submitted;
	});

	auto reset_slot = [](gpu_profile_slot& s) {
		s.pass_types.resize(max_profiled_passes);
		s.pass_queues.resize(max_profiled_passes);
		s.pass_count = 0;
		s.mark_count = 0;
		s.stats_issued = false;
		s.calibration.reset();
		s.results_valid = false;
	};
	for (auto& slots : m_profile_slots) {
		reset_slot(slots[frame_idx]);
	}

	if (timestamps_enabled) {
		for (std::size_t qi = 0; qi < queue_type_count; ++qi) {
			const bool with_stats = qi == static_cast<std::size_t>(queue_type::graphics) && stats_enabled;
			ensure_profile_pools(m_profile_slots[qi][frame_idx], with_stats, m_mark_capacity);
		}
	}

	auto swapchain_of = [&](const color_output_info& info) -> const present_target* {
		const present_target* t = info.window.exists() ? m_frame->target(info.window) : std::addressof(m_frame->targets().front());
		assert(t == nullptr || t->swapchain != nullptr, "a pass with no explicit color target needs a swapchain; give it a target on a headless frame");
		return t && t->acquired ? t : nullptr;
	};

	auto resolve_color_target = [&](const color_output_info& info) -> const image* {
		if (info.transient_target) {
			return m_transient_pool.resolve_image(info.transient_target);
		}
		if (info.custom_target) {
			return info.custom_target;
		}
		if (info.window.exists()) {
			return nullptr;
		}
		return output_target;
	};

	auto resolve_depth_target = [&](const depth_output_info& info) -> const image* {
		if (info.transient_target) {
			return m_transient_pool.resolve_image(info.transient_target);
		}
		if (info.custom_target) {
			return info.custom_target;
		}
		return nullptr;
	};

	auto passes = drain.drain_passes();
	const auto keep_usage_lists = make_scope_exit([&] {
		for (auto& pass : passes) {
			for (auto* list : { std::addressof(pass.reads), std::addressof(pass.writes) }) {
				list->clear();
				m_usage_lists.push_back(std::move(*list));
			}
		}
	});
	std::size_t widest_usage_list = 0;
	for (const auto& kept : m_usage_lists) {
		widest_usage_list = std::max(widest_usage_list, kept.capacity());
	}
	auto lend_usage_lists = [&](const std::size_t first) {
		for (auto& pass : passes | std::views::drop(first)) {
			for (auto* list : { std::addressof(pass.reads), std::addressof(pass.writes) }) {
				if (!m_usage_lists.empty()) {
					*list = std::move(m_usage_lists.back());
					m_usage_lists.pop_back();
				}
				list->reserve(widest_usage_list);
			}
		}
	};
	resolve_extensions(passes);
	auto transient_images = drain.drain_images();
	auto transient_buffers = drain.drain_buffers();

	{
		std::vector<id> pass_kind_order;
		pass_kind_order.reserve(passes.size());
		for (const auto& p : passes) {
			pass_kind_order.push_back(p.pass_type);
		}
		m_transient_pool.plan(frame_idx, transient_images, transient_buffers, pass_kind_order);
	}

	auto pass_queue = [&](const std::size_t pi) -> queue_type {
		return effective_queue(passes[pi].queue);
	};

	std::vector<command_buffer_handle> pass_bodies;
	std::array<std::atomic<std::uint32_t>, queue_type_count> profile_next_slot{};
	std::array<std::atomic<std::uint32_t>, queue_type_count> profile_next_mark{};
	std::array<std::atomic<bool>, queue_type_count> profile_stats_issued{};

	auto record_range = [&](const std::size_t start, const std::size_t end, const id round_id) {
		task::parallel_invoke_range(
			start,
			end,
			[&](std::size_t pi) {
				auto& pass = passes[pi];
				const auto queue = pass_queue(pi);
				const bool is_graphics_pass = !pass.color_outputs.empty() || pass.depth_output;

				const auto worker_idx = task::current_worker();
				assert(worker_idx.has_value(), "graph::record_parallel: thread has no arena slot");
				command_buffer_handle body{};
				{
					trace::scope_guard _{ trace_id<"record_pass::acquire">() };
					body = m_device->acquire_worker_command_buffer(queue, *worker_idx, frame_idx);
				}
				assert(static_cast<bool>(body), "graph::record_parallel: worker command buffer acquire failed; the device is gone");

				const auto* depth_target = pass.depth_output ? resolve_depth_target(*pass.depth_output) : nullptr;

				std::vector<const image*> color_targets;
				color_targets.reserve(pass.color_outputs.size());
				for (const auto& info : pass.color_outputs) {
					color_targets.push_back(resolve_color_target(info));
				}

				std::vector<rendering_attachment_info> color_attachments;
				color_attachments.reserve(pass.color_outputs.size());
				std::optional<rendering_attachment_info> depth_att;
				vec2u pass_extent = output_extent;
				bool extent_set = false;
				for (std::size_t ci = 0; ci < pass.color_outputs.size(); ++ci) {
					const auto* color_target = color_targets[ci];
					handle<image_view> color_view;
					if (color_target) {
						color_view = color_target->view();
						if (!extent_set) {
							const auto ext = color_target->extent();
							pass_extent = screen_allocated(color_target) ? extent() : vec2u{ ext.x(), ext.y() };
							extent_set = true;
						}
					}
					else if (const present_target* t = swapchain_of(pass.color_outputs[ci])) {
						color_view = t->swapchain->image_view(t->image_index);
						if (!extent_set) {
							pass_extent = t->swapchain->extent();
							extent_set = true;
						}
					}
					color_attachments.push_back(
						rendering_attachment_info{
							.image_view = color_view,
							.load = pass.color_outputs[ci].op,
							.store = store_op::store,
							.color_clear_value = pass.color_outputs[ci].clear_value,
						}
					);
				}
				if (pass.depth_output) {
					handle<image_view> depth_view;
					if (depth_target) {
						depth_view = depth_target->view();
						if (!extent_set) {
							const auto ext = depth_target->extent();
							pass_extent = screen_allocated(depth_target) ? extent() : vec2u{ ext.x(), ext.y() };
							extent_set = true;
						}
					}
					else {
						depth_view = m_depth.view();
					}
					depth_att = rendering_attachment_info{
						.image_view = depth_view,
						.load = pass.depth_output->op,
						.store = store_op::store,
						.depth_clear_value = pass.depth_output->clear_value,
					};
				}

				const auto body_cmd = m_device->recorder(body);
				trace::scope_guard _{ trace_id<"record_pass::commands">() };
				body_cmd.begin();

				const auto marker_domain = (queue == queue_type::graphics)
					? device::pass_marker_domain::graphics_queue
					: device::pass_marker_domain::compute_queue;
				const auto marker_handle = m_device->begin_pass_marker(
					body,
					marker_domain,
					{
						.frame_counter = m_frames_submitted,
						.pass_index = static_cast<std::uint32_t>(pi),
						.pass_type = pass.pass_type,
					},
					pass.pass_name
				);

				std::uint32_t profile_slot = max_profiled_passes;
				gpu_profile_slot* profile = nullptr;
				bool issue_stats = false;
				if (timestamps_enabled) {
					const auto slot = profile_next_slot[static_cast<std::size_t>(queue)].fetch_add(1, std::memory_order_relaxed);
					if (slot < max_profiled_passes) {
						profile_slot = slot;
						profile = std::addressof(m_profile_slots[static_cast<std::size_t>(queue)][frame_idx]);
						body_cmd.write_timestamp(pipeline_stage_flags{}, profile->timestamp_pool, 1 + profile_slot * 2);
						profile->pass_types[profile_slot] = pass.pass_type;
						profile->pass_queues[profile_slot] = queue;
						issue_stats = stats_enabled && is_graphics_pass && queue == queue_type::graphics;
						if (issue_stats) {
							body_cmd.begin_query(profile->stats_pool, profile_slot);
							profile_stats_issued[static_cast<std::size_t>(queue)].store(true, std::memory_order_relaxed);
						}
					}
				}

				if (is_graphics_pass) {
					body_cmd.begin_rendering(
						rendering_info{
							.render_area = rect_t<vec2i>({
								.min = vec2i{ 0, 0 },
								.max = vec2i{ static_cast<int>(pass_extent.x()), static_cast<int>(pass_extent.y()) }
							}),
							.layer_count = 1,
							.color_attachments = color_attachments,
							.depth_attachment = depth_att ? &*depth_att : nullptr,
							.secondary_command_buffers = false,
						}
					);
				}

				auto& rec_init = *pass.record_ctx_slot;
				rec_init.recorder = m_device->recorder(body);
				rec_init.pass = std::addressof(pass);
				rec_init.transient_pool = std::addressof(m_transient_pool);
				rec_init.device = m_device;
				rec_init.primary = pass.primary_pipeline;
				rec_init.touches.clear();
				rec_init.marks = {};
				if (profile != nullptr && profile->mark_capacity > 0) {
					rec_init.marks = pass_mark_cursor{
						.pool = profile->timestamp_pool,
						.marks = profile->marks.data(),
						.next = std::addressof(profile_next_mark[static_cast<std::size_t>(queue)]),
						.pass_slot = profile_slot,
						.capacity = profile->mark_capacity,
						.query_base = mark_query_base,
					};
				}
				const auto note = [&](const resource_ref ref, const pipeline_stage_flags stages, const access_flags access) {
					rec_init.touches.push_back({ ref, stages, access });
				};
				if (pass.depth_output) {
					const auto* depth_img = depth_target ? depth_target : std::addressof(m_depth);
					const auto depth_ref = resource_ref{
						.id = std::bit_cast<std::uint64_t>(depth_img->handle()),
						.type = resource_type::image,
						.aspects = image_aspect_for(depth_img->format()),
					};
					if (pass.depth_output->op == load_op::load) {
						note(
							depth_ref,
							{ pipeline_stage_flag::early_fragment_tests, pipeline_stage_flag::late_fragment_tests },
							{ access_flag::depth_stencil_attachment_read, access_flag::depth_stencil_attachment_write }
						);
					}
					else {
						note(
							depth_ref,
							pipeline_stage_flag::late_fragment_tests,
							access_flag::depth_stencil_attachment_write
						);
					}
				}
				for (std::size_t ci = 0; ci < pass.color_outputs.size(); ++ci) {
					const auto* color_img = color_targets[ci];
					if (color_img == nullptr) {
						continue;
					}
					const auto color_ref = resource_ref{
						.id = std::bit_cast<std::uint64_t>(color_img->handle()),
						.type = resource_type::image,
						.aspects = image_aspect_for(color_img->format()),
					};
					if (pass.color_outputs[ci].op == load_op::load) {
						note(
							color_ref,
							pipeline_stage_flag::color_attachment_output,
							{ access_flag::color_attachment_read, access_flag::color_attachment_write }
						);
					}
					else {
						note(
							color_ref,
							pipeline_stage_flag::color_attachment_output,
							access_flag::color_attachment_write
						);
					}
				}
				{
					trace::scope_guard _{ trace_id<"record_pass::body">() };
					pass.record_handle.resume();
				}

				if (is_graphics_pass) {
					body_cmd.end_rendering();
				}

				if (issue_stats) {
					body_cmd.end_query(profile->stats_pool, profile_slot);
				}
				if (profile != nullptr) {
					body_cmd.write_timestamp(pipeline_stage_flag::all_commands, profile->timestamp_pool, 2 + profile_slot * 2);
				}

				m_device->post_renderpass_pass_marker(body, marker_handle);
				m_device->end_pass_marker(body, marker_handle);
				body_cmd.end();

				pass_bodies[pi] = body;
			},
			round_id
		);
	};

	{
		trace::scope_guard _{ trace_id<"render_graph::record_passes">() };

		std::size_t round_index = 0;
		std::size_t round_start = 0;
		while (true) {
			pass_bodies.resize(passes.size());
			lend_usage_lists(round_start);
			record_range(round_start, passes.size(), record_round_trace_id(round_index));
			++round_index;

			auto more = drain.drain_passes();
			if (more.empty()) {
				break;
			}

			auto more_images = drain.drain_images();
			auto more_buffers = drain.drain_buffers();
			assert(
				more_images.empty(),
				"render_graph: round 2+ passes may not request new transient_image resources (option A); declare all "
				"transients before the first co_await pass(...)"
			);
			assert(
				more_buffers.empty(),
				"render_graph: round 2+ passes may not request new transient_buffer resources (option A); declare all "
				"transients before the first co_await pass(...)"
			);

			round_start = passes.size();
			passes.insert(passes.end(), std::make_move_iterator(more.begin()), std::make_move_iterator(more.end()));
		}
	}

	log_pass_graph(passes);

	if (timestamps_enabled) {
		for (std::size_t qi = 0; qi < queue_type_count; ++qi) {
			auto& slot = m_profile_slots[qi][frame_idx];
			slot.pass_count = std::min(profile_next_slot[qi].load(std::memory_order_relaxed), max_profiled_passes);
			slot.stats_issued = profile_stats_issued[qi].load(std::memory_order_relaxed);
			const auto marks_requested = profile_next_mark[qi].load(std::memory_order_relaxed);
			slot.mark_count = std::min(marks_requested, slot.mark_capacity);
			if (marks_requested > slot.mark_capacity && slot.mark_capacity > 0) {
				const auto grown = std::min(std::bit_ceil(marks_requested), max_mark_capacity);
				if (grown > m_mark_capacity) {
					m_mark_capacity = grown;
					log::println(
						log::level::info,
						log::category::render,
						"gpu profile: {} intra-pass marks requested on queue {} ({} dropped this frame); mark budget grows to {}",
						marks_requested,
						qi,
						marks_requested - slot.mark_capacity,
						grown
					);
				}
				else if (slot.mark_capacity == max_mark_capacity) {
					log::println(
						log::level::warning,
						log::category::render,
						"gpu profile: {} intra-pass marks requested on queue {} exceed the {} mark ceiling; {} dropped",
						marks_requested,
						qi,
						max_mark_capacity,
						marks_requested - slot.mark_capacity
					);
				}
			}
		}
	}

	std::array<bool, queue_type_count> queue_has_work{};
	queue_has_work[static_cast<std::size_t>(queue_type::graphics)] = true;
	for (const auto& p : passes) {
		queue_has_work[static_cast<std::size_t>(effective_queue(p.queue))] = true;
	}

	std::vector<std::size_t> sorted;
	std::size_t leading_pass_count = 0;
	std::size_t graphics_leading_end = 0;
	std::array<std::vector<command_buffer_handle>, queue_type_count> queue_submit_order;

	if (timestamps_enabled) {
		for (std::size_t qi = 0; qi < queue_type_count; ++qi) {
			if (!queue_has_work[qi]) {
				continue;
			}
			auto& slot = m_profile_slots[qi][frame_idx];
			const auto q = static_cast<queue_type>(qi);
			const bool with_stats = qi == static_cast<std::size_t>(queue_type::graphics) && stats_enabled;
			const auto profile_begin = m_device->acquire_worker_command_buffer(q, 0, frame_idx);
			const auto pcmd = m_device->recorder(profile_begin);
			pcmd.begin();
			pcmd.reset_query_pool(slot.timestamp_pool, 0, mark_query_base + slot.mark_capacity);
			if (with_stats) {
				pcmd.reset_query_pool(slot.stats_pool, 0, max_profiled_passes);
			}
			slot.calibration = m_device->calibrated_timestamp(q);
			slot.recorded_at = system_clock::now<trace::tick_step>();
			slot.frame_counter = m_frames_submitted;
			pcmd.write_timestamp(pipeline_stage_flag::all_commands, slot.timestamp_pool, 0);
			pcmd.end();
			queue_submit_order[qi].push_back(profile_begin);
		}
	}

	{
		trace::scope_guard _{ trace_id<"graph::plan">() };
		std::unordered_map<id, std::size_t> type_to_index;
		for (std::size_t i = 0; i < passes.size(); ++i) {
			type_to_index[passes[i].pass_type] = i;
		}

		enum class edge_kind : std::uint8_t {
			explicit_after,
			chain,
			write_after_read,
			both_write,
		};

		struct edge {
			std::size_t to;
			edge_kind kind;
		};

		std::vector<std::vector<edge>> adj(passes.size());
		std::vector<std::size_t> in_degree(passes.size(), 0);

		const std::size_t n = passes.size();
		const std::size_t words = (n + 63) / 64;
		std::vector<std::uint64_t> reaches(n * words, 0);

		auto reaches_bit = [&](const std::size_t from, const std::size_t to) -> bool {
			return (reaches[from * words + to / 64] >> (to % 64)) & 1u;
		};

		auto has_edge = [&](const std::size_t from, const std::size_t to) -> bool {
			for (const auto& e : adj[from]) {
				if (e.to == to) {
					return true;
				}
			}
			return false;
		};

		auto update_reachability_for_new_edge = [&](const std::size_t from, const std::size_t to) {
			for (std::size_t x = 0; x < n; ++x) {
				if (x != from && !reaches_bit(x, from)) {
					continue;
				}
				auto* row_x = &reaches[x * words];
				const auto* row_to = &reaches[to * words];
				for (std::size_t w = 0; w < words; ++w) {
					row_x[w] |= row_to[w];
				}
				row_x[to / 64] |= std::uint64_t{ 1 } << (to % 64);
			}
		};

		auto add_edge = [&](const std::size_t from, const std::size_t to, const edge_kind kind) {
			if (has_edge(from, to)) {
				return;
			}
			adj[from].push_back({
				.to = to,
				.kind = kind
			});
			++in_degree[to];
			update_reachability_for_new_edge(from, to);
		};

		for (std::size_t i = 0; i < passes.size(); ++i) {
			for (const auto& dep : passes[i].after_passes) {
				if (auto it = type_to_index.find(dep); it != type_to_index.end()) {
					add_edge(it->second, i, edge_kind::explicit_after);
				}
			}
		}

		std::vector<std::vector<std::uint64_t>> write_sets(n);
		std::vector<std::vector<std::uint64_t>> read_sets(n);
		for (std::size_t i = 0; i < n; ++i) {
			write_sets[i].reserve(passes[i].writes.size());
			for (const auto& w : passes[i].writes) {
				if (w.resource.id) {
					write_sets[i].push_back(w.resource.id);
				}
			}
			std::ranges::sort(write_sets[i]);
			read_sets[i].reserve(passes[i].reads.size());
			for (const auto& r : passes[i].reads) {
				if (r.resource.id) {
					read_sets[i].push_back(r.resource.id);
				}
			}
			std::ranges::sort(read_sets[i]);
		}

		auto sets_intersect = [](std::span<const std::uint64_t> a, std::span<const std::uint64_t> b) -> bool {
			std::size_t x = 0;
			std::size_t y = 0;
			while (x < a.size() && y < b.size()) {
				if (a[x] < b[y]) {
					++x;
				}
				else if (b[y] < a[x]) {
					++y;
				}
				else {
					return true;
				}
			}
			return false;
		};

		for (std::size_t i = 0; i < passes.size(); ++i) {
			for (std::size_t j = i + 1; j < passes.size(); ++j) {
				if (passes[i].chain_id.exists() && passes[i].chain_id == passes[j].chain_id) {
					assert(
						passes[i].chain_index != passes[j].chain_index,
						"render_graph: passes '{}' and '{}' share chain '{}' and chain_index {}; every pass in a chain "
						"needs a distinct index or their order is undefined",
						passes[i].pass_type.tag(),
						passes[j].pass_type.tag(),
						passes[i].chain_id.tag(),
						passes[i].chain_index
					);
					if (passes[i].chain_index < passes[j].chain_index) {
						add_edge(i, j, edge_kind::chain);
					}
					else {
						add_edge(j, i, edge_kind::chain);
					}
					continue;
				}

				const bool i_writes_j_reads = sets_intersect(write_sets[i], read_sets[j]);
				const bool j_writes_i_reads = sets_intersect(write_sets[j], read_sets[i]);
				const bool both_write = sets_intersect(write_sets[i], write_sets[j]);

				if (i_writes_j_reads || both_write) {
					if (!reaches_bit(j, i)) {
						if (both_write && !reaches_bit(i, j)) {
							const auto a = passes[i].pass_type;
							const auto b = passes[j].pass_type;
							const auto key = std::pair{ std::min(a, b), std::max(a, b) };
							if (m_warned_ambiguous_pairs.insert(key).second) {
								log::println(
									log::level::warning,
									log::category::render,
									"render_graph: passes '{}' and '{}' both write the same resource with no "
									"explicit ordering; recording order picks ('{}' first). Add `.after<>` to "
									"pin the visual order.",
									a.tag(),
									b.tag(),
									a.tag()
								);
							}
						}
						add_edge(i, j, both_write ? edge_kind::both_write : edge_kind::write_after_read);
					}
				}
				else if (j_writes_i_reads) {
					if (!reaches_bit(i, j)) {
						add_edge(j, i, edge_kind::write_after_read);
					}
				}
			}
		}

		sorted.reserve(passes.size());

		std::vector<std::size_t> remaining_in_degree = in_degree;
		std::queue<std::size_t> queue;
		for (std::size_t i = 0; i < passes.size(); ++i) {
			if (remaining_in_degree[i] == 0) {
				queue.push(i);
			}
		}

		while (!queue.empty()) {
			auto front = queue.front();
			queue.pop();
			sorted.push_back(front);
			for (const auto& e : adj[front]) {
				if (--remaining_in_degree[e.to] == 0) {
					queue.push(e.to);
				}
			}
		}

		if (sorted.size() != passes.size()) {
			std::vector<std::uint8_t> state(passes.size(), 0);
			std::vector<std::size_t> stack;
			std::vector<edge_kind> stack_kinds;
			std::vector<std::size_t> cycle_nodes;
			std::vector<edge_kind> cycle_kinds;

			auto find_cycle = [&](this auto& self, const std::size_t u) -> bool {
				state[u] = 1;
				stack.push_back(u);
				for (const auto& e : adj[u]) {
					if (state[e.to] == 1) {
						const auto start_it = std::ranges::find(stack, e.to);
						const auto start_idx = static_cast<std::size_t>(start_it - stack.begin());
						cycle_nodes.assign(start_it, stack.end());
						cycle_nodes.push_back(e.to);
						cycle_kinds.assign(stack_kinds.begin() + start_idx, stack_kinds.end());
						cycle_kinds.push_back(e.kind);
						return true;
					}
					if (state[e.to] == 0) {
						stack_kinds.push_back(e.kind);
						if (self(e.to)) {
							return true;
						}
						stack_kinds.pop_back();
					}
				}
				stack.pop_back();
				state[u] = 2;
				return false;
			};

			for (std::size_t i = 0; i < passes.size() && cycle_nodes.empty(); ++i) {
				if (state[i] == 0) {
					find_cycle(i);
				}
			}

			std::string cycle_str;
			for (std::size_t k = 0; k < cycle_nodes.size(); ++k) {
				if (k > 0) {
					cycle_str += std::format(" --[{}]--> ", cycle_kinds[k - 1]);
				}
				cycle_str += passes[cycle_nodes[k]].pass_type.tag();
			}

			assert(false, "render_graph: cyclic pass dependency graph:\n  {}", cycle_str);
		}

		const bool other_queue_has_work = std::ranges::any_of(std::views::iota(std::size_t{ 0 }, queue_type_count), [&](const std::size_t qi) {
			return qi != static_cast<std::size_t>(queue_type::graphics) && queue_has_work[qi];
		});

		if (other_queue_has_work) {
			auto touches_image = [](const std::vector<resource_usage>& usages) -> bool {
				return std::ranges::any_of(usages, [](const resource_usage& u) {
					return u.resource.type == resource_type::image;
				});
			};

			std::vector<std::uint8_t> blocked(n, 0);
			std::vector<std::uint8_t> leading(n, 0);
			for (const auto pi : sorted) {
				const auto& p = passes[pi];
				const bool eligible = !blocked[pi]
					&& pass_queue(pi) == queue_type::graphics
					&& p.color_outputs.empty()
					&& !p.depth_output
					&& !touches_image(p.reads)
					&& !touches_image(p.writes)
					&& std::ranges::all_of(adj[pi], [&](const edge& e) {
						return pass_queue(e.to) == queue_type::graphics;
					});
				if (!eligible) {
					for (const auto& e : adj[pi]) {
						blocked[e.to] = 1;
					}
					continue;
				}
				leading[pi] = 1;
				++leading_pass_count;
			}

			std::ranges::stable_partition(sorted, [&](const std::size_t pi) {
				return leading[pi] != 0;
			});
		}
	}

	bool output_cleared = false;
	{
		for (const auto pi : sorted) {
			for (auto& info : passes[pi].color_outputs) {
				if (!info.is_swapchain) {
					continue;
				}
				if (output_cleared) {
					info.op = load_op::load;
				}
				else {
					info.op = m_output_load;
					info.clear_value = m_output_clear;
					output_cleared = true;
				}
			}
		}
	}

	std::vector<std::size_t> sorted_pos(passes.size());
	for (std::size_t si = 0; si < sorted.size(); ++si) {
		sorted_pos[sorted[si]] = si;
	}

	std::array<std::array<bool, queue_type_count>, queue_type_count> queue_waits_on{};
	std::array<std::array<std::size_t, queue_type_count>, queue_type_count> queue_wait_positions{};
	for (std::size_t i = 0; i < passes.size(); ++i) {
		for (std::size_t j = 0; j < passes.size(); ++j) {
			if (i == j) {
				continue;
			}
			const auto qi = pass_queue(i);
			const auto qj = pass_queue(j);
			if (qi == qj) {
				continue;
			}
			for (const auto& w : passes[i].writes) {
				for (const auto& r : passes[j].reads) {
					if (w.resource.id && r.resource.id && w.resource.id == r.resource.id) {
						queue_waits_on[static_cast<std::size_t>(qj)][static_cast<std::size_t>(qi)] = true;
						auto& position = queue_wait_positions[static_cast<std::size_t>(qj)][static_cast<std::size_t>(qi)];
						position = std::max(position, sorted_pos[i]);
					}
				}
			}
		}
	}

	{
		std::unordered_map<id, std::size_t> after_index;
		for (std::size_t i = 0; i < passes.size(); ++i) {
			after_index[passes[i].pass_type] = i;
		}
		for (std::size_t j = 0; j < passes.size(); ++j) {
			const auto qj = pass_queue(j);
			for (const auto dep : passes[j].after_passes) {
				const auto it = after_index.find(dep);
				if (it == after_index.end()) {
					continue;
				}
				const auto qi = pass_queue(it->second);
				if (qi != qj) {
					queue_waits_on[static_cast<std::size_t>(qj)][static_cast<std::size_t>(qi)] = true;
					auto& position = queue_wait_positions[static_cast<std::size_t>(qj)][static_cast<std::size_t>(qi)];
					position = std::max(position, sorted_pos[it->second]);
				}
			}
		}
	}

	for (std::size_t a = 0; a < queue_type_count; ++a) {
		for (std::size_t b = a + 1; b < queue_type_count; ++b) {
			if (queue_waits_on[a][b] && queue_waits_on[b][a] && m_warned_queue_cycles.insert({ a, b }).second) {
				log::println(
					log::level::error,
					log::category::render,
					"render_graph: cyclic cross-queue dependency between '{}' and '{}'; frame-granular sync cannot express this -- one direction is dropped (races) and the device may hang. Break the cycle with pass ordering or move one side onto the other queue",
					static_cast<queue_type>(a),
					static_cast<queue_type>(b)
				);
			}
		}
	}

	struct queue_segment {
		std::size_t buffer_end = 0;
		std::size_t last_pass_position = 0;
	};
	struct queue_segment_signal {
		std::size_t last_pass_position = 0;
		std::uint64_t value = 0;
	};
	std::array<std::vector<queue_segment>, queue_type_count> queue_segment_cuts{};

	{
		trace::scope_guard _{ trace_id<"graph::record_replay">() };

		auto access_has_write = [](const access_flags a) -> bool {
			using ac = access_flag;
			constexpr access_flags write_mask{ ac::shader_storage_write, ac::shader_write, ac::color_attachment_write,
				ac::depth_stencil_attachment_write, ac::transfer_write, ac::host_write, ac::memory_write,
				ac::acceleration_structure_write };
			return static_cast<bool>(a & write_mask);
		};

		auto append_barrier_for_resource = [&](
			const pipeline_stage_flags src_stages,
			const access_flags src_access,
			const pipeline_stage_flags dst_stages,
			const access_flags dst_access,
			std::vector<memory_barrier>& memory_out
		) {
			if (!access_has_write(src_access) && !access_has_write(dst_access) && src_stages.bits() == dst_stages.bits()) {
				return;
			}
			memory_out.push_back({
				.src_stages = src_stages,
				.src_access = src_access,
				.dst_stages = dst_stages,
				.dst_access = dst_access,
			});
		};

		auto append_host_dirty_barriers = [&](const render_pass_data& p, std::vector<memory_barrier>& out) {
			auto walk = [&](const std::vector<resource_usage>& list) {
				for (const auto& [resource, stage, access] : list) {
					if (resource.type != resource_type::buffer || !resource.host_buffer) {
						continue;
					}
					const auto* buf = static_cast<const buffer*>(resource.host_buffer);
					if (!buf->host_dirty()) {
						continue;
					}
					out.push_back({
						.src_stages = pipeline_stage_flag::host,
						.src_access = access_flag::host_write,
						.dst_stages = stage,
						.dst_access = access,
					});
					buf->clear_host_dirty();
				}
			};
			walk(p.reads);
			walk(p.writes);
		};

		struct prev_use_record {
			resource_ref resource;
			pipeline_stage_flags stages;
			access_flags access;
		};

		std::array<std::unordered_map<std::uint64_t, prev_use_record>, queue_type_count> latest_writes;
		std::array<std::unordered_map<std::uint64_t, std::vector<prev_use_record>>, queue_type_count> reads_since_write;

		auto append_prev_pass_barriers = [&](
			const render_pass_data& cur,
			const queue_type cur_queue,
			std::vector<memory_barrier>& memory_out
		) {
			auto& latest = latest_writes[static_cast<std::size_t>(cur_queue)];
			auto& reads = reads_since_write[static_cast<std::size_t>(cur_queue)];

			for (const auto& [cur_resource, cur_stage, cur_access] : cur.reads) {
				if (!cur_resource.id) {
					continue;
				}
				if (const auto it = latest.find(cur_resource.id); it != latest.end()) {
					const auto& prev = it->second;
					append_barrier_for_resource(prev.stages, prev.access, cur_stage, cur_access, memory_out);
				}
			}

			for (const auto& [cur_resource, cur_stage, cur_access] : cur.writes) {
				if (!cur_resource.id) {
					continue;
				}
				bool had_prev = false;
				if (const auto it = latest.find(cur_resource.id); it != latest.end()) {
					const auto& prev = it->second;
					append_barrier_for_resource(prev.stages, prev.access, cur_stage, cur_access, memory_out);
					had_prev = true;
				}
				if (const auto it = reads.find(cur_resource.id); it != reads.end()) {
					for (const auto& prev_read : it->second) {
						append_barrier_for_resource(prev_read.stages, {}, cur_stage, cur_access, memory_out);
					}
					had_prev = true;
				}
				if (!had_prev) {
					append_barrier_for_resource(cur_stage, {}, cur_stage, cur_access, memory_out);
				}
			}

			for (const auto& [cur_resource, cur_stage, cur_access] : cur.writes) {
				if (!cur_resource.id) {
					continue;
				}
				latest[cur_resource.id] = { cur_resource, cur_stage, cur_access };
				reads.erase(cur_resource.id);
			}
			for (const auto& [cur_resource, cur_stage, cur_access] : cur.reads) {
				if (!cur_resource.id) {
					continue;
				}
				reads[cur_resource.id].push_back({ cur_resource, cur_stage, cur_access });
			}
		};

		std::vector<std::vector<image_discard>> alias_barriers_for_sorted(sorted.size());
		{
			const auto transient_infos = m_transient_pool.transient_images();
			for (const auto& info : transient_infos) {
				std::size_t first_si = sorted.size();
				pipeline_stage_flags first_stages;
				access_flags first_access;
				for (std::size_t si = 0; si < sorted.size(); ++si) {
					const auto& p = passes[sorted[si]];
					auto match = [&](const std::vector<resource_usage>& list) -> bool {
						for (const auto& u : list) {
							if (u.resource.type == resource_type::image && u.resource.id == std::bit_cast<std::uint64_t>(info.resource->handle())) {
								first_stages |= u.stage;
								first_access |= u.access;
								return true;
							}
						}
						return false;
					};
					const bool in_reads = match(p.reads);
					const bool in_writes = match(p.writes);
					if (in_reads || in_writes) {
						first_si = si;
						break;
					}
				}
				if (first_si == sorted.size()) {
					continue;
				}
				alias_barriers_for_sorted[first_si].push_back({
					.src_stages = pipeline_stage_flag::all_commands,
					.src_access = access_flag::memory_write,
					.dst_stages = first_stages,
					.dst_access = first_access,
					.image = info.resource->handle(),
					.aspects = info.aspects,
				});
			}
		}

		for (std::size_t si = 0; si < sorted.size(); ++si) {
			const auto pass_idx = sorted[si];
			auto& pass = passes[pass_idx];
			const auto queue = pass_queue(pass_idx);

			std::vector<memory_barrier> memory_barriers;
			std::vector<image_discard> image_discards = std::move(alias_barriers_for_sorted[si]);

			append_host_dirty_barriers(pass, memory_barriers);
			append_prev_pass_barriers(pass, queue, memory_barriers);

			{
				std::vector<memory_barrier> coalesced;
				coalesced.reserve(memory_barriers.size());
				for (const auto& b : memory_barriers) {
					bool merged = false;
					for (auto& o : coalesced) {
						if (o.src_stages.bits() == b.src_stages.bits() && o.dst_stages.bits() == b.dst_stages.bits()) {
							o.src_access |= b.src_access;
							o.dst_access |= b.dst_access;
							merged = true;
							break;
						}
					}
					if (!merged) {
						coalesced.push_back(b);
					}
				}
				memory_barriers = std::move(coalesced);
			}

			const auto queue_index = static_cast<std::size_t>(queue);
			if (!memory_barriers.empty() || !image_discards.empty()) {
				const auto transition = m_device->acquire_worker_command_buffer(queue, 0, frame_idx);
				const auto tcmd = m_device->recorder(transition);
				tcmd.begin();
				tcmd.pipeline_barrier(
					dependency_info{
						.memory_barriers = memory_barriers,
						.image_discards = image_discards,
					}
				);
				tcmd.end();
				queue_submit_order[queue_index].push_back(transition);
			}

			queue_submit_order[queue_index].push_back(pass_bodies[pass_idx]);

			if (si + 1 == leading_pass_count) {
				graphics_leading_end = queue_submit_order[queue_index].size();
			}

			if (pass.early_signal && queue != queue_type::graphics) {
				queue_segment_cuts[queue_index].push_back({
					.buffer_end = queue_submit_order[queue_index].size(),
					.last_pass_position = si,
				});
			}
		}
	}

	if (timestamps_enabled) {
		for (std::size_t qi = 0; qi < queue_type_count; ++qi) {
			auto& slot = m_profile_slots[qi][frame_idx];
			if (slot.pass_count == 0) {
				continue;
			}
			const auto profile_end = m_device->acquire_worker_command_buffer(static_cast<queue_type>(qi), 0, frame_idx);
			const auto pcmd = m_device->recorder(profile_end);
			pcmd.begin();
			pcmd.resolve_query_pool(slot.timestamp_pool, 0, slot.pass_count * 2 + 1);
			if (slot.mark_count > 0) {
				pcmd.resolve_query_pool(slot.timestamp_pool, mark_query_base, slot.mark_count);
			}
			if (slot.stats_issued) {
				pcmd.resolve_query_pool(slot.stats_pool, 0, slot.pass_count);
			}
			pcmd.end();
			queue_submit_order[qi].push_back(profile_end);
			slot.results_valid = true;
		}
	}

	std::array<std::uint64_t, queue_type_count> this_frame_signal_values{};
	std::array<std::vector<queue_segment_signal>, queue_type_count> queue_segment_signals{};

	for (std::size_t qi = 0; qi < queue_type_count; ++qi) {
		if (qi == static_cast<std::size_t>(queue_type::graphics)) {
			continue;
		}
		if (!queue_has_work[qi]) {
			continue;
		}

		const auto q = static_cast<queue_type>(qi);
		auto& state = m_queue_states[qi];

		auto segments = queue_segment_cuts[qi];
		segments.push_back({
			.buffer_end = queue_submit_order[qi].size(),
			.last_pass_position = sorted.size(),
		});

		std::size_t buffer_begin = 0;
		for (const auto& segment : segments) {
			if (segment.buffer_end == buffer_begin) {
				continue;
			}

			const std::uint64_t previous_value = state.signal_counter;
			const std::uint64_t signal_value = ++state.signal_counter;

			queue_submission sub;
			sub.queue = q;
			sub.command_buffers.assign(
				queue_submit_order[qi].begin() + static_cast<std::ptrdiff_t>(buffer_begin),
				queue_submit_order[qi].begin() + static_cast<std::ptrdiff_t>(segment.buffer_end)
			);
			if (previous_value > 0) {
				sub.waits.push_back({
					.semaphore = state.timeline.handle(),
					.value = previous_value,
					.stages = pipeline_stage_flag::all_commands,
				});
			}
			if (buffer_begin == 0) {
				for (std::size_t producer = 0; producer < queue_type_count; ++producer) {
					if (producer == qi) {
						continue;
					}
					if (queue_waits_on[qi][producer] && this_frame_signal_values[producer] > 0) {
						sub.waits.push_back({
							.semaphore = m_queue_states[producer].timeline.handle(),
							.value = this_frame_signal_values[producer],
							.stages = pipeline_stage_flag::all_commands,
						});
					}
					else if (queue_waits_on[qi][producer] && queue_has_work[producer] && m_warned_dropped_waits.insert({ qi, producer }).second) {
						log::println(
							log::level::error,
							log::category::render,
							"render_graph: cross-queue wait '{}' -> '{}' dropped (producer emits no timeline signal this frame); consumer reads producer output unsynchronized",
							static_cast<queue_type>(qi),
							static_cast<queue_type>(producer)
						);
					}
				}
			}
			sub.signals.push_back({
				.semaphore = state.timeline.handle(),
				.value = signal_value,
				.stages = pipeline_stage_flag::all_commands,
			});
			queue_segment_signals[qi].push_back({
				.last_pass_position = segment.last_pass_position,
				.value = signal_value,
			});
			m_pending.aux_submissions.push_back(std::move(sub));
			buffer_begin = segment.buffer_end;
		}
		if (!queue_segment_signals[qi].empty()) {
			this_frame_signal_values[qi] = queue_segment_signals[qi].back().value;
		}
	}

	const auto graphics_qi = static_cast<std::size_t>(queue_type::graphics);
	for (const present_target& t : m_frame->targets()) {
		if (!t.acquired) {
			continue;
		}
		const auto target_extent = t.swapchain->extent();
		const auto clear_cmd = m_device->acquire_worker_command_buffer(queue_type::graphics, 0, frame_idx);
		const auto clear_rec = m_device->recorder(clear_cmd);
		clear_rec.begin();
		const std::vector<rendering_attachment_info> clear_attachments{
			rendering_attachment_info{
				.image_view = t.swapchain->image_view(t.image_index),
				.load = load_op::clear,
				.store = store_op::store,
				.color_clear_value = m_output_clear,
			},
		};
		clear_rec.begin_rendering(rendering_info{
			.render_area = rect_t<vec2i>({
				.min = vec2i{ 0, 0 },
				.max = vec2i{ static_cast<int>(target_extent.x()), static_cast<int>(target_extent.y()) },
			}),
			.layer_count = 1,
			.color_attachments = clear_attachments,
			.depth_attachment = nullptr,
			.secondary_command_buffers = false,
		});
		clear_rec.end_rendering();
		const memory_barrier clear_sync{
			.src_stages = pipeline_stage_flag::color_attachment_output,
			.src_access = access_flag::color_attachment_write,
			.dst_stages = pipeline_stage_flag::color_attachment_output,
			.dst_access = { access_flag::color_attachment_write, access_flag::color_attachment_read },
		};
		clear_rec.pipeline_barrier(dependency_info{
			.memory_barriers = std::span(&clear_sync, 1),
		});
		clear_rec.end();
		queue_submit_order[graphics_qi].insert(queue_submit_order[graphics_qi].begin() + static_cast<std::ptrdiff_t>(graphics_leading_end), clear_cmd);
	}
	const auto leading_split = queue_submit_order[graphics_qi].begin() + static_cast<std::ptrdiff_t>(graphics_leading_end);
	m_pending.graphics_leading_buffers.assign(queue_submit_order[graphics_qi].begin(), leading_split);
	queue_submit_order[graphics_qi].erase(queue_submit_order[graphics_qi].begin(), leading_split);
	m_pending.graphics_buffers = std::move(queue_submit_order[graphics_qi]);
	for (std::size_t producer = 0; producer < queue_type_count; ++producer) {
		if (producer == graphics_qi) {
			continue;
		}
		if (queue_waits_on[graphics_qi][producer] && this_frame_signal_values[producer] > 0) {
			std::uint64_t wait_value = this_frame_signal_values[producer];
			for (const auto& segment : queue_segment_signals[producer]) {
				if (segment.last_pass_position >= queue_wait_positions[graphics_qi][producer]) {
					wait_value = segment.value;
					break;
				}
			}
			m_pending.graphics_extra_waits.push_back({
				.semaphore = m_queue_states[producer].timeline.handle(),
				.value = wait_value,
				.stages = pipeline_stage_flag::all_commands,
			});
		}
		else if (queue_waits_on[graphics_qi][producer] && queue_has_work[producer] && m_warned_dropped_waits.insert({ graphics_qi, producer }).second) {
			log::println(
				log::level::error,
				log::category::render,
				"render_graph: cross-queue wait '{}' -> '{}' dropped (producer emits no timeline signal this frame); consumer reads producer output unsynchronized",
				static_cast<queue_type>(graphics_qi),
				static_cast<queue_type>(producer)
			);
		}
	}
}
