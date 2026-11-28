# Third-party notices

The root MIT license does not replace the licenses of the components below.

- **kaiHEN / libkaihen** — `third_party/kaihen` git submodule, ISC.
  Only the client API headers are compiled into this app; the HEN/RO service
  implementation is not part of the NRO.
- **stb_truetype** — `third_party/stb` git submodule, public domain / MIT
  (dual licensed). Used to rasterize glyphs from the console's shared fonts.
- **libnx / libounce** — linked from the devkitPro Switch 2 devkit, ISC.
- **devkitPro toolchain** — GCC/newlib runtime libraries are linked into the
  NRO; their licenses are provided by the devkit installation.

The app does not embed a font file. Text uses the console's `pl:u` shared
fonts at runtime.
