// The mods that are installed, wherever: in the game's mods folder, unpacked there by the loader, in the player's folder or from the Workshop
#pragma once
#include <functional>
#include <string>
#include <vector>
namespace mods {
struct Mod { std::string folder, name, title; };                   // the whole path; the folder's name; what its mod.toml calls it
void Init(const std::string& ours);                                // the folder Economy is in
void Look(const std::string& player);                              // the player's folder, or "". Reads them anew
const std::vector<Mod>& All();                                     // ours first, so that others can replace what is in it
void Files(const std::string& sort, const std::function<void(const Mod&, const std::string& file)>& f);      // every <name>.<sort>, as "prices.toml"
}
