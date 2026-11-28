# NS2 Language Tool

[English](README.md) | [简体中文](README.zh-CN.md)

![NS2 Language Tool](assets/preview.jpg)

Version **1.0 beta**. A kaiHEN homebrew for changing the Switch 2 system
language and region independently.

> **Note:** After changing the language, most system UI will not be applied. But new games and system applets will use the new language. On JP-only consoles with 23.0.1 firmware, a restart resets the system language to Japanese while the region stays.

Language and region are separate settings. If a game does not support the
selected language, it uses the region's default language.

## Controls

| Button | Action |
| --- | --- |
| ↑ / ↓ | Move in the focused list |
| ← / → | Switch between language and region |
| A | Apply the selected language and region |
| B | Reset the target / cancel |
| Y | Re-read the current settings |
| + | Exit |

## Debug logging

Create `sdmc:/switch/ns2-lang-tool/debug.cfg` (the contents are ignored) to write `debug.log`. Without this file, the app creates no log files or folders.

## Build

Requirements:

- devkitPro devkitA64
- libounce installed as `$DEVKITPRO/libounce`
- Git submodules initialized

```sh
git submodule update --init --recursive
export DEVKITPRO=$HOME/devkitpro/opt/devkitpro
export PATH="$DEVKITPRO/devkitA64/bin:$DEVKITPRO/tools/bin:$PATH"
make -j4
```

Output:

```text
dist/ns2-lang-tool.nro
dist/ns2-lang-tool.nro.sha256
```

## License

MIT. See `LICENSE` and `THIRD-PARTY-NOTICES.md`.
