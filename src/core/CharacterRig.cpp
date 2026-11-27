// Stewart Extended v0.3. GPL-3.0-or-later.
#include "CharacterRig.hpp"
#include "ComboAnimation.hpp"
#include "RigTransfer.hpp"
#include "SkeletalExporter.hpp"
#include "DdsConverter.hpp"
#include <glm/gtc/matrix_inverse.hpp>
#include <cmath>
#include <fstream>
#include <sstream>
#include <iomanip>
#include <locale>
#include <set>
#include <filesystem>
namespace CharacterRig {
using namespace GeometryCommon;
using HoLib::AssetType;
using HoLib::AssetEntry;
using Bytes=std::vector<uint8_t>;
template<class T> static T at(const Bytes& b,size_t o) { T v{}; if(o<=b.size() && sizeof(T)<=b.size()-o) std::memcpy(&v,b.data()+o,sizeof(T)); return v; }
static const AssetEntry* ref(const Archives& a,uint64_t id, AssetType t,const HoLib::Archive** ar) { return FindAssetByIDAndType(a,id,(uint32_t)t,ar); }
Rig Load(const Archives& all,const HoLib::Archive& preferred,const std::string& name,bool withMeshes) {
    Rig r; r.name=name; const AssetEntry* model=nullptr; const HoLib::Archive* source=nullptr;
    auto search=[&](const HoLib::Archive& a){for(const auto& e:a.Assets) if(e.AssetType==(uint32_t)AssetType::Model && e.Name==name){model=&e;source=&a;return true;}return false;};
    if(!search(preferred)) for(auto& a:all) if(search(*a)) break;
    if(!model){r.error="Model record not found";return r;} r.id=model->AssetID;
    auto b=ReadAssetBytes(*source,*model); const AssetEntry* sk=nullptr; const HoLib::Archive* sa=nullptr;
    for(size_t o=0;o+8<=b.size();o+=4){sk=ref(all,at<uint64_t>(b,o),AssetType::SkeletonBlob,&sa);if(sk&&sa)break;}
    if(!sk||!sa){r.error="Skeleton reference missing";return r;}
    r.skeletonId=sk->AssetID;
    auto s=ReadAssetBytes(*sa,*sk); size_t n=at<uint16_t>(s,4),off=at<uint32_t>(s,0x20);
    if(!n||n>255||s.size()<60+n||off>s.size()||n*48>s.size()-off){r.error="Unsupported skeleton layout";return r;}
    for(size_t i=0;i<n;++i){Bone bone; int p=s[60+i];bone.parent=p==255?-1:p;
        if(p!=255&&p>=int(i)){r.error="Invalid hierarchy";r.bones.clear();return r;}
        for(int row=0;row<3;++row)for(int col=0;col<4;++col)bone.inverseBind[col][row]=at<float>(s,off+i*48+(row*4+col)*4);
        bool finite=true;for(int c=0;c<4;++c)for(int k=0;k<4;++k)finite &= std::isfinite(bone.inverseBind[c][k]);
        // Accept uniform positive scale as well as a rigid basis. Some NPCs
        // (Agent/Enforcer) use a 1.15396 root scale in their bind transforms.
        glm::mat3 basis(bone.inverseBind);float sx=glm::length(basis[0]),sy=glm::length(basis[1]),sz=glm::length(basis[2]);
        bool scaled=finite&&sx>.001f&&sx<1000.f&&std::abs(sy-sx)<.002f*sx&&std::abs(sz-sx)<.002f*sx;
        if(scaled){basis[0]/=sx;basis[1]/=sy;basis[2]/=sz;scaled=std::abs(glm::determinant(basis)-1.f)<.02f&&std::abs(glm::dot(basis[0],basis[1]))<.01f&&std::abs(glm::dot(basis[0],basis[2]))<.01f&&std::abs(glm::dot(basis[1],basis[2]))<.01f;}
        if(!scaled){r.error="Invalid inverse bind matrix";r.bones.clear();return r;}
        bone.global=glm::inverse(bone.inverseBind);bone.local=bone.parent<0?bone.global:r.bones[bone.parent].inverseBind*bone.global;r.bones.push_back(bone);
    }
    // These six skeletons were compared against Peter_Rig_Geo: same 58-bone
    // hierarchy and identical inverse bind transforms for the head/eye bones.
    // Use real eye-bone transforms from the first frame of RocketIdle only
    // as a default display pose; never modify inverse bind or animation keys.
    const std::set<uint64_t> peterSkeletons={0xf9270b2bd69e7af7ULL,0xd123dee6ed793df4ULL,0xfc12b950dd08f80fULL,0x9a04aac55583344bULL,0xe567bf3d2b372437ULL,0xccd4fe4f58aac100ULL};
    if(n==58 && peterSkeletons.count(sk->AssetID)) {
        bool hierarchy=true;for(int i=8;i<=17;++i)hierarchy &= r.bones[i].parent==6;
        if(hierarchy){for(auto& ar:all){bool found=false;for(auto& e:ar->Assets){
            if(e.AssetType!=(uint32_t)AssetType::ComboAnimBlob||e.Name!="PETER_RocketIdle")continue;
            auto anim=ComboAnimation::Decode(ReadAssetBytes(*ar,e));
            if(anim.frames.empty()||anim.frames[0].size()!=n+1)continue;
            for(auto& bone:r.bones)r.neutralEyeLocal.push_back(bone.local);
            for(int i=8;i<=17;++i){auto& x=anim.frames[0][i+1];r.neutralEyeLocal[i]=glm::translate(glm::mat4(1),x.translation)*glm::mat4_cast(x.rotation)*glm::scale(glm::mat4(1),x.scale);}
            found=true;break;}if(found)break;}}
    }
    if(n==58 && peterSkeletons.count(sk->AssetID) && !r.neutralEyeLocal.empty())for(int i=8;i<=17;++i)r.faceBones.push_back(i);
    // Brian has jaw, muzzle, ears and eye bones under the head (17).
    if(n==70 && Family(name)=="brian") {bool valid=r.bones[18].parent==17 && r.bones[19].parent==18 && r.bones[20].parent==18;for(int i=21;i<=35;++i)valid &= r.bones[i].parent==17;
        if(valid){for(int i=18;i<=35;++i)r.faceBones.push_back(i);
            for(auto& c:Catalog(all))if(c.name=="BRIAN_Idle"&&ApplyFaceSample(r,c,0))break;
        }
    }
    // Only aliases whose parent tables and inverse bind matrices were compared
    // against the source character on the original HO archives (tolerance 2e-6).
    // Do NOT infer compatibility from bone count alone.
    static const std::map<uint64_t,std::string> aliases={
        {0xbc673a562ddd7f2eULL,"mortgoldman"}, {0xcdca416d9eb65a16ULL,"amishcrossbow"},
        {0xaee38a42351fbf11ULL,"crippleautochair"}, {0x8dc405ff94959270ULL,"cripplecharger"},
        {0xab5c44c513911beaULL,"death"}, {0x9324d551208565caULL,"death"},
        {0x9a04e4e00ec35f9dULL,"fratboy01"}, {0xaa99e2a64bd3f7f1ULL,"herbert"},
        {0xc5f4a93b4f4a47c7ULL,"sororitygirl01"}, {0xc976d7243099dcc8ULL,"agent"}, {0x8a874eafb554fec3ULL,"enforcer"}
    };
    if(auto it=aliases.find(r.skeletonId);it!=aliases.end())r.animationAlias=it->second;
    struct FaceRule {uint64_t id; int count,head,first,last; const char* clip; float time;};
    // The following poses were compared by rendering the actual skinned meshes.
    // Only the facial subtree is sampled; bind matrices and original keys stay intact.
    static const FaceRule faceRules[]={
        {0xe838001fa0192eccULL,57,7,8,18,"MORTGOLDMAN_Idle",0},
        {0x8b60d36ac87fcb51ULL,57,7,8,18,"MORTGOLDMANNPC_TalkingOnPhone",10.f/30},
        {0xbc673a562ddd7f2eULL,57,7,8,18,"MORTGOLDMAN_Idle",0},
        {0xc0c5c6f4b4054436ULL,65,7,8,26,"QUAGMIRE_Idle",0},
        {0xb70a26f76a413c84ULL,47,7,8,16,"CARTERPEWTERSCHMIDT_Carter_Airport_Idle",0},
        {0x85cae4f05bc2bf95ULL,60,7,8,20,"HERBERT_idle",0},
        {0xaa99e2a64bd3f7f1ULL,60,7,8,20,"HERBERT_idle",0},
        {0xafc5f2118fed15ddULL,46,13,14,23,"CONSUELA_IdleVacuum",0},
        {0xdb7667f4827c6a35ULL,59,7,8,14,"EVILMONKEY_Idle",0}
    };
    for(auto& rule:faceRules)if(r.skeletonId==rule.id&&n==size_t(rule.count)){
        bool hierarchy=true;for(int i=rule.first;i<=rule.last;++i){int parent=r.bones[i].parent;while(parent>=0&&parent!=rule.head)parent=r.bones[parent].parent;hierarchy &= parent==rule.head;}
        if(hierarchy){for(int i=rule.first;i<=rule.last;++i)r.faceBones.push_back(i);
            // Locate one specific clip without cataloguing every archive on each selection.
            for(auto& ar:all){bool found=false;for(size_t i=0;i<ar->Assets.size();++i){auto& e=ar->Assets[i];if(e.AssetType!=(uint32_t)AssetType::ComboAnimBlob||e.Name!=rule.clip)continue;
                auto bytes=ReadAssetBytes(*ar,e);Clip c;c.name=e.Name;c.id=e.AssetID;c.archive=ar;c.index=i;c.channels=at<uint16_t>(bytes,0x38);c.duration=at<float>(bytes,0);c.valid=true;
                if(ApplyFaceSample(r,c,rule.time)){r.neutralFaceSource=c.name;found=true;break;}}
                if(found)break;}
        }
        break;
    }
    if(!withMeshes)return r;
    std::set<uint64_t> seen; std::ostringstream log;
    for(size_t o=0;o+8<=b.size();o+=4){uint64_t id=at<uint64_t>(b,o);const HoLib::Archive* a=nullptr;auto e=ref(all,id,AssetType::SkinGeometry,&a);if(!e||!a||!seen.insert(id).second)continue;
        MeshData m;m.name=e->Name+"_"+ToHexID(id);
        if(!SkeletalExporter::ParseSkinGeometry(all,*a,*e,m,log)||m.vertices.empty()||m.faces.empty()||m.normals.size()!=m.vertices.size()||m.uvs.size()!=m.vertices.size()||m.weights.size()!=m.vertices.size()||m.joints.size()!=m.vertices.size()){++r.skipped;continue;}
        bool ok=true;for(size_t i=0;i<m.vertices.size();++i){float sum=0;for(int k=0;k<4;++k){sum+=m.weights[i][k];ok &= m.joints[i][k]<n&&m.weights[i][k]>=0;}ok &= std::abs(sum-1)<1e-4f;auto u=m.uvs[i];ok &= std::isfinite(u.u)&&std::isfinite(u.v);auto v=m.normals[i];float l=glm::length(glm::vec3(v.x,v.y,v.z)); if(!std::isfinite(l)||l<1e-10f){ok=false;}else m.normals[i]={v.x/l,v.y/l,v.z/l};}
        if(!ok){++r.skipped;continue;}
        // Match winding to source normals, not viewer's disabled culling.
        std::vector<float> dots;for(auto f:m.faces){auto a=m.vertices[f.a],b=m.vertices[f.b],c=m.vertices[f.c],n=m.normals[f.a];dots.push_back(glm::dot(glm::cross(glm::vec3(b.x-a.x,b.y-a.y,b.z-a.z),glm::vec3(c.x-a.x,c.y-a.y,c.z-a.z)),glm::vec3(n.x,n.y,n.z)));}if(!dots.empty()){auto mid=dots.begin()+dots.size()/2;std::nth_element(dots.begin(),mid,dots.end());if(*mid<0)for(auto& f:m.faces)std::swap(f.b,f.c);}
        r.meshes.push_back(std::move(m));
    }
    if(r.meshes.empty())r.error="No supported weighted mesh parts";return r;
}
std::vector<glm::mat4> NeutralEyeGlobals(const Rig& rig){
    std::vector<glm::mat4> out;if(rig.neutralEyeLocal.size()!=rig.bones.size())return out;
    for(size_t i=0;i<rig.bones.size();++i){int p=rig.bones[i].parent;out.push_back(p<0?rig.neutralEyeLocal[i]:out[p]*rig.neutralEyeLocal[i]);}return out;
}
bool ApplyFaceSample(Rig& rig,const Clip& clip,float seconds){
    if(rig.faceBones.empty()||!Compatible(rig,clip))return false;
    auto anim=ComboAnimation::Load(clip);if(anim.frames.empty()||!std::isfinite(seconds))return false;
    size_t f=std::min(size_t(std::max(0.f,std::min(seconds,anim.duration))*anim.fps+.5f),anim.frames.size()-1);
    if(anim.frames[f].size()!=rig.bones.size()+1)return false;
    rig.neutralEyeLocal.clear();for(auto& b:rig.bones)rig.neutralEyeLocal.push_back(b.local);
    for(int i:rig.faceBones){auto& x=anim.frames[f][i+1];rig.neutralEyeLocal[i]=glm::translate(glm::mat4(1),x.translation)*glm::mat4_cast(x.rotation)*glm::scale(glm::mat4(1),x.scale);}return true;
}
std::vector<glm::mat4> OverlayFace(const Rig& rig,const std::vector<glm::mat4>& base,const Rig& face){
    if(face.neutralEyeLocal.size()!=rig.bones.size()||face.faceBones.empty())return base;
    if(base.empty())return NeutralEyeGlobals(face);if(base.size()!=rig.bones.size())return base;
    std::set<int> ids(face.faceBones.begin(),face.faceBones.end());std::vector<glm::mat4> out;
    for(size_t i=0;i<base.size();++i){int p=rig.bones[i].parent;glm::mat4 local=p<0?base[i]:glm::inverse(base[p])*base[i];if(ids.count(int(i)))local=face.neutralEyeLocal[i];out.push_back(p<0?local:out[p]*local);}return out;
}
void ApplyGaze(Rig& rig,float x,float y){for(auto& m:rig.meshes)if(IsPupilTexture(m))for(auto& uv:m.uvs)uv=GazeUV(m,uv,x,y);}
std::vector<Clip> Catalog(const Archives& all){std::vector<Clip> v;std::set<uint64_t> seen;
    for(auto& a:all)for(size_t i=0;i<a->Assets.size();++i){auto& e=a->Assets[i];if(e.AssetType!=(uint32_t)AssetType::ComboAnimBlob||!seen.insert(e.AssetID).second)continue;Clip c;c.name=e.Name;c.id=e.AssetID;c.archive=a;c.index=i;auto b=ReadAssetBytes(*a,e);c.duration=at<float>(b,0);c.fps=at<float>(b,4);c.intervals=at<uint32_t>(b,8);c.channels=at<uint16_t>(b,0x38);c.valid=b.size()>=12&&std::isfinite(c.duration)&&c.duration>=0&&c.duration<=3600&&std::isfinite(c.fps)&&c.fps>0&&c.fps<=240&&std::abs(c.duration*c.fps-c.intervals)<=1.01f;v.push_back(std::move(c));}
    std::sort(v.begin(),v.end(),[](auto& a,auto& b){return a.name<b.name;});return v;}
std::string Family(const std::string& name){std::string s=name;for(char& c:s)c=char(std::tolower((unsigned char)c));for(auto p:{"peter","lois","meg","chris","brian","stewie","adamwest","quagmire","cleveland","joe","bertram"})if(s.rfind(p,0)==0)return p;auto pos=s.find('_');return s.substr(0,pos);}
bool SaveRaw(const Clip& c,const std::string& path){if(!c.archive||c.index>=c.archive->Assets.size())return false;auto b=ReadAssetBytes(*c.archive,c.archive->Assets[c.index]);std::ofstream out(std::filesystem::u8path(path),std::ios::binary);out.write((const char*)b.data(),b.size());return bool(out)&&!b.empty();}
static std::string quote(const std::string& s){std::string q="\"";for(unsigned char c:s){if(c=='"'||c=='\\'){q+='\\';q+=c;}else if(c<32)q+=' ';else q+=c;}return q+'"';}
static std::string matrix(const glm::mat4& m){std::ostringstream s;s.imbue(std::locale::classic());s<<std::setprecision(9)<<"[";for(int c=0;c<4;++c)for(int r=0;r<4;++r){if(c||r)s<<",";s<<m[c][r];}s<<"]";return s.str();}
bool ExportMultiGLB(const Rig& rig,const std::string& path,std::string& status,const std::vector<NamedAnimation>& animations,bool rootMotion,int mouthFrame,int lidFrame,bool neutralEyes){
    if(rig.bones.empty()||rig.meshes.empty()){status=rig.error.empty()?"No rigged meshes":rig.error;return false;}
    for(const auto& entry:animations){const auto* animation=entry.animation;if(!animation||animation->frames.empty()||!std::isfinite(animation->fps)||animation->fps<=0){status="Invalid animation: "+entry.name;return false;}for(auto& f:animation->frames)if(f.size()!=rig.bones.size()+1){status="Incompatible animation: "+entry.name;return false;}}
    Bytes bin;std::vector<std::string> views,access,images,textures,materials,prims,nodes;std::map<uint64_t,int> texcache;
    auto align=[&](){while(bin.size()%4)bin.push_back(0);};
    auto view=[&](const void* p,size_t len,int target=0){align();std::ostringstream s;s<<"{\"buffer\":0,\"byteOffset\":"<<bin.size()<<",\"byteLength\":"<<len;if(target)s<<",\"target\":"<<target;s<<"}";views.push_back(s.str());const auto* b=(const uint8_t*)p;bin.insert(bin.end(),b,b+len);return views.size()-1;};
    auto acc=[&](const void* p,size_t bytes,size_t n,int ct,const char* type,int target=0,const std::string& extra=""){auto bv=view(p,bytes,target);std::ostringstream s;s<<"{\"bufferView\":"<<bv<<",\"componentType\":"<<ct<<",\"count\":"<<n<<",\"type\":"<<quote(type)<<extra<<"}";access.push_back(s.str());return access.size()-1;};
    std::vector<float> inv;std::ostringstream roots,joints;bool first=true;
    for(size_t i=0;i<rig.bones.size();++i){auto& b=rig.bones[i];const auto& local=(neutralEyes&&rig.neutralEyeLocal.size()==rig.bones.size())?rig.neutralEyeLocal[i]:b.local;for(int c=0;c<4;++c)for(int r=0;r<4;++r)inv.push_back(b.inverseBind[c][r]);std::ostringstream s;s<<"{\"name\":"<<quote(rig.anatomicalNames?RigTransfer::Label(rig,int(i)):([&](){std::ostringstream n;n<<"bone_"<<std::setw(3)<<std::setfill('0')<<i;return n.str();})());if(animations.empty())s<<",\"matrix\":"<<matrix(local);else {glm::mat3 basis(local);glm::vec3 scale(glm::length(basis[0]),glm::length(basis[1]),glm::length(basis[2]));bool nonunit=glm::any(glm::greaterThan(glm::abs(scale-glm::vec3(1)),glm::vec3(.0001f)));if(nonunit){for(int k=0;k<3;++k)if(scale[k]>.000001f)basis[k]/=scale[k];s<<std::setprecision(9)<<",\"scale\":["<<scale.x<<","<<scale.y<<","<<scale.z<<"]";}auto q=glm::normalize(glm::quat_cast(basis));s<<std::setprecision(9)<<",\"translation\":["<<local[3].x<<","<<local[3].y<<","<<local[3].z<<"],\"rotation\":["<<q.x<<","<<q.y<<","<<q.z<<","<<q.w<<"]";}bool child=false;for(size_t k=0;k<rig.bones.size();++k)if(rig.bones[k].parent==int(i)){s<<(child?",":",\"children\":[")<<k;child=true;}if(child)s<<"]";s<<"}";nodes.push_back(s.str());if(i)joints<<",";joints<<i;if(b.parent<0){if(!first)roots<<",";roots<<i;first=false;}}
    auto ibm=acc(inv.data(),inv.size()*4,rig.bones.size(),5126,"MAT4");
    for(auto& m:rig.meshes){size_t n=m.vertices.size();glm::vec3 lo(m.vertices[0].x,m.vertices[0].y,m.vertices[0].z),hi=lo;for(auto v:m.vertices){glm::vec3 p(v.x,v.y,v.z);lo=glm::min(lo,p);hi=glm::max(hi,p);}std::ostringstream bounds;bounds.imbue(std::locale::classic());bounds<<std::setprecision(9)<<",\"min\":["<<lo.x<<","<<lo.y<<","<<lo.z<<"],\"max\":["<<hi.x<<","<<hi.y<<","<<hi.z<<"]";
        auto pos=acc(m.vertices.data(),n*sizeof(Vec3),n,5126,"VEC3",34962,bounds.str());auto normal=acc(m.normals.data(),n*sizeof(Vec3),n,5126,"VEC3",34962);auto uvs=m.uvs;bool mouth=IsMouthAtlas(m),lids=IsLidAtlas(m);if(mouth||lids)for(auto& u:uvs)u.u=FaceU(m,u.u,mouthFrame,lidFrame);auto uv=acc(uvs.data(),n*sizeof(Vec2),n,5126,"VEC2",34962);auto j=acc(m.joints.data(),n*8,n,5123,"VEC4",34962);auto w=acc(m.weights.data(),n*16,n,5126,"VEC4",34962);auto idx=acc(m.faces.data(),m.faces.size()*sizeof(Face),m.faces.size()*3,5123,"SCALAR",34963);
        int tex=-1;bool alpha=false;if(!m.ddsTexture.empty()){auto raw=DdsToRawRgba(m.ddsTexture);for(size_t i=3;i<raw.pixels.size();i+=4)if(raw.pixels[i]<255){alpha=true;break;}auto it=texcache.find(m.textureAssetID);if(it!=texcache.end())tex=it->second;else{auto png=DdsToPng(m.ddsTexture);if(!png.empty()){auto bv=view(png.data(),png.size());images.push_back("{\"mimeType\":\"image/png\",\"bufferView\":"+std::to_string(bv)+"}");tex=int(textures.size());textures.push_back("{\"source\":"+std::to_string(images.size()-1)+"}");texcache[m.textureAssetID]=tex;}}}
        std::ostringstream mat;mat<<"{\"name\":"<<quote(rig.runtimeFaceUV&&mouth?"FGFACE_MOUTH_"+m.textureName+"_"+m.name:rig.runtimeFaceUV&&lids?"FGFACE_LID_"+m.textureName+"_"+m.name:rig.runtimeFaceUV&&IsPupilTexture(m)?"FGFACE_PUPIL_"+m.textureName+"_"+m.name:(mouth||lids)?m.textureName+"_"+m.name:m.name)<<",\"doubleSided\":true,\"pbrMetallicRoughness\":{\"metallicFactor\":0,\"roughnessFactor\":1";if(tex>=0)mat<<",\"baseColorTexture\":{\"index\":"<<tex<<"}";mat<<"}";if(tex>=0&&alpha)mat<<",\"alphaMode\":\"MASK\",\"alphaCutoff\":0.5";mat<<"}";materials.push_back(mat.str());
        std::ostringstream p;p<<"{\"attributes\":{\"POSITION\":"<<pos<<",\"NORMAL\":"<<normal<<",\"TEXCOORD_0\":"<<uv<<",\"JOINTS_0\":"<<j<<",\"WEIGHTS_0\":"<<w<<"},\"indices\":"<<idx<<",\"material\":"<<materials.size()-1<<"}";prims.push_back(p.str());
    }
    std::string animationJson;
    std::set<std::string> usedNames;
    for(const auto& entry:animations){const auto* animation=entry.animation;std::string clipName=entry.name.empty()?"Original animation":entry.name;std::string base=clipName;for(int suffix=2;!usedNames.insert(clipName).second;++suffix)clipName=base+"_"+std::to_string(suffix);size_t nf=animation->frames.size();std::vector<float> times;for(size_t f=0;f<nf;++f)times.push_back(float(f)/animation->fps);std::ostringstream range;range.imbue(std::locale::classic());range<<std::setprecision(9)<<",\"min\":[0],\"max\":["<<times.back()<<"]";auto input=acc(times.data(),nf*4,nf,5126,"SCALAR",0,range.str());std::ostringstream samplers,channels;size_t id=0;
      for(size_t i=0;i<rig.bones.size();++i){std::vector<float> rot,trans,scale;glm::quat prev(1,0,0,0);for(size_t f=0;f<nf;++f){auto x=animation->frames[f][i+1];if(f&&glm::dot(prev,x.rotation)<0)x.rotation=-x.rotation;prev=x.rotation;rot.insert(rot.end(),{x.rotation.x,x.rotation.y,x.rotation.z,x.rotation.w});if(i==0&&!rootMotion)x.translation=glm::vec3(rig.bones[0].local[3]);trans.insert(trans.end(),{x.translation.x,x.translation.y,x.translation.z});scale.insert(scale.end(),{x.scale.x,x.scale.y,x.scale.z});}
        auto addTrack=[&](const std::vector<float>& values,const char* type,const char* property){auto output=acc(values.data(),values.size()*4,nf,5126,type);if(id){samplers<<",";channels<<",";}samplers<<"{\"input\":"<<input<<",\"output\":"<<output<<",\"interpolation\":\"LINEAR\"}";channels<<"{\"sampler\":"<<id++<<",\"target\":{\"node\":"<<i<<",\"path\":"<<quote(property)<<"}}";};addTrack(rot,"VEC4","rotation");addTrack(trans,"VEC3","translation");addTrack(scale,"VEC3","scale");}
      if(!animationJson.empty())animationJson+=",";animationJson+="{\"name\":"+quote(clipName)+",\"samplers\":["+samplers.str()+"],\"channels\":["+channels.str()+"]}";
    }
    if(!animationJson.empty())animationJson=",\"animations\":["+animationJson+"]";
    if(!first)roots<<",";roots<<nodes.size();nodes.push_back("{\"name\":"+quote(rig.name)+",\"mesh\":0,\"skin\":0}");align();
    auto list=[](const std::vector<std::string>& v){std::string s="[";for(size_t i=0;i<v.size();++i){if(i)s+=",";s+=v[i];}return s+"]";};std::ostringstream json;json<<"{\"asset\":{\"version\":\"2.0\",\"generator\":\"Stewart Extended 0.6.4\"},\"scene\":0,\"scenes\":[{\"nodes\":["<<roots.str()<<"]}],\"nodes\":"<<list(nodes)<<",\"meshes\":[{\"primitives\":"<<list(prims)<<"}],\"skins\":[{\"joints\":["<<joints.str()<<"],\"inverseBindMatrices\":"<<ibm<<"}],\"materials\":"<<list(materials)<<",\"bufferViews\":"<<list(views)<<",\"accessors\":"<<list(access);if(!images.empty())json<<",\"images\":"<<list(images)<<",\"textures\":"<<list(textures);json<<animationJson<<",\"buffers\":[{\"byteLength\":"<<bin.size()<<"}]}";std::string js=json.str();while(js.size()%4)js+=' ';uint32_t header[]={0x46546c67,2,uint32_t(28+js.size()+bin.size()),uint32_t(js.size()),0x4e4f534a};uint32_t bh[]={uint32_t(bin.size()),0x004e4942};std::ofstream out(std::filesystem::u8path(path),std::ios::binary);out.write((char*)header,sizeof(header));out.write(js.data(),js.size());out.write((char*)bh,sizeof(bh));out.write((char*)bin.data(),bin.size());out.close();if(!out){status="Could not write GLB";return false;}status=std::string("GLB exported; clips: ")+std::to_string(animations.size())+"; skipped parts: "+std::to_string(rig.skipped);return true;
}
bool ExportGLB(const Rig& rig,const std::string& path,std::string& status,const ComboAnimation::Animation* animation,const std::string& clipName,bool rootMotion,int mouthFrame,int lidFrame,bool neutralEyes){
    std::vector<NamedAnimation> clips;if(animation)clips.push_back({clipName,animation});return ExportMultiGLB(rig,path,status,clips,rootMotion,mouthFrame,lidFrame,neutralEyes);
}
bool Compatible(const Rig& rig,const Clip& clip){
    if(rig.bones.empty()||!clip.valid||clip.channels!=rig.bones.size()+1)return false;
    auto family=Family(rig.name);auto name=clip.name;for(char& c:name)c=char(std::tolower((unsigned char)c));return (!family.empty()&&name.rfind(family+"_",0)==0)||(!rig.animationAlias.empty()&&name.rfind(rig.animationAlias+"_",0)==0);
}
void FilterParts(Rig& rig,const std::map<std::string,bool>& visibility){
    rig.meshes.erase(std::remove_if(rig.meshes.begin(),rig.meshes.end(),[&](const MeshData& m){auto it=visibility.find(m.name);return it!=visibility.end()&&!it->second;}),rig.meshes.end());
    if(rig.meshes.empty())rig.error="No visible mesh parts selected for export";
}
bool KnownProp(const MeshData& mesh){
    // Explicit, verified separate texture names. Do not remove chairs, glasses,
    // crutches, clothing, or mixed body meshes based on a vague substring.
    std::string t=mesh.textureName;for(char& c:t)c=char(std::tolower((unsigned char)c));
    static const std::set<std::string> props={"phone_prop_co","submachinegun_co","vacuum_prop_co","bodybag_prop_co"};
    return props.count(t)!=0;
}
bool ExportClipSet(const Rig& rig,const std::vector<Clip>& clips,const std::string& path,std::string& status,bool rootMotion,int mouthFrame,int lidFrame,bool neutralEyes){
    if(clips.empty()){status="No clips selected";return false;}
    std::vector<ComboAnimation::Animation> decoded;decoded.reserve(clips.size());std::vector<NamedAnimation> named;named.reserve(clips.size());
    for(const auto& c:clips){if(!Compatible(rig,c)){status="Incompatible clip: "+c.name;return false;}auto a=ComboAnimation::Load(c);if(a.frames.empty()){status="Decode failed: "+c.name+": "+a.error;return false;}decoded.push_back(std::move(a));named.push_back({c.name,&decoded.back()});}
    return ExportMultiGLB(rig,path,status,named,rootMotion,mouthFrame,lidFrame,neutralEyes);
}
}
