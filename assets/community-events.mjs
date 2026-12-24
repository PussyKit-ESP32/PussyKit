/* Optional, per-page consent. No storage, cookies, visitor/device IDs or pageview events. */
export const STATS_ENDPOINT='https://pussykit-stats.community-stats.workers.dev';
export function downloadEvent(href){
 try{const u=new URL(href);if(u.origin!=='https://github.com'||u.search||u.hash)return null;
 const match=u.pathname.match(/^\/PussyKit-ESP32\/PussyKit\/releases\/download\/[^/]+\/([^/]+)$/);if(!match)return null;
 if(/^pussykit-v\d+\.\d+\.\d+(?:-[a-zA-Z0-9.]+)?-app\.bin$/.test(match[1]))return 'firmware_request';
 if(/^Pussy(?:IR|Kit)-SD-DataPack-v\d+\.\d+(?:\.\d+)?\.zip$/.test(match[1]))return 'sd_request';
 }catch{}return null;
}
export function createCollector({fetcher=globalThis.fetch,endpoint=STATS_ENDPOINT,headers={}}={}){
 let consent=false,installation=false;const pending=new Set();
 async function post(path,body){const timeout=new AbortController(),timer=setTimeout(()=>timeout.abort(),5000);try{const r=await fetcher(endpoint+path,{method:'POST',headers:{'Content-Type':'application/json',...headers},body:JSON.stringify(body),credentials:'omit',referrerPolicy:'no-referrer',keepalive:true,signal:timeout.signal});if(!r.ok)throw Error('Unavailable');return await r.json();}finally{clearTimeout(timer);}}
 async function record(body,key){if(!consent||pending.has(key))return false;pending.add(key);try{const t=await post('/token',body);if(!consent)return false;const result=await post('/events',{token:t.token});return result.accepted===true;}catch{return false;}finally{setTimeout(()=>pending.delete(key),2000);}}
 return {
  setConsent(value){consent=value===true;},
  download(href){const event=downloadEvent(href);return event?record({event,destination:href},href):Promise.resolve(false);},
  installed(detail){if(!consent||installation||detail?.physical!==true||detail?.runtimeVerified!==true||!/^v\d+\.\d+\.\d+(?:-[a-zA-Z0-9.]+)?$/.test(detail.firmware||''))return Promise.resolve(false);installation=true;return record({event:'install_success',proof:'runtime-verified',firmware:detail.firmware},'installation');}
 };
}
export function mountEvents(){
 if(document.querySelector('#community-measurement'))return;
 const collector=createCollector(),panel=document.createElement('aside');panel.id='community-measurement';panel.className='community-consent';
 panel.innerHTML='<label><input id="community-consent" type="checkbox"> Help measure PussyKit’s reach (optional)</label><p>Share only your country and a download-request or verified-installation count. Off by default, for this page only. No cookies, IP-address storage or device identifiers. Downloads and installation work without it. <a href="docs.html?doc=community-statistics">Privacy & measurements</a></p>';
 (document.querySelector('footer')||document.body).append(panel);
 panel.querySelector('input').addEventListener('change',e=>collector.setConsent(e.target.checked));
 document.addEventListener('click',e=>{if(!e.isTrusted||e.defaultPrevented||e.button!==0)return;const a=e.target.closest?.('a[href]');if(a)void collector.download(a.href);});
 globalThis.addEventListener('pussykit-install-verified',e=>{void collector.installed(e.detail);});
}
