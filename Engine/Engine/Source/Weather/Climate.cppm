export module gse.weather:climate;

import gse.assets;
import gse.concurrency;
import gse.containers;
import gse.core;
import gse.math;
import std;

import :calendar;
import :column;
import :dynamics;
import :global_physics;
import :planet;
import :star_system;
import :trace;
import :transport;

export namespace gse::weather {
	constexpr std::uint32_t climate_model_version = 36;

	struct stored_water {
		std::vector<double> vapour;
		std::vector<double> cloud_water;
		std::vector<double> cloud_ice;
		std::vector<double> cloud_fraction;
	};

	struct climate_state {
		instant at;
		global_state air;
		stored_water water;
		std::vector<column_base> ground;
	};

	auto serialize(
		binary_writer& archive,
		climate_state& state
	) -> void;

	auto serialize(
		binary_reader& archive,
		climate_state& state
	) -> void;

	class climate : public identifiable {
	public:
		struct [[
			= asset_format::baked_ext<".gclimate">{},
			= asset_format::baked_dir<"Climates">{},
			= asset_format::magic<0x47434C4D>{},
			= asset_format::version<1>{}
		]]
		baked {
			std::uint64_t description = 0;
			std::uint64_t model = 0;
			climate_state state;
		};

		explicit climate(
			const std::filesystem::path& filepath
		);

		auto load(
			asset::load_ctx& ctx
		) -> async::task<asset_result>;

		auto stored() const -> const baked&;

	private:
		std::filesystem::path m_path;
		baked m_baked;
	};

	struct spin_up_constants {
		irradiance_t<double> settled = watts_per_square_meter(2.0);
		std::size_t settled_years = 2;
		std::size_t years = 8;
	};

	struct year_balance {
		irradiance_t<double> top;
		irradiance_t<double> ground;
	};

	struct until_settled {};

	struct for_years {
		std::size_t years = 0;
		bool heating = false;
	};

	using climate_run = std::variant<until_settled, for_years>;

	enum class spin_up_verdict : std::uint8_t {
		going,
		settled,
		out_of_years,
		ran_its_years,
	};

	auto settled_by(
		std::span<const year_balance> years,
		const spin_up_constants& constants
	) -> bool;

	auto verdict_of(
		std::span<const year_balance> years,
		const climate_run& run,
		const spin_up_constants& constants
	) -> spin_up_verdict;

	auto run_folder(
		const climate_run& run
	) -> std::string_view;

	auto description_fingerprint(
		const planetary_system& system
	) -> std::uint64_t;

	auto model_fingerprint_of(
		const model_constants& column,
		const dynamics_constants& dynamics,
		const spin_up_constants& spin,
		std::uint32_t version
	) -> std::uint64_t;

	auto model_fingerprint() -> std::uint64_t;

	auto climate_is_current(
		const climate::baked& stored,
		const planetary_system& system
	) -> bool;

	auto climate_path_of(
		const std::filesystem::path& planet_path
	) -> std::filesystem::path;

	auto climate_id_of(
		const planet& description
	) -> id;

	auto continued_at(
		instant settled_at,
		const planetary_system& system,
		time_t<double> start
	) -> instant;

	auto water_shares_of(
		const stored_water& water
	) -> water_shares;

	auto stored_water_of(
		const water_shares& water
	) -> stored_water;

	auto run_climate(
		const planetary_system& system,
		const climate_run& run,
		row_schedule schedule,
		const std::filesystem::path& trace_stem
	) -> std::expected<std::optional<climate::baked>, std::string>;
}

namespace gse::weather {
	struct coldest_air {
		temperature_t<double> temperature;
		angle_t<double> latitude;
		std::size_t layer = 0;
		instant at;
	};

	struct year_tally {
		time_t<double> span;
		energy_per_area top;
		energy_per_area ground;
		product_t<temperature_difference_t<double>, time_t<double>> skin_warmth;
		std::optional<coldest_air> coldest;
	};

	struct spin_up {
		std::vector<year_balance> years;
		year_tally tally;
	};

	auto add_to_year(
		year_tally& tally,
		const budget_row& budget
	) -> void;

	auto note_coldest_air(
		year_tally& tally,
		const global_model& model,
		instant at
	) -> void;

	auto balance_of(
		const year_tally& tally
	) -> year_balance;

	auto balanced(
		const year_balance& year,
		const spin_up_constants& constants
	) -> bool;

	auto land_ice_cells_of(
		const global_model& model
	) -> std::vector<std::size_t>;
}
