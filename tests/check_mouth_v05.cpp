#include "CharacterRig.hpp"
#include <iostream>
int main(int argc,char** argv){if(argc<3)return 1;CharacterRig::Archives a;for(int i=2;i<argc;++i)a.push_back(std::make_shared<HoLib::Archive>(argv[i]));auto rig=CharacterRig::Load(a,*a.front(),"Lois_Rig_Geo",true);std::string status;bool ok=CharacterRig::ExportGLB(rig,argv[1],status,nullptr,"",false,15);std::cout<<status<<'\n';return ok?0:1;}
