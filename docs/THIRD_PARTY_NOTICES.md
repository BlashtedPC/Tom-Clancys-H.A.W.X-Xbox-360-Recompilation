# Third-party notices

- The release includes a modified build of ReXGlue 0.16.0's Direct3D 12 renderer (`rexgpu-xenos-d3d12.dll`) that
  adds HDR output; the changes are in `source/port/runtime/hdr.patch`, with its licence beside it.
- ReXGlue SDK 0.16.0, downloaded by Setup. One private SDK header is included in `source/port/private-include`
  under its licence (`LICENSE.ReXGlue`).
- RexLiveless Guide port code and art, inherited from the UNO recompilation. No general upstream licence was
  found for the Guide source, its icons or its gamerpics.
- The Guide's gamerpics 0 to 8 are by u/EKAJ13.
- Selawik fonts (SIL OFL), Kenney Input Prompts (CC0), nlohmann/json (MIT), stb (MIT/public domain).
  Licence texts sit beside the files under `source/port/guide/`.
- XexTool, xorloser's work as published by Team Resurgent (its README states GPL v3), ships in release
  downloads. Source: https://github.com/Team-Resurgent/XexTool
- Tom Clancy's H.A.W.X is the property of its owners. No game files are distributed.

## HarfBuzz

The Guide shapes Arabic, Indic and other joined scripts with HarfBuzz 15.2.0, under its "Old MIT" licence
(`source/port/guide/lang/harfbuzz/COPYING`).
