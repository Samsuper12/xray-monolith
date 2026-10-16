module;
#include <FS.h>
#include <LocatorAPI.h>
#include <vulkan_main.hpp>

export module RV.Resources.RenderPass;
import RV.ResourceManager;
import RV.Utils;
import RV.HW;
import xr.Core;
import RV.Resources.Shader;

export namespace RV::Resources {
// TODO: override operator()>.
// TODO: and copy/move operator too
// TODO: JSON Pipeline serialization
class RenderPass : public IResource {
  using inherited = IResource;
public:

  enum class PipelineBlend {
    None,
    AlphaBlend,
    Addictive
  };

  // Maybe move out these structs?
  // TODO: sampler config
  // TODO: multisampling
  struct PipelineConfig {
    PipelineBlend blend;
    bool zTest;
    bool zWrite;
  } config;

  struct PipelineInput {
    std::vector<VkDescriptorSetLayout> descriptorLayouts;
    std::vector<VkPushConstantRange> pcRanges;
  } inputs;

  constexpr static PipelineConfig DefaultConfig = {.blend = PipelineBlend::AlphaBlend, .zTest = false, .zWrite = false};
  constexpr static PipelineInput DefaultInput = {{}, {}};

  VkPipeline pipeline;
  VkPipelineLayout pipelineLayout;
  // TODO: make it protected
  PipelineBuilder pipelineBuilder;
  std::shared_ptr<RV::Resources::Shader> shader;

  RenderPass(const std::string &name,
             const std::shared_ptr<RV::Resources::Shader> &shader,
             PipelineConfig config, PipelineInput input)
      : inherited(name, "null", IResource::ResourceType::RenderPass),
        inputs(input), config(config), shader(shader) {}

  ~RenderPass() {}

  auto Load() -> bool override {
    PROF_EVENT();
    ZoneText(name.c_str(), name.size());

    if (!shader) {
      Msg("[RV][ERR]: Invalid shader pointer!");
      return false;
    }

    auto vertexModule = shader->stages["vertexMain"];
    auto fragmentModule = shader->stages["fragmentMain"];

    std::vector<VkDescriptorSetLayout> inputLayouts{
        HW.sceneDescriptorLayout};

    inputLayouts.insert(inputLayouts.end(), inputs.descriptorLayouts.begin(),
                        inputs.descriptorLayouts.end());

    VkPipelineLayoutCreateInfo layoutInfo{
        .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
        .pNext = nullptr,
        .setLayoutCount = inputLayouts.size(),
        .pSetLayouts = inputLayouts.data(),
        .pushConstantRangeCount = inputs.pcRanges.size(),
        .pPushConstantRanges = inputs.pcRanges.data(),
    };

    if (vkCreatePipelineLayout(HW.device, &layoutInfo, nullptr,
                               &pipelineLayout) != VK_SUCCESS) {
      Msg("[RV][ERR]: pipeline layout: %s not compiled.", name.c_str());
      return false;
    }

    pipelineBuilder.layout = pipelineLayout;
    pipelineBuilder.setShaders(vertexModule, fragmentModule);
    pipelineBuilder.setInputTopology(VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST);
    pipelineBuilder.setPolygonMode(VK_POLYGON_MODE_FILL);
    pipelineBuilder.setCullMode(VK_CULL_MODE_NONE,
                                VK_FRONT_FACE_COUNTER_CLOCKWISE);
    pipelineBuilder.setMultisampleNone();
    switch (config.blend) {
    case PipelineBlend::Addictive:
      pipelineBuilder.enableBlendingAdditive();
      break;
    case PipelineBlend::AlphaBlend:
      pipelineBuilder.enableBlendingAlphablend();
      break;
    case PipelineBlend::None:
    default:
      pipelineBuilder.disableBlending();
    }
    pipelineBuilder.enableDepthtest(config.zTest ? VK_TRUE : VK_FALSE,
                                    config.zWrite ? VK_TRUE : VK_FALSE,
                                    VK_COMPARE_OP_ALWAYS);
    pipelineBuilder.setColorAttachementFormat(HW.drawImage.imageFormat);
    pipelineBuilder.setDepthFormat(HW.depthImage.imageFormat);

    pipeline = pipelineBuilder.build(HW.device);
    if (pipeline == VK_NULL_HANDLE) {
      Msg("[RV][ERR]: pipeline: %s not compiled.", name.c_str());
      return false;
    }

    isLoaded = true;

    return isLoaded;
  }

  auto Unload() -> void override { isLoaded = false; }
};
} // namespace RV::Resources