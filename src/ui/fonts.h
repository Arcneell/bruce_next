#pragma once
#include <string>

class TFT_eSprite;

namespace ui {

// Antialiased JetBrains Mono (Latin-1 + a few symbols), VLW smooth fonts embedded in flash.
enum class Font { S, M, L, XL };

// Loads the font into the sprite only when it differs from the one last loaded through this function.
void useFont(TFT_eSprite &spr, Font f);

// Pixel width of a UTF-8 string, computed from the embedded font metrics (no sprite required).
int textWidth(Font f, const std::string &s);

} // namespace ui
