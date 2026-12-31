# Adding to Economy

Most things need no code: put a data file in your own mod's folder and Economy finds it, wherever the mod is installed (the game's `mods`,
a zip in there, the player's `mods`, or the Workshop). Name each file after your mod, as `mymod.web.toml`: files with the same name lie over
each other in the game. What is wrong in a file is left out and named in `mods/modloader.log`.

| File | What it adds |
|---|---|
| `mymod.prices.toml` | prices, names and descriptions of your machines, goods and materials |
| `mymod.web.toml` | sites, banks, shop departments, contractors, and work that goes out for bids |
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
kind = "shop"                   # shop, used, rental, bank, bids, loose, finance (lists all banks), or page for words only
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

Loose pieces with 24 corners, which is how Hand Tools makes them, and what lies in beds and buckets travel by themselves. Use `Hauls` for what your
mod keeps about a thing. Wheelbarrows travel with their load.

**Deliveries.** `Carries` offers you each new order on the open map: goods, loose loads, and machines from a shop or the depot. Return 1 and it is yours
to bring: `Deliver` puts goods or the machine down, `Tipped` says how much of a loose load came out of your bed, and `GiveBack` lets the rest come by itself.
Look at `eco->version` first: it is 1 in Economy 0.2 and older, which has none of this.

**Contracts on screen.** While the company has a contract on the open map, its goals stand at the top right, and the map's own jobs are neither
checked nor paid. Keep your `Measure` up to date, and write goals short: they are read there.

**Money.** While a company is played, the game's balance is the company's. What the game itself charges or pays ends up in the books by itself. Do not
charge for the same thing again.

**Loading an older save** brings back the map and not the company. `Pay` with an id that names the thing (`"mymod:storm:1"`) is what keeps a payment
from happening twice.
