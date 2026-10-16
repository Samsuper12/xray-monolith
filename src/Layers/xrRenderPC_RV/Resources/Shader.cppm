module;
#include <vulkan_main.hpp>
#include <FS.h>
export module RV.Resources.Shader;
import RV.ResourceManager;
import RV.Utils;
import xr.Core;
import RV.HW;

export namespace RV::Resources {
  // TODO: add type enum
class Shader : public IResource {
  using inherited = IResource;

public:
  std::map<std::string, VkShaderModule> stages;

  Shader(const std::string &name) :inherited(name, normalize_path2(rv::utils::slang_shader::getShaderPath(name).value()), IResource::ResourceType::Shader) {
  }
  virtual ~Shader() override {};

  virtual auto Load() -> bool override {
    // TODO: use bitset in PipelineConfig for this
    std::string entry_points[] = {
        "vertexMain",
        "fragmentMain",
    };
    stages = ::slangLoader->load(HW.device, inherited::path, entry_points);
    if (stages.empty()) {
      Msg("[RV][ERR]: shader: %s failed to compile.", inherited::name.c_str());
      return;
    }
    inherited::isLoaded = true;
  }

  virtual auto Unload() -> void override {
    if (inherited::isLoaded) {
      for (auto [name, m] : stages) {
        vkDestroyShaderModule(HW.device, m, nullptr);
      }
      stages.clear();
    }
    inherited::isLoaded = false;
  }
};
} // namespace RV::Resources