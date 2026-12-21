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

## Reusable sprite visuals for actors, AI, players, and weapons

The reusable gameplay integration is implemented by `idSpriteVisual` (`neo/d3xp/SpriteVisual.h/.cpp`). It is a composition component owned by `idAnimatedEntity`, rather than another entity class in the inheritance tree.

```
idEntity
  -> idAnimatedEntity [owns idSpriteVisual]
     -> idAFEntity_Base
        -> idAFEntity_Gibbable
           -> idActor
              -> idAI
              -> idPlayer

idWeapon -> idAnimatedEntity [owns its own idSpriteVisual]
  worldModel -> idAnimatedEntity [owns a separate idSpriteVisual]
```

This makes the same renderer and playback implementation available to `idActor`, `idAI`, `idPlayer`, and `idWeapon` without changing their gameplay base classes. The standalone `idSpriteEntity` remains available for lightweight non-actor map sprites and retains its own entity implementation.

### Actor, AI, and player spawn arguments

Each of these classes accepts the optional `sprite` declaration key. No sprite is required; entities without it retain their original model.

```
entityDef monster_billboard
{
    "spawnclass"       "idAI"
    "model"            "models/monsters/imp"
    "sprite"           "sprites/monsters/imp"
    "sprite_width"     "64"
    "sprite_height"    "96"
    "sprite_frameRate" "12"
    "sprite_playback"  "loop"
    "sprite_facing"    "upright"
    "networkSync"      "1"
}
```

Supported prefixed options are:

| Key | Meaning |
|---|---|
| `sprite` | Required sprite declaration when enabling the feature |
| `sprite_width`, `sprite_height` | Optional world-space size overrides; zero uses material-derived size |
| `sprite_frameRate` | Optional frames-per-second override |
| `sprite_playback` | `loop`, `once`, or `pingpong` |
| `sprite_facing` | `camera`, `upright`, or `directional` |
| `sprite_startFrame` | Optional initial frame |
| `sprite_startOnSpawn` | Start playback automatically; defaults to true |

The same `sprite` keys are read from the player spawn arguments during `idPlayer::Init`, so the visual is reapplied after a respawn. `idAI` configures it at the end of its own spawn path because it does not call `idActor::Spawn`.

When a sprite is active on an `idActor` descendant, its separate skeletal head attachment is hidden to avoid drawing a second head over the sprite. The actor's animator, physics, AF/combat setup, and damage logic are not replaced by the billboard.

### Weapon view and world sprites

The first-person weapon and the third-person world model are distinct animated entities. Configure them separately in the weapon's entity definition:

```
entityDef weapon_example
{
    // Existing weapon definition fields remain here.

    "sprite_view"             "sprites/weapons/example_view"
    "sprite_view_width"       "48"
    "sprite_view_height"      "64"
    "sprite_view_frameRate"   "10"
    "sprite_view_playback"    "loop"
    "sprite_view_facing"      "camera"

    "sprite_world"            "sprites/weapons/example_world"
    "sprite_world_width"     "32"
    "sprite_world_height"    "48"
    "sprite_world_frameRate" "10"
    "sprite_world_playback"  "loop"
    "sprite_world_facing"    "upright"
}
```

Use the same suffixes as the actor keys, replacing the `sprite` prefix with `sprite_view` or `sprite_world`. Either side can be omitted, allowing (for example) a 2D first-person weapon with a normal 3D world model. The weapon's native animator remains available for muzzle/eject joint transforms and existing weapon gameplay. The world-model sprite remains bound to the player joint through the existing world-model entity.

### Runtime DoomScript events

All `idAnimatedEntity` descendants (including actors, AI, players, and weapons) expose these distinct events. This avoids colliding with the earlier `idSpriteEntity` event names.

```
actor.setBillboardSpriteDecl("sprites/monsters/imp");
actor.setBillboardSpriteFrameRate(12);
actor.setBillboardSpritePlayback("pingpong");
actor.setBillboardSpriteFacing("upright");
actor.setBillboardSpriteSize(64, 96);
actor.playBillboardSprite();

actor.setBillboardSpriteFrame(3);
float frame = actor.getBillboardSpriteFrame();
float playing = actor.isBillboardSpritePlaying();

actor.pauseBillboardSprite();
actor.resumeBillboardSprite();
actor.stopBillboardSprite();
actor.clearBillboardSprite(); // restore the original 3D model and render overrides
```

The playback and facing strings are `loop|once|pingpong` and `camera|upright|directional`. `clearBillboardSprite` restores the saved native model, custom material, pivot override, and sprite shader parameters. Boolean-style results use the engine's float event return convention (1.0 or 0.0).

### Save, snapshot, and renderer behavior

- The controller is saved/restored by `idAnimatedEntity`, including declaration, original model name, original custom material/pivot/sprite shader parameters, frame/timing, rate, size, playback, and facing state. The save system invokes each superclass serializer automatically, so the same component state is included for `idActor`, `idAI`, `idPlayer`, and `idWeapon` without duplicate derived-class fields.
- `idAnimatedEntity` snapshots include the controller state. `idAI` and ordinary `idActor` descendants inherit it; the custom `idPlayer` and `idWeapon` snapshot implementations explicitly call the animated-entity base methods.
- The weapon world model is a separate networked entity and carries its own component snapshot.
- Runtime sprite changes need `networkSync "1"` on the corresponding entity definition. All peers must have matching sprite declaration content/order because the current declaration remap helpers are identity mappings.
- The controller switches only the render model by calling the `idEntity::SetModel("_SPRITE")` implementation directly. It leaves the `idAnimator` model intact for AI state, IK, joints, player behavior, and weapon effects. The renderer's sprite bounds are recalculated and the entity's PVS areas are cleared after changes.

The billboard is currently a visual replacement, not an automatic translation layer for every named skeletal animation. Existing AI/player/weapon scripts still run; their visible sprite animation is driven by the sprite declaration and the new billboard events. Mapping named animation states (for example, AI `walk` / `pain` / `attack` to separate sprite clips) can be added as a separate gameplay-animation adapter without changing this component's ownership model.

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

Keep `idSpriteEntity : idEntity` as the generic non-skeletal sprite entity. The shared declaration/playback/render-state handling now lives in `idSpriteVisual`, which is hosted by `idAnimatedEntity` and used by the following gameplay paths:

- `idActor`, `idAI`, and `idPlayer` each configure their body visual from the `sprite` spawn argument.
- `idWeapon` configures independent `sprite_view` and `sprite_world` visuals for the viewmodel and joint-attached world model.

The component preserves their native gameplay and animation systems. Mapping named AI/player/weapon animation states to different sprite declarations remains a separate extension.

Do not change the generic sprite entity's base class merely to expose actor APIs. Reuse the sprite controller at the visual layer and integrate each gameplay role deliberately.
