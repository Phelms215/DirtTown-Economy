# Adding to Economy

Most things need no code: put a data file in your own mod's folder and Economy finds it, wherever the mod is installed (the game's `mods`,
a zip in there, the player's `mods`, or the Workshop). Name each file after your mod, as `mymod.web.toml`: files with the same name lie over
each other in the game. What is wrong in a file is left out and named in `mods/modloader.log`.

| File | What it adds |
|---|---|
| `mymod.prices.toml` | prices, names and descriptions of your machines, goods and materials |
| `mymod.web.toml` | sites, banks, shop departments, contractors, clients for loads, work that goes out for bids, and what buildings add to the price of land |
| `contracts/mymod_*.toml` | a contract of its own, with things set up on its map if you like |

Economy is optional for your mod. Without it these files do nothing.

## Prices
```toml
[machines]            # owned or hired, one by one. Dollars
my_digger = 125000
[goods]               # paid for once and used up
my_cone = 24
[materials]           # never in a shop: your own mod charges for these, with Charge()
my_gravel = 30
[mix]                 # the same, and about half the price on the home map with a plant: concrete, asphalt
my_concrete = 160
[names]
my_digger = "Small digger"
[about]               # one or two plain sentences: what it is and what it is for
my_digger = "A digger of 3 t for narrow trenches."
[needs]               # what else it takes to use it. It is shown after "You also need:"
my_digger = "a trailer to move it"
[not_sold]            # in no shop, search or used lot. What stands on a map already stays
my_old_digger = true
[find]                # other words people type when they look for it
my_digger = "excavator, trackhoe"
```
The keys are the game's names for the items. A later file wins over an earlier one, and the player's own `economy/prices.toml` over all. A thing
without a price gets one by its weight, and the shop says so.

## Sites
```toml
[[site]]
address = "mydealer.dirt"       # no slash, no spaces. The same address as another mod's replaces that site
title = "My Dealer"
slogan = "Diggers and more"
kind = "shop"                   # shop, used, rental, bank, bids, loose, finance (lists all banks), land (whole maps, bought and sold), or page for words only
sells = ["earth", "my_things"]  # shop, rental: its departments. Leave it out for everything
bank = "my_bank"                # bank: whose site it is
text = "..."                    # bank, page
page = "#ffffff"                # colors: page, panel, ink, muted, accent, on_accent, head, on_head
font = "plain"                  # plain, heavy or typed
round = 4                       # how round its corners are, 0 to 16
bookmark = false                # true: in the bookmark bar from the start, once: a player who takes it out does not get it back. Every site is listed on Diggle, a bank on Credit Quarry
```
A shop with nothing in stock is not listed. Voltline Supply, for power lines, shows up once a mod brings something for its department `electrical`.

## Loose material
What a site of the kind `loose` sells by the m3, and tips at a flag the player puts down.
```toml
[[loose]]
id = "my_gravel"                # the game's own name of the material. A map that does not have it does not offer it
title = "My gravel"
about = "For roads."
look = "gravel"                 # the color of what comes down: sand, gravel, clay or dirt
price = 42                      # dollars for one m3
```
A price for the same name under `[materials]` in a `prices.toml` wins over this one. The price is raised where the game itself buys the material for more.

## Departments
A thing goes in the department that `[place]` names, then the first that lists its item, then the first with a word of its name, then the one with
`rest = true` for its sort. There are `electrical`, `pipes`, `earth`, `haul`, `special`, `trailers`, `tools`, `hand_tools`, `concrete`, `buildings`,
`signs` and `supplies`.
```toml
[[category]]
id = "my_things"
title = "My things"
sort = "vehicle"                # vehicle, trailer, attachment or piece. Leave it out for any
words = ["digger"]
items = ["my_digger"]
[place]
my_digger = "earth"
```

## Banks
Percentages are for a day of 8 hours of work. Amounts are dollars.
```toml
[[bank]]
id = "my_bank"
name = "My Bank"
savings = 0.05                  # interest on accounts
opens = 500                     # the least to open an account with
needs_reputation = 0
members_only = false            # lends to account holders only
asks_nothing = false            # does not look at debts elsewhere
rate = 1.0                      # on loans. Less by `better` for each point of reputation, down to `least`
least = 0.4
better = 0.02
lends = 20000                   # to anyone. `trust` more for each point of reputation, at most `most`
trust = 5000
most = 900000
against = 1.0                   # and this many times what the company's machines are worth second hand
saved = 3                       # and this many times the average balance kept in the account
late = 2                        # added to a missed payment
patience = 3                    # missed payments before it takes a machine
longest = 90                    # days
```

## Work for bids, and contractors
Economy keeps five jobs out for bids, picks their size, and lets contractors bid. Goals count what is built **after** the contract is signed.
A job is only put out when every mod in `mods` is installed and somebody counts each of its goals (see Counting).
```toml
[[contractor]]
name = "My Rival"
reputation = 5
low = 0.7                       # the part of a budget it asks for
high = 0.95

[[job]]
id = "my_job"
name = "Pads for sheds"
client = "Somebody"
text = "What they want, in a sentence or two."
mods = ["Concrete & Asphalt"]   # mods it cannot be done without, by the name in their mod.toml or by their folder
base = 900                      # dollars, plus `each` for each unit of the goals
hours = 10
reputation = 1
needs_reputation = 0
name_counts = 0.4               # 0: only the price decides. 1: reputation counts most
maps = ["valley"]               # leave it out for any
building = "my_house"           # only where a machine or building with this in its name stands

[[job_goal]]
job = "my_job"
metric = "pad_m2"
text = "Concrete pads, m2"      # the player reads this
from = 9
to = 36
step = 9
each = 260
material = 55                   # what one costs to build, for the hint on the site
```

## Clients for loads
Economy itself makes up offers as "400 t of iron ore, $228 a t", for materials that lie on a map the company has been to. Who asks for what is a list. The sizes, prices and hours are its own.
```toml
[[buyer]]
name = "Ridgeway Steel"
text = "The furnace runs day and night."      # a sentence or two
wants = ["rusty_ore", "rusty_ore_2"]          # the game's own names of materials
```
For a contract with your own numbers, or for goods that are no material, use `Want` in code.

## What stands on a piece of land
The company can own maps and sell them. What was built there counts at 90 percent of its material. For what your mod counts (see Counting), one line says what one of it is worth:
```toml
[[built]]
metric = "my_sheds"
each = 4200                     # dollars
```
Without it the `material` of a `[[job_goal]]` with that metric is taken. Economy's own file has `poles`, `line_m` and `transformers`. For anything else tell the sum with `Worth` in code.

## Counting
A goal's `metric` is a word that some mod counts. The mod says so once with `Counts("pad_m2")`, and then `Measure("pad_m2", 18)` whenever it changes,
and after a map opens. Economy counts nothing itself. Its own contracts use `pad_m2` (Concrete & Asphalt), `poles`, `line_m`,
`broken`, `transformers` and `powered` (Lines & Power).
`broken` counts the poles and lines from the contract's own `[[piece]]` list that are not standing or hanging; a new pole within 5 m counts for the old one.
Whatever else is down on the map does not count. The others count the whole map: give their goals `new = true`.
While it cannot be counted yet, because a site is still being set up for instance, say `Measure("poles", -1)`: no goal is met then, and `new` starts to count after it.

## Contracts
One file each in `contracts/`. The game's own maps go by their file name, `valley`; those of the Workshop as `<number>/<name>`.
```toml
[contract]
id = "my_contract"              # never used again for another one
name = "Pads for the pumps"
client = "Valley Water Board"
map = "valley"
text = "What to do, and what it takes."
mods = ["Concrete & Asphalt"]   # without them it cannot be signed, and the player is told which one is missing
advance = 500                   # paid when it is signed
pays = 2500                     # paid when it is done
late_per_hour = 50
hours = 8                       # 0: no limit
reputation = 1
needs_reputation = 0

[[goal]]
metric = "pad_m2"
text = "Concrete pads, m2"
at_least = 18                   # or at_most
new = false                     # true: only what is built after it is signed

[[machine]]                     # belongs to the site: everybody may use it, and it stays there
item = "excavator"
at = [120, 80]                  # x, z
turned = 90                     # degrees

[[piece]]                       # something a code mod sets up, once for each save. That mod answers for the type with Lays()
id = 1
type = "power.pole"
at = [392, 168]                 # x, z on the ground, or x, height, z
turned = 175
state = "damaged"               # or leave it out
ends = [1, 2]                   # what it joins, by id
size = "large"                  # anything else goes to that mod as it is
```

## Code
`sdk/economy.h` is all there is to include. Your `mod.toml` needs no line about Economy.
```c
const EconomyApi* eco = EconomyBind();      // from your first tick. Null: Economy is not there. Carry on without it
```
`sdk/example` is a small mod that does most of what follows.

| | |
|---|---|
| `Founded`, `Map`, `AtHome`, `Money` | what is being played |
| `Pay(id, dollars, why)` | moves money once for each id, for good |
| `Charge(item, amount, why)` | pays for some of a material at today's price, each time you call it |
| `Item(&item)` | tells a price, a title, a description and what else it needs, in place of a data file |
| `Price`, `Title` | of any mod's item. `Price` is below 0 when nobody named one |
| `Counts`, `Measure` | see Counting |
| `Lays(type, lay)` | sets up the `[[piece]]`s of contracts whose type starts so. All pieces of one contract come in one call |
| `Tag`, `Note`, `SetNote` | a machine's number, and your own texts on it. They stay with it through saves and to other maps |
| `Paid(machine)` | for a machine your mod made out of something already paid for. Without it the company is charged |
| `Hauls(mod, take, put)` | what is yours on a truck goes with it to another map, and to the depot and back |
| `Site(&site)`, `Go`, `IsOpen` | a page of your own in the browser |
| `Carries`, `Deliver`, `Tipped`, `GiveBack` | since version 2: your mod brings what the company ordered, by truck |
| `Company` | since version 2: a short name of the company being played, to keep your own files apart |
| `Notify` | since version 3: shows a message and keeps it on the company's Notifications page |
| `Good(&good)` | since version 4: something of yours is sold at the edge of the map, see Goods and demand |
| `Demand`, `SetDemand`, `SalePrice` | since version 4: how much a good is wanted, and what one of it brings there now |
| `Want(&want)` | since version 4: a client's offer for many loads of one good |
| `OnDelivery(mod, heard)` | since version 4: you hear of each sale and delivery |
| `Worth(site, mod, dollars, includes)` | since version 5: what all that is yours on this map is worth, see Land |
| `CompanyName()` | since version 5: the company's name as the player wrote it |
| `page->Mail(id, from, subject, small, when, fresh)`, `page->Letter(from, address, to, subject, when)` | since version 5, while a page of yours is drawn: a line of an inbox, 1 when it is clicked, and the top of a mail that is open |
| `Contract(id, &out)`, `OnContract(mod, heard)` | since version 5: whether a contract is on offer, signed, done or given up, its map and its percent |

Loose pieces with 24 corners, which is how Hand Tools makes them, and what lies in beds and buckets travel by themselves. Use `Hauls` for what your
mod keeps about a thing. Wheelbarrows travel with their load.

**Deliveries.** `Carries` offers you each new order on the open map: goods, loose loads, and machines from a shop or the depot. Return 1 and it is yours
to bring: `Deliver` puts goods or the machine down, `Tipped` says how much of a loose load came out of your bed, and `GiveBack` lets the rest come by itself.
Look at `eco->version` first: it is 1 in Economy 0.2 and older, which has none of this.

**Goods and demand.** What stands on a truck at the edge of the map can be sold there. Materials of the map need nothing: each is known by its name in the game, and weighed in t. Tell
`Good` about the rest, from your first tick:
```c
EconomyGood wheat = {0};  wheat.id = "wheat";  wheat.price = -1;                       // a material you added to the map: what lies loose in a bed
EconomyGood bale = {0};   bale.id = "mymod:hay";  bale.name = "hay";  bale.one = "bale";  bale.many = "bales";  bale.price = 40;
bale.half[0] = .45f;  bale.half[1] = .35f;  bale.half[2] = .35f;                       // pieces with 24 corners of just this size, lying on the truck or its trailer
EconomyGood milk = {0};   milk.id = "mymod:milk";  milk.name = "milk";  milk.one = "can";  milk.price = 30;
milk.has = Cans;  milk.take = TakeCans;                                                // only your mod knows how many there are
```
The price of one is `price` times `Demand`, less ten percent. Demand drifts between 0.8 and 1.25 by itself, each good in its own time. `SetDemand("mymod:hay", 1.6)` holds it until you set it again, for a
dry summer for instance; 0 lets it drift again. Either way it drops when the player sells a lot, and comes back by half every ten hours of work.
`Want` offers a contract: it stands on BidBoard under To sign, the card at the edge asks for it before anything is sold freely, and each load is paid at the contract's own price.
Its `id` is good once, for good. Call it while `Founded()` is 1; it returns 0 when the offer is known already or the good is not. `OnDelivery` is called after the load is gone and paid.
These goods and contracts are kept in the company's file under your ids, also while your mod is out.

**How a contract stands.** Ask by its id, and hear when it changes:
```c
static void Heard(uintptr_t site, const EconomyContract* now, int before) {
    if (!strcmp(now->id, "my_contract") && now->state == ECONOMY_SIGNED && before == ECONOMY_OFFERED) Begin(now->map);
}
if (eco->version >= 5) { eco->OnContract("mymod", Heard);  EconomyContract c;  if (eco->Contract("my_contract", &c) == ECONOMY_SIGNED) Show(c.percent); }
```
The states are `ECONOMY_NO_CONTRACT`, `ECONOMY_OFFERED`, `ECONOMY_TENDER` (out for bids), `ECONOMY_SIGNED`, `ECONOMY_DONE`, `ECONOMY_GIVEN_UP` and `ECONOMY_LOST` (somebody else won the
bids). A contract never fails by itself. `Heard` is called for every contract, when its state or its whole percent changes while a map is open. Ask once after a map opens: what was signed on the
start screen is not told.

**Land.** Tell Economy what stands on the open map, and the company gets more for it when it sells the land:
```c
if (eco->version >= 5) eco->Worth(site, "My Mod", 18500, "my_sheds my_fence_m");      // dollars: for a start, what the materials of all of it cost today
```
Say it again whenever it changes, and after a map opens. It returns 0 while Economy is not ready for that map, about its first second: say it again then. Give 0 when nothing of yours stands there, and a
number below 0 while you cannot tell. The last argument names those of your metrics that this sum has in it already, so that they do not count twice; null for none. Call it on every map: Economy
knows which are the company's. The sum is kept with the land, so the map need not be open when it is sold. Only the last thing you said counts.

**Contracts on screen.** While the company has a contract on the open map, its goals stand at the top right, and the map's own jobs are neither
checked nor paid. Keep your `Measure` up to date, and write goals short: they are read there.

**Money.** While a company is played, the game's balance is the company's. What the game itself charges or pays ends up in the books by itself. Do not
charge for the same thing again.

**Loading an older save** brings back the map and not the company. `Pay` with an id that names the thing (`"mymod:storm:1"`) is what keeps a payment
from happening twice.
