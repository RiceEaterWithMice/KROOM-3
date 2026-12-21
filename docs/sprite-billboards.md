# Sprite billboards

This note records the current renderer, declaration, runtime entity, scripting, network snapshot, and inheritance design.

## Current architecture

- `idRenderModelSprite` is the renderer-side billboard implementation, registered as `_SPRITE`.
- Material metadata owns image-derived dimensions, atlas columns/rows, units-per-pixel, and the default pivot.
- `idDeclSprite` associates a sprite declaration with a material and supplies frame count/rate, playback mode, facing mode, and an optional pivot override.
- `idSpriteEntity` is a lightweight `idEntity` subclass. It owns runtime playback state and feeds the `_SPRITE` render model.
- The render entity carries transient sprite-pivot override metadata. Save/restore reconstructs it from the sprite declaration.

The generic sprite entity intentionally does not inherit from `idActor`. See **Why this is not an idActor** below.

## Entity definition

A map entity can use a definition like:

```
entityDef example_sprite
{
    "spawnclass"       "idSpriteEntity"
    "sprite"           "sprites/creature"
    "startOnSpawn"     "1"
    "networkSync"      "1"
}
```

The `networkSync` flag is required when runtime playback changes must be replicated to multiplayer clients. Static map sprites that are created identically on every peer do not need to be network-synchronized just to render.

Optional spawn arguments:

- `width`, `height`: world-space size overrides; zero derives that dimension from the material.
- `startFrame`: initial frame.
- `frameRate`: frames per second; overrides the declaration when supplied.
- `playback`: `loop`, `once`, or `pingpong`.
- `facing`: `camera`, `upright`, or `directional`.
- `startOnSpawn`: start playback automatically (default true).

## DoomScript events

The C++ class registers these events through `idEventDef` and `CLASS_DECLARATION`. The script compiler resolves event names using the global event registry.

```
sprite.setSpriteDecl("sprites/creature");
sprite.setSpriteFrameRate(12);
sprite.setSpritePlayback("pingpong");
sprite.setSpriteFacing("upright");
sprite.setSpriteSize(64, 96);
sprite.playSprite();

sprite.setSpriteFrame(3);
float frame = sprite.getSpriteFrame();
float playing = sprite.isSpritePlaying();

sprite.pauseSprite();
sprite.resumeSprite();
sprite.stopSprite();
```

| Event | Arguments | Result |
|---|---|---|
| `setSpriteDecl` | declaration name | — |
| `playSprite` | — | — |
| `pauseSprite` | — | — |
| `resumeSprite` | — | — |
| `stopSprite` | — | — |
| `setSpriteFrame` | frame index | — |
| `getSpriteFrame` | — | frame index |
| `setSpriteFrameRate` | frames per second | — |
| `setSpritePlayback` | `loop`, `once`, `pingpong` | — |
| `setSpriteFacing` | `camera`, `upright`, `directional` | — |
| `setSpriteSize` | width, height | — |
| `isSpritePlaying` | — | 1.0 when playing, otherwise 0.0 |

DoomScript boolean-style results use the engine's float event return convention.

## Multiplayer snapshot state

When `networkSync` is enabled, `idSpriteEntity` snapshots:

- The default static-physics transform and entity binding state.
- Sprite declaration index, current frame, and animation frame offset.
- Playback rate, playback mode, facing mode, playing/paused state.
- The server-clock animation start time and paused elapsed time.
- Explicit width/height overrides and visibility.

The client reconstructs the material and pivot from the sprite declaration, then advances animation from the synchronized server-game-time value passed to `ClientThink`. This avoids relying on independently started client timers. The current game network declaration remapping functions are identity mappings, so multiplayer peers must use matching sprite declaration content/order.

## Gameplay-hosted billboard visuals

The reusable `idSpriteVisual` component is the host integration layer. It creates and owns a bound `idSpriteEntity`, while the existing gameplay entity retains its physics, animator, AI, player prediction, scripting, and networking responsibilities. When configured, the original host model is no longer submitted to the renderer; the host animator remains alive for gameplay and joint queries.

The integration points are:

- `idActor`: set `sprite` on the entityDef. This also enables billboard bodies for `idAI` and `idPlayer`, which inherit from `idActor`. AI and player have custom spawn paths, so those paths initialize the component explicitly.
- `idWeapon`: set `sprite_view` for the local first-person weapon, `sprite_world` for the third-person joint-attached world weapon, or both. The world sprite is a networked child of the existing world-model anchor. A valid `joint_attach` is required for `sprite_world`.
- Actor/player render flags are copied to the sprite child so first-person surface suppression and shadow behavior are preserved. First-person weapon sprites inherit `allowSurfaceInViewID` and `weaponDepthHack`; world sprites inherit the world-model view and shadow filters.

Actor example:

```text
entityDef monster_sprite_imp
{
    "spawnclass"        "idAI"
    "sprite"            "sprites/imp"
    "sprite_width"      "64"
    "sprite_height"     "96"
    "sprite_offset"     "0 0 0"
    "sprite_frame_rate" "10"
    "sprite_playback"   "loop"
    "sprite_facing"     "directional"
    "networkSync"       "1"
}
```

Weapon example:

```text
entityDef weapon_sprite_pistol
{
    "spawnclass"       "idWeapon"
    "model_view"       "models/weapons/pistol_view"
    "model_world"      "models/weapons/pistol_world"
    "joint_attach"     "hand_r"

    "sprite_view"              "sprites/weapons/pistol_view"
    "sprite_view_width"        "18"
    "sprite_view_height"       "24"
    "sprite_view_offset"       "0 0 0"

    "sprite_world"             "sprites/weapons/pistol_world"
    "sprite_world_width"       "14"
    "sprite_world_height"      "20"
    "sprite_world_frame_rate"  "8"
    "sprite_world_playback"    "loop"
    "networkSync"              "1"
}
```

The supported option suffixes are `width`, `height`, `offset`, `start_frame`, `start_on_spawn`, `frame_rate`, `playback`, and `facing`. The camel-case spellings `startFrame`, `startOnSpawn`, and `frameRate` are also accepted. Prefix them with `sprite_` for actor bodies, `sprite_view_` for first-person weapon sprites, or `sprite_world_` for third-person weapon sprites.

The component does not yet translate AI animation/state names into sprite clips. The existing AI animation, joint, head, and IK code continues to run internally; the billboard becomes the visible body. A future AI animation adapter can map script/AI state changes to sprite declarations without changing this host/component boundary. Weapon muzzle and joint effects likewise continue to use the existing animator as a transform source. Sprite-only world weapons should still configure `joint_attach`.

## Why this is not an idActor

The inheritance chain in this codebase is:

```
idEntity
  -> idAnimatedEntity
     -> idAFEntity_Base
        -> idAFEntity_Gibbable
           -> idActor
              -> idAI
              -> idPlayer
```

`idActor` is not simply a general-purpose entity with extra gameplay methods. Its spawn path sets up articulated-figure support, a skeletal animator, walk IK, animation channels, attachments, damage groups, and joint-based body/head behavior. `idAI` and `idPlayer` both inherit these assumptions and use animator/joint operations throughout their gameplay code.

Weapons are a separate case: `idWeapon` inherits from `idAnimatedEntity`, not `idActor`. Its world model is also an animated entity and is attached to a player joint. Changing `idSpriteEntity` to inherit from `idActor` would therefore not make the player or weapon viewmodel pipeline billboard-compatible.

Keep `idSpriteEntity : idEntity` as the generic non-skeletal sprite entity. For broader reuse, the next architectural step should be to extract its declaration/playback/render-state handling into a reusable sprite visual/controller component that can be hosted by different gameplay classes:

- A sprite-based AI should be a dedicated AI integration (for example, a specialized `idAI` subclass or a visual adapter on an existing AI), with an explicit mapping from AI animation/state requests to sprite clips. It must account for the existing AI code's animator, joint, head, and IK assumptions.
- A billboard player body needs a player-specific visual integration while preserving player movement, prediction, view, and multiplayer behavior.
- A 2D weapon needs a weapon/viewmodel integration that respects the separate first-person and joint-attached world-model paths.

Do not change the generic sprite entity's base class merely to expose actor APIs. Reuse the sprite controller at the visual layer and integrate each gameplay role deliberately.
