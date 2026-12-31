# Scene objects and sound sources

A game publishes an immutable `SceneSnapshot` at a committed step. The epoch
marks continuity across publications. A slot and generation identify a live
part. An asset key selects its original art, an animation key and clock select
a replacement frame, and the vector preserves painter order. A parent defines
relative coordinates. An owner groups parts that a replacement may claim.
The engine resolves these relationships. It never writes to the game records.

`SoundEmitter` binds to the same identity. At the cue it takes the published
world position, including parent offsets. The client can leave it at that
position or update it with new snapshots. If an observed object disappears,
is replaced by a new generation or belongs to an old epoch, the emitter holds
the last point. An unplaced cue stays centered. The client chooses its listener,
distance curve and pan law. Playback, including replacement tails, never
changes logical cue lifetimes.

## UGH, Overkill and Dave

UGH publishes actors, request signs and rain in painter order. Its keys carry
role, pose and facing. Signs use parent-local offsets. The composer owns the
cave, palette, playfield clip and waterline. The game owns terrain contact, rain
and water clocks, ADLX cue order and music fades. A second mix can place effects
independently of the song while the shared-chip mode retains the original
voice-borrowing behavior.

Overkill already has a scene for the hull, exhaust, beam and other actors.
Its ground scroll and whole-beam rules stay with the client. A speaker effect
has a single emitter because the original speaker has one effect channel.
Dave keeps tile joins, XOR coverage and the explosion clock. Its publication
already carries the art and phase needed to replace the explosion.

## Prehistorik 2

Map its `SceneSprite` slot and generation to `VisualId`. Authored level
objects have separate keys that can identify the same object in wide-margin
and ordinary draws. Preserve these keys independently of the visible frame so
motion matching survives a change of representation. Keep the viewport, tiles,
iris and snow layers in the client. Publish camera cuts and checkpoint resets
explicitly instead of trying to infer them from coordinates.

The gorilla's placement solver supplies the anchors for its five parts.
Translate its named roles into an owner and parent relationships while
preserving the actual slot order. The arm swap changes that order without
changing ownership. A complete replacement may collapse only the parts that
are contiguous and compatible in the draw stream. The game retains joint
selection, attack contacts, black and flash passes, terrain foreground and the
clock for each effect.

## Aladdin

Use the actor's spawn generation and world anchor as the root identity.
`ActorPieceId` distinguishes pieces within a frame. A piece ordinal reused
in another frame does not yet identify a hand or garment. Preserve pose-local
roles until the animation and art tables establish stable cross-frame parts.
Keep piece flips, clip, palette bank and priority with each submission.

The game owns which opaque pixel wins when sprites overlap and how those
sprites interact with scrolling planes. In particular, its first winning
pixel cannot be reproduced by reversing a conventional sprite batch. A
replacement needs coverage for all contributing pieces and wide-margin draws.
Palette pulses, multi-part pose selection, layer priorities and foreground
masks remain game-specific data interpreted by its presenter.

## Rayman

Rayman's `render/object_scene.hpp` publishes root visuals along with
`SceneActor` and ordered `ActorPart` records. The root gives the engine a
target for movement and sound. Its parts retain image identity, geometry,
reflection, palette bank, transparency and clipping. The client can bind
part assets independently. Use the existing owner and rider/platform
relationships to preserve composition and attachment without inferring
a joint from an image number.

Keep the map-window snapshot, parallax bands, foreground masks and HUD in
Rayman's renderer. Its firefly light clip and modal plasma operate on the
world or screen as a whole. The game remains responsible for those effects
and for advancing their clocks. Use the published scroll origin and scene
sequence for camera cuts. Screen-space actors keep their own coordinate
domain when the viewport widens.
