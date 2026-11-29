#include "candle.h"

#include <cmath>
#include "rand.h"
#include "lighting.h"

using Batch::Col;

namespace {
	constexpr float kPi = 3.14159265f;
	constexpr float kBurnSpeed = 0.35f; // pixels per second
	constexpr float kMinHeight = 36.f;
}

bool Candle::Contains(vec p) const {
	float ry = radius * tilt;
	return p.x > base.x - radius - 6 && p.x < base.x + radius + 6 && p.y > Top().y - 55 && p.y < base.y + ry;
}

void Candle::Light() {
	if (lit || height <= kMinHeight) return;
	lit = true;
	emberTimer = 0.f;
}

void Candle::Extinguish() {
	if (!lit) return;
	lit = false;
	emberTimer = 1.4f;
}

void Candle::Update(float dt, vec wind) {
	time += dt;

	if (lit) {
		flameSize = std::min(1.f, flameSize + dt * 2.5f);
		height -= kBurnSpeed * dt;
		poolSize = std::min(1.f, poolSize + dt / 25.f);
		if (height <= kMinHeight) {
			height = kMinHeight;
			Extinguish();
		}
	} else {
		flameSize = std::max(0.f, flameSize - dt * 8.f);
		poolSize = std::max(0.f, poolSize - dt / 40.f);
	}
	emberTimer = std::max(0.f, emberTimer - dt);

	flicker = 1.f
		+ 0.050f * std::sin(time * 7.3f + flickerPhase[0])
		+ 0.035f * std::sin(time * 13.7f + flickerPhase[1])
		+ 0.025f * std::sin(time * 23.1f + flickerPhase[2])
		+ 0.020f * std::sin(time * 41.f + flickerPhase[3]);

	// Damped spring, pushed by noise and by the "wind" of the mouse moving around
	float noise = 60.f * std::sin(time * 3.1f + flickerPhase[1]) * std::sin(time * 1.7f + flickerPhase[2]);
	float force = -90.f * sway - 6.f * swayVel + noise + wind.x * 40.f;
	swayVel += force * dt;
	sway += swayVel * dt;
	sway = std::clamp(sway, -9.f, 9.f);

	// Wax drips while burning
	if (lit && poolSize > 0.6f) {
		dripTimer -= dt;
		if (dripTimer <= 0.f) {
			dripTimer = Rand::rollf(6.f, 14.f);
			if (drips.size() < 7 && Rand::PercentChance(60)) {
				drips.push_back({ Rand::rollf(-1.3f, 1.3f), 0.f, Rand::rollf(10.f, 35.f), Rand::rollf(4.f, 7.f) });
			}
		}
	}
	for (Drip& d : drips) {
		if (lit && d.length < d.maxLength) {
			d.length = std::min(d.maxLength, d.length + dt * 3.f);
		}
	}
}

void Candle::Draw() const {
	const float r = radius;
	const float ry = radius * tilt;
	const vec top = Top();

	auto shadeAt = [&](float x) {
		float phi = std::asin(std::clamp(x / r, -1.f, 1.f));
		return 0.38f + 0.62f * std::max(0.f, std::cos(phi + 0.45f));
	};
	auto frontY = [&](float x) {
		float k = std::clamp(x / r, -1.f, 1.f);
		return ry * std::sqrt(1 - k * k);
	};

	// Body
	const int cols = 14, rows = 12;
	for (int i = 0; i < cols; i++) {
		float x0 = -r + 2 * r * i / cols, x1 = -r + 2 * r * (i + 1) / cols;
		float s0 = shadeAt(x0), s1 = shadeAt(x1);
		for (int j = 0; j < rows; j++) {
			float t0 = float(j) / rows, t1 = float(j + 1) / rows;
			vec a(base.x + x0, top.y + frontY(x0) + (height) * t0);
			vec b(base.x + x1, top.y + frontY(x1) + (height) * t0);
			vec c(base.x + x1, top.y + frontY(x1) + (height) * t1);
			vec d(base.x + x0, top.y + frontY(x0) + (height) * t1);
			// Wax lets light through near the flame: boost the top part
			float glow0 = 1.f + 0.6f * LightIntensity() * std::max(0.f, 1.f - t0 * 4.f);
			float glow1 = 1.f + 0.6f * LightIntensity() * std::max(0.f, 1.f - t1 * 4.f);
			Batch::Quad(a, b, c, d,
				Lighting::Apply(color * (s0 * glow0), a, 0.8f), Lighting::Apply(color * (s1 * glow0), b, 0.8f),
				Lighting::Apply(color * (s1 * glow1), c, 0.8f), Lighting::Apply(color * (s0 * glow1), d, 0.8f));
		}
	}

	// Drips running down the front
	for (const Drip& dr : drips) {
		if (dr.length < 1.f) continue;
		float x = r * std::sin(dr.angle);
		float y0 = top.y + frontY(x) - 2.f;
		float s = shadeAt(x) * 1.15f;
		vec p0(base.x + x, y0), p1(base.x + x, y0 + dr.length);
		Col c0 = Lighting::Apply(color * (s * 1.3f), p0, 0.8f), c1 = Lighting::Apply(color * s, p1, 0.8f);
		Batch::Taper(p0, p1, dr.width, dr.width * 0.75f, c0, c1);
		Batch::Circle(p1, dr.width * 0.4f, c1, 10);
	}

	// Top surface, with a rim and the molten pool
	Col topCol = Lighting::Apply(color * 0.95f, top, 1.2f);
	Batch::Ellipse(top, r, ry, topCol, topCol * 1.05f, 28);
	if (poolSize > 0.f) {
		Col pool = Lighting::Apply(Col::Lerp(color, Col(1, 0.8f, 0.6f), 0.25f) * 1.25f, top, 1.4f);
		Batch::Ellipse(top + vec(0, 1), r * 0.82f * poolSize, ry * 0.75f * poolSize, pool * 1.15f, pool.WithAlpha(0.6f), 24);
	}
	Batch::EllipseRing(top, r * 0.86f, ry * 0.8f, r, ry, (topCol * 0.8f).WithAlpha(0.f), (topCol * 0.85f), 28);

	// Wick
	vec wick = Wick();
	vec wickTop = wick + vec(sway * 0.12f + 1.5f, 0);
	Batch::Taper(top + vec(0, 1), wickTop, 2.4f, 1.8f, Col::FromBytes(40, 28, 20), Col::FromBytes(20, 14, 10));
	if (emberTimer > 0.f || flameSize > 0.f) {
		float e = std::max(emberTimer / 1.4f, flameSize);
		Batch::Circle(wickTop, 2.2f, Col(1.f, 0.35f, 0.05f, e), Col(1.f, 0.2f, 0.f, 0.f), 8);
	}

	if (flameSize <= 0.01f) return;

	// Flame: soft teardrop made of fans, tip swaying with the spring
	const float fh = 46.f * flameSize * flicker;
	const float fw = 10.5f * flameSize * (2.f - flicker);
	const vec fbase = wick + vec(0, 5);
	auto teardrop = [&](float hScale, float wScale, float yLift, const Col& inner, const Col& outer) {
		const int segs = 30;
		float h = fh * hScale, w = fw * wScale / 0.77f;
		vec center = fbase + vec(sway * 0.35f, -yLift - h * 0.35f);
		Batch::Reserve(segs + 1, segs * 3);
		auto ic = Batch::V(center, inner);
		unsigned short first = 0, prev = 0;
		for (int i = 0; i < segs; i++) {
			float t = i * 2 * kPi / segs;
			float yb = h * (1 + std::cos(t)) * 0.5f;
			float x = w * std::sin(t) * std::sin(t * 0.5f) + sway * (yb / h) * (yb / h);
			auto iv = Batch::V(fbase.x + x, fbase.y - yLift - yb, outer);
			if (i == 0) first = iv; else Batch::Tri(ic, prev, iv);
			prev = iv;
		}
		Batch::Tri(ic, prev, first);
	};
	teardrop(1.25f, 1.5f, -2.f, Col(1.f, 0.55f, 0.15f, 0.55f), Col(1.f, 0.35f, 0.05f, 0.f));
	teardrop(1.f, 1.f, 0.f, Col(1.f, 0.85f, 0.45f, 1.f), Col(1.f, 0.6f, 0.15f, 0.35f));
	teardrop(0.62f, 0.62f, 1.f, Col(1.f, 1.f, 0.95f, 1.f), Col(1.f, 0.92f, 0.6f, 0.5f));
	// Blue base of the flame
	Batch::Ellipse(fbase + vec(0, -3.f * flameSize), 4.f * flameSize, 3.f * flameSize, Col(0.35f, 0.45f, 1.f, 0.55f), Col(0.2f, 0.3f, 1.f, 0.f), 12);
}

void Candle::DrawGlow() const {
	float i = LightIntensity();
	if (i <= 0.f) return;
	vec c = FlameCenter();
	Batch::Circle(c, 260.f, Col(0.15f, 0.08f, 0.03f, 1) * i, Col(0, 0, 0, 1), 40);
	Batch::Circle(c, 70.f, Col(0.28f, 0.19f, 0.08f, 1) * i, Col(0, 0, 0, 1), 32);
	Batch::Circle(c, 22.f, Col(0.4f, 0.32f, 0.15f, 1) * i, Col(0, 0, 0, 1), 24);
}

void Smoke::Update(float dt) {
	for (Emitter& e : emitters) {
		e.remaining -= dt;
		e.acc += dt;
		float interval = 0.03f + (2.2f - e.remaining) * 0.05f;
		while (e.acc > interval && e.remaining > 0) {
			e.acc -= interval;
			Puff p;
			p.pos = e.pos + vec(Rand::rollf(-1.f, 1.f), 0);
			p.vel = vec(Rand::rollf(-4.f, 4.f), Rand::rollf(-48.f, -32.f));
			p.t = 0.f;
			p.ttl = Rand::rollf(2.f, 3.2f) * (0.4f + 0.6f * e.remaining / 2.2f);
			p.r = Rand::rollf(3.f, 4.5f);
			p.phase = Rand::rollf(0.f, 6.28f);
			puffs.push_back(p);
		}
	}
	std::erase_if(emitters, [](const Emitter& e) { return e.remaining <= 0; });

	for (Puff& p : puffs) {
		p.t += dt;
		p.pos += p.vel * dt;
		p.pos.x += std::sin(p.t * 2.3f + p.phase) * 14.f * dt * p.t;
		p.vel.y *= (1.f - 0.25f * dt);
		p.r += dt * 7.f;
	}
	std::erase_if(puffs, [](const Puff& p) { return p.t >= p.ttl; });
}

void Smoke::Draw() const {
	for (const Puff& p : puffs) {
		float a = 0.4f * (1.f - p.t / p.ttl);
		Col c = Lighting::Apply(Col(0.85f, 0.85f, 0.88f, a), p.pos, 1.3f);
		c.r = std::max(c.r, 0.45f); c.g = std::max(c.g, 0.45f); c.b = std::max(c.b, 0.48f);
		Batch::Circle(p.pos, p.r, c, c.WithAlpha(0.f), 12);
	}
}
