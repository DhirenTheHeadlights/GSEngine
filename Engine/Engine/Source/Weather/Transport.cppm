export module gse.weather:transport;

import std;

import gse.math;

import :dynamics;

export namespace gse::weather {
	enum class water_kind : std::uint8_t {
		vapour,
		cloud_water,
		cloud_ice,
		cloud_fraction,
	};

	constexpr std::size_t water_kinds = 4;

	using water_shares = std::array<std::vector<double>, water_kinds>;

	struct transport_workspace {
		std::vector<air_load> air;
		std::array<std::vector<air_load>, water_kinds> carried_east;
		std::array<std::vector<air_load>, water_kinds> carried_north;
		std::array<std::vector<air_load>, water_kinds> carried_up;
		std::vector<double> sweeps;
	};

	auto make_water_shares(
		const sphere_grid& grid
	) -> water_shares;

	auto make_transport_workspace(
		const sphere_grid& grid
	) -> transport_workspace;

	auto share_of(
		water_shares& water,
		water_kind kind
	) -> std::vector<double>&;

	auto share_of(
		const water_shares& water,
		water_kind kind
	) -> const std::vector<double>&;

	auto layer_air(
		const sphere_grid& grid,
		pressure_t<double> surface_pressure,
		std::size_t layer,
		std::size_t row
	) -> air_load;

	auto carry_water(
		const global_model& model,
		water_shares& water,
		transport_workspace& work,
		row_schedule schedule
	) -> void;
}

namespace gse::weather {
	constexpr double outflow_per_sweep = 0.5;

	struct cell_flow {
		air_load opening;
		air_load east;
		air_load west;
		air_load north;
		air_load south;
		air_load above;
		air_load below;
		air_load closing;
	};

	auto cell_flow_of(
		const global_model& model,
		std::size_t layer,
		std::size_t row,
		std::size_t column
	) -> cell_flow;

	auto net_outflow(
		const cell_flow& flow
	) -> air_load;

	auto outflow(
		const cell_flow& flow
	) -> air_load;

	auto report_emptied_cell(
		const cell_flow& flow,
		std::size_t layer,
		std::size_t row,
		std::size_t column
	) -> void;

	auto limited_slope(
		double behind,
		double here,
		double ahead
	) -> double;

	auto sweeps_for(
		air_load outflow,
		air_load air
	) -> double;

	auto face_share(
		double donor_share,
		double donor_slope,
		air_load flux,
		air_load donor_air,
		bool forward
	) -> double;

	auto fill_air(
		const global_model& model,
		transport_workspace& work,
		std::size_t row
	) -> void;

	auto row_sweeps(
		const global_model& model,
		std::size_t row
	) -> double;

	auto carry_across_faces(
		const global_model& model,
		const water_shares& water,
		transport_workspace& work,
		std::size_t row,
		double sweeps
	) -> void;

	auto receive_through_faces(
		const global_model& model,
		water_shares& water,
		transport_workspace& work,
		std::size_t row,
		double sweeps
	) -> void;
}
