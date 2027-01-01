// What this browser can do, and what to try when no pedal is found. Pure functions, tested in test/support_test.mjs.
// There are two different connections: "edit" (WebMIDI, a pedal that runs OpenGE150 and was started normally) and
// "update mode" (WebHID, the built-in bootloader: first installation, repair, back to the original).

/** nav: navigator, secure: window.isSecureContext. Returns { midi, hid, name, problem: null | { title, text } }. */
export function browserSupport(nav, secure = true) {
  const ua = nav.userAgent || '', midi = !!nav.requestMIDIAccess, hid = !!nav.hid;
  const name = /Firefox\/|FxiOS/.test(ua) ? 'Firefox' : /Safari\//.test(ua) && !/Chrome|Chromium|Edg|Android/.test(ua) ? 'Safari' : 'This browser';
  let problem = null;
  if (!secure && !(midi && hid)) problem = { title: 'This address cannot connect to the pedal', text: 'Browsers allow USB access only on https:// pages and on localhost. Open the editor from one of those, in Chrome or Edge.' };
  else if (name !== 'This browser' || (!midi && !hid)) problem = { title: `${name} cannot connect to the pedal`, text: 'Open this page in Chrome or Edge on a computer. Other browsers lack the USB functions this editor needs (WebMIDI and WebHID). The demo and the library work here too.' };
  else if (!hid) problem = { title: 'This browser cannot install firmware', text: 'It can edit sounds on a pedal that already runs OpenGE150. To install or restore firmware, open this page in Chrome or Edge on a computer.' };
  else if (!midi) problem = { title: 'This browser cannot edit sounds', text: 'It can install firmware, but it has no WebMIDI. Open this page in Chrome or Edge on a computer.' };
  return { midi, hid, name, problem };
}

/** Connect (WebMIDI) found no OpenGE150 port. ports: names of the MIDI devices that are there. */
export const midiNotFoundHelp = (ports = []) => ({
  text: 'No pedal running OpenGE150 was found.',
  steps: [
    'Connect the USB-B port with a cable that carries data (some only charge), and switch the pedal on normally, without holding the foot switches.',
    'Close other programs that may use its MIDI port, such as a DAW or another tab with this editor.',
    'Unplug the cable, plug it in again, wait five seconds and try again.',
    'Does the pedal still run Mooer\'s firmware, or show "Updating"? This button cannot see it then. Use the installer instead.',
    ports.length ? `MIDI devices this computer does see: ${ports.join(', ')}.` : 'This computer sees no MIDI devices at all.',
  ],
  action: 'installer',
});
export const midiBlockedHelp = () => ({
  text: 'The browser did not allow MIDI access.',
  steps: ['Click the icon to the left of the address, allow MIDI devices for this page and reload it.', 'Then connect again and choose Allow when the browser asks.'],
});
/** The WebHID list was closed without choosing a device. */
export const hidNotFoundHelp = () => ({
  text: 'No pedal was chosen, so nothing is connected.',
  steps: [
    'If the list showed "GE150 Bootloader": connect again, click that entry, then Connect.',
    'If the list was empty, the pedal is not in update mode. Switch it off, hold both foot switches, switch it on while holding them, then connect again.',
    'Check that the cable is in the USB-B port and carries data, and that no Mooer software is running.',
    'Does the pedal already run OpenGE150, and you want to edit sounds? Start it normally and use "Connect to edit sounds" instead.',
  ],
  action: 'edit',
});
/** Is version a ("0.24") older than b? */
export function olderThan(a, b) {
  const [x, y] = [a, b].map((v) => String(v).split('.').map(Number));
  return x[0] !== y[0] ? x[0] < y[0] : (x[1] || 0) < (y[1] || 0);
}
