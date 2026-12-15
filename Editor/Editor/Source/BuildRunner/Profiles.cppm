export module gse.ide.build:profiles;

import std;
import gse;
import gse.ide.config;

import :configs;

export namespace gse::ide::build_runner {
	enum class build_target : std::uint8_t {
		game,
		editor,
		installer,
		setup,
		launcher,
		packer,
	};

	auto is_tool(
		build_target target
	) -> bool;

	auto cmake_target(
		build_target target
	) -> std::string_view;

	auto target_name(
		build_target target
	) -> std::string_view;

	auto target_named(
		std::string_view name
	) -> std::optional<build_target>;

	struct play_session {
		std::uint8_t clients = 1;
		bool dedicated_server = false;
		bool attached = true;
		bool browser = false;
		std::uint16_t base_port = 9000;

		auto operator==(
			const play_session& other
		) const -> bool = default;
	};

	struct free_run {
		auto operator==(
			const free_run& other
		) const -> bool = default;
	};

	struct timed_run {
		time exit_after{};

		auto operator==(
			const timed_run& other
		) const -> bool = default;
	};

	struct scenario_run {
		std::string name;
		bool quiet = false;

		auto operator==(
			const scenario_run& other
		) const -> bool = default;
	};

	struct test_run {
		std::string filter;
		std::string tags;
		int repeat = 1;

		auto operator==(
			const test_run& other
		) const -> bool = default;
	};

	using run_kind = std::variant<free_run, timed_run, scenario_run, test_run>;

	struct launch_spec {
		run_kind run;
		play_session session;
		std::vector<std::string> settings;
		std::string snapshot;

		auto operator==(
			const launch_spec& other
		) const -> bool = default;
	};

	struct build_only {
		auto operator==(
			const build_only& other
		) const -> bool = default;
	};

	struct build_and_run {
		launch_spec launch;

		auto operator==(
			const build_and_run& other
		) const -> bool = default;
	};

	struct run_only {
		launch_spec launch;

		auto operator==(
			const run_only& other
		) const -> bool = default;
	};

	struct take_snapshot {
		std::string name;
		std::string from;

		auto operator==(
			const take_snapshot& other
		) const -> bool = default;
	};

	struct drop_snapshot {
		std::string name;

		auto operator==(
			const drop_snapshot& other
		) const -> bool = default;
	};

	using job = std::variant<build_only, build_and_run, run_only, take_snapshot, drop_snapshot>;

	auto launch_of(
		const job& work
	) -> const launch_spec*;

	auto launch_of(
		job& work
	) -> launch_spec*;

	auto compiles(
		const job& work
	) -> bool;

	auto takes_viewport(
		const launch_spec& launch
	) -> bool;

	auto runs_alone(
		const launch_spec& launch
	) -> bool;

	auto wants_quiet(
		const job& work
	) -> bool;

	auto job_label(
		build_target target,
		const job& work
	) -> std::string;

	struct build_profile {
		std::string name;
		std::string config;
		play_session session;

		auto operator==(
			const build_profile& other
		) const -> bool = default;
	};

	constexpr std::uint8_t max_profile_clients = 4;

	auto effective_clients(
		const play_session& session
	) -> std::uint8_t;

	auto profiles_path() -> std::filesystem::path;

	auto default_profiles() -> std::vector<build_profile>;

	auto load_profiles(
		std::vector<build_profile>& profiles,
		std::string& active
	) -> void;

	auto save_profiles(
		const std::vector<build_profile>& profiles,
		const std::string& active
	) -> void;

	auto profile_for(
		std::span<const build_profile> profiles,
		std::string_view name
	) -> const build_profile*;

	auto profile_index(
		std::span<const build_profile> profiles,
		std::string_view name
	) -> std::size_t;

	auto profile_label(
		const build_profile& profile
	) -> std::string;

	auto unique_profile_name(
		std::span<const build_profile> profiles,
		std::string_view base
	) -> std::string;
}

namespace gse::ide::build_runner {
	constexpr std::uint32_t profiles_magic = 0x47534250;
	constexpr std::uint32_t profiles_version = 2;
}

auto gse::ide::build_runner::profiles_path() -> std::filesystem::path {
	return config::project_state_dir() / "build_profiles.bin";
}

auto gse::ide::build_runner::effective_clients(const play_session& session) -> std::uint8_t {
	return session.dedicated_server ? session.clients : std::uint8_t{ 1 };
}

auto gse::ide::build_runner::launch_of(const job& work) -> const launch_spec* {
	if (const build_and_run* built = std::get_if<build_and_run>(&work)) {
		return &built->launch;
	}
	if (const run_only* run = std::get_if<run_only>(&work)) {
		return &run->launch;
	}
	return nullptr;
}

auto gse::ide::build_runner::launch_of(job& work) -> launch_spec* {
	return const_cast<launch_spec*>(launch_of(std::as_const(work)));
}

auto gse::ide::build_runner::compiles(const job& work) -> bool {
	return std::holds_alternative<build_only>(work) || std::holds_alternative<build_and_run>(work);
}

auto gse::ide::build_runner::takes_viewport(const launch_spec& launch) -> bool {
	return launch.session.attached && !std::holds_alternative<test_run>(launch.run);
}

auto gse::ide::build_runner::runs_alone(const launch_spec& launch) -> bool {
	return std::holds_alternative<scenario_run>(launch.run) || std::holds_alternative<test_run>(launch.run);
}

auto gse::ide::build_runner::wants_quiet(const job& work) -> bool {
	const launch_spec* launch = launch_of(work);
	const scenario_run* scripted = launch ? std::get_if<scenario_run>(&launch->run) : nullptr;
	return scripted && scripted->quiet;
}

auto gse::ide::build_runner::is_tool(const build_target target) -> bool {
	return target != build_target::game && target != build_target::editor;
}

auto gse::ide::build_runner::cmake_target(const build_target target) -> std::string_view {
	switch (target) {
		case build_target::editor:
			return config::editor_target;
		case build_target::installer:
			return "Installer";
		case build_target::setup:
			return "Setup";
		case build_target::launcher:
			return "Launcher";
		case build_target::packer:
			return "Packer";
		case build_target::game:
			break;
	}
	return config::game_target();
}

auto gse::ide::build_runner::target_name(const build_target target) -> std::string_view {
	switch (target) {
		case build_target::editor:
			return "editor";
		case build_target::installer:
			return "installer";
		case build_target::setup:
			return "setup";
		case build_target::launcher:
			return "launcher";
		case build_target::packer:
			return "packer";
		case build_target::game:
			break;
	}
	return "game";
}

auto gse::ide::build_runner::target_named(const std::string_view name) -> std::optional<build_target> {
	for (const build_target target : { build_target::game, build_target::editor, build_target::installer, build_target::setup, build_target::launcher, build_target::packer }) {
		if (target_name(target) == name) {
			return target;
		}
	}
	return std::nullopt;
}

auto gse::ide::build_runner::job_label(const build_target target, const job& work) -> std::string {
	if (target == build_target::editor) {
		return "Rebuild Editor";
	}
	if (is_tool(target)) {
		return "Build " + std::string(cmake_target(target));
	}
	if (const take_snapshot* taken = std::get_if<take_snapshot>(&work)) {
		return "Snapshot " + taken->name;
	}
	if (const drop_snapshot* dropped = std::get_if<drop_snapshot>(&work)) {
		return "Drop Snapshot " + dropped->name;
	}
	if (std::holds_alternative<build_only>(work)) {
		return "Build Game";
	}
	if (std::holds_alternative<build_and_run>(work)) {
		return "Build & Run";
	}
	return std::holds_alternative<test_run>(launch_of(work)->run) ? "Run Tests" : "Run Game";
}

auto gse::ide::build_runner::default_profiles() -> std::vector<build_profile> {
	return {
		{
			.name = "Play",
			.session = {
				.clients = 1,
			},
		},
		{
			.name = "Play 2 + Server",
			.session = {
				.clients = 2,
				.dedicated_server = true,
			},
		},
		{
			.name = "Play Windowed",
			.session = {
				.clients = 2,
				.dedicated_server = true,
				.attached = false,
			},
		},
	};
}

auto gse::ide::build_runner::load_profiles(std::vector<build_profile>& profiles, std::string& active) -> void {
	profiles = default_profiles();
	active = profiles.front().name;

	const std::filesystem::path path = profiles_path();
	std::ifstream in(path, std::ios::binary);
	if (!in) {
		return;
	}

	binary_reader reader(in);
	std::uint32_t magic = 0;
	std::uint32_t version = 0;
	std::uint32_t epoch = 0;
	reader & magic & version & epoch;
	if (magic != profiles_magic || epoch != archive_format_epoch) {
		log::println(log::level::warning, log::category::task, "build: '{}' is magic {:#x} epoch {}, expected magic {:#x} epoch {} - the default profiles were restored", path.generic_display_string(), magic, epoch, profiles_magic, archive_format_epoch);
		return;
	}
	if (version > profiles_version) {
		log::println(log::level::warning, log::category::task, "build: '{}' is version {}, newer than this editor's version {} - the default profiles were restored", path.generic_display_string(), version, profiles_version);
		return;
	}

	std::vector<build_profile> restored;
	std::string selected;
	reader & restored & selected;
	if (!reader.valid()) {
		log::println(log::level::error, log::category::task, "build: could not read '{}' - the default profiles were restored", path.generic_display_string());
		return;
	}

	for (const std::string& skipped : reader.skipped_fields()) {
		log::println(log::level::warning, log::category::task, "build: '{}' was written at version {}, dropping field {}", path.generic_display_string(), version, skipped);
	}

	if (restored.empty()) {
		return;
	}

	profiles = std::move(restored);
	active = profile_for(profiles, selected) != nullptr ? selected : profiles.front().name;
}

auto gse::ide::build_runner::save_profiles(const std::vector<build_profile>& profiles, const std::string& active) -> void {
	std::ostringstream out(std::ios::binary);
	binary_writer writer(out, profiles_magic, profiles_version);
	writer & profiles & active;
	layout_store::replace(profiles_path(), std::move(out).str());
}

auto gse::ide::build_runner::profile_for(const std::span<const build_profile> profiles, const std::string_view name) -> const build_profile* {
	const auto found = std::ranges::find(profiles, name, &build_profile::name);
	return found != profiles.end() ? &*found : nullptr;
}

auto gse::ide::build_runner::profile_index(const std::span<const build_profile> profiles, const std::string_view name) -> std::size_t {
	const auto found = std::ranges::find(profiles, name, &build_profile::name);
	return found != profiles.end() ? static_cast<std::size_t>(std::ranges::distance(profiles.begin(), found)) : 0;
}

auto gse::ide::build_runner::profile_label(const build_profile& profile) -> std::string {
	if (profile.config.empty() || profile.config == active_build_config()) {
		return profile.name;
	}
	return std::format("{}  [{}]", profile.name, build_config_label(profile.config));
}

auto gse::ide::build_runner::unique_profile_name(const std::span<const build_profile> profiles, const std::string_view base) -> std::string {
	if (profile_for(profiles, base) == nullptr) {
		return std::string(base);
	}
	for (std::uint32_t suffix = 2; suffix < 1000; ++suffix) {
		std::string candidate = std::format("{} {}", base, suffix);
		if (profile_for(profiles, candidate) == nullptr) {
			return candidate;
		}
	}
	return std::string(base);
}
