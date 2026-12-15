module gse.time:system_clock_impl;

import gse.math;
import std;

import :system_clock;

auto gse::system_clock::from_query_performance_counter(std::uint64_t) -> time_t<double> {
	return now<time_t<double>>();
}
