"""Validate generated multi-animation GLB files (Python 3 + numpy)."""
import json, struct, pathlib, sys, zipfile
import numpy as np

def load(data):
    magic,version,length,jlen,jtype=struct.unpack_from('<5I',data)
    assert (magic,version,length,jtype)==(0x46546c67,2,len(data),0x4e4f534a)
    j=json.loads(data[20:20+jlen]); blen,btype=struct.unpack_from('<2I',data,20+jlen)
    assert btype==0x004e4942 and 28+jlen+blen==len(data)
    b=memoryview(data)[28+jlen:]
    assert j['buffers'][0]['byteLength']==len(b)
    return j,b

def acc(j,b,i):
    a=j['accessors'][i];v=j['bufferViews'][a['bufferView']];off=v.get('byteOffset',0)+a.get('byteOffset',0);typ={'SCALAR':1,'VEC2':2,'VEC3':3,'VEC4':4,'MAT4':16}[a['type']];dt=np.dtype({5126:'<f4',5123:'<u2'}[a['componentType']]);n=a['count']*typ;assert off+n*dt.itemsize<=v.get('byteOffset',0)+v['byteLength']<=len(b);return np.frombuffer(b,dtype=dt,count=n,offset=off).reshape(-1,typ)

def check(path):
    j,b=load(path.read_bytes());n=len(j['skins'][0]['joints']);names=set();mouths=0;tracks=0
    for v in j['bufferViews']: assert v.get('byteOffset',0)%4==0 and v.get('byteOffset',0)+v['byteLength']<=len(b)
    for i in range(len(j['accessors'])): assert np.isfinite(acc(j,b,i)).all()
    for p in j['meshes'][0]['primitives']:
        a=p['attributes'];pos=acc(j,b,a['POSITION']);weights=acc(j,b,a['WEIGHTS_0']);joints=acc(j,b,a['JOINTS_0']);idx=acc(j,b,p['indices']);assert np.max(idx)<len(pos) and np.max(joints)<n and np.allclose(weights.sum(1),1,atol=1e-5)
        if 'MouthShapes' in j['materials'][p['material']]['name']:
            u=acc(j,b,a['TEXCOORD_0'])[:,0];assert u.min()>=0 and u.max()<=1/16+1e-6;mouths+=1
    for image in j['images']:
        v=j['bufferViews'][image['bufferView']];assert bytes(b[v['byteOffset']:v['byteOffset']+8])==b'\x89PNG\r\n\x1a\n'
    for a in j['animations']:
        assert a['name'] not in names; names.add(a['name']); assert len(a['channels'])==len(a['samplers'])==n*3; targets=set()
        for c in a['channels']:
            s=a['samplers'][c['sampler']];t=acc(j,b,s['input']).ravel();v=acc(j,b,s['output']);node=c['target']['node'];prop=c['target']['path'];assert 0<=node<n and (node,prop) not in targets;targets.add((node,prop));assert len(t)==len(v) and t[0]==0 and (np.diff(t)>0).all()
            if prop=='rotation': assert v.shape[1]==4 and np.allclose(np.linalg.norm(v,axis=1),1,atol=1e-5)
            elif prop=='translation' and node==0: assert np.allclose(v,v[0],atol=1e-6)
            tracks+=1
    return {'model':path.name,'clips':len(names),'bones':n,'tracks':tracks,'mouth_parts':mouths,'size':path.stat().st_size}
if __name__=='__main__':
    rows=[check(p) for p in sorted(pathlib.Path(sys.argv[1]).glob('*.glb'))];print(json.dumps(rows,indent=2));assert len(rows)==6 and sum(x['clips'] for x in rows)==751
