# Economy for Dirt Town

A company of your own. It has money, machines, a reputation and a home map, and takes them along from map to map. Buy machines new or used or hire
them by the hour, borrow from three banks, bid for work, and send a loaded truck to the next site. Other mods can add goods, shops and work: see
[the SDK](docs/sdk.md).

## Install
1. Install the Dirt Town Mod Loader 4.0 or newer, by veilednet.
2. Put `Economy-0.2.0.zip` in the game's `mods` folder as it is, or unpack it there. It needs no other mod.
3. Start the game. The start screen shows your companies. **Play without a company** brings back the game's own list of maps.

For single player: in multiplayer it does nothing. It does not run together with the old Infrastructure Core: take that one out first.

Made for Dirt Town 0.2.0 (`8bc760ee0dcf`). On another version Economy stays off until it is updated. Your company's files are left as they are.

## Keys
| | |
|---|---|
| `F2` | opens and closes your company's window |
| `F3` | shows and hides the key list at the right edge of the screen |
| `U` | puts down the delivery flag for loose material. While you mark an area of your headquarters: sets a corner where you stand |

They are in `mod_configs\economy.ini` in the game's folder. The window has a **Help** page under your office.

## How it works
**Money.** The balance you see in the game is the company's. The map's own jobs, material you sell, recovery and deliveries go through it. The company
does not go back when you load an older save, so a job or a sale that was paid once is not paid again. What you had of your own before stays in the
game's file and comes back when you play without a company.

**Machines.** What you order is set down near you, or waits at the depot. Each vehicle or trailer you own takes a space in the garage. You can hire
any of them by the hour. **Fleet** sends a machine to another map, with what is in its bed and what lies on it.

**The sites.** Everything is bought, borrowed and bid for on websites in the company's window. **Diggle** lists all of them and searches what they sell.
**Credit Quarry** shows your money, your loans and every bank. Both are in the bookmark bar, and the star beside the address adds any other site.

**Loose material.** **Pit & Pile** sells gravel, sand, fill dirt, topsoil and clay by the m3, as far as the map you are on has them. Say how much, up to
200 m3 at once, and the window closes. A flag shows where you look: `U` puts it down and pays, and the material is tipped there, a heap that grows within
seconds. More takes longer. It never costs less than the game pays for it at a selling point.

**Work.** The map's own jobs pay the company. On **BidBoard** clients put jobs out for bids: you name a price, and so do other contractors. Economy
brings no such jobs itself. They come with mods that build something, such as Lines & Power and Concrete & Asphalt, and one contract in here waits for those
two. A job says which mod it needs, and cannot be taken without it.

**Headquarters.** Mark areas on your home map: a garage for more machines, a yard for cheaper building goods, an office for more contracts at once.

## With other mods
All are optional.
- **Hand Tools**: its shovel and wheelbarrow are in the shop. A wheelbarrow on a truck travels with its load.
- **Planner**: it shows Economy's prices, and the office shows what is still needed for your plan on this map.
- Machines and goods of any other mod are in the shops by themselves. If their mod names no price, it is guessed from the weight.

## Your files
In the `economy` folder of your Dirt Town profile (`%APPDATA%\Dirt Town\<number>`): `companies` has a folder for each company, with a file for each save
of a map. Put a `prices.toml` there to set prices of your own. Take the mod out and your saves still load, with your own money of before.

## Building
Windows with WSL, the Visual Studio 2022 Build Tools, Python 3 with numpy, and g++ for the tests.
```
test/run.sh                                  # tries all that does not need the game
./build.sh                                   # build/economy is the mod
./build.sh zip                               # and the download
DIRT_TOWN="/mnt/c/.../Dirt Town" ./build.sh install
```
`src/company` knows nothing of the game and is what the tests try. `src/game` is the only part that does: all addresses are in `build.h`, each with the
bytes that must be there. If one does not match, Economy stays off.

## Licence
MIT, see [LICENSE](LICENSE). What it is built with: [THIRD_PARTY.md](THIRD_PARTY.md).
