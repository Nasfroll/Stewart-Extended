#include "ComboAnimation.hpp"
#include <stdexcept>
#include <cmath>
#include <algorithm>
#include <glm/gtc/matrix_transform.hpp>
namespace ComboAnimation {
using Bytes=std::vector<uint8_t>;
static void require(bool ok,const char* msg){if(!ok)throw std::runtime_error(msg);}
template<class T> static T rd(const Bytes& b,size_t p){require(p<=b.size()&&sizeof(T)<=b.size()-p,"Read outside animation");T v;std::memcpy(&v,b.data()+p,sizeof(T));return v;}
static size_t al(size_t x){return (x+15)&~size_t(15);}
static glm::quat q48(const Bytes& b,size_t p,size_t stride=2){int a=rd<int16_t>(b,p),c=rd<int16_t>(b,p+stride),d=rd<int16_t>(b,p+stride*2);float x=a/32768.f,y=c/32768.f,z=d/32768.f,w=std::sqrt(std::max(0.f,1-x*x-y*y-z*z));if(d&1)w=-w;glm::quat q(1,0,0,0);int i=c&1,j=i^((a&1)*2);q[i]=x;q[j^1]=y;q[i^2]=z;q[j^3]=w;return glm::normalize(q);}
static glm::quat mixq(glm::quat a,glm::quat b,float t,bool fast){if(glm::dot(a,b)<0)b=-b;return glm::normalize(fast? a*(1-t)+b*t:glm::slerp(a,b,t));}
static glm::vec3 vec(const Bytes& b,size_t p,bool packed){if(packed)return glm::vec3(rd<int16_t>(b,p),rd<int16_t>(b,p+2),rd<int16_t>(b,p+4))/16384.f;return {rd<float>(b,p),rd<float>(b,p+4),rd<float>(b,p+8)};}
Animation Decode(const Bytes& b){Animation out;try{
 out.duration=rd<float>(b,0);out.fps=rd<float>(b,4);unsigned frames=rd<uint32_t>(b,8),n=rd<uint16_t>(b,0x38),flags=rd<uint16_t>(b,0x42),blocks=rd<uint16_t>(b,0x44);
 require(std::isfinite(out.duration)&&std::isfinite(out.fps)&&out.duration>=0&&out.fps>0&&out.fps<=240&&frames<=20000&&n>0&&n<=255&&size_t(frames+1)*n<=2000000&&std::abs(out.duration*out.fps-float(frames))<=1.01f,"Invalid clip header");
 require(blocks==1&&!(flags&4)&&rd<uint32_t>(b,0x4c)==0,"Unsupported block layout");size_t o=rd<uint32_t>(b,0x50);require(o>=0x54&&o<b.size(),"Invalid block offset");unsigned h[16];for(int i=0;i<16;++i)h[i]=rd<uint16_t>(b,o+2*i);
 size_t p=al(o+32),q=al(p+6*h[3]),r=al(q+12*h[7]),s=r+12*h[12],t=s+2*h[0],u=t+2*(h[0]?h[0]-1:0)*h[1];
 unsigned rc=h[2]+h[3]+4*h[4]+h[5],sc=h[6]+h[7]+4*h[8]+h[9]+h[10],tc=h[11]+h[12]+4*h[13]+h[14]+h[15];
 require(rc==n&&sc==n&&tc==n&&u+rc+sc+tc<=b.size()&&h[1]==h[4]+h[5]+h[8]+h[9]+h[10]+h[13]+h[14]+h[15],"Invalid channel table");
 std::vector<unsigned> keys;for(unsigned i=0;i<h[0];++i)keys.push_back(rd<uint16_t>(b,s+2*i));require(keys.empty()?h[1]==0:keys.front()==0&&keys.back()==frames&&std::is_sorted(keys.begin(),keys.end()),"Invalid key table");
 for(unsigned f=0;f<=frames;++f){std::vector<Transform> pose(n);std::vector<unsigned> seen(n);size_t seg=keys.size()>1?std::min<size_t>(keys.size()-2,std::upper_bound(keys.begin(),keys.end(),f)-keys.begin()-1):0;size_t off=t+2*h[1]*seg,pos=u,idx=u;
 auto take=[&](){require(off+2<=u,"Key offset outside table");pos+=2*rd<uint16_t>(b,off);off+=2;require(pos>=u+rc+sc+tc&&pos<b.size(),"Key pointer outside payload");return pos;};
 auto id=[&](unsigned bit){require(idx<u+rc+sc+tc,"Missing channel index");unsigned x=b[idx++];require(x<n&&!(seen[x]&bit),"Invalid channel index");seen[x]|=bit;return x;};
 auto fac=[&](unsigned a,unsigned c){require(a<=f&&f<=c&&a<c,"Invalid key interval");return float(f-a)/float(c-a);};
 for(unsigned i=0;i<h[2];++i)pose[id(1)].rotation=glm::quat(1,0,0,0);
 for(unsigned i=0;i<h[3];++i)pose[id(1)].rotation=q48(b,p+6*i);
 for(unsigned i=0;i<h[4];++i){size_t a=take();float v=fac(rd<uint16_t>(b,a+24),rd<uint16_t>(b,a+50));for(int j=0;j<4;++j)pose[id(1)].rotation=mixq(q48(b,a+2*j,8),q48(b,a+26+2*j,8),v,flags&8);}
 for(unsigned i=0;i<h[5];++i){size_t a=take();float v=fac(rd<uint16_t>(b,a+6),rd<uint16_t>(b,a+14));pose[id(1)].rotation=mixq(q48(b,a),q48(b,a+8),v,flags&8);}
 for(int mode=0;mode<2;++mode){int k=mode?11:6;unsigned bit=mode?4:2;size_t at=mode?r:q;auto dst=[&](unsigned j)->glm::vec3&{return mode?pose[j].translation:pose[j].scale;};
 for(unsigned i=0;i<h[k];++i)dst(id(bit))=glm::vec3(mode?0.f:1.f);
 for(unsigned i=0;i<h[k+1];++i)dst(id(bit))=vec(b,at+12*i,false);
 for(unsigned i=0;i<h[k+2];++i){size_t a=take();float v=fac(rd<uint16_t>(b,a+24),rd<uint16_t>(b,a+50));for(int j=0;j<4;++j)dst(id(bit))=glm::mix(vec(b,a+6*j,true),vec(b,a+26+6*j,true),v);}
 for(unsigned i=0;i<h[k+3];++i){size_t a=take();float v=fac(rd<uint16_t>(b,a+6),rd<uint16_t>(b,a+14));dst(id(bit))=glm::mix(vec(b,a,true),vec(b,a+8,true),v);}
 for(unsigned i=0;i<h[k+4];++i){size_t a=take();float v=fac(rd<uint32_t>(b,a+12),rd<uint32_t>(b,a+28));dst(id(bit))=glm::mix(vec(b,a,false),vec(b,a+16,false),v);}}
 for(unsigned i=0;i<n;++i){require(seen[i]==7,"Missing transform");auto &a=pose[i];for(int j=0;j<3;++j)require(std::isfinite(a.translation[j])&&std::isfinite(a.scale[j]),"Nonfinite transform");}
 out.frames.push_back(std::move(pose));}
 }catch(const std::exception& e){out.error=e.what();out.frames.clear();}return out;}
Animation Load(const CharacterRig::Clip& c){if(!c.archive||c.index>=c.archive->Assets.size()){Animation a;a.error="Missing clip";return a;}return Decode(GeometryCommon::ReadAssetBytes(*c.archive,c.archive->Assets[c.index]));}
std::vector<glm::mat4> Pose(const CharacterRig::Rig& rig,const Animation& clip,float seconds,bool rootMotion){std::vector<glm::mat4> global;if(clip.frames.empty()||clip.frames[0].size()!=rig.bones.size()+1)return global;float f=std::clamp(seconds*clip.fps,0.f,float(clip.frames.size()-1));size_t a=size_t(f),b=std::min(a+1,clip.frames.size()-1);float t=f-a;
 for(size_t i=0;i<rig.bones.size();++i){auto& x=clip.frames[a][i+1];auto& y=clip.frames[b][i+1];glm::mat4 local=glm::translate(glm::mat4(1),glm::mix(x.translation,y.translation,t))*glm::mat4_cast(mixq(x.rotation,y.rotation,t,true))*glm::scale(glm::mat4(1),glm::mix(x.scale,y.scale,t));if(i==0&&!rootMotion)local[3]=rig.bones[0].local[3];int p=rig.bones[i].parent;global.push_back(p<0?local:global[p]*local);}return global;}
}
