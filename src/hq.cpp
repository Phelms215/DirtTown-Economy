#include "hq.h"
#include "game/game.h"
#include "help.h"
#include "host.h"
#include "ui.h"
#include <cmath>

namespace hq {
using namespace economy;
static const MLApi* ml; static const char* MOD; static std::string folder, kind;
static bool cornered = false; static double first[2], turn = 0; static Area now; static double me[2];

void Init(const MLApi* a, const char* m, const char* f) { ml = a; MOD = m; folder = f; }
void Site() { kind.clear(); cornered = false; }
void Start(const std::string& k) { kind = k; cornered = false; }
const std::string& Marking() { return kind; }

static Area Between(const double a[2], const double b[2], double yaw) {      // the rectangle of that turn with these two opposite corners
    Area r; r.kind = kind; r.yaw = yaw; r.x = (a[0] + b[0]) / 2; r.z = (a[1] + b[1]) / 2; const double dx = b[0] - a[0], dz = b[1] - a[1];
    r.w = std::fabs(dx * std::cos(yaw) - dz * std::sin(yaw)); r.l = std::fabs(dx * std::sin(yaw) + dz * std::cos(yaw)); return r;
}
static void Mark(uintptr_t site) {
    if (!cornered) { float h = 0, y = 0, p = 0; game::Look(site, &h, &y, &p); constexpr double STEP = 3.14159265358979 / 12; turn = std::round((double)y / STEP) * STEP; first[0] = me[0]; first[1] = me[1]; cornered = true; return; }
    std::string why; if (!host::Company().AddArea(now, &why)) { ml->Toast(why.c_str()); return; }
    host::Changed(); ml->Toast(("The " + kind + " is yours: " + ui::Count(std::round(now.M2())) + " m2").c_str()); Start("");
}
void Tick(uintptr_t site, const double at[3]) {
    me[0] = at[0]; me[1] = at[2]; const bool key = ml->KeyPressed(MOD, "mark") != 0; if (kind.empty()) return;
    if (!host::AtHome()) { Start(""); return; }
    if (cornered) now = Between(first, me, turn);
    if (key) Mark(site);
}

static void Line(uintptr_t site, int model, double x0, double z0, double x1, double z1) {     // a strip that follows the ground
    const double len = std::hypot(x1 - x0, z1 - z0); const int n = std::max(1, (int)std::ceil(len / 2)); if (len < .1) return;
    double p0[3] = { x0, game::Ground(site, (float)x0, (float)z0), z0 };
    for (int i = 1; i <= n; i++) {
        double p1[3] = { x0 + (x1 - x0) * i / n, 0, z0 + (z1 - z0) * i / n }; p1[1] = game::Ground(site, (float)p1[0], (float)p1[2]);
        const double d[3] = { p1[0] - p0[0], p1[1] - p0[1], p1[2] - p0[2] }, l = std::hypot(d[0], d[1], d[2]), flat = std::hypot(d[0], d[2]);
        if (std::isfinite(l) && l > .01 && flat > .01) {
            const double f[3] = { d[0] / l, d[1] / l, d[2] / l }, s[3] = { f[2] / (flat / l), 0, -f[0] / (flat / l) }, u[3] = { f[1] * s[2] - f[2] * s[1], f[2] * s[0] - f[0] * s[2], f[0] * s[1] - f[1] * s[0] };
            Pose p{}; for (int k = 0; k < 3; k++) { p.x[k] = (float)(s[k] * .12); p.y[k] = (float)(u[k] * .03); p.z[k] = (float)(f[k] * (l + .06)); p.at[k] = (p0[k] + p1[k]) / 2 + (k == 1 ? .04 : 0); }
            game::Draw(site, model, p);
        }
        for (int k = 0; k < 3; k++) p0[k] = p1[k];
    }
}
static void Post(uintptr_t site, int model, double x, double z) {
    const float g = game::Ground(site, (float)x, (float)z); if (!std::isfinite(g)) return; Pose p{}; p.x[0] = .07f; p.y[1] = 1.1f; p.z[2] = .07f; p.at[0] = x; p.at[1] = g + .55; p.at[2] = z; game::Draw(site, model, p);
}
static void Outline(uintptr_t site, int model, const Area& a) {
    const double s = std::sin(a.yaw), c = std::cos(a.yaw); double q[4][2]; const int sx[] = { -1, 1, 1, -1 }, sz[] = { -1, -1, 1, 1 };
    for (int i = 0; i < 4; i++) { const double x = sx[i] * a.w / 2, z = sz[i] * a.l / 2; q[i][0] = a.x + x * c + z * s; q[i][1] = a.z - x * s + z * c; }
    for (int i = 0; i < 4; i++) { Line(site, model, q[i][0], q[i][1], q[(i + 1) % 4][0], q[(i + 1) % 4][1]); Post(site, model, q[i][0], q[i][1]); }
}
void Draw(uintptr_t site) {
    if (!host::AtHome()) return;
    auto model = [&](const std::string& k) { return game::LoadModel(site, (folder + "economy_models/area_" + k + ".mesh").c_str()); };
    for (const Area& a : host::Company().Areas()) if (std::hypot(a.x - me[0], a.z - me[1]) < 150) if (const int m = model(a.kind); m >= 0) Outline(site, m, a);
    if (kind.empty()) return; const int m = model(kind); if (m < 0) return;
    if (cornered) Outline(site, m, now); else Post(site, m, me[0], me[1]);
}
void Frame() {
    MLImGui g; if (kind.empty() || !ml->ImGui(&g)) return;
    paper::Begin(g); const float k = paper::S(); const ImVec2 all = ImGui::GetIO().DisplaySize; const std::string key = help::Key("mark");
    ImGui::SetNextWindowSize(ImVec2(430 * k, 0), ImGuiCond_Always); ImGui::SetNextWindowPos(ImVec2(all.x * .5f, all.y * .74f), ImGuiCond_Always, ImVec2(.5f, 0));
    if (ImGui::Begin("##economy_mark", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_AlwaysAutoResize)) {
        const ImVec2 a = ImGui::GetWindowPos(), s = ImGui::GetWindowSize(); paper::Paper(ImGui::GetWindowDrawList(), a, ImVec2(a.x + s.x, a.y + s.y));
        ui::Text(paper::fBold, paper::kSection, "Marking the " + kind);
        if (!cornered) ui::Note("Walk to one corner, look along the side it is to have, and press " + key + ".");
        else {
            const Cents price = Company::AreaPrice(kind, now.M2()); const bool dear = price > host::Company().Money();
            ui::Row(ui::Count(std::round(now.w * 10) / 10) + " x " + ui::Count(std::round(now.l * 10) / 10) + " m", Dollars(price), dear ? paper::kRed : paper::kInk);
            ui::Note("Walk to the opposite corner and press " + key + ".");
        }
        ui::Note(help::Key("company") + " opens the company's window and ends this.");
    }
    ImGui::End();
}
}
