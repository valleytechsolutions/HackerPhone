import {ESPLoader, Transport} from './vendor/esptool-0.7.0.mjs';
import {SafeInstaller, validateManifest} from './safety.mjs';
const $ = id => document.getElementById(id);
const md5 = bytes => globalThis.SparkMD5.ArrayBuffer.hash(bytes.buffer.slice(bytes.byteOffset, bytes.byteOffset + bytes.byteLength));
let release, session, transport, port, loader, busy = false, backupUrl;
const supported = isSecureContext && typeof navigator.serial?.requestPort === 'function' && globalThis.top === globalThis;
function log(message) { $('log').textContent = ($('log').textContent + message + '\n').slice(-18000); }
function status(message, error = false) { $('status').textContent = message; $('status').classList.toggle('error', error); }
function progress(label, done, total) { const p = Math.min(100, Math.round(done / total * 100)); $('progress').value = p; status(`${label} · ${p}%`); }
function controls() {
  const phase = session?.phase;
  $('connect').disabled = busy || !supported || !release || !$('confirm-board').checked || !!session;
  $('confirm-board').disabled = busy || !!session;
  $('backup').disabled = busy || phase !== 'identified';
  $('install').disabled = busy || phase !== 'ready';
  $('backup-file').disabled = busy || phase !== 'backed-up';
  $('disconnect').disabled = busy || !transport;
}
async function action(fn) {
  if (busy) return; busy = true; controls();
  try { await fn(); }
  catch (e) {
    const message = e.name === 'NotFoundError' ? 'No USB device selected. You can connect when ready.' : (e.message || String(e));
    const writing = session?.phase === 'writing';
    session?.invalidate();
    status(`${message}${transport ? ' Use Disconnect, then reconnect to start again.' : ''}`, true); log(message);
    if (writing) log('Installation was interrupted. Keep the recovery file.');
  } finally { busy = false; controls(); }
}
async function close(reset = true) {
  session?.invalidate();
  if (reset && loader) { try { await loader.after('hard_reset'); } catch { log('Use the physical reset button if the phone stays in its loader.'); } }
  try { await transport?.disconnect(); } catch { /* A removed USB device may already be closed. */ }
  session = transport = port = loader = undefined;
  if (backupUrl) URL.revokeObjectURL(backupUrl); backupUrl = undefined;
  $('save-backup').hidden = true; $('backup-file').value = '';
}
$('confirm-board').addEventListener('change', controls);
$('connect').addEventListener('click', () => action(async () => {
  port = await navigator.serial.requestPort();
  transport = new Transport(port, false);
  loader = new ESPLoader({transport, baudrate: 460800, romBaudrate: 115200, debugLogging: false,
    terminal: {clean() {}, writeLine: log, write: log}});
  session = new SafeInstaller(loader, release, md5);
  status('Connecting and checking the MP24 profile…'); $('progress').value = 0;
  await session.identify($('confirm-board').checked);
  status('Supported device profile found. Save a recovery backup next.');
}));
$('backup').addEventListener('click', () => action(async () => {
  const backup = await session.backup((_, done, total) => progress('Reading recovery backup', done, total));
  backupUrl = URL.createObjectURL(new Blob([backup.bytes], {type: 'application/octet-stream'}));
  $('download').href = backupUrl; $('download').download = `hackerphone-recovery-${new Date().toISOString().slice(0,10)}-${backup.sha256.slice(0,12)}.bin`;
  $('save-backup').hidden = false;
  log(`Recovery SHA-256: ${backup.sha256}`);
  status('Backup verified. Download it, then select the saved file below.');
}));
$('backup-file').addEventListener('change', () => {
  const file = $('backup-file').files[0]; if (!file) return;
  action(async () => {
    if (file.size !== 4194304) throw new Error('Expected the complete 4 MB recovery file.');
    await session.confirmSavedBackup(new Uint8Array(await file.arrayBuffer()));
    status('Saved recovery file verified. Ready to install HackerPhone.');
  });
});
$('install').addEventListener('click', () => action(async () => {
  status('Downloading the checked application…'); $('progress').value = 0;
  const response = await fetch(new URL(release.file, location.href), {cache: 'no-store'});
  if (!response.ok) throw new Error('Firmware download failed. No flash write has started.');
  const image = new Uint8Array(await response.arrayBuffer());
  await session.install(image, progress);
  status('Installation verified. Restarting your phone…');
  await close();
  $('progress').value = 100;
  status('HackerPhone installed and verified. Keep your recovery backup. If the screen stays blank, press RESET or power-cycle the phone.');
}));
$('disconnect').addEventListener('click', () => action(async () => { await close(); status('Disconnected. Your phone can restart.'); }));
navigator.serial?.addEventListener('disconnect', event => {
  if (event.target !== port && event.port !== port) return;
  session?.invalidate();
  status('USB disconnected. Keep your recovery backup and reconnect to check the device.', true); controls();
});
window.addEventListener('beforeunload', event => { if (busy) { event.preventDefault(); event.returnValue = ''; } });
if (supported) $('compatibility').textContent = 'USB flashing is available in this browser. Connect only the phone you want to update.';
else {
  $('compatibility').classList.add('error');
  $('compatibility').textContent = 'Open this page directly in desktop Chrome or Edge to install over USB. Mobile browsers, Safari and Firefox are not supported.';
  if (globalThis.top !== globalThis) { const link = document.createElement('a'); link.href = location.href; link.target = '_blank'; link.rel = 'noopener'; link.textContent = ' Open the full installer ↗'; $('compatibility').append(link); }
}
try { const response = await fetch('./manifest.json', {cache: 'no-store'}); if (!response.ok) throw new Error('Release unavailable'); release = validateManifest(await response.json()); }
catch { status('The firmware release could not be loaded. Reload this page to retry.', true); }
controls();
