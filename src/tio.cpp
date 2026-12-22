#include "tio.h"

#include <algorithm>
#include <cmath>

#include "batch.h"

using Batch::Col;
using Batch::Xf;

namespace {
	constexpr float kPi = 3.14159265f;
	Col B(int r, int g, int b, int a = 255) { return Col::FromBytes(r, g, b, a); }
}

void Tio::Update(float dt) {
	time += dt;
	sinceHit += dt;
	relief = std::max(0.f, relief - dt);
}

void Tio::Draw() const {
	Batch::Ellipse(vec(10, 97), 165, 17, Col(0, 0, 0, 0.35f), Col(0, 0, 0, 0), 32);

	float hit = std::max(0.f, 1.f - sinceHit / 0.22f);
	float squash = hit * 0.10f * std::cos(sinceHit * 30.f) + std::sin(time * 2.2f) * 0.008f;
	float shake = strain * std::sin(time * 70.f) * 3.f;
	// Anchored to the floor so it squashes instead of floating
	Xf whole(vec(shake, 95), 0.f, 1.f + squash, 1.f - squash + strain * 0.05f * std::sin(time * 22));

	Col bark = B(134, 88, 52), barkDark = B(84, 50, 32), barkLight = B(166, 114, 70);

	// Front legs
	for (float x : { -92.f, -46.f }) {
		Batch::Line(vec(x + 14, -50), vec(x, 0), 15, barkDark);
		Batch::Circle(vec(x, -1), 7.5f, barkDark);
	}

	// Body: a cylinder that rests on the floor at the back
	const int N = 14;
	for (int i = 0; i < N; i++) {
		float a0 = i / float(N), a1 = (i + 1) / float(N);
		auto shade = [&](float k) { // k: 0 top, 1 bottom
			float l = std::sin(std::min(1.f, k * 1.25f + 0.12f) * kPi);
			return Col::Lerp(barkDark, barkLight, l * 0.85f);
		};
		auto yf = [](float k) { return -std::cos(k * kPi) * 60.f; };
		Batch::Quad(vec(-75, -92 + yf(a0)), vec(128, -68 + yf(a0)), vec(128, -68 + yf(a1)), vec(-75, -92 + yf(a1)), shade(a0), shade(a0), shade(a1), shade(a1));
	}
	Batch::Ellipse(vec(128, -68), 20, 60, bark, barkDark, 28);
	for (int i = 0; i < 9; i++) {
		float y = -44 + i * 11.5f;
		float x = -30 + std::fmod(i * 47.f, 60.f);
		Batch::Line(vec(x, -86 + y), vec(x + 28 + (i * 13) % 22, -83 + y), 3, barkDark.WithAlpha(0.6f));
	}

	// Blanket
	{
		float lift = blanketLift;
		const int cols = 11, rows = 9;
		auto P = [&](float u, float v) {
			float ang = (v * 1.12f - 0.06f) * kPi;
			float x = 8 + u * (146 - lift * 40 * (1 - v));
			float flare = v > 0.7f ? (v - 0.7f) * 26 : 0;
			float y = -84 + u * 18 - std::cos(std::min(ang, kPi * 0.94f)) * (66 + flare * 0.4f) + (v > 0.8f ? std::sin(u * 19 + time * 1.5f) * 3 : 0);
			y -= lift * u * u * 62 * (0.4f + v * 0.6f);
			y = std::min(y, -3.f);
			return vec(x + (v > 0.7f ? u * flare : 0), y);
		};
		for (int j = 0; j < rows; j++) for (int i = 0; i < cols; i++) {
			float u0 = i / float(cols), u1 = (i + 1) / float(cols), v0 = j / float(rows), v1 = (j + 1) / float(rows);
			bool sx = i % 3 == 1, sy = j % 3 == 1;
			Col c = B(200, 36, 46);
			if (sx && sy) c = B(246, 230, 200);
			else if (sx || sy) c = B(122, 24, 44);
			auto l = [&](float v) { return 0.72f + 0.4f * std::sin(std::min(1.f, v * 1.2f + 0.1f) * kPi); };
			Batch::Quad(P(u0, v0), P(u1, v0), P(u1, v1), P(u0, v1), c * l(v0), c * l(v0), c * l(v1), c * l(v1));
		}
		// Fringe
		for (int i = 0; i <= 22; i++) {
			vec p = P(i / 22.f, 1.f);
			Batch::Line(p + vec(0, -2), p + vec(std::sin(i * 2.f) * 2, 8), 3.5f, B(246, 230, 200));
		}
	}

	// Face, on the cut end of the log
	Xf face(vec(-84, -94), std::sin(time * 1.7f) * 0.02f - hit * 0.06f);
	Batch::Circle(vec(0, 0), 67, barkDark, 40);
	Col wood = Col::Lerp(B(240, 204, 150), B(240, 120, 90), strain * 0.75f);
	Batch::Circle(vec(0, 0), 60, wood, wood * 0.94f, 40);
	Batch::ArcLine(vec(0, 0), 52, 0, 2 * kPi, 2, B(200, 150, 95, 130), 40);
	Batch::ArcLine(vec(0, 0), 41, 0.2f, 2 * kPi - 0.7f, 2, B(200, 150, 95, 90), 36);

	Col ink = B(48, 26, 26);
	bool closed = hit > 0.05f || strain > 0.05f;
	bool happy = !closed && relief > 0;
	bool blink = std::fmod(time, 3.4f) < 0.13f;
	for (float s : { -1.f, 1.f }) {
		Batch::Circle(vec(s * 38, 14), 12, B(240, 110, 100, 190), B(240, 110, 100, 0), 18);
		vec e(s * 21, -10);
		if (closed) {
			const vec sq[] = { e + vec(s * 9, -8), e + vec(-s * 6, 0), e + vec(s * 9, 8) };
			Batch::Stroke(sq, 5, ink);
		} else if (happy) {
			Batch::ArcLine(e + vec(0, 5), 10, 1.1f * kPi, 1.9f * kPi, 5, ink);
		} else if (blink) {
			Batch::Line(e + vec(-9, 0), e + vec(9, 0), 4, ink);
		} else {
			Batch::Ellipse(e, 9, 12, ink, 22);
			Batch::Circle(e + vec(3, -5), 3.6f, Col(1, 1, 1), 12);
		}
	}
	// Mouth
	if (strain > 0.05f) {
		Batch::RoundRect(-17, 21, 34, 16, 6, ink);
		Batch::RoundRect(-14, 24, 28, 10, 3, Col(1, 1, 1));
		for (int i = -1; i <= 1; i++) Batch::Line(vec(i * 7.f, 24), vec(i * 7.f, 34), 2, ink);
		Batch::Line(vec(-14, 29), vec(14, 29), 2, ink);
	} else if (hit > 0.05f) {
		Batch::Ellipse(vec(0, 29), 9, 11, ink, 20);
	} else if (happy) {
		const vec grin[] = { vec(-22, 20), vec(22, 20), vec(17, 33), vec(7, 40), vec(-7, 40), vec(-17, 33) };
		Batch::Poly(grin, ink);
		Batch::Ellipse(vec(0, 34), 10, 5, B(230, 90, 90), 16);
	} else {
		Batch::ArcLine(vec(0, 14), 19, 0.15f * kPi, 0.85f * kPi, 5, ink);
	}
	// Nose: a cork
	Batch::Ellipse(vec(0, 7), 9, 8, B(206, 80, 62), B(170, 54, 48), 18);

	// Barretina
	Xf hat(vec(0, -44), std::sin(time * 1.7f + 1) * 0.03f - hit * 0.15f, 1.f, 1.f + hit * 0.15f);
	Col red = B(214, 34, 40), redDark = B(160, 20, 34);
	const vec cap[] = { vec(-46, 2), vec(-44, -26), vec(-28, -50), vec(0, -60), vec(26, -54), vec(44, -30), vec(46, 2) };
	Batch::Poly(cap, red);
	vec prev(10, -46);
	float r = 21;
	for (int i = 1; i <= 9; i++) { // the floppy part
		float k = i / 9.f;
		vec p(10 + 54 * std::sin(k * kPi * 0.62f), -46 + 52 * k * k + std::sin(time * 2.3f + k * 2) * 3 * k);
		Batch::Circle(p, r - k * 7, k > 0.35f ? redDark * (1.25f - 0.2f * k) : red, 20);
		prev = p;
	}
	Batch::RoundRect(-51, -6, 102, 17, 8, B(40, 26, 34), B(24, 16, 24));
}
