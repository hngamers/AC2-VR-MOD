# Rendering and build notes

[Overview](../README.md) · [Controls](controls.md) · [Test record](testing.md)

## From game camera to headset

The Steam PC build uses Direct3D 9. The VR renderer uses tracked head poses, eye offsets and each eye’s projection to draw two views of the game scene. It submits them as an OpenXR stereo projection layer. The desktop mirror presents one eye. Menus and loading screens require separate treatment from gameplay.

Both camera modes use the same stereo path. First person anchors the view near Ezio’s head. Third person retains a follow camera. Fast turns can reveal late scene loading. Reflections, water, clouds and loading-screen alignment need checks in a physical headset.

## Preview scope

The active Codex preview and earlier headset build have different input behavior. The Codex preview tests first-person contact feedback. It does not directly apply damage to the specific NPC touched. The earlier build used native attack input. Results from one build should not be carried over to another without retesting.

The first-person rig uses the native clothing meshes. V.2 adds the civilian doublet, trousers, sleeves and hands seen in Florence. Matching depends on the active mesh and player position. Other story costumes still need verification.

## Runtime and distribution

Development targets a compatible 32-bit OpenXR runtime, tracked controllers and a licensed Steam PC copy. Runtime support varies. A public compatibility list, verified package, installation instructions and rollback steps are pending. This site contains no mod DLLs or game files.

## Presentation and input

The [frame submission excerpt](../examples/stereo_submission.cpp) shows the two projection views and the shared quad used when no stereo scene draws are available. The display pass uses local contrast sharpening with neighborhood bounds. The game mirror shows one view. These implementation details do not guarantee headset clarity or a particular frame rate.

The [Codex](../examples/codex.cpp) is positioned relative to the tracked hands and rendered into each eye. The [climbing excerpt](../examples/climbing.cpp) turns tracked hand displacement into movement requests while AC II retains control of the hold and collision. Grip poses and optional hand joints depend on runtime support.
