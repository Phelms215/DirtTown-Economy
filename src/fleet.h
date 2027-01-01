// The machines that stand on the open map, each with a tag of its own: the game calls every delivered one the same. A tag
// is kept in the record of the map's save (company/record.h), and tells after loading which machine is which. From here they are
// paid for, sent to other maps with what is on them, and set down when they arrive.
#pragma once
#include "../third_party/modloader/modloader.h"
#include "catalog.h"
#include "company/edge.h"
#include <map>
#include <string>
#include <vector>

namespace fleet {
void Init(const MLApi* api, const char* mod);
void Site();                                                      // another map or save, its record is read
void Tick(uintptr_t site, const double me[3]);
void Saved();                                                     // the game has just written the map's save
uint32_t Tag(uintptr_t machine);                                  // its record, or 0: not one of ours, or not known yet
void Paid(uintptr_t machine);                                     // made out of something the company had paid for: it belongs to the site
std::vector<std::string> Maps();                                  // where one can send something from here
bool Send(uintptr_t site, const std::string& asset, const std::string& to, std::string* why);
bool Home(uintptr_t site, const std::string& asset, std::string* why);             // back to the depot; what was in it is gone
bool Bring(uintptr_t site, const std::string& asset, std::string* why);            // from the depot onto this map
// Sends machines to a map, from wherever they are: those that stand here with their loads, one after the other. leave: then go there as well. site 0: from the start screen
bool Pack(uintptr_t site, const std::vector<std::string>& assets, const std::string& to, bool leave, std::string* why);
economy::Cents Fare(const std::vector<std::string>& assets, const std::string& to);
bool Packing();
bool Stands(const std::string& asset);                             // it is on the open map. The books say "on the way" until the map is saved with it
uintptr_t Deliver(uint32_t order, double x, double z, float yaw, bool exact, std::string* why);      // by the mod that brings it
bool GiveBack(uint32_t order);                                    // false: it is none of ours
constexpr int MOST = 20;                                          // vehicles on one site: the game's own limit
struct Deal { economy::Cents price = -1, upkeep = 0; std::string once; };              // a used one: its price, what it costs an hour, and the name of the offer, which is good once
std::string Refuse(uintptr_t site, const catalog::Item& i, bool hire, bool bring, const Deal& d = {});       // why it cannot be had, or ""
bool Order(uintptr_t site, const catalog::Item& i, bool hire, bool bring, std::string* why, const Deal& d = {});
struct Want { const catalog::Item* item = nullptr; int n = 0; };                       // a line of the shopping cart
struct Sum { economy::Cents goods = 0, freight = 0; double kg = 0; int things = 0, parks = 0, pieces = 0; };
Sum Add(const std::vector<Want>& all);
std::string Refuse(uintptr_t site, const std::vector<Want>& all, bool bring);           // why all of it cannot be had together, or ""
int Order(uintptr_t site, const std::vector<Want>& all, bool bring, std::string* why);  // all of it, one after the other. How many went through: fewer than all only when why says so
bool Leave(uintptr_t site, const std::string& item, double x, double z, float yaw);       // a machine that belongs to the site, put there by a contract
std::map<std::string, int> Theirs();                              // what came with the map, by name
std::vector<std::string> Along(uintptr_t site, uintptr_t machine, std::string* theirs);      // the company's machines that come along with it: itself, what is mounted on it, hitched to it or stands on it. theirs: a sentence about one that belongs to the map
// What the player drives up to the edge of the map, and what it pulls: where each stands and what it covers. loose: something lies or stands on it that nothing holds
std::vector<economy::Plan> Train(uintptr_t site, uintptr_t machine, bool* loose);
bool Lay(uintptr_t site, uintptr_t machine, const economy::Plan& at);      // stands there, at rest, with what it pulls straight behind it
bool Turn(uintptr_t site, uintptr_t machine, economy::Edge& edge, double* yaw);         // away from the edge, where there is room for it. false: there is none
bool Leaving();                                                   // everything is being packed, and then the player goes to another map
bool Free(uintptr_t site, const std::string& asset);              // nobody sits in it
}
