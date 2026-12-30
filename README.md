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
| ↑ / ↓ | Move in the focused list (or the Auto menu) |
| ← / → | Switch between language and region |
| A | Apply the selected language and region |
| B | Reset the target / cancel / close the Auto menu |
| X | Open the auto-language plugin settings |
| Y | Re-read the current settings |
| + | Exit |

## Auto language at boot (kaiHEN plugin)

Requires **kaiHEN 1.0.0 or newer** for boot auto-start and live start/stop
from the app. The plugin is bundled inside the NRO, so you only need to
download `ns2-lang-tool.nro`.

1. Choose the target language and region on the main screen.
2. Press **X** to open the Auto menu.
3. Select **Enable / update auto setting** and press **A**.

Enabling copies the plugin to
`sdmc:/kaihen/plugins/ns2-lang-auto/ns2-lang-auto.nso` and writes your saved
pair to `sdmc:/switch/ns2-lang-tool/auto-lang.cfg` (only 0..4 region values
are ever written). On every kaiHEN startup, kaiHEN launches the plugin after
startup is over; the plugin reads the config, writes the language and region
through `set:sys` using the same safe order as the app, and then idles with
no CPU work and no log files. When you enable it from the app, it also starts
(or restarts) immediately so you do not need to reboot first.

To turn it off, press **X** and choose **Disable auto at boot**. This creates
`flags/manual.flag` (and `toolbox.json` with `auto_start: false` for older
builds) and stops the running plugin. Disabling never deletes your settings.

Folders and files under `sdmc:/kaihen/plugins/ns2-lang-auto/` and
`sdmc:/switch/ns2-lang-tool/auto-lang.cfg` are created only when you enable
the plugin; they are never created by default.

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
