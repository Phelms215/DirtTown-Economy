// How contracts stand, for other mods: how far one is, and what has changed since the last look
#pragma once
#include "company.h"

namespace economy {
double Percent(const Contract& c);                                 // 0 to 100: each goal counts the same. 100 only when all are met
struct Change { Contract now; Stage before = Stage::offered; bool fresh = false, gone = false; };      // fresh: it was not there before. gone: it is no longer on the list, and `now` is how it was last
class Standing {
public:
    void Start(const std::vector<Contract>& all) { last.clear(); Step(all); }      // what is there now is no news
    std::vector<Change> Step(const std::vector<Contract>& all);    // another stage, or another whole percent
private:
    struct One { Contract was; int percent = 0; }; std::map<std::string, One> last;
};
}
