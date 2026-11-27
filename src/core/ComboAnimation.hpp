// Stewart Extended v0.4 — GPL-3.0-or-later
#pragma once
#include "CharacterRig.hpp"
#include <glm/gtc/quaternion.hpp>
namespace ComboAnimation {
struct Transform {glm::quat rotation{1,0,0,0};glm::vec3 translation{0},scale{1};};
struct Animation {float fps=30,duration=0;std::vector<std::vector<Transform>> frames;std::string error;};
Animation Decode(const std::vector<uint8_t>& data);
Animation Load(const CharacterRig::Clip& clip);
// Tested mapping hypothesis: game slot 0 is extra; skeleton bone i uses slot i+1.
std::vector<glm::mat4> Pose(const CharacterRig::Rig& rig,const Animation& clip,float seconds,bool rootMotion);
}
