import {test} from 'node:test';
import assert from 'node:assert/strict';
import {createHash} from 'node:crypto';
import {readFile} from 'node:fs/promises';
import {SafeInstaller, sha256, validateManifest, validateImage, APP_OFFSET, APP_LIMIT, FLASH_BYTES} from '../web/safety.mjs';
import {ESPLoader, getStubJsonByChipName} from '../web/vendor/esptool-0.7.0.mjs';
import SparkMD5 from '../web/vendor/spark-md5-3.0.2.js';
const md5 = b => SparkMD5.ArrayBuffer.hash(b.buffer.slice(b.byteOffset,b.byteOffset+b.byteLength));
async function fixture() {
  const bytes = new Uint8Array(FLASH_BYTES).fill(0xff);
  const image = new Uint8Array(512); image[0]=0xe9; image[12]=9;
  new DataView(image.buffer).setUint32(32,0xabcd5432,true);
  bytes.set(image, APP_OFFSET);
  bytes.set(new TextEncoder().encode('makerphone_mp24\0'), APP_OFFSET + 80);
  const release = {chip:'ESP32-S3',flashBytes:FLASH_BYTES,appOffset:APP_OFFSET,appLimit:APP_LIMIT,
    size:image.length,file:'firmware/hackerphone-test.bin',sha256:await sha256(image),
    bootloaderSha256:await sha256(bytes.slice(0,0x8000)),partitionSha256:await sha256(bytes.slice(0x8000,0x9000))};
  const loader = {chip:{CHIP_NAME:'ESP32-S3'}, writes:[], main:async()=>{},
    getSecurityInfo:async()=>({parsedFlags:{SECURE_BOOT_EN:false,SECURE_DOWNLOAD_ENABLE:false},flashCryptCnt:0}),
    detectFlashSize:async()=> '4MB', readFlash:async(a,n)=>bytes.slice(a,a+n),
    flashMd5sum:async(a,n)=>md5(bytes.slice(a,a+n)),
    writeFlash:async options=>{loader.writes.push(options);bytes.set(options.fileArray[0].data,options.fileArray[0].address);}};
  const session=new SafeInstaller(loader,release,md5);
  const ready=async()=>{await session.identify(true);const backup=await session.backup();await session.confirmSavedBackup(backup.bytes);};
  return {bytes,image,release,loader,session,ready};
}
test('successful install writes only app and verifies all protected regions',async()=>{
  const f=await fixture(), original=f.bytes.slice(); await f.ready();await f.session.install(f.image);
  assert.equal(f.session.phase,'complete');assert.equal(f.loader.writes.length,1);
  const o=f.loader.writes[0];assert.equal(o.eraseAll,false);assert.equal(o.flashMode,'keep');assert.equal(o.flashSize,'keep');assert.equal(o.flashFreq,'keep');
  assert.equal(o.fileArray.length,1);assert.equal(o.fileArray[0].address,APP_OFFSET);
  assert.deepEqual(f.bytes.slice(0,APP_OFFSET),original.slice(0,APP_OFFSET));
  assert.deepEqual(f.bytes.slice(APP_OFFSET+APP_LIMIT),original.slice(APP_OFFSET+APP_LIMIT));
});
for (const kind of ['no confirmation','wrong chip','wrong flash','secure boot','encrypted','wrong bootloader','wrong partition']) {
  test(`blocks ${kind} without any writes`,async()=>{
    const f=await fixture();
    if(kind==='wrong chip') f.loader.chip.CHIP_NAME='ESP32-C3';
    if(kind==='wrong flash') f.loader.detectFlashSize=async()=> '8MB';
    if(kind==='secure boot') f.loader.getSecurityInfo=async()=>({parsedFlags:{SECURE_BOOT_EN:true},flashCryptCnt:0});
    if(kind==='encrypted') f.loader.getSecurityInfo=async()=>({parsedFlags:{SECURE_BOOT_EN:false,SECURE_DOWNLOAD_ENABLE:false},flashCryptCnt:1});
    if(kind==='wrong bootloader') f.bytes[0]^=1;
    if(kind==='wrong partition') f.bytes[0x8000]^=1;
    await assert.rejects(f.session.identify(kind!=='no confirmation'));assert.equal(f.loader.writes.length,0);
  });
}
test('cannot skip backup or saved-file verification',async()=>{
  const f=await fixture();await f.session.identify(true);await assert.rejects(f.session.install(f.image));
  await f.session.backup();await assert.rejects(f.session.install(f.image));assert.equal(f.loader.writes.length,0);
});
for(const kind of ['short read','bad checksum','unknown app'])test(`rejects backup: ${kind}`,async()=>{
  const f=await fixture();await f.session.identify(true);
  if(kind==='short read') f.loader.readFlash=async()=>new Uint8Array(100);
  if(kind==='bad checksum') f.loader.flashMd5sum=async()=> 'wrong';
  if(kind==='unknown app') f.bytes[APP_OFFSET+80]=0;
  await assert.rejects(f.session.backup());assert.equal(f.loader.writes.length,0);
});
test('rejects a different saved file',async()=>{
  const f=await fixture();await f.session.identify(true);const b=await f.session.backup();b.bytes[100]^=1;
  await assert.rejects(f.session.confirmSavedBackup(b.bytes));assert.equal(f.loader.writes.length,0);
});
test('a recognized older image can upgrade without relaxing device or backup checks',async()=>{
  const f=await fixture();f.bytes.fill(0xff,APP_OFFSET,APP_OFFSET+1024);
  const previous=new Uint8Array(768).fill(42);previous[0]=0xe9;f.bytes.set(previous,APP_OFFSET);
  const release={...f.release,previousReleases:[{size:previous.length,sha256:await sha256(previous)}]};
  const session=new SafeInstaller(f.loader,release,md5);
  await session.identify(true);const backup=await session.backup();await session.confirmSavedBackup(backup.bytes);await session.install(f.image);
  assert.equal(session.phase,'complete');assert.equal(f.loader.writes.length,1);
});
test('a modified older image is rejected and fingerprint lists are immutable',async()=>{
  const f=await fixture();const previous=f.bytes.slice(APP_OFFSET,APP_OFFSET+768);
  const prior={size:previous.length,sha256:await sha256(previous)};
  const session=new SafeInstaller(f.loader,{...f.release,previousReleases:[prior]},md5);
  f.bytes[APP_OFFSET+80]=0;prior.sha256=await sha256(f.bytes.slice(APP_OFFSET,APP_OFFSET+768));
  await session.identify(true);await assert.rejects(session.backup());assert.equal(f.loader.writes.length,0);
  for(const previousReleases of [[{size:APP_LIMIT+4,sha256:f.release.sha256}],[{size:512,sha256:'x'}],{}])
    assert.throws(()=>validateManifest({...f.release,previousReleases}));
});
for(const kind of ['wrong image','device changed','disconnect'])test(`blocks install: ${kind}`,async()=>{
  const f=await fixture();await f.ready();
  if(kind==='wrong image')f.image[256]^=1;
  if(kind==='device changed')f.bytes[100]^=1;
  if(kind==='disconnect')f.session.invalidate();
  await assert.rejects(f.session.install(f.image));assert.equal(f.loader.writes.length,0);
});
for(const kind of ['write failure','app mismatch','protected storage changed'])test(`never reports success after ${kind}`,async()=>{
  const f=await fixture();await f.ready();const write=f.loader.writeFlash;
  f.loader.writeFlash=async o=>{if(kind==='write failure')throw Error('USB gone');await write(o);if(kind==='app mismatch')f.bytes[APP_OFFSET+256]^=1;if(kind==='protected storage changed')f.bytes[0x9000]^=1;};
  await assert.rejects(f.session.install(f.image));assert.notEqual(f.session.phase,'complete');
});
test('disconnect during asynchronous identify cannot restore a valid state',async()=>{
  const f=await fixture();f.loader.detectFlashSize=async()=>{f.session.invalidate();return '4MB';};
  await assert.rejects(f.session.identify(true));assert.equal(f.session.phase,'closed');
});
test('concurrent installs cannot write twice',async()=>{
  const f=await fixture();await f.ready();const a=f.session.install(f.image);await assert.rejects(f.session.install(f.image));await a;assert.equal(f.loader.writes.length,1);
});
test('release manifest cannot alter write boundaries or fetch an arbitrary URL',async()=>{
  const {release}=await fixture();
  for(const change of [{appOffset:0},{appLimit:0x400000},{size:APP_LIMIT+4},{file:'https://evil.invalid/x.bin'},{sha256:'x'}])assert.throws(()=>validateManifest({...release,...change}));
});
test('public release is a hash-checked S3 application, pinned loader/stub loads offline',async()=>{
  const release=validateManifest(JSON.parse(await readFile(new URL('../web/manifest.json',import.meta.url))));
  const image=new Uint8Array(await readFile(new URL('../web/'+release.file,import.meta.url)));
  await validateImage(image,release);
  assert.equal(typeof ESPLoader.prototype.writeFlash,'function');
  const stub=await getStubJsonByChipName('ESP32-S3');assert.ok(stub.text.length>0);
  assert.equal(md5(image),createHash('md5').update(image).digest('hex'));
});
