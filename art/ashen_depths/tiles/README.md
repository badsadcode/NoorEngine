# Ashen Depths · 200 roguelike tiles

Two matched PNG atlases for grid-based, top-down fantasy roguelikes. Every cell contains artwork, including ID 0. Both versions use the same ID, column, and row for each design. The 8×8 art uses compact silhouettes; the 16×16 versions preserve those silhouettes with additional pixel shading and detail.

| Atlas | Image | Grid | Cell |
|---|---:|---:|---:|
| ashen-depths-8x8.png | 160 × 80 px | 20 × 10 | 8 × 8 px |
| ashen-depths-16x16.png | 320 × 160 px | 20 × 10 | 16 × 16 px |

No padding, margins, or spacing. Use **nearest/point** filtering with mipmaps off at pixel-art scale. Coordinates are zero-based: column = id % 20, row = id // 20. For an engine format that reserves ID 0 for an empty tile, add 1 to these IDs on export into that format; there is no empty cell in the PNG. The art is static, not animation frames.

## Layout

- **000–019** floors and natural ground
- **020–039** masonry and wall joins
- **040–059** water and bridges
- **060–079** lava, acid, and void
- **080–099** doors, stairs, and traps
- **100–119** dungeon props
- **120–139** heroes, NPCs, and companions
- **140–159** monsters
- **160–179** loot and consumables
- **180–199** equipment, projectiles, and effects

The JSON and CSV indexes give exact names and positions. Suggested flags are hints only, not game logic. Floors and filled terrain are opaque. Draw props, actors, items and effects on top of a terrain layer. Some door or pit designs fill a whole tile because they're meant to cover the floor beneath them.

## Connected terrain

There are 16 cardinal variants each for walls, water, and lava. For a tile in one of those families, sum the bits for already placed neighbors of the same family: **N=1, E=2, S=4, W=8**. Add the sum to IDs 20, 40, or 60 respectively. Mask 0 is an isolated tile. This is a 4-neighbor connection set, not a 47-tile diagonal-blob system. The bridge and full-cell fill variants are standalone pieces and are not part of the 16 masks.

The demo map JSON records the tiles and object placements from The Flooded Keep preview so you can recreate it. It is an art example, not a playable or engine-specific level. No original project files were changed.
