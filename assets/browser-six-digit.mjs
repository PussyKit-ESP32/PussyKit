/* Six-digit short authentication string, NOT a six-digit cryptographic key. */
import {BrowserAuthorization,sign,verify,message} from './browser-authentication.mjs?v=w11-i2-20261217';
import {decodeReply} from './bootloader-entry.mjs?v=w11-i2-20261217';
import {requireThat,sha256} from './updater-core.mjs?v=w11-i2-20261217';
const enc=new TextEncoder(),hex=b=>[...b].map(x=>x.toString(16).padStart(2,'0')).join('');
const field=s=>`${s.length}:${s}`;
export const baseContext=(caps,pkg)=>'PKB2'+[caps.device,caps.boot_id,'download-once',pkg.pin,pkg.manifest.image.sha256].map(field).join('');
export const commitment=(role,base,pub,nonce)=>sha256(enc.encode(`PKB2-${role}`+base+field(pub)+field(nonce)));
export const exchangeContext=(base,clientCommit,serverCommit,clientPublic,clientNonce,serverPublic,serverNonce)=>base+[clientCommit,serverCommit,clientPublic,clientNonce,serverPublic,serverNonce].map(field).join('');
export function publicBytes(value){requireThat(/^04[a-f0-9]{128}$/.test(value),'BROWSER_PUBLIC_KEY');return Uint8Array.from(value.match(/../g),x=>parseInt(x,16));}
export async function exchangeKey(privateKey,publicHex,context){
 const peer=await crypto.subtle.importKey('raw',publicBytes(publicHex),{name:'ECDH',namedCurve:'P-256'},false,[]);
 const shared=new Uint8Array(await crypto.subtle.deriveBits({name:'ECDH',public:peer},privateKey,256));let derived;
 try{const ikm=await crypto.subtle.importKey('raw',shared,'HKDF',false,['deriveBits']);const salt=new Uint8Array(await crypto.subtle.digest('SHA-256',enc.encode(context)));derived=new Uint8Array(await crypto.subtle.deriveBits({name:'HKDF',hash:'SHA-256',salt,info:enc.encode('PKB2-download-once')},ikm,256));return await crypto.subtle.importKey('raw',derived,{name:'HMAC',hash:'SHA-256'},false,['sign','verify']);}finally{shared.fill(0);derived?.fill(0);}
}
export async function sixDigits(key,context){const tag=await sign(key,'PKB2-code'+context);return String(parseInt(tag.slice(0,8),16)%1000000).padStart(6,'0');}
export class SixDigitAuthorization extends BrowserAuthorization {
 constructor(runtime){super(runtime);this.ready=false;this.verified=false;this.expectedCode='';}
 async begin(pkg){let pair;
  try{const caps=await this.runtime.identify();requireThat(caps.browser_sas_auth===1&&caps.control_enabled===true,'SIX_DIGIT_FIRMWARE_REQUIRED');requireThat(/^[a-f0-9]{64}$/.test(pkg.pin)&&/^[a-f0-9]{64}$/.test(pkg.manifest.image.sha256),'BROWSER_PACKAGE_REQUIRED');
   pair=await crypto.subtle.generateKey({name:'ECDH',namedCurve:'P-256'},false,['deriveBits']);const clientPublic=hex(new Uint8Array(await crypto.subtle.exportKey('raw',pair.publicKey))),clientNonce=hex(crypto.getRandomValues(new Uint8Array(16))),base=baseContext(caps,pkg),clientCommit=await commitment('client',base,clientPublic,clientNonce);
   // Both commitments are fixed before either public key/nonce is revealed.
   const first=decodeReply(await this.runtime.request(`BROWSER2_BEGIN ${clientCommit} ${pkg.pin} ${pkg.manifest.image.sha256}`));requireThat(first.device===caps.device&&first.boot_id===caps.boot_id&&/^[a-f0-9]{64}$/.test(first.server_commit),'BROWSER_DEVICE_BINDING');
   const second=decodeReply(await this.runtime.request(`BROWSER2_REVEAL ${clientPublic} ${clientNonce}`));requireThat(second.device===caps.device&&second.boot_id===caps.boot_id&&/^[a-f0-9]{32}$/.test(second.server_nonce),'BROWSER_DEVICE_BINDING');publicBytes(second.server_public);
   requireThat(await commitment('server',base,second.server_public,second.server_nonce)===first.server_commit,'BROWSER_COMMITMENT_REJECTED');
   this.context=exchangeContext(base,clientCommit,first.server_commit,clientPublic,clientNonce,second.server_public,second.server_nonce);this.key=await exchangeKey(pair.privateKey,second.server_public,this.context);pair=null;
   requireThat(await verify(this.key,message(this.context,'server'),second.proof),'BROWSER_SERVER_PROOF');this.expectedCode=await sixDigits(this.key,this.context);this.caps=caps;this.binding={pin:pkg.pin,image:pkg.manifest.image.sha256};this.ready=true;return {ready:true,digits:6};
  }catch(e){await this.close();throw e;}finally{pair=null;}
 }
 async authenticate(code){try{requireThat(this.ready&&!this.verified&&/^\d{6}$/.test(code),'SIX_DIGITS_REQUIRED');requireThat(code===this.expectedCode,'BROWSER_CODE_MISMATCH');code='';const reply=await this.runtime.request('BROWSER_PROVE '+await sign(this.key,message(this.context,'client')));const state=await this.unpack(reply,0);requireThat(state.state==='PHYSICAL_CONFIRM_REQUIRED','BROWSER_CONSENT_REQUIRED');this.verified=true;this.expectedCode='';return state;}catch(e){await this.close();throw e;}finally{code='';}}
 async close(){this.ready=this.verified=false;this.expectedCode='';await super.close();}
}
