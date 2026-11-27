/*
 * Stewart - Map Editor for Family Guy: Back to the Multiverse
 * Copyright (C) 2026 sakis720
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */
#include "SkeletalExporter.hpp"
#include <cmath>
#include <cctype>
#include "DdsConverter.hpp"

namespace SkeletalExporter {

using namespace GeometryCommon;

bool ParseSkinGeometry(
    const std::vector<std::shared_ptr<HoLib::Archive>>& archives,
    const HoLib::Archive&    arch,
    const HoLib::AssetEntry& skinAsset,
    MeshData& out,
    std::ostream& log)
{
    auto skinData = ReadAssetBytes(arch, skinAsset);
    if (skinData.size() < 0x140) return false;

    auto fetchBlob = [&](uint64_t id) -> std::vector<uint8_t> {
        if (!id) return {};
        const HoLib::Archive*    a = nullptr;
        const HoLib::AssetEntry* e = FindRawBlobByID(archives, id, &a);
        return (e && a) ? ReadAssetBytes(*a, *e) : std::vector<uint8_t>{};
    };

    uint64_t facesID   = ReadAddressLE(skinData, 0x70);
    uint64_t vertsID   = ReadAddressLE(skinData, 0x110);
    uint64_t uvsID     = ReadAddressLE(skinData, 0x130);

    auto vertsBlob   = fetchBlob(vertsID);
    auto facesBlob   = fetchBlob(facesID);
    auto uvsBlob     = fetchBlob(uvsID);

    if (vertsBlob.empty() || facesBlob.empty()) return false;
    
    // Extended: PC character buffers group vertices by number of influences.
    // This viewer path exports the bind-pose geometry only. Use character_tools
    // for GLB with skeleton and weights.
    auto u16 = [&](size_t o) { uint16_t v=0; std::memcpy(&v,skinData.data()+o,2); return v; };
    auto u32 = [&](size_t o) { uint32_t v=0; std::memcpy(&v,skinData.data()+o,4); return v; };
    size_t n=u16(0x54), k=skinData[0x83], table=u32(0xc4);
    if (!n || k<1 || k>4 || table>skinData.size() || k*4>skinData.size()-table) return false;
    size_t total=0, extra=0;
    for(size_t i=0;i<k;++i) {
        size_t c=u16(table+4*i), t=u16(table+4*i+2);
        if(t<1 || t>4) return false;
        total+=c; if(t>1) extra+=4*c;
    }
    if(total!=n || vertsBlob.size()<extra || (vertsBlob.size()-extra)%n) return false;
    size_t base=(vertsBlob.size()-extra)/n;
    const bool compact=base==16;
    if(base!=28 && base!=44 && !compact) return false;
    auto normalBlob=compact?fetchBlob(ReadAddressLE(skinData,0x120)):std::vector<uint8_t>{};
    if(compact && normalBlob.size()!=n*8)return false;
    out.vertices.reserve(n); out.normals.reserve(n);
    size_t pos=0;
    for(size_t i=0;i<k;++i) {
        size_t c=u16(table+4*i), t=u16(table+4*i+2), stride=base+(t>1?4:0);
        for(size_t j=0;j<c;++j,pos+=stride) {
            Vec3 p, normal;
            std::memcpy(&p,vertsBlob.data()+pos,12);
            if(compact){int16_t packed[3];std::memcpy(packed,normalBlob.data()+out.vertices.size()*8,6);normal={packed[0]/32767.f,packed[1]/32767.f,packed[2]/32767.f};}else std::memcpy(&normal,vertsBlob.data()+pos+12,12);
            if(!std::isfinite(p.x)||!std::isfinite(p.y)||!std::isfinite(p.z)) return false;
            out.vertices.push_back(p); out.normals.push_back(normal);
            std::array<uint16_t,4> joints{}; std::array<float,4> weights{};
            if(compact && t==1){uint32_t bone;std::memcpy(&bone,vertsBlob.data()+pos+12,4);if(bone>255)return false;joints[0]=uint16_t(bone);weights[0]=1.f;}
            else if(t==1) { uint16_t packed; std::memcpy(&packed,vertsBlob.data()+pos+base-4,2); joints[0]=packed/48; weights[0]=packed%48 ? -1.f : 1.f; }
            else for(size_t h=0;h<t;++h) { joints[h]=vertsBlob[pos+base+h]; weights[h]=vertsBlob[pos+base-4+h]/255.f; }
            out.joints.push_back(joints); out.weights.push_back(weights);
        }
    }
    if(facesBlob.size()%6) return false;
    out.faces=ParseFaces(facesBlob);
    for(auto f:out.faces) if(f.a>=n || f.b>=n || f.c>=n) return false;
    if(uvsBlob.size()==n*4 || uvsBlob.size()==n*8) {
        size_t stride=uvsBlob.size()/n;
        for(size_t i=0;i<n;++i) {
            uint16_t u,v; std::memcpy(&u,uvsBlob.data()+i*stride,2); std::memcpy(&v,uvsBlob.data()+i*stride+2,2);
            out.uvs.push_back({HalfToFloat(u),HalfToFloat(v)});
        }
    }

    // Character materials have variable layouts. Resolve actual texture asset references,
    // preferring diffuse (_CO) textures over other material channels.
    const HoLib::Archive* matArch = nullptr;
    const auto* mat = FindAssetByIDAndType(archives, ReadAddressLE(skinData, 0x38),
        (uint32_t)HoLib::AssetType::Material, &matArch);
    if (mat && matArch) {
        auto data = ReadAssetBytes(*matArch, *mat);
        struct Candidate { const HoLib::AssetEntry* tex; const HoLib::Archive* arch; int score; };
        std::vector<Candidate> candidates;
        for (size_t offset = 0; offset + 8 <= data.size(); offset += 4) {
            uint64_t id = ReadAddressLE(data, offset);
            if (!id) continue;
            const HoLib::Archive* ta = nullptr;
            const auto* tex = FindAssetByIDAndType(archives, id, (uint32_t)HoLib::AssetType::Texture, &ta);
            if (!tex || !ta) continue;
            if (std::any_of(candidates.begin(), candidates.end(), [&](const Candidate& c){return c.tex->AssetID == id;})) continue;
            std::string name = tex->Name;
            for (auto& c : name) c = (char)std::tolower((unsigned char)c);
            int score = (name.size() >= 3 && name.substr(name.size()-3) == "_co") ? 0 : 10;
            if (name.find("cube") != std::string::npos) score += 20;
            candidates.push_back({tex, ta, score});
        }
        std::stable_sort(candidates.begin(), candidates.end(), [](const Candidate& a, const Candidate& b){return a.score < b.score;});
        for (const auto& c : candidates) {
            auto td = ReadAssetBytes(*c.arch, *c.tex);
            auto dds = fetchBlob(ReadAddressLE(td, 0));
            if (dds.size() < 128 || std::memcmp(dds.data(), "DDS ", 4) != 0) continue;
            if (DdsToRawRgba(dds).pixels.empty()) continue;
            out.ddsTexture = std::move(dds);
            out.textureAssetID = c.tex->AssetID;
            out.hasValidTexture = true;
            out.textureName = c.tex->Name;
            out.tint[0] = out.tint[1] = out.tint[2] = 1.0f;
            break;
        }
    }
    out.characterMaterial = true;
    if (log) log << out.name << ": " << (out.hasValidTexture ? out.textureName : "NO TEXTURE") << '\n';
    return !out.vertices.empty() && !out.faces.empty();
}

} // namespace SkeletalExporter
