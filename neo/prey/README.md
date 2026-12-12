# Prey game module for KROOM-3 (`preygame`)

Prey (2006) game code adapted to the KROOM-3 / RBDOOM-3-BFG game interface. Built as its own game DLL
(`game<arch>`, mod folder `prey`) next to d3xp. Disable with `-DBUILD_PREY=OFF`.
Needs the engine from [KROOM-3](https://github.com/RiceEaterWithMice/KROOM-3) branch `port/prey2006`.

## Origin and licenses

* `game/` (base) and `Prey/` come from the [Prey2006](https://github.com/RiceEaterWithMice/Prey2006) reconstruction (dhewm3 based).
  Files marked `HUMANHEAD` derive from the **Prey SDK and are under the Prey SDK EULA, not the GPL**. Check it before redistributing binaries.
* Base idTech 4 code: GPLv3 (id Software, Doom 3 GPL source, dhewm3).
* `game/PreyBitMsg.*` (`idBitMsgDelta`, `idMsgQueue`) are taken from the Doom 3 idlib via Prey2006 (GPLv3).
* `game/swf`, `game/menus`, `Game_mainmenu`, `Game_dialogs*`, `Game_achievements`, `Leaderboards` are copied from d3xp / RBDOOM-3-BFG (GPLv3, Robert Beckebans and contributors).

## Status

Builds and links. **Never run**: no Prey content was available, nothing is runtime tested.

* Save games: BFG versioned format (string table, decl table). Not compatible with Prey 2006 saves.
* Shell: BFG SWF menus (from d3xp, difficulty/achievement entries are Doom 3 content). Prey exposes no platform achievements. HUD, PDA and scoreboard stay Prey `.gui` code.
* Frame: `RunFrame( idUserCmdMgr& )` pulls one usercmd per player and calls Prey's own loop (`RunFramePrey`). Time is `FRAME_TO_MSEC( framenum )`, `gameLocal.msec` is 16/17.
* **Multiplayer is not ported.** `ServerWriteSnapshot`, `ClientReadSnapshot`, `ClientRunFrame` are stubs. The old dhewm3 style netcode is kept under `PREY_LEGACY_NETCODE 0` for reference. `PreyNetwork.*` is a shim that maps Prey reliable messages onto BFG lobby messages, untested. `MAX_CLIENTS` is `MAX_PLAYERS` (8).
* Deathwalk: engine appends the deathwalk `.proc` area and collision models (`idCollisionModelManager::AppendMap`, world model `dw_worldMap`), `DEATHWALK_AUTOLOAD` is 1. The map name comes from `idCommon::GetDeathwalkMapName` / `ShouldAppendLevel` on new maps and loaded games; it is not stored in the save file. Untested.
* Shake uses `CurrentShakeAmplitudeForPosition( viewOrigin )` (engine falloff from emitter origin, no occlusion).
* Captions: BFG `idGame::SetCaption/ClearCaptions` drive the Prey HUD subtitle states (`subtitletext`, `DisplaySubtitle`, `RemoveSubtitle`); caption color is not mapped. Sound shader `subtitleN` lines reach it through the engine caption system.
* HUD: the Prey `.gui` HUD (`hhPlayer::DrawHUD`, vehicle HUD, crosshair cursor) is drawn through `idUserInterface::Redraw( time, true )` from `idGameLocal::Draw` -> `RenderPlayerView`; the BFG SWF HUD is not used. Anchored windows follow `gui_hudAdjustAspect`, `hud_titlesafe` applies. The main menu stays on the BFG SWF shell until the Prey menu is added.
* Deform rendering is still an engine side TODO, see the KROOM-3 README.
