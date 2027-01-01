// Loads everything in a folder the way the editor does. Usage: node sounds/check_sounds.mjs [folder with amps/, cabs/ and the preset files]
import { readFileSync, readdirSync } from 'node:fs';
import { join } from 'node:path';
import { fileURLToPath } from 'node:url';
import { parseNam } from '../editor/js/nam.js';
import { readWav, prepareIr } from '../editor/js/wav.js';
import { buildPack, PACK_ADDR, USER_END } from '../editor/js/pack.js';
import { parseBackup } from '../editor/js/backup.js';
const dir = process.argv[2] ?? fileURLToPath(new URL('.', import.meta.url));
const files = (d, ext) => { try { return readdirSync(join(dir, d)).filter((f) => f.endsWith(ext)).sort(); } catch { return []; } };
const models = files('amps', '.nam').map((f) => { const m = parseNam(readFileSync(join(dir, 'amps', f), 'utf8'), f); console.log('amp', f, '->', m.name, 'loudness', m.loudness.toFixed(1), 'trim', m.trimDb.toFixed(1)); return m; });
const irs = files('cabs', '.wav').map((f) => { const b = readFileSync(join(dir, 'cabs', f)); const ir = prepareIr(readWav(b.buffer.slice(b.byteOffset, b.byteOffset + b.length))); console.log('cab', f, ir.taps.length, 'taps'); return { name: f.replace('.wav', ''), ...ir }; });
if (irs.length && irs.at(-1).taps.slice(1).some((v) => v !== 0)) throw new Error('the flat cab is not flat');
const pack = buildPack(models, irs), size = pack.byteLength ?? pack.length;
console.log(`pack ${size} of ${USER_END - PACK_ADDR} bytes`);
for (const f of readdirSync(dir).filter((x) => /^presets-.*\.json$/.test(x))) {
  const { presets, withoutFx } = parseBackup(readFileSync(join(dir, f), 'utf8'));
  for (const p of presets) if (p.ir >= irs.length || p.cabR > irs.length || (models.length && p.model >= models.length)) throw new Error(`${f}: ${p.name} points to a missing amp or cab`);
  if (new Set(presets.map((p) => p.name)).size !== presets.length) throw new Error(`${f}: duplicate names`);
  console.log(f, presets.length, 'presets ok,', withoutFx, 'without effects');
}
