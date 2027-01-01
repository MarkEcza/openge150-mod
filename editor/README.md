# OpenGE150 editor

Static website, no installation, no build step, no external files. Needs Chrome or Edge on a computer, and `localhost` or HTTPS.
Online: https://markecza.github.io/openge150-mod/ (made by `tools/deploy_pages.sh`). The original project publishes its own version at https://dtnprt.github.io/OpenGE150/.

```
cd <project folder>     # demo/ is there too
python -m http.server 8000 --bind 127.0.0.1
# Chrome or Edge: http://127.0.0.1:8000/editor/
```

## Two connections
| | "Connect to edit sounds" | "Connect in update mode" |
|---|---|---|
| Browser function | WebMIDI with SysEx | WebHID (0483:5703, "GE150 Bootloader") |
| Finds | a pedal that runs OpenGE150, started normally | a pedal started with both foot switches held |
| For | presets, models, settings, chip updates | first installation, repair, back to Mooer's firmware |

`js/support.js` recognises browsers without these functions and holds the help for "nothing found".

## Pages
- **Sound:** presets, and the signal chain Input, Gate, FX, Drive, Amp, EQ, Cab, Mod, Delay, Reverb, Looper, Drums, Output. Each block opens its controls.
  Effects, looper and drums need UI firmware v0.25 and DSP firmware v0.5 (`docs/EFFECTS_LOOPER.md`, `docs/DRUMS.md`). With older firmware they are hidden,
  the reason is shown, and none of their commands are sent.
- **Tuner**
- **Models & IRs:** `.nam` (NAM A2-Lite only) and `.wav` files, kept in the browser (localStorage), uploaded as one pack. TONE3000: OAuth 2.0 with PKCE and your own
  publishable key; register the address of the page as redirect URL. Whether its file server allows downloads in the browser is untested.
- **Settings:** MIDI, display, preset backup. Backups are JSON; version 2 contains the effects. Version 1 files still load, with effects at their defaults.
- **Install & restore:** guided steps around `js/update.js` and `js/extract.js`, and chip updates over the normal connection. Shown versions come from `firmware/manifest.json`.
  The files in `firmware/` are made by `tools/make_webfw.py`.

**Demo:** `js/sim.js` simulates the pedal, also in update mode and as older firmware (`cfg.newUi`, `cfg.drumPatterns`, `cfg.loopMem`). Its drum sound is a browser imitation.

## Code
`app.js` page, presets, library, connection · `panels.js` effects, looper, drums · `installer.js` guided steps · `midi.js` protocol · `effects.js` effect record ·
`backup.js` preset files · `drums.js` patterns, tap tempo, preview · `support.js` browser check and help.

Tests: `node editor/test/<name>.mjs`, each file on its own. `update_test` skips the comparison with a local firmware build when there is none, and says so.
Protocol: `docs/EDITOR_PROTOCOL.md`.
