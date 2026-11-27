// Stewart Extended, GPL-3.0-or-later.
#pragma once
#include "GeometryCommon.hpp"
namespace VehicleLibrary {
using Archives=std::vector<std::shared_ptr<HoLib::Archive>>;
// Only reviewed Model IDs are enabled; new IDs need explicit LOD inspection.
bool Supported(uint64_t id);
struct Result { std::vector<GeometryCommon::MeshData> parts; size_t skipped=0; std::string report; };
Result Load(const Archives&,const HoLib::Archive&,const HoLib::AssetEntry&);
}
