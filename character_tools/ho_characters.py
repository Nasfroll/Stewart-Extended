#!/usr/bin/env python3
# Stewart Extended experimental character exporter. GPL-3.0-or-later.
# Archive layout adapted from Stewart HoLib.cpp (Copyright 2026 sakis720).
import argparse, collections, dataclasses, io, json, math, mmap, pathlib, re, struct, sys
import numpy as np
from PIL import Image
U16=lambda b,o: struct.unpack_from('<H',b,o)[0]
U32=lambda b,o: struct.unpack_from('<I',b,o)[0]
U64=lambda b,o: struct.unpack_from('<Q',b,o)[0]
MODEL=0x5247bb31; SKIN=0x66ec031b; SKELETON=0x9e3f4786; MATERIAL=0x189f55bf; TEXTURE=0x2952081f; RAW=0xbde21a8d; ANIM=0x9b14dd74
TYPES={MODEL:'Model',SKIN:'SkinGeometry',SKELETON:'SkeletonBlob',MATERIAL:'Material',TEXTURE:'Texture',RAW:'RawBlob',ANIM:'ComboAnimBlob',0x6188b5f2:'AnimationSet',0x69dceb73:'AnimList',0xad8343cd:'AnimPackage'}
def safe(s):return re.sub(r'[^\w.-]+','_',s).strip('.') or 'unnamed'
@dataclasses.dataclass
class Asset:
    archive: object; id:int; type:int; offset:int; size:int; name:str=''
    @property
    def data(self):return self.archive.data[self.offset:self.offset+self.size]
class Archive:
    def __init__(self,path):
        self.path=path; self.assets=[]
        with path.open("rb") as f: b=self.data=mmap.mmap(f.fileno(),0,access=mmap.ACCESS_READ)
        if b[:4]!=b'HEL\x1a' or b[0x800:0x804]!=b'MAST':raise ValueError('Unsupported HO header')
        section=U32(b,0x83c)*2048
        if b[section:section+4]!=b'SECT':raise ValueError('Missing SECT')
        count=U32(b,section+4); dirs={}; entries=[]
        if count>10000:raise ValueError('Invalid layer count')
        for i in range(count):
            l=section+32+i*64; flags=U32(b,l+4); base=U32(b,l+28)*2048; sub=section+U32(b,l+56); magic=b[sub:sub+4]
            if magic==b'PSL\0':
                for j in range(U32(b,sub+8)):
                    t,off,size,align=struct.unpack_from('<4I',b,sub+16+j*16)
                    if t!=0:continue
                    p=base+off; n=U32(b,p)
                    if n>len(b)//32:raise ValueError('Invalid asset count')
                    for k in range(n):
                        s,rel,sz,unk,aid,typ,x,y=struct.unpack_from('<4IQI2H',b,p+32+k*32)
                        if base+rel+sz>len(b):raise ValueError('Asset outside archive')
                        entries.append((flags,Asset(self,aid,typ,base+rel,sz)))
            elif magic==b'PSLD':
                n=U32(b,sub+8); p=base+U32(b,sub+12); d=dirs.setdefault(flags,{})
                for j in range(n):
                    sz=U32(b,base+j*4)
                    if sz<32 or p+sz>len(b):raise ValueError('Invalid directory entry')
                    d[U64(b,p)]=b[p+32:p+sz].split(b'\0',1)[0].decode('utf-8','replace');p+=sz
        for flags,a in entries:
            a.name=dirs.get(flags,{}).get(a.id,'');self.assets.append(a)
class Database:
    def __init__(self,paths):
        self.archives=[Archive(p) for p in paths];self.assets=[a for ar in self.archives for a in ar.assets];self.byid={}
        for a in self.assets:self.byid.setdefault((a.type,a.id),a)
    def get(self,t,i):return self.byid.get((t,i))
    def refs(self,a,t):
        b=a.data;seen=set()
        for o in range(0,len(b)-7,4):
            i=U64(b,o);x=self.get(t,i)
            if x and i not in seen:seen.add(i);yield x
    def raw(self,b,o):
        a=self.get(RAW,U64(b,o)) or self.get(0x4db6973e,U64(b,o))
        if not a:raise ValueError(f'Missing buffer {U64(b,o):016x}')
        return a.data

def skeleton(a):
    b=a.data;n=U16(b,4);off=U32(b,0x20);parents=list(b[0x3c:0x3c+n])
    if not n or n>255 or off+n*48>len(b) or any(p!=255 and p>=i for i,p in enumerate(parents)):raise ValueError('Unsupported skeleton layout')
    inv=np.tile(np.eye(4,dtype=np.float64),(n,1,1));inv[:,:3,:]=np.frombuffer(b[off:off+n*48],'<f4').reshape(n,3,4)
    if not np.isfinite(inv).all() or not np.allclose(np.linalg.det(inv[:,:3,:3]),1,atol=.02):raise ValueError('Invalid inverse bind matrices')
    glob=np.linalg.inv(inv);local=np.array([glob[i] if p==255 else inv[p]@glob[i] for i,p in enumerate(parents)])
    return parents,inv,local

def geometry(db,a,nj):
    b=a.data;n=U16(b,0x54);k=b[0x83];off=U32(b,0xc4)
    if not n or not 1<=k<=4:raise ValueError('Unsupported vertex groups')
    groups=[struct.unpack_from('<HH',b,off+i*4) for i in range(k)]
    if sum(c for c,t in groups)!=n or any(t not in (1,2,3,4) for c,t in groups):raise ValueError('Invalid vertex group table')
    v=db.raw(b,0x110);f=db.raw(b,0x70);u=db.raw(b,0x130)
    base=(len(v)-sum(4*c for c,t in groups if t>1))//n
    if base not in (28,44) or len(v)!=sum(c*(base+4*(t>1)) for c,t in groups):raise ValueError('Unsupported vertex layout')
    ps=[];ns=[];js=[];ws=[];p=0
    for c,t in groups:
        if not c:continue
        stride=base+4*(t>1); rows=np.frombuffer(v[p:p+c*stride],np.uint8).reshape(c,stride);p+=c*stride
        x=rows[:,:24].copy().view('<f4').reshape(c,6);ps.append(x[:,:3]);ns.append(x[:,3:]);j=np.zeros((c,4),'<u2');w=np.zeros((c,4),'<f4')
        if t==1:
            packed=rows[:,base-4:base-2].copy().view('<u2').ravel()
            if np.any(packed%48):raise ValueError('Unexpected single joint encoding')
            j[:,0]=packed//48;w[:,0]=1
        else:
            j[:,:t]=rows[:,base:base+t];w[:,:t]=rows[:,base-4:base-4+t]/255.
        if np.any(j>=nj) or not np.allclose(w.sum(1),1,atol=1e-5):raise ValueError('Invalid joint indices or weights')
        js.append(j);ws.append(w)
    pos=np.concatenate(ps);norm=np.concatenate(ns);norm/=np.maximum(np.linalg.norm(norm,axis=1,keepdims=True),1e-10)
    idx=np.frombuffer(f,'<u2').copy();uvstride=len(u)//n
    if len(f)%6 or not len(idx) or idx.max()>=n or uvstride not in (4,8) or len(u)!=n*uvstride:raise ValueError('Invalid faces or UVs')
    uv=np.frombuffer(u,np.uint8).reshape(n,uvstride)[:,:4].copy().view('<f2').astype('<f4')
    if not all(np.isfinite(x).all() for x in (pos,norm,uv)):raise ValueError('Nonfinite geometry')
    # Determine winding from original normals; double-sided material preserves uncertain thin overlays.
    tri=idx.reshape(-1,3);p0,p1,p2=pos[tri[:,0]],pos[tri[:,1]],pos[tri[:,2]];dots=np.sum(np.cross(p1-p0,p2-p0)*norm[tri[:,0]],axis=1)
    if np.median(dots)<0:idx=tri[:,[0,2,1]].copy().ravel()
    return pos,norm,uv,np.concatenate(js),np.concatenate(ws),idx

class GLB:
    def __init__(self):
        self.bin=bytearray();self.j={'asset':{'version':'2.0','generator':'Stewart Extended experimental'},'scene':0,'scenes':[{'nodes':[]}],'nodes':[],'meshes':[],'skins':[],'accessors':[],'bufferViews':[],'materials':[],'images':[],'textures':[]}
    def view(self,b,target=None):
        self.bin.extend(b'\0'*(-len(self.bin)%4));v={'buffer':0,'byteOffset':len(self.bin),'byteLength':len(b)}
        if target:v['target']=target
        self.bin.extend(b);self.j['bufferViews'].append(v);return len(self.j['bufferViews'])-1
    def acc(self,a,ct,typ,target=None,bounds=False):
        v={'bufferView':self.view(a.tobytes(),target),'componentType':ct,'count':len(a),'type':typ}
        if bounds:v.update(min=a.min(0).tolist(),max=a.max(0).tolist())
        self.j['accessors'].append(v);return len(self.j['accessors'])-1
    def save(self,path):
        self.bin.extend(b'\0'*(-len(self.bin)%4));self.j['buffers']=[{'byteLength':len(self.bin)}]
        for key in ('images','textures'):
            if not self.j[key]:del self.j[key]
        b=json.dumps(self.j,separators=(',',':'),allow_nan=False).encode();b+=b' '*(-len(b)%4)
        path.write_bytes(struct.pack('<4sII',b'glTF',2,28+len(b)+len(self.bin))+struct.pack('<I4s',len(b),b'JSON')+b+struct.pack('<I4s',len(self.bin),b'BIN\0')+self.bin)

def texture(db,a):
    mat=db.get(MATERIAL,U64(a.data,0x38))
    if not mat:return None
    candidates=list(db.refs(mat,TEXTURE));candidates.sort(key=lambda x: (not x.name.lower().endswith('_co'),'cube' in x.name.lower()))
    for t in candidates:
        try:
            d=db.raw(t.data,0)
            if d[:4]!=b'DDS ':continue
            im=Image.open(io.BytesIO(d)).convert('RGBA');out=io.BytesIO();im.save(out,format='PNG');return t.name,out.getvalue(),im.getchannel('A').getextrema()[0]<255
        except Exception:continue
    return None

def export(db,model,out):
    sk=next(db.refs(model,SKELETON),None)
    if not sk:raise ValueError('No referenced skeleton')
    parents,inv,local=skeleton(sk);n=len(parents);g=GLB();j=g.j
    for i,p in enumerate(parents):
        node={'name':f'bone_{i:03d}','matrix':local[i].T.flatten().tolist()};children=[k for k,x in enumerate(parents) if x==i]
        if children:node['children']=children
        j['nodes'].append(node)
        if p==255:j['scenes'][0]['nodes'].append(i)
    j['skins'].append({'name':model.name,'joints':list(range(n)),'inverseBindMatrices':g.acc(inv.transpose(0,2,1).astype('<f4'),5126,'MAT4')})
    prims=[];texture_cache={};report={'name':model.name,'id':f'{model.id:016x}','bones':n,'parts':[],'skipped':[],'animation_status':'raw only; no GLB animation tracks'}
    for a in db.refs(model,SKIN):
        try:pos,norm,uv,joints,weights,idx=geometry(db,a,n)
        except (ValueError,struct.error) as e:report['skipped'].append({'id':f'{a.id:016x}','reason':str(e)});continue
        m={'name':a.name+'_'+f'{a.id:016x}','doubleSided':True,'pbrMetallicRoughness':{'metallicFactor':0,'roughnessFactor':1}}
        tex=texture(db,a)
        if tex:
            name,png,alpha=tex
            if png not in texture_cache:
                j['images'].append({'name':name,'mimeType':'image/png','bufferView':g.view(png)});j['textures'].append({'source':len(j['images'])-1});texture_cache[png]=len(j['textures'])-1
            m['pbrMetallicRoughness']['baseColorTexture']={'index':texture_cache[png]}
            if alpha:m.update(alphaMode='MASK',alphaCutoff=.5)
        j['materials'].append(m)
        prims.append({'attributes':{'POSITION':g.acc(pos,5126,'VEC3',34962,True),'NORMAL':g.acc(norm,5126,'VEC3',34962),'TEXCOORD_0':g.acc(uv,5126,'VEC2',34962),'JOINTS_0':g.acc(joints,5123,'VEC4',34962),'WEIGHTS_0':g.acc(weights,5126,'VEC4',34962)},'indices':g.acc(idx,5123,'SCALAR',34963),'material':len(j['materials'])-1})
        report['parts'].append({'id':f'{a.id:016x}','vertices':len(pos),'triangles':len(idx)//3,'texture':tex[0] if tex else None})
    if not prims:raise ValueError('No supported skin parts')
    j['meshes'].append({'name':model.name,'primitives':prims});j['nodes'].append({'name':model.name,'mesh':0,'skin':0});j['scenes'][0]['nodes'].append(n)
    out.mkdir(parents=True,exist_ok=True);g.save(out/'model.glb');(out/'skeleton.bin').write_bytes(sk.data);(out/'report.json').write_text(json.dumps(report,indent=2,ensure_ascii=False),encoding='utf-8');return report

def run(paths,out,pattern,raw):
    db=Database(paths);out.mkdir(parents=True,exist_ok=True)
    counts=collections.Counter(TYPES.get(a.type,f'{a.type:08x}') for a in db.assets)
    models=[a for (t,i),a in db.byid.items() if t==MODEL and any(db.refs(a,SKELETON))];models.sort(key=lambda a:a.name.lower())
    (out/'inventory.json').write_text(json.dumps({'counts':counts,'models':[{'name':a.name,'id':f'{a.id:016x}','archive':a.archive.path.name} for a in models],'animations':[{'name':a.name,'id':f'{a.id:016x}','archive':a.archive.path.name,'size':a.size} for (t,i),a in db.byid.items() if t==ANIM]},indent=2,ensure_ascii=False),encoding='utf-8')
    reports=[]
    if pattern is not None:
        for a in models:
            if pattern.lower() not in a.name.lower():continue
            try:r=export(db,a,out/(safe(a.name)+'_'+f'{a.id:016x}'));reports.append(r);print('OK',a.name,len(r['parts']),'parts',r['bones'],'bones',len(r['skipped']),'skipped',flush=True)
            except (ValueError,struct.error,np.linalg.LinAlgError) as e:reports.append({'name':a.name,'error':str(e)});print('SKIP',a.name,e,flush=True)
    if raw:
        d=out/'raw_animations';d.mkdir(exist_ok=True)
        for (t,i),a in db.byid.items():
            if t in (ANIM,0x6188b5f2,0x69dceb73,0xad8343cd): (d/(safe(a.name)+'_'+f'{i:016x}_{t:08x}.bin')).write_bytes(a.data)
    (out/'export_summary.json').write_text(json.dumps(reports,indent=2,ensure_ascii=False),encoding='utf-8');return reports

def main():
    p=argparse.ArgumentParser(description='Experimental Family Guy HO character exporter');p.add_argument('input',nargs='+',type=pathlib.Path);p.add_argument('-o','--output',type=pathlib.Path,default=pathlib.Path('export'));p.add_argument('--match',help='Name substring; empty string exports all');p.add_argument('--raw-animations',action='store_true');a=p.parse_args();paths=[]
    for x in a.input:paths.extend(sorted(x.rglob('*.ho')) if x.is_dir() else [x])
    if not paths:p.error('No HO files')
    run(paths,a.output,a.match,a.raw_animations)
if __name__=='__main__':main()
