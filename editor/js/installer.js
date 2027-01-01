// Page "Install & restore": guided steps around the existing functions in update.js and extract.js (update mode over WebHID).
// The steps only decide what is shown and when a button is enabled. All checks of images, files and the device stay in update.js.
import { HID_FILTER, HidUpdater, flashGd32, parseMr, restoreOriginal, buildInstall, installOpen } from './update.js';
import { extractMr } from './extract.js';
import { ask } from './dialog.js';
import { hidNotFoundHelp, olderThan } from './support.js';

const $ = (id) => document.getElementById(id);
export const FLOWS = { install: ['check', 'way', 'normal', 'mode', 'write', 'finish'], restore: ['check', 'way', 'mode', 'restore', 'finish'] };
const ALL = ['check', 'way', 'normal', 'mode', 'write', 'restore', 'finish'];
/** First step that is not complete yet; no later step can be opened. done: { check, way, ... } */
export const reachable = (flow, done) => { const i = flow.findIndex((s) => !done[s]); return i < 0 ? flow.length - 1 : i; };
const hidOk = () => typeof navigator !== 'undefined' && !!navigator.hid;

/** env: { notice, fail, log, showHelp, isDemo, onEdit }. Returns { busy, manifest, refresh }. */
export function initInstaller({ notice, fail, log, showHelp, isDemo, onEdit }) {
  let upDev = null, up = null, running = false, finished = false, pos = 0, checked = null;   // checked: Mooer's file from the step "way"

  // ---------- steps ----------
  const flow = () => FLOWS[$('wzRestore').checked ? 'restore' : 'install'];
  const doneMap = () => ({
    check: $('wzModel').checked && $('wzRisk').checked, way: $('wzZip').checked, normal: $('wzNormOk').checked || $('wzNormRetry').checked,
    mode: !!up || finished, write: finished, restore: finished, finish: false,
  });
  function render() {
    const f = flow(), done = doneMap(), max = reachable(f, done), at = f[max];
    pos = Math.min(pos, max);
    for (const s of ALL) {
      const i = f.indexOf(s), head = $('wzh-' + s);
      $('wz-' + s).hidden = i < 0; $('wz-' + s).className = i === pos ? 'cur' : i >= 0 && i < max ? 'done' : '';
      $('wzb-' + s).hidden = i !== pos;
      head.disabled = i > max || running; head.setAttribute('aria-expanded', String(i === pos));
    }
    for (const s of ['check', 'way', 'normal']) $('wzn-' + s).disabled = !done[s];
    $('wzStop').hidden = !$('wzNormBad').checked;
    $('wzInstall').disabled = $('wzRestore').disabled = running;
    const c = !!up && !running;
    $('updState').textContent = up ? 'Connected in update mode' : 'Not connected'; $('updState').className = 'chip ' + (up ? 'on' : 'off');
    $('updInst').disabled = !c || at !== 'write'; $('updMr').disabled = $('updMrUse').disabled = !c || at !== 'restore'; $('updGd').disabled = !c;
    $('updConnect').textContent = $('updConnect2').textContent = up ? 'Reconnect' : 'Connect in update mode';
    $('updConnect').disabled = $('updConnect2').disabled = running || (!isDemo() && !hidOk());
    $('updMrUse').hidden = !checked; if (checked) $('updMrUse').textContent = `Restore from ${checked.name}`;
    $('updMr').textContent = checked ? 'Choose another file …' : 'Choose Mooer\'s file and restore …';
    $('wzDoneInstall').hidden = f === FLOWS.restore; $('wzDoneRestore').hidden = f !== FLOWS.restore;
  }
  function open(step) {
    pos = Math.max(0, flow().indexOf(step)); render();
    $('wzh-' + flow()[pos]).focus({ preventScroll: true }); $('wz-' + flow()[pos]).scrollIntoView({ block: 'nearest' });
  }
  for (const s of ALL) $('wzh-' + s).onclick = () => { pos = flow().indexOf(s); render(); };
  for (const s of ['check', 'way', 'normal']) $('wzn-' + s).onclick = () => open(flow()[flow().indexOf(s) + 1]);
  for (const id of ['wzModel', 'wzRisk', 'wzZip', 'wzNormOk', 'wzNormRetry', 'wzNormBad']) $(id).addEventListener('change', render);
  for (const id of ['wzInstall', 'wzRestore']) $(id).addEventListener('change', () => { finished = false; pos = 0; render(); });
  $('wzDoneEdit').onclick = () => onEdit();

  // ---------- Mooer's file: optional check while there is still time ----------
  $('wzZipPick').onclick = () => $('fileWay').click();
  $('fileWay').onchange = async (e) => {
    const f = e.target.files[0]; e.target.value = ''; if (!f) return;
    notice(''); $('wzZipText').textContent = 'Reading …'; checked = null;
    try {
      const { version } = await extractMr(new Uint8Array(await f.arrayBuffer()));
      if (version) { checked = f; $('wzZip').checked = true; }
      $('wzZipText').textContent = version ? `Mooer's firmware ${version}, checksum verified.` : 'There is a firmware package in it, but not one we know (V1.3.7, V1.3.8). Download the file again.';
    } catch (err) { fail(err); $('wzZipText').textContent = 'This file does not work as a way back.'; }
    render();
  };

  // ---------- connection (one flash per power-up) ----------
  async function connect(fromSteps) {
    if (!isDemo() && !hidOk()) return notice('This browser cannot open update mode (no WebHID). Please use Chrome or Edge on a computer.');
    try {
      const list = isDemo() ? [(await import('./sim.js')).simHid()] : await navigator.hid.requestDevice({ filters: [HID_FILTER] });
      if (!list.length) return showHelp(hidNotFoundHelp());
      if (up) { up.close(); up = null; try { await upDev.close(); } catch { /* already closed */ } }
      upDev = list[0];
      if (!upDev.opened) await upDev.open();
      up = new HidUpdater(upDev); finished = false; notice(''); log(`update mode connected${isDemo() ? ' (simulated)' : ''}`);
    } catch (e) {
      up = null; console.error(e);
      notice(`Update mode could not be opened: ${e.message || e}`, 'error', { steps: ['Close Mooer software and other tabs with this page, then connect again.', 'Switch the pedal off, start update mode again and connect again.', 'On Linux your user needs access to the device, see the installation guide.'] });
    }
    render();
    if (up && fromSteps) open(flow()[flow().indexOf('mode') + 1]);
  }
  $('updConnect').onclick = () => connect(true); $('updConnect2').onclick = () => connect(false);
  if (hidOk()) navigator.hid.addEventListener('disconnect', (e) => {
    if (!upDev || e.device !== upDev || !up) return;
    up = null; if (running) return;
    render(); notice('The pedal left update mode or was unplugged. Start update mode again and reconnect.');
  });

  async function run(btn, job) {                                      // progress is shown next to the button that started it
    const prog = $(btn + 'Prog'), text = $(btn + 'Text'), steps = btn !== 'updGd';
    for (const b of ['updInst', 'updGd', 'updMr']) $(b + 'Text').textContent = '';
    running = true; finished = false; prog.hidden = false; prog.removeAttribute('value'); notice(''); render();
    let erasing = true, ok = false; const t0 = Date.now();
    const tick = () => { if (erasing) text.textContent = `Erasing for ${Math.round((Date.now() - t0) / 1000)} s. No sign of progress is normal here, for up to two minutes.`; };
    tick(); const timer = setInterval(tick, 1000);
    try {
      await job((phase, f) => { erasing = /^Erasing/.test(phase); if (erasing) return tick(); prog.value = f; text.textContent = f < 1 ? `${phase}, ${Math.floor(f * 100)} %` : phase; });
      ok = true; text.textContent = 'Done. Switch the pedal off and on again.';
      notice((isDemo() ? 'Simulation: ' : '') + 'Flashing finished. Switch the pedal off and on again, without holding the foot switches.', 'info');
    } catch (e) {
      console.error(e); text.textContent = 'Failed.';
      notice(`Flashing failed: ${e.message || e}`, 'error', { steps: ['Switch the pedal off. Update mode accepts only one attempt per power-up.', 'Start update mode again: hold both foot switches while switching on.', 'Connect again and repeat the step. Update mode itself is never overwritten.'] });
    }
    clearInterval(timer);
    if (up) { up.close(); up = null; }                                // the bootloader accepts one session per power-up
    prog.hidden = true; running = false; finished = ok && steps; render();
    if (steps) open(ok ? 'finish' : 'mode');
  }

  // ---------- install ----------
  async function loadOpenFw() {                                        // editor/firmware/, made by tools/make_webfw.py
    const get = async (n) => { const r = await fetch('firmware/' + n, { cache: 'no-cache' }); if (!r.ok) throw new Error(`Could not load firmware/${n} from this site`); return r; };
    const manifest = await (await get('manifest.json')).json();
    const bin = async (n) => new Uint8Array(await (await get(n)).arrayBuffer());
    return { manifest, gd32: await bin(manifest.gd32.file), rt: await bin(manifest.rt.file) };
  }
  // The versions shown come from the same manifest that the installation uses
  const manifest = (async () => {
    try {
      const r = await fetch('firmware/manifest.json', { cache: 'no-cache' }); if (!r.ok) return null;
      const m = await r.json(), basic = olderThan(m.gd32.version, '0.25') || olderThan(m.rt.version, '0.5');
      $('updVer').textContent = `Installs UI firmware v${m.gd32.version} and DSP firmware v${m.rt.version}.${basic ? ' These versions have no effects, no looper and no drums. If your pedal runs newer firmware with them, installing takes them away.' : ''}`; $('updVer').hidden = false;
      $('fwGdVer').textContent = `(v${m.gd32.version})`; $('fwVer').textContent = `(v${m.rt.version})`;
      return m;
    } catch { return null; /* the install button reports a missing firmware itself */ }
  })();
  $('updInst').onclick = async () => {
    if (!up) return;
    let parts, m;
    try { const fw = await loadOpenFw(); m = fw.manifest; parts = await buildInstall(fw); } catch (err) { return fail(err); }
    if (!up) return notice('The device was disconnected. Nothing was written.');
    if (!await ask({ title: 'Install OpenGE150?', text: [isDemo() && 'Demo: this only simulates an installation.', `Writes both chips: UI v${m.gd32.version}, DSP v${m.rt.version}. This replaces the Mooer firmware and erases a loaded model pack.`, 'To go back later you need the firmware download from Mooer.'], warn: 'Do not switch the device off or unplug it meanwhile.', ok: 'Install' })) return;
    if (!up) return notice('The device was disconnected. Nothing was written.');
    run('updInst', (p) => installOpen(up, parts, p));
  };
  $('updGd').onclick = () => $('fileUpdGd').click();
  $('fileUpdGd').onchange = async (e) => {
    const f = e.target.files[0]; e.target.value = ''; if (!f || !up) return;
    const img = new Uint8Array(await f.arrayBuffer());
    if (!await ask({ title: 'Flash UI firmware?', text: `${f.name} (${(img.length / 1024).toFixed(1)} KB)`, warn: 'Do not switch the device off or unplug it meanwhile.', ok: 'Flash' })) return;
    if (!up) return notice('The device was disconnected. Nothing was written.');
    run('updGd', (p) => flashGd32(up, img, p));
  };

  // ---------- back to the original ----------
  async function restore(f) {
    if (!f || !up) return;
    let pkg, version;
    try { const x = await extractMr(new Uint8Array(await f.arrayBuffer())); version = x.version; pkg = parseMr(x.mr); } catch (err) { return fail(err); }
    if (!up) return notice('The device was disconnected. Nothing was written.');
    const withRt = $('updRt').checked;
    const what = withRt ? 'the UI firmware AND the DSP firmware' : 'the UI firmware only';
    if (!await ask({ title: `Restore original Mooer firmware${version ? ' ' + version : ''}?`, text: [isDemo() && 'Demo: this only simulates it.', `Writes ${what} from ${f.name}.`, withRt && 'The OpenGE150 DSP firmware and your model pack will be removed.', !version && 'Careful: this is not a package we know (V1.3.7, V1.3.8). It may be modified or damaged.'], warn: 'Do not switch the device off or unplug it meanwhile.', ok: 'Restore' })) return;
    if (!up) return notice('The device was disconnected. Nothing was written.');
    run('updMr', (p) => restoreOriginal(up, pkg, withRt, p));
  }
  $('updMr').onclick = () => $('fileUpdMr').click(); $('updMrUse').onclick = () => restore(checked);
  $('fileUpdMr').onchange = (e) => { const f = e.target.files[0]; e.target.value = ''; restore(f); };

  // Extractor: save the .mr from Mooer's download (needs no device)
  $('exPick').onclick = () => $('fileEx').click();
  $('fileEx').onchange = async (e) => {
    const f = e.target.files[0]; e.target.value = ''; if (!f) return;
    notice(''); $('exText').textContent = 'Reading …';
    try {
      const { mr, version } = await extractMr(new Uint8Array(await f.arrayBuffer()));
      const a = document.createElement('a'), url = URL.createObjectURL(new Blob([mr], { type: 'application/octet-stream' }));
      a.href = url; a.download = `MOOER_GE150${version ? '_' + version : ''}.mr`; a.click(); setTimeout(() => URL.revokeObjectURL(url), 60000);
      $('exText').textContent = version ? `Original firmware ${version}, checksum verified. Saved as ${a.download}.` : `Saved as ${a.download}. This is not a package we know (V1.3.7, V1.3.8), so it could not be verified.`;
    } catch (err) { fail(err); $('exText').textContent = 'Failed'; }
  };
  render();
  return { busy: () => running, manifest, refresh: render };
}
