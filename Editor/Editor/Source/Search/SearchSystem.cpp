module gse.ide.search:search_system_impl;

import gse;
import gse.ide.analysis;
import gse.ide.build;
import gse.ide.config;
import std;

import :agent_query;
import :index;
import :search_system;

namespace gse::ide::search_system {
	auto poll_watcher(
		data& d
	) -> void;
}

auto gse::ide::search_system::poll_watcher(data& d) -> void {
	const auto _ = make_scope_exit([&] {
		d.next_watcher_poll.store(system_clock::now<time>() + milliseconds(500.f), std::memory_order_release);
		d.watcher_polling.store(false, std::memory_order_release);
	});
	d.polled_paths.clear();
	d.watcher.poll_now();
	if (d.polled_paths.empty()) {
		return;
	}

	const std::vector<std::optional<search::file_id>> ids = search::update_files(*d.index, d.polled_paths);
	std::vector<watched_change> prepared;
	prepared.reserve(d.polled_paths.size());
	for (const auto& [changed, indexed] : std::views::zip(d.polled_paths, ids)) {
		watched_change change{
			.symbol_source = search::is_symbol_source(changed),
		};
		if (build_runner::is_build_source(changed)) {
			std::error_code time_ec;
			const std::filesystem::file_time_type written = std::filesystem::last_write_time(changed, time_ec);
			const std::filesystem::file_time_type mtime = time_ec ? std::filesystem::file_time_type::clock::now() : written;
			change.build_source = build_runner::source_changed{
				.path = changed,
				.file = indexed ? *indexed : config::path_id(changed),
				.mtime = static_cast<std::int64_t>(mtime.time_since_epoch().count()),
			};
		}
		prepared.push_back(std::move(change));
	}
	{
		std::lock_guard _(d.watcher_changes_mutex);
		std::ranges::move(prepared, std::back_inserter(d.watcher_changes));
	}
	frame_demand::request_redraw();
}

auto gse::ide::search_system::init(data& d) -> async::task<> {
	d.index = std::make_unique<search::index_state>();
	for (const config::browse_root& browse : config::browse_roots()) {
		if (!browse.analyzable) {
			continue;
		}
		d.index->roots.push_back({
			.path = browse.path,
			.name = browse.name,
			.compile_commands = browse.compile_commands,
			.is_project = browse.is_project,
			.counts_loc = browse.counts_loc
		});

		std::error_code compile_commands_ec;
		if (browse.compile_commands.empty() || !std::filesystem::exists(browse.compile_commands, compile_commands_ec)) {
			continue;
		}
		if (std::ranges::find(d.index->compile_commands, browse.compile_commands) == d.index->compile_commands.end()) {
			d.index->compile_commands.push_back(browse.compile_commands);
		}
	}
	std::error_code plugin_ec;
	if (std::filesystem::exists(config::token_plugin(), plugin_ec)) {
		d.index->plugin_dll = config::token_plugin();
	}
	else {
		log::println(
			log::level::error,
			log::category::general,
			"search: token plugin '{}' is missing - the symbol index, hover, go-to-definition and semantic highlighting will all be empty. CMake only builds it when the toolchain provides cc1plus.exe.a, which needs a GCC configured with --enable-plugin.",
			config::token_plugin().generic_display_string()
		);
	}

	for (const search::index_root& root : d.index->roots) {
		const std::filesystem::path path = root.path;
		d.watcher.watch_directory(
			path,
			[&d](const std::filesystem::path& changed) {
				d.polled_paths.push_back(changed);
			},
			{},
			true,
			[path](const std::filesystem::path& candidate) {
				return search::is_indexed_path(path, candidate);
			}
		);
	}

	search::request_symbol_build(*d.index);
	task::post_background([index = d.index.get()] {
		search::build_files_and_content(*index, index->roots);
	});
	return {};
}

auto gse::ide::search_system::frame(const context& ctx, data& d, const channel_read<search::index_file_update_request, search::index_merge_request, build_runner::build_finished> requests_in, const channel_write<build_runner::source_changed> events_out, const shared_view<build_runner::data> build_d) -> async::task<> {
	const bool paused = build_runner::analysis_pause_requested();
	const bool busy = search::index_busy(d.index->phase.load(std::memory_order_acquire));
	if (paused && busy) {
		d.symbols_dirty = true;
	}
	d.index->cancel.store(paused, std::memory_order_release);
	build_runner::report_analysis_busy(busy);

	search::publish_file_build(*d.index);
	search::publish_symbol_build(*d.index);
	const time now = system_clock::now<time>();
	if (d.index->files.loaded.load(std::memory_order_acquire) && now >= d.next_watcher_poll.load(std::memory_order_acquire) && !d.watcher_polling.exchange(true, std::memory_order_acq_rel)) {
		task::post_io([&d] {
			poll_watcher(d);
		});
	}
	std::vector<watched_change> watcher_changes;
	{
		std::lock_guard _(d.watcher_changes_mutex);
		watcher_changes.swap(d.watcher_changes);
	}
	if (watcher_changes.size() >= 256) {
		log::println(log::level::info, log::category::general, "search: {} watched file changes arrived in one frame", watcher_changes.size());
	}
	for (watched_change& change : watcher_changes) {
		if (change.symbol_source) {
			d.symbols_dirty = true;
			d.last_index_change = now;
		}
		if (change.build_source) {
			events_out.push<build_runner::source_changed>(std::move(*change.build_source));
		}
	}
	for (const auto& req : requests_in.of<search::index_file_update_request>()) {
		search::update_file(*d.index, req.path);
		if (search::is_symbol_source(req.path)) {
			d.symbols_dirty = true;
			d.last_index_change = system_clock::now<time>();
		}
	}
	for (const auto& req : requests_in.of<search::index_merge_request>()) {
		d.index->merge_file_symbols(req.file,req.symbols, req.refs, req.params, req.files);
	}

	if (std::ranges::any_of(requests_in.of<build_runner::build_finished>(), &build_runner::build_finished::built)) {
		d.symbols_dirty = true;
		d.last_index_change = {};
	}
	if (d.symbols_dirty && now - d.last_index_change > milliseconds(500.f) && !paused && !build_d.building && !search::index_busy(d.index->phase.load(std::memory_order_acquire))) {
		d.symbols_dirty = false;
		search::request_symbol_build(*d.index);
	}
	search::answer_agent_queries(*d.index, d.query_scan.take().value_or(std::vector<search::resolved_query>{}));
	if (!d.query_scan.active() && d.query_poll.tick()) {
		d.query_scan.start([] {
			return search::scan_agent_queries();
		}, trace_id<"search::query_scan">(), task::lane::io);
	}
	return {};
}