# Economy for Dirt Town

A company of your own. It has money, machines, a reputation and a home map, and takes them along from map to map. Buy machines new or used or hire
them by the hour, borrow from three banks, bid for work, send a loaded truck to the next site, and buy and sell land. Other mods can add goods, shops and work: see
[the SDK](docs/sdk.md).

## Install
1. Install the Dirt Town Mod Loader 4.0 or newer, by veilednet.
2. Put `Economy-0.7.0.zip` in the game's `mods` folder as it is, or unpack it there. It needs no other mod.
3. Start the game. The start screen shows your companies. **Play without a company** brings back the game's own list of maps.

For single player: in multiplayer it does nothing. It does not run together with the old Infrastructure Core: take that one out first.

Made for Dirt Town 0.2.0 (`8bc760ee0dcf`) and its staging5 version (`d92831bb5c11`). On another version Economy stays off until it is updated. Your company's files are left as they are.

## Keys
| | |
|---|---|
| `F2` | opens and closes your company's window. While the card at the edge of the map is up: shows where you can go |
| `F3` | shows and hides the key list at the right edge of the screen |
| `U` | puts down the delivery flag for loose material. While you mark an area of your headquarters: sets a corner where you stand. While the card at the edge of the map is up: sells the load, or delivers it |

They are in `mod_configs\economy.ini` in the game's folder. The window has a **Help** page under your office.

## How it works
**Money.** The balance you see in the game is the company's. The map's own jobs, material you sell, recovery and deliveries go through it. The company
does not go back when you load an older save, so a job or a sale that was paid once is not paid again. What you had of your own before stays in the
game's file and comes back when you play without a company.

**The cart.** Say how many you want, press "Add to cart" in any shop, and order all of it at once from the cart next to the bell. With Staff it comes on one truck.

**Machines.** What you order is set down near you, or waits at the depot. You can own as many as you can pay for; the game has room for 20 on one map. You can hire
any of them by the hour. **Fleet** sends a machine to another map, with what is in its bed and what lies on it.

**The sites.** Everything is bought, borrowed and bid for on websites in the company's window. **Diggle** lists all of them and searches what they sell.
**Credit Quarry** shows your money, your loans and every bank. Both are in the bookmark bar, and the star beside the address adds any other site.

**Loose material.** **Pit & Pile** sells gravel, sand, fill dirt, topsoil and clay by the m3, as far as the map you are on has them. Say how much, up to
200 m3 at once, and the window closes. A flag shows where you look: `U` puts it down and pays, and the material is tipped there, a heap that grows within
seconds. More takes longer. It never costs less than the game pays for it at a selling point.

**Work.** The map's own jobs pay the company. On **BidBoard** clients put jobs out for bids: you name a price, and so do other contractors. Economy
brings no such jobs itself. They come with mods that build something, such as Lines & Power and Concrete & Asphalt, and one contract in here waits for those
two. A job says which mod it needs, and cannot be taken without it.

**The edge of the map.** You cannot fall off: who drives or walks at the edge is stopped there, and the window opens with the other maps. Close it, and you are turned around
with what you pull, unless something lies loose on your truck. Set `stop at the edge of the map` to `no` for an open edge.

Before that there is a card. Drive slowly up, or walk up with empty hands, to the edge of the map, and a card asks whether you want to go on to another one. Press `F2` while it is up:
the window opens with your home map, the maps you have a contract on, and the others that are installed. Choose one, and the packing list has the machine you
drive ticked already, with what is hitched to it and what stands on it. Go, and you get out of it by yourself: the game saves first. If you leave the card alone it
goes after 15 seconds, and comes back once you have been 40 m away from the edge. Without a company you get the same maps, but no machines come along. To turn
it off, set `ask at the edge of the map` to `no` in `mod_configs\economy.ini`. Then it only comes up when there is a load to sell.

**Selling a load.** With material on your truck or its trailer, the same card says how many tons of what you have, the price and the sum. `U` sells it: the load is gone, the
company is paid, and you stay where you are. It also works where there is no other map to go to. Rocks in the bed count, as they do at the game's own selling points. The
price is the game's own, times the demand of the day, less ten percent. Demand drifts between 80 and 125 percent over some hours of work, drops when you sell a lot of one
thing, and comes back at about half of that every ten hours. **Pit & Pile** shows today's prices under **We buy**, and where each is going. Loading an older save does not
change them, and a load that was paid once is not paid again.

**Clients who want loads.** "Ridgeway Steel wants 400 t of iron ore, $228 a t." Such offers come up on BidBoard under **To sign**, at a fixed price above that of the day, and
only for what lies on a map you have been to. Once you have signed, the card at the edge first asks whether to deliver the load to them, and shows how much they have so far; `F2` lets
you sell it freely instead. Each load is paid when it leaves. What is more than they need is sold at the price of the day. Their hours count on every map. Each hour too
late takes one percent of the whole off the next loads, and giving up costs reputation.

**Land.** **Fence & Field** sells whole maps, each that is installed. The price goes by its size, by the ore that lies in it as far as you have been there, and by a market
that moves slowly and does not change when you load a save. Pay from the company's money, or borrow what is missing right there, if a bank lends it. Your home map is yours from
the start. What you buy is yours to build on and to dig, and what you build raises what you get for it: pads, curbs, roads, poles and wire, and whatever other mods tell. You do not
need to own a map to go there or to take a contract there.

To sell, put it up for sale under **Your land**. Offers come in every few hours of work, a little below or above what it is worth, and each stands for some hours. Take one, wait, or take it off
the market. Before you hand it over your machines have to leave, and a contract on it has to be done. The map your headquarters is on cannot be sold: move it to another one
first. Your saves of a map you sell are not touched, and if you buy it back all is as you left it.

**Headquarters.** Mark areas on your home map: a yard for cheaper building goods, an office for more contracts at once.

## With other mods
All are optional.
- **Hand Tools**: its shovel, wheelbarrow and chainsaw are in the shop. A wheelbarrow on a truck travels with its load.
- **Planner**: it shows Economy's prices, and the office shows what is still needed for your plan on this map.
- Machines and goods of any other mod are in the shops by themselves. If their mod names no price, it is guessed from the weight.

## Your files
In the `economy` folder of your Dirt Town profile (`%APPDATA%\Dirt Town\<number>`): `companies` has a folder for each company, with a file for each save
of a map. Put a `prices.toml` there to set prices of your own. Take the mod out and your saves still load, with your own money of before.

**Copies of your saves.** Economy keeps a copy of the game's own save each time the game writes it, in `economy\kept_saves`: the last ten of each, and one a day
for a month, 1 GB at most. `READ ME.txt` in there says how to put one back. Our
other mods then show what goes with that save. There is also a copy of your company for each of the last 30 days you played, in `days` in its folder.

## Building
Windows with WSL, the Visual Studio 2022 Build Tools, Python 3 with numpy, and g++ for the tests.
```
test/run.sh                                  # tries all that does not need the game
./build.sh                                   # build/economy is the mod
./build.sh zip                               # and the download
DIRT_TOWN="/mnt/c/.../Dirt Town" ./build.sh install
```
`test/screen/run.sh` draws the pages and the card at the edge to `build-test/screen`. `src/company` knows nothing of the game and is what the tests try. `src/game` is the only part that does: all addresses are in `build.h`, each with the
bytes that must be there. If one does not match, Economy stays off.

## License
MIT, see [LICENSE](LICENSE). What it is built with: [THIRD_PARTY.md](THIRD_PARTY.md).
