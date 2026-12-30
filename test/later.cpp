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
    std::filesystem::remove_all(dir); return Done();
}
