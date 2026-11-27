#include "ComboAnimation.hpp"
#include <filesystem>
#include <iostream>
#include <set>
#include <cassert>
namespace fs=std::filesystem;
int main(int argc,char** argv){if(argc!=3)return 1;CharacterRig::Archives a;std::vector<fs::path> paths;for(auto& p:fs::recursive_directory_iterator(argv[1]))if(p.is_regular_file()&&p.path().extension()==".ho")paths.push_back(p.path());std::sort(paths.begin(),paths.end());for(auto& p:paths)a.push_back(std::make_shared<HoLib::Archive>(p.string()));auto clips=CharacterRig::Catalog(a);std::set<std::string> seen;
std::set<std::string> wanted={"MortGoldman","MortGoldmanNPC","MortGoldmanPirate","Quagmire","CarterPewterschmidt","Herbert","Consuela","EvilMonkey","Joe_NPC","QuagmireNPC","AmishCrossbowGrow","CrippleAutoChair02","CrippleChargerGuard","DeathBoxerRobe","DeathSwat","FratBoy02","HerbertAmish","SororityGirlCine0101","Agent","AgentAK","Enforcer","EnforcerShotgun","PeterNest","QueenChicken"};
fs::create_directories(argv[2]);for(auto& ar:a)for(auto& e:ar->Assets){if(e.AssetType!=(uint32_t)HoLib::AssetType::Model)continue;auto n=e.Name;auto pos=n.find("_Rig_Geo");if(pos==std::string::npos||!wanted.count(n.substr(0,pos))||!seen.insert(n).second)continue;auto r=CharacterRig::Load(a,*ar,n,true);if(r.bones.empty()||r.meshes.empty()){std::cout<<"SKIP "<<n<<" "<<r.error<<std::endl;continue;}r.runtimeFaceUV=true;
if(!r.neutralFaceSource.empty()){assert(r.neutralEyeLocal.size()==r.bones.size());std::set<int> face(r.faceBones.begin(),r.faceBones.end());for(size_t i=0;i<r.bones.size();i++)if(!face.count(i))assert(r.neutralEyeLocal[i]==r.bones[i].local);}
std::vector<CharacterRig::Clip> selected;for(auto& c:clips)if(CharacterRig::Compatible(r,c))selected.push_back(c);std::string status;auto f=fs::path(argv[2])/(n+".glb");bool ok=selected.empty()?CharacterRig::ExportGLB(r,f.string(),status):CharacterRig::ExportClipSet(r,selected,f.string(),status,false);assert(ok);
std::map<std::string,bool> vis;for(auto& m:r.meshes)if(CharacterRig::KnownProp(m))vis[m.name]=false;
if(!vis.empty()){size_t before=r.meshes.size();auto filtered=r;CharacterRig::FilterParts(filtered,vis);assert(filtered.meshes.size()==before-vis.size()&&filtered.bones.size()==r.bones.size());f=fs::path(argv[2])/(n+"_no_props.glb");ok=selected.empty()?CharacterRig::ExportGLB(filtered,f.string(),status):CharacterRig::ExportClipSet(filtered,selected,f.string(),status,false);assert(ok);}
auto empty=r;vis.clear();for(auto& m:r.meshes)vis[m.name]=false;CharacterRig::FilterParts(empty,vis);assert(!CharacterRig::ExportGLB(empty,(fs::path(argv[2])/"invalid.glb").string(),status));
std::cout<<n<<"\t"<<r.bones.size()<<"\t"<<r.meshes.size()<<"\t"<<selected.size()<<"\t"<<r.neutralFaceSource<<"\t"<<r.animationAlias<<std::endl;}
}
