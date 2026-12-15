module gse.audio;

import gse.assets;
import gse.concurrency;
import gse.core;
import gse.diag;
import gse.ecs;
import gse.log;
import gse.math;
import gse.miniaudio;
import std;

namespace gse::audio {
	constexpr std::size_t recorded_block_capacity = 1u << 17;

	constexpr std::size_t recorded_underrun_capacity = 8;

	using audio_clock = std::chrono::steady_clock;

	struct underrun_record {
		profile::sample_time at;
		std::uint64_t block = 0;
		std::uint32_t frames = 0;
		profile::sample_time lateness_excess;
		profile::sample_time mix_time;
		bool slow_mix = false;
	};

	struct callback_size {
		std::uint32_t frames = 0;
		std::size_t count = 0;
	};

	struct output_device {
		ma_device device{};
		mixer* output = nullptr;
		std::vector<profile::sample_time> mix_times;
		std::vector<std::uint32_t> block_frames;
		std::vector<profile::sample_time> callback_gaps;
		std::array<underrun_record, recorded_underrun_capacity> first_underruns;
		audio_clock::time_point first_start;
		audio_clock::time_point last_start;
		std::atomic<profile::sample_time> buffer_span;
		profile::sample_time lateness_floor;
		profile::sample_time largest_lateness_excess;
		profile::sample_time largest_slow_mix;
		std::uint64_t frames_supplied = 0;
		std::uint64_t frames_at_last_start = 0;
		std::uint64_t blocks = 0;
		std::uint64_t late_blocks = 0;
		std::uint64_t late_episodes = 0;
		std::uint64_t slow_mixes = 0;
		std::uint64_t allocations = 0;
		bool was_late = false;
		std::atomic<std::uint32_t> reroutes = 0;
		std::atomic<std::uint32_t> stops = 0;
		std::atomic<std::uint32_t> interruptions = 0;
	};

	auto elapsed(
		audio_clock::time_point from,
		audio_clock::time_point to
	) -> profile::sample_time;

	auto device_buffer_span(
		const ma_device& device
	) -> profile::sample_time;

	auto on_device_notification(
		const ma_device_notification* notification
	) -> void;

	auto log_endpoint(
		output_device& device,
		std::string_view moment
	) -> void;

	auto on_device_block(
		ma_device* device,
		void* out,
		const void* in,
		ma_uint32 frame_count
	) -> void;
}

auto gse::audio_clip::load(asset::load_ctx&) -> async::task<asset_result> {
	auto loaded = load_baked<baked>(std::filesystem::path(m_path));
	if (!loaded) {
		co_return std::unexpected(std::move(loaded.error()));
	}
	const auto& bytes = loaded->bytes.storage;

	ma_decoder_config cfg = ma_decoder_config_init(
		ma_format_value_f32,
		audio::output_channels,
		audio::output_frame_rate
	);
	ma_uint64 frames = 0;
	void* decoded = nullptr;
	if (ma_decode_memory(bytes.data(), bytes.size(), &cfg, &frames, &decoded) != ma_result_success) {
		co_return std::unexpected(asset_error{
			.code = asset_error_code::load_failure,
			.path = std::filesystem::path(m_path),
			.detail = "Unable to decode baked audio",
		});
	}

	const std::span<const float> pcm(
		static_cast<const float*>(decoded),
		static_cast<std::size_t>(frames) * audio::output_channels
	);
	m_samples.assign(pcm.begin(), pcm.end());
	ma_free(decoded, nullptr);

	co_return asset_result{};
}

auto gse::audio::device_deleter::operator()(output_device* device) const -> void {
	ma_device_uninit(&device->device);
	delete device;
}

auto gse::audio::elapsed(const audio_clock::time_point from, const audio_clock::time_point to) -> profile::sample_time {
	return nanoseconds(std::chrono::duration<double, std::nano>(to - from).count());
}

auto gse::audio::device_buffer_span(const ma_device& device) -> profile::sample_time {
	const auto& playback = device.playback;
	return static_cast<double>(playback.internalPeriodSizeInFrames * playback.internalPeriods) / hertz(
		static_cast<double>(playback.internalSampleRate)
	);
}

auto gse::audio::on_device_block(ma_device* device, void* out, const void*, const ma_uint32 frame_count) -> void {
	constexpr double clock_drift_allowance = 0.001;

	auto& state = *static_cast<output_device*>(device->pUserData);
	const frequency_t<double> rate = sample_rate();

	const auto started = audio_clock::now();
	if (state.blocks == 0) {
		state.first_start = started;
	}
	else if (state.callback_gaps.size() < state.callback_gaps.capacity()) {
		state.callback_gaps.push_back(elapsed(state.last_start, started));
	}
	state.last_start = started;
	state.frames_at_last_start = state.frames_supplied;
	const std::uint64_t allocations_before = alloc::thread_allocation_count();
	state.output->render(
		std::span(static_cast<float*>(out), static_cast<std::size_t>(frame_count) * output_channels)
	);
	state.allocations += alloc::thread_allocation_count() - allocations_before;

	const profile::sample_time mix_time = elapsed(started, audio_clock::now());
	const profile::sample_time block_period = static_cast<double>(frame_count) / rate;

	const profile::sample_time lateness = elapsed(state.first_start, started) - static_cast<double>(state.frames_supplied) / rate;
	state.lateness_floor = std::min(
		lateness,
		state.lateness_floor + block_period * clock_drift_allowance
	);
	const profile::sample_time buffer_span = state.buffer_span.load();
	const bool late = lateness - state.lateness_floor > buffer_span;
	const bool slow_mix = mix_time > block_period;
	const profile::sample_time lateness_excess = lateness - state.lateness_floor - buffer_span;
	const bool episode_began = late && !state.was_late;
	if (late) {
		++state.late_blocks;
		state.largest_lateness_excess = std::max(state.largest_lateness_excess, lateness_excess);
		state.lateness_floor = lateness;
	}
	if (episode_began) {
		if (state.late_episodes < state.first_underruns.size()) {
			state.first_underruns[state.late_episodes] = {
				.at = elapsed(state.first_start, started),
				.block = state.blocks,
				.frames = frame_count,
				.lateness_excess = lateness_excess,
				.mix_time = mix_time,
				.slow_mix = slow_mix,
			};
		}
		++state.late_episodes;
	}
	state.was_late = late;
	if (slow_mix) {
		++state.slow_mixes;
		state.largest_slow_mix = std::max(state.largest_slow_mix, mix_time);
	}

	if (state.mix_times.size() < state.mix_times.capacity()) {
		state.mix_times.push_back(mix_time);
		state.block_frames.push_back(frame_count);
	}
	state.frames_supplied += frame_count;
	++state.blocks;
}

auto gse::audio::on_device_notification(const ma_device_notification* notification) -> void {
	auto& state = *static_cast<output_device*>(notification->pDevice->pUserData);
	if (notification->type == ma_device_notification_value_rerouted) {
		++state.reroutes;
		state.buffer_span = device_buffer_span(*notification->pDevice);
	}
	else if (notification->type == ma_device_notification_value_stopped) {
		++state.stops;
	}
	else if (notification->type == ma_device_notification_value_interruption_began) {
		++state.interruptions;
	}
}

auto gse::audio::log_endpoint(output_device& device, const std::string_view moment) -> void {
	std::array<char, 256> name{};
	if (ma_device_get_name(&device.device, ma_device_type_value_playback, name.data(), name.size(), nullptr) != ma_result_success) {
		std::ranges::copy(std::string_view("unknown"), name.begin());
	}

	const auto& playback = device.device.playback;
	const frequency_t<double> native_rate = hertz(static_cast<double>(playback.internalSampleRate));
	const profile::sample_time span = device_buffer_span(device.device);

	log::println(
		log::category::general,
		"audio: device endpoint at {}: \"{}\", backend {}, native {} {} channels {:.0f:Hz}, period {} frames x {}, buffer {:.1f:ms}, converter {}",
		moment,
		name.data(),
		ma_get_backend_name(device.device.pContext->backend),
		ma_get_format_name(playback.internalFormat),
		playback.internalChannels,
		native_rate,
		playback.internalPeriodSizeInFrames,
		playback.internalPeriods,
		span,
		playback.converter.isPassthrough ? "passthrough" : "converting"
	);
}

auto gse::audio::open_device(mixer& output) -> device_ptr {
	auto state = std::make_unique<output_device>();
	state->output = &output;
	state->mix_times.reserve(recorded_block_capacity);
	state->block_frames.reserve(recorded_block_capacity);
	state->callback_gaps.reserve(recorded_block_capacity);

	ma_device_config cfg = ma_device_config_init(ma_device_type_value_playback);
	cfg.playback.format = ma_format_value_f32;
	cfg.playback.channels = output_channels;
	cfg.sampleRate = output_frame_rate;
	cfg.periodSizeInFrames = static_cast<ma_uint32>(
		std::lround(sample_rate() * milliseconds(10.f))
	);
	cfg.noFixedSizedCallback = 1;
	cfg.dataCallback = &on_device_block;
	cfg.notificationCallback = &on_device_notification;
	cfg.pUserData = state.get();

	if (ma_device_init(nullptr, &cfg, &state->device) != ma_result_success) {
		log::println(
			log::level::warning,
			log::category::general,
			"audio: no output device could be opened, so this run is silent"
		);
		return nullptr;
	}

	device_ptr opened(state.release());
	opened->buffer_span = device_buffer_span(opened->device);

	if (ma_device_start(&opened->device) != ma_result_success) {
		log::println(
			log::level::warning,
			log::category::general,
			"audio: the output device opened but would not start, so this run is silent"
		);
		return nullptr;
	}

	log::println(
		log::category::general,
		"audio: output device started, {} channels, device buffer {:.1f:ms}",
		output_channels,
		opened->buffer_span.load()
	);
	log_endpoint(*opened, "start");
	return opened;
}

auto gse::audio::stop_and_report(output_device& device, const std::uint32_t peak_voices) -> void {
	constexpr std::size_t listed_sizes = 8;

	const std::uint32_t stops_while_running = device.stops;
	ma_device_stop(&device.device);

	const frequency_t<double> rate = sample_rate();
	std::ranges::sort(device.mix_times);
	std::ranges::sort(device.block_frames);
	std::ranges::sort(device.callback_gaps);
	const profile::sample_time mix_p50 = profile::percentile_of(device.mix_times, 0.50);
	const profile::sample_time mix_p95 = profile::percentile_of(device.mix_times, 0.95);
	const std::uint32_t median_frames = device.block_frames.empty() ? 0 : device.block_frames[device.block_frames.size() / 2];
	const profile::sample_time block_period = static_cast<double>(median_frames) / rate;

	std::vector<callback_size> sizes;
	for (const auto same : device.block_frames | std::views::chunk_by(std::ranges::equal_to{})) {
		sizes.push_back({ .frames = same.front(), .count = std::ranges::size(same) });
	}
	std::ranges::sort(sizes, std::ranges::greater{}, &callback_size::count);
	std::string histogram;
	for (const auto& [frames, count] : sizes | std::views::take(listed_sizes)) {
		std::format_to(
			std::back_inserter(histogram),
			"{}{} x {}",
			histogram.empty() ? "" : ", ",
			frames,
			count
		);
	}

	const profile::sample_time run_span = elapsed(device.first_start, device.last_start);
	const profile::sample_time supplied_span = static_cast<double>(device.frames_at_last_start) / rate;

	log_endpoint(device, "stop");
	log::println(
		log::category::general,
		"audio: device callbacks: {} sizes, {}; gap p50 {:.3f:ms} p95 {:.3f:ms} max {:.3f:ms}, frames supplied over elapsed {:.5f}",
		sizes.size(),
		histogram,
		profile::percentile_of(device.callback_gaps, 0.50),
		profile::percentile_of(device.callback_gaps, 0.95),
		profile::percentile_of(device.callback_gaps, 1.0),
		device.blocks > 1 ? supplied_span / run_span : 0.0
	);
	log::println(
		log::category::general,
		"audio: device underruns: {} late blocks in {} episodes, {} slow mixes, largest {:.3f:ms}, largest lateness {:.3f:ms} past the buffer, {} reroutes, {} stops, {} interruptions",
		device.late_blocks,
		device.late_episodes,
		device.slow_mixes,
		device.largest_slow_mix,
		device.largest_lateness_excess,
		device.reroutes.load(),
		stops_while_running,
		device.interruptions.load()
	);
	const std::size_t recorded = std::min<std::size_t>(
		device.late_episodes,
		device.first_underruns.size()
	);
	for (const auto& [index, record] : device.first_underruns | std::views::take(recorded) | std::views::enumerate) {
		log::println(
			log::category::general,
			"audio: device underrun {} at {:.3f:ms}, block {}, {} frames, {:.3f:ms} past the buffer, mix {:.3f:us}, slow mix {}",
			index,
			record.at,
			record.block,
			record.frames,
			record.lateness_excess,
			record.mix_time,
			record.slow_mix
		);
	}

	log::println(
		log::category::general,
		"audio: device ran {} blocks, {} underruns, {} allocations on the audio thread, mix p50 {:.3f:us} p95 {:.3f:us}, block period {:.3f:ms}, p95 over block {:.4f}, peak {} voices",
		device.blocks,
		device.late_episodes,
		device.allocations,
		mix_p50,
		mix_p95,
		block_period,
		device.blocks > 0 ? mix_p95 / block_period : 0.0,
		peak_voices
	);
}
