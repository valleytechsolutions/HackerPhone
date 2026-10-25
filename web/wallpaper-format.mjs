export const WIDTH=160, HEIGHT=86, SIZE=16+WIDTH*HEIGHT*2;
export function crc32(bytes){let crc=0xffffffff;for(const b of bytes){crc^=b;for(let i=0;i<8;i++)crc=(crc>>>1)^(0xedb88320&-(crc&1));}return (crc^0xffffffff)>>>0;}
export function encodeWallpaper(rgba){
  if(!(rgba instanceof Uint8ClampedArray || rgba instanceof Uint8Array)||rgba.length!==WIDTH*HEIGHT*4)throw Error('Expected a 160 × 86 RGBA image.');
  const out=new Uint8Array(SIZE),view=new DataView(out.buffer);out.set([72,80,87,49]);view.setUint16(4,WIDTH,true);view.setUint16(6,HEIGHT,true);view.setUint32(8,SIZE-16,true);
  for(let i=0;i<WIDTH*HEIGHT;i++){const a=rgba[i*4+3]/255,r=Math.round(rgba[i*4]*a),g=Math.round(rgba[i*4+1]*a),b=Math.round(rgba[i*4+2]*a);view.setUint16(16+i*2,((r>>3)<<11)|((g>>2)<<5)|(b>>3),false);}
  view.setUint32(12,crc32(out.subarray(16)),true);return out;
}
export function validateWallpaper(bytes){if(!(bytes instanceof Uint8Array)||bytes.length!==SIZE)return false;const v=new DataView(bytes.buffer,bytes.byteOffset,bytes.byteLength);return v.getUint32(0,false)===0x48505731&&v.getUint16(4,true)===WIDTH&&v.getUint16(6,true)===HEIGHT&&v.getUint32(8,true)===SIZE-16&&v.getUint32(12,true)===crc32(bytes.subarray(16));}
export function uploadPath(now=Date.now(),random=crypto.getRandomValues(new Uint32Array(1))[0]){return `/hackerphone/wallpapers/custom-${now.toString(36)}-${random.toString(16)}.hpw`;}
export async function uploadWallpaper(command,bytes,path,{cancelled=()=>false,progress=()=>{}}={}){
  if(!validateWallpaper(bytes)||!/^\/hackerphone\/wallpapers\/[a-zA-Z0-9_-]{1,90}\.hpw$/.test(path))throw Error('Invalid wallpaper or destination.');
  const info=await command('INFO','HP_INFO ');
  if(!/^HP_INFO v0\.(?:8|9|[1-9]\d)\.[^ ]+ MP24 /.test(info)||!/(?:^| )sd=1(?: |$)/.test(info))throw Error('Install HackerPhone 0.8 or newer and insert a working SD card first.');
  const phone=await command('PHONE STATUS','HP_PHONE ');if(!/(?:^| )call=0(?: |$)/.test(phone))throw Error('End the phone call before transferring a wallpaper.');
  let begun=false;
  async function fileCommand(text,done){const line=await command(text,'HP_FILE ');if(!line.startsWith('HP_FILE OK ')||!line.includes(`done=${done} `)||!line.endsWith(`path=${path}`))throw Error('Phone rejected the SD write. Existing files are never overwritten.');}
  try{
    if(cancelled())throw Error('Transfer cancelled.');
    await fileCommand(`UPLOAD BEGIN ${bytes.length} ${crc32(bytes).toString(16).padStart(8,'0')} ${path}`,0);begun=true;
    for(let offset=0;offset<bytes.length;offset+=96){if(cancelled())throw Error('Transfer cancelled.');const block=bytes.subarray(offset,offset+96);await fileCommand(`UPLOAD DATA ${offset} ${Array.from(block,b=>b.toString(16).padStart(2,'0')).join('')}`,offset+block.length);progress(offset+block.length,bytes.length);}
    if(cancelled())throw Error('Transfer cancelled.');await fileCommand('UPLOAD END',bytes.length);begun=false;
    const applied=await command(`WALLPAPER APPLY ${path}`,'HP_WALLPAPER ');if(applied!=='HP_WALLPAPER OK')throw Error(`Saved on SD at ${path}; select it under Settings → Wallpaper.`);
    return path;
  }catch(error){if(begun)try{await command('FILE CANCEL','HP_FILE ');}catch{}throw error;}
}
