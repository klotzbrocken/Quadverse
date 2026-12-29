# Prüfung aller 68 Maps

Stand 29.12.2026, Ausgangspunkt `b38e2f6`, Importdaten Version 38. Der Abschnitt „Behoben“ steht am Ende.

- **gemessen**: aus der umgerechneten Map, dem Botnetz (AAS) oder einer Partie mit 8 Bots, 12 Minuten Spielzeit, Stärke 4. **gesehen**: auf Bildern von 4 Startplätzen in der Heimatära und einem Startplatz in allen anderen Ären. **vermutet** steht ausdrücklich dabei. Nicht jeder Raum wurde angesehen.
- Alle Maps sind der Ära des Spiels zugeordnet, aus dem sie stammen. Eine falsche Heimatära gibt es nicht.
- DM-Maps laufen in allen sieben Spielarten ohne Flaggen, CTF-Maps nur in Capture the Flag. Alle Maps haben ein Botnetz.
- Anzahl der Starts, Gegenstände, Türen, Aufzüge und Teleporter ist bei 16 von 20 Maps aus Quake, Quake II, Hexen II und Half-Life gegen die Vorlage gezählt. Bei `ctf2`, `ctf4`, `q2ctf2` und `q2ctf5` lag die Vorlage nicht offen im Spielordner, bei den übrigen Spielen gab es keine Zählung.
- „Unerreichbar“ heißt: Aus weniger als der Hälfte der Starts führt ein Botweg dorthin. Menschen kommen oft trotzdem hin.

**Übergreifend, mittel:** In der Ära Hexen II sind rund die Hälfte aller Wände und Böden mehr als 1,4-mal so hell wie im Original, weil das HD-Paket heller ist als die Bilder, nach denen der Import die Helligkeit bestimmt [gemessen]. Auf mehreren Maps ist der Boden dort weiß überstrahlt [gesehen].

| Map | Spiel | Modus | Ära passt | Starts (abgeschnitten) | Gegenstände (verschwunden / unerreichbar) | Bodenlicht Mittel, dunkler Anteil | Bots: Kills, Stillstand | Schwere | Befund |
|---|---|---|---|---|---|---|---|---|---|
| `map01` Entryway | Doom II | DM | ja | 4 (1) | 31 (0 / 7) | 48, 0 % | 507, 0 s | mittel | Startraum (-416, 656) fast schwarz und für Bots vom Rest getrennt [gesehen, gemessen]; 7 Gegenstände ohne Botweg [gemessen] |
| `map07` Dead Simple | Doom II | DM | ja | 6 (0) | 63 (0 / 0) | 53, 0 % | 494, 0 s | – | keine Mängel gefunden |
| `map11` Circle of Death | Doom II | DM | ja | 6 (0) | 87 (2 / 5) | 48, 0 % | 204, 0 s | mittel | 2× Munition steckt in der Wand und verschwindet; 5 Gegenstände ohne Botweg [gemessen] |
| `map16` Suburbs | Doom II | DM | ja | 7 (0) | 55 (0 / 7) | 45, 0 % | 188, 35 s | mittel | 7 Gegenstände ohne Botweg; Bot 35 s fest bei (1344, 0, 0) [gemessen] |
| `dm3` The Abandoned Base | Quake | DM | ja | 6 (0) | 49 (0 / 0) | 73, 2 % | 158, 0 s | – | keine Mängel gefunden |
| `dm6` The Dark Zone | Quake | DM | ja | 7 (1) | 34 (0 / 0) | 66, 2 % | 324, 0 s | gering | zwei Startplätze sehr dunkel [gesehen]; einer für Bots vom Rest getrennt [gemessen] |
| `dm4` The Bad Place | Quake | DM | ja | 6 (0) | 37 (0 / 1) | 82, 2 % | 310, 0 s | gering | 1 Gegenstand ohne Botweg; 32 Tode in Lava in 12 min [gemessen] |
| `dm2` Claustrophobopolis | Quake | DM | ja | 9 (1) | 30 (0 / 7) | 69, 9 % | 303, 0 s | mittel | in allen Ären sehr dunkel [gesehen], 9 % des Bodens fast ohne Licht; 7 Gegenstände und 1 Start vom Rest getrennt [gemessen] |
| `q2dm1` The Edge | Quake II | DM | ja | 10 (0) | 83 (0 / 2) | 118, 0 % | 269, 0 s | gering | 2 Gegenstände ohne Botweg [gemessen]; ein Start blickt gegen eine Wand [gesehen, wie im Original vermutet] |
| `q2dm8` Warehouse | Quake II | DM | ja | 6 (0) | 83 (0 / 2) | 68, 0 % | 243, 89 s | gering | 2 Gegenstände ohne Botweg; Bots 89 s fest bei (-576, 1500, -512); item_power_shield gibt es im Spiel nicht [gemessen] |
| `q2dm3` The Frag Pipe | Quake II | DM | ja | 7 (0) | 51 (0 / 10) | 65, 0 % | 288, 92 s | mittel | 10 Gegenstände ohne Botweg; Bots 92 s fest bei (-384, 512, 0) [gemessen] |
| `q2dm2` Tokay's Towers | Quake II | DM | ja | 7 (0) | 68 (0 / 3) | 93, 0 % | 165, 0 s | gering | 3 Gegenstände ohne Botweg [gemessen] |
| `q3dm17` The Longest Yard | Quake III | DM | ja | 11 (0) | 29 (0 / 8) | 61, 2 % | 305, 0 s | – | Original. 8 schwebende Gegenstände nur über Sprungplatten, wie vorgesehen |
| `q3dm6` The Campgrounds | Quake III | DM | ja | 10 (0) | 41 (0 / 0) | 64, 1 % | 295, 0 s | – | keine Mängel gefunden |
| `q3dm1` Arena Gate | Quake III | DM | ja | 6 (0) | 18 (0 / 0) | 48, 0 % | 441, 0 s | – | keine Mängel gefunden |
| `q3dm13` Lost World | Quake III | DM | ja | 17 (0) | 39 (0 / 0) | 55, 3 % | 302, 0 s | – | keine Mängel gefunden |
| `dm-deck16` Deck 16 | UT99 | DM | ja | 15 (2) | 68 (0 / 10) | 144, 8 % | 194, 0 s | mittel | 10 Gegenstände ohne Botweg, 2 Starts getrennt; 36 Tode im Schleim [gemessen] |
| `dm-morpheus` Morpheus | UT99 | DM | ja | 16 (0) | 29 (0 / 2) | 181, 7 % | 197, 0 s | gering | 2 Gegenstände ohne Botweg; 45 Stürze in 12 min [gemessen], bei dieser Map normal [vermutet] |
| `dm-turbine` Turbine | UT99 | DM | ja | 16 (4) | 61 (0 / 9) | 129, 3 % | 224, 0 s | mittel | 9 Gegenstände ohne Botweg, 4 Starts getrennt [gemessen] |
| `dm-curse` Curse | UT99 | DM | ja, aber Himmel fehlt | 10 (0) | 50 (0 / 4) | 103, 7 % | 253, 0 s | hoch | Himmel fehlt in allen 14 Ären, weißes Gitter [gesehen]; auch eine Fackeltextur ohne Eintrag; 4 Gegenstände ohne Botweg [gemessen] |
| `e1l1` Hollywood Holocaust | Duke 3D | DM | ja | 7 (0) | 59 (0 / 31) | 40, 0 % | 294, 0 s | mittel | 31 Gegenstände ohne Botweg (Höhenunterschied, im Original Jetpack) [gemessen, Ursache vermutet] |
| `e3l9` Stadium | Duke 3D | DM | ja | 7 (0) | 57 (0 / 20) | 64, 0 % | 505, 0 s | mittel | 20 Gegenstände auf der Bande, 40 Einheiten hoch, für Bots nicht erreichbar [gemessen] |
| `e3l4` L.A. Rumble | Duke 3D | DM | ja | 7 (0) | 60 (0 / 40) | 39, 0 % | 524, 0 s | mittel | 46 Gegenstände ohne Botweg; Bots nutzen nur einen kleinen Teil der Map [gemessen] |
| `e1l7` Faces of Death | Duke 3D | DM | ja | 7 (0) | 52 (9 / 15) | 48, 0 % | 414, 0 s | hoch | 9 Gegenstände stecken in der Wand und verschwinden; 15 ohne Botweg [gemessen]; ein Start blickt gegen eine Wand [gesehen] |
| `dm-rankin` Rankin | UT2004 | DM | ja | 13 (0) | 52 (0 / 0) | 80, 0 % | 209, 0 s | – | keine Mängel gefunden |
| `dm-deck17` Deck 17 | UT2004 | DM | ja | 19 (1) | 69 (0 / 7) | 113, 1 % | 203, 0 s | mittel | 7 Gegenstände ohne Botweg, 1 Start getrennt [gemessen] |
| `dm-1on1-roughinery` Roughinery | UT2004 | DM | ja | 5 (0) | 45 (0 / 4) | 93, 1 % | 242, 0 s | gering | 4 Gegenstände ohne Botweg [gemessen] |
| `dm-compressed` Compressed | UT2004 | DM | ja | 17 (0) | 44 (0 / 3) | 80, 1 % | 234, 0 s | gering | 3 Gegenstände ohne Botweg [gemessen] |
| `tkhive` The Hive | Turok 2 | DM | ja | 9 (0) | 33 (0 / 0) | 82, 0 % | 347, 17 s | gering | Rüstung ohne Rückweg für Bots [gemessen]; gleichmäßiges Licht ohne Schatten |
| `tkmarsh` The Marsh | Turok 2 | DM | ja | 7 (0) | 33 (0 / 0) | 91, 0 % | 417, 0 s | – | keine Mängel gefunden; gleichmäßiges Licht ohne Schatten |
| `tkcave` The Cave | Turok 2 | DM | ja; in Hexen II Gras statt Fels | 9 (1) | 33 (0 / 0) | 82, 0 % | 455, 0 s | gering | in Hexen II ist die ganze Höhle Rasen [gesehen] |
| `tktemple` Temple | Turok 2 | DM | ja; Treppen in fremden Ären verzerrt | 6 (3) | 33 (0 / 16) | 82, 0 % | 168, 972 s | hoch | Bots kommen aus dem Startraum nicht heraus: 972 s Stillstand, 28 Selbsttötungen; 16 Gegenstände und 3 Starts getrennt [gemessen]; Treppen in fremden Ären streifig [gesehen] |
| `ravdm5` Tom Foolery | Hexen II | DM | ja | 16 (1) | 27 (0 / 1) | 76, 7 % | 379, 0 s | gering | 1 Gegenstand ohne Botweg, 1 Start getrennt [gemessen] |
| `ravdm3` Reckless Abandon | Hexen II | DM | ja | 15 (0) | 47 (0 / 0) | 65, 9 % | 279, 0 s | – | keine Mängel gefunden, dunkel wie das Original |
| `ravdm2` Total Carnage | Hexen II | DM | ja | 17 (0) | 53 (1 / 1) | 39, 27 % | 229, 0 s | mittel | Rüstung verschwindet im Boden; 1 Gegenstand ohne Botweg; 27 % des Bodens fast ohne Licht, wie im Original [gemessen] |
| `ravdm1` Atrium of Immolation | Hexen II | DM | ja | 10 (0) | 63 (0 / 2) | 94, 3 % | 184, 87 s | hoch | 4 Teleporter ohne Botweg; 15 Gegenstände ohne Rückweg; Bots 87 s fest [gemessen] |
| `etbunker` Battery Bunker | Enemy Territory | DM | ja | 10 (0) | 38 (0 / 1) | 56, 0 % | 193, 24 s | gering | 1 Gegenstand ohne Botweg; Bot 24 s fest [gemessen] |
| `etoldtown` Old City | Enemy Territory | DM | ja | 9 (0) | 38 (0 / 2) | 68, 0 % | 297, 0 s | gering | 2 Gegenstände ohne Botweg [gemessen] |
| `etbank` The Bank | Enemy Territory | DM | ja | 10 (0) | 37 (1 / 0) | 26, 0 % | 275, 0 s | mittel | Schrotflinte steckt in der Wand und verschwindet [gemessen]; sehr dunkel, wie im Original (Nacht) [gesehen] |
| `etgarrison` Garrison | Enemy Territory | DM | ja | 8 (0) | 36 (2 / 1) | 29, 0 % | 330, 0 s | mittel | Plasmagewehr und Raketen verschwinden; 1 Gegenstand ohne Botweg [gemessen] |
| `dm_kirk` Shock Training | Elite Force II | DM | ja | 5 (0) | 68 (0 / 0) | 180, 1 % | 214, 0 s | – | keine Mängel gefunden |
| `dm_quarterdeck` Quarter Deck | Elite Force II | DM | ja; viel Originalausstattung bleibt | 10 (0) | 59 (0 / 6) | 159, 0 % | 202, 0 s | mittel | 6 Gegenstände ohne Botweg; 1 Textur ohne Bild [gemessen] |
| `bb3` Bodies | Blood | DM | ja | 8 (0) | 44 (0 / 0) | 37, 0 % | 424, 0 s | – | keine Mängel gefunden |
| `bb5` Click! | Blood | DM | ja | 8 (0) | 56 (0 / 8) | 44, 0 % | 343, 0 s | mittel | 8 Gegenstände ohne Botweg [gemessen] |
| `bb7` Midgard | Blood | DM | ja | 8 (2) | 46 (0 / 11) | 51, 0 % | 410, 0 s | mittel | 11 Gegenstände ohne Botweg, 2 Starts getrennt [gemessen] |
| `bb8` Fun With Heads | Blood | DM | ja | 8 (0) | 80 (0 / 0) | 52, 0 % | 323, 0 s | – | keine Mängel gefunden |
| `crossfire` Crossfire | Half-Life | DM | ja | 17 (0) | 129 (0 / 40) | 88, 0 % | 295, 0 s | hoch | 52 Gegenstände ohne Botweg, der ganze Bunker ist für Bots abgetrennt; Türen des Originals (11) bis auf eine entfallen [gemessen]; ein Startplatz stockdunkel [gesehen] |
| `stalkyard` Stalkyard | Half-Life | DM | ja | 20 (2) | 76 (1 / 7) | 87, 0 % | 211, 0 s | mittel | Rüstung verschwindet; 7 Gegenstände ohne Botweg, 2 Starts getrennt [gemessen] |
| `datacore` Datacore | Half-Life | DM | ja | 19 (0) | 66 (1 / 10) | 104, 0 % | 251, 0 s | mittel | Raketen verschwinden; 10 Gegenstände ohne Botweg [gemessen] |
| `undertow` Undertow | Half-Life | DM | ja | 10 (2) | 45 (0 / 21) | 91, 0 % | 127, 0 s | hoch | 21 Gegenstände ohne Botweg, 2 Starts getrennt [gemessen] |
| `dmariza` Ariza | Unreal | DM | ja | 10 (0) | 45 (2 / 2) | 150, 4 % | 231, 0 s | mittel | 2 Gegenstände verschwinden, 2 ohne Botweg [gemessen] |
| `dmradikus` Radikus | Unreal | DM | ja | 7 (0) | 68 (2 / 14) | 101, 14 % | 122, 0 s | mittel | 2 Gegenstände verschwinden, 14 ohne Botweg; 14 % des Bodens fast ohne Licht [gemessen] |
| `dmtundra` Tundra | Unreal | DM | ja | 6 (0) | 48 (3 / 8) | 165, 2 % | 238, 0 s | mittel | 3 Gegenstände verschwinden, 8 ohne Botweg [gemessen] |
| `dmelsinore` Elsinore | Unreal | DM | ja | 4 (0) | 34 (4 / 2) | 111, 10 % | 195, 0 s | mittel | 4 Gegenstände verschwinden, 2 ohne Botweg [gemessen] |
| `ctf2` McKinley Station | Quake | CTF | ja | 20 (2) | 108 (0 / 2) | 102, 1 % | 59, 0 s | gering | Zellenmunition liegt in der Lava [gemessen] |
| `ctf4` Gloom Castles | Quake | CTF | ja | 27 (0) | 110 (0 / 1) | 87, 0 % | 85, 0 s | gering | 1 Gegenstand ohne Botweg; 14 Knöpfe und Auslöser ohne Ziel [gemessen], schon im Original [vermutet] |
| `q2ctf2` Stronghold Opposition | Quake II | CTF | ja | 15 (0) | 151 (0 / 0) | 93, 1 % | 72, 0 s | gering | 2 Aufzüge ohne Botweg [gemessen] |
| `q2ctf5` Capture Showdown | Quake II | CTF | ja | 22 (0) | 156 (0 / 6) | 76, 4 % | 59, 0 s | mittel | 4 Teleporter fehlen im Spiel, 6 Gegenstände ohne Botweg [gemessen] |
| `q3ctf1` Dueling Keeps | Quake III | CTF | ja | 12 (0) | 37 (0 / 0) | 58, 4 % | 151, 0 s | – | keine Mängel gefunden |
| `q3ctf4` Space CTF | Quake III | CTF | ja | 10 (0) | 23 (0 / 5) | 55, 1 % | 202, 0 s | – | Original. 5 Gegenstände ohne Botweg, wie vorgesehen |
| `ctf-coret` Coret Facility | UT99 | CTF | ja | 15 (0) | 65 (0 / 4) | 182, 2 % | 42, 0 s | gering | 4 Gegenstände ohne Botweg [gemessen] |
| `ctf-face` Facing Worlds | UT99 | CTF | ja | 19 (0) | 58 (0 / 6) | 132, 8 % | 82, 0 s | gering | 6 Gegenstände ohne Botweg (Turmspitzen, im Original über Teleporter) [gemessen, Ursache vermutet] |
| `ctf-grendelkeep` Grendelkeep | UT2004 | CTF | ja | 43 (40) | 105 (0 / 0) | 80, 2 % | 84, 0 s | gering | die Startbalkone beider Seiten führen nur hinunter, nicht zurück; Flaggen und Aufzüge sind von allen Starts erreichbar [gemessen] |
| `ctf-geothermal` Geothermal | UT2004 | CTF | ja | 16 (0) | 51 (0 / 0) | 51, 6 % | 89, 0 s | – | keine Mängel gefunden |
| `tkgraveyard` The Graveyard | Turok 2 | CTF | ja | 11 (0) | 46 (0 / 2) | 82, 0 % | 172, 69 s | gering | 2 Gegenstände ohne Botweg; Bots 69 s fest bei (64, 1216, 64) [gemessen]; in Hexen II überstrahlt [gesehen] |
| `tkhivectf` The Hive CTF | Turok 2 | CTF | ja | 11 (0) | 46 (0 / 2) | 82, 0 % | 81, 67 s | hoch | Flaggen für 19 von 31 Starts ohne Rückweg; 2 Gegenstände ohne Botweg; Bots 67 s fest [gemessen] |
| `dm_ctf_station` CTF Station | Elite Force II | CTF | ja | 98 (0) | 108 (0 / 0) | 164, 2 % | 52, 0 s | gering | 14 Startpaare enger als 64 Einheiten, 10 Gegenstände ohne Rückweg [gemessen] |
| `dm_t2_new` Romulan CTF | Elite Force II | CTF | ja | 80 (0) | 147 (0 / 0) | 136, 2 % | 108, 0 s | gering | 27 Startpaare enger als 64 Einheiten [gemessen] |

## Maßstab

Anlass: Ein Spieler fand die Maps zu klein und manche Durchgänge zu eng. Die Figur ist in jeder Ära gleich groß: 30 breit, 56 hoch, im Standard-Modus Augen 50 über dem Boden, nur stehend. Ducken ist für alle Ären aus. Die Tabelle nennt die Maße des Originals mal Faktor des Imports und wie weit Quadverse davon abweicht. Plus heißt: Unsere Figur ist größer, die Map wirkt kleiner.

| Spiel | Faktor | Breite im Original | Quadverse 30 | Höhe im Original | Quadverse 56 | Augen im Original | Quadverse 50 | Beleg |
|---|---|---|---|---|---|---|---|---|
| Doom II | 1 | 32 | -6 % | 56 | 0 % | 41 | +22 % | Quellcode |
| Quake, Quake II | 1 | 32 | -6 % | 56 | 0 % | 46 | +9 % | Quellcode |
| Quake III | 1 | 30 | 0 % | 56 | 0 % | 50 | 0 % | Quellcode |
| Hexen II | 1 | 32 | -6 % | 56 | 0 % | 50 | 0 % | Quellcode |
| Enemy Territory | 1 | 36 | -17 % | 72 | -22 % | 64 | -22 % | Quellcode |
| Half-Life | 1 | 32 | -6 % | 72 | -22 % | 64 | -22 % | Quellcode |
| Unreal Tournament | 0,8 | 27,2 | +10 % | 62,4 | -10 % | 52,8 | -5 % | Quellcode |
| Unreal | 0,8 | 27,2 | +10 % | 62,4 | -10 % | 52,8 | -5 % | wie UT, vermutet |
| UT2004 | 0,72 | 36 | -17 % | 63,4 | -12 % | 59 | -15 % | Quellcode |
| Elite Force II | 0,65 | 28,6 | +5 % | 62,4 | -10 % | – | – | Quellcode |
| Duke 3D, vor Version 43 | 1/16 | 20,5 | +46 % | 42 | +33 % | 38 | +32 % | Quellcode |
| Duke 3D, ab Version 43 | 1/16 × 1,4375 | 29,5 | +2 % | 60,4 | -7 % | 54,6 | -8 % | Quellcode |
| Blood | 1/16 | 24 | +25 % | – | – | – | – | Quellcode, Höhe nicht geklärt |
| Turok 2 | 0,52 | – | – | – | – | – | – | nicht geklärt |

- Die sichtbaren Figuren sind so groß wie der Kasten (52 bis 62 hoch, Enemy Territory 72). Sie sind nicht der Grund.
- Sprung im Standard-Modus überall 45,6. Im Original mal Faktor: Quake-Spiele 45,6, UT rund 44,5, UT2004 rund 43,8 und Doppelsprung, Elite Force II rund 42,9, Half-Life 45. Stufen: Doom 24, UT 20, Elite Force II 21,5, sonst 18; höhere Stufen übernimmt der Import je Map. Auf den vergrößerten Duke-Maps sind Stufen bis 35 hoch und Sprünge 1,44-mal so hoch (65,6), siehe „Duke-Maps vergrößert“.

## Enge Stellen

Ein Prüfprogramm läuft, springt, schwimmt und fährt mit der Spielphysik (Modus „Original“) von allen Starts aus jede Map ab und notiert, welche Gegenstände eine Figur von 30 × 56 berührt. Das ist strenger als die Botwege und unabhängig von ihnen.

Vollständig gemessen sind 64 Maps mit 3832 Gegenständen (die übrigen vier siehe unten). Unerreichbar waren 111, davon 25 Waffen; nach den Korrekturen unter „Behoben“ sind es 96, davon 20 Waffen. Diese verteilen sich so (Stand Version 41, die Duke-Maps noch in alter Größe):

| Ursache | Gegenstände | Waffen | Wo |
|---|---|---|---|
| Nur unsere Figur ist zu groß, die des Originals kommt geduckt hin | 31 | 8 | `e1l1` 16 (7 Waffen), `e3l4` 5 (1), `stalkyard` 7, `q2ctf2` 2, `datacore` 1 |
| Auch die Figur des Originals kommt ohne Trick nicht hin | 65 | 12 | `e1l1` 8 (4), `e3l4` 10 (1), `q2dm3` 5 (1), `datacore` 5 (1), `dm-compressed` 3 (1), `ctf-coret` 3 (2), `q3ctf4` 4 (1), `ravdm1` 2 (1), `ctf-face` 6, `q2ctf5` 6, `dm-curse` 4, `dm-1on1-roughinery` 4, `q2dm1` 2, `ctf-grendelkeep` 2, `q3dm17` 1 |

- Dass die zweite Gruppe im Original einen Trick braucht (Jetpack, Ausweichsprung, Translocator, Greifhaken, langer Sprung), ist vermutet. `ravdm1` und `q3dm17` sind Fehlalarme der Messung, in `q3ctf4` hängen die vier Gegenstände schon in der Originaldatei über dem Abgrund.
- `e1l1` ist der deutlichste Fall. Lüftungsschächte und gesprengte Löcher sind dort 32 bis 44 hoch, unsere Figur 56. Dahinter liegen Dächer, Obergeschosse und Waffen. Die Breite spielt keine Rolle: Mit 22 statt 30 bleibt die Zahl gleich, mit 42 statt 56 Höhe sinkt sie von 24 auf 10.
- Sehr knapp (mit einer 4 breiteren und 2 höheren Figur nicht mehr erreichbar; 57 Maps gemessen): `map01` 5, `e1l7` 4, `e1l1` 3 (1 Waffe), `datacore` 2 (1).
- Im Standard-Modus springt man niedriger als in Duke. Dadurch fallen in `e1l1` 2 (1 Waffe) und in `e1l7` 4 Gegenstände zusätzlich weg, sonst nirgends (56 Maps gemessen).
- Nicht zu Ende gemessen: `dmtundra` (5 offen, davon 2 Waffen, vier davon in einem Wasserkeller unter dem Aufzug, vermutlich tauchend erreichbar) und `dmariza` (nichts offen). `dmradikus` (1 offen) und `dmelsinore` (0) sind nur mit dem neuen Stand vollständig.

Was das Verfahren nicht erkennt: Raketensprünge, Ausweich- und Doppelsprünge, Translocator und Greifhaken; Fallschaden und Lava zählen nicht. Türen gelten als bedienbar, stehen aber alle zugleich offen oder zu; sich drehende Teile fehlen. Einzelne Gegenstände gelten durch eine dünne Wand hindurch als berührt, wie im Spiel.

## Behoben

Importdaten Version 39, danach Version 41 (siehe „Danach“). Die große Tabelle oben zeigt den Stand vor Version 39. Zahlen hier: Befunde der Messung (abgeschnittene Starts, verschwundene und für Bots unerreichbare Gegenstände, fehlende Objekte) vorher und nachher, gemessen mit demselben Prüfbau. Über alle 68 Maps sinken sie von 782 auf 584, 217 davon sind die Startbalkone in Grendelkeep und schaden nicht.

| Map | vorher | nachher | Was falsch umgesetzt war |
|---|---|---|---|
| `crossfire` | 52 | 4 | Bunkertore beginnen im Original offen, hier waren sie für immer zu |
| `undertow` | 23 | 2 | dasselbe bei den Fluttoren, beide Hälften waren getrennt |
| `ravdm1` | 17 | 2 | Schein-Wände waren fest und versperrten zwei Teleporter; Falltür über dem einzigen Ausgang der Grube öffnet jetzt |
| `tkhivectf` | 28 | 2 | auf den Rampen fehlte Bots der Weg nach oben, beide Flaggen hatten keinen Rückweg |
| `tktemple` | 19 | 0 | Treppen über 45 Grad waren Rutschen, jetzt sind es Stufen; Bots traten neben den Treppen durch die Wange und hingen fest; Munition lag in einer Grube ohne Ausgang |
| `e3l4` | 46 | 28 | Schiebetüren versperrten die Aufzüge |
| `q2ctf5` | 12 | 8 | vier Teleporter fehlten ganz |
| `dmtundra`, `dmelsinore`, `dmariza`, `etgarrison`, `etbank`, `map11`, `ravdm2`, `stalkyard`, `datacore`, `dm_quarterdeck` | 81 | 63 | Gegenstände, die in Wand oder Boden steckten, rücken an den nächsten freien Platz |
| `dmradikus` | 16 | 2 | dasselbe, dazu fanden drei Tore ihr Ziel nicht; auf den oberen Ring führte kein Weg, siehe unten |
| `bb7` | 13 | 1 | auf den oberen Sims führte kein Weg, siehe unten |
| `map16` | 7 | 3 | Botnetz neben dem Teleporter |

In den sechs Turok-Maps standen einzelne Startplätze (8 insgesamt) so dicht am Rand des Laufnetzes, dass Bots dort nicht loskamen, im Tempel jedes Mal rund 25 Sekunden. Bots starten jetzt daneben.

Neu dazu kamen drei Sprungfelder, weil man aus diesen Gruben nicht mehr herauskam: eins in `tktemple` bei (2450, 585, 0), zwei in `tkgraveyard` bei (-528, 1176, 104) und (632, 1176, 104). Wie das Original das löst, ist nicht geklärt.

Zwei weitere Felder gibt es im Original nicht, sie machen obere Bereiche mit Gegenständen erreichbar: in `bb7` ein Sprungfeld bei (1730, -1728, -96) auf den Sims im Westen, in `dmradikus` ein Teleporterfeld bei (360, -200, 333) senkrecht hinauf auf den Ring mit Megahealth und Railgun. Für ein Sprungfeld ist die Öffnung in der Decke von Radikus zu eng. In Partien mit acht Bots über 12 bis 15 Minuten Spielzeit nahmen Bots das Feld in `bb7` 25 Mal, das in `dmradikus` 8 und 6 Mal.

Hexen II ist nicht mehr überstrahlt: Nur noch 95 von 3276 Texturzuordnungen sind mehr als 1,4-mal so hell wie im Original, vorher rund die Hälfte.

Dazu, auf Bildern geprüft: Himmel in `dm-curse` in allen Ären, Fels statt Rasen in `tkcave` (Hexen II), Boden in `tktemple` und `map01` (Hexen II). Die Treppen in `tktemple` sind in fremden Ären besser, aber weiter streifig.

Keine Map wurde schlechter. In `ctf2` schwankt die Messung bei der Megahealth (2632, 432, -240) von Lauf zu Lauf, auch mit dem alten Stand; das Botnetz ist dort unverändert.

Fehlalarm der ersten Messung: Die „festen“ Startplätze in `tkcave` und `ctf2` verschiebt das Spiel beim Einstieg selbst.

Danach, bei der Prüfung der engen Stellen (Version 41, nur die genannten Maps ändern sich):

| Map | Unerreichbar vorher | nachher | Was falsch umgesetzt war |
|---|---|---|---|
| `map01` | 4 | 0 | Durchgänge, die genau 56 hoch sind, klemmten; betrifft 56 Stellen in den vier Doom-Maps |
| `tkgraveyard`, `tkhivectf` | 5, davon 4 Waffen | 0 | Waffen und Munition lagen auf Flächen, zu denen kein Weg führt |
| `dm-deck17` | 3, davon 1 Waffe | 0 | der Granatwerfer fiel durch das begehbare Gitter in den Abgrund; ebenso Granatwerfer und Railgun in `etbunker` |
| `bb5` | 3 | 0 | durchdringen sich zwei Räume in der Höhe, lief man auf einer unsichtbaren Platte über dem Boden; auch in `bb8` und `e1l1` |
| `dmtundra`, `dmradikus`, `dmelsinore` | nicht vergleichbar | siehe oben | Aufzüge und Türen galten als viel zu groß; der Auslöser des Aufzugs in Tundra reichte durch den ganzen Raum |

## Zu helles Licht in UT99 und Unreal

Version 42. Die Vorderseite des roten Turms in `ctf-face` war fast weiß: Die Engine zeigt Texturen bei vollem Licht doppelt so hell, und der Marmor dort ist schon hell. Das Licht einer Fläche richtet sich jetzt nach der mittleren Helligkeit ihrer Textur, dunkle Flächen bleiben gleich. In UT99 sank die Wand von (254, 254, 193) auf (211, 172, 101). Auf den anderen neun Maps aus UT99 und Unreal ändern sich einzelne helle Flächen, am deutlichsten das Eis in `dmtundra`, die rosa Mauern in `dmradikus` und die Holzkisten in `dm-turbine`; `dm-curse` ist unverändert. Alle zehn sind vorher und nachher angesehen, keine ist zu dunkel.

## Duke-Maps vergrößert

Version 43. Alle vier Maps sind 1,4375-mal so groß, Figur und Augenhöhe bleiben. Ab 1,34 stimmen Höhe und Augen, ab 1,40 passen die vielen 40 hohen Öffnungen, ab 1,46 stimmt die Breite. Von fünf gemessenen Größen blieben bei dieser die wenigsten Gegenstände unerreichbar. Stufen, Sprunghöhe (über schwächere Schwerkraft), Greifweite und die Wege der Bots wachsen mit.

Vorher und nachher, Partien mit acht Bots über rund 16 Minuten Spielzeit:

| Map | Unerreichbar, Original (Waffen) | Unerreichbar, Standard (Waffen) | Ohne Botweg | Kills | Sturztode |
|---|---|---|---|---|---|
| `e1l1` | 24 (11) → 12 (7) | 26 (12) → 15 (9) | 31 → 26 | 490 → 454 | 0 → 0 |
| `e1l7` | 0 → 0 | 4 → 0 | 15 → 15 | 608 → 512 | 0 → 0 |
| `e3l4` | 15 (2) → 9 (1) | 15 (2) → 9 (1) | 27 → 19 | 740 → 647 | 1 → 2 |
| `e3l9` | 0 → 0 | 0 → 0 | 20 → 20 | 764 → 608 | 0 → 0 |

Der Preis: Wege sind 44 % länger, es fallen 7 bis 20 % weniger Kills, und Sprünge dauern auf diesen Maps länger, in jeder Ära. In `e1l1` ist außerdem ein Loch über einer Zwischendecke geschlossen. Maps anderer Spiele ändern sich nicht.

## Offen

- Ohne Weg für Bots: Start (1616, -528, -167) in `undertow`, zwei Aufzüge in `q2ctf2`, zwei Raketenpacks bei (438, -1440, 15) in `dmradikus`, die Megahealth in `bb7`.
- `dm_quarterdeck`: Auf dem Tricorder-Bildschirm fehlt die Textur.
- `ravdm1`: Der Raum mit der Presse ist für Bots eine Falle.
- `e1l7`: Unter den beiden Pressen liegt je ein Medikit, dort sterben Bots regelmäßig (20 bis 46 Mal in 8 Minuten mit acht Bots, auch mit dem alten Stand).
- Ducken fehlt. Seit die Duke-Maps größer sind, betrifft das vor allem `stalkyard`.
- `e1l1` und `e3l4`: Zusammen 21 Gegenstände, davon 8 Waffen, bleiben unerreichbar. Sie liegen auf Dächern und hohen Simsen, im Original vermutlich mit Jetpack.
- `e3l4`: Bei (3328, 3008, -832) bleibt ab und zu ein Bot stehen (in 2 von 4 Partien, 33 und 73 Sekunden).
- `bspc` verschiebt fast senkrechte Flächen beim Berechnen der Botwege ein wenig. Behoben ist das nur für die Duke-Maps, damit die übrigen unverändert bleiben.
- `bb7`: Das Ergebnis des Imports ist von Lauf zu Lauf nicht bytegleich, auch mit dem alten Stand.

