#pragma once

#include <vector>
#include "batch.h"

struct Candle {
	vec base;              // center of the bottom of the candle, on screen
	float radius = 21.f;
	float height = 160.f;  // shrinks while it burns
	float tilt = 0.45f;
	Batch::Col color;

	bool lit = false;
	float flameSize = 0.f; // 0..1, animates when lighting/extinguishing
	float emberTimer = 0.f;
	float flickerPhase[4];
	float time = 0.f;
	float sway = 0.f, swayVel = 0.f;
	float flicker = 1.f;
	float poolSize = 0.f;  // molten wax pool, grows while lit

	struct Drip {
		float angle;   // around the candle, -pi/2..pi/2 is the visible front
		float length;  // current length
		float maxLength;
		float width;
	};
	std::vector<Drip> drips;
	float dripTimer = 0.f;

	vec Top() const { return base - vec(0, height); }
	vec Wick() const { return Top() + vec(0, -7); }
	vec FlameCenter() const { return Wick() + vec(sway * 0.5f, -20.f * flameSize); }
	float LightIntensity() const { return lit ? flameSize * flicker * 1.1f : 0.f; }

	bool Contains(vec p) const;

	void Light();
	void Extinguish();

	void Update(float dt, vec wind);
	void Draw() const;      // body + flame
	void DrawGlow() const;  // additive halo, drawn at the end
};

struct Smoke {
	struct Puff {
		vec pos, vel;
		float t, ttl, r, phase;
	};
	std::vector<Puff> puffs;
	struct Emitter {
		vec pos;
		float remaining;
		float acc;
	};
	std::vector<Emitter> emitters;

	void Emit(vec pos) { emitters.push_back({ pos, 2.2f, 0.f }); }
	void Update(float dt);
	void Draw() const;
};
