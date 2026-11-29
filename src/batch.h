#pragma once

#include <cmath>
#include "SDL_gpu.h"
#include "vec.h"
#include "window.h"

// Untextured triangles with per-vertex RGBA colors, batched into a single GPU_TriangleBatch call.
// Everything drawn procedurally in this gaem goes through here.
namespace Batch {

	struct Col {
		float r, g, b, a;
		constexpr Col() : r(0), g(0), b(0), a(1) {}
		constexpr Col(float r, float g, float b, float a = 1.f) : r(r), g(g), b(b), a(a) {}
		static constexpr Col FromBytes(int r, int g, int b, int a = 255) { return Col(r / 255.f, g / 255.f, b / 255.f, a / 255.f); }
		Col operator*(float f) const { return Col(r * f, g * f, b * f, a); }
		Col operator*(const Col& o) const { return Col(r * o.r, g * o.g, b * o.b, a * o.a); }
		Col operator+(const Col& o) const { return Col(r + o.r, g + o.g, b + o.b, a); }
		Col WithAlpha(float na) const { return Col(r, g, b, na); }
		static Col Lerp(const Col& x, const Col& y, float t) {
			return Col(x.r + (y.r - x.r) * t, x.g + (y.g - x.g) * t, x.b + (y.b - x.b) * t, x.a + (y.a - x.a) * t);
		}
	};

	constexpr int kMaxVerts = 60000;
	constexpr int kComps = 6; // GPU_BATCH_XY_RGBA
	inline float verts[kMaxVerts * kComps];
	inline unsigned short idx[kMaxVerts * 3];
	inline int nverts = 0;
	inline int nidx = 0;

	inline void Flush() {
		if (nidx > 0) {
			GPU_TriangleBatch(NULL, Window::currentDrawTarget, nverts, verts, nidx, idx, GPU_BATCH_XY_RGBA);
		}
		nverts = 0;
		nidx = 0;
	}

	inline void Reserve(int v, int i) {
		if (nverts + v >= kMaxVerts || nidx + i >= kMaxVerts * 3) {
			Flush();
		}
	}

	inline unsigned short V(float x, float y, const Col& c) {
		float* p = &verts[nverts * kComps];
		p[0] = x; p[1] = y;
		p[2] = std::min(c.r, 1.f); p[3] = std::min(c.g, 1.f); p[4] = std::min(c.b, 1.f); p[5] = c.a;
		return nverts++;
	}
	inline unsigned short V(vec v, const Col& c) { return V(v.x, v.y, c); }

	inline void Tri(unsigned short a, unsigned short b, unsigned short c) {
		idx[nidx++] = a; idx[nidx++] = b; idx[nidx++] = c;
	}

	inline void Quad(vec a, vec b, vec c, vec d, const Col& ca, const Col& cb, const Col& cc, const Col& cd) {
		Reserve(4, 6);
		auto ia = V(a, ca), ib = V(b, cb), ic = V(c, cc), id = V(d, cd);
		Tri(ia, ib, ic);
		Tri(ia, ic, id);
	}
	inline void Quad(vec a, vec b, vec c, vec d, const Col& col) { Quad(a, b, c, d, col, col, col, col); }

	inline void Rect(float x, float y, float w, float h, const Col& top, const Col& bottom) {
		Quad(vec(x, y), vec(x + w, y), vec(x + w, y + h), vec(x, y + h), top, top, bottom, bottom);
	}
	inline void Rect(float x, float y, float w, float h, const Col& c) { Rect(x, y, w, h, c, c); }

	inline void Line(vec a, vec b, float thickness, const Col& ca, const Col& cb) {
		vec d = b - a;
		float len = std::sqrt(d.x * d.x + d.y * d.y);
		if (len < 0.0001f) return;
		vec n = vec(-d.y, d.x) * (thickness * 0.5f / len);
		Quad(a + n, b + n, b - n, a - n, ca, cb, cb, ca);
	}
	inline void Line(vec a, vec b, float thickness, const Col& c) { Line(a, b, thickness, c, c); }

	// Tapered line: thick at a, thin at b (good for needles and drips)
	inline void Taper(vec a, vec b, float ta, float tb, const Col& ca, const Col& cb) {
		vec d = b - a;
		float len = std::sqrt(d.x * d.x + d.y * d.y);
		if (len < 0.0001f) return;
		vec n = vec(-d.y, d.x) * (1.f / len);
		Quad(a + n * (ta * 0.5f), b + n * (tb * 0.5f), b - n * (tb * 0.5f), a - n * (ta * 0.5f), ca, cb, cb, ca);
	}

	// Filled ellipse with a center color and a rim color (pass rim alpha 0 for a soft blob)
	inline void Ellipse(vec c, float rx, float ry, const Col& center, const Col& rim, int segments = 24, float rotRads = 0.f) {
		Reserve(segments + 1, segments * 3);
		auto ic = V(c, center);
		float cr = std::cos(rotRads), sr = std::sin(rotRads);
		unsigned short first = 0, prev = 0;
		for (int i = 0; i < segments; i++) {
			float t = i * 6.2831853f / segments;
			float ex = std::cos(t) * rx, ey = std::sin(t) * ry;
			auto iv = V(c.x + ex * cr - ey * sr, c.y + ex * sr + ey * cr, rim);
			if (i == 0) first = iv;
			else Tri(ic, prev, iv);
			prev = iv;
		}
		Tri(ic, prev, first);
	}
	inline void Ellipse(vec c, float rx, float ry, const Col& col, int segments = 24) { Ellipse(c, rx, ry, col, col, segments); }
	inline void Circle(vec c, float r, const Col& col, int segments = 16) { Ellipse(c, r, r, col, col, segments); }
	inline void Circle(vec c, float r, const Col& center, const Col& rim, int segments = 16) { Ellipse(c, r, r, center, rim, segments); }

	// Ring between two concentric ellipses, with inner and outer colors
	inline void EllipseRing(vec c, float rx0, float ry0, float rx1, float ry1, const Col& inner, const Col& outer, int segments = 32) {
		for (int i = 0; i < segments; i++) {
			float t0 = i * 6.2831853f / segments, t1 = (i + 1) * 6.2831853f / segments;
			vec d0(std::cos(t0), std::sin(t0)), d1(std::cos(t1), std::sin(t1));
			Quad(c + vec(d0.x * rx0, d0.y * ry0), c + vec(d1.x * rx0, d1.y * ry0), c + vec(d1.x * rx1, d1.y * ry1), c + vec(d0.x * rx1, d0.y * ry1), inner, inner, outer, outer);
		}
	}
}
