import {installerSite} from './v2-site-policy.mjs?v=w11-i2-20261217';
import {PUBLIC_RELEASE} from './public-release-policy.mjs?v=w11-i2-20261217';
/* Local PO test safety gate, not device authentication or publisher attestation. */
import {requireThat,sha256,mac,APP_OFFSET,verifyRelease} from './updater-core.mjs?v=w11-i2-20261217';
const grants=new WeakMap(),permits=new WeakMap();
const browserEntries=new WeakMap();
// RAM-only handoff receipt, attached only after authenticated ACK and same-chip ROM selection.
export function recordBrowserEntry(io,binding){
 requireThat(io&&binding&&/^[a-f0-9]{12}$/.test(binding.device)&&/^[a-f0-9]{32}$/.test(binding.bootId)&&/^v\d+\.\d+\.\d+-dev$/.test(binding.version)&&['manifestSha256','imageSha256'].every(k=>/^[a-f0-9]{64}$/.test(binding[k])),'BROWSER_ENTRY_BINDING');
 browserEntries.set(io,Object.freeze({...binding}));
}
export function validateEntry(grant,io,c){
 const {profile:p}=current(grant),entry=browserEntries.get(io);
 if(entry){requireThat(p.entry==='authenticated-browser'&&entry.device===c.device&&entry.version===c.sourceVersion&&entry.manifestSha256===c.manifestSha256&&entry.imageSha256===c.imageSha256,'BROWSER_ENTRY_BINDING');}
 else requireThat(p.entry==='physical-boot'||p.allowPhysicalBootFallback===true,'AUTHENTICATED_BROWSER_ENTRY_REQUIRED');
 requireThat(io&&!io.closed,'PORT_CLOSED');
}
const origin=()=>globalThis.location?.origin;
export function loopback(value){try{const u=new URL(value);return ['http:','https:'].includes(u.protocol)&&['127.0.0.1','localhost','[::1]'].includes(u.hostname)&&u.origin===value&&!u.username&&!u.password;}catch{return false;}}
export function officialSite(value=origin()){return value===PUBLIC_RELEASE.origin&&globalThis.location?.origin===value&&String(globalThis.location?.pathname||'').startsWith(PUBLIC_RELEASE.path);}
function executionOrigin(value){return loopback(value)||officialSite(value);}
const sessionWindow=()=>{const now=Date.now();return {notBefore:now-1000,expiresAt:now+3599000};};
export async function authorizePublicUpdate(raw,pin,image,c,operation,confirmed,io=null){
 requireThat(installerSite(),'LOCAL_TEST_ORIGIN');requireThat(confirmed===true,'BOARD_CONFIRMATION_REQUIRED');
 requireThat(pin===PUBLIC_RELEASE.updatePin,'PUBLIC_RELEASE_BINDING');const m=await verifyRelease(raw,pin,image);
 requireThat(m.version===PUBLIC_RELEASE.version&&m.image.sha256===PUBLIC_RELEASE.imageSha256&&m.critical===true&&['update','reinstall'].includes(operation),'PUBLIC_RELEASE_BINDING');
 requireThat(/^[a-f0-9]{12}$/.test(mac(c.device))&&PUBLIC_RELEASE.sources.some(s=>s.version===c.sourceVersion&&s.sha256===c.sourceSha256),'PUBLIC_SOURCE_BINDING');
 const p={schema:1,id:'pussykit-public-'+crypto.randomUUID(),purpose:'local-hardware-test',operation,enabled:true,poApproved:true,critical:true,maximumWrites:1,eraseAll:false,appOffset:APP_OFFSET,origin:origin(),...sessionWindow(),device:mac(c.device),version:m.version,sourceVersion:c.sourceVersion,manifestSha256:pin,imageSha256:m.image.sha256,sourceSha256:c.sourceSha256,entry:browserEntries.has(io)?'authenticated-browser':'physical-boot',allowPhysicalBootFallback:true};
 const bytes=new TextEncoder().encode(JSON.stringify(p));return loadLocalTest(bytes,{id:p.id,sha256:await sha256(bytes),approved:true});
}
function state(grant){const s=grants.get(grant);requireThat(s,'LOCAL_TEST_APPROVAL_REQUIRED');requireThat(executionOrigin(origin())&&origin()===s.profile.origin,'LOCAL_TEST_ORIGIN');return s;}
function current(grant){const s=state(grant);requireThat(Date.now()>=s.profile.notBefore&&Date.now()<s.profile.expiresAt,'LOCAL_TEST_EXPIRED');requireThat(!s.used,'LOCAL_TEST_ALREADY_USED');return s;}
export async function loadLocalTest(raw,reference){
 requireThat(reference?.approved===true,'LOCAL_TEST_NOT_APPROVED');
 requireThat(raw instanceof Uint8Array&&raw.length<=16384&&await sha256(raw)===reference.sha256,'LOCAL_TEST_PROFILE_SHA256');
 let p;try{p=JSON.parse(new TextDecoder().decode(raw));}catch{requireThat(false,'LOCAL_TEST_PROFILE_JSON');}
 requireThat(p.schema===1&&p.id===reference.id&&/^[a-z0-9-]{8,80}$/.test(p.id)&&p.enabled===true&&p.poApproved===true,'LOCAL_TEST_NOT_APPROVED');
 requireThat(p.purpose==='local-hardware-test'&&['update','reinstall'].includes(p.operation)&&p.critical===true&&p.maximumWrites===1&&p.eraseAll===false&&p.appOffset===APP_OFFSET,'LOCAL_TEST_SCOPE');
 requireThat(executionOrigin(p.origin)&&p.origin===origin(),'LOCAL_TEST_ORIGIN');
 requireThat(Number.isSafeInteger(p.notBefore)&&Number.isSafeInteger(p.expiresAt)&&p.expiresAt>p.notBefore&&p.expiresAt-p.notBefore<=3600000,'LOCAL_TEST_WINDOW');
 requireThat(/^[a-f0-9]{12}$/.test(p.device)&&/^v\d+\.\d+\.\d+-dev$/.test(p.version)&&/^v\d+\.\d+\.\d+-dev$/.test(p.sourceVersion),'LOCAL_TEST_BINDING');
 requireThat(['manifestSha256','imageSha256','sourceSha256'].every(k=>/^[a-f0-9]{64}$/.test(p[k])),'LOCAL_TEST_BINDING');
 requireThat(['physical-boot','authenticated-browser'].includes(p.entry),'BROWSER_AUTH_NOT_IMPLEMENTED');
 requireThat(p.allowPhysicalBootFallback===undefined||typeof p.allowPhysicalBootFallback==='boolean','LOCAL_TEST_SCOPE');
 if(installerSite())requireThat(p.version===PUBLIC_RELEASE.version&&p.manifestSha256===PUBLIC_RELEASE.updatePin&&p.imageSha256===PUBLIC_RELEASE.imageSha256&&PUBLIC_RELEASE.sources.some(s=>s.version===p.sourceVersion&&s.sha256===p.sourceSha256),'PUBLIC_RELEASE_BINDING');
 const grant=Object.freeze({id:p.id,operation:p.operation,version:p.version,device:p.device,expiresAt:p.expiresAt,entry:p.entry,allowPhysicalBootFallback:p.allowPhysicalBootFallback===true});
 grants.set(grant,{profile:structuredClone(p),pin:reference.sha256,used:false});current(grant);return grant;
}
export function validateLocalTest(grant,c){const {profile:p}=current(grant);
 requireThat(c.critical===true&&p.manifestSha256===c.manifestSha256&&p.imageSha256===c.imageSha256&&p.version===c.version&&p.device===mac(c.device)&&p.sourceVersion===c.sourceVersion&&p.sourceSha256===c.sourceSha256,'LOCAL_TEST_BINDING');
 if(p.operation==='reinstall')requireThat(c.version===c.sourceVersion&&c.imageSha256===c.sourceSha256,'REINSTALL_EXACT_IMAGE_REQUIRED');
 else requireThat(c.version!==c.sourceVersion,'ALREADY_INSTALLED');
 return p.operation;
}
export async function withLocalWriteLock(grant,fn){const s=current(grant);requireThat(globalThis.navigator?.locks?.request,'LOCAL_TEST_LOCK_UNAVAILABLE');return navigator.locks.request('pussykit-device-write-'+s.profile.device,{mode:'exclusive',ifAvailable:true},async lock=>{requireThat(lock,'LOCAL_TEST_BUSY');current(grant);s.locked=true;try{return await fn();}finally{s.locked=false;}});}
export function reserveWrite(grant,c){validateLocalTest(grant,c);const s=current(grant);requireThat(s.locked,'LOCAL_TEST_LOCK_REQUIRED');const key='pussykit-local-write-'+s.pin;
 try{requireThat(globalThis.localStorage,'LOCAL_TEST_LEDGER_UNAVAILABLE');requireThat(localStorage.getItem(key)===null,'LOCAL_TEST_ALREADY_USED');localStorage.setItem(key,'attempt-reserved');requireThat(localStorage.getItem(key)==='attempt-reserved','LOCAL_TEST_LEDGER_UNAVAILABLE');}catch(e){if(e.code)throw e;requireThat(false,'LOCAL_TEST_LEDGER_UNAVAILABLE');}
 s.used=true;const permit=Object.freeze({id:grant.id});permits.set(permit,{...c,origin:origin(),phase:'issued'});return permit;
}
function ticket(permit,phase){const p=permits.get(permit);requireThat(p&&p.phase===phase&&p.origin===origin()&&executionOrigin(origin()),'PHYSICAL_FLASH_NOT_AUTHORIZED');return p;}
export async function beginWrite(permit,offset,bytes){const p=ticket(permit,'issued');requireThat(offset===APP_OFFSET&&await sha256(bytes)===p.imageSha256,'WRITE_BINDING');p.phase='writing';}
export function writeFinished(permit){ticket(permit,'writing').phase='written';}
export async function allowDigest(permit,offset,bytes){const p=ticket(permit,'written');requireThat(offset===APP_OFFSET&&await sha256(bytes)===p.imageSha256,'WRITE_BINDING');}
export function digestFinished(permit,valid){ticket(permit,'written').phase=valid?'digest-verified':'failed';}
export function readbackFinished(permit,digest){const p=ticket(permit,'digest-verified');requireThat(digest===p.imageSha256,'READBACK_SHA256');p.phase='readback-verified';}
export function requireRestartPermit(permit){ticket(permit,'readback-verified');}
export function allowRestart(permit,device){const p=ticket(permit,'readback-verified');requireThat(mac(device)===p.device,'DEVICE_CHANGED');p.phase='restart-requested';}
export function restartFinished(permit){ticket(permit,'restart-requested').phase='restarted';}
export function allowRuntime(permit){ticket(permit,'restarted');}
export function runtimeFinished(permit,runtime){const p=ticket(permit,'restarted');requireThat(runtime.version===p.version&&runtime.capsFirmware===p.version&&mac(runtime.device)===p.device,'RUNTIME_UNVERIFIED');p.phase='complete';}

// First Installation/Recovery use the same local-only ledger and opaque, ordered permits.
const installationGrants=new WeakMap(),installationPermits=new WeakMap();
function installWindow(p){const a=p.localAuthorization;requireThat(p.fixture!==true&&p.localOnly===true&&p.enabled===true&&Object.values(p.approvals||{}).length===4&&['images','hardware','rights','po'].every(k=>p.approvals[k]===true),'PROFILE_BLOCKED');requireThat(a&&/^[a-z0-9-]{8,80}$/.test(a.id)&&a.maximumAttempts===1&&a.device?.match(/^[a-f0-9]{12}$/)&&executionOrigin(a.origin)&&a.origin===origin(),'INSTALL_APPROVAL_REQUIRED');requireThat(Number.isSafeInteger(a.notBefore)&&Number.isSafeInteger(a.expiresAt)&&a.expiresAt>a.notBefore&&a.expiresAt-a.notBefore<=3600000&&Date.now()>=a.notBefore&&Date.now()<a.expiresAt,'INSTALL_APPROVAL_EXPIRED');return a;}
export function registerInstallAuthorization(profile,pin,device){if(installerSite())requireThat(profile.publicAuthorization===true,'PUBLIC_RELEASE_BINDING');let bound=profile,original=null,ledgerPin=pin;
 if(profile.publicAuthorization===true){requireThat(installerSite(),'LOCAL_TEST_ORIGIN');requireThat(PUBLIC_RELEASE.installPins[profile.mode]===pin&&profile.mode!=='recovery-backup'&&profile.version===PUBLIC_RELEASE.version&&profile.target.image.sha256===PUBLIC_RELEASE.imageSha256,'PUBLIC_RELEASE_BINDING');requireThat(/^[a-f0-9]{12}$/.test(mac(device)),'INSTALL_DEVICE_MISMATCH');original=structuredClone(profile);const id='pussykit-public-'+crypto.randomUUID();bound={...structuredClone(profile),localOnly:true,localAuthorization:{id,device:mac(device),origin:origin(),maximumAttempts:1,...sessionWindow()}};ledgerPin=pin+'-'+id;}
 const a=installWindow(bound),grant=Object.freeze({id:a.id});installationGrants.set(grant,{profile:structuredClone(bound),original,pin:ledgerPin,used:false,locked:false});return grant;
}
export function verifyInstallDevice(grant,device){const g=installGrant(grant);requireThat(g.profile.localAuthorization.device===mac(device),'INSTALL_DEVICE_MISMATCH');}

function installGrant(grant){const g=installationGrants.get(grant);requireThat(g&&!g.used,'INSTALL_APPROVAL_REQUIRED');installWindow(g.profile);return g;}
export async function withInstallWriteLock(grant,fn){const g=installGrant(grant);requireThat(globalThis.navigator?.locks?.request,'LOCAL_TEST_LOCK_UNAVAILABLE');return navigator.locks.request('pussykit-device-write-'+g.profile.localAuthorization.device,{mode:'exclusive',ifAvailable:true},async lock=>{requireThat(lock,'LOCAL_TEST_BUSY');installGrant(grant);g.locked=true;try{return await fn();}finally{g.locked=false;}});}
export async function reserveInstall(grant,profile,device){const g=installGrant(grant);requireThat(g.locked,'LOCAL_TEST_LOCK_REQUIRED');requireThat(JSON.stringify(profile)===JSON.stringify(g.original||g.profile)&&mac(device)===g.profile.localAuthorization.device,'INSTALL_PROFILE_BINDING');const key='pussykit-install-attempt-'+g.pin;requireThat(globalThis.localStorage,'LOCAL_TEST_LEDGER_UNAVAILABLE');requireThat(localStorage.getItem(key)===null,'LOCAL_TEST_ALREADY_USED');localStorage.setItem(key,'attempt-reserved');requireThat(localStorage.getItem(key)==='attempt-reserved','LOCAL_TEST_LEDGER_UNAVAILABLE');g.used=true;const permit=Object.freeze({id:grant.id});installationPermits.set(permit,{origin:origin(),device:mac(device),version:profile.version,mode:profile.mode,parts:profile.parts.slice().sort((a,b)=>a.offset-b.offset).map(x=>({...x})),index:0,phase:profile.mode==='recovery-app'?'ready':'erase-ready'});return permit;}
function iticket(permit,phase){const p=installationPermits.get(permit);requireThat(p&&p.phase===phase&&p.origin===origin()&&executionOrigin(origin()),'PHYSICAL_FLASH_NOT_AUTHORIZED');return p;}
export function isInstallPermit(permit){return installationPermits.has(permit);}
export function beginInstallErase(permit,profile){const p=iticket(permit,'erase-ready');requireThat(profile.mode===p.mode&&profile.erasePolicy==='explicit-full-chip','ERASE_PROFILE_REQUIRED');p.phase='erasing';}
export function installEraseVerified(permit){iticket(permit,'erasing').phase='ready';}
async function installPart(permit,phase,offset,bytes){const p=iticket(permit,phase),d=p.parts[p.index];requireThat(d&&d.offset===offset&&d.bytes===bytes.length&&await sha256(bytes)===d.sha256,'INSTALL_WRITE_BINDING');return p;}
export async function beginInstallWrite(permit,profile,part,bytes){const p=await installPart(permit,'ready',part.offset,bytes),d=p.parts[p.index];requireThat(profile.mode===p.mode&&part.role===d.role&&part.sha256===d.sha256,'INSTALL_WRITE_BINDING');p.phase='writing';}
export function installWriteFinished(permit){iticket(permit,'writing').phase='written';}
export async function allowInstallDigest(permit,offset,bytes){await installPart(permit,'written',offset,bytes);}
export function installDigestFinished(permit,okay){iticket(permit,'written').phase=okay?'digest-verified':'failed';}
export function installReadbackFinished(permit,digest){const p=iticket(permit,'digest-verified');requireThat(p.parts[p.index].sha256===digest,'COMPONENT_READBACK_SHA256');p.index++;p.phase=p.index===p.parts.length?'readback-verified':'ready';}
export function requireInstallRestart(permit){iticket(permit,'readback-verified');}
export function allowInstallRestart(permit,device){const p=iticket(permit,'readback-verified');requireThat(mac(device)===p.device,'DEVICE_CHANGED');p.phase='restart-requested';}
export function installRestartFinished(permit){iticket(permit,'restart-requested').phase='restarted';}
export function allowInstallRuntime(permit){iticket(permit,'restarted');}
export function installRuntimeFinished(permit,runtime){const p=iticket(permit,'restarted');requireThat(runtime.version===p.version&&runtime.capsFirmware===p.version&&mac(runtime.device)===p.device,'RUNTIME_UNVERIFIED');p.phase='complete';}

export function validateInstallEntry(io,profile,device){const e=browserEntries.get(io);if(e)requireThat(e.device===mac(device)&&e.imageSha256===profile.target.image.sha256&&e.manifestSha256===PUBLIC_RELEASE.updatePin&&PUBLIC_RELEASE.sources.some(s=>s.version===e.version),'BROWSER_ENTRY_BINDING');requireThat(io&&!io.closed,'PORT_CLOSED');}
