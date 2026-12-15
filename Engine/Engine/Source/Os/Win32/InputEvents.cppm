export module gse.os:input_events;

import std;

import :keys;
import :mouse_latch;

export namespace gse::input {
	struct key_pressed {
		key key_code;
	};

	struct key_released {
		key key_code;
	};

	struct mouse_button_pressed {
		mouse_button button;
		double x_pos;
		double y_pos;
	};

	struct mouse_button_released {
		mouse_button button;
		double x_pos;
		double y_pos;
	};

	struct mouse_moved {
		double x_pos;
		double y_pos;
	};

	struct mouse_scrolled {
		double x_offset;
		double y_offset;
	};

	struct text_entered {
		std::uint32_t codepoint;
	};

	struct mouse_raw_moved {
		double x_delta;
		double y_delta;
		std::optional<mouse_totals> latch_total;
	};

	struct focus_lost {};

	using event = std::variant<key_pressed, key_released, mouse_button_pressed, mouse_button_released, mouse_moved, mouse_scrolled, text_entered, mouse_raw_moved, focus_lost>;

	struct synthetic_input_request {
		event value;
	};

	struct attached_input_request {
		event value;
	};
}
