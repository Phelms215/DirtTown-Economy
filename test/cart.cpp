// The shopping cart
#include "../src/company/cart.h"
#include "check.h"
using namespace economy;
int main() {
    Cart c; Check("it is empty", !c.Count() && !c.Of("a"));
    Check("put in", c.Add("a", 3) == 3 && c.Add("b") == 1 && c.Count() == 4 && c.Of("a") == 3);
    Check("more of the same is one line", c.Add("a", 2) == 2 && c.lines.size() == 2 && c.Of("a") == 5 && c.lines[0].item == "a");
    Check("nothing and less than nothing", c.Add("a", 0) == 0 && c.Add("a", -4) == 0 && c.Of("a") == 5 && c.Add("x", 0) == 0 && c.lines.size() == 2);
    c.Set("a", 1); Check("set", c.Of("a") == 1 && c.Count() == 2); c.Set("a", 0); Check("taken out", c.lines.size() == 1 && !c.Of("a")); c.Set("a", -1); Check("taken out twice", c.lines.size() == 1);
    Check("no more than it holds", c.Add("c", 500) == Cart::MOST - 1 && c.Count() == Cart::MOST && c.Add("d") == 0 && c.lines.size() == 2);
    c.Set("c", 1000); Check("nor when it is set", c.Count() == Cart::MOST); c.Set("b", 0); Check("room again", c.Add("d", 5) == 1); return Done();
}
