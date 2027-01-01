// The company: money, machines, contracts. It is the only thing that may change any of them, and it never lives in a map's
// save. A map's save can be loaded again from before a payment; the company cannot, so each payment, purchase and move has
// an id and counts once however often the game asks for it.
#pragma once
#include "data.h"
#include "land.h"
#include "trade.h"
#include <cstdint>
#include <functional>
#include <map>
#include <set>

namespace economy {
using Cents = int64_t;
struct Entry { std::string id, why, map; Cents amount; double hour; };

enum class Hold { owned, rented };
enum class Where { depot, map, road };                             // depot: at the home map's yard, not set down anywhere
struct Asset {
    std::string id, item, name;
    Hold hold = Hold::owned;
    Where where = Where::depot;
    std::string map, to;                                           // where it is; on the road: where from and where to
    Cents value = 0, rate = 0;                                     // what it cost; per hour: its hire, or the repairs of a used one
    double hours = 0;                                              // rented hours not billed yet
    bool parks = false;                                            // a vehicle or trailer: it counts towards the most the game has on one map
    std::string cargo;                                             // what it carries on the road, as text only its mod reads
    std::set<std::string> old;                                     // maps it was called away from while they were shut: their saves still have it standing there
    bool operator==(const Asset&) const = default;
};

struct Seen { std::string id, item, name; bool free = false, parks = false; Cents paid = -1; };    // a machine on the open map; id: which of ours, "" for a new one. paid: what the game's own shop has taken for it already

// The bank. A day is eight hours of work; each day a loan grows by its interest and a payment is taken.
struct Loan { std::string id; Cents first = 0, owed = 0, payment = 0; double rate = 0; int missed = 0; std::string bank; };
// A bank's own rules, from a mod's web.toml. What is written here is the plain bank a loan of no known bank falls back to.
struct Bank {
    std::string id, name = "The bank";
    double savings = 0;                                            // interest a day on what is in an account
    double rate = .012, least = .004, better = .0003;              // on loans a day; less by `better` for each point of reputation, down to `least`
    double lends = 50000, trust = 10000, most = 5000000;           // dollars: to anyone, more for each point of reputation, at most
    double against = 1, saved = 0;                                 // times the machines' second-hand worth; times the average balance kept there
    double needs = 0, late = .02;                                  // reputation to be a customer; added to a missed payment
    int patience = 3, longest = 120;                               // missed payments before it takes a machine; days
    Cents opens = 0;                                               // the least to open an account with
    bool member = false, blind = false;                            // lends to account holders only; does not ask what is owed or late elsewhere
};
struct Account { std::string bank; Cents balance = 0; double average = 0; int days = 0; };    // average: over about ten days, so money put in the day before counts little
// The headquarters: places marked on the home map. The company keeps them, so they count on every map.
struct Area { std::string kind; double x = 0, z = 0, w = 0, l = 0, yaw = 0; Cents paid = 0; double M2() const { return w * l; } };
constexpr double DAY = 8;

struct Goal { std::string metric, text; double need = 0, have = 0; bool most = false, fresh = false; double base = -1; bool Met() const { return most ? have >= 0 && have <= need : have >= need; } };      // have below 0: nobody has looked yet, and what is not known is not done
enum class Stage { offered, active, done, failed, tender, lost };      // tender: open for bids. lost: someone else got it
struct Rival { std::string name; Cents price = 0; double reputation = 0; };
struct Contract {
    std::string id, name, client, map, text;
    Cents advance = 0, pays = 0, late = 0;                         // late: taken off for each hour over
    double hours = 0;                                              // 0: no deadline
    double reputation = 0, needs = 0;
    std::vector<Goal> goals;
    std::vector<std::string> mods;                                 // those it cannot be done without, by the names their players know
    Stage stage = Stage::offered;
    // out for bids: what the client has, by when they want prices, ours, when they decide, how much a good name weighs (0 to 1), and who else is after it
    Cents budget = 0, bid = 0; double closes = 0, answer = 0, weight = 0; std::vector<Rival> rivals; std::string winner;
    double worked = 0;                                             // hours spent on it. They pass only while its map is open
    std::string wants; Cents each = 0, got = 0, cut = 0;           // a client for loads from any map: the good, what one t or thing of it pays, what was paid so far, and what being late has cost of that. Its hours pass wherever one works
    bool Supply() const { return !wants.empty(); }
    Cents Off() const;                                             // what being late has cost
    bool Ready() const { for (const Goal& g : goals) if (!g.Met()) return false; return !goals.empty(); }
};

// What the game itself has paid to one play-through of a map. The company cannot be loaded again, the map can: so a job done a second
// time in an older save, and material sold a second time, bring nothing.
struct Paid { std::string world; std::set<std::string> jobs; Cents sold = 0; std::map<std::string, double> shipped{}; };      // shipped: of each good, by the edge of the map
struct Lot { std::string good, contract; double amount = 0, fresh = 0; Cents each = 0, sum = 0; };      // part of a load. contract: whose, "" for whoever buys. fresh: how much of it was not paid before
struct Task { int kind = 0; std::string name; Cents pays = 0; };   // one of the game's own jobs
std::vector<std::string> TaskKeys(const std::vector<Task>& all);   // a name for each that stays the same when jobs are added before it
std::string Plain(const std::string& name);                        // of a mod, to compare: "Concrete & Asphalt", "concrete_and_asphalt"

class Company {
public:
    std::string name, home;
    double reputation = 0, hour = 0;                               // hour: worked in all
    std::set<std::string> maps;                                    // where it has been
    std::set<std::string> saves;                                   // the game's saves that are this company's, by file name

    bool Founded() const { return !name.empty(); }
    void Found(const std::string& name, const std::string& home, Cents start);

    Cents Money() const { return money; }
    bool Did(const std::string& id) const { return ids.count(id) != 0; }
    void Once(const std::string& id) { ids.insert(id); }          // from now on Did()
    std::set<std::string>& Done() { return ids; }                  // all such names, for what makes up its own
    void Take(const std::string& id, Cents amount, const std::string& why, const std::string& map = "");    // money in
    bool Spend(const std::string& id, Cents amount, const std::string& why, const std::string& map = "");   // false: not enough. True again for an id already paid
    const std::vector<Entry>& Ledger() const { return ledger; }    // the newest last

    const std::vector<Asset>& Fleet() const { return fleet; }
    const Asset* Find(const std::string& id) const;
    bool Held(const std::string& id) const;                        // a machine whose row in the file this version cannot read: it is left alone
    bool Buy(const std::string& id, const std::string& item, const std::string& name, Cents price, bool parks = false, Cents upkeep = 0);          // it stands in the depot then. upkeep: of a used one, per hour on a map
    bool Rent(const std::string& id, const std::string& item, const std::string& name, Cents per_hour, Cents deposit = 0, bool parks = false);
    std::string NewId(const std::string& item) const;              // never used before
    bool Return(const std::string& id);                            // a rented one, billed to the minute
    bool Sell(const std::string& id, double part = 0.6);
    bool Place(const std::string& id, const std::string& map);     // from the depot onto a map
    bool Depart(const std::string& id, const std::string& to, const std::string& cargo);
    bool Arrive(const std::string& id, std::string* cargo);        // cargo is handed over once
    bool ToDepot(const std::string& id);
    bool Stay(const std::string& id);                              // it could not leave after all
    // Packing for a map: from the depot, from the road, or from a map that is not open. What it carries there stays behind, for nobody can read it now
    bool Pack(const std::string& id, const std::string& to);
    bool Left(const std::string& id, const std::string& map) const;      // the one that stands in that map's save is the old one: ours was called away
    void Renew(const std::string& id, const std::string& map);     // it came back to where its old one stood: from now on the one there is it
    void Forget(const std::string& map);                           // that map was saved without them
    int Bound(const std::string& map) const;                       // vehicles and trailers of ours that are there or on their way
    std::set<std::string> clear;                                   // maps whose own machines are to go when they open
    std::set<std::string> leave;                                   // maps where the player chose to leave them
    void Load_(const std::string& id, const std::string& cargo);   // what it carries on the road, or has mounted on it at the depot
    bool Goods(const std::string& name, Cents price, const std::string& map);     // things that are used up: paid for, not kept in the books as machines
    // What stands on the open map right now. A new one is taken from the depot if one of its sort waits there, or bought, and
    // gets its id; without the money the id stays empty. One of ours that is not there any more is at the depot.
    // ---- the game's own jobs and sales. world: the play-through, which its saves share
    bool PayTask(const std::string& world, const std::string& task, Cents amount, const std::string& map);        // false: it was paid before
    Cents PaySold(const std::string& world, Cents* sold, Cents amount, const std::string& map);     // sold: in this save up to now, goes up by amount. What of it was not paid before
    void Settled(const std::string& world, const std::vector<std::string>& tasks, Cents sold);      // a save is opened: what it shows as done has been paid
    void Till(Cents amount, const std::string& why, const std::string& map);     // money the game itself moved: it has happened, so it may lead into debt
    // ---- loads that leave by the edge of the map. shipped, sold: in this save up to now
    Market market;
    Estate estate;                                                 // the land it owns, wants to sell or has sold: see land.h
    std::vector<Lot> Ask(const std::string& world, const std::map<std::string, double>& shipped, Cents sold, const std::vector<Portion>& load, bool deliver) const;      // what it would bring. deliver: first to the clients who wait for it
    std::vector<Lot> Ship(const std::string& world, std::map<std::string, double>* shipped, Cents* sold, const std::vector<Portion>& load, bool deliver, const std::string& map);      // it is gone: the same, and paid
    bool Want(Contract c);                                         // a client for loads comes up, to be signed as it is
    // missing: what the game cannot make today, as its mod is not there. Such a machine was not sent back
    void See(const std::string& map, std::vector<Seen>* machines, const std::map<std::string, Cents>& prices, const std::function<bool(const std::string& item)>& missing = nullptr);

    // ---- the bank
    const std::vector<Loan>& Loans() const { return loans; }
    Cents Owed() const;
    Cents Worth() const;                                           // of the machines it owns, second hand
    Cents Credit(const Bank& b = {}) const;                        // how much more the bank would lend
    double Rate(const Bank& b = {}) const;                         // a day, better with a better name
    void SetBanks(std::vector<Bank> all) { banks = std::move(all); }      // not kept in the file: the mods tell it each time
    const std::vector<Bank>& Banks() const { return banks; }
    const Bank& BankOf(const std::string& id) const;               // the plain one when no mod brings it any more
    const std::vector<Account>& Accounts() const { return accounts; }
    const Account* AccountAt(const std::string& bank) const;
    Cents Saved() const;                                           // in all accounts
    bool OpenAccount(const std::string& bank, Cents first, std::string* why);
    bool Deposit(const std::string& bank, Cents amount);
    bool Withdraw(const std::string& bank, Cents amount);
    bool CloseAccount(const std::string& bank);                    // all of it comes back
    static Cents Payment(Cents amount, double rate, int days);     // a day
    bool Borrow(Cents amount, int days, std::string* why, const Bank& b = {});
    void Lend(Cents amount, double rate, int days, const std::string& bank = "");                // without asking: the one it may start with
    bool Repay(const std::string& id, Cents amount);               // more than is owed is not taken
    std::vector<std::string> News();                               // what the player should hear about, once

    // ---- notifications: every message is kept, the newest last, until the player clears them
    static constexpr size_t KEPT = 200;
    struct Message { std::string text, map, from; double hour = 0; bool read = false; };      // from: the mod that sent it, "" for Economy
    bool Tell(const std::string& text, const std::string& map, const std::string& from = "");      // false: it said the same less than an hour of work ago
    bool Told(const std::string& text, const std::string& map) const;
    const std::vector<Message>& Messages() const { return messages; }
    int Unread() const;
    void ReadAll();
    void ClearMessages();

    // ---- the headquarters
    static constexpr int BASE_JOBS = 2;
    const std::vector<Area>& Areas() const { return areas; }
    double M2(const std::string& kind) const;
    int Jobs() const;                                              // contracts at once: the office
    int Working() const;
    double GoodsPart() const;                                      // of the full price: the yard
    double MixPart() const;                                        // of the full price at home: the plant
    static Cents AreaPrice(const std::string& kind, double m2);    // -1: no such kind
    bool AddArea(const Area& a, std::string* why);
    bool RemoveArea(size_t i);                                     // half of what it cost comes back
    void MoveHome(const std::string& map);                         // its areas are given up, as by RemoveArea
    bool Charge(const std::string& why, Cents amount, const std::string& map);     // false: not enough

    // Work is only offered, asked for and signed when the mods for it are here, and one of them counts each goal
    void Here(std::vector<std::string> mods, std::set<std::string> counted, bool all = true);      // names as they are; metrics. all: every mod has had its chance to say what it counts
    std::string Lacks(const Contract& c) const;                    // the first thing that is missing, to go after "It needs": "the mod Power". "" for nothing
    const std::vector<Contract>& Contracts() const { return contracts; }
    const Contract* Active(const std::string& map) const;
    bool Offer(const Contract& c);                                 // false when it is known already
    bool Accept(const std::string& id, std::string* why);
    bool Tender(const Contract& c);                                // goes out for bids
    bool Bid(const std::string& id, Cents price, std::string* why);     // may be changed until they decide
    static double Score(Cents price, Cents budget, double reputation, double weight);      // the lowest wins
    uint64_t Tenders() const { return tenders; }                   // how many there ever were
    uint64_t NextTender() { return ++tenders; }
    void Measure(const std::string& map, const std::string& metric, double have);
    bool Finish(const std::string& id, std::string* why);          // pays, once
    bool GiveUp(const std::string& id);
    void Pass(const std::string& map, double hours);               // time on this map: contracts there and what is rented

    std::string Save() const;
    bool Load(const std::string& text, std::string* why);

private:
    Asset* Get(const std::string& id);
    Contract* Job(const std::string& id);
    void Book(const std::string& id, Cents amount, const std::string& why, const std::string& map);
    void Bill(Asset& a, double hours);
    void Day();
    void Seize(Loan& l);
    void Decide();
    Paid& In(const std::string& world);
    Data odd; double format = 1;                                   // rows that make no sense to this version: each costs only itself
    Data strange;                                                  // what was in the file and is not ours: another version or mod may want it
    std::vector<Paid> paid; std::vector<std::string> mods; std::set<std::string> counted; bool heard = false;
    std::vector<Bank> banks; std::vector<Account> accounts; uint64_t tenders = 0;
    std::vector<Loan> loans; std::vector<Area> areas; std::vector<std::string> news; std::vector<Message> messages;
    Cents money = 0;
    std::vector<Entry> ledger; std::set<std::string> ids;
    std::vector<Asset> fleet; std::vector<Contract> contracts;
    uint64_t bills = 0;
};
bool ReadContract(const Data& d, Contract* out, std::string* why); // the file of one
std::string Dollars(Cents c);                                      // "$1 250"
}
