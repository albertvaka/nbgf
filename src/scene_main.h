#pragma once

#include <string>
#include <vector>

#include "scene.h"
#include "tio.h"
#include "toy.h"
#include "vec.h"

struct SceneMain : Scene {
	enum class State { TITLE, SINGING, PUSHING, POOPING, WRAPPED, OPEN, FINALE };

	struct Note { double beat; bool hit = false; bool missed = false; };
	struct Flake { vec pos; float r, speed, phase; };

	State state = State::TITLE;
	float stateTime = 0.f;
	float time = 0.f;

	Tio tio;
	Toy toys[Toy::COUNT];
	int round = 0;
	int toysOnShelf = 0;

	// Song. All of it in beats; negative during the count-in.
	int songChannel = -1;
	bool songStarted = false;
	unsigned int songStartTicks = 0;
	int lastCountIn = 0;
	double latency = 0.06; // seconds, learned from how the player taps
	std::vector<Note> notes;
	int barsQueued = 0;

	float effort = 0.f;     // 0..1
	float effortShown = 0.f;
	int whacks = 0, combo = 0, bestCombo = 0;
	const char* verdict = "";
	float sinceVerdict = 100.f;
	int verdictLevel = 0;
	float sinceTap = 100.f;
	int wrapHits = 0;
	float sinceWrapHit = 100.f;
	unsigned int lastFrameTicks = 0;

	std::vector<Flake> flakes;

	SceneMain();
	~SceneMain() override;

	void EnterScene() override;
	void ExitScene() override;
	void Update(float dt) override;
	void Draw() override;

private:
	void SetState(State s);
	void StartSong();
	void StopSong();
	double SongBeat() const;
	void QueueNotes(double beat);
	void Whack();
	void Tap(vec pos);

	vec FinaleSlot(int i) const;
	bool NextButtonVisible() const;

	void DrawRoom() const;
	void DrawShelf() const;
	void DrawLyrics() const;
	void DrawLane() const;
	void DrawStick() const;
	void DrawPresent(vec pos, float scale) const;
	void DrawButton(const char* label, float y) const;
};
