import {authorizePublicUpdate,validateEntry,validateLocalTest,withLocalWriteLock,reserveWrite,readbackFinished,runtimeFinished} from './update-authorization.mjs?v=w11-i2-20261217';
import {verifySavedBackups} from './update-backups.mjs?v=w11-i2-20261217';
/* Local updater policy. No browser APIs, firmware writes or credentials here. */
export const APP_OFFSET=0x800000, APP_SIZE=0x7f0000, FLASH_SIZE=0x1000000;
export class UpdateError extends Error{constructor(code){super(code);this.code=code;}}
export function requireThat(ok,code){if(!ok)throw new UpdateError(code);}
export async function sha256(bytes){return [...new Uint8Array(await crypto.subtle.digest('SHA-256',bytes))].map(x=>x.toString(16).padStart(2,'0')).join('');}
export function crc32(bytes,seed=0){let c=(seed^0xffffffff)>>>0;for(const b of bytes){c^=b;for(let i=0;i<8;i++)c=(c>>>1)^((c&1)?0xedb88320:0);}return (c^0xffffffff)>>>0;}
const dv=b=>new DataView(b.buffer,b.byteOffset,b.byteLength);
const key=b=>new TextDecoder().decode(b.subarray(0,b.indexOf(0)<0?b.length:b.indexOf(0)));
const hash=s=>typeof s==='string'&&/^[a-f0-9]{64}$/.test(s);
export const mac=s=>String(s).toLowerCase().replace(/[:-]/g,'');
export async function verifyAppImage(image,descriptor){requireThat(image instanceof Uint8Array&&descriptor.offset===APP_OFFSET&&Number.isSafeInteger(descriptor.bytes)&&descriptor.bytes>24&&descriptor.bytes<=APP_SIZE&&image.length===descriptor.bytes&&await sha256(image)===descriptor.sha256,'BIN_SHA256');requireThat(image[0]===0xe9&&image[1]>0&&image[1]<=16&&dv(image).getUint16(12,true)===9,'IMAGE_CHIP');requireThat(APP_OFFSET+Math.ceil(image.length/4096)*4096<=APP_OFFSET+APP_SIZE,'SECTOR_RANGE');}
export function fastEligible(m){return !m.critical&&m.baselineBound===true&&m.dependenciesUnchanged===true&&m.bootloaderUnchanged===true&&m.partitionsUnchanged===true&&Array.isArray(m.changedFiles)&&m.changedFiles.length>0&&m.changedFiles.every(p=>!p.startsWith('src/app/usb/')&&!p.startsWith('src/app/settings/')&&!p.startsWith('src/app/launcher/')&&(p.startsWith('src/app/')||p.startsWith('test/')||p.startsWith('docs/')||p.startsWith('software/')||p.endsWith('.md')||(p==='src/bsp/config.h'&&m.versionOnlyConfig===true)));}
export async function verifyRelease(raw,expectedHash,image){
 requireThat(raw instanceof Uint8Array&&raw.length<=131072,'MANIFEST_SIZE');requireThat(hash(expectedHash)&&await sha256(raw)===expectedHash,'MANIFEST_SHA256');
 let m;try{m=JSON.parse(new TextDecoder().decode(raw));}catch{throw new UpdateError('MANIFEST_JSON');}
 requireThat(m.schema===1&&m.route==='update'&&m.hardware==='MeowKit-ESP32-S3-N16R8'&&/^v\d+\.\d+\.\d+-dev$/.test(m.version),'MANIFEST_CONTRACT');
 requireThat(typeof m.critical==='boolean'&&typeof m.settingsSchema==='number'&&m.settingsSchema===3&&m.settingsPolicy==='same-schema-no-restore','SETTINGS_POLICY');
 requireThat(hash(m.image?.sha256)&&m.image.offset===APP_OFFSET&&Number.isSafeInteger(m.image.bytes)&&m.image.bytes>24&&m.image.bytes<=APP_SIZE,'IMAGE_RANGE');
 requireThat(image instanceof Uint8Array&&image.length===m.image.bytes&&await sha256(image)===m.image.sha256,'BIN_SHA256');
 requireThat(image[0]===0xe9&&image[1]>0&&image[1]<=16&&dv(image).getUint16(12,true)===9,'IMAGE_CHIP');
 requireThat(m.image.offset+Math.ceil(image.length/4096)*4096<=APP_OFFSET+APP_SIZE,'SECTOR_RANGE');
 requireThat(hash(m.layout?.bootloaderSha256)&&hash(m.layout?.partitionSha256)&&Number.isSafeInteger(m.layout.bootloaderBytes)&&m.layout.bootloaderBytes>0&&m.layout.bootloaderBytes<=0x8000,'LAYOUT_MANIFEST');
 requireThat(Array.isArray(m.sources)&&m.sources.length>0&&m.sources.every(s=>hash(s.sha256)&&/^[a-f0-9]{32}$/.test(s.md5)&&Number.isSafeInteger(s.bytes)&&s.bytes>24&&s.bytes<=APP_SIZE&&s.settingsSchema===3),'SOURCE_COMPATIBILITY');
 requireThat(m.critical||fastEligible(m),'FAST_CLASSIFICATION_REJECTED');
 return structuredClone(m);
}
export function verifyHardware(info){requireThat(info.chip==='ESP32-S3'&&info.chipId===9,'WRONG_CHIP');requireThat(info.flashBytes===FLASH_SIZE,'FLASH_CAPACITY');requireThat(info.flags===0&&info.secureBoot===false&&info.flashEncryption===false,'SECURITY_UNSUPPORTED');requireThat(/^[a-f0-9]{12}$/.test(mac(info.mac)),'CHIP_IDENTITY');return mac(info.mac);}
export async function verifyPrefix(prefix,m){
 requireThat(prefix instanceof Uint8Array&&prefix.length===0x10000,'PREFIX_LENGTH');
 requireThat(await sha256(prefix.slice(0,m.layout.bootloaderBytes))===m.layout.bootloaderSha256,'BOOTLOADER_MISMATCH');
 requireThat(await sha256(prefix.slice(0x8000,0x8c00))===m.layout.partitionSha256,'PARTITION_HASH');
 const v=dv(prefix),parts=[];for(let at=0x8000;at<0x8c00;at+=32){if(v.getUint16(at,true)!==0x50aa)break;parts.push({type:prefix[at+2],subtype:prefix[at+3],start:v.getUint32(at+4,true),size:v.getUint32(at+8,true),name:key(prefix.slice(at+12,at+28)),flags:v.getUint32(at+28,true)});}
 const a=parts.filter(p=>p.name==='app1');requireThat(a.length===1&&a[0].type===0&&a[0].subtype===0x11&&a[0].start===APP_OFFSET&&a[0].size===APP_SIZE&&a[0].flags===0,'APP1_CONTRACT');
 const end=APP_OFFSET+Math.ceil(m.image.bytes/4096)*4096;requireThat(parts.every(p=>p.name==='app1'||(p.start+p.size<=APP_OFFSET||p.start>=end)),'PARTITION_OVERLAP');
 const entries=[];for(const at of [0xe000,0xf000]){const e=prefix.slice(at,at+32);if(e.every(x=>x===255))continue;const n=v.getUint32(at,true),state=v.getUint32(at+24,true);requireThat(n>0&&n<0xffffffff&&v.getUint32(at+28,true)===crc32(e.slice(0,4),0xffffffff),'OTA_CRC');entries.push({sequence:n,state});}
 requireThat(entries.length>0&&new Set(entries.map(e=>e.sequence)).size===entries.length,'OTA_AMBIGUOUS');entries.sort((a,b)=>b.sequence-a.sequence);requireThat(entries[0].state===2&&(entries[0].sequence-1)%2===1,'ACTIVE_APP1_REQUIRED');return entries[0];
}
/* Conservative, read-only NVS v2 sentinel reader. No passwords/values exported.
 * Transitional/corrupt pages or ambiguous live sentinel copies are refused.
 * Layout/CRC references: ESP-IDF v4.4.3 nvs_page.hpp/nvs_types.cpp. */
export function settingsProof(prefix){
 requireThat(prefix.length===0x10000,'PREFIX_LENGTH');const records=[],sequences=new Set();
 for(let at=0x9000;at<0xe000;at+=4096){const page=prefix.slice(at,at+4096),v=dv(page),state=v.getUint32(0,true);if(state===0xffffffff){requireThat(page.every(x=>x===255),'NVS_DIRTY_EMPTY');continue;}
  requireThat([0xfffffffe,0xfffffffc].includes(state)&&page[8]===0xfe,'NVS_UNSUPPORTED_STATE');const seq=v.getUint32(4,true);requireThat(!sequences.has(seq)&&seq<0xffffff00,'NVS_SEQUENCE');sequences.add(seq);requireThat(v.getUint32(28,true)===crc32(page.slice(4,28),0xffffffff),'NVS_PAGE_CRC');
  for(let i=0;i<126;){const bits=(page[32+Math.floor(i/4)]>>((i%4)*2))&3;if(bits!==2){requireThat(bits===0||bits===3,'NVS_BITMAP');i++;continue;}
   const pos=64+i*32,e=page.slice(pos,pos+32),span=e[2];requireThat(span>0&&i+span<=126,'NVS_SPAN');const data=new Uint8Array(28);data.set(e.slice(0,4));data.set(e.slice(8),4);requireThat(dv(e).getUint32(4,true)===crc32(data,0xffffffff),'NVS_ENTRY_CRC');
   for(let j=0;j<span;j++)requireThat(((page[32+Math.floor((i+j)/4)]>>(((i+j)%4)*2))&3)===2,'NVS_PARTIAL_ENTRY');
   const name=key(e.slice(8,24));if((e[0]===0&&name==='mk_cfg')||name==='nvs_ver'||name==='wifi_ssid')records.push({ns:e[0],name,type:e[1],span,value:dv(e).getInt32(24,true),data:e.slice(24),payload:page.slice(pos+32,pos+span*32)});i+=span;
  }
 }
 const ns=records.filter(e=>e.ns===0&&e.name==='mk_cfg');requireThat(ns.length===1&&ns[0].type===1&&ns[0].span===1&&ns[0].data[0]>0,'NVS_NAMESPACE');const id=ns[0].data[0];const versions=records.filter(e=>e.ns===id&&e.name==='nvs_ver');requireThat(versions.length===1&&versions[0].type===0x14&&versions[0].span===1,'NVS_SCHEMA_UNVERIFIED');
 // Schema 3 permits an absent wifi_ssid (firmware defaults to an unconfigured network).
 const ssids=records.filter(e=>e.ns===id&&e.name==='wifi_ssid');requireThat(ssids.length<=1,'SETTINGS_RESTORE_RISK');if(ssids.length){requireThat(ssids[0].type===0x21,'SETTINGS_RESTORE_RISK');const ssid=ssids[0],size=dv(ssid.data).getUint16(0,true);requireThat(size>1&&size<=ssid.payload.length&&size<=64&&ssid.payload[size-1]===0&&ssid.payload[0]!==0&&dv(ssid.data).getUint32(4,true)===crc32(ssid.payload.slice(0,size),0xffffffff),'SETTINGS_RESTORE_RISK');}
 return {schema:versions[0].value,restoreRisk:false};
}
export class Updater{
 constructor(adapter,{onEvent=()=>{}}={}){this.io=adapter;this.onEvent=onEvent;this.events=[];this.state='idle';this.busy=false;this.attempted=false;this.stopped=false;}
 event(phase,status,extra={}){this.state=phase;const item={phase,status,simulated:this.io.simulated===true,...extra};this.events.push(item);this.onEvent(item);}
 stop(){this.stopped=true;this.event('stopped','STOP requested; no next operation will start.');}
 safe(){requireThat(!this.stopped,'STOPPED');}
 async prepare(raw,pin,image,{authorization=null,publicApproval=false,publicOperation='update',boardConfirmed=false}={}){requireThat(!this.busy&&!this.attempted,'OPERATION_BUSY');this.busy=true;try{this.safe();this.event('prepare','Verifying manifest and local firmware');const m=await verifyRelease(raw,pin,image);this.image=image.slice();this.m=m;this.safe();this.event('connect','Reading ROM identity; no automatic bootloader entry');const info=await this.io.identity();this.id=verifyHardware(info);this.safe();const prefix=await this.io.read(0,0x10000);await verifyPrefix(prefix,m);const proof=settingsProof(prefix);requireThat(proof.schema===m.settingsSchema&&!proof.restoreRisk,'SETTINGS_SCHEMA_INCOMPATIBLE');this.prefix=prefix.slice();
   this.safe();const sources=[];for(const s of m.sources){this.safe();if(await this.io.sourceMatches(s))sources.push(s);}requireThat(sources.length===1,'SOURCE_FIRMWARE_UNKNOWN');this.source=sources[0];this.authorization=authorization;this.authorizationContext={critical:m.critical,manifestSha256:pin,imageSha256:m.image.sha256,version:m.version,device:this.id,sourceVersion:this.source.version,sourceSha256:this.source.sha256};if(publicApproval){authorization=await authorizePublicUpdate(raw,pin,image,this.authorizationContext,publicOperation,boardConfirmed,this.io);this.authorization=authorization;}let operation;if(authorization){operation=validateLocalTest(authorization,this.authorizationContext);validateEntry(authorization,this.io,this.authorizationContext);}requireThat(this.source.version!==m.version||operation==='reinstall','ALREADY_INSTALLED');this.safe();this.event('verify','Preflight PASS',{mode:m.critical?'critical-full':'regular-fast',version:m.version});return {mode:m.critical?'critical-full':'regular-fast',version:m.version,settingsPreserved:true};
  }catch(e){this.event('blocked',e.code||'TRANSPORT_ERROR');throw e;}finally{this.busy=false;}}
 async execute(options={}){if(this.io.simulated!==true){requireThat(options.authorization&&options.authorization===this.authorization,'PHYSICAL_FLASH_NOT_AUTHORIZED');return withLocalWriteLock(options.authorization,()=>this.executeChecked(options));}return this.executeChecked(options);}
 async executeChecked({confirmed=false,recovery,backups=[],authorization=null,backupReceipt=null}={}){requireThat(this.state==='verify'&&!this.busy&&!this.attempted,'NOT_READY');this.busy=true;try{
   this.safe();requireThat(confirmed,'CONFIRMATION_REQUIRED');const physical=this.io.simulated!==true;if(physical){requireThat(authorization&&authorization===this.authorization,'PHYSICAL_FLASH_NOT_AUTHORIZED');validateLocalTest(authorization,this.authorizationContext);validateEntry(authorization,this.io,this.authorizationContext);requireThat(this.m.critical,'CRITICAL_LOCAL_PROFILE_REQUIRED');}
   if(this.m.critical){requireThat(backups.length===2,'TWO_FULL_BACKUPS_REQUIRED');requireThat(backups.every(b=>b.bytes instanceof Uint8Array&&b.bytes.length===FLASH_SIZE&&mac(b.device)===this.id),'BACKUP_DEVICE_SIZE');const a=await sha256(backups[0].bytes),b=await sha256(backups[1].bytes);requireThat(a===b&&a===backups[0].sha256&&b===backups[1].sha256,'BACKUP_HASH');if(physical)verifySavedBackups(backupReceipt,this.io,this.id,a);requireThat(await sha256(backups[0].bytes.slice(0,0x10000))===await sha256(this.prefix),'BACKUP_PREFIX');requireThat(await sha256(backups[0].bytes.slice(APP_OFFSET,APP_OFFSET+this.source.bytes))===this.source.sha256,'BACKUP_SOURCE');
   }else{requireThat(recovery?.bytes instanceof Uint8Array&&recovery.bytes.length===FLASH_SIZE&&mac(recovery.device)===this.id&&await sha256(recovery.bytes)===recovery.sha256,'VERIFIED_RECOVERY_REQUIRED');await verifyPrefix(recovery.bytes.slice(0,0x10000),this.m);}
   this.safe();requireThat(verifyHardware(await this.io.identity())===this.id,'DEVICE_CHANGED');const live=await this.io.read(0,0x10000);await verifyPrefix(live,this.m);requireThat(await sha256(live)===await sha256(this.prefix),'PREFIX_CHANGED');requireThat(await this.io.sourceMatches(this.source),'SOURCE_CHANGED');this.safe();
   const permit=physical?reserveWrite(authorization,this.authorizationContext):null;this.attempted=true;this.event('install','Writing exactly one app1 image',{written:0,total:this.image.length});await this.io.write(APP_OFFSET,this.image.slice(),(written,total)=>{this.event('install','Write progress',{written,total});},permit);this.safe();
   requireThat(await this.io.verifyWrite(APP_OFFSET,this.image,permit),'WRITE_DIGEST_MISMATCH');if(this.m.critical){this.event('readback','Full written-image SHA256 readback');const digest=await sha256(await this.io.read(APP_OFFSET,this.image.length));requireThat(digest===this.m.image.sha256,'READBACK_SHA256');if(physical)readbackFinished(permit,digest);}
   this.safe();const preserved=await this.io.read(0,0x10000);await verifyPrefix(preserved,this.m);requireThat(await sha256(preserved)===await sha256(this.prefix),'SETTINGS_OR_PREFIX_CHANGED');this.safe();this.event('boot','Write and preserved prefix verified; checking runtime');await this.io.restart(permit);this.safe();const runtime=await this.io.runtime(permit);requireThat(runtime.version===this.m.version&&runtime.capsFirmware===this.m.version&&mac(runtime.device)===this.id,'RUNTIME_UNVERIFIED');if(physical)runtimeFinished(permit,runtime);this.event('finish',physical?'HARDWARE UPDATE VERIFIED — PO review required':'SIMULATED PASS — not hardware evidence',{verification:this.m.critical?'write-digest + full SHA256 readback':'write-digest (Fast); no full readback',version:this.m.version});return this.events;
  }catch(e){this.event(this.stopped?'stopped':'blocked',e.code||'TRANSPORT_ERROR');throw e;}finally{this.busy=false;}}
}
