/* Aggregate public project statistics. No visitor IDs, storage or tracking beacon. */
const API='https://api.github.com/repos/PussyKit-ESP32/PussyKit';
export function aggregate(releases,repo){
 if(!Array.isArray(releases)||!Number.isSafeInteger(repo.stargazers_count)||repo.stargazers_count<0)throw Error('Invalid GitHub statistics');
 let firmware=0,sd=0;const ids=new Set();
 for(const release of releases){
  if(release.draft)continue;
  for(const a of release.assets||[]){
   if(!Number.isSafeInteger(a.id))throw Error('Invalid asset ID');if(ids.has(a.id))continue;ids.add(a.id);
   if(!Number.isSafeInteger(a.download_count)||a.download_count<0)throw Error('Invalid download count');
   // App BINs only: exclude bootloader, partition/OTA, source/relink and checksum downloads.
   if(/^pussykit-v\d+\.\d+\.\d+-dev-app\.bin$/i.test(a.name))firmware+=a.download_count;
   if(/^PussyIR-SD-DataPack-v\d+\.\d+(?:\.\d+)?\.zip$/i.test(a.name))sd+=a.download_count;
  }
 }
 return {schema:1,measuredAt:new Date().toISOString(),firmwareDownloads:firmware,sdDataPackDownloads:sd,
   stars:repo.stargazers_count,successfulBrowserInstallations:null,
   geo:{status:'not_configured',provider:'Cloudflare',metric:'website_visits',from:null,countries:[]}};
}
async function json(url){const c=new AbortController(),timer=setTimeout(()=>c.abort(),8000);try{const r=await fetch(url,{signal:c.signal,cache:'no-cache',credentials:'omit',referrerPolicy:'no-referrer'});if(!r.ok)throw Error('Statistics unavailable');return await r.json();}finally{clearTimeout(timer);}}
export async function githubStats(){
 const repo=await json(API);let releases=[];
 for(let page=1;page<=10;page++){const rows=await json(`${API}/releases?per_page=100&page=${page}`);if(!Array.isArray(rows))throw Error('Invalid releases');releases.push(...rows);if(rows.length<100)return aggregate(releases,repo);}
 throw Error('Incomplete release pagination');
}
const n=value=>Number.isSafeInteger(value)&&value>=0?new Intl.NumberFormat('en').format(value):'Not measured';
export function geography(data){
 const geo=data?.geo;
 if(geo?.status!=='enabled'||geo.metric!=='website_visits'||!geo.from||!Array.isArray(geo.countries))return null;
 const map=new Map();for(const row of geo.countries){if(!/^[A-Z]{2}$/.test(row.code)||!Number.isSafeInteger(row.visits)||row.visits<0||map.has(row.code))return null;map.set(row.code,row.visits);}return map;
}
export async function mountCommunity(container){
 container.innerHTML=`<div class="section-head"><div><div class="eyebrow">A global community</div><h2>PussyKit Around the World</h2><p class="lead">Stay curious. Wherever you are.</p></div><p>Real project counts. Downloads, website visits and verified installations are different measurements.</p></div><div class="community-metrics" aria-live="polite">${[['firmwareDownloads','Firmware downloads'],['sdDataPackDownloads','SD Data Pack downloads'],['successfulBrowserInstallations','Successful browser installations'],['countries','Countries reached · website visits'],['stars','GitHub stars']].map(([key,title])=>`<div class="panel"><strong data-global="${key}" data-unavailable="true">Not measured</strong><span>${title}</span></div>`).join('')}</div><div class="panel world-panel"><div class="world-controls"><label for="world-country">Explore the map</label><select id="world-country"><option value="">Choose a country</option></select></div><div id="world-map" aria-label="Country map; geographic activity is not measured yet"></div><p id="world-country-detail" role="status">Choose a country to inspect available website-visit measurements.</p><p class="tiny-note">Country activity means measured website visits, never geographic downloads. Geographical measurement is not enabled yet; no historic country data is available.</p></div><p class="tiny-note" id="global-asof">Retrieving GitHub release statistics…</p><details class="panel"><summary>What these numbers mean & privacy</summary><p>Firmware downloads sum app-only BIN asset download counts across public releases. SD counts sum PussyIR Data Pack ZIP downloads. Source archives, checksums and boot components are excluded. Counts are requests, not unique people or successful installs; they include installer/build/verification downloads. GitHub does not expose download countries.</p><p>No installation success or country count is inferred from downloads. There is no firmware tracking, cookie, visitor identifier or PussyKit IP-address storage. Cloudflare geography is awaiting account setup and is disabled. Read <a href="docs.html?doc=community-statistics">measurement and privacy details</a>. Map data: <a href="https://www.naturalearthdata.com/about/terms-of-use/">Natural Earth, public domain</a>.</p></details>`;
 let current=null,geo=null;
 function paint(data,source){current=data;geo=geography(data);
  for(const key of ['firmwareDownloads','sdDataPackDownloads','successfulBrowserInstallations','stars'])container.querySelector(`[data-global="${key}" data-unavailable="true"]`).textContent=n(data[key]);
  container.querySelector('[data-global="countries"]').textContent=geo?n([...geo.values()].filter(x=>x>0).length):'Not measured';container.querySelector('[data-global="countries"]').dataset.unavailable=String(!geo);
  for(const path of container.querySelectorAll('path[data-country]')){const count=geo?.get(path.dataset.country);path.classList.toggle('has-activity',Number.isSafeInteger(count)&&count>0);}
  container.querySelector('#global-asof').textContent=`${source} · ${data.measuredAt?new Date(data.measuredAt).toUTCString():'measurement time unavailable'}. Refreshed automatically; numbers may lag GitHub.`;
 }
 try{paint(await json('data/community-stats.json'),'Last published GitHub snapshot');}catch{/* Honest unavailable state remains visible. */}
 const select=container.querySelector('#world-country'),detail=container.querySelector('#world-country-detail');
 try{
  const atlas=await json('assets/world-countries.geojson'),ns='http://www.w3.org/2000/svg',svg=document.createElementNS(ns,'svg');svg.setAttribute('viewBox','0 0 720 360');svg.setAttribute('role','group');svg.setAttribute('aria-label','Interactive world country map');
  const choose=(code,name)=>{select.value=code;detail.textContent=`${name}: ${geo?`${n(geo.get(code))} measured website visits`:'website visits not measured; download location is unknown'}.`;};
  for(const f of atlas.features){const {name,code}=f.properties;if(!/^[A-Z]{2}$/.test(code)||code==='AQ')continue;
   const polygons=f.geometry.type==='Polygon'?[f.geometry.coordinates]:f.geometry.type==='MultiPolygon'?f.geometry.coordinates:[];
   const d=polygons.flatMap(p=>p.map(r=>r.map(([x,y],i)=>`${i?'L':'M'}${((x+180)*2).toFixed(2)},${((90-y)*2).toFixed(2)}`).join(' ')+'Z')).join(' ');
   const path=document.createElementNS(ns,'path');path.setAttribute('d',d);path.setAttribute('fill-rule','evenodd');path.setAttribute('tabindex','0');path.setAttribute('role','button');path.setAttribute('aria-label',`${name}: inspect website activity`);path.dataset.country=code;
   const title=document.createElementNS(ns,'title');title.textContent=name;path.append(title);
   path.addEventListener('click',()=>choose(code,name));path.addEventListener('keydown',e=>{if(e.key==='Enter'||e.key===' '){e.preventDefault();choose(code,name);}});path.addEventListener('mouseenter',()=>choose(code,name));svg.append(path);
   const option=document.createElement('option');option.value=code;option.textContent=name;select.append(option);
  }
  select.addEventListener('change',()=>{const name=select.selectedOptions[0]?.textContent;if(select.value)choose(select.value,name);});container.querySelector('#world-map').append(svg);
 }catch{container.querySelector('#world-map').textContent='Map unavailable. Project download statistics remain independent.';}
 async function refresh(){if(document.hidden)return;try{const fresh=await githubStats();if(current?.geo)fresh.geo=current.geo;paint(fresh,'GitHub API');}catch{container.querySelector('#global-asof').textContent=current?`GitHub live refresh unavailable. Showing measured snapshot from ${new Date(current.measuredAt).toUTCString()}.`:'GitHub statistics temporarily unavailable. No estimate is shown.';}}
 await refresh();setInterval(refresh,15*60*1000);
}
