# NS2 Language Tool

[English](README.md) | [简体中文](README.zh-CN.md)

![NS2 Language Tool](assets/preview.jpg)

Version **1.2.0 beta**. A kaiHEN homebrew for changing the Switch 2 system
language and region independently, with an optional kaiHEN plugin that
re-applies your language and region automatically after kaiHEN starts.

> **Note:** After changing the language, most system UI will not be applied. But new games and system applets will use the new language. On JP-only consoles with 23.0.1 firmware, a restart resets the system language to Japanese while the region stays.

Language and region are separate settings. Regions are limited to the five
supported regions (Japan, Americas, Europe, Australia / NZ, Southeast Asia).
If a game does not support the selected language, it uses the region's
default language.

## Controls

| Button | Action |
| --- | --- |
| D-pad ↑ / ↓ or left/right stick | Move in the focused list (holds auto-repeat after 350 ms) |
| D-pad ← / → or L / ZL or R / ZR | Switch between language and region (or Auto menu options) |
| A | Apply the selected language and region (or run the selected menu item) |
| B | Reset the target / cancel / close a menu |
| X | Main screen: open `Set Lang on KaiHEN boot` settings. Confirm dialog: apply now and turn `Set Lang on KaiHEN boot` ON for that target |
| Y | Re-read the current settings |
| + | Exit |

## Set Lang on KaiHEN boot (kaiHEN plugin)

Requires **kaiHEN 1.0.0 or newer** for boot auto-start and live start/stop
from the app. The plugin is bundled inside the NRO, so you only need to
download `ns2-lang-tool.nro`.

Two ways to turn it ON:
- Pick a language and region, press **A**, then in the confirmation dialog
  press **X** (`Apply + Boot ON`). This applies the pair right now and enables
  `Set Lang on KaiHEN boot` for it.
- Press **X** on the main screen to open `Set Lang on KaiHEN boot` settings
  and choose **Enable / update**.

When ON, the plugin is at
`sdmc:/kaihen/plugins/ns2-lang-auto/ns2-lang-auto.nso` and your target pair is
saved in `sdmc:/switch/ns2-lang-tool/auto-lang.cfg` with `enabled = 1` (region
is always `0..4`). After kaiHEN starts, the plugin writes the pair through
`set:sys` using the same safe order as the app (Japanese first when moving to
Japanese, then region, then language) and verifies by reading back. On failure
it retries up to 3 times, then signals ready to kaiHEN and exits immediately.
The header pill shows `Set Lang on KaiHEN boot: <saved language>` (for
example `Set Lang on KaiHEN boot: 简体中文`) when ON, and
`Set Lang on KaiHEN boot: OFF` in muted grey when OFF.

**OFF by default / never auto-starts unless requested in the app:**
- Fresh installs do not create plugin files or config files at all.
- Disabling (or never enabling) writes `flags/manual.flag` (plus `toolbox.json`
  `auto_start: false` for older builds) so kaiHEN does not launch the plugin at
  boot, and sets `enabled = 0` in the config. Even if the plugin is started by
  hand while OFF, it checks `enabled` and exits without touching settings.

**Failure log:** if the plugin fails to open services, write or verify the
language/region, or finds an invalid config, it writes details (step and
`Result` code) to `sdmc:/switch/ns2-lang-tool/auto-lang.log`. The `X` settings
menu also displays this log summary. On a clean run or while OFF, this log
file is deleted and not created.

## Debug logging

Create `sdmc:/switch/ns2-lang-tool/debug.cfg` (the contents are ignored) to write `debug.log`. Without this file, the app creates no log files or folders. The plugin never writes logs.

## Build

Requirements:

- devkitPro devkitA64
- libounce installed as `$DEVKITPRO/libounce` (with `-lkaihen_plugin` in `$DEVKITPRO/portlibs/switch2`)
- Git submodules initialized

```sh
git submodule update --init --recursive
export DEVKITPRO=$HOME/devkitpro/opt/devkitpro
export PATH="$DEVKITPRO/devkitA64/bin:$DEVKITPRO/tools/bin:$PATH"
make -j4
```

Output (the plugin `.nso` is built and embedded into the NRO automatically):

```text
dist/ns2-lang-tool.nro
dist/ns2-lang-tool.nro.sha256
```

## License

MIT. See `LICENSE` and `THIRD-PARTY-NOTICES.md`.
