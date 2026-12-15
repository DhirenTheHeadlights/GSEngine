export module gse.diag:profile_aggregator;

import gse.containers;
import gse.core;
import gse.math;
import gse.meta;
import gse.time;
import std;

import :trace;

export namespace gse::profile {
	using sample_time = time_t<double>;

	enum struct domain : std::uint8_t {
		cpu,
		gpu,
	};

	struct row {
		id id;
		sample_time ema;
		sample_time last;
		sample_time peak;
		std::uint64_t sample_count = 0;
	};

	struct report_entry {
		id id;
		sample_time total;
		sample_time per_frame;
		sample_time ema;
		sample_time last;
		sample_time peak;
		double calls_per_frame = 0.0;
		sample_time main_per_frame;
		double main_calls_per_frame = 0.0;
		std::uint64_t sample_count = 0;
		std::uint64_t peak_frame = 0;
		std::uint64_t spike_count = 0;
		std::uint32_t dominant_tid = 0;
	};

	auto build_report(
		domain domain,
		std::vector<report_entry>& out
	) -> void;

	auto lookup_report(
		id id,
		domain domain
	) -> std::optional<report_entry>;

	auto frames_profiled() -> std::uint64_t;

	auto mean_frame_time() -> sample_time;

	auto ingest_frame() -> void;

	auto ingest_gpu_sample(
		id pass_id,
		sample_time duration
	) -> void;

	constexpr std::array<std::string_view, 3> gpu_queue_names{ "graphics", "compute", "video encode" };

	auto ingest_gpu_queue_frame(
		std::size_t queue,
		sample_time busy,
		sample_time span
	) -> void;

	auto set_gpu_metric_names(
		std::span<const std::string> names
	) -> void;

	auto ingest_gpu_metrics(
		id pass_id,
		std::span<const double> values,
		std::uint64_t samples
	) -> void;

	auto lookup(
		id id,
		domain domain
	) -> std::optional<row>;

	auto top_n(
		std::size_t n,
		domain domain,
		std::vector<row>& out
	) -> void;

	auto set_alpha(
		double alpha
	) -> void;

	auto alpha() -> double;

	auto set_warmup_frames(
		std::uint64_t frames
	) -> void;

	auto warmup_frames() -> std::uint64_t;

	auto warming_up() -> bool;

	constexpr std::uint64_t default_warmup_frames = 300;

	auto set_enabled(
		bool enabled
	) -> void;

	auto enabled() -> bool;

	auto reset() -> void;

	constexpr std::string_view summary_name = "profile.txt";
	constexpr std::string_view trace_name = "trace.json";
	constexpr std::string_view report_name = "report.gsprof";

	auto run_dir() -> const std::filesystem::path&;

	auto latest_run_dir(
		std::string_view stem
	) -> std::filesystem::path;

	auto dump(
		const std::filesystem::path& path = run_dir() / summary_name
	) -> void;

	auto dump_chrome_trace(
		const std::filesystem::path& path = run_dir() / trace_name
	) -> void;

	constexpr std::uint32_t report_magic = 0x47535250;
	constexpr std::uint32_t report_version = 5;

	struct report_record {
		std::string tag;
		sample_time per_frame;
		sample_time ema;
		sample_time last;
		sample_time peak;
		double calls_per_frame = 0.0;
		sample_time main_per_frame;
		std::uint64_t sample_count = 0;
		std::uint64_t peak_frame = 0;
		std::uint64_t spike_count = 0;
		std::uint32_t dominant_tid = 0;
	};

	struct report_node {
		std::uint32_t tag = 0;
		std::uint32_t trace_id = 0;
		time_t<std::uint64_t> start;
		time_t<std::uint64_t> stop;
		time_t<std::uint64_t> self;
		std::uint32_t children_first = 0;
		std::uint32_t children_count = 0;
		bool open = false;
		bool lexical = false;
		trace::span_kind kind = trace::span_kind::work;
	};

	struct report_frame {
		std::vector<report_node> nodes;
		std::vector<std::uint32_t> children;
		std::vector<std::uint32_t> roots;
		std::uint64_t generation = 0;
		time_t<std::uint64_t> origin;
		sample_time span;
		sample_time elapsed;
		time_t<std::uint64_t> boundary;
	};

	struct report_file {
		std::vector<report_record> cpu;
		std::vector<report_record> gpu;
		std::vector<std::string> tags;
		std::vector<report_frame> recorded;
		sample_time frame_time;
		std::uint64_t frames = 0;
		std::uint32_t main_tid = 0;
	};

	auto set_frame_recording(
		bool enabled
	) -> void;

	auto frame_recording() -> bool;

	auto set_recording_capacity(
		std::size_t frames
	) -> void;

	auto recording_capacity() -> std::size_t;

	auto build_report_file() -> report_file;

	auto dump_report(
		const std::filesystem::path& path = run_dir() / report_name
	) -> void;

	auto load_report(
		const std::filesystem::path& path
	) -> std::expected<report_file, archive_mismatch>;
}

namespace gse::profile {
	auto process_alive(
		std::uint32_t pid
	) -> bool;

	auto process_id_text() -> std::string;

	auto prune_runs_exclusively(
		const std::filesystem::path& dir,
		std::string_view prefix
	) -> void;

	constexpr std::size_t default_recorded_frames = 600;
	constexpr std::size_t max_recorded_nodes = 4000000;
	constexpr std::size_t chrome_trace_frames = 8;
	constexpr std::size_t runs_kept = 5;

	auto stale_run(
		const std::filesystem::directory_entry& entry,
		std::string_view prefix
	) -> bool;

	auto prune_runs(
		const std::filesystem::path& dir,
		std::string_view prefix
	) -> void;

	auto resolve_run_dir() -> std::filesystem::path;

	inline std::atomic recording_frames{ false };
	inline std::atomic<std::size_t> max_recorded_frames{ default_recorded_frames };
	inline std::mutex recorded_mutex;
	inline std::deque<report_frame> recorded_frames;
	inline std::size_t recorded_node_total = 0;
	inline std::vector<std::string> recorded_tags;
	inline std::unordered_map<std::uint64_t, std::uint32_t> recorded_tag_indices;

	auto record_frame(
		const trace::frame_view& view
	) -> void;

	auto worst_recorded_frames(
		std::size_t count
	) -> std::vector<report_frame>;

	auto fill_records(
		domain domain,
		std::vector<report_record>& out
	) -> void;

	struct entry {
		id id;
		sample_time total;
		sample_time ema;
		sample_time last;
		sample_time peak;
		sample_time main_total;
		std::uint64_t peak_frame = 0;
		std::uint64_t spike_count = 0;
		std::uint64_t main_samples = 0;
		std::unordered_map<std::uint32_t, std::uint64_t> samples_by_tid;
	};

	constexpr double spike_ratio = 4.0;

	struct metric_entry {
		std::vector<double> totals;
		std::uint64_t samples = 0;
		std::uint64_t rows = 0;
	};

	struct queue_frame_entry {
		sample_time busy;
		sample_time span;
		std::uint64_t frames = 0;
	};

	struct dag_visit {
		std::uint32_t index = 0;
		int depth = 0;
	};

	constexpr int max_dag_depth = 12;
	constexpr std::size_t dag_bar_width = 80;
	constexpr std::size_t breakdown_row_limit = 20;
	constexpr std::size_t breakdown_tid_limit = 6;

	inline std::shared_mutex state_mutex;
	inline std::array<std::flat_map<id, entry>, 2> entries;
	inline std::vector<std::string> gpu_metric_names;
	inline std::flat_map<id, metric_entry> gpu_metric_entries;
	inline std::array<queue_frame_entry, gpu_queue_names.size()> gpu_queue_frames;
	inline std::atomic ema_alpha{ 0.1 };
	inline std::atomic is_enabled{ true };
	inline std::atomic<std::uint64_t> frame_count{ 0 };
	inline sample_time frame_total;
	inline std::atomic<std::uint64_t> last_generation{ 0 };
	inline std::atomic<std::uint64_t> warmup_target{ default_warmup_frames };
	inline std::atomic<std::uint64_t> warmup_remaining{ default_warmup_frames };

	auto storage_for(
		domain domain
	) -> std::flat_map<id, entry>&;

	auto sample_count_of(
		const entry& e
	) -> std::uint64_t;

	auto dominant_tid_of(
		const entry& e
	) -> std::uint32_t;

	auto to_row(
		const entry& e
	) -> row;

	auto to_report(
		const entry& e,
		std::uint64_t frames
	) -> report_entry;

	auto update_entry(
		std::flat_map<id, entry>& map,
		id id,
		sample_time duration,
		std::uint32_t thread_id,
		std::uint64_t frame_index,
		bool on_main
	) -> void;

	auto snapshot_entries(
		domain domain,
		std::vector<entry>& out
	) -> void;

	auto write_section(
		std::ofstream& out,
		std::string_view title,
		std::span<const report_entry> rows,
		sample_time frame_time
	) -> void;

	auto write_gpu_metrics(
		std::ofstream& out
	) -> void;

	auto write_thread_breakdown(
		std::ofstream& out,
		std::span<const entry> threaded_src
	) -> void;

	auto write_dag(
		std::ofstream& out,
		const report_frame& frame,
		std::span<const std::string> tags,
		std::span<const std::uint32_t> critical,
		std::uint32_t main_tid
	) -> void;

	auto flatten_dag(
		const report_frame& frame,
		std::vector<dag_visit>& out
	) -> void;

	auto escape_json(
		std::string_view s
	) -> std::string;
}
