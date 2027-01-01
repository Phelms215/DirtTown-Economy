#include "browser.h"
#include "catalog.h"
#include "host.h"
#include "sites.h"
#include "company/file.h"
#include "imgui_internal.h"
#include <algorithm>
#include <deque>

namespace browser {
using namespace economy; using Where = pages::Where;
static const MLApi* ml; static const char* MOD;
static const char* const HOME_SITE = "diggle.dirt";                 // the list of all sites, and the search
static std::vector<std::string> past{ HOME_SITE }; static size_t here = 0; static bool top = true; static char typed[128] = ""; static bool typing = false;
struct Own { economy::Site look; std::string address; EconomySite f; int faults = 0; }; static std::deque<Own> owned;

static std::string Host() { std::string s; for (char c : host::Slug()) if (c != '_') s += c; return (s.empty() ? "office" : s) + ".dirt"; }
static std::string Clean(std::string a) { a = ui::Trim(a.c_str()); for (char& c : a) if (c >= 'A' && c <= 'Z') c = (char)(c + 32); for (const char* p : { "https://", "http://", "www." }) if (a.rfind(p, 0) == 0) a.erase(0, strlen(p)); while (!a.empty() && a.back() == '/') a.pop_back(); return a; }
static std::string Name(const std::string& a) { return a.substr(0, a.find('/')); }
static std::string Path(const std::string& a) { const size_t k = a.find('/'); return k == std::string::npos ? "" : a.substr(k + 1); }
void Go(const std::string& to) {
    std::string a = Clean(to); if (a.empty()) a = HOME_SITE; if (Name(a) == "start.dirt") a = HOME_SITE + a.substr(10); if (a == "diggle") a = HOME_SITE; if (Name(a) == Host()) a = "office" + a.substr(Name(a).size()); const std::string n = Name(a);
    for (const Own& o : owned) if (o.address == n + ".dirt") { Go(o.address + a.substr(n.size())); return; }
    if (n != "office" && n != HOME_SITE && !host::Web().Find(n) && std::none_of(owned.begin(), owned.end(), [&](const Own& o) { return o.address == n; })) { if (host::Web().Find(n + ".dirt")) a = n + ".dirt" + a.substr(n.size()); else a = std::string(HOME_SITE) + "/" + ui::Trim(to.c_str()); }       // words are searched for
    sites::Clear(); if (a == past[here]) { top = true; return; } past.resize(here + 1); past.push_back(a); if (past.size() > 40) past.erase(past.begin()); here = past.size() - 1; top = true; pages::Unfold();
}
const std::string& Here() { return past[here]; }
void Fresh() { past = { HOME_SITE }; here = 0; top = true; pages::Unfold(); }
void Init(const MLApi* a, const char* mod) { ml = a; MOD = mod; }
int Site(const EconomySite* s) {
    if (!s || !s->address || !s->title || !s->draw) return 0; auto T = [](const char* t) { return std::string(t ? t : ""); }; Own o; o.address = Clean(s->address); o.f = *s; o.look.address = o.address; o.look.title = s->title; o.look.slogan = T(s->slogan); o.look.kind = "own";
    if (o.address.empty() || o.address.find('/') != std::string::npos) return 0;
    o.look.page = T(s->page); o.look.panel = T(s->panel); o.look.ink = T(s->ink); o.look.muted = T(s->muted); o.look.accent = T(s->accent); o.look.on_accent = T(s->on_accent); o.look.head = T(s->head); o.look.on_head = T(s->on_head); o.look.round = s->round;
    std::erase_if(owned, [&](const Own& x) { return x.address == o.address; }); owned.push_back(o); return 1;
}

std::vector<const economy::Site*> All() { std::vector<const economy::Site*> v; for (const economy::Site& s : host::Web().sites) if (sites::Open(s)) v.push_back(&s); for (const Own& o : owned) v.push_back(&o.look); return v; }

// ---- bookmarks: a list of the player's own once they change one
static std::vector<std::string> marks; static std::string marks_of; static bool marks_own = false;
static std::string MarksFile() { return host::Home() + "/browser.toml"; }
static std::vector<std::string> marks_seen;                       // sites that were put in once by themselves: one the player took out stays out
static void SaveMarks() {
    Data d; const auto list = [](const std::vector<std::string>& v) { Array l; for (const std::string& m : v) l.push_back(m); return l; };
    d.top.Set("bookmarks", list(marks)); d.top.Set("seen", list(marks_seen)); std::string why; SaveSafely(MarksFile(), Write(d), &why);
}
static void Marks() {
    const std::string of = host::Home() + "|" + std::to_string(host::Web().sites.size()) + "|" + host::Slug(); if (of == marks_of) return; marks_of = of; marks.clear(); marks_seen.clear();
    std::string t, why; Data d; marks_own = ReadFile(MarksFile(), &t) && Parse(t, &d, &why) && d.top.Find("bookmarks");
    std::vector<std::string> now; for (const economy::Site& s : host::Web().sites) if (s.marked) now.push_back(s.address);
    if (!marks_own) { marks = { "office", HOME_SITE }; marks.insert(marks.end(), now.begin(), now.end()); marks_seen = now; return; }
    marks = d.top.Texts("bookmarks"); marks_seen = d.top.Texts("seen"); const bool old = !d.top.Find("seen");      // an older list: Economy's own were in it from the start
    for (const economy::Site& s : host::Web().sites) if (s.marked && std::find(marks_seen.begin(), marks_seen.end(), s.address) == marks_seen.end()) {
        marks_seen.push_back(s.address); if ((!old || s.mod != "economy") && std::find(marks.begin(), marks.end(), s.address) == marks.end()) marks.push_back(s.address);
    }
}
static void Mark(const std::string& a) { const auto i = std::find(marks.begin(), marks.end(), a); if (i == marks.end()) marks.push_back(a); else marks.erase(i); marks_own = true; SaveMarks(); }

static ImU32 Hex(const std::string& t, ImU32 other) { if (t.size() != 7 || t[0] != '#') return other; const unsigned long v = strtoul(t.c_str() + 1, nullptr, 16); return IM_COL32((v >> 16) & 255, (v >> 8) & 255, v & 255, 255); }
static ui::Look LookOf(const economy::Site& s) {
    ui::Look l; l.paper = false; l.page = Hex(s.page, IM_COL32(247, 247, 245, 255)); l.panel = Hex(s.panel, IM_COL32_WHITE); l.ink = Hex(s.ink, IM_COL32(32, 34, 38, 255)); l.muted = Hex(s.muted, IM_COL32(112, 116, 124, 255)); l.accent = Hex(s.accent, IM_COL32(40, 96, 160, 255)); l.on_accent = Hex(s.on_accent, IM_COL32_WHITE);
    l.head = Hex(s.head, l.accent); l.on_head = Hex(s.on_head, l.on_accent); l.round = (float)s.round; l.font = s.font == "heavy" ? ui::Look::HEAVY : s.font == "typed" ? ui::Look::TYPED : ui::Look::PLAIN;
    const ImVec4 p = ImGui::ColorConvertU32ToFloat4(l.page); l.bad = p.x + p.y + p.z < 1.2f ? IM_COL32(255, 122, 104, 255) : paper::kRed; return l;      // red that can be read on it
}
static economy::Site Office() { economy::Site s; s.address = "office"; s.title = host::Company().name; s.slogan = "Company office"; s.kind = "office"; return s; }
static economy::Site StartSite() { economy::Site s; s.address = HOME_SITE; s.title = "Diggle"; s.slogan = "All sites, and what they sell"; s.kind = "start"; s.page = "#ffffff"; s.panel = "#f4f1ea"; s.ink = "#2a2620"; s.muted = "#7b7466"; s.accent = "#8a5a2b"; s.head = "#e8a11c"; s.on_head = "#f6ead2"; s.round = 6; return s; }

// ---- the window's own parts
constexpr ImU32 FRAME = IM_COL32(52, 48, 43, 255), BAR = IM_COL32(74, 69, 62, 255), FIELD = IM_COL32(38, 35, 31, 255), PALE = IM_COL32(236, 229, 214, 255), DULL = IM_COL32(168, 159, 143, 255);
enum Sign { BACK, FORTH, HOME, STAR, CROSS, BELL, CART };
static bool Icon(const char* id, Sign what, bool on, bool lit = false) {
    const float k = paper::S(), z = 28 * k; const ImVec2 p = ImGui::GetCursorScreenPos(), m(p.x + z / 2, p.y + z / 2); const bool hit = ImGui::InvisibleButton(id, ImVec2(z, z)) && on, over = ImGui::IsItemHovered() && on; ImDrawList* dl = ImGui::GetWindowDrawList();
    if (over) dl->AddRectFilled(p, ImVec2(p.x + z, p.y + z), paper::Col(PALE, .14f), 5 * k); const ImU32 c = lit ? IM_COL32(242, 178, 27, 255) : what == CROSS && over ? IM_COL32(240, 110, 90, 255) : on ? PALE : paper::Col(PALE, .25f); const float t = 2.4f * k;
    if (what == BACK || what == FORTH) { const float s = what == BACK ? 1.f : -1.f; dl->AddLine(ImVec2(m.x - 6 * k * s, m.y), ImVec2(m.x + 7 * k * s, m.y), c, t); dl->AddLine(ImVec2(m.x - 7 * k * s, m.y), ImVec2(m.x - 1 * k * s, m.y - 6 * k), c, t); dl->AddLine(ImVec2(m.x - 7 * k * s, m.y), ImVec2(m.x - 1 * k * s, m.y + 6 * k), c, t); }
    if (what == HOME) { dl->AddTriangleFilled(ImVec2(m.x - 9 * k, m.y), ImVec2(m.x, m.y - 9 * k), ImVec2(m.x + 9 * k, m.y), c); dl->AddRectFilled(ImVec2(m.x - 6 * k, m.y), ImVec2(m.x + 6 * k, m.y + 8 * k), c); }
    if (what == BELL) { dl->PathArcTo(ImVec2(m.x, m.y - 1 * k), 6 * k, 3.14159f, 6.28318f); dl->PathLineTo(ImVec2(m.x + 8.5f * k, m.y + 6 * k)); dl->PathLineTo(ImVec2(m.x - 8.5f * k, m.y + 6 * k)); dl->PathFillConvex(c); dl->AddCircleFilled(ImVec2(m.x, m.y + 8 * k), 2.2f * k, c); }
    if (what == CART) { const ImVec2 q[] = { { m.x - 10 * k, m.y - 7 * k }, { m.x - 6.5f * k, m.y - 7 * k }, { m.x - 4 * k, m.y + 4 * k }, { m.x + 7 * k, m.y + 4 * k } }; dl->AddPolyline(q, 4, c, 0, 2 * k); dl->AddQuadFilled(ImVec2(m.x - 5.5f * k, m.y - 4.5f * k), ImVec2(m.x + 10 * k, m.y - 4.5f * k), ImVec2(m.x + 7.5f * k, m.y + 2 * k), ImVec2(m.x - 4 * k, m.y + 2 * k), c); dl->AddCircleFilled(ImVec2(m.x - 2 * k, m.y + 8 * k), 2 * k, c); dl->AddCircleFilled(ImVec2(m.x + 5.5f * k, m.y + 8 * k), 2 * k, c); }
    if (what == STAR) { ImVec2 q[10]; for (int i = 0; i < 10; i++) { const float a = -1.5708f + (float)i * .628319f, r = (i % 2 ? 4 : 9) * k; q[i] = ImVec2(m.x + std::cos(a) * r, m.y + std::sin(a) * r); } if (lit) dl->AddConcavePolyFilled(q, 10, c); else dl->AddPolyline(q, 10, c, ImDrawFlags_Closed, 1.5f * k); }
    if (what == CROSS) { dl->AddLine(ImVec2(m.x - 6 * k, m.y - 6 * k), ImVec2(m.x + 6 * k, m.y + 6 * k), c, t); dl->AddLine(ImVec2(m.x + 6 * k, m.y - 6 * k), ImVec2(m.x - 6 * k, m.y + 6 * k), c, t); }
    return hit;
}
static bool Chip(const std::string& id, const std::string& t, bool on, ImU32 dot, float round) {
    const float k = paper::S(), h = 23 * k; paper::Font f(paper::fLabel, paper::kSmall); const ImVec2 s = ImGui::CalcTextSize(t.c_str()), p = ImGui::GetCursorScreenPos(); const float w = s.x + 24 * k; const bool hit = ImGui::InvisibleButton(id.c_str(), ImVec2(w, h)); ImDrawList* dl = ImGui::GetWindowDrawList();
    if (on || ImGui::IsItemHovered()) dl->AddRectFilled(p, ImVec2(p.x + w, p.y + h), paper::Col(PALE, on ? .2f : .1f), 4 * k); dl->AddRectFilled(ImVec2(p.x + 5 * k, p.y + 7 * k), ImVec2(p.x + 14 * k, p.y + 16 * k), dot, std::min(round, 4.5f) * k); dl->AddText(ImVec2(p.x + 18 * k, p.y + std::floor((h - s.y) / 2)), PALE, t.c_str()); return hit;
}
static void Banner(const economy::Site& s, const std::vector<std::pair<std::string, std::string>>& parts, const std::string& path) {
    const float k = paper::S(), w = ImGui::GetContentRegionAvail().x, h = std::floor((s.kind == "office" ? 50 : 62) * k); const ImVec2 p = ImGui::GetCursorScreenPos(); ImDrawList* dl = ImGui::GetWindowDrawList(); const ui::Look& l = ui::look; dl->AddRectFilled(p, ImVec2(p.x + w, p.y + h), l.head);
    dl->PushClipRect(p, ImVec2(p.x + w, p.y + h), true); float x = p.x + 22 * k; { paper::Font f(ui::Head(), paper::kTitle); dl->AddText(ImVec2(x, p.y + 9 * k), l.on_head, s.title.c_str()); x += ImGui::CalcTextSize(s.title.c_str()).x + 18 * k; } { paper::Font f(paper::fLabel, paper::kLabel * .9f); dl->AddText(ImVec2(x, p.y + 19 * k), paper::Col(l.on_head, .8f), s.slogan.c_str()); } dl->PopClipRect();
    ImGui::Dummy(ImVec2(w, h)); if (parts.empty()) return; const ImVec2 q = ImGui::GetCursorScreenPos(); const float ph = 31 * k; dl->AddRectFilled(q, ImVec2(q.x + w, q.y + ph), l.panel); dl->AddRectFilled(ImVec2(q.x, q.y + ph - paper::Px(1)), ImVec2(q.x + w, q.y + ph), paper::Col(l.ink, .2f)); float tx = q.x + 14 * k;
    for (const auto& [to, name] : parts) { paper::Font f(paper::fBold, paper::kCaps * 1.08f); const ImVec2 z = ImGui::CalcTextSize(name.c_str()); const float tw = z.x + 22 * k; ImGui::SetCursorScreenPos(ImVec2(tx, q.y)); ImGui::PushID(to.c_str()); const bool hit = ImGui::InvisibleButton("##part", ImVec2(tw, ph)), over = ImGui::IsItemHovered(), on = path == to; ImGui::PopID();
        dl->AddText(ImVec2(tx + 11 * k, q.y + std::floor((ph - z.y) / 2)), on || over ? l.ink : l.muted, name.c_str()); if (on) dl->AddRectFilled(ImVec2(tx + 6 * k, q.y + ph - 4 * k), ImVec2(tx + tw - 6 * k, q.y + ph), l.accent); if (hit) Go(s.address + (to.empty() ? "" : "/" + to)); tx += tw; }
    ImGui::SetCursorScreenPos(ImVec2(q.x, q.y + ph)); ImGui::Dummy(ImVec2(0, 0));
}

// ---- what a code mod draws with
static std::string Str(const char* t) { return t ? t : ""; }
static const EconomyPage PAGE = { nullptr, 0, 0,
    [](const char* t) { ui::Sub(t); }, [](const char* t) { ui::Note(t, paper::kInk); }, [](const char* l, const char* r) { ui::Row(l, r); }, [](const char* t, int strong) -> int { return ui::Button(t, strong != 0); }, [] { pages::Next(); }, [](const char* id, const char* label, float* v, const char* value) -> int { return ui::Slide(id, label, v, value); },
    [](const char* id, char* t, int n, const char* hint) -> int { return n > 0 && ui::Field(id, t, (size_t)n, hint); }, [](const char* a) { Go(a); }, [](const char* t) { pages::Say(t); },
    [](const char* id, const char* from, const char* subject, const char* small, const char* when, int fresh) -> int { return ui::Mail(id, Str(from), Str(subject), Str(small), Str(when), fresh != 0); },
    [](const char* from, const char* address, const char* to, const char* subject, const char* when) { ui::Letter(Str(from), Str(address), Str(to), Str(subject), Str(when)); } };
static double down = 0;
static bool Safely(const EconomySite& f, uintptr_t site, const EconomyPage* p) { __try { f.draw(site, p); return true; } __except (EXCEPTION_EXECUTE_HANDLER) { return false; } }
static void DrawOwn(Own& o, const Where& w, const std::string& path) {
    if (o.faults >= 3) { ui::Note("This site is down. The mod that made it failed three times."); return; } EconomyPage p = PAGE; p.path = path.c_str(); p.width = ImGui::GetContentRegionAvail().x; p.start = w.rows != nullptr; if (!Safely(o.f, w.site, &p)) { o.faults++; ml->Log(MOD, "the site %s failed", o.address.c_str()); }
}

// A page that fails says so in its place. Without this the loader would turn all of Economy off.
template <class F> static void Page(const std::string& at, F draw) {
    static std::string bad, said; if (bad == at && ImGui::GetTime() - down < 5) { ui::Note("This page could not be shown: " + said + ". mods/modloader.log has it too. The other pages still work."); return; }
    ImGuiErrorRecoveryState state; ImGui::ErrorRecoveryStoreState(&state);
    try { draw(); return; } catch (const std::exception& e) { said = e.what(); } catch (...) { said = "unknown"; }
    ImGui::ErrorRecoveryTryToRecoverState(&state); bad = at; down = ImGui::GetTime(); ml->Log(MOD, "the page %s failed: %s", at.c_str(), said.c_str());
}
bool Frame(const Where& w, const char* close) {
    catalog::Tick(); Marks(); bool shut = false; const float k = paper::S(); ImDrawList* dl = ImGui::GetWindowDrawList(); const ImVec2 a = ImGui::GetWindowPos(), z = ImGui::GetWindowSize(), b(a.x + z.x, a.y + z.y); const economy::Company& c = host::Company();
    const std::string at = past[here], name = Name(at); std::string path = Path(at); const economy::Site* found = host::Web().Find(name); Own* own = nullptr; for (Own& o : owned) if (o.address == name) own = &o; const economy::Site s = name == "office" ? Office() : own ? own->look : found && found->kind != "own" ? *found : StartSite();
    // the frame: a tab, the company's money, a cross; then the bar with the address; then bookmarks
    dl->PushClipRectFullScreen(); for (int i = 3; i >= 1; i--) dl->AddRectFilled(ImVec2(a.x - i + 3, a.y - i + 5), ImVec2(b.x + i + 3, b.y + i + 5), IM_COL32(0, 0, 0, 24), 8 * k); dl->AddRectFilled(a, b, FRAME, 7 * k); dl->PopClipRect();
    const float edge = 7 * k, r1 = 34 * k, r2 = 40 * k, r3 = 29 * k; const ui::Look look = name == "office" ? [] { ui::Look l; l.page = paper::kPaperTop; return l; }() : LookOf(s); const ImVec2 tab(a.x + 12 * k, a.y + 6 * k), tab2(std::min(tab.x + 250 * k, b.x - 368 * k), a.y + r1);
    dl->AddRectFilled(tab, tab2, BAR, 7 * k, ImDrawFlags_RoundCornersTop); dl->AddRectFilled(ImVec2(tab.x + 10 * k, tab.y + 8 * k), ImVec2(tab.x + 23 * k, tab.y + 21 * k), look.head, 3 * k); dl->PushClipRect(tab, ImVec2(tab2.x - 8 * k, tab2.y), true); { paper::Font f(paper::fBold, paper::kCaps); dl->AddText(ImVec2(tab.x + 31 * k, tab.y + 6 * k), PALE, s.title.c_str()); } dl->PopClipRect();
    { paper::Font f(paper::fMonoBold, paper::kMono * 1.05f); const std::string m = Dollars(c.Money()); const ImVec2 t = ImGui::CalcTextSize(m.c_str()); const float x = b.x - 122 * k - t.x; dl->AddText(ImVec2(x, a.y + 9 * k), c.Money() < 0 ? IM_COL32(255, 122, 104, 255) : IM_COL32(178, 214, 140, 255), m.c_str()); paper::Font g(paper::fLabel, paper::kSmall); const ImVec2 q = ImGui::CalcTextSize(c.name.c_str()); if (x - q.x - 12 * k > tab2.x + 8 * k) dl->AddText(ImVec2(x - q.x - 12 * k, a.y + 11 * k), DULL, c.name.c_str()); }
    bool bell = false, cart = false; const auto Many = [&](int n, float x) {        // a number at the corner of a sign
        paper::Font f(paper::fBold, paper::kSmall * .8f); const std::string t = n > 99 ? "99+" : std::to_string(n); const ImVec2 q = ImGui::CalcTextSize(t.c_str()); const float r = std::max(q.x / 2 + 3.5f * k, 7.5f * k); const ImVec2 o(x, a.y + 11 * k);
        dl->AddRectFilled(ImVec2(o.x - r, o.y - 7.5f * k), ImVec2(o.x + r, o.y + 7.5f * k), IM_COL32(196, 58, 40, 255), 7.5f * k); dl->AddText(ImVec2(o.x - q.x / 2, o.y - q.y / 2), IM_COL32_WHITE, t.c_str()); };
    if (c.Founded()) {                                            // the shopping cart: with how much is in it
        const int in = sites::Carted(); ImGui::SetCursorScreenPos(ImVec2(b.x - 110 * k, a.y + 4 * k)); cart = Icon("##cart", CART, true, in > 0); if (ImGui::IsItemHovered()) { paper::Font f(paper::fLabel, paper::kSmall); ImGui::SetTooltip(in ? "Cart: %d" : "Cart: empty", in); } if (in) Many(in, b.x - 87 * k); }
    if (c.Founded()) {                         // the notifications: with how many are new
        const int fresh = c.Unread(); ImGui::SetCursorScreenPos(ImVec2(b.x - 72 * k, a.y + 4 * k)); bell = Icon("##bell", BELL, true, fresh > 0); if (ImGui::IsItemHovered()) { paper::Font f(paper::fLabel, paper::kSmall); ImGui::SetTooltip(fresh ? "Notifications: %d new" : "Notifications", fresh); }
        if (fresh) Many(fresh, b.x - 49 * k); }
    ImGui::SetCursorScreenPos(ImVec2(b.x - 38 * k, a.y + 4 * k)); shut = Icon("##shut", CROSS, true); if (close && ImGui::IsItemHovered()) { paper::Font f(paper::fLabel, paper::kSmall); ImGui::SetTooltip("%s", close); }
    dl->AddRectFilled(ImVec2(a.x, a.y + r1), ImVec2(b.x, a.y + r1 + r2 + r3), BAR); ImGui::SetCursorScreenPos(ImVec2(a.x + 10 * k, a.y + r1 + 6 * k));
    const size_t was = here; size_t to = here; if (Icon("##back", BACK, here > 0)) to = here - 1; ImGui::SameLine(0, 2 * k); if (Icon("##forth", FORTH, here + 1 < past.size())) to = here + 1; ImGui::SameLine(0, 2 * k); const bool start = Icon("##home", HOME, true); ImGui::SameLine(0, 8 * k);
    const ImVec2 f0 = ImGui::GetCursorScreenPos(); const float fw = b.x - 46 * k - f0.x; const std::string shown = name == "office" ? Host() + (path.empty() ? "" : "/" + path) : at; if (!typing) snprintf(typed, sizeof typed, "%s", shown.c_str()); bool enter; {
        ImGui::PushStyleColor(ImGuiCol_FrameBg, FIELD); ImGui::PushStyleColor(ImGuiCol_Text, PALE); ImGui::PushStyleColor(ImGuiCol_TextDisabled, DULL); ImGui::PushStyleColor(ImGuiCol_TextSelectedBg, paper::Col(PALE, .3f)); ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 14 * k); ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(14 * k, 5.5f * k)); ImGui::SetNextItemWidth(fw); paper::Font f(paper::fLabel, paper::kLabel * .92f);
        enter = ImGui::InputTextWithHint("##address", "Type an address, or what you are looking for", typed, sizeof typed, ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_AutoSelectAll); typing = ImGui::IsItemActive(); ui::Keep(typed, sizeof typed); ImGui::PopStyleVar(2); ImGui::PopStyleColor(4); }
    ImGui::SetCursorScreenPos(ImVec2(b.x - 38 * k, a.y + r1 + 6 * k)); if (Icon("##star", STAR, name != HOME_SITE, std::find(marks.begin(), marks.end(), name) != marks.end())) Mark(name);
    ImGui::SetCursorScreenPos(ImVec2(a.x + 10 * k, a.y + r1 + r2)); ImGui::PushClipRect(ImVec2(a.x, a.y + r1 + r2), ImVec2(b.x - 6 * k, a.y + r1 + r2 + r3), true); std::string mark; bool first = true;
    for (const std::string& m : marks) { const economy::Site* q = host::Web().Find(m); static const economy::Site home = StartSite(); if (m == HOME_SITE) q = &home; for (const Own& o : owned) if (o.address == m) q = &o.look; if ((!q && m != "office") || (q && !sites::Open(*q))) continue; const std::string t = m == "office" ? "Your office" : q->title; float tw; { paper::Font f(paper::fLabel, paper::kSmall); tw = ImGui::CalcTextSize(t.c_str()).x + 24 * k; }
        if (!first) { ImGui::SameLine(0, 1 * k); if (ImGui::GetCursorScreenPos().x + tw > b.x - 8 * k) { ImGui::NewLine(); break; } } first = false; if (Chip("##m" + m, t, m == name, m == "office" ? paper::kPaperTop : Hex(q->head, PALE), q ? (float)q->round : 0)) mark = m; }
    ImGui::PopClipRect();
    // the page
    const float y0 = a.y + r1 + r2 + r3; ImGui::SetCursorScreenPos(ImVec2(a.x + edge, y0)); {
        ui::Wear wear(look); dl->AddRectFilled(ImVec2(a.x + edge, y0), ImVec2(b.x - edge, b.y - edge), look.page); if (name == "office") dl->AddRectFilledMultiColor(ImVec2(a.x + edge, y0), ImVec2(b.x - edge, b.y - edge), paper::kPaperTop, paper::kPaperTop, paper::kPaperBot, paper::kPaperBot);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0)); ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0, 0)); ImGui::BeginChild("##view", ImVec2(z.x - 2 * edge, b.y - edge - y0)); std::vector<std::pair<std::string, std::string>> parts; if (name == "office") parts = pages::Office(w.rows != nullptr); else if (found) parts = sites::Parts(s); if (s.kind != "start") Banner(s, parts, path); ImGui::PopStyleVar(2);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(22 * k, 12 * k)); if (top) { ImGui::SetNextWindowScroll(ImVec2(0, 0)); top = false; } ImGui::PushID(at.c_str());
        if (ImGui::BeginChild("##page", ImVec2(0, 0), ImGuiChildFlags_AlwaysUseWindowPadding)) { ImGui::PopStyleVar(); Page(at, [&] { if (name == "office") pages::Office(w, path); else if (own) DrawOwn(*own, w, path); else if (found && found->kind != "own") sites::Draw(w, *found, path); else sites::Start(w, path); }); } else ImGui::PopStyleVar(); ImGui::EndChild(); ImGui::PopID();
        if (const std::string t = pages::Saying(); !t.empty()) {  // a strip over the foot of the page: nothing moves under the mouse
            paper::Font f(paper::fBold, paper::kLabel); ImDrawList* up = ImGui::GetForegroundDrawList(); const ImVec2 q = ImGui::CalcTextSize(t.c_str()); const float wide = std::min(q.x + 44 * k, z.x - 40 * k), x = a.x + (z.x - wide) / 2, y = b.y - edge - 58 * k;
            up->AddRectFilled(ImVec2(x, y), ImVec2(x + wide, y + 38 * k), IM_COL32(38, 35, 31, 240), 8 * k); up->PushClipRect(ImVec2(x, y), ImVec2(x + wide - 8 * k, y + 38 * k), true); up->AddText(ImVec2(x + 22 * k, y + std::floor((38 * k - q.y) / 2)), PALE, t.c_str()); up->PopClipRect();
        } ImGui::EndChild();
    }
    if (to != was) { here = to; top = true; pages::Unfold(); pages::Hush(); } if (start) { pages::Hush(); Go(HOME_SITE); } if (bell) { pages::Hush(); Go("office/messages"); } if (cart) { pages::Hush(); Go("office/cart"); } if (!mark.empty()) { pages::Hush(); Go(mark); } if (enter) { const std::string t = typed; typing = false; Go(t); } return shut;
}
}
