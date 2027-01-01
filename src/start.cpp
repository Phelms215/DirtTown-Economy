#include "start.h"
#include "browser.h"
#include "catalog.h"
#include "game/game.h"
#include "host.h"
#include "pages.h"
#include "ui.h"
#include <algorithm>

namespace start {
using namespace economy;
static std::vector<host::Firm> firms; static bool plain = false, founding = false; static ULONGLONG last = 0, up_at = 0;

static void List(const std::vector<game::SiteRow>& rows) {
    std::string enter, close;
    if (firms.empty()) ui::Note("There is no company yet. A company has a home map, money and machines of its own, and takes work on other maps.");
    for (const auto& f : firms) {
        ImGui::PushID(f.slug.c_str()); ui::Text(paper::fBold, paper::kTitle * .8f, f.name);
        if (!f.bad.empty()) ui::Note("Its file cannot be read: " + f.bad, paper::kRed);
        else {
            ui::Row("Money", Dollars(f.money), f.money < 0 ? paper::kRed : paper::kInk); if (f.owed) ui::Row("Owed to banks", Dollars(f.owed), paper::kRed);
            ui::Row("Home map", host::MapName(f.home)); ui::Row("Machines", std::to_string(f.machines)); ui::Row("Contracts under way", std::to_string(f.jobs));
            if (ui::Button("Enter", true)) enter = f.slug; ImGui::SameLine();
        }
        if (ui::Sure("close" + f.slug, "Close it down", "Sure? It goes off this list")) close = f.slug;
        paper::Rule(); ImGui::PopID();
    }
    if (ui::Button("Found a company", firms.empty())) founding = true;
    ImGui::SameLine(); if (ui::Button("Play without a company")) { plain = true; host::Exit(); }
    ui::Note("That is the game's own menu, with your own money. A save that belongs to a company still opens with that company. A company you close down leaves this list for good.");
    if (!enter.empty() && host::Enter(enter)) { host::Arrived(rows); browser::Fresh(); }
    if (!close.empty()) { if (!host::Close(close)) pages::Say("Its folder could not be moved"); firms = host::Firms(); }
}
static void Frame(const std::vector<game::SiteRow>& rows, bool* cover, game::Choice* c) {
    MLImGui g; if (GetModuleHandleA("infra_core.dll") || !game::MenuImGui(&g)) return;      // the old Core has the same screen
    const ULONGLONG t = GetTickCount64(); if (t - last > 1000) {  // the start screen has just come up
        std::string any; for (const auto& r : rows) for (const auto& s : r.saves) if (any.empty()) any = s.file;
        host::AtStart(); host::Root(any); host::Adopt(rows); host::Arrived(rows); firms = host::Firms(); founding = false; ui::Unsure(); up_at = t; if (!host::Next().empty() && host::Slug().empty()) plain = true;      // played without a company, and on to another map the same way
    }
    last = t; paper::Begin(g); ui::Style style; const float k = paper::S(); const ImVec2 all = ImGui::GetIO().DisplaySize;
    constexpr ImGuiWindowFlags FLAGS = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse;
    if (plain) {
        if (c->what != game::Choice::NONE) { host::Chose(false); host::Next(""); } else if (!host::Next().empty() && t - up_at > 1500) { pages::Where w; w.rows = &rows; w.go = c; pages::Onward(w, true); }
        ImGui::SetNextWindowPos(ImVec2(all.x * .5f, all.y - 14 * k), ImGuiCond_Always, ImVec2(.5f, 1)); ImGui::SetNextWindowSize(ImVec2(230 * k, 0));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(8 * k, 8 * k));
        if (ImGui::Begin("##economy_companies", nullptr, FLAGS)) { const ImVec2 a = ImGui::GetWindowPos(), s = ImGui::GetWindowSize(); paper::Paper(ImGui::GetWindowDrawList(), a, ImVec2(a.x + s.x, a.y + s.y)); if (paper::Button("Your companies", ImVec2(ImGui::GetContentRegionAvail().x, 0), true)) { plain = false; firms = host::Firms(); } }
        ImGui::End(); ImGui::PopStyleVar(); return;
    }
    *cover = true; c->what = game::Choice::NONE; pages::Where w; w.rows = &rows; w.go = c; if (!host::Next().empty() && t - up_at > 1500) pages::Onward(w);      // the last map is written by now
    ImGui::SetNextWindowPos(ImVec2(all.x * .37f, all.y * .045f), ImGuiCond_Always); ImGui::SetNextWindowSize(ImVec2(all.x * .605f, all.y * .925f), ImGuiCond_Always);
    if (ImGui::Begin("##economy_menu", nullptr, FLAGS)) {
        const bool in = !host::Slug().empty(); std::string why; const bool usable = host::Usable(&why); if (!(in && usable)) paper::Sheet(); char up[64]; paper::Upper(in ? host::Company().name.c_str() : founding ? "Found a company" : "Your companies", up, sizeof up);
        if (in && usable) { if (browser::Frame(w, "Back to your companies")) { founding = false; host::Exit(); firms = host::Firms(); } }
        else if (!in && !founding) { ui::Gap(4); ui::Text(paper::fBlack, paper::kTitle, up); paper::Rule(); pages::Said(); if (ImGui::BeginChild("##list")) List(rows); ImGui::EndChild(); }
        else if (paper::Title(up, "Back to your companies")) { founding = false; host::Exit(); firms = host::Firms(); }
        else if (!in) { if (pages::Founding(w)) founding = false; }
        else ui::Note("The company's file cannot be read, so nothing is changed in it: " + why, paper::kRed);
    }
    ImGui::End(); host::Leave();
}
void Init(const MLApi* a, const char* mod) { if (game::MenuInit(a, mod)) game::OnMenu(Frame); }
}
