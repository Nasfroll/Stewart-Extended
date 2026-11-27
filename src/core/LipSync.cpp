// Stewart Extended - GPL-3.0-or-later
#include "LipSync.hpp"
#include <algorithm>
#include <cmath>
#include <complex>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <locale>
#include <sstream>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <mmsystem.h>
#endif
namespace LipSync {
static uint16_t u16(const uint8_t* p){return uint16_t(p[0])|uint16_t(p[1])<<8;}
static uint32_t u32(const uint8_t* p){return uint32_t(p[0])|uint32_t(p[1])<<8|uint32_t(p[2])<<16|uint32_t(p[3])<<24;}
bool LoadWav(const std::string& path,Audio& out,std::string& err){
    err.clear(); auto fail=[&](const char* msg){err=msg;return false;};
    std::ifstream f(std::filesystem::u8path(path),std::ios::binary|std::ios::ate); if(!f)return fail("Cannot open WAV");
    auto size=f.tellg(); if(size<12||size>std::streamoff(256)*1024*1024)return fail("WAV size invalid or above 256 MB");
    std::vector<uint8_t> b(static_cast<size_t>(size));f.seekg(0);if(!f.read(reinterpret_cast<char*>(b.data()),size))return fail("Cannot read WAV");
    if(std::memcmp(b.data(),"RIFF",4)||std::memcmp(b.data()+8,"WAVE",4))return fail("Expected RIFF/WAVE PCM file");
    size_t end=size_t(u32(b.data()+4))+8;if(end<12||end>b.size())return fail("Truncated RIFF");
    const uint8_t *fmt=nullptr,*data=nullptr;size_t fn=0,dn=0;
    for(size_t i=12;i+8<=end;){size_t n=u32(b.data()+i+4),start=i+8;if(n>end-start)return fail("Truncated WAV chunk");if(!std::memcmp(b.data()+i,"fmt ",4)&&!fmt){fmt=b.data()+start;fn=n;}if(!std::memcmp(b.data()+i,"data",4)&&!data){data=b.data()+start;dn=n;}i=start+n+(n&1);}
    if(!fmt||fn<16||!data)return fail("Missing fmt or data chunk");
    unsigned type=u16(fmt),ch=u16(fmt+2),rate=u32(fmt+4),align=u16(fmt+12),bits=u16(fmt+14);
    if(type==0xfffe&&fn>=40&&u16(fmt+16)>=22){static const uint8_t tail[]={0,0,0,0,0x10,0,0x80,0,0,0xaa,0,0x38,0x9b,0x71};if(std::memcmp(fmt+26,tail,14))return fail("Unsupported WAV subtype");type=u16(fmt+24);}
    if(ch<1||ch>8||rate<8000||rate>192000||!((type==1&&(bits==8||bits==16||bits==24||bits==32))||(type==3&&bits==32))||align!=ch*(bits/8)||dn%align)return fail("Use PCM 8/16/24/32-bit or float32 WAV, 8-192 kHz");
    size_t n=dn/align;if(!n||double(n)/rate>600)return fail("Audio must be 0-10 minutes long");
    Audio a;a.rate=rate;a.pcm.resize(n);
    for(size_t i=0;i<n;++i){double sum=0;for(unsigned c=0;c<ch;++c){auto p=data+i*align+c*(bits/8);double v=0;if(type==3){uint32_t raw=u32(p);float x;std::memcpy(&x,&raw,4);v=std::isfinite(x)?std::clamp(double(x),-1.,1.):0.;}else if(bits==8)v=(int(p[0])-128)/128.;else if(bits==16)v=(int32_t(u16(p))-(u16(p)&0x8000?65536:0))/32768.;else if(bits==24){int32_t x=int32_t(p[0])|int32_t(p[1])<<8|int32_t(p[2])<<16;if(x&0x800000)x-=0x1000000;v=x/8388608.;}else{uint32_t x=u32(p);v=(double(x)-(x&0x80000000u?4294967296.:0.))/2147483648.;}sum+=v;}a.pcm[i]=int16_t(std::clamp(std::lround(sum/ch*32768.),-32768L,32767L));}
    out=std::move(a);return true;
}
static void FFT(std::vector<std::complex<double>>& a){size_t n=a.size();for(size_t i=1,j=0;i<n;++i){size_t bit=n>>1;for(;j&bit;bit>>=1)j^=bit;j^=bit;if(i<j)std::swap(a[i],a[j]);}for(size_t len=2;len<=n;len*=2){auto wlen=std::polar(1.,-6.283185307179586/double(len));for(size_t i=0;i<n;i+=len){std::complex<double>w(1,0);for(size_t j=0;j<len/2;++j){auto u=a[i+j],v=a[i+j+len/2]*w;a[i+j]=u+v;a[i+j+len/2]=u-v;w*=wlen;}}}}
Track Analyze(const Audio& a,float sensitivity){
    Track t;t.duration=a.Duration();t.method="acoustic_heuristic";if(a.pcm.empty()||!a.rate)return t;
    constexpr int hz=16000,N=1024,win=640;constexpr double hop=.025;
    size_t count=std::max<size_t>(1,size_t(std::ceil(t.duration/hop)));struct Features{double rms=0,low=0,mid=0,upper=0,high=0;};std::vector<Features> feat(count);std::vector<double> levels;levels.reserve(count);std::vector<std::complex<double>> spec(N);
    for(size_t i=0;i<count;++i){std::fill(spec.begin(),spec.end(),std::complex<double>{});double sum=0,mean=0;double start=(i*hop+hop*.5-win/(2.*hz))*a.rate;std::array<double,win> samples{};
        for(int j=0;j<win;++j){double p=start+j*double(a.rate)/hz;if(p>=0&&p<double(a.pcm.size())){auto k=size_t(p);double frac=p-k;double v=a.pcm[k];if(k+1<a.pcm.size())v+=(a.pcm[k+1]-v)*frac;samples[j]=v/32768.;}mean+=samples[j];}mean/=win;
        for(int j=0;j<win;++j){double x=samples[j]-mean;sum+=x*x;spec[j]=x*(.5-.5*std::cos(6.283185307179586*j/(win-1)));}auto& q=feat[i];q.rms=std::sqrt(sum/win);levels.push_back(q.rms);FFT(spec);
        for(int k=1;k<N/2;++k){double f=k*double(hz)/N,v=std::norm(spec[k]);if(f>=150&&f<500)q.low+=v;else if(f<1200&&f>=500)q.mid+=v;else if(f<3000&&f>=1200)q.upper+=v;else if(f>=3000&&f<7600)q.high+=v;}}
    std::sort(levels.begin(),levels.end());double peak=levels[size_t((levels.size()-1)*.95)],noise=levels[size_t((levels.size()-1)*.15)];double s=std::isfinite(sensitivity)?std::clamp(double(sensitivity),.5,2.):1.;double gate=std::max(.0015,std::min(peak*.20,std::max(peak*.065,noise*2.2)))/s;
    std::vector<int> shapes(count,8);for(size_t i=0;i<count;++i){auto q=feat[i];double total=q.low+q.mid+q.upper+q.high+1e-12;double loud=q.rms/std::max(.005,peak);if(q.rms<gate)continue;
        if(q.high/total>.38)shapes[i]=6; // fricative/teeth
        else if(q.upper/total>.38&&q.mid<q.upper*.8)shapes[i]=1; // wide/teeth
        else if(q.low/total>.62&&q.mid<q.low*.45)shapes[i]=5; // rounded/narrow
        else if(q.low/total>.45&&q.upper/total<.20)shapes[i]=4; // rounded
        else if(loud>.58&&q.mid/total>.27)shapes[i]=3; // open
        else if(loud>.35)shapes[i]=2;else shapes[i]=1;
    }
    // Remove isolated 25 ms flicker and collapse duplicate cues. Keep genuine silence.
    auto clean=shapes;for(size_t i=1;i+1<count;++i)if(shapes[i-1]==shapes[i+1])clean[i]=shapes[i-1];else if(shapes[i]!=8&&shapes[i-1]!=8&&shapes[i+1]!=8&&shapes[i]!=shapes[i-1]&&shapes[i]!=shapes[i+1])clean[i]=shapes[i-1];
    for(size_t i=0;i<count;++i){if((i==0||clean[i]!=clean[i-1])&&i*hop<t.duration)t.cues.push_back({i*hop,clean[i]});}
    return t;
}
bool ImportTsv(const std::string& path,double duration,Track& out,std::string& err){
    err.clear();if(!std::isfinite(duration)||duration<=0){err="Load matching WAV first";return false;}std::ifstream f(std::filesystem::u8path(path));f.imbue(std::locale::classic());if(!f){err="Cannot open TSV";return false;}Track t;t.duration=duration;t.method="rhubarb_tsv";std::string line;double last=-1;while(std::getline(f,line)){if(line.find_first_not_of(" \t\r")==std::string::npos)continue;std::istringstream ss(line);ss.imbue(std::locale::classic());double time;char shape;std::string extra;const char* q=nullptr;if(!(ss>>time>>shape)||(ss>>extra)||!(q=std::strchr(Shapes,shape))||shape=='\0'||!std::isfinite(time)||time<0||time<last||time>duration+.05||t.cues.size()>50000){err="Invalid Rhubarb TSV row or audio mismatch";return false;}last=time;if(time>=duration)continue;int id=int(q-Shapes);if(t.cues.empty()&&time>0)t.cues.push_back({0,8});if(!t.cues.empty()&&time==t.cues.back().time)t.cues.back().shape=id;else if(t.cues.empty()||t.cues.back().shape!=id)t.cues.push_back({time,id});}if(t.cues.empty()||std::abs(last-duration)>.05){err="TSV end time does not match WAV";return false;}out=std::move(t);return true;
}
int ShapeAt(const Track& t,double pos){if(t.cues.empty()||!std::isfinite(pos)||pos<0||pos>=t.duration)return 8;auto it=std::upper_bound(t.cues.begin(),t.cues.end(),pos,[](double p,const Cue& c){return p<c.time;});return it==t.cues.begin()?8:std::clamp((--it)->shape,0,8);}
int FrameAt(const Track& t,double pos,const Mapping& map){return std::clamp(map[ShapeAt(t,pos)],0,15);}
bool ExportJson(const std::string& path,const Track& t,const Mapping& map,std::string& err,double offset){err.clear();if(t.cues.empty()||!std::isfinite(t.duration)||t.duration<=0){err="No cue track";return false;}std::ofstream f(std::filesystem::u8path(path));f.imbue(std::locale::classic());f<<std::setprecision(12)<<"{\n  \"format\": \"stewart_lipsync_1\",\n  \"method\": \""<<(t.method=="rhubarb_tsv"?"rhubarb_tsv":"acoustic_heuristic")<<"\",\n  \"duration\": "<<t.duration<<",\n  \"offset\": "<<std::clamp(std::isfinite(offset)?offset:0.,-.2,.2)<<",\n  \"rest_mouth\": "<<std::clamp(map[8],0,15)<<",\n  \"cues\": [\n";for(size_t i=0;i<t.cues.size();++i){auto c=t.cues[i];f<<"    {\"time\": "<<c.time<<", \"mouth\": "<<std::clamp(map[std::clamp(c.shape,0,8)],0,15)<<"}"<<(i+1==t.cues.size()?"":",")<<"\n";}f<<"  ]\n}\n";f.close();if(!f){err="Could not write JSON";return false;}return true;}
struct Player::Impl {
    double offset=0,duration=0;uint32_t rate=0;
#ifdef _WIN32
    HWAVEOUT device=nullptr;WAVEHDR header{};bool prepared=false;
#endif
};
Player::Player():p(new Impl){} Player::~Player(){Stop();}
void Player::Stop(){
#ifdef _WIN32
    if(p->device){waveOutReset(p->device);if(p->prepared)waveOutUnprepareHeader(p->device,&p->header,sizeof(WAVEHDR));waveOutClose(p->device);p->device=nullptr;p->prepared=false;p->header={};}
#endif
}
bool Player::Start(const Audio& a,double pos,std::string& err){Stop();err.clear();if(!a.rate||a.pcm.empty()||!std::isfinite(pos)||pos<0||pos>=a.Duration()){err="Invalid audio or playhead";return false;}
#ifdef _WIN32
    size_t index=std::min(size_t(pos*a.rate),a.pcm.size()-1);WAVEFORMATEX fmt{};fmt.wFormatTag=WAVE_FORMAT_PCM;fmt.nChannels=1;fmt.nSamplesPerSec=a.rate;fmt.wBitsPerSample=16;fmt.nBlockAlign=2;fmt.nAvgBytesPerSec=a.rate*2;
    if(waveOutOpen(&p->device,WAVE_MAPPER,&fmt,0,0,CALLBACK_NULL)!=MMSYSERR_NOERROR){p->device=nullptr;err="Windows audio output unavailable";return false;}p->rate=a.rate;p->offset=double(index)/a.rate;p->duration=a.Duration();p->header={};p->header.lpData=reinterpret_cast<LPSTR>(const_cast<int16_t*>(a.pcm.data()+index));p->header.dwBufferLength=DWORD((a.pcm.size()-index)*2);if(waveOutPrepareHeader(p->device,&p->header,sizeof(WAVEHDR))!=MMSYSERR_NOERROR){Stop();err="Could not prepare audio";return false;}p->prepared=true;if(waveOutWrite(p->device,&p->header,sizeof(WAVEHDR))!=MMSYSERR_NOERROR){Stop();err="Could not start audio";return false;}return true;
#else
    err="Audio preview is available on Windows";return false;
#endif
}
bool Player::Playing() const {
#ifdef _WIN32
    return p->device&&!(p->header.dwFlags&WHDR_DONE);
#else
    return false;
#endif
}
double Player::Position(){
#ifdef _WIN32
    if(p->device){if(p->header.dwFlags&WHDR_DONE)return p->duration;MMTIME mt{};mt.wType=TIME_SAMPLES;if(waveOutGetPosition(p->device,&mt,sizeof(mt))==MMSYSERR_NOERROR){double d=0;if(mt.wType==TIME_SAMPLES)d=double(mt.u.sample)/p->rate;else if(mt.wType==TIME_BYTES)d=double(mt.u.cb)/(2.*p->rate);else if(mt.wType==TIME_MS)d=mt.u.ms/1000.;return std::clamp(p->offset+d,p->offset,p->duration);}}
#endif
    return p->offset;
}
struct RhubarbJob::Impl {
#ifdef _WIN32
    HANDLE process=nullptr;
    std::filesystem::path output;
#endif
};
RhubarbJob::RhubarbJob():p(new Impl){} RhubarbJob::~RhubarbJob(){Cancel();}
bool RhubarbJob::Running() const {
#ifdef _WIN32
    return p->process!=nullptr;
#else
    return false;
#endif
}
void RhubarbJob::Cancel(){
#ifdef _WIN32
    if(p->process){if(WaitForSingleObject(p->process,0)==WAIT_TIMEOUT){TerminateProcess(p->process,1);WaitForSingleObject(p->process,2000);}CloseHandle(p->process);p->process=nullptr;}
    if(!p->output.empty()){std::error_code ec;std::filesystem::remove(p->output,ec);p->output.clear();}
#endif
}
bool RhubarbJob::Start(const std::string& exe,const std::string& wav,bool english,std::string& err){
    Cancel();err.clear();
#ifdef _WIN32
    std::error_code ec;auto program=std::filesystem::absolute(std::filesystem::u8path(exe),ec);if(ec||!std::filesystem::is_regular_file(program,ec)){err="Rhubarb executable not found";return false;}
    auto input=std::filesystem::absolute(std::filesystem::u8path(wav),ec);if(ec||!std::filesystem::is_regular_file(input,ec)){err="Input WAV missing";return false;}
    wchar_t temp[MAX_PATH+1]{},name[MAX_PATH+1]{};DWORD n=GetTempPathW(MAX_PATH,temp);if(!n||n>=MAX_PATH||!GetTempFileNameW(temp,L"swl",0,name)){err="Could not create temporary Rhubarb output";return false;}p->output=name;
    auto quote=[](const std::wstring& s){return L"\""+s+L"\"";};
    std::wstring cmd=quote(program.wstring())+L" -r "+(english?L"pocketSphinx":L"phonetic")+L" -f tsv --extendedShapes GHX --threads 2 -o "+quote(p->output.wstring())+L" "+quote(input.wstring());
    STARTUPINFOW si{};si.cb=sizeof(si);PROCESS_INFORMATION pi{};
    auto cwd=program.parent_path().wstring();if(!CreateProcessW(program.c_str(),cmd.data(),nullptr,nullptr,FALSE,CREATE_NO_WINDOW,nullptr,cwd.c_str(),&si,&pi)){err="Could not run Rhubarb (Windows error "+std::to_string(GetLastError())+")";Cancel();return false;}CloseHandle(pi.hThread);p->process=pi.hProcess;return true;
#else
    (void)exe;(void)wav;(void)english;err="External Rhubarb launch is supported on Windows; use TSV import elsewhere";return false;
#endif
}
int RhubarbJob::Poll(double duration,Track& track,std::string& err){
#ifdef _WIN32
    if(!p->process)return 0;DWORD state=WaitForSingleObject(p->process,0);if(state==WAIT_TIMEOUT)return 0;
    DWORD code=1;bool ok=state==WAIT_OBJECT_0&&GetExitCodeProcess(p->process,&code)&&code==0;CloseHandle(p->process);p->process=nullptr;
    if(ok)ok=ImportTsv(p->output.u8string(),duration,track,err);else err="Rhubarb failed (exit "+std::to_string(code)+"). Check the full extracted Rhubarb folder and WAV format.";
    Cancel();return ok?1:-1;
#else
    (void)duration;(void)track;(void)err;return 0;
#endif
}

}
