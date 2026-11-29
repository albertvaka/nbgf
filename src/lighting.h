#pragma once

#include <vector>
#include "batch.h"

// Cheap per-vertex lighting: cool dim ambient plus warm point lights (the candle flames)
namespace Lighting {

	struct Light {
		vec pos;
		float intensity;
	};

	inline std::vector<Light> lights;
	inline float ambient = 0.3f;
	constexpr float kFalloff = 170.f;

	inline float LocalIntensity(vec p) {
		float sum = 0.f;
		for (const Light& l : lights) {
			vec d = p - l.pos;
			sum += l.intensity / (1.f + (d.x * d.x + d.y * d.y) / (kFalloff * kFalloff));
		}
		return sum;
	}

	// Color multiplier at p. The light sum is soft-clipped so 4 candles don't blow everything out.
	inline Batch::Col Factor(vec p, float boost = 1.f) {
		float l = LocalIntensity(p) * boost;
		l = l / (1.f + 0.55f * l);
		return Batch::Col(ambient * 0.60f + l * 1.2f, ambient * 0.66f + l * 0.86f, ambient * 0.90f + l * 0.5f, 1.f);
	}

	inline Batch::Col Apply(const Batch::Col& base, vec p, float boost = 1.f) {
		return base * Factor(p, boost);
	}
}
