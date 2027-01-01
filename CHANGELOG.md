# Development log

## 1 January 2027 · AC2 VR v4.1

AC2 VR v4.1 steadies Ezio’s first-person hands and body during small tracking fluctuations. A brief loss of tracking on one hand holds its last rendered pose for up to 150 ms. The other hand keeps tracking, and the selected outfit stays visible. Native Ezio is the default avatar.

On the Family Heirloom save in XR Sim, both native palms showed zero measured drift over 29 seconds standing and 27 seconds walking with the controllers held still. The run averaged 26 and 28 submitted frames per second, respectively, at 2112 × 2304 per eye. Physical Virtual Desktop headset smoothness remains unverified.

## 30 December 2026 · AC2 VR v4.0

Family Heirloom now supports young Ezio’s first Assassin robes and relaxed fingers. Stationary chest and guard searches use the native animation camera, then return to first person. The HUD update preserves native notification masks and shows contextual messages alongside wrist widgets.

## 23 December 2026 · AC2 VR v3.1

- While the hidden pistol is equipped, the left gauntlet, sleeve and palm follow the same wrist pivot and forearm roll. The white-robed avatar also hides the extra armored glove and cuff from the Rome pistol animation. The fingers still curl independently. Hold the left grip to aim, hold the left trigger to charge, and release the trigger to fire.

## 23 December 2026 · AC2 VR v3.0

- Choose White robes on the Camera page of the VR settings book for Ezio’s new first-person body, tracked arms and hands. Choose Native to return to the equipped outfit.
- One shot brought down an armored guard in the Rome XR Sim test. The clip shows the first-person shot and cuts to a third-person view of the fallen guard.
- With the hidden pistol unlocked and ammunition available, bring your right controller to your chest and hold the right trigger to open the weapon wheel. Point the right stick at the pistol (upper right), then release the right trigger to equip it. Hold the left grip and aim your left wrist at a guard. Hold the left index trigger to charge, then release it to fire. The recorded Rome shot used about three seconds of charge.

## 9 December 2026 · AC2 VR V.2.1 Hotfix

- Young Ezio’s hair and face stay hidden in first person during running and climbing. Third person keeps his full model.
- The camera now reads its heading from the game camera to prevent scenery jumping between views. Visibility expands during head turns and scales back as the camera catches up. Florence XR simulation covered turning, running and climbing. The hair fix still needs a headset check.

## 9 December 2026 · AC2 VR V.2.1

- First-person rendering now keeps more of the surrounding street visible during head turns and shares depth settings across matching scenery draws. This targets disappearing buildings and flickering surfaces when playing as young Ezio in Florence.
- XR simulation showed the Florence market and buildings in both eyes after switching views. Side and rear views were checked. Headset confirmation is pending. The wider view may cost performance.

## 9 December 2026 · AC2 VR V.2

- Restored first-person body proportions, arm tracking and VR hands for young Ezio in his civilian clothes. V.1 missed this model because the mod only recognized his later outfit.
- Physical melee combat works with bare fists. A tracked punch triggers the NPC's hit reaction and reduces their health without a second swing from Ezio.
- XR simulation confirmed body tracking in Florence and Tuscany. Two NPCs each went from 6 health to 2 after a punch. Headset confirmation is pending.

## 8 December 2026 · AC2 VR V.1 released

- Download the Windows mod from the release section and launch it with RUN.bat.
- First-person combat turns up to 18% faster at full stick deflection. Fine adjustments and third-person turns keep their original speed.
- Updated near-eye clipping and joint alignment for separate NPC clothing and leg meshes. Headset feedback is welcome.

## 3 December 2026 · Ezio’s original outfit and idle motion

- The homepage shows Ezio without the headset. His glove, harness and bracers now use the original leather and steel texture.
- The loop combines upper-body movement from two AC2 standing idles with custom wrist checks and cloth motion. It pauses offscreen and has a still image for reduced motion and incompatible browsers.
- Only the rendered animation and still are published. The extracted meshes, textures and motion tracks stay local.

## 3 December 2026 · Ezio in 3D

- The Ivory homepage now renders a custom articulated Ezio in WebGL 2. He shifts his weight, looks down and checks each hidden blade in a 16-second loop.
- The visor follows his hood. Pause motion and reduced motion stop the 3D animation. Browsers without WebGL 2 retain the illustrated scene.

## 3 December 2026 · Animus Ivory motion

- Ezio wears an ivory Quest 3 visor under his hood. He shifts his weight and glances at his wrist as white lines travel across the skyline.
- Use Pause motion to hold the scene still. The page starts paused when your device requests reduced motion.

## 3 December 2026 · Quest 3 field guide

- Added illustrated Touch Plus maps for both perspectives and a spread for gestures, equipment and the Codex.
- Added a two-by-two video gallery, a native wheel close-up, technical notes and a Ko-fi thank-you.
- Shared Python, C++ and HLSL examples from development. Vendor protection is an offline test only.

## 3 December 2026 · Website preview

- Added four showcase designs and four XR Sim still montages.
- Documented native stereo OpenXR, camera switching, the chest wheel, climbing and Leonardo’s Codex.
- Separated the Codex preview from earlier headset and experimental outfit results.
- Recorded the Rome cape comparison and the Tuscany ladder test.

No playable build was published with this update.
