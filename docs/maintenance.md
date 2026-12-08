# Maintaining the site

The static site lives at the repository root. Update [CHANGELOG.md](../CHANGELOG.md) on main for each change. Use a level-two heading with the date and title followed by plain Markdown bullets. The website reads the four latest entries on load and when the tab becomes visible. It falls back to a built-in entry and a link if GitHub is unreachable.

1. Identify the tested build and update [testing.md](testing.md). Distinguish simulation, headset feedback and pending checks.
2. Update the [controls](controls.md), [technical notes](technical.md), [README](../README.md), and the relevant site text and quick-reference tables.
3. Edit [bindings.json](../tools/bindings.json) for controller changes. With Node, sharp, Georgia and Segoe UI available, run `node tools/quest-guide.cjs`. Review both leaves of each image. Run `python tools/export_codex.py staging` with Pillow to create the three BMPs in a fresh directory. These pages require the expanded book order and texture table in the staged build.
4. Test the desktop and mobile gallery, both sets of controls, Codex tabs, video playback, changelog and links. Publish a playable download only after the release has been verified.

The clips use XR Sim stills. Replace each MP4 and matching WebP poster with approved continuous footage when available. Update the labels in the site and README at the same time. Never commit player saves or local session logs.
