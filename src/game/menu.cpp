// The start screen. The game draws it and is told what was chosen: {what, which map, which save}. We look at its list, draw over it,
// and may give that answer ourselves.
#include "game.h"
#include "imgui.h"
#include "imgui_internal.h"
#include <cstdio>

namespace game {
struct Text { const char* p; uint64_t n; char buf[16]; };
struct Answer { int what; uint64_t site, save; Text text; uint64_t more; uint8_t flag; };
using MenuFn = Answer* (*)(Answer*, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t);
constexpr int NEW_GAME = 1, LOAD_SAVE = 8;                        // the ones we give
static MenuFn next; static const MLApi* ml; static const char* mod; static const GameBuild* B;
static void (*cb)(const std::vector<SiteRow>&, bool*, Choice*);

static std::string Str(uintptr_t p) { const Text& t = At<Text>(p); return t.p && t.n < 1024 ? std::string(t.p, (size_t)t.n) : ""; }
static std::vector<SiteRow> Rows(uintptr_t state) {
    std::vector<SiteRow> v; const uintptr_t first = At<uintptr_t>(state); const uint64_t n = At<uint64_t>(state + 8); if (!first || n > 2000) return v;
    for (uint64_t i = 0; i < n; i++) {
        const uintptr_t r = first + i * B->menu_rows; SiteRow s{ Str(r), Str(r + 0x20), Str(r + 0x40), At<uint8_t>(r + 0xD2) ? At<uint64_t>(r + 0xD8) : 0, {} };
        const uintptr_t sv = At<uintptr_t>(r + 0xA0); const uint64_t m = At<uint64_t>(r + 0xA8);
        for (uint64_t k = 0; sv && k < m && k < 500; k++) s.saves.push_back({ Str(sv + k * B->menu_saves), Str(sv + k * B->menu_saves + 0x20), Str(sv + k * B->menu_saves + 0x40), Str(sv + k * B->menu_saves + 0x60) });
        v.push_back(std::move(s));
    }
    return v;
}
static void Ours(Answer* a, uintptr_t state) {
    for (uint32_t p : B->menu_pages) if (At<uint8_t>(state + p)) return;
    const std::vector<SiteRow> rows = Rows(state); bool cover = false;
    Choice c{ a->what == NEW_GAME ? Choice::NEW : a->what == LOAD_SAVE ? Choice::LOAD : Choice::NONE, (int)a->site, (int)a->save }; const Choice was = c;
    cb(rows, &cover, &c);
    if (!cover && c.what == was.what) return;
    if (a->what && a->what <= 0x10) { a->what = 0; a->site = a->save = 0; }      // what its hidden list and ticket would do; settings, mods and leaving are above
    if (c.what != Choice::NONE && c.site >= 0 && c.site < (int)rows.size()) { a->what = c.what == Choice::NEW ? NEW_GAME : LOAD_SAVE; a->site = (uint64_t)c.site; a->save = (uint64_t)c.save; }
}
static Answer* Menu(Answer* out, uintptr_t renderer, uintptr_t b, uintptr_t state, uintptr_t d, uintptr_t e, uintptr_t f) {
    Renderer(renderer); Answer* r = next(out, renderer, b, state, d, e, f);
    __try { Ours(out, state); } __except (EXCEPTION_EXECUTE_HANDLER) { static bool said; if (!said) { said = true; ml->Log(mod, "the start screen failed: the game's own stays"); } cb = [](const std::vector<SiteRow>&, bool*, Choice*) {}; }
    return r;
}
bool MenuInit(const MLApi* api, const char* m) {
    ml = api; mod = m; B = FindBuild(ml->game_id);
    const bool ok = B && ml->HookCall(mod, B->menu.site, B->menu.target, (void*)&Menu, (void**)&next);
    if (!ok) ml->Log(mod, "the game's own start screen stays"); return ok;
}
bool OnMenu(void (*fn)(const std::vector<SiteRow>&, bool*, Choice*)) { cb = fn; return next != nullptr; }
bool MenuImGui(MLImGui* o) {
    if (!B) return false;
    const uintptr_t g = (uintptr_t)ml->game; ImGuiContext* ctx = At<ImGuiContext*>(g + B->imgui); if (!ctx || !ctx->WithinFrameScope) return false;
    o->context = ctx; o->alloc = At<void* (*)(size_t, void*)>(g + B->imgui_alloc); o->free = At<void (*)(void*, void*)>(g + B->imgui_free); o->user = At<void*>(g + B->imgui_user);
    ImFont* base = ctx->Font; auto find = [&](const char* file) -> void* { for (ImFont* f : ctx->IO.Fonts->Fonts) for (ImFontConfig* c : f->Sources) if (c && !_strnicmp(c->Name, file, strlen(file))) return f; return base; };
    o->font_bold = find("Roboto-Bold"); o->font_regular = find("Roboto-Regular"); o->font_black = find("Roboto-Black"); o->font_mono = find("CourierPrime-Regular"); o->font_mono_bold = find("CourierPrime-Bold");
    const float h = ctx->IO.DisplaySize.y; o->scale = h < 800 ? .8f : h < 1300 ? 1.f : h < 1700 ? 1.25f : h < 2000 ? 1.5f : 2.f;
    return true;
}
}
