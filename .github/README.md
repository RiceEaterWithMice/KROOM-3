<img src="logo.png">

                                      "don't worry, you'll get your product"
                                                                            - Bertruger

# KROOM-3 BFG Edition

KROOM-3 is a fork of the [RBDOOM-3-BFG](https://github.com/RobertBeckebans/RBDOOM-3-BFG) v1.3.0 source port. It aims to modernize DOOM 3 BFG while keeping the look of the game, and to give modders more flexibility.

* Renderer: Improved OpenGL Render.
* Platform:  SDL2 backend for Windows and Linux.
* Built-in wxWidgets based tools (GUI editor, material editor, script debugger, ect).
* Game code is built as a separate library (`BUILD_GAME_DLL`, on by default).

## Download

Nightly builds are published on the **Releases** page of this repository as a pre-release named `nightly-YYYY-MM-DD`:

| Archive                                                 | Platform       |
| ------------------------------------------------------- | -------------- |
| `Kroom3BFG-linux-x86_64-<level>-<date>-<commit>.tar.gz` | Linux x86_64   |
| `Kroom3BFG-windows-x64-<level>-<date>-<commit>.zip`     | Windows 64-bit |
| `Kroom3BFG-windows-x86-<level>-<date>-<commit>.zip`     | Windows 32-bit |

`<level>` is the x86 instruction set level the engine was compiled for: `sse2`, `sse3`, `sse41`, `avx` or `avx2`.
**Use `sse2` if you are unsure!** 

There is only ever one nightly: it is replaced by the next one, and the old release and its tag are deleted. Do not link to a nightly release or tag, they disappear.

The archives contain the engine, the renderer modules, the game library, the `platform` folder and the licenses. They do **not** contain any of the Doom 3 BFG Edition game data.

## Running

KROOM-3 needs the `base` folder of your own copy of DOOM 3 BFG Edition (Steam App ID 208200 if you want to use DepothDownloader, I wouldn't judge you :P).

* Put the engine and your `base` folder in the same directory, so the layout is `Kroom3BFG(.exe)`, `base/` (game data + the game library) and `platform/`. On Windows the Steam installation is used as a fallback if no `base` folder is found next to the executable.
* Otherwise point the engine at the folder that contains `base` with `+set fs_basepath <folder>` on the command line. `+set fs_game <name>` selects a mod.
* The renderer modules (`ref_neo_*.dll`) must be next to the executable, they are not part of `base` so don't move those around!

### Renderer modules

In KROOM 3: BFG the engine no longer contain the renderer. Intead we reverted back to the Quake 3 Design where the renderer is a module that is loaded at startup, which one is picked by the `r_renderer` cvar, currently we only have the opengl render, but in case if a third-party render its made keep in mind that:

* You can select it with `+set r_renderer opengl` on the command line, or with `seta r_renderer "opengl"` in the config file. Needs a restart.
* If the requested module is missing or fails to load the engine falls back to the OpenGL module, and stops with an error when that one is missing too.

## Building

The build is CMake based (CMake 3.20 or newer). The first configure needs an internet connection: the dependencies that are not found on the system are downloaded and built with CMake's FetchContent. Pass `-DUSE_SYSTEM_LIBS=ON` to require system packages instead of downloading them.

The executable and the renderer modules are written to `bin/x86_64/` (`bin/x86/` for 32-bit) in the root of the repository and the game library to the `base/` folder inside of it. Run the engine from there, or copy `platform/` next to it. Keep the renderer modules in the same folder as the executable.

### Windows 10/11

* Install Visual Studio either 2019, 2022 or 2026 with the *Desktop development with C++* workload.
* Run **cmake_msvc.cmd** from the root of the repository. It detects the newest Visual Studio and the host architecture (x64 or x86), creates `build\msvc<year>-<arch>\` and generates the solution there. Any extra arguments are passed to CMake, for example `cmake_msvc.cmd -DTOOLS=OFF`.
* Open the solution and build, or run `cmake --build build\msvc2022-x64 --config Release`.
* SDL2, SDL2_image, OpenAL Soft and wxWidgets are downloaded and compiled by the first build, which takes a while.

### Windows 7/8/8.1 (untested)

* Install Visual Studio 2019.
* [Download and install the DirectX SDK June 2010](https://www.microsoft.com/en-us/download/details.aspx?id=6812).
* Run **cmake_msvc.cmd** as above.

### Linux (Debian / Ubuntu)

Tested on Ubuntu 24.04 with GCC 13, Clang 18 and wxWidgets 3.2.

* Install the requirements:
  
  ```
  sudo apt-get install -y build-essential clang cmake ninja-build pkgconf nasm \
    libsdl2-dev libsdl2-image-dev libopenal-dev \
    libgl1-mesa-dev libwxgtk3.2-dev \
    libzstd-dev zlib1g-dev libx11-dev libxext-dev
  ```

* From the **root of the repository** run:
  
  ```
  chmod +x cmake_linux.sh
  ./cmake_linux.sh <gcc|clang|clang-libc++> <debug|release|reldeb>
  ```
  
  for example `./cmake_linux.sh gcc release`. This configures `build/<compiler>/<type>/` with Ninja.

* Build it:
  
  ```
  cmake --build build/gcc/release
  ```

Without the script:

```
cmake -S neo -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

wxWidgets is required on Linux even with `-DTOOLS=OFF`.

### CMake options

| Option                                | Default | Description                                                                                                      |
| ------------------------------------- | ------- | ---------------------------------------------------------------------------------------------------------------- |
| `TOOLS`                               | ON      | Compile the built-in wxWidgets tools                                                                             |
| `BUILD_GAME_DLL`                      | ON      | Build the game as a separate library instead of embedding it in the executable                                   |
| `USE_PRECOMPILED_HEADERS`             | ON      | Precompiled headers. Turn this off when using a compiler cache (ccache, sccache)                                 |
| `USE_SYSTEM_LIBS`                     | OFF     | Require system installed libraries instead of fetching them                                                      |
| `USE_STEAMWORKS`                      | OFF     | Steamworks integration (`STEAM_APP_ID`, default 208200)                                                          |
| `BUILD_RENDERER_OPENGL`               | ON      | Build the OpenGL renderer module (`ref_neo_opengl`)                                                              |
| `FFMPEG`                              | OFF     | Use FFmpeg to play more video formats                                                                            |
| `ONATIVE` | OFF     | Optimize for the host CPU (`-march=native`, overrides `SIMD_LEVEL`)                                              |
| `SIMD_LEVEL`                          | `sse2`  | x86 instruction set level the whole engine is compiled for: `sse2`, `sse3`, `sse4.1` (or `sse41`), `avx`, `avx2` |
| `REPRODUCIBLE_BUILD`                  | OFF     | Replace `__DATE__` and `__TIME__` with fixed values                                                              |
| `COMPILE_COMMANDS`                    | OFF     | Generate `compile_commands.json`                                                                                 |
| `FORCE_COLOR_OUTPUT`                  | OFF     | ANSI colored compiler output (GCC/Clang)                                                                         |

## Prey port (engine side)

The engine carries the engine-side changes Prey (2006) needs, adapted from the [Prey2006](https://github.com/RiceEaterWithMice/Prey2006) reconstruction (dhewm3 based). They are always built and are content neutral, Doom 3 BFG content keeps working. The game side lives in [KROOM-3-GameSDK](https://github.com/RiceEaterWithMice/KROOM-3-GameSDK), branch `port/prey2006`. Prey-specific code is marked `HUMANHEAD`.

### Licensing

* The engine is GPLv3 as above.
* Some files are derived from the Prey SDK and carry the **Prey SDK EULA** in their header (`idlib/math/prey_math.*`, `prey_interpolate.h`, `containers/PreyStack.h`, parts of the decls). That license is not the GPL. Check it before redistributing binaries.
* The Prey GUI windows (`buttonDef`, `superWindowDef`, `tabContainerDef`, `tabDef`, `BackgroundImage`) come from Prey2006 (contributions by Zhao and others, GPLv3 headers). The widescreen anchors (`anchor`, `anchorTo`, `anchorFactor`, `gui_hudAdjustAspect`) follow the CstDoom3 / dhewm3 implementation (fva, DG, GPLv3) as used in Prey2006.
* The `.beam` decl format follows Karin's [idTech4A++](https://github.com/glKarin/com.n0n3m4.diii4a) (GPLv3). `Model_hhBeam.cpp` and `RenderWorld_gameportals.cpp` are written for this engine and not copied from it.

### Layout decisions that differ from Prey

| Area | Decision |
| --- | --- |
| Contents | Prey layout engine-wide (bits 16-27). `AREAPORTAL` / `NOCSG` move to bits 18 / 19. Binary collision cache version bumped (`1.00-prey1`). |
| Surface types | Widened to 5 bits. Doom 3 types 0-15 unchanged, Prey types at 16-22, `SURF_*` flags shifted up one bit. |
| Material flags | Prey's `MF_USESDISTANCE`, `MF_LIGHT_WHOLE_MESH`, `MF_SKIPCLIP`, `MF_UNLIT` use bits 12-15 (7-10 are BFG LOD flags). |
| Shader parms | 8 vertex parms map to `rpUser0-7`, 8 fragment parms to `rpUser8-15`. `MAX_ENTITY_SHADER_PARMS` is 13, so **savegames are not compatible** with stock KROOM-3. |
| Decls | `DECL_BEAM` is appended after `DECL_ATMOS`, d3xp numbering is unchanged. |
| `idVec3` | Prey's implicit `idVec3( int )` is the static `idVec3::FromDirectionMask( int )`. |
| usercmd | `buttons` is 16 bit, `BUTTON_ATTACK_ALT` (`_attackalt`) is bit 8. d3xp saves only the low byte. |
| Portals | `PS_BLOCK_SOUND` is bit 16 (bit 8 is `PS_BLOCK_HAZARD`), five portal attributes. Game portals are one way and connectivity only. |
| Sound | `SSF_VOICEAMPLITUDE/OMNI_WHEN_CLOSE/NOREVERB/NOPORTALFLOW` are bits 12-15, five sound classes. |
| Game API | `GAME_API_VERSION` 10, adds `idGame::PlayerIsDeathwalking`. |
| Render world | `idRenderWorld::GetGamePortal( area, n )` returns the n-th game portal leaving an area (winding, blocking bits, destination area in `areas[1]`). `guiPoint_t::frac` is the trace fraction of a gui hit. `DEFORMTYPE_*` and `SHADERPARM_MD5_SKINSCALE` are shared with the game. |
| Render model | `idRenderModel::IntersectBounds( bounds, time )` is a virtual with an empty default (used by liquid models). |
| usercmd | `usercmd_t::upmove` exists for the game, it is not synchronized. The game derives it from `BUTTON_JUMP` / `BUTTON_CROUCH`. |
| GUI | Windows can have `anchor` / `anchorTo` / `anchorFactor` (pin a 4:3 window to a screen corner or edge), `onTabActivate` is a new script event, `idWindow::SetVisible` applies to children. Window state saved by the gui has new fields, old gui save data is not compatible. |
| idlib | `idBitMsg::Init/ReadInt/WriteInt/GetData` and `idMath::FtoiFast` are thin compatibility inlines for Prey code. |

### Not done yet

* Spirit-walk reverb is a hand-set EFX preset (`DIZZY`) unless the efx file has an effect named `spiritwalk`; the voice ducker fades `SOUNDCLASS_VOICEDUCKER` by `s_voiceDuckDB` (class meaning inferred from the name). The local ref sound (`StopShaderDirectly`, `Get/SetLocalRefSoundVolume`, `FadeLocalRefSound`, `LocalRefSoundIsPlaying`) works on the world's local emitter, the meaning is inferred. The reverb area/name tables (`GetReverbName`, `GetNumAreas`, `GetReverb`, `SetReverb`) stay empty: BFG picks efx by listener location name, and the game never calls them.
* Deathwalk append: only the first `_area*` model of the deathwalk `.proc` is appended (extra areas are dropped with a warning), the deathwalk map must occupy space the main map does not, and a world reload is forced when the deathwalk map changes. The append state is derived from the engine on every load and is not written to save games.
* Prey sound shader `subtitleN <seconds> "<text>"` lines are turned into time coded captions (start of line N = summed seconds of the lines before it; this reading of the time field is an assumption, no Prey content was available). A `.ccscript` caption of the same name wins. `bleep` / profanity is ignored. Captions only show with `s_useCC`.
* Corona / jitter / beam deforms are parsed and treated as two-sided, unshadowed, not drawn specially. Prey2006 itself only parses them (its renderer has no implementation), so there is no reference behavior for the arguments.
* Prey `.proc` extensions: none found. Prey2006's proc loader differs from dhewm3 only by the deathwalk append, which is ported. `.ppm` precomputed models are stubs in Prey2006 too.
* Legacy Prey `.gui` main menu: the BFG engine has no legacy menu path, the game module uses the BFG SWF shell. Not ported, this is a design decision.
* The Prey game module (`preygame` in KROOM-3-GameSDK) builds and links, but has never been run: no Prey content was available. Multiplayer is ported to the BFG snapshot system (one idSnapShot object per entity, BFG style client authoritative player movement with server override and usercmd replay) but never run with two peers; see `neo/prey/README.md` for the known gaps.

## Third-party components and licenses

KROOM-3 is licensed under the GNU GPL v3 ([LICENSE.md](LICENSE.md)). Some code is excluded from it, see [LICENSE_EXCEPTIONS.md](LICENSE_EXCEPTIONS.md).

Build dependencies, each under its own license (check their repositories for the exact terms)

## Credits

* [RBDOOM-3-BFG](https://github.com/RobertBeckebans/RBDOOM-3-BFG) by Robert Beckebans and contributors
* DOOM 3 BFG Edition GPL source code by id Software
* See [RELEASE-NOTES.md](RELEASE-NOTES.md) for the upstream RBDOOM-3-BFG release notes
