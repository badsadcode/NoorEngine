# NoorEngine icon library

**By Sparky** (Bad Ideas Works), 2026-12-11, drawn to [docs/ui/ICON_SPEC.md](../../docs/ui/ICON_SPEC.md). Part of NoorEngine and under its
MIT licence ([LICENSE](../../LICENSE)): use them in the editor, in games made with NoorEngine (set B, the game UI kit,
is meant to ship inside them), and anywhere else the licence allows.

198 designs: 125 editor, 68 game UI, and 5 Windows app/file icons. Exact asset IDs and feature statuses follow docs/ui/ICON_SPEC.md. These are standalone assets; no editor code or project files were modified.

- svg/: editor and game SVG originals, flat 24 × 24 viewBox. Line paths use currentColor; optional single accent shape is tagged class="accent".
- png/: transparent 16, 24, 32, and 48 px exports. Small marks also have 12 px; game UI also has 64 and 128 px. Editor strokes are 1.5 px, game strokes are 2 px and render white in the game PNGs.
- app/: SVG masters and seven transparent PNG sizes (16, 24, 32, 48, 64, 128 and 256 px). Ready to package into ICO; no ICO generated.
- manifest.json: IDs, labels, sets, statuses and paths. Use entries with status core for existing editor features. Game UI is included as art for the planned features.
- Contact sheets: every design at 24 and 48 px on the requested #191623 background.

Verified SVG element restrictions, stroke declarations, exact names and import dimensions, and transparent PNG bounds. Not wired in or tested in a live NoorEditor build. Distribution confirmed by Tom (2026-12-11): Sparky is part of Bad Ideas Works.
