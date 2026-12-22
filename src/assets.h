#pragma once

#include "sound.h"

#include <SDL_ttf.h>

struct Assets
{
	static void LoadAll();

	static constexpr int kFontSize = 64;
	static inline TTF_Font* font;
	static inline TTF_Font* font_outline;
	static inline TTF_Font* font_30; // for the engine's fps counter

	static inline Sound song[3];
	static inline MultiSound<3> whack;
	static inline Sound fart[3];
	static inline Sound tick, perfect, strain, pop, rip, tada;
	static inline Sound ding, plus, air, ping, sparks, squawk;
};
