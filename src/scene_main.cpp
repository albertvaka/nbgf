#include "scene_main.h"

#include <ctime>
#include <cmath>

#include "raw_input.h"
#include "window.h"
#include "window_draw.h"
#include "assets.h"
#include "rand.h"
#include "lighting.h"
#include "batch.h"

using Batch::Col;

namespace {
	constexpr float kPi = 3.14159265f;
	constexpr float kTableY = 430.f;

	// Window on the wall
	constexpr float kWinX = 40.f, kWinY = 112.f, kWinW = 152.f, kWinH = 206.f, kFrame = 12.f;

	// Lighting order goes counter-clockwise seen from above, starting at the front left
	constexpr float kCandleAngles[4] = { kPi * 105 / 180, kPi * 15 / 180, kPi * 285 / 180, kPi * 195 / 180 };

	time_t MakeDate(int year, int month, int day) {
		std::tm t{};
		t.tm_year = year - 1900;
		t.tm_mon = month - 1;
		t.tm_mday = day;
		t.tm_hour = 12;
		return std::mktime(&t);
	}
}

SceneMain::SceneMain()
	: wreath(vec(400, 590))
	, title(Assets::font_30, Assets::font_30_outline)
	, subtitle(Assets::font_16, Assets::font_16_outline)
	, hint(Assets::font_16)
{
	title.SetFillColor(255, 214, 120);
	title.SetOutlineColor(70, 20, 10);
	subtitle.SetFillColor(240, 220, 190);
	subtitle.SetOutlineColor(40, 15, 10);
	hint.SetFillColor(200, 180, 160);
	hint.SetString("Klick: Kerze an/aus   1-4: Advent   R: heute");

	for (int i = 0; i < 4; i++) {
		Candle& c = candles[i];
		vec p = wreath.Project(kCandleAngles[i], 0.f, wreath.height * 0.55f);
		c.base = p;
		c.color = Col::FromBytes(178, 24, 32);
		for (float& ph : c.flickerPhase) ph = Rand::rollf(0, 2 * kPi);
	}

	for (int i = 0; i < 40; i++) {
		stars.push_back(vec(Rand::rollf(kWinX, kWinX + kWinW), Rand::rollf(kWinY, kWinY + kWinH * 0.6f)));
	}
	for (int i = 0; i < 70; i++) {
		flakes.push_back({ vec(Rand::rollf(kWinX, kWinX + kWinW), Rand::rollf(kWinY, kWinY + kWinH)), Rand::rollf(1.f, 2.6f), Rand::rollf(18.f, 45.f), Rand::rollf(0, 6.28f) });
	}
}

void SceneMain::ComputeDate() {
	time_t now = std::time(nullptr);
	std::tm today = *std::localtime(&now);
	int year = today.tm_year + 1900;
	time_t todayNoon = MakeDate(year, today.tm_mon + 1, today.tm_mday);

	// 4th Advent: the last Sunday on or before December 24th
	time_t eve = MakeDate(year, 12, 24);
	std::tm eveTm = *std::localtime(&eve);
	const time_t day = 24 * 60 * 60;
	time_t fourth = eve - eveTm.tm_wday * day;

	adventToday = 0;
	for (int k = 1; k <= 4; k++) {
		time_t sunday = fourth - (4 - k) * 7 * day;
		if (todayNoon >= sunday - day / 2) adventToday = k;
	}
	// January: still Christmas time, keep them all lit
	if (today.tm_mon == 0) adventToday = 4;

	daysToChristmasEve = int(std::lround(double(eve - todayNoon) / day));
}

void SceneMain::SetupCandles(int numLit) {
	for (int i = 0; i < 4; i++) {
		Candle& c = candles[i];
		// Candle i has already burned on (numLit - i - 1) previous Sundays
		int previousBurns = std::max(0, numLit - i - 1);
		c.height = 165.f - previousBurns * 22.f + Rand::rollf(-3.f, 3.f);
		c.drips.clear();
		for (int d = 0; d < previousBurns * 2; d++) {
			float len = Rand::rollf(12.f, 40.f);
			c.drips.push_back({ Rand::rollf(-1.3f, 1.3f), len, len, Rand::rollf(4.f, 7.f) });
		}
		c.poolSize = 0.f;
		if (i < numLit) {
			c.lit = true;
			c.flameSize = 1.f;
		} else {
			c.lit = false;
			c.flameSize = 0.f;
		}
		c.emberTimer = 0.f;
	}
}

void SceneMain::UpdateTexts() {
	int lit = 0;
	for (const Candle& c : candles) lit += c.lit;

	if (daysToChristmasEve < 0 || daysToChristmasEve == 0) {
		title.SetString("Frohe Weihnachten!");
	} else if (lit == 0) {
		title.SetString(adventToday == 0 ? "Bald ist Advent" : "Advent, Advent");
	} else {
		title.SetString(std::to_string(lit) + ". Advent");
	}

	if (daysToChristmasEve > 1) {
		subtitle.SetString("Noch " + std::to_string(daysToChristmasEve) + " Tage bis Heiligabend");
	} else if (daysToChristmasEve == 1) {
		subtitle.SetString("Morgen ist Heiligabend!");
	} else {
		subtitle.SetString("Ein Lichtlein brennt...");
	}
}

void SceneMain::EnterScene() {
	ComputeDate();
	SetupCandles(adventToday);
	UpdateTexts();
	lastMouse = Mouse::GetPositionInWorld();
}

void SceneMain::ExitScene() {
	smoke.puffs.clear();
	smoke.emitters.clear();
}

void SceneMain::Update(float dt) {
	time += dt;

#ifdef _DEBUG
	if (Keyboard::IsKeyJustPressed(SDL_SCANCODE_F5)) {
		ExitScene();
		EnterScene();
		return;
	}
#endif

	bool changed = false;
	const SDL_Scancode numKeys[5] = { SDL_SCANCODE_0, SDL_SCANCODE_1, SDL_SCANCODE_2, SDL_SCANCODE_3, SDL_SCANCODE_4 };
	for (int n = 0; n <= 4; n++) {
		if (Keyboard::IsKeyJustPressed(numKeys[n])) {
			for (int i = 0; i < 4; i++) {
				if (i < n) candles[i].Light();
				else if (candles[i].lit) { candles[i].Extinguish(); smoke.Emit(candles[i].Wick()); }
			}
			changed = true;
		}
	}
	if (Keyboard::IsKeyJustPressed(SDL_SCANCODE_R)) {
		ComputeDate();
		SetupCandles(adventToday);
		changed = true;
	}

	vec mouse = Mouse::GetPositionInWorld();
	vec mouseVel = dt > 0 ? (mouse - lastMouse) / dt : vec(0, 0);
	lastMouse = mouse;

	if (Mouse::IsJustPressed()) {
		// Front-most candle first
		int best = -1;
		for (int i = 0; i < 4; i++) {
			if (candles[i].Contains(mouse) && (best < 0 || candles[i].base.y > candles[best].base.y)) best = i;
		}
		if (best >= 0) {
			Candle& c = candles[best];
			if (c.lit) {
				c.Extinguish();
				smoke.Emit(c.Wick());
			} else {
				c.Light();
			}
			changed = true;
			hintAlpha = std::min(hintAlpha, 0.99f);
		}
	}
	if (hintAlpha < 1.f) hintAlpha = std::max(0.25f, hintAlpha - dt * 0.3f);

	Lighting::lights.clear();
	for (Candle& c : candles) {
		bool wasLit = c.lit;
		vec d = mouse - c.FlameCenter();
		float dist2 = d.x * d.x + d.y * d.y;
		vec wind = mouseVel * (0.02f / (1.f + dist2 / (60.f * 60.f)));
		c.Update(dt, wind);
		// Swiping really fast right through the flame blows it out
		if (c.lit && dist2 < 25.f * 25.f && mouseVel.Length() > 3000.f) {
			c.Extinguish();
		}
		if (wasLit && !c.lit) {
			smoke.Emit(c.Wick());
			changed = true;
		}
		if (c.LightIntensity() > 0.f) {
			Lighting::lights.push_back({ c.FlameCenter(), c.LightIntensity() });
		}
	}
	Lighting::ambient = 0.34f;

	smoke.Update(dt);

	for (Flake& f : flakes) {
		f.pos.y += f.speed * dt;
		f.pos.x += std::sin(time * 0.9f + f.phase) * 10.f * dt;
		if (f.pos.x < kWinX + f.r) f.pos.x += kWinW - 2 * f.r;
		if (f.pos.x > kWinX + kWinW - f.r) f.pos.x -= kWinW - 2 * f.r;
		if (f.pos.y > kWinY + kWinH) {
			f.pos.y = kWinY - 2;
			f.pos.x = Rand::rollf(kWinX, kWinX + kWinW);
		}
	}

	if (changed) UpdateTexts();
}

void SceneMain::DrawWindow() const {
	const float x0 = kWinX, y0 = kWinY, x1 = kWinX + kWinW, y1 = kWinY + kWinH;
	const float midX = (x0 + x1) / 2, midY = y0 + kWinH * 0.42f;

	// Night sky and the snowy roofs outside
	Batch::Rect(x0, y0, kWinW, kWinH, Col::FromBytes(10, 16, 44), Col::FromBytes(38, 52, 96));
	for (const vec& s : stars) {
		float tw = 0.5f + 0.5f * std::sin(time * 2.f + s.x * 0.37f);
		Batch::Circle(s, 1.1f, Col(1, 1, 0.9f, 0.4f + 0.5f * tw), 6);
	}
	vec moon(x0 + kWinW * 0.72f, y0 + 48);
	Batch::Circle(moon, 40, Col(0.8f, 0.85f, 1.f, 0.18f), Col(0.6f, 0.7f, 1.f, 0.f), 24);
	Batch::Circle(moon, 15, Col::FromBytes(250, 246, 220), Col::FromBytes(225, 220, 190), 24);
	Batch::Circle(moon + vec(-4, -3), 3, Col::FromBytes(215, 210, 185), 10);
	Batch::Circle(moon + vec(5, 4), 2.2f, Col::FromBytes(215, 210, 185), 10);

	// Houses with lit windows
	Col house = Col::FromBytes(22, 22, 40);
	Col snow = Col::FromBytes(200, 210, 235);
	struct H { float x, w, h; };
	const H houses[] = { { 0, 46, 60 }, { 40, 40, 82 }, { 76, 46, 54 }, { 116, 36, 72 } };
	for (const H& h : houses) {
		float hx = x0 + h.x, hy = y1 - h.h;
		Batch::Rect(hx, hy, h.w, h.h, house);
		Batch::Quad(vec(hx - 4, hy), vec(hx + h.w / 2, hy - 26), vec(hx + h.w / 2, hy - 26), vec(hx + h.w + 4, hy), house);
		Batch::Line(vec(hx - 4, hy), vec(hx + h.w / 2, hy - 26), 4, snow);
		Batch::Line(vec(hx + h.w / 2, hy - 26), vec(hx + h.w + 4, hy), 4, snow);
		for (float wy = hy + 12; wy < y1 - 16; wy += 22) {
			for (float wx = hx + 9; wx < hx + h.w - 12; wx += 18) {
				bool on = (int(wx * 7 + wy * 3) % 3) != 0;
				if (on) Batch::Rect(wx, wy, 8, 10, Col::FromBytes(255, 200, 110), Col::FromBytes(230, 150, 70));
			}
		}
	}
	Batch::Rect(x0, y1 - 10, kWinW, 10, snow * 0.9f, snow);

	// Falling snow
	for (const Flake& f : flakes) {
		Batch::Circle(f.pos, f.r, Col(1, 1, 1, 0.9f), Col(1, 1, 1, 0.3f), 8);
	}

	// Frame and mullions
	Col wood = Col::FromBytes(120, 82, 52);
	auto litWood = [&](float x, float y, float s) { return Lighting::Apply(wood * s, vec(x, y)); };
	auto bar = [&](float bx, float by, float bw, float bh, float s) {
		Batch::Quad(vec(bx, by), vec(bx + bw, by), vec(bx + bw, by + bh), vec(bx, by + bh),
			litWood(bx, by, s), litWood(bx + bw, by, s), litWood(bx + bw, by + bh, s), litWood(bx, by + bh, s));
	};
	bar(x0 - kFrame, y0 - kFrame, kWinW + 2 * kFrame, kFrame, 1.1f);
	bar(x0 - kFrame, y1, kWinW + 2 * kFrame, kFrame, 0.8f);
	bar(x0 - kFrame, y0, kFrame, kWinH, 0.9f);
	bar(x1, y0, kFrame, kWinH, 0.9f);
	bar(midX - 4, y0, 8, kWinH, 1.f);
	bar(x0, midY - 4, kWinW, 8, 1.f);
	// Sill
	bar(x0 - kFrame - 10, y1 + kFrame, kWinW + 2 * kFrame + 20, 12, 1.2f);
	bar(x0 - kFrame - 6, y1 + kFrame + 12, kWinW + 2 * kFrame + 12, 6, 0.6f);

	// Snow piled in the corners of the panes
	for (float px : { x0, midX + 4 }) {
		float w = kWinW / 2 - 4;
		Batch::Ellipse(vec(px + w / 2, y1 + 1), w / 2, 6, Col::FromBytes(235, 240, 255), Col::FromBytes(200, 210, 240), 20);
		Batch::Ellipse(vec(px + w / 2, midY - 3), w / 2.2f, 3.5f, Col::FromBytes(235, 240, 255), Col::FromBytes(200, 210, 240), 20);
	}

	// Reflections of the candles on the glass
	for (const Lighting::Light& l : Lighting::lights) {
		vec p(x0 + (l.pos.x / 800.f) * kWinW * 0.8f + 15, y0 + kWinH * 0.65f + (l.pos.y - 300) * 0.12f);
		Batch::Circle(p, 6.f, Col(1.f, 0.75f, 0.35f, 0.3f * l.intensity), Col(1.f, 0.6f, 0.2f, 0.f), 10);
	}
}

void SceneMain::DrawRoom() const {
	// Wall, with a subtle striped wallpaper, lit per vertex
	const int cols = 32, rows = 12;
	const float cw = 800.f / cols, rh = kTableY / rows;
	for (int i = 0; i < cols; i++) {
		Col wall = (i % 2) ? Col::FromBytes(104, 60, 52) : Col::FromBytes(96, 55, 48);
		for (int j = 0; j < rows; j++) {
			float x = i * cw, y = j * rh;
			vec a(x, y), b(x + cw, y), c(x + cw, y + rh), d(x, y + rh);
			float va = 0.75f + 0.25f * (y / kTableY), vc = 0.75f + 0.25f * ((y + rh) / kTableY);
			Batch::Quad(a, b, c, d, Lighting::Apply(wall * va, a), Lighting::Apply(wall * va, b), Lighting::Apply(wall * vc, c), Lighting::Apply(wall * vc, d));
		}
	}

	DrawWindow();

	// Table top, with wood grain
	const int tcols = 20, trows = 16;
	const float tw = 800.f / tcols, th = (800.f - kTableY) / trows;
	for (int j = 0; j < trows; j++) {
		float y = kTableY + j * th;
		float grain = 0.88f + 0.12f * std::sin(j * 1.7f) * std::sin(j * 0.6f + 1.f);
		Col wood = Col::FromBytes(118, 70, 40) * grain;
		for (int i = 0; i < tcols; i++) {
			float x = i * tw;
			vec a(x, y), b(x + tw, y), c(x + tw, y + th), d(x, y + th);
			Batch::Quad(a, b, c, d, Lighting::Apply(wood, a), Lighting::Apply(wood, b), Lighting::Apply(wood, c), Lighting::Apply(wood, d));
		}
	}
	for (int k = 0; k < 14; k++) {
		float y = kTableY + 14 + k * 26.f + std::sin(k * 2.3f) * 6.f;
		for (int i = 0; i < 40; i++) {
			float xa = i * 20.f, xb = xa + 20.f;
			vec a(xa, y + std::sin(xa * 0.013f + k) * 3.f), b(xb, y + std::sin(xb * 0.013f + k) * 3.f);
			Batch::Line(a, b, 1.5f, Lighting::Apply(Col::FromBytes(70, 38, 20, 150), a));
		}
	}
	// Table edge, where it meets the wall
	Batch::Rect(0, kTableY - 3, 800, 6, Lighting::Apply(Col::FromBytes(150, 95, 55), vec(400, kTableY), 1.2f), Lighting::Apply(Col::FromBytes(70, 40, 22), vec(400, kTableY)));
}

void SceneMain::Draw() {
	Window::Clear(0, 0, 0);

	DrawRoom();
	wreath.DrawShadow();

	std::vector<float> depths;
	for (const Candle& c : candles) depths.push_back(c.base.y + wreath.height * 0.3f);
	wreath.Draw(depths, [&](int i) { candles[i].Draw(); });

	smoke.Draw();

	Batch::Flush();
	GPU_SetShapeBlendMode(GPU_BLEND_ADD);
	for (const Candle& c : candles) c.DrawGlow();
	Batch::Flush();
	GPU_SetShapeBlendMode(GPU_BLEND_NORMAL);

	// Vignette
	Col clear(0, 0, 0, 0), dark(0, 0, 0, 0.55f);
	Batch::EllipseRing(vec(400, 430), 380, 380, 760, 760, clear, dark, 48);
	Batch::Flush();

	Window::Draw(title, vec(400, 34))
		.withOrigin(title.Size().x / 2, 0);
	Window::Draw(subtitle, vec(400, 80))
		.withOrigin(subtitle.Size().x / 2, 0)
		.withScale(0.75f);
	Window::Draw(hint, vec(400, 772))
		.withOrigin(hint.Size().x / 2, 0)
		.withColor(255, 255, 255, uint8_t(255 * hintAlpha))
		.withScale(0.75f);
}
