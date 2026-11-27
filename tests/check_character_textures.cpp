#include "SkeletalExporter.hpp"
#include "DdsConverter.hpp"
#include <iostream>
#include <map>
int main(int argc,char**argv){std::vector<std::shared_ptr<HoLib::Archive>> a;for(int i=1;i<argc;++i)a.push_back(std::make_shared<HoLib::Archive>(argv[i]));int ok=0,tex=0,fail=0; std::map<std::string,std::pair<int,int>> stats;for(auto& ar:a)for(auto& x:ar->Assets)if(x.AssetType==(uint32_t)HoLib::AssetType::SkinGeometry){GeometryCommon::MeshData m;m.name=x.Name;if(SkeletalExporter::ParseSkinGeometry(a,*ar,x,m,std::cerr)){++ok;auto& st=stats[x.Name];++st.first;if(m.hasValidTexture){++tex;++st.second;}}else ++fail;}std::cout<<"Parsed "<<ok<<" textured "<<tex<<" unsupported "<<fail<<"\n";for(auto& [n,s]:stats)if(n=="PeterDaisyDuke_Rig_Geo"||n=="Peter_Rig_Geo"||n=="Lois_Rig_Geo"||n=="Brian_Rig_Geo"||n=="Meg_Rig_Geo"||n=="Chris_Rig_Geo"||n=="Stewie_Rig_Geo")std::cout<<n<<" "<<s.second<<"/"<<s.first<<"\n";}
