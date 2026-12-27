# Quadverse

**One arena, eleven games. Whoever frags you drags you into their era.**

Quadverse is an arena shooter for Mac and Windows in which every player sees the same map in a different era: Doom II, Quake, Quake II, Quake III Arena, Unreal Tournament (1999), Duke Nukem 3D, Unreal Tournament 2004, Turok 2: Seeds of Evil, Hexen II, Wolfenstein: Enemy Territory or Star Trek: Elite Force II. Your era decides the wall textures, weapons, items, sounds, status bar and the way you move. Your opponents look like characters from *their* era. Get fragged, and you respawn in the era of the player who got you.

## Screenshots

The same arena in the four Doom and Quake eras, seen through the eyes of bots during a match:

| Doom II | Quake |
|---|---|
| ![Arena Gate in the Doom II era](docs/doom2.jpg) | ![Arena Gate in the Quake era](docs/quake.jpg) |
| **Quake II** | **Quake III Arena** |
| ![Arena Gate in the Quake II era](docs/quake2.jpg) | ![Arena Gate in the Quake III era](docs/quake3.jpg) |

The launcher:

![The Quadverse launcher](docs/launcher.png)

> **You need your own copies of two games: Quake III Arena and at least one of the others.** Which one is up to you. Every game you add brings its era and its maps, four each and two from Elite Force II. Quadverse contains no original game data. It reads your files, converts them on your own computer and never changes or uploads them. Where a game has no fitting crate or wall panel, Quadverse draws the shape itself and fills it with metal, stone or wood from your copy of that game. Only the drawing code is included, never the finished picture.

## Status

Quadverse is an early version. Play alone **against bots** or with friends **over the network**, up to 8 players in total. Every map is converted from your own files and can be played in every era.

| Map | From | Size |
|---|---|---|
| Entryway (`MAP01`) | Doom II | small, 2 to 4 players |
| Dead Simple (`MAP07`) | Doom II | medium, 3 to 8 players |
| Circle of Death (`MAP11`) | Doom II | large, 4 to 8 players |
| Suburbs (`MAP16`) | Doom II | large, 4 to 8 players |
| The Abandoned Base (`DM3`) | Quake | large, 4 to 8 players |
| The Dark Zone (`DM6`) | Quake | medium, 2 to 6 players |
| The Bad Place (`DM4`) | Quake | medium, 2 to 6 players |
| Claustrophobopolis (`DM2`) | Quake | large, 4 to 8 players |
| The Edge (`q2dm1`) | Quake II | large, 5 to 8 players |
| Warehouse (`q2dm8`) | Quake II | large, 4 to 8 players |
| The Frag Pipe (`q2dm3`) | Quake II | medium, 3 to 6 players |
| Tokay's Towers (`q2dm2`) | Quake II | medium, 3 to 6 players |
| The Longest Yard (`q3dm17`) | Quake III Arena | in space, 3 to 8 players |
| The Campgrounds (`q3dm6`) | Quake III Arena | large, 4 to 8 players |
| Arena Gate (`q3dm1`) | Quake III Arena | small, 2 to 5 players |
| Lost World (`q3dm13`) | Quake III Arena | medium, 2 to 6 players |
| Deck 16 (`DM-Deck16][`) | Unreal Tournament | large, 4 to 8 players |
| Morpheus (`DM-Morpheus`) | Unreal Tournament | low gravity, 3 to 8 players |
| Turbine (`DM-Turbine`) | Unreal Tournament | medium, 3 to 6 players |
| Curse (`DM-Curse][`) | Unreal Tournament | large, 4 to 8 players |
| Hollywood Holocaust (`E1L1`) | Duke Nukem 3D | large, 4 to 8 players |
| Stadium (`E3L9`) | Duke Nukem 3D | open field, 3 to 8 players |
| L.A. Rumble (`E3L4`) | Duke Nukem 3D | rooftops, 3 to 8 players |
| Faces of Death (`E1L7`) | Duke Nukem 3D | medium, 3 to 8 players |
| Rankin (`DM-Rankin`) | Unreal Tournament 2004 | medium, 3 to 8 players |
| Deck 17 (`DM-Deck17`) | Unreal Tournament 2004 | large, 4 to 8 players |
| Roughinery (`DM-1on1-Roughinery`) | Unreal Tournament 2004 | small, 2 to 4 players |
| Compressed (`DM-Compressed`) | Unreal Tournament 2004 | medium, 2 to 6 players |
| The Hive (arena level) | Turok 2 | large, 4 to 8 players |
| The Marsh (arena level) | Turok 2 | large, 4 to 8 players |
| The Cave (arena level) | Turok 2 | medium, 3 to 8 players |
| Temple (Rok Match level) | Turok 2 | very large, 6 to 8 players |
| Tom Foolery (`RAVDM5`) | Hexen II | small, 2 to 4 players |
| Reckless Abandon (`RAVDM3`) | Hexen II | medium, 2 to 6 players |
| Total Carnage (`RAVDM2`) | Hexen II | large, 4 to 8 players |
| Atrium of Immolation (`RAVDM1`) | Hexen II | large, 4 to 8 players |
| Battery Bunker (part of Seawall Battery) | Enemy Territory | medium, 3 to 8 players |
| Old City (part of Siwa Oasis) | Enemy Territory | large, 4 to 8 players |
| The Bank (part of Gold Rush) | Enemy Territory | large, 4 to 8 players |
| Garrison (part of Siwa Oasis) | Enemy Territory | medium, 2 to 6 players |
| Shock Training (`DM_Kirk`) | Elite Force II | in space, low gravity, 3 to 8 players |
| Quarter Deck (`DM_QuarterDeck`) | Elite Force II | bridge of the Enterprise, 2 to 6 players |

Enemy Territory never had deathmatch maps. Quadverse cuts four arenas out of its large maps and closes them off.

## Install

### Mac

Requires a Mac with Apple silicon and macOS 14 or later.

1. Download the DMG from [Releases](https://github.com/klotzbrocken/Quadverse/releases) and drag Quadverse to Applications. It is signed and notarized by Apple.
2. Open Quadverse and choose the files of Quake III Arena and at least one more game:

   | Game | Choose |
   |---|---|
   | Quake III Arena (required) | the `baseq3` folder with `pak0.pk3` to `pak8.pk3` |
   | Doom II | `DOOM2.WAD` |
   | Quake | the `id1` folder of the full version |
   | Quake II | the `baseq2` folder, including its `players` subfolder |
   | Unreal Tournament | the game folder with `Maps`, `Sounds`, `System` and `Textures` |
   | Duke Nukem 3D | `DUKE3D.GRP` of the full version, with all three episodes |
   | Unreal Tournament 2004 | the game folder with `Animations`, `Maps`, `Sounds`, `StaticMeshes` and `Textures` |
   | Turok 2: Seeds of Evil | the image of the PC CD from 1998 (`.iso`), or `DATA1.CAB` from that CD |
   | Hexen II | the `data1` folder with `pak0.pak` and `pak1.pak` |
   | Wolfenstein: Enemy Territory | the `etmain` folder with `pak0.pk3` (the game is a free download) |
   | Star Trek: Elite Force II | the image of one of the two CDs (`.iso`), with the other one in the same folder, or `pak0.pk3` in the `base` folder of the installed game |

   Quake and Quake II had their music on the CD. Quadverse plays it when files named `track02.ogg` and so on are in a `music` folder next to the game data. The current Steam versions have them; choose the `id1` or `baseq2` folder that has a `rerelease` folder beside it. Without them, these two eras have no music. Turok 2 works the same way, with the `music` folder next to the CD image. Its remaster from 2017 has different files and is not supported. For Unreal Tournament and UT2004, the `Music` folder of the game is enough.

   If the program files of Unreal Tournament (such as `Botpack.u`) are inside `UnrealTournament.app` or `UT2004.app`, keep that app in Applications. Quadverse looks there too.

3. Pick your era and a game mode, then press **Play**. The tiles below show the arena, the bots and the rules; click one to change it. The first start converts the data, which takes two to four minutes and about 4 GB of disk space with all eleven games.

New versions: open **Settings**, **About** and press **Check now**, or let Quadverse look once a day. It asks GitHub and installs nothing without your OK.

Converted data and settings are stored in `~/Library/Application Support/Quadverse/`. The converted data is made from your games, so please do not share it.

### Windows

Requires Windows 10 or 11 (64 bit), a graphics card with a current Vulkan driver, and about 4 GB of free memory for the first start.

1. Download the Windows zip from [Releases](https://github.com/klotzbrocken/Quadverse/releases) and unpack the whole folder.
2. Start `Quadverse.exe`. It is not signed, so Windows may show "Windows protected your PC". Choose **More info**, then **Run anyway**, if you trust the download.
3. Choose your game files as in the table above and press **Play**. The first start converts the data, which takes a few minutes and about 4 GB of disk space. The voices and music of Elite Force II need the MP3 decoder of Windows; the N editions lack it, and that era then has no voices and no music.

The launcher opens in a window of Microsoft Edge or Chrome and talks only to your own PC. Converted data and settings are in `%LOCALAPPDATA%\Quadverse`. The Windows version is new and has so far been tested under CrossOver on a Mac, not on a wide range of PCs.

### Portable copy

**Settings**, **General**, **Make portable …** writes a copy with everything inside, for example to a USB stick: one app on the Mac, one folder on Windows. It takes about 4 GB, needs no installation and no original game files, and starts without converting anything. A Mac makes a copy for Macs with Apple silicon, a Windows PC one for Windows.

- The games are fixed. To add one, make a new copy.
- On the Mac the copy also runs from a write-protected drive. Settings are kept on each Mac in `~/Library/Application Support/Quadverse Portable/`. On Windows they are kept in the `portable` folder of the copy, so the drive must be writable.
- The copy contains parts of your games. It is for your own use, so please do not pass it on or upload it.

## Play with friends

Mac and Windows players can join the same game.

Everyone needs Quadverse in the same version and their own game files. Everyone who joins needs at least the games the host has set up. If a friend has fewer, the host can remove the others under **Settings**, **Games** for that match.

- **Same network:** one player chooses **Host** and presses **Play**. The others choose **Join** and pick the game from the list, or type the address the host sees in their launcher.
- **Over the Internet:** the host opens **Invite friends** and switches on **Open to the Internet**. Quadverse then asks the router to open UDP port 27960 while the launcher is open. If the router does not allow that, forward the port by hand. On Windows this is always done by hand. Send your friends the address shown in the launcher.

The host decides the arena, the rules and the bots. Leave at least one seat free for a friend: bots count towards the 8 players.

## Rules

Pick one of seven modes in the launcher:

- **Takeover** (default): whoever frags you pulls you into their era. The rules are below.
- **Stay in Era:** plain deathmatch. Everyone keeps the era they picked, and there are no allies. The first player to reach the frag limit wins, or whoever leads when the time is up. In a tie, the next frag decides.
- **Slipstream:** the same deathmatch, but you change your era yourself. `Q` takes you to the next era, `E` to the previous one, on the spot and as often as you like. You keep your position, health, armour, weapons and ammo. With the full arsenal you hold the matching weapons of the new era. Bots stay in their era.
- **Absolute Chaos:** the same deathmatch, but every now and then players are paired up at random and swap places in time. You land in the era of the other player and get their weapons, ammo, armour and power-ups, and they get yours. You keep your position, health and score. The game counts down from three first. The swaps come at random, on average every 40 seconds in a 5 minute match, every 60 seconds in a 10 minute match and every 100 seconds in a 20 minute match. A low frag limit makes them come sooner. Whoever is dead at that moment is left out, and with an odd number of players one always is. Picking this mode sets **Weapons** to **Fair five**, because a swap means most when players have collected different things. You can change it back under **Rules**.
- **Multiverse:** the same deathmatch on a map that several eras share. You see the whole map in the era you stand in, so nothing shows you where the next one begins. Cross the invisible border and you change to that era at once and keep position, health, armour, weapons and ammo. The borders drift slowly: after about three minutes every place has moved on to another era, until all games you have set up had their turn. By default two eras share the map, three in the six largest arenas. Under **Rules**, **Eras at a time** you can choose 2, 3 or 4. The order is shuffled for every match, and your era in the launcher does not matter here.
- **Reborn:** the same deathmatch, but every death puts you into another era, whether you were fragged or fell. The new era is picked at random from the games you have set up and is never the one you just played. Everyone else keeps theirs until they die, so in a duel one of you can be in Quake III while the other is still in Duke Nukem 3D.
- **Exile:** the same deathmatch, but everyone also carries the Slipstream. `Q` or `E` draws it and puts it away again. It hits at once, like a railgun, but does no damage, and it needs five seconds to reload. Every era has its own model of it. Whoever it hits lands in another era with nothing but the starting weapon there. With the original weapons that is one of the three weakest eras, otherwise any of the games you have set up. You keep your position, health and armour. After ten seconds, or as soon as you get a frag, you are back home with your own weapons, and nobody can exile you again for five seconds. What you picked up in exile stays there. An exiled player has an orange ring at their feet and is worth two points instead of one. Dying also ends the exile.

### Takeover

- **Goal:** the last era standing wins the round.
- **Start:** you begin each round in the era you picked in the launcher. Bots set to *Automatic* fill up the smallest era. You can play with up to 7 bots.
- **Getting fragged:** you respawn in the era the attacker belongs to at that moment. This holds even if the attacker switched eras while their rocket was still flying.
- **No escape:** if you fall or die in lava within 3 seconds after a hit, it counts as a frag for the player who hit you.
- **Time limit:** when the time is up, the largest era wins. In a tie, the next frag that breaks the tie decides.
- **Score:** frags give points. With allies on, everyone who *started* the round in the winning era gets 3 extra points. After the last round, the highest score wins.
- **Allies:** by default, players in the same era are allies and cannot hurt each other. You can turn this off.
- **Duel:** with only two players, a match always lasts 15 rounds.

The coloured bar at the top of the screen shows how many players each era has.

Doors, lifts, jump pads, footsteps, messages and the announcer follow your era too. Doom, Quake and Duke have silent footsteps, only Quake III, UT and UT2004 have an announcer, and UT praises multi kills and killing sprees.

The tiles in the launcher show title pictures from your own game files once they have been converted. Point at a tile and click the pencil to use a picture of your own, or drop one on the tile; the same menu brings the original back. Everyone also hears the music of their own era, sees that game's loading screen and hears its wind, water and machines. Doom stays quiet because it never had ambient sound. The music starts over when your era changes; its volume is in the game's sound menu.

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
| Turok 2 | War Blade | Mag 60 | Shotgun | Firestorm Cannon | Scorpion Launcher |
| Hexen II | Gauntlets | Purifier | Bone Shards | Magic Missile | Meteor Staff |
| Enemy Territory | Knife | Thompson or MP40 | Garand or K43 | FG42 | Panzerfaust |
| Elite Force II | Bat'leth | Enhanced Compression Rifle | Assault Rifle | Compression Rifle | Quantum Burst |

There are two exceptions: Doom's super shotgun hits harder but fires more slowly, and Quake II's blaster shoots across a distance for less damage than the melee weapons.

Where a map has a railgun or a sniper rifle, for example on Deck 16, you find a sixth weapon on key `6`: the railgun in Quake II and III, the Sniper Rifle in Unreal Tournament, the Lightning Gun in Unreal Tournament 2004, the Cerebral Bore in Turok 2, the Set Staff in Hexen II and the scoped rifle in Enemy Territory and Elite Force II. All of them deal about the same damage per second. Doom II, Quake and Duke Nukem 3D have nothing like it: there you find your rocket launcher instead. If you change to one of them with the sixth weapon in hand, you get it back in the next era that knows it.

Grenade launchers and other weapons on the maps are replaced by one of the five.

### Full arsenal

Open **Rules**, switch **Weapons** to **Full arsenal** and every player starts with every weapon of their era: chainsaw and BFG 9000 in Doom II, grenade launcher and Thunderbolt in Quake, railgun and BFG10K in Quake II, lightning gun and railgun in Quake III, Shock Rifle, Ripper, Sniper Rifle and Redeemer in Unreal Tournament, pipe bombs and Devastator in Duke Nukem 3D, Shock Rifle, Bio-Rifle, Lightning Gun and Redeemer in Unreal Tournament 2004, Plasma Rifle, Cerebral Bore, Razor Wind, Grenade Launcher and Nuke in Turok 2, the weapons of all four classes from the Crossbow to the Raven Staff in Hexen II, and flamethrower, mortar, rifle grenade, scoped rifle (right mouse button for the scope) and mobile MG42 in Enemy Territory, and phaser, Arc Launcher, Tetryon Gatling Gun, I-Mod and Radiation Disruptor in Elite Force II. The phaser recharges by itself. The Cerebral Bore finds its target by itself. The eras are then no longer equally strong.

Both Unreal Tournaments also get their **secondary fire** on the right mouse button (`+button12` if you want another key). It never deals more damage per second than the primary fire:

| Weapon | Unreal Tournament | Unreal Tournament 2004 |
|---|---|---|
| Impact Hammer / Shield Gun | weaker, faster blow | shield that stops three quarters of the damage from the front |
| Enforcer / Assault Rifle | faster, less accurate | grenade |
| Bio Rifle | hold to load a bigger blob | same |
| Shock Rifle | slow ball; hit it with your beam for the Shock Combo | same |
| Pulse Gun / Link Gun | short beam | same |
| Ripper | blade that explodes | (no Ripper) |
| Minigun | faster, less accurate | slower, harder |
| Flak Cannon | shell that explodes | same |
| Rocket Launcher | hold to load up to six grenades | hold to load up to three rockets |
| Sniper Rifle / Lightning Gun | scope | scope |
| Redeemer | keep holding to steer the missile with your crosshair | same |

So does Elite Force II:

| Weapon | Secondary fire |
|---|---|
| Bat'leth | second blow |
| Phaser | stronger beam that drains it faster |
| Enhanced Compression Rifle | shell that explodes |
| Assault Rifle | grenade |
| Compression Rifle | charged ball that explodes |
| Quantum Burst | torpedo that follows your crosshair |
| Arc Launcher | lobbed ball with a large blast |
| Tetryon Gatling Gun | shots that bounce |
| I-Mod | stronger, slower beam |
| Sniper Rifle | scope |

### Original

Switch **Weapons** to **Original** and every era fights with the damage, fire rate, ammo and splash of its own deathmatch. You start with what your game gave you: fist and pistol in Doom II, axe and shotgun in Quake, only the blaster in Quake II, gauntlet and machine gun in Quake III, Impact Hammer and Enforcer in Unreal Tournament, only the War Blade in Turok 2, only the Gauntlets in Hexen II, knife, pistol, submachine gun and grenades in Enemy Territory, Bat'leth and phaser in Elite Force II. Every era but Quake III starts with 100 health. Everything else lies on the map, and one pickup is a different weapon for each era. A box of bullets, for example, is the chaingun for a Doom player who does not have one yet. If you change your era, your finds come along as the matching weapons of the new one.

The eras are not balanced here: a Doom II rocket hits much harder than one from Quake III. **Settings**, **Info** compares the running speed and the weapons of all eras and names the most unfair match-up. Unreal Tournament uses its hardcore setting (damage times 1.5), as its tournament did. Some things are simplified: damage over distance falls off in a straight line, the Impact Hammer and the Shield Gun do not charge up, Hexen II has no levels and no Tome of Power, and in Enemy Territory there are no classes or objectives, and the Panzerfaust and mortar fire without the delay.

### Rocket Arena

Open **Rules**, switch **Weapons** to **Rocket Arena** and everyone spawns with 100 health, 100 armour and a rocket launcher that never runs dry. There is nothing to pick up, and your own rockets push you without hurting you. It works in every mode except Exile.

### Weapon stay

Off by default. Switch it on under **Rules** and a weapon you pick up stays on the map for everyone else. You can take each weapon once per life and find your ammo in the boxes. Weapons that fallen players drop still disappear. It works with the fair five and with original weapons.

### Speed

- **Balanced** (default): all eras run at a similar speed. They still differ in sliding, air control and handling.
- **Original:** every era moves as in its own game, with its running speed, jump height, gravity, step height and eye level. Unreal Tournament dodges when you tap a direction twice. Unreal Tournament 2004 adds a double jump and a dodge off walls. Weapons are put away and drawn as fast as in each original, from instantly in Quake to about a second in Doom, and with the full arsenal the Sniper Rifle of Unreal Tournament hurts more when it hits the head. Enemy Territory sprints for four seconds while you hold the walk key, pauses between jumps and hurts you when you fall far. Elite Force II accelerates quickly but gains no speed from jumping. Bots do not dodge or sprint, and no era can crouch. The speed of Turok 2 comes from the data on its CD. There is no climbing: a glowing pad at the foot of each climbing wall takes you up.

### Characters

Every era has three characters. Pick yours at the top right of **Your era**; bots use all of them.

| Era | Characters |
|---|---|
| Doom II | green marine, red marine, indigo marine |
| Quake | Ranger, blue Ranger, red Ranger |
| Quake II | Grunt, Athena, Cyborg |
| Quake III | Sarge, Xaero, Major |
| Unreal Tournament | Blake, Xan, Ivana |
| Duke Nukem 3D | Duke, Pig Cop, Assault Trooper |
| Unreal Tournament 2004 | Malcolm, Skaarj, Lauren |
| Turok 2 | Turok, Adon, Fireborn |
| Hexen II | Paladin, Assassin, Necromancer |
| Enemy Territory | Allied soldier, Axis soldier, Allied covert op |
| Elite Force II | Munro, Telsia, Klingon |

### View options

You find these under **Settings**.

- **Weapon hand:** left, centre or right in Quake II and both Unreal Tournaments, where the originals had it. You can also hide the weapon in every era.
- **Crosshair:** the one of your era, or the Quake III crosshair everywhere. Doom had none and gets a thin red plus.
- **Bobbing while running:** as in each original, or off. This also covers the view kick when firing in Quake, Quake II and Unreal.
- **Switch weapon on pickup:** off by default, so you keep your weapon until you change it. An empty weapon still changes by itself.

### HD packs

Doom II, Duke Nukem 3D and Hexen II have the coarsest pictures. If you own an HD texture pack for one of them, choose it under **Settings**, **HD packs**: a .zip, a .pk3 or an unpacked folder.

- **Doom II:** packs for GZDoom with a `hires` folder
- **Duke Nukem 3D:** packs for EDuke32 with `.def` files
- **Hexen II:** packs with a `textures` folder

The next start converts the data again. Whatever is missing in the pack keeps its original picture, and sizes and positions stay the same, so nobody gets an advantage. Only you see the change, and friends can join without the pack. Skies and 3D models are not taken from packs. Quadverse contains no packs and does not download any.

## Build from source

You need the Xcode command line tools.

```bash
make && make engine && make -C bspc && app/bau.sh
```

The app ends up in `dist/`. `release.sh` builds the signed and notarized DMG. `windows/bau.sh` cross-compiles the Windows version on a Mac; its first lines list what it needs. Code comments are in German.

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
| `windows/` | launcher for Windows (C and HTML); the importer is the Swift code from `app/`, compiled to WebAssembly |

The first commit contains the unmodified upstream files, so comparing any later version with it shows every change.

## Sources and credits

| Project | Used for | License |
|---|---|---|
| [Quake III Arena source code](https://github.com/id-Software/Quake-III-Arena) by id Software | the basis of everything below | GPL-2.0-or-later |
| [Quake3e](https://github.com/ec-/Quake3e) | engine and Vulkan renderer, commit `49b98d4` | GPL-2.0-or-later |
| [ioquake3](https://github.com/ioquake/ioq3) | game code, commit `2d3151f` | GPL-2.0-or-later |
| [bspc](https://github.com/TTimo/bspc) | bot paths, commit `10d23c5` | GPL-2.0-or-later |
| [MoltenVK](https://github.com/KhronosGroup/MoltenVK) 1.4.1 | Vulkan on Metal | Apache-2.0 |
| [SDL 2](https://github.com/libsdl-org/SDL) | window, input and sound on the Mac | zlib |
| [Sparkle](https://github.com/sparkle-project/Sparkle) 2.9.4 | updates of the Mac app | MIT |
| [Wasmtime](https://github.com/bytecodealliance/wasmtime) 52.0.1 | runs the importer on Windows | Apache-2.0 with LLVM exception |

See [THIRD_PARTY.md](THIRD_PARTY.md) for the libraries inside the engine.

## License

Quadverse is free software under the [GNU General Public License](LICENSE), version 2 or later.

Doom, Quake, Quake II and Quake III Arena are trademarks of id Software LLC. Unreal and Unreal Tournament are trademarks of Epic Games, Inc. Duke Nukem is a trademark of Gearbox. Turok is a trademark of Classic Media, LLC. Hexen, Wolfenstein and Star Trek are trademarks of their respective owners. Quadverse is a fan project. It is not affiliated with, endorsed by or supported by id Software, Bethesda, ZeniMax, Epic Games, Gearbox or the owners of Turok.
