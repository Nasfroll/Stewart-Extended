import sys,pathlib,io
import numpy as np
from PIL import Image,ImageDraw
from validate_library_v051 import load,acc
from renderface import render
root=pathlib.Path(sys.argv[1])
def parts(path):
 j,b=load(path.read_bytes());ib=acc(j,b,j['skins'][0]['inverseBindMatrices']).reshape(-1,4,4).transpose(0,2,1); parents={c:i for i,n in enumerate(j['nodes']) for c in n.get('children',[])}; n=len(ib);mat=np.array([np.array(v['matrix']).reshape(4,4).T for v in j['nodes'][:n]])
 for k in range(n):
  if k in parents:mat[k]=mat[parents[k]]@mat[k]
 mat=mat@ib;out=[]
 for p in j['meshes'][0]['primitives']:
  a=p['attributes'];m=j['materials'][p['material']];tex=m['pbrMetallicRoughness'].get('baseColorTexture');
  if not tex:continue
  v=j['bufferViews'][j['images'][j['textures'][tex['index']]['source']]['bufferView']];im=np.asarray(Image.open(io.BytesIO(b[v['byteOffset']:v['byteOffset']+v['byteLength']])));pos=acc(j,b,a['POSITION']);js=acc(j,b,a['JOINTS_0']);ws=acc(j,b,a['WEIGHTS_0']);pos4=np.concatenate([pos,np.ones((len(pos),1))],axis=1);outpos=(np.einsum('nkij,nj->nki',mat[js],pos4)*ws[:,:,None]).sum(1)[:,:3];out.append((outpos,acc(j,b,a['TEXCOORD_0']),acc(j,b,p['indices']).reshape(-1,3),im,m['name']))
 return out,j,b
names=['Peter','PeterTuxGold','Lois','Meg','Chris','Stewie','StewieTux'];sheet=Image.new('RGB',(3*300,len(names)*235),(25,25,25));d=ImageDraw.Draw(sheet)
for r,name in enumerate(names):
 paths=[root/(name+'_Rig_Geo_'+f+'.glb') for f in (['raw','eyes0'] if name.startswith('Peter') else ['eyes0','eyes11','eyes15'])];base=None
 for c,path in enumerate(paths):
  p,j,b=parts(path)
  if base is None:base=(j,b)
  else:
   k,a=base
   for i in range(len(j['accessors'])):
    x,y=acc(j,b,i),acc(k,a,i)
    if np.array_equal(x,y):continue
    assert not name.startswith('Peter');assert j['accessors'][i]['type']=='VEC2';assert np.allclose((x-y)[:,0], [0,11/16,15/16][c],atol=2e-7);assert np.allclose((x-y)[:,1],0)
  im=render(p,'raw').crop((90,15,360,220)).resize((300,225));sheet.paste(im,(c*300,r*235+10));d.text((c*300+4,r*235),name+' '+path.stem.split('_')[-1],fill='white')
 print(name,'OK')
sheet.save(sys.argv[2])
