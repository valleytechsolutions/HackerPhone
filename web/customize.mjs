import {WIDTH,HEIGHT,encodeWallpaper,uploadPath,uploadWallpaper} from './wallpaper-format.mjs';
const $=id=>document.getElementById(id), canvas=$('preview'),ctx=canvas.getContext('2d');
let bitmap,bytes,running=false,cancelled=false;
const source=document.createElement('canvas');source.width=WIDTH;source.height=HEIGHT;const image=source.getContext('2d',{willReadFrequently:true});
function state(text){$('result').textContent=text;}
function controls(){$('send').disabled=!bytes||running||!navigator.serial||!isSecureContext;$('save').disabled=!bytes||running;$('photo').disabled=running;$('position').disabled=running;$('horizontal').disabled=running;$('cancel').hidden=!running;}
function draw(){if(!bitmap)return;const scale=Math.max(WIDTH/bitmap.width,HEIGHT/bitmap.height),w=bitmap.width*scale,h=bitmap.height*scale;
 image.fillStyle='#000';image.fillRect(0,0,WIDTH,HEIGHT);image.drawImage(bitmap,-(w-WIDTH)*Number($('horizontal').value)/100,-(h-HEIGHT)*Number($('position').value)/100,w,h);bytes=encodeWallpaper(image.getImageData(0,0,WIDTH,HEIGHT).data);
 ctx.fillStyle='#000';ctx.fillRect(0,0,160,128);ctx.drawImage(source,0,30);ctx.fillStyle='#002b15';ctx.fillRect(0,0,160,15);ctx.fillStyle='#cfffe2';ctx.font='8px monospace';ctx.fillText('HACKERPHONE    ▂▄▆█',4,10);ctx.fillText('LTE connected',4,24);
 ctx.fillStyle='#050a08';ctx.fillRect(0,30,79,86);const names=['Phone','Contacts','Messages','Security','Infrared','SD files'];for(let i=0;i<6;i++){ctx.fillStyle=i?'#050a08':'#135130';ctx.fillRect(2,33+i*13,75,12);ctx.fillStyle='#fff';ctx.fillText(names[i],5,42+i*13);}ctx.fillStyle='#b0cdbb';ctx.fillText('A:Open  C:Home',3,126);controls();}
$('photo').addEventListener('change',async()=>{try{bytes=undefined;controls();const file=$('photo').files[0];if(!file)return;if(!['image/png','image/jpeg','image/webp'].includes(file.type)||file.size>10*1024*1024)throw Error('Choose a PNG, JPEG or WebP under 10 MB.');const next=await createImageBitmap(file);if(next.width*next.height>32e6){next.close();throw Error('Choose an image below 32 megapixels.');}bitmap?.close();bitmap=next;draw();state('Ready. Adjust the crop, then download or transfer.');}catch(e){state(e.message);controls();}});
for(const id of ['position','horizontal'])$(id).addEventListener('input',draw);
$('save').addEventListener('click',()=>{const url=URL.createObjectURL(new Blob([bytes],{type:'application/octet-stream'}));const a=document.createElement('a');a.href=url;a.download=uploadPath().split('/').pop();a.click();setTimeout(()=>URL.revokeObjectURL(url),3000);});
$('cancel').addEventListener('click',()=>{cancelled=true;state('Cancelling after the current chunk…');});
$('send').addEventListener('click',async()=>{
 if(running||!bytes)return;running=true;cancelled=false;controls();let port,reader,writer,pump,pending,closed=false,buffer='';
 try{
  port=await navigator.serial.requestPort();await port.open({baudRate:115200});reader=port.readable.getReader();writer=port.writable.getWriter();
  pump=(async()=>{try{const decoder=new TextDecoder();while(!closed){const {value,done}=await reader.read();if(done)break;buffer+=decoder.decode(value,{stream:true});let n;while((n=buffer.indexOf('\n'))>=0){const line=buffer.slice(0,n).trim();buffer=buffer.slice(n+1);if(pending&&line.startsWith(pending.prefix)){const {resolve,timer}=pending;pending=undefined;clearTimeout(timer);resolve(line);}}if(buffer.length>8192)buffer='';}}catch(e){if(pending){clearTimeout(pending.timer);pending.reject(e);pending=undefined;}}})();
  const command=(text,prefix)=>new Promise((resolve,reject)=>{if(pending){reject(Error('Serial operation already active.'));return;}const timer=setTimeout(()=>{pending=undefined;reject(Error('Phone did not reply. Reconnect and try again.'));},10000);pending={resolve,reject,timer,prefix};writer.write(new TextEncoder().encode(text+'\n')).catch(e=>{clearTimeout(timer);pending=undefined;reject(e);});});
  state('Checking HackerPhone and SD card…');const path=await uploadWallpaper(command,bytes,uploadPath(),{cancelled:()=>cancelled,progress:(n,total)=>{$('transfer-progress').value=n/total*100;state(`Saving wallpaper · ${Math.round(n/total*100)}%`);}});
  state(`Wallpaper selected. Saved to ${path}`);
 }catch(e){state(e.name==='NotFoundError'?'No USB device selected.':e.message);}
 finally{closed=true;if(pending){clearTimeout(pending.timer);pending=undefined;}try{await reader?.cancel();await pump;reader?.releaseLock();writer?.releaseLock();await port?.close();}catch{}running=false;controls();}
});controls();
