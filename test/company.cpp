#include "../src/company/company.h"
#include "../src/company/file.h"
#include "check.h"
#include <algorithm>
#include <cmath>
#include <filesystem>
using namespace economy;
static const char* STORM = R"(
[contract]
id = "storm_1"      # comment
name = "One pole down"
client = "Valley Electric"
map = "valley"
advance = 500
pays = 4000
late_per_hour = 100
hours = 3
reputation = 2
[[goal]]
metric = "poles"
text = "Stand the pole up again"
at_least = 1
[[goal]]
metric = "outage"
text = "Houses without power"
at_most = 0
)";
int main() {
    Data d; std::string why;
    Check("a data file reads", Parse(STORM, &d, &why) && d.All("goal").size() == 2);
    Check("and says where it is wrong", !Parse("a = 1\nb = [1, 2\n", &d, &why) && why.rfind("line ", 0) == 0);
    Check("a name twice is refused", !Parse("a = 1\na = 2\n", &d, &why) && why == "line 2: this name is there twice");
    Data w; w.top.Set("t", "a \"b\"\n\\").Set("n", 0.1).Set("l", Array{ 1.5, "x", true }); Data r;
    Check("what is written reads back the same", Parse(Write(w), &r, &why) && Write(r) == Write(w) && r.top.Text("t") == "a \"b\"\n\\" && r.top.Number("n") == 0.1);

    // a file that survives
    const std::string dir = (std::filesystem::temp_directory_path() / "economy_test").string(), f = dir + "/company.toml"; std::filesystem::remove_all(dir);
    std::string t, from;
    Check("no file is no company", !LoadSafely(f, &t, &from));
    Check("it saves", SaveSafely(f, "one", &why) && SaveSafely(f, "two", &why) && LoadSafely(f, &t, &from) && t == "two");
    std::filesystem::resize_file(f, 5); Check("cut short by a crash, the one before counts", LoadSafely(f, &t, &from) && t == "one" && from == f + ".1");
    Check("and a broken file does not push out a good one", SaveSafely(f, "three", &why) && LoadSafely(f + ".1", &t, nullptr) && t == "one");

    // money
    Company c; c.Here({}, { "poles", "outage" }); c.Found("Dirt & Sons", "home", 1000000);
    c.Take("job:1", 5000, "job"); c.Take("job:1", 5000, "job"); Check("an old save cannot pay twice", c.Money() == 1005000);
    Check("nothing is bought without money", !c.Buy("t1", "truck", "Truck", 2000000) && c.Money() == 1005000 && !c.Find("t1"));
    Check("a truck is bought", c.Buy("t1", "truck", "Truck", 500000) && c.Money() == 505000); Check("only once", !c.Buy("t1", "truck", "Truck", 500000) && c.Money() == 505000);

    // one place at a time, whatever the maps say
    Check("it goes to the yard", c.Place("t1", "home")); Check("not to two maps", !c.Place("t1", "valley"));
    Check("it leaves with its load", c.Depart("t1", "valley", "dirt 4.5"));
    Company crash; Check("a crash on the road", crash.Load(c.Save(), &why) && crash.Find("t1")->where == Where::road);
    std::string load; Check("it arrives with the load, once", crash.Arrive("t1", &load) && load == "dirt 4.5" && !crash.Arrive("t1", &load));
    Check("a sold machine pays once", c.Arrive("t1", nullptr) && c.Sell("t1") && !c.Sell("t1") && c.Money() == 805000);

    // rent, by the hour spent there
    Check("a digger is rented", c.Rent("r1", "digger", "Digger", 12000) && c.Place("r1", "valley"));
    for (int i = 0; i < 150; i++) c.Pass("valley", 0.01);
    c.Pass("home", 5); const Cents before = c.Money();
    Check("hours elsewhere cost nothing", before == 805000 - 12000); Check("the rest is billed when it goes back", c.Return("r1") && std::llabs(c.Money() - (before - 6000)) <= 1);

    // contracts
    Contract k; Parse(STORM, &d, &why); Check("a contract with a site of its own reads", ReadContract(d, &k, &why) && k.pays == 400000 && k.goals[1].most);
    { Company n; Contract o; std::string y; o.id = "site"; o.map = "valley"; Goal down, line; down.metric = "broken"; down.most = true; down.need = 0; line.metric = "line_m"; line.need = 40; line.fresh = true; o.goals = { down, line };
      n.Found("N", "valley", 1000000); n.Offer(o); n.Accept("site", &y); const auto say = [&](double b, double l) { n.Measure("valley", "broken", b); n.Measure("valley", "line_m", l); };
      say(-1, -1); Check("nothing is met while the site is being set up", !n.Contracts()[0].Ready() && !n.Contracts()[0].goals[0].Met() && !n.Contracts()[0].goals[1].Met());
      say(3, 62); Check("what stands there after that does not count as new", n.Contracts()[0].goals[1].have == 0 && !n.Contracts()[0].Ready()); say(0, 104); Check("the repaired line does", n.Contracts()[0].Ready()); }
    Check("it is offered once", c.Offer(k) && !c.Offer(k));
    { Company n; Contract o = k, late = k; n.Found("N", "valley", 1000000); n.Offer(o); late.text = "new text"; late.mods = { "Lines & Power" }; n.Offer(late);
      Check("an offer that is not signed follows the mod's file", n.Contracts().size() == 1 && n.Contracts()[0].text == "new text" && n.Contracts()[0].mods.size() == 1);
      Contract worked = k; worked.text = "newer"; Company m; m.Found("M", "valley", 1000000); m.Offer(k); std::string y; const bool signed_ = m.Accept(k.id, &y); m.Offer(worked);
      Check("one that is signed does not change", signed_ && m.Contracts()[0].text != "newer" && m.Contracts()[0].stage == Stage::active); } const Cents had = c.Money(); const double name = c.reputation;
    Check("accepting pays the advance", c.Accept("storm_1", &why) && c.Money() == had + 50000); Check("unfinished work is not paid", !c.Finish("storm_1", &why) && c.Money() == had + 50000);
    c.Pass("valley", 2); c.Pass("home", 20); Check("its time stands still while you are away", c.Active("valley")->worked == 2); c.Pass("valley", 2);
    c.Measure("valley", "outage", 1); c.Measure("valley", "poles", 1); Check("both goals count", !c.Finish("storm_1", &why)); c.Measure("valley", "outage", 0);
    Check("finished an hour late", c.Finish("storm_1", &why) && c.Money() == had + 50000 + 390000 && c.reputation == name + 1); Check("and it says so", c.Contracts()[0].Off() == 10000); Check("and paid once", !c.Finish("storm_1", &why));
    for (int i = 0; i < 500; i++) c.Take("x" + std::to_string(i), 1, "x");
    Company again; Check("the company reads back the same", again.Load(c.Save(), &why) && again.Save() == c.Save()); again.Take("job:1", 5000, "job"); Check("old payments are still known", again.Money() == c.Money());
    Check("a broken file changes nothing", !again.Load("format = 1\n[[machine]]\nid = \"a\"\n", &why) && again.Money() == c.Money()); Check("money reads well", Dollars(123456700) == "$1 234 567" && Dollars(-5000) == "-$50");

    std::filesystem::remove_all(dir);
    {
        Company k; k.Found("Fleet", "home", 100000); const std::map<std::string, Cents> price{ { "truck", 60000 } }; using L = std::vector<Seen>;
        L v{ { "", "truck", "Truck", true } }; k.See("home", &v, price); Check("what stood there already is free", k.Money() == 100000 && k.Fleet().size() == 1 && !v[0].id.empty());
        const std::string one = v[0].id; v.push_back({ "", "truck", "Truck" }); k.See("home", &v, price); const std::string two = v[1].id;
        Check("a second one of the same name is paid for", k.Money() == 40000 && k.Fleet().size() == 2 && one != two && !two.empty()); k.See("home", &v, price); Check("once", k.Money() == 40000);
        v.push_back({ "", "truck", "Truck" }); k.See("home", &v, price); Check("what it cannot pay gets no id", v[2].id.empty() && k.Fleet().size() == 2);
        v = { { two, "truck", "Truck" } }; k.See("home", &v, price); Check("the one that went is at the depot", k.Find(one)->where == Where::depot && k.Find(two)->where == Where::map);
        v = { { "", "truck", "Truck" } }; k.See("other", &v, price); Check("and comes out of it again", v[0].id == one && k.Money() == 40000 && k.Find(one)->map == "other" && k.Find(two)->map == "home");
        { Company q = k; q.ToDepot(two); q.Load_(two, "[[other]]\nmod = \"x\"\n"); Check("what is mounted on it is kept at the depot", q.Find(two)->cargo.size() > 5); std::set<std::string> seen;
          Check("and handed out once", q.Place(two, "home") && q.Find(two)->cargo.empty()); }
        const std::string load = "[[loose]]\nw = 0.5\nsaid = \"a \\\"b\\\"\"\n"; Company r; std::string got; k.Depart(two, "other", ""); k.Load_(two, load);
        Check("a load of many lines reads back", r.Load(k.Save(), &why) && r.Save() == k.Save() && r.Arrive(two, &got) && got == load);
        Check("one that could not leave stays", k.Stay(two) && k.Find(two)->where == Where::map && k.Find(two)->map == "home" && k.Find(two)->cargo.empty());
        Check("goods are paid each time, not kept", k.Goods("pole", 15000, "home") && k.Goods("pole", 15000, "home") && !k.Goods("pole", 15000, "home") && k.Money() == 10000 && k.Fleet().size() == 2);
        const size_t lines = k.Ledger().size(); k.Till(-2550, "Delivery", "home"); k.Till(-450, "Delivery", "home"); Check("what the game takes comes off, on one line", k.Money() == 7000 && k.Ledger().size() == lines + 1);
        k.Till(-10000, "Delivery", "home"); k.Till(20000, "Job pay", "home"); k.Till(0, "Job pay", "home"); Check("even into debt, and what it pays comes in", k.Money() == 17000 && k.Ledger().size() == lines + 2);
        Company t; Check("the till reads back the same", t.Load(k.Save(), &why) && t.Save() == k.Save() && t.Money() == 17000);
        k.Pass("valley", 1); Company n; Check("it knows where it has been", n.Load(k.Save(), &why) && n.maps.count("valley"));
    }
    {   // the bank
        std::string y; Company c; c.Found("Loans", "home", 5000000); Check("credit without a name or machines", c.Credit() == 5000000 && !c.Borrow(5000001, 10, &y));
        Check("a loan pays out", c.Borrow(2000000, 10, &y) && c.Money() == 7000000 && c.Owed() == 2000000 && c.Credit() == 3000000);
        for (int d = 0; d < 9; d++) c.Pass("home", DAY); Check("nine days later a last payment is owed", c.Loans().size() == 1 && c.Owed() > 0 && c.Owed() <= c.Loans()[0].payment);
        c.Pass("home", DAY); Check("and the tenth day ends it", c.Loans().empty() && c.Money() < 5000000 && c.Money() > 4800000);
        c.Borrow(1000000, 20, &y); const std::string id = c.Loans()[0].id; Check("paid back early", c.Repay(id, 99999999) && c.Loans().empty() && !c.Repay(id, 1));
        Company p; p.Found("Poor", "home", 100000000); p.Buy("a", "truck", "Truck", 6000000); p.Buy("b", "big", "Big one", 60000000); p.Lend(10000000, .01, 10); p.reputation = 5; p.Spend("gone", p.Money(), "lost");
        p.Pass("home", DAY); p.Pass("home", DAY); Check("missed payments cost the name, and credit", p.Loans()[0].missed == 2 && p.reputation == 3 && p.Credit() == 0 && p.Fleet().size() == 2 && p.News().size() == 2);
        Company r; Check("loans and areas read back", r.Load(p.Save(), &y) && r.Save() == p.Save());
        p.Pass("home", DAY); Check("after three the bank takes what covers it", p.Fleet().size() == 1 && p.Find("a") && p.Money() > 0 && p.Money() < 30000000);
        Company n; n.Found("Bare", "home", 0); n.Lend(1000000, .01, 10); n.Spend("x", 1000000, "x"); for (int d = 0; d < 6; d++) n.Pass("home", DAY); Check("nothing to take is no crash", n.Money() == 0 && n.Loans().size() == 1);
        Company o; o.Found("Over", "home", 0); o.Till(-1000000, "fee", "home"); o.Pass("home", DAY); Check("an overdraft costs", o.Money() == -1010000);
    }
    {   // the headquarters
        std::string y; Company c; c.Here({}, { "x" }); c.Found("HQ", "home", 500000000); for (int i = 0; i < 40; i++) c.Buy(c.NewId("truck"), "truck", "Truck", 100, true);
        Check("as many machines as one can pay for", c.Fleet().size() == 40);
        Area g; g.kind = "yard"; g.w = 10; g.l = 20; const Cents had = c.Money(); Check("a yard is marked", c.AddArea(g, &y) && c.GoodsPart() == .9 && c.Money() == had - 600000); Check("not over another", !c.AddArea(g, &y));
        Area q = g; q.kind = "office"; q.x = 14; q.w = 6; q.l = 10; q.yaw = 0; Check("beside it is fine", c.AddArea(q, &y) && c.Jobs() == 4); q.yaw = .8; q.x = 9; q.z = 8; Check("turned into it is not", !c.AddArea(q, &y)); q.w = 2; q.x = 200; Check("nor too small", !c.AddArea(q, &y));
        Company r; Check("it reads back", r.Load(c.Save(), &y) && r.Save() == c.Save() && r.Jobs() == 4);
        std::string old = c.Save(); const size_t at = old.find("\"yard\""); old.replace(at, 6, "\"garage\""); Company o; const size_t whole = old.find("# whole"); if (whole != std::string::npos) old.resize(whole);
        Check("a garage of before is no trouble", o.Load(old, &y) && o.Areas().size() == 1 && o.Fleet().size() == 40); Area x = g; x.kind = "garage"; x.x = 300; Check("nobody marks one now", !c.AddArea(x, &y));
        c.MoveHome("valley"); Check("moving gives it up for half", c.Areas().empty() && c.home == "valley" && c.Money() == had - 600000 - 1500000 + 1050000);
        for (int i = 0; i < 3; i++) { Contract k; k.id = "k" + std::to_string(i); k.map = "m" + std::to_string(i); k.goals.push_back({ "x", "", 1 }); c.Offer(k); } Check("two contracts at once", c.Accept("k0", &y) && c.Accept("k1", &y) && !c.Accept("k2", &y));
    }
    {
        std::string y; Company c; Bank big; big.id = "big"; big.name = "Big"; big.savings = .001; big.lends = 0; big.trust = 0; big.against = 0; big.saved = 3; big.member = true; big.opens = 100000; big.patience = 1;
        Bank quick; quick.id = "quick"; quick.name = "Quick"; quick.rate = .03; quick.least = .03; quick.blind = true; quick.against = 0; quick.trust = 0; quick.lends = 5000; quick.longest = 10; c.SetBanks({ big, quick });
        c.Found("Savers", "home", 10000000); Check("banks outlive a founding", c.Banks().size() == 2);
        Check("no account, no loan", c.Credit(big) == 0 && !c.OpenAccount("big", 50, &y) && !c.OpenAccount("none", 0, &y));
        Check("an account opens", c.OpenAccount("big", 5000000, &y) && c.Money() == 5000000 && c.Saved() == 5000000 && !c.OpenAccount("big", 100000, &y));
        Check("money put in yesterday counts little", c.Credit(big) == 0); c.Pass("home", DAY);
        Check("interest, and a day's trust", c.Saved() == 5005000 && c.Credit(big) > 1500000 && c.Credit(big) < 1502000); for (int i = 0; i < 40; i++) c.Pass("home", DAY);
        Check("in time it lends on savings", c.Credit(big) > 14000000 && c.Credit(big) < 16000000);
        Check("only what is there comes out", !c.Withdraw("big", 9900000) && c.Withdraw("big", 200000) && c.Money() == 5200000);
        Check("a loan at a bank", !c.Borrow(400000, 30, &y, quick) && c.Borrow(400000, 10, &y, quick) && c.Loans()[0].bank == "quick" && std::fabs(c.Loans()[0].rate - .03) < 1e-9 && c.Credit(quick) == 100000);
        Check("a member's loan", c.Borrow(1000000, 10, &y, big) && !c.CloseAccount("big")); const Cents had = c.AccountAt("big")->balance; c.Spend("all", c.Money(), "x"); c.Repay("x", 1); c.Pass("home", DAY);
        Check("the bank helps itself from the account", c.AccountAt("big")->balance < had && std::none_of(c.Loans().begin(), c.Loans().end(), [](const Loan& l) { return l.bank == "big" && l.missed; }));
        Check("the other one calls it late", std::any_of(c.Loans().begin(), c.Loans().end(), [](const Loan& l) { return l.bank == "quick" && l.missed == 1; }) && c.Credit(big) == 0);
        Company r; r.SetBanks({ big, quick }); Check("accounts read back", r.Load(c.Save(), &y) && r.Save() == c.Save() && r.Saved() == c.Saved() && r.Banks().size() == 2);
    }
    {
        std::string y; Company c; c.Here({}, { "curb" }); c.Found("Bidder", "home", 100000); Contract k; k.id = "bid:1"; k.name = "Curbs"; k.map = "home"; k.budget = 1000000; k.closes = 5; k.weight = .5; k.rivals = { { "Cheap", 800000, 0 }, { "Known", 900000, 30 } }; k.goals = { { "curb", "", 3, 0, false, true } };
        Check("out for bids", c.Tender(k) && !c.Tender(k) && !c.Accept("bid:1", &y) && !c.Bid("bid:1", 1000, &y) && !c.Bid("bid:1", 9000000, &y));
        Check("a name is worth money", Company::Score(900000, 1000000, 30, .5) < Company::Score(800000, 1000000, 0, .5) && Company::Score(900000, 1000000, 30, 0) > Company::Score(800000, 1000000, 0, 0));
        Check("a bid", c.Bid("bid:1", 850000, &y)); c.Pass("home", .1); Check("they think about it", c.Contracts()[0].stage == Stage::tender); c.Pass("home", .2);
        Check("a dear one loses", c.Contracts()[0].stage == Stage::lost && c.Contracts()[0].winner == "Known" && c.News().size() == 1);
        k.id = "bid:2"; c.Tender(k); c.Bid("bid:2", 700000, &y); c.Pass("home", .3); const Contract& w = c.Contracts()[1]; Check("a good one wins", w.stage == Stage::offered && w.pays + w.advance == 700000);
        Check("then it is a contract", c.Accept("bid:2", &y) && c.Money() == 240000); c.Measure("home", "curb", 5); Check("what stood before does not count", c.Contracts()[1].goals[0].have == 0); c.Measure("home", "curb", 8);
        Check("new work does", c.Finish("bid:2", &y) && c.Money() == 800000); k.id = "bid:3"; c.Tender(k); Company r; Check("bids read back", r.Load(c.Save(), &y) && r.Save() == c.Save() && r.Contracts()[2].rivals.size() == 2);
        c.Pass("home", 6); Check("nobody asked: it is gone", c.Contracts().size() == 2);
    }
    {   // packing for a job
        std::string y; Company c; c.Found("Pack", "home", 500000000); for (const char* id : { "a", "b", "d" }) c.Buy(id, "truck", "Truck", 100, true); c.Buy("k", "bucket", "Bucket", 100);
        c.Place("a", "home"); c.Place("b", "job"); c.Place("k", "home"); c.Load_("d", "mounted");
        Check("from a map that is shut", c.Pack("a", "job") && c.Find("a")->where == Where::road && c.Find("a")->to == "job" && c.Left("a", "home")); Check("from the depot with what is mounted on it", c.Pack("d", "job") && c.Find("d")->cargo == "mounted" && !c.Left("d", "home"));
        Check("what is there needs no packing", !c.Pack("b", "job") && !c.Pack("a", "job") && !c.Pack("nobody", "job") && !c.Pack("a", "")); Check("vehicles bound for it, buckets not counted", c.Pack("k", "job") && c.Bound("job") == 3 && c.Bound("home") == 0);
        Company r; c.clear.insert("job"); c.leave.insert("other"); Check("packed reads back", r.Load(c.Save(), &y) && r.Save() == c.Save() && r.Left("a", "home") && r.clear.count("job") && r.leave.count("other"));
        Check("it may turn round on the road", c.Pack("a", "home") && c.Find("a")->to == "home" && c.Left("a", "home"));      // home again: the one in that save is still the old one
        c.Pack("a", "job"); c.Arrive("a", nullptr); c.Depart("a", "home", "sand"); { Company q; q.Load(c.Save(), &y); q.Arrive("a", nullptr); Check("come home, it is the one there", !q.Left("a", "home")); } Check("and home with a load, the old one still to go", c.Left("a", "home") && c.Find("a")->cargo == "sand"); c.Forget("home"); Check("until that map is saved", !c.Left("a", "home") && !c.Left("k", "home"));
    }
    {   // notifications
        std::string y; Company c; c.Found("Told", "home", 100); Check("a message", c.Tell("One", "home") && c.Tell("Two", "job", "Staff") && c.Unread() == 2); Check("not twice in the same hour", !c.Tell("One", "home") && c.Told("One", "home") && !c.Told("One", "job"));
        Company r; Check("messages read back", r.Load(c.Save(), &y) && r.Save() == c.Save() && r.Messages().size() == 2 && r.Messages()[1].from == "Staff" && r.Unread() == 2);
        r.ReadAll(); Company q; Check("and that they were read", q.Load(r.Save(), &y) && q.Unread() == 0); c.Pass("home", 2); Check("later it is news again", c.Tell("One", "home") && c.Unread() == 3);
        for (int i = 0; i < 300; i++) c.Tell("n" + std::to_string(i), "home"); Check("the oldest go", c.Messages().size() == Company::KEPT && c.Messages().back().text == "n299"); c.ClearMessages(); Check("cleared", c.Messages().empty() && !c.Told("One", "home"));
    }
    { // rows that make no sense to this version
        std::string y; Company c; c.Found("Odd", "valley", 1000000); c.Buy("truck:1", "truck", "Truck", 100); std::string f = c.Save(); Cents money = c.Money();
        f.replace(f.find("format = 1"), 10, "format = 2\nmotto = \"dig\""); f += "\n[[area]]\nkind = \"helipad\"\nx = 1\nz = 2\n\n[[loan]]\nid = \"l:9\"\nowed = -5\n\n[[machine]]\nid = \"truck:2\"\nitem = \"truck\"\nwhere = \"orbit\"\n\n[[account]]\nbalance = 7\n\n[[contract]]\nid = \"c:1\"\nstage = \"haggling\"\n\n[[goal]]\ncontract = \"c:1\"\nmetric = \"m\"\n\n[[pet]]\nname = \"Rex\"\n";
        Company o; Check("an unknown area, loan, machine, account and contract cost only themselves", o.Load(f, &y) && o.Money() == money && o.Fleet().size() == 1 && o.Areas().empty() && o.Contracts().empty()); const std::string once = o.Save();
        bool all = true; for (const char* w : { "format = 2", "motto", "helipad", "l:9", "orbit", "balance = 7", "haggling", "metric = \"m\"", "Rex" }) all = all && once.find(w) != std::string::npos && once.find(w) == once.rfind(w); Check("they stay in the file, once each", all);
        for (int i = 0; i < 20; i++) { Company q; q.Load(o.Save(), &y); o = q; } Check("and it does not grow", o.Save() == once); Check("its machine is left alone, and its number not given again", o.Held("truck:2") && !o.Held("truck:1") && o.NewId("truck") == "truck:3");
        using L = std::vector<Seen>; L v; o.See("valley", &v, {}); L w{ { "truck:1", "truck", "Truck" } }; o.See("valley", &w, {}); v.clear(); o.See("valley", &v, {}, [](const std::string& i) { return i == "truck"; }); Check("one whose mod is missing today is still on its map", o.Find("truck:1")->where == Where::map);
        o.See("valley", &v, {}, [](const std::string&) { return false; }); Check("one that was sent back is at the depot", o.Find("truck:1")->where == Where::depot);
    }
    return Done();
}
