// What the company has put in its shopping cart and not ordered yet. All of it is ordered at once, so that it can come on one truck.
#pragma once
#include <algorithm>
#include <string>
#include <vector>

namespace economy {
struct Cart {
    struct Line { std::string item; int n = 0; };
    static constexpr int MOST = 64;                                // things in all
    std::vector<Line> lines;                                       // in the order they were put in
    int Count() const { int k = 0; for (const Line& l : lines) k += l.n; return k; }
    int Of(const std::string& item) const { for (const Line& l : lines) if (l.item == item) return l.n; return 0; }
    void Set(const std::string& item, int n) {                     // 0 takes it out
        const auto i = std::find_if(lines.begin(), lines.end(), [&](const Line& l) { return l.item == item; });
        n = std::clamp(n, 0, MOST - Count() + Of(item));
        if (i == lines.end()) { if (n) lines.push_back({ item, n }); } else if (n) i->n = n; else lines.erase(i);
    }
    int Add(const std::string& item, int n = 1) { const int had = Of(item); Set(item, had + std::max(0, n)); return Of(item) - had; }      // how many went in
};
}
