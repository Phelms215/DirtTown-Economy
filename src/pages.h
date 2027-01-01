// The company's own pages. The start screen and the window in the game show the same ones; what needs a map is only in the game.
#pragma once
#include "game/game.h"
#include "ui.h"
namespace pages {
struct Where { uintptr_t site = 0; const std::vector<game::SiteRow>* rows = nullptr; game::Choice* go = nullptr; bool station = false; bool* fit = nullptr; };     // rows, go: on the start screen. fit: at the station, set to show the game's own board
void Say(const std::string& s);                                    // the start screen has no toasts: there it is a line on the page
void Said();                                                       // draws that line
const std::string& Saying(); void Hush();                          // the line itself, "" when there is none; and away with it
bool Founding(const Where& w);                                     // true: there is a new one, and we are in it
void Office(const Where& w, const std::string& path);              // "", maps, fleet, pack, leave, hq, books, help
const std::vector<std::pair<std::string, std::string>>& Office(bool start);              // its parts: path, name
// for the other sites
bool Fold(const std::string& id, const std::string& left, const std::string& right, ImU32 c = paper::kInk);       // a line that opens; one at a time
void Unfold();
void Next();                                                       // beside the last button
void Visit(const Where& w, const std::string& map, const char* word);        // a button that opens the packing list for that map
void Onward(const Where& w, bool plain = false);                                 // on the start screen: goes on to the map that was chosen before the last one closed. plain: that was played without a company
bool Leave(const Where& w);                                        // in the game: where to go from here. True: one is on the way, and the window can close
}
