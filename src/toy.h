#pragma once

#include "vec.h"

// The things that come out of the log
struct Toy {
	enum Kind { TRIANGLE, COUNTER, HEAT_PUMP, DEVICES, DIABLE, BREEGULL, COUNT };

	Kind kind = TRIANGLE;
	int pokes = 0;
	float sincePoke = 100.f;
	float time = 0.f;

	void Poke(vec worldPos, float scale);
	void Update(float dt);
	// Fits in a 200x200 box around the origin of the current Batch transform.
	void Draw(int whacks) const;

	const char* Title() const;
	const char* Line1() const;
	const char* Line2() const;
};
