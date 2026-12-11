# Ashen Depths: Bestiary & Folk

A standalone roster expansion. All 200 designs are new to this pack, with a matching 8×8 and 16×16 sprite for each. There are 20 adventurers, 40 townsfolk/faction characters, and 140 beasts, vermin, undead, constructs, elementals, oddities, and bosses. Named variants alter equipment, silhouette details, and colors. Each sprite is one static, transparent cell, including the bosses.

## Import

- ashen-depths-bestiary-8x8.png: 160 × 80 image, 8 × 8 cells
- ashen-depths-bestiary-16x16.png: 320 × 160 image, 16 × 16 cells
- Both atlases use 20 columns, 10 rows, no margins or spacing. Use nearest-neighbor filtering.
- Local index is zero-based: column = ID % 20 and row = ID // 20.
- These are separate atlas files from Ashen Depths Vol. 1. Keep the two atlases as distinct sources in your engine or give them a separate range if assembling them into a single sheet. Neither atlas replaces the other.
- Individual transparent PNGs are also included under sprites/8x8 and sprites/16x16. The JSON and CSV indexes identify every sprite, its atlas cell, and parent for named monster variants.
- The contact sheets show all 200 with both pixel sizes. Preview floor art comes from Vol. 1; the actual sprite PNGs have no floor pixels or background.
