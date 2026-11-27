import json,struct,pathlib,math
import argparse
parser=argparse.ArgumentParser(description='Build physics profiles from v0.7.2 exported vehicle manifest and GLB files')
parser.add_argument('source', type=pathlib.Path)
parser.add_argument('output', type=pathlib.Path)
args=parser.parse_args()
source=args.source
root=args.output
root.mkdir(parents=True, exist_ok=True)
manifest=json.loads((source/'vehicle_manifest.json').read_text())
profiles=[]
for m in manifest:
 b=(source/m['file']).read_bytes(); j=json.loads(b[20:20+struct.unpack_from('<I',b,12)[0]])
 def bounds(n):
  mins=[]; maxs=[]
  for i in n['children']:
   for p in j['meshes'][j['nodes'][i]['mesh']]['primitives']:
    a=j['accessors'][p['attributes']['POSITION']]; mins.append(a['min']);maxs.append(a['max'])
  return [[min(a[k] for a in mins) for k in range(3)],[max(a[k] for a in maxs) for k in range(3)]]
 groups=[n for n in j['nodes'] if 'children' in n and n['name'].startswith('Wheel_')]
 wheels=[]
 for n in groups:
  lo,hi=bounds(n); radius=max((hi[1]-lo[1])/2,(hi[2]-lo[2])/2)
  assert radius>0 and all(math.isfinite(x) for x in n['translation']);
  wheels.append({'name':n['name'],'center':n['translation'],'radius':radius})
 body=next(n for n in j['nodes'] if n['name']=='Body'); lo,hi=bounds(body)
 # Main body collision covers body including bumpers; avoid reaching lower than tire bottoms.
 scale=0.8
 groups=[]
 for w in wheels:
  x,y,z=w['center']; side=x>0
  found=next((g for g in groups if (g[0]['center'][0]>0)==side and abs(g[0]['center'][2]-z)<0.12),None)
  if found is None: groups.append([w])
  else: found.append(w)
 axles=[]
 for g in groups:
  center=[sum(w['center'][i] for w in g)/len(g) for i in range(3)]
  axles.append({'center':center,'radius':max(w['radius'] for w in g),'members':g,'steer':any(w['name'].startswith('Wheel_F') for w in g)})
 static='Trailer' in m['name']
 mass= max(850,min(12500,(hi[0]-lo[0])*(hi[2]-lo[2])*scale*scale*110))
 profiles.append({**m,'scale':scale,'body_bounds':[lo,hi],'wheels':wheels,'axles':axles,'mass':round(mass),'drivable':not static,'doors':[n['name'] for n in j['nodes'] if 'children' in n and n['name'].startswith('Door_')]})
assert len(profiles)==38 and sum(len(x['wheels']) for x in profiles)==196
(root/'vehicle_physics.json').write_text(json.dumps(profiles,indent=2))
print('profiles',len(profiles),'physical wheels',sum(len(p['axles']) for p in profiles),'drive',sum(p['drivable'] for p in profiles))
