#!/usr/bin/env python3
"""Structural validation, not a Godot import test. Requires numpy."""
import json, sys, struct, zipfile
from pathlib import Path
import numpy as np
from build_library import read_glb, acc_bytes, stationary_root
root=Path(sys.argv[1]); inputs={}; counts={}; errors=[]
for src in map(Path,sys.argv[2:]):
    with zipfile.ZipFile(src) as z:
        for n in z.namelist():
            if n.endswith('.glb'):inputs[Path(n).stem.removesuffix('_animations')]=(src,n)

def arr(j,b,i):
    a=j['accessors'][i]; count={'SCALAR':1,'VEC2':2,'VEC3':3,'VEC4':4,'MAT4':16}[a['type']]
    dt={5120:'i1',5121:'u1',5122:'<i2',5123:'<u2',5125:'<u4',5126:'<f4'}[a['componentType']]
    return np.frombuffer(acc_bytes(j,b,i),dtype=dt).reshape(a['count'],count)

catalog=json.loads((root/'character_library.json').read_text())['characters']
tracks=0; original=0; adapted=0; joints_count=0; geometry=0; preserved=0
for k,prof in catalog.items():
    try:
        j,b=read_glb((root/'models'/(k+'.glb')).read_bytes()); n=len(j['skins'][0]['joints']);joint_set=set(j['skins'][0]['joints']);joints_count+=n
        for v in j['bufferViews']:assert v.get('byteOffset',0)%4==0 and v.get('byteOffset',0)+v['byteLength']<=len(b)
        for i in range(len(j['accessors'])):assert np.isfinite(arr(j,b,i)).all()
        for mesh in j['meshes']:
            for p in mesh['primitives']:
                a=p['attributes'];pos=arr(j,b,a['POSITION']);weights=arr(j,b,a['WEIGHTS_0']);joints=arr(j,b,a['JOINTS_0']);idx=arr(j,b,p['indices']);assert np.max(idx)<len(pos) and np.max(joints)<n and np.allclose(weights.sum(1),1,atol=2e-5), 'geometry weights or indices';geometry+=1
        names={a['name']:a for a in j.get('animations',[])};assert len(names)==len(j.get('animations',[]))
        assert set(prof['animations'])==set(names)
        for a in names.values():
            assert len(a['channels'])==len(a['samplers'])==n*3; targets=set()
            for c in a['channels']:
                s=a['samplers'][c['sampler']];t=arr(j,b,s['input']).ravel();v=arr(j,b,s['output']);node=c['target']['node'];prop=c['target']['path'];assert node in joint_set and (node,prop) not in targets;targets.add((node,prop));assert len(t)==len(v) and t[0]==0 and (np.diff(t)>0).all(), 'time track'
                if prop=='rotation':assert v.shape[1]==4 and np.allclose(np.linalg.norm(v,axis=1),1,atol=2e-5), 'quaternion norm'
                tracks+=1
            if a['name'].startswith('FG_Adapted_'):adapted+=1
            else:original+=1
        for role,name in prof['states'].items():assert name in names and stationary_root(j,b,names[name]), 'profile state missing or root motion'
        if k in inputs:
            path,entry=inputs[k]
            with zipfile.ZipFile(path) as z: old,ob=read_glb(z.read(entry))
            assert b.startswith(ob), 'source binary changed'
            assert j.get('animations',[])[:len(old.get('animations',[]))]==old.get('animations',[]), 'original animation changed'
            for key in ('meshes','skins','materials','images','textures'):assert j.get(key)==old.get(key), 'source geometry/material changed'
            preserved+=1
    except Exception as e:errors.append(f'{k}: {type(e).__name__} {e}')
report={'models':len(catalog),'original_clips':original,'adapted_clips':adapted,'tracks':tracks,'mesh_parts':geometry,'joints':joints_count,'original_models_preserved':preserved,'errors':errors,'godot_runtime_tested':False}
(root/'validation.json').write_text(json.dumps(report,indent=2));print(json.dumps(report,indent=2));assert not errors
