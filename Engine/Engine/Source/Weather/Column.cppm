export module gse.weather:column;

import gse.math;
import std;

import :star_system;
import :thermodynamics;

export namespace gse::weather {
	using mass_per_area = quotient_t<mass_t<double>, area_t<double>>;
	using mass_flux = quotient_t<mass_per_area, time_t<double>>;
	using mass_absorption = quotient_t<area_t<double>, mass_t<double>>;
	using heat_transfer = quotient_t<irradiance_t<double>, temperature_difference_t<double>>;
	using areal_heat_capacity = product_t<volumetric_heat_capacity_t<double>, length_t<double>>;
	using energy_per_area = product_t<irradiance_t<double>, time_t<double>>;
	using wind_vector = vec2<velocity_t<double>>;
	using inverse_length = quotient_t<double, length_t<double>>;
	using sized_absorption = product_t<mass_absorption, length_t<double>>;
	using freezing_depth = product_t<temperature_difference_t<double>, length_t<double>>;
	using volume_rate = quotient_t<volume_t<double>, time_t<double>>;
	using per_temperature = quotient_t<double, temperature_difference_t<double>>;
	using surface_resistance = quotient_t<time_t<double>, length_t<double>>;
	using per_irradiance = quotient_t<double, irradiance_t<double>>;

	constexpr std::size_t soil_layers = 5;
	constexpr std::size_t cloud_regions = 2;
	constexpr std::size_t clear_region = 0;
	constexpr std::size_t cloudy_region = 1;

	using region_shares = std::array<double, cloud_regions>;
	using region_overlap = std::array<region_shares, cloud_regions>;

	enum class heating_stage : std::uint8_t {
		sunlight,
		longwave,
		mixing,
		convection,
		clouds,
		fall,
	};

	constexpr std::size_t heating_stages = 6;

	enum class cloud_process : std::uint8_t {
		condensed,
		formed,
		warmed,
		eroded,
		clipped,
		adjusted,
		tidied,
		rained,
		snowed,
		landed,
		settled,
	};

	constexpr std::size_t cloud_processes = std::meta::enumerators_of(^^cloud_process).size();

	struct cloud_change {
		double condensate = 0.0;
		double fraction = 0.0;
	};

	using cloud_split = std::array<cloud_change, cloud_processes>;

	struct layer_snapshot {
		temperature_t<double> temperature;
		double vapour = 0.0;
		double cloud_water = 0.0;
		double cloud_ice = 0.0;
		double cloud_fraction = 0.0;
	};

	struct layer_change {
		temperature_difference_t<double> temperature;
		double vapour = 0.0;
		double cloud_water = 0.0;
		double cloud_ice = 0.0;
		double cloud_fraction = 0.0;
	};

	using stage_changes = std::array<std::vector<layer_change>, heating_stages>;

	struct shortwave_vapour_fit {
		double near = 0.01887;
		double near_offset = 0.009522;
		double far = 1.603;
		double far_offset = 0.5194;
	};

	struct ozone_shortwave_fit {
		double visible = 0.02118;
		inverse_length visible_linear = per_centimeter(0.042);
		quotient_t<double, area_t<double>> visible_quadratic = 0.000323 / (centimeters(1.0) * centimeters(1.0));
		double ultraviolet = 1.082;
		inverse_length ultraviolet_saturation = per_centimeter(138.6);
		double ultraviolet_power = 0.805;
		double ultraviolet_tail = 0.0658;
		inverse_length ultraviolet_tail_saturation = per_centimeter(103.6);
		double magnification = 35.0;
		double magnification_slant = 1224.0;
		double reflected_magnification = 1.9;
		length_t<double> peak_height = kilometers(20.0);
		length_t<double> peak_width = kilometers(5.0);
	};

	struct aerosol_optics {
		double single_scattering_albedo = 0.93;
		double asymmetry = 0.70;
		length_t<double> scale_height = kilometers(1.5);
	};

	struct longwave_constants {
		inverse_length lowest = per_centimeter(10.0);
		inverse_length highest = per_centimeter(2500.0);
		std::size_t bins = 60;
		double diffusivity = 1.5;
		pressure_t<double> reference_pressure = hectopascals(500.0);
		temperature_t<double> reference_temperature = kelvins(260.0);
		mass_absorption rotation = square_meters(37.0) / kilograms(1.0);
		inverse_length rotation_flat_end = per_centimeter(200.0);
		inverse_length rotation_decay = per_centimeter(56.0);
		inverse_length rotation_end = per_centimeter(1000.0);
		mass_absorption vibration_rotation = square_meters(5.0) / kilograms(1.0);
		inverse_length vibration_rotation_rise = per_centimeter(37.0);
		inverse_length vibration_rotation_peak = per_centimeter(1450.0);
		inverse_length vibration_rotation_flat_end = per_centimeter(1700.0);
		inverse_length vibration_rotation_fall = per_centimeter(52.0);
		mass_absorption continuum = square_meters(0.004) / kilograms(1.0);
		mass_absorption far_continuum = square_meters(0.0002) / kilograms(1.0);
		inverse_length continuum_split = per_centimeter(1700.0);
		per_temperature continuum_cooling = 0.02 / kelvins(1.0);
		mass_absorption carbon_dioxide = square_meters(110.0) / kilograms(1.0);
		inverse_length carbon_dioxide_centre = per_centimeter(667.0);
		inverse_length carbon_dioxide_width = per_centimeter(12.0);
		inverse_length carbon_dioxide_lowest = per_centimeter(500.0);
		inverse_length carbon_dioxide_highest = per_centimeter(850.0);
		double carbon_dioxide_share = 380.9e-6 * 44.0 / 29.0;
		mass_absorption carbon_dioxide_wing = square_meters(0.129) / kilograms(1.0);
		inverse_length carbon_dioxide_wing_width = per_centimeter(52.8);
		mass_absorption foreign_continuum = square_meters(0.00369) / kilograms(1.0);
		inverse_length foreign_continuum_lowest = per_centimeter(800.0);
		inverse_length foreign_continuum_highest = per_centimeter(1250.0);
		mass_absorption ozone = square_meters(0.160) / kilograms(1.0);
		inverse_length ozone_lowest = per_centimeter(990.0);
		inverse_length ozone_highest = per_centimeter(1070.0);
		pressure_t<double> ozone_ceiling = hectopascals(200.0);
		mass_absorption methane = square_meters(633.0) / kilograms(1.0);
		inverse_length methane_lowest = per_centimeter(1250.0);
		inverse_length methane_highest = per_centimeter(1350.0);
		temperature_difference_t<double> table_spacing = kelvins(1.0);

		auto operator==(
			const longwave_constants&
		) const -> bool = default;
	};

	struct ice_radius_table {
		temperature_t<double> coldest = kelvins(180.0);
		temperature_difference_t<double> spacing = kelvins(1.0);
		std::array<length_t<double>, 95> radii{
			micrometers(5.92779), micrometers(6.26422), micrometers(6.61973), micrometers(6.99539), micrometers(7.39234),
			micrometers(7.81177), micrometers(8.25496), micrometers(8.72323), micrometers(9.21800), micrometers(9.74075), micrometers(10.2930),
			micrometers(10.8765), micrometers(11.4929), micrometers(12.1440), micrometers(12.8317), micrometers(13.5581), micrometers(14.2319),
			micrometers(15.0351), micrometers(15.8799), micrometers(16.7674), micrometers(17.6986), micrometers(18.6744), micrometers(19.6955),
			micrometers(20.7623), micrometers(21.8757), micrometers(23.0364), micrometers(24.2452), micrometers(25.5034), micrometers(26.8125),
			micrometers(27.7895), micrometers(28.6450), micrometers(29.4167), micrometers(30.1088), micrometers(30.7306), micrometers(31.2943),
			micrometers(31.8151), micrometers(32.3077), micrometers(32.7870), micrometers(33.2657), micrometers(33.7540), micrometers(34.2601),
			micrometers(34.7892), micrometers(35.3442), micrometers(35.9255), micrometers(36.5316), micrometers(37.1602), micrometers(37.8078),
			micrometers(38.4720), micrometers(39.1508), micrometers(39.8442), micrometers(40.5552), micrometers(41.2912), micrometers(42.0635),
			micrometers(42.8876), micrometers(43.7863), micrometers(44.7853), micrometers(45.9170), micrometers(47.2165), micrometers(48.7221),
			micrometers(50.4710), micrometers(52.4980), micrometers(54.8315), micrometers(57.4898), micrometers(60.4785), micrometers(63.7898),
			micrometers(65.5604), micrometers(71.2885), micrometers(75.4113), micrometers(79.7368), micrometers(84.2351), micrometers(88.8833),
			micrometers(93.6658), micrometers(98.5739), micrometers(103.603), micrometers(108.752), micrometers(114.025), micrometers(119.424),
			micrometers(124.954), micrometers(130.630), micrometers(136.457), micrometers(142.446), micrometers(148.608), micrometers(154.956),
			micrometers(161.503), micrometers(168.262), micrometers(175.248), micrometers(182.473), micrometers(189.952), micrometers(197.699),
			micrometers(205.728), micrometers(214.055), micrometers(222.694), micrometers(231.661), micrometers(240.971), micrometers(250.639),
		};
	};

	struct radiation_constants {
		mass_per_area reference_column = pascals(101'325.0) / meters_per_second_squared(9.80);
		double shortwave_dry_depth = 0.0596;
		shortwave_vapour_fit shortwave_vapour;
		ozone_shortwave_fit ozone_shortwave;
		aerosol_optics aerosol;
		longwave_constants longwave;
		double rayleigh_backscatter = 0.039;
		length_t<double> cloud_drop_radius = meters(1.0e-5);
		double cloud_backscatter = 0.075;
		double cloud_shortwave_absorption = 0.005;
		mass_absorption cloud_longwave_absorption = square_meters(144.0) / kilograms(1.0);
		ice_radius_table ice_radius;
		mass_absorption ice_extinction_base = square_meters(3.448) / kilograms(1.0);
		sized_absorption ice_extinction_size = square_meters(2.431e-3) * meters(1.0) / kilograms(1.0);
		double ice_asymmetry_base = 0.7661;
		inverse_length ice_asymmetry_slope = per_meter(585.1);
		mass_absorption ice_longwave_base = square_meters(5.0) / kilograms(1.0);
		sized_absorption ice_longwave_size = square_meters(1.0e-3) * meters(1.0) / kilograms(1.0);
		double longwave_diffusivity = 1.66;
		time_t<double> interval = hours(3.0);
	};

	struct stable_profile_fit {
		double a = 1.0;
		double b = 2.0 / 3.0;
		double c = 5.0;
		double d = 0.35;
	};

	struct mixing_constants {
		double von_karman = 0.4;
		length_t<double> asymptotic_length = meters(100.0);
		double neutral_heat_ratio = 0.74;
		double stable_damping = 4.7;
		double unstable_gain = 9.4;
		double unstable_heat_shape = 5.3;
		double unstable_momentum_shape = 7.4;
		velocity_t<double> calm_wind = meters_per_second(1.0);
		length_t<double> gust_height = meters(1000.0);
		double unstable_profile_gain = 16.0;
		stable_profile_fit stable_profile;
		double most_stable = 5.0;
		dynamic_viscosity_t<double> air_viscosity = pascal_seconds(1.8e-5);
		double starting_friction_share = 0.035;
		std::size_t surface_passes = 4;
		std::size_t stability_passes = 6;
		double settled_stability = 1.0e-9;
		double settled_surface = 1.0e-6;
		velocity_t<double> least_shear = meters_per_second(0.1);
		length_t<double> screen_height = meters(2.0);
	};

	struct soil_constants {
		thermal_conductivity_t<double> conductivity = watts_per_meter_kelvin(1.1);
		volumetric_heat_capacity_t<double> heat_capacity = joules_per_cubic_meter_kelvin(2.106e6);
		length_t<double> top_layer = meters(0.02);
		double layer_growth = 3.0;
		double saturated_moisture = 0.472;
		double field_capacity = 0.323;
		double wilting_point = 0.171;
		velocity_t<double> saturated_conductivity = meters_per_second(0.57e-6);
		length_t<double> saturated_suction = meters(0.338);
		double pore_exponent = 6.04;
		temperature_difference_t<double> thawed_above = kelvins(1.0);
		temperature_difference_t<double> frozen_below = kelvins(3.0);
		double starting_wetness = 0.5;
		mass_per_area reservoir = kilograms(0.2) / square_meters(1.0);
		surface_resistance least_resistance = seconds(50.0) / meters(1.0);
		double albedo = 0.2;
		length_t<double> roughness = meters(0.01);
	};

	struct vegetation_constants {
		double cover = 0.9;
		double leaf_area = 3.0;
		surface_resistance least_resistance = seconds(180.0) / meters(1.0);
		inverse_length root_decay_fast = 5.558 / meters(1.0);
		inverse_length root_decay_slow = 2.614 / meters(1.0);
		double light_saturation = 0.81;
		per_irradiance light_gain = 0.004 / watts_per_square_meter(1.0);
		double dark_ease = 0.05;
	};

	struct open_water_constants {
		volumetric_heat_capacity_t<double> heat_capacity = joules_per_cubic_meter_kelvin(4.18e6);
		double albedo = 0.07;
		double smooth_momentum = 0.11;
		double smooth_heat = 0.40;
		double smooth_moisture = 0.62;
		double charnock = 0.018;
		volume_rate lateral_mixing = cubic_meters(1.25e6) / seconds(1.0);
	};

	struct sea_ice_constants {
		thermal_conductivity_t<double> conductivity = watts_per_meter_kelvin(2.03);
		double albedo = 0.70;
		length_t<double> roughness = meters(5.0e-4);
		temperature_t<double> freezing_point = kelvins(271.45);
	};

	struct cloud_constants {
		inverse_time_t<double> rain_rate = per_second(1.67e-4);
		double rain_threshold = 3.0e-4;
		inverse_time_t<double> snow_rate = per_second(1.0e-3);
		temperature_difference_t<double> snow_rate_warming = kelvins(40.0);
		double snow_threshold = 3.0e-5;
		double critical_humidity = 0.8;
		double critical_profile_share = 0.8;
		double tropopause_span = 0.2;
		double tropopause_least_share = 0.1;
		double tropopause_most_share = 0.4;
		inverse_time_t<double> erosion_rate = per_second(2.0e-6);
		double least_fraction = 1.0e-8;
		double nucleation_humidity = 2.583;
		temperature_difference_t<double> nucleation_cooling = kelvins(207.8);
		mass_flux collection_flux = kilograms(1.0e-4) / square_meters(1.0) / seconds(1.0);
		temperature_t<double> bergeron_temperature = kelvins(268.0);
		temperature_difference_t<double> bergeron_span = kelvins(4.0);
		phase_range phases{
			.ice_only_below = kelvins(250.16),
			.water_only_above = kelvins(273.16),
		};
		velocity_t<double> ice_fall_speed = meters_per_second(0.15);
	};

	struct convection_constants {
		temperature_difference_t<double> test_warmth = kelvins(0.2);
		double test_moisture = 1.0e-4;
		double deep_depth = 0.2;
		inverse_length deep_entrainment = 1.75e-3 / meters(1.0);
		double shallow_entrainment_gain = 2.0;
		double entrainment_humidity = 1.3;
		inverse_length detrainment = 0.75e-4 / meters(1.0);
		velocity_t<double> base_updraft_speed = meters_per_second(1.0);
		double drag = 0.506;
		double drag_gain = 1.875;
		double virtual_mass = 0.5;
		double turbulence_factor = 2.0;
		double detrainment_humidity = 1.6;
		inverse_time_t<double> conversion_rate = per_second(1.4e-3);
		double conversion_speed_share = 0.75;
		velocity_t<double> fastest_conversion_speed = meters_per_second(10.0);
		double critical_condensate = 5.0e-4;
		double water_conversion_threshold = 3.0e-4;
		double land_conversion_threshold = 5.0e-4;
		temperature_t<double> conversion_seeding_temperature = kelvins(268.16);
		temperature_t<double> conversion_ice_temperature = kelvins(250.16);
		temperature_difference_t<double> conversion_seeding_span = kelvins(4.0);
		double downdraft_share = 0.3;
		inverse_length downdraft_entrainment = 2.0e-4 / meters(1.0);
		double downdraft_reach = 0.5;
		time_t<double> adjustment_time = hours(1.0);
		velocity_t<double> least_boundary_wind = meters_per_second(2.0);
		temperature_difference_t<double> warming_scale = kelvins(1.0);
		double precipitation_area = 0.05;
	};

	struct precipitation_constants {
		inverse_time_t<double> evaporation_rate = per_second(5.44e-4);
		mass_flux evaporation_flux = kilograms(5.09e-3) / square_meters(1.0) / seconds(1.0);
		double evaporation_exponent = 0.577;
		double convective_evaporation_humidity = 0.8;
		double evaporation_humidity = 0.7;
		double evaporation_humidity_span = 0.3;
		time_t<double> melting_time = seconds(11'800.0);
		freezing_depth freezing_scale = kelvins(1.0) * meters(2000.0);
	};

	struct large_scale_constants {
		time_t<double> pull_time = hours(6.0);
		double free_air_share = 0.7;
		double boundary_share = 0.9;
	};

	struct snow_constants {
		density_t<double> fresh_density = kilograms_per_cubic_meter(100.0);
		density_t<double> settled_density = kilograms_per_cubic_meter(300.0);
		thermal_conductivity_t<double> ice_conductivity = watts_per_meter_kelvin(2.2);
		double conductivity_exponent = 1.88;
		heat_transfer skin_conductivity = watts_per_square_meter(7.0) / kelvins(1.0);
		length_t<double> thermal_depth = meters(1.0);
		double fresh_albedo = 0.85;
		double aged_albedo = 0.5;
		double dry_ageing = 0.008;
		double relaxation = 0.24;
		time_t<double> ageing_time = days(1.0);
		temperature_difference_t<double> melting_margin = kelvins(2.0);
		mass_per_area renewing_fall = kilograms(10.0) / square_meters(1.0);
		length_t<double> covering_depth = meters(0.1);
		mass_per_area melted_out = kilograms(0.01) / square_meters(1.0);
		double least_held_liquid = 0.03;
		double most_held_liquid = 0.1;
		density_t<double> holding_density = kilograms_per_cubic_meter(200.0);
	};

	struct extinction_fit {
		inverse_length per_content;
		double exponent = 1.0;
	};

	struct visibility_constants {
		double contrast_threshold = 0.02;
		density_t<double> reference_content = kilograms_per_cubic_meter(1.0e-3);
		extinction_fit cloud_water{ .per_content = per_kilometer(144.7), .exponent = 0.88 };
		extinction_fit rain{ .per_content = per_kilometer(2.24), .exponent = 0.75 };
		extinction_fit cloud_ice{ .per_content = per_kilometer(327.8), .exponent = 1.0 };
		extinction_fit snow{ .per_content = per_kilometer(10.36), .exponent = 0.7776 };
		velocity_t<double> rain_fall_speed = meters_per_second(36.34);
		density_t<double> rain_fall_content = kilograms_per_cubic_meter(1000.0);
		double rain_fall_exponent = 0.1364;
		velocity_t<double> snow_fall_speed = meters_per_second(3.29);
		density_t<double> snow_fall_content = kilograms_per_cubic_meter(1.0);
		double snow_fall_exponent = 0.16;
		inverse_length clear_air = per_kilometer(0.0116);
		density_t<double> clear_air_density = kilograms_per_cubic_meter(1.225);
	};

	struct surface_rules {
		double land_share = 0.5;
		double ice_share = 0.5;
		mass_per_area land_ice_snow = kilograms(10'000.0) / square_meters(1.0);
	};

	struct model_constants {
		double grid_stretch = 1.6;
		surface_rules surface;
		radiation_constants radiation;
		mixing_constants mixing;
		soil_constants soil;
		vegetation_constants vegetation;
		snow_constants snow;
		open_water_constants open_water;
		sea_ice_constants sea_ice;
		cloud_constants clouds;
		convection_constants convection;
		precipitation_constants precipitation;
		large_scale_constants large_scale;
		visibility_constants visibility;
	};

	struct column_world {
		acceleration_t<double> gravity;
		atmosphere_description air;
		ocean_description ocean;
	};

	struct sigma_levels {
		std::vector<double> edge_share;
		std::vector<double> layer_share;
		std::vector<double> middle_climb;
		std::vector<double> layer_climb;
		std::vector<double> edge_weight;
	};

	struct air_column {
		sigma_levels levels;
		pressure_t<double> surface_pressure;
		std::vector<temperature_t<double>> temperature;
		std::vector<double> vapour;
		std::vector<double> cloud_water;
		std::vector<double> cloud_ice;
		std::vector<double> cloud_fraction;
		std::vector<wind_vector> wind;
		std::vector<pressure_t<double>> sinking;
	};

	struct snowpack {
		mass_per_area water;
		energy_per_area enthalpy;
		density_t<double> density;
		double albedo = 0.0;
		temperature_t<double> skin;
	};

	struct surface_deposit {
		mass_per_area dew;
		mass_per_area frost;
	};

	struct surface_water {
		mass_per_area liquid;
		mass_per_area ice;
	};

	struct evaporated_from {
		mass_per_area store;
		mass_per_area transpired;
		mass_per_area soil;
		mass_per_area snow;
	};

	struct soil_ground {
		std::array<temperature_t<double>, soil_layers> temperature;
		std::array<mass_per_area, soil_layers> water;
		std::optional<snowpack> snow;
		surface_water surface;
	};

	struct sea_ice {
		mass_per_area mass;
		std::optional<snowpack> snow;
	};

	struct open_water_ground {
		temperature_t<double> temperature;
		length_t<double> depth;
		std::optional<sea_ice> ice;
	};

	using ground_state = std::variant<soil_ground, open_water_ground>;

	struct air_content {
		energy_per_area energy;
		mass_per_area water;
	};

	struct column_stores {
		air_content air;
		energy_per_area ground_heat;
		mass_per_area ground_water;
	};

	enum class precipitation_kind : std::uint8_t {
		none,
		rain,
		snow,
		ice_pellets,
		freezing_rain,
		freezing_drizzle,
	};

	struct ground_precipitation {
		mass_per_area rain;
		mass_per_area snow;
		mass_per_area ice_pellets;
		mass_per_area freezing_rain;
		mass_per_area freezing_drizzle;
		mass_per_area convective;
	};

	struct column_budget {
		time_t<double> span;
		energy_per_area sunlight_in;
		energy_per_area sunlight_out;
		energy_per_area longwave_out;
		energy_per_area clear_sunlight_out;
		energy_per_area clear_longwave_out;
		energy_per_area surface_sunlight;
		energy_per_area surface_longwave_down;
		energy_per_area surface_longwave_up;
		energy_per_area sensible;
		energy_per_area latent;
		energy_per_area large_scale_energy;
		energy_per_area fallen_ice;
		energy_per_area dissipation;
		mass_per_area evaporation;
		surface_deposit deposited;
		mass_per_area surface_drawn;
		mass_per_area surface_frozen;
		mass_per_area surface_frozen_cold;
		mass_per_area surface_frozen_warm;
		mass_per_area sea_ice_grown;
		mass_per_area sea_ice_melted;
		ground_precipitation precipitation;
		mass_per_area runoff;
		mass_per_area large_scale_water;
		column_stores opening;
	};

	struct plume_air {
		specific_energy static_energy;
		temperature_t<double> temperature;
		double vapour = 0.0;
		double liquid = 0.0;
		double ice = 0.0;
	};

	struct plume {
		std::vector<double> rise;
		std::vector<double> entrained;
		std::vector<double> detrained;
		std::vector<plume_air> air;
		std::vector<plume_air> detrained_air;
	};

	enum class convection_kind : std::uint8_t {
		shallow,
		deep,
	};

	struct convective_cloud {
		std::size_t base = 0;
		length_t<double> top;
		mass_flux base_flux;
		convection_kind kind = convection_kind::shallow;
	};

	using cape_per_flux = quotient_t<specific_energy, mass_per_area>;

	enum class ascent_stop : std::uint8_t {
		loading,
		dilution,
		either,
		both,
		environment,
		still_buoyant,
	};

	constexpr std::size_t ascent_stops = std::meta::enumerators_of(^^ascent_stop).size();

	struct cloud_extent {
		std::size_t base = 0;
		std::size_t top = 0;
		pressure_t<double> depth;
		convection_kind kind = convection_kind::shallow;
		std::optional<ascent_stop> stop;
	};

	enum class cloud_absence : std::uint8_t {
		no_base,
		no_buoyancy_above_base,
	};

	struct shallow_closure {
		energy_per_area gained;
		specific_energy excess;
	};

	struct deep_closure {
		specific_energy available;
		specific_energy boundary;
		cape_per_flux consumed;
	};

	struct updraft_end {
		std::size_t top = 0;
		std::optional<ascent_stop> stop;
		time_t<double> turnover;
	};

	struct closed_convection {
		cloud_extent cloud;
		updraft_end updraft;
		std::variant<shallow_closure, deep_closure> closure;
		mass_flux closed;
		mass_flux capped;
	};

	using convection_decision = std::variant<cloud_absence, closed_convection>;

	struct ascent_probe {
		std::optional<length_t<double>> condensation;
		std::optional<length_t<double>> stalled;
		std::optional<length_t<double>> free_convection;
		specific_energy inhibition;
		length_t<double> mixed_layer;
	};

	struct convection_workspace {
		plume updraft;
		plume downdraft;
		std::vector<double> rain;
		std::vector<double> snow;
		std::vector<double> evaporated;
		convection_decision decision;
		bool probing = false;
		std::optional<ascent_probe> probe;
	};

	struct surface_coefficients {
		double momentum = 0.0;
		double heat = 0.0;
		double moisture = 0.0;
	};

	struct surface_roughness {
		length_t<double> momentum;
		length_t<double> heat;
		length_t<double> moisture;
	};

	struct similarity_profile {
		inverse_length obukhov;
	};

	struct louis_profile {
		double neutral = 0.0;
	};

	using surface_profile = std::variant<similarity_profile, louis_profile>;

	struct surface_layer {
		length_t<double> height;
		wind_vector wind;
		velocity_t<double> speed;
		density_t<double> density;
		double bulk_richardson = 0.0;
		surface_profile profile;
		surface_roughness roughness;
		surface_coefficients coefficients;
		surface_coefficients neutral;
	};

	struct surface_record {
		surface_layer layer;
		temperature_difference_t<double> static_gap;
		double humidity_gap = 0.0;
		irradiance_t<double> sensible;
		irradiance_t<double> latent;
		mass_flux potential;
		evaporated_from drawn;
	};

	struct longwave_down_split {
		irradiance_t<double> clear;
		irradiance_t<double> dry;
	};

	struct cloud_longwave_split {
		irradiance_t<double> ice_top;
		irradiance_t<double> liquid_top;
		irradiance_t<double> ice_surface;
		irradiance_t<double> liquid_surface;
	};

	struct longwave_depths {
		double dry = 0.0;
		double lines = 0.0;
		double continuum = 0.0;
		double cloud = 0.0;
	};

	struct longwave_spectrum {
		longwave_constants constants;
		std::vector<inverse_length> wavenumbers;
		std::vector<mass_absorption> lines;
		std::vector<mass_absorption> continuum;
		std::vector<mass_absorption> carbon_dioxide;
		std::vector<mass_absorption> ozone;
		std::vector<mass_absorption> trace;
		std::size_t first_dry_gas = 0;
		std::size_t past_dry_gas = 0;
		pressure_t<double> reference_vapour_pressure;
		temperature_t<double> coldest;
		std::size_t nodes = 0;
		std::vector<double> shares;
	};

	struct spectral_fluxes {
		std::shared_ptr<const longwave_spectrum> spectrum;
		std::vector<temperature_t<double>> edge_temperature;
		std::vector<irradiance_t<double>> edge_emission;
		std::vector<irradiance_t<double>> skin;
		std::array<std::vector<irradiance_t<double>>, cloud_regions> stream;
		std::array<std::vector<irradiance_t<double>>, cloud_regions> from_surface;
		std::vector<double> cloud_depth;
		std::vector<double> cloud_passed;
		bool splitting_phases = false;
		std::vector<double> phase_depth;
		std::vector<double> phase_passed;
		std::vector<irradiance_t<double>> phase_downward;
		std::vector<irradiance_t<double>> phase_upward;
		std::vector<irradiance_t<double>> phase_absorbed;
	};

	struct column_workspace {
		std::vector<mass_per_area> mass;
		std::vector<length_t<double>> height;
		std::vector<length_t<double>> edge_height;
		std::vector<mass_per_area> heat_exchange;
		std::vector<mass_per_area> momentum_exchange;
		std::vector<double> slope;
		std::vector<specific_energy> static_energy;
		std::vector<specific_energy> energy_intercept;
		std::vector<double> scalar_intercept;
		std::vector<velocity_t<double>> wind_component;
		std::vector<velocity_t<double>> wind_intercept;
		std::vector<wind_vector> premix_wind;
		std::vector<region_shares> region_area;
		std::vector<region_overlap> overlap;
		std::vector<region_shares> reflectance;
		std::vector<region_shares> transmittance;
		std::vector<region_shares> albedo_below;
		std::vector<region_shares> albedo_above;
		std::vector<irradiance_t<double>> net_downward;
		std::vector<irradiance_t<double>> sunlight_net_downward;
		std::vector<irradiance_t<double>> upward;
		std::vector<irradiance_t<double>> downward;
		std::vector<irradiance_t<double>> surface_emission_absorbed;
		spectral_fluxes spectral;
		std::vector<temperature_t<double>> premix_temperature;
		std::vector<double> premix_vapour;
		std::vector<mass_per_area> convective_rain;
		std::vector<mass_per_area> convective_snow;
		std::vector<mass_per_area> downdraft_evaporation;
		std::vector<mass_per_area> stratiform_rain;
		std::vector<mass_per_area> stratiform_snow;
		std::vector<cloud_split> cloud_steps;
		std::vector<temperature_difference_t<double>> cloud_warming;
		mass_flux landing_liquid;
		mass_flux landing_solid;
		convection_workspace convection;
		surface_record surface;
		longwave_down_split longwave_down;
		std::optional<cloud_longwave_split> cloud_phases;
		std::vector<layer_snapshot> stage_start;
		stage_changes changes;
	};

	struct held_radiation {
		std::optional<std::int64_t> interval;
		std::vector<double> gas_depth;
		std::vector<double> gas_transmittance;
		std::vector<double> gas_gradient_weight;
		std::vector<double> clear_transmittance;
		std::vector<length_t<double>> ozone_above;
		std::vector<double> aerosol_depth;
		irradiance_t<double> clear_longwave_out;
		irradiance_t<double> clear_surface_longwave_down;
		irradiance_t<double> dry_surface_longwave_down;
		double clear_surface_escaping_share = 0.0;
	};

	struct column_base {
		temperature_t<double> bare_skin;
		temperature_t<double> screen_temperature;
		ground_state ground;
		column_budget budget;
		held_radiation radiation;
	};

	struct column {
		air_column air;
		column_base base;
		column_workspace work;
	};

	auto column_world_of(
		const planetary_system& system
	) -> column_world;

	auto make_sigma_levels(
		std::size_t layers,
		double stretch
	) -> sigma_levels;

	auto scale_height(
		temperature_t<double> temperature,
		acceleration_t<double> gravity,
		const atmosphere_description& air
	) -> length_t<double>;

	template <typename TemperatureOf, typename Record>
	auto climb_layers(
		const sigma_levels& levels,
		length_t<double> ground,
		acceleration_t<double> gravity,
		const atmosphere_description& air,
		TemperatureOf&& temperature_of,
		Record&& record
	) -> void;

	auto make_column(
		const sigma_levels& levels,
		const model_constants& constants
	) -> column;

	auto starting_soil(
		const soil_constants& soil
	) -> soil_ground;

	auto layer_share(
		const air_column& air,
		std::size_t layer
	) -> double;

	auto layer_pressure(
		const air_column& air,
		std::size_t layer
	) -> pressure_t<double>;

	auto edge_pressure(
		const air_column& air,
		std::size_t edge
	) -> pressure_t<double>;

	auto layer_mass(
		const air_column& air,
		const column_world& world,
		std::size_t layer
	) -> mass_per_area;

	auto layer_density(
		const air_column& air,
		const column_world& world,
		std::size_t layer
	) -> density_t<double>;

	auto measure_layers(
		column& c,
		const column_world& world
	) -> void;

	auto layer_depth(
		const column_workspace& work,
		std::size_t layer
	) -> length_t<double>;

	auto convective_cloud_of(
		const column_workspace& work
	) -> std::optional<convective_cloud>;

	auto content_of(
		const air_column& air,
		const column_world& world
	) -> air_content;

	auto stores_of(
		const column& c,
		const column_world& world,
		const model_constants& constants
	) -> column_stores;

	auto open_interval(
		column& c,
		const column_world& world,
		const model_constants& constants
	) -> void;

	auto step_column(
		column& c,
		const column_world& world,
		std::span<const star_light> stars,
		const model_constants& constants,
		time_t<double> start,
		time_t<double> step
	) -> void;

	auto holds_finite_values(
		const column& c
	) -> bool;

	auto changes_of(
		const column_workspace& work,
		heating_stage stage
	) -> std::span<const layer_change>;

	auto snapshot_of(
		const air_column& air,
		std::size_t layer
	) -> layer_snapshot;

	auto change_between(
		const layer_snapshot& from,
		const layer_snapshot& to
	) -> layer_change;

	auto add_to(
		layer_change& into,
		const layer_change& change
	) -> void;

	auto add_to(
		cloud_split& into,
		const cloud_split& split
	) -> void;

	auto total_of(
		const ground_precipitation& fallen
	) -> mass_per_area;

	auto ice_of(
		const ground_precipitation& fallen
	) -> mass_per_area;

	auto add_to(
		ground_precipitation& into,
		const ground_precipitation& fallen
	) -> void;

	auto prevailing_kind(
		const ground_precipitation& fallen
	) -> precipitation_kind;
}

namespace gse::weather {
	auto open_stages(
		column& c
	) -> void;

	auto close_stage(
		column& c,
		heating_stage stage
	) -> void;

	auto split_off_sunlight(
		column& c,
		const column_world& world,
		time_t<double> step
	) -> void;

	template <typename Field, typename Capacity>
	struct boundary_relation {
		Field held;
		Capacity capacity;
	};

	template <typename Field, typename Capacity>
	auto eliminate_toward_boundary(
		std::span<const Capacity> capacity,
		std::span<const Capacity> exchanged,
		std::span<const Field> field,
		std::span<Field> intercept,
		std::span<double> slope,
		Capacity boundary_sink
	) -> boundary_relation<Field, Capacity>;

	template <typename Field>
	auto substitute_from_boundary(
		Field boundary,
		std::span<const Field> intercept,
		std::span<const double> slope,
		std::span<Field> field
	) -> void;
}

template <typename TemperatureOf, typename Record>
auto gse::weather::climb_layers(const sigma_levels& levels, const length_t<double> ground, const acceleration_t<double> gravity, const atmosphere_description& air, TemperatureOf&& temperature_of, Record&& record) -> void {
	length_t<double> base = ground;
	for (std::size_t layer = 0; layer < levels.layer_share.size(); ++layer) {
		const length_t<double> scale = scale_height(temperature_of(layer), gravity, air);
		record(layer, base, base + scale * levels.middle_climb[layer]);
		if (layer < levels.layer_climb.size()) {
			base += scale * levels.layer_climb[layer];
		}
	}
}

template <typename Field, typename Capacity>
auto gse::weather::eliminate_toward_boundary(const std::span<const Capacity> capacity, const std::span<const Capacity> exchanged, const std::span<const Field> field, const std::span<Field> intercept, const std::span<double> slope, const Capacity boundary_sink) -> boundary_relation<Field, Capacity> {
	Capacity exchanged_beyond{};
	Field intercept_beyond{};
	double slope_beyond = 0.0;
	for (std::size_t layer = capacity.size() - 1; layer > 0; --layer) {
		const Capacity retained = capacity[layer] + exchanged[layer] + exchanged_beyond * (1.0 - slope_beyond);
		intercept[layer] = Field(
			(capacity[layer] * field[layer] + exchanged_beyond * intercept_beyond) / retained
		);
		slope[layer] = exchanged[layer] / retained;
		exchanged_beyond = exchanged[layer];
		intercept_beyond = intercept[layer];
		slope_beyond = slope[layer];
	}

	const Capacity retained = capacity[0] + boundary_sink + exchanged_beyond * (1.0 - slope_beyond);
	return {
		.held = Field((capacity[0] * field[0] + exchanged_beyond * intercept_beyond) / retained),
		.capacity = retained,
	};
}

template <typename Field>
auto gse::weather::substitute_from_boundary(const Field boundary, const std::span<const Field> intercept, const std::span<const double> slope, const std::span<Field> field) -> void {
	field[0] = boundary;
	for (std::size_t layer = 1; layer < field.size(); ++layer) {
		field[layer] = Field(intercept[layer] + field[layer - 1] * slope[layer]);
	}
}
