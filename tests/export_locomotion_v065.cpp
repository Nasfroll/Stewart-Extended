// Export fallback locomotion on explicitly supported anatomical profiles.
#include "RigTransfer.hpp"
#include <filesystem>
#include <iostream>
namespace fs=std::filesystem;
int main(int argc,char** argv){
 if(argc!=3){std::cerr<<"Usage: locomotion <FGUY folder> <output folder>\n";return 1;}
 CharacterRig::Archives arcs;std::vector<fs::path> paths;
 for(auto& p:fs::recursive_directory_iterator(argv[1]))if(p.is_regular_file()&&p.path().extension()==".ho")paths.push_back(p.path());
 std::sort(paths.begin(),paths.end());for(auto& p:paths)arcs.push_back(std::make_shared<HoLib::Archive>(p.string()));
 auto clips=CharacterRig::Catalog(arcs);std::map<std::string,CharacterRig::Rig> rigs;
 std::set<std::string> wanted={"Peter","Lois","Meg","Chris","Stewie","Brian","MortGoldman","MortGoldmanNPC","MortGoldmanPirate","Quagmire","CarterPewterschmidt","Herbert","Consuela","Cleveland","HerbertAmish"};
 for(auto& ar:arcs)for(auto& e:ar->Assets)if(e.AssetType==(uint32_t)HoLib::AssetType::Model){auto name=e.Name;auto pos=name.find("_Rig_Geo");if(pos==std::string::npos||!wanted.count(name.substr(0,pos))||rigs.count(name))continue;auto r=CharacterRig::Load(arcs,*ar,name,true);if(!RigTransfer::Get(r)||r.meshes.empty())continue;rigs.emplace(name,std::move(r));}
 auto& source=rigs.at("Lois_Rig_Geo");std::vector<ComboAnimation::Animation> originals;
 for(auto name:{"LOIS_EKGIdle","LOIS_EKGWalk","LOIS_EKGRun"}){auto c=std::find_if(clips.begin(),clips.end(),[&](auto& c){return c.name==name&&CharacterRig::Compatible(source,c);});if(c==clips.end())return 2; originals.push_back(ComboAnimation::Load(*c));if(!RigTransfer::Valid(originals.back(),source))return 3;}
 fs::create_directories(argv[2]);
 for(auto& kv:rigs){auto& r=kv.second;r.anatomicalNames=true;r.runtimeFaceUV=true;std::vector<ComboAnimation::Animation> a;for(auto& orig:originals){a.push_back(RigTransfer::Retarget(source,r,orig));if(!RigTransfer::Valid(a.back(),r))return 4;}
 std::vector<CharacterRig::NamedAnimation> named={{"FG_Adapted_Idle",&a[0]},{"FG_Adapted_Walk",&a[1]},{"FG_Adapted_Run",&a[2]}};std::string status;
 if(!CharacterRig::ExportMultiGLB(r,(fs::path(argv[2])/(kv.first+".glb")).string(),status,named,false)){std::cerr<<kv.first<<": "<<status<<"\n";return 5;}std::cout<<kv.first<<" 3 adapted clips\n"<<std::flush;}
 return 0;
}
