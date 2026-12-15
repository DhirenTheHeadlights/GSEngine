module gse.weather:calendar_impl;

import std;

import gse.math;
import gse.time;

import :calendar;

auto gse::weather::simulated_step(const double time_scale) -> instant {
	return quantity_cast<instant>(system_clock::fixed_dt<time_t<double>>() * time_scale);
}

auto gse::weather::first_sample(const time_t<double, seconds> start, const time_t<double, seconds> interval) -> instant {
	return quantity_cast<instant>(interval * std::ceil(start / interval));
}

auto gse::weather::first_sample_after(const instant after, const time_t<double, seconds> interval) -> instant {
	return quantity_cast<instant>(interval * (std::floor(quantity_cast<time_t<double>>(after) / interval) + 1.0));
}

auto gse::weather::since_epoch(const instant at) -> time_t<double> {
	return quantity_cast<time_t<double>>(at);
}
