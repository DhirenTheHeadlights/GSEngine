module gse.ide.agent:system_impl;

import gse;
import gse.ide.build;
import gse.ide.config;
import gse.ide.navigation;
import gse.ide.net;
import gse.ide.project;
import std;

import :blame;
import :chats;
import :model;
import :panel;
import :phase;
import :session;
import :system;

auto gse::ide::agent::run(context& ctx, data& d, const channel_read<start_request, dispatch_request, sync_request, sync_release, gui::context_menu_result, build_runner::build_finished, build_runner::source_changed, build_inbox::format_batch_done> requests_in, const channel_write<gui::menu_content, jump_to_request, set_cursor_shape_request, blame_offer, sync_held, sync_finished, build_runner::build_request, build_runner::kill_games_request, build_inbox::format_batch_request> events_out, const shared_view<build_runner::data> build_d) -> async::task<> {
	if (!project::opened()) {
		return {};
	}

	if (!d.initialized) {
		load_sessions(d);
		adopt_inherited(d);
		resume_interrupted(d);
		triage_crashes(d);
		d.default_model.options.emplace_back();
		for (const model_option& option : available_models()) {
			d.default_model.options.push_back(option.value);
		}
		d.project_identity = config::path_id(config::project_root());
		d.authenticated = agent_credentials().token;
		d.initialized = true;
	}

	if (std::ranges::none_of(d.sessions, is_chat)) {
		create_session(d, config::primary().project_root, chat_kind::chat);
	}

	for (session& s : d.sessions) {
		if (s.draft.lines.empty()) {
			s.draft.lines.emplace_back();
		}
	}

	if (session* shown = active_session(d)) {
		hydrate_session(*shown);
	}
	for (session& s : d.sessions) {
		finish_hydration(s);
	}

	if (std::holds_alternative<token_cancelled>(d.token_prompt)) {
		d.token_prompt = std::monostate{};
		for (const sync_request& request : d.token_pending_syncs) {
			events_out.push<sync_finished>({
				.root = request.root,
				.failure = "Claude token setup was cancelled",
			});
		}
		d.token_pending_starts.clear();
		d.token_pending_syncs.clear();
	}

	for (const start_request& request : requests_in.of<start_request>()) {
		d.token_pending_starts.push_back(request);
	}
	for (const sync_request& request : requests_in.of<sync_request>()) {
		d.token_pending_syncs.push_back(request);
	}
	if (!d.token_pending_starts.empty() || !d.token_pending_syncs.empty()) {
		d.authenticated = agent_credentials().token;
	}
	const bool authenticated = d.authenticated;
	if (!authenticated && (!requests_in.of<start_request>().empty() || !requests_in.of<sync_request>().empty())) {
		open_token_prompt(d);
	}
	const auto starts = authenticated ? std::exchange(d.token_pending_starts, {}) : std::vector<start_request>{};
	const auto syncs = authenticated ? std::exchange(d.token_pending_syncs, {}) : std::vector<sync_request>{};
	for (const start_request& request : starts) {
		session& started = create_session(d, request.cwd, chat_kind::chat, task_phase::apply);
		if (!launch_session(started)) {
			log::println(
				log::level::error,
				log::category::task,
				"agent: failed to launch 'claude' - is it on PATH?"
			);
			d.sessions.pop_back();
			continue;
		}
		send_to_session(started, request.prompt, {}, true);
	}

	for (const sync_request& request : syncs) {
		if (const auto running = std::ranges::find_if(d.sessions, [](const session& s) { return s.sync && is_busy(s); }); running != d.sessions.end() || d.held_sync) {
			log::println(
				log::level::warning,
				log::category::task,
				"agent: a sync for {} is already open or waiting, so the one asked for {} was refused",
				running != d.sessions.end() ? running->sync->root : d.held_sync->root,
				request.root
			);
			events_out.push<sync_finished>({
				.root = request.root,
				.failure = "a sync conversation is already open",
			});
			continue;
		}
		d.held_sync = request;
	}

	if (d.held_sync) {
		const bool released = std::ranges::any_of(
			requests_in.of<sync_release>(),
			[&](const sync_release& release) {
				return release.root == d.held_sync->root;
			}
		);
		std::vector<std::string> blockers = released ? std::vector<std::string>{} : sync_blockers(d, *d.held_sync);
		if (!blockers.empty()) {
			if (blockers != d.held_on) {
				d.held_on = blockers;
				events_out.push<sync_held>({
					.root = d.held_sync->root,
					.waiting_on = std::move(blockers),
				});
			}
		}
		else {
			d.held_on.clear();
			session& started = create_sync_session(d, *std::exchange(d.held_sync, std::nullopt));
			if (launch_session(started)) {
				send_to_session(started, sync_opening, {}, true);
			}
			else {
				const std::filesystem::path root = started.sync->root;
				erase_session(d, started.id);
				log::println(
					log::level::error,
					log::category::task,
					"agent: failed to launch 'claude' for the {} sync - is it on PATH?",
					root
				);
				events_out.push<sync_finished>({
					.root = root,
					.failure = "could not launch 'claude' - is it on PATH?",
				});
			}
		}
	}

	for (session& reported : d.sessions) {
		if (reported.sync && reported.sync_announcement && !is_busy(reported)) {
			events_out.push<sync_finished>({
				.root = reported.sync->root,
				.summary = *std::exchange(reported.sync_announcement, std::nullopt),
			});
		}
	}

	for (const gui::context_menu_result& result : requests_in.of<gui::context_menu_result>()) {
		if (result.tag != agent_context_tag()) {
			continue;
		}
		const std::uint64_t* packed = std::get_if<std::uint64_t>(&result.target);
		if (!packed) {
			continue;
		}
		const auto owner = std::ranges::find(
			d.sessions,
			static_cast<std::uint32_t>(*packed >> 32),
			&session::id
		);
		if (owner == d.sessions.end()) {
			continue;
		}

		const auto row = static_cast<std::uint32_t>(*packed & 0xffffffffull);
		std::string prompt = row < owner->rows.size() ? owner->rows[row].text : std::string{};
		if (rewind_session(*owner, row)) {
			fill_input(*owner, prompt);
		}
	}

	for (session& s : d.sessions) {
		if (fork_asked* asked = std::get_if<fork_asked>(&s.fork)) {
			pump_inquiry(asked->process);
		}
		if (s.link) {
			pump_session(s);
		}
	}

	for (const build_runner::source_changed& change : requests_in.of<build_runner::source_changed>()) {
		attribute_change(d, change);
	}

	for (const build_runner::build_finished& finished : requests_in.of<build_runner::build_finished>()) {
		d.built = build_runner::build_times();
		blame_pass pass;
		const std::vector<blame_match> owners = blame_owners(d, pass, finished);
		attribute_build_errors(d, finished, owners, events_out);
		note_build_attempts(d, finished);
		if (!finished.inbox_id.empty()) {
			publish_inbox_result(d, pass, finished, owners);
		}
		if (finished.built || finished.succeeded) {
			wake_observers(d, finished);
		}
	}
	service_inquiry(d, events_out);

	for (const build_inbox::format_batch_done& done : requests_in.of<build_inbox::format_batch_done>()) {
		finish_formatting(d, done, events_out);
	}

	const build_runner::viewport_attached* attached = std::get_if<build_runner::viewport_attached>(
		&build_d.viewport
	);
	bool state_changed = poll_build_inbox(
		d,
		events_out,
		build_d.building,
		attached && attached->owner == build_runner::viewport_owner::agent,
		build_d.running_games
	);
	for (session& s : d.sessions) {
		state_changed = service_phase(s, static_cast<std::uint32_t>(d.goal_steer_budget)) || state_changed;
	}
	if (state_changed) {
		save_sessions(d);
	}

	refresh_presence(d);

	for (const dispatch_request& request : requests_in.of<dispatch_request>()) {
		if (request.session == 0) {
			fix_unclaimed(d);
		}
		else {
			dispatch_blame(d, request.session);
		}
	}

	wake_covered(d);
	refresh_stale(d);
	service_link(d);
	refresh_usage(d);

	events_out.push<gui::menu_content>({
		.menu = std::string(panel_name),
		.layer = render_layer::content,
		.build = [](gui::builder& b, data& panel_d, const channel_write<gui::menu_content, jump_to_request, set_cursor_shape_request> jump_out) {
			draw_panel(b, panel_d, jump_out);
		},
	});

	if (std::ranges::any_of(d.sessions, std::not_fn(is_chat))) {
		events_out.push<gui::menu_content>({
			.menu = std::string(source_control_panel_name),
			.layer = render_layer::content,
			.build = [](gui::builder& b, data& panel_d, const channel_write<gui::menu_content, jump_to_request, set_cursor_shape_request> jump_out) {
				draw_sync_chat(b, panel_d, b.ctx.clip_stack.back(), jump_out);
			},
		});
	}

	return {};
}

auto gse::ide::agent::persist(const data& d) -> void {
	if (!d.initialized) {
		return;
	}
	save_sessions(d);
}

auto gse::ide::agent::shutdown(data& d) -> void {
	if (!d.initialized) {
		return;
	}
	const bool relaunching = app::relaunch_pending();

	save_sessions(d);
	net::cancel(d.link);
	d.usage_client.reset();

	if (relaunching) {
		app::drop_relaunch_arguments(std::wstring(handoff_option));
	}

	retire_presence(d);
	cancel_inquiry(d);
	hand_off_builds(d, relaunching);

	for (session& s : d.sessions) {
		if (relaunching && hand_off_session(s)) {
			continue;
		}
		close_session(s);
	}
	d.sessions.clear();
	build_inbox::flush();
}
