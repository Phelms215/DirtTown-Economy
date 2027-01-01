// The edge of the map without the game: a made-up map, a dump truck with a trailer, a made-up hand on the keys. What the player would read goes into pictures,
// and the sums are checked on the way. How the loader draws its card is its own matter: here it is only put down with the same words.
#include "windows.h"
#include "../../third_party/modloader/paper.h"
#include "../../src/api.h"
#include "../../src/border.h"
#include "../../src/browser.h"
#include "../../src/catalog.h"
#include "../../src/company/file.h"
#include "../../src/contracts.h"
#include "../../src/estate.h"
#include "../../src/fleet.h"
#include "../../src/game/game.h"
#include "../../src/help.h"
#include "../../src/host.h"
#include "../../src/hq.h"
#include "../../src/loose.h"
#include "../../src/mods.h"
#include "../../src/pages.h"
#include "../../src/pictures.h"
#include "../../src/screen.h"
#include "../../src/sell.h"
#include "../check.h"
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <utility>
using namespace economy;
constexpr int W = 1100, H = 880;
static ImFont* font[5]; static std::string toast; static std::set<std::string> pressed; static bool card = false; static std::string words[9]; static std::map<std::string, std::string> settings{ { "stop at the edge of the map", "no" } };
static uintptr_t seat = 100;
#define CHECK(x) Check(#x, x)

// ---- the made-up map: 400 m square, a truck and a trailer, six materials
struct Mat { const char* name; float bank, loose, price; }; static const Mat MATS[] = { { "dirt", 1700, 1400, 5 }, { "rusty_ore", 2800, 2000, 200 }, { "rock", 2600, 1600, 10 }, { "sand", 1700, 1600, 14 }, { "gold_ore", 3000, 2850, 1500 }, { "snow", 300, 200, 0 } };
struct Real { const char* name; double at[3]; float yaw, e[4]; }; static std::vector<Real> reals;
struct BedOf { size_t owner; Bed bed; double at[3], half[3]; }; static std::vector<BedOf> beds;
struct Lump { double at[3]; int material; double m3; game::Half half; float kg; bool piece; }; static std::vector<Lump> lumps;
static bool stuck = false;                                        // the game will not empty the bed
namespace game {
size_t Machines(uintptr_t) { return reals.size(); } uintptr_t Machine(uintptr_t, size_t i) { return i < reals.size() ? 100 + i : 0; }
bool Name(uintptr_t m, char* o, int n) { if (m < 100 || m - 100 >= reals.size()) return false; snprintf(o, (size_t)n, "%s", reals[m - 100].name); return true; }
bool Where(uintptr_t m, double o[3]) { if (m < 100 || m - 100 >= reals.size()) return false; for (int k = 0; k < 3; k++) o[k] = reals[m - 100].at[k]; return true; }
bool Footprint(uintptr_t, size_t i, float e[4]) { for (int k = 0; k < 4; k++) e[k] = reals[i].e[k]; return true; } bool Yaw(uintptr_t, size_t i, float* y) { *y = reals[i].yaw; return true; } float Radius(uintptr_t, size_t) { return 5; }
int Mounted(uintptr_t, uintptr_t, uintptr_t*) { return 0; } int Vehicles(uintptr_t) { return 2; }
size_t Beds(uintptr_t) { return beds.size(); } uintptr_t BedOwner(uintptr_t, size_t b) { return 100 + beds[b].owner; } bool ReadBed(uintptr_t, size_t b, Bed* o) { *o = beds[b].bed; return true; } bool LayBed(uintptr_t, size_t b, const Bed& n) { if (stuck) return false; beds[b].bed = n; return true; }
bool InBed(uintptr_t, size_t b, const double at[3], float h) { const BedOf& k = beds[b]; return std::fabs(at[0] - k.at[0]) <= k.half[0] && std::fabs(at[2] - k.at[2]) <= k.half[2] && at[1] >= k.at[1] - k.half[1] && at[1] <= k.at[1] + k.half[1] + h; }
size_t Rocks(uintptr_t) { return lumps.size(); } bool RockAt(uintptr_t, size_t i, Pose* p) { *p = {}; for (int k = 0; k < 3; k++) p->at[k] = lumps[i].at[k]; return true; } int Carried(uintptr_t) { return -1; } bool RemoveRock(uintptr_t, size_t i) { lumps[i] = lumps.back(); lumps.pop_back(); return true; }
bool PieceOf(uintptr_t, size_t i, Half* h, float* kg) { *h = lumps[i].half; *kg = lumps[i].kg; return lumps[i].piece; } bool StoneOf(uintptr_t, size_t i, Rubble* o) { const Lump& l = lumps[i]; *o = { l.material, l.m3, { l.half.x, l.half.y, l.half.z } }; return true; }
std::string MaterialName(uintptr_t, int n) { return n >= 0 && n < 6 ? MATS[n].name : ""; } int Material(uintptr_t, const char* s) { for (int i = 0; i < 6; i++) if (!strcmp(MATS[i].name, s)) return i; return -1; } size_t Materials(uintptr_t) { return 6; }
double Weight(uintptr_t, int n) { return n < 0 ? 0 : std::max(MATS[n].bank, MATS[n].loose); } double Loose(uintptr_t, int n) { return n < 0 ? 0 : MATS[n].loose; } double TonPrice(uintptr_t, int n) { return n < 0 ? 0 : MATS[n].price; } double Worth(uintptr_t s, int n) { return Weight(s, n) / 1000 * TonPrice(s, n); }
float Ground(uintptr_t, float x, float z) { return std::fabs(x) < 200 && std::fabs(z) < 200 ? 0.f : NAN; } bool Extents(uintptr_t, double e[4]) { e[0] = e[1] = -200; e[2] = e[3] = 200; return true; } float CellSize(uintptr_t) { return .1f; }
bool Cell(uintptr_t, double x, double z, Sheet o[4], float* b) { *b = -20; for (int i = 0; i < 4; i++) o[i] = {}; o[0].material = 2; o[0].thick = 3; o[1].material = x > 100 && z > 100 && x < 130 && z < 130 ? 1 : 0; o[1].thick = 4; return true; }
bool CanLeave() { return true; } void Leave(uintptr_t) {} bool CanGetOut() { return true; } bool GetOut(uintptr_t) { return true; } bool ListShown() { return false; } bool HasPictures() { return false; } bool Picture(ImDrawList*, const char*, ImVec2, ImVec2, float) { return false; }
std::vector<Listed> Catalog() { return { { "dump_truck", "Dump truck", 0x100 }, { "dump_trailer", "Dump trailer", 0x102 } }; } size_t CatalogSize() { return 2; }
}
namespace pictures { bool Draw(ImDrawList*, const std::string&, ImVec2, ImVec2, float) { return false; } }
// ---- what stands for the rest of the mod
static Company firm; static economy::Record record; static economy::Web web; static std::string here = "mill_hollow", slug = "test"; static std::vector<host::Place> places; static Cents paid_shop = 0;
namespace host {
economy::Company& Company() { return firm; } economy::Record& Record() { return record; } const std::string& Map() { return here; } const std::string& MapTitle() { static std::string t; t = MapName(here); return t; } const std::string& Home() { static const std::string s = "build-test/screen"; return s; } const std::string& Slug() { return slug; } economy::Web& Web() { return web; } Cents& ShopPaid() { return paid_shop; }
bool AtHome() { return firm.home == here; } const std::vector<Place>& Places() { return places; } bool Is(const Place& p, const std::string& m) { return MapId(p.title) == m; } std::string MapId(const std::string& t) { std::string s; for (char c : t) s += c == ' ' ? '_' : (char)tolower(c); return s; }
std::string Guess(const std::string& t) { return MapId(t); } const std::map<std::string, double>& Counted() { static std::map<std::string, double> m{ { "poles", 12 }, { "pad_m2", 40 }, { "broken", 3 } }; return m; }
std::string MapName(const std::string& id) { std::string n = id; bool up = true; for (char& c : n) { if (c == '_') c = ' '; else if (up) c = (char)toupper(c); up = c == ' '; } return n; }
double Price(const std::string&) { return -1; } Cents Cost(const std::string&) { return 0; } void Changed() {} bool Write() { return true; } void Tell(const std::string& t, const char* f) { toast = t; firm.Tell(t, here, f ? f : ""); } bool Usable(std::string*) { return true; } const PlannerApi* Planner() { return nullptr; } const HandToolsApi* HandTools() { return nullptr; }
Cents StartMoney(Start) { return 5000000; } Cents StartLoan(Start) { return 0; } bool Create(const std::string&, const std::string&, Start, std::string*) { return false; } void Next(const std::string&) {} const std::string& Next() { static std::string s; return s; } std::vector<Firm> Firms() { return {}; } bool Mine(const std::string&) { return false; } bool Anyones(const std::string&) { return false; } const std::string& Shut() { static std::string s; return s; } bool Close(const std::string&) { return false; } bool Enter(const std::string&) { return false; } void Exit() {} void Chose(bool, const std::string&) {} std::string Stem(const std::string& p) { return p; }
}
namespace fleet {
uint32_t Tag(uintptr_t m) { return (uint32_t)m; } std::vector<std::string> Maps() { return { "valley" }; } bool Send(uintptr_t, const std::string&, const std::string&, std::string*) { return false; } bool Home(uintptr_t, const std::string&, std::string*) { return false; } bool Bring(uintptr_t, const std::string&, std::string*) { return false; } bool Pack(uintptr_t, const std::vector<std::string>&, const std::string&, bool, std::string*) { return false; } Cents Fare(const std::vector<std::string>&, const std::string&) { return 0; } bool Packing() { return false; } bool Stands(const std::string&) { return true; }
std::string Refuse(uintptr_t, const catalog::Item&, bool, bool, const Deal&) { return ""; } bool Order(uintptr_t, const catalog::Item&, bool, bool, std::string*, const Deal&) { return false; } Sum Add(const std::vector<Want>&) { return {}; } std::string Refuse(uintptr_t, const std::vector<Want>&, bool) { return ""; } int Order(uintptr_t, const std::vector<Want>&, bool, std::string*) { return 0; } std::map<std::string, int> Theirs() { return {}; } std::vector<std::string> Along(uintptr_t, uintptr_t, std::string*) { return {}; } bool Free(uintptr_t, const std::string&) { return !seat; }
}
// The wall at the edge has a test of its own, test/edge.cpp: here it is switched off
namespace fleet { std::vector<Plan> Train(uintptr_t, uintptr_t, bool*) { return {}; } bool Leaving() { return false; } bool Turn(uintptr_t, uintptr_t, Edge&, double*) { return false; } bool Lay(uintptr_t, uintptr_t, const Plan&) { return true; } }
namespace game { bool Going(uintptr_t) { return false; } bool LookAt(uintptr_t, float) { return false; } } namespace screen { void AtEdge() {} }
namespace loose { double Price(uintptr_t, const economy::Loose& l) { return l.price; } void Start(const economy::Loose&, double) {} void Stop() {} bool Placing() { return false; } }
namespace hq { void Start(const std::string&) {} const std::string& Marking() { static std::string s; return s; } }
namespace screen { void Close() {} bool IsOpen() { return false; } void Open(const std::string&) {} }
namespace mods { void Init(const std::string&) {} void Look(const std::string&) {} const std::vector<Mod>& All() { static std::vector<Mod> v; return v; } void Files(const std::string& sort, const std::function<void(const Mod&, const std::string&)>& f) { f({ "mod", "economy", "Economy" }, "mod/economy." + sort); } }
namespace api { bool Carried() { return true; } }
static void Log(const char*, const char* f, ...) { char s[600]; va_list v; va_start(v, f); vsnprintf(s, sizeof s, f, v); va_end(v); printf("  log: %s\n", s); }
static const MLApi& Loader() {
    static MLApi a{}; a.version = 6; a.Log = Log; a.Toast = [](const char* s) { toast = s; };
    a.KeyName = [](const char*, const char* k, char* o, int n) { snprintf(o, (size_t)n, "%s", !strcmp(k, "company") ? "F2" : !strcmp(k, "help") ? "F3" : "U"); return 1; }; a.KeyPressed = [](const char*, const char* k) -> int { return pressed.erase(k) != 0; }; a.Setting = [](const char*, const char* k, char* o, int n) -> int { const auto i = settings.find(k); if (i == settings.end()) return 0; snprintf(o, (size_t)n, "%s", i->second.c_str()); return 1; };
    a.Controlled = [](uintptr_t) { return seat; }; a.Card = [](const MLCard* c) { card = true; words[0] = c->title; words[1] = c->state ? c->state : ""; words[2] = c->hint ? c->hint : ""; for (int i = 0; i < 3; i++) { words[3 + 2 * i] = i < c->keys ? c->key[i] : ""; words[4 + 2 * i] = i < c->keys ? c->what[i] : ""; } };
    a.ImGui = [](MLImGui* g) { *g = {}; g->context = ImGui::GetCurrentContext(); g->scale = 1; g->alloc = [](size_t n, void*) { return malloc(n); }; g->free = [](void* p, void*) { free(p); }; g->font_black = font[0]; g->font_bold = font[1]; g->font_regular = font[2]; g->font_mono = font[3]; g->font_mono_bold = font[4]; return 1; }; return a;
}

const MLApi* MLBind() { return &Loader(); }

// ---- a picture
static void Draw(const std::function<void()>& f) { clock_now += 500; ImGui::GetIO().DisplaySize = ImVec2(W, H); ImGui::GetIO().DeltaTime = 1 / 60.f; ImGui::NewFrame(); f(); ImGui::Render(); for (ImTextureData* t : ImGui::GetPlatformIO().Textures) if (t->Status != ImTextureStatus_OK) { if (t->Status == ImTextureStatus_WantDestroy) t->SetStatus(ImTextureStatus_Destroyed); else { t->SetTexID((ImTextureID)(intptr_t)t); t->SetStatus(ImTextureStatus_OK); } } }
static void Shot(const char* name, const std::function<void()>& f) {
    for (int i = 0; i < 4; i++) Draw(f); std::vector<float> px((size_t)W * H * 3, .45f);
    for (const ImDrawList* l : ImGui::GetDrawData()->CmdLists) for (const ImDrawCmd& m : l->CmdBuffer) {
        const auto* t = (const ImTextureData*)(intptr_t)m.GetTexID();
        for (unsigned i = 0; i + 2 < m.ElemCount; i += 3) {
            const ImDrawVert* v[3]; for (unsigned k = 0; k < 3; k++) v[k] = &l->VtxBuffer[(int)(l->IdxBuffer[(int)(m.IdxOffset + i + k)] + m.VtxOffset)];
            const auto cross = [](ImVec2 a, ImVec2 b, float x, float y) { return (b.x - a.x) * (y - a.y) - (b.y - a.y) * (x - a.x); }; const float area = cross(v[0]->pos, v[1]->pos, v[2]->pos.x, v[2]->pos.y); if (std::fabs(area) < 1e-6f) continue;
            const int x0 = std::max({ 0, (int)m.ClipRect.x, (int)std::floor(std::min({ v[0]->pos.x, v[1]->pos.x, v[2]->pos.x })) }), x1 = std::min({ W - 1, (int)m.ClipRect.z - 1, (int)std::ceil(std::max({ v[0]->pos.x, v[1]->pos.x, v[2]->pos.x })) }), y0 = std::max({ 0, (int)m.ClipRect.y, (int)std::floor(std::min({ v[0]->pos.y, v[1]->pos.y, v[2]->pos.y })) }), y1 = std::min({ H - 1, (int)m.ClipRect.w - 1, (int)std::ceil(std::max({ v[0]->pos.y, v[1]->pos.y, v[2]->pos.y })) });
            for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) {
                float w[3]; for (int k = 0; k < 3; k++) w[k] = cross(v[(k + 1) % 3]->pos, v[(k + 2) % 3]->pos, (float)x + .5f, (float)y + .5f) / area; if (w[0] < 0 || w[1] < 0 || w[2] < 0) continue;
                float c[4] = {}, u = 0, s = 0; for (int k = 0; k < 3; k++) { for (int q = 0; q < 4; q++) c[q] += w[k] * (float)(v[k]->col >> (8 * q) & 255) / 255; u += w[k] * v[k]->uv.x; s += w[k] * v[k]->uv.y; }
                if (t && t->Pixels) { const unsigned char* p = t->Pixels + ((size_t)std::clamp((int)(s * (float)t->Height), 0, t->Height - 1) * (size_t)t->Width + (size_t)std::clamp((int)(u * (float)t->Width), 0, t->Width - 1)) * (size_t)t->BytesPerPixel; c[3] *= (float)p[t->BytesPerPixel - 1] / 255; }
                float* o = &px[((size_t)y * W + (size_t)x) * 3]; for (int q = 0; q < 3; q++) o[q] = o[q] * (1 - c[3]) + c[q] * c[3];
            }
        }
    }
    FILE* out = fopen((std::string("build-test/screen/") + name + ".ppm").c_str(), "wb"); fprintf(out, "P6 %d %d 255\n", W, H); for (float p : px) fputc((int)(std::clamp(p, 0.f, 1.f) * 255), out); fclose(out);
}
static game::Choice chosen; static std::vector<game::SiteRow> rows; static bool at_start = false;
static void Window(const std::string& at) {
    MLImGui g; Loader().ImGui(&g); paper::Begin(g); if (browser::Here() != at) browser::Go(at); pages::Where w; w.site = at_start ? 0 : 1; if (at_start) { w.rows = &rows; w.go = &chosen; }
    ui::Style style; ImGui::SetNextWindowPos(ImVec2(10, 10)); ImGui::SetNextWindowSize(ImVec2(W - 20, H - 20)); if (ImGui::Begin("##economy_company", nullptr, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollbar)) browser::Frame(w, "Close"); ImGui::End();
}
static void Card() {                                              // the words of the card, on paper
    MLImGui g; Loader().ImGui(&g); paper::Begin(g); ui::Style style; ImGui::SetNextWindowPos(ImVec2(W / 2.f, H - 30), 0, ImVec2(.5f, 1)); ImGui::SetNextWindowSize(ImVec2(560, 0)); ImGui::Begin("##card", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoSavedSettings); paper::Sheet();
    ui::Text(paper::fBlack, 24, words[0]); ui::Note(words[1], paper::kInk); for (int i = 0; i < 3; i++) if (!words[3 + 2 * i].empty()) ui::Row("[" + words[3 + 2 * i] + "]  " + words[4 + 2 * i], ""); if (!words[2].empty()) ui::Note(words[2]); ImGui::End();
}

// ---- the truck
static double me[3] = {};
static void Step(int n) { for (int i = 0; i < n; i++) { card = false; if (seat) for (int k = 0; k < 3; k++) me[k] = reals[seat - 100].at[k]; border::Keys(1); border::Tick(1, me); sell::Tick(1); } }
static void Move(double x, double z) { const double dx = x - reals[0].at[0], dz = z - reals[0].at[2]; for (Real& r : reals) r.at[0] += dx, r.at[2] += dz; for (BedOf& b : beds) b.at[0] += dx, b.at[2] += dz; for (Lump& l : lumps) l.at[0] += dx, l.at[2] += dz; }
static void Fill(size_t b, int material, double m3) { Bed& k = beds[b].bed; k.nx = 20; k.nz = 40; k.cell = .0225; k.cells.assign(800, {}); k.dust.assign(6, 0); for (BedCell& c : k.cells) { c.mat[1] = (uint8_t)(material | 64); c.thick[1] = (float)(m3 / 18); } }
static void Drive() { Move(0, 0); Step(90); Move(0, 189); Step(30); Move(0, 190); Step(70); }      // to the middle and out again
static bool Starts(const std::string& s, const char* with) { return s.rfind(with, 0) == 0; }
int main() {
    ImGui::CreateContext(); ImGuiIO& io = ImGui::GetIO(); io.IniFilename = nullptr; io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures; const char* FONTS[5] = { "/mnt/c/Windows/Fonts/ariblk.ttf", "/mnt/c/Windows/Fonts/arialbd.ttf", "/mnt/c/Windows/Fonts/arial.ttf", "/mnt/c/Windows/Fonts/cour.ttf", "/mnt/c/Windows/Fonts/courbd.ttf" };
    for (int i = 0; i < 5; i++) for (const char* f : { FONTS[i], "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf" }) if (!font[i] && std::filesystem::exists(f)) font[i] = io.Fonts->AddFontFromFileTTF(f, 18); for (ImFont*& f : font) if (!f) f = io.Fonts->AddFontDefault();
    const MLApi* ml = &Loader(); catalog::Init(ml, "economy"); browser::Init(ml, "economy"); border::Init(ml, "economy"); sell::Init(ml, "economy");
    std::string text, why; Data d; std::vector<std::string> wrong; CHECK(ReadFile("mod/economy.web.toml", &text) && Parse(text, &d, &why)); web.Read(d, "Economy", &wrong); CHECK(wrong.empty()); catalog::Read("");
    reals = { { "dump_truck", { 0, 1, 0 }, 0, { -1.3f, 1.3f, -4, 4 } }, { "dump_trailer", { 0, 1, -9 }, 0, { -1.3f, 1.3f, -4, 4.8f } } }; beds = { { 0, {}, { 0, 1.8, -1 }, { 1.5, .6, 3 } }, { 1, {}, { 0, 1.8, -9 }, { 1.5, .6, 3 } } }; Fill(0, 1, 0); Fill(1, 0, 0);
    CHECK(catalog::Of("dump_truck") && catalog::Of("dump_trailer") && catalog::Of("dump_trailer")->sort == catalog::Sort::trailer);
    firm.market.key = slug; firm.Found("Test Dirtworks", here, 5000000); firm.SetBanks(web.banks); record.world = "w"; places = { { "Mill Hollow", 0 }, { "Valley", 0 } }; border::Site(1); sell::Site(); firm.market.Set("rusty_ore", 1, 0);

    // ---- an inbox, as a code mod draws one
    { static EconomySite s{}; s.address = "postbox.dirt"; s.title = "Site Mail (3)"; s.slogan = "What the customer wants next"; s.page = "#edf0ea"; s.panel = "#fbfcf9"; s.ink = "#20261f"; s.muted = "#66705f"; s.accent = "#2f6b46"; s.on_accent = "#ffffff"; s.head = "#274034"; s.on_head = "#e9d9a4"; s.round = 4;
      s.draw = [](uintptr_t, const EconomyPage* p) {
          if (*p->path) { p->Letter("Brenda Whitlock", "brenda@whitlockfamily.dirt", "Test Dirtworks", "Re: Re: Dirt cake for Saturday", "Fri, Jan 1, 4:21 AM"); for (const char* l : { "So.", "", "The truck came. That was not you, it was some company called Cheap Dirt Ltd. There is now a ton of dirt on my patio, and it is not cake.", "", "The worms were real.", "", "Brenda", "" }) p->Text(l); p->Button("Back to the inbox", 0); p->Beside(); p->Button("Delete", 0); return; }
          p->Head("Inbox, 3 new"); p->Mail("##1", "Brenda Whitlock", "Re: Re: Dirt cake for Saturday", "The truck came. That was not you, it was some company called Cheap Dirt Ltd. There is now a ton of dirt on my patio, and it is not cake.", "4:21 AM", 1); p->Mail("##2", "Northgate Civil, Legal Department", "Your use of the color yellow", "Our client, Northgate Civil, has painted its machines yellow since 1974.", "4:02 AM", 1); p->Mail("##3", "Dale, Barlow County Power", "Call: Hang the new one", "Dale here. Good, that one can go on your scrap pile.", "3:58 AM", 1);
          p->Mail("##4", "Dale, Barlow County Power", "Take the dead one down", "You got the job. That was quick, but then you were the only one who called back.", "3:40 AM", 0); p->Mail("##5", "AxleMatch", "Hot single axles in your area", "14 single axles within 5 miles of your yard are looking for something long term.", "Dec 31", 0); p->Mail("##6", "Site Mail", "Your new inbox", nullptr, "Dec 31", 0); p->Text(""); p->Button("Mark all as read", 0); };
      CHECK(browser::Site(&s) == 1); }

    // ---- a look over the map, and a client
    Step(1400); { const economy::Good* iron = firm.market.Find("rusty_ore"); CHECK(iron && iron->maps.count(here) && std::fabs(iron->maps.at(here) - 30 * 30 * 4 * 2.8) < 1500); CHECK(!firm.market.Find("gold_ore")); CHECK(firm.market.Find("dirt")); }
    Step(600); std::string id; for (int i = 0; i < 20 && id.empty(); i++) { for (const Contract& c : firm.Contracts()) if (c.Supply()) id = c.id; if (id.empty()) { firm.Pass(here, 1); Step(600); } } CHECK(!id.empty() && Starts(id, "supply:") && toast.find(" wants ") != std::string::npos); printf("  %s\n", toast.c_str());
    // ---- an empty truck: as before
    Drive(); CHECK(card && words[0] == "Edge of the map" && words[3] == "F2"); Shot("01-empty", Card); Step(60 * 20); CHECK(!card);
    // ---- 24 t of iron ore
    Fill(0, 1, 12); Step(60); CHECK(!card); Drive(); CHECK(card && words[0] == "Sell the load" && Starts(words[1], "24 t of iron ore, $1") && words[3] == "U" && words[5] == "F2"); Shot("02-sell", Card); Step(60 * 30); CHECK(card);      // it stays while one stands there with a load
    { const Cents had = firm.Money(); pressed.insert("mark"); Step(2); CHECK(firm.Money() > had + 380000 && firm.Money() < had + 460000); CHECK(Volume(beds[0].bed) == 0 && !card && Starts(toast, "Sold: 24 t of iron ore, $4")); printf("  %s\n", toast.c_str()); CHECK(firm.Ledger().back().why == "Material sold"); pressed.insert("mark"); Step(60 * 20); CHECK(!card && pressed.count("mark")); pressed.clear(); }
    // ---- mixed, on both, with a rock in the bed, one beside the truck, and a piece nobody has named
    Move(0, 0); Fill(0, 1, 6); Fill(1, 0, 10); lumps = { { { .3, 2.3, -1 }, 2, .5, { .5f, .4f, .5f }, 0, false }, { { 3, .4, -1 }, 2, .5, { .5f, .4f, .5f }, 0, false }, { { 0, 2.2, 0 }, 2, 1, { .1f, .1f, 1 }, 30, true } };
    Drive(); CHECK(card && words[1] == "27 t: iron ore 12, dirt 14, rock 0.8"); printf("  %s\n", words[1].c_str()); Shot("03-mixed", Card); pressed.insert("mark"); Step(2); CHECK(lumps.size() == 2 && Volume(beds[1].bed) == 0);
    // ---- a client waits for it
    Contract steel; steel.id = "ridgeway"; steel.client = "Ridgeway Steel"; steel.name = "400 t of iron ore"; steel.text = "The furnace runs day and night. Ore goes straight from the truck into the bins."; steel.wants = "rusty_ore"; steel.each = 22800; steel.hours = 20; steel.late = 90000; steel.reputation = 4; steel.goals.push_back({ SUPPLY, "Brought to the edge of a map, in t", 400 });
    CHECK(firm.Want(steel) && firm.Accept("ridgeway", &why)); { Record other; Cents s = 0; firm.Ship("else", &other.shipped, &s, { { "rusty_ore", 136 } }, true, here); } Shot("04-underway", [] { Window("bidboard.dirt/underway"); });
    Fill(0, 1, 12); Fill(1, 2, 2); Drive(); CHECK(card && words[1] == "Deliver 24 t of iron ore to Ridgeway Steel? 136 of 400 t so far"); printf("  %s\n  %s\n", words[1].c_str(), words[2].c_str()); Shot("05-deliver", Card); CHECK(border::Answer()); Step(1); CHECK(!card); Shot("06-edge", [] { Window("office/leave"); });
    { std::string said; CHECK(sell::Do(1, border::Loaded(1), true, &said)); printf("  %s\n", said.c_str()); CHECK(said.find("160 of 400 t so far") != std::string::npos); }
    Shot("07-prices", [] { Window("pitandpile.dirt/buy"); }); Shot("08-offers", [] { Window("bidboard.dirt/offers"); }); Shot("40-inbox", [] { Window("postbox.dirt"); }); Shot("41-mail", [] { Window("postbox.dirt/one"); }); Shot("09-office", [] { Window("office"); }); Shot("10-help", [] { Window("office/help"); }); Shot("11-sells", [] { Window("pitandpile.dirt"); });
    // ---- nowhere else to go, and nobody wants to be asked
    places = { { "Mill Hollow", 0 } }; CHECK(firm.GiveUp("ridgeway")); Fill(0, 1, 12); Drive(); CHECK(card && words[5].empty() && words[3] == "U"); settings["ask at the edge of the map"] = "no"; Drive(); CHECK(card && words[0] == "Sell the load"); Fill(0, 1, 0); Drive(); CHECK(!card); settings.clear(); places.push_back({ "Valley", 0 });
    Fill(0, 1, .1); Drive(); CHECK(card && words[0] == "Edge of the map"); Fill(0, 5, 12); Drive(); CHECK(card && words[0] == "Edge of the map");      // what stuck to the floor, and snow nobody pays for
    // ---- the game will not empty the bed: nothing is paid
    Fill(0, 1, 12); Drive(); CHECK(words[0] == "Sell the load"); { stuck = true; const Cents had = firm.Money(); pressed.insert("mark"); Step(2); CHECK(firm.Money() == had); printf("  %s\n", toast.c_str()); stuck = false; } Fill(0, 1, 0);
    // ---- another mod's goods: bales, and something only it can count
    { static double apples = 30; static int heard = 0; EconomyGood bale{ "test:hay", "hay", "bale", "bales", 40, { .45f, .35f, .35f }, nullptr, nullptr }; CHECK(sell::Good(&bale) == 1); EconomyGood crate{ "test:apples", "apples", "crate", nullptr, 12, {}, [](uintptr_t, const EconomyTruck* t) { return t->machine == 100 ? apples : 0.; }, [](uintptr_t, const EconomyTruck*, double n) { apples -= n; return n; } }; CHECK(sell::Good(&crate) == 1);
      EconomyGood bad = crate; bad.take = nullptr; CHECK(sell::Good(&bad) == 0); CHECK(sell::SetDemand("test:hay", 1) == 1 && std::fabs(sell::Price("test:hay") - 36) < .01 && sell::Demand("nothing") < 0 && sell::SetDemand("nothing", 1) == 0);
      const EconomyWant want{ "test:want:1", "Hill Dairy", "test:hay", "The cows are hungry.", 20, 55, 6, 20, 1, 0, 0 }; CHECK(sell::Want(&want) == 1 && sell::Want(&want) == 0); CHECK(firm.Accept("test:want:1", &why)); sell::OnDelivery("test", [](uintptr_t, const EconomyDelivery* x) { heard++; printf("  heard: %.0f %s for %.0f, '%s'\n", x->amount, x->good, x->dollars, x->client); });
      Move(0, 0); lumps.clear(); for (int i = 0; i < 8; i++) lumps.push_back({ { i % 2 * .9 - .45, 1.9 + i / 4 * .7, i % 4 * .7 - 2 }, 2, 1, { .45f, .35f, .35f }, 20, true }); Drive(); CHECK(card && words[1] == "Deliver 8 bales of hay to Hill Dairy? 0 of 20 bales so far"); printf("  %s / %s\n", words[1].c_str(), words[2].c_str()); Shot("12-hay", Card); pressed.insert("mark"); Step(2); CHECK(heard == 2 && lumps.empty() && apples == 0); printf("  %s\n", toast.c_str()); }
    // ---- what other mods hear of a contract
    { static std::string heard; static int times = 0; contracts::Init(ml, "economy"); contracts::Site(); CHECK(contracts::On("test", [](uintptr_t, const EconomyContract* x, int before) { times++; heard = std::string(x->id) + "@" + x->map + " " + std::to_string(before) + ">" + std::to_string(x->state) + " " + std::to_string((int)x->percent); }) == 1);
      Contract k; k.id = "test_pad"; k.name = "Pad"; k.client = "Somebody"; k.map = "valley"; k.goals.push_back({ "pad_m2", "Pads", 20 }); firm.Offer(k); for (int i = 0; i < 15; i++) contracts::Tick(1); CHECK(times == 1 && heard == "test_pad@valley 0>1 0"); CHECK(firm.Accept("test_pad", &why)); firm.Measure("valley", "pad_m2", 5); for (int i = 0; i < 15; i++) contracts::Tick(1); CHECK(times == 2 && heard == "test_pad@valley 1>3 25");
      EconomyContract x; CHECK(contracts::Of("test_pad", &x) == ECONOMY_SIGNED && x.percent == 25 && !strcmp(x.client, "Somebody") && contracts::Of("nothing", &x) == ECONOMY_NO_CONTRACT && !x.id && contracts::Of("test_pad", nullptr) == ECONOMY_SIGNED); firm.GiveUp("test_pad"); for (int i = 0; i < 30; i++) contracts::Tick(1); CHECK(times == 3 && heard == "test_pad@valley 3>5 25"); contracts::On("test", nullptr); }
    // ---- land
    { places = { { "Mill Hollow", 0, "by Mapmaker", "768 m" }, { "Valley", 0, "", "680 by 928 m" }, { "Flower Hill", 0, "", "1.02 km" }, { "Big Pit", 4711, "by Somebody", "1.5 by 2 km" }, { "Odd One", 0, "", "?" } }; firm.maps = { "mill_hollow", "valley" }; firm.market.Lies("valley", { { "dirt", 900000 }, { "rock", 51234 }, { "rusty_ore", 84211 } }); firm.market.Know("gold_ore", 1500); Cents all = firm.Money(); firm.Till(150000000 - all, "For the test", "");
      estate::Site(1); CHECK(estate::Worth(2, "test", 5, nullptr) == 0 && estate::Worth(1, "test", 60000, "pad_m2") == 1); for (int i = 0; i < 60; i++) estate::Tick(1); const Holding* home = firm.estate.Find(here); CHECK(home && home->parts.size() == 3 && home->m2 == 768 * 768);      // the concrete is in what the mod says already, and nobody prices what is broken
      CHECK(ValueOf(firm, web, here, 0, firm.hour).built == (Cents)(60000 * .9 / 100 + .5) * 10000);      // the twelve poles stood there before the company did
      Shot("20-land", [] { Window("fenceandfield.dirt"); }); Shot("21-seen", [] { Window("fenceandfield.dirt/map/valley"); }); Shot("22-unseen", [] { Window("fenceandfield.dirt/map/4711/big_pit"); }); Shot("23-home", [] { Window("fenceandfield.dirt/map/mill_hollow"); });
      CHECK(BuyLand(firm, web, "valley", 680 * 928, &why)); CHECK(Offer(firm, "valley", &why)); toast.clear(); int heard = 0; for (int i = 0; i < 40 && Bidders(firm, web, "valley", firm.hour).size() < 2; i++) { firm.Pass(here, 1); toast.clear(); for (int k = 0; k < 60; k++) estate::Tick(1); if (toast.find(" for Valley. It is on Fence & Field") != std::string::npos) { heard++; if (heard == 1) printf("  %s\n", toast.c_str()); } } CHECK(heard >= 2);
      firm.Buy("dump_truck:9", "dump_truck", "Dump truck", 0); firm.Place("dump_truck:9", "valley"); Shot("24-offers-blocked", [] { Window("fenceandfield.dirt/map/valley"); }); firm.ToDepot("dump_truck:9"); Shot("25-offers", [] { Window("fenceandfield.dirt/map/valley"); }); Shot("26-yours", [] { Window("fenceandfield.dirt/yours"); });
      const Bidder best = Bidders(firm, web, "valley", firm.hour)[0]; CHECK(SellLand(firm, web, "valley", best.no, &why)); Shot("27-sold", [] { Window("fenceandfield.dirt/map/valley"); }); Shot("28-books", [] { Window("office/books"); });
      for (const auto& p : places) rows.push_back({ p.title, p.by, p.size, p.workshop, {} }); at_start = true; firm.Till(2500000 - firm.Money(), "For the test", ""); firm.reputation = 40; Shot("29-loan", [] { Window("fenceandfield.dirt/map/valley"); }); firm.reputation = 0; Shot("30-short", [] { Window("fenceandfield.dirt/map/4711/big_pit"); }); Shot("31-start-home", [] { Window("fenceandfield.dirt/map/mill_hollow"); }); at_start = false; Shot("32-diggle", [] { Window("diggle.dirt"); }); Shot("33-help", [] { Window("office/help"); }); }
    return Done();
}
