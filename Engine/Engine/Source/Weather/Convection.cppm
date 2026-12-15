export module gse.weather:convection;

import std;

import gse.math;

import :column;
import :thermodynamics;

export namespace gse::weather {
	auto convect(
		column& c,
		const column_world& world,
		const model_constants& constants,
		time_t<double> step
	) -> void;
}

namespace gse::weather {
	struct conserved_air {
		specific_energy energy;
		double water = 0.0;
	};

	struct parcel_neighbour {
		plume_air air;
		pressure_t<double> pressure;
	};

	auto conserved_of(
		const plume_air& air
	) -> conserved_air;

	auto mixture(
		const conserved_air& first,
		double first_weight,
		const conserved_air& second,
		double second_weight
	) -> conserved_air;

	auto environment_at(
		const column& c,
		const column_world& world,
		std::size_t layer
	) -> plume_air;

	auto warm_start(
		const parcel_neighbour& near,
		const conserved_air& held,
		temperature_t<double> dry,
		pressure_t<double> pressure,
		const column_world& world
	) -> std::optional<temperature_t<double>>;

	auto step_within(
		temperature_t<double> from,
		temperature_t<double> stepped,
		const tabulated_range& table
	) -> temperature_t<double>;

	auto settle_parcel(
		const conserved_air& held,
		length_t<double> height,
		pressure_t<double> pressure,
		const column_world& world,
		const phase_range& phases,
		const std::optional<parcel_neighbour>& near
	) -> plume_air;

	auto settle_at_edge(
		const conserved_air& held,
		const column& c,
		const column_world& world,
		const model_constants& constants,
		std::size_t edge,
		const std::optional<parcel_neighbour>& near
	) -> plume_air;

	auto neighbour_at_edge(
		const plume_air& air,
		const column& c,
		std::size_t edge
	) -> parcel_neighbour;

	auto buoyancy_at_edge(
		const plume_air& parcel,
		const column& c,
		const column_world& world,
		std::size_t edge
	) -> double;

	auto entrainment_rate(
		const column& c,
		const column_world& world,
		const model_constants& constants,
		std::size_t layer,
		double base_saturation,
		convection_kind kind
	) -> inverse_length;

	auto saturation_at_layer(
		const column& c,
		const column_world& world,
		const model_constants& constants,
		std::size_t layer
	) -> double;

	auto find_cloud(
		const column& c,
		const column_world& world,
		const model_constants& constants
	) -> std::expected<cloud_extent, cloud_absence>;

	auto probe_reach(
	) -> pressure_t<double>;

	auto mixed_layer_top(
		const column& c,
		const column_world& world
	) -> length_t<double>;

	auto probe_ascent(
		const column& c,
		const column_world& world,
		const model_constants& constants
	) -> ascent_probe;

	auto stop_of(
		const plume_air& parcel,
		const conserved_air& at_base,
		const column& c,
		const column_world& world,
		const model_constants& constants,
		std::size_t edge
	) -> ascent_stop;

	auto rise_energy(
		specific_energy below,
		double buoyancy_below,
		double buoyancy_above,
		double mixing,
		length_t<double> depth,
		const column_world& world,
		const convection_constants& rules
	) -> specific_energy;

	auto converted_share(
		const plume_air& parcel,
		specific_energy kinetic,
		length_t<double> depth,
		bool over_water,
		const convection_constants& rules
	) -> double;

	auto subcloud_mass(
		const column& c,
		std::size_t base
	) -> mass_per_area;

	auto lift_updraft(
		column& c,
		const column_world& world,
		const model_constants& constants,
		const cloud_extent& cloud
	) -> updraft_end;

	auto find_free_sinking(
		const column& c,
		const column_world& world,
		const model_constants& constants,
		const cloud_extent& cloud,
		std::size_t top
	) -> std::optional<std::size_t>;

	auto sink_downdraft(
		column& c,
		const column_world& world,
		const model_constants& constants,
		const cloud_extent& cloud,
		std::size_t free_sinking
	) -> void;

	auto keep_downdraft_within_updraft(
		convection_workspace& convection
	) -> void;

	auto convective_heating_per_flux(
		const column& c,
		const column_world& world,
		std::size_t layer
	) -> quotient_t<temperature_difference_t<double>, mass_per_area>;

	auto close_deep(
		const column& c,
		const column_world& world,
		const model_constants& constants,
		const cloud_extent& cloud,
		const updraft_end& updraft,
		time_t<double> step
	) -> deep_closure;

	auto boundary_layer_time(
		const column& c,
		const model_constants& constants,
		const cloud_extent& cloud,
		const updraft_end& updraft
	) -> time_t<double>;

	auto close_shallow(
		const column& c,
		const column_world& world,
		const cloud_extent& cloud
	) -> shallow_closure;

	auto base_flux_of(
		const deep_closure& closure,
		const convection_constants& constants
	) -> mass_flux;

	auto base_flux_of(
		const shallow_closure& closure,
		time_t<double> step
	) -> mass_flux;

	auto steadiest_base_flux(
		const column& c,
		time_t<double> step
	) -> mass_flux;

	auto redistribute(
		column& c,
		const column_world& world,
		mass_flux base,
		time_t<double> step
	) -> void;

	auto cloudy_share(
		const plume_air& air
	) -> double;

	auto clear_plume(
		plume& draft
	) -> void;
}
