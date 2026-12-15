export module gse.diag:watchdog;

import gse.core;
import gse.math;
import std;

export namespace gse::watchdog {
	auto start() -> void;

	auto stop() -> void;

	auto heartbeat() -> void;

	[[nodiscard]] auto dump_pulse() -> std::uint64_t;

	class section : non_copyable, non_movable {
	public:
		section(
			id section_id,
			time budget
		);

		~section();

	private:
		id m_prev_section;
		time m_prev_budget;
		bool m_owned = false;
	};

	enum class stall_verdict : std::uint8_t {
		quiet,
		suppressed,
		report,
		report_with_stacks,
	};

	struct stall_report {
		stall_verdict verdict = stall_verdict::quiet;
		int pulse = 0;
		std::size_t suppressed = 0;
		time worst_suppressed{};
	};

	class stall_tracker {
	public:
		auto observe(
			id section,
			time budget,
			time elapsed,
			time now
		) -> stall_report;

	private:
		enum class episode_stage : std::uint8_t {
			reporting,
			suppressed,
		};

		struct episode {
			id section;
			episode_stage stage = episode_stage::reporting;
			time next_pulse{};
			time worst{};
			int pulses = 0;
		};

		struct history {
			time cooldown{};
			time captured_at{};
			time last_stall{};
			std::size_t suppressed = 0;
			time worst{};
		};

		auto open_episode(
			id section,
			time budget,
			time now
		) -> void;

		auto close_episode() -> void;

		auto capture(
			const episode& current,
			time now
		) -> stall_report;

		std::flat_map<id, history> m_sections;
		std::optional<episode> m_episode;
	};
}

namespace gse::watchdog {
	auto open_stack_capture() -> void;

	auto close_stack_capture() -> void;

	auto capture_all_thread_stacks() -> std::string;
}
