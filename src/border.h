// At the edge of the map: a card that asks whether to go on to another one. What decides it is in company/edge.h
#pragma once
#include "../third_party/modloader/modloader.h"
#include <string>
#include <vector>
namespace border {
void Init(const MLApi* api, const char* mod);
void Site(uintptr_t site);                                        // another map
void Tick(uintptr_t site, const double me[3]);
bool Answer();                                                    // the key that opens the company's window was pressed: true while the card is up, and then it goes
void Keys(uintptr_t site);                                        // the key that sells the load. Before the areas ask for it: it is the same one
bool Stopped();                                                   // the player ran into the edge, and the window came up
bool Turns();                                                     // who stays is turned round: not with something loose on the truck
uintptr_t Loaded(uintptr_t site);                                 // the machine the player has come with, as long as it is near the edge. 0: none
std::vector<std::string> Along(uintptr_t site, std::string* theirs);      // the company's machines that come with the player: the one they sit in, or just got out of, and what is on it. theirs: a sentence about one that belongs to the map
}
