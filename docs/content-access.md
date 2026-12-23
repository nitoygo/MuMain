# Content access

The game reads its content through one layer, `src/source/Core/Content`, instead of opening files
itself. On desktop the content is the client folder, as before. A port serves it from somewhere
else (an Android APK, a browser's downloads) without changing any code that reads it.

## What content is

Content is everything the game ships and only reads:

- `Data/`: tables, models, textures, sounds, maps, UI themes;
- `fonts/`;
- `shaders/`;
- the window icon.

These are not content and stay on the file system:

- `config.ini`, logs, screenshots, macros: per-user files in the user folder
  ([where settings and logs live](build/README.md#where-settings-and-logs-live));
- the shop's download cache, still under `Data/`;
- what the editor and the developer tools save.

## Paths

Content is named by a logical path, `Content::Path`:

- relative to the content root, with `/` between folders, as in `Data/Items/Items.json`;
- `\` is accepted and becomes `/`; `.` parts and doubled separators are dropped;
- an absolute path, or one with `..`, is not content.

A lookup ignores case on every platform. `data/items/items.json` finds `Data/Items/Items.json` on
Windows, Linux and in an APK alike.

- If the path exists as written, that file is read.
- Otherwise each folder is listed once and the name is matched ignoring case.
- If two names in a folder differ only in case, the first in sort order is read, and the log
  says so once.

## Reading

```cpp
#include "Core/Content/ContentStore.h"

std::string error;
if (const auto bytes = Content::ReadAll(*Content::Path::From("Data/Items/Items.json"), &error))
{
    // the whole file
}
else
{
    // error is "Data/Items/Items.json: not found"
}
```

The layer has these calls:

- `ReadAll(path)`: the whole file. Reads are whole files and synchronous; a reader parses the
  bytes it gets.
- `Exists(path)`: true for a file (not a folder).
- `OpenIO(path)`: an `SDL_IOStream` over the file's bytes, for code that reads piece by piece
  (`DataFileIO::ReadExact`, `SDL_ReadIO`) or a library that takes a stream.
- `List(folder)`: what a folder holds, sorted. An empty folder name is the root.

Code that takes a path from its caller, where tests and the editor pass absolute paths, uses the
`std::filesystem::path` forms instead:

- `ReadFile`, `Probe` (a file, a folder, nothing, or a disk path it can't check), `ListFolder`;
- a relative path is content;
- an absolute path, or one that leaves the content, is read from disk.

`Data::ReadTextFile` reads this way and drops a UTF-8 byte order mark. Every JSON data table is
read through it.

The UI themes read this way too:

- RmlUi opens its documents, stylesheets, templates and fonts through `ThemeFileInterface`, which
  serves each file from its `ReadFile` bytes;
- `theme.ini` and `tokens.ini` are parsed from their bytes;
- the theme list is a `ListFolder` of `Data/Interface/RmlUi/themes`.

A theme's own files are named by relative paths, so they are content. A font the theme names by an
absolute path (a system font) is read from disk.

Reads are safe from any thread, such as the texture decode workers. `Open` and `Close` are not
thread-safe, and run only while nothing reads.

## Writing

Writes stay on the file system. After writing into the content folder, call
`Content::Refresh()` so that later lookups list that folder again and find the new file in any
case. `Data::WriteTextFile(s)` and the look files already call it. A relative path written with
`Data::WriteTextFile(s)` is content, saved to the save layer (see Saving under Mounts).

## Where the content comes from

At startup, `StartClient` (`Winmain.cpp`) opens SDL's title storage at the client folder and hands
it to `Content::Open`. The error report then names the folder in its `> Content:` line.

- On desktop, the client folder is the executable's folder.
- On Android, SDL's title storage reads the APK's assets.
- A port with another source passes its own storage: `SDL_OpenStorage` with an
  `SDL_StorageInterface` that implements `ready`, `enumerate`, `info` and `read_file`. Nothing
  else in the game changes.

### Mounts

Content is one tree with mounts over it, as a virtual file system keeps its search path. A mount
(`Content::Mount`) is a folder of the content whose files are read in place of the content's own
below a mount point: `{"Override", ""}` covers the whole content, so `Override/Data/Player/player.glb`
is read for `Data/Player/player.glb`; `{"Data/TexturePacks/hd", "Data"}` covers `Data`.

- Mounts are read in order, the first one first; a file a mount lacks comes from the next, then
  from the content itself. A mount holds only what it changes or adds.
- Names match in any case on either side.
- `List` gives the files of every mount once, the first one's spelling winning.
- A mount can't take a file away.
- `Content::Stack(path)` names every copy of a file, the one read first first, and
  `Content::ReadStored` reads one of them exactly. The texture loader uses them to fall back to the
  next copy when one does not decode.
- A read is recorded (the file lists, the content audit) under the path the file is stored at, the
  mount's folder included, so a port ships `Override/...` like any other file.

At startup, once `config.ini` is read, the game mounts, in this order:

1. the texture pack the player chose in the options (`Data/TexturePacks/<name>` at `Data`);
2. the client's mounts, `[Content] Mounts` in `config.ini`: entries separated by `,`, each
   `folder` (over the whole content) or `folder@at`. The default is `Override`. The game reads
   this setting and never writes it back.

The error report names them in its `> Content mounts:` line.

`Override` is where a fork or a mod puts the files it changes, laid out like the client folder,
leaving the shipped ones as they are, so a newer client brings no conflicts in them. When a shipped
file changes, its override still wins; whoever keeps the override remakes it from the new file.
`src/bin/Override/Bases.json` records the git blob hash of each shipped file an override replaces, and
the static check `tests/check_override_bases.py` fails when one of them changed, is gone, or is not
recorded. After remaking the override, `python tests/check_override_bases.py . --update` records the
new hashes. A file only the override has needs no record. A client without an `Override` folder
passes.

#### Tables

A data table that `Data/Tables.json` names is not replaced whole: every copy of it, the shipped one
and each mount's, is merged by key, so a mount's copy holds only the entries it adds or changes,
in the table's own format.

- Each entry of `Tables.json` gives the files (a `*` stands for any part of one name), the array
  that holds the table's entries and the field that tells them apart: `{"files":
  "Data/Items/Group*.json", "entries": "items", "key": "number"}`.
- The copies merge from the shipped one up to the mount read first. An entry replaces the one
  below it with the same key, whole, in its place; an entry with a new key is added after the
  others. Any other top-level field takes the highest copy's value.
- A copy that does not parse, has no entries array or another `formatVersion`, and an entry without
  its key, are left out with a warning in the log.
- `Tables.json` is a table of `tables` by `files` itself, so a mount can add tables to it.
- `Data::ReadTextFile` merges the tables, so every reader gets them without a change of its own;
  `Data::ReadTableFile` (`Data/DataHandler/TableFile.h`) does it for a given layout.
- A shipped table that is checked against the format its writer produces is read as stored, without
  a mount's copy (`LoadItemDataDirectory` with an absolute path); tests that check what the game
  reads use `tests/data/ShippedContent.h`.

For a table, `Bases.json` records the hash of each shipped entry the override replaces, by key.
Shipped entries it leaves alone can change freely; the check fails when a replaced one changes or
goes, or when the shipped table gets an entry with a key the override already uses, which the
override would hide.

#### Saving

The editors save content to one layer, `[Content] SaveTo` in `config.ini`: a mount's folder, such
as `Override` for a fork or a mod, or empty (the default) for the game's own files. The layer's
copy holds only what the copies under it lack (`Data::PlanContentSave`,
`Data/DataHandler/ContentSave.h`):

- A table keeps the entries that are new or differ from the merged copies under it, laid out as its
  writer lays out the whole file. A copy that would hold nothing new is removed.
- Any other file is written whole, or not at all (an existing copy removed) when the copy under it
  has the same text.
- A save is refused, and nothing is written, when a copy over the save layer would hide it, when it
  leaves out an entry a copy under it has (a copy adds and replaces entries; it can't take one
  away), or when part of a table is to be written and its writer gives no layout for a part.

`Data::WriteTextFile(s)` and the item editor's save go through it. A writer of a table passes a
`Data::LayOutJson` (`LayOutItemGroupJson`, `LayOutItemModelJson`) so a part keeps its format.

Content starts with `DefaultMounts()` (`Override`), so tests and tools read through the same
mounts as the game unless they set others.

If nothing is opened (some tests and tools), content is read relative to the working directory.
Names still match in any case there, but a folder is listed again on every lookup that misses,
because a test may have changed the working directory.

## Tests

`tests/core/ContentMemoryStorage.h` is such a storage: over files held in memory, or over a
folder whose files it reads only when the game asks for one.

- `ClientDataScope` uses it when `MU_TEST_CONTENT=storage` is set: the scope then reads the shipped
  client data through it, with each file's bytes read only when asked for.
- The scope then leaves the working directory where it is, so a loader that goes around the layer
  finds nothing and fails that run.
- CTest runs each case of `monster_data_tests` and `test_item_database_files` both ways. The
  second entry of a case starts with `content storage: `.

## The check

The `content_io_goes_through_the_content_layer` test (`tests/check_content_io.py`) looks for code
in `src/source` that opens, probes or lists files itself:

- `fopen`, `ifstream`, and `.open(` on a stream;
- `std::filesystem` probes and listings;
- the Win32 file calls `CreateFile`, `FindFirstFile`, `GetFileAttributes`;
- `SDL_IOFromFile`, `SDL_LoadFile`, `SDL_LoadPNG`;
- `TTF_OpenFont`, `cgltf_parse_file`, the miniaudio file loaders.

`tests/check_content_io_baseline.txt` lists the calls that stay on disk. Each line is a file, a
kind of call, how many it may have, and why they stay:

- the platform shims, the Win32 and CRT file calls themselves;
- per-user files: settings, macros, the shop's download cache;
- system information, such as `/etc/os-release`;
- what the editor and the savers write, and the editor's imports.

A line without a reason is a call still to move. The check lists it as `still to move:` and
passes. When every call is on the layer or has its reason, the check prints nothing.

- A new call fails the check.
- A file that lost calls also fails it until the baseline is lowered with
  `python tests/check_content_io.py . --update`. The update keeps the reason of each line that
  remains; a new line gets none.

## Per-map file lists

`src/bin/Data/Maps/Files` says which content files each part of the game needs, so a port can ship,
preload or download one map's data on its own:

- `Shared.json`: what start-up, the login scene and character selection read, plus the folders
  shipped whole (`Data/Interface`, `Data/Local`, `Data/Render`, `fonts`) and the images the
  interface documents name outside their folder. Every player, item and skill model loads at
  start-up, so other players' equipment and dropped items are here, with the player bodies of both
  player-model choices (the option applies at the next start) and the dragons an event sends over
  any map.
- `Map<n>.json`, by the map number the server sends: what entering the map reads beyond the shared
  files, in each of its event states (castle siege, Crywolf, Kanturu, Raklion), with the monsters
  and NPCs the server spawns there. Lists may overlap; a file read from another map's folder at
  start-up (`Object31/flag.png`) is only in the shared list.
- `Monsters.json`, by monster number: what one monster or NPC reads beyond the shared files. A
  server can spawn any monster on any map (invasions, events, summons, transformation rings, GM
  commands), so a port fetches the monster's files when the spawn arrives if the map did not bring
  them. At start-up the game checks `Data/Monsters/Models.json` against the content and gives a
  model whose file is missing no body; a client that adds monster files later has to run that check
  again.

Paths are the files' stored names, as `Content::List` gives them.

### How they are made

`map_file_lists_tests` (`tests/monsters/test_map_file_lists.cpp`) runs the game's own loaders on the
shipped client folder, without a window or a server, through a `ContentMemoryStorage` that names
every file read. Each map and monster starts from the state right after start-up, as a port that
enters it first would. The test fails when the lists in the repository differ from what it recorded.

Every server map whose world folder has a terrain and a height map gets a list; the login and
character scenes' worlds are not maps and are left out. The maps' spawns come from
`tools/MapFileLists/openmu-spawns.json`, which `python tools/MapFileLists/export_openmu_spawns.py`
writes from an initialized OpenMU database (with `PGHOST`, `PGPORT`, `PGUSER`, `PGPASSWORD`).
Another server can export its own spawns in the same format.

The run has no frames, so what the game opens only while it plays a map is named in the test:
`FrameModels` (Kalima's Bahamut), and the event dragons are opened in the shared phase.

To rewrite the lists, build `map_file_lists_tests` and run it with `MU_WRITE_MAP_FILE_LISTS=1`.
Rerun it, and commit the lists, after:

- a loader reads another file, or content files are added, renamed or removed;
- a new map, a new event state that loads other files (add it to `MapStates`), or a model the
  game opens while it plays a map (add it to `FrameModels`);
- a new monster or NPC in `Data/Monsters/Monsters.json`;
- a new spawn export, when OpenMU's spawns changed. CI has no OpenMU database, so it cannot tell
  that the spawn file is old; a stale one only makes a port fetch a monster later.

The run uses the English language files; the other languages ship whole in `Data/Local`. Sounds
(`Data/Sound`) and music (`Data/Music`) are not in the repository, so no list names them: a port
that has them ships both folders with the shared files. The same holds for an installed texture
pack (`Data/TexturePacks`).

### Checking the lists while the game plays

The test above records what a run without frames opens. A load that happens only while the game plays (per-frame
code, effects, server-triggered events) is not in it, and nothing else notices one that is missing from the lists.
The audit mode does, on any platform and in any playtest:

- start the client with `MU_CONTENT_LISTS=audit`;
- each content read that finds its file is checked against `Shared.json`, the list of the map the server last sent
  (`Map<n>.json`) and the lists of the monsters spawned so far (`Monsters.json`);
- a read outside them logs one line, once per file (the log is the one in
  [where settings and logs live](build/README.md#where-settings-and-logs-live)):
  `Content audit: <file> is read outside the file lists on map <n>` (`(no map yet)` before the first map);
- a name that is not a file, such as a path the game tries before another, is not a read of content and logs
  nothing;
- the lists themselves, `Data/Sound`, `Data/Music`, `Data/TexturePacks` and `shaders` are not checked: the
  repository does not hold the first three's contents, so a port ships them whole;
- without the variable no list is loaded and a read costs one flag check.

For a reported file, record how the game reaches it in the generator test (`FrameModels`, a `MapStates` entry, a
phase of the shared run) and rewrite the lists as described above.

## Packs that arrive after start-up

A target that cannot hold every file at start-up (a browser's downloads, an app store's asset packs) plugs a pack source
into `Content::SetPackSource`. The game asks it by pack name (`Content::RequestPack`) and the source answers ready,
pending or failed. Where there is no source, every pack is ready.

- `map<n>`: a map's files, as `Data/Maps/Files/Map<n>.json` lists them. A map change asks for it and waits (the old
  map stays on screen) before its first load step. A failed pack drops the map change.
- `monster<n>`: one monster's or NPC's files, as `Data/Maps/Files/Monsters.json` lists them under its number. A server
  can spawn any monster on any map, so `CreateMonster` asks for the pack at each spawn; the source answers ready for a
  pack it already has, such as the monsters of the map's own pack.
  - While the pack is pending the monster stands in as a Bull Fighter's body, with its name, and the frame's pump
    (`RemakeMonstersWhoseFilesArrived`) makes it again, in place and at the tile it stands on, once the pack is ready.
    What the server sent for it in between, such as its life and buffs, is not kept: only the spawn is.
  - A failed pack is logged once per monster and the monster is made as usual, which gives the unknown monsters' look
    to a model whose file is missing.
  - A session that is torn down drops the waiting monsters.
