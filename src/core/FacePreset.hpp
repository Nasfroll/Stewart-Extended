// Stewart Extended - GPL-3.0-or-later
#pragma once
#include "CharacterRig.hpp"
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <locale>
#include <map>
#include <cmath>
namespace FacePreset {
struct State {
    uint64_t rigId=0; int mouth=0,lid=0; float x=0,y=0,interval=3.5f;
    bool blink=false,overrideFace=false,neutral=true;
    uint64_t clipId=0; float time=0;
    std::map<int,glm::vec3> rotations;
};
inline bool Valid(const State& s,const CharacterRig::Rig& r) {
    if(!r.id||s.rigId!=r.id||s.mouth<0||s.mouth>15||s.lid<0||s.lid>15||!std::isfinite(s.x)||!std::isfinite(s.y)||std::abs(s.x)>1||std::abs(s.y)>1||!std::isfinite(s.interval)||s.interval<1||s.interval>8||!std::isfinite(s.time)||s.time<0||s.time>3600||s.rotations.size()>r.faceBones.size())return false;
    for(auto& e:s.rotations){if(std::find(r.faceBones.begin(),r.faceBones.end(),e.first)==r.faceBones.end())return false;for(int i=0;i<3;++i)if(!std::isfinite(e.second[i])||std::abs(e.second[i])>45)return false;}return true;
}
inline bool Save(const std::string& path,const State& s,const CharacterRig::Rig& r){
    if(!Valid(s,r))return false;std::ofstream f(std::filesystem::u8path(path));f.imbue(std::locale::classic());f<<std::setprecision(9)<<"STEWART_FACE_1\n"<<s.rigId<<"\n"<<s.mouth<<' '<<s.lid<<' '<<s.x<<' '<<s.y<<' '<<s.interval<<' '<<s.blink<<' '<<s.overrideFace<<' '<<s.neutral<<"\n"<<s.clipId<<' '<<s.time<<"\n"<<s.rotations.size()<<"\n";for(auto& e:s.rotations)f<<e.first<<' '<<e.second.x<<' '<<e.second.y<<' '<<e.second.z<<'\n';f.close();return bool(f);
}
inline bool Load(const std::string& path,State& s,const CharacterRig::Rig& r){
    std::ifstream f(std::filesystem::u8path(path));f.imbue(std::locale::classic());std::string magic;State t;size_t n=0;if(!(f>>magic>>t.rigId>>t.mouth>>t.lid>>t.x>>t.y>>t.interval>>t.blink>>t.overrideFace>>t.neutral>>t.clipId>>t.time>>n)||magic!="STEWART_FACE_1"||n>r.faceBones.size())return false;
    for(size_t i=0;i<n;++i){int b;glm::vec3 v;if(!(f>>b>>v.x>>v.y>>v.z)||!t.rotations.emplace(b,v).second)return false;}f>>std::ws;if(!f.eof()||!Valid(t,r))return false;s=std::move(t);return true;
}
// Edits are always evaluated from the source pose; no accumulating drift.
inline CharacterRig::Rig Apply(const CharacterRig::Rig& source,const std::map<int,glm::vec3>& edits){
    auto r=source;if(r.neutralEyeLocal.size()!=r.bones.size()){r.neutralEyeLocal.clear();for(auto& b:r.bones)r.neutralEyeLocal.push_back(b.local);}
    for(auto& e:edits){if(e.first<0||size_t(e.first)>=r.bones.size()||std::find(r.faceBones.begin(),r.faceBones.end(),e.first)==r.faceBones.end())continue;auto v=glm::radians(e.second);auto& m=r.neutralEyeLocal[e.first];m=m*glm::mat4_cast(glm::quat(v));}return r;
}
}
