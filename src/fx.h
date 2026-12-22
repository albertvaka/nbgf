#pragma once

#include <vector>
#include "batch.h"
#include "rand.h"

namespace Fx {
	struct Particle {
		vec pos, vel;
		float life, maxLife, size, gravity, angle, spin;
		Batch::Col color;
		bool spark; // drawn as an additive streak
	};
	inline std::vector<Particle> particles;

	inline void Confetti(vec pos, int n, float speed) {
		static const Batch::Col cols[] = {
			Batch::Col::FromBytes(236, 64, 68), Batch::Col::FromBytes(255, 205, 80), Batch::Col::FromBytes(80, 190, 110),
			Batch::Col::FromBytes(90, 170, 250), Batch::Col::FromBytes(250, 245, 235) };
		for (int i = 0; i < n; i++) {
			float life = Rand::rollf(0.8f, 1.8f);
			particles.push_back({ pos, Rand::PosInsideCircle(speed) + vec(0, -speed * 0.5f), life, life, Rand::rollf(4, 8), 500.f, Rand::rollf(0, 6), Rand::rollf(-12, 12), cols[Rand::roll(5)], false });
		}
	}
	inline void Splinters(vec pos, int n) {
		for (int i = 0; i < n; i++) {
			float life = Rand::rollf(0.25f, 0.6f);
			particles.push_back({ pos, vec(Rand::rollf(-200, 200), Rand::rollf(-320, -60)), life, life, Rand::rollf(2, 5), 900.f, Rand::rollf(0, 6), Rand::rollf(-15, 15), Batch::Col::FromBytes(222, 178, 120), false });
		}
	}
	inline void Sparks(vec pos, int n, float speed, Batch::Col c = Batch::Col(1.f, 0.72f, 0.25f)) {
		for (int i = 0; i < n; i++) {
			float life = Rand::rollf(0.3f, 1.1f);
			particles.push_back({ pos, Rand::DirInCircle() * Rand::rollf(speed * 0.3f, speed), life, life, Rand::rollf(1.5f, 3.f), 260.f, 0, 0, c, true });
		}
	}
	inline void Puff(vec pos, int n) {
		for (int i = 0; i < n; i++) {
			float life = Rand::rollf(0.5f, 1.2f);
			particles.push_back({ pos, vec(Rand::rollf(20, 170), Rand::rollf(-70, 40)), life, life, Rand::rollf(10, 24), -40.f, 0, 0, Batch::Col(0.72f, 0.78f, 0.42f, 0.5f), false });
		}
	}

	inline void Update(float dt) {
		for (Particle& p : particles) {
			p.life -= dt;
			p.vel.y += p.gravity * dt;
			p.vel = p.vel * std::max(0.f, 1.f - 1.5f * dt);
			p.pos += p.vel * dt;
			p.angle += p.spin * dt;
		}
		std::erase_if(particles, [](const Particle& p) { return p.life <= 0; });
	}

	inline void Draw() {
		for (const Particle& p : particles) {
			if (p.spark) continue;
			float a = std::min(1.f, p.life / p.maxLife * 2.f) * p.color.a;
			if (p.gravity < 0) {
				Batch::Circle(p.pos, p.size * (1.6f - p.life / p.maxLife), p.color.WithAlpha(a), p.color.WithAlpha(0), 14);
			} else {
				Batch::Xf xf(p.pos, p.angle, 1.f, 0.3f + 0.7f * std::abs(std::sin(p.angle * 1.3f)));
				Batch::Rect(-p.size / 2, -p.size / 2, p.size, p.size, p.color.WithAlpha(a));
			}
		}
		Batch::Flush();
		GPU_SetShapeBlendMode(GPU_BLEND_ADD);
		for (const Particle& p : particles) {
			if (!p.spark) continue;
			float a = p.life / p.maxLife;
			Batch::Taper(p.pos, p.pos - p.vel * 0.05f, p.size, 0.5f, p.color.WithAlpha(a), p.color.WithAlpha(0));
			Batch::Circle(p.pos, p.size * 3, p.color.WithAlpha(a * 0.4f), p.color.WithAlpha(0), 8);
		}
		Batch::Flush();
		GPU_SetShapeBlendMode(GPU_BLEND_NORMAL);
	}
}
