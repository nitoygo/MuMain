# Map data

What a map does besides its terrain is moving into data, step by step
([maps design](superpowers/specs/2026-11-01-data-driven-maps-design.md)).
So far: the map table (names and files folders) and the sounds of map
objects; the light mood of the maps has its own page
([light-mood.md](light-mood.md)), and so has the warp list of the M window,
`Data/Maps/Warps.json` ([warp-list.md](warp-list.md)).

## Map table

`Data/Maps/Maps.json` holds what identifies a map, by the numbers the server
sends: its name, shown on the map-name banner, the party window, the chat
commands and the names of the editor's map picker, the folder its files load
from, how many object types it has and which ExtTile textures it loads. One
entry names every map that shares them, as the rounds of an event do.

```json
{
  "formatVersion": 1,
  "maps": [
    {"maps": [0], "name": {"en": "Lorencia", "de": "Lorencia", "ja": "ロレンシア"}},
    {"maps": [11, 12, 13, 14, 15, 16, 17, 52], "name": {"en": "Blood Castle", "de": "Blutburg"}, "filesFolder": 12}
  ]
}
```

| Field | Value |
|---|---|
| `maps` | The server map numbers, 0 to 255; each in one entry only. |
| `name` | The name per UI language (the language codes of `src/Localization`); English is required, a language without its own name shows the English one. |
| `filesFolder` | n of `Data/World<n>` and `Data/Object<n>`, 1 to 255. Left out: each map's number + 1. All rounds of an event share one folder: Blood Castle 12, Chaos Castle 19, Kalima 25, Illusion Temple 47, Devil Square 10. |
| `objectTypes` | How many object types the maps load, `Object1.bmd` on, 1 to 256 (the model slots for map objects). Left out: 160, the classic maps' count. An object of the map's `.obj` file whose type is at or past it is left out, with one warning per file in the log naming its types. |
| `extTiles` | How many `ExtTileNN.jpg` of `Data/World<n>` the maps load, 0 to 84. Left out: 16, the classic maps' count. |
| `tileLayout` | Where the tile textures go: `classic` (left out; `ExtTile01.jpg` on is tile 14 on) or `alphaTileFirst` (`AlphaTile01.Tga` is tile 14, `ExtTile01.jpg` on is tile 15 on, and each `ExtTileNN.tga` is the grass of its tile). |

A terrain tile id selects one of 99 tile textures (0 to 98) and the grass of a
cell the grass texture of the same id; a cell whose tile id is 99 or higher
draws no grass.

A map without an entry is "Unknown map" and loads from the folder of its
number + 1. The login and character scenes (54, 55, 73, 74, 77, 78) have no
entry.

The file is read at start, before the object sounds; a fatal problem stops
the game with a message. Fatal: a value of the wrong form (the problem names
the entry and field, e.g. `maps[3].filesFolder`), a map number out of range
or in two entries, an entry without maps or without an English name, a files
folder, object type or ExtTile count out of range, an unknown tile layout. A
warning: unknown fields. Data Checks lists them under **Maps**, and also warns
about a files folder without its `Data/World<n>` in the client folder (the
map has no terrain); the game doesn't check that at start, as a web client
gets a map's folder with the map. No tool edits the
file yet, and the rows of the editor's map picker (which maps, which belong to
one event) are still code.

## Object sounds

`Data/Maps/ObjectSounds.json` says which object types of which maps play a
sound while they are drawn: the Kalima waterfalls play their water sound;
Kanturu Ruins' objects play their wheel, waterfall, electric and plant
sounds, Kanturu Relics' their gear and incubator sounds, and both maps their
hum.

```json
{
  "formatVersion": 1,
  "objectSounds": [
    {"maps": [24, 25, 26, 27, 28, 29, 36], "objects": [37, 38], "sound": {"file": "Data/Sound/aKalimaWaterFall.wav", "channels": 3}, "plays": "whileInView"}
  ]
}
```

| Field | Value |
|---|---|
| `maps` | The maps, by the number the server sends; `{"map": 9, "stage": 2}` names one stage of a map (Devil Square). Maps with the same objects share one entry, as Kalima 1-7 do. |
| `objects` | The object types of those maps, 0 to 255: the numbers of the models in the map's `Data/Object<n>` folder, as the Map Editor's Objects tab lists them. Left out: **any object** of the maps (a map-wide sound, see below). |
| `sound.file` | The sound file below the client folder. It gets a number when the map loads it; no `SOUND_*` id is needed. |
| `sound.channels` | 1 to 4, default 1: how many copies of the sound can play at once. |
| `plays` | `whileInView` (the default and the only one so far). |

**While in view** plays a sound the way the original client did: every
frame an object of the type is drawn (it is on screen), a channel of the
sound that has ended starts again and a playing one is left alone. With 3
channels, up to three copies run, a frame or two apart. When the objects
leave the screen, nothing new starts and the copies play to their end. A
copy starts at full volume within 3 tiles of the hero and quieter the
farther the nearest object of its sound drawn that frame is, down to a
quarter at 15 tiles (a test of how it feels; the original played at full
volume at any distance).

An entry without `objects` plays while any object of its maps is drawn, at
full volume and asked for once a frame: the hum of a whole map, which Kanturu
Ruins and Kanturu Relics played from every object they moved (maps design,
Q-MP8):

```json
{"maps": [37], "sound": {"file": "Data/Sound/w37/kan_ruin_global.wav"}, "plays": "whileInView"}
```

The map loads the sounds of its entries when it loads (after its own
sounds). The file is read at start; a fatal problem stops the game with a
message, as the other data files do.

### Problems

Fatal: a value of the wrong form (the problem names the entry and field,
e.g. `objectSounds[0].sound.channels`), an entry without maps, an empty
list of object types, an object type out of range or twice, a file that is not a path below
the client folder, channels out of range, a `plays` other than
`whileInView`, and an object type that two entries name on one map (which
would play?). A warning: a file that is not in the client folder (the sound
stays silent) and unknown fields.

## Editing (MuEditor)

The Map Editor's **Sounds** tab (its last tab) edits the object sounds of the
map the game shows. It lists the entries that name the map (objects, file,
channels, plays, maps); a click selects one. **Add a sound to an object
type** adds an entry for the map. The selected entry's fields:

- **Objects**: **Any object** (a map-wide sound) or **Types**: the types,
  each with a button that removes it; **Add a type**
  lists the map's object models; **Pick an object in the world** takes the
  type of the next object you click in the world (the hovered object is
  outlined, as in the Objects tab).
- **File** with **Play**, **Channels**, **Plays** and **Maps** (the map
  picker of the monster tools).
- **Remove** removes the entry.

Changes play at once. **Save** writes the file after its checks (a fatal
problem keeps the file as it was and says why); **Revert** reads it again.
"Not saved yet" shows while the tab has changes the file lacks. Data Checks
lists the problems under **Map sounds**; a click opens the Map Editor.
