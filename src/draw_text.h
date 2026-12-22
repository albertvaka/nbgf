#pragma once

#include <memory>
#include <string>
#include <unordered_map>

#include "assets.h"
#include "batch.h"
#include "text.h"
#include "window.h"

// Text drawn at any size from a single big font. Goes through the current Batch transform (position and scale only).
namespace DrawText {

	inline Text& Cached(const std::string& s, bool outline) {
		static std::unordered_map<std::string, std::unique_ptr<Text>> cache[2];
		std::unique_ptr<Text>& t = cache[outline][s];
		if (!t) {
			t = std::make_unique<Text>(s, Assets::font, outline ? Assets::font_outline : nullptr);
			t->SetOutlineColor(38, 16, 30);
			GPU_SetImageFilter(t->AsImage(), GPU_FILTER_LINEAR);
		}
		return *t;
	}

	inline float Width(const std::string& s, float size) {
		return Cached(s, false).Size().x * size / Assets::kFontSize;
	}

	// anchor: 0 = pos is the left side, 0.5 = center, 1 = right side. Always centered vertically.
	inline void Draw(const std::string& s, vec pos, float size, const Batch::Col& c, bool outline = true, float anchor = 0.5f, float maxWidth = 0.f) {
		if (s.empty() || c.a <= 0.f) return;
		Batch::Flush();
		if (maxWidth > 0.f) size = std::min(size, size * maxWidth / Width(s, size));
		Text& t = Cached(s, outline);
		vec imgSize = t.Size();
		float pad = outline ? 7.f : 0.f;
		float scale = size / Assets::kFontSize * std::sqrt(std::abs(Batch::current.a * Batch::current.d - Batch::current.b * Batch::current.c));
		auto byte = [](float f) { return uint8_t(std::clamp(f, 0.f, 1.f) * 255); };
		Window::Draw(t, Batch::current.Apply(pos.x, pos.y))
			.withOrigin(pad + (imgSize.x - 2 * pad) * anchor, imgSize.y / 2)
			.withScale(scale)
			.withColor(byte(c.r), byte(c.g), byte(c.b), byte(c.a));
	}

	// Digit by digit, so counters don't fill the cache
	inline void Number(int n, vec pos, float size, const Batch::Col& c, bool outline = true) {
		std::string s = std::to_string(n);
		float total = 0;
		for (char d : s) total += Width(std::string(1, d), size);
		float x = pos.x - total / 2;
		for (char d : s) {
			std::string ds(1, d);
			Draw(ds, vec(x, pos.y), size, c, outline, 0.f);
			x += Width(ds, size);
		}
	}
}
