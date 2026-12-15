module gse.runtime:crash_response_impl;

import gse.log;
import gse.stacktrace;
import std;

import :bootstrap;
import :crash_report;
import :crash_response;

namespace gse {
	auto respond_to_crash(
		const crash_record& record
	) -> void;
}

auto gse::respond_to_crash(const crash_record& record) -> void {
	const std::filesystem::path report = write_crash_report(record);
	if (!report.empty()) {
		log::println(
			log::level::error,
			log::category::general,
			"crash: {} - report written to {}",
			record.reason,
			report
		);
		log::flush();
	}
}

auto gse::install_crash_response() -> void {
	install_crash_responder(&respond_to_crash);
}

auto gse::device_lost_simulation_requested() -> bool {
	const std::vector<std::wstring> arguments = command_line_arguments();
	return std::ranges::contains(arguments | std::views::drop(1), simulate_device_lost_option);
}
