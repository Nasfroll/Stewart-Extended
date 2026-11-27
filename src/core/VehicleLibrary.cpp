// Stewart Extended, GPL-3.0-or-later.
#include "VehicleLibrary.hpp"
#include "ObjectExporter.hpp"
#include "SkeletalExporter.hpp"
#include <set>
#include <tuple>
#include <numeric>
#include <sstream>
#include <limits>
namespace VehicleLibrary {
using namespace GeometryCommon; using HoLib::AssetType;
struct Rule { int rotate; std::vector<uint64_t> meshes; };
static const std::map<uint64_t,Rule> rules={
#include "VehicleRules.inc"
};
bool Supported(uint64_t id){return rules.count(id)!=0;}
struct Bounds { Vec3 lo{1e30f,1e30f,1e30f},hi{-1e30f,-1e30f,-1e30f}; void add(Vec3 p){lo={std::min(lo.x,p.x),std::min(lo.y,p.y),std::min(lo.z,p.z)};hi={std::max(hi.x,p.x),std::max(hi.y,p.y),std::max(hi.z,p.z)};} Vec3 center()const{return {(lo.x+hi.x)/2,(lo.y+hi.y)/2,(lo.z+hi.z)/2};} Vec3 size()const{return {hi.x-lo.x,hi.y-lo.y,hi.z-lo.z};} };
struct Island {size_t mesh;std::vector<size_t> faces;Bounds bounds;std::string group="Body";Vec3 pivot{};};
static std::vector<Island> Islands(const MeshData& m,size_t mi){
 std::vector<size_t> parent(m.vertices.size());std::iota(parent.begin(),parent.end(),0);
 auto root=[&](size_t i){while(i!=parent[i]){parent[i]=parent[parent[i]];i=parent[i];}return i;};
 auto join=[&](size_t a,size_t b){parent[root(a)]=root(b);};
 // Weld only for connectivity. Original UVs, normals and indices are preserved in output.
 std::map<std::tuple<long long,long long,long long>,size_t> seen;
 for(size_t i=0;i<m.vertices.size();i++){auto p=m.vertices[i];auto k=std::make_tuple(std::llround(p.x*10000),std::llround(p.y*10000),std::llround(p.z*10000));auto it=seen.emplace(k,i);if(!it.second)join(i,it.first->second);}
 for(auto f:m.faces){join(f.a,f.b);join(f.a,f.c);}
 std::map<size_t,Island> groups;
 for(size_t i=0;i<m.faces.size();i++){auto f=m.faces[i];auto& g=groups[root(f.a)];g.mesh=mi;g.faces.push_back(i);for(auto k:{f.a,f.b,f.c})g.bounds.add(m.vertices[k]);}
 std::vector<Island> out;for(auto& it:groups)out.push_back(std::move(it.second));return out;
}
static MeshData Subset(const MeshData& m,const std::vector<size_t>& faces,const std::string& group,Vec3 pivot){
 MeshData r;r.name=m.name;r.textureAssetID=m.textureAssetID;r.ddsTexture=m.ddsTexture;r.textureName=m.textureName;r.hasValidTexture=m.hasValidTexture;std::copy(m.tint,m.tint+3,r.tint);r.nodeGroup=group;r.nodePivot=pivot;
 std::map<uint16_t,uint16_t> ids;auto add=[&](uint16_t i){auto it=ids.emplace(i,uint16_t(r.vertices.size()));if(it.second){r.vertices.push_back(m.vertices[i]);if(m.uvs.size()==m.vertices.size())r.uvs.push_back(m.uvs[i]);if(m.normals.size()==m.vertices.size())r.normals.push_back(m.normals[i]);}return it.first->second;};
 for(auto i:faces){auto f=m.faces[i];r.faces.push_back({add(f.a),add(f.b),add(f.c)});}return r;
}
Result Load(const Archives& all,const HoLib::Archive& archive,const HoLib::AssetEntry& asset){
 Result out;auto rule=rules.find(asset.AssetID);if(rule==rules.end()){out.report="Unreviewed vehicle model";return out;}
 auto bytes=ReadAssetBytes(archive,asset);std::set<uint64_t> refs;for(size_t o=0;o+8<=bytes.size();o+=4)refs.insert(ReadAddressLE(bytes,o));
 std::vector<MeshData> meshes;std::vector<uint64_t> ids;Bounds whole;std::ostringstream log;
 for(auto id:rule->second.meshes){if(!refs.count(id)){++out.skipped;continue;}const HoLib::Archive* ar=nullptr;const HoLib::AssetEntry* e=nullptr;MeshData m;bool ok=false;
 for(auto t:{AssetType::StaticGeometry,AssetType::StaticGeom,AssetType::SkinGeometry})if((e=FindAssetByIDAndType(all,id,(uint32_t)t,&ar))&&ar){m.name=e->Name+"_"+ToHexID(id);ok=t==AssetType::SkinGeometry?SkeletalExporter::ParseSkinGeometry(all,*ar,*e,m,log):ObjectExporter::ParseStaticGeometry(all,*ar,*e,m,log,true);break;}
 if(!ok||m.vertices.empty()||m.faces.empty()){++out.skipped;continue;}
 bool valid=true;for(auto v:m.vertices)valid &= std::isfinite(v.x)&&std::isfinite(v.y)&&std::isfinite(v.z)&&std::abs(v.x)<10000&&std::abs(v.y)<10000&&std::abs(v.z)<10000;for(auto f:m.faces)valid &= f.a<m.vertices.size()&&f.b<m.vertices.size()&&f.c<m.vertices.size();if(!valid){++out.skipped;continue;}
 // Source trucks aligned -X are rotated +90 degrees about Y. All reviewed cars point +Z.
 if(rule->second.rotate){for(auto& v:m.vertices)v={v.z,v.y,-v.x};for(auto& v:m.normals)v={v.z,v.y,-v.x};}
 for(auto& n:m.normals){float l=std::sqrt(n.x*n.x+n.y*n.y+n.z*n.z);if(std::isfinite(l)&&l>1e-8f)n={n.x/l,n.y/l,n.z/l};else n={0,1,0};}
 // Skin decoder does not correct face winding. Match normals for these rigid bind meshes.
 if(e->AssetType==(uint32_t)AssetType::SkinGeometry&&m.normals.size()==m.vertices.size()){double score=0;for(auto f:m.faces){auto a=m.vertices[f.a],b=m.vertices[f.b],c=m.vertices[f.c],n=m.normals[f.a];Vec3 u{b.x-a.x,b.y-a.y,b.z-a.z},v{c.x-a.x,c.y-a.y,c.z-a.z};score+=(u.y*v.z-u.z*v.y)*n.x+(u.z*v.x-u.x*v.z)*n.y+(u.x*v.y-u.y*v.x)*n.z;}if(score<0)for(auto& f:m.faces)std::swap(f.b,f.c);}
 for(auto v:m.vertices)whole.add(v);ids.push_back(id);meshes.push_back(std::move(m));}
 if(meshes.empty()){out.report="No supported vehicle geometry";return out;}
 std::vector<Island> islands;for(size_t i=0;i<meshes.size();i++){auto a=Islands(meshes[i],i);islands.insert(islands.end(),std::make_move_iterator(a.begin()),std::make_move_iterator(a.end()));}
 auto sz=whole.size();
 struct Wheel {Bounds b;Vec3 p;std::vector<size_t> members;};std::vector<Wheel> wheels;
 // A wheel island is nearly round in YZ, narrow on X, low and outboard.
 for(size_t i=0;i<islands.size();i++){auto& g=islands[i];auto s=g.bounds.size(),p=g.bounds.center();if(g.faces.size()<20||s.y<.20f||s.z<.20f||s.y/s.z<.72f||s.y/s.z>1.38f||s.x>s.y*.85f||s.y>sz.y*.65f||p.y-whole.lo.y>s.y*.80f+.12f||std::abs(p.x)<sz.x*.20f)continue;
  int near=-1;for(size_t k=0;k<wheels.size();k++){auto q=wheels[k].p;if(std::abs(p.x-q.x)<s.y*.20f&&std::abs(p.y-q.y)<s.y*.22f&&std::abs(p.z-q.z)<s.y*.22f){near=int(k);break;}}
  if(near<0){wheels.push_back({g.bounds,p,{i}});}else{auto& w=wheels[near];w.b.add(g.bounds.lo);w.b.add(g.bounds.hi);w.p=w.b.center();w.members.push_back(i);}
 }
 // Drop unpaired candidates; cars have matching wheels on the other side.
 const auto candidates=wheels;wheels.erase(std::remove_if(wheels.begin(),wheels.end(),[&](const Wheel& w){return std::none_of(candidates.begin(),candidates.end(),[&](const Wheel& q){auto s=w.b.size();return w.p.x*q.p.x<0&&std::abs(std::abs(w.p.x)-std::abs(q.p.x))<std::max(.18f,s.y*.22f)&&std::abs(w.p.z-q.p.z)<std::max(.15f,s.y*.25f)&&std::abs(w.p.y-q.p.y)<std::max(.15f,s.y*.25f);});}),wheels.end());
 std::sort(wheels.begin(),wheels.end(),[](auto& a,auto& b){if(a.p.z!=b.p.z)return a.p.z>b.p.z;return a.p.x>b.p.x;});
 float front=wheels.empty()?0:wheels.front().p.z,rear=wheels.empty()?0:wheels.back().p.z;
 std::set<std::string> wheelNames;std::map<std::string,Vec3> pivots;
 for(auto& w:wheels){auto s=w.b.size();std::string side=w.p.x>0?"L":"R";std::string pos=std::abs(w.p.z-front)<s.y*.3f?"F":std::abs(w.p.z-rear)<s.y*.3f?"R":"M";std::string name="Wheel_"+pos+side;auto base=name;int k=2;while(!wheelNames.insert(name).second)name=base+"_"+std::to_string(k++);pivots[name]=w.p;for(auto i:w.members){islands[i].group=name;islands[i].pivot=w.p;}
  // Include separate hub/rim islands only if fully contained in the tyre envelope.
  for(auto& g:islands){if(g.group!="Body")continue;auto b=g.bounds;float eps=.03f; if(b.lo.x>=w.b.lo.x-eps&&b.hi.x<=w.b.hi.x+eps&&b.lo.y>=w.b.lo.y-eps&&b.hi.y<=w.b.hi.y+eps&&b.lo.z>=w.b.lo.z-eps&&b.hi.z<=w.b.hi.z+eps){g.group=name;g.pivot=w.p;}}
 }
 // The short bus contains two separately authored open door leaves in one mesh.
 // No cuts through welded body panels: other doors remain Body until validated.
 if(asset.AssetID==0x45000017A0ULL){for(auto& g:islands)if(ids[g.mesh]==0xD7B69FD3EB672D3EULL&&g.faces.size()==84){auto p=g.bounds.center();g.group=p.z>0?"Door_R_Front":"Door_R_Rear";g.pivot={g.bounds.hi.x,g.bounds.lo.y,p.z};pivots[g.group]=g.pivot;}}
 // Group triangles by original material/mesh, never change their count or UVs.
 for(size_t i=0;i<meshes.size();i++){std::map<std::string,std::vector<size_t>> by;for(auto& g:islands)if(g.mesh==i){auto& v=by[g.group];v.insert(v.end(),g.faces.begin(),g.faces.end());}for(auto& [name,faces]:by){auto m=Subset(meshes[i],faces,name,pivots.count(name)?pivots[name]:Vec3{});m.name=name+"_"+ToHexID(ids[i]);out.parts.push_back(std::move(m));}}
 out.report="wheels="+std::to_string(wheelNames.size())+"; doors="+std::to_string(pivots.count("Door_R_Front")+pivots.count("Door_R_Rear"))+"; +Z forward; estimated pivots";return out;
}
}
