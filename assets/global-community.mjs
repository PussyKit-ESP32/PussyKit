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
   geo:{status:'separate_service',provider:'Cloudflare',metric:'opt_in_website_events',from:null,countries:[]}};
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
 if(geo?.status!=='enabled'||geo.metric!=='opt_in_website_events'||!geo.from||!Array.isArray(geo.countries))return null;
 const map=new Map();for(const row of geo.countries){if(!/^[A-Z]{2}$/.test(row.code)||map.has(row.code)||!['firmwareRequests','sdRequests','installations'].every(k=>Number.isSafeInteger(row[k])&&row[k]>=0))return null;map.set(row.code,row);}return map;
}
const sum=row=>row?row.firmwareRequests+row.sdRequests+row.installations:0;
const STATS='https://pussykit-stats.community-stats.workers.dev/stats';
export async function mountCommunity(container){
 container.innerHTML=`<div class="section-head"><div><div class="eyebrow">A global community</div><h2>PussyKit Around the World</h2><p class="lead">Stay curious. Wherever you are.</p></div><p>Real project counts. GitHub downloads, optional website download requests and verified browser completions are different measurements.</p></div><div class="community-metrics" aria-live="polite">${[['firmwareDownloads','Firmware downloads'],['sdDataPackDownloads','SD Data Pack downloads'],['successfulBrowserInstallations','Successful browser installations'],['countries','Countries reached · measured events'],['stars','GitHub stars'],['firmwareRequests','Website firmware requests'],['sdRequests','Website SD Pack requests']].map(([key,title])=>`<div class="panel"><strong data-global="${key}" data-unavailable="true">Not measured</strong><span>${title}</span></div>`).join('')}</div><div class="panel world-panel"><div class="world-controls"><label for="world-country">Explore the map</label><select id="world-country"><option value="">Choose a country</option></select></div><div id="world-map" aria-label="Country map of optional website download requests and installations"></div><p id="world-country-detail" role="status">Choose a country to inspect measured download requests and browser installations.</p><p class="tiny-note" id="geo-asof">Retrieving optional country measurements. No historical country data is reconstructed.</p></div><p class="tiny-note" id="global-asof">Retrieving GitHub release statistics…</p><details class="panel"><summary>What these numbers mean & privacy</summary><p>Firmware downloads sum app-only BIN asset download counts across public releases. SD counts sum PussyIR Data Pack ZIP downloads. Source archives, checksums and boot components are excluded. Counts are requests, not unique people or successful installs; they include installer/build/verification downloads. GitHub does not expose download countries.</p><p>No installation success or country count is inferred from downloads. Country events are collected only with optional consent for this page. No pageviews, firmware tracking, cookies, visitor/device identifiers or PussyKit IP-address storage. These are website download requests, not geographical GitHub download totals. Successful browser completions are client-reported after write/readback and matching runtime verification, not independent hardware attestation. Test events are excluded. Cloudflare processes network requests under its own privacy terms. Read <a href="docs.html?doc=community-statistics">measurement and privacy details</a>. Map data: <a href="https://www.naturalearthdata.com/about/terms-of-use/">Natural Earth, public domain</a>.</p></details>`;
 let current=null,geo=null;
 function paint(data,source){current=data;geo=geography(data);
  for(const key of ['firmwareDownloads','sdDataPackDownloads','successfulBrowserInstallations','stars','firmwareRequests','sdRequests']){const el=container.querySelector(`[data-global="${key}"]`);el.textContent=n(data[key]);el.dataset.unavailable=String(!Number.isSafeInteger(data[key]));}
  container.querySelector('[data-global="countries"]').textContent=geo?n([...geo.entries()].filter(([code,row])=>code!=='ZZ'&&sum(row)>0).length):'Not measured';container.querySelector('[data-global="countries"]').dataset.unavailable=String(!geo);
  for(const path of container.querySelectorAll('path[data-country]')){const count=sum(geo?.get(path.dataset.country));path.classList.toggle('has-activity',count>0);}
  container.querySelector('#global-asof').textContent=`${source} · ${data.measuredAt?new Date(data.measuredAt).toUTCString():'measurement time unavailable'}. Refreshed automatically; numbers may lag GitHub.`;
 }
 try{paint(await json('data/community-stats.json'),'Last published GitHub snapshot');}catch{/* Honest unavailable state remains visible. */}
 const select=container.querySelector('#world-country'),detail=container.querySelector('#world-country-detail');
 try{
  const atlas=await json('assets/world-countries.geojson'),ns='http://www.w3.org/2000/svg',svg=document.createElementNS(ns,'svg');svg.setAttribute('viewBox','0 0 720 360');svg.setAttribute('role','group');svg.setAttribute('aria-label','Interactive world country map');
  const choose=(code,name)=>{select.value=code;detail.textContent=`${name}: ${geo?`${n(geo.get(code)?.firmwareRequests||0)} firmware requests · ${n(geo.get(code)?.sdRequests||0)} SD Pack requests · ${n(geo.get(code)?.installations||0)} browser installations`:'country events unavailable; no estimate is shown'}.`;};
  for(const f of atlas.features){const {name,code}=f.properties;if(!/^[A-Z]{2}$/.test(code)||code==='AQ')continue;
   const polygons=f.geometry.type==='Polygon'?[f.geometry.coordinates]:f.geometry.type==='MultiPolygon'?f.geometry.coordinates:[];
   const d=polygons.flatMap(p=>p.map(r=>r.map(([x,y],i)=>`${i?'L':'M'}${((x+180)*2).toFixed(2)},${((90-y)*2).toFixed(2)}`).join(' ')+'Z')).join(' ');
   const path=document.createElementNS(ns,'path');path.setAttribute('d',d);path.setAttribute('fill-rule','evenodd');path.setAttribute('tabindex','0');path.setAttribute('role','button');path.setAttribute('aria-label',`${name}: inspect measured country events`);path.dataset.country=code;
   const title=document.createElementNS(ns,'title');title.textContent=name;path.append(title);
   path.addEventListener('click',()=>choose(code,name));path.addEventListener('keydown',e=>{if(e.key==='Enter'||e.key===' '){e.preventDefault();choose(code,name);}});path.addEventListener('mouseenter',()=>choose(code,name));svg.append(path);
   const option=document.createElement('option');option.value=code;option.textContent=name;select.append(option);
  }
  select.addEventListener('change',()=>{const name=select.selectedOptions[0]?.textContent;if(select.value)choose(select.value,name);});container.querySelector('#world-map').append(svg);
 }catch{container.querySelector('#world-map').textContent='Map unavailable. Project download statistics remain independent.';}
 async function refresh(){if(document.hidden)return;
  try{const fresh=await githubStats();if(current){for(const k of ['geo','successfulBrowserInstallations','firmwareRequests','sdRequests'])fresh[k]=current[k];}paint(fresh,'GitHub API');}catch{container.querySelector('#global-asof').textContent=current?`GitHub live refresh unavailable. Showing measured snapshot from ${new Date(current.measuredAt).toUTCString()}.`:'GitHub statistics temporarily unavailable. No estimate is shown.';}
  try{const measured=await json(STATS),totals=measured.totals;const next={...(current||{}),geo:{status:'enabled',metric:measured.metric,from:measured.since,countries:measured.countries},firmwareRequests:totals.firmware_request,sdRequests:totals.sd_request,successfulBrowserInstallations:totals.install_success};if(!geography(next)||!['firmwareRequests','sdRequests','successfulBrowserInstallations'].every(k=>Number.isSafeInteger(next[k])&&next[k]>=0))throw Error('Invalid country measurements');paint(next,'GitHub downloads / Cloudflare optional events');container.querySelector('#geo-asof').textContent=`Optional country-event collection started ${new Date(measured.since).toUTCString()}. No historical geography. Unknown locations (ZZ) do not increase countries reached. These counters do not measure unique people.`;
  }catch{const next={...(current||{}),geo:null,firmwareRequests:null,sdRequests:null,successfulBrowserInstallations:null};paint(next,'GitHub downloads independent of country service');container.querySelector('#geo-asof').textContent='Country measurements temporarily unavailable. Downloads and the installer continue normally. No estimate is shown.';}
 }
 await refresh();setInterval(refresh,15*60*1000);
}
