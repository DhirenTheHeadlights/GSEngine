export module gse.gpu:command_dispatch;

import std;

import :command_contract;

import gse.gpu_backend;
import gse.meta;

export namespace gse::gpu {
	template <typename B>
	[[nodiscard]] auto command_dispatch_for() -> const command_dispatch*;
}

template <typename B>
auto gse::gpu::command_dispatch_for() -> const command_dispatch* {
	static constexpr command_dispatch dispatch = meta::build_dispatch<command_dispatch, pass_recorder, meta::value_receiver<B, command_buffer_handle>, command_dispatch_excludes>();
	return &dispatch;
}
