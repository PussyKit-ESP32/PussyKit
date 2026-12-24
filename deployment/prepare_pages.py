"""Package the approved website and unchanged, hash-verified release images."""
from community_stats import collect, targets
from pathlib import Path
import hashlib,json,shutil,urllib.request
root=Path(__file__).resolve().parents[1]; out=root/'_site';out.mkdir(exist_ok=False)
for name in ['assets','data','docs','licenses']:
 shutil.copytree(root/name,out/name)
for p in root.glob('*.html'):shutil.copy2(p,out/p.name)
(out/'.nojekyll').touch()
try:
 (out/'data/stats-targets.json').write_text(json.dumps(targets(),indent=2)+'\n')
 (out/'data/community-stats.json').write_text(json.dumps(collect(),indent=2)+'\n')
except Exception as e:
 print('Live GitHub statistics unavailable; retaining measured published snapshot.')
images=out/'images';images.mkdir()
manifest=json.loads((root/'data/web-updater-v0.4.75-dev.json').read_text())
profile=json.loads((root/'data/install-profiles/factory-first.json').read_text())
names={'app':'pussykit-v0.4.75-dev-app.bin','bootloader':'bootloader.bin','partitions':'partitions.bin','otadata':'otadata-app1.bin'}
for part in profile['parts']:
 data=urllib.request.urlopen('https://github.com/PussyKit-ESP32/PussyKit/releases/download/v0.5.2-beta/'+names[part['role']],timeout=120).read()
 if len(data)!=part['bytes'] or hashlib.sha256(data).hexdigest()!=part['sha256']:raise SystemExit('Release image integrity mismatch: '+part['role'])
 (images/(part['role']+'.bin')).write_bytes(data)
print('Approved static website packaged; all four unchanged release image hashes verified.')
