module gse.diag:profile_aggregator_platform;

import gse.log;
import gse.win32;
import std;

import :profile_aggregator;

auto gse::profile::process_alive(const std::uint32_t pid) -> bool {
	if (void* owner = win32::OpenProcess(win32::process_query_limited_information, 0, pid)) {
		win32::CloseHandle(owner);
		return true;
	}
	return false;
}

auto gse::profile::process_id_text() -> std::string {
	return std::format("{}", win32::GetCurrentProcessId());
}

auto gse::profile::prune_runs_exclusively(const std::filesystem::path& dir, const std::string_view prefix) -> void {
	void* lock = win32::CreateFileW(
		(dir / "runs.lock").wstring().c_str(),
		win32::generic_write,
		0,
		nullptr,
		win32::open_always,
		win32::file_attribute_normal,
		nullptr
	);
	if (!win32::valid_handle(lock)) {
		log::println(
			log::category::general,
			"profile: another process is pruning profile runs in {}; this run leaves retention to it",
			dir.display_string()
		);
		return;
	}

	prune_runs(dir, prefix);
	win32::CloseHandle(lock);
}
