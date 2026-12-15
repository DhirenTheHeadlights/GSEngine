module gse.ide.format_query;

import gse;
import gse.format;
import gse.ide.app;
import gse.ide.build;
import gse.ide.config;
import gse.ide.workspace;
import std;

auto gse::ide::read_source(const std::filesystem::path& path) -> std::optional<source_text> {
	std::ifstream in(path, std::ios::binary);
	if (!in) {
		return std::nullopt;
	}
	const std::string content{ std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>() };

	source_text out;
	out.crlf = content.contains("\r\n");
	for (auto part : content | std::views::split('\n')) {
		std::string line(part.begin(), part.end());
		if (out.crlf && line.ends_with('\r')) {
			line.pop_back();
		}
		out.lines.push_back(std::move(line));
	}
	return out;
}

auto gse::ide::write_source(const std::filesystem::path& path, const source_text& text) -> bool {
	std::ofstream file(path, std::ios::binary | std::ios::trunc);
	if (!file) {
		return false;
	}
	const std::string_view newline = text.crlf ? "\r\n" : "\n";
	for (std::size_t i = 0; i < text.lines.size(); ++i) {
		if (i > 0) {
			file << newline;
		}
		file << text.lines[i];
	}
	return static_cast<bool>(file);
}

auto gse::ide::open_and_unsaved(const workspace::data& ws, const std::filesystem::path& path) -> bool {
	for (const id doc_id : ws.documents.order()) {
		const document& doc = ws.documents.at(doc_id);
		std::error_code ec;
		if (doc.persistence != document_persistence::clean && std::filesystem::equivalent(doc.path, path, ec)) {
			return true;
		}
	}
	return false;
}

auto gse::ide::format_file(const workspace::data& ws, const format::options& opts, const std::filesystem::path& path, const bool dry_run) -> format_report {
	if (open_and_unsaved(ws, path)) {
		return { .outcome = build_inbox::format_outcome::unsaved };
	}

	std::optional<source_text> text = read_source(path);
	if (!text) {
		return { .outcome = build_inbox::format_outcome::unreadable };
	}

	format_report report{ .first = format::format_lines(text->lines, opts) };
	std::vector<std::string> again = text->lines;
	report.second = format::format_lines(again, opts);

	const bool changed = !report.first.blocks.empty() || report.first.reindented > 0;
	if (!changed) {
		report.outcome = build_inbox::format_outcome::unchanged;
	}
	else if (dry_run) {
		report.outcome = build_inbox::format_outcome::would_change;
	}
	else if (!write_source(path, *text)) {
		report.outcome = build_inbox::format_outcome::unwritable;
	}
	else {
		report.outcome = build_inbox::format_outcome::formatted;
	}
	return report;
}

auto gse::ide::answer_format_request(const workspace::data& ws, const format::options& opts, const build_inbox::format_request& request) -> std::vector<std::string> {
	std::vector<std::string> out;
	const std::filesystem::path path = request.file.is_absolute() ? request.file : request.cwd / request.file;
	out.push_back(std::format("field file {}", path.generic_display_string()));

	const format_report report = format_file(ws, opts, path, request.dry_run);
	switch (report.outcome) {
		case build_inbox::format_outcome::unsaved:
			out.push_back("error the file is open in a code panel with unsaved changes; save or close it first, because formatting the disk copy would fork it from the buffer.");
			return out;
		case build_inbox::format_outcome::unreadable:
			out.push_back("error the file could not be read.");
			return out;
		default:
			break;
	}

	out.push_back(std::format("count blocks {}", report.first.blocks.size()));
	out.push_back(std::format("count reindented {}", report.first.reindented));
	out.push_back(std::format("count second_blocks {}", report.second.blocks.size()));
	out.push_back(std::format("count second_reindented {}", report.second.reindented));
	out.push_back(std::format("field idempotent {}", report.second.blocks.empty() && report.second.reindented == 0 ? "1" : "0"));

	switch (report.outcome) {
		case build_inbox::format_outcome::unwritable:
			out.push_back("error the formatted text could not be written back.");
			break;
		case build_inbox::format_outcome::formatted:
			out.push_back("field outcome formatted");
			break;
		case build_inbox::format_outcome::would_change:
			out.push_back("field outcome would_change");
			break;
		default:
			out.push_back("field outcome unchanged");
			break;
	}
	return out;
}

auto gse::ide::format_query_system::run(context&, data& d, const channel_read<build_inbox::format_batch_request> batches_in, const channel_write<build_inbox::format_batch_done> batches_out, const shared_view<workspace_system::data> workspace_d, const shared_view<config_system::data> config_d) -> async::task<> {
	const format::options opts{
		.indent_width = config_d.indent_width,
		.indent_with_spaces = config_d.indent_with_spaces,
	};

	for (const build_inbox::format_batch_request& batch : batches_in.of<build_inbox::format_batch_request>()) {
		build_inbox::format_batch_done done{ .id = batch.id };
		for (const std::filesystem::path& file : batch.files) {
			done.files.push_back({ .path = file, .outcome = format_file(workspace_d.ws, opts, file, false).outcome });
		}
		batches_out.push<build_inbox::format_batch_done>(std::move(done));
	}

	for (const build_inbox::format_request& request : d.scan.take().value_or(std::vector<build_inbox::format_request>{})) {
		build_inbox::consume_format_request(request.id);
		build_inbox::publish({
			.id = request.id,
			.outcome = build_inbox::status::ok,
			.lines = answer_format_request(workspace_d.ws, opts, request),
		});
	}

	if (!d.scan.active() && d.poll.tick()) {
		d.scan.start([] {
			std::vector<build_inbox::format_request> owned = build_inbox::peek_format_requests();
			std::erase_if(owned, [](const build_inbox::format_request& request) {
				return !config::owns_request(request.cwd, request.project);
			});
			return owned;
		}, trace_id<"format_query::scan">(), task::lane::io);
	}
	co_return;
}
