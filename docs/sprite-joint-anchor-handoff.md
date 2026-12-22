# Sprite logical joints — implementation handoff

This file is the detailed continuation note for the sprite billboard work. Read it together with [sprite-billboards.md](sprite-billboards.md) before changing this subsystem.

## Goal and design decision

The sprite gameplay classes keep their real gameplay inheritance:

| Class | Parent | Purpose |
|---|---|---|
| `idSpriteActor` | `idActor` | Generic sprite actor |
| `idSpriteAI` | `idAI` | AI, movement, combat and scripting with a sprite body |
| `idSpritePlayer` | `idPlayer` | Player input, movement and prediction with a sprite body |
| `idSpriteWeapon` | `idWeapon` | First-person and world weapon sprite visuals |
| `idSpriteItem` | `idItem` | Pickup/inventory behavior with a sprite visual |

Do not replace `idAI` or `idPlayer` with a new parallel gameplay hierarchy. Sprite-specific visual and animation state belongs in the specialized subclasses. The generic base classes should only expose implementation-neutral virtual extension points.

A sprite is a complete 2D pose. There is one current full-body clip, not independent head/torso/legs channels. A gameplay “joint” is a named point on the current sprite frame, not an MD5 bone and not a hidden model requirement.

## Current source layout

- `neo/framework/DeclSprite.h/.cpp`: `idDeclSprite` metadata, atlas declarations, pivot, playback/facing, and named anchors.
- `neo/d3xp/SpriteEntity.h/.cpp`: runtime sprite child, playback/frame state, current-frame anchor lookup, and effective world dimensions.
- `neo/d3xp/SpriteVisual.h/.cpp`: composition helper that creates/binds an `idSpriteEntity` child, applies render state, suppresses/restores the owner's mesh, and saves/restores the child reference.
- `neo/d3xp/Actor.h/.cpp`: `idActorAnimationState` interface and actor dispatch for animation and logical joint queries.
- `neo/d3xp/SpriteGameplay.h/.cpp`: `idSpriteAnimationState` and the specialized actor/AI/player/weapon/item classes.
- `neo/d3xp/Entity.h/.cpp`: generic entity joint-provider virtuals and binding through those virtuals.
- `neo/d3xp/ai/AI.cpp`: AI use of logical anchors for aim/focus, muzzle, particle, emitter and FX locations; AI melee hit-point forwarding for sprite damage zones.
- `neo/d3xp/Player.cpp`: player spawn joint lookup, aim targets, bone FX, first-person camera lookup, and guards around skeletal-only body pose/IK/ragdoll operations.
- `neo/d3xp/Game_local.cpp`: radius damage closest-visible point forwarded into sprite damage-region lookup.
- `neo/d3xp/Projectile.cpp`: direct projectile, BFG beam and soul-cube damage impact-point forwarding.
- `neo/d3xp/Weapon.cpp`: weapon melee trace point forwarding and virtual global weapon-joint transform calls.
- `neo/d3xp/SpriteGameplay.cpp`: sprite weapon's view/world anchor-handle registry and transform provider.
- `neo/d3xp/PlayerIcon.cpp`: player head-marker placement with eye-position fallback when the active sprite clip has no `head` anchor.
- `docs/sprite-billboards.md`: main system guide and current limitations.

## Declaration syntax and coordinates

Anchors are part of the sprite declaration:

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
    anchor      eyes    0.50 0.21
    anchor      chest   0.50 0.42
    anchor      hips    0.50 0.75
    anchor      muzzle  0.61 0.37
    anchor      hand_l  0.31 0.55
    anchor      hand_r  0.69 0.55

    frameAnchor 2 muzzle 0.77 0.34
    frameAnchor 3 hand_r 0.73 0.51
}
```

Contract:

- Coordinates are normalized to one atlas cell, not the entire atlas.
- `(0, 0)` is the upper-left; `(1, 1)` is the lower-right.
- `anchor <name> <x> <y>` is the declaration-wide fallback for that name.
- `frameAnchor <frame> <name> <x> <y>` overrides the fallback on one zero-based animation frame.
- Exact frame entries take precedence over fallback entries.
- The parser rejects out-of-range normalized coordinates and frame indices.
- The frame index is the sprite animation frame/current atlas column. Directional atlas rows are chosen per rendered view and are not currently represented independently in gameplay anchor queries.
- The declaration/material pivot and effective world width/height are used to convert the anchor to world space.

Declare the names required by gameplay on every clip that needs them, either as a global fallback or as a frame-specific point. For example, an AI definition that uses `muzzle`, `flash`, `head`, `chest`, or `sound` must have the corresponding anchor on its active sprite clip. A player attachment using `hand_r` needs that anchor on the clip active while the attachment is being positioned. Missing anchors cause the transform query to return false; call sites with a valid fallback use the actor root or eye position instead.

## Animation-state adapter and joint-query flow

`idActorAnimationState` is the neutral interface. `idSpriteAnimationState` implements its one-state clip behavior and logical joint provider.

Current extension contract includes:

- `GetJointHandle(name)`: allocate/find a stable per-instance handle for a logical joint name.
- `GetJointName(handle)`: reverse lookup for diagnostics.
- `GetJointWorldTransform(handle, time, origin, axis)`: resolve the current declaration/frame anchor to a world transform.
- Entity-level `GetJointName(handle)` delegates to the animation-state adapter or the native animator, just like handle lookup and transform queries.
- Existing methods for script state, full-body clip selection, idle/once/cycle, completion, enable/disable, mappings and animation length.

The handle is an index into `idSpriteAnimationState::jointNames`, not an animator index. The names and their order are serialized with the animation state. Requests can register a name before the currently selected clip supplies that anchor; the transform will return false until the active declaration has it.

The generic path is:

1. `idEntity` defines virtual `GetJointHandle`, `GetJointName`, and `GetJointWorldTransform` methods. Its default implementation reports no joints.
2. `idAnimatedEntity` implements those methods with its normal `idAnimator`.
3. `idActor` delegates to `GetAnimationStateAdapter()` when a specialized animation state exists; otherwise it calls the inherited skeletal implementation.
4. `CanModifyJointTransforms()` reports whether the entity supports skeletal joint mutation. It is true for normal `idAnimatedEntity` and follows `UsesSkeletalAnimationChannels()` for actors. The inherited joint-mutator script events are no-ops for sprite actors so a logical anchor handle is never accidentally passed to `idAnimator::SetJointPos/SetJointAxis`.
4. `idSpriteActor`, `idSpriteAI`, and `idSpritePlayer` supply their owned `idSpriteAnimationState`.
5. `idEntity::BindToJoint`, spawn-bind joint resolution, and `GetMasterPosition` use the generic virtual path. A bound child therefore follows either an MD5 bone or a sprite anchor.

This keeps the base gameplay code independent of sprite declarations. Normal skeletal actors continue to use the original animator behavior.

## World-transform calculation

The active anchor is resolved from the sprite declaration for the current playback frame. Effective dimensions come from material frame dimensions and units-per-pixel, with runtime sprite width/height overrides where available.

The child visual is bound to its owner. Its physics origin is the local bind offset, so the implementation converts that offset into world space before adding the normalized anchor displacement:

```
worldOrigin = ownerRenderOrigin + localVisualOffset * ownerRenderAxis
worldOrigin += spriteRight * (anchorX - pivotX) * spriteWidth
worldOrigin += spriteUp    * (pivotY - anchorY) * spriteHeight
```

The current gameplay transform uses the owner's render-space right/up axes. This is appropriate for upright/directional sprites and world gameplay attachment points. A camera-facing billboard can rotate differently for each view, so view-specific anchor projection is not implemented. Avoid depending on camera-facing anchors for world-space attachments until a render-view-aware transform design is added.

The lookup can also resolve the default/mapped declaration before the child visual has been spawned. In that case it uses frame zero, material-derived dimensions plus `sprite_width`/`sprite_height` spawnarg overrides, and `sprite_offset`. This supports spawn-time joint attachments without creating a hidden skeletal model.

## Gameplay paths already routed

### Entity binding and actor attachment

- String-based `BindToJoint` resolves the name through the parent entity's virtual provider.
- `GetMasterPosition` asks the parent for a world-space joint transform, so bound children follow the current sprite frame.
- Spawn `bindToJoint` resolution uses the same generic provider; `bindanim` sampling remains a skeletal-only operation.
- `idActor::Attach` resolves the actor joint through the provider and uses the returned world transform. Sprite actors do not ask for a skeletal animation channel.

### AI

The AI code now uses the provider for relevant anchor names and transforms, including look/focus/orientation, flash/muzzle, particle, emitter and FX locations. Missing sprite muzzle/focus transforms use root/eye fallbacks where possible. The no-model attack-offset table contains a zero entry so the AI's usual animation-number-zero lookup is valid.

Skeletal-only operations are gated for sprite actors where inspected: walk-IK initialization/clearing/script events, joint-axis/joint-position edits, head-eye joint modification, ragdoll, model-death mesh replacement, hidden animation servicing and root-motion extraction. Sprite AI movement deltas therefore do not come from MD5 root motion.

### Player

Player hip/chest/head handle initialization, AI aim targets, bone-triggered FX, the optional camera-joint first-person view, and the player head marker use the generic provider. If the optional camera anchor is absent, first-person view falls back to the normal view position; if the active clip lacks a head anchor, the player marker uses the eye position. Hip rotation, torso/legs synchronized animation weights, skeletal joint clearing, walk-IK calls and ragdoll are guarded for skeletal players only.

## Intentional behavior differences and unfinished work

These are not hidden-skeleton requirements; they are capabilities that still need sprite-specific design:

- **Look articulation:** AI focus/look calculations can consume anchor positions, but joint rotation and eye-joint position edits are skipped. Skeletal joint-mutator script events are intentionally inert for sprite actors. Use directional/aim-specific clips and state mappings until a sprite pose-selection mechanism consumes look angles.
- **Player pose selection:** player movement computes turning/body-angle state, but hip rotation and 3-channel animation-weight blending are skipped. Map movement/aim/crouch states to full-body clips or add a compact sprite pose-selection layer.
- **Root motion:** there is no skeletal root-motion delta. Sprite AI movement uses its normal movement physics/path logic.
- **Ragdoll/IK:** not available for sprite characters. Use sprite death/knockback animation and normal physics movement.
- **Damage zones:** sprite rectangles now select a named damage group and existing damage multiplier. They do not create collision geometry; the actor's standard physics bounds still determine the hit. The damage-point projection currently uses the owner's canonical gameplay plane, not a particular observer's camera-facing plane.
- **Directional anchors:** renderer direction rows are view-dependent; the current anchor system tracks the playback frame/column only.
- **Camera-facing anchor projection:** not view-dependent yet. Prefer upright/directional for gameplay anchors.
- **Weapon-local anchors:** implemented through `idSpriteWeapon::GetGlobalJointTransform`, separately from the actor animation-state adapter. View effects use the owner's first-person view basis; world effect transforms are canonical to the owner's current view and are not exact for mirror/security-camera/remote views.
- **Network determinism:** both peers must create logical handles in the same order. Keep spawnargs and script paths deterministic, and test bind snapshots after load/join.

## View-dependent billboard anchors — design boundary

The renderer's current billboard basis is built inside `neo/renderer/Model_sprite.cpp` for each `viewDef`. For camera-facing sprites it uses the active `renderView.viewaxis[1]` and `viewaxis[2]` as right/up. For upright/directional sprites it derives world-up from the sprite entity axis and projects the active view-right vector onto that up plane, with fallbacks. Directional sprites also select an atlas row using the active view origin. Mirrors can flip the right vector.

Consequently, a normalized anchor such as `flash = (0.5, 0.2)` has a stable location on the texture frame, but not one universal world-space position for a camera-facing billboard. A mirror, security camera, remote player view, or other scene view can produce a different billboard plane. The renderer knows the correct plane because it has the current `viewDef`; a gameplay actor generally does not.

Keep two contracts separate:

- **World/gameplay anchor:** one authoritative world transform for physics, projectile simulation, entity binding, server-side damage, AI and networked state. This cannot vary with the observer's camera.
- **View anchor:** a transform evaluated for a particular render view, used only for view-specific visual placement such as 2D muzzle flashes, overlays, attachment quads, and other render-only effects.

A future API could look like:

```cpp
bool GetWorldAnchorTransform( const char* name, int time, idVec3& origin, idMat3& axis ) const;
bool GetViewAnchorTransform( const renderView_t& view, const char* name,
                             idVec3& origin, idMat3& axis ) const;
```

The view variant must take the render view explicitly and use exactly the same basis, mirror flip, pivot, facing mode, and directional-row selection as `Model_sprite.cpp`. Do not implement it by reading a global current camera or by calling a separate approximation from gameplay code. The clean long-term design is a shared billboard-basis helper used by both the renderer's vertex generation and the view-anchor query, so the quad and its anchors cannot drift apart.

Do not use a view anchor to launch an authoritative projectile or move a physics attachment. Those operations must use the world/gameplay transform. A camera-facing world sprite cannot have one single muzzle world point that simultaneously matches every observer's camera plane. For world gameplay weapons, prefer `upright`/directional sprites and a canonical owner-facing basis. For a purely visual muzzle flash that must sit exactly on a camera-facing sprite in every view, submit a view-local render effect using that view's anchor rather than spawning one shared world light entity.

Current status: the generic actor anchor transform uses the owner's render-space right/up axes, and sprite-weapon effects use the owner's current view as their canonical basis. This is adequate for the owner's first-person weapon view and predictable world gameplay, but it is not a general per-render-view anchor API. The renderer remains authoritative for the actual billboard geometry in mirrors and remote views.

## Sprite damage regions

Damage regions are rectangles in the same normalized per-frame coordinate system as sprite anchors. They are not skeletal joints and do not require an animator.

```
sprites/monsters/imp_idle
{
    material    textures/sprites/imp_idle
    frameCount  4

    damageZone  head   0.36 0.08 0.28 0.22
    damageZone  chest  0.24 0.30 0.52 0.30
    damageZone  legs   0.32 0.62 0.36 0.36

    frameDamageZone 2 head 0.39 0.06 0.24 0.20
}
```

Syntax:

- `damageZone <name> <x> <y> <width> <height>`: fallback region for every frame.
- `frameDamageZone <frame> <name> <x> <y> <width> <height>`: region override for one zero-based frame.

The rectangle uses normalized top-left coordinates. The parser validates that the rectangle remains within 0..1 and has positive width and height. Frame-specific entries are tested before fallback entries. If regions overlap in the same pass, the first matching declaration entry wins.

The region name is also the damage group. Use names such as `head`, `chest`, and `legs` to preserve existing `damage_scale head` spawnargs and pain group naming. `idSpriteAnimationState` pre-registers the region names from the default declaration and all spawnarg animation/state mappings in deterministic order; runtime mappings register additional names when added. It serializes the name/scale table. This avoids making network damage-location integers depend on which body region happened to be hit first on one peer. The adapter supplies the group name and damage multiplier to the normal `idActor::Damage`/pain path. Existing runtime `setDamageGroupScale`, `setDamageGroupScaleAll`, and `getDamageGroupScale` events are routed through the adapter.

Impact-point routing currently covers projectile direct hits, BFG beam hit points, soul-cube direct hits, radius damage's closest visible point, weapon melee traces, and AI melee traces/direct-damage centers. Calls without a meaningful world hit point continue using their legacy fallback location.

The hit point is projected into the actor's owner-facing gameplay plane using the current frame's pivot and dimensions. This is intentionally not a renderer-view-specific projection: a camera-facing billboard may occupy a different plane in a mirror or remote view. Use upright/directional gameplay sprites for reliable hit-zone mapping until a view-aware trace/render contract is introduced. The rectangles only choose a damage group/multiplier; they do not create separate collision geometry or narrow the actor's existing physics clip bounds.

## Weapon-local sprite anchors

Weapon declarations reuse `anchor`/`frameAnchor` in the view and world sprite declarations. These anchors are distinct from the player's attachment point (for example, the player's `hand_r` anchor used by `joint_attach`).

View weapon anchors registered by `idSpriteWeapon`:

- `barrel`: projectile launch and weapon-smoke origin.
- `flash`: muzzle light origin.
- `eject`: brass ejection origin.
- `guiLight`: weapon GUI light origin.
- `ventLight`: weapon vent/nozzle light origin.
- A custom anchor named by the weapon definition's `smoke_joint`.
- Any additional view anchor named in a `weapon_particle` or `weapon_light` entry's corresponding `<name>_joint` spawnarg.

World weapon anchors:

- `muzzle`: world-model muzzle/barrel point.
- `flash`: world muzzle-light point.
- `eject`: world eject point.

`idWeapon::GetGlobalJointTransform` is virtual. `idSpriteWeapon` registers stable name handles for the configured sprite declarations and resolves the current declaration/frame anchor to an origin and basis. Existing `idWeapon` features call this virtual path, so projectile launch, muzzle lights, smoke, GUI/vent lights and brass ejection can use the sprite anchors without adding a second firing/effect implementation. Missing sprite anchors return a failed transform; their handles are not sent to the underlying `idAnimator`.

The view weapon uses `viewWeaponOrigin/viewWeaponAxis` for its parent transform. Camera-facing view anchors use the owner's current first-person view right/up axes. Upright/directional anchors project the current view-right vector onto the sprite's world-up plane, matching the renderer's current billboard basis for that view. The world weapon uses the world anchor entity's render origin/axis and the owner's current view for its horizontal billboard projection. This is the canonical owner-view transform for gameplay weapon effects, not an exact per-render-view result for mirrors, security cameras or other spectators. A world sprite whose muzzle effect must match every observer's camera-facing quad needs a separate render-view-aware light/effect path.

Anchor handles are rebuilt deterministically after a save restore from the weapon definition. Clearing a sprite view/world visual clears its sprite handle map and restores any remaining model-backed weapon joint handles.

## Save and multiplayer notes

- `idSpriteAnimationState::Save/Restore` serializes the joint-name table and damage-zone name/scale table after the animation/state mapping tables.
- `idSpriteVisual` saves/restores the child entity link.
- `idSpriteEntity` owns its current declaration, frame/playback timing, rate, facing, dimensions, binding and snapshot playback state.
- Anchor and damage-region coordinates live in decl data and are expected to be identical on all peers.
- Weapon view/world anchor name tables are rebuilt from the active weapon definition in a fixed registration order after restore.
- Damage-zone names from the default sprite declaration and all spawnarg animation/state mappings are pre-registered deterministically before gameplay hits. Runtime-added mappings and direct child `setSpriteDecl` changes must still be applied identically on server and clients so newly introduced region names are appended in the same order.
- Logical joint names are allocated on first request, so attachment/effect joint requests must execute deterministically on each peer.
- Weapon view/world anchor tables, including custom `weapon_particle`/`weapon_light` names, are rebuilt from the weapon definition in a fixed order after restore. The base weapon restores its particle/light records, then the sprite weapon rebinds their numeric joint handles.
- The saved actor damage-region and joint-name tables preserve handles across save/load; they do not themselves synchronize arbitrary runtime script execution.
- Existing save files from before the anchor-table serialization change are not guaranteed to be compatible with this development branch.

## Suggested next session

1. Read `docs/sprite-billboards.md` and this file first. Confirm the target branch is `feature/sprite-billboard-renderer`.
2. Inspect current implementations in `DeclSprite.*`, `SpriteEntity.*`, `SpriteGameplay.*`, `Actor.*`, `Entity.*`, `ai/AI.cpp` and `Player.cpp` before editing; branch contents may have changed since this note.
3. Build Debug and Release with the project's supported Visual Studio configuration. Fix compile errors before expanding features.
4. Add a small atlas/declaration test with multiple anchors, one `frameAnchor` override, several `damageZone` regions, and one `frameDamageZone` override. Verify attachment and impact classification as the sprite advances.
5. Test an `idSpriteAI` without any skeletal model: spawn, move, target, fire using `muzzle`, emit `flash`/particles, play pain/death, save/load.
6. Test an `idSpritePlayer` with `head`, `chest`, `hips`, `camera`, `sound`, and `hand_r`; verify flashlight/weapon attachment and first-person fallback.
7. Test a sprite AI/player damage region with projectile, BFG beam, splash, melee, and group-scale events.
8. Test a sprite weapon view declaration with `barrel`, `flash`, `eject`, and `guiLight`, plus a world declaration with `muzzle`, `flash`, and `eject`. Verify projectile path, muzzle lights, smoke, GUI/vent lights, and brass ejection.
9. Test a camera-facing sprite weapon in first-person, mirror and remote views. Record which effects are intentionally canonical to the owner's view and which need a render-view-aware implementation.
10. Test entity script `bindToJoint` and spawnarg `bindToJoint` on both a normal skeletal entity and a sprite entity.
11. Test multiplayer snapshot consistency and deterministic logical handle creation.
12. Keep ordinary skeletal actor/AI/player behavior unchanged.

No successful local build or runtime test has been recorded for this work yet. Treat all changes as needing compiler/runtime verification before merge.
