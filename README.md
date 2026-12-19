# openSAMP — Modern GTA: San Andreas & SA-MP 0.3.7 (macOS Metal + WebAssembly)

Native 64-bit **GTA: San Andreas** + **SA-MP 0.3.7-R5** multiplayer client built on [Almamu/sa_modern](https://github.com/Almamu/sa_modern) and [Knogle/libsamp](https://github.com/Knogle/libsamp), featuring native **Apple Silicon Metal**, **Browser WebAssembly (WebGL2)** with progressive HTTP Range streaming, **>30 FPS physics/script fixes**, **Russian localization**, **1:1 native Debug & Cheat Menu**, and **transparent Zstd/Opus asset compression (4.7 GB → 1.7 GB)**.

---

## Key Features

### SA-MP 0.3.7-R5 Native Multiplayer
- **Built-in Server Browser** (`SA-MP MULTIPLAYER` in Main Menu, or `F10` / `/servers` anytime): real SA-MP UDP Query (`'i'` info + `'p'` ping), favorites in `samp_favorites.ini`, `Cmd+V` paste.
- **Living Remote Players**: frame-rate-independent interpolation, GTA:SA locomotion animation blending (`CAnimManager::BlendAnimation`), weapon-in-hand sync, real vehicle driver/passenger seating, Chat Bubbles.
- **Combat & Sync**: `ID_ONFOOT_SYNC`, `ID_INCAR_SYNC`, `ID_PASSENGER_SYNC`, `ID_UNOCCUPIED_SYNC`, `ID_TRAILER_SYNC`, `ID_AIM_SYNC`, `ID_BULLET_SYNC`, `ID_SPECTATOR_SYNC`, `RPC_GiveTakeDamage`, `RPC_GiveActorDamage`.
- **Vehicles**: classic **`G`** passenger entry, smooth vehicle interpolation, sirens, health, colors.
- **Server World**: Pickups, Checkpoints & Race Checkpoints, Map Icons, **Gang Zones** on minimap & pause map, `RemoveBuildingForPlayer`, Actors, Spectate, and background FFmpeg+OpenAL **`PlayAudioStreamForPlayer`**.
- **1:1 SA-MP UI**: Cyrillic CP1251 ↔ UTF-8 CoreText rendering with `{RRGGBB}` colors, clickable **TextDraws** (`SelectTextDraw`), all 6 Dialog styles, clickable Class Selection (`<<` `SPAWN` `>>`), `F6`/`T` chat, `F7` chat visibility, **real `F8` PNG screenshots** (`screens/sa-mp-XXX.png`), `TAB` scoreboard, `F5` netstats, `/save`, `/rcon`, `/fontsize`, `/pagesize`, `/timestamp`, `/dl`.

### Modern Engine & Platform Enhancements
- **macOS Apple Silicon (`arm64`) Metal** + **Dynamic Window/HiDPI Resolution** + `Render Scale 50%–200%` + Hor+ circular radar & compact HD/4K/8K HUD.
- **Browser WebAssembly (`wasm32` + WebGL2)**: progressive 2-tier HTTP Range streaming (`web/server.mjs`) — starts gameplay in seconds from ~38.7 MB core while `.img` archives stream on demand.
- **>30 FPS Fixes (`30 / 60 / 120 / 144 / 240 / Unlimited`)**: `WAIT 0` classic 30 Hz script floor, frame-rate-independent swimming dive decay, explosion light timing, configurable frame-pacer.
- **1:1 Native GTA:SA Debug & Cheat Menu (`F9` / `Ctrl+M` / `Cmd+M` / `Insert`)**: zero ImGui — authentic GTA:SA styling with all 8 `reVC` categories + all 92 GTA:SA cheats.
- **Full Russian Localization**: HD 1024×1024 CP1251 Cyrillic font atlases (`tools/opensamp/gen_ru_fonts.py`) + `RUSSIAN.GXT` (`tools/opensamp/build_russian_gxt.py`).
- **4.7 GB → 1.7 GB Compact Mode**: transparent on-the-fly **`ZIMG`** (seekable Zstd-15 lossless `.img`) + **`ZSFX`** (seekable Opus 16–28 kbps SFX) streaming in `cdstream_linux.cpp` + native `libvorbisenc` stream re-encoder (`tools/opensamp/pack_compact.py` & `reencode_streams.c`).

---

## Quick Start

### 1. macOS (Apple Silicon Metal + SA-MP 0.3.7)
```bash
# Prerequisites (Homebrew)
brew install cmake ninja sdl2 openal-soft ffmpeg libvorbis libogg zstd opus shaderc spirv-cross

# Clone libsamp next to openSAMP and apply macOS compat patch
git clone --recursive https://github.com/Knogle/libsamp.git ../libsamp
git -C ../libsamp apply ../openSAMP/port/linux/samp/libsamp_patches/libsamp_macos_compat.patch
cp port/linux/samp/libsamp_patches/samp_037_authtable.h ../libsamp/reimpl/src/net/

# Configure & Build
cmake -S port/linux -B build/macos -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo -DGTASA_PORT_SAMP=ON
cmake --build build/macos -j8

# Run (point --data to your GTA:SA PC 1.0 or Compact assets folder)
GTASA_PORT_WINDOWED=1 ./build/macos/gtasa-pc.app/Contents/MacOS/gtasa-pc --data /path/to/GTA_SA_1.0
```

### 2. Browser (WebAssembly + WebGL2 Progressive Streaming)
```bash
emcmake cmake -S port/linux -B build/web -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo
cmake --build build/web -j8
PORT=8080 node web/server.mjs
# Open http://localhost:8080
```

### 3. Compress Game Assets (`4.7 GB → 1.7 GB`)
```bash
python3 tools/opensamp/pack_compact.py --src /path/to/GTA_SA_1.0 --dst /path/to/GTA_SA_Compact
clang -O3 -pthread -I/opt/homebrew/include -L/opt/homebrew/lib -lvorbisfile -lvorbisenc -lvorbis -logg \
  tools/opensamp/reencode_streams.c -o /tmp/reencode_streams
/tmp/reencode_streams /path/to/GTA_SA_1.0 /path/to/GTA_SA_Compact -0.1
```

---

## Credits
- **[Almamu/sa_modern](https://github.com/Almamu/sa_modern)** — decompiled GTA: San Andreas PC engine & cross-platform port.
- **[Knogle/libsamp](https://github.com/Knogle/libsamp)** — open-source SA-MP 0.3.7-R5 RakNet protocol stack.
