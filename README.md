<p align="center"><a href="https://hngamers.github.io/AC2-VR-MOD/"><img src="assets/ivory-hero.jpg" alt="Assassin’s Creed II VR — Animus Ivory" width="100%"></a></p>

<h1 align="center">Assassin’s Creed II VR</h1>

<p align="center"><b>PC VR &nbsp; ◆ &nbsp; Native stereo OpenXR &nbsp; ◆ &nbsp; Direct3D 9 &nbsp; ◆ &nbsp; Quest 3 guide</b></p>

**An unofficial PC VR port by [H_ngamers](https://github.com/hngamers)**

[Visit the Animus](https://hngamers.github.io/AC2-VR-MOD/) · [Controls](docs/controls.md) · [Testing notes](docs/testing.md) · [Changelog](CHANGELOG.md) · [Releases](https://github.com/hngamers/AC2-VR-MOD/releases)

## AC2 VR v4.1 · Out now

AC2 VR v4.1 steadies Ezio’s first-person hands and body during small tracking fluctuations. A brief loss of tracking on one hand holds its last rendered pose for up to 150 ms. The other hand keeps tracking, and the selected outfit stays visible. Native Ezio is the default avatar.

Family Heirloom now supports young Ezio’s first Assassin robes and relaxed fingers. Stationary chest and guard searches use the native animation camera, then return to first person. The HUD update preserves native notification masks and shows contextual messages alongside wrist widgets.

While the hidden pistol is equipped, the left gauntlet, sleeve and palm follow the same wrist pivot and forearm roll. The white-robed avatar also hides the extra armored glove and cuff from the Rome pistol animation. The fingers still curl independently. Hold the left grip to aim, hold the left trigger to charge, and release the trigger to fire.

Choose White robes on the Camera page of the VR settings book for Ezio’s new first-person body, tracked arms and hands. Choose Native to return to the equipped outfit.

With the hidden pistol unlocked and ammunition available, bring your right controller to your chest and hold the right trigger to open the weapon wheel. Point the right stick at the pistol (upper right), then release the right trigger to equip it. Hold the left grip and aim your left wrist at a guard. Hold the left index trigger to charge, then release it to fire. The recorded Rome shot used about three seconds of charge.

One shot brought down an armored guard in the Rome XR Sim test. The clip shows the first-person shot and cuts to a third-person view of the fallen guard. [Watch the Rome test.](https://hngamers.github.io/AC2-VR-MOD/assets/rome-wrist-pistol-v3.mp4)

Young Ezio’s hair and face stay hidden in first person during running and climbing. Third person keeps his full model. The camera now reads its heading from the game camera to prevent scenery jumping between views. Visibility expands during head turns and scales back as the camera catches up. Florence XR simulation covered turning, running and climbing. The hair fix still needs a headset check.

Young Ezio now uses tracked hands and a first-person body in his civilian clothes in Florence. His face and hair are hidden from the first-person camera. Unarmed hits use the same NPC reaction system as melee contact.

With empty hands and triggers released, squeeze both side grips to make fists. Punch with either closed hand. Raise both fists to guard. Release both grips to leave temporary fist mode.

[Mod source and build instructions](mod/) · [Source ZIP](https://github.com/hngamers/AC2-VR-MOD/archive/refs/tags/v4.1.zip)

[Download the Windows mod ZIP](https://github.com/hngamers/AC2-VR-MOD/releases/download/v4.1/AC2.VR.v4.1.zip) · [Installation and support](https://hngamers.github.io/AC2-VR-MOD/#release) · [Standalone VR hub](https://github.com/hngamers/ACVR-HUB)

Use the linked release asset. GitHub’s **Code → Download ZIP** contains the website and mod source.

1. Close the game and back up your saves. In Steam, open **Assassin’s Creed II → Manage → Browse local files**.
2. Extract the **AC2 VR** folder beside **AssassinsCreedIIGame.exe**. Keep the folder name and move older versions aside.
3. Wake the headset and start a compatible 32-bit OpenXR runtime. Double-click **RUN.bat** inside **AC2 VR** and leave it open.
4. Load your save. Click the left stick for first person and the right stick for the Codex. Calibrate under **Camera → T-pose**.

Requires the supported Steam PC executable. The launcher checks its version and leaves conflicting D3D9 mods untouched. Close the game normally before removing the AC2 VR folder.

## Step into Ezio’s Italy

Walk through the streets at Ezio’s eye level, or click the left stick to follow him across the rooftops. Both perspectives use native stereo rendering through OpenXR. Each eye receives a separate view of the game world, while the desktop mirror shows a single eye.

The preview targets the Steam PC edition and a compatible 32-bit OpenXR runtime with tracked controllers. It uses AC2’s Direct3D 9 rendering path. The camera, movement, and equipment features are under active development.

## VR support and known issues

- **VR cutscenes** — In-engine cutscenes are fully functional in VR. During transitions, you may briefly see beyond the scenery or into unfinished areas. This is expected.
- **NPC clipping** — Parts of an NPC’s body or clothing can occasionally clip through one another or appear separated.
- **VR body** — Body tracking is generally stable. You may notice a slight shift even when standing still. A fix is in progress.
- **Hidden blade pistol** — This feature is in early beta and may work inconsistently or fail to respond on some setups.

## Four memories

[Watch the four VR recordings in the Animus](https://hngamers.github.io/AC2-VR-MOD/#memories) or select a preview to open the full clip with sound.

| VR body · 0:06 | Cutscene · Ezio’s birth · 0:28 |
| --- | --- |
| [![Play VR body — Ezio in first person · 0:06](https://hngamers.github.io/AC2-VR-MOD/assets/full-body.jpg)](https://hngamers.github.io/AC2-VR-MOD/assets/full-body.mp4) | [![Play Cutscene — The birth of Ezio · 0:28](https://hngamers.github.io/AC2-VR-MOD/assets/birth.jpg)](https://hngamers.github.io/AC2-VR-MOD/assets/birth.mp4) |
| **Hidden blade · 0:04** | **Ladder climb · 0:15** |
| [![Play Hidden blade — Wrist blades · 0:04](https://hngamers.github.io/AC2-VR-MOD/assets/hidden-blade.jpg)](https://hngamers.github.io/AC2-VR-MOD/assets/hidden-blade.mp4) | [![Play Climbing — Hand over hand · 0:15](https://hngamers.github.io/AC2-VR-MOD/assets/ladder.jpg)](https://hngamers.github.io/AC2-VR-MOD/assets/ladder.mp4) |

### Movement and climbing

Move with the left stick and hold it fully forward to run with Auto Run enabled. In first person, reach above shoulder height with a free hand, hold the trigger and pull down. AC2 picks the available handhold. A Tuscany ladder ascent reached the roof in simulation. Other ledges, contact precision and comfort still need testing.

### Ezio’s body and equipment

You can see Ezio’s body in first person. Ezio’s native clothing follows the active game appearance. A separate simulator test verified all four Rome capes in both eyes. Other armor sets, dyes and story outfits remain unverified.

The first-person weapon wheel uses the game’s inventory. Hold either trigger at your chest, steer with either stick and release to select. In the preview, the minimap and health display move onto the right hand and forearm, with money on the left hand. Wrist alignment and readability still need headset checks.

The combat preview explores contact feedback, guarding, grips and the hidden blades. Direct damage to the exact character touched is unfinished in the Codex preview. Earlier control builds differ.

## The Animus weapon wheel

<img src="assets/wheel.webp" width="390" alt="The AC II wheel over the Rome dock, with the active selection outlined in red">

Bring either controller to your chest and hold its trigger. Move either stick to highlight a slot. Release the opening trigger, then center both sticks. AC II supplies the wheel artwork. Equipment availability depends on the save. Item handling varies by preview build.

## Quest 3 · Touch Plus

[Open the interactive spreads](https://hngamers.github.io/AC2-VR-MOD/#controls) · [Read the text version](docs/controls.md)

![First-person left and right controls](assets/quest/first.png)

<details><summary>Third person</summary>

![Follow camera and contextual actions](assets/quest/third.png)

</details>

<details><summary>Climbing, interactions, equipment and the Codex</summary>

![Gestures and settings](assets/quest/gestures.png)

</details>

## Leonardo’s Codex

<img src="assets/ingame.webp" width="460" alt="Ezio holding the open Camera spread in Tuscany">

Click the right stick to summon a leather-bound settings book. If it appears closed, sweep left across the cover. Hold a free trigger at a page edge and turn it across the spine. Release to finish the turn. Use the left stick to select and adjust settings.

The illustrated guide leads into Camera, Movement and Display. Calibrate your height from Camera, or choose to open the book in front of you from Display. Ezio’s portrait changes with story progress. The game keeps running while you read.

## Changelog

The [live changelog](https://hngamers.github.io/AC2-VR-MOD/#changes) reads the latest entries from [CHANGELOG.md](CHANGELOG.md). The Animus Ivory homepage shows Ezio in his original white robes without a headset. The animation combines two AC2 idle clips retargeted to the upper body with custom wrist checks. The site serves the rendered loop and a still image for reduced motion. The 3 December preview also adds Quest 3 diagrams, a four-tile gallery and [selected development code](examples/README.md).

## Project notes

- [Touch controller reference](docs/controls.md)
- [Rendering, builds and current limitations](docs/technical.md)
- [What was tested and what remains open](docs/testing.md)
- [Website and documentation upkeep](docs/maintenance.md)

## Credits and thanks

VR port and Codex by **H_ngamers**. Thank you to everyone testing the headset builds, sharing footage and reporting what feels off. Your feedback helps shape the next build.

[Support H_ngamers on Ko-fi](https://ko-fi.com/hngamers)

Assassin’s Creed II and its characters belong to Ubisoft. This independent fan project is unaffiliated with Ubisoft. No game executable or save data is distributed here.
