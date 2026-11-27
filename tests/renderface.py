import numpy as np
from PIL import Image
def render(parts, mode, frame=0, angle=0):
 W=450; H=450; canvas=np.full((H,W,3),35,np.uint8); depth=np.full((H,W),-1e9);p=np.concatenate([x[0] for x in parts]); high=p[:,1].max(); low=p[:,1].min();scale=400/(high-low);theta=angle*np.pi/180;rot=np.array([[np.cos(theta),0,-np.sin(theta)],[0,1,0],[np.sin(theta),0,np.cos(theta)]])
 for p,uv,inds,tex,name in parts:
  pp=p@rot.T; xy=np.column_stack([W/2+pp[:,0]*scale,H-25-(pp[:,1]-low)*scale]); uv=uv.copy();
  if 'MouthShapes' in name:
   if mode=='bad':uv[:,0]=(np.clip(uv[:,0],0,1)+frame)/16
   if mode=='all':uv[:,0]+=frame/16
   if mode=='select':uv[uv[:,0]<.0625,0]+=frame/16
  for tri in inds:
   a,b,c=xy[tri]; x0=max(0,int(np.floor(min(a[0],b[0],c[0])))); x1=min(W-1,int(np.ceil(max(a[0],b[0],c[0]))));y0=max(0,int(np.floor(min(a[1],b[1],c[1])))); y1=min(H-1,int(np.ceil(max(a[1],b[1],c[1]))));
   if x1<x0 or y1<y0:continue
   d=(b[1]-c[1])*(a[0]-c[0])+(c[0]-b[0])*(a[1]-c[1]);
   if abs(d)<1e-8:continue
   Y,X=np.mgrid[y0:y1+1,x0:x1+1]; X=X+.5;Y=Y+.5; w0=((b[1]-c[1])*(X-c[0])+(c[0]-b[0])*(Y-c[1]))/d;w1=((c[1]-a[1])*(X-c[0])+(a[0]-c[0])*(Y-c[1]))/d;w2=1-w0-w1;z=w0*pp[tri[0],2]+w1*pp[tri[1],2]+w2*pp[tri[2],2];sub=depth[y0:y1+1,x0:x1+1];mask=(w0>=0)&(w1>=0)&(w2>=0)&(z>sub); 
   if not mask.any():continue
   t=w0[mask,None]*uv[tri[0]]+w1[mask,None]*uv[tri[1]]+w2[mask,None]*uv[tri[2]]; rgba=tex[(t[:,1]%1*tex.shape[0]).astype(int),(t[:,0]%1*tex.shape[1]).astype(int)]; iy,ix=np.where(mask); good=rgba[:,3]>=128;canvas[y0+iy[good],x0+ix[good]]=rgba[good,:3];sub[iy[good],ix[good]]=z[mask][good]
 return Image.fromarray(canvas)
