# Real amps and cabs

Models of real gear, made from other people's captures and measurements. Load the amps and cabs in this order: presets refer to them by position.

| No. | Amp | Captured gear | Captured by |
|---|---|---|---|
| 1 | Twin Clean | Fender Twin Reverb, normal channel, bright on | Tim R |
| 2 | Magna Warm | Magnatone Super Fifty-Nine MkII, channel 1 | Tim R |
| 3 | AC15 Chime | Vox AC15 | Phillipe P |
| 4 | Shirley Crunch | Friedman Dirty Shirley Mini, crunch, gain 6 | Sascha S |
| 5 | JCM Crunch | Marshall JCM2000, crunch | Tim R |
| 6 | Splawn Lead | Splawn Pro Mod, 2nd gear, gain 10 | Tim R |
| 7 | 5152 Lead | "5152" lead channel, no boost | Tim R |
| 8 | 6505 Boosted | Peavey 6505+, red channel, boosted with an MXR drive | Helga B |
| 9 | dUg Bass | Tech 21 dUg DP-3X bass preamp, all controls up | Jason Z |

| No. | Cab | Original recording |
|---|---|---|
| 1 | Combo 1x12 | Bugera V55 Infinium, SM57 |
| 2 | Open 2x12 | Crate GFX 212, SM57 |
| 3 | 1960VB 4x12 | Marshall 1960VB, SM57 at 45 degrees |
| 4 | JCM800 4x12 | Marshall JCM800 Lead Series, SM57 |
| 5 | Mesa 4x12 | Mesa Traditional, SM57 at 45 degrees |
| 6 | EX412 4x12 | Peavey EX412 slant, SM7B |
| 7 | Bass ABM | Ashdown ABM, D6 |
| 8 | Twin 2x12 | Fender Twin Reverb, SM57 at 45 degrees |
| 9 | MF280B 4x12 | Marshall MF280B, SM57 at 45 degrees |
| 10 | Custom 4x12 | "Custom 412", SM57 |
| 11 | Bass Trace | Trace Elliot 1248H, D6 |
| 12 | Flat | no cab, for effects-only presets |

Gear is named only to say what was captured. The owners of these names have nothing to do with this project. Descriptions of the gear come from the
file names of the originals.

## Presets

| File | Presets | Needs |
|---|---|---|
| `presets-groups.json` | 46 in six groups: fuzz synths, distorted synths, arpeggios, fuzz arpeggios, synths with an amp, and one song as an example | UI v0.31 for groups (v0.30 without), DSP v0.15 |
| `presets-harmony-amps.json` | 24 with amp and cab: harmonies, octaves, organ, pads, talk box, tape and dual echoes | UI v0.30, DSP v0.15 |
| `presets-harmony-synths.json` | 32 without amp: harmonies, octaves, pads, sync and duo synths, organs, talk box, step filters | UI v0.30, DSP v0.15 |
| `presets-synth-bank.json` | 32 without amp: synths, arpeggios, textures | UI v0.26, DSP v0.11 |
| `presets-all.json` | 20 amps and 12 effects | UI v0.25, DSP v0.5 |
| `presets-effects-only.json` | 18 effects | UI v0.25, DSP v0.5 |

Harmonies are set to one key, often named in the preset. Set **Key** to the key you play in.

## Changes and licences

- **Amps: GPL-3.0** (`amps/COPYING`), not MIT like the rest of the repository. Originals: https://github.com/pelennor2170/NAM_models, commit
  944ca671, exact file names in `captures.json`. They were refitted in December 2026 to the smaller A2-Lite network the pedal can run, with `../train_amps.py`.
  They are close to the originals, not identical; `training.validation_esr` in each file is the measured error.
- **Cabs:** from Soundwoofer's Early Access Pack (https://soundwoofer.com), taken from the copy in
  https://github.com/HMarcusWH/One-IR-to-rule-them-all. Soundwoofer's library was announced as public domain
  (https://www.kvraudio.com/news/soundwoofer-launches-new-section-of-public-domain-impulse-response-library-47884), but the pack holds no licence file.
  They are not covered by the MIT licence of this repository, and will be removed if the rights holders ask for it. Changes: mono, 48 kHz, minimum phase, 560 samples (`../real_cabs.py`).

## Rebuild

    python train_amps.py real/amps --captures <folder with the originals>
    python real_cabs.py <early-access.zip> real/cabs
    python make_presets.py real --real
    python demos.py real <output folder> --set-loudness
    python render.py real --bank=presets-harmony-amps.json --set      # levels; the same for presets-harmony-synths.json, then make_presets.py again
    node check_sounds.mjs real
