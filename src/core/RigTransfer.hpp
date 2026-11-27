// Stewart Extended 0.6.4, GPL-3.0-or-later.
// Anatomical aliases inferred from original bind poses, NOT original names.
#pragma once
#include "ComboAnimation.hpp"
#include "LipSync.hpp"
#include <algorithm>
#include <cmath>
#include <map>
#include <set>
namespace RigTransfer {
using CharacterRig::Rig; using ComboAnimation::Animation; using ComboAnimation::Transform;
struct Profile {uint64_t id; int count; int spine, chest, neck, head, shoulderL, armL, elbowL, handL, shoulderR, armR, elbowR, handR, legL, legR;};
inline const Profile* Get(const Rig& r){
 static const Profile p[]={
 {0xa46c7d4d63ff2ad5ULL,49,3,5,6,7,11,12,14,16,26,27,29,31,41,45},
 {0xf9270b2bd69e7af7ULL,58,2,4,5,6,18,19,21,24,34,35,37,40,50,54},
 {0xdb6179dcb0a6ca58ULL,60,3,5,6,7,11,12,14,16,26,27,29,31,52,56},
 {0xa4cd2b45adf9a645ULL,46,3,5,6,7,10,11,12,13,24,25,26,27,38,42},
 {0xfe6713a9ae263b08ULL,47,11,13,13,14,17,18,20,22,32,33,35,37,2,6},
 {0x87a6c1603375b927ULL,70,13,15,16,17,38,39,41,43,54,55,57,59,4,8},
 {0xe838001fa0192eccULL,57,3,5,6,7,19,20,22,24,34,35,37,39,49,53},
 {0x8b60d36ac87fcb51ULL,57,3,5,6,7,19,20,22,24,34,35,37,39,49,53},
 {0xbc673a562ddd7f2eULL,57,3,5,6,7,19,20,22,24,34,35,37,39,49,53},
 {0xc0c5c6f4b4054436ULL,65,3,5,6,7,27,28,30,32,42,43,45,47,57,61},
 {0xb70a26f76a413c84ULL,47,3,5,6,7,17,18,19,21,28,29,30,32,39,43},
 {0x85cae4f05bc2bf95ULL,60,3,5,6,7,21,22,24,26,36,37,39,41,55,51},
 {0xaa99e2a64bd3f7f1ULL,60,3,5,6,7,21,22,24,26,36,37,39,41,55,51},
 {0xafc5f2118fed15ddULL,46,10,12,12,13,24,25,26,28,34,35,36,38,2,6},
 {0x94a30882e712b155ULL,43,2,4,5,6,7,8,9,10,21,22,23,24,35,39}
 };for(auto& x:p)if(r.skeletonId==x.id&&r.bones.size()==size_t(x.count))return &x;return nullptr;
}
inline std::map<std::string,int> Roles(const Rig& r){auto p=Get(r);if(!p)return {};std::map<std::string,int> m={{"Root",0},{"Hips",1},{"Spine",p->spine},{"Chest",p->chest},{"Head",p->head},{"LeftShoulder",p->shoulderL},{"LeftUpperArm",p->armL},{"LeftLowerArm",p->elbowL},{"LeftHand",p->handL},{"RightShoulder",p->shoulderR},{"RightUpperArm",p->armR},{"RightLowerArm",p->elbowR},{"RightHand",p->handR},{"LeftUpperLeg",p->legL},{"LeftLowerLeg",p->legL+1},{"LeftFoot",p->legL+2},{"LeftToes",p->legL+3},{"RightUpperLeg",p->legR},{"RightLowerLeg",p->legR+1},{"RightFoot",p->legR+2},{"RightToes",p->legR+3}};if(p->neck!=p->chest)m["Neck"]=p->neck;return m;}
inline std::string Label(const Rig& r,int i){for(auto& x:Roles(r))if(x.second==i)return x.first;for(int j:r.faceBones)if(j==i)return "Face_"+std::to_string(i);return "bone_"+(i<10?std::string("00"):i<100?std::string("0"):std::string())+std::to_string(i);}
inline Transform FromMatrix(const glm::mat4& m){Transform t;t.translation=glm::vec3(m[3]);glm::mat3 b(m);for(int k=0;k<3;++k){t.scale[k]=glm::length(b[k]);if(t.scale[k]>1e-8f)b[k]/=t.scale[k];}t.rotation=glm::normalize(glm::quat_cast(b));return t;}
inline glm::mat4 Matrix(const Transform& t){return glm::translate(glm::mat4(1),t.translation)*glm::mat4_cast(t.rotation)*glm::scale(glm::mat4(1),t.scale);}
inline Transform Blend(const Transform& a,const Transform& b,float w){Transform t;t.translation=glm::mix(a.translation,b.translation,w);t.scale=glm::mix(a.scale,b.scale,w);t.rotation=glm::normalize(glm::slerp(a.rotation,b.rotation,w));return t;}
inline std::vector<Transform> Rest(const Rig& r){std::vector<Transform> f(r.bones.size()+1);for(size_t i=0;i<r.bones.size();++i)f[i+1]=FromMatrix(r.neutralEyeLocal.size()==r.bones.size()?r.neutralEyeLocal[i]:r.bones[i].local);return f;}
inline bool Valid(const Animation& a,const Rig& r){if(a.frames.empty()||!std::isfinite(a.fps)||a.fps<=0||!std::isfinite(a.duration)||a.duration<0)return false;for(auto& f:a.frames)if(f.size()!=r.bones.size()+1)return false;return true;}
inline std::vector<Transform> At(const Animation& a,float seconds){float f=std::clamp(seconds*a.fps,0.f,float(a.frames.size()-1));size_t i=size_t(f),j=std::min(i+1,a.frames.size()-1);auto out=a.frames[i];for(size_t k=0;k<out.size();++k)out[k]=Blend(out[k],a.frames[j][k],f-i);return out;}
inline float Height(const Rig& r){auto m=Roles(r);return m.empty()?1.f:std::max(.01f,r.bones[m["Head"]].global[3].y-r.bones[m["LeftFoot"]].global[3].y);}
inline Animation Retarget(const Rig& source,const Rig& target,const Animation& a,bool rootMotion=false){Animation out;auto sm=Roles(source),tm=Roles(target);if(sm.empty()||tm.empty()||!Valid(a,source)){out.error="Unmapped skeleton or invalid clip";return out;}out.fps=a.fps;out.duration=a.duration;auto rest=Rest(target);std::map<int,int> map;for(auto& x:tm)if(sm.count(x.first))map[x.second]=sm[x.first];float ratio=Height(target)/Height(source);
 for(auto& f:a.frames){std::vector<glm::mat4> sg,tg;for(size_t i=0;i<source.bones.size();++i){int p=source.bones[i].parent;auto local=Matrix(f[i+1]);sg.push_back(p<0?local:sg[p]*local);}auto frame=rest;
 for(size_t i=0;i<target.bones.size();++i){int p=target.bones[i].parent;auto parent=p<0?glm::mat4(1):tg[p];auto it=map.find(int(i));if(it!=map.end()){int s=it->second;auto delta=FromMatrix(sg[s]).rotation*glm::inverse(FromMatrix(source.bones[s].global).rotation);auto desired=delta*FromMatrix(target.bones[i].global).rotation;frame[i+1].rotation=glm::normalize(glm::inverse(FromMatrix(parent).rotation)*desired);if(i==0){if(rootMotion)frame[i+1].translation=glm::vec3(target.bones[i].local[3])+ratio*(f[s+1].translation-glm::vec3(source.bones[s].local[3]));}else if(i==1){frame[i+1].translation+=ratio*(f[s+1].translation-glm::vec3(source.bones[s].local[3]));}}
 tg.push_back(parent*Matrix(frame[i+1]));}out.frames.push_back(std::move(frame));}return out;
}
inline bool Descendant(const Rig& r,int bone,int parent){for(int i=bone;i>=0;i=r.bones[i].parent)if(i==parent)return true;return false;}
inline Animation UpperLayer(const Rig& r,const Animation& base,const Animation& upper,float weight){Animation out;if(!Valid(base,r)||!Valid(upper,r)||Roles(r).empty()){out.error="Missing clip or anatomical profile";return out;}out=base;int chest=Roles(r).at("Chest");for(size_t i=0;i<out.frames.size();++i){auto f=At(upper,upper.duration>0?std::fmod(float(i)/base.fps,upper.duration):0);for(size_t b=0;b<r.bones.size();++b)if(Descendant(r,int(b),chest)&&std::find(r.faceBones.begin(),r.faceBones.end(),int(b))==r.faceBones.end())out.frames[i][b+1]=Blend(out.frames[i][b+1],f[b+1],std::clamp(weight,0.f,1.f));}return out;}
// Bone speech calibration uses two explicitly chosen poses, not guessed jaw axes.
struct Speech {uint64_t rigId=0;std::vector<Transform> closed,open;std::set<int> bones;bool Ready(const Rig& r)const{return rigId==r.id&&closed.size()==r.bones.size()+1&&open.size()==closed.size()&&!bones.empty();}};
inline float SpeechWeight(int shape){static const float w[]={0,.25f,.55f,1.f,.7f,.45f,.2f,.4f,0};return shape>=0&&shape<9?w[shape]:0;}
inline void ApplySpeech(const Rig& r,const Speech& s,std::vector<Transform>& f,float weight){if(!s.Ready(r)||f.size()!=s.closed.size())return;for(int b:s.bones)if(b>=0&&size_t(b)<r.bones.size()&&std::find(r.faceBones.begin(),r.faceBones.end(),b)!=r.faceBones.end())f[b+1]=Blend(s.closed[b+1],s.open[b+1],std::clamp(weight,0.f,1.f));}
inline std::vector<glm::mat4> SpeechPose(const Rig& r,const Speech& s,const std::vector<glm::mat4>& base,float weight){if(!s.Ready(r))return base;auto f=Rest(r);if(base.size()==r.bones.size())for(size_t i=0;i<base.size();++i){int p=r.bones[i].parent;f[i+1]=FromMatrix(p<0?base[i]:glm::inverse(base[p])*base[i]);}ApplySpeech(r,s,f,weight);std::vector<glm::mat4> g;for(size_t i=0;i<r.bones.size();++i){int p=r.bones[i].parent;g.push_back((p<0?glm::mat4(1):g[p])*Matrix(f[i+1]));}return g;}
inline Animation BakeSpeech(const Rig& r,const Speech& s,const Animation& body,const LipSync::Track& track,float offset){Animation a;if(!s.Ready(r)||track.cues.empty()||!std::isfinite(track.duration)||track.duration<=0||track.duration>600||track.duration*30*(r.bones.size()+1)>2000000){a.error="Calibrate facial bones and load a short audio track";return a;}a.fps=30;a.duration=float(std::ceil(track.duration*30)/30);bool has=Valid(body,r);for(int i=0;i<=int(std::round(a.duration*30));++i){float t=i/30.f;auto f=has?At(body,body.duration>0?std::fmod(t,body.duration):0):Rest(r);ApplySpeech(r,s,f,SpeechWeight(LipSync::ShapeAt(track,t+offset)));a.frames.push_back(std::move(f));}return a;}
}
