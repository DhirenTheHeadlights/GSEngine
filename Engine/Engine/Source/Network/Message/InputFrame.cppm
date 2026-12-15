export module gse.network:input_frame;

import gse.math;
import gse.time;
import std;

import :message;

export namespace gse::network {
	struct axes1_pair {
		std::uint16_t id;
		float value;
	};

	struct axes2_pair {
		std::uint16_t id;
		float x;
		float y;
	};

	struct [[= network_message{}]] input_frame {
		std::uint32_t input_sequence = 0;
		time_t<std::uint32_t, milliseconds> client_time = {};
		angle camera_yaw = {};
		angle camera_pitch = {};
		std::vector<std::uint64_t> pressed;
		std::vector<std::uint64_t> released;
		std::vector<std::uint64_t> held;
		std::vector<axes1_pair> axes1;
		std::vector<axes2_pair> axes2;
	};
}
