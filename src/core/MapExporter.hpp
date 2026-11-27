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
#include "GeometryCommon.hpp"
#include <map>

namespace MapExporter {

bool WriteGroupGLB(
    const std::string& outputPath,
    const std::map<std::string, std::vector<GeometryCommon::MeshData>>& groups,
    std::string& statusOut, bool embedTextures=false);

} // namespace MapExporter
