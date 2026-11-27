#include "CharacterRig.hpp"
#include <cassert>
#include <cmath>
#include <filesystem>
#include <iostream>
int main(int argc,char** argv){
    if(argc<3)return 1;
    CharacterRig::Archives a;for(int i=2;i<argc;++i)a.push_back(std::make_shared<HoLib::Archive>(argv[i]));
    for(auto model:{"Peter_Rig_Geo","Lois_Rig_Geo","Meg_Rig_Geo","Chris_Rig_Geo","Stewie_Rig_Geo","StewieTux_Rig_Geo"}){
        auto rig=CharacterRig::Load(a,*a.front(),model,true);int count=0;
        for(auto& m:rig.meshes)if(GeometryCommon::IsMouthAtlas(m)){++count;for(auto u:m.uvs){assert(GeometryCommon::MouthU(u.u,0)==u.u);for(int f=1;f<16;++f)assert(std::abs(GeometryCommon::MouthU(u.u,f)-u.u-f/16.f)<1e-6f);}}
        assert(count>0);std::cout<<model<<" mouth parts: "<<count<<'\n';
        for(int frame:{0,1,7,15}){std::string status;auto path=(std::filesystem::path(argv[1])/(std::string(model)+"_mouth"+std::to_string(frame)+".glb")).string();if(!CharacterRig::ExportGLB(rig,path,status,nullptr,"",false,frame)){std::cerr<<status;return 2;}}
    }return 0;
}
