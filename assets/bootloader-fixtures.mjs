/* Synthetic PKDEV2 counterpart. Never accesses navigator.serial. */
import {claimTag,BootloaderFlow} from './bootloader-entry.mjs?v=w11-i2-20261217';
export const syntheticCaps=()=>({protocol:2,firmware:'v0.0.2-dev',device:'020000000001',boot_id:'1'.repeat(32),challenge:'2'.repeat(32),control_enabled:true,paired:true,usb_download_entry:1});
const reply=x=>'JSON2 '+btoa(JSON.stringify(x));
export class FakeRuntime{
 constructor(){this.simulated=true;this.caps=syntheticCaps();this.key=new Uint8Array(32).fill(7);this.commands=[];this.closed=false;this.lostAck=false;this.wrongIntent=false;}
 async identify(){return structuredClone(this.caps);}
 async request(s){this.commands.push(s);if(s.startsWith('CLAIM ')){const parts=s.split(' ');if(parts[2]!==await claimTag(this.key,this.caps))throw Error('Synthetic HMAC mismatch');return reply({session:'a'.repeat(32),boot_id:this.caps.boot_id});}if(s.startsWith('DOWNLOAD_PREPARE '))return reply({nonce:'b'.repeat(32),ttl_ms:15000,boot_id:this.wrongIntent?'wrong':this.caps.boot_id,device:this.caps.device});if(s.startsWith('DOWNLOAD_COMMIT ')){if(this.lostAck)throw Error('Synthetic lost ACK');return reply({scheduled:true});}if(s.startsWith('RELEASE '))return reply({released:true});throw Error('Unexpected synthetic command');}
 async close(){this.closed=true;}
}
export async function simulateBootloader(onEvent){const io=new FakeRuntime(),flow=new BootloaderFlow(io,{onEvent});await flow.enter({confirmed:true,key:io.key.slice(),expectedCaps:io.caps});const adapter={async connect(){return {chip:'ESP32-S3',chipId:9,flags:0,secureBoot:false,flashEncryption:false,flashBytes:0x1000000,mac:io.caps.device};},async close(){}};await flow.selectROM({factory:()=>adapter});onEvent({phase:'finish',status:'SIMULATED BOOTLOADER PASS — no hardware action',simulated:true});}
