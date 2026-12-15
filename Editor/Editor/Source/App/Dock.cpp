module gse.ide.app:dock_impl;

import gse;
import std;

import :dock;

gse::ide::dock_tree::dock_tree(
	const dock_tree& other
) = default;

gse::ide::dock_tree::dock_tree(
	dock_tree&& other
) noexcept = default;

auto gse::ide::dock_tree::operator=(
	const dock_tree& other
) -> dock_tree& = default;

auto gse::ide::dock_tree::operator=(
	dock_tree&& other
) noexcept -> dock_tree& = default;

auto gse::ide::is_leaf(const dock_node& node) -> bool {
	return !node.first.exists() && !node.second.exists();
}

auto gse::ide::panel_desc_for(const std::span<const panel_desc> panels, const id id) -> const panel_desc* {
	const auto it = std::ranges::find(panels, id, &panel_desc::id);
	return it == panels.end() ? nullptr : &*it;
}

auto gse::ide::any_leaf(const dock_tree& tree) -> id {
	for (std::size_t i = 0; i < tree.nodes.size(); ++i) {
		if (is_leaf(tree.nodes.items()[i])) {
			return tree.nodes.ids()[i];
		}
	}
	return {};
}

auto gse::ide::first_leaf(const dock_tree& tree, const id node) -> id {
	id current = node;
	while (const dock_node* n = tree.nodes.try_get(current)) {
		if (is_leaf(*n)) {
			return current;
		}
		current = n->first;
	}
	return {};
}

auto gse::ide::make_node(dock_tree& tree) -> id {
	std::uint64_t next = 1;
	for (const id existing : tree.nodes.ids()) {
		next = std::max(next, existing.number() + 1);
	}
	const id node_id = generate_temp_id(next);
	tree.nodes.add(node_id, {});
	return node_id;
}

auto gse::ide::find_leaf(const dock_tree& tree, const id panel) -> id {
	for (std::size_t i = 0; i < tree.nodes.size(); ++i) {
		if (const dock_node& node = tree.nodes.items()[i]; is_leaf(node) && std::ranges::find(node.panels, panel) != node.panels.end()) {
			return tree.nodes.ids()[i];
		}
	}
	return {};
}

auto gse::ide::contains_panel(const dock_tree& tree, const id panel) -> bool {
	return find_leaf(tree, panel).exists();
}

auto gse::ide::anchor_of(const dock_tree& tree, const id panel) -> std::optional<dock_anchor> {
	const id leaf_id = find_leaf(tree, panel);
	if (!leaf_id.exists()) {
		return std::nullopt;
	}

	const dock_node& leaf = *tree.nodes.try_get(leaf_id);
	if (leaf.panels.size() > 1) {
		dock_anchor anchor;
		for (const id other : leaf.panels) {
			if (other != panel) {
				anchor.panels.push_back(other);
			}
		}
		return anchor;
	}

	if (!leaf.parent.exists()) {
		return std::nullopt;
	}

	const dock_node& split = *tree.nodes.try_get(leaf.parent);
	const bool first = split.first == leaf_id;
	const bool columns = split.axis == gui::layout::split_axis::columns;

	std::vector<id> sibling_nodes;
	collect_nodes(tree, first ? split.second : split.first, sibling_nodes);

	dock_anchor anchor{
		.location = columns ? (first ? gui::dock::location::left : gui::dock::location::right) : (first ? gui::dock::location::top : gui::dock::location::bottom),
		.ratio = first ? split.ratio : 1.f - split.ratio,
	};
	for (const id node_id : sibling_nodes) {
		const dock_node& node = *tree.nodes.try_get(node_id);
		anchor.panels.insert(anchor.panels.end(), node.panels.begin(), node.panels.end());
	}
	if (anchor.panels.empty()) {
		return std::nullopt;
	}
	return anchor;
}

auto gse::ide::lowest_common_node(const dock_tree& tree, const std::span<const id> panels) -> id {
	std::vector<id> chain;
	for (const id panel : panels) {
		const id leaf = find_leaf(tree, panel);
		if (!leaf.exists()) {
			continue;
		}
		if (chain.empty()) {
			for (id node = leaf; node.exists(); node = tree.nodes.try_get(node)->parent) {
				chain.push_back(node);
			}
			continue;
		}
		for (id node = leaf; node.exists(); node = tree.nodes.try_get(node)->parent) {
			if (const auto it = std::ranges::find(chain, node); it != chain.end()) {
				chain.erase(chain.begin(), it);
				break;
			}
		}
	}
	return chain.empty() ? id{} : chain.front();
}

auto gse::ide::panel_count(const dock_tree& tree) -> std::size_t {
	std::size_t total = 0;
	for (const dock_node& node : tree.nodes.items()) {
		total += node.panels.size();
	}
	return total;
}

auto gse::ide::is_popout(const dock_view& v) -> bool {
	return v.window.exists();
}

auto gse::ide::activate_panel(dock_tree& tree, const id panel) -> void {
	const id leaf_id = find_leaf(tree, panel);
	dock_node* leaf = tree.nodes.try_get(leaf_id);
	if (!leaf) {
		return;
	}
	const auto it = std::ranges::find(leaf->panels, panel);
	leaf->active_panel = static_cast<std::uint32_t>(std::distance(leaf->panels.begin(), it));
}

auto gse::ide::replace_child(dock_tree& tree, const id parent, const id from, const id to) -> void {
	dock_node* node = tree.nodes.try_get(parent);
	if (!node) {
		tree.root = to;
	}
	else if (node->first == from) {
		node->first = to;
	}
	else if (node->second == from) {
		node->second = to;
	}

	if (dock_node* moved = tree.nodes.try_get(to)) {
		moved->parent = parent;
	}
}

auto gse::ide::detach_child(dock_tree& tree, const id parent, const id child) -> void {
	dock_node* node = tree.nodes.try_get(parent);
	if (!node) {
		return;
	}
	const id sibling = node->first == child ? node->second : node->first;
	const id grandparent = node->parent;
	replace_child(tree, grandparent, parent, sibling);
	tree.nodes.remove(parent);
	tree.nodes.remove(child);
}

auto gse::ide::prune_empty_leaves(dock_tree& tree) -> void {
	for (bool pruned = true; pruned;) {
		pruned = false;
		for (std::size_t i = 0; i < tree.nodes.size(); ++i) {
			const dock_node& node = tree.nodes.items()[i];
			if (!is_leaf(node) || !node.panels.empty()) {
				continue;
			}
			const id leaf_id = tree.nodes.ids()[i];
			if (leaf_id == tree.root) {
				tree.nodes.remove(leaf_id);
				tree.root.reset();
			}
			else {
				detach_child(tree, node.parent, leaf_id);
			}
			pruned = true;
			break;
		}
	}
}

auto gse::ide::collect_nodes(const dock_tree& tree, const id node, std::vector<id>& out) -> void {
	const dock_node* current = tree.nodes.try_get(node);
	if (!current) {
		return;
	}
	out.push_back(node);
	collect_nodes(tree, current->first, out);
	collect_nodes(tree, current->second, out);
}

auto gse::ide::insert_panel(dock_tree& tree, const dock_insert& what) -> void {
	remove_panel(tree, what.panel);

	if (!tree.root.exists()) {
		const id leaf_id = make_node(tree);
		tree.nodes.try_get(leaf_id)->panels.push_back(what.panel);
		tree.root = leaf_id;
		return;
	}

	const id anchor = tree.nodes.contains(what.target) ? what.target : tree.root;

	if (what.location == gui::dock::location::center || what.location == gui::dock::location::none) {
		const id host = first_leaf(tree, anchor);
		dock_node* leaf = tree.nodes.try_get(host);
		leaf->panels.push_back(what.panel);
		leaf->active_panel = static_cast<std::uint32_t>(leaf->panels.size() - 1);
		return;
	}

	const id new_leaf = make_node(tree);
	tree.nodes.try_get(new_leaf)->panels.push_back(what.panel);

	const id split_id = make_node(tree);
	const id anchor_parent = tree.nodes.try_get(anchor)->parent;

	const bool new_first = what.location == gui::dock::location::left || what.location == gui::dock::location::top;
	dock_node* split = tree.nodes.try_get(split_id);
	if (what.location == gui::dock::location::left || what.location == gui::dock::location::right) {
		split->axis = gui::layout::split_axis::columns;
	}
	else {
		split->axis = gui::layout::split_axis::rows;
	}
	split->first = new_first ? new_leaf : anchor;
	split->second = new_first ? anchor : new_leaf;
	split->ratio = std::clamp(new_first ? what.ratio : 1.f - what.ratio, 0.05f, 0.95f);

	replace_child(tree, anchor_parent, anchor, split_id);
	tree.nodes.try_get(new_leaf)->parent = split_id;
	tree.nodes.try_get(anchor)->parent = split_id;
}

auto gse::ide::insert_group(dock_tree& from, dock_tree& to, const id group, const dock_drop& where) -> void {
	const dock_node* leaf = from.nodes.try_get(group);
	if (!leaf || leaf->panels.empty()) {
		return;
	}

	const std::vector<id> moved = leaf->panels;
	const id active = moved[std::min<std::size_t>(leaf->active_panel, moved.size() - 1)];

	for (const id panel : moved) {
		remove_panel(from, panel);
	}

	insert_panel(to, { .panel = moved.front(), .target = where.node, .location = where.space.hot });

	const id landed = find_leaf(to, moved.front());
	for (const id panel : moved | std::views::drop(1)) {
		insert_panel(
			to,
			{ .panel = panel, .target = landed, .location = gui::dock::location::center }
		);
	}

	activate_panel(to, active);
}

auto gse::ide::panels_of(const dock_tree& tree) -> std::vector<id> {
	std::vector<id> out;
	for (const dock_node& node : tree.nodes.items()) {
		out.insert(out.end(), node.panels.begin(), node.panels.end());
	}
	return out;
}

auto gse::ide::remove_panel(dock_tree& tree, const id panel) -> void {
	const id leaf_id = find_leaf(tree, panel);
	dock_node* leaf = tree.nodes.try_get(leaf_id);
	if (!leaf) {
		return;
	}

	const auto it = std::ranges::find(leaf->panels, panel);
	const auto removed = static_cast<std::uint32_t>(std::distance(leaf->panels.begin(), it));
	leaf->panels.erase(it);

	if (tree.maximized == panel) {
		tree.maximized.reset();
	}

	if (!leaf->panels.empty()) {
		if (leaf->active_panel >= leaf->panels.size()) {
			leaf->active_panel = static_cast<std::uint32_t>(leaf->panels.size() - 1);
		}
		else if (leaf->active_panel > removed) {
			leaf->active_panel -= 1;
		}
		return;
	}

	if (leaf_id == tree.root) {
		tree.nodes.remove(leaf_id);
		tree.root.reset();
		return;
	}

	detach_child(tree, leaf->parent, leaf_id);
}

auto gse::ide::min_size_of(const dock_tree& tree, const id node, const dock_metrics& metrics, const std::span<const panel_desc> panels) -> vec2f {
	const dock_node* current = tree.nodes.try_get(node);
	if (!current) {
		return {};
	}

	if (is_leaf(*current)) {
		vec2f smallest{ 0.f, 0.f };
		for (const id panel : current->panels) {
			if (const panel_desc* desc = panel_desc_for(panels, panel)) {
				smallest.x() = std::max(smallest.x(), desc->min_size.x() * metrics.scale);
				smallest.y() = std::max(smallest.y(), desc->min_size.y() * metrics.scale);
			}
		}
		smallest.y() += metrics.header_height * metrics.scale;
		return smallest;
	}

	const vec2f a = min_size_of(tree, current->first, metrics, panels);
	const vec2f b = min_size_of(tree, current->second, metrics, panels);
	const float gutter = metrics.divider_thickness * metrics.scale;

	if (current->axis == gui::layout::split_axis::columns) {
		return { a.x() + b.x() + gutter, std::max(a.y(), b.y()) };
	}
	return { std::max(a.x(), b.x()), a.y() + b.y() + gutter };
}

auto gse::ide::split_params_for(const dock_tree& tree, const dock_node& node, const rectf& area, const dock_metrics& metrics, const std::span<const panel_desc> panels) -> gui::layout::split_params {
	const vec2f first_min = min_size_of(tree, node.first, metrics, panels);
	const vec2f second_min = min_size_of(tree, node.second, metrics, panels);
	const bool columns = node.axis == gui::layout::split_axis::columns;
	return {
		.container = area,
		.axis = node.axis,
		.ratio = node.ratio,
		.min_first = columns ? first_min.x() : first_min.y(),
		.min_second = columns ? second_min.x() : second_min.y(),
		.divider_thickness = metrics.divider_thickness * metrics.scale,
		.divider_bias = columns ? -1.f : 1.f,
	};
}

auto gse::ide::place_node(const dock_tree& tree, const id node, const rectf& area, const dock_metrics& metrics, const std::span<const panel_desc> panels, dock_layout& out) -> void {
	const dock_node* current = tree.nodes.try_get(node);
	if (!current) {
		return;
	}

	if (is_leaf(*current)) {
		out.leaves.push_back({ .node = node, .rect = area });
		return;
	}

	const gui::layout::split_result split = gui::layout::resolve_split(
		split_params_for(tree, *current, area, metrics, panels)
	);
	out.dividers.push_back({ .node = node, .rect = split.divider, .axis = current->axis });
	place_node(tree, current->first, split.first, metrics, panels, out);
	place_node(tree, current->second, split.second, metrics, panels, out);
}

auto gse::ide::resolve(const dock_tree& tree, const rectf& frame, const dock_metrics& metrics, const std::span<const panel_desc> panels) -> dock_layout {
	dock_layout out;
	if (const id leaf = find_leaf(tree, tree.maximized); leaf.exists()) {
		out.leaves.push_back({ .node = leaf, .rect = frame });
		return out;
	}
	place_node(tree, tree.root, frame, metrics, panels, out);
	return out;
}

auto gse::ide::drag_split_ratios(dock_tree& tree, const id node, const rectf& area, const dock_metrics& metrics, const std::span<const panel_desc> panels, const gui::layout::split_drag& drag, bool& consumed) -> void {
	dock_node* current = tree.nodes.try_get(node);
	if (!current || is_leaf(*current)) {
		return;
	}

	gui::layout::split_drag local = drag;
	local.blocked = drag.blocked || (consumed && !current->divider_drag.dragging);

	const gui::layout::split_result split = gui::layout::update_split(
		split_params_for(tree, *current, area, metrics, panels),
		local,
		current->divider_drag
	);
	if (current->divider_drag.dragging) {
		current->ratio = split.ratio;
	}
	consumed = consumed || current->divider_drag.dragging;

	const id first = current->first;
	const id second = current->second;
	drag_split_ratios(tree, first, split.first, metrics, panels, drag, consumed);
	drag_split_ratios(tree, second, split.second, metrics, panels, drag, consumed);
}

auto gse::ide::update_dividers(dock_tree& tree, const rectf& frame, const dock_metrics& metrics, const std::span<const panel_desc> panels, const gui::layout::split_drag& drag) -> dock_layout {
	if (!find_leaf(tree, tree.maximized).exists()) {
		bool consumed = false;
		drag_split_ratios(tree, tree.root, frame, metrics, panels, drag, consumed);
	}
	return resolve(tree, frame, metrics, panels);
}

auto gse::ide::dragging_axis(const dock_tree& tree) -> std::optional<gui::layout::split_axis> {
	const auto it = std::ranges::find_if(
		tree.nodes.items(),
		[](const dock_node& node) {
			return node.divider_drag.dragging;
		}
	);
	if (it == tree.nodes.items().end()) {
		return std::nullopt;
	}
	return it->axis;
}

auto gse::ide::divider_at(const dock_layout& layout, const vec2f mouse) -> const dock_divider* {
	const auto it = std::ranges::find_if(
		layout.dividers,
		[mouse](const dock_divider& divider) {
			return divider.rect.contains(mouse);
		}
	);
	return it == layout.dividers.end() ? nullptr : &*it;
}

auto gse::ide::drop_target(const dock_tree& tree, const dock_layout& layout, const dock_metrics& metrics, const dock_drag& drag, const vec2f mouse) -> std::optional<dock_drop> {
	const auto hit = std::ranges::find_if(
		layout.leaves,
		[mouse](const dock_placement& leaf) {
			return leaf.rect.contains(mouse);
		}
	);
	if (hit == layout.leaves.end()) {
		return std::nullopt;
	}

	const id source = drag.group.exists() ? drag.group : find_leaf(tree, drag.panel);
	const bool own_leaf = hit->node == source;
	if (own_leaf && (drag.group.exists() || tree.nodes.try_get(source)->panels.size() == 1)) {
		return std::nullopt;
	}

	dock_drop drop{ .node = hit->node, .space = gui::layout::dock_space(hit->rect, metrics.scale) };

	if (own_leaf) {
		for (gui::dock::area& area : drop.space.areas) {
			if (area.dock_location == gui::dock::location::center) {
				area.rect = {};
				break;
			}
		}
	}

	drop.space.select(mouse);
	return drop;
}

auto gse::ide::slot_of_node(const std::unordered_map<id, std::size_t>& index_of, const id node) -> std::string {
	const auto it = index_of.find(node);
	return it == index_of.end() ? std::string() : std::to_string(it->second);
}

auto gse::ide::node_at_slot(const std::unordered_map<std::size_t, id>& id_of, const std::string& value) -> id {
	std::size_t slot = 0;
	if (std::from_chars(value.data(), value.data() + value.size(), slot).ec != std::errc{}) {
		return {};
	}
	const auto it = id_of.find(slot);
	return it == id_of.end() ? id{} : it->second;
}

auto gse::ide::primary_tree_sections() -> dock_tree_sections {
	return {
		.header = "dock",
		.node_prefix = std::string(dock_node_section_prefix),
		.adopt_new_panels = true,
	};
}

auto gse::ide::window_tree_sections(const std::size_t index) -> dock_tree_sections {
	return {
		.header = std::format("{}{} tree", dock_window_section_prefix, index),
		.node_prefix = std::format("{}{} tree node ", dock_window_section_prefix, index),
	};
}

auto gse::ide::serialize_tree(const dock_tree& tree, const std::span<const panel_desc> panels, const dock_tree_sections& where) -> std::string {
	std::vector<id> order;
	collect_nodes(tree, tree.root, order);

	std::unordered_map<id, std::size_t> index_of;
	for (std::size_t i = 0; i < order.size(); ++i) {
		index_of.emplace(order[i], i);
	}

	std::string known;
	for (const panel_desc& desc : panels) {
		if (!known.empty()) {
			known.push_back(',');
		}
		known.append(desc.name);
	}

	std::string out;
	out.append(std::format("[{}]\n", where.header));
	out.append(std::format("root = {}\n", slot_of_node(index_of, tree.root)));
	out.append(
		std::format(
			"maximized = {}\n",
			tree.maximized.exists() ? tree.maximized.tag() : std::string_view()
		)
	);
	if (where.adopt_new_panels) {
		out.append(std::format("known = {}\n", known));
	}

	for (std::size_t i = 0; i < order.size(); ++i) {
		const dock_node& node = *tree.nodes.try_get(order[i]);
		out.push_back('\n');
		out.append(std::format("[{}{}]\n", where.node_prefix, i));
		if (is_leaf(node)) {
			std::string names;
			for (const id panel : node.panels) {
				if (!names.empty()) {
					names.push_back(',');
				}
				names.append(panel.tag());
			}
			out.append("kind = leaf\n");
			out.append(std::format("panels = {}\n", names));
			out.append(std::format("active = {}\n", node.active_panel));
		}
		else {
			out.append("kind = split\n");
			out.append(std::format("axis = {}\n", enum_to_string(node.axis)));
			out.append(std::format("ratio = {}\n", node.ratio));
			out.append(std::format("first = {}\n", slot_of_node(index_of, node.first)));
			out.append(std::format("second = {}\n", slot_of_node(index_of, node.second)));
		}
	}

	return out;
}

auto gse::ide::deserialize_tree(const std::span<const layout_store::section> sections, const std::span<const panel_desc> panels, const dock_tree_sections& where) -> std::optional<dock_tree> {
	std::map<std::size_t, const layout_store::section*> raw;
	const layout_store::section* header = nullptr;

	for (const layout_store::section& section : sections) {
		if (section.name == where.header) {
			header = &section;
			continue;
		}
		if (!section.name.starts_with(where.node_prefix)) {
			continue;
		}
		const std::string_view digits = std::string_view(section.name).substr(
			where.node_prefix.size()
		);
		std::size_t slot = 0;
		if (std::from_chars(digits.data(), digits.data() + digits.size(), slot).ec != std::errc{}) {
			continue;
		}
		raw.emplace(slot, &section);
	}

	if (!header || raw.empty()) {
		return std::nullopt;
	}

	dock_tree tree;
	std::unordered_map<std::size_t, id> id_of;
	for (const std::size_t slot : std::views::keys(raw)) {
		id_of.emplace(slot, make_node(tree));
	}

	std::size_t restored_panels = 0;
	for (const auto& [slot, section] : raw) {
		dock_node& node = *tree.nodes.try_get(id_of.at(slot));
		const auto kind = section->values.find("kind");
		if (kind == section->values.end()) {
			return std::nullopt;
		}

		if (kind->second == "leaf") {
			if (const auto it = section->values.find("panels"); it != section->values.end()) {
				for (const auto& part : std::views::split(std::string_view(it->second), ',')) {
					const auto name = std::string_view(part);
					const auto desc = std::ranges::find(panels, name, &panel_desc::name);
					if (desc == panels.end() || std::ranges::find(node.panels, desc->id) != node.panels.end()) {
						continue;
					}
					node.panels.push_back(desc->id);
					++restored_panels;
				}
			}
			if (const auto it = section->values.find("active"); it != section->values.end()) {
				std::uint32_t active = 0;
				if (std::from_chars(it->second.data(), it->second.data() + it->second.size(), active).ec == std::errc{}) {
					node.active_panel = active;
				}
			}
			if (node.active_panel >= node.panels.size()) {
				if (node.panels.empty()) {
					node.active_panel = 0;
				}
				else {
					node.active_panel = static_cast<std::uint32_t>(node.panels.size() - 1);
				}
			}
			continue;
		}

		if (const auto it = section->values.find("axis"); it != section->values.end()) {
			enum_from_string(it->second, node.axis);
		}
		if (const auto it = section->values.find("ratio"); it != section->values.end()) {
			float ratio = 0.5f;
			if (std::from_chars(it->second.data(), it->second.data() + it->second.size(), ratio).ec == std::errc{}) {
				node.ratio = std::clamp(ratio, 0.05f, 0.95f);
			}
		}
		if (const auto it = section->values.find("first"); it != section->values.end()) {
			node.first = node_at_slot(id_of, it->second);
		}
		if (const auto it = section->values.find("second"); it != section->values.end()) {
			node.second = node_at_slot(id_of, it->second);
		}
		if (!node.first.exists() || !node.second.exists()) {
			return std::nullopt;
		}
		tree.nodes.try_get(node.first)->parent = id_of.at(slot);
		tree.nodes.try_get(node.second)->parent = id_of.at(slot);
	}

	if (const auto it = header->values.find("root"); it != header->values.end()) {
		tree.root = node_at_slot(id_of, it->second);
	}
	if (!tree.root.exists() || restored_panels == 0) {
		return std::nullopt;
	}

	prune_empty_leaves(tree);
	if (!tree.root.exists()) {
		return std::nullopt;
	}

	if (where.adopt_new_panels) {
		std::vector<std::string_view> known;
		if (const auto it = header->values.find("known"); it != header->values.end()) {
			for (const auto& part : std::views::split(std::string_view(it->second), ',')) {
				known.push_back(std::string_view(part));
			}
		}

		for (const panel_desc& desc : panels) {
			const bool was_known = std::ranges::find(known, desc.name) != known.end();
			if (!contains_panel(tree, desc.id) && !was_known && !desc.start_hidden) {
				insert_panel(
					tree,
					{
						.panel = desc.id,
						.target = any_leaf(tree),
						.location = gui::dock::location::center,
					}
				);
			}
		}
	}

	if (const auto it = header->values.find("maximized"); it != header->values.end() && !it->second.empty()) {
		if (const auto desc = std::ranges::find(panels, it->second, &panel_desc::name); desc != panels.end() && contains_panel(tree, desc->id)) {
			tree.maximized = desc->id;
		}
	}

	return tree;
}
auto gse::ide::serialize_windows(const std::span<const dock_window_layout> windows, const std::span<const panel_desc> panels) -> std::string {
	std::string out;
	for (const auto& [index, window] : std::views::enumerate(windows)) {
		out.push_back('\n');
		out.append(std::format("[{}{}]\n", dock_window_section_prefix, index));
		out.append(std::format("x = {}\n", window.position.x()));
		out.append(std::format("y = {}\n", window.position.y()));
		out.append(std::format("width = {}\n", window.size.x()));
		out.append(std::format("height = {}\n", window.size.y()));
		out.push_back('\n');
		out.append(
			serialize_tree(
				window.tree,
				panels,
				window_tree_sections(static_cast<std::size_t>(index))
			)
		);
	}
	return out;
}

auto gse::ide::deserialize_windows(const std::span<const layout_store::section> sections, const std::span<const panel_desc> panels) -> std::vector<dock_window_layout> {
	std::map<std::size_t, const layout_store::section*> raw;

	for (const layout_store::section& section : sections) {
		if (!section.name.starts_with(dock_window_section_prefix)) {
			continue;
		}
		const std::string_view digits = std::string_view(section.name).substr(
			dock_window_section_prefix.size()
		);
		std::size_t slot = 0;
		const auto parsed = std::from_chars(digits.data(), digits.data() + digits.size(), slot);
		if (parsed.ec != std::errc{} || parsed.ptr != digits.data() + digits.size()) {
			continue;
		}
		raw.emplace(slot, &section);
	}

	auto read_int = [](const layout_store::section& section, const std::string_view key, const int fallback) {
		const auto it = section.values.find(std::string(key));
		if (it == section.values.end()) {
			return fallback;
		}
		int value = 0;
		if (std::from_chars(it->second.data(), it->second.data() + it->second.size(), value).ec != std::errc{}) {
			return fallback;
		}
		return value;
	};

	std::vector<dock_window_layout> out;
	for (const auto& [slot, section] : raw) {
		std::optional<dock_tree> tree = deserialize_tree(
			sections,
			panels,
			window_tree_sections(slot)
		);
		if (!tree) {
			continue;
		}
		const vec2i size{ read_int(*section, "width", 640), read_int(*section, "height", 480) };
		if (size.x() <= 0 || size.y() <= 0) {
			continue;
		}
		out.push_back({
			.tree = std::move(*tree),
			.position = { read_int(*section, "x", 0), read_int(*section, "y", 0) },
			.size = size,
		});
	}
	return out;
}

auto gse::ide::serialize_anchors(const std::unordered_map<id, dock_anchor>& anchors, const std::span<const panel_desc> panels) -> std::string {
	std::string out;
	for (const panel_desc& desc : panels) {
		const auto it = anchors.find(desc.id);
		if (it == anchors.end()) {
			continue;
		}
		std::string names;
		for (const id panel : it->second.panels) {
			if (!names.empty()) {
				names.push_back(',');
			}
			names.append(panel.tag());
		}
		out.push_back('\n');
		out.append(std::format("[{}{}]\n", dock_anchor_section_prefix, desc.name));
		out.append(std::format("panels = {}\n", names));
		out.append(std::format("location = {}\n", enum_to_string(it->second.location)));
		out.append(std::format("ratio = {}\n", it->second.ratio));
	}
	return out;
}

auto gse::ide::deserialize_anchors(const std::span<const layout_store::section> sections, const std::span<const panel_desc> panels) -> std::unordered_map<id, dock_anchor> {
	std::unordered_map<id, dock_anchor> out;
	for (const layout_store::section& section : sections) {
		if (!section.name.starts_with(dock_anchor_section_prefix)) {
			continue;
		}
		const std::string_view name = std::string_view(section.name).substr(
			dock_anchor_section_prefix.size()
		);
		const auto owner = std::ranges::find(panels, name, &panel_desc::name);
		const auto names = section.values.find("panels");
		if (owner == panels.end() || names == section.values.end()) {
			continue;
		}

		dock_anchor anchor;
		for (const auto& part : std::views::split(std::string_view(names->second), ',')) {
			if (const auto desc = std::ranges::find(panels, std::string_view(part), &panel_desc::name); desc != panels.end()) {
				anchor.panels.push_back(desc->id);
			}
		}
		if (anchor.panels.empty()) {
			continue;
		}
		if (const auto it = section.values.find("location"); it != section.values.end()) {
			enum_from_string(it->second, anchor.location);
		}
		if (const auto it = section.values.find("ratio"); it != section.values.end()) {
			float ratio = 0.5f;
			if (std::from_chars(it->second.data(), it->second.data() + it->second.size(), ratio).ec == std::errc{}) {
				anchor.ratio = std::clamp(ratio, 0.05f, 0.95f);
			}
		}
		out.emplace(owner->id, std::move(anchor));
	}
	return out;
}

auto gse::ide::dock_shelf_bands::of(const gui::panel_edge edge) const -> const rectf& {
	return bands[static_cast<std::size_t>(edge)];
}

auto gse::ide::dock_shelf_bands::occupied(const gui::panel_edge edge) const -> bool {
	const rectf& band = of(edge);
	return band.width() > 0.f && band.height() > 0.f;
}

auto gse::ide::dock_shelf_bands::contains(const vec2f point) const -> bool {
	return std::ranges::any_of(
		bands,
		[point](const rectf& band) {
			return band.width() > 0.f && band.height() > 0.f && band.contains(point);
		}
	);
}

auto gse::ide::shelf_band_thickness(const gui::style& sty) -> float {
	return sty.title_bar_height;
}

auto gse::ide::shelf_bands(const rectf& frame, const std::span<const dock_shelf_entry> shelf, const float thickness) -> dock_shelf_bands {
	dock_shelf_bands out{ .inner = frame };
	constexpr std::array order{ gui::panel_edge::left, gui::panel_edge::right, gui::panel_edge::top, gui::panel_edge::bottom };

	for (const gui::panel_edge edge : order) {
		if (std::ranges::find(shelf, edge, &dock_shelf_entry::edge) == shelf.end()) {
			continue;
		}

		const rectf area = out.inner;
		const float across = edge == gui::panel_edge::left || edge == gui::panel_edge::right ? area.width() : area.height();
		const float band_extent = std::min(thickness, across);

		switch (edge) {
			case gui::panel_edge::left:
				out.bands[static_cast<std::size_t>(edge)] = rectf::from_position_size(
					area.top_left(),
					{ band_extent, area.height() }
				);
				out.inner = rectf::from_position_size(
					{ area.left() + band_extent, area.top() },
					{ area.width() - band_extent, area.height() }
				);
				break;
			case gui::panel_edge::right:
				out.bands[static_cast<std::size_t>(edge)] = rectf::from_position_size(
					{ area.right() - band_extent, area.top() },
					{ band_extent, area.height() }
				);
				out.inner = rectf::from_position_size(
					area.top_left(),
					{ area.width() - band_extent, area.height() }
				);
				break;
			case gui::panel_edge::top:
				out.bands[static_cast<std::size_t>(edge)] = rectf::from_position_size(
					area.top_left(),
					{ area.width(), band_extent }
				);
				out.inner = rectf::from_position_size(
					{ area.left(), area.top() - band_extent },
					{ area.width(), area.height() - band_extent }
				);
				break;
			case gui::panel_edge::bottom:
				out.bands[static_cast<std::size_t>(edge)] = rectf::from_position_size(
					{ area.left(), area.bottom() + band_extent },
					{ area.width(), band_extent }
				);
				out.inner = rectf::from_position_size(
					area.top_left(),
					{ area.width(), area.height() - band_extent }
				);
				break;
		}
	}

	return out;
}

auto gse::ide::shelf_body(const rectf& inner, const gui::panel_edge edge, const float ratio) -> rectf {
	const rectf& area = inner;
	const float clamped = std::clamp(ratio, shelf_min_ratio, shelf_max_ratio);

	switch (edge) {
		case gui::panel_edge::left:
			return rectf::from_position_size(
				area.top_left(),
				{ area.width() * clamped, area.height() }
			);
		case gui::panel_edge::right:
			return rectf::from_position_size(
				{ area.right() - area.width() * clamped, area.top() },
				{ area.width() * clamped, area.height() }
			);
		case gui::panel_edge::top:
			return rectf::from_position_size(
				area.top_left(),
				{ area.width(), area.height() * clamped }
			);
		case gui::panel_edge::bottom:
			return rectf::from_position_size(
				{ area.left(), area.bottom() + area.height() * clamped },
				{ area.width(), area.height() * clamped }
			);
	}
	return {};
}

auto gse::ide::shelf_edge_of(const std::span<const dock_shelf_entry> shelf, const id panel) -> std::optional<gui::panel_edge> {
	const auto it = std::ranges::find(shelf, panel, &dock_shelf_entry::panel);
	if (it == shelf.end()) {
		return std::nullopt;
	}
	return it->edge;
}

auto gse::ide::serialize_shelf(const std::span<const dock_shelf_entry> shelf, const std::span<const panel_desc> panels) -> std::string {
	std::string out;
	for (const auto& [index, entry] : std::views::enumerate(shelf)) {
		const panel_desc* desc = panel_desc_for(panels, entry.panel);
		if (!desc) {
			continue;
		}
		out.push_back('\n');
		out.append(std::format("[{}{}]\n", dock_shelf_section_prefix, index));
		out.append(std::format("panel = {}\n", desc->name));
		out.append(std::format("edge = {}\n", enum_to_string(entry.edge)));
	}
	return out;
}

auto gse::ide::deserialize_shelf(const std::span<const layout_store::section> sections, const std::span<const panel_desc> panels) -> std::vector<dock_shelf_entry> {
	std::map<std::size_t, const layout_store::section*> raw;

	for (const layout_store::section& section : sections) {
		if (!section.name.starts_with(dock_shelf_section_prefix)) {
			continue;
		}
		const std::string_view digits = std::string_view(section.name).substr(
			dock_shelf_section_prefix.size()
		);
		std::size_t slot = 0;
		const auto parsed = std::from_chars(digits.data(), digits.data() + digits.size(), slot);
		if (parsed.ec != std::errc{} || parsed.ptr != digits.data() + digits.size()) {
			continue;
		}
		raw.emplace(slot, &section);
	}

	std::vector<dock_shelf_entry> out;
	for (const layout_store::section* section : std::views::values(raw)) {
		const auto name = section->values.find("panel");
		if (name == section->values.end()) {
			continue;
		}
		const auto desc = std::ranges::find(panels, name->second, &panel_desc::name);
		if (desc == panels.end() || !desc->pinnable || std::ranges::find(out, desc->id, &dock_shelf_entry::panel) != out.end()) {
			continue;
		}

		dock_shelf_entry entry{ .panel = desc->id };
		if (const auto it = section->values.find("edge"); it != section->values.end()) {
			enum_from_string(it->second, entry.edge);
		}
		out.push_back(entry);
	}
	return out;
}
