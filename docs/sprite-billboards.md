# Sprite billboards

## Renderer and declaration pipeline

The renderer uses the `_SPRITE` model to draw a camera-facing or upright 2D quad. Sprite images can contain multiple animation frames in an atlas. The material controls atlas layout and sprite sizing; the sprite declaration selects the material and supplies playback defaults.

Example declaration:

```
sprites/imp_idle
{
    material    textures/sprites/imp_idle
    frameCount  8
    frameRate   10
    playback    loop
    facing      directional
    pivot       bottomCenter
}
```

A material can specify atlas layout and dimensions with the sprite material parameters supported by the renderer, including `spriteAtlasGrid`, `spriteUnitsPerPixel`, and `spritePivot`. A declaration can override its pivot.

Playback modes are `loop`, `once`, and `pingpong`. Facing modes are `camera`, `upright`, and `directional`.

## Standalone sprite entity

`idSpriteEntity : idEntity` remains the generic lightweight sprite entity. Use it for map decorations, effects, and other entities that do not need actor/player/weapon/item gameplay behavior.

```
entityDef env_sprite_imp
{
    "spawnclass"   "idSpriteEntity"
    "sprite"       "sprites/imp_idle"
    "startOnSpawn" "1"
    "networkSync"  "1"
}
```

The sprite entity exposes these DoomScript events:

| Event | Purpose |
|---|---|
| `setSpriteDecl(name)` | Change declaration |
| `playSprite()`, `pauseSprite()`, `resumeSprite()`, `stopSprite()` | Control playback |
| `setSpriteFrame(frame)`, `getSpriteFrame()` | Select/query frame |
| `setSpriteFrameRate(rate)` | Override frame rate |
| `setSpritePlayback(mode)` | Select `loop`, `once`, or `pingpong` |
| `setSpriteFacing(mode)` | Select `camera`, `upright`, or `directional` |
| `setSpriteSize(width, height)` | Set world-space dimensions |
| `isSpritePlaying()` | Return 1.0 while playing, otherwise 0.0 |

A width or height of zero leaves that dimension material-derived.

## Dedicated gameplay classes

The gameplay-facing sprite system is implemented with specialized spawn classes. Sprite-specific state is owned only by these subclasses.

| Spawn class | Base class | Role |
|---|---|---|
| `idSpriteActor` | `idActor` | Sprite actor body |
| `idSpriteAI` | `idAI` | AI behavior with a sprite body |
| `idSpritePlayer` | `idPlayer` | Player movement/prediction with a sprite body |
| `idSpriteWeapon` | `idWeapon` | Separate viewmodel and world weapon sprites |
| `idSpriteItem` | `idItem` | Pickup behavior with a sprite visual |

The generic gameplay classes do not contain an `idSpriteVisual`, sprite event registrations, sprite animation mappings, or sprite-specific save/snapshot fields. Their only shared extension points are generic virtual methods (spawn/render updates, actor animation-state access, and weapon hooks). Existing entities that use `idActor`, `idAI`, `idPlayer`, `idWeapon`, or `idItem` continue to use their native behavior.

`idSpriteVisual` is a composition helper owned by the specialized subclasses. It creates and binds a child `idSpriteEntity`, copies render flags/color, supports model suppression/restoration, and saves the child link. It accepts an `idEntity` owner, so it works for item visuals as well as animated gameplay entities.

### Actor, AI, and player definitions

Use a sprite-specific spawn class; do not add a `sprite` key to a normal skeletal actor unless it is intended to remain a normal 3D entity.

```
entityDef monster_imp_sprite
{
    "spawnclass"            "idSpriteAI"
    "sprite"                "sprites/monsters/imp_idle"
    "sprite_anim_walk"      "sprites/monsters/imp_walk"
    "sprite_anim_run"       "sprites/monsters/imp_run"
    "sprite_anim_attack"    "sprites/monsters/imp_attack"
    "sprite_state_Torso_Pain" "sprites/monsters/imp_pain"
    "sprite_state_Torso_Dead" "sprites/monsters/imp_death"
    "sprite_frame_rate"     "12"
    "sprite_playback"       "loop"
    "sprite_facing"         "upright"
    "networkSync"           "1"
}
```

The default `sprite` declaration is the idle/fallback visual. The same keys work on `idSpriteActor` and `idSpritePlayer`.

### One animation state, not skeletal channels

A sprite is one 2D image, so the sprite gameplay variants do not maintain separate head, torso, legs, eyelid, or other sprite animation channels.

`idSpriteAnimationState` owns one current full-body state/clip and the mapping tables. It adapts the existing actor animation API to that single state. If a native script or AI path requests a torso attack, that request replaces the full sprite clip; it does not blend an attack image with a walking image.

The normal skeletal classes retain their native `idAnimState` channels. Sprite actor variants report that they do not use those channel objects, and `idActor::SetupHead/SetupBody` skip skeletal head/channel setup for those variants. Actor script animation events dispatch through a generic animation-state interface, so the base actor does not depend on the sprite implementation.

The native `idAnimator` may still be retained as a hidden gameplay/joint source for legacy AI/player behavior (for example, AI aim offsets, joint-dependent effects, attachments, or weapon transforms). It is not used as the sprite animation controller, and its head/torso/legs channels do not select the visible sprite frame. A definition that relies on joint-driven gameplay should continue to provide the required hidden native model/joints; the visible body remains the 2D sprite.

Mapping keys are exact names:

| Spawnarg | Meaning |
|---|---|
| `sprite_anim_<name>` | Map an animation name passed to the actor animation API |
| `sprite_state_<name>` | Map a script animation-state function name |

The original state/function name is kept case-insensitively. The old channel-prefixed spellings such as `sprite_state_torso_<name>` are accepted as aliases for the same single full-body state; they do not create separate channels or priority arbitration.

### Sprite weapon definitions

A weapon can use one or both sprite representations. The view sprite replaces the first-person mesh; the world sprite replaces the third-person mesh attached to the owning player's joint.

```
entityDef weapon_sprite_pistol
{
    "spawnclass"                 "idSpriteWeapon"

    "sprite_view"                "sprites/weapons/pistol_view"
    "sprite_view_width"          "18"
    "sprite_view_height"         "24"

    "sprite_world"               "sprites/weapons/pistol_world"
    "sprite_world_width"         "14"
    "sprite_world_height"        "20"
    "joint_attach"               "hand_r"
    "networkSync"                "1"
}
```

The regular `model_view` and `model_world` meshes can be omitted when the respective sprite is used. A `sprite_world` requires `joint_attach`; the weapon creates a hidden model-less world anchor and binds it to that player joint, so a 3D `model_world` is not required.

Use `sprite_view_state_<weaponState>` and `sprite_world_state_<weaponState>` to map the weapon script state to separate view/world clips. The code also accepts the corresponding `sprite_view_anim_<name>` and `sprite_world_anim_<name>` aliases. The weapon's native script state machine continues to run for weapon gameplay; the two sprite children simply display the mapped clips.

### Sprite item definitions

```
entityDef item_sprite_health
{
    "spawnclass" "idSpriteItem"
    "sprite"     "sprites/items/health"
    "networkSync" "1"
}
```

The item retains native pickup, respawn, trigger, and inventory behavior. Only its visible model is replaced.

## DoomScript access

The sprite-specific host events are registered only on the corresponding `idSprite*` classes; they are not added to `idEntity`, `idAnimatedEntity`, `idActor`, `idAI`, `idPlayer`, `idWeapon`, or `idItem`.

Actor, AI, and player sprite classes expose:

```
entity sprite = actor.getBillboardSprite();
actor.setBillboardSpriteAnimationMapping("walk", "sprites/monsters/imp_walk");
actor.setBillboardSpriteStateMapping("Torso_Pain", "sprites/monsters/imp_pain");
actor.clearBillboardSpriteAnimationMappings();
actor.clearBillboardSprite();
```

The returned child is an `idSpriteEntity`, so its existing `setSpriteDecl`, `playSprite`, `pauseSprite`, `resumeSprite`, `stopSprite`, frame, rate, playback, facing, and size events can be used directly. Calling `clearBillboardSprite` removes the child and restores the native owner model.

Sprite weapons expose `getViewSpriteEntity()`, `getWorldSpriteEntity()`, `clearViewSprite()`, and `clearWorldSprite()`. Sprite items expose `getBillboardSprite()` and `clearBillboardSprite()`.

Existing render events such as `setModel`, `setSkin`, `setShaderParm`, and `setColor` reach the specialized visual via virtual dispatch. Ordinary entities still use the standard base implementation.

## Save games and multiplayer

- The owning sprite subclass saves/restores its `idSpriteVisual` child reference and, for actor/AI/player variants, the one-state animation controller and mapping tables.
- The child `idSpriteEntity` saves/restores its declaration, frame, timing, rate, playback, facing, dimensions, binding, and visibility.
- Networked sprite children use `networkSync` based on their owner. The sprite entity serializes current playback state in its own snapshots.
- Spawnarg mappings are expected to be identical on all peers. Runtime mapping changes should be executed deterministically on every peer; the mapping tables are save-game state, not a substitute for synchronized script execution.
- A sprite world weapon is a distinct child bound through its world-model anchor and has its own snapshot state.

## Base-class boundary

The intended dependency direction is:

```
idActor / idAI / idPlayer / idWeapon / idItem
    generic virtual extension points only
              ↑
      idSprite* specialized subclasses
              ↓
       idSpriteVisual composition helper
              ↓
          idSpriteEntity
```

The base gameplay types do not know about sprite declarations or billboard controllers. The actor base exposes a generic animation-state adapter interface; a sprite subclass supplies the single-state adapter, while normal actors return no adapter and continue using native skeletal channels.

## Validation status

The canonical work branch is `feature/sprite-gameplay-classes`. The implementation has been statically inspected, but no local C++ build or runtime test has been run for this refactor. In particular, validate normal and sprite actor spawning, AI movement/attack/pain/death states, player movement/prediction, view/world weapon visibility and attachment, item pickup/respawn, save/load, and multiplayer snapshot behavior before merging.
