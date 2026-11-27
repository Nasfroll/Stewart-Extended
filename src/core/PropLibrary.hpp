// Stewart Extended, GPL-3.0-or-later. Individual static models, not map placement.
#pragma once
#include "GeometryCommon.hpp"
#include <filesystem>
namespace PropLibrary {
using Archives=std::vector<std::shared_ptr<HoLib::Archive>>;
struct Item { std::shared_ptr<HoLib::Archive> archive; size_t index; std::string name, category; uint64_t id; };
struct Model { std::vector<GeometryCommon::MeshData> parts; size_t skipped=0; std::string detail; };
std::vector<Item> Catalog(const Archives& all);
Model Load(const Archives& all,const Item& item);
bool Export(const Model& model,const std::filesystem::path& path,std::string& status);
size_t ExportAll(const Archives& all,const std::vector<Item>& items,const std::filesystem::path& dir,std::string& status);
std::string FileName(const Item& item);
}
