export module gse.dx12:command_pools;

import gse.assert;
import gse.directx;
import gse.gpu_backend;
import gse.log;
import std;

import :device;

export namespace gse::dx12 {
	class command_pools {
	public:
		auto bind(
			device* owner,
			std::size_t worker_count
		) -> void;

		auto reset_worker_command_pools(
			std::uint32_t frame_index
		) -> void;

		[[nodiscard]] auto acquire_worker_command_buffer(
			gpu::queue_type queue_type,
			std::size_t worker_index,
			std::uint32_t frame_index
		) -> gpu::command_buffer_handle;

		auto begin_one_time_commands(
			gpu::command_buffer_handle cmd
		) -> void;

		auto end_commands(
			gpu::command_buffer_handle cmd
		) -> void;

		[[nodiscard]] auto create_transient_command_pool(
			bool compute
		) -> gpu::transient_pool_handle;

		[[nodiscard]] auto allocate_transient_primary(
			gpu::transient_pool_handle pool
		) -> gpu::command_buffer_handle;

		auto transient_pool_try_reset(
			gpu::transient_pool_handle pool,
			std::uint64_t queue_progress
		) -> void;

		auto transient_pool_mark_in_use(
			gpu::transient_pool_handle pool,
			std::uint64_t value
		) -> void;

		auto transient_pool_reset_all(
			gpu::transient_pool_handle pool
		) -> void;

	private:
		struct entry {
			directx::com_ptr<directx::ID3D12CommandAllocator> allocator;
			directx::com_ptr<directx::ID3D12GraphicsCommandList> list;
		};

		struct list_pool {
			std::vector<entry> entries;
			std::size_t used = 0;
			std::uint64_t high_water = 0;
			bool compute = false;
		};

		[[nodiscard]] auto create_entry(
			list_pool& pool,
			std::string_view name
		) -> bool;

		[[nodiscard]] auto transient_pool(
			gpu::transient_pool_handle pool
		) -> list_pool&;

		device* m_owner = nullptr;
		std::array<std::vector<std::array<list_pool, gpu::max_frames_in_flight>>, gpu::queue_type_count> m_worker_lists;
		std::vector<std::unique_ptr<list_pool>> m_transient_pools;
		std::shared_mutex m_transient_mutex;
	};
}

auto gse::dx12::command_pools::bind(device* owner, const std::size_t worker_count) -> void {
	m_owner = owner;
	for (std::size_t qi = 0; qi < m_worker_lists.size(); ++qi) {
		m_worker_lists[qi].resize(worker_count);
		for (auto& frames : m_worker_lists[qi]) {
			for (auto& p : frames) {
				p.compute = qi == static_cast<std::size_t>(gpu::queue_type::compute);
			}
		}
	}
}

auto gse::dx12::command_pools::create_entry(list_pool& pool, const std::string_view name) -> bool {
	long allocator_hr = 0;
	auto allocator = directx::create_command_allocator(m_owner->raw_device(), pool.compute, &allocator_hr);
	if (!allocator) {
		log::println(log::level::error, log::category::dx12, "{} command allocator creation FAILED hr=0x{:08x} removed=0x{:08x}", name, static_cast<std::uint32_t>(allocator_hr), static_cast<std::uint32_t>(m_owner->raw_device()->GetDeviceRemovedReason()));
		m_owner->drain_validation_messages();
		m_owner->dump_dred_once();
		return false;
	}
	long list_hr = 0;
	auto list = directx::create_command_list(m_owner->raw_device(), allocator.get(), pool.compute, &list_hr);
	if (!list) {
		log::println(log::level::error, log::category::dx12, "{} command list creation FAILED hr=0x{:08x} removed=0x{:08x}", name, static_cast<std::uint32_t>(list_hr), static_cast<std::uint32_t>(m_owner->raw_device()->GetDeviceRemovedReason()));
		m_owner->drain_validation_messages();
		m_owner->dump_dred_once();
		return false;
	}
	directx::set_object_name(list.get(), name.data(), name.size());
	m_owner->register_list(list.get());
	pool.entries.push_back(entry{
		.allocator = std::move(allocator),
		.list = std::move(list),
	});
	return true;
}

auto gse::dx12::command_pools::reset_worker_command_pools(const std::uint32_t frame_index) -> void {
	for (auto& workers : m_worker_lists) {
		for (auto& frames : workers) {
			frames[frame_index % frames.size()].used = 0;
		}
	}
}

auto gse::dx12::command_pools::acquire_worker_command_buffer(const gpu::queue_type queue_type, const std::size_t worker_index, const std::uint32_t frame_index) -> gpu::command_buffer_handle {
	auto& workers = m_worker_lists[static_cast<std::size_t>(queue_type)];
	assert(worker_index < workers.size(), "dx12: worker index {} out of bounds (worker_count: {})", worker_index, workers.size());
	auto& frames = workers[worker_index];
	auto& p = frames[frame_index % frames.size()];
	if (p.used == p.entries.size()) {
		const auto name = std::format("gse.worker {} w{} f{} #{}", p.compute ? "compute" : "graphics", worker_index, frame_index % frames.size(), p.entries.size());
		if (!create_entry(p, name)) {
			return {};
		}
	}
	auto& e = p.entries[p.used++];
	e.allocator->Reset();
	e.list->Reset(e.allocator.get(), nullptr);
	m_owner->reset_acquired_list(e.list.get());
	return std::bit_cast<gpu::command_buffer_handle>(e.list.get());
}

auto gse::dx12::command_pools::begin_one_time_commands(gpu::command_buffer_handle) -> void {}

auto gse::dx12::command_pools::end_commands(const gpu::command_buffer_handle cmd) -> void {
	m_owner->close_list(std::bit_cast<directx::ID3D12GraphicsCommandList*>(cmd));
}

auto gse::dx12::command_pools::transient_pool(const gpu::transient_pool_handle pool) -> list_pool& {
	const std::shared_lock _(m_transient_mutex);
	assert(pool.index < m_transient_pools.size(), "dx12: transient pool {} was never created", pool.index);
	return *m_transient_pools[pool.index];
}

auto gse::dx12::command_pools::create_transient_command_pool(const bool compute) -> gpu::transient_pool_handle {
	const std::unique_lock _(m_transient_mutex);
	const auto index = static_cast<std::uint32_t>(m_transient_pools.size());
	m_transient_pools.push_back(std::make_unique<list_pool>(list_pool{ .compute = compute }));
	return gpu::transient_pool_handle{ .index = index };
}

auto gse::dx12::command_pools::allocate_transient_primary(const gpu::transient_pool_handle pool) -> gpu::command_buffer_handle {
	auto& p = transient_pool(pool);
	if (p.used == p.entries.size()) {
		const auto name = std::format("gse.transient {} p{} #{}", p.compute ? "compute" : "graphics", pool.index, p.entries.size());
		if (!create_entry(p, name)) {
			return {};
		}
	}
	auto& e = p.entries[p.used++];
	e.list->Reset(e.allocator.get(), nullptr);
	m_owner->reset_acquired_list(e.list.get());
	return std::bit_cast<gpu::command_buffer_handle>(e.list.get());
}

auto gse::dx12::command_pools::transient_pool_try_reset(const gpu::transient_pool_handle pool, const std::uint64_t queue_progress) -> void {
	auto& p = transient_pool(pool);
	if (p.used == 0 || queue_progress < p.high_water) {
		return;
	}
	for (std::size_t i = 0; i < p.used; ++i) {
		p.entries[i].allocator->Reset();
	}
	p.used = 0;
}

auto gse::dx12::command_pools::transient_pool_mark_in_use(const gpu::transient_pool_handle pool, const std::uint64_t value) -> void {
	auto& p = transient_pool(pool);
	if (value > p.high_water) {
		p.high_water = value;
	}
}

auto gse::dx12::command_pools::transient_pool_reset_all(const gpu::transient_pool_handle pool) -> void {
	auto& p = transient_pool(pool);
	for (std::size_t i = 0; i < p.used; ++i) {
		p.entries[i].allocator->Reset();
	}
	p.used = 0;
}
