// Stewart Extended - GPL-3.0-or-later
#pragma once
#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>
namespace LipSync {
struct Audio { uint32_t rate=0; std::vector<int16_t> pcm; double Duration() const {return rate?double(pcm.size())/rate:0.;} };
struct Cue { double time=0; int shape=0; }; // shape is index in A B C D E F G H X
struct Track { std::vector<Cue> cues; double duration=0; std::string method; };
using Mapping=std::array<int,9>;
// Original atlas tiles; editable in the GUI because not every costume uses the same face layout.
inline Mapping DefaultMapping(){return {8,3,1,2,10,11,12,13,0};}
inline constexpr const char* Shapes="ABCDEFGHX";
bool LoadWav(const std::string&,Audio&,std::string&);
Track Analyze(const Audio&,float sensitivity=1.f);
bool ImportTsv(const std::string&,double duration,Track&,std::string&);
int ShapeAt(const Track&,double);
int FrameAt(const Track&,double,const Mapping&);
bool ExportJson(const std::string&,const Track&,const Mapping&,std::string&,double offset=0);
class Player {
public:
    Player(); ~Player(); Player(const Player&)=delete; Player& operator=(const Player&)=delete;
    bool Start(const Audio&,double,std::string&); void Stop(); double Position(); bool Playing() const;
private: struct Impl; std::unique_ptr<Impl> p;
};
// Optional external phonetic recognizer. Never invoked through a shell.
class RhubarbJob {
public:
    RhubarbJob(); ~RhubarbJob(); RhubarbJob(const RhubarbJob&)=delete; RhubarbJob& operator=(const RhubarbJob&)=delete;
    bool Start(const std::string& exe,const std::string& wav,bool english,std::string& error);
    bool Running() const; void Cancel();
    // 0 pending/not started, 1 imported, -1 failed.
    int Poll(double duration,Track&,std::string& error);
private: struct Impl; std::unique_ptr<Impl> p;
};

}
