#include "keep.h"
#include <algorithm>
#include <sstream>

namespace economy {
// Our own words: of each list its name, then those that say which one it is, then the others. A test holds this against what is really written
struct Words { const char *list, *by, *rest; };
static const Words ALL[] = {
    { "", "", "format name home money reputation hour bills tenders done maps clear leave saves next_buyer" },
    { "loan", "id", "first owed payment rate missed bank" }, { "account", "bank", "balance average days" }, { "area", "kind x z", "w l yaw paid" },
    { "machine", "id", "item name rented where map to value rate hours parks cargo old" },
    { "contract", "id", "name client map text advance pays late hours reputation needs stage worked mods budget bid closes answer weight winner wants each got cut" },
    { "goal", "contract metric", "text need have most fresh base" }, { "rival", "contract name", "price reputation" }, { "paid", "world", "sold jobs" }, { "shipped", "world good", "amount" },
    { "message", "text map hour", "from read" }, { "entry", "id", "amount why map hour" }, { "good", "id", "name one many price left at fixed top" }, { "ground", "good map", "tons" },
    { "land", "map", "how state deal paid at got left asked asks m2" }, { "stands", "map by id", "n covers" } };
static std::vector<std::string> Split(const char* s) { std::istringstream in(s); std::vector<std::string> v; for (std::string w; in >> w;) v.push_back(w); return v; }
static const Words* Of(const std::string& list) { for (const Words& w : ALL) if (list == w.list) return &w; return nullptr; }
static Table Unknown(const Table& t, const Words& w) {
    const auto by = Split(w.by), rest = Split(w.rest); Table o; auto In = [](const std::vector<std::string>& v, const std::string& k) { return std::find(v.begin(), v.end(), k) != v.end(); };
    for (const auto& [k, v] : t.keys) if (!In(by, k) && !In(rest, k)) o.Set(k, v); if (o.keys.empty()) return o;
    for (const std::string& k : by) if (const Value* v = t.Find(k)) o.Set(k, *v); return o;
}
Data Strangers(const Data& d) {
    Data o; o.top = Unknown(d.top, ALL[0]); for (const Section& s : d.sections) { const Words* w = Of(s.name); if (!w || !*w->list) { o.sections.push_back(s); continue; } if (Table t = Unknown(s.table, *w); !t.keys.empty()) o.sections.push_back({ s.name, s.listed, std::move(t) }); }
    return o;
}
static std::string Mark(const Table& t, const std::vector<std::string>& by) { Data d; for (const std::string& k : by) if (const Value* v = t.Find(k)) d.top.Set(k, *v); return Write(d); }
void Merge(Data* out, const Data& strange) {
    for (const auto& [k, v] : strange.top.keys) if (!out->top.Find(k)) out->top.Set(k, v);
    for (const Section& s : strange.sections) {
        const Words* w = Of(s.name); if (!w || !*w->list) { out->sections.push_back(s); continue; } const auto by = Split(w->by); const std::string mark = Mark(s.table, by);
        for (Section& o : out->sections) if (o.name == s.name && Mark(o.table, by) == mark) { for (const auto& [k, v] : s.table.keys) if (!o.table.Find(k)) o.table.Set(k, v); break; }
    }
}
}
