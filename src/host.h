// Economy in the game: which map and save are open, the company's file, what we keep beside this save, and the hours worked
#pragma once
#include "company/company.h"
#include "company/record.h"
#include "company/web.h"
#include "game/game.h"
#include "../third_party/hand_tools/hand_tools.h"
#include "../third_party/modloader/modloader.h"
#include "../third_party/planner/planner.h"

namespace host {
inline const char* const MOD = "economy";
void Init(const MLApi* api);
bool Waiting(uintptr_t site);                                      // the player's folder was not known when the map opened, and now it is: open it again
void Site(uintptr_t site);                                        // another map or save opened
void Tick(uintptr_t site);
void Leave();                                                     // write what is not written yet

economy::Company& Company();
economy::Record& Record();                                        // of the open save
const std::string& Map();                                         // "flower_hill"; "" while none is known, as on the main menu
const std::string& MapTitle();
const std::string& Home();                                        // the folder our files are in
// Companies: each has a folder of its own, companies/<slug>, with its file and the records of its saves. A save belongs to the
// company it was played with; one of none is plain Dirt Town.
struct Firm { std::string slug, name, home; economy::Cents money = 0, owed = 0; double reputation = 0, hour = 0; size_t machines = 0, jobs = 0; std::string bad; };
void Root(const std::string& save);                               // the player's folder, by any save's path; "" guesses
void Adopt(const std::vector<game::SiteRow>& rows);               // on the start screen: a new map's first save, made while the game was closing, goes to the company that played it
void Arrived(const std::vector<game::SiteRow>& rows);             // after that: what was set down on a map that was saved while it closed, when nobody could tell us
std::vector<Firm> Firms();                                        // the last played with first
const std::string& Slug();                                        // of the one we are in, "" for none
bool Enter(const std::string& slug);
void Exit();
enum Start { MODEST, LENT, PLENTY };
bool Create(const std::string& name, const std::string& home_map, Start start, std::string* why);     // and enters it. With a map open, its save becomes the company's
bool Close(const std::string& slug);                              // its folder is put away, not deleted
void Chose(bool with_company, const std::string& title = "");     // on the start screen: how the map that opens next is played
void Next(const std::string& map); const std::string& Next();      // where the start screen is to go on to by itself, "" for nowhere
void AtStart();                                                   // the start screen has come up
const std::string& Shut();                                        // the map whose save the game would not open just now, or ""
struct Place { std::string title; uint64_t workshop = 0; std::string by{}, size{}; };
const std::vector<Place>& Places();                               // every map that is installed, as the start screen listed them last
bool Is(const Place& p, const std::string& map);
bool Anyones(const std::string& save_file);                        // it belongs to some company
bool AtHome();
bool Mine(const std::string& save_file);
std::string Stem(const std::string& path);
std::string MapId(const std::string& title);                      // the maps' own names, learnt by visiting; guessed before
std::string Guess(const std::string& title);                      // what it goes by as long as nobody has been there
std::string MapName(const std::string& id);
economy::Cents StartMoney(Start s); economy::Cents StartLoan(Start s);
economy::Web& Web();                                              // sites, banks and the rest, of every mod
economy::Cents& ShopPaid();                                       // what the game's own shop took since the last new machine was seen
void Counts(const std::string& metric);                           // a mod says that it counts this for contracts
void Measure(const std::string& metric, double have);             // and how much there is
const std::map<std::string, double>& Counted();                   // all that was measured on the open map
double Price(const std::string& item);                            // dollars, now and here. Below 0: no mod names one
economy::Cents Cost(const std::string& item);                     // the same in cents, 0 when none
void Prepare(uintptr_t site);                                     // lays out what the contract under way brings to this map, once
bool Write();                                                     // at once. False: it could not be written
void Changed();                                                   // the company changed: its file is written soon
void Tell(const std::string& text, const char* from = nullptr);     // shows it, and keeps it under Notifications
bool Usable(std::string* why);                                    // false: the company's file could not be read, and is left alone
// The other mods of ours, when they are there
const PlannerApi* Planner(); const HandToolsApi* HandTools();
void Meet();                                                      // once, from the first tick
}
