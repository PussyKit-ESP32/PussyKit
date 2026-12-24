"""Aggregate actual GitHub metrics only; no visitor/installation/geographic tracking."""
import datetime,json,re,urllib.request
API='https://api.github.com/repos/PussyKit-ESP32/PussyKit'
def get(url):
 with urllib.request.urlopen(urllib.request.Request(url,headers={'User-Agent':'PussyKit-public-statistics','Accept':'application/vnd.github+json'}),timeout=30) as f:return json.load(f)
def collect():
 repo=get(API);releases=[]
 for page in range(1,11):
  rows=get(API+f'/releases?per_page=100&page={page}');releases.extend(rows)
  if len(rows)<100:break
 else:raise RuntimeError('Incomplete release pagination')
 seen=set();firmware=sd=0
 for release in releases:
  if release['draft']:continue
  for a in release['assets']:
   if a['id'] in seen:continue
   seen.add(a['id']);count=a['download_count'];assert isinstance(count,int) and count>=0
   if re.fullmatch(r'pussykit-v\d+\.\d+\.\d+-dev-app\.bin',a['name'],re.I):firmware+=count
   if re.fullmatch(r'PussyIR-SD-DataPack-v\d+\.\d+(?:\.\d+)?\.zip',a['name'],re.I):sd+=count
 return {'schema':1,'measuredAt':datetime.datetime.now(datetime.timezone.utc).isoformat(),'firmwareDownloads':firmware,'sdDataPackDownloads':sd,'stars':repo['stargazers_count'],'successfulBrowserInstallations':None,'geo':{'status':'not_configured','provider':'Cloudflare','metric':'website_visits','from':None,'countries':[]}}
if __name__=='__main__':print(json.dumps(collect(),indent=2))
