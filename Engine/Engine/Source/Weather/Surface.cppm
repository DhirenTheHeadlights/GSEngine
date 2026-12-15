export module gse.weather:surface;

import std;

import gse.math;

import :column;
import :star_system;
import :thermodynamics;

export namespace gse::weather {
	constexpr std::size_t ground_layers = soil_layers + 1;

	enum class skin_surface : std::uint8_t {
		soil,
		frozen,
		open_water,
	};

	enum class pack_phase : std::uint8_t {
		cold,
		ripe,
	};

	enum class tile_kind : std::uint8_t {
		bare,
		snow,
	};

	constexpr std::size_t tile_kinds = std::meta::enumerators_of(^^tile_kind).size();

	struct conduction_solution {
		std::inplace_vector<temperature_difference_t<double>, ground_layers> intercept;
		std::inplace_vector<double, ground_layers> slope;
		boundary_relation<temperature_difference_t<double>, areal_heat_capacity> top;
		temperature_t<double> reference;
	};

	struct pack_outlook {
		energy_per_area unforced;
		double forced_share = 0.0;
	};

	struct ground_response {
		temperature_t<double> anchor;
		heat_transfer conductance;
		std::optional<pack_outlook> outlook;
	};

	enum class water_source : std::uint8_t {
		store,
		canopy,
		soil,
	};

	constexpr std::size_t water_sources = std::meta::enumerators_of(^^water_source).size();

	struct water_part {
		water_source source = water_source::store;
		double cover = 0.0;
		double ease = 1.0;
		surface_resistance least;
		std::optional<mass_per_area> held;
	};

	using surface_wetness = std::inplace_vector<water_part, water_sources>;

	struct water_supply {
		double share = 0.0;
		std::optional<mass_per_area> held;
	};

	using water_supplies = std::inplace_vector<water_supply, water_sources>;

	struct surface_tile {
		tile_kind kind = tile_kind::bare;
		double cover = 0.0;
		double albedo = 0.0;
		skin_surface surface = skin_surface::soil;
		temperature_t<double> skin;
		surface_wetness wetness;
		specific_energy drawn_enthalpy;
	};

	using surface_tiles = std::inplace_vector<surface_tile, tile_kinds>;

	struct tile_exchange {
		mass_flux heat;
		mass_flux vapour;
	};

	struct coupled_tile {
		surface_tile tile;
		tile_exchange exchange;
	};

	struct surface_light {
		irradiance_t<double> sunlight;
		irradiance_t<double> longwave;
	};

	struct skin_forcing {
		surface_light light;
		specific_energy air_energy;
		double air_vapour = 0.0;
		mass_per_area air_capacity;
		density_t<double> density;
		pressure_t<double> surface_pressure;
		atmosphere_description air;
		time_t<double> step;
	};

	struct skin_inputs {
		irradiance_t<double> absorbed;
		temperature_t<double> skin;
		heat_transfer emission_slope;
		mass_flux heat_exchange;
		mass_flux vapour_exchange;
		water_supplies supplies;
		skin_surface surface = skin_surface::soil;
		specific_energy latent_heat;
		specific_energy air_energy;
		double air_vapour = 0.0;
		mass_per_area air_capacity;
		ground_response ground;
		pressure_t<double> surface_pressure;
		atmosphere_description air;
		time_t<double> step;
	};

	struct skin_balance {
		temperature_t<double> skin;
		irradiance_t<double> emitted;
		irradiance_t<double> sensible;
		irradiance_t<double> latent;
		irradiance_t<double> ground;
		mass_flux evaporation;
		mass_flux potential;
		std::inplace_vector<mass_flux, water_sources> drawn;
	};

	struct deposition {
		surface_deposit deposited;
		mass_per_area drawn;
		mass_per_area frozen;
	};

	struct surface_balance {
		std::inplace_vector<skin_balance, tile_kinds> tiles;
		skin_balance cell;
		deposition settled;
		mass_per_area shed;
		evaporated_from drawn;
	};

	auto albedo_of(
		const surface_tiles& tiles
	) -> double;

	auto sea_roughness_of(
		velocity_t<double> friction,
		density_t<double> density,
		acceleration_t<double> gravity,
		const model_constants& constants
	) -> surface_roughness;

	auto surface_wetness_of(
		const ground_state& ground,
		tile_kind kind,
		const model_constants& constants
	) -> surface_wetness;

	auto share_of(
		const water_supplies& supplies
	) -> double;

	auto supplies_of(
		const surface_wetness& wetness,
		mass_flux vapour_exchange,
		density_t<double> density,
		irradiance_t<double> sunlight,
		const vegetation_constants& vegetation
	) -> water_supplies;

	auto soil_wetness_of(
		const soil_ground& soil,
		const model_constants& constants
	) -> double;

	auto root_shares(
		std::span<const length_t<double>> thickness,
		const vegetation_constants& vegetation,
		std::span<double> shares
	) -> void;

	auto soil_water_of(
		const soil_ground& soil
	) -> mass_per_area;

	auto interception_capacity(
		const model_constants& constants
	) -> mass_per_area;

	auto settle_water(
		soil_ground& soil,
		mass_per_area arriving,
		const model_constants& constants,
		time_t<double> step
	) -> mass_per_area;

	auto bare_surface_of(
		const ground_state& ground
	) -> skin_surface;

	auto snow_of(
		const ground_state& ground
	) -> std::optional<snowpack>;

	auto snow_cover_of(
		const ground_state& ground,
		const snow_constants& constants
	) -> double;

	auto tiles_of(
		const column_base& base,
		const model_constants& constants
	) -> surface_tiles;

	auto radiating_skin(
		const surface_tiles& tiles
	) -> temperature_t<double>;

	auto radiating_skin(
		const column_base& base,
		const model_constants& constants
	) -> temperature_t<double>;

	auto set_skins(
		column_base& base,
		temperature_t<double> skin
	) -> void;

	auto surface_water_of(
		const ground_state& ground
	) -> surface_water;

	auto sea_ice_of(
		const ground_state& ground
	) -> mass_per_area;

	auto surface_temperature_of(
		const column_base& base
	) -> temperature_t<double>;

	auto frozen_of(
		const snowpack& pack
	) -> mass_per_area;

	auto temperature_of(
		const snowpack& pack,
		const snow_constants& constants
	) -> temperature_t<double>;

	auto pack_capacity(
		const snowpack& pack,
		const snow_constants& constants
	) -> areal_heat_capacity;

	auto depth_of(
		const snowpack& pack
	) -> length_t<double>;

	auto phase_of(
		const snowpack& pack
	) -> pack_phase;

	auto marginal_enthalpy(
		const snowpack& pack,
		const snow_constants& constants
	) -> specific_energy;

	auto concentrated(
		const snowpack& pack,
		double cover
	) -> snowpack;

	auto respond(
		const ground_state& ground,
		tile_kind kind,
		const model_constants& constants,
		time_t<double> step
	) -> ground_response;

	auto balance_surface(
		column_base& base,
		std::span<const coupled_tile> coupled,
		const skin_forcing& forcing,
		const model_constants& constants
	) -> surface_balance;

	auto heat_ground(
		ground_state& ground,
		irradiance_t<double> flux,
		const model_constants& constants,
		time_t<double> step
	) -> mass_per_area;

	auto settle_deposit(
		soil_ground& soil,
		const evaporated_from& drawn,
		temperature_t<double> skin,
		const model_constants& constants
	) -> deposition;

	auto receive_precipitation(
		ground_state& ground,
		const ground_precipitation& fallen,
		const model_constants& constants,
		time_t<double> step
	) -> mass_per_area;

	auto ground_heat(
		const ground_state& ground,
		const model_constants& constants
	) -> energy_per_area;

	auto ground_water(
		const ground_state& ground
	) -> mass_per_area;

	auto set_ground_temperature(
		ground_state& ground,
		temperature_t<double> temperature
	) -> void;

	auto holds_finite_values(
		const ground_state& ground
	) -> bool;

	auto balance_skin(
		const skin_inputs& inputs
	) -> skin_balance;
}

namespace gse::weather {
	using thermal_resistance = quotient_t<double, heat_transfer>;

	struct conduction_stack {
		std::inplace_vector<areal_heat_capacity, ground_layers> capacity;
		std::inplace_vector<areal_heat_capacity, ground_layers> exchanged;
		std::inplace_vector<temperature_t<double>, ground_layers> temperature;
	};

	struct pack_contact {
		heat_transfer coupling;
		areal_heat_capacity contact;
	};

	struct skin_curve {
		temperature_t<double> start;
		bool over_ice = false;
	};

	struct water_draw {
		water_supply supply;
		bool emptied = false;
	};

	struct tile_heating {
		double cover = 0.0;
		ground_response response;
		irradiance_t<double> flux;
	};

	auto bare_albedo_of(
		const ground_state& ground,
		const model_constants& constants
	) -> double;

	auto bare_drawn_enthalpy(
		const ground_state& ground
	) -> specific_energy;

	auto lying_pack(
		ground_state& ground
	) -> snowpack&;

	auto skin_curve_of(
		skin_surface surface,
		temperature_t<double> skin,
		pressure_t<double> surface_pressure
	) -> skin_curve;

	auto saturation_of(
		const skin_curve& curve,
		temperature_t<double> skin,
		pressure_t<double> surface_pressure,
		double vapour_share
	) -> double;

	auto saturation_slope_of(
		const skin_curve& curve,
		pressure_t<double> surface_pressure,
		double vapour_share
	) -> humidity_per_kelvin;

	auto soil_thickness(
		const soil_constants& constants
	) -> std::array<length_t<double>, soil_layers>;

	auto soil_stack(
		const soil_ground& soil,
		const soil_constants& constants,
		time_t<double> step
	) -> conduction_stack;

	auto conduct(
		const conduction_stack& stack,
		temperature_t<double> reference,
		areal_heat_capacity boundary_sink
	) -> conduction_solution;

	auto conducted(
		const conduction_solution& solution,
		temperature_difference_t<double> top
	) -> std::inplace_vector<temperature_difference_t<double>, ground_layers>;

	auto snow_cover(
		const snowpack& pack,
		const snow_constants& constants
	) -> double;

	auto snow_conductivity(
		const snowpack& pack,
		const snow_constants& constants
	) -> thermal_conductivity_t<double>;

	auto gained(
		const pack_outlook& outlook,
		irradiance_t<double> flux,
		time_t<double> step
	) -> energy_per_area;

	auto respond_bare(
		const soil_ground& soil,
		const model_constants& constants,
		time_t<double> step
	) -> ground_response;

	auto respond_bare(
		const open_water_ground& water,
		const model_constants& constants,
		time_t<double> step
	) -> ground_response;

	auto contact_of(
		const snowpack& pack,
		thermal_resistance below,
		const model_constants& constants,
		time_t<double> step
	) -> pack_contact;

	auto respond_covered(
		const soil_ground& soil,
		const snowpack& pack,
		pack_phase phase,
		const model_constants& constants,
		time_t<double> step
	) -> ground_response;

	auto respond_covered(
		const open_water_ground& water,
		const snowpack& pack,
		pack_phase phase,
		const model_constants& constants,
		time_t<double> step
	) -> ground_response;

	auto respond_covered(
		const ground_state& ground,
		const snowpack& pack,
		pack_phase phase,
		const model_constants& constants,
		time_t<double> step
	) -> ground_response;

	auto recast(
		const ground_state& ground,
		const ground_response& response,
		irradiance_t<double> flux,
		const model_constants& constants,
		time_t<double> step
	) -> std::optional<ground_response>;

	auto heat_tiles(
		ground_state& ground,
		std::span<const tile_heating> heated,
		const model_constants& constants,
		time_t<double> step
	) -> mass_per_area;

	auto warm_soil(
		soil_ground& soil,
		energy_per_area heat,
		const model_constants& constants,
		time_t<double> step
	) -> void;

	auto exchange_with_sea(
		open_water_ground& water,
		energy_per_area heat,
		const model_constants& constants
	) -> mass_per_area;

	auto drawn_from(
		const surface_tile& tile,
		const skin_balance& balance,
		time_t<double> step
	) -> evaporated_from;

	auto draw_from_land(
		soil_ground& soil,
		const evaporated_from& drawn,
		temperature_t<double> skin,
		const model_constants& constants
	) -> deposition;

	auto settle_store(
		soil_ground& soil,
		temperature_t<double> skin,
		const model_constants& constants
	) -> mass_per_area;

	auto spill_surface(
		soil_ground& soil,
		const model_constants& constants
	) -> mass_per_area;

	auto liquid_share(
		temperature_t<double> temperature,
		const soil_constants& constants
	) -> double;

	auto moisture_of(
		mass_per_area water,
		length_t<double> thickness
	) -> double;

	auto ease_of(
		double moisture,
		const soil_constants& constants
	) -> double;

	auto light_ease(
		irradiance_t<double> sunlight,
		const vegetation_constants& vegetation
	) -> double;

	auto available_water(
		const soil_ground& soil,
		const soil_constants& constants
	) -> std::array<mass_per_area, soil_layers>;

	auto model_root_shares(
		const model_constants& constants
	) -> std::array<double, soil_layers>;

	auto root_zone_ease(
		const std::array<mass_per_area, soil_layers>& available,
		const std::array<double, soil_layers>& roots,
		const soil_constants& constants
	) -> double;

	auto deepest_root(
		const std::array<mass_per_area, soil_layers>& available,
		const std::array<double, soil_layers>& roots
	) -> double;

	auto root_supply(
		const std::array<mass_per_area, soil_layers>& available,
		const std::array<double, soil_layers>& roots,
		double deepest
	) -> mass_per_area;

	auto draw_roots(
		soil_ground& soil,
		mass_per_area transpired,
		const model_constants& constants
	) -> void;

	auto conductivity_of(
		double moisture,
		const soil_constants& constants
	) -> velocity_t<double>;

	auto diffusivity_of(
		double moisture,
		const soil_constants& constants
	) -> quotient_t<area_t<double>, time_t<double>>;

	auto frozen_share(
		temperature_t<double> temperature,
		const soil_constants& constants
	) -> double;

	auto most_infiltration(
		const soil_ground& soil,
		const soil_constants& constants
	) -> mass_flux;

	auto accumulate(
		snowpack& pack,
		mass_per_area fresh,
		mass_per_area liquid,
		const snow_constants& constants
	) -> mass_per_area;

	auto melts_out(
		const snowpack& pack,
		const snow_constants& constants
	) -> bool;

	auto drain_snow(
		snowpack& pack,
		const snow_constants& constants
	) -> mass_per_area;

	auto age_snow(
		snowpack& pack,
		mass_per_area fresh,
		const snow_constants& constants,
		time_t<double> step
	) -> void;

	auto top_soil_capacity(
		const soil_constants& constants
	) -> areal_heat_capacity;

	auto deposited_as(
		mass_per_area condensed,
		temperature_t<double> skin
	) -> surface_deposit;

	auto add_to(
		deposition& into,
		const deposition& settled
	) -> void;

	auto change_surface_phase(
		soil_ground& soil,
		temperature_t<double> skin,
		const model_constants& constants
	) -> mass_per_area;

	auto release_water(
		ground_state& ground,
		const surface_tile& tile,
		mass_per_area drawn,
		const model_constants& constants,
		surface_balance& out
	) -> void;

	auto receive_precipitation(
		soil_ground& soil,
		const ground_precipitation& fallen,
		const model_constants& constants,
		time_t<double> step
	) -> mass_per_area;

	auto receive_precipitation(
		open_water_ground& water,
		const ground_precipitation& fallen,
		const model_constants& constants,
		time_t<double> step
	) -> mass_per_area;

	auto ground_heat(
		const soil_ground& soil,
		const model_constants& constants
	) -> energy_per_area;

	auto ground_heat(
		const open_water_ground& water,
		const model_constants& constants
	) -> energy_per_area;

	auto holds_finite_values(
		const snowpack& pack
	) -> bool;

	auto balance_skin_at(
		const skin_inputs& inputs,
		double wetness,
		mass_flux supplied
	) -> skin_balance;
}
