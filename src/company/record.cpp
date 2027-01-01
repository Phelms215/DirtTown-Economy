#include "record.h"
#include <algorithm>

namespace economy {
static const std::vector<RowKind> KINDS = { { "tag", "id", "tag", "id item asset with at site paid x.*", "" }, { "shipped", "good", "", "good amount", "" }, { "pour", "", "", "material at m3 there had", "" } };
uint32_t Record::Add(Tag t) { t.id = next++; const uint32_t id = t.id; tags.emplace(id, std::move(t)); return id; }
std::string Record::Save() const {
    Data d; d.top = top; if (!top.Find("format")) d.top.Set("format", 1); d.top.Set("world", world).Set("sold", sold).Set("next", (double)next).Set("laid", Array(laid.begin(), laid.end()));
    for (const auto& [id, t] : tags) {
        Table& o = d.Add("tag"); o.Set("id", (double)id).Set("item", t.item).Set("asset", t.asset).Set("with", t.with).Set("at", Array{ t.at[0], t.at[1], t.at[2] }).Set("site", t.site).Set("paid", t.paid);
        for (const auto& [k, v] : t.notes) o.Set("x." + k, v);     // so that no note can be taken for one of ours
    }
    for (const auto& [good, n] : shipped) d.Add("shipped").Set("good", good).Set("amount", n);
    for (const Pour& p : pours) d.Add("pour").Set("material", p.material).Set("at", Array{ p.x, p.z }).Set("m3", p.m3).Set("there", p.there).Set("had", p.had);
    rest.Add(&d); return Write(d);
}
bool Record::Load(const std::string& text, std::string* why) {
    Data d; Record r; auto no = [&](const std::string& w) { if (why) *why = w; return false; };
    std::string bad; if (!Parse(text, &d, &bad)) return no(bad);
    if (const double f = d.top.Number("format"); !(f >= 1 && f < 1e6)) return no("it has no version");
    r.rest.Open(&d, KINDS, nullptr); r.top = d.top; r.next = r.rest.Next("tag");
    r.world = d.top.Text("world"); r.sold = d.top.Number("sold"); for (const std::string& c : d.top.Texts("laid")) r.laid.insert(c);
    for (const Table* t : d.All("tag")) {
        Tag g; const auto at = t->Numbers("at"); g.id = (uint32_t)t->Number("id"); g.item = t->Text("item"); g.asset = t->Text("asset"); g.with = t->Text("with"); g.site = t->Flag("site"); g.paid = t->Flag("paid");
        if (!g.id || g.item.empty() || at.size() != 3 || r.tags.count(g.id)) { r.rest.Hold({ "tag", true, *t }); continue; }
        for (size_t i = 0; i < 3; i++) g.at[i] = at[i];
        for (const auto& [k, v] : t->keys) if (k.rfind("x.", 0) == 0) g.notes[k.substr(2)] = t->Text(k);
        r.next = std::max(r.next, g.id + 1); r.tags.emplace(g.id, std::move(g));
    }
    for (const Table* t : d.All("shipped")) if (const double n = t->Number("amount"); n > 0) r.shipped[t->Text("good")] = n;
    for (const Table* t : d.All("pour")) { Pour p; const auto at = t->Numbers("at"); p.material = t->Text("material"); p.m3 = t->Number("m3"); p.there = t->Number("there"); p.had = t->Number("had", -1); if (at.size() == 2 && !p.material.empty() && p.m3 > p.there && p.there >= 0) { p.x = at[0]; p.z = at[1]; r.pours.push_back(p); } }
    r.next = std::max(r.next, (uint32_t)d.top.Number("next", 1)); *this = std::move(r); return true;
}
}
