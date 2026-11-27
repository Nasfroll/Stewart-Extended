cmake_minimum_required(VERSION 3.14)
project(Stewart VERSION 0.7.3 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Dependencies in deps/
set(GLFW_DIR ${CMAKE_CURRENT_SOURCE_DIR}/deps/glfw)
set(IMGUI_DIR ${CMAKE_CURRENT_SOURCE_DIR}/deps/imgui)
set(STB_DIR ${CMAKE_CURRENT_SOURCE_DIR}/deps/stb)
set(GLM_DIR ${CMAKE_CURRENT_SOURCE_DIR}/deps/glm)

option(STEWART_HEADLESS "Build CLI tools without GLFW/OpenGL viewer" OFF)

# Dependencies are pinned by the upstream Git submodule entries.
set(STEWART_REQUIRED_FILES "${GLM_DIR}/CMakeLists.txt" "${STB_DIR}/stb_image_write.h")
if(NOT STEWART_HEADLESS)
    list(APPEND STEWART_REQUIRED_FILES "${GLFW_DIR}/CMakeLists.txt" "${IMGUI_DIR}/imgui.cpp" "${CMAKE_CURRENT_SOURCE_DIR}/deps/pfd/portable-file-dialogs.h")
endif()
foreach(required IN LISTS STEWART_REQUIRED_FILES)
    if(NOT EXISTS "${required}")
        message(FATAL_ERROR "Missing ${required}. Run git submodule update --init --recursive in the repository checkout.")
    endif()
endforeach()

# GLFW
if(NOT STEWART_HEADLESS)
set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
add_subdirectory(${GLFW_DIR} EXCLUDE_FROM_ALL)
endif()

# GLM
add_subdirectory(${GLM_DIR} EXCLUDE_FROM_ALL)

# ImGui
if(NOT STEWART_HEADLESS)
file(GLOB IMGUI_SOURCES
    ${IMGUI_DIR}/imgui.cpp
    ${IMGUI_DIR}/imgui_draw.cpp
    ${IMGUI_DIR}/imgui_tables.cpp
    ${IMGUI_DIR}/imgui_widgets.cpp
    ${IMGUI_DIR}/backends/imgui_impl_glfw.cpp
    ${IMGUI_DIR}/backends/imgui_impl_opengl3.cpp
)

# Source files
file(GLOB_RECURSE SOURCES 
    "src/app/*.cpp"
    "src/core/*.cpp"
    "src/thirdparty/*.cpp"
    "src/resources/*.rc"
)

# Headers for IDE visibility
file(GLOB_RECURSE HEADERS
    "src/app/*.hpp"
    "src/core/*.hpp"
    "src/thirdparty/*.h"
    "src/resources/*.h"
)

# Build the main executable as a WIN32 app (no console)
add_executable(Stewart WIN32 ${SOURCES} ${HEADERS} ${IMGUI_SOURCES})

# Links
target_link_libraries(Stewart PRIVATE glfw glm::glm)

if(WIN32)
    target_link_libraries(Stewart PRIVATE opengl32 winmm)
endif()

# Search paths for headers
target_include_directories(Stewart PRIVATE 
    src/app
    src/core
    src/thirdparty
    src/resources
    ${IMGUI_DIR} 
    ${IMGUI_DIR}/backends
    ${STB_DIR}
    deps/pfd
)

if(MSVC)
    # Allows us to keep using 'int main()' while being a WIN32 windowed app
    set_target_properties(Stewart PROPERTIES LINK_FLAGS "/ENTRY:mainCRTStartup")
endif()

endif() # STEWART_HEADLESS

# Optional standalone retarget batch utility; does not change the default viewer build.
add_executable(StewartLocomotion EXCLUDE_FROM_ALL tests/export_locomotion_v065.cpp
    src/core/HoLib.cpp src/core/CharacterRig.cpp src/core/GeometryCommon.cpp
    src/core/DdsConverter.cpp src/core/ComboAnimation.cpp src/core/LipSync.cpp
    src/core/SkeletalExporter.cpp)
target_include_directories(StewartLocomotion PRIVATE src/core ${STB_DIR})
target_link_libraries(StewartLocomotion PRIVATE glm::glm)

# Headless prop extractor for batch exports without opening the GUI.
add_executable(StewartProps tests/export_props_v070.cpp src/core/HoLib.cpp src/core/GeometryCommon.cpp src/core/ObjectExporter.cpp src/core/MapExporter.cpp src/core/PropLibrary.cpp src/core/DdsConverter.cpp src/core/VehicleLibrary.cpp src/core/SkeletalExporter.cpp)
target_include_directories(StewartProps PRIVATE src/core ${STB_DIR})

add_executable(StewartVehicles tests/export_vehicles_v072.cpp src/core/HoLib.cpp src/core/GeometryCommon.cpp src/core/ObjectExporter.cpp src/core/MapExporter.cpp src/core/PropLibrary.cpp src/core/DdsConverter.cpp src/core/VehicleLibrary.cpp src/core/SkeletalExporter.cpp)
target_include_directories(StewartVehicles PRIVATE src/core ${STB_DIR})

# Batch NPC export using the existing experimental regression utility.
add_executable(StewartNPC EXCLUDE_FROM_ALL tests/export_npc_v06.cpp
    src/core/HoLib.cpp src/core/GeometryCommon.cpp src/core/CharacterRig.cpp
    src/core/ComboAnimation.cpp src/core/SkeletalExporter.cpp src/core/DdsConverter.cpp)
target_include_directories(StewartNPC PRIVATE src/core ${STB_DIR})
target_link_libraries(StewartNPC PRIVATE glm::glm)
if(WIN32)
    target_link_libraries(StewartLocomotion PRIVATE winmm)
endif()
