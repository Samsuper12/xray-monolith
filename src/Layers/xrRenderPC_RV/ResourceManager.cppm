module;
#include "render_stub.hpp"
#include <FS.h>
#include <Fmesh.h>
#include <LocatorAPI.h>
#include <memory>
#include <unordered_map>
#include <vulkan_main.hpp>
export module RV.ResourceManager;
import xr.Core;
import RV.HW;
import RV.Utils;

static constexpr bool bAllowChildrenDuplicate = true;

struct ModelDef {
  std::string name;
  // vkRender_Visual* model;
  u32 refs;

  ModelDef() {
    refs = 0;
    // model = 0;
  }
};

export struct IResource {
  std::string name;
  std::filesystem::path path;
  enum class ResourceType { None, Texture, RenderPass, Shader, Model} resourceType;

  IResource(const std::string &name, const std::filesystem::path path,
            ResourceType type)
      : name(name), path(path), resourceType(type), isLoaded(false) {}
  virtual ~IResource() {}

  // size_t CPUSize;
  // size_t GPUSize;
  bool isLoaded;
  // usedInLastFrame
  // usedInLast10Frames?

  virtual auto Load() -> bool = 0;
  virtual auto Unload() -> void = 0;
};

export class CResourceManager {

public:
  //std::vector<ModelDef> models;
  std::unordered_map<std::string, size_t> modelIndices;

  std::unordered_map<std::string, std::shared_ptr<IResource>> textures;
  std::unordered_map<std::string, std::shared_ptr<IResource>> shaders;
  std::unordered_map<std::string, std::shared_ptr<IResource>> renderPasses;
  std::unordered_map<std::string, std::shared_ptr<IResource>> models;

  CResourceManager() {
    textures.reserve(1000);
    shaders.reserve(1000);
    renderPasses.reserve(500);
    models.reserve(500);
  }

  ~CResourceManager() { render_stub(); }

  auto AddResource(std::shared_ptr<IResource> ptr, IResource::ResourceType type)
      -> void;
  auto GetResource(const std::string &name, IResource::ResourceType type)
      -> std::shared_ptr<IResource>;

  // auto CreateModel(const std::fs::path& path) -> IRenderVisual*;
  //  auto CreateModelChild(const std::fs::path& path, IReader* data) ->
  //  IRenderVisual*;

  auto OnDeviceCreate(std::fs::path file) -> void;
  auto OnDeviceDestroy(bool bKeepTextures) -> void {}

  auto reset_begin() -> void {}
  auto reset_end() -> void {}

private:
  // std::unique_ptr<rv::utils::slang_shader::Loader> slangLoader;
};

auto CResourceManager::OnDeviceCreate(std::fs::path file) -> void {
  PROF_EVENT();
}

// TODO: use coroutines with default resources. For example, complex model loads
// in > 1 stages: Cube with real HxWxZ, then low-poly model with low precission
// textures and no light and only then fully loaded model with all top-graphics
// properties
// TODO: fix an issue when one name used twice.
auto CResourceManager::AddResource(std::shared_ptr<IResource> ptr,
                                   IResource::ResourceType type) -> void {
  if (GetResource(ptr->name, type))
    return;

  switch (type) {
  case IResource::ResourceType::Texture:
    textures[ptr->name] = ptr;
    break;
  case IResource::ResourceType::Shader:
    shaders[ptr->name] = ptr;
    break;
  case IResource::ResourceType::RenderPass:
    renderPasses[ptr->name] = ptr;
    break;
  default:
    Msg("[RV][ERR]: unhandled resource type");
    return;
  }
  ptr->Load();
}

auto CResourceManager::GetResource(const std::string &name,
                                   IResource::ResourceType type)
    -> std::shared_ptr<IResource> {

  switch (type) {
  case IResource::ResourceType::Texture: {
    auto itt = textures.find(name);
    if (itt != textures.end()) {
      auto r = itt->second;
      if (!r->isLoaded)
        r->Load();
      return r;
    }
    break;
  }
  case IResource::ResourceType::Shader: {
    auto itt = shaders.find(name);
    if (itt != shaders.end()) {
      auto r = itt->second;
      if (!r->isLoaded)
        r->Load();
      return r;
    }
    break;
  }
  case IResource::ResourceType::RenderPass: {
    auto itt = renderPasses.find(name);
    if (itt != renderPasses.end()) {
      auto r = itt->second;
      if (!r->isLoaded)
        r->Load();
      return r;
    }
    break;
  }
  default:
    Msg("[RV][ERR]: unhandled resource type");
    break;
  }

  return nullptr;
}

// dxRender_Visual* CModelPool::Instance_Create(u32 type)
// {
// 	dxRender_Visual* V = NULL;

// 	// Check types
// 	switch (type)
// 	{
// 	case MT_NORMAL: // our base visual
// 		V = xr_new<Fvisual>();
// 		break;
// 	case MT_HIERRARHY:
// 		V = xr_new<FHierrarhyVisual>();
// 		break;
// 	case MT_PROGRESSIVE: // dynamic-resolution visual
// 		V = xr_new<FProgressive>();
// 		break;
// 	case MT_SKELETON_ANIM:
// 		V = xr_new<CKinematicsAnimated>();
// 		break;
// 	case MT_SKELETON_RIGID:
// 		V = xr_new<CKinematics>();
// 		break;
// 	case MT_SKELETON_GEOMDEF_PM:
// 		V = xr_new<CSkeletonX_PM>();
// 		break;
// 	case MT_SKELETON_GEOMDEF_ST:
// 		V = xr_new<CSkeletonX_ST>();
// 		break;
// 	case MT_PARTICLE_EFFECT:
// 		V = xr_new<PS::CParticleEffect>();
// 		break;
// 	case MT_PARTICLE_GROUP:
// 		V = xr_new<PS::CParticleGroup>();
// 		break;
// #ifndef _EDITOR
// 	case MT_LOD:
// 		V = xr_new<FLOD>();
// 		break;
// 	case MT_TREE_ST:
// 		V = xr_new<FTreeVisual_ST>();
// 		break;
// 	case MT_TREE_PM:
// 		V = xr_new<FTreeVisual_PM>();
// 		break;
// #endif
// 	default:
// 		FATAL("Unknown visual type");
// 		break;
// 	}
// 	R_ASSERT(V);
// 	V->Type = type;
// 	return V;
// }

// auto CResourceManager::CreateModel(const std::fs::path &path)
//     -> IRenderVisual * {
//   PROF_EVENT();
//   ZoneText(path.c_str(), path.string().size());

//   // TODO: lower the name.

//   std::fs::path modelPath;
//   if (!FS.exist(modelPath, "$game_meshes$", path.c_str(), ".ogf")) {
//     if (!FS.exist(modelPath, "$level$", path.c_str(), ".ogf")) {
//       Msg("[RV][ERR]: model % not found", path.c_str());
//       // TODO: load default instead
//       return nullptr;
//     }
//   }

//   // {__pn_:"anomaly_weapons\\hands\\wpn_hand_no_outfit"}
//   // H.type = 3 -> MT_SKELETON_ANIM
//   // H.format_version = 4
//   // H.shader_id = 0

//   IReader *data = FS.r_open(modelPath.c_str());
//   vkRender_Visual *V;
//   ogf_header H;
//   data->r_chunk_safe(OGF_HEADER, &H, sizeof(H));
//   switch (H.type) {
//   default:
//     Msg("[RV][ERR]: unexpected ogf model type: %d", H.type);
//     return nullptr;
//   }

//   //V->Load(N, data, 0);

//   FS.r_close(data);
//   // 	g_pGamePersistent->RegisterModel(V);
//   // models[]ModelDef {
//   //   .model = V,
//   //   .name = path,
//   // }
//   // Instance_Register(N, V);
// }

// vkRender_Visual *CResourceManager::CreateModelChild(const std::fs::path
// &name,
//                                                     IReader *data) {
//   auto base = m_models.find(name);
//   dxRender_Visual *Base = Instance_Find(low_name);

//   // found? return duplicate
//   // no? return CreateModel

//   if (base != m_models.end()) {
//   }
//   //.	if (0==Base) Base	 	=
//   Instance_Load(name,data,FALSE); if (0 == Base) {
//     if (data)
//       Base = Instance_Load(low_name, data, FALSE);
//     else
//       Base = Instance_Load(low_name, FALSE);
//   }
//   // bAllowChildrenDuplicate = true always
//   dxRender_Visual *Model =
//       bAllowChildrenDuplicate ? Instance_Duplicate(Base) : Base;
//   return Model;
// }