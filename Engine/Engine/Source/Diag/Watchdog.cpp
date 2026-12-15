module gse.diag:watchdog_impl;

import gse.core;
import gse.log;
import gse.math;
import gse.time;
import std;

import :watchdog;

namespace gse::watchdog {
	std::atomic<id> active_section{ id{} };
	std::atomic<time> active_budget{ time{} };
	std::atomic<time> last_progress{ time{} };
	std::atomic<std::uint64_t> dump_pulse_count{ 0 };
	std::atomic<std::thread::id> owner_thread;
	std::atomic<bool> running{ false };
	std::atomic<bool> warned_off_thread{ false };
	std::jthread monitor;

	auto monitor_loop(
		const std::stop_token& st
	) -> void;
}

auto gse::watchdog::monitor_loop(const std::stop_token& st) -> void {
	constexpr std::chrono::milliseconds poll_interval{ 100 };

	stall_tracker tracker;

	while (!st.stop_requested()) {
		std::this_thread::sleep_for(poll_interval);

		const id section = active_section.load(std::memory_order_acquire);
		const time budget = active_budget.load(std::memory_order_acquire);
		const time now = system_clock::now<time>();
		const time elapsed = now - last_progress.load(std::memory_order_acquire);

		const stall_report stall = tracker.observe(section, budget, elapsed, now);
		if (stall.verdict == stall_verdict::quiet || stall.verdict == stall_verdict::suppressed) {
			continue;
		}

		dump_pulse_count.fetch_add(1, std::memory_order_release);

		log::println(
			log::level::error,
			log::category::runtime,
			"WATCHDOG STALL [section={} elapsed={::ms} dump=#{} suppressed={} worst={::ms}] watched section has not progressed",
			section,
			elapsed,
			stall.pulse,
			stall.suppressed,
			stall.worst_suppressed
		);

		if (stall.verdict == stall_verdict::report_with_stacks) {
			if (const auto stacks = capture_all_thread_stacks(); !stacks.empty()) {
				log::println(
					log::level::error,
					log::category::runtime,
					"WATCHDOG thread stacks:\n{}",
					stacks
				);
			}
		}

		log::flush();
	}
}

auto gse::watchdog::start() -> void {
	if (running.exchange(true, std::memory_order_acq_rel)) {
		return;
	}

	owner_thread.store(std::this_thread::get_id(), std::memory_order_release);
	active_section.store(id{}, std::memory_order_release);
	last_progress.store(system_clock::now<time>(), std::memory_order_release);
	open_stack_capture();

	monitor = std::jthread(
		[](std::stop_token st) {
			log::name_thread(log::thread_role::watchdog);
			monitor_loop(st);
		}
	);
}

auto gse::watchdog::stop() -> void {
	if (!running.exchange(false, std::memory_order_acq_rel)) {
		return;
	}

	monitor = {};
	close_stack_capture();
}

auto gse::watchdog::heartbeat() -> void {
	last_progress.store(system_clock::now<time>(), std::memory_order_release);
}

auto gse::watchdog::stall_tracker::observe(const id section, const time budget, const time elapsed, const time now) -> stall_report {
	if (!section.exists() || elapsed < budget) {
		close_episode();
		return {};
	}

	if (m_episode && !(m_episode->section == section)) {
		close_episode();
	}
	if (!m_episode) {
		open_episode(section, budget, now);
	}

	episode& current = *m_episode;
	current.worst = std::max(current.worst, elapsed);
	if (const auto known = m_sections.find(section); known != m_sections.end()) {
		known->second.last_stall = now;
	}

	if (elapsed < current.next_pulse) {
		return {};
	}

	++current.pulses;
	current.next_pulse = current.next_pulse * 2.f;

	if (current.stage == episode_stage::suppressed) {
		if (current.pulses == 1) {
			return { .verdict = stall_verdict::suppressed, .pulse = current.pulses };
		}
		current.stage = episode_stage::reporting;
	}
	else if (current.pulses > 1) {
		return { .verdict = stall_verdict::report, .pulse = current.pulses };
	}

	return capture(current, now);
}

auto gse::watchdog::stall_tracker::open_episode(const id section, const time budget, const time now) -> void {
	episode_stage stage = episode_stage::reporting;
	if (const auto known = m_sections.find(section); known != m_sections.end()) {
		const history& past = known->second;
		if (now - past.last_stall >= past.cooldown) {
			m_sections.erase(known);
		}
		else if (now - past.captured_at < past.cooldown) {
			stage = episode_stage::suppressed;
		}
	}

	m_episode = { .section = section, .stage = stage, .next_pulse = budget };
}

auto gse::watchdog::stall_tracker::close_episode() -> void {
	if (m_episode && m_episode->stage == episode_stage::suppressed) {
		history& past = m_sections.at(m_episode->section);
		++past.suppressed;
		past.worst = std::max(past.worst, m_episode->worst);
	}
	m_episode.reset();
}

auto gse::watchdog::stall_tracker::capture(const episode& current, const time now) -> stall_report {
	const time first_cooldown = seconds(30.f);
	const time longest_cooldown = minutes(8.f);

	const auto [known, fresh] = m_sections.try_emplace(
		current.section,
		history{ .cooldown = first_cooldown }
	);
	history& past = known->second;
	if (!fresh) {
		past.cooldown = std::min(past.cooldown * 2.f, longest_cooldown);
	}

	const stall_report report{
		.verdict = stall_verdict::report_with_stacks,
		.pulse = current.pulses,
		.suppressed = past.suppressed,
		.worst_suppressed = past.worst,
	};

	past.captured_at = now;
	past.last_stall = now;
	past.suppressed = 0;
	past.worst = time{};
	return report;
}

auto gse::watchdog::dump_pulse() -> std::uint64_t {
	return dump_pulse_count.load(std::memory_order_acquire);
}

gse::watchdog::section::section(const id section_id, const time budget) {
	if (!running.load(std::memory_order_acquire)) {
		return;
	}

	if (std::this_thread::get_id() != owner_thread.load(std::memory_order_acquire)) {
		if (!warned_off_thread.exchange(true, std::memory_order_relaxed)) {
			log::println(
				log::level::warning,
				log::category::runtime,
				"watchdog::section {} constructed off the loop thread; stall tracking skipped",
				section_id
			);
		}
		return;
	}

	m_owned = true;
	m_prev_section = active_section.load(std::memory_order_acquire);
	m_prev_budget = active_budget.load(std::memory_order_acquire);

	active_section.store(section_id, std::memory_order_release);
	active_budget.store(budget, std::memory_order_release);
	last_progress.store(system_clock::now<time>(), std::memory_order_release);
}

gse::watchdog::section::~section() {
	if (!m_owned) {
		return;
	}

	active_section.store(m_prev_section, std::memory_order_release);
	active_budget.store(m_prev_budget, std::memory_order_release);
	last_progress.store(system_clock::now<time>(), std::memory_order_release);
}
