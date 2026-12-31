// The pictures of machines and goods: the ones the game's own store shows, drawn by the game
#pragma once
#include "imgui.h"
#include <string>

namespace pictures {
bool Draw(ImDrawList* dl, const std::string& item, ImVec2 a, ImVec2 b, float round);      // fills a to b, cut to that shape. false: there is none (yet), and nothing was drawn
}
