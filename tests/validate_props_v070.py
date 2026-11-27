import json,struct,pathlib,numpy as np,collections,csv,sys
from PIL import Image
from io import BytesIO
root=pathlib.Path(sys.argv[1]);report=collections.Counter();errors=[];cats=collections.defaultdict(collections.Counter);review=[]
for p in root.rglob('*.glb'):
 try:
  b=p.read_bytes();magic,version,length,jlen,jtype=struct.unpack_from('<5I',b);assert magic==0x46546c67 and version==2 and length==len(b) and jtype==0x4e4f534a
  j=json.loads(b[20:20+jlen]);blen,btype=struct.unpack_from('<2I',b,20+jlen);assert btype==0x004e4942 and 28+jlen+blen==len(b);data=memoryview(b)[28+jlen:];assert j['buffers'][0]['byteLength']<=blen
  def acc(i):
   a=j['accessors'][i];v=j['bufferViews'][a['bufferView']];ct=a['componentType'];shape={'SCALAR':1,'VEC2':2,'VEC3':3}[a['type']];dt={5123:'<u2',5126:'<f4'}[ct];return np.frombuffer(data,dt,count=a['count']*shape,offset=v.get('byteOffset',0)+a.get('byteOffset',0)).reshape(-1,shape)
  for v in j['bufferViews']:assert v.get('byteOffset',0)%4==0 and v.get('byteOffset',0)+v['byteLength']<=blen
  parts=0;texparts=0;verts=0;tri=0;pts=[]
  for m in j['meshes']:
   for q in m['primitives']:
    a=q['attributes'];pos=acc(a['POSITION']);ind=acc(q['indices']);assert np.isfinite(pos).all() and len(ind)%3==0 and ind.max()<len(pos);pts.append(pos);verts+=len(pos);tri+=len(ind)//3
    for k,i in a.items():assert np.isfinite(acc(i)).all() and len(acc(i))==len(pos)
    mat=j['materials'][q['material']];t=mat['pbrMetallicRoughness'].get('baseColorTexture');parts+=1
    if t is not None:assert 'TEXCOORD_0' in a and t['index']<len(j['textures']);texparts+=1
  for im in j.get('images',[]):
   assert im['mimeType']=='image/png';v=j['bufferViews'][im['bufferView']];off=v['byteOffset'];img=bytes(data[off:off+v['byteLength']]);assert img.startswith(b'\x89PNG\r\n\x1a\n');Image.open(BytesIO(img)).verify()
  report.update(files=1,parts=parts,textured_parts=texparts,vertices=verts,triangles=tri,images=len(j.get('images',[])),fully_textured=int(texparts==parts),no_texture=int(texparts==0));cats[p.parent.name].update(files=1,parts=parts,textured_parts=texparts)
  pp=np.concatenate(pts);review.append(dict(file=str(p.relative_to(root)),parts=parts,textured_parts=texparts,vertices=verts,triangles=tri,min=pp.min(0).tolist(),max=pp.max(0).tolist()))
 except Exception as e:errors.append((str(p),repr(e)))
print(dict(report));print(dict(cats));print('errors',len(errors),errors[:15]);json.dump(dict(totals=report,categories=cats,errors=errors,models=review),open(root/'validation.json','w'),indent=2)
