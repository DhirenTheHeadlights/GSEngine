module gse.ide.build:inbox_impl;

import gse;
import gse.win32;
import std;

import :inbox;
import :snapshots;

namespace gse::ide::build_inbox {
	auto split_field(
		std::string_view line
	) -> std::pair<std::string_view, std::string_view>;

	auto sanitize(
		std::string_view text
	) -> std::string;

	struct wire_job {
		bool run = false;
		bool run_only = false;
		bool standalone = false;
		bool exclusive = false;
		bool tests = false;
		std::string scenario;
		time exit_after{};
		std::string test_filter;
		std::string test_tags;
		int test_repeat = 1;
		std::string snapshot;
		std::string snapshot_take;
		std::string snapshot_from;
		std::string snapshot_drop;
		std::vector<std::string> settings;
	};

	auto job_of(
		const wire_job& wire
	) -> std::expected<build_runner::job, std::string>;

	auto wire_of(
		const build_runner::job& work
	) -> wire_job;

	auto read_request(
		const std::filesystem::path& path
	) -> std::optional<request>;

	auto outlived(
		const std::filesystem::path& path,
		std::filesystem::file_time_type stamp,
		time_t<double> limit
	) -> bool;

	struct serial_writer {
		std::mutex queue_lock;
		std::mutex run_lock;
		std::deque<std::move_only_function<void()>> ops;
		bool draining = false;
	};

	auto writer() -> serial_writer&;

	auto run_queued(
		serial_writer& w
	) -> void;

	auto enqueue(
		std::move_only_function<void()> op
	) -> void;

	auto replace_file(
		const std::filesystem::path& final_path,
		const std::filesystem::path& staging,
		const std::string& contents
	) -> std::error_code;
}

auto gse::ide::build_inbox::writer() -> serial_writer& {
	static serial_writer instance;
	return instance;
}

auto gse::ide::build_inbox::run_queued(serial_writer& w) -> void {
	for (;;) {
		std::move_only_function<void()> op;
		{
			const std::scoped_lock guard(w.queue_lock);
			if (w.ops.empty()) {
				w.draining = false;
				return;
			}
			op = std::move(w.ops.front());
			w.ops.pop_front();
		}
		op();
	}
}

auto gse::ide::build_inbox::enqueue(std::move_only_function<void()> op) -> void {
	serial_writer& w = writer();
	{
		const std::scoped_lock guard(w.queue_lock);
		w.ops.push_back(std::move(op));
		if (w.draining) {
			return;
		}
		w.draining = true;
	}
	task::post_io([&w] {
		const std::scoped_lock run(w.run_lock);
		run_queued(w);
	}, trace_id<"build_inbox::write">());
}

auto gse::ide::build_inbox::flush() -> void {
	serial_writer& w = writer();
	const std::scoped_lock run(w.run_lock);
	run_queued(w);
}

auto gse::ide::build_inbox::replace_file(const std::filesystem::path& final_path, const std::filesystem::path& staging, const std::string& contents) -> std::error_code {
	std::error_code ec;
	std::filesystem::create_directories(final_path.parent_path(), ec);
	{
		std::ofstream out(staging, std::ios::binary | std::ios::trunc);
		if (!out) {
			return std::make_error_code(std::errc::io_error);
		}
		out << contents;
	}
	ec.clear();
	std::filesystem::remove(final_path, ec);
	ec.clear();
	std::filesystem::rename(staging, final_path, ec);
	return ec;
}

auto gse::ide::build_inbox::outlived(const std::filesystem::path& path, const std::filesystem::file_time_type stamp, const time_t<double> limit) -> bool {
	struct sighting {
		std::filesystem::file_time_type stamp;
		time_t<double> first_seen;
	};
	static std::mutex lock;
	static std::unordered_map<std::filesystem::path, sighting> seen;

	const auto now = system_clock::now<time_t<double>>();
	const std::scoped_lock guard(lock);
	std::erase_if(seen, [now](const auto& item) {
		return now - item.second.first_seen > hours(2.0);
	});

	auto [it, inserted] = seen.try_emplace(path, sighting{ stamp, now });
	if (!inserted && it->second.stamp != stamp) {
		it->second = sighting{ stamp, now };
		return false;
	}
	if (now - it->second.first_seen <= limit) {
		return false;
	}
	const auto file_age = std::chrono::duration_cast<std::chrono::nanoseconds>(std::filesystem::file_time_type::clock::now() - stamp);
	if (nanoseconds(static_cast<double>(file_age.count())) <= limit) {
		return false;
	}
	seen.erase(it);
	return true;
}

auto gse::ide::build_inbox::split_field(const std::string_view line) -> std::pair<std::string_view, std::string_view> {
	const std::size_t space = line.find(' ');
	if (space == std::string_view::npos) {
		return { line, {} };
	}
	std::string_view value = line.substr(space + 1);
	while (!value.empty() && (value.front() == ' ' || value.front() == '\t')) {
		value.remove_prefix(1);
	}
	return { line.substr(0, space), value };
}

auto gse::ide::build_inbox::sanitize(const std::string_view text) -> std::string {
	std::string out(text);
	for (char& c : out) {
		if (c == '\n' || c == '\r') {
			c = ' ';
		}
	}
	return out;
}

auto gse::ide::build_inbox::directory() -> std::filesystem::path {
	return gse::config::cache_dir() / "agent-build";
}

auto gse::ide::build_inbox::requests_dir() -> std::filesystem::path {
	return directory() / "requests";
}

auto gse::ide::build_inbox::results_dir() -> std::filesystem::path {
	return directory() / "results";
}

auto gse::ide::build_inbox::hibernate_dir() -> std::filesystem::path {
	return directory() / "hibernate";
}

auto gse::ide::build_inbox::presence_dir() -> std::filesystem::path {
	return directory() / "active";
}

auto gse::ide::build_inbox::publish_presence(const presence& active) -> void {
	std::string contents = std::format("agent {}\nname {}\ntree {}\n", active.agent, sanitize(active.name), active.tree);
	enqueue([final_path = presence_dir() / (active.agent + ".txt"), staging = presence_dir() / (active.agent + ".partial"), contents = std::move(contents)] {
		replace_file(final_path, staging, contents);
	});
}

auto gse::ide::build_inbox::clear_presence(const std::string_view agent) -> void {
	enqueue([path = presence_dir() / (std::string(agent) + ".txt")] {
		std::error_code ec;
		std::filesystem::remove(path, ec);
	});
}

auto gse::ide::build_inbox::lease_path() -> std::filesystem::path {
	return directory() / "quiet_lease.txt";
}

auto gse::ide::build_inbox::claim_lease(const lease_record& held) -> std::shared_ptr<lease_answer> {
	auto answer = std::make_shared<lease_answer>();
	std::string contents = std::format("id {}\nagent {}\neditor {}\n", held.id, held.agent, win32::GetCurrentProcessId());
	enqueue([answer, dir = directory(), path = lease_path(), contents = std::move(contents)] {
		std::error_code ec;
		std::filesystem::create_directories(dir, ec);
		if (const os::unique_handle file(win32::CreateFileW(path.wstring().c_str(), win32::generic_write, 0, nullptr, win32::create_new, win32::file_attribute_normal, nullptr)); file.valid()) {
			win32::DWORD written = 0;
			answer->held = win32::WriteFile(file.handle(), contents.data(), static_cast<win32::DWORD>(contents.size()), &written, nullptr) && written == contents.size();
		}
		answer->done.store(true, std::memory_order_release);
	});
	return answer;
}

auto gse::ide::build_inbox::publish_lease(const lease_record& held) -> std::shared_ptr<lease_answer> {
	auto answer = std::make_shared<lease_answer>();
	std::string contents = std::format("id {}\nagent {}\neditor {}\n", held.id, held.agent, win32::GetCurrentProcessId());
	enqueue([answer, path = lease_path(), contents = std::move(contents)] {
		{
			std::fstream out(path, std::ios::binary | std::ios::in | std::ios::out);
			if (out) {
				out << contents;
				out.close();
				if (out) {
					std::error_code ec;
					std::filesystem::resize_file(path, contents.size(), ec);
					answer->held = !ec;
				}
			}
		}
		answer->done.store(true, std::memory_order_release);
	});
	return answer;
}

auto gse::ide::build_inbox::clear_lease(const std::string_view id) -> void {
	enqueue([path = lease_path(), id = std::string(id)] {
		bool ours = false;
		{
			std::ifstream in(path, std::ios::binary);
			std::string line;
			while (in && std::getline(in, line)) {
				if (!line.empty() && line.back() == '\r') {
					line.pop_back();
				}
				if (const auto [key, value] = split_field(line); key == "id") {
					ours = value == id;
				}
			}
		}
		if (ours) {
			std::error_code ec;
			std::filesystem::remove(path, ec);
		}
	});
}

auto gse::ide::build_inbox::take_foreign_lease() -> std::optional<lease_record> {
	const std::filesystem::path path = lease_path();
	std::error_code ec;
	const std::filesystem::file_time_type stamp = std::filesystem::last_write_time(path, ec);
	if (ec) {
		return std::nullopt;
	}
	if (outlived(path, stamp, seconds(30.0))) {
		std::filesystem::remove(path, ec);
		return std::nullopt;
	}

	lease_record parsed;
	std::ifstream in(path, std::ios::binary);
	std::string line;
	while (in && std::getline(in, line)) {
		if (!line.empty() && line.back() == '\r') {
			line.pop_back();
		}
		const auto [key, value] = split_field(line);
		if (key == "id") {
			parsed.id.assign(value);
		}
		else if (key == "agent") {
			parsed.agent.assign(value);
		}
		else if (key == "editor") {
			std::from_chars(value.data(), value.data() + value.size(), parsed.editor);
		}
	}

	if (parsed.id.empty() || parsed.editor == win32::GetCurrentProcessId()) {
		return std::nullopt;
	}
	return parsed;
}

auto gse::ide::build_inbox::publish_step_gate(const std::filesystem::path& final_path, const std::string_view refusal) -> void {
	if (refusal.empty()) {
		enqueue([final_path] {
			std::error_code ec;
			std::filesystem::remove(final_path, ec);
		});
		return;
	}
	std::filesystem::path staging = final_path;
	staging.replace_extension(".partial");
	enqueue([final_path, staging = std::move(staging), contents = std::string(refusal)] {
		replace_file(final_path, staging, contents);
	});
}

auto gse::ide::build_inbox::take_presence() -> std::vector<presence> {
	const std::filesystem::path dir = presence_dir();
	std::error_code ec;
	if (!std::filesystem::exists(dir, ec) || ec) {
		return {};
	}

	const time_t<double> abandoned = seconds(30.0);

	std::vector<presence> out;
	for (const std::filesystem::directory_entry& entry : std::filesystem::directory_iterator(dir, std::filesystem::directory_options::skip_permission_denied, ec)) {
		if (entry.path().extension() != ".txt") {
			continue;
		}

		std::error_code stamp_ec;
		const std::filesystem::file_time_type stamp = std::filesystem::last_write_time(entry.path(), stamp_ec);
		if (!stamp_ec && outlived(entry.path(), stamp, abandoned)) {
			std::filesystem::remove(entry.path(), ec);
			continue;
		}

		presence parsed;
		std::ifstream in(entry.path(), std::ios::binary);
		std::string line;
		while (in && std::getline(in, line)) {
			if (!line.empty() && line.back() == '\r') {
				line.pop_back();
			}
			const auto [key, value] = split_field(line);
			if (key == "agent") {
				parsed.agent.assign(value);
			}
			else if (key == "name") {
				parsed.name.assign(value);
			}
			else if (key == "tree") {
				parsed.tree.assign(value);
			}
		}

		if (!parsed.agent.empty()) {
			out.push_back(std::move(parsed));
		}
	}
	return out;
}

auto gse::ide::build_inbox::peek_hibernations() -> std::vector<hibernate_request> {
	const std::filesystem::path dir = hibernate_dir();
	std::error_code ec;
	if (!std::filesystem::exists(dir, ec) || ec) {
		return {};
	}

	const time_t<double> abandoned = minutes(5.0);

	std::vector<hibernate_request> out;
	for (const std::filesystem::directory_entry& entry : std::filesystem::directory_iterator(dir, std::filesystem::directory_options::skip_permission_denied, ec)) {
		if (entry.path().extension() != ".txt") {
			continue;
		}

		std::error_code stamp_ec;
		const std::filesystem::file_time_type stamp = std::filesystem::last_write_time(entry.path(), stamp_ec);
		if (!stamp_ec && outlived(entry.path(), stamp, abandoned)) {
			log::println(log::level::warning, log::category::task, "build inbox: dropping '{}' - no editor claimed it, so no project here owns that chat", entry.path());
			std::filesystem::remove(entry.path(), ec);
			continue;
		}

		hibernate_request parsed;
		bool in_prompt = false;
		{
			std::ifstream in(entry.path(), std::ios::binary);
			std::string line;
			while (in && std::getline(in, line)) {
				if (!line.empty() && line.back() == '\r') {
					line.pop_back();
				}
				if (in_prompt) {
					if (!parsed.prompt.empty()) {
						parsed.prompt += '\n';
					}
					parsed.prompt += line;
					continue;
				}
				if (line == "prompt") {
					in_prompt = true;
					continue;
				}
				const auto [key, value] = split_field(line);
				if (key == "id") {
					parsed.id.assign(value);
				}
				else if (key == "agent") {
					parsed.agent.assign(value);
				}
				else if (key == "cwd") {
					parsed.cwd.assign(value);
				}
			}
		}

		if (parsed.id.empty() || parsed.agent.empty() || parsed.id != entry.path().stem().generic_display_string()) {
			log::println(log::level::warning, log::category::task, "build inbox: '{}' is not a usable hibernate request", entry.path());
			std::filesystem::remove(entry.path(), ec);
			continue;
		}
		out.push_back(std::move(parsed));
	}
	return out;
}

auto gse::ide::build_inbox::read_request(const std::filesystem::path& path) -> std::optional<request> {
	std::vector<std::string> lines;
	{
		std::ifstream in(path, std::ios::binary);
		if (!in) {
			return std::nullopt;
		}
		std::string line;
		while (std::getline(in, line)) {
			if (!line.empty() && line.back() == '\r') {
				line.pop_back();
			}
			if (!line.empty()) {
				lines.push_back(std::move(line));
			}
		}
	}

	request parsed;
	wire_job wire;
	const auto flag = [](const std::string_view value) {
		return value == "1" || value == "true";
	};
	for (const std::string& line : lines) {
		const auto [key, value] = split_field(line);
		if (key == "id") {
			parsed.id.assign(value);
		}
		else if (key == "agent") {
			parsed.agent.assign(value);
		}
		else if (key == "target") {
			parsed.target.assign(value);
		}
		else if (key == "tree") {
			parsed.tree.assign(value);
		}
		else if (key == "profile") {
			parsed.profile.assign(value);
		}
		else if (key == "config") {
			parsed.config.assign(value);
		}
		else if (key == "cwd") {
			parsed.cwd.assign(value);
		}
		else if (key == "project") {
			parsed.project.assign(value);
		}
		else if (key == "run") {
			wire.run = flag(value);
		}
		else if (key == "run_only") {
			wire.run_only = flag(value);
		}
		else if (key == "standalone") {
			wire.standalone = flag(value);
		}
		else if (key == "exclusive") {
			wire.exclusive = flag(value);
		}
		else if (key == "tests") {
			wire.tests = flag(value);
		}
		else if (key == "scenario") {
			wire.scenario.assign(value);
		}
		else if (key == "exit_after") {
			parse(value, wire.exit_after);
		}
		else if (key == "test_filter") {
			wire.test_filter.assign(value);
		}
		else if (key == "test_tags") {
			wire.test_tags.assign(value);
		}
		else if (key == "test_repeat") {
			std::from_chars(value.data(), value.data() + value.size(), wire.test_repeat);
		}
		else if (key == "snapshot") {
			wire.snapshot.assign(value);
		}
		else if (key == "snapshot_take") {
			wire.snapshot_take.assign(value);
		}
		else if (key == "snapshot_from") {
			wire.snapshot_from.assign(value);
		}
		else if (key == "snapshot_drop") {
			wire.snapshot_drop.assign(value);
		}
		else if (key == "setting" && !value.empty()) {
			wire.settings.emplace_back(value);
		}
	}

	parsed.work = job_of(wire);
	if (parsed.id != path.stem().generic_display_string()) {
		log::println(log::level::warning, log::category::task, "build inbox: '{}' does not name itself, so there is nobody to answer", path);
		return std::nullopt;
	}
	if (parsed.target.empty()) {
		parsed.target = "game";
	}
	return parsed;
}

auto gse::ide::build_inbox::peek_requests() -> std::vector<request> {
	const std::filesystem::path dir = requests_dir();
	std::error_code ec;
	if (!std::filesystem::exists(dir, ec) || ec) {
		return {};
	}

	std::vector<std::pair<std::filesystem::file_time_type, std::filesystem::path>> found;
	for (const std::filesystem::directory_entry& entry : std::filesystem::directory_iterator(dir, std::filesystem::directory_options::skip_permission_denied, ec)) {
		if (entry.path().extension() != ".txt") {
			continue;
		}
		std::error_code stamp_ec;
		found.emplace_back(std::filesystem::last_write_time(entry.path(), stamp_ec), entry.path());
	}
	std::ranges::sort(found, {}, &std::pair<std::filesystem::file_time_type, std::filesystem::path>::first);

	std::vector<request> out;
	for (const auto& [_, path] : found) {
		std::optional<request> parsed = read_request(path);
		if (!parsed) {
			std::filesystem::remove(path, ec);
			continue;
		}
		out.push_back(std::move(*parsed));
	}
	return out;
}

auto gse::ide::build_inbox::consume_request(const std::string_view id) -> void {
	enqueue([path = requests_dir() / (std::string(id) + ".txt")] {
		std::error_code ec;
		std::filesystem::remove(path, ec);
	});
}

auto gse::ide::build_inbox::consume_hibernation(const std::string_view id) -> void {
	enqueue([path = hibernate_dir() / (std::string(id) + ".txt")] {
		std::error_code ec;
		std::filesystem::remove(path, ec);
	});
}

auto gse::ide::build_inbox::job_of(const wire_job& wire) -> std::expected<build_runner::job, std::string> {
	for (const std::string_view name : { std::string_view(wire.snapshot), std::string_view(wire.snapshot_take), std::string_view(wire.snapshot_from), std::string_view(wire.snapshot_drop) }) {
		if (!name.empty() && !snapshots::valid_name(name)) {
			return std::unexpected(std::format("'{}' is not a snapshot name - use letters, digits, '_' and '-', at most {} of them", name, snapshots::max_name_length));
		}
	}
	if (wire.exclusive && (!wire.run_only || wire.scenario.empty())) {
		return std::unexpected("exclusive is only for a scenario run (gse_run with scenario) - the quiet-machine lease exists for benchmark measurements, not builds or free runs");
	}
	if (!wire.snapshot_take.empty()) {
		return build_runner::take_snapshot{
			.name = wire.snapshot_take,
			.from = wire.snapshot_from,
		};
	}
	if (!wire.snapshot_drop.empty()) {
		return build_runner::drop_snapshot{
			.name = wire.snapshot_drop,
		};
	}
	if (!wire.run && !wire.run_only) {
		return build_runner::build_only{};
	}

	const bool timed = wire.exit_after > time{};
	if (wire.tests && (!wire.scenario.empty() || timed)) {
		return std::unexpected("a run is the engine tests, a scenario or a timed run - ask for one of them");
	}

	build_runner::launch_spec launch{
		.session = {
			.attached = !wire.standalone,
		},
		.settings = wire.settings,
		.snapshot = wire.snapshot,
	};
	if (wire.tests) {
		launch.run = build_runner::test_run{
			.filter = wire.test_filter,
			.tags = wire.test_tags,
			.repeat = wire.test_repeat,
		};
	}
	else if (!wire.scenario.empty()) {
		launch.run = build_runner::scenario_run{
			.name = wire.scenario,
			.quiet = wire.exclusive,
		};
	}
	else if (timed) {
		launch.run = build_runner::timed_run{
			.exit_after = wire.exit_after,
		};
	}

	if (!wire.snapshot.empty() && !build_runner::runs_alone(launch)) {
		return std::unexpected("a snapshot runs a scenario or the engine tests only - a free run would write the owner's settings from a pinned binary");
	}
	if (!wire.snapshot.empty() && !wire.run_only) {
		return std::unexpected("a snapshot is never rebuilt, so it runs through gse_run and not as the run after a build");
	}

	if (wire.run_only) {
		return build_runner::run_only{
			.launch = std::move(launch),
		};
	}
	return build_runner::build_and_run{
		.launch = std::move(launch),
	};
}

auto gse::ide::build_inbox::wire_of(const build_runner::job& work) -> wire_job {
	if (const build_runner::take_snapshot* taken = std::get_if<build_runner::take_snapshot>(&work)) {
		return {
			.snapshot_take = taken->name,
			.snapshot_from = taken->from,
		};
	}
	if (const build_runner::drop_snapshot* dropped = std::get_if<build_runner::drop_snapshot>(&work)) {
		return {
			.snapshot_drop = dropped->name,
		};
	}

	const build_runner::launch_spec* launch = build_runner::launch_of(work);
	if (!launch) {
		return {};
	}

	wire_job wire{
		.run = true,
		.run_only = std::holds_alternative<build_runner::run_only>(work),
		.standalone = !launch->session.attached,
		.snapshot = launch->snapshot,
		.settings = launch->settings,
	};
	if (const build_runner::scenario_run* scripted = std::get_if<build_runner::scenario_run>(&launch->run)) {
		wire.scenario = scripted->name;
		wire.exclusive = scripted->quiet;
	}
	else if (const build_runner::timed_run* timed = std::get_if<build_runner::timed_run>(&launch->run)) {
		wire.exit_after = timed->exit_after;
	}
	else if (const build_runner::test_run* tests = std::get_if<build_runner::test_run>(&launch->run)) {
		wire.tests = true;
		wire.test_filter = tests->filter;
		wire.test_tags = tests->tags;
		wire.test_repeat = tests->repeat;
	}
	return wire;
}

auto gse::ide::build_inbox::restore(const request& pending) -> void {
	const wire_job wire = wire_of(*pending.work);

	std::ostringstream out;
	out << "id " << pending.id << '\n';
	out << "agent " << pending.agent << '\n';
	out << "target " << pending.target << '\n';
	out << "run " << (wire.run ? '1' : '0') << '\n';
	out << "run_only " << (wire.run_only ? '1' : '0') << '\n';
	out << "standalone " << (wire.standalone ? '1' : '0') << '\n';
	out << "exclusive " << (wire.exclusive ? '1' : '0') << '\n';
	out << "tree " << pending.tree << '\n';
	out << "profile " << pending.profile << '\n';
	out << "config " << pending.config << '\n';
	out << "cwd " << pending.cwd.generic_display_string() << '\n';
	out << "project " << pending.project.generic_display_string() << '\n';
	if (!wire.scenario.empty()) {
		out << "scenario " << sanitize(wire.scenario) << '\n';
	}
	if (wire.exit_after > time{}) {
		out << std::format("exit_after {::s}\n", wire.exit_after);
	}
	if (wire.tests) {
		out << "tests 1\n";
		out << "test_filter " << sanitize(wire.test_filter) << '\n';
		out << "test_tags " << sanitize(wire.test_tags) << '\n';
		out << "test_repeat " << wire.test_repeat << '\n';
	}
	if (!wire.snapshot.empty()) {
		out << "snapshot " << wire.snapshot << '\n';
	}
	if (!wire.snapshot_take.empty()) {
		out << "snapshot_take " << wire.snapshot_take << '\n';
	}
	if (!wire.snapshot_from.empty()) {
		out << "snapshot_from " << wire.snapshot_from << '\n';
	}
	if (!wire.snapshot_drop.empty()) {
		out << "snapshot_drop " << wire.snapshot_drop << '\n';
	}
	for (const std::string& assignment : wire.settings) {
		out << "setting " << sanitize(assignment) << '\n';
	}

	enqueue([final_path = requests_dir() / (pending.id + ".txt"), staging = requests_dir() / (pending.id + ".partial"), contents = std::move(out).str(), id = pending.id] {
		if (const std::error_code ec = replace_file(final_path, staging, contents)) {
			log::println(log::level::warning, log::category::task, "build inbox: could not hand '{}' to the next editor ({})", id, ec.message());
		}
	});
}

auto gse::ide::build_inbox::withdraw(const std::string_view id) -> void {
	enqueue([path = results_dir() / (std::string(id) + ".txt")] {
		std::error_code ec;
		std::filesystem::remove(path, ec);
	});
}

auto gse::ide::build_inbox::publish(const result& outcome) -> void {
	std::ostringstream out;
	out << "id " << outcome.id << '\n';
	out << "status " << enum_to_string(outcome.outcome) << '\n';
	out << "owned " << outcome.owned << '\n';
	for (const std::string& line : outcome.lines) {
		out << sanitize(line) << '\n';
	}

	enqueue([final_path = results_dir() / (outcome.id + ".txt"), staging = results_dir() / (outcome.id + ".partial"), contents = std::move(out).str()] {
		if (const std::error_code ec = replace_file(final_path, staging, contents)) {
			log::println(log::level::warning, log::category::task, "build inbox: could not publish '{}' ({})", final_path, ec.message());
		}
	});
}

auto gse::ide::build_inbox::exits_dir() -> std::filesystem::path {
	return directory() / "exits";
}

auto gse::ide::build_inbox::publish_exit(const std::uint32_t pid, const std::uint32_t exit_code, const std::span<const std::string> tail) -> void {
	const std::filesystem::path dir = exits_dir();

	task::post_io([dir] {
		const time_t<double> kept = hours(1.0);
		std::error_code list_ec;
		for (const std::filesystem::directory_entry& entry : std::filesystem::directory_iterator(dir, std::filesystem::directory_options::skip_permission_denied, list_ec)) {
			std::error_code stamp_ec;
			const std::filesystem::file_time_type stamp = std::filesystem::last_write_time(entry.path(), stamp_ec);
			if (!stamp_ec && outlived(entry.path(), stamp, kept)) {
				std::filesystem::remove(entry.path(), stamp_ec);
			}
		}
	}, trace_id<"build_inbox::exits_prune">());

	std::string contents = std::format("pid {}\nexit_code {}\n", pid, exit_code);
	for (const std::string& line : tail) {
		contents += std::format("| {}\n", sanitize(line));
	}
	enqueue([final_path = dir / std::format("{}.txt", pid), staging = dir / std::format("{}.partial", pid), contents = std::move(contents)] {
		if (const std::error_code ec = replace_file(final_path, staging, contents)) {
			log::println(log::level::warning, log::category::task, "build inbox: could not publish '{}' ({})", final_path, ec.message());
		}
	});
}

auto gse::ide::build_inbox::queries_dir() -> std::filesystem::path {
	return directory() / "queries";
}

auto gse::ide::build_inbox::consume_symbol_query(const std::string_view id) -> void {
	std::error_code ec;
	std::filesystem::remove(queries_dir() / (std::string(id) + ".txt"), ec);
}

auto gse::ide::build_inbox::peek_symbol_queries() -> std::vector<symbol_query> {
	const std::filesystem::path dir = queries_dir();
	std::error_code ec;
	if (!std::filesystem::exists(dir, ec) || ec) {
		return {};
	}

	const time_t<double> abandoned = seconds(60.0);

	std::vector<symbol_query> out;
	for (const std::filesystem::directory_entry& entry : std::filesystem::directory_iterator(dir, std::filesystem::directory_options::skip_permission_denied, ec)) {
		if (entry.path().extension() != ".txt") {
			continue;
		}

		std::error_code stamp_ec;
		const std::filesystem::file_time_type stamp = std::filesystem::last_write_time(entry.path(), stamp_ec);
		if (!stamp_ec && outlived(entry.path(), stamp, abandoned)) {
			std::filesystem::remove(entry.path(), ec);
			continue;
		}

		symbol_query parsed;
		{
			std::ifstream in(entry.path(), std::ios::binary);
			std::string line;
			while (in && std::getline(in, line)) {
				if (!line.empty() && line.back() == '\r') {
					line.pop_back();
				}
				const auto [key, value] = split_field(line);
				if (key == "id") {
					parsed.id.assign(value);
				}
				else if (key == "agent") {
					parsed.agent.assign(value);
				}
				else if (key == "name") {
					parsed.name.assign(value);
				}
				else if (key == "file") {
					parsed.file.assign(value);
				}
				else if (key == "cwd") {
					parsed.cwd.assign(value);
				}
				else if (key == "project") {
					parsed.project.assign(value);
				}
				else if (key == "sites") {
					std::from_chars(value.data(), value.data() + value.size(), parsed.sites);
				}
				else if (key == "lines") {
					std::from_chars(value.data(), value.data() + value.size(), parsed.lines);
				}
				else if (key == "body") {
					parsed.body = value == "1" || value == "true";
				}
				else if (key == "refs") {
					parsed.refs = value == "1" || value == "true";
				}
			}
		}

		if (parsed.id.empty() || parsed.id != entry.path().stem().generic_display_string()) {
			log::println(log::level::warning, log::category::task, "build inbox: '{}' is not a usable symbol query", entry.path());
			std::filesystem::remove(entry.path(), ec);
			continue;
		}
		if (parsed.name.empty() && parsed.file.empty()) {
			log::println(log::level::warning, log::category::task, "build inbox: symbol query '{}' names neither a symbol nor a file", entry.path());
			std::filesystem::remove(entry.path(), ec);
			continue;
		}
		out.push_back(std::move(parsed));
	}
	return out;
}

auto gse::ide::build_inbox::panels_dir() -> std::filesystem::path {
	return directory() / "panels";
}

auto gse::ide::build_inbox::consume_panel_query(const std::string_view id) -> void {
	std::error_code ec;
	std::filesystem::remove(panels_dir() / (std::string(id) + ".txt"), ec);
}

auto gse::ide::build_inbox::peek_panel_queries() -> std::vector<panel_query> {
	const std::filesystem::path dir = panels_dir();
	std::error_code ec;
	if (!std::filesystem::exists(dir, ec) || ec) {
		return {};
	}

	const time_t<double> abandoned = seconds(60.0);

	std::vector<panel_query> out;
	for (const std::filesystem::directory_entry& entry : std::filesystem::directory_iterator(dir, std::filesystem::directory_options::skip_permission_denied, ec)) {
		if (entry.path().extension() != ".txt") {
			continue;
		}

		std::error_code stamp_ec;
		const std::filesystem::file_time_type stamp = std::filesystem::last_write_time(entry.path(), stamp_ec);
		if (!stamp_ec && outlived(entry.path(), stamp, abandoned)) {
			std::filesystem::remove(entry.path(), ec);
			continue;
		}

		panel_query parsed;
		{
			std::ifstream in(entry.path(), std::ios::binary);
			std::string line;
			while (in && std::getline(in, line)) {
				if (!line.empty() && line.back() == '\r') {
					line.pop_back();
				}
				const auto [key, value] = split_field(line);
				if (key == "id") {
					parsed.id.assign(value);
				}
				else if (key == "agent") {
					parsed.agent.assign(value);
				}
				else if (key == "panel") {
					parsed.panel.assign(value);
				}
				else if (key == "cwd") {
					parsed.cwd.assign(value);
				}
				else if (key == "project") {
					parsed.project.assign(value);
				}
				else if (key == "rows") {
					std::from_chars(value.data(), value.data() + value.size(), parsed.rows);
				}
			}
		}

		if (parsed.id.empty() || parsed.id != entry.path().stem().generic_display_string()) {
			log::println(log::level::warning, log::category::task, "build inbox: '{}' is not a usable panel query", entry.path());
			std::filesystem::remove(entry.path(), ec);
			continue;
		}
		out.push_back(std::move(parsed));
	}
	return out;
}

auto gse::ide::build_inbox::formats_dir() -> std::filesystem::path {
	return directory() / "formats";
}

auto gse::ide::build_inbox::consume_format_request(const std::string_view id) -> void {
	std::error_code ec;
	std::filesystem::remove(formats_dir() / (std::string(id) + ".txt"), ec);
}

auto gse::ide::build_inbox::peek_format_requests() -> std::vector<format_request> {
	const std::filesystem::path dir = formats_dir();
	std::error_code ec;
	if (!std::filesystem::exists(dir, ec) || ec) {
		return {};
	}

	const time_t<double> abandoned = seconds(60.0);

	std::vector<format_request> out;
	for (const std::filesystem::directory_entry& entry : std::filesystem::directory_iterator(dir, std::filesystem::directory_options::skip_permission_denied, ec)) {
		if (entry.path().extension() != ".txt") {
			continue;
		}

		std::error_code stamp_ec;
		const std::filesystem::file_time_type stamp = std::filesystem::last_write_time(entry.path(), stamp_ec);
		if (!stamp_ec && outlived(entry.path(), stamp, abandoned)) {
			std::filesystem::remove(entry.path(), ec);
			continue;
		}

		format_request parsed;
		{
			std::ifstream in(entry.path(), std::ios::binary);
			std::string line;
			while (in && std::getline(in, line)) {
				if (!line.empty() && line.back() == '\r') {
					line.pop_back();
				}
				const auto [key, value] = split_field(line);
				if (key == "id") {
					parsed.id.assign(value);
				}
				else if (key == "agent") {
					parsed.agent.assign(value);
				}
				else if (key == "file") {
					parsed.file.assign(value);
				}
				else if (key == "cwd") {
					parsed.cwd.assign(value);
				}
				else if (key == "project") {
					parsed.project.assign(value);
				}
				else if (key == "dry") {
					parsed.dry_run = value == "1" || value == "true";
				}
			}
		}

		if (parsed.id.empty() || parsed.id != entry.path().stem().generic_display_string() || parsed.file.empty()) {
			log::println(log::level::warning, log::category::task, "build inbox: '{}' is not a usable format request", entry.path());
			std::filesystem::remove(entry.path(), ec);
			continue;
		}
		out.push_back(std::move(parsed));
	}
	return out;
}

auto gse::ide::build_inbox::packages_dir() -> std::filesystem::path {
	return directory() / "package";
}

auto gse::ide::build_inbox::consume_package_request(const std::string_view id) -> void {
	std::error_code ec;
	std::filesystem::remove(packages_dir() / (std::string(id) + ".txt"), ec);
}

auto gse::ide::build_inbox::peek_package_requests() -> std::vector<package_request> {
	const std::filesystem::path dir = packages_dir();
	std::error_code ec;
	if (!std::filesystem::exists(dir, ec) || ec) {
		return {};
	}

	const time_t<double> abandoned = minutes(5.0);

	std::vector<package_request> out;
	for (const std::filesystem::directory_entry& entry : std::filesystem::directory_iterator(dir, std::filesystem::directory_options::skip_permission_denied, ec)) {
		if (entry.path().extension() != ".txt") {
			continue;
		}

		std::error_code stamp_ec;
		const std::filesystem::file_time_type stamp = std::filesystem::last_write_time(entry.path(), stamp_ec);
		if (!stamp_ec && outlived(entry.path(), stamp, abandoned)) {
			std::filesystem::remove(entry.path(), ec);
			continue;
		}

		package_request parsed;
		{
			std::ifstream in(entry.path(), std::ios::binary);
			std::string line;
			while (in && std::getline(in, line)) {
				if (!line.empty() && line.back() == '\r') {
					line.pop_back();
				}
				const auto [key, value] = split_field(line);
				if (key == "id") {
					parsed.id.assign(value);
				}
				else if (key == "agent") {
					parsed.agent.assign(value);
				}
				else if (key == "cwd") {
					parsed.cwd.assign(value);
				}
				else if (key == "project") {
					parsed.project.assign(value);
				}
				else if (key == "kind") {
					enum_from_string(value, parsed.kind);
				}
				else if (key == "scenario") {
					parsed.scenario.assign(value);
				}
			}
		}

		if (parsed.id.empty() || parsed.id != entry.path().stem().generic_display_string()) {
			log::println(log::level::warning, log::category::task, "build inbox: '{}' is not a usable package request", entry.path());
			std::filesystem::remove(entry.path(), ec);
			continue;
		}
		out.push_back(std::move(parsed));
	}
	return out;
}

auto gse::ide::build_inbox::phases_dir() -> std::filesystem::path {
	return directory() / "phases";
}

auto gse::ide::build_inbox::consume_phase_report(const std::string_view id) -> void {
	std::error_code ec;
	std::filesystem::remove(phases_dir() / (std::string(id) + ".txt"), ec);
}

auto gse::ide::build_inbox::peek_phase_reports() -> std::vector<phase_report> {
	const std::filesystem::path dir = phases_dir();
	std::error_code ec;
	if (!std::filesystem::exists(dir, ec) || ec) {
		return {};
	}

	const time_t<double> abandoned = minutes(5.0);

	std::vector<phase_report> out;
	for (const std::filesystem::directory_entry& entry : std::filesystem::directory_iterator(dir, std::filesystem::directory_options::skip_permission_denied, ec)) {
		if (entry.path().extension() != ".txt") {
			continue;
		}

		std::error_code stamp_ec;
		const std::filesystem::file_time_type stamp = std::filesystem::last_write_time(entry.path(), stamp_ec);
		if (!stamp_ec && outlived(entry.path(), stamp, abandoned)) {
			log::println(log::level::warning, log::category::task, "build inbox: dropping '{}' - no editor claimed it, so no project here owns that chat", entry.path());
			std::filesystem::remove(entry.path(), ec);
			continue;
		}

		phase_report parsed;
		bool in_summary = false;
		{
			std::ifstream in(entry.path(), std::ios::binary);
			std::string line;
			while (in && std::getline(in, line)) {
				if (!line.empty() && line.back() == '\r') {
					line.pop_back();
				}
				if (in_summary) {
					if (!parsed.summary.empty()) {
						parsed.summary += '\n';
					}
					parsed.summary += line;
					continue;
				}
				if (line == "summary") {
					in_summary = true;
					continue;
				}
				if (constexpr std::string_view diagnosis_key = "diagnosis"; line.starts_with(diagnosis_key) && (line.size() == diagnosis_key.size() || line[diagnosis_key.size()] == ' ')) {
					std::string& into = parsed.diagnosis ? *parsed.diagnosis += '\n' : parsed.diagnosis.emplace();
					into += std::string_view(line).substr(std::min(line.size(), diagnosis_key.size() + 1));
					continue;
				}
				const auto [key, value] = split_field(line);
				if (key == "id") {
					parsed.id.assign(value);
				}
				else if (key == "agent") {
					parsed.agent.assign(value);
				}
				else if (key == "cwd") {
					parsed.cwd.assign(value);
				}
				else if (key == "findings") {
					std::from_chars(value.data(), value.data() + value.size(), parsed.findings);
				}
				else if (key == "next") {
					parsed.next.assign(value);
				}
				else if (key == "goal") {
					parsed.goal.assign(value);
				}
				else if (key == "step") {
					parsed.steps.push_back({ .text = std::string(value) });
				}
				else if (key == "file" && !parsed.steps.empty()) {
					parsed.steps.back().files.emplace_back(value);
				}
				else if (key == "criterion") {
					const auto [state, rest] = split_field(value);
					const auto [label, note] = split_field(rest);
					parsed.criteria.push_back({ .id = std::string(label), .state = std::string(state), .note = std::string(note) });
				}
			}
		}

		if (parsed.id.empty() || parsed.agent.empty() || parsed.id != entry.path().stem().generic_display_string()) {
			log::println(log::level::warning, log::category::task, "build inbox: '{}' is not a usable phase report", entry.path());
			std::filesystem::remove(entry.path(), ec);
			continue;
		}
		out.push_back(std::move(parsed));
	}
	return out;
}

auto gse::ide::build_inbox::awaits_dir() -> std::filesystem::path {
	return directory() / "await";
}

auto gse::ide::build_inbox::consume_await(const std::string_view id) -> void {
	std::error_code ec;
	std::filesystem::remove(awaits_dir() / (std::string(id) + ".txt"), ec);
}

auto gse::ide::build_inbox::peek_awaits() -> std::vector<await_request> {
	const std::filesystem::path dir = awaits_dir();
	std::error_code ec;
	if (!std::filesystem::exists(dir, ec) || ec) {
		return {};
	}

	const time_t<double> abandoned = minutes(5.0);

	std::vector<await_request> out;
	for (const std::filesystem::directory_entry& entry : std::filesystem::directory_iterator(dir, std::filesystem::directory_options::skip_permission_denied, ec)) {
		if (entry.path().extension() != ".txt") {
			continue;
		}

		std::error_code stamp_ec;
		const std::filesystem::file_time_type stamp = std::filesystem::last_write_time(entry.path(), stamp_ec);
		if (!stamp_ec && outlived(entry.path(), stamp, abandoned)) {
			log::println(log::level::warning, log::category::task, "build inbox: dropping '{}' - no editor claimed it, so no project here owns that chat", entry.path());
			std::filesystem::remove(entry.path(), ec);
			continue;
		}

		await_request parsed;
		bool in_then = false;
		{
			std::ifstream in(entry.path(), std::ios::binary);
			std::string line;
			while (in && std::getline(in, line)) {
				if (!line.empty() && line.back() == '\r') {
					line.pop_back();
				}
				if (in_then) {
					if (!parsed.then.empty()) {
						parsed.then += '\n';
					}
					parsed.then += line;
					continue;
				}
				if (line == "then") {
					in_then = true;
					continue;
				}
				const auto [key, value] = split_field(line);
				if (key == "id") {
					parsed.id.assign(value);
				}
				else if (key == "agent") {
					parsed.agent.assign(value);
				}
				else if (key == "cwd") {
					parsed.cwd.assign(value);
				}
				else if (key == "pid") {
					std::uint32_t pid = 0;
					if (std::from_chars(value.data(), value.data() + value.size(), pid).ec == std::errc{}) {
						parsed.pid = pid;
					}
				}
				else if (key == "file") {
					parsed.file.assign(value);
				}
				else if (key == "wait") {
					parse(value, parsed.wait);
				}
			}
		}

		if (parsed.id.empty() || parsed.agent.empty() || parsed.id != entry.path().stem().generic_display_string()) {
			log::println(log::level::warning, log::category::task, "build inbox: '{}' is not a usable await request", entry.path());
			std::filesystem::remove(entry.path(), ec);
			continue;
		}
		out.push_back(std::move(parsed));
	}
	return out;
}

auto gse::ide::build_inbox::asks_dir() -> std::filesystem::path {
	return directory() / "asks";
}

auto gse::ide::build_inbox::consume_ask_request(const std::string_view id) -> void {
	std::error_code ec;
	std::filesystem::remove(asks_dir() / (std::string(id) + ".txt"), ec);
}

auto gse::ide::build_inbox::peek_ask_requests() -> std::vector<ask_request> {
	const std::filesystem::path dir = asks_dir();
	std::error_code ec;
	if (!std::filesystem::exists(dir, ec) || ec) {
		return {};
	}

	const time_t<double> abandoned = minutes(5.0);

	std::vector<ask_request> out;
	for (const std::filesystem::directory_entry& entry : std::filesystem::directory_iterator(dir, std::filesystem::directory_options::skip_permission_denied, ec)) {
		if (entry.path().extension() != ".txt") {
			continue;
		}

		std::error_code stamp_ec;
		const std::filesystem::file_time_type stamp = std::filesystem::last_write_time(entry.path(), stamp_ec);
		if (!stamp_ec && outlived(entry.path(), stamp, abandoned)) {
			log::println(log::level::warning, log::category::task, "build inbox: dropping '{}' - no editor claimed it, so no project here owns that chat", entry.path());
			std::filesystem::remove(entry.path(), ec);
			continue;
		}

		ask_request parsed;
		bool in_question = false;
		{
			std::ifstream in(entry.path(), std::ios::binary);
			std::string line;
			while (in && std::getline(in, line)) {
				if (!line.empty() && line.back() == '\r') {
					line.pop_back();
				}
				if (in_question) {
					if (!parsed.question.empty()) {
						parsed.question += '\n';
					}
					parsed.question += line;
					continue;
				}
				if (line == "question") {
					in_question = true;
					continue;
				}
				const auto [key, value] = split_field(line);
				if (key == "id") {
					parsed.id.assign(value);
				}
				else if (key == "agent") {
					parsed.agent.assign(value);
				}
				else if (key == "cwd") {
					parsed.cwd.assign(value);
				}
				else if (key == "context") {
					parsed.context.assign(value);
				}
				else if (key == "multi") {
					parsed.multi = value == "1";
				}
				else if (key == "option") {
					parsed.options.emplace_back(value);
				}
			}
		}

		if (parsed.id.empty() || parsed.agent.empty() || parsed.question.empty() || parsed.options.size() < 2 || parsed.options.size() > max_ask_options || parsed.id != entry.path().stem().generic_display_string()) {
			log::println(log::level::warning, log::category::task, "build inbox: '{}' is not a usable question", entry.path());
			std::filesystem::remove(entry.path(), ec);
			continue;
		}
		out.push_back(std::move(parsed));
	}
	return out;
}

auto gse::ide::build_inbox::gaps_dir() -> std::filesystem::path {
	return directory() / "gaps";
}

auto gse::ide::build_inbox::consume_gap_report(const std::string_view id) -> void {
	std::error_code ec;
	std::filesystem::remove(gaps_dir() / (std::string(id) + ".txt"), ec);
}

auto gse::ide::build_inbox::peek_gap_reports() -> std::vector<gap_report> {
	const std::filesystem::path dir = gaps_dir();
	std::error_code ec;
	if (!std::filesystem::exists(dir, ec) || ec) {
		return {};
	}

	const time_t<double> abandoned = minutes(5.0);

	std::vector<gap_report> out;
	for (const std::filesystem::directory_entry& entry : std::filesystem::directory_iterator(dir, std::filesystem::directory_options::skip_permission_denied, ec)) {
		if (entry.path().extension() != ".txt") {
			continue;
		}

		std::error_code stamp_ec;
		const std::filesystem::file_time_type stamp = std::filesystem::last_write_time(entry.path(), stamp_ec);
		if (!stamp_ec && outlived(entry.path(), stamp, abandoned)) {
			log::println(log::level::warning, log::category::task, "build inbox: dropping '{}' - no editor claimed it, so no project here owns that chat", entry.path());
			std::filesystem::remove(entry.path(), ec);
			continue;
		}

		gap_report parsed;
		{
			std::ifstream in(entry.path(), std::ios::binary);
			std::string line;
			while (in && std::getline(in, line)) {
				if (!line.empty() && line.back() == '\r') {
					line.pop_back();
				}
				const auto [key, value] = split_field(line);
				if (key == "id") {
					parsed.id.assign(value);
				}
				else if (key == "agent") {
					parsed.agent.assign(value);
				}
				else if (key == "kind") {
					parsed.kind.assign(value);
				}
				else if (key == "need") {
					parsed.need.assign(value);
				}
				else if (key == "tried") {
					parsed.tried.assign(value);
				}
				else if (key == "cwd") {
					parsed.cwd.assign(value);
				}
			}
		}

		if (parsed.id.empty() || parsed.agent.empty() || parsed.need.empty() || parsed.id != entry.path().stem().generic_display_string()) {
			log::println(log::level::warning, log::category::task, "build inbox: '{}' is not a usable gap report", entry.path());
			std::filesystem::remove(entry.path(), ec);
			continue;
		}
		out.push_back(std::move(parsed));
	}
	return out;
}

auto gse::ide::build_inbox::steps_dir() -> std::filesystem::path {
	return directory() / "steps";
}

auto gse::ide::build_inbox::consume_step_request(const std::string_view id) -> void {
	std::error_code ec;
	std::filesystem::remove(steps_dir() / (std::string(id) + ".txt"), ec);
}

auto gse::ide::build_inbox::peek_step_requests() -> std::vector<step_request> {
	const std::filesystem::path dir = steps_dir();
	std::error_code ec;
	if (!std::filesystem::exists(dir, ec) || ec) {
		return {};
	}

	const time_t<double> abandoned = seconds(60.0);

	std::vector<step_request> out;
	for (const std::filesystem::directory_entry& entry : std::filesystem::directory_iterator(dir, std::filesystem::directory_options::skip_permission_denied, ec)) {
		if (entry.path().extension() != ".txt") {
			continue;
		}

		std::error_code stamp_ec;
		const std::filesystem::file_time_type stamp = std::filesystem::last_write_time(entry.path(), stamp_ec);
		if (!stamp_ec && outlived(entry.path(), stamp, abandoned)) {
			std::filesystem::remove(entry.path(), ec);
			continue;
		}

		step_request parsed;
		bool indexed = false;
		{
			std::ifstream in(entry.path(), std::ios::binary);
			std::string line;
			while (in && std::getline(in, line)) {
				if (!line.empty() && line.back() == '\r') {
					line.pop_back();
				}
				const auto [key, value] = split_field(line);
				if (key == "id") {
					parsed.id.assign(value);
				}
				else if (key == "agent") {
					parsed.agent.assign(value);
				}
				else if (key == "cwd") {
					parsed.cwd.assign(value);
				}
				else if (key == "state") {
					parsed.state.assign(value);
				}
				else if (key == "index") {
					indexed = std::from_chars(value.data(), value.data() + value.size(), parsed.index).ec == std::errc{};
				}
			}
		}

		if (parsed.id.empty() || parsed.agent.empty() || !indexed || parsed.id != entry.path().stem().generic_display_string()) {
			log::println(log::level::warning, log::category::task, "build inbox: '{}' is not a usable step report", entry.path());
			std::filesystem::remove(entry.path(), ec);
			continue;
		}
		out.push_back(std::move(parsed));
	}
	return out;
}

auto gse::ide::build_inbox::draws_dir() -> std::filesystem::path {
	return directory() / "draws";
}

auto gse::ide::build_inbox::consume_draw_request(const std::string_view id) -> void {
	std::error_code ec;
	std::filesystem::remove(draws_dir() / (std::string(id) + ".txt"), ec);
}

auto gse::ide::build_inbox::peek_draw_requests() -> std::vector<draw_request> {
	const std::filesystem::path dir = draws_dir();
	std::error_code ec;
	if (!std::filesystem::exists(dir, ec) || ec) {
		return {};
	}

	const time_t<double> abandoned = seconds(60.0);

	std::vector<draw_request> out;
	for (const std::filesystem::directory_entry& entry : std::filesystem::directory_iterator(dir, std::filesystem::directory_options::skip_permission_denied, ec)) {
		if (entry.path().extension() != ".txt") {
			continue;
		}

		std::error_code stamp_ec;
		const std::filesystem::file_time_type stamp = std::filesystem::last_write_time(entry.path(), stamp_ec);
		if (!stamp_ec && outlived(entry.path(), stamp, abandoned)) {
			std::filesystem::remove(entry.path(), ec);
			continue;
		}

		draw_request parsed;
		bool in_payload = false;
		{
			std::ifstream in(entry.path(), std::ios::binary);
			std::string line;
			while (in && std::getline(in, line)) {
				if (!line.empty() && line.back() == '\r') {
					line.pop_back();
				}
				if (in_payload) {
					if (!parsed.payload.empty()) {
						parsed.payload += '\n';
					}
					parsed.payload += line;
					continue;
				}
				if (line == "payload") {
					in_payload = true;
					continue;
				}
				const auto [key, value] = split_field(line);
				if (key == "id") {
					parsed.id.assign(value);
				}
				else if (key == "agent") {
					parsed.agent.assign(value);
				}
				else if (key == "cwd") {
					parsed.cwd.assign(value);
				}
				else if (key == "name") {
					parsed.name.assign(value);
				}
				else if (key == "list") {
					parsed.list = value == "1";
				}
				else if (key == "size") {
					gse::parse(value, parsed.size);
				}
				else if (key == "chat") {
					std::uint32_t chat = 0;
					if (std::from_chars(value.data(), value.data() + value.size(), chat).ec == std::errc{}) {
						parsed.chat = chat;
					}
				}
			}
		}

		if (parsed.id.empty() || parsed.agent.empty() || parsed.id != entry.path().stem().generic_display_string() || (!parsed.list && parsed.name.empty())) {
			log::println(log::level::warning, log::category::task, "build inbox: '{}' is not a usable draw request", entry.path());
			std::filesystem::remove(entry.path(), ec);
			continue;
		}
		out.push_back(std::move(parsed));
	}
	return out;
}
