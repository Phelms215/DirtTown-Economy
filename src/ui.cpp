#include "ui.h"
#include "pictures.h"
#include "imgui_internal.h"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace ui {
Style::Style() : was(ImGui::GetStyle()) {
    ImGuiStyle& s = ImGui::GetStyle(); const float k = paper::S(); auto V = [](ImU32 c, float a = 1) { return ImGui::ColorConvertU32ToFloat4(paper::Col(c, a)); };
    s.WindowRounding = s.ChildRounding = s.FrameRounding = s.PopupRounding = s.ScrollbarRounding = s.GrabRounding = 0; s.WindowBorderSize = s.ChildBorderSize = 0; s.PopupBorderSize = 1; s.Alpha = 1;
    s.WindowPadding = ImVec2(26 * k, 20 * k); s.FramePadding = ImVec2(9 * k, 6.5f * k); s.ItemSpacing = ImVec2(8 * k, 6 * k); s.ItemInnerSpacing = ImVec2(8 * k, 5 * k); s.ScrollbarSize = 9 * k; s.GrabMinSize = 12 * k; s.WindowMinSize = ImVec2(8, 8);
    ImVec4* c = s.Colors; c[ImGuiCol_Text] = V(paper::kInk); c[ImGuiCol_TextDisabled] = V(paper::kMuted); c[ImGuiCol_WindowBg] = c[ImGuiCol_ChildBg] = ImVec4(0, 0, 0, 0); c[ImGuiCol_Border] = V(paper::kInk); c[ImGuiCol_PopupBg] = V(paper::kPaperTop);
    c[ImGuiCol_ScrollbarBg] = V(paper::kInk, .05f); c[ImGuiCol_ScrollbarGrab] = V(paper::kInk, .30f); c[ImGuiCol_ScrollbarGrabHovered] = V(paper::kInk, .45f); c[ImGuiCol_ScrollbarGrabActive] = V(paper::kInk, .60f); c[ImGuiCol_NavCursor] = ImVec4(0, 0, 0, 0);
}
Look look;
Wear::Wear(const Look& l) : was(look) {
    look = l; auto V = [](ImU32 c, float a = 1) { return ImGui::ColorConvertU32ToFloat4(paper::Col(c, a)); };
    ImGui::PushStyleColor(ImGuiCol_Text, l.ink); ImGui::PushStyleColor(ImGuiCol_TextDisabled, l.muted); ImGui::PushStyleColor(ImGuiCol_ScrollbarBg, V(l.ink, .05f)); ImGui::PushStyleColor(ImGuiCol_ScrollbarGrab, V(l.ink, .3f)); ImGui::PushStyleColor(ImGuiCol_ScrollbarGrabHovered, V(l.ink, .45f)); ImGui::PushStyleColor(ImGuiCol_ScrollbarGrabActive, V(l.ink, .6f));
}
Wear::~Wear() { ImGui::PopStyleColor(6); look = was; }
ImU32 Tint(ImU32 c) { return c == paper::kInk ? look.ink : c == paper::kMuted ? look.muted : c == paper::kRed ? look.bad : c; }
ImFont* Head() { return look.font == Look::HEAVY ? paper::fBlack : look.font == Look::TYPED ? paper::fMonoBold : paper::fBold; }
static void Dots(ImDrawList* dl, float x0, float x1, float y) {
    if (look.paper || look.font == Look::TYPED) { const float step = 5 * paper::S(), d = paper::Px(1.4f); if (x1 - x0 < step * 3) return; for (float x = std::ceil(x0 / step) * step; x + d <= x1; x += step) dl->AddRectFilled(ImVec2(std::floor(x), std::floor(y)), ImVec2(std::floor(x) + d, std::floor(y) + d), paper::Col(look.ink, .35f)); }
}
void Sub(const std::string& t) {
    if (look.paper) { paper::Sub(t.c_str()); return; }
    Gap(4); Text(Head(), paper::kSection, t); const ImVec2 p = ImGui::GetCursorScreenPos(); const float w = ImGui::GetContentRegionAvail().x, k = paper::S();
    ImGui::GetWindowDrawList()->AddRectFilled(ImVec2(p.x, p.y - 2 * k), ImVec2(p.x + w, p.y - 2 * k + paper::Px(1)), paper::Col(look.ink, .18f)); Gap(2);
}
void Dim(const std::string& t, ImU32 c) { Text(paper::fLabel, paper::kSmall, t, c); }
void Rule() { const float k = paper::S(); const ImVec2 p = ImGui::GetCursorScreenPos(); const float w = ImGui::GetContentRegionAvail().x; ImGui::GetWindowDrawList()->AddRectFilled(ImVec2(p.x, p.y + 2 * k), ImVec2(p.x + w, p.y + 2 * k + paper::Px(1)), look.paper ? paper::kRule : paper::Col(look.ink, .18f)); ImGui::Dummy(ImVec2(w, 6 * k)); }
Card::Card(const char* id, float w) {
    const float k = paper::S(); ImGui::PushStyleColor(ImGuiCol_ChildBg, look.panel); ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, look.round * k); ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(14 * k, 10 * k));
    ImGui::BeginChild(id, ImVec2(w, 0), ImGuiChildFlags_AutoResizeY | ImGuiChildFlags_AlwaysUseWindowPadding, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse); ImGui::PopStyleVar(2); ImGui::PopStyleColor();
}
Card::~Card() { ImGui::EndChild(); }
static bool Press(const std::string& t, ImVec2 size, bool on, float font = paper::kCaps, float high = 0) {
    if (look.paper) return paper::Button(t.c_str(), size, on, font, high);
    if (ImGui::GetCurrentWindow()->SkipItems) return false; const float k = paper::S(); const char* end = ImGui::FindRenderedTextEnd(t.c_str()); paper::Font f(paper::fBold, font * 1.08f); const ImVec2 s = ImGui::CalcTextSize(t.c_str(), end);
    const float w = size.x > 0 ? size.x : s.x + 26 * k, h = high > 0 ? high : paper::RowH(); const ImVec2 a = ImGui::GetCursorScreenPos(), b(a.x + w, a.y + h);
    const bool hit = ImGui::InvisibleButton(t.c_str(), ImVec2(w, h)), over = ImGui::IsItemHovered(), down = ImGui::IsItemActive(); ImDrawList* dl = ImGui::GetWindowDrawList(); const float r = std::min(look.round * k, h / 2);
    if (on) { dl->AddRectFilled(a, b, look.accent, r); if (over) dl->AddRectFilled(a, b, paper::Col(look.on_accent, down ? .25f : .13f), r); }
    else { dl->AddRectFilled(a, b, paper::Col(look.accent, down ? .28f : over ? .18f : .08f), r); dl->AddRect(a, b, paper::Col(look.accent, .7f), r, 0, paper::Px(1.2f)); }
    dl->AddText(ImVec2(a.x + std::floor((w - s.x) / 2), a.y + std::floor((h - s.y) / 2)), on ? look.on_accent : look.ink, t.c_str(), end); return hit;
}
int Choice(const std::vector<std::string>& names, int now, int id) {
    const float gap = 5 * paper::S(), full = ImGui::GetContentRegionAvail().x, w = std::floor((full - gap * (float)(names.size() - 1)) / (float)names.size()); int hit = -1;
    for (int i = 0; i < (int)names.size(); i++) { if (i) ImGui::SameLine(0, gap); ImGui::PushID(id + i); if (Press(names[(size_t)i], ImVec2(w, 0), now == i, paper::kCaps * .9f, std::floor(27 * paper::S()))) hit = i; ImGui::PopID(); } return hit;
}
bool Slide(const char* id, const std::string& label, float* v, const std::string& value) {
    const float k = paper::S(), full = ImGui::GetContentRegionAvail().x, line = std::floor(21 * k), track = std::floor(20 * k), kn = std::floor(8 * k); const ImVec2 p = ImGui::GetCursorScreenPos(); ImDrawList* dl = ImGui::GetWindowDrawList();
    { paper::Font f(paper::fMonoBold, paper::kMono); const ImVec2 s = ImGui::CalcTextSize(value.c_str()); dl->AddText(ImVec2(p.x + full - s.x, p.y), look.ink, value.c_str()); } { paper::Font f(paper::fLabel, paper::kLabel * .95f); dl->AddText(p, look.ink, label.c_str()); }
    ImGui::SetCursorScreenPos(ImVec2(p.x, p.y + line)); ImGui::InvisibleButton(id, ImVec2(std::max(1.f, full), track)); const float x0 = p.x + kn, x1 = p.x + full - kn, y = std::floor(p.y + line + track / 2), was = *v; const bool act = ImGui::IsItemActive(), over = ImGui::IsItemHovered();
    if (act && x1 > x0) *v = std::clamp((ImGui::GetIO().MousePos.x - x0) / (x1 - x0), 0.f, 1.f); const float x = std::floor(x0 + (x1 - x0) * std::clamp(*v, 0.f, 1.f));
    dl->AddRectFilled(ImVec2(x0, y - paper::Px(2)), ImVec2(x1, y + paper::Px(2)), paper::Col(look.ink, .2f), 2 * k); dl->AddRectFilled(ImVec2(x0, y - paper::Px(2)), ImVec2(x, y + paper::Px(2)), look.accent, 2 * k);
    if (look.round > 5) dl->AddCircleFilled(ImVec2(x, y), kn * (act || over ? 1.15f : 1), look.accent); else dl->AddRectFilled(ImVec2(x - kn * .7f, y - kn), ImVec2(x + kn * .7f, y + kn), look.accent, std::min(look.round, 3.f) * k);
    return *v != was;
}
void Tag(const std::string& t) {
    const float k = paper::S(); paper::Font f(paper::fBold, paper::kSmall * .9f); const ImVec2 s = ImGui::CalcTextSize(t.c_str()), p = ImGui::GetCursorScreenPos(), z(s.x + 12 * k, s.y + 5 * k); ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddRectFilled(p, ImVec2(p.x + z.x, p.y + z.y), look.accent, std::min(look.round, 4.f) * k); dl->AddText(ImVec2(p.x + 6 * k, p.y + 2.5f * k), look.on_accent, t.c_str()); ImGui::Dummy(z);
}
// Small drawings in place of photographs: what sort of thing it is
static void Shape(ImDrawList* dl, ImVec2 a, float w, float h, int shape, ImU32 c) {
    auto X = [&](float x) { return a.x + x * w; }; auto Y = [&](float y) { return a.y + y * h; }; auto Box = [&](float x0, float y0, float x1, float y1) { dl->AddRectFilled(ImVec2(X(x0), Y(y0)), ImVec2(X(x1), Y(y1)), c, 1.5f * paper::S()); }; auto Wheel = [&](float x) { dl->AddCircleFilled(ImVec2(X(x), Y(.78f)), h * .13f, c); };
    if (shape == 0) { Box(.1f, .34f, .58f, .68f); Box(.62f, .24f, .86f, .68f); Wheel(.24f); Wheel(.5f); Wheel(.75f); }
    else if (shape == 1) { Box(.22f, .4f, .9f, .66f); dl->AddLine(ImVec2(X(.06f), Y(.64f)), ImVec2(X(.24f), Y(.6f)), c, h * .06f); Wheel(.6f); Wheel(.76f); }
    else if (shape == 2) { const ImVec2 q[] = { ImVec2(X(.22f), Y(.26f)), ImVec2(X(.78f), Y(.26f)), ImVec2(X(.7f), Y(.76f)), ImVec2(X(.34f), Y(.76f)) }; dl->AddConvexPolyFilled(q, 4, c); for (int i = 0; i < 4; i++) dl->AddLine(ImVec2(X(.38f + .1f * i), Y(.76f)), ImVec2(X(.38f + .1f * i), Y(.9f)), c, h * .06f); }
    else if (shape == FIELD) { dl->AddTriangleFilled(ImVec2(X(.1f), Y(.52f)), ImVec2(X(.36f), Y(.2f)), ImVec2(X(.62f), Y(.52f)), paper::Col(c, .45f)); dl->AddTriangleFilled(ImVec2(X(.4f), Y(.52f)), ImVec2(X(.66f), Y(.3f)), ImVec2(X(.92f), Y(.52f)), paper::Col(c, .6f)); Box(.06f, .52f, .94f, .58f); for (int i = 0; i < 5; i++) Box(.1f + .18f * i, .62f, .15f + .18f * i, .9f); Box(.06f, .7f, .94f, .74f); }
    else if (shape >= HEAP) {                                      // a heap, in the color of what it is
        static const ImU32 COLORS[] = { IM_COL32(214, 184, 122, 255), IM_COL32(142, 140, 134, 255), IM_COL32(168, 104, 66, 255), IM_COL32(98, 72, 48, 255) }; const ImU32 on = COLORS[std::min(shape - HEAP, 3)]; ImVec2 q[] = { ImVec2(X(.06f), Y(.86f)), ImVec2(X(.3f), Y(.44f)), ImVec2(X(.44f), Y(.27f)), ImVec2(X(.56f), Y(.27f)), ImVec2(X(.7f), Y(.44f)), ImVec2(X(.94f), Y(.86f)) };
        dl->AddConvexPolyFilled(q, 6, on); for (int i = 0; i < 26; i++) { const float t = std::fmod(i * .618f, 1.f), v = std::sqrt(std::fmod(i * .7549f + .1f, 1.f)), px = .5f + (t - .5f) * .8f * v, py = .3f + .53f * v; dl->AddCircleFilled(ImVec2(X(px), Y(py)), h * .022f, i % 2 ? IM_COL32(255, 255, 255, 60) : IM_COL32(0, 0, 0, 60)); }
    }
    else { Box(.2f, .5f, .5f, .8f); Box(.53f, .5f, .83f, .8f); Box(.36f, .18f, .66f, .47f); }
}
bool Ware(const char* id, const std::string& item, int shape, const std::string& title, const std::string& small, const std::string& right, const std::string& under, bool open) {
    const float k = paper::S(), h = std::floor(62 * k), w = std::max(1.f, ImGui::GetContentRegionAvail().x); const ImVec2 p = ImGui::GetCursorScreenPos(); const bool hit = ImGui::InvisibleButton(id, ImVec2(w, h)), over = ImGui::IsItemHovered(); if (!ImGui::IsItemVisible()) return hit;
    ImDrawList* dl = ImGui::GetWindowDrawList(); const float r = std::min(look.round, 8.f) * k; dl->AddRectFilled(p, ImVec2(p.x + w, p.y + h), look.panel, r); if (over || open) dl->AddRectFilled(p, ImVec2(p.x + w, p.y + h), paper::Col(look.accent, open ? .16f : .08f), r);
    const float in = std::floor(4 * k), tile = h - 2 * in, wide = std::floor(tile * 16 / 9), rr = std::max(0.f, r - 2 * k); const ImVec2 a(p.x + in, p.y + in), b(a.x + wide, a.y + tile);
    if (!pictures::Draw(dl, item, a, b, rr)) { dl->AddRectFilled(a, b, paper::Col(look.accent, .16f), rr); Shape(dl, ImVec2(a.x + (wide - tile * 1.4f) / 2, a.y), tile * 1.4f, tile, shape, look.accent); }
    float x1 = p.x + w - 12 * k; { paper::Font f(paper::fMonoBold, paper::kMono * 1.1f); const ImVec2 s = ImGui::CalcTextSize(right.c_str()); x1 -= s.x; dl->AddText(ImVec2(x1, p.y + (under.empty() ? 22 : 12) * k), look.ink, right.c_str()); }
    if (!under.empty()) { paper::Font f(paper::fLabel, paper::kSmall); const ImVec2 s = ImGui::CalcTextSize(under.c_str()); const float x = p.x + w - 12 * k - s.x; x1 = std::min(x1, x); dl->AddText(ImVec2(x, p.y + 34 * k), look.muted, under.c_str()); }
    const float x0 = b.x + 12 * k; dl->PushClipRect(p, ImVec2(x1 - 10 * k, p.y + h), true); { paper::Font f(look.font == Look::PLAIN ? paper::fBold : Head(), paper::kLabel); dl->AddText(ImVec2(x0, p.y + (small.empty() ? 21 : 12) * k), look.ink, title.c_str()); } { paper::Font f(paper::fLabel, paper::kSmall); dl->AddText(ImVec2(x0, p.y + 34 * k), look.muted, small.c_str()); } dl->PopClipRect(); return hit;
}
// ---- mails
static std::string Cut(const std::string& t, float w) {            // as much as fits, in the font that is on
    if (ImGui::CalcTextSize(t.c_str()).x <= w) return t;
    size_t a = 0, b = t.size();
    while (a + 1 < b) { const size_t m = (a + b) / 2; if (ImGui::CalcTextSize((t.substr(0, m) + "...").c_str()).x <= w) a = m; else b = m; }
    while (a > 0 && ((unsigned char)t[a] & 0xC0) == 0x80) a--;      // not through a letter of two bytes
    while (a > 0 && t[a - 1] == ' ') a--;
    return t.substr(0, a) + "...";
}
static void Face(ImDrawList* dl, ImVec2 m, float r, const std::string& name) {      // a round badge with the sender's letters, always in the same color
    static const ImU32 COLORS[] = { IM_COL32(47, 107, 70, 255), IM_COL32(168, 84, 42, 255), IM_COL32(52, 92, 140, 255), IM_COL32(124, 72, 128, 255), IM_COL32(150, 112, 30, 255), IM_COL32(40, 118, 122, 255), IM_COL32(158, 58, 62, 255), IM_COL32(92, 94, 104, 255) };
    unsigned h = 2166136261u; for (unsigned char c : name) h = (h ^ c) * 16777619u;
    std::string t; bool start = true; for (char c : name) { if (start && isalnum((unsigned char)c) && t.size() < 2) t += (char)toupper((unsigned char)c); start = c == ' '; }
    dl->AddCircleFilled(m, r, COLORS[(h ^ h >> 13 ^ h >> 21) % 8], 32); paper::Font f(paper::fBold, r * .95f / paper::S()); const ImVec2 s = ImGui::CalcTextSize(t.c_str()); dl->AddText(ImVec2(std::floor(m.x - s.x / 2), std::floor(m.y - s.y / 2)), IM_COL32_WHITE, t.c_str());
}
bool Mail(const char* id, const std::string& from, const std::string& subject, const std::string& small, const std::string& when, bool fresh) {
    const float k = paper::S(), h = std::floor(54 * k), w = std::max(1.f, ImGui::GetContentRegionAvail().x); const ImVec2 p = ImGui::GetCursorScreenPos(); const bool hit = ImGui::InvisibleButton(id, ImVec2(w, h)), over = ImGui::IsItemHovered();
    ImGui::SetCursorScreenPos(ImVec2(p.x, p.y + h + paper::Px(1))); ImGui::Dummy(ImVec2(0, 0)); ImGui::SetCursorScreenPos(ImVec2(p.x, p.y + h + paper::Px(1))); if (!ImGui::IsRectVisible(p, ImVec2(p.x + w, p.y + h))) return hit;
    ImDrawList* dl = ImGui::GetWindowDrawList(); dl->AddRectFilled(p, ImVec2(p.x + w, p.y + h), fresh ? look.panel : paper::Col(look.panel, .45f)); if (over) dl->AddRectFilled(p, ImVec2(p.x + w, p.y + h), paper::Col(look.accent, .10f));
    if (fresh) dl->AddRectFilled(p, ImVec2(p.x + 4 * k, p.y + h), look.accent); dl->AddRectFilled(ImVec2(p.x, p.y + h), ImVec2(p.x + w, p.y + h + paper::Px(1)), paper::Col(look.ink, .12f));
    Face(dl, ImVec2(p.x + 32 * k, p.y + h / 2), 16 * k, from); float x1 = p.x + w - 14 * k;
    { paper::Font f(fresh ? paper::fBold : paper::fLabel, paper::kSmall); const ImVec2 s = ImGui::CalcTextSize(when.c_str()); dl->AddText(ImVec2(x1 - s.x, p.y + 10 * k), fresh ? look.accent : look.muted, when.c_str()); x1 -= std::max(s.x, 62 * k) + 16 * k; }
    const float x0 = p.x + 60 * k, wide = std::floor(std::min(230 * k, w * .24f)), x2 = x0 + wide + 16 * k; paper::Font f(fresh ? paper::fBold : paper::fLabel, paper::kLabel * .95f);
    dl->AddText(ImVec2(x0, p.y + 9 * k), look.ink, Cut(from, wide).c_str()); dl->AddText(ImVec2(x2, p.y + 9 * k), look.ink, Cut(subject, x1 - x2).c_str());
    if (!small.empty()) { paper::Font g(paper::fLabel, paper::kSmall); dl->AddText(ImVec2(x2, p.y + 31 * k), look.muted, Cut(small, x1 - x2).c_str()); } return hit;
}
void Letter(const std::string& from, const std::string& address, const std::string& to, const std::string& subject, const std::string& when) {
    const float k = paper::S(), w = std::max(1.f, ImGui::GetContentRegionAvail().x); { paper::Font f(Head(), paper::kSection * 1.25f); ImGui::PushStyleColor(ImGuiCol_Text, look.ink); for (const std::string& l : Lines(subject, w)) ImGui::TextUnformatted(l.c_str()); ImGui::PopStyleColor(); } Gap(4);
    const ImVec2 p = ImGui::GetCursorScreenPos(); ImDrawList* dl = ImGui::GetWindowDrawList(); const float h = std::floor(46 * k); Face(dl, ImVec2(p.x + 20 * k, p.y + 21 * k), 19 * k, from); float x = p.x + 52 * k, x1 = p.x + w;
    { paper::Font f(paper::fLabel, paper::kSmall); const ImVec2 s = ImGui::CalcTextSize(when.c_str()); x1 -= s.x; dl->AddText(ImVec2(x1, p.y + 4 * k), look.muted, when.c_str()); x1 -= 16 * k; }
    float after; { paper::Font f(paper::fBold, paper::kLabel); const std::string t = Cut(from, x1 - x); dl->AddText(ImVec2(x, p.y), look.ink, t.c_str()); after = x + ImGui::CalcTextSize(t.c_str()).x + 10 * k; }
    { paper::Font f(paper::fLabel, paper::kSmall); if (!address.empty() && after < x1) dl->AddText(ImVec2(after, p.y + 4 * k), look.muted, Cut("<" + address + ">", x1 - after).c_str()); dl->AddText(ImVec2(x, p.y + 23 * k), look.muted, Cut("to " + to, x1 - x).c_str()); }
    ImGui::Dummy(ImVec2(w, h)); Rule(); Gap(6);
}
void Photo(const std::string& item, float high) {
    const float h = std::floor(high * paper::S()), w = std::floor(h * 16 / 9); const ImVec2 p = ImGui::GetCursorScreenPos(); if (pictures::Draw(ImGui::GetWindowDrawList(), item, p, ImVec2(p.x + w, p.y + h), std::min(look.round, 8.f) * paper::S())) { ImGui::Dummy(ImVec2(w, h)); Gap(); }
}
Style::~Style() { ImGui::GetStyle() = was; }

void Text(ImFont* f, float size, const std::string& t, ImU32 c) { paper::Font font(f, size); ImGui::PushStyleColor(ImGuiCol_Text, Tint(c)); ImGui::TextUnformatted(t.c_str()); ImGui::PopStyleColor(); }
static void Line(const std::string& left, const std::string& right, ImU32 c, ImVec2 p, float w) {
    const float h = std::floor(23 * paper::S());
    ImDrawList* dl = ImGui::GetWindowDrawList(); float x0, x1;
    { paper::Font f(paper::fMonoBold, paper::kMono * .95f); const ImVec2 s = ImGui::CalcTextSize(right.c_str()); x1 = p.x + w - s.x; dl->AddText(ImVec2(x1, p.y + 2 * paper::S()), Tint(c), right.c_str()); }
    { paper::Font f(paper::fLabel, paper::kLabel * .95f); dl->PushClipRect(p, ImVec2(x1 - 12 * paper::S(), p.y + h), true); dl->AddText(p, look.ink, left.c_str()); dl->PopClipRect(); x0 = p.x + ImGui::CalcTextSize(left.c_str()).x; }
    Dots(dl, x0 + 8 * paper::S(), x1 - 8 * paper::S(), p.y + h * .62f);
}
void Row(const std::string& left, const std::string& right, ImU32 c) { Line(left, right, c, ImGui::GetCursorScreenPos(), ImGui::GetContentRegionAvail().x); ImGui::Dummy(ImVec2(ImGui::GetContentRegionAvail().x, std::floor(23 * paper::S()))); }
bool Pick(const char* id, const std::string& left, const std::string& right, bool open, ImU32 c) {
    const float k = paper::S(), h = std::floor(23 * k); const ImVec2 p = ImGui::GetCursorScreenPos(), size(std::max(1.f, ImGui::GetContentRegionAvail().x), h);
    const bool hit = ImGui::InvisibleButton(id, size); ImDrawList* dl = ImGui::GetWindowDrawList();
    if (ImGui::IsItemHovered() || open) dl->AddRectFilled(ImVec2(p.x - 4 * k, p.y - k), ImVec2(p.x + size.x + 4 * k, p.y + h), paper::Col(look.accent, open ? .12f : .07f));
    const float x = p.x + 2 * k, y = p.y + h * .5f;
    if (open) dl->AddTriangleFilled(ImVec2(x, y - 3 * k), ImVec2(x + 8 * k, y - 3 * k), ImVec2(x + 4 * k, y + 4 * k), look.ink); else dl->AddTriangleFilled(ImVec2(x + k, y - 4 * k), ImVec2(x + 7 * k, y), ImVec2(x + k, y + 4 * k), look.ink);
    Line(left, right, c, ImVec2(p.x + 16 * k, p.y), size.x - 16 * k); return hit;
}
bool Check(const char* id, const std::string& left, const std::string& right, bool on, bool can) {
    const float k = paper::S(), h = std::floor(25 * k), b = std::floor(15 * k); const ImVec2 p = ImGui::GetCursorScreenPos(), size(std::max(1.f, ImGui::GetContentRegionAvail().x), h);
    const bool hit = ImGui::InvisibleButton(id, size) && can; ImDrawList* dl = ImGui::GetWindowDrawList(); const ImU32 c = can ? look.ink : look.muted;
    if (ImGui::IsItemHovered() && can) dl->AddRectFilled(ImVec2(p.x - 4 * k, p.y - k), ImVec2(p.x + size.x + 4 * k, p.y + h - k), paper::Col(look.accent, .1f));
    const ImVec2 a(p.x + 2 * k, p.y + std::floor((h - b) / 2) - k), z(a.x + b, a.y + b); if (on) dl->AddRectFilled(a, z, can ? look.accent : look.muted, 2 * k); else dl->AddRect(a, z, c, 2 * k, 0, paper::Px(1.4f));
    if (on) { const ImVec2 t[] = { ImVec2(a.x + b * .22f, a.y + b * .52f), ImVec2(a.x + b * .42f, a.y + b * .74f), ImVec2(a.x + b * .8f, a.y + b * .28f) }; dl->AddPolyline(t, 3, look.on_accent, 0, paper::Px(2)); }
    Line(left, right, c, ImVec2(p.x + b + 12 * k, p.y + k), size.x - b - 12 * k); return hit;
}
std::vector<std::string> Lines(const std::string& t, float w) {    // the game spaces its letters, which ImGui's own wrapping cuts up
    std::vector<std::string> v; std::string line;
    for (size_t i = 0; i < t.size();) {
        const size_t e = std::min(t.find(' ', i), t.size()); const std::string word = t.substr(i, e - i), longer = line.empty() ? word : line + " " + word;
        if (!line.empty() && ImGui::CalcTextSize(longer.c_str()).x > w) { v.push_back(line); line = word; } else line = longer;
        i = e + 1;
    }
    v.push_back(line); return v;
}
void Note(const std::string& t, ImU32 c) {
    paper::Font f(paper::fLabel, paper::kLabel * .85f); ImGui::PushStyleColor(ImGuiCol_Text, Tint(c));
    for (const std::string& l : Lines(t, ImGui::GetContentRegionAvail().x)) ImGui::TextUnformatted(l.c_str());
    ImGui::PopStyleColor();
}
void Keep(char* text, size_t n) {
    ImGuiContext& g = *ImGui::GetCurrentContext(); static ImGuiID typing = 0; static int when = 0; static bool back = false; const ImGuiID id = ImGui::GetItemID();
    if (ImGui::IsItemActive()) { if (back) if (ImGuiInputTextState* s = ImGui::GetInputTextState(id)) s->ReloadUserBufAndMoveToEnd(); back = false; typing = id; when = g.FrameCount; return; }
    if (typing != id || when != g.FrameCount - 1) return;
    typing = 0; ImGuiWindow* ours = ImGui::GetCurrentWindow()->RootWindow;
    if (!g.NavWindow || g.NavWindow->RootWindow == ours || ImGui::IsMouseClicked(0) || ImGui::IsMouseClicked(1)) return;
    for (const ImWchar c : g.IO.InputQueueCharacters) if (const size_t at = strlen(text); c >= 32 && c < 127 && at + 1 < n) { text[at] = (char)c; text[at + 1] = 0; }      // the letter that did it
    ImGui::FocusWindow(ours); ImGui::ActivateItemByID(id); g.NavNextActivateFlags = ImGuiActivateFlags_PreferInput | ImGuiActivateFlags_TryToPreserveState; back = true;
}
bool Field(const char* id, char* text, size_t n, const char* hint) {
    ImGui::PushStyleColor(ImGuiCol_FrameBg, look.paper ? paper::Col(look.ink, .08f) : look.panel); ImGui::PushStyleColor(ImGuiCol_TextSelectedBg, paper::Col(look.ink, .25f)); ImGui::SetNextItemWidth(-1);
    paper::Font f(paper::fMonoBold, 18); const bool c = ImGui::InputTextWithHint(id, hint, text, n); Keep(text, n); ImGui::PopStyleColor(2); return c;
}
bool Button(const std::string& t, bool strong) { return Press(t, ImVec2(0, 0), strong); }
static std::string sure;
void Unsure() { sure.clear(); }
bool Sure(const std::string& id, const std::string& t, const std::string& really) {
    ImGui::PushID(id.c_str()); const bool on = sure == id, hit = Button(on ? really : t, on); ImGui::PopID();
    if (hit) { if (on) { sure.clear(); return true; } sure = id; } return false;
}
void Gap(float h) { ImGui::Dummy(ImVec2(0, h * paper::S())); }
std::string Trim(const char* t) { std::string s = t; while (!s.empty() && s.back() == ' ') s.pop_back(); while (!s.empty() && s[0] == ' ') s.erase(0, 1); return s; }
bool Has(const std::string& text, const char* part) {
    const std::string p = Trim(part); auto low = [](char c) { return c >= 'A' && c <= 'Z' ? (char)(c + 32) : c; };
    return std::search(text.begin(), text.end(), p.begin(), p.end(), [&](char a, char b) { return low(a) == low(b); }) != text.end();
}
std::string Hours(double h) { char b[32]; snprintf(b, sizeof b, "%.1f h", h); return b; }
std::string Count(double n) { char b[32]; snprintf(b, sizeof b, "%.4g", n); return b; }
// What is counted is called "Curb, m" or "Close the lane, %" in its file. The sign goes with the number
static std::string Sign(const economy::Goal& g) { for (const char* u : { "%", "m", "m2", "m3", "t" }) if (g.text.size() > strlen(u) + 2 && g.text.ends_with(std::string(", ") + u)) return u; return ""; }
static std::string With(double n, const std::string& u) { return Count(u == "%" ? std::floor(n) : n) + (u.empty() || u == "%" ? u : " " + u); }
std::string Plain(const economy::Goal& g) { const std::string u = Sign(g); return u.empty() ? g.text : g.text.substr(0, g.text.size() - u.size() - 2); }
std::string Named(const economy::Goal& g) { return Plain(g) + (g.text.ends_with(":") ? "" : ":"); }
std::string Asked(const economy::Goal& g) { const std::string u = Sign(g); return g.most ? "at most " + With(g.need, u) : u == "%" && g.need == 100 ? "" : With(g.need, u); }
std::string Reached(const economy::Goal& g) {
    if (g.have < 0) return "not counted yet";
    const std::string u = Sign(g), asked = Asked(g);
    return asked.empty() ? With(g.have, u) : (u == "%" ? With(g.have, u) : Count(g.have)) + (g.most ? ", " : " of ") + asked;
}
}
