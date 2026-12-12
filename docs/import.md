# How the import works

Bike Race has no level files: it builds each world's levels in code when the world loads (worlds 1-10
from drawing calls, later ones from encoded strings). So `br_import_apks` runs that code:

1. **Read the APK.** An APK is a zip; a `.apks`/`.xapk` bundle is a zip of APKs. The game's compiled
   code is in its `classes*.dex` files.
2. **Run the world loader** in a small Dalvik interpreter: the game's own bytecode, with a minimal Java
   library (lists, maps, strings, boxing, `Math`, `ByteBuffer`, Android's `RectF`). Calls that leave the
   level code for platform services answer with their defaults, as the game does when a service has no
   value: Firebase remote config, any never-started service singleton, and Android calls on objects
   such a service would have held.
3. **Write** each level as a `.brtrack` plus `tracks/index.txt`.
4. **Build every bike** with the game's own code and write `bikes.txt`. The bike code is found by its
   shape, not by its obfuscated names, so this part works with any version of the game and with mods:
   - the bike class is the one whose constructor takes (type enum, 5 floats, position, 2 floats,
     gravity, 2 booleans);
   - which field holds which value is learned by building marker bikes through that constructor;
   - every bike type the enum defines is built through the game's bike factory, festival bikes through
     the class that turns a festival description into a bike;
   - names are the ones the game shows, from its own string table.
5. **Copy the art** (bikes, wheels, track textures) into `bike_assets/` and the launcher icon to
   `thumbnail.png`, for programs that draw the game. The physics does not need them.

`br_import_add_bikes` adds the bikes of another APK (another version, or a mod) to `bikes.txt`: every
bike that looks new (stats, layout or art unlike every bike already listed) is appended as `id@apk`.
Existing bikes are never replaced, so bike numbers already in use stay the same.

`BR_IMPORT_TRACE=1` logs throws and library calls answered with defaults; `BR_BIKE_TRACE=1` logs what
the bike scan found.
