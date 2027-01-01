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
    Check("a broken file changes nothing", !q.Load("x", &why) && !q.Load("a = 9\n", &why) && q.Save() == was);
    const std::string odd = "format = 3\nsky = \"blue\"\n" + was.substr(was.find("world")) + "\n[[tag]]\nid = 40\n\n[[tag]]\nid = 41\nitem = \"truck\"\nat = [1, 2, 3]\nglow = true\n\n[[moon]]\nface = 1\n"; Check("a row that makes no sense costs only itself", q.Load(odd, &why) && q.Tags().size() == 3 && q.Get(41)); const std::string once = q.Save();
    Check("and what we do not know stays in the file", once.find("format = 3") == 0 && once.find("sky = \"blue\"") != std::string::npos && once.find("id = 40") != std::string::npos && once.find("glow = true") != std::string::npos && once.find("[[moon]]") != std::string::npos);
    for (int i = 0; i < 50; i++) q.Load(q.Save(), &why); Check("it does not grow, and the number is not given again", q.Save() == once && q.Add(t) == 42); return Done();
}
