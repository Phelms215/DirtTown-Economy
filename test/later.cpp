#include "../src/company/file.h"
#include "../src/company/later.h"
#include "check.h"
#include <chrono>
#include <filesystem>
#include <thread>
using namespace economy;
int main() {
    const std::string dir = (std::filesystem::temp_directory_path() / "economy_later").string(), f = dir + "/company.toml"; std::filesystem::remove_all(dir); std::filesystem::create_directories(dir);
    Later& later = *new Later; std::string t, from; later.Wait(); Check("nothing to do is done at once", later.Failed().empty());
    for (int i = 0; i < 20; i++) later.Add(1, [f, i](std::string* why) { std::this_thread::sleep_for(std::chrono::milliseconds(1)); return SaveSafely(f, std::to_string(i), why); });
    later.Wait(); Check("the last one written is what is there", LoadSafely(f, &t, &from) && t == "19" && from == f);
    Check("and the one before it is kept beside it", LoadSafely(f, &t, &from) && ReadFile(f + ".1", &t) && t.rfind("18\n", 0) == 0);
    Check("none of them failed", later.Failed().empty());
    later.Add(2, [&](std::string* why) { *why = "the disk is full"; return false; }); later.Add(1, [f](std::string* why) { return SaveSafely(f, "after", why); }); later.Wait();
    const auto bad_ = later.Failed(); Check("one that fails is told once", bad_.size() == 1 && bad_[0].sort == 2 && bad_[0].why == "the disk is full" && later.Failed().empty());
    Check("and those after it are written all the same", LoadSafely(f, &t, &from) && t == "after");
    std::string mine = "as it was"; later.Add(1, [f, mine](std::string* why) { std::this_thread::sleep_for(std::chrono::milliseconds(20)); return SaveSafely(f, mine, why); }); mine = "changed since"; later.Wait();
    Check("it writes what was so when it was asked", LoadSafely(f, &t, &from) && t == "as it was");
    {   // the disk refuses a company: it is kept, tried again without another change, and each company has its own
        namespace fs = std::filesystem; const std::string a = dir + "/a/company.toml", b = dir + "/b/company.toml", wall = a + ".new"; std::string why; Owed owed;
        Check("a file the disk takes is not owed", owed.Put(a, "100", &why) && owed.All().empty() && owed.Get(a, &t) && t == "100"); fs::create_directories(wall);
        later.Add(1, [&](std::string* w) { return owed.Put(a, "60", w); }); later.Wait(); Check("a purchase that could not be written is told", later.Failed().size() == 1 && owed.All().size() == 1);
        Check("whoever reads that company finds the purchase", owed.Get(a, &t) && t == "60"); { Owed next; Check("the next start does as well", next.Get(a, &t) && t == "60"); }
        Check("another company is written meanwhile", owed.Put(b, "7", &why) && owed.Get(b, &t) && t == "7" && owed.All().size() == 1 && owed.Get(a, &t) && t == "60");
        Check("while the disk refuses it stays owed", !owed.Again(a, &why) && owed.All().size() == 1); Check("one that is undone when it fails leaves nothing", !owed.Put(a, "machine twice", &why, false) && owed.Get(a, &t) && t == "60");
        fs::remove(wall); Check("then it is written, once", owed.Again(a, &why) && owed.All().empty() && LoadSafely(a, &t, &from) && t == "60" && !fs::exists(a + ".spare") && owed.Again(a, &why) && !fs::exists(a + ".2"));
        fs::create_directories(wall); owed.Put(a, "50", &why); fs::remove(wall); Check("a newer one takes its place", owed.Put(a, "40", &why) && owed.Again(a, &why) && LoadSafely(a, &t, &from) && t == "40");
        fs::create_directories(wall); owed.Put(a, "30", &why); owed.Drop(a); fs::remove(wall); Check("a company that is closed down does not come back", owed.Again(a, &why) && LoadSafely(a, &t, &from) && t == "40" && !fs::exists(a + ".spare"));
    }
    std::filesystem::remove_all(dir); return Done();
}
