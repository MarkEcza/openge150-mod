# Amps, cabs and presets

Original sounds for this fork, MIT licensed. The amps are our own circuit-style designs simulated in `amps.py` and trained into NAM A2-Lite
models; the cabs are drawn curves (`cabs.py`). Nothing is captured or copied from a real product.

**Order matters:** presets refer to amps and cabs by position. In the editor's library, load exactly these, in this order.

| No. | Amp | Character | Cab |
|---|---|---|---|
| 1 | Crystal Clean | sparkling clean | Open 1x12 |
| 2 | Honey Breakup | warm edge of breakup | Chime 2x12 |
| 3 | Royal Crunch | classic rock crunch | Vintage 4x12 |
| 4 | Violet Lead | singing lead | Modern 4x12 |
| 5 | Iron Rhythm | tight modern high gain | Bass 4x10 |
| 6 | Anchor Bass | bass with light grit | Flat (no cab) |

- `presets-all.json`: 20 amp presets and 12 effects-only presets. Importing replaces all 32 slots.
- `presets-synth-bank.json`: 32 original sounds without amp: synths, arpeggios, slicers, reverse, shimmer, broken radios. Importing replaces
  all 32 slots. Needs UI v0.26 and DSP v0.11. For the synths and arpeggios play single notes.
- `presets-effects-only.json`: 18 effects-only presets. Importing replaces slots 1 to 18.

Effects-only presets switch off amp and EQ and use the flat cab, for playing into a real amp. Effects need UI v0.25 and DSP v0.5 of this fork.
Export your own presets first; importing overwrites slots.

Rebuild: `train_amps.py`, `cabs.py`, `make_presets.py`. Check: `node sounds/check_sounds.mjs`. Listen: `demos.py`.
