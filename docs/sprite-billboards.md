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

### Mapping existing skeletal animation names and actor states

The shared controller listens to the existing `idAnimator` operations and the existing `idAnimState::SetState` path. This lets the same sprite declaration follow an AI/player/actor animation without replacing their state machines or physics.

Use additional entity-definition keys to map names from the native model or the actor script state to sprite declarations:

```
entityDef monster_imp_billboard
{
    "spawnclass"                 "idAI"
    "model"                      "models/monsters/imp"
    "sprite"                     "sprites/monsters/imp_idle"

    // Native idAnimator animation names.
    "sprite_anim_walk"           "sprites/monsters/imp_walk"
    "sprite_anim_run"            "sprites/monsters/imp_run"
    "sprite_anim_attack"         "sprites/monsters/imp_attack"
    "sprite_anim_pain"           "sprites/monsters/imp_pain"
    "sprite_anim_death"          "sprites/monsters/imp_death"

    // Exact idAnimState function/state names, with channel-specific matches.
    "sprite_state_torso_Torso_Attack" "sprites/monsters/imp_attack"
    "sprite_state_legs_Legs_Walk"     "sprites/monsters/imp_walk"

    "sprite_width"               "64"
    "sprite_height"              "96"
    "sprite_facing"              "upright"
    "networkSync"                "1"
}
```

A default `sprite` declaration is required when using automatic clip mappings. It provides the visible idle/fallback clip whenever no mapped animation or state is active. Runtime calls to `setBillboardSpriteAnimationMapping` also require a default sprite to have been selected first.

The prefixes are parsed as follows:

| Spawnarg prefix | Matches |
|---|---|
| `sprite_anim_<name>` | An animation name passed to `idAnimator::PlayAnim`, `CycleAnim`, or `SetFrame` on any channel |
| `sprite_state_<name>` | The exact state/function name passed to `idAnimState::SetState` |
| `sprite_anim_torso_<name>` | An animation name on the torso channel only |
| `sprite_anim_legs_<name>` | An animation name on the legs channel only |
| `sprite_anim_head_<name>` | An animation name on the head channel only |
| `sprite_anim_all_<name>` | An animation name on the all-body channel |
| `sprite_state_torso_<name>`, etc. | The same channel filtering for state names |

The channel selector can be `all`, `torso`, `legs`, `head`, or `eyelids`. Without a channel selector, the mapping matches the name on any channel. The prefix is case-insensitive; the remaining animation/state name is compared case-insensitively too.

A billboard is one full-body image, so simultaneous skeletal channels must be resolved to one visible clip. The controller uses this priority:

1. All-body animation/state.
2. Torso animation/state (usually attacks, pain, and upper-body actions).
3. Legs animation/state (usually walking and running).
4. Head animation/state.
5. Eyelid animation/state (lowest priority).

This means a mapped torso attack can override a mapped legs walk cycle. When the higher-priority action is cleared or changes to an unmapped state, the controller falls back to the next applicable mapping. When no mapping matches, it returns to the default `sprite` declaration and its configured playback behavior.

A native `CycleAnim` call selects looping playback. `PlayAnim` and `SetFrame` select one-shot playback. State-name mappings use the playback mode in their target `.sprite` declaration. The underlying animator still runs normally; this mapping only chooses the billboard's visible clip. Unless overridden, each clip uses its own `.sprite` declaration's frame rate, playback mode, and facing mode. The entity-level `sprite_frameRate`, `sprite_playback`, and `sprite_facing` spawnargs (and the corresponding `setBillboardSpriteFrameRate`, `setBillboardSpritePlayback`, and `setBillboardSpriteFacing` events) are explicit overrides that persist across clip switches.

The same naming convention applies to weapon definitions using `sprite_view_anim_*`, `sprite_view_state_*`, `sprite_world_anim_*`, and `sprite_world_state_*`. Player and AI state transitions use the same component automatically because the player and AI animation code reaches the shared `idAnimState` / `idAnimator` hooks.

### Existing DoomScript render events

The inherited render events are now billboard-aware through virtual dispatch:

- `setModel("models/monsters/imp_alt")` changes the native model retained for gameplay and for a later `clearBillboardSprite()`; the billboard remains the visible render model.
- `setSkin("skins/imp_red")` sets the entity skin and reapplies its material remap to the active sprite material.
- `setShaderParm(index, value)` keeps normal behavior for ordinary shader parameters. While a billboard is active, the reserved sprite parameters are interpreted as: **8** width, **9** height, **10** frame, and **11** facing mode. This is the same storage used by the renderer.
- `setColor`, `getColor`, `setShaderParms`, and the other non-sprite render parameters continue through the base entity implementation.

This source does not define generic `playAnim`, `cycleAnim`, `stopAnim`, or `animDone` `idEventDef` entries for animated entities. Actor script animation is driven by `idAnimState`, and native model playback goes through `idAnimator`; those existing C++ paths are what the billboard mapping layer intercepts. This avoids inventing a second, incompatible animation API.

For runtime additions, animated entities also expose:

```
actor.setBillboardSpriteAnimationMapping("walk", "sprites/monsters/imp_walk");
actor.setBillboardSpriteAnimationMapping("attack", "sprites/monsters/imp_attack");
actor.clearBillboardSpriteAnimationMappings();
```

The runtime mapping event creates a wildcard mapping for that name. Spawnarg mappings are preferred for multiplayer because they are loaded identically on every peer. Runtime mapping changes should be executed deterministically on all peers; snapshots replicate the currently active/default sprite and playback state, not the full mapping table.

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

The billboard remains a visual replacement: the native animator, AI/player state machines, and weapon scripts keep running, while mapped names/states select the current sprite declaration. Unmapped native animations continue to use the default `sprite` declaration.

## Dedicated sprite gameplay classes

The gameplay integration is being consolidated around dedicated spawn classes rather than a sprite component on a shared gameplay base:

```
idEntity
  ├─ idSpriteEntity                 standalone sprite
  ├─ idActor
  │    └─ idSpriteActor             one full-body sprite state
  ├─ idAI
  │    └─ idSpriteAI                AI behavior + one full-body sprite state
  ├─ idPlayer
  │    └─ idSpritePlayer            player movement/prediction + one body sprite
  ├─ idWeapon
  │    └─ idSpriteWeapon             view sprite + world sprite
  └─ idItem
       └─ idSpriteItem               pickup behavior + sprite visual
```

**Ownership rule:** only the `idSprite*` subclasses own sprite-specific state. `idEntity`, `idAnimatedEntity`, `idActor`, `idAI`, `idPlayer`, `idWeapon`, and `idItem` do not own a billboard controller or spawn a sprite child on their own. The shared `idSpriteVisual` is a composition helper used by those specialized subclasses; it creates/binds an `idSpriteEntity` child, transfers render flags, and serializes the child link. It does not require an `idAnimatedEntity` owner, so it can also be used by `idSpriteItem`.

### Sprite animation is one state, not skeletal channels

A billboard is one 2D image. It must not pretend to have independently animated head, torso, legs, eyelids, or other skeletal channels.

`idSpriteAnimationState` therefore owns one current state/clip and a mapping table. It resolves the existing animation/state names used by actor, AI, player, or weapon script code to `.sprite` declarations. Calls that originate with a legacy channel argument are normalized to this single state; the channel value is not used to arbitrate a rendered frame. A new torso attack simply replaces the current full-body clip; walking does not continue as a separate lower-body layer.

The regular skeletal classes retain their original `idAnimState` channels and `idAnimator` behavior. Sprite subclasses override the narrow animation facade on `idActor` to route state/play/cycle/stop/idle/done queries to their single `idSpriteAnimationState`. AI-only code that queries animation completion or flags must use those virtual facade methods instead of reaching into `headAnim`, `torsoAnim`, or `legsAnim` directly. This leaves native skeletal gameplay untouched while the sprite variants avoid using the channel system for their visible animation.

### Spawn arguments

The sprite-specific actor types use the same declaration and animation-map convention:

```
entityDef monster_imp_sprite
{
    "spawnclass"       "idSpriteAI"
    "sprite"           "sprites/monsters/imp_idle"
    "sprite_anim_walk" "sprites/monsters/imp_walk"
    "sprite_anim_run"  "sprites/monsters/imp_run"
    "sprite_anim_attack" "sprites/monsters/imp_attack"
    "sprite_state_Torso_Pain" "sprites/monsters/imp_pain"
    "sprite_state_Torso_Dead" "sprites/monsters/imp_death"
    "sprite_frameRate" "12"
    "sprite_playback"  "loop"
    "sprite_facing"    "upright"
    "networkSync"      "1"
}
```

Mappings are name-based and full-body. No `all_`, `torso_`, `legs_`, `head_`, or `eyelids_` selector is used in sprite definitions. A state/animation change replaces the current clip. The default `sprite` declaration is the idle/fallback clip.

Weapons use `sprite_view` and `sprite_world` declarations. Items use `sprite`. The sprite child remains separately network-synchronized when the owning gameplay entity requires replication.

### Base-class extension policy

The base gameplay classes may expose narrowly-scoped virtual extension points (for example, spawn, render-model/skin/shader updates, animation-state facade calls, and weapon-definition notification). They must not gain sprite members, sprite event tables, sprite mapping logic, or sprite-specific save/snapshot fields. The specialized classes own and serialize their own sprite components. Normal entities using `idActor`, `idAI`, `idPlayer`, `idWeapon`, or `idItem` continue through the untouched native behavior.

The sprite-specific runtime events belong to the specialized classes. Existing inherited render events such as `setModel`, `setSkin`, and `setShaderParm` should reach the specialized visual through virtual dispatch, while the regular entity implementations remain generic.

> Migration note: the earlier branch implementation placed `idSpriteVisual` on `idAnimatedEntity` and intercepted `idAnimator` channels globally. That is an interim design, not the intended architecture. The unified branch is replacing that integration with the dedicated `idSprite*` classes and a single-state animation controller.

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

The component preserves their native gameplay and animation systems while mapping is handled in the existing animation pipeline: `idAnimState::SetState`, plus `idAnimator::PlayAnim`, `CycleAnim`, `SetFrame`, `Clear`, and `SyncAnimChannels`. A native model replacement resets stale channel mappings and returns the visual to its configured default clip. The mapping layer selects a sprite declaration; it does not replace AI or player state machines.

Do not change the generic sprite entity's base class merely to expose actor APIs. Reuse the sprite controller at the visual layer and integrate each gameplay role deliberately.
