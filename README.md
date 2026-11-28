# NS2 Language Tool

Version **1.0 beta**. A kaiHEN homebrew for changing the Switch 2 system
language and region independently.

The UI is laid out in a 1280×720 logical space and rendered into a framebuffer
that follows the console's default display resolution, up to 2560×1440.
Handheld and 1440p outputs are native; a 4K output falls back to 1080p, which
the compositor scales by 2x. Rounded shapes use analytic anti-aliasing, and text is rasterized
from the console's `pl:u` shared fonts at the output pixel size with
`stb_truetype`. The supplied logo is embedded as premultiplied RGBA generated
from `assets/logo.png`; no image decoder is linked into the NRO. No font atlas
or SD-card font is required.
`third_party/kaihen` and `third_party/stb` are git submodules, not copied
headers.

## What it does

- Reads the current system language and region through the `set` service.
- Lets the user choose a language and region independently.
- Writes both through the HEN `set:sys` session:
  - `set:sys` command 0: `LanguageCode` (8-byte string)
  - `set:sys` command 57: `RegionCode` (u32)
- Re-reads the pair before writing and refuses if it changed after the
  confirmation opened.
- Verifies each write with a readback and attempts to restore the original
  pair if a write or verification fails.
- Writes a small diagnostic log to `sdmc:/switch/ns2-lang-tool/last.log`.

Language and region are separate settings. Changing region is not required to
change the language. Region participates in system UI resource selection and
can affect regional agreements, parental controls, and game content; the
Nintendo eShop country is the Nintendo Account country, not this setting.

Some system UI builds only ship Mals resources for a subset of language/region
pairs. This app does not reject a pair: if the exact pair has no entry, the
system UI uses its own fallback. The confirmation screen warns about this.

## Controls

```text
↑ / ↓       move in the focused list
← / →       switch between language and region
A           open the confirmation
B           reset target to current / cancel
Y           re-read current settings
+           exit
```

## Build

Requirements:

- devkitPro devkitA64 (Switch 2 devkit)
- libounce (installed as `$DEVKITPRO/libounce`)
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

The submodules are pinned in `.gitmodules`. Update them explicitly when
needed:

```sh
git submodule update --remote third_party/kaihen third_party/stb
```

## Layout

```text
src/main.c       framebuffer, input loop
src/app.c        state machine, target selection, apply/rollback
src/settings.c   kaiHEN session, set/set:sys IPC
src/ui.c         scaled layout, anti-aliased shapes, logo compositing
src/font.c       pl:u shared fonts + stb_truetype glyph cache
src/logo_rgba.h  premultiplied RGBA generated from assets/logo.png
```

## Why this avoids the old ns2jb black screen

The old ns2jb path changed only the language while the RPC host still held a
retained FS endpoint. The Controller Applet then cold-opened a new Mals pack
through that held FS state and hung before the game could start.

This app runs under kaiHEN and uses HEN's `set:sys` clone. It never holds,
swaps, or patches ns2jb's FS endpoint, so the Controller Applet opens Mals
through the normal FS stack. It also writes the region you choose instead of
deriving a region from the language.

## License

MIT. See `LICENSE` and `THIRD-PARTY-NOTICES.md`. The MIT license covers this
project's own code and assets. The git submodules and devkit libraries retain
their own licenses.
