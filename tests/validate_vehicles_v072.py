"""Validate emitted GLB 2.0 trees, buffers, triangle indices, wheel pivots and PNGs.
Usage: python tests/validate_vehicles_v072.py PATH_TO_EXPORTED_LIBRARY
Only Python standard library is needed. Optional Pillow decodes PNG pixels.
"""
import argparse, collections, csv, json, math, re, struct
from pathlib import Path
from io import BytesIO

def load(path):
    b=path.read_bytes(); magic,version,length=struct.unpack_from('<III',b)
    assert (magic,version,length)==(0x46546c67,2,len(b)),path
    n,kind=struct.unpack_from('<II',b,12);assert kind==0x4e4f534a and n%4==0
    j=json.loads(b[20:20+n]);m,kind=struct.unpack_from('<II',b,20+n)
    assert kind==0x004e4942 and 28+n+m==len(b) and m%4==0
    data=b[28+n:]; assert j['buffers'][0]['byteLength']<=len(data)
    return j,data

def accessor(j,b,i):
    a=j['accessors'][i];v=j['bufferViews'][a['bufferView']];ct={5123:'H',5125:'I',5126:'f'}[a['componentType']]; k={'SCALAR':1,'VEC2':2,'VEC3':3}[a['type']]
    size=struct.calcsize('<'+ct*k);start=v.get('byteOffset',0)+a.get('byteOffset',0);end=start+size*a['count'];assert end<=v.get('byteOffset',0)+v['byteLength']<=len(b)
    assert v.get('byteStride',size)==size
    return list(struct.iter_unpack('<'+ct*k,b[start:end]))

def check(path):
    j,b=load(path);nodes=j['nodes'];roots=j['scenes'][j['scene']]['nodes'];assert len(roots)==1 and nodes[roots[0]]['name']=='Vehicle'
    groups=[nodes[i] for i in nodes[roots[0]]['children']];names=[g['name'] for g in groups];assert len(set(names))==len(names) and 'Body' in names
    visited={roots[0]};meshids=set();tris=0;wheel_pivots={};wheels=0;doors=0
    for gidx,g in zip(nodes[roots[0]]['children'],groups):
        assert gidx not in visited;visited.add(gidx);p=g['translation'];assert all(math.isfinite(x) for x in p)
        vertices=[]
        for i in g['children']:
            assert i not in visited;visited.add(i);mi=nodes[i]['mesh'];assert mi not in meshids;meshids.add(mi)
            for prim in j['meshes'][mi]['primitives']:
                attrs=prim['attributes'];pos=accessor(j,b,attrs['POSITION']);assert pos
                assert all(math.isfinite(x) for row in pos for x in row);vertices.extend(pos)
                idx=accessor(j,b,prim['indices']);assert len(idx)%3==0 and all(0<=x[0]<len(pos) for x in idx);tris+=len(idx)//3
                for attr in ('NORMAL','TEXCOORD_0'):
                    if attr in attrs:
                        val=accessor(j,b,attrs[attr]);assert len(val)==len(pos) and all(math.isfinite(x) for row in val for x in row)
                assert 0<=prim['material']<len(j['materials'])
        if g['name'].startswith('Wheel_'):
            wheels+=1;wheel_pivots[g['name']]=p
            assert vertices and max(x[1] for x in vertices)>0 and min(x[1] for x in vertices)<0
            assert p[0]>0 if g['name'].split('_')[1][-1]=='L' else p[0]<0
        elif g['name'].startswith('Door_'):doors+=1
    assert len(visited)==len(nodes) and len(meshids)==len(j['meshes'])
    images=0
    for im in j.get('images',[]):
        v=j['bufferViews'][im['bufferView']];raw=b[v['byteOffset']:v['byteOffset']+v['byteLength']];assert im['mimeType']=='image/png' and raw[:8]==b'\x89PNG\r\n\x1a\n';images+=1
        try:
            from PIL import Image
            Image.open(BytesIO(raw)).load()
        except ImportError:pass
    return {'file':path.name,'triangles':tris,'wheels':wheels,'doors':doors,'images':images,'wheel_pivots':wheel_pivots}

def main():
    ap=argparse.ArgumentParser();ap.add_argument('library',type=Path);args=ap.parse_args();rows=[];errors=[]
    files=sorted((args.library/'vehicle').glob('*.glb'));assert files,'No vehicle GLBs found'
    for p in files:
        try:rows.append(check(p))
        except Exception as e:errors.append({'file':p.name,'error':str(e) or type(e).__name__})
    report={'models':len(rows),'total_wheels':sum(r['wheels'] for r in rows),'total_doors':sum(r['doors'] for r in rows),'triangles':sum(r['triangles'] for r in rows),'embedded_pngs':sum(r['images'] for r in rows),'errors':errors,'items':rows}
    (args.library/'validation.json').write_text(json.dumps(report,indent=2),encoding='utf8');print(json.dumps({k:v for k,v in report.items() if k!='items'},indent=2));return bool(errors)
if __name__=='__main__':raise SystemExit(main())
