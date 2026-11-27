// Stewart Extended - GPL-3.0-or-later
#include "LipSync.hpp"
#include <cassert>
#include <cmath>
#include <iostream>
#include <set>
#include <filesystem>
int main(int argc,char** argv){
    if(argc!=4){std::cerr<<"Usage: test fixture_folder speech.wav output.json\n";return 2;}
    std::string folder=argv[1],err;LipSync::Audio a;auto map=LipSync::DefaultMapping();
    for(auto filename:{"synthetic.wav","pcm_u8.wav","pcm_s24le.wav","pcm_s32le.wav","pcm_f32le.wav"}){
        assert(LipSync::LoadWav(folder+"/"+filename,a,err));assert(std::abs(a.Duration()-3)<.001);auto t=LipSync::Analyze(a);assert(!t.cues.empty());assert(LipSync::ShapeAt(t,.1)==8);assert(LipSync::ShapeAt(t,2.7)==8);assert(LipSync::ShapeAt(t,3)==8);std::set<int> shapes;for(auto c:t.cues){assert(c.time>=0&&c.time<t.duration&&c.shape>=0&&c.shape<9);shapes.insert(c.shape);}assert(shapes.size()>=4);std::cout<<filename<<": "<<t.cues.size()<<" cues, "<<shapes.size()<<" distinct shapes, silence OK\n";
    }
    assert(!LipSync::LoadWav(folder+"/bad.wav",a,err));
    LipSync::Track t;assert(LipSync::ImportTsv(folder+"/test.tsv",3,t,err));assert(t.cues.size()==5);assert(LipSync::ShapeAt(t,.21)==0);assert(LipSync::ShapeAt(t,.4)==3);assert(LipSync::FrameAt(t,1.5,map)==11);assert(!LipSync::ImportTsv(folder+"/bad.tsv",3,t,err));assert(t.cues.size()==5);assert(!LipSync::ImportTsv(folder+"/test.tsv",4,t,err));std::cout<<"TSV: mapping, seek, invalid rows, duration mismatch OK\n";
    assert(LipSync::LoadWav(argv[2],a,err));t=LipSync::Analyze(a);std::set<int> shapes;for(auto c:t.cues)shapes.insert(c.shape);assert(shapes.size()>=4&&t.cues.size()>20);assert(LipSync::ShapeAt(t,.1)==8);assert(LipSync::ShapeAt(t,t.duration-.15)==8);assert(LipSync::ExportJson(argv[3],t,map,err,.035));std::cout<<"Russian synthetic speech: "<<a.Duration()<<" s, "<<t.cues.size()<<" cues, "<<shapes.size()<<" shapes, start/end silence OK\n";
    LipSync::Audio silent;silent.rate=16000;silent.pcm.resize(16000);auto empty=LipSync::Analyze(silent);assert(empty.cues.size()==1&&empty.cues.front().shape==8);std::cout<<"Silent WAV: closed throughout\n";
}
