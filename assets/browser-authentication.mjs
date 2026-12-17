import {installerSite} from './v2-site-policy.mjs?v=w11-i2-20261217';
import {PUBLIC_RELEASE} from './public-release-policy.mjs?v=w11-i2-20261217';
/* Temporary device-displayed key only. No pairing, DPAPI, key storage or firmware write. */
import {requireThat,sha256,mac,UpdateError} from './updater-core.mjs?v=w11-i2-20261217';
import {decodeReply,BootloaderFlow} from './bootloader-entry.mjs?v=w11-i2-20261217';
import {loopback,recordBrowserEntry} from './update-authorization.mjs?v=w11-i2-20261217';
const enc=new TextEncoder(),hex=b=>[...b].map(x=>x.toString(16).padStart(2,'0')).join('');
const field=s=>`${s.length}:${s}`;
export const transcript=(caps,client,server,manifest,image)=>'PKB1'+[caps.device,caps.boot_id,client,server,'download-once',manifest,image].map(field).join('');
export const message=(context,op,seq=0,value='')=>context+[op,String(seq),value].map(field).join('');
export async function temporaryKey(code){requireThat(/^[a-f0-9]{32}$/i.test(code),'BROWSER_CODE_REQUIRED');const bytes=Uint8Array.from(code.match(/../g),x=>parseInt(x,16));try{return await crypto.subtle.importKey('raw',bytes,{name:'HMAC',hash:'SHA-256'},false,['sign','verify']);}finally{bytes.fill(0);}}
export async function sign(key,text){return hex(new Uint8Array(await crypto.subtle.sign('HMAC',key,enc.encode(text))));}
export async function verify(key,text,tag){if(!/^[a-f0-9]{64}$/.test(tag))return false;return crypto.subtle.verify('HMAC',key,Uint8Array.from(tag.match(/../g),x=>parseInt(x,16)),enc.encode(text));}
const approvals=new WeakMap();
const issuedPublicEntries=new WeakSet();
export async function loadEntryApproval(raw,ref,caps,pkg){
 requireThat(ref?.approved===true&&raw.length<=4096&&await sha256(raw)===ref.sha256,'BROWSER_ENTRY_NOT_APPROVED');const p=JSON.parse(new TextDecoder().decode(raw));
 requireThat(p.schema===1&&p.id===ref.id&&p.enabled===true&&p.purpose==='browser-entry-test'&&p.maximumCommits===1&&p.firmwareWrite===false,'BROWSER_ENTRY_SCOPE');
 requireThat(loopback(location.origin)&&p.origin===location.origin,'BROWSER_ENTRY_ORIGIN');
 requireThat(Number.isSafeInteger(p.notBefore)&&Number.isSafeInteger(p.expiresAt)&&p.expiresAt>p.notBefore&&p.expiresAt-p.notBefore<=3600000&&Date.now()>=p.notBefore&&Date.now()<p.expiresAt,'BROWSER_ENTRY_EXPIRED');
 requireThat(p.device===mac(caps.device)&&p.version===caps.firmware&&p.version===pkg.manifest.version&&p.manifestSha256===pkg.pin&&p.imageSha256===pkg.manifest.image.sha256,'BROWSER_ENTRY_BINDING');
 const grant=Object.freeze({id:p.id});approvals.set(grant,{p,used:false});return grant;
}
function consume(grant,caps,pkg){const s=approvals.get(grant);requireThat(s&&!s.used,'BROWSER_ENTRY_NOT_APPROVED');requireThat(Date.now()>=s.p.notBefore&&Date.now()<s.p.expiresAt&&s.p.origin===location.origin,'BROWSER_ENTRY_EXPIRED');if(s.public){requireThat(installerSite()&&caps.boot_id===s.p.bootId,'BROWSER_ENTRY_BINDING');requireThat(pkg.pin===PUBLIC_RELEASE.updatePin&&pkg.manifest.image.sha256===PUBLIC_RELEASE.imageSha256,'PUBLIC_RELEASE_BINDING');}requireThat(s.p.device===mac(caps.device)&&s.p.version===caps.firmware&&s.p.manifestSha256===pkg.pin&&s.p.imageSha256===pkg.manifest.image.sha256,'BROWSER_ENTRY_BINDING');s.used=true;}
export function authorizePublicBrowserEntry(auth,pkg,{confirmed=false}={}){requireThat(installerSite(),'BROWSER_ENTRY_ORIGIN');requireThat(auth&&!issuedPublicEntries.has(auth),'BROWSER_ENTRY_ALREADY_ISSUED');requireThat(confirmed===true&&auth?.verified===true&&!auth.closed,'REBOOT_CONFIRMATION_REQUIRED');const c=auth.caps;requireThat(c?.protocol===2&&c.control_enabled===true&&c.usb_download_entry===1&&c.browser_sas_auth===1&&/^[a-f0-9]{12}$/.test(mac(c.device))&&/^[a-f0-9]{32}$/.test(c.boot_id),'SIX_DIGIT_FIRMWARE_REQUIRED');requireThat(pkg.pin===PUBLIC_RELEASE.updatePin&&pkg.manifest.version===PUBLIC_RELEASE.version&&pkg.manifest.image.sha256===PUBLIC_RELEASE.imageSha256&&PUBLIC_RELEASE.sources.some(s=>s.version===c.firmware)&&auth.binding?.pin===pkg.pin&&auth.binding.image===pkg.manifest.image.sha256,'PUBLIC_RELEASE_BINDING');const now=Date.now(),p={id:'pussykit-entry-'+crypto.randomUUID(),origin:location.origin,device:mac(c.device),bootId:c.boot_id,version:c.firmware,manifestSha256:pkg.pin,imageSha256:pkg.manifest.image.sha256,notBefore:now,expiresAt:now+60000};const grant=Object.freeze({id:p.id});issuedPublicEntries.add(auth);approvals.set(grant,{p,used:false,public:true});return grant;}
export class BrowserAuthorization {
 constructor(runtime){this.runtime=runtime;this.key=null;this.seq=0;this.context='';this.caps=null;this.binding=null;this.closed=false;}
 async authenticate(code,pkg){
  try{const caps=await this.runtime.identify();requireThat(caps.browser_ephemeral_auth===1&&caps.control_enabled===true,'BROWSER_CAPABILITY_REQUIRED');requireThat(/^[a-f0-9]{64}$/.test(pkg.pin)&&/^[a-f0-9]{64}$/.test(pkg.manifest.image.sha256),'BROWSER_PACKAGE_REQUIRED');
   this.key=await temporaryKey(code);code='';const nonce=hex(crypto.getRandomValues(new Uint8Array(16)));const start=decodeReply(await this.runtime.request(`BROWSER_BEGIN ${nonce} ${pkg.pin} ${pkg.manifest.image.sha256}`));
   requireThat(start.device===caps.device&&start.boot_id===caps.boot_id&&/^[a-f0-9]{32}$/.test(start.server_nonce),'BROWSER_DEVICE_BINDING');this.context=transcript(caps,nonce,start.server_nonce,pkg.pin,pkg.manifest.image.sha256);
   requireThat(await verify(this.key,message(this.context,'server'),start.proof),'BROWSER_SERVER_PROOF');
   const reply=await this.runtime.request('BROWSER_PROVE '+await sign(this.key,message(this.context,'client')));const state=await this.unpack(reply,0);requireThat(state.state==='PHYSICAL_CONFIRM_REQUIRED','BROWSER_CONSENT_REQUIRED');this.caps=caps;this.binding={pin:pkg.pin,image:pkg.manifest.image.sha256};return state;
  }catch(e){await this.close();throw e;}
 }
 async unpack(reply,seq){const outer=decodeReply(reply);requireThat(typeof outer.payload==='string'&&outer.payload.length<=2048,'BROWSER_REPLY_LIMIT');const body=atob(outer.payload);requireThat(await verify(this.key,message(this.context,'reply',seq,body),outer.tag),'BROWSER_REPLY_PROOF');let value;try{value=JSON.parse(body);}catch{throw new UpdateError('BROWSER_REPLY_JSON');}requireThat(!value.error,value.error||'BROWSER_REFUSED');return value;}
 async request(op,value=''){requireThat(!this.closed&&this.key&&this.caps&&['BROWSER_STATUS','BROWSER_PREPARE','BROWSER_COMMIT','BROWSER_CANCEL'].includes(op),'BROWSER_SESSION_REQUIRED');const seq=++this.seq;const tag=await sign(this.key,message(this.context,op,seq,value));return this.unpack(await this.runtime.request(`${op} ${seq}${value?' '+value:''} ${tag}`),seq);}
 async close(){this.closed=true;this.key=null;this.context='';this.caps=null;this.binding=null;await this.runtime.close();}
}
export class BrowserBootloaderFlow extends BootloaderFlow {
 constructor(authorization,options){super(authorization.runtime,options);this.authorization=authorization;}
 async enter({confirmed=false,approval,pkg}={}){
  requireThat(confirmed&&!this.busy&&!this.committed,'REBOOT_CONFIRMATION_REQUIRED');this.busy=true;
  try{const auth=this.authorization;const caps=await this.runtime.identify();requireThat(caps.device===auth.caps?.device&&caps.boot_id===auth.caps?.boot_id,'RUNTIME_CHANGED');
   requireThat(auth.binding?.pin===pkg.pin&&auth.binding?.image===pkg.manifest.image.sha256,'BROWSER_SESSION_BINDING');const state=await auth.request('BROWSER_STATUS');requireThat(state.state==='AUTHORIZED','PHYSICAL_CONFIRM_REQUIRED');consume(approval,caps,pkg);
   const prepared=await auth.request('BROWSER_PREPARE');requireThat(/^[a-f0-9]{32}$/.test(prepared.nonce)&&prepared.ttl_ms===15000,'DOWNLOAD_INTENT_BINDING');requireThat(!this.cancelled,'STOPPED');this.identity=mac(caps.device);this.committed=true;this.event('commit','One temporary authenticated COMMIT; no firmware write.');
   const committed=await auth.request('BROWSER_COMMIT',prepared.nonce);requireThat(committed.scheduled===true,'DOWNLOAD_NOT_SCHEDULED');this.entryBinding={device:this.identity,bootId:caps.boot_id,version:caps.firmware,manifestSha256:pkg.pin,imageSha256:pkg.manifest.image.sha256};await auth.close();this.handoff=true;this.deadline=Date.now()+30000;this.event('handoff','Scheduled ACK verified. Select ROM and verify the same chip.');return this.identity;
  }catch(e){await this.authorization.close();this.event('blocked',e.code||'BROWSER_ENTRY_FAILED');throw e;}finally{this.busy=false;}
 }
 async selectROM(options={}){const io=await super.selectROM(options);try{recordBrowserEntry(io,this.entryBinding);this.entryBinding=null;this.handoff=false;return io;}catch(e){await io.close();throw e;}}
}
// Observation only: never prepares, commits, refreshes authorization or retries a failed request.
export async function waitPhysicalConfirmation(auth,{maxPolls=60,now=()=>Date.now(),sleep=ms=>new Promise(r=>setTimeout(r,ms)),active=()=>true}={}){
 requireThat(Number.isInteger(maxPolls)&&maxPolls>0&&maxPolls<=60,'OBSERVATION_LIMIT');const deadline=now()+60000;
 for(let i=0;i<maxPolls&&now()<deadline;i++){
  requireThat(active(),'STOPPED');const state=await auth.request('BROWSER_STATUS');requireThat(active(),'STOPPED');
  if(state.state==='AUTHORIZED')return state;
  requireThat(state.state==='PHYSICAL_CONFIRM_REQUIRED','BROWSER_CONSENT_STATE');
  if(i+1<maxPolls&&now()<deadline)await sleep(1000);
 }
 throw new UpdateError('PHYSICAL_CONFIRMATION_EXPIRED');
}
// The connection button supplies explicit restart intent. Fresh device consent remains mandatory.
export async function runConfirmedRestart(auth,{intent=false,approval,pkg,onEvent,active=()=>true,onFlow=()=>{},observation={}}={}){
 requireThat(intent===true,'REBOOT_CONFIRMATION_REQUIRED');
 await waitPhysicalConfirmation(auth,{...observation,active});requireThat(active(),'STOPPED');
 const flow=new BrowserBootloaderFlow(auth,{onEvent});onFlow(flow);
 await flow.enter({confirmed:intent,approval,pkg});return flow;
}
