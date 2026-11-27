#include "ComboAnimation.hpp"
#include <iostream>
int main(int argc,char** argv){CharacterRig::Archives a;for(int i=1;i<argc;++i)a.push_back(std::make_shared<HoLib::Archive>(argv[i]));size_t ok=0,frames=0,fail=0;for(auto& c:CharacterRig::Catalog(a)){auto clip=ComboAnimation::Load(c);if(clip.frames.empty()){++fail;std::cerr<<c.name<<": "<<clip.error<<'\n';}else{++ok;frames+=clip.frames.size();}}std::cout<<"Decoded "<<ok<<" clips, "<<frames<<" poses; errors "<<fail<<'\n';return fail?1:0;}
