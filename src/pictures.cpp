#include "pictures.h"
#include "catalog.h"
#include "game/game.h"
#include "host.h"
#include <filesystem>
#include <set>

namespace pictures {
namespace fs = std::filesystem;
// The game makes those of the mods before it opens the first map. One asked for sooner it would take for missing until it is started again
static bool Made(const std::string& item) {
    static std::set<std::string> made; static int last = -1; static std::string of; const std::string home = host::Home();
    if (last != catalog::made || of != home) {
        last = catalog::made; of = home; made.clear(); std::error_code e; const fs::path dir = fs::path(std::u8string(home.begin(), home.end())).parent_path() / "mod-pictures";
        for (fs::directory_iterator i(dir, e), end; !e && i != end; i.increment(e)) { const auto u = i->path().filename().u8string(); std::string n(u.begin(), u.end()); size_t k = n.rfind('-'); if (k == std::string::npos || !k) continue; k = n.rfind('-', k - 1); if (k != std::string::npos) made.insert(n.substr(0, k)); }      // item-0123456789abcdef-p1.jpg
    }
    return made.count(item) != 0;
}
bool Draw(ImDrawList* dl, const std::string& item, ImVec2 a, ImVec2 b, float round) {
    static std::set<std::string> loaded, none; static int frame = -1, last = -1;
    if (last != catalog::made) { last = catalog::made; none.clear(); }
    const catalog::Item* i = catalog::Find(item); if (!i || none.count(item)) return false;
    if (!loaded.count(item)) {                                     // the first time it is read from the disk, some milliseconds each: one for each frame, so that a long list does not stall the game
        if (!i->mod.empty() && !Made(item)) return false;
        if (frame == ImGui::GetFrameCount() || !game::HasPictures()) return false; frame = ImGui::GetFrameCount();
    }
    if (game::Picture(dl, item.c_str(), a, b, round)) { loaded.insert(item); return true; }
    none.insert(item); return false;
}
}
