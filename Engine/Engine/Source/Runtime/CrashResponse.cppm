module gse.runtime:crash_response;

import std;

namespace gse {
	constexpr std::wstring_view simulate_device_lost_option = L"--engine-simulate-device-lost";

	auto install_crash_response() -> void;

	[[nodiscard]] auto device_lost_simulation_requested() -> bool;
}
