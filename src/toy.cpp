#include "toy.h"

#include <algorithm>
#include <cmath>

#include "assets.h"
#include "batch.h"
#include "draw_text.h"
#include "fx.h"

using Batch::Col;
using Batch::Xf;

namespace {
	constexpr float kPi = 3.14159265f;
	Col B(int r, int g, int b, int a = 255) { return Col::FromBytes(r, g, b, a); }
	float Pulse(float since, float len) { return std::max(0.f, 1.f - since / len); }

	void Triangle(float time, float since) {
		float swing = std::sin(time * 2.f) * 0.05f + std::sin(since * 14.f) * 0.18f * Pulse(since, 1.4f);
		for (int i = 0; i < 3; i++) {
			float k = since * 1.4f - i * 0.18f;
			if (k > 0 && k < 1) Batch::ArcLine(vec(0, 15), 55 + k * 75, 0, 2 * kPi, 4, Col(1, 0.85f, 0.4f, (1 - k) * 0.6f), 40);
		}
		Xf xf(vec(0, -90), swing);
		Batch::Line(vec(0, -10), vec(0, 32), 3, B(230, 60, 60));
		const vec shape[] = { vec(48, 148), vec(-78, 148), vec(0, 28), vec(74, 142) };
		Batch::Stroke(shape, 17, B(176, 112, 20));
		Batch::Stroke(shape, 12, B(250, 196, 60));
		const vec shine[] = { vec(-62, 143), vec(-2, 38) };
		Batch::Stroke(shine, 3.5f, B(255, 240, 180));
		// Beater
		float hit = Pulse(since, 0.25f);
		Xf b(vec(98 - hit * 30, 62), 0.5f - hit * 0.5f);
		const vec beater[] = { vec(0, -34), vec(0, 46) };
		Batch::Stroke(beater, 7, B(190, 200, 215));
		Batch::Circle(vec(0, 48), 8, B(230, 60, 60));
	}

	void Counter(int whacks, int pokes, float since) {
		Batch::RoundRect(-68, -98, 136, 196, 16, B(30, 32, 44));
		Batch::RoundRect(-61, -86, 122, 172, 8, B(250, 246, 240), B(235, 230, 226));
		struct Row { const char* name; int n; Col c; };
		const Row rows[] = { { "whacks", whacks + pokes, B(226, 74, 66) }, { "poops", 2, B(150, 98, 52) }, { "bugs", 0, B(66, 160, 96) } };
		for (int i = 0; i < 3; i++) {
			float bump = i == 0 ? Pulse(since, 0.25f) : 0.f;
			float y = -80 + i * 54;
			Batch::RoundRect(-56, y, 112, 49, 9, rows[i].c * (1.f + bump * 0.3f));
			DrawText::Draw(rows[i].name, vec(-48, y + 12), 14, Col(1, 1, 1, 0.9f), false, 0.f);
			DrawText::Number(rows[i].n, vec(8, y + 32), 27 + bump * 10, Col(1, 1, 1), false);
			DrawText::Draw("+", vec(45, y + 25), 24, Col(1, 1, 1, 0.8f), false);
		}
		if (since < 0.7f) DrawText::Draw("+1", vec(80, -60 - since * 60), 30, Col(1, 0.85f, 0.35f, 1 - since / 0.7f));
	}

	void HeatPump(float time, int pokes, float since) {
		float power = 0.45f + 0.55f * Pulse(since, 2.f);
		// Warm air
		for (int i = 0; i < 6; i++) {
			float x = -70 + i * 28.f;
			vec prev(x, 0);
			for (int k = 1; k <= 10; k++) {
				float y = k * 9.5f;
				vec p(x + std::sin(y * 0.09f - time * 7.f + i) * (3 + k * 0.7f), y);
				float a = (1.f - k / 10.5f) * power;
				Batch::Line(prev, p, 6, Col(1.f, 0.5f + 0.02f * k, 0.25f, a));
				prev = p;
			}
		}
		Batch::RoundRect(-98, -72, 196, 72, 14, B(255, 255, 255), B(214, 220, 228));
		Batch::RoundRect(-86, -18, 172, 12, 5, B(80, 88, 104));
		Batch::RoundRect(-84, -12, 168, 6, 3, B(240, 242, 246));
		// Three red diamonds
		for (int i = 0; i < 3; i++) {
			Xf d(vec(-72, -46), i * 2 * kPi / 3);
			const vec dia[] = { vec(0, 0), vec(5, -8), vec(0, -16), vec(-5, -8) };
			Batch::Poly(dia, B(224, 40, 40));
		}
		Batch::RoundRect(24, -60, 62, 34, 7, B(28, 34, 44));
		DrawText::Number(21 + std::min(pokes, 78), vec(48, -43), 25, B(255, 150, 70), false);
		DrawText::Draw("°", vec(71, -41), 25, B(255, 150, 70), false);
		// The part that does not void any warranty
		Batch::RoundRect(-46, -86, 44, 24, 3, B(24, 92, 70));
		Batch::Rect(-40, -81, 16, 13, B(200, 205, 210));
		bool blink = std::fmod(time, since < 1.f ? 0.15f : 1.f) < 0.08f;
		Batch::Circle(vec(-12, -74), 3.5f, blink ? B(90, 190, 255) : B(20, 50, 80), 10);
	}

	void Devices(float time, float since) {
		// Laptop
		Batch::RoundRect(-98, -64, 128, 92, 8, B(58, 64, 78));
		Batch::RoundRect(-91, -57, 114, 76, 3, B(40, 110, 190), B(110, 70, 170));
		const vec base[] = { vec(-98, 28), vec(30, 28), vec(44, 46), vec(-112, 46) };
		Batch::Poly(base, B(150, 158, 172));
		Batch::Rect(-112, 46, 156, 5, B(100, 106, 120));
		Batch::Rect(-91, 13, 114, 6, B(20, 24, 40, 200));
		// Phone
		float ring = Pulse(since, 0.9f);
		{
			Xf p(vec(76, 20), 0.1f + std::sin(time * 60) * 0.09f * ring);
			Batch::RoundRect(-25, -50, 50, 100, 9, B(28, 30, 40));
			Batch::RoundRect(-21, -44, 42, 86, 5, B(70, 200, 140), B(40, 120, 180));
			Batch::ArcLine(vec(0, -6), 11, 0.75f * kPi, 2.25f * kPi, 4, Col(1, 1, 1));
			Batch::Circle(vec(0, 10), 3.5f, Col(1, 1, 1), 10);
		}
		// Packets hopping between the two
		vec from(-20, -66), to(74, -36);
		for (int i = 0; i < 8; i++) {
			float k = std::fmod(i / 8.f + time * (0.3f + ring), 1.f);
			vec p = from + (to - from) * k + vec(0, -std::sin(k * kPi) * 34);
			Batch::Circle(p, 3.5f, Col(1.f, 0.85f, 0.4f, std::sin(k * kPi)), 10);
		}
		if (since < 2.f) {
			float in = std::min(1.f, since * 6.f);
			Batch::RoundRect(-78, -50, 94 * in, 34, 7, B(250, 250, 252));
			if (in >= 1.f) DrawText::Draw("Ping!", vec(-31, -33), 23, B(50, 60, 90), false);
		}
	}

	void Diable(float time, float since) {
		float jump = std::abs(std::sin(since * 9.f)) * 16 * Pulse(since, 1.2f) + std::abs(std::sin(time * 3)) * 4;
		Xf xf(vec(-14, -jump));
		Col red = B(206, 34, 38), dark = B(130, 16, 30), black = B(34, 20, 28);
		// Tail
		vec prev(26, 60);
		for (int i = 1; i <= 10; i++) {
			vec p(26 + i * 4.f, 60 - std::sin(i * 0.45f + time * 3) * 16 - i);
			Batch::Line(prev, p, 5, dark);
			prev = p;
		}
		const vec tip[] = { prev + vec(-7, -6), prev + vec(14, -3), prev + vec(-3, 10) };
		Batch::Poly(tip, dark);
		// Legs, robe, hood
		Batch::Rect(-20, 68, 13, 24, black);
		Batch::Rect(8, 68, 13, 24, black);
		const vec robe[] = { vec(-24, -6), vec(24, -6), vec(42, 76), vec(-42, 76) };
		Batch::Poly(robe, red);
		for (int i = 0; i < 6; i++) {
			const vec flame[] = { vec(-42 + i * 14.f, 77), vec(-35 + i * 14.f, 54), vec(-28 + i * 14.f, 77) };
			Batch::Poly(flame, B(255, 176, 46));
		}
		for (float s : { -1.f, 1.f }) {
			const vec horn[] = { vec(s * 13, -58), vec(s * 30, -62), vec(s * 36, -92) };
			Batch::Poly(horn, B(245, 225, 180));
		}
		Batch::Circle(vec(0, -34), 35, dark, 28);
		Batch::Ellipse(vec(0, -30), 27, 26, B(238, 184, 140), 26);
		for (float s : { -1.f, 1.f }) {
			Batch::Circle(vec(s * 10, -33), 4, black, 12);
			Batch::Line(vec(s * 17, -45), vec(s * 5, -40), 4, black);
		}
		Batch::ArcLine(vec(0, -26), 12, 0.15f * kPi, 0.85f * kPi, 4, black);
		const vec goatee[] = { vec(-6, -7), vec(6, -7), vec(0, 4) };
		Batch::Poly(goatee, black);
		// Pitchfork
		Batch::Line(vec(24, 8), vec(66, 0), 12, red);
		Batch::Line(vec(66, 80), vec(66, -62), 6, B(120, 80, 48));
		const vec fork[] = { vec(50, -86), vec(50, -62), vec(82, -62), vec(82, -86) };
		Batch::Stroke(fork, 5, B(120, 126, 140));
		Batch::Circle(vec(66, 0), 8, B(238, 184, 140));
		// Spinning firework
		Batch::Flush();
		GPU_SetShapeBlendMode(GPU_BLEND_ADD);
		float power = 0.6f + 0.6f * Pulse(since, 1.5f);
		for (int i = 0; i < 26; i++) {
			float a = i * 2.39996f + time * 9.f;
			float len = (16 + 30 * std::abs(std::sin(i * 12.9f + std::floor(time * 24) * 3.7f))) * power;
			vec d(std::cos(a), std::sin(a));
			Batch::Taper(vec(66, -88) + d * 4, vec(66, -88) + d * len, 4, 1, Col(1, 0.85f, 0.4f, 0.9f), Col(1, 0.4f, 0.1f, 0));
		}
		Batch::Circle(vec(66, -88), 42 * power, Col(1, 0.7f, 0.3f, 0.55f), Col(1, 0.4f, 0.1f, 0), 20);
		Batch::Flush();
		GPU_SetShapeBlendMode(GPU_BLEND_NORMAL);
	}

	void Breegull(float time, float since) {
		float jump = std::abs(std::sin(since * 8.f)) * 34 * Pulse(since, 1.2f);
		float flap = since < 1.2f ? std::sin(time * 40) * 0.8f : std::sin(time * 3) * 0.08f;
		Xf xf(vec(0, -jump + std::sin(time * 3) * 2));
		Col red = B(222, 52, 40), deep = B(168, 30, 34), yellow = B(250, 196, 60);
		// Tail feathers
		for (int i = -1; i <= 1; i++) {
			Xf t(vec(-34, 44), 2.2f + i * 0.35f);
			Batch::Ellipse(vec(0, -26), 9, 30, i == 0 ? yellow : deep, 18);
		}
		// Legs
		for (float x : { -10.f, 14.f }) {
			Batch::Line(vec(x, 66), vec(x, 90), 5, yellow);
			const vec foot[] = { vec(x - 7, 92), vec(x, 89), vec(x + 15, 92) };
			Batch::Stroke(foot, 5, yellow);
		}
		// Body, neck and head
		Batch::Ellipse(vec(0, 36), 44, 38, red, red * 0.88f, 30);
		Batch::Ellipse(vec(12, 44), 27, 26, B(250, 214, 150), B(240, 190, 120), 26);
		const vec neck[] = { vec(-6, 26), vec(30, 26), vec(28, -40), vec(2, -40) };
		Batch::Poly(neck, red);
		for (int i = 0; i < 3; i++) { // crest
			Xf c(vec(6, -70), -0.9f + i * 0.5f + std::sin(time * 4 + i) * 0.06f);
			Batch::Ellipse(vec(0, -14), 7, 19, i == 1 ? yellow : red, 16);
		}
		Batch::Circle(vec(15, -50), 27, red, 26);
		// Long beak
		float open = since < 0.8f ? std::abs(std::sin(since * 20)) * 9 : 0.f;
		const vec upper[] = { vec(34, -62), vec(94, -45 - open), vec(36, -44) };
		const vec lower[] = { vec(35, -46), vec(80, -42 + open), vec(33, -36) };
		Batch::Poly(lower, B(206, 140, 36));
		Batch::Poly(upper, yellow);
		bool blink = std::fmod(time, 3.1f) < 0.12f;
		if (blink) Batch::Line(vec(13, -56), vec(30, -56), 4, deep);
		else {
			Batch::Ellipse(vec(22, -57), 9, 11, Col(1, 1, 1), 20);
			Batch::Ellipse(vec(25, -56), 4.5f, 6.5f, B(30, 120, 80), 16);
			Batch::Circle(vec(26, -58), 2, Col(1, 1, 1), 8);
		}
		// Wing
		Xf w(vec(-14, 22), 0.5f + flap);
		Batch::Ellipse(vec(-12, 14), 18, 33, deep, deep * 1.15f, 24, 0.5f);
	}
}

void Toy::Update(float dt) {
	time += dt;
	sincePoke += dt;
}

void Toy::Poke(vec pos, float scale) {
	pokes++;
	sincePoke = 0.f;
	switch (kind) {
		case TRIANGLE: Assets::ding.Play(); break;
		case COUNTER: Assets::plus.Play(); break;
		case HEAT_PUMP: Assets::air.Play(); break;
		case DEVICES: Assets::ping.Play(); break;
		case DIABLE:
			Assets::sparks.Play();
			Fx::Sparks(pos + vec(52, -88) * scale, 70, 420 * std::max(0.6f, scale));
			break;
		case BREEGULL: Assets::squawk.Play(); break;
		case COUNT: break;
	}
}

void Toy::Draw(int whacks) const {
	switch (kind) {
		case TRIANGLE: Triangle(time, sincePoke); break;
		case COUNTER: Counter(whacks, pokes, sincePoke); break;
		case HEAT_PUMP: HeatPump(time, pokes, sincePoke); break;
		case DEVICES: Devices(time, sincePoke); break;
		case DIABLE: Diable(time, sincePoke); break;
		case BREEGULL: Breegull(time, sincePoke); break;
		case COUNT: break;
	}
}

const char* Toy::Title() const {
	static const char* t[] = { "A golden triangle!", "A better counter!", "A heat pump!", "Two paired devices!", "A diable!", "A breegull?!" };
	return t[kind];
}
const char* Toy::Line1() const {
	static const char* t[] = {
		"For the original Triangle Hero.",
		"It counted every whack, and",
		"WiFi mod included, warranty",
		"They found each other on the",
		"Les Corts sends sparks. Please",
		"I was inside the log all along!" };
	return t[kind];
}
const char* Toy::Line2() const {
	static const char* t[] = {
		"Tap it, it's in tune.",
		"yes, it also tracks poops.",
		"not so much. Tap for heat.",
		"first try. A Christmas miracle.",
		"don't light them near the log.",
		"Love, Kazooie" };
	return t[kind];
}
