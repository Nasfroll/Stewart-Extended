// Stewart Extended, GPL-3.0-or-later.
#include "PropLibrary.hpp"
#include "ObjectExporter.hpp"
#include "VehicleLibrary.hpp"
#include "MapExporter.hpp"
#include <fstream>
#include <sstream>
#include <set>
#include <cctype>
namespace PropLibrary {
namespace fs=std::filesystem;
using namespace GeometryCommon;
using HoLib::AssetType;
static std::string Lower(std::string s){for(auto& c:s)c=char(std::tolower((unsigned char)c));return s;}
static std::string Category(const std::string& name){auto s=Lower(name);if(s.find("bsp_")!=std::string::npos)return {};if(s.rfind("intobj_",0)==0||s.rfind("furniture_",0)==0)return "interior";if(s.rfind("extobj_",0)==0||s.rfind("stobj_",0)==0)return "street";if(s.rfind("foliage_",0)==0)return "foliage";if(s.rfind("gameplay_",0)==0)return "gameplay";return {};}
static const HoLib::AssetEntry* Geo(const Archives& a,uint64_t id,const HoLib::Archive** ar){auto g=FindAssetByIDAndType(a,id,(uint32_t)AssetType::StaticGeometry,ar);return g?g:FindAssetByIDAndType(a,id,(uint32_t)AssetType::StaticGeom,ar);}
std::vector<Item> Catalog(const Archives& all){std::vector<Item> out;std::set<uint64_t> seen;for(auto& a:all)for(size_t i=0;i<a->Assets.size();++i){auto& e=a->Assets[i];if(e.AssetType!=(uint32_t)AssetType::Model)continue;auto cat=VehicleLibrary::Supported(e.AssetID)?std::string("vehicle"):Category(e.Name);if(cat.empty()||seen.count(e.AssetID))continue;auto bytes=ReadAssetBytes(*a,e);bool has=false,rig=false;for(size_t o=0;o+8<=bytes.size();o+=4){auto id=ReadAddressLE(bytes,o);if(!id)continue;if(Geo(all,id,nullptr))has=true;if(FindAssetByIDAndType(all,id,(uint32_t)AssetType::SkinGeometry)||FindAssetByIDAndType(all,id,(uint32_t)AssetType::SkeletonBlob))rig=true;}if((has&&!rig)||cat=="vehicle"){seen.insert(e.AssetID);out.push_back({a,i,e.Name,cat,e.AssetID});}}std::sort(out.begin(),out.end(),[](auto& a,auto& b){return a.name<b.name;});return out;}
Model Load(const Archives& all,const Item& item){Model out;auto& e=item.archive->Assets.at(item.index);if(item.category=="vehicle"){auto v=VehicleLibrary::Load(all,*item.archive,e);out.parts=std::move(v.parts);out.skipped=v.skipped;out.detail=v.report;return out;}auto b=ReadAssetBytes(*item.archive,e);std::set<uint64_t> seen;std::ostringstream log;for(size_t o=0;o+8<=b.size();o+=4){auto id=ReadAddressLE(b,o);if(!id||seen.count(id))continue;const HoLib::Archive* ar=nullptr;auto g=Geo(all,id,&ar);if(!g||!ar)continue;seen.insert(id);MeshData m;m.name=g->Name+"_"+ToHexID(id);if(ObjectExporter::ParseStaticGeometry(all,*ar,*g,m,log,true))out.parts.push_back(std::move(m));else ++out.skipped;}return out;}
std::string FileName(const Item& i){std::string s=i.name;for(auto& c:s)if(!std::isalnum((unsigned char)c)&&c!='_'&&c!='-')c='_';if(s.size()>120)s.resize(120);return s+"_"+ToHexID(i.id)+".glb";}
bool Export(const Model& model,const fs::path& path,std::string& status){if(model.parts.empty()){status="No supported static geometry";return false;}std::map<std::string,std::vector<MeshData>> groups;groups["prop"]=model.parts;auto ok=MapExporter::WriteGroupGLB(path.string(),groups,status,true);if(ok)status="Exported "+std::to_string(model.parts.size())+" parts, skipped "+std::to_string(model.skipped)+(model.detail.empty()?"":"; "+model.detail);return ok;}
size_t ExportAll(const Archives& all,const std::vector<Item>& items,const fs::path& dir,std::string& status){fs::create_directories(dir);std::ofstream csv(dir/"objects.tsv");csv<<"id\tname\tcategory\tarchive\tfile\tparts\tskipped\tstatus\n";size_t ok=0;for(auto& item:items){auto m=Load(all,item);std::string relative=item.category+"/"+FileName(item),result;bool success=Export(m,dir/fs::u8path(relative),result);if(success)++ok;csv<<ToHexID(item.id)<<'\t'<<item.name<<'\t'<<item.category<<'\t'<<fs::path(item.archive->ArchivePath).filename().string()<<'\t'<<(success?relative:"")<<'\t'<<m.parts.size()<<'\t'<<m.skipped<<'\t'<<result<<'\n';csv.flush();}status="Exported "+std::to_string(ok)+" / "+std::to_string(items.size())+" objects; see objects.tsv";return ok;}
}
