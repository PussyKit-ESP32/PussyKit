/* Synthetic fixtures only. Not installable firmware or personal flash dumps. */
import {makeFixture,SimulatedAdapter} from './updater-fixtures.mjs?v=w11-i2-20261217';
import {InstallFlow} from './install-core.mjs?v=w11-i2-20261217';
import {sha256,FLASH_SIZE,APP_OFFSET} from './updater-core.mjs?v=w11-i2-20261217';
export async function makeInstallFixture(mode='factory-first'){
 const old=await makeFixture(true),boot=new Uint8Array(64).fill(0x33);boot[0]=0xe9;boot[1]=1;boot[12]=9;boot[13]=0;old.prefix.set(boot);const layout={bootloaderBytes:boot.length,bootloaderSha256:await sha256(boot),partitionSha256:await sha256(old.prefix.slice(0x8000,0x8c00))};old.manifest.layout=layout;
 const image=old.image.slice();image[30]^=1;const app={role:'app',offset:APP_OFFSET,bytes:image.length,sha256:await sha256(image)};
 const p={schema:1,fixture:true,enabled:false,mode,hardware:'MeowKit-ESP32-S3-N16R8',version:'v0.0.3-dev',critical:true,criticalReason:'Synthetic first/recovery fixture; no real release approval',target:{settingsSchema:3,restorePolicy:'explicit-only',layout,image:app},approvals:{images:false,hardware:false,rights:false,po:false},erasePolicy:mode==='recovery-app'?'app-sectors-only':'explicit-full-chip',preserveSettings:mode==='recovery-app',parts:[]};let parts=new Map();
 if(mode.includes('factory')){parts=new Map([['bootloader',boot],['partitions',old.prefix.slice(0x8000,0x8c00)],['otadata',old.prefix.slice(0xe000,0x10000)],['app',image]]);p.parts=[{role:'bootloader',offset:0},{role:'partitions',offset:0x8000},{role:'otadata',offset:0xe000},app];}
 else if(mode==='recovery-app'){p.parts=[app];parts.set('app',image);}
 else{const bytes=new Uint8Array(FLASH_SIZE).fill(255);bytes.set(old.prefix);bytes.set(image,APP_OFFSET);p.parts=[{role:'backup',offset:0}];parts.set('backup',bytes);p.scope='local-device-only';p.device='020000000001';}
 for(const d of p.parts){d.bytes=parts.get(d.role).length;d.sha256=await sha256(parts.get(d.role));}
 const raw=new TextEncoder().encode(JSON.stringify(p));return {old,profile:p,raw,pin:await sha256(raw),parts};
}
export class FakeInstallAdapter extends SimulatedAdapter{
 constructor(f){super(f.old);this.installFixture=f;this.bytes.set(f.old.prefix);this.bytes.set(f.old.image,APP_OFFSET);this.partialErase=false;this.failWrite=false;this.corruptReadback=false;this.mismatchBackups=false;this.fullReads=0;}
 async read(at,size){const bytes=await super.read(at,size);if(size===FLASH_SIZE){this.fullReads++;if(this.mismatchBackups&&this.fullReads===2)bytes[200000]^=1;}if(this.corruptReadback&&this.lastPart&&at===this.lastPart.offset&&size===this.lastPart.bytes)bytes[20]^=1;return bytes;}
 async eraseInstall(){this.calls.push('erase');if(this.partialErase)this.bytes.fill(255,0,65536);else this.bytes.fill(255);}
 async writeInstallPart(profile,part,bytes,progress){this.calls.push(['part',part.role,part.offset,bytes.length]);if(this.failWrite)throw Error('Synthetic write failure');this.bytes.set(bytes,part.offset);this.calls.push('part-written');this.lastPart=part;progress(bytes.length,bytes.length);}
 async runtime(){this.calls.push('runtime');return {version:this.installFixture.profile.version,capsFirmware:this.installFixture.profile.version,device:this.device};}
}
export async function fakeBackupSave(backups){const copies=backups.map(b=>b.bytes.slice());return {saved:true,verified:await sha256(copies[0])===backups[0].sha256&&await sha256(copies[1])===backups[1].sha256,sha256:await sha256(copies[0])};}
export async function installSimulation(mode,{fault='none',onEvent=()=>{}}={}){const f=await makeInstallFixture(mode),io=new FakeInstallAdapter(f),flow=new InstallFlow(io,{onEvent});if(fault==='backup')io.mismatchBackups=true;if(fault==='erase')io.partialErase=true;if(fault==='digest')io.badDigest=true;if(fault==='write')io.failWrite=true;if(fault==='readback')io.corruptReadback=true;if(fault==='chip')io.identity=async()=>({chip:'ESP32',chipId:0});try{await flow.prepare(f.raw,f.pin,f.parts,{boardConfirmed:true});await flow.execute({confirmed:true,dataLossConfirmed:true,saveBackups:fakeBackupSave});return {result:'SIMULATED PASS',events:flow.events,calls:io.calls};}catch(e){return {result:'SIMULATED BLOCKED',code:e.code||'TRANSPORT_ERROR',events:flow.events,calls:io.calls};}}
