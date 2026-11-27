/*
 * Stewart - Map Editor for Family Guy: Back to the Multiverse
 * Copyright (C) 2026 sakis720
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */
#include <iostream>
#include <algorithm>
#include <vector>
#include <string>
#include <fstream>
#include <filesystem>
#include <iomanip>
#include <sstream>
#include <map>
#include <cctype>

#include "glad.h"
#include <GLFW/glfw3.h>
#ifdef _WIN32
#define GLFW_EXPOSE_NATIVE_WIN32
#include <GLFW/glfw3native.h>
#endif
#include "imgui.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_opengl3.h"
#include "portable-file-dialogs.h"
#include "resource.h"

#include "HoLib.hpp"
#include "GeometryCommon.hpp"
#include "ObjectExporter.hpp"
#include "PropLibrary.hpp"
#include "SkeletalExporter.hpp"
#include "MapExporter.hpp"
#include "Viewer.hpp"
#include "CharacterRig.hpp"
#include "ComboAnimation.hpp"
#include "FacePreset.hpp"
#include "LipSync.hpp"
#include "RigTransfer.hpp"
#include <cmath>
#include <cmath>
#include <set>

namespace fs = std::filesystem;
using namespace GeometryCommon;

static void glfw_error_callback(int error, const char* description) {
    std::cerr << "GLFW Error " << error << ": " << description << std::endl;
}

int main(int, char**) {
    glfwSetErrorCallback(glfw_error_callback);
    if (!glfwInit()) return 1;

    const char* glsl_version = "#version 130";
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 0);

    GLFWwindow* window = glfwCreateWindow(1280, 720, "Stewart Extended v0.7.3 Vehicle Integration", NULL, NULL);
    if (window == NULL) return 1;
    glfwMakeContextCurrent(window);
    glfwSwapInterval(1);

#ifdef _WIN32
    HWND hwnd = glfwGetWin32Window(window);
    HICON hIcon = LoadIcon(GetModuleHandle(NULL), MAKEINTRESOURCE(IDI_ICON1));
    if (hIcon) {
        SendMessage(hwnd, WM_SETICON, ICON_SMALL, (LPARAM)hIcon);
        SendMessage(hwnd, WM_SETICON, ICON_BIG, (LPARAM)hIcon);
    }
#endif

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    io.IniFilename = nullptr; // Disable imgui.ini generation
    ImGui::StyleColorsDark();

    ImGui_ImplGlfw_InitForOpenGL(window, true);
    ImGui_ImplOpenGL3_Init(glsl_version);

    // App state
    struct ArchiveInfo {
        std::shared_ptr<HoLib::Archive> arch;
        bool isLoaded = false;
    };
    std::vector<ArchiveInfo> archiveInfos;
    std::map<std::string, std::vector<MeshData>> mapGroups;
    std::map<std::string, bool> groupVisibility;
    
    std::map<std::string, std::vector<MeshData>> skeletalModels;
    std::map<std::string, bool> skeletalVisibility;

    std::map<std::string, std::vector<MeshData>> objectModels;
    std::map<std::string, bool> objectVisibility;
    std::vector<PropLibrary::Item> propCatalog;
    int propSelection=-1, propCategory=0;
    char propSearch[128]{};

    Viewer::MapViewer viewer;
    Viewer::MapViewer skeletalViewer;
    Viewer::MapViewer objectViewer;

    CharacterRig::Rig currentRig;
    std::vector<CharacterRig::Clip> clips;
    std::string rigKey;
    int rigArchive=-1, selectedClip=-1, selectedBone=-1;
    bool showBones=false, showBoneNumbers=false, onlyFamily=true;
    ComboAnimation::Animation motion;
    float motionTime=0, motionSpeed=1;bool motionPlaying=false,motionLoop=true,rootMotion=true,poseDirty=false;
    std::vector<glm::mat4> animatedGlobals;
    std::string motionStatus;
    std::set<int> exportSelection;
    int mouthFrame=0,lidFrame=0;bool neutralEyes=true;
    bool autoBlink=false,faceOverride=false;float blinkInterval=3.5f,blinkElapsed=0,gazeX=0,gazeY=0,faceTime=0;int lastBlink=-1,faceClip=-1;
    CharacterRig::Rig faceSample;
    std::map<int,glm::vec3> faceEdits;int editBone=-1;bool runtimeUV=false;
    LipSync::Audio lipAudio; LipSync::Player lipPlayer; LipSync::Track lipTrack; LipSync::RhubarbJob rhubarbJob; std::string rhubarbExe; bool rhubarbEnglish=false;
    auto lipMapping=LipSync::DefaultMapping(); std::string lipPath,lipStatus;
    float lipSensitivity=1.f,lipPosition=0.f,lipOffset=0.f; bool lipPlaying=false,lipPreview=false;
    int lastLip=-1,lipSelected=-1;
    bool anatomicalNames=false, transferRoot=false; CharacterRig::Rig transferSource;
    ComboAnimation::Animation layerBase; uint64_t layerRig=0; float layerWeight=1.f;
    std::string generatedName; char transferSearch[128]{};
    RigTransfer::Speech boneSpeech; float speechGain=1.f;
    auto stopLip=[&](){lipPlayer.Stop();lipPlaying=false;lipPreview=false;lipPosition=0;lastLip=-1;poseDirty=true;};
    auto pauseLip=[&](){if(lipPlaying){lipPosition=float(lipPlayer.Position());lipPlayer.Stop();lipPlaying=false;}poseDirty=true;};
    auto playLip=[&](){if(lipPosition>=lipTrack.duration)lipPosition=0;lipPlaying=lipPlayer.Start(lipAudio,lipPosition,lipStatus);lipPreview=lipPlaying;if(lipPlaying)lipStatus="Playing audio";poseDirty=true;};
    auto editedFace=[&](){return FacePreset::Apply(faceSample.id==currentRig.id&&faceOverride?faceSample:currentRig,faceEdits);};
    auto captureSpeech=[&](){auto f=RigTransfer::Rest(currentRig);if(RigTransfer::Valid(motion,currentRig))f=RigTransfer::At(motion,motionTime);if(faceOverride||!faceEdits.empty()){auto edited=editedFace();if(edited.neutralEyeLocal.size()==currentRig.bones.size()){for(int i:currentRig.faceBones)if(faceOverride||faceEdits.count(i))f[i+1]=RigTransfer::FromMatrix(edited.neutralEyeLocal[i]);}}return f;};
    std::map<std::string,bool> partVisibility;
    bool exportVisibleOnly=true;
    auto resetFace=[&](){stopLip();boneSpeech={};layerBase={};layerRig=0;generatedName.clear();autoBlink=false;faceOverride=false;blinkElapsed=0;lastBlink=-1;gazeX=gazeY=faceTime=0;faceClip=-1;faceSample={};faceEdits.clear();editBone=-1;};
    auto prepareFaceExport=[&](CharacterRig::Rig& r){r.runtimeFaceUV=runtimeUV;r.anatomicalNames=anatomicalNames;if(!runtimeUV)CharacterRig::ApplyGaze(r,gazeX,gazeY);if((faceOverride||!faceEdits.empty())&&currentRig.id==r.id)r.neutralEyeLocal=editedFace().neutralEyeLocal;if(exportVisibleOnly&&r.id==currentRig.id)CharacterRig::FilterParts(r,partVisibility);};
    auto stopMotion=[&](){if(!rigKey.empty()&&skeletalModels.count(rigKey))skeletalViewer.UpdateSkinned(rigKey,skeletalModels.at(rigKey),{},mouthFrame,lidFrame);motion={};motionTime=0;motionPlaying=false;poseDirty=true;animatedGlobals.clear();motionStatus.clear();generatedName.clear();};
    char clipSearch[128]{};
    char npcSearch[128]{};
    std::vector<std::pair<std::string,int>> npcIndex;
    auto lowerName=[](std::string value){for(char& c:value)c=char(std::tolower((unsigned char)c));return value;};
    auto allArchives = [&](){ CharacterRig::Archives all; for(auto& a:archiveInfos) all.push_back(a.arch); return all; };
    int activeTab = 0;
    int selectedArchive = -1;
    bool enableLogging = false;
    bool showAbout = false;
    std::string statusMsg = "Ready. Load a folder.";
    
    // Viewport state
    uint32_t viewportTex = 0, viewportFbo = 0, viewportDepth = 0;
    uint32_t skelViewportTex = 0, skelViewportFbo = 0, skelViewportDepth = 0;
    uint32_t objViewportTex = 0, objViewportFbo = 0, objViewportDepth = 0;
    int vw = 0, vh = 0;
    int skvw = 0, skvh = 0;
    int objvw = 0, objvh = 0;

    auto loadSelectedMap = [&](int idx) {
        if (idx < 0 || idx >= (int)archiveInfos.size()) return;
        
        mapGroups.clear();
        skeletalModels.clear();
        propSelection=-1;
        objectModels.clear();
        std::ofstream dummyLog;
        if (enableLogging) dummyLog.open("import_log.txt");
        
        std::vector<std::shared_ptr<HoLib::Archive>> all;
        for(auto& ai : archiveInfos) all.push_back(ai.arch);

        std::map<std::string, int> nameCounts;
        std::map<std::string, int> skelNameCounts;
        std::map<std::string, int> objNameCounts;

        auto& target = archiveInfos[idx];
        for (auto& asset : target.arch->Assets) {
            if (asset.AssetType == 0x86EF2978 || asset.AssetType == 0xDE180D0E) {
                std::string nameUpper = asset.Name;
                for(auto& c: nameUpper) c = toupper(c);
                bool isBsp = (nameUpper.find("BSP_") != std::string::npos);

                MeshData mesh;
                std::string baseName = ObjectExporter::ObjectNameFromName(asset.Name);
                auto dot = baseName.find('.');
                if (dot != std::string::npos) baseName = baseName.substr(0, dot);
                
                int& count = isBsp ? nameCounts[baseName] : objNameCounts[baseName];
                if (count > 0) {
                    char buf[16];
                    snprintf(buf, sizeof(buf), ".%03d", count);
                    mesh.name = baseName + buf;
                } else {
                    mesh.name = baseName;
                }
                count++;

                if (ObjectExporter::ParseStaticGeometry(all, *target.arch, asset, mesh, dummyLog)) {
                    std::string grp = ObjectExporter::GroupKeyFromName(asset.Name);
                    if (isBsp) mapGroups[grp].push_back(std::move(mesh));
                    else objectModels[grp].push_back(std::move(mesh));
                }
            }
            else if (asset.AssetType == (uint32_t)HoLib::AssetType::SkinGeometry) {
                MeshData mesh;
                mesh.name = asset.Name+"_"+ToHexID(asset.AssetID);
                if (SkeletalExporter::ParseSkinGeometry(all, *target.arch, asset, mesh, dummyLog)) {
                    std::string groupName = asset.Name;
                    
                    skeletalModels[groupName].push_back(std::move(mesh));
                }
            }
        }
        viewer.LoadMeshes(mapGroups);
        groupVisibility.clear();
        for (auto const& [name, meshes] : mapGroups) groupVisibility[name] = true;

        skeletalViewer.LoadMeshes(skeletalModels);
        skeletalVisibility.clear();
        for (auto const& [name, meshes] : skeletalModels) skeletalVisibility[name] = false;
        if (!skeletalVisibility.empty()) {
            auto it = skeletalVisibility.begin();
            for (auto i = skeletalVisibility.begin(); i != skeletalVisibility.end(); ++i) {
                if (i->first == "Peter_Rig_Geo" || i->first == "Lois_Rig_Geo" || i->first == "Brian_Rig_Geo" || i->first == "Stewie_Rig_Geo" || i->first == "Chris_Rig_Geo" || i->first == "Meg_Rig_Geo") { it = i; break; }
            }
            it->second = true;
            skeletalViewer.Fit(skeletalModels, skeletalVisibility, skvh > 0 ? float(skvw)/skvh : 1.3f);
        }

        objectViewer.LoadMeshes(objectModels);
        objectVisibility.clear();
        for (auto const& [name, meshes] : objectModels) objectVisibility[name] = true;

        statusMsg = "Loaded " + target.arch->SectionName + " (" + std::to_string(mapGroups.size()) + " map groups, " + std::to_string(skeletalModels.size()) + " skeletal models, " + std::to_string(objectModels.size()) + " object groups)";
    };

    // A search result loads only the referenced character, not the whole level.
    auto loadNPC = [&](int idx,const std::string& name){
        if(idx<0||idx>=int(archiveInfos.size()))return;
        auto r=CharacterRig::Load(allArchives(),*archiveInfos[idx].arch,name,true);
        if(r.meshes.empty()){statusMsg=name+": "+r.error;return;}
        stopMotion();resetFace();partVisibility.clear();currentRig={};rigKey.clear();rigArchive=-1;selectedArchive=idx;
        skeletalModels.clear();skeletalVisibility.clear();
        skeletalModels[name]=std::move(r.meshes);skeletalVisibility[name]=true;
        skeletalViewer.LoadMeshes(skeletalModels);
        skeletalViewer.Fit(skeletalModels,skeletalVisibility,skvh>0?float(skvw)/skvh:1.3f);
        // Clear other tabs so they cannot export a different archive's old geometry.
        mapGroups.clear();groupVisibility.clear();viewer.LoadMeshes(mapGroups);
        propSelection=-1;objectModels.clear();objectVisibility.clear();objectViewer.LoadMeshes(objectModels);
        statusMsg="Loaded character "+name+" from "+fs::path(archiveInfos[idx].arch->ArchivePath).filename().string();
    };
    auto updateViewport = [&](int w, int h, uint32_t& tex, uint32_t& fbo, uint32_t& depth, int& vw_ref, int& vh_ref) {
        if (w == vw_ref && h == vh_ref) return;
        vw_ref = w; vh_ref = h;
        if (tex) glDeleteTextures(1, &tex);
        if (depth) glDeleteRenderbuffers(1, &depth);
        if (fbo) glDeleteFramebuffers(1, &fbo);
        glGenFramebuffers(1, &fbo);
        glBindFramebuffer(GL_FRAMEBUFFER, fbo);
        glGenTextures(1, &tex);
        glBindTexture(GL_TEXTURE_2D, tex);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, w, h, 0, GL_RGB, GL_UNSIGNED_BYTE, NULL);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tex, 0);
        glGenRenderbuffers(1, &depth);
        glBindRenderbuffer(GL_RENDERBUFFER, depth);
        glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT, w, h);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, depth);
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
    };

    float lastTime = (float)glfwGetTime();
    while (!glfwWindowShouldClose(window)) {
        glfwPollEvents();

        float currentTime = (float)glfwGetTime();
        float deltaTime = currentTime - lastTime;
        lastTime = currentTime;

        if(rhubarbJob.Running()){int result=rhubarbJob.Poll(lipAudio.Duration(),lipTrack,lipStatus);if(result==1){stopLip();lipSelected=-1;lipStatus="Rhubarb phonetic cues ready";}}
        if(activeTab!=1&&lipPreview)stopLip();
        if(lipPlaying){lipPosition=float(lipPlayer.Position());if(!lipPlayer.Playing()){lipPlayer.Stop();lipPlaying=false;lipPreview=false;lipPosition=float(lipTrack.duration);lipStatus="Audio finished";poseDirty=true;}}
        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();

        ImGui::SetNextWindowPos(ImVec2(0, 0));
        ImGui::SetNextWindowSize(io.DisplaySize);
        ImGui::Begin("MainDock", NULL, ImGuiWindowFlags_MenuBar | ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoBringToFrontOnFocus);
        
        if (ImGui::BeginMenuBar()) {
            if (ImGui::BeginMenu("File")) {
                if (ImGui::MenuItem("Load Folder...")) {
                    auto dir = pfd::select_folder("Select Level Folder", ".").result();
                    if (!dir.empty()) {
                        stopMotion(); exportSelection.clear(); mouthFrame=0;lidFrame=0;neutralEyes=true;resetFace();partVisibility.clear(); archiveInfos.clear(); clips.clear(); currentRig={}; rigKey.clear(); rigArchive=-1; selectedClip=-1; selectedBone=-1;
                        mapGroups.clear();
                        viewer.LoadMeshes(mapGroups);
                        skeletalModels.clear(); skeletalVisibility.clear(); skeletalViewer.LoadMeshes(skeletalModels);
                        objectModels.clear(); objectVisibility.clear(); objectViewer.LoadMeshes(objectModels);
                        selectedArchive = -1;
                        
                        for (auto& entry : std::filesystem::recursive_directory_iterator(dir)) {
                            auto ext = entry.path().extension().string();
                            for (auto& c : ext) c = (char)std::tolower((unsigned char)c);
                            if (ext == ".ho") {
                                try {
                                    archiveInfos.push_back({ std::make_shared<HoLib::Archive>(entry.path().string()) });
                                } catch(...) {}
                            }
                        }
                        clips=CharacterRig::Catalog(allArchives());
                        propCatalog=PropLibrary::Catalog(allArchives());propSelection=-1;propSearch[0]=0;
                        npcIndex.clear();npcSearch[0]=0;transferSource={};
                        std::set<std::string> uniqueNames;
                        for(int i=0;i<int(archiveInfos.size());++i)for(const auto& e:archiveInfos[i].arch->Assets)
                            if(e.AssetType==(uint32_t)HoLib::AssetType::Model && e.Name.find("_Rig_Geo")!=std::string::npos && uniqueNames.insert(e.Name).second)npcIndex.emplace_back(e.Name,i);
                        std::sort(npcIndex.begin(),npcIndex.end());
                        statusMsg = "Found " + std::to_string(archiveInfos.size()) + " archives. Click one to load map geometry.";
                    }
                }
                if (ImGui::MenuItem("Export GLB...", NULL, false, selectedArchive != -1)) {
                    auto p = pfd::save_file("Export to GLB", "export.glb", { "GLB Files", "*.glb" }).result();
                    if (!p.empty()) {
                        // Use activeTab (assuming it's defined and updated in the tab bar)
                        if (activeTab == 0) { // Map
                            auto filteredGroups = mapGroups;
                            for (auto it = filteredGroups.begin(); it != filteredGroups.end(); ) {
                                if (!groupVisibility[it->first]) { it = filteredGroups.erase(it); }
                                else {
                                    it->second.erase(std::remove_if(it->second.begin(), it->second.end(), [&](const MeshData& m) {
                                        if (viewer.showOnlyTextured && !m.hasValidTexture) return true;
                                        if (!viewer.showShadows) {
                                            std::string lower = m.name;
                                            for(auto& c : lower) c = (char)tolower(c);
                                            return lower.find("shadow") != std::string::npos;
                                        }
                                        return false;
                                    }), it->second.end());
                                    if (it->second.empty()) it = filteredGroups.erase(it); else ++it;
                                }
                            }
                            if (MapExporter::WriteGroupGLB(p, filteredGroups, statusMsg)) statusMsg = "Exported map to " + p;
                        } else if (activeTab == 2) { // Objects
                            std::map<std::string, std::vector<MeshData>> filteredGroups;
                            for (auto const& [name, meshes] : objectModels) {
                                if (objectVisibility[name]) filteredGroups[name] = meshes;
                            }
                            if (MapExporter::WriteGroupGLB(p, filteredGroups, statusMsg, true)) statusMsg = "Exported objects to " + p;
                        } else {
                            std::string name; int count=0;
                            for(auto& v:skeletalVisibility) if(v.second){name=v.first;++count;}
                            if(count!=1)statusMsg="Select exactly one character for rigged export";
                            else {auto r=CharacterRig::Load(allArchives(),*archiveInfos[selectedArchive].arch,name,true);if(r.id==currentRig.id){prepareFaceExport(r);CharacterRig::ExportGLB(r,p,statusMsg,nullptr,"",true,runtimeUV?0:mouthFrame,runtimeUV?0:lidFrame,neutralEyes||!faceEdits.empty()||faceOverride);}else CharacterRig::ExportGLB(r,p,statusMsg);}

                        }
                    }
                }
                if(ImGui::MenuItem("Export all rigged characters...",NULL,false,!archiveInfos.empty())){
                    auto dir=pfd::select_folder("Export all characters", ".").result();
                    if(!dir.empty()){
                        auto all=allArchives();std::set<std::string> seen;size_t ok=0,failed=0,partial=0;std::ofstream log(fs::u8path(dir)/"character_export_log.txt");
                        for(auto& ar:all)for(auto& asset:ar->Assets){if(asset.AssetType!=(uint32_t)HoLib::AssetType::Model||asset.Name.empty()||!seen.insert(asset.Name).second)continue;
                            auto r=CharacterRig::Load(all,*ar,asset.Name,true);if(r.bones.empty())continue;
                            std::string filename=asset.Name;for(char& c:filename)if(!std::isalnum((unsigned char)c)&&c!='_'&&c!='-')c='_';
                            std::string result;auto path=(fs::u8path(dir)/(filename+"_"+ToHexID(r.id)+".glb")).u8string();if(CharacterRig::ExportGLB(r,path,result)){++ok;if(r.skipped)++partial;}else ++failed;log<<asset.Name<<": "<<result<<"\n";
                        }
                        statusMsg="Rigged export: "+std::to_string(ok)+" saved, "+std::to_string(partial)+" partial, "+std::to_string(failed)+" failed. See log.";
                    }
                }
                ImGui::Separator();
                if (ImGui::MenuItem("Exit")) glfwSetWindowShouldClose(window, true);
                ImGui::EndMenu();
            }
            if (ImGui::BeginMenu("Options")) {
                ImGui::TextDisabled("Map Viewer:");
                ImGui::MenuItem("Show Shadows##map", NULL, &viewer.showShadows);
                ImGui::MenuItem("Show Only Textured##map", NULL, &viewer.showOnlyTextured);
                ImGui::Separator();
                ImGui::TextDisabled("Skeletal Viewer:");
                ImGui::MenuItem("Show Only Textured##skel", NULL, &skeletalViewer.showOnlyTextured);
                ImGui::Separator();
                ImGui::TextDisabled("Object Viewer:");
                //ImGui::MenuItem("Show Shadows##obj", NULL, &objectViewer.showShadows);
                ImGui::MenuItem("Show Only Textured##obj", NULL, &objectViewer.showOnlyTextured);
                ImGui::Separator();
                ImGui::MenuItem("Enable Logging", NULL, &enableLogging);
                ImGui::EndMenu();
            }
            if (ImGui::BeginMenu("Help")) {
                if (ImGui::MenuItem("About")) showAbout = true;
                ImGui::EndMenu();
            }
            ImGui::EndMenuBar();
        }

        if (showAbout) {
            ImGui::OpenPopup("About");
        }
        if (ImGui::BeginPopupModal("About", &showAbout, ImGuiWindowFlags_AlwaysAutoResize)) {
            ImGui::TextColored(ImVec4(1, 0.8f, 0, 1), "Stewart");
            ImGui::Separator();
            ImGui::Text("Map& 3D Viewer for");
            ImGui::Text("Family Guy: Back to the Multiverse");
            ImGui::Spacing();
            ImGui::Text("Developed by: sakis720");
            ImGui::Text("License: GPL-3.0");
            ImGui::Text("Stewart Extended v0.7.3 Vehicle Integration");
            ImGui::Spacing();
            if (ImGui::Button("OK", ImVec2(120, 0))) { showAbout = false; ImGui::CloseCurrentPopup(); }
            ImGui::EndPopup();
        }

        if (ImGui::BeginTabBar("MainTabs")) {
            if (ImGui::BeginTabItem("Map Viewer")) {
                activeTab = 0;
                // Left Sidebar: Archives & Groups
                ImGui::BeginChild("Sidebar", ImVec2(350, 0), true);
                float availH = ImGui::GetContentRegionAvail().y;
                ImGui::TextColored(ImVec4(0.4f, 0.8f, 1.0f, 1.0f), "Archives in Folder:");
                ImGui::Separator();
                ImGui::BeginChild("ArchivesScroll", ImVec2(0, availH * 0.45f), false);
                for (int i = 0; i < (int)archiveInfos.size(); ++i) {
                    if (ImGui::Selectable(archiveInfos[i].arch->SectionName.c_str(), selectedArchive == i)) {
                        selectedArchive = i;
                        loadSelectedMap(i);
                    }
                }
                ImGui::EndChild();
                ImGui::Spacing(); ImGui::Separator();
                ImGui::TextColored(ImVec4(0.4f, 1.0f, 0.4f, 1.0f), "Map Groups:");
                if (!mapGroups.empty()) {
                    if (ImGui::Button("Select All##map", ImVec2(ImGui::GetContentRegionAvail().x * 0.48f, 0))) {
                        for (auto& pair : groupVisibility) pair.second = true;
                    }
                    ImGui::SameLine();
                    if (ImGui::Button("Deselect##map", ImVec2(ImGui::GetContentRegionAvail().x, 0))) {
                        for (auto& pair : groupVisibility) pair.second = false;
                    }
                    ImGui::BeginChild("GroupsScroll", ImVec2(0, 0), false, ImGuiWindowFlags_HorizontalScrollbar);
                    for (auto& pair : groupVisibility) {
                        std::string lower = pair.first; for (auto& c : lower) c = (char)tolower(c);
                        if (lower.find("shadow") != std::string::npos || lower.find("shadowcast") != std::string::npos) continue;
                        ImGui::Checkbox(pair.first.c_str(), &pair.second);
                    }
                    ImGui::EndChild();
                } else ImGui::TextDisabled("Load a map to see groups");
                ImGui::EndChild();
                ImGui::SameLine();

                // Right Content: Viewport
                ImGui::BeginChild("ViewportContainer");
                ImVec2 size = ImGui::GetContentRegionAvail();
                updateViewport((int)size.x, (int)size.y, viewportTex, viewportFbo, viewportDepth, vw, vh);
                if (vw > 0 && vh > 0) {
                    glBindFramebuffer(GL_FRAMEBUFFER, viewportFbo);
                    glViewport(0, 0, vw, vh);
                    glClearColor(0.1f, 0.1f, 0.12f, 1.0f);
                    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
                    
                    bool hovered = ImGui::IsWindowHovered();
                    if (hovered && !viewer.isFlyMode) {
                        auto& cam = viewer.GetCamera();
                        if (ImGui::IsMouseDown(ImGuiMouseButton_Middle) && !io.KeyShift) {
                            cam.yaw += io.MouseDelta.x * 0.5f; cam.pitch -= io.MouseDelta.y * 0.5f;
                        }
                        if (ImGui::IsMouseDown(ImGuiMouseButton_Middle) && io.KeyShift) {
                            float speed = cam.distance * 0.001f;
                            glm::vec3 fwd = glm::normalize(glm::vec3(cos(glm::radians(cam.yaw)) * cos(glm::radians(cam.pitch)), sin(glm::radians(cam.pitch)), sin(glm::radians(cam.yaw)) * cos(glm::radians(cam.pitch))));
                            glm::vec3 rgt = glm::normalize(glm::cross(fwd, glm::vec3(0, 1, 0)));
                            glm::vec3 up = glm::normalize(glm::cross(rgt, fwd));
                            cam.target -= rgt * io.MouseDelta.x * speed; cam.target += up * io.MouseDelta.y * speed;
                        }
                        cam.distance -= io.MouseWheel * (cam.distance * 0.1f);
                        if (cam.distance < 0.1f) cam.distance = 0.1f;
                        viewer.HandleInput(deltaTime);
                    }
                    if (ImGui::IsKeyPressed(ImGuiKey_Z) && (hovered || viewer.isFlyMode)) {
                        viewer.isFlyMode = !viewer.isFlyMode;
                        glfwSetInputMode(window, GLFW_CURSOR, viewer.isFlyMode ? GLFW_CURSOR_DISABLED : GLFW_CURSOR_NORMAL);
                        if (viewer.isFlyMode) viewer.GetCamera().orbitMode = false;
                    }
                    if (viewer.isFlyMode && (ImGui::IsKeyPressed(ImGuiKey_Escape) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter))) {
                        viewer.isFlyMode = false; glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_NORMAL);
                    }
                    if (ImGui::IsKeyPressed(ImGuiKey_O) && (hovered || viewer.isFlyMode)) viewer.GetCamera().orbitMode = !viewer.GetCamera().orbitMode;
                    if (ImGui::IsKeyDown(ImGuiKey_KeypadAdd)) viewer.movementSpeed += 100.0f * deltaTime;
                    if (ImGui::IsKeyDown(ImGuiKey_KeypadSubtract)) viewer.movementSpeed -= 100.0f * deltaTime;
                    if (viewer.movementSpeed < 1.0f) viewer.movementSpeed = 1.0f;
                    if (viewer.isFlyMode) viewer.HandleInput(deltaTime);

                    viewer.Render(vw, vh, groupVisibility);
                    glBindFramebuffer(GL_FRAMEBUFFER, 0);
                    ImGui::Image((void*)(intptr_t)viewportTex, size, ImVec2(0, 1), ImVec2(1, 0));
                    
                    ImVec2 overlayPos = ImVec2(ImGui::GetItemRectMin().x + 10, ImGui::GetItemRectMin().y + 10);
                    ImGui::SetCursorScreenPos(overlayPos);
                    ImGui::BeginGroup();
                    ImGui::TextColored(ImVec4(0.4f, 0.8f, 1.0f, 1), viewer.isFlyMode ? "FLY MODE ACTIVE" : "MAP VIEWER");
                    ImGui::Text("Camera: %s", viewer.GetCamera().orbitMode ? "Orbit" : "Free");
                    ImGui::Text("Speed: %.1f", viewer.movementSpeed);
                    ImGui::EndGroup();
                }
                ImGui::EndChild();
                ImGui::EndTabItem();
            }

            if (ImGui::BeginTabItem("Skeletal Viewer")) {
                activeTab = 1;
                // Left Sidebar: Archives & Models
                ImGui::BeginChild("SkelSidebar", ImVec2(350, 0), true);
                float availH = ImGui::GetContentRegionAvail().y;
                ImGui::TextColored(ImVec4(0.4f, 0.8f, 1.0f, 1.0f), "Find character in all archives:");
                ImGui::InputText("##npcSearch",npcSearch,sizeof(npcSearch));
                ImGui::BeginChild("SkelArchivesScroll", ImVec2(0, availH * 0.18f), false);
                if(npcSearch[0]){
                    auto query=lowerName(npcSearch);
                    for(const auto& item:npcIndex)if(lowerName(item.first).find(query)!=std::string::npos){
                        auto label=item.first+" ["+fs::path(archiveInfos[item.second].arch->ArchivePath).filename().string()+"]";
                        if(ImGui::Selectable(label.c_str(),rigKey==item.first&&selectedArchive==item.second))loadNPC(item.second,item.first);
                    }
                }else for (int i = 0; i < (int)archiveInfos.size(); ++i) {
                    if (ImGui::Selectable((archiveInfos[i].arch->SectionName + "##skel").c_str(), selectedArchive == i)) {
                        selectedArchive = i; loadSelectedMap(i);
                    }
                }
                ImGui::EndChild();
                ImGui::Spacing(); ImGui::Separator();
                ImGui::TextColored(ImVec4(1.0f, 0.8f, 0.4f, 1.0f), "Skeletal Models:");
                if (!skeletalModels.empty()) {
                    if (ImGui::Button("Select All##skel", ImVec2(ImGui::GetContentRegionAvail().x * 0.48f, 0))) {
                        for (auto& pair : skeletalVisibility) {
                            bool allSupported = true; for(auto& m : skeletalModels[pair.first]) if(!m.isSupported) { allSupported = false; break; }
                            if(allSupported) pair.second = true;
                        }
                    }
                    ImGui::SameLine();
                    if (ImGui::Button("Deselect##skel", ImVec2(ImGui::GetContentRegionAvail().x, 0))) {
                        for (auto& pair : skeletalVisibility) pair.second = false;
                    }
                    ImGui::BeginChild("SkelModelsScroll", ImVec2(0, availH * 0.25f), false, ImGuiWindowFlags_HorizontalScrollbar);
                    for (auto& pair : skeletalVisibility) {
                        bool anyUnsupported = false; for(auto& m : skeletalModels[pair.first]) if(!m.isSupported) { anyUnsupported = true; break; }
                        if (anyUnsupported) { ImGui::BeginDisabled(); bool dummy = false; ImGui::Checkbox((pair.first + " (Not Supported)").c_str(), &dummy); ImGui::EndDisabled(); }
                        else if (ImGui::Checkbox(pair.first.c_str(), &pair.second) && pair.second) {
                            for (auto& other : skeletalVisibility) if (&other != &pair) other.second = false;
                            skeletalViewer.Fit(skeletalModels, skeletalVisibility, skvh > 0 ? float(skvw)/skvh : 1.3f);
                        }
                    }
                    ImGui::EndChild();
                } else ImGui::TextDisabled("Load an archive to see models");
                std::string name; int count=0;
                for(auto& v:skeletalVisibility)if(v.second){name=v.first;++count;}
                if(count!=1)name.clear();
                if(name!=rigKey || rigArchive!=selectedArchive){stopMotion();rigKey=name;rigArchive=selectedArchive;currentRig={};selectedBone=-1;selectedClip=-1;exportSelection.clear();mouthFrame=0;lidFrame=0;neutralEyes=true;resetFace();partVisibility.clear();poseDirty=true;
                    if(!name.empty() && selectedArchive>=0) currentRig=CharacterRig::Load(allArchives(),*archiveInfos[selectedArchive].arch,name);}
                ImGui::Separator();
                if(ImGui::BeginTabBar("RigTools")){
                  if(ImGui::BeginTabItem("Skeleton")){
                    ImGui::Checkbox("Show bones",&showBones);ImGui::SameLine();ImGui::Checkbox("IDs",&showBoneNumbers);
                    ImGui::Text("Bones: %d",int(currentRig.bones.size()));
                    if(!currentRig.error.empty())ImGui::TextWrapped("%s",currentRig.error.c_str());
                    if(ImGui::Button("Export rigged GLB")&&!rigKey.empty()&&selectedArchive>=0){auto path=pfd::save_file("Export rigged character",rigKey+".glb",{"GLB Files","*.glb"}).result();if(!path.empty()){auto r=CharacterRig::Load(allArchives(),*archiveInfos[selectedArchive].arch,rigKey,true);prepareFaceExport(r);CharacterRig::ExportGLB(r,path,statusMsg,nullptr,"",true,runtimeUV?0:mouthFrame,runtimeUV?0:lidFrame,neutralEyes||!faceEdits.empty()||faceOverride);}}
                    ImGui::TextDisabled("Anatomical aliases, not original names");ImGui::Checkbox("Use anatomical names in GLB",&anatomicalNames);
                    ImGui::BeginChild("BoneList",ImVec2(0,0),false);
                    for(int i=0;i<int(currentRig.bones.size());++i){int depth=0;for(int p=currentRig.bones[i].parent;p>=0;p=currentRig.bones[p].parent)++depth;ImGui::Indent(float(depth)*9);char label[128];snprintf(label,sizeof(label),"%s [%03d] parent %d",RigTransfer::Label(currentRig,i).c_str(),i,currentRig.bones[i].parent);if(ImGui::Selectable(label,selectedBone==i)){selectedBone=i;showBones=true;}ImGui::Unindent(float(depth)*9);}
                    ImGui::EndChild();ImGui::EndTabItem();
                  }
                  if(ImGui::BeginTabItem("Face")){
                    ImGui::BeginChild("FaceControls",ImVec2(0,0),false);
                    bool hasMouth=false;if(skeletalModels.count(rigKey))for(auto& m:skeletalModels.at(rigKey))hasMouth|=GeometryCommon::IsMouthAtlas(m);
                    if(hasMouth){if(ImGui::SliderInt("Mouth shape",&mouthFrame,0,15))poseDirty=true; if(ImGui::Button("Reset mouth")){mouthFrame=0;poseDirty=true;}ImGui::TextWrapped("Original 16-cell mouth atlas. UV offset corrected; frame 0 uses original UVs. Manual preview; selected frame included in GLB. See Lip Sync for audio-driven preview.");}
                    else ImGui::TextDisabled("No supported mouth atlas for this model");
                    ImGui::Separator();
                    bool hasLids=false;if(skeletalModels.count(rigKey))for(auto& m:skeletalModels.at(rigKey))hasLids|=GeometryCommon::IsLidAtlas(m);
                    if(hasLids){if(ImGui::SliderInt("Eyelid shape",&lidFrame,0,15))poseDirty=true;
                        if(ImGui::Button("Open eyes")){lidFrame=11;poseDirty=true;}ImGui::SameLine();if(ImGui::Button("Close eyes")){lidFrame=15;poseDirty=true;}ImGui::SameLine();if(ImGui::Button("Reset eyes")){lidFrame=0;poseDirty=true;}
                        ImGui::TextWrapped("Original eyelid atlas. Static frame included in GLB.");}
                    else if(!currentRig.neutralEyeLocal.empty()){if(ImGui::Checkbox("Original idle face pose",&neutralEyes))poseDirty=true;ImGui::TextWrapped("Uses the original idle face bones. Playing animations keep their own motion unless face override is enabled.");}
                    else ImGui::TextDisabled("No verified eyelid controls for this model");
                    if(hasLids){if(ImGui::Checkbox("Auto blink (preview)",&autoBlink)){blinkElapsed=0;lastBlink=-1;poseDirty=true;}ImGui::SliderFloat("Blink interval",&blinkInterval,1.f,8.f,"%.1f s");}
                    bool pupils=false;if(skeletalModels.count(rigKey))for(auto& m:skeletalModels.at(rigKey))pupils|=GeometryCommon::IsPupilTexture(m);
                    if(pupils){if(ImGui::SliderFloat("Look horizontal",&gazeX,-1.f,1.f))poseDirty=true;if(ImGui::SliderFloat("Look vertical",&gazeY,-1.f,1.f))poseDirty=true;if(ImGui::Button("Center gaze")){gazeX=gazeY=0;poseDirty=true;}}
                    if(!currentRig.faceBones.empty()){
                        ImGui::Separator();ImGui::Text("Face bones: %d",int(currentRig.faceBones.size()));if(!currentRig.neutralFaceSource.empty())ImGui::TextWrapped("Default face: %s",currentRig.neutralFaceSource.c_str());
                        const char* preview=faceClip>=0&&faceClip<int(clips.size())?clips[faceClip].name.c_str():"Choose original face source";
                        if(ImGui::BeginCombo("##faceSource",preview)){for(int i=0;i<int(clips.size());++i)if(CharacterRig::Compatible(currentRig,clips[i]))if(ImGui::Selectable(clips[i].name.c_str(),faceClip==i)){faceClip=i;faceTime=0;faceSample=currentRig;faceOverride=CharacterRig::ApplyFaceSample(faceSample,clips[i],0);neutralEyes=true;poseDirty=true;}ImGui::EndCombo();}
                        if(faceClip>=0&&faceClip<int(clips.size())){if(ImGui::SliderFloat("Face sample time",&faceTime,0.f,clips[faceClip].duration,"%.3f s")){faceSample=currentRig;faceOverride=CharacterRig::ApplyFaceSample(faceSample,clips[faceClip],faceTime);neutralEyes=true;poseDirty=true;}if(ImGui::Checkbox("Override face (preview)",&faceOverride))poseDirty=true;}
                        if(ImGui::Button("Reset face source")){faceClip=-1;faceOverride=false;faceSample={};poseDirty=true;}
                        ImGui::TextWrapped("Original face bone sample. Static GLB pose only; animation keys are unchanged.");
                    }
                    ImGui::Separator();
                    if(!currentRig.faceBones.empty()){
                        ImGui::TextUnformatted("Face bone editor (local XYZ degrees)");
                        char boneLabel[32];snprintf(boneLabel,sizeof(boneLabel),"bone_%03d",editBone);std::string label=editBone<0?"Choose bone":boneLabel;
                        if(ImGui::BeginCombo("##editbone",label.c_str())){for(int b:currentRig.faceBones){char name[32];snprintf(name,sizeof(name),"bone_%03d",b);if(ImGui::Selectable(name,b==editBone)){editBone=b;selectedBone=b;}}ImGui::EndCombo();}
                        if(editBone>=0){auto it=faceEdits.find(editBone);glm::vec3 v=it==faceEdits.end()?glm::vec3(0):it->second;if(ImGui::SliderFloat3("Local rotation",&v.x,-45,45,"%.1f")){faceEdits[editBone]=v;poseDirty=true;}if(ImGui::Button("Reset selected bone")){faceEdits.erase(editBone);poseDirty=true;}}
                        if(ImGui::Button("Reset all bone edits")){faceEdits.clear();poseDirty=true;}
                        ImGui::TextWrapped("Manual offsets from the selected face source or idle pose. Bone IDs are not original names. Preview/static export only.");
                    }
                    if(ImGui::Button("Save expression preset")&&currentRig.id){auto path=pfd::save_file("Save expression",rigKey+".face",{"Stewart face","*.face"}).result();if(!path.empty()){FacePreset::State f;f.rigId=currentRig.id;f.mouth=mouthFrame;f.lid=lidFrame;f.x=gazeX;f.y=gazeY;f.interval=blinkInterval;f.blink=autoBlink;f.overrideFace=faceOverride;f.neutral=neutralEyes;f.time=faceTime;f.rotations=faceEdits;if(faceClip>=0&&faceClip<int(clips.size()))f.clipId=clips[faceClip].id;statusMsg=FacePreset::Save(path,f,currentRig)?"Expression saved":"Could not save expression";}}
                    if(ImGui::Button("Load expression preset")&&currentRig.id){auto files=pfd::open_file("Load expression","",{"Stewart face","*.face"}).result();if(!files.empty()){FacePreset::State f;if(!FacePreset::Load(files[0],f,currentRig))statusMsg="Invalid preset or different character/costume";else{int source=-1;CharacterRig::Rig sample;bool valid=true;if(f.clipId){for(int i=0;i<int(clips.size());++i)if(clips[i].id==f.clipId&&CharacterRig::Compatible(currentRig,clips[i])){source=i;break;}if(source<0)valid=false;else{sample=currentRig;valid=CharacterRig::ApplyFaceSample(sample,clips[source],f.time);}}if(f.overrideFace&&source<0)valid=false;if(valid){mouthFrame=f.mouth;lidFrame=f.lid;gazeX=f.x;gazeY=f.y;blinkInterval=f.interval;autoBlink=f.blink;neutralEyes=f.neutral;faceOverride=f.overrideFace;faceClip=source;faceTime=f.time;faceSample=std::move(sample);faceEdits=std::move(f.rotations);blinkElapsed=0;lastBlink=-1;poseDirty=true;statusMsg="Expression loaded";}else statusMsg="Preset face animation unavailable";}}}
                    if(ImGui::Button("Reset expression")){mouthFrame=lidFrame=0;neutralEyes=true;resetFace();poseDirty=true;}
                    ImGui::Checkbox("Godot runtime UV export",&runtimeUV);ImGui::TextWrapped("When enabled, exported mouth/lid/gaze UVs are neutral (frame 0), for the Godot face controller. Other exports keep the selected static UVs.");
                    ImGui::EndChild();ImGui::EndTabItem();
                  }
                  if(ImGui::BeginTabItem("Lip Sync")){
                    ImGui::BeginChild("LipSyncControls",ImVec2(0,0),false);
                    bool atlas=false;if(skeletalModels.count(rigKey))for(auto& m:skeletalModels.at(rigKey))atlas|=GeometryCommon::IsMouthAtlas(m);
                    bool boneMode=!atlas&&!currentRig.faceBones.empty();
                    if(boneMode){
                        ImGui::TextWrapped("Bone speech: choose closed and open mouth samples in Face (or Animations), then capture them here. Select jaw/muzzle bones only; eyes stay independent.");
                        if(boneSpeech.rigId!=currentRig.id){boneSpeech={};boneSpeech.rigId=currentRig.id;}
                        if(ImGui::Button("Capture closed mouth")){boneSpeech.closed=captureSpeech();poseDirty=true;}
                        ImGui::SameLine();if(ImGui::Button("Capture open mouth")){boneSpeech.open=captureSpeech();poseDirty=true;}
                        if(ImGui::TreeNode("Speech bones")){for(int b:currentRig.faceBones){bool use=boneSpeech.bones.count(b)!=0;auto label=RigTransfer::Label(currentRig,b)+"##speech"+std::to_string(b);if(ImGui::Checkbox(label.c_str(),&use)){if(use)boneSpeech.bones.insert(b);else boneSpeech.bones.erase(b);poseDirty=true;}}ImGui::TreePop();}
                        ImGui::TextDisabled("Closed: %s | Open: %s | Bones: %d",boneSpeech.closed.empty()?"no":"yes",boneSpeech.open.empty()?"no":"yes",int(boneSpeech.bones.size()));
                        if(ImGui::SliderFloat("Jaw amplitude",&speechGain,0.f,1.f))poseDirty=true;
                    }
                    if(!atlas&&!boneMode)ImGui::TextWrapped("No verified mouth atlas or face-bone profile for this model.");
                    ImGui::BeginDisabled(!atlas&&!boneMode);
                    ImGui::BeginDisabled(rhubarbJob.Running());
                    if(ImGui::Button("Open WAV and analyze")){
                        auto files=pfd::open_file("Select speech WAV","",{"WAV audio","*.wav"}).result();
                        if(!files.empty()){stopLip();LipSync::Audio next;if(LipSync::LoadWav(files[0],next,lipStatus)){lipAudio=std::move(next);lipPath=files[0];lipTrack=LipSync::Analyze(lipAudio,lipSensitivity);lipSelected=-1;lipStatus="Acoustic analysis complete";}}
                    }
                    if(!lipPath.empty())ImGui::TextWrapped("%s",fs::u8path(lipPath).filename().u8string().c_str());
                    ImGui::SliderFloat("Sensitivity",&lipSensitivity,.5f,2.f,"%.2f");
                    ImGui::BeginDisabled(lipAudio.pcm.empty());
                    if(ImGui::Button("Analyze again")){stopLip();lipTrack=LipSync::Analyze(lipAudio,lipSensitivity);lipSelected=-1;lipStatus="Acoustic analysis complete";}
                    if(ImGui::Button("Import Rhubarb TSV")){auto files=pfd::open_file("Import mouth cues","",{"Rhubarb TSV","*.tsv;*.txt"}).result();if(!files.empty()){stopLip();if(LipSync::ImportTsv(files[0],lipAudio.Duration(),lipTrack,lipStatus)){lipSelected=-1;lipStatus="Rhubarb cues imported";}}}
                    ImGui::Checkbox("English recognition",&rhubarbEnglish);
                    if(ImGui::Button("Run Rhubarb (optional)")){
                        if(rhubarbExe.empty()){auto files=pfd::open_file("Select rhubarb.exe","",{"Rhubarb executable","*.exe"}).result();if(!files.empty())rhubarbExe=files[0];}
                        if(!rhubarbExe.empty()){stopLip();if(rhubarbJob.Start(rhubarbExe,lipPath,rhubarbEnglish,lipStatus))lipStatus="Rhubarb analyzing speech...";}
                    }
                    ImGui::SameLine();if(ImGui::Button("Change EXE"))rhubarbExe.clear();
                    ImGui::EndDisabled();ImGui::EndDisabled();
                    if(rhubarbJob.Running()){ImGui::TextDisabled("Rhubarb is running; audio playback disabled");if(ImGui::Button("Cancel analysis")){rhubarbJob.Cancel();lipStatus="Analysis canceled; previous cues kept";}}
                    ImGui::TextWrapped("Built-in analyzer: approximate shapes from energy and spectrum. For phonetic recognition, run Rhubarb or import its TSV from the same audio.");
                    ImGui::BeginDisabled(rhubarbJob.Running());
                    if(!lipTrack.cues.empty()){
                        ImGui::Separator();ImGui::Text("%.2f s | %d cues",lipTrack.duration,int(lipTrack.cues.size()));ImGui::TextDisabled("%s",lipTrack.method.c_str());
                        if(ImGui::Button(lipPlaying?"Pause audio":"Play audio")){if(lipPlaying)pauseLip();else playLip();}ImGui::SameLine();if(ImGui::Button("Stop audio"))stopLip();
                        if(ImGui::SliderFloat("Time##lip",&lipPosition,0,float(lipTrack.duration),"%.3f s")){if(lipPlaying){lipPlayer.Stop();lipPlaying=false;}lipPreview=true;poseDirty=true;}
                        if(ImGui::SliderFloat("Lip offset (ms)",&lipOffset,-200,200,"%.0f"))poseDirty=true;
                        ImGui::Text("Shape %c / atlas frame %d",LipSync::Shapes[LipSync::ShapeAt(lipTrack,lipPosition+lipOffset/1000.f)],LipSync::FrameAt(lipTrack,lipPosition+lipOffset/1000.f,lipMapping));
                        if(ImGui::Checkbox("Preview mouth track",&lipPreview)){if(!lipPreview)pauseLip();poseDirty=true;}
                        if(ImGui::CollapsingHeader("Mouth mapping A-H/X")){
                            const char* labels[]={"A - closed / MBP","B - teeth / consonants","C - half open","D - wide open","E - rounded","F - puckered / U","G - F/V","H - tongue / L","X - rest"};
                            for(int i=0;i<9;++i){ImGui::PushID(i);if(ImGui::SliderInt(labels[i],&lipMapping[i],0,15))poseDirty=true;ImGui::PopID();}
                            if(ImGui::Button("Reset mapping")){lipMapping=LipSync::DefaultMapping();poseDirty=true;}
                        }
                        if(ImGui::CollapsingHeader("Edit cue list")){
                            ImGui::BeginChild("LipCueList",ImVec2(0,125),true);
                            ImGuiListClipper clipper;clipper.Begin(int(lipTrack.cues.size()));while(clipper.Step())for(int i=clipper.DisplayStart;i<clipper.DisplayEnd;++i){auto c=lipTrack.cues[i];char label[72];snprintf(label,sizeof(label),"%.3f s   %c##cue%d",c.time,LipSync::Shapes[c.shape],i);if(ImGui::Selectable(label,lipSelected==i)){pauseLip();lipSelected=i;lipPosition=float(c.time);lipPreview=true;poseDirty=true;}}
                            ImGui::EndChild();if(lipSelected>=0&&lipSelected<int(lipTrack.cues.size())){const char* names[]={"A","B","C","D","E","F","G","H","X"};if(ImGui::Combo("Cue shape",&lipTrack.cues[lipSelected].shape,names,9))poseDirty=true;}
                        }
                        if(atlas&&ImGui::Button("Export lip sync JSON")){auto path=pfd::save_file("Export mouth timeline",rigKey+"_speech.json",{"JSON","*.json"}).result();if(!path.empty()&&LipSync::ExportJson(path,lipTrack,lipMapping,lipStatus,lipOffset/1000.f))lipStatus="Lip sync JSON saved";}
                        if(atlas)ImGui::TextWrapped("Godot: export character with runtime UVs, then use fg_lip_sync.gd with matching audio and JSON. Offset is included in JSON.");
                        if(boneMode){ImGui::BeginDisabled(!boneSpeech.Ready(currentRig));if(ImGui::Button("Export baked bone speech GLB")){auto path=pfd::save_file("Export bone speech",rigKey+"_speech.glb",{"GLB","*.glb"}).result();if(!path.empty()&&selectedArchive>=0){auto calibrated=boneSpeech;for(int b:calibrated.bones)calibrated.open[b+1]=RigTransfer::Blend(calibrated.closed[b+1],calibrated.open[b+1],speechGain);auto a=RigTransfer::BakeSpeech(currentRig,calibrated,motion,lipTrack,lipOffset/1000.f);auto r=CharacterRig::Load(allArchives(),*archiveInfos[selectedArchive].arch,rigKey,true);prepareFaceExport(r);if(a.frames.empty())lipStatus=a.error;else CharacterRig::ExportGLB(r,path,lipStatus,&a,"Speech",rootMotion,0,0,neutralEyes);}}ImGui::EndDisabled();ImGui::TextWrapped("Baked 30 FPS animation; use the original WAV separately in Godot. This is calibrated jaw movement, not full phoneme reconstruction.");}
                    }
                    ImGui::EndDisabled();ImGui::EndDisabled();if(!lipStatus.empty())ImGui::TextWrapped("%s",lipStatus.c_str());
                    ImGui::EndChild();ImGui::EndTabItem();
                  }
                  if(ImGui::BeginTabItem("Parts")){
                    if(ImGui::Button("Show all parts"))partVisibility.clear();ImGui::SameLine();if(ImGui::Button("Hide all parts")&&skeletalModels.count(rigKey))for(auto& m:skeletalModels.at(rigKey))partVisibility[m.name]=false;
                    ImGui::Checkbox("Export visible parts only",&exportVisibleOnly);
                    if(ImGui::Button("Hide known props")&&skeletalModels.count(rigKey))for(auto& m:skeletalModels.at(rigKey))if(CharacterRig::KnownProp(m))partVisibility[m.name]=false;
                    ImGui::TextWrapped("Hidden meshes are omitted from selected character GLB when enabled. Skeleton and animation tracks stay intact. Batch export still includes all parts.");
                    ImGui::BeginChild("MeshParts",ImVec2(0,0),false);
                    if(skeletalModels.count(rigKey))for(auto& m:skeletalModels.at(rigKey)){ImGui::PushID(m.name.c_str());auto it=partVisibility.find(m.name);bool visible=it==partVisibility.end()||it->second;if(ImGui::Checkbox("##part",&visible))partVisibility[m.name]=visible;ImGui::SameLine();ImGui::TextWrapped("%s | %d v",m.textureName.empty()?"No texture":m.textureName.c_str(),int(m.vertices.size()));ImGui::TextDisabled("%s%s",m.name.c_str(),CharacterRig::KnownProp(m)?" [prop]":"");ImGui::PopID();}
                    ImGui::EndChild();ImGui::EndTabItem();
                  }
                  if(ImGui::BeginTabItem("Animations")){
                    ImGui::Checkbox("Character name filter",&onlyFamily);ImGui::InputTextWithHint("##clipsearch","Search animations",clipSearch,sizeof(clipSearch));
                    ImGui::TextDisabled("Original animation playback / GLB library");if(!currentRig.animationAlias.empty())ImGui::TextWrapped("Verified compatible costume clips: %s",currentRig.animationAlias.c_str());
                    auto matchesSearch=[&](const CharacterRig::Clip& c){std::string lower=c.name,query=clipSearch;for(auto& ch:lower)ch=char(std::tolower((unsigned char)ch));for(auto& ch:query)ch=char(std::tolower((unsigned char)ch));return lower.find(query)!=std::string::npos;};
                    if(ImGui::Button("Select matching")){for(int i=0;i<int(clips.size());++i)if(CharacterRig::Compatible(currentRig,clips[i])&&matchesSearch(clips[i]))exportSelection.insert(i);}
                    ImGui::SameLine();if(ImGui::Button("Select all clips")){for(int i=0;i<int(clips.size());++i)if(CharacterRig::Compatible(currentRig,clips[i]))exportSelection.insert(i);}
                    ImGui::SameLine();if(ImGui::Button("Clear"))exportSelection.clear();
                    ImGui::Text("Selected for export: %d",int(exportSelection.size()));
                    ImGui::BeginDisabled(exportSelection.empty()||selectedArchive<0||rigKey.empty());
                    if(ImGui::Button("Export selected clips to one GLB")){auto path=pfd::save_file("Export character animation library",rigKey+"_animations.glb",{"GLB Files","*.glb"}).result();if(!path.empty()){auto r=CharacterRig::Load(allArchives(),*archiveInfos[selectedArchive].arch,rigKey,true);prepareFaceExport(r);std::vector<CharacterRig::Clip> selected;for(int i:exportSelection)if(i>=0&&i<int(clips.size()))selected.push_back(clips[i]);CharacterRig::ExportClipSet(r,selected,path,motionStatus,rootMotion,runtimeUV?0:mouthFrame,runtimeUV?0:lidFrame,neutralEyes||!faceEdits.empty()||faceOverride);}}
                    ImGui::EndDisabled();
                    ImGui::BeginDisabled(selectedArchive<0||rigKey.empty()||currentRig.bones.empty());
                    if(ImGui::Button("Export Godot-ready NPC GLB")){
                        auto path=pfd::save_file("Export Godot character (all original clips)",rigKey+".glb",{"GLB Files","*.glb"}).result();
                        if(!path.empty()){
                            auto r=CharacterRig::Load(allArchives(),*archiveInfos[selectedArchive].arch,rigKey,true);
                            r.runtimeFaceUV=true;r.anatomicalNames=true;
                            // Explicit user-hidden parts and known props are omitted; preserve skeleton and all clips.
                            auto visible=partVisibility;for(auto& mesh:r.meshes)if(CharacterRig::KnownProp(mesh))visible[mesh.name]=false;
                            CharacterRig::FilterParts(r,visible);
                            std::vector<CharacterRig::Clip> selected;for(auto& c:clips)if(CharacterRig::Compatible(r,c))selected.push_back(c);
                            if(selected.empty())CharacterRig::ExportGLB(r,path,motionStatus,nullptr,"",false,0,0,true);
                            else CharacterRig::ExportClipSet(r,selected,path,motionStatus,false,0,0,true);
                        }
                    }
                    ImGui::EndDisabled();
                    ImGui::TextWrapped("Godot-ready: all compatible original clips, in-place root, anatomical aliases, neutral runtime face UVs, no known props. Build a character catalog with godot_npc/build_library.py.");
                    if(ImGui::Checkbox("Root motion (preview / export)",&rootMotion))poseDirty=true;
                    if(!motion.frames.empty()){
                        if(ImGui::Button(motionPlaying?"Pause":"Play")){if(motionTime>=motion.duration)motionTime=0;motionPlaying=!motionPlaying;poseDirty=true;}
                        ImGui::SameLine();if(ImGui::Button("Restart")){motionTime=0;poseDirty=true;}
                        ImGui::SameLine();if(ImGui::Button("Bind pose"))stopMotion();
                        if(!motion.frames.empty()) {if(ImGui::SliderFloat("Time",&motionTime,0.f,motion.duration,"%.3f s")){motionPlaying=false;poseDirty=true;}ImGui::SliderFloat("Speed",&motionSpeed,.1f,2.f,"%.2fx");ImGui::Checkbox("Loop",&motionLoop);
                        if(ImGui::Button("Export animated GLB")&&selectedArchive>=0&&selectedClip>=0&&selectedClip<int(clips.size())){auto& c=clips[selectedClip];auto path=pfd::save_file("Export original animation",rigKey+"_"+c.name+".glb",{"GLB Files","*.glb"}).result();if(!path.empty()){auto r=CharacterRig::Load(allArchives(),*archiveInfos[selectedArchive].arch,rigKey,true);prepareFaceExport(r);CharacterRig::ExportGLB(r,path,motionStatus,&motion,c.name,rootMotion,runtimeUV?0:mouthFrame,runtimeUV?0:lidFrame,neutralEyes||!faceEdits.empty()||faceOverride);}}}
                    }
                    if(!motionStatus.empty())ImGui::TextWrapped("%s",motionStatus.c_str());
                    if(selectedClip>=0 && selectedClip<int(clips.size())){auto& c=clips[selectedClip];ImGui::TextWrapped("%s",c.name.c_str());if(c.valid)ImGui::Text("%.3f s | %.1f FPS | %u intervals",c.duration,c.fps,c.intervals);else ImGui::TextDisabled("Unknown header");
                      if(ImGui::Button("Export raw clip")){auto path=pfd::save_file("Save original ComboAnimBlob",c.name+".bin",{"Binary","*.bin"}).result();if(!path.empty())statusMsg=CharacterRig::SaveRaw(c,path)?"Raw animation saved":"Raw export failed";}}
                    ImGui::BeginChild("ClipList",ImVec2(0,0),false,ImGuiWindowFlags_HorizontalScrollbar);
                    std::string query=clipSearch;for(auto& ch:query)ch=char(std::tolower((unsigned char)ch));auto family=CharacterRig::Family(rigKey);
                    for(int i=0;i<int(clips.size());++i){auto& c=clips[i];std::string lower=c.name;for(auto& ch:lower)ch=char(std::tolower((unsigned char)ch));if(onlyFamily&&(family.empty()||lower.rfind(family+"_",0)!=0)&&(currentRig.animationAlias.empty()||lower.rfind(currentRig.animationAlias+"_",0)!=0))continue;if(lower.find(query)==std::string::npos)continue;ImGui::PushID(i);bool marked=exportSelection.count(i)!=0;ImGui::BeginDisabled(!CharacterRig::Compatible(currentRig,c));if(ImGui::Checkbox("##exportclip",&marked)){if(marked)exportSelection.insert(i);else exportSelection.erase(i);}ImGui::EndDisabled();ImGui::SameLine();if(ImGui::Selectable(c.name.c_str(),selectedClip==i)){
                        stopMotion();selectedClip=i;
                        if(!CharacterRig::Compatible(currentRig,c))motionStatus="Clip does not match selected skeleton";
                        else {motion=ComboAnimation::Load(c);if(motion.frames.empty())motionStatus=motion.error;else {motionPlaying=true;poseDirty=true;motionStatus="Decoded "+std::to_string(motion.frames.size())+" original poses";}}
                    }ImGui::PopID();}
                    ImGui::EndChild();ImGui::EndTabItem();
                  }
                  if(ImGui::BeginTabItem("Transfer")){
                    ImGui::BeginChild("TransferControls",ImVec2(0,0),false);
                    auto targetRoles=RigTransfer::Roles(currentRig);
                    ImGui::TextWrapped("Retarget: anatomical bind-pose profiles; rotation transfer, target proportions retained. No foot IK. Unsupported skeletons are blocked.");
                    ImGui::Text("Mapped target bones: %d",int(targetRoles.size()));
                    ImGui::Checkbox("Transfer root translation",&transferRoot);
                    const char* known[]={"Peter_Rig_Geo","Lois_Rig_Geo","Meg_Rig_Geo","Chris_Rig_Geo","Stewie_Rig_Geo","Brian_Rig_Geo","MortGoldman_Rig_Geo","MortGoldmanNPC_Rig_Geo","MortGoldmanPirate_Rig_Geo","Quagmire_Rig_Geo","CarterPewterschmidt_Rig_Geo","Herbert_Rig_Geo","Consuela_Rig_Geo","Cleveland_Rig_Geo"};
                    if(ImGui::BeginCombo("Source model",transferSource.name.empty()?"Choose source":transferSource.name.c_str())){
                        for(auto name:known)if(ImGui::Selectable(name,transferSource.name==name)){transferSource={};for(auto& x:npcIndex)if(x.first==name){auto r=CharacterRig::Load(allArchives(),*archiveInfos[x.second].arch,x.first,false);if(RigTransfer::Get(r)){transferSource=std::move(r);break;}}if(transferSource.bones.empty())motionStatus="Source model/profile not available";}
                        ImGui::EndCombo();}
                    ImGui::InputTextWithHint("##transfersearch","Search source clips",transferSearch,sizeof(transferSearch));
                    if(!targetRoles.empty()&&RigTransfer::Get(transferSource)){
                        if(ImGui::BeginCombo("Source clip","Choose clip to retarget")){for(auto& c:clips)if(CharacterRig::Compatible(transferSource,c)&&lowerName(c.name).find(lowerName(transferSearch))!=std::string::npos)if(ImGui::Selectable(c.name.c_str())){auto decoded=ComboAnimation::Load(c);auto next=RigTransfer::Retarget(transferSource,currentRig,decoded,transferRoot);if(next.frames.empty())motionStatus=next.error;else{stopMotion();selectedClip=-1;motion=std::move(next);generatedName="Retarget_"+c.name;motionPlaying=true;poseDirty=true;motionStatus=generatedName;}}ImGui::EndCombo();}
                    }
                    ImGui::Separator();ImGui::TextWrapped("Upper-body layer: keep current clip as base, then select an upper-body clip for this skeleton. Chest, head and arms blend; legs remain unchanged.");
                    if(ImGui::Button("Capture current clip as base")&&RigTransfer::Valid(motion,currentRig)){layerBase=motion;layerRig=currentRig.id;}
                    ImGui::SliderFloat("Upper-body weight",&layerWeight,0,1);
                    if(layerRig==currentRig.id&&!layerBase.frames.empty()&&!targetRoles.empty()){
                        if(ImGui::BeginCombo("Upper-body clip","Choose compatible clip")){for(auto& c:clips)if(CharacterRig::Compatible(currentRig,c)&&lowerName(c.name).find(lowerName(transferSearch))!=std::string::npos)if(ImGui::Selectable(c.name.c_str())){auto a=RigTransfer::UpperLayer(currentRig,layerBase,ComboAnimation::Load(c),layerWeight);if(a.frames.empty())motionStatus=a.error;else{stopMotion();selectedClip=-1;motion=std::move(a);generatedName="Layer_"+c.name;motionPlaying=true;poseDirty=true;motionStatus=generatedName;}}ImGui::EndCombo();}
                    }
                    if(!motion.frames.empty()){if(ImGui::Button(motionPlaying?"Pause preview":"Play preview")){if(motionTime>=motion.duration)motionTime=0;motionPlaying=!motionPlaying;poseDirty=true;}if(ImGui::SliderFloat("Preview time",&motionTime,0,motion.duration)){motionPlaying=false;poseDirty=true;}
                        if(!generatedName.empty()&&ImGui::Button("Export transferred / layered GLB")&&selectedArchive>=0){auto path=pfd::save_file("Export generated clip",rigKey+"_"+generatedName+".glb",{"GLB","*.glb"}).result();if(!path.empty()){auto r=CharacterRig::Load(allArchives(),*archiveInfos[selectedArchive].arch,rigKey,true);prepareFaceExport(r);CharacterRig::ExportGLB(r,path,motionStatus,&motion,generatedName,rootMotion,runtimeUV?0:mouthFrame,runtimeUV?0:lidFrame,neutralEyes);}}
                    }
                    if(!motionStatus.empty())ImGui::TextWrapped("%s",motionStatus.c_str());
                    ImGui::EndChild();ImGui::EndTabItem();
                  }
                  ImGui::EndTabBar();
                }
                ImGui::EndChild();
                ImGui::SameLine();

                // Right Content: Viewport
                ImGui::BeginChild("SkelViewportContainer", ImVec2(0,0), false, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
                if (ImGui::Button("Fit / Reset (F)")) skeletalViewer.Fit(skeletalModels, skeletalVisibility, skvh > 0 ? float(skvw)/skvh : 1.3f);
                ImGui::SameLine(); ImGui::TextDisabled("LMB/MMB orbit | RMB pan | Wheel zoom");
                int parts=0, textured=0;
                for (const auto& g : skeletalModels) if (skeletalVisibility[g.first]) for (const auto& m : g.second) { ++parts; if(m.hasValidTexture) ++textured; }
                ImGui::Text("Textured parts: %d / %d", textured, parts);
                ImVec2 size = ImGui::GetContentRegionAvail();
                updateViewport((int)size.x, (int)size.y, skelViewportTex, skelViewportFbo, skelViewportDepth, skvw, skvh);
                if (skvw > 0 && skvh > 0) {
                    glBindFramebuffer(GL_FRAMEBUFFER, skelViewportFbo);
                    glViewport(0, 0, skvw, skvh);
                    glClearColor(0.12f, 0.1f, 0.1f, 1.0f);
                    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
                    bool hovered = ImGui::IsWindowHovered();
                    ImVec2 vpStart = ImGui::GetCursorScreenPos();
                    hovered = hovered && ImGui::IsMouseHoveringRect(vpStart, ImVec2(vpStart.x+size.x, vpStart.y+size.y));
                    if (hovered && !skeletalViewer.isFlyMode) {
                        skeletalViewer.HandleOrbit(true, deltaTime);
                        if (ImGui::IsKeyPressed(ImGuiKey_F)) skeletalViewer.Fit(skeletalModels, skeletalVisibility, float(skvw)/skvh);
                        if (!skeletalViewer.GetCamera().orbitMode) skeletalViewer.HandleInput(deltaTime);
                    }
                    if (ImGui::IsKeyPressed(ImGuiKey_Z) && (hovered || skeletalViewer.isFlyMode)) {
                        skeletalViewer.isFlyMode = !skeletalViewer.isFlyMode;
                        glfwSetInputMode(window, GLFW_CURSOR, skeletalViewer.isFlyMode ? GLFW_CURSOR_DISABLED : GLFW_CURSOR_NORMAL);
                        if (skeletalViewer.isFlyMode) skeletalViewer.GetCamera().orbitMode = false;
                    }
                    if (skeletalViewer.isFlyMode && (ImGui::IsKeyPressed(ImGuiKey_Escape) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter))) {
                        skeletalViewer.isFlyMode = false; glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_NORMAL);
                    }
                    if (ImGui::IsKeyPressed(ImGuiKey_O) && (hovered || skeletalViewer.isFlyMode)) skeletalViewer.GetCamera().orbitMode = !skeletalViewer.GetCamera().orbitMode;
                    if (ImGui::IsKeyDown(ImGuiKey_KeypadAdd)) skeletalViewer.movementSpeed += 100.0f * deltaTime;
                    if (ImGui::IsKeyDown(ImGuiKey_KeypadSubtract)) skeletalViewer.movementSpeed -= 100.0f * deltaTime;
                    if (skeletalViewer.movementSpeed < 1.0f) skeletalViewer.movementSpeed = 1.0f;
                    if (skeletalViewer.isFlyMode) skeletalViewer.HandleInput(deltaTime);
                    if(!rigKey.empty()&&skeletalModels.count(rigKey)){
                        if(motionPlaying&&!motion.frames.empty()){motionTime+=deltaTime*motionSpeed;if(motionTime>=motion.duration){if(motionLoop&&motion.duration>0)motionTime=std::fmod(motionTime,motion.duration);else {motionTime=motion.duration;motionPlaying=false;}}poseDirty=true;}
                        if(autoBlink)blinkElapsed+=std::min(deltaTime,.1f);int effectiveLid=autoBlink?GeometryCommon::BlinkFrame(blinkElapsed,lidFrame,blinkInterval):lidFrame;if(lastBlink!=effectiveLid){lastBlink=effectiveLid;poseDirty=true;}
                        int effectiveMouth=lipPreview&&!lipTrack.cues.empty()?LipSync::FrameAt(lipTrack,lipPosition+lipOffset/1000.f,lipMapping):mouthFrame;
                        if(lastLip!=effectiveMouth){lastLip=effectiveMouth;poseDirty=true;}if(boneSpeech.Ready(currentRig)&&lipPreview)poseDirty=true;
                        if(poseDirty){animatedGlobals=ComboAnimation::Pose(currentRig,motion,motionTime,rootMotion);if(animatedGlobals.empty()&&neutralEyes)animatedGlobals=CharacterRig::NeutralEyeGlobals(currentRig);if(faceOverride||!faceEdits.empty()){auto edited=editedFace();if(!faceOverride){edited.faceBones.clear();for(auto& e:faceEdits)edited.faceBones.push_back(e.first);}animatedGlobals=CharacterRig::OverlayFace(currentRig,animatedGlobals,edited);}if(lipPreview&&boneSpeech.Ready(currentRig)&&!lipTrack.cues.empty())animatedGlobals=RigTransfer::SpeechPose(currentRig,boneSpeech,animatedGlobals,speechGain*RigTransfer::SpeechWeight(LipSync::ShapeAt(lipTrack,lipPosition+lipOffset/1000.f)));std::vector<glm::mat4> skin;for(size_t i=0;i<animatedGlobals.size();++i)skin.push_back(animatedGlobals[i]*currentRig.bones[i].inverseBind);if(!skeletalViewer.UpdateSkinned(rigKey,skeletalModels.at(rigKey),skin,effectiveMouth,effectiveLid,gazeX,gazeY)){motionPlaying=false;motionStatus="Mesh skin weights unsupported";animatedGlobals.clear();}poseDirty=false;}
                    }
                    skeletalViewer.Render(skvw, skvh, skeletalVisibility,partVisibility);
                    glBindFramebuffer(GL_FRAMEBUFFER, 0);
                    ImGui::Image((void*)(intptr_t)skelViewportTex, size, ImVec2(0, 1), ImVec2(1, 0));
                    if(showBones && !currentRig.bones.empty()){
                        ImVec2 origin=ImGui::GetItemRectMin(), end=ImGui::GetItemRectMax();auto* draw=ImGui::GetWindowDrawList();draw->PushClipRect(origin,end,true);
                        auto& cam=skeletalViewer.GetCamera();glm::mat4 vp=cam.GetProjectionMatrix(float(skvw)/skvh)*cam.GetViewMatrix();
                        auto project=[&](int i,ImVec2& pt){glm::vec4 q=vp*(animatedGlobals.size()==currentRig.bones.size()?animatedGlobals[i][3]:currentRig.bones[i].global[3]);if(q.w<=0.00001f)return false;q/=q.w;if(q.z<-1||q.z>1)return false;pt=ImVec2(origin.x+(q.x*.5f+.5f)*size.x,origin.y+(.5f-q.y*.5f)*size.y);return std::isfinite(pt.x)&&std::isfinite(pt.y);};
                        for(int i=0;i<int(currentRig.bones.size());++i){ImVec2 a,b; if(!project(i,a))continue;int parent=currentRig.bones[i].parent;ImU32 col=i==selectedBone?IM_COL32(255,115,45,255):IM_COL32(90,240,185,230);if(parent>=0&&project(parent,b))draw->AddLine(a,b,col,i==selectedBone?3.f:1.5f);draw->AddCircleFilled(a,i==selectedBone?5.f:2.8f,col);if(showBoneNumbers||i==selectedBone){char label[16];snprintf(label,sizeof(label),"%d",i);draw->AddText(ImVec2(a.x+4,a.y-5),col,label);}}
                        draw->PopClipRect();
                    }
                    ImVec2 overlayPos = ImVec2(ImGui::GetItemRectMin().x + 10, ImGui::GetItemRectMin().y + 10);
                    ImGui::SetCursorScreenPos(overlayPos);
                    ImGui::BeginGroup();
                    ImGui::TextColored(ImVec4(1.0f, 0.8f, 0.4f, 1), skeletalViewer.isFlyMode ? "FLY MODE ACTIVE" : "SKELETAL VIEWER");
                    ImGui::Text("Camera: %s", skeletalViewer.GetCamera().orbitMode ? "Orbit" : "Free");
                    ImGui::Text("Speed: %.1f", skeletalViewer.movementSpeed);
                    ImGui::EndGroup();
                }
                ImGui::EndChild();
                ImGui::EndTabItem();
            }

            if (ImGui::BeginTabItem("Object Viewer")) {
                activeTab = 2;
                // Search the model catalogue independently from level loading.
                ImGui::BeginChild("ObjSidebar", ImVec2(390, 0), true);
                ImGui::Text("Standalone models: %zu",propCatalog.size());
                ImGui::InputTextWithHint("##props","Find object: Chair, Couch, Table...",propSearch,sizeof(propSearch));
                const char* cats[]={"All","interior","street","foliage","gameplay","vehicle"};
                ImGui::Combo("Category",&propCategory,cats,6);
                auto matchesProp=[&](const PropLibrary::Item& p){return (propCategory==0||p.category==cats[propCategory])&&lowerName(p.name).find(lowerName(propSearch))!=std::string::npos;};
                ImGui::BeginChild("PropResults",ImVec2(0,ImGui::GetContentRegionAvail().y*.43f),true,ImGuiWindowFlags_HorizontalScrollbar);
                for(int i=0;i<int(propCatalog.size());++i){auto& p=propCatalog[i];if(!matchesProp(p))continue;ImGui::PushID(i);
                    if(ImGui::Selectable(p.name.c_str(),propSelection==i)){
                        propSelection=i;auto m=PropLibrary::Load(allArchives(),p);objectModels.clear();objectVisibility.clear();
                        if(!m.parts.empty()){if(p.category=="vehicle"){for(auto& part:m.parts){auto key=part.nodeGroup;objectModels[key].push_back(std::move(part));objectVisibility[key]=true;}}else{objectModels[p.name]=std::move(m.parts);objectVisibility[p.name]=true;}}
                        objectViewer.LoadMeshes(objectModels);objectViewer.Fit(objectModels,objectVisibility,objvh>0?float(objvw)/objvh:1.3f);
                        statusMsg=p.name+": skipped "+std::to_string(m.skipped)+" parts; "+m.detail;
                    }
                    if(ImGui::IsItemHovered())ImGui::SetTooltip("%s | %s",p.category.c_str(),p.archive->ArchivePath.c_str());ImGui::PopID();
                }
                ImGui::EndChild();
                ImGui::BeginDisabled(propSelection<0||objectModels.empty());
                if(ImGui::Button("Export selected object GLB")){auto& p=propCatalog[propSelection];auto file=pfd::save_file("Export object",PropLibrary::FileName(p),{"GLB","*.glb"}).result();if(!file.empty()){auto m=PropLibrary::Load(allArchives(),p);PropLibrary::Export(m,fs::u8path(file),statusMsg);}}
                ImGui::EndDisabled();
                ImGui::BeginDisabled(propCatalog.empty());
                if(ImGui::Button("Batch export filtered objects")){auto dir=pfd::select_folder("Export separate GLB objects", ".").result();if(!dir.empty()){std::vector<PropLibrary::Item> selected;for(auto& p:propCatalog)if(matchesProp(p))selected.push_back(p);PropLibrary::ExportAll(allArchives(),selected,fs::u8path(dir),statusMsg);}}
                ImGui::EndDisabled();
                if(ImGui::Button("Fit / reset object camera"))objectViewer.Fit(objectModels,objectVisibility,objvh>0?float(objvw)/objvh:1.3f);
                ImGui::TextWrapped("Batch export writes a separate GLB per Model ID with a catalog TSV. Large batches may take time.");
                ImGui::Separator();
                float availH = ImGui::GetContentRegionAvail().y;
                ImGui::TextColored(ImVec4(0.4f, 0.8f, 1.0f, 1.0f), "Archives in Folder:");
                ImGui::Separator();
                ImGui::BeginChild("ObjArchivesScroll", ImVec2(0, availH * 0.24f), false);
                for (int i = 0; i < (int)archiveInfos.size(); ++i) {
                    if (ImGui::Selectable((archiveInfos[i].arch->SectionName + "##obj").c_str(), selectedArchive == i)) {
                        selectedArchive = i; loadSelectedMap(i);
                    }
                }
                ImGui::EndChild();
                ImGui::Spacing(); ImGui::Separator();
                ImGui::TextColored(ImVec4(0.4f, 1.0f, 1.0f, 1.0f), "Object Groups:");
                if (!objectModels.empty()) {
                    if (ImGui::Button("Select All##obj", ImVec2(ImGui::GetContentRegionAvail().x * 0.48f, 0))) {
                        for (auto& pair : objectVisibility) pair.second = true;
                    }
                    ImGui::SameLine();
                    if (ImGui::Button("Deselect##obj", ImVec2(ImGui::GetContentRegionAvail().x, 0))) {
                        for (auto& pair : objectVisibility) pair.second = false;
                    }
                    ImGui::BeginChild("ObjGroupsScroll", ImVec2(0, 0), false, ImGuiWindowFlags_HorizontalScrollbar);
                    for (auto& pair : objectVisibility) {
                        ImGui::Checkbox(pair.first.c_str(), &pair.second);
                    }
                    ImGui::EndChild();
                } else ImGui::TextDisabled("Load an archive to see objects");
                ImGui::EndChild();
                ImGui::SameLine();

                // Right Content: Viewport
                ImGui::BeginChild("ObjViewportContainer");
                ImVec2 size = ImGui::GetContentRegionAvail();
                updateViewport((int)size.x, (int)size.y, objViewportTex, objViewportFbo, objViewportDepth, objvw, objvh);
                if (objvw > 0 && objvh > 0) {
                    glBindFramebuffer(GL_FRAMEBUFFER, objViewportFbo);
                    glViewport(0, 0, objvw, objvh);
                    glClearColor(0.1f, 0.12f, 0.1f, 1.0f);
                    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
                    bool hovered = ImGui::IsWindowHovered();
                    if (hovered && !objectViewer.isFlyMode) {
                        auto& cam = objectViewer.GetCamera();
                        if ((ImGui::IsMouseDown(ImGuiMouseButton_Left) || ImGui::IsMouseDown(ImGuiMouseButton_Middle)) && !io.KeyShift) {
                            cam.yaw += io.MouseDelta.x * 0.5f; cam.pitch = std::clamp(cam.pitch-io.MouseDelta.y*0.5f,-89.f,89.f);
                        }
                        if (ImGui::IsMouseDown(ImGuiMouseButton_Right) || (ImGui::IsMouseDown(ImGuiMouseButton_Middle) && io.KeyShift)) {
                            float speed = cam.distance * 0.001f;
                            glm::vec3 fwd = glm::normalize(glm::vec3(cos(glm::radians(cam.yaw)) * cos(glm::radians(cam.pitch)), sin(glm::radians(cam.pitch)), sin(glm::radians(cam.yaw)) * cos(glm::radians(cam.pitch))));
                            glm::vec3 rgt = glm::normalize(glm::cross(fwd, glm::vec3(0, 1, 0)));
                            glm::vec3 up = glm::normalize(glm::cross(rgt, fwd));
                            cam.target -= rgt * io.MouseDelta.x * speed; cam.target += up * io.MouseDelta.y * speed;
                        }
                        cam.distance -= io.MouseWheel * (cam.distance * 0.1f);
                        if (cam.distance < 0.1f) cam.distance = 0.1f;
                        objectViewer.HandleInput(deltaTime);
                    }
                    if (ImGui::IsKeyPressed(ImGuiKey_Z) && (hovered || objectViewer.isFlyMode)) {
                        objectViewer.isFlyMode = !objectViewer.isFlyMode;
                        glfwSetInputMode(window, GLFW_CURSOR, objectViewer.isFlyMode ? GLFW_CURSOR_DISABLED : GLFW_CURSOR_NORMAL);
                        if (objectViewer.isFlyMode) objectViewer.GetCamera().orbitMode = false;
                    }
                    if (objectViewer.isFlyMode && (ImGui::IsKeyPressed(ImGuiKey_Escape) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter))) {
                        objectViewer.isFlyMode = false; glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_NORMAL);
                    }
                    if (ImGui::IsKeyPressed(ImGuiKey_O) && (hovered || objectViewer.isFlyMode)) objectViewer.GetCamera().orbitMode = !objectViewer.GetCamera().orbitMode;
                    if (ImGui::IsKeyDown(ImGuiKey_KeypadAdd)) objectViewer.movementSpeed += 100.0f * deltaTime;
                    if (ImGui::IsKeyDown(ImGuiKey_KeypadSubtract)) objectViewer.movementSpeed -= 100.0f * deltaTime;
                    if (objectViewer.movementSpeed < 1.0f) objectViewer.movementSpeed = 1.0f;
                    if (objectViewer.isFlyMode) objectViewer.HandleInput(deltaTime);
                    objectViewer.Render(objvw, objvh, objectVisibility);
                    glBindFramebuffer(GL_FRAMEBUFFER, 0);
                    ImGui::Image((void*)(intptr_t)objViewportTex, size, ImVec2(0, 1), ImVec2(1, 0));
                    ImVec2 overlayPos = ImVec2(ImGui::GetItemRectMin().x + 10, ImGui::GetItemRectMin().y + 10);
                    ImGui::SetCursorScreenPos(overlayPos);
                    ImGui::BeginGroup();
                    ImGui::TextColored(ImVec4(0.4f, 1.0f, 1.0f, 1), objectViewer.isFlyMode ? "FLY MODE ACTIVE" : "OBJECT VIEWER");
                    ImGui::Text("Camera: %s", objectViewer.GetCamera().orbitMode ? "Orbit" : "Free");
                    ImGui::Text("Speed: %.1f", objectViewer.movementSpeed);
                    ImGui::EndGroup();
                }
                ImGui::EndChild();
                ImGui::EndTabItem();
            }
            ImGui::EndTabBar();
        }

        ImGui::End(); // MainDock

        ImGui::Render();
        int display_w, display_h;
        glfwGetFramebufferSize(window, &display_w, &display_h);
        glViewport(0, 0, display_w, display_h);
        glClearColor(0, 0, 0, 1);
        glClear(GL_COLOR_BUFFER_BIT);
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

        glfwSwapBuffers(window);
    }

    lipPlayer.Stop();rhubarbJob.Cancel();
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();

    if (viewportTex) glDeleteTextures(1, &viewportTex);
    if (viewportDepth) glDeleteRenderbuffers(1, &viewportDepth);
    if (viewportFbo) glDeleteFramebuffers(1, &viewportFbo);
    
    if (skelViewportTex) glDeleteTextures(1, &skelViewportTex);
    if (skelViewportDepth) glDeleteRenderbuffers(1, &skelViewportDepth);
    if (skelViewportFbo) glDeleteFramebuffers(1, &skelViewportFbo);
    
    if (objViewportTex) glDeleteTextures(1, &objViewportTex);
    if (objViewportDepth) glDeleteRenderbuffers(1, &objViewportDepth);
    if (objViewportFbo) glDeleteFramebuffers(1, &objViewportFbo);

    // Release GPU objects while their OpenGL context still exists.
    viewer.Release(); skeletalViewer.Release(); objectViewer.Release();
    glfwDestroyWindow(window);
    glfwTerminate();

    return 0;
}
