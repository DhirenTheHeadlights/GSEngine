export module gse.graphics:marquee_widget;

import gse.assets;
import gse.concurrency;
import gse.containers;
import gse.core;
import gse.diag;
import gse.ecs;
import gse.gpu;
import gse.math;
import gse.os;
import gse.time;
import std;

import :font;
import :styles;
import :types;

export namespace gse::gui {
	struct marquee_info {
		std::string_view text;
		rectf area;
		vec4f color;
		inverse_time speed = per_second(36.f);
		float gap = 40.f;
		bool scrolling = true;
		resource::handle<font> font{};
	};
}

namespace gse::gui::draw {
	auto marquee_text(
		const draw_context& ctx,
		const marquee_info& info
	) -> void;
}

export namespace gse::gui {
	struct marquee {
		using result = void;
		using params = marquee_info;

		static auto draw(const draw_context& ctx, const params& p, id&, id&, id&) -> void {
			draw::marquee_text(ctx, p);
		}
	};
}

auto gse::gui::draw::marquee_text(const draw_context& ctx, const marquee_info& info) -> void {
	const auto fnt = ctx.fonts.face_or(info.font);
	if (!fnt.valid()) {
		return;
	}

	const auto fnt_view = fnt.resolve();
	const float baseline = info.area.center().y() + fnt_view->vertical_center_offset(
		ctx.style.font_size
	);
	const float width = fnt_view->width(info.text, ctx.style.font_size);

	if (!info.scrolling || width <= info.area.width()) {
		ctx.queue_text({
			.font = fnt,
			.text = info.text,
			.position = { info.area.left(), baseline },
			.scale = ctx.style.font_size,
			.color = info.color,
			.clip_rect = info.area,
		});
		return;
	}

	const float span = width + info.gap;
	const double travelled = system_clock::now<time_t<double>>() * inverse_time_t<double>(
		info.speed
	);
	const float offset = static_cast<float>(std::fmod(travelled, static_cast<double>(span)));

	for (const float shift : { 0.f, span }) {
		ctx.queue_text({
			.font = fnt,
			.text = info.text,
			.position = { info.area.left() - offset + shift, baseline },
			.scale = ctx.style.font_size,
			.color = info.color,
			.clip_rect = info.area,
		});
	}
}
