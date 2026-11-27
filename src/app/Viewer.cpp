/*
 * Stewart - Map Editor for Family Guy: Back to the Multiverse
 * Copyright (C) 2026 sakis720
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */
#include "glad.h"
#include <GLFW/glfw3.h>
#include "Viewer.hpp"
#include "DdsConverter.hpp"
#include "imgui.h"
#include <iostream>
#include <limits>
#include <cmath>
#include <cstddef>

namespace Viewer {

glm::mat4 Camera::GetViewMatrix() const {
    if (orbitMode) {
        float rYaw = glm::radians(yaw);
        float rPitch = glm::radians(pitch);
        glm::vec3 pos;
        pos.x = target.x + distance * cos(rPitch) * cos(rYaw);
        pos.y = target.y + distance * sin(rPitch);
        pos.z = target.z + distance * cos(rPitch) * sin(rYaw);
        return glm::lookAt(pos, target, glm::vec3(0, 1, 0));
    }
    return glm::lookAt(position, position + glm::vec3(cos(glm::radians(yaw)) * cos(glm::radians(pitch)), sin(glm::radians(pitch)), sin(glm::radians(yaw)) * cos(glm::radians(pitch))), glm::vec3(0, 1, 0));
}

glm::mat4 Camera::GetProjectionMatrix(float aspect) const {
    return glm::perspective(glm::radians(fov), aspect, 0.1f, 10000.0f);
}

MapViewer::MapViewer() {
    // Simple shader
    const char* vShader = "#version 130\n"
        "in vec3 pos; in vec2 uv; in vec3 nrm;\n"
        "out vec2 vUv; out vec3 vNrm;\n"
        "uniform mat4 mvp; \n"
        "void main() { vUv = uv; vNrm = nrm; gl_Position = mvp * vec4(pos, 1.0); }";
    const char* fShader = "#version 130\n"
        "in vec2 vUv; in vec3 vNrm;\n"
        "out vec4 color;\n"
        "uniform sampler2D tex; uniform bool hasTex;\n"
        "uniform vec3 tint; uniform bool characterMaterial;\n"
        "void main() {\n"
        "  vec3 light = normalize(vec3(0.5, 1.0, 0.3));\n"
        "  float d = max(dot(normalize(vNrm), light), 0.3);\n"
        "  if(hasTex) { vec4 t = texture(tex, vUv); if(characterMaterial && t.a < 0.5) discard; color = vec4(t.rgb * tint * (characterMaterial ? 0.85 + 0.15*d : d), 1.0); }\n"
        "  else color = vec4(tint * (characterMaterial ? 0.85 : 0.7) * d, 1.0);\n"
        "}";

    auto compile = [](GLenum type, const char* src) {
        uint32_t s = glCreateShader(type);
        glShaderSource(s, 1, &src, nullptr);
        glCompileShader(s);
        return s;
    };

    uint32_t vs = compile(GL_VERTEX_SHADER, vShader);
    uint32_t fs = compile(GL_FRAGMENT_SHADER, fShader);
    shaderProgram = glCreateProgram();
    glAttachShader(shaderProgram, vs);
    glAttachShader(shaderProgram, fs);
    using BindAttrib = void (APIENTRY *)(uint32_t, uint32_t, const char*);
    auto bindAttrib = reinterpret_cast<BindAttrib>(glP_Get("glBindAttribLocation"));
    bindAttrib(shaderProgram, 0, "pos"); bindAttrib(shaderProgram, 1, "uv"); bindAttrib(shaderProgram, 2, "nrm");
    glLinkProgram(shaderProgram);
    glDeleteShader(vs);
    glDeleteShader(fs);
}

MapViewer::~MapViewer() { Release(); }

void MapViewer::Release() {
    Clear();
    if (shaderProgram) { glDeleteProgram(shaderProgram); shaderProgram = 0; }
}

void MapViewer::Clear() {
    for (auto& gp : gpuGroups) {
        for (auto& m : gp.second) {
            glDeleteVertexArrays(1, &m.vao);
            glDeleteBuffers(1, &m.vbo);
            glDeleteBuffers(1, &m.ebo);
            if (m.textureId) glDeleteTextures(1, &m.textureId);
        }
    }
    gpuGroups.clear();
}

uint32_t MapViewer::LoadTexture(const std::vector<uint8_t>& ddsData) {
    if (ddsData.empty()) return 0;
    RawImage raw = DdsToRawRgba(ddsData);
    if (raw.pixels.empty()) return 0;

    uint32_t tid;
    glGenTextures(1, &tid);
    glBindTexture(GL_TEXTURE_2D, tid);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, raw.width, raw.height, 0, GL_RGBA, GL_UNSIGNED_BYTE, raw.pixels.data());
    glGenerateMipmap(GL_TEXTURE_2D);
    return tid;
}

void MapViewer::LoadMeshes(const std::map<std::string, std::vector<GeometryCommon::MeshData>>& groups) {
    Clear();
    for (auto& g : groups) {
        for (auto& m : g.second) {
            GpuMesh gm;
            gm.name = m.name;
            gm.indexCount = (uint32_t)m.faces.size() * 3;
            gm.hasValidTexture = m.hasValidTexture;
            gm.characterMaterial = m.characterMaterial;
            gm.tint = { m.tint[0], m.tint[1], m.tint[2] };
            gm.isSupported = m.isSupported;

            struct Vert { glm::vec3 p; glm::vec2 u; glm::vec3 n; };
            std::vector<Vert> verts(m.vertices.size());
            for (size_t i = 0; i < m.vertices.size(); i++) {
                verts[i].u = {0,0}; verts[i].n = {0,1,0};
                verts[i].p = { m.vertices[i].x, m.vertices[i].y, m.vertices[i].z };
                if (i < m.uvs.size()) verts[i].u = { GeometryCommon::IsMouthAtlas(m)?GeometryCommon::MouthU(m.uvs[i].u,0):m.uvs[i].u, m.uvs[i].v };
                if (i < m.normals.size()) verts[i].n = { m.normals[i].x, m.normals[i].y, m.normals[i].z };
            }

            glGenVertexArrays(1, &gm.vao);
            glBindVertexArray(gm.vao);

            glGenBuffers(1, &gm.vbo);
            glBindBuffer(GL_ARRAY_BUFFER, gm.vbo);
            glBufferData(GL_ARRAY_BUFFER, verts.size() * sizeof(Vert), verts.data(), GL_STATIC_DRAW);

            glGenBuffers(1, &gm.ebo);
            glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, gm.ebo);
            glBufferData(GL_ELEMENT_ARRAY_BUFFER, m.faces.size() * sizeof(GeometryCommon::Face), m.faces.data(), GL_STATIC_DRAW);

            glEnableVertexAttribArray(0); // pos
            glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vert), (void*)0);
            glEnableVertexAttribArray(1); // uv
            glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(Vert), (void*)offsetof(Vert, u));
            glEnableVertexAttribArray(2); // nrm
            glVertexAttribPointer(2, 3, GL_FLOAT, GL_FALSE, sizeof(Vert), (void*)offsetof(Vert, n));

            gm.textureId = LoadTexture(m.ddsTexture);
            gm.hasValidTexture = gm.textureId != 0;
            gpuGroups[g.first].push_back(gm);
        }
    }
}

bool MapViewer::UpdateSkinned(const std::string& group,const std::vector<GeometryCommon::MeshData>& meshes,const std::vector<glm::mat4>& skin,int mouthFrame,int lidFrame,float gazeX,float gazeY) {
    auto it=gpuGroups.find(group);if(it==gpuGroups.end()||it->second.size()!=meshes.size())return false;
    struct Vert { glm::vec3 p; glm::vec2 u; glm::vec3 n; };
    std::vector<glm::mat3> normals; for(auto& m:skin){glm::mat3 a(m);float d=glm::determinant(a);normals.push_back(std::abs(d)>1e-8f?glm::transpose(glm::inverse(a)):a);}
    for(auto& m:meshes){if(!skin.empty()){if(m.weights.size()!=m.vertices.size()||m.joints.size()!=m.vertices.size())return false;for(size_t j=0;j<m.vertices.size();++j)for(int k=0;k<4;++k)if(m.weights[j][k]>0&&m.joints[j][k]>=skin.size())return false;}}
    for(size_t m=0;m<meshes.size();++m){auto& src=meshes[m];bool mouth=GeometryCommon::IsMouthAtlas(src),lids=GeometryCommon::IsLidAtlas(src);std::vector<Vert> verts(src.vertices.size());for(size_t j=0;j<verts.size();++j){auto v=src.vertices[j];glm::vec3 p(v.x,v.y,v.z),n(0,1,0);if(j<src.normals.size()){auto a=src.normals[j];n={a.x,a.y,a.z};}verts[j].u={0,0};if(j<src.uvs.size()){auto uv=GeometryCommon::GazeUV(src,src.uvs[j],gazeX,gazeY);verts[j].u={mouth?GeometryCommon::MouthU(uv.u,mouthFrame):lids?GeometryCommon::MouthU(uv.u,lidFrame):uv.u,uv.v};}verts[j].p=p;verts[j].n=n;
       if(!skin.empty()){glm::vec3 a(0),b(0);float total=0;for(int k=0;k<4;++k){float w=src.weights[j][k];if(w<=0)continue;unsigned bone=src.joints[j][k];a+=glm::vec3(skin[bone]*glm::vec4(p,1))*w;b+=normals[bone]*n*w;total+=w;}if(total>0){verts[j].p=a/total;verts[j].n=glm::length(b)>1e-8f?glm::normalize(b):n;}}}
       glBindBuffer(GL_ARRAY_BUFFER,it->second[m].vbo);glBufferData(GL_ARRAY_BUFFER,verts.size()*sizeof(Vert),verts.data(),0x88E8);}
    glBindBuffer(GL_ARRAY_BUFFER,0);return true;
}

void MapViewer::Render(int width, int height, const std::map<std::string, bool>& groupVisibility, const std::map<std::string, bool>& meshVisibility) {
    if (width <= 0 || height <= 0) return;
    
    glUseProgram(shaderProgram);
    glm::mat4 view = camera.GetViewMatrix();
    glm::mat4 proj = camera.GetProjectionMatrix((float)width / height);
    
    int mvpLoc = glGetUniformLocation(shaderProgram, "mvp");
    int hasTexLoc = glGetUniformLocation(shaderProgram, "hasTex");
    int tintLoc = glGetUniformLocation(shaderProgram, "tint");
    int characterLoc = glGetUniformLocation(shaderProgram, "characterMaterial");
    using ActiveTexture = void (APIENTRY *)(GLenum);
    reinterpret_cast<ActiveTexture>(glP_Get("glActiveTexture"))(0x84C0); // GL_TEXTURE0
    glUniform1i(glGetUniformLocation(shaderProgram, "tex"), 0);

    glEnable(GL_DEPTH_TEST);
    for (auto& gp : gpuGroups) {
        auto it = groupVisibility.find(gp.first);
        if (it != groupVisibility.end() && !it->second) continue;

        for (auto& m : gp.second) {
            if (!m.isSupported) continue;
            if (showOnlyTextured && !m.hasValidTexture) continue;

            auto vit = meshVisibility.find(m.name);
            if (vit != meshVisibility.end() && !vit->second) continue;

            if (!showShadows) {
                // Skip meshes with "Shadow" or "ShadowCaster" in name (case-insensitive-ish)
                std::string lower = m.name;
                for(auto& c : lower) c = (char)tolower(c);
                if (lower.find("shadow") != std::string::npos || lower.find("shadowcaster") != std::string::npos)
                    continue;
            }

            glm::mat4 mvp = proj * view; // No model matrix yet
            glUniformMatrix4fv(mvpLoc, 1, GL_FALSE, &mvp[0][0]);
            
            if (m.textureId) {
                glUniform1i(hasTexLoc, 1);
                glBindTexture(GL_TEXTURE_2D, m.textureId);
            } else {
                glUniform1i(hasTexLoc, 0);
            }

            glUniform1i(characterLoc, m.characterMaterial ? 1 : 0);
            glUniform3fv(tintLoc, 1, &m.tint[0]);
            glBindVertexArray(m.vao);
            glDrawElements(GL_TRIANGLES, m.indexCount, GL_UNSIGNED_SHORT, 0);
        }
    }
}

void MapViewer::Fit(const std::map<std::string, std::vector<GeometryCommon::MeshData>>& groups,
                    const std::map<std::string, bool>& visibility, float aspect) {
    glm::vec3 lo(std::numeric_limits<float>::max()), hi(-std::numeric_limits<float>::max());
    bool found = false;
    for (const auto& g : groups) {
        auto it = visibility.find(g.first);
        if (it != visibility.end() && !it->second) continue;
        for (const auto& m : g.second) for (const auto& v : m.vertices) {
            glm::vec3 p(v.x,v.y,v.z);
            if (!std::isfinite(p.x)||!std::isfinite(p.y)||!std::isfinite(p.z)) continue;
            lo=glm::min(lo,p); hi=glm::max(hi,p); found=true;
        }
    }
    if (!found) return;
    camera.target=(lo+hi)*0.5f;
    float radius=glm::max(glm::length(hi-lo)*0.5f,0.01f);
    float halfY=glm::radians(camera.fov*0.5f);
    float halfX=std::atan(std::tan(halfY)*glm::max(aspect,0.1f));
    camera.distance=radius/std::sin(glm::min(halfX,halfY))*1.15f;
    camera.yaw=90.0f; camera.pitch=8.0f; camera.orbitMode=true;
}

void MapViewer::HandleOrbit(bool hovered, float deltaTime) {
    if (!hovered) return;
    auto& io=ImGui::GetIO();
    if (!camera.orbitMode) return;
    bool pan=ImGui::IsMouseDown(ImGuiMouseButton_Right) || (io.KeyShift && ImGui::IsMouseDown(ImGuiMouseButton_Middle));
    bool rotate=ImGui::IsMouseDown(ImGuiMouseButton_Left) || ImGui::IsMouseDown(ImGuiMouseButton_Middle);
    if (pan) {
        float y=glm::radians(camera.yaw), p=glm::radians(camera.pitch);
        glm::vec3 outward(std::cos(y)*std::cos(p),std::sin(p),std::sin(y)*std::cos(p));
        glm::vec3 right=glm::normalize(glm::cross(-outward,glm::vec3(0,1,0)));
        glm::vec3 up=glm::normalize(glm::cross(right,-outward));
        camera.target += (-right*io.MouseDelta.x+up*io.MouseDelta.y)*(camera.distance*0.002f);
    } else if (rotate) {
        camera.yaw -= io.MouseDelta.x*0.45f;
        camera.pitch = glm::clamp(camera.pitch+io.MouseDelta.y*0.45f,-85.0f,85.0f);
    }
    camera.distance=glm::clamp(camera.distance*std::exp(-io.MouseWheel*0.15f),0.15f,9000.0f);
    if (ImGui::IsKeyDown(ImGuiKey_LeftArrow)) camera.yaw -= 90*deltaTime;
    if (ImGui::IsKeyDown(ImGuiKey_RightArrow)) camera.yaw += 90*deltaTime;
    if (ImGui::IsKeyDown(ImGuiKey_UpArrow)) camera.pitch=glm::min(85.0f,camera.pitch+90*deltaTime);
    if (ImGui::IsKeyDown(ImGuiKey_DownArrow)) camera.pitch=glm::max(-85.0f,camera.pitch-90*deltaTime);
}

void MapViewer::HandleInput(float deltaTime) {
    ImGuiIO& io = ImGui::GetIO();
    float speed = movementSpeed * deltaTime;

    if (ImGui::IsKeyDown(ImGuiKey_LeftShift)) speed *= 3.0f;

    if (isFlyMode) {
        camera.yaw += io.MouseDelta.x * 0.15f;
        camera.pitch -= io.MouseDelta.y * 0.15f;
        if (camera.pitch > 89.0f) camera.pitch = 89.0f;
        if (camera.pitch < -89.0f) camera.pitch = -89.0f;
    }

    glm::vec3 forward = glm::normalize(glm::vec3(cos(glm::radians(camera.yaw)) * cos(glm::radians(camera.pitch)), 
                                                  sin(glm::radians(camera.pitch)), 
                                                  sin(glm::radians(camera.yaw)) * cos(glm::radians(camera.pitch))));
    glm::vec3 right = glm::normalize(glm::cross(forward, glm::vec3(0, 1, 0)));
    glm::vec3 up = glm::normalize(glm::cross(right, forward));

    if (camera.orbitMode) {
        // Panning the target
        glm::vec3 panForward = glm::normalize(glm::vec3(forward.x, 0, forward.z));
        if (ImGui::IsKeyDown(ImGuiKey_W)) camera.target += panForward * speed;
        if (ImGui::IsKeyDown(ImGuiKey_S)) camera.target -= panForward * speed;
        if (ImGui::IsKeyDown(ImGuiKey_A)) camera.target -= right * speed;
        if (ImGui::IsKeyDown(ImGuiKey_D)) camera.target += right * speed;
        if (ImGui::IsKeyDown(ImGuiKey_Q)) camera.target += glm::vec3(0, 1, 0) * speed;
        if (ImGui::IsKeyDown(ImGuiKey_E)) camera.target -= glm::vec3(0, 1, 0) * speed;
    } else {
        // Free look movement
        if (ImGui::IsKeyDown(ImGuiKey_W)) camera.position += forward * speed;
        if (ImGui::IsKeyDown(ImGuiKey_S)) camera.position -= forward * speed;
        if (ImGui::IsKeyDown(ImGuiKey_A)) camera.position -= right * speed;
        if (ImGui::IsKeyDown(ImGuiKey_D)) camera.position += right * speed;
        if (ImGui::IsKeyDown(ImGuiKey_Q)) camera.position += up * speed;
        if (ImGui::IsKeyDown(ImGuiKey_E)) camera.position -= up * speed;
    }
}

} // namespace Viewer
 
