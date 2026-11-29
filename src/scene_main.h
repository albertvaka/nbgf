#pragma once

#include <vector>
#include "scene.h"
#include "text.h"
#include "wreath.h"
#include "candle.h"

struct SceneMain : Scene {

	Wreath wreath;
	Candle candles[4]; // in lighting order
	Smoke smoke;

	struct Flake { vec pos; float r, speed, phase; };
	std::vector<Flake> flakes;
	std::vector<vec> stars;

	Text title;
	Text subtitle;
	Text hint;

	int adventToday = 0;     // how many candles should be lit today
	int daysToChristmasEve = 0;
	float time = 0.f;
	float hintAlpha = 1.f;
	vec lastMouse;

	SceneMain();

	void EnterScene() override;
	void ExitScene() override;
	void Update(float dt) override;
	void Draw() override;

	void ComputeDate();
	void SetupCandles(int numLit);
	void UpdateTexts();

	void DrawRoom() const;
	void DrawWindow() const;
};
