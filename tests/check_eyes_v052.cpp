#include "ComboAnimation.hpp"
#include <cassert>
#include <filesystem>
#include <iostream>
int main(int argc,char**argv){if(argc<3)return 1;CharacterRig::Archives a;for(int i=2;i<argc;++i)a.push_back(std::make_shared<HoLib::Archive>(argv[i]));auto clips=CharacterRig::Catalog(a);for(auto model:{"Peter_Rig_Geo","PeterLJP_Rig_Geo","PeterStache_Rig_Geo","PeterSwat_Rig_Geo","PeterTuxGold_Rig_Geo","PeterDaisyDuke_Rig_Geo","Lois_Rig_Geo","Meg_Rig_Geo","Chris_Rig_Geo","Stewie_Rig_Geo","StewieTux_Rig_Geo","Brian_Rig_Geo"}){
 auto r=CharacterRig::Load(a,*a.front(),model,true);assert(!r.meshes.empty());bool peter=std::string(model).rfind("Peter",0)==0;auto g=CharacterRig::NeutralEyeGlobals(r);assert(peter==!g.empty());if(peter){for(size_t k=0;k<r.bones.size();++k)if(k<8||k>17){assert(r.neutralEyeLocal[k]==r.bones[k].local);for(int c=0;c<4;++c)for(int j=0;j<4;++j)assert(std::abs(g[k][c][j]-r.bones[k].global[c][j])<1e-4);}}
 int lids=0;for(auto&m:r.meshes)if(GeometryCommon::IsLidAtlas(m)){++lids;for(auto u:m.uvs)assert(std::abs(GeometryCommon::FaceU(m,u.u,7,11)-u.u-11.f/16)<1e-6);}
 std::cout<<model<<" eye pose="<<peter<<" lid parts="<<lids<<std::endl;
 for(int f:{0,11,15}){if(!lids&&f!=0)continue;std::string status;auto path=(std::filesystem::path(argv[1])/(std::string(model)+"_eyes"+std::to_string(f)+".glb")).string();assert(CharacterRig::ExportGLB(r,path,status,nullptr,"",false,0,f,true));}
 if(peter){std::string status;auto path=(std::filesystem::path(argv[1])/(std::string(model)+"_raw.glb")).string();assert(CharacterRig::ExportGLB(r,path,status,nullptr,"",false,0,0,false));}
 }return 0;}
