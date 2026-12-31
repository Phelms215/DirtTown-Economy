#include "../src/company/record.h"
#include "check.h"
using namespace economy;
int main() {
    Record r; r.world = "abc"; r.sold = 1234; r.laid = { "storm" }; Tag t; t.item = "truck"; t.asset = "truck:1"; t.at[1] = 7.25; t.paid = true; t.notes["m3"] = "4.5"; t.notes["item"] = "not ours \"x\"\n";
    const uint32_t a = r.Add(t), b = r.Add({ 0, "pipe", "", "", {}, true, false, {} }); std::string why; Record q;
    Check("numbers of their own", a && b && a != b); Check("it reads back the same", q.Load(r.Save(), &why) && q.Save() == r.Save());
    r.pours = { { "gravel", 1.5, -2, 40, 12.25, 3.5 } }; Check("a heap that is still coming goes along", q.Load(r.Save(), &why) && q.pours.size() == 1 && q.pours[0].material == "gravel" && q.pours[0].z == -2 && q.pours[0].m3 == 40 && q.pours[0].there == 12.25 && q.pours[0].had == 3.5);
    Check("notes do not mix with ours", q.Get(a)->item == "truck" && q.Get(a)->notes["item"] == "not ours \"x\"\n" && q.Get(a)->notes["m3"] == "4.5" && q.world == "abc" && q.sold == 1234 && q.laid.count("storm"));
    Check("a number is not used twice", r.Remove(b) && !r.Remove(b) && r.Add(t) > b); const std::string was = q.Save();
    Check("a broken file changes nothing", !q.Load("format = 1\n[[tag]]\nid = 1\n", &why) && !q.Load("x", &why) && !q.Load("format = 9\n", &why) && q.Save() == was); return Done();
}
