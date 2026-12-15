export module gse.weather:calendar;

import std;

import gse.math;

export namespace gse::weather {
	using instant = time_t<std::int64_t>;

	auto simulated_step(
		double time_scale
	) -> instant;

	auto first_sample(
		time_t<double, seconds> start,
		time_t<double, seconds> interval
	) -> instant;

	auto first_sample_after(
		instant after,
		time_t<double, seconds> interval
	) -> instant;

	auto since_epoch(
		instant at
	) -> time_t<double>;
}
