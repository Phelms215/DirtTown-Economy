// Everything the game can make, by its own list and those of the mods, with a price for each. The price is the first there is of: the
// player's own prices.toml, any mod's prices.toml, what a mod told by code, a guess by its weight
#pragma once
#include "company/company.h"
#include "../third_party/modloader/modloader.h"
#include <map>
#include <string>
#include <vector>

namespace catalog {
enum class Sort { vehicle, trailer, attachment, piece };           // piece: used up where it is put, as a wall or a cone. The others are machines the company owns or hires
struct Item { std::string id, title, mod, about, needs, find; Sort sort = Sort::piece; double kg = 0; economy::Cents price = 0; bool guessed = false, sold = true; };      // about: what it is and what it is for. needs: what else it takes to use it. find: other words people look for it with
struct Told { std::string id, title, about, needs, sort; double dollars = 0; };      // by code. sort: a table of prices.toml: machines, goods, materials or mix. Empty or below 0: not told
void Init(const MLApi* ml, const char* mod);
void Read(const std::string& own_prices);                         // a map was opened: all of it anew. The mods were looked at before
void Tell(const Told& t);
void Tick();                                                      // the game's list may have grown, or a mod told something
extern int made;                                                  // goes up each time this or the sites are read anew: what points into them is void then
const std::vector<Item>& All();
const Item* Find(const std::string& id);
double Price(const std::string& id);                              // dollars, also of a mod's own materials. Below 0: none known
std::string Title(const std::string& id);                         // the same words back when it has no name
bool Mix(const std::string& id);                                  // concrete, asphalt: cheaper at home with a plant
bool AnyMix();
const Item* Of(const std::string& machine);                       // by the game's name for one that stands on the map
economy::Cents Hire(const Item& i);                               // an hour
economy::Cents Freight(const Item& i);                            // to a map that is not home
}
