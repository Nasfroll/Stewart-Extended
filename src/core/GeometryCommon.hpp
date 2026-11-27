/*
 * Stewart - Map Editor for Family Guy: Back to the Multiverse
 * Copyright (C) 2026 sakis720
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */
#pragma once
#include <string>
#include <array>
#include <vector>
#include <memory>
#include <cstdint>
#include <cstring>
#include <algorithm>
#include <ostream>
#include <cmath>
#include "HoLib.hpp"

namespace GeometryCommon {

struct Vec3 { float x, y, z; };
struct Vec2 { float u, v; };
struct Face  { uint16_t a, b, c; };

struct MeshData {
    std::vector<Vec3>    vertices;
    std::vector<std::array<uint16_t,4>> joints;
    std::vector<std::array<float,4>> weights;
    std::vector<Face>    faces;
    std::vector<Vec2>    uvs;
    std::vector<Vec3>    normals;
    std::vector<uint8_t> ddsTexture;
    uint64_t             textureAssetID = 0;
    bool                 hasValidTexture = false;
    bool                 characterMaterial = false;
    std::string          textureName;
    float                tint[3] = {1.0f, 1.0f, 1.0f};
    std::string          name;
    bool                 isSupported = true;
    std::string nodeGroup; // optional vehicle hierarchy; vertices stay in model coordinates
    Vec3 nodePivot{0,0,0};
};

// The five supported character families use a horizontal 16-cell mouth atlas.
inline bool IsMouthAtlas(const MeshData& m) {
    if(m.textureName.find("MouthShapes")==std::string::npos||m.ddsTexture.size()<128)return false;
    uint32_t h=0,w=0;std::memcpy(&h,m.ddsTexture.data()+12,4);std::memcpy(&w,m.ddsTexture.data()+16,4);
    return w==2048&&h==128;
}
// UVs are already normalized over the entire atlas. Preserve their original
// scale and inter-vertex continuity; repeat sampling handles crossing U=1.
inline float MouthU(float u,int frame){return u+std::clamp(frame,0,15)/16.f;}
// Peter has bone-driven eyes; a tiny mesh references Chris_Lids but is not his eye atlas.
inline bool IsLidAtlas(const MeshData& m) {
    if(m.name.rfind("Peter",0)==0||(m.name.rfind("Quagmire",0)==0&&m.vertices.size()==6)||m.textureName.find("_Lids_CO")==std::string::npos||m.ddsTexture.size()<128)return false;
    uint32_t h=0,w=0;std::memcpy(&h,m.ddsTexture.data()+12,4);std::memcpy(&w,m.ddsTexture.data()+16,4);
    return w==2048&&h==128;
}
inline bool IsPupilTexture(const MeshData& m) {
    if(m.textureName.find("_Pupil_CO")==std::string::npos||m.ddsTexture.size()<128)return false;
    uint32_t h=0,w=0;std::memcpy(&h,m.ddsTexture.data()+12,4);std::memcpy(&w,m.ddsTexture.data()+16,4);
    return w==128&&h==128;
}
inline Vec2 GazeUV(const MeshData& m,Vec2 uv,float x,float y){if(IsPupilTexture(m)){uv.u-=std::clamp(x,-1.f,1.f)*.15f;uv.v+=std::clamp(y,-1.f,1.f)*.15f;}return uv;}
// Deliberately discrete atlas frames: no interpolating unrelated expressions.
inline int BlinkFrame(float elapsed,int manual,float interval){if(interval<.3f||elapsed<0)return manual;float phase=std::fmod(elapsed,interval);return phase>=interval-.12f?15:manual;}
inline float FaceU(const MeshData& m,float u,int mouth,int lids){return IsMouthAtlas(m)?MouthU(u,mouth):IsLidAtlas(m)?MouthU(u,lids):u;}

inline float HalfToFloat(uint16_t h) {
    uint32_t sign     = (h >> 15) & 1;
    uint32_t exponent = (h >> 10) & 0x1F;
    uint32_t mantissa = h & 0x3FF;
    uint32_t f;
    if (exponent == 0) {
        if (mantissa == 0) { f = sign << 31; }
        else {
            exponent = 1;
            while (!(mantissa & 0x400)) { mantissa <<= 1; exponent--; }
            mantissa &= 0x3FF;
            f = (sign << 31) | ((exponent + 127 - 15) << 23) | (mantissa << 13);
        }
    } else if (exponent == 31) {
        f = (sign << 31) | 0x7F800000 | (mantissa << 13);
    } else {
        f = (sign << 31) | ((exponent + 127 - 15) << 23) | (mantissa << 13);
    }
    float result;
    std::memcpy(&result, &f, 4);
    return result;
}

inline std::string ToHexID(uint64_t id) {
    char buf[17];
    snprintf(buf, sizeof(buf), "%016llX", (unsigned long long)id);
    return std::string(buf);
}

std::vector<uint8_t> ReadAssetBytes(const HoLib::Archive& archive, const HoLib::AssetEntry& asset);
uint64_t ReadAddressLE(const std::vector<uint8_t>& buf, size_t offset);
std::vector<std::string> SplitBy(const std::string& s, char delim);
std::string BaseName(const std::string& name);

std::vector<Vec3> ParseVertices(const std::vector<uint8_t>& buf);
std::vector<Face> ParseFaces(const std::vector<uint8_t>& buf);
std::vector<Vec2> ParseUVs(const std::vector<uint8_t>& buf);
std::vector<Vec3> ParseNormals(const std::vector<uint8_t>& buf);

bool ResolveDDSTexture(
    const std::vector<std::shared_ptr<HoLib::Archive>>& archives,
    const std::vector<uint8_t>& sgData,
    const std::string& meshName,
    MeshData& out,
    std::ostream& log);

const HoLib::AssetEntry* FindRawBlobByID(const std::vector<std::shared_ptr<HoLib::Archive>>& archives, uint64_t targetID, const HoLib::Archive** outArchive = nullptr);
const HoLib::AssetEntry* FindAssetByIDAndType(const std::vector<std::shared_ptr<HoLib::Archive>>& archives, uint64_t targetID, uint32_t targetType, const HoLib::Archive** outArchive = nullptr);

} // namespace GeometryCommon
