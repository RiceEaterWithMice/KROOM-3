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
