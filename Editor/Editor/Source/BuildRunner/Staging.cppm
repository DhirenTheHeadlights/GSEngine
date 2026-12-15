export module gse.ide.build:staging;

import std;
import gse;
import gse.win32;

export namespace gse::ide::staging {
	auto stage(
		const std::filesystem::path& output
	) -> std::expected<std::filesystem::path, std::string>;

	auto current(
		const std::filesystem::path& output
	) -> std::filesystem::path;

	auto current_stamp(
		const std::filesystem::path& output
	) -> std::string;

	auto running_stamp(
		const std::filesystem::path& running,
		const std::filesystem::path& output
	) -> std::string;

	auto awaiting_stage(
		const std::filesystem::path& output
	) -> bool;

	auto sweep(
		const std::filesystem::path& output
	) -> std::size_t;
}

namespace gse::ide::staging {
	constexpr std::string_view current_name = "current";
	constexpr std::string_view partial_suffix = ".partial";
	constexpr auto outside_settle = std::chrono::seconds(5);

	auto run_root(
		const std::filesystem::path& output
	) -> std::filesystem::path;

	auto image_stamp(
		const std::filesystem::path& output
	) -> std::expected<std::string, std::string>;

	auto link_finished(
		const std::filesystem::path& output
	) -> bool;

	auto copy_image(
		const std::filesystem::path& output,
		const std::filesystem::path& into
	) -> std::expected<void, std::string>;

	auto publish(
		const std::filesystem::path& output,
		std::string_view stamp
	) -> std::expected<void, std::string>;
}

auto gse::ide::staging::run_root(const std::filesystem::path& output) -> std::filesystem::path {
	return output.parent_path() / "run";
}

auto gse::ide::staging::image_stamp(const std::filesystem::path& output) -> std::expected<std::string, std::string> {
	std::error_code ec;
	const std::filesystem::file_time_type stamp = std::filesystem::last_write_time(output, ec);
	if (ec) {
		return std::unexpected(std::format("could not read {}: {}", output.generic_display_string(), ec.message()));
	}
	return std::to_string(stamp.time_since_epoch().count());
}

auto gse::ide::staging::link_finished(const std::filesystem::path& output) -> bool {
	void* handle = win32::CreateFileW(output.wstring().c_str(), win32::generic_read, win32::file_share_read, nullptr, win32::open_existing, win32::file_attribute_normal, nullptr);
	if (!win32::valid_handle(handle)) {
		return false;
	}
	win32::CloseHandle(handle);
	return true;
}

auto gse::ide::staging::copy_image(const std::filesystem::path& output, const std::filesystem::path& into) -> std::expected<void, std::string> {
	if (const std::expected<std::size_t, std::string> done = fs::copy_runtime(output.parent_path(), into); !done) {
		return std::unexpected(done.error());
	}
	return fs::copy_file(output, into / output.filename());
}

auto gse::ide::staging::publish(const std::filesystem::path& output, const std::string_view stamp) -> std::expected<void, std::string> {
	const std::filesystem::path pointer = run_root(output) / current_name;
	std::filesystem::path temporary = pointer;
	temporary += ".tmp";
	if (const std::expected<void, std::string> written = fs::write_text(temporary, stamp); !written) {
		return written;
	}
	if (!win32::MoveFileExW(temporary.c_str(), pointer.c_str(), win32::movefile_replace_existing | win32::movefile_write_through)) {
		return std::unexpected(std::format("could not replace '{}' (Windows error {})", pointer.generic_display_string(), win32::GetLastError()));
	}
	return {};
}

auto gse::ide::staging::stage(const std::filesystem::path& output) -> std::expected<std::filesystem::path, std::string> {
	if (!link_finished(output)) {
		return std::unexpected(std::format("{} is missing or still being written", output.generic_display_string()));
	}
	const std::expected<std::string, std::string> stamp = image_stamp(output);
	if (!stamp) {
		return std::unexpected(stamp.error());
	}

	const std::filesystem::path root = run_root(output);
	const std::filesystem::path destination = root / *stamp;
	std::error_code ec;
	if (!std::filesystem::exists(destination / output.filename(), ec)) {
		std::filesystem::path partial = destination;
		partial += partial_suffix;
		std::filesystem::remove_all(partial, ec);

		const std::expected<void, std::string> copied = copy_image(output, partial).and_then([&]() -> std::expected<void, std::string> {
			if (image_stamp(output) != stamp) {
				return std::unexpected(std::format("{} changed while it was being staged", output.generic_display_string()));
			}
			std::error_code rename_ec;
			std::filesystem::remove_all(destination, rename_ec);
			std::filesystem::rename(partial, destination, rename_ec);
			if (rename_ec) {
				return std::unexpected(std::format("could not move {} into place: {}", partial.generic_display_string(), rename_ec.message()));
			}
			return {};
		});
		if (!copied) {
			std::filesystem::remove_all(partial, ec);
			return std::unexpected(copied.error());
		}
	}

	if (const std::expected<void, std::string> published = publish(output, *stamp); !published) {
		return std::unexpected(published.error());
	}
	return destination / output.filename();
}

auto gse::ide::staging::current_stamp(const std::filesystem::path& output) -> std::string {
	std::string text = fs::read_text(run_root(output) / current_name);
	std::erase_if(text, [](const char c) {
		return std::isspace(static_cast<unsigned char>(c)) != 0;
	});
	return text;
}

auto gse::ide::staging::current(const std::filesystem::path& output) -> std::filesystem::path {
	const std::string stamp = current_stamp(output);
	if (stamp.empty()) {
		return {};
	}
	std::filesystem::path image = run_root(output) / stamp / output.filename();
	std::error_code ec;
	return std::filesystem::exists(image, ec) ? image : std::filesystem::path{};
}

auto gse::ide::staging::running_stamp(const std::filesystem::path& running, const std::filesystem::path& output) -> std::string {
	const std::filesystem::path folder = running.parent_path();
	if (folder.parent_path().lexically_normal() != run_root(output).lexically_normal()) {
		return {};
	}
	return folder.filename().generic_display_string();
}

auto gse::ide::staging::awaiting_stage(const std::filesystem::path& output) -> bool {
	std::error_code ec;
	const std::filesystem::file_time_type written = std::filesystem::last_write_time(output, ec);
	if (ec || std::filesystem::file_time_type::clock::now() - written < outside_settle) {
		return false;
	}
	const std::expected<std::string, std::string> stamp = image_stamp(output);
	return stamp && *stamp != current_stamp(output) && link_finished(output);
}

auto gse::ide::staging::sweep(const std::filesystem::path& output) -> std::size_t {
	const std::string live = current_stamp(output);
	std::size_t held = 0;
	std::error_code ec;
	for (const std::filesystem::directory_entry& entry : std::filesystem::directory_iterator(run_root(output), ec)) {
		const std::string name = entry.path().filename().generic_display_string();
		if (!entry.is_directory(ec) || name == live || name.ends_with(partial_suffix)) {
			continue;
		}
		std::error_code remove_ec;
		if (const std::filesystem::path image = entry.path() / output.filename(); std::filesystem::exists(image, remove_ec) && !std::filesystem::remove(image, remove_ec)) {
			++held;
			continue;
		}
		std::filesystem::remove_all(entry.path(), remove_ec);
	}
	return held;
}
