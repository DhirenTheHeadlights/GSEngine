module gse.diag:profile_aggregator_platform;

import std;

import :profile_aggregator;

auto gse::profile::process_alive(std::uint32_t) -> bool {
	return false;
}

auto gse::profile::process_id_text() -> std::string {
	return "web";
}

auto gse::profile::prune_runs_exclusively(const std::filesystem::path& dir, const std::string_view prefix) -> void {
	prune_runs(dir, prefix);
}
