module gse.runtime:attached_link_impl;

import gse.core;
import gse.gpu;
import gse.log;
import gse.stacktrace;
import gse.win32;
import std;

import :attached_link;
import :engine;

namespace gse {
	std::atomic<void*> fatal_pipe = nullptr;

	auto copy_fatal_field(
		char* field,
		std::size_t capacity,
		std::string_view text
	) -> void;
}

auto gse::copy_fatal_field(char* field, const std::size_t capacity, const std::string_view text) -> void {
	const std::size_t count = std::min(text.size(), capacity - 1);
	std::ranges::copy(text.substr(0, count), field);
	field[count] = '\0';
}

auto gse::set_fatal_pipe(void* const editor_pipe) -> void {
	fatal_pipe.store(editor_pipe, std::memory_order_release);
}

auto gse::report_fatal_to_editor(const std::source_location& loc, const std::string_view comment) -> void {
	auto* pipe = fatal_pipe.load(std::memory_order_acquire);
	if (!pipe) {
		return;
	}

	attached_fatal_message message{ .magic = attached_fatal_magic, .line = loc.line() };
	copy_fatal_field(message.file, attached_fatal_field, loc.file_name());
	copy_fatal_field(message.function, attached_fatal_field, clean_symbol(loc.function_name()));
	copy_fatal_field(message.comment, attached_fatal_field, comment);

	win32::DWORD written = 0;
	win32::WriteFile(pipe, &message, sizeof(message), &written, nullptr);
}

auto gse::drain_editor_pipe(void*& editor_pipe, attached_pipe_reader& reader, engine& e) -> void {
	win32::DWORD available = 0;
	while (win32::PeekNamedPipe(editor_pipe, nullptr, 0, nullptr, &available, nullptr) && available > 0) {
		win32::DWORD read = 0;
		const auto remaining = static_cast<win32::DWORD>(reader.expected - reader.received);
		if (!win32::ReadFile(editor_pipe, reader.bytes.data() + reader.received, remaining, &read, nullptr) || read == 0) {
			break;
		}
		reader.received += read;
		if (reader.received < reader.expected) {
			continue;
		}

		std::uint32_t magic = 0;
		std::memcpy(&magic, reader.bytes.data(), sizeof(magic));

		if (!reader.have_magic) {
			std::size_t total = 0;
			if (magic == attached_input_magic) {
				total = sizeof(attached_input_message);
			}
			else if (magic == attached_resize_magic) {
				total = sizeof(attached_resize_message);
			}
			if (total == 0) {
				log::println(
					log::level::warning,
					log::category::general,
					"attached pipe: unknown message magic {:#x}; closing pipe",
					magic
				);
				win32::CloseHandle(editor_pipe);
				editor_pipe = nullptr;
				return;
			}
			reader.have_magic = true;
			reader.expected = total;
			continue;
		}

		if (magic == attached_resize_magic) {
			attached_resize_message message{};
			std::memcpy(&message, reader.bytes.data(), sizeof(message));
			e.push_attached_resize(message.extent);
		}
		else {
			attached_input_message message{};
			std::memcpy(&message, reader.bytes.data(), sizeof(message));
			e.push_attached_input(message.event);
		}

		reader.received = 0;
		reader.expected = sizeof(std::uint32_t);
		reader.have_magic = false;
	}
}

auto gse::announce_attached_surface(void* const editor_pipe, const gpu::shared_output_announcement& announcement) -> void {
	attached_surface_message message{
		.magic = attached_surface_magic,
		.pid = win32::GetCurrentProcessId(),
		.revision = announcement.revision,
		.extent = announcement.output.extent,
		.format = announcement.output.format,
		.backend = gpu::active_backend,
		.produced_semaphore_handle = announcement.output.produced_semaphore,
		.consumed_semaphore_handle = announcement.output.consumed_semaphore,
	};
	std::ranges::transform(
		announcement.output.surfaces,
		std::ranges::begin(message.surface_handles),
		&gpu::shared_surface::handle
	);

	win32::DWORD written = 0;
	win32::WriteFile(editor_pipe, &message, sizeof(message), &written, nullptr);
}

auto gse::attached_process_id() -> std::uint32_t {
	return win32::GetCurrentProcessId();
}
