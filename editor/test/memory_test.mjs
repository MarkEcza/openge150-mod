// Saving Mooer's old settings: whole chip, checked sector by sector, never anything but reads
import * as sim from '../js/sim.js';
import { Ge150 } from '../js/midi.js';
import { dec7 } from '../js/codec.js';
let fails = 0; const ok = (c, m) => { console.log((c ? 'ok   ' : 'FAIL ') + m); if (!c) fails++; };
const same = (a, b) => a.length === b.length && a.every((v, i) => v === b[i]);
sim.simSetup({ version: [0, 29] });
const d = new Ge150(); await d.connect(sim.simAccess()); ok(d.canMemory, 'v0.29 can read the chip');
const steps = []; sim.rxLog.length = 0;
const r = await d.mooerMemory((f) => steps.push(f));
ok(same(r.data, sim.mooerMem) && r.used === 8192, 'the copy is identical, 8 KB in use');
ok(steps.length === 16 && steps.at(-1) === 1, 'progress up to the end');
ok(sim.rxLog.every((m) => m[0] === 0x35) && sim.rxLog.filter((m) => dec7(Uint8Array.from(m.slice(1)))[0] === 1).length === 32, 'blank parts are not transferred, no other command is sent');
sim.memFault.flips = 1; ok(same((await d.mooerMemory()).data, sim.mooerMem), 'a damaged block is read again');
sim.memFault.flips = 1000; let e = ''; try { await d.mooerMemory(); } catch (x) { e = x.message; } sim.memFault.flips = 0; ok(/different results twice/.test(e), 'two different readings: an error, no file');
sim.simSetup({ version: [0, 28] }); const o = new Ge150(); await o.connect(sim.simAccess()); e = ''; try { await o.mooerMemory(); } catch (x) { e = x.message; }
ok(!o.canMemory && /v0\.29/.test(e), 'older firmware: says what is needed');
console.log(fails ? `${fails} failed` : 'all passed'); process.exit(fails ? 1 : 0);
