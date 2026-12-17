/* Private full-flash backups stay in a user-selected local folder, never uploaded. */
import {requireThat,sha256,FLASH_SIZE,mac} from './updater-core.mjs?v=w11-i2-20261217';
const receipts=new WeakMap();
export async function selectBackupDirectory(){requireThat(globalThis.showDirectoryPicker,'VERIFIED_LOCAL_BACKUP_STORAGE_REQUIRED');return showDirectoryPicker({id:'pussykit-recovery',mode:'readwrite'});}
export async function captureAndSaveBackups(io,directory,device,{check=()=>{},onEvent=()=>{}}={}){
 requireThat(directory?.getFileHandle,'LOCAL_BACKUP_DIRECTORY_REQUIRED');
 const buffers=[],digests=[],names=[],suffix=crypto.randomUUID();
 for(let i=0;i<2;i++){
  check();onEvent({phase:'backup',status:`Reading private full backup ${i+1}/2`});const bytes=await io.read(0,FLASH_SIZE);check();requireThat(bytes.length===FLASH_SIZE,'FULL_BACKUP_SIZE');const digest=await sha256(bytes);
  if(i)requireThat(digest===digests[0],'FULL_BACKUP_MISMATCH');buffers.push(bytes);digests.push(digest);
 }
 for(let i=0;i<2;i++){
  check();const name=`PussyKit-private-recovery-${suffix}-${i+1}.bin`;
  try{await directory.getFileHandle(name);requireThat(false,'BACKUP_FILE_EXISTS');}catch(e){if(e.name!=='NotFoundError')throw e;}
  const file=await directory.getFileHandle(name,{create:true}),writer=await file.createWritable();
  try{await writer.write(buffers[i]);await writer.close();}catch(e){try{await writer.abort();}catch{}throw e;}
  check();const saved=await file.getFile();requireThat(saved.size===FLASH_SIZE&&await sha256(new Uint8Array(await saved.arrayBuffer()))===digests[i],'BACKUP_SAVE_UNVERIFIED');names.push(name);
 }
 const receipt=Object.freeze({saved:true,verified:true,count:2,sha256:digests[0]});receipts.set(receipt,{io,device:mac(device),digest:digests[0],capturedAt:Date.now()});onEvent({phase:'backup',status:'Two equal full backups saved and independently re-read locally'});
 return {backups:buffers.map((bytes,i)=>({bytes,sha256:digests[i],device:mac(device)})),receipt,names};
}
export function verifySavedBackups(receipt,io,device,digest){const s=receipts.get(receipt);requireThat(s&&s.io===io&&Date.now()-s.capturedAt>=0&&Date.now()-s.capturedAt<=600000&&s.device===mac(device)&&s.digest===digest,'BACKUP_SAVE_UNVERIFIED');}
