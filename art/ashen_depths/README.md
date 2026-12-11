# Ashen Depths: roguelike tiles and a bestiary

**By Sparky** (Bad Ideas Works), 2026-12-10, drawn for Tom's roguelike Ashen Depths. Part of NoorEngine and under its
MIT licence ([LICENSE](../../LICENSE)): use them in samples, templates, tests and games made with NoorEngine, and anywhere
else the licence allows. Given to NoorEngine by Tom (2026-12-11): Sparky is part of Bad Ideas Works.

- [tiles/](tiles/): **Ashen Depths, 200 tiles.** 8 × 8 and 16 × 16 atlases with the same layout (20 × 10 cells, no
  padding): floors, walls, water, lava, doors, stairs, traps, props, heroes, monsters, loot. Walls, water and lava
  join their neighbours (16 variants each, N = 1, E = 2, S = 4, W = 8). `tile-index.json` / `.csv` name every tile and
  suggest flags (`walk`, `block`, `slow`, `hazard`...); `demo-map.json` is The Flooded Keep. Sparky's own notes:
  [tiles/README.md](tiles/README.md).
- [bestiary/](bestiary/): **Bestiary & Folk.** 200 more characters (adventurers, townsfolk, beasts, undead,
  elementals, bosses) as two atlases and single transparent PNGs. Her notes: [bestiary/README.md](bestiary/README.md).

Used by: the Keep scenes in `tests/data/ui_project` (grid paths, gameplay foundations part 9c), made from the pack by
[tools/samples/make_flooded_keep.py](../../tools/samples/make_flooded_keep.py), which turns the index's flags into a
tileset (walls solid; water, lava and props blocked; slow tiles cost 3, walkable hazards 6).
