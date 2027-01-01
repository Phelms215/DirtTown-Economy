#include "game.h"
#include <cmath>
#include <cstdio>
#include <intrin.h>

namespace game {
struct Text { const char* p; uint64_t n; char buf[16]; };         // the game's std::string
static Text Str(const char* s) { return Text{ s, strlen(s), {} }; }

static const MLApi* ml;
static const char* mod;
static const GameBuild* B;
static void* orig_frame;
static uintptr_t Store(uintptr_t, uintptr_t, uintptr_t, uint8_t);
static uintptr_t (*orig_store)(uintptr_t, uintptr_t, uintptr_t, uint8_t);
static double AccountRead(uintptr_t, uintptr_t, uintptr_t, uintptr_t);
static double (*orig_read)(uintptr_t, uintptr_t, uintptr_t, uintptr_t);
static void AccountWrite0(uintptr_t, double), AccountWrite1(uintptr_t, double);
static void (*orig_write[2])(uintptr_t, double);
static void (*frame_cb)(uintptr_t);
static uint8_t Pace(uintptr_t, uintptr_t);
static uint8_t (*orig_pace)(uintptr_t, uintptr_t);
static uintptr_t renderer = 0;
static bool pictures_ready = false;
static bool beds_ready = false, tasks_ready = false, cells_ready = false, out_ready = false;
static bool pause_ready = false, paused = false, leave_ready = false, list_shown = true; static uintptr_t leave_site = 0;
static void TaskRun0(uintptr_t), TaskRun1(uintptr_t); static void (*orig_run[2])(uintptr_t);
using TrackerFn = float (*)(uintptr_t, uint8_t, uintptr_t, uintptr_t, uintptr_t, float, uintptr_t, uintptr_t, uintptr_t);
static float Tracker(uintptr_t, uint8_t, uintptr_t, uintptr_t, uintptr_t, float, uintptr_t, uintptr_t, uintptr_t); static TrackerFn orig_tracker;
template <class F> static F Fn(const Routine& r) { return reinterpret_cast<F>(ml->game + r.rva); }

static void Areas(uintptr_t site) {
    __try { frame_cb(site); }
    __except (EXCEPTION_EXECUTE_HANDLER) { static bool said; if (!said) { said = true; ml->Log(mod, "drawing the areas failed"); } }
}
static void Frame(uintptr_t site) { ((void (*)(uintptr_t))orig_frame)(site); Areas(site); }
static void* FrameGives(void* to, uintptr_t site) { void* r = ((void* (*)(void*, uintptr_t))orig_frame)(to, site); Areas(site); return r; }
static uintptr_t In(uintptr_t site, uint32_t at) { return at ? At<uintptr_t>(site + at) : site; }      // the site, or what it points to there

bool Init(const MLApi* api, const char* name, void (*on_frame)(uintptr_t)) {
    ml = api; mod = name; frame_cb = on_frame;
    B = FindBuild(ml->game_id);
    if (!B) { ml->Log(mod, "off: this version of the game, %s, is not known", ml->game_id); return false; }
    const struct { const char* what; const Routine& r; } all[] = {
        { "load model", B->load_model }, { "alloc", B->alloc }, { "release", B->release }, { "ground", B->ground }, { "make", B->make }, { "give", B->give },
        { "send back", B->send_back }, { "recovery", B->recover }, { "footprint", B->foot }, { "free", B->free_sized }, { "frame", B->frame_fn },
        { "rock make", B->rock_make }, { "rock remove", B->rock_remove }, { "rock drop", B->rock_drop }, { "body place", B->body_at }, { "vehicle count", B->vehicles }, { "place at", B->place_at },
        { "store", B->store_draw_fn }, { "account read", B->account_read_fn }, { "account write", B->account_write_fn } };
    for (auto& a : all) if (!Matches(ml->game, a.r)) { ml->Log(mod, "off: the game's %s routine is not what was expected", a.what); B = nullptr; return false; }
    // the writes come first: without them the company's money would end up in the player's file
    if (!ml->HookCall(mod, B->account_write[0].site, B->account_write[0].target, (void*)&AccountWrite0, (void**)&orig_write[0])
        || !ml->HookCall(mod, B->account_write[1].site, B->account_write[1].target, (void*)&AccountWrite1, (void**)&orig_write[1])
        || !ml->HookCall(mod, B->account_read.site, B->account_read.target, (void*)&AccountRead, (void**)&orig_read)
        || !ml->HookCall(mod, B->frame.site, B->frame.target, B->frame_gives ? (void*)&FrameGives : (void*)&Frame, &orig_frame)
        || !ml->HookCall(mod, B->store_draw.site, B->store_draw.target, (void*)&Store, (void**)&orig_store)) { ml->Log(mod, "off: a call of the game could not be hooked"); B = nullptr; return false; }
    beds_ready = Matches(ml->game, B->bed_owner) && Matches(ml->game, B->bed_lay); if (!beds_ready) ml->Log(mod, "loose loads stay behind when a truck leaves");
    cells_ready = Matches(ml->game, B->cell) && Matches(ml->game, B->set_cell); if (!cells_ready) ml->Log(mod, "loose material cannot be delivered");
    tasks_ready = Matches(ml->game, B->task_done) && Matches(ml->game, B->task_pay); if (!tasks_ready) ml->Log(mod, "the map's jobs cannot be told apart: an older save may be paid for one again");
    pictures_ready = Matches(ml->game, B->pace_fn) && Matches(ml->game, B->picture) && ml->HookCall(mod, B->pace.site, B->pace.target, (void*)&Pace, (void**)&orig_pace);
    if (!pictures_ready) ml->Log(mod, "the shops show drawings in place of pictures");
    pause_ready = Matches(ml->game, B->task_run_fn) && Matches(ml->game, B->tracker_fn) && ml->HookCall(mod, B->task_run[0].site, B->task_run[0].target, (void*)&TaskRun0, (void**)&orig_run[0])
        && ml->HookCall(mod, B->task_run[1].site, B->task_run[1].target, (void*)&TaskRun1, (void**)&orig_run[1]) && ml->HookCall(mod, B->tracker.site, B->tracker.target, (void*)&Tracker, (void**)&orig_tracker);
    if (!pause_ready) ml->Log(mod, "the map's own jobs go on beside a contract");
    leave_ready = pictures_ready && Matches(ml->game, B->leave); if (!leave_ready) ml->Log(mod, "it cannot leave a map by itself");
    out_ready = Matches(ml->game, B->climb_out); if (!out_ready) ml->Log(mod, "the player has to get out of a machine by hand before it leaves the map");
    return true;
}

// ---- pictures. The game's own routine draws them, from its own files and the ones it made of the mods' machines. It wants the renderer
// It is called by the routine that plays a map, whose frame holds what we want of it. What leaves a map is a few pointers there, the site's first.
static void Look(uintptr_t frame) {
    __try {
        if (!leave_ready || !At<uintptr_t>(frame + B->leaving)) return;
        list_shown = At<uint8_t>(frame + B->jobs_on) && !At<uint8_t>(frame + B->all_off); if (!leave_site) return;
        const uintptr_t to = frame + B->leaving, site = leave_site; leave_site = 0;
        const uintptr_t why = At<uintptr_t>(to + 0x10), runs = At<uintptr_t>(to + 0x18);
        if (At<uintptr_t>(to) != site || why < frame || why > frame + 0x60000 || runs < frame || runs > frame + 0x60000 || At<uint8_t>(runs) != 1) { ml->Log(mod, "leaving the map: this is not what was expected, so nothing is done"); leave_ready = false; ml->Toast("Economy cannot leave this map by itself. Leave it by the Escape menu, and the next one opens"); return; }
        Fn<void (*)(uintptr_t, const char*)>(B->leave)(to, "Economy, to another map");
    } __except (EXCEPTION_EXECUTE_HANDLER) { leave_ready = false; leave_site = 0; ml->Log(mod, "leaving the map failed"); }
}
static uint8_t Pace(uintptr_t r, uintptr_t window) { renderer = r; Look((uintptr_t)_AddressOfReturnAddress() + 8); return orig_pace(r, window); }
bool CanLeave() { return leave_ready; }
static uintptr_t left_site = 0;
void Leave(uintptr_t site) { if (leave_ready) leave_site = left_site = site; }
bool Going(uintptr_t site) { return site && left_site == site; }
bool CanGetOut() { return out_ready; }
bool GetOut(uintptr_t site) {                                     // looks by itself for a place to stand, and does nothing when nobody sits anywhere
    if (!out_ready || !site) return false;
    __try { Fn<void (*)(uintptr_t)>(B->climb_out)(site); return true; } __except (EXCEPTION_EXECUTE_HANDLER) { out_ready = false; ml->Log(mod, "getting out of the machine failed: by hand from now on"); return false; }
}

// ---- the map's own jobs rest while there is a contract
static void TaskRun0(uintptr_t site) { if (!paused) orig_run[0](site); }
static void TaskRun1(uintptr_t site) { if (!paused) orig_run[1](site); }
static float Tracker(uintptr_t a, uint8_t b, uintptr_t c, uintptr_t d, uintptr_t e, float f, uintptr_t g, uintptr_t h, uintptr_t i) { return paused ? 0.f : orig_tracker(a, b, c, d, e, f, g, h, i); }
bool Pause(bool on) { paused = on && pause_ready; return pause_ready; }
bool ListShown() { return list_shown; }
void Renderer(uintptr_t r) { renderer = r; }
bool HasPictures() { return pictures_ready && renderer; }
static uint64_t Packed(ImVec2 v) { uint64_t u; memcpy(&u, &v, sizeof u); return u; }
bool Picture(ImDrawList* dl, const char* item, ImVec2 a, ImVec2 b, float round) {
    if (!HasPictures()) return false;
    const int commands = dl->CmdBuffer.Size, corners = dl->VtxBuffer.Size, points = dl->IdxBuffer.Size;
    __try { Fn<void (*)(uintptr_t, ImDrawList*, const char*, uint64_t, uint64_t, float, int)>(B->picture)(renderer, dl, item, Packed(a), Packed(b), round, 0); }
    __except (EXCEPTION_EXECUTE_HANDLER) { pictures_ready = false; ml->Log(mod, "the picture of %s failed: drawings from now on", item); return false; }
    if (dl->CmdBuffer.Size > commands || dl->VtxBuffer.Size == corners) return dl->VtxBuffer.Size != corners;
    ImDrawCmd& last = dl->CmdBuffer.back(); last.ElemCount -= (unsigned)(dl->IdxBuffer.Size - points);      // without a picture it draws a grey field: taken back
    dl->_VtxCurrentIdx -= (unsigned)(dl->VtxBuffer.Size - corners); dl->VtxBuffer.resize(corners); dl->IdxBuffer.resize(points); dl->_VtxWritePtr = dl->VtxBuffer.Data + corners; dl->_IdxWritePtr = dl->IdxBuffer.Data + points;
    return false;
}

static bool Read(uintptr_t at, char* out, int n) {
    const Text& t = At<Text>(at);
    if (!t.p || !t.n || t.n >= (uint64_t)n) { *out = 0; return false; }
    memcpy(out, t.p, (size_t)t.n); out[t.n] = 0;
    return true;
}
static bool ReadName(uintptr_t at, char* out, int n) {
    if (!B->plain_names) return Read(at, out, n);
    const char* p = At<const char*>(at); const size_t k = p ? strnlen(p, (size_t)n) : 0; *out = 0;
    if (!k || k >= (size_t)n) return false;
    memcpy(out, p, k); out[k] = 0;
    return true;
}
bool SiteFiles(uintptr_t site, char* file, char* save, char* name, int nf, int ns, int nn) {
    if (!B) return false;
    __try { Read(site + B->site_name, name, nn); ReadName(site + B->site_save, save, ns); return ReadName(site + B->site_file, file, nf) && !strstr(file, "/data/ui/"); } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
static int LoadBody(uintptr_t site, const char* path) {
    Text t = Str(path);
    return Fn<int (*)(uintptr_t, const Text*)>(B->load_model)(site, &t);
}
int LoadModel(uintptr_t site, const char* path) {
    if (!B) return -1;
    __try { return LoadBody(site, path); } __except (EXCEPTION_EXECUTE_HANDLER) { return -1; }
}

// One entry of the frame's draw list, as the game fills it for the rock drill.
#pragma pack(push, 1)
struct Item {
    Pose at;
    float scale[2]; float one; int32_t three; uint64_t z0; uint16_t model, range; uint8_t material, z1[3];
    uint8_t z2[26]; uint8_t ff, z3[5];
    float up[2]; uint8_t own, z4[3]; float one2; uint8_t z5[0x30];
    float axis[8]; uint8_t z6[0x20];
};
#pragma pack(pop)
static_assert(sizeof(Item) == 0x120 && offsetof(Item, model) == 0x78 && offsetof(Item, ff) == 0x9A && offsetof(Item, up) == 0xA0 && offsetof(Item, axis) == 0xE0);

struct Range { int32_t part; uint8_t material, rest[0x27]; };
static_assert(sizeof(Range) == 0x2C);

// The models sit two to a block in a std::deque.
static uintptr_t ModelAt(uintptr_t site, int i) {
    const uintptr_t d = site + B->models, first = At<uintptr_t>(d + 8), cur = At<uintptr_t>(d);
    const int64_t n = int64_t(cur - first) / B->model_size + i;
    return At<uintptr_t>(At<uintptr_t>(d + 0x18) + (n >> 1) * 8) + (n & 1) * B->model_size;
}
static void Append(uintptr_t site, const Item& it) {
    uintptr_t& list = At<uintptr_t>(site + B->items);
    uint64_t& count = At<uint64_t>(site + B->items + 8);
    uint64_t& room = At<uint64_t>(site + B->items + 16);
    if (count == room) {
        const uint64_t more = room ? room * 2 : 64;
        const uintptr_t to = Fn<uintptr_t (*)(size_t, size_t)>(B->alloc)(more * sizeof(Item), 32);
        if (!to) return;
        if (count) memcpy((void*)to, (void*)list, count * sizeof(Item));
        Fn<void (*)(uintptr_t, size_t)>(B->release)(list, 32);
        list = to; room = more;
    }
    memcpy((void*)(list + count * sizeof(Item)), &it, sizeof it);
    count++;
}
// One of the model's ranges, as an entry of the list.
static Item Entry(int model, uint64_t range, uint8_t material, const Pose& at) {
    Item it{};
    it.at = at;
    it.scale[0] = it.scale[1] = it.one = it.one2 = it.up[1] = it.axis[2] = 1;
    it.three = 3; it.ff = 0xFF; it.own = 1;
    it.model = (uint16_t)model; it.range = (uint16_t)range; it.material = material;
    return it;
}
void Draw(uintptr_t site, int model, const Pose& at) {
    if (!B || model < 0) return;
    const uintptr_t m = ModelAt(site, model);
    const uintptr_t ranges = At<uintptr_t>(m + 0x18);
    const uint64_t n = At<uint64_t>(m + 0x20);
    for (uint64_t i = 0; i < n && i < 64; i++) Append(site, Entry(model, i, At<Range>(ranges + i * sizeof(Range)).material, at));
}

size_t Machines(uintptr_t site) { return B ? (size_t)At<uint64_t>(site + B->machines + 8) : 0; }
uintptr_t Machine(uintptr_t site, size_t i) { return i < Machines(site) ? At<uintptr_t>(At<uintptr_t>(site + B->machines) + i * 8) : 0; }

bool Look(uintptr_t site, float* heading, float* yaw, float* pitch) {
    if (!B) return false;
    const uintptr_t w = ml->Controlled(site);
    char name[64] = "";
    if (!w || !ml->MachineName(w, name, sizeof name) || strncmp(name, "walker", 6)) return false;
    *heading = At<float>(w + B->heading); *yaw = At<float>(w + B->look_yaw); *pitch = At<float>(w + B->look_pitch);
    return true;
}
bool LookAt(uintptr_t site, float yaw) {
    float h, y, p; if (!Look(site, &h, &y, &p)) return false; const uintptr_t w = ml->Controlled(site); At<float>(w + B->look_yaw) = std::remainder(-yaw - 3.14159265f, 6.28318531f); At<float>(w + B->look_pitch) = 0; return true;
}
float Ground(uintptr_t site, float x, float z) {                 // the game answers beyond the site's edge as well, but nothing stands there: it falls
    if (!B || !Inside(site, x, z)) return NAN; return Fn<float (*)(uintptr_t, float, float)>(B->ground)(site, x, z);
}

bool Name(uintptr_t machine, char* out, int n) { return machine && ml->MachineName(machine, out, n) && *out; }
bool Where(uintptr_t machine, double xyz[3]) {
    if (!B || !machine) return false;
    alignas(32) double c[4] = {};                                 // the getter writes four
    __try { (*(void* (***)(double*, uintptr_t))machine)[B->pos_slot](c, machine); } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
    memcpy(xyz, c, 3 * sizeof(double));
    return std::isfinite(c[0]) && std::isfinite(c[1]) && std::isfinite(c[2]);
}
struct Covers { float e[4]; uint64_t pad; uintptr_t from, to, end; };
static float RadiusBody(uintptr_t site, size_t i) {
    Covers f{};
    const bool ok = Fn<bool (*)(uintptr_t, uint64_t, uint64_t, void*)>(B->foot)(site, i, 0, &f);
    if (f.from) Fn<void (*)(uintptr_t, uint64_t)>(B->free_sized)(f.from, f.end - f.from);
    const float x = std::fmax(std::fabs(f.e[0]), std::fabs(f.e[1])), z = std::fmax(std::fabs(f.e[2]), std::fabs(f.e[3]));
    return ok ? std::sqrt(x * x + z * z) : 0;
}
static bool FootprintBody(uintptr_t site, size_t i, float e[4]) {
    Covers f{}; const bool ok = Fn<bool (*)(uintptr_t, uint64_t, uint64_t, void*)>(B->foot)(site, i, 0, &f);
    if (f.from) Fn<void (*)(uintptr_t, uint64_t)>(B->free_sized)(f.from, f.end - f.from);
    memcpy(e, f.e, sizeof f.e); return ok;
}
bool Footprint(uintptr_t site, size_t i, float e[4]) {
    if (!B || !Machine(site, i)) return false;
    __try { return FootprintBody(site, i, e); } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
float Radius(uintptr_t site, size_t i) {
    if (!B || !Machine(site, i)) return 0;
    __try { return RadiusBody(site, i); } __except (EXCEPTION_EXECUTE_HANDLER) { return 0; }
}

// The station's list is also how the game knows, makes and loads items, so rows cannot go. Each has a kind, which says the tab
// it is on; the game has a kind of its own that is on none. What the company buys on its websites is of that kind while the board is drawn.
struct Row { const char *name, *title, *low; uint8_t kind, made, pad[6]; };
static_assert(sizeof(Row) == 0x20);
constexpr uint8_t ON_NO_TAB = 3;
size_t CatalogSize() { return B ? (size_t)At<uint64_t>((uintptr_t)ml->game + B->store + 8) : 0; }
static void CatalogBody(std::vector<Listed>* v) {
    const Row* rows = At<Row*>((uintptr_t)ml->game + B->store); const size_t n = CatalogSize(); if (!rows || n > 8192) return;
    for (size_t i = 0; i < n; i++) if (rows[i].name && rows[i].title && *rows[i].name) v->push_back({ rows[i].name, rows[i].title, rows[i].made << 8 | rows[i].kind });
}
std::vector<Listed> Catalog() { std::vector<Listed> v; if (B) CatalogBody(&v); return v; }
static int (*station_cb)(uintptr_t);
void OnStation(int (*fn)(uintptr_t)) { station_cb = fn; }
static int Station(uintptr_t site) { __try { return station_cb ? station_cb(site) : 2; } __except (EXCEPTION_EXECUTE_HANDLER) { return 2; } }
static bool company_store = false;                                // the game's own board under a company: fittings and paint only
static uintptr_t Store(uintptr_t a, uintptr_t b, uintptr_t c, uint8_t d) {
    const int s = Station(b); if (s < 2) return (uintptr_t)s; company_store = s == 3;
    Row* rows = At<Row*>((uintptr_t)ml->game + B->store);
    const uint64_t n = At<uint64_t>((uintptr_t)ml->game + B->store + 8);
    static uint8_t was[4096];
    if (!rows || n > sizeof was || !company_store) return orig_store(a, b, c, d);
    for (uint64_t i = 0; i < n; i++) if (was[i] = rows[i].kind; rows[i].made) rows[i].kind = ON_NO_TAB;
    __try { return orig_store(a, b, c, d); } __finally {
        if (At<Row*>((uintptr_t)ml->game + B->store) == rows) for (uint64_t i = 0; i < n; i++) rows[i].kind = was[i];
    }
}
int Make(uintptr_t site, const char* item) {
    if (!B) return -1;
    const Text t = Str(item);
    __try {
        const int i = Fn<int (*)(uintptr_t, const Text*)>(B->make)(site, &t);
        // it must be the player's, or the game will neither send it back nor list it
        if (i >= 0 && Machine(site, i)) Fn<void (*)(uintptr_t, uint64_t, int)>(B->give)(site, (uint64_t)i, At<int>(site + B->player));
        return i;
    } __except (EXCEPTION_EXECUTE_HANDLER) { ml->Log(mod, "making %s failed", item); return -1; }
}
// The game's own way of setting down leaves some 10 cm of air under the thing; this one takes the height too.
bool Put(uintptr_t site, int machine, float x, float y, float z, float yaw) {
    if (!std::isfinite(x + y + z + yaw)) return false;
    if (!B || machine < 0) return false;
    alignas(32) const double p[4] = { x, y, z, z };
    __try { Fn<void (*)(uintptr_t, uint64_t, const double*, float, void*)>(B->place_at)(site, (uint64_t)machine, p, yaw, nullptr); return true; } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
// The game takes a recovery fee for a machine that was moved. Ours to send away costs nothing: the fee is 0 while our own call runs.
static void SendFree(uintptr_t site, int machine, Text* t) {
    float& fee = At<float>(site + B->recovery); const float was = fee;
    if (!(was >= 0 && was < 1e6f)) { ml->Log(mod, "the recovery fee is not where it was expected: nothing is sent back"); return; }
    __try { fee = 0; Fn<int (*)(uintptr_t, int, void*)>(B->send_back)(site, machine, t); } __finally { fee = was; }
}
static struct { uintptr_t site = 0; double own = 0, shown = 0, sums[4] = {}, read = 0; double* start = nullptr; } till;       // site 0: the player's own balance is in place
static double AccountRead(uintptr_t a, uintptr_t b, uintptr_t c, uintptr_t d) {      // a map opens
    till.site = 0; till.read = orig_read(a, b, c, d);
    till.start = B && Matches(ml->game, B->keeps_start) ? (double*)((uintptr_t)_AddressOfReturnAddress() + 8 + B->account_start) : nullptr;
    return till.read;
}
static void AccountWrite0(uintptr_t p, double had) { orig_write[0](p, till.site ? till.own : had); }
static void AccountWrite1(uintptr_t p, double had) { orig_write[1](p, till.site ? till.own : had); }
// In another's game the player's own money is kept aside and the balance is not his: neither is touched then, and if it was the company's that went aside, his own goes there
static bool Aside(uintptr_t t) {
    if (!B->aside || !At<uint8_t>(t + B->aside)) return false;
    double& own = At<double>(t + B->own); if (till.site && own == till.shown) own = till.own;
    till.site = 0; return true;
}
bool Till(uintptr_t site, int64_t cents, int64_t moved[TILL_KINDS]) {
    for (int k = 0; k < TILL_KINDS; k++) moved[k] = 0;
    if (!B) return false;
    __try {
        const uintptr_t t = In(site, B->till); if (!t || Aside(t)) return false;
        double *a = &At<double>(t + B->balance), *sums = &At<double>(t + B->sums);
        const double now = *a, want = (double)cents / 100;
        if (!std::isfinite(now) || std::fabs(now) > 1e13) return false;
        if (till.site != site) {
            till.site = site; till.own = now; memcpy(till.sums, sums, sizeof till.sums); *a = till.shown = want;
            if (till.start && (uintptr_t)till.start > (uintptr_t)_AddressOfReturnAddress() && *till.start == till.read) *till.start = want - (sums[0] + sums[1] - sums[2] - sums[3]);     // so the list adds up. Only while that caller still runs
            till.start = nullptr; return false;
        }
        const int64_t all = std::llround((now - till.shown) * 100);
        if (all) {
            int64_t rest = all;
            for (int k = 0; k < 4; k++) { const int64_t part = std::llround((sums[k] - till.sums[k]) * 100) * (k < 2 ? 1 : -1); moved[k] = part; rest -= part; }
            moved[TILL_SHOP] = rest; memcpy(till.sums, sums, sizeof till.sums);
            till.shown = now; return true;                        // the next call shows the company's money with this in it
        }
        if (std::fabs(want - till.shown) > .001) {
            if (want > till.shown) { sums[0] += want - till.shown; till.sums[0] = sums[0]; }          // a contract paid: under jobs in the pause menu's list. What Economy spends is under shop
            *a = till.shown = want;
        }
        return false;
    } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
void TillBack(uintptr_t site) {
    if (!B || !till.site || till.site != site) return;
    __try { if (const uintptr_t t = In(site, B->till); t && !Aside(t)) At<double>(t + B->balance) = till.own; } __except (EXCEPTION_EXECUTE_HANDLER) {}
    till.site = 0;
}
static std::string FirstName(const uintptr_t* m, int n) { char t[96]; std::string all; for (int i = 0; i < n; i++) if (Name(m[i], t, sizeof t)) { ml->Log(mod, "on it: %s", t); if (all.empty()) all = t; } return all; }
bool SendBack(uintptr_t site, int machine, char* why, int n) {
    if (n > 0) *why = 0;
    if (!B || machine < 0) return false;
    Text t{ nullptr, 0, {} }; t.p = t.buf;
    __try {
        SendFree(site, machine, &t);
        if (t.n && t.n < (uint64_t)n) { memcpy(why, t.p, (size_t)t.n); why[t.n] = 0; }
        if (t.p != t.buf) Fn<void (*)(uintptr_t, uint64_t)>(B->free_sized)((uintptr_t)t.p, *(uint64_t*)t.buf + 1);
    } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
    return !Machine(site, machine);
}

static int OnIt(uintptr_t site, uintptr_t m, uintptr_t found[16]) {
    int n = 0;
    __try {
        const uint64_t count = At<uint64_t>(site + B->mounted + 8); const uintptr_t list = At<uintptr_t>(site + B->mounted);
        for (uint64_t i = 0; list && i < count && i < 4096 && n < 16; i++) if (const uintptr_t p = At<uintptr_t>(list + i * 8); p && p != m && At<uintptr_t>(p + B->holder) == m) found[n++] = p;
    } __except (EXCEPTION_EXECUTE_HANDLER) { return 0; }
    return n;
}
std::string Holds(uintptr_t site, int machine) {
    const uintptr_t m = machine < 0 ? 0 : Machine(site, (size_t)machine); uintptr_t found[16];
    return m ? FirstName(found, OnIt(site, m, found)) : "";
}

int Mounted(uintptr_t site, uintptr_t m, uintptr_t out[16]) { return B && m ? OnIt(site, m, out) : 0; }

bool Yaw(uintptr_t site, size_t i, float* yaw) {
    // from the pose the game keeps per machine for drawing: its forward direction, after two positions
    constexpr size_t POSE = 0x160, FORWARD = 0x40;
    if (!B || i >= At<uint64_t>(site + B->poses + 8)) return false;
    float f[3];
    __try { memcpy(f, (void*)(At<uintptr_t>(site + B->poses) + i * POSE + FORWARD), sizeof f); } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
    if (!(std::fabs(std::hypot(f[0], f[1], f[2]) - 1) < 0.01f)) return false;
    *yaw = std::atan2(f[0], f[2]);                                // where its +z points
    return true;
}

int Vehicles(uintptr_t site) {
    if (!B) return -1;
    __try { return Fn<int (*)(uintptr_t)>(B->vehicles)(site); } __except (EXCEPTION_EXECUTE_HANDLER) { return -1; }
}

// ---- rocks: 0x480 bytes each, side by side
constexpr size_t ROCK = 0x480, MATERIAL = 0x178;
struct Points { const float* p; uint64_t n, room; };
size_t Rocks(uintptr_t site) { return B ? (size_t)At<uint64_t>(site + B->rocks + 8) : 0; }
static uintptr_t Rock(uintptr_t site, size_t i) { return i < Rocks(site) ? At<uintptr_t>(site + B->rocks) + i * ROCK : 0; }
bool RockAt(uintptr_t site, size_t i, Pose* out) {
    const uintptr_t r = Rock(site, i);
    if (!r || At<int>(r) == -1) return false;
    alignas(32) Pose p{};
    __try { Fn<void (*)(Pose*, uintptr_t, uint32_t)>(B->body_at)(&p, site + B->physics, At<uint32_t>(r)); } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
    *out = p;
    return std::isfinite(p.at[0]) && std::isfinite(p.at[1]) && std::isfinite(p.at[2]);
}
// A tree is a body of the game's physics (Jolt, in doubles) that stands still until it is felled: marked 3 where others have 0
static size_t TreesBody(uintptr_t site, const double at[3], double within, Trunk* out, size_t room) {
    size_t n = 0;
    __try {
        const uintptr_t sys = At<uintptr_t>(At<uintptr_t>(site + B->physics + 0x28) + 0x38);
        const uint64_t all = At<uint64_t>(sys + 0x10);
        const uintptr_t* list = At<uintptr_t*>(sys + 0x20);
        if (all > 200000) return 0;
        for (uint64_t i = 0; i < all && n < room; i++) {
            const uintptr_t b = list[i];
            if (!b || (b & 1) || !At<uintptr_t>(b + 0x58) || At<uint32_t>(b + 0x60) != 3) continue;
            const float *lo = &At<float>(b + 0x30), *hi = &At<float>(b + 0x40);
            const double x = (lo[0] + hi[0]) / 2., z = (lo[2] + hi[2]) / 2.;
            if (hi[1] - lo[1] < 2.5f || std::hypot(x - at[0], z - at[2]) > within) continue;
            out[n++] = { x, z };
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) { return 0; }
    return n;
}
std::vector<Trunk> Trees(uintptr_t site, const double at[3], double within) {
    std::vector<Trunk> v(4000);
    v.resize(B ? TreesBody(site, at, within, v.data(), v.size()) : 0);
    return v;
}
int Carried(uintptr_t site) {
    const uintptr_t arms = B ? In(site, B->arms) : 0; if (!arms) return -1;
    const int body = At<int>(arms + B->carried);
    if (body == -1) return -1;
    for (size_t i = 0; i < Rocks(site); i++) if (At<int>(Rock(site, i)) == body) return (int)i;
    return -1;
}
// What a piece is made of only sets how it slides and sounds; its weight is made up for below.
static int Stone(uintptr_t site) {
    const uintptr_t list = At<uintptr_t>(site + B->materials);
    const uint64_t n = At<uint64_t>(site + B->materials + 8);
    if (Rocks(site)) for (size_t i = 0; i < Rocks(site); i++) { const int m = At<int>(Rock(site, i) + 0x2C); if (m >= 0 && (uint64_t)m < n) return m; }
    int best = -1; float most = 0;
    for (uint64_t i = 0; i < n; i++) { const float d = At<float>(list + i * MATERIAL + 0xBC); if (d > most) { most = d; best = (int)i; } }
    return best;
}
static uint32_t FirstNumber() {                                    // the game wants a number it has not seen this session: each mod has a range of its own, by its name
    uint32_t h = 2166136261u; for (const char* c = mod; *c; c++) h = (h ^ (uint8_t)*c) * 16777619u; return 0x70000000u + ((h & 0x7FF) << 16);
}
bool AddPiece(uintptr_t site, const Half& h, float kg, const double at[3], float yaw) {
    if (!B) return false;
    static uint32_t number; if (!number) number = FirstNumber();
    const size_t before = Rocks(site);
    const int stone = Stone(site);
    if (stone < 0) return false;
    // The game reaches for a rock's corners (rock_carry.reach_m, 60 cm), so a long piece needs some all along it. Each ring
    // is a hair wider towards the middle, or the hull would drop the ones in between. The game keeps 1/127 of the size.
    static const float along[6] = { -1, -0.6f, -0.2f, 0.2f, 0.6f, 1 }, wide[6] = { 124, 126, 127, 127, 126, 124 };
    alignas(16) float corners[24][4] = {};
    for (int i = 0; i < 24; i++) {
        float* c = corners[i]; const int ring = i / 4;
        c[0] = (i & 1 ? h.x : -h.x) * wide[ring] / 127; c[1] = (i & 2 ? h.y : -h.y) * wide[ring] / 127; c[2] = c[3] = h.z * along[ring];
    }
    const Points pts{ &corners[0][0], 24, 24 };
    alignas(32) const double p[4] = { at[0], at[1], at[2], at[2] };
    alignas(16) const float q[4] = { 0, std::sin(yaw / 2), 0, std::cos(yaw / 2) }, half[4] = { h.x, h.y, h.z, h.z };
    const float stone_kg = 8 * h.x * h.y * h.z * At<float>(At<uintptr_t>(site + B->materials) + stone * MATERIAL + 0xBC) * At<float>(site + B->density);
    if (!(stone_kg > 0)) return false;
    // the routine always makes stone: its density is ours for the length of the call, and the rock's own factor keeps
    // the weight right when a save is loaded
    float& density = At<float>(site + B->density);
    const float was = density, factor = kg / stone_kg;
    density = was * factor;
    __try {
        Fn<void (*)(uintptr_t, uint32_t, const double*, const float*, const float*, int, int, const Points*, float)>(B->rock_make)(
            site, number++, p, q, half, stone, 0, &pts, 0);
    } __except (EXCEPTION_EXECUTE_HANDLER) { density = was; ml->Log(mod, "making a piece failed"); return false; }
    density = was;
    if (Rocks(site) != before + 1) return false;
    At<float>(Rock(site, before) + 0xB0) = factor;
    return true;
}
// Any mod's piece, not a rock of the map: it has the 24 corners given above, and a factor that makes up for its weight
bool PieceOf(uintptr_t site, size_t i, Half* half, float* kg) {
    if (!B) return false;
    __try {
        const uintptr_t r = Rock(site, i), list = At<uintptr_t>(site + B->materials); if (!r || !list || At<int>(r) == -1 || At<uint64_t>(r + 0x80) != 24) return false;
        const float factor = At<float>(r + 0xB0); const int stone = At<int>(r + 0x2C); if (!(factor > 0) || std::fabs(factor - 1) < 1e-4f || stone < 0 || (uint64_t)stone >= At<uint64_t>(site + B->materials + 8)) return false;
        const Half h = *half = { At<float>(r + 0x10), At<float>(r + 0x14), At<float>(r + 0x18) };
        *kg = 8 * h.x * h.y * h.z * At<float>(list + stone * MATERIAL + 0xBC) * At<float>(site + B->density) * factor; return *kg > 0 && std::isfinite(*kg);
    } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
bool RemoveRock(uintptr_t site, size_t i) {
    if (!Rock(site, i)) return false;
    const size_t before = Rocks(site);
    __try {
        if (Carried(site) == (int)i) Fn<void (*)(uintptr_t, const char*)>(B->rock_drop)(site, "it is built with");
        Fn<void (*)(uintptr_t, uint64_t)>(B->rock_remove)(site, i);
    } __except (EXCEPTION_EXECUTE_HANDLER) { ml->Log(mod, "removing a piece failed"); return false; }
    return Rocks(site) + 1 == before;
}

struct Grid { uint32_t w, h; float cell; int32_t ox, oz; };
static bool ReadGrid(uintptr_t site, Grid* g, uintptr_t* at) {
    if (!B) return false;
    *at = site + B->grid;
    *g = { At<uint32_t>(*at + 0x9C), At<uint32_t>(*at + 0xA0), At<float>(*at + 0xAC), At<int32_t>(*at + 0xBC), At<int32_t>(*at + 0xC0) };
    return g->w && g->h && g->w <= 16384 && g->h <= 16384 && g->cell > 0.01f && g->cell < 100;
}
bool Inside(uintptr_t site, float x, float z) {
    Grid g; uintptr_t at; __try { if (!ReadGrid(site, &g, &at)) return true; } __except (EXCEPTION_EXECUTE_HANDLER) { return true; }
    const float ix = std::floor(x / g.cell) - (float)g.ox, iz = std::floor(z / g.cell) - (float)g.oz; return ix >= 0 && iz >= 0 && ix < (float)g.w && iz < (float)g.h;
}
bool Extents(uintptr_t site, double e[4]) {
    Grid g; uintptr_t at; __try { if (!ReadGrid(site, &g, &at)) return false; } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
    e[0] = (double)g.ox * g.cell; e[1] = (double)g.oz * g.cell; e[2] = ((double)g.ox + g.w) * g.cell; e[3] = ((double)g.oz + g.h) * g.cell; return true;
}
float CellSize(uintptr_t site) { Grid g; uintptr_t at; if (!cells_ready) return 0; __try { return ReadGrid(site, &g, &at) ? g.cell : 0; } __except (EXCEPTION_EXECUTE_HANDLER) { return 0; } }
static bool ReadCell(uintptr_t site, double x, double z, uint32_t* n, uint8_t raw[32]) {      // 32 bytes: a base height, the materials of its layers at +0xC, five bits each and three of a state of the game's own, their thicknesses at +0x10
    Grid g; uintptr_t at; if (!cells_ready || !ReadGrid(site, &g, &at)) return false; const double ix = std::floor(x / g.cell) - g.ox, iz = std::floor(z / g.cell) - g.oz; if (!(ix >= 0 && iz >= 0 && ix < g.w && iz < g.h)) return false;
    *n = (uint32_t)iz * g.w + (uint32_t)ix; const uint8_t* p = Fn<const uint8_t* (*)(uintptr_t, uint32_t)>(B->cell)(at, *n); if (!p) return false; memcpy(raw, p, 32); return true;
}
bool Cell(uintptr_t site, double x, double z, economy::Sheet out[4], float* base) {
    uint32_t n; alignas(16) uint8_t raw[32]; __try { if (!ReadCell(site, x, z, &n, raw)) return false; } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
    memcpy(base, raw, 4); for (int i = 0; i < 4; i++) { out[i].material = raw[0xC + i] & 31; out[i].extra = raw[0xC + i] >> 5; memcpy(&out[i].thick, raw + 0x10 + 4 * i, 4); } return true;
}
bool SetCell(uintptr_t site, double x, double z, const economy::Sheet in[4]) {
    uint32_t n; alignas(16) uint8_t raw[32];
    __try {
        if (!ReadCell(site, x, z, &n, raw)) return false; const uint64_t many = At<uint64_t>(site + B->materials + 8);
        for (int i = 0; i < 4; i++) {
            if (!(in[i].thick >= 0) || !std::isfinite(in[i].thick) || in[i].material < 0 || in[i].material > 31 || (in[i].thick > 0 && (uint64_t)in[i].material >= many)) return false;
            raw[0xC + i] = (uint8_t)(in[i].material | (in[i].extra & 7) << 5); memcpy(raw + 0x10 + 4 * i, &in[i].thick, 4);
        }
        Fn<void (*)(uintptr_t, uint32_t, const void*)>(B->set_cell)(site + B->grid, n, raw); return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
// A bed is a small ground of its own: 0x108 its size in cells, 0x118 how large one is, 0x128 the cells, as the ground's; 0x190 the m3 of each material that is in no cell.
constexpr size_t BED = 0x340;
size_t Beds(uintptr_t site) { return beds_ready ? (size_t)At<uint64_t>(site + B->beds + 8) : 0; }
uintptr_t BedOwner(uintptr_t site, size_t bed) { if (bed >= Beds(site)) return 0; __try { return Fn<uintptr_t (*)(uintptr_t, uint32_t)>(B->bed_owner)(site, (uint32_t)bed); } __except (EXCEPTION_EXECUTE_HANDLER) { return 0; } }
static bool BedGrid(uintptr_t site, size_t bed, int* nx, int* nz, const uint8_t** cells, float d[2], const double** dust, size_t* dusts) {
    if (bed >= Beds(site)) return false;
    __try {
        const uintptr_t b = At<uintptr_t>(site + B->beds) + bed * BED; if (!At<uint8_t>(b)) return false;
        *nx = At<int>(b + 0x108); *nz = At<int>(b + 0x10C); d[0] = At<float>(b + 0x118); d[1] = At<float>(b + 0x11C); *cells = At<const uint8_t*>(b + 0x128); *dust = At<const double*>(b + 0x190); *dusts = (size_t)At<uint64_t>(b + 0x198);
        return *nx > 0 && *nz > 0 && *nx <= 512 && *nz <= 512 && *cells && At<uint64_t>(b + 0x130) == (uint64_t)*nx * (uint64_t)*nz && d[0] > .001f && d[0] < 5 && d[1] > .001f && d[1] < 5 && *dusts <= 64;
    } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
bool StoneOf(uintptr_t site, size_t i, Rubble* out) {
    if (!B) return false;
    __try {
        const uintptr_t r = Rock(site, i); if (!r || At<int>(r) == -1) return false; out->material = At<int>(r + 0x2C); out->m3 = At<double>(r + 0x20); for (int k = 0; k < 3; k++) out->half[k] = At<float>(r + 0x10 + 4 * k);
        return out->material >= 0 && (uint64_t)out->material < At<uint64_t>(site + B->materials + 8) && out->m3 > 0 && out->m3 < 1000 && out->half[0] > 0 && out->half[1] > 0 && out->half[2] > 0 && out->half[0] + out->half[1] + out->half[2] < 100;
    } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
// Where it is now: its three axes at 0x20, its middle in doubles at 0x60, half its size at 0x80
bool InBed(uintptr_t site, size_t bed, const double at[3], float half) {
    if (bed >= Beds(site)) return false;
    __try {
        const uintptr_t b = At<uintptr_t>(site + B->beds) + bed * BED; if (!At<uint8_t>(b)) return false; double own[3];
        for (int i = 0; i < 3; i++) { own[i] = 0; for (int k = 0; k < 3; k++) own[i] += (at[k] - At<double>(b + 0x60 + 8 * k)) * At<float>(b + 0x20 + 0x10 * i + 4 * k); }
        const float x = At<float>(b + 0x80), y = At<float>(b + 0x84), z = At<float>(b + 0x88); return std::fabs(own[0]) <= x && std::fabs(own[2]) <= z && own[1] >= -y && own[1] <= y + half;
    } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
static bool Copy(void* to, const void* from, size_t n) { __try { memcpy(to, from, n); return true; } __except (EXCEPTION_EXECUTE_HANDLER) { return false; } }
bool ReadBed(uintptr_t site, size_t bed, economy::Bed* out) {
    const uint8_t* cells; const double* dust; size_t dusts; float d[2]; *out = {}; if (!BedGrid(site, bed, &out->nx, &out->nz, &cells, d, &dust, &dusts)) return false;
    out->cell = (double)d[0] * d[1]; std::vector<uint8_t> raw((size_t)out->nx * (size_t)out->nz * 32); if (!Copy(raw.data(), cells, raw.size())) return false;
    out->cells.resize(raw.size() / 32); for (size_t i = 0; i < out->cells.size(); i++) { memcpy(out->cells[i].mat, &raw[i * 32 + 0xC], 4); memcpy(out->cells[i].thick, &raw[i * 32 + 0x10], 16); }
    if (dusts && dust) { out->dust.resize(dusts); if (!Copy(out->dust.data(), dust, dusts * 8)) out->dust.clear(); }
    return true;
}
static bool Lay(uintptr_t site, uint32_t bed, const void* record) { __try { return Fn<bool (*)(uintptr_t, uint32_t, const void*)>(B->bed_lay)(site, bed, record); } __except (EXCEPTION_EXECUTE_HANDLER) { ml->Log(mod, "laying a load failed"); return false; } }
bool LayBed(uintptr_t site, size_t bed, const economy::Bed& load) {
    economy::Bed now; if (!ReadBed(site, bed, &now) || now.nx != load.nx || now.nz != load.nz || load.cells.size() != now.cells.size()) return false;
    const size_t kinds = (size_t)At<uint64_t>(site + B->materials + 8); if (!kinds || kinds > 64) return false;
    std::vector<uint8_t> raw(load.cells.size() * 32); for (size_t i = 0; i < load.cells.size(); i++) { memcpy(&raw[i * 32 + 0xC], load.cells[i].mat, 4); memcpy(&raw[i * 32 + 0x10], load.cells[i].thick, 16); for (int k = 0; k < 4; k++) if ((load.cells[i].mat[k] & 31) >= kinds) return false; }
    std::vector<double> dust(load.dust); dust.resize(kinds);
    alignas(32) uint8_t record[0x140] = {}; auto Set = [&](size_t at, uint64_t v) { memcpy(record + at, &v, 8); };      // as the reader of saves fills it
    memcpy(record, &load.nx, 4); memcpy(record + 4, &load.nz, 4); const int none = -1; memcpy(record + 0x58, &none, 4);
    Set(0x20, (uint64_t)raw.data()); Set(0x28, load.cells.size()); Set(0x30, load.cells.size()); Set(0x88, (uint64_t)dust.data()); Set(0x90, kinds); Set(0x98, kinds);
    return Lay(site, (uint32_t)bed, record);
}
static bool NameAt(uintptr_t site, int number, char out[64]) { __try { if (number < 0 || (uint64_t)number >= At<uint64_t>(site + B->materials + 8)) return false; const char* s = At<const char*>(At<uintptr_t>(site + B->materials) + (size_t)number * MATERIAL); int i = 0; for (; i < 63 && s[i]; i++) out[i] = s[i]; out[i] = 0; return i > 0; } __except (EXCEPTION_EXECUTE_HANDLER) { return false; } }
std::string MaterialName(uintptr_t site, int number) { char s[64]; return B && NameAt(site, number, s) ? s : ""; }
static float OfMaterial(uintptr_t site, int number, size_t at) {
    if (!B || number < 0) return 0; __try { if ((uint64_t)number >= At<uint64_t>(site + B->materials + 8)) return 0; const float v = At<float>(At<uintptr_t>(site + B->materials) + (size_t)number * MATERIAL + at); return v > 0 && std::isfinite(v) ? v : 0; } __except (EXCEPTION_EXECUTE_HANDLER) { return 0; }
}
double Weight(uintptr_t site, int number) { return std::max(OfMaterial(site, number, 0xBC), OfMaterial(site, number, 0xC0)); }      // packed, and as it is tipped
double Worth(uintptr_t site, int number) { return Weight(site, number) / 1000 * OfMaterial(site, number, 0xC4); }      // its price is for a ton
double Loose(uintptr_t site, int number) { return OfMaterial(site, number, 0xC0); }
double TonPrice(uintptr_t site, int number) { return OfMaterial(site, number, 0xC4); }
size_t Materials(uintptr_t site) { if (!B) return 0; __try { const uint64_t n = At<uint64_t>(site + B->materials + 8); return n <= 64 ? (size_t)n : 0; } __except (EXCEPTION_EXECUTE_HANDLER) { return 0; } }
int Material(uintptr_t site, const char* name) {
    if (!B) return -1;
    __try {
        const uintptr_t list = At<uintptr_t>(site + B->materials); const uint64_t n = At<uint64_t>(site + B->materials + 8);
        for (uint64_t i = 0; i < n && i < 256; i++) { const Text& t = At<Text>(list + i * MATERIAL); if (t.n == strlen(name) && !memcmp(t.p, name, t.n)) return (int)i; }
    } __except (EXCEPTION_EXECUTE_HANDLER) {}
    return -1;
}

// ---- the map's own jobs. 0x00 what sort it is, 0x08 its name, 0x48 what the game writes on the bill when it is set
constexpr size_t DONE = 20;
size_t Tasks(uintptr_t site) {                                    // 0 while the two lists do not fit together, as when a map opens
    if (!B || !tasks_ready) return 0;
    __try { const uint64_t n = At<uint64_t>(site + B->tasks + 8); return n < 4096 && n == At<uint64_t>(In(site, B->task_state) + B->tasks_done + 8) ? (size_t)n : 0; } __except (EXCEPTION_EXECUTE_HANDLER) { return 0; }
}
bool TaskDone(uintptr_t site, size_t i) { __try { return At<int>(At<uintptr_t>(In(site, B->task_state) + B->tasks_done) + i * DONE) >= 0; } __except (EXCEPTION_EXECUTE_HANDLER) { return false; } }
static bool TaskAt(uintptr_t site, size_t i, int* kind, float* pays, char* out, size_t room) {
    __try {
        const uintptr_t t = At<uintptr_t>(site + B->tasks) + i * B->task_size; const Text& name = At<Text>(t + 8); if (!name.p || name.n >= room) return false;
        memcpy(out, name.p, (size_t)name.n); out[name.n] = 0; *kind = At<int>(t); *pays = At<float>(t + B->task_pays); return std::isfinite(*pays);
    } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
economy::Task TaskOf(uintptr_t site, size_t i) {
    int kind = 0; float pays = 0; char name[256] = ""; economy::Task t; if (!TaskAt(site, i, &kind, &pays, name, sizeof name)) return t;
    t.kind = kind; t.name = name; t.pays = std::llround((double)pays * 100); return t;
}
}
