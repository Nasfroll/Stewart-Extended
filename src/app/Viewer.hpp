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
#include <vector>
#include <string>
#include <memory>
#include <map>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include "glad.h"
#include "GeometryCommon.hpp"

namespace Viewer {

struct GpuMesh {
    uint32_t vao = 0, vbo = 0, ebo = 0;
    uint32_t textureId = 0;
    uint32_t indexCount = 0;
    bool hasValidTexture = false;
    bool characterMaterial = false;
    glm::vec3 tint = {1.0f, 1.0f, 1.0f};
    std::string name;
    bool isSupported = true;
};

struct Camera {
    glm::vec3 position = {0, 5, 10};
    glm::vec3 target = {0, 0, 0};
    float fov = 45.0f;
    float yaw = -90.0f;
    float pitch = 0.0f;
    float distance = 10.0f;
    bool orbitMode = true;

    glm::mat4 GetViewMatrix() const;
    glm::mat4 GetProjectionMatrix(float aspect) const;
};

class MapViewer {
public:
    MapViewer();
    ~MapViewer();
    void Release();

    void LoadMeshes(const std::map<std::string, std::vector<GeometryCommon::MeshData>>& groups);
    bool UpdateSkinned(const std::string& group, const std::vector<GeometryCommon::MeshData>& meshes, const std::vector<glm::mat4>& skin,int mouthFrame=0,int lidFrame=0,float gazeX=0,float gazeY=0);
    void Render(int width, int height, const std::map<std::string, bool>& groupVisibility, const std::map<std::string, bool>& meshVisibility = {});
    void HandleInput(float deltaTime);
    void Fit(const std::map<std::string, std::vector<GeometryCommon::MeshData>>& groups, const std::map<std::string, bool>& visibility, float aspect);
    void HandleOrbit(bool hovered, float deltaTime);

    bool showShadows = false;
    bool showOnlyTextured = false;
    bool isFlyMode = false;
    float movementSpeed = 50.0f;
    Camera& GetCamera() { return camera; }

protected:
    void Clear();
    uint32_t LoadTexture(const std::vector<uint8_t>& ddsData);

    std::map<std::string, std::vector<GpuMesh>> gpuGroups;
    Camera camera;
    uint32_t shaderProgram = 0;
};

} // namespace Viewer
