#include "help.h"
#include "company/file.h"
#include "host.h"
#include "screen.h"
#include "ui.h"
#include <algorithm>
#include <cmath>

namespace help {
static const MLApi* ml() { static const MLApi* const api = MLBind(); return api; }
static bool shown = true; static std::string read;                // read: the folder the answer came from
std::string Key(const char* setting) { char s[32] = ""; ml()->KeyName(host::MOD, setting, s, sizeof s); return *s ? s : "not set"; }
static std::string File() { return host::Home() + "/view.toml"; }
static void Read() { if (read == host::Home()) return; read = host::Home(); std::string t, why; economy::Data d; shown = !economy::ReadFile(File(), &t) || !economy::Parse(t, &d, &why) || d.top.Flag("keys", true); }
static void Set(bool on) {
    shown = on; economy::Data d; std::string why; d.top.Set("keys", on); economy::SaveSafely(File(), economy::Write(d), &why);
    if (!on) ml()->Toast(("Key list hidden. " + Key("help") + " shows it again").c_str());
}
void Tick() { const bool key = ml()->KeyPressed(host::MOD, "help") != 0; if (host::Home().empty() || !host::Company().Founded()) return; Read(); if (key) Set(!shown); }

static void Row(const std::string& key, const char* does, float column) {
    const float k = paper::S(), x = ImGui::GetCursorPosX(), y = ImGui::GetCursorPosY(); ui::Text(paper::fBold, 19, key); ImGui::SetCursorPos(ImVec2(x + column * k, y));
    paper::Font f(paper::fLabel, 19); ImGui::PushStyleColor(ImGuiCol_Text, ui::Tint(paper::kInk)); ImGui::PushTextWrapPos(0); ImGui::TextUnformatted(does); ImGui::PopTextWrapPos(); ImGui::PopStyleColor();
}
void Frame() {
    MLImGui g; const PlannerApi* plan = host::Planner(); if (!shown || host::Map().empty() || !host::Company().Founded() || (plan && plan->IsOpen()) || !ml()->ImGui(&g)) return;
    paper::Begin(g); const float k = paper::S(); const ImVec2 all = ImGui::GetIO().DisplaySize;      // the left edge is Planner's
    ImGui::SetNextWindowPos(ImVec2(all.x - 12 * k, all.y * .5f), ImGuiCond_Always, ImVec2(1, .5f)); ImGui::SetNextWindowSize(ImVec2(270 * k, 0), ImGuiCond_Always); ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(13 * k, 11 * k)); ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(4 * k, 5 * k));
    if (ImGui::Begin("##economy_keys", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoBackground)) {
        const ImVec2 a = ImGui::GetWindowPos(), s = ImGui::GetWindowSize(); ImDrawList* dl = ImGui::GetWindowDrawList(); dl->PushClipRectFullScreen(); paper::Paper(dl, a, ImVec2(a.x + s.x, a.y + s.y)); dl->PopClipRect();
        ui::Text(paper::fBlack, 22, "ECONOMY"); { const ImVec2 p = ImGui::GetCursorScreenPos(); dl->AddRectFilled(p, ImVec2(p.x + ImGui::GetContentRegionAvail().x, p.y + paper::Px(2)), paper::kInk); ImGui::Dummy(ImVec2(1, 5 * k)); }
        Row(Key("company"), "Your company", 60); Row(Key("help"), "Hide this list", 60);
    }
    ImGui::End(); ImGui::PopStyleVar(2);
}
// What the contract here asks for, where the game lists its own jobs. Those rest meanwhile.
void Goals() {
    MLImGui g; const economy::Contract* c = host::Map().empty() || !host::Company().Founded() ? nullptr : host::Company().Active(host::Map()); const PlannerApi* plan = host::Planner(); if (!c || !game::ListShown() || (plan && plan->IsOpen()) || !ml()->ImGui(&g)) return;
    paper::Begin(g); const float k = paper::S(); const ImVec2 all = ImGui::GetIO().DisplaySize; ImGui::SetNextWindowPos(ImVec2(all.x - 12 * k, 12 * k), ImGuiCond_Always, ImVec2(1, 0)); ImGui::SetNextWindowSize(ImVec2(350 * k, 0), ImGuiCond_Always);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(14 * k, 11 * k)); ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(4 * k, 4 * k));
    if (ImGui::Begin("##economy_goals", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoBackground)) {
        const ImVec2 a = ImGui::GetWindowPos(), s = ImGui::GetWindowSize(); ImDrawList* dl = ImGui::GetWindowDrawList(); dl->PushClipRectFullScreen(); paper::Paper(dl, a, ImVec2(a.x + s.x, a.y + s.y)); dl->PopClipRect();
        { paper::Font f(paper::fBold, 21); for (const std::string& l : ui::Lines(c->name, ImGui::GetContentRegionAvail().x)) ImGui::TextUnformatted(l.c_str()); } if (!c->client.empty()) ui::Dim("For " + c->client);
        { const ImVec2 p = ImGui::GetCursorScreenPos(); dl->AddRectFilled(p, ImVec2(p.x + ImGui::GetContentRegionAvail().x, p.y + paper::Px(2)), paper::kInk); ImGui::Dummy(ImVec2(1, 5 * k)); }
        for (const economy::Goal& q : c->goals) {
            ui::Note(q.text, q.Met() ? paper::kMuted : paper::kInk); if (q.Met()) { ui::Row("", "done", paper::kMuted); continue; }
            ui::Row("", q.have < 0 ? "not measured yet" : ui::Count(q.have) + (q.most ? ", at most " : " of ") + ui::Count(q.need));
            if (!q.most) { const ImVec2 p = ImGui::GetCursorScreenPos(); const float w = ImGui::GetContentRegionAvail().x, h = 5 * k, part = q.need > 0 ? (float)std::clamp(q.have / q.need, 0., 1.) : 0; dl->AddRectFilled(p, ImVec2(p.x + w, p.y + h), paper::Col(paper::kInk, .15f)); dl->AddRectFilled(p, ImVec2(p.x + w * part, p.y + h), paper::kInk); ImGui::Dummy(ImVec2(w, h + 3 * k)); }
        }
        if (c->hours > 0) { const double left = c->hours - c->worked; ui::Row(left >= 0 ? "Time left" : "Late by", ui::Hours(std::fabs(left)), left < 0 ? paper::kRed : paper::kInk); }
        ui::Row("Pays", economy::Dollars(c->pays - c->Off())); if (c->Ready()) ui::Note("The work is done. Hand it over on BidBoard, " + Key("company") + ".", paper::kInk);
    }
    ImGui::End(); ImGui::PopStyleVar(2);
}

void Page() {
    auto Part = [](const char* title, const std::string& text) { ui::Sub(title); ui::Note(text, paper::kInk); };
    ui::Sub("Keys"); ui::Row("Open and close this window", Key("company")); ui::Row("Show and hide the key list at the edge of the screen", Key("help")); ui::Row("Put down the delivery flag, or mark a corner of an area of your headquarters", Key("mark"));
    if (ui::Button(shown ? "Hide the key list" : "Show the key list")) Set(!shown);
    ui::Note("The keys can be changed in mod_configs\\economy.ini in the game's folder.");
    Part("Money", "The money you see is the company's, on every map. The map's own jobs, material you sell, recovery and deliveries all go through it. A job is paid once: if you load an older save and do it again, it brings nothing.");
    Part("Finding a site", "Diggle lists every site and searches what the shops sell. Credit Quarry shows your money, your loans and every bank. The star beside the address puts a site in the bookmark bar.");
    Part("Getting machines", "Buy them new or used, or hire them by the hour. You can own as many as you can pay for. The game has room for 20 vehicles and trailers on one map. What you buy is set down near you, or waits at the depot until you ask for it under Fleet.");
    Part("Loose material", "Pit & Pile sells sand, gravel and dirt by the m3. Say how much, then look at the spot where you want it and press " + Key("mark") + ". You pay then, and it is tipped at the flag. Keep clear of it: it does not come down while you stand there.");
    Part("Work", "On BidBoard you name a price for a job. If you win it, sign it and go to its map. When all that is asked for is there, hand it over on BidBoard. Hours count only while you are on that map. The goals stand at the top right of the screen, and the map's own jobs rest until the contract is done. Most jobs come with other mods, and a job shows which mod it needs.");
    Part("Going to a site", "Go to the site opens a packing list with all your machines and what each costs to haul. Tick what comes along. The map's own machines can be left there or cleared out. When the job is done, the same list takes home what you tick.");
    Part("Moving machines", "Under Fleet, send a machine to another map. What lies in its bed and on it goes along. Get out of it first. It is set down near you when you get to that map.");
    Part("Headquarters", "On your home map you can mark areas. A yard makes building goods cheaper, an office lets you run more contracts at once.");
    Part("Loans", "A day is 8 hours of work. After each day a payment is taken. Miss too many and the bank takes a machine.");
    Part("Saves", "The company has one file of its own. Loading an older save of a map does not bring back money that is spent, or machines that are sold.");
}
}
