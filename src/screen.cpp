#include "screen.h"
#include "game/game.h"
#include "host.h"
#include "help.h"
#include "hq.h"
#include "loose.h"
#include "border.h"
#include "browser.h"
#include "pages.h"
#include "ui.h"
#include <algorithm>
#include <atomic>

namespace screen {
static const MLApi* ml; static const char* MOD;
static bool open = false, fresh = false, at_edge = false;         // at_edge: opened from the card at the edge of the map
// The station: the game asks each picture whether its screen stays. Ours is drawn in its place, in the loader's frame.
static ULONGLONG asked = 0; static bool leave = false, fittings = false, plain = false;

// Escape closes our window and nothing else: while it is open the game's window does not get to see the key.
static std::atomic<bool> hold{ false }, escaped{ false }; static WNDPROC game_proc = nullptr;
static LRESULT CALLBACK Proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    static bool down = false;                                     // its release belongs to us as well, though the window may be shut by then
    if (w == VK_ESCAPE && (m == WM_KEYDOWN || m == WM_KEYUP)) { if (m == WM_KEYDOWN && hold) { if (!down) escaped = true; down = true; return 0; } if (m == WM_KEYUP && down) { down = false; return 0; } }
    return CallWindowProcW(game_proc, h, m, w, l);
}
static void Watch() {
    if (game_proc) return; HWND h = nullptr;
    EnumWindows([](HWND w, LPARAM out) -> BOOL { DWORD id = 0; GetWindowThreadProcessId(w, &id); if (id != GetCurrentProcessId() || !IsWindowVisible(w) || GetWindow(w, GW_OWNER)) return TRUE; *(HWND*)out = w; return FALSE; }, (LPARAM)&h);
    if (h) game_proc = (WNDPROC)SetWindowLongPtrW(h, GWLP_WNDPROC, (LONG_PTR)Proc);
}
static void Show(bool on) { Watch(); escaped = false; hold = on; open = on; fresh = on; ui::Unsure(); if (on) { hq::Start(""); loose::Stop(); } ml->FreeMouse(MOD, on); }
void Close() { if (GetTickCount64() - asked < 300) leave = true; if (open) Show(false); }
static int Station(uintptr_t) {
    if (plain || !host::Company().Founded() || !host::Usable(nullptr)) return 2;
    const ULONGLONG t = GetTickCount64(); if (t - asked > 300) { leave = fittings = false; fresh = true; browser::Go("office/fleet"); } asked = t;
    if (leave) { leave = false; asked = 0; return 1; } return fittings ? 3 : 0;
}
void Init(const MLApi* api, const char* mod) { ml = api; MOD = mod; game::OnStation(Station); }
void Site() { if (open) Show(false); asked = 0; at_edge = false; }
void Tick() { if (!ml->KeyPressed(MOD, "company")) return; const PlannerApi* plan = host::Planner(); if (open) Show(false); else if (!host::Map().empty() && !(plan && plan->IsOpen())) {
    at_edge = border::Answer(); if (host::Company().Founded()) { if (at_edge) browser::Go("office/leave"); else if (browser::Here() == "office/leave") browser::Go("office"); } Show(true); } }
void AtEdge() { const PlannerApi* plan = host::Planner(); if (open || host::Map().empty() || (plan && plan->IsOpen())) return; at_edge = true; if (host::Company().Founded()) browser::Go("office/leave"); Show(true); }
bool IsOpen() { return open || GetTickCount64() - asked < 300; }
void Open(const std::string& address) { if (host::Map().empty() || !host::Company().Founded()) return; browser::Go(address); if (!IsOpen()) Show(true); }
void Frame(uintptr_t site) {
    MLImGui g; const bool station = GetTickCount64() - asked < 300; if (!station && !open) { help::Goals(); help::Frame(); hq::Frame(); loose::Frame(site); return; } if (!ml->ImGui(&g)) return;
    if (host::Map().empty()) { if (open) Show(false); return; }
    ImGui::SetNextFrameWantCaptureKeyboard(true);                  // or a word one types works the game and other mods as well
    paper::Begin(g); const float k = paper::S(); const ImVec2 all = ImGui::GetIO().DisplaySize; constexpr ImGuiWindowFlags FLAGS = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse;
    if (station && fittings) {                                    // the game's own board, for paint and fittings, with a way back
        ImGui::SetNextWindowPos(ImVec2(all.x * .5f, 34 * k), ImGuiCond_Always, ImVec2(.5f, 0)); ImGui::SetNextWindowSize(ImVec2(300 * k, 0));
        if (ImGui::Begin("##economy_back", nullptr, FLAGS | ImGuiWindowFlags_NoMove)) { paper::Sheet(); if (paper::Button("Back to the company's board", ImVec2(ImGui::GetContentRegionAvail().x, 0), true)) fittings = false; } ImGui::End(); return;
    }
    std::string why; const bool usable = host::Usable(&why), web = usable && host::Company().Founded(); ui::Style style;
    ImGui::SetNextWindowSize(web ? ImVec2(std::min(1080 * k, all.x - 40 * k), std::min(860 * k, all.y - 50 * k)) : ImVec2(700 * k, std::min(760 * k, all.y - 60 * k)), ImGuiCond_Always);
    static bool was_web = false; if (web != was_web) { was_web = web; fresh = true; }      // another size: in the middle again
    if (fresh) { ImGui::SetNextWindowPos(ImVec2(all.x * .5f, all.y * .5f), ImGuiCond_Always, ImVec2(.5f, .5f)); ImGui::SetNextWindowFocus(); fresh = false; }
    bool close = false; pages::Where w; w.site = site; w.station = station; if (station) w.fit = &fittings;
    if (ImGui::Begin("##economy_company", nullptr, FLAGS)) {
        if (web) { close = browser::Frame(w, "Close"); paper::KeepOnScreen(0); }
        else if (at_edge && usable) { paper::Sheet(); close = paper::Title("LEAVE THIS MAP", "Close"); pages::Said(); if (ImGui::BeginChild("##leave")) close |= pages::Leave(w); ImGui::EndChild(); paper::KeepOnScreen(); }
        else { paper::Sheet(); close = paper::Title("FOUND A COMPANY", "Close"); if (!usable) { ui::Note("The company's file cannot be read, so nothing is changed in it:"); ui::Note(why, paper::kRed); } else pages::Founding(w); paper::KeepOnScreen(); }
    }
    ImGui::End(); if (escaped.exchange(false)) { if (ImGui::GetIO().WantTextInput) ImGui::ClearActiveID(); else close = true; }
    if (close) Close();
}
}
