export module gse.concurrency:async_task;

import gse.assert;
import gse.core;
import gse.diag;
import gse.log;
import std;

import :frame_arena;
import :task;

namespace gse::async {
	struct suspend_and_capture;

	struct suspend_and_start_inline;
}

export namespace gse::async {
	template <typename T = void>
	class task;

	struct final_awaiter {
		static auto await_ready() noexcept -> bool;

		template <typename P>
		static auto await_suspend(
			std::coroutine_handle<P> h
		) noexcept -> std::coroutine_handle<>;

		static auto await_resume() noexcept -> void;
	};

	struct checked_handle {
		std::coroutine_handle<> handle;
		std::uint64_t generation = 0;
	};

	auto track_frame(
		std::coroutine_handle<> h
	) -> checked_handle;

	auto untrack_frame(
		void* frame
	) -> void;

	auto resume_checked(
		const checked_handle& tracked
	) -> bool;

	auto resume_checked_with(
		const checked_handle& tracked,
		void (*before_resume)(void*),
		void* context
	) -> bool;

	auto post_resumes(
		std::span<const checked_handle> handles,
		id trace
	) -> void;

	auto completed_marker() noexcept -> void*;

	struct promise_base {
		std::atomic<void*> m_continuation{ nullptr };
		std::atomic<bool> m_started{ false };
		std::atomic<bool> m_detached{ false };
		std::atomic<bool> m_finished{ false };

		static auto initial_suspend() noexcept -> std::suspend_always;

		static auto final_suspend() noexcept -> final_awaiter;

		auto unhandled_exception() -> void;

		auto operator new(
			std::size_t size
		) -> void*;

		auto operator delete(
			void* ptr,
			std::size_t size
		) -> void;

		template <typename Awaitable>
		auto await_transform(
			Awaitable&& aw
		) -> decltype(auto);
	};

	template <typename T>
	struct value_promise : promise_base {
		std::optional<T> m_result;

		auto get_return_object() -> task<T>;

		auto return_value(
			T value
		) -> void;

		auto result() -> T;
	};

	template <typename T>
	struct value_promise<T&> : promise_base {
		T* m_result = nullptr;

		auto get_return_object() -> task<T&>;

		auto return_value(
			T& value
		) -> void;

		auto result() -> T&;
	};

	struct void_promise : promise_base {
		auto get_return_object() -> task<>;

		static auto return_void() noexcept -> void;

		auto result() const -> void;
	};

	template <typename T>
	class task {
	public:
		using promise_type = std::conditional_t<std::is_void_v<T>, void_promise, value_promise<T>>;
		using handle_type = std::coroutine_handle<promise_type>;

		task() noexcept = default;

		explicit task(
			handle_type h
		) noexcept;

		~task();

		task(
			task&& other
		) noexcept;

		auto operator=(
			task&& other
		) noexcept -> task&;

		task(
			const task&
		) = delete;

		auto operator=(
			const task&
		) -> task& = delete;

		auto start() -> void;

		auto done() const -> bool;

		struct awaiter {
			handle_type m_handle;

			auto await_ready() const noexcept -> bool;

			auto await_suspend(
				std::coroutine_handle<> caller
			) noexcept -> std::coroutine_handle<>;

			auto await_resume() -> T;
		};

		auto operator co_await() noexcept -> awaiter;

	private:
		friend struct suspend_and_capture;
		friend struct suspend_and_start_inline;

		auto consume_start_handle() -> std::coroutine_handle<>;

		handle_type m_handle{};
	};

	auto when_all(
		task<> a,
		task<> b
	) -> task<>;

	auto when_all(
		task<> a,
		task<> b,
		task<> c
	) -> task<>;

	auto when_all(
		task<> a,
		task<> b,
		task<> c,
		task<> d
	) -> task<>;

	auto when_all(
		std::vector<task<>> tasks
	) -> task<>;

	auto when_all_inline(
		std::vector<task<>> tasks
	) -> task<>;

	auto sync_wait(
		task<>&& t
	) -> void;

	template <typename T>
	auto sync_wait(
		task<T>&& t
	) -> T;

	struct yield_to_worker_t {
		auto await_ready() const noexcept -> bool;

		auto await_suspend(
			std::coroutine_handle<> h
		) const -> void;

		auto await_resume() const noexcept -> void;
	};

	[[nodiscard]] auto yield_to_worker() noexcept -> yield_to_worker_t;
}

namespace gse::async {
	inline constexpr std::size_t tracked_frame_warn_threshold = 4096;

	inline std::mutex tracked_frames_mutex;
	inline std::unordered_map<void*, std::uint64_t> tracked_frames;
	inline std::atomic<std::uint64_t> tracked_generation{ 0 };
	inline std::atomic<std::size_t> tracked_frame_count{ 0 };
	inline bool tracked_frame_warned = false;
}

template <typename P>
auto gse::async::final_awaiter::await_suspend(std::coroutine_handle<P> h) noexcept -> std::coroutine_handle<> {
	const bool detached = h.promise().m_detached.load(std::memory_order_acquire);
	void* const previous = h.promise().m_continuation.exchange(
		completed_marker(),
		std::memory_order_acq_rel
	);
	if (detached) {
		h.destroy();
	}
	else {
		h.promise().m_finished.store(true, std::memory_order_release);
	}
	if (previous == nullptr || previous == completed_marker()) {
		return std::noop_coroutine();
	}
	return std::coroutine_handle<>::from_address(previous);
}

template <typename Awaitable>
decltype(auto) gse::async::promise_base::await_transform(Awaitable&& aw) {
	return std::forward<Awaitable>(aw);
}

template <typename T>
auto gse::async::value_promise<T>::get_return_object() -> task<T> {
	return task<T>{ std::coroutine_handle<value_promise<T>>::from_promise(*this) };
}

template <typename T>
auto gse::async::value_promise<T>::return_value(T value) -> void {
	m_result.emplace(std::move(value));
}

template <typename T>
auto gse::async::value_promise<T>::result() -> T {
	return std::move(*m_result);
}

template <typename T>
auto gse::async::value_promise<T&>::get_return_object() -> task<T&> {
	return task<T&>{ std::coroutine_handle<value_promise<T&>>::from_promise(*this) };
}

template <typename T>
auto gse::async::value_promise<T&>::return_value(T& value) -> void {
	m_result = std::addressof(value);
}

template <typename T>
auto gse::async::value_promise<T&>::result() -> T& {
	return *m_result;
}

template <typename T>
gse::async::task<T>::task(handle_type h) noexcept : m_handle(h) {}

template <typename T>
gse::async::task<T>::~task() {
	if (m_handle) {
		m_handle.destroy();
	}
}

template <typename T>
gse::async::task<T>::task(task&& other) noexcept : m_handle(other.m_handle) {
	other.m_handle = {};
}

template <typename T>
auto gse::async::task<T>::operator=(task&& other) noexcept -> task& {
	if (this != &other) {
		if (m_handle) {
			m_handle.destroy();
		}
		m_handle = other.m_handle;
		other.m_handle = {};
	}
	return *this;
}

template <typename T>
auto gse::async::task<T>::start() -> void {
	if (!m_handle) {
		return;
	}
	if (m_handle.promise().m_started.exchange(true, std::memory_order_acq_rel)) {
		return;
	}
	m_handle.resume();
}

template <typename T>
auto gse::async::task<T>::consume_start_handle() -> std::coroutine_handle<> {
	if (!m_handle || m_handle.promise().m_started.exchange(true, std::memory_order_acq_rel)) {
		return {};
	}
	const handle_type consumed = m_handle;
	consumed.promise().m_detached.store(true, std::memory_order_release);
	m_handle = {};
	return consumed;
}

template <typename T>
auto gse::async::task<T>::done() const -> bool {
	return !m_handle || m_handle.promise().m_finished.load(std::memory_order_acquire);
}

template <typename T>
auto gse::async::task<T>::awaiter::await_ready() const noexcept -> bool {
	return !m_handle || m_handle.promise().m_finished.load(std::memory_order_acquire);
}

template <typename T>
auto gse::async::task<T>::awaiter::await_suspend(std::coroutine_handle<> caller) noexcept -> std::coroutine_handle<> {
	auto& promise = m_handle.promise();
	if (!promise.m_started.exchange(true, std::memory_order_acq_rel)) {
		promise.m_continuation.store(caller.address(), std::memory_order_release);
		return m_handle;
	}
	void* expected = nullptr;
	if (promise.m_continuation.compare_exchange_strong(expected, caller.address(), std::memory_order_acq_rel, std::memory_order_acquire)) {
		return std::noop_coroutine();
	}
	while (!promise.m_finished.load(std::memory_order_acquire)) {
		std::this_thread::yield();
	}
	return caller;
}

template <typename T>
auto gse::async::task<T>::awaiter::await_resume() -> T {
	if constexpr (std::is_void_v<T>) {
		if (m_handle) {
			m_handle.promise().result();
		}
	}
	else {
		return m_handle.promise().result();
	}
}

template <typename T>
auto gse::async::task<T>::operator co_await() noexcept -> awaiter {
	return awaiter{ m_handle };
}

template <typename T>
auto gse::async::sync_wait(task<T>&& t) -> T {
	std::atomic<bool> done_flag{ false };
	std::optional<T> result;

	auto wrapper = [&]() -> task<> {
		result.emplace(co_await std::move(t));
		done_flag.store(true, std::memory_order_release);
	};

	auto w = wrapper();
	w.start();

	while (!done_flag.load(std::memory_order_acquire)) {
		if (!gse::task::try_run_one()) {
			std::this_thread::yield();
		}
	}

	while (!w.done()) {
		std::this_thread::yield();
	}

	return std::move(*result);
}
