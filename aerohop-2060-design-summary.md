# AeroHop 2060: Design Summary

**Bottom line:** A 2D side-view, one-button car jumper set in 2060. You hold to jump higher, spend money on tyres and tuning, and restart from the saloon when your car breaks. Every run ends with a chest, and the first release stays small: one map, one car, and a simple economy.

*Name: AeroHop 2060.*

---

## 1. Concept
- Side-scrolling endless runner with cars, in a retro neon synthwave 2D look.
- Set in 2060, so hopping cars make sense.
- Lore: driving from New York to London on an endless road.
- One input: jump. No lane changes.

## 2. Platforms and languages
- Free mobile version with no ads, fully offline, progress saved on the device only.
- A Steam prototype is a maybe.
- Languages: English, German and Hungarian. Romanian is a possible extra.
- The use of AI will be mentioned.

## 3. Jump mechanic
- Press to jump. Hold longer to go higher, up to a limit.
- A timer-based bar shows how long the button has been held.
- Upgrades make the jump faster or bigger, capped by the device's screen size.
- Holding too long can put the car into a billboard (see Hazards).

## 4. Cars and avatars
- Two cars: a sporty unbranded car, and a secret retro scanner-light supercar found in a garage at 100k score.
- Two avatars (female and male) with a few outfits, shown only in the menu, garages and the saloon start.
- Spare tyre capacity: 1 in the first car, 2 in the secret supercar.

## 5. Maps and biomes
- Four biomes planned: city, desert, forest and winter. Start with the city.
- The game starts in the city with no extra hazards.
- Maps unlock by playing.
- Forest has extra challenges.
- Desert: 40% chance of a mud or sand road instead of asphalt, which makes the car jump 20% smaller. No rain or winter in the desert.
- Rain and winter make the car react later (slippery).
- Underground and bridge routes are cut.
- A tip board names the next biome and gives hints, for example "save your money".

## 6. Difficulty and progression
- The game gets harder the longer you play, starting at a slow, dino-like speed.
- Top speed should feel like a high-intensity arcade rhythm runner.
- Score and money grow with a linear multiplier: 0.015x added per second (about 2x after 67 seconds, 10x after 10 minutes).
- Garages are checkpoints: rest, continue from a hard section, change tyres, equip boosters, or tune the car (speed, jump, health, colour, background style).
- Tuning gives much more score but makes the game faster and harder.

## 7. Core numbers
| Item | Value |
|---|---|
| Health | 100 |
| Starting money | 1000 |
| Income | 10 per second of running |
| Fuel (hard mode only) | Starts at 1000, drains 1 per second (about 16.7 minutes) |
| Rainy tyres | 20k |
| Winter tyres | 30k |
| Winter-rainy tyres | 70k |
| Beta multiplier | +0.015x per second |

**Balance target:** starting money is just enough if the player makes at most 3 mistakes. If testers find it too easy, make it harder.

## 8. Hazards
- **Random cars:** cost health and money, no wanted level.
- **Traffic jams and police cars:** break the car completely.
- **Billboards:** appear randomly, like the birds in the dino game. A hit costs 49 health. Holding the jump too long can also put the car into one.
- **Accidents:** can be jumped over.

## 9. Breaking the car and runs
- The car can break in both modes. That is what ends a run and makes a new run worthwhile.
- A broken car restarts the run from the saloon. Money is kept.

## 10. Chests
- After each run the player gets a chest.
- It holds a few thousand money (random) or boosters.
- The longer the run, the better the chest.

## 11. Game modes
- **Normal mode:** no fuel, no gas stations, no tyre health. The car can still break.
- **Hard mode (menu switch):** adds fuel, gas stations and tyre health, and boosts everything by 1.5x (money and score). The game does not get faster; it is harder only because of fuel and tyre damage. The multiplier may change later.

## 12. Tyres
- Bought once; they stay on the car between runs and their health is refilled at the start of each run.
- Hard mode only: tyres lose health at one fifth of the fuel rate.
- Each biome entered in hard mode has a 5% chance that a tyre randomly drops to about 20% health (a defect, a speed bump).
- A ruined tyre (0%) is brutally slippery.
- A "change tyre" plus button pops up only when a tyre reaches 0%. Using it swaps in a spare, which turns off the slipping until the next station.
- Spares are kept in the trunk, with no visual change on the car. Capacity: 1 (first car) or 2 (secret supercar).
- A spare costs the same as a full new set, so the player has to decide whether it is worth it.
- Spares are not refilled automatically; the player must restock them.
- Once a tyre type is unlocked, a ruined one can be rebought for 10% of its price.
- Tyres can be changed and restocked at garages and gas stations.

## 13. Stations
- **Garages (both modes):** rest, continue from a checkpoint, change tyres, equip boosters, refill health, tune the car.
- **Gas stations (hard mode only):** refuel, refill health, change tyres, equip boosters.

## 14. Carry-over between runs
- **Kept:** money, unlocked maps, tyres, and the colour of your upgrades.
- **Not kept:** the upgrades themselves.

## 15. Currency
- Imaginary, shown as a number with an icon, for example "20k".
- Shown as K in every language. If players complain, change to a local form such as E for Hungarian.
- Icon not chosen yet. Ideas: a coin with a T or a W on it.

## 16. Later, maybe
- Multiplayer racing with a shrinking screen.
- Police car fun mode: removed.

## 17. Suggested first build
One map (city), one car, the jump bar, random cars and billboards as hazards, score, the saloon restart and the end-of-run chest. Add tyres, hard mode and the second biome once the first ten minutes are fun.

## 18. Things to watch when testing
- Whether the 1.5x hard-mode bonus stacks too steeply with the per-second multiplier on long runs.
- Whether a ruined tyre's slippery window feels fair given the size of the change tyre button.
- Whether tyre prices (20k to 70k) are reachable at 10 per second plus chest rewards.
- Whether a 20% smaller jump on mud roads stays beatable with a mid-game jump upgrade.
