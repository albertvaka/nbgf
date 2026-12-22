#pragma once

#include "vec.h"

// The log itself. Drawn around the origin of the current Batch transform, standing on y=95.
struct Tio {
	float time = 0.f;
	float sinceHit = 100.f;
	float strain = 0.f;  // 0..1, pushing hard
	float relief = 0.f;  // seconds of happy face left
	float blanketLift = 0.f;

	void Update(float dt);
	void Draw() const;
};
