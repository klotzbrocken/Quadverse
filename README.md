# Quadverse

**One arena, seven games. Whoever frags you drags you into their era.**

Quadverse is an arena shooter for the Mac in which every player sees the same map in a different era: Doom II, Quake, Quake II, Quake III Arena or, if you own them, Unreal Tournament (1999), Duke Nukem 3D and Unreal Tournament 2004. Your era decides the wall textures, weapons, items, sounds, status bar and the way you move. Your opponents look like characters from *their* era. Get fragged, and you respawn in the era of the player who got you.

## Screenshots

The same arena in the four Doom and Quake eras, seen through the eyes of bots during a match:

| Doom II | Quake |
|---|---|
| ![Arena Gate in the Doom II era](docs/doom2.jpg) | ![Arena Gate in the Quake era](docs/quake.jpg) |
| **Quake II** | **Quake III Arena** |
| ![Arena Gate in the Quake II era](docs/quake2.jpg) | ![Arena Gate in the Quake III era](docs/quake3.jpg) |

The launcher:

![The Quadverse launcher](docs/launcher.png)

> **You need your own copies of Doom II, Quake, Quake II and Quake III Arena.** Unreal Tournament, Duke Nukem 3D and Unreal Tournament 2004 are optional, and each adds an era and three maps. Quadverse contains no original game data. It reads your files, converts them on your Mac and never changes or uploads them.

## Status

Quadverse is an early version. Play alone **against bots** or with friends **over the network**, up to 8 players in total. Every map is converted from your own files and can be played in every era.

| Map | From | Size |
|---|---|---|
| Entryway (`MAP01`) | Doom II | small, 2 to 4 players |
| Dead Simple (`MAP07`) | Doom II | medium, 3 to 8 players |
| Circle of Death (`MAP11`) | Doom II | large, 4 to 8 players |
| The Abandoned Base (`DM3`) | Quake | large, 4 to 8 players |
| The Dark Zone (`DM6`) | Quake | medium, 2 to 6 players |
| The Bad Place (`DM4`) | Quake | medium, 2 to 6 players |
| The Edge (`q2dm1`) | Quake II | large, 5 to 8 players |
| Warehouse (`q2dm8`) | Quake II | large, 4 to 8 players |
| The Frag Pipe (`q2dm3`) | Quake II | medium, 3 to 6 players |
| The Longest Yard (`q3dm17`) | Quake III Arena | in space, 3 to 8 players |
| The Camping Grounds (`q3dm6`) | Quake III Arena | large, 4 to 8 players |
| Arena Gate (`q3dm1`) | Quake III Arena | small, 2 to 5 players |
| Deck 16 (`DM-Deck16][`) | Unreal Tournament | large, 4 to 8 players |
| Morpheus (`DM-Morpheus`) | Unreal Tournament | low gravity, 3 to 8 players |
| Turbine (`DM-Turbine`) | Unreal Tournament | medium, 3 to 6 players |
| Hollywood Holocaust (`E1L1`) | Duke Nukem 3D | large, 4 to 8 players |
| Stadium (`E3L9`) | Duke Nukem 3D | open field, 3 to 8 players |
| L.A. Rumble (`E3L4`) | Duke Nukem 3D | rooftops, 3 to 8 players |
| Rankin (`DM-Rankin`) | Unreal Tournament 2004 | medium, 3 to 8 players |
| Deck 17 (`DM-Deck17`) | Unreal Tournament 2004 | large, 4 to 8 players |
| Roughinery (`DM-1on1-Roughinery`) | Unreal Tournament 2004 | small, 2 to 4 players |

## Install

Requires a Mac with Apple silicon and macOS 14 or later.

1. Download the DMG from [Releases](https://github.com/klotzbrocken/Quadverse/releases) and drag Quadverse to Applications. It is signed and notarized by Apple.
2. Open Quadverse and choose your game files:

   | Game | Choose |
   |---|---|
   | Doom II | `DOOM2.WAD` |
   | Quake | the `id1` folder of the full version |
   | Quake II | the `baseq2` folder, including its `players` subfolder |
   | Quake III Arena | the `baseq3` folder with `pak0.pk3` to `pak8.pk3` |
   | Unreal Tournament (optional) | the game folder with `Maps`, `Sounds`, `System` and `Textures` |
   | Duke Nukem 3D (optional) | `DUKE3D.GRP` of the full version, with all three episodes |
   | Unreal Tournament 2004 (optional) | the game folder with `Animations`, `Maps`, `Sounds`, `StaticMeshes` and `Textures` |

   If the program files of Unreal Tournament (such as `Botpack.u`) are inside `UnrealTournament.app` or `UT2004.app`, keep that app in Applications. Quadverse looks there too.

3. Pick your era, map and bots, then press **Play**. The first start converts the data, which takes about a minute with all seven games.

Converted data and settings are stored in `~/Library/Application Support/Quadverse/`. The converted data is made from your games, so please do not share it.

## Play with friends

Everyone needs Quadverse in the same version and their own game files. Everyone who joins needs the same optional games as the host.

- **Same network:** one player chooses **Host** and presses **Play**. The others choose **Join** and pick the game from the list, or type the address the host sees in their launcher.
- **Over the Internet:** the host switches on **Open to the Internet**. Quadverse then asks the router to open UDP port 27960 while the launcher is open. If the router does not allow that, forward the port to your Mac by hand. Send your friends the address shown in the launcher.

The host decides the arena, the rules and the bots. Leave at least one seat free for a friend: bots count towards the 8 players.

## Rules

- **Goal:** the last era standing wins the round.
- **Start:** you begin each round in the era you picked in the launcher. Bots set to *Automatic* fill up the smallest era. You can play with up to 7 bots.
- **Getting fragged:** you respawn in the era the attacker belongs to at that moment. This holds even if the attacker switched eras while their rocket was still flying.
- **No escape:** if you fall or die in lava within 3 seconds after a hit, it counts as a frag for the player who hit you.
- **Time limit:** when the time is up, the largest era wins. In a tie, the next frag that breaks the tie decides.
- **Score:** frags give points. With allies on, everyone who *started* the round in the winning era gets 3 extra points. After the last round, the highest score wins.
- **Allies:** by default, players in the same era are allies and cannot hurt each other. You can turn this off.
- **Duel:** with only two players, a match always lasts 15 rounds.

The coloured bar at the top of the screen shows how many players each era has.

### Fair weapons

By default there are five weapon slots. Each era has its own look and sound for them, but the damage is the same, so no era has better guns.

| Era | Starting weapon | Bullets | Shotgun | Energy | Rockets |
|---|---|---|---|---|---|
| Doom II | Fist | Chaingun | Super shotgun | Plasma rifle | Rocket launcher |
| Quake | Axe | Nailgun | Double-barrelled shotgun | Super nailgun | Rocket launcher |
| Quake II | Blaster | Machine gun | Super shotgun | HyperBlaster | Rocket launcher |
| Quake III | Gauntlet | Machine gun | Shotgun | Plasma gun | Rocket launcher |
| Unreal Tournament | Impact Hammer | Minigun | Flak Cannon | Pulse Gun | Rocket Launcher |
| Duke Nukem 3D | Mighty Foot | Chaingun Cannon | Shotgun | Freezethrower | RPG |
| Unreal Tournament 2004 | Shield Gun | Minigun | Flak Cannon | Link Gun | Rocket Launcher |

There are two exceptions: Doom's super shotgun hits harder but fires more slowly, and Quake II's blaster shoots across a distance for less damage than the melee weapons.

Railguns, grenade launchers and other weapons on the maps are replaced by one of these five.

### Full arsenal

Switch on **Full arsenal** and every player starts with every weapon of their era: chainsaw and BFG 9000 in Doom II, grenade launcher and Thunderbolt in Quake, railgun and BFG10K in Quake II, lightning gun and railgun in Quake III, Shock Rifle, Ripper, Sniper Rifle and Redeemer in Unreal Tournament, pipe bombs and Devastator in Duke Nukem 3D, Shock Rifle, Bio-Rifle, Lightning Gun and Redeemer in Unreal Tournament 2004. The eras are then no longer equally strong.

### Speed

- **Balanced** (default): all eras run at a similar speed. They still differ in sliding, air control and handling.
- **Original:** every era moves as in its own game, with its running speed, jump height, gravity, step height and eye level. Unreal Tournament dodges when you tap a direction twice. Unreal Tournament 2004 adds a double jump and a dodge off walls. Bots do not dodge, and no era can crouch.

### View options

- **Weapon hand:** left, centre or right in Quake II and both Unreal Tournaments, where the originals had it. You can also hide the weapon in every era.
- **Crosshair:** the one of your era, or the Quake III crosshair everywhere. Doom had none.
- **Bobbing while running:** as in each original, or off.

## Build from source

You need the Xcode command line tools.

```bash
make && make engine && make -C bspc && app/bau.sh
```

The app ends up in `dist/`. `release.sh` builds the signed and notarized DMG. Code comments are in German.

```bash
make test                                              # movement of every era
dist/Quadverse.app/Contents/MacOS/Quadverse --test     # launcher logic
tests/botlauf.sh <folder with baseq3> 60               # bot match without graphics
tests/netz.sh <folder> <starter.json>                  # two launchers play over the network
```

| Folder | Contents |
|---|---|
| `app/` | launcher and importer (Swift) |
| `game/` | game rules, movement and everything drawn per era (`bg_era.c`, `g_era.c`, `cg_era.c`) |
| `engine/` | the engine, with a colour filter per era in the Vulkan renderer |
| `bspc/` | computes the bot paths for converted maps |

The first commit contains the unmodified upstream files, so comparing any later version with it shows every change.

## Sources and credits

| Project | Used for | License |
|---|---|---|
| [Quake III Arena source code](https://github.com/id-Software/Quake-III-Arena) by id Software | the basis of everything below | GPL-2.0-or-later |
| [Quake3e](https://github.com/ec-/Quake3e) | engine and Vulkan renderer, commit `49b98d4` | GPL-2.0-or-later |
| [ioquake3](https://github.com/ioquake/ioq3) | game code, commit `2d3151f` | GPL-2.0-or-later |
| [bspc](https://github.com/TTimo/bspc) | bot paths, commit `10d23c5` | GPL-2.0-or-later |
| [MoltenVK](https://github.com/KhronosGroup/MoltenVK) 1.4.1 | Vulkan on Metal | Apache-2.0 |
| [SDL 2](https://github.com/libsdl-org/SDL) | window, input and sound | zlib |

See [THIRD_PARTY.md](THIRD_PARTY.md) for the libraries inside the engine.

## License

Quadverse is free software under the [GNU General Public License](LICENSE), version 2 or later.

Doom, Quake, Quake II and Quake III Arena are trademarks of id Software LLC. Unreal and Unreal Tournament are trademarks of Epic Games, Inc. Duke Nukem is a trademark of Gearbox. Quadverse is a fan project. It is not affiliated with, endorsed by or supported by id Software, Bethesda, ZeniMax, Epic Games or Gearbox.
