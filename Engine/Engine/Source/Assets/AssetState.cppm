export module gse.assets:asset_state;

import gse.concurrency;
import gse.core;
import gse.ecs;
import gse.fs;
import gse.gpu;
import gse.log;
import std;

import :resource_loader;

export namespace gse::asset {
	struct hot_reload_request {
		bool enabled = false;
	};

	struct [[= system_state<"Asset">{}]] data {
		[[= shared]] std::unordered_map<id, std::unique_ptr<resource::loader_base>> resource_loaders;
		file_watcher watcher;
		std::function<void()> enable_hot_reload_fn;
		std::function<void()> disable_hot_reload_fn;
		bool hot_reload_enabled = false;
		bool gpu_available = false;
		channel_write<gpu::gpu_resume_request> channels;
	};

	struct load_ctx {
		data& assets;
		channel_write<gpu::gpu_resume_request> channels;
	};

	[[= system_init{}]]
	auto init(
		context& ctx,
		std::optional<shared_view<gpu::context::data>> gpu_s,
		data& d,
		channel_write<gpu::gpu_resume_request> gpu_out
	) -> async::task<>;

	[[= system_run<>{}]]
	auto run(
		context& ctx,
		data& d,
		channel_read<hot_reload_request> reload_in
	) -> async::task<>;

	[[= system_shutdown{}]]
	auto shutdown(
		data& d
	) -> void;

	auto finalize_reloads(
		data& d
	) -> void;
}

auto gse::asset::init(context& ctx, const std::optional<shared_view<gpu::context::data>> gpu_s, data& d, const channel_write<gpu::gpu_resume_request> gpu_out) -> async::task<> {
	d.gpu_available = gpu_s.has_value();
	d.channels = gpu_out;
	if (!d.gpu_available) {
		log::println(
			log::category::assets,
			"no gpu context: textures, models and skinned models will load without device resources"
		);
	}
	return {};
}

auto gse::asset::run(context& ctx, data& d, const channel_read<hot_reload_request> reload_in) -> async::task<> {
	for (const auto& loader : std::views::values(d.resource_loaders)) {
		loader->flush();
	}

	for (const auto& request : reload_in.of<hot_reload_request>()) {
		if (request.enabled == d.hot_reload_enabled) {
			continue;
		}
		if (request.enabled) {
			if (d.enable_hot_reload_fn) {
				d.enable_hot_reload_fn();
			}
			log::println(log::category::assets, "Hot reload enabled");
		}
		else {
			if (d.disable_hot_reload_fn) {
				d.disable_hot_reload_fn();
			}
			log::println(log::category::assets, "Hot reload disabled");
		}
		d.hot_reload_enabled = request.enabled;
	}

	if (d.hot_reload_enabled) {
		d.watcher.poll();
	}
	return {};
}

auto gse::asset::finalize_reloads(data& d) -> void {
	for (const auto& loader : std::views::values(d.resource_loaders)) {
		loader->finalize_reloads();
	}
}

auto gse::asset::shutdown(data& d) -> void {
	task::wait_idle();
	d.resource_loaders.clear();
	d.channels = {};
}
