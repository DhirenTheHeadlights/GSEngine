module gse.ecs:scheduler_impl;

import gse.assert;
import gse.concurrency;
import gse.core;
import gse.diag;
import gse.introspection;
import gse.log;
import gse.math;
import gse.meta;
import gse.time;
import std;

import :access;
import :context;
import :registries;
import :registry;
import :scheduler;
import :settings;
import :system_anno;
import :system_dispatch;
import :system_node;
import :task_graph;

auto gse::scheduler::set_registry(registry& reg) -> void {
	m_registry = &reg;
}

auto gse::scheduler::set_settings_register_hook(std::function<void(settings::register_settings_type)> fn) -> void {
	m_settings_register_hook = std::move(fn);
}

auto gse::scheduler::set_settings_retire_hook(std::function<void(const void*)> fn) -> void {
	m_settings_retire_hook = std::move(fn);
}

auto gse::scheduler::set_actions_register_hook(std::function<void(std::vector<actions::registration>, std::vector<actions::axis_registration>)> fn) -> void {
	m_actions_register_hook = std::move(fn);
}

auto gse::scheduler::snapshot_graph() const -> introspection::system_graph {
	introspection::system_graph graph;
	graph.nodes.reserve(m_nodes.size());

	const auto resolve_name = [](const id value) -> std::string {
		if (value.exists() && exists(value.number())) {
			std::string tag(value.tag());
			if (const auto suffix = tag.find('#'); suffix != std::string::npos) {
				tag.erase(suffix);
			}
			return tag;
		}
		return std::format("#{}", value.number());
	};

	const auto derive_category = [](const std::string& name) -> std::string {
		const auto first = name.find("::");
		if (first == std::string::npos) {
			return name;
		}
		const auto second = name.find("::", first + 2);
		if (second == std::string::npos) {
			return name.substr(0, first);
		}
		return name.substr(first + 2, second - (first + 2));
	};

	for (const auto& node : m_nodes) {
		introspection::graph_node gn{
			.id = node.state_id.number(),
			.name = node.system_name,
			.display = node.display_name,
			.category = derive_category(node.system_name),
			.file = node.def_file,
			.line = node.def_line,
			.column = node.def_column,
			.has_init = node.invoke_init_fn != nullptr,
			.has_run = node.invoke_run_fn != nullptr,
			.has_frame = node.invoke_frame_fn != nullptr,
			.deferred = node.deferred,
		};
		gn.reads.reserve(node.component_reads.size());
		for (const id r : node.component_reads) {
			gn.reads.push_back(resolve_name(r));
		}
		gn.writes.reserve(node.component_writes.size());
		for (const id w : node.component_writes) {
			gn.writes.push_back(resolve_name(w));
		}
		gn.publishes.reserve(node.channel_publishes.size());
		for (const id p : node.channel_publishes) {
			gn.publishes.push_back(resolve_name(p));
		}
		gn.consumes.reserve(node.channel_consumes.size());
		for (const id c : node.channel_consumes) {
			gn.consumes.push_back(resolve_name(c));
		}
		graph.nodes.push_back(std::move(gn));
	}

	const auto edge_kind_of = [](const dep_reason& reason) -> std::optional<introspection::edge_kind> {
		switch (reason.kind) {
			case dep_kind::declared:
				return std::nullopt;
			case dep_kind::lend:
				return introspection::edge_kind::lend;
			case dep_kind::pinned:
			case dep_kind::reordered_read:
				return introspection::edge_kind::data_raw;
			case dep_kind::structural:
				return introspection::edge_kind::structural;
			case dep_kind::output:
				if (reason.via.exists()) {
					return introspection::edge_kind::data_waw;
				}
				return introspection::edge_kind::structural;
		}
		return std::nullopt;
	};

	for (const auto& node : m_nodes) {
		for (const auto& dep : node.run_deps) {
			std::vector<introspection::graph_edge> edges;
			for (const auto& reason : dep.reasons) {
				const auto kind = edge_kind_of(reason);
				if (!kind) {
					continue;
				}
				auto edge = std::ranges::find(edges, *kind, &introspection::graph_edge::kind);
				if (edge == edges.end()) {
					edges.push_back({
						.from = dep.state.number(),
						.to = node.state_id.number(),
						.kind = *kind,
					});
					edge = std::prev(edges.end());
				}
				if (!reason.via.exists()) {
					continue;
				}
				if (auto name = resolve_name(reason.via); !std::ranges::contains(edge->via, name)) {
					edge->via.push_back(std::move(name));
				}
			}
			std::ranges::move(edges, std::back_inserter(graph.edges));
		}
	}

	for (const auto& node : m_nodes) {
		const auto to_id = node.state_id.number();
		const auto add_lifecycle = [&](const id dep) {
			if (dep.number() == to_id) {
				return;
			}
			graph.edges.push_back(introspection::graph_edge{
				.from = dep.number(),
				.to = to_id,
				.kind = introspection::edge_kind::lifecycle,
			});
		};
		std::ranges::for_each(node.init_state_deps, add_lifecycle);
		std::ranges::for_each(node.frame_state_deps, add_lifecycle);
		for (const id dep : node.run_order_deps) {
			if (std::ranges::contains(node.run_deps, dep, &run_dep::state)) {
				add_lifecycle(dep);
			}
		}
	}

	for (const auto& node : m_nodes) {
		const auto viewer_id = node.state_id.number();
		for (const id target : node.shared_view_reads) {
			if (target.number() == viewer_id) {
				continue;
			}
			graph.edges.push_back(introspection::graph_edge{
				.from = target.number(),
				.to = viewer_id,
				.kind = introspection::edge_kind::shared_view,
			});
		}
	}

	return graph;
}

auto gse::scheduler::enter_running() -> void {
	assert(m_phase == scheduler_phase::boot, "scheduler::enter_running requires boot phase");
	m_phase = scheduler_phase::running;
}

auto gse::scheduler::enter_shutdown() -> void {
	m_phase = scheduler_phase::shutdown;
}

auto gse::scheduler::make_channel_writer() -> channel_writer {
	return m_channels_store.make_writer();
}

auto gse::scheduler::flip_channels() -> void {
	m_channels_store.flip_all();
}

auto gse::scheduler::snapshot_all_states() -> void {
	for (auto& node : m_nodes) {
		node.invoke_snapshot_fn(node.data.get());
	}
}

namespace gse {
	enum class dispatch_state : std::uint8_t {
		unknown,
		checking,
		ready,
		blocked,
	};

	auto find_dep_cycle(
		const std::vector<std::vector<run_dep>>& deps,
		const std::unordered_map<id, std::size_t>& state_to_index
	) -> std::vector<std::size_t>;

	auto dep_path_exists(
		const std::vector<std::vector<run_dep>>& deps,
		const std::unordered_map<id, std::size_t>& state_to_index,
		std::size_t from,
		std::size_t to
	) -> bool;

	struct wait_section_info {
		id section_id;
		time budget;
	};

	auto wait_section_for(
		wait_phase phase
	) -> wait_section_info;

	template <std::invocable OnComplete>
	auto wrap_run_task(async::task<> inner, OnComplete on_complete) -> async::task<> {
		co_await std::move(inner);
		on_complete();
	}
}

auto gse::scheduler::run_node_frame(context& ctx, system_node& node) -> async::task<> {
	trace::open_span _(node.frame_wall_id, 0);

	for (const id& dep : node.frame_state_deps) {
		co_await m_frame_graph.wait_state_ready(dep);
	}
	co_await node.invoke_frame_fn(ctx, node.data.get());
	m_frame_graph.notify_state_ready(node.state_id);
}

auto gse::find_dep_cycle(const std::vector<std::vector<run_dep>>& deps, const std::unordered_map<id, std::size_t>& state_to_index) -> std::vector<std::size_t> {
	enum class color : std::uint8_t {
		white,
		gray,
		black,
	};

	std::vector<color> colors(deps.size(), color::white);
	std::vector<std::size_t> stack;
	std::vector<std::size_t> cycle;

	auto visit = [&](const std::size_t node, auto& self) -> bool {
		colors[node] = color::gray;
		stack.push_back(node);

		for (const auto& dep : deps[node]) {
			const auto it = state_to_index.find(dep.state);
			if (it == state_to_index.end()) {
				continue;
			}
			const auto next = it->second;
			if (colors[next] == color::gray) {
				const auto start = std::ranges::find(stack, next);
				cycle.assign(start, stack.end());
				return true;
			}
			if (colors[next] == color::white && self(next, self)) {
				return true;
			}
		}

		stack.pop_back();
		colors[node] = color::black;
		return false;
	};

	for (std::size_t i = 0; i < deps.size(); ++i) {
		if (colors[i] == color::white && visit(i, visit)) {
			break;
		}
	}

	return cycle;
}

auto gse::dep_path_exists(const std::vector<std::vector<run_dep>>& deps, const std::unordered_map<id, std::size_t>& state_to_index, const std::size_t from, const std::size_t to) -> bool {
	std::vector<bool> seen(deps.size(), false);
	std::vector<std::size_t> stack{ from };

	while (!stack.empty()) {
		const auto node = stack.back();
		stack.pop_back();
		if (node == to) {
			return true;
		}
		if (seen[node]) {
			continue;
		}
		seen[node] = true;

		for (const auto& dep : deps[node]) {
			if (const auto it = state_to_index.find(dep.state); it != state_to_index.end()) {
				stack.push_back(it->second);
			}
		}
	}

	return false;
}

auto gse::scheduler::wire_component_deps() -> void {
	const auto warn_once = [this](const std::string& message) {
		if (!m_logged_cycle_warnings.insert(std::hash<std::string_view>{}(message)).second) {
			return;
		}
		log::println(log::level::warning, log::category::runtime, "{}", message);
	};

	const auto vias_of = [](const run_dep& dep, const dep_kind kind) -> std::string {
		return dep.reasons | std::views::filter(
			[kind](const dep_reason& reason) {
				return reason.kind == kind && reason.via.exists();
			}
		) | std::views::transform(
			[](const dep_reason& reason) {
				return std::format("{}", reason.via);
			}
		) | std::views::join_with(std::string_view(", ")) | std::ranges::to<std::string>();
	};

	std::unordered_map<id, std::vector<std::pair<std::size_t, id>>> writers;
	std::unordered_map<id, std::vector<std::pair<std::size_t, id>>> resource_writers;
	std::unordered_map<id, std::vector<std::pair<std::size_t, id>>> lenders;
	std::vector<std::pair<std::size_t, id>> entity_structural_nodes;
	std::unordered_map<id, std::size_t> state_to_index;
	{
		std::size_t idx = 0;
		for (const auto& node : m_nodes) {
			for (const id w : node.component_writes) {
				writers[w].emplace_back(idx, node.state_id);
			}
			for (const id w : node.resource_writes) {
				resource_writers[w].emplace_back(idx, node.state_id);
			}
			for (const id c : node.lent_channels) {
				lenders[c].emplace_back(idx, node.state_id);
			}
			if (node.entity_structural) {
				entity_structural_nodes.emplace_back(idx, node.state_id);
			}
			state_to_index.emplace(node.state_id, idx);
			++idx;
		}
	}

	std::vector<std::vector<run_dep>> deps(m_nodes.size());
	{
		std::size_t idx = 0;
		for (const auto& node : m_nodes) {
			for (const id dep : node.declared_run_state_deps) {
				deps[idx].push_back({
					.state = dep,
					.reasons = {
						{ .kind = dep_kind::declared },
					},
				});
			}
			++idx;
		}
	}

	std::size_t idx = 0;
	for (const auto& node : m_nodes) {
		auto add_dep = [&](const id other_state, const id via, const dep_kind kind) {
			if (other_state == node.state_id) {
				return;
			}
			auto& list = deps[idx];
			const dep_reason reason{ .kind = kind, .via = via };
			if (const auto existing = std::ranges::find(list, other_state, &run_dep::state); existing != list.end()) {
				if (!std::ranges::contains(existing->reasons, reason)) {
					existing->reasons.push_back(reason);
				}
				return;
			}
			list.push_back({
				.state = other_state,
				.reasons = {
					reason,
				},
			});
		};

		for (const id r : node.component_reads) {
			if (const auto it = writers.find(r); it != writers.end()) {
				for (const auto& [other_idx, other_state] : it->second) {
					add_dep(
						other_state,
						r,
						other_idx > idx ? dep_kind::reordered_read : dep_kind::pinned
					);
				}
			}
		}
		for (const id w : node.component_writes) {
			if (const auto it = writers.find(w); it != writers.end()) {
				for (const auto& [other_idx, other_state] : it->second) {
					if (other_idx >= idx) {
						continue;
					}
					add_dep(other_state, w, dep_kind::output);
				}
			}
		}

		for (const id r : node.resource_reads) {
			if (const auto it = resource_writers.find(r); it != resource_writers.end()) {
				for (const auto& [other_idx, other_state] : it->second) {
					add_dep(
						other_state,
						r,
						other_idx > idx ? dep_kind::reordered_read : dep_kind::pinned
					);
				}
			}
		}
		for (const id w : node.resource_writes) {
			if (const auto it = resource_writers.find(w); it != resource_writers.end()) {
				for (const auto& [other_idx, other_state] : it->second) {
					if (other_idx >= idx) {
						continue;
					}
					add_dep(other_state, w, dep_kind::output);
				}
			}
		}

		for (const id c : node.channel_consumes) {
			if (const auto it = lenders.find(c); it != lenders.end()) {
				for (const auto& other_state : std::views::values(it->second)) {
					add_dep(other_state, c, dep_kind::lend);
				}
			}
		}

		const bool touches_components = !node.component_reads.empty() || !node.component_writes.empty();

		if (touches_components || node.entity_structural) {
			for (const auto& [other_idx, other_state] : entity_structural_nodes) {
				if (node.entity_structural && other_idx >= idx) {
					continue;
				}
				add_dep(
					other_state,
					{},
					node.entity_structural ? dep_kind::output : dep_kind::structural
				);
			}
		}

		++idx;
	}

	struct dropped_protection {
		std::size_t accessor = 0;
		std::size_t structural_writer = 0;
	};

	std::vector<dropped_protection> dropped;

	while (true) {
		const auto cycle = find_dep_cycle(deps, state_to_index);
		if (cycle.empty()) {
			break;
		}

		const auto edge_between = [&](const std::size_t from, const std::size_t to) {
			return std::ranges::find(deps[from], m_nodes[to].state_id, &run_dep::state);
		};

		bool declared_in_cycle = false;
		for (std::size_t i = 0; i < cycle.size(); ++i) {
			const auto edge = edge_between(cycle[i], cycle[(i + 1) % cycle.size()]);
			if (edge != deps[cycle[i]].end() && edge->kind() == dep_kind::declared) {
				declared_in_cycle = true;
				break;
			}
		}

		bool demoted = false;
		for (const auto target : { dep_kind::output, dep_kind::reordered_read, dep_kind::structural, dep_kind::pinned }) {
			if (target == dep_kind::pinned && !declared_in_cycle) {
				break;
			}
			for (std::size_t i = 0; i < cycle.size(); ++i) {
				const auto from = cycle[i];
				const auto to = cycle[(i + 1) % cycle.size()];
				auto& list = deps[from];
				const auto edge = std::ranges::find(list, m_nodes[to].state_id, &run_dep::state);
				if (edge == list.end() || edge->kind() != target) {
					continue;
				}
				const std::string via = vias_of(*edge, target);
				if (target == dep_kind::output && via.empty()) {
					warn_once(std::format(
						"scheduler: {} and {} both create or destroy entities and ordering them closes a cycle. dropping the ordering — if one must see the other's entities this frame, it needs an explicit ordering annotation",
						m_nodes[from].state_id,
						m_nodes[to].state_id
					));
				}
				else if (target == dep_kind::output) {
					warn_once(std::format(
						"scheduler: {} and {} both write {} and ordering them closes a cycle. dropping the write ordering — if both actually mutate it, one needs an explicit ordering annotation",
						m_nodes[from].state_id,
						m_nodes[to].state_id,
						via
					));
				}
				else if (target == dep_kind::structural) {
					dropped.push_back({ .accessor = from, .structural_writer = to });
				}
				else if (target == dep_kind::pinned) {
					warn_once(std::format(
						"scheduler: {} reads {} written by {}, but an explicit runs_after in the same cycle asks for the opposite order. honouring the annotation — {} now reads {} from before {} runs",
						m_nodes[from].state_id,
						via,
						m_nodes[to].state_id,
						m_nodes[from].state_id,
						via,
						m_nodes[to].state_id
					));
				}
				else {
					warn_once(std::format(
						"scheduler: cyclic data dependency; {} reads {} written by {}, but that ordering closes a cycle. falling back to registration order — add an explicit ordering annotation to make this deterministic",
						m_nodes[from].state_id,
						via,
						m_nodes[to].state_id
					));
				}
				list.erase(edge);
				demoted = true;
				break;
			}
			if (demoted) {
				break;
			}
		}

		if (!demoted) {
			for (std::size_t i = 0; i < cycle.size(); ++i) {
				const auto from = cycle[i];
				const auto to = cycle[(i + 1) % cycle.size()];
				auto& list = deps[from];
				const auto edge = std::ranges::find(list, m_nodes[to].state_id, &run_dep::state);
				if (edge == list.end() || edge->kind() != dep_kind::lend) {
					continue;
				}
				run_dep lent = std::move(*edge);
				list.erase(edge);
				if (dep_path_exists(deps, state_to_index, to, from)) {
					warn_once(std::format(
						"scheduler: {} draws a panel out of {}'s own live state over {}, but {} already runs after {}. they stay serialised by that ordering, so the draw sees the state from {}'s previous run",
						m_nodes[from].state_id,
						m_nodes[to].state_id,
						vias_of(lent, dep_kind::lend),
						m_nodes[to].state_id,
						m_nodes[from].state_id,
						m_nodes[to].state_id
					));
					demoted = true;
					break;
				}
				list.push_back(std::move(lent));
			}
			if (demoted) {
				continue;
			}
			for (std::size_t i = 0; i < cycle.size(); ++i) {
				const auto from = cycle[i];
				const auto to = cycle[(i + 1) % cycle.size()];
				const auto edge = edge_between(from, to);
				assert(
					edge == deps[from].end() || edge->kind() != dep_kind::lend,
					"scheduler: {} draws a panel out of {}'s own live state over {}, so it must run after it, but that ordering closes a cycle that cannot be broken. the borrow would be left unordered and the draw could race the system that owns the data — give the panel a copied snapshot instead",
					m_nodes[from].state_id,
					m_nodes[to].state_id,
					edge == deps[from].end() ? std::string() : vias_of(*edge, dep_kind::lend)
				);
			}
			break;
		}
	}

	for (const auto& [accessor, structural_writer] : dropped) {
		if (dep_path_exists(deps, state_to_index, accessor, structural_writer) || dep_path_exists(deps, state_to_index, structural_writer, accessor)) {
			warn_once(std::format(
				"scheduler: {} accesses components while {} creates or destroys entities, and ordering them that way closes a cycle. they stay serialised by the reverse path, so the access sees the entities from before the change",
				m_nodes[accessor].state_id,
				m_nodes[structural_writer].state_id
			));
			continue;
		}

		assert(
			false,
			"scheduler: {} accesses components while {} creates or destroys entities, and breaking the cycle left them unordered, so they can run concurrently and the storage can reallocate mid-access. annotate one of them with runs_after<> to force an order",
			m_nodes[accessor].state_id,
			m_nodes[structural_writer].state_id
		);
	}

	{
		std::size_t write_idx = 0;
		for (auto& node : m_nodes) {
			node.run_deps = std::move(deps[write_idx]);
			++write_idx;
		}
	}
}

auto gse::scheduler::promote_optional_deps() -> void {
	std::unordered_set<id> registered;
	for (const auto& node : m_nodes) {
		registered.insert(node.state_id);
	}

	for (auto& node : m_nodes) {
		auto promote = [&](const std::vector<id>& optional_deps, std::vector<id>& deps) {
			for (const id& dep : optional_deps) {
				if (!registered.contains(dep)) {
					continue;
				}
				if (std::ranges::find(deps, dep) == deps.end()) {
					deps.push_back(dep);
				}
			}
		};
		promote(node.optional_run_state_deps, node.declared_run_state_deps);
		promote(node.optional_init_state_deps, node.init_state_deps);
	}
}

auto gse::scheduler::check_state_dep_cycles() -> void {
	enum class color : std::uint8_t {
		white,
		gray,
		black,
	};
	std::vector<color> colors(m_nodes.size(), color::white);
	std::vector<std::size_t> stack;

	auto format_cycle = [&](const std::size_t from) -> std::string {
		const auto cycle_start = std::ranges::find(stack, from);
		std::string out;
		for (auto it = cycle_start; it != stack.end(); ++it) {
			if (!out.empty()) {
				out += " -> ";
			}
			out += std::format("{}", m_nodes[*it].state_id);
		}
		out += " -> ";
		out += std::format("{}", m_nodes[from].state_id);
		return out;
	};

	auto visit = [&](const std::size_t node, auto& self) -> void {
		colors[node] = color::gray;
		stack.push_back(node);

		const auto follow = [&](const id dep) {
			const auto it = m_node_index.find(dep);
			if (it == m_node_index.end()) {
				return;
			}
			if (colors[it->second] == color::gray) {
				assert(false, "state_deps cycle detected: {}", format_cycle(it->second));
			}
			if (colors[it->second] == color::white) {
				self(it->second, self);
			}
		};
		for (const auto& dep : m_nodes[node].run_deps) {
			follow(dep.state);
		}
		std::ranges::for_each(m_nodes[node].init_state_deps, follow);
		std::ranges::for_each(m_nodes[node].frame_state_deps, follow);

		stack.pop_back();
		colors[node] = color::black;
	};

	for (std::size_t i = 0; i < m_nodes.size(); ++i) {
		if (colors[i] == color::white) {
			visit(i, visit);
		}
	}
}

auto gse::scheduler::initialize() -> void {
	m_channels_store.flip_all();

	promote_optional_deps();

	run_init_phase();
}

auto gse::scheduler::all_settled() const -> bool {
	{
		std::lock_guard _(m_hot_add_mutex);
		if (!m_hot_add_queue.empty()) {
			return false;
		}
	}
	return std::ranges::all_of(m_nodes, &system_node::settled);
}

auto gse::scheduler::settle_progress() const -> settle_stats {
	settle_stats stats{};
	{
		std::lock_guard _(m_hot_add_mutex);
		for (const auto& node : m_hot_add_queue) {
			if (node.invoke_run_fn || node.invoke_init_fn) {
				++stats.total;
			}
		}
	}
	for (const auto& node : m_nodes) {
		if (!node.invoke_run_fn && !node.invoke_init_fn) {
			continue;
		}
		++stats.total;
		if (node.settled()) {
			++stats.settled;
		}
	}
	return stats;
}

auto gse::scheduler::has_frame_work() const -> bool {
	return std::ranges::any_of(
		m_nodes,
		[](const system_node& node) {
			return node.invoke_frame_fn != nullptr;
		}
	);
}

auto gse::scheduler::dep_initialized(const id dep) const -> bool {
	const auto it = m_node_index.find(dep);
	if (it == m_node_index.end()) {
		return true;
	}
	return m_nodes[it->second].initialized();
}

auto gse::scheduler::gate_state(const id state, const std::unordered_map<id, const void*>& staged) const -> const void* {
	if (const void* live = m_states.state_ptr(state)) {
		return live;
	}
	const auto it = staged.find(state);
	return it != staged.end() ? it->second : nullptr;
}

auto gse::scheduler::gate_rejection(const std::span<const activation_gate> gates, const std::unordered_map<id, const void*>& staged) const -> std::optional<std::string> {
	for (const auto& gate : gates) {
		const void* state = gate_state(gate.state, staged);
		if (!state) {
			const auto gated = m_gated_out.find(gate.state);
			return std::format(
				"dependency '{}' is inactive",
				gated != m_gated_out.end() ? gated->second : std::string(gate.state.tag())
			);
		}
		if (!gate.holds(state)) {
			return std::format("requires {}", gate.requirement);
		}
	}
	return std::nullopt;
}

auto gse::scheduler::dispatchable_nodes() const -> std::vector<bool> {
	std::vector<dispatch_state> visited(m_nodes.size(), dispatch_state::unknown);

	auto resolve = [&](const std::size_t idx, auto& self) -> bool {
		if (visited[idx] == dispatch_state::checking) {
			return true;
		}
		if (visited[idx] != dispatch_state::unknown) {
			return visited[idx] == dispatch_state::ready;
		}
		visited[idx] = dispatch_state::checking;

		const auto& node = m_nodes[idx];
		bool ready = node.initialized();
		if (ready && node.invoke_run_fn) {
			for (const auto& dep : node.run_deps) {
				const auto it = m_node_index.find(dep.state);
				if (it != m_node_index.end() && !self(it->second, self)) {
					ready = false;
					break;
				}
			}
		}

		visited[idx] = ready ? dispatch_state::ready : dispatch_state::blocked;
		return ready;
	};

	std::vector<bool> out(m_nodes.size(), false);
	for (std::size_t i = 0; i < m_nodes.size(); ++i) {
		out[i] = resolve(i, resolve);
	}
	return out;
}

auto gse::scheduler::run_init_phase() -> void {
	const auto progress = [this] {
		std::size_t count = 0;
		for (const auto& node : m_nodes) {
			count += node.stage.state() != system_stage::awaiting_init ? 1 : 0;
			count += node.initialized() ? 1 : 0;
		}
		return count;
	};

	while (true) {
		const std::size_t before = progress();
		advance_inits();
		if (progress() == before) {
			break;
		}
	}
}

auto gse::scheduler::advance_inits() -> void {
	std::vector<async::task<>> tasks;
	for (auto& node : m_nodes) {
		const system_stage stage = node.stage.state();
		if (stage != system_stage::awaiting_init && stage != system_stage::init_between_slices) {
			continue;
		}
		if (stage == system_stage::awaiting_init) {
			bool deps_ready = true;
			for (const id& dep : node.init_state_deps) {
				if (!dep_initialized(dep)) {
					deps_ready = false;
					break;
				}
			}
			if (!deps_ready) {
				continue;
			}
		}
		tasks.push_back(advance_one_init_system(node));
	}
	if (!tasks.empty()) {
		sync_wait_or_dump(std::move(tasks), wait_phase::init);
	}
}

auto gse::scheduler::check_closed_dep_graph() -> void {
	std::unordered_set<id> registered;
	for (const auto& node : m_nodes) {
		registered.insert(node.state_id);
	}

	std::vector<std::string> violations;

	auto check_deps = [&](const std::span<const id> deps, const id source, const std::string_view phase_tag) {
		for (const id& dep : deps) {
			if (!registered.contains(dep)) {
				violations.push_back(
					std::format(
						"system {} {} reads {} but no system registers that state or resources type",
						source,
						phase_tag,
						dep
					)
				);
			}
		}
	};

	for (const auto& node : m_nodes) {
		check_deps(node.declared_run_state_deps, node.state_id, "run()");
		check_deps(node.init_state_deps, node.state_id, "init()");
		check_deps(node.frame_state_deps, node.state_id, "frame()");
	}

	if (!violations.empty()) {
		std::string message = "closed-graph violation: cross-system dependencies reference unregistered systems\n";
		for (const auto& v : violations) {
			message += "  - " + v + "\n";
		}
		message += "fix: add the missing system to your scheduler config, or remove the parameter from the reader's "
				   "update/frame signature";
		assert(false, "{}", message);
	}
}

auto gse::scheduler::dispatch_run_systems() -> void {
	trace::scope_guard _{ trace_id<"scheduler::dispatch_run_systems">() };

	const auto dispatchable = dispatchable_nodes();

	{
		std::size_t idx = 0;
		for (auto& node : m_nodes) {
			if (node.invoke_run_fn && dispatchable[idx]) {
				m_update_graph.reset_state(node.state_id);
			}
			++idx;
		}
	}

	while (m_run_contexts.size() < m_nodes.size()) {
		m_run_contexts.push_back(std::make_unique<context>(
			system_hook::run,
			m_states,
			m_resources_store,
			m_channels_store,
			*m_registry
		));
	}

	std::vector<async::task<>> tasks;
	tasks.reserve(m_nodes.size());
	{
		trace::scope_guard _{ trace_id<"sched::run_dispatch">() };
		std::size_t idx = 0;
		for (auto& node : m_nodes) {
			if (!node.invoke_run_fn || !dispatchable[idx]) {
				++idx;
				continue;
			}
			auto& ctx = *m_run_contexts[idx];
			const int held = ctx.held_lock_count();
			assert(
				held == 0,
				"system {} still held {} component access handle(s) when its next run() was dispatched; scope read<>/write<> to the function body",
				node.trace_id,
				held
			);
			tasks.push_back(run_node_update(ctx, node));
			++idx;
		}
	}
	{
		trace::scope_guard _{ trace_id<"sched::run_wait">(), trace::span_kind::wait };
		sync_wait_or_dump(std::move(tasks), wait_phase::update);
	}
	{
		trace::scope_guard _{ trace_id<"sched::apply_structural">() };
		for (const auto& ctx : m_run_contexts) {
			ctx->apply_structural_changes();
		}
	}
}

auto gse::scheduler::update() -> void {
	trace::scope_guard _{ trace_id<"scheduler::update">() };
	{
		trace::scope_guard _{ trace_id<"sched::drain_hot_add">() };
		drain_hot_add_queue();
	}
	if (!m_dep_graph_checked) {
		promote_optional_deps();
		wire_component_deps();
		check_closed_dep_graph();
		check_state_dep_cycles();
		m_dep_graph_checked = true;
	}
	{
		trace::scope_guard _{ trace_id<"sched::apply_settings">() };
		for (auto& node : m_nodes) {
			if (node.invoke_apply_settings_fn) {
				node.invoke_apply_settings_fn(node.data.get(), m_channels_store);
			}
		}
	}
	advance_inits();
	dispatch_run_systems();
	{
		trace::scope_guard _{ trace_id<"sched::snapshot_all">() };
		snapshot_all_states();
	}
}

auto gse::scheduler::drain_hot_add_queue() -> void {
	std::vector<system_node> drained;
	{
		std::lock_guard _(m_hot_add_mutex);
		drained.swap(m_hot_add_queue);
	}
	if (drained.empty()) {
		return;
	}

	std::unordered_set<id> provided;
	std::unordered_map<id, const void*> staged;
	for (const auto& node : m_nodes) {
		provided.insert(node.state_id);
	}
	for (auto& node : drained) {
		admit_settings(node);
		provided.insert(node.state_id);
		staged[node.state_id] = node.state_ptr;
	}

	for (auto it = drained.begin(); it != drained.end();) {
		if (const auto rejection = gate_rejection(it->activation_gates, staged)) {
			provided.erase(it->state_id);
			staged.erase(it->state_id);
			drop_node(std::move(*it), *rejection);
			it = drained.erase(it);
		}
		else {
			++it;
		}
	}

	const auto missing_dep = [&](const system_node& node) -> std::optional<id> {
		for (const id dep : node.required_deps()) {
			if (!provided.contains(dep)) {
				return dep;
			}
		}
		return std::nullopt;
	};

	for (bool changed = true; changed;) {
		changed = false;
		for (auto it = drained.begin(); it != drained.end();) {
			if (const auto dep = missing_dep(*it)) {
				provided.erase(it->state_id);
				drop_node(std::move(*it), std::format("dependency {} is inactive", *dep));
				it = drained.erase(it);
				changed = true;
			}
			else {
				++it;
			}
		}
	}

	for (auto& node : drained) {
		register_node(std::move(node));
	}
	m_dep_graph_checked = false;
}

auto gse::scheduler::register_node(system_node node) -> void {
	assert(
		m_registry != nullptr,
		"scheduler::set_registry must be called before a system node is registered"
	);

	m_states.register_state(node.state_id, node.state_ptr, node.state_snapshot_ptr);
	for (const auto ensure_storage : node.ensure_storage_fns) {
		(m_registry->*ensure_storage)();
	}

	if ((!node.action_records.empty() || !node.axis_records.empty()) && m_actions_register_hook) {
		m_actions_register_hook(std::move(node.action_records), std::move(node.axis_records));
	}

	if (const auto rejection = gate_rejection(node.frame_gates, {})) {
		log::println(
			log::category::runtime,
			"system '{}' frame hook not wired: {}",
			node.system_name,
			*rejection
		);
		node.invoke_frame_fn = nullptr;
		node.frame_state_deps.clear();
	}

	m_update_graph.add_state(node.state_id, !node.invoke_run_fn);
	m_frame_graph.add_state(node.state_id, false);

	m_node_index.emplace(node.state_id, m_nodes.size());
	m_nodes.push_back(std::move(node));
}

auto gse::scheduler::drop_node(system_node node, const std::string_view reason) -> void {
	log::println(
		log::category::runtime,
		"system '{}' not registered: {}",
		node.system_name,
		reason
	);
	if (m_settings_retire_hook) {
		m_settings_retire_hook(node.state_ptr);
	}
}

auto gse::scheduler::admit_settings(system_node& node) -> void {
	if (!node.settings_record || !m_settings_register_hook) {
		return;
	}
	std::erase_if(
		node.settings_record->fallbacks,
		[this](const settings::settings_fallback& fallback) {
			const void* state = gate_state(fallback.gate.state, {});
			return !state || fallback.gate.holds(state);
		}
	);
	m_settings_register_hook(std::move(*node.settings_record));
	node.settings_record.reset();
}

auto gse::scheduler::add_system_node(system_node node) -> void {
	assert(m_registry != nullptr, "scheduler::set_registry must be called before add_system_node");
	assert(
		m_phase != scheduler_phase::shutdown,
		"scheduler::add_system_node called during shutdown"
	);

	if (m_staging) {
		admit_settings(node);
		m_candidates.push_back(std::move(node));
		return;
	}

	if (m_phase == scheduler_phase::boot) {
		admit_settings(node);
		if (const auto rejection = gate_rejection(node.activation_gates, {})) {
			m_gated_out.emplace(node.state_id, node.system_name);
			drop_node(std::move(node), *rejection);
			return;
		}
		register_node(std::move(node));
		return;
	}

	std::lock_guard _(m_hot_add_mutex);
	m_hot_add_queue.push_back(std::move(node));
	frame_demand::request_tick();
}

auto gse::scheduler::begin_staging() -> void {
	m_staging = true;
}

auto gse::scheduler::resolve_activation() -> void {
	std::unordered_set<id> provided;
	std::unordered_map<id, std::string> name_of;
	std::unordered_map<id, const void*> candidate_state;
	for (const auto& n : m_nodes) {
		provided.insert(n.state_id);
	}
	for (const auto& n : m_candidates) {
		provided.insert(n.state_id);
		name_of[n.state_id] = n.system_name;
		candidate_state[n.state_id] = n.state_ptr;
	}

	std::unordered_map<id, std::string> failed_requirement;

	std::unordered_set<id> published;
	for (const auto& n : m_candidates) {
		published.insert(n.channel_publishes.begin(), n.channel_publishes.end());
	}

	std::unordered_map<id, std::vector<id>> dependents;
	std::unordered_set<id> inactive;
	std::vector<id> work;

	for (const auto& [state_id, system_name] : m_gated_out) {
		provided.insert(state_id);
		name_of.emplace(state_id, system_name);
		inactive.insert(state_id);
		work.push_back(state_id);
	}

	std::unordered_set<id> unproduced_channels;

	for (const auto& n : m_candidates) {
		for (const id ch : n.channel_consumes) {
			if (!published.contains(ch)) {
				unproduced_channels.insert(ch);
			}
		}
		for (const id dep : n.required_deps()) {
			dependents[dep].push_back(n.state_id);
			if (!provided.contains(dep)) {
				log::println(
					log::level::warning,
					log::category::runtime,
					"system '{}': required dependency not provided by any registered system — likely a missing registration",
					n.system_name
				);
				if (inactive.insert(n.state_id).second) {
					work.push_back(n.state_id);
				}
			}
		}
		if (auto rejection = gate_rejection(n.activation_gates, candidate_state)) {
			failed_requirement.emplace(n.state_id, std::move(*rejection));
			if (inactive.insert(n.state_id).second) {
				work.push_back(n.state_id);
			}
		}
	}

	if (!unproduced_channels.empty()) {
		std::string tags;
		for (const id ch : unproduced_channels) {
			if (!tags.empty()) {
				tags += ", ";
			}
			tags += ch.tag();
		}
		log::println(
			log::level::warning,
			log::category::runtime,
			"{} consumed channels have no registered producer — no system declares them in a channel_write<...> parameter: {}",
			unproduced_channels.size(),
			tags
		);
	}

	for (std::size_t i = 0; i < work.size(); ++i) {
		for (const id dep : dependents[work[i]]) {
			if (inactive.insert(dep).second) {
				work.push_back(dep);
			}
		}
	}

	std::unordered_set<id> deferred;
	std::vector<id> deferred_work;
	for (const auto& n : m_candidates) {
		if (n.deferred && deferred.insert(n.state_id).second) {
			deferred_work.push_back(n.state_id);
		}
	}
	for (std::size_t i = 0; i < deferred_work.size(); ++i) {
		for (const id dep : dependents[deferred_work[i]]) {
			if (deferred.insert(dep).second) {
				deferred_work.push_back(dep);
			}
		}
	}

	for (auto& n : m_candidates) {
		if (!inactive.contains(n.state_id)) {
			if (deferred.contains(n.state_id)) {
				m_deferred_nodes.push_back(std::move(n));
			}
			else {
				register_node(std::move(n));
			}
			continue;
		}
		std::string reason;
		if (const auto it = failed_requirement.find(n.state_id); it != failed_requirement.end()) {
			reason = it->second;
		}
		if (reason.empty()) {
			for (const id dep : n.required_deps()) {
				if (inactive.contains(dep)) {
					const auto it = name_of.find(dep);
					reason = std::format(
						"dependency '{}' is inactive",
						it != name_of.end() ? it->second : std::string("<unprovided>")
					);
					break;
				}
			}
		}
		if (reason.empty()) {
			reason = "a required dependency is not provided by any registered system";
		}
		drop_node(std::move(n), reason);
	}

	m_candidates.clear();
	m_staging = false;
}

auto gse::scheduler::register_deferred() -> void {
	for (auto& n : m_deferred_nodes) {
		if (m_phase == scheduler_phase::boot) {
			register_node(std::move(n));
		}
		else {
			add_system_node(std::move(n));
		}
	}
	m_deferred_nodes.clear();
}

auto gse::scheduler::advance_one_init_system(system_node& node) -> async::task<> {
	const bool launching = node.stage.try_enter(
		system_stage::awaiting_init,
		system_stage::init_in_slice
	);
	if (!launching) {
		node.stage.try_enter(system_stage::init_between_slices, system_stage::init_in_slice);
	}
	auto _ = make_scope_exit(
		[&node] {
			node.stage.try_enter(system_stage::init_in_slice, system_stage::init_between_slices);
		}
	);

	if (!node.init_ctx) {
		node.init_ctx = std::make_unique<context>(
			*node.yield,
			m_states,
			m_resources_store,
			m_channels_store,
			*m_registry
		);
	}

	if (launching) {
		node.init_task = wrap_run_task(
			node.invoke_init_fn(*node.init_ctx, node.data.get()),
			[&node] {
				node.stage.enter(system_stage::initialized);
				node.yield->paused.set();
			}
		);
		node.init_task.start();
	}
	else if (!node.init_task.done()) {
		node.yield->paused.reset();
		node.yield->resume.set();
		co_await node.yield->paused.wait();
	}
}

auto gse::scheduler::run_node_update(context& ctx, system_node& node) -> async::task<> {
	trace::open_span _(node.update_wall_id, 0);

	for (const auto& dep : node.run_deps) {
		co_await m_update_graph.wait_state_ready(dep.state);
	}

	co_await node.invoke_run_fn(ctx, node.data.get());
	if (node.stage.state() != system_stage::ran) {
		node.stage.enter(system_stage::ran);
	}

	m_update_graph.notify_state_ready(node.state_id);
}

auto gse::wait_section_for(const wait_phase phase) -> wait_section_info {
	if (phase == wait_phase::init) {
		return { trace_id<"sched::wait::init">(), seconds(10.f) };
	}
	if (phase == wait_phase::frame) {
		return { trace_id<"sched::wait::frame">(), seconds(3.f) };
	}
	return { trace_id<"sched::wait::update">(), seconds(3.f) };
}

auto gse::scheduler::sync_wait_or_dump(std::vector<async::task<>>&& tasks, const wait_phase phase) -> void {
	if (tasks.empty()) {
		return;
	}

	const bool unwatched = phase == wait_phase::init && m_init_stall_dump > time{};
	const std::size_t task_count = tasks.size();

	std::atomic<bool> done_flag{ false };
	auto wrapper = [&]() -> async::task<> {
		co_await async::when_all(std::move(tasks));
		done_flag.store(true, std::memory_order_release);
	};
	auto w = wrapper();
	w.start();

	const auto [section_id, budget] = wait_section_for(phase);
	watchdog::section _{ section_id, budget };

	clock wait_clock;
	auto seen_pulse = watchdog::dump_pulse();
	int dump_count = 0;
	time last_dump{};
	constexpr int unwatched_dump_limit = 3;

	while (!done_flag.load(std::memory_order_acquire) || !w.done()) {
		if (!task::try_run_one()) {
			std::this_thread::yield();
		}
		bool dump = false;
		if (const auto pulse = watchdog::dump_pulse(); pulse != seen_pulse) {
			seen_pulse = pulse;
			dump = true;
		}
		else if (unwatched && dump_count < unwatched_dump_limit) {
			if (const auto elapsed = wait_clock.elapsed<float>(); elapsed - last_dump >= m_init_stall_dump) {
				last_dump = elapsed;
				dump = true;
			}
		}
		if (dump) {
			++dump_count;
			if (unwatched) {
				log::println(
					log::level::warning,
					log::category::runtime,
					"STALL [phase=init elapsed={::ms} dump=#{}] wait over {} task(s) (done_flag={} wrapper_done={})",
					wait_clock.elapsed<float>(),
					dump_count,
					task_count,
					done_flag.load(std::memory_order_acquire),
					w.done()
				);
			}
			log_stall_state(phase, wait_clock.elapsed<float>(), dump_count);
			if (m_stall_probe) {
				m_stall_probe();
			}
			log::flush();
		}
	}
}

auto gse::scheduler::set_stall_probe(std::function<void()> probe) -> void {
	m_stall_probe = std::move(probe);
}

auto gse::scheduler::set_init_stall_dump(const time interval) -> void {
	m_init_stall_dump = interval;
}

auto gse::scheduler::log_stall_state(const wait_phase phase, const time_t<float> elapsed, const int dump_count) -> void {
	if (phase == wait_phase::frame) {
		for (const auto& node : m_nodes) {
			if (!node.invoke_frame_fn) {
				continue;
			}
			if (m_frame_graph.is_state_ready(node.state_id)) {
				continue;
			}
			std::string missing;
			for (const id& dep : node.frame_state_deps) {
				if (!m_frame_graph.is_state_ready(dep)) {
					if (!missing.empty()) {
						missing += ", ";
					}
					missing += std::format("{}", dep);
				}
			}
			if (missing.empty()) {
				log::println(
					log::level::error,
					log::category::runtime,
					"STALL [phase={} elapsed={::ms} dump=#{}] frame system {} stuck inside frame() (all deps ready)",
					phase,
					elapsed,
					dump_count,
					node.trace_id
				);
			}
			else {
				log::println(
					log::level::error,
					log::category::runtime,
					"STALL [phase={} elapsed={::ms} dump=#{}] frame system {} waiting on deps: {}",
					phase,
					elapsed,
					dump_count,
					node.trace_id,
					missing
				);
			}
		}
		return;
	}

	for (const auto& node : m_nodes) {
		if (node.initialized()) {
			continue;
		}
		std::string pending;
		for (const id& dep : node.init_state_deps) {
			if (!dep_initialized(dep)) {
				if (!pending.empty()) {
					pending += ", ";
				}
				pending += std::format("{}", dep);
			}
		}
		log::println(
			log::level::warning,
			log::category::runtime,
			"STALL [phase={} elapsed={::ms} dump=#{}] system {} init() not complete (stage={} waiting on deps: {})",
			phase,
			elapsed,
			dump_count,
			node.trace_id,
			node.stage.state(),
			pending.empty() ? "none" : pending
		);
	}

	for (const auto& node : m_nodes) {
		if (!node.invoke_run_fn || !node.initialized()) {
			continue;
		}
		if (m_update_graph.is_state_ready(node.state_id)) {
			continue;
		}
		std::string missing;
		for (const auto& dep : node.run_deps) {
			if (!dep_initialized(dep.state)) {
				continue;
			}
			if (!m_update_graph.is_state_ready(dep.state)) {
				if (!missing.empty()) {
					missing += ", ";
				}
				missing += std::format("{}", dep.state);
			}
		}
		if (missing.empty()) {
			log::println(
				log::level::error,
				log::category::runtime,
				"STALL [phase={} elapsed={::ms} dump=#{}] system {} stuck inside run() (all deps ready)",
				phase,
				elapsed,
				dump_count,
				node.trace_id
			);
		}
		else {
			log::println(
				log::level::error,
				log::category::runtime,
				"STALL [phase={} elapsed={::ms} dump=#{}] system {} waiting on upstream deps: {}",
				phase,
				elapsed,
				dump_count,
				node.trace_id,
				missing
			);
		}
	}
}

auto gse::scheduler::render(const bool frame_ok, const std::function<void()>& in_frame) -> void {
	if (!frame_ok) {
		return;
	}

	trace::scope_guard _{ trace_id<"scheduler::render">() };

	context f_ctx(system_hook::frame, m_states, m_resources_store, m_channels_store, *m_registry);

	for (auto& node : m_nodes) {
		if (node.invoke_frame_fn && node.settled()) {
			continue;
		}
		m_frame_graph.notify_state_ready(node.state_id);
	}

	std::vector<async::task<>> tasks;
	std::vector<system_node*> task_nodes;
	for (auto& node : m_nodes) {
		if (!node.invoke_frame_fn) {
			continue;
		}
		if (!node.settled()) {
			continue;
		}
		tasks.push_back(run_node_frame(f_ctx, node));
		task_nodes.push_back(&node);
	}

	if (!tasks.empty()) {
		trace::scope_guard _{ trace_id<"scheduler::start_frame_tasks">() };
		task::group group(trace_id<"scheduler::start_frame_tasks">());
		for (std::size_t i = 0; i < tasks.size(); ++i) {
			group.post(
				[t_ptr = std::addressof(tasks[i])] {
					t_ptr->start();
				},
				task_nodes[i]->frame_start_id
			);
		}
		group.wait();
	}

	if (in_frame) {
		in_frame();
	}

	if (!tasks.empty()) {
		sync_wait_or_dump(std::move(tasks), wait_phase::frame);
		m_frame_graph.clear();
	}
}

auto gse::scheduler::shutdown() -> void {
	m_channels_store.clear();
	m_run_contexts.clear();
	m_node_index.clear();

	while (!m_nodes.empty()) {
		auto& node = m_nodes.back();
		persist_node(node);
		if (node.invoke_shutdown_fn) {
			node.invoke_shutdown_fn(node.data.get());
		}
		m_nodes.pop_back();
	}
}

auto gse::scheduler::persist() const -> void {
	trace::scope_guard _{ trace_id<"scheduler::persist">() };
	for (const system_node& node : m_nodes) {
		persist_node(node);
	}
}

auto gse::scheduler::persist_node(const system_node& node) -> void {
	if (node.invoke_persist_fn && node.stage.state() == system_stage::ran) {
		node.invoke_persist_fn(node.data.get());
	}
}

auto gse::scheduler::clear() -> void {
	m_nodes.clear();
	m_node_index.clear();
	m_gated_out.clear();
	m_run_contexts.clear();
	m_states.clear();
	m_resources_store.clear();
	m_channels_store.clear();
	m_dep_graph_checked = false;
	m_phase = scheduler_phase::boot;
}
