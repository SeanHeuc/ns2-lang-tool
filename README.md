# NS2 Language Tool

![NS2 Language Tool](assets/preview.png)

Version **1.0 beta**. A kaiHEN homebrew for changing the Switch 2 system
language and region independently.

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
