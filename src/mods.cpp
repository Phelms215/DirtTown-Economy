#include "mods.h"
#include "company/data.h"
#include "company/file.h"
#include <filesystem>

namespace mods {
namespace fs = std::filesystem;
static fs::path us; static std::vector<Mod> all;
static fs::path P(const std::string& s) { return fs::path(std::u8string(s.begin(), s.end())); }
static std::string S(const fs::path& p) { const auto u = p.generic_u8string(); return std::string(u.begin(), u.end()); }
void Init(const std::string& ours) { us = P(ours); if (!us.has_filename()) us = us.parent_path(); }

// The name out of a mod.toml. Those have more in them than our reader knows, so only the lines before the first section are looked at
static std::string Title(const fs::path& mod) {
    std::string t; if (!economy::ReadFile(S(mod / "mod.toml"), &t)) return "";
    for (size_t i = 0; i < t.size();) {
        const size_t e = std::min(t.find('\n', i), t.size()), a = t.find_first_not_of(" \t\r", i); if (a < e && t[a] == '[') break;
        if (a < e && t.compare(a, 4, "name") == 0) if (const size_t q = t.find('"', a); q < e) if (const size_t z = t.find('"', q + 1); z < e) return t.substr(q + 1, z - q - 1);
        i = e + 1;
    }
    return "";
}
static void Add(const fs::path& dir) {
    std::error_code e; if (!fs::is_directory(dir, e) || fs::equivalent(dir, us, e)) return;
    if (const std::string n = S(dir.filename()); !n.empty() && n[0] != '_' && n[0] != '.') all.push_back({ S(dir), n, Title(dir) });      // _name: switched off
}
static void In(const fs::path& folder) { std::error_code e; for (const auto& m : fs::directory_iterator(folder, e)) Add(m.path()); }
void Look(const std::string& player) {
    all.clear(); all.push_back({ S(us), S(us.filename()), Title(us) });
    fs::path mods = us.parent_path(); if (S(mods.parent_path().filename()) == ".unpacked") mods = mods.parent_path().parent_path();      // we came in a zip
    In(mods); std::error_code e; for (const auto& zip : fs::directory_iterator(mods / ".unpacked", e)) { if (fs::exists(zip.path() / "mod.toml", e)) Add(zip.path()); else In(zip.path()); }
    if (!player.empty()) In(P(player) / "mods");
    In(mods.parent_path().parent_path().parent_path() / "workshop" / "content" / "5275590");
}
const std::vector<Mod>& All() { return all; }
void Files(const std::string& sort, const std::function<void(const Mod&, const std::string&)>& f) { for (const Mod& m : all) for (const std::string& file : economy::FilesOf(m.folder, sort)) f(m, file); }
}
