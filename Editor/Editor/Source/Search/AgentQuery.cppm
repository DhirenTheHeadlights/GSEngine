export module gse.ide.search:agent_query;

import std;
import gse;

import gse.ide.analysis;
import gse.ide.build;
import gse.ide.config;

import :index;
import :types;

export namespace gse::ide::search {
	struct resolved_query {
		build_inbox::symbol_query query;
		file_key file;
	};

	auto scan_agent_queries(
	) -> std::vector<resolved_query>;

	auto answer_agent_queries(
		const index_state& index,
		std::span<const resolved_query> queries
	) -> void;
}

namespace gse::ide::search {
	enum class site_role {
		definition,
		declaration,
		reference,
	};

	struct query_site {
		std::filesystem::path path;
		file_id file{};
		std::string qualified;
		std::string type;
		analysis::symbol_kind kind = analysis::symbol_kind::type;
		std::uint32_t line = 0;
		std::uint32_t column = 0;
		site_role role = site_role::definition;
	};

	struct query_sites {
		std::vector<query_site> shown;
		std::size_t total = 0;
	};

	struct ranked_symbol {
		int score = 0;
		const symbol_entry* symbol = nullptr;
	};

	struct source_extent {
		std::uint32_t last = 0;
		bool complete = false;
	};

	auto query_file(
		const build_inbox::symbol_query& query
	) -> std::filesystem::path;

	auto split_qualifier(
		std::string_view name
	) -> std::pair<std::string, std::string>;

	auto is_outline_kind(
		analysis::symbol_kind kind
	) -> bool;

	auto describe_role(
		site_role role
	) -> std::string_view;

	auto query_mode(
		const build_inbox::symbol_query& query
	) -> std::string_view;

	auto ranked_matches(
		const symbol_index& symbols,
		std::string_view name
	) -> std::expected<std::vector<ranked_symbol>, lookup_failure>;

	auto matching_anchor(
		std::span<const ranked_symbol> anchors,
		file_id file,
		std::uint32_t line,
		std::uint32_t column
	) -> const symbol_entry*;

	auto named_sites(
		const index_state& index,
		std::string_view name,
		std::size_t limit
	) -> std::expected<query_sites, lookup_error>;

	auto reference_sites(
		const index_state& index,
		std::string_view name,
		std::size_t limit
	) -> std::expected<query_sites, lookup_error>;

	auto resolve_sites(
		const index_state& index,
		const resolved_query& resolved,
		std::size_t limit
	) -> std::expected<query_sites, lookup_error>;

	auto outline_sites(
		const index_state& index,
		const file_key& file,
		std::size_t limit
	) -> std::expected<query_sites, lookup_error>;

	auto indexed_source(
		const index_state& index,
		file_id file
	) -> std::shared_ptr<const content_entry>;

	auto definition_extent(
		const content_entry& source,
		std::uint32_t first,
		std::uint32_t limit
	) -> source_extent;

	auto answer_query(
		const index_state& index,
		const resolved_query& resolved
	) -> std::vector<std::string>;
}
