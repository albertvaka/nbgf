#include "assets.h"

#include "debug.h"
#include "asset_load.h"

void Assets::LoadAll() {
	font = LoadFont("data/CherryBombOne-Regular.ttf", kFontSize);
	font_outline = LoadFontOutline("data/CherryBombOne-Regular.ttf", kFontSize, 7);
	font_30 = LoadFont("data/CherryBombOne-Regular.ttf", 30);

	song[0].Load("data/song0.ogg");
	song[1].Load("data/song1.ogg");
	song[2].Load("data/song2.ogg");
	whack.Load({ "data/whack0.ogg", "data/whack1.ogg", "data/whack2.ogg" });
	fart[0].Load("data/fart0.ogg");
	fart[1].Load("data/fart1.ogg");
	fart[2].Load("data/fart2.ogg");
	tick.Load("data/tick.ogg");
	perfect.Load("data/perfect.ogg");
	strain.Load("data/strain.ogg");
	pop.Load("data/pop.ogg");
	rip.Load("data/rip.ogg");
	tada.Load("data/tada.ogg");
	ding.Load("data/ding.ogg");
	plus.Load("data/plus.ogg");
	air.Load("data/air.ogg");
	ping.Load("data/ping.ogg");
	sparks.Load("data/sparks.ogg");
	squawk.Load("data/squawk.ogg");
}
