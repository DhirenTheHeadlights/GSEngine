export module gse.ide.agent:system;

import gse.assets;
import gse.concurrency;
import gse.ecs;
import gse.graphics;
import gse.ide.build;
import gse.ide.navigation;
import gse.os;
import gse.runtime;

import :model;

export namespace gse::ide::agent {
	[[= system_run<>{}]]
	auto run(
		context& ctx,
		data& d,
		channel_read<start_request, dispatch_request, sync_request, sync_release, gui::context_menu_result, build_runner::build_finished, build_runner::source_changed, build_inbox::format_batch_done> requests_in,
		channel_write<gui::menu_content, jump_to_request, set_cursor_shape_request, blame_offer, sync_held, sync_finished, build_runner::build_request, build_runner::kill_games_request, build_inbox::format_batch_request> events_out,
		shared_view<build_runner::data> build_d
	) -> async::task<>;

	[[= system_persist{}]]
	auto persist(
		const data& d
	) -> void;

	[[= system_shutdown{}]]
	auto shutdown(
		data& d
	) -> void;
}