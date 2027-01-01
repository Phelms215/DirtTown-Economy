// What we keep beside each save of a map: which machine on it is which, what other mods noted about them, which contracts were laid
// out there, and what the game had paid by then. Loading an older save brings the older record.
#pragma once
#include "data.h"
#include "rest.h"
#include <cstdint>
#include <map>
#include <set>
#include <vector>

namespace economy {
struct Tag {                                                       // one machine or thing that stands on the map
    uint32_t id = 0; std::string item, asset, with;                // asset: which of the company's. with: the one it came with, as a bucket with its digger
    double at[3] = {}; bool site = false, paid = false;            // site: it belongs to the map
    std::map<std::string, std::string> notes;
};
struct Pour { std::string material; double x = 0, z = 0, m3 = 0, there = 0, had = -1; };       // loose material that is being tipped: how much in all, how much of it is on the ground, and how much of the same lay round there before. -1: not known
class Record {
public:
    std::vector<Pour> pours;
    std::string world;                                             // the play-through: all saves that come from one start of the map
    double sold = 0;                                               // cents of material sold by the time of this save
    std::map<std::string, double> shipped;                         // and how much of each good had left by the edge
    std::set<std::string> laid;                                    // contracts whose site was prepared here
    uint32_t Add(Tag t);                                           // gives it its id
    bool Remove(uint32_t id) { return tags.erase(id) != 0; }
    Tag* Get(uint32_t id) { const auto i = tags.find(id); return i == tags.end() ? nullptr : &i->second; }
    const std::map<uint32_t, Tag>& Tags() const { return tags; }
    void Clear() { *this = {}; }
    std::string Save() const;
    bool Load(const std::string& text, std::string* why);          // false: nothing is changed. A row it cannot read stays in the file
private:
    std::map<uint32_t, Tag> tags; uint32_t next = 1; Rest rest; Table top;      // what is not ours to read, and goes back as it was
};
}
