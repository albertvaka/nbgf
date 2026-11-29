#include "wreath.h"

#include <random>
#include <algorithm>
#include <numeric>

#include "lighting.h"

using Batch::Col;

namespace {
	constexpr float kPi = 3.14159265f;
	constexpr float kCandleAngles[] = { kPi * 15 / 180, kPi * 105 / 180, kPi * 195 / 180, kPi * 285 / 180 };

	struct Rng {
		std::mt19937 gen;
		explicit Rng(unsigned seed) : gen(seed) {}
		float f(float a, float b) { return std::uniform_real_distribution<float>(a, b)(gen); }
		int i(int a, int b) { return std::uniform_int_distribution<int>(a, b - 1)(gen); }
	};

	float AngleDist(float a, float b) {
		float d = std::fmod(std::fabs(a - b), 2 * kPi);
		return std::min(d, 2 * kPi - d);
	}

	bool NearCandle(float angle, float margin) {
		for (float c : kCandleAngles) {
			if (AngleDist(angle, c) < margin) return true;
		}
		return false;
	}

	vec Rotated(vec v, float rads) {
		float c = std::cos(rads), s = std::sin(rads);
		return vec(v.x * c - v.y * s, v.x * s + v.y * c);
	}
}

vec Wreath::Project(float a, float u, float z) const {
	float r = radius + u * halfWidth;
	return vec(center.x + r * std::cos(a), center.y + r * std::sin(a) * tilt - z);
}

float Wreath::GroundY(float a, float u) const {
	return center.y + (radius + u * halfWidth) * std::sin(a) * tilt;
}

Wreath::Wreath(vec c) : center(c) {
	Rng rng(2412);

	// Dark base so no gaps show between the sprigs
	for (float a = 0; a < 2 * kPi; a += kPi / 70) {
		for (float u : { -0.65f, 0.f, 0.65f }) {
			float z = height * 0.55f * std::sqrt(1 - u * u);
			Element e;
			e.kind = Kind::Blob;
			e.pos = Project(a, u, z);
			e.depth = GroundY(a, u) + 0.2f * z;
			e.size = 24.f;
			e.color = Col::FromBytes(12, 34, 18);
			e.shade = 1.f;
			elements.push_back(e);
		}
	}

	// Fir sprigs
	const Col palette[] = {
		Col::FromBytes(30, 88, 42), Col::FromBytes(24, 72, 36), Col::FromBytes(44, 104, 52),
		Col::FromBytes(32, 92, 66), Col::FromBytes(52, 110, 48),
	};
	for (int n = 0; n < 1900; n++) {
		float a = rng.f(0, 2 * kPi);
		float u = rng.f(-1.05f, 1.05f);
		float hfrac = std::sqrt(std::max(0.f, 1 - u * u));
		float z = height * hfrac * rng.f(0.55f, 1.1f);

		// Direction in 3D (tangent, radial, up), then projected
		float side = rng.f(0, 1) < 0.5f ? -1.f : 1.f;
		float t = side * rng.f(0.3f, 1.f);
		float rad = u * 0.9f + rng.f(-0.5f, 0.5f);
		float up = hfrac * 0.5f + rng.f(-0.15f, 0.35f);
		float dx = -std::sin(a) * t + std::cos(a) * rad;
		float dy = std::cos(a) * t + std::sin(a) * rad;
		vec d(dx, dy * tilt - up);
		float dlen = std::sqrt(dx * dx + dy * dy + up * up);
		d = d * (1.f / dlen);
		float len = rng.f(15.f, 26.f);

		Element e;
		e.kind = Kind::Sprig;
		e.pos = Project(a, u, z);
		e.dir = d * len;
		e.depth = GroundY(a, u) + 0.5f * z;
		e.color = palette[rng.i(0, 5)];
		e.shade = 0.42f + 0.6f * (z / height);
		e.firstNeedle = needles.size();
		vec dirN = d.Normalized();
		for (float s = 0.1f; s <= 1.f; s += 0.11f) {
			vec p = e.pos + e.dir * s;
			float nlen = rng.f(6.f, 9.f) * (1.15f - 0.45f * s);
			for (float sgn : { -1.f, 1.f }) {
				vec nd = Rotated(dirN, sgn * rng.f(0.7f, 1.05f));
				needles.push_back({ p, p + nd * nlen, rng.f(0.75f, 1.25f) });
			}
		}
		// Tip needle
		vec tip = e.pos + e.dir;
		needles.push_back({ tip, tip + dirN * 6.f, 1.2f });
		e.numNeedles = needles.size() - e.firstNeedle;
		elements.push_back(e);
	}

	auto placeOnTop = [&](Kind kind, int count, float margin, float size0, float size1, auto colorFn) {
		for (int n = 0; n < count; n++) {
			float a;
			do { a = rng.f(0, 2 * kPi); } while (NearCandle(a, margin));
			float u = rng.f(-0.6f, 0.6f);
			float z = height * std::sqrt(1 - u * u) * rng.f(0.95f, 1.15f);
			Element e;
			e.kind = kind;
			e.pos = Project(a, u, z);
			e.depth = GroundY(a, u) + 0.5f * z + 4.f;
			e.size = rng.f(size0, size1);
			e.dir = Rotated(vec(0, -1), rng.f(-1.2f, 1.2f));
			e.color = colorFn(n);
			e.shade = 1.f;
			elements.push_back(e);
		}
	};

	// Spread the decorations evenly-ish by placing them in a round-robin over the 4 gaps between candles
	placeOnTop(Kind::Cone, 8, 0.3f, 12.f, 15.f, [](int) { return Col::FromBytes(92, 52, 24); });
	placeOnTop(Kind::Berry, 36, 0.2f, 4.5f, 6.f, [](int) { return Col::FromBytes(190, 18, 24); });
	placeOnTop(Kind::Ball, 10, 0.25f, 8.f, 10.f, [](int n) { return n % 2 ? Col::FromBytes(220, 170, 50) : Col::FromBytes(170, 20, 30); });
	placeOnTop(Kind::Star, 8, 0.25f, 10.f, 13.f, [](int) { return Col::FromBytes(236, 206, 130); });

	std::stable_sort(elements.begin(), elements.end(), [](const Element& x, const Element& y) { return x.depth < y.depth; });
}

void Wreath::DrawShadow() const {
	vec c = center + vec(0, 10);
	float rx = radius, ry = radius * tilt;
	Col dark(0, 0, 0, 0.55f), clear(0, 0, 0, 0.f);
	Batch::EllipseRing(c, rx - halfWidth * 1.6f, ry - halfWidth * 1.6f * tilt, rx - halfWidth * 0.7f, ry - halfWidth * 0.7f * tilt, clear, dark, 64);
	Batch::EllipseRing(c, rx - halfWidth * 0.7f, ry - halfWidth * 0.7f * tilt, rx + halfWidth * 0.8f, ry + halfWidth * 0.8f * tilt, dark, dark, 64);
	Batch::EllipseRing(c, rx + halfWidth * 0.8f, ry + halfWidth * 0.8f * tilt, rx + halfWidth * 1.9f, ry + halfWidth * 1.9f * tilt, dark, clear, 64);
}

void Wreath::Draw(const std::vector<float>& interleaveDepths, const std::function<void(int)>& drawInterleaved) const {
	std::vector<int> order(interleaveDepths.size());
	std::iota(order.begin(), order.end(), 0);
	std::sort(order.begin(), order.end(), [&](int a, int b) { return interleaveDepths[a] < interleaveDepths[b]; });

	size_t next = 0;
	for (const Element& e : elements) {
		while (next < order.size() && interleaveDepths[order[next]] < e.depth) {
			drawInterleaved(order[next++]);
		}
		DrawElement(e);
	}
	while (next < order.size()) {
		drawInterleaved(order[next++]);
	}
}

void Wreath::DrawElement(const Element& e) const {
	switch (e.kind) {
	case Kind::Blob: {
		Col c = Lighting::Apply(e.color, e.pos);
		Batch::Ellipse(e.pos, e.size, e.size * 0.7f, c, c.WithAlpha(0.f), 12);
	} break;
	case Kind::Sprig: {
		const Col factor = Lighting::Factor(e.pos);
		auto lit = [&](const Col& c) { return c * factor; };
		Col base = e.color * e.shade;
		Batch::Line(e.pos, e.pos + e.dir, 1.6f, lit(Col::FromBytes(70, 50, 30) * e.shade));
		for (int i = e.firstNeedle; i < e.firstNeedle + e.numNeedles; i++) {
			const Needle& n = needles[i];
			Col c = lit(base * n.shade);
			Col tipc = lit(base * (n.shade * 1.35f));
			Batch::Taper(n.a, n.b, 2.2f, 0.6f, c, tipc);
		}
	} break;
	case Kind::Berry: {
		Col c = Lighting::Apply(e.color, e.pos, 1.3f);
		Batch::Circle(e.pos, e.size, c * 1.25f, c * 0.6f, 12);
		Batch::Circle(e.pos + vec(-e.size * 0.35f, -e.size * 0.4f), e.size * 0.35f, Lighting::Apply(Col(1, 1, 1, 0.8f), e.pos, 1.5f), Col(1, 1, 1, 0), 8);
	} break;
	case Kind::Cone: {
		float ang = std::atan2(e.dir.y, e.dir.x) + kPi / 2;
		Col c = Lighting::Apply(e.color, e.pos);
		Batch::Ellipse(e.pos, e.size * 0.62f, e.size, c * 0.7f, c * 0.5f, 16, ang);
		// Scales
		Col sc = Lighting::Apply(Col::FromBytes(140, 88, 44), e.pos);
		for (int row = -2; row <= 2; row++) {
			for (int col = -1; col <= 1; col++) {
				float along = row * e.size * 0.36f;
				float across = (col + (row % 2 ? 0.5f : 0.f)) * e.size * 0.38f * (1.f - std::fabs(row) * 0.18f);
				if (std::fabs(across) > e.size * 0.5f) continue;
				vec p = e.pos + Rotated(vec(across, along), ang);
				Batch::Ellipse(p, e.size * 0.2f, e.size * 0.13f, sc, sc * 0.6f, 8, ang);
			}
		}
	} break;
	case Kind::Ball: {
		Col c = Lighting::Apply(e.color, e.pos, 1.4f);
		Batch::Rect(e.pos.x - 2.5f, e.pos.y - e.size - 3, 5, 4, Lighting::Apply(Col::FromBytes(200, 180, 120), e.pos, 1.4f));
		Batch::Circle(e.pos, e.size, c * 1.3f, c * 0.45f, 20);
		float spec = std::min(1.f, 0.3f + Lighting::LocalIntensity(e.pos) * 1.2f);
		Batch::Circle(e.pos + vec(-e.size * 0.35f, -e.size * 0.4f), e.size * 0.4f, Col(1, 0.95f, 0.8f, spec), Col(1, 1, 1, 0), 10);
	} break;
	case Kind::Star: {
		Col c = Lighting::Apply(e.color, e.pos, 1.3f);
		float rot = std::atan2(e.dir.y, e.dir.x);
		for (int i = 0; i < 8; i++) {
			float len = (i % 2 ? 0.55f : 1.f) * e.size;
			vec d = Rotated(vec(len, 0), rot + i * kPi / 4);
			d.y *= 0.8f;
			Batch::Taper(e.pos, e.pos + d, 3.f, 1.f, c, c * 0.8f);
		}
		Batch::Circle(e.pos, 2.5f, c * 0.8f, 8);
	} break;
	}
}
