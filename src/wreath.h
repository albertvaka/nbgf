#pragma once

#include <vector>
#include <functional>
#include "batch.h"

struct Wreath {

	// Geometry: a torus lying on the table, seen from slightly above
	vec center;
	float radius = 220.f;    // radius of the ring's center line
	float halfWidth = 52.f;  // half thickness of the ring (in the table plane)
	float height = 40.f;     // how tall the ring is
	float tilt = 0.45f;      // vertical squash of the perspective

	struct Needle {
		vec a, b;
		float shade;
	};

	enum class Kind { Blob, Sprig, Berry, Cone, Ball, Star };

	struct Element {
		Kind kind;
		float depth;
		vec pos;
		vec dir;
		float size;
		float shade;
		Batch::Col color;
		int firstNeedle, numNeedles;
	};

	std::vector<Element> elements; // sorted by depth
	std::vector<Needle> needles;

	explicit Wreath(vec center);

	// Point on the table plane (u in [-1,1] across the ring) lifted by z
	vec Project(float angleRads, float u, float z) const;
	float GroundY(float angleRads, float u) const;

	void DrawShadow() const;

	// Draws all elements back to front. Calls drawBetween(depth) to let the caller
	// interleave other objects (the candles) at the right depth.
	void Draw(const std::vector<float>& interleaveDepths, const std::function<void(int)>& drawInterleaved) const;

private:
	void DrawElement(const Element& e) const;
};
