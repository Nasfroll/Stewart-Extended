/*
 * Stewart - Map Editor for Family Guy: Back to the Multiverse
 * Copyright (C) 2026 sakis720
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */
#include "ObjectExporter.hpp"
#include <cctype>
#include <set>

namespace ObjectExporter {

using namespace GeometryCommon;

bool ParseStaticGeometry(
    const std::vector<std::shared_ptr<HoLib::Archive>>& archives,
    const HoLib::Archive&    arch,
    const HoLib::AssetEntry& sgAsset,
    MeshData& out,
    std::ostream& log, bool propMode)
{
    auto sgData = ReadAssetBytes(arch, sgAsset);
    if (sgData.size() < 0x110) return false;

    auto fetchBlob = [&](uint64_t id) -> std::vector<uint8_t> {
        if (!id) return {};
        const HoLib::Archive*    a = nullptr;
        const HoLib::AssetEntry* e = FindRawBlobByID(archives, id, &a);
        return (e && a) ? ReadAssetBytes(*a, *e) : std::vector<uint8_t>{};
    };

    uint64_t facesID   = ReadAddressLE(sgData, 0x70);
    uint64_t vertsID   = ReadAddressLE(sgData, 0xE0);
    uint64_t uvsID     = ReadAddressLE(sgData, 0x100);
    uint64_t normalsID = ReadAddressLE(sgData, 0xF0);

    auto vertsBlob   = fetchBlob(vertsID);
    auto facesBlob   = fetchBlob(facesID);
    auto uvsBlob     = fetchBlob(uvsID);
    auto normalsBlob = fetchBlob(normalsID);

    if (vertsBlob.empty() || facesBlob.empty()) return false;
    
    out.vertices = ParseVertices(vertsBlob);
    out.faces    = ParseFaces(facesBlob);
    if (!uvsBlob.empty())     out.uvs     = ParseUVs(uvsBlob);
    if (!normalsBlob.empty()) out.normals  = ParseNormals(normalsBlob);
    
    if(propMode){
        if(vertsBlob.size()%12 || facesBlob.size()%6) return false;
        size_t n=out.vertices.size();if(!n||n>65536)return false;
        for(auto p:out.vertices)if(!std::isfinite(p.x)||!std::isfinite(p.y)||!std::isfinite(p.z))return false;
        for(auto f:out.faces)if(f.a>=n||f.b>=n||f.c>=n)return false;
        out.uvs.clear();out.normals.clear();
        if(uvsBlob.size()==n*4||uvsBlob.size()==n*8){size_t stride=uvsBlob.size()/n;for(size_t i=0;i<n;++i){uint16_t u,v;std::memcpy(&u,uvsBlob.data()+i*stride,2);std::memcpy(&v,uvsBlob.data()+i*stride+2,2);float x=HalfToFloat(u),y=HalfToFloat(v);if(!std::isfinite(x)||!std::isfinite(y)){out.uvs.clear();break;}out.uvs.push_back({x,y});}}
        if(normalsBlob.size()==n*8||normalsBlob.size()==n*12){size_t stride=normalsBlob.size()/n;for(size_t i=0;i<n;++i){int16_t q[3];std::memcpy(q,normalsBlob.data()+i*stride,6);float len=std::sqrt(float(q[0])*q[0]+float(q[1])*q[1]+float(q[2])*q[2]);if(len<.01f){out.normals.clear();break;}out.normals.push_back({q[0]/len,q[1]/len,q[2]/len});}}
        if(out.normals.size()==n){std::vector<float> dots;for(auto f:out.faces){auto a=out.vertices[f.a],b=out.vertices[f.b],c=out.vertices[f.c],v=out.normals[f.a];float x=b.x-a.x,y=b.y-a.y,z=b.z-a.z,u=c.x-a.x,w=c.y-a.y,t=c.z-a.z;float d=(y*t-z*w)*v.x+(z*u-x*t)*v.y+(x*w-y*u)*v.z;if(std::abs(d)>1e-10f)dots.push_back(d);}if(!dots.empty()){auto mid=dots.begin()+dots.size()/2;std::nth_element(dots.begin(),mid,dots.end());if(*mid<0)for(auto& f:out.faces)std::swap(f.b,f.c);}}
    }
    ResolveDDSTexture(archives, sgData, out.name, out, log);

    if(propMode){
        const HoLib::Archive* ma=nullptr;
        auto mat=FindAssetByIDAndType(archives,ReadAddressLE(sgData,0x38),(uint32_t)HoLib::AssetType::Material,&ma);
        if(mat&&ma){auto md=ReadAssetBytes(*ma,*mat);struct Candidate{const HoLib::AssetEntry* e;const HoLib::Archive* a;int score;};std::vector<Candidate> cs;std::set<uint64_t> seen;
            for(size_t i=0;i+8<=md.size();i+=4){const HoLib::Archive* ta=nullptr;auto id=ReadAddressLE(md,i);if(!id)continue;auto t=FindAssetByIDAndType(archives,id,(uint32_t)HoLib::AssetType::Texture,&ta);if(!t||!ta||!seen.insert(id).second)continue;std::string name=t->Name;for(auto& c:name)c=char(std::tolower((unsigned char)c));int score=id==out.textureAssetID?2:10;if(name.find("_co")!=std::string::npos||name.find("diffuse")!=std::string::npos)score=0;if(name.find("normal")!=std::string::npos||name.find("_nm")!=std::string::npos||name.find("cube")!=std::string::npos||name.find("spec")!=std::string::npos)score+=50;cs.push_back({t,ta,score});}
            std::stable_sort(cs.begin(),cs.end(),[](auto& a,auto& b){return a.score<b.score;});
            for(auto& c:cs){auto td=ReadAssetBytes(*c.a,*c.e);auto dds=fetchBlob(ReadAddressLE(td,0));if(dds.size()<128||std::memcmp(dds.data(),"DDS ",4))continue;out.textureName=c.e->Name;out.textureAssetID=c.e->AssetID;out.ddsTexture=std::move(dds);out.hasValidTexture=true;break;}}
        if(out.ddsTexture.size()<128||out.uvs.size()!=out.vertices.size()){out.ddsTexture.clear();out.hasValidTexture=false;out.textureAssetID=0;}
        for(auto& x:out.tint)if(!std::isfinite(x)||x<0||x>1)x=1;
        if(!out.hasValidTexture){out.tint[0]=out.tint[1]=out.tint[2]=.75f;}
        else out.tint[0]=out.tint[1]=out.tint[2]=1.f;
    }

    return !out.vertices.empty() && !out.faces.empty();
}

std::string GroupKeyFromName(const std::string& assetName)
{
    std::string base = BaseName(assetName);
    size_t pos = base.find("_BSP_");
    if (pos != std::string::npos) {
        std::string sub = base.substr(pos + 5);
        auto dot = sub.find('.');
        if (dot != std::string::npos) sub = sub.substr(0, dot);
        return sub;
    }
    auto parts = SplitBy(base, '_');
    if (parts.size() >= 3) {
        std::string sub = parts[2];
        auto dot = sub.find('.');
        if (dot != std::string::npos) sub = sub.substr(0, dot);
        return sub;
    }
    if (parts.size() >= 2) return parts[1];
    return "default";
}

std::string ObjectNameFromName(const std::string& assetName)
{
    std::string base = BaseName(assetName);
    auto parts = SplitBy(base, '_');
    if (parts.size() <= 2) return base;
    std::string result;
    for (size_t i = 2; i < parts.size(); i++) {
        if (i > 2) result += '_';
        result += parts[i];
    }
    return result;
}

} // namespace ObjectExporter
