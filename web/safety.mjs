// MIT. All write access passes through this state machine. No erase/restore API.
export const FLASH_BYTES = 0x400000;
export const APP_OFFSET = 0x10000;
export const APP_LIMIT = 0x2e0000;
export async function sha256(bytes) {
  return [...new Uint8Array(await crypto.subtle.digest('SHA-256', bytes))]
    .map(b => b.toString(16).padStart(2, '0')).join('');
}
function requireThat(condition, message) { if (!condition) throw new Error(message); }
export function validateManifest(m) {
  requireThat(m?.chip === 'ESP32-S3' && m.flashBytes === FLASH_BYTES &&
    m.appOffset === APP_OFFSET && m.appLimit === APP_LIMIT, 'Unsupported release profile.');
  requireThat(Number.isInteger(m.size) && m.size >= 256 && m.size <= APP_LIMIT && m.size % 4 === 0,
    'Application size is outside the supported partition.');
  for (const key of ['sha256', 'bootloaderSha256', 'partitionSha256'])
    requireThat(/^[a-f0-9]{64}$/.test(m[key]), 'Invalid release digest.');
  requireThat(/^firmware\/hackerphone-[a-zA-Z0-9.-]+\.bin$/.test(m.file), 'Invalid application path.');
  const prior = m.previousReleases ?? [];
  requireThat(Array.isArray(prior) && prior.length <= 16, 'Invalid previous-release list.');
  const previousReleases = prior.map(p => {
    requireThat(Number.isInteger(p?.size) && p.size >= 256 && p.size <= APP_LIMIT && p.size % 4 === 0 &&
      /^[a-f0-9]{64}$/.test(p.sha256), 'Invalid previous-release fingerprint.');
    return Object.freeze({size:p.size,sha256:p.sha256});
  });
  return Object.freeze({...m, previousReleases:Object.freeze(previousReleases)});
}
export async function validateImage(bytes, m) {
  requireThat(bytes instanceof Uint8Array && bytes.length === m.size, 'Incomplete application download.');
  const view = new DataView(bytes.buffer, bytes.byteOffset, bytes.byteLength);
  requireThat(bytes[0] === 0xe9 && view.getUint16(12, true) === 9 &&
    view.getUint32(32, true) === 0xabcd5432, 'Expected an ESP32-S3 application image.');
  requireThat(await sha256(bytes) === m.sha256, 'Application SHA-256 mismatch. Nothing was written.');
}

export class SafeInstaller {
  #loader; #release; #md5; #backup; #backupHash; #phase = 'new'; #busy = false;
  constructor(loader, release, md5) {
    this.#loader = loader; this.#release = validateManifest(release); this.#md5 = md5;
  }
  get phase() { return this.#phase; }
  invalidate() { this.#phase = 'closed'; this.#backup = undefined; this.#backupHash = undefined; }
  #check(phase) { requireThat(this.#phase === phase, 'Connection changed. Reconnect and make a new backup.'); }
  async #operation(phase, fn) {
    this.#check(phase); requireThat(!this.#busy, 'Another operation is running.'); this.#busy = true;
    try { return await fn(); }
    catch (e) { this.invalidate(); throw e; }
    finally { this.#busy = false; }
  }
  async #profile(bytes) {
    requireThat(bytes.length >= 0x9000, 'Incomplete device profile.');
    requireThat(await sha256(bytes.slice(0, 0x8000)) === this.#release.bootloaderSha256,
      'Bootloader does not match the supported MP24 sample. Installation is blocked.');
    requireThat(await sha256(bytes.slice(0x8000, 0x9000)) === this.#release.partitionSha256,
      'Partition layout does not match the supported MP24 sample. Installation is blocked.');
  }
  async identify(confirmed) {
    return this.#operation('new', async () => {
      requireThat(confirmed === true, 'Confirm the physical MakerPhone 2 / MP24 board first.');
      await this.#loader.main(); this.#check('new');
      requireThat(this.#loader.chip?.CHIP_NAME === 'ESP32-S3', 'This device is not an ESP32-S3 MakerPhone.');
      const security = await this.#loader.getSecurityInfo();
      requireThat(security?.parsedFlags?.SECURE_BOOT_EN === false &&
        security.parsedFlags.SECURE_DOWNLOAD_ENABLE === false && security.flashCryptCnt === 0,
        'Protected or encrypted devices are not supported.');
      requireThat(await this.#loader.detectFlashSize() === '4MB', 'This release requires the 4 MB MP24 profile.');
      await this.#profile(await this.#loader.readFlash(0, 0x9000)); this.#check('new');
      this.#phase = 'identified';
    });
  }
  async backup(progress) {
    return this.#operation('identified', async () => {
      const bytes = await this.#loader.readFlash(0, FLASH_BYTES, progress); this.#check('identified');
      requireThat(bytes.length === FLASH_BYTES, 'Backup is incomplete.');
      requireThat(this.#md5(bytes) === await this.#loader.flashMd5sum(0, FLASH_BYTES), 'Backup transfer checksum failed.');
      await this.#profile(bytes);
      const descriptor = bytes.slice(APP_OFFSET + 32, APP_OFFSET + 112);
      const project = new TextDecoder().decode(descriptor.slice(48, 80)).split('\0')[0];
      const factory = new DataView(descriptor.buffer).getUint32(0, true) === 0xabcd5432 && project === 'makerphone_mp24';
      let known = factory;
      for (const candidate of [this.#release, ...this.#release.previousReleases]) {
        if (known) break;
        known = await sha256(bytes.slice(APP_OFFSET, APP_OFFSET + candidate.size)) === candidate.sha256;
      }
      requireThat(known,
        'Existing application is not the supported factory firmware or a recognized HackerPhone release. Keep the device unchanged and contact support.');
      this.#check('identified'); this.#backup = bytes.slice(); this.#backupHash = await sha256(bytes);
      this.#check('identified'); this.#phase = 'backed-up';
      return {bytes: bytes.slice(), sha256: this.#backupHash};
    });
  }
  async confirmSavedBackup(bytes) {
    return this.#operation('backed-up', async () => {
      requireThat(bytes.length === FLASH_BYTES && await sha256(bytes) === this.#backupHash,
        'That file does not match this device backup. Reconnect and save a fresh backup.');
      this.#check('backed-up'); this.#phase = 'ready';
    });
  }
  async install(image, progress) {
    return this.#operation('ready', async () => {
      await validateImage(image, this.#release);
      // Detect a replaced/restarted device before the first flash-write command.
      requireThat(this.#md5(this.#backup) === await this.#loader.flashMd5sum(0, FLASH_BYTES),
        'Device contents changed after backup. Reconnect and back up again.');
      this.#check('ready'); this.#phase = 'writing';
      await this.#loader.writeFlash({fileArray: [{data: image, address: APP_OFFSET}],
        flashMode: 'keep', flashFreq: 'keep', flashSize: 'keep', eraseAll: false, compress: true,
        calculateMD5Hash: this.#md5, reportProgress: (_, done, total) => progress?.('Writing', done, total)});
      this.#check('writing');
      const written = await this.#loader.readFlash(APP_OFFSET, image.length,
        (_, done, total) => progress?.('Verifying application', done, total));
      requireThat(await sha256(written) === this.#release.sha256, 'Read-back verification failed. Keep your recovery backup and retry from a new connection.');
      for (const [offset, size] of [[0, APP_OFFSET], [APP_OFFSET + APP_LIMIT, FLASH_BYTES - APP_OFFSET - APP_LIMIT]]) {
        requireThat(await this.#loader.flashMd5sum(offset, size) === this.#md5(this.#backup.slice(offset, offset + size)),
          'Protected storage verification failed. Keep your backup and contact support before restarting.');
      }
      this.#check('writing'); this.#phase = 'complete';
      this.#backup = undefined;
    });
  }
}
