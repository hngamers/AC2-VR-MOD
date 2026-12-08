# Inside the AC II VR preview

These files show selected parts of the development build. They are not a complete mod or a standalone build system.

| Example | What to look for |
| --- | --- |
| [Stereo submission](stereo_submission.cpp) | The renderer gives each eye its own pose, field of view and swapchain. Frames without gameplay draws use a shared menu quad. |
| [Climbing](climbing.cpp) | A tracked hand pull requests native movement. The most recent pull takes priority and lost tracking expires. |
| [Codex](codex.cpp) | Hand-relative transforms, opening the book and turning pages. |
| [Display shader](display.hlsl) | The per-eye display pass bounds the sharpened result by nearby samples. |
| [Menu test input](menu_input.py) | A menu-only adaptation of our Windows input helper. It checks the foreground game path, bounds the press and releases it in a finally block. |
| [Codex artwork](../tools/quest-guide.cjs) | Generates three spreads from [the control labels](../tools/bindings.json) using Node and sharp. |
| [Texture export](../tools/export_codex.py) | Python and Pillow convert the PNGs into verified 24-bit BMP pages for the staged Codex. |
| [Vendor rule test](vendor_policy.cpp) | An isolated C++17 test describing who can receive interaction requests. It has no connection to live AC2 actors. |

The first three files are C++ excerpts with dependencies on the surrounding renderer, input state and OpenXR session. The Python input excerpt expects the original game-relative directory layout. Running it in a website checkout will not target the game.

The project does not include Ubisoft game binaries, save data or a downloadable VR release.
