#!/usr/bin/env python3
"""Build Godot library from exported GLBs; merge clips only with identical bind skeletons.
Usage: python build_library.py output_directory source1.zip source2_folder ... --adapted directory
Later archives override earlier ones with the same model ID. No external dependencies.
"""
import argparse, copy, json, math, struct, zipfile
from pathlib import Path


def read_glb(b):
    magic, version, total = struct.unpack_from('<4sII', b)
    assert (magic, version, total) == (b'glTF', 2, len(b))
    n, tag = struct.unpack_from('<I4s', b, 12); assert tag == b'JSON'
    j = json.loads(b[20:20+n]); off=20+n
    size, tag=struct.unpack_from('<I4s', b, off); assert tag==b'BIN\0' and off+8+size==len(b)
    return j, b[off+8:off+8+size]


def glb(j, binary):
    j['buffers'][0]['byteLength']=len(binary)
    s=json.dumps(j,separators=(',', ':'),ensure_ascii=True).encode();s+=b' '*(-len(s)%4)
    b=bytes(binary)+b'\0'*(-len(binary)%4)
    return struct.pack('<4sII', b'glTF',2,12+8+len(s)+8+len(b))+struct.pack('<I4s',len(s),b'JSON')+s+struct.pack('<I4s',len(b),b'BIN\0')+b


def view_bytes(j,b,i):
    v=j['bufferViews'][i]; assert v.get('buffer',0)==0
    start=v.get('byteOffset',0);return b[start:start+v['byteLength']]


def acc_bytes(j,b,i):
    a=j['accessors'][i];v=j['bufferViews'][a['bufferView']];assert 'sparse' not in a and 'byteStride' not in v
    n={'SCALAR':1,'VEC2':2,'VEC3':3,'VEC4':4,'MAT4':16}[a['type']]
    width={5120:1,5121:1,5122:2,5123:2,5125:4,5126:4}[a['componentType']]
    start=v.get('byteOffset',0)+a.get('byteOffset',0);return b[start:start+a['count']*n*width]


def merge(j,b,other,ob):
    sj=j['skins'][0];so=other['skins'][0];js=sj['joints'];os=so['joints']
    assert len(js)==len(os) and acc_bytes(j,b,sj['inverseBindMatrices'])==acc_bytes(other,ob,so['inverseBindMatrices']), 'different bind matrices'
    mapping=dict(zip(os,js))
    for i,k in mapping.items():
        assert [mapping.get(x,-1) for x in other['nodes'][i].get('children',[])]==j['nodes'][k].get('children',[]), 'different hierarchy'
        assert 'matrix' not in j['nodes'][k], 'static matrix nodes need explicit decomposition'
    bnew=bytearray(b); amap={};vmap={}
    def copy_access(i):
        if i not in amap:
            a=copy.deepcopy(other['accessors'][i]);v=a['bufferView']
            if v not in vmap:
                bnew.extend(b'\0'*(-len(bnew)%4));data=view_bytes(other,ob,v)
                nv=copy.deepcopy(other['bufferViews'][v]);nv.update(buffer=0,byteOffset=len(bnew),byteLength=len(data));vmap[v]=len(j['bufferViews']);j['bufferViews'].append(nv);bnew.extend(data)
            a['bufferView']=vmap[v];amap[i]=len(j['accessors']);j['accessors'].append(a)
        return amap[i]
    # Transfer verified anatomical aliases; geometry, skins and previous animation data unchanged.
    for i,k in mapping.items():j['nodes'][k]['name']=other['nodes'][i]['name']
    names={x['name'] for x in j.get('animations',[])};added=0
    for a0 in other.get('animations',[]):
        if a0['name'] in names:continue
        a=copy.deepcopy(a0)
        for s in a['samplers']:
            for k in ('input','output'):s[k]=copy_access(s[k])
        for c in a['channels']:c['target']['node']=mapping[c['target']['node']]
        j.setdefault('animations',[]).append(a);added+=1
    return j, bytes(bnew), added

# Exact selections for main characters. No fuzzy choice of deaths or armed actions.
PREFERRED={
 'Lois':{'idle':'LOIS_EKGIdle','walk':'LOIS_EKGWalk','run':'LOIS_EKGRun','jump':'LOIS_Jump'},
 'Peter':{'idle':'PETER_IdleMelee','walk':'PETER_Walk','run':'PETER_Run','jump':'PETER_Jump'},
 'Brian':{'idle':'BRIAN_Idle','walk':'BRIAN_Walk','run':'BRIAN_Run','jump':'BRIAN_Jump'},
 'Stewie':{'idle':'STEWIE_Idle','walk':'STEWIE_Walk','run':'STEWIE_Run','jump':'STEWIE_Jump'},
 'Meg':{'jump':'MEG_BuffJump'}, 'Chris':{'jump':'CHRIS_AerosolJump'},
 'CarterPewterschmidt':{'idle':'CARTERPEWTERSCHMIDT_Carter_Airport_Idle'},
 'Herbert':{'idle':'HERBERT_idle'}, 'HerbertAmish':{'idle':'HERBERT_idle'},
 'MortGoldman':{'idle':'MORTGOLDMAN_Idle'},'MortGoldmanPirate':{'idle':'MORTGOLDMAN_Idle'},
 'Joe_NPC':{'idle':'JOE_NPC_Idle'},'Joe':{'idle':'JOE_NPC_Idle'},'JoeRadio':{'idle':'JOE_NPC_Idle'},
 'Consuela':{'idle':'CONSUELA_PointingIdle','talk':'CONSUELA_IdleVacuumTalk'},
 'TomTucker':{'idle':'TOMTUCKER_IdleAirport'},'Bruce':{'idle':'BRUCE_BruceIdle'},
}

def stationary_root(j,b,a):
    roots={n for n in j['skins'][0]['joints'] if not any(n in x.get('children',[]) for x in j['nodes'])}
    for c in a['channels']:
        if c['target']['node'] in roots and c['target']['path']=='translation':
            s=a['samplers'][c['sampler']]; vals=list(struct.iter_unpack('<3f',acc_bytes(j,b,s['output'])))
            if not vals or any(max(abs(x-y) for x,y in zip(v,vals[0]))>1e-3 for v in vals):return False
    return True


def profile(key,j,b,source):
    family=key.split('_Rig_Geo')[0]; anims=j.get('animations',[]); names={a['name']:a for a in anims};states={}; origins={}
    for role in ('idle','walk','run','jump','talk'):
        prefer=PREFERRED.get(family,{}).get(role,''); candidates=[prefer] if prefer else []
        # For unknown variants, allow only a complete final token, never e.g. DeathIdle.
        candidates += [n for n in names if n.lower().endswith('_'+role) and not n.startswith('FG_Adapted_') and not any(x in n.lower() for x in ('death','prisoner','crouch','cover','cutscene'))]
        if role in ('idle','walk','run'): candidates+=['FG_Adapted_'+role.title()]
        for n in candidates:
            if n in names and stationary_root(j,b,names[n]):
                states[role]=n;origins[role]='adapted' if n.startswith('FG_Adapted_') else 'original';break
    mins=[];maxs=[]
    for mesh in j['meshes']:
        for prim in mesh['primitives']:
            a=j['accessors'][prim['attributes']['POSITION']]; mins.append(a['min']);maxs.append(a['max'])
    min_y=min(m[1] for m in mins);max_y=max(m[1] for m in maxs)
    tags=sorted({m['name'].split('_')[1].lower() for m in j.get('materials',[]) if m.get('name','').startswith('FGFACE_')})
    radii={'Lois':.40,'Quagmire':.47,'Cleveland':.56,'Joe':.57,'Peter':.64,'MortGoldman':.43,'Consuela':.47,'Stewie':.38,'Brian':.40,'Meg':.43,'Chris':.53,'Herbert':.41,'Carter':.46}
    collision_radius=next((r for n,r in radii.items() if key.lower().startswith(n.lower())),round(max(.20,min(1.0,(max_y-min_y)*.25)),3))
    return {'collision_radius':collision_radius,'id':key,'model':'res://models/'+key+'.glb','source':source,'states':states,'state_origin':origins,'animations':list(names),'bones':len(j['skins'][0]['joints']),'height':round(max_y-min_y,4),'min_y':round(min_y,4),'face_atlases':tags,'can_walk': 'walk' in states and 'idle' in states,'no_props':key.endswith('_no_props'),'locomotion_review':'experimental' if any(v=='adapted' for v in origins.values()) else 'original_names_only'}


def main():
    p=argparse.ArgumentParser();p.add_argument('out',type=Path);p.add_argument('archives',nargs='+',type=Path);p.add_argument('--adapted',type=Path);args=p.parse_args();out=args.out;(out/'models').mkdir(parents=True,exist_ok=True)
    inputs={}
    for path in args.archives:
        if path.is_dir() or path.suffix.lower()=='.glb':
            for item in sorted(path.rglob('*.glb')) if path.is_dir() else [path]:
                key=item.stem.removesuffix('_animations');inputs[key]=(item,None)
        else:
            with zipfile.ZipFile(path) as z:
                for n in z.namelist():
                    if n.lower().endswith('.glb'):
                        key=Path(n).stem.removesuffix('_animations');inputs[key]=(path,n)
    catalog={};report=[];original_count=added_count=0
    for key,(path,n) in sorted(inputs.items()):
        if n is None: raw=path.read_bytes()
        else:
            with zipfile.ZipFile(path) as z: raw=z.read(n)
        j,b=read_glb(raw);orig=copy.deepcopy(j.get('animations',[]));original_count+=len(orig);added=0
        adapted=(args.adapted/(key.removesuffix('_no_props')+'.glb')) if args.adapted else None
        if adapted and adapted.exists():
            try:
                trial=copy.deepcopy(j);other,ob=read_glb(adapted.read_bytes());j,b,added=merge(trial,b,other,ob)
            except (AssertionError,KeyError) as e:report.append(f'{key}: adapted skipped: {e}')
        assert j.get('animations',[])[:len(orig)]==orig
        added_count+=added
        dest=out/'models'/(key+'.glb');dest.write_bytes(glb(j,b) if added else raw)
        catalog[key]=profile(key,j,b,path.name)
        if added:report.append(f'{key}: {len(orig)} original + {added} adapted')
    (out/'character_library.json').write_text(json.dumps({'format':'fg_character_library_065','characters':catalog},indent=2,ensure_ascii=False),encoding='utf-8')
    summary={'models':len(catalog),'original_clips':original_count,'adapted_clips':added_count,'walk_profiles':sum(x['can_walk'] for x in catalog.values()),'native_walk_profiles':sum(x['can_walk'] and x['state_origin'].get('walk')=='original' for x in catalog.values()),'no_props':sum(x['no_props'] for x in catalog.values()),'notes':report}
    (out/'library_build_report.json').write_text(json.dumps(summary,indent=2),encoding='utf-8');print(json.dumps(summary,indent=2))
if __name__=='__main__':main()
