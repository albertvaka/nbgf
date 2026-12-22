#include "scene_main.h"

#include <algorithm>
#include <cmath>

#include <SDL.h>

#include "assets.h"
#include "batch.h"
#include "camera.h"
#include "draw_text.h"
#include "fx.h"
#include "rand.h"
#include "raw_input.h"
#include "window.h"

using Batch::Col;
using Batch::Xf;

// World coordinates: x=0 is the center of the screen and y goes from 0 to 800 (or a bit more in
// very narrow screens). Everything important is within x=-180..180, so it fits a phone in portrait.

namespace {
	constexpr float kPi = 3.14159265f;
	constexpr float kMinWidth = 360.f;
	constexpr float kFloorY = 520.f;
	constexpr float kShelfY = 330.f;
	constexpr float kLaneY = 712.f;
	constexpr float kTargetX = -118.f;
	constexpr float kLanePxPerBeat = 92.f;
	constexpr float kButtonY = 722.f;
	constexpr vec kTioPos(-6, 495);
	constexpr vec kGiftPos(0, 335);

	constexpr float kBpm[3] = { 104, 116, 126 }; // Keep in sync with asset_src/make_sounds.py
	constexpr int kBeatsPerLoop = 24;
	constexpr int kCountIn = 4;

	Col B(int r, int g, int b, int a = 255) { return Col::FromBytes(r, g, b, a); }
	float Smooth(float k) { k = std::clamp(k, 0.f, 1.f); return k * k * (3 - 2 * k); }
	float BackOut(float k) { k = std::clamp(k, 0.f, 1.f) - 1; return 1 + 2.7f * k * k * k + 1.7f * k * k; }

	struct Syllable { const char* text; float beat; };
	struct Line { std::vector<Syllable> syllables; };
	// Traditional
	const Line kLyrics[6] = {
		{ { { "Ca", 0 }, { "ga ", .5 }, { "ti", 1 }, { "ó,", 2 } } },
		{ { { "a", 0 }, { "met", .5 }, { "lles ", 1 }, { "i ", 1.5 }, { "tor", 2 }, { "ró,", 2.5 } } },
		{ { { "no ", 0 }, { "ca", .5 }, { "guis a", 1 }, { "ren", 1.5 }, { "ga", 2 }, { "des,", 2.5 } } },
		{ { { "que ", 0 }, { "són ", .5 }, { "mas", 1 }, { "sa ", 1.5 }, { "sa", 2 }, { "la", 2.5 }, { "des,", 3 } } },
		{ { { "ca", 0 }, { "ga ", .5 }, { "tor", 1 }, { "rons,", 2 } } },
		{ { { "que ", 0 }, { "són ", .5 }, { "més ", 1 }, { "bons!", 2 } } },
	};

	// Beats to whack in each bar, one pattern per round
	const std::vector<float> kPatterns[Toy::COUNT] = {
		{ 0, 1, 2 },
		{ 0, 1, 2, 3 },
		{ 0, 1, 1.5, 2 },
		{ 0, 0.5, 1, 2, 3 },
		{ 0, 1, 2, 2.5, 3 },
		{ 0, 0.5, 1, 2, 2.5, 3 },
	};
	constexpr float kEffortNeeded[Toy::COUNT] = { 14, 19, 21, 25, 27, 32 };

	// Taps come from an event watch and not from the Mouse state: it can miss a quick tap that starts
	// and ends within a frame, and it ignores the second finger.
	struct RawTap { float x, y; };
	std::vector<RawTap> rawTaps; // in 0..1 window coordinates
	int WatchTaps(void*, SDL_Event* e) {
		if (e->type == SDL_FINGERDOWN) {
			rawTaps.push_back({ e->tfinger.x, e->tfinger.y });
		} else if (e->type == SDL_MOUSEBUTTONDOWN && e->button.which != SDL_TOUCH_MOUSEID && e->button.button == SDL_BUTTON_LEFT) {
			int w, h;
			SDL_GetWindowSize(Window::window, &w, &h);
			rawTaps.push_back({ e->button.x / float(w), e->button.y / float(h) });
		}
		return 1;
	}
}

SceneMain::SceneMain() {
	SDL_AddEventWatch(WatchTaps, nullptr);
	for (int i = 0; i < 80; i++) {
		flakes.push_back({ vec(Rand::rollf(0, 1), Rand::rollf(0, 1)), Rand::rollf(1.2f, 3.2f), Rand::rollf(0.08f, 0.2f), Rand::rollf(0, 6.28f) });
	}
}

SceneMain::~SceneMain() {
	SDL_DelEventWatch(WatchTaps, nullptr);
}

void SceneMain::EnterScene() {
	for (int i = 0; i < Toy::COUNT; i++) {
		toys[i] = Toy();
		toys[i].kind = Toy::Kind(i);
	}
	round = toysOnShelf = 0;
	whacks = combo = bestCombo = 0;
	effort = effortShown = 0;
	tio = Tio();
	lastFrameTicks = SDL_GetTicks();
	rawTaps.clear();
	SetState(State::TITLE);
}

void SceneMain::ExitScene() {
	StopSong();
	Fx::particles.clear();
}

void SceneMain::SetState(State s) {
	state = s;
	stateTime = 0.f;
}

// ---------------------------------------------------------------- Song

void SceneMain::StartSong() {
	StopSong();
	songStarted = false;
	lastCountIn = -kCountIn - 1;
	songStartTicks = SDL_GetTicks() + (unsigned int)(kCountIn * 60000.f / kBpm[round / 2]) + 250;
	notes.clear();
	barsQueued = 0;
	combo = 0;
}

void SceneMain::StopSong() {
	Sound::Stop(songChannel);
	songChannel = -1;
}

double SceneMain::SongBeat() const {
	return (double(SDL_GetTicks()) - double(songStartTicks)) / 1000.0 * kBpm[round / 2] / 60.0;
}

void SceneMain::QueueNotes(double beat) {
	while (barsQueued * 4 < beat + 6) {
		for (float b : kPatterns[round]) notes.push_back({ barsQueued * 4.0 + b });
		barsQueued++;
	}
	std::erase_if(notes, [&](const Note& n) { return n.beat < beat - 3; });
}

void SceneMain::Whack() {
	whacks++;
	sinceTap = 0.f;
	tio.sinceHit = 0.f;
	Assets::whack.Play();
	vec at = kTioPos + vec(52 + Rand::rollf(-8, 8), -62);
	Fx::Splinters(at, 5);

	const double secsPerBeat = 60.0 / kBpm[round / 2];
	const double beat = SongBeat() - latency / secsPerBeat;
	Note* best = nullptr;
	for (Note& n : notes) {
		if (!n.hit && (!best || std::abs(n.beat - beat) < std::abs(best->beat - beat))) best = &n;
	}
	double err = best ? (beat - best->beat) * secsPerBeat : 1000.0;
	float gain = 0.12f;
	if (std::abs(err) < 0.17) {
		best->hit = true;
		combo++;
		bestCombo = std::max(bestCombo, combo);
		latency = std::clamp(latency + err * 0.08, -0.05, 0.25);
		if (std::abs(err) < 0.075) {
			verdict = "Perfect!";
			verdictLevel = 2;
			gain = 1.f;
			Assets::perfect.Play();
			Fx::Sparks(vec(kTargetX, kLaneY), 14, 260);
		} else {
			verdict = err < 0 ? "Early" : "Late";
			verdictLevel = 1;
			gain = 0.7f;
		}
	} else {
		combo = 0;
		verdict = "Off beat";
		verdictLevel = 0;
	}
	sinceVerdict = 0.f;
	effort = std::min(1.f, effort + gain / kEffortNeeded[round]);
}

// ---------------------------------------------------------------- Update

vec SceneMain::FinaleSlot(int i) const {
	return vec((i % 3 - 1) * 114.f, 232.f + (i / 3) * 118.f);
}

bool SceneMain::NextButtonVisible() const {
	return (state == State::OPEN && stateTime > 1.2f) || (state == State::FINALE && stateTime > 2.5f);
}

void SceneMain::Tap(vec pos) {
	const bool onButton = NextButtonVisible() && std::abs(pos.x) < 125 && std::abs(pos.y - kButtonY) < 48;
	switch (state) {
		case State::TITLE:
			if (stateTime < 0.3f) break;
			Assets::pop.Play();
			SetState(State::SINGING);
			StartSong();
			break;
		case State::SINGING:
			Whack();
			break;
		case State::PUSHING:
		case State::POOPING:
			break;
		case State::WRAPPED:
			if (stateTime < 0.2f) break;
			wrapHits++;
			sinceWrapHit = 0.f;
			Assets::rip.Play();
			Fx::Confetti(kGiftPos, 10, 250);
			if (wrapHits >= 3) {
				Assets::tada.Play();
				Fx::Confetti(kGiftPos, 90, 620);
				SetState(State::OPEN);
			}
			break;
		case State::OPEN:
			if (onButton) {
				Assets::pop.Play();
				toysOnShelf = round + 1;
				if (round + 1 == Toy::COUNT) {
					Assets::tada.Play();
					SetState(State::FINALE);
				} else {
					round++;
					effort = effortShown = 0;
					SetState(State::SINGING);
					StartSong();
				}
			} else if (stateTime > 0.4f && pos.y < 520) {
				toys[round].Poke(kGiftPos, 1.25f);
			}
			break;
		case State::FINALE:
			if (onButton) {
				ExitScene();
				EnterScene();
				break;
			}
			for (int i = 0; i < Toy::COUNT; i++) {
				vec d = pos - FinaleSlot(i);
				if (std::abs(d.x) < 56 && std::abs(d.y) < 58) {
					toys[i].Poke(FinaleSlot(i), 0.5f);
					return;
				}
			}
			if (std::abs(pos.x) < 150 && std::abs(pos.y - kTioPos.y) < 90) {
				tio.sinceHit = 0;
				tio.relief = 100;
				whacks++;
				Assets::fart[Rand::roll(3)].Play();
				Fx::Puff(kTioPos + vec(140, 40), 8);
			} else {
				static const Col cols[] = { Col(1, 0.4f, 0.35f), Col(1, 0.8f, 0.35f), Col(0.4f, 1, 0.55f), Col(0.5f, 0.7f, 1) };
				Assets::sparks.Play();
				Fx::Sparks(pos, 70, 380, cols[Rand::roll(4)]);
			}
			break;
	}
}

void SceneMain::Update(float dt) {
	// Fit at least kMinWidth units horizontally, centered at x=0
	float zoom = std::min(1.f, Window::GAME_WIDTH / kMinWidth);
	Camera::SetZoom(zoom);
	Camera::SetCenter(0, 400);

	time += dt;
	stateTime += dt;
	sinceVerdict += dt;
	sinceTap += dt;
	sinceWrapHit += dt;

	// If the tab was in the background the song is not where we think, so count in again
	unsigned int ticks = SDL_GetTicks();
	if (ticks - lastFrameTicks > 700 && state == State::SINGING) StartSong();
	lastFrameTicks = ticks;

	std::vector<RawTap> taps;
	taps.swap(rawTaps);
	if (Keyboard::IsKeyJustPressed(SDL_SCANCODE_SPACE)) taps.push_back({ 0.5f, (NextButtonVisible() ? kButtonY : kGiftPos.y) / 800.f });
	for (const RawTap& t : taps) {
		Tap(Camera::ScreenToWorld(vec(t.x * Window::GAME_WIDTH, t.y * Window::GAME_HEIGHT)));
	}

	tio.Update(dt);
	for (Toy& t : toys) t.Update(dt);
	Fx::Update(dt);
	for (Flake& f : flakes) {
		f.pos.y += f.speed * dt;
		f.pos.x += std::sin(time * 0.8f + f.phase) * 0.02f * dt;
		if (f.pos.y > 1) f.pos = vec(Rand::rollf(0, 1), 0);
	}
	effortShown += (effort - effortShown) * std::min(1.f, dt * 12);

	tio.strain = 0;
	tio.blanketLift = 0;

	switch (state) {
		case State::SINGING: {
			double beat = SongBeat();
			int whole = int(std::floor(beat));
			if (!songStarted) {
				if (whole > lastCountIn && whole >= -kCountIn && whole < 0) Assets::tick.Play();
				lastCountIn = std::max(lastCountIn, whole);
				if (beat >= 0) {
					songStarted = true;
					songStartTicks = SDL_GetTicks();
					songChannel = Assets::song[round / 2].PlayInLoop();
				}
			}
			QueueNotes(beat);
			double late = 0.17 * kBpm[round / 2] / 60.0;
			double judged = beat - latency * kBpm[round / 2] / 60.0;
			for (Note& n : notes) {
				if (!n.hit && !n.missed && n.beat < judged - late) {
					n.missed = true;
					combo = 0;
				}
			}
			if (effort >= 1.f && sinceTap > 0.12f) {
				StopSong();
				Assets::strain.Play();
				SetState(State::PUSHING);
			}
			break;
		}
		case State::PUSHING:
			tio.strain = Smooth(stateTime / 0.8f);
			if (stateTime > 1.5f) {
				Assets::fart[round % 3].Play();
				Fx::Puff(kTioPos + vec(135, 45), 16);
				tio.relief = 6.f;
				wrapHits = 0;
				SetState(State::POOPING);
			}
			break;
		case State::POOPING:
			tio.blanketLift = std::sin(std::min(1.f, stateTime / 0.7f) * kPi);
			if (stateTime > 1.25f) SetState(State::WRAPPED);
			break;
		case State::OPEN:
			tio.relief = std::max(tio.relief, 0.1f);
			break;
		case State::FINALE:
			tio.relief = std::max(tio.relief, 0.1f);
			if (stateTime < 6.f && Rand::PercentChance(int(260 * dt))) {
				Fx::Confetti(vec(Rand::rollf(-180, 180), 20), 8, 160);
			}
			break;
		default:
			break;
	}
}

// ---------------------------------------------------------------- Draw

void SceneMain::DrawRoom() const {
	const BoxBounds v = Camera::Bounds();
	const float l = v.Left() - 5, w = v.width + 10, top = v.Top() - 5, bottom = v.Bottom() + 5;

	Batch::Rect(l, top, w, kFloorY - top, B(58, 30, 58), B(128, 62, 66));
	for (float x = std::floor(l / 48) * 48 + 24; x < l + w; x += 48) {
		Batch::Rect(x - 12, top, 24, kFloorY - top, Col(1, 0.8f, 0.7f, 0.035f));
	}

	// Window with a view
	const float wx = -166, wy = 66, ww = 332, wh = 168;
	Batch::RoundRect(wx - 11, wy - 11, ww + 22, wh + 22, 8, B(136, 86, 54), B(104, 62, 42));
	Batch::Rect(wx, wy, ww, wh, B(12, 18, 52), B(66, 66, 122));
	for (int i = 0; i < 26; i++) {
		float sx = wx + std::fmod(i * 73.7f, ww - 6) + 3, sy = wy + 4 + std::fmod(i * 41.3f, 84.f);
		Batch::Circle(vec(sx, sy), 1.2f, Col(1, 1, 0.9f, 0.35f + 0.35f * std::sin(time * 2 + i)), 6);
	}
	const float ground = wy + wh;
	Col far = B(38, 40, 84), near = B(24, 24, 54), lit = B(255, 206, 120);
	// Tibidabo on the left
	const vec hill[] = { vec(wx, ground), vec(wx, ground - 46), vec(wx + 40, ground - 66), vec(wx + 84, ground - 58), vec(wx + 170, ground - 24), vec(wx + 210, ground) };
	Batch::Poly(hill, far);
	Batch::Rect(wx + 48, ground - 82, 14, 20, far);
	const vec spire[] = { vec(wx + 50, ground - 80), vec(wx + 60, ground - 80), vec(wx + 55, ground - 98) };
	Batch::Poly(spire, far);
	// Sagrada Familia
	const float sf = 38;
	const float tx[] = { -30, -15, 0, 15, 30 }, th[] = { 66, 84, 108, 84, 66 };
	for (int i = 0; i < 5; i++) {
		float cx = sf + tx[i], r = i == 2 ? 9 : 6.5f;
		const vec tower[] = { vec(cx - r, ground), vec(cx - r * 0.85f, ground - th[i] * 0.55f), vec(cx - 1.2f, ground - th[i]), vec(cx + 1.2f, ground - th[i]), vec(cx + r * 0.85f, ground - th[i] * 0.55f), vec(cx + r, ground) };
		Batch::Poly(tower, near);
		for (int k = 0; k < 4; k++) Batch::Rect(cx - 1.2f, ground - 20 - k * 9.f, 2.4f, 5, lit.WithAlpha(0.75f));
	}
	Batch::Circle(vec(sf, ground - 110), 7, Col(1, 0.95f, 0.7f, 0.7f), Col(1, 0.95f, 0.7f, 0), 12);
	// Torre Glories
	Batch::Rect(116, ground - 48, 22, 48, B(70, 50, 120));
	Batch::Ellipse(vec(127, ground - 48), 11, 24, B(70, 50, 120), 22);
	for (int k = 0; k < 6; k++) Batch::Rect(119 + (k % 3) * 6, ground - 58 + k * 9.f, 3, 4, k % 2 ? B(255, 90, 120) : B(100, 170, 255));
	// Eixample rooftops
	for (int i = 0; i < 12; i++) {
		float bx = wx + i * 28, bh = 16 + std::fmod(i * 17.f, 13.f);
		float bw = std::min(27.f, wx + ww - bx);
		Batch::Rect(bx, ground - bh, bw, bh, near * 0.85f);
		Batch::Rect(bx, ground - bh - 2, bw, 3, B(205, 214, 240));
		for (int k = 0; k < 3; k++) if ((i * 3 + k * 5) % 4) Batch::Rect(bx + 5 + k * 7, ground - bh + 5, 4, 5, lit);
	}
	for (const Flake& f : flakes) {
		float x = wx + std::clamp(f.pos.x, 0.f, 1.f) * ww;
		Batch::Circle(vec(x, wy + f.pos.y * wh), f.r * 0.8f, Col(1, 1, 1, 0.85f), 8);
	}
	Batch::RoundRect(wx - 18, ground + 6, ww + 36, 11, 4, B(166, 108, 68), B(110, 66, 44));

	// Garland of lights, all the way across
	const float gy = 26;
	auto garland = [&](float x) { return gy + 13 * std::abs(std::sin(x / 90.f * kPi)); };
	for (float x = std::floor(l / 15) * 15; x < l + w; x += 15) {
		Batch::Line(vec(x, garland(x)), vec(x + 15, garland(x + 15)), 5, B(36, 92, 58));
	}
	const Col bulbs[] = { B(255, 86, 80), B(255, 206, 84), B(96, 214, 130), B(110, 176, 255) };
	int first = int(std::floor(l / 30));
	for (int i = first; i * 30 < l + w; i++) {
		vec p(i * 30.f + 7, garland(i * 30.f + 7) + 8);
		int c = ((i % 4) + 4) % 4;
		float on = 0.55f + 0.45f * std::sin(time * 3 + c * 1.6f);
		Batch::Circle(p, 17, bulbs[c].WithAlpha(0.4f * on), bulbs[c].WithAlpha(0), 14);
		Batch::Ellipse(p, 4.5f, 6.5f, bulbs[c] * (0.6f + 0.4f * on), 12);
	}

	// Trees for the wide screens
	if (v.width > 640) {
		for (float s : { -1.f, 1.f }) {
			float x = s * std::min(v.width / 2 - 100, 330.f);
			Batch::Rect(x - 12, 490, 24, 60, B(96, 58, 38));
			for (int i = 0; i < 4; i++) {
				float hw = 104 - i * 22, y = 500 - i * 66;
				const vec tri[] = { vec(x - hw, y), vec(x + hw, y), vec(x, y - 112) };
				Batch::Poly(tri, B(30, 104 + i * 12, 68));
				for (int k = -2; k <= 2; k++) {
					Batch::Circle(vec(x + k * hw * 0.38f, y - 8 - (2 - std::abs(k)) * 5), 7, bulbs[(k + 2 + i) % 4], 14);
				}
			}
			for (int i = 0; i < 5; i++) {
				Xf star(vec(x, 188), i * 2 * kPi / 5);
				const vec ray[] = { vec(-7, 0), vec(7, 0), vec(0, -26) };
				Batch::Poly(ray, B(255, 214, 90));
			}
		}
	}

	// Floor
	Batch::Rect(l, kFloorY, w, bottom - kFloorY, B(112, 66, 44), B(60, 32, 30));
	Batch::Rect(l, kFloorY - 9, w, 11, B(160, 100, 64), B(96, 56, 40));
	for (int i = 1; i < 6; i++) {
		float y = kFloorY + i * i * 9.f + 8;
		Batch::Rect(l, y, w, 2.5f, B(50, 26, 24, 130));
	}
	// Rug
	Batch::Ellipse(vec(0, 594), 176, 34, B(44, 92, 84), 44);
	Batch::Ellipse(vec(0, 593), 162, 29, B(236, 214, 166), 44);
	Batch::Ellipse(vec(0, 592), 154, 26, B(58, 116, 102), 44);
}

void SceneMain::DrawShelf() const {
	Batch::RoundRect(-172, kShelfY, 344, 10, 4, B(176, 116, 72), B(112, 68, 46));
	for (float x : { -140.f, 140.f }) Batch::Line(vec(x, kShelfY + 10), vec(x, kShelfY + 22), 7, B(104, 62, 42));
	for (int i = 0; i < Toy::COUNT; i++) {
		float x = (i - 2.5f) * 56;
		if (i < toysOnShelf) {
			Xf xf(vec(x, kShelfY - 25), 0, 0.25f, 0.25f);
			toys[i].Draw(whacks);
		} else {
			DrawText::Draw("?", vec(x, kShelfY - 20), 26, Col(1, 0.85f, 0.7f, 0.22f), false);
		}
	}
	// Effort bar
	const float y = 361, w = 270;
	float glow = effortShown > 0.85f ? 0.5f + 0.5f * std::sin(time * 16) : 0.f;
	Batch::RoundRect(-w / 2 - 4, y - 4, w + 8, 22, 11, B(38, 16, 30));
	if (effortShown > 0.01f) {
		float fw = std::max(14.f, w * effortShown);
		Col a = Col::Lerp(B(178, 122, 66), B(255, 120, 60), effortShown);
		Batch::RoundRect(-w / 2, y, fw, 14, 7, a * (1.15f + glow * 0.3f), a * 0.8f);
	}
	DrawText::Draw("poop-o-meter", vec(0, y + 7), 13, Col(1, 1, 1, 0.85f), false);
}

void SceneMain::DrawLyrics() const {
	double beat = SongBeat();
	if (beat < -0.02) {
		int n = int(std::ceil(-beat));
		if (n <= kCountIn) {
			float k = float(n + beat);
			DrawText::Draw(std::to_string(n), vec(0, 146), 100 - k * 26, Col(1, 0.9f, 0.55f, 1 - k * 0.5f));
		}
		return;
	}
	double inLoop = std::fmod(beat, kBeatsPerLoop);
	int line = int(inLoop / 4);
	float lineBeat = float(inLoop - line * 4);

	const Line& cur = kLyrics[line];
	float size = 44, total = 0;
	for (const Syllable& s : cur.syllables) total += DrawText::Width(s.text, size);
	if (total > 312) { size *= 312 / total; total = 312; }
	float x = -total / 2;
	for (const Syllable& s : cur.syllables) {
		bool sung = lineBeat >= s.beat;
		float bump = sung ? std::max(0.f, 1 - (lineBeat - s.beat) * 3) : 0.f;
		DrawText::Draw(s.text, vec(x, 136 - bump * 8), size, sung ? B(255, 206, 84) : Col(1, 1, 1), true, 0.f);
		x += DrawText::Width(s.text, size);
	}
	std::string next;
	for (const Syllable& s : kLyrics[(line + 1) % 6].syllables) next += s.text;
	DrawText::Draw(next, vec(0, 190), 23, Col(1, 1, 1, 0.6f), true, 0.5f, 300);
}

void SceneMain::DrawLane() const {
	Batch::RoundRect(-172, kLaneY - 40, 344, 80, 40, B(38, 16, 30, 190));
	const double bps = kBpm[round / 2] / 60.0;
	double beat = SongBeat() - latency * bps;
	float beatPulse = std::max(0.f, 1.f - float(beat - std::floor(beat)) * 3.f);
	vec target(kTargetX, kLaneY);
	Batch::Circle(target, 33 + beatPulse * 3, B(255, 206, 84), 32);
	Batch::Circle(target, 28 + beatPulse * 3, B(70, 34, 50), 32);

	for (auto it = notes.rbegin(); it != notes.rend(); ++it) {
		if (it->hit) continue;
		float x = kTargetX + float(it->beat - beat) * kLanePxPerBeat;
		if (x > 160 || x < -160) continue;
		float a = std::min(1.f, (160 - x) / 40) * std::min(1.f, (x + 160) / 24);
		if (it->missed) a *= 0.4f;
		bool offbeat = it->beat != std::floor(it->beat);
		float r = offbeat ? 17 : 22;
		// Slices of torró... or logs. They're round.
		Batch::Circle(vec(x, kLaneY), r, B(110, 64, 38).WithAlpha(a), 26);
		Batch::Circle(vec(x, kLaneY), r - 4, (offbeat ? B(255, 176, 120) : B(244, 208, 150)).WithAlpha(a), 26);
		Batch::ArcLine(vec(x, kLaneY), r - 9, 0, 2 * kPi, 2, B(190, 130, 80).WithAlpha(a), 20);
	}
	if (sinceVerdict < 0.6f) {
		const Col c[] = { B(190, 180, 190), B(140, 210, 255), B(255, 214, 90) };
		float k = sinceVerdict / 0.6f;
		DrawText::Draw(verdict, vec(-60, kLaneY - 60 - k * 12), verdictLevel == 2 ? 32 : 26, c[verdictLevel].WithAlpha(1 - k * k));
	}
	if (combo >= 5) {
		float bump = std::max(0.f, 1 - sinceVerdict * 6) * 6;
		DrawText::Number(combo, vec(96, kLaneY - 60), 32 + bump, B(255, 150, 90));
		DrawText::Draw("combo", vec(146, kLaneY - 58), 17, B(255, 200, 160));
	}
	if (round == 0) {
		DrawText::Draw("Whack when a slice reaches the ring", vec(0, kLaneY + 60), 18, Col(1, 1, 1, 0.8f), true, 0.5f, 330);
	}
}

void SceneMain::DrawStick() const {
	// Fast down, slow up
	float k = sinceTap < 0.05f ? 1.f : std::max(0.f, 1.f - (sinceTap - 0.05f) / 0.2f);
	k = Smooth(k);
	const float raised = state == State::TITLE ? 0.42f + std::sin(time * 2) * 0.04f : 0.95f;
	Xf xf(kTioPos + vec(178, -60), raised - k * (raised + 0.07f));
	Batch::Taper(vec(-132, 0), vec(14, 0), 19, 12, B(214, 164, 104), B(150, 100, 60));
	Batch::Circle(vec(-132, 0), 9.5f, B(214, 164, 104));
	Batch::Line(vec(-124, -4), vec(0, -2), 3, B(240, 200, 150, 160));
	Batch::Circle(vec(-60, 0), 5, B(140, 92, 56), 10);
}

void SceneMain::DrawPresent(vec pos, float scale) const {
	static const Col papers[] = { B(222, 58, 62), B(60, 150, 110), B(80, 130, 220), B(150, 88, 190), B(236, 130, 50), B(214, 60, 110) };
	Col paper = papers[round], ribbon = B(255, 220, 110);
	float hit = std::max(0.f, 1 - sinceWrapHit / 0.3f);
	Xf xf(pos, std::sin(sinceWrapHit * 45) * 0.14f * hit + std::sin(time * 2.4f) * 0.03f, scale * (1 + hit * 0.14f), scale * (1 - hit * 0.1f));
	Batch::RoundRect(-66, -44, 132, 112, 8, paper, paper * 0.72f);
	for (int i = 0; i < 12; i++) {
		Batch::Circle(vec(-50 + (i % 4) * 33.f, -12 + (i / 4) * 28.f), 5, Col(1, 1, 1, 0.28f), 12);
	}
	Batch::Rect(-12, -44, 24, 112, ribbon, ribbon * 0.82f);
	Batch::RoundRect(-74, -64, 148, 34, 7, paper * 1.15f, paper * 0.92f);
	Batch::Rect(-13, -64, 26, 34, ribbon * 1.05f, ribbon * 0.92f);
	for (float s : { -1.f, 1.f }) {
		Batch::Ellipse(vec(s * 25, -78), 27, 14, ribbon, ribbon * 0.85f, 22, s * 0.5f);
		Batch::Ellipse(vec(s * 25, -78), 13, 5, ribbon * 0.6f, ribbon * 0.6f, 18, s * 0.5f);
	}
	Batch::Circle(vec(0, -69), 11, ribbon * 1.05f);
	// Paper coming off
	for (int i = 0; i < wrapHits; i++) {
		const vec tear[] = { vec(-64 + i * 70.f, -28), vec(-30 + i * 70.f, -28), vec(-40 + i * 66.f, 14), vec(-58 + i * 70.f, 2) };
		Batch::Poly(tear, B(250, 240, 225));
	}
}

void SceneMain::DrawButton(const char* label, float y) const {
	float s = 1 + std::sin(time * 4) * 0.02f;
	Xf xf(vec(0, y), 0, s, s);
	Batch::RoundRect(-112, -29, 224, 66, 30, B(120, 30, 36));
	Batch::RoundRect(-112, -34, 224, 64, 30, B(240, 84, 76), B(210, 48, 56));
	DrawText::Draw(label, vec(0, -3), 32, Col(1, 1, 1), true, 0.5f, 200);
}

void SceneMain::Draw() {
	Window::Clear(26, 15, 30);
	DrawRoom();

	if (state != State::TITLE && state != State::FINALE) DrawShelf();
	{
		Xf xf(kTioPos);
		tio.Draw();
	}
	if (state == State::TITLE || state == State::SINGING) DrawStick();

	switch (state) {
		case State::TITLE:
			DrawText::Draw("Caga Tió", vec(0, 126 + std::sin(time * 2) * 3), 78, B(255, 214, 96), true, 0.5f, 330);
			DrawText::Draw("A Christmas present for Albert", vec(0, 192), 22, Col(1, 1, 1), true, 0.5f, 310);
			DrawText::Draw("There's something inside this log.", vec(0, 296), 21, B(255, 226, 200), true, 0.5f, 330);
			DrawText::Draw("Whack it to the beat to get it out!", vec(0, 324), 21, B(255, 226, 200), true, 0.5f, 330);
			DrawButton("Tap to start", 700);
			break;
		case State::SINGING:
			DrawLyrics();
			DrawLane();
			break;
		case State::PUSHING:
			DrawText::Draw("Caga tió!", vec(std::sin(time * 60) * 3, 146), 50 + stateTime * 14, B(255, 206, 84), true, 0.5f, 320);
			break;
		default:
			break;
	}

	const bool holding = state == State::POOPING || state == State::WRAPPED || state == State::OPEN;
	if (holding) {
		float dim = state == State::POOPING ? Smooth((stateTime - 0.3f) / 0.9f) : 1.f;
		const BoxBounds v = Camera::Bounds();
		Batch::Rect(v.Left() - 5, v.Top() - 5, v.width + 10, v.height + 10, B(24, 8, 26).WithAlpha(0.72f * dim));
	}
	if (state == State::POOPING) {
		float k = Smooth(stateTime / 1.2f);
		vec from = kTioPos + vec(130, 40);
		vec p = from + (kGiftPos - from) * k + vec(std::sin(k * kPi) * 20, -std::sin(k * kPi) * 90);
		Xf spin(p, (1 - k) * 5.f);
		DrawPresent(vec::Zero, 0.2f + 1.05f * k);
	} else if (state == State::WRAPPED) {
		DrawPresent(kGiftPos, 1.25f);
		DrawText::Draw("Tap to unwrap!", vec(0, 500 + std::sin(time * 5) * 4), 34, Col(1, 1, 1));
	} else if (state == State::OPEN) {
		// Sunburst
		for (int i = 0; i < 14; i++) {
			float a = i * kPi / 7 + time * 0.25f;
			vec d0(std::cos(a), std::sin(a)), d1(std::cos(a + 0.22f), std::sin(a + 0.22f));
			Batch::Quad(kGiftPos, kGiftPos + d0 * 260, kGiftPos + d1 * 260, kGiftPos, Col(1, 0.85f, 0.5f, 0.26f), Col(1, 0.85f, 0.5f, 0), Col(1, 0.85f, 0.5f, 0), Col(1, 0.85f, 0.5f, 0.26f));
		}
		const Toy& toy = toys[round];
		float bump = std::max(0.f, 1 - toy.sincePoke / 0.2f) * 0.06f;
		float s = 1.25f * BackOut(stateTime / 0.45f) + bump;
		{
			Xf xf(kGiftPos, 0, s, s);
			toy.Draw(whacks);
		}
		float a = Smooth((stateTime - 0.3f) / 0.4f);
		DrawText::Draw(toy.Title(), vec(0, 140), 44, B(255, 214, 96).WithAlpha(a), true, 0.5f, 330);
		DrawText::Draw(toy.Line1(), vec(0, 545), 25, Col(1, 1, 1, a), true, 0.5f, 336);
		DrawText::Draw(toy.Line2(), vec(0, 578), 25, Col(1, 1, 1, a), true, 0.5f, 336);
		if (NextButtonVisible()) DrawButton(round + 1 == Toy::COUNT ? "Bon Nadal!" : "Whack again", kButtonY);
	} else if (state == State::FINALE) {
		const float top = 172;
		Batch::RoundRect(-176, top, 352, 240, 22, B(38, 16, 30, 205));
		for (int i = 0; i < Toy::COUNT; i++) {
			float s = 0.5f * BackOut((stateTime - i * 0.15f) / 0.4f);
			if (stateTime < i * 0.15f) continue;
			Xf xf(FinaleSlot(i), 0, s, s);
			toys[i].Draw(whacks);
		}
		DrawText::Draw("Bon Nadal,", vec(0, 82), 52, B(255, 214, 96), true, 0.5f, 330);
		DrawText::Draw("Albert!", vec(0, 134), 52, B(255, 214, 96), true, 0.5f, 330);
		DrawText::Draw(std::to_string(whacks - whacks % 10) + "+ whacks, best combo " + std::to_string(bestCombo), vec(0, 626), 21, B(255, 226, 200), true, 0.5f, 330);
		DrawText::Draw("Everything here is tappable", vec(0, 654), 18, Col(1, 1, 1, 0.75f), true, 0.5f, 330);
		if (NextButtonVisible()) DrawButton("Play again", kButtonY);
		DrawText::Draw("Made with NBGF. No bullshit inside.", vec(0, 782), 14, Col(1, 1, 1, 0.6f), true, 0.5f, 330);
	}
	Fx::Draw();
	Batch::Flush();
}
