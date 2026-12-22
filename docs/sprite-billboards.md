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

The normal skeletal classes retain their native `idAnimState` channels. Sprite actor variants report that they do not use those channel objects. Actor animation calls dispatch through `idActorAnimationState`, so one sprite clip replaces the complete body pose without using skeletal animation channels.

Sprite actors do **not** require a hidden skeletal model to supply joints. The same animation-state adapter also supplies logical joints from named points in the current sprite declaration. `idActor` delegates joint queries to the adapter when one is present; ordinary actors continue to use their native `idAnimator`.

### Logical joints are sprite-sheet anchors

A sprite joint is a named 2D point, not a bone. Coordinates are normalized to the individual atlas frame, with `(0, 0)` at its top-left and `(1, 1)` at its bottom-right. Use a declaration-wide anchor as the fallback, then override it on frames where the pose moves the point:

```
sprites/monsters/imp_attack
{
    material    textures/sprites/imp_attack
    frameCount  4
    frameRate   12
    playback    once
    facing      upright
    pivot       bottomCenter

    anchor      origin  0.50 0.98
    anchor      head    0.50 0.16
    anchor      chest   0.50 0.42
    anchor      hips    0.50 0.75
    anchor      muzzle  0.61 0.37
    anchor      hand_r  0.69 0.55

    frameAnchor 2 muzzle 0.77 0.34
    frameAnchor 3 hand_r 0.73 0.51
}
```

`anchor <name> <x> <y>` defines a fallback point for every frame. `frameAnchor <frame> <name> <x> <y>` overrides that point on one zero-based animation frame. Coordinates outside 0..1 and frame indices outside the declaration's frame range make the declaration invalid. If a frame has no exact override, the fallback anchor is used.

The sprite animation adapter assigns stable per-instance handles to anchor names. The numeric handle is not an MD5 joint index. The handle-to-name table is saved with the sprite animation state so save-game restores preserve the mapping. A requested name can be registered even if the currently selected clip does not contain that anchor; its transform query returns false until the active declaration supplies an exact or fallback anchor.

Anchor world positions use the active frame's normalized point, effective sprite world dimensions, and declaration/material pivot. The visual child's local bind offset is transformed by the owner's render-space axis and added to the owner's render origin before the anchor offset is applied. This matches ordinary entity binding and includes actor facing and visual offsets; the current implementation uses the owner's render-space right/up axes for the gameplay transform. Use `upright` or `directional` facing for attached gameplay points; a `camera`-facing quad can rotate differently in each rendered view and does not yet provide a per-view anchor transform. Skeletal joint-mutator script events (`setJointPos`, `setJointAngle`, `clearJoint`, and `clearAllJoints`) are guarded for sprite actors; they do not deform or move the named anchor. Directional atlas rows are also selected per view by the renderer; anchor frame overrides currently address the animation frame/column.

The generic entity joint path now covers name lookup, world-transform queries, `BindToJoint`, and bound-entity master transforms. This allows a player weapon/world attachment or another entity to bind to an anchor such as `hand_r` or `chest`, without an animator on the parent. AI joint-driven effects use the same adapter for muzzle, flash, focus, particle, emitter, and FX positions. Player camera/FX/aim-target queries also use it, with root/view fallbacks where appropriate.

### Sprite damage regions

Damage regions use the same normalized sprite-frame coordinate system, but are rectangles rather than points. The name becomes the damage group, so existing group multipliers and pain-animation names continue to work:

```
sprites/monsters/imp_idle
{
    material    textures/sprites/imp_idle
    frameCount  4
    frameRate   8
    playback    loop
    facing      upright

    damageZone  head   0.36 0.08 0.28 0.22
    damageZone  chest  0.24 0.30 0.52 0.30
    damageZone  legs   0.32 0.62 0.36 0.36

    frameDamageZone 2 head 0.39 0.06 0.24 0.20
}
```

Syntax is `damageZone <name> <x> <y> <width> <height>` for the declaration-wide fallback and `frameDamageZone <frame> <name> <x> <y> <width> <height>` for a zero-based frame override. The rectangle is top-left based and must remain inside the normalized 0..1 frame. Frame-specific regions are tested before fallback regions; within the same pass, the first matching declaration entry wins.

At initialization, the state pre-registers damage-zone names from the default sprite declaration and all declared animation/state mappings in a deterministic order. Runtime mappings register their regions when added. This keeps numeric damage handles consistent across peers before a hit occurs. The damage lookup projects the trace impact point into the active sprite's gameplay plane, then resolves the current frame's region. The resulting stable logical damage handle feeds `GetDamageForLocation`, `GetDamageGroup`, the existing `damage_scale <group>` spawnargs, runtime `setDamageGroupScale` events, and the actor's pain-animation group selection. Projectile impacts, BFG beam impacts, splash closest-visible points, weapon melee traces, and AI melee traces/direct damage use this lookup. Calls that have no meaningful impact point retain their supplied fallback location.

Regions affect damage grouping and multipliers; they do not create new collision surfaces. The actor's existing physics collision bounds still decide whether a hit occurs. Use the same group names in `damageZone` and `damage_scale <group>` / pain clip naming.

Mapping keys are exact names:

| Spawnarg | Meaning |
|---|---|
| `sprite_anim_<name>` | Map an animation name passed to the actor animation API |
| `sprite_state_<name>` | Map a script animation-state function name |

The original state/function name is kept case-insensitively. The old channel-prefixed spellings such as `sprite_state_torso_<name>` are accepted as aliases for the same single full-body state; they do not create separate channels or priority arbitration.

### Sprite weapon definitions

A weapon can use one or both sprite representations. The view sprite replaces the first-person mesh; the world sprite replaces the third-person mesh attached to the owning player's joint. Each weapon sprite declaration can also carry its own `anchor` and `frameAnchor` points. These are weapon-local anchors, independent of the player's `hand_r` anchor.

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

Use these anchor names to replace the corresponding weapon-model joints:

| Sprite representation | Anchor names |
|---|---|
| View sprite | `barrel`, `flash`, `eject`, `guiLight`, `ventLight`, the custom `smoke_joint` name, and custom joint names configured by `weapon_particle`/`weapon_light` entries |
| World sprite | `muzzle`, `flash`, and `eject` |

For example:

```
sprites/weapons/pistol_view
{
    material    textures/sprites/pistol_view
    frameCount  4
    frameRate   12
    playback    loop
    facing      camera
    pivot       bottomCenter

    anchor      barrel    0.52 0.22
    anchor      flash     0.52 0.15
    anchor      eject     0.82 0.30
    anchor      guiLight  0.52 0.18
}

sprites/weapons/pistol_world
{
    material    textures/sprites/pistol_world
    frameCount  4
    frameRate   12
    playback    loop
    facing      upright
    pivot       bottomCenter

    anchor      muzzle  0.78 0.31
    anchor      flash   0.78 0.31
    anchor      eject   0.46 0.38
}
```

The weapon's existing `GetGlobalJointTransform` path is virtual. `idSpriteWeapon` resolves those familiar handles against the current view/world sprite declaration and frame, so projectile launch, muzzle lights, weapon smoke, GUI/vent lights, world muzzle effects, brass ejection, and custom view weapon particles/lights can use sprite anchors without changing weapon gameplay states. Custom `weapon_particle <name>` and `weapon_light <name>` entries resolve their corresponding `<name>_joint` strings through the same view-sprite anchor registry. A missing anchor returns a failed transform rather than treating a sprite handle as an `idAnimator` bone. Anchor handles are rebuilt deterministically from the weapon definition after a save restore.

For example, a weapon definition can use `weapon_particle plasma_mist` with `plasma_mist_joint smoke`, and `weapon_light charge_glow` with `charge_glow_joint guiLight`. The view sprite declaration must then define `anchor smoke ...` and `anchor guiLight ...` (or frame-specific overrides).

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

The sprite actor's logical joint names are looked up through `idActorAnimationState`. Configure every anchor used by gameplay on the appropriate animation declarations. For example, a player weapon definition using `joint_attach "hand_r"` requires a `hand_r` anchor in the active player sprite clip (or a fallback `anchor hand_r ...` in that declaration). The player flashlight's default chest attachment similarly requires a `chest` anchor.

Sprite weapons expose `getViewSpriteEntity()`, `getWorldSpriteEntity()`, `clearViewSprite()`, and `clearWorldSprite()`. Sprite items expose `getBillboardSprite()` and `clearBillboardSprite()`.

Existing render events such as `setModel`, `setSkin`, `setShaderParm`, and `setColor` reach the specialized visual via virtual dispatch. Ordinary entities still use the standard base implementation.

## Save games and multiplayer

- The owning sprite subclass saves/restores its `idSpriteVisual` child reference and, for actor/AI/player variants, the one-state animation controller, mapping tables, and logical joint-name/handle table.
- The child `idSpriteEntity` saves/restores its declaration, frame, timing, rate, playback, facing, dimensions, binding, and visibility.
- Networked sprite children use `networkSync` based on their owner. The sprite entity serializes current playback state in its own snapshots.
- Spawnarg mappings and the order in which logical joint names are first requested must be identical on all peers. Runtime mapping changes, direct child sprite-declaration changes (such as `setSpriteDecl`), and new joint-name requests should be executed deterministically on every peer. New damage-region names from runtime declarations are appended when resolved, so the same declaration changes must be applied on server and clients; the saved mapping tables are not a substitute for synchronized script execution.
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

The base gameplay types do not own sprite declarations, visuals, mappings, or sprite state. They expose generic virtual extension points for animation-state and logical joint queries. `idActor` delegates animation and joint requests to `idActorAnimationState` when a specialized subclass supplies one. `idAnimatedEntity` keeps the native animator implementation, so ordinary actors remain skeletal and do not use the sprite code. Entity binding uses the generic virtual joint-transform path, so both an MD5 bone and a sprite-sheet anchor can be a bind target.

## Current limitations and validation

Sprite playback is one full-body clip. Skeletal head/torso/legs blending, IK, per-bone rotation/position overrides, and ragdoll are intentionally not run for sprite actors. AI focus/look calculations can still use logical anchor positions, but they do not currently deform the sprite; use directional/aim-specific clips and state mappings until pose selection is added. Player body-angle logic still calculates movement-facing state, but its hip-joint rotation and skeletal aim blending are skipped for sprite players. Root-motion deltas from skeletal animations are not used.

Damage zones are now authored directly in sprite declarations and resolve from impact points. Existing `damage_scale <group>` spawnargs and runtime group-scale events remain available for sprite actors. Weapon-local anchors are now supported on both view and world weapon sprite declarations and feed the existing weapon effect/joint-transform path.

The implementation has been updated on `feature/sprite-billboard-renderer`. The source changes have been statically inspected through GitHub, but no local C++ build, runtime test, or passing CI result has been verified. Before merging, build Debug and Release and validate:

- Normal skeletal actor/AI/player behavior remains unchanged.
- `idSpriteActor`, `idSpriteAI`, and `idSpritePlayer` spawn without a skeletal model and play full-body sprite clips.
- AI movement, attack, pain, death, muzzle/flash anchors, particles, emitters, FX, and sound anchors.
- Player movement/prediction, first-person camera anchor fallback, aim targets, flashlight/weapon attachment to `chest`/`hand_r`.
- `bindToJoint`/spawn-bind against both skeletal bones and sprite anchors.
- Frame-specific anchor overrides across looping and one-shot playback.
- Save/load, multiplayer snapshots, and deterministic joint-handle creation.
- Sprite damage-zone rectangle selection, frame-specific overrides, damage multipliers, and pain-group mapping.
- Weapon view/world anchor transforms for projectile launch, muzzle flash, smoke, GUI/vent lights, and eject-brass.
- Sprite weapon view/world visibility and sprite item pickup/respawn.
- Verify camera-facing weapon anchors in the owner's first-person view, then in a mirror and remote view to document the remaining per-view transform limitation.

