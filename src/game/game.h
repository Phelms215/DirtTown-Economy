// The few things we ask of the game itself. Everything here runs on the game's main thread and guards its reads
#pragma once
#include "../../third_party/modloader/modloader.h"
#include "../company/bed.h"
#include "../company/company.h"
#include "../company/heap.h"
#include "build.h"
#include "imgui.h"
#include <string>
#include <vector>

struct Pose { float x[4], y[4], z[4], pad[4]; double at[4]; };   // the game's own layout: left, up, forward, place
static_assert(sizeof(Pose) == 0x60);

namespace game {
bool Init(const MLApi* api, const char* mod, void (*on_frame)(uintptr_t site));

bool SiteFiles(uintptr_t site, char* file, char* save, char* name, int nf, int ns, int nn);     // the open map's own file, its save and its title; false on the main menu
int LoadModel(uintptr_t site, const char* path);                 // -1: it did not load. The game keeps one per path
void Draw(uintptr_t site, int model, const Pose& at);            // only from on_frame
bool Look(uintptr_t site, float* heading, float* yaw, float* pitch);        // false: not on foot
float Ground(uintptr_t site, float x, float z);
bool Inside(uintptr_t site, float x, float z);                     // the part of the map that has ground to stand on
bool Extents(uintptr_t site, double e[4]);                        // what the ground lies within: x and z from, x and z to. False: it cannot be read
size_t Machines(uintptr_t site);
uintptr_t Machine(uintptr_t site, size_t i);
bool Name(uintptr_t machine, char* out, int n);
bool Where(uintptr_t machine, double xyz[3]);
float Radius(uintptr_t site, size_t i);                          // of what it covers on the ground, 0 when unknown
bool Footprint(uintptr_t site, size_t i, float e[4]);             // what it covers, in its own frame: across from, to, along from, to
bool Yaw(uintptr_t site, size_t machine, float* yaw);
int Make(uintptr_t site, const char* item);                      // the player's own; its number, or -1
bool Put(uintptr_t site, int machine, float x, float y, float z, float yaw);
bool SendBack(uintptr_t site, int machine, char* why, int n);
std::string Holds(uintptr_t site, int machine);                   // the name of what is mounted on it, "" for nothing
int Mounted(uintptr_t site, uintptr_t machine, uintptr_t out[16]);       // what is on it
int Vehicles(uintptr_t site);                                    // how many count towards the site's 20
struct Listed { std::string name, title; int type; };              // type: 0x100 a vehicle, 0x101 an attachment or a thing, 0x102 a trailer, 0x103 a pipe
std::vector<Listed> Catalog();                                   // all the game can make
size_t CatalogSize();
// what lies in beds and buckets
size_t Beds(uintptr_t site);
uintptr_t BedOwner(uintptr_t site, size_t bed);                  // its machine, 0: none
bool ReadBed(uintptr_t site, size_t bed, economy::Bed* out);      // false: it has no bed of cells now
bool LayBed(uintptr_t site, size_t bed, const economy::Bed& load);        // in place of what is in it; its size must be the same
std::string MaterialName(uintptr_t site, int number);
int Material(uintptr_t site, const char* name);                  // its number on this map, or -1
double Weight(uintptr_t site, int material);                      // kg in a m3 as it lies on the ground, 0 when unknown
double Worth(uintptr_t site, int material);                       // dollars the game's selling points give for a m3, 0 when unknown
double Loose(uintptr_t site, int material);                       // kg in a m3 as it lies in a bed: what the game's selling points weigh by
double TonPrice(uintptr_t site, int material);                    // dollars they give for a t
size_t Materials(uintptr_t site);                                 // how many this map knows
// rocks in a bed. Counted as the game does it: all that is over its floor, up to a little over its sides
struct Rubble { int material = -1; double m3 = 0; float half[3] = {}; };
bool StoneOf(uintptr_t site, size_t rock, Rubble* out);
bool InBed(uintptr_t site, size_t bed, const double at[3], float half);      // half: the largest half size of what lies there
// the ground, cell by cell
float CellSize(uintptr_t site);                                   // 0: it cannot be read here
bool Cell(uintptr_t site, double x, double z, economy::Sheet out[4], float* base);
bool SetCell(uintptr_t site, double x, double z, const economy::Sheet in[4]);
// The game's one balance: its store, deliveries, recovery and jobs all go through it. While the company holds it, the balance is
// the company's money, and owned.toml keeps being written with what the player had of their own.
enum { TILL_JOBS, TILL_SOLD, TILL_RECOVERY, TILL_DELIVERY, TILL_SHOP, TILL_KINDS };
bool Till(uintptr_t site, int64_t cents, int64_t moved[TILL_KINDS]);     // shows this much money. True: the game moved some since the last call, in cents by reason
void TillBack(uintptr_t site);                                   // the player's own balance again
// the map's own jobs
size_t Tasks(uintptr_t site);
bool TaskDone(uintptr_t site, size_t i);
economy::Task TaskOf(uintptr_t site, size_t i);
bool Pause(bool on);                                             // while on, none of them is looked at, paid for or listed on the screen. False: it cannot be done here
bool ListShown();                                                // the player wants the list of jobs on the screen
bool CanLeave();
bool CanGetOut();                                                 // the player can be made to climb out of the machine they sit in
bool GetOut(uintptr_t site);                                      // asks for it. Whether they are out shows in the next ticks
bool Going(uintptr_t site);                                        // Leave was asked for, and the map is about to close
bool LookAt(uintptr_t site, float yaw);                           // who is on foot looks that way, level. false: not on foot
void Leave(uintptr_t site);                                      // back to the start screen, as by the Escape menu: the game saves first
// an item's picture, the one the game's own store shows
void Renderer(uintptr_t r);                                        // the start screen is given it as well
bool HasPictures();
bool Picture(ImDrawList* dl, const char* item, ImVec2 a, ImVec2 b, float round);      // false: it has none, and nothing was drawn
void OnStation(int (*fn)(uintptr_t site));                       // the forward station's screen is open: 0 ours is drawn instead, 1 close it, 2 the game's own, 3 the same without anything to order
// The start screen. Its rows are the maps, each with this player's saves
struct Save { std::string file, ago, played, size; }; struct SiteRow { std::string title, by, size; uint64_t workshop; std::vector<Save> saves; };
struct Choice { enum { NONE, NEW, LOAD } what; int site, save; };      // comes in as what the game itself would do
bool OnMenu(void (*fn)(const std::vector<SiteRow>& sites, bool* cover, Choice* choice));     // each picture of it. cover: ours lies over the game's list, which may start nothing
bool MenuInit(const MLApi* api, const char* mod);
bool MenuImGui(MLImGui* out);                                    // the loader's own is not ready on the start screen

// Loose pieces one lifts, drops and hauls. To the game each is a rock with corners of a mod's own, saved with the map
struct Half { float x, y, z; };
bool AddPiece(uintptr_t site, const Half& half, float kg, const double at[3], float yaw);
bool PieceOf(uintptr_t site, size_t i, Half* half, float* kg);
size_t Rocks(uintptr_t site);
bool RockAt(uintptr_t site, size_t i, Pose* out);
struct Trunk { double x, z; };
std::vector<Trunk> Trees(uintptr_t site, const double near_[3], double within);      // those that stand
int Carried(uintptr_t site);                                     // the rock in the player's arms, or -1
bool RemoveRock(uintptr_t site, size_t i);                       // let go of first, when carried
}
