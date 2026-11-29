#include "assets.h"

#include "asset_load.h"

void Assets::LoadAll() {

    font_30 = LoadFont("data/PressStart2P.ttf", 30);
    font_30_outline = LoadFontOutline("data/PressStart2P.ttf", 30, 3);
    font_16 = LoadFont("data/PressStart2P.ttf", 16);
    font_16_outline = LoadFontOutline("data/PressStart2P.ttf", 16, 2);

    tintShader.Load("data/default.vert", nullptr, "data/tint.frag");
}
