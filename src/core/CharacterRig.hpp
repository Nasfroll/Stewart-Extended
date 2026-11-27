// Stewart Extended v0.3. GPL-3.0-or-later.
#pragma once
#include "GeometryCommon.hpp"
#include <glm/glm.hpp>
namespace ComboAnimation {struct Animation;}
namespace CharacterRig {
using Archives=std::vector<std::shared_ptr<HoLib::Archive>>;
struct Bone { int parent=-1; glm::mat4 inverseBind{1}, global{1}, local{1}; };
struct Rig { std::string name; uint64_t id=0; uint64_t skeletonId=0; std::string animationAlias; std::string neutralFaceSource; std::vector<Bone> bones; std::vector<glm::mat4> neutralEyeLocal; std::vector<int> faceBones; std::vector<GeometryCommon::MeshData> meshes; std::string error; size_t skipped=0; bool runtimeFaceUV=false; bool anatomicalNames=false; };
struct Clip { std::string name; uint64_t id=0; uint64_t skeletonId=0; std::string animationAlias; std::string neutralFaceSource; std::shared_ptr<HoLib::Archive> archive; size_t index=0; float duration=0, fps=0; uint32_t intervals=0; uint16_t channels=0; bool valid=false; };
Rig Load(const Archives& archives, const HoLib::Archive& preferred, const std::string& name, bool meshes=false);
std::vector<Clip> Catalog(const Archives& archives);
std::vector<glm::mat4> NeutralEyeGlobals(const Rig& rig);
// Apply only verified head/face bone channels, leaving the body unchanged.
bool ApplyFaceSample(Rig& rig,const Clip& clip,float seconds);
std::vector<glm::mat4> OverlayFace(const Rig& rig,const std::vector<glm::mat4>& base,const Rig& face);
void ApplyGaze(Rig& rig,float x,float y);
bool SaveRaw(const Clip& clip, const std::string& path);
bool ExportGLB(const Rig& rig, const std::string& path, std::string& status, const ComboAnimation::Animation* animation=nullptr, const std::string& clipName="", bool rootMotion=true, int mouthFrame=0,int lidFrame=0,bool neutralEyes=true);
struct NamedAnimation { std::string name; const ComboAnimation::Animation* animation=nullptr; };
bool ExportMultiGLB(const Rig& rig, const std::string& path, std::string& status, const std::vector<NamedAnimation>& animations, bool rootMotion=true, int mouthFrame=0,int lidFrame=0,bool neutralEyes=true);
bool Compatible(const Rig& rig,const Clip& clip);
// Export only visible original mesh parts; never alter skeleton/animation data.
void FilterParts(Rig& rig,const std::map<std::string,bool>& visibility);
bool KnownProp(const GeometryCommon::MeshData& mesh);
bool ExportClipSet(const Rig& rig,const std::vector<Clip>& clips,const std::string& path,std::string& status,bool rootMotion=true, int mouthFrame=0,int lidFrame=0,bool neutralEyes=true);
std::string Family(const std::string& model);
}
