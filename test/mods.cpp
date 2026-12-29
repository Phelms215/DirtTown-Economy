// Finding the installed mods, however they were put there
#include "check.h"
#include "../src/mods.cpp"
#include <filesystem>
#include <fstream>
#include <algorithm>
namespace fs = std::filesystem;
static void Mod(const fs::path& p, const std::string& toml) { fs::create_directories(p); std::ofstream(p / "mod.toml") << toml; std::ofstream(p / (p.filename().string() + ".prices.toml")) << "[goods]\n"; }
static bool Has(const std::string& name) { const auto& a = mods::All(); return std::any_of(a.begin(), a.end(), [&](const mods::Mod& m) { return m.name == name; }); }
int main() {
    const fs::path top = fs::temp_directory_path() / "economy_mods_test", m = top / "common" / "Game" / "mods"; fs::remove_all(top);
    Mod(m / "planner", "name = \"Planner\"\n"); Mod(m / "_off", "name = \"Off\"\n"); Mod(m / "concrete", "# a comment\nversion = \"1\"\nname = \"Concrete & Asphalt\"\n[[item]]\nname = \"not this\"\n");
    Mod(m / ".unpacked" / "HandTools-0.1.0" / "hand_tools", "name = \"Hand Tools\"\n"); Mod(m / ".unpacked" / "Flat-1", "name = \"Flat\"\n"); std::ofstream(m / ".unpacked" / "Flat-1.stamp") << "x";
    Mod(top / "workshop" / "content" / "5275590" / "3852823756", "name = \"From the Workshop\"\n"); Mod(top / "player" / "mods" / "mine", "name = \"Mine\"\n");
    const fs::path plain = m / "economy", zip = m / ".unpacked" / "Economy-0.1.0" / "economy"; Mod(plain, "name = \"Economy\"\n");
    auto All = [&](const char* how) {
        mods::Look((top / "player").string()); const auto& a = mods::All(); const std::string h = how;
        Check((h + ": ours is first").c_str(), !a.empty() && a[0].name == "economy" && a[0].title == "Economy" && std::count_if(a.begin(), a.end(), [](const mods::Mod& x) { return x.name == "economy"; }) == 1);
        Check((h + ": all are found").c_str(), Has("planner") && Has("concrete") && Has("hand_tools") && Has("Flat-1") && Has("3852823756") && Has("mine"));
        Check((h + ": one that is switched off is not").c_str(), !Has("_off") && !Has(".unpacked"));
    };
    mods::Init(plain.string() + "/"); All("in the folder");
    for (const mods::Mod& x : mods::All()) if (x.name == "concrete") Check("its own name, not that of an item", x.title == "Concrete & Asphalt");
    size_t n = 0; mods::Files("prices.toml", [&](const mods::Mod&, const std::string&) { n++; }); Check("one price list of each", n == mods::All().size());
    fs::remove_all(plain); Mod(zip, "name = \"Economy\"\n"); mods::Init(zip.string() + "/"); All("in a zip");
    fs::remove_all(top);
    std::string text, why; economy::Data d; Check("our price list reads", economy::ReadFile("mod/economy.prices.toml", &text) && economy::Parse(text, &d, &why) && d.One("goods") && d.One("about"));
    for (const char* part : { "machines", "goods" }) for (const auto& [k, v] : d.One(part)->keys) Check(("a price above 0 and a description: " + k).c_str(), d.One(part)->Number(k) > 0 && !d.One("about")->Text(k).empty());
    return Done();
}
